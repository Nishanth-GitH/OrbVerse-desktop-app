// Copyright (c) 2026 The ORBVERSE Project. All rights reserved.
// Proprietary and confidential. Use, copying or distribution requires
// written permission. See the LICENSE file.

#ifndef CHROME_BROWSER_UI_VIEWS_ORBVERSE_ORBVERSE_PROTECTIONS_ROW_VIEW_H_
#define CHROME_BROWSER_UI_VIEWS_ORBVERSE_ORBVERSE_PROTECTIONS_ROW_VIEW_H_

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

// "Protections for this site" master switch in the lock-icon bubble (page
// info). Writes orbverse::protections Feature::kAll for the top-level site and
// reloads the page. docs/SECURITY-SPEED-PLAN.md §15.
class ProtectionsRowView : public views::View {
  METADATA_HEADER(ProtectionsRowView, views::View)

 public:
  DECLARE_CLASS_ELEMENT_IDENTIFIER_VALUE(kToggleElementId);

  // Returns nullptr when the page can't have per-site protections (not an
  // http(s) page).
  static std::unique_ptr<ProtectionsRowView> CreateForWebContents(
      content::WebContents* web_contents);

  ProtectionsRowView(content::WebContents* web_contents, const GURL& url);
  ProtectionsRowView(const ProtectionsRowView&) = delete;
  ProtectionsRowView& operator=(const ProtectionsRowView&) = delete;
  ~ProtectionsRowView() override;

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

#endif  // CHROME_BROWSER_UI_VIEWS_ORBVERSE_ORBVERSE_PROTECTIONS_ROW_VIEW_H_
