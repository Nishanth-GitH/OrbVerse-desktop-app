// Copyright 2026 The Orbverse Project. All rights reserved.
// Use of this source code is governed by a BSD-style license that can be
// found in the LICENSE file.

#ifndef CHROME_BROWSER_ORBVERSE_ADBLOCK_COSMETIC_RESOURCES_HOST_H_
#define CHROME_BROWSER_ORBVERSE_ADBLOCK_COSMETIC_RESOURCES_HOST_H_

#include <string>
#include <vector>

#include "components/orbverse_adblock/common/adblock.mojom.h"
#include "content/public/browser/global_routing_id.h"
#include "mojo/public/cpp/bindings/pending_receiver.h"

class GURL;

namespace content {
class RenderFrameHost;
}

namespace orbverse_adblock {

// Answers the renderer's CosmeticFrameObserver (docs/ADBLOCK-PLAN.md 2.6).
// One per frame connection, self-owned by its Mojo receiver. UI thread.
class CosmeticResourcesHost : public mojom::CosmeticResources {
 public:
  // Binder registered in chrome_browser_interface_binders.cc.
  static void Bind(content::RenderFrameHost* frame,
                   mojo::PendingReceiver<mojom::CosmeticResources> receiver);

  explicit CosmeticResourcesHost(content::GlobalRenderFrameHostId frame_id);
  CosmeticResourcesHost(const CosmeticResourcesHost&) = delete;
  CosmeticResourcesHost& operator=(const CosmeticResourcesHost&) = delete;
  ~CosmeticResourcesHost() override;

  // mojom::CosmeticResources:
  void GetForUrl(const GURL& url, GetForUrlCallback callback) override;
  void HiddenSelectors(const std::vector<std::string>& classes,
                       const std::vector<std::string>& ids,
                       const std::vector<std::string>& exceptions,
                       HiddenSelectorsCallback callback) override;
  void ReportHidden(uint32_t count, uint32_t cookie_count) override;
  void ReportContentScriptError() override;

 private:
  const content::GlobalRenderFrameHostId frame_id_;
};

}  // namespace orbverse_adblock

#endif  // CHROME_BROWSER_ORBVERSE_ADBLOCK_COSMETIC_RESOURCES_HOST_H_
