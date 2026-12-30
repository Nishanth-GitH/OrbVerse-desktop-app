// Copyright 2026 The Orbverse Project. All rights reserved.
// Use of this source code is governed by a BSD-style license that can be
// found in the LICENSE file.

#ifndef CHROME_BROWSER_ORBVERSE_ADBLOCK_ADBLOCK_LIST_UPDATER_H_
#define CHROME_BROWSER_ORBVERSE_ADBLOCK_ADBLOCK_LIST_UPDATER_H_

#include <map>
#include <memory>
#include <optional>
#include <string>
#include <vector>

#include "base/files/file_path.h"
#include "base/memory/raw_ptr.h"
#include "base/memory/scoped_refptr.h"
#include "base/memory/weak_ptr.h"
#include "base/sequence_checker.h"
#include "base/time/time.h"
#include "base/timer/timer.h"

class PrefService;

namespace network {
class SharedURLLoaderFactory;
class SimpleURLLoader;
}  // namespace network

namespace orbverse_adblock {

class AdblockService;

// Downloads filter lists straight from their publishers over HTTPS, with no
// Orbverse server and no cookies (docs/ADBLOCK-PLAN.md 3.3):
//  * each list's `! Expires:` clamped per catalog entry, +-15 % jitter;
//  * conditional requests (ETag / Last-Modified), 304 only refreshes time;
//  * sanity checks before a download replaces the stored copy;
//  * back-off 15 min .. 6 h after failures, then the mirror URL;
//  * at most 3 downloads at a time, checked every 30 min and 60 s after
//    start;
//  * the scriptlet/redirect resources from the Orbverse companion repo are
//    only stored if their Ed25519 signature verifies (3.4).
// UI thread only.
class AdblockListUpdater {
 public:
  AdblockListUpdater(
      AdblockService* service,
      PrefService* local_state,
      scoped_refptr<network::SharedURLLoaderFactory> url_loader_factory,
      base::FilePath dir);
  AdblockListUpdater(const AdblockListUpdater&) = delete;
  AdblockListUpdater& operator=(const AdblockListUpdater&) = delete;
  ~AdblockListUpdater();

  void Start();
  // `force`: ignore schedules and back-off ("Update now").
  void UpdateNow(bool force);

  // File names (under lists/) of the user-added lists, in pref order.
  std::vector<std::string> CustomListFiles() const;

  // File name for a user-added list URL.
  static std::string CustomListFileName(const std::string& url);

 private:
  struct Job;

  void OnTimer();
  // `security_only`: only the safety lists (the ad blocker is off).
  void QueueDueJobs(bool force, bool security_only);
  void StartNextJobs();
  void OnDownloaded(std::unique_ptr<Job> job,
                    std::optional<std::string> body);
  void OnStored(std::string state_key,
                bool custom,
                bool is_resources,
                std::string etag,
                std::string last_modified,
                std::optional<std::string> error,
                int rule_lines,
                int expires_hours);
  void MarkFailure(const std::string& state_key, const std::string& error);
  void MarkNotModified(const std::string& state_key);
  bool AutoUpdateEnabled() const;
  // True if an enabled catalog list or the resources were never downloaded.
  bool HasNeverFetched() const;

  SEQUENCE_CHECKER(sequence_checker_);

  const raw_ptr<AdblockService> service_;
  const raw_ptr<PrefService> local_state_;
  scoped_refptr<network::SharedURLLoaderFactory> url_loader_factory_;
  const base::FilePath dir_;

  base::RepeatingTimer timer_;
  base::OneShotTimer first_check_;
  std::vector<std::unique_ptr<Job>> queue_;
  std::map<std::string, std::unique_ptr<network::SimpleURLLoader>> in_flight_;

  base::WeakPtrFactory<AdblockListUpdater> weak_factory_{this};
};

}  // namespace orbverse_adblock

#endif  // CHROME_BROWSER_ORBVERSE_ADBLOCK_ADBLOCK_LIST_UPDATER_H_
