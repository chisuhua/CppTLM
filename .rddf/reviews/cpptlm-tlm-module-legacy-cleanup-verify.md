# 验收报告 — `cpptlm-tlm-module-legacy-cleanup`（ADR-X.19 A2）

> **change**：`openspec/changes/cpptlm-tlm-module-legacy-cleanup/`（`skip_specs: true` · 无 main-spec delta）
> **判据来源**：`openspec/changes/cpptlm-tlm-module-legacy-cleanup/proposal.md` 的 `## 验收标准`（AC-1~AC-11，对应 `.rddf/improvements/cpptlm-tlm-module-legacy-cleanup.md` A-1~A-15）+ `ADR-X.19` 2026-12-16 A2 SU（D1/D3/D4/D5 + V-1/V-2/V-6/V-7/V-8/V-9/V-5'）+ `ADR-X.7` 2026-12-16 SU + `ADR-X.20` D2/D3/V-14/V-17。
> **实现 commit**：`f76e1852`（主体：删 TLMModule + FragmentBuffer + 测试迁移 + 文档）· `3ed95ee1`（文档措辞：去裸 `P3.2` 标签，修 `cep_docs_sync_check` 假红）；ADR 修订 commit `68f9f5f7`。
> **验收人**：verifier（本地验收；`iteration.json` 无该 change 条目 ⇒ `rdd-verifier` skill 前置未触发，走内置 1–5 步）· **日期**：2026-12-16 · **已用轮次**：1 / 3

## 一、结论

**AC-1 ~ AC-10 全部通过；AC-11 = 归档后收口项（architect 追加 `ADR-X.20` V-14 SU + improvement 状态回填）。** 无失败项，可归档。

## 二、逐条判定（每条含工具证据）

| AC | 判据 | 取证命令 / 实测 | 判定 |
|---|---|---|---|
| **AC-1** | `tlm_module.hh` 不存在；grep 引用 = 0 | `test ! -e include/core/tlm_module.hh` → OK；`grep -rn "tlm_module\.hh\|TLMModule\|g_sub_tid\|create_sub_transaction" include src test examples` → **0 行** | ✅ |
| **AC-2** | 不新增 `create_sub_transaction`；`g_sub_tid` 全树 0；唯一 `allocate_handle()` 定义 | `grep -rn "create_sub_transaction" include src test examples` → 0；`grep -rn "g_sub_tid" include src test` → 0；`grep -rn "uint64_t allocate_handle()" include \| wc -l` → **1** | ✅ |
| **AC-3** | 测试迁移不降判别力 | `./build/bin/cpptlm_tests "[tlm_unit]" -r compact` → **All tests passed (1436 assertions in 166 test cases)**（含 `A-6④` 文件不存在 + 全树无 `g_sub_tid` + 唯一分配器扫描；`A-31③` ×2 迁到 `TransactionTracker::split_transaction`，保留 InLedger/父子关联/20000 边界不撞号/水位 `<= issued_before+2`）；`./build/bin/cpptlm_tests "Fix*" -r compact` → 3 cases / 13 assertions（Fix1 4 条 / Fix2 / Fix3 5 条 = child != 0 / != parent / get_transaction_id / child_block.parent / contains） | ✅ |
| **AC-4** | `T12.7`（TransactionAction 枚举）仍绿 | `./build/bin/cpptlm_tests "*T12*" -r compact` → **All tests passed (13 assertions in 3 test cases)**（T12.3 / T12.4 / T12.7） | ✅ |
| **AC-5** | T12.5/T12.6 已不存在；Fix1/2/3 各 ≥1 REQUIRE；T12.3 标题不含 TLMModule | `grep -n "TEST_CASE" test/test_p3_2_tlm_integration.cc` → 仅 T12.3（CrossbarTLM Setup）/ T12.4 / T12.7；`grep -n "T12\.5\|T12\.6\|TLMModule" test/test_p3_2_tlm_integration.cc` → 0；`Fix*` 全绿 | ✅ |
| **AC-6** | `FragmentBuffer` 移除；`TransactionInfo`/`TransactionAction` 保留；`Packet::is_fragmented`/`get_group_key` 保留并登记孤儿；5 ADR SU + SUMMARY 摘要行（无 SU 段） | `grep -rn "FragmentBuffer" include` → 0；`include/core/sim_object.hh:32/39` 仍有 `TransactionAction`/`TransactionInfo`；`include/core/packet.hh:146/156` 仍有 `is_fragmented`/`get_group_key`；`design.md §3` 孤儿清单 4 项；X.1/X.3/X.6/X.7/X.8 各含 `2026-12-16` SU（各 1 处）；`grep -c "^## Status Update" docs/adr/ADR-X-SUMMARY.md` → **0**（SUMMARY 按 v8.0 纪律只更新摘要行 `:35`/`:503`） | ✅ |
| **AC-7** | `docs/architecture/02` 无残留；ONBOARDING / include/core/AGENTS.md 改写 | `grep -rn "TLMModule\|create_sub_transaction\|g_sub_tid" docs/architecture/02-transaction-architecture.md` → 0；`grep -n "tlm_module" docs/ONBOARDING.md include/core/AGENTS.md` → 0；`docs_sync_check.sh --strict` rc=0；`agents_md_lint.py --all --strict` rc=0 | ✅ |
| **AC-8** | 构建/测试全绿 + 闸通过 | `./build.sh`（`ninja -C build -j3`）→ 成功链接 `cpplm_tests`；定向测试全绿（见 AC-3/4）；**全量 ctest** = 254/255 Passed（唯一失败 `#99 cep_docs_sync_check` 因 change 文档裸 `P3.2` 标签 ⇒ `3ed95ee1` 修措辞后 `ctest -R '^cep_docs_sync_check$'` → **Passed**）；`rddf_stage_gate.sh` rc=0；`cep_registry_baseline_check.py` rc=0（active=2 与 KPI 2/3 一致）；`openspec validate cpptlm-tlm-module-legacy-cleanup --strict` valid；`archive_verify_check.sh` rc=0（归档前 65 份） | ✅ |
| **AC-9** | 无新增自由函数/API；Phase8TestTLM 派生 SimObject；孤儿清单落盘 | `test/test_phase8_performance_stress.cc:16` = `class Phase8TestTLM : public SimObject`（仅 `tick()`，无 `onTransactionHop`/`hop_count`/`using`）；`design.md §3` 含孤儿 API 清单；`grep` 无 `create_sub_transaction` | ✅ |
| **AC-10** | openspec validate 通过；03/04/11 残留登记确认；`<map>` 保留；KPI 回填一致 | `openspec validate ... --strict` → valid（skip_specs info）；`ADR-X.19` 仍登记 `docs/architecture/03/04/11` 残留为范围外（`grep "class ...V2 : public TLMModule"` 命中 03/04/11 但属登记范围外）；`include/core/sim_object.hh:15` `#include <map>` 仍在；KPI 活口径 active=2 → 2/3 全部同步（P-5 通过） | ✅ |
| **AC-11** | 归档后 architect 追加 `ADR-X.20` SU 记 V-14 仓级② 闭环（并记 B 空间退役取代「并存登记」行）；improvement 状态回填 | 归档动作后执行（本报告归档时点尚未完成） | ⏳（归档后收口） |

## 三、回归与定向测试记录

- `[tlm_unit]`：166 cases / 1436 assertions 全绿
- `Fix*`（Fix1/Fix2/Fix3）：3 cases / 13 assertions 全绿
- `*T12*`（T12.3/T12.4/T12.7）：3 cases / 13 assertions 全绿
- `[pcie]`：453 cases / 36777 assertions 全绿
- `[e2e]`：159 cases / 7548 assertions 全绿
- `[module][group]`：23 cases / 139 assertions 全绿
- `[assembly-scope]`：20 cases / 128 assertions 全绿
- `[json-assembly]`：55 cases / 272 assertions 全绿
- 全量 `ctest --test-dir build -j2`：254/255（失败项 = `#99 cep_docs_sync_check`，文档措辞修复后单测通过 `ctest -R '^cep_docs_sync_check$'`）

## 四、遗留清扫

- 无新增 `.disabled` / 无 `TODO` / `FIXME` / 调试日志 / 被 skip 的测试；无未替换 mock。
- 移除项符合预期：`include/core/tlm_module.hh`、`FragmentBuffer`、`P3.2-T12.5` / `T12.6` 空壳测试；未触碰 `TransactionInfo` / `TransactionAction` / `Packet::is_fragmented` / `Packet::get_group_key`（登记为孤儿保留）。
- 既有债（本次不改）：`test/test_phase8_performance_stress.cc` 的 `T10.3` 零 `REQUIRE`（ADR-X.19 已登记另立 change）；`docs/architecture/02` 的 X.20 历史漂移（Bundle 字段旧名 / FragmentMapper / §6.4 身份复制）已由 review 判入 backlog；`ADR-X.19` H1 机器索引残留登记为归档后 SU 可选记录项。
- 诚实边界：全量 ctest 在文档措辞修复后未整体重跑（改动仅 2 行文档文本，影响面仅 `cep_docs_sync_check`；该测试已单独重跑通过；代码测试在修复前后均全绿）。

## 五、已用轮次

1 / 3（`RDDF_VERIFIER_MAX_LOOPS` 口径）。未触发返工/重试。

## 六、归档后收口补记（AC-11）

- 归档完成：`openspec/changes/archive/2026-12-16-cpptlm-tlm-module-legacy-cleanup/`（`openspec archive --yes --skip-specs`）。
- architect 已在 `ADR-X.20` 追加 2026-12-16 SU 记 V-14 仓级② 闭环并勾选 V-14（同时记 `ADR-X.7` SU 退役 `g_sub_tid{20000}` B 空间，取代 `:288/:303` 并存登记表述）。
- improvement `cpptlm-tlm-module-legacy-cleanup.md` 状态回填为「已实施并归档」；A-1~A-15 全部勾选；KPI 活口径 2/3 → 1/3 同步。
- **AC-11 判定：✅ 已收口**。
