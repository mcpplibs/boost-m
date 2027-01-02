---
subject: features
status: active
---

# Boost.Asio 可赋值宏（`[defines.*]`）与 `io_uring` / 分离编译互斥组封装设计

> 日期：2026-12-31 · 关联议题：[#31](https://github.com/mcpplibs/boost-m/issues/31) ·
> 关联 PR：[#32](https://github.com/mcpplibs/boost-m/pull/32)（分支 `feat/asio-config` → `boost-1.92.0`）
>
> 参考：[门控互斥特性组（`[feature-mutex-groups.*]`）在 `asio` 与 `regex` 上的封装设计、实测与遗留问题](2026-12-14-feature-mutex-groups-asio-regex-design.md)、
> [Usage Guide](../../docs/usage.md)、[使用指南](../../docs/usage.zh.md)。

## 0. 结论

针对 [#31](https://github.com/mcpplibs/boost-m/issues/31) 提出的 `BOOST_ASIO_NO_DEPRECATED` 等 Boost.Asio 编译期配置需求，本轮对 `upstream/boost/boost/asio/` 全部配置宏完成系统梳理，并基于 `mcpp >= 2026.12.20.1` 的可赋值宏（SPEC-004 §8.2）与门控互斥特性组（SPEC-004 §8.3）落地**双轨封装方案**：

1. **轨道 A（涉及外部依赖或额外编译单元 → 门控互斥组）**：在 [`mcpp/features/asio.toml`](../../mcpp/features/asio.toml) 中保留 `asio.backend`（SSL/TLS），新增可选组 `asio.io-uring`（Linux `compat.liburing = "2.15"`，非 Linux 由 [`build.mcpp`](../../build.mcpp) 拒绝）与 `asio.compilation`（`backend-asio-header-only` 默认 vs `backend-asio-separate-compilation` + [`port/asio_src.cpp`](../../port/asio_src.cpp)）。
2. **轨道 B（纯宏值 / 开关配置 → 可赋值宏 `[defines.*]`）**：新增 [`mcpp/defines/asio.toml`](../../mcpp/defines/asio.toml)（69 个宏，全部 `default = false`，布尔开关统一 `type = "integer", min = 1, max = 1`），通过 [`mcpp/mcpp.toml.in`](../../mcpp/mcpp.toml.in) 的 `##@include "mcpp/defines/*.toml"` 装配进 [`mcpp.toml`](../../mcpp.toml)。默认构建不发送任何额外 `-D`，零缓存与 ABI 漂移。
3. **模块导出层全量适配**：
   - 在 [`tools/export_policy.toml`](../../tools/export_policy.toml) 补齐全部裁剪宏与分离编译的导出守卫（含 `beast` 的 `BOOST_ASIO_NO_DYNAMIC_BUFFER_V1` 守卫），并在 [`src/asio.cppm`](../../src/asio.cppm) 按 `BOOST_ASIO_HAS_CO_AWAIT` / `BOOST_ASIO_HAS_BOOST_CONTEXT_FIBER` 条件包含头文件；
   - 在 [`patches/asio.patch`](../../patches/asio.patch) 修复 3 处上游配置宏边界缺陷；
   - 在 [`tools/gen_exports.py`](../../tools/gen_exports.py) 新增 `[[<lib>.inline-namespace-macro]]` 策略，使 [`generated/exports/asio.inc`](../../generated/exports/asio.inc) 与 [`generated/exports/beast.inc`](../../generated/exports/beast.inc) 在 `BOOST_ASIO_ENABLE_VERSION_NAMESPACE` / `BOOST_ASIO_VERSION_NAMESPACE` 下通过 `BOOST_ASIO_INLINE_NAMESPACE_BEGIN/END` 正确进入内联版本命名空间，解决原生 MSVC C2872 符号歧义。
4. **工具链与 CI 适配**：`mcpp` 下限升至 `>=2026.12.20.1`（[`xlings.toml`](../../xlings.toml) 与 CI 固定 `2026.12.24.1`）；更新 [`tools/ci/test_template.py`](../../tools/ci/test_template.py) 适配 `$MCPP_HOME/xpkgs` 目录布局，并将工作流中已废弃且被 `--strict` 拒绝的 `MCPP_VENDORED_XLINGS` 迁移为 `MCPP_XLINGS_PROVIDER=xlings` 与 `MCPP_XLINGS_HOME`。

## 1. 背景与上游宏全量调研

### 1.1 扫描范围与遗漏补全

对照 `upstream/boost/boost/asio/`（扫描 629 个头文件，提取全部 209 个非内部预处理宏）、`mcpp` SPEC-004 §8.2/§8.3、`generated/exports/asio.inc` 与 `mcpp/features/asio.toml`，在初始调研基础上补全了 18 类/项可配置宏：

| 类别 | 补全宏 | 说明 |
|---|---|---|
| Windows / POSIX 句柄与设备禁用 | `BOOST_ASIO_DISABLE_POSIX_STREAM_DESCRIPTOR`、`BOOST_ASIO_DISABLE_WINDOWS_STREAM_HANDLE`、`BOOST_ASIO_DISABLE_WINDOWS_RANDOM_ACCESS_HANDLE`、`BOOST_ASIO_DISABLE_WINDOWS_OBJECT_HANDLE`、`BOOST_ASIO_DISABLE_WINDOWS_OVERLAPPED_PTR` | 禁用对应平台描述符/句柄类（影响导出表） |
| OS 原语禁用 | `BOOST_ASIO_DISABLE_SIGACTION`、`BOOST_ASIO_DISABLE_SIGNAL`、`BOOST_ASIO_DISABLE_GETADDRINFO`、`BOOST_ASIO_DISABLE_THREAD_KEYWORD_EXTENSION`、`BOOST_ASIO_DISABLE_SSIZE_T`、`BOOST_ASIO_DISABLE_SECURE_RTL` | 禁用对应 OS 原语、TLS 关键字扩展、`ssize_t` 或 MSVC 安全 CRT |
| 编译模式 | `BOOST_ASIO_DYN_LINK` | 启用 DLL 导出/导入（隐含分离编译，本轮暂不暴露） |
| 编译器/语言变通 | `BOOST_ASIO_DISABLE_CLR_WORKAROUND`、`BOOST_ASIO_DISABLE_OBJC_WORKAROUND`、`BOOST_ASIO_DISABLE_CXX11_MACROS` | 关闭 `/clr`、ObjC++ 变通或历史 C++11 兼容宏 |
| Boost 子库禁用补全 | `BOOST_ASIO_DISABLE_BOOST_CONTEXT_FIBER`、`BOOST_ASIO_DISABLE_BOOST_SOURCE_LOCATION` | `BOOST_ASIO_STANDALONE` 未包含的两项（共 13 个 `DISABLE_BOOST_*` 宏） |
| 非 `STD_` 前缀语言特性禁用 | `BOOST_ASIO_DISABLE_CO_AWAIT` 及 `CONCEPTS` / `INLINE_VARIABLES` / `NOEXCEPT_FUNCTION_TYPE` / `RETURN_TYPE_DEDUCTION` / `VARIABLE_TEMPLATES` / `SFINAE_VARIABLE_TEMPLATES` / `CONSTANT_EXPRESSION_SFINAE` / `WORKING_EXPRESSION_SFINAE` / `VARIADIC_LAMBDA_CAPTURES` / `STRING_VIEW` / `SOURCE_LOCATION` / `SNPRINTF` | 其中仅保留对 C++23 模块有实际裁剪意义的 `BOOST_ASIO_DISABLE_CO_AWAIT` |

### 1.2 不纳入 `[defines.*]` 的宏与否决理由

| 类别 | 宏 | 决定与原因 |
|---|---|---|
| 函数式宏 | `BOOST_ASIO_ERROR_LOCATION(e)`、`BOOST_ASIO_ASSUME(expr)` | **不暴露**：mcpp SPEC-004 §8.2 要求 `[defines.<MACRO>]` 的键必须是合法 C 标识符，且渲染后的宏值禁止包含空白字符（否则触发 `define-owner` / `define-value`）。仅保留开关宏 `BOOST_ASIO_DISABLE_ERROR_LOCATION`。 |
| 后端依赖 / 额外 TU 宏 | `BOOST_ASIO_USE_WOLFSSL`、`BOOST_ASIO_HAS_IO_URING`、`BOOST_ASIO_HAS_IO_URING_AS_DEFAULT`、`BOOST_ASIO_SEPARATE_COMPILATION`、`BOOST_ASIO_HEADER_ONLY`、`BOOST_ASIO_DYN_LINK` | **禁止写入 `[defines.*]`**：涉及第三方依赖（`compat.wolfssl` / `compat.liburing`）或专属实现 TU（`port/asio_src.cpp`），必须归属 `[feature-mutex-groups.asio.*]`；若同时声明于 `[defines.*]` 会违反 mcpp `define-owner` 唯一归属约束。`BOOST_ASIO_DYN_LINK` 暂留待后续 DLL 需求评估。 |
| 与 `boost-m` 模块架构冲突或无效 | `BOOST_ASIO_STANDALONE`、`BOOST_ASIO_NO_WIN32_LEAN_AND_MEAN` | **不暴露**：[`src/asio.cppm`](../../src/asio.cppm) 显式 `export import` 多个 Boost 模块且导出 `boost::array` / `boost::system::error_code`，开启 `STANDALONE` 会破坏模块接口与下游 `beast`/`cobalt`/`process`/`mqtt5`；[`mcpp/mcpp.toml.in`](../../mcpp/mcpp.toml.in) 已在 `[build].defines` 全局固定 `WIN32_LEAN_AND_MEAN`，`NO_WIN32_LEAN_AND_MEAN` 无法生效。 |
| C++11/14/17/20 降级开关 | 大部分 `BOOST_ASIO_DISABLE_STD_*`、`BOOST_ASIO_HAS_*` 及 `BOOST_ASIO_DISABLE_BOOST_*` | **不暴露**：`boost-m` 固定 C++23 与 Boost 1.92，强行降级只会破坏模板兼容性与导出表。仅保留确有调优或解耦价值的 4 项：`BOOST_ASIO_DISABLE_STD_ATOMIC_WAIT`、`BOOST_ASIO_DISABLE_STD_ALIGNED_ALLOC`、`BOOST_ASIO_DISABLE_BOOST_CONTEXT_FIBER`、`BOOST_ASIO_DISABLE_BOOST_SOURCE_LOCATION`。 |

此外，受 mcpp 值字面量禁止空格的约束，两个字符串型宏在 [`docs/usage.md`](../../docs/usage.md) / [`docs/usage.zh.md`](../../docs/usage.zh.md) 中明确了使用限制：
- `BOOST_ASIO_HASH_MAP_BUCKETS`：必须传递无空格逗号列表（如 `"3,13,23,53"`）；
- `BOOST_ASIO_CUSTOM_HANDLER_TRACKING`：`boost-m` 编译时不可见消费者私有 `include_dirs`，路径须无空格且为全局可见路径或绝对路径。

## 2. 详细设计

### 2.1 清单装配与生成器校验

- 在 [`mcpp/mcpp.toml.in`](../../mcpp/mcpp.toml.in) 末尾新增 `##@include "mcpp/defines/*.toml"`，按库拆分可赋值宏片段（首个文件为 [`mcpp/defines/asio.toml`](../../mcpp/defines/asio.toml)，便于后续扩展 `thread.toml`、`nowide.toml`、`math.toml`），并将 `mcpp/defines/*.toml` 纳入 [`tombi.toml`](../../tombi.toml) 的格式化与检查范围。
- 本轮不修改 `docs/specs/`（`BOOST-M-SPEC-001` 仍在独立分支 `docs/specs` 演进，待合入后再同步补录 `mcpp/defines/*.toml` 条款）。
- 扩展 [`tools/gen_features.py`](../../tools/gen_features.py) 的 `validate_rendered_manifest()`：
  1. 校验每个 `[defines.<NAME>]` 的宏名合法性（C 标识符）、`type`（`integer` / `string` / `enum`）、`default`（`false` 或符合类型且无空白字符的值）、整型 `min <= max` 与枚举 `values` 合法性；
  2. 收集 `[build].defines`、`[features.*].defines` 与 `[target.*.build].defines` 中的全部固定宏名，拒绝与 `[defines.*]` 重名（在清单生成期即拦截 mcpp `define-owner` 错误）；
  3. 补全 `[target.*.feature-deps.<f>]` 的未知 feature 检查。
- 在 [`tools/tests/test_gen_features.py`](../../tools/tests/test_gen_features.py) 补充单测覆盖上述全部校验分支。

### 2.2 双轨配置模型

#### 轨道 A：门控互斥组（[`mcpp/features/asio.toml`](../../mcpp/features/asio.toml)）

| 互斥组 | 成员 | 默认值 | 宏 / 依赖 / 源码 | 平台约束 |
|---|---|---|---|---|
| `asio.backend`（既有） | `backend-asio-none`、`backend-asio-openssl`、`backend-asio-wolfssl` | `backend-asio-none` | OpenSSL 3.5.10 / wolfSSL 5.9.4 (`asio`) | 全平台 |
| `asio.io-uring`（新增，可选） | `backend-asio-io-uring`、`backend-asio-io-uring-default` | 无（默认零激活、零依赖） | `BOOST_ASIO_HAS_IO_URING`（及 `BOOST_ASIO_HAS_IO_URING_AS_DEFAULT`）；Linux 下 `[target.'cfg(os = "linux")'.feature-deps.*]` 拉取 `compat.liburing = "2.15"` | 非 Linux 由 [`build.mcpp`](../../build.mcpp) 报错拒绝 |
| `asio.compilation`（新增） | `backend-asio-header-only`、`backend-asio-separate-compilation` | `backend-asio-header-only` | `separate-compilation` 定义 `BOOST_ASIO_SEPARATE_COMPILATION` 并编译独占源文件 [`port/asio_src.cpp`](../../port/asio_src.cpp)（内含 `<boost/asio/impl/src.hpp>` 与 SSL 条件 `<boost/asio/ssl/impl/src.hpp>`） | 全平台 |

`tools/gen_features.py` 原有的后端独占源文件扣除机制自动把 `port/asio_src.cpp` 从 `[build].sources` 中扣除，确保 header-only 模式下完全不编译该 TU。

#### 轨道 B：可赋值宏（[`mcpp/defines/asio.toml`](../../mcpp/defines/asio.toml)）

共声明 **69 个宏**，全部 `default = false`（未定义态），分为 7 组：

1. **值配置型宏（9 个）**：
   - `type = "string", default = false`：`BOOST_ASIO_CONCURRENCY_HINT_DEFAULT`、`BOOST_ASIO_CONCURRENCY_HINT_1`、`BOOST_ASIO_HASH_MAP_BUCKETS`、`BOOST_ASIO_CUSTOM_HANDLER_TRACKING`、`BOOST_ASIO_VERSION_NAMESPACE`、`BOOST_ASIO_CORO_VALUE_INIT`、`BOOST_ASIO_THREAD_KEYWORD`；
   - `type = "integer", default = false, min = 1`：`BOOST_ASIO_STRAND_IMPLEMENTATIONS`、`BOOST_ASIO_RECYCLING_ALLOCATOR_CACHE_SIZE`。
2. **开关型宏（60 个）**：覆盖 ABI 版本命名空间与平台/编译器变通（8）、OS reactor 与底层原语控制（14）、I/O 设施与特性裁剪（14）、调试与诊断（8）、性能与内存分配（7）、API 兼容与废弃（9）。
   - 全部统一采用 `type = "integer", default = false, min = 1, max = 1`：消费者写 `= 1` 启用或 `= false` 显式关闭/仲裁；`min = 1, max = 1` 在解析期拒绝误写 `= 0`，避免上游 `#ifdef` 把 `-DMACRO=0` 误判为已定义的常见陷阱。

### 2.3 导出守卫、条件门面与上游补丁

1. **导出守卫（[`tools/export_policy.toml`](../../tools/export_policy.toml)）**：
   - 为所有会影响导出集的宏补齐 `[[asio.guard]]`（`BOOST_ASIO_NO_DEPRECATED`、`NO_EXTENSIONS`、`NO_TS_EXECUTORS`、`NO_DYNAMIC_BUFFER_V1`、`NO_IOSTREAM`、`NO_EXCEPTIONS`、`DISABLE_{SERIAL_PORT,PIPE,LOCAL_SOCKETS,POSIX_STREAM_DESCRIPTOR,WINDOWS_*,FENCED_BLOCK,CO_AWAIT,THREADS,BOOST_CONTEXT_FIBER}` 等）；
   - 为 `BOOST_ASIO_SEPARATE_COMPILATION` 补齐 `.ipp` 内部辅助符号的 `defined(BOOST_ASIO_HEADER_ONLY)` 守卫（分离编译模式下这些内联辅助实现仅在 `port/asio_src.cpp` 中定义，不在模块 GMF 头文件里可见）；
   - 为 `beast` 补充 `!defined(BOOST_ASIO_NO_DYNAMIC_BUFFER_V1)` 守卫保护 `boost::beast::buffer_ref` 与 `boost::beast::ref`。
2. **条件门面头文件（[`src/asio.cppm`](../../src/asio.cppm)）**：
   - `<boost/asio/experimental/{awaitable_operators,co_composed,co_spawn,use_coro}.hpp>` 置于 `#if defined(BOOST_ASIO_HAS_CO_AWAIT)` 下；
   - `<boost/asio/spawn.hpp>` 置于 `#if defined(BOOST_ASIO_HAS_BOOST_CONTEXT_FIBER)` 下。
3. **上游边界补丁（[`patches/asio.patch`](../../patches/asio.patch)、[`patches/README.md`](../../patches/README.md)）**：
   - `boost/asio/fwd.hpp`：为 `typedef basic_streambuf<> streambuf;` 补上 `#if !defined(BOOST_ASIO_NO_IOSTREAM)`，与 `basic_streambuf_fwd.hpp` 一致；
   - `boost/asio/experimental/use_coro.hpp`：在 `BOOST_ASIO_USE_TS_EXECUTOR_AS_DEFAULT` 下改为 `class executor; typedef executor any_io_executor;`，避免与 `fwd.hpp` 的 `typedef` 冲突；
   - `boost/asio/posix/descriptor_base.hpp`：当 POSIX 管道启用（`BOOST_ASIO_HAS_PIPE` 且非 Windows）时同样声明 `descriptor_base`，避免禁用 `POSIX_STREAM_DESCRIPTOR` 后 `detail/reactive_descriptor_service.hpp` 编译失败。

### 2.4 内联版本命名空间导出包装（解决 MSVC C2872）

**问题发现**：PR #32 首次跑全平台 CI 时，`examples/mutex-groups/asio-config`（启用 `BOOST_ASIO_ENABLE_VERSION_NAMESPACE = 1`）在 Linux GCC/Clang 与 macOS Clang 上均通过，但在原生 MSVC 14.52（`windows-msvc-x86_64`）上编译 [`src/asio.cppm`](../../src/asio.cppm) 失败：

```text
generated/exports/asio.inc(470): error C2872: 'buffer_literals': ambiguous symbol
generated/exports/asio.inc(469): note: could be 'boost::asio::buffer_literals'
upstream/boost/boost/asio/buffer.hpp(2736): note: or 'boost::asio::v103802_acefoq::buffer_literals'
```

**根因**：开启版本命名空间后，Boost.Asio 把 `boost::asio` 下的全部实体和子命名空间包裹在 `BOOST_ASIO_INLINE_NAMESPACE_BEGIN`（展开为 `inline namespace v103802_acefoq {`）与 `BOOST_ASIO_INLINE_NAMESPACE_END` 中。按 C++ [namespace.def]/5，在 `namespace boost::asio` 下直接重开 `namespace buffer_literals {` 应扩展内联命名空间中的 `v103802_acefoq::buffer_literals`（GCC/Clang 均按标准实现）；但 MSVC 未在内联命名空间中查找已有子命名空间，反而新建了一个空的兄弟命名空间 `boost::asio::buffer_literals`，导致紧随其后的 `using boost::asio::buffer_literals::...;` 立即产生二义性。

**修复方案**：
- 在 [`tools/gen_exports.py`](../../tools/gen_exports.py) 引入通用声明式策略 `[[<lib>.inline-namespace-macro]]`（字段：`namespace`、`begin`、`end`、`reason`）。当 `emit_inc()` 写出匹配前缀 `prefix` 的命名空间块时，在 `prefix` 之后自动插入 `begin` 并在对应闭合处插入 `end`：
  ```cpp
  export namespace boost { namespace asio { BOOST_ASIO_INLINE_NAMESPACE_BEGIN namespace buffer_literals {
    using boost::asio::buffer_literals::operator""_buf;
  } BOOST_ASIO_INLINE_NAMESPACE_END }}
  ```
  当未启用版本命名空间时，两个宏展开为空，语义与先前完全等价；启用后，MSVC 直接重开内联版本命名空间下的真实子命名空间，消除兄弟命名空间冲突，且同时使所有导出实体在三端都落入与原始声明一致的内联命名空间（保持 ADL 一致性）。
- 在 [`tools/export_policy.toml`](../../tools/export_policy.toml) 中为 `asio` 和 `beast`（[`generated/exports/beast.inc`](../../generated/exports/beast.inc) 也打开了 `boost::asio::ssl`）配置该策略，全量重新生成导出文件（仅 `asio.inc` 42 个块与 `beast.inc` 1 个块的开闭行变更，其余 116 个库零差异）。
- 在 [`tools/ci/check_reachable.py`](../../tools/ci/check_reachable.py) 中用 `_CLOSE_BLOCK` 正则替代 `not s.strip("}")` 以识别带宏的闭合行，并在 [`tools/tests/test_check_reachable.py`](../../tools/tests/test_check_reachable.py) 与 [`tools/tests/test_gen_exports_newlines.py`](../../tools/tests/test_gen_exports_newlines.py) 补充单测。

### 2.5 `mcpp 2026.12.24.1` 工具链升级与 CI 适配

PR #32 将 `mcpp` 固定版本由 `2026.12.18.1` 升级至 `2026.12.24.1` 后，CI 暴露出两处与新版 mcpp 行为变更相关的历史脚本问题：

1. **模板测试 fixture 路径迁移（[`tools/ci/test_template.py`](../../tools/ci/test_template.py)）**：
   - `mcpp 2026.12.24.1` 将已安装包的存储目录从 `$MCPP_HOME/registry/data/xpkgs` 迁移至 `$MCPP_HOME/xpkgs`。
   - 更新 `install_fixture()` 在 `$MCPP_HOME/xpkgs/<namespace>-x-<name>/<version>/<name>-<version>` 建立工作树符号链接，链接 donor `xpkgs` 时显式跳过当前包以防污染 donor 目录，同时保留 `registry/{bin,subos,config}` 的条件链接以兼容 builtin provider。
2. **移除已废弃环境变量 `MCPP_VENDORED_XLINGS`（[`.github/workflows/tests.yml`](../../.github/workflows/tests.yml)、[`.github/actions/setup-generator/action.yml`](../../.github/actions/setup-generator/action.yml)）**：
   - `mcpp >= 2026.12.20.1` 废弃并忽略 `MCPP_VENDORED_XLINGS`，且 `mcpp build --strict`（`test_template.py` 使用）会直接以退出码 2 拒绝构建。
   - 统一替换为 `MCPP_XLINGS_PROVIDER=xlings` 与 `MCPP_XLINGS_HOME=$(dirname "$(dirname "$XLINGS_EXECUTABLE")")`。

## 3. 消费者示例与验证记录

### 3.1 新增消费者示例

在 `examples/mutex-groups/` 下新增 3 个独立消费者工程并接入 [`tools/ci/test_mutex_groups.py`](../../tools/ci/test_mutex_groups.py) 与 [`.github/workflows/tests.yml`](../../.github/workflows/tests.yml)：

- [`examples/mutex-groups/asio-config/mcpp.toml`](../../examples/mutex-groups/asio-config/mcpp.toml)：组合测试 `BOOST_ASIO_NO_DEPRECATED = 1`（`static_assert` 验证 `socket::open/close` 返回 `void`，直接验收 #31）、`BOOST_ASIO_CONCURRENCY_HINT_1 = "BOOST_ASIO_CONCURRENCY_HINT_UNSAFE"`、`BOOST_ASIO_STRAND_IMPLEMENTATIONS = 67`、`BOOST_ASIO_RECYCLING_ALLOCATOR_CACHE_SIZE = 4`、`BOOST_ASIO_HASH_MAP_BUCKETS = "3,13,23,53"`、`BOOST_ASIO_DISABLE_ERROR_LOCATION = 1` 与 `BOOST_ASIO_ENABLE_VERSION_NAMESPACE = 1`。
- [`examples/mutex-groups/asio-separate/mcpp.toml`](../../examples/mutex-groups/asio-separate/mcpp.toml)：验证 `backend-asio-separate-compilation` 编译 [`port/asio_src.cpp`](../../port/asio_src.cpp) 并正确链接运行。
- [`examples/mutex-groups/asio-io-uring/mcpp.toml`](../../examples/mutex-groups/asio-io-uring/mcpp.toml)：验证 Linux 下 `backend-asio-io-uring` 拉取 `compat.liburing = "2.15"` 并使用 `boost::asio::stream_file` 完成异步文件 I/O（在沙箱/内核禁用 `io_uring_setup` 返回 `EPERM` 时优雅判定）；非 Linux 上在 `test_mutex_groups.py` 验证 `build.mcpp` 显式拒绝。

### 3.2 验证结果

- **全量宏编译探针**（`mcpp/defines/asio.toml` 全部 68 个可自动探针宏）：Linux 68/68 通过、MinGW/Windows 68/68 通过。
- **生成器与静态检查**：`gen_exports.py --check`、`gen_features.py --check`、`check_reachable.py --base origin/boost-1.92.0`、`apply_patches.py`、`ruff check` / `ruff format --check`、`tombi format --check` / `tombi lint`、161 项 `tools/tests` 单测全部通过。
- **PR #32 全平台 CI（commit `be6ae136`）**：**29/29 检查全部通过（0 失败）**，覆盖 Linux x86_64/arm64（GCC 16.1.0 & LLVM 23.1.3）、macOS arm64（LLVM 23.1.3）、Windows x86_64（原生 MSVC 14.52 & LLVM-MSVC 23.1.3）的全部 Group A/B、`examples + template` 及三平台 `Verify Generation Scripts`。

## 4. 后续事项

1. 待 `docs/specs` 分支合入后，在 `BOOST-M-SPEC-001`（`docs/specs/manifest-assembly.md`）中补录 `mcpp/defines/*.toml` 片段装配规则以及 `[defines.*]` / `[target.*.feature-deps.*]` 的校验条款。
2. 如后续出现 Boost.Asio 动态库（DLL）消费场景，再评估将 `BOOST_ASIO_DYN_LINK` 纳入 `asio.compilation` 互斥组。
