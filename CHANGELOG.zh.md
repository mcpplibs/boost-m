# 更新日志

> [English](CHANGELOG.md) · 简体中文

本文件记录 `mcpplibs.mwrap.boost`（`boost-m`）的所有重要变更。

本文件格式遵循 [Keep a Changelog](https://keepachangelog.com/zh-CN/1.1.0/)。
版本号在每个上游 Boost 版本的首个 mwrap 发布中直接使用上游版本号（如 `1.92.0`，
tag 为 `mwrap-1.92.0`）；仅涉及封装层的修订追加 `.1`、`.2` 等后缀（如
`1.92.0.1`，tag 为 `mwrap-1.92.0.1`），永不发布 `.0`。归档的旧
`ZheFeng7110.boost` 历史见
[upstream/boost-module/CHANGELOG_zh.md](upstream/boost-module/CHANGELOG_zh.md)。

## [未发布]

## [1.92.0.1] - 2026-12-30

### 新增

- 按 Boost 上游库边界与头文件层级将 `numeric` 拆分为四个独立子库模块（#30）：
  - `mcpplibs.mwrap.boost.numeric.conversion`（feature：`numeric-conversion`）
  - `mcpplibs.mwrap.boost.numeric.interval`（feature：`interval`）
  - `mcpplibs.mwrap.boost.numeric.odeint`（feature：`odeint`）
  - `mcpplibs.mwrap.boost.numeric.ublas`（feature：`ublas`）
  - 模块条目由 118 个增至 **122** 个（`all-modules`：121 个库接口 + `macros`）；
    库特性由 120 个增至 **124** 个（含无模块编译库 `log` 与
    `unit-test-framework`）。
- 为 Asio 与 Regex 后端引入门控互斥特性组（#19）：
  - `asio.backend`（由 `asio` 门控）：`backend-asio-none`（默认，无 TLS 依赖）、
    `backend-asio-openssl`（`compat.openssl` 3.5.10）、`backend-asio-wolfssl`
    （启用 `asio` 特性的 `compat.wolfssl` 5.9.4），两个 TLS 后端均通过 Asio
    模块导出 `boost::asio::ssl` 与 SSL 错误类别。
  - `regex.backend`（由 `regex` 门控）：`backend-regex-none`（默认，无 ICU）与
    `backend-regex-icu`（静态构建并内嵌 Unicode 数据的 `compat.icu` 78.3，额外
    导出 `boost::u32regex`、`make_u32regex`、Unicode 匹配/搜索/替换与迭代器）。
  - 在 [examples/mutex-groups](examples/mutex-groups) 下新增消费者验证矩阵，覆盖
    默认回落、显式后端选择、传递门控激活、门控拒绝、菱形冲突拒绝与根工程仲裁
    （`override = true` 与 `[decisions]`）。
- 新增 Windows 原生 MSVC（`cl.exe` / `msvc@system`）支持及 `windows-latest`
  CI 验证腿（MSVC 14.52 + Windows SDK 10.0.26100.0），包含 `/Zc:__cplusplus`、
  `/bigobj`、`*.lib` 链接参数、包私有测试宏 `DOCTEST_CONFIG_USE_STD_HEADERS`、
  MSVC 条件导出守卫（`hana`、`type_traits`、`variant`、`concept_check`、
  `algorithm`、`math`、`units`、`uuid`、`convert`、`type_erasure`、
  `numeric_interval`、`interprocess`）与 vendored 兼容补丁（`asio`、`url`、
  `math`、`type_erasure`、`serialization`、`accumulators`、`bloom`、`sort`、
  `unordered`、`interprocess`、`openmethod`、`charconv`、`decimal`、
  `histogram`、`json`、`move`、`mqtt5`、`system`、`winapi`）（#16）。
- 新增 Linux arm64 LLVM（`llvm@23.1.3`）CI 验证腿（`ubuntu-24.04-arm`，含
  `tests/dll` 与 `tests/test/utf` 子工程），已验证 CI 覆盖扩展至 **7** 组
  宿主/工具链组合（#18）。
- 新增清单片段化装配（`mcpp/mcpp.toml.in`、`mcpp/generated/*.toml`、
  `mcpp/features/*.toml`）与 CI Tombi 格式化/lint 校验（#27）、Ruff Python
  检查（#20）、`check_cache_drift.py` 单元测试（#15）、GitHub 内部错误自动重跑
  （#21、#22），并在 [README.zh.md](README.zh.md) 中补充 5 个上游 Boost 版本的
  滚动维护策略。

### 变更

- 将 `mcpplibs.mwrap.boost.numeric`（feature：`numeric`）转为向后兼容的薄聚合
  门面（重新导出 `numeric.{conversion,interval,odeint,ublas}`），并将
  `date_time`、`graph` 与 `log` 的依赖收窄到 `numeric.conversion`
  （`accumulators` 收窄到 `numeric.conversion` + `numeric.ublas`），切断
  `date-time`、`asio`、`beast`、`thread`、`process`、`cobalt`、`log`、
  `mqtt5` 与 `accumulators` 传递拉入 `math`、`units`、`serialization`、
  `multi-array`、`random`、`lambda`、`odeint` 与 `ublas` 的重型闭包（单个
  `date-time`/`asio` 消费者净省约 265 MiB GCC / 310+ MiB Clang BMI）（#30）。
- 将 `backend-log-avx2` 与 `backend-log-ssse3` 迁移至由 `mcpp` 解析的可选门控
  互斥组 `log.dump`，`build.mcpp` 继续校验 x86_64 目标架构限制（#19）。
- 将最低 `mcpp` 版本要求提升至 `>=2026.12.18.1`，并将工具版本固定迁移至
  `xlings.toml`（`llvm = "23.1.3"`、`mcpp = "2026.12.18.1"`、
  `tombi = "1.12.7"`）（#19、#25）。
- `build.mcpp` 在原生 MSVC 且 `range` 激活时从根汇总模块 `:closure` 中略过
  `mcpplibs.mwrap.boost.sort` 并输出警告（规避 `boost::sort` 函数与命名空间
  触发的 C2757 冲突）；直接 `import mcpplibs.mwrap.boost.sort;` 不受影响（#16）。
- 全线 CI LLVM 腿由 22.1.8 升级至 23.1.3；将 doctest 测试套件迁移至
  `mcpplibs.mtest.doctest` `0.11.7` 并通过 `tools/ci/test_report.py` 消费
  `--message-format json` 报告（#8）；将 mcpp 构建缓存上限控制为 1 GiB、稳定
  导出缓存键并通过 `tools/ci/shard_tests.py` 将根测试分片至 A/B 两条腿（#24）；
  将工作流与徽章指向 `boost-1.92.0` 维护分支。
- 更新 `examples/git-dep` 以指向 `mwrap-1.92.0.1` 并移除
  `default-features = false`，同步刷新 [docs/usage.zh.md](docs/usage.zh.md) 与
  [docs/architecture.zh.md](docs/architecture.zh.md)。

### 移除

- 移除 51 库的 `default` 特性集合（`[features].default`）；消费者须显式列出要
  导入的库特性（`features = [...]`），不再需要填写 `default-features = false`。
- 移除 `.xlings.json`，改由 `xlings.toml` 管理工具版本固定（#25）。

### 修复

- 修复 `boost/math/cstdfloat/cstdfloat_cmath.hpp`（`patches/math.patch`）：优先
  检测 `_GLIBCXX_RELEASE >= 7`（缺失时再回退 `__GNUC__ >= 7`），解决 Clang
  （固定报告 `__GNUC__ == 4`）搭配现代 libstdc++ 在 `-std=c++23` 下触发
  `std::abs(__float128)` 重声明冲突的问题，同时保留 float128 支持。
- 为 `property_tree` 补齐 `multi_index` 模块导出依赖，修复原生 MSVC 下
  `operator==` 经 ADL 查找失败的问题（#16）。
- 修正 `examples/git-dep` 中 `BOOST_VERSION` / `BOOST_LIB_VERSION` 的命名空间
  限定（`mcpplibs::mwrap::boost::macros`）。
- 修复测试可移植性与稳定性：修正 `tests/align.cpp` 缓冲区对齐、补充 MSVC STL
  下缺失的 `<future>` 与 C/iostream 头文件、在 `tests/math/doc_numerics.cpp` 中
  将 `random_search` 固定为单线程以规避 Boost 1.92.0 上游数据竞态（#18）、加固
  `asio`/`beast`/`mqtt5` 回环服务端测试的临时端口绑定与客户端串行化，以及隔离
  `test_test_report.py` 对 `GITHUB_STEP_SUMMARY` 的影响（#26）。

## [1.92.0] - 2026-12-01

### 新增

- `mcpplibs.mwrap.boost` 身份下的首个正式发布（tag `mwrap-1.92.0`），以
  Apache-2.0 协议将上游 Boost 1.92.0（`BOOST_VERSION = 109200`、
  `BOOST_LIB_VERSION = "1_92"`）封装为 C++23 命名模块，同时保留上游 Boost 与
  旧封装层的 BSL-1.0 声明。
- 118 个模块条目（117 个库接口 + `macros`）、120 个库特性（含无模块编译库 `log`
  与 `unit-test-framework`）、51 库 `default` 默认闭包、22 个纯 include-only 库，
  以及 x86_64 Boost.Log dump 配置（`backend-log-avx2`、`backend-log-ssse3`）。
- 宏接口拆分：可映射对象常量（`BOOST_VERSION`、`BOOST_LIB_VERSION`）归属
  `mcpplibs.mwrap.boost.macros`（由 `mcpplibs.mwrap.boost.version` 重导出），
  其余宏通过 `<mwrap/boost/macros.hpp>` 或上游头文件包含使用。
- 基于 `clang++ -ast-dump=json` 的无 libclang 导出生成链、可达导出集合校验
  （`tools/ci/check_reachable.py`）、发布坐标与许可证校验
  （`tools/check_mwrap_release.py`）、`basic` / `lib` 项目模板、34 个加固库的
  `tests/<lib>/coverage.toml` 示例覆盖率校验，以及 5 组已验证 CI 平台（Linux
  x86_64 GCC 16.1 与 LLVM、Linux arm64 GCC 16.1、macOS arm64 LLVM + Apple 链接
  器、Windows x86_64 clang-msvc）。

[未发布]: https://github.com/mcpplibs/boost-m/compare/mwrap-1.92.0.1...boost-1.92.0
[1.92.0.1]: https://github.com/mcpplibs/boost-m/compare/mwrap-1.92.0...mwrap-1.92.0.1
[1.92.0]: https://github.com/mcpplibs/boost-m/releases/tag/mwrap-1.92.0
