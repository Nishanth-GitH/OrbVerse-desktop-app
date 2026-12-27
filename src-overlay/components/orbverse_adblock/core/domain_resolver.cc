// Copyright 2026 The Orbverse Project. All rights reserved.
// Use of this source code is governed by a BSD-style license that can be
// found in the LICENSE file.

#include "components/orbverse_adblock/core/domain_resolver.h"

#include <string>

#include "components/orbverse_adblock/rs/src/ffi.rs.h"
#include "net/base/registry_controlled_domains/registry_controlled_domain.h"

namespace orbverse_adblock {

DomainPosition resolve_domain_position(const std::string& host) {
  const std::string domain =
      net::registry_controlled_domains::GetDomainAndRegistry(
          host, net::registry_controlled_domains::INCLUDE_PRIVATE_REGISTRIES);
  DomainPosition position;
  const size_t match = domain.empty() ? std::string::npos : host.rfind(domain);
  if (match != std::string::npos && match + domain.size() == host.size()) {
    position.start = static_cast<uint32_t>(match);
    position.end = static_cast<uint32_t>(match + domain.size());
  } else {
    position.start = 0;
    position.end = static_cast<uint32_t>(host.size());
  }
  return position;
}

}  // namespace orbverse_adblock
