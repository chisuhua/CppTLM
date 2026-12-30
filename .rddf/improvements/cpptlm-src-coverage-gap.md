---
name: cpptlm-src-coverage-gap
priority: P1
phase: phase-12
category: test
type: test
状态: "✅ **已批准**（2026-12-26 · user 会话指令「切 planner 起草 objective → 起提案 → 立项」· metis gap 分析已内联完成（6 检查面落盘于本文件六段）· 待 rdd-builder P0 生成 openspec proposal）"
主题: 工程健康度与技术债治理 (Health / Debt Remediation)
依赖: ADR-088
来源: 2026-12-25 全量健康检查（3 个 src/*.cc 零测试引用）
生成时间: 2026-12-26
---

# cpptlm-src-coverage-gap: 补 3 个零测试覆盖的实现单元

**主题**: 工程健康度与技术债治理 (Health / Debt Remediation)


## 架构依据

2026-12-25 全量健康检查以「**`src/**/*.cc` 的 basename / 关键符号在 `test/test_*.cc` 中是否被引用**」为判据，
逐个核查 `src/` 下的实现文件（100 个 `.cc`）。结果：**97 个有测试引用，3 个为零引用**。

### 缺口 1 —— `src/core/plugin_loader.cc`（81 行）

`include/core/plugin_loader.hh` 的实现。职责（据文件头注释）：
`dlopen` 加载动态插件，按 `LoadPolicy` / critical severity 决定「打警告」还是「抛 `PluginLoadException`」。

引用证据：`grep -rl "PluginLoader\|plugin_loader\|loadPlugin" test/test_*.cc` → **0 命中**。

⚠️ 风险面：`include/core/AGENTS.md` 把 `plugin_loader.hh` + `dynamic_loader.cc` 列为 **core 框架的关键文件**
（`dlopen/dlsym` 动态加载共享库）⇒ 一个**会抛异常**的加载器零测试 ⇒ 异常路径（加载失败 / 策略拒绝 /
critical severity 升级）全部未验证。

### 缺口 2 —— `src/utils/dynamic_loader.cc`（30 行）

`dlopen(RTLD_LAZY|RTLD_GLOBAL)` 加载动态库、**去重注册**、失败时打印 `dlerror`。

引用证据：`grep -rl "DynamicLoader\|dynamic_loader" test/test_*.cc` → **0 命中**。

⚠️ 风险面：**去重注册**是「同一 .so 被加载两次不应重复注册」这类语义 ⇒ 零测试 ⇒ 该语义无保护。

### 缺口 3 —— `src/rtl/hybrid_cache_wrapper.cc`（169 行）

TLM ↔ RTL 的 **CppHDL cache PIMPL 桥接**（`ch_stream<CacheReqBundleRTL>` 包装）。

引用证据：`grep -rl "HybridCacheWrapper" test/test_*.cc` → **0 命中**。

⚠️ **构建条件约束**：`include/chstream_register.hh:287` 有 `#ifdef BUILD_RTL` ⇒ **默认构建下 RTL 模块不注册**；
且 `src/rtl/` 是否进入编译取决于 CMake 的 RTL 开关（`CPPTLM_WITH_PTX_EMU` / RTL 相关 option）。
⇒ ⚠️ **该项可能只在特定构建配置下存在** —— 这是 objective §9 G5 gate 要先确认的事。

**排除项（已核实，不是缺口）**：`src/core/packet_clone.cc`（41 行，`clone_for_split` 深拷贝）
basename 无命中，但**符号** `clone_for_split` 在 `test/test_*.cc` 里有 1 处引用 ⇒ 不算零引用。

## 范围

- **In-Scope**：
  1. 为 `PluginLoader` 补测试：至少覆盖 **3 条路径** —— ① 加载成功（需一个**测试用 .so**）
     ② 加载失败（不存在的路径 ⇒ `dlerror` 分支）③ `LoadPolicy` 拒绝 / critical severity 升级为异常。
  2. 为 `DynamicLoader` 补测试：至少覆盖 **2 条路径** —— ① 加载成功 ② **重复加载同一 .so ⇒ 不重复注册**。
  3. `HybridCacheWrapper`：**先按 G5 确认构建配置**，再决定补测范围；若默认构建不编译该文件 ⇒
     **登记 deferral**（⛔ 不得为凑覆盖率而强行开启 RTL 构建）。
  4. 测试用动态库的**构建载体**（若需要 `.so`）：⛔ **不得引入新的构建系统依赖**
     （用现有 CMake target 产出一个最小 `.so` 即可）。
- **Out-Scope**：
  - ⛔ **不改动 `src/core/plugin_loader.cc` / `src/utils/dynamic_loader.cc` / `src/rtl/hybrid_cache_wrapper.cc`
    的实现逻辑**（本 change 只补测；⚠️ 若补测**发现**实现缺陷 ⇒ 按「实施阶段的新发现」路由，
    ⛔ **不得在本 change 内顺手改实现**）。
  - ⛔ **不追求覆盖率百分比**。
  - ⛔ **不改 `include/abi/`**。
  - ⛔ **不引入 `dlopen` 之外的插件机制**（不引入 `boost::plugin` 等）。

## Why

**不做的代价**：① `PluginLoader` 是**会抛异常的**加载器 ⇒ 异常路径未验证 ⇒ 插件加载失败时的行为
（警告 vs 崩溃）是**未定义的实际状态**；② `DynamicLoader` 的**去重注册**语义无保护 ⇒ 未来改它不会变红；
③ 三个文件合计 **280 行生产代码**（占 `src/` 16,658 行的 **1.7%**）在**零验证**状态下运行。

**为什么不是「覆盖率工程」**：本仓测试规模已很大（407 文件 / 100K 行）⇒ 覆盖率数字不是瓶颈；
**「完全无验证」是比「覆盖率低」更严重的形态** ⇒ 只补这 3 处**完全无验证**的单元，不做全局覆盖率追数。

**为什么 `PluginLoader` 的成功路径需要造一个 `.so`**：它的核心行为是 `dlopen` 一个路径 ⇒
不造测试用 `.so` 就只能测失败路径 ⇒ 成功路径（真实加载 + 符号解析）永远未验证。
⇒ 用**现有 CMake** 产出一个最小 `.so`（`add_library(... MODULE)`）是最低成本路径 ⇒ ⛔ 不引新依赖。

**为什么 `HybridCacheWrapper` 可能要 deferral**：它在 `#ifdef BUILD_RTL` 后面 ⇒ 默认构建根本不编译它
⇒ 补测需要**开启 RTL 构建**（额外依赖：CppHDL + 可能 CUDA）⇒ 若本机/CI 无法稳定开启 ⇒
**诚实地登记 deferral + 复核点**，⛔ 不得写成「已覆盖」。

**为什么「补测发现实现缺陷」要路由而不是顺手改**：本 change 的 scope 是「补验证」，
改实现属于**另一个 change** ⇒ 顺手改会让 diff 面失控且掩盖「缺口存在」这一事实本身。

## What Changes

| # | 变更 | 文件 | 约束 |
|:--:|---|---|---|
| 1 | 新增 `test/test_plugin_loader.cc` | 新建 | 覆盖：成功 / 加载失败 / 策略拒绝 / critical 升级异常（≥3 条路径） |
| 2 | 新增 `test/test_dynamic_loader.cc` | 新建 | 覆盖：成功 / **重复加载不重复注册** / 失败 |
| 3 | 测试用 `.so` 的 CMake target | `test/CMakeLists.txt` | `add_library(<name> MODULE ...)` 最小实现；⛔ 不引新构建依赖 |
| 4 | `HybridCacheWrapper` 测试 | 新建 `test/test_hybrid_cache_wrapper.cc` **或** deferral | **先过 G5**（构建配置确认）⇒ 不可构建则登记 deferral + 复核点 |
| 5 | 新增的 3 个测试的 ctest 注册 | `test/CMakeLists.txt` | 用 Catch2 标签过滤（per 既有命名约定：`add_test(NAME <name> COMMAND cpptlm_tests "[<tag>]")`） |

**第 3 项的落点**：`test/CMakeLists.txt` 已有 `file(GLOB TEST_SOURCES ...)`（AGENTS.md 允许 test/ 例外）
⇒ 新测试文件**自动收录** ⇒ 只需加 `add_test` 注册。

## 关键场景

- **S1 `PluginLoader` 三条以上路径**：GIVEN 测试用 `.so`、不存在的路径与 `LoadPolicy`/critical severity 配置，WHEN 调用加载器，THEN 成功路径真实 `dlopen` 并解析符号、失败路径走 `dlerror` 分支、策略拒绝/critical 升级抛 `PluginLoadException`（新测试 ≥3 个 TEST_CASE）。
- **S2 `DynamicLoader` 去重注册**：GIVEN 同一 `.so` 的绝对路径，WHEN 连续加载两次，THEN 注册表**条目数**不变（断言条目数，不仅是存在性）。
- **S3 `HybridCacheWrapper` 处置裁决**：GIVEN `#ifdef BUILD_RTL` 构建条件，WHEN 按 G5 确认构建配置，THEN 二选一：可构建则测试在 RTL 构建下执行并通过；不可构建则验收报告记录 deferral（项 / 理由 / 被否替代方案 / 接受人 / 到期复核点）。
- **S4 测试载体与回归约束**：GIVEN 新增测试与测试用 `.so` target，WHEN 跑 ctest 与`git diff`，THEN `test/CMakeLists.txt` 仅用现有工具链、新测试被 ctest 收录并 Passed、全量 ctest 失败集 ⊆ 修复前 7 条、`src/` 零 diff、无新增 `.disabled`。

## Acceptance

- [ ] **AC-1**：`src/core/plugin_loader.cc` 的**每个公开行为分支**都有测试覆盖 —— 取数：
      `grep -rl "PluginLoader\|plugin_loader" test/test_*.cc` **≥1 命中**，且新测试内
      **≥3 个 TEST_CASE** 分别覆盖「加载成功 / 加载失败 / 策略拒绝或 critical 升级」。
- [ ] **AC-2**：`src/utils/dynamic_loader.cc` 的**去重注册语义**有测试 —— 取数：
      `grep -rl "DynamicLoader\|dynamic_loader" test/test_*.cc` ≥1 命中，且存在一个用例
      **连续加载同一 .so 两次并断言注册表条目数不变**（⛔ 断言存在性不够 ⇒ 须断言**条目数**）。
- [ ] **AC-3**：`HybridCacheWrapper` 的处置**已裁决** —— 取数：二选一证据：
      (a) `grep -rl "HybridCacheWrapper" test/test_*.cc` ≥1 命中 **且** 该测试在**开启 RTL 的构建配置**下
      被执行并通过；或 (b) 验收报告有**用户裁决的 deferral 记录**（含 {项, 理由, 被否掉的替代方案,
      接受人, 到期复核点}）。
- [ ] **AC-4**：**零生产代码改动** —— 取数：`git diff --name-only -- src/` 输出为空（⛔ 本 change 只补测；
      若因补测发现缺陷而改实现 ⇒ 该改动须**拆成独立 change** 并登记）。
- [ ] **AC-5**：**测试用 .so 的构建不引入新依赖** —— 取数：`test/CMakeLists.txt` 的新增 target 只用
      **现有**工具链（无 `find_package` 新增 / 无外部下载）。
- [ ] **AC-6**：**新增测试被 ctest 收录并通过** —— 取数：`ctest --test-dir build -N | grep -c '<新测试名>'` ≥1，
      且 `ctest --test-dir build -R '<新测试名>'` → **Passed**。
- [ ] **AC-7**：**ctest 无回归** —— 取数：全量 ctest 的失败条目集合 ⊆ 修复前的 7 条。
- [ ] **AC-8**：**零 `.disabled` 新增** —— 取数：`git status --short | grep '\.disabled'` 输出为空。

## Capabilities

- **新增**：
  - **插件加载路径的可验证性** —— `dlopen` 成功 / 失败 / 策略拒绝 / 去重，4 类行为首次有回归保护。
  - **测试用 `.so` 的构建载体**（最小 `MODULE` target）—— 后续插件类测试可复用。
- **恢复**：`PluginLoader` 的异常路径语义（警告 vs 抛异常）· `DynamicLoader` 的去重语义。
- **不新增**：任何生产运行时能力。

## Impact

- **正面**：
  - 280 行生产代码从「零验证」变为「有回归保护」（其中 111 行是**会抛异常**的路径）。
  - 「插件加载失败时到底怎么办」从**未定义**变成**有判据**。
  - 建立测试用 `.so` 的标准载体 ⇒ 后续插件/动态库类测试不必各自造轮子。
- **负面 / 风险**：
  - **动态库测试在部分平台/环境下可能不稳定**（`dlopen` 依赖运行时搜索路径）⇒ 用**绝对路径**加载
    （从 CMake 注入的路径）⇒ ⛔ 不得依赖 `LD_LIBRARY_PATH`。
  - `HybridCacheWrapper` 可能**需要开启 RTL 构建**才能测 ⇒ 若不可行则诚实 deferral（AC-3b）。
  - **补测可能发现实现缺陷** ⇒ 按「实施阶段的新发现」路由（⛔ 不在本 change 内改实现）。
- **影响面**：`test/`（2~3 个新文件）· `test/CMakeLists.txt`。**零 `src/` 改动** · 零 ABI 变更。
