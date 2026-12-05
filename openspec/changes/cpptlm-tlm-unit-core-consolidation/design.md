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
| M3 | `ShellInletPort<BundleT>` 下沉 `include/core/tlm_unit_shell_port.hh`；PoC 继承 | AC-2 / AC-7 |
| M4 | 端口去校验、codec 单入口、ingress 恢复 | AC-4 |
| M5 | payload_type 注册校验 | AC-5 |
| M6 | 小债清理 | AC-6 |

⚠️ **不做整目录搬迁**：`PocTopology` / 三形态叶子 / 变异 setter 是夹具，按 `ADR-X.22 D6` 留在 `include/poc/`，
且新生产类型名**不得含 `poc` 子串**。本 change 的「移入 core」= **可复用件**下沉，不是把夹具改名。

## 4. 风险与回滚

- R1：PoC 改队列模型后 tick 时序变化 ⇒ 用 22 个既有用例 + `poc_s15`（≤12 拍闭环）与 `poc_s19`（多入向检测）护栏。
- R2：`payload_type` 强制后既有配置/测试的 `type_id` 注册缺失 ⇒ 先扫描全部 `replace_txn_block` 调用点（测试内自造块），补齐注册或标注测试豁免。
- R3：`ingress` 恢复后 strict 路径行为变化 ⇒ AC-4 正反双例锁定。
- 回滚：M1~M3 可单独回滚（恢复 poc 端口类，保留 core 端口）；M4/M5 回滚需保留 fail-loud 断言，避免静默退化。

## 5. 与后继 change 的边界

- `cpptlm-tlm-unit-json-assembly` 的 D2/D3b/D5（`on_assembled` / binder tag / `set_host`）**不在本 change**；
  但本 change 完成后，`TlmUnitPacketPort` 契约与所有权稳定，json-assembly 不再需要处理端口双实现。
- kernel 的 `ShellOutstanding` 拆分与 tracker 全局态本 change 不碰。

## 6. M1 启动发现（2026-12-05，细化 M1 与 M3 的耦合）

M1 启动时读 `include/poc/poc_unit.hh` 的 `ChStreamLink`（`:88-164`）+ `poc_ports.hh` 后确认：**AC-1「删除 `class PacketInPort`/`PacketOutPort`」不只覆盖 5 个外部端口，还覆盖壳↔叶的 4 个端口**，而后者是 **ChStream 平面**、不是外部 Packet 平面：

| 端口 | 现类型 | 平面 | M1 后的归属 |
|---|---|---|---|
| `ext_req_in_` / `ext_req_in2_` / `ext_resp_in_` | `PacketInPort`（回调） | 外部 Packet | → `TlmUnitPacketPortTarget`（`on_tick` 内 `hasRequest/drainRequest` 收请求、`hasResponse/drainResponse` 收响应） |
| `ext_req_out_` / `ext_resp_out_` | `PacketOutPort` | 外部 Packet | → `TlmUnitPacketPortInitiator`（`send` 恒消费原包 + clone，调用方**不再**手 release —— 注意与 A1 的 `!ok` 释放分支冲突，需删） |
| `shell_req_out_port_` / `shell_resp_out_port_` | `PacketOutPort` | **壳↔叶 ChStream**（`PortPair(shell_out, leaf_req_in_=ObservingTargetPort)`，`:114-115`） | → **M3 的 `ShellInletPort` 域**（壳→叶出向，非外部 Packet 平面） |
| `shell_req_in_port_` / `shell_resp_in_port_` | `ShellInPort<BundleT>` | 壳↔叶 ChStream | → M3 `tlm_unit::ShellInletPort<BundleT>` 下沉 |

**结论（修正 M1 的实施顺序）**：**M1 不能单独 big-bang** —— 删 `PacketIn/OutPort` 类定义会让壳↔叶 4 端口同时失去类型 ⇒ **M1 必须与 M2（`PacketReleaseGuard` 下沉）+ M3（`ShellInletPort` 下沉）作为一个连贯批次**落地，否则壳↔叶链断。⇒ 实施时按 **M1+M2+M3 同一 commit**（`poc_ports.hh` 一次性删除 `PacketInPort/PacketOutPort`，外部端口换 core、壳↔叶端口换 M3 下沉件）；M4/M5/M6 可后续独立 commit。

⚠️ 另注：core `TlmUnitPacketPort*.send` 恒消费原包（clone 副本）⇒ `send_external_*` 里 A1 的 `if (!ok) PacketPool::release(pkt)` 分支在换 core 端口后成为**死代码**，迁移时**必须删除**（否则又变成「send 已消费 + 调用方再释放」的双释放）。这条正是 A1 的镜像陷阱，M1 落地时必须同步处理。

