---
name: cpptlm-tlm-unit-reset
priority: P1
phase: phase-1
category: core-impl
type: bugfix
主题: 通用基础架构 (事务/错误/复位/拓扑/metrics) v1.2 治理完成
依赖:
  - ADR-X.25
  - cpptlm-tlm-unit-hardening
  - cpptlm-tlm-unit-e2e-scenarios
来源: "TlmUnit hardening 提案（`.rddf/improvements/cpptlm-tlm-unit-hardening.md`）C1 / I1~I3；metis 1 轮 + oracle 2 轮 + critic 2 轮 APPROVE；user 2026-12-21 裁决 D1~D8 按推荐"
生成时间: 2026-12-21
状态: "✅ **已完成并归档**（2026-12-21 归档 · AC-1~AC-5 PASS · 验收 `.rddf/reviews/cpptlm-tlm-unit-reset-verify.md`） · 原记录：✅ **已批准**（2026-12-21 user 裁决 D1~D8 按推荐；审查链 APPROVE；拆分规格 `.rddf/roadmap/tlm-unit-hardening-change-split.md`）"
roadmap_ref:
  project_id: 通用基础架构 (事务/错误/复位/拓扑/metrics) v1.2 治理完成
  phase: phase-1
---

# cpptlm-tlm-unit-reset

**主题**: 通用基础架构 (事务/错误/复位/拓扑/metrics) v1.2 治理完成

## 架构依据

- 真源：`docs/architecture/20-tlm-unit-design-container-infrastructure.md` §4.2（四角色账本互斥）/ §4.4（reset 排空与迟到响应）/ §3；`docs/adr/ADR-X.25-tlm-unit-general-infrastructure.md`（D25-3 / F-10）。
- 母提案：`.rddf/improvements/cpptlm-tlm-unit-hardening.md`（I1~I3 · AC-1~AC-3；D1~D8 已裁决）；拆分规格：`.rddf/roadmap/tlm-unit-hardening-change-split.md`。
- 既有冲突面（须在 C1 同批同步，D7/D8）：`include/core/AGENTS.md:60-61`（P5「壳不单独写 `do_reset`」）、`openspec/specs/tlm-unit-assembly-surface/spec.md:351,353`（LEAF-SHELL-08「不补 do_reset / codec 零 diff」）、`docs/architecture/19-tlm-unit-leaf-shell-pilot-design.md:158`。

## 范围

**In Scope**（I1 · I2 · I3）：

- **I2**：`TlmUnitPacketPort{Initiator,Target}::clearPending()` + 端口析构调用；`PortManager::forEachMirroredPort` 只读 visitor；`TlmUnit::do_reset` 遍历镜像的 TlmUnit Packet 端口统一 `clearPending()` 后再 `clearLocalTxns()`；`cleanupRootSubtree` 递归化（带深度上限）；新增 `cleanupRootLocalTxns()`（仅根所有者角色 2 用）；`port_manager.hh` 寿命注释澄清（不改行为）；doc20 §4.4 措辞对齐。
- **I1**：`TlmUnitPacketShell::do_reset`（壳私有成员 `self_allocated_`（仅 `inboundMode()==ingress && raw.handle==0` 置位）与 `aborted_handle_`（`do_reset` 记被中止 handle）；role 1 才 `cleanupRootSubtree`，role 4 只清本地槽不删全局账本；不调 `complete_transaction`/不建墓碑；`outstanding_.reset()`（清 `last_completed_cmd_`）；`req_out_ad_.reset(); resp_in_ad_.reset()`；`req_in_->clearPending()` + `rsp_out_->clearPending()`；调 `TlmUnit::do_reset`）；`tick()` ③ 在 `complete_from_leaf` 前对 `got.handle != kInvalidHandle && (got.handle == aborted_handle_ || classify_handle==Late)` 的响应 consume 丢弃不触碰 `ShellOutstanding`；观测 API `hasOutstandingRequest() const { return !outstanding_.empty(); }`。
- **I3**：参考模块 `do_reset`（reset=初始态）：`MemoryUnit` 释放 `pending_` 全部 Packet 并清 `pending_`/`mem_`；`MergerUnit`/`CrossbarUnit` 清 `route_`；`SpontaneousCounterUnit`/`WriteThenReadUnit` 复位计数/状态机并调 `cleanupRootLocalTxns()` 清在途 handle；`WriteThenReadUnit::tick()` 加 `hasActiveLocalTxn` + `saved_cmd`/`completion_ctx` 阶段守卫；`config.hierarchical == false` ⇒ 抛 `TlmUnitBoundaryError`（仅支持整树复位）；不补 `guardIncomingRequest`。
- **契约/文档同步（D7/D8）**：C1 delta —— `tlm-unit-assembly-surface`（LEAF-SHELL-08 移除「不补 do_reset / codec 零 diff」绝对化表述）；`tlm-unit-packet-plane`（reset/排空语义 + D5 丢弃判据 `got.handle == aborted_handle_ || classify_handle==Late ⇒ 丢弃不抛` 及与 ADR-X.25 D25-3「未知响应 fail-loud」衔接边界）；`include/core/AGENTS.md:60-61`、`docs/architecture/19-…:158` 指针同步；`include/core/tlm_unit_codec.hh` 仅允许 `ShellOutstanding::reset()` 改动。

**Out of Scope**：

- ⛔ 端口声明 helper `declarePacket*Port`（→ C2 `cpptlm-tlm-unit-port-helper` / I4）。
- ⛔ `beginSelfTxn` 类型注册校验/`type_id>255`/isolated probe（→ C3 / I5）；`MemoryUnit` fail-loud（→ C3 / I6）；文案常量（→ C3 / I7）。
- ⛔ spec >500 字符收敛（→ C4 / I8）；ADR-X.25 转 Accepted 与 doc15/16 状态行（→ C4 / I9）；格式债（→ C4 / I10）；docs/validation 索引（→ C4 / I11）；I12 backlog。
- ⛔ 不改契约行为（无 latency/背压/retry；不动冻结面 4 头 / 23 ABI / `TxnBlock` 8 字段 / `tlm_unit_codec.hh` 身份语义）；不新增生产注册类型（`--list-types` 65）；不改 `add*Port` 语义。

## Why

TlmUnit 通用基础设施 6 change + p5 归档后代码级检查发现 reset 契约不完整：

1. `TlmUnitPacketShell` 未覆写 `do_reset`（继承 `TlmUnit::do_reset` 仅 `clearLocalTxns()`）⇒ 在途请求时 reset 后 `outstanding_` 仍 armed，后续任何请求永久抛「单 outstanding 违例」（`src/core/tlm_unit_packet_shell.cc:201-205`）。
2. doc20 §4.4 要求 `do_reset`（及各端口析构）排空所有端口入向队列，但基类拿不到子类端口成员且 `inbound_` 无清空 API/析构不释放（`include/core/tlm_unit_packet_port.hh:107-115,183-191`）；`decode_external_request` 已 `upsert` 的全局账本条目在 reset 无人清理（且壳在 strict 下是角色 4，不得 remove 上游条目）。
3. 参考模块全部无 `do_reset`（`examples/tlm_unit_modules/tlm_unit_typical_modules.hh` `MemoryUnit`/`MergerUnit`/`CrossbarUnit`/`SpontaneousCounterUnit`/`WriteThenReadUnit` 状态残留 + 在途 handle 泄漏）。

## What Changes

见上「范围」In Scope（I1~I3 + C1 delta + 三处文档同步）。

## Capabilities

- 复位语义完整：基类经 `PortManager` 镜像遍历统一排空所有 TlmUnit Packet 端口队列（覆盖既有/未来子类含 `poc::`），壳/参考模块/端口析构兜底；在途事务复位不卡死、不泄漏、不留过期响应；账本按角色收口、包池回 delta 基线。
- 参考模块 reset 可机判（`hier=false` fail-loud → `TlmUnitBoundaryError`），`WriteThenReadUnit` 不被旧响应误推阶段。

## Impact

- **实现面**：`include/core/tlm_unit.hh`（`do_reset`/`cleanupRootSubtree` 递归/`cleanupRootLocalTxns`）· `include/core/port_manager.hh`（`forEachMirroredPort` + 注释）· `include/core/tlm_unit_packet_port.hh`（`clearPending` + 析构）· `include/core/tlm_unit_codec.hh`（仅 `ShellOutstanding::reset()`）· `include/core/tlm_unit_packet_shell.hh`/`src/core/tlm_unit_packet_shell.cc`（`do_reset`/`self_allocated_`/`aborted_handle_`/`hasOutstandingRequest`/`tick` ③）· `examples/tlm_unit_modules/tlm_unit_typical_modules.hh`（各 `do_reset` + `WriteThenReadUnit` 守卫）· 测试（`test/test_tlm_unit_*.cc` + 参考模块用例）。
- **契约/文档同步**：C1 delta（`tlm-unit-assembly-surface` / `tlm-unit-packet-plane`）+ `include/core/AGENTS.md:60-61` + `docs/architecture/19-…:158`；`docs/architecture/20-…` §4.4 措辞对齐（若需，归 architect/文档提交）。
- **零回归面**：见拆分规格 §3（`[tlm_unit]` 既有 250/2501 基线 + 横向门禁 + ASan/LSan ≤ 基线 + 冻结面零 diff + `--list-types` 65）。
- **风险/回滚**：低；单 change 可 revert。按角色收口严格遵循四角色互斥；C1 delta 必须同批合并。

## Acceptance

- [ ] **AC-1（I1 shell reset，沿用 hardening AC-1）**：`hier=true/false` × 槽空/新请求在途 × 壳自建 handle（ingress）/ 上游持 handle（strict）四类组合覆盖：reset 后 `hasOutstandingRequest()==false`；新外部请求可完成往返；`PacketPool::get().current_usage()` 与 `TransactionTracker::instance().ledger_size()` 回 **delta 基线**；**上游持 handle 时单独 reset 壳不删上游账本**；壳自建 handle（role 1）reset 后账本回基线且不建 completed 墓碑/不重置 `next_issued_`；`req_out_ad_`/`resp_in_ad_` 已清；复位后迟到 leaf 响应（`got.handle != 0 && (got.handle == aborted_handle_ || classify_handle==Late)`）即使在新请求在途也被丢弃不抛；**含 role 4 × `hier=false` × 上游仍持 `H_old` 在账本（`InLedger`）象限**；`hier=false` 旧响应晚到不触发「回声不匹配」。
- [ ] **AC-2（I2 端口排空 + `PortManager` visitor + 清理 helper，沿用 hardening AC-2）**：`TlmUnitPacketPort{Initiator,Target}::clearPending()` 释放队列内全部 Packet、返回释放数；空队列返 0、重复调用幂等；端口析构调用 `clearPending()`（投递后析构 → `PacketPool` 回基线）；`PortManager::forEachMirroredPort` 遍历 upstream/downstream map 回调（只读/不释放所有权）；`TlmUnit::do_reset` 对镜像的 TlmUnit Packet 端口统一 `clearPending()`（对既有/未用 helper 子类含 `poc::` 生效，零迁移）；`cleanupRootSubtree` 覆盖 ≥3 层拆分树（递归 + 深度上限，测试验证无幽灵项）；`cleanupRootLocalTxns()` 清活跃本地条目并回基线；`port_manager.hh` 注释澄清（不改行为）。
- [ ] **AC-3（I3 参考模块 do_reset，沿用 hardening AC-3）**：`MemoryUnit` 在途延迟响应 reset 后不泄漏、不投递过期响应（`PacketPool` delta 归零）；`MergerUnit`/`CrossbarUnit` `route_` 清空；`SpontaneousCounterUnit`/`WriteThenReadUnit` 状态复位且**在途 handle 清理**（`ledger_size()` delta 归零）；`WriteThenReadUnit` 旧响应不误推阶段；二次 reset 幂等；**参考模块 `reset(ResetConfig(/*hier=*/false))` 抛 `TlmUnitBoundaryError`**（负例机判）且 `hier=true` 正常清本单元状态；`[x25-typical]` 原 14 用例全绿；参考模块 reset 限定整树 `hier=true` 已写入注释/guide。
- [ ] **AC-4（C1 契约/文档同步，D7/D8）**：`openspec/specs/tlm-unit-assembly-surface/spec.md:351,353`（LEAF-SHELL-08）经 C1 delta 修订为与行为一致（不再要求壳「不补 do_reset」/codec 绝对零 diff），`tlm-unit-packet-plane` delta 含 reset/排空语义 + D5 丢弃判据与 ADR-X.25 D25-3 衔接；`include/core/AGENTS.md:60-61` 与 `docs/architecture/19-…:158` 同步；`openspec validate <change> --strict` valid；C1 delta 合并后主 spec 无新增 >500 字符 requirement。
- [ ] **AC-5（共享门禁，沿用 hardening AC-9）**：`[tlm_unit]`（既有 250 cases / 2501 assertions 基线全绿，新增用例单独计数，失败 0）、`[pcie]`、`[cep]`、`[dgpu_soc_timing]`、`[simmodule],[chstream],[phase6]` 全绿；Debug+ASan：`ASAN_OPTIONS=detect_leaks=1 ./build-asan/bin/cpptlm_tests "~[vram_ctrl]"` 无 `ERROR: AddressSanitizer`、`port_manager.hh` 帧 0，LSan **≤** `.rddf/reviews/cpptlm-tlm-unit-general-infrastructure-v25-mapping.md` §4 基线（`261066 byte(s) leaked in 1667 allocation(s)`）；冻结面零 diff 清单：`include/abi/cpptlm_emulator.h` · `include/tlm/gpu/pcie_endpoint_tlm.h` · `include/bundles/pcie_bundles_tlm.hh` · `include/tlm/gpu/pcie_display_device.hh`（`git diff --exit-code`），`TxnBlock` 8 字段不变，`tlm_unit_codec.hh` 身份字段/语义不变（允许 `ShellOutstanding::reset()` 改动）；`./build/bin/cpptlm_sim --list-types --json` count==65。

## 审查记录

母提案 `.rddf/improvements/cpptlm-tlm-unit-hardening.md` 审查链：metis 1 轮（P0×7/P1×5/P2×5 全处置）→ oracle 1 轮 REJECT（Blocker×2 + Major×4）→ oracle 闭合复审（Blocker 1 残余按 `aborted_handle_` 方案 ① 闭合；Blocker 2 + Major 1~4 闭合）→ critic 1 轮 REJECT（1 BLOCKER + 2 SHOULD_FIX + 2 NITS）→ critic 第 2 轮 **APPROVE**（mergeable: yes / scope_exceeded: false）。D1~D8 由 user 2026-12-21 按推荐裁决。
