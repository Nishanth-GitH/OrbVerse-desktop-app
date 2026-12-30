// Copyright (c) 2026 The ORBVERSE Project. All rights reserved.
// Proprietary and confidential. Use, copying or distribution requires
// written permission. See the LICENSE file.

#ifndef CHROME_BROWSER_UI_VIEWS_ORBVERSE_TAB_ARCHIVE_TAB_ARCHIVE_STYLE_H_
#define CHROME_BROWSER_UI_VIEWS_ORBVERSE_TAB_ARCHIVE_TAB_ARCHIVE_STYLE_H_

#include "third_party/skia/include/core/SkColor.h"
#include "ui/color/color_id.h"
#include "ui/gfx/font.h"
#include "ui/gfx/font_list.h"

// Tab archive metrics and tokens (docs/TAB-ARCHIVE.md "Design",
// docs/DESIGN.md 1). Colours are the Material system ids the Orbverse mixer
// (theme/0001) maps to the design tokens, so light, dark and the window tint
// follow: pop = the bubble background, sel = kColorSysSurfaceContainerHighest,
// ink = kColorSysOnSurface, dim = kColorSysOnSurfaceSubtle. Same mapping as
// the command bar.
namespace orbverse::tab_archive::style {

inline constexpr ui::ColorId kSel = ui::kColorSysSurfaceContainerHighest;
inline constexpr ui::ColorId kInk = ui::kColorSysOnSurface;
inline constexpr ui::ColorId kDim = ui::kColorSysOnSurfaceSubtle;
// The Orbverse ring blue (design/logo): only the "new archived tabs" dot.
inline constexpr SkColor kAccent = SkColorSetRGB(0x0E, 0x7A, 0xFF);

// Button in the tab strip: 32 px, fully round, 16 px Lucide "archive".
inline constexpr int kButtonSize = 32;
inline constexpr int kButtonIconSize = 16;
inline constexpr int kDotDiameter = 6;
// Dot fade in/out; none under reduced motion.
inline constexpr int kDotFadeMs = 150;

// Panel: a pop card, radius 18, padding 8.
inline constexpr int kPanelWidth = 360;
inline constexpr int kPanelMaxListHeight = 420;
inline constexpr int kCardPadding = 8;
inline constexpr int kCardRadius = 18;
inline constexpr int kFieldHeight = 34;
inline constexpr int kRowHeight = 36;
inline constexpr int kRowRadius = 10;
inline constexpr int kIconSize = 16;
inline constexpr int kCloseIconSize = 14;
inline constexpr int kFooterButtonHeight = 32;

// Teaching card: prompt-card metrics (radius 18, padding 18).
inline constexpr int kTeachingWidth = 320;
inline constexpr int kTeachingPadding = 18;

// The default UI font is 12 px on Windows (9 pt Segoe UI, or Geist where
// ui/0001 installs it), so sizes are deltas from it.
inline gfx::FontList TextFont(int size_px) {
  gfx::FontList base;
  return base.DeriveWithSizeDelta(size_px - base.GetFontSize());
}

}  // namespace orbverse::tab_archive::style

#endif  // CHROME_BROWSER_UI_VIEWS_ORBVERSE_TAB_ARCHIVE_TAB_ARCHIVE_STYLE_H_
