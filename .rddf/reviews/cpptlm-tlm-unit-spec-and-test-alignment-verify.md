# Verification: cpptlm-tlm-unit-spec-and-test-alignment

- 日期: 2026-12-23
- 执行者: rdd-verifier 协议（rdd-builder P3 archive gate 触发；会话角色分区 = builder；`rddf rdd-verify --dry-run` → eligible 1 change）
- 判定: **PASS**（逻辑 AC-1 ~ AC-6 全部通过；context 拆出的 AC-1 ~ AC-23 共 23 条全部 pass）
- 已用轮次: 1 / 3
- 实现提交: `73c4ddcb`（branch `openspec/cpptlm-tlm-unit-spec-and-test-alignment`，基线 `cbf8f015`；分支提交 `83df64b0`(实现/scope 扩项) · `73c4ddcb`(tasks/plan 勾选收口)）
- Verdict cache: `/workspace/project/CppTLM/.rddf/state/verifier/.ac-verdict-cpptlm-tlm-unit-spec-and-test-alignment.json`（schema v3，含 `ac_fingerprint`；`--validate-cache-for-archive` → `{"complete": true, "problems": [], "schema_version": 3}`）

## 判据来源

1. `openspec/changes/cpptlm-tlm-unit-spec-and-test-alignment/proposal.md` 的 `## Acceptance`（AC-1 ~ AC-6，含 2026-12-23 user 裁决扩项的 AC-6 A-16 断言同步）。
2. `.rddf/improvements/cpptlm-tlm-unit-spec-and-test-alignment.md`（5 段 + AC-1~AC-6）。
3. `obj-tlm-unit-audit-closeout.md` §4 约束 6（共享门禁）。
4. `openspec/changes/cpptlm-tlm-unit-spec-and-test-alignment/design.md`（映射表 / diff 白名单 / A-16 扩项 §4.1）。

## 逐条判定与证据

### AC-1（A1 · delta + strict 收敛 + 语义保全）— PASS

- **change delta 校验**：`openspec validate cpptlm-tlm-unit-spec-and-test-alignment --strict` → `Change 'cpptlm-tlm-unit-spec-and-test-alignment' is valid`（rc=0）。
- **模拟归档合并**（`/tmp/opencode/sim_cl1` 副本 `openspec archive cpptlm-tlm-unit-spec-and-test-alignment --yes`）：`tlm-unit-port-consolidation: update` → `~ 1 modified`；5 份 TlmUnit main spec `openspec validate <cap> --type spec --strict --json` 均 `valid=true, issues=0`：
  `tlm-unit-assembly-surface` / `tlm-unit-kernel` / `tlm-unit-packet-plane` / `tlm-unit-poc-verification` / `tlm-unit-port-consolidation`。
- **ID/结构稳定**：合并后 spec 仍有 `### Requirement: tlm-unit-port-ownership-single-source`、`#### Scenario: POR-01 ……`、`#### Scenario: POR-02 ……`；每条 requirement 场景归属未变。
- **SHALL 语义保全**：`design.md` §2.2 映射表 9 行（missing=0），覆盖 AC-1 ①~⑦ 七条必备语义；delta 保留原 requirement ID + POR-01/POR-02 标题，正文瘦身、细则移入且 AND 判据。

### AC-2（A2 · `tlm-unit-port-consolidation` Purpose 正负断言）— PASS

- `sed -n '/^## Purpose/,/^## Requirements/p' openspec/specs/tlm-unit-port-consolidation/spec.md`：
  `Proposed` 计数 = 0；正向含 `ADR-X.21`（Accepted）与 `ADR-X.18`（Accepted）、M4（`cpptlm-tlm-unit-m4-boundary-single-entry`，2026-12-16）、M5（`cpptlm-tlm-unit-payload-type-validation`，2026-12-08）、M6（2026-12-18 user 裁决 **deferral**，显式接受、⛔ 非已实现）。
- 全文件：`grep -c 'Proposed' openspec/specs/tlm-unit-port-consolidation/spec.md` = 0。

### AC-3（A3 · `tlm-unit-poc-verification` Purpose 正负断言）— PASS

- Purpose 段：`Proposed` 计数 = 0；含 `ADR-X.18`（Accepted）。
- 全文件 `grep -c 'Proposed'` = 0；`git show cbf8f015 --stat -- openspec/specs/tlm-unit-poc-verification/spec.md` = `1 file changed, 1 insertion(+), 1 deletion(-)`（仅 Purpose 该行）。

### AC-4（A4 · V17-13 真断言 + 强制负例 + 标题/注释）— PASS

- `test/test_tlm_unit_poc_verification.cc` 匿名命名空间新增局部 helper `adr_status_line_section`（精确 `## Status` 标题行 → 段内首个非空行，遇下一 `## ` 止，`## Status Update` 不匹配）与 `adr_status_word_section`（VOCAB 9 词封闭词表，取行内最后命中词，同 `scripts/docs/gen_adr_index.py` §7.1/§7.2）。
- `V17-13` 断言 `adr_status_word_section(ADR-X.18) == "Accepted"`，标题为 `V17-13: ADR-X.18 状态为 Accepted（gate 已解除）`，保持 `[poc_ledger]` 标签。
- **强制负例**：① 将 Status 行末 `Accepted` 替换为 `Proposed` ⇒ `== "Proposed"`；② 追加 `## Status Update`（含 `Proposed -> Accepted`）⇒ 仍 `== "Accepted"`；缺失 `## Status` / 段内无内容行 / 无词表命中 / 仅 `## Status Update` ⇒ 返回 `""`（主断言 `REQUIRE_FALSE(status.empty())` 失败）。
- `TEST_CASE("V17-13` 行不含 `Proposed`；注释注明状态变更须同步本判据 + `docs/architecture/17-tlm-unit-poc-verification.md:537` 历史判据文本保留不改。
- 实跑：`./build/bin/cpptlm_tests "[poc_ledger]" -r compact` → `All tests passed (227 assertions in 6 test cases)`；`./build/bin/cpptlm_tests "[tlm_unit]" -r compact` → `All tests passed (2742 assertions in 272 test cases)`。

### AC-5（共享门禁）— PASS

- 定向/横向实跑（worktree Release build，补入 gitignored archive 与示例二进制后）：
  - `[tlm_unit]` → `All tests passed (2742 assertions in 272 test cases)`；
  - `[pcie]` → `All tests passed (36777 assertions in 453 test cases)`；
  - `[cep]` → `All tests passed (14414 assertions in 666 test cases)`；
  - `[dgpu_soc_timing]` → `All tests passed (12024 assertions in 37 test cases)`；
  - `[simmodule],[chstream],[phase6]` → `All tests passed (443 assertions in 102 test cases)`。
- **Debug+ASan**（`build-asan` 增量构建，临时同步分支 2 个测试文件后运行，验后已恢复主仓测试文件）：
  `ASAN_OPTIONS=detect_leaks=1 ./build-asan/bin/cpptlm_tests "~[vram_ctrl]" -r compact` → `All tests passed (889040 assertions in 2849 test cases)`；`ERROR: AddressSanitizer` = 0；`port_manager.hh` 帧 = 0；`SUMMARY: AddressSanitizer: 261066 byte(s) leaked in 1667 allocation(s)` = 既有基线（rc=1 仅基线泄漏汇总）。
- **冻结面**：`git diff --name-only cbf8f015..HEAD -- include src docs/adr docs/architecture` 为空（4 冻结头 + 23 ABI + `TxnBlock` 8 字段 + `tlm_unit_codec.hh` 身份语义零 diff）。
- **类型表**：`./build/bin/cpptlm_sim --list-types --json` → `count=65`。
- **文档三闸**（worktree；补入 gitignored `openspec/changes/archive/` 后）：
  - `bash scripts/test/docs_index_consistency_check.sh` → rc=0；
  - `bash scripts/test/docs_sync_check.sh --strict` → rc=0；
  - `bash scripts/test/markdown_link_check.sh` → rc=0（总扫描 741 链接，0 失效）。

### AC-6（收口卫生 + diff 白名单）— PASS

- **A-16 断言同步（scope 扩项，2026-12-23 user 裁决）**：`test/test_tlm_unit_kernel.cc:877` 断言 `docs/architecture/02-transaction-architecture.md` 含当前文案 `P1 契约层已实施`（`TxnBlock` 断言保留）；`[tlm_unit]` 272 cases 全绿（修复前基线 1 failed）。
- **归档前 diff 白名单**：`git diff --name-status cbf8f015..HEAD` 仅 6 文件：
  `.rddf/plans/cpptlm-tlm-unit-spec-and-test-alignment.md` · `openspec/changes/cpptlm-tlm-unit-spec-and-test-alignment/{design,proposal,tasks}.md` · `test/test_tlm_unit_kernel.cc` · `test/test_tlm_unit_poc_verification.cc`；
  基线 `cbf8f015` 含 change delta spec + 2 份 main spec Purpose 两行；`docs/adr/**`、`docs/architecture/**`、`include/**`、`src/**`、其它 main spec 零改动。
- **归档后复验**：模拟合并验证 5 份 TlmUnit main spec `valid=true, issues=[]`；正式归档（`openspec/changes/archive/2026-12-23-cpptlm-tlm-unit-spec-and-test-alignment/`）后主仓复跑 `openspec validate <5 specs> --type spec --strict` 全部 rc=0（`tlm-unit-port-consolidation` requirement 正文 ≤500 字符由 validator 判定通过）。
- **遗留清扫**：diff 新增测试行无 `TODO` / `FIXME` / 临时日志 / 注释掉代码 / skip 测试 / 未替换 mock（`grep` 命中 0）。

## 失败项与路由建议

- 无失败项。

## 已用轮次

1 / 3（`RDDF_VERIFIER_MAX_LOOPS=3`）
