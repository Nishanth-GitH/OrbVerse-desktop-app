// Copyright (c) 2026 The ORBVERSE Project. All rights reserved.
// Proprietary and confidential. Use, copying or distribution requires
// written permission. See the LICENSE file.

#ifndef CHROME_BROWSER_UI_VIEWS_ORBVERSE_COMMAND_BAR_COMMAND_BAR_STYLE_H_
#define CHROME_BROWSER_UI_VIEWS_ORBVERSE_COMMAND_BAR_COMMAND_BAR_STYLE_H_

#include "ui/color/color_id.h"
#include "ui/gfx/font.h"
#include "ui/gfx/font_list.h"

// Command bar metrics and tokens (docs/FEATURES-EXTRAS-PLAN.md 1.3). Colours
// are the Material system ids that the Orbverse mixer (theme/0001) maps to the
// design tokens, so light, dark and the window tint (ui/0012) follow:
// pop = the bubble background, sel = kColorSysSurfaceContainerHighest,
// ink = kColorSysOnSurface, dim = kColorSysOnSurfaceSubtle.
namespace orbverse::command_bar::style {

inline constexpr ui::ColorId kSel = ui::kColorSysSurfaceContainerHighest;
inline constexpr ui::ColorId kInk = ui::kColorSysOnSurface;
inline constexpr ui::ColorId kDim = ui::kColorSysOnSurfaceSubtle;

inline constexpr int kMaxWidth = 600;
inline constexpr int kMaxHeight = 560;
inline constexpr int kCardPadding = 8;
inline constexpr int kCardRadius = 18;
inline constexpr int kFieldHeight = 44;
inline constexpr int kRowHeight = 36;
inline constexpr int kRowRadius = 10;
inline constexpr int kFooterHeight = 32;
inline constexpr int kIconSize = 16;
inline constexpr int kEnterIconSize = 14;

// The default UI font is 12 px on Windows (9 pt Segoe UI, or Geist where
// ui/0001 installs it), so sizes are deltas from it.
inline gfx::FontList TextFont(int size_px) {
  gfx::FontList base;
  return base.DeriveWithSizeDelta(size_px - base.GetFontSize());
}

inline gfx::FontList MonoFont() {
  return gfx::FontList("Geist Mono, Consolas, 12px");
}

}  // namespace orbverse::command_bar::style

#endif  // CHROME_BROWSER_UI_VIEWS_ORBVERSE_COMMAND_BAR_COMMAND_BAR_STYLE_H_
