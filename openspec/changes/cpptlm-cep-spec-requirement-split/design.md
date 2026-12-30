# design — cpptlm-cep-spec-requirement-split

## 1. 问题

`openspec validate --specs --strict`（`openspec 1.14.3`）对 Requirement 正文 > 500 字符报 WARNING ⇒
`valid=false`；`cep_spec_strict_check.sh` 因此基线红（2 份 `cep-*` spec）⇒ 第三段「毒化反查」前置不满足 ⇒
闸 exit 2 失去可判性。

判定口径（openspec `dist/core/parsers/requirement-text.js::extractRequirementBody`）：
`### Requirement:` 之后到首个 `#### ` 之前的非空行（`**key**:` 元数据除外）trim 后 join ——
**blockquote `> **…**：` 说明行计入正文**。实测两人工 target：

- `cep-channel-dependency-gate` `requirements[0]`：正文 = 主句 + 4 行 blockquote = **505** 字符
- `cep-core-contracts` `requirements[15]`（`cep-flow-support-value-lock`）：正文 = 主句 + 2 行 blockquote = **511** 字符

## 2. 决策

**把非规范性 blockquote 说明原文搬进同 requirement 的 1 个新 Scenario（不新增 Requirement 条数）**：

| spec / requirement | 正文保留 | 搬入新 Scenario |
|---|---|---|
| `cep-channel-dependency-gate` `requirements[0]` | SHALL 主句（逐字不动，124 字符） | 定位 / 输入源 / 红绿 / 不可验证条款（4 行原文）→ `Scenario: 定位、输入源与不可验证条款（说明性边界）` |
| `cep-core-contracts` `requirements[15]` | SHALL 主句（逐字不动，193 字符） | 边界 / 依据（2 行原文）→ `Scenario: 边界与依据（说明性限定）` |

- **不拆成多个 Requirement**：新增 Requirement 会改变 `requirements[N]` 下标，且引用编号的文档/闸要跟着改
  （improvement 风险段已提示）⇒ 拆 Scenario 是更小扰动且**满足 ≤500 目标**（124 / 193）。
- **不新增 SHALL/MUST**：新 Scenario 的 WHEN/THEN 文案避免 `SHALL`/`MUST` 字样 ⇒ SHALL/MUST 规范化行集合
  与 base 逐条相等（AC-3）。
- **Scenario 只增不减**：整份 spec 场景数 9→10 / 52→53；目标 requirement 9→10 / 4→5（AC-4）。

## 3. Delta 与 main spec

- `openspec/specs/**` 是现行契约面；本 change 同时：
  1. 写 delta：`openspec/changes/<name>/specs/<capability>/spec.md` = `## MODIFIED Requirements` +
     **改后完整 requirement 块**（含全部既有 Scenario）—— 供 `openspec archive` 合并；
  2. 同步改 main spec 的同一块（工作树内），使 `openspec validate <spec> --strict` 与
     `cep_spec_strict_check` 在归档前即可实测转绿（AC-1 / AC-2）。
- `.openspec.yaml` 去掉 `skip_specs: true`（本 change 有 delta，且有 main spec 改动）。

## 4. 范围与守则

- ⛔ 不改 openspec 阈值（owner 在仓外）· 不改 `cep_spec_strict_check` 判据 · 不改任何 SHALL/MUST 语义 ·
  ⛔ 不动其余 spec · ⛔ 不改 `docs/adr/ADR-CEP-*.md`。
- `scripts/test/cep_spec_purpose_batch1_check.py` / `batch3_check.py` **零改动**（`git diff` 为空）⇒ AC-5 满足。
- 本 change 不触碰任何生产代码 / CMake / 测试源码。

## 5. 已知环境差异（非本 change 引入）

worktree 的 `openspec/changes/archive/` 仅 132 项（主仓 234 项）⇒ 依赖归档证据文件的
`cep_spec_purpose_batch1_check.py` / `batch3_check.py` 在 worktree 内因 C-7 证据缺失失败；主仓同脚本为
16/16 与 14/14。两脚本的目标集合不含本 change 的 2 份 spec（`test/spec_purpose_batch{1,3}_attribution.json`）。
