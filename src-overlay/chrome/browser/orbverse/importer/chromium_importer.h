// Copyright (c) 2026 The ORBVERSE Project. All rights reserved.
// Proprietary and confidential. Use, copying or distribution requires
// written permission. See the LICENSE file.

#ifndef CHROME_BROWSER_ORBVERSE_IMPORTER_CHROMIUM_IMPORTER_H_
#define CHROME_BROWSER_ORBVERSE_IMPORTER_CHROMIUM_IMPORTER_H_

#include <stddef.h>
#include <stdint.h>

#include <string>
#include <string_view>
#include <utility>
#include <vector>

#include "base/files/file_path.h"
#include "components/autofill/core/browser/webdata/autocomplete/autocomplete_entry.h"
#include "components/history/core/browser/url_row.h"
#include "components/password_manager/core/browser/password_form.h"
#include "components/user_data_importer/common/imported_bookmark_entry.h"

// Reads Google Chrome and Microsoft Edge (Chromium) profiles for the Welcome
// page's "Bring your stuff" step (docs/ONBOARDING-PLAN.md). Upstream's
// importer only knows Firefox, IE and legacy (EdgeHTML) Edge.
//
// Safety rules, kept by every function here:
//  - Read-only on the other browser: its files are never opened for writing.
//    SQLite databases (History, Login Data, Web Data) are copied to a private
//    temporary folder first, because the other browser keeps them open while
//    it runs, and only the copy is opened. The copy is deleted afterwards.
//  - No network.
//  - Missing, locked or malformed files end that one item (kLocked or
//    kFailed); they never crash and never stop the other items.
//  - Blocking: call only on a sequence that may block (base::MayBlock()),
//    never on the UI thread.
//
// Passwords: Chrome and Edge encrypt saved passwords with AES-256-GCM. "v10"
// values use a key stored in Local State and protected with DPAPI for the
// same Windows user, so they can be read without elevation. "v20" values
// (Chrome's App-Bound Encryption, Chrome 127+ for cookies and, depending on
// version and rollout, also passwords) can only be decrypted by the browser's
// own elevated service, so they are counted as locked and the page offers the
// export-as-file route instead (kNeedsPasswordExport). Which form a profile
// uses is decided per value at run time.
namespace orbverse::importer {

enum class ChromiumBrowser {
  kChrome,
  kEdge,
};

// "Chrome" or "Edge" (product names, not translated).
std::string GetChromiumBrowserName(ChromiumBrowser browser);

// One profile of an installed Chromium-based browser.
struct ChromiumSourceProfile {
  ChromiumSourceProfile();
  ChromiumSourceProfile(const ChromiumSourceProfile&);
  ChromiumSourceProfile& operator=(const ChromiumSourceProfile&);
  ~ChromiumSourceProfile();

  ChromiumBrowser browser = ChromiumBrowser::kChrome;
  // Display name from Local State (profile.info_cache), UTF-8.
  std::string profile_name;
  // "User Data" (holds Local State).
  base::FilePath user_data_dir;
  // "User Data/Default", "User Data/Profile 1", ...
  base::FilePath profile_dir;
  // Bitmask of user_data_importer::ImportItem: FAVORITES, HISTORY, PASSWORDS
  // (Windows only), AUTOFILL_FORM_DATA, for the files that exist.
  uint16_t items = 0;
};

// The "User Data" folders of Chrome and Edge for this user, in that order.
// Folders that don't exist are left out. Blocking.
std::vector<std::pair<ChromiumBrowser, base::FilePath>>
GetChromiumUserDataDirs();

// Profiles in one "User Data" folder, the last used one first. Blocking.
std::vector<ChromiumSourceProfile> DetectProfilesInUserDataDir(
    ChromiumBrowser browser,
    const base::FilePath& user_data_dir);

// All Chrome and Edge profiles found for this user. Blocking.
std::vector<ChromiumSourceProfile> DetectChromiumProfiles();

enum class ItemResult {
  kOk,
  // The file couldn't be copied: the browser holds it. "Close Chrome to
  // import" with Retry.
  kLocked,
  // Missing, empty, malformed or unreadable.
  kFailed,
  // Passwords only: some or all are encrypted with App-Bound Encryption
  // (or the key couldn't be unwrapped). The readable ones are in
  // `passwords`; the page offers the export-as-file route for the rest.
  kNeedsPasswordExport,
};

// What one item read produced. Move-only; can be large (history is capped at
// kMaxHistoryRows, autofill at kMaxAutofillEntries).
struct ChromiumImportData {
  ChromiumImportData();
  ChromiumImportData(ChromiumImportData&&);
  ChromiumImportData& operator=(ChromiumImportData&&);
  ChromiumImportData(const ChromiumImportData&) = delete;
  ChromiumImportData& operator=(const ChromiumImportData&) = delete;
  ~ChromiumImportData();

  ItemResult result = ItemResult::kFailed;
  std::vector<user_data_importer::ImportedBookmarkEntry> bookmarks;
  history::URLRows history;
  std::vector<password_manager::PasswordForm> passwords;
  // Passwords that could not be decrypted (App-Bound Encryption).
  size_t locked_passwords = 0;
  std::vector<autofill::AutocompleteEntry> autofill;
};

inline constexpr size_t kMaxHistoryRows = 20000;
inline constexpr size_t kMaxAutofillEntries = 10000;

// Reads one item (exactly one user_data_importer::ImportItem bit) from
// `profile`. Blocking.
ChromiumImportData ReadChromiumItem(const ChromiumSourceProfile& profile,
                                    uint16_t item);

// Exposed for tests.
namespace internal {

// Parses a Chromium "Bookmarks" JSON file. Bookmarks bar entries get
// in_toolbar and the bar's name as path[0]; "Other bookmarks" are listed with
// their sub-folders only; mobile ("synced") bookmarks under a folder with the
// root's name. Empty folders are kept as folder entries. Returns false if the
// file isn't a Chromium bookmarks file.
bool ParseBookmarksJson(
    std::string_view json,
    std::vector<user_data_importer::ImportedBookmarkEntry>* out);

// Reads the `urls` table of a (copied) History database.
ItemResult ReadHistoryDatabase(const base::FilePath& db_path,
                               history::URLRows* out);

// Reads the `autofill` table of a (copied) Web Data database.
ItemResult ReadAutofillDatabase(const base::FilePath& db_path,
                                std::vector<autofill::AutocompleteEntry>* out);

// Copies `db_name` and its -journal / -wal files from `profile_dir` into
// `temp_dir`. Returns the copy's path, or an empty path if the main file
// couldn't be copied.
base::FilePath CopyDatabase(const base::FilePath& profile_dir,
                            const base::FilePath::StringType& db_name,
                            const base::FilePath& temp_dir);

}  // namespace internal

}  // namespace orbverse::importer

#endif  // CHROME_BROWSER_ORBVERSE_IMPORTER_CHROMIUM_IMPORTER_H_
