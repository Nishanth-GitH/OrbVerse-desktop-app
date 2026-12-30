// Copyright 2026 The Orbverse Project. All rights reserved.
// Use of this source code is governed by a BSD-style license that can be
// found in the LICENSE file.

#include "chrome/browser/orbverse/adblock/cosmetic_resources_host.h"

#include <memory>
#include <utility>

#include "base/functional/bind.h"
#include "chrome/browser/orbverse/adblock/adblock_service.h"
#include "chrome/browser/orbverse/adblock/adblock_site_settings.h"
#include "chrome/browser/orbverse/adblock/adblock_tab_helper.h"
#include "chrome/browser/orbverse/protections/orbverse_protections.h"
#include "content/public/browser/render_frame_host.h"
#include "content/public/browser/web_contents.h"
#include "mojo/public/cpp/bindings/self_owned_associated_receiver.h"
#include "mojo/public/cpp/bindings/self_owned_receiver.h"
#include "url/gurl.h"

namespace orbverse_adblock {

namespace {

mojom::CosmeticPayloadPtr Disabled() {
  auto payload = mojom::CosmeticPayload::New();
  payload->enabled = false;
  return payload;
}

mojom::CosmeticPayloadPtr ToMojo(CosmeticPayload in) {
  auto payload = mojom::CosmeticPayload::New();
  payload->enabled = true;
  payload->hide_selectors = std::move(in.hide_selectors);
  payload->procedural_actions = std::move(in.procedural_actions);
  payload->exceptions = std::move(in.exceptions);
  payload->scriptlets = std::move(in.scriptlets);
  payload->generichide = in.generichide;
  return payload;
}

}  // namespace

// static
void CosmeticResourcesHost::Bind(
    content::RenderFrameHost* frame,
    mojo::PendingReceiver<mojom::CosmeticResources> receiver) {
  mojo::MakeSelfOwnedReceiver(
      std::make_unique<CosmeticResourcesHost>(frame->GetGlobalId()),
      std::move(receiver));
}

// static
void CosmeticResourcesHost::BindAssociated(
    content::RenderFrameHost* frame,
    mojo::PendingAssociatedReceiver<mojom::CosmeticResources> receiver) {
  if (!frame) {
    return;
  }
  mojo::MakeSelfOwnedAssociatedReceiver(
      std::make_unique<CosmeticResourcesHost>(frame->GetGlobalId()),
      std::move(receiver));
}

CosmeticResourcesHost::CosmeticResourcesHost(
    content::GlobalRenderFrameHostId frame_id)
    : frame_id_(frame_id) {}

CosmeticResourcesHost::~CosmeticResourcesHost() = default;

void CosmeticResourcesHost::GetForUrl(const GURL& url,
                                      GetForUrlCallback callback) {
  AdblockService* service = AdblockService::Get();
  content::RenderFrameHost* frame = content::RenderFrameHost::FromID(frame_id_);
  if (!service || !frame || !url.SchemeIsHTTPOrHTTPS() ||
      !IsActiveForContext(frame->GetBrowserContext())) {
    std::move(callback).Run(Disabled());
    return;
  }
  // The renderer asks while the document commits, before the browser has
  // recorded the commit, so for a main frame the asked-for URL is the page.
  content::RenderFrameHost* top = frame->GetOutermostMainFrame();
  const GURL top_url = top == frame ? url : top->GetLastCommittedURL();
  // Cosmetic filtering belongs to "Ads and trackers" (security lists are
  // network rules only). The crash-loop guard switches it off on sites where
  // it kept failing.
  if (!orbverse::protections::IsEnabled(
          frame->GetBrowserContext(), top_url,
          orbverse::protections::Feature::kAdsAndTrackers) ||
      service->IsCosmeticSuspended(top_url)) {
    std::move(callback).Run(Disabled());
    return;
  }
  const bool aggressive =
      UseAggressive(frame->GetBrowserContext(), top_url, service->GlobalMode());
  // After repeated content-script errors on the site, the isolated-world
  // scripts (generic hiding collector, procedural filters) stay off there;
  // scriptlets and the specific hide rules still apply.
  const bool content_scripts_off = service->IsContentScriptSuspended(top_url);
  service->GetCosmetic(
      url.spec(), aggressive,
      base::BindOnce(
          [](GetForUrlCallback cb, bool content_scripts_off,
             CosmeticPayload payload) {
            if (content_scripts_off) {
              payload.procedural_actions.clear();
              payload.generichide = true;
            }
            std::move(cb).Run(ToMojo(std::move(payload)));
          },
          std::move(callback), content_scripts_off));
}

void CosmeticResourcesHost::HiddenSelectors(
    const std::vector<std::string>& classes,
    const std::vector<std::string>& ids,
    const std::vector<std::string>& exceptions,
    HiddenSelectorsCallback callback) {
  AdblockService* service = AdblockService::Get();
  // Bound the work a page can ask for in one call.
  constexpr size_t kMaxItems = 1000;
  if (!service || classes.size() > kMaxItems || ids.size() > kMaxItems ||
      exceptions.size() > 10 * kMaxItems) {
    std::move(callback).Run({});
    return;
  }
  // The Mojo callback takes `const std::vector<std::string>&`; the service
  // answers with a vector by value.
  service->GetHiddenSelectors(
      classes, ids, exceptions,
      base::BindOnce(
          [](HiddenSelectorsCallback cb, std::vector<std::string> selectors) {
            std::move(cb).Run(selectors);
          },
          std::move(callback)));
}

void CosmeticResourcesHost::ReportHidden(uint32_t count,
                                         uint32_t cookie_count) {
  if (count == 0) {
    return;
  }
  const uint32_t new_total = count;
  const uint32_t new_cookie = cookie_count;
  content::RenderFrameHost* frame = content::RenderFrameHost::FromID(frame_id_);
  if (!frame) {
    return;
  }
  content::WebContents* contents =
      content::WebContents::FromRenderFrameHost(frame);
  if (!contents) {
    return;
  }
  AdblockTabHelper::CreateForWebContents(contents);
  AdblockTabHelper::FromWebContents(contents)->OnElementsHidden(new_total,
                                                                new_cookie);
}

void CosmeticResourcesHost::ReportContentScriptError() {
  AdblockService* service = AdblockService::Get();
  content::RenderFrameHost* frame = content::RenderFrameHost::FromID(frame_id_);
  if (!service || !frame) {
    return;
  }
  service->RecordContentScriptFailure(
      frame->GetOutermostMainFrame()->GetLastCommittedURL());
}

}  // namespace orbverse_adblock
