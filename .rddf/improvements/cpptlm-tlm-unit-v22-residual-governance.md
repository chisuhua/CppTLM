---
name: cpptlm-tlm-unit-v22-residual-governance
priority: P1
phase: phase-1
category: governance
type: chore
主题: 通用基础架构 (事务/错误/复位/拓扑/metrics) v1.2 治理完成
依赖: [ADR-X.22, cpptlm-tlm-unit-assembly-v22-closeout, cpptlm-tlm-unit-b7-ambiguity-candidate-set, cpptlm-tlm-unit-v22-evidence-backfill]
来源: ADR-X.22 2026-12-11 SU（无活载体风险 + AC-2 判据形式）+ critic 轮 1/2 的 SF-1/SF-2/SF-5/NIT-3 + metis 1 轮（21 findings）
生成时间: 2026-12-11
状态: "✅ 已完成 · 已闭合（planner 起草 · 治理面 · AC-1~AC-9 全闭合：AC-2/7/9 由 2026-12-13 交接包交付 · **AC-5 由 2026-12-18 change `cpptlm-tlm-unit-assembly-surface-purpose-fix` 闭合** —— `## Purpose` 占位改实质 Purpose（93 字符单行）⇒ `openspec validate tlm-unit-assembly-surface --type spec --strict --json` = `valid: true`（0 issue），`:181` 482 字符 < 500）"
roadmap_ref:
  project_id: 通用基础架构 (事务/错误/复位/拓扑/metrics) v1.2 治理完成
---

# cpptlm-tlm-unit-v22-residual-governance

**主题**: 通用基础架构 (事务/错误/复位/拓扑/metrics) v1.2 治理完成

## 架构依据

`ADR-X.22` 2026-12-11 SU 逐条登记的 16 项交办中，有**四项属治理面**（判据授权 / 载体归属 / 仓库级校验债 / 表述更正），它们与「代码怎么改」无关，但**不处理就会让已识别的残余静默失效**：

1. **无活载体 ⇒ 静默失效**（critic SF-1，援引本 ADR 自己的 2026-12-07 SU 体例）：「⚠️ **该义务当前无活载体** ⇒ 须由 planner **新建 change** + 在 `.rddf/improvement-suggestions.md` 登记（同 SF-1 体例）」。实测 `.rddf/improvement-suggestions.md` **无**「`ADR-X.22` F-14 / 假契约 / 候选集 / V22-10」任一登记行 ⇒ 契约缺陷与 R7 残余**实际无 owner**。
2. **F-14 载体同名撞车**（critic SF-2）：台账 `.rddf/roadmap/objectives/obj-tlm-unit-assembly.md:158` 里唯一的「F-14」= `cpptlm-eventqueue-tickevent-ownership` = **`ADR-X.23`** 的 F-14（`EventQueue`/`TickEvent` 泄漏）⇒ 而「归 F-14 全量修复载体」指的是 **`ADR-X.22`** 的 F-14（`ModuleGroup` 全局 instance 表按名覆盖）⇒ 两者**同名不同义** ⇒ 残余归属不可解析 ⇒ 需**具名载体**。
3. **AC-2 的判据形式缺授权**（critic + oracle）：improvement `cpptlm-tlm-unit-assembly-v22-closeout` 的 AC-2 字面要求「`openspec validate --specs --strict` = valid」⇒ **本仓不可满足** —— 全仓 `94 passed / 58 failed (152 items)`（时点 = commit `7d35b8b8` 后实测），**58 = failed spec 数**（issue 数另计）⇒ 与本 change 无关的既有治理债。⇒ architect **不得单方面降判据**（oracle：「ADR SU 不能单方面 retroactively 把 improvement 的未满足 AC 改写成 pass」）⇒ 需 **user 书面授权**（或 planner 经 user 授权代签）。
4. **表述与状态滞后**：V22-10 的「归档前置」表述实际是「先归档、后裁定」（**时序倒置**，已在 ADR SU 如实登记）⇒ 但该表述位于**已归档** change 的工件中 ⇒ 按仓纪「归档不可改」⇒ 正解是**文件末尾追加更正块**（同 AC-11 澄清块体例）。

⇒ **本份在 `ADR-X.22` 转 Accepted 的关键路径上**（`ADR-X.22:359` 把 AC-2 waiver 与具名载体列为剩余门槛⑤⑥）⇒ priority = **P1**（⛔ 非 P2）。

## 范围

- **In Scope**：
  1. **AC-2 的 post-hoc waiver**：由 **user 书面裁决**（或 planner 经 user 授权代签 ⇒ 须记授权来源）出具明确授权记录；建议形式 = ① 旧全称句 0 命中 ② change 级 strict validation 有效 ③ 归档前后**规范化 issue 集合逐项相等**（⛔ 非仅比计数 —— 修一个旧 issue + 新增一个 issue，计数仍不变）⇒ 并附**可归档的基线快照文件**（重建 recipe 见 AC-2）。
  2. **具名载体立项登记**：`cpptlm-module-group-instance-registry-fix`（承接 `ADR-X.22` F-14 的**组表覆盖风险** + 跨装配残留 + 失败清理误摘 + 剪枝缺口的**登记面与残余闭合**）⇒ **✅ 条件已解除**（architect 2026-12-11 候选集 SU 裁定 **K1+T1** ⇒ 剪枝修复成立，⛔ 不再是「分支 B ⇒ 不成立」的条件式范围）⇒ **✅ 草稿已建**（`.rddf/improvements/cpptlm-module-group-instance-registry-fix.md`，HARD-GATE 过）+ 在 `.rddf/improvement-suggestions.md` 登记。⚠️ **分工（不重复写）**：**剪枝缺口的实现**由 `cpptlm-tlm-unit-b7-ambiguity-implementation`（A）承接；本具名载体承接 F-14 的其余三类 + 残余闭合 ⇒ 四方分工见该载体 AC-6 与 A 的 AC-11。
  3. **本 spec 自身 strict-valid**：先跑 `--json` 取该 spec 的 issue **全集**并写进交接包（先测后写）⇒ 若只含 Purpose 类 ⇒ 归零后 rc=0；若同期 `:181` 被改写 ⇒ **须再复测一次**（改写后正文仍须 < 500 字符）。
  4. **仓级治理债登记**：以 `openspec validate --specs --strict --json` 的当前输出为真源（**n failed spec / m issue，时点 = <commit>**）⇒ 登记为独立治理债 ⇒ 并显式写明「**不作为** `ADR-X.22` 的前置依赖」（无关债务不应挟持本 ADR）。
  5. **表述更正**：在已归档工件（`cpptlm-tlm-unit-assembly-v22-closeout.md` 与对应 handoff）的**文件末尾追加更正块**（⛔ **不改历史正文** —— 遵归档不可改；先例 = AC-11 澄清块）⇒ 更正「归档前置」→「先归档、后裁定（时序倒置，已在 ADR 2026-12-11 SU 如实登记）」。
  6. **本轮已由 planner 直接完成（不属本 improvement 的 AC）**：objective §5 **row 12** → 「✅ 已归档（2026-12-10）」+ §11 sprint-review 行（§12 唯一写入方 = planner）；`.rddf/improvement-suggestions.md:141` 的过期断言（「row 12 仍为 🟢 可立项…请 planner 改」）已追加事实更正（保留 2026-12-10 的交接原文，不改写历史表述）。
- **Out Scope**：⛔ 不清全仓既有 failed spec（独立治理债 ⇒ 登记而非清零）· ⛔ 不改 `ADR-X.22` 正文 / 判据文本 / Status · ⛔ 不改实现 · ⛔ 不新建 ADR 级载体 · ⛔ 不动 `openspec/changes/archive/**`（含不改动已归档 change 的历史正文）· ⛔ 不改 `ADR-X.23` 的 F-14 范围（其载体 `cpptlm-eventqueue-tickevent-ownership` 独立立项）· ⛔ 不为「本 spec 自身 strict-valid」新建**第三条**治理轨（既有 `cpptlm-spec-purpose-batch1/3` 轨已覆盖 Purpose 修复 ⇒ 本份只登记并指向该轨）。

## Why

**为什么必须治理**：本仓已知的失效模式 = **义务无活载体 ⇒ 静默失效**（SF-1 原始事故）。本轮审出的 16 项交办若只留在 ADR 的 SU 里（文档记录），而不落到 **improvement + 登记行 + 具名载体**，则：
- `ADR-X.22` 转 `Accepted` 之后，这些残余**无人负责** ⇒ 契约缺陷（假契约 + 未取证 SHALL）长期留在系统契约里 ⇒ 按契约判定的 verifier 持续无法举证。
- AC-2 的判据形式若无 waiver，verdict cache 的 `verification_state=passed` 就只是**流程状态**，不构成判据依据（oracle 明确区分了二者）⇒ 归档门缺少正式授权依据 ⇒ ⇒ 本份是**归档门的授权依据**，不是可选项。

**为什么与「代码类」交办分开**：AC-2 waiver 需要 **user 授权**、载体立项需要**新载体**、仓级治理债与本 ADR 无关 ⇒ 混进代码类 improvement 会让「可立即开工的取证面」被「需外部授权的治理面」卡住 ⇒ ⇒ 拆开（本次 3 份的第 ③ 份）。⚠️ **但不做的事不被授权卡住**：本份中 **planner 可写**的项（objective row 12 / §11、suggestions 过期断言、登记行文本、表述更正块）**本轮直接完成**；仅真正需 user 授权的 AC-1 标为 **blocked**。

## What Changes

1. **AC-2 waiver 记录**：waiver 文件含**四字段**（授权人 / 日期 / 授权形式 / 三条判据口径）⇒ 授权人 = `user`（或 planner 经 user 授权代签 + 记授权来源）⇒ ⛔ 未获授权 ⇒ 该 AC 记 **blocked** + 交接包显式列出「因此该 ADR 的归档门不得静默通过」。
2. **可归档的基线快照**：以**归档前的树**重建 ⇒ recipe 见 AC-2（⛔ 归档已于 2026-12-10 完成 ⇒ **不可能「现在取」归档前快照** ⇒ 必须按指定 commit 重建）⇒ 产出排序后的 issue 集合 JSON（逐 spec 逐 issue）+「集合逐项相等」结论。
3. **具名载体立项**：建 `cpptlm-module-group-instance-registry-fix` improvement 草稿（5 段 + AC）⇒ 在 `.rddf/improvement-suggestions.md` 登记（**范围条件式**：architect 择分支 B ⇒ 不含剪枝修复）⇒ 与 ① 的分工（契约面 vs 实现面）写明。
4. **本 spec 自身 strict-valid**：先测（`--json` 取 issue 全集）后写 ⇒ 归零 Purpose 类 issue ⇒ rc=0 ⇒ 若命中「正文 >500」则归入既有 `cpptlm-spec-purpose-*` 轨，不另立轨。
5. **仓级治理债登记**：以命令输出为真源（n failed spec / m issue + 时点 commit）⇒ 登记为独立治理债 ⇒ 明确不作为本 ADR 前置。
6. **表述更正块**：在已归档 change 的 improvement 与 handoff **末尾追加**更正块（⛔ 不改历史正文）。
7. **登记行 fallback**：若 `.rddf/improvement-suggestions.md` 的写入被 role-gate 拒绝（历史先例：本文件由 builder 补登，`:47`）⇒ planner 产出**登记行文本**交 builder 落盘 + 留证（⛔ 不静默跳过）。

## Acceptance

- [x] **AC-1（AC-2 waiver · user 授权 · 决定性）**（✅ **2026-12-12 满足**（user 授权日 = 2026-12-11）：user 授权 planner 代签 ⇒ waiver 记录落 `.rddf/improvement-approved.md`「AC-2 waiver 记录」，含**四字段**（`授权人`/`日期`/`授权形式`/`三条判据口径`）可 grep + **授权来源**可追溯 ⇒ 本 AC 闭合）：存在 waiver 文件且含**四字段**（`授权人` / `日期` / `授权形式` / 三条判据口径）⇒ 授权人 = **`user`**（或 planner 经 user 授权代签 ⇒ 须记授权来源）⇒ 字段名可 grep。⚠️ **不可得处置**：未获授权 ⇒ 本 AC 记 **blocked** + 交接包显式写「**因此 `ADR-X.22` 的归档门不得静默通过**」⇒ ⛔ 未获授权前**不得**把 AC-2 判为 pass、⛔ 不得由 architect 单方面追认。
- [x] **AC-2（基线快照 · 可复算 recipe 写死）**（✅ **2026-12-13 闭合（builder 交付 · planner 核对）**：交接包 `.rddf/reviews/cpptlm-tlm-unit-v22-residual-governance-handoff.md` §0 已承载「逐项相等」结论（全仓 **118 / 118** · 本 spec **1 / 1**）+ 本 spec issue 快照 + 可复算 recipe（基线 `bcbe13a4` = `7d35b8b8^`）+ 「不可能现取快照」说明。原注：基线 recipe + 两侧规范化 issue 集合 + **逐项相等**结论（基线 118 / 当前 118 ⇒ 相等；本 spec 1 / 1 ⇒ 相等）已落 `.rddf/improvement-approved.md`「AC-2 waiver 记录」（含可复算 recipe 与内嵌快照）；⛔ **剩余**：本 AC 末句要求的「『逐项相等』结论入**交接包**」未完成 —— 交接包属 builder/verifier 写面（⛔ planner 不可写）⇒ 归交办项）：基线 = **`git show bcbe13a4:openspec/specs/tlm-unit-assembly-surface/spec.md`**（= 归档提交 `7d35b8b8` 的父提交 ⇒ 归档前树；⚠️ 归档已于 2026-12-10 完成 ⇒ **不可能现取**快照 ⇒ 必须按该 commit 重建）；当前 = 工作树版本；两侧分别跑 `openspec validate --specs --strict --json` ⇒ 产出**排序后**（spec id / requirement / level / message）的 issue 集合 JSON ⇒ `diff` 两个集合文件 ⇒ 「逐项相等」结论入交接包。⛔ **仅计数相等（94/58）不足为证**。
- [x] **AC-3（waiver 与已判 passed 的 verdict 对账）**（✅ **2026-12-12 满足**（user 授权日 = 2026-12-11）：对账对象 = `.rddf/state/verifier/.ac-verdict-cpptlm-tlm-unit-assembly-v22-closeout.json`（`verification_state: passed` / `failed_acs: []` / tip `693a7147`），其中 **AC-2 的 status = `partial`**（post-archive 判据，归档前 main spec 尚未被替换 ⇒ 字面未满足）⇒ 本 waiver 覆盖的正是**该条 partial** ⇒ 对账关系已在 waiver 文件内显式写明）：waiver 明确写它是 `.rddf/state/verifier/.ac-verdict-cpptlm-tlm-unit-assembly-v22-closeout.json`（`verification_state=passed`）的**唯一依据**（或该缓存状态被更新为带 waiver 的形态）⇒ ⇒ 归档门的「passed」有据可依，而非流程状态推断。
- [x] **AC-4（具名载体已立项登记 · 范围已确定）**（✅ **2026-12-12 满足**（user 授权日 = 2026-12-11）：草稿 `.rddf/improvements/cpptlm-module-group-instance-registry-fix.md`（7 AC · HARD-GATE 过）+ suggestions 登记行已加 + 范围**确定含剪枝修复**（SU 裁定 K1+T1 ⇒ 条件解除）+ 四方分工写明 ⇒ `ADR-X.22` F-14 的残余**有 owner**）：`cpptlm-module-group-instance-registry-fix` 有 improvement 草稿 + `.rddf/improvement-suggestions.md` 登记行 ⇒ 草稿范围**确定含剪枝修复**（architect 2026-12-11 SU 裁定 K1+T1 ⇒ **条件式范围解除**）⇒ 且四方**分工**写明（契约语义 = ① / 实现面 + delta + 判别用例 = A / 治理面 = 本份 / **F-14 组表覆盖 · 跨装配残留 · 失败清理误摘 + 残余闭合** = 具名载体）⇒ `ADR-X.22` F-14 的残余**有 owner**（SF-1 失效态解除）。⚠️ 若 suggestions 写入被 role-gate 拒绝 ⇒ 按 What Changes 7 的 fallback 留证。
- [x] **AC-5（本 spec 自身 strict-valid · 先测后写）**（✅ **2026-12-18 闭合**（change `cpptlm-tlm-unit-assembly-surface-purpose-fix` · commit 见 change 归档）：`## Purpose` 占位 → 实质 Purpose（93 字符单行）⇒ `openspec validate tlm-unit-assembly-surface --type spec --strict --json` = `valid: true`（0 issue）；`:181` 追加 SU 日期锚后 482 字符 < 500（未新增 >500 issue）；全仓 failed 58→57 / issue 118→117。原注：❌ 未闭合：实测本 spec 唯一 issue = **Purpose 段占位句**（WARNING）⇒ `--specs --strict` 下本 spec 仍 rc=1 ⇒ 归 `cpptlm-spec-purpose-*` 轨，⛔ 不在本 waiver 覆盖范围）：先跑 `openspec validate tlm-unit-assembly-surface --type spec --strict --json` 取该 spec 的 issue **全集**并写进交接包 ⇒ 若只含 Purpose 类 ⇒ 归零后 **rc=0**；若含「正文 >500」（`:181` requirement 段实测 **399 字符**、正文 **342 字符** ⇒ 当前**未**命中，但 ① 的改写可能使其命中）⇒ 则本 AC 降为「Purpose 类 issue 归零」，「严格 valid」归并入既有 `cpptlm-spec-purpose-batch1/3` 轨（**不另立第三条轨**）⇒ 且 ① 的 `:181` 改写落地后**须再复测一次**。
- [x] **AC-6（仓级治理债已登记 · 口径绑定时点 · 不挟持本 ADR）**（✅ **2026-12-12 满足**（user 授权日 = 2026-12-11）：见本文件末尾「## 仓级治理债登记（AC-6）」段 ⇒ **58 failed spec / 118 issue，时点 = commit `4fd37a6f`**；⚠️ 58 = failed **spec** 数，issue 数另计（118）⇒ ⛔ 不混排；且**不作为** `ADR-X.22` 的前置依赖）：以 `openspec validate --specs --strict --json` 的当前输出为真源，登记行写「**n failed spec / m issue，时点 = <commit>**」（当前实测：`94 passed / 58 failed (152 items)`，时点 = commit `7d35b8b8` 后；⚠️ **58 = failed spec 数**，issue 数另计 ⇒ ⛔ 不与 issue 数混排）⇒ 并显式写「**不作为** `ADR-X.22` 的前置依赖」。
- [x] **AC-7（表述更正块 · 不改历史正文）**（✅ **2026-12-13 闭合（builder 交付 · planner 核对）**：交接包 §1 已补 **handoff 侧更正块**（时序读法：先归档、后裁定；纯追加，⛔ 不改历史正文）；improvement 侧更正块此前已由 planner 追加。原注：closeout improvement 的更正块已追加（⛔ 纯新增，历史正文 0 删除）；⚠️ 该块为**候选集口径**澄清 ⇒ AC-7 要求的**时序倒置**（「归档前置」→「先归档、后裁定」）更正块已同批追加；⛔ **剩余**：**对应 handoff**（`.rddf/reviews/…-handoff.md`）的更正块归 builder 面（⛔ planner 不可写）⇒ 归交办项）：在 `cpptlm-tlm-unit-assembly-v22-closeout.md` 与对应 handoff 的**文件末尾**追加更正块，把「归档前置」更正为「先归档、后裁定（时序倒置，已在 ADR 2026-12-11 SU 如实登记）」⇒ 判据 = `git diff --numstat` 显示**纯新增**（⛔ 历史正文 0 删除）+ 追加块内含更正后的表述。
- [x] **AC-8（#16 / NIT-2 记录的载体）**（✅ **2026-12-12 满足**（user 授权日 = 2026-12-11）：`.rddf/reviews/ADR-X.22.md:206` §5 第 16 项存在且带「**仅记录**（⛔ 不改前序归档件）」标注）：`.rddf/reviews/ADR-X.22.md` §5 第 16 项（「前序 json-assembly 验收报告 AC-5 的『不依赖 init』专测在 `test/` 零命中」⇒ 前序报告过 claim）已被登记为「**仅记录、不修复**」⇒ 判据 = 该项在审稿报告 §5 中存在且带「仅记录」标注。
- [x] **AC-9（交接包 · 路径钉死 + 责任人）**（✅ **2026-12-13 闭合（builder）**：`.rddf/reviews/cpptlm-tlm-unit-v22-residual-governance-handoff.md` 已落（§0 快照与 recipe / §1 更正块 / §2 AC 逐条证据→等级→责任人 / §3 责任人映射）。原注：⛔ **归 builder**：交接包落 `.rddf/reviews/<change>-handoff.md`（⛔ planner 写集不含）⇒ 归交办项；⚠️ 本份各 AC 的**责任人**已在本文件「## 责任人映射」段写明，可直接转写）：交接包落 `.rddf/reviews/<change>-handoff.md`，列出本份各 AC 的证据命令 → 等级 → **责任人**（user 授权项 / planner 可写项 / builder 项）⇒ architect 与 AC owner 拿到即知谁欠什么 ⇒ 并记录 AC-1 未获授权时的「归档门不得静默通过」结论。

## Capabilities

- **新获得**：
  - 全部已识别残余（16 项交办）**有归属**：要么有 improvement 载体 + 登记行，要么有具名载体与责任人 ⇒ 不再「记录在案但无人负责」。
  - AC-2 的判据形式有**正式授权依据**（user 书面 waiver）+ 可复算的基线快照 ⇒ 归档门不依赖流程状态推断。
  - 本 capability（`tlm-unit-assembly-surface`）自身 **strict-valid**（或至少 Purpose 类 issue 归零）⇒ 后续 delta 合并有一个干净基线。
  - 已归档工件的表述**可更正而不改历史**（末尾更正块体例）。
  - objective / suggestions / ADR 三处状态一致（row 12 + 登记行 + §11 台账）—— **本轮已由 planner 直接落定**。
- **明确不获得**：
  - ⛔ **不获得**全仓 `--specs --strict` 全绿（既有 failed spec 属独立治理债 ⇒ 登记而非清零）。
  - ⛔ **不获得** `ADR-X.22` 转 `Accepted`（仍需 V22-2 / V22-10 / V22-21 三条判据闭合 —— 其中 V22-21 归 ①）。
  - ⛔ **不获得**任何实现修复。
  - ⛔ **不获得**「归档门已闭合」的结论（AC-1 未获授权时 ⇒ 该门**明确不闭合**）。

## Impact

- **受影响面**：`.rddf/improvement-suggestions.md`（登记行）· `.rddf/roadmap/objectives/obj-tlm-unit-assembly.md`（§5 row 12 + §11 —— **本轮已由 planner 完成**）· `.rddf/improvements/**`（本份 + 具名载体草稿）· `openspec/specs/tlm-unit-assembly-surface/spec.md`（`## Purpose`，由 builder 走 delta）· `.rddf/reviews/`（waiver + 交接包 + 基线快照）。
- **边界**：⛔ 不改实现 · ⛔ 不改 ADR 正文/判据/Status · ⛔ 不清全仓既有 failed spec · ⛔ 不新建 ADR 级载体 · ⛔ 不动 `openspec/changes/archive/**`（含不改动已归档 change 的历史正文）· ⛔ 不改 `ADR-X.23` 的 F-14 范围。
- **回滚**：治理工件（登记行 / 台账行 / waiver 记录 / 更正块）可逐项 revert；`## Purpose` 的 delta 一旦归档合入 main spec ⇒ 与既有 change 同理（归档后不可单元 revert）。
- **与 ADR 门槛的关系**：本份是 **`ADR-X.22` 转 Accepted 的前置之一**（`ADR-X.22:359` 的剩余门槛⑤⑥）⇒ ⛔ 不是「Accepted 之后再说」的可选项；但其 AC-1 需 **user 授权** ⇒ 若长期未授权 ⇒ 该门**明确不闭合**（而非静默通过）。
- **风险**：

| # | 风险 | 缓解 |
|:--:|---|---|
| R1 | AC-2 waiver 拿不到授权 ⇒ 归档门缺依据 | AC-1 的**不可得处置**（记 blocked + 显式写「归档门不得静默通过」）⇒ 缺口显性化，不静默降判据 |
| R2 | 具名载体立项后又被搁置 ⇒ 再次无主 | AC-4 要求 improvement 草稿 + 登记行**双证据** + 条件式范围 |
| R3 | 「本 spec 自身 strict-valid」被当作全仓门 ⇒ 误设前置 | AC-6 明确既有 failed spec **不作为**本 ADR 前置；AC-5 是「先测后写」，命中「正文 >500」则归既有轨 |
| R4 | 与 ① 并行改同一 spec ⇒ 复核结论过期 | AC-5 明写「① 的 `:181` 改写落地后**须再复测一次**」；落序建议 = Purpose 先行独立合入 → ① 的正文后合入 → 再复核 |
| R5 | role-gate 拦下 suggestions 写入 ⇒ 登记行缺失 | What Changes 7 的 fallback（planner 出文本 + builder 落盘 + 留证） |
| R6 | 已归档 change 的历史正文被改动 ⇒ 破坏归档不可改 | AC-7 判据 = `git diff --numstat` 纯新增（历史正文 0 删除） |

## metis 结论

> metis 1 轮（2026-12-11 · 两次会话合并）· 覆盖清单：`cpptlm-tlm-unit-b7-ambiguity-candidate-set` · `cpptlm-tlm-unit-v22-evidence-backfill` · `cpptlm-tlm-unit-v22-residual-governance`（本份）。

| # | Finding | 处置 |
|:--:|---|---|
| P0-2 | AC-6 是**今天已成立、零工作量的 AC**（row 12 与 §11 已完成），且漏了真正过期的一处 | **采纳**：objective row 12 / §11 / suggestions:141 的更正**本轮已由 planner 直接完成** ⇒ 移出 Acceptance（记入 What Changes 6 + Capabilities）；AC-7 只保留「归档前置」措辞的更正块 |
| P0-3 | 「AC owner」在仓内**无定义** ⇒ planner 自签 | **采纳**：授权人 = **`user`**（或 planner 经 user 授权代签 + 记授权来源）+ waiver 四字段可 grep + **不可得处置**（blocked + 归档门不得静默通过） |
| P0-5 | AC-2 未写死重建 recipe ⇒ 执行者会声称「取不到」而阻塞 | **采纳**：AC-2 钉基线 = `git show bcbe13a4:…`（= `7d35b8b8^`）+ `--json` + 排序后集合 diff + 显式「不可能现取快照」。⚠️ metis 给的 `69358b8c` 亦为归档前版本，但**更早一版**（其间有 json-assembly 的改动）⇒ 本份取**紧邻归档的父提交** `bcbe13a4`（已实测：该处旧全称句仍在 ⇒ 确为归档前树） |
| P1-9 | ① 的指针更正若仍指向「ADR-X.23 → ADR-X.22 F-14」⇒ 只是**换了一个死指针** | **采纳**：本份 AC-4 的载体一律为**具名载体** `cpptlm-module-group-instance-registry-fix` + 登记行（登记行本身即「可解析」的载体） |
| P1-11 | AC-4 缺实测基线；若 `:181` 命中「>500」则仅改 Purpose 不会 rc=0 | **采纳**：AC-5 改为「**先测后写**」（先取 issue 全集）+ 「>500」情形降级并归既有 `cpptlm-spec-purpose-*` 轨 + 「① 改写后须再复测」。⚠️ 实测：`:181` requirement 段 **399 字符** / 正文 **342** ⇒ 当前**未**命中（≥500 判据），但 AC 仍以实测为准 |
| P1-12 | 「58 项 WARNING」把 **failed spec 数** 与 **issue 数**混用 | **采纳**：AC-6 改为「n failed spec / m issue + 时点 commit」并显式说明「58 = failed spec 数，issue 数另计」；全份删掉「46 + 72」与「58」混排 |
| P2-13 | 「归档前置」措辞位于**已归档**工件 ⇒ 与「归档不可改」冲突 | **采纳**：AC-7 限定为**文件末尾追加更正块**（⛔ 不改历史正文）+ 判据 = `git diff --numstat` 纯新增 |
| 边界 | 载体范围在 architect 择分支 B 时会造出**没有对应工作**的 change | **采纳**：AC-4 的范围写为**条件式**（择 B ⇒ 不含剪枝修复）+ What Changes 2 |
| 边界 | ① / ③ 并行改同一 spec ⇒ 复核结论过期 | **采纳**：AC-5 明写「① 的 `:181` 改写落地后须再复测一次」+ 落序建议（Purpose 先行 → ① 正文 → 再复核）+ 风险行 R4 |
| 边界 | role-gate 可能拦下 planner 对 `improvement-suggestions.md` 的写入 | **采纳**：What Changes 7 的 fallback（planner 出文本 + builder 落盘 + 留证）+ AC-4 括注 + 风险行 R5 |
| P2-15 | 本份在 `ADR-X.22` 转 Accepted 的关键路径上（`:359` 剩余门槛⑤⑥）⇒ P2 不恰当 | **采纳**：priority 提为 **P1** + Why 点明「本份是归档门的授权依据，不是可选项」+ Impact 显式写「AC-1 未授权 ⇒ 该门明确不闭合」 |
| P2-21 | 缺 #16（NIT-2 记录）的载体 | **采纳**：AC-8 |
| P2-17 | ③ 应按「可写性」拆（planner 可写 vs 需 user 授权）⇒ 不做的小事不被授权卡住 | **部分采纳**：不拆成 4 份（用户已批准 3 份切分）⇒ 改以 **What Changes 6「本轮已由 planner 直接完成」** + 各 AC 标注写入方 + AC-1 的 blocked 处置 ⇒ 达成同一目的 |
| 隐藏意图 | ③ 的真实用途是**给已判 passed 的归档补合法性外衣**（归档已于 2026-12-10 完成 ⇒ waiver 不改变既成事实，价值只在「下次审计可引」） | **采纳**：AC-3 明写「waiver 是该 verdict cache `passed` 的**唯一依据**」⇒ 把「事后合法性」的定位写实，而非伪装成归档门守卫 |


---

## 仓级治理债登记（AC-6 · 口径绑定时点）

> **真源**：`openspec validate --specs --strict --json` 的**当前**输出（⛔ 非人工计数）· **时点 = commit `4fd37a6f`**（2026-12-12 实测）。

| 口径 | 值 | 说明 |
|---|---|---|
| **failed spec 数** | **58** | ⚠️ `58` = **failed spec** 数，⛔ **不与 issue 数混排**（issue 数另计 = **118**） |
| **passed spec 数** | **94** | — |
| **items 总数** | **152** | 与「94 + 58 = 152」自洽 ✅ |
| **issue 总数** | **118** | **全部 = `WARNING`，`error` = 0** ⇒ 无 error 级失败 |
| **本 spec（`tlm-unit-assembly-surface`）的 issue** | **1** | 唯一 = **Purpose 段占位句**（WARNING）⇒ 归 `cpptlm-spec-purpose-*` 轨（⇒ 本份 AC-5 未闭合的原因） |
| **与前序记录的一致性** | ✅ 一致 | `.rddf/reviews/cpptlm-tlm-unit-assembly-v22-closeout-handoff.md:109` 记「rc=1，94 passed / 58 failed (152 items)」⇒ **治理债未增未减** |

**⛔ 不作为 `ADR-X.22` 的前置依赖**（本债跨 spec 既有，与本 ADR 无关；`ADR-X.22` 的 Accepted 门槛**不含**「全仓 `--specs --strict` = valid」）。

**归属**：独立治理债 ⇒ 归既有 `cpptlm-spec-purpose-*` 轨（Purpose 占位类）+ Requirement 过长类；⛔ 不因 `ADR-X.22` 收口而扩大为前置。

## 责任人映射（AC-9 的可转写内容 · ⛔ 交接包本身归 builder）

| AC | 责任人 | 状态 |
|---|---|---|
| AC-1 waiver 授权 | **user**（2026-12-11 会话授权 planner 代签） | ✅ 已闭合（waiver 落 `.rddf/improvement-approved.md`） |
| AC-2 基线快照 + 逐项相等 | **planner**（已做，落 waiver 文件）· 交接包补写 = **builder** | ◐ 部分闭合（交接包未补） |
| AC-3 verdict 对账 | **planner**（已做，落 waiver 文件） | ✅ 已闭合 |
| AC-4 具名载体登记 | **planner**（草稿 + 登记行已做） | ✅ 已闭合 |
| AC-5 本 spec strict-valid | **planner**（归 `cpptlm-spec-purpose-*` 轨） | ❌ 未闭合（Purpose 占位） |
| AC-6 治理债登记 | **planner**（已做） | ✅ 已闭合 |
| AC-7 表述更正块 | **planner**（closeout improvement 已追加）· handoff 补写 = **builder** | ◐ 部分闭合 |
| AC-8 #16 载体 | **planner**（已核对 `.rddf/reviews/ADR-X.22.md:206`） | ✅ 已闭合 |
| AC-9 交接包 | **builder**（`.rddf/reviews/<change>-handoff.md`） | ❌ 未开工（⛔ planner 写集不含） |

## 交办（planner 侧收口后的剩余）

| # | 事项 | 承接方 | 落点 |
|---|---|---|---|
| 1 | 交接包补写「逐项 issue 集合相等」结论 + **时序倒置**更正块 + 本份 AC 的证据命令 → 等级 → 责任人 | **builder** | `.rddf/reviews/cpptlm-tlm-unit-v22-residual-governance-handoff.md` |
| 2 | 本 spec 的 Purpose 占位归零（⇒ AC-5 闭合） | planner / builder | ✅ **已闭合（2026-12-18）**：change `cpptlm-tlm-unit-assembly-surface-purpose-fix`（主 spec 直改 · `skip_specs: true`） |
| 3 | ① `b7-ambiguity-candidate-set` 的 AC-2 剩余项（**三方映射表**：实现行号 \| spec 句 \| 关系） | planner | ✅ **已闭合（2026-12-13）**：① 的 `## 附 A：三方映射表`（9 行 + 4 条机判命令）；③ 本项无剩余动作 |
