// Copyright 2026 The Orbverse Project. All rights reserved.
// Use of this source code is governed by a BSD-style license that can be
// found in the LICENSE file.

#ifndef CHROME_BROWSER_UI_VIEWS_ORBVERSE_ADBLOCK_ADBLOCK_SHIELD_VIEW_H_
#define CHROME_BROWSER_UI_VIEWS_ORBVERSE_ADBLOCK_ADBLOCK_SHIELD_VIEW_H_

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
  void Refresh();

  WebContentsGetter web_contents_getter_;
  bool should_show_ = false;
  base::ScopedObservation<AdblockTabHelper, AdblockTabHelper::Observer>
      tab_observation_{this};
  // Count updates are coalesced to at most 4 per second (plan 4.2).
  base::OneShotTimer coalesce_timer_;
  base::WeakPtrFactory<AdblockShieldView> weak_factory_{this};
};

}  // namespace orbverse_adblock

#endif  // CHROME_BROWSER_UI_VIEWS_ORBVERSE_ADBLOCK_ADBLOCK_SHIELD_VIEW_H_
