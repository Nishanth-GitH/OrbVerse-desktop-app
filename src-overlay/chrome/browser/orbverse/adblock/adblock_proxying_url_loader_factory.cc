// Copyright 2026 The Orbverse Project. All rights reserved.
// Use of this source code is governed by a BSD-style license that can be
// found in the LICENSE file.

#include "chrome/browser/orbverse/adblock/adblock_proxying_url_loader_factory.h"

#include <algorithm>
#include <optional>
#include <string>
#include <string_view>
#include <utility>

#include "base/functional/bind.h"
#include "base/memory/weak_ptr.h"
#include "base/strings/stringprintf.h"
#include "base/strings/string_util.h"
#include "chrome/browser/orbverse/adblock/adblock_cname_resolver.h"
#include "chrome/browser/orbverse/adblock/adblock_service.h"
#include "chrome/browser/orbverse/adblock/adblock_site_settings.h"
#include "chrome/browser/orbverse/adblock/adblock_tab_helper.h"
#include "chrome/browser/orbverse/protections/orbverse_protections.h"
#include "chrome/browser/profiles/profile.h"
#include "content/public/browser/browser_context.h"
#include "content/public/browser/network_service_instance.h"
#include "content/public/browser/render_frame_host.h"
#include "content/public/browser/storage_partition.h"
#include "content/public/browser/web_contents.h"
#include "mojo/public/cpp/bindings/receiver.h"
#include "mojo/public/cpp/bindings/self_owned_receiver.h"
#include "mojo/public/cpp/system/data_pipe.h"
#include "net/base/data_url.h"
#include "net/base/isolation_info.h"
#include "net/base/net_errors.h"
#include "net/base/network_anonymization_key.h"
#include "net/base/schemeful_site.h"
#include "net/base/registry_controlled_domains/registry_controlled_domain.h"
#include "net/http/http_response_headers.h"
#include "net/http/http_status_code.h"
#include "net/http/http_util.h"
#include "net/url_request/redirect_info.h"
#include "services/network/public/cpp/http_request_headers_update_params.h"
#include "services/network/public/cpp/resource_request.h"
#include "services/network/public/cpp/url_loader_completion_status.h"
#include "services/network/public/mojom/early_hints.mojom.h"
#include "services/network/public/mojom/fetch_api.mojom-shared.h"
#include "services/network/public/mojom/network_service.mojom.h"
#include "services/network/public/mojom/parsed_headers.mojom.h"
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

// `$removeparam` (docs/ADBLOCK-PLAN.md 2.5): answers the request with an
// internal 307 redirect to the URL without the tracking parameters, the way
// the extensions webRequest API redirects. When the client follows it, the
// request for the new URL goes to the next factory unchanged. Self-owned by
// its URLLoader receiver: it dies when the client drops the loader.
class RemoveParamRedirectLoader : public network::mojom::URLLoader {
 public:
  static void Start(
      mojo::PendingReceiver<network::mojom::URLLoader> loader_receiver,
      mojo::PendingRemote<network::mojom::URLLoaderClient> client,
      mojo::PendingRemote<network::mojom::URLLoaderFactory> target_factory,
      int32_t request_id,
      uint32_t options,
      const network::ResourceRequest& request,
      const net::MutableNetworkTrafficAnnotationTag& traffic_annotation,
      const GURL& new_url) {
    auto loader = std::make_unique<RemoveParamRedirectLoader>(
        std::move(client), std::move(target_factory), request_id, options,
        request, traffic_annotation);
    RemoveParamRedirectLoader* raw = loader.get();
    mojo::MakeSelfOwnedReceiver(std::move(loader), std::move(loader_receiver));
    raw->SendRedirect(new_url);
  }

  RemoveParamRedirectLoader(
      mojo::PendingRemote<network::mojom::URLLoaderClient> client,
      mojo::PendingRemote<network::mojom::URLLoaderFactory> target_factory,
      int32_t request_id,
      uint32_t options,
      const network::ResourceRequest& request,
      const net::MutableNetworkTrafficAnnotationTag& traffic_annotation)
      : client_(std::move(client)),
        target_factory_(std::move(target_factory)),
        request_id_(request_id),
        options_(options),
        request_(request),
        traffic_annotation_(traffic_annotation) {}
  RemoveParamRedirectLoader(const RemoveParamRedirectLoader&) = delete;
  RemoveParamRedirectLoader& operator=(const RemoveParamRedirectLoader&) =
      delete;
  ~RemoveParamRedirectLoader() override = default;

  // network::mojom::URLLoader:
  void FollowRedirect(
      network::HttpRequestHeadersUpdateParams headers_update_params,
      const std::optional<GURL>& new_url) override {
    if (target_loader_.is_bound()) {
      // A redirect of the real request: pass it on.
      target_loader_->FollowRedirect(std::move(headers_update_params),
                                     new_url);
      return;
    }
    if (!redirect_ || !client_.is_bound()) {
      return;
    }
    headers_update_params.Apply(request_.headers,
                                request_.cors_exempt_headers);
    request_.url = redirect_->new_url;
    request_.method = redirect_->new_method;
    request_.site_for_cookies = redirect_->new_site_for_cookies;
    request_.referrer = GURL(redirect_->new_referrer);
    request_.referrer_policy = redirect_->new_referrer_policy;
    redirect_.reset();
    target_factory_->CreateLoaderAndStart(
        target_loader_.BindNewPipeAndPassReceiver(), request_id_, options_,
        request_, client_.Unbind(), traffic_annotation_);
    if (priority_) {
      target_loader_->SetPriority(*priority_, intra_priority_value_);
    }
  }
  void SetPriority(net::RequestPriority priority,
                   int32_t intra_priority_value) override {
    if (target_loader_.is_bound()) {
      target_loader_->SetPriority(priority, intra_priority_value);
      return;
    }
    priority_ = priority;
    intra_priority_value_ = intra_priority_value;
  }

 private:
  void SendRedirect(const GURL& new_url) {
    constexpr int kStatus = net::HTTP_TEMPORARY_REDIRECT;
    redirect_ = net::RedirectInfo::ComputeRedirectInfo(
        request_.method, request_.url, request_.site_for_cookies,
        request_.update_first_party_url_on_redirect
            ? net::RedirectInfo::FirstPartyURLPolicy::UPDATE_URL_ON_REDIRECT
            : net::RedirectInfo::FirstPartyURLPolicy::NEVER_CHANGE_URL,
        request_.referrer_policy, request_.referrer.spec(),
        request_.request_initiator, kStatus, new_url,
        /*referrer_policy_header=*/std::nullopt,
        /*insecure_scheme_was_upgraded=*/false, /*copy_fragment=*/false,
        /*is_signed_exchange_fallback_redirect=*/false);
    auto head = network::mojom::URLResponseHead::New();
    head->headers = base::MakeRefCounted<net::HttpResponseHeaders>(
        net::HttpUtil::AssembleRawHeaders(base::StringPrintf(
            "HTTP/1.1 %i Internal Redirect\n"
            "Location: %s\n"
            "Non-Authoritative-Reason: Orbverse ad blocker\n\n",
            kStatus, new_url.spec().c_str())));
    head->encoded_data_length = 0;
    client_->OnReceiveRedirect(*redirect_, std::move(head));
  }

  mojo::Remote<network::mojom::URLLoaderClient> client_;
  mojo::Remote<network::mojom::URLLoaderFactory> target_factory_;
  mojo::Remote<network::mojom::URLLoader> target_loader_;
  const int32_t request_id_;
  const uint32_t options_;
  network::ResourceRequest request_;
  const net::MutableNetworkTrafficAnnotationTag traffic_annotation_;
  std::optional<net::RedirectInfo> redirect_;
  std::optional<net::RequestPriority> priority_;
  int32_t intra_priority_value_ = 0;
};

// `$csp` (docs/ADBLOCK-PLAN.md 2.5): sits between the network and the
// client of a document or frame load and adds a Content-Security-Policy
// header to the response, re-parsed by the network service so the browser
// enforces it. Everything else passes through unchanged. Deletes itself
// when either side disconnects.
class CspInjectingClient : public network::mojom::URLLoaderClient {
 public:
  // Returns the client end to give to the next factory.
  static mojo::PendingRemote<network::mojom::URLLoaderClient> Wrap(
      mojo::PendingRemote<network::mojom::URLLoaderClient> client,
      const GURL& url,
      std::string csp) {
    mojo::PendingRemote<network::mojom::URLLoaderClient> remote;
    new CspInjectingClient(std::move(client),
                           remote.InitWithNewPipeAndPassReceiver(), url,
                           std::move(csp));
    return remote;
  }

  CspInjectingClient(const CspInjectingClient&) = delete;
  CspInjectingClient& operator=(const CspInjectingClient&) = delete;

  // network::mojom::URLLoaderClient:
  void OnReceiveEarlyHints(network::mojom::EarlyHintsPtr early_hints) override {
    client_->OnReceiveEarlyHints(std::move(early_hints));
  }
  void OnReceiveResponse(
      network::mojom::URLResponseHeadPtr head,
      mojo::ScopedDataPipeConsumerHandle body,
      std::optional<mojo_base::BigBuffer> cached_metadata) override {
    if (!head->headers || csp_.empty()) {
      client_->OnReceiveResponse(std::move(head), std::move(body),
                                 std::move(cached_metadata));
      return;
    }
    auto headers = base::MakeRefCounted<net::HttpResponseHeaders>(
        head->headers->raw_headers());
    headers->AddHeader("Content-Security-Policy", csp_);
    head->headers = headers;
    // Hold later messages (OnComplete, ...) until the response is passed on.
    receiver_.Pause();
    content::GetNetworkService()->ParseHeaders(
        url_, std::move(headers),
        base::BindOnce(&CspInjectingClient::OnParsed,
                       weak_factory_.GetWeakPtr(), std::move(head),
                       std::move(body), std::move(cached_metadata)));
  }
  void OnReceiveRedirect(const net::RedirectInfo& redirect_info,
                         network::mojom::URLResponseHeadPtr head) override {
    url_ = redirect_info.new_url;
    client_->OnReceiveRedirect(redirect_info, std::move(head));
  }
  void OnUploadProgress(int64_t current_position,
                        int64_t total_size,
                        OnUploadProgressCallback callback) override {
    client_->OnUploadProgress(current_position, total_size,
                              std::move(callback));
  }
  void OnTransferSizeUpdated(int32_t transfer_size_diff) override {
    client_->OnTransferSizeUpdated(transfer_size_diff);
  }
  void OnComplete(const network::URLLoaderCompletionStatus& status) override {
    client_->OnComplete(status);
  }

 private:
  CspInjectingClient(
      mojo::PendingRemote<network::mojom::URLLoaderClient> client,
      mojo::PendingReceiver<network::mojom::URLLoaderClient> receiver,
      const GURL& url,
      std::string csp)
      : client_(std::move(client)),
        receiver_(this, std::move(receiver)),
        url_(url),
        csp_(std::move(csp)) {
    client_.set_disconnect_handler(base::BindOnce(
        &CspInjectingClient::Destroy, base::Unretained(this)));
    receiver_.set_disconnect_handler(base::BindOnce(
        &CspInjectingClient::Destroy, base::Unretained(this)));
  }
  ~CspInjectingClient() override = default;

  void OnParsed(network::mojom::URLResponseHeadPtr head,
                mojo::ScopedDataPipeConsumerHandle body,
                std::optional<mojo_base::BigBuffer> cached_metadata,
                network::mojom::ParsedHeadersPtr parsed_headers) {
    head->parsed_headers = std::move(parsed_headers);
    client_->OnReceiveResponse(std::move(head), std::move(body),
                               std::move(cached_metadata));
    receiver_.Resume();
  }

  void Destroy() { delete this; }

  mojo::Remote<network::mojom::URLLoaderClient> client_;
  mojo::Receiver<network::mojom::URLLoaderClient> receiver_;
  GURL url_;
  const std::string csp_;
  base::WeakPtrFactory<CspInjectingClient> weak_factory_{this};
};

bool CanRewriteUrl(const network::ResourceRequest& request) {
  const std::string method = base::ToUpperASCII(request.method);
  if (method != "GET" && method != "HEAD" && method != "OPTIONS") {
    return false;
  }
  // A page that asked not to follow redirects would see ours; navigations
  // follow them through the navigation loader.
  return request.mode == network::mojom::RequestMode::kNavigate ||
         request.redirect_mode == network::mojom::RedirectMode::kFollow;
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
      !IsBlockableScheme(url)) {
    Forward(std::move(pending));
    return;
  }
  if (request.is_outermost_main_frame) {
    // Top-level pages are never blocked here (document rules run in the
    // navigation throttle); only `$csp` rules apply. GetCsp() answers at
    // once while the engine is still loading, so this never waits.
    if (!service->engine_ready() || !url.SchemeIsHTTPOrHTTPS() ||
        !orbverse::protections::IsEnabled(
            profile_.get(), url,
            orbverse::protections::Feature::kAdsAndTrackers)) {
      Forward(std::move(pending));
      return;
    }
    RequestInfo info;
    info.url = url.spec();
    info.host = std::string(url.host());
    info.source_host = info.host;
    info.request_type = "document";
    info.method = base::ToLowerASCII(request.method);
    const uint64_t id = next_id_++;
    pending_[id] = std::move(pending);
    service->GetCsp(info,
                    base::BindOnce(&AdblockProxyingURLLoaderFactory::OnCsp,
                                   weak_factory_.GetWeakPtr(), id));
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

  // CNAME uncloaking for first-party subdomains (adblock_cname_resolver.h):
  // never waits; adds the known hidden names of the host to this check.
  if (ads_blocked_on_site && !info.third_party &&
      info.host != info.source_host && !url.HostIsIPAddress()) {
    AddCnameAliases(request, top_url, info);
  }

  const bool aggressive =
      UseAggressive(profile_.get(), top_url, service->GlobalMode());
  const uint64_t id = next_id_++;
  pending_[id] = std::move(pending);
  service->CheckRequest(
      info, aggressive,
      base::BindOnce(&AdblockProxyingURLLoaderFactory::OnChecked,
                     weak_factory_.GetWeakPtr(), id, ads_blocked_on_site));
}

void AdblockProxyingURLLoaderFactory::AddCnameAliases(
    const network::ResourceRequest& request,
    const GURL& top_url,
    RequestInfo& info) {
  AdblockCnameResolver* resolver =
      AdblockCnameResolver::GetForProfile(profile_.get());
  if (!resolver) {
    return;
  }
  // The key the request's own DNS resolution uses: the request's isolation
  // info, else the frame's subresource isolation info, else the page's site.
  std::optional<net::NetworkAnonymizationKey> key;
  if (request.trusted_params &&
      !request.trusted_params->isolation_info.IsEmpty()) {
    key = request.trusted_params->isolation_info.network_anonymization_key();
  } else if (content::RenderFrameHost* rfh =
                 content::RenderFrameHost::FromID(frame_id_)) {
    // Frames in other storage partitions (<webview>, isolated apps) resolve
    // through another NetworkContext; a lookup there could not share the
    // request's DNS job, so they are left out.
    if (rfh->GetStoragePartition() !=
        profile_->GetDefaultStoragePartition()) {
      return;
    }
    key = rfh->GetIsolationInfoForSubresources().network_anonymization_key();
  } else {
    key = net::NetworkAnonymizationKey::CreateSameSite(
        net::SchemefulSite(top_url));
  }
  info.cname_aliases = resolver->GetAliases(request.url, *key);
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
    if (ads_blocked_on_site && !result.rewritten_url.empty() &&
        CanRewriteUrl(pending->request)) {
      const GURL rewritten(result.rewritten_url);
      if (rewritten.is_valid() && rewritten != pending->request.url &&
          rewritten.host() == pending->request.url.host() &&
          rewritten.scheme() == pending->request.url.scheme() &&
          target_factory_.is_bound() && target_factory_.is_connected()) {
        mojo::PendingRemote<network::mojom::URLLoaderFactory> clone;
        target_factory_->Clone(clone.InitWithNewPipeAndPassReceiver());
        RemoveParamRedirectLoader::Start(
            std::move(pending->loader_receiver), std::move(pending->client),
            std::move(clone), pending->request_id, pending->options,
            pending->request, pending->traffic_annotation, rewritten);
        return;
      }
    }
    if (ads_blocked_on_site && !result.csp.empty()) {
      pending->client = CspInjectingClient::Wrap(
          std::move(pending->client), pending->request.url,
          std::move(result.csp));
    }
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

void AdblockProxyingURLLoaderFactory::OnCsp(uint64_t id, std::string csp) {
  auto it = pending_.find(id);
  if (it == pending_.end()) {
    return;
  }
  std::unique_ptr<PendingRequest> pending = std::move(it->second);
  pending_.erase(it);
  if (!csp.empty()) {
    pending->client = CspInjectingClient::Wrap(
        std::move(pending->client), pending->request.url, std::move(csp));
  }
  Forward(std::move(pending));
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
