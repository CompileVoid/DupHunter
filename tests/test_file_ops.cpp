#include <gtest/gtest.h>

#include "duphunter/file_ops.h"

#include <filesystem>
#include <fstream>

namespace fs = std::filesystem;

namespace {
fs::path fresh_tmp_dir() {
  fs::path dir = fs::temp_directory_path() / "dh_delete_test";
  fs::remove_all(dir);
  fs::create_directories(dir);
  return dir;
}
void create_file(const fs::path& p, const std::string& content) {
  std::ofstream out(p, std::ios::binary);
  out << content;
}
}  // namespace

TEST(FileOpsTest, DeletesExistingFiles) {
  const auto dir = fresh_tmp_dir();
  create_file(dir / "a.txt", "x");
  create_file(dir / "b.txt", "x");
  create_file(dir / "c.txt", "x");

  const auto report = duphunter::delete_files({dir / "a.txt", dir / "b.txt", dir / "c.txt"});

  EXPECT_EQ(report.deleted, 3);
  EXPECT_EQ(report.failed, 0);
  EXPECT_TRUE(report.failures.empty());
  EXPECT_FALSE(fs::exists(dir / "a.txt"));
  EXPECT_FALSE(fs::exists(dir / "c.txt"));
  fs::remove_all(dir);
}

TEST(FileOpsTest, MissingFileCountsAsFailed) {
  const auto dir = fresh_tmp_dir();
  create_file(dir / "real.txt", "x");

  const auto report = duphunter::delete_files({dir / "real.txt", dir / "ghost.txt"});

  EXPECT_EQ(report.deleted, 1);
  EXPECT_EQ(report.failed, 1);
  ASSERT_EQ(report.failures.size(), 1u);
  EXPECT_EQ(report.failures[0], dir / "ghost.txt");
  fs::remove_all(dir);
}

TEST(FileOpsTest, NonEmptyDirectoryIsNotDeleted) {
  const auto dir = fresh_tmp_dir();
  fs::create_directory(dir / "sub");
  create_file(dir / "sub" / "inner.txt", "x");

  const auto report = duphunter::delete_files({dir / "sub"});

  EXPECT_EQ(report.deleted, 0);
  EXPECT_EQ(report.failed, 1);
  EXPECT_TRUE(fs::exists(dir / "sub"));
  fs::remove_all(dir);
}

TEST(FileOpsTest, EmptyListIsNoOp) {
  const auto report = duphunter::delete_files({});
  EXPECT_EQ(report.deleted, 0);
  EXPECT_EQ(report.failed, 0);
}