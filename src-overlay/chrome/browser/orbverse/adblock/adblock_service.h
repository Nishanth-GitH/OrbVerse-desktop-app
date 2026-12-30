// Copyright 2026 The Orbverse Project. All rights reserved.
// Use of this source code is governed by a BSD-style license that can be
// found in the LICENSE file.

#ifndef CHROME_BROWSER_ORBVERSE_ADBLOCK_ADBLOCK_SERVICE_H_
#define CHROME_BROWSER_ORBVERSE_ADBLOCK_ADBLOCK_SERVICE_H_

#include <map>
#include <memory>
#include <string>
#include <vector>

#include "base/files/file_path.h"
#include "base/functional/callback.h"
#include "base/memory/raw_ptr.h"
#include "base/memory/scoped_refptr.h"
#include "base/memory/weak_ptr.h"
#include "base/observer_list.h"
#include "base/observer_list_types.h"
#include "base/sequence_checker.h"
#include "base/task/sequenced_task_runner.h"
#include "base/threading/sequence_bound.h"
#include "base/time/time.h"
#include "base/timer/timer.h"
#include "components/orbverse_adblock/core/adblock_types.h"
#include "components/orbverse_adblock/core/engine_pair.h"
#include "components/prefs/pref_change_registrar.h"

class GURL;
class PrefService;

namespace network {
class SharedURLLoaderFactory;
}

namespace orbverse_adblock {

class AdblockListUpdater;

// Browser-wide ad blocker service (docs/ADBLOCK-PLAN.md 2.5, 2.7). One per
// browser process, shared by all profiles. Lives on the UI thread; the
// engines live on a dedicated sequence and are never touched from the UI
// thread. Created by AdblockMainExtraParts at PreProfileInit and destroyed at
// PostMainMessageLoopRun.
class AdblockService {
 public:
  class Observer : public base::CheckedObserver {
   public:
    // Lists were updated, the engine was rebuilt, or settings changed.
    virtual void OnAdblockStateChanged() {}
  };

  // Status of one list, for Settings and the panel.
  struct ListStatus {
    ListStatus();
    ListStatus(const ListStatus&);
    ListStatus& operator=(const ListStatus&);
    ~ListStatus();

    std::string id;
    std::string title;
    int group = 0;
    bool enabled = false;
    base::Time updated;
    int rule_lines = 0;
    // Last update error ("" if the last attempt worked).
    std::string error;
  };

  // A list the user added by its address.
  struct CustomListStatus {
    CustomListStatus();
    CustomListStatus(const CustomListStatus&);
    CustomListStatus& operator=(const CustomListStatus&);
    ~CustomListStatus();

    std::string url;
    base::Time updated;
    int rule_lines = 0;
    std::string error;
  };

  // Engine facts for chrome://adblock-internals.
  struct Internals {
    bool engine_ready = false;
    bool has_default_engine = false;
    size_t default_dat_size = 0;
    size_t resources_size = 0;
    int cold_start_pass_through = 0;
    size_t suspended_sites = 0;
    std::string engine_version;
    std::string dir;
  };

  // nullptr before PreProfileInit and after shutdown started.
  static AdblockService* Get();

  AdblockService(PrefService* local_state,
                 scoped_refptr<network::SharedURLLoaderFactory> url_loader_factory,
                 base::FilePath user_data_dir,
                 std::string ui_language);
  AdblockService(const AdblockService&) = delete;
  AdblockService& operator=(const AdblockService&) = delete;
  ~AdblockService();

  // Loads the cached engine (or builds one from the stored / bundled lists)
  // and schedules list updates after startup.
  void Start();

  bool IsEnabled() const;
  bool IsEnabledInPrivate() const;
  Mode GlobalMode() const;
  bool engine_ready() const { return engine_ready_; }

  // Engine queries. Callbacks run on the UI thread. Requests that arrive
  // before the engine is loaded wait up to 400 ms (docs/ADBLOCK-PLAN.md
  // 2.5), then get an empty result (allowed).
  void CheckRequest(const RequestInfo& request,
                    bool aggressive,
                    base::OnceCallback<void(CheckResult)> callback);
  // Document-level check of a top-level URL against `$document` rules
  // (docs/SECURITY-SPEED-PLAN.md 12.3). The result's `security` flag says
  // whether the matching list is a safety (phishing / malware) list. If the
  // engine is not loaded yet the result is empty (never blocks).
  void CheckDocument(const GURL& url,
                     base::OnceCallback<void(CheckResult)> callback);
  // `$csp` directives for a document or sub-frame response (empty if none,
  // or if the engine is not loaded yet; never waits for it).
  void GetCsp(const RequestInfo& request,
              base::OnceCallback<void(std::string)> callback);
  void GetCosmetic(const std::string& url,
                   bool aggressive,
                   base::OnceCallback<void(CosmeticPayload)> callback);
  void GetHiddenSelectors(
      std::vector<std::string> classes,
      std::vector<std::string> ids,
      std::vector<std::string> exceptions,
      base::OnceCallback<void(std::vector<std::string>)> callback);

  // Lists.
  std::vector<std::string> EnabledListIds() const;
  std::vector<ListStatus> GetListStatus() const;
  void SetListEnabled(const std::string& id, bool enabled);
  void UpdateListsNow();

  // The user's own rules (one per line) and lists added by address.
  void SetCustomRules(const std::string& rules);
  std::vector<CustomListStatus> GetCustomListStatus() const;
  // Returns an error message, or "" if the list was added (it downloads in
  // the background).
  std::string AddCustomList(const std::string& url);
  void RemoveCustomList(const std::string& url);

  // Crash-loop guard (docs/ADBLOCK-PLAN.md 3.6): after a few renderer
  // crashes on a site, cosmetic filtering (scriptlets included) is skipped
  // there until the next list update.
  void RecordCosmeticFailure(const GURL& top_url);
  bool IsCosmeticSuspended(const GURL& top_url) const;
  // Errors of the isolated-world content scripts (procedural filters,
  // generic-hiding collector) only switch those scripts off on the site:
  // one bad procedural rule must not also stop the scriptlets (on YouTube
  // the scriptlets are what removes video ads).
  void RecordContentScriptFailure(const GURL& top_url);
  bool IsContentScriptSuspended(const GURL& top_url) const;

  void GetInternals(base::OnceCallback<void(Internals)> callback);

  void AddObserver(Observer* observer);
  void RemoveObserver(Observer* observer);

  // Called by AdblockListUpdater when stored lists changed.
  void OnListsChanged(bool custom_only);
  // Called by AdblockListUpdater when new verified resources are stored.
  void OnResourcesChanged();

  const base::FilePath& dir() const { return dir_; }

 private:
  struct PendingQuery;

  void RebuildDefaultEngine(bool force);
  void OnDefaultEngineBuilt(BuiltEngine built);
  void OnDefaultEngineLoaded(bool ok);
  void ReloadCustomEngine();
  void OnCustomListsRead(std::vector<std::string> texts);
  void ReloadResources();
  void OnResourcesRead(std::string json);
  void OnPrefChanged();
  void OnModeChanged();
  void FlushPending(bool engine_available);
  void NotifyObservers();

  SEQUENCE_CHECKER(sequence_checker_);

  const raw_ptr<PrefService> local_state_;
  scoped_refptr<network::SharedURLLoaderFactory> url_loader_factory_;
  const base::FilePath dir_;
  // UI language ("en-GB"), picks the regional list.
  const std::string ui_language_;
  scoped_refptr<base::SequencedTaskRunner> engine_runner_;
  base::SequenceBound<EnginePair> engine_;
  std::unique_ptr<AdblockListUpdater> updater_;
  PrefChangeRegistrar pref_change_registrar_;

  bool started_ = false;
  bool engine_ready_ = false;
  bool rebuild_in_flight_ = false;
  bool rebuild_again_ = false;
  base::OneShotTimer rebuild_debounce_;

  std::vector<std::unique_ptr<PendingQuery>> pending_;
  base::OneShotTimer pending_timeout_;

  // Site -> number of cosmetic failures since the last list update.
  std::map<std::string, int> cosmetic_failures_;
  // Site -> number of content-script errors since the last list update.
  std::map<std::string, int> content_script_failures_;

  base::ObserverList<Observer> observers_;
  base::WeakPtrFactory<AdblockService> weak_factory_{this};
};

}  // namespace orbverse_adblock

#endif  // CHROME_BROWSER_ORBVERSE_ADBLOCK_ADBLOCK_SERVICE_H_
