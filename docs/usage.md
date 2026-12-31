# Usage and API

> `mcpplibs.mwrap.boost@1.92.0.1` · English · [简体中文](usage.zh.md)
> Design and generation: [architecture.md](architecture.md) · Changelog: [CHANGELOG.md](../CHANGELOG.md)

Boost 1.92.0 is wrapped as C++23 named modules. Importing a module replaces the
library's `#include`, and everything the module exports keeps its upstream
spelling: `boost::optional`, `boost::filesystem::path`, `boost::json::value`,
free operators, ADL. The wrapper adds no `mcpplibs::mwrap::boost` types — that
namespace exists only for the macro mappings described below.

## 1. Dependency declaration

```toml
# The libraries you import (their `implies` closure comes along)
[dependencies]
mcpplibs.mwrap.boost = { version = "1.92.0.1", features = ["optional", "json"] }

# Everything with a module interface
[dependencies]
mcpplibs.mwrap.boost = { version = "1.92.0.1", features = ["all-modules"] }

# From the repository at the immutable release tag
[dependencies]
mcpplibs.mwrap.boost = { git = "https://github.com/mcpplibs/boost-m", tag = "mwrap-1.92.0.1", features = ["optional"] }
```

Starting with `1.92.0.1`, the package has no `default` feature set: list the
features you import explicitly (`default-features = false` is no longer needed).

Version scheme: the first mwrap release is the upstream version, `1.92.0`. A
wrapper-only fix appends a revision, `1.92.0.1`, and never publishes `1.92.0.0`
(which sorts equal to `1.92.0`). Repository tags use a separate series,
`mwrap-<version>`; the old `ZheFeng7110.boost` versions and tags are not reused.

## 2. Consumption modes

### 2.1 Module import

```cpp
import mcpplibs.mwrap.boost.optional;
import mcpplibs.mwrap.boost.filesystem;

boost::optional<int> value = 42;
boost::filesystem::path p = "notes.txt";
```

The root module re-exports the closure of the currently enabled features:

```cpp
import mcpplibs.mwrap.boost;   // exactly the active feature set
```

Each feature's `.cppm` is also a public module in its own right, so a consumer
may import a submodule directly; the root additively re-exports it when its
feature is active.

### 2.2 Raw headers next to modules

The wrapper does not own the headers: `upstream/boost` is on the public include
path. A translation unit may include a Boost header directly (needed for every
macro API) and import modules in the same file — the module graph and the header
graph share one vendored tree.

```cpp
#include <boost/scope_exit.hpp>          // macro API: include-only library
import mcpplibs.mwrap.boost.optional;    // module API

BOOST_SCOPE_EXIT(void) { /* ... */ } BOOST_SCOPE_EXIT_END
```

Put the `#include` lines before the `import` lines. A header that shares
declarations with an imported module's global module fragment and is included
after the import is rejected by both pinned compilers (GCC 16.1: "conflicting
declaration of template"; Clang: "cannot add 'abi_tag' attribute in a
redeclaration").

### 2.3 Include-only libraries

Some libraries are consumed by header only. They have no module and no feature.

| Group | Libraries | Reason |
|---|---|---|
| Macro APIs | `preprocessor`, `mpl`, `fusion`, `proto`, `spirit`, `xpressive`, `typeof`, `vmd`, `phoenix`, `parameter`, `metaparse`, `function_types`, `tti`, `local_function`, `msm`, `foreach` | The public surface is a macro family; a named module cannot export macros |
| Compiler/defect fallbacks | `predef`, `static_assert`, `exception`, `describe`, `openmethod`, `scope_exit` | Macro-body API, a keyword module name, include+import ODR conflicts, or gcc CMI pendings bugs |

Some modules export a few names of these libraries (`boost::mpl::lambda`,
`boost::parameter::keyword`) because their own signatures mention them. Which
module does is not an interface to rely on: a program that spells such a name
includes the library's header.

`static_assert` cannot be a module at all: its name is a C++ keyword, so
`export module ...boost.static_assert;` is invalid. `boost/exception/all.hpp`
must be included by consumers: gcc 16.1 fails to load the module's pendings in
any real consumer translation unit.

### 2.4 Compiled libraries without a module

`log` and `unit-test-framework` ship compiled library TUs but no module
interface. Enable the feature and include the upstream headers:

```toml
[dependencies]
mcpplibs.mwrap.boost = { version = "1.92.0.1", features = ["log"] }
```

```cpp
#include <boost/log/trivial.hpp>
```

Boost.Test has two mutually exclusive forms: with `unit-test-framework` active
the framework TUs link and the consumer owns `main`; with it inactive, use the
official header-only aggregate `<boost/test/included/unit_test.hpp>`. Both forms
in one program double-define the framework symbols.

### 2.5 Unsupported libraries

`context`, `fiber`, `coroutine`, `locale`, `mpi`, `python`, `parameter_python`,
`graph_parallel`, `compute`, `mysql` and `redis` need assembly toolchains, ICU,
MPI, Python, OpenCL or OpenSSL beyond the vendored tree. They are not declared
and requesting them is an error.

## 3. Macros

A named module cannot export preprocessing macros. The macro surface is split:

| Surface | Entry | Use |
|---|---|---|
| Mapped object constants | `import mcpplibs.mwrap.boost.macros;` | `mcpplibs::mwrap::boost::macros::BOOST_VERSION`, `...::BOOST_LIB_VERSION` |
| Everything else | `#include <mwrap/boost/macros.hpp>` before the imports, or the specific upstream header | stringification, token pasting, conditional compilation, control flow, assertion families |

`version` is a thin module that re-exports `.macros`, so a consumer that wants
only the version constants can import `mcpplibs.mwrap.boost.version`. The
mapped entity has exactly one owner: `.macros`.

```cpp
import mcpplibs.mwrap.boost.macros;

static_assert(mcpplibs::mwrap::boost::macros::BOOST_VERSION == 109200);
const char* tag = mcpplibs::mwrap::boost::macros::BOOST_LIB_VERSION;   // "1_92"
```

An active macro expands even inside a qualified name. In a translation unit
that included `<boost/version.hpp>` (or `<mwrap/boost/macros.hpp>`), the
spelling above becomes `...::109200` and does not name the constant. Either use
the mapped constants from a translation unit without the raw macro, or record
the value and `#undef` it first:

```cpp
#include <mwrap/boost/macros.hpp>
import mcpplibs.mwrap.boost.macros;

constexpr int raw_version = BOOST_VERSION;
#undef BOOST_VERSION
#undef BOOST_LIB_VERSION
static_assert(mcpplibs::mwrap::boost::macros::BOOST_VERSION == raw_version);
```

The mapped values keep their type and evaluation frequency: `BOOST_VERSION` is
an `int`, `BOOST_LIB_VERSION` a `const char*`. Assertion macros stay macros —
`BOOST_ASSERT(expr)` evaluates `expr` once and disappears under `NDEBUG`; a
function cannot reproduce that. `tests/macros.cpp` and `tests/macros_raw.cpp`
cover both halves and the collision.

## 4. Features

Names are lowercase kebab-case. The module suffix keeps Boost's grouping
spelling, so feature `type-traits` enables `mcpplibs.mwrap.boost.type_traits`.

| Feature | Effect |
|---|---|
| `all-modules` | All 122 module entries (121 library interfaces + `macros`); not `log`, not `unit-test-framework` |
| `macros`, `version` | The mapping module and its thin re-export |
| `numeric-conversion`, `interval`, `odeint`, `ublas`, `numeric` | Split Boost.Numeric sub-libraries (`mcpplibs.mwrap.boost.numeric.{conversion,interval,odeint,ublas}`) and the backwards-compatible `numeric` aggregate facade |
| `backend-log-avx2`, `backend-log-ssse3` | Build-time Boost.Log dump implementation, x86_64 only, one per axis |
| `backend-asio-none`, `backend-asio-openssl`, `backend-asio-wolfssl` | Asio SSL/TLS backend, no SSL/TLS by default |
| `backend-asio-io-uring`, `backend-asio-io-uring-default` | Optional Linux-only Asio `io_uring` backend (`compat.liburing` 2.15), off by default |
| `backend-asio-header-only`, `backend-asio-separate-compilation` | Asio compilation mode (header-only by default, or separate compilation via `port/asio_src.cpp`) |
| `backend-regex-none`, `backend-regex-icu` | Regex Unicode backend, no ICU by default |

For standalone official Boost libraries whose headers live under a shared parent
directory (`boost/numeric/<sublib>/...`), the feature follows the official Boost
library name while the module name follows the header hierarchy:

| Feature | Module | Upstream headers |
|---|---|---|
| `numeric-conversion` | `mcpplibs.mwrap.boost.numeric.conversion` | `boost/numeric/conversion/**` |
| `interval` | `mcpplibs.mwrap.boost.numeric.interval` | `boost/numeric/interval/**`, `boost/numeric/interval.hpp` |
| `odeint` | `mcpplibs.mwrap.boost.numeric.odeint` | `boost/numeric/odeint/**`, `boost/numeric/odeint.hpp` |
| `ublas` | `mcpplibs.mwrap.boost.numeric.ublas` | `boost/numeric/ublas/**` |
| `numeric` | `mcpplibs.mwrap.boost.numeric` | Compatibility aggregate (`export import`s all four) |

Library features are additive across dependency edges. Enabling a feature adds its `implies` closure, so
selecting one library pulls exactly what its interface imports. Backend mutex groups select one member
when their parent library feature is active and a member is requested or a default is declared.

### 4.1 Build-time profiles

`backend-log-avx2` / `backend-log-ssse3` compile Boost.Log's AVX2/SSSE3 dump TUs
with per-TU `-mavx2` / `-mssse3` and the package-side dispatch macros. The base
build deliberately excludes those TUs (unconditional `<immintrin.h>` breaks
non-x86 targets). The optional `log.dump` mutex group is gated by `log`. Without a member
request the base dump implementation is used. mcpp rejects conflicting member
requests during resolution, and `build.mcpp` restricts both members to x86_64.

```toml
[dependencies]
mcpplibs.mwrap.boost = { version = "1.92.0.1", features = ["log"], backend = "log-avx2" }
```

### 4.2 Asio and Regex backend selection

Requires mcpp **2026.12.20.1** or newer. The `asio.*` and `regex.backend`
mutex groups activate when `asio` or `regex` is selected, including through
another library's `implies` closure.

| Group | Default | Alternative | Dependency |
|---|---|---|---|
| `asio.backend` | `backend-asio-none` | `backend-asio-openssl`, `backend-asio-wolfssl` | `compat.openssl` 3.5.10 or `compat.wolfssl` 5.9.4 with `asio` |
| `asio.io-uring` | *(optional, none)* | `backend-asio-io-uring`, `backend-asio-io-uring-default` | `compat.liburing` 2.15 on Linux (refused on non-Linux by `build.mcpp`) |
| `asio.compilation` | `backend-asio-header-only` | `backend-asio-separate-compilation` | None (compiles `port/asio_src.cpp`) |
| `regex.backend` | `backend-regex-none` | `backend-regex-icu` | `compat.icu` 78.3 when selected |

The default Asio backend has no TLS dependency, no `io_uring` dependency, and
compiles header-only. Explicitly select OpenSSL or wolfSSL to enable TLS; both
export `boost::asio::ssl` from the Asio module. On Linux (kernel 5.10+),
`backend-asio-io-uring` defines `BOOST_ASIO_HAS_IO_URING` (enabling async file
I/O such as `boost::asio::stream_file` and registered buffers alongside epoll),
and `backend-asio-io-uring-default` additionally defines
`BOOST_ASIO_HAS_IO_URING_AS_DEFAULT` to replace epoll. Selecting
`backend-asio-separate-compilation` defines `BOOST_ASIO_SEPARATE_COMPILATION`
and compiles `port/asio_src.cpp` (including SSL implementations when a TLS
backend is active). The ICU backend additionally exports `boost::u32regex`,
`make_u32regex`, Unicode matching, searching, replacement and iterators from the
Regex module. The `compat.icu` package builds ICU statically with the consumer
toolchain and embeds its Unicode data.

```toml
[dependencies]
mcpplibs.mwrap.boost = { version = "1.92.0.1", features = ["asio", "regex", "backend-asio-wolfssl", "backend-regex-icu"] }
```

For a single backend, `backend = "asio-wolfssl"` or `backend = "regex-icu"`
is shorthand for the corresponding feature. A member request requires its
parent feature to be active. An explicit choice replaces the group default
and its dependencies. Conflicting choices across dependencies are rejected
during resolution. The root can arbitrate with `override = true` on its
dependency declaration, or use a transitive decision as shown below.

```toml
[decisions."mcpplibs.mwrap.boost"]
features = ["backend-asio-openssl", "backend-regex-none"]
```

Use `mcpp why features` to inspect group choices and their sources. The
consumer examples under `examples/mutex-groups/` exercise backend selection,
transitive activation, conflicts and root arbitration.

### 4.3 Asio compile-time macros (`[defines.*]`)

Requires mcpp **2026.12.20.1** or newer. Non-backend Boost.Asio compile-time
configuration macros are declared as mcpp assignable macros in
`mcpp/defines/asio.toml` (all `scope = "interface"`, `default = false` so
default builds emit no extra `-D` flags):

- **Value-configured macros**: `BOOST_ASIO_CONCURRENCY_HINT_DEFAULT`,
  `BOOST_ASIO_CONCURRENCY_HINT_1` (integer string or
  `BOOST_ASIO_CONCURRENCY_HINT_{UNSAFE,UNSAFE_IO,SAFE}`),
  `BOOST_ASIO_HASH_MAP_BUCKETS` (comma-separated primes with **no spaces**,
  e.g. `"3,13,23,53"`), `BOOST_ASIO_STRAND_IMPLEMENTATIONS` (`>= 1`),
  `BOOST_ASIO_RECYCLING_ALLOCATOR_CACHE_SIZE` (`>= 1`),
  `BOOST_ASIO_CUSTOM_HANDLER_TRACKING` (path string with no spaces visible to
  the package build, e.g. an absolute path), `BOOST_ASIO_VERSION_NAMESPACE`,
  `BOOST_ASIO_CORO_VALUE_INIT`, `BOOST_ASIO_THREAD_KEYWORD`.
- **Boolean/presence switches** (`type = "integer"`, `min = 1`, `max = 1`,
  `default = false`): pass `1` to define or `false` to leave undefined (`0` is
  rejected so `#ifdef` checks cannot misread it as enabled). Covers:
  - API & deprecation: `BOOST_ASIO_NO_DEPRECATED` (turns `BOOST_ASIO_SYNC_OP_VOID`
    into `void`), `BOOST_ASIO_DISABLE_DEPRECATED_MSG`,
    `BOOST_ASIO_NO_EXTENSIONS`, `BOOST_ASIO_NO_TS_EXECUTORS`,
    `BOOST_ASIO_USE_TS_EXECUTOR_AS_DEFAULT`, `BOOST_ASIO_NO_DYNAMIC_BUFFER_V1`,
    `BOOST_ASIO_NO_EXCEPTIONS`, `BOOST_ASIO_NO_TYPEID`,
    `BOOST_ASIO_NO_IOSTREAM`.
  - Debugging & diagnostics: `BOOST_ASIO_ENABLE_HANDLER_TRACKING`,
    `BOOST_ASIO_{ENABLE,DISABLE}_BUFFER_DEBUGGING`,
    `BOOST_ASIO_DISABLE_ERROR_LOCATION`,
    `BOOST_ASIO_{ENABLE,DISABLE}_HANDLER_TYPE_REQUIREMENTS[_ASSERT]`.
  - Performance & allocation: `BOOST_ASIO_DISABLE_SMALL_BLOCK_RECYCLING`,
    `BOOST_ASIO_DISABLE_AWAITABLE_FRAME_RECYCLING`,
    `BOOST_ASIO_ENABLE_SEQUENTIAL_STRAND_ALLOCATION`,
    `BOOST_ASIO_DISABLE_HANDLER_HOOKS`, `BOOST_ASIO_DISABLE_VISIBILITY`,
    `BOOST_ASIO_DISABLE_STD_ATOMIC_WAIT`,
    `BOOST_ASIO_DISABLE_STD_ALIGNED_ALLOC`.
  - OS reactor, I/O facilities & workarounds: `BOOST_ASIO_ENABLE_VERSION_NAMESPACE`,
    `BOOST_ASIO_DISABLE_{EPOLL,EVENTFD,TIMERFD,FUTEX,KQUEUE,DEV_POLL,IOCP,WINDOWS_SRWLOCK,CONNECTEX,SIGACTION,GETADDRINFO,FENCED_BLOCK,THREAD_KEYWORD_EXTENSION,SSIZE_T,SECURE_RTL}`,
    `BOOST_ASIO_DISABLE_{FILE,PIPE,SERIAL_PORT,LOCAL_SOCKETS,POSIX_STREAM_DESCRIPTOR,WINDOWS_STREAM_HANDLE,WINDOWS_RANDOM_ACCESS_HANDLE,WINDOWS_OBJECT_HANDLE,WINDOWS_OVERLAPPED_PTR,SIGNAL,THREADS,CO_AWAIT,BOOST_CONTEXT_FIBER,BOOST_SOURCE_LOCATION}`,
    `BOOST_ASIO_ENABLE_CANCELIO`, `BOOST_ASIO_NO_{NOMINMAX,DEFAULT_LINKED_LIBS}`,
    `BOOST_ASIO_DISABLE_{CLR_WORKAROUND,OBJC_WORKAROUND,CXX11_MACROS}`.

```toml
[dependencies]
mcpplibs.mwrap.boost = { version = "1.92.0.1", features = ["asio"], defines = { BOOST_ASIO_NO_DEPRECATED = 1, BOOST_ASIO_CONCURRENCY_HINT_1 = "BOOST_ASIO_CONCURRENCY_HINT_UNSAFE" } }
```

Use `mcpp why defines` to inspect resolved values and their sources.
Backend-owned macros (`BOOST_ASIO_USE_WOLFSSL`, `BOOST_ASIO_HAS_IO_URING`,
`BOOST_ASIO_HAS_IO_URING_AS_DEFAULT`, `BOOST_ASIO_SEPARATE_COMPILATION`) are
configured through the mutex groups in §4.2 instead. Function-like macros
(`BOOST_ASIO_ERROR_LOCATION(e)`, `BOOST_ASIO_ASSUME(expr)`) and
Boost-incompatible modes (`BOOST_ASIO_STANDALONE`,
`BOOST_ASIO_NO_WIN32_LEAN_AND_MEAN`) are intentionally omitted.

## 5. Platforms, ABI and runtime

Verified CI legs: Linux x86_64 and arm64 with GCC 16.1 and LLVM 23.1.3,
macOS arm64 with LLVM 23.1.3 (Apple linker; lld-macho duplicates a zero-unwind
entry), Windows x86_64 with native MSVC 14.52 (`cl.exe`, Windows SDK
10.0.26100.0) and clang-msvc (LLVM 23.1.3). MinGW and external-SDK libraries
are not claimed.

Two clang defects affect modules on clang-msvc (llvm 22.1.8 and 23.1.3); both
are in the importing translation unit, so the package cannot work around them
for you:

- A throw that comes from a module gets MSVC-ABI exception metadata without the
  copy constructor unless the TU itself checks a throw of the same type
  (clice-io/xclang#27, fix pending as llvm/llvm-project#114075). Copying such an
  exception (`std::make_exception_ptr`, `std::current_exception`, asio's
  `use_future`, cobalt's promises) is then bitwise, and the process ends with
  heap corruption (0xC0000374). A TU that copies Boost exceptions can name a
  throw of the type in a function it never calls, e.g.
  `[[maybe_unused]] static void f() { throw boost::system::system_error(boost::system::error_code()); }`.
- With `import std;` before a Boost module whose global module fragment includes
  `<future>` (math, asio), clang may merge MSVC's ppltasks so that `std::async`
  reads a null scheduler and crashes. Importing the Boost module first avoided it
  in the tests.

ABI-relevant configuration is fixed by the package, not by the consumer:

- `BOOST_FILESYSTEM_VERSION=3` and `BOOST_THREAD_VERSION=2` — the upstream
  defaults the exports were generated against, pinned so an environment cannot
  desynchronize the module interface from the library TUs;
- `BOOST_ALL_NO_LIB`, `_MT`, `WIN32_LEAN_AND_MEAN`, `SECURITY_WIN32`;
- thread TUs additionally get `BOOST_THREAD_BUILD_LIB` (per-glob, never
  propagated);
- C++23, exceptions and RTTI on, the root's toolchain stdlib and runtime;
- the build profile decides `NDEBUG`: a release build takes Boost.uBLAS's fast
  size-check path, so the uBLAS entity that only exists in checked builds
  (`same_impl_ex`) is exported only there — the module follows the header, and a
  consumer cannot use it in a release program any more than with raw headers.

A consumer defining one of those macros does not change what is frozen in the
BMI. Configurations outside this set must use header-only consumption
(`#include`), not the modules.

## 6. Aggregate limits

- GCC 16.1 ICEs while writing the BMI of any module that re-exports
  `mcpplibs.mwrap.boost.sort` indirectly through the umbrella. Native MSVC
  likewise rejects re-exporting both `mcpplibs.mwrap.boost.range` (which
  exports function `boost::sort`) and `mcpplibs.mwrap.boost.sort` (which opens
  namespace `boost::sort`) in the same aggregate module with C2757. The root
  module leaves `sort` out under GCC and under MSVC when `range` is active, and
  emits a warning; import `mcpplibs.mwrap.boost.sort` directly (allowed and
  unaffected).
- Clang's 2^31 source-location limit can be reached while building the whole
  `all-modules` closure. Import library groups instead of the umbrella; the
  limit is a compiler boundary, not a package defect.
- Group-level success does not prove the umbrella closure: `all-modules` is a
  module set, not a claim that every compiler can aggregate it.
- `mcpplibs.mwrap.boost.core` does not export `boost::size` (upstream
  `boost/core/size.hpp`, `using std::size;`): exported, it is ambiguous with
  Boost.Range's `boost::size` in every consumer that imports both. Call
  `std::size`, or import `mcpplibs.mwrap.boost.range` for `boost::size`.
- `mcpplibs.mwrap.boost.cobalt` does not provide `main`. `boost/cobalt.hpp`
  includes `boost/cobalt/main.hpp`, which defines the program's `main` to run
  the user's `co_main`; in a module's global module fragment that definition
  would reach every importer, and Clang then rejects a consumer's own `main`.
  The module has the other headers of `boost/cobalt.hpp`. A program written with
  `co_main` includes `<boost/cobalt/main.hpp>` itself, before the import
  (tested on GCC and Clang by `tests/cobalt/co_main.cpp`):

  ```cpp
  #include <boost/cobalt/main.hpp>
  import mcpplibs.mwrap.boost.cobalt;

  boost::cobalt::main co_main(int argc, char* argv[]) { co_return 0; }
  ```

  A program with its own `main` runs coroutines with `boost::cobalt::run`.
- `mcpplibs.mwrap.boost.geometry` does not include
  `boost/geometry/geometries/adapted/boost_fusion.hpp`. That header adapts every
  Fusion sequence as a point, and other headers of the module make
  `boost::tuple`, `boost::array` and `std::pair` Fusion sequences; with both in
  one global module fragment, a `boost::tuple` point matches two partial
  specializations of `traits::tag` and the `boost::tuple` adaptation cannot be
  used. A consumer that adapts Fusion sequences includes the header itself,
  before the import (as `tests/geometry/examples_core_geometries_6.cpp` does).

## 7. Migrating from `ZheFeng7110.boost`

| Old | New |
|---|---|
| `[dependencies.ZheFeng7110] boost = "1.92.0.0.0.1"` | `[dependencies] mcpplibs.mwrap.boost = { version = "1.92.0.1", features = [...] }` |
| `import boost.optional;` | `import mcpplibs.mwrap.boost.optional;` |
| `import boost;` | `import mcpplibs.mwrap.boost;` |
| `features = ["type_traits"]` | `features = ["type-traits"]` |
| `features = ["all"]` | `features = ["all-modules"]` |
| `boost::BOOST_VERSION` (old wrapper extension) | `mcpplibs::mwrap::boost::macros::BOOST_VERSION` |

`boost::optional<int>`, `boost::filesystem::path` and every other upstream
entity are unchanged. The old package's versions, tags and archives stay
immutable; this is a new identity, not a rename.

## 8. Toolchain pin and tests

The tested build tool is pinned in `xlings.toml` (`mcpp 2026.12.24.1`); CI runs
the same pin on every leg. Generation (regenerating export lists or auditing
headers) additionally needs the clang++ 23.1.3 pinned in `xlings.toml` and the
pinned MinGW sysroot under `tools/`; ordinary consumers only use the committed
generated files.

```sh
mcpp build --features optional  # build the selected features
mcpp test                       # every tests/*.cpp as its own program
mcpp test optional              # one test by pattern
mcpp test --features unit-test-framework   # compiled Boost.Test form
```

Per-OS shells, ABI variants and the include-only lists above define what the
test matrix covers; a build-only result is reported as such in CI.
