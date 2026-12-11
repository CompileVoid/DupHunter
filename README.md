# DupHunter

[![CI](https://github.com/CompileVoid/DupHunter/actions/workflows/ci.yml/badge.svg)](https://github.com/CompileVoid/DupHunter/actions/workflows/ci.yml)
[![License: MIT](https://img.shields.io/badge/License-MIT-yellow.svg)](LICENSE)

A fast, cross-platform disk usage analyzer and duplicate file finder written in modern C++23.
CLI-first design, Qt-based GUI planned.

## ✨ Features

- **Three-stage parallel deduplication pipeline** — size → partial hash (FNV-1a, 4 KB) → full hash. Hashing is parallelized via custom ThreadPool for maximum I/O and CPU utilization.
- **Parallel filesystem scanner** — custom thread pool with `std::jthread` and C++20 `std::stop_token` for graceful cancellation.
- **Smart error handling** — skips inaccessible directories without aborting the whole scan.
- **Rich CLI output** — colored output, human-readable sizes, per-group breakdown.
- **Filtering** — `--min-size`, `--exclude` patterns, `--no-color`.
- **Cross-platform** — builds and runs on Windows (MSVC / Clang), Linux (GCC/Clang), macOS.
- **Modern C++** — C++23, `-Wall -Wextra -Wshadow -Wconversion -Werror`, GoogleTest, ASan/UBSan in CI.
- **Incremental rescans via SQLite** — files are re-hashed only when size or mtime changed.
  Measured on 4414 files / 1.11 GB: **47.9 s → 0.7 s (69× speedup)**, no full-file reads on warm runs.
- **RAII database layer** — custom `db::Database` / `db::Statement` wrappers (move-only, exception-safe),
  plus a `CacheTransaction` scope guard for atomic batch writes.

## 📊 Status

- [x] **M0** — Walking skeleton (CMake, vcpkg, GoogleTest, CI matrix)
- [x] **M1** — Single-threaded filesystem scanner with error handling
- [x] **M2** — Thread pool + parallel scanning with `std::stop_token` cancellation
- [x] **M3** — Deduplication pipeline (size → partial hash → full hash)
- [x] **M3.5** — CLI polish: colored output, size filters, human-readable sizes
- [x] **M4** — SQLite cache for incremental rescans
- [ ] **M5** — Qt GUI

## 🚀 Build

Requirements: CMake 3.24+, C++23 compiler, [vcpkg](https://vcpkg.io).

```bash
cmake --preset dev
cmake --build --preset dev
ctest --preset dev          
```

To run with sanitizers (Linux/macOS):

```bash
cmake --preset sanitize
cmake --build --preset sanitize
ctest --preset sanitize
```

## 💻 Usage

```bash
duphunter <path> [options]
```

### Options

| Option | Description |
| --- | --- |
| `--min-size <size>` | Skip files smaller than size. Supports suffixes: `B`, `KB`, `MB`, `GB` (e.g. `--min-size 1MB`) |
| `--exclude <patterns>` | Comma-separated list of substrings to exclude from results (e.g. `--exclude .git,cmake-build-debug,vcpkg_installed`) |
| `--no-color` | Disable ANSI colored output |
| `-h, --help` | Show help message |
| `--cache <path>` | Enable SQLite hash cache for incremental rescans (e.g. `--cache dh_cache.db`) |

### Examples

Scan a directory and find all duplicates:

```bash
duphunter /home/user/Photos
```

Find only duplicates larger than 1 MB, excluding build and VCS directories:

```bash
duphunter C:\Projects --min-size 1MB --exclude .git,cmake-build-debug,vcpkg_installed
```

### Sample output

```
Scanning /home/user/Photos...
Found 14382 files (48.23 GB)
2 access errors

=== RESULTS ===
Found 47 duplicate groups (312 files, 2.14 GB potential savings)

--- Group 1 (4 files, 8.42 MB each, waste: 25.26 MB) ---
  [KEEP] /home/user/Photos/vacation/IMG_001.jpg
  [DUP]  /home/user/Photos/backup/IMG_001 (copy).jpg
  [DUP]  /home/user/Downloads/IMG_001.jpg
  [DUP]  /home/user/Desktop/IMG_001 - Copy.jpg

...

=== SUMMARY ===
Total files scanned: 14382
Duplicate groups:    47
Total duplicates:    312
Potential savings:   2.14 GB
Cache hits: 312 / misses: 0

Time elapsed: 924 ms
```

## ⚡ Performance

Measured on a real dataset: 4414 files, 1.11 GB, 263 duplicate groups.

| Run | Cache hits / misses | Time |
| --- | --- | --- |
| Cold cache | 0 / 1902 | 47 876 ms |
| Warm cache | 1902 / 0 | **697 ms** |

**68.7× speedup.** On warm runs the expensive full-file hashing is skipped entirely — hashes come
from SQLite, validated by `(size, mtime)`. Directory traversal and 4 KB partial hashing still run.
Results are byte-identical between cold and warm runs.

## 🏗️ Architecture

```
┌────────────────────────────────────────────────────┐
│                   CLI / (Qt GUI)                   │
└──────────────────────┬─────────────────────────────┘
                       │
                       ▼
┌────────────────────────────────────────────────────┐
│              Scanner (ThreadPool)                  │
│  recursive_directory_iterator → task queue → pool  │
└──────────────────────┬─────────────────────────────┘
                       │ ScanResult
                       ▼
┌────────────────────────────────────────────────────┐
│             Deduplication pipeline                 │
│  1. Group by size        → ~10% remain             │
│  2. Partial hash (4 KB)  → ~1%  remain             │
│  3. Full hash (FNV-1a)   → final groups            │
└──────────────────────┬─────────────────────────────┘
                       │
                       ▼
                DuplicateGroup list
```

## 🖥️ GUI

Помимо CLI, доступен графический интерфейс на Qt6:

- Сканирование директорий с отображением прогресса
- Интерактивная таблица дубликатов с группировкой
- Возможность отмены операции в любой момент
- Кэширование результатов между запусками

```bash
# Сборка GUI
cmake --preset dev -DDUPHUNTER_ENABLE_GUI=ON
cmake --build --preset dev --target duphunter_gui

# Запуск
./build/dev/duphunter_gui
```

## 🛣️ Roadmap

- [ ] **M5** — Qt 6 GUI with tree view, progress bar, deletion actions
- [ ] xxHash3 integration for ~10× faster hashing on large files
- [ ] Interactive deletion / symlink / hardlink creation