# 附录 — `.rddf/handoffs/2026-12-14-module-group-and-gates.md` 的细节参考

> 主文件（[`2026-12-14-module-group-and-gates.md`](./2026-12-14-module-group-and-gates.md)）只留「起手可执行」的部分；
> 本文件放**细节表**（必读清单 / 环境坑 / 已接受残留 / 范围外现状 / 流程注记）。先读主文件。

## A. 必读文件（按深度）

| 深度 | 文件 | 为什么 |
|---|---|---|
| **必读**（判据真源） | `docs/adr/ADR-X.24-module-group-assembly-scope.md` 的 §Status Update 2026-12-14「S1 收口」条（含 `V24-11` ①~⑧）与「与旧结论的关系」条 | 唯一判据真源；「与旧结论的关系」条专门防「据 `Accepted` 反推已全部验证」 |
| **必读**（残留口径） | `docs/adr/ADR-X.22-tlm-unit-assembly-surface-contract.md` 的 §Status Update 2026-12-14 条（R7 门槛 + Accept 后仍有效的限定 + 三条判据缺口） | R7 / 候选集交付面的现状 |
| 参考（数字来源） | `.rddf/reviews/cpptlm-module-group-assembly-failure-rollback-verify.md` · `…-instance-registry-fix-verify.md` · `…-gate-drift-reconcile-verify.md` | 主文件 §4 快照数字的出处、闸逐闸 rc |
| 背景（不读也能干活） | `.rddf/reviews/ADR-X.24.md`（critic 3 轮 finding 处置）· `…-instance-registry-fix-handoff.md` | 为什么这么定 |

⚠️ 交接里若只写 ADR 编号（`ADR-X.24`），**文件名是** `docs/adr/ADR-X.24-module-group-assembly-scope.md`（零上下文会话需 grep 才找得到）。

## B. 已接受残留（P2 · ⛔ 不要在下一轮「修」它们；细节以 ADR 为准）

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

## C. 范围外历史遗留（P3 · 只记录）

| # | 项 | 现状（现场取） |
|---|---|---|
| 13 | `openspec validate --specs --strict` | **58 红 / 152**（94 passed）；58 份中 `cep-` 前缀 = **0** ⇒ 红的全是非 CEP 的 Purpose 占位 **46** + 正文 >500 **28**（重叠 **16**）。复算：`openspec validate --specs --strict --json` 后按 issue message 分桶 |

## D. 环境与坑（2026-12-14 实测）

| 坑 | 事实 |
|---|---|
| **构建耗时 / 重配** | 全量 40–55 min；增量 1 TU + 链接约 3–6 min；`-j2`。`test/` 用 `file(GLOB)` 且**无** `CONFIGURE_DEPENDS` ⇒ **新增测试文件必须重新 `cmake -S . -B build`** |
| **哪些闸对「工作树脏」敏感** | 用 `git diff --quiet` 的：`test/test_cep_tilelink_adapter.cc:757-760`（forbidden = `include/tlm/cep/sharer_tracker.hh` + `protocol_engine_base.hh` + `docs/adr` + `openspec/specs/cep-tilelink-runtime-engine/spec.md`）与 4 个 `cep_*_reverse_verify.sh`（`cep_adr_verification_carriers` / `cep_compound_graph` / `cep_flow_support` / `cep_freeze`）。`cep_spec_strict_check.sh` **不用** git diff（走全量 sha256 manifest，见其 `:133`）。`.rddf/state/*` 脏**不触发任何闸** ⇒ ⛔ 不要为「让闸变绿」去 revert/stash 状态文件 · 另：`cep_all` 只是 `cpptlm_tests "[cep]"`（`test/CMakeLists.txt:313`），不读 git diff |
| **`archive_verify_check` 是「绿带告警」** | `checked > baseline` 只打印 ⚠️ 且 **rc=0** ⇒ 不要当红去修，也不要当绿而忽略告警。另：归档验收报告必须含 `判据来源` ∧ (`判定` ∨ `逐条判定`) ∧ (`遗留` ∨ `遗留清扫`) —— 写成「判据真源」会被判「报告形态不成立」 |
| **origin/main 曾被外部推进** | 本会话中途 origin/main 从旧基线跳到 `8d82d250`（非本会话 push）⇒ 判断「未 push」前先 `git status -sb` |
| **磁盘** | 曾 92% 满（2.3G 可用）；`git worktree add` 需 ~250MB（跟踪文件 250MB / `.git` 858MB）⇒ 用完必须 `git worktree remove` |
| **计数闸联动（复发面）** | 新增/删除 `openspec/specs/*`、`test/test_cep_*.cc`（现 89）或归档 change ⇒ `cep_registry_baseline_check` **立刻红**；须同批改 `.rddf/roadmap/objectives/obj-cep-platform-remaining.md §0.1`。**三处耦合**：计数函数 / 行标签 / `CHECKS` 正则（`cep_registry_baseline_check.py:160-175`）—— 一处不同步即 `rc=2 STRUCTURE-ERROR` |
| **冻结面授权链** | 改 `docs/adr/ADR-CEP-*` / `docs/architecture/07*.md` 与 `cep/*.md` / schema / `tools/*.py` / 3 个 cep spec ⇒ `bash scripts/test/cep_freeze_check.sh --update --authorized-by "Entry #N"`；**移出**冻结面须在台账 Entry 正文写声明行 `- 冻结面移出 <路径>:<理由>`（`cep_freeze_check.sh:26-31`，⛔ 不得以「正文提到该路径」冒充授权） |
| **台账自造 P 编号违规** | `obj-cep-platform.md` 在 `cep_docs_sync_check` 的扫描集合内 ⇒ 在该台账里提「口径外 P 编号」必须用排除语境措辞（词表 `scripts/test/cep_docs_sync_check.sh:461` 的 `EXCL_P`），否则自己把闸弄红（本会话踩过一次） |
| **`SELFTEST` 现状** | 脚本内共 **10** 条（`:547-563`），2026-12-14 **新增 3 条**（任务号形态必绿 / 裸编号仍必红 / doc15 阶段行必绿）—— 不要说「SELFTEST 三条」 |
| **commit 形态** | `git commit` 必须**单独成段**（禁 `cd … &&`、禁 `|`、禁命令替换）；消息含反引号时用 `-F <file>` |
| **ADR 索引** | 抽取 = `## Status` 首个非空行 + 该行**最后一个**词表命中；改状态后跑 `python3 scripts/docs/gen_adr_index.py --write` 再 `bash scripts/test/docs_adr_index_check.sh` |
| **归档目录默认不入库但已 force-add** | `.gitignore:64` 忽略 `openspec/changes/archive/`，但 **87 个目录已入库**（`git ls-tree`）；`openspec archive` 后 **active 目录的删除**必须 commit |

## E. 流程注记（跨写集改动）

角色写集真源 = `~/.config/opencode/lib/role-policy.ts` 的 `ROLE_WRITE_POLICY`（build.md 的机读块是它的投影）；机器层 role-gate 只拦 `edit`/`write` 工具，`shell` 写盘是**软约束**。本会话两处跨写集：

1. **builder** 改 `obj-cep-platform-remaining.md`（planner 写集）—— 已列入 `cpptlm-gate-drift-reconcile` 的 AC-9 allowlist（计划内）。
2. **主文件 + 本附录** 由 **general** 写入 `.rddf/handoffs/` —— 该目录**不在** planner / architect / builder 的显式写集内（builder 仅靠 `**` 放行）。

⇒ 待办（**无主责人**，需 user 指派）：把 `.rddf/handoffs/**` 显式写进某个角色的写集（建议 general 或 planner），否则每轮都要切角色才能更新交接。
