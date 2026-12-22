# Verification: cpptlm-tlm-unit-consistency

- 日期: 2026-12-22
- 角色: verifier（`role.json` session 分区 = verifier；`rddf rdd-verify --dry-run` eligible（1 change）→ 按 `rdd-verifier` skill LLM Verification Protocol 执行，verdict cache `.rddf/state/verifier/.ac-verdict-cpptlm-tlm-unit-consistency.json` 已写）
- 判定: **PASS**（AC-1 ~ AC-2 全部通过）
- 已用轮次: 1
- 实现提交: `57e6b5f1`（branch `openspec/cpptlm-tlm-unit-consistency`，基线 `3c3e9244`；实现提交 `7250c1c6` + `57e6b5f1`）

## 判据来源

1. `openspec/changes/cpptlm-tlm-unit-consistency/proposal.md` 的 `## Acceptance`（AC-1 ~ AC-2）。
2. `.rddf/improvements/cpptlm-tlm-unit-consistency.md`（I5/I6/I7 范围）与母提案 `.rddf/improvements/cpptlm-tlm-unit-hardening.md`（I5~I7 / AC-5 / AC-9 / D3 / D6 / D7）。
3. delta spec `openspec/changes/cpptlm-tlm-unit-consistency/specs/tlm-unit-kernel/spec.md`（ADDED `tlm-unit-consistency`：CONSISTENCY-01/02/03）。
4. `docs/architecture/20-tlm-unit-design-container-infrastructure.md` §4 与 `docs/adr/ADR-X.25-tlm-unit-general-infrastructure.md`（D25-3）。

## 逐条判定与证据

### AC-1（I5+I6+I7）— PASS

- **I5 实现证据**：`include/core/tlm_unit.hh:160-185` —— `beginSelfTxn` 顺序：`tlm_unit::validate_type_id(type_id, unitName())`（先于 `static_cast<uint8_t>`）→ 构造 `TxnBlock` 设 `block.type_id` → `tlm_unit::require_registered_payload_type(block, unitName())`（先于 `tracker.allocate_handle()`）→ `allocate_handle()` → 填根身份字段 → `validate_block` → `upsert` → `try { beginLocalTxn(...) } catch (...) { tracker.remove(block.handle); throw; }`。
- **I5 测试证据**：
  - `./build/bin/cpptlm_tests "[consistency]" -r compact` → `All tests passed (35 assertions in 6 test cases)`：
    - `I5: beginSelfTxn type_id > 255 fail-loud 且零副作用`（256/300 抛含 `type_id > 255`；`next_issued()` / `ledger_size()` / `localTxnCount()` 不变）
    - `I5: beginSelfTxn 合法注册类型成功并落账本`（`type_id`/`len`/`completion_ctx` 保真；`completeRootTxn` 回基线）
    - `I5: beginLocalTxn 抛错时回滚账本`（`set_next_handle_for_testing(next_issued())` + 预置同 handle active ⇒ 抛 `TlmUnitBoundaryError`，`tracker.contains(predicted)==false`，预置条目保留）
  - `./build/bin/cpptlm_tlm_unit_payload_type_probe` → `All payload_type/codec probe checks passed`（新增 ⑨ I5：未注册 `type_id` 调 `beginSelfTxn` 抛含 `payload_type`，`next_issued()` / `ledger_size()` / `localTxnCount()` 零变化）。
- **I5 静态 registrar 证据**：`examples/tlm_unit_modules/tlm_unit_typical_modules.hh:44-48`（`TypicalModulesPayloadTypeRegistrar`，匿名命名空间非 inline，`SpontaneousCounterUnit`/`WriteThenReadUnit` 用 `g_typical_modules_payload_type.id`）；`test/test_tlm_unit_json_assembly.cc:39-43`（`g_json_assembly_payload_type`，2106/2644/2646/2811/2813 替换）；`test/test_tlm_unit_typical_modules.cc:33`（`g_typical_modules_test_payload_type`，493-494 替换）；`test/test_tlm_unit_packet_plane.cc:848` 改 `g_m5_payload_type.id`；`docs/guide/TLM_UNIT_DEVELOPER_GUIDE.md:143-151`（匿名命名空间静态 registrar 片段 + `beginSelfTxn(/*type_id=*/g_my_payload_type.id, ...)`）。全仓 `beginSelfTxn(` 硬编码扫描仅剩 `test/test_tlm_unit_consistency.cc` 的负例 256/300。
- **I6 实现/测试证据**：`examples/tlm_unit_modules/tlm_unit_typical_modules.hh:137-177` —— 请求循环入口 `tlm_unit::PacketReleaseGuard req_guard(req)`；`cmd != CMD_READ && cmd != CMD_WRITE` 抛 `TlmUnitBoundaryError`；`block.len == 0 || block.len > 8` 抛 `TlmUnitBoundaryError`；`len = block.len`（无静默截断）；到期响应循环 `Packet* rsp = it->rsp; it = pending_.erase(it); if (rsp) in_->send(rsp);`（先摘后发）。测试：`I6: MemoryUnit 非法 cmd/len fail-loud + PacketPool 回基线`（`CMD_INVALID` / `len==0` / `len>8` 均抛且池回基线）；`I6: MemoryUnit pending_ 先摘后发（send 抛错后 reset 不 double-free）`（`set_response_delay(1)`，到期 `send` 未绑定抛错后池回基线，`reset(ResetConfig(true))` 不抛且池不变）。
- **I7 实现/测试证据**：`include/core/tlm_unit_codec.hh:75-80`（`single_outstanding_message(bool)` 单源；REQ/RSP 文本与既有逐字一致）；`:286,296`（`ShellOutstanding::begin` / `begin_response` 改用）；`src/core/tlm_unit_packet_shell.cc:218`（壳 tick 单在途预检改用 `tlm_unit::single_outstanding_message(true)`）。测试：`I7: 单 outstanding 文案常量 REQ/RSP 原文本不变且单源` 通过；既有 `[x25-typical]` 14/219、`[leaf-shell]` 相关用例随 `[tlm_unit]` 全绿。
- **I5 回归顺序证据**：`[x25-typical]` → 14 cases / 219 assertions；`[tlm_unit]` → 272 cases / 2742 assertions；`[registry],[x25-typical]` → 21 cases / 245 assertions；`[tlm_unit] --order rand` → 272 cases / 2764 assertions；均全绿。

### AC-2（共享门禁）— PASS

- 回归（本 verifier 在 worktree 复跑）：
  - `[tlm_unit]` → `All tests passed (2742 assertions in 272 test cases)`（C2 基线 266/2707 + 新增 6/35，失败 0）
  - `[pcie]` → 453 cases / 36777 assertions；`[dgpu_soc_timing]` → 37/12024；`[simmodule],[chstream],[phase6]` → 102/443；全绿
  - `[cep]` → 666 cases / 14414 assertions（注：worktree 缺被 `.gitignore` 的历史 `openspec/changes/archive/` 目录时出现 6 条环境缺件失败；把主仓 archive 目录临时软链进 worktree 后全绿=基线，验后已清除软链，工作树零改动）
- Debug+ASan（本 verifier 复跑 `build-asan`）：`ASAN_OPTIONS=detect_leaks=1 ./build-asan/bin/cpptlm_tests "~[vram_ctrl]" -r compact` → `All tests passed (889134 assertions in 2858 test cases)`；`ERROR: AddressSanitizer` 0 条；`port_manager.hh` 帧 0 条；`SUMMARY: AddressSanitizer: 261066 byte(s) leaked in 1667 allocation(s)` = 基线（`.rddf/reviews/cpptlm-tlm-unit-general-infrastructure-v25-mapping.md` §4；rc=1 仅因基线泄漏汇总）；`build-asan/bin/cpptlm_tlm_unit_payload_type_probe` 亦通过。
- 冻结面：`git diff --exit-code 3c3e9244..57e6b5f1 -- include/abi/cpptlm_emulator.h include/tlm/gpu/pcie_endpoint_tlm.h include/bundles/pcie_bundles_tlm.hh include/tlm/gpu/pcie_display_device.hh` → rc=0；`include/core/txn_block.hh` rc=0（8 字段零 diff）；`include/core/tlm_unit_codec.hh` 仅 +9/-6（新增文案 helper + 两处 throw 文案替换，身份字段/语义零变化）。
- 类型表：`./build/bin/cpptlm_sim --list-types --json` → `count= 65`；`bash scripts/test/config_type_registration_check.sh` → ✅；`openspec validate cpptlm-tlm-unit-consistency --strict` → valid。

## 遗留清扫（verifier 复核）

- 范围 = `3c3e9244..57e6b5f1` 的 12 个文件（含 plan/tasks）。新增行扫描 `TODO|FIXME|fprintf|printf|std::cerr|std::cout|static FILE|DISABLED|SKIP|HACK` → 0 命中；无 skip/注释掉的测试/未替换 mock/临时 fallback。
- `tasks.md` 3 个 task 全勾 `[x]`；plan 17 个 step 全勾 `[x]`。
- 说明（非缺陷）：worktree 内 `[cep]`/ASan 全量依赖主仓被 `.gitignore` 排除的历史 archive 目录，本 verifier 用临时软链完成取证后已清理，不留工作树改动。

## 失败项与路由建议

- 无失败项。verdict cache 通过 `--validate-cache-for-archive` 完整性校验（`complete: true`）。

## 已用轮次

1 / 3（`RDDF_VERIFIER_MAX_LOOPS=3`）
