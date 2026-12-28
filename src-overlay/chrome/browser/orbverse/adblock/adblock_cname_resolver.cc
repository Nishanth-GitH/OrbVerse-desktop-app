// Copyright 2026 The Orbverse Project. All rights reserved.
// Use of this source code is governed by a BSD-style license that can be
// found in the LICENSE file.

#include "chrome/browser/orbverse/adblock/adblock_cname_resolver.h"

#include <algorithm>
#include <utility>

#include "base/functional/bind.h"
#include "base/strings/string_util.h"
#include "chrome/browser/profiles/profile.h"
#include "content/public/browser/storage_partition.h"
#include "net/base/address_list.h"
#include "net/base/ip_address.h"
#include "net/base/net_errors.h"
#include "net/base/network_anonymization_key.h"
#include "net/base/registry_controlled_domains/registry_controlled_domain.h"
#include "net/dns/public/host_resolver_results.h"
#include "net/dns/public/host_resolver_source.h"
#include "net/dns/public/resolve_error_info.h"
#include "services/network/public/cpp/simple_host_resolver.h"
#include "services/network/public/mojom/host_resolver.mojom.h"
#include "services/network/public/mojom/network_context.mojom.h"
#include "url/gurl.h"
#include "url/scheme_host_port.h"
#include "url/url_constants.h"

namespace orbverse_adblock {

BASE_FEATURE(kOrbverseAdblockCnameUncloaking,
             base::FEATURE_ENABLED_BY_DEFAULT);

namespace {

const char kUserDataKey[] = "orbverse_adblock_cname_resolver";

constexpr size_t kMaxHosts = 512;
constexpr size_t kMaxInFlight = 8;
constexpr size_t kMaxAliases = 4;
// How long an answer (or "no CNAME") is kept. A lookup that failed is
// retried sooner.
constexpr base::TimeDelta kTtl = base::Minutes(30);
constexpr base::TimeDelta kErrorTtl = base::Minutes(5);

network::mojom::NetworkContext* GetNetworkContext(Profile* profile) {
  return profile->GetDefaultStoragePartition()->GetNetworkContext();
}

// The scheme the request's own resolution uses (ws/wss resolve like
// http/https).
GURL ForResolution(const GURL& url) {
  if (!url.SchemeIsWSOrWSS()) {
    return url;
  }
  GURL::Replacements replacements;
  replacements.SetSchemeStr(url.SchemeIs(url::kWssScheme) ? url::kHttpsScheme
                                                          : url::kHttpScheme);
  return url.ReplaceComponents(replacements);
}

}  // namespace

AdblockCnameResolver::Entry::Entry() = default;
AdblockCnameResolver::Entry::Entry(const Entry&) = default;
AdblockCnameResolver::Entry& AdblockCnameResolver::Entry::operator=(
    const Entry&) = default;
AdblockCnameResolver::Entry::~Entry() = default;

// static
AdblockCnameResolver* AdblockCnameResolver::GetForProfile(Profile* profile) {
  if (!profile ||
      !base::FeatureList::IsEnabled(kOrbverseAdblockCnameUncloaking)) {
    return nullptr;
  }
  auto* resolver =
      static_cast<AdblockCnameResolver*>(profile->GetUserData(kUserDataKey));
  if (!resolver) {
    auto owned = std::make_unique<AdblockCnameResolver>(profile);
    resolver = owned.get();
    profile->SetUserData(kUserDataKey, std::move(owned));
  }
  return resolver;
}

AdblockCnameResolver::AdblockCnameResolver(Profile* profile)
    : profile_(profile),
      // The context is looked up for every lookup: the default partition's
      // NetworkContext is replaced if the network service restarts.
      resolver_(network::SimpleHostResolver::Create(
          base::BindRepeating(&GetNetworkContext, base::Unretained(profile)))),
      cache_(kMaxHosts) {}

AdblockCnameResolver::~AdblockCnameResolver() = default;

// static
std::vector<std::string> AdblockCnameResolver::FilterAliases(
    const std::string& host,
    const std::vector<std::string>& dns_aliases) {
  std::vector<std::string> out;
  const GURL host_url("https://" + host + "/");
  for (const std::string& raw : dns_aliases) {
    std::string alias = base::ToLowerASCII(raw);
    if (base::EndsWith(alias, ".")) {
      alias.pop_back();
    }
    if (alias.empty() || alias == host) {
      continue;
    }
    // No IP literals (the resolver puts the address there when it has no
    // name) and nothing on the host's own site (uBO's cnameIgnore1stParty).
    net::IPAddress ip;
    if (ip.AssignFromIPLiteral(alias)) {
      continue;
    }
    const GURL alias_url("https://" + alias + "/");
    if (!alias_url.is_valid() || alias_url.HostIsIPAddress() ||
        net::registry_controlled_domains::SameDomainOrHost(
            host_url, alias_url,
            net::registry_controlled_domains::INCLUDE_PRIVATE_REGISTRIES)) {
      continue;
    }
    if (std::find(out.begin(), out.end(), alias) != out.end()) {
      continue;
    }
    out.push_back(std::move(alias));
    if (out.size() == kMaxAliases) {
      break;
    }
  }
  return out;
}

std::vector<CnameAlias> AdblockCnameResolver::GetAliases(
    const GURL& url,
    const net::NetworkAnonymizationKey& network_anonymization_key) {
  std::vector<CnameAlias> result;
  if (!url.is_valid() || url.HostIsIPAddress() || url.host().empty()) {
    return result;
  }
  const std::string host = base::ToLowerASCII(url.host());

  auto it = cache_.Get(host);
  if (it != cache_.end()) {
    if (base::TimeTicks::Now() < it->second.expires) {
      for (const std::string& alias : it->second.aliases) {
        GURL::Replacements replacements;
        replacements.SetHostStr(alias);
        const GURL alias_url = url.ReplaceComponents(replacements);
        if (alias_url.is_valid()) {
          result.push_back(CnameAlias{alias_url.spec(), alias});
        }
      }
      return result;
    }
    cache_.Erase(it);
  }

  if (in_flight_.contains(host) || in_flight_.size() >= kMaxInFlight) {
    return result;
  }
  in_flight_.insert(host);

  // Same key as the request's own resolution (scheme, host, port and the
  // frame's NetworkAnonymizationKey), so the resolver answers from its cache
  // or joins the request's job instead of sending another DNS query.
  auto parameters = network::mojom::ResolveHostParameters::New();
  // Default priority (lowest) and source (any); cache use allowed.
  parameters->source = net::HostResolverSource::ANY;
  resolver_->ResolveHost(
      network::mojom::HostResolverHost::NewSchemeHostPort(
          url::SchemeHostPort(ForResolution(url))),
      network_anonymization_key, std::move(parameters),
      base::BindOnce(
          [](base::WeakPtr<AdblockCnameResolver> self, std::string host,
             int result, const net::ResolveErrorInfo&,
             const net::AddressList& addresses,
             const net::HostResolverEndpointResults&) {
            if (self) {
              self->OnResolved(std::move(host), result, addresses);
            }
          },
          weak_factory_.GetWeakPtr(), host));
  return result;
}

void AdblockCnameResolver::OnResolved(std::string host,
                                      int result,
                                      const net::AddressList& addresses) {
  in_flight_.erase(host);
  Entry entry;
  if (result == net::OK) {
    entry.aliases = FilterAliases(host, addresses.dns_aliases());
    entry.expires = base::TimeTicks::Now() + kTtl;
  } else {
    entry.expires = base::TimeTicks::Now() + kErrorTtl;
  }
  cache_.Put(std::move(host), std::move(entry));
}

}  // namespace orbverse_adblock
