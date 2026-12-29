// Copyright (c) 2026 The ORBVERSE Project. All rights reserved.
// Proprietary and confidential. Use, copying or distribution requires
// written permission. See the LICENSE file.

#include "chrome/browser/orbverse/media/widevine_main_extra_parts.h"

#include <memory>

#include "base/command_line.h"
#include "chrome/browser/browser_process.h"
#include "chrome/browser/orbverse/media/widevine_component_manager.h"
#include "chrome/common/chrome_switches.h"

namespace orbverse::media {

WidevineMainExtraParts::WidevineMainExtraParts() = default;

WidevineMainExtraParts::~WidevineMainExtraParts() = default;

void WidevineMainExtraParts::PostBrowserStart() {
  // Same condition as RegisterComponentsForUpdate() in
  // chrome_browser_main.cc: --disable-component-update registers nothing.
  if (base::CommandLine::ForCurrentProcess()->HasSwitch(
          switches::kDisableComponentUpdate)) {
    return;
  }
  if (!g_browser_process->component_updater() ||
      !g_browser_process->local_state()) {
    return;
  }
  manager_ = std::make_unique<WidevineComponentManager>(
      g_browser_process->component_updater(),
      g_browser_process->local_state());
}

void WidevineMainExtraParts::PostMainMessageLoopRun() {
  // Before Local State goes away: drops the pref observer.
  manager_.reset();
}

}  // namespace orbverse::media
