# Changelog

> English · [简体中文](CHANGELOG.zh.md)

All notable changes to `mcpplibs.mwrap.boost` (`boost-m`) will be documented in
this file.

The format is based on [Keep a Changelog](https://keepachangelog.com/en/1.1.0/).
Version numbers track upstream Boost directly on the first mwrap release (e.g.
`1.92.0`, tag `mwrap-1.92.0`); wrapper-only revisions append `.1`, `.2`, ...
(e.g. `1.92.0.1`, tag `mwrap-1.92.0.1`) and never publish `.0`. For the
archived pre-mwrap history of `ZheFeng7110.boost`, see
[upstream/boost-module/CHANGELOG.md](upstream/boost-module/CHANGELOG.md).

## [Unreleased]

## [1.92.0.2] - 2027-01-01

### Added

- Assignable Boost.Asio compile-time configuration macros (`[defines.*]`) in
  `mcpp/defines/asio.toml` (69 macros: 9 value-configured macros and 60
  boolean/presence switches with `default = false` and `min = 1, max = 1`
  validation so default builds emit no extra `-D` flags), assembled into
  `mcpp.toml` via `##@include "mcpp/defines/*.toml"` with manifest validation
  in `tools/gen_features.py` (identifier, type, range, define-owner uniqueness,
  and `[target.*.feature-deps.*]` checks) (#32).
- Gated feature mutex groups for Boost.Asio `io_uring` and compilation mode in
  `mcpp/features/asio.toml` (#32):
  - `asio.io-uring` (optional, off by default): `backend-asio-io-uring`
    (`BOOST_ASIO_HAS_IO_URING`) and `backend-asio-io-uring-default`
    (`BOOST_ASIO_HAS_IO_URING_AS_DEFAULT`), pulling `compat.liburing` 2.15 on
    Linux and explicitly rejected on non-Linux hosts by `build.mcpp`.
  - `asio.compilation`: `backend-asio-header-only` (default) and
    `backend-asio-separate-compilation` (`BOOST_ASIO_SEPARATE_COMPILATION`,
    compiling `port/asio_src.cpp`).
- Declarative `[[<lib>.inline-namespace-macro]]` export-generation policy in
  `tools/gen_exports.py` (with `_CLOSE_BLOCK` support in
  `tools/ci/check_reachable.py`) so `asio`, `beast`, and `mqtt5` exports enter
  `BOOST_ASIO_INLINE_NAMESPACE_BEGIN/END` cleanly when Asio inline version
  namespaces are enabled (#32).
- Expanded consumer verification examples under
  [examples/mutex-groups](examples/mutex-groups) covering Asio `[defines.*]`,
  separate compilation, `io_uring` / default `io_uring`, callback parallel
  groups without `co_await`, `cobalt` separate compilation, and automatic /
  custom Asio version namespaces across `beast`, `mqtt5`, and `process`, wired
  into `tools/ci/test_mutex_groups.py`, along with updated usage documentation
  in [docs/usage.md](docs/usage.md) (#32).

### Changed

- Raised the minimum `mcpp` requirement to `>=2026.12.20.1` and upgraded the
  pinned `mcpp` version in `xlings.toml` and CI workflows from `2026.12.18.1`
  to `2026.12.24.1` (#32).
- Propagated Windows system libraries (`ws2_32`, `ntdll`, `shell32`,
  `advapi32`, `secur32`, `user32`, `synchronization`) via
  `[target.windows.runtime].libraries` instead of per-compiler `ldflags` so
  `mcpp` renders linker-native flags (`*.lib` for MSVC, `-l*` for GNU) for
  downstream consumers (#32).
- Replaced deprecated `MCPP_VENDORED_XLINGS` with `MCPP_XLINGS_PROVIDER` /
  `MCPP_XLINGS_HOME` in CI workflows and updated `tools/ci/test_template.py`
  for `mcpp 2026.12.24.1`'s `$MCPP_HOME/xpkgs` layout (#32).
- Updated `examples/git-dep` to consume `mwrap-1.92.0.2`, and refreshed
  [README.md](README.md), [docs/usage.md](docs/usage.md), and
  [docs/architecture.md](docs/architecture.md) for `1.92.0.2`.

### Fixed

- Added conditional export and facade guards across `asio`, `beast`, `cobalt`,
  `mqtt5`, and `process` so optional Asio `[defines.*]`, `io_uring`-as-default,
  separate compilation, and inline version namespaces build cleanly across GCC,
  Clang, and native MSVC (including reusing Asio's versioned `ssl::stream`
  export in `beast`/`mqtt5`, keeping `reactor_op` visible in header-only builds
  and skipping `select_interrupter` under default `io_uring`, and preserving
  callback parallel groups without `co_await`) (#32).
- Fixed vendored upstream compatibility edge cases in `patches/asio.patch`,
  `patches/beast.patch`, `patches/cobalt.patch`, and `patches/process.patch`:
  `streambuf` guard under `BOOST_ASIO_NO_IOSTREAM`, `use_coro.hpp` under
  `BOOST_ASIO_USE_TS_EXECUTOR_AS_DEFAULT`, POSIX `descriptor_base` guard and
  `BOOST_ASIO_THREAD_KEYWORD` override preservation, `beast`
  `immediate_executor` trait specializations inside Asio's inline version
  namespace, `cobalt` header/fiber independence under separate compilation, and
  `process` v1 Asio forward declarations under Asio version namespaces (#32).

## [1.92.0.1] - 2026-12-30

### Added

- Split `numeric` into four independent sub-library modules following Boost's
  upstream library boundaries and header hierarchy (#30):
  - `mcpplibs.mwrap.boost.numeric.conversion` (feature `numeric-conversion`)
  - `mcpplibs.mwrap.boost.numeric.interval` (feature `interval`)
  - `mcpplibs.mwrap.boost.numeric.odeint` (feature `odeint`)
  - `mcpplibs.mwrap.boost.numeric.ublas` (feature `ublas`)
  - Module entries increased from 118 to **122** (`all-modules`: 121 library
    interfaces + `macros`); library features increased from 120 to **124**
    (including compiled include-only `log` and `unit-test-framework`).
- Gated feature mutex groups for Asio and Regex backends (#19):
  - `asio.backend` (gated by `asio`): `backend-asio-none` (default, zero TLS
    dependencies), `backend-asio-openssl` (`compat.openssl` 3.5.10), and
    `backend-asio-wolfssl` (`compat.wolfssl` 5.9.4 with `asio` feature), with
    both TLS backends exporting `boost::asio::ssl` and SSL error categories.
  - `regex.backend` (gated by `regex`): `backend-regex-none` (default, no ICU)
    and `backend-regex-icu` (static `compat.icu` 78.3 with embedded Unicode
    data, exporting `boost::u32regex`, `make_u32regex`, Unicode matching,
    searching, replacement, and iterators).
  - Consumer verification examples under
    [examples/mutex-groups](examples/mutex-groups) covering default selection,
    explicit backends, transitive activation, gate refusal, diamond conflicts,
    and root arbitration (`override = true` and `[decisions]`).
- Windows native MSVC (`cl.exe`, `msvc@system`) support and verified CI leg on
  `windows-latest` (MSVC 14.52 + Windows SDK 10.0.26100.0), including
  `/Zc:__cplusplus`, `/bigobj`, `*.lib` link flags, package-private
  `DOCTEST_CONFIG_USE_STD_HEADERS`, MSVC-conditional export guards (`hana`,
  `type_traits`, `variant`, `concept_check`, `algorithm`, `math`, `units`,
  `uuid`, `convert`, `type_erasure`, `numeric_interval`, `interprocess`), and
  vendored compatibility patches (`asio`, `url`, `math`, `type_erasure`,
  `serialization`, `accumulators`, `bloom`, `sort`, `unordered`,
  `interprocess`, `openmethod`, `charconv`, `decimal`, `histogram`, `json`,
  `move`, `mqtt5`, `system`, `winapi`) (#16).
- Linux arm64 LLVM (`llvm@23.1.3`) CI leg on `ubuntu-24.04-arm` (including
  `tests/dll` and `tests/test/utf`), expanding verified CI coverage to **7**
  host/toolchain configurations (#18).
- Manifest fragment assembly (`mcpp/mcpp.toml.in`, `mcpp/generated/*.toml`,
  `mcpp/features/*.toml`) with Tombi format/lint checks in CI (#27), Ruff
  Python checks (#20), unit tests for `check_cache_drift.py` (#15), automatic
  workflow rerun on GitHub internal runner errors (#21, #22), and rolling
  5-version Boost maintenance policy documentation in [README.md](README.md).

### Changed

- Converted `mcpplibs.mwrap.boost.numeric` (feature `numeric`) into a thin
  backwards-compatible aggregate facade re-exporting
  `numeric.{conversion,interval,odeint,ublas}`, and narrowed `date_time`,
  `graph`, and `log` dependencies to `numeric.conversion` (and `accumulators`
  to `numeric.conversion` + `numeric.ublas`), cutting transitive `math`,
  `units`, `serialization`, `multi-array`, `random`, `lambda`, `odeint`, and
  `ublas` closures from `date-time`, `asio`, `beast`, `thread`, `process`,
  `cobalt`, `log`, `mqtt5`, and `accumulators` (saving ~265 MiB GCC /
  ~310+ MiB Clang BMI per `date-time`/`asio` consumer) (#30).
- Migrated `backend-log-avx2` and `backend-log-ssse3` to the optional
  `log.dump` gated mutex group resolved by `mcpp` while keeping the x86_64
  architecture check in `build.mcpp` (#19).
- Raised the minimum `mcpp` requirement to `>=2026.12.18.1` and migrated tool
  pins to `xlings.toml` (`llvm = "23.1.3"`, `mcpp = "2026.12.18.1"`,
  `tombi = "1.12.7"`) (#19, #25).
- Updated `build.mcpp` to leave `mcpplibs.mwrap.boost.sort` out of the root
  `:closure` under native MSVC when `range` is active (C2757 conflict between
  function `boost::sort` and namespace `boost::sort`) and emit a warning;
  direct `import mcpplibs.mwrap.boost.sort;` is unaffected (#16).
- Upgraded CI LLVM legs from 22.1.8 to 23.1.3, migrated doctest suites to
  `mcpplibs.mtest.doctest` `0.11.7` with `--message-format json` reporting via
  `tools/ci/test_report.py` (#8), capped the mcpp build cache to 1 GiB,
  stabilized exports cache keys, sharded root tests across A/B legs via
  `tools/ci/shard_tests.py` (#24), and targeted CI workflows and badges to the
  `boost-1.92.0` maintenance branch.
- Updated `examples/git-dep` to consume `mwrap-1.92.0.1` without
  `default-features = false`, and refreshed [docs/usage.md](docs/usage.md) and
  [docs/architecture.md](docs/architecture.md) for `1.92.0.1`.

### Removed

- Dropped the 51-library `default` feature set (`[features].default`);
  consumers now list the library features they import explicitly
  (`features = [...]`) and no longer need `default-features = false`.
- Removed `.xlings.json` in favor of `xlings.toml` (#25).

### Fixed

- Fixed `boost/math/cstdfloat/cstdfloat_cmath.hpp` (`patches/math.patch`) to
  detect libstdc++ >= 7 via `_GLIBCXX_RELEASE` before falling back to
  `__GNUC__ >= 7`, resolving `std::abs(__float128)` redeclaration conflicts
  under Clang (which reports `__GNUC__ == 4`) with modern libstdc++ in
  `-std=c++23` while preserving float128 support.
- Added `multi_index` to `property_tree`'s module exports so `operator==`
  resolves via ADL under native MSVC (#16).
- Fixed `BOOST_VERSION` / `BOOST_LIB_VERSION` namespace qualification
  (`mcpplibs::mwrap::boost::macros`) in `examples/git-dep`.
- Fixed test portability and determinism: buffer alignment in
  `tests/align.cpp`, `<future>` and C/iostream includes under MSVC STL,
  single-threaded `random_search` in `tests/math/doc_numerics.cpp` to avoid an
  upstream Boost 1.92.0 data race (#18), ephemeral port binding and
  deterministic client sequencing in `asio`/`beast`/`mqtt5` loopback server
  tests, and `GITHUB_STEP_SUMMARY` isolation in `test_test_report.py` (#26).

## [1.92.0] - 2026-12-01

### Added

- Initial release under the `mcpplibs.mwrap.boost` identity (tag
  `mwrap-1.92.0`), wrapping upstream Boost 1.92.0 (`BOOST_VERSION = 109200`,
  `BOOST_LIB_VERSION = "1_92"`) as C++23 named modules under Apache-2.0 while
  retaining upstream Boost and pre-mwrap wrapper BSL-1.0 notices.
- 118 module entries (117 library interfaces + `macros`), 120 library features
  (including compiled include-only `log` and `unit-test-framework`), a
  51-library `default` closure, 22 pure include-only libraries, and x86_64
  Boost.Log dump profiles (`backend-log-avx2`, `backend-log-ssse3`).
- Split macro surface: mapped object constants (`BOOST_VERSION`,
  `BOOST_LIB_VERSION`) in `mcpplibs.mwrap.boost.macros` (re-exported by
  `mcpplibs.mwrap.boost.version`) and raw macro fallback via
  `<mwrap/boost/macros.hpp>`.
- JSON-AST export generation (`clang++ -ast-dump=json`, without libclang),
  reachable-export checking (`tools/ci/check_reachable.py`), release/licence
  verification (`tools/check_mwrap_release.py`), `basic` and `lib` project
  templates, 34 hardened library test suites mapped in
  `tests/<lib>/coverage.toml`, and 5 verified CI legs (Linux x86_64 GCC 16.1
  and LLVM, Linux arm64 GCC 16.1, macOS arm64 LLVM with Apple linker, Windows
  x86_64 clang-msvc).

[Unreleased]: https://github.com/mcpplibs/boost-m/compare/mwrap-1.92.0.2...boost-1.92.0
[1.92.0.2]: https://github.com/mcpplibs/boost-m/compare/mwrap-1.92.0.1...mwrap-1.92.0.2
[1.92.0.1]: https://github.com/mcpplibs/boost-m/compare/mwrap-1.92.0...mwrap-1.92.0.1
[1.92.0]: https://github.com/mcpplibs/boost-m/releases/tag/mwrap-1.92.0
