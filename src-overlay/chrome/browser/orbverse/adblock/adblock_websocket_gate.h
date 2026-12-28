// Copyright 2026 The Orbverse Project. All rights reserved.
// Use of this source code is governed by a BSD-style license that can be
// found in the LICENSE file.

#ifndef CHROME_BROWSER_ORBVERSE_ADBLOCK_ADBLOCK_WEBSOCKET_GATE_H_
#define CHROME_BROWSER_ORBVERSE_ADBLOCK_ADBLOCK_WEBSOCKET_GATE_H_

#include <optional>
#include <string>

#include "base/functional/callback.h"
#include "content/public/browser/content_browser_client.h"
#include "mojo/public/cpp/bindings/pending_remote.h"
#include "services/network/public/mojom/websocket.mojom-forward.h"

class GURL;

namespace content {
class RenderFrameHost;
}

namespace net {
class SiteForCookies;
}

namespace orbverse_adblock {

// WebSocket blocking (docs/ADBLOCK-PLAN.md 2.5). WebSockets do not go
// through URLLoaderFactory, so ChromeContentBrowserClient asks this gate
// first (patch adblock/0008):
//   * WillInterceptWebSocket() returns true when WantsToIntercept();
//   * CreateWebSocket() calls Defer(). If it returns true, the gate owns the
//     connection: it checks the address on the engine sequence and then
//     either drops it (blocked: the page sees a failed connection) or calls
//     `resume`, which re-enters CreateWebSocket(); Defer() returns false for
//     that re-entry so the normal path (extensions proxy or direct connect)
//     runs.
// UI thread.
class AdblockWebSocketGate {
 public:
  using ResumeCallback = base::OnceCallback<void(
      content::RenderFrameHost*,
      content::ContentBrowserClient::WebSocketFactory,
      const GURL&,
      const net::SiteForCookies&,
      const std::optional<std::string>&,
      mojo::PendingRemote<network::mojom::WebSocketHandshakeClient>,
      content::ContentBrowserClient::WebSocketOptions)>;

  AdblockWebSocketGate() = delete;

  // Whether sockets of `frame` should be checked.
  static bool WantsToIntercept(content::RenderFrameHost* frame);

  // Takes the arguments (moving from `factory`, `handshake_client` and
  // `options`) and returns true if the gate handles the connection.
  static bool Defer(
      content::RenderFrameHost* frame,
      content::ContentBrowserClient::WebSocketFactory& factory,
      const GURL& url,
      const net::SiteForCookies& site_for_cookies,
      const std::optional<std::string>& user_agent,
      mojo::PendingRemote<network::mojom::WebSocketHandshakeClient>&
          handshake_client,
      content::ContentBrowserClient::WebSocketOptions& options,
      ResumeCallback resume);
};

}  // namespace orbverse_adblock

#endif  // CHROME_BROWSER_ORBVERSE_ADBLOCK_ADBLOCK_WEBSOCKET_GATE_H_
