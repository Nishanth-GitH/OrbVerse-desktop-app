// Copyright (c) 2026 The ORBVERSE Project. All rights reserved.
// Proprietary and confidential. Use, copying or distribution requires
// written permission. See the LICENSE file.

#ifndef CHROME_BROWSER_ORBVERSE_WORKSPACES_WORKSPACE_JSON_H_
#define CHROME_BROWSER_ORBVERSE_WORKSPACES_WORKSPACE_JSON_H_

#include <cstddef>
#include <optional>
#include <set>
#include <string>
#include <string_view>
#include <vector>

#include "base/time/time.h"
#include "base/uuid.h"
#include "base/values.h"
#include "chrome/browser/orbverse/workspaces/workspace.h"

class GURL;

// Codecs for the internal store <profile>/Orbverse/workspaces.json and for
// the portable export file (docs/WORKSPACES-PROFILES-PLAN.md 4.3, 9). Pure
// functions, safe on any sequence.
namespace orbverse::workspaces {

inline constexpr char kStoreFormat[] = "orbverse.workspaces.store";
inline constexpr int kStoreVersion = 1;
inline constexpr char kExportFormat[] = "orbverse.workspaces";
inline constexpr int kExportVersion = 1;
// Import files above this size are refused (plan 9.3).
inline constexpr size_t kMaxImportFileSize = 10 * 1024 * 1024;
// Budget for one serialized navigation entry (PageState included).
inline constexpr int kMaxNavigationEntryBytes = 256 * 1024;

// ---------------------------------------------------------------------------
// Internal store.

struct StoreData {
  StoreData();
  StoreData(StoreData&&);
  StoreData& operator=(StoreData&&);
  ~StoreData();

  std::vector<Workspace> workspaces;
  std::optional<PendingSwitch> pending_switch;
};

enum class StoreParseResult {
  kOk,
  // Not a store file, or the top level is broken. Workspaces that could be
  // read are still returned.
  kInvalid,
  // Written by a newer Orbverse. Nothing is read; the caller keeps the file.
  kNewerVersion,
};

base::DictValue StoreToValue(const StoreData& data);
base::DictValue StoreToValue(const std::vector<Workspace>& workspaces,
                             const std::optional<PendingSwitch>& pending);
StoreParseResult StoreFromValue(const base::Value& value, StoreData* out);

// Back/forward list <-> base64 pickle ("navs" key).
std::string EncodeNavigations(
    const std::vector<sessions::SerializedNavigationEntry>& navigations);
bool DecodeNavigations(
    std::string_view encoded,
    std::vector<sessions::SerializedNavigationEntry>* navigations);

// ---------------------------------------------------------------------------
// Export / import.

enum class ImportStatus {
  kOk,
  kCancelled,
  kTooLarge,
  kNotJson,
  kWrongFormat,
  kNewerVersion,
  kInvalid,
  kNothingToImport,
  // The profile already holds kMaxWorkspaces.
  kNoRoom,
};

struct ImportContext {
  ImportContext();
  ImportContext(const ImportContext&);
  ImportContext& operator=(const ImportContext&);
  ~ImportContext();

  std::set<base::Uuid> existing_ids;
  std::set<std::u16string> existing_names;
  // How many workspaces may still be added.
  size_t room = kMaxWorkspaces;
  base::Time now;
  // Used when a workspace in the file has no usable name.
  std::u16string fallback_name = u"Imported workspace";
};

struct ImportOutcome {
  ImportOutcome();
  ImportOutcome(ImportOutcome&&);
  ImportOutcome& operator=(ImportOutcome&&);
  ~ImportOutcome();

  ImportStatus status = ImportStatus::kOk;
  std::vector<Workspace> workspaces;
  // Tabs dropped (bad or not allowed URLs, over the per-workspace cap).
  size_t skipped_tabs = 0;
  // Workspaces dropped (empty after filtering, malformed, over the cap).
  size_t skipped_workspaces = 0;
};

// Export: URLs, titles, pinned state and groups only; never back/forward
// history, PageState or form data (plan 9.1).
std::string ExportToJson(const std::vector<const Workspace*>& workspaces,
                         base::Time exported_at,
                         std::string_view app);

// Validates an export file (plan 9.3). Imported workspaces get fresh ids when
// theirs are missing, malformed or already used, and " (2)", " (3)"... when
// their name is taken.
ImportOutcome ParseImport(std::string_view json, const ImportContext& context);

// URLs a workspace file may bring in: http, https, file, chrome and
// about:blank; never javascript:, data:, blob:, filesystem:, view-source:,
// chrome-extension: or debug URLs such as chrome://crash.
bool IsAllowedImportUrl(const GURL& url);

// URLs never stored from a live tab (debug URLs that would crash, hang or
// quit when restored).
bool IsForbiddenRestoreUrl(const GURL& url);

}  // namespace orbverse::workspaces

#endif  // CHROME_BROWSER_ORBVERSE_WORKSPACES_WORKSPACE_JSON_H_
