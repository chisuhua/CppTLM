# baseline-snapshot — cpptlm-cep-spec-requirement-split

- **base commit（worktree 起点）**：`2128c2b4`（main HEAD；P2 建树时）
- **openspec CLI**：`1.14.3`
- **日期**：2026-12-31

## 1. 拆分前度量（HEAD `2128c2b4`）

判定口径 = openspec `dist/core/parsers/requirement-text.js::extractRequirementBody`：
`### Requirement:` 之后到首个 `#### ` 标题之前的非空、非 `**key**:` 元数据行，trim 后以 `\n` join
（`> **…**：` blockquote 行计入正文）。

| spec | requirement | 正文长度（拆分前） | `#### Scenario:` 数（整份 spec） | 目标 requirement 的 Scenario 数 |
|---|---|---:|---:|---:|
| `openspec/specs/cep-channel-dependency-gate/spec.md` | `requirements[0]` = `cep-channel-dependency-gate` | **505** (>500) | 9 | 9 |
| `openspec/specs/cep-core-contracts/spec.md` | `requirements[15]` = `cep-flow-support-value-lock` | **511** (>500) | 52 | 4 |

基线校验输出（拆分前）：

```
$ openspec validate cep-channel-dependency-gate --strict
⚠ [WARNING] requirements[0]: Requirement text is very long (>500 characters). ...

$ openspec validate cep-core-contracts --strict
⚠ [WARNING] requirements[15]: Requirement text is very long (>500 characters). ...
```

`openspec validate --specs --strict --json`：上述 2 份 `valid=false`（`cep-*` 中仅有这 2 份红）。

## 2. 拆分后度量（本 change 工作树）

| spec | 正文长度（拆分后） | Scenario 数（整份） | SHALL/MUST 规范化行集合 vs base |
|---|---:|---:|---|
| `cep-channel-dependency-gate` | **124** | 10（9 + 1 新 Scenario） | **逐条相等**（差集为空） |
| `cep-core-contracts` | **193** | 53（52 + 1 新 Scenario） | **逐条相等**（差集为空） |

- `cep_spec_strict_check.sh`：① cep-* 55 份全 valid；② 覆盖对账 152/55；③ 反向 fixture（Purpose 占位 + Requirement >500 毒化）恰好 +1 且归因精确；仓内零改动 —— 全绿（exit 0）。
- `ctest --test-dir build -R cep_spec_strict_check`：Passed（18.27s）。
- `openspec validate --changes --strict`：`2 passed, 0 failed`（含本 change 与既有 `cpptlm-adr-ref-convergence-spec`）。

## 3. 备注（基线环境差异）

- worktree 内 `openspec/changes/archive/` 仅 132 项（主仓 234 项，gitignored 归档未随 worktree 全量 carry）⇒
  `scripts/test/cep_spec_purpose_batch1_check.py` / `batch3_check.py` 在 worktree 内因证据文件缺失报 C-7 失败
  （主仓同脚本为 16/16 与 14/14）。该两脚本的目标集合不含本 change 的 2 份 spec
  （`test/spec_purpose_batch{1,3}_attribution.json` 均无 `cep-channel-dependency-gate` / `cep-core-contracts`）。
  本 change 未改这两个脚本（`git diff -- scripts/test/cep_spec_purpose_batch*_check.py` 为空）。
