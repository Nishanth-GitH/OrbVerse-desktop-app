// Copyright (c) 2026 The ORBVERSE Project. All rights reserved.
// Proprietary and confidential. Use, copying or distribution requires
// written permission. See the LICENSE file.

#include "chrome/browser/orbverse/workspaces/workspace_json.h"

#include <string>

#include "base/json/json_reader.h"
#include "base/json/json_writer.h"
#include "base/strings/string_number_conversions.h"
#include "base/strings/utf_string_conversions.h"
#include "testing/gtest/include/gtest/gtest.h"
#include "url/gurl.h"

namespace orbverse::workspaces {
namespace {

Workspace MakeWorkspace(const std::u16string& name, int tabs) {
  Workspace workspace;
  workspace.id = base::Uuid::GenerateRandomV4();
  workspace.name = name;
  for (int i = 0; i < tabs; ++i) {
    WorkspaceTab tab;
    tab.url = GURL("https://example.com/" + base::NumberToString(i));
    tab.title = u"Tab " + base::NumberToString16(i);
    tab.navigations.push_back(MakeNavigationEntry(tab.url, tab.title));
    workspace.tabs.push_back(tab);
  }
  return workspace;
}

std::string ExportFile(const std::string& workspaces_json,
                       int version = 1,
                       const std::string& format = "orbverse.workspaces") {
  return "{\"format\":\"" + format + "\",\"version\":" +
         base::NumberToString(version) + ",\"workspaces\":" + workspaces_json +
         "}";
}

TEST(WorkspaceJsonTest, StoreRoundTripKeepsNavigationsAndGroups) {
  StoreData data;
  Workspace workspace = MakeWorkspace(u"Home", 3);
  workspace.tabs[0].pinned = true;
  workspace.groups.push_back({"g0", u"Trip", tab_groups::TabGroupColorId::kBlue,
                              /*collapsed=*/true});
  workspace.tabs[1].group_key = "g0";
  workspace.tabs[2].group_key = "g0";
  workspace.tabs[2].navigations.push_back(
      MakeNavigationEntry(GURL("https://example.com/next"), u"Next"));
  workspace.tabs[2].current_navigation_index = 1;
  workspace.active_tab_index = 2;
  data.workspaces.push_back(workspace);
  data.pending_switch = PendingSwitch{workspace.id, workspace.id,
                                      base::Time::Now()};

  base::DictValue value = StoreToValue(data);
  StoreData out;
  ASSERT_EQ(StoreParseResult::kOk, StoreFromValue(base::Value(value.Clone()),
                                                  &out));
  ASSERT_EQ(1u, out.workspaces.size());
  const Workspace& read = out.workspaces[0];
  EXPECT_EQ(workspace.id, read.id);
  EXPECT_EQ(u"Home", read.name);
  ASSERT_EQ(3u, read.tabs.size());
  EXPECT_TRUE(read.tabs[0].pinned);
  EXPECT_EQ("g0", read.tabs[1].group_key);
  ASSERT_EQ(2u, read.tabs[2].navigations.size());
  EXPECT_EQ(1, read.tabs[2].current_navigation_index);
  EXPECT_EQ(GURL("https://example.com/next"),
            read.tabs[2].navigations[1].virtual_url());
  ASSERT_EQ(1u, read.groups.size());
  EXPECT_EQ(tab_groups::TabGroupColorId::kBlue, read.groups[0].color);
  EXPECT_TRUE(read.groups[0].collapsed);
  EXPECT_EQ(2, read.active_tab_index);
  EXPECT_TRUE(out.pending_switch.has_value());
}

TEST(WorkspaceJsonTest, StoreFromNewerVersionIsNotRead) {
  base::DictValue root;
  root.Set("format", kStoreFormat);
  root.Set("version", kStoreVersion + 1);
  root.Set("workspaces", base::DictValue());
  StoreData out;
  EXPECT_EQ(StoreParseResult::kNewerVersion,
            StoreFromValue(base::Value(std::move(root)), &out));
  EXPECT_TRUE(out.workspaces.empty());
}

TEST(WorkspaceJsonTest, StoreWithBadPickleFallsBackToUrl) {
  StoreData data;
  data.workspaces.push_back(MakeWorkspace(u"Work", 1));
  base::DictValue value = StoreToValue(data);
  base::DictValue* entry = value.FindDict("workspaces")
                               ->FindDict(data.workspaces[0].id
                                              .AsLowercaseString());
  ASSERT_TRUE(entry);
  base::ListValue* tabs = entry->FindList("tabs");
  ASSERT_TRUE(tabs);
  (*tabs)[0].GetDict().Set("navs", "not base64 !!");
  StoreData out;
  ASSERT_EQ(StoreParseResult::kOk,
            StoreFromValue(base::Value(std::move(value)), &out));
  ASSERT_EQ(1u, out.workspaces[0].tabs.size());
  EXPECT_TRUE(out.workspaces[0].tabs[0].navigations.empty());
  EXPECT_EQ(GURL("https://example.com/0"), out.workspaces[0].tabs[0].url);
}

TEST(WorkspaceJsonTest, ExportHasNoHistory) {
  Workspace workspace = MakeWorkspace(u"Trip", 2);
  std::string json = ExportToJson({&workspace}, base::Time::Now(), "test");
  EXPECT_EQ(std::string::npos, json.find("navs"));
  ImportOutcome outcome = ParseImport(json, ImportContext());
  ASSERT_EQ(ImportStatus::kOk, outcome.status);
  ASSERT_EQ(1u, outcome.workspaces.size());
  EXPECT_EQ(2u, outcome.workspaces[0].tabs.size());
}

TEST(WorkspaceJsonTest, ImportRejectsBadFiles) {
  EXPECT_EQ(ImportStatus::kNotJson,
            ParseImport("{not json", ImportContext()).status);
  EXPECT_EQ(ImportStatus::kWrongFormat,
            ParseImport(ExportFile("[]", 1, "other"), ImportContext()).status);
  EXPECT_EQ(ImportStatus::kNewerVersion,
            ParseImport(ExportFile("[]", 2), ImportContext()).status);
  EXPECT_EQ(ImportStatus::kInvalid,
            ParseImport(ExportFile("[1]"), ImportContext()).status);
  EXPECT_EQ(ImportStatus::kNothingToImport,
            ParseImport(ExportFile("[]"), ImportContext()).status);
  EXPECT_EQ(ImportStatus::kTooLarge,
            ParseImport(std::string(kMaxImportFileSize + 1, ' '),
                        ImportContext())
                .status);
}

TEST(WorkspaceJsonTest, ImportFiltersUrls) {
  ImportOutcome outcome = ParseImport(
      ExportFile("[{\"name\":\"A\",\"tabs\":["
                 "{\"url\":\"javascript:alert(1)\"},"
                 "{\"url\":\"data:text/html,x\"},"
                 "{\"url\":\"chrome://crash\"},"
                 "{\"url\":\"chrome-extension://abc/page.html\"},"
                 "{\"url\":\"about:blank\"},"
                 "{\"url\":\"https://example.com/\"}]}]"),
      ImportContext());
  ASSERT_EQ(ImportStatus::kOk, outcome.status);
  EXPECT_EQ(4u, outcome.skipped_tabs);
  ASSERT_EQ(2u, outcome.workspaces[0].tabs.size());
  // A missing title becomes the host.
  EXPECT_EQ(u"example.com", outcome.workspaces[0].tabs[1].title);
}

TEST(WorkspaceJsonTest, ImportCapsTabs) {
  std::string tabs = "[";
  for (size_t i = 0; i < kMaxTabsPerWorkspace + 1; ++i) {
    tabs += (i ? "," : "") + std::string("{\"url\":\"https://e.com/\"}");
  }
  tabs += "]";
  ImportOutcome outcome = ParseImport(
      ExportFile("[{\"name\":\"Big\",\"tabs\":" + tabs + "}]"),
      ImportContext());
  ASSERT_EQ(ImportStatus::kOk, outcome.status);
  EXPECT_EQ(kMaxTabsPerWorkspace, outcome.workspaces[0].tabs.size());
  EXPECT_EQ(1u, outcome.skipped_tabs);
}

TEST(WorkspaceJsonTest, ImportFixesGroupsNamesAndIds) {
  ImportContext context;
  const base::Uuid taken = base::Uuid::GenerateRandomV4();
  context.existing_ids.insert(taken);
  context.existing_names.insert(u"Work");
  ImportOutcome outcome = ParseImport(
      ExportFile("[{\"id\":\"" + taken.AsLowercaseString() +
                 "\",\"name\":\"  Work\\u0007 \",\"active_tab\":9,"
                 "\"groups\":[{\"key\":\"g0\",\"title\":\"G\","
                 "\"color\":\"magenta\"}],"
                 "\"tabs\":[{\"url\":\"https://a.com/\",\"pinned\":true,"
                 "\"group\":\"g0\"},"
                 "{\"url\":\"https://b.com/\",\"group\":\"unknown\"}]},"
                 "{\"name\":\"\",\"tabs\":[{\"url\":\"https://c.com/\"}]}]"),
      context);
  ASSERT_EQ(ImportStatus::kOk, outcome.status);
  ASSERT_EQ(2u, outcome.workspaces.size());
  const Workspace& first = outcome.workspaces[0];
  EXPECT_NE(taken, first.id);
  EXPECT_TRUE(first.id.is_valid());
  EXPECT_EQ(u"Work (2)", first.name);
  EXPECT_FALSE(first.tabs[0].group_key.has_value());
  EXPECT_FALSE(first.tabs[1].group_key.has_value());
  EXPECT_TRUE(first.groups.empty());
  EXPECT_EQ(1, first.active_tab_index);
  EXPECT_EQ(u"Imported workspace", outcome.workspaces[1].name);
}

TEST(WorkspaceJsonTest, ImportKeepsActiveTabWhenPinnedTabsMoveFirst) {
  // The pinned tab is listed last; it moves to the front and the active tab
  // (b.com) stays active.
  ImportOutcome outcome = ParseImport(
      ExportFile("[{\"name\":\"W\",\"active_tab\":1,\"tabs\":["
                 "{\"url\":\"https://a.com/\"},"
                 "{\"url\":\"https://b.com/\"},"
                 "{\"url\":\"https://c.com/\",\"pinned\":true}]}]"),
      ImportContext());
  ASSERT_EQ(ImportStatus::kOk, outcome.status);
  const Workspace& workspace = outcome.workspaces[0];
  ASSERT_EQ(3u, workspace.tabs.size());
  EXPECT_TRUE(workspace.tabs[0].pinned);
  EXPECT_EQ(GURL("https://c.com/"), workspace.tabs[0].url);
  EXPECT_EQ(2, workspace.active_tab_index);
  EXPECT_EQ(GURL("https://b.com/"),
            workspace.tabs[workspace.active_tab_index].url);
}

TEST(WorkspaceJsonTest, ImportRespectsRoom) {
  ImportContext context;
  context.room = 1;
  ImportOutcome outcome = ParseImport(
      ExportFile("[{\"name\":\"A\",\"tabs\":[{\"url\":\"https://a.com/\"}]},"
                 "{\"name\":\"B\",\"tabs\":[{\"url\":\"https://b.com/\"}]}]"),
      context);
  ASSERT_EQ(ImportStatus::kOk, outcome.status);
  EXPECT_EQ(1u, outcome.workspaces.size());
  EXPECT_EQ(1u, outcome.skipped_workspaces);
  context.room = 0;
  EXPECT_EQ(ImportStatus::kNoRoom,
            ParseImport(ExportFile("[]"), context).status);
}

TEST(WorkspaceJsonTest, SanitizeName) {
  EXPECT_EQ(u"Home", SanitizeName(u"  Ho\u0001me \n"));
  EXPECT_EQ(kMaxNameLength, SanitizeName(std::u16string(200, u'a')).size());
  EXPECT_EQ(u"", SanitizeName(u"   "));
}

TEST(WorkspaceJsonTest, NormalizeKeepsGroupsContiguous) {
  Workspace workspace = MakeWorkspace(u"W", 3);
  workspace.groups.push_back({"g0", u"", tab_groups::TabGroupColorId::kRed,
                              false});
  workspace.tabs[0].group_key = "g0";
  workspace.tabs[2].group_key = "g0";
  Normalize(workspace);
  EXPECT_EQ("g0", workspace.tabs[0].group_key);
  EXPECT_FALSE(workspace.tabs[2].group_key.has_value());
}

}  // namespace
}  // namespace orbverse::workspaces
