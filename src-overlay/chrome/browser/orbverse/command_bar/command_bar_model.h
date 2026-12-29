// Copyright (c) 2026 The ORBVERSE Project. All rights reserved.
// Proprietary and confidential. Use, copying or distribution requires
// written permission. See the LICENSE file.

#ifndef CHROME_BROWSER_ORBVERSE_COMMAND_BAR_COMMAND_BAR_MODEL_H_
#define CHROME_BROWSER_ORBVERSE_COMMAND_BAR_COMMAND_BAR_MODEL_H_

#include <memory>
#include <string>
#include <vector>

#include "base/functional/callback.h"
#include "base/memory/raw_ptr.h"
#include "base/memory/weak_ptr.h"
#include "chrome/browser/orbverse/command_bar/command_bar_matcher.h"
#include "components/omnibox/browser/autocomplete_controller.h"
#include "ui/gfx/image/image.h"
#include "url/gurl.h"

class BrowserWindowInterface;
class Profile;

namespace content {
class WebContents;
}

namespace gfx {
struct VectorIcon;
}

namespace orbverse::command_bar {

struct Action;

// Collects the command bar's rows (docs/FEATURES-EXTRAS-PLAN.md 1.2): open
// tabs of the same profile, the action table, the settings index, history and
// bookmarks (an AutocompleteController with the history-quick, history-URL
// and bookmark providers only; never a search or suggest provider, so typing
// sends nothing anywhere), and a last "Search <engine> for ..." row that
// works like Enter in the address bar. Created when the bar opens, destroyed
// when it closes; nothing is kept in between except the "Recent" pref.
class CommandBarModel : public AutocompleteController::Observer {
 public:
  enum class Section {
    kRecent,
    kTabs,
    kActions,
    kSettings,
    kHistory,
    kBookmarks,
    // The last row(s): "No matches" (not selectable) and the search row. No
    // section label.
    kSearch,
  };

  // Word shown on the right of the selected row.
  enum class Verb { kOpen, kSwitch, kRun };

  struct Item {
    Item();
    Item(const Item&);
    Item& operator=(const Item&);
    Item(Item&&);
    Item& operator=(Item&&);
    ~Item();

    Section section = Section::kSearch;
    Verb verb = Verb::kOpen;
    bool selectable = true;
    std::u16string title;
    // Matched characters of `title`, drawn at weight 600.
    std::vector<MatchRange> highlights;
    // Host, settings section... (dim, ellipsised).
    std::u16string secondary;
    // "Ctrl Shift Del" (Geist Mono, dim); empty when there is none.
    std::u16string shortcut;
    // Lucide icon; tabs use `favicon` when the page has one.
    raw_ptr<const gfx::VectorIcon> icon = nullptr;
    gfx::Image favicon;
    int score = 0;

    // What the row opens or runs (one of them is set).
    std::string action_id;
    GURL url;
    base::WeakPtr<content::WebContents> tab;
  };

  // Text of the shortcut for a browser command ("Ctrl Shift Del"), or empty.
  // Supplied by the view (accelerators live in BrowserView).
  using ShortcutTextCallback =
      base::RepeatingCallback<std::u16string(int command_id)>;

  CommandBarModel(BrowserWindowInterface* browser,
                  ShortcutTextCallback shortcut_text,
                  base::RepeatingClosure on_changed);
  CommandBarModel(const CommandBarModel&) = delete;
  CommandBarModel& operator=(const CommandBarModel&) = delete;
  ~CommandBarModel() override;

  // Recomputes the rows for `text` (the whole field). Local sources answer at
  // once; history and bookmarks may follow through `on_changed`.
  void SetQuery(const std::u16string& text);

  const std::vector<Item>& items() const { return items_; }

  // Number of real results (no "No matches" or search row), for the screen
  // reader announcement.
  int result_count() const { return result_count_; }

  enum class OpenMode {
    // Enter: switch to the tab, run the action, open the page.
    kDefault,
    // Shift+Enter: tab, history, bookmark and settings rows in a new tab.
    kNewTab,
    // Alt+Enter: the page next to the current tab in split view.
    kSplitView,
  };

  // Returns a closure that opens or runs `item`; the view runs it after the
  // bar has closed. Actions ignore `mode`. Records "Recent" for actions (not
  // in private windows).
  base::OnceClosure TakeActivation(const Item& item, OpenMode mode);

 private:
  // AutocompleteController::Observer:
  void OnResultChanged(AutocompleteController* controller,
                       bool default_match_changed) override;

  void Rebuild();
  void AddEmptyState(std::vector<Item>& out);
  void AddTabs(const std::u16string& query, size_t limit,
               std::vector<Item>& out);
  void AddActions(const std::u16string& query, size_t limit,
                  std::vector<Item>& out);
  void AddSettings(const std::u16string& query, std::vector<Item>& out);
  void AddAutocomplete(const std::u16string& query,
                       std::vector<Item>& history,
                       std::vector<Item>& bookmarks);
  void AddSearchRow(std::vector<Item>& out);
  Item MakeActionItem(const Action& action, Section section, int score,
                      std::vector<MatchRange> highlights);

  base::WeakPtr<BrowserWindowInterface> browser_;
  raw_ptr<Profile> profile_;
  const bool off_the_record_;
  ShortcutTextCallback shortcut_text_;
  base::RepeatingClosure on_changed_;

  // Whole field text and the text after the optional leading '>'.
  std::u16string text_;
  std::u16string query_;
  bool actions_only_ = false;

  std::unique_ptr<AutocompleteController> autocomplete_;
  std::vector<Item> items_;
  int result_count_ = 0;
};

}  // namespace orbverse::command_bar

#endif  // CHROME_BROWSER_ORBVERSE_COMMAND_BAR_COMMAND_BAR_MODEL_H_
