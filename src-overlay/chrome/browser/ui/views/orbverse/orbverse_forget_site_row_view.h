// Copyright (c) 2026 The ORBVERSE Project. All rights reserved.
// Proprietary and confidential. Use, copying or distribution requires
// written permission. See the LICENSE file.

#ifndef CHROME_BROWSER_UI_VIEWS_ORBVERSE_ORBVERSE_FORGET_SITE_ROW_VIEW_H_
#define CHROME_BROWSER_UI_VIEWS_ORBVERSE_ORBVERSE_FORGET_SITE_ROW_VIEW_H_

#include <memory>

#include "base/memory/raw_ptr.h"
#include "base/memory/weak_ptr.h"
#include "ui/base/interaction/element_identifier.h"
#include "ui/base/metadata/metadata_header_macros.h"
#include "ui/views/view.h"
#include "url/gurl.h"

namespace content {
class WebContents;
}

namespace views {
class Label;
class ToggleButton;
}  // namespace views

class RichControlsContainerView;

namespace orbverse {

// "Forget this site when I close it" switch in the lock-icon bubble (page
// info), under "Protections for this site" (docs/SECURITY-SPEED-PLAN.md A19).
// On: adds the site to orbverse.security.forget_on_close_sites (data deleted
// when its last tab closes, orbverse/security/forget_on_close) and sets the
// site's cookies to "Delete when Orbverse closes" (Chromium's session-only
// setting, so a browser exit forgets it too). Off: undoes both.
class ForgetSiteRowView : public views::View {
  METADATA_HEADER(ForgetSiteRowView, views::View)

 public:
  DECLARE_CLASS_ELEMENT_IDENTIFIER_VALUE(kToggleElementId);

  // nullptr for non-http(s) pages and Private windows (which forget
  // everything when they close).
  static std::unique_ptr<ForgetSiteRowView> CreateForWebContents(
      content::WebContents* web_contents);

  ForgetSiteRowView(content::WebContents* web_contents, const GURL& url);
  ForgetSiteRowView(const ForgetSiteRowView&) = delete;
  ForgetSiteRowView& operator=(const ForgetSiteRowView&) = delete;
  ~ForgetSiteRowView() override;

 private:
  void OnTogglePressed();
  void UpdateSubtitle(bool enabled);

  base::WeakPtr<content::WebContents> web_contents_;
  const GURL url_;
  raw_ptr<RichControlsContainerView> row_ = nullptr;
  raw_ptr<views::Label> subtitle_ = nullptr;
  raw_ptr<views::ToggleButton> toggle_ = nullptr;
};

}  // namespace orbverse

#endif  // CHROME_BROWSER_UI_VIEWS_ORBVERSE_ORBVERSE_FORGET_SITE_ROW_VIEW_H_
