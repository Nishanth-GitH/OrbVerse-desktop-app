// Copyright 2026 The Orbverse Project. All rights reserved.
// Use of this source code is governed by a BSD-style license that can be
// found in the LICENSE file.

#include "chrome/browser/orbverse/adblock/adblock_service.h"

#include <algorithm>
#include <optional>
#include <string_view>
#include <utility>

#include "base/check.h"
#include "base/command_line.h"
#include "base/files/file_util.h"
#include "base/files/file_path.h"
#include "base/functional/bind.h"
#include "base/functional/callback_helpers.h"
#include "base/hash/hash.h"
#include "base/json/json_reader.h"
#include "base/json/json_writer.h"
#include "base/json/values_util.h"
#include "base/strings/string_number_conversions.h"
#include "base/task/thread_pool.h"
#include "base/values.h"
#include "chrome/browser/orbverse/adblock/adblock_list_updater.h"
#include "chrome/grit/browser_resources.h"
#include "components/orbverse_adblock/core/filter_list_catalog.h"
#include "components/orbverse_adblock/core/pref_names.h"
#include "components/orbverse_adblock/rs/src/ffi.rs.h"
#include "components/prefs/pref_service.h"
#include "components/prefs/scoped_user_pref_update.h"
#include "services/network/public/cpp/shared_url_loader_factory.h"
#include "ui/base/resource/resource_bundle.h"
#include "url/gurl.h"
#include "url/url_constants.h"

namespace orbverse_adblock {

namespace {

AdblockService* g_service = nullptr;

constexpr char kListsDir[] = "lists";
constexpr char kDefaultDat[] = "engine-default.dat";
constexpr char kDefaultMeta[] = "engine-default.json";
constexpr char kResourcesFile[] = "resources.json";
constexpr base::TimeDelta kColdStartHold = base::Milliseconds(400);
constexpr base::TimeDelta kRebuildDebounce = base::Seconds(10);
// Cosmetic failures on one site before the crash-loop guard switches
// cosmetic filtering off there (docs/ADBLOCK-PLAN.md 3.6).
constexpr int kMaxCosmeticFailures = 3;
constexpr size_t kMaxCustomLists = 20;
constexpr size_t kMaxCustomRulesBytes = 1024 * 1024;
constexpr char kCustomStatePrefix[] = "custom:";

// Test-only: a local list file added to the default engine; list downloads
// are disabled (docs/ADBLOCK-PLAN.md 7.4).
constexpr char kTestListSwitch[] = "orbverse-adblock-test-list";

struct ListToLoad {
  std::string id;
  bool trusted = false;
  int bundled_resource_id = 0;
  base::FilePath override_path;
};

int BundledResourceId(std::string_view id) {
  if (id == "easylist") {
    return IDR_ORBVERSE_ADBLOCK_EASYLIST;
  }
  if (id == "easyprivacy") {
    return IDR_ORBVERSE_ADBLOCK_EASYPRIVACY;
  }
  if (id == "easylist-cookie") {
    return IDR_ORBVERSE_ADBLOCK_EASYLIST_COOKIE;
  }
  if (id == "orbverse-unbreak") {
    return IDR_ORBVERSE_ADBLOCK_UNBREAK;
  }
  return 0;
}

std::string EngineVersion() {
  rust::String v = engine_version();
  return std::string(v.data(), v.size());
}

// Background (MayBlock): reads the stored lists (falling back to the
// bundled snapshot) and returns the cached DAT if it was built from exactly
// these lists, else builds a new one and caches it.
BuiltEngine LoadOrBuildEngine(base::FilePath dir,
                              std::vector<ListToLoad> lists,
                              bool force) {
  const base::FilePath lists_dir = dir.AppendASCII(kListsDir);
  base::CreateDirectory(lists_dir);

  std::vector<ListSource> sources;
  std::string key = EngineVersion();
  for (ListToLoad& list : lists) {
    std::string text;
    const base::FilePath path = list.override_path.empty()
                                    ? lists_dir.AppendASCII(list.id + ".txt")
                                    : list.override_path;
    if (!base::ReadFileToString(path, &text) || text.empty()) {
      if (list.bundled_resource_id && ui::ResourceBundle::HasSharedInstance()) {
        text = ui::ResourceBundle::GetSharedInstance().LoadDataResourceString(
            list.bundled_resource_id);
        if (!text.empty()) {
          base::WriteFile(path, text);
        }
      }
    }
    if (text.empty()) {
      continue;
    }
    key += ";" + list.id + ":" + base::NumberToString(base::FastHash(text));
    sources.emplace_back(list.id, std::move(text), list.trusted);
  }

  const base::FilePath dat_path = dir.AppendASCII(kDefaultDat);
  const base::FilePath meta_path = dir.AppendASCII(kDefaultMeta);
  if (!force) {
    std::string meta_json;
    if (base::ReadFileToString(meta_path, &meta_json)) {
      std::optional<base::DictValue> meta =
          base::JSONReader::ReadDict(meta_json, base::JSON_PARSE_RFC);
      const std::string* stored_key = meta ? meta->FindString("key") : nullptr;
      const base::ListValue* ids = meta ? meta->FindList("lists") : nullptr;
      if (stored_key && *stored_key == key && ids) {
        std::optional<std::vector<uint8_t>> dat =
            base::ReadFileToBytes(dat_path);
        if (dat && !dat->empty()) {
          BuiltEngine cached;
          cached.dat = std::move(*dat);
          for (const base::Value& id : *ids) {
            if (id.is_string()) {
              cached.list_ids.push_back(id.GetString());
            }
          }
          return cached;
        }
      }
    }
  }

  BuiltEngine built = BuildSerializedEngine(std::move(sources));
  // The DAT carries a checksum, so a torn write is detected at load time and
  // the engine is rebuilt; the meta file is written last.
  base::DeleteFile(meta_path);
  if (base::WriteFile(dat_path, built.dat)) {
    base::DictValue meta;
    meta.Set("key", key);
    base::ListValue ids;
    for (const std::string& id : built.list_ids) {
      ids.Append(id);
    }
    meta.Set("lists", std::move(ids));
    if (std::optional<std::string> json = base::WriteJson(meta)) {
      base::WriteFile(meta_path, *json);
    }
  }
  return built;
}

void DeleteCachedEngine(base::FilePath dir) {
  base::DeleteFile(dir.AppendASCII(kDefaultMeta));
  base::DeleteFile(dir.AppendASCII(kDefaultDat));
}

std::vector<std::string> ReadCustomLists(base::FilePath dir,
                                         std::vector<std::string> files) {
  std::vector<std::string> texts;
  for (const std::string& file : files) {
    std::string text;
    if (base::ReadFileToString(dir.AppendASCII(kListsDir).AppendASCII(file),
                               &text) &&
        !text.empty()) {
      texts.push_back(std::move(text));
    }
  }
  return texts;
}

std::string ReadVerifiedResources(base::FilePath dir) {
  // AdblockListUpdater only stores resources.json after the Ed25519
  // signature checked out, so the stored copy is trusted.
  std::string json;
  base::ReadFileToString(dir.AppendASCII(kResourcesFile), &json);
  return json;
}

}  // namespace

struct AdblockService::PendingQuery {
  // Runs the query against the engine.
  base::OnceClosure dispatch;
  // Answers without the engine (cold-start timeout).
  base::OnceClosure fallback;
};

AdblockService::ListStatus::ListStatus() = default;
AdblockService::ListStatus::ListStatus(const ListStatus&) = default;
AdblockService::ListStatus& AdblockService::ListStatus::operator=(
    const ListStatus&) = default;
AdblockService::ListStatus::~ListStatus() = default;

AdblockService::CustomListStatus::CustomListStatus() = default;
AdblockService::CustomListStatus::CustomListStatus(const CustomListStatus&) =
    default;
AdblockService::CustomListStatus& AdblockService::CustomListStatus::operator=(
    const CustomListStatus&) = default;
AdblockService::CustomListStatus::~CustomListStatus() = default;

// static
AdblockService* AdblockService::Get() {
  return g_service;
}

AdblockService::AdblockService(
    PrefService* local_state,
    scoped_refptr<network::SharedURLLoaderFactory> url_loader_factory,
    base::FilePath user_data_dir,
    std::string ui_language)
    : local_state_(local_state),
      url_loader_factory_(std::move(url_loader_factory)),
      dir_(user_data_dir.AppendASCII("OrbverseAdblock")),
      ui_language_(std::move(ui_language)),
      engine_runner_(base::ThreadPool::CreateSequencedTaskRunner(
          {base::MayBlock(), base::TaskPriority::USER_BLOCKING,
           base::TaskShutdownBehavior::SKIP_ON_SHUTDOWN})),
      engine_(engine_runner_) {
  DCHECK(!g_service);
  g_service = this;
  updater_ = std::make_unique<AdblockListUpdater>(this, local_state_,
                                                  url_loader_factory_, dir_);
  pref_change_registrar_.Init(local_state_);
  pref_change_registrar_.Add(
      prefs::kEnabled, base::BindRepeating(&AdblockService::OnPrefChanged,
                                           base::Unretained(this)));
  pref_change_registrar_.Add(
      prefs::kMode, base::BindRepeating(&AdblockService::OnModeChanged,
                                        base::Unretained(this)));
  pref_change_registrar_.Add(
      prefs::kListsEnabled, base::BindRepeating(&AdblockService::OnModeChanged,
                                                base::Unretained(this)));
  pref_change_registrar_.Add(
      prefs::kCustomRules,
      base::BindRepeating(&AdblockService::ReloadCustomEngine,
                          base::Unretained(this)));
}

AdblockService::~AdblockService() {
  DCHECK_CALLED_ON_VALID_SEQUENCE(sequence_checker_);
  // Answer anything still waiting so no Mojo callback is dropped unrun.
  FlushPending(/*engine_available=*/false);
  updater_.reset();
  g_service = nullptr;
}

void AdblockService::Start() {
  DCHECK_CALLED_ON_VALID_SEQUENCE(sequence_checker_);
  if (started_) {
    return;
  }
  started_ = true;
  RebuildDefaultEngine(/*force=*/false);
  ReloadCustomEngine();
  ReloadResources();
  if (!base::CommandLine::ForCurrentProcess()->HasSwitch(kTestListSwitch)) {
    updater_->Start();
  }
}

bool AdblockService::IsEnabled() const {
  return local_state_->GetBoolean(prefs::kEnabled);
}

bool AdblockService::IsEnabledInPrivate() const {
  return IsEnabled() && local_state_->GetBoolean(prefs::kEnabledInPrivate);
}

Mode AdblockService::GlobalMode() const {
  return local_state_->GetInteger(prefs::kMode) ==
                 static_cast<int>(Mode::kAggressive)
             ? Mode::kAggressive
             : Mode::kStandard;
}

std::vector<std::string> AdblockService::EnabledListIds() const {
  const base::DictValue& overrides = local_state_->GetDict(prefs::kListsEnabled);
  const Mode mode = GlobalMode();
  std::vector<std::string> ids;
  for (const CatalogEntry& entry : GetCatalog()) {
    bool on = IsOnByDefault(entry, mode, ui_language_);
    if (std::optional<bool> user = overrides.FindBool(entry.id)) {
      on = *user;
    }
    if (on) {
      ids.push_back(entry.id);
    }
  }
  return ids;
}

std::vector<AdblockService::ListStatus> AdblockService::GetListStatus() const {
  const std::vector<std::string> enabled = EnabledListIds();
  const base::DictValue& state = local_state_->GetDict(prefs::kListsState);
  std::vector<ListStatus> out;
  for (const CatalogEntry& entry : GetCatalog()) {
    ListStatus status;
    status.id = entry.id;
    status.title = entry.title;
    status.group = static_cast<int>(entry.group);
    status.enabled = std::find(enabled.begin(), enabled.end(), status.id) !=
                     enabled.end();
    if (const base::DictValue* s = state.FindDict(entry.id)) {
      status.updated = base::ValueToTime(s->Find("fetched")).value_or(base::Time());
      status.rule_lines = s->FindInt("rules").value_or(0);
      if (const std::string* error = s->FindString("error")) {
        status.error = *error;
      }
    }
    out.push_back(std::move(status));
  }
  return out;
}

void AdblockService::SetListEnabled(const std::string& id, bool enabled) {
  if (!FindCatalogEntry(id)) {
    return;
  }
  ScopedDictPrefUpdate update(local_state_, prefs::kListsEnabled);
  update->Set(id, enabled);
}

void AdblockService::UpdateListsNow() {
  updater_->UpdateNow(/*force=*/true);
}

void AdblockService::SetCustomRules(const std::string& rules) {
  // The pref observer rebuilds the custom engine.
  local_state_->SetString(prefs::kCustomRules,
                          rules.size() > kMaxCustomRulesBytes
                              ? rules.substr(0, kMaxCustomRulesBytes)
                              : rules);
}

std::vector<AdblockService::CustomListStatus>
AdblockService::GetCustomListStatus() const {
  const base::DictValue& state = local_state_->GetDict(prefs::kListsState);
  std::vector<CustomListStatus> out;
  for (const base::Value& url : local_state_->GetList(prefs::kCustomLists)) {
    if (!url.is_string()) {
      continue;
    }
    CustomListStatus status;
    status.url = url.GetString();
    if (const base::DictValue* s =
            state.FindDict(kCustomStatePrefix + status.url)) {
      status.updated =
          base::ValueToTime(s->Find("fetched")).value_or(base::Time());
      status.rule_lines = s->FindInt("rules").value_or(0);
      if (const std::string* error = s->FindString("error")) {
        status.error = *error;
      }
    }
    out.push_back(std::move(status));
  }
  return out;
}

std::string AdblockService::AddCustomList(const std::string& url_text) {
  const GURL url(url_text);
  if (!url.is_valid() || !url.SchemeIs(url::kHttpsScheme) ||
      url.host().empty()) {
    return "Use an address that starts with https://";
  }
  const std::string spec = url.spec();
  const base::ListValue& lists = local_state_->GetList(prefs::kCustomLists);
  for (const base::Value& existing : lists) {
    if (existing.is_string() && existing.GetString() == spec) {
      return "This list is already added.";
    }
  }
  if (lists.size() >= kMaxCustomLists) {
    return "You can add up to 20 lists.";
  }
  {
    ScopedListPrefUpdate update(local_state_, prefs::kCustomLists);
    update->Append(spec);
  }
  updater_->UpdateNow(/*force=*/false);
  NotifyObservers();
  return std::string();
}

void AdblockService::RemoveCustomList(const std::string& url) {
  {
    ScopedListPrefUpdate update(local_state_, prefs::kCustomLists);
    update->EraseIf([&](const base::Value& v) {
      return v.is_string() && v.GetString() == url;
    });
  }
  {
    ScopedDictPrefUpdate update(local_state_, prefs::kListsState);
    update->Remove(kCustomStatePrefix + url);
  }
  base::ThreadPool::PostTask(
      FROM_HERE, {base::MayBlock(), base::TaskPriority::BEST_EFFORT},
      base::GetDeleteFileCallback(dir_.AppendASCII(kListsDir).AppendASCII(
          AdblockListUpdater::CustomListFileName(url))));
  ReloadCustomEngine();
}

namespace {

void CountFailure(std::map<std::string, int>& failures, const GURL& top_url) {
  if (!top_url.SchemeIsHTTPOrHTTPS()) {
    return;
  }
  // Keyed by host: a failure on one subdomain says little about others.
  const std::string host(top_url.host());
  constexpr size_t kMaxTrackedSites = 1000;
  if (failures.size() >= kMaxTrackedSites && !failures.contains(host)) {
    return;
  }
  ++failures[host];
}

bool TooManyFailures(const std::map<std::string, int>& failures,
                     const GURL& top_url) {
  if (!top_url.SchemeIsHTTPOrHTTPS()) {
    return false;
  }
  auto it = failures.find(std::string(top_url.host()));
  return it != failures.end() && it->second >= kMaxCosmeticFailures;
}

}  // namespace

void AdblockService::RecordCosmeticFailure(const GURL& top_url) {
  DCHECK_CALLED_ON_VALID_SEQUENCE(sequence_checker_);
  CountFailure(cosmetic_failures_, top_url);
}

bool AdblockService::IsCosmeticSuspended(const GURL& top_url) const {
  return TooManyFailures(cosmetic_failures_, top_url);
}

void AdblockService::RecordContentScriptFailure(const GURL& top_url) {
  DCHECK_CALLED_ON_VALID_SEQUENCE(sequence_checker_);
  CountFailure(content_script_failures_, top_url);
}

bool AdblockService::IsContentScriptSuspended(const GURL& top_url) const {
  return TooManyFailures(content_script_failures_, top_url);
}

void AdblockService::GetInternals(
    base::OnceCallback<void(Internals)> callback) {
  DCHECK_CALLED_ON_VALID_SEQUENCE(sequence_checker_);
  Internals base_info;
  base_info.engine_ready = engine_ready_;
  base_info.cold_start_pass_through =
      local_state_->GetInteger(prefs::kColdStartPassThrough);
  base_info.engine_version = EngineVersion();
  base_info.dir = dir_.AsUTF8Unsafe();
  for (const auto& [site, failures] : cosmetic_failures_) {
    if (failures >= kMaxCosmeticFailures) {
      ++base_info.suspended_sites;
    }
  }
  engine_.AsyncCall(&EnginePair::GetStats)
      .Then(base::BindOnce(
          [](Internals info, base::OnceCallback<void(Internals)> cb,
             EnginePair::Stats stats) {
            info.has_default_engine = stats.has_default;
            info.default_dat_size = stats.default_dat_size;
            info.resources_size = stats.resources_size;
            std::move(cb).Run(std::move(info));
          },
          std::move(base_info), std::move(callback)));
}

void AdblockService::AddObserver(Observer* observer) {
  observers_.AddObserver(observer);
}

void AdblockService::RemoveObserver(Observer* observer) {
  observers_.RemoveObserver(observer);
}

void AdblockService::OnListsChanged(bool custom_only) {
  // New lists may fix what made the cosmetic scripts fail.
  cosmetic_failures_.clear();
  content_script_failures_.clear();
  if (custom_only) {
    ReloadCustomEngine();
  } else {
    // Several lists usually finish within seconds of each other.
    rebuild_debounce_.Start(
        FROM_HERE, kRebuildDebounce,
        base::BindOnce(&AdblockService::RebuildDefaultEngine,
                       base::Unretained(this), /*force=*/false));
  }
  NotifyObservers();
}

void AdblockService::OnResourcesChanged() {
  cosmetic_failures_.clear();
  content_script_failures_.clear();
  ReloadResources();
}

void AdblockService::RebuildDefaultEngine(bool force) {
  DCHECK_CALLED_ON_VALID_SEQUENCE(sequence_checker_);
  if (rebuild_in_flight_) {
    rebuild_again_ = true;
    return;
  }
  rebuild_in_flight_ = true;
  std::vector<ListToLoad> lists;
  for (const std::string& id : EnabledListIds()) {
    const CatalogEntry* entry = FindCatalogEntry(id);
    lists.push_back(
        {id, entry && entry->trusted, entry && entry->bundled
                                          ? BundledResourceId(id)
                                          : 0});
  }
  const base::CommandLine* cmd = base::CommandLine::ForCurrentProcess();
  if (cmd->HasSwitch(kTestListSwitch)) {
    ListToLoad test;
    test.id = "test-list";
    test.trusted = true;
    test.override_path = cmd->GetSwitchValuePath(kTestListSwitch);
    lists.push_back(std::move(test));
  }
  // A first build parses ~200k rules (1-3 s); keep it off the engine
  // sequence so lookups keep working with the previous engine meanwhile.
  base::ThreadPool::PostTaskAndReplyWithResult(
      FROM_HERE,
      {base::MayBlock(), engine_ready_ ? base::TaskPriority::BEST_EFFORT
                                       : base::TaskPriority::USER_VISIBLE,
       base::TaskShutdownBehavior::SKIP_ON_SHUTDOWN},
      base::BindOnce(&LoadOrBuildEngine, dir_, std::move(lists), force),
      base::BindOnce(&AdblockService::OnDefaultEngineBuilt,
                     weak_factory_.GetWeakPtr()));
}

void AdblockService::OnDefaultEngineBuilt(BuiltEngine built) {
  DCHECK_CALLED_ON_VALID_SEQUENCE(sequence_checker_);
  engine_.AsyncCall(&EnginePair::LoadDefault)
      .WithArgs(std::move(built.dat), std::move(built.list_ids))
      .Then(base::BindOnce(&AdblockService::OnDefaultEngineLoaded,
                           weak_factory_.GetWeakPtr()));
}

void AdblockService::OnDefaultEngineLoaded(bool ok) {
  DCHECK_CALLED_ON_VALID_SEQUENCE(sequence_checker_);
  rebuild_in_flight_ = false;
  if (!ok) {
    // Corrupt or incompatible cache: drop it and build from the lists.
    base::ThreadPool::PostTaskAndReply(
        FROM_HERE, {base::MayBlock(), base::TaskPriority::USER_VISIBLE},
        base::BindOnce(&DeleteCachedEngine, dir_),
        base::BindOnce(&AdblockService::RebuildDefaultEngine,
                       weak_factory_.GetWeakPtr(), /*force=*/true));
    rebuild_in_flight_ = true;
    rebuild_again_ = false;
    // Do not keep page loads waiting for the rebuild.
    if (!engine_ready_) {
      FlushPending(/*engine_available=*/false);
    }
    return;
  }
  const bool first = !engine_ready_;
  engine_ready_ = true;
  if (first) {
    FlushPending(/*engine_available=*/true);
  }
  if (rebuild_again_) {
    rebuild_again_ = false;
    RebuildDefaultEngine(/*force=*/false);
  }
  NotifyObservers();
}

void AdblockService::ReloadCustomEngine() {
  DCHECK_CALLED_ON_VALID_SEQUENCE(sequence_checker_);
  base::ThreadPool::PostTaskAndReplyWithResult(
      FROM_HERE,
      {base::MayBlock(), base::TaskPriority::USER_VISIBLE,
       base::TaskShutdownBehavior::SKIP_ON_SHUTDOWN},
      base::BindOnce(&ReadCustomLists, dir_, updater_->CustomListFiles()),
      base::BindOnce(&AdblockService::OnCustomListsRead,
                     weak_factory_.GetWeakPtr()));
}

void AdblockService::OnCustomListsRead(std::vector<std::string> texts) {
  DCHECK_CALLED_ON_VALID_SEQUENCE(sequence_checker_);
  engine_.AsyncCall(&EnginePair::SetCustom)
      .WithArgs(local_state_->GetString(prefs::kCustomRules), std::move(texts));
  NotifyObservers();
}

void AdblockService::ReloadResources() {
  DCHECK_CALLED_ON_VALID_SEQUENCE(sequence_checker_);
  base::ThreadPool::PostTaskAndReplyWithResult(
      FROM_HERE,
      {base::MayBlock(), base::TaskPriority::USER_VISIBLE,
       base::TaskShutdownBehavior::SKIP_ON_SHUTDOWN},
      base::BindOnce(&ReadVerifiedResources, dir_),
      base::BindOnce(&AdblockService::OnResourcesRead,
                     weak_factory_.GetWeakPtr()));
}

void AdblockService::OnResourcesRead(std::string json) {
  DCHECK_CALLED_ON_VALID_SEQUENCE(sequence_checker_);
  if (json.empty()) {
    return;
  }
  engine_.AsyncCall(&EnginePair::SetResources).WithArgs(std::move(json));
}

void AdblockService::OnPrefChanged() {
  NotifyObservers();
}

void AdblockService::OnModeChanged() {
  // Aggressive mode turns on extra lists (annoyances, URL tracking), so the
  // default engine changes with the mode.
  RebuildDefaultEngine(/*force=*/false);
  updater_->UpdateNow(/*force=*/false);
  NotifyObservers();
}

void AdblockService::CheckRequest(const RequestInfo& request,
                                  bool aggressive,
                                  base::OnceCallback<void(CheckResult)> callback) {
  DCHECK_CALLED_ON_VALID_SEQUENCE(sequence_checker_);
  auto split = base::SplitOnceCallback(std::move(callback));
  auto dispatch = base::BindOnce(
      [](base::WeakPtr<AdblockService> self, RequestInfo request,
         bool aggressive, base::OnceCallback<void(CheckResult)> cb) {
        if (!self) {
          std::move(cb).Run(CheckResult());
          return;
        }
        self->engine_.AsyncCall(&EnginePair::Check)
            .WithArgs(std::move(request), aggressive)
            .Then(std::move(cb));
      },
      weak_factory_.GetWeakPtr(), request, aggressive, std::move(split.first));
  if (engine_ready_) {
    std::move(dispatch).Run();
    return;
  }
  auto fallback = base::BindOnce(
      [](base::WeakPtr<AdblockService> self,
         base::OnceCallback<void(CheckResult)> cb) {
        if (self) {
          self->local_state_->SetInteger(
              prefs::kColdStartPassThrough,
              self->local_state_->GetInteger(prefs::kColdStartPassThrough) +
                  1);
        }
        std::move(cb).Run(CheckResult());
      },
      weak_factory_.GetWeakPtr(), std::move(split.second));
  pending_.push_back(std::make_unique<PendingQuery>(
      PendingQuery{std::move(dispatch), std::move(fallback)}));
  if (!pending_timeout_.IsRunning()) {
    pending_timeout_.Start(
        FROM_HERE, kColdStartHold,
        base::BindOnce(&AdblockService::FlushPending, base::Unretained(this),
                       /*engine_available=*/false));
  }
}

void AdblockService::CheckDocument(
    const GURL& url,
    base::OnceCallback<void(CheckResult)> callback) {
  DCHECK_CALLED_ON_VALID_SEQUENCE(sequence_checker_);
  if (!engine_ready_ || !url.SchemeIsHTTPOrHTTPS()) {
    std::move(callback).Run(CheckResult());
    return;
  }
  RequestInfo info;
  info.url = url.spec();
  info.host = std::string(url.host());
  info.source_host = info.host;
  info.request_type = "document";
  info.third_party = false;
  engine_.AsyncCall(&EnginePair::Check)
      .WithArgs(std::move(info), /*aggressive=*/true)
      .Then(std::move(callback));
}

void AdblockService::GetCsp(const RequestInfo& request,
                            base::OnceCallback<void(std::string)> callback) {
  DCHECK_CALLED_ON_VALID_SEQUENCE(sequence_checker_);
  if (!engine_ready_) {
    std::move(callback).Run(std::string());
    return;
  }
  engine_.AsyncCall(&EnginePair::Csp)
      .WithArgs(request)
      .Then(std::move(callback));
}

void AdblockService::GetCosmetic(
    const std::string& url,
    bool aggressive,
    base::OnceCallback<void(CosmeticPayload)> callback) {
  DCHECK_CALLED_ON_VALID_SEQUENCE(sequence_checker_);
  auto split = base::SplitOnceCallback(std::move(callback));
  auto dispatch = base::BindOnce(
      [](base::WeakPtr<AdblockService> self, std::string url, bool aggressive,
         base::OnceCallback<void(CosmeticPayload)> cb) {
        if (!self) {
          std::move(cb).Run(CosmeticPayload());
          return;
        }
        self->engine_.AsyncCall(&EnginePair::Cosmetic)
            .WithArgs(std::move(url), aggressive)
            .Then(std::move(cb));
      },
      weak_factory_.GetWeakPtr(), url, aggressive, std::move(split.first));
  if (engine_ready_) {
    std::move(dispatch).Run();
    return;
  }
  auto fallback = base::BindOnce(
      [](base::OnceCallback<void(CosmeticPayload)> cb) {
        std::move(cb).Run(CosmeticPayload());
      },
      std::move(split.second));
  pending_.push_back(std::make_unique<PendingQuery>(
      PendingQuery{std::move(dispatch), std::move(fallback)}));
  if (!pending_timeout_.IsRunning()) {
    pending_timeout_.Start(
        FROM_HERE, kColdStartHold,
        base::BindOnce(&AdblockService::FlushPending, base::Unretained(this),
                       /*engine_available=*/false));
  }
}

void AdblockService::GetHiddenSelectors(
    std::vector<std::string> classes,
    std::vector<std::string> ids,
    std::vector<std::string> exceptions,
    base::OnceCallback<void(std::vector<std::string>)> callback) {
  DCHECK_CALLED_ON_VALID_SEQUENCE(sequence_checker_);
  if (!engine_ready_) {
    std::move(callback).Run({});
    return;
  }
  engine_.AsyncCall(&EnginePair::HiddenSelectors)
      .WithArgs(std::move(classes), std::move(ids), std::move(exceptions))
      .Then(std::move(callback));
}

void AdblockService::FlushPending(bool engine_available) {
  DCHECK_CALLED_ON_VALID_SEQUENCE(sequence_checker_);
  pending_timeout_.Stop();
  std::vector<std::unique_ptr<PendingQuery>> pending;
  pending.swap(pending_);
  for (auto& query : pending) {
    if (engine_available) {
      std::move(query->dispatch).Run();
    } else {
      std::move(query->fallback).Run();
    }
  }
}

void AdblockService::NotifyObservers() {
  for (Observer& observer : observers_) {
    observer.OnAdblockStateChanged();
  }
}

}  // namespace orbverse_adblock
