// Copyright 2026 The Orbverse Project. All rights reserved.
// Use of this source code is governed by a BSD-style license that can be
// found in the LICENSE file.

#ifndef CHROME_RENDERER_ORBVERSE_ADBLOCK_COSMETIC_FRAME_OBSERVER_H_
#define CHROME_RENDERER_ORBVERSE_ADBLOCK_COSMETIC_FRAME_OBSERVER_H_

#include <string>
#include <vector>

#include "base/memory/weak_ptr.h"
#include "base/timer/timer.h"
#include "components/orbverse_adblock/common/adblock.mojom.h"
#include "content/public/renderer/render_frame_observer.h"
#include "mojo/public/cpp/bindings/associated_remote.h"
#include "url/gurl.h"

namespace orbverse_adblock {

// Cosmetic filtering and scriptlets in one frame (docs/ADBLOCK-PLAN.md 2.6).
// When a document element is created (before any page script runs):
//   1. asks the browser for the page's cosmetic resources (sync Mojo call);
//   2. runs the scriptlets in the page's main world;
//   3. inserts the specific hide rules as a user-origin stylesheet, which
//      page CSS cannot override;
//   4. starts a small collector script in an isolated world that records
//      new classes and ids (MutationObserver); the observer polls it and
//      asks the browser for matching generic hide selectors;
//   5. runs the page's procedural filters (`:has-text`, `:upward`,
//      `:remove()`, `:style()`, ...) in the same isolated world.
// Created for every frame in ChromeContentRendererClient::RenderFrameCreated
// (patch adblock/0005); deletes itself with the frame.
class CosmeticFrameObserver : public content::RenderFrameObserver {
 public:
  explicit CosmeticFrameObserver(content::RenderFrame* render_frame);
  CosmeticFrameObserver(const CosmeticFrameObserver&) = delete;
  CosmeticFrameObserver& operator=(const CosmeticFrameObserver&) = delete;

  // content::RenderFrameObserver:
  void DidCreateDocumentElement() override;
  void DidDispatchDOMContentLoadedEvent() override;
  void DidFinishLoad() override;
  void OnDestruct() override;

 private:
  ~CosmeticFrameObserver() override;

  mojom::CosmeticResources* GetResources();
  // The URL whose rules apply to this document: its own for http(s), the
  // parent's for about:blank / about:srcdoc children of an http(s) page
  // (ads are often written into such frames); empty otherwise.
  GURL RulesUrl() const;
  void InsertHideRules(const std::vector<std::string>& selectors);
  // Runs `script` in the ad blocker's isolated world; false if it threw.
  bool RunInIsolatedWorld(const std::string& script);
  // Tells the browser (once per document) that a content script failed, for
  // the crash-loop guard (docs/ADBLOCK-PLAN.md 3.6).
  void ReportScriptError();
  void Poll();
  void PollProcedural();
  void OnHiddenSelectors(const std::vector<std::string>& selectors);
  void CountAndReport(const std::vector<std::string>& selectors);

  // Frame-associated (ordered with the frame's commit IPC), so the sync
  // GetForUrl() at document creation never waits on the new document's
  // BrowserInterfaceBroker.
  mojo::AssociatedRemote<mojom::CosmeticResources> resources_;
  // Exceptions from the page's payload, passed back for generic lookups.
  std::vector<std::string> exceptions_;
  // Specific hide selectors, counted once at DOMContentLoaded.
  std::vector<std::string> specific_selectors_;
  bool active_ = false;
  bool generic_ = false;
  // Procedural filters (`:has-text`, `:upward`, `:remove()`, ...) run.
  bool procedural_ = false;
  bool script_error_reported_ = false;
  int polls_ = 0;
  base::RepeatingTimer poll_timer_;
  base::WeakPtrFactory<CosmeticFrameObserver> weak_factory_{this};
};

}  // namespace orbverse_adblock

#endif  // CHROME_RENDERER_ORBVERSE_ADBLOCK_COSMETIC_FRAME_OBSERVER_H_
