---
name: cpptlm-cep-spec-requirement-split
priority: P1
phase: phase-12
category: governance
type: fix
状态: "✅ **已完成并归档**（2026-12-31 归档） · 原记录：✅ **已批准**（2026-12-26 · user 会话指令「切 planner 起草 objective → 起提案 → 立项」· metis gap 分析已内联完成（6 检查面落盘于本文件六段）· 待 rdd-builder P0 生成 openspec proposal）"
主题: 工程健康度与技术债治理 (Health / Debt Remediation)
依赖: ADR-CEP-03, ADR-CEP-05
来源: 2026-12-25 全量健康检查（ctest `cep_spec_strict_check` Failed · 基线已红）
生成时间: 2026-12-26
---

# cpptlm-cep-spec-requirement-split: 拆分 2 份超长 CEP Requirement 使严格闸恢复可判

**主题**: 工程健康度与技术债治理 (Health / Debt Remediation)


## 架构依据

`openspec` 的 `--strict` 校验要求 **Requirement 正文 ≤ 500 字符**，且**示例与边界情形应放进 scenario**
（实测闸的原文：`Requirement text is very long (>500 characters). Move examples and edge cases into scenarios,
or split it into separate requirements that each state one behavior`）。

2026-12-25 全量 ctest 实测：**`cep_spec_strict_check` 红了**，且**基线本身已红** ⇒ 闸的第三段
「反向 fixture：影子根毒化一份本已绿的 spec」**前置不满足** ⇒ 闸以 exit 2 退出：

```
❌ cep-* 有 2 份 rc=1
    BADID=cep-channel-dependency-gate
      ISSUE=requirements[0]: Requirement text is very long (>500 characters). ...
    BADID=cep-core-contracts
      ISSUE=requirements[15]: Requirement text is very long (>500 characters). ...
✗ 前置不满足:基线已有 2 份红 ⇒ 毒化不可归因
    （这是**环境/前置错误**，⛔ 不是「判据失败」⇒ exit 2）
```

**受影响的两份 spec 与具体位置**（2026-12-25 实测正文长度）：

| spec | requirement | 正文长度 | 首行 |
|---|---|---:|---|
| `openspec/specs/cep-channel-dependency-gate/spec.md` | `requirements[0]` = `cep-channel-dependency-gate` | **4821** | `cep-channel-dependency-gate` |
| `openspec/specs/cep-core-contracts/spec.md` | `requirements[15]` = `cep-flow-support-value-lock` | **1945** | `cep-flow-support-value-lock` |

（长度取自本仓自带的 `scripts/test/cep_spec_purpose_batch*_check.py` 的同款切分口径。）

**为什么这不只是「格式问题」**：闸的第三段是**毒化反查**（把一份本已绿的 spec 在影子根里毒化 ⇒ 闸必须变红）
—— 这是**验证闸本身有牙齿**的机制。基线红 ⇒ **毒化不可归因** ⇒ 闸退出 ⇒
**本仓失去了「严格校验确实在跑」的证明**。⇒ 修这 2 份 spec 的**收益不是「让闸变绿」，而是「让闸重新能证明自己有牙齿」**。

**判据不可动的边界**：`>500 字符` 阈值由 **openspec CLI**（`--strict` 语义）决定，**owner 在仓外**
（闸自己的输出已声明：「⚠️ 工具 major 漂移会改变本闸语义 ⇒ 须走独立裁决（残余 R-6）」）⇒
本 change **不得改阈值**，只能改**被校验的载体形态**。

## 范围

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

## 关键场景

- **S1 `cep-channel-dependency-gate` req[0] 拆分**：GIVEN `openspec/specs/cep-channel-dependency-gate/spec.md` 的超长 `requirements[0]`，WHEN 把散文（示例 / 边界情形 / 解释）搬进 scenario 并留下单行为正文，THEN `openspec validate cep-channel-dependency-gate --strict` rc=0、不再出现 `Requirement text is very long (>500 characters)`。
- **S2 `cep-core-contracts` req[15]（`cep-flow-support-value-lock`）拆分**：GIVEN 同一 spec 的 `requirements[15]`，WHEN 同样拆分，THEN `openspec validate cep-core-contracts --strict` rc=0、该超长错误不出现。
- **S3 判据等价与场景守恒**：GIVEN 拆分前后的两份 spec，WHEN 抽取全部 `SHALL`/`MUST` 行的规范化文本做集合比对并统计 `#### Scenario:` 行数，THEN 差集为空且场景总数 ≥ 原值（不引入新的 SHALL、不丢场景）。
- **S4 严格闸恢复可判**：GIVEN 修后的 2 份 spec，WHEN `ctest --test-dir build -R cep_spec_strict_check` 与 `openspec validate --changes --strict`，THEN 前者 Passed 且第三段「毒化反查」为绿（⛔ 不得再因基线红 exit 2），后者 rc=0。
- **S5 零契约扩散与无回归**：GIVEN 改动范围，WHEN `git diff` 核对与全量 ctest 对账，THEN `docs/adr/` 零 diff、`scripts/test/cep_spec_purpose_batch*_check.py` 改动仅载体解析（阈值/判据未动）、失败条目集合 ⊆ 修复前的 7 条（预期 `cep_spec_strict_check` 移出 ⇒ ⊆ 6）。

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

## What Changes

| # | 变更 | 文件 | 约束 |
|:--:|---|---|---|
| 1 | `cep-channel-dependency-gate` req[0] 拆分 | `openspec/specs/cep-channel-dependency-gate/spec.md` | Requirement 正文 **≤ 500 字符**（含标题行）；散文 → scenario |
| 2 | `cep-core-contracts` req[15]（`cep-flow-support-value-lock`）拆分 | `openspec/specs/cep-core-contracts/spec.md` | 同上 |
| 3 | **SHALL 条款集合等价核对** | 验收脚本（一次性） | 拆分前后 SHALL/MUST 行集合**逐条相等** |
| 4 | 闸脚本载体解析同步（仅在需要时） | `scripts/test/cep_spec_purpose_batch1_check.py` · `batch3_check.py` | ⛔ 只改载体解析，不改判据 |

**第 1/2 项的操作要点**：`openspec` 的 Requirement 形态是 `### Requirement: <name>` + 正文 + `#### Scenario: <name>`。
拆分 = **正文只留「一条行为」的陈述**，把「多个行为 / 示例 / 边界」拆成**多个 Requirement** 或
**若干 Scenario**（后者不增加 Requirement 条数，优先）。

⚠️ **拆成多个 Requirement 会改变 `requirements[N]` 的索引** ⇒ 闸报的 `requirements[0]` / `requirements[15]`
编号会变 ⇒ 这是**预期的**（闸按内容判定，不按编号）⇒ 但**验收时须重新实测编号**，⛔ 不得沿用旧编号。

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

## Capabilities

- **新增**：**无新增判据**（本 change **零契约变更** —— 只把散文从 Requirement 正文搬进 Scenario）。
- **恢复**：① `cep_spec_strict_check` 的**可判性**（从 exit 2 回到「能跑 + 能证明自己有牙齿」）；
  ② 本仓**「严格校验确实在跑」的可证明性**。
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
