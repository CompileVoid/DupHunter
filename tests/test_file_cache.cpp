#include "duphunter/file_cache.h"
#include <gtest/gtest.h>

#include <filesystem>

namespace fs = std::filesystem;

class FileCacheTest : public ::testing::Test {
protected:
  duphunter::FileCache cache_{":memory:"};
};

TEST_F(FileCacheTest, LookupMissingReturnsNullopt) {
  EXPECT_FALSE(cache_.lookup("C:/nonexistent/file.txt").has_value());
}

TEST_F(FileCacheTest, StoreAndLookup) {
  duphunter::CacheEntry entry{1024, 1690000000, 0xDEADBEEFULL};
  cache_.store("C:/test/file.txt", entry);

  auto result = cache_.lookup("C:/test/file.txt");
  ASSERT_TRUE(result.has_value());
  EXPECT_EQ(result->size_bytes, 1024u);
  EXPECT_EQ(result->mtime, 1690000000);
  EXPECT_EQ(result->hash, 0xDEADBEEFULL);
}

TEST_F(FileCacheTest, UpsertReplacesEntry) {
  cache_.store("C:/test/file.txt", {1024, 100, 111});
  cache_.store("C:/test/file.txt", {2048, 200, 222});

  auto result = cache_.lookup("C:/test/file.txt");
  ASSERT_TRUE(result.has_value());
  EXPECT_EQ(result->size_bytes, 2048u);
  EXPECT_EQ(result->mtime, 200);
  EXPECT_EQ(result->hash, 222u);
  EXPECT_EQ(cache_.entry_count(), 1);
}

TEST_F(FileCacheTest, BigHashRoundTrip) {
  constexpr std::uint64_t big_hash = 0xFFFFFFFFFFFFFFFFULL;
  cache_.store("C:/test/big.txt", {1, 1, big_hash});

  auto result = cache_.lookup("C:/test/big.txt");
  ASSERT_TRUE(result.has_value());
  EXPECT_EQ(result->hash, big_hash);
}

TEST_F(FileCacheTest, TransactionRollback) {
  cache_.begin_transaction();
  cache_.store("C:/test/ghost.txt", {1, 1, 1});
  cache_.rollback();
  EXPECT_FALSE(cache_.lookup("C:/test/ghost.txt").has_value());
}

TEST_F(FileCacheTest, TransactionCommit) {
  cache_.begin_transaction();
  cache_.store("C:/test/real.txt", {1, 1, 1});
  cache_.commit();
  EXPECT_TRUE(cache_.lookup("C:/test/real.txt").has_value());
}

TEST(FileCachePersistence, SurvivesReopen) {
  fs::path db_path = fs::temp_directory_path() / "duphunter_cache_test.db";
  fs::remove(db_path);

  {
    duphunter::FileCache cache(db_path);
    cache.store("C:/test/persist.txt", {512, 999, 777});
  }

  {
    duphunter::FileCache cache(db_path);
    auto result = cache.lookup("C:/test/persist.txt");
    ASSERT_TRUE(result.has_value());
    EXPECT_EQ(result->hash, 777u);
  }

  fs::remove(db_path);
}