// Copyright (c) 2026 The ORBVERSE Project. All rights reserved.
// Proprietary and confidential. Use, copying or distribution requires
// written permission. See the LICENSE file.

#include "chrome/browser/orbverse/importer/chromium_importer.h"

#include <string>
#include <vector>

#include "base/files/file_path.h"
#include "base/files/file_util.h"
#include "base/files/scoped_temp_dir.h"
#include "components/user_data_importer/common/importer_data_types.h"
#include "sql/database.h"
#include "sql/statement.h"
#include "testing/gtest/include/gtest/gtest.h"

namespace orbverse::importer {
namespace {

// A trimmed Chrome "Bookmarks" file: one bar link, one bar folder with a
// link, an empty folder under Other bookmarks, a mobile link, and an entry
// with a bad URL that must be skipped.
constexpr char kBookmarksJson[] = R"({
  "checksum": "0",
  "roots": {
    "bookmark_bar": {
      "name": "Bookmarks bar", "type": "folder",
      "children": [
        {"type": "url", "name": "Example", "url": "https://example.com/",
         "date_added": "13300000000000000"},
        {"type": "folder", "name": "News", "children": [
          {"type": "url", "name": "Paper", "url": "https://news.example/"}
        ]},
        {"type": "url", "name": "Broken", "url": "not a url"}
      ]
    },
    "other": {
      "name": "Other bookmarks", "type": "folder",
      "children": [ {"type": "folder", "name": "Empty", "children": []} ]
    },
    "synced": {
      "name": "Mobile bookmarks", "type": "folder",
      "children": [ {"type": "url", "name": "Phone",
                     "url": "https://m.example/"} ]
    }
  },
  "version": 1
})";

TEST(OrbverseChromiumImporterTest, ParsesBookmarks) {
  std::vector<user_data_importer::ImportedBookmarkEntry> entries;
  ASSERT_TRUE(internal::ParseBookmarksJson(kBookmarksJson, &entries));
  ASSERT_EQ(4u, entries.size());

  EXPECT_TRUE(entries[0].in_toolbar);
  EXPECT_FALSE(entries[0].is_folder);
  EXPECT_EQ(GURL("https://example.com/"), entries[0].url);
  ASSERT_EQ(1u, entries[0].path.size());
  EXPECT_EQ(u"Bookmarks bar", entries[0].path[0]);

  EXPECT_EQ(u"Paper", entries[1].title);
  ASSERT_EQ(2u, entries[1].path.size());
  EXPECT_EQ(u"News", entries[1].path[1]);

  EXPECT_TRUE(entries[2].is_folder);
  EXPECT_FALSE(entries[2].in_toolbar);
  EXPECT_EQ(u"Empty", entries[2].title);
  EXPECT_TRUE(entries[2].path.empty());

  EXPECT_FALSE(entries[3].in_toolbar);
  ASSERT_EQ(1u, entries[3].path.size());
  EXPECT_EQ(u"Mobile bookmarks", entries[3].path[0]);
}

TEST(OrbverseChromiumImporterTest, RejectsNonBookmarksJson) {
  std::vector<user_data_importer::ImportedBookmarkEntry> entries;
  EXPECT_FALSE(internal::ParseBookmarksJson("{\"version\": 1}", &entries));
  EXPECT_FALSE(internal::ParseBookmarksJson("not json", &entries));
  EXPECT_TRUE(entries.empty());
}

// Builds a tiny History database with Chrome's `urls` columns.
void WriteHistoryFixture(const base::FilePath& path) {
  sql::Database db(sql::DatabaseOptions(), "Test");
  ASSERT_TRUE(db.Open(path));
  ASSERT_TRUE(
      db.Execute("CREATE TABLE urls(id INTEGER PRIMARY KEY, url LONGVARCHAR, "
                 "title LONGVARCHAR, visit_count INTEGER, typed_count INTEGER, "
                 "last_visit_time INTEGER, hidden INTEGER)"));
  ASSERT_TRUE(
      db.Execute("INSERT INTO urls(url, title, visit_count, typed_count, "
                 "last_visit_time, hidden) VALUES "
                 "('https://a.example/', 'A', 3, 1, 13300000000000000, 0), "
                 "('https://b.example/', 'B', 1, 0, 13300000000000001, 0), "
                 "('https://frame.example/', 'F', 1, 0, 13300000000000002, 1), "
                 "('chrome://settings/', 'S', 4, 0, 13300000000000003, 0)"));
}

TEST(OrbverseChromiumImporterTest, ReadsHistoryCopy) {
  base::ScopedTempDir profile_dir;
  base::ScopedTempDir temp_dir;
  ASSERT_TRUE(profile_dir.CreateUniqueTempDir());
  ASSERT_TRUE(temp_dir.CreateUniqueTempDir());
  const base::FilePath source =
      profile_dir.GetPath().Append(FILE_PATH_LITERAL("History"));
  WriteHistoryFixture(source);
  std::string before;
  ASSERT_TRUE(base::ReadFileToString(source, &before));

  const base::FilePath copy = internal::CopyDatabase(
      profile_dir.GetPath(), FILE_PATH_LITERAL("History"), temp_dir.GetPath());
  ASSERT_FALSE(copy.empty());

  history::URLRows rows;
  EXPECT_EQ(ItemResult::kOk, internal::ReadHistoryDatabase(copy, &rows));
  // Hidden rows and non-web schemes are left out; most recent first.
  ASSERT_EQ(2u, rows.size());
  EXPECT_EQ(GURL("https://b.example/"), rows[0].url());
  EXPECT_EQ(u"A", rows[1].title());
  EXPECT_EQ(3, rows[1].visit_count());

  // The source is untouched.
  std::string after;
  ASSERT_TRUE(base::ReadFileToString(source, &after));
  EXPECT_EQ(before, after);
}

TEST(OrbverseChromiumImporterTest, MissingFilesFailGracefully) {
  base::ScopedTempDir dir;
  ASSERT_TRUE(dir.CreateUniqueTempDir());
  EXPECT_TRUE(internal::CopyDatabase(
                  dir.GetPath(), FILE_PATH_LITERAL("History"), dir.GetPath())
                  .empty());
  EXPECT_TRUE(
      DetectProfilesInUserDataDir(ChromiumBrowser::kChrome, dir.GetPath())
          .empty());

  ChromiumSourceProfile profile;
  profile.user_data_dir = dir.GetPath();
  profile.profile_dir = dir.GetPath().Append(FILE_PATH_LITERAL("Default"));
  EXPECT_EQ(ItemResult::kFailed,
            ReadChromiumItem(profile, user_data_importer::FAVORITES).result);
  EXPECT_EQ(ItemResult::kLocked,
            ReadChromiumItem(profile, user_data_importer::HISTORY).result);
}

TEST(OrbverseChromiumImporterTest, DetectsProfilesFromLocalState) {
  base::ScopedTempDir dir;
  ASSERT_TRUE(dir.CreateUniqueTempDir());
  const base::FilePath user_data = dir.GetPath();
  ASSERT_TRUE(
      base::WriteFile(user_data.Append(FILE_PATH_LITERAL("Local State")),
                      R"({"profile": {"last_used": "Profile 1", "info_cache": {
            "Default": {"name": "Person 1"},
            "Profile 1": {"name": "Work"},
            "..": {"name": "Escape"}}}})"));
  for (const char* name : {"Default", "Profile 1"}) {
    const base::FilePath profile = user_data.AppendASCII(name);
    ASSERT_TRUE(base::CreateDirectory(profile));
    ASSERT_TRUE(base::WriteFile(profile.Append(FILE_PATH_LITERAL("Bookmarks")),
                                kBookmarksJson));
  }

  std::vector<ChromiumSourceProfile> profiles =
      DetectProfilesInUserDataDir(ChromiumBrowser::kEdge, user_data);
  ASSERT_EQ(2u, profiles.size());
  EXPECT_EQ("Work", profiles[0].profile_name);  // Last used first.
  EXPECT_EQ("Person 1", profiles[1].profile_name);
  EXPECT_EQ(user_data_importer::FAVORITES, profiles[1].items);
  EXPECT_EQ(
      ItemResult::kOk,
      ReadChromiumItem(profiles[1], user_data_importer::FAVORITES).result);
}

}  // namespace
}  // namespace orbverse::importer
