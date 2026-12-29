// Copyright (c) 2026 The ORBVERSE Project. All rights reserved.
// Proprietary and confidential. Use, copying or distribution requires
// written permission. See the LICENSE file.

#ifndef CHROME_BROWSER_ORBVERSE_SECURITY_PASSWORDS_PWNED_PASSWORDS_LEAK_CHECK_SERVICE_H_
#define CHROME_BROWSER_ORBVERSE_SECURITY_PASSWORDS_PWNED_PASSWORDS_LEAK_CHECK_SERVICE_H_

#include <map>
#include <memory>
#include <string>
#include <vector>

#include "base/containers/circular_deque.h"
#include "base/memory/raw_ptr.h"
#include "base/memory/scoped_refptr.h"
#include "base/memory/weak_ptr.h"
#include "base/observer_list.h"
#include "components/password_manager/core/browser/leak_detection/bulk_leak_check.h"
#include "components/password_manager/core/browser/leak_detection/bulk_leak_check_service_interface.h"

class PrefService;

namespace network {
class SharedURLLoaderFactory;
class SimpleURLLoader;
}  // namespace network

namespace orbverse::passwords {

// Breach ("leak") check of saved passwords with Have I Been Pwned's Pwned
// Passwords range API and k-anonymity (docs/SECURITY-SPEED-PLAN.md §13.3):
// only the first 5 hex characters of the SHA-1 of a password leave the device;
// the comparison with the returned suffixes is done locally. No account, no
// API key, no cookies; requests ask for padded responses (Add-Padding) so the
// response size does not reveal the result.
//
// Replaces Chromium's Google-account-based BulkLeakCheckService (unusable in
// ungoogled-chromium) behind the same interface, so Settings > Passwords >
// Checkup and Safety Hub work unchanged. Usernames are never sent.
//
// Breach data: Have I Been Pwned (haveibeenpwned.com), CC BY 4.0 [U: verify
// terms, docs/SECURITY-SPEED-PLAN.md §23 L3].
class PwnedPasswordsLeakCheckService
    : public password_manager::BulkLeakCheckServiceInterface {
 public:
  // The range endpoint; `prefix` (5 upper-case hex chars) is appended.
  static constexpr char kRangeUrl[] = "https://api.pwnedpasswords.com/range/";

  // `prefs` (optional, the profile's) carries the Settings switch
  // orbverse.security.breach_check_enabled; when it is off, checks end at
  // once with State::kServiceError and nothing is sent.
  explicit PwnedPasswordsLeakCheckService(
      scoped_refptr<network::SharedURLLoaderFactory> url_loader_factory,
      PrefService* prefs = nullptr);
  ~PwnedPasswordsLeakCheckService() override;

  // password_manager::BulkLeakCheckServiceInterface:
  void CheckUsernamePasswordPairs(
      password_manager::LeakDetectionInitiator initiator,
      std::vector<password_manager::LeakCheckCredential> credentials) override;
  void Cancel() override;
  size_t GetPendingChecksCount() const override;
  State GetState() const override;
  void AddObserver(Observer* obs) override;
  void RemoveObserver(Observer* obs) override;

  // KeyedService:
  void Shutdown() override;

  // Exposed for tests: upper-case hex SHA-1 of the UTF-8 password.
  static std::string HashPassword(const std::u16string& password);
  // Exposed for tests: true if `range_body` (lines "SUFFIX:COUNT") lists
  // `suffix` (35 hex chars) with a count > 0 (padding lines have count 0).
  static bool RangeContainsSuffix(const std::string& range_body,
                                  const std::string& suffix);

 private:
  void SetState(State state);
  void ProcessNext();
  void OnRangeDownloaded(std::string prefix,
                         std::optional<std::string> response_body);
  void FinishFront(bool leaked);

  scoped_refptr<network::SharedURLLoaderFactory> url_loader_factory_;
  const raw_ptr<PrefService> prefs_;
  base::circular_deque<password_manager::LeakCheckCredential> queue_;
  // Hash of the credential at the front of the queue.
  std::string current_hash_;
  std::unique_ptr<network::SimpleURLLoader> loader_;
  // Range responses already fetched in this run (prefix -> body), so
  // passwords that share a prefix cost one request.
  std::map<std::string, std::string> range_cache_;
  State state_ = State::kIdle;
  base::ObserverList<Observer> observers_;
  base::WeakPtrFactory<PwnedPasswordsLeakCheckService> weak_ptr_factory_{this};
};

}  // namespace orbverse::passwords

#endif  // CHROME_BROWSER_ORBVERSE_SECURITY_PASSWORDS_PWNED_PASSWORDS_LEAK_CHECK_SERVICE_H_
