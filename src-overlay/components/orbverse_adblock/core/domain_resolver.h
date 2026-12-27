// Copyright 2026 The Orbverse Project. All rights reserved.
// Use of this source code is governed by a BSD-style license that can be
// found in the LICENSE file.

#ifndef COMPONENTS_ORBVERSE_ADBLOCK_CORE_DOMAIN_RESOLVER_H_
#define COMPONENTS_ORBVERSE_ADBLOCK_CORE_DOMAIN_RESOLVER_H_

#include <string>

namespace orbverse_adblock {

// Defined by the cxx bridge (components/orbverse_adblock/rs/src/ffi.rs).
struct DomainPosition;

// Called from Rust: start and end offsets of the registrable domain (eTLD+1)
// inside `host`, via net::registry_controlled_domains. Returns the whole
// host when there is no registrable domain (IP addresses, single labels).
DomainPosition resolve_domain_position(const std::string& host);

}  // namespace orbverse_adblock

#endif  // COMPONENTS_ORBVERSE_ADBLOCK_CORE_DOMAIN_RESOLVER_H_
