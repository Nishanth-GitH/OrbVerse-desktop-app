// Copyright 2026 The Orbverse Project. All rights reserved.
// Use of this source code is governed by a BSD-style license that can be
// found in the LICENSE file.

#ifndef CHROME_BROWSER_UI_VIEWS_ORBVERSE_ADBLOCK_ADBLOCK_SHIELD_VIEW_H_
#define CHROME_BROWSER_UI_VIEWS_ORBVERSE_ADBLOCK_ADBLOCK_SHIELD_VIEW_H_

#include <cstdint>

#include "base/functional/callback.h"
#include "base/memory/weak_ptr.h"
#include "base/scoped_observation.h"
#include "base/timer/timer.h"
#include "chrome/browser/orbverse/adblock/adblock_tab_helper.h"
#include "ui/base/metadata/metadata_header_macros.h"
#include "ui/views/controls/button/label_button.h"

namespace content {
class WebContents;
}

namespace views {
class View;
}

namespace orbverse_adblock {

// The shield in the address bar, right of the domain and before reload
// (docs/ADBLOCK-PLAN.md 4.2, design AdblockBar.png): a 14 px shield and the
// number of things blocked on this page. Click opens the panel. Hidden on
// pages the blocker does not touch (new tab, chrome:// pages, files) and
// while the address bar is being edited (LocationBarView decides that).
class AdblockShieldView : public views::LabelButton,
                          public AdblockTabHelper::Observer {
  METADATA_HEADER(AdblockShieldView, views::LabelButton)

 public:
  using WebContentsGetter = base::RepeatingCallback<content::WebContents*()>;

  explicit AdblockShieldView(WebContentsGetter web_contents_getter);
  AdblockShieldView(const AdblockShieldView&) = delete;
  AdblockShieldView& operator=(const AdblockShieldView&) = delete;
  ~AdblockShieldView() override;

  // Re-reads the active tab. Called from LocationBarView::Update().
  void Update();

  // Whether the page is one the blocker works on.
  bool ShouldShow() const { return should_show_; }

  // AdblockTabHelper::Observer:
  void OnAdblockCountsChanged(AdblockTabHelper* helper) override;

 private:
  void OnPressed();
  // `animate` is false when the tab or page changed (the state jumps).
  void Refresh(bool animate);
  // Motion (docs/DESIGN.md 9, D5): `view` fades from `from` to fully opaque
  // over `duration` on a temporary layer, dropped again at rest. Nothing
  // happens when Windows animations are off (reduced motion).
  void FadeIn(views::View* view, float from, base::TimeDelta duration);
  void DropLayerIfIdle(views::View* view);

  WebContentsGetter web_contents_getter_;
  bool should_show_ = false;
  // What the last Refresh() showed, to pick the animation.
  uint32_t shown_count_ = 0;
  bool shown_site_on_ = true;
  base::ScopedObservation<AdblockTabHelper, AdblockTabHelper::Observer>
      tab_observation_{this};
  // Count updates are coalesced to at most 4 per second (plan 4.2).
  base::OneShotTimer coalesce_timer_;
  base::WeakPtrFactory<AdblockShieldView> weak_factory_{this};
};

}  // namespace orbverse_adblock

#endif  // CHROME_BROWSER_UI_VIEWS_ORBVERSE_ADBLOCK_ADBLOCK_SHIELD_VIEW_H_
