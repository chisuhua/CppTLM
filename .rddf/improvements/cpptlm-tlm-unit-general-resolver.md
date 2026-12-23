---
name: cpptlm-tlm-unit-general-resolver
priority: P1
phase: phase-1
category: core-impl
type: feature
主题: 通用基础架构 (事务/错误/复位/拓扑/metrics) v1.2 治理完成
依赖:
  - ADR-X.25
  - ADR-X.21
  - ADR-X.22
  - ADR-X.24
来源: "ADR-X.25 v0.5（D25-2 / D25-4 解析器与父子边界部分）+ docs/architecture/20-tlm-unit-design-container-infrastructure.md v0.5 §3/§5.1"
生成时间: 2026-12-19
状态: "✅ **已完成并归档**（2026-12-20 归档） · 原记录：✅ **已批准**（2026-12-19 user 条件授权「审查通过后实施」；metis 1 轮 + critic 2 轮 APPROVE）"
roadmap_ref:
  project_id: 通用基础架构 (事务/错误/复位/拓扑/metrics) v1.2 治理完成
  phase: phase-1
---

# cpptlm-tlm-unit-general-resolver

**主题**: 通用基础架构 (事务/错误/复位/拓扑/metrics) v1.2 治理完成

## 架构依据

- 真源：`docs/adr/ADR-X.25-tlm-unit-general-infrastructure.md`（v0.5）D25-2（端口语义/显式连接模式）、D25-4（唯一递归端点解析器/递归别名/父子边界/校验适用范围）。
- 契约正文：`docs/architecture/20-tlm-unit-design-container-infrastructure.md` v0.5 §3.1/§3.2/§5.1。
- 判据：ADR-X.25 Verification `V25-2`、`V25-7`（解析器/别名/父子边界部分）、`V25-10`（latency 范围部分）。
- 既有决策边界：`ADR-X.21` D3（非 TlmUnit 端点 `WARN+continue` 零回归）/ D4（latency=0）· `ADR-X.22` D1/D3/D4（类型级端口 / 连接分层 / V22-12）· `ADR-X.24`（装配域，解析器不另造域）。

## 范围

- **In Scope**：
  - 合并三份 `parsePortSpec` 为**唯一递归端点解析器**（Step 5 latency、Step 6、Step 7c、声明期守卫、环检测共用；同一非法路径给一致错误）。
  - TlmUnit Packet 端点任意深度 `instance_path.port_label` 解析；作用域相对（顶层=根相对，嵌套 inline relative；v1 无 `/` 根锚点）；TlmUnit 解析失败硬错误。
  - 端口标签约束（非空/非纯数字/实例内唯一/不含 `.`，仅 TlmUnit Packet 端点）；`mirrorExisting*Port` 重复标签硬错误；显式正向连接模式声明（canonical / legacy，仅挂 Initiator 单端；未声明/双标硬错误；不破坏 AC-6 4 参 `= delete`）。
  - 角色校验（`src` Initiator / `dst` Target；专属错误）；`outputs`/`inputs` 角色无关递归别名（兄弟/自身端口同名冲突、别名循环、解析上限硬错误）；错误消息最小字段集。
  - 父子边界：⛔ `on_assembled()` `PortPair` 桥接；路径①递归别名直达子端口；路径②父独立内部端口 ↔ 子端口建 `PortPair`（`tick()` C++ 转发 + 逻辑边登记契约；逻辑边 helper 具体实现见 change `cpptlm-tlm-unit-root-cycle-detection`）；`collectExternalPairs()` 仅未外露内部 pair；父 inline connections 引用父自身 v1 不支持。
  - 共用解析器严格化**仅作用 TlmUnit Packet 端点**；非 TlmUnit 既有端点（含跨容器 dotted）维持 `WARN+continue`/wildcard 零回归；`latency != 0` 检查仅 TlmUnit 端点。
  - **接口/迁移钉死**（详见 `.rddf/roadmap/tlm-unit-general-infrastructure-change-split.md` §4）：5 参 `PacketDirection`=显式 legacy；canonical 显式正向标记（不恢复 4 参构造）；模式可查询；解析器单一头/函数返回 `{unit_path, port_label, role, kind}`、五入口共用、深度上限常数；父 inline 引用父自身=主动硬错误；本 change 不落逻辑边 helper 实现；既有 legacy/标签迁移同批完成。
  - **V25-3 同级拓扑判据归本 change**（canonical 同 pair 反向回程、纯 JSON 连接 P5 shell 业务往返、重复绑定、悬空定义、空 `connections` 保留、latency 正负控）。
- **Out of Scope**：
  - ⛔ 根级全树环检测判环图/逻辑边 helper 实现（→ `cpptlm-tlm-unit-root-cycle-detection`）。
  - ⛔ 事务运行时/账本/复位排空（→ `cpptlm-tlm-unit-txn-runtime`）。
  - ⛔ 蓝图基座/多 bank（→ `cpptlm-tlm-unit-blueprint-base`）。
  - ⛔ 典型模块与端到端示例（→ `cpptlm-tlm-unit-typical-modules`、`cpptlm-tlm-unit-e2e-scenarios`）。
  - ⛔ 不改 `ADR-X.18` 方向属性语义（运行时方向仍 `Packet::type`）；不改冻结面/23 ABI/`TxnBlock` 8 字段/`tlm_unit_codec.hh` 身份语义。

## Why

ADR-X.25 D25-2/D25-4 要求 TlmUnit 成为通用逻辑/IP 模块基类（C++ 声明任意 Packet 端口、JSON 配任意深度层次拓扑），现状缺口：仅单层 exposed；`parsePortSpec` 三份拷贝首点切分；`parent.child.label` 不可表达；连接模式未显式；非 TlmUnit dotted 路径静默吞。本 change 是基础设施第一块（其它 TlmUnit 运行时/环检测/蓝图/示例都依赖本解析器与端口契约）。

## What Changes

**In Scope**：见上「范围」。  
**Out of Scope**：见上。

## Capabilities

- TlmUnit Packet 端口任意深度递归解析/角色校验/别名解析/错误可观测（完整路径+字段集）。
- 显式连接模式声明（canonical 双向 / legacy 单端口径）+ 重复标签硬错误 + AC-6 编译期护栏保留。
- 非 TlmUnit 旧路径零回归（`module.<数字索引>`、WARN+continue、exposed latency 不变）。
- 父子边界 v1 明确（无 `PortPair` 桥接；递归别名或父独立内部端口 + C++ 转发）。

## Impact

- **实现面**：`src/core/module_factory.cc`（唯一递归解析器/端口守卫/别名/父子边界相关装配路径；现有 `parsePortSpec` 三份合并）；`src/core/connection_resolver.cc`（非 TlmUnit 路径保持零回归）；`include/core/tlm_unit_packet_port.hh`（模式声明通道，不破坏 4 参 `= delete`）；可能 `include/core/tlm_unit.hh` / `include/core/sim_module.hh` 递归访问 helper。
- **契约同步**：`tlm-unit-packet-plane`/`tlm-unit-assembly-surface` delta（由 builder P0/P1 落 `.openspec.yaml`/specs，列明 Requirement/Scenario 名）；`ADR-X.21`/`ADR-X.22`/`ADR-X.24` SU 清单；同步改写因 D25-2/D25-4 口径变更必然翻红的既有断言（覆盖不得减少）。
- **共享门禁**：按 `.rddf/roadmap/tlm-unit-general-infrastructure-change-split.md` §3（冻结面/`--list-types --json` 快照/`tlm_unit_codec.hh` 文件级零 diff/回基线快照/覆盖下限）。
- **风险/回滚**：改动面较大；单 change 可 revert（无持久化格式）；解析器行为收紧仅限 TlmUnit 平面，非 TlmUnit 零回归为门禁。

## Acceptance

- [ ] **AC-1（V25-2 端口声明与模式）**：C++ 声明 ≥2 标签多个 Initiator/Target 端口，JSON 仅按 `inst.port` 引用；非法标签（`.`/纯数字/重复 mirror）硬错误（仅 TlmUnit 端口；`xbar.0` 等非 TlmUnit 数字索引零回归）；角色匹配（`src` Initiator/`dst` Target；写反/同角色专属报错）；Packet↔ChStream 硬错误；模式接口按 split §4.1（5 参=显式 legacy；canonical 显式正向标记不恢复 4 参不变式；模式可查询；未声明/双标经合法夹具构造必红；既有 `test/test_tlm_unit_directional_cycle.cc` 无方向 4 参不可构造 `static_assert` 保留）；`Packet::type` 为运行时方向真源；`TxnBlock` 8 字段往返不变；端口所有权/池计数零泄漏；legacy 声明迁移清单同批完成。
- [ ] **AC-2（V25-7 唯一递归解析器 + 别名 + V25-3 同级拓扑）**：三份 `parsePortSpec` 合并为唯一实现（单一头/函数返回 `{unit_path, port_label, role, kind}`；五入口共用且同非法路径错误一致；深度上限常数 N 通过 / N+1 硬错误）；2~3 层嵌套作用域相对 + 顶层全路径示例跑通（嵌套引用祖先/根 ⇒ 硬错误）；V25-3 全部（canonical 同 pair 反向回程正控、纯 JSON 连接 `TlmUnitPacketShell` 业务往返、重复绑定、悬空端口=JSON 端点不可解析、空 `connections` 场景保留、latency 正负控）；TlmUnit 负例（缺失路径/含点标签/角色错配/别名循环/超解析上限/别名与自身端口同名/兄弟别名冲突/别名递归指向 ChStream 或 Bundle）硬错误且消息含完整路径 + 最小字段集（逐字段断言）；`outputs`/`inputs` 角色无关递归解析到孙层 Packet 成功连接；非 TlmUnit 旧路径（单段 `module.port` 与跨容器 dotted）维持 `WARN+continue`/wildcard 零回归；`latency != 0`（含 TlmUnit dotted/递归）硬错误、非 TlmUnit exposed latency 零回归；Bundle 越壳仍拒。
- [ ] **AC-3（V25-7 父子边界）**：`on_assembled()` `PortPair` 桥接用例被拒（`SimplePort` 单 pair 冲突，不静默）；纯结构容器 `outputs`/`inputs` 递归别名直达子端口正控通过；父独立内部端口 ↔ 子端口建 `PortPair`（双向投递）正控通过；`collectExternalPairs()` 仅未外露内部 pair（既有壳用例零回归）；**父 inline `connections` 引用父自身端口 = 主动硬错误（专用消息）+ 测试**；**本 change 不含逻辑边 helper 实现**（仅契约留待 #2）。
- [ ] **AC-4（零回归与冻结面）**：按 split §3 共享门禁（`[tlm_unit]` 新模型口径全绿 + 覆盖不低于快照 + 指定回归全绿 + `--list-types --json` 快照 diff 为空 + 4 冻结头 + 23 ABI + `tlm_unit_codec.hh` 文件级零 diff + `TxnBlock` 8 字段不变）；本 change 独立结束时 `[tlm_unit]` 全绿。
- [ ] **AC-5（契约同步，builder P0/P1 后验）**：main spec delta 落位（Requirement/Scenario 名逐项列明）+ `ADR-X.21`/`ADR-X.22`/`ADR-X.24` SU 清单 + doc20/README 状态指针；builder 补齐后 `openspec validate cpptlm-tlm-unit-general-resolver --strict` 通过。

## 审查轨迹（metis 1 轮 + critic 2 轮 · 2026-12-19）

- **critic（plan 档）**：第 1 轮 REJECT（1 BLOCKER：p5 前置/共享文件未列；3 SHOULD_FIX + 4 NIT）→ 已修 → 闭合复审 **APPROVE / mergeable: yes / scope_exceeded: false / 0 BLOCKER**。
- **metis（1 轮）**：

- metis 对本批 6 份合并审查（P0×10 / P1×5 / P2×3）；本份处置：已补 V25-3 归属、模式接口契约（split §4.1）、解析器 API/深度上限（§4.2）、父 inline 自引用=硬错误、错误最小字段逐项断言、legacy 迁移清单与共享门禁引用；明确不落逻辑边 helper 实现。
- 拆分规格（V25 归属矩阵 / 共享门禁 / 裁决 / 依赖顺序）：`.rddf/roadmap/tlm-unit-general-infrastructure-change-split.md`。
