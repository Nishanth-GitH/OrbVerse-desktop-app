// Copyright (c) 2026 The ORBVERSE Project. All rights reserved.
// Use of this source code is governed by a BSD-style license that can be
// found in the LICENSE file.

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
#include "base/functional/bind.h"
#include "base/metrics/histogram_base.h"
#include "base/metrics/histogram_samples.h"
#include "base/metrics/statistics_recorder.h"
#include "base/time/time.h"
#include "chrome/browser/orbverse/adblock/adblock_stats.h"
#include "chrome/browser/orbverse/speed/keep_awake.h"
#include "chrome/browser/profiles/profile.h"
#include "chrome/browser/ui/browser_window/public/browser_window_interface.h"
#include "chrome/browser/ui/browser_window/public/browser_window_interface_iterator.h"
#include "chrome/browser/ui/performance_controls/memory_saver_utils.h"
#include "chrome/browser/ui/performance_controls/tab_resource_usage_collector.h"
#include "chrome/browser/ui/performance_controls/tab_resource_usage_tab_helper.h"
#include "chrome/browser/ui/tabs/tab_strip_model.h"
#include "components/performance_manager/public/user_tuning/prefs.h"
#include "components/tabs/public/tab_interface.h"
#include "content/public/browser/web_contents.h"
#include "content/public/browser/web_ui.h"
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

base::Value MeanOrNone(const std::optional<HistogramMean>& mean) {
  return mean ? base::Value(mean->mean_ms) : base::Value();
}

double ToDouble(base::ByteSize size) {
  return static_cast<double>(size.InBytes());
}

struct TabEntry {
  std::u16string title;
  std::string host;
  GURL url;
  double bytes = 0;
};

}  // namespace

SpeedReportHandler::SpeedReportHandler(Profile* profile) : profile_(profile) {}

SpeedReportHandler::~SpeedReportHandler() = default;

void SpeedReportHandler::RegisterMessages() {
  web_ui()->RegisterMessageCallback(
      "getSpeedReport",
      base::BindRepeating(&SpeedReportHandler::HandleGetSpeedReport,
                          base::Unretained(this)));
  web_ui()->RegisterMessageCallback(
      "refreshTabMemory",
      base::BindRepeating(&SpeedReportHandler::HandleRefreshTabMemory,
                          base::Unretained(this)));
  web_ui()->RegisterMessageCallback(
      "setKeepAwake",
      base::BindRepeating(&SpeedReportHandler::HandleSetKeepAwake,
                          base::Unretained(this)));
}

void SpeedReportHandler::HandleGetSpeedReport(const base::ListValue& args) {
  if (args.empty()) {
    return;
  }
  AllowJavascript();
  ResolveJavascriptCallback(args[0], BuildReport());
}

void SpeedReportHandler::HandleRefreshTabMemory(const base::ListValue& args) {
  if (args.empty()) {
    return;
  }
  AllowJavascript();
  // Per-tab memory is measured by the same collector as the tab hover card
  // memory line; the page asks for the report again a moment later.
  if (TabResourceUsageCollector* collector = TabResourceUsageCollector::Get()) {
    collector->ImmediatelyRefreshMetricsForAllTabs();
  }
  ResolveJavascriptCallback(args[0], base::Value());
}

void SpeedReportHandler::HandleSetKeepAwake(const base::ListValue& args) {
  // [callbackId, host, keepAwake]
  if (args.size() < 3 || !args[1].is_string() || !args[2].is_bool()) {
    return;
  }
  AllowJavascript();
  orbverse::speed::SetHostKeptAwake(profile_, args[1].GetString(),
                                    args[2].GetBool());
  ResolveJavascriptCallback(args[0], base::Value());
}

base::DictValue SpeedReportHandler::BuildReport() {
  base::DictValue report;

  // --- Startup ---------------------------------------------------------
  base::DictValue startup;
  startup.Set("windowFirstPaintMs",
              MeanOrNone(GetHistogramMean(kWindowFirstPaint)));
  startup.Set("firstPageNonEmptyPaintMs",
              MeanOrNone(GetHistogramMean(kFirstPageNonEmptyPaint)));
  report.Set("startup", std::move(startup));

  // --- Page loads (this session) ---------------------------------------
  base::DictValue page_loads;
  const std::optional<HistogramMean> fcp =
      GetHistogramMean(kFirstContentfulPaint);
  const std::optional<HistogramMean> lcp =
      GetHistogramMean(kLargestContentfulPaint);
  page_loads.Set("fcpMeanMs", MeanOrNone(fcp));
  page_loads.Set("lcpMeanMs", MeanOrNone(lcp));
  page_loads.Set("count",
                 static_cast<double>(fcp ? fcp->count : int64_t{0}));
  report.Set("pageLoads", std::move(page_loads));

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

  base::DictValue memory;
  memory.Set("tabCount", tab_count);
  memory.Set("awakeTabCount", static_cast<int>(awake_tabs.size()));
  memory.Set("measuredTabCount", measured_tabs);
  memory.Set("awakeBytes", awake_bytes);
  base::ListValue top;
  for (size_t i = 0; i < awake_tabs.size() && i < kTopTabs; ++i) {
    if (awake_tabs[i].bytes <= 0) {
      break;
    }
    base::DictValue row;
    row.Set("title", awake_tabs[i].title);
    row.Set("host", awake_tabs[i].host);
    row.Set("bytes", awake_tabs[i].bytes);
    top.Append(std::move(row));
  }
  memory.Set("topTabs", std::move(top));
  report.Set("memory", std::move(memory));

  base::DictValue sleeping;
  sleeping.Set("count", static_cast<int>(sleeping_tabs.size()));
  sleeping.Set("freedBytes", freed_bytes);
  PrefService* const prefs = profile_->GetPrefs();
  sleeping.Set("memorySaverOn",
               pm_prefs::GetCurrentMemorySaverModeState(prefs) !=
                   pm_prefs::MemorySaverModeState::kDisabled);
  base::ListValue sleeping_rows;
  for (const TabEntry& tab : sleeping_tabs) {
    base::DictValue row;
    row.Set("title", tab.title);
    row.Set("host", tab.host);
    row.Set("bytes", tab.bytes);
    row.Set("canKeepAwake",
            orbverse::speed::CanKeepSiteAwake(profile_, tab.url));
    row.Set("keptAwake", orbverse::speed::IsSiteKeptAwake(profile_, tab.url));
    sleeping_rows.Append(std::move(row));
  }
  sleeping.Set("tabs", std::move(sleeping_rows));
  // Sites on the "Keep these sites awake" list.
  base::ListValue kept_awake;
  if (profile_->IsRegularProfile()) {
    for (const auto [host, unused_time] :
         prefs->GetDict(pm_prefs::kTabDiscardingExceptionsWithTime)) {
      kept_awake.Append(host);
    }
  }
  sleeping.Set("keptAwakeSites", std::move(kept_awake));
  report.Set("sleeping", std::move(sleeping));

  // --- Ad blocker (local counts, docs/ADBLOCK-PLAN.md 4.4) -------------
  base::DictValue adblock;
  if (orbverse_adblock::AdblockStats* stats =
          orbverse_adblock::AdblockStats::Get(profile_)) {
    const orbverse_adblock::AdblockStats::Totals totals = stats->GetTotals();
    adblock.Set("available", true);
    adblock.Set("week", static_cast<double>(totals.week));
    adblock.Set("ads", static_cast<double>(totals.ads));
    adblock.Set("trackers", static_cast<double>(totals.trackers));
    adblock.Set("cookieNotices", static_cast<double>(totals.cookie_notices));
    adblock.Set("sinceMs",
                totals.since.InMillisecondsFSinceUnixEpochIgnoringNull());
  } else {
    adblock.Set("available", false);
  }
  report.Set("adblock", std::move(adblock));

  return report;
}

}  // namespace orbverse::speed_report
