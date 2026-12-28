// Copyright (c) 2026 The ORBVERSE Project. All rights reserved.
// Use of this source code is governed by a BSD-style license that can be
// found in the LICENSE file.

#ifndef CHROME_BROWSER_ORBVERSE_LINK_PREVIEW_LINK_PREVIEW_HOOKS_H_
#define CHROME_BROWSER_ORBVERSE_LINK_PREVIEW_LINK_PREVIEW_HOOKS_H_

class GURL;

namespace content {
class WebContents;
}

namespace orbverse::link_preview {

// Opens `url` in a link preview over the tab that shows `source`. Returns
// false, and shows nothing, when previews are off (IsLinkPreviewEnabled()),
// `url` is not http(s), or `source` is not a tab of a normal browser window;
// the caller then falls back to Chromium's behaviour (Alt+click downloads the
// link). Opening a preview closes the one already open.
//
// Defined in //chrome/browser/ui/views/orbverse/link_preview
// (link_preview_view.cc), linked into //chrome/browser.
bool ShowLinkPreview(content::WebContents* source, const GURL& url);

}  // namespace orbverse::link_preview

#endif  // CHROME_BROWSER_ORBVERSE_LINK_PREVIEW_LINK_PREVIEW_HOOKS_H_
