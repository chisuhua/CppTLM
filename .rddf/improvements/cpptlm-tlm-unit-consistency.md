---
name: cpptlm-tlm-unit-consistency
priority: P1
phase: phase-1
category: core-impl
type: feature
主题: 通用基础架构 (事务/错误/复位/拓扑/metrics) v1.2 治理完成
依赖:
  - ADR-X.25
  - cpptlm-tlm-unit-hardening
  - cpptlm-tlm-unit-reset
来源: "TlmUnit hardening 提案（`.rddf/improvements/cpptlm-tlm-unit-hardening.md`）C3 / I5~I7；审查链 metis 1 轮 + oracle 2 轮 + critic 2 轮 APPROVE；user 2026-12-21 裁决 D1~D8 按推荐"
生成时间: 2026-12-21
状态: "✅ **已完成并归档**（2026-12-22 归档） · 原记录：✅ **已批准**（2026-12-21 user 裁决 D1~D8 按推荐；审查链 APPROVE；拆分规格 `.rddf/roadmap/tlm-unit-hardening-change-split.md`；待 builder P0 生成 proposal）"
roadmap_ref:
  project_id: 通用基础架构 (事务/错误/复位/拓扑/metrics) v1.2 治理完成
  phase: phase-1
---

# cpptlm-tlm-unit-consistency

**主题**: 通用基础架构 (事务/错误/复位/拓扑/metrics) v1.2 治理完成

## 架构依据

- 真源：`docs/architecture/20-tlm-unit-design-container-infrastructure.md` §4（事务运行时/身份码元/错误 fail-loud）；`docs/adr/ADR-X.25-tlm-unit-general-infrastructure.md` D25-3。
- 母提案：`.rddf/improvements/cpptlm-tlm-unit-hardening.md`（I5~I7 · AC-5 · D3/D6/D7）；拆分规格：`.rddf/roadmap/tlm-unit-hardening-change-split.md`。
- 上游：`cpptlm-tlm-unit-hardening`（审查 APPROVE）；依赖 C1 `cpptlm-tlm-unit-reset`（`cleanupRootLocalTxns()` 已在 C1/I2 落地；共享 examples/guide ⇒ 串行）；与 C2 `cpptlm-tlm-unit-port-helper` 串行（共享 examples/guide）。

## 范围

**In Scope**（I5 · I6 · I7）：

- **I5（`beginSelfTxn` 对齐类型注册检查）**：
  - `type_id > kMaxTypeId` 在 `uint16_t` 入参上 fail-loud（`validate_block` 的 `validate_type_id` 对 `uint8_t` 同义反复，必须在 `static_cast<uint8_t>` 前判）；`require_registered_payload_type` 前置于 `tracker.allocate_handle()` 之前 ⇒ 失败不消耗 handle、不推进 `next_issued_`、不污染账本；
  - `allocate_handle → validate_block → upsert` 后若 `beginLocalTxn` 抛错，`try/catch` 回滚 `tracker.remove(handle)`；
  - 注册 id：参考模块/测试用**匿名命名空间非 inline 静态 registrar 在 main 前注册**并取 id（沿用 `test/test_tlm_unit_packet_plane.cc:41-52` / `test/test_tlm_unit_kernel.cc:52-57` 模式；`inline const` 可推迟初始化，A-7 填满 256 容量后惰性注册必抛），**不得硬编码 1/7**。替换点：`test/test_tlm_unit_json_assembly.cc:2099,2636-2637,2801-2802` · `test/test_tlm_unit_typical_modules.cc:486-487` · `examples/tlm_unit_modules/tlm_unit_typical_modules.hh:354,422` · `docs/guide/TLM_UNIT_DEVELOPER_GUIDE.md:143`；
  - 未注册 `type_id` 负例落 **isolated probe `test/isolated/tlm_unit_payload_type_probe.cc`**（主二进制 A-7 会填满 0..255 不可判）；主二进制只测 `type_id > 255` fail-loud。
- **I6（`MemoryUnit` 参考实现 fail-loud）**：入口先 `PacketReleaseGuard` 接管 `req`；显式校验 `CMD_READ`/`CMD_WRITE`（否则抛 `TlmUnitBoundaryError`）；`block.len == 0 || block.len > 8` fail-loud；负例（`CMD_INVALID`、`len==0`、`len>8`）断言 `PacketPool` delta 回基线；`pending_` 先摘出再 `send`（send 抛错不留已释放指针，避免 reset double-free）。
- **I7（小项）**：「单 outstanding 违例」文案抽常量于 `include/core/tlm_unit_codec.hh` 并按通道参数化（REQ/RSP，保持既有消息文本不变）；`ShellOutstanding::reset()` 清 `last_completed_cmd_`（随 C1 I1 一起落，C1 已覆盖则仅确认）。

**Out of Scope**：

- ⛔ 不重做 C1 的 reset 语义/端口排空/helper；不重做 C2 的 `declare*` 迁移。
- ⛔ 不改 `TlmUnitPacketPort*::send` 去重（可选微清理，backlog）。
- ⛔ 不改冻结面 4 头 / 23 ABI / `TxnBlock` 8 字段 / codec 身份语义（仅允许文案常量）；不新增生产注册类型（`--list-types` 65）。
- ⛔ spec 收敛（C4/I8）、ADR/doc 状态（C4/I9）、格式债（C4/I10）、docs/validation 索引（C4/I11）；I12 backlog。

## Why

1. `beginSelfTxn` 未做 payload 类型注册检查且失败有副作用：当前先 `allocate_handle()` 再 `validate_block()`（`include/core/tlm_unit.hh:162-171`），失败推进 `next_issued_`；`block.type_id = static_cast<uint8_t>(type_id)`（`:167`）静默截断 `>255`。
2. `MemoryUnit` 参考实现非 `CMD_WRITE` 一律当读（`CMD_INVALID` 不报）、`len > 8` 静默截成 8；抛错前无 `PacketReleaseGuard`（负例泄包）；`pending_` `send` 后 `erase` 在抛错时残留已释放指针。
3. 「单 outstanding 违例」文案在 `ShellOutstanding::begin`/`begin_response` 与 shell tick 重复，需单源防漂移。

## What Changes

见上「范围」In Scope（I5 · I6 · I7）。

## Capabilities

- `beginSelfTxn` 类型注册校验对称、失败零副作用（不推进 handle 水位/不污染账本）、`type_id > 255` fail-loud；测试/参考模块用静态 registrar 取 id，不受 A-7 容量/顺序影响。
- `MemoryUnit` fail-loud + 异常安全 + `pending_` 无 double-free；单 outstanding 文案单源。

## Impact

- **实现面**：`include/core/tlm_unit.hh`（`beginSelfTxn` 校验顺序/回滚）· `examples/tlm_unit_modules/tlm_unit_typical_modules.hh`（`MemoryUnit`、`SpontaneousCounterUnit`/`WriteThenReadUnit` 的 payload type id）· `include/core/tlm_unit_codec.hh`（单 outstanding 文案常量，仅消息文本相关；不改身份语义）· `test/isolated/tlm_unit_payload_type_probe.cc` · `test/test_tlm_unit_{json_assembly,typical_modules}.cc` · `docs/guide/TLM_UNIT_DEVELOPER_GUIDE.md`（示例片段）。
- **回归面**：见拆分规格 §3（`[tlm_unit]` 250/2501 基线 + 横向门禁 + ASan/LSan ≤ 基线 + 冻结面零 diff + `--list-types` 65）；新增同进程 `[registry]` 后接 `[x25-typical]` 与 `--order rand` 抽查。
- **风险/回滚**：中低；单 change 可 revert；I5 的注册顺序风险由静态 registrar + isolated probe 规避；C1 先落地提供 `cleanupRootLocalTxns`。

## Acceptance

- [ ] **AC-1（I5+I6+I7，沿用 hardening AC-5）**：未注册 `type_id` 调 `beginSelfTxn` fail-loud（**isolated probe `test/isolated/tlm_unit_payload_type_probe.cc`**）且 `next_issued()` 与账本零变化；`type_id > 255` fail-loud（主二进制）；`beginLocalTxn` 抛错时回滚账本；参考模块与测试改用 main 前非 inline 静态 registrar 取的 id（无硬编码 1/7，含 guide 示例）；`[x25-typical]` 与 `[tlm_unit]` 全绿，同进程先 `[registry]` 后 `[x25-typical]` 及 `--order rand` 抽查通过；`MemoryUnit` 对 `CMD_INVALID`、`len==0`、`len>8` fail-loud 且负例 `PacketPool` delta 回基线；`pending_` 先摘后发；单 outstanding 常量 REQ/RSP 原文本不变。
- [ ] **AC-2（共享门禁，沿用 hardening AC-9）**：`[tlm_unit]`（既有 250 cases / 2501 assertions 基线全绿，新增用例单独计数，失败 0）、`[pcie]`、`[cep]`、`[dgpu_soc_timing]`、`[simmodule],[chstream],[phase6]` 全绿；Debug+ASan：`ASAN_OPTIONS=detect_leaks=1 ./build-asan/bin/cpptlm_tests "~[vram_ctrl]"` 无 `ERROR: AddressSanitizer`、`port_manager.hh` 帧 0，LSan **≤** `.rddf/reviews/cpptlm-tlm-unit-general-infrastructure-v25-mapping.md` §4 基线（`261066 byte(s) leaked in 1667 allocation(s)`）；冻结面零 diff 清单：`include/abi/cpptlm_emulator.h` · `include/tlm/gpu/pcie_endpoint_tlm.h` · `include/bundles/pcie_bundles_tlm.hh` · `include/tlm/gpu/pcie_display_device.hh`（`git diff --exit-code`），`TxnBlock` 8 字段不变，`tlm_unit_codec.hh` 身份字段/语义不变（允许文案常量改动）；`./build/bin/cpptlm_sim --list-types --json` count==65。

## 审查记录

母提案审查链：metis 1 轮 + oracle 2 轮（最终闭合）+ critic 2 轮 APPROVE（mergeable: yes / scope_exceeded: false）；D1~D8 user 2026-12-21 按推荐裁决（D3 `MemoryUnit` fail-loud 接受 / D7 `type_id>255` fail-loud / D6 参考模块 reset 语义与阶段守卫）。详见 `.rddf/improvements/cpptlm-tlm-unit-hardening.md` §metis 结论 / §oracle 审查 / §critic 审查。
