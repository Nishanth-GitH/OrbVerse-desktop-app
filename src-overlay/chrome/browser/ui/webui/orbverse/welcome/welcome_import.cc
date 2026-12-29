// Copyright (c) 2026 The ORBVERSE Project. All rights reserved.
// Proprietary and confidential. Use, copying or distribution requires
// written permission. See the LICENSE file.

#include "chrome/browser/ui/webui/orbverse/welcome/welcome_import.h"

#include <algorithm>
#include <string>
#include <utility>
#include <vector>

#include "base/functional/bind.h"
#include "base/location.h"
#include "base/strings/utf_string_conversions.h"
#include "base/task/sequenced_task_runner.h"
#include "base/task/task_traits.h"
#include "base/task/thread_pool.h"
#include "base/time/time.h"
#include "build/build_config.h"
#include "chrome/browser/importer/external_process_importer_host.h"
#include "chrome/browser/importer/importer_list.h"
#include "chrome/browser/importer/profile_writer.h"
#include "chrome/browser/profiles/profile.h"
#include "chrome/browser/shell_integration.h"
#include "chrome/grit/generated_resources.h"
#include "components/autofill/core/browser/webdata/autocomplete/autocomplete_entry.h"
#include "components/history/core/browser/history_types.h"
#include "components/password_manager/core/browser/password_form.h"
#include "components/user_data_importer/common/imported_bookmark_entry.h"
#include "ui/base/l10n/l10n_util.h"

#if BUILDFLAG(IS_WIN)
#include <windows.h>

#include "base/win/registry.h"
#endif

namespace orbverse::welcome {

// ProfileWriter that counts what it wrote, for the "412 bookmarks" lines.
// Upstream's writer doesn't report counts. Used on the UI thread only (the
// Firefox bridge calls it there too).
class CountingProfileWriter : public ProfileWriter {
 public:
  explicit CountingProfileWriter(Profile* profile) : ProfileWriter(profile) {}
  CountingProfileWriter(const CountingProfileWriter&) = delete;
  CountingProfileWriter& operator=(const CountingProfileWriter&) = delete;

  void AddPasswordForm(const password_manager::PasswordForm& form) override {
    ProfileWriter::AddPasswordForm(form);
    ++passwords_;
  }

  void AddHistoryPage(const history::URLRows& page,
                      history::VisitSource visit_source) override {
    ProfileWriter::AddHistoryPage(page, visit_source);
    history_ += page.size();
  }

  void AddBookmarks(
      const std::vector<user_data_importer::ImportedBookmarkEntry>& bookmarks,
      const std::u16string& top_level_folder_name) override {
    ProfileWriter::AddBookmarks(bookmarks, top_level_folder_name);
    bookmarks_ += static_cast<size_t>(std::ranges::count_if(
        bookmarks, [](const user_data_importer::ImportedBookmarkEntry& entry) {
          return !entry.is_folder && entry.url.is_valid();
        }));
  }

  void AddAutocompleteFormDataEntries(
      const std::vector<autofill::AutocompleteEntry>& entries) override {
    ProfileWriter::AddAutocompleteFormDataEntries(entries);
    autofill_ += entries.size();
  }

  size_t bookmarks() const { return bookmarks_; }
  size_t passwords() const { return passwords_; }
  size_t history() const { return history_; }
  size_t autofill() const { return autofill_; }

 protected:
  ~CountingProfileWriter() override = default;

 private:
  size_t bookmarks_ = 0;
  size_t passwords_ = 0;
  size_t history_ = 0;
  size_t autofill_ = 0;
};

namespace {

constexpr char kChromeName[] = "Chrome";
constexpr char kEdgeName[] = "Edge";
constexpr char kFirefoxName[] = "Firefox";

// The four items the page offers, in the page's order.
constexpr uint16_t kOfferedItems =
    user_data_importer::FAVORITES | user_data_importer::PASSWORDS |
    user_data_importer::HISTORY | user_data_importer::AUTOFILL_FORM_DATA;

constexpr user_data_importer::ImportItem kItemOrder[] = {
    user_data_importer::FAVORITES,
    user_data_importer::PASSWORDS,
    user_data_importer::HISTORY,
    user_data_importer::AUTOFILL_FORM_DATA,
};

mojom::ImportItem ToMojo(user_data_importer::ImportItem item) {
  switch (item) {
    case user_data_importer::PASSWORDS:
      return mojom::ImportItem::kPasswords;
    case user_data_importer::HISTORY:
      return mojom::ImportItem::kHistory;
    case user_data_importer::AUTOFILL_FORM_DATA:
      return mojom::ImportItem::kAutofill;
    default:
      return mojom::ImportItem::kBookmarks;
  }
}

int CountMessageFor(user_data_importer::ImportItem item) {
  switch (item) {
    case user_data_importer::PASSWORDS:
      return IDS_ORB_ONBOARD_IMPORT_COUNT_PASSWORDS;
    case user_data_importer::HISTORY:
      return IDS_ORB_ONBOARD_IMPORT_COUNT_PAGES;
    case user_data_importer::AUTOFILL_FORM_DATA:
      return IDS_ORB_ONBOARD_IMPORT_COUNT_AUTOFILL;
    default:
      return IDS_ORB_ONBOARD_IMPORT_COUNT_BOOKMARKS;
  }
}

// The system default browser, from Windows' own per-user choice.
std::string DetectDefaultBrowserName() {
#if BUILDFLAG(IS_WIN)
  base::win::RegKey key(HKEY_CURRENT_USER,
                        L"Software\\Microsoft\\Windows\\Shell\\Associations\\"
                        L"UrlAssociations\\http\\UserChoice",
                        KEY_QUERY_VALUE);
  std::wstring prog_id;
  if (!key.Valid() || key.ReadValue(L"ProgId", &prog_id) != ERROR_SUCCESS) {
    return std::string();
  }
  if (prog_id == L"ChromeHTML") {
    return kChromeName;
  }
  if (prog_id == L"MSEdgeHTM") {
    return kEdgeName;
  }
  if (prog_id.starts_with(L"FirefoxURL")) {
    return kFirefoxName;
  }
#endif
  return std::string();
}

int BrowserRank(const std::string& name, const std::string& default_name) {
  if (!default_name.empty() && name == default_name) {
    return 0;
  }
  if (name == kChromeName) {
    return 1;
  }
  if (name == kEdgeName) {
    return 2;
  }
  return 3;
}

}  // namespace

uint16_t ToImportItemBits(const std::vector<mojom::ImportItem>& items) {
  uint16_t bits = 0;
  for (mojom::ImportItem item : items) {
    switch (item) {
      case mojom::ImportItem::kBookmarks:
        bits |= user_data_importer::FAVORITES;
        break;
      case mojom::ImportItem::kPasswords:
        bits |= user_data_importer::PASSWORDS;
        break;
      case mojom::ImportItem::kHistory:
        bits |= user_data_importer::HISTORY;
        break;
      case mojom::ImportItem::kAutofill:
        bits |= user_data_importer::AUTOFILL_FORM_DATA;
        break;
    }
  }
  return bits;
}

std::vector<mojom::ImportItem> FromImportItemBits(uint16_t bits) {
  std::vector<mojom::ImportItem> items;
  for (user_data_importer::ImportItem item : kItemOrder) {
    if (bits & item) {
      items.push_back(ToMojo(item));
    }
  }
  return items;
}

// ImportSourceInfo -----------------------------------------------------------

ImportSourceInfo::ImportSourceInfo() = default;
ImportSourceInfo::ImportSourceInfo(const ImportSourceInfo&) = default;
ImportSourceInfo& ImportSourceInfo::operator=(const ImportSourceInfo&) =
    default;
ImportSourceInfo::~ImportSourceInfo() = default;

// ImportSourceDetector -------------------------------------------------------

struct ImportSourceDetector::ChromiumResult {
  std::vector<orbverse::importer::ChromiumSourceProfile> profiles;
  std::string default_browser;
};

ImportSourceDetector::ImportSourceDetector() = default;
ImportSourceDetector::~ImportSourceDetector() = default;

void ImportSourceDetector::Detect(const std::string& locale,
                                  Callback callback) {
  callback_ = std::move(callback);
  base::ThreadPool::PostTaskAndReplyWithResult(
      FROM_HERE,
      {base::MayBlock(), base::TaskPriority::USER_VISIBLE,
       base::TaskShutdownBehavior::SKIP_ON_SHUTDOWN},
      base::BindOnce([] {
        ChromiumResult result;
        result.profiles = orbverse::importer::DetectChromiumProfiles();
        result.default_browser = DetectDefaultBrowserName();
        if (result.default_browser.empty() &&
            shell_integration::IsFirefoxDefaultBrowser()) {
          result.default_browser = kFirefoxName;
        }
        return result;
      }),
      base::BindOnce(&ImportSourceDetector::OnChromiumDetected,
                     weak_ptr_factory_.GetWeakPtr()));
  // Firefox (and on Windows also IE and legacy Edge, which are left out):
  // Chromium's own detection, as Settings, Import uses.
  importer_list_ = std::make_unique<ImporterList>();
  importer_list_->DetectSourceProfiles(
      locale, /*include_interactive_profiles=*/false,
      base::BindOnce(&ImportSourceDetector::OnFirefoxDetected,
                     weak_ptr_factory_.GetWeakPtr()));
}

void ImportSourceDetector::OnChromiumDetected(ChromiumResult result) {
  default_browser_ = std::move(result.default_browser);
  std::vector<ImportSourceInfo> sources;
  for (orbverse::importer::ChromiumSourceProfile& profile : result.profiles) {
    ImportSourceInfo source;
    source.kind = ImportSourceInfo::Kind::kChromium;
    source.browser_name =
        orbverse::importer::GetChromiumBrowserName(profile.browser);
    source.profile_name = profile.profile_name;
    source.items = profile.items & kOfferedItems;
    source.chromium = std::move(profile);
    sources.push_back(std::move(source));
  }
  chromium_sources_ = std::move(sources);
  MaybeFinish();
}

void ImportSourceDetector::OnFirefoxDetected() {
  firefox_done_ = true;
  MaybeFinish();
}

void ImportSourceDetector::MaybeFinish() {
  if (!chromium_sources_ || !firefox_done_ || !callback_) {
    return;
  }
  std::vector<ImportSourceInfo> sources = std::move(*chromium_sources_);
  for (size_t i = 0; i < importer_list_->count(); ++i) {
    const user_data_importer::SourceProfile& profile =
        importer_list_->GetSourceProfileAt(i);
    if (profile.importer_type != user_data_importer::TYPE_FIREFOX) {
      continue;
    }
    ImportSourceInfo source;
    source.kind = ImportSourceInfo::Kind::kFirefox;
    source.browser_name = kFirefoxName;
    source.profile_name = base::UTF16ToUTF8(profile.profile);
    source.items = profile.services_supported & kOfferedItems;
    source.firefox = profile;
    if (source.items) {
      sources.push_back(std::move(source));
    }
  }
  // The default browser first, then Chrome, Edge, Firefox; profiles of one
  // browser keep their order (last used first).
  std::ranges::stable_sort(
      sources, [this](const ImportSourceInfo& a, const ImportSourceInfo& b) {
        return BrowserRank(a.browser_name, default_browser_) <
               BrowserRank(b.browser_name, default_browser_);
      });
  std::move(callback_).Run(std::move(sources));
}

// ImportJob ------------------------------------------------------------------

ImportJob::ImportJob(Profile* profile,
                     int32_t source_id,
                     const ImportSourceInfo& source,
                     uint16_t items,
                     ProgressCallback progress_callback)
    : profile_(profile),
      source_id_(source_id),
      source_(source),
      progress_callback_(std::move(progress_callback)),
      writer_(base::MakeRefCounted<CountingProfileWriter>(profile)) {
  for (user_data_importer::ImportItem item : kItemOrder) {
    if (items & source.items & item) {
      items_.push_back({item});
    }
  }
  profile_observation_.Observe(profile);
}

ImportJob::~ImportJob() {
  if (firefox_host_) {
    firefox_host_->set_observer(nullptr);
    firefox_host_ = nullptr;
  }
}

// static
void ImportJob::Detach(std::unique_ptr<ImportJob> job) {
  if (!job || job->finished_) {
    return;  // Deleted here.
  }
  job->detached_ = true;
  job->progress_callback_.Reset();
  job.release();  // Deletes itself in Finish().
}

void ImportJob::Start() {
  if (items_.empty()) {
    Finish();
    return;
  }
  if (source_.kind == ImportSourceInfo::Kind::kFirefox) {
    uint16_t bits = 0;
    for (const Item& item : items_) {
      bits |= item.item;
    }
    for (Item& item : items_) {
      item.state = mojom::ImportItemState::kWaiting;
    }
    Report();
    // Headless: if Firefox is open (its profile is locked) the host gives up
    // at once instead of showing upstream's lock dialog, and ImportEnded()
    // marks the items "Close Firefox to import" with Retry. That can happen
    // inside StartImportSettings(), so nothing here may run after it.
    firefox_host_ = new ExternalProcessImporterHost();
    firefox_host_->set_headless();
    firefox_host_->set_observer(this);
    firefox_host_->StartImportSettings(source_.firefox, profile_, bits,
                                       writer_.get());
    return;
  }
  ReadNextChromiumItem();
}

void ImportJob::ImportStarted() {
  firefox_started_ = true;
}

void ImportJob::ImportItemStarted(user_data_importer::ImportItem item) {
  if (Item* entry = FindItem(item)) {
    entry->state = mojom::ImportItemState::kRunning;
    Report();
  }
}

void ImportJob::ImportItemEnded(user_data_importer::ImportItem item) {
  if (Item* entry = FindItem(item)) {
    entry->state = mojom::ImportItemState::kDone;
    entry->count = CountFor(item);
    Report();
  }
}

void ImportJob::ImportEnded() {
  // The host deletes itself right after this.
  firefox_host_ = nullptr;
  for (Item& item : items_) {
    if (item.state == mojom::ImportItemState::kDone) {
      continue;
    }
    item.state = firefox_started_ ? mojom::ImportItemState::kFailed
                                  : mojom::ImportItemState::kSourceLocked;
  }
  // Not synchronously: this can run inside StartImportSettings().
  base::SequencedTaskRunner::GetCurrentDefault()->PostTask(
      FROM_HERE,
      base::BindOnce(&ImportJob::Finish, weak_ptr_factory_.GetWeakPtr()));
}

void ImportJob::OnProfileWillBeDestroyed(Profile* profile) {
  profile_observation_.Reset();
  if (firefox_host_) {
    // Cancel() deletes the host; drop our pointer first.
    ExternalProcessImporterHost* host = firefox_host_.get();
    firefox_host_ = nullptr;
    host->set_observer(nullptr);
    host->Cancel();
  }
  weak_ptr_factory_.InvalidateWeakPtrs();
  for (Item& item : items_) {
    if (item.state != mojom::ImportItemState::kDone) {
      item.state = mojom::ImportItemState::kFailed;
    }
  }
  profile_ = nullptr;
  writer_ = nullptr;
  Finish();
}

void ImportJob::ReadNextChromiumItem() {
  auto next =
      std::ranges::find(items_, mojom::ImportItemState::kWaiting, &Item::state);
  if (next == items_.end()) {
    Finish();
    return;
  }
  next->state = mojom::ImportItemState::kRunning;
  Report();
  const user_data_importer::ImportItem item = next->item;
  base::ThreadPool::PostTaskAndReplyWithResult(
      FROM_HERE,
      {base::MayBlock(), base::TaskPriority::USER_VISIBLE,
       base::TaskShutdownBehavior::SKIP_ON_SHUTDOWN},
      base::BindOnce(&orbverse::importer::ReadChromiumItem, source_.chromium,
                     static_cast<uint16_t>(item)),
      base::BindOnce(&ImportJob::OnChromiumItemRead,
                     weak_ptr_factory_.GetWeakPtr(), item));
}

void ImportJob::OnChromiumItemRead(
    user_data_importer::ImportItem item,
    orbverse::importer::ChromiumImportData data) {
  // The bookmark model loads at startup; give it up to 10 seconds.
  WriteChromiumItem(item, std::move(data), /*attempts_left=*/40);
}

void ImportJob::WriteChromiumItem(user_data_importer::ImportItem item,
                                  orbverse::importer::ChromiumImportData data,
                                  int attempts_left) {
  using orbverse::importer::ItemResult;
  Item* entry = FindItem(item);
  if (!entry || !writer_) {
    return;
  }
  if (item == user_data_importer::FAVORITES && data.result == ItemResult::kOk &&
      !writer_->BookmarkModelIsLoaded()) {
    if (attempts_left > 0) {
      base::SequencedTaskRunner::GetCurrentDefault()->PostDelayedTask(
          FROM_HERE,
          base::BindOnce(&ImportJob::WriteChromiumItem,
                         weak_ptr_factory_.GetWeakPtr(), item, std::move(data),
                         attempts_left - 1),
          base::Milliseconds(250));
      return;
    }
    data.result = ItemResult::kFailed;
  }

  switch (data.result) {
    case ItemResult::kOk:
    case ItemResult::kNeedsPasswordExport:
      switch (item) {
        case user_data_importer::FAVORITES:
          writer_->AddBookmarks(data.bookmarks,
                                l10n_util::GetStringFUTF16(
                                    IDS_ORB_ONBOARD_IMPORT_DONE,
                                    base::UTF8ToUTF16(source_.browser_name)));
          break;
        case user_data_importer::HISTORY:
          // The generic "imported from another browser" source on Windows,
          // as the legacy Edge importer uses.
          writer_->AddHistoryPage(data.history, history::SOURCE_IE_IMPORTED);
          break;
        case user_data_importer::PASSWORDS:
          for (const password_manager::PasswordForm& form : data.passwords) {
            writer_->AddPasswordForm(form);
          }
          break;
        case user_data_importer::AUTOFILL_FORM_DATA:
          writer_->AddAutocompleteFormDataEntries(data.autofill);
          break;
        default:
          break;
      }
      entry->count = CountFor(item);
      entry->state = data.result == ItemResult::kOk
                         ? mojom::ImportItemState::kDone
                         : mojom::ImportItemState::kPasswordsLocked;
      break;
    case ItemResult::kLocked:
      entry->state = mojom::ImportItemState::kSourceLocked;
      break;
    case ItemResult::kFailed:
      entry->state = mojom::ImportItemState::kFailed;
      break;
  }
  ReadNextChromiumItem();
}

ImportJob::Item* ImportJob::FindItem(user_data_importer::ImportItem item) {
  auto it = std::ranges::find(items_, item, &Item::item);
  return it == items_.end() ? nullptr : &*it;
}

size_t ImportJob::CountFor(user_data_importer::ImportItem item) const {
  if (!writer_) {
    return 0;
  }
  switch (item) {
    case user_data_importer::FAVORITES:
      return writer_->bookmarks();
    case user_data_importer::PASSWORDS:
      return writer_->passwords();
    case user_data_importer::HISTORY:
      return writer_->history();
    case user_data_importer::AUTOFILL_FORM_DATA:
      return writer_->autofill();
    default:
      return 0;
  }
}

void ImportJob::Finish() {
  if (finished_) {
    return;
  }
  finished_ = true;
  Report();
  if (detached_) {
    base::SequencedTaskRunner::GetCurrentDefault()->DeleteSoon(FROM_HERE, this);
  }
}

void ImportJob::Report() {
  if (!progress_callback_) {
    return;
  }
  auto progress = mojom::ImportProgress::New();
  progress->source_id = source_id_;
  progress->finished = finished_;
  for (const Item& item : items_) {
    auto entry = mojom::ImportItemProgress::New();
    entry->item = ToMojo(item.item);
    entry->state = item.state;
    if (item.state == mojom::ImportItemState::kDone ||
        (item.state == mojom::ImportItemState::kPasswordsLocked &&
         item.count > 0)) {
      entry->count_label = base::UTF16ToUTF8(l10n_util::GetPluralStringFUTF16(
          CountMessageFor(item.item), static_cast<int>(item.count)));
    }
    progress->items.push_back(std::move(entry));
  }
  progress_callback_.Run(std::move(progress));
}

}  // namespace orbverse::welcome
