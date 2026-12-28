// Copyright 2026 The Orbverse Project. All rights reserved.
// Use of this source code is governed by a BSD-style license that can be
// found in the LICENSE file.

#ifndef COMPONENTS_ORBVERSE_ADBLOCK_CORE_ENGINE_PAIR_H_
#define COMPONENTS_ORBVERSE_ADBLOCK_CORE_ENGINE_PAIR_H_

#include <cstdint>
#include <string>
#include <string_view>
#include <vector>

#include "base/containers/span.h"
#include "base/sequence_checker.h"
#include "components/orbverse_adblock/core/adblock_types.h"
#include "components/orbverse_adblock/rs/src/ffi.rs.h"
#include "third_party/rust/cxx/v1/cxx.h"

namespace orbverse_adblock {

// Input for BuildSerializedEngine(): one list's text and whether it may use
// trusted scriptlets.
struct ListSource {
  ListSource();
  ListSource(std::string id, std::string text, bool trusted);
  ListSource(ListSource&&);
  ListSource& operator=(ListSource&&);
  ~ListSource();

  std::string id;
  std::string text;
  bool trusted = false;
};

// Result of BuildSerializedEngine().
struct BuiltEngine {
  BuiltEngine();
  BuiltEngine(BuiltEngine&&);
  BuiltEngine& operator=(BuiltEngine&&);
  ~BuiltEngine();

  std::vector<uint8_t> dat;
  // List id per engine source index (catalog order of the inputs).
  std::vector<std::string> list_ids;
  // Rule-line estimate per list, same order.
  std::vector<uint32_t> rule_lines;
};

// Compiles lists into a serialized engine ("DAT"). Slow (seconds for the
// full default set): call on a BEST_EFFORT background thread. Any thread.
BuiltEngine BuildSerializedEngine(std::vector<ListSource> lists);

// Reads `! Expires:` from a list header; 0 if missing.
int ReadListExpiresHours(std::string_view text);

// The two engines Orbverse matches against (docs/ADBLOCK-PLAN.md 2.7): the
// "default" engine with all catalog lists and the small "custom" engine with
// the user's own rules and lists. adblock-rust engines are not thread-safe,
// so an EnginePair lives on one sequence (AdblockService's engine sequence).
class EnginePair {
 public:
  EnginePair();
  EnginePair(const EnginePair&) = delete;
  EnginePair& operator=(const EnginePair&) = delete;
  ~EnginePair();

  // Swaps in a new default engine from a DAT. `list_ids[i]` is the catalog
  // id of engine source index i. Returns false (keeping the old engine) if
  // the DAT does not load.
  bool LoadDefault(std::vector<uint8_t> dat, std::vector<std::string> list_ids);
  // Rebuilds the custom engine from the user's rules (trusted) and the
  // user-added lists (untrusted).
  void SetCustom(std::string user_rules, std::vector<std::string> user_lists);
  // Scriptlet and redirect resources (adblock-rust JSON), already verified.
  void SetResources(std::string json);

  CheckResult Check(const RequestInfo& request, bool aggressive) const;
  // `$csp` directives for a document or sub-frame, or empty.
  std::string Csp(const RequestInfo& request) const;
  CosmeticPayload Cosmetic(const std::string& url, bool aggressive) const;
  std::vector<std::string> HiddenSelectors(
      const std::vector<std::string>& classes,
      const std::vector<std::string>& ids,
      const std::vector<std::string>& exceptions) const;

  struct Stats {
    bool has_default = false;
    size_t default_dat_size = 0;
    size_t resources_size = 0;
  };
  Stats GetStats() const;

  bool has_default() const { return has_default_; }
  size_t default_dat_size() const { return default_dat_size_; }

 private:
  void FillListInfo(int list_index, bool from_custom, CheckResult& out) const;

  SEQUENCE_CHECKER(sequence_checker_);
  rust::Box<Engine> default_engine_;
  rust::Box<Engine> custom_engine_;
  std::vector<std::string> default_list_ids_;
  std::string resources_json_;
  bool has_default_ = false;
  size_t default_dat_size_ = 0;
};

}  // namespace orbverse_adblock

#endif  // COMPONENTS_ORBVERSE_ADBLOCK_CORE_ENGINE_PAIR_H_
