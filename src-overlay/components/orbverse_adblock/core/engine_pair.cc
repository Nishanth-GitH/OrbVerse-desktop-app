// Copyright 2026 The Orbverse Project. All rights reserved.
// Use of this source code is governed by a BSD-style license that can be
// found in the LICENSE file.

#include "components/orbverse_adblock/core/engine_pair.h"

#include <utility>

#include "components/orbverse_adblock/core/filter_list_catalog.h"
#include "components/orbverse_adblock/rs/src/ffi.rs.h"

namespace orbverse_adblock {

namespace {

constexpr uint8_t kTrusted = 0xff;
constexpr uint8_t kUntrusted = 0;

rust::Slice<const uint8_t> AsSlice(std::string_view text) {
  return rust::Slice<const uint8_t>(
      reinterpret_cast<const uint8_t*>(text.data()), text.size());
}

rust::Slice<const uint8_t> AsSlice(base::span<const uint8_t> bytes) {
  return rust::Slice<const uint8_t>(bytes.data(), bytes.size());
}

std::vector<std::string> ToStrings(const rust::Vec<rust::String>& in) {
  std::vector<std::string> out;
  out.reserve(in.size());
  for (const rust::String& s : in) {
    out.emplace_back(s.data(), s.size());
  }
  return out;
}

std::string ToString(const rust::String& s) {
  return std::string(s.data(), s.size());
}

}  // namespace

ListSource::ListSource() = default;
ListSource::ListSource(std::string id, std::string text, bool trusted)
    : id(std::move(id)), text(std::move(text)), trusted(trusted) {}
ListSource::ListSource(ListSource&&) = default;
ListSource& ListSource::operator=(ListSource&&) = default;
ListSource::~ListSource() = default;

BuiltEngine::BuiltEngine() = default;
BuiltEngine::BuiltEngine(BuiltEngine&&) = default;
BuiltEngine& BuiltEngine::operator=(BuiltEngine&&) = default;
BuiltEngine::~BuiltEngine() = default;

BuiltEngine BuildSerializedEngine(std::vector<ListSource> lists) {
  BuiltEngine built;
  rust::Box<FilterSet> set = new_filter_set();
  for (ListSource& list : lists) {
    ListInfo info =
        set->add_list(AsSlice(list.text), list.trusted ? kTrusted : kUntrusted);
    // Source indexes are assigned in insertion order, starting at 0.
    if (info.source_index >= 0 &&
        static_cast<size_t>(info.source_index) == built.list_ids.size()) {
      built.list_ids.push_back(std::move(list.id));
      built.rule_lines.push_back(info.rule_lines);
    }
    // Free the text as soon as it is parsed; the full set is large.
    std::string().swap(list.text);
  }
  rust::Box<Engine> engine = engine_from_filter_set(std::move(set));
  rust::Vec<uint8_t> dat = engine->serialize();
  built.dat.assign(dat.begin(), dat.end());
  return built;
}

int ReadListExpiresHours(std::string_view text) {
  // Only the header matters; avoid copying a large list into Rust.
  constexpr size_t kHeaderBytes = 4096;
  return read_list_info(AsSlice(text.substr(0, kHeaderBytes))).expires_hours;
}

EnginePair::EnginePair()
    : default_engine_(new_empty_engine()), custom_engine_(new_empty_engine()) {
  DETACH_FROM_SEQUENCE(sequence_checker_);
}

EnginePair::~EnginePair() {
  DCHECK_CALLED_ON_VALID_SEQUENCE(sequence_checker_);
}

bool EnginePair::LoadDefault(std::vector<uint8_t> dat,
                             std::vector<std::string> list_ids) {
  DCHECK_CALLED_ON_VALID_SEQUENCE(sequence_checker_);
  rust::Box<Engine> engine = new_empty_engine();
  if (!engine->deserialize(AsSlice(base::span<const uint8_t>(dat)))) {
    return false;
  }
  if (!resources_json_.empty()) {
    engine->use_resources_json(resources_json_);
  }
  default_engine_ = std::move(engine);
  default_list_ids_ = std::move(list_ids);
  has_default_ = true;
  default_dat_size_ = dat.size();
  return true;
}

void EnginePair::SetCustom(std::string user_rules,
                           std::vector<std::string> user_lists) {
  DCHECK_CALLED_ON_VALID_SEQUENCE(sequence_checker_);
  rust::Box<FilterSet> set = new_filter_set();
  // The user's own rules may use trusted scriptlets; lists added by address
  // may not (docs/ADBLOCK-PLAN.md 2.6).
  set->add_list(AsSlice(user_rules), kTrusted);
  for (const std::string& list : user_lists) {
    set->add_list(AsSlice(list), kUntrusted);
  }
  rust::Box<Engine> engine = engine_from_filter_set(std::move(set));
  if (!resources_json_.empty()) {
    engine->use_resources_json(resources_json_);
  }
  custom_engine_ = std::move(engine);
}

void EnginePair::SetResources(std::string json) {
  DCHECK_CALLED_ON_VALID_SEQUENCE(sequence_checker_);
  resources_json_ = std::move(json);
  default_engine_->use_resources_json(resources_json_);
  custom_engine_->use_resources_json(resources_json_);
}

void EnginePair::FillListInfo(int list_index,
                              bool from_custom,
                              CheckResult& out) const {
  out.from_custom = from_custom;
  if (from_custom || list_index < 0 ||
      static_cast<size_t>(list_index) >= default_list_ids_.size()) {
    return;
  }
  out.list_id = default_list_ids_[list_index];
  if (const CatalogEntry* entry = FindCatalogEntry(out.list_id)) {
    out.security = entry->security;
    out.category = CategoryForGroup(entry->group);
  }
}

CheckResult EnginePair::Check(const RequestInfo& request,
                              bool aggressive) const {
  DCHECK_CALLED_ON_VALID_SEQUENCE(sequence_checker_);
  MatchResult r = check_engines(
      *default_engine_, *custom_engine_, request.url, request.host,
      request.source_host, request.request_type, request.third_party,
      request.method, aggressive);
  CheckResult out;
  out.block = r.block;
  out.matched = r.matched;
  out.important = r.important;
  out.redirect = ToString(r.redirect);
  out.rewritten_url = ToString(r.rewritten_url);
  FillListInfo(r.list_index, r.from_custom, out);
  // CNAME uncloaking: a request that matched nothing at all (no block, no
  // exception, no redirect or removeparam) is checked again under each name
  // its host is an alias of, as a third-party request. Only a plain block is
  // taken from an alias (no `$redirect`, `$removeparam` or `$csp`), as uBO
  // does. An exception for the visible host always wins.
  if (!out.block && !out.matched && !r.exception && out.redirect.empty() &&
      out.rewritten_url.empty()) {
    for (const CnameAlias& alias : request.cname_aliases) {
      MatchResult a = check_engines(
          *default_engine_, *custom_engine_, alias.url, alias.host,
          request.source_host, request.request_type, /*third_party=*/true,
          request.method, aggressive);
      if (a.block) {
        out.block = true;
        out.matched = true;
        out.important = a.important;
        out.cname = true;
        FillListInfo(a.list_index, a.from_custom, out);
        return out;
      }
    }
  }
  // `$csp` only applies to documents and frames.
  if (!out.block && out.redirect.empty() &&
      (request.request_type == "sub_frame" ||
       request.request_type == "document")) {
    out.csp = Csp(request);
  }
  return out;
}

EnginePair::Stats EnginePair::GetStats() const {
  DCHECK_CALLED_ON_VALID_SEQUENCE(sequence_checker_);
  Stats stats;
  stats.has_default = has_default_;
  stats.default_dat_size = default_dat_size_;
  stats.resources_size = resources_json_.size();
  return stats;
}

std::string EnginePair::Csp(const RequestInfo& request) const {
  DCHECK_CALLED_ON_VALID_SEQUENCE(sequence_checker_);
  return ToString(csp_engines(*default_engine_, *custom_engine_, request.url,
                              request.host, request.source_host,
                              request.request_type, request.third_party));
}

CosmeticPayload EnginePair::Cosmetic(const std::string& url,
                                     bool aggressive) const {
  DCHECK_CALLED_ON_VALID_SEQUENCE(sequence_checker_);
  CosmeticResult r =
      cosmetic_engines(*default_engine_, *custom_engine_, url, aggressive);
  CosmeticPayload out;
  out.hide_selectors = ToStrings(r.hide_selectors);
  out.procedural_actions = ToStrings(r.procedural_actions);
  out.exceptions = ToStrings(r.exceptions);
  out.scriptlets = ToString(r.injected_script);
  out.generichide = r.generichide;
  return out;
}

std::vector<std::string> EnginePair::HiddenSelectors(
    const std::vector<std::string>& classes,
    const std::vector<std::string>& ids,
    const std::vector<std::string>& exceptions) const {
  DCHECK_CALLED_ON_VALID_SEQUENCE(sequence_checker_);
  return ToStrings(hidden_selectors_engines(*default_engine_, *custom_engine_,
                                            classes, ids, exceptions));
}

}  // namespace orbverse_adblock
