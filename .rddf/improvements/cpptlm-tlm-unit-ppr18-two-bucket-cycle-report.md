---
name: cpptlm-tlm-unit-ppr18-two-bucket-cycle-report
priority: P1
phase: phase-1
category: core-impl
type: bugfix
主题: 通用基础架构 (事务/错误/复位/拓扑/metrics) v1.2 治理完成
依赖:
  - ADR-X.22
  - ADR-X.23
来源: "`ADR-X.22` 2026-12-09 `## Status Update`（`criterion=PPR-18` · 方向裁定 = **按规范改实现**，⛔ 非收窄规范）"
生成时间: 2026-12-09
状态: "✅ **已实施**（2026-12-15 · rdd-quick 轻量路径（无 openspec change）· 实现 commit `684feea6` · 验收 `.rddf/reviews/cpptlm-tlm-unit-ppr18-two-bucket-cycle-report-verify.md` AC-1~AC-7 全绿 · 状态行 2026-12-15 回填）"
roadmap_ref:
  project_id: 通用基础架构 (事务/错误/复位/拓扑/metrics) v1.2 治理完成
  phase: phase-1
---

# cpptlm-tlm-unit-ppr18-two-bucket-cycle-report

**主题**: 通用基础架构 (事务/错误/复位/拓扑/metrics) v1.2 治理完成

## 架构依据

`ADR-X.22` PPR-18 判据原文：**「两方向子图各含一环 ⇒ 分别报出两个环路径」**。C2（`cpptlm-tlm-unit-directional-cycle-detection`，2026-12-08 归档）已实现「按方向子图分别判环」，但**首个环命中即 `fail_hard` + `return false`**（`src/core/module_factory.cc` 的 `for (auto* bucket : {&req_edges, &resp_edges})`，文本锚，当前约 `:2065`）⇒ **resp 桶永不被检** ⇒ PPR-18 未满足。

`ADR-X.22` 2026-12-09 SU 已裁定：**按规范改实现**（⛔ 非收窄规范）。由 `test/test_tlm_unit_directional_cycle.cc` 的 `DC-B9`（4 实例 req/resp 双不相交环）实测坐实：stderr 含 req 环的 `RqA`/`RqB`，不含 resp 环的 `RsC`/`RsD`。

`fail_hard` 只打印 + 置 `connection_failed`（`std::fprintf(stderr, "[ModuleFactory] %s\n"`，文本锚 `:744-751`），**可分别调用两次**。

## 范围

- **In Scope**：
  - 改 `for (auto* bucket : {&req_edges, &resp_edges})` 块：**固定 Request、Response 顺序**，各取至多**一个**环 witness（`detect_cycle` 本就只返回首环），**两桶都检查后统一返回失败**。
  - 报出串加方向标识：`[ModuleFactory] TlmUnit 装配期检测到环（Request）: RqA -> RqB -> RqA`。
  - **同批改写** `DC-B9`：从「现状锁定 tripwire」改为「PPR-18 已满足」的**重新武装哨兵**（`RsC`/`RsD` 必须出现 + 计数断言）。
- **Out Scope**（⛔ 不得混入）：
  - ⛔ **不改 `ModuleFactory::detect_cycle` 的签名与语义**（spec 规定其为 `public static` 纯函数，只返回首环）；改成「返回全部环」= scope creep（会连带动 `DC-AC12`）。
  - ⛔ 不枚举同一方向的全部环；⛔ 不跨环去重。
  - ⛔ 不改规范（`tlm-unit-packet-plane` 的 `tlm-unit-assembly-cycle-detection` 只要求「输出环路径」）。
  - ⛔ 不改 `fail_hard` 语义。

## Why

**症状**：真·双环拓扑（req 子图一环 + resp 子图一环）只报出 req 环，resp 环被静默吞掉。

**为什么现在做**：PPR-18 是 `ADR-X.22` 转 Accepted 的 **V22 判据集之一**（V22 全勾 ∧ json-assembly 归档 ⇒ 该 ADR 转 Accepted，见 `ADR-X.22:309`）。改动局部（一个 `for` 块 + 一处测试断言），可独立 revert。

## What Changes

1. **两桶报出逻辑（钉死 `return` 位置）**：块内用 `bool cycle_found = false`；每桶命中则打印 + `cycle_found = true`；循环**结束后** `if (cycle_found) return false;`。⛔ **不得**改成「交给末尾 `return !connection_failed`」—— 那会让失败装配**仍把实例表提交**（`:2078-2081` 的 `instances = std::move(object_instances)`）。
2. **方向标识**：报出串前缀 `（Request）` / `（Response）`，顺序固定 Request 先、Response 后（来源 = `ADR-X.22` SU 的 `report_format`）。
3. **测试改写（重新武装哨兵）**：`DC-B9` 断言 `RsC`/`RsD` **必须出现** + `检测到环` 恰 2 次 + 两方向标识各 1 次；注释写「PPR-18 已满足（`ADR-X.22` 2026-12-09 SU，`criterion=PPR-18`），原 tripwire 已消费」。
4. **零回归**：单桶单环用例行为不变。

## Acceptance

- [ ] **AC-1（⭐ 决定性，计数 + 两桶）**：`DC-B9` 形态（req 2-环 `RqA↔RqB` + resp 2-环 `RsC↔RsD`，互不相交）⇒ stderr 中 `检测到环` **恰 2 次**；每条消息的路径首尾同节点（`X -> … -> X`）；req 环与 resp 环**都在**（以 `->` 分段匹配节点名，⛔ 不用子串匹配 —— 防 `RqA` 命中 `RqA2`）；⛔ 不假设环长（同一桶 3-环 + 2-环时 witness 由 DFS 起点决定）。旧实现只 1 次 ⇒ 必红。
- [ ] **AC-2（方向标识；顺序为附带断言）**：双环时 stderr 含 `（Request）` 与 `（Response）` 各 1 次；**附带**断言 `Request` 在 `Response` 之前（来源 = `ADR-X.22` SU `report_format`，**非** spec 行为契约；顺序判定只在同进程同步打印下成立）。⛔ 不把顺序写成独立硬契约以免误伤「先收集再统一打印」的重构。
- [ ] **AC-3（单桶正向）**：仅 req 有环 ⇒ 只报 `（Request）`（`（Response）` 不出现）；仅 resp 有环 ⇒ 只报 `（Response）`。
- [ ] **AC-4（同桶多环 ⇒ 至多一个 witness）**：新增 4 实例同桶双环拓扑（`RqA↔RqB` + `RqC↔RqD`，均 Request）⇒ `检测到环（Request）` **恰 1 次**（⛔ 不枚举全部）；若实现改为「枚举全部环」⇒ 本 AC 必红。
- [ ] **AC-5（失败契约 + 实例表语义）**：① 无双写 `[ModuleFactory] [ModuleFactory]`；② 双环时前缀计数 **== 2**、单环 **== 1**；③ `connection_failed` 置位、`instantiateAll` 返回 false；④ **失败后实例表与旧实现一致（未提交）** —— `instances` 不被 `std::move` 提交。
- [ ] **AC-6（零回归）**：`[tlm_unit]` 全组 failures=0；`DC-AC1-assembly` / `DC-AC4` / `DC-AC13` 等既有单环用例仍绿。
- [ ] **AC-7（tripwire 重新武装，可 grep）**：`DC-B9` 断言 `RsC`/`RsD` 为**必须出现**、`检测到环` 恰 2、两标识各 1；注释含 `PPR-18` + `2026-12-09` + `SU` 溯源；不再含「现状锁定 / tripwire」作为当前状态。

## Capabilities

**新获得**：PPR-18 契约满足（两方向子图各一环 ⇒ 分别报出）；诊断信息完整；`ADR-X.22` 向 Accepted 推进一项。

**明确不获得**：不枚举同方向全部环；不跨环去重；不改 `detect_cycle` 签名/语义；不改判据文本；不改 `fail_hard` 语义。

## Impact

**受影响面**：`src/core/module_factory.cc`（两桶报出块）· `test/test_tlm_unit_directional_cycle.cc`（`DC-B9` 断言 + 注释）。**无 spec delta**。

**边界（design 需登记）**：① 共享节点的 req/resp 双环（非「互不相交」）也应报两条（`node_id` 跨桶共享）；② 自环 × 2（`A.req_out→A.req_in` + `A.resp_out→A.resp_in`）⇒ 两条 `A -> A`；③ 同一桶 3-环 + 2-环 ⇒ witness 可能不是最短环，AC 不假设环长。

**回滚**：单块 + 单测试 ⇒ 可独立 revert；revert 后回到「首环即报」（PPR-18 重新未满足）。

**风险**：

| # | 风险 | 缓解 |
|:--:|---|---|
| R1 | 改成「枚举全部环」⇒ 范围膨胀 | Out Scope 点名 `detect_cycle`；AC-4 反向锁 |
| R2 | 双前缀 `[ModuleFactory]` | AC-5（按行计数 == 2 / == 1） |
| R3 | 改成末尾 `return` ⇒ 失败仍提交实例表 | AC-5④ + What Changes 1 钉死块内 `return false` |
| R4 | 误伤单桶单环既有用例 | AC-6 |
| R5 | tripwire 被吞 ⇒ 失去回归价值 | AC-7（重新武装：计数 + 必须出现） |

## metis 结论

> metis 1 轮（2026-12-09）· 覆盖：`cpptlm-tlm-unit-ppr18-two-bucket-cycle-report`（与 D-7 同轮，逐份处置）。

| # | Finding | 处置 |
|:--:|---|---|
| N1 | 真实目标是 `ADR-X.22` 转 Accepted，PPR-18 只是 V22 一格 | **采纳**：Why 补「V22 判据集之一 + 转 Accepted 条件（`ADR-X.22:309`）」 |
| N2 | `DC-B9` tripwire 是**故意**的（迫使重新裁定），改成一行断言会丢溯源 | **采纳**：What Changes 3 + AC-7 改为「重新武装哨兵」（计数 + 必须出现 + SU 溯源） |
| N3 | 「两桶都检查后统一返回失败（或交给末尾 return）」两者**不等价** | **采纳（P0）**：钉死块内 `bool cycle_found` + 循环后 `return false`；AC-5④ 断言实例表未提交 |
| N4 | AC-4「每桶至多一个 witness」是描述现状、且断言写成「不要求两环都在」= 无断言 | **采纳**：AC-4 改为「同桶双环拓扑 + `检测到环（Request）` 恰 1 次」可判形态 |
| N5 | 「方向标识 + 顺序」来自 ADR `report_format`，不是 spec 契约；单列顺序 AC 会阻碍重构 | **部分采纳**：保留两标识断言；顺序降为**附带断言**并注明来源 |
| N6 | `detect_cycle` 改「返回全部环」是典型 scope creep，Out Scope 未点名 | **采纳**：Out Scope 明令不改 `detect_cycle` 签名/语义 |
| N7 | AC-5「只有一个 `[ModuleFactory]` 前缀」在双环下必红（`fail_hard` 调两次） | **采纳（P0）**：改为「无双写 + 按行计数 == 2 / == 1」 |
| N8 | AC-1 只查 4 个名字出现 ⇒ 打成 3 条或重复报仍绿 | **采纳**：AC-1 加「`检测到环` 恰 2 次 + 路径首尾同名 + `->` 分段匹配」 |
| N9 | 单环「只报一次」无哨兵 | **采纳**：AC-5 计数（单环 == 1） |
| N10 | 边界：共享节点双环 / 自环×2 / 同桶 3+2 环 / 名称互为前缀 | **采纳**：Impact「边界」登记 + AC-1 分段匹配 |
| N11 | stderr 顺序断言依赖同 fd 同步写 | **采纳**：AC-2 注明成立条件 |
