# Verification: cpptlm-tlm-unit-reset

- 日期: 2026-12-21
- 角色: verifier（`role.json` session 分区 = verifier；`rddf rdd-verify` eligible（1 change）→ 按 `rdd-verifier` skill LLM Verification Protocol 执行，verdict cache `.rddf/state/verifier/.ac-verdict-cpptlm-tlm-unit-reset.json` 已写）
- 判定: **PASS**（AC-1 ~ AC-5 全部通过）
- 已用轮次: 1
- 实现提交: `edf190a2`（branch `openspec/cpptlm-tlm-unit-reset`，基线 `32ab48f6`）

## 判据来源

1. `openspec/changes/cpptlm-tlm-unit-reset/proposal.md` 的 `## Acceptance`（AC-1 ~ AC-5）。
2. delta spec `openspec/changes/cpptlm-tlm-unit-reset/specs/{tlm-unit-assembly-surface,tlm-unit-packet-plane}/spec.md`（LEAF-SHELL-08 修订 / LEAF-SHELL-09 新增 / `tlm-unit-packet-reset` 新增）。
3. `docs/architecture/20-tlm-unit-design-container-infrastructure.md` §4.2/§4.4 与 `docs/adr/ADR-X.25-tlm-unit-general-infrastructure.md`（D25-3 / F-10）。

## 逐条判定与证据

### AC-1（I1 shell reset）— PASS

- 实现证据：`src/core/tlm_unit_packet_shell.cc:169-185` 的 `do_reset`（`outstanding_.peek()` 取在途 handle 记 `aborted_handle_`；仅 `self_allocated_` 调 `cleanupRootSubtree`；`outstanding_.reset()`；`self_allocated_=false`；`req_out_ad_.reset(); resp_in_ad_.reset()`；`req_in_->clearPending(); rsp_out_->clearPending()`；`TlmUnit::do_reset(config)`）；`src/core/tlm_unit_packet_shell.cc:225-288` 的 `self_allocated_` 判定（`inboundMode()==ingress && raw.handle==kInvalidHandle`）与 `tick()` ③ 迟到丢弃（`got.handle != kInvalidHandle && (got.handle == aborted_handle_ || classify_handle(...)==HandleState::Late)` ⇒ `consume(); return;`，在 `complete_from_leaf` 之前）；`include/core/tlm_unit_packet_shell.hh:61,66,104,107`（`do_reset` 覆写 / `hasOutstandingRequest()` / `self_allocated_` / `aborted_handle_`）；`include/core/tlm_unit_codec.hh:415`（`ShellOutstanding::reset()` 清 `last_completed_cmd_`）。
- 测试证据：`./build/bin/cpptlm_tests "[x25-reset]" -r compact` → `All tests passed (134 assertions in 13 test cases)`。其中：
  - `RESET-03`（role 1 ingress 自建 handle，`hier=true`，在途 reset）：`hasOutstandingRequest()==false`；`tracker.contains(aborted)==false`；`ledger_size()==txn_base`；`next_issued()` 不重置；`current_usage()==pool_base`；复位后可重新往返；槽空 `hier=true/false` 幂等且再复通。
  - `RESET-03b`（role 4 strict 上游持 handle，`hier=true`）：reset 后 `tracker.contains(h)` 保持（不删上游账本）。
  - `RESET-03c`（role 4 × `hier=false` × 上游仍持 `H_old` 在账本 `InLedger` + 新请求在途）：旧 leaf 响应到达后 `tick()` 不抛、新请求槽仍在、账本不被删。
- `hier=false` 旧响应晚到：同 `RESET-03c`（未抛「回声不匹配」）。

### AC-2（I2 端口排空 + PortManager visitor + 清理 helper）— PASS

- 实现证据：`include/core/tlm_unit_packet_port.hh:65,68-80,169,172-184`（Initiator/Target 的 `clearPending()` 释放全部入向 Packet 并返回释放数 + 析构调用）；`include/core/port_manager.hh:263-272`（`template<class Fn> void forEachMirroredPort(Fn&& fn) const`，只读遍历 upstream/downstream map；不变量 #6 注释澄清 `:167`）；`include/core/tlm_unit.hh:185-199`（`cleanupRootSubtree` 递归 + `kMaxCleanupDepth=64`）；`:201-209`（`cleanupRootLocalTxns()`）；`:211-226`（`do_reset` 经 `forEachMirroredPort` + `dynamic_cast` 调 `clearPending()` 后 `clearLocalTxns()`）。
- 测试证据（含于 `[x25-reset]`）：
  - `RESET-01`：空队列 `clearPending()==0` / 投递 3 条返回 3 且池回基线 / 幂等 / 端口析构排空（`test_tlm_unit_packet_plane.cc:776`）。
  - `RESET-02a`：`forEachMirroredPort` 遍历 2 个镜像端口（`:801`）。
  - `RESET-02b`：`TlmUnit::do_reset` 排空镜像 Packet 端口 3 包 + `localTxnCount()==0`（`:813`）。
  - `RESET-02c`：`cleanupRootSubtree` 清 4 层拆分树（root→l1→l2→l3 全清、无幽灵项）+ `cleanupRootLocalTxns()` 清 active 本地条目回账本基线（`:827`）。

### AC-3（I3 参考模块 do_reset）— PASS

- 实现证据：`examples/tlm_unit_modules/tlm_unit_typical_modules.hh:54-58`（`require_tree_reset`：`!config.hierarchical` ⇒ 抛 `TlmUnitBoundaryError`）；各模块 `do_reset`：`:88-90`（SinglePortForward）、`:165-167`（MemoryUnit 释放 `pending_` 全部 rsp + `mem_.clear()`）、`:221-223`（Splitter）、`:269-271`（Merger `route_.clear()`）、`:325-327`（Crossbar）、`:406-411`（SpontaneousCounter `issued_=0; completed_=0; cleanupRootLocalTxns()`）、`:442-447`（WriteThenRead `stage_=SendWrite; ok_=false; cleanupRootLocalTxns()`）；阶段守卫 `:458,470`（`findLocalTxn(h)` 的 `active && completion_ctx==kWrCtxWrite/kWrCtxRead` 匹配后才推进）+ `:482-486`（token 常量与 `send_req` 传入 `completion_ctx`）。
- 测试证据：`./build/bin/cpptlm_tests "[x25-typical]" -r compact` → `All tests passed (219 assertions in 14 test cases)`（原 14 用例全绿）；`[x25-reset]` 中：
  - `RESET-04`：MemoryUnit 延迟 5 拍在途 reset ⇒ 池回基线、后续 tick 不投递过期响应。
  - `RESET-04c`：`mem.reset(ResetConfig(false))` ⇒ `REQUIRE_THROWS_AS(..., TlmUnitBoundaryError)`。
  - `RESET-04b`：WriteThenReadUnit 在途 reset ⇒ `ledger_size()==txn_base`、`localTxnCount()==0`、`done()==false`。
  - `RESET-04d`：旧响应不误推阶段（守卫）。
  - `RESET-04e`：Merger/Crossbar `route_` 随 reset 清空（同 handle 复用不冲突）。
  - `RESET-04f`：SpontaneousCounterUnit 在途 reset ⇒ 账本/计数回基线、二次 reset 幂等、`issued_` 复位后可再次自发。
- 整树复位约束写入：`require_tree_reset` + 各 `do_reset` 注释；`docs/architecture/20-…` §4.4 已同步 D5 口径。

### AC-4（C1 契约/文档同步，D7/D8）— PASS

- delta 证据：`openspec/changes/cpptlm-tlm-unit-reset/specs/tlm-unit-assembly-surface/spec.md`（MODIFIED `tlm-unit-leaf-shell`：LEAF-SHELL-08 已改为「本 change 允许 `ShellOutstanding::reset()` 清理 `last_completed_cmd_`」，不再要求「不补 `do_reset`」/codec 绝对零 diff；新增 LEAF-SHELL-09）；`specs/tlm-unit-packet-plane/spec.md`（ADDED `tlm-unit-packet-reset`，requirement 正文 341 字符 < 500）；`tlm-unit-leaf-shell` 正文 319 字符 < 500。
- 文档同步：`include/core/AGENTS.md:60,63`（壳能力边界改为 `do_reset` 按角色收口账本后调 `TlmUnit::do_reset`；codec 行注明 `reset()` 清 `last_completed_cmd_`）；`docs/architecture/19-tlm-unit-leaf-shell-pilot-design.md:158`（O-7 (a) 标已修复）；`docs/architecture/20-tlm-unit-design-container-infrastructure.md:132-133`（§4.4 补 `aborted_handle_` 迟到丢弃）。
- 校验：`openspec validate cpptlm-tlm-unit-reset --strict` → `Change 'cpptlm-tlm-unit-reset' is valid`（rc=0）；`docs_index_consistency_check.sh` rc=0；`docs_sync_check.sh --strict` rc=0（`AGENTS.md 结构 / 体量 / 行长全部合规`，`include/core/AGENTS.md` 10238 B ≤ 10240 上限）；`markdown_link_check.sh` rc=0（0 失效链接）。

### AC-5（共享门禁）— PASS

- 回归（本 verifier 复跑）：
  - `[tlm_unit]` → `All tests passed (2635 assertions in 263 test cases)`（既有 250/2501 基线 + 新 13 用例）
  - `[pcie]` → 453 cases / 36777 assertions；`[cep]` → 666 / 14414；`[dgpu_soc_timing]` → 37 / 12024；`[simmodule],[chstream],[phase6]` → 102 / 443；`[leaf-shell]` → 17/415；`[x25-typical]` → 14/219；均全绿
- Debug+ASan 全量（本会话运行，日志 `/tmp/opencode/c1_asan_run2.log`）：`All tests passed (889025 assertions in 2849 test cases)`；`ERROR: AddressSanitizer` 0 条；`port_manager.hh` 帧 0 条；`SUMMARY: AddressSanitizer: 261066 byte(s) leaked in 1667 allocation(s)` = 基线（`.rddf/reviews/cpptlm-tlm-unit-general-infrastructure-v25-mapping.md` §4）
- 冻结面：`git diff --exit-code 32ab48f6..edf190a2 -- include/abi/cpptlm_emulator.h include/tlm/gpu/pcie_endpoint_tlm.h include/bundles/pcie_bundles_tlm.hh include/tlm/gpu/pcie_display_device.hh` → rc=0（零 diff）；`include/core/tlm_unit_codec.hh` 仅 `ShellOutstanding::reset()` 一行（`last_completed_cmd_ = CMD_INVALID;`），身份字段/语义不变。
- 类型表：`./build/bin/cpptlm_sim --list-types --json` → `count = 65`。

## 遗留清扫（verifier 复核）

- 范围 = `32ab48f6..edf190a2` 的 16 个文件。对新增行扫描 `TODO|FIXME|XXX|fprintf|printf|std::cerr|std::cout|static FILE|DISABLED|SKIP|TEMP|HACK` → 0 命中；改动测试文件无 `.skip` / `[.]` / 注释掉的测试；无未替换 mock / 临时 fallback。
- 无新增编译告警（`grep warning` 于 `tlm_unit`/`typical_modules` 改动文件仅既有 `directional_cycle`/`poc_topology` 旧告警）。
- 说明（非缺陷）：worktree 检出不含被 `.gitignore` 的 `openspec/changes/archive/` 102 个历史目录 ⇒ 在 worktree 直接跑 `markdown_link_check.sh` / `[cep]` 会因缺件失败；本 verifier 把主仓对应 102 个目录软链进 worktree 后三闸与 `[cep]` 全过（主仓同判据实测亦 0 失效 / 666 用例全绿）。

## 失败项与路由建议

- 无失败项。`rddf rdd-verify` → `aggregate exit 0 (states: ['passed'])`；verdict cache 通过 `--validate-cache-for-archive` 完整性校验（`complete: true`）。

## 已用轮次

1 / 3（`RDDF_VERIFIER_MAX_LOOPS=3`）
