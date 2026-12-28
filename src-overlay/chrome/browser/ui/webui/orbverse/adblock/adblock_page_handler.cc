// Copyright 2026 The Orbverse Project. All rights reserved.
// Use of this source code is governed by a BSD-style license that can be
// found in the LICENSE file.

#include "chrome/browser/ui/webui/orbverse/adblock/adblock_page_handler.h"

#include <optional>
#include <utility>
#include <vector>

#include "base/functional/bind.h"
#include "base/strings/string_util.h"
#include "base/time/time.h"
#include "base/values.h"
#include "chrome/browser/browser_process.h"
#include "chrome/browser/orbverse/adblock/adblock_stats.h"
#include "chrome/browser/orbverse/protections/orbverse_protections.h"
#include "chrome/browser/profiles/profile.h"
#include "components/orbverse_adblock/core/adblock_types.h"
#include "components/orbverse_adblock/core/filter_list_catalog.h"
#include "components/orbverse_adblock/core/pref_names.h"
#include "components/prefs/pref_service.h"
#include "url/gurl.h"

namespace orbverse_adblock {

namespace {

using orbverse::protections::Feature;

constexpr base::TimeDelta kNotifyDelay = base::Milliseconds(150);

double ToMs(base::Time time) {
  return time.is_null() ? 0 : time.InMillisecondsFSinceUnixEpoch();
}

// Lists switched only one by one (off in both modes by default), e.g. a
// list whose licence terms are unverified.
bool IsOptIn(const CatalogEntry& entry) {
  return entry.group != ListGroup::kRegional && !entry.on_in_standard &&
         !entry.on_in_aggressive;
}

// "example.com" or "https://example.com/page" -> URL of the site.
GURL SiteInputToUrl(std::string input) {
  input = std::string(base::TrimWhitespaceASCII(input, base::TRIM_ALL));
  if (input.empty()) {
    return GURL();
  }
  if (input.find("://") == std::string::npos) {
    input = "https://" + input;
  }
  return GURL(input);
}

}  // namespace

AdblockPageHandler::AdblockPageHandler(
    mojo::PendingReceiver<settings::mojom::PageHandler> receiver,
    mojo::PendingRemote<settings::mojom::Page> page,
    Profile* profile)
    : receiver_(this, std::move(receiver)),
      page_(std::move(page)),
      profile_(profile->GetOriginalProfile()) {
  auto notify = base::BindRepeating(&AdblockPageHandler::ScheduleNotify,
                                    base::Unretained(this));
  if (PrefService* local_state = g_browser_process->local_state()) {
    local_state_registrar_.Init(local_state);
    for (const char* pref :
         {prefs::kEnabled, prefs::kMode, prefs::kListsEnabled,
          prefs::kListsAutoUpdate, prefs::kListsState, prefs::kCustomRules,
          prefs::kCustomLists}) {
      local_state_registrar_.Add(pref, notify);
    }
  }
  profile_registrar_.Init(profile_->GetPrefs());
  profile_registrar_.Add(orbverse::protections::kSitesPref, notify);
  profile_registrar_.Add(prefs::kStats, notify);
  if (AdblockService* service = AdblockService::Get()) {
    service_observation_.Observe(service);
  }
}

AdblockPageHandler::~AdblockPageHandler() = default;

void AdblockPageHandler::GetState(GetStateCallback callback) {
  auto state = settings::mojom::State::New();
  state->ui_language = g_browser_process->GetApplicationLocale();
  state->totals = settings::mojom::Totals::New();
  PrefService* local_state = g_browser_process->local_state();
  AdblockService* service = AdblockService::Get();
  if (!service || !local_state) {
    std::move(callback).Run(std::move(state));
    return;
  }
  state->enabled = service->IsEnabled();
  state->mode = static_cast<int32_t>(service->GlobalMode());
  state->auto_update = local_state->GetBoolean(prefs::kListsAutoUpdate);
  state->custom_rules = local_state->GetString(prefs::kCustomRules);

  for (const AdblockService::ListStatus& status : service->GetListStatus()) {
    auto list = settings::mojom::FilterList::New();
    list->id = status.id;
    list->title = status.title;
    list->group = status.group;
    list->enabled = status.enabled;
    list->updated_ms = ToMs(status.updated);
    list->rule_lines = status.rule_lines;
    list->error = status.error;
    if (const CatalogEntry* entry = FindCatalogEntry(status.id)) {
      list->opt_in = IsOptIn(*entry);
      list->language = entry->language;
      list->license = entry->license;
      list->homepage = entry->homepage;
    }
    state->lists.push_back(std::move(list));
  }

  for (const AdblockService::CustomListStatus& status :
       service->GetCustomListStatus()) {
    auto list = settings::mojom::CustomList::New();
    list->url = status.url;
    list->updated_ms = ToMs(status.updated);
    list->rule_lines = status.rule_lines;
    list->error = status.error;
    state->custom_lists.push_back(std::move(list));
  }

  // Sites with "Ads and trackers" (or every protection) turned off.
  const char* all_key = orbverse::protections::GetFeatureKey(Feature::kAll);
  const char* ads_key =
      orbverse::protections::GetFeatureKey(Feature::kAdsAndTrackers);
  for (const auto [site, value] :
       profile_->GetPrefs()->GetDict(orbverse::protections::kSitesPref)) {
    const base::DictValue* entry = value.GetIfDict();
    if (!entry) {
      continue;
    }
    const bool all_off = entry->FindBool(all_key) == std::optional<bool>(false);
    const bool ads_off = entry->FindBool(ads_key) == std::optional<bool>(false);
    if (all_off || ads_off) {
      auto allowed = settings::mojom::AllowedSite::New();
      allowed->site = site;
      allowed->all_off = all_off;
      state->allowed_sites.push_back(std::move(allowed));
    }
  }

  if (AdblockStats* stats = AdblockStats::Get(profile_)) {
    const AdblockStats::Totals totals = stats->GetTotals();
    state->totals->available = true;
    state->totals->ads = static_cast<double>(totals.ads);
    state->totals->trackers = static_cast<double>(totals.trackers);
    state->totals->cookie_notices = static_cast<double>(totals.cookie_notices);
    state->totals->week = static_cast<double>(totals.week);
    state->totals->since_ms = ToMs(totals.since);
    for (const auto& [host, count] : totals.top_hosts) {
      auto entry = settings::mojom::HostCount::New();
      entry->host = host;
      entry->count = static_cast<double>(count);
      state->totals->top_hosts.push_back(std::move(entry));
    }
  }
  std::move(callback).Run(std::move(state));
}

void AdblockPageHandler::SetEnabled(bool enabled) {
  if (PrefService* local_state = g_browser_process->local_state()) {
    local_state->SetBoolean(prefs::kEnabled, enabled);
  }
}

void AdblockPageHandler::SetMode(int32_t mode) {
  if (PrefService* local_state = g_browser_process->local_state()) {
    local_state->SetInteger(
        prefs::kMode, static_cast<int>(mode == static_cast<int>(Mode::kAggressive)
                                           ? Mode::kAggressive
                                           : Mode::kStandard));
  }
}

void AdblockPageHandler::SetGroupEnabled(int32_t group, bool enabled) {
  AdblockService* service = AdblockService::Get();
  if (!service || group == static_cast<int32_t>(ListGroup::kRegional)) {
    return;
  }
  for (const CatalogEntry& entry : GetCatalog()) {
    if (static_cast<int32_t>(entry.group) == group && !IsOptIn(entry)) {
      service->SetListEnabled(entry.id, enabled);
    }
  }
}

void AdblockPageHandler::SetListEnabled(const std::string& id, bool enabled) {
  if (AdblockService* service = AdblockService::Get()) {
    service->SetListEnabled(id, enabled);
  }
}

void AdblockPageHandler::SetAutoUpdate(bool enabled) {
  if (PrefService* local_state = g_browser_process->local_state()) {
    local_state->SetBoolean(prefs::kListsAutoUpdate, enabled);
  }
}

void AdblockPageHandler::UpdateNow() {
  if (AdblockService* service = AdblockService::Get()) {
    service->UpdateListsNow();
  }
}

void AdblockPageHandler::ResetTotals() {
  if (AdblockStats* stats = AdblockStats::Get(profile_)) {
    stats->Reset();
  }
  ScheduleNotify();
}

void AdblockPageHandler::SetCustomRules(const std::string& rules) {
  if (AdblockService* service = AdblockService::Get()) {
    service->SetCustomRules(rules);
  }
}

void AdblockPageHandler::AddCustomList(const std::string& url,
                                       AddCustomListCallback callback) {
  AdblockService* service = AdblockService::Get();
  std::move(callback).Run(service ? service->AddCustomList(url)
                                  : std::string("The ad blocker is not ready."));
}

void AdblockPageHandler::RemoveCustomList(const std::string& url) {
  if (AdblockService* service = AdblockService::Get()) {
    service->RemoveCustomList(url);
  }
}

void AdblockPageHandler::AddAllowedSite(const std::string& site,
                                        AddAllowedSiteCallback callback) {
  const GURL url = SiteInputToUrl(site);
  if (!url.is_valid() || orbverse::protections::GetSiteKey(url).empty()) {
    std::move(callback).Run("Enter a site, such as example.com");
    return;
  }
  orbverse::protections::SetEnabled(*profile_->GetPrefs(), url,
                                    /*enabled=*/false,
                                    Feature::kAdsAndTrackers);
  std::move(callback).Run(std::string());
}

void AdblockPageHandler::RemoveAllowedSite(const std::string& site) {
  const GURL url = SiteInputToUrl(site);
  if (!url.is_valid()) {
    return;
  }
  PrefService& prefs = *profile_->GetPrefs();
  orbverse::protections::SetEnabled(prefs, url, /*enabled=*/true,
                                    Feature::kAdsAndTrackers);
  // A site with every protection off is "allowed" too; removing it from the
  // list turns protections back on there.
  if (!orbverse::protections::IsEnabled(prefs, url, Feature::kAll)) {
    orbverse::protections::SetEnabled(prefs, url, /*enabled=*/true,
                                      Feature::kAll);
  }
}

void AdblockPageHandler::GetInternals(GetInternalsCallback callback) {
  AdblockService* service = AdblockService::Get();
  if (!service) {
    std::move(callback).Run(settings::mojom::Internals::New());
    return;
  }
  service->GetInternals(base::BindOnce(
      [](GetInternalsCallback cb, AdblockService::Internals in) {
        auto out = settings::mojom::Internals::New();
        out->engine_ready = in.engine_ready;
        out->has_default_engine = in.has_default_engine;
        out->default_dat_bytes = static_cast<double>(in.default_dat_size);
        out->resources_bytes = static_cast<double>(in.resources_size);
        out->cold_start_pass_through = in.cold_start_pass_through;
        out->suspended_sites = static_cast<int32_t>(in.suspended_sites);
        out->engine_version = in.engine_version;
        out->data_dir = in.dir;
        std::move(cb).Run(std::move(out));
      },
      std::move(callback)));
}

void AdblockPageHandler::OnAdblockStateChanged() {
  ScheduleNotify();
}

void AdblockPageHandler::ScheduleNotify() {
  if (!notify_timer_.IsRunning()) {
    notify_timer_.Start(FROM_HERE, kNotifyDelay,
                        base::BindOnce(&AdblockPageHandler::Notify,
                                       weak_factory_.GetWeakPtr()));
  }
}

void AdblockPageHandler::Notify() {
  page_->OnStateChanged();
}

}  // namespace orbverse_adblock
