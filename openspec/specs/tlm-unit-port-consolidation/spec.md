# tlm-unit-port-consolidation Specification

## Purpose
定义 `TlmUnit` **外部 Packet 平面**的**所有权单一真源**契约：入向原包由接收方用统一 RAII 守卫释放（所有权在**入队成功时**转移 —— 端口 `recvReq` 抛异常则该包未被接管）；出向 `send()` **恒消费**原包（成功 / 校验失败 / 投递失败全部路径）⇒ 调用方永不释放；并禁止出现第二套**外部 Packet 平面**端口实现（测试夹具亦不得自建）。本能力把「端口类型 / 所有权语义 / 释放载体」三件事收敛到 `include/core/` 的单一实现，使生产代码与测试夹具共用同一契约。

**上游决策**：`docs/adr/ADR-X.21-tlm-unit-packet-plane-contract.md`（Accepted · D5 所有权 / D4 时序口径；2026-12-06 `## Status Update` 登记「注册投递 ⇒ 所有权转移时点」细化）+ `docs/adr/ADR-X.18-tlm-unit-forward-direction-contract.md`（Accepted · 2026-12-06 `## Status Update` 登记「注册投递 ⇒ 成环为队列增长 / livelock」，**后果改写、义务不变**）。
**实施形态**：`openspec/changes/archive/2026-12-06-cpptlm-tlm-unit-core-consolidation/{design.md,tasks.md}`（M1~M3）；M4 边界单入口（`cpptlm-tlm-unit-m4-boundary-single-entry`，2026-12-16 归档）与 M5 `payload_type`（`cpptlm-tlm-unit-payload-type-validation`，2026-12-08 归档）已落地；M6 小债按 2026-12-18 user 裁决 **deferral**（4 项小债显式接受，⛔ 非已实现）。

## Requirements

### Requirement: tlm-unit-port-ownership-single-source

跨 `TlmUnit` 外部 Packet 端口的所有权 SHALL 只有**一条**契约，由 `include/core/` 的端口实现承载：入向原包由接收方用统一 RAII 守卫释放（所有权在**入队成功时**转移）；出向 `send()` 一经调用即**消费原包**（成功 / 校验失败 / 投递失败含「未投递」**全部路径**）⇒ 调用方**永不**释放。⛔ SHALL NOT 存在第二套**外部 Packet 平面**端口实现（含测试夹具）。**入向端口的校验序** SHALL 以 `tlm-unit-packet-port` 的**固定顺序**为准（该 Requirement 是**唯一**枚举处）；⛔「端口层只做三项 / 不含方向·身份」类表述**作废**。

#### Scenario: POR-01 —— 异常路径不二次释放（recv 校验抛 / drain 处理抛 两路径）

- **WHEN** 入向包在**端口 `recvReq` 校验**阶段抛（校验序见 `tlm-unit-packet-port` 的固定顺序）**或**在单元 **`on_tick` drain 处理**阶段抛（方向/身份违例 `require_direction` / 业务对拍失败 / 通道违例）
- **THEN** 该入向包 SHALL 只被释放一次：
  - `recvReq` 抛 ⇒ 该包**未入队**、未被端口接管 ⇒ **直接调用 `recvReq` 的调用方仍拥有** ⇒ 由调用方释放
    （若该包是经 `send` 投递的**副本**，则原件已被 `send` 消费、副本由 `send` 内部的 catch 释放 ⇒ 调用方同样**不得**释放）
  - drain 处理抛 ⇒ 包**已入队**、所有权已转移接收方 ⇒ 由 `tlm_unit::PacketReleaseGuard` 释放
- **AND** 进程退出时 `~PacketPool` SHALL NOT 报告 `double free`（池 freelist 无重复指针）
- **AND** 入向端口 `recvReq` 抛异常时，该次 `recvReq` 的入参 SHALL NOT 被端口接管（调用方仍拥有并负责释放）
- **AND** 出向 `send()` 对原包的消费 SHALL 覆盖成功 / 校验失败 / 投递失败【含「未投递」】**全部路径**（⛔ 含 `catch` 中；⛔ 含「端口未绑定」——该副本亦由 `send` 内部释放）
- **AND** 入向端口校验序 SHALL 以 `tlm-unit-packet-port` 的**固定顺序**为准（该 Requirement 是**唯一**枚举处；本 Requirement 不复述本地枚举）；固定序 SHALL 含身份序、⛔ 不含方向序（方向违例在 codec 层 `require_direction` / drain 阶段判定）

#### Scenario: POR-02 —— 只有 core 的外部 Packet 端口实现

- **WHEN** 扫描 `include/` 与 `test/`
- **THEN** 除 `TlmUnitPacketPortInitiator` / `TlmUnitPacketPortTarget` 外 SHALL NOT 出现第二套外部 Packet 平面端口类（`class PacketInPort` / `class PacketOutPort` 定义数为 0）
- **AND** TlmUnit 的**外部 Packet 平面**端口 SHALL 是 `TlmUnitPacketPortInitiator/Target` 的实例
- **AND** 壳↔叶 **ChStream 平面**端口 SHALL 用 `ChStream*Port` / `ShellInletPort`（不在本禁令内——平面不同，见 `ADR-X.21` D3b）
- **AND** ⛔ SHALL NOT 存在第二套**外部 Packet 平面**端口实现（含测试夹具）
