# Session Handoff: module-group F-14 / 闸漂移清理 / S1 机制（2026-12-14 会话收口）

> **用法**：作为新会话第一条消息，或说「按 `.rddf/handoffs/2026-12-14-module-group-and-gates.md` 继续」。
> **基线**：`d84d0613`（起点）→ `4a6fd514`（首次落盘）→ 本次修订见 `git log -1 -- .rddf/handoffs/`
> **状态**：`SUPERSEDED` by [`2026-12-15-d7-unfreeze-pcie-endpoint-ip.md`](./2026-12-15-d7-unfreeze-pcie-endpoint-ip.md)（2026-12-15 · P1-1 / P1-3 / P1-2-ppr18 均已收口）· **Supersedes**：无（本主题首份）· **Entry point**：**no**（索引 `.rddf/handoffs/README.md`）
> **细节参考**：[`2026-12-14-module-group-and-gates-appendix.md`](./2026-12-14-module-group-and-gates-appendix.md)（A 必读 · B 已接受残留 P2 · C 范围外 P3 · D 环境坑 · E 流程注记）
> **性质**：跨会话上下文（⛔ 不是 ADR、不是验收报告）· 判据真源见附录 A

**自检 4 条**（改本文件时对照）：① §4 每个命令在「仓根 + 已有 `build/`」下可单跑或标明前置 ② §3 每条 P1 有 **角色 + 首条命令 + 完成判据** ③ §2 每条裁决有**推翻条件** ④ 数字带来源或现场取。

## 0. 运行前置

| 前置 | 检查 | 不满足时 |
|---|---|---|
| **cwd = 仓根** `/workspace/project/CppTLM` | `pwd` | `configs` 的 `extends` / `archive_verify_check.sh` / `ssp_l3_run.sh` 全是仓根相对 ⇒ 非仓根会假红 |
| **`build/` 已配置** | `ls build/CMakeCache.txt build/bin/cpptlm_tests` | 干净 clone / 新 worktree 无 `build/` ⇒ 先 `./build.sh`（全量 40–55 min · `-j2`） |
| **`openspec` CLI** | `openspec --version` | 归档 / 校验全依赖 |
| **ArchForge** | `ls -d "${ARCHFORGE_DIR:-/workspace/main/ArchForge}"` | 脚本默认 `/workspace/main/ArchForge`；⚠️ `AGENTS.md` 写的 `/workspace/project/ArchForge/` 本机**不存在** ⇒ 跨机须显式 `ARCHFORGE_DIR=`，否则闸走 SKIP 仍 rc=0（**空转绿**） |

## 0.5 当前态快照（会变 · 现场取命令在 §4 第 1 步）

- `git status`：3 个 `.rddf/state/*`（`ledger.jsonl` / `role-claims.json` / `role.json`）`M` = **预期** ⇒ ⛔ 不要 `git checkout --` / `git stash`（会抹掉角色与台账）
- `openspec list`：**No active changes**（active 0 · KPI 0/3）
- `role.json`：**全局单点** —— 另一会话切角色会覆盖本会话角色 ⇒ 起手先确认；切换须 `--by user`
- `.rddf/state/.planner-handoff.json`：**陈旧**（`2026-12-11`）· 含 3 个已归档 proposal · **不含** `cep-ssp-l3-judgeability` ⇒ ⛔ 直接进 `rdd-builder` P0 会选错 / 被拒（见 P1-1）

## 1. 本会话完成了什么（只给指针）

F-14（D1/D2/D4/D5 + D3）· 闸漂移清理（7 → **6 绿 + 1 红**）· S1 机制 **(B)** 落 ADR → 实现 → 归档 — 台账 **#579 / #580 / #581–#582** · 验收报告见 `.rddf/reviews/*-verify.md` · 细节见附录。

## 2. 已裁决的决定（⛔ 不要重开）

| # | 决定 | 落点 | 推翻条件 |
|---|---|---|---|
| 1 | **G-4 = Accept**（`ADR-X.22` / `ADR-X.24` → Accepted；残留按已接受登记，⛔ **不得据 Accepted 反推「已全部验证」**） | 两篇 `## Status` + SU | user 重新裁决 · 残留被证实为缺陷（开新 change） |
| 2 | **S1 = ② 改机制 · 子方案 (B)** 失败时恢复旧代登记（⛔ (A) 装配期幻影 + 组覆盖丢失 · ⛔ (C) 空集陷阱） | `ADR-X.24` SU「S1 收口」+ `V24-11` ①~⑧ | 新证据证明 (B) 有不可接受缺陷（新 change） |
| 3 | **Q-1** `cep_docs_sync_check` = (b) 窄词法 + SELFTEST（⛔ 不按文件名 / 主题收窄） | `scripts/test/cep_docs_sync_check.sh` | SELFTEST 判别力不足 |
| 4 | **Q-2** 计数口径 = `git ls-files` 跟踪集（⛔ 磁盘枚举） | `scripts/test/cep_registry_baseline_check.py` + 登记册 §0.1 | 仅当归档全量入库（两口径等价）方可重议 |

## 3. 未闭合（P1 三条 · 可推进；P2 / P3 见附录 B / C）

### P1-1 · G-E：`cep_e2e_reconcile_check` 仍红

- **卡点**：正解在 `cep-ssp-l3-judgeability` **T5.6 / AC-17**，该 improvement `🟡 待立项`；`.planner-handoff.json` 是旧件 ⇒ **builder P0 无合法输入**
- **角色 / 顺序**：planner（刷新 handoff + 批准）→ builder（立项 → 实施）
- **首条命令**：`bash scripts/test/cep_e2e_reconcile_check.sh`（记红因首行，确认仍是 orphan）
- **⛔ 不能只做 T5.6**：依赖 T5.1–T5.4；T5.3 / T5.4 触冻结面 ⇒ 需 T5.9 `bash scripts/test/cep_freeze_check.sh --update --authorized-by "Entry #N"`（两次，各自 commit）· ⚠️ `ssp_l3_run.sh --run` 撞 `SSPL3-04` 覆盖保护 ⇒ 走 `--out /tmp/...` 再替换
- **完成判据**：① `cep_e2e_reconcile_check.sh` rc=0（且 `--mutations` rc=0）② `test/cep_e2e_runs.jsonl` 新条目 `metrics_sha256` == 仓内文件 sha256 ③ `experimental/run-2026-11-30-ssp-l3/` 两件已替换

### P1-2 · 两份待批准 improvement

`cpptlm-tlm-unit-d7-unfreeze-pcie-endpoint-ip` · `cpptlm-tlm-unit-ppr18-two-bucket-cycle-report`

- **角色**：user 批准 → planner 落三处
- **完成判据**：① `.rddf/improvement-approved.md` 有对应段 ② improvement `状态:` 行回填 ③ `.planner-handoff.json` 的 `proposals_ready` 含该 `name`（**三处缺一不算批准**）

### P1-3 · `archive_verify_check` 基线告警（扫面 64 > 基线 47；rc 仍 0）

- **事实**：`.gitignore:64` 忽略 archive 但 **87 目录已 force-add**；磁盘 199；≥2026-11-12 过滤后：磁盘 64 / 跟踪 53 / 基线 47
- **选项**（须 user 裁决）：① force-add 11 个未跟踪新归档 + 基线 47 → **53** ② 明文不 force-add（这些 change CI 永不可校验，基线 ≤ 可见数）
- **⛔ 禁止**：基线升到 **64**（本机磁盘数）⇒ CI 必红
- **完成判据**：干净 worktree（`git worktree add /tmp/opencode/fresh HEAD`）上 `archive_verify_check` + `cep_registry_baseline_check` **双 rc=0**

## 4. 下一轮起手

```bash
# 0) 角色（口令由 user 给；AI 不得代执行）—— 先看当前是谁
python3 -c "import json;print(json.load(open('.rddf/state/role.json'))['current_role'])"
~/.config/opencode/scripts/role-switch.sh <architect|planner|builder|verifier|general> \
  --by user --session "$OPENCODE_SESSION_ID" --state-root /workspace/project/CppTLM

# 1) 快照（§0.5）· 2) 闸：期望 6 绿 + 1 红（红 = cep_e2e_reconcile_check）
git log --oneline -3; git status -sb; openspec list
ctest --test-dir build -j1 -R "^(cep_docs_sync_check|cep_registry_baseline_check|archive_verify_check|cep_doc_ref_check|cep_e2e_reconcile_check|cep_iag_gate_reconcile_check|cep_ssp_declaration)$"
#   ⚠️ 逐闸看：出现 [SKIP] / [DEGRADED] 的闸不计入绿

# 3) 本线回归（改 module_factory / module_group 后必跑；cwd = 仓根）
./build/bin/cpptlm_tests "[assembly-scope]"     # 快照 20 例 / 128 assertions
./build/bin/cpptlm_tests "[module],[group]"     # 快照 32 / 176
./build/bin/cpptlm_tests "[json-assembly]"      # 快照 55 / 272
./build/bin/cpptlm_tests "[pcie]"               # 快照 453 / 36777
bash scripts/test/cep_freeze_check.sh           # 快照：105 产物一致
bash scripts/test/docs_adr_index_check.sh       # 快照：73/73
bash scripts/test/docs_sync_check.sh --strict
bash scripts/test/rddf_stage_gate.sh

# 4) 现场取计数（⛔ 不要把快照当通过判据）
./build/bin/cpptlm_tests --list-tests "<tag>" | tail -2     # --list-tests 须在 tag 前
./build/bin/cpptlm_tests "<tag>" -r compact | tail -2       # assertions 只能实跑取
```

> 数字政策：上列为 2026-12-14 快照（来源：`.rddf/reviews/cpptlm-module-group-assembly-failure-rollback-verify.md`）；assertions 不可静态复算。

## 5. 常见误读（⛔ 跳过前文照跑 §4 就会犯）

1. **把 P2 当 TODO**（修 S1 不承诺 / 补 ASan / 宣布 R7 闭合）—— P2 = 已接受残留；`ADR-X.22:531` 明禁写「R7 闭合」· **把 G-E 当「补台账条目就行」**—— 会造同路径双 sha ⇒ 走 T5.6（P1-1）
2. **把基线告警当红** ⇒ 升到 64 / force-add 199 —— 见 P1-3 · **见 `.rddf/state/*` M ⇒ checkout / stash** —— ⛔ 会抹掉角色与台账（§0.5）
3. **拿 Accepted 当「已全部验证」** —— §2 决定 1 · **直接进 `rdd-builder` P0** —— `.planner-handoff.json` 是旧件 ⇒ 先 planner 刷新（P1-1）
4. **在非仓根跑 §4** —— 多数脚本仓根相对 ⇒ 假红（§0）· **只看 ctest 的「6 绿 + 1 红」** —— 逐闸看 `[SKIP]` / `[DEGRADED]` 不计入绿

**附录**（细节）：[`2026-12-14-module-group-and-gates-appendix.md`](./2026-12-14-module-group-and-gates-appendix.md) — A 必读文件 · B 已接受残留 P2 · C 范围外 P3 · D 环境与坑 · E 流程注记。
