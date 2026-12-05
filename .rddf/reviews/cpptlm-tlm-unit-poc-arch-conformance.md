# PoC 架构一致性审查（cpptlm-tlm-unit-poc）

> ⚠️ **审查方式降级**：独立 `critic` 子代理**不可用**（`Model unavailable: opencode/minimax-m4`）⇒ 按
> `prompts/build.md` §审查者不可用时不换模型重试、直接降级，本节为 **builder 内置自检**（≠ 独立审查）。
> 建议在有可用模型时补跑独立 critic，并以 `verifier`（T9.2，独立角色）的逐 AC 取证作第二层。
> 日期：2026-12-05 ｜ 对象：commit `1095710a` ｜ 意图：证明 PoC 概念**符合架构期望**（为 `core-consolidation` M1~M6 前置）。

## 判定口径
只审 4 条架构级问题，BLOCKER 严格限于「与已决 ADR 冲突 / PoC 概念与架构期望矛盾」。

| # | 轴 | 结论 | 证据 |
|:--:|---|:--:|---|
| F1 | 外部 Packet 端口所有权 | ✅ **符合** | `poc_ports.hh`：`PacketInPort::recvReq` 不释放（交单元）、`ShellInPort` process 后释放、`ObservingTargetPort` 先观测后释放；`poc_unit.hh` `PacketReleaseGuard`（:32-40）RAII；`send_external_*`（:337-381）无 catch-release，仅 `!ok` 释放；`on_external_*_packet`（:436-459）guard 覆盖正常+异常。→ 与 ADR-X.21 D5「入向原包由接收方释放」一致，且 A1 后与「进入 send 即接收方拥有」自洽。 |
| F2 | 边界校验职责 / `payload_type` | ⚠️ **契约空洞（已知，非 PoC 概念违规）** | `decode/encode_external_*`（`tlm_unit_codec.hh`）**不引用** `type_id`/`registry`；`payload_type_registry` 仅 `poc_units.hh:33` 注册、**无人校验** ⇒ doc15 §5.2 / doc16 G3 / ADR-X.21 D2「边界校验 payload_type」**零实现**。且边界校验分三层深度（poc 端口无 / core 端口 handle / codec payload+方向+validate_block）⇒ 口径不一致。**属 `core-consolidation` M4（边界单入口）+ M5（payload_type 强制）**，本 change 不为它负责；但**文档不得声称已强制**。 |
| F3 | ShellOutstanding 分槽 + tick + 冻结面 + 零注册 | ✅ **符合** | `tlm_unit_codec.hh:219-283` 双槽 `req_`/`rsp_` + 各自 `awaiting` 状态机，同通道第二笔抛 ⇒ ADR-X.18 D5；`cmd` 存槽不进 `TxnBlock`（D1 零扩字段）；`on_tick`（`poc_unit.hh:384-404`）驱动 leaf/idle/watchdog + `TlmUnit::on_tick` ⇒ X.20 D4 tick 驱动；P-0.4 冻结面零 diff 用例绿（`[poc_ledger]`）；PoC 类零 `REGISTER_MODULE`（`--list-types` 不含 poc）。 |
| F4 | 文档「已实施」是否过度声称 | ✅ **可接受** | doc17/真源15 的「已实施」指 PoC 拓扑例证落地（22 用例绿），未声称 `payload_type` 已强制；X.21 D2 仍为 Proposed 决策。 |

## 结论
- PoC 的**核心概念（端口所有权 F1 / 分槽-tick-冻结面-零注册 F3）符合架构期望**。
- 唯一架构缺口 **F2（边界校验深度 + payload_type 零实现）是已登记的、正由 `core-consolidation` M4/M5 修复的债务**，不是 PoC 概念的架构违规。
- ⇒ **`core-consolidation` 的开工门槛（PoC 架构一致性）在「核心概念」层面满足；F2 由该 change 自己修复**，不构成阻塞。

## 限制与建议
- 本报告是 **builder 自检**，权威性弱于独立 critic。建议：① 有模型时补跑 critic；② 以 verifier（T9.2）的逐 AC 取证补齐独立性。
- 若 architect/critic 认为 F2 必须在 PoC 阶段先修（而非归 M4/M5），需改写 `core-consolidation` 的边界——当前按「F2 归 M4/M5」判定。
