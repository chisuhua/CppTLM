---
name: cpptlm-gate-drift-reconcile
priority: P1
phase: phase-10
category: governance
type: chore
主题: 仓内契约闸 / 计数闸 / 归档闸的**现状漂移清理**（6 个闸从红到绿 · G-E 被阻塞 · 口径须先裁决）
依赖: []
状态: "✅ **已实施**（2026-12-14 builder 实施 + 验收 · 7 闸 → **6 绿 + 1 阻塞**：G-A/B/C/D/F/G 转绿，G-E 登记为被 `cep-ssp-l3-judgeability` T5.6/AC-17 阻塞 · AC-1~AC-11 全绿（AC-5 为阻塞登记）· 验收报告 `.rddf/reviews/cpptlm-gate-drift-reconcile-verify.md` · 实现 commit `aeba76cc` · 台账 Entry **#580**）〔批准记录：2026-12-14 user 批准 · metis 1 轮已回填（P0 7 / P1 5 / P2 3 + 6 条边界）· **Q-1 = (b) 窄词法修正 + SELFTEST** · **Q-2 = (a) git ls-files 入库口径** · **Q-3 交由 builder P0 判定**（零 delta spec ⇒ 倾向 `rdd-quick`）· ⚠️ G-E 为**阻塞项**：不属本单元 rc=0 集合，只登记〕"
created: 2026-12-14
---

# cpptlm-gate-drift-reconcile: 7 个仓内闸的现状漂移清理（**6 绿 + 1 阻塞**）

**主题**: 仓内契约闸 / 计数闸 / 归档闸的**现状漂移清理**

> **范围纪律**: ⛔ **不改任何已签批 ADR 正文**（只走 Status Update）· ⛔ **不改冻结面成员**（若某修法触及 `cep_freeze_check.sh` 的 `FROZEN_GLOBS` ⇒ 停下交 user 走五步授权链）· ⛔ **不改 `openspec/specs/**` 的 Requirement 正文**（本单元只改**计数声明 / 引用豁免表 / 验收报告 / ctest 注册 / 配置清单**）· ⛔ **不放宽闸的判定逻辑**（除 Q-1 / Q-2 明文裁决的**判据口径**，且收窄须自带判别力证明）· ⛔ **不删已入库产物**（见 G-E 的阻塞理由）。

## Why

- 7 个闸**长期为红**，使 `ctest` 失去信号价值：真实回归与既有噪声无法区分（2026-12-13/14 的多次验收都实际付了这笔人工重判成本）。
- 红因分三类，处置完全不同：**真漂移**（G-B/G-C/G-D/G-F：声明或引用落后于现实）· **判据过宽**（G-A：把非 06 §15.4 的编号引用一律判违规）· **注册缺陷**（G-G：`add_test` 未设工作目录）。
- **复发类**才是重点：G-B 的计数源用磁盘枚举（干净 clone 上结构性不等）· G-C 的基线是已提交整数（每次归档需同步，漏了就红）—— 只改数字不复发治理 = 下次归档再红。

## 架构依据 —— 实测红因（2026-12-14 · 仓根 · 每条附复算命令）

| # | 闸（ctest 名） | 实测红因 | 复算命令 |
|---|---|---|---|
| **G-A** | `cep_docs_sync_check` | `[口径外 P 编号]` **26 处**，分布 = `cpptlm-tlm-module-legacy-cleanup` **10** · `cpptlm-tlm-unit-poc` **10** · `cpptlm-tlm-unit-contract-alignment` **3** · `cpptlm-tlm-unit-payload-type-validation` **3**；token = `P3.2`×10（**真实 TEST_CASE 名** `P3.2-T12.x`，对 `test/test_p3_2_tlm_integration.cc`）+ `P1.5`×7（**doc15 §7 的阶段行**）+ `P0.1`~`P0.5`×8（**doc17 的编号**）+ `P2.5`×1 | `bash scripts/test/cep_docs_sync_check.sh`（扫 168 个文档；违规列表只印前 10 ⇒ 全量分布见本单元交接记录） |
| **G-B** | `cep_registry_baseline_check` | 文档声明 ≠ 实测：主 spec `146≠152` · 非 `cep-*` `91≠97` · `test_cep_*.cc` `88≠89` · 归档 change 目录 `182≠198` · CEP 归档 `66≠67`。声明落在 `.rddf/roadmap/objectives/obj-cep-platform-remaining.md:22/27/28` | `python3 scripts/test/cep_registry_baseline_check.py` |
| **G-C** | `archive_verify_check` | 2 个归档 change 缺独立验收报告：`cep-ssp-l3-wiring`（`.rddf/reviews/` 无任何同名文件）· `cpptlm-tlm-unit-assembly-v22-closeout`（有 `-arch-review.md` / `-handoff.md`，**缺 `-verify.md`**） | `bash scripts/test/archive_verify_check.sh` |
| **G-D** | `cep_doc_ref_check` | `obj-cep-platform.md:30702` 的 **实现分支名** `openspec/cep-ssp-l3-wiring` 被路径闸误捕（原文「实施分支 `openspec/cep-ssp-l3-wiring`」⇒ **不是路径**） | `bash scripts/test/cep_doc_ref_check.sh` |
| **G-E** | `cep_e2e_reconcile_check` | orphan：`experimental/run-2026-11-30-ssp-l3/metrics.json` 已入库但台账无对应条目 | `bash scripts/test/cep_e2e_reconcile_check.sh` |
| **G-F** | `cep_iag_gate_reconcile_check` | C6：CEP config 清单声明 **12** 份 ≠ 磁盘 **13** 份 | `bash scripts/test/cep_iag_gate_reconcile_check.sh` |
| **G-G** | `cep_ssp_declaration` | ctest 以 **build 目录**为工作目录跑 `cpptlm_tests "[cep][ssp]"`，用例加载**仓根相对路径**的声明源 ⇒ 读不到（**仓根实跑全绿**） | `cd build && ../build/bin/cpptlm_tests "[cep][ssp]"` 红；仓根 `./build/bin/cpptlm_tests "[cep][ssp]"` 绿 |

**三类差额别混（G-B / G-C）**：磁盘归档目录 **198** · `git ls-files` 跟踪 **87** · 日期 ≥2026-11-12 的磁盘 **63** / 跟踪 **53** · 基线文件 **47**。
⇒ `182≠198` 的 16 是**2026-11-29 之后的正常增量**（不是 gitignore）；gitignore 造成的差额是 **63 vs 53**（10 个目录本地有、CI 无）。

## What Changes

1. **G-A（判据口径 · ✅ 已裁决 = (b) 窄词法修正 + SELFTEST，见下方待裁决表）**：原三选一 —— **(a) 按 frontmatter `主题` 收窄文档集**（含 `CEP` 才扫；⚠️ `cpptlm-tlm-module-legacy-cleanup` **无 `主题` 字段** ⇒ 须定缺字段的兜底，否则会漏或误收）· **(b) 窄词法修正 + 白名单**（跳过 `P\d+\.\d+-[A-Z]` 形态，并把 `P0.1~P0.5` / `P1.5` / `P2.5` 自然归入「非 06 §15.4 引用」），**并同步补 `SELFTEST` 两条**（`P3.2-T12.5` 必绿 / 裸 `P3.2` 必红）· **(c) 不改判据，把 26 处登记为已知噪声**（⛔ 不推荐：等于接受长期红）。
   ⛔ 明确**不采用**「按文件名排除」：本单元自身文件名不含 `cep` 却是 CEP 闸的治理单元 ⇒ 文件名不是可判依据。
2. **G-B（计数口径 · ✅ 已裁决 = (a) 入库口径）**：**(a) 入库口径** —— 改 `expect_openspec()` 的计数源为 `git ls-files`（`os.listdir`/`scandir` → git），**同时**改三处：① 计数函数 ② §0.1 行标签（「归档 change 目录数」→「已入库归档目录数」）③ `CHECKS` 正则；三者一处不同步即 `rc=2 STRUCTURE-ERROR`。**(b) 本地态** —— 只把文档数字改成 198/152/97/89/67（⚠️ 干净 clone / CI 上仍结构性不等 ⇒ 复发）· **⛔ 未采纳**。
3. **G-C**：补 `.rddf/reviews/cep-ssp-l3-wiring-verify.md` 与 `.rddf/reviews/cpptlm-tlm-unit-assembly-v22-closeout-verify.md`（每份过三检：存在 / 含 `判据来源` ∧ (`判定`∨`逐条判定`) ∧ (`遗留`∨`遗留清扫`)）。⚠️ **无 per-change 豁免机制**（`archive_verify_check.sh` 明写「⛔ 不得按名字逐项豁免」）⇒ 「基线豁免」选项**不存在**，本节不设。
4. **G-D**：在 `scripts/test/cep_doc_ref_check.sh` 的 `VIRTUAL_PATHS` 追加 `"openspec/cep-ssp-l3-wiring"  # **非路径**：本地分支名（先例 = 同表既有两条分支名条目）`。⛔ **不改** `obj-cep-platform.md`（append-only 台账，改它就是篡改历史）· ⛔ **不删**该引用。
5. **G-E · 移出本单元（阻塞）**：唯一站得住的处置在 `cep-ssp-l3-judgeability` 的 **T5.6 / AC-17**（「入库证据刷新 + 台账闭合」）—— 它计划**重生成** `experimental/run-2026-11-30-ssp-l3/` 两件并新增台账条目。⛔ 本单元**不删产物**（会同时打破 `docs/guide/cep-ssp-e2e-demo.md` 的「✓ --run 完成」陈述、留下孤儿 `simulation_config.json`、并抽掉 T5.6 的输入），⛔ **不补条目**（会与 T5.6 的新 sha 撞成同路径双 sha ⇒ reconcile 闸届时必红）。⇒ 本单元只**登记该阻塞**。
6. **G-F**：把磁盘上多出的第 13 份补进 `scripts/CMakeLists.txt:78` 的 `CPPTLM_CEP_VALIDATION_CONFIGS`（⚠️ **不是** `test/CMakeLists.txt`）。⚠️ 补清单会让 `validate_topology` **真的去跑**该 config ⇒ 必须实测 target 仍可执行（见 AC-6）。
7. **G-G**：`test/CMakeLists.txt:1181` 的 `add_test(NAME cep_ssp_declaration ...)` 补 `WORKING_DIRECTORY ${CMAKE_SOURCE_DIR}`。

## Acceptance

> **统一调用形态**（全部 AC 共用）：`ctest --test-dir build -j1 -R '^<name>$'` ⇒ rc=0，**且**输出不含被计为通过的 `[SKIP]` / `[DEGRADED]`（3 个闸在该形态下仍 rc=0，见 `cep_docs_sync_check.sh` 的「跳过不算通过」与 `cep_doc_ref_check.sh` 的 ArchForge 缺席分支）。

- [ ] **AC-1（G-A）**：`ctest -R '^cep_docs_sync_check$'` rc=0；且**所选手径带判别力证明** —— 已裁决 (b) ⇒ `SELFTEST` 至少新增 2 条（新豁免类必绿 + 同类在别的语境仍必红），且 `bash scripts/test/cep_docs_sync_check.sh` 的自检条数**增加**（可判：输出里的 selftest 条数）。
- [ ] **AC-2（G-B）**：`ctest -R '^cep_registry_baseline_check$'` rc=0（5 项全一致）；**且口径可判定实验通过**（已裁决入库口径）—— 在 worktree 里造一个**未跟踪**目录 `openspec/changes/archive/2099-01-01-fake/`，重跑闸：入库口径下计数**不变**、本地态下 **+1**（把观测值写进验收记录）。
- [ ] **AC-3（G-C）**：`ctest -R '^archive_verify_check$'` rc=0；**且** `git diff -- scripts/test/archive_verify_check.sh scripts/test/archive_verify_baseline.txt` **为空**（⇒ 证明是补报告、不是改扫描面）；**且** `scripts/test/archive_verify_baseline.txt` 的值 ≤ `git ls-files openspec/changes/archive/ | awk -F/ '{print $4}' | sort -u | grep -cE '^[0-9]{4}-'`（⛔ 不得把基线提到本地 checked=63 ⇒ CI 会红）。
- [ ] **AC-4（G-D）**：`ctest -R '^cep_doc_ref_check$'` rc=0；**且** `git diff -- .rddf/roadmap/objectives/obj-cep-platform.md` **为空**（⇒ 证明是闸侧豁免、不是改台账）。
- [ ] **AC-5（G-E · 阻塞登记，非绿）**：`cep_e2e_reconcile_check` 的 red 在验收记录里**登记为「被 `cep-ssp-l3-judgeability` T5.6/AC-17 阻塞」**，并给出该 improvement 的对应行；⛔ 不得出现在本单元的「已修复」清单里。
- [ ] **AC-6（G-F）**：`ctest -R '^cep_iag_gate_reconcile_check$'` rc=0；**且** `cmake --build build --target validate_topology` rc=0（⇒ 证明补清单后 target 真的还能跑，不是文本 grep 变绿）。
- [ ] **AC-7（G-G）**：`ctest -R '^cep_ssp_declaration$'` rc=0；**且** 仓根实跑的用例数与 `./build/bin/cpptlm_tests --list-tests "[cep][ssp]" | wc -l` **一致**（⛔ 不固化数字）。
- [ ] **AC-8（整体）**：`ctest --test-dir build -j1 -R '<7 个闸的并集>'` 的**失败集合相对修复前无新增**（= 修复前 7 项 red；修复后 = G-E 1 项 + 若 Q-1/Q-2 未裁决则对应项）；附**修复前后逐闸 rc 对照表**（两行表）。
- [ ] **AC-9（改动面 allowlist）**：`git status --porcelain` 的每个路径都在下列集合内 —— `scripts/test/cep_docs_sync_check.sh` · `scripts/test/cep_registry_baseline_check.py` · `.rddf/roadmap/objectives/obj-cep-platform-remaining.md` · `.rddf/reviews/cep-ssp-l3-wiring-verify.md` · `.rddf/reviews/cpptlm-tlm-unit-assembly-v22-closeout-verify.md` · `scripts/test/cep_doc_ref_check.sh` · `scripts/CMakeLists.txt` · `test/CMakeLists.txt` · 本 improvement 与本单元验收记录。
- [ ] **AC-10（不复发）**：`git worktree add /tmp/opencode/fresh HEAD` 后，`ARCHIVE_VERIFY_ROOT=/tmp/opencode/fresh bash scripts/test/archive_verify_check.sh` 与 `python3 /tmp/opencode/fresh/scripts/test/cep_registry_baseline_check.py` 均 rc=0（⇒ 证明修法在干净检出上成立，而非只在本机磁盘态成立）。
- [ ] **AC-11（无新增陈旧断言）**：修后 `grep -n '当前 rc=1' .rddf/roadmap/objectives/obj-cep-platform.md` 与 `grep -n 'run-2026-11-30-ssp-l3' docs/guide/cep-ssp-e2e-demo.md` 的命中**已被更新**，或**登记为历史并写明理由**（⛔ 不得留下与现状矛盾的活断言）。

## Capabilities

- **新获得**：
  - 6 个闸从红转绿 ⇒ `ctest` 的失败集合只反映**真实回归**。
  - G-B 的计数口径（若选入库口径）与 G-C 的基线纪律被显式化 ⇒ **归档动作不再自动制造红**。
  - G-D 的分支名误捕有了**可复用的豁免通道**（VIRTUAL_PATHS，先例已有两条）。
- **不变**：⛔ 不改任何能力/决策语义；⛔ 不放宽闸（除 Q-1/Q-2 明文裁决且带判别力证明）。

## Impact

- **影响面**：`scripts/test/` 4 个闸（G-A 判据 / G-B 计数源 / G-D 豁免表 / 余者仅验证）· `.rddf/roadmap/objectives/obj-cep-platform-remaining.md`（计数行，仅 Q-2 选 (b) 时）· `.rddf/reviews/` **2 份新报告** · `scripts/CMakeLists.txt:78`（1 项清单）· `test/CMakeLists.txt:1181`（1 行）· 本 improvement 与验收记录。
- **风险**：
  - Q-1(a) 按 `主题` 收窄会**永久降低覆盖面**，且 `cpptlm-tlm-module-legacy-cleanup` 缺 `主题` 字段 ⇒ 兜底规则即覆盖面。
  - Q-2(b) 本地态在干净 clone / CI 上**仍红**（结构性）⇒ 倾向 (a) 入库口径。
  - G-F 补清单会让 `validate_topology` 多跑一份 config ⇒ 若该 config 自身有问题，target 会红（AC-6 的意义即在此：先暴露、不掩盖）。
- **不做**：⛔ G-E（阻塞）· ⛔ 不重构闸实现 · ⛔ 不新增闸 · ⛔ 不处理本单元外的其它 pre-existing 失败。

## 待裁决项（user / architect）

| # | 待裁 | 选项 | 影响 |
|---|---|---|---|
| **Q-1** | G-A 的判据口径 | ✅ **已裁决（2026-12-14 user）= (b) 窄词法修正 + 白名单 + SELFTEST 两条** | 保覆盖：跳过 `P\d+\.\d+-[A-Z]` 形态 + `P0.1~P0.5`/`P1.5`/`P2.5` 归入非 06 §15.4 引用；判别力由 SELFTEST 两条担 |
| **Q-2** | G-B 的计数口径 | ✅ **已裁决（2026-12-14 user）= (a) `git ls-files` 入库口径** | 须同步改三处（计数函数 / §0.1 行标签 / `CHECKS` 正则），否则 `rc=2 STRUCTURE-ERROR` |
| **Q-3** | 本单元走 `rdd-quick` 还是 OpenSpec change | **交由 builder 在 `rdd-builder` P0 判定**（本单元无 delta spec ⇒ 倾向 `rdd-quick`） | 决定 AC-8 的「同一基线 commit」定义 |

## metis 结论（2026-12-14 · 1 轮 · 6 节 · P0 7 / P1 5 / P2 3 + 6 条边界）

> **审查域**：improvement 级（planner 固定审查者）· **载体** = 本节（planner 写集不含 `.rddf/reviews/`）。
> **metis 的证据边界**：其会话内 `shell` 被拒 ⇒ 未实跑 7 个闸，数字来自静态阅读；本节已逐条实跑复核。

| metis 结论 | 处置 | 依据（实测） |
|---|---|---|
| **P0-1** 数字不可靠（26 vs 12、8 vs 7、两项 vs 三项） | **✅ 采纳**：全部重算并附复算命令；`26 处 / 4 文件（10/10/3/3）` 已核实；「8 项」改为 7；Q 表为 3 项 | 自建只读审计脚本复算 = 26，分布 10/10/3/3 |
| **P0-2** G-D 根因是**分支名**不是路径；修法 = VIRTUAL_PATHS 追加 | **✅ 采纳**（本单元最重要的一条）：改写 G-D 与 AC-4；⛔ 删除「改到归档路径 / 删引用」两个选项（前者污染 append-only 台账） | `obj-cep-platform.md:30702` 原文「实施分支 `openspec/cep-ssp-l3-wiring`」；`cep_doc_ref_check.sh` 已有两条分支名先例 |
| **P0-3** G-C 的「基线豁免」机制不存在 | **✅ 采纳**：删除该选项；AC-3 改为「补 2 份报告 + 闸脚本/基线零 diff + 基线 ≤ tracked」 | `archive_verify_check.sh` 把基线读成单整数，且明写「⛔ 不得按名字逐项豁免」 |
| **P0-4** G-E 应移出（被 T5.6 阻塞；删产物有 3 处破损） | **✅ 采纳**：G-E 改为阻塞登记（AC-5）；⛔ 撤回「删产物」与「补条目」 | `cep-ssp-l3-judgeability` 的 T5.6 / AC-17 明写「重生成 + 台账闭合 → 双向闸重新绿」 |
| **P0-5** AC-2 未写改哪一侧（计数源 / 行标签 / CHECKS 正则三处耦合） | **✅ 采纳**：写明三处耦合 + 未跟踪目录的可判定实验 | `cep_registry_baseline_check.py` 的 `expect_openspec()` 用 `os.listdir/scandir`；`CHECKS` 正则与行标签绑定 |
| **P0-6** Q-1 漏第三选项（窄词法 + SELFTEST） | **✅ 采纳**：Q-1 增 (b) 并补 SELFTEST 要求；同时**否决**其「(a) 无可判定义」的绝对判断 —— `主题` 字段是可判依据（但 1 个文件缺字段） | 4 个违规文件的 `主题`：3 个为「通用基础架构」；`cpptlm-tlm-module-legacy-cleanup` **无 `主题` 行** |
| **P0-7** AC-8 自相矛盾（失败集合为空 vs 不处理范围外） | **✅ 采纳**：改为「相对修复前无新增」+ 两行 rc 对照表 | — |
| **P1-8** AC 未统一调用形态（ctest vs 直跑；`[SKIP]` 仍 rc=0） | **✅ 采纳**：全部 AC 统一 `ctest -j1 -R '^name$'` + 禁 `[SKIP]/[DEGRADED]` 计通过 | `cep_docs_sync_check.sh` 注释「跳过不算通过」；`cep_doc_ref_check.sh` 有 ArchForge 缺席 SKIP 分支 |
| **P1-9** 缺「干净 clone 可复现」 | **✅ 采纳**：新增 AC-10（worktree + 双闸） | `archive_verify_check.sh` 的 fail-closed ② 明写 CI 扫面残缺风险 |
| **P1-10** 缺「无新增陈旧断言」 | **✅ 采纳**：新增 AC-11（台账「当前 rc=1」/ guide「✓ --run 完成」） | 两处活断言现存 |
| **P1-11** AC-6 只 grep 不执行；Impact 漏 `scripts/CMakeLists.txt` | **✅ 采纳**：AC-6 加 `validate_topology` rc=0；Impact 已补 | `CPPTLM_CEP_VALIDATION_CONFIGS` 在 `scripts/CMakeLists.txt:78` |
| **P1-12** AC-9 样板条目（`.disabled`/TODO）与本单元无关联 | **✅ 采纳**：换成闭合 allowlist（逐文件） | — |
| **P2-13** AC-7 固化「71 例」违反「计数不固化」 | **✅ 采纳**：改为与 `--list-tests` 一致 | 仓规「计数用命令取」 |
| **P2-14** 口径落点表 | **✅ 采纳（并入主体）**：Q-1/Q-2 的落点已在 What Changes 逐条写明（脚本常量 / 文档行 / 验证命令） | — |
| **P2-15** 未定 rdd-quick vs OpenSpec change | **✅ 采纳**：新增 Q-3 | — |
| **metis 称「本 improvement 自我下毒（+2 处）」** | **⛔ 不成立（实测驳回）**：新建本文件后扫描数 167→168，违规数**不变**（26）。机制：该行含「口径」⇒ 命中 `EXCL_P` 的元讨论豁免 | `bash scripts/test/cep_docs_sync_check.sh` 前后均为 26 |
| **metis 称「26 处全部落在 legacy-cleanup」** | **⛔ 不成立（实测驳回）**：实为 **4 个文件**（10/10/3/3） | 只读审计脚本复算 |
| **边界：G-B 的 182≠198 归因** | **✅ 采纳**：改为「2026-11-29 后的正常增量」；gitignore 差额是 **63 vs 53** | 实测 disk 198 / tracked 87 / 日期过滤 63 与 53 |
| **边界：计数口径在干净 clone 上结构性红** | **✅ 采纳**：写入 Q-2 的影响面与 AC-10 | `expect_openspec()` 用磁盘枚举 |
| **边界：G-E 删产物三重破损 / 补条目双 sha** | **✅ 采纳**：已写入 What Changes 第 5 条的 ⛔ 子句 | 同上 |
| **边界：`-j` 并发共享 /tmp 前缀** | **✅ 采纳**：AC 统一 `-j1` | 脚本用 `mktemp` 前缀 |
