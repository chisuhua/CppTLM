# cpptlm-tlm-unit-b7-ambiguity-implementation — 验收报告（verifier）

> **判据来源**：`openspec/changes/cpptlm-tlm-unit-b7-ambiguity-implementation/proposal.md` 的 `## Acceptance` 段（11 条 AC，AC-1~AC-11）· 优先级 2（用户本次未另给验收条件）· 其判据矩阵真源 = `ADR-X.22` 的 2026-12-11 候选集 SU + 2026-12-12 验收矩阵口径修正 SU。
> **机读判决（唯一权威）**：`.rddf/state/verifier/.ac-verdict-cpptlm-tlm-unit-b7-ambiguity-implementation.json`（`codebase_commit = 34d699b624a58398d57e4e7c5b6e7f3ddb2fa0b8` = 实现分支 tip · `verification_state = passed` · `failed_acs = []` · `partial_acs = ["AC-7"]` ⇒ **该 partial 已于 2026-12-13 由 architect 的计数口径更正闭合**；⚠️ 缓存的 `partial_acs` 字段仍记旧态 ⇒ **该缓存属 verifier 写集** ⇒ 交办 verifier 追记（**判定结论不变：10 pass / 1 partial→0 / 0 fail**）· 📌 指针更正：本报告初版误写 `ff067d43…`，实为 `34d699b6…`（= 报告落盘后的最后提交 · 仅文档增量 ⇒ 判定不变）） · `partial_acs = ["AC-7"]`）⇒ 本报告**不另写第二份 verdict**，只引用它 + 补它不覆盖的项（遗留清扫 + 归档后核对）。
> **已用轮次**：**1 / 3**（`RDDF_VERIFIER_MAX_LOOPS = 3`）—— 本轮内发现并修复 1 项 AC 缺口（见 §3）。
> **归档结果**：**P3 已完成**（`phase3_archive.sh` ⇒ delta 合入 main spec + 归档目录 `openspec/changes/archive/2026-12-13-cpptlm-tlm-unit-b7-ambiguity-implementation/` + worktree/分支清理 + iteration 记账）⇒ 归档后核对见 §5（**已执行**）。

---

## 1. 结论

| 项 | 结果 |
|---|---|
| AC 总数 | **11** |
| `pass` | **10**（AC-1 ~ AC-6、AC-8 ~ AC-11） |
| `partial` | **1**（AC-7 —— 另一半属 architect 写集，已交办） |
| `fail` | **0** |
| 路由 | **archive-ready**（无 fail ⇒ 无回环）⇒ 可进 P3 归档 |

⚠️ **AC-7 的 partial 需点名**：两份**已入库**证据报告（`.rddf/reviews/cpptlm-tlm-unit-v22-evidence-backfill-{verify,handoff}.md`）仍写「`[v22-10]` **3 例**（含 exclude 顺序载体）」，而该用例已归位到 `[b7-ambiguity]` ⇒ 实际为 **2 例** ⇒ AC-7 明令「⛔ 不得留下『报告说 3 例、实际 2 例』的不一致」**在 architect 更正前仍未闭合**（builder 不得单方面改写 architect / verifier 侧产物 ⇒ 交办条目 **A2**，见交接包 §5）。

## 2. 逐条判定（摘要 · 完整证据见 verdict cache）

| AC | 判定 | 关键证据（工具级） |
|---|---|---|
| AC-1 | ✅ pass | `openspec validate --strict` = valid（body 452 < 500）· **沙箱副本上真实执行 `openspec archive`** 取合并后 main spec 副本 ⇒ `:181`/`:195` 蕴含「装配树内全集」· `ADR-X.23.*F-14` **0 命中** · 正向指针在 `:196` · `host_` 仅 `:160` 残留 |
| AC-2 | ✅ pass | `module_factory.cc:836`（同名不剪枝）+ `:1085/:1111`（按实例名部分）· 每次变异后 `git diff --stat -- src/ include/` **空** · `MUTATION`/`PROBE` **0 命中** · 变体① ⇒ T1/T2/T9 红 |
| AC-3 | ✅ pass | T1/T2 断言「命中跨层同名实例」+ 被命中名字；T2 另含**对象链结构断言**；T3 为**正控**（`r.ok == true`）⇒ 变体① 下 T3 仍绿（非恒真载体） |
| AC-4 | ✅ pass | T4/T5/T9/T10 四例齐备 + 变体③ ⇒ **仅 T9 红**（dotted 语义独立承重） |
| AC-5 | ✅ pass | 三变体**绑定 case 名**留档；实测与 architect 2026-12-12 SU 期望表**逐条吻合**（AC 的期望单元格已被该 SU 取代，AC 自身允许「以实测为准并回报」） |
| AC-6 | ✅ pass | 回归差集（before PASS \ after PASS）= **0**；新增集 = 4 例（T1/T2/T9/T11）；5 份可运行 `group:` 配置输出**逐字节相同**；`base.json` 为 `$ref` 片段（不可独立运行 ⇒ 由 `[config]` 覆盖） |
| AC-7 | ◐ partial | builder 侧归位完成（`[v22-10]` 3 → **2** 例）；**另一半 missing** —— 两份已入库证据报告的计数仍写「3 例」⇒ architect 写集 ⇒ 交办 A2 |
| AC-8 | ✅ pass | T6/T8/T11/T14/T15 齐备；11 例**单跑 + 套件跑**结论一致；全文件 80 个 case 名逐个单跑 **0 红**（期间修复 T2 漏 `ensure_registered()` 的顺序依赖） |
| AC-9 | ✅ pass | 四选一 = **no-op**（W1/W2：连接被静默丢弃、stderr 全空）+ 子形态 W3 = 错误绑定 / W4 = PPR-15；探针已删（0 命中）；⛔ 未写成「已证跨壳错连」 |
| AC-10 | ✅ pass | 候选集 SU（`57056fa1`）是 change 立项（`cd542bf0`）的**祖先** ⇒ delta 未先于 SU；实现与 delta 同批进 main |
| AC-11 | ✅ pass | 登记行在 `improvement-suggestions.md:162`（planner 侧）；四方分工表落 `design.md §6.1`；交办条目**唯一记录处 = 交接包** ⇒ 不重复写 |

## 3. 验收期内发现并已修复的缺口（builder 侧）

| # | 发现 | 处置 | 证据 |
|---|---|---|---|
| 1 | **AC-1 ③ 缺口**：delta 的「歧义名集合口径」场景把 main spec `:196` 的 F-14 指针**整句丢弃**（既非正向替换、也非正确移除）⇒ 归档后契约面将**失去**残余风险载体指针 | 已**正向补入** `ADR-X.22` F-14 + 具名载体 `cpptlm-module-group-instance-registry-fix`（ADR「裁决八」planner delta 范围 ③ + T16 ① 的要求）⇒ requirement body 长度不变（452 < 500）+ `openspec validate --strict` 仍 valid | commit `2be6e2d3` · `design.md §8` v2.1 |
| 2 | **AC-11 的「不重复写」**：交办条目在 `design.md §6.2` 与交接包 §5/§6 **登记两处** | 收敛为**唯一记录处 = 交接包**，`design.md §6.2` 只留指针 | commit `ff067d43` |
| 3 | **T14 夹具顺序依赖**：T2 的结构断言块直接调 `instantiateAll`（不经 `run_factory`）⇒ 漏 `ensure_registered()` ⇒ 单跑红 / 套件绿 | 已补该调用（commit `409c1dd9`）⇒ 11 例单跑 / 套件跑全一致 | `design.md §3.3` |

## 4. 遗留清扫复核（verifier 侧独立复核）

| 检查 | 结果 |
|---|---|
| `grep -rn "MUTATION\|PROBE-T12\|B7-PROBE" src/ test/ --include='*.cc'` | **0 命中**（临时探针 / 变异标记零残留） |
| `grep -rn "TODO\|FIXME" src/core/module_factory.cc test/test_tlm_unit_json_assembly.cc`（**本 change 范围内**） | **0 命中** |
| `git diff --stat -- src/ include/` | **空** |
| `openspec validate cpptlm-tlm-unit-b7-ambiguity-implementation --strict` | **valid** |
| `[b7-ambiguity]` / `[json-assembly]` | 12 例 49 assertions / 55 例 272 assertions —— **全绿** |
| `tasks.md` 勾选 | **10 / 10**（`grep -c '^- \[x\]'` = 10，`^- \[ \]` = 0）⇒ 归档门「非 0 个完成任务」满足 |

⚠️ 范围外的既有命中（**不属本 change**，仅登记不清理）：`test/test_dgpu_mmio.cc:3,58`（`TODO T-bs-3c`）、`test/test_sdma_engine_translate_boundary.cc:46,103`（`§FIXME 跟踪`）。

## 5. 归档后核对（verifier 侧 · P3 之后执行 · **已执行**）

| # | 核对项 | 判据 | 实测结果（归档后 main spec） |
|---|---|---|---|
| 1 | `:181` / `:195` / `:196` 三句蕴含「装配树内全集」 | `grep -n "候选集" openspec/specs/tlm-unit-assembly-surface/spec.md` | ✅ `:181` = 「候选集 = 本次装配子树（当前 factory 本层 + 其后代 internal factory）内任一工厂条目的**实例名**…同名实例**不阻断**其子树遍历…dotted 成员按**实例名部分**命中；wildcard 展开名同样检查」· `:195` = 「候选集含模块实例名与对象实例名，同名实例**不阻断**其子树遍历」· `:196` = 登记/不登记 + F-14 指针 |
| 2 | `ADR-X.23.*F-14` 指针 | `grep -n "ADR-X.23.*F-14" …` ⇒ **0 命中** | ✅ **rc=1（0 命中）** |
| 3 | 正向 F-14 指针 | `grep -n "ADR-X.22.*F-14\|module-group-instance-registry-fix" …` | ✅ `:196` 命中 `ADR-X.22` F-14 + 具名载体 `cpptlm-module-group-instance-registry-fix` |
| 4 | `host_` 句 | `:160`（B-3 面）**仍在** / `:181` **已删** | ✅ `grep -n "host_"` ⇒ **仅 `:160`** 命中 |
| 5 | 遗留清扫 | `grep -rn "TODO\|FIXME\|MUTATION\|B7-PROBE\|PROBE-T12" src/ test/`（本 change 范围） | ✅ **0 命中** |
| 6 | 归档目录 | `openspec/changes/archive/2026-12-13-<change>/` | ✅ design.md / proposal.md / specs / tasks.md + `tasks.md.archived-snapshot` 齐备（按 `.gitignore` 约定：✅ 已完成归档**不入库**，⏸ 暂存归档才 force-add） |
| 7 | 实现与用例与验收时一致 | `git diff 34d699b6 HEAD -- src/ test/ include/` | ✅ **空**（归档后的 main 与验收时的 branch tip 逐字节一致 ⇒ 验收结论对 main 有效） |
| 8 | 归档状态记账 | `.rddf/state/iteration.json` | ✅ `status = archived` · `tasks 10/10` · `archive_commit_sha = aa534b29` · `implementation_commit_sha = 34d699b6` |

> ⚠️ 归档**未**代劳任何 ADR 改动：`ADR-X.22` 仍 23/24 · 仍 **Proposed**（V22-21 回填属 architect，见 §6 的 A1）。

## 6. 未闭合项与路由

| # | 项 | 归属 | 路由 |
|---|---|---|---|
| 1 | **AC-7 的另一半**：两份已入库证据报告的「`[v22-10]` 3 例」计数 + 过滤口径更正为 2 例 | ✅ **已闭合（2026-12-13 · architect）**：更正已落 `.rddf/reviews/cpptlm-tlm-unit-v22-evidence-backfill-{verify,handoff}.md`（文首更正块 + 各 3 处内联标注）⇒ `[v22-10]` = **2 例 / 8 assertions** · 联合过滤 = **4 例 / 19 assertions** · 两份报告的变异判定（M1/M2/M2b）**结论不变**（判定对象为两平面用例）；⚠️ 机读缓存的 `partial_acs` 字段仍记旧态 ⇒ **交办 verifier 追记** |
| 2 | **V22-21 回填**（保留「R7 部分闭合 / 跨壳错连未被证实」限定 —— witness 结论为 `no-op`） | **architect** | 交办 **A1**（交接包 §5） |
| 3 | witness 结论 `no-op` ⇒ V22-21 措辞是否收窄 | **architect**（架构取舍） | 交办 **A3** |
| 4 | `group:` 配置计数口径（planner 记 7 含 `.py` 生成器 vs builder 按命令取 6 份 JSON） | **planner** | 交办 **P1** |

## 7. 复跑入口

```bash
cd /workspace/project/CppTLM/.rddf/wt/cpptlm-tlm-unit-b7-ambiguity-implementation
cmake --build build -j2
./build/bin/cpptlm_tests "[b7-ambiguity]"    # 12 例 / 49 assertions
./build/bin/cpptlm_tests "[json-assembly]"   # 55 例 / 272 assertions
./build/bin/cpptlm_tests --list-tests "[v22-10]"   # 2 例（归位后）
openspec validate cpptlm-tlm-unit-b7-ambiguity-implementation --strict
python3 ~/.agents/skills/_lib/cli/rdd_verify_cmd.py --validate-cache-for-archive \
  --proposal-root <worktree> --cache-root /workspace/project/CppTLM    # ⇒ complete: true
```
