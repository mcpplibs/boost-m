# 更新日志

> [English](CHANGELOG.md) · 简体中文

本文件记录 `mcpplibs.mwrap.boost`（`boost-m`）的版本演进。每个上游 Boost 版本的
首个 mwrap 发布直接使用上游版本号（如 `1.92.0`，tag 为 `mwrap-1.92.0`）；仅涉及
封装层的修订追加 `.1`、`.2` 等后缀（如 `1.92.0.1`，tag 为 `mwrap-1.92.0.1`），
永不发布 `.0`。归档的旧 `ZheFeng7110.boost` 历史见
[upstream/boost-module/CHANGELOG_zh.md](upstream/boost-module/CHANGELOG_zh.md)。

## 1.92.0.1 (2026-12-30)

面向 Boost 1.92.0 的封装修订版 `1.92.0.1`（`wrapper-revision = 1`，git tag
`mwrap-1.92.0.1`）。vendored 上游 Boost 保持为 1.92.0（`BOOST_VERSION = 109200`、
`BOOST_LIB_VERSION = "1_92"`）。

### 破坏性与消费者变更

- **移除 `default` 特性集合**：`mcpplibs.mwrap.boost` 不再默认启用 51 个库的
  闭包。消费者须显式列出要导入的库特性（`features = [...]`），不再需要填写
  `default-features = false`。
- **最低 `mcpp` 版本**：提升至 `>=2026.12.18.1`（固定在 `xlings.toml` 中），以
  支持门控互斥特性组。

### 新增功能与模块面改进

- **将 `numeric` 拆分为四个独立子库模块**（#30）：
  - `mcpplibs.mwrap.boost.numeric.conversion`（feature：`numeric-conversion`）
  - `mcpplibs.mwrap.boost.numeric.interval`（feature：`interval`）
  - `mcpplibs.mwrap.boost.numeric.odeint`（feature：`odeint`）
  - `mcpplibs.mwrap.boost.numeric.ublas`（feature：`ublas`）
  - 保留 `mcpplibs.mwrap.boost.numeric`（feature：`numeric`）作为向后兼容的薄聚合
    门面，重新导出上述四个子模块。
  - 将 `date_time`、`graph` 与 `log` 对 `numeric` 的依赖收窄到
    `numeric.conversion`（`accumulators` 收窄到 `numeric.conversion` +
    `numeric.ublas`），切断 `date-time`、`asio`、`beast`、`thread`、`process`、
    `cobalt`、`log`、`mqtt5` 与 `accumulators` 传递拉入 `math`、`units`、
    `serialization`、`multi-array`、`random`、`lambda`、`odeint`、`ublas` 的
    重型依赖链（单个 `date-time`/`asio` 消费者净省约 265 MiB GCC / 310+ MiB
    Clang 的 BMI 体积）。
  - 模块条目由 118 个增至 **122** 个（`all-modules`：121 个库接口 + `macros`）；
    库特性由 120 个增至 **124** 个（含无模块编译库 `log` 与
    `unit-test-framework`）。
- **为 Asio、Regex 与 Log 后端引入门控互斥特性组**（#19）：
  - `asio.backend`（由 `asio` 门控）：`backend-asio-none`（默认，无 TLS 依赖）、
    `backend-asio-openssl`（`compat.openssl` 3.5.10）、`backend-asio-wolfssl`
    （启用 `asio` 特性的 `compat.wolfssl` 5.9.4）。两个 TLS 后端均通过 Asio
    模块导出 `boost::asio::ssl` 与 SSL 错误类别。
  - `regex.backend`（由 `regex` 门控）：`backend-regex-none`（默认，无 ICU）与
    `backend-regex-icu`（静态构建并内嵌 Unicode 数据的 `compat.icu` 78.3，额外
    导出 `boost::u32regex`、`make_u32regex`、Unicode 匹配/搜索/替换与迭代器）。
  - `log.dump`（由 `log` 门控、可选、仅 x86_64）：将 `backend-log-avx2` 与
    `backend-log-ssse3` 迁移至由 `mcpp` 解析的可选互斥组，`build.mcpp` 继续校验
    x86_64 目标架构限制。
  - 在 [examples/mutex-groups](examples/mutex-groups) 下新增消费者验证矩阵，覆盖
    默认回落、显式后端选择、传递门控激活、门控拒绝、菱形冲突拒绝与根工程仲裁
    （`override = true` 与 `[decisions]`）。

### 平台与编译器支持

- **新增 Windows 原生 MSVC（`cl.exe` / `msvc@system`）支持**（#16）：
  - CI 构建与测试矩阵新增 `windows-msvc-x86_64`（`msvc@system`，MSVC 14.52 +
    Windows SDK 10.0.26100.0）。
  - 在 `[target.'cfg(compiler = "msvc")'.build]` 中配置 `/Zc:__cplusplus`、
    `/bigobj`、`*.lib` 链接参数与包私有测试宏 `DOCTEST_CONFIG_USE_STD_HEADERS`。
  - 为 `hana`、`type_traits`、`variant`、`concept_check`、`algorithm`、`math`、
    `units`、`uuid`、`convert`、`type_erasure`、`numeric_interval`、
    `interprocess` 补充 MSVC 条件导出守卫，并完善 vendored 兼容补丁（`asio`、
    `url`、`math`、`type_erasure`、`serialization`、`accumulators`、`bloom`、
    `sort`、`unordered`、`interprocess`、`openmethod`、`charconv`、`decimal`、
    `histogram`、`json`、`move`、`mqtt5`、`system`、`winapi`），解决原生 MSVC
    的 IFC 序列化缺陷（`friend`/concept 丢失、CRTP ICE）与模块外链要求。
  - `build.mcpp` 在原生 MSVC 且 `range` 激活时从根汇总模块 `:closure` 中略过
    `mcpplibs.mwrap.boost.sort` 并输出警告（规避 `boost::sort` 函数与命名空间
    触发的 C2757 冲突）；直接 `import mcpplibs.mwrap.boost.sort;` 不受影响。
- **新增 Linux arm64 LLVM（`llvm@23.1.3`）CI 腿**（#18）：在 `ubuntu-24.04-arm`
  上启用 `linux-llvm-arm64`（含 `tests/dll` 与 `tests/test/utf` 子工程），CI 覆盖
  扩展至 **7** 组宿主/工具链组合。
- **全线 CI 升级至 LLVM 23.1.3**：各 LLVM 测试腿由 22.1.8 升级至 23.1.3，与生成
  器固定的 Clang 版本一致。

### 问题修复

- **修复 Boost.Math `cstdfloat_cmath.hpp` 在 Clang + 现代 libstdc++ 下的冲突**：
  在 `patches/math.patch` 中优先使用 `_GLIBCXX_RELEASE >= 7` 判断 libstdc++ 版本
  （缺失时再回退 `__GNUC__ >= 7`），解决 Clang（固定报告 `__GNUC__ == 4`）搭配
  libstdc++ 16 在 `-std=c++23` 下的 `std::abs(__float128)` 重声明冲突，同时保留
  float128 支持。
- **补齐 `property_tree` 的 `multi_index` ADL 依赖**：修复原生 MSVC 下
  `operator==` 经 ADL 查找失败的问题。
- **修正 `examples/git-dep`**：修正 `BOOST_VERSION` / `BOOST_LIB_VERSION` 的命名
  空间限定（`mcpplibs::mwrap::boost::macros`），并将示例清单指向 `mwrap-1.92.0.1`
  且移除 `default-features = false`。
- **测试稳定性与可移植性修复**：
  - 修正 `tests/align.cpp` 对齐、MSVC STL 下 `<future>` 与 C/iostream 头文件包含，
    并在 `tests/math/doc_numerics.cpp` 中将 `random_search` 固定为单线程以规避
    Boost 1.92.0 上游多线程竞态。
  - 加固回环服务端测试（`asio`、`beast`、`mqtt5`），直接绑定临时端口并确定性地
    串行化客户端调用。

### 工具链、测试与维护

- **清单片段化装配与 Tombi 校验**（#27）：将根清单拆分为 `mcpp/mcpp.toml.in`、
  `mcpp/generated/*.toml` 与 `mcpp/features/*.toml`，由 `tools/gen_features.py`
  装配生成 `./mcpp.toml`，并在 CI 中集成 Tombi 格式化与 lint 检查。
- **工具版本固定迁移至 `xlings.toml`**（#25）：以 `xlings.toml` 替代
  `.xlings.json`，固定 `llvm = "23.1.3"`、`mcpp = "2026.12.18.1"` 与
  `tombi = "1.12.7"`。
- **mtest doctest 协议与 JSON 测试报告**（#8）：将 doctest 测试套件迁移至
  `mcpplibs.mtest.doctest` `0.11.7`（单次编译 doctest 实现与 `main`，支持用例级
  `--cases`/`--case`），并通过 `tools/ci/test_report.py` 消费
  `mcpp test --message-format json` 报告。
- **CI 缓存、分片与质量门禁**：将 mcpp 构建缓存上限控制为 1 GiB、稳定导出缓存键、
  通过 `tools/ci/shard_tests.py` 将根测试分片至 A/B 两条腿（#24），集成 Ruff
  Python 检查（#20），为 `check_cache_drift.py` 补齐单元测试（#15），并接入
  GitHub 内部错误自动重跑（#21、#22）。
- **版本维护策略**：在 [README.zh.md](README.zh.md) 中明确 5 个上游 Boost 版本的
  滚动维护窗口，并将工作流与徽章指向 `boost-1.92.0` 维护分支。

消费者用法、平台说明与聚合限制详见 [docs/usage.zh.md](docs/usage.zh.md) 与
[docs/architecture.zh.md](docs/architecture.zh.md)。

## 1.92.0 (2026-12-01)

`mcpplibs.mwrap.boost` 身份下的首个正式发布（git tag `mwrap-1.92.0`），以
Apache-2.0 协议将上游 Boost 1.92.0 封装为 C++23 命名模块，同时完整保留上游 Boost
与旧封装层的 BSL-1.0 声明。

### 要点

- **模块与特性面**：118 个模块条目（117 个库接口 + `macros`）、120 个库特性（含
  无模块编译库 `log` 与 `unit-test-framework`）、51 库 `default` 默认闭包、22 个
  纯 include-only 库，以及 x86_64 Boost.Log dump 配置（`backend-log-avx2`、
  `backend-log-ssse3`）。
- **宏拆分**：可映射对象常量（`BOOST_VERSION`、`BOOST_LIB_VERSION`）归属
  `mcpplibs.mwrap.boost.macros`（由 `mcpplibs.mwrap.boost.version` 重导出），其余
  宏通过 `<mwrap/boost/macros.hpp>` 或上游头文件包含使用。
- **生成与校验链**：基于 `clang++ -ast-dump=json` 的无 libclang AST 导出生成、
  可达导出集合校验（`tools/ci/check_reachable.py`）、发布坐标与许可证校验
  （`tools/check_mwrap_release.py`）、`basic` / `lib` 项目模板，以及 34 个加固库
  的 `tests/<lib>/coverage.toml` 示例覆盖率校验。
- **已验证平台**：Linux x86_64（GCC 16.1、LLVM）、Linux arm64（GCC 16.1）、
  macOS arm64（LLVM + Apple 链接器）与 Windows x86_64（clang-msvc）。
