---
name: cpptlm-doc-ref-and-gate-repair
priority: P0
phase: phase-12
category: governance
type: fix
状态: "✅ **已完成并归档**（2026-12-26 归档） · 原记录：✅ **已批准**（2026-12-26 · user 会话指令「切 planner 起草 objective → 起提案 → 立项」· metis gap 分析已内联完成（6 检查面落盘于本文件六段）· 待 rdd-builder P0 生成 openspec proposal）"
主题: 工程健康度与技术债治理 (Health / Debt Remediation)
依赖: ADR-DGPU-08
来源: 2026-12-25 全量健康检查（ctest 7 失败中的 3 条 + HEAD 同步面回归）
生成时间: 2026-12-26
---

# cpptlm-doc-ref-and-gate-repair: ADR 归档后的引用同步 + 契约闸变异目标修复

**主题**: 工程健康度与技术债治理 (Health / Debt Remediation)

## 架构依据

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

## 范围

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

## What Changes

| # | 变更 | 文件面 | 约束 |
|:--:|---|---|---|
| 1 | **4 处**（`docs/architecture/**` 下）`docs/adr/ADR-X.{1,7}-*.md` / `../adr/ADR-X.7-*.md` 引用 → `docs-archived/adr/ADR-X.{1,7}-*.md` | `docs/architecture/01-hybrid-architecture-v2.1.md`（1）· `docs/architecture/02-transaction-architecture.md`（1）· `docs/architecture/07-coherence-exploration-platform.md`（1）· `docs/architecture/cep/stub-cache-core.md`（1，裸提及） | **逐条实测目标存在**后改；⛔ 不得正则盲替换（`ADR-X.1` 是 `ADR-X.10`+ 的**前缀**）· ⛔ **不得改 `docs/adr/ADR-CEP-*`**（冻结面） |
| 2 | `scripts/test/docs_adr_index_check.sh` 的变异目标改为现存 `docs/adr/ADR-*.md` | `scripts/test/docs_adr_index_check.sh:188`、`:198` | 变异目标必须是 `docs/adr/` 下**未被归档**的 ADR；自测须复现「变异 3 ⇒ 红」 |
| 3 | 补 `cpptlm-tlm-unit-retire-poc` 独立验收报告 | `.rddf/reviews/cpptlm-tlm-unit-retire-poc-verify.md`（新建） | 三要素 + ≥400 字符；⛔ 不得写「已验证」而无证据 |
| 4 | `docs_sync_check.sh` `VIRTUAL_PATHS` 按需补条目 | `scripts/test/docs_sync_check.sh` | 仅当第 1 步触发「路径不存在」告警时才加 |

**不改**：`docs/adr/ADR-X-SUMMARY.md` · `docs/adr/README.md` · `docs-archived/adr/README.md`（HEAD 已改对）· 任何 ADR 正文。

## Acceptance

- [ ] **AC-1**：**`docs/architecture/**` 内对已归档 ADR 的旧路径引用 = 0** —— 取数（**精确文件名口径**，
      ⛔ 不得用 `ADR-X\.\(1\|7\)` 前缀式 —— 它会误命中 `ADR-X.10`/`ADR-X.12`~`ADR-X.25`）：
      `grep -rn 'docs/adr/ADR-X\.1-transaction-id\.md\|docs/adr/ADR-X\.7-transaction-handling\.md\|\.\./adr/ADR-X\.7-transaction-handling\.md' docs/architecture/`
      ⇒ **0 命中**（基线 4 处：`01:603` · `02:493` · `07:434` + `../adr/` 形式）。
- [ ] **AC-1b**：**CEP 冻结面零违规** —— 取数：`ctest --test-dir build -R 'cep_freeze_check'` → **Passed**
      （⛔ `docs/adr/ADR-CEP-00A:145` 等 7 处**保持不动** —— per ADR-GOV-01 D1「`ADR-CEP-*` 本版不适用」
      + F-7「CEP 冻结面 hash 管辖区 + 既有行零行数变化纪律」）。
- [ ] **AC-1c**：**历史载体零改写** —— 取数：
      `git diff --name-only | grep -E '^\.rddf/(reviews|improvements|state)/'` ⇒ **空**
      （`.rddf/reviews/**` 14 处 · `.rddf/improvements/**` 2 处 · `.rddf/state/trace/**` 3 处 **保持基线不动**）。
- [ ] **AC-2**：**4 处引用逐条指向实测存在的文件** —— 取数：AC-1 的 4 条原路径逐条 `test -f` 后的新路径
      （`docs-archived/adr/ADR-X.1-transaction-id.md` / `docs-archived/adr/ADR-X.7-transaction-handling.md`）为真。
- [ ] **AC-3**：`ctest --test-dir build -R 'cep_doc_ref_check'` → **Passed**（基线：Failed）。
- [ ] **AC-4**：`ctest --test-dir build -R 'docs_adr_index_check_selftest'` → **Passed**，且其输出中
      「变异 3(删索引行)应为红」一行为**红**（即判据① 恢复有牙），⛔ 不得出现 `sed: can't read`。
- [ ] **AC-5**：`ctest --test-dir build -R 'archive_verify_check'` → **Passed**（基线：Failed，
      报错为「归档 change 缺独立验收报告: cpptlm-tlm-unit-retire-poc」）。
- [ ] **AC-6**：`.rddf/reviews/cpptlm-tlm-unit-retire-poc-verify.md` 含「判据来源」+「判定」+「遗留」三要素，
      且去空白字符数 ≥ 400 —— 取数：`tr -d '[:space:]' < <file> | wc -c`。
- [ ] **AC-7**：`bash scripts/test/docs_sync_check.sh --strict` → rc=0（无新增路径失配）。
- [ ] **AC-8**：**零 ADR 正文 diff** —— 取数：`git diff --name-only | grep 'docs/adr/ADR-.*\.md$'` 输出为空
      （⛔ 引用方是 `docs/adr/ADR-CEP-*.md`，它**是** ADR 正文 ⇒ 该断言须限定为
      `grep -E 'docs/adr/ADR-(X|CEP|DGPU)[^/]*\.md$'` 后**逐条人工确认改动仅为路径字符串**）。

## Capabilities

- **新增**：无（本 change **零新增能力** —— 它只恢复既有闸的牙齿与既有引用的可达性）。
- **恢复**：`docs_adr_index_check_selftest` 的「判据① 有牙」· `archive_verify_check` 的归档验收证据链 ·
  `cep_doc_ref_check` 的引用可达性（1 处）。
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
