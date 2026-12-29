// Copyright (c) 2026 The ORBVERSE Project. All rights reserved.
// Proprietary and confidential. Use, copying or distribution requires
// written permission. See the LICENSE file.

#include "chrome/browser/orbverse/importer/chromium_importer.h"

#include <algorithm>
#include <optional>
#include <string>
#include <utility>
#include <vector>

#include "base/compiler_specific.h"
#include "base/containers/span.h"
#include "base/files/file.h"
#include "base/files/file_path.h"
#include "base/files/file_util.h"
#include "base/files/scoped_temp_dir.h"
#include "base/json/json_reader.h"
#include "base/logging.h"
#include "base/path_service.h"
#include "base/strings/string_number_conversions.h"
#include "base/strings/utf_string_conversions.h"
#include "base/time/time.h"
#include "base/values.h"
#include "build/build_config.h"
#include "components/user_data_importer/common/importer_data_types.h"
#include "sql/database.h"
#include "sql/statement.h"
#include "url/gurl.h"

#if BUILDFLAG(IS_WIN)
#include <windows.h>

#include <dpapi.h>

#include "base/base64.h"
#include "base/base_paths_win.h"
#include "crypto/aead.h"
#endif

namespace orbverse::importer {

namespace {

// Size caps for the JSON files we parse. Real files are far smaller.
constexpr size_t kMaxLocalStateSize = 16 * 1024 * 1024;
constexpr size_t kMaxBookmarksSize = 64 * 1024 * 1024;

// File names inside a profile folder (as in chrome/common/chrome_constants).
constexpr base::FilePath::CharType kLocalStateName[] =
    FILE_PATH_LITERAL("Local State");
constexpr base::FilePath::CharType kBookmarksName[] =
    FILE_PATH_LITERAL("Bookmarks");
constexpr base::FilePath::CharType kHistoryName[] =
    FILE_PATH_LITERAL("History");
constexpr base::FilePath::CharType kWebDataName[] =
    FILE_PATH_LITERAL("Web Data");
#if BUILDFLAG(IS_WIN)
constexpr base::FilePath::CharType kLoginDataName[] =
    FILE_PATH_LITERAL("Login Data");
constexpr base::FilePath::CharType kLoginDataForAccountName[] =
    FILE_PATH_LITERAL("Login Data For Account");
#endif

// sql::Database wants a tag from sql/histograms.xml. Metrics are off in
// Orbverse; this is the tag upstream uses for reading another browser's
// database (the Firefox importer), so no histograms.xml patch is needed.
#define ORBVERSE_IMPORTER_DB_TAG "FirefoxImporter"

std::optional<base::DictValue> ReadJsonDict(const base::FilePath& path,
                                            size_t max_size) {
  std::string contents;
  if (!base::ReadFileToStringWithMaxSize(path, &contents, max_size)) {
    return std::nullopt;
  }
  return base::JSONReader::ReadDict(contents, base::JSON_PARSE_RFC);
}

// A profile folder name from Local State must be a plain child folder.
bool IsSafeProfileDirName(const base::FilePath& name) {
  return !name.empty() && !name.ReferencesParent() && name.BaseName() == name &&
         name.value() != FILE_PATH_LITERAL(".");
}

uint16_t ItemsInProfileDir(const base::FilePath& dir) {
  uint16_t items = 0;
  if (base::PathExists(dir.Append(kBookmarksName))) {
    items |= user_data_importer::FAVORITES;
  }
  if (base::PathExists(dir.Append(kHistoryName))) {
    items |= user_data_importer::HISTORY;
  }
#if BUILDFLAG(IS_WIN)
  // Passwords need DPAPI, so they are offered on Windows only.
  if (base::PathExists(dir.Append(kLoginDataName))) {
    items |= user_data_importer::PASSWORDS;
  }
#endif
  if (base::PathExists(dir.Append(kWebDataName))) {
    items |= user_data_importer::AUTOFILL_FORM_DATA;
  }
  return items;
}

base::Time TimeFromWindowsEpochMicros(const std::string* value) {
  int64_t micros = 0;
  if (!value || !base::StringToInt64(*value, &micros) || micros <= 0) {
    return base::Time::Now();
  }
  return base::Time::FromDeltaSinceWindowsEpoch(base::Microseconds(micros));
}

void ParseBookmarkNode(
    const base::DictValue& node,
    bool in_toolbar,
    std::vector<std::u16string>& path,
    std::vector<user_data_importer::ImportedBookmarkEntry>* out) {
  const std::string* type = node.FindString("type");
  const std::string* name = node.FindString("name");
  std::u16string title = name ? base::UTF8ToUTF16(*name) : std::u16string();
  if (type && *type == "url") {
    const std::string* url = node.FindString("url");
    if (!url) {
      return;
    }
    GURL gurl(*url);
    if (!gurl.is_valid()) {
      return;
    }
    user_data_importer::ImportedBookmarkEntry entry;
    entry.in_toolbar = in_toolbar;
    entry.is_folder = false;
    entry.url = std::move(gurl);
    entry.path = path;
    entry.title = std::move(title);
    entry.creation_time =
        TimeFromWindowsEpochMicros(node.FindString("date_added"));
    out->push_back(std::move(entry));
    return;
  }
  if (!type || *type != "folder") {
    return;
  }
  const base::ListValue* children = node.FindList("children");
  if (!children || children->empty()) {
    // Keep empty folders, as the Firefox importer does.
    user_data_importer::ImportedBookmarkEntry entry;
    entry.in_toolbar = in_toolbar;
    entry.is_folder = true;
    entry.path = path;
    entry.title = std::move(title);
    entry.creation_time =
        TimeFromWindowsEpochMicros(node.FindString("date_added"));
    out->push_back(std::move(entry));
    return;
  }
  path.push_back(std::move(title));
  for (const base::Value& child : *children) {
    if (const base::DictValue* child_dict = child.GetIfDict()) {
      ParseBookmarkNode(*child_dict, in_toolbar, path, out);
    }
  }
  path.pop_back();
}

void ParseBookmarkRoot(
    const base::DictValue& roots,
    std::string_view key,
    bool in_toolbar,
    bool keep_root_name,
    std::u16string_view fallback_name,
    std::vector<user_data_importer::ImportedBookmarkEntry>* out) {
  const base::DictValue* root = roots.FindDict(key);
  if (!root) {
    return;
  }
  const base::ListValue* children = root->FindList("children");
  if (!children) {
    return;
  }
  std::vector<std::u16string> path;
  if (keep_root_name) {
    const std::string* name = root->FindString("name");
    path.push_back(name && !name->empty() ? base::UTF8ToUTF16(*name)
                                          : std::u16string(fallback_name));
  }
  for (const base::Value& child : *children) {
    if (const base::DictValue* child_dict = child.GetIfDict()) {
      ParseBookmarkNode(*child_dict, in_toolbar, path, out);
    }
  }
}

#if BUILDFLAG(IS_WIN)

std::optional<std::vector<uint8_t>> DpapiUnprotect(
    base::span<const uint8_t> input) {
  if (input.empty()) {
    return std::nullopt;
  }
  DATA_BLOB in_blob;
  in_blob.cbData = static_cast<DWORD>(input.size());
  in_blob.pbData = const_cast<BYTE*>(input.data());
  DATA_BLOB out_blob = {};
  // Same Windows user, no prompt, no elevation.
  if (!::CryptUnprotectData(&in_blob, nullptr, nullptr, nullptr, nullptr,
                            CRYPTPROTECT_UI_FORBIDDEN, &out_blob)) {
    return std::nullopt;
  }
  // SAFETY: CryptUnprotectData returned `cbData` bytes at `pbData`.
  base::span<const uint8_t> out =
      UNSAFE_BUFFERS(base::span(out_blob.pbData, out_blob.cbData));
  std::vector<uint8_t> result(out.begin(), out.end());
  ::SecureZeroMemory(out_blob.pbData, out_blob.cbData);
  ::LocalFree(out_blob.pbData);
  return result;
}

// The AES-256-GCM key for "v10"/"v11" values: Local State
// os_crypt.encrypted_key, base64 of "DPAPI" + a DPAPI blob.
std::optional<std::vector<uint8_t>> ReadPasswordKey(
    const base::FilePath& user_data_dir) {
  std::optional<base::DictValue> local_state =
      ReadJsonDict(user_data_dir.Append(kLocalStateName), kMaxLocalStateSize);
  if (!local_state) {
    return std::nullopt;
  }
  const std::string* encoded =
      local_state->FindStringByDottedPath("os_crypt.encrypted_key");
  if (!encoded) {
    return std::nullopt;
  }
  std::optional<std::vector<uint8_t>> wrapped = base::Base64Decode(*encoded);
  static constexpr std::string_view kDpapiPrefix = "DPAPI";
  if (!wrapped || wrapped->size() <= kDpapiPrefix.size() ||
      !std::equal(kDpapiPrefix.begin(), kDpapiPrefix.end(), wrapped->begin())) {
    return std::nullopt;
  }
  std::optional<std::vector<uint8_t>> key =
      DpapiUnprotect(base::span(*wrapped).subspan(kDpapiPrefix.size()));
  if (!key || key->size() != 32u) {
    return std::nullopt;
  }
  return key;
}

enum class DecryptResult { kOk, kAppBound, kFailed };

DecryptResult DecryptPassword(base::span<const uint8_t> value,
                              const std::optional<std::vector<uint8_t>>& key,
                              std::u16string* out) {
  static constexpr size_t kPrefixSize = 3;
  static constexpr size_t kNonceSize = 12;
  auto has_prefix = [&](std::string_view prefix) {
    return value.size() >= kPrefixSize &&
           std::equal(prefix.begin(), prefix.end(), value.begin());
  };
  std::optional<std::vector<uint8_t>> plain;
  if (has_prefix("v20")) {
    // App-Bound Encryption: only the browser's elevated service can read it.
    return DecryptResult::kAppBound;
  }
  if (has_prefix("v10") || has_prefix("v11")) {
    if (!key || value.size() <= kPrefixSize + kNonceSize) {
      return DecryptResult::kFailed;
    }
    base::span<const uint8_t> nonce = value.subspan(kPrefixSize, kNonceSize);
    base::span<const uint8_t> ciphertext =
        value.subspan(kPrefixSize + kNonceSize);
    plain = crypto::aead::Open(crypto::aead::AES_256_GCM, *key, ciphertext,
                               nonce, base::span<const uint8_t>());
  } else {
    // Values from before Chrome 80 are plain DPAPI blobs.
    plain = DpapiUnprotect(value);
  }
  if (!plain) {
    return DecryptResult::kFailed;
  }
  std::string utf8(plain->begin(), plain->end());
  ::SecureZeroMemory(plain->data(), plain->size());
  *out = base::UTF8ToUTF16(utf8);
  ::SecureZeroMemory(utf8.data(), utf8.size());
  return DecryptResult::kOk;
}

// Reads one copied Login Data database. Returns false if it couldn't be read
// at all.
bool ReadLoginDatabase(const base::FilePath& db_path,
                       const std::optional<std::vector<uint8_t>>& key,
                       ChromiumImportData* data,
                       size_t* undecryptable) {
  sql::Database db(sql::DatabaseOptions(), ORBVERSE_IMPORTER_DB_TAG);
  if (!db.Open(db_path) || !db.DoesTableExist("logins")) {
    return false;
  }
  sql::Statement statement(db.GetUniqueStatement(
      "SELECT origin_url, action_url, username_element, username_value, "
      "password_element, password_value, signon_realm, date_created, "
      "blacklisted_by_user, scheme FROM logins"));
  while (statement.Step()) {
    if (statement.ColumnBool(8)) {
      continue;  // "Never save" entries carry no password.
    }
    GURL url(statement.ColumnString(0));
    std::string signon_realm = statement.ColumnString(6);
    if (!url.is_valid() || signon_realm.empty()) {
      continue;
    }
    std::u16string password;
    switch (DecryptPassword(statement.ColumnBlob(5), key, &password)) {
      case DecryptResult::kOk:
        break;
      case DecryptResult::kAppBound:
        ++data->locked_passwords;
        continue;
      case DecryptResult::kFailed:
        ++*undecryptable;
        continue;
    }
    password_manager::PasswordForm form;
    const int scheme = statement.ColumnInt(9);
    form.scheme =
        scheme >= static_cast<int>(
                      password_manager::PasswordForm::Scheme::kMinValue) &&
                scheme <= static_cast<int>(
                              password_manager::PasswordForm::Scheme::kMaxValue)
            ? static_cast<password_manager::PasswordForm::Scheme>(scheme)
            : password_manager::PasswordForm::Scheme::kHtml;
    form.url = std::move(url);
    form.action = GURL(statement.ColumnString(1));
    form.username_element = statement.ColumnString16(2);
    form.username_value = statement.ColumnString16(3);
    form.password_element = statement.ColumnString16(4);
    form.password_value = password_manager::PasswordString(std::move(password));
    form.signon_realm = std::move(signon_realm);
    form.date_created = statement.ColumnTime(7);
    form.type = password_manager::PasswordForm::Type::kImported;
    form.in_store = password_manager::PasswordForm::Store::kProfileStore;
    data->passwords.push_back(std::move(form));
  }
  return statement.Succeeded();
}

#endif  // BUILDFLAG(IS_WIN)

ChromiumImportData ReadBookmarks(const ChromiumSourceProfile& profile) {
  ChromiumImportData data;
  std::string json;
  if (!base::ReadFileToStringWithMaxSize(
          profile.profile_dir.Append(kBookmarksName), &json,
          kMaxBookmarksSize)) {
    // The browser writes Bookmarks atomically (temp file + rename), so a
    // read failure means the file is missing or too large.
    data.result = ItemResult::kFailed;
    return data;
  }
  data.result = internal::ParseBookmarksJson(json, &data.bookmarks)
                    ? ItemResult::kOk
                    : ItemResult::kFailed;
  return data;
}

ChromiumImportData ReadHistory(const ChromiumSourceProfile& profile) {
  ChromiumImportData data;
  base::ScopedTempDir temp_dir;
  if (!temp_dir.CreateUniqueTempDir()) {
    data.result = ItemResult::kFailed;
    return data;
  }
  base::FilePath copy = internal::CopyDatabase(
      profile.profile_dir, kHistoryName, temp_dir.GetPath());
  data.result = copy.empty()
                    ? ItemResult::kLocked
                    : internal::ReadHistoryDatabase(copy, &data.history);
  return data;
}

ChromiumImportData ReadAutofill(const ChromiumSourceProfile& profile) {
  ChromiumImportData data;
  base::ScopedTempDir temp_dir;
  if (!temp_dir.CreateUniqueTempDir()) {
    data.result = ItemResult::kFailed;
    return data;
  }
  base::FilePath copy = internal::CopyDatabase(
      profile.profile_dir, kWebDataName, temp_dir.GetPath());
  data.result = copy.empty()
                    ? ItemResult::kLocked
                    : internal::ReadAutofillDatabase(copy, &data.autofill);
  return data;
}

ChromiumImportData ReadPasswords(const ChromiumSourceProfile& profile) {
  ChromiumImportData data;
#if BUILDFLAG(IS_WIN)
  base::ScopedTempDir temp_dir;
  if (!temp_dir.CreateUniqueTempDir()) {
    data.result = ItemResult::kFailed;
    return data;
  }
  const std::optional<std::vector<uint8_t>> key =
      ReadPasswordKey(profile.user_data_dir);
  size_t undecryptable = 0;
  bool any_read = false;
  bool any_locked_file = false;
  for (const base::FilePath::CharType* name :
       {kLoginDataName, kLoginDataForAccountName}) {
    if (!base::PathExists(profile.profile_dir.Append(name))) {
      continue;
    }
    base::FilePath copy =
        internal::CopyDatabase(profile.profile_dir, name, temp_dir.GetPath());
    if (copy.empty()) {
      any_locked_file = true;
      continue;
    }
    any_read |= ReadLoginDatabase(copy, key, &data, &undecryptable);
  }
  if (data.locked_passwords > 0 || undecryptable > 0) {
    // Undecryptable "v10" values mean the key couldn't be unwrapped (for
    // example a key protected differently); the file route always works.
    data.locked_passwords += undecryptable;
    data.result = ItemResult::kNeedsPasswordExport;
  } else if (any_read) {
    data.result = ItemResult::kOk;
  } else {
    data.result = any_locked_file ? ItemResult::kLocked : ItemResult::kFailed;
  }
  // Two stores can hold the same login; keep the first.
  std::vector<password_manager::PasswordForm> unique;
  for (password_manager::PasswordForm& form : data.passwords) {
    const bool seen = std::ranges::any_of(
        unique, [&](const password_manager::PasswordForm& other) {
          return other.signon_realm == form.signon_realm &&
                 other.username_value == form.username_value;
        });
    if (!seen) {
      unique.push_back(std::move(form));
    }
  }
  data.passwords = std::move(unique);
#else
  data.result = ItemResult::kNeedsPasswordExport;
#endif
  return data;
}

}  // namespace

std::string GetChromiumBrowserName(ChromiumBrowser browser) {
  switch (browser) {
    case ChromiumBrowser::kChrome:
      return "Chrome";
    case ChromiumBrowser::kEdge:
      return "Edge";
  }
  return "Chrome";
}

ChromiumSourceProfile::ChromiumSourceProfile() = default;
ChromiumSourceProfile::ChromiumSourceProfile(const ChromiumSourceProfile&) =
    default;
ChromiumSourceProfile& ChromiumSourceProfile::operator=(
    const ChromiumSourceProfile&) = default;
ChromiumSourceProfile::~ChromiumSourceProfile() = default;

ChromiumImportData::ChromiumImportData() = default;
ChromiumImportData::ChromiumImportData(ChromiumImportData&&) = default;
ChromiumImportData& ChromiumImportData::operator=(ChromiumImportData&&) =
    default;
ChromiumImportData::~ChromiumImportData() = default;

std::vector<std::pair<ChromiumBrowser, base::FilePath>>
GetChromiumUserDataDirs() {
  std::vector<std::pair<ChromiumBrowser, base::FilePath>> dirs;
  base::FilePath chrome;
  base::FilePath edge;
#if BUILDFLAG(IS_WIN)
  base::FilePath local_app_data;
  if (!base::PathService::Get(base::DIR_LOCAL_APP_DATA, &local_app_data)) {
    return dirs;
  }
  chrome = local_app_data.Append(FILE_PATH_LITERAL("Google"))
               .Append(FILE_PATH_LITERAL("Chrome"))
               .Append(FILE_PATH_LITERAL("User Data"));
  edge = local_app_data.Append(FILE_PATH_LITERAL("Microsoft"))
             .Append(FILE_PATH_LITERAL("Edge"))
             .Append(FILE_PATH_LITERAL("User Data"));
#elif BUILDFLAG(IS_MAC)
  const base::FilePath support =
      base::GetHomeDir().Append("Library").Append("Application Support");
  chrome = support.Append("Google").Append("Chrome");
  edge = support.Append("Microsoft Edge");
#else
  const base::FilePath config = base::GetHomeDir().Append(".config");
  chrome = config.Append("google-chrome");
  edge = config.Append("microsoft-edge");
#endif
  if (base::DirectoryExists(chrome)) {
    dirs.emplace_back(ChromiumBrowser::kChrome, chrome);
  }
  if (base::DirectoryExists(edge)) {
    dirs.emplace_back(ChromiumBrowser::kEdge, edge);
  }
  return dirs;
}

std::vector<ChromiumSourceProfile> DetectProfilesInUserDataDir(
    ChromiumBrowser browser,
    const base::FilePath& user_data_dir) {
  std::vector<ChromiumSourceProfile> profiles;
  std::vector<std::pair<base::FilePath, std::string>> candidates;
  std::string last_used;

  std::optional<base::DictValue> local_state =
      ReadJsonDict(user_data_dir.Append(kLocalStateName), kMaxLocalStateSize);
  if (local_state) {
    if (const std::string* value =
            local_state->FindStringByDottedPath("profile.last_used")) {
      last_used = *value;
    }
    if (const base::DictValue* cache =
            local_state->FindDictByDottedPath("profile.info_cache")) {
      for (const auto [dir_name, info] : *cache) {
        const base::FilePath dir = base::FilePath::FromUTF8Unsafe(dir_name);
        if (!IsSafeProfileDirName(dir)) {
          continue;
        }
        std::string name = dir_name;
        if (const base::DictValue* info_dict = info.GetIfDict()) {
          if (const std::string* display = info_dict->FindString("name");
              display && !display->empty()) {
            name = *display;
          }
        }
        candidates.emplace_back(dir, std::move(name));
      }
    }
  }
  if (candidates.empty()) {
    // No (readable) Local State: look for the default profile only.
    candidates.emplace_back(base::FilePath(FILE_PATH_LITERAL("Default")),
                            "Default");
  }

  // The last used profile first, then by folder name ("Default",
  // "Profile 1", ...).
  std::ranges::sort(candidates, [&](const auto& a, const auto& b) {
    const bool a_last = a.first.AsUTF8Unsafe() == last_used;
    const bool b_last = b.first.AsUTF8Unsafe() == last_used;
    if (a_last != b_last) {
      return a_last;
    }
    return a.first.value() < b.first.value();
  });

  for (auto& [dir, name] : candidates) {
    const base::FilePath profile_dir = user_data_dir.Append(dir);
    if (!base::DirectoryExists(profile_dir)) {
      continue;
    }
    const uint16_t items = ItemsInProfileDir(profile_dir);
    if (!items) {
      continue;
    }
    ChromiumSourceProfile profile;
    profile.browser = browser;
    profile.profile_name = std::move(name);
    profile.user_data_dir = user_data_dir;
    profile.profile_dir = profile_dir;
    profile.items = items;
    profiles.push_back(std::move(profile));
  }
  return profiles;
}

std::vector<ChromiumSourceProfile> DetectChromiumProfiles() {
  std::vector<ChromiumSourceProfile> all;
  for (const auto& [browser, dir] : GetChromiumUserDataDirs()) {
    std::vector<ChromiumSourceProfile> profiles =
        DetectProfilesInUserDataDir(browser, dir);
    all.insert(all.end(), std::make_move_iterator(profiles.begin()),
               std::make_move_iterator(profiles.end()));
  }
  return all;
}

ChromiumImportData ReadChromiumItem(const ChromiumSourceProfile& profile,
                                    uint16_t item) {
  switch (item) {
    case user_data_importer::FAVORITES:
      return ReadBookmarks(profile);
    case user_data_importer::HISTORY:
      return ReadHistory(profile);
    case user_data_importer::PASSWORDS:
      return ReadPasswords(profile);
    case user_data_importer::AUTOFILL_FORM_DATA:
      return ReadAutofill(profile);
    default:
      break;
  }
  ChromiumImportData data;
  data.result = ItemResult::kFailed;
  return data;
}

namespace internal {

bool ParseBookmarksJson(
    std::string_view json,
    std::vector<user_data_importer::ImportedBookmarkEntry>* out) {
  std::optional<base::DictValue> root =
      base::JSONReader::ReadDict(json, base::JSON_PARSE_RFC);
  if (!root) {
    return false;
  }
  const base::DictValue* roots = root->FindDict("roots");
  if (!roots) {
    return false;
  }
  ParseBookmarkRoot(*roots, "bookmark_bar", /*in_toolbar=*/true,
                    /*keep_root_name=*/true, u"Bookmarks bar", out);
  ParseBookmarkRoot(*roots, "other", /*in_toolbar=*/false,
                    /*keep_root_name=*/false, u"Other bookmarks", out);
  ParseBookmarkRoot(*roots, "synced", /*in_toolbar=*/false,
                    /*keep_root_name=*/true, u"Mobile bookmarks", out);
  return true;
}

ItemResult ReadHistoryDatabase(const base::FilePath& db_path,
                               history::URLRows* out) {
  sql::Database db(sql::DatabaseOptions(), ORBVERSE_IMPORTER_DB_TAG);
  if (!db.Open(db_path) || !db.DoesTableExist("urls")) {
    return ItemResult::kFailed;
  }
  // The most recent pages first, capped so a decade of history doesn't stall
  // the import. Hidden rows are subframes and redirects.
  sql::Statement statement(db.GetUniqueStatement(
      "SELECT url, title, visit_count, typed_count, last_visit_time "
      "FROM urls WHERE hidden = 0 AND visit_count > 0 "
      "ORDER BY last_visit_time DESC LIMIT 20000"));
  while (statement.Step() && out->size() < kMaxHistoryRows) {
    GURL url(statement.ColumnString(0));
    if (!url.is_valid() || !url.SchemeIsHTTPOrHTTPS()) {
      continue;
    }
    history::URLRow row(url);
    row.set_title(statement.ColumnString16(1));
    row.set_visit_count(std::max(1, statement.ColumnInt(2)));
    row.set_typed_count(std::max(0, statement.ColumnInt(3)));
    row.set_last_visit(statement.ColumnTime(4));
    row.set_hidden(false);
    out->push_back(std::move(row));
  }
  return statement.Succeeded() ? ItemResult::kOk : ItemResult::kFailed;
}

ItemResult ReadAutofillDatabase(const base::FilePath& db_path,
                                std::vector<autofill::AutocompleteEntry>* out) {
  sql::Database db(sql::DatabaseOptions(), ORBVERSE_IMPORTER_DB_TAG);
  if (!db.Open(db_path) || !db.DoesTableExist("autofill")) {
    return ItemResult::kFailed;
  }
  // date_created and date_last_used are seconds since 1970 (time_t).
  sql::Statement statement(db.GetUniqueStatement(
      "SELECT name, value, date_created, date_last_used FROM autofill "
      "ORDER BY date_last_used DESC LIMIT 10000"));
  while (statement.Step() && out->size() < kMaxAutofillEntries) {
    std::u16string name = statement.ColumnString16(0);
    std::u16string value = statement.ColumnString16(1);
    if (name.empty() || value.empty()) {
      continue;
    }
    out->emplace_back(autofill::AutocompleteKey(name, value),
                      base::Time::FromTimeT(statement.ColumnInt64(2)),
                      base::Time::FromTimeT(statement.ColumnInt64(3)));
  }
  return statement.Succeeded() ? ItemResult::kOk : ItemResult::kFailed;
}

base::FilePath CopyDatabase(const base::FilePath& profile_dir,
                            const base::FilePath::StringType& db_name,
                            const base::FilePath& temp_dir) {
  // Open the source for reading only, sharing read, write and delete with
  // the browser that has it open (base::File shares read and write unless
  // told otherwise), and copy it byte by byte. The source is never written.
  auto copy_one = [&](const base::FilePath::StringType& name) {
    base::File in(profile_dir.Append(name),
                  base::File::FLAG_OPEN | base::File::FLAG_READ |
                      base::File::FLAG_WIN_SHARE_DELETE);
    if (!in.IsValid()) {
      return false;
    }
    base::File out(temp_dir.Append(name),
                   base::File::FLAG_CREATE_ALWAYS | base::File::FLAG_WRITE);
    return out.IsValid() && base::CopyFileContents(in, out);
  };
  if (!copy_one(db_name)) {
    return base::FilePath();
  }
  // Journals hold changes not yet merged into the main file; SQLite applies
  // them to the copy when it opens it. Missing journals are normal.
  for (const base::FilePath::CharType* suffix :
       {FILE_PATH_LITERAL("-journal"), FILE_PATH_LITERAL("-wal")}) {
    const base::FilePath::StringType journal = db_name + suffix;
    if (base::PathExists(profile_dir.Append(journal))) {
      copy_one(journal);
    }
  }
  return temp_dir.Append(db_name);
}

}  // namespace internal

}  // namespace orbverse::importer
