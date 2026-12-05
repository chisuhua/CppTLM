# Tasks — cpptlm-tlm-unit-core-consolidation

> 纪律：每个 M 阶段一个 commit；每阶段先跑该 stage 的判据再前进。
> 基线（派生自本次审查）：`[tlm_unit][poc]` 22 cases / 174 assertions；`[tlm_unit]` 92 cases / 968 assertions；
> `[tlm_unit][packet-plane]` 25 cases / 72 assertions；`--list-types` 行数现取（⛔ 不固化）。

## M1 · 外部 Packet 端口唯一化

- [ ] **T1.1** core 端口补齐 PoC 所需能力：`TlmUnitPacketPortInitiator/Target` 暴露
  `hasRequest/Response` + `drainRequest/Response`（已存在）；PoC 单元改在 `on_tick()` drain。
- [ ] **T1.2** 删除 `include/poc/poc_ports.hh` 的 `PacketInPort` / `PacketOutPort`；
  `PocTlmUnit` 的 `ext_*` 成员改为 core 端口；`PocTopology::build_*` 的接线改绑 core 端口。
- [ ] **T1.3** 判据：AC-1 / AC-2 / AC-3；`grep -rn "poc::PacketInPort\|poc::PacketOutPort" include test src` == 0。

## M2 · 所有权守卫下沉

- [ ] **T2.1** 新 `include/core/tlm_unit_packet_guard.hh`：`tlm_unit::PacketReleaseGuard`
  （原 `poc::PacketReleaseGuard` 迁入；含不可拷贝）。
- [ ] **T2.2** PoC 引用改为 `tlm_unit::PacketReleaseGuard`；`poc` 内不保留同义类。
- [ ] **T2.3** 判据：AC-3（含 `grep -rn "catch" -A2 include/poc/*.hh | grep release` == 0）。

## M3 · 壳↔叶端口下沉

- [ ] **T3.1** 新 `include/core/tlm_unit_shell_port.hh`：`tlm_unit::ShellInletPort<BundleT>`
  （= 现 `poc::ShellInPort`：`adapter->process(pkt)` 后释放；保留「内部释放」注释）。
- [ ] **T3.2** PoC 的 `ShellInPort` 改为继承/别名；`ObservingTargetPort` 的观测钩子留在 poc（测试专用）。
- [ ] **T3.3** 判据：AC-2 / AC-7。

## M4 · 边界校验单一入口 + ingress 恢复

- [ ] **T4.1** 端口类删除 payload / `get_txn_block` / 方向校验，仅保留投递与所有权。
- [ ] **T4.2** 入向解码统一走 `decode_external_*`；模式由 `TlmUnit::inboundMode()` 提供；
  PoC/测试子类显式传 mode。
- [ ] **T4.3** 非事务类型包措辞统一（复用 codec 的 `require_direction`）。
- [ ] **T4.4** 新增用例：`ingress` 缺 handle ⇒ 自动分配通过；`strict` ⇒ 抛（POR-03）。
- [ ] **T4.5** 判据：AC-4；`grep -c "get_txn_block\|validate_block" include/core/tlm_unit_packet_port.hh` == 0。

## M5 · payload_type 注册校验

- [ ] **T5.1** `payload_type_registry` 增加 `contains(type_id)`（或复用 `lookup` 反查）。
- [ ] **T5.2** 边界入口（`decode_external_*` / `encode_external_*`）校验 `type_id` 已注册。
- [ ] **T5.3** 新增正反用例（POR-05 / POR-06）。
- [ ] **T5.4** 判据：AC-5。

## M6 · 小债清理

- [ ] **T6.1** `TlmUnit::tick()` → `SimModule::tick(); on_tick();`（断言 `on_tick` 恰一次）。
- [ ] **T6.2** `txn_block.hh` 的 `narrow8/narrow16` 改抛 `TlmUnitBoundaryError`。
- [ ] **T6.3** `encode_external_response` 缺 payload 改 fail-loud。
- [ ] **T6.4** `TlmUnit` 的 4 个测试探针 virtual 移入 `#ifdef CPPTLM_TESTING`。
- [ ] **T6.5** 判据：AC-6。

## 收口

- [ ] **T7.1** 全量回归：`[tlm_unit]` / `[simmodule]` / `[tlm_unit][poc]` / `[tlm_unit][packet-plane]`；
  5 份具名配置 `rc=0`；`--list-types` 行数与改动前快照一致（现取，⛔ 不固化）。
- [ ] **T7.2** `build-asan`（Debug + `-DUSE_ASAN=ON`）跑 `[tlm_unit][poc]` + `[packet-plane]`：
  0 条 `heap-use-after-free` / `double-free` / `buffer-overflow`（LSan 的 pool 留存另记）。
- [ ] **T7.3** 文档：`include/core/AGENTS.md` 补端口所有权 + core/poc 边界；
  `ADR-X.21` 追加 `## Status Update`（D2 payload_type 落地）。
- [ ] **T7.4** critic（架构面，≤2 轮）+ verifier（逐 AC 取证）⇒ `.rddf/reviews/cpptlm-tlm-unit-core-consolidation-verify.md`。
- [ ] **T7.5** 归档（`openspec archive`）。
