// Copyright (c) 2026 The ORBVERSE Project. All rights reserved.
// Proprietary and confidential. Use, copying or distribution requires
// written permission. See the LICENSE file.

#include "chrome/browser/orbverse/security/passwords/password_strength.h"

#include <string>
#include <string_view>
#include <vector>

#include "base/functional/bind.h"
#include "base/location.h"
#include "base/logging.h"
#include "base/strings/string_split.h"
#include "base/task/thread_pool.h"
#include "chrome/grit/browser_resources.h"
#include "components/password_manager/core/browser/password_string.h"
#include "components/password_manager/core/browser/ui/weak_check_utility.h"
#include "third_party/zxcvbn-cpp/native-src/zxcvbn/frequency_lists.hpp"
#include "ui/base/resource/resource_bundle.h"

namespace orbverse::passwords {

namespace {

bool g_preload_started = false;  // UI thread only.

// Background: parses IDR_ORBVERSE_ZXCVBN_DICTS (one token per line, lists
// separated by an empty line; see scripts/make_zxcvbn_dicts.py) and hands
// the lists to zxcvbn. RankedDicts copies the words, so `data` can go.
void LoadBundledDictionaries() {
  if (!ui::ResourceBundle::HasSharedInstance()) {
    return;
  }
  const std::string data =
      ui::ResourceBundle::GetSharedInstance().LoadDataResourceString(
          IDR_ORBVERSE_ZXCVBN_DICTS);
  if (data.empty()) {
    LOG(ERROR) << "Orbverse: bundled zxcvbn dictionaries missing";
    return;
  }
  std::vector<std::vector<std::string_view>> dicts(1);
  for (std::string_view line : base::SplitStringPiece(
           data, "\n", base::KEEP_WHITESPACE, base::SPLIT_WANT_ALL)) {
    if (line.empty()) {
      if (!dicts.back().empty()) {
        dicts.emplace_back();
      }
      continue;
    }
    // RankedDicts treats bytes >= 0x80 as markers (the generator only writes
    // ASCII; skip anything else rather than hit its NOTREACHED()).
    bool ascii = true;
    for (char c : line) {
      if (static_cast<unsigned char>(c) >= 0x80) {
        ascii = false;
        break;
      }
    }
    if (ascii) {
      dicts.back().push_back(line);
    }
  }
  if (dicts.back().empty()) {
    dicts.pop_back();
  }
  zxcvbn::SetRankedDicts(zxcvbn::RankedDicts(dicts));
}

}  // namespace

void PreloadZxcvbnDictionaries() {
  if (g_preload_started) {
    return;
  }
  g_preload_started = true;
  base::ThreadPool::PostTask(
      FROM_HERE,
      {base::MayBlock(), base::TaskPriority::BEST_EFFORT,
       base::TaskShutdownBehavior::SKIP_ON_SHUTDOWN},
      base::BindOnce(&LoadBundledDictionaries));
}

bool ShouldWarnWeakPassword(const password_manager::PasswordString& password) {
  PreloadZxcvbnDictionaries();
  if (password.empty()) {
    return false;
  }
  return password_manager::IsWeak(password).value();
}

}  // namespace orbverse::passwords
