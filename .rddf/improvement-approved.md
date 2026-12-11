# 已批准 improvement 台账（planner 写集）

> **写入方**：planner（唯一）· **体例**：append-only（追加，不改写旧条目）。
> **用途**：登记「已批准」状态 + **post-hoc waiver 记录**（AC-2 waiver 的正式载体）。

## AC-2 waiver 记录（`ADR-X.22` 收口 · `cpptlm-tlm-unit-assembly-surface`）

| 字段 | 值 |
|---|---|
| **授权人** | `user`（2026-12-11 会话内明确「授权 planner 代签」） |
| **日期** | 2026-12-11（**授权日**；实测与落盘日 = 2026-12-12） |
| **授权形式** | **user 授权 planner 代签**（会话内明示；⛔ 非 user 亲笔签署文本，故本记录**如实标注为代签**并保留授权来源可追溯） |
| **授权来源** | 2026-12-11 会话：user 指令「授权 planner 代签」（同会话 user 指令「push / 批准 / 授权 planner 代签」）（对应 `cpptlm-tlm-unit-v22-residual-governance` 的 AC-1「授权人 = user，或 planner 经 user 授权代签 ⇒ 须记授权来源」） |
| **waiver 对象** | `ADR-X.22` 收口载体 `cpptlm-tlm-unit-assembly-v22-closeout` 的 improvement AC-2 —— 其字面要求「`openspec validate --specs --strict` = valid」在**仓库既有状态**下**不可满足**（58 个 failed spec 的 WARNING 全部跨 spec 既有，非本 change 引入）⇒ 以本记录代签该一条 |
| **三条判据口径** | ① **旧全称句 0 命中**（口径：**main spec 内**；⛔ 归档 delta / proposal 保留旧句属 openspec 标准做法，不纳入该判据）· ② **change 级 strict validation 有效**（口径：**归档时**对 `cpptlm-tlm-unit-assembly-v22-closeout` 执行；⚠️ 归档件已不在 active 集 ⇒ 当前不可复现 ⇒ 引用归档时记录 + 当前 `--changes --strict` 无对象）· ③ **归档前后规范化 issue 集合逐项相等**（⛔ 非仅比计数；规范化键 = `spec` / `level` / `path` / `message`，⛔ 不含 `line` —— 行号随正文改写位移，issue 本身不变） |

### 三条判据的实测结果（代签前的取证，非事后追认）

| 判据 | 命令 / 口径 | 实测结果 | 结论 |
|---|---|---|---|
| ① 旧全称句 0 命中 | `grep -c '同一装配内跨层同名实例 SHALL 为硬错误' openspec/specs/tlm-unit-assembly-surface/spec.md` | **0**（当前 main spec）；基线 `git show bcbe13a4:…` 处 **1** ⇒ 确证基线为**归档前树** | ✅ |
| ② change 级 strict 有效 | 归档时 `openspec validate cpptlm-tlm-unit-assembly-v22-closeout --strict` | **rc=0（valid）**，记录见 `.rddf/reviews/cpptlm-tlm-unit-assembly-v22-closeout-handoff.md:111`；当前 `openspec validate --changes --strict` ⇒ *No items found to validate*（rc=0，**无 active change** ⇒ 无新增 change 级失败面） | ✅（附复现限制说明） |
| ③ 逐项 issue 集合相等 | 基线树 `git worktree add --detach <tmp> bcbe13a4` ⇒ `openspec validate --specs --strict --json`；当前树同命令 ⇒ 规范化 + 排序 + `diff` | **全仓**：基线 **118** 条 / 当前 **118** 条 ⇒ **逐项相等 = True**；**本 spec**：基线 **1** 条 / 当前 **1** 条 ⇒ **逐项相等 = True** | ✅ |

### 本 spec 的规范化 issue 集合（基线 ≡ 当前，内嵌快照）

```json
[
 {
  "level": "WARNING",
  "message": "Purpose section is still a placeholder rather than a Purpose anyone wrote (the sentence `openspec archive` writes for a new capability, or a `TBD`/`TODO` marker left in its place). Replace it with what this capability is for, editing the main spec directly: a `## Purpose` in a delta is read only when the capability is created, so it cannot replace this one.",
  "path": "overview",
  "spec": "tlm-unit-assembly-surface"
 }
]
```

### 基线快照的可复算 recipe（第三方可独立复算）

```bash
# 1) 重建归档前树（基线 = 归档提交 7d35b8b8 的父提交）
git worktree add --detach /tmp/base-wt bcbe13a4
# 2) 两侧各取 issue 集合（注意 rc=1 是既有状态，非失败）
( cd /tmp/base-wt && openspec validate --specs --strict --json > base.json )   # rc=1
openspec validate --specs --strict --json > cur.json                          # rc=1
# 3) 规范化（键 = spec/level/path/message，⛔ 不含 line）后排序 ⇒ 逐项 diff
#    本 spec：1 vs 1 相等；全仓：118 vs 118 相等
# 4) 清理
git worktree remove /tmp/base-wt
```

### 与已判 passed 的 verdict 对账（AC-3）

| 项 | 值 |
|---|---|
| 对账对象 | `.rddf/state/verifier/.ac-verdict-cpptlm-tlm-unit-assembly-v22-closeout.json` |
| 该 verdict 的状态 | `verification_state: passed` · `failed_acs: []` · `codebase_commit: 693a7147` |
| 关键细节 | 其中 **AC-2 的 `status = "partial"`**（理由：AC-2 是 **post-archive** 判据 ⇒ 归档前 main spec 尚未被替换 ⇒ 字面未满足；其可判定形式已由 scratch 副本的真实归档预演取证） |
| 对账结论 | **本 waiver 覆盖的正是该条 `partial`** ⇒ 它把「partial 的字面形式」桥接为「可复算的三条判据形式」（旧全称句 0 命中 / change 级 strict 有效 / 逐项 issue 集合相等）⇒ **不改动**该 verdict 的 `passed` 结论，也不豁免任何 error 级 issue |

### 授权范围与边界

- **本 waiver 仅覆盖** AC-2 的**字面形式**（`--specs --strict` 全仓 valid）一条；⛔ **不**覆盖任何判据的实质内容、⛔ **不**豁免 `--changes --strict`、⛔ **不**豁免任何 error 级 issue。
- ⚠️ **既有治理债不因本 waiver 消失**：58 个 failed spec 的 WARNING（46 Purpose 占位 + 其余 Requirement 过长等）仍为**独立治理债**（归 `cpptlm-spec-purpose-*` 轨）⇒ 本 waiver 是**归档门的形式放行**，⛔ 不是「仓已 clean」。
- ⛔ **不构成** `ADR-X.22` 转 `Accepted` 的授权：其剩余门槛（V22-21 闭合 + 具名载体实现 + 本 waiver 之外的用户裁决）原样保留。
- ⛔ **不得**由 architect 单方面追认（`cpptlm-tlm-unit-v22-residual-governance` AC-1 明文）⇒ 本记录的授权来源链（user 会话授权 → planner 代签）可追溯。

### 后续承接

- ③ 的 AC-3（本 spec 自身 strict-valid）**仍未闭合**（本 spec 唯一 issue = Purpose 占位 WARNING ⇒ `--specs --strict` 下本 spec 仍 rc=1）⇒ 归 `cpptlm-spec-purpose-*` 轨，⛔ 不在本 waiver 覆盖范围。
- 交接包（`.rddf/reviews/<change>-handoff.md`）属 builder/verifier 写面（⛔ planner 不可写）⇒ 上表的取证结论由 planner 落在此文件 + ③ 的 improvement 内，**交接包补写**归 builder（登记于 `cpptlm-tlm-unit-v22-residual-governance` 的交办项）。
