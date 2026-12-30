# cpptlm-cep-spec-requirement-split Implementation Plan

> **For agentic workers:** Implement this plan task-by-task; checkbox tasks are generated into
> `openspec/changes/cpptlm-cep-spec-requirement-split/tasks.md` (single source of truth for progress).

**Goal:** 拆分 2 份超长 CEP Requirement 的正文（散文搬进 scenario，正文 ≤ 500 字符），使
`cep_spec_strict_check` 从「基线红 ⇒ exit 2」恢复可判（能跑 + 能证明自己有牙齿），且 **SHALL/MUST
判据集合与场景数逐条不缩水**。

**Baseline（2026-12-31 实测，openspec 1.14.3）:**
- `openspec/specs/cep-channel-dependency-gate/spec.md` `requirements[0]` 正文 = **505** 字符（>500）
- `openspec/specs/cep-core-contracts/spec.md` `requirements[15]`（`cep-flow-support-value-lock`）正文 = **511** 字符（>500）
- 判定口径：`openspec` `extractRequirementBody` —— `### Requirement:` 之后到首个 `#### ` 之前的非空非元数据行 join；blockquote `> **…**：` 计为正文。

**范围边界（⛔ 不可越）：** 不改 openspec 阈值（owner 在仓外）· 不改 `cep_spec_strict_check` / 其他闸的判据 ·
不改任何 Requirement 的 SHALL/MUST 语义 · 不动其余 spec · 不改 `docs/adr/ADR-CEP-*.md` · 不改生产代码。

---

## File Structure

| File | Responsibility |
|---|---|
| `openspec/specs/cep-channel-dependency-gate/spec.md` | `requirements[0]` 正文只留 SHALL 主句；blockquote 说明（定位/输入源/红绿/不可验证条款）搬进新 Scenario |
| `openspec/specs/cep-core-contracts/spec.md` | `requirements[15]` 同理（边界/依据搬进新 Scenario） |
| `openspec/changes/cpptlm-cep-spec-requirement-split/specs/<capability>/spec.md` | 2 份 MODIFIED delta（与 main spec 改后块一致，供 archive 合并） |
| `openspec/changes/cpptlm-cep-spec-requirement-split/.openspec.yaml` | 去掉 `skip_specs: true`（本 change 有 delta） |
| `openspec/changes/cpptlm-cep-spec-requirement-split/{design.md,baseline-snapshot.md}` | 设计决策与基线证据（长度/场景数/SHALL 集合/ctest 基线） |
| `scripts/test/cep_spec_purpose_batch*_check.py` | 仅在载体解析需要时最小同步（⛔ 不改判据） |

---

### Task 1: 基线取证（长度 / 场景数 / SHALL·MUST 集合 / ctest 基线）

- [ ] 记录两 spec 的 requirement 正文长度（505 / 511）与判定口径、Scenario 数（9 / 4）、全部 SHALL/MUST 行规范化集合快照。
- [ ] 记录 `ctest --test-dir build -R cep_spec_strict_check` 的基线失败（exit 2）与全量 ctest 基线失败集合。
- [ ] 落 `openspec/changes/cpptlm-cep-spec-requirement-split/baseline-snapshot.md`（可复算命令 + 输出摘要）。

### Task 2: 拆分 `cep-channel-dependency-gate` `requirements[0]`

- [ ] 正文只留原 SHALL 主句（逐字不动）；把 4 行 blockquote 说明（定位 / 输入源 / 红绿 / 不可验证条款）原文搬入新 `#### Scenario:`（场景数 9→10，只增不减）。
- [ ] 不新增任何 `SHALL`/`MUST` 字样（新 scenario 框架文案不得含该关键词）。
- [ ] `openspec validate cep-channel-dependency-gate --strict` 不再报 `Requirement text is very long`。

### Task 3: 拆分 `cep-core-contracts` `requirements[15]`（`cep-flow-support-value-lock`）

- [ ] 正文只留原 SHALL 主句（逐字不动）；把 2 行 blockquote 说明（边界 / 依据）原文搬入新 `#### Scenario:`（场景数 4→5）。
- [ ] 不新增任何 `SHALL`/`MUST` 字样。
- [ ] `openspec validate cep-core-contracts --strict` 不再报 `Requirement text is very long`。

### Task 4: delta spec 与 `.openspec.yaml`

- [ ] 写 `openspec/changes/cpptlm-cep-spec-requirement-split/specs/cep-channel-dependency-gate/spec.md` 与 `specs/cep-core-contracts/spec.md`（`## MODIFIED Requirements`，requirement 块 = 改后全文，含全部既有 Scenario）。
- [ ] `.openspec.yaml` 去掉 `skip_specs: true`（保留 schema/created）。
- [ ] `openspec validate cpptlm-cep-spec-requirement-split --strict` rc=0；`openspec validate --changes --strict` rc=0。

### Task 5: 语义等价 + 闸恢复核对

- [ ] SHALL/MUST 规范化行集合：拆分前后差集为空（不新增、不丢失）。
- [ ] `#### Scenario:` 总数 ≥ 原值（9 / 4）。
- [ ] `ctest --test-dir build -R cep_spec_strict_check` → Passed，且第三段「毒化反查」为绿（⛔ 不得是「前置不满足 ⇒ exit 2」）。
- [ ] `scripts/test/cep_spec_purpose_batch1_check.py` / `batch3_check.py` 相关检查通过；如因载体解析变动需同步，仅改载体解析（⛔ 不改判据），并记录「判据零变更」证据（`git diff` 不含阈值/条件放宽）。
- [ ] 全量 ctest 失败集 ⊆ 修复前 7 条（预期 `cep_spec_strict_check` 移出 ⇒ ⊆ 6）；`docs/adr/` 零 diff；无新增 `.disabled`。

### Task 6: 文档与收尾

- [ ] 写 `design.md`（拆分策略、长度口径、场景搬迁清单、delta 合并说明）。
- [ ] 勾选 tasks.md 全部任务；无 TODO/FIXME 残留；无临时探针入库。
