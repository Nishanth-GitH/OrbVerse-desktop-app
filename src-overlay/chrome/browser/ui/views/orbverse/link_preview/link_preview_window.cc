// Copyright (c) 2026 The ORBVERSE Project. All rights reserved.
// Proprietary and confidential. Use, copying or distribution requires
// written permission. See the LICENSE file.

#include "chrome/browser/ui/views/orbverse/link_preview/link_preview_window.h"

#include <algorithm>
#include <string>
#include <utility>

#include "base/functional/bind.h"
#include "base/location.h"
#include "base/strings/utf_string_conversions.h"
#include "base/task/sequenced_task_runner.h"
#include "base/time/time.h"
#include "chrome/browser/history/history_service_factory.h"
#include "chrome/browser/orbverse/link_preview/link_preview_hooks.h"
#include "chrome/browser/orbverse/link_preview/link_preview_prefs.h"
#include "chrome/browser/profiles/profile.h"
#include "chrome/browser/ui/browser_window/public/browser_window_interface.h"
#include "chrome/browser/ui/tabs/tab_enums.h"
#include "chrome/browser/ui/tabs/tab_strip_model.h"
#include "chrome/browser/ui/views/frame/browser_view.h"  // nogncheck
#include "chrome/browser/ui/views/frame/contents_container_view.h"  // nogncheck
#include "chrome/browser/ui/views/orbverse/link_preview/icons/vector_icons.h"
#include "chrome/grit/generated_resources.h"
#include "components/history/core/browser/history_service.h"
#include "components/history/core/browser/history_types.h"
#include "components/input/native_web_keyboard_event.h"
#include "components/keyed_service/core/service_access_type.h"
#include "components/tabs/public/tab_interface.h"
#include "components/url_formatter/elide_url.h"
#include "components/vector_icons/vector_icons.h"
#include "content/public/browser/navigation_controller.h"
#include "content/public/browser/navigation_entry.h"
#include "content/public/browser/navigation_handle.h"
#include "content/public/browser/page_navigator.h"
#include "content/public/browser/render_frame_host.h"
#include "content/public/browser/web_contents.h"
#include "third_party/blink/public/common/input/web_input_event.h"
#include "ui/base/l10n/l10n_util.h"
#include "ui/base/models/image_model.h"
#include "ui/base/mojom/dialog_button.mojom.h"
#include "ui/base/mojom/window_open_disposition.mojom.h"
#include "ui/base/page_transition_types.h"
#include "ui/base/ui_base_types.h"
#include "ui/color/color_id.h"
#include "ui/compositor/layer.h"
#include "ui/compositor/layer_animator.h"
#include "ui/events/keycodes/keyboard_codes.h"
#include "ui/gfx/animation/animation.h"
#include "ui/gfx/animation/tween.h"
#include "ui/gfx/geometry/insets.h"
#include "ui/gfx/geometry/point_f.h"
#include "ui/gfx/geometry/rounded_corners_f.h"
#include "ui/gfx/geometry/size.h"
#include "ui/gfx/geometry/transform.h"
#include "ui/gfx/geometry/transform_util.h"
#include "ui/gfx/text_constants.h"
#include "ui/views/accessibility/view_accessibility.h"
#include "ui/views/animation/animation_builder.h"
#include "ui/views/bubble/bubble_border.h"
#include "ui/views/bubble/bubble_dialog_delegate_view.h"
#include "ui/views/controls/button/image_button.h"
#include "ui/views/controls/button/image_button_factory.h"
#include "ui/views/controls/button/md_text_button.h"
#include "ui/views/controls/highlight_path_generator.h"
#include "ui/views/controls/label.h"
#include "ui/views/controls/native/native_view_host.h"
#include "ui/views/controls/webview/webview.h"
#include "ui/views/layout/box_layout.h"
#include "ui/views/style/typography.h"
#include "ui/views/view.h"
#include "url/gurl.h"
#include "url/origin.h"

namespace orbverse::link_preview {

namespace {

// docs/DESIGN.md, design/DESIGN-GUIDE.md: 18 px corners on menus and prompts,
// 32 px round buttons, 16 px Lucide icons, a 44 px header row like the
// address row, 150 ms ease-out entrance.
constexpr int kCornerRadius = 18;
constexpr int kHeaderHeight = 44;
constexpr int kButtonSize = 32;
constexpr int kIconSize = 16;
constexpr float kEntranceScale = 0.96f;
constexpr base::TimeDelta kEntranceDuration = base::Milliseconds(150);

// The one preview that is open, or null. A new preview replaces it.
LinkPreviewWindow* g_open_preview = nullptr;

// About 80 % of the tab's contents area, so the page underneath stays in
// view around the card; never larger than a comfortable reading size.
gfx::Size PreviewSize(const gfx::Size& area) {
  const int width =
      std::clamp(area.width() * 4 / 5, std::min(360, area.width()), 1200);
  const int height =
      std::clamp(area.height() * 17 / 20, std::min(280, area.height()), 1000);
  return gfx::Size(width, height);
}

std::u16string HostForDisplay(const GURL& url) {
  return url_formatter::FormatUrlForDisplayOmitSchemePathAndTrivialSubdomains(
      url);
}

// "Open in tab" keeps the page, but the tab's history tab helper attaches
// only then and does not record the page that is already loaded: add it
// here, like a link opened in a tab. Never in private windows.
void AddToHistory(content::WebContents* contents) {
  Profile* profile =
      Profile::FromBrowserContext(contents->GetBrowserContext());
  if (!profile || profile->IsOffTheRecord()) {
    return;
  }
  content::NavigationEntry* entry =
      contents->GetController().GetLastCommittedEntry();
  if (!entry || !entry->GetURL().SchemeIsHTTPOrHTTPS()) {
    return;
  }
  history::HistoryService* history = HistoryServiceFactory::GetForProfile(
      profile, ServiceAccessType::IMPLICIT_ACCESS);
  if (!history) {
    return;
  }
  history->AddPage(entry->GetURL(), base::Time::Now(),
                   history::SOURCE_BROWSED);
  if (!entry->GetTitle().empty()) {
    history->SetPageTitle(entry->GetURL(), entry->GetTitle());
  }
}

}  // namespace

bool ShowLinkPreview(content::WebContents* source, const GURL& url) {
  return LinkPreviewWindow::Show(source, url);
}

// static
bool LinkPreviewWindow::Show(content::WebContents* source, const GURL& url) {
  if (!source || !url.is_valid() || !url.SchemeIsHTTPOrHTTPS()) {
    return false;
  }
  Profile* profile = Profile::FromBrowserContext(source->GetBrowserContext());
  if (!profile || !IsLinkPreviewEnabled(profile->GetPrefs())) {
    return false;
  }
  // Only from a tab of a normal window: popups and app windows keep
  // Chromium's Alt+click.
  tabs::TabInterface* tab = tabs::TabInterface::MaybeGetFromContents(source);
  BrowserWindowInterface* browser =
      tab ? tab->GetBrowserWindowInterface() : nullptr;
  if (!browser || browser->GetType() != BrowserWindowInterface::TYPE_NORMAL) {
    return false;
  }
  BrowserView* browser_view = BrowserView::GetBrowserViewForBrowser(browser);
  if (!browser_view) {
    return false;
  }
  views::View* anchor = browser_view->GetContentsContainerViewFor(source);
  if (!anchor) {
    anchor = browser_view->contents_container();
  }
  if (!anchor || !anchor->GetWidget() || anchor->size().IsEmpty()) {
    return false;
  }

  if (g_open_preview) {
    g_open_preview->Close();
  }
  // Owns itself; see OnWidgetClosed().
  LinkPreviewWindow* preview = new LinkPreviewWindow(browser, source);
  g_open_preview = preview;
  preview->Init(anchor, url);
  return true;
}

LinkPreviewWindow::LinkPreviewWindow(BrowserWindowInterface* browser,
                                     content::WebContents* source)
    : browser_(browser->GetWeakPtr()), source_(source->GetWeakPtr()) {
  // A tab switch (keyboard shortcut, tab closed) leaves the card over a page
  // it does not belong to: close it.
  active_tab_subscription_ = browser->RegisterActiveTabDidChange(
      base::BindRepeating(&LinkPreviewWindow::OnActiveTabChanged,
                          base::Unretained(this)));
}

LinkPreviewWindow::~LinkPreviewWindow() {
  if (g_open_preview == this) {
    g_open_preview = nullptr;
  }
  Observe(nullptr);
  if (contents_) {
    contents_->SetDelegate(nullptr);
  }
  web_view_ = nullptr;
  host_label_ = nullptr;
  title_label_ = nullptr;
  widget_.reset();
  bubble_delegate_.reset();
  contents_.reset();
}

void LinkPreviewWindow::Init(views::View* anchor, const GURL& url) {
  content::WebContents* source = source_.get();
  content::WebContents::CreateParams params(source->GetBrowserContext());
  contents_ = content::WebContents::Create(params);
  contents_->SetDelegate(this);
  Observe(contents_.get());

  // Loaded like the link itself (same profile, the clicking page's origin as
  // initiator), with no referrer and no opener: a preview never tells the
  // site more than opening the link would (docs/SECURITY-SPEED-PLAN.md).
  content::NavigationController::LoadURLParams load_params(url);
  load_params.transition_type = ui::PAGE_TRANSITION_LINK;
  load_params.initiator_origin =
      source->GetPrimaryMainFrame()->GetLastCommittedOrigin();
  contents_->GetController().LoadURLWithParams(load_params);

  auto root = std::make_unique<views::View>();
  auto* layout = root->SetLayoutManager(std::make_unique<views::BoxLayout>(
      views::BoxLayout::Orientation::kVertical));
  root->AddChildView(CreateHeader());
  web_view_ = root->AddChildView(
      std::make_unique<views::WebView>(contents_->GetBrowserContext()));
  web_view_->SetWebContents(contents_.get());
  layout->SetFlexForView(web_view_, 1);
  root->SetPreferredSize(PreviewSize(anchor->size()));

  bubble_delegate_ = std::make_unique<views::BubbleDialogDelegate>(
      anchor, views::BubbleBorder::FLOAT, views::BubbleBorder::DIALOG_SHADOW);
  bubble_delegate_->SetButtons(
      static_cast<int>(ui::mojom::DialogButton::kNone));
  bubble_delegate_->SetShowTitle(false);
  bubble_delegate_->SetShowCloseButton(false);
  bubble_delegate_->set_margins(gfx::Insets());
  bubble_delegate_->set_corner_radius(kCornerRadius);
  bubble_delegate_->set_close_on_deactivate(true);
  bubble_delegate_->SetAccessibleTitle(l10n_util::GetStringFUTF16(
      IDS_ORBVERSE_LINK_PREVIEW_ACCESSIBLE_NAME, HostForDisplay(url)));
  bubble_delegate_->SetContentsView(std::move(root));
  bubble_delegate_->SetInitiallyFocusedView(web_view_);

  widget_ = views::BubbleDialogDelegate::CreateBubble(
      bubble_delegate_.get(),
      base::BindOnce(&LinkPreviewWindow::OnWidgetClosed,
                     weak_factory_.GetWeakPtr()));

  // The page is a native view on top of the card: clip its lower corners to
  // the card's 18 px radius (the header covers the upper ones).
  web_view_->holder()->SetNativeViewCornerRadii(
      gfx::RoundedCornersF(0, 0, kCornerRadius, kCornerRadius));

  AnimateIn();
  web_view_->RequestFocus();
}

std::unique_ptr<views::View> LinkPreviewWindow::CreateHeader() {
  auto header = std::make_unique<views::View>();
  auto* layout = header->SetLayoutManager(std::make_unique<views::BoxLayout>(
      views::BoxLayout::Orientation::kHorizontal,
      gfx::Insets::TLBR((kHeaderHeight - kButtonSize) / 2, 16,
                        (kHeaderHeight - kButtonSize) / 2, 6),
      8));
  layout->set_cross_axis_alignment(
      views::BoxLayout::CrossAxisAlignment::kCenter);
  layout->set_minimum_cross_axis_size(kButtonSize);

  // Site first, bright; the page title after it, gray (like the address bar:
  // domain bright, the rest gray).
  host_label_ = header->AddChildView(std::make_unique<views::Label>(
      std::u16string(), views::style::CONTEXT_LABEL,
      views::style::STYLE_EMPHASIZED));
  host_label_->SetHorizontalAlignment(gfx::ALIGN_LEFT);
  host_label_->SetElideBehavior(gfx::ELIDE_HEAD);

  title_label_ = header->AddChildView(std::make_unique<views::Label>(
      std::u16string(), views::style::CONTEXT_LABEL,
      views::style::STYLE_SECONDARY));
  title_label_->SetHorizontalAlignment(gfx::ALIGN_LEFT);
  title_label_->SetElideBehavior(gfx::ELIDE_TAIL);
  layout->SetFlexForView(title_label_, 1);

  // "Open in tab": soft filled pill with the Lucide external-link icon.
  auto open_button = std::make_unique<views::MdTextButton>(
      base::BindRepeating(&LinkPreviewWindow::OpenInTab,
                          base::Unretained(this)),
      l10n_util::GetStringUTF16(IDS_ORBVERSE_LINK_PREVIEW_OPEN_IN_TAB));
  open_button->SetStyle(ui::ButtonStyle::kTonal);
  open_button->SetImageModel(
      views::Button::STATE_NORMAL,
      ui::ImageModel::FromVectorIcon(kOrbverseLinkPreviewOpenIcon,
                                     ui::kColorIcon, kIconSize));
  header->AddChildView(std::move(open_button));

  // Close: round 32 px button, Lucide "x".
  auto close_button = views::CreateVectorImageButtonWithNativeTheme(
      base::BindRepeating(&LinkPreviewWindow::Close, base::Unretained(this)),
      vector_icons::kOrbverseXIcon, kIconSize);
  const std::u16string close_text =
      l10n_util::GetStringUTF16(IDS_ORBVERSE_LINK_PREVIEW_CLOSE);
  close_button->SetTooltipText(close_text);
  close_button->GetViewAccessibility().SetName(close_text);
  close_button->SetPreferredSize(gfx::Size(kButtonSize, kButtonSize));
  views::InstallCircleHighlightPathGenerator(close_button.get());
  header->AddChildView(std::move(close_button));

  return header;
}

void LinkPreviewWindow::UpdateHeader() {
  if (!contents_ || !host_label_ || !title_label_) {
    return;
  }
  const GURL& url = contents_->GetVisibleURL();
  const std::u16string host = HostForDisplay(url);
  host_label_->SetText(host);
  const std::u16string& title = contents_->GetTitle();
  const bool show_title = !title.empty() && title != host &&
                          title != base::UTF8ToUTF16(url.spec());
  title_label_->SetText(show_title ? title : std::u16string());
  if (bubble_delegate_) {
    bubble_delegate_->SetAccessibleTitle(l10n_util::GetStringFUTF16(
        IDS_ORBVERSE_LINK_PREVIEW_ACCESSIBLE_NAME, host));
  }
}

void LinkPreviewWindow::AnimateIn() {
  UpdateHeader();
  ui::Layer* layer = widget_ ? widget_->GetLayer() : nullptr;
  if (!layer || !gfx::Animation::ShouldRenderRichAnimation()) {
    // Reduced motion (Windows "Animation effects" off): appear at once.
    widget_->Show();
    return;
  }
  // Fade and scale in from 96 % around the card's centre, 150 ms ease-out.
  // The layer starts transparent, so the generic bubble entrance of
  // ui/0007 (fade + 6 px slide) steps aside for this one.
  layer->SetOpacity(0.0f);
  widget_->Show();
  const gfx::PointF center(layer->bounds().width() / 2.0f,
                           layer->bounds().height() / 2.0f);
  layer->SetTransform(gfx::TransformAboutPivot(
      center, gfx::Transform::MakeScale(kEntranceScale)));
  views::AnimationBuilder()
      .SetPreemptionStrategy(ui::LayerAnimator::IMMEDIATELY_SET_NEW_TARGET)
      .Once()
      .SetDuration(kEntranceDuration)
      .SetOpacity(layer, 1.0f, gfx::Tween::EASE_OUT)
      .SetTransform(layer, gfx::Transform(), gfx::Tween::EASE_OUT);
}

void LinkPreviewWindow::OpenInTab() {
  BrowserWindowInterface* browser = browser_.get();
  if (closing_ || !browser || !contents_) {
    return;
  }
  TabStripModel* tab_strip = browser->GetTabStripModel();
  if (!tab_strip) {
    return;
  }
  const int source_index =
      source_ ? tab_strip->GetIndexOfWebContents(source_.get())
              : TabStripModel::kNoTab;
  const int index = source_index == TabStripModel::kNoTab ? tab_strip->count()
                                                          : source_index + 1;

  AddToHistory(contents_.get());

  // Hand the same WebContents over: the page keeps its state. The tab strip
  // sets the browser as its delegate and attaches the tab features.
  web_view_->SetWebContents(nullptr);
  Observe(nullptr);
  contents_->SetDelegate(nullptr);
  std::unique_ptr<content::WebContents> contents = std::move(contents_);
  Close();
  tab_strip->InsertWebContentsAt(
      index, std::move(contents),
      AddTabTypes::ADD_ACTIVE | AddTabTypes::ADD_INHERIT_OPENER);
}

void LinkPreviewWindow::Close() {
  if (closing_) {
    return;
  }
  closing_ = true;
  if (g_open_preview == this) {
    g_open_preview = nullptr;
  }
  if (widget_ && !widget_->IsClosed()) {
    widget_->Close();
  }
}

void LinkPreviewWindow::OnWidgetClosed(views::Widget::ClosedReason reason) {
  closing_ = true;
  if (g_open_preview == this) {
    g_open_preview = nullptr;
  }
  // The widget is closed synchronously (CreateBubble(delegate, on_close) uses
  // Widget::MakeCloseSynchronous): nothing closes it unless this callback
  // does. Hide it now and destroy it, with the page, on the next task: this
  // can run inside a click handler of the card's own buttons.
  if (widget_) {
    widget_->Hide();
  }
  base::SequencedTaskRunner::GetCurrentDefault()->DeleteSoon(FROM_HERE, this);
}

void LinkPreviewWindow::OnActiveTabChanged(BrowserWindowInterface* browser) {
  Close();
}

content::WebContents* LinkPreviewWindow::OpenURLFromTab(
    content::WebContents* source,
    const content::OpenURLParams& params,
    base::OnceCallback<void(content::NavigationHandle&)>
        navigation_handle_callback) {
  if (params.disposition == ui::mojom::WindowOpenDisposition::kCurrentTab) {
    content::NavigationController::LoadURLParams load_params(params);
    base::WeakPtr<content::NavigationHandle> handle =
        source->GetController().LoadURLWithParams(load_params);
    if (navigation_handle_callback && handle) {
      std::move(navigation_handle_callback).Run(*handle);
    }
    return source;
  }
  // Ctrl+click, middle click and Shift+click in the preview: a new tab or
  // window of this browser, as from the page underneath.
  BrowserWindowInterface* browser = browser_.get();
  if (browser &&
      (params.disposition ==
           ui::mojom::WindowOpenDisposition::kNewForegroundTab ||
       params.disposition ==
           ui::mojom::WindowOpenDisposition::kNewBackgroundTab ||
       params.disposition == ui::mojom::WindowOpenDisposition::kNewWindow)) {
    browser->OpenGURL(params.url, params.disposition);
  }
  return nullptr;
}

bool LinkPreviewWindow::HandleKeyboardEvent(
    content::WebContents* source,
    const input::NativeWebKeyboardEvent& event) {
  // Esc the page did not use closes the preview.
  if (event.GetType() == blink::WebInputEvent::Type::kRawKeyDown &&
      event.windows_key_code == ui::VKEY_ESCAPE) {
    Close();
    return true;
  }
  // Everything else goes to the card's own accelerators only: browser
  // shortcuts (Ctrl+W, Ctrl+R, ...) must not act on the tab underneath.
  return widget_ && unhandled_keyboard_event_handler_.HandleKeyboardEvent(
                        event, widget_->GetFocusManager());
}

bool LinkPreviewWindow::IsWebContentsCreationOverridden(
    content::RenderFrameHost* opener,
    content::SiteInstance* source_site_instance,
    content::mojom::WindowContainerType window_container_type,
    const GURL& opener_url,
    const std::string& frame_name,
    const GURL& target_url) {
  // No new windows from a preview (window.open, target=_blank): content does
  // not know about user gestures here and the preview has no popup blocker.
  // "Open in tab" first, then the page behaves as usual.
  return true;
}

void LinkPreviewWindow::CloseContents(content::WebContents* source) {
  Close();
}

bool LinkPreviewWindow::CanEnterFullscreenModeForTab(
    content::RenderFrameHost* requesting_frame) {
  return false;
}

bool LinkPreviewWindow::ShowOrbverseLinkPreview(content::WebContents* source,
                                                const GURL& url) {
  // Alt+click inside the preview shows that link in the same card.
  if (!contents_ || source != contents_.get() ||
      !url.SchemeIsHTTPOrHTTPS()) {
    return false;
  }
  content::NavigationController::LoadURLParams load_params(url);
  load_params.transition_type = ui::PAGE_TRANSITION_LINK;
  load_params.initiator_origin =
      source->GetPrimaryMainFrame()->GetLastCommittedOrigin();
  source->GetController().LoadURLWithParams(load_params);
  return true;
}

void LinkPreviewWindow::PrimaryPageChanged(content::Page& page) {
  UpdateHeader();
}

void LinkPreviewWindow::TitleWasSet(content::NavigationEntry* entry) {
  UpdateHeader();
}

}  // namespace orbverse::link_preview
