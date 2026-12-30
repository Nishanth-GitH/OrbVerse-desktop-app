// Copyright (c) 2026 The ORBVERSE Project. All rights reserved.
// Proprietary and confidential. Use, copying or distribution requires
// written permission. See the LICENSE file.

#ifndef CHROME_BROWSER_UI_WEBUI_ORBVERSE_WELCOME_WELCOME_IMPORT_H_
#define CHROME_BROWSER_UI_WEBUI_ORBVERSE_WELCOME_WELCOME_IMPORT_H_

#include <stdint.h>

#include <memory>
#include <optional>
#include <string>
#include <vector>

#include "base/functional/callback.h"
#include "base/memory/raw_ptr.h"
#include "base/memory/scoped_refptr.h"
#include "base/memory/weak_ptr.h"
#include "base/scoped_observation.h"
#include "chrome/browser/importer/importer_progress_observer.h"
#include "chrome/browser/orbverse/importer/chromium_importer.h"
#include "chrome/browser/profiles/profile_observer.h"
#include "chrome/browser/ui/webui/orbverse/welcome/welcome.mojom.h"
#include "components/user_data_importer/common/importer_data_types.h"

class ExternalProcessImporterHost;
class ImporterList;
class Profile;

namespace orbverse::welcome {

class CountingProfileWriter;

// A browser profile the Welcome page can import from.
struct ImportSourceInfo {
  enum class Kind {
    kChromium,  // Chrome or Edge: Orbverse's own reader.
    kFirefox,   // Chromium's importer, in its utility process.
  };

  ImportSourceInfo();
  ImportSourceInfo(const ImportSourceInfo&);
  ImportSourceInfo& operator=(const ImportSourceInfo&);
  ~ImportSourceInfo();

  Kind kind = Kind::kChromium;
  std::string browser_name;
  std::string profile_name;
  // Bitmask of user_data_importer::ImportItem, limited to the four the page
  // offers.
  uint16_t items = 0;
  orbverse::importer::ChromiumSourceProfile chromium;
  user_data_importer::SourceProfile firefox;
};

// Finds Chrome, Edge (thread pool) and Firefox (ImporterList) profiles. The
// current default browser comes first, then Chrome, Edge, Firefox. Lives on
// the UI thread; dropping it cancels the answer.
class ImportSourceDetector {
 public:
  using Callback = base::OnceCallback<void(std::vector<ImportSourceInfo>)>;

  ImportSourceDetector();
  ImportSourceDetector(const ImportSourceDetector&) = delete;
  ImportSourceDetector& operator=(const ImportSourceDetector&) = delete;
  ~ImportSourceDetector();

  void Detect(const std::string& locale, Callback callback);

 private:
  struct ChromiumResult;

  void OnChromiumDetected(ChromiumResult result);
  void OnFirefoxDetected();
  void MaybeFinish();

  Callback callback_;
  std::unique_ptr<ImporterList> importer_list_;
  std::optional<std::vector<ImportSourceInfo>> chromium_sources_;
  // "Chrome", "Edge", "Firefox" or empty: the system default browser.
  std::string default_browser_;
  bool firefox_done_ = false;
  base::WeakPtrFactory<ImportSourceDetector> weak_ptr_factory_{this};
};

// Copies the chosen items of one source into the profile. Firefox goes
// through ExternalProcessImporterHost (utility process); Chrome and Edge are
// read on the thread pool one item at a time and written on the UI thread.
// Both write through ProfileWriter, so the result is the same as Settings,
// Import. Reports progress after every change.
//
// The Welcome handler owns the job. If the page goes away while the job runs
// (Continue and then Start browsing, or the tab is closed), Detach() hands it
// over to itself: it finishes in the background and deletes itself.
class ImportJob : public ::importer::ImporterProgressObserver,
                  public ProfileObserver {
 public:
  using ProgressCallback =
      base::RepeatingCallback<void(mojom::ImportProgressPtr)>;

  ImportJob(Profile* profile,
            int32_t source_id,
            const ImportSourceInfo& source,
            uint16_t items,
            ProgressCallback progress_callback);
  ImportJob(const ImportJob&) = delete;
  ImportJob& operator=(const ImportJob&) = delete;
  ~ImportJob() override;

  void Start();
  bool finished() const { return finished_; }

  // No more progress reports; the job deletes itself once it has finished
  // (at once if it already has).
  static void Detach(std::unique_ptr<ImportJob> job);

 private:
  struct Item {
    user_data_importer::ImportItem item;
    mojom::ImportItemState state = mojom::ImportItemState::kWaiting;
    size_t count = 0;
  };

  // ::importer::ImporterProgressObserver (Firefox):
  void ImportStarted() override;
  void ImportItemStarted(user_data_importer::ImportItem item) override;
  void ImportItemEnded(user_data_importer::ImportItem item) override;
  void ImportEnded() override;

  // ProfileObserver:
  void OnProfileWillBeDestroyed(Profile* profile) override;

  // Chrome and Edge.
  void ReadNextChromiumItem();
  void OnChromiumItemRead(user_data_importer::ImportItem item,
                          orbverse::importer::ChromiumImportData data);
  void WriteChromiumItem(user_data_importer::ImportItem item,
                         orbverse::importer::ChromiumImportData data,
                         int attempts_left);

  Item* FindItem(user_data_importer::ImportItem item);
  size_t CountFor(user_data_importer::ImportItem item) const;
  void Finish();
  void Report();

  raw_ptr<Profile> profile_;
  const int32_t source_id_;
  const ImportSourceInfo source_;
  std::vector<Item> items_;
  ProgressCallback progress_callback_;
  scoped_refptr<CountingProfileWriter> writer_;
  // Firefox: owned by itself, deletes itself after ImportEnded().
  raw_ptr<ExternalProcessImporterHost> firefox_host_ = nullptr;
  bool firefox_started_ = false;
  bool finished_ = false;
  bool detached_ = false;
  base::ScopedObservation<Profile, ProfileObserver> profile_observation_{this};
  base::WeakPtrFactory<ImportJob> weak_ptr_factory_{this};
};

// Maps between the page's items and user_data_importer::ImportItem bits.
uint16_t ToImportItemBits(const std::vector<mojom::ImportItem>& items);
std::vector<mojom::ImportItem> FromImportItemBits(uint16_t bits);

}  // namespace orbverse::welcome

#endif  // CHROME_BROWSER_UI_WEBUI_ORBVERSE_WELCOME_WELCOME_IMPORT_H_
