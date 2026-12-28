// Copyright 2026 The Orbverse Project. All rights reserved.
// Use of this source code is governed by a BSD-style license that can be
// found in the LICENSE file.

#ifndef CHROME_BROWSER_UI_VIEWS_ORBVERSE_ADBLOCK_ADBLOCK_BUBBLE_VIEW_H_
#define CHROME_BROWSER_UI_VIEWS_ORBVERSE_ADBLOCK_ADBLOCK_BUBBLE_VIEW_H_

#include <string>

#include "base/memory/raw_ptr.h"
#include "base/memory/weak_ptr.h"
#include "base/scoped_observation.h"
#include "chrome/browser/orbverse/adblock/adblock_tab_helper.h"
#include "chrome/browser/ui/views/location_bar/location_bar_bubble_delegate_view.h"
#include "ui/base/metadata/metadata_header_macros.h"
#include "url/gurl.h"

namespace content {
class WebContents;
}

namespace views {
class View;
}

namespace orbverse_adblock {

// The shield panel (docs/ADBLOCK-PLAN.md 4.3, 4.4; design AdblockPanel*.png,
// AdblockSnapshot.png, AdblockFix.png): site switch, counts, mode, "Block
// scripts", "Blocked so far", "Something not working?", a link to the
// Settings page (chrome://adblock, plan 4.5) and the "another blocker is
// installed" note (plan 4.8, AdblockOtherBlocker.png). Native Views
// instead of the planned WebUI bubble: no TypeScript build, and it follows
// the Orbverse colour mixer like every other bubble.
class AdblockBubbleView : public LocationBarBubbleDelegateView,
                          public AdblockTabHelper::Observer {
  METADATA_HEADER(AdblockBubbleView, LocationBarBubbleDelegateView)

 public:
  static void Show(views::View* anchor, content::WebContents* web_contents);

  AdblockBubbleView(views::View* anchor, content::WebContents* web_contents);
  AdblockBubbleView(const AdblockBubbleView&) = delete;
  AdblockBubbleView& operator=(const AdblockBubbleView&) = delete;
  ~AdblockBubbleView() override;

  // AdblockTabHelper::Observer:
  void OnAdblockCountsChanged(AdblockTabHelper* helper) override;

 private:
  enum class Page { kMain, kBlockedSoFar, kFix };

  void Rebuild();
  void ScheduleRebuild();
  void BuildMain(views::View* root);
  void BuildBlockedSoFar(views::View* root);
  void BuildFix(views::View* root);
  // Opens chrome://adblock (Settings, Privacy, Ad blocker) in a new tab.
  void OpenSettings();
  // Name of an enabled blocker extension, or "" (also once dismissed).
  std::u16string OtherBlockerName() const;
  void DismissOtherBlockerNotice();
  views::View* AddRow(views::View* root,
                      const std::u16string& title,
                      std::unique_ptr<views::View> trailing);
  views::View* AddLinkRow(views::View* root,
                          const std::u16string& title,
                          base::RepeatingClosure action);

  bool SiteOn() const;
  bool ScriptsBlocked() const;
  void SetSiteOn(bool on);
  void SetAggressive(bool aggressive);
  void SetScriptsBlocked(bool blocked);
  void ShowPage(Page page);
  void ReloadPage();

  GURL url_;
  Page page_ = Page::kMain;
  bool rebuild_pending_ = false;
  base::ScopedObservation<AdblockTabHelper, AdblockTabHelper::Observer>
      tab_observation_{this};
  base::WeakPtrFactory<AdblockBubbleView> weak_factory_{this};
};

}  // namespace orbverse_adblock

#endif  // CHROME_BROWSER_UI_VIEWS_ORBVERSE_ADBLOCK_ADBLOCK_BUBBLE_VIEW_H_
