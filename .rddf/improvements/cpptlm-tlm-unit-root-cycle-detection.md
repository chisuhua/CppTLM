---
name: cpptlm-tlm-unit-root-cycle-detection
priority: P1
phase: phase-1
category: core-impl
type: feature
主题: 通用基础架构 (事务/错误/复位/拓扑/metrics) v1.2 治理完成
依赖:
  - cpptlm-tlm-unit-general-resolver
  - ADR-X.25
  - ADR-X.24
  - ADR-X.22
来源: "ADR-X.25 v0.5（D25-4 根级全树环检测部分）+ docs/architecture/20-tlm-unit-design-container-infrastructure.md v0.5 §5.1/§5.3"
生成时间: 2026-12-19
状态: "✅ **已完成并归档**（2026-12-20 归档） · 原记录：✅ **已批准**（2026-12-19 user 条件授权「审查通过后实施」；metis 1 轮 + critic 2 轮 APPROVE）"
roadmap_ref:
  project_id: 通用基础架构 (事务/错误/复位/拓扑/metrics) v1.2 治理完成
  phase: phase-1
---

# cpptlm-tlm-unit-root-cycle-detection

**主题**: 通用基础架构 (事务/错误/复位/拓扑/metrics) v1.2 治理完成

## 架构依据

- 真源：`docs/adr/ADR-X.25-tlm-unit-general-infrastructure.md` v0.5 D25-4（根级全树环检测：端口粒度节点 + `AssemblyContext` 汇总 + 逻辑边登记 + `(owner, generation)` 归属）、D25-7（对 `ADR-X.22` D7 / `ADR-X.24` 的关系与 delta 义务）。
- 契约正文：`docs/architecture/20-tlm-unit-design-container-infrastructure.md` v0.5 §5.1/§5.3。
- 判据：ADR-X.25 `V25-7`（环检测部分）。
- 既有决策边界：`ADR-X.22` D7（跨层环范围外 → 本 change 修订）/ V22-19/19b · `ADR-X.24` D1/D2（`AssemblyContext` 装配域与清理点）· `ADR-X.21` PPR-18 两桶判环。

## 范围

- **In Scope**：
  - 端口粒度判环图：顶点唯一键 `(unit_path, port_label)`；canonical pair Request `src→dst` / Response `dst→src`；legacy 单向单边；两桶分别判环（PPR-18，各取至多一个 witness）；witness 输出完整跨层路径。
  - `AssemblyContext` 汇总：各层 factory 在 Step 9/`on_assembled()` 后把 `TlmUnitPacketPort*` 的 `PortPair` 边与已登记逻辑边（排除仅 ChStream pair）按 `(owner, generation)` 写入共享 `assembly_context()`；factory `instantiateAll` 入口按代整批撤销（对齐 `ADR-X.24` D2 清理点 1）；仅未注入自建根 factory 在提交 `instances` 前统一两桶判环（不以 `host_==nullptr` 猜根）。
  - C++ 逻辑转发边登记 helper（基类）：同向桶 `in_port→out_port`（Response 反向）；未登记属契约违约；合法转发链（如 `U.i→A.t_in→A.i_out→D.t`）不误拒、独立多通道不假环、真自环/跨层环可捕获。
  - 层内 per-layer 检测保留为提前失败（同端口粒度/两桶，命中即止不重复报）；跨层环由根级收口硬错误。
  - `ModuleFactory::detect_cycle` 公开形态保持（static 纯函数/const 入参/同输入同输出/不改入参边表）。
- **Out of Scope**：
  - ⛔ 递归解析器/端口声明/别名（→ `cpptlm-tlm-unit-general-resolver`）。
  - ⛔ 事务运行时/蓝图/典型模块（后续 change）。
  - ⛔ 不改冻结面/23 ABI/`TxnBlock` 8 字段/`tlm_unit_codec.hh`；不引入非零 latency/背压。

## Why

现状环检测 per-layer、按 Initiator 单 `PacketDirection` 单桶；`on_assembled()` 代码级转发无 pair 边；跨层环声明范围外（`ADR-X.22` D7）。ADR-X.25 要求根级全树环检测（端口粒度 + `AssemblyContext` + 逻辑边），否则层次化/双向/逻辑转发场景会漏检或误拒。

## What Changes

**In Scope**：见上「范围」。  
**Out of Scope**：见上。

## Capabilities

- 根级全树跨层环/真自环可机判硬错误；合法转发链/独立多通道零误拒。
- `(owner, generation)` 归属 + 按代清理 ⇒ 二次装配无残留边假阳性。
- `detect_cycle` 纯函数性质/确定性 witness 保持。

## Impact

- **实现**：`src/core/module_factory.cc`（边汇总/根级判环/per-layer 提前失败）、`include/core/module_factory.hh`（边表/CycleEdge 映射）、`include/utils/module_group.hh`（`AssemblyContext` 扩展边存储 + 清理）、`include/core/tlm_unit.hh`（基类逻辑边登记 helper）；测试 `test/test_tlm_unit_packet_plane.cc`（PPR-12/14）、`test/test_tlm_unit_directional_cycle.cc`（DC-AC7/DC-AC12）同步改写。
- **契约同步**：`tlm-unit-packet-plane` Requirement 正文级 MODIFIED（节点粒度/逻辑边纳入/方向来源）+ 场景 PPR-12/14/16/17/18（Requirement/Scenario 名逐项列明）；`ADR-X.22` SU + `ADR-X.21`（D7 相关）SU + doc15/16/19/20/README 状态指针。
- **零回归面**：按 `.rddf/roadmap/tlm-unit-general-infrastructure-change-split.md` §3 共享门禁（`[tlm_unit]` 新模型口径全绿含覆盖下限 + `--list-types --json` 快照 diff 为空 + 4 冻结头/23 ABI/`tlm_unit_codec.hh` 文件级零 diff + 回基线快照）。
- **风险/回滚**：单 change 可 revert；边存储归属/清理正确性是关键（防二次装配假阳性）；与 #1 串行合并。

## Acceptance

- [ ] **AC-1（V25-7 端口粒度判环图）**：顶点唯一键 `(unit_path, port_label)`（来自 #1 解析器结果）；canonical pair 双向双边入两桶、legacy 单边；两桶分别判环（PPR-18，各取至多一个 witness）；witness 含完整跨层路径且确定性；非法/缺失模式不得静默丢边；仅 ChStream pair 排除出图 + hook pair 纳入图。
- [ ] **AC-2（V25-7 跨层环与合法链）**：2~3 层 TlmUnit 嵌套中跨层环硬错误；已登记 C++ 逻辑转发边跨层闭合成环硬错误；合法跨层双向 pair 与含 C++ 逻辑转发的多跳无环链正控通过（转发链不误拒、独立多通道不假环）；真自环仍硬错误；层内环提前失败不重复报。
- [ ] **AC-3（`AssemblyContext` 汇总与代际清理，具体夹具）**：各层边按 `(owner, generation)` 写入共享 `assembly_context()`；根判定由 `AssemblyContext` 归属决定（注入根 vs 未注入自建根的具体夹具 + 可观察结果，不以 `host_==nullptr` 猜根）；同一 factory 连续两次 `instantiateAll`（不同拓扑）无上一代残留边假阳性；装配异常中途失败按代清理。
- [ ] **AC-4（逻辑边 helper 与 detect_cycle 形态）**：基类逻辑边登记 helper 签名/调用时机/重复登记/Response 桶反向派生可机判；未登记逻辑边属契约违约（文档+测试约束或显式人工审查项）；`ModuleFactory::detect_cycle` 公开纯函数形态（static/const/同输入同输出/不改入参）编译期断言 + 同输入两次调用结果一致；非 TlmUnit 旧路径 `WARN+continue`/既有方向检测零回归。
- [ ] **AC-5（契约同步，builder P0/P1 后验）**：main spec requirement 级 MODIFIED + 场景更新（PPR-12/14/16/17/18；列名）；`ADR-X.22`/`ADR-X.21` SU + doc15/16/19/20/README；三处既有断言同步改写且覆盖不得减少；builder 补齐后 `openspec validate cpptlm-tlm-unit-root-cycle-detection --strict` 通过。

## 审查轨迹（metis 1 轮 + critic 2 轮 · 2026-12-19）

- **critic（plan 档）**：第 1 轮 REJECT（1 BLOCKER：p5 前置/共享文件未列；3 SHOULD_FIX + 4 NIT）→ 已修 → 闭合复审 **APPROVE / mergeable: yes / scope_exceeded: false / 0 BLOCKER**。
- **metis（1 轮）**：

- metis 对本批 6 份合并审查（P0×10 / P1×5 / P2×3）；本份处置：已将 AC-3 具体化为注入根 vs 未注入自建根夹具；补 ChStream-only pair 排除、hook pair 纳入、非法模式不丢边、witness 确定性、异常按代清理、`detect_cycle` 编译期断言、ADR-X.21/22 SU 与 doc 指针清单、迁移覆盖下限。
- 拆分规格（V25 归属矩阵 / 共享门禁 / 裁决 / 依赖顺序）：`.rddf/roadmap/tlm-unit-general-infrastructure-change-split.md`。
