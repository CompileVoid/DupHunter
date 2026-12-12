#include "duphunter/deduplication.h"

#include "duphunter/cli.h"
#include "duphunter/thread_pool.h"

#include <algorithm>
#include <cstdint>
#include <filesystem>
#include <fstream>
#include <future>
#include <limits>
#include <map>
#include <optional>
#include <unordered_map>
#include <utility>
#include <vector>

namespace {

std::optional<uint64_t>
compute_file_hash(const std::filesystem::path &path,
                  size_t max_bytes = std::numeric_limits<size_t>::max()) {
  std::ifstream file(path, std::ios::binary);
  if (!file.is_open()) {
    return std::nullopt;
  }

  constexpr size_t buffer_size = 64 * 1024;
  std::vector<char> buffer(buffer_size);

  uint64_t hash = 14695981039346656037ULL;
  constexpr uint64_t prime = 1099511628211ULL;

  size_t total_read = 0;
  while (
      file.read(buffer.data(), static_cast<std::streamsize>(buffer.size())) ||
      file.gcount() > 0) {
    size_t bytes_read = static_cast<size_t>(file.gcount());

    if (max_bytes != std::numeric_limits<size_t>::max() &&
        total_read + bytes_read > max_bytes) {
      bytes_read = max_bytes - total_read;
    }

    for (size_t i = 0; i < bytes_read; ++i) {
      hash ^= static_cast<uint64_t>(static_cast<unsigned char>(buffer[i]));
      hash *= prime;
    }

    total_read += bytes_read;

    if (max_bytes != std::numeric_limits<size_t>::max() &&
        total_read >= max_bytes) {
      break;
    }
  }

  return hash;
}

std::optional<uint64_t> compute_partial_hash(const std::filesystem::path &path,
                                             size_t max_bytes) {
  return compute_file_hash(path, max_bytes);
}

std::optional<uint64_t> compute_full_hash(const std::filesystem::path &path) {
  return compute_file_hash(path, std::numeric_limits<size_t>::max());
}

using HashResult = std::pair<duphunter::FileEntry, std::optional<uint64_t>>;

} // namespace

namespace duphunter {

DeduplicationResult find_duplicates(const ScanResult &scan_result,
                                    const DeduplicationOptions &options) {
  DeduplicationResult result;
  result.total_files_scanned = scan_result.files.size();

  ThreadPool pool(std::max<size_t>(1, options.max_threads));

  std::unordered_map<uintmax_t, std::vector<FileEntry>> groups_by_size;
  for (const auto &file : scan_result.files) {
    groups_by_size[file.size_bytes].push_back(file);
  }

  std::vector<std::vector<FileEntry>> size_candidates;
  size_candidates.reserve(groups_by_size.size());
  for (auto &[size, files] : groups_by_size) {
    if (files.size() >= 2) {
      size_candidates.push_back(std::move(files));
    }
  }

  std::map<std::pair<uintmax_t, uint64_t>, std::vector<FileEntry>>
      groups_by_full;
  std::unordered_map<uint64_t, std::vector<FileEntry>> groups_by_partial;
  std::vector<std::pair<FileEntry, std::int64_t>> partial_misses;

  for (const auto &size_group : size_candidates) {
    for (const auto &file : size_group) {
      const std::int64_t mtime = file_mtime(file.path);
      if (options.cache) {
        const auto e = options.cache->lookup(file.path);
        if (e && e->size_bytes == file.size_bytes && e->mtime == mtime) {
          if (e->hash != 0) {
            groups_by_full[{file.size_bytes, e->hash}].push_back(file);
            ++result.cache_hits;
            continue;
          }
          if (e->partial_hash != 0) {
            groups_by_partial[e->partial_hash].push_back(file);
            ++result.cache_hits;
            continue;
          }
        }
      }
      partial_misses.emplace_back(file, mtime);
    }
  }
  result.cache_misses = options.cache ? partial_misses.size() : 0;

  std::vector<std::future<HashResult>> partial_futures;
  partial_futures.reserve(partial_misses.size());
  for (const auto &m : partial_misses) {
    partial_futures.push_back(
        pool.submit([file = m.first,
                     partial_size = options.partial_hash_size]() -> HashResult {
          return {file, compute_partial_hash(file.path, partial_size)};
        }));
  }

  std::unordered_map<std::filesystem::path, uint64_t> partial_hash_map;
  std::optional<CacheTransaction> partial_tx;
  if (options.cache && !partial_misses.empty())
    partial_tx.emplace(*options.cache);
  for (size_t i = 0; i < partial_futures.size(); ++i) {
    auto [file, hash] = partial_futures[i].get();
    if (!hash)
      continue;
    if (options.cache) {
      partial_hash_map[file.path] = *hash;
      options.cache->store(
          file.path,
          CacheEntry{file.size_bytes, partial_misses[i].second, 0, *hash});
    }
    groups_by_partial[*hash].push_back(std::move(file));
  }
  if (partial_tx)
    partial_tx->commit();

  std::vector<std::vector<FileEntry>> partial_hash_candidates;
  partial_hash_candidates.reserve(groups_by_partial.size());
  for (auto &[hash, files] : groups_by_partial) {
    if (files.size() >= 2) {
      partial_hash_candidates.push_back(std::move(files));
    }
  }

  std::vector<FileEntry> full_candidates;
  for (const auto &g : partial_hash_candidates) {
    full_candidates.insert(full_candidates.end(), g.begin(), g.end());
  }

  std::vector<std::pair<FileEntry, std::int64_t>> full_misses;

  for (const auto &f : full_candidates) {
    const std::int64_t mtime = file_mtime(f.path);
    if (options.cache) {
      const auto e = options.cache->lookup(f.path);
      if (e && e->size_bytes == f.size_bytes && e->mtime == mtime &&
          e->hash != 0) {
        groups_by_full[{f.size_bytes, e->hash}].push_back(f);
        ++result.cache_hits;
        continue;
      }
    }
    full_misses.emplace_back(f, mtime);
  }

  std::vector<std::future<HashResult>> full_futures;
  full_futures.reserve(full_misses.size());
  for (const auto &m : full_misses) {
    full_futures.push_back(pool.submit([f = m.first]() -> HashResult {
      return {f, compute_full_hash(f.path)};
    }));
  }

  std::optional<CacheTransaction> full_tx;
  if (options.cache && !full_misses.empty()) {
    full_tx.emplace(*options.cache);
  }

  for (size_t i = 0; i < full_futures.size(); ++i) {
    auto [file, hash] = full_futures[i].get();
    if (!hash)
      continue;
    if (options.cache) {
      const auto it = partial_hash_map.find(file.path);
      const uint64_t partial = (it != partial_hash_map.end()) ? it->second : 0;
      options.cache->store(
          file.path,
          CacheEntry{file.size_bytes, full_misses[i].second, *hash, partial});
    }
    groups_by_full[{file.size_bytes, *hash}].push_back(std::move(file));
  }

  if (full_tx) {
    full_tx->commit();
  }

  for (auto &[key, files] : groups_by_full) {
    if (files.size() < 2)
      continue;
    DuplicateGroup group;
    group.file_size = key.first;
    group.files = std::move(files);
    result.total_duplicates_found += group.files.size();
    result.total_potential_savings += group.potential_savings();
    result.groups.push_back(std::move(group));
  }

  return result;
}

} // namespace duphunter