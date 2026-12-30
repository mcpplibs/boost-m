---
subject: modules
status: active
---

# Boost.Math `cstdfloat_cmath.hpp` 修复与 `boost-m` 后续模块拆分设计

> 日期：2026-12-30 · 关联议题：[mcpp#1177](https://github.com/mcpp-community/mcpp/issues/1177)
>
> 参考：[Architecture](../../docs/architecture.md)、
> [CI 缓存瘦身、键稳定性与根测试编译期分片设计记录](2026-12-25-ci-cache-optimization-and-test-sharding-design.md)。

## 0. 结论

针对 [mcpp#1177](https://github.com/mcpp-community/mcpp/issues/1177) 暴露出的两类 `boost-m` 相关问题，拆分为两个阶段推进：

1. **阶段一（本次已落地，同步 `boost-1.92.0` 与 `upgrade/boost-1.93.0`）**：
   在 [patches/math.patch](../../patches/math.patch) 中修复 [cstdfloat_cmath.hpp](../../upstream/boost/boost/math/cstdfloat/cstdfloat_cmath.hpp) 对 libstdc++ 版本的判断逻辑，由 `__GNUC__ >= 7` 改为优先检测 `_GLIBCXX_RELEASE >= 7`（缺失时再回退 `__GNUC__ >= 7`），解决 Clang 前端（如 `clice`）搭配 libstdc++ 16 在 `-std=c++23` 下触发 `std::abs(__float128)` 冲突的问题，同时保留 float128 支持且不再需要下游在 `clice.toml` 中追加 `-DBOOST_MATH_DISABLE_FLOAT128`。
2. **否决 `BOOST_MATH_STANDALONE` 瘦身设想**：
   经源码与依赖图定量分析，为 `math` 定义 `BOOST_MATH_STANDALONE` 既无法有效减小真实项目的缓存与 BMI 体积（`asio`/`beast`/`thread`/`log` 闭包仅各减少 2 个小模块，`math` 自身体量不变），还会直接触发 `#error` 与 API/ABI 契约破坏，因此不予采纳。
3. **阶段二（后续模块拆分规划）**：
   - **P0：拆分聚合模块 `numeric`**——将 `numeric/conversion`、`numeric/interval`、`numeric/odeint`、`numeric/ublas` 拆分为独立模块/特性（原 `numeric` 保留为兼容聚合门面），切断 `asio`/`beast`/`thread`/`date-time`/`log`/`process`/`cobalt`/`mqtt5` 经 `date-time -> numeric -> math/units/serialization/multi-array` 拉入巨型数学与线性代数模块的雪崩依赖链。
   - **P1：评估巨型单模块按子域拆分**——针对 `geometry`、`gil`、`graph`、`math` 等超大单模块（以及 `asio` 的 `deadline_timer` 历史耦合），结合实测 BMI 体积评估细粒度子模块与聚合兼容门面方案。

## 1. 背景与职责边界

[mcpp#1177](https://github.com/mcpp-community/mcpp/issues/1177) 的主体是 **`mcpp` 构建系统侧** 的存储优化设计：虽然全局构建缓存 `$MCPP_HOME/build-cache/v1` 已有 `blob/` 去重，但 `stage_file` 往项目 `target/` 放置依赖 BMI/object 时仍执行物理拷贝（Windows 跨卷无法硬链接）。Meridian 实测 `target/` 曾达 ~18 GiB（Boost 占 13.77 GiB / 10 个实例；`#1158` 优化后降为 5 个实例约 2.69 GiB，某测试图 56 个 Boost 模块 / 715 MiB）。`mcpp#1177` 计划通过不可变全局版本视图（version view）+ symlink + lease 消除项目侧拷贝。

在此背景下，议题评论区指出 `boost-m` 侧需跟进两件事：

- **Boost.Math 在 Clang + libstdc++ 16 下的解析失败**：`clice` 使用内置 Clang 解析 GCC 16 + libstdc++ 16 编译数据库时，`mcpplibs.mwrap.boost.math` 的 PCM 构建失败，下游被迫在 `clice.toml` 中加 `-DBOOST_MATH_DISABLE_FLOAT128`。
- **`boost-m` 的模块粒度（module split）与单实例产物膨胀**：即便构建系统消除了跨项目拷贝，常见网络/并发项目仍会因过粗的模块边界拉入大量无关重型 Boost 模块，导致单份实例 BMI 仍达数百 MiB 且编译耗时高。

## 2. 阶段一：`cstdfloat_cmath.hpp` 补丁设计

### 2.1 根因

[cstdfloat_cmath.hpp](../../upstream/boost/boost/math/cstdfloat/cstdfloat_cmath.hpp) 中 `namespace std` 内存在如下条件编译：

```cpp
#if !(defined(_GLIBCXX_USE_FLOAT128) && defined(__GNUC__) && (__GNUC__ >= 7))
#if (defined(__clang__) && !(!defined(__STRICT_ANSI__) && defined(_GLIBCXX_USE_FLOAT128))) || (__GNUC__ <= 6 && !defined(__clang__))
   // workaround for clang using libstdc++ and old GCC
   using boost::math::cstdfloat::detail::abs;
#endif
#endif
```

- 上游意图是：仅在 libstdc++ < 7（尚未自带 `std::abs(__float128)`）或对应旧环境下，才把 `detail::abs` 通过 `using` 引入 `namespace std`。
- 但 Clang 出于兼容原因始终将 `__GNUC__` 定义为 `4`，与实际链接的 libstdc++ 版本无关。
- 在 `-std=c++23`（定义 `__STRICT_ANSI__`）+ libstdc++ 16 + GCC `quadmath.h` 可见时，外层 `!(... && __GNUC__ >= 7)` 为真，内层 `defined(__clang__) && !(!defined(__STRICT_ANSI__) && ...)` 也为真，于是向 `std` 注入 `using ...::detail::abs;`，与 libstdc++ 16 `<bits/std_abs.h>` 自带的 `std::abs(__float128)` 声明直接冲突。GCC 16 因 `__GNUC__ == 16 >= 7` 跳过该块，故真实 GCC 构建未报错。

### 2.2 修改方案

在 [patches/math.patch](../../patches/math.patch) 与对应 vendored 头文件 [cstdfloat_cmath.hpp](../../upstream/boost/boost/math/cstdfloat/cstdfloat_cmath.hpp) 中，改用 libstdc++ 自身的版本宏 `_GLIBCXX_RELEASE` 判定：

```cpp
// boost-m vendored edit: detect libstdc++ >= 7 via _GLIBCXX_RELEASE so Clang
// (which reports __GNUC__ == 4) + modern libstdc++ under -std=c++23 does not
// inject a conflicting std::abs(__float128) using-declaration.
#if !(defined(_GLIBCXX_USE_FLOAT128) && \
      ((defined(_GLIBCXX_RELEASE) && (_GLIBCXX_RELEASE >= 7)) || \
       (!defined(_GLIBCXX_RELEASE) && defined(__GNUC__) && (__GNUC__ >= 7))))
```

并同步说明到 [patches/README.md](../../patches/README.md)。

- **分支适配差异**：`boost-1.92.0` 中该处上下文为 `boost::math::cstdfloat::detail::*`，`upgrade/boost-1.93.0` 中上游改为 `BOOST_MATH_NAMESPACE::cstdfloat::detail::*`；两分支各自生成精确的 `patches/math.patch` hunk，保证 `tools/apply_patches.py` 前向/反向幂等。
- **为何不在 `mcpp.toml` 或 `src/math.cppm` 全局定义 `BOOST_MATH_DISABLE_FLOAT128`**：那样会无差别关闭所有消费者的 float128 支持，而修复版本检测条件既彻底解决冲突又保持 float128 完整可用。

### 2.3 本地复现与验证

在同一主机（Clang 23.1.3 + GCC 16.2.0 / libstdc++ 16）下验证：

- **修复前**：`clang++ -std=c++23 -stdlib=libstdc++` 配合 GCC 16 的 libstdc++ 与 `quadmath.h` 头目录编译 `#include <boost/math/cstdfloat/cstdfloat_cmath.hpp>`，稳定复现 `error: target of using declaration conflicts with declaration already in scope`（指向 `cstdfloat_cmath.hpp` 的 `using ...::detail::abs` 与 `<bits/std_abs.h>` 的 `abs(__float128)`）。
- **修复后**：
  - Clang 23 + libstdc++ 16（`-std=c++23`）：通过，且 `boost::float128_t` 与 `std::abs(boost::float128_t)` 保持可用；
  - GCC 16（`-std=c++23`）：通过；
  - Clang 23 + libc++（`-std=c++23`）：通过；
  - `git apply --reverse patches/math.patch` 后再运行两遍 `python3 tools/apply_patches.py`：首遍正常打入，二遍幂等跳过。

## 3. 否决方案：为何不用 `BOOST_MATH_STANDALONE` 压缩缓存

曾评估过在 `math` 侧定义 `BOOST_MATH_STANDALONE`（让 Boost.Math 不依赖其他 Boost 库）以减少缓存体积，经源码与依赖闭包核查后否决，原因如下：

1. **体量瓶颈在 `math` 自身，而非其 6 个上游依赖**：
   - `math` 自身含 521 个头文件（~9.17 MiB），[src/math.cppm](../../src/math.cppm) GMF 直接包含 77 个聚合/子头文件，导出 3,077 个符号；
   - 其 6 个直接依赖（`assert`、`concept-check`、`config`、`core`、`lexical-cast`、`random`）头文件总计仅 ~1.8 MiB。
2. **在多模块项目中几乎省不出模块**：
   - 常见库（`asio`/`beast`/`thread`/`log`）本身已经依赖 `assert`/`config`/`core`/`type-traits`/`throw-exception` 等基础模块；
   - 即使切掉 `math` 全部 Boost 依赖边，总模块闭包仅减少 **2 个小模块**（`random`、`dynamic-bitset`）：`asio` 43→41、`beast` 48→46、`thread` 45→43、`log` 52→50，而体积最大的 `math` BMI 本体并未变小。
3. **直接破坏编译与 API/ABI 契约**：
   - [src/math.cppm](../../src/math.cppm) GMF 包含的 `<boost/math/common_factor.hpp>` 与 `<boost/math/concepts/distributions.hpp>` 在 `BOOST_MATH_STANDALONE` 下直接触发 `#error`；
   - `ulps_plot.hpp` 会退化到 `std::uniform_real_distribution` 并 `static_assert` 拒绝高精度类型（破坏与 `multiprecision`/float128 集成）；
   - `lambert_w.hpp` / `convert_from_string.hpp` 失去 `boost::lexical_cast` 路径；`tools/assert.hpp` / `tools/throw_exception.hpp` 绕开 Boost 统一断言/异常钩子；`tools/config.hpp` 在 `__STRICT_ANSI__` 下会改变 `BOOST_MATH_USE_FLOAT128` 判定；
   - 若仅对 `math` 定义而不对消费方定义，也违背 [docs/architecture.md](../../docs/architecture.md) 中模块 TU 与原始头文件消费方共享一致 ABI 宏的约定。

## 4. 阶段二：后续模块拆分（`module split`）改造方案

分析 [mcpp.toml](../../mcpp.toml) 的特征依赖闭包与各模块导出规模后，确定 `boost-m` 侧减少 BMI 体积和编译范围的两个主要发力点。

### 4.1 P0：拆分聚合模块 `numeric`（最高性价比）

**现状问题**：
[src/numeric.cppm](../../src/numeric.cppm) 将 Boost 上游 4 个定位与依赖完全不同的子库合进了同一个模块：

| 上游子库 | 定位 | 关键重型依赖 |
|---|---|---|
| `boost/numeric/conversion` | 轻量数值转换（`numeric_cast` 等） | 仅基础库（`config`/`core`/`type-traits`/`throw-exception`/`conversion` 等） |
| `boost/numeric/interval` | 区间算术 | 轻量 |
| `boost/numeric/odeint` | 常微分方程求解器 | `math`、`units`、`multi-array`、`serialization`、`range` 等 |
| `boost/numeric/ublas` | 矩阵/向量/张量线性代数 | `serialization`、`range`、`concept-check` 等 |

然而，[src/date_time.cppm](../../src/date_time.cppm)（上游 `boost/date_time`）实际上**仅使用了 `<boost/numeric/conversion/cast.hpp>`**；同时 [src/asio.cppm](../../src/asio.cppm) 因包含 `<boost/asio/deadline_timer.hpp>` 而依赖 `date_time`。由此造成了一条严重的雪崩式传递链：

```text
asio / beast / thread / log / process / cobalt / mqtt5
  └─▶ date-time
        └─▶ numeric (conversion + interval + odeint + ublas)
              └─▶ math (3,077 导出) + units (1,243 导出) + serialization + multi-array + random + lexical-cast
```

**目标结构（已落地）**：
- 按 Boost 上游独立子库边界拆分为 4 个独立模块与特性（特性名遵循 Boost 官方文档库名，模块名遵循头文件层级，源码文件沿用扁平 `src/numeric_*.cppm`）：
  - `mcpplibs.mwrap.boost.numeric.conversion`（feature: `numeric-conversion`，保留 `numeric-` 前缀以对应官方名 *Numeric Conversion* 并避免与顶层库 `conversion` 冲突）
  - `mcpplibs.mwrap.boost.numeric.interval`（feature: `interval`）
  - `mcpplibs.mwrap.boost.numeric.odeint`（feature: `odeint`）
  - `mcpplibs.mwrap.boost.numeric.ublas`（feature: `ublas`）
- 保留 `mcpplibs.mwrap.boost.numeric`（feature: `numeric`，移入 `LIBS_SPECIAL`）作为向后兼容的薄聚合门面（`export import` 上述四个子模块），确保既有消费者的 `import mcpplibs.mwrap.boost.numeric;` 与公开符号集不发生破坏性变更。
- `date_time`、`graph` 与 `log` 仅依赖 Numeric 的 `numeric.conversion` 子模块。`date_time` 去掉 `numeric` 后，pass-2 检出其函数体直接用到的 `lexical_cast` 与 `winapi`。
- `accumulators` 重导出 `numeric.conversion` 与 `numeric.ublas`，使调用方仍能显式写出协方差计算中向量 `outer_product` 特化的结果类型 `boost::numeric::ublas::matrix`。

**实测闭包缩减与 BMI 体积（基于拆分后 `mcpp.toml` 与 Linux x86_64 GCC 16.2.0 / Clang 23.1.3 实测）**：

| 常用特性 | 拆分前传递模块数 | 拆分后传递模块数 | 甩掉的主要重型模块 |
|---|---:|---:|---|
| `date-time` | 41 | **30**（-11） | `math`, `units`, `serialization`, `multi-array`, `random`, `dynamic-bitset`, `lambda`, `numeric`（显式补入 `numeric-conversion`） |
| `asio` | 43 | **35**（-8） | `math`, `units`, `serialization`, `multi-array`, `random`, `dynamic-bitset`, `lambda`, `integer`, `numeric` |
| `beast` | 48 | **40**（-8） | `math`, `units`, `serialization`, `multi-array`, `random`, `dynamic-bitset`, `lambda`, `integer`, `numeric` |
| `thread` | 45 | **38**（-7） | `math`, `units`, `serialization`, `multi-array`, `random`, `dynamic-bitset`, `lambda`, `numeric` |
| `process` | 45 | **37**（-8） | `math`, `units`, `serialization`, `multi-array`, `random`, `dynamic-bitset`, `lambda`, `integer`, `numeric` |
| `cobalt` | 48 | **40**（-8） | `math`, `units`, `serialization`, `multi-array`, `random`, `dynamic-bitset`, `lambda`, `integer`, `numeric` |
| `log` | 52 | **46**（-6） | `math`, `units`, `multi-array`, `random`, `dynamic-bitset`, `lambda`, `numeric` |
| `mqtt5` | 49 | **44**（-5） | `math`, `units`, `serialization`, `multi-array`, `lambda`, `numeric` |
| `accumulators` | 40 | **28**（-12） | `math`, `units`, `multi-array`, `random`, `container`, `intrusive`, `lexical-cast`, `lambda`, `dynamic-bitset`, `numeric` 等 |
| `graph` | 50 | **48**（-2） | `multi-array`, `units`, `numeric` |

单模块实测 BMI 体积对比：

| 模块 | GCC 16.2.0 (`.gcm`) | Clang 23.1.3 (`.pcm`) | 备注 |
|---|---:|---:|---|
| `numeric.conversion` | 7.78 MiB | 11.75 MiB | 仅 4 个传递模块（`date-time`/`asio` 实际所需） |
| `numeric.interval` | 5.19 MiB | 13.91 MiB | 仅 6 个传递模块 |
| `numeric.ublas` | 22.28 MiB | 43.19 MiB | 25 个传递模块，不含 `math`/`units` |
| `numeric.odeint` | 85.45 MiB | 85.37 MiB | 36 个传递模块，不含 `units`/`multi-array` |
| `numeric`（聚合门面） | < 0.01 MiB | 0.02 MiB | 薄聚合，仅 re-export 四个子模块 |
| 被甩掉的 `math` + `serialization` + `units` + `random` + `dynamic_bitset` + `multi_array` + `lambda` | ~152 MiB | > 170 MiB | 加上不再编译 `odeint`/`ublas`/`interval`（~113 MiB GCC / ~142 MiB Clang），每个 `date-time`/`asio` 消费者净省 **~265 MiB (GCC) / ~310+ MiB (Clang)** BMI |

**改造涉及的仓库组件**：
1. `tools/boost_common.py`、`tools/gen_exports.py`、`tools/export_policy.toml`：引入 `SUBLIB_PATHS` 支持将二级目录 `boost/numeric/<sublib>/**` 映射为独立导出归属单元与点分模块名 `mcpplibs.mwrap.boost.numeric.<sublib>`；拆分原 `[numeric.*]` 策略到 `numeric_ublas`，新增 `[numeric.deps]` 与 `[[<lib>.drop-import]]` 规则。
2. `src/numeric_{conversion,interval,odeint,ublas}.cppm` + 薄聚合 `src/numeric.cppm`，更新 `src/date_time.cppm`、`src/graph.cppm`、`src/accumulators.cppm`。
3. `tools/gen_features.py`：在 `FEATURE_NAME_OVERRIDE` 中将 `numeric_{interval,odeint,ublas}` 映射为 `interval`/`odeint`/`ublas`，全量重生成 `mcpp/generated/features.toml`、`mcpp/generated/sources.toml`、`generated/meta/{features,modules}.lst`、`mcpp.toml`。
4. `tools/ci/check_reachable.py`：支持解析点分 `export module` 声明、聚合模块继承子模块 `skip-directive` 及 `drop-import` 校验；验证 0 unexplained lost names。
5. 新增 `tests/numeric_{conversion,interval,ublas,odeint}.cpp`（保留 `tests/numeric.cpp` 覆盖兼容聚合门面）并补充 `tools/tests/` 单元测试与 `docs/usage*.md` / `docs/architecture*.md` / `README*.md`。

### 4.2 P1：超大单模块子域拆分与 `asio` 历史耦合评估

当前仓库中体量最大的单模块（按导出行数与头文件字节数排序）：

| 模块 | 导出行数（`.inc`） | 头文件数 | 头文件总大小 | 备注 |
|---|---:|---:|---:|---|
| `geometry` | 5,725 | 1,054 | ~10.41 MiB | 依赖 61 个传递模块 |
| `gil` | 3,924 | — | — | 图像处理模板密集 |
| `graph` | 3,233 | 237 | ~3.13 MiB | 依赖 50 个传递模块 |
| `math` | 3,077 | 521 | ~9.17 MiB | 77 个 GMF 头文件，横跨 10+ 数学子域 |
| `qvm` | 2,077 | — | — | 大量矩阵/向量模板重载 |
| `asio` | 1,674 | 630 | ~5.40 MiB | 仅因 `deadline_timer.hpp` 引入 `date-time` |
| `units` | 1,243 | 324 | ~0.67 MiB | 依赖 `math` |
| `numeric` | 1,232 | 324 | ~3.75 MiB | P0 优先拆分 |

P1 阶段在完成 P0 并实测各模块 `.gcm`/`.pcm`/`.ifc` 体积分布后推进：

1. **`math` 按上游目录子域拆分候选**：
   - `math` 内部目录天然分界清晰：`ccmath`、`constants`、`cstdfloat`、`tools`、`policies`、`special_functions`、`distributions`、`statistics`、`interpolators`、`quadrature`、`differentiation`、`optimization`、`quaternion`/`octonion`、`tr1`；
   - 可将高频基础层（`tools`/`policies`/`constants`/`cstdfloat`）下沉，其余重型子域按独立子模块拆分，`mcpplibs.mwrap.boost.math` 保留为聚合 re-export 门面；
   - 同步核查 `convert`/`histogram`/`units`/`multiprecision`/`geometry`/`graph` 实际仅需要 `math` 的哪个子域，进一步收敛其传递闭包。
2. **`asio` 与 `date_time` 的解耦评估**：
   - [src/asio.cppm](../../src/asio.cppm) 中引入 `date_time` 的源头仅为已过时的 `<boost/asio/deadline_timer.hpp>` 与 `<boost/asio/time_traits.hpp>`（现代 Asio 使用 `steady_timer`/`system_timer`）；
   - 需评估将 `deadline_timer` 拆到可选子模块或 feature 门控的兼容性代价，并与 `boost-m` 保持完整上游 API 的原则权衡。
3. **拆分准入与守门标准**：
   - 严格维持 [docs/architecture.md](../../docs/architecture.md) 的**单实体单归属**原则与无环模块图；
   - 任何拆分前需在 Linux GCC 16 / Clang 23 与 Windows MSVC 上采集实际 BMI 字节数对比，确保收益超过新增模块数量带来的调度与缓存索引开销；
   - 旧模块名默认通过薄聚合门面保持源码级向后兼容，避免无故破坏下游 `import`。

## 5. 下一步行动

1. 阶段一（`cstdfloat_cmath.hpp` 补丁 + 本设计文档）已落地 `boost-1.92.0` 与 `upgrade/boost-1.93.0`。
2. 阶段二 P0（`numeric` 拆分，含 `numeric-conversion`/`interval`/`odeint`/`ublas` 特性与 `mcpplibs.mwrap.boost.numeric.*` 层级模块名）已在 `boost-1.92.0` 上实现并通过 Linux GCC 16.2.0 / Clang 23.1.3 实测验证。
3. 后续按需将 P0 同步至 `upgrade/boost-1.93.0`，并结合 CI 三端实测数据评估是否启动 P1（`math` / `geometry` / `graph` 子域拆分）。
