// Copyright (c) 2026 The ORBVERSE Project. All rights reserved.
// Proprietary and confidential. Use, copying or distribution requires
// written permission. See the LICENSE file.

// Tab-strip fade/glide, page-area crossfade for workspace switches and the
// switch announcement (docs/WORKSPACES-PROFILES-PLAN.md 12, 13). Implements
// the declarations in chrome/browser/orbverse/workspaces/workspace_ui_hooks.h.

#include <map>
#include <memory>
#include <utility>

#include "base/functional/bind.h"
#include "base/memory/raw_ptr.h"
#include "base/memory/weak_ptr.h"
#include "base/no_destructor.h"
#include "base/scoped_observation.h"
#include "base/task/sequenced_task_runner.h"
#include "chrome/browser/orbverse/workspaces/workspace_ui_hooks.h"
#include "chrome/browser/ui/browser_window/public/browser_window_interface.h"
#include "chrome/browser/ui/views/frame/browser_view.h"
#include "chrome/browser/ui/views/frame/tab_strip_region_view.h"
#include "chrome/browser/ui/views/tabs/tab_strip.h"
#include "ui/base/base_window.h"
#include "ui/compositor/layer.h"
#include "ui/gfx/animation/animation.h"
#include "ui/gfx/animation/tween.h"
#include "ui/gfx/geometry/transform.h"
#include "ui/views/accessibility/view_accessibility.h"
#include "ui/views/animation/animation_abort_handle.h"
#include "ui/views/animation/animation_builder.h"
#include "ui/views/animation/animation_sequence_block.h"
#include "ui/views/view.h"
#include "ui/views/view_observer.h"
#include "ui/views/view_utils.h"

namespace orbverse::workspaces {

namespace {

constexpr base::TimeDelta kFadeOutDuration = base::Milliseconds(100);
constexpr base::TimeDelta kFadeInDuration = base::Milliseconds(180);
// Page area: 1 -> 0.85 -> 1 over 140 ms in total (plan 12), split over the
// two steps so the old page dims while the old tabs fade out and the new
// page brightens while the new tabs fade in.
constexpr base::TimeDelta kContentsHalfDuration = base::Milliseconds(70);
constexpr float kContentsDimmedOpacity = 0.85f;
constexpr float kGlideDistance = 8.f;

// A view that is painted to a layer only while it animates. The layer is
// removed afterwards because text on a non-opaque layer loses subpixel
// anti-aliasing.
class AnimatedView {
 public:
  AnimatedView() = default;
  AnimatedView(const AnimatedView&) = delete;
  AnimatedView& operator=(const AnimatedView&) = delete;
  ~AnimatedView() = default;

  void Set(views::View* view) {
    if (view_ == view) {
      return;
    }
    Reset();
    view_ = view;
  }
  views::View* view() { return view_; }

  ui::Layer* EnsureLayer() {
    if (!view_) {
      return nullptr;
    }
    if (!view_->layer()) {
      view_->SetPaintToLayer();
      view_->layer()->SetFillsBoundsOpaquely(false);
      owns_layer_ = true;
    }
    return view_->layer();
  }

  // Back to the resting state: opaque, no transform, no layer of our own.
  void Reset() {
    if (!view_) {
      return;
    }
    if (ui::Layer* layer = view_->layer()) {
      layer->SetOpacity(1.f);
      layer->SetTransform(gfx::Transform());
    }
    if (owns_layer_) {
      view_->DestroyLayer();
      owns_layer_ = false;
    }
  }

  // The view is being deleted: forget it without touching it again.
  void Forget() {
    view_ = nullptr;
    owns_layer_ = false;
  }

 private:
  raw_ptr<views::View> view_ = nullptr;
  bool owns_layer_ = false;
};

// Runs the switch animation of one window: the tab strip region (fade, glide)
// and the page area (subtle dip in opacity). Keyed by the region view, which
// lives as long as the window.
class SwitchAnimator : public views::ViewObserver {
 public:
  explicit SwitchAnimator(views::View* region) {
    region_.Set(region);
    region_observation_.Observe(region);
  }
  ~SwitchAnimator() override = default;

  static std::map<views::View*, std::unique_ptr<SwitchAnimator>>& All() {
    static base::NoDestructor<
        std::map<views::View*, std::unique_ptr<SwitchAnimator>>>
        all;
    return *all;
  }

  static SwitchAnimator* GetOrCreate(views::View* region) {
    auto& all = All();
    auto it = all.find(region);
    if (it == all.end()) {
      it = all.emplace(region, std::make_unique<SwitchAnimator>(region)).first;
    }
    return it->second.get();
  }

  static SwitchAnimator* Find(views::View* region) {
    auto& all = All();
    auto it = all.find(region);
    return it == all.end() ? nullptr : it->second.get();
  }

  // `contents` may be null (no page-area crossfade, e.g. fullscreen).
  void Run(SwitchAnimationStep step,
           bool forward,
           views::View* contents,
           base::OnceClosure done) {
    // A second request finishes the running step first (plan 12: the
    // animation jumps to its end, input is never blocked).
    Finish();
    pending_done_ = std::move(done);
    SetContents(contents);

    ui::Layer* layer = region_.EnsureLayer();
    ui::Layer* contents_layer = contents_.EnsureLayer();

    views::AnimationBuilder builder;
    builder
        .OnEnded(base::BindOnce(&SwitchAnimator::OnStepDone,
                                weak_factory_.GetWeakPtr(), step))
        .OnAborted(base::BindOnce(&SwitchAnimator::OnStepDone,
                                  weak_factory_.GetWeakPtr(), step));
    // Must be taken before the first sequence block is created.
    abort_handle_ = builder.GetAbortHandle();
    if (step == SwitchAnimationStep::kFadeOut) {
      views::AnimationSequenceBlock& block =
          builder.Once()
              .SetDuration(kFadeOutDuration)
              .SetOpacity(layer, 0.f, gfx::Tween::EASE_OUT);
      if (contents_layer) {
        block.At(base::TimeDelta())
            .SetDuration(kContentsHalfDuration)
            .SetOpacity(contents_layer, kContentsDimmedOpacity,
                        gfx::Tween::EASE_OUT);
      }
    } else {
      // The new tabs were inserted while the strip was invisible; skip the
      // per-tab insert animations so the strip doesn't ripple (plan 12).
      StopTabStripAnimations();
      gfx::Transform start;
      start.Translate(forward ? kGlideDistance : -kGlideDistance, 0);
      layer->SetTransform(start);
      views::AnimationSequenceBlock& block =
          builder.Once()
              .SetDuration(kFadeInDuration)
              .SetOpacity(layer, 1.f, gfx::Tween::EASE_OUT)
              .SetTransform(layer, gfx::Transform(), gfx::Tween::EASE_OUT);
      if (contents_layer) {
        block.At(base::TimeDelta())
            .SetDuration(kContentsHalfDuration)
            .SetOpacity(contents_layer, 1.f, gfx::Tween::EASE_OUT);
      }
    }
  }

  // Jumps to the end state of the running step.
  void Finish() {
    if (abort_handle_) {
      // Aborting runs OnStepDone() through OnAborted.
      abort_handle_.reset();
    }
  }

  // views::ViewObserver:
  void OnViewIsDeleting(views::View* observed_view) override {
    if (observed_view == contents_.view()) {
      contents_observation_.Reset();
      contents_.Forget();
      return;
    }
    region_observation_.Reset();
    contents_observation_.Reset();
    region_.Forget();
    contents_.Reset();
    base::OnceClosure done = std::move(pending_done_);
    All().erase(observed_view);  // Deletes this.
    if (done) {
      base::SequencedTaskRunner::GetCurrentDefault()->PostTask(
          FROM_HERE, std::move(done));
    }
  }

 private:
  void SetContents(views::View* contents) {
    if (contents_.view() == contents) {
      return;
    }
    contents_observation_.Reset();
    contents_.Set(contents);
    if (contents) {
      contents_observation_.Observe(contents);
    }
  }

  void StopTabStripAnimations() {
    auto* region = views::AsViewClass<TabStripRegionView>(region_.view());
    if (!region) {
      return;
    }
    if (auto* tab_strip =
            views::AsViewClass<TabStrip>(region->GetTabStripView())) {
      tab_strip->StopAnimating();
    }
  }

  void OnStepDone(SwitchAnimationStep step) {
    if (step == SwitchAnimationStep::kFadeIn) {
      region_.Reset();
      contents_.Reset();
    }
    // Posted: the callback may start the next step, and AnimationBuilder
    // callbacks must not start animations.
    if (pending_done_) {
      base::SequencedTaskRunner::GetCurrentDefault()->PostTask(
          FROM_HERE, std::move(pending_done_));
    }
  }

  AnimatedView region_;
  AnimatedView contents_;
  base::OnceClosure pending_done_;
  std::unique_ptr<views::AnimationAbortHandle> abort_handle_;
  base::ScopedObservation<views::View, views::ViewObserver>
      region_observation_{this};
  base::ScopedObservation<views::View, views::ViewObserver>
      contents_observation_{this};
  base::WeakPtrFactory<SwitchAnimator> weak_factory_{this};
};

views::View* GetTabStripRegion(BrowserWindowInterface* browser) {
  BrowserView* browser_view = BrowserView::GetBrowserViewForBrowser(browser);
  if (!browser_view) {
    return nullptr;
  }
  views::View* region = browser_view->tab_strip_view();
  return region && region->IsDrawn() ? region : nullptr;
}

// The page area, or null when it should not dim (fullscreen video or
// presentation: a dip there would be a visible flash).
views::View* GetContentsArea(BrowserWindowInterface* browser) {
  BrowserView* browser_view = BrowserView::GetBrowserViewForBrowser(browser);
  if (!browser_view) {
    return nullptr;
  }
  const ui::BaseWindow* window = browser->GetWindow();
  if (window && window->IsFullscreen()) {
    return nullptr;
  }
  views::View* contents = browser_view->contents_container();
  return contents && contents->IsDrawn() ? contents : nullptr;
}

}  // namespace

void AnimateWorkspaceSwitch(BrowserWindowInterface* browser,
                            SwitchAnimationStep step,
                            bool forward,
                            base::OnceClosure done) {
  views::View* region = GetTabStripRegion(browser);
  // No motion when Windows "Show animations" is off or the user asks for
  // reduced motion; vertical tabs (no drawn horizontal strip) switch
  // instantly too.
  if (!region || !gfx::Animation::ShouldRenderRichAnimation() ||
      gfx::Animation::PrefersReducedMotion()) {
    if (region) {
      if (SwitchAnimator* animator = SwitchAnimator::Find(region)) {
        animator->Finish();
      }
    }
    std::move(done).Run();
    return;
  }
  SwitchAnimator::GetOrCreate(region)->Run(
      step, forward, GetContentsArea(browser), std::move(done));
}

void FinishWorkspaceSwitchAnimation(BrowserWindowInterface* browser) {
  if (views::View* region = GetTabStripRegion(browser)) {
    if (SwitchAnimator* animator = SwitchAnimator::Find(region)) {
      animator->Finish();
    }
  }
}

void AnnounceWorkspaceText(BrowserWindowInterface* browser,
                           const std::u16string& text) {
  if (BrowserView* browser_view =
          BrowserView::GetBrowserViewForBrowser(browser)) {
    browser_view->GetViewAccessibility().AnnouncePolitely(text);
  }
}

}  // namespace orbverse::workspaces
