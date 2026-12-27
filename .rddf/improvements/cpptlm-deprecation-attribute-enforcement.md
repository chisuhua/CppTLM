---
name: cpptlm-deprecation-attribute-enforcement
priority: P0
phase: phase-12
category: governance
type: fix
状态: "✅ **已完成并归档**（2026-12-26 归档） · 原记录：✅ **已批准**（2026-12-26 · user 会话指令「切 planner 起草 objective → 起提案 → 立项」· metis gap 分析已内联完成（6 检查面落盘于本文件六段）· 待 rdd-builder P0 生成 openspec proposal）"
主题: 工程健康度与技术债治理 (Health / Debt Remediation)
依赖: ADR-DGPU-08, ADR-CEP-07A
来源: 2026-12-25 全量健康检查（GCC `attribute ignored in declaration` × 130）
生成时间: 2026-12-26
---

# cpptlm-deprecation-attribute-enforcement: 让 `[[deprecated]]` 在语言层真正生效

**主题**: 工程健康度与技术债治理 (Health / Debt Remediation)

## 架构依据

AGENTS.md 与 `include/AGENTS.md` 声明了三处「已废弃」资产：

| 资产 | 声明位置 | 声明的废弃理由 |
|---|---|---|
| `tlm::gpu::PcieEndpointTLM` | `include/tlm_legacy/gpu/pcie_endpoint_tlm.h:57` | 「use PcieEndpointIP instead; Phase 8 整合迁移」 |
| `CoherenceDomain` | `include/core/coherence_domain.hh:30` | 「per ADR-CEP-07A IC1」 |
| `DomainRegistry` | `include/core/coherence_domain.hh:55` | 「per ADR-CEP-07A IC1」 |

三处**都把属性写在了 `class` 关键字之前**：

```cpp
[[deprecated("use PcieEndpointIP instead; Phase 8 整合迁移")]] class PcieEndpointTLM
    : public ChStreamModuleBase {
```

C++ 的属性语法要求 `[[...]]` **跟在被修饰的实体声明之后**，即 `class [[deprecated(...)]] PcieEndpointTLM`。
GCC 的实测输出（2026-12-25 全量构建，130 条 `-Wattributes`）：

```
include/tlm_legacy/gpu/pcie_endpoint_tlm.h:57:74: warning: attribute ignored in declaration of
    'class tlm::gpu::PcieEndpointTLM' [-Wattributes]
include/core/coherence_domain.hh:30:45: warning: attribute ignored in declaration of 'class CoherenceDomain' [-Wattributes]
include/core/coherence_domain.hh:55:45: warning: attribute ignored in declaration of 'class DomainRegistry' [-Wattributes]
```

⇒ **GCC 明确忽略了这三个属性**。这不是「警告」，是**声明意图完全失效**：
新代码使用 `PcieEndpointTLM` / `CoherenceDomain` / `DomainRegistry` 时，编译器**一声不响**。

**这不是孤例**——仓内另有 21 处 `[[deprecated]]` 写法正确（属性跟在声明之后），例如：

- `include/tlm_legacy/gpu/dgpu_board_shell.hh:252`、`:336`
- `include/tlm_legacy/gpu/gmmu_tlm.hh:69`、`:71`、`:73`、`:124`
- `include/tlm_legacy/memory_tlm.hh:122`
- `include/tlm_legacy/pcie/pcie_link_phy_mux_tlm.hh:98`、`:101`
- `include/bundles/pcie_tlp_wire_bundle.hh:81`、`:84`
- `include/utils/module_group.hh:348`
- `include/tlm_legacy/gpu/pcie_endpoint_tlm.h` 的**函数**级属性（`:81` 等）

⇒ 仓内已有**正确写法的先例** ⇒ 本 change 是**把 3 处对齐到既有正确写法**，不是发明新形式。

**第二层事实**：这 3 个类**仍在承重**（2026-12-25 实测）：

| 资产 | `src/` 引用 | `test/` 引用 | 已注册 |
|---|---|---|---|
| `PcieEndpointTLM` | 2（`src/tlm/gpu/dgpu_board_shell.cc:14` · `src/tlm/gpu/pcie_endpoint_tlm.cc:5`） | 17 | ✅（`include/chstream_register.hh:201`） |
| `CoherenceDomain` / `DomainRegistry` | 4（`src/core/module_factory.cc:58` · `src/core/module_factory_validate.cc:41` · `src/core/coherence_domain.cc:9`） | 10（`test/test_coherence_domain.cc:7` · `test/test_domain_boundary.cc:2` 等） | — |

⇒ 修完属性后，这些使用点会**立刻产生 `-Wdeprecated-declarations` 警告**（实测仓内已有 82 条该类警告）⇒
**这是本 change 的可见效果，也是它的验收信号**（AC-3）。

**架构依据的落点**：本 change **不改任何 ADR 决策**，只让既有声明（AGENTS.md 的「冻结面」纪律 + ADR-DGPU-08 §2.3 +
ADR-CEP-07A IC1）在编译器层真正生效。`include/abi/cpptlm_emulator.h`（**15 个 ABI 函数**的冻结面）**零改动**。

## 范围

- **In-Scope**：
  1. 3 处 `[[deprecated]]` 的**位置修正**（属性移到 `class` 之后）—— 纯语法修正，**语义零变更**。
  2. 修完后**使用点**产生的 `-Wdeprecated-declarations` 警告的**处置**：
     - 仓内**生产代码**（`src/`）的使用点 —— 逐条判定：属「迁移未完成」还是「该 API 实际仍在承重」。
       处置二选一：(a) 该 API 仍在承重 ⇒ **撤销其 deprecated 标记**并改注释为「仍在用，迁移未完成」；
       (b) 确属迁移未完成 ⇒ **本 change 内完成迁移**（工作量小者）或**收窄该属性到具体成员**。
     - `test/` 的使用点 —— 加**局部抑制**（`#pragma GCC diagnostic` 或等价）并注明抑制理由，⛔ 不得全局关闭。
  3. 一条**常驻闸**（防回归）：断言「全仓无 `[[deprecated]]` 写在 `class`/`struct` 之前」的写法
     ⇒ 可落在 `scripts/test/` 下新增或并入既有 doc/契约闸。
- **Out-Scope**：
  - ⛔ **不改 `include/abi/cpptlm_emulator.h`**（ABI 冻结面，15 个函数零改动）。
  - ⛔ **不改 `PcieEndpointTLM` / `CoherenceDomain` / `DomainRegistry` 的任何方法签名或实现**。
  - ⛔ **不删除** `PcieEndpointTLM`（Phase 8 整合迁移是独立工程量，且 `chstream_register.hh` 仍注册它）。
  - ⛔ **不整体迁移** 27 处调用点（那是独立 change）—— 本 change 只**恢复属性生效**并做**逐点裁决 + 局部处置**。

## Why

**不做的代价**：AGENTS.md 的「冻结面」纪律是本仓**最核心的架构约束之一**
（「23 ABI 冻结 · `pcie_endpoint_tlm.h` 与 `cpptlm_emulator.h` 零修改」），而它在**语言层是空的**：
任何新代码都能无警告地引用已废弃类 ⇒ 约束退化为**纯文档约定** ⇒ 一旦有人读了 AGENTS.md 就以为有机器保障，
实际没有 ⇒ 这类「文档说 A、机器做 B」的失真在本仓已造成过代价（`ADR-X.16` 锚点符号化 · ADR-GOV-01 修订闸）。

**为什么不是「直接删掉这 3 个类」**：它们仍在承重（src 6 处 / test 27 处）⇒ 删除是**独立工程量**（远超本 change）
⇒ 会把一个 3 行语法修正变成一个跨模块重构 ⇒ 违反「改动最小化」。

**为什么不是「只修位置，不管使用点的警告」**：修完属性后使用点会立刻报 82+ 条弃用警告 ⇒
若不处置，**CI 会从 0 个该类新警告变成几十条** ⇒ 团队会要求「回退这个修正」⇒ 属性又回到失效状态。
⇒ 必须**同批处置**，否则本 change 会被自己的效果否掉。

**为什么不能「直接删掉属性」**：那等于放弃「PcieEndpointTLM 已废弃 / CoherenceDomain 已退役」这条**已被 ADR 记录的事实**
⇒ 属**单方面改已签批 ADR 的决策** ⇒ 越权。

## What Changes

| # | 变更 | 文件 | 约束 |
|:--:|---|---|---|
| 1 | `[[deprecated(...)]] class X` → `class [[deprecated(...)]] X` | `include/tlm_legacy/gpu/pcie_endpoint_tlm.h:57` · `include/core/coherence_domain.hh:30` · `:55` | 纯位置修正；**消息字符串逐字保留** |
| 2 | `src/` 使用点逐条裁决 + 处置 | `src/tlm/gpu/dgpu_board_shell.cc` · `src/tlm/gpu/pcie_endpoint_tlm.cc` · `src/core/module_factory.cc` · `src/core/module_factory_validate.cc` · `src/core/coherence_domain.cc` | 逐点判定「仍在承重」⇒ 撤销该属性的**类级**标记（改注释说明）vs「迁移未完成」⇒ 收窄到成员级或完成迁移 |
| 3 | `test/` 使用点局部抑制 + 理由注释 | `test/test_pcie_endpoint_tick_e2e.cc` 等 27 处 | 局部 `diagnostic ignored`；⛔ 不得 `-Wno-deprecated-declarations` 全局化 |
| 4 | 新增「deprecated 位置写法」常驻闸 | `scripts/test/`（新脚本 + ctest 注册） | 判据：`grep -rnE '\[\[deprecated[^]]*\]\][[:space:]]*(class\|struct)' include/ src/` 输出为空 |

**第 4 项的判据形态**：⛔ 不得只匹配 `class`/`struct` —— 还要覆盖 `enum` / `union` / 函数（函数级属性写在
`[[deprecated]] void f()` 是**合法**的 ⇒ 不该误报）⇒ 闸须**区分位置合法性**，不是简单 grep。

## Acceptance

- [ ] **AC-1**：全量构建日志中 `-Wattributes` 的 `attribute ignored in declaration` 命中数 = **0**
      —— 取数：全量构建后 `grep -c 'attribute ignored in declaration' <build-log>` == 0。
- [ ] **AC-2**：3 处属性**真生效** —— 取数：全量构建日志中 `-Wdeprecated-declarations` 命中数 **> 0**
      且其出现位置覆盖 `PcieEndpointTLM` / `CoherenceDomain` / `DomainRegistry` 的使用点
      （⛔ 仅有 0 条 ⇒ 属性未生效 ⇒ 判失败）。
- [ ] **AC-3**：`include/abi/cpptlm_emulator.h` **零 diff** —— 取数：`git diff --name-only | grep 'include/abi/'` 输出为空。
- [ ] **AC-4**：3 个类的**方法签名与实现零 diff** —— 取数：`git diff` 中 `pcie_endpoint_tlm.h` / `coherence_domain.hh` /
      `coherence_domain.cc` 的改动行**只有属性位置那一处**（逐行人工确认 + diff 行数 ≤ 6）。
- [ ] **AC-5**：**仓内无「属性写在 `class`/`struct` 之前」的写法** —— 取数：新增闸的 ctest 条目为 Passed。
- [ ] **AC-6**：`src/` 使用点的弃用警告数 = **0**（或每一条都有**逐点裁决记录**在验收报告里）
      —— 取数：全量构建后 `grep -c 'deprecated-declarations' <build-log>` 的每条都能对应到一条裁决记录。
- [ ] **AC-7**：编译 **0 error** —— 取数：全量构建 rc=0。
- [ ] **AC-8**：**未引入新的全局警告抑制** —— 取数：`grep -rn 'Wno-deprecated-declarations' CMakeLists.txt cmake/ test/ CMakeLists.txt`
      输出为空（⛔ 全局 `-Wno-deprecated-declarations` 判失败）。
- [ ] **AC-9**：ctest **无回归** —— 取数：全量 ctest 的失败条目集合 ⊆ 修复前的 7 条（⛔ 不得新增失败）。

## Capabilities

- **新增**：**无新增运行时能力**。
- **恢复**：①「已废弃」声明的**语言层强制**（3 个类）；② AGENTS.md「冻结面」纪律的**机器面**（首次成立）。
- **新增闸**：`deprecated` 属性位置写法常驻闸（防同类回归）。
- **产出**：3 个资产「仍在承重 / 迁移未完成」的**逐点裁决记录**（验收报告内）—— 这是后续独立迁移 change 的输入。

## Impact

- **正面**：
  - 「PcieEndpointTLM 已废弃」「CoherenceDomain 已退役」从**文档约定**变成**编译期事实**。
  - 新增闸防同类回归（同类写法在 C++ 里极常见且编译器**只警告不报错** ⇒ 极易复发）。
  - 零 ABI 变更（`include/abi/` 零 diff）⇒ 冻结面不受影响。
- **负面 / 风险**：
  - 属性生效后使用点产生弃用警告 ⇒ 若处置不当会让 CI 噪声上升 ⇒ AC-6 要求**逐点裁决 + 零遗留**。
  - 「撤销某个类的 deprecated 标记」听起来像**放弃一条已记录的架构决策** ⇒ ⚠️ 严格区分：
    **撤销标记 ≠ 撤销决策**。若判定某资产仍在承重，其 ADR 记录（ADR-DGPU-08 / ADR-CEP-07A）仍然有效，
    本 change 只调整**代码标记与实际使用状态的一致性** ⇒ 若需要改动 ADR 层面的「该类是否应废弃」判定，
    ⛔ **本 change 停手**，转 architect（`design_drift`）。
  - `test/` 的局部抑制有「抑制泛滥」风险 ⇒ AC-8 + 每处抑制必须带理由注释。
- **影响面**：3 个头文件的 3 行 + 若干使用点的处置 + 1 个新闸。**零 ABI 变更 · 零公开签名变更**。
