// Copyright 2026 The Orbverse Project. All rights reserved.
// Use of this source code is governed by a BSD-style license that can be
// found in the LICENSE file.

#include "chrome/browser/orbverse/adblock/adblock_proxying_url_loader_factory.h"

#include <algorithm>
#include <string>
#include <string_view>
#include <utility>

#include "base/functional/bind.h"
#include "base/strings/string_util.h"
#include "chrome/browser/orbverse/adblock/adblock_service.h"
#include "chrome/browser/orbverse/adblock/adblock_site_settings.h"
#include "chrome/browser/orbverse/adblock/adblock_tab_helper.h"
#include "chrome/browser/orbverse/protections/orbverse_protections.h"
#include "chrome/browser/profiles/profile.h"
#include "content/public/browser/browser_context.h"
#include "content/public/browser/render_frame_host.h"
#include "content/public/browser/web_contents.h"
#include "mojo/public/cpp/system/data_pipe.h"
#include "net/base/data_url.h"
#include "net/base/net_errors.h"
#include "net/base/registry_controlled_domains/registry_controlled_domain.h"
#include "net/http/http_response_headers.h"
#include "net/http/http_util.h"
#include "services/network/public/cpp/resource_request.h"
#include "services/network/public/cpp/url_loader_completion_status.h"
#include "services/network/public/mojom/fetch_api.mojom-shared.h"
#include "services/network/public/mojom/url_loader.mojom.h"
#include "services/network/public/mojom/url_response_head.mojom.h"
#include "url/gurl.h"
#include "url/url_constants.h"

namespace orbverse_adblock {

using URLLoaderFactoryType = content::ContentBrowserClient::URLLoaderFactoryType;
using network::mojom::RequestDestination;

namespace {

// ABP request type for a request (docs/ADBLOCK-PLAN.md 2.5).
const char* RequestTypeFor(const network::ResourceRequest& request) {
  switch (request.destination) {
    case RequestDestination::kScript:
    case RequestDestination::kWorker:
    case RequestDestination::kSharedWorker:
    case RequestDestination::kServiceWorker:
    case RequestDestination::kAudioWorklet:
    case RequestDestination::kPaintWorklet:
      return "script";
    case RequestDestination::kImage:
      return "image";
    case RequestDestination::kStyle:
    case RequestDestination::kXslt:
      return "stylesheet";
    case RequestDestination::kFont:
      return "font";
    case RequestDestination::kAudio:
    case RequestDestination::kVideo:
    case RequestDestination::kTrack:
      return "media";
    case RequestDestination::kIframe:
    case RequestDestination::kFrame:
    case RequestDestination::kFencedframe:
      return "sub_frame";
    case RequestDestination::kObject:
    case RequestDestination::kEmbed:
      return "object";
    case RequestDestination::kDocument:
      return "document";
    case RequestDestination::kReport:
      return "csp_report";
    case RequestDestination::kEmpty:
      // fetch() / XHR; keepalive requests are beacons and pings.
      return request.keepalive ? "ping" : "xmlhttprequest";
    default:
      return "other";
  }
}

bool ShouldCollapse(RequestDestination destination) {
  return destination == RequestDestination::kImage ||
         destination == RequestDestination::kIframe ||
         destination == RequestDestination::kFrame ||
         destination == RequestDestination::kObject ||
         destination == RequestDestination::kEmbed;
}

bool IsBlockableScheme(const GURL& url) {
  return url.SchemeIsHTTPOrHTTPS() || url.SchemeIsWSOrWSS();
}

// Answers a request locally with a `data:` URL (a `$redirect` resource, e.g.
// an empty script or a 1x1 GIF). Returns false if the URL is unusable.
// `client` is only consumed when this returns true.
bool ServeDataUrl(const GURL& data_url,
                  const url::Origin* initiator,
                  mojo::PendingRemote<network::mojom::URLLoaderClient>& client) {
  std::string mime_type;
  std::string charset;
  std::string data;
  if (!net::DataURL::Parse(data_url, &mime_type, &charset, &data)) {
    return false;
  }
  mojo::ScopedDataPipeProducerHandle producer;
  mojo::ScopedDataPipeConsumerHandle consumer;
  const uint32_t capacity =
      static_cast<uint32_t>(std::max<size_t>(data.size(), 1));
  if (mojo::CreateDataPipe(capacity, producer, consumer) != MOJO_RESULT_OK) {
    return false;
  }
  if (!data.empty() &&
      producer->WriteAllData(base::as_byte_span(data)) != MOJO_RESULT_OK) {
    return false;
  }
  producer.reset();

  auto head = network::mojom::URLResponseHead::New();
  head->mime_type = mime_type;
  head->charset = charset;
  std::string raw_headers = "HTTP/1.1 200 OK\nContent-Type: " + mime_type +
                            "\nCache-Control: no-store\n";
  // Allow CORS-mode fetches of the stub (the page asked for a cross-origin
  // resource that is being replaced).
  if (initiator && !initiator->opaque()) {
    raw_headers += "Access-Control-Allow-Origin: " + initiator->Serialize() +
                   "\nAccess-Control-Allow-Credentials: true\n";
  } else {
    raw_headers += "Access-Control-Allow-Origin: *\n";
  }
  head->headers = base::MakeRefCounted<net::HttpResponseHeaders>(
      net::HttpUtil::AssembleRawHeaders(raw_headers));
  head->content_length = static_cast<int64_t>(data.size());

  mojo::Remote<network::mojom::URLLoaderClient> remote(std::move(client));
  remote->OnReceiveResponse(std::move(head), std::move(consumer),
                            std::nullopt);
  remote->OnComplete(network::URLLoaderCompletionStatus(net::OK));
  return true;
}

}  // namespace

struct AdblockProxyingURLLoaderFactory::PendingRequest {
  mojo::PendingReceiver<network::mojom::URLLoader> loader_receiver;
  int32_t request_id = 0;
  uint32_t options = 0;
  network::ResourceRequest request;
  mojo::PendingRemote<network::mojom::URLLoaderClient> client;
  net::MutableNetworkTrafficAnnotationTag traffic_annotation;
  std::string host;
};

// static
void AdblockProxyingURLLoaderFactory::MaybeProxyRequest(
    content::BrowserContext* browser_context,
    content::RenderFrameHost* frame,
    URLLoaderFactoryType type,
    const url::Origin& request_initiator,
    network::URLLoaderFactoryBuilder& factory_builder) {
  switch (type) {
    case URLLoaderFactoryType::kDocumentSubResource:
    case URLLoaderFactoryType::kNavigation:
    case URLLoaderFactoryType::kWorkerSubResource:
    case URLLoaderFactoryType::kServiceWorkerSubResource:
      break;
    default:
      // Downloads, prefetch, DevTools, early hints, worker main scripts:
      // not ad requests, or checked elsewhere.
      return;
  }
  if (!browser_context || !IsActiveForContext(browser_context)) {
    return;
  }
  // Browser UI and extension pages are never filtered (8 in the plan).
  if (!request_initiator.opaque() &&
      request_initiator.scheme() != url::kHttpScheme &&
      request_initiator.scheme() != url::kHttpsScheme) {
    return;
  }
  Profile* profile = Profile::FromBrowserContext(browser_context);
  content::GlobalRenderFrameHostId frame_id;
  if (frame) {
    frame_id = frame->GetGlobalId();
  }
  auto [receiver, remote] = factory_builder.Append();
  base::MakeSelfDeleting<AdblockProxyingURLLoaderFactory>(
      std::move(receiver), std::move(remote), profile, frame_id,
      request_initiator);
}

AdblockProxyingURLLoaderFactory::AdblockProxyingURLLoaderFactory(
    mojo::PendingReceiver<network::mojom::URLLoaderFactory> loader_receiver,
    mojo::PendingRemote<network::mojom::URLLoaderFactory> target_factory,
    Profile* profile,
    content::GlobalRenderFrameHostId frame_id,
    url::Origin factory_initiator,
    base::SelfDeletingPassKey pass_key)
    : network::SelfDeletingURLLoaderFactory(std::move(loader_receiver),
                                            pass_key),
      profile_(profile->GetWeakPtr()),
      frame_id_(frame_id),
      factory_initiator_(std::move(factory_initiator)) {
  target_factory_.Bind(std::move(target_factory));
  target_factory_.set_disconnect_handler(
      base::BindOnce(&AdblockProxyingURLLoaderFactory::OnTargetFactoryError,
                     base::Unretained(this)));
}

AdblockProxyingURLLoaderFactory::~AdblockProxyingURLLoaderFactory() = default;

void AdblockProxyingURLLoaderFactory::CreateLoaderAndStart(
    mojo::PendingReceiver<network::mojom::URLLoader> loader_receiver,
    int32_t request_id,
    uint32_t options,
    const network::ResourceRequest& request,
    mojo::PendingRemote<network::mojom::URLLoaderClient> client,
    const net::MutableNetworkTrafficAnnotationTag& traffic_annotation) {
  auto pending = std::make_unique<PendingRequest>();
  pending->loader_receiver = std::move(loader_receiver);
  pending->request_id = request_id;
  pending->options = options;
  pending->request = request;
  pending->client = std::move(client);
  pending->traffic_annotation = traffic_annotation;

  AdblockService* service = AdblockService::Get();
  const GURL& url = request.url;
  // Quick skips: no engine call (docs/ADBLOCK-PLAN.md 2.5 step 1).
  if (!service || !profile_ || !service->IsEnabled() ||
      !IsBlockableScheme(url) || request.is_outermost_main_frame) {
    Forward(std::move(pending));
    return;
  }

  // The page the request belongs to: the top frame of the isolation info,
  // else the frame's top-level document, else the initiator.
  GURL top_url;
  if (request.trusted_params &&
      request.trusted_params->isolation_info.top_frame_origin() &&
      !request.trusted_params->isolation_info.top_frame_origin()->opaque()) {
    top_url = request.trusted_params->isolation_info.top_frame_origin()->GetURL();
  }
  if (top_url.is_empty()) {
    if (content::RenderFrameHost* rfh =
            content::RenderFrameHost::FromID(frame_id_)) {
      top_url = rfh->GetOutermostMainFrame()->GetLastCommittedURL();
    }
  }
  if (top_url.is_empty() || !top_url.SchemeIsHTTPOrHTTPS()) {
    if (request.request_initiator && !request.request_initiator->opaque()) {
      top_url = request.request_initiator->GetURL();
    } else if (!factory_initiator_.opaque()) {
      top_url = factory_initiator_.GetURL();
    }
  }
  if (!top_url.SchemeIsHTTPOrHTTPS()) {
    Forward(std::move(pending));
    return;
  }

  // The shared per-site Protections setting: "all" off turns everything off;
  // "ads and trackers" off still leaves the safety (security) lists on.
  if (!orbverse::protections::IsEnabled(profile_.get(), top_url,
                                        orbverse::protections::Feature::kAll)) {
    Forward(std::move(pending));
    return;
  }
  const bool ads_blocked_on_site = orbverse::protections::IsEnabled(
      profile_.get(), top_url, orbverse::protections::Feature::kAdsAndTrackers);

  RequestInfo info;
  info.url = url.spec();
  info.host = std::string(url.host());
  info.source_host = std::string(top_url.host());
  info.request_type = RequestTypeFor(request);
  info.method = base::ToLowerASCII(request.method);
  info.third_party = !net::registry_controlled_domains::SameDomainOrHost(
      url, top_url,
      net::registry_controlled_domains::INCLUDE_PRIVATE_REGISTRIES);
  pending->host = info.host;

  const bool aggressive =
      UseAggressive(profile_.get(), top_url, service->GlobalMode());
  const uint64_t id = next_id_++;
  pending_[id] = std::move(pending);
  service->CheckRequest(
      info, aggressive,
      base::BindOnce(&AdblockProxyingURLLoaderFactory::OnChecked,
                     weak_factory_.GetWeakPtr(), id, ads_blocked_on_site));
}

void AdblockProxyingURLLoaderFactory::OnChecked(uint64_t id,
                                                bool ads_blocked_on_site,
                                                CheckResult result) {
  auto it = pending_.find(id);
  if (it == pending_.end()) {
    return;
  }
  std::unique_ptr<PendingRequest> pending = std::move(it->second);
  pending_.erase(it);

  // With ads allowed on the site, only security lists still apply.
  const bool applies = ads_blocked_on_site || result.security;
  const bool redirect = applies && !result.redirect.empty();
  const bool block = applies && result.block;
  if (!block && !redirect) {
    Forward(std::move(pending));
    return;
  }

  if (content::RenderFrameHost* rfh =
          content::RenderFrameHost::FromID(frame_id_)) {
    if (content::WebContents* contents =
            content::WebContents::FromRenderFrameHost(rfh)) {
      AdblockTabHelper::CreateForWebContents(contents);
      AdblockTabHelper::FromWebContents(contents)->OnRequestBlocked(
          pending->host, result.category);
    }
  }

  if (redirect &&
      ServeDataUrl(GURL(result.redirect),
                   pending->request.request_initiator
                       ? &*pending->request.request_initiator
                       : nullptr,
                   pending->client)) {
    return;
  }
  network::URLLoaderCompletionStatus status(net::ERR_BLOCKED_BY_CLIENT);
  status.should_collapse_initiator =
      ShouldCollapse(pending->request.destination);
  mojo::Remote<network::mojom::URLLoaderClient>(std::move(pending->client))
      ->OnComplete(status);
}

void AdblockProxyingURLLoaderFactory::Forward(
    std::unique_ptr<PendingRequest> pending) {
  if (!target_factory_.is_bound() || !target_factory_.is_connected()) {
    return;
  }
  target_factory_->CreateLoaderAndStart(
      std::move(pending->loader_receiver), pending->request_id,
      pending->options, pending->request, std::move(pending->client),
      pending->traffic_annotation);
}

void AdblockProxyingURLLoaderFactory::OnTargetFactoryError() {
  // Requests still waiting for the engine are dropped with the factory; their
  // clients see a disconnect, as with any other dying factory.
  DisconnectReceiversAndDestroy();
}

}  // namespace orbverse_adblock
