## Tasks

> **配套**: `.rddf/plans/cpptlm-doc-ref-and-gate-repair.md`（TDD 5 步实施计划）· `proposal.md`（判据真源，8 条 AC）
> **objective**: `objective-cpptlm-health-remediation` §5 · **波次**: W1 · **优先级**: P0
> **纪律**: 每条 task 的完成以 **AC 的取数命令实测输出**为准，⛔ 不得以「已改」自证。

### T-1 · 建立失败基线并修正 11 处 ADR-X.1 / ADR-X.7 活引用

- [x] **T-1.1** 取失败基线（**精确文件名口径**；⛔ 禁 `ADR-X\.\(1\|7\)` 前缀式 —— 会误命中 `ADR-X.10`~`ADR-X.25` ⇒ 110 处假命中）：
      `grep -rn 'docs/adr/ADR-X\.1-transaction-id\.md\|docs/adr/ADR-X\.7-transaction-handling\.md\|\.\./adr/ADR-X\.7-transaction-handling\.md' docs/architecture/` ⇒ 期望 **4 处命中**
- [x] **T-1.2** 逐条实测 **4 处**的新目标路径存在（`test -f docs-archived/adr/ADR-X.1-transaction-id.md` / `docs-archived/adr/ADR-X.7-transaction-handling.md`）⇒ 记录实测结果
- [x] **T-1.3** 取 ctest 基线：`ctest --test-dir build -R 'cep_doc_ref_check'` ⇒ 期望 **Failed**
- [x] **T-1.4** 逐条修正 **4 处**引用（⛔ 禁正则盲替换；⛔ 只改路径字符串，不改同行的其它文字；⛔ **不改 `docs/adr/ADR-CEP-*`** 的 7 处 —— CEP 冻结面，per ADR-GOV-01 D1）
- [x] **T-1.5** 复跑 T-1.1 的 grep ⇒ **0 命中**
- [x] **T-1.6** 复跑 T-1.3 的 ctest ⇒ **Passed**
- [x] **T-1.7** 逐行人工确认 `git diff -- docs/adr/` 的改动**为空**（AC-8 · 本 change 不改任何 ADR 正文）
- [x] **T-1.8** `ctest --test-dir build -R 'cep_freeze_check'` ⇒ **Passed**（AC-1b · CEP 冻结面零违规）
- [x] **T-1.9** `git diff --name-only | grep -E '^\.rddf/(reviews|improvements|state)/'` ⇒ **空**（AC-1c · 历史载体零改写）

### T-2 · 修复 `docs_adr_index_check.sh` 的变异目标（恢复「判据① 有牙」）

- [x] **T-2.1** 取失败基线：`ctest --test-dir build -R 'docs_adr_index_check_selftest'` ⇒ 期望输出**同时**含 `sed: can't read` 与「变异 3 … 判据① 无牙」
- [x] **T-2.2** 选定一个**当前存在于 `docs/adr/` 的 ADR** 作为变异目标（⛔ 不得用已归档的 `ADR-DGPU-01-*.md`）
- [x] **T-2.3** 改 `scripts/test/docs_adr_index_check.sh:188`（sed 源文件路径）
- [x] **T-2.4** 改 `scripts/test/docs_adr_index_check.sh:198`（行首匹配正则，与 T-2.2 同一个 ADR）
- [x] **T-2.5** 复跑 T-2.1 的 ctest ⇒ **Passed** 且「变异 3」为**红**、**无** `sed: can't read`
- [x] **T-2.6** 确认该脚本的**判据逻辑零变更**（⛔ 只换被操作的 ADR 名）

### T-3 · 补 `cpptlm-tlm-unit-retire-poc` 独立验收报告

- [x] **T-3.1** 取失败基线：`ctest --test-dir build -R 'archive_verify_check'` ⇒ 期望含「✗ 归档 change 缺独立验收报告: cpptlm-tlm-unit-retire-poc」
- [x] **T-3.2** 实测退役正确性：`include/poc/` + `src/poc/` 不存在 · `openspec/specs/` 内无 `include/poc` 残留引用 · `cpptlm_poc` target 不在 `test/CMakeLists.txt`
- [x] **T-3.3** 新建 `.rddf/reviews/cpptlm-tlm-unit-retire-poc-verify.md`，含「判据来源」+「判定」+「遗留」三段
- [x] **T-3.4** **显式声明「事后追认」性质**（证据取自 2026-12-25 健康检查实测，⛔ 不得伪装成 2026-12-24 归档当时）
- [x] **T-3.5** 实测去空白长度 ≥ 400：`tr -d '[:space:]' < .rddf/reviews/cpptlm-tlm-unit-retire-poc-verify.md | wc -c`
- [x] **T-3.6** 复跑 T-3.1 的 ctest ⇒ **Passed**

### T-4 · 收口验证

- [x] **T-4.1** `ctest --test-dir build -R 'cep_doc_ref_check|docs_adr_index_check_selftest|archive_verify_check'` ⇒ **三条全 Passed**
- [x] **T-4.2** `bash scripts/test/docs_sync_check.sh --strict` ⇒ rc=**0**（若报路径不存在 ⇒ 按 VIRTUAL_PATHS 机制加条目，⛔ 不删文档段落）
- [x] **T-4.3** `git diff --name-only | grep -E '^src/|^include/'` ⇒ **空**（零源码改动）
- [x] **T-4.4** `git diff --name-only | grep 'docs/adr/ADR-(X\|CEP\|DGPU)'` 的每一处**逐行确认**为路径字符串改动（AC-8）
- [x] **T-4.5** 单一 commit（≤ 30 行改动）· commit message 标注 `fix(docs):` + change 名
- [x] **T-4.6** 提案的 **AC-1 ~ AC-8** 逐条勾选（每条附取数命令的实测输出）
