// Copyright (c) 2026 The ORBVERSE Project. All rights reserved.
// Proprietary and confidential. Use, copying or distribution requires
// written permission. See the LICENSE file.

#include "chrome/browser/orbverse/security/query_filter/query_filter.h"

#include <string>
#include <string_view>
#include <vector>

#include "base/containers/fixed_flat_set.h"
#include "base/strings/string_split.h"
#include "base/strings/string_util.h"
#include "net/base/registry_controlled_domains/registry_controlled_domain.h"
#include "url/gurl.h"

namespace orbverse::query_filter {

namespace {

// Click and e-mail identifiers that exist to link a visit to a person or an ad
// click across sites. Not campaign labels (utm_*), not functional parameters.
constexpr auto kGlobalParams = base::MakeFixedFlatSet<std::string_view>({
    "__hsfp",       // HubSpot
    "__hssc",       // HubSpot
    "__hstc",       // HubSpot
    "__s",          // Drip
    "_hsenc",       // HubSpot e-mail
    "_hsmi",        // HubSpot e-mail
    "_openstat",    // Yandex Openstat
    "dclid",        // Google Display & Video 360
    "fbclid",       // Facebook / Meta
    "gbraid",       // Google Ads (iOS)
    "gclid",        // Google Ads
    "gclsrc",       // Google Ads
    "igshid",       // Instagram share
    "mc_eid",       // Mailchimp subscriber id
    "mkt_tok",      // Marketo e-mail
    "msclkid",      // Microsoft Advertising
    "oly_anon_id",  // Omeda
    "oly_enc_id",   // Omeda
    "rb_clickid",   // Rakuten
    "ss_email_id",  // Squarespace e-mail
    "ttclid",       // TikTok Ads
    "twclid",       // X / Twitter Ads
    "vero_id",      // Vero e-mail
    "wbraid",       // Google Ads (web-to-app)
    "wickedid",     // Wicked Reports
    "yclid",        // Yandex Direct
});

// Parameters that are only identifiers on specific sites (registrable domain).
struct SiteParam {
  std::string_view site;
  std::string_view param;
};
constexpr SiteParam kSiteParams[] = {
    {"twitter.com", "ref_src"},
    {"x.com", "ref_src"},
    {"twitter.com", "ref_url"},
    {"x.com", "ref_url"},
};

bool IsUtmParam(std::string_view key) {
  return base::StartsWith(key, "utm_", base::CompareCase::SENSITIVE);
}

}  // namespace

std::optional<GURL> StripTrackingParams(const GURL& url, bool strip_utm) {
  if (!url.is_valid() || !url.SchemeIsHTTPOrHTTPS() || !url.has_query()) {
    return std::nullopt;
  }
  const std::string site =
      net::registry_controlled_domains::GetDomainAndRegistry(
          url, net::registry_controlled_domains::INCLUDE_PRIVATE_REGISTRIES);

  const std::string query(url.query());
  std::vector<std::string_view> kept;
  bool removed = false;
  for (std::string_view part : base::SplitStringPiece(
           query, "&", base::KEEP_WHITESPACE, base::SPLIT_WANT_ALL)) {
    const std::string_view key = part.substr(0, part.find('='));
    bool strip = !key.empty() && kGlobalParams.contains(key);
    if (!strip && strip_utm && IsUtmParam(key)) {
      strip = true;
    }
    if (!strip && !key.empty()) {
      for (const SiteParam& sp : kSiteParams) {
        if (sp.site == site && sp.param == key) {
          strip = true;
          break;
        }
      }
    }
    if (strip) {
      removed = true;
    } else {
      kept.push_back(part);
    }
  }
  if (!removed) {
    return std::nullopt;
  }

  GURL::Replacements replacements;
  const std::string new_query = base::JoinString(kept, "&");
  if (new_query.empty()) {
    replacements.ClearQuery();
  } else {
    replacements.SetQueryStr(new_query);
  }
  return url.ReplaceComponents(replacements);
}

}  // namespace orbverse::query_filter
