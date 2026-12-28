// Copyright 2026 The Orbverse Project. All rights reserved.
// Use of this source code is governed by a BSD-style license that can be
// found in the LICENSE file.

#ifndef CHROME_BROWSER_ORBVERSE_ADBLOCK_ADBLOCK_CNAME_RESOLVER_H_
#define CHROME_BROWSER_ORBVERSE_ADBLOCK_ADBLOCK_CNAME_RESOLVER_H_

#include <memory>
#include <set>
#include <string>
#include <vector>

#include "base/containers/lru_cache.h"
#include "base/feature_list.h"
#include "base/memory/raw_ptr.h"
#include "base/memory/weak_ptr.h"
#include "base/supports_user_data.h"
#include "base/time/time.h"
#include "components/orbverse_adblock/core/adblock_types.h"

class GURL;
class Profile;

namespace net {
class AddressList;
class NetworkAnonymizationKey;
}  // namespace net

namespace network {
class SimpleHostResolver;
}

namespace orbverse_adblock {

// Kill switch: --disable-features=OrbverseAdblockCnameUncloaking.
BASE_DECLARE_FEATURE(kOrbverseAdblockCnameUncloaking);

// CNAME uncloaking (docs/ADBLOCK-PLAN.md "Not done" 2, done in round 3).
//
// Some trackers hide behind a first-party subdomain: metrics.example.com is a
// CNAME of example.tracker.net, so the request looks first-party and lists
// that block ||tracker.net^ miss it. This class remembers, per profile, the
// CNAME chain of first-party subdomains, so the proxy can check the hidden
// names with the request in the same engine call.
//
// Cost (designed to be performance neutral):
//  * A request never waits for DNS. If the chain of a host is not known
//    yet, the request goes ahead and a lookup starts next to it.
//  * The lookup goes to the profile's own NetworkContext host resolver with
//    the frame's NetworkAnonymizationKey and the URL's scheme, host and port,
//    i.e. the same key the request's own resolution uses. The resolver
//    answers it from its host cache or joins the request's own DNS job, so in
//    the usual case it sends no extra DNS query. It honours Secure DNS like
//    every other lookup of the profile.
//  * One lookup per host per 30 min (answers and "no CNAME" alike), at most
//    kMaxInFlight at a time, 512 hosts remembered per profile (LRU), only
//    for first-party subdomains of the page (the cloaking case; uBO's
//    cnameIgnore1stParty also skips aliases on the host's own site).
//  * A known chain adds one engine check per alias (~2.5 us each, max 4).
// Limitation: the first request to a cloaked host is not uncloaked (later
// ones are), and chains are only known when the resolver saw the CNAME
// records (built-in DNS client, which Secure DNS uses; the Windows system
// resolver only reports the canonical name).
//
// UI thread. Owned by the Profile (user data), so private windows have their
// own, separate memory that ends with the private session.
class AdblockCnameResolver : public base::SupportsUserData::Data {
 public:
  // nullptr when uncloaking is off.
  static AdblockCnameResolver* GetForProfile(Profile* profile);

  explicit AdblockCnameResolver(Profile* profile);
  AdblockCnameResolver(const AdblockCnameResolver&) = delete;
  AdblockCnameResolver& operator=(const AdblockCnameResolver&) = delete;
  ~AdblockCnameResolver() override;

  // The hidden names of `url`'s host to check with the request (empty if
  // none or not known yet). When the chain is not known, starts a lookup
  // in the background (never waits).
  std::vector<CnameAlias> GetAliases(
      const GURL& url,
      const net::NetworkAnonymizationKey& network_anonymization_key);

  // Exposed for tests: the hidden names in a resolver answer (`dns_aliases`
  // is the chain from the canonical name back to `host`).
  static std::vector<std::string> FilterAliases(
      const std::string& host,
      const std::vector<std::string>& dns_aliases);

 private:
  struct Entry {
    Entry();
    Entry(const Entry&);
    Entry& operator=(const Entry&);
    ~Entry();

    std::vector<std::string> aliases;
    base::TimeTicks expires;
  };

  void OnResolved(std::string host,
                  int result,
                  const net::AddressList& addresses);

  const raw_ptr<Profile> profile_;
  std::unique_ptr<network::SimpleHostResolver> resolver_;
  base::LRUCache<std::string, Entry> cache_;
  std::set<std::string> in_flight_;
  base::WeakPtrFactory<AdblockCnameResolver> weak_factory_{this};
};

}  // namespace orbverse_adblock

#endif  // CHROME_BROWSER_ORBVERSE_ADBLOCK_ADBLOCK_CNAME_RESOLVER_H_
