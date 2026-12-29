// Copyright (c) 2026 The ORBVERSE Project. All rights reserved.
// Proprietary and confidential. Use, copying or distribution requires
// written permission. See the LICENSE file.

#include "chrome/browser/ui/webui/orbverse/profiles/profiles_page_handler.h"

#include <utility>

#include "base/functional/bind.h"
#include "base/strings/string_util.h"
#include "base/strings/utf_string_conversions.h"
#include "chrome/browser/browser_process.h"
#include "chrome/browser/profiles/profile.h"
#include "chrome/browser/profiles/profile_attributes_entry.h"
#include "chrome/browser/profiles/profile_manager.h"
#include "chrome/browser/profiles/profile_metrics.h"
#include "chrome/browser/profiles/profile_window.h"
#include "chrome/browser/ui/profiles/profile_picker.h"
#include "chrome/browser/ui/webui/profile_helper.h"
#include "chrome/common/pref_names.h"
#include "chrome/grit/generated_resources.h"
#include "components/prefs/pref_service.h"
#include "ui/base/l10n/l10n_util.h"

namespace orbverse::profiles {

namespace {

constexpr size_t kMaxProfileNameLength = 64;

ProfileAttributesStorage* GetStorage() {
  ProfileManager* manager = g_browser_process->profile_manager();
  return manager ? &manager->GetProfileAttributesStorage() : nullptr;
}

std::string KeyForPath(const base::FilePath& path) {
  return path.BaseName().AsUTF8Unsafe();
}

}  // namespace

ProfilesPageHandler::ProfilesPageHandler(
    mojo::PendingReceiver<mojom::PageHandler> receiver,
    mojo::PendingRemote<mojom::Page> page,
    Profile* profile)
    : receiver_(this, std::move(receiver)),
      page_(std::move(page)),
      profile_(profile) {
  if (ProfileAttributesStorage* storage = GetStorage()) {
    storage_observation_.Observe(storage);
  }
  local_state_registrar_.Init(g_browser_process->local_state());
  local_state_registrar_.Add(
      prefs::kBrowserShowProfilePickerOnStartup,
      base::BindRepeating(&ProfilesPageHandler::NotifyPickerPref,
                          base::Unretained(this)));
}

ProfilesPageHandler::~ProfilesPageHandler() = default;

std::vector<mojom::ProfileSummaryPtr> ProfilesPageHandler::BuildSummaries() {
  std::vector<mojom::ProfileSummaryPtr> out;
  ProfileAttributesStorage* storage = GetStorage();
  if (!storage) {
    return out;
  }
  const base::FilePath current = profile_->GetOriginalProfile()->GetPath();
  for (ProfileAttributesEntry* entry :
       storage->GetAllProfilesAttributesSortedForDisplay()) {
    if (entry->IsOmitted()) {
      continue;
    }
    auto summary = mojom::ProfileSummary::New();
    summary->path_key = KeyForPath(entry->GetPath());
    summary->name = base::UTF16ToUTF8(entry->GetName());
    summary->is_current = entry->GetPath() == current;
    summary->description = l10n_util::GetStringUTF8(
        summary->is_current ? IDS_ORB_PROFILES_THIS_PROFILE
                            : IDS_ORB_PROFILES_OTHER_PROFILE);
    // Current profile first (Profiles.png).
    if (summary->is_current) {
      out.insert(out.begin(), std::move(summary));
    } else {
      out.push_back(std::move(summary));
    }
  }
  return out;
}

std::optional<base::FilePath> ProfilesPageHandler::PathForKey(
    const std::string& path_key) {
  ProfileAttributesStorage* storage = GetStorage();
  if (!storage || path_key.empty()) {
    return std::nullopt;
  }
  for (ProfileAttributesEntry* entry : storage->GetAllProfilesAttributes()) {
    if (KeyForPath(entry->GetPath()) == path_key) {
      return entry->GetPath();
    }
  }
  return std::nullopt;
}

void ProfilesPageHandler::GetProfiles(GetProfilesCallback callback) {
  std::move(callback).Run(BuildSummaries());
}

void ProfilesPageHandler::OpenProfile(const std::string& path_key) {
  if (std::optional<base::FilePath> path = PathForKey(path_key)) {
    ::profiles::SwitchToProfile(*path, /*always_create=*/false);
  }
}

void ProfilesPageHandler::AddProfile() {
  // With sign-in disallowed (profiles/0001) the picker goes straight to the
  // local profile form.
  ProfilePicker::Show(ProfilePicker::Params::FromEntryPoint(
      ProfilePicker::EntryPoint::kAppMenuProfileSubMenuAddNewProfile));
}

void ProfilesPageHandler::RenameProfile(const std::string& path_key,
                                        const std::string& name,
                                        RenameProfileCallback callback) {
  std::optional<base::FilePath> path = PathForKey(path_key);
  ProfileAttributesStorage* storage = GetStorage();
  ProfileAttributesEntry* entry =
      path && storage ? storage->GetProfileAttributesWithPath(*path) : nullptr;
  std::u16string clean(
      base::TrimWhitespace(base::UTF8ToUTF16(name), base::TRIM_ALL));
  if (!entry || clean.empty()) {
    std::move(callback).Run(false);
    return;
  }
  if (clean.size() > kMaxProfileNameLength) {
    clean.resize(kMaxProfileNameLength);
  }
  entry->SetLocalProfileName(clean, /*is_default_name=*/false);
  std::move(callback).Run(true);
}

void ProfilesPageHandler::DeleteProfile(const std::string& path_key) {
  if (std::optional<base::FilePath> path = PathForKey(path_key)) {
    // Deleting the current profile closes its windows (Chromium behaviour).
    webui::DeleteProfileAtPath(*path,
                               ProfileMetrics::DELETE_PROFILE_SETTINGS);
  }
}

void ProfilesPageHandler::GetShowPickerOnStartup(
    GetShowPickerOnStartupCallback callback) {
  std::move(callback).Run(g_browser_process->local_state()->GetBoolean(
      prefs::kBrowserShowProfilePickerOnStartup));
}

void ProfilesPageHandler::SetShowPickerOnStartup(bool on) {
  g_browser_process->local_state()->SetBoolean(
      prefs::kBrowserShowProfilePickerOnStartup, on);
}

void ProfilesPageHandler::OnProfileAdded(const base::FilePath& profile_path) {
  NotifyProfiles();
}

void ProfilesPageHandler::OnProfileWasRemoved(
    const base::FilePath& profile_path,
    const std::u16string& profile_name) {
  NotifyProfiles();
}

void ProfilesPageHandler::OnProfileNameChanged(
    const base::FilePath& profile_path,
    const std::u16string& old_profile_name) {
  NotifyProfiles();
}

void ProfilesPageHandler::NotifyProfiles() {
  page_->OnProfilesChanged(BuildSummaries());
}

void ProfilesPageHandler::NotifyPickerPref() {
  page_->OnShowPickerOnStartupChanged(
      g_browser_process->local_state()->GetBoolean(
          prefs::kBrowserShowProfilePickerOnStartup));
}

}  // namespace orbverse::profiles
