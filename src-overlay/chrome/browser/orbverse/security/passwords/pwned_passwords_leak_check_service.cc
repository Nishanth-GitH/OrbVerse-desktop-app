// Copyright (c) 2026 The ORBVERSE Project. All rights reserved.
// Proprietary and confidential. Use, copying or distribution requires
// written permission. See the LICENSE file.

#include "chrome/browser/orbverse/security/passwords/pwned_passwords_leak_check_service.h"

#include <optional>
#include <string_view>
#include <utility>

#include "base/functional/bind.h"
#include "base/location.h"
#include "base/strings/string_number_conversions.h"
#include "base/strings/string_split.h"
#include "base/strings/string_util.h"
#include "base/strings/utf_string_conversions.h"
#include "base/task/sequenced_task_runner.h"
#include "base/time/time.h"
#include "chrome/browser/orbverse/security/orbverse_security_prefs.h"
#include "components/prefs/pref_service.h"
#include "crypto/hash.h"
#include "net/base/load_flags.h"
#include "net/http/http_request_headers.h"
#include "net/traffic_annotation/network_traffic_annotation.h"
#include "services/network/public/cpp/resource_request.h"
#include "services/network/public/cpp/shared_url_loader_factory.h"
#include "services/network/public/cpp/simple_url_loader.h"
#include "services/network/public/mojom/fetch_api.mojom-shared.h"
#include "url/gurl.h"

namespace orbverse::passwords {

namespace {

constexpr size_t kPrefixLength = 5;
// Padded responses are ~800-1000 lines of 40 bytes.
constexpr size_t kMaxResponseSize = 512 * 1024;
constexpr base::TimeDelta kRequestTimeout = base::Seconds(30);

constexpr net::NetworkTrafficAnnotationTag kTrafficAnnotation =
    net::DefineNetworkTrafficAnnotation("orbverse_pwned_passwords_range", R"(
      semantics {
        sender: "Orbverse password breach check"
        description:
          "Checks whether saved passwords appear in known data breaches using "
          "Have I Been Pwned's Pwned Passwords range API with k-anonymity: "
          "only the first 5 hexadecimal characters of the SHA-1 hash of a "
          "password are sent; matching happens on the device."
        trigger:
          "The user runs the password check (Checkup) or Safety Hub runs its "
          "periodic password check."
        data: "5 hex characters of a password's SHA-1 hash. No username."
        destination: OTHER
        destination_other: "api.pwnedpasswords.com"
      }
      policy {
        cookies_allowed: NO
        setting:
          "Settings > Passwords: turn off saving passwords, or don't run the "
          "check."
        policy_exception_justification: "Not implemented."
      })");

}  // namespace

PwnedPasswordsLeakCheckService::PwnedPasswordsLeakCheckService(
    scoped_refptr<network::SharedURLLoaderFactory> url_loader_factory,
    PrefService* prefs)
    : url_loader_factory_(std::move(url_loader_factory)), prefs_(prefs) {}

PwnedPasswordsLeakCheckService::~PwnedPasswordsLeakCheckService() = default;

// static
std::string PwnedPasswordsLeakCheckService::HashPassword(
    const std::u16string& password) {
  const std::vector<uint8_t> digest =
      crypto::hash::Hash(crypto::hash::kSha1, base::UTF16ToUTF8(password));
  return base::HexEncode(digest);  // Upper case.
}

// static
bool PwnedPasswordsLeakCheckService::RangeContainsSuffix(
    const std::string& range_body,
    const std::string& suffix) {
  for (std::string_view line : base::SplitStringPiece(
           range_body, "\n", base::TRIM_WHITESPACE, base::SPLIT_WANT_NONEMPTY)) {
    const size_t colon = line.find(':');
    if (colon == std::string_view::npos) {
      continue;
    }
    if (!base::EqualsCaseInsensitiveASCII(line.substr(0, colon), suffix)) {
      continue;
    }
    int count = 0;
    return base::StringToInt(line.substr(colon + 1), &count) && count > 0;
  }
  return false;
}

void PwnedPasswordsLeakCheckService::CheckUsernamePasswordPairs(
    password_manager::LeakDetectionInitiator initiator,
    std::vector<password_manager::LeakCheckCredential> credentials) {
  // Settings > "Check passwords for breaches" off: send nothing.
  if (prefs_ &&
      !prefs_->GetBoolean(orbverse::security::prefs::kBreachCheckEnabled)) {
    queue_.clear();
    range_cache_.clear();
    SetState(State::kServiceError);
    return;
  }
  if (credentials.empty()) {
    // Like Chromium's service: go through kRunning so observers know the
    // (empty) results are available.
    SetState(State::kRunning);
    SetState(State::kIdle);
    return;
  }
  const bool was_running = state_ == State::kRunning;
  for (auto& credential : credentials) {
    queue_.push_back(std::move(credential));
  }
  if (was_running) {
    // The number of pending credentials changed.
    for (Observer& obs : observers_) {
      obs.OnStateChanged(state_);
    }
    return;
  }
  range_cache_.clear();
  SetState(State::kRunning);
  ProcessNext();
}

void PwnedPasswordsLeakCheckService::Cancel() {
  if (state_ != State::kRunning) {
    return;
  }
  weak_ptr_factory_.InvalidateWeakPtrs();
  loader_.reset();
  queue_.clear();
  range_cache_.clear();
  SetState(State::kCanceled);
}

size_t PwnedPasswordsLeakCheckService::GetPendingChecksCount() const {
  return queue_.size();
}

password_manager::BulkLeakCheckServiceInterface::State
PwnedPasswordsLeakCheckService::GetState() const {
  return state_;
}

void PwnedPasswordsLeakCheckService::AddObserver(Observer* obs) {
  observers_.AddObserver(obs);
}

void PwnedPasswordsLeakCheckService::RemoveObserver(Observer* obs) {
  observers_.RemoveObserver(obs);
}

void PwnedPasswordsLeakCheckService::Shutdown() {
  weak_ptr_factory_.InvalidateWeakPtrs();
  loader_.reset();
  queue_.clear();
  for (Observer& obs : observers_) {
    obs.OnBulkCheckServiceShutDown();
  }
}

void PwnedPasswordsLeakCheckService::SetState(State state) {
  state_ = state;
  for (Observer& obs : observers_) {
    obs.OnStateChanged(state_);
  }
}

void PwnedPasswordsLeakCheckService::ProcessNext() {
  if (queue_.empty()) {
    range_cache_.clear();
    SetState(State::kIdle);
    return;
  }
  current_hash_ = HashPassword(queue_.front().password().value());
  const std::string prefix = current_hash_.substr(0, kPrefixLength);

  auto cached = range_cache_.find(prefix);
  if (cached != range_cache_.end()) {
    const bool leaked =
        RangeContainsSuffix(cached->second, current_hash_.substr(kPrefixLength));
    // Post, so a long run of cache hits doesn't recurse.
    base::SequencedTaskRunner::GetCurrentDefault()->PostTask(
        FROM_HERE, base::BindOnce(&PwnedPasswordsLeakCheckService::FinishFront,
                                  weak_ptr_factory_.GetWeakPtr(), leaked));
    return;
  }

  auto request = std::make_unique<network::ResourceRequest>();
  request->url = GURL(std::string(kRangeUrl) + prefix);
  request->method = net::HttpRequestHeaders::kGetMethod;
  request->credentials_mode = network::mojom::CredentialsMode::kOmit;
  request->load_flags = net::LOAD_DISABLE_CACHE;
  request->headers.SetHeader("Add-Padding", "true");
  loader_ = network::SimpleURLLoader::Create(std::move(request),
                                             kTrafficAnnotation);
  loader_->SetTimeoutDuration(kRequestTimeout);
  loader_->DownloadToString(
      url_loader_factory_.get(),
      base::BindOnce(&PwnedPasswordsLeakCheckService::OnRangeDownloaded,
                     weak_ptr_factory_.GetWeakPtr(), prefix),
      kMaxResponseSize);
}

void PwnedPasswordsLeakCheckService::OnRangeDownloaded(
    std::string prefix,
    std::optional<std::string> response_body) {
  loader_.reset();
  if (!response_body) {
    // Network error or non-2xx answer: abort the run (sticky error state, as
    // Chromium's service does). The UI offers to try again.
    queue_.clear();
    range_cache_.clear();
    SetState(State::kNetworkError);
    return;
  }
  const bool leaked =
      RangeContainsSuffix(*response_body, current_hash_.substr(kPrefixLength));
  range_cache_.emplace(std::move(prefix), std::move(*response_body));
  FinishFront(leaked);
}

void PwnedPasswordsLeakCheckService::FinishFront(bool leaked) {
  if (queue_.empty()) {
    return;
  }
  password_manager::LeakCheckCredential credential = std::move(queue_.front());
  queue_.pop_front();
  current_hash_.clear();
  base::WeakPtr<PwnedPasswordsLeakCheckService> self =
      weak_ptr_factory_.GetWeakPtr();
  for (Observer& obs : observers_) {
    obs.OnCredentialDone(credential, password_manager::IsLeaked(leaked));
  }
  // An observer may have cancelled the run (or shut the service down).
  if (!self || state_ != State::kRunning) {
    return;
  }
  ProcessNext();
}

}  // namespace orbverse::passwords
