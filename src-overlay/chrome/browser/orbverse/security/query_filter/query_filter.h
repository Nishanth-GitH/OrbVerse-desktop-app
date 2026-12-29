// Copyright (c) 2026 The ORBVERSE Project. All rights reserved.
// Proprietary and confidential. Use, copying or distribution requires
// written permission. See the LICENSE file.

#ifndef CHROME_BROWSER_ORBVERSE_SECURITY_QUERY_FILTER_QUERY_FILTER_H_
#define CHROME_BROWSER_ORBVERSE_SECURITY_QUERY_FILTER_QUERY_FILTER_H_

#include <optional>

class GURL;

namespace orbverse::query_filter {

// Tracking-parameter ("link decoration") stripping, docs/SECURITY-SPEED-PLAN.md
// §6.5. The list of parameter names was compiled by Orbverse from public
// documentation of the ad/analytics platforms that add them; it is not copied
// from another browser's list. Parameter names are case-sensitive and matched
// exactly on the raw (not percent-decoded) query key.
//
// Returns `url` without known cross-site tracking parameters, or std::nullopt
// if nothing was removed (or `url` is not http/https). `strip_utm` also removes
// utm_* campaign parameters (Strict). Order and encoding of the other
// parameters are kept; the fragment is kept.
std::optional<GURL> StripTrackingParams(const GURL& url, bool strip_utm);

}  // namespace orbverse::query_filter

#endif  // CHROME_BROWSER_ORBVERSE_SECURITY_QUERY_FILTER_QUERY_FILTER_H_
