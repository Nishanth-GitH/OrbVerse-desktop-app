// Copyright 2026 The Orbverse Project. All rights reserved.
// Use of this source code is governed by a BSD-style license that can be
// found in the LICENSE file.

#ifndef CHROME_BROWSER_UI_WEBUI_ORBVERSE_ADBLOCK_ADBLOCK_PAGE_HANDLER_H_
#define CHROME_BROWSER_UI_WEBUI_ORBVERSE_ADBLOCK_ADBLOCK_PAGE_HANDLER_H_

#include <string>

#include "base/memory/raw_ptr.h"
#include "base/memory/weak_ptr.h"
#include "base/scoped_observation.h"
#include "base/timer/timer.h"
#include "chrome/browser/orbverse/adblock/adblock_service.h"
#include "chrome/browser/ui/webui/orbverse/adblock/adblock_settings.mojom.h"
#include "components/prefs/pref_change_registrar.h"
#include "mojo/public/cpp/bindings/pending_receiver.h"
#include "mojo/public/cpp/bindings/pending_remote.h"
#include "mojo/public/cpp/bindings/receiver.h"
#include "mojo/public/cpp/bindings/remote.h"

class Profile;

namespace orbverse_adblock {

// Backend of chrome://adblock and chrome://adblock-internals. Settings are
// browser-wide (local state) except allowed sites and "Blocked so far",
// which belong to the profile; a private window edits its regular profile,
// as Settings does.
class AdblockPageHandler : public settings::mojom::PageHandler,
                           public AdblockService::Observer {
 public:
  AdblockPageHandler(
      mojo::PendingReceiver<settings::mojom::PageHandler> receiver,
      mojo::PendingRemote<settings::mojom::Page> page,
      Profile* profile);
  AdblockPageHandler(const AdblockPageHandler&) = delete;
  AdblockPageHandler& operator=(const AdblockPageHandler&) = delete;
  ~AdblockPageHandler() override;

  // settings::mojom::PageHandler:
  void GetState(GetStateCallback callback) override;
  void SetEnabled(bool enabled) override;
  void SetMode(int32_t mode) override;
  void SetGroupEnabled(int32_t group, bool enabled) override;
  void SetListEnabled(const std::string& id, bool enabled) override;
  void SetAutoUpdate(bool enabled) override;
  void UpdateNow() override;
  void ResetTotals() override;
  void SetCustomRules(const std::string& rules) override;
  void AddCustomList(const std::string& url,
                     AddCustomListCallback callback) override;
  void RemoveCustomList(const std::string& url) override;
  void AddAllowedSite(const std::string& site,
                      AddAllowedSiteCallback callback) override;
  void RemoveAllowedSite(const std::string& site) override;
  void GetInternals(GetInternalsCallback callback) override;

  // AdblockService::Observer:
  void OnAdblockStateChanged() override;

 private:
  // Coalesces bursts of pref changes into one page notification.
  void ScheduleNotify();
  void Notify();

  mojo::Receiver<settings::mojom::PageHandler> receiver_;
  mojo::Remote<settings::mojom::Page> page_;
  // The regular profile (never off-the-record).
  raw_ptr<Profile> profile_;
  PrefChangeRegistrar local_state_registrar_;
  PrefChangeRegistrar profile_registrar_;
  base::ScopedObservation<AdblockService, AdblockService::Observer>
      service_observation_{this};
  base::OneShotTimer notify_timer_;
  base::WeakPtrFactory<AdblockPageHandler> weak_factory_{this};
};

}  // namespace orbverse_adblock

#endif  // CHROME_BROWSER_UI_WEBUI_ORBVERSE_ADBLOCK_ADBLOCK_PAGE_HANDLER_H_
