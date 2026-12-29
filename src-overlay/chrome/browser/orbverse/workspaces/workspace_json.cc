// Copyright (c) 2026 The ORBVERSE Project. All rights reserved.
// Proprietary and confidential. Use, copying or distribution requires
// written permission. See the LICENSE file.

#include "chrome/browser/orbverse/workspaces/workspace_json.h"

#include <algorithm>
#include <cstdint>
#include <map>
#include <utility>

#include "base/base64.h"
#include "base/i18n/time_formatting.h"
#include "base/json/json_reader.h"
#include "base/json/json_writer.h"
#include "base/json/values_util.h"
#include "base/pickle.h"
#include "base/strings/string_number_conversions.h"
#include "base/strings/utf_string_conversions.h"
#include "third_party/blink/public/common/chrome_debug_urls.h"
#include "url/gurl.h"
#include "url/url_constants.h"

namespace orbverse::workspaces {

namespace {

// Store keys (plan 4.3).
constexpr char kFormatKey[] = "format";
constexpr char kVersionKey[] = "version";
constexpr char kOrderKey[] = "order";
constexpr char kPendingSwitchKey[] = "pending_switch";
constexpr char kWorkspacesKey[] = "workspaces";
constexpr char kNameKey[] = "name";
constexpr char kColorKey[] = "color";
constexpr char kCreatedKey[] = "created";
constexpr char kModifiedKey[] = "modified";
constexpr char kLastOpenedKey[] = "last_opened";
constexpr char kActiveTabKey[] = "active_tab_index";
constexpr char kSettingsKey[] = "settings";
constexpr char kLazyLoadKey[] = "lazy_load";
constexpr char kGroupsKey[] = "groups";
constexpr char kKeyKey[] = "key";
constexpr char kTitleKey[] = "title";
constexpr char kCollapsedKey[] = "collapsed";
constexpr char kTabsKey[] = "tabs";
constexpr char kPinnedKey[] = "pinned";
constexpr char kGroupKey[] = "group";
constexpr char kNavIndexKey[] = "nav_index";
constexpr char kUrlKey[] = "url";
constexpr char kNavsKey[] = "navs";
constexpr char kLastActiveKey[] = "last_active";
constexpr char kFromKey[] = "from";
constexpr char kToKey[] = "to";
constexpr char kStartedKey[] = "started";

// Export keys (plan 9.1).
constexpr char kExportedAtKey[] = "exported_at";
constexpr char kAppKey[] = "app";
constexpr char kIdKey[] = "id";
constexpr char kCreatedAtKey[] = "created_at";
constexpr char kModifiedAtKey[] = "modified_at";
constexpr char kActiveTabExportKey[] = "active_tab";

// A sane cap for back/forward entries read from a pickle.
constexpr int kMaxNavigationsPerTab = 200;

base::Time TimeOr(const base::Value* value, base::Time fallback) {
  std::optional<base::Time> time = base::ValueToTime(value);
  return time.value_or(fallback);
}

std::u16string StringOrEmpty(const base::DictValue& dict, std::string_view key) {
  const std::string* value = dict.FindString(key);
  return value ? base::UTF8ToUTF16(*value) : std::u16string();
}

base::DictValue GroupToValue(const WorkspaceGroup& group) {
  base::DictValue dict;
  dict.Set(kKeyKey, group.key);
  dict.Set(kTitleKey, group.title);
  dict.Set(kColorKey, ColorToString(group.color));
  dict.Set(kCollapsedKey, group.collapsed);
  return dict;
}

std::optional<WorkspaceGroup> GroupFromValue(const base::Value& value) {
  const base::DictValue* dict = value.GetIfDict();
  if (!dict) {
    return std::nullopt;
  }
  const std::string* key = dict->FindString(kKeyKey);
  if (!key || key->empty() || key->size() > 16) {
    return std::nullopt;
  }
  WorkspaceGroup group;
  group.key = *key;
  group.title = SanitizeTitle(StringOrEmpty(*dict, kTitleKey));
  if (const std::string* color = dict->FindString(kColorKey)) {
    group.color =
        ColorFromString(*color).value_or(tab_groups::TabGroupColorId::kGrey);
  }
  group.collapsed = dict->FindBool(kCollapsedKey).value_or(false);
  return group;
}

base::DictValue PendingSwitchToValue(const PendingSwitch& pending) {
  base::DictValue dict;
  dict.Set(kFromKey, pending.from.AsLowercaseString());
  dict.Set(kToKey, pending.to.AsLowercaseString());
  dict.Set(kStartedKey, base::TimeToValue(pending.started));
  return dict;
}

std::optional<PendingSwitch> PendingSwitchFromValue(const base::Value* value) {
  if (!value || !value->is_dict()) {
    return std::nullopt;
  }
  const base::DictValue& dict = value->GetDict();
  const std::string* from = dict.FindString(kFromKey);
  const std::string* to = dict.FindString(kToKey);
  if (!from || !to) {
    return std::nullopt;
  }
  PendingSwitch pending;
  pending.from = base::Uuid::ParseCaseInsensitive(*from);
  pending.to = base::Uuid::ParseCaseInsensitive(*to);
  pending.started = TimeOr(dict.Find(kStartedKey), base::Time());
  if (!pending.to.is_valid()) {
    return std::nullopt;
  }
  return pending;
}

base::DictValue TabToStoreValue(const WorkspaceTab& tab) {
  base::DictValue dict;
  dict.Set(kPinnedKey, tab.pinned);
  if (tab.group_key) {
    dict.Set(kGroupKey, *tab.group_key);
  } else {
    dict.Set(kGroupKey, base::Value());
  }
  dict.Set(kNavIndexKey, tab.current_navigation_index);
  dict.Set(kUrlKey, tab.url.possibly_invalid_spec());
  dict.Set(kTitleKey, tab.title);
  if (!tab.navigations.empty()) {
    dict.Set(kNavsKey, EncodeNavigations(tab.navigations));
  }
  dict.Set(kLastActiveKey, base::TimeToValue(tab.last_active));
  return dict;
}

std::optional<WorkspaceTab> TabFromStoreValue(const base::Value& value) {
  const base::DictValue* dict = value.GetIfDict();
  if (!dict) {
    return std::nullopt;
  }
  WorkspaceTab tab;
  if (const std::string* url = dict->FindString(kUrlKey)) {
    tab.url = GURL(*url);
  }
  tab.title = SanitizeTitle(StringOrEmpty(*dict, kTitleKey));
  tab.pinned = dict->FindBool(kPinnedKey).value_or(false);
  if (const std::string* group = dict->FindString(kGroupKey)) {
    tab.group_key = *group;
  }
  tab.current_navigation_index = dict->FindInt(kNavIndexKey).value_or(0);
  tab.last_active = TimeOr(dict->Find(kLastActiveKey), base::Time());
  if (const std::string* navs = dict->FindString(kNavsKey)) {
    // An unreadable pickle (for example written by another Chromium version)
    // is not fatal: the tab comes back from `url` (plan 10).
    if (!DecodeNavigations(*navs, &tab.navigations)) {
      tab.navigations.clear();
    }
  }
  if (tab.navigations.empty()) {
    if (!tab.url.is_valid()) {
      return std::nullopt;
    }
    tab.current_navigation_index = 0;
  } else if (!tab.url.is_valid()) {
    const int index =
        std::clamp(tab.current_navigation_index, 0,
                   static_cast<int>(tab.navigations.size()) - 1);
    tab.url = tab.navigations[index].virtual_url();
  }
  return tab;
}

base::DictValue WorkspaceToStoreValue(const Workspace& workspace) {
  base::DictValue dict;
  dict.Set(kNameKey, workspace.name);
  dict.Set(kColorKey, ColorToString(workspace.color));
  dict.Set(kCreatedKey, base::TimeToValue(workspace.created));
  dict.Set(kModifiedKey, base::TimeToValue(workspace.modified));
  dict.Set(kLastOpenedKey, base::TimeToValue(workspace.last_opened));
  dict.Set(kActiveTabKey, workspace.active_tab_index);
  base::DictValue settings;
  settings.Set(kLazyLoadKey, LazyLoadToString(workspace.lazy_load));
  dict.Set(kSettingsKey, std::move(settings));
  base::ListValue groups;
  for (const WorkspaceGroup& group : workspace.groups) {
    groups.Append(GroupToValue(group));
  }
  dict.Set(kGroupsKey, std::move(groups));
  base::ListValue tabs;
  for (const WorkspaceTab& tab : workspace.tabs) {
    tabs.Append(TabToStoreValue(tab));
  }
  dict.Set(kTabsKey, std::move(tabs));
  return dict;
}

std::optional<Workspace> WorkspaceFromStoreValue(const base::Uuid& id,
                                                 const base::Value& value) {
  const base::DictValue* dict = value.GetIfDict();
  if (!dict || !id.is_valid()) {
    return std::nullopt;
  }
  Workspace workspace;
  workspace.id = id;
  workspace.name = SanitizeName(StringOrEmpty(*dict, kNameKey));
  if (const std::string* color = dict->FindString(kColorKey)) {
    workspace.color =
        ColorFromString(*color).value_or(tab_groups::TabGroupColorId::kGrey);
  }
  workspace.created = TimeOr(dict->Find(kCreatedKey), base::Time());
  workspace.modified = TimeOr(dict->Find(kModifiedKey), workspace.created);
  workspace.last_opened = TimeOr(dict->Find(kLastOpenedKey), base::Time());
  workspace.active_tab_index = dict->FindInt(kActiveTabKey).value_or(0);
  if (const base::DictValue* settings = dict->FindDict(kSettingsKey)) {
    if (const std::string* lazy = settings->FindString(kLazyLoadKey)) {
      workspace.lazy_load = LazyLoadFromString(*lazy);
    }
  }
  if (const base::ListValue* groups = dict->FindList(kGroupsKey)) {
    for (const base::Value& group_value : *groups) {
      if (std::optional<WorkspaceGroup> group = GroupFromValue(group_value)) {
        workspace.groups.push_back(std::move(*group));
      }
    }
  }
  if (const base::ListValue* tabs = dict->FindList(kTabsKey)) {
    for (const base::Value& tab_value : *tabs) {
      if (std::optional<WorkspaceTab> tab = TabFromStoreValue(tab_value)) {
        workspace.tabs.push_back(std::move(*tab));
      }
    }
  }
  Normalize(workspace);
  return workspace;
}

// Export helpers ------------------------------------------------------------

base::DictValue WorkspaceToExportValue(const Workspace& workspace) {
  base::DictValue dict;
  dict.Set(kIdKey, workspace.id.AsLowercaseString());
  dict.Set(kNameKey, workspace.name);
  dict.Set(kColorKey, ColorToString(workspace.color));
  dict.Set(kCreatedAtKey, base::TimeFormatAsIso8601(workspace.created));
  dict.Set(kModifiedAtKey, base::TimeFormatAsIso8601(workspace.modified));
  dict.Set(kActiveTabExportKey, workspace.active_tab_index);
  base::DictValue settings;
  settings.Set(kLazyLoadKey, LazyLoadToString(workspace.lazy_load));
  dict.Set(kSettingsKey, std::move(settings));
  base::ListValue groups;
  for (const WorkspaceGroup& group : workspace.groups) {
    groups.Append(GroupToValue(group));
  }
  dict.Set(kGroupsKey, std::move(groups));
  base::ListValue tabs;
  for (const WorkspaceTab& tab : workspace.tabs) {
    base::DictValue tab_dict;
    tab_dict.Set(kUrlKey, tab.url.possibly_invalid_spec());
    tab_dict.Set(kTitleKey, tab.title);
    if (tab.pinned) {
      tab_dict.Set(kPinnedKey, true);
    }
    if (tab.group_key) {
      tab_dict.Set(kGroupKey, *tab.group_key);
    }
    tabs.Append(std::move(tab_dict));
  }
  dict.Set(kTabsKey, std::move(tabs));
  return dict;
}

std::u16string UniqueName(const std::u16string& name,
                          const std::set<std::u16string>& taken) {
  if (!taken.contains(name)) {
    return name;
  }
  for (int n = 2; n < 1000; ++n) {
    std::u16string suffix = u" (" + base::NumberToString16(n) + u")";
    std::u16string base_name = name;
    if (base_name.size() + suffix.size() > kMaxNameLength) {
      base_name = SanitizeName(
          std::u16string_view(name).substr(0, kMaxNameLength - suffix.size()));
    }
    std::u16string candidate = base_name + suffix;
    if (!taken.contains(candidate)) {
      return candidate;
    }
  }
  return name;
}

}  // namespace

StoreData::StoreData() = default;
StoreData::StoreData(StoreData&&) = default;
StoreData& StoreData::operator=(StoreData&&) = default;
StoreData::~StoreData() = default;

ImportContext::ImportContext() = default;
ImportContext::ImportContext(const ImportContext&) = default;
ImportContext& ImportContext::operator=(const ImportContext&) = default;
ImportContext::~ImportContext() = default;

ImportOutcome::ImportOutcome() = default;
ImportOutcome::ImportOutcome(ImportOutcome&&) = default;
ImportOutcome& ImportOutcome::operator=(ImportOutcome&&) = default;
ImportOutcome::~ImportOutcome() = default;

std::string EncodeNavigations(
    const std::vector<sessions::SerializedNavigationEntry>& navigations) {
  base::Pickle pickle;
  pickle.WriteInt(static_cast<int>(navigations.size()));
  for (const sessions::SerializedNavigationEntry& entry : navigations) {
    entry.WriteToPickle(kMaxNavigationEntryBytes, &pickle);
  }
  return base::Base64Encode(pickle.AsBytes());
}

bool DecodeNavigations(
    std::string_view encoded,
    std::vector<sessions::SerializedNavigationEntry>* navigations) {
  navigations->clear();
  std::optional<std::vector<uint8_t>> bytes = base::Base64Decode(encoded);
  if (!bytes || bytes->empty()) {
    return false;
  }
  base::Pickle pickle = base::Pickle::WithData(*bytes);
  base::PickleIterator iterator(pickle);
  int count = 0;
  if (!iterator.ReadInt(&count) || count < 0 ||
      count > kMaxNavigationsPerTab) {
    return false;
  }
  navigations->reserve(count);
  for (int i = 0; i < count; ++i) {
    sessions::SerializedNavigationEntry entry;
    if (!entry.ReadFromPickle(&iterator)) {
      navigations->clear();
      return false;
    }
    navigations->push_back(std::move(entry));
  }
  return true;
}

base::DictValue StoreToValue(const StoreData& data) {
  return StoreToValue(data.workspaces, data.pending_switch);
}

base::DictValue StoreToValue(const std::vector<Workspace>& all,
                             const std::optional<PendingSwitch>& pending) {
  base::DictValue root;
  root.Set(kFormatKey, kStoreFormat);
  root.Set(kVersionKey, kStoreVersion);
  base::ListValue order;
  base::DictValue workspaces;
  for (const Workspace& workspace : all) {
    const std::string& id = workspace.id.AsLowercaseString();
    order.Append(id);
    workspaces.Set(id, WorkspaceToStoreValue(workspace));
  }
  root.Set(kOrderKey, std::move(order));
  if (pending) {
    root.Set(kPendingSwitchKey, PendingSwitchToValue(*pending));
  } else {
    root.Set(kPendingSwitchKey, base::Value());
  }
  root.Set(kWorkspacesKey, std::move(workspaces));
  return root;
}

StoreParseResult StoreFromValue(const base::Value& value, StoreData* out) {
  *out = StoreData();
  const base::DictValue* root = value.GetIfDict();
  if (!root) {
    return StoreParseResult::kInvalid;
  }
  const std::string* format = root->FindString(kFormatKey);
  if (!format || *format != kStoreFormat) {
    return StoreParseResult::kInvalid;
  }
  const std::optional<int> version = root->FindInt(kVersionKey);
  if (!version || *version < 1) {
    return StoreParseResult::kInvalid;
  }
  if (*version > kStoreVersion) {
    return StoreParseResult::kNewerVersion;
  }
  // Version upgrades (UpgradeV1ToV2...) go here when kStoreVersion grows.

  const base::DictValue* workspaces = root->FindDict(kWorkspacesKey);
  const base::ListValue* order = root->FindList(kOrderKey);
  if (!workspaces) {
    return StoreParseResult::kInvalid;
  }
  std::set<base::Uuid> seen;
  auto add = [&](const std::string& id_string) {
    base::Uuid id = base::Uuid::ParseCaseInsensitive(id_string);
    if (!id.is_valid() || seen.contains(id) ||
        out->workspaces.size() >= kMaxWorkspaces) {
      return;
    }
    const base::Value* entry = workspaces->Find(id_string);
    if (!entry) {
      return;
    }
    if (std::optional<Workspace> workspace =
            WorkspaceFromStoreValue(id, *entry)) {
      seen.insert(id);
      out->workspaces.push_back(std::move(*workspace));
    }
  };
  if (order) {
    for (const base::Value& id_value : *order) {
      if (const std::string* id_string = id_value.GetIfString()) {
        add(*id_string);
      }
    }
  }
  // Workspaces missing from "order" (hand-edited file) go last.
  for (const auto [id_string, unused] : *workspaces) {
    add(id_string);
  }
  out->pending_switch = PendingSwitchFromValue(root->Find(kPendingSwitchKey));
  return StoreParseResult::kOk;
}

bool IsForbiddenRestoreUrl(const GURL& url) {
  if (blink::IsRendererDebugURL(url)) {
    return true;
  }
  if (url.SchemeIs("chrome")) {
    static constexpr std::string_view kBrowserDebugHosts[] = {
        "quit",
        "restart",
        "inducebrowsercrashforrealz",
        "inducebrowserdcheckforrealz",
        "inducebrowserheapcorruption",
    };
    for (std::string_view host : kBrowserDebugHosts) {
      if (url.host() == host) {
        return true;
      }
    }
  }
  return false;
}

bool IsAllowedImportUrl(const GURL& url) {
  if (!url.is_valid() || url.spec().size() > url::kMaxURLChars) {
    return false;
  }
  if (url.SchemeIs(url::kAboutScheme)) {
    return url.IsAboutBlank();
  }
  if (!url.SchemeIsHTTPOrHTTPS() && !url.SchemeIsFile() &&
      !url.SchemeIs("chrome")) {
    return false;
  }
  return !IsForbiddenRestoreUrl(url);
}

std::string ExportToJson(const std::vector<const Workspace*>& workspaces,
                         base::Time exported_at,
                         std::string_view app) {
  base::DictValue root;
  root.Set(kFormatKey, kExportFormat);
  root.Set(kVersionKey, kExportVersion);
  root.Set(kExportedAtKey, base::TimeFormatAsIso8601(exported_at));
  root.Set(kAppKey, app);
  base::ListValue list;
  for (const Workspace* workspace : workspaces) {
    list.Append(WorkspaceToExportValue(*workspace));
  }
  root.Set(kWorkspacesKey, std::move(list));
  return base::WriteJsonWithOptions(root,
                                    base::JSONWriter::OPTIONS_PRETTY_PRINT)
      .value_or(std::string());
}

ImportOutcome ParseImport(std::string_view json, const ImportContext& context) {
  ImportOutcome outcome;
  if (json.size() > kMaxImportFileSize) {
    outcome.status = ImportStatus::kTooLarge;
    return outcome;
  }
  std::optional<base::Value> parsed =
      base::JSONReader::Read(json, base::JSON_PARSE_RFC);
  if (!parsed) {
    outcome.status = ImportStatus::kNotJson;
    return outcome;
  }
  const base::DictValue* root = parsed->GetIfDict();
  if (!root) {
    outcome.status = ImportStatus::kWrongFormat;
    return outcome;
  }
  const std::string* format = root->FindString(kFormatKey);
  if (!format || *format != kExportFormat) {
    outcome.status = ImportStatus::kWrongFormat;
    return outcome;
  }
  const std::optional<int> version = root->FindInt(kVersionKey);
  if (!version || *version < 1) {
    outcome.status = ImportStatus::kInvalid;
    return outcome;
  }
  if (*version > kExportVersion) {
    outcome.status = ImportStatus::kNewerVersion;
    return outcome;
  }
  const base::ListValue* list = root->FindList(kWorkspacesKey);
  if (!list) {
    outcome.status = ImportStatus::kInvalid;
    return outcome;
  }
  if (context.room == 0) {
    outcome.status = ImportStatus::kNoRoom;
    return outcome;
  }

  std::set<base::Uuid> used_ids = context.existing_ids;
  std::set<std::u16string> used_names = context.existing_names;
  for (const base::Value& entry : *list) {
    const base::DictValue* dict = entry.GetIfDict();
    if (!dict) {
      outcome.status = ImportStatus::kInvalid;
      outcome.workspaces.clear();
      return outcome;
    }
    if (outcome.workspaces.size() >= std::min(context.room, kMaxWorkspaces)) {
      ++outcome.skipped_workspaces;
      continue;
    }

    Workspace workspace;
    const std::string* id_string = dict->FindString(kIdKey);
    workspace.id = id_string ? base::Uuid::ParseCaseInsensitive(*id_string)
                             : base::Uuid();
    if (!workspace.id.is_valid() || used_ids.contains(workspace.id)) {
      workspace.id = base::Uuid::GenerateRandomV4();
    }
    workspace.name = SanitizeName(StringOrEmpty(*dict, kNameKey));
    if (workspace.name.empty()) {
      workspace.name = context.fallback_name;
    }
    if (const std::string* color = dict->FindString(kColorKey)) {
      workspace.color =
          ColorFromString(*color).value_or(tab_groups::TabGroupColorId::kGrey);
    }
    workspace.active_tab_index =
        dict->FindInt(kActiveTabExportKey).value_or(0);
    if (const base::DictValue* settings = dict->FindDict(kSettingsKey)) {
      if (const std::string* lazy = settings->FindString(kLazyLoadKey)) {
        workspace.lazy_load = LazyLoadFromString(*lazy);
      }
    }
    if (const base::ListValue* groups = dict->FindList(kGroupsKey)) {
      for (const base::Value& group_value : *groups) {
        if (std::optional<WorkspaceGroup> group =
                GroupFromValue(group_value)) {
          workspace.groups.push_back(std::move(*group));
        }
      }
    }
    const base::ListValue* tabs = dict->FindList(kTabsKey);
    if (tabs) {
      int index = 0;
      int active_shift = 0;
      for (const base::Value& tab_value : *tabs) {
        const int this_index = index++;
        const base::DictValue* tab_dict = tab_value.GetIfDict();
        const std::string* url_string =
            tab_dict ? tab_dict->FindString(kUrlKey) : nullptr;
        GURL url = url_string ? GURL(*url_string) : GURL();
        if (!IsAllowedImportUrl(url) ||
            workspace.tabs.size() >= kMaxTabsPerWorkspace) {
          ++outcome.skipped_tabs;
          if (this_index < workspace.active_tab_index) {
            ++active_shift;
          }
          continue;
        }
        WorkspaceTab tab;
        tab.url = url;
        tab.title = SanitizeTitle(StringOrEmpty(*tab_dict, kTitleKey));
        if (tab.title.empty()) {
          tab.title = base::UTF8ToUTF16(url.host());
        }
        tab.pinned = tab_dict->FindBool(kPinnedKey).value_or(false);
        if (const std::string* group = tab_dict->FindString(kGroupKey)) {
          tab.group_key = *group;
        }
        tab.navigations.push_back(MakeNavigationEntry(tab.url, tab.title));
        workspace.tabs.push_back(std::move(tab));
      }
      workspace.active_tab_index -= active_shift;
    }
    if (workspace.tabs.empty()) {
      ++outcome.skipped_workspaces;
      continue;
    }
    workspace.created = context.now;
    workspace.modified = context.now;
    Normalize(workspace);
    if (workspace.name.empty()) {
      workspace.name = context.fallback_name;
    }
    workspace.name = UniqueName(workspace.name, used_names);
    used_names.insert(workspace.name);
    used_ids.insert(workspace.id);
    outcome.workspaces.push_back(std::move(workspace));
  }

  outcome.status = outcome.workspaces.empty() ? ImportStatus::kNothingToImport
                                              : ImportStatus::kOk;
  return outcome;
}

}  // namespace orbverse::workspaces
