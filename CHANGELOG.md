# Changelog

> English · [简体中文](CHANGELOG.zh.md)

This file tracks releases of `mcpplibs.mwrap.boost` (`boost-m`). The first
mwrap release for an upstream Boost version uses the upstream version directly
(e.g. `1.92.0`, tag `mwrap-1.92.0`); wrapper-only revisions append `.1`, `.2`,
... (e.g. `1.92.0.1`, tag `mwrap-1.92.0.1`) and never publish `.0`. For the
archived pre-mwrap history of `ZheFeng7110.boost`, see
[upstream/boost-module/CHANGELOG.md](upstream/boost-module/CHANGELOG.md).

## 1.92.0.1 (2026-12-30)

Wrapper revision `1.92.0.1` for upstream Boost 1.92.0 (`wrapper-revision = 1`,
git tag `mwrap-1.92.0.1`). Upstream Boost stays at 1.92.0 (`BOOST_VERSION =
109200`, `BOOST_LIB_VERSION = "1_92"`).

### Breaking & Consumer Changes

- **Dropped the `default` feature set**: `mcpplibs.mwrap.boost` no longer
  enables a 51-library default closure. Consumers explicitly list the library
  features they import (`features = [...]`); `default-features = false` is no
  longer needed.
- **Minimum `mcpp` version**: bumped to `>=2026.12.18.1` (pinned in
  `xlings.toml`), required for gated feature mutex groups.

### New Features & Module Surface

- **Split `numeric` into four independent sub-library modules** (#30):
  - `mcpplibs.mwrap.boost.numeric.conversion` (feature `numeric-conversion`)
  - `mcpplibs.mwrap.boost.numeric.interval` (feature `interval`)
  - `mcpplibs.mwrap.boost.numeric.odeint` (feature `odeint`)
  - `mcpplibs.mwrap.boost.numeric.ublas` (feature `ublas`)
  - `mcpplibs.mwrap.boost.numeric` (feature `numeric`) is retained as a thin
    backwards-compatible aggregate facade re-exporting all four sub-modules.
  - Narrowed `date_time`, `graph`, and `log` dependencies from `numeric` to
    `numeric.conversion` (and `accumulators` to `numeric.conversion` +
    `numeric.ublas`), cutting transitive `math`, `units`, `serialization`,
    `multi-array`, `random`, `lambda`, `odeint`, and `ublas` closures from
    `date-time`, `asio`, `beast`, `thread`, `process`, `cobalt`, `log`,
    `mqtt5`, and `accumulators` (saving ~265 MiB GCC / ~310+ MiB Clang BMI per
    `date-time`/`asio` consumer).
  - Module entries increased from 118 to **122** (`all-modules`: 121 library
    interfaces + `macros`); library features increased from 120 to **124**
    (including compiled include-only `log` and `unit-test-framework`).
- **Gated feature mutex groups for Asio, Regex, and Log backends** (#19):
  - `asio.backend` (gated by `asio`): `backend-asio-none` (default, zero TLS
    dependencies), `backend-asio-openssl` (`compat.openssl` 3.5.10), and
    `backend-asio-wolfssl` (`compat.wolfssl` 5.9.4 with `asio` feature). Both
    TLS backends export `boost::asio::ssl` and SSL error categories.
  - `regex.backend` (gated by `regex`): `backend-regex-none` (default, no ICU)
    and `backend-regex-icu` (static `compat.icu` 78.3 with embedded Unicode
    data, exporting `boost::u32regex`, `make_u32regex`, Unicode matching,
    searching, replacement, and iterators).
  - `log.dump` (gated by `log`, optional, x86_64 only): migrated
    `backend-log-avx2` and `backend-log-ssse3` to an optional mutex group
    resolved by `mcpp`, while `build.mcpp` keeps enforcing the x86_64 target
    architecture check.
  - Added consumer verification examples under
    [examples/mutex-groups](examples/mutex-groups) covering default selection,
    explicit backends, transitive activation, gate refusal, diamond conflicts,
    and root arbitration (`override = true` and `[decisions]`).

### Platform & Compiler Support

- **Windows native MSVC (`cl.exe`, `msvc@system`) support** (#16):
  - Added `windows-msvc-x86_64` (`msvc@system`, MSVC 14.52 + Windows SDK
    10.0.26100.0) to the verified CI build and test matrix.
  - Configured `/Zc:__cplusplus`, `/bigobj`, `*.lib` link flags, and
    package-private `DOCTEST_CONFIG_USE_STD_HEADERS` under
    `[target.'cfg(compiler = "msvc")'.build]`.
  - Added MSVC-conditional export guards (`hana`, `type_traits`, `variant`,
    `concept_check`, `algorithm`, `math`, `units`, `uuid`, `convert`,
    `type_erasure`, `numeric_interval`, `interprocess`) and vendored
    compatibility patches (`asio`, `url`, `math`, `type_erasure`,
    `serialization`, `accumulators`, `bloom`, `sort`, `unordered`,
    `interprocess`, `openmethod`, `charconv`, `decimal`, `histogram`, `json`,
    `move`, `mqtt5`, `system`, `winapi`) addressing MSVC IFC serialization
    defects (`friend`/concept loss, CRTP ICE) and module external-linkage
    requirements.
  - Updated `build.mcpp` to leave `mcpplibs.mwrap.boost.sort` out of the root
    umbrella `:closure` under native MSVC when `range` is active (C2757
    conflict between function `boost::sort` and namespace `boost::sort`),
    emitting a warning; direct `import mcpplibs.mwrap.boost.sort;` is
    unaffected.
- **Linux arm64 LLVM (`llvm@23.1.3`) CI leg** (#18): added `linux-llvm-arm64`
  on `ubuntu-24.04-arm` (including `tests/dll` and `tests/test/utf`), expanding
  verified CI coverage to **7** host/toolchain configurations.
- **LLVM 23.1.3 across CI**: upgraded all LLVM CI legs from 22.1.8 to 23.1.3 to
  match the generator's pinned Clang release.

### Fixes

- **Boost.Math `cstdfloat_cmath.hpp` with Clang + modern libstdc++**: detect
  libstdc++ >= 7 via `_GLIBCXX_RELEASE` before falling back to `__GNUC__ >= 7`
  in `patches/math.patch`, fixing `std::abs(__float128)` conflicts when Clang
  (which reports `__GNUC__ == 4`) parses libstdc++ 16 under `-std=c++23` while
  keeping float128 support enabled.
- **`property_tree` ADL dependency**: added `multi_index` to `property_tree`'s
  module exports so `operator==` resolves via ADL under native MSVC.
- **`examples/git-dep`**: fixed `BOOST_VERSION` / `BOOST_LIB_VERSION` namespace
  qualification (`mcpplibs::mwrap::boost::macros`) and updated the manifest to
  target `mwrap-1.92.0.1` without `default-features = false`.
- **Test stability and portability**:
  - Fixed buffer alignment in `tests/align.cpp`, `<future>` and C/iostream
    includes under MSVC STL, and pinned `random_search` to 1 thread in
    `tests/math/doc_numerics.cpp` to avoid an upstream Boost 1.92.0 data race.
  - Hardened loopback server tests (`asio`, `beast`, `mqtt5`) to bind directly
    to ephemeral ports and sequence clients deterministically.

### Tooling, Testing & Maintenance

- **Fragment-assembled manifest & Tombi checks** (#27): split root manifest
  maintenance into `mcpp/mcpp.toml.in`, `mcpp/generated/*.toml`, and
  `mcpp/features/*.toml`, assembled into `./mcpp.toml` by
  `tools/gen_features.py` and checked with Tombi in CI.
- **Tool pins migrated to `xlings.toml`** (#25): replaced `.xlings.json` with
  `xlings.toml` pinning `llvm = "23.1.3"`, `mcpp = "2026.12.18.1"`, and
  `tombi = "1.12.7"`.
- **mtest doctest protocol & JSON reporting** (#8): migrated doctest suites to
  `mcpplibs.mtest.doctest` `0.11.7` (single compiled doctest runtime/main,
  case-level `--cases`/`--case` support) and `mcpp test --message-format json`
  reporting via `tools/ci/test_report.py`.
- **CI throughput & quality gates**: capped mcpp build cache to 1 GiB,
  stabilized exports cache keys, sharded root tests across A/B legs via
  `tools/ci/shard_tests.py` (#24), integrated Ruff lint/format checks (#20),
  added unit tests for `check_cache_drift.py` (#15), and enabled auto-rerun on
  GitHub internal runner errors (#21, #22).
- **Maintenance policy**: documented the rolling 5-version upstream Boost
  maintenance window in [README.md](README.md) and targeted workflows/badges to
  the `boost-1.92.0` maintenance branch.

See [docs/usage.md](docs/usage.md) and [docs/architecture.md](docs/architecture.md)
for consumer usage, platform notes, and aggregate limits.

## 1.92.0 (2026-12-01)

Initial release under the `mcpplibs.mwrap.boost` identity (git tag
`mwrap-1.92.0`), wrapping upstream Boost 1.92.0 as C++23 named modules under
Apache-2.0 while retaining upstream Boost and pre-mwrap wrapper BSL-1.0 notices.

### Highlights

- **Module & feature surface**: 118 module entries (117 library interfaces +
  `macros`), 120 library features (including compiled include-only `log` and
  `unit-test-framework`), a 51-library `default` closure, 22 pure include-only
  libraries, and x86_64 Boost.Log dump profiles (`backend-log-avx2`,
  `backend-log-ssse3`).
- **Macro split**: mapped object constants (`BOOST_VERSION`,
  `BOOST_LIB_VERSION`) in `mcpplibs.mwrap.boost.macros` (re-exported by
  `mcpplibs.mwrap.boost.version`) and raw macro fallback via
  `<mwrap/boost/macros.hpp>`.
- **Generation & verification**: JSON-AST export generation via
  `clang++ -ast-dump=json` (no libclang dependency), reachable-export checking
  (`tools/ci/check_reachable.py`), release/licence verification
  (`tools/check_mwrap_release.py`), `basic` and `lib` project templates, and 34
  hardened library test suites mapped in `tests/<lib>/coverage.toml`.
- **Verified platforms**: Linux x86_64 (GCC 16.1, LLVM), Linux arm64 (GCC
  16.1), macOS arm64 (LLVM with Apple linker), and Windows x86_64 (clang-msvc).
