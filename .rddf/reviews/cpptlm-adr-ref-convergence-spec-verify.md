# cpptlm-adr-ref-convergence-spec 验收报告（第 1 轮 · archive 前）

> 角色：verifier（本地验收路径 —— `rddf rdd-verify --dry-run` 报 `No eligible changes to verify`：本 change 无 `iteration.json` 条目且 tasks 5/11 未全勾 ⇒ `rdd-verifier` skill 前置不满足，走内置验收）
> 判定：**不通过（NOT PASS）** —— AC-2 fail；AC-5/6/7 为 archive 后阶段、未取证；本地验收额外门 `tasks_done == tasks_total` 不满足（5/11）。
> 验收对象：`openspec/changes/cpptlm-adr-ref-convergence-spec/`（HEAD `1e8bf653` · 工作区干净）

## 判据来源

- `openspec/changes/cpptlm-adr-ref-convergence-spec/proposal.md` `## Acceptance` → **AC-1 ~ AC-8**
- `openspec/changes/cpptlm-adr-ref-convergence-spec/design.md`（delta 策略 / §2 覆盖表 / §4 残余）
- `openspec/changes/cpptlm-adr-ref-convergence-spec/specs/*/spec.md`（16 capability delta）
- 登记表 `.rddf/reviews/adr-reference-registry-2026-12-27-v2.tsv`（`II_spec` 39 行）
- 逐条处置记录 `.rddf/reviews/adr-ref-convergence-2026-12-28.tsv`（B4 39 行）

## 环境 / 取证基线

- worktree：无（change 直接落在主仓 `main`，无 `openspec/<change>` 分支 / 无 `iteration.json` 条目 / 无 builder handoff）
- HEAD = `1e8bf653`；`git status --short` 空
- 基线口径：`grep -rnE 'ADR-DGPU-(0[1-9]|10)|ADR-X\.12' openspec/specs/` 当前 **39** 命中（= AC-5 所述基线 39 ✅）

## 证据（实跑）

| 检查 | 命令 | 结果 |
|---|---|---|
| AC-1 | `openspec validate cpptlm-adr-ref-convergence-spec --strict` | `Change 'cpptlm-adr-ref-convergence-spec' is valid`，rc=0；`openspec validate --changes --strict` → 1 passed / 0 failed |
| AC-2 结构 | 自写只读脚本（解析 delta `## MODIFIED Requirements` / `## RENAMED Requirements` + 主 spec 的 `### Requirement:` 块 + 空格级行归属） | 16 capability delta 文件；**29 MODIFIED 块 + 4 RENAMED**；**39 个 `II_spec` 命中中 37 处被 delta 覆盖**（29 普通 MODIFIED + 4 renamed requirement 覆盖 8 个命中行）；**2 处未覆盖**（见下） |
| AC-3 | 逐块比对 delta vs 主 spec：Scenario 名集合 / `SHALL` 计数 / unified diff 逐行复核 | Scenario 名称集合 **0 mismatch**；29 块 `SHALL` 计数全等（0 差异）；28 块 diff 均为 citation/来源指针/「现行依据」标注级；**1 块与 main 逐字相同（no-op）** |
| AC-4 | `git diff --name-only -- openspec/specs` + `git show --stat 32ab6ceb` | 输出空（0 行）；立项 commit `32ab6ceb` 只含 `openspec/changes/cpptlm-adr-ref-convergence-spec/**`，不触 `openspec/specs/**` |
| AC-5 | 模拟合并（/tmp/opencode 只读副本应用 16 capability MODIFIED/RENAMED + 主 spec 原有 `tlm-unit-kernel:9`）后 grep 禁词 | **预期 3 命中**（非 0/1）：`tlm-unit-kernel/spec.md:9`（已登记残余）· `driver-visible-minimal-soc/spec.md` Status Update 行（**新发现未登记**）· `tlm-unit-assembly-surface/spec.md:169`（delta 块内仍含字面量 `ADR-DGPU-08`） |
| AC-6 | `python3 scripts/test/cep_spec_purpose_batch3_check.py`（archive 前） | 当前 14/14 通过（旧标题仍与 main 一致）；archive 后须按 T-2.2 同步 `test/spec_purpose_batch3_attribution.json:314/315` 两个 `requirement_titles` |
| AC-7 | `cep_registry_baseline_check.py` / `rddf_stage_gate.sh` / `docs_sync_check.sh --strict` / `cep_doc_ref_check.sh --strict` / `docs_adr_index_check.sh`（archive 前预检） | 4/5 绿；**`cep_registry_baseline_check.py` 红**：`[OpenSpec] 已入库归档 change 目录数: 文档 132 ≠ 实测 133`（成因见下，非本 change 引起） |
| AC-8 | 解析 `adr-ref-convergence-2026-12-28.tsv` 的 B4 行 vs registry `II_spec` 39 行（按 `(rel, target)` 配对） | B4 = **39 行**，与 39 个 II_spec 命中 **1:1**（无缺、无多）；`d4_branch` / `new_source` 字段无空值 |
| 遗留清扫 | `git status` / delta 中 TODO / 临时残留 | 工作区干净；delta 无 TODO/FIXME 新增 |

## AC 逐条判定

| AC | 判定 | 证据（摘要） |
|---|---|---|
| AC-1 validate --strict | **PASS** | `Change ... is valid` rc=0；`--changes --strict` 1/1 |
| AC-2 delta 覆盖 38/39 | **FAIL** | 实测 **37/39**：覆盖 29 普通 MODIFIED 命中 + 4 renamed req（8 命中行）；**未覆盖 2 处**：① `openspec/specs/driver-visible-minimal-soc/spec.md:406`（`## Status Update` 内 `(per ADR-DGPU-10)`——`Freeze Surface Untouched` MODIFIED 块与 main **逐字相同**，无任何改动 ⇒ no-op，B4 行写「MODIFIED Freeze Surface Untouched（Status Update 2026-10-03 行）」不成立）② `openspec/specs/tlm-unit-kernel/spec.md:9`（前言 blockquote，已登记 Out of Scope）。AC 文本「38/39 + 剩 1」与实际「37/39 + 剩 2」不符 |
| AC-3 0 语义扩展 | **PASS** | Scenario 名称集合 0 mismatch；SHALL 计数逐块全等；28 块 diff 仅 citation/现行依据；1 块 no-op（非语义扩展） |
| AC-4 archive 前 main spec 零改动 | **PASS** | `git diff --name-only -- openspec/specs` 空；`32ab6ceb` 不触 `openspec/specs/**` |
| AC-5 archive 后禁词 0 命中 | **未到阶段 / 预检 FAIL** | archive 未执行 ⇒ 未取证；只读模拟显示合并后将有 **3 命中** ≠ 「0（残余 1）」：`driver-visible-minimal-soc` Status Update 行（未登记残余）+ `tlm-unit-assembly-surface:169` 字面量 `ADR-DGPU-08`（delta 自己带入）+ `tlm-unit-kernel:9`（已登记） |
| AC-6 archive 后 purpose 闸 14/14 | **未到阶段** | archive 未执行；当前 14/14；须先 T-2.2 同步 attribution json 314/315（2 个 renamed title） |
| AC-7 archive 后 5 闸全绿 | **未到阶段 / 预检 FAIL** | archive 未执行；当前 `cep_registry_baseline_check.py` 红（文档 132 ≠ 实测 133，源于前一个归档 `cpptlm-tlm-unit-traffic-generator` 的 archive 目录 force-add 未同步 `.rddf/roadmap/objectives/obj-cep-platform-remaining.md:30` 的计数 —— 非本 change 引起但会阻断 AC-7）；其余 4 闸绿 |
| AC-8 逐条处置 TSV 39 行 | **PASS** | B4 39 行 ↔ II_spec 39 行 1:1 配对；字段完整 |

**本地验收额外门**：`iteration.json` 无本 change 条目；磁盘 `tasks.md` 5/11 未全勾 ⇒ 不判通过。

## 遗留 / 风险

1. **Finding F1（AC-2，回 builder）**：`driver-visible-minimal-soc` 的 MODIFIED delta 块与 main 逐字相同（no-op）；其 `## Status Update` 行的 `(per ADR-DGPU-10)` 未被 delta 表达（delta 不可表达非 Requirement 文本）⇒ 与 `tlm-unit-kernel:9` 同类，须登记为第二处残余，并修正 AC-2 的「38/39 + 剩 1」口径。
2. **Finding F2（AC-5，回 builder）**：delta 的 `tlm-unit-assembly-surface` 块在括号说明中保留字面量 `` `ADR-DGPU-08` ``（「原引 `ADR-DGPU-08` §2.4 为未签发提案、已归档」）⇒ 合并后仍被 AC-5 的 grep 命中；建议改为不含 ADR 名的表述（与其它块「原引未签发提案已归档」一致）。合并后预期剩余命中 = `tlm-unit-kernel:9` + `driver-visible-minimal-soc` Status Update 行（2 处已登记/应登记残余），AC-5 必须如实写口径而非「0」。
3. **Finding F3（AC-7，非本 change · 回 builder 顺手修）**：`cep_registry_baseline_check.py` 红 —— `.rddf/roadmap/objectives/obj-cep-platform-remaining.md:30` 文档写 `已入库归档 change 目录数 132`，实测 133（上一个归档 `cpptlm-tlm-unit-traffic-generator` force-add 新归档目录所致）。本 change archive 后还会 +1（→134），建议一并同步。
4. **T-2.2 待做**：archive 后须同步 `test/spec_purpose_batch3_attribution.json` 2 个 `requirement_titles`（`单一 VRAM backing 真源(per ADR-DGPU-05 v1.4 B7)` → `单一 VRAM backing 真源(v1.4 B7)`；`Backing 字段命名约定(per ADR-DGPU-10)` → `Backing 字段命名约定`）。
5. **未取证项**：AC-5 / AC-6 / AC-7 均属「archive 后阶段」；本轮只做只读预检，未执行 archive。
6. **未写 verdict cache**：本 change 无 `openspec/<change>` 分支 / 无 `iteration.json` 条目（`rdd-verifier` skill 前置不满足，本地验收路径）；归档门如需 verdict cache 请走 CLI/维护者流程。
7. 附：`openspec validate --specs --strict` 的既有红（proposal 称 58）未在本轮复测（T-2.5 要求仅记录前后对比，不宣称变绿）。

## 结论

- **AC-1 PASS · AC-2 FAIL · AC-3 PASS · AC-4 PASS · AC-5 未到阶段（预检 FAIL） · AC-6 未到阶段 · AC-7 未到阶段（预检 FAIL） · AC-8 PASS**
- 分类：**implementation_gap**（回 builder 修 delta/口径 + 登记残差；F3 为前序归档遗留的登记册计数）。
- 已用轮次：1（本 change 第 1 轮验收；后续复审只验 F1/F2 闭合 + archive 后的 AC-5/6/7）。
- 路由建议：回 `builder` 修 F1/F2（delta 改动最小）+ 修 F3 计数 → 复核后执行 archive（T-2.1）→ 按 T-2.2~T-2.5 收口并复验 AC-5/6/7。

---

# 第 2 轮复审（只验上一轮 F1/F2/F3 闭合；2027-01-01 · HEAD `0cdd473c`）

> 上一轮第 1 轮：见本文上半（第 1 轮结论 NOT PASS，F1/F2/F3）。本轮只验闭合。

## 闭合证据

| Finding | 状态 | 取证 |
|---|---|---|
| **F1**（AC-2 口径） | **已闭合** | `specs/driver-visible-minimal-soc/spec.md` 已删（`openspec validate --strict` → `Change ... is valid` rc=0）；proposal/design/tasks/B4 TSV 均登记第二处残余（`driver-visible-minimal-soc/spec.md:406` Status Update）；覆盖重算 = **37/39**（15 capability / 28 MODIFIED / 4 RENAMED）；AC-2 文本已改写「37 处 / 2 残余」；proposal「28 个 Requirement 块 / 15 capability」一致；T-3 = 2 条（T-3.1 + T-3.2） |
| **F2**（AC-5 禁词） | **已闭合** | delta MODIFIED 块内禁词字面量 = **0**（4 个剩余命中全为 RENAMED `FROM:` 行，archive 应用后消失）；`tlm-unit-assembly-surface` delta 已去 `ADR-DGPU-08` 字面量；**只读模拟合并后 grep = 2 命中** = 2 处已登记残余（`tlm-unit-kernel:9` + `driver-visible-minimal-soc:406`）；AC-5 文本已改为「命中 **2**」、T-2.3 同步 |
| **F3**（AC-7 预检红） | **已闭合** | `python3 scripts/test/cep_registry_baseline_check.py` → `基线比对通过：5 项文档取值 == 实测`（rc=0；`已入库归档 change 目录数=133`） |

## 回归复核（第 1 轮已过项未退化）

- AC-1：`openspec validate cpptlm-adr-ref-convergence-spec --strict` → valid（rc=0）
- AC-3：Scenario 名称集合 **0 mismatch**（28 块）、`SHALL` 计数 **0 差异**
- AC-4：`git diff --name-only -- openspec/specs` → 0 行
- AC-8：B4 39 行 ↔ `II_spec` 39 行 1:1（未变）
- `weak_assertion_gate_check` / `docs_sync_check --strict` → rc=0（commit `0cdd473c` 的门禁证据）

## 第 2 轮判定

- **F1 / F2 / F3：全部闭合**。archive 前 AC（AC-1/2/3/4/8）全 PASS。
- **AC-5 / AC-6 / AC-7 仍为 archive 后阶段（未取证）**：本轮只做只读预检（模拟合并后 grep = 2，等同已登记残余；AC-6 需 archive 后 T-2.2 同步 attribution json 314/315；AC-7 预检 5 闸中 4 绿 + registry baseline 已修复为绿）。
- 本地验收额外门仍不满足：`tasks.md` 5/11（T-2.x / T-3.x 未勾）⇒ 整体 verdict **仍不判 PASS**；**允许推进 archive**（T-2.1），archive 后须复验 AC-5/6/7 并勾选 tasks。
- 已用轮次：2。下一轮只验：archive 后的 AC-5（grep=2）/ AC-6（14/14，含 attribution 同步）/ AC-7（5 闸全绿）。

---

# 第 3 轮复验（AC-5 / AC-6 / AC-7 归档后实测 · 2027-01-01 · HEAD `19f7e3c8`）

> 归档：`openspec archive` → `openspec/changes/archive/2027-01-01-cpptlm-adr-ref-convergence-spec/`（merge commit `abe28dec`；`openspec list --json` ⇒ `changes: []` 0 active）
> tasks：**10/10 本 change 在范围内任务已勾**（T-1×5 + T-2×5）；T-3.1 / T-3.2 为 Out of Scope 另案、保持未勾。

## 逐条判定（AC-5/6/7）

| AC | 判定 | 实测证据 |
|---|---|---|
| AC-5 禁词命中 2（已登记残余） | **PASS** | `grep -rnE 'ADR-DGPU-(0[1-9]|10)|ADR-X\.12' openspec/specs/` → **2 命中**，逐条 = 已登记残余：`openspec/specs/driver-visible-minimal-soc/spec.md:406`（Status Update 行 `per ADR-DGPU-10`）+ `openspec/specs/tlm-unit-kernel/spec.md:9`（前言 `ADR-DGPU-08`）；其余原 37 处已消除（39→2） |
| AC-6 purpose 闸 14/14 | **PASS** | `python3 scripts/test/cep_spec_purpose_batch3_check.py` → **通过 14/14**（rc=0）；`test/spec_purpose_batch3_attribution.json:314/315` 已同步为新标题（`单一 VRAM backing 真源(v1.4 B7)` / `Backing 字段命名约定`） |
| AC-7 5 闸全绿 | **PASS** | `cep_registry_baseline_check.py` rc=0 · `rddf_stage_gate.sh` rc=0 · `docs_sync_check.sh --strict` rc=0 · `cep_doc_ref_check.sh --strict` rc=0 · `docs_adr_index_check.sh` rc=0 |

## 归档后一致性复核

- RENAMED 4 标题已落到 main spec（`PcieDisplayDevice non-owning + injected` @ `display-device-injection-refactor:8` · `单一 VRAM backing 真源(v1.4 B7)` @ `minimal-dgpu-soc-architecture:8` · `Backing 字段命名约定` @ `minimal-dgpu-soc-architecture:19` · `doorbell 合成偏移是已裁定的现状(per d3-evolution-roadmap)` @ `minimal-dgpu-soc-architecture:104`）；旧标题残留在 main spec = **0**。
- AC-1（`openspec validate <change> --strict`）已于第 1/2 轮（archive 前）取证 PASS；归档后 change 目录已移入 archive，`--strict` 针对 archived change 不再适用。
- AC-2/AC-3/AC-4/AC-8 与第 2 轮一致（delta/覆盖/零语义扩展/main spec 零前改/处置 TSV 1:1），archive 应用（28 modified + 4 renamed，无 error）未引入偏离。
- 遗留清扫：`git status` 仅余 verifier 角色切换状态文件（`.rddf/state/{role.json,role-claims.json}`）；无 TODO/临时日志残留。

## 第 3 轮判定

- **AC-1 ~ AC-8 全项 PASS**（AC-5 按修订口径 = 2 已登记残余；AC-6/AC-7 归档后实测通过）。
- 本地验收额外门：本 change 范围内 tasks **10/10 已勾**；T-3.1/T-3.2 为 Out of Scope 另案（非本 change 未完成项）。
- **总判定：PASS**（已用轮次 3；0 failed AC）。
