---
name: cpptlm-arch-doc-proposal-adr-convergence
priority: P2
phase: phase-12
category: governance
type: fix
状态: "🟡 **部分实施**（2026-12-28 · 用户裁决「继续实施改进 1/2/3」· builder 侧已完成 **D6 闸**（新建 `scripts/test/adr_pointer_resolution_check.py` + 基线台账 + 排除台账 + 6 项决定性变异自测 · 已注册 ctest）+ 前置① TSV v2（**先前已存在**）+ 收敛批次 1（AGENTS.md 12 处）/ 批次 2（代码注释 31 处 + 1 处回退）/ 批次 3（II_script 29 处逐条处置：8 改指消除 + 3 显式标注 + 12 闸豁免登记保留 + 4 工具面例外 + 2 随 II_spec blocked）/ 批次 4（`II_spec` 39 处 → openspec change `cpptlm-adr-ref-convergence-spec` 立项：16 capability delta = 29 MODIFIED + 4 RENAMED · `openspec validate --strict` ✓ → 38/39 覆盖，1 处前言 delta 不可表达；**待 archive 合并**）；⛔ 未做：`II_spec` archive 合并后同步镜像 + `pcie_display_device.hh` 5 处 + `stub_cache_core.hh` 1 处（零 diff 守卫授权链）+ architect 面 203 处 / append-only 56 处 + 前置② Hub 核实（186 处需 Hub 读权限）；机制侧已转出 rdd-workflow `make-adr-namespace-and-pointer-gate-configurable`（已立，待 planner 审查））"
主题: 工程健康度与技术债治理 (Health / Debt Remediation)
依赖: ADR-GOV-02, ADR-GOV-01, ADR-088
来源: 2026-12-24 用户裁决（11 份 📋 未签发提案 ADR 移入 `docs-archived/adr/`）+ ADR-GOV-02（引用有效性口径）+ `.rddf/reviews/adr-reference-registry-2026-12-27.tsv`（v1 草稿）
生成时间: 2026-12-27
---

# cpptlm-arch-doc-proposal-adr-convergence: 已归档未签发提案 ADR 的引用面收敛

**主题**: 工程健康度与技术债治理 (Health / Debt Remediation)

> ## 🔀 机制侧转出说明（2026-12-28 用户裁决）
>
> **通用件已转出**：本稿的**机制侧**诉求（ADR 编号形态可配置 + ADR 引用指针解析闸 + grandfather 基线只减不增
> + 修掉 `arch_alignment` 对系列命名仓的**假绿**与 `arch_audit_check` 的 `latest: ADR-0000` 误导摘要）改由
> rdd-workflow 仓的 improvement **`make-adr-namespace-and-pointer-gate-configurable`** 承载
> （落点：`/workspace/main/rdd-workflow/.rddf/improvements/make-adr-namespace-and-pointer-gate-configurable.md`，
> 2026-12-28 已立 · 状态「待批准 · 待 planner metis 审查」· delta = `added adr-pointer-resolution`）。
>
> **成因（一句话）**：rdd-workflow 侧三处 ADR 编号正则各自硬编码 `ADR-<4 位数字>`
> （`arch_quality_gate.py:49` / `adr_index_generator.py:188-191` / `arch_audit_check.py:127`），
> 而本仓 64 份 ADR **全部**是系列命名（`ADR-CEP-*` / `ADR-DGPU-*` / `ADR-X*`，`ADR-NNNN` 形态 **0** 份）
> ⇒ 通用件对本仓**全盲** ⇒ 本仓被迫自建整套 `scripts/docs/gen_adr_index.py` + `scripts/test/docs_adr_index_check.sh`
> （marker、词表、漂移判据全不同 ⇒ 双轨）。
>
> **本仓侧保留的范围（收窄）**：
> 1. 落配置（编号形态 + 扫描面 + 排除类 + grandfather 基线文件）；
> 2. ⛔ **退役自建生成器 / 闸的动作必须排在通用件落地之后**（`docs_adr_index_check.sh` 是**现役闸** ⇒ 先删会失守）；
> 3. 379 处活载体的逐条处置（改指 / `needs_hub_verification` / `no_source` 三分支）；
> 4. Hub 侧核实（`ADR-088 §D5` 的 23 个函数）、冻结面授权链、D7a OpenSpec 联动 —— **均为本仓专属，通用件不覆盖**。
>
> ⚠ **政策本体（`ADR-GOV-02`）留在本仓**：载体三态 / 层 0 冻结面 / D4 三分支 / grandfather 政策是本仓已签发 ADR，
> **不可由 rdd-workflow 承担**。

## 实施结果（2026-12-28 · builder 侧）

### ✅ 已完成

| 项 | 结果 |
|---|---|
| **前置① TSV v2** | **先前已存在**（非本次产出）：`scripts/docs/gen_adr_ref_registry.py` + `.rddf/reviews/adr-reference-registry-2026-12-27-v2.tsv`（546 行 · 列含 `target_source_kind` / `layer0` / `needs_hub_verification` / `disposition`）⇒ 本稿「前置①」无需再做 |
| **AC-6 · D6 闸** | **新建** `scripts/test/adr_pointer_resolution_check.py`：4 判据面（① 指针解析：文件存在 **或** `docs-archived/adr/README.md` 归档清单有登记行 ② grandfather 基线**只减不增** ③ 排除台账可审计（理由必填 · 不再命中报「可清理」）④ 扫描面排除 III 类历史快照）+ 机械跳过（省略号形态 / `ADR-SOC-*` 跨仓）+ **6 项决定性变异自测**（`--selftest` · fixture 仓零污染）+ **ctest 注册**（`adr_pointer_resolution_check` + `..._selftest`） |
| 台账 | 排除台账 `scripts/test/adr_pointer_resolution_exclude.txt`（7 条**闸自测探针**，各带理由）· 基线台账 `scripts/test/adr_pointer_resolution_baseline.txt`（1 条真实悬空 · architect 面） |
| 真仓判别力 | 全仓违规 **1** 条（正由基线覆盖）⇒ 清空基线即红；基线外新增违规必红 |
| **收敛批次 1 · AGENTS.md（12 处）** | **✅ 已完成**（2026-12-28）—— 「dGPU 关键 ADR」块改写为「dGPU 关键约束的现行依据」（原块把 5 份未签发提案列为「关键 ADR」⇒ **追溯赋权**）；KEY INVARIANTS 6 条按 D4 三分支改指；**修正**原引 `§4`（该章实为「7 条实施铁律」⇒ 真实章节为 §3.1/§3.2/§3.5） |
| **收敛批次 2 · 代码注释（31 处 / 12 文件 + 1 处回退）** | **✅ 已完成**（2026-12-28）—— 按名引用**直接移除**并改指现行来源；`ADR-DGPU-08`（23 ABI 冻结）2 处 → **`ADR-088` §D5**（跨仓 · 须经 Hub 核实）；`stub_cache_core.hh` 1 处属**零 diff 守卫**（`test_cep_module_factory_seam` H1）⇒ 改指后守卫红 ⇒ **已回退**至基线原文（D2a 层 0 待授权链）⇒ v2 登记表 `II_code_comment` **37 → 7** |
| **收敛批次 3 · `II_script`（29 处）** | **🟡 部分完成**（2026-12-28）—— **8 处改指**（7 处测试注释 + `docs_sync_check.sh:173`）消除 `by_name` 引用；**3 处显式归档标注**（`docs_adr_index_check.sh` 2 处 + `markdown_link_check.sh` 1 处）；**12 处闸豁免登记数据保留**（`docs_sync_check.sh` `VIRTUAL_PATHS` 11 条 + `cep_doc_ref_check.sh` 1 条）；**4 处工具面例外**（`gen_adr_ref_registry.py` 自身）；**2 处随 `II_spec` 同批 blocked**（`test/spec_purpose_batch3_attribution.json` 是 spec Requirement 标题镜像）⇒ v2 登记表 `II_script` **29 → 21** |
| **收敛批次 4 · `II_spec`（39 处 → change 立项）** | **🟡 已立项待 archive 合并**（2026-12-28）—— 新建 `openspec/changes/cpptlm-adr-ref-convergence-spec/`（`proposal.md` / `design.md` / `tasks.md` / `.openspec.yaml` + 16 capability delta）：**4 处标题 RENAMED** + **29 个 requirement 块 MODIFIED**（覆盖 39 处中的 38 处）；`openspec validate --strict` ⇒ valid；main spec 零改动；**1 处**（`tlm-unit-kernel/spec.md:9` 前言 blockquote）delta 不可表达 ⇒ Out of Scope 另案；active 0→1（7 处活口径 + §0.1 已回填） |
| **逐条处置记录** | **`.rddf/reviews/adr-ref-convergence-2026-12-28.tsv`**（B1 12 行 + B2 32 行 + B3 29 行 + B4 39 行）—— ⚠ **必需载体**：改指后源码不再提及原 ADR ⇒ 登记表会**丢失** `needs_hub_verification` 标记 ⇒ 处置与 hub 标记必须另落（AC-3） |

### ⛔ 未做（按 D7 分派面与依赖）

| 面 | 量 | 阻塞原因 |
|---|---:|---|
| **P1~P4 逐条收敛** · builder 面 | **剩余 `II_code_comment` 7** 处（+ `II_spec` 1 处 delta 不可表达 · + 2 镜像待 archive 后同步） | 批次 1（AGENTS.md **12**）+ 批次 2（代码注释 **31** + 1 回退）+ 批次 3（`II_script` **29**）+ 批次 4（`II_spec` **39** → openspec change `cpptlm-adr-ref-convergence-spec` 立项 · **待 archive 合并**）**已完成**（2026-12-28）；剩余 = `II_code_comment` 剩余 **7**（`pcie_display_device.hh` **5** 处 + `stub_cache_core.hh` **1** 处均在**零 diff 守卫**内 ⇒ 需 D2a 授权链；`include/tlm_legacy/pcie/AGENTS.md` **1** 处已是**显式路径**形态 + 效力判定 ⇒ 保留）；`II_spec` 1 处（`tlm-unit-kernel/spec.md:9` 前言）delta 不可表达 ⇒ 另案；`test/spec_purpose_batch3_attribution.json` 2 处（spec 标题镜像）⇒ archive 合并后同批同步 |
| **P1~P4 逐条收敛** · architect 面 | 203 处 | `II_arch_doc` 109 + `I_adr_active` 84 + `I_adr_cep_frozen` 10 ⇒ **归 architect**（per D7）· builder 不得改写 |
| **P1~P4 逐条收敛** · append-only 面 | 56 处 | `II_improvement` 31 + `II_roadmap` 25 ⇒ **旧行不改写**，只追加更正行 |
| **前置② Hub 核实** | 186 处 `needs_hub_verification=Y`（builder 面 26） | per D7b：**须交由有 Hub 仓读权限的会话/跨仓通道** ⇒ 本会话无该权限 ⇒ ⛔ 不得代填 Hub 正文细节 |
| **层 0 授权链** | builder 面 1 处 `layer0=Y` | per D2a：走台账 Entry + `cep_freeze_check.sh --update --authorized-by` |
| **`openspec/specs` 改名**（D7a RENAMED delta） | 4 处 Requirement 标题 | ✅ **已立 change** `cpptlm-adr-ref-convergence-spec`（`openspec validate --strict` ✓）；⛔ **待 archive 合并**（`openspec archive` + 镜像同步）—— 见 change tasks T-2 |
| **退役自建生成器/闸** | `scripts/docs/gen_adr_index.py` + `scripts/test/docs_adr_index_check.sh` | **依赖 rdd-workflow R3 落地**（`make-adr-namespace-and-pointer-gate-configurable`）⇒ 先删会失守 |


## 架构依据

**规则前置已定**：`docs/adr/ADR-GOV-02-adr-reference-validity-policy.md`（Accepted, 2026-12-27）——
D1 引用三态 · D2 载体边界（I 现役 ADR 正文 / II 现役文档·契约·代码·治理面 / III 历史快照）
+ **D2a 层 0 冻结/机器锚定覆盖** · D3 未签发提案**不复活** · D4 约束不悬空三分支
（`in_repo_backed` / `remote_backed` / `no_source`）· D5 冻结面 SU 登记 · D6 指针解析闸方向 ·
D7 分派 + D7a OpenSpec 联动。

**对象**：11 份 **📋 未签发提案** ADR（`ADR-DGPU-01..10` + `ADR-X.12`），2026-12-24 用户裁决移入
`docs-archived/adr/`。实测引用面（v1 登记表，`.rddf/reviews/adr-reference-registry-2026-12-27.tsv`）：

| 载体（活） | 处数 |
|---|---:|
| `docs/architecture/**` + `docs/designs/**`（II_arch_doc） | 109 |
| 现役 ADR 正文（I_adr_active，含 `ADR-CEP-*` 冻结面 10） | 84 |
| `openspec/specs/**`（II_spec） | 39 |
| 代码注释（II_code_comment） | 37 |
| improvement（II_improvement） | 27 |
| 台账（II_roadmap） | 25 |
| `AGENTS.md` / `docs/pcie/**` / `docs/REPO-MAP.md`（II_sub_doc） | 24 |
| 脚本 / 测试（II_script） | 23 |
| 调研（II_research_doc） | 1 |
| **活载体小计** | **379** |
| 历史快照（III_snapshot，⛔ 不改写） | 445 |
| **全仓合计** | **824** |

**风险实证**（oracle 复核过）：
- `AGENTS.md` KEY INVARIANTS 把 `DGPU-05~09` 当**承重契约**引用（未签发提案 = 追溯赋权）
- `include/tlm_legacy/cep/collective_plane.hh:24` · `cluster/soc_internal_noc.hh:21` 等
  **`per ADR-DGPU-08`** 的「23 ABI 冻结」引用 —— 真实来源是 `ADR-088 §D5`（Hub 仓，`docs/adr/README.md:141` 已登记）
- `include/tlm_legacy/gpu/pcie_display_device.hh` 等**冻结头注释**（零 diff 守卫覆盖）⇒ D2a 层 0
- `VIRTUAL_PATHS` 豁免串 / append-only 台账旧行 ⇒ 不能被「II 类应修」直译改写


## 范围

- **In Scope**：按 D2/D2a/D4 逐条处置 **379 处活载体**引用；生成 TSV **v2**；按 D6 方向落地
  「ADR 指针解析闸」（grandfather 基线只减不增 → 终态清零，或随本 change 同批上线）。
- **Out of Scope**：
  - ⛔ 不改写 III 类历史快照（445 处）—— 旧路径在快照内是**时点事实**
  - ⛔ 不复活任何未签发提案（D3）；⛔ 不改任何现役 ADR 正文（I 类走文末 SU）
  - ⛔ 不代填 Hub `ADR-088 §D5` 正文细节（`remote_backed` 标 `needs_hub_verification`）
  - ⛔ 不改写 append-only 台账旧行（只追加更正）
  - ⛔ 不改 `docs/adr/README.md §7.4` 静态统计表（另案）


## Why

**不做的代价**：① 读者按旧路径找不到文件（伪引）② 未签发提案被当作「已实施契约」引用 ⇒
追溯赋权（这 11 份从未过 oracle→critic 双审、无 Verification 判据）③ 「23 ABI 冻结」等
**仍有效的约束**若随提案失效而不给替代指向 ⇒ 约束悬空。

**为什么规则先行已经做完**：ADR-GOV-02 已 Accepted（双审闭环）；本轮只剩**按规则逐条收敛**。


## What Changes

**前置（开工前）**：
1. **TSV v2**：按修订后 D2（含 D2a 层 0）+ `git ls-files` 重生成登记表（v1 已标
   `DRAFT / NOT EXECUTABLE AS-IS`）；补齐 `target_source_kind` / `layer0` 列。
2. **Hub 核实**：`ADR-088 §D5` 的 23 个具体函数（`remote_backed`）须经有 Hub 读权限的会话/
   跨仓通道核实后回填（未核实前保 `needs_hub_verification`）。

**分批收敛（每批独立可审）**：

| 批 | 范围 | 要点 |
|---|---|---|
| **P1 治理/契约高价值** | `AGENTS.md` KEY INVARIANTS + `docs/architecture/07` + `docs/pcie/**` + `docs/REPO-MAP.md` | 把「承重契约」类改指真实来源（D4）；`07` 属 **D2a 层 0**（冻结清单）⇒ 走授权链 |
| **P2 现役 spec** | `openspec/specs/**` 39 处 | 走 **D7a**：Requirement 标题 4 处走 `RENAMED` delta + `openspec validate --strict`；跨文档 Scenario 与引用方同 change 同步 |
| **P3 代码注释** | 37 处（含冻结头） | 冻结头（零 diff 守卫）按 D2a 走授权链；其余按 D4 改指 `ADR-088 §D5` |
| **P4 治理面余项** | 台账 25 / improvement 27 / 脚本 23 / 调研 1 | 台账/improvement **append-only**：旧行不改，只追加更正；scripts/test 判据文本先过层 0 |

**闸（D6）**：`scripts/test/` 新增「ADR 指针解析闸」+ ctest 注册 + 反向 fixture；
扫描面 = II 类 + I 类显式路径（⛔ 排除 III 类 + 层 0 自动改写）；采用 grandfather 基线只减不增。


## Acceptance

- [ ] **AC-1**：TSV v2 已生成（按 D2+D2a+`git ls-files`），行数/分类可复核，`OTHER = 0`。
- [ ] **AC-2**：`AGENTS.md` KEY INVARIANTS 不再把 11 份未签发提案表述为「已签发/已实施/现行契约」
      （`V-GOV2-3` 取数 grep 中描述性豁免外的命中清零或改指真实来源）。
- [ ] **AC-3**：`per ADR-DGPU-08` 类「23 ABI 冻结」引用全部走 D4 三分支（改指 `ADR-088 §D5` 或标
      `needs_hub_verification` / `no_source`）—— `grep` 命中行逐条有处置记录（`V-GOV2-4`）。
- [ ] **AC-4**：`openspec/specs/**` 的改写作 **D7a**：`RENAMED` delta + `openspec validate --strict` 通过；
      跨文档引用方同步改；hit 冻结 spec 的走层 0 授权链。
- [ ] **AC-5**：代码注释 37 处逐条处置（冻结头走授权链 / 其余 D4 改指），零 diff 守卫闸仍绿。
- [ ] **AC-6**：D6 闸落地 + ctest 注册 + 反向 fixture 必红；grandfather 基线只减不增（终态清零）。
- [ ] **AC-7**：III 类历史快照 445 处 **零改动**（`git diff` 对 `docs/archive|docs-archived|docs/implementation|docs/superpowers|.rddf/reviews|.rddf/state|openspec/changes/archive` 无改动）。
- [ ] **AC-8**：`cep_freeze_check.sh` / `docs_sync_check.sh --strict` / `cep_archforge_alignment_check.sh` /
      `docs_adr_index_check.sh` 全绿；`ADR-CEP-*` 正文零改动（如需 SU 另行授权链）。


## Capabilities

- 新增：**ADR 指针解析闸**（防复发）· 引用面逐条登记（可机判清单）。
- 恢复：① 未签发提案不再被当作决策依据；② 有效约束（23 ABI 冻结等）有可追溯真实来源；
  ③ 旧路径不再 404。


## Impact

- **正面**：可解析性 + 效力性两条链条同时修复；修改面按载体分类，历史快照不被误触。
- **负面 / 风险**：379 处改动跨多载体 ⇒ 分批以控制审稿面；`openspec/specs` 改动须配 delta schema；
  冻结面/零 diff 守卫/append-only 面均需授权链，可能触发多次授权 Entry。
- **待裁决（开工前）**：
  1. P1~P4 批次顺序与是否合并为 2 个 change（高价值批 vs 其余）；
  2. `ADR-088 §D5` 的 hub 核实渠道（需一个有 Hub 读权限的会话）；
  3. D6 闸是否随本 change 上线（grandfather 基线）还是存量清零后再上线。
