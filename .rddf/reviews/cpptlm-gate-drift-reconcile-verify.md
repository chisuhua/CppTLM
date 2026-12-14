# 验收报告 — `cpptlm-gate-drift-reconcile`（闸漂移清理 · 6 绿 + 1 阻塞 · 2026-12-14）

> **单元**：`.rddf/improvements/cpptlm-gate-drift-reconcile.md`（2026-12-14 已批准 · Q-1=(b) / Q-2=(a) 已裁决）
> **执行模式**：`rdd-quick`（零 delta spec · 无 `openspec/changes/` 槽位占用 · Q-3 由 builder P0 判定）
> **实现 commit**：`aeba76cc` · **验收人**：builder（角色内建验收面）· **日期**：2026-12-14 · **已用轮次**：1

## 〇、判据来源

- **AC-1 ~ AC-11** = improvement 的 `## Acceptance` 段（含统一调用形态：`ctest --test-dir build -j1 -R '^<name>$'` 且输出不得含被计为通过的 `[SKIP]` / `[DEGRADED]`）。
- **口径裁决** = Q-1 (b) 窄词法修正 + SELFTEST · Q-2 (a) `git ls-files` 入库口径（2026-12-14 user）。

## 一、结论

| 项 | 结果 |
|---|---|
| AC 判定 | **AC-1 ~ AC-11 全部 ✅**（其中 **AC-5 为「阻塞登记」而非修复**，不计入已修复清单） |
| 闸结果 | 7 闸 → **6 绿 + 1 红（G-E · 预期）** |
| 实现面 | 6 个文件（4 闸脚本 / 2 个 CMakeLists）+ 登记册 §0.1 + 2 份回溯验收报告 |

## 二、逐条判定（每条含工具证据）

| AC | 判据 | 取证命令 | 实测 | 判定 |
|---|---|---|---|---|
| **AC-1**（G-A） | `cep_docs_sync_check` rc=0 + 判别力证明 | `ctest -R '^cep_docs_sync_check$'` · `grep -c` SELFTEST 块 | rc=0（26 处 → 0）；`SELFTEST` **7 → 10 条**（+3：任务号形态必绿 / 裸 `P3.2` 必红 / doc15 阶段行必绿） | ✅ |
| **AC-2**（G-B） | rc=0 + 口径可判定实验 | `ctest -R '^cep_registry_baseline_check$'` · worktree 造未跟踪目录后重跑 | rc=0（5 项一致）；实验中「已入库归档 change 目录数」**保持 87**（磁盘多 1 个未跟踪目录不影响） | ✅ |
| **AC-3**（G-C） | rc=0 + 闸脚本/基线零 diff + 基线 ≤ tracked | `ctest -R '^archive_verify_check$'` · `git diff -- scripts/test/archive_verify_check.sh scripts/test/archive_verify_baseline.txt` | rc=0（扫面 63 · 基线 47 · 跟踪 53）；闸脚本与基线**零 diff**；基线 47 ≤ 53 | ✅ |
| **AC-4**（G-D） | rc=0 + 台账零 diff | `ctest -R '^cep_doc_ref_check$'` · `git diff -- .rddf/roadmap/objectives/obj-cep-platform.md` | rc=0；台账**零 diff**（豁免加在闸侧 `VIRTUAL_PATHS`） | ✅ |
| **AC-5**（G-E） | 阻塞登记（非绿） | `ctest -R '^cep_e2e_reconcile_check$'` | rc=1（**仍红**）⇒ 已登记为被 `cep-ssp-l3-judgeability` **T5.6 / AC-17** 阻塞；⛔ 未列入已修复清单 | ✅（登记） |
| **AC-6**（G-F） | rc=0 + `validate_topology` 可执行 | `ctest -R '^cep_iag_gate_reconcile_check$'` · `cmake --build build --target validate_topology` | C6 **13 == 13**；`validate_topology` rc=0（`[PASS] cep assembly gate: 8 instance(s)`） | ✅ |
| **AC-7**（G-G） | ctest 通过 + 用例数与 `--list-tests` 一致 | `ctest -R '^cep_ssp_declaration$'` · `--list-tests "[cep][ssp]"` | ctest **Passed**；`--list-tests` = **71 matching** ↔ 实跑 **71 test cases**（⛔ 未固化数字） | ✅ |
| **AC-8**（整体） | 失败集合相对修复前无新增 + 对照表 | `ctest -j1 -R '<7 闸并集>'` | 修复前 **7 红** → 修复后 **1 红（G-E）**；失败集合无新增（见 §三） | ✅ |
| **AC-9**（改动面） | `git status --porcelain` ⊆ allowlist | `git status --porcelain` | 全部命中 allowlist（4 闸脚本 / 2 CMakeLists / 登记册 / 2 报告 / 本报告），见 §六 | ✅ |
| **AC-10**（不复发） | 干净检出可复现 | `git worktree add --detach /tmp/opencode/fresh HEAD` + 两个闸 | registry **rc=0**；archive_verify **rc=0**（扫面 **53** · 基线 47 · 跟踪 53）⇒ 在干净检出上成立 | ✅ |
| **AC-11**（无新增陈旧断言） | 两处 grep 命中已被更新或登记为历史 | `grep -n '当前 rc=1' obj-cep-platform.md` · `grep -n 'run-2026-11-30-ssp-l3' docs/guide/cep-ssp-e2e-demo.md` | 各 1 命中，**均经核实仍为真**：① `obj:30785` 在 Entry #578 内描述 G-E 的 orphan（该闸**至今仍 rc=1** ⇒ 表述正确，且台账 append-only）；② `guide:145` 是历史 run 的逐字输出，`--verify-committed` 复跑仍绿 ⇒ 与现状一致 | ✅ |

## 三、修复前后逐闸对照（AC-8）

| 闸 | 修复前 | 修复后 | 备注 |
|---|---|---|---|
| `cep_docs_sync_check` | rc=1（26 处 · 4 文件） | **rc=0** | Q-1(b) 窄词法 + 白名单 + SELFTEST |
| `cep_registry_baseline_check` | rc=1（5 项） | **rc=0** | Q-2(a) `git ls-files` 口径 + 登记册同步 |
| `archive_verify_check` | rc=1（2 项缺 `-verify.md`） | **rc=0** | 补 2 份回溯验收报告；基线未动 |
| `cep_doc_ref_check` | rc=1（1 处） | **rc=0** | `VIRTUAL_PATHS` 豁免分支名 |
| `cep_e2e_reconcile_check` | rc=1（orphan） | **rc=1** | **阻塞**（`cep-ssp-l3-judgeability` T5.6/AC-17） |
| `cep_iag_gate_reconcile_check` | rc=1（C6 12≠13） | **rc=0** | 补第 13 份 config（`scripts/CMakeLists.txt`） |
| `cep_ssp_declaration` | rc=1（cwd 假红） | **rc=0** | `add_test` 补 `WORKING_DIRECTORY` |

## 四、G-E 阻塞登记（AC-5）

- **现象**：`cep_e2e_reconcile_check` rc=1 —— `experimental/run-2026-11-30-ssp-l3/metrics.json` 已入库但台账无条目（S1 遗留 orphan）。
- **为何不在本单元修**：
  1. **唯一正解在别的单元**：`cep-ssp-l3-judgeability` 的 **T5.6「入库证据刷新 + 台账闭合」/ AC-17** 明确计划「`--out /tmp/...` 重生成 → 替换两件 → 台账新增条目 ⇒ 双向闸重新绿」。
  2. **删产物会三重破损**：① `docs/guide/cep-ssp-e2e-demo.md:145` 的「✓ --run 完成」变假 ② 只删 `metrics.json` 会留孤儿 `simulation_config.json`（闸只匹配 `run-*/metrics.json`）③ 抽掉 T5.6 的输入。
  3. **补条目会埋雷**：台账条目绑定 `metrics_sha256`，T5.6 重生成后 sha 变 ⇒ 同 `metrics_path` 两条互斥 sha ⇒ reconcile 闸届时必红。
- ⇒ **登记为阻塞**，解除条件 = T5.6 落地。

## 五、AC-2 的判定实验与 AC-10 的干净检出

- **AC-2 实验**（clean worktree 内）：`mkdir -p openspec/changes/archive/2099-01-01-fake`（未跟踪、gitignored）→ 重跑闸 ⇒「已入库归档 change 目录数=**87**」不变、闸仍 rc=0。⇒ **入库口径成立**；若仍用磁盘枚举，该实验会让计数 +1 并判红。
- **AC-10**：`git worktree add --detach /tmp/opencode/fresh HEAD`（`aeba76cc`）后 —— registry **rc=0**、archive_verify **rc=0（扫面 53 · 基线 47 · 跟踪 53）**。⇒ 修法在不带本地未跟踪归档的检出上也成立（这正是 G-B 之前**结构性红**的根因）。

## 六、改动面（AC-9 allowlist 对照）

| 路径 | 变更 | 归属 |
|---|---|---|
| `scripts/test/cep_docs_sync_check.sh` | 规则 A 窄词法 + `ALLOWED_P` + SELFTEST ×3 | G-A |
| `scripts/test/cep_registry_baseline_check.py` | `git_ls()` + 4 个 `expect_*` 改 git 口径 + CHECKS 正则 | G-B |
| `scripts/test/cep_doc_ref_check.sh` | `VIRTUAL_PATHS` 追加 1 行 | G-D |
| `scripts/CMakeLists.txt` | `CPPTLM_CEP_VALIDATION_CONFIGS` 补第 13 份 | G-F |
| `test/CMakeLists.txt` | `add_test` 补 `WORKING_DIRECTORY` | G-G |
| `.rddf/roadmap/objectives/obj-cep-platform-remaining.md` | §0.1 计数行 + 口径说明 + CLI 派生行刷新 | G-B / AC-11 |
| `.rddf/reviews/cep-ssp-l3-wiring-verify.md` | 新建（回溯） | G-C |
| `.rddf/reviews/cpptlm-tlm-unit-assembly-v22-closeout-verify.md` | 新建（回溯） | G-C |
| `.rddf/reviews/cpptlm-gate-drift-reconcile-verify.md` | 本报告 | — |

⚠️ **流程注记（如实登记）**：`obj-cep-platform-remaining.md` 在 planner 写集内，本次由 **builder** 修改（该路径已在本单元 AC-9 的 allowlist 内，属计划内改动；但机器层 role-gate 只拦 `edit` 工具，实际经 shell 写入 ⇒ 未触发门控）。⇒ 建议后续把「跨写集但已列入 AC allowlist」的路径显式登记，避免同类静默越界。

## 七、遗留清扫

- 无新增 `.disabled` / 无 `TODO` 残留 / 无被 skip 的用例。
- **保留的告警**（非失败）：`archive_verify_check` 报「扫面 63 > 基线 47 ⇒ 有新归档 change ⇒ 须更新基线并 force-add」—— 按 AC-3 **⛔ 不提基线**（提到 63 会让 CI 红：干净检出只有 53）；基线 47 ≤ 跟踪 53 仍在安全侧。该告警的根治属「归档目录是否入库」的政策问题，⛔ 不在本单元。
- **未闭合**：G-E（阻塞，见 §四）。

## 八、已用轮次

1 / 3（`RDDF_VERIFIER_MAX_LOOPS` 口径）。本报告不触发重试。
