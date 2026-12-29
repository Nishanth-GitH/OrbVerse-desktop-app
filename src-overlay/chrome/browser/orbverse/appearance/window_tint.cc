// Copyright (c) 2026 The ORBVERSE Project. All rights reserved.
// Proprietary and confidential. Use, copying or distribution requires
// written permission. See the LICENSE file.

#include "chrome/browser/orbverse/appearance/window_tint.h"

#include <array>
#include <optional>

#include "chrome/browser/themes/theme_service.h"
#include "third_party/skia/include/core/SkColor.h"
#include "ui/base/mojom/themes.mojom.h"

namespace orbverse::appearance {

namespace {

// Same values as AppearanceHandler's kOrbverseTints (webui/0013): the dark
// tab-group hues of docs/DESIGN.md 1.1.
constexpr std::array<SkColor, kWindowTintCount> kTints = {
    SkColorSetRGB(0xA8, 0xA8, 0xA8),  // Grey
    SkColorSetRGB(0x7F, 0xB0, 0xFF),  // Blue
    SkColorSetRGB(0xFF, 0x8A, 0x80),  // Red
    SkColorSetRGB(0xE9, 0xC4, 0x6A),  // Yellow
    SkColorSetRGB(0x7F, 0xD1, 0xA0),  // Green
    SkColorSetRGB(0xF2, 0x9A, 0xC0),  // Pink
    SkColorSetRGB(0xBF, 0xA2, 0xFF),  // Purple
    SkColorSetRGB(0x74, 0xD3, 0xDC),  // Cyan
    SkColorSetRGB(0xF2, 0xA2, 0x68),  // Orange
};

}  // namespace

int GetWindowTint(const ThemeService& theme_service) {
  const std::optional<SkColor> color = theme_service.GetUserColor();
  if (!color.has_value()) {
    return 0;
  }
  for (int i = 1; i < kWindowTintCount; ++i) {
    if (SkColorSetA(*color, SK_AlphaOPAQUE) == kTints[i]) {
      return i;
    }
  }
  return 0;
}

void SetWindowTint(ThemeService& theme_service, int index) {
  if (index <= 0 || index >= kWindowTintCount) {
    theme_service.UseDefaultTheme();
    return;
  }
  theme_service.SetUserColorAndBrowserColorVariant(
      kTints[index], ui::mojom::BrowserColorVariant::kTonalSpot);
}

}  // namespace orbverse::appearance
