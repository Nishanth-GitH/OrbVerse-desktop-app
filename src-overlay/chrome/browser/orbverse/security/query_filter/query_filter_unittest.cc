// Copyright (c) 2026 The ORBVERSE Project. All rights reserved.
// Proprietary and confidential. Use, copying or distribution requires
// written permission. See the LICENSE file.

#include "chrome/browser/orbverse/security/query_filter/query_filter.h"

#include <optional>

#include "testing/gtest/include/gtest/gtest.h"
#include "url/gurl.h"

namespace orbverse::query_filter {

namespace {

std::string Strip(const char* url, bool strip_utm = false) {
  std::optional<GURL> result = StripTrackingParams(GURL(url), strip_utm);
  return result ? result->spec() : std::string("unchanged");
}

}  // namespace

TEST(OrbverseQueryFilterTest, RemovesClickIds) {
  EXPECT_EQ("https://example.com/?x=1",
            Strip("https://example.com/?fbclid=abc&x=1"));
  EXPECT_EQ("https://example.com/", Strip("https://example.com/?gclid=1"));
  EXPECT_EQ("https://example.com/p?a=1&b=2#frag",
            Strip("https://example.com/p?a=1&msclkid=z&b=2#frag"));
}

TEST(OrbverseQueryFilterTest, KeepsOtherParams) {
  EXPECT_EQ("unchanged", Strip("https://example.com/?q=fbclid"));
  EXPECT_EQ("unchanged", Strip("https://example.com/?FBCLID=1"));
  EXPECT_EQ("unchanged", Strip("https://example.com/?utm_source=x"));
  EXPECT_EQ("unchanged", Strip("https://example.com/"));
  EXPECT_EQ("unchanged", Strip("ftp://example.com/?fbclid=1"));
}

TEST(OrbverseQueryFilterTest, UtmOnlyInStrict) {
  EXPECT_EQ("https://example.com/?id=3",
            Strip("https://example.com/?utm_source=a&id=3&utm_medium=b",
                  /*strip_utm=*/true));
}

TEST(OrbverseQueryFilterTest, SiteScopedParams) {
  EXPECT_EQ("https://x.com/a", Strip("https://x.com/a?ref_src=twsrc"));
  EXPECT_EQ("unchanged", Strip("https://example.com/a?ref_src=twsrc"));
}

}  // namespace orbverse::query_filter
