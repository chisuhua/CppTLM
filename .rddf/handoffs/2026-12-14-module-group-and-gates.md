# Session Handoff: module-group F-14 / 闸漂移清理 / S1 机制（2026-12-14 会话收口）

> **用法**：把本文件内容作为新会话的第一条用户消息，或直接说「按 `.rddf/handoffs/2026-12-14-module-group-and-gates.md` 继续」。
> **基线**：`d84d0613`（本会话起点）→ **`4a6fd514`**（首次落盘）→ 本次修订提交见 `git log -1 -- .rddf/handoffs/2026-12-14-module-group-and-gates.md`（已 push 的基线以 `origin/main` 为准）
> **状态**：`CURRENT`（2026-12-15 经 metis 审查后修订）—— 后续会话若生成新交接，**请在本文件头部改标 `SUPERSEDED by <新文件>`**（本目录现有 5 份、无索引，不改标就会越积越多）。
> **性质**：跨会话上下文，**不是** ADR、**不是**验收报告。判据真源见 §5。

**本文件自检 4 条**（修改本文件时逐条对照）：① §4 每个命令块在「仓根 + 已有 `build/`」下可单独跑，或显式标注前置；② §3 每条 P1 有 **角色 + 首条命令 + 完成判据**；③ §2 每条裁决有**推翻条件**；④ 所有数字带**来源（文件:行）**或**现场取（命令）**。

---

## 0. 运行前置（缺一条命令就会失败）

| 前置 | 检查 | 不满足时 |
|---|---|---|
| **cwd = 仓根** `/workspace/project/CppTLM` | `pwd` | `configs/*.json` 的 `extends`、`archive_verify_check.sh`、`ssp_l3_run.sh` 全是**仓根相对** ⇒ 非仓根运行会得出假结论（`ADR-X.24` 曾因此误记一次 `rc=1`） |
| **`build/` 已配置且二进制存在** | `ls build/CMakeCache.txt build/bin/cpptlm_tests` | 干净 clone / 新 worktree **没有** `build/` ⇒ 先 `./build.sh`（全量 40–55 min · 默认 `-j2` OOM-safe） |
| **`openspec` CLI 可用** | `openspec --version` | 归档 / 校验类步骤全依赖它（本会话实测 v1.14.3） |
| **ArchForge 路径** | `ls -d "${ARCHFORGE_DIR:-/workspace/main/ArchForge}"` | `scripts/test/cep_doc_ref_check.sh:43` 默认 `/workspace/main/ArchForge`（本机存在）· ⚠️ `AGENTS.md` 写的是 `/workspace/project/ArchForge/`（本机**不存在**）⇒ 跨机器时必须显式 `ARCHFORGE_DIR=` 给，否则该闸走 SKIP 分支仍 rc=0（**空转绿**） |

## 0.5 当前态快照（会变 · 一律现场取）

```bash
git log --oneline -3          # 本文件落盘时为 4a6fd514
git status -sb                # 期望：main...origin/main + 3 个 .rddf/state/* M（见下）
openspec list                 # 期望：No active changes
python3 -c "import json;d=json.load(open('.rddf/state/role.json'));print(d['current_role'],d['updated_by'])"
```

| 事实 | 当前值 | 注意 |
|---|---|---|
| `git status` | `.rddf/state/{ledger.jsonl,role-claims.json,role.json}` 三个 `M` | ⚠️ **这是预期状态，⛔ 不要 `git checkout --` / `git stash`** —— 它们承载角色与台账 |
| `openspec/changes/` | 只有 `archive`（active = 0） | KPI `0/3` |
| `role.json` | `current_role = general` · `updated_by = user` | 角色切换必须 `--by user`（`--by auto` 的窗口属上一 session，**新 session 不存在**） |
| `.rddf/state/.planner-handoff.json` | **陈旧**：`planner_complete_at = 2026-12-11T16:01:40` · `proposals_ready` 5 项，其中 `b7-ambiguity-implementation` / `module-group-instance-registry-fix` / `v22-evidence-backfill` **均已归档** · **不含** `cep-ssp-l3-judgeability` | ⛔ 直接进 `rdd-builder` P0 会基于旧件选到已归档对象或被 gate 拒（见 §3 P1-1） |

---

## 1. 本会话完成了什么（只给指针，细节不抄）

| 线 | 结果 | 指针 |
|---|---|---|
| **module-group F-14** | D1/D2/D4/D5 + D3 落地；`V24-1`~`V24-10` 全覆盖（含补齐 `V24-3 ①`/`②`、`V24-8c` 真实类） | 台账 **#579** · `.rddf/reviews/cpptlm-module-group-instance-registry-fix-{verify,handoff}.md` |
| **闸漂移清理** | 7 闸 → **6 绿 + 1 红**（红 = `cep_e2e_reconcile_check` = G-E 阻塞） | 台账 **#580** · `.rddf/reviews/cpptlm-gate-drift-reconcile-verify.md` |
| **S1（D2 机制变更）** | 子方案 **(B)** 落 ADR → 实现 → 归档 | 台账 **#581 / #582** · `.rddf/reviews/cpptlm-module-group-assembly-failure-rollback-verify.md` |

## 2. 已裁决的决定（⛔ 不要重开；每条附推翻条件）

| # | 决定 | 落点 | 推翻条件 |
|---|---|---|---|
| 1 | **G-4 = Accept**：`ADR-X.22` / `ADR-X.24` 转 **Accepted**；ADR 里「已接受残留」逐条登记，⛔ **不得据 `Accepted` 反推「已全部验证」** | 两篇 `## Status` + 2026-12-14 SU | user 重新裁决 · 或残留中某一项被证实为**缺陷**（此时是开新 change，不是改本决定） |
| 2 | **S1 = ② 改机制**，子方案 **(B) 失败时恢复旧代登记**；⛔ (A) 清理推到 commit 点（装配期幻影 + 组名覆盖丢失）· ⛔ (C) 入口析构旧批（空集陷阱） | `ADR-X.24` SU「S1 收口」+ 判据 `V24-11` ①~⑧ | 出现**新证据**表明 (B) 的快照-恢复有不可接受缺陷（须新 change，⛔ 不得直接改 SU 结论） |
| 3 | **Q-1（`cep_docs_sync_check`）= (b) 窄词法 + SELFTEST**；⛔ 不按文件名/主题收窄扫描面 | `scripts/test/cep_docs_sync_check.sh` | SELFTEST 判别力被证明不足（如新豁免类在别的语境不再必红） |
| 4 | **Q-2（计数口径）= `git ls-files` 跟踪集**；⛔ 不用磁盘枚举 | `scripts/test/cep_registry_baseline_check.py` + 登记册 §0.1 | **仅当** `git ls-files` == 磁盘（即归档目录全量入库）时两口径等价，方可重议；否则磁盘口径在干净检出上**结构性红** |

## 3. 未闭合清单

### P1 —— 有载体、可推进（每条：角色 + 首条命令 + 完成判据）

**P1-1 · G-E**：`cep_e2e_reconcile_check` 仍红（`experimental/run-2026-11-30-ssp-l3/metrics.json` 已入库但台账无条目）。

- **卡点**：唯一正解在 `cep-ssp-l3-judgeability` 的 **T5.6 / AC-17**，而该 improvement 状态 = `🟡 待立项`，且 `.planner-handoff.json` 是 2026-12-11 旧件（见 §0.5）⇒ **builder P0 当前无合法输入**。
- **角色 / 顺序**：planner（刷新 handoff + 批准）→ builder（立项 → 实施）。
- **首条命令**：`bash scripts/test/cep_e2e_reconcile_check.sh` 记录红因首行（确认仍是 orphan）。
- **⛔ 不能只做 T5.6**：产物要带 `judgeability`，依赖 **T5.1–T5.4**（引擎搬运 / sink 四键 / schema 入集 / 三工具）；其中 T5.3 / T5.4 触**冻结面** ⇒ 还需 T5.9 的 `bash scripts/test/cep_freeze_check.sh --update --authorized-by "Entry #N"`（两次，各自单独 commit）。⚠️ `ssp_l3_run.sh --run` 对「已入库且字节不同」的 `metrics.json` 会以 `SSPL3-04` **拒绝覆盖** ⇒ 必须走 `--out /tmp/...` 再替换。
- **完成判据**：① `bash scripts/test/cep_e2e_reconcile_check.sh` rc=0 **且** 加 `--mutations` 仍 rc=0 ② `test/cep_e2e_runs.jsonl` 新增条目的 `metrics_sha256` == 仓内该文件 sha256 ③ `git status` 中 `experimental/run-2026-11-30-ssp-l3/` 两件已替换。

**P1-2 · 两份「已起草待批准」improvement**：`cpptlm-tlm-unit-d7-unfreeze-pcie-endpoint-ip` · `cpptlm-tlm-unit-ppr18-two-bucket-cycle-report`（后者对应 `ADR-X.22` 的 PPR-18 两桶报出缺口：实现仍在首环 `fail_hard` 后 `return false` ⇒ 第二桶永不报出）。

- **角色**：user 批准 → planner 落三处。
- **完成判据**：① `.rddf/improvement-approved.md` 有对应段 ② improvement 的 `状态:` 行回填为已批准 ③ `.rddf/state/.planner-handoff.json` 的 `proposals_ready` 含该 `name`（**三处缺一即不算批准**）。

**P1-3 · `archive_verify_check` 的基线告警**（扫面 64 > 基线 47；rc 仍 0）。

- **事实校正**：`.gitignore:64` 忽略 `openspec/changes/archive/`，但 **87 个目录已 force-add 入库**（`git ls-tree -d --name-only HEAD openspec/changes/archive/ | wc -l` = 87）；磁盘 199；脚本按日期 ≥2026-11-12 过滤后：**磁盘 64 / 跟踪 53 / 基线 47**。⇒ 待决的不是「是否入库」这种二分。
- **两个选项**（须 user 裁决）：① 与脚本纪律一致：force-add 那 **11** 个未跟踪的新归档目录 + 基线 **47 → 53**（干净检出可见数）② 明文不 force-add：这些 change 在 CI 上**永不可校验**，基线必须 ≤ 干净检出可见数。
- **⛔ 禁止**：把基线升到 **64**（本机磁盘数）⇒ 干净检出只有 53 ⇒ **CI 必红**。
- **完成判据**：干净 worktree（`git worktree add /tmp/opencode/fresh HEAD`，用完 `git worktree remove`）上 `archive_verify_check` + `cep_registry_baseline_check` **双 rc=0**。

### P2 —— 已接受残留（⛔ 不要在下一轮「修」它们；细节以 ADR 为准）

| # | 项 | 指针 |
|---|---|---|
| 4 | `V24-1` / `V24-2a` / `V24-4` 的 ② 为**论证级** | `ADR-X.24:191-195` 分级表 |
| 5 | `V24-5` 的 ASan **未实跑**（D3 change **已归档**，不是「D3 待做」） | `ADR-X.24` SU 2026-12-13 |
| 6 | `V24-8 ⑤` 的 `DGpuBoard` 多卡并存**已接受**用 `DGpuSoc` 代理（改真身 = 公开 API 变更 ⇒ 须新 change） | `ADR-X.24:219` |
| 7 | `V24-1~V24-10` **未覆盖**的两条义务：D5「无工厂可路由 SHALL 输出一次 WARN」· D2 清理点 3「只清本 owner 的组定义」 | `ADR-X.24:202` |
| 8 | `ADR-X.22` 的 **R7 仍部分闭合**（跨壳错连面未关闭且未证实；witness = `no-op`）⇒ ⛔ 不得写「R7 完全闭合」 | `ADR-X.22:350` / `:531` |
| 9 | `ADR-X.22` 三条判据缺口：`exclude` 顺序无判别力载体 · `V22-2` 夹具顺序依赖 · `V22-23` 变异无专测 | `ADR-X.22:353-355` |
| 10 | 候选集交付面 **已于 2026-12-13/14 闭合**（AC-1~AC-9；AC-2 三方映射表 / AC-5 352 字符片段 / AC-9 交接包）—— ⚠️ 台账里的旧句「AC-2/AC-5/AC-9 未闭合」**已过期**，勿据此派工 | `.rddf/improvements/cpptlm-tlm-unit-b7-ambiguity-candidate-set.md:11` |
| 11 | S1 的 **3 条明示不承诺**：他人组名被覆盖后不可恢复 · 装配期看不到旧代 · 同工厂重入不在本案 | `ADR-X.24` SU「S1 收口」 |
| 12 | S1 的「恢复键用当前 `gen`」仅由 **debug 断言**覆盖（默认 Release 构建下未激活） | `design.md` §4（归档件） |

### P3 —— 范围外历史遗留（只记录）

| # | 项 | 现状（现场取） |
|---|---|---|
| 13 | `openspec validate --specs --strict` | **58 红 / 152**（94 passed）；58 份中 `cep-` 前缀 = **0** ⇒ 红的全是非 CEP 的 Purpose 占位 **46** + 正文 >500 **28**（重叠 **16**）。复算：`openspec validate --specs --strict --json` 后按 issue message 分桶 |

## 4. 下一轮起手

```bash
# 0) 角色（口令由 user 给；AI 不得代执行）
~/.config/opencode/scripts/role-switch.sh <architect|planner|builder|verifier|general> \
  --by user --session "$OPENCODE_SESSION_ID" --state-root /workspace/project/CppTLM

# 1) 现状快照（只读 · 见 §0.5）
git log --oneline -3; git status -sb; openspec list

# 2) 闸状态：期望 6 绿 + 1 红（红 = cep_e2e_reconcile_check = G-E）
ctest --test-dir build -j1 -R "^(cep_docs_sync_check|cep_registry_baseline_check|archive_verify_check|cep_doc_ref_check|cep_e2e_reconcile_check|cep_iag_gate_reconcile_check|cep_ssp_declaration)$"
#   ⚠️ 逐闸看输出：出现 [SKIP] / [DEGRADED] 的闸**不计入绿**，单独记一行（ArchForge 缺席时 cep_doc_ref_check 即此形态）

# 3) 本线主力回归（改 module_factory / module_group 后必跑；须 cwd = 仓根）
./build/bin/cpptlm_tests "[assembly-scope]"     # 参考快照 20 例 / 128 assertions
./build/bin/cpptlm_tests "[module],[group]"     # 参考快照 32 / 176
./build/bin/cpptlm_tests "[json-assembly]"      # 参考快照 55 / 272
./build/bin/cpptlm_tests "[pcie]"               # 参考快照 453 / 36777
bash scripts/test/cep_freeze_check.sh           # 参考快照：105 产物 hash 一致（105 = manifest 的 artifact_count）
bash scripts/test/docs_adr_index_check.sh       # 参考快照：73/73
bash scripts/test/docs_sync_check.sh --strict
bash scripts/test/rddf_stage_gate.sh

# 4) 现场取计数（⛔ 不要拿上面的参考快照当通过判据）
./build/bin/cpptlm_tests --list-tests "<tag>" | tail -2     # 用例数（--list-tests 须在 tag 之前）
./build/bin/cpptlm_tests "<tag>" -r compact | tail -2       # assertions 数（只能实跑取）
```

> **数字政策**：上列用例数 / assertions 是 **2026-12-14 的快照**（来源：`.rddf/reviews/cpptlm-module-group-assembly-failure-rollback-verify.md` §一/§三）。**assertions 数不可静态复算**（必须实跑），用例数可 `--list-tests` 复算。⛔ 不要把任何计数写成 AC 的通过判据。

## 5. 必读文件（按深度）

| 深度 | 文件 | 为什么 |
|---|---|---|
| **必读**（判据真源） | `docs/adr/ADR-X.24-module-group-assembly-scope.md` 的 §Status Update 2026-12-14「S1 收口」条（含 `V24-11` ①~⑧）与「与旧结论的关系」条 | 唯一判据真源；「与旧结论的关系」条专门防「据 `Accepted` 反推已全部验证」 |
| **必读**（残留口径） | `docs/adr/ADR-X.22-tlm-unit-assembly-surface-contract.md` 的 §Status Update 2026-12-14 条（R7 门槛 + Accept 后仍有效的限定 + 三条判据缺口） | R7 / 候选集交付面的现状 |
| 参考（数字来源） | `.rddf/reviews/cpptlm-module-group-assembly-failure-rollback-verify.md` · `…-instance-registry-fix-verify.md` · `…-gate-drift-reconcile-verify.md` | §4 快照数字的出处、闸逐闸 rc |
| 背景（不读也能干活） | `.rddf/reviews/ADR-X.24.md`（critic 3 轮 finding 处置）· `…-instance-registry-fix-handoff.md` | 为什么这么定 |

⚠️ 交接里若只写 ADR 编号（`ADR-X.24`），**文件名是** `docs/adr/ADR-X.24-module-group-assembly-scope.md`（零上下文会话需 grep 才找得到）。

## 6. 环境与坑（本会话实测）

| 坑 | 事实 |
|---|---|
| **构建耗时 / 重配** | 全量 40–55 min；增量 1 TU + 链接约 3–6 min；`-j2`。`test/` 用 `file(GLOB)` 且**无** `CONFIGURE_DEPENDS` ⇒ **新增测试文件必须重新 `cmake -S . -B build`** |
| **哪些闸对「工作树脏」敏感** | 用 `git diff --quiet` 的：`test/test_cep_tilelink_adapter.cc:757-760`（forbidden = `include/tlm/cep/sharer_tracker.hh` + `protocol_engine_base.hh` + `docs/adr` + `openspec/specs/cep-tilelink-runtime-engine/spec.md`）与 4 个 `cep_*_reverse_verify.sh`（`cep_adr_verification_carriers` / `cep_compound_graph` / `cep_flow_support` / `cep_freeze`）。`cep_spec_strict_check.sh` **不用** git diff（走全量 sha256 manifest，见其 `:133`）。`.rddf/state/*` 脏**不触发任何闸** ⇒ ⛔ 不要为「让闸变绿」去 revert/stash 状态文件 |
| **`cep_all` 与工作树无关** | `test/CMakeLists.txt:313`：`add_test(NAME cep_all COMMAND cpptlm_tests "[cep]" -r compact)` |
| **`archive_verify_check` 是「绿带告警」** | `checked > baseline` 只打印 ⚠️ 且 **rc=0** ⇒ 不要当红去修，也不要当绿而忽略告警 |
| **origin/main 曾被外部推进** | 本会话中途 origin/main 从旧基线跳到 `8d82d250`（非本会话 push）⇒ 判断「未 push」前先 `git status -sb` |
| **磁盘** | 曾 92% 满（2.3G 可用）；`git worktree add` 需 ~250MB（跟踪文件 250MB / `.git` 858MB）⇒ 用完必须 `git worktree remove` |
| **计数闸联动（复发面）** | 新增/删除 `openspec/specs/*`、`test/test_cep_*.cc`（现 89）或归档 change ⇒ `cep_registry_baseline_check` **立刻红**；须同批改 `.rddf/roadmap/objectives/obj-cep-platform-remaining.md §0.1`。**三处耦合**：计数函数 / 行标签 / `CHECKS` 正则（`cep_registry_baseline_check.py:160-175`）—— 一处不同步即 `rc=2 STRUCTURE-ERROR` |
| **冻结面授权链** | 改 `docs/adr/ADR-CEP-*` / `docs/architecture/07*.md` 与 `cep/*.md` / schema / `tools/*.py` / 3 个 cep spec ⇒ `bash scripts/test/cep_freeze_check.sh --update --authorized-by "Entry #N"`；**移出**冻结面须在台账 Entry 正文写声明行 `- 冻结面移出 <路径>:<理由>`（`cep_freeze_check.sh:26-31`，⛔ 不得以「正文提到该路径」冒充授权） |
| **台账自造 P 编号违规** | `obj-cep-platform.md` 在 `cep_docs_sync_check` 的扫描集合内 ⇒ 在该台账里提「口径外 P 编号」必须用排除语境措辞（词表 `scripts/test/cep_docs_sync_check.sh:461` 的 `EXCL_P`），否则自己把闸弄红（本会话踩过一次） |
| **`SELFTEST` 现状** | 脚本内共 **10** 条（`:547-563`），2026-12-14 **新增 3 条**（任务号形态必绿 / 裸编号仍必红 / doc15 阶段行必绿）—— 不要说「SELFTEST 三条」 |
| **commit 形态** | `git commit` 必须**单独成段**（禁 `cd … &&`、禁 `|`、禁命令替换）；消息含反引号时用 `-F <file>` |
| **ADR 索引** | 抽取 = `## Status` 首个非空行 + 该行**最后一个**词表命中；改状态后跑 `python3 scripts/docs/gen_adr_index.py --write` 再 `bash scripts/test/docs_adr_index_check.sh` |
| **归档目录默认不入库但已 force-add** | `.gitignore:64` 忽略 `openspec/changes/archive/`，但 **87 个目录已入库**（`git ls-tree`）；`openspec archive` 后 **active 目录的删除**必须 commit |
| **`archive_verify_check` 词面要求** | 归档验收报告必须含：`判据来源` ∧ (`判定` ∨ `逐条判定`) ∧ (`遗留` ∨ `遗留清扫`)。写成「判据真源」会被判「报告形态不成立」 |

## 7. 流程注记（跨写集改动）

角色写集真源 = `~/.config/opencode/lib/role-policy.ts` 的 `ROLE_WRITE_POLICY`（build.md 的机读块是它的投影）；机器层 role-gate 只拦 `edit`/`write` 工具，`shell` 写盘是**软约束**。本会话两处跨写集：

1. **builder** 改 `obj-cep-platform-remaining.md`（planner 写集）—— 已列入 `cpptlm-gate-drift-reconcile` 的 AC-9 allowlist（计划内）。
2. **本文件** 由 **general** 写入 `.rddf/handoffs/` —— 该目录**不在** planner / architect / builder 的显式写集内（builder 仅靠 `**` 放行）。

⇒ 待办（**无主责人**，需 user 指派）：把 `.rddf/handoffs/**` 显式写进某个角色的写集（建议 general 或 planner），否则每轮都要切角色才能更新交接。
