---
name: cpptlm-compiler-warning-gate
priority: P1
phase: phase-12
category: core-impl
type: chore
状态: "✅ **已完成并归档**（2026-12-27 归档） · 原记录：✅ **已批准**（2026-12-26 · user 会话指令「切 planner 起草 objective → 起提案 → 立项」· metis gap 分析已内联完成（6 检查面落盘于本文件六段）· 待 rdd-builder P0 生成 openspec proposal）"
主题: 工程健康度与技术债治理 (Health / Debt Remediation)
依赖: ADR-088
来源: 2026-12-25 全量健康检查（4235 warning · 0 门禁 · 65% 来自两处 10 行代码）
生成时间: 2026-12-26
---

# cpptlm-compiler-warning-gate: 编译警告归零并接入 `-Werror` 门禁

**主题**: 工程健康度与技术债治理 (Health / Debt Remediation)


## 架构依据

`CMakeLists.txt:69` 已开 `-Wall -Wextra -Wpedantic`：

```cmake
add_compile_options(-Wall -Wextra -Wpedantic)
```

**但没有 `-Werror`** ⇒ 2026-12-25 全量构建实测 **4235 条 warning、0 error**，且**没有任何门禁**会因它们变红
（CI 的 Build 步骤只跑 `cmake --build build -j$(nproc)`，warning 不影响 rc）。

warning 的分布（2026-12-25 全量构建日志实测）：

| 类型 | 条数 | 根因位置 | 单点根因 |
|---|---:|---|---|
| `-Wunused-parameter` | **2356** | `include/core/stream_adapter_base.hh:71-75` | **一个**空实现函数的 **5 个参数写了名字没用** ⇒ 315 个 TU × 5 = 1575 条（**另 781 条分散在 6 个头**） |
| `-Wunused-value` | **1160** | `include/modules_cluster.hh:47-54` | `REGISTER_MODULE` 宏的 `, true` 逗号表达式 idiom ⇒ 每次展开产生 1 条 |
| `-Wunused-but-set-variable` | 248 | 分散 | |
| `-Wattributes` | 130 | 3 处 `[[deprecated]]` 位置错 | ⇒ **由 `cpptlm-deprecation-attribute-enforcement` 处置**（本 change 排除） |
| `-Wswitch` | 95 | 分散 | |
| `-Wdeprecated-declarations` | 82 | `GmmuTLM::set_enabled` 等 | ⇒ **由 `cpptlm-deprecation-attribute-enforcement` 处置**（本 change 排除） |
| `-Wcomment` | 82 | 分散 | |
| 其余 8 类 | 82 | 分散 | |

⇒ **2735 条（65%）来自两处 10 行内的代码**，且两处都有**明确的既有设计意图**：

**根因 1 —— `include/core/stream_adapter_base.hh:70-76`**：基类默认空实现，参数是**给派生类 override 的契约签名**，
基类不用它们。C++ 的惯用解法是**在默认实现里不写参数名**：

```cpp
virtual void bind_port_pair(
    unsigned    /*port_idx*/,
    MasterPort* /*req_out*/,
    SlavePort*  /*resp_in*/,
    MasterPort* /*resp_out*/ = nullptr,
    SlavePort*  /*req_in*/ = nullptr
) {}
```

⇒ **1575 条一次消零**，且**零行为变更**（参数名对派生类 override 无影响）。

**根因 2 —— `include/modules.hh:36-37` + `include/modules_cluster.hh:47-54`**：

```cpp
#define REGISTER_MODULE(T) \
    ModuleFactory::registerModule<T>(#T), true      // ← 宏体自带 ", true"
```
```cpp
const bool _reg_cpucluster = (REGISTER_MODULE(CpuCluster), true);   // ← 调用点又包一层 ", true"
```

`include/AGENTS.md` §设计意图 6 把这个记作「**全局作用域 hack**（C++ 全局作用域禁止 expression statement）」。
两处 `, true` 叠加 ⇒ 外层的 `true` 是「右操作数无效果」⇒ `-Wunused-value`。

**真正的解法不是删 `, true`（那会破坏宏的表达形式），而是换掉「逗号表达式」这个载体**：
用一个**静态初始化 registrar 对象**替代 —— 语义完全等价（C++ 保证全局作用域的动态初始化在
`main()` 前完成，与当前写法一致），但**没有逗号表达式** ⇒ 1160 条一次消零。

⇒ **正确解 = registrar struct**（不是「删 `, true`」——那会让宏无法在全局作用域用作初始化器）。

**已有的正确写法先例**：`include/core/sim_object.hh` 等处已有 `inline` 函数内 static 的单例式注册
（`include/AGENTS.md` §实验 sink 的注册范式：「`inline` 函数内 static ⇒ 跨 TU 唯一」）。

## 范围

- **In-Scope**：
  1. `include/core/stream_adapter_base.hh` 的默认实现**参数名去名化**（注释化）⇒ 消 1575 条。
  2. 其余 **781 条 `-Wunused-parameter`** 的逐文件处置（6 个头）⇒ 逐条判定：
     「契约签名（去名化）」vs「真未使用（删参数或加 `(void)x;`）」。
  3. `REGISTER_MODULE` / `REGISTER_MODULE_COMPOSITE_ONLY` 的 **registrar struct 改造** ⇒ 消 1160 条，
     **注册表条目集合逐条不变**。
  4. `-Wunused-value` / `-Wunused-but-set-variable` / `-Wcomment` / `-Wswitch` 等剩余类的处置。
  5. **CI 接入 `-Werror`**：从**分类子集**起步（`-Werror=unused-parameter -Werror=unused-value`），
     逐步扩面到 `-Wall -Wextra` 全量 ⇒ 每一步都有独立的「当前全绿」证据。
- **Out-Scope**：
  - ⛔ **不改 `-Wattributes` / `-Wdeprecated-declarations`**（⇒ `cpptlm-deprecation-attribute-enforcement` 处置）。
  - ⛔ **不删任何参数**（含真实未使用的）—— ⛔ 只做「去名化」或 `(void)x;`；⚠️ 删参数会改公开签名 ⇒ 越权。
  - ⛔ **不改 `include/abi/cpptlm_emulator.h`**（ABI 冻结面）。
  - ⛔ **不改任何 ADR 正文**。

## Why

**不做的代价**：① 4235 条 warning 是**零成本的噪音** —— 新增一条 warning 与新增 4000 条没有区别 ⇒
warning 面完全失去信号价值；② 「warning 数」不能作为质量指标 ⇒ **任何「零债务」声明都无法机判**；
③ 本仓的评审文化（oracle→critic 双审）建立在「判据可机判」之上 ⇒ 判据面失守会侵蚀整个流程的可信度。

**为什么「清零」比「加抑制」好**：`-Wno-unused-parameter` 一行就能消 2356 条，但那是**把问题藏起来**
⇒ 与本仓「⛔ 不静默 / 闸要有牙」的纪律直接冲突。⇒ 本 change **只允许去名化 / `(void)x;` / 补 `[[maybe_unused]]`**，
⛔ **禁止全局 `-Wno-*`**（AC-7 会机判）。

**为什么必须接 `-Werror` 才能闭环**：只清零不接门禁 ⇒ **下一个 commit 就能重新引入 4000 条** ⇒
本仓历史上已有同类教训（`ADR-088 §D5` 的 23 ABI 冻结面在没有机器面时被精简了 2 次）。
⇒ 目标不是「今天 warning = 0」，而是「**明天 warning 仍然 = 0**」。

**为什么 `-Werror` 不能一次全开**：`-Wall -Wextra` 全量在第 4 类 warning 上（如 `-Wswitch` 95 条、
`-Wcomment` 82 条）可能有**第三方头/宏**引入的 ⇒ 一次全开会引入大量「不是我们的债」的噪声
⇒ 必须**分类分级**：先 `-Werror=unused-parameter,-Werror=unused-value`（可完全由我们控制），
再逐步扩到 `-Werror` 全量（每步独立证据）。

**为什么 registrar struct 是安全的**：C++ [basic.start.dynamic] 保证命名空间作用域对象的动态初始化
在 `main()` 之前完成 ⇒ 与当前「全局 `const bool` 初始化器」**语义等价**。
⚠️ 但**静态初始化顺序**是真实风险：若某 registrar 的构造函数依赖另一个 TU 的静态对象 ⇒ 未定义行为。
⇒ AC-4 要求**进程内注册表条目集合与名称逐条相等**（这是可机判的等价性判据）。

## What Changes

| # | 变更 | 文件 | 约束 |
|:--:|---|---|---|
| 1 | 默认实现的 5 个参数**去名化** | `include/core/stream_adapter_base.hh:70-76` | 只改参数名 → 注释；**签名类型零变更** |
| 2 | 其余 6 个头的 `-Wunused-parameter` 逐条处置 | `include/tlm_legacy/crossbar_tlm.hh`（354）· `include/utils/module_group.hh`（193）· `include/core/sim_module.hh`（165）· `include/tlm_legacy/gpu/pcie_endpoint_tlm.h`（117）· `include/tlm_legacy/arbiter_tlm.hh`（99）· `include/tlm_legacy/cep/tilelink_state_spec.hh`（92）· `include/tlm_legacy/traffic_gen_tlm.hh`（85）· `include/tlm_legacy/cpu_tlm.hh`（80）· `include/chstream_register.hh`（80） | 契约签名 ⇒ 去名化；真未使用 ⇒ `(void)x;` 或 `[[maybe_unused]]` |
| 3 | `REGISTER_MODULE` / `REGISTER_MODULE_COMPOSITE_ONLY` → **registrar struct** | `include/modules.hh:36-49` · `include/modules_cluster.hh:47-90` | **注册表条目集合与名称逐条不变**（AC-4）；`include/AGENTS.md` §设计意图 5/6 同步 |
| 4 | 剩余 warning 类（`-Wunused-value` 残留 · `-Wunused-but-set-variable` · `-Wcomment` · `-Wswitch` · `-Wunused-variable` · `-Wmissing-field-initializers` · `-Wunused-result` · `-Wunused-function` · `-Waddress` · `-Wtype-limits` · `-Wsign-compare` · `-Wunused-local-typedefs` · `-Wdangling-reference`）逐条处置 | 分散 | 逐条判定「真债」vs「有意为之」；真债修、有意为之**逐条记录理由**（AC-5） |
| 5 | CI 接入 `-Werror` | `.github/workflows/ci.yml`（Build 步骤）· `CMakeLists.txt` | 分级：先 `-Werror=unused-parameter -Werror=unused-value`，每级独立证据；**Werror 不得进 Debug 腿以外未验证的腿** |
| 6 | `include/AGENTS.md` §设计意图 5/6 同步（宏体表达形式变更） | `include/AGENTS.md` | 与 registrar struct 的实际形态一致 |

**第 5 项的关键细节**：`-Werror` 会让 **ASan 腿 / Debug 腿 / PTX-EMU 腿**也变红 ⇒ 必须**逐腿验证**
（3 腿 + Debug/ASan 组合）。⇒ AC-8 要求**四腿全绿**才算完成。

## Acceptance

- [ ] **AC-1**：全量构建 warning 总数 **≤ 500** —— 取数：全量构建后 `grep -c 'warning:' <build-log>`。
      （基线 4235 ⇒ 本条要求净减 ≥ 3735。）
- [ ] **AC-2**：`-Wunused-parameter` + `-Wunused-value` 合计 **≤ 100** —— 取数：按 `[-Wunused-parameter]` /
      `[-Wunused-value]` 聚合计数。（基线 3516。）
- [ ] **AC-3**：编译 **0 error** —— 取数：全量构建 rc=0。
- [ ] **AC-4**：**注册表语义等价** —— 取数：改造前后 `ModuleFactory::getModuleRegistry()` 的
      **条目名称集合逐条相等**（写一个一次性比对脚本或用 `--list-types` 对比；
      ⛔ 集合差集非空 ⇒ 判失败：说明 registrar 改造丢了注册项）。
- [ ] **AC-5**：**剩余 warning 逐条有结论** —— 取数：AC-1 之后剩余的 ≤500 条，**每一条**在验收报告里有
      「真债已修」或「有意为之 + 理由」二选一的记录（⛔ 未登记的残留 ⇒ 判失败）。
- [ ] **AC-6**：**CI 含 `-Werror`** —— 取数：`.github/workflows/ci.yml` 的 Build 步骤含 `-Werror=` 标志；
      且 CI 日志显示该标志生效（warning 会直接变红）。
- [ ] **AC-7**：**无新增全局警告抑制** —— 取数：`grep -rn 'Wno-' CMakeLists.txt cmake/ test/CMakeLists.txt`
      的输出**全部**是**针对具体 warning 类**且**有对应注释理由**；⛔ 出现 `-Wno-everything` /
      `-w` / 裸 `-Wno-unused-parameter` 判失败。
- [ ] **AC-8**：**CI 四腿全绿** —— 取数：Release（-Werror）· Debug（-Werror）· Debug+ASan（-Werror）·
      PTX-EMU Release（-Werror）四条构建 + ctest 全绿。⚠️ 若某腿因**外部依赖**（gem5 / CUDA）红 ⇒
      该腿登记 deferral 且**必须给出证据**，⛔ 不得当作通过。
- [ ] **AC-9**：**冻结面零 diff** —— 取数：`git diff --name-only | grep 'include/abi/'` 输出为空。
- [ ] **AC-10**：ctest **无回归** —— 取数：全量 ctest 的失败条目集合 ⊆ 修复前的 7 条。

## Capabilities

- **新增**：
  - **编译警告门禁**（CI 层 `-Werror`）—— 本仓首次具备「warning 不可回归」的机器面。
  - **`[[maybe_unused]]` / 参数去名化**的仓内统一惯例（写入 `include/AGENTS.md`）。
- **恢复**：编译期信号价值（warning 从「零成本噪音」变为「零容忍」）。
- **不新增**：任何运行时能力。

## Impact

- **正面**：
  - warning 从 4235 → ≤500（净减 ≥3735，**93%**）⇒ 编译输出重新具备信号价值。
  - 新增 warning 立即变红 ⇒ 质量门从「人工注意」变为「机器强制」。
  - `REGISTER_MODULE` 的载体从「逗号表达式 hack」变为「registrar 对象」⇒ `include/AGENTS.md` 里
    那段「全局作用域 hack」的说明可以退役 ⇒ 消除一处「文档解释 workaround」的认知负担。
- **负面 / 风险**：
  - **静态初始化顺序**（registrar 构造函数的依赖顺序）—— ⚠️ 真实风险 ⇒ AC-4 的集合等价判据 + AC-8 的四腿验证兜底。
  - **`-Werror` 会让 CI 更严 ⇒ 外部依赖引入的 warning 也会变红** ⇒ AC-8 要求逐腿证据，⛔ 不得静默降级。
  - **逐条处置 781 条 `-Wunused-parameter` 是机械但需要判断的工作**（契约签名 vs 真未使用）⇒ 机械批量
    「加 `(void)x;`」会让契约签名带上噪音 ⇒ **须逐处判定**。
  - **`-Werror` 与 ASan 腿的交互**：ASan 头可能引入 warning ⇒ 需实测（本仓 `histogram.hh:140` 有
    `#if defined(__GNUC__)` 特化，说明已遇过编译器差异）。
- **影响面**：`include/`（若干头）· `CMakeLists.txt` · `.github/workflows/ci.yml` · `include/AGENTS.md`。
  **零公开签名变更**（只去参数名）· **零 ABI 变更** · **零行为变更**（registrar 语义等价）。
