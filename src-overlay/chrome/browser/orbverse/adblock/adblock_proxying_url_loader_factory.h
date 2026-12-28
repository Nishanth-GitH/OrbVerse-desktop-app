// Copyright 2026 The Orbverse Project. All rights reserved.
// Use of this source code is governed by a BSD-style license that can be
// found in the LICENSE file.

#ifndef CHROME_BROWSER_ORBVERSE_ADBLOCK_ADBLOCK_PROXYING_URL_LOADER_FACTORY_H_
#define CHROME_BROWSER_ORBVERSE_ADBLOCK_ADBLOCK_PROXYING_URL_LOADER_FACTORY_H_

#include <cstdint>
#include <map>
#include <memory>
#include <string>

#include "base/memory/self_deleting.h"
#include "base/memory/weak_ptr.h"
#include "components/orbverse_adblock/core/adblock_types.h"
#include "content/public/browser/content_browser_client.h"
#include "content/public/browser/global_routing_id.h"
#include "mojo/public/cpp/bindings/pending_receiver.h"
#include "mojo/public/cpp/bindings/pending_remote.h"
#include "mojo/public/cpp/bindings/remote.h"
#include "services/network/public/cpp/self_deleting_url_loader_factory.h"
#include "services/network/public/cpp/url_loader_factory_builder.h"
#include "services/network/public/mojom/url_loader_factory.mojom.h"
#include "url/origin.h"

class GURL;
class Profile;

namespace content {
class BrowserContext;
class RenderFrameHost;
}  // namespace content

namespace orbverse_adblock {

// Network blocking (docs/ADBLOCK-PLAN.md 2.5). Sits in front of every
// URLLoaderFactory of web content (document subresources, sub-frame
// navigations, workers). Each request is checked on the engine sequence
// before it starts:
//   block    -> completes with net::ERR_BLOCKED_BY_CLIENT; images and frames
//               get should_collapse_initiator so Blink collapses the slot;
//   redirect -> answered locally with the `$redirect` resource;
//   rewrite  -> `$removeparam`: an internal redirect to the URL without the
//               tracking parameters (GET/HEAD/OPTIONS only);
//   allow    -> handed to the next factory; document and frame responses get
//               the extra Content-Security-Policy of `$csp` rules.
// The decision is made before the request reaches the network, so the
// proxy only sits in the middle of a running load to add `$csp` headers.
// Top-level navigations are never blocked here (document-level rules: the
// navigation throttle); they only get `$csp` headers.
// UI thread.
class AdblockProxyingURLLoaderFactory
    : public network::SelfDeletingURLLoaderFactory {
 public:
  // Called from ChromeContentBrowserClient::WillCreateURLLoaderFactory()
  // before the other proxies, so the blocker decides first.
  static void MaybeProxyRequest(
      content::BrowserContext* browser_context,
      content::RenderFrameHost* frame,
      content::ContentBrowserClient::URLLoaderFactoryType type,
      const url::Origin& request_initiator,
      network::URLLoaderFactoryBuilder& factory_builder);

  AdblockProxyingURLLoaderFactory(
      mojo::PendingReceiver<network::mojom::URLLoaderFactory> loader_receiver,
      mojo::PendingRemote<network::mojom::URLLoaderFactory> target_factory,
      Profile* profile,
      content::GlobalRenderFrameHostId frame_id,
      url::Origin factory_initiator,
      base::SelfDeletingPassKey pass_key);
  AdblockProxyingURLLoaderFactory(const AdblockProxyingURLLoaderFactory&) =
      delete;
  AdblockProxyingURLLoaderFactory& operator=(
      const AdblockProxyingURLLoaderFactory&) = delete;

  // network::mojom::URLLoaderFactory:
  void CreateLoaderAndStart(
      mojo::PendingReceiver<network::mojom::URLLoader> loader_receiver,
      int32_t request_id,
      uint32_t options,
      const network::ResourceRequest& request,
      mojo::PendingRemote<network::mojom::URLLoaderClient> client,
      const net::MutableNetworkTrafficAnnotationTag& traffic_annotation)
      override;

 private:
  struct PendingRequest;

  ~AdblockProxyingURLLoaderFactory() override;

  // Fills `info.cname_aliases` from the profile's CNAME memory and starts a
  // lookup for a host it does not know yet (never waits).
  void AddCnameAliases(const network::ResourceRequest& request,
                       const GURL& top_url,
                       RequestInfo& info);
  void OnChecked(uint64_t id, bool ads_blocked_on_site, CheckResult result);
  void OnCsp(uint64_t id, std::string csp);
  void Forward(std::unique_ptr<PendingRequest> pending);
  void OnTargetFactoryError();

  mojo::Remote<network::mojom::URLLoaderFactory> target_factory_;
  base::WeakPtr<Profile> profile_;
  const content::GlobalRenderFrameHostId frame_id_;
  const url::Origin factory_initiator_;
  uint64_t next_id_ = 0;
  std::map<uint64_t, std::unique_ptr<PendingRequest>> pending_;
  base::WeakPtrFactory<AdblockProxyingURLLoaderFactory> weak_factory_{this};
};

}  // namespace orbverse_adblock

#endif  // CHROME_BROWSER_ORBVERSE_ADBLOCK_ADBLOCK_PROXYING_URL_LOADER_FACTORY_H_
