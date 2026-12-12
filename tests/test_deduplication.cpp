#include "duphunter/deduplication.h"
#include <filesystem>
#include <fstream>
#include <gtest/gtest.h>

namespace fs = std::filesystem;

static void create_file(const fs::path &path, std::string_view content) {
  std::ofstream ofs(path, std::ios::binary);
  ofs.write(content.data(), static_cast<std::streamsize>(content.size()));
}

TEST(DeduplicationTest, FindsExactDuplicates) {
  fs::path test_dir = fs::temp_directory_path() / "duphunter_test_dedup_exact";
  fs::remove_all(test_dir);
  fs::create_directories(test_dir);

  std::string content = "This is a duplicate file content for testing";
  create_file(test_dir / "file1.txt", content);
  create_file(test_dir / "file2.txt", content);
  create_file(test_dir / "file3.txt", "Different content");

  duphunter::ScanOptions scan_options;
  scan_options.root_path = test_dir;
  duphunter::ScanResult scan_result = duphunter::scan_directory(scan_options);

  duphunter::DeduplicationOptions dedup_options;
  duphunter::DeduplicationResult result =
      duphunter::find_duplicates(scan_result, dedup_options);

  EXPECT_EQ(result.groups.size(), 1);
  EXPECT_EQ(result.groups[0].files.size(), 2);
  EXPECT_EQ(result.total_duplicates_found, 2);

  EXPECT_GT(result.total_potential_savings, 0);

  // TEARDOWN
  fs::remove_all(test_dir);
}

TEST(DeduplicationTest, NoDuplicatesWhenAllUnique) {
  fs::path test_dir = fs::temp_directory_path() / "duphunter_test_dedup_unique";
  fs::remove_all(test_dir);
  fs::create_directories(test_dir);

  // Создаём файлы с уникальным содержимым
  create_file(test_dir / "file1.txt", "Content A");
  create_file(test_dir / "file2.txt", "Content B");
  create_file(test_dir / "file3.txt", "Content C");

  duphunter::ScanOptions scan_options;
  scan_options.root_path = test_dir;
  duphunter::ScanResult scan_result = duphunter::scan_directory(scan_options);

  duphunter::DeduplicationResult result =
      duphunter::find_duplicates(scan_result);

  EXPECT_EQ(result.groups.size(), 0);
  EXPECT_EQ(result.total_duplicates_found, 0);

  fs::remove_all(test_dir);
}

TEST(DeduplicationTest, SameSizeDifferentContent) {
  fs::path test_dir =
      fs::temp_directory_path() / "duphunter_test_dedup_same_size";
  fs::remove_all(test_dir);
  fs::create_directories(test_dir);

  create_file(test_dir / "file1.txt", "AAAA");
  create_file(test_dir / "file2.txt", "BBBB");

  duphunter::ScanOptions scan_options;
  scan_options.root_path = test_dir;
  duphunter::ScanResult scan_result = duphunter::scan_directory(scan_options);

  duphunter::DeduplicationResult result =
      duphunter::find_duplicates(scan_result);

  EXPECT_EQ(result.groups.size(), 0);

  fs::remove_all(test_dir);
}

TEST(DeduplicationTest, PartialHashCollisionResolvedByFullHash) {
  fs::path test_dir =
      fs::temp_directory_path() / "duphunter_test_dedup_collision";
  fs::remove_all(test_dir);
  fs::create_directories(test_dir);

  std::string prefix(5000, 'X');
  create_file(test_dir / "file1.txt", prefix + "END1");
  create_file(test_dir / "file2.txt", prefix + "END2");

  duphunter::ScanOptions scan_options;
  scan_options.root_path = test_dir;
  duphunter::ScanResult scan_result = duphunter::scan_directory(scan_options);

  duphunter::DeduplicationOptions dedup_options;
  dedup_options.partial_hash_size = 4096;

  duphunter::DeduplicationResult result =
      duphunter::find_duplicates(scan_result, dedup_options);

  EXPECT_EQ(result.groups.size(), 0);

  fs::remove_all(test_dir);
}

TEST(DeduplicationTest, ParallelHashingMatchesSequential) {
  fs::path test_dir = fs::temp_directory_path() / "duphunter_test_parallel";
  fs::remove_all(test_dir);
  fs::create_directories(test_dir);

  for (int i = 0; i < 50; ++i) {
    std::string content = "content_for_group_" + std::to_string(i) +
                          "_with_some_extra_data_to_make_it_longer";
    create_file(test_dir / ("a_" + std::to_string(i) + ".txt"), content);
    create_file(test_dir / ("b_" + std::to_string(i) + ".txt"), content);
  }

  duphunter::ScanOptions scan_opts;
  scan_opts.root_path = test_dir;
  auto scan_result = duphunter::scan_directory(scan_opts);

  duphunter::DeduplicationOptions seq_opts;
  seq_opts.max_threads = 1;
  auto seq_result = duphunter::find_duplicates(scan_result, seq_opts);

  duphunter::DeduplicationOptions par_opts;
  par_opts.max_threads = 4;
  auto par_result = duphunter::find_duplicates(scan_result, par_opts);

  EXPECT_EQ(seq_result.groups.size(), par_result.groups.size());
  EXPECT_EQ(seq_result.total_duplicates_found,
            par_result.total_duplicates_found);
  EXPECT_EQ(seq_result.total_potential_savings,
            par_result.total_potential_savings);

  fs::remove_all(test_dir);
}

TEST(DeduplicationTest, CacheHitSkipsRehash) {
  fs::path dir = fs::temp_directory_path() / "dh_cache_hit";
  fs::remove_all(dir);
  fs::create_directories(dir);
  for (int i = 0; i < 10; ++i) {
    std::string c = "group_content_" + std::to_string(i);
    create_file(dir / ("a" + std::to_string(i) + ".txt"), c);
    create_file(dir / ("b" + std::to_string(i) + ".txt"), c);
  }
  duphunter::ScanOptions so;
  so.root_path = dir;
  auto scan = duphunter::scan_directory(so);

  duphunter::FileCache cache(":memory:");
  duphunter::DeduplicationOptions opts;
  opts.cache = &cache;

  auto r1 = duphunter::find_duplicates(scan, opts);
  EXPECT_EQ(r1.cache_hits, 0u);
  EXPECT_GT(r1.cache_misses, 0u);

  auto r2 = duphunter::find_duplicates(scan, opts);
  EXPECT_EQ(r2.cache_misses, 0u);
  EXPECT_EQ(r2.cache_hits, r1.cache_misses);
  EXPECT_EQ(r1.groups.size(), r2.groups.size());
  EXPECT_EQ(r1.total_potential_savings, r2.total_potential_savings);

  fs::remove_all(dir);
}

TEST(DeduplicationTest, CacheInvalidatedOnFileChange) {
  fs::path dir = fs::temp_directory_path() / "dh_cache_inval";
  fs::remove_all(dir);
  fs::create_directories(dir);

  const std::string prefix(4096, 'X');
  create_file(dir / "a.txt", prefix + "TAIL");
  create_file(dir / "b.txt", prefix + "TAIL");

  duphunter::ScanOptions so;
  so.root_path = dir;
  duphunter::FileCache cache(":memory:");
  duphunter::DeduplicationOptions opts;
  opts.cache = &cache;

  auto r1 = duphunter::find_duplicates(duphunter::scan_directory(so), opts);
  EXPECT_EQ(r1.groups.size(), 1u);
  EXPECT_EQ(r1.cache_misses, 2u);
  EXPECT_EQ(r1.cache_hits, 0u);

  create_file(dir / "b.txt", prefix + "DIFF");
  fs::last_write_time(dir / "b.txt", fs::last_write_time(dir / "b.txt") +
                                         std::chrono::hours(1));

  auto r2 = duphunter::find_duplicates(duphunter::scan_directory(so), opts);
  EXPECT_EQ(r2.cache_hits, 1u);
  EXPECT_EQ(r2.cache_misses, 1u);
  EXPECT_EQ(r2.groups.size(), 0u);

  fs::remove_all(dir);
}

TEST(DeduplicationTest, UnreadableFilesDoNotFormFalseGroup) {
  const fs::path dir = fs::temp_directory_path() / "dh_ghost";
  fs::remove_all(dir);
  fs::create_directories(dir);

  duphunter::ScanResult sr;
  sr.files = {duphunter::FileEntry{dir / "ghost_a.bin", 4096},
              duphunter::FileEntry{dir / "ghost_b.bin", 4096}};

  duphunter::DeduplicationOptions opts;
  const auto r = duphunter::find_duplicates(sr, opts);

  EXPECT_EQ(r.groups.size(), 0u);
  fs::remove_all(dir);
}

TEST(DeduplicationTest, UnreadableFileDoesNotSpoilRealGroup) {
  const fs::path dir = fs::temp_directory_path() / "dh_ghost2";
  fs::remove_all(dir);
  fs::create_directories(dir);
  create_file(dir / "a.txt", "same");
  create_file(dir / "b.txt", "same");

  duphunter::ScanResult sr;
  sr.files = {duphunter::FileEntry{dir / "a.txt", 4},
              duphunter::FileEntry{dir / "b.txt", 4},
              duphunter::FileEntry{dir / "vanished.txt", 4}};

  duphunter::DeduplicationOptions opts;
  const auto r = duphunter::find_duplicates(sr, opts);

  ASSERT_EQ(r.groups.size(), 1u);
  EXPECT_EQ(r.groups[0].files.size(), 2u);
  fs::remove_all(dir);
}

TEST(DeduplicationTest, WarmCacheSkipsFileReads) {
  fs::path dir = fs::temp_directory_path() / "dh_warm";
  fs::remove_all(dir);
  fs::create_directories(dir);
  create_file(dir / "a.txt", "0123456789");
  create_file(dir / "b.txt", "0123456789");

  duphunter::FileCache cache(":memory:");
  const std::int64_t mtime_a = duphunter::file_mtime(dir / "a.txt");
  const std::int64_t mtime_b = duphunter::file_mtime(dir / "b.txt");  // ← отдельный mtime
  cache.store(dir / "a.txt", {10, mtime_a, 0xAAAA, 0xBBBB});
  cache.store(dir / "b.txt", {10, mtime_b, 0xAAAA, 0xCCCC});

  duphunter::ScanResult sr;
  sr.files = {{dir / "a.txt", 10}, {dir / "b.txt", 10}};

  duphunter::DeduplicationOptions opts;
  opts.cache = &cache;

  const auto r = duphunter::find_duplicates(sr, opts);

  EXPECT_EQ(r.cache_hits, 2);
  EXPECT_EQ(r.cache_misses, 0);
  EXPECT_EQ(r.groups.size(), 1);

  fs::remove_all(dir);
}

TEST(DeduplicationTest, WarmCacheMatchesColdResults) {
  fs::path dir = fs::temp_directory_path() / "dh_warm_eq";
  fs::remove_all(dir);
  fs::create_directories(dir);
  create_file(dir / "d1.txt", "AAAA");
  create_file(dir / "d2.txt", "AAAA");
  create_file(dir / "u1.txt", "BBBB");
  create_file(dir / "u2.txt", "CCCC");

  duphunter::ScanOptions so;
  so.root_path = dir;
  auto scan = duphunter::scan_directory(so);
  duphunter::FileCache cache(":memory:");
  duphunter::DeduplicationOptions opts;
  opts.cache = &cache;

  const auto cold = duphunter::find_duplicates(scan, opts);
  const auto warm = duphunter::find_duplicates(scan, opts);

  EXPECT_EQ(cold.groups.size(), warm.groups.size());
  EXPECT_EQ(cold.total_duplicates_found, warm.total_duplicates_found);
  EXPECT_EQ(cold.total_potential_savings, warm.total_potential_savings);
  EXPECT_EQ(warm.groups.size(), 1u);
  fs::remove_all(dir);
}