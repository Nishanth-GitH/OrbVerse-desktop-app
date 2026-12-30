// Copyright 2026 The Orbverse Project. All rights reserved.
// Use of this source code is governed by a BSD-style license that can be
// found in the LICENSE file.

#include "chrome/browser/ui/views/orbverse/adblock/adblock_shield_view.h"

#include <string>
#include <utility>

#include "base/functional/bind.h"
#include "base/task/single_thread_task_runner.h"
#include "base/strings/string_number_conversions.h"
#include "base/strings/utf_string_conversions.h"
#include "chrome/browser/orbverse/adblock/adblock_service.h"
#include "chrome/browser/orbverse/adblock/adblock_site_settings.h"
#include "chrome/browser/orbverse/protections/orbverse_protections.h"
#include "chrome/browser/ui/color/chrome_color_id.h"
#include "chrome/browser/ui/views/orbverse/adblock/adblock_bubble_view.h"
#include "chrome/browser/ui/views/orbverse/adblock/icons/vector_icons.h"
#include "content/public/browser/web_contents.h"
#include "ui/base/metadata/metadata_impl_macros.h"
#include "ui/base/models/image_model.h"
#include "ui/color/color_variant.h"
#include "ui/compositor/layer.h"
#include "ui/compositor/layer_animator.h"
#include "ui/gfx/animation/animation.h"
#include "ui/gfx/animation/tween.h"
#include "ui/gfx/geometry/insets.h"
#include "ui/views/accessibility/view_accessibility.h"
#include "ui/views/animation/animation_builder.h"
#include "ui/views/border.h"
#include "url/gurl.h"

namespace orbverse_adblock {

namespace {
constexpr int kIconSize = 14;
constexpr base::TimeDelta kCoalesce = base::Milliseconds(250);
// docs/DESIGN.md 9 (D5): site on/off cross-fades the shield and shield-off
// icons. (The count is no longer shown in the bar; the shield is revealed on
// hover with the other page icons.)
constexpr base::TimeDelta kSiteToggleFade = base::Milliseconds(160);
}  // namespace

AdblockShieldView::AdblockShieldView(WebContentsGetter web_contents_getter)
    : views::LabelButton(
          base::BindRepeating(&AdblockShieldView::OnPressed,
                              base::Unretained(this)),
          std::u16string()),
      web_contents_getter_(std::move(web_contents_getter)) {
  SetImageLabelSpacing(4);
  SetBorder(views::CreateEmptyBorder(gfx::Insets::VH(0, 6)));
  SetEnabledTextColors(ui::ColorVariant(kColorOmniboxTextDimmed));
  SetVisible(false);
}

AdblockShieldView::~AdblockShieldView() = default;

void AdblockShieldView::Update() {
  tab_observation_.Reset();
  should_show_ = false;
  content::WebContents* contents = web_contents_getter_.Run();
  if (contents && AdblockService::Get() &&
      contents->GetLastCommittedURL().SchemeIsHTTPOrHTTPS() &&
      IsActiveForContext(contents->GetBrowserContext())) {
    should_show_ = true;
    AdblockTabHelper::CreateForWebContents(contents);
    tab_observation_.Observe(AdblockTabHelper::FromWebContents(contents));
  }
  Refresh(/*animate=*/false);
}

void AdblockShieldView::OnAdblockCountsChanged(AdblockTabHelper* helper) {
  if (!coalesce_timer_.IsRunning()) {
    coalesce_timer_.Start(FROM_HERE, kCoalesce,
                          base::BindOnce(&AdblockShieldView::Refresh,
                                         weak_factory_.GetWeakPtr(),
                                         /*animate=*/true));
  }
}

void AdblockShieldView::Refresh(bool animate) {
  content::WebContents* contents = web_contents_getter_.Run();
  if (!should_show_ || !contents) {
    SetText(std::u16string());
    shown_count_ = 0;
    shown_site_on_ = true;
    return;
  }
  const bool site_on = orbverse::protections::IsEnabled(
      contents->GetBrowserContext(), contents->GetLastCommittedURL(),
      orbverse::protections::Feature::kAdsAndTrackers);
  AdblockTabHelper* helper = AdblockTabHelper::FromWebContents(contents);
  const uint32_t count = helper && site_on ? helper->total() : 0;

  // Monochrome by design: Lucide `shield` when on, `shield-off` (dimmed)
  // when the site is allowed (AdblockPanelOff.png).
  SetImageModel(views::Button::STATE_NORMAL,
                ui::ImageModel::FromVectorIcon(
                    site_on ? kOrbverseAdblockShieldIcon
                            : kOrbverseAdblockShieldOffIcon,
                    site_on ? kColorToolbarButtonIcon
                            : kColorToolbarButtonIconInactive,
                    kIconSize));
  // Owner spec 2026-12-31 (docs/DESIGN.md 2.1): no blocked count in the
  // address bar; the shield alone, revealed with the other page icons on
  // hover (LocationBarView). The count stays in the tooltip, the accessible
  // name and the panel.
  SetText(std::u16string());
  std::u16string name;
  if (!site_on) {
    name = u"Ad blocker, turned off for this site";
    SetTooltipText(u"Ad blocker is off for this site");
  } else {
    name = u"Ad blocker, " + base::NumberToString16(count) +
           u" blocked on this page";
    SetTooltipText(base::NumberToString16(count) + u" blocked");
  }
  GetViewAccessibility().SetName(name);
  PreferredSizeChanged();

  if (animate) {
    // The view's own layer opacity belongs to the hover reveal
    // (LocationBarView), so only the icon cross-fades here.
    if (site_on != shown_site_on_) {
      FadeIn(image_container_view(), 0.0f, kSiteToggleFade);
    }
  }
  shown_count_ = count;
  shown_site_on_ = site_on;
}

void AdblockShieldView::FadeIn(views::View* view,
                               float from,
                               base::TimeDelta duration) {
  if (!view || !GetWidget() || !GetVisible() ||
      !gfx::Animation::ShouldRenderRichAnimation()) {
    return;
  }
  if (!view->layer()) {
    view->SetPaintToLayer();
    view->layer()->SetFillsBoundsOpaquely(false);
  }
  view->layer()->SetOpacity(from);
  views::AnimationBuilder()
      .SetPreemptionStrategy(
          ui::LayerAnimator::IMMEDIATELY_ANIMATE_TO_NEW_TARGET)
      .OnEnded(base::BindOnce(
          [](base::WeakPtr<AdblockShieldView> self, views::View* view) {
            // Posted: the animator is still reporting the end here.
            base::SingleThreadTaskRunner::GetCurrentDefault()->PostTask(
                FROM_HERE, base::BindOnce(&AdblockShieldView::DropLayerIfIdle,
                                          self, view));
          },
          weak_factory_.GetWeakPtr(), view))
      .Once()
      .SetDuration(duration)
      .SetOpacity(view, 1.0f, gfx::Tween::EASE_OUT);
}

void AdblockShieldView::DropLayerIfIdle(views::View* view) {
  // `view` is this button or one of its own children, alive while it is.
  if (view && view->layer() && !view->layer()->GetAnimator()->is_animating()) {
    view->DestroyLayer();
  }
}

void AdblockShieldView::OnPressed() {
  content::WebContents* contents = web_contents_getter_.Run();
  if (!contents) {
    return;
  }
  AdblockBubbleView::Show(this, contents);
}

BEGIN_METADATA(AdblockShieldView)
END_METADATA

}  // namespace orbverse_adblock
