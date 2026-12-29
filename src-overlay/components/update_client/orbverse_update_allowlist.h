// Copyright (c) 2026 The ORBVERSE Project. All rights reserved.
// Proprietary and confidential. Use, copying or distribution requires
// written permission. See the LICENSE file.

#ifndef COMPONENTS_UPDATE_CLIENT_ORBVERSE_UPDATE_ALLOWLIST_H_
#define COMPONENTS_UPDATE_CLIENT_ORBVERSE_UPDATE_ALLOWLIST_H_

// Orbverse: the ONLY components that may reach Google's component update
// server, and the server's address (docs/WIDEVINE.md).
//
// ungoogled-chromium turns every update check into a no-op
// (block-requests.patch, UpdateCheckerImpl::CheckForUpdates) and rewrites the
// update server URL to an unresolvable host at build time (domain
// substitution of components/component_updater/
// component_updater_url_constants.cc). Orbverse re-opens exactly one path:
// the Widevine CDM component, so protected video (Netflix, Prime Video,
// Disney+ Hotstar, Spotify...) can play. Every other component stays blocked.
//
// The URL lives in THIS file on purpose: domain substitution only rewrites
// files listed in domain_substitution.list, and this file (new in Orbverse)
// is not listed. scripts/test_widevine.py fails if it ever is, or if the URL
// or the allowlist changes without that test being updated. Review any edit
// here as a privacy change.
//
// Header-only so update_client, component_updater and chrome can share it
// without new GN dependencies (listed in //components/update_client).

#include <algorithm>
#include <array>
#include <string_view>

namespace update_client {

// Widevine Content Decryption Module (CRX id of
// chrome/browser/component_updater/widevine_cdm_component_installer.cc).
inline constexpr std::string_view kOrbverseWidevineCdmAppId =
    "oimompecagnajdejgnnjijobebaeigek";

// Components allowed to check for updates. Keep this list minimal.
inline constexpr std::array<std::string_view, 1> kOrbverseAllowedUpdateApps = {
    kOrbverseWidevineCdmAppId,
};

// Google's component update endpoint (protocol 4 JSON, CUP-signed). HTTPS
// only: Orbverse never uses the plain-HTTP fallback upstream allows.
inline constexpr char kOrbverseComponentUpdateUrl[] =
    "https://update.googleapis.com/service/update2/json";

// True if `app_id` may be sent to the update server.
inline bool IsOrbverseUpdateAllowed(std::string_view app_id) {
  return std::ranges::find(kOrbverseAllowedUpdateApps, app_id) !=
         kOrbverseAllowedUpdateApps.end();
}

}  // namespace update_client

#endif  // COMPONENTS_UPDATE_CLIENT_ORBVERSE_UPDATE_ALLOWLIST_H_
