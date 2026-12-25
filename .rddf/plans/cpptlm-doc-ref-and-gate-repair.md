# cpptlm-doc-ref-and-gate-repair: 实施计划

> **配套**: [`openspec/changes/cpptlm-doc-ref-and-gate-repair/`](../openspec/changes/cpptlm-doc-ref-and-gate-repair/)
> **单一真相源**: `openspec/changes/.../tasks.md`（plan 仅为执行入口，不同步覆盖 tasks.md）
> **生成时间**: 2026-12-26 · **生成方式**: rdd-builder P1（TDD 5 步结构）
> **关联 objective**: `objective-cpptlm-health-remediation` §5 · W1-C1
> **波次**: W1（同步面回归）· **优先级**: P0 · **预计步数**: 4 个 work unit

---

## Goal（目标）

修复 HEAD `0de9f4c9`（ADR-X.1 / ADR-X.7 归档）引入的**引用同步面回归**，并恢复 2 个契约闸的牙齿：

1. **11 处活引用**从 `docs/adr/ADR-X.{1,7}-*.md` 改指 `docs-archived/adr/ADR-X.{1,7}-*.md`（逐条实测目标存在后改）。
2. **`scripts/test/docs_adr_index_check.sh:188/:198`** 的**变异目标**从已归档的 `ADR-DGPU-01-*.md`
   改为**当前存在于 `docs/adr/` 的 ADR** ⇒ 恢复「变异 3（删索引行）⇒ 红」。
3. **补 `cpptlm-tlm-unit-retire-poc` 的独立验收报告**（`.rddf/reviews/cpptlm-tlm-unit-retire-poc-verify.md`）
   ⇒ 满足 `archive_verify_check` 的形态闸（判据来源 + 判定 + 遗留 · 去空白 ≥400 字符）。

**完成定义（DoD）**：

1. ✅ proposal 的 **AC-1 ~ AC-8** 全部勾选（每条有取数命令的实测输出）
2. ✅ `ctest -R 'cep_doc_ref_check|docs_adr_index_check_selftest|archive_verify_check'` **三条全绿**（基线：3 Failed）
3. ✅ `bash scripts/test/docs_sync_check.sh --strict` rc=0
4. ✅ **零 ADR 正文决策变更**（diff 逐行确认为路径字符串改动）
5. ✅ 零源码改动（`src/` + `include/` diff 为空）

---

## 关键约束（设计要点摘要）

| 约束 | 来源 | 影响 |
|------|------|------|
| **逐条实测目标存在** | AC-1 / AC-2 | ⛔ **不得正则盲替换** —— `ADR-X.1` 不是 `ADR-X.10`+ 的前缀，且 `docs/adr/ADR-DGPU-06/08/09` 的归档路径与 `ADR-X.*` 不同 |
| **零 ADR 正文决策变更** | AGENTS.md「ADR 不可变」 | 改的是**引用方**的路径字符串，⛔ 不改被引用的 ADR 内容 |
| **历史快照不得改写** | 真源原则 | ⛔ `docs/archive/**` · `docs/superpowers/plans/**` · `.rddf/reviews/**` 历史留痕 · `.rddf/state/trace/**` **不在本 change 范围** |
| **变异目标必须现存** | AC-4 | 变异目标必须是 `docs/adr/` 下**未被归档**的 ADR；⛔ 不得用刚归档的 |
| **验收报告须诚实标注追认性质** | AC-6 | 本报告是**事后追认**（证据强度弱于当时验收）⇒ **必须显式声明**，⛔ 不得伪装成当时验收 |
| **不改闸的判据** | 改进的 Out-Scope | 只改**变异目标**（载体），⛔ 不改 `docs_adr_index_check.sh` 的判据逻辑 |
| **`docs_sync_check.sh` VIRTUAL_PATHS** | AGENTS.md | 若路径修正触发「路径不存在」告警 ⇒ 按 VIRTUAL_PATHS 机制加条目（**不是**删段落） |

---

## Work Units（TDD 5 步）

> **TDD 5 步 canonical markers**（per `rdd-doctor` `plan-tdd` check — for `execute` skill compatibility）:
> 1. **Write the failing test**
> 2. **Run test to verify it fails**
> 3. **Write minimal implementation**
> 4. **Run test to verify it passes**
> 5. **Defer commit**

### WU-1 · 建立失败基线 + 引用修正

**Files**:
- `docs/architecture/01-hybrid-architecture-v2.1.md`
- `docs/architecture/02-transaction-architecture.md`
- `docs/architecture/07-coherence-exploration-platform.md`
- `docs/architecture/cep/stub-cache-core.md`
（⛔ **`docs/adr/ADR-CEP-*` 的 7 处不在范围** —— CEP 冻结面，per ADR-GOV-01 D1）

**Steps**:

1. **Write the failing test** —— 建立可复跑的失败判据（**不改闸脚本**，用命令口径）：
   ```bash
   # ⚠️ 精确文件名口径 —— ⛔ 不得用 'ADR-X\.\(1\|7\)' 前缀式（它会误命中 ADR-X.10/12/15/16/17/18/20/25 ⇒ 110 处假命中）
   grep -rn 'docs/adr/ADR-X\.1-transaction-id\.md\|docs/adr/ADR-X\.7-transaction-handling\.md\|\.\./adr/ADR-X\.7-transaction-handling\.md' \
     docs/architecture/   # 期望：改动前 = 4 处命中；改动后 = 0
   ```
   并对每条命中**逐条实测**其新目标路径存在（`test -f docs-archived/adr/ADR-X.1-transaction-id.md` 等）。
   ⛔ **不改 `docs/adr/ADR-CEP-*`**（CEP 冻结面 + ADR-GOV-01 D1）⇒ 该处 7 处引用**保持不动**。
2. **Run test to verify it fails** —— 运行上面的 grep，确认 **4 处命中**（即当前状态为「红」）。
   同时记录 ctest 基线：`ctest --test-dir build -R 'cep_doc_ref_check'` → **Failed**。
3. **Write minimal implementation** —— 逐条把 **4 处**引用的路径改为 `docs-archived/adr/...`（⛔ 不动 CEP 侧 7 处）。
   ⚠️ 逐条改、逐条确认（⛔ 不做全局正则替换；⛔ 不改该行之外的任何文字）。
4. **Run test to verify it passes** —— 重跑 grep ⇒ **0 命中**；
   `ctest --test-dir build -R 'cep_doc_ref_check'` → **Passed**。
5. **Defer commit** —— 本 work unit 的改动**不单独 commit**（与 WU-2/3 合成一个 commit，per「改动最小化」+ 可评审粒度）。

### WU-2 · 修复 `docs_adr_index_check.sh` 的变异目标

**Files**:
- `scripts/test/docs_adr_index_check.sh`（`:188` 的变异目标 + `:198` 的匹配正则）

**Steps**:

1. **Write the failing test** —— 失败判据 = ctest 条目本身：
   ```bash
   ctest --test-dir build -R 'docs_adr_index_check_selftest'
   ```
   期望当前输出含 `✗ 变异 3(删索引行)应为红,实为绿 ⇒ 判据① 无牙` 与 `sed: can't read`。
2. **Run test to verify it fails** —— 确认上述两行**同时出现**（即「闸无牙」已被证实）。
3. **Write minimal implementation** ——
   - `:188` 的 `sed 's/ADR-TEST-01/X/' "$BASE/m2/docs/adr/ADR-DGPU-01-callback-worker-replaces-detached-threads.md"`
     ⇒ 改为一个**当前存在于 `docs/adr/`** 的 ADR（⛔ 不得用已归档的）；
   - `:198` 的 `re.sub(r"^\| \[ADR-DGPU-01-[^\n]*\n", ...)` ⇒ 同步改为同一个 ADR 的**行首匹配**；
   - ⛔ **不改该脚本的判据逻辑**（只换被操作的 ADR 名）。
4. **Run test to verify it passes** —— `ctest --test-dir build -R 'docs_adr_index_check_selftest'` → **Passed**，
   且其输出中「变异 3」一行为**红**、**无** `sed: can't read`。
5. **Defer commit** —— 同 WU-1。

### WU-3 · 补 `cpptlm-tlm-unit-retire-poc` 独立验收报告

**Files**:
- `.rddf/reviews/cpptlm-tlm-unit-retire-poc-verify.md`（新建）

**Steps**:

1. **Write the failing test** —— 失败判据：
   ```bash
   ctest --test-dir build -R 'archive_verify_check'
   # 期望当前：✗ 归档 change 缺独立验收报告: cpptlm-tlm-unit-retire-poc
   ```
2. **Run test to verify it fails** —— 确认该行**出现**。
3. **Write minimal implementation** —— 新建验收报告，须满足 `archive_verify_check.sh` 的形态闸：
   - 含「**判据来源**」段
   - 含「**判定**」段
   - 含「**遗留**」段
   - 去空白字符数 ≥ **400**
   - **⚠️ 必须显式声明「事后追认」性质**（本报告的证据取自 2026-12-25 健康检查的实测，
     而非 2026-12-24 归档当时）⇒ ⛔ 不得伪装成当时验收
   - **判据内容**：退役正确性 = `include/poc/` + `src/poc/` 已删 · `openspec/specs/` 内无 `include/poc` 残留引用
     · `cpptlm_poc` target 已不在 `test/CMakeLists.txt`（逐条实测后写入）
4. **Run test to verify it passes** —— `ctest --test-dir build -R 'archive_verify_check'` → **Passed**。
5. **Defer commit** —— 同 WU-1。

### WU-4 · 收口验证（3 条闸 + 文档同步 + 零 diff 断言）

**Files**: （无新增；只跑验证）

**Steps**:

1. **Write the failing test** —— 收口判据 = 组合命令：
   ```bash
   ctest --test-dir build -R 'cep_doc_ref_check|docs_adr_index_check_selftest|archive_verify_check'
   bash scripts/test/docs_sync_check.sh --strict
   git diff --name-only | grep -E '^src/|^include/'   # 期望：空
   ```
2. **Run test to verify it fails** —— 本 work unit 开始时，前 3 条闸**已**在 WU-1~3 转为绿
   ⇒ 记录「改动前 = 3 Failed」的基线已在 WU-1~3 取证。
3. **Write minimal implementation** —— 若 `docs_sync_check.sh --strict` 报「路径不存在」⇒
   按 AGENTS.md 的 VIRTUAL_PATHS 机制在 `scripts/test/docs_sync_check.sh` 加条目（**不是**删文档段落）。
4. **Run test to verify it passes** ——
   - 3 条 ctest 全 **Passed**
   - `docs_sync_check.sh --strict` rc=**0**
   - `git diff --name-only | grep -E '^src/|^include/'` 为**空**
   - `git diff --name-only | grep -E 'docs/adr/ADR-(X|CEP|DGPU)'` 的每一处**逐行人工确认**为路径字符串改动
5. **Defer commit** —— **本 work unit 结束时**统一 commit（单 commit，≤ 30 行改动）。

---

## Files（总览）

```
docs/architecture/01-hybrid-architecture-v2.1.md            (1 处路径)
docs/architecture/02-transaction-architecture.md             (1 处路径 · ../adr/ 形式)
docs/architecture/07-coherence-exploration-platform.md       (1 处路径)
docs/architecture/cep/stub-cache-core.md                     (1 处裸提及)
scripts/test/docs_adr_index_check.sh                         (2 处变异目标)
scripts/test/docs_sync_check.sh                              (条件性：VIRTUAL_PATHS)
.rddf/reviews/cpptlm-tlm-unit-retire-poc-verify.md           (新建)
```
⛔ **不在范围**：`docs/adr/ADR-CEP-00` / `ADR-CEP-00A` / `ADR-CEP-02` / `ADR-CEP-05`（7 处）——
   CEP 冻结面 hash 管辖区 + ADR-GOV-01 D1「`ADR-CEP-*` 本版不适用」⇒ **本仓不可改**。

---

## 风险与回退

| 风险 | 处置 |
|---|---|
| grep 口径误命中（`ADR-X.1` 是 `ADR-X.10`+`ADR-X.25` 的**前缀** ⇒ 假命中 110 处） | AC-1 用**完整文件名**锚定（`ADR-X\.1-transaction-id\.md` / `ADR-X\.7-transaction-handling\.md`）⇒ 实测 4 处 |
| 改动落到**历史快照**里 | 历史快照不在 Files 清单内 ⇒ 改不到；AC-1 的 grep 范围限定 `docs/ include/ src/ test/ openspec/specs/ .rddf/` 且排除 `docs-archived` |
| `docs_adr_index_check.sh` 的变异目标换成另一个 ADR 后，**变异 1/2** 的行为变化 | 变异 1/2 是「改 ADR 状态」与「加未登记 ADR」⇒ 与具体 ADR 无关 ⇒ 应仍成立；**实测确认**（AC-4 要求自测整体 Passed） |
| 补写的验收报告被读成「当时已验收」 | 报告首段**显式声明**「事后追认（2026-12-25 取证）」 |
| `archive_verify_check` 后续对**其它**归档 change 也报红 | 本 change 只补本 change 的报告；⛔ 不顺手动其它 change 的报告（越 scope） |
