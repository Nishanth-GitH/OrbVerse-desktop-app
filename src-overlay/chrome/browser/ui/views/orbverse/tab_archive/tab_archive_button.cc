// Copyright (c) 2026 The ORBVERSE Project. All rights reserved.
// Proprietary and confidential. Use, copying or distribution requires
// written permission. See the LICENSE file.

#include "chrome/browser/ui/views/orbverse/tab_archive/tab_archive_button.h"

#include <algorithm>
#include <memory>
#include <utility>

#include "base/functional/bind.h"
#include "chrome/browser/orbverse/tab_archive/tab_archive_commands.h"
#include "chrome/browser/orbverse/tab_archive/tab_archive_service_factory.h"
#include "chrome/browser/orbverse/tab_archive/tab_archive_window_controller.h"
#include "chrome/browser/orbverse/workspaces/workspace_service_factory.h"
#include "chrome/browser/profiles/profile.h"
#include "chrome/browser/ui/browser_window/public/browser_window_interface.h"
#include "chrome/browser/ui/layout_constants.h"
#include "chrome/browser/ui/views/orbverse/tab_archive/tab_archive_style.h"
#include "chrome/browser/ui/views/orbverse/tab_archive/tab_archive_view_hooks.h"
#include "chrome/grit/generated_resources.h"
#include "components/vector_icons/vector_icons.h"
#include "cc/paint/paint_flags.h"
#include "ui/base/l10n/l10n_util.h"
#include "ui/base/metadata/metadata_impl_macros.h"
#include "ui/color/color_provider.h"
#include "ui/gfx/animation/animation.h"
#include "ui/gfx/canvas.h"
#include "ui/gfx/geometry/insets.h"
#include "ui/gfx/geometry/point_f.h"
#include "ui/gfx/geometry/rect_f.h"
#include "ui/gfx/paint_vector_icon.h"
#include "ui/views/accessibility/view_accessibility.h"
#include "ui/views/controls/focus_ring.h"
#include "ui/views/controls/highlight_path_generator.h"
#include "ui/views/layout/flex_layout_types.h"
#include "ui/views/layout/layout_types.h"
#include "ui/views/view_class_properties.h"

namespace orbverse::tab_archive {

TabArchiveButton::TabArchiveButton(
    BrowserWindowInterface* browser,
    TabArchiveService* service,
    workspaces::WorkspaceService* workspace_service)
    : browser_(browser->GetWeakPtr()), service_(service) {
  // base::Unretained: the callback is owned by this button.
  SetCallback(base::BindRepeating(&TabArchiveButton::OnPressed,
                                  base::Unretained(this)));
  SetID(kTabArchiveButtonViewId);
  SetTooltipText(l10n_util::GetStringUTF16(IDS_ORB_TAB_ARCHIVE_BUTTON_TOOLTIP));
  views::InstallCircleHighlightPathGenerator(this);
  views::FocusRing::Install(this);
  dot_animation_.SetSlideDuration(base::Milliseconds(style::kDotFadeMs));
  archive_observation_.Observe(service);
  if (workspace_service) {
    workspace_observation_.Observe(workspace_service);
  }
  Refresh();
  // Jump to the first state; later changes fade.
  dot_animation_.Reset(has_dot_ ? 1.0 : 0.0);
}

TabArchiveButton::~TabArchiveButton() = default;

void TabArchiveButton::Refresh() {
  const std::string workspace =
      browser_ ? TabArchiveWindowController::GetWorkspaceKeyFor(browser_.get())
               : std::string();
  const size_t count = service_->CountForWorkspace(workspace);
  const bool dot = count > 0 && service_->HasUnseen(workspace);
  if (dot != has_dot_) {
    has_dot_ = dot;
    if (gfx::Animation::ShouldRenderRichAnimation()) {
      dot ? dot_animation_.Show() : dot_animation_.Hide();
    } else {
      dot_animation_.Reset(dot ? 1.0 : 0.0);
    }
    SchedulePaint();
  }
  GetViewAccessibility().SetName(l10n_util::GetStringUTF16(
      dot ? IDS_ORB_TAB_ARCHIVE_BUTTON_ACCNAME_NEW
          : IDS_ORB_TAB_ARCHIVE_BUTTON_ACCNAME));
  const bool visible = count > 0;
  if (visible != GetVisible()) {
    SetVisible(visible);
  }
}

gfx::Size TabArchiveButton::CalculatePreferredSize(
    const views::SizeBounds& available_size) const {
  return gfx::Size(style::kButtonSize, style::kButtonSize);
}

void TabArchiveButton::UpdateIcon() {
  const ui::ColorProvider* colors = GetColorProvider();
  if (!colors) {
    return;
  }
  const bool hot =
      GetState() == STATE_HOVERED || GetState() == STATE_PRESSED;
  icon_ = gfx::CreateVectorIcon(vector_icons::kOrbverseArchiveIcon,
                                style::kButtonIconSize,
                                colors->GetColor(hot ? style::kInk
                                                     : style::kDim));
}

void TabArchiveButton::OnThemeChanged() {
  views::Button::OnThemeChanged();
  UpdateIcon();
  SchedulePaint();
}

void TabArchiveButton::StateChanged(ButtonState old_state) {
  views::Button::StateChanged(old_state);
  UpdateIcon();
  SchedulePaint();
}

void TabArchiveButton::AddedToWidget() {
  views::Button::AddedToWidget();
  // The window's workspace binding is known by now.
  Refresh();
}

void TabArchiveButton::PaintButtonContents(gfx::Canvas* canvas) {
  const ui::ColorProvider* colors = GetColorProvider();
  if (!colors) {
    return;
  }
  const gfx::RectF bounds(GetLocalBounds());
  const gfx::PointF center = bounds.CenterPoint();
  const float radius = std::min(bounds.width(), bounds.height()) / 2.0f;

  // Hover / pressed: a `sel` circle, as the toolbar buttons.
  if (GetState() == STATE_HOVERED || GetState() == STATE_PRESSED) {
    cc::PaintFlags fill;
    fill.setAntiAlias(true);
    fill.setColor(colors->GetColor(style::kSel));
    canvas->DrawCircle(center, radius, fill);
  }

  if (!icon_.isNull()) {
    canvas->DrawImageInt(icon_, (width() - icon_.width()) / 2,
                         (height() - icon_.height()) / 2);
  }

  // The "new archived tabs" dot at the icon's top-right corner.
  const double dot_opacity = dot_animation_.GetCurrentValue();
  if (dot_opacity > 0) {
    const float dot_radius = style::kDotDiameter / 2.0f;
    const gfx::PointF dot_center(
        center.x() + style::kButtonIconSize / 2.0f - 1,
        center.y() - style::kButtonIconSize / 2.0f + 1);
    cc::PaintFlags dot;
    dot.setAntiAlias(true);
    dot.setColor(SkColorSetA(style::kAccent,
                             static_cast<U8CPU>(dot_opacity * 0xFF)));
    canvas->DrawCircle(dot_center, dot_radius, dot);
  }
}

void TabArchiveButton::OnPressed() {
  if (browser_) {
    ShowTabArchivePanel(browser_.get());
  }
}

void TabArchiveButton::OnTabArchiveChanged() {
  Refresh();
}

void TabArchiveButton::OnWorkspacesChanged() {
  // The window may now show another workspace (switch, unbind).
  Refresh();
}

BEGIN_METADATA(TabArchiveButton)
END_METADATA

std::unique_ptr<views::View> CreateTabArchiveButton(
    BrowserWindowInterface* browser,
    ArchiveButtonPlacement placement) {
  if (!browser ||
      browser->GetType() != BrowserWindowInterface::Type::TYPE_NORMAL) {
    return nullptr;
  }
  Profile* profile = browser->GetProfile();
  if (!profile || !profile->IsRegularProfile()) {
    return nullptr;
  }
  TabArchiveService* service = TabArchiveServiceFactory::GetForProfile(profile);
  if (!service) {
    return nullptr;
  }
  auto button = std::make_unique<TabArchiveButton>(
      browser, service,
      workspaces::WorkspaceServiceFactory::GetForProfile(profile));
  if (placement == ArchiveButtonPlacement::kHorizontalStrip) {
    // Same top as the 32 px tab pills (4 px from the top of the strip), a
    // 4 px gap on both sides.
    const int padding = GetLayoutConstant(LayoutConstant::kTabStripPadding);
    button->SetProperty(views::kMarginsKey,
                        gfx::Insets::TLBR(padding, padding, 0, padding));
    button->SetProperty(views::kCrossAxisAlignmentKey,
                        views::LayoutAlignment::kStart);
  }
  return button;
}

}  // namespace orbverse::tab_archive
