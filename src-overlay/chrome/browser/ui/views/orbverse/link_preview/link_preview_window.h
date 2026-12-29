// Copyright (c) 2026 The ORBVERSE Project. All rights reserved.
// Proprietary and confidential. Use, copying or distribution requires
// written permission. See the LICENSE file.

#ifndef CHROME_BROWSER_UI_VIEWS_ORBVERSE_LINK_PREVIEW_LINK_PREVIEW_WINDOW_H_
#define CHROME_BROWSER_UI_VIEWS_ORBVERSE_LINK_PREVIEW_LINK_PREVIEW_WINDOW_H_

#include <memory>

#include "base/callback_list.h"
#include "base/memory/raw_ptr.h"
#include "base/memory/weak_ptr.h"
#include "content/public/browser/web_contents_delegate.h"
#include "content/public/browser/web_contents_observer.h"
#include "ui/views/controls/webview/unhandled_keyboard_event_handler.h"
#include "ui/views/widget/widget.h"

class BrowserWindowInterface;
class GURL;

namespace content {
class WebContents;
}

namespace views {
class BubbleDialogDelegate;
class Label;
class View;
class WebView;
}  // namespace views

namespace orbverse::link_preview {

// Orbverse link preview (docs/M1-IMPLEMENTATION.md, "Link preview").
//
// A live, scrollable page in a soft rounded card over the tab that opened it:
// a header with the site, "Open in tab" and close, then the page. Built on
// views::BubbleDialogDelegate (FLOAT arrow: centred over the tab's contents
// area), so a click outside the card closes it like every Orbverse bubble.
//
// The previewed page is a separate WebContents of the same profile, loaded
// with the clicking page's origin as initiator and no referrer, and without
// tab features (no password manager, permission prompts, popups or
// fullscreen) until "Open in tab" inserts that same WebContents into the tab
// strip: scroll position, form input and video state are kept, and the tab
// features attach then (TabModel). One preview is open at a time.
//
// Owns itself: deleted (asynchronously) once its widget has closed.
class LinkPreviewWindow : public content::WebContentsDelegate,
                          public content::WebContentsObserver {
 public:
  // See ShowLinkPreview() in
  // chrome/browser/orbverse/link_preview/link_preview_hooks.h.
  static bool Show(content::WebContents* source, const GURL& url);

  LinkPreviewWindow(const LinkPreviewWindow&) = delete;
  LinkPreviewWindow& operator=(const LinkPreviewWindow&) = delete;
  ~LinkPreviewWindow() override;

  // content::WebContentsDelegate:
  content::WebContents* OpenURLFromTab(
      content::WebContents* source,
      const content::OpenURLParams& params,
      base::OnceCallback<void(content::NavigationHandle&)>
          navigation_handle_callback) override;
  bool HandleKeyboardEvent(content::WebContents* source,
                           const input::NativeWebKeyboardEvent& event) override;
  bool IsWebContentsCreationOverridden(
      content::RenderFrameHost* opener,
      content::SiteInstance* source_site_instance,
      content::mojom::WindowContainerType window_container_type,
      const GURL& opener_url,
      const std::string& frame_name,
      const GURL& target_url) override;
  void CloseContents(content::WebContents* source) override;
  bool CanEnterFullscreenModeForTab(
      content::RenderFrameHost* requesting_frame) override;
  bool ShowOrbverseLinkPreview(content::WebContents* source,
                               const GURL& url) override;

  // content::WebContentsObserver:
  void PrimaryPageChanged(content::Page& page) override;
  void TitleWasSet(content::NavigationEntry* entry) override;

 private:
  LinkPreviewWindow(BrowserWindowInterface* browser,
                    content::WebContents* source);

  void Init(views::View* anchor, const GURL& url);
  std::unique_ptr<views::View> CreateHeader();
  void UpdateHeader();
  void AnimateIn();

  // "Open in tab": moves the previewed WebContents into the tab strip, next
  // to the tab that opened it, and closes the card.
  void OpenInTab();
  void Close();
  void OnWidgetClosed(views::Widget::ClosedReason reason);
  void OnActiveTabChanged(BrowserWindowInterface* browser);

  base::WeakPtr<BrowserWindowInterface> browser_;
  base::WeakPtr<content::WebContents> source_;

  // Declared before the delegate and the widget: destroyed after them, so the
  // WebView in the widget never points to a deleted WebContents.
  std::unique_ptr<content::WebContents> contents_;
  std::unique_ptr<views::BubbleDialogDelegate> bubble_delegate_;
  std::unique_ptr<views::Widget> widget_;

  // Views owned by `widget_`; reset before it is destroyed.
  raw_ptr<views::WebView> web_view_ = nullptr;
  raw_ptr<views::Label> host_label_ = nullptr;
  raw_ptr<views::Label> title_label_ = nullptr;

  views::UnhandledKeyboardEventHandler unhandled_keyboard_event_handler_;
  base::CallbackListSubscription active_tab_subscription_;
  bool closing_ = false;

  base::WeakPtrFactory<LinkPreviewWindow> weak_factory_{this};
};

}  // namespace orbverse::link_preview

#endif  // CHROME_BROWSER_UI_VIEWS_ORBVERSE_LINK_PREVIEW_LINK_PREVIEW_WINDOW_H_
