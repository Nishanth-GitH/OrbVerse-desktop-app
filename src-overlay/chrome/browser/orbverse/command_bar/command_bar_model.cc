// Copyright (c) 2026 The ORBVERSE Project. All rights reserved.
// Proprietary and confidential. Use, copying or distribution requires
// written permission. See the LICENSE file.

#include "chrome/browser/orbverse/command_bar/command_bar_model.h"

#include <algorithm>
#include <set>
#include <string>
#include <utility>
#include <vector>

#include "base/functional/bind.h"
#include "base/functional/callback_helpers.h"
#include "base/strings/string_util.h"
#include "base/strings/utf_string_conversions.h"
#include "base/time/time.h"
#include "chrome/browser/autocomplete/chrome_autocomplete_provider_client.h"
#include "chrome/browser/autocomplete/chrome_autocomplete_scheme_classifier.h"
#include "chrome/browser/orbverse/command_bar/command_bar_actions.h"
#include "chrome/browser/orbverse/command_bar/command_bar_prefs.h"
#include "chrome/browser/orbverse/command_bar/command_bar_settings_index.h"
#include "chrome/browser/profiles/profile.h"
#include "chrome/browser/search_engines/template_url_service_factory.h"
#include "chrome/browser/ui/browser_window/public/browser_window_interface.h"
#include "chrome/browser/ui/browser_window/public/browser_window_interface_iterator.h"
#include "chrome/browser/ui/tabs/tab_strip_model.h"
#include "chrome/grit/generated_resources.h"
#include "components/omnibox/browser/autocomplete_controller_config.h"
#include "components/omnibox/browser/autocomplete_enums.h"
#include "components/omnibox/browser/autocomplete_input.h"
#include "components/omnibox/browser/autocomplete_match.h"
#include "components/omnibox/browser/autocomplete_provider.h"
#include "components/omnibox/browser/autocomplete_result.h"
#include "components/prefs/pref_service.h"
#include "components/search_engines/template_url.h"
#include "components/search_engines/template_url_service.h"
#include "components/vector_icons/vector_icons.h"
#include "content/public/browser/favicon_status.h"
#include "content/public/browser/navigation_controller.h"
#include "content/public/browser/navigation_entry.h"
#include "content/public/browser/web_contents.h"
#include "third_party/metrics_proto/omnibox_event.pb.h"
#include "ui/base/base_window.h"
#include "ui/base/l10n/l10n_util.h"
#include "ui/base/window_open_disposition.h"

namespace orbverse::command_bar {

namespace {

// Per-section caps while typing (plan 1.2 "Ranking").
constexpr size_t kMaxTabs = 5;
constexpr size_t kMaxActions = 4;
constexpr size_t kMaxSettings = 3;
constexpr size_t kMaxHistory = 4;
constexpr size_t kMaxBookmarks = 3;
// Empty state.
constexpr size_t kMaxRecent = 3;
constexpr size_t kMaxRecentTabs = 5;
// "> text" lists actions only, with no per-section cap beyond this.
constexpr size_t kMaxActionsOnly = 40;

std::u16string HostFor(const GURL& url) {
  std::string_view host = url.host();
  if (host.starts_with("www.")) {
    host.remove_prefix(4);
  }
  return base::UTF8ToUTF16(host);
}

void SortByScore(std::vector<CommandBarModel::Item>& items) {
  std::stable_sort(items.begin(), items.end(),
                   [](const CommandBarModel::Item& a,
                      const CommandBarModel::Item& b) {
                     return a.score > b.score;
                   });
}

void Truncate(std::vector<CommandBarModel::Item>& items, size_t limit) {
  if (items.size() > limit) {
    items.resize(limit);
  }
}

void Append(std::vector<CommandBarModel::Item>& out,
            std::vector<CommandBarModel::Item>& part) {
  for (CommandBarModel::Item& item : part) {
    out.push_back(std::move(item));
  }
}

// Activates `contents` in whichever window of `profile` holds it.
void ActivateTab(base::WeakPtr<content::WebContents> contents) {
  if (!contents) {
    return;
  }
  content::WebContents* target = contents.get();
  ForEachCurrentBrowserWindowInterfaceOrderedByActivation(
      [target](BrowserWindowInterface* browser) {
        TabStripModel* model = browser->GetTabStripModel();
        const int index = model ? model->GetIndexOfWebContents(target)
                                : TabStripModel::kNoTab;
        if (index == TabStripModel::kNoTab) {
          return true;
        }
        // A tab is in exactly one window, so stopping here is not a
        // "first match" choice between windows.
        model->ActivateTabAt(index);
        browser->GetWindow()->Activate();
        return false;
      });
}

void OpenUrl(base::WeakPtr<BrowserWindowInterface> browser,
             GURL url,
             WindowOpenDisposition disposition) {
  if (browser && url.is_valid()) {
    browser->OpenGURL(url, disposition);
  }
}

void RunActionById(base::WeakPtr<BrowserWindowInterface> browser,
                   std::string id) {
  if (!browser) {
    return;
  }
  if (const Action* action = FindAction(id)) {
    RunAction(*action, browser.get());
  }
}

}  // namespace

CommandBarModel::Item::Item() = default;
CommandBarModel::Item::Item(const Item&) = default;
CommandBarModel::Item& CommandBarModel::Item::operator=(const Item&) = default;
CommandBarModel::Item::Item(Item&&) = default;
CommandBarModel::Item& CommandBarModel::Item::operator=(Item&&) = default;
CommandBarModel::Item::~Item() = default;

CommandBarModel::CommandBarModel(BrowserWindowInterface* browser,
                                 ShortcutTextCallback shortcut_text,
                                 base::RepeatingClosure on_changed)
    : browser_(browser->GetWeakPtr()),
      profile_(browser->GetProfile()),
      off_the_record_(browser->GetProfile()->IsOffTheRecord()),
      shortcut_text_(std::move(shortcut_text)),
      on_changed_(std::move(on_changed)) {}

CommandBarModel::~CommandBarModel() {
  if (autocomplete_) {
    autocomplete_->RemoveObserver(this);
    autocomplete_->Stop(AutocompleteStopReason::kClobbered);
  }
}

void CommandBarModel::SetQuery(const std::u16string& text) {
  text_ = base::CollapseWhitespace(text,
                                   /*trim_sequences_with_line_breaks=*/true);
  actions_only_ = !text_.empty() && text_[0] == u'>';
  query_ = NormalizeQuery(actions_only_ ? std::u16string_view(text_).substr(1)
                                        : std::u16string_view(text_));

  const bool want_history = !actions_only_ && !query_.empty();
  if (want_history) {
    if (!autocomplete_) {
      // History and bookmarks only: the providers read the in-memory URL
      // index and bookmark model the address bar already loaded. No search,
      // zero-suggest, document or on-device provider, so nothing typed here
      // leaves the device (plan 1.5).
      autocomplete_ = std::make_unique<AutocompleteController>(
          std::make_unique<ChromeAutocompleteProviderClient>(profile_),
          AutocompleteControllerConfig{
              .provider_types =
                  static_cast<int>(AutocompleteProvider::Type::kHistoryQuick) |
                  static_cast<int>(AutocompleteProvider::Type::kHistoryUrl) |
                  static_cast<int>(AutocompleteProvider::Type::kBookmark)});
      autocomplete_->AddObserver(this);
    }
    AutocompleteInput input(text_, metrics::OmniboxEventProto::OTHER,
                            ChromeAutocompleteSchemeClassifier(profile_));
    input.set_prevent_inline_autocomplete(true);
    autocomplete_->Start(input);
  } else if (autocomplete_) {
    autocomplete_->Stop(AutocompleteStopReason::kClobbered);
  }
  Rebuild();
}

void CommandBarModel::OnResultChanged(AutocompleteController* controller,
                                      bool default_match_changed) {
  if (!actions_only_ && !query_.empty()) {
    Rebuild();
  }
}

void CommandBarModel::Rebuild() {
  std::vector<Item> out;
  if (!browser_) {
    items_.clear();
    result_count_ = 0;
    return;
  }

  if (query_.empty() && !actions_only_) {
    AddEmptyState(out);
    result_count_ = static_cast<int>(out.size());
  } else if (actions_only_) {
    AddActions(query_, kMaxActionsOnly, out);
    result_count_ = static_cast<int>(out.size());
    if (out.empty()) {
      Item none;
      none.section = Section::kSearch;
      none.selectable = false;
      none.title = l10n_util::GetStringUTF16(IDS_ORBVERSE_CMDBAR_NO_MATCHES);
      out.push_back(std::move(none));
    }
  } else {
    std::vector<Item> tabs, actions, settings, history, bookmarks;
    AddTabs(query_, kMaxTabs, tabs);
    AddActions(query_, kMaxActions, actions);
    AddSettings(query_, settings);
    AddAutocomplete(query_, history, bookmarks);

    // Fixed order, except that Actions moves to the top when the best local
    // match is an action (plan 1.2).
    const int best_tab = tabs.empty() ? 0 : tabs.front().score;
    const int best_setting = settings.empty() ? 0 : settings.front().score;
    const bool actions_first =
        !actions.empty() && actions.front().score > best_tab &&
        actions.front().score >= best_setting;
    if (actions_first) {
      Append(out, actions);
      Append(out, tabs);
    } else {
      Append(out, tabs);
      Append(out, actions);
    }
    Append(out, settings);
    Append(out, history);
    Append(out, bookmarks);
    result_count_ = static_cast<int>(out.size());

    if (out.empty()) {
      Item none;
      none.section = Section::kSearch;
      none.selectable = false;
      none.title = l10n_util::GetStringUTF16(IDS_ORBVERSE_CMDBAR_NO_MATCHES);
      out.push_back(std::move(none));
    }
    AddSearchRow(out);
  }
  items_ = std::move(out);
  on_changed_.Run();
}

void CommandBarModel::AddEmptyState(std::vector<Item>& out) {
  std::set<std::string> shown;
  if (!off_the_record_) {
    for (const std::string& id : GetRecentActions(*profile_->GetPrefs())) {
      if (shown.size() >= kMaxRecent) {
        break;
      }
      const Action* action = FindAction(id);
      if (action && IsActionAvailable(*action, browser_.get())) {
        out.push_back(MakeActionItem(*action, Section::kRecent, 0, {}));
        shown.insert(id);
      }
    }
  }
  AddTabs(std::u16string(), kMaxRecentTabs, out);
  for (const char* id : GetSuggestedActionIds()) {
    const Action* action = FindAction(id);
    if (action && !shown.contains(id) &&
        IsActionAvailable(*action, browser_.get())) {
      out.push_back(MakeActionItem(*action, Section::kActions, 0, {}));
    }
  }
}

void CommandBarModel::AddTabs(const std::u16string& query,
                              size_t limit,
                              std::vector<Item>& out) {
  content::WebContents* current = nullptr;
  if (TabStripModel* model = browser_->GetTabStripModel()) {
    current = model->GetActiveWebContents();
  }

  // Every tab of this profile's normal windows (a private window sees only
  // private tabs: they have their own profile), most recently used first.
  std::vector<content::WebContents*> tabs;
  Profile* profile = profile_;
  ForEachCurrentBrowserWindowInterfaceOrderedByActivation(
      [profile, current, &tabs](BrowserWindowInterface* browser) {
        if (browser->GetProfile() != profile ||
            browser->GetType() != BrowserWindowInterface::Type::TYPE_NORMAL) {
          return true;
        }
        TabStripModel* model = browser->GetTabStripModel();
        if (!model) {
          return true;
        }
        for (int i = 0; i < model->count(); ++i) {
          content::WebContents* contents = model->GetWebContentsAt(i);
          if (contents && contents != current) {
            tabs.push_back(contents);
          }
        }
        return true;
      });
  std::stable_sort(tabs.begin(), tabs.end(),
                   [](content::WebContents* a, content::WebContents* b) {
                     return a->GetLastActiveTimeTicks() >
                            b->GetLastActiveTimeTicks();
                   });

  std::vector<Item> found;
  for (content::WebContents* contents : tabs) {
    const GURL& url = contents->GetLastCommittedURL();
    Item item;
    item.section = Section::kTabs;
    item.verb = Verb::kSwitch;
    item.title = contents->GetTitle();
    if (item.title.empty()) {
      item.title = base::UTF8ToUTF16(url.spec());
    }
    item.secondary = HostFor(url);
    if (!query.empty()) {
      TextMatch match = MatchText(query, item.title);
      if (match.matched()) {
        item.score = match.score;
        item.highlights = std::move(match.ranges);
      } else {
        const TextMatch host_match = MatchText(query, item.secondary);
        if (!host_match.matched()) {
          continue;
        }
        item.score = host_match.score - 10;
      }
    }
    item.icon = &vector_icons::kOrbverseGlobeIcon;
    if (content::NavigationEntry* entry =
            contents->GetController().GetLastCommittedEntry()) {
      const content::FaviconStatus& favicon = entry->GetFavicon();
      if (favicon.valid && !favicon.image.IsEmpty()) {
        item.favicon = favicon.image;
      }
    }
    item.tab = contents->GetWeakPtr();
    found.push_back(std::move(item));
  }
  if (!query.empty()) {
    SortByScore(found);
  }
  Truncate(found, limit);
  Append(out, found);
}

CommandBarModel::Item CommandBarModel::MakeActionItem(
    const Action& action,
    Section section,
    int score,
    std::vector<MatchRange> highlights) {
  Item item;
  item.section = section;
  item.verb = Verb::kRun;
  item.title = GetActionLabel(action, browser_.get());
  item.highlights = std::move(highlights);
  item.icon = action.icon;
  item.score = score;
  item.action_id = action.id;
  if (action.command_id && shortcut_text_) {
    item.shortcut = shortcut_text_.Run(action.command_id);
  }
  return item;
}

void CommandBarModel::AddActions(const std::u16string& query,
                                 size_t limit,
                                 std::vector<Item>& out) {
  std::vector<Item> found;
  for (const Action& action : GetActions()) {
    if (!IsActionAvailable(action, browser_.get())) {
      continue;
    }
    if (query.empty()) {
      found.push_back(MakeActionItem(action, Section::kActions, 0, {}));
      continue;
    }
    const std::u16string label = GetActionLabel(action, browser_.get());
    TextMatch match = MatchText(query, label);
    const int keyword_score =
        MatchKeywords(query, base::ASCIIToUTF16(action.keywords));
    if (!match.matched() && keyword_score == kScoreNone) {
      continue;
    }
    if (match.score >= keyword_score) {
      found.push_back(MakeActionItem(action, Section::kActions, match.score,
                                     std::move(match.ranges)));
    } else {
      found.push_back(
          MakeActionItem(action, Section::kActions, keyword_score, {}));
    }
  }
  SortByScore(found);
  Truncate(found, limit);
  Append(out, found);
}

void CommandBarModel::AddSettings(const std::u16string& query,
                                  std::vector<Item>& out) {
  std::vector<Item> found;
  for (const SettingsEntry& entry : GetSettingsIndex()) {
    Item item;
    item.section = Section::kSettings;
    item.verb = Verb::kOpen;
    item.title = l10n_util::GetStringUTF16(entry.title_id);
    TextMatch match = MatchText(query, item.title);
    const int keyword_score =
        MatchKeywords(query, base::ASCIIToUTF16(entry.keywords));
    if (!match.matched() && keyword_score == kScoreNone) {
      continue;
    }
    if (match.score >= keyword_score) {
      item.score = match.score;
      item.highlights = std::move(match.ranges);
    } else {
      item.score = keyword_score;
    }
    item.secondary = l10n_util::GetStringUTF16(entry.section_id);
    item.icon = &vector_icons::kOrbverseSettingsIcon;
    item.url = GURL(entry.url);
    found.push_back(std::move(item));
  }
  SortByScore(found);
  Truncate(found, kMaxSettings);
  Append(out, found);
}

void CommandBarModel::AddAutocomplete(const std::u16string& query,
                                      std::vector<Item>& history,
                                      std::vector<Item>& bookmarks) {
  if (!autocomplete_) {
    return;
  }
  std::set<GURL> seen;
  for (const AutocompleteMatch& match : autocomplete_->result()) {
    using Type = AutocompleteMatch::Type;
    const bool is_bookmark = match.type == Type::kBookmarkTitle;
    const bool is_history =
        match.type == Type::kHistoryUrl || match.type == Type::kHistoryTitle ||
        match.type == Type::kHistoryBody || match.type == Type::kHistoryKeyword;
    if ((!is_bookmark && !is_history) || !match.destination_url.is_valid() ||
        match.destination_url.SchemeIs("javascript") ||
        seen.contains(match.destination_url)) {
      continue;
    }
    std::vector<Item>& list = is_bookmark ? bookmarks : history;
    if (list.size() >= (is_bookmark ? kMaxBookmarks : kMaxHistory)) {
      continue;
    }
    seen.insert(match.destination_url);
    Item item;
    item.section = is_bookmark ? Section::kBookmarks : Section::kHistory;
    item.verb = Verb::kOpen;
    item.title = match.description.empty() ? match.contents : match.description;
    item.highlights = MatchText(query, item.title).ranges;
    item.secondary = HostFor(match.destination_url);
    item.icon = is_bookmark ? &vector_icons::kOrbverseBookmarkIcon
                            : &vector_icons::kOrbverseHistoryIcon;
    item.score = match.relevance;
    item.url = match.destination_url;
    list.push_back(std::move(item));
  }
}

void CommandBarModel::AddSearchRow(std::vector<Item>& out) {
  TemplateURLService* service =
      TemplateURLServiceFactory::GetForProfile(profile_);
  const TemplateURL* engine =
      service ? service->GetDefaultSearchProvider() : nullptr;
  if (!engine ||
      !engine->url_ref().SupportsReplacement(service->search_terms_data())) {
    return;
  }
  const GURL url(engine->url_ref().ReplaceSearchTerms(
      TemplateURLRef::SearchTermsArgs(text_), service->search_terms_data()));
  if (!url.is_valid()) {
    return;
  }
  Item item;
  item.section = Section::kSearch;
  item.verb = Verb::kOpen;
  item.title = l10n_util::GetStringFUTF16(IDS_ORBVERSE_CMDBAR_SEARCH_FOR,
                                          engine->short_name(), text_);
  item.icon = &vector_icons::kOrbverseSearchIcon;
  item.url = url;
  out.push_back(std::move(item));
}

base::OnceClosure CommandBarModel::TakeActivation(const Item& item,
                                                  OpenMode mode) {
  if (!item.selectable) {
    return base::DoNothing();
  }
  if (!item.action_id.empty()) {
    if (!off_the_record_) {
      RecordRecentAction(*profile_->GetPrefs(), item.action_id);
    }
    return base::BindOnce(&RunActionById, browser_, item.action_id);
  }
  GURL url = item.url;
  if (item.section == Section::kTabs) {
    if (mode == OpenMode::kDefault || !item.tab) {
      return base::BindOnce(&ActivateTab, item.tab);
    }
    url = item.tab->GetLastCommittedURL();
  }
  // Settings pages open next to the current page; history, bookmarks and
  // search replace it, like the address bar. Shift+Enter: new tab.
  // Alt+Enter: split view with the current tab.
  WindowOpenDisposition disposition = WindowOpenDisposition::kCurrentTab;
  if (mode == OpenMode::kSplitView) {
    disposition = WindowOpenDisposition::kNewSplitView;
  } else if (mode == OpenMode::kNewTab || item.section == Section::kSettings ||
             item.section == Section::kTabs) {
    disposition = WindowOpenDisposition::kNewForegroundTab;
  }
  return base::BindOnce(&OpenUrl, browser_, std::move(url), disposition);
}

}  // namespace orbverse::command_bar
