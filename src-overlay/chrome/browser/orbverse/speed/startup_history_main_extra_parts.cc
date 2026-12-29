// Copyright (c) 2026 The ORBVERSE Project. All rights reserved.
// Proprietary and confidential. Use, copying or distribution requires
// written permission. See the LICENSE file.

#include "chrome/browser/orbverse/speed/startup_history_main_extra_parts.h"

#include <cstdint>
#include <memory>
#include <optional>
#include <string_view>

#include "base/functional/bind.h"
#include "base/location.h"
#include "base/metrics/histogram_base.h"
#include "base/metrics/histogram_samples.h"
#include "base/metrics/statistics_recorder.h"
#include "base/task/sequenced_task_runner.h"
#include "base/time/time.h"
#include "chrome/browser/browser_process.h"
#include "chrome/browser/orbverse/speed/startup_history.h"

namespace orbverse::speed {

namespace {

// Same histograms as the Speed report's Startup card
// (speed_report_handler.cc).
constexpr char kWindowFirstPaint[] = "Startup.BrowserWindow.FirstPaint";
constexpr char kFirstPagePaint[] = "Startup.FirstWebContents.NonEmptyPaint3";

constexpr base::TimeDelta kFirstCheck = base::Seconds(15);
constexpr base::TimeDelta kLastCheck = base::Seconds(60);

// The value recorded this launch (the histograms get one sample per launch;
// with more, the mean).
std::optional<double> GetLaunchValue(std::string_view name) {
  const base::HistogramBase* histogram =
      base::StatisticsRecorder::FindHistogram(name);
  if (!histogram) {
    return std::nullopt;
  }
  const std::unique_ptr<base::HistogramSamples> samples =
      histogram->SnapshotSamples();
  const int64_t count = samples ? samples->TotalCount() : 0;
  if (count <= 0) {
    return std::nullopt;
  }
  return static_cast<double>(samples->sum()) / count;
}

}  // namespace

StartupHistoryMainExtraParts::StartupHistoryMainExtraParts() = default;

StartupHistoryMainExtraParts::~StartupHistoryMainExtraParts() = default;

void StartupHistoryMainExtraParts::PostBrowserStart() {
  base::SequencedTaskRunner::GetCurrentDefault()->PostDelayedTask(
      FROM_HERE,
      base::BindOnce(
          [](base::WeakPtr<StartupHistoryMainExtraParts> self) {
            if (!self || self->TryRecord(/*last_try=*/false)) {
              return;
            }
            base::SequencedTaskRunner::GetCurrentDefault()->PostDelayedTask(
                FROM_HERE,
                base::BindOnce(
                    [](base::WeakPtr<StartupHistoryMainExtraParts> self) {
                      if (self) {
                        self->TryRecord(/*last_try=*/true);
                      }
                    },
                    self),
                kLastCheck - kFirstCheck);
          },
          weak_factory_.GetWeakPtr()),
      kFirstCheck);
}

bool StartupHistoryMainExtraParts::TryRecord(bool last_try) {
  if (recorded_) {
    return true;
  }
  PrefService* local_state = g_browser_process->local_state();
  if (!local_state) {
    return true;
  }
  const std::optional<double> window = GetLaunchValue(kWindowFirstPaint);
  if (!window) {
    return last_try;
  }
  StartupSample sample;
  sample.time = base::Time::Now();
  sample.window_ms = *window;
  sample.page_ms = GetLaunchValue(kFirstPagePaint);
  AppendStartupSample(local_state, sample);
  recorded_ = true;
  return true;
}

}  // namespace orbverse::speed
