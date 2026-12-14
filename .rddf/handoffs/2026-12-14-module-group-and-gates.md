# 交接 — module-group F-14 / 闸漂移清理 / S1 机制（2026-12-14 会话收口）

> **落点**：`.rddf/handoffs/`（本文件是**跨会话**上下文，不是 ADR、不是验收报告）
> **本会话起点**：`d84d0613`（module-group F-14 实施前）· **终点**：`d163bdbb`（已 push 到 `origin/main`）
> **判据真源**：`ADR-X.22`（**Accepted**）· `ADR-X.24`（**Accepted**，含 2026-12-14「S1 收口」SU）· 逐条证据在各 `.rddf/reviews/*-verify.md`

---

## 1. 本会话完成了什么（3 条线）

| 线 | 结果 | 关键载体 |
|---|---|---|
| **module-group F-14** | D1/D2/D4/D5 + D3 落地；`[assembly-scope]` 覆盖 V24-1~V24-10；补齐 `V24-3 ①`（失败点 = Step 4.5）与 `V24-3 ②`（三种复合壳 `ComputeCluster`/`TpcCluster`/`CepMeshInterconnect`）；`V24-8 ⑤` 的 `set_config` 早触发面改用**真实类** `PcieEndpointIP`（`V24-8c`） | 归档 `2026-12-13-cpptlm-module-group-{instance-registry-fix,unregister-delete-removal}` · `.rddf/reviews/cpptlm-module-group-instance-registry-fix-{verify,handoff}.md` |
| **闸漂移清理** | 7 闸 → **6 绿 + 1 阻塞**；口径固定（Q-1 窄词法 + SELFTEST · Q-2 `git ls-files`） | improvement `cpptlm-gate-drift-reconcile` · 台账 Entry **#580** · `.rddf/reviews/cpptlm-gate-drift-reconcile-verify.md` |
| **S1（D2 机制变更）** | 子方案 **(B) 失败时恢复旧代登记** 落 ADR（oracle APPROVE · critic 0 BLOCKER）→ 实现 → 归档 | improvement `cpptlm-module-group-assembly-failure-rollback` · `ADR-X.24` SU + `V24-11` ①~⑧ · 台账 **#581 / #582** · `.rddf/reviews/cpptlm-module-group-assembly-failure-rollback-verify.md` |

## 2. 已裁决的关键决定（⛔ 不要再重新讨论）

| 决定 | 内容 | 落点 |
|---|---|---|
| **G-4 = Accept** | `ADR-X.22` / `ADR-X.24` 转 **Accepted**；残留按「已接受」登记，⛔ 不得反推「已全部验证」 | 两篇 `## Status` + 2026-12-14 SU |
| **S1 = ② 改机制** | 子方案 **(B)**；⛔ (A) 清理推到 commit 点（装配期幻影 + 组名覆盖丢失）· ⛔ (C) 入口析构旧批（空集陷阱） | `ADR-X.24` SU「S1 收口」+ `V24-11` ①~⑧ |
| **Q-1（闸）= (b)** | `cep_docs_sync_check`：窄词法修正 + `SELFTEST` 三条（⛔ 不按文件名/主题收窄扫描面） | `scripts/test/cep_docs_sync_check.sh` |
| **Q-2（闸）= (a)** | 计数口径 = **`git ls-files` 跟踪集**（⛔ 不用磁盘枚举 —— 干净 clone 上结构性不等） | `scripts/test/cep_registry_baseline_check.py` + 登记册 §0.1 |

## 3. 未闭合清单

### P1 — 有明确载体、可推进

| # | 项 | 为什么现在不能做 | 起手动作 |
|---|---|---|---|
| **1** | **G-E**：`cep_e2e_reconcile_check` 仍红（`experimental/run-2026-11-30-ssp-l3/metrics.json` 已入库但台账无条目） | 唯一正解在 `cep-ssp-l3-judgeability` 的 **T5.6 / AC-17**；该 improvement 状态 = `🟡 待立项（待 rdd-builder P0 生成 proposal）` ⇒ **尚未立项** | 切 builder 走 `rdd-builder` P0 立项 → T5.0 勘察 → **T5.6「重生成产物 + 台账闭合」** → G-E **自愈**。⛔ 不要单方面删产物（三重破损）或补条目（与 T5.6 新 sha 撞成同路径双 sha） |
| **2** | 两份 **已起草待批准** | 缺 user 批准 | `cpptlm-tlm-unit-d7-unfreeze-pcie-endpoint-ip` · `cpptlm-tlm-unit-ppr18-two-bucket-cycle-report`（后者对应 `ADR-X.22` 的 PPR-18 两桶报出缺口：实现仍在首环 `fail_hard` 后 `return false` ⇒ 第二桶永不报出） |
| **3** | `archive_verify_check` 的**基线告警**（扫面 64 > 基线 47） | 政策问题：归档目录**不入库**（`.gitignore`）⇒ 磁盘数恒 > 跟踪数 | 先裁决「归档目录是否入库」；⛔ **不要把基线提到磁盘数**（干净检出只有 53 ⇒ CI 会红） |

### P2 — 已登记为「已接受残留」，不阻塞任何事

| # | 项 |
|---|---|
| 4 | `ADR-X.24` 的 `V24-1` / `V24-2a` / `V24-4` 的 ② 为**论证级**（分级表见 ADR `:191-195`） |
| 5 | `V24-5` 的 **ASan 未实跑**（由 D3 承接） |
| 6 | `V24-8 ⑤` 的 `DGpuBoard` 多卡并存仍用 `DGpuSoc` **代理**（`DGpuBoard::soc_` 私有且无 accessor） |
| 7 | `V24-1~V24-10` **未覆盖的两条义务**：D5「无工厂可路由 SHALL 输出一次 WARN」· D2 清理点 3「只清本 owner 的组定义」 |
| 8 | `ADR-X.22` 的 **R7 仍部分闭合**（跨壳错连面未关闭且未证实；witness = `no-op`）⇒ ⛔ 不得写「R7 完全闭合」 |
| 9 | `ADR-X.22` 的三条判据缺口：`exclude` 顺序无判别力载体 · `V22-2` 夹具顺序依赖 · `V22-23` 变异无专测 |
| 10 | 候选集交付面 AC-2 / AC-5 / AC-9 未闭合（AC-7 已闭合）—— 属**变更交付面**，不属 ADR 判据面 |
| 11 | S1 的 **3 条明示不承诺**：他人组名被覆盖后不可恢复 · 装配期看不到旧代 · 同工厂重入不在本案 |
| 12 | S1 的「恢复键用当前 `gen`」仅由 **debug 断言**覆盖（Release 下未激活） |

### P3 — 范围外历史遗留（只记录）

| # | 项 | 现状 |
|---|---|---|
| 13 | `openspec validate --specs --strict` | **58 红 / 152**（94 passed）；58 份中 `cep-` 前缀 = **0** ⇒ CEP 全绿；红的是非 CEP 的 Purpose 占位 46 + 正文 >500（28，重叠 16） |

## 4. 下一轮建议起手（可直接复制）

```bash
# 0) 角色（口令由 user 给；AI 不得代执行）
~/.config/opencode/scripts/role-switch.sh <architect|planner|builder|verifier|general> \
  --by user --session "$OPENCODE_SESSION_ID" --state-root /workspace/project/CppTLM

# 1) 现状快照（只读）
openspec list                    # 期望：No active changes
git log --oneline -10
ctest --test-dir build -j1 -R "^(cep_docs_sync_check|cep_registry_baseline_check|archive_verify_check|cep_doc_ref_check|cep_e2e_reconcile_check|cep_iag_gate_reconcile_check|cep_ssp_declaration)$"
# 期望：7 绿 + 1 红（cep_e2e_reconcile_check = G-E 阻塞）

# 2) 本线主力回归（改 module_factory / module_group 后必跑）
./build/bin/cpptlm_tests "[assembly-scope]"     # 20 例 / 128 assertions
./build/bin/cpptlm_tests "[module],[group]"     # 32 / 176
./build/bin/cpptlm_tests "[json-assembly]"      # 55 / 272
./build/bin/cpptlm_tests "[pcie]"               # 453 / 36777
bash scripts/test/cep_freeze_check.sh           # 105 产物 hash 一致
bash scripts/test/docs_adr_index_check.sh       # 73/73
bash scripts/test/docs_sync_check.sh --strict
bash scripts/test/rddf_stage_gate.sh
```

**推进 G-E 的最短路径**：`rdd-builder` P0 立项 `cep-ssp-l3-judgeability` → T5.0 勘察 → T5.6「重生成产物 + 台账闭合」→ `cep_e2e_reconcile_check` 自愈。

## 5. 环境与坑（本会话实测）

| 坑 | 事实 |
|---|---|
| **构建耗时** | 全量 40–55 min；增量 1 TU + 链接约 3–6 min；`-j2`（OOM-safe）。`test/` 用 `file(GLOB)` 且**无** `CONFIGURE_DEPENDS` ⇒ **新增测试文件必须重新 `cmake -S . -B build`** |
| **ctest 假红** | `cep_all` / `cep_spec_strict_check` / `cep_tilelink_adapter` 断言 `git_diff_quiet(forbidden) == 0` ⇒ 工作树脏时红，提交后恢复 |
| **`origin/main` 曾被外部推进** | 本会话中途 origin/main 从旧基线跳到 `8d82d250`（非本会话 push）⇒ 判断「未 push 数量」前先 `git status -sb` |
| **磁盘** | 曾 92% 满；`git worktree add` 需 ~250MB（跟踪文件 250MB / `.git` 858MB）⇒ 用完必须 `git worktree remove` |
| **计数不可固化** | `[pcie]` 用例数会漂（曾记 452/36779 vs 实测 453/36777）⇒ 一律命令现场取 |
| **台账自造 P 编号违规** | `obj-cep-platform.md` 在 `cep_docs_sync_check` 的扫描集合内 ⇒ 在台账里提「口径外 P 编号」必须用 `EXCL_P` 的**排除语境**措辞（含「口径 / 违规 / 白名单」等词），否则自己把闸弄红（本会话踩过一次） |
| **commit 形态** | `git commit` 必须**单独成段**（禁 `cd … &&`、禁 `|`）；消息含反引号时用 `-F <file>` |
| **ADR 索引** | 抽取 = `## Status` 首个非空行 + 该行**最后一个**词表命中；改状态后跑 `python3 scripts/docs/gen_adr_index.py --write` |
| **归档目录不入库** | `openspec archive` 后 active 目录的**删除**必须 commit（归档副本本身被 gitignore） |
| **`archive_verify_check` 词面要求** | 归档验收报告必须含：`判据来源` ∧ (`判定` ∨ `逐条判定`) ∧ (`遗留` ∨ `遗留清扫`) |

## 6. 流程注记（跨写集改动，供后续执法）

机器层 role-gate 只拦 `edit`/`write` 工具（`shell` 写盘是已知软约束）⇒ 本会话有两处跨写集改动：

1. **builder** 改 `obj-cep-platform-remaining.md`（planner 写集）—— 已列入 `cpptlm-gate-drift-reconcile` 的 AC-9 allowlist（计划内）。
2. **本文件** 由 **general** 角色写入 `.rddf/handoffs/`（该目录不在 planner / architect / builder 的**显式**写集内，靠 user 直接指示 + general 的 `**` 放行）。

⇒ 建议后续把「跨写集但已列入 allowlist / 由 user 指示」的路径**显式登记**到角色写集说明，避免同类静默越界。
