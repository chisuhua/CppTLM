# 审稿报告 — `ADR-X.20-tlm-unit-transaction-kernel.md`

- **ADR**: `docs/adr/ADR-X.20-tlm-unit-transaction-kernel.md`
- **Status 转换**: `Draft` → **`Proposed`**（critic 后）
- **日期**: 2026-12-01 ~ 2026-12-02
- **审查者**: oracle（咨询 1 + 评审 1 + 闭合 1）→ critic（1 轮）
- **产物归属**: architect 收口时从审稿输出誊写（审查者只读）

---

## 〇 · 意图检查点处置

| 项 | 处置 |
|---|---|
| 意图陈述 | 用户明确 7 项决定：ADR+PoC / `TlmUnit : SimModule` / 拆分依赖单元内部 / 分片模块间 / `ProtocolDataExt` 由我决定 / 取代 BlueModule / 放开冻结可重构 |
| 是否存在 ≥2 种合理解读 | 分片「模块间 vs 连接单元」由 oracle 咨询裁决；其余由用户给定 |
| 是否调用 `question` | 否（用户已给 7 项决定） |
| 是否先行调 metis | 否（歧义已由 oracle 咨询覆盖） |
| 范围边界 | PoC = Packet-only 边界 + 容器统一；拆分/聚合/时间后置 Phase 2 |

---

## 一 · oracle 咨询（设计取舍）

**核心结论（采纳）**：
1. **ChStream 边界双向丢元数据**（`stream_adapter.hh:136-162` / `chstream_port.hh:67-73`）⇒ 事务层不能建在「payload extension 作跨边界真源」上。
2. `TlmUnit : SimModule` **不能**同时继承 `ChStreamModuleBase`（非虚菱形）；叶子 = `SimModule` 壳。
3. `ProtocolDataExt` 不用 `std::vector`、不用每 Bundle 模板 extension；用极小元数据头 + 复用 `payload->data`。
4. 分片三职责：记账（框架账本）/ 机械拆分（`TxnBoundary : TlmUnit`）/ 语义拆分（叶子内部）；不做无状态连接基类。
5. 时间：先修 Event 泄漏 + 稳定身份 tiebreak + 装配树内单钟；相位循环列为开放项。
6. 冻结实况：实际只守 `pcie_endpoint_ip.hh` + `cpptlm_emulator.h`；另 3 条路径是失效旧路径。

**弃用的替代方案**：payload-extension 事务层（A）、无状态连接基类、每 Bundle 模板 extension、`std::vector` 载荷、复活 `TLMModule` 钩子/`FragmentBuffer`。

---

## 二 · oracle 评审（第 1 轮）—— **REJECT**

6 条高影响 + 中/低意见，全部处置：

| # | finding | 处置 |
|:--:|---|---|
| O1 | D4 `type_id` 注册表用 `inline` 函数内 static，跨 DSO 与 `typeid` 同病，自相矛盾 | ✅ 改为单一定义单元 `type_registry.cc` + 显式 `register_type`；跨 DSO 唯一需共享库/导出，PoC 不支持；V-12 相应降级 |
| O2 | D2/D4 载荷机制不一致：`ProtoMetaExt` 在 ChStream 边界蒸发 | ✅ D2 拆成「外部 Packet 跳 = `ProtoMetaExt`」「壳内→ChStream 叶子 = Bundle 字段」；V-3 拆 V-3a/V-3b |
| O3 | V-6 与 tiebreak 不匹配（插入序随 JSON 变） | ✅ 排序键改 `(fire_time, phase_rank, stable_id, seq)`；R5 规定匿名 Event 不得参与同组竞争 |
| O4 | R0/V-7 全进程单钟与 DGpuBoard 每卡独立 EQ 冲突 | ✅ 限定「同一 `ModuleFactory` 装配树内」；引用码 `dgpu_board_shell.cc:26` |
| O5 | D7 混淆 CEP manifest 与 Catch2 守卫两条通道 | ✅ D7 重写两条通道；`--update --authorized-by` 对 PCIe 头不适用 |
| O6 | 未给 `ADR-X.8`/`ADR-X.19` 追加 Status Update | ✅ 两份均已追加（2026-12-01） |
| M1 | D1「`tick() final` 冲突」是假前提 | ✅ 改为「非 final 给 `TlmUnit` 自身子类逃生门；`PcieEndpointIP` 仍派生 `SimModule`」 |
| M2 | `TxnBoundary` 禁域状态无 Verification | ✅ V-11（具体 grep 命令） |
| M3 | 「取代 BlueModule」非超集 | ✅ D8 增 R1-R7 映射表；R7 显式 backlog |
| L1 | `payload_resize` 表述过度 | ✅ 修正为「非增长不动作；增长时清空重分配」 |
| L2 | Packet 端口 JSON 装配未定 | ✅ 架构文档 §8 开放项 |

---

## 三 · oracle 闭合复审 —— **APPROVE（9/9）**

9 条 finding 决策主体全部 PASS。随后清理其列出的 12 处口径残留（N-1~N-12）：
- N-1 V-1~V-10 → V-1~V-12；N-2 四层图补 `stable_id`；N-3 §1/§2「唯一全局时钟」收窄为「装配树内」；N-4 删除「超集」表述；N-5 措辞；N-6 V-12 降级为「同一链接单元内唯一」；N-7 冻结测试行号补 `:114-142`；N-8 删除「tick final 与现有覆写冲突」假前提；N-9 V-11 落具体命令；N-10 R5 匿名 Event 规则；N-11 R0 引码；N-12 `01 §4.3.2` 独立成节。

---

## 四 · critic 审查（profile: arch）—— **REJECT**

`mergeable: no` · `scope_exceeded: false`

### BLOCKER（1 条）

| # | BLOCKER | 处置 |
|:--:|---|---|
| B1 | D7 放开的 `pcie_display_device.hh` / `pcie_bundles_tlm.hh` **属已签批 `ADR-DGPU-08` §2.4 / Inv-3 的 4 头冻结集**；ADR-X.20 未给 ADR-DGPU-08 追加 SU，属「与已签批 ADR 冲突且未走修订流程」 | ✅ **已修**：D7 收窄为**只放开 `pcie_endpoint_ip.hh`**（不在 DGPU-08 4 头集内）；display/bundles 保持冻结，其放开登记为**独立治理决策**（需 ADR-DGPU-08 SU）。V-10、15 §7/§8 同步。 |

### SHOULD_FIX（4 条）—— 处置

| # | 建议 | 处置 |
|:--:|---|---|
| S1 | V-6 排序键无法覆盖「同单元多事件」ties | ✅ R2 增 `intra_id`（单元内确定性序号）；同一完整 key 两事件 ⇒ fail-loud；V-6 同步 |
| S2 | `ProtoMetaExt` 容量失败模式缺失（type_id >255 / len >65535） | ✅ D4 增容量边界 fail-loud；新增 V-13 |
| S3 | 未引用 `ADR-X.15`（SimModule exposed-port） | ✅ 关联章新增「复用（不受影响）」 |
| S4 | D7 与事务内核耦合弱，属独立治理决策 | ✅ D7 明确 display/bundles 放开属独立治理；本 ADR 只动 `pcie_endpoint_ip.hh` |

### NITS（3 条）—— 处置

| # | 建议 | 处置 |
|:--:|---|---|
| N1 | Metadata 仍写「待 oracle → critic 双审」 | ✅ 改为「oracle 闭环 APPROVE；critic BLOCKER 已修订，待复审」；审稿报告指针已填 |
| N2 | 15 §9 方向写反 | ✅ 改为「本文件所替代的当前实现」 |
| N3 | D2/V-3a「装配期或首个响应」不可判 | ✅ 收窄为「首个响应（装配期仅校验类型注册）」 |

---

## 五 · 收口结论

### critic 复审 —— **APPROVE_WITH_CONDITIONS**（`mergeable: yes` · 0 BLOCKER · `scope_exceeded: true`）

| 项 | 结论 |
|---|---|
| B1 | **PASS** —— D7 已收窄为只放开 `pcie_endpoint_ip.hh`；`ADR-DGPU-08` §2.4 的 4 头冻结集（含 display/bundles）保持不动。 |
| S1 | **PASS** —— 排序键含 `intra_id`；同一完整 key 两事件 fail-loud。 |
| S2 | **PASS** —— 容量边界 fail-loud + V-13。 |
| S3 | **PASS** —— 关联章引用 `ADR-X.15`（复用不受影响）。 |
| S4 | **PASS** —— display/bundles 放开登记为独立治理。 |
| N1/N2 | **PASS** —— Metadata / 15 §9 已改。 |
| N3 | **PARTIAL → 已修** —— `15 §5.1` 由「装配期或首个响应」改为「首个响应（装配期仅校验类型注册）」。 |

**复审后的 NITS 处置**：
- D7 ① 已点明「改 3 条 bogus 路径」；`pcie_endpoint_ip.hh` 路径本身已正确。
- `intra_id` 粒度为「同端口同拍多事件」补了规则（含单元内确定性事件序；无法定义则禁止多事件；P4 前定死）。
- 审稿报告重复标题/占位已清理（本文件）。
- `ADR-DGPU-08:116` 的 `pcie_bundles_tlm.hh` 路径漂移属**既有问题**（`scope_exceeded`），只登记、不返工本 change。

### ADR 完成标志（5 条）

1. 四要素齐（Metadata / ≥3 行选项对比 / 独立后果章 / 前瞻 Verification）—— ✅
2. oracle + critic 双审完成，BLOCKER 闭合并经 1 次复审 —— ✅
3. Status `Draft` → **`Proposed`** —— ✅
4. 关联 change 已登记（`backlog: cpptlm-tlm-unit-kernel`）—— ✅（立项后回填 AC）
5. 审稿报告落 `.rddf/reviews/ADR-X.20.md` + 元数据指针 —— ✅

### 遗留（交后续阶段，不阻塞本 ADR）

- `pcie_display_device.hh` / `pcie_bundles_tlm.hh` 的放开：需 `ADR-DGPU-08` Status Update 收窄 §2.4（独立治理）。
- BlueModule R7（实例级端口数）：backlog。
- Packet 端口 JSON 装配、相位循环：架构文档 §8 开放项。
- 实施（PoC）：待 planner 立项 → builder。

