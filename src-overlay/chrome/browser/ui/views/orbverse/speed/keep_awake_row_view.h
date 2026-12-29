// Copyright (c) 2026 The ORBVERSE Project. All rights reserved.
// Proprietary and confidential. Use, copying or distribution requires
// written permission. See the LICENSE file.

#ifndef CHROME_BROWSER_UI_VIEWS_ORBVERSE_SPEED_KEEP_AWAKE_ROW_VIEW_H_
#define CHROME_BROWSER_UI_VIEWS_ORBVERSE_SPEED_KEEP_AWAKE_ROW_VIEW_H_

#include <memory>

#include "base/memory/raw_ptr.h"
#include "base/memory/weak_ptr.h"
#include "ui/base/interaction/element_identifier.h"
#include "ui/base/metadata/metadata_header_macros.h"
#include "ui/views/view.h"
#include "url/gurl.h"

class Profile;
class RichControlsContainerView;

namespace content {
class WebContents;
}

namespace views {
class Label;
class ToggleButton;
}  // namespace views

namespace orbverse::speed {

// "Keep this site awake" switch in the lock-icon bubble (page info), the
// page-info part of speed/0006 (docs/SPEED-PLAN.md 4.3.3). Same list as the
// tab menu item, Settings > Performance > "Keep these sites awake" and the
// Speed report (orbverse/speed/keep_awake.h). No reload: memory saver reads
// the list when it next looks at the tab.
class KeepAwakeRowView : public views::View {
  METADATA_HEADER(KeepAwakeRowView, views::View)

 public:
  DECLARE_CLASS_ELEMENT_IDENTIFIER_VALUE(kToggleElementId);

  // nullptr when the site cannot be kept awake (private or guest window,
  // not an http(s) page).
  static std::unique_ptr<KeepAwakeRowView> CreateForWebContents(
      content::WebContents* web_contents);

  KeepAwakeRowView(Profile* profile, const GURL& url);
  KeepAwakeRowView(const KeepAwakeRowView&) = delete;
  KeepAwakeRowView& operator=(const KeepAwakeRowView&) = delete;
  ~KeepAwakeRowView() override;

 private:
  void OnTogglePressed();
  void UpdateSubtitle(bool awake);

  base::WeakPtr<Profile> profile_;
  const GURL url_;
  raw_ptr<RichControlsContainerView> row_ = nullptr;
  raw_ptr<views::Label> subtitle_ = nullptr;
  raw_ptr<views::ToggleButton> toggle_ = nullptr;
};

}  // namespace orbverse::speed

#endif  // CHROME_BROWSER_UI_VIEWS_ORBVERSE_SPEED_KEEP_AWAKE_ROW_VIEW_H_
