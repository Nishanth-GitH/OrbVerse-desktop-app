// Copyright (c) 2026 The ORBVERSE Project. All rights reserved.
// Proprietary and confidential. Use, copying or distribution requires
// written permission. See the LICENSE file.

#ifndef THIRD_PARTY_BLINK_PUBLIC_WEB_WEB_ORBVERSE_FARBLING_H_
#define THIRD_PARTY_BLINK_PUBLIC_WEB_WEB_ORBVERSE_FARBLING_H_

#include <cstdint>
#include <string>
#include <vector>

#include "third_party/blink/public/platform/web_common.h"

namespace blink {

// Entry point for the embedder (chrome/renderer) to configure Orbverse
// fingerprinting protection ("farbling", docs/SECURITY-SPEED-PLAN.md §7) in
// this renderer process. The browser sends the configuration of the
// process's profile (chrome::mojom::RendererConfiguration); it applies to
// every document and worker of the process from then on. Thread-safe.
class BLINK_EXPORT WebOrbverseFarbling {
 public:
  // Values of the profile pref orbverse.security.fingerprinting_level.
  enum class Level : int32_t {
    kOff = 0,
    kStandard = 1,
    kStrict = 2,
  };

  // `session_key_*`: random 128-bit key of the profile's browsing session
  // (new on every browser start, separate for private windows). Values are
  // derived per top-level site from it, so they are stable within a site for
  // the session and differ between sites and sessions.
  // `sites_off`: registrable domains (eTLD+1, or the host when there is none)
  // where the user turned fingerprinting protection off, as stored by
  // chrome/browser/orbverse/protections.
  static void Configure(uint64_t session_key_high,
                        uint64_t session_key_low,
                        Level level,
                        const std::vector<std::string>& sites_off);

  WebOrbverseFarbling() = delete;
};

}  // namespace blink

#endif  // THIRD_PARTY_BLINK_PUBLIC_WEB_WEB_ORBVERSE_FARBLING_H_
