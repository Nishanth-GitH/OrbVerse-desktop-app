// Copyright (c) 2026 The ORBVERSE Project. All rights reserved.
// Use of this source code is governed by a BSD-style license that can be
// found in the LICENSE file.

// Tab-strip fade/glide for workspace switches and the switch announcement
// (docs/WORKSPACES-PROFILES-PLAN.md 12, 13). Implements the declarations in
// chrome/browser/orbverse/workspaces/workspace_ui_hooks.h.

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
#include "chrome/browser/ui/views/tabs/tab_strip_region_view.h"  // nogncheck
#include "ui/compositor/layer.h"
#include "ui/gfx/animation/animation.h"
#include "ui/gfx/animation/tween.h"
#include "ui/gfx/geometry/transform.h"
#include "ui/views/accessibility/view_accessibility.h"
#include "ui/views/animation/animation_abort_handle.h"
#include "ui/views/animation/animation_builder.h"
#include "ui/views/view.h"
#include "ui/views/view_observer.h"

namespace orbverse::workspaces {

namespace {

constexpr base::TimeDelta kFadeOutDuration = base::Milliseconds(100);
constexpr base::TimeDelta kFadeInDuration = base::Milliseconds(180);
constexpr float kGlideDistance = 8.f;

// Runs the animation on one tab strip region. The region is painted to a
// layer only while animating; the layer is removed afterwards because text on
// a non-opaque layer loses subpixel anti-aliasing.
class SwitchAnimator : public views::ViewObserver {
 public:
  explicit SwitchAnimator(views::View* region) : region_(region) {
    observation_.Observe(region);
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

  void Run(SwitchAnimationStep step, bool forward, base::OnceClosure done) {
    // A second request finishes the running step first (plan 12: the
    // animation jumps to its end, input is never blocked).
    Finish();
    pending_done_ = std::move(done);
    if (!region_->layer()) {
      region_->SetPaintToLayer();
      region_->layer()->SetFillsBoundsOpaquely(false);
      owns_layer_ = true;
    }
    ui::Layer* layer = region_->layer();
    views::AnimationBuilder builder;
    builder
        .OnEnded(base::BindOnce(&SwitchAnimator::OnStepDone,
                                weak_factory_.GetWeakPtr(), step))
        .OnAborted(base::BindOnce(&SwitchAnimator::OnStepDone,
                                  weak_factory_.GetWeakPtr(), step));
    if (step == SwitchAnimationStep::kFadeOut) {
      builder.Once()
          .SetDuration(kFadeOutDuration)
          .SetOpacity(layer, 0.f, gfx::Tween::EASE_OUT);
    } else {
      gfx::Transform start;
      start.Translate(forward ? kGlideDistance : -kGlideDistance, 0);
      layer->SetTransform(start);
      builder.Once()
          .SetDuration(kFadeInDuration)
          .SetOpacity(layer, 1.f, gfx::Tween::EASE_OUT)
          .SetTransform(layer, gfx::Transform(), gfx::Tween::EASE_OUT);
    }
    abort_handle_ = builder.GetAbortHandle();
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
    observation_.Reset();
    base::OnceClosure done = std::move(pending_done_);
    All().erase(observed_view);  // Deletes this.
    if (done) {
      base::SequencedTaskRunner::GetCurrentDefault()->PostTask(
          FROM_HERE, std::move(done));
    }
  }

 private:
  void OnStepDone(SwitchAnimationStep step) {
    if (step == SwitchAnimationStep::kFadeIn) {
      ResetLayer();
    }
    // Posted: the callback may start the next step, and AnimationBuilder
    // callbacks must not start animations.
    if (pending_done_) {
      base::SequencedTaskRunner::GetCurrentDefault()->PostTask(
          FROM_HERE, std::move(pending_done_));
    }
  }

  void ResetLayer() {
    if (ui::Layer* layer = region_->layer()) {
      layer->SetOpacity(1.f);
      layer->SetTransform(gfx::Transform());
    }
    if (owns_layer_) {
      region_->DestroyLayer();
      owns_layer_ = false;
    }
  }

  raw_ptr<views::View> region_;
  bool owns_layer_ = false;
  base::OnceClosure pending_done_;
  std::unique_ptr<views::AnimationAbortHandle> abort_handle_;
  base::ScopedObservation<views::View, views::ViewObserver> observation_{this};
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
  SwitchAnimator::GetOrCreate(region)->Run(step, forward, std::move(done));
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
