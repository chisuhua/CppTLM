# TlmUnit hardening — change 拆分规格（planner · 2026-12-21）

> **真源**：`.rddf/improvements/cpptlm-tlm-unit-hardening.md`（I1~I11 / AC-1~AC-9 / D1~D8 · 审查链 metis 1 轮 + oracle 2 轮（最终闭合）+ critic 2 轮 APPROVE）· 契约真源 `docs/architecture/20-tlm-unit-design-container-infrastructure.md` · `docs/adr/ADR-X.25-tlm-unit-general-infrastructure.md`。
> **本文件**：4 change 拆分 / 依赖 / I→change 与 AC 归属 / 共享门禁 / 用户裁决 / 执行纪律（各 improvement 引用本文件，不重复长文）。
> **阶段说明**：planner 阶段产出 = improvement（5 段）+ 拆分规格 + handoff；`proposal.md` 由 **rdd-builder P0** 生成（增强层路径，planner 不手写），`design.md` / `tasks.md` / `.openspec.yaml` / `specs/` delta 由 builder P0/P1 补齐（`openspec validate --strict` 在 builder 补齐后执行，不作为 planner 阶段门禁）。

## 1. 四个 change（串行实施；共享 `tlm_unit.hh`/端口头/壳/示例 ⇒ 串行合并）

**前置（已满足）**：TlmUnit 通用基础设施 6 change + p5 已于 2026-12-20 全部归档；基线 `[tlm_unit]` 250 cases / 2501 assertions 全绿；`openspec list` 无 active change。

| 序 | change | 范围（I 项） | 对应 hardening AC | 依赖 | 关键交付 |
|---|---|---|---|---|---|
| 1 | `cpptlm-tlm-unit-reset` | I1 shell `do_reset` + I2 端口 `clearPending`/析构 + `PortManager::forEachMirroredPort` 只读 visitor + `TlmUnit::do_reset` 排空 + `cleanupRootSubtree` 递归化 + `cleanupRootLocalTxns()` + I3 参考模块 `do_reset`/`WriteThenReadUnit` 阶段守卫 | AC-1, AC-2, AC-3（+ 共享 AC-9） | —（前置已归档） | `include/core/tlm_unit.hh` · `port_manager.hh` · `tlm_unit_packet_port.hh` · `tlm_unit_packet_shell.{hh,cc}` · `examples/tlm_unit_modules/tlm_unit_typical_modules.hh` · 测试 · **C1 delta spec**（`tlm-unit-assembly-surface` LEAF-SHELL-08 修订；`tlm-unit-packet-plane` reset/排空/D5 丢弃判据）+ `include/core/AGENTS.md:60-61` + `docs/architecture/19-…:158` 同步 |
| 2 | `cpptlm-tlm-unit-port-helper` | I4 `declarePacket{Target,Initiator}Port`（返回 `std::unique_ptr`） | AC-4（+ 共享 AC-9） | C1 已归档（共用 `tlm_unit.hh`/端口头/壳/示例） | 壳/示例/guide 迁移 + 单测（异常安全/空标签/模式迁移） |
| 3 | `cpptlm-tlm-unit-consistency` | I5 `beginSelfTxn` 校验前置/类型注册/isolated probe + I6 `MemoryUnit` fail-loud + I7 文案常量 | AC-5（+ 共享 AC-9） | C1 已归档（用 `cleanupRootLocalTxns`）；与 C2 串行（共享 examples/guide） | `tlm_unit.hh` · `tlm_unit_codec.hh`(文案常量) · `examples` · `test/isolated/tlm_unit_payload_type_probe.cc` · 测试/guide 示例修正 |
| 4 | `cpptlm-tlm-unit-spec-doc-hygiene` | I8 spec 收敛 + I9 ADR/架构文档状态 + I10 13 文件格式债 + I11 证据索引 | AC-6, AC-7, AC-8（+ 共享 AC-9） | C1~C3 已归档（I9 覆盖 C1 新行为；I10 格式提交覆盖 C1~C3 触碰文件） | `openspec/specs/tlm-unit-packet-plane/spec.md` · 文档状态行 · 独立 format commit · `docs/validation/…` · `include/core/AGENTS.md` guide 指针 |

- **4 个 change 的 `siblings` 互相对称列出其余 3 个名字**（builder P0 生成 proposal 时按此）。
- **串行共享文件清单**：`include/core/tlm_unit.hh` · `include/core/port_manager.hh` · `include/core/tlm_unit_packet_port.hh` · `include/core/tlm_unit_packet_shell.{hh,cc}` · `include/core/tlm_unit_codec.hh`（仅 `ShellOutstanding::reset()` + 文案常量）· `examples/tlm_unit_modules/tlm_unit_typical_modules.hh` · `include/core/AGENTS.md` · `docs/guide/TLM_UNIT_*.md` ⇒ **必须串行合并**，不并行。

## 2. I1~I11 → change 唯一归属

| I 项 | 主责 change | 说明 |
|---|---|---|
| I1 / I2 / I3 | **C1** `cpptlm-tlm-unit-reset` | reset 契约完整（shell/基类/端口/参考模块）+ C1 delta + 三处文档同步 |
| I4 | **C2** `cpptlm-tlm-unit-port-helper` | 端口声明 helper（返回 `unique_ptr`，异常安全，1 参 canonical / 2 参 legacy） |
| I5 / I6 / I7 | **C3** `cpptlm-tlm-unit-consistency` | `beginSelfTxn` 校验/`type_id` 宽值 fail-loud/静态 registrar/isolated probe；`MemoryUnit` fail-loud；文案常量 |
| I8 / I9 / I10 / I11 | **C4** `cpptlm-tlm-unit-spec-doc-hygiene` | spec >500 字符收敛 / ADR 与 doc 状态 / 13 文件格式债 / 证据索引（单真源） |
| I12 | ⛔ 不在本批（backlog） | tick 排序缓存、探针 → 无性能预算/判据 |

**hardening AC → change AC 映射**：C1 = AC-1/2/3 + 共享 §3；C2 = AC-4 + 共享 §3；C3 = AC-5 + 共享 §3；C4 = AC-6/7/8 + 共享 §3。**逐字判据以 `.rddf/improvements/cpptlm-tlm-unit-hardening.md` AC-1~AC-9 为准**；各 change improvement 的 AC 为该 change 的可执行切片（引用同一判据文本，不另造口径）。

## 3. 共享门禁（各 change 引用，不重复长文）

- **回归面**：每 change 结束 `./build/bin/cpptlm_tests "[tlm_unit]" -r compact` 全绿（既有基线 **250 cases / 2501 assertions**，新增用例单独计数、失败 0）；`[pcie]` / `[cep]` / `[dgpu_soc_timing]` / `[simmodule],[chstream],[phase6]` 全绿。
- **Debug+ASan**：`ASAN_OPTIONS=detect_leaks=1 ./build-asan/bin/cpptlm_tests "~[vram_ctrl]"` 无 `ERROR: AddressSanitizer`、`port_manager.hh` 帧 0；LSan **≤** 基线（`261066 byte(s) leaked in 1667 allocation(s)`，见 `.rddf/reviews/cpptlm-tlm-unit-general-infrastructure-v25-mapping.md` §4；不要求逐字节相等）。
- **`--list-types`**：`./build/bin/cpptlm_sim --list-types --json` count==65；`bash scripts/test/config_type_registration_check.sh` 通过。
- **冻结面零 diff**：`git diff --exit-code -- include/abi/cpptlm_emulator.h include/tlm/gpu/pcie_endpoint_tlm.h include/bundles/pcie_bundles_tlm.hh include/tlm/gpu/pcie_display_device.hh`；`TxnBlock` 8 字段不变；`include/core/tlm_unit_codec.hh` 身份字段/语义不变（**允许** `ShellOutstanding::reset()` 与文案常量改动，由 C1 delta 明确）。
- **回基线口径**：`PacketPool::get().current_usage()` / `TransactionTracker::instance().ledger_size()` 以用例前快照为基线取 delta（全局单例）；全局水位 `next_issued_` 不重置。
- **契约同步（doc/spec）**：C1 的 delta（`tlm-unit-assembly-surface` LEAF-SHELL-08 修订；`tlm-unit-packet-plane` reset/排空/D5 丢弃判据）由 builder P0/P1 落并同批合并；C4 的 I8 spec 收敛 + I9 文档状态各自独立提交；`ADR-X.25` 转 Accepted 按 D2 裁决由 architect 落 Status / 索引重生成（planner 不写 ADR）。
- **文档三闸**：`bash scripts/test/docs_index_consistency_check.sh` · `bash scripts/test/docs_sync_check.sh --strict` · `bash scripts/test/markdown_link_check.sh` 全过。
- **格式债判据**：仅独立 format commit（13 文件，`clang-format -style=file` 逐文件；`git show --name-only --format= <commit>` 恰为这 13 个文件）；不以整仓 `format.sh --check` 充当通过条件。

## 4. 用户裁决（2026-12-21 · D1~D8 全部按推荐）

| # | 裁决结论 |
|---|---|
| D1 | 端口排空实现 = `PortManager::forEachMirroredPort` 只读 visitor（覆盖全子类、零所有权迁移、单一契约口径） |
| D2 | `ADR-X.25` Status 转 `Accepted`（核对 `.rddf/reviews/ADR-X.25.md` 审稿指针齐全后 + `scripts/docs/gen_adr_index.py` 重生成） |
| D3 | I6 参考模块升级 fail-loud（`MemoryUnit` cmd/len 严格校验 + 负例池基线） |
| D4 | 壳 reset 账本按角色收口（`self_allocated_` 私有成员：仅 `inboundMode()==ingress && raw.handle==0` 的壳自建 handle 由壳 `cleanupRootSubtree`；strict / 上游非零 handle 只清本地槽、不删全局账本） |
| D5 | 壳 `hier=false` 迟到 leaf 响应按 `got.handle == aborted_handle_ \|\| classify_handle==Late` 丢弃不抛（置 `tick()` ③ `complete_from_leaf` 之前，覆盖 role 4 上游持 `H_old` 仍在账本例） |
| D6 | 参考模块 reset = 初始态（`mem_` 清空、计数/状态复位、`WriteThenRead`/`SpontaneousCounter` 复位后重发）；仅支持整树复位（`config.hierarchical == false` ⇒ 抛 `TlmUnitBoundaryError`）；`WriteThenReadUnit` 阶段守卫（`hasActiveLocalTxn` + `saved_cmd`/`completion_ctx` 匹配）；`MemoryUnit` reset 释放 `pending_` |
| D7 | `beginSelfTxn` 对 `type_id > 255` fail-loud |
| D8 | 覆写 `TlmUnitPacketShell::do_reset` 并同步 `include/core/AGENTS.md:60-61` + `openspec/specs/tlm-unit-assembly-surface/spec.md:351,353`（LEAF-SHELL-08）delta + `docs/architecture/19-…:158` 指针 |

## 5. 与任务层的衔接 / 执行纪律

- **串行执行**：builder P0 逐 change 生成 `openspec/changes/<name>/proposal.md` → 实施 → verifier → 归档，**再启动下一个 change**（同时刻 active ≤ 1，满足 AGENTS.md OpenSpec Proposed ≤3 上限）；C1→C2→C3→C4 顺序。
- **C1 先行理由**：C1 是 reset 契约完整性修复（含 shell 在途复位卡死、端口队列/账本残留、参考模块 reset），且 C2/C3 共享 `tlm_unit.hh`/端口头/examples/guide。
- **C1 的 delta 同批落**：`tlm-unit-assembly-surface`（LEAF-SHELL-08 修订）+ `tlm-unit-packet-plane`（reset/排空 + D5 丢弃判据与 ADR-X.25 D25-3 衔接）+ `include/core/AGENTS.md:60-61` + `docs/architecture/19-…:158` 指针 —— 不得留给 C4。
- **C4 的独立提交**：I8（spec）、I9（ADR 状态 + doc15/16 状态行）、I10（独立 format commit）、I11（docs/validation 索引 + AGENTS.md guide 指针 + 索引计数）各自独立 commit，不混功能 commit。
- **路由纪律**：实施中发现计划/决策偏差按 `implementation_gap` / `plan_drift` / `design_drift` 路由（builder 表）；不得在本批顺手改契约行为（无 latency/背压/retry、不动冻结面/23 ABI/TxnBlock 8 字段、`--list-types` 65）。
