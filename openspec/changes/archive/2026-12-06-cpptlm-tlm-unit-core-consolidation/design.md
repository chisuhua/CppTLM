# Design — cpptlm-tlm-unit-core-consolidation

## 1. 现状诊断（2026-12-05 审查取证）

| 面 | 现状 | 证据 |
|---|---|---|
| 外部 Packet 端口 | 两套实现：`cpptlm::TlmUnitPacketPort*`（队列 + drain）与 `poc::PacketInPort/PacketOutPort`（回调 + 透传） | `include/core/tlm_unit_packet_port.hh`、`include/poc/poc_ports.hh:30-76` |
| 所有权 | 5 种约定并存；PoC 异常路径二次释放（已 A1 临修） | `poc_unit.hh`（修复前 catch-release）、`chstream_port.hh:72`、`stream_adapter.hh:160-174` |
| 边界校验 | 三层深度：poc 端口（无）/ core 端口（payload+handle）/ codec（payload+方向+`validate_block`+账本） | `tlm_unit_packet_port.hh:97-107` vs `tlm_unit_codec.hh:116-163` |
| ingress | `TlmUnit::inboundMode()` 无生产消费点；端口恒 strict ⇒ 不可达 | `tlm_unit.hh:53`、`tlm_unit_packet_port.hh:126` |
| payload_type | 仅文档/ADR 声称校验；注册表只有 PoC 注册 | `payload_type_registry.hh`、`poc_units.hh:33` |
| 小债 | tick 复制、narrow 异常类型、response 静默 return、测试探针入生产 | `tlm_unit.hh:30-35`、`txn_block.hh:120-132`、`tlm_unit_codec.hh:464-468`、`tlm_unit.hh:49-53` |

## 2. 决策

### D1 — PoC 端口迁移到 core 端口（不反向）

- **选 A**：PoC 删除自有 Packet 端口，改用 `TlmUnitPacketPort*`；PoC 单元在 `on_tick()` 中 `drainRequest()/drainResponse()`。
- **不选 B**（core 端口改成回调模型）：会改变已归档 change 的交付语义（`TlmUnitPacketPort` 的队列 + 消费契约已有 25 条判据），
  且回调模型在同步 `send` 内重入，正是 PoC 二次释放的温床。
- **不选 C**（保留两套 + 文档登记）：本次 bug 已证明「双实现 + 双约定」的代价高于迁移成本。

### D2 — 所有权唯一契约

- 入向：接收方拥有并用 `tlm_unit::PacketReleaseGuard` 释放（下沉到 core）。
- 出向：`send()` 一经调用即**消费原包**（成功 / 校验失败 / 发送失败三路径一致）；未投递（`pair == nullptr`）由发送方释放。
- ⛔ 任何调用方**不得**在 `catch` 中释放已进入 `send` 的包（A1 的根因）。判据：`grep catch+release` == 0。

### D3 — 边界校验单一入口

- 端口只做「投递（入队/回调） + 所有权」。
- 方向 / payload / `validate_block` / 账本 / `payload_type` 全部在 codec：
  - 入向：`decode_external_request(pkt, mode, unit_name, tracker)` / `decode_external_response(...)`；
  - 出向：`encode_external_*`。
- `mode` 由单元 `inboundMode()` 提供（默认 strict）。⇒ ingress 恢复可达。

### D4 — `payload_type` 注册校验

- 边界入口校验 `TxnBlock.type_id ∈ payload_type_registry`（`lookup(id)` / `contains(id)`）。
- 未注册 ⇒ `TlmUnitBoundaryError`（消息含 unit 名 + type_id）。
- 现有 PoC 注册的 `poc.tlm_unit.payload` 不受影响；生产类型必须显式注册（登记进 capability spec）。

### D5 — 小债清理（不扩大范围）

| 项 | 修法 |
|---|---|
| `TlmUnit::tick` | `SimModule::tick(); on_tick();`（保持子模块 tick 语义） |
| `narrow8/16` | 改抛 `TlmUnitBoundaryError`（与全链一致） |
| `encode_external_response` 缺 payload | 改 fail-loud（与 request 版一致） |
| 4 个测试探针 virtual | 移入 `#ifdef CPPTLM_TESTING`（`attachChStreamLeaf` 同款） |

## 3. 迁移阶段（「逐步把 poc 内容移入 include/core」）

| 阶段 | 内容 | 完成判据 |
|:--:|---|---|
| M1 | core 端口补齐 PoC 所需能力（drain/观测）+ PoC 改用它；删除 `poc::Packet*Port` | AC-1 / AC-2 / AC-3 |
| M2 | `PacketReleaseGuard` 下沉 `include/core/tlm_unit_packet_guard.hh` | AC-3 |
| M3 | `ShellInletPort<BundleT>` 下沉 `include/core/tlm_unit_shell_port.hh` + `poc::ShellOutletPort:ChStreamInitiatorPort`；PoC `ShellInPort` 用**别名**（⛔ 不继承） | AC-2 / AC-7 |
| ~~M4~~ | ~~端口去校验、codec 单入口、ingress 恢复~~ | **→ 后续独立 change**（需 `tlm-unit-packet-plane ## MODIFIED` + `ADR-X.21` SU） |
| ~~M5~~ | ~~payload_type 注册校验~~ | **→ 后续独立 change**（属边界校验） |
| ~~M6~~ | ~~小债清理~~ | **→ 后续独立 change**（tick 复用 / narrow 异常 / response fail-loud / 测试探针） |

⚠️ **不做整目录搬迁**：`PocTopology` / 三形态叶子 / 变异 setter 是夹具，按 `ADR-X.22 D6` 留在 `include/poc/`，
且新生产类型名**不得含 `poc` 子串**。本 change 的「移入 core」= **可复用件**下沉，不是把夹具改名。

## 4. 风险与回滚

- R1：PoC 改队列模型后 tick 时序变化 ⇒ 用 22 个既有用例 + `poc_s15`（≤12 拍闭环）与 `poc_s19`（多入向检测）护栏；动手前实测基线拍数再重设 `kWatchdogTicks`/`tick(N)`。
- ~~R2 / R3~~：~~`payload_type` 强制 / `ingress` 恢复~~ —— 属 M4/M5，**已移出本 change**，其风险与回滚由后续独立 change 管理。
- 回滚：**M2/M3 可独立 revert（纯加法）**；**M1 不独立 revert**（依赖 M3 的 `ShellOutletPort`；revert M1 需连 M3 一起，或先做临时 outlet 桩）。详见 §6 回滚表。

## 5. 与后继 change 的边界

- `cpptlm-tlm-unit-json-assembly` 的 D2/D3b/D5（`on_assembled` / binder tag / `set_host`）**不在本 change**；
  但本 change 完成后，`TlmUnitPacketPort` 契约与所有权稳定，json-assembly 不再需要处理端口双实现。
- kernel 的 `ShellOutstanding` 拆分与 tracker 全局态本 change 不碰。

## 6. M1 启动发现（2026-12-05，经 metis+oracle+critic 三审修订 v2）

> ⚠️ **v1 的错误已在本节订正**：① `TlmUnitPacketPortTarget` **没有** `hasResponse/drainResponse`（只在 Initiator，`tlm_unit_packet_port.hh:85-93`）⇒ 入向统一 `drainRequest`；② 壳→叶出向**不能**用 core `TlmUnitPacketPortInitiator`（ChStream 包无 `TxnBlockExt` ⇒ `validate_outbound` 必抛）；③ 改为 **M2→M3→M1 三 commit**（非同一 commit）；④ 同步→队列改「后果」非「义务」。

| 端口 | 现类型 | 平面 | 改成 |
|---|---|---|---|
| `ext_req_in_` / `ext_req_in2_` / `ext_resp_in_` | `PacketInPort`（回调） | 外部 Packet | `TlmUnitPacketPortTarget`（`on_tick` 内 **按 `pkt->type` 分派** `hasRequest()/drainRequest()`——Target 只此两方法） |
| `ext_req_out_` / `ext_resp_out_` | `PacketOutPort` | 外部 Packet | `TlmUnitPacketPortInitiator`（`send` 恒消费原包+clone ⇒ 删 A1 `!ok` 释放，但保留端口名） |
| `shell_req_out_port_` / `shell_resp_out_port_` | `PacketOutPort`（Master） | 壳→叶 ChStream | `poc::ShellOutletPort : cpptlm::ChStreamInitiatorPort`（⛔ 非 core Initiator；覆写 `recvResp` 释放+计数、`getCurrentCycle` null 守卫） |
| `shell_req_in_port_` / `shell_resp_in_port_` | `ShellInPort<BundleT>` | 壳↔叶 ChStream | `using ShellInPort = tlm_unit::ShellInletPort<B>;`（**别名**，不删/不继承造第二类） |

**M2→M3→M1 顺序的理由（替代 v1 的「必须同批/同一 commit」）**：M2（guard 下沉）、M3（`ShellInletPort` + `ShellOutletPort` + 别名）都是**行为中性、可独立编译/revert**；M1 依赖 M3 提供的 `ShellOutletPort` 类型 ⇒ M1 排最后、**且 M1 不独立 revert**。⛔ 「M1+M2+M3 必须同批」是**伪必要性**（outlet 类型一定，M1 即可独立编译）。

**回滚表（替代 v1「M1~M3 可单独回滚」——该表述在 3-commit 下不成立）**：

| 提交 | 独立 revert | 备注 |
|---|:--:|---|
| M2 | ✅ | 纯加法 |
| M3 | ✅ | 纯加法；`ShellInPort` 别名保住 X.22:72 引用解析 |
| M1 | ❌ | 依赖 M3 的 `ShellOutletPort`；M1 revert 需**连同** M3（或先做临时 outlet 桩） |

**同步→队列的影响定性（oracle 裁定 1）**：改的是「后果描述」不是「义务」。环检测义务（per-layer）已由 `module_factory.cc:1940-1995` + main spec PPR-13/14 落地；`SimplePort::send→recv` 投递仍同步（`simple_port.hh:57-63`）⇒ `ADR-X.21` D4「同步投递」口径不变。被改的是 `ADR-X.18` F-11/B-1/R2 的后果（栈溢出→队列增长/livelock）⇒ **M1 收口追加 X.18 + X.21 双 SU**（分述 per-layer/cross-layer；cross-layer 属 X.22 D7 范围外、生产壳无 watchdog 会 silent）。

**A1 镜像 + 保端口名**：core `send` 恒消费原包、永不返 false ⇒ 删 `if (!ok) release`；但 `poc_s12:574-575` 要求消息含 `poc.a`+`req_out` ⇒ catch 重抛时拼 `端口=<name>`（catch 内无 release）。

**drain 时序（oracle 裁定 4 + 用户时序分析）**：外部 Packet 平面由组合（`send→recv` 直调）改**注册**（入队 + tick drain）。drain 放 **`tick()` 开头**、drain-all、端口序 `[req_in,req_in2,resp_in]`：正向（A→M→C，拓扑序对齐）同迭代不增拍；反向（C→M→A）+2 拍。**动手前实测基线拍数**再重设 `kWatchdogTicks`/`tick(N)`。⛔ 备选「Target.recvReq 内同步调 handler」复活 A1 双释放根因。

**owner / unit_name（oracle 裁定 1 附）**：core 端口构造必须传 `owner=this`（环检测 `getOwner()!=nullptr` 需要，否则 JSON 装配静默漏检环）；`unit_name` 构造期冻结 ⇒ 嵌套丢父链（列为待裁决项）。

**POR-04 契约矛盾（critic BLOCKER-2，详见 handoff §6）**：codec `decode_external_*` payload-first（`tlm_unit_codec.hh:119-122,149-151`）+ credit 包天然无 payload（`packet.hh:245`）⇒ 「非事务类型包」措辞不可达，与 `ADR-X.18:55-56`（payload-first 顺序）↔ V-18 自相矛盾。**修法=类型优先**，归 **M4 独立 change**（不在 M1）；`ADR-X.18` D2 顺序句须 architect SU 更正。⚠️ **本 change 的 delta 无 POR-04**（已收敛为仅 `tlm-unit-port-ownership-single-source`）。


