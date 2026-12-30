// Copyright 2026 The Orbverse Project. All rights reserved.
// Use of this source code is governed by a BSD-style license that can be
// found in the LICENSE file.

#include "chrome/browser/orbverse/adblock/adblock_list_updater.h"

#include <algorithm>
#include <array>
#include <string_view>
#include <utility>

#include "base/base64.h"
#include "base/files/file_util.h"
#include "base/functional/bind.h"
#include "base/hash/hash.h"
#include "base/json/values_util.h"
#include "base/rand_util.h"
#include "base/strings/string_number_conversions.h"
#include "base/strings/string_util.h"
#include "base/task/thread_pool.h"
#include "base/values.h"
#include "chrome/browser/orbverse/adblock/adblock_service.h"
#include "components/orbverse_adblock/core/engine_pair.h"
#include "components/orbverse_adblock/core/filter_list_catalog.h"
#include "components/orbverse_adblock/core/list_checks.h"
#include "components/orbverse_adblock/core/pref_names.h"
#include "components/prefs/pref_service.h"
#include "components/prefs/scoped_user_pref_update.h"
#include "net/base/load_flags.h"
#include "net/http/http_response_headers.h"
#include "net/http/http_status_code.h"
#include "net/traffic_annotation/network_traffic_annotation.h"
#include "services/network/public/cpp/resource_request.h"
#include "services/network/public/cpp/shared_url_loader_factory.h"
#include "services/network/public/cpp/simple_url_loader.h"
#include "services/network/public/mojom/url_response_head.mojom.h"
#include "url/gurl.h"

namespace orbverse_adblock {

namespace {

// Signed scriptlet / redirect resources from the public companion repo
// https://github.com/Nishanth-GitH/orbverse-adblock-resources
// (docs/ADBLOCK-PLAN.md 3.4). Its workflow publishes the file to the `dist`
// branch; the repo must stay public because the download is anonymous.
// File format: "orbverse-signed-v1\n" + base64(Ed25519 signature of the
// payload) + "\n" + payload (adblock-rust resources JSON).
constexpr char kResourcesUrl[] =
    "https://raw.githubusercontent.com/Nishanth-GitH/"
    "orbverse-adblock-resources/dist/resources.signed";
// The 32 raw bytes of the companion repo's keys/resources-ed25519.pub
// (print them with `python3 scripts/sign_bundle.py cpp-key` there): the
// Ed25519 public key of the companion repo (keys/resources-ed25519.pub,
// created 2026-12-28). If it is ever all zero, resources are not downloaded
// and scriptlets / $redirect stay off. See docs/ADBLOCK-PLAN.md.
constexpr std::array<uint8_t, 32> kResourcesPublicKey = {
    0x20, 0x2f, 0xce, 0x0d, 0x4c, 0xd1, 0x2c, 0x76,
    0xdf, 0x67, 0xb1, 0x71, 0x72, 0x81, 0x08, 0x78,
    0x25, 0xd9, 0xa0, 0x74, 0xa5, 0x21, 0x64, 0xa3,
    0x8a, 0xbe, 0x3c, 0x3f, 0xe2, 0x21, 0x98, 0xd4,
};
constexpr char kSignedMagic[] = "orbverse-signed-v1";
constexpr char kResourcesStateKey[] = "resources";
constexpr char kResourcesFile[] = "resources.json";

constexpr char kCustomPrefix[] = "custom:";
constexpr size_t kMaxParallel = 3;
constexpr base::TimeDelta kFirstCheckDelay = base::Seconds(60);
// When an enabled list or the scriptlet resources were never downloaded
// (first run, a newly added catalog list), the first check runs almost at
// once: until then only the bundled EasyList / EasyPrivacy apply, without
// uBlock filters and without scriptlets, so YouTube video ads and most
// anti-adblock fixes would not be handled for the first minute or more.
constexpr base::TimeDelta kFirstRunCheckDelay = base::Seconds(3);
constexpr base::TimeDelta kCheckInterval = base::Minutes(30);
constexpr base::TimeDelta kDownloadTimeout = base::Seconds(60);

constexpr net::NetworkTrafficAnnotationTag kTrafficAnnotation =
    net::DefineNetworkTrafficAnnotation("orbverse_adblock_lists", R"(
        semantics {
          sender: "Orbverse ad blocker"
          description:
            "Downloads public ad and tracker filter lists (EasyList, uBlock "
            "Origin and others) from their publishers, about once a day."
          trigger: "Periodic timer while Orbverse runs, or 'Update now'."
          data: "None. No cookies or identifiers are sent."
          destination: OTHER
          destination_other: "Filter list publishers."
        }
        policy {
          cookies_allowed: NO
          setting:
            "Settings > Privacy > Ad blocker > Update lists automatically."
          policy_exception_justification: "Not implemented."
        })");

bool IsResourcesDownloadConfigured() {
  const bool has_key =
      std::any_of(kResourcesPublicKey.begin(), kResourcesPublicKey.end(),
                  [](uint8_t b) { return b != 0; });
  return has_key && !std::string_view(kResourcesUrl).empty();
}

struct StoreResult {
  std::optional<std::string> error;
  int rule_lines = 0;
  int expires_hours = 0;
};

// Background: validates a downloaded list and stores it.
StoreResult StoreList(base::FilePath path,
                      std::string body,
                      uint32_t min_rule_lines,
                      uint32_t previous_rule_lines) {
  StoreResult result;
  switch (CheckDownloadedList(body, min_rule_lines, previous_rule_lines)) {
    case ListCheck::kOk:
      break;
    case ListCheck::kEmpty:
      result.error = "empty";
      return result;
    case ListCheck::kTooLarge:
      result.error = "too large";
      return result;
    case ListCheck::kNotAList:
      result.error = "not a filter list";
      return result;
    case ListCheck::kTooSmall:
      result.error = "too few rules";
      return result;
    case ListCheck::kShrunk:
      result.error = "much smaller than before";
      return result;
  }
  base::CreateDirectory(path.DirName());
  if (!base::WriteFile(path, body)) {
    result.error = "could not save";
    return result;
  }
  result.rule_lines = static_cast<int>(CountRuleLines(body));
  result.expires_hours = ReadListExpiresHours(body);
  return result;
}

// Background: verifies and stores the signed resources file.
StoreResult StoreSignedResources(base::FilePath path, std::string body) {
  StoreResult result;
  const size_t first = body.find('\n');
  const size_t second =
      first == std::string::npos ? std::string::npos : body.find('\n', first + 1);
  if (second == std::string::npos ||
      std::string_view(body).substr(0, first) != kSignedMagic) {
    result.error = "bad format";
    return result;
  }
  std::string signature;
  if (!base::Base64Decode(
          std::string_view(body).substr(first + 1, second - first - 1),
          &signature)) {
    result.error = "bad signature encoding";
    return result;
  }
  std::string_view payload = std::string_view(body).substr(second + 1);
  if (!VerifyEd25519(base::as_byte_span(payload), base::as_byte_span(signature),
                     kResourcesPublicKey)) {
    result.error = "signature does not match";
    return result;
  }
  if (!base::WriteFile(path, payload)) {
    result.error = "could not save";
  }
  return result;
}

std::optional<base::Time> GetTime(const base::DictValue* entry,
                                  std::string_view key) {
  return entry ? base::ValueToTime(entry->Find(key)) : std::nullopt;
}

}  // namespace

struct AdblockListUpdater::Job {
  std::string state_key;
  GURL url;
  base::FilePath path;
  uint32_t min_rule_lines = 0;
  uint32_t previous_rule_lines = 0;
  int min_refresh_hours = 12;
  int max_refresh_hours = 96;
  bool custom = false;
  bool is_resources = false;
};

AdblockListUpdater::AdblockListUpdater(
    AdblockService* service,
    PrefService* local_state,
    scoped_refptr<network::SharedURLLoaderFactory> url_loader_factory,
    base::FilePath dir)
    : service_(service),
      local_state_(local_state),
      url_loader_factory_(std::move(url_loader_factory)),
      dir_(std::move(dir)) {}

AdblockListUpdater::~AdblockListUpdater() = default;

// static
std::string AdblockListUpdater::CustomListFileName(const std::string& url) {
  return "custom-" + base::NumberToString(base::PersistentHash(url)) + ".txt";
}

std::vector<std::string> AdblockListUpdater::CustomListFiles() const {
  std::vector<std::string> files;
  for (const base::Value& url : local_state_->GetList(prefs::kCustomLists)) {
    if (url.is_string()) {
      files.push_back(CustomListFileName(url.GetString()));
    }
  }
  return files;
}

bool AdblockListUpdater::AutoUpdateEnabled() const {
  return local_state_->GetBoolean(prefs::kListsAutoUpdate);
}

bool AdblockListUpdater::HasNeverFetched() const {
  const base::DictValue& state = local_state_->GetDict(prefs::kListsState);
  auto fetched = [&](std::string_view key) {
    const base::DictValue* s = state.FindDict(key);
    return s && s->Find("fetched");
  };
  if (IsResourcesDownloadConfigured() && !fetched(kResourcesStateKey)) {
    return true;
  }
  for (const std::string& id : service_->EnabledListIds()) {
    const CatalogEntry* entry = FindCatalogEntry(id);
    if (entry && !std::string_view(entry->url).empty() && !fetched(id)) {
      return true;
    }
  }
  return false;
}

void AdblockListUpdater::Start() {
  DCHECK_CALLED_ON_VALID_SEQUENCE(sequence_checker_);
  first_check_.Start(FROM_HERE,
                     HasNeverFetched() ? kFirstRunCheckDelay : kFirstCheckDelay,
                     base::BindOnce(&AdblockListUpdater::OnTimer,
                                    base::Unretained(this)));
  timer_.Start(FROM_HERE, kCheckInterval,
               base::BindRepeating(&AdblockListUpdater::OnTimer,
                                   base::Unretained(this)));
}

void AdblockListUpdater::OnTimer() {
  if (!AutoUpdateEnabled()) {
    return;
  }
  // While the ad blocker is off, keep the safety (phishing / malware) lists
  // fresh for the dangerous-site warning page, which works without it
  // (docs/SECURITY-SPEED-PLAN.md 12.3); ad and tracker lists wait until the
  // ad blocker is turned back on.
  QueueDueJobs(/*force=*/false, /*security_only=*/!service_->IsEnabled());
  StartNextJobs();
}

void AdblockListUpdater::UpdateNow(bool force) {
  DCHECK_CALLED_ON_VALID_SEQUENCE(sequence_checker_);
  QueueDueJobs(force, /*security_only=*/false);
  StartNextJobs();
}

void AdblockListUpdater::QueueDueJobs(bool force, bool security_only) {
  const base::Time now = base::Time::Now();
  const base::DictValue& state = local_state_->GetDict(prefs::kListsState);
  auto is_queued = [this](const std::string& key) {
    return in_flight_.contains(key) ||
           std::any_of(queue_.begin(), queue_.end(),
                       [&](const auto& job) { return job->state_key == key; });
  };
  auto is_due = [&](const std::string& key) {
    if (force) {
      return true;
    }
    std::optional<base::Time> next = GetTime(state.FindDict(key), "next_try");
    return !next || *next <= now;
  };

  for (const std::string& id : service_->EnabledListIds()) {
    const CatalogEntry* entry = FindCatalogEntry(id);
    if (!entry || std::string_view(entry->url).empty() || is_queued(id) ||
        !is_due(id) || (security_only && !entry->security)) {
      continue;
    }
    const base::DictValue* s = state.FindDict(id);
    const int failures = s ? s->FindInt("failures").value_or(0) : 0;
    auto job = std::make_unique<Job>();
    job->state_key = id;
    // After two failures in a row, try the mirror.
    job->url = GURL((failures >= 2 && *entry->mirror_url) ? entry->mirror_url
                                                          : entry->url);
    job->path = dir_.AppendASCII("lists").AppendASCII(id + ".txt");
    job->min_rule_lines = static_cast<uint32_t>(entry->min_rule_lines);
    job->previous_rule_lines =
        s ? static_cast<uint32_t>(s->FindInt("rules").value_or(0)) : 0;
    job->min_refresh_hours = entry->min_refresh_hours;
    job->max_refresh_hours = entry->max_refresh_hours;
    queue_.push_back(std::move(job));
  }

  if (security_only) {
    return;  // Custom lists and scriptlet resources only serve the ad blocker.
  }

  for (const base::Value& url : local_state_->GetList(prefs::kCustomLists)) {
    if (!url.is_string()) {
      continue;
    }
    const std::string key = kCustomPrefix + url.GetString();
    GURL gurl(url.GetString());
    if (!gurl.is_valid() || !gurl.SchemeIs("https") || is_queued(key) ||
        !is_due(key)) {
      continue;
    }
    auto job = std::make_unique<Job>();
    job->state_key = key;
    job->url = gurl;
    job->path =
        dir_.AppendASCII("lists").AppendASCII(CustomListFileName(url.GetString()));
    job->custom = true;
    queue_.push_back(std::move(job));
  }

  if (IsResourcesDownloadConfigured() && !is_queued(kResourcesStateKey) && is_due(kResourcesStateKey)) {
    auto job = std::make_unique<Job>();
    job->state_key = kResourcesStateKey;
    job->url = GURL(kResourcesUrl);
    job->path = dir_.AppendASCII(kResourcesFile);
    job->is_resources = true;
    job->min_refresh_hours = 6;
    job->max_refresh_hours = 6;
    queue_.push_back(std::move(job));
  }
}

void AdblockListUpdater::StartNextJobs() {
  DCHECK_CALLED_ON_VALID_SEQUENCE(sequence_checker_);
  const base::DictValue& state = local_state_->GetDict(prefs::kListsState);
  while (in_flight_.size() < kMaxParallel && !queue_.empty()) {
    std::unique_ptr<Job> job = std::move(queue_.front());
    queue_.erase(queue_.begin());

    auto request = std::make_unique<network::ResourceRequest>();
    request->url = job->url;
    request->method = "GET";
    request->credentials_mode = network::mojom::CredentialsMode::kOmit;
    request->load_flags = net::LOAD_DISABLE_CACHE;
    if (const base::DictValue* s = state.FindDict(job->state_key)) {
      // Conditional request, but only if the stored copy still exists.
      if (base::PathExists(job->path)) {
        if (const std::string* etag = s->FindString("etag")) {
          request->headers.SetHeader("If-None-Match", *etag);
        }
        if (const std::string* modified = s->FindString("last_modified")) {
          request->headers.SetHeader("If-Modified-Since", *modified);
        }
      }
    }
    std::unique_ptr<network::SimpleURLLoader> loader =
        network::SimpleURLLoader::Create(std::move(request),
                                         kTrafficAnnotation);
    loader->SetAllowHttpErrorResults(true);
    loader->SetTimeoutDuration(kDownloadTimeout);
    network::SimpleURLLoader* raw_loader = loader.get();
    const std::string key = job->state_key;
    in_flight_[key] = std::move(loader);
    raw_loader->DownloadToString(
        url_loader_factory_.get(),
        base::BindOnce(&AdblockListUpdater::OnDownloaded,
                       weak_factory_.GetWeakPtr(), std::move(job)),
        kMaxListBytes);
  }
}

void AdblockListUpdater::OnDownloaded(std::unique_ptr<Job> job,
                                      std::optional<std::string> body) {
  DCHECK_CALLED_ON_VALID_SEQUENCE(sequence_checker_);
  auto it = in_flight_.find(job->state_key);
  if (it == in_flight_.end()) {
    return;
  }
  std::unique_ptr<network::SimpleURLLoader> loader = std::move(it->second);
  in_flight_.erase(it);

  int response_code = 0;
  std::string etag;
  std::string last_modified;
  if (const network::mojom::URLResponseHead* head = loader->ResponseInfo()) {
    if (head->headers) {
      response_code = head->headers->response_code();
      etag = head->headers->GetNormalizedHeader("ETag").value_or(std::string());
      last_modified = head->headers->GetNormalizedHeader("Last-Modified")
                          .value_or(std::string());
    }
  }

  if (response_code == net::HTTP_NOT_MODIFIED) {
    MarkNotModified(job->state_key);
    StartNextJobs();
    return;
  }
  if (!body || response_code != net::HTTP_OK) {
    MarkFailure(job->state_key,
                body ? "HTTP " + base::NumberToString(response_code)
                     : "network error " + base::NumberToString(loader->NetError()));
    StartNextJobs();
    return;
  }

  const std::string key = job->state_key;
  const bool custom = job->custom;
  const bool is_resources = job->is_resources;
  auto reply = base::BindOnce(
      [](base::WeakPtr<AdblockListUpdater> self, std::string key, bool custom,
         bool is_resources, std::string etag, std::string last_modified,
         StoreResult result) {
        if (self) {
          self->OnStored(std::move(key), custom, is_resources, std::move(etag),
                         std::move(last_modified), std::move(result.error),
                         result.rule_lines, result.expires_hours);
        }
      },
      weak_factory_.GetWeakPtr(), key, custom, is_resources, std::move(etag),
      std::move(last_modified));
  const base::TaskTraits traits = {base::MayBlock(),
                                   base::TaskPriority::BEST_EFFORT,
                                   base::TaskShutdownBehavior::SKIP_ON_SHUTDOWN};
  if (is_resources) {
    base::ThreadPool::PostTaskAndReplyWithResult(
        FROM_HERE, traits,
        base::BindOnce(&StoreSignedResources, job->path, std::move(*body)),
        std::move(reply));
  } else {
    base::ThreadPool::PostTaskAndReplyWithResult(
        FROM_HERE, traits,
        base::BindOnce(&StoreList, job->path, std::move(*body),
                       job->min_rule_lines, job->previous_rule_lines),
        std::move(reply));
  }
  StartNextJobs();
}

void AdblockListUpdater::OnStored(std::string state_key,
                                  bool custom,
                                  bool is_resources,
                                  std::string etag,
                                  std::string last_modified,
                                  std::optional<std::string> error,
                                  int rule_lines,
                                  int expires_hours) {
  DCHECK_CALLED_ON_VALID_SEQUENCE(sequence_checker_);
  if (error) {
    MarkFailure(state_key, *error);
    return;
  }
  int min_hours = 12;
  int max_hours = 96;
  if (const CatalogEntry* entry = FindCatalogEntry(state_key)) {
    min_hours = entry->min_refresh_hours;
    max_hours = entry->max_refresh_hours;
  } else if (is_resources) {
    min_hours = max_hours = 6;
  }
  const base::Time now = base::Time::Now();
  {
    ScopedDictPrefUpdate update(local_state_, prefs::kListsState);
    base::DictValue* s = update->EnsureDict(state_key);
    s->Set("fetched", base::TimeToValue(now));
    s->Set("next_try",
           base::TimeToValue(now + RefreshInterval(expires_hours, min_hours,
                                                   max_hours,
                                                   base::RandDouble())));
    s->Set("etag", etag);
    s->Set("last_modified", last_modified);
    s->Set("rules", rule_lines);
    s->Set("expires_hours", expires_hours);
    s->Set("failures", 0);
    s->Remove("error");
  }
  if (is_resources) {
    service_->OnResourcesChanged();
  } else {
    service_->OnListsChanged(custom);
  }
}

void AdblockListUpdater::MarkNotModified(const std::string& state_key) {
  int min_hours = 12;
  int max_hours = 96;
  if (const CatalogEntry* entry = FindCatalogEntry(state_key)) {
    min_hours = entry->min_refresh_hours;
    max_hours = entry->max_refresh_hours;
  }
  const base::Time now = base::Time::Now();
  ScopedDictPrefUpdate update(local_state_, prefs::kListsState);
  base::DictValue* s = update->EnsureDict(state_key);
  const int expires = s->FindInt("expires_hours").value_or(0);
  s->Set("fetched", base::TimeToValue(now));
  s->Set("next_try",
         base::TimeToValue(now + RefreshInterval(expires, min_hours, max_hours,
                                                 base::RandDouble())));
  s->Set("failures", 0);
  s->Remove("error");
}

void AdblockListUpdater::MarkFailure(const std::string& state_key,
                                     const std::string& error) {
  ScopedDictPrefUpdate update(local_state_, prefs::kListsState);
  base::DictValue* s = update->EnsureDict(state_key);
  const int failures = s->FindInt("failures").value_or(0) + 1;
  s->Set("failures", failures);
  s->Set("error", error);
  s->Set("next_try",
         base::TimeToValue(base::Time::Now() + RetryDelay(failures)));
}

}  // namespace orbverse_adblock
