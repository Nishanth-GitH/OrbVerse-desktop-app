// Copyright 2026 The Orbverse Project. All rights reserved.
// Use of this source code is governed by a BSD-style license that can be
// found in the LICENSE file.

#include "chrome/browser/orbverse/adblock/adblock_main_extra_parts.h"

#include "base/files/file_path.h"
#include "base/path_service.h"
#include "chrome/browser/browser_process.h"
#include "chrome/browser/orbverse/adblock/adblock_service.h"
#include "chrome/common/chrome_paths.h"
#include "components/orbverse_adblock/rs/src/ffi.rs.h"
#include "services/network/public/cpp/shared_url_loader_factory.h"

namespace orbverse_adblock {

AdblockMainExtraParts::AdblockMainExtraParts() = default;
AdblockMainExtraParts::~AdblockMainExtraParts() = default;

void AdblockMainExtraParts::PreProfileInit() {
  // adblock-rust is built without its own public-suffix list; it asks
  // net::registry_controlled_domains through this resolver. Once per process.
  set_domain_resolver();

  base::FilePath user_data_dir;
  base::PathService::Get(chrome::DIR_USER_DATA, &user_data_dir);
  service_ = std::make_unique<AdblockService>(
      g_browser_process->local_state(),
      g_browser_process->shared_url_loader_factory(), user_data_dir,
      g_browser_process->GetApplicationLocale());
  service_->Start();
}

void AdblockMainExtraParts::PostMainMessageLoopRun() {
  service_.reset();
}

}  // namespace orbverse_adblock
