// Copyright (c) 2026 The ORBVERSE Project. All rights reserved.
// Proprietary and confidential. Use, copying or distribution requires
// written permission. See the LICENSE file.

#ifndef CHROME_BROWSER_ORBVERSE_APPEARANCE_WINDOW_TINT_H_
#define CHROME_BROWSER_ORBVERSE_APPEARANCE_WINDOW_TINT_H_

class ThemeService;

namespace orbverse::appearance {

// The window colours, in the order Settings, Appearance, Colour and the
// Welcome page show them: 0 Grey (no user colour, the plain Orbverse
// palette), 1 Blue, 2 Red, 3 Yellow, 4 Green, 5 Pink, 6 Purple, 7 Cyan,
// 8 Orange.
inline constexpr int kWindowTintCount = 9;

// The index of the current window colour, 0 when no Orbverse colour is set.
int GetWindowTint(const ThemeService& theme_service);

// Grey calls UseDefaultTheme(); a hue calls
// SetUserColorAndBrowserColorVariant(hue, kTonalSpot), which the Orbverse
// colour mixer (ui/0012) tints from. Out-of-range values mean Grey.
void SetWindowTint(ThemeService& theme_service, int index);

}  // namespace orbverse::appearance

#endif  // CHROME_BROWSER_ORBVERSE_APPEARANCE_WINDOW_TINT_H_
