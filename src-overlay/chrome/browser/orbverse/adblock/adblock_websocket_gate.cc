// Copyright 2026 The Orbverse Project. All rights reserved.
// Use of this source code is governed by a BSD-style license that can be
// found in the LICENSE file.

#include "chrome/browser/orbverse/adblock/adblock_websocket_gate.h"

#include <utility>

#include "base/auto_reset.h"
#include "base/functional/bind.h"
#include "chrome/browser/orbverse/adblock/adblock_service.h"
#include "chrome/browser/orbverse/adblock/adblock_site_settings.h"
#include "chrome/browser/orbverse/adblock/adblock_tab_helper.h"
#include "chrome/browser/orbverse/protections/orbverse_protections.h"
#include "content/public/browser/global_routing_id.h"
#include "content/public/browser/render_frame_host.h"
#include "content/public/browser/web_contents.h"
#include "net/base/registry_controlled_domains/registry_controlled_domain.h"
#include "net/cookies/site_for_cookies.h"
#include "services/network/public/mojom/websocket.mojom.h"
#include "url/gurl.h"

namespace orbverse_adblock {

namespace {

// True while `resume` re-enters CreateWebSocket(), so Defer() lets it pass.
bool g_resuming = false;

// Top-level page of `frame` if the blocker applies to it, else empty.
GURL TopUrlToCheck(content::RenderFrameHost* frame) {
  AdblockService* service = AdblockService::Get();
  if (!frame || !service || !service->IsEnabled() ||
      !IsActiveForContext(frame->GetBrowserContext())) {
    return GURL();
  }
  GURL top = frame->GetOutermostMainFrame()->GetLastCommittedURL();
  if (!top.SchemeIsHTTPOrHTTPS() ||
      !orbverse::protections::IsEnabled(frame->GetBrowserContext(), top,
                                        orbverse::protections::Feature::kAll)) {
    return GURL();
  }
  return top;
}

}  // namespace

// static
bool AdblockWebSocketGate::WantsToIntercept(content::RenderFrameHost* frame) {
  return !TopUrlToCheck(frame).is_empty();
}

// static
bool AdblockWebSocketGate::Defer(
    content::RenderFrameHost* frame,
    content::ContentBrowserClient::WebSocketFactory& factory,
    const GURL& url,
    const net::SiteForCookies& site_for_cookies,
    const std::optional<std::string>& user_agent,
    mojo::PendingRemote<network::mojom::WebSocketHandshakeClient>&
        handshake_client,
    content::ContentBrowserClient::WebSocketOptions& options,
    ResumeCallback resume) {
  if (g_resuming || !url.SchemeIsWSOrWSS()) {
    return false;
  }
  const GURL top_url = TopUrlToCheck(frame);
  if (top_url.is_empty()) {
    return false;
  }
  AdblockService* service = AdblockService::Get();
  const bool ads_blocked_on_site = orbverse::protections::IsEnabled(
      frame->GetBrowserContext(), top_url,
      orbverse::protections::Feature::kAdsAndTrackers);

  RequestInfo info;
  info.url = url.spec();
  info.host = std::string(url.host());
  info.source_host = std::string(top_url.host());
  info.request_type = "websocket";
  info.third_party = !net::registry_controlled_domains::SameDomainOrHost(
      url, top_url,
      net::registry_controlled_domains::INCLUDE_PRIVATE_REGISTRIES);
  const bool aggressive = UseAggressive(frame->GetBrowserContext(), top_url,
                                        service->GlobalMode());

  service->CheckRequest(
      info, aggressive,
      base::BindOnce(
          [](content::GlobalRenderFrameHostId frame_id,
             bool ads_blocked_on_site, std::string host,
             content::ContentBrowserClient::WebSocketFactory factory, GURL url,
             net::SiteForCookies site_for_cookies,
             std::optional<std::string> user_agent,
             mojo::PendingRemote<network::mojom::WebSocketHandshakeClient>
                 handshake_client,
             content::ContentBrowserClient::WebSocketOptions options,
             ResumeCallback resume, CheckResult result) {
            content::RenderFrameHost* frame =
                content::RenderFrameHost::FromID(frame_id);
            if (!frame) {
              return;  // The frame went away; so does the socket.
            }
            // With ads allowed on the site only security lists apply. A
            // `$redirect` makes no sense for a socket: treat it as a block.
            const bool applies = ads_blocked_on_site || result.security;
            if (applies && (result.block || !result.redirect.empty())) {
              if (content::WebContents* contents =
                      content::WebContents::FromRenderFrameHost(frame)) {
                AdblockTabHelper::CreateForWebContents(contents);
                AdblockTabHelper::FromWebContents(contents)->OnRequestBlocked(
                    host, result.category);
              }
              // Dropping the handshake client fails the connection.
              return;
            }
            base::AutoReset<bool> resuming(&g_resuming, true);
            std::move(resume).Run(frame, std::move(factory), url,
                                  site_for_cookies, user_agent,
                                  std::move(handshake_client),
                                  std::move(options));
          },
          frame->GetGlobalId(), ads_blocked_on_site, info.host,
          std::move(factory), url, site_for_cookies, user_agent,
          std::move(handshake_client), std::move(options), std::move(resume)));
  return true;
}

}  // namespace orbverse_adblock
