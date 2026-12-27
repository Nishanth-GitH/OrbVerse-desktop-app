// Copyright 2026 The Orbverse Project. All rights reserved.
// Use of this source code is governed by a BSD-style license that can be
// found in the LICENSE file.

#include "chrome/browser/ui/views/orbverse/adblock/adblock_bubble_view.h"

#include <algorithm>
#include <functional>
#include <memory>
#include <utility>
#include <vector>

#include "base/functional/bind.h"
#include "base/location.h"
#include "base/task/sequenced_task_runner.h"
#include "base/i18n/number_formatting.h"
#include "base/strings/utf_string_conversions.h"
#include "chrome/browser/browser_process.h"
#include "chrome/browser/content_settings/host_content_settings_map_factory.h"
#include "chrome/browser/orbverse/adblock/adblock_service.h"
#include "chrome/browser/orbverse/adblock/adblock_site_settings.h"
#include "chrome/browser/orbverse/adblock/adblock_stats.h"
#include "chrome/browser/orbverse/protections/orbverse_protections.h"
#include "chrome/browser/profiles/profile.h"
#include "components/content_settings/core/browser/host_content_settings_map.h"
#include "components/content_settings/core/common/content_settings.h"
#include "components/content_settings/core/common/content_settings_types.h"
#include "components/orbverse_adblock/core/filter_list_catalog.h"
#include "components/orbverse_adblock/core/pref_names.h"
#include "components/prefs/pref_service.h"
#include "content/public/browser/navigation_controller.h"
#include "content/public/browser/reload_type.h"
#include "content/public/browser/web_contents.h"
#include "ui/base/l10n/time_format.h"
#include "ui/base/metadata/metadata_impl_macros.h"
#include "ui/base/mojom/dialog_button.mojom.h"
#include "ui/base/ui_base_types.h"
#include "ui/gfx/geometry/insets.h"
#include "ui/views/accessibility/view_accessibility.h"
#include "ui/views/controls/button/label_button.h"
#include "ui/views/controls/button/md_text_button.h"
#include "ui/views/controls/button/toggle_button.h"
#include "ui/views/controls/label.h"
#include "ui/views/controls/textarea/textarea.h"
#include "ui/views/layout/box_layout.h"
#include "ui/views/style/typography.h"
#include "ui/views/view.h"

namespace orbverse_adblock {

namespace {

constexpr int kPanelWidth = 340;
constexpr int kRowHeight = 32;
constexpr int kMaxPageHosts = 6;

std::u16string Count(uint64_t n) {
  return base::FormatNumber(static_cast<int64_t>(n));
}

std::unique_ptr<views::View> Column(const std::u16string& number,
                                    const std::u16string& label) {
  auto column = std::make_unique<views::View>();
  column->SetLayoutManager(std::make_unique<views::BoxLayout>(
      views::BoxLayout::Orientation::kVertical, gfx::Insets(), 2));
  auto* value = column->AddChildView(std::make_unique<views::Label>(
      number, views::style::CONTEXT_DIALOG_TITLE,
      views::style::STYLE_EMPHASIZED));
  value->SetHorizontalAlignment(gfx::ALIGN_LEFT);
  auto* caption = column->AddChildView(std::make_unique<views::Label>(
      label, views::style::CONTEXT_LABEL, views::style::STYLE_SECONDARY));
  caption->SetHorizontalAlignment(gfx::ALIGN_LEFT);
  return column;
}

views::Label* AddText(views::View* root,
                      const std::u16string& text,
                      int style = views::style::STYLE_SECONDARY) {
  auto* label = root->AddChildView(
      std::make_unique<views::Label>(text, views::style::CONTEXT_LABEL, style));
  label->SetHorizontalAlignment(gfx::ALIGN_LEFT);
  label->SetMultiLine(true);
  return label;
}

}  // namespace

// static
void AdblockBubbleView::Show(views::View* anchor,
                             content::WebContents* web_contents) {
  auto bubble = std::make_unique<AdblockBubbleView>(anchor, web_contents);
  AdblockBubbleView* raw = bubble.get();
  views::BubbleDialogDelegateView::CreateBubble(std::move(bubble));
  raw->ShowForReason(LocationBarBubbleDelegateView::USER_GESTURE);
}

AdblockBubbleView::AdblockBubbleView(views::View* anchor,
                                     content::WebContents* web_contents)
    : LocationBarBubbleDelegateView(anchor, web_contents),
      url_(web_contents->GetLastCommittedURL()) {
  SetButtons(static_cast<int>(ui::mojom::DialogButton::kNone));
  SetShowCloseButton(false);
  set_margins(gfx::Insets(18));
  set_fixed_width(kPanelWidth);
  SetCloseOnMainFrameOriginNavigation(true);
  SetLayoutManager(std::make_unique<views::BoxLayout>(
      views::BoxLayout::Orientation::kVertical, gfx::Insets(), 8));
  AdblockTabHelper::CreateForWebContents(web_contents);
  tab_observation_.Observe(AdblockTabHelper::FromWebContents(web_contents));
  Rebuild();
}

AdblockBubbleView::~AdblockBubbleView() = default;

void AdblockBubbleView::OnAdblockCountsChanged(AdblockTabHelper* helper) {
  if (page_ == Page::kMain) {
    ScheduleRebuild();
  }
}

void AdblockBubbleView::ScheduleRebuild() {
  // Never rebuild synchronously: the caller may be a button of this bubble,
  // which Rebuild() deletes.
  if (rebuild_pending_) {
    return;
  }
  rebuild_pending_ = true;
  base::SequencedTaskRunner::GetCurrentDefault()->PostTask(
      FROM_HERE, base::BindOnce(
                     [](base::WeakPtr<AdblockBubbleView> view) {
                       if (view) {
                         view->rebuild_pending_ = false;
                         view->Rebuild();
                       }
                     },
                     weak_factory_.GetWeakPtr()));
}

bool AdblockBubbleView::SiteOn() const {
  const content::WebContents* contents = web_contents();
  return contents &&
         orbverse::protections::IsEnabled(
             const_cast<content::WebContents*>(contents)->GetBrowserContext(),
             url_, orbverse::protections::Feature::kAdsAndTrackers);
}

bool AdblockBubbleView::ScriptsBlocked() const {
  const content::WebContents* contents = web_contents();
  if (!contents) {
    return false;
  }
  HostContentSettingsMap* map = HostContentSettingsMapFactory::GetForProfile(
      Profile::FromBrowserContext(
          const_cast<content::WebContents*>(contents)->GetBrowserContext()));
  return map && map->GetContentSetting(url_, url_,
                                       ContentSettingsType::JAVASCRIPT) ==
                    CONTENT_SETTING_BLOCK;
}

void AdblockBubbleView::Rebuild() {
  rules_editor_ = nullptr;
  RemoveAllChildViews();
  switch (page_) {
    case Page::kMain:
      BuildMain(this);
      break;
    case Page::kBlockedSoFar:
      BuildBlockedSoFar(this);
      break;
    case Page::kFix:
      BuildFix(this);
      break;
    case Page::kSettings:
      BuildSettings(this);
      break;
  }
  if (GetWidget()) {
    SizeToContents();
  }
}

views::View* AdblockBubbleView::AddRow(views::View* root,
                                       const std::u16string& title,
                                       std::unique_ptr<views::View> trailing) {
  auto* row = root->AddChildView(std::make_unique<views::View>());
  auto* layout = row->SetLayoutManager(std::make_unique<views::BoxLayout>(
      views::BoxLayout::Orientation::kHorizontal, gfx::Insets(), 8));
  layout->set_cross_axis_alignment(
      views::BoxLayout::CrossAxisAlignment::kCenter);
  layout->set_minimum_cross_axis_size(kRowHeight);
  auto* label = row->AddChildView(std::make_unique<views::Label>(
      title, views::style::CONTEXT_LABEL, views::style::STYLE_PRIMARY));
  label->SetHorizontalAlignment(gfx::ALIGN_LEFT);
  layout->SetFlexForView(label, 1);
  if (trailing) {
    row->AddChildView(std::move(trailing));
  }
  return row;
}

views::View* AdblockBubbleView::AddLinkRow(views::View* root,
                                           const std::u16string& title,
                                           base::RepeatingClosure action) {
  auto button = std::make_unique<views::LabelButton>(
      base::BindRepeating([](base::RepeatingClosure a) { a.Run(); },
                          std::move(action)),
      title + u"  \u203A");
  button->SetHorizontalAlignment(gfx::ALIGN_LEFT);
  button->SetMinSize(gfx::Size(kPanelWidth - 36, kRowHeight));
  return root->AddChildView(std::move(button));
}

void AdblockBubbleView::BuildMain(views::View* root) {
  content::WebContents* contents = web_contents();
  if (!contents) {
    return;
  }
  const bool on = SiteOn();
  const std::string site = orbverse::protections::GetSiteKey(url_);

  // Title row: site, status line, switch.
  auto header = std::make_unique<views::View>();
  auto* header_layout =
      header->SetLayoutManager(std::make_unique<views::BoxLayout>(
          views::BoxLayout::Orientation::kHorizontal, gfx::Insets(), 8));
  header_layout->set_cross_axis_alignment(
      views::BoxLayout::CrossAxisAlignment::kCenter);
  auto* titles = header->AddChildView(std::make_unique<views::View>());
  titles->SetLayoutManager(std::make_unique<views::BoxLayout>(
      views::BoxLayout::Orientation::kVertical, gfx::Insets(), 2));
  AddText(titles, base::UTF8ToUTF16(site), views::style::STYLE_EMPHASIZED);
  AddText(titles, on ? u"Ads and trackers are blocked"
                     : u"Ads and trackers are allowed here");
  header_layout->SetFlexForView(titles, 1);
  auto* toggle = header->AddChildView(std::make_unique<views::ToggleButton>(
      base::BindRepeating(
          [](AdblockBubbleView* view) { view->SetSiteOn(!view->SiteOn()); },
          base::Unretained(this))));
  toggle->SetIsOn(on);
  toggle->GetViewAccessibility().SetName(u"Block ads and trackers on this site");
  root->AddChildView(std::move(header));

  const bool is_private = Profile::FromBrowserContext(
                              contents->GetBrowserContext())
                              ->IsOffTheRecord();
  if (!on) {
    AddText(root,
            u"Turned off for this site. Your other sites are still protected.");
  } else {
    AdblockTabHelper* helper = AdblockTabHelper::FromWebContents(contents);
    auto numbers = std::make_unique<views::View>();
    auto* numbers_layout =
        numbers->SetLayoutManager(std::make_unique<views::BoxLayout>(
            views::BoxLayout::Orientation::kHorizontal, gfx::Insets(), 24));
    numbers_layout->set_cross_axis_alignment(
        views::BoxLayout::CrossAxisAlignment::kStart);
    numbers->AddChildView(Column(Count(helper ? helper->ads() : 0), u"Ads"));
    numbers->AddChildView(
        Column(Count(helper ? helper->trackers() : 0), u"Trackers"));
    numbers->AddChildView(Column(Count(helper ? helper->cookie_notices() : 0),
                                 u"Cookie notices"));
    root->AddChildView(std::move(numbers));
    if (is_private) {
      AddText(root, u"Counts from private windows aren't kept.");
    }

    // Blocking: Standard | Aggressive (per-site override).
    AdblockService* service = AdblockService::Get();
    const bool aggressive =
        service && UseAggressive(contents->GetBrowserContext(), url_,
                                 service->GlobalMode());
    auto modes = std::make_unique<views::View>();
    modes->SetLayoutManager(std::make_unique<views::BoxLayout>(
        views::BoxLayout::Orientation::kHorizontal, gfx::Insets(), 4));
    auto* standard = modes->AddChildView(std::make_unique<views::MdTextButton>(
        base::BindRepeating(
            [](AdblockBubbleView* view) { view->SetAggressive(false); },
            base::Unretained(this)),
        u"Standard"));
    auto* strict = modes->AddChildView(std::make_unique<views::MdTextButton>(
        base::BindRepeating(
            [](AdblockBubbleView* view) { view->SetAggressive(true); },
            base::Unretained(this)),
        u"Aggressive"));
    standard->SetStyle(aggressive ? ui::ButtonStyle::kText
                                  : ui::ButtonStyle::kTonal);
    strict->SetStyle(aggressive ? ui::ButtonStyle::kTonal
                                : ui::ButtonStyle::kText);
    AddRow(root, u"Blocking", std::move(modes));

    auto scripts = std::make_unique<views::ToggleButton>(base::BindRepeating(
        [](AdblockBubbleView* view) {
          view->SetScriptsBlocked(!view->ScriptsBlocked());
        },
        base::Unretained(this)));
    scripts->SetIsOn(ScriptsBlocked());
    scripts->GetViewAccessibility().SetName(u"Block scripts");
    AddRow(root, u"Block scripts", std::move(scripts));
  }

  AddLinkRow(root, u"Blocked so far",
             base::BindRepeating(&AdblockBubbleView::ShowPage,
                                 base::Unretained(this), Page::kBlockedSoFar));
  AddLinkRow(root, u"Something not working?",
             base::BindRepeating(&AdblockBubbleView::ShowPage,
                                 base::Unretained(this), Page::kFix));
  AddLinkRow(root, u"Ad blocker settings",
             base::BindRepeating(&AdblockBubbleView::ShowPage,
                                 base::Unretained(this), Page::kSettings));
}

void AdblockBubbleView::BuildSettings(views::View* root) {
  AdblockService* service = AdblockService::Get();
  PrefService* local_state = g_browser_process->local_state();
  if (!service || !local_state) {
    return;
  }
  AddLinkRow(root, u"\u2039  Ad blocker settings",
             base::BindRepeating(&AdblockBubbleView::ShowPage,
                                 base::Unretained(this), Page::kMain));

  auto enabled = std::make_unique<views::ToggleButton>(base::BindRepeating(
      [](AdblockBubbleView* view) {
        PrefService* local_state = g_browser_process->local_state();
        local_state->SetBoolean(prefs::kEnabled,
                                !local_state->GetBoolean(prefs::kEnabled));
        view->ScheduleRebuild();
      },
      base::Unretained(this)));
  enabled->SetIsOn(local_state->GetBoolean(prefs::kEnabled));
  enabled->GetViewAccessibility().SetName(u"Ad blocker");
  AddRow(root, u"Ad blocker", std::move(enabled));
  AddText(root, u"Blocks ads, trackers and cookie notices on every site.");

  const bool aggressive = service->GlobalMode() == Mode::kAggressive;
  auto modes = std::make_unique<views::View>();
  modes->SetLayoutManager(std::make_unique<views::BoxLayout>(
      views::BoxLayout::Orientation::kHorizontal, gfx::Insets(), 4));
  for (const bool strict : {false, true}) {
    auto* button = modes->AddChildView(std::make_unique<views::MdTextButton>(
        base::BindRepeating(
            [](AdblockBubbleView* view, bool strict) {
              g_browser_process->local_state()->SetInteger(
                  prefs::kMode, static_cast<int>(strict ? Mode::kAggressive
                                                        : Mode::kStandard));
              view->ScheduleRebuild();
            },
            base::Unretained(this), strict),
        strict ? u"Aggressive" : u"Standard"));
    button->SetStyle(strict == aggressive ? ui::ButtonStyle::kTonal
                                          : ui::ButtonStyle::kText);
  }
  AddRow(root, u"Blocking", std::move(modes));
  AddText(root, aggressive
                    ? u"Also blocks first-party ads, annoyances and tracking "
                      u"parameters. More likely to break sites."
                    : u"Blocks third-party ads and trackers. Works on almost "
                      u"every site.");

  // One switch per list group (plan 4.5), with the newest update time.
  struct Group {
    ListGroup group;
    const char16_t* title;
  };
  const Group kGroups[] = {
      {ListGroup::kAds, u"Ads"},
      {ListGroup::kTrackers, u"Trackers"},
      {ListGroup::kHarmful, u"Harmful sites"},
      {ListGroup::kCookieNotices, u"Cookie notices"},
      {ListGroup::kAnnoyances, u"Annoyances"},
      {ListGroup::kUrlTracking, u"Tracking parameters"},
      {ListGroup::kRegional, u"Regional"},
  };
  const std::vector<AdblockService::ListStatus> lists = service->GetListStatus();
  AddText(root, u"Lists", views::style::STYLE_EMPHASIZED);
  for (const Group& group : kGroups) {
    bool any_on = false;
    base::Time newest;
    std::u16string error;
    for (const auto& list : lists) {
      if (list.group != static_cast<int>(group.group)) {
        continue;
      }
      any_on |= list.enabled;
      if (list.enabled && list.updated > newest) {
        newest = list.updated;
      }
      if (list.enabled && !list.error.empty()) {
        error = u"Couldn't update one list. Using the stored copy.";
      }
    }
    auto toggle = std::make_unique<views::ToggleButton>(base::BindRepeating(
        [](AdblockBubbleView* view, ListGroup group, bool on) {
          if (AdblockService* s = AdblockService::Get()) {
            for (const CatalogEntry& entry : GetCatalog()) {
              if (entry.group == group) {
                s->SetListEnabled(entry.id, on);
              }
            }
          }
          view->ScheduleRebuild();
        },
        base::Unretained(this), group.group, !any_on));
    toggle->SetIsOn(any_on);
    toggle->GetViewAccessibility().SetName(group.title);
    AddRow(root, group.title, std::move(toggle));
    if (any_on) {
      AddText(root, !error.empty()
                        ? error
                        : (newest.is_null()
                               ? std::u16string(u"Using the built-in copy")
                               : u"Updated " +
                                     ui::TimeFormat::Simple(
                                         ui::TimeFormat::FORMAT_ELAPSED,
                                         ui::TimeFormat::LENGTH_LONG,
                                         base::Time::Now() - newest)));
    }
  }

  auto auto_update = std::make_unique<views::ToggleButton>(base::BindRepeating(
      [](AdblockBubbleView* view) {
        PrefService* local_state = g_browser_process->local_state();
        local_state->SetBoolean(
            prefs::kListsAutoUpdate,
            !local_state->GetBoolean(prefs::kListsAutoUpdate));
        view->ScheduleRebuild();
      },
      base::Unretained(this)));
  auto_update->SetIsOn(local_state->GetBoolean(prefs::kListsAutoUpdate));
  auto_update->GetViewAccessibility().SetName(u"Update lists automatically");
  AddRow(root, u"Update lists automatically", std::move(auto_update));
  root->AddChildView(std::make_unique<views::MdTextButton>(
      base::BindRepeating(
          [](AdblockBubbleView* view) {
            if (AdblockService* s = AdblockService::Get()) {
              s->UpdateListsNow();
            }
            view->ScheduleRebuild();
          },
          base::Unretained(this)),
      u"Update now"));

  AddText(root, u"Your rules", views::style::STYLE_EMPHASIZED);
  AddText(root, u"One rule per line, in Adblock Plus / uBlock Origin syntax.");
  auto editor = std::make_unique<views::Textarea>();
  editor->SetText(base::UTF8ToUTF16(local_state->GetString(prefs::kCustomRules)));
  editor->SetPreferredSize(gfx::Size(kPanelWidth - 36, 96));
  editor->GetViewAccessibility().SetName(u"Your rules");
  rules_editor_ = root->AddChildView(std::move(editor));
  root->AddChildView(std::make_unique<views::MdTextButton>(
      base::BindRepeating(&AdblockBubbleView::SaveCustomRules,
                          base::Unretained(this)),
      u"Save rules"));

  AddText(root,
          u"Lists come from EasyList, uBlock Origin and other open projects. "
          u"Orbverse downloads them from their sites about once a day. "
          u"Blocking runs in private windows too; nothing from a private "
          u"window is counted.");
}

void AdblockBubbleView::SaveCustomRules() {
  if (!rules_editor_) {
    return;
  }
  // Applies to new page loads (the custom engine is rebuilt in the
  // background).
  g_browser_process->local_state()->SetString(
      prefs::kCustomRules, base::UTF16ToUTF8(rules_editor_->GetText()));
}

void AdblockBubbleView::BuildBlockedSoFar(views::View* root) {
  content::WebContents* contents = web_contents();
  if (!contents) {
    return;
  }
  AddLinkRow(root, u"\u2039  Blocked so far",
             base::BindRepeating(&AdblockBubbleView::ShowPage,
                                 base::Unretained(this), Page::kMain));
  Profile* profile =
      Profile::FromBrowserContext(contents->GetBrowserContext());
  AdblockStats* stats = AdblockStats::Get(profile);
  if (!stats) {
    AddText(root, u"Counts from private windows aren't kept.");
  } else {
    const AdblockStats::Totals totals = stats->GetTotals();
    AddText(root, u"Counted on this device. Nothing is sent anywhere.");
    auto numbers = std::make_unique<views::View>();
    numbers->SetLayoutManager(std::make_unique<views::BoxLayout>(
        views::BoxLayout::Orientation::kHorizontal, gfx::Insets(), 24));
    numbers->AddChildView(Column(Count(totals.ads), u"Ads"));
    numbers->AddChildView(Column(Count(totals.trackers), u"Trackers"));
    numbers->AddChildView(
        Column(Count(totals.cookie_notices), u"Cookie notices"));
    root->AddChildView(std::move(numbers));
    AddText(root, u"This week: " + Count(totals.week));
    if (!totals.top_hosts.empty()) {
      AddText(root, u"Most blocked", views::style::STYLE_EMPHASIZED);
      for (const auto& [host, count] : totals.top_hosts) {
        AddRow(root, base::UTF8ToUTF16(host),
               std::make_unique<views::Label>(Count(count)));
      }
    }
  }

  if (AdblockTabHelper* helper = AdblockTabHelper::FromWebContents(contents)) {
    std::vector<std::pair<uint32_t, std::string>> hosts;
    for (const auto& [host, entry] : helper->hosts()) {
      hosts.emplace_back(entry.count, host);
    }
    std::sort(hosts.begin(), hosts.end(), std::greater<>());
    if (!hosts.empty()) {
      AddText(root, u"This page", views::style::STYLE_EMPHASIZED);
      for (size_t i = 0; i < hosts.size() && i < kMaxPageHosts; ++i) {
        AddRow(root, base::UTF8ToUTF16(hosts[i].second),
               std::make_unique<views::Label>(Count(hosts[i].first)));
      }
    }
  }

  if (stats) {
    root->AddChildView(std::make_unique<views::MdTextButton>(
        base::BindRepeating(
            [](AdblockBubbleView* view, AdblockStats* stats) {
              stats->Reset();
              view->ScheduleRebuild();
            },
            base::Unretained(this), base::Unretained(stats)),
        u"Reset counts"));
  }
}

void AdblockBubbleView::BuildFix(views::View* root) {
  content::WebContents* contents = web_contents();
  if (!contents) {
    return;
  }
  AddLinkRow(root, u"\u2039  Something not working?",
             base::BindRepeating(&AdblockBubbleView::ShowPage,
                                 base::Unretained(this), Page::kMain));
  AddText(root, u"Try these one at a time. Each can be undone here.");
  AdblockService* service = AdblockService::Get();
  if (service &&
      UseAggressive(contents->GetBrowserContext(), url_, service->GlobalMode()) &&
      !url_.DomainIs("youtube.com")) {
    AddLinkRow(root, u"Reload with Standard blocking",
               base::BindRepeating(&AdblockBubbleView::SetAggressive,
                                   base::Unretained(this), false));
  }
  if (ScriptsBlocked()) {
    AddLinkRow(root, u"Allow scripts",
               base::BindRepeating(&AdblockBubbleView::SetScriptsBlocked,
                                   base::Unretained(this), false));
  }
  if (SiteOn()) {
    AddLinkRow(root, u"Turn off for this site",
               base::BindRepeating(&AdblockBubbleView::SetSiteOn,
                                   base::Unretained(this), false));
  }
  if (service) {
    AddLinkRow(root, u"Update lists now",
               base::BindRepeating(
                   [](AdblockBubbleView* view) {
                     if (AdblockService* s = AdblockService::Get()) {
                       s->UpdateListsNow();
                     }
                     view->ShowPage(Page::kMain);
                   },
                   base::Unretained(this)));
  }
}

void AdblockBubbleView::SetSiteOn(bool on) {
  if (content::WebContents* contents = web_contents()) {
    orbverse::protections::SetEnabled(
        contents->GetBrowserContext(), url_, on,
        orbverse::protections::Feature::kAdsAndTrackers);
    ReloadPage();
  }
  ScheduleRebuild();
}

void AdblockBubbleView::SetAggressive(bool aggressive) {
  content::WebContents* contents = web_contents();
  AdblockService* service = AdblockService::Get();
  if (!contents || !service) {
    return;
  }
  const bool global_aggressive = service->GlobalMode() == Mode::kAggressive;
  SetSiteMode(contents->GetBrowserContext(), url_,
              aggressive == global_aggressive
                  ? SiteMode::kDefault
                  : (aggressive ? SiteMode::kAggressive : SiteMode::kStandard));
  ReloadPage();
  page_ = Page::kMain;
  ScheduleRebuild();
}

void AdblockBubbleView::SetScriptsBlocked(bool blocked) {
  content::WebContents* contents = web_contents();
  if (!contents) {
    return;
  }
  HostContentSettingsMap* map = HostContentSettingsMapFactory::GetForProfile(
      Profile::FromBrowserContext(contents->GetBrowserContext()));
  if (!map) {
    return;
  }
  // Reuses Chromium's own JavaScript setting (docs/ADBLOCK-PLAN.md 3.2).
  map->SetContentSettingDefaultScope(
      url_, GURL(), ContentSettingsType::JAVASCRIPT,
      blocked ? CONTENT_SETTING_BLOCK : CONTENT_SETTING_DEFAULT);
  ReloadPage();
  ScheduleRebuild();
}

void AdblockBubbleView::ShowPage(Page page) {
  page_ = page;
  ScheduleRebuild();
}

void AdblockBubbleView::ReloadPage() {
  if (content::WebContents* contents = web_contents()) {
    contents->GetController().Reload(content::ReloadType::NORMAL,
                                     /*check_for_repost=*/true);
  }
}

BEGIN_METADATA(AdblockBubbleView)
END_METADATA

}  // namespace orbverse_adblock
