// Copyright 2026 The Orbverse Project. All rights reserved.
// Use of this source code is governed by a BSD-style license that can be
// found in the LICENSE file.

#ifndef COMPONENTS_ORBVERSE_ADBLOCK_CORE_ADBLOCK_TYPES_H_
#define COMPONENTS_ORBVERSE_ADBLOCK_CORE_ADBLOCK_TYPES_H_

#include <cstdint>
#include <string>
#include <vector>

namespace orbverse_adblock {

// Blocking mode (docs/ADBLOCK-PLAN.md 3.2). Stored as int in prefs.
enum class Mode : int {
  kStandard = 0,
  kAggressive = 1,
};

// Mode stored per site: follow the global mode, or override it.
enum class SiteMode : int {
  kDefault = -1,
  kStandard = 0,
  kAggressive = 1,
};

// What the panel counts a block as (docs/ADBLOCK-PLAN.md 4.3).
enum class Category : int {
  kAd = 0,
  kTracker = 1,
  kCookieNotice = 2,
  kHarmful = 3,
};

// A name the request's host is a CNAME of (CNAME uncloaking,
// chrome/browser/orbverse/adblock/adblock_cname_resolver.h): the request URL
// with the host replaced, checked as a third-party request.
struct CnameAlias {
  std::string url;
  std::string host;
};

// One network request, as the browser sees it.
struct RequestInfo {
  RequestInfo();
  RequestInfo(const RequestInfo&);
  RequestInfo& operator=(const RequestInfo&);
  ~RequestInfo();

  std::string url;
  std::string host;
  // Host of the top-level page (falls back to the initiator).
  std::string source_host;
  // ABP request type ("script", "image", "sub_frame", "document", ...).
  std::string request_type;
  // Lower-case HTTP method.
  std::string method = "get";
  bool third_party = false;
  // Hidden names of `host` (first-party subdomains only; empty if none or
  // not known yet). Checked only if the request itself matched nothing.
  std::vector<CnameAlias> cname_aliases;
};

// Engine decision for one request.
struct CheckResult {
  CheckResult();
  CheckResult(const CheckResult&);
  CheckResult& operator=(const CheckResult&);
  CheckResult(CheckResult&&);
  CheckResult& operator=(CheckResult&&);
  ~CheckResult();

  // Fail the request with net::ERR_BLOCKED_BY_CLIENT.
  bool block = false;
  // A blocking rule matched (maybe cancelled by an exception or the mode).
  bool matched = false;
  bool important = false;
  // `data:` URL to answer with instead of loading (`$redirect`), or empty.
  std::string redirect;
  // URL without tracking parameters (`$removeparam`), or empty.
  std::string rewritten_url;
  // Extra Content-Security-Policy for a document or frame response (`$csp`
  // rules), or empty. Only filled for "document" / "sub_frame" requests.
  std::string csp;
  // Id of the catalog list the rule came from, or empty (custom rules, or
  // unknown).
  std::string list_id;
  bool from_custom = false;
  // The list is a security (phishing / malware) list: it still applies when
  // the user turned ads off for the site (docs/SECURITY-SPEED-PLAN.md 12.3).
  bool security = false;
  // The block came from a CNAME alias of the host, not from the host.
  bool cname = false;
  Category category = Category::kAd;
};

// Cosmetic filtering resources for one document.
struct CosmeticPayload {
  CosmeticPayload();
  CosmeticPayload(const CosmeticPayload&);
  CosmeticPayload& operator=(const CosmeticPayload&);
  CosmeticPayload(CosmeticPayload&&);
  CosmeticPayload& operator=(CosmeticPayload&&);
  ~CosmeticPayload();

  std::vector<std::string> hide_selectors;
  std::vector<std::string> procedural_actions;
  std::vector<std::string> exceptions;
  std::string scriptlets;
  bool generichide = false;
};

}  // namespace orbverse_adblock

#endif  // COMPONENTS_ORBVERSE_ADBLOCK_CORE_ADBLOCK_TYPES_H_
