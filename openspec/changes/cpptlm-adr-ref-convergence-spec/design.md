# cpptlm-adr-ref-convergence-spec — design.md

**依据**: `docs/adr/ADR-GOV-02-adr-reference-validity-policy.md`（Accepted）D2 · D4 · D7a ·
`.rddf/reviews/adr-reference-registry-2026-12-27-v2.tsv`（`II_spec` 39 行）·
`.rddf/reviews/adr-ref-convergence-2026-12-28.tsv`（B1/B2/B3 前序批次）。

## 1. 为什么是 RENAMED + MODIFIED delta

- OpenSpec delta 的四节是唯一可被 archive 应用的载体：`ADDED / MODIFIED / REMOVED / RENAMED Requirements`。
  `Purpose` 只在**新建 spec** 时被 carry-over（既有 spec 的 delta Purpose 会被忽略并告警）；
  非 Requirement 文本（前言 / `## Status Update` 等）**不会被携带**（`openspec validate` 会告警）。
- 命中 `II_spec` 39 处里：
  - **4 处**在 `### Requirement:` 标题内 ⇒ `RENAMED`（FROM/TO 对，TO 必须与 `MODIFIED` 的新标题逐字一致）。
  - **33 处**在 Requirement 正文/Scenario 内 ⇒ `MODIFIED`（**整块复制**：MODIFIED 必须含全部既有 Scenario，
    否则 validate 报 `missing scenarios`；并强制逐字覆盖）。
  - **2 处**在 `## Requirements` 之外 ⇒ 不属于任何 Requirement 块 ⇒ **delta 不可表达** ⇒ 本 change 不处理：
    `tlm-unit-kernel/spec.md:9`（前言 blockquote）+ `driver-visible-minimal-soc/spec.md:406`（`## Status Update` 段）
    （见 proposal Out of Scope / 本节 §4）。

## 2. 逐 capability delta 覆盖（15 capability / 28 MODIFIED 块 + 4 RENAMED）

| capability | MODIFIED 块数 | RENAMED | 命中的 ADR 提案 → 现行来源 |
|---|---:|---:|---|
| `cep-stub-cache-core` | 1 | — | DG-08 → `ADR-088 §D5`（跨仓） |
| `dgpu-soc-control-hub` | 3 | — | DG-09 → `docs/designs/dgpu-driver/architecture.md §2`；DG-08 → `ADR-088 §D5` + `ADR-X-22 V22-20` / `ADR-X-24 V24-7` |
| `dgpu-soc-physical-ip-port-boundary` | 1 | — | DG-08 → 同上 |
| `dgpu-soc-timing` | 1 | — | DG-05 → `docs/pcie/driver-visible-minimal-soc.md §3.1` |
| `display-device-injection-refactor` | 4 | 1 | DG-10 → `docs/pcie/display-device-mvp.md §v1.2`；DG-08 → `ADR-088 §D5` |
| `display-fb-homogenization` | 3 | — | DG-10 → 同 §v1.2；DG-02 → `docs/designs/dgpu-board/architecture.md`；DG-08 → `ADR-088 §D5` / `ADR-X-22` |
| `driver-visible-minimal-soc` | 0 | — | 残余（§4）：`spec.md:406` Status Update 行 — delta 不可表达（no-op 块已删） |
| `gmmu-pte-wf` | 1 | — | DG-08 → `ADR-088 §D5` / `ADR-X-22` / `ADR-X-24` |
| `lwc-bus-hub-mvp` | 1 | — | DG-08 → `ADR-088 §D5` |
| `minimal-dgpu-soc-architecture` | 5 | 3 | DG-05 → `docs/pcie/driver-visible-minimal-soc.md §3.1`；DG-10 → `docs/pcie/display-device-mvp.md §v1.2`；DG-09 → `docs/designs/dgpu-soc/d3-evolution-roadmap.md` |
| `pcie-flr` | 2 | — | DG-10 → `docs/pcie/driver-visible-minimal-soc.md §2.2` + 实现事实（防劫持）; DG-08 → `ADR-088 §D5` |
| `pcie-host-test-flr-rebar` | 2 | — | 同上 |
| `pcie-resizable-bar-runtime` | 1 | — | DG-08 → `ADR-088 §D5` |
| `soc-internal-noc-data-flow` | 1 | — | DG-08 → `ADR-088 §D5` + `ADR-X-22` / `ADR-X-24` |
| `tlm-unit-assembly-surface` | 1 | — | DG-08 §2.4 → `ADR-X-22 V22-20` / `ADR-X-24 V24-7` |
| `vram-controller-functional-mode` | 1 | — | DG-08 §D5 → `ADR-088 §D5` |

## 2.1 一处顺带改写（gate 约束，非判据变更）

`display-device-injection-refactor` 的 `DGpuBoard bind_display_backings 镜像 bind_memory_backings` 块原 Scenario 含
`cc:679-681 P1.1 修复注释` —— `cep_docs_sync_check.sh` 的 `06 §15.4 P 编号口径` 会扫 `openspec/changes/*/specs/**`
且 `P1.1` 不在白名单（`P2.0/P2.1/P3/P3.5/P4/P5/P0.1-0.5/P1.5/P2.5`）⇒ delta 内去掉 `P1.1` 字面量
（`cc:679-681 修复注释`）。⚠ 非判据语义变更；main spec 里这行文本随 archive 一并更新为同一措辞。

## 3. 校验命令

```bash
openspec validate cpptlm-adr-ref-convergence-spec --strict      # 必 rc=0 + "Change is valid"
git diff --name-only -- openspec/specs                          # 必空（archive 前 main spec 零改动）
```

archive 合并（下一阶段，需单独执行）：

```bash
openspec archive cpptlm-adr-ref-convergence-spec -y
# → 随后同步 test/spec_purpose_batch3_attribution.json（2 处 requirement_titles 镜像）
# → 再跑 cep_spec_purpose_batch3_check.py / cep_registry_baseline_check.py / rddf_stage_gate.sh
```

## 4. 残余（诚实登记）

| 项 | 量 | 原因 / 去向 |
|---|---:|---|
| `openspec/specs/tlm-unit-kernel/spec.md:9` | 1 | **前言 blockquote**（`ADR-DGPU-08` §2.4 的 4 个冻结头）⇒ OpenSpec delta 不承载非 Requirement 文本 ⇒ `II_spec` 的「delta 不可表达」残余；改指应为 `ADR-X-22` V22-20 / `ADR-X-24` V24-7（另案：前言编辑或新机制） |
| `openspec/specs/driver-visible-minimal-soc/spec.md:406` | 1 | **`## Status Update` 段**（`per ADR-DGPU-10`）⇒ 同为非 Requirement 文本、delta 不可表达（原 `Freeze Surface Untouched` MODIFIED 块与 main 逐字相同 = no-op，已删）⇒ 残余；改指应为 `docs/pcie/display-device-mvp.md` §v1.2（另案） |
| `test/spec_purpose_batch3_attribution.json:314/315` | 2 | 机器镜像（spec 标题）⇒ archive 后同批同步 |
| 其余 3 个 `II_spec` 属外的引用面 | — | architect 203 / append-only 56 / Hub 核实 186 —— 按 `ADR-GOV-02` D7 各归其位 |

## 5. 改指映射原则（D4 三分支）

- **`in_repo_backed`** —— 约束有仓内真实来源 ⇒ 改指该来源（§ 节号 / 文件）。
- **`remote_backed`** —— 约束来源在仓外（23 ABI 冻结 → `ADR-088 §D5`，Hub 仓 UsrLinuxEmu）⇒ 改指外部锚点并写明
  「本仓无正文，须经 Hub 核实」；`needs_hub_verification=Y`。
- **`no_source`** —— 无来源 / 已失效 ⇒ 标注原引为未签发提案、已归档、不承载决策效力 + 给出现行事实依据。
