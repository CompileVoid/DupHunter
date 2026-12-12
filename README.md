# DupHunter

[![CI](https://github.com/CompileVoid/DupHunter/actions/workflows/ci.yml/badge.svg)](https://github.com/CompileVoid/DupHunter/actions/workflows/ci.yml)
[![License: MIT](https://img.shields.io/badge/License-MIT-yellow.svg)](LICENSE)
[![Release](https://img.shields.io/github/v/release/CompileVoid/DupHunter)](https://github.com/CompileVoid/DupHunter/releases)

A fast, cross-platform duplicate file finder and disk usage analyzer written in modern C++23.
CLI **and** Qt 6 GUI, incremental SQLite cache, safe interactive deletion.

## ✨ Features

- **Three-stage parallel deduplication pipeline** - size → partial hash (FNV-1a, 4 KB) → full hash, parallelized via a custom ThreadPool.
- **Cache-first pipeline** - on warm runs **zero file bytes are read**: both partial and full hashes come from SQLite, validated by `(size, mtime)`. Only directory traversal and DB lookups run.
- **Parallel filesystem scanner** - custom thread pool with `std::jthread` and C++20 `std::stop_token` for graceful cancellation.
- **Correctness hardening** - unreadable files are excluded via `std::optional` hashes (no false "duplicate" groups); UTF-8 paths end-to-end on Windows (u8 cache keys, `CP_UTF8` console).
- **Qt 6 GUI** - background worker thread (UI never freezes), cancellable scans, KEEP/DUP color-coded table, **delete selected duplicates with confirmation** and automatic rescan.
- **Smart error handling** - skips inaccessible directories without aborting the whole scan.
- **Rich CLI output** - colored output, human-readable sizes, per-group breakdown.
- **Filtering** - `--min-size`, `--exclude` patterns, `--no-color`.
- **Cross-platform** - Windows (MSVC / Clang), Linux (GCC/Clang), macOS.
- **Modern C++** - C++23, `-Wall -Wextra -Wshadow -Wconversion -Werror`, GoogleTest + QTest, ASan/UBSan in CI.
- **RAII database layer** - move-only, exception-safe `db::Database` / `db::Statement` wrappers plus a `CacheTransaction` scope guard for atomic batch writes.
- **Portable Windows build** - `windeployqt`-packed `dist/` folder runs without Qt installed.

## 📊 Status

- [x] **M0** - Walking skeleton (CMake, vcpkg, GoogleTest, CI matrix)
- [x] **M1** - Single-threaded filesystem scanner with error handling
- [x] **M2** - Thread pool + parallel scanning with `std::stop_token` cancellation
- [x] **M3** - Deduplication pipeline (size → partial hash → full hash)
- [x] **M3.5** - CLI polish: colored output, size filters, human-readable sizes
- [x] **M4** - SQLite cache for incremental rescans
- [x] **M5** - Qt 6 GUI: worker-thread scans, table model, deletion with confirmation
- [x] **v0.5.0** - Hardened core (optional hashes, UTF-8), zero-read warm cache, portable dist

## 🚀 Build

Requirements: CMake 3.25+, a C++23 compiler, [vcpkg](https://vcpkg.io), and Qt 6 for the GUI.
Presets read `VCPKG_ROOT` and `QT_ROOT` from the environment.

```bash
cmake --preset dev
cmake --build --preset dev
ctest --preset dev
```

With sanitizers (Linux/macOS):

```bash
cmake --preset asan
cmake --build --preset asan
ctest --preset asan
```

Headless / CI (no Qt installed):

```bash
cmake --preset dev -DDUPHUNTER_ENABLE_GUI=OFF
```

Release + portable Windows folder:

```bash
cmake --preset release
cmake --build --preset release --target duphunter_gui
# copy duphunter_gui.exe and sqlite3.dll into dist/, then:
windeployqt --release --no-translations --compiler-runtime dist/duphunter_gui.exe
```

## 💻 Usage (CLI)

```bash
duphunter <path> [options]
```

| Option | Description |
| --- | --- |
| `--min-size <size>` | Skip files smaller than size. Suffixes: `B`, `KB`, `MB`, `GB` |
| `--exclude <patterns>` | Comma-separated substrings to exclude (e.g. `.git,cmake-build-debug`) |
| `--no-color` | Disable ANSI colored output |
| `--cache <path>` | Enable SQLite hash cache for incremental rescans |
| `-h, --help` | Show help message |

```bash
duphunter C:\Projects --min-size 1MB --exclude .git,cmake-build-debug --cache dh_cache.db
```

## 🖥️ GUI

```bash
cmake --build --preset dev --target duphunter_gui
./build/dev/duphunter_gui
```

- Scans run in a worker thread: the window stays responsive, **Cancel** works at any time
- Table of duplicates: Group / Role (**KEEP** green, **DUP** red) / Path / Size
- **Delete selected DUPs** with a confirmation dialog showing count and total size; originals (KEEP) are never touched; automatic rescan afterwards
- Shares the same SQLite cache file with the CLI

![DupHunter GUI](docs/gui.png)

### Safety

- Deletion targets only `DUP` rows; `KEEP` originals are excluded by construction
- `std::filesystem::remove` is non-recursive: a non-empty directory can never be deleted by accident
- Unreadable files are skipped, not hashed to a sentinel (no false duplicates)

## ⚡ Performance

Measured on a real dataset: **4414 files, 1.11 GB, 263 duplicate groups, 1881 duplicate files (442.45 MB reclaimable)**.

| Run | Cache hits / misses | File content reads | Time |
| --- | --- | --- | --- |
| Cold cache | 0 / 2880 | full pipeline | 59 447 ms |
| Warm cache | 2880 / 0 | **none** | **668 ms** |

**≈89× speedup.** Warm runs perform no file content reads at all - partial hashes are cached too, so even the 4 KB probe is skipped. The cold run persists partial hashes for every size-candidate, which is exactly what makes warm runs read-free. Results are byte-identical between cold and warm runs (guarded by the `WarmCacheMatchesColdResults` regression test).

## 🏗️ Architecture

```
┌────────────────────────────────────────────────────┐
│              CLI  /  Qt GUI (worker thread)        │
└──────────────────────┬─────────────────────────────┘
                       ▼
┌────────────────────────────────────────────────────┐
│              Scanner (ThreadPool)                  │
│  recursive_directory_iterator → task queue → pool  │
└──────────────────────┬─────────────────────────────┘
                       │ ScanResult
                       ▼
┌────────────────────────────────────────────────────┐
│             Deduplication pipeline                 │
│  1. Group by size                                  │
│  2. Cache lookup: full known → final group         │
│                   partial known → partial group    │
│  3. Partial hash (4 KB) for misses only            │
│  4. Full hash for partial-hash collisions          │
└──────────────────────┬─────────────────────────────┘
                       ▼
        DuplicateGroup list → CLI print / QTableView
```

## 🧪 Tests

45 CTest entries green: GoogleTest suites (scanner, deduplication, cache, CLI, UTF-8 paths, file ops) plus a QTest suite for the table model. CI runs the matrix on Ubuntu + Windows and a separate ASan/UBSan job.

## 🛣️ Roadmap

- [ ] xxHash3 integration for ~10× faster hashing on large files
- [ ] Multi-row selection in the GUI table (currently single-row)
- [ ] Determinate progress bar (percentage instead of indeterminate)
- [ ] UTF-8 `argv` on Windows (`wmain` / `GetCommandLineW`)
- [ ] Prune cache entries for deleted files
- [ ] Linux/macOS GUI packaging