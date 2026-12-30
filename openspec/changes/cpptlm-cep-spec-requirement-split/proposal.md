# cpptlm-cep-spec-requirement-split

**ac_sharing**: full
**source_improvement**: cpptlm-cep-spec-requirement-split
**siblings**: []

## Why

**不做的代价**：① `cep_spec_strict_check` 持续 exit 2 ⇒ **CI 噪音 + 闸失效**；
② 更严重的是：毒化反查机制失效 ⇒ 本仓**无法证明严格校验真的在跑** ⇒
未来有人把一个 >500 字符的 Requirement 塞进 spec，**不会被发现**；
③ 「基线已红」是**累积性**的 —— 每加一份超长 spec，闸就离「完全失去判据力」更近一步。

**为什么不能「放宽阈值」**：阈值是 openspec CLI 的语义（owner 在仓外）⇒ 改它要么改 CLI（跨仓），
要么在本仓加豁免名单（**把真问题藏起来**）⇒ 否决。

**为什么不能「改闸的判据」**：闸的存在意义就是这条判据 ⇒ 改闸 = 摘掉牙齿 ⇒ 否决。

**为什么「只拆这 2 份」而不是「全仓扫一遍超长 Requirement」**：实测闸只报了 2 份 ⇒ 其余 149 份 spec 的
Requirement 正文都在阈值内 ⇒ 全仓扫描是**推测性工作**，而这 2 份是**实测证据** ⇒ 优先修有证据的。

**为什么必须逐条核对语义不变**：spec 是**契约载体** ⇒ 拆错的代价是「判据被悄悄改了」。
⇒ AC-3 要求**拆分前后 SHALL 条款集合逐条相等**（可机判：抽取所有 `SHALL`/`MUST` 行的规范化文本做集合比对）。

**为什么要在 change 里做而不是 architect**：这是**载体形态**变更，判据真源（ADR）**零改动** ⇒
按本仓的「真源 vs 附属」分层，spec 的载体归 builder change 的 delta carrier ⇒ ⛔ **planner 不手写 main spec**。
…

> 完整 Why 见 `.rddf/improvements/cpptlm-cep-spec-requirement-split.md`

## What Changes

**In Scope**:

- **In-Scope**：
  1. `openspec/specs/cep-channel-dependency-gate/spec.md` 的 `requirements[0]`：
     **把散文（示例 / 边界情形 / 解释）搬进 scenario**，使 Requirement 正文 ≤ 500 字符。
  2. `openspec/specs/cep-core-contracts/spec.md` 的 `requirements[15]`（`cep-flow-support-value-lock`）：同上。
  3. 拆分后**逐条核对判据语义不变**（Requirement 的 SHALL 条款集合逐字不变，散文只换载体）。
  4. `scripts/test/cep_spec_purpose_batch1_check.py` / `batch3_check.py`（实测 2 处 `TODO|TBD` 命中点在
     闸脚本自身）—— 若拆分后闸脚本的扫描口径需同步 ⇒ 同批改（⛔ 不得改闸的**判据**，只改**载体解析**）。
- **Out-Scope**：
  - ⛔ **不改 openspec CLI 的 500 字符阈值**（owner 在仓外）。
  - ⛔ **不改 `cep_spec_strict_check` 闸的判据逻辑**（⛔ 只让它从 exit 2 变成可判）。
  - ⛔ **不改任何 Requirement 的 SHALL 语义**（这是**载体形态**变更，不是契约变更）。
  - ⛔ **不动其余 149 份 spec**（本次只处理实测红了的 2 份）。
  - ⛔ **不改 `docs/adr/ADR-CEP-*.md`**（判据真源在 ADR，不在 spec 的散文措辞）。

### 关键场景

- **S1 `cep-channel-dependency-gate` req[0] 拆分**：GIVEN `openspec/specs/cep-channel-dependency-gate/spec.md` 的超长 `requirements[0]`，WHEN 把散文（示例 / 边界情形 / 解释）搬进 scenario 并留下单行为正文，THEN `openspec validate cep-channel-dependency-gate --strict` rc=0、不再出现 `Requirement text is very long (>500 characters)`。
- **S2 `cep-core-contracts` req[15]（`cep-flow-support-value-lock`）拆分**：GIVEN 同一 spec 的 `requirements[15]`，WHEN 同样拆分，THEN `openspec validate cep-core-contracts --strict` rc=0、该超长错误不出现。
- **S3 判据等价与场景守恒**：GIVEN 拆分前后的两份 spec，WHEN 抽取全部 `SHALL`/`MUST` 行的规范化文本做集合比对并统计 `#### Scenario:` 行数，THEN 差集为空且场景总数 ≥ 原值（不引入新的 SHALL、不丢场景）。
- **S4 严格闸恢复可判**：GIVEN 修后的 2 份 spec，WHEN `ctest --test-dir build -R cep_spec_strict_check` 与 `openspec validate --changes --strict`，THEN 前者 Passed 且第三段「毒化反查」为绿（⛔ 不得再因基线红 exit 2），后者 rc=0。
- **S5 零契约扩散与无回归**：GIVEN 改动范围，WHEN `git diff` 核对与全量 ctest 对账，THEN `docs/adr/` 零 diff、`scripts/test/cep_spec_purpose_batch*_check.py` 改动仅载体解析（阈值/判据未动）、失败条目集合 ⊆ 修复前的 7 条（预期 `cep_spec_strict_check` 移出 ⇒ ⊆ 6）。

**Out of Scope**:

- (no items specified)

## Capabilities

- **新增**：**无新增判据**（本 change **零契约变更** —— 只把散文从 Requirement 正文搬进 Scenario）。
- **恢复**：① `cep_spec_strict_check` 的**可判性**（从 exit 2 回到「能跑 + 能证明自己有牙齿」）；
- **澄清**：2 份 CEP spec 的 Requirement / Scenario 边界（此前「一条 Requirement 里塞了多个行为」）。

## Impact

- **正面**：
  - `cep_spec_strict_check` 转绿 ⇒ CI 失败集从 7 条降到 6 条。
  - **毒化反查机制恢复** ⇒ 本仓重新具备「严格校验没被绕过」的机器面。
  - 2 份 CEP spec 的**判据结构**变清晰（一条 Requirement = 一个行为）⇒ 下游读者少一次重读成本。
- **负面 / 风险**：
  - **拆分有可能改动判据语义**（最坏情形：把「两个行为」拆开后，其中一个的行为细节在搬迁中丢失）
    ⇒ AC-3（SHALL 集合等价）+ AC-4（场景数不减）是硬约束。
  - **Requirement 索引变化** ⇒ `requirements[0]` / `requirements[15]` 的编号会变 ⇒ 任何**引用了旧编号**的
    文档 / 脚本都需核对（⚠️ AC-2 的闸输出与验收报告须用**新编号**）。
  - `cep_spec_strict_check` 的「残余 R-6」（工具 major 漂移）**本 change 不解决** ⇒ 仍登记在 objective §11。
- **影响面**：`openspec/specs/` 2 份文件（载体形态）· 可能 2 个闸脚本（载体解析）。
  **零 ADR 变更** · **零判据语义变更** · **零生产代码变更**。

## Acceptance

- [ ] **AC-1**：**2 份 spec 的全部 Requirement 正文 ≤ 500 字符** —— 取数：
      `openspec validate cep-channel-dependency-gate --strict` 与 `openspec validate cep-core-contracts --strict`
      均 **rc=0**（或至少该「Requirement text is very long」错误不出现）。
- [ ] **AC-2**：`ctest --test-dir build -R cep_spec_strict_check` → **Passed**（基线：Failed / exit 2），
      且其输出**第三段「毒化反查」为绿**（即「变异 ⇒ 变红」被观察到，⛔ 不得是「前置不满足 ⇒ exit 2」）。
- [ ] **AC-3**：**SHALL 条款集合逐条等价** —— 取数：拆分前后从 2 份 spec 抽取的
      **所有 `SHALL` / `MUST` 行的规范化文本集合**逐条相等（差集为空）。⚠️ 若拆分引入**新的** SHALL
      （原文没有的）⇒ **判失败**（那是加了判据，不是搬载体）。
- [ ] **AC-4**：**场景总数不减少** —— 取数：拆分前后 `#### Scenario:` 行数 **≥** 原值
      （⛔ 减少 ⇒ 判据在拆分中丢失）。
- [ ] **AC-5**：**闸脚本的判据零变更** —— 取数：`git diff -- scripts/test/cep_spec_purpose_batch*_check.py`
      的改动**仅为载体解析**（⛔ 不得出现阈值常量变更 / 判据条件放宽）。
- [ ] **AC-6**：**ADR 零 diff** —— 取数：`git diff --name-only | grep 'docs/adr/'` 输出为空。
- [ ] **AC-7**：**ctest 无回归** —— 取数：全量 ctest 的失败条目集合 ⊆ 修复前的 7 条
      （**本 change 预期把 `cep_spec_strict_check` 从失败集移出** ⇒ 修复后失败集 ⊆ 6 条）。
- [ ] **AC-8**：`openspec validate --changes --strict` 仍 **valid** —— 取数：命令 rc=0。

