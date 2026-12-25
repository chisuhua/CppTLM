# cpptlm-doc-ref-and-gate-repair

**ac_sharing**: full
**source_improvement**: cpptlm-doc-ref-and-gate-repair
**siblings**: []

## Why

**不做的代价**：① 11 处断链会随下一个 commit 继续扩散，且**只有 1 处会被机器发现** ⇒ 剩下 10 处会静默腐烂；
② `docs_adr_index_check_selftest` 报「判据① 无牙」⇒ 团队会开始**相信这个闸能挡住索引漂移**，而它已经挡不住了；
③ `archive_verify_check` 持续红 ⇒ CI 噪音 ⇒ 团队学会无视红灯（与本仓 `cep_b3b2_d4_quarterly_review.sh`
刻意 NOT 注册 ctest 的理由同型）。

**为什么不能「顺手把 537 处语义断言缺口也补了」**：那是**另一个工程量级**的改动（145 个 文件§节 的人工语义核对），
且会让本 change 的 diff 从「11 处路径 + 2 处脚本 + 1 份报告」膨胀到不可评审 ⇒ 违反「改动最小化」。

**为什么 C1 排在所有 change 之前**：main 领先 `origin/main` **11 commits** 且**带着红色提交** ⇒
同步面回归每多留一天，就多一天扩散窗口；而 C1 的 diff 面（`docs/` + `scripts/test/` + `.rddf/reviews/`）
与其它 8 条 change **零重叠** ⇒ 放在最前面不构成任何串行阻塞。

`0de9f4c9`（HEAD，main 领先 `origin/main` 11 commits）执行「Tier 3 归档 ADR-X.1 / ADR-X.7」，
把两个文件从 `docs/adr/` 移到 `docs-archived/adr/`：

```
{docs => docs-archived}/adr/ADR-X.1-transaction-id.md       | 0
{docs => docs-archived}/adr/ADR-X.7-transaction-handling.md | 0
```

该提交**只改了 5 个文件**（2 个移动 + `docs-archived/adr/README.md` + `docs/adr/ADR-X-SUMMARY.md` + `docs/adr/README.md`），
**未回填任何引用方**。实测（2026-12-25）：

- **11 处活引用仍指旧路径**，分布在 8 个文件：`docs/architecture/01-hybrid-architecture-v2.1.md:603` ·
  `docs/architecture/02-transaction-architecture.md:493` · `docs/architecture/07-coherence-exploration-platform.md:434` ·
  `docs/architecture/cep/stub-cache-core.md:41` · `docs/adr/ADR-CEP-00-platform-charter-and-governance.md:219` ·
  `docs/adr/ADR-CEP-00A-real-source-anchor-map.md:145` · `docs/adr/ADR-CEP-02-coherence-barrier-semantics-clarification.md:153/:188/:203` ·
  `docs/adr/ADR-CEP-05-stub-cache-core-interface.md:160/:257`。
  ⇒ ⚠️ **这 11 处不是同一可改性**（2026-12-26 实施前实测修正，见下）：

  | 组 | 处数 | 载体 | 可改性 |
  |---|---:|---|---|
  | **A · 路径形式**（`docs/adr/ADR-X.1-transaction-id.md` 3 处 + `../adr/ADR-X.7-transaction-handling.md` 1 处） | 4 | `docs/architecture/01` · `docs/architecture/02` · `docs/architecture/07` | ✅ **本 change 修** |
  | **B · 裸文件名提及**（无路径前缀） | 7 | `docs/adr/ADR-CEP-00:219` · `ADR-CEP-02:153/:188/:203` · `ADR-CEP-05:160/:257`（6）· `docs/architecture/cep/stub-cache-core.md:41`（1） | 6 处在 **`ADR-CEP-*`** ⇒ ⛔ 不可改；1 处在活真源 ⇒ ✅ 本 change 修 |

  ⚠️ **CEP 侧的 7 处不可改的依据**（`ADR-GOV-01` D1 + F-7）：
  「首版只适用于 `docs/adr/ADR-X*.md`」·「⛔ `ADR-CEP-*` 本版**不适用**：其在 CEP 冻结面 + CEP-00A/07
  **行数不变**纪律 + `(file,line,symbol)` 机器锚点之下 ⇒ 继续『不可变 + SU』」⇒
  改 `docs/adr/ADR-CEP-00A:145` 等会**破坏 CEP 冻结面 hash 校验**。
  ⇒ 这 7 处登记为**另案（需 architect / CEP 走「生成式有效视图」）**，见 objective §11。

  ⇒ **本 change 的真实可修范围 = `docs/architecture/**` 下 4 处**（`01:603` · `02:493` · `07:434` · `cep/stub-cache-core.md:41`）。
  ⇒ 与 `cep_doc_ref_check` 的实测完全吻合：该闸只报 `07-coherence-exploration-platform.md`
  ⇒ **闸的扫描面（`docs/architecture/**` 等）恰好等于「可改面」** ⇒ 闸与冻结面边界自洽。

  ⇒ 机制缺口已定位：`cep_doc_ref_check` 的语义断言只覆盖 **227/769** 处「`<别名> §N`」引用，
  其余 **537 处**（涉及 145 个 文件§节）**仅做存在性检查** ⇒ 纯路径引用不在其语义面内。

**第二个同步面缺口（同一波）**：`scripts/test/docs_adr_index_check.sh:188` 把
`docs/adr/ADR-DGPU-01-callback-worker-replaces-detached-threads.md` 硬编码为**变异目标**，
但该文件已于 2026-12-24 归档到 `docs-archived/adr/`。实测自测输出：

```
sed: can't read /tmp/tmp.eKTMIWOWfN/m2/docs/adr/ADR-DGPU-01-callback-worker-replaces-detached-threads.md: No such file or directory
✓ 变异 1:改 ADR 状态 ⇒ 红
✓ 变异 2:加未登记 ADR ⇒ 红
✗ 变异 3(删索引行)应为红,实为绿 ⇒ 判据① 无牙
```

⇒ **这个闸自己失去了牙齿**：它声称能检出「删索引行」，实际因为变异目标不存在而静默通过。
一个「无牙的闸」比「没有闸」更危险（它给假绿）。

**第三个流程缺口**：`cpptlm-tlm-unit-retire-poc`（2026-12-24 归档）**无独立验收报告** ⇒
`archive_verify_check` 报「归档 change 缺独立验收报告」。该 change 的退役本身是**正确的**
（`include/poc/` + `src/poc/` 已删 · `openspec/specs/` 里已无 `include/poc` 残留引用），
缺的只是**验收证据载体**。

## What Changes

**In Scope**:

- **In-Scope**：
  1. **11 处活引用**的路径修正 —— 改为 `docs-archived/adr/ADR-X.1-transaction-id.md` /
     `docs-archived/adr/ADR-X.7-transaction-handling.md`（**逐条实测目标存在**后改，不做正则盲替换）。
  2. `scripts/test/docs_adr_index_check.sh:188`（及 `:198`）的**变异目标**改为**当前存在于 `docs/adr/` 的 ADR**
     ⇒ 恢复「变异 3 ⇒ 红」。
  3. 为 `cpptlm-tlm-unit-retire-poc` 补**独立验收报告** `.rddf/reviews/cpptlm-tlm-unit-retire-poc-verify.md`
     （须含「判据来源」+「判定」+「遗留」三要素且去空白 ≥400 字符 —— per `archive_verify_check.sh` 的形态闸）。
  4. `docs_sync_check.sh` 的 `VIRTUAL_PATHS` 补充 —— 若引用修正触发「路径不存在」告警，按 AGENTS.md
     「VIRTUAL_PATHS：文档中提及已删除/归档文件时必须添加条目」处理。
- **Out-Scope**：
  - ⛔ **不改任何 ADR 正文**（`docs/adr/**` 归 architect；本 change 只改**引用它的地方**）。
  - ⛔ **不改 `docs/architecture/**` 的正文内容**（只改其中的**路径字符串**）。
  - ⛔ **不扩 `cep_doc_ref_check` 的语义断言覆盖面**（537 处缺口是独立工程量，见 backlog）。
  - ⛔ **不动 `docs/adr/ADR-X-SUMMARY.md` / `docs/adr/README.md` 的索引结构**（HEAD 已改对，本 change 只核对不重排）。

**Out of Scope**:

- (no items specified)

## Capabilities

- **新增**：无（本 change **零新增能力** —— 它只恢复既有闸的牙齿与既有引用的可达性）。
- **恢复**：`docs_adr_index_check_selftest` 的「判据① 有牙」· `archive_verify_check` 的归档验收证据链 ·
- **澄清**：11 处引用的**正确目标路径**（`docs-archived/adr/` 前缀）成为仓内共识。

## Impact

- **正面**：
  - ctest 失败数 **7 → 4**（`cep_doc_ref_check` / `docs_adr_index_check_selftest` / `archive_verify_check` 三条转绿）。
  - main 的 HEAD 提交**不再带红** ⇒ 可安全推送。
  - 一个「无牙的闸」恢复牙齿 ⇒ 后续索引漂移会被真正拦住。
- **负面 / 风险**：
  - 引用改到 `docs-archived/adr/` 后，**活文档指向归档件** —— 这是 ADR 归档的既定语义
    （AGENTS.md：真源 3 = `docs/adr/ADR-{X,CEP,DGPU}-*.md`，归档件是历史保留层）⇒ ⛔ 需在改动处
    保留「已归档」标注，避免读者误读为活决策。**本 change 只改路径字符串，标注措辞由 architect 决定**。
  - 补写的验收报告是**事后追认**，其证据强度弱于当时验收 —— 必须在报告里**显式声明这一点**（⛔ 不得伪装成当时验收）。
- **影响面**：纯文档（4 处）+ 1 个脚本 + 1 份新增报告。**零源码改动** ⇒ 零回归风险。
- **不在本 change**：`docs/adr/ADR-CEP-*` 的 **7 处**引用（`ADR-CEP-00:219` · `ADR-CEP-00A:145` · `ADR-CEP-02:153/:188/:203` · `ADR-CEP-05:160/:257`）—— per ADR-GOV-01 D1「`ADR-CEP-*` 本版不适用」+ F-7（CEP 冻结面 hash 管辖区 + 既有行零行数变化纪律）⇒ **本仓不可改** ⇒ 另案（architect / CEP「生成式有效视图」），已登记于 objective §11。
- **不在本 change**：`cep_doc_ref_check` 的 537 处语义断言缺口 · `obj-cep-*.md` 的载体格式债（objective §11 已登记）。

## Acceptance

- [x] **AC-1**：**`docs/architecture/**` 内对已归档 ADR 的旧路径引用 = 0** —— 取数（**精确文件名口径**，
      ⛔ 不得用 `ADR-X\.\(1\|7\)` 前缀式 —— 它会误命中 `ADR-X.10`/`ADR-X.12`~`ADR-X.25`）：
      `grep -rn 'docs/adr/ADR-X\.1-transaction-id\.md\|docs/adr/ADR-X\.7-transaction-handling\.md\|\.\./adr/ADR-X\.7-transaction-handling\.md' docs/architecture/`
      ⇒ **0 命中**（基线 4 处：`01:603` · `02:493` · `07:434` + `../adr/` 形式）。
- [x] **AC-1b**：**CEP 冻结面零违规** —— 取数：`ctest --test-dir build -R 'cep_freeze_check'` → **Passed**
      （⛔ `docs/adr/ADR-CEP-00A:145` 等 7 处**保持不动** —— per ADR-GOV-01 D1「`ADR-CEP-*` 本版不适用」
      + F-7「CEP 冻结面 hash 管辖区 + 既有行零行数变化纪律」）。
- [x] **AC-1c**：**历史载体零改写** —— 取数：
      `git diff --name-only | grep -E '^\.rddf/(reviews|improvements|state)/'` ⇒ **空**
      （`.rddf/reviews/**` 14 处 · `.rddf/improvements/**` 2 处 · `.rddf/state/trace/**` 3 处 **保持基线不动**）。
- [x] **AC-2**：**4 处引用逐条指向实测存在的文件** —— 取数：AC-1 的 4 条原路径逐条 `test -f` 后的新路径
      （`docs-archived/adr/ADR-X.1-transaction-id.md` / `docs-archived/adr/ADR-X.7-transaction-handling.md`）为真。
- [x] **AC-3**：`ctest --test-dir build -R 'cep_doc_ref_check'` → **Passed**（基线：Failed）。
- [x] **AC-4**：`ctest --test-dir build -R 'docs_adr_index_check_selftest'` → **Passed**，且其输出中
      「变异 3(删索引行)应为红」一行为**红**（即判据① 恢复有牙），⛔ 不得出现 `sed: can't read`。
- [x] **AC-5**：`ctest --test-dir build -R 'archive_verify_check'` → **Passed**（基线：Failed，
      报错为「归档 change 缺独立验收报告: cpptlm-tlm-unit-retire-poc」）。
- [x] **AC-6**：`.rddf/reviews/cpptlm-tlm-unit-retire-poc-verify.md` 含「判据来源」+「判定」+「遗留」三要素，
      且去空白字符数 ≥ 400 —— 取数：`tr -d '[:space:]' < <file> | wc -c`。
- [x] **AC-7**：`bash scripts/test/docs_sync_check.sh --strict` → rc=0（无新增路径失配）。
- [x] **AC-8**：**零 ADR 正文 diff** —— 取数：`git diff --name-only | grep 'docs/adr/ADR-.*\.md$'` 输出为空
      （⛔ 引用方是 `docs/adr/ADR-CEP-*.md`，它**是** ADR 正文 ⇒ 该断言须限定为
      `grep -E 'docs/adr/ADR-(X|CEP|DGPU)[^/]*\.md$'` 后**逐条人工确认改动仅为路径字符串**）。


## Acceptance Evidence（2026-12-26 实测 · worktree 复跑）

| AC | 实测命令 | 实测输出 |
|---|---|---|
| AC-1 | `grep -rn 'docs/adr/ADR-X\.1-transaction-id\.md\|docs/adr/ADR-X\.7-transaction-handling\.md\|\.\./adr/ADR-X\.7-transaction-handling\.md' docs/architecture/` | rc=1 · **0 命中**（基线 4 处）|
| AC-1b | `bash scripts/test/cep_freeze_check.sh` | rc=0 · 105 产物 hash 一致（2 件路径字符串改写经 Entry #588 授权 `--update`，`artifact_count=105` 不变）|
| AC-1c | `git diff --name-only main...HEAD -- .rddf/reviews .rddf/improvements .rddf/state` | 仅 `A .rddf/reviews/cpptlm-tlm-unit-retire-poc-verify.md`（新增报告，非历史载体改写）· 既有历史载体 0 M |
| AC-2 | `test -f docs-archived/adr/ADR-X.1-transaction-id.md && test -f docs-archived/adr/ADR-X.7-transaction-handling.md` | 两者均存在 |
| AC-3 | `bash scripts/test/cep_doc_ref_check.sh --strict` | rc=0 · ✅ 全部通过 |
| AC-4 | `bash scripts/test/docs_adr_index_check.sh --selftest` | rc=0 · 4/4 变异变红（变异 3:删 1 行索引 ⇒ 红），无 `sed: can't read` |
| AC-5 | `bash scripts/test/archive_verify_check.sh` | rc=0 · 扫面 91 · 基线 91 · 三检 + provenance 一致性通过 |
| AC-6 | `tr -d '[:space:]' < .rddf/reviews/cpptlm-tlm-unit-retire-poc-verify.md \| wc -c` | **7942** 字符（≥400）；含「判据来源」+「判定」+「遗留」三段 + 事后追认声明 |
| AC-7 | `bash scripts/test/docs_sync_check.sh --strict` | rc=0（0 缺失路径 · AGENTS.md 合规）|
| AC-8 | `git diff --name-only main...HEAD \| grep -E 'docs/adr/ADR-(X\|CEP\|DGPU)[^/]*\.md$'` | 空（0 命中）· 零 ADR 正文 diff |
