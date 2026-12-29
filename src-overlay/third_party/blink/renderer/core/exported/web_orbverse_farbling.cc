// Copyright (c) 2026 The ORBVERSE Project. All rights reserved.
// Proprietary and confidential. Use, copying or distribution requires
// written permission. See the LICENSE file.

#include "third_party/blink/public/web/web_orbverse_farbling.h"

#include <string>
#include <vector>

#include "third_party/blink/renderer/core/orbverse/orbverse_farbling.h"

namespace blink {

// static
void WebOrbverseFarbling::Configure(uint64_t session_key_high,
                                    uint64_t session_key_low,
                                    Level level,
                                    const std::vector<std::string>& sites_off) {
  OrbverseFarbling::Level core_level = OrbverseFarbling::Level::kStandard;
  switch (level) {
    case Level::kOff:
      core_level = OrbverseFarbling::Level::kOff;
      break;
    case Level::kStandard:
      core_level = OrbverseFarbling::Level::kStandard;
      break;
    case Level::kStrict:
      core_level = OrbverseFarbling::Level::kStrict;
      break;
  }
  OrbverseFarbling::Configure(session_key_high, session_key_low, core_level,
                              sites_off);
}

}  // namespace blink
