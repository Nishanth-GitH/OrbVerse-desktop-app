// Copyright (c) 2026 The ORBVERSE Project. All rights reserved.
// Proprietary and confidential. Use, copying or distribution requires
// written permission. See the LICENSE file.

#include "chrome/browser/ui/webui/orbverse/speed_report/speed_report_handler.h"

#include <algorithm>
#include <cstdint>
#include <memory>
#include <optional>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

#include "base/byte_size.h"
#include "base/metrics/histogram_base.h"
#include "base/metrics/histogram_samples.h"
#include "base/metrics/statistics_recorder.h"
#include "base/strings/utf_string_conversions.h"
#include "base/time/time.h"
#include "chrome/browser/browser_process.h"
#include "chrome/browser/orbverse/adblock/adblock_stats.h"
#include "chrome/browser/orbverse/speed/keep_awake.h"
#include "chrome/browser/orbverse/speed/startup_history.h"
#include "chrome/browser/profiles/profile.h"
#include "chrome/browser/preloading/preloading_prefs.h"
#include "chrome/browser/ui/browser_window/public/browser_window_interface.h"
#include "chrome/browser/ui/browser_window/public/browser_window_interface_iterator.h"
#include "chrome/browser/ui/performance_controls/memory_saver_utils.h"
#include "chrome/browser/ui/performance_controls/tab_resource_usage_collector.h"
#include "chrome/browser/ui/performance_controls/tab_resource_usage_tab_helper.h"
#include "chrome/browser/ui/tabs/tab_strip_model.h"
#include "components/performance_manager/public/graph/graph.h"
#include "components/performance_manager/public/graph/process_node.h"
#include "components/performance_manager/public/performance_manager.h"
#include "components/performance_manager/public/user_tuning/prefs.h"
#include "components/prefs/pref_service.h"
#include "components/tabs/public/tab_interface.h"
#include "content/public/browser/web_contents.h"
#include "content/public/common/process_type.h"
#include "url/gurl.h"

namespace orbverse::speed_report {

namespace {

namespace pm_prefs = performance_manager::user_tuning::prefs;

// Local startup histograms (components/startup_metric_utils), recorded once
// per browser session in this process. Milliseconds.
constexpr char kWindowFirstPaint[] = "Startup.BrowserWindow.FirstPaint";
constexpr char kFirstPageNonEmptyPaint[] =
    "Startup.FirstWebContents.NonEmptyPaint3";
// Local page load histograms (components/page_load_metrics), every page
// load since the browser started. Milliseconds.
constexpr char kFirstContentfulPaint[] =
    "PageLoad.PaintTiming.NavigationToFirstContentfulPaint";
constexpr char kLargestContentfulPaint[] =
    "PageLoad.PaintTiming.NavigationToLargestContentfulPaint2";

// How many tabs the "Tab memory" list shows.
constexpr size_t kTopTabs = 8;

struct HistogramMean {
  double mean_ms = 0;
  int64_t count = 0;
};

std::optional<HistogramMean> GetHistogramMean(std::string_view name) {
  const base::HistogramBase* histogram =
      base::StatisticsRecorder::FindHistogram(name);
  if (!histogram) {
    return std::nullopt;
  }
  const std::unique_ptr<base::HistogramSamples> samples =
      histogram->SnapshotSamples();
  if (!samples) {
    return std::nullopt;
  }
  const int64_t count = samples->TotalCount();
  if (count <= 0) {
    return std::nullopt;
  }
  return HistogramMean{static_cast<double>(samples->sum()) / count, count};
}

struct TabEntry {
  std::u16string title;
  std::string host;
  GURL url;
  double bytes = 0;
};

mojom::TimingPtr ToTiming(const std::optional<HistogramMean>& mean) {
  auto timing = mojom::Timing::New();
  timing->measured = mean.has_value();
  timing->ms = mean ? mean->mean_ms : 0;
  return timing;
}

mojom::MemorySaverTiming GetMemorySaverTiming(PrefService* local_state) {
  if (pm_prefs::GetCurrentMemorySaverModeState(local_state) ==
      pm_prefs::MemorySaverModeState::kDisabled) {
    return mojom::MemorySaverTiming::kOff;
  }
  // speed/0004: Later = 4 h, Balanced = 1 h, Sooner = 15 min.
  switch (pm_prefs::GetCurrentMemorySaverMode(local_state)) {
    case pm_prefs::MemorySaverModeAggressiveness::kConservative:
      return mojom::MemorySaverTiming::kLater;
    case pm_prefs::MemorySaverModeAggressiveness::kMedium:
      return mojom::MemorySaverTiming::kBalanced;
    case pm_prefs::MemorySaverModeAggressiveness::kAggressive:
      return mojom::MemorySaverTiming::kSooner;
  }
  return mojom::MemorySaverTiming::kBalanced;
}

mojom::EnergySaver GetEnergySaver(PrefService* local_state) {
  switch (pm_prefs::GetCurrentBatterySaverModeState(local_state)) {
    case pm_prefs::BatterySaverModeState::kDisabled:
      return mojom::EnergySaver::kOff;
    case pm_prefs::BatterySaverModeState::kEnabledBelowThreshold:
      return mojom::EnergySaver::kBatteryLow;
    case pm_prefs::BatterySaverModeState::kEnabledOnBattery:
      return mojom::EnergySaver::kUnplugged;
    case pm_prefs::BatterySaverModeState::kEnabled:
      return mojom::EnergySaver::kAlways;
  }
  return mojom::EnergySaver::kOff;
}

mojom::Preload GetPreload(const PrefService& prefs) {
  switch (prefetch::GetPreloadPagesState(prefs)) {
    case prefetch::PreloadPagesState::kNoPreloading:
      return mojom::Preload::kOff;
    case prefetch::PreloadPagesState::kStandardPreloading:
      return mojom::Preload::kStandard;
    case prefetch::PreloadPagesState::kExtendedPreloading:
      return mojom::Preload::kExtended;
  }
  return mojom::Preload::kStandard;
}

struct ProcessMemory {
  double browser = 0;
  double gpu = 0;
  double helpers = 0;
};

// Private memory of the non-renderer processes, from the performance
// manager graph (UI thread). Renderer memory is in the tab rows.
ProcessMemory GetProcessMemory() {
  ProcessMemory memory;
  if (!performance_manager::PerformanceManager::IsAvailable()) {
    return memory;
  }
  performance_manager::Graph* graph =
      performance_manager::PerformanceManager::GetGraph();
  if (!graph) {
    return memory;
  }
  for (const performance_manager::ProcessNode* node :
       graph->GetAllProcessNodes()) {
    const double bytes =
        static_cast<double>(node->GetPrivateFootprint().InBytes());
    switch (node->GetProcessType()) {
      case content::PROCESS_TYPE_BROWSER:
        memory.browser += bytes;
        break;
      case content::PROCESS_TYPE_GPU:
        memory.gpu += bytes;
        break;
      case content::PROCESS_TYPE_RENDERER:
        break;
      default:
        memory.helpers += bytes;
        break;
    }
  }
  return memory;
}

mojom::TabRowPtr ToRow(const TabEntry& entry) {
  auto row = mojom::TabRow::New();
  row->title = base::UTF16ToUTF8(entry.title);
  row->host = entry.host;
  row->bytes = entry.bytes;
  return row;
}

double ToDouble(base::ByteSize size) {
  return static_cast<double>(size.InBytes());
}

}  // namespace

SpeedReportPageHandler::SpeedReportPageHandler(
    mojo::PendingReceiver<mojom::PageHandler> receiver,
    Profile* profile)
    : profile_(profile), receiver_(this, std::move(receiver)) {
  if (performance_manager::PerformanceManager::IsAvailable()) {
    if (performance_manager::Graph* graph =
            performance_manager::PerformanceManager::GetGraph()) {
      metrics_interest_ = performance_manager::ProcessMetricsDecorator::
          RegisterInterestForProcessMetrics(graph);
    }
  }
}

SpeedReportPageHandler::~SpeedReportPageHandler() = default;

void SpeedReportPageHandler::GetReport(GetReportCallback callback) {
  std::move(callback).Run(BuildReport());
}

void SpeedReportPageHandler::RefreshMemory() {
  // Per-tab memory is measured by the same collector as the tab hover card
  // memory line.
  if (TabResourceUsageCollector* collector = TabResourceUsageCollector::Get()) {
    collector->ImmediatelyRefreshMetricsForAllTabs();
  }
  // Browser, GPU and helper processes.
  if (performance_manager::PerformanceManager::IsAvailable()) {
    if (auto* decorator =
            performance_manager::ProcessMetricsDecorator::GetFromGraph(
                performance_manager::PerformanceManager::GetGraph())) {
      decorator->RequestImmediateMetrics();
    }
  }
}

void SpeedReportPageHandler::SetKeepAwake(const std::string& host,
                                          bool keep_awake,
                                          SetKeepAwakeCallback callback) {
  orbverse::speed::SetHostKeptAwake(profile_, host, keep_awake);
  std::move(callback).Run();
}

void SpeedReportPageHandler::ClearStartupHistory(
    ClearStartupHistoryCallback callback) {
  orbverse::speed::ClearStartupHistory(g_browser_process->local_state());
  std::move(callback).Run();
}

mojom::ReportPtr SpeedReportPageHandler::BuildReport() {
  auto report = mojom::Report::New();
  PrefService* const local_state = g_browser_process->local_state();
  PrefService* const prefs = profile_->GetPrefs();

  // --- Startup ---------------------------------------------------------
  report->startup = mojom::Startup::New();
  report->startup->window_first_paint =
      ToTiming(GetHistogramMean(kWindowFirstPaint));
  report->startup->first_page_paint =
      ToTiming(GetHistogramMean(kFirstPageNonEmptyPaint));
  // Earlier launches (extras/0047): timings only, from Local State.
  for (const orbverse::speed::StartupSample& sample :
       orbverse::speed::GetStartupHistory(local_state)) {
    auto entry = mojom::StartupSample::New();
    entry->time = sample.time.InSecondsFSinceUnixEpoch();
    entry->window_ms = sample.window_ms;
    entry->first_page_paint = mojom::Timing::New(
        sample.page_ms.has_value(), sample.page_ms.value_or(0));
    report->startup->history.push_back(std::move(entry));
  }

  // --- Page loads (this session) ---------------------------------------
  const std::optional<HistogramMean> fcp =
      GetHistogramMean(kFirstContentfulPaint);
  report->page_loads = mojom::PageLoads::New();
  report->page_loads->first_contentful_paint = ToTiming(fcp);
  report->page_loads->largest_contentful_paint =
      ToTiming(GetHistogramMean(kLargestContentfulPaint));
  report->page_loads->count = static_cast<int32_t>(fcp ? fcp->count : 0);

  // --- Tabs: memory and sleeping ---------------------------------------
  std::vector<TabEntry> awake_tabs;
  std::vector<TabEntry> sleeping_tabs;
  int tab_count = 0;
  int measured_tabs = 0;
  double awake_bytes = 0;
  double freed_bytes = 0;
  ForEachCurrentBrowserWindowInterfaceOrderedByActivation(
      [&](BrowserWindowInterface* browser) {
        if (browser->GetProfile() != profile_) {
          return true;
        }
        TabStripModel* const model = browser->GetTabStripModel();
        if (!model) {
          return true;
        }
        for (int i = 0; i < model->count(); ++i) {
          tabs::TabInterface* const tab = model->GetTabAtIndex(i);
          content::WebContents* const contents =
              tab ? tab->GetContents() : nullptr;
          if (!contents) {
            continue;
          }
          ++tab_count;
          TabEntry entry;
          entry.title = contents->GetTitle();
          entry.url = contents->GetLastCommittedURL();
          entry.host = entry.url.GetHost();
          if (contents->WasDiscarded()) {
            entry.bytes =
                ToDouble(memory_saver::GetDiscardedMemorySavings(contents));
            freed_bytes += entry.bytes;
            sleeping_tabs.push_back(std::move(entry));
            continue;
          }
          if (TabResourceUsageTabHelper* helper =
                  TabResourceUsageTabHelper::From(tab)) {
            entry.bytes = ToDouble(helper->GetMemoryUsage());
          }
          if (entry.bytes > 0) {
            ++measured_tabs;
            awake_bytes += entry.bytes;
          }
          awake_tabs.push_back(std::move(entry));
        }
        return true;
      });

  const auto by_bytes = [](const TabEntry& a, const TabEntry& b) {
    return a.bytes > b.bytes;
  };
  std::sort(awake_tabs.begin(), awake_tabs.end(), by_bytes);
  std::sort(sleeping_tabs.begin(), sleeping_tabs.end(), by_bytes);

  report->memory = mojom::Memory::New();
  report->memory->tab_count = tab_count;
  report->memory->awake_tab_count = static_cast<int32_t>(awake_tabs.size());
  report->memory->measured_tab_count = measured_tabs;
  report->memory->awake_bytes = awake_bytes;
  for (size_t i = 0; i < awake_tabs.size() && i < kTopTabs; ++i) {
    if (awake_tabs[i].bytes <= 0) {
      break;
    }
    report->memory->top_tabs.push_back(ToRow(awake_tabs[i]));
  }
  const ProcessMemory process_memory = GetProcessMemory();
  report->memory->browser_bytes = process_memory.browser;
  report->memory->gpu_bytes = process_memory.gpu;
  report->memory->helpers_bytes = process_memory.helpers;

  // Memory saver prefs are local state (performance_manager
  // RegisterLocalStatePrefs), not profile prefs.
  report->sleeping = mojom::Sleeping::New();
  report->sleeping->count = static_cast<int32_t>(sleeping_tabs.size());
  report->sleeping->freed_bytes = freed_bytes;
  report->sleeping->memory_saver_on =
      pm_prefs::GetCurrentMemorySaverModeState(local_state) !=
      pm_prefs::MemorySaverModeState::kDisabled;
  for (const TabEntry& tab : sleeping_tabs) {
    mojom::TabRowPtr row = ToRow(tab);
    row->can_keep_awake = orbverse::speed::CanKeepSiteAwake(profile_, tab.url);
    row->kept_awake = orbverse::speed::IsSiteKeptAwake(profile_, tab.url);
    report->sleeping->tabs.push_back(std::move(row));
  }
  // Sites on the "Keep these sites awake" list (profile pref).
  if (profile_->IsRegularProfile()) {
    for (const auto [host, unused_time] :
         prefs->GetDict(pm_prefs::kTabDiscardingExceptionsWithTime)) {
      report->sleeping->kept_awake_sites.push_back(host);
    }
  }

  // --- Ad blocker (local counts, docs/ADBLOCK-PLAN.md 4.4) -------------
  report->adblock = mojom::Adblock::New();
  if (orbverse_adblock::AdblockStats* stats =
          orbverse_adblock::AdblockStats::Get(profile_)) {
    const orbverse_adblock::AdblockStats::Totals totals = stats->GetTotals();
    report->adblock->available = true;
    report->adblock->week = static_cast<double>(totals.week);
    report->adblock->ads = static_cast<double>(totals.ads);
    report->adblock->trackers = static_cast<double>(totals.trackers);
    report->adblock->cookie_notices =
        static_cast<double>(totals.cookie_notices);
  }

  // --- Settings that affect speed --------------------------------------
  report->settings = mojom::SpeedSettings::New();
  report->settings->memory_saver = GetMemorySaverTiming(local_state);
  report->settings->energy_saver = GetEnergySaver(local_state);
  report->settings->preload = GetPreload(*prefs);
  report->settings->kept_awake_count =
      static_cast<int32_t>(report->sleeping->kept_awake_sites.size());
  report->settings->managed =
      local_state->IsManagedPreference(pm_prefs::kMemorySaverModeState) ||
      local_state->IsManagedPreference(pm_prefs::kBatterySaverModeState);

  return report;
}

}  // namespace orbverse::speed_report
