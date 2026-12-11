#include <gtest/gtest.h>

#include "duphunter/file_cache.h"
#include "duphunter/path_utf8.h"

#include <filesystem>

namespace fs = std::filesystem;

TEST(PathUtf8Test, RoundTripCyrillic) {
  const fs::path original =
      fs::temp_directory_path() /
      fs::path(u8"\u0442\u0435\u0441\u0442_\u043A\u043E\u043F\u0438\u044F.bin");

  const std::string u8 = duphunter::to_utf8(original);
  EXPECT_EQ(u8.find('?'), std::string::npos);
  EXPECT_EQ(duphunter::from_utf8(u8), original);
}

TEST(PathUtf8Test, CacheKeysDoNotCollideOnCyrillic) {
  duphunter::FileCache cache(":memory:");
  const fs::path a(u8"\u043A\u043E\u043F\u0438\u044F.bin");
  const fs::path b(u8"\u043A\u043E\u043F\u0438\u0439.bin");

  cache.store(a, duphunter::CacheEntry{10, 111, 0xAAAA});
  cache.store(b, duphunter::CacheEntry{10, 111, 0xBBBB});

  const auto ea = cache.lookup(a);
  const auto eb = cache.lookup(b);
  ASSERT_TRUE(ea.has_value());
  ASSERT_TRUE(eb.has_value());
  EXPECT_EQ(ea->hash, 0xAAAAu);
  EXPECT_EQ(eb->hash, 0xBBBBu);
}

TEST(PathUtf8Test, CacheFileWithCyrillicName) {
  const fs::path dir = fs::temp_directory_path() / "dh_utf8_db";
  fs::remove_all(dir);
  fs::create_directories(dir);
  const fs::path db = dir / fs::path(u8"\u043A\u044D\u0448.db");

  {
    duphunter::FileCache cache(db);
    cache.store(fs::path(u8"\u0444\u0430\u0439\u043B.bin"),
                duphunter::CacheEntry{1, 2, 0x1234});
    EXPECT_EQ(cache.entry_count(), 1);
    EXPECT_TRUE(fs::exists(db));
  }
  {
    duphunter::FileCache cache(db);
    const auto e = cache.lookup(fs::path(u8"\u0444\u0430\u0439\u043B.bin"));
    ASSERT_TRUE(e.has_value());
    EXPECT_EQ(e->hash, 0x1234u);
  }
  fs::remove_all(dir);
}