<!--
SPDX-FileCopyrightText: 2026 nat <nat@nekopon.pl>

SPDX-License-Identifier: CC0-1.0
-->

# Rtremotesf Agent Guide

## Overview

`rtremotesf` is a fork of `equeim/tremotesf2` that replaces Transmission HTTP/JSON-RPC with rtorrent SCGI/XML-RPC (targeting modern rtorrent 0.16+ while preserving `xmlrpc-c` compatibility).

## Build and Test

Enter the Nix dev shell (prefer `--override-input nixpkgs nixpkgs --offline` on NixOS when the system registry has `nixpkgs` locally to avoid re-fetching the locked flake tarball):

```bash
nix develop --override-input nixpkgs nixpkgs --offline
cmake -G Ninja -B build -DCMAKE_BUILD_TYPE=Debug
cmake --build build -j
ctest --test-dir build --output-on-failure
```

## Formatting and Static Analysis

- **Formatting**: run `bash ./clang-format-all.sh` (invoke via `bash`, not `./clang-format-all.sh` directly, because `/bin/bash` does not exist on NixOS).
- **`clang-tidy` / `clazy-standalone` (`nix shell nixpkgs#clazy` / `nix run nixpkgs#clazy`)**: `build/compile_commands.json` is generated for GCC inside Nix, so clang-based tools fail on GCC-only flags and Nix wrapper include paths unless you generate a temporary cleaned compile database inside `nix develop`:
  1. Strip `-fhardened`, `-Wno-hardened`, and `-Wlogical-op`.
  2. Add the Qt6 base include root (`/nix/store/...-qtbase-.../include` alongside `.../include/QtCore`) and append paired `-isystem`/`-I` tokens from `NIX_CFLAGS_COMPILE`. For `clazy-standalone`, invoke `.clazy-standalone-wrapped` directly (Nix's `clazy-standalone` wrapper puts compiler flags into `CPLUS_INCLUDE_PATH`) and also include the GCC C++ stdlib, clang resource root, and glibc `-isystem` directories.
  3. Pass the cleaned directory to `clang-tidy -p ...`, `.clazy-standalone-wrapped -p ... -checks=level0,level1`, or `qt_review_lint.py --analyse --build-dir=...`.
- **Qt review lint**: `qt_review_lint.py --summary --diff=<base>` (from `TheQtCompanyRnD/agent-skills`) is helpful for catching Qt6 C++ pitfalls. Expected house-style/false-positive noise in this repo includes `VAR-3` (repo uses `T x{}` consistently), `PAT-12` on `std::vector` move loops, and `DEP-10` on `std::chrono::milliseconds::count()` and `QTabWidget::count()`.

## rtorrent RPC and Security Invariants

- **Shutdown**: `system.shutdown` uses `CMD_REDIRECT_NO_EXPORT` in rtorrent and fails over XML-RPC; always invoke `system.shutdown.normal`.
- **Booleans with `xmlrpc-c`**: rtorrent built against `xmlrpc-c` rejects `<boolean>` with `XMLRPC_TYPE_ERROR`; send integer `1`/`0` for boolean settings (`network.listen.port.random.set`, `protocol.pex.set`).
- **Command injection via `$`**: post-load arguments passed to `load.normal`/`load.start` are evaluated by rtorrent's `parse_command_execute`, which executes any string starting with `$` even inside double quotes. Always encode values with `impl::quotedRtorrentValue()`, which strips NUL bytes, escapes `\` and `"`, and wraps `$`-prefixed values as `(string.substr,"_<value>",1)`.
- **XML 1.0 control characters**: strip control characters `< 0x20` other than `\t`, `\n`, and `\r` when serializing XML-RPC strings; numeric character references for them are invalid in XML 1.0.
- **Safe deletion (`isSafeToDeletePath` and `removeTorrentsImpl`)**:
  - Check leading `/` and NUL bytes *before* path normalization.
  - Reject `..` path components, not `..` inside filenames (e.g. `Movie..2025.mkv` is valid).
  - Block deleting `directory.default.realpath.or_empty`, `session.path.realpath.or_empty`, `downloadDirectory`, or any ancestor of them.
  - Execute `execute.throw` (`rm -rf --`) only for items whose `d.erase` succeeded in `system.multicall`.
- **No retries on mutations**: pass `RetryOnError::No` (`allowRetry = false`) on non-idempotent RPCs (`load.raw`, `load.start`, `load.normal`, `d.erase`, `execute.throw`, `d.tracker.insert`, `system.shutdown.normal`).
- **Coroutines**: pass coroutine parameters by value (especially `QString`, `QByteArray`, and `QStringList`), and construct local sockets inside `transfer<Socket>()`, to prevent dangling references across `co_await` suspension points.

## CI

- **`gh` CLI**: pass `-R surfaceflinger/rtremotesf` when no default remote repo is configured.
- **`build-deb` pinning**: `.github/workflows/main.yml` pins `equeim/tremotesf-debian` to a commit SHA matching `project(... VERSION ...)` in `CMakeLists.txt` because `make-source-archive.py --debian` builds `tremotesf_<VERSION>.orig.tar.gz` and `dpkg-source` (`3.0 (quilt)`) rejects a mismatched `debian/changelog` version. `.github/workflows/release.yml` pins via `github.event.release.tag_name`.
- **Known transient flakes**: `opensuse/tumbleweed:latest` OSS mirror metadata 404s (`zypper` exit 104) and macOS hosted runner capacity cancellations.
- **YAML validation**: `python3` lacks `pyyaml`; use `nix run nixpkgs#yq-go`.

## Upstream Merges (`equeim/tremotesf2`)

Fetch `https://github.com/equeim/tremotesf2.git master`. When merging, keep rtorrent's `ServerSettings` and `ServerSettingsToSave` subset, skip Transmission-only `ServerCapabilities` and unsupported session settings, and update the pinned `equeim/tremotesf-debian` `ref` in `.github/workflows/main.yml` if `CMakeLists.txt` `VERSION` changes.
