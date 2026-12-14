---
name: cpptlm-tlm-unit-b7-ambiguity-implementation
priority: P1
phase: phase-1
category: core-impl
type: feature
主题: 通用基础架构 (事务/错误/复位/拓扑/metrics) v1.2 治理完成
依赖: [ADR-X.22, cpptlm-tlm-unit-b7-ambiguity-candidate-set, cpptlm-tlm-unit-v22-evidence-backfill]
来源: ADR-X.22 2026-12-11 候选集口径裁定 SU（K1+T1 · 裁决一~八）+ oracle 轮 1（REJECT · 12 条建议）+ critic 轮 1（APPROVE_WITH_CONDITIONS · 10 SHOULD_FIX + 5 NITS）
生成时间: 2026-12-11
状态: "✅ **已实施并归档**（2026-12-14 planner 状态回填 · 归档目录 `openspec/changes/archive/2026-12-13-cpptlm-tlm-unit-b7-ambiguity-implementation/`（⛔ 归档目录不入库，per `.gitignore:64`）· 实施载体（A）· delta 合并进 `openspec/specs/tlm-unit-assembly-surface/spec.md` · 验收报告 `.rddf/reviews/cpptlm-tlm-unit-b7-ambiguity-implementation-verify.md`（11 AC：10 pass / 1 partial / 0 fail）· `ADR-X.22` V22-21 已回填 · ⚠️ **本条为状态漂移修正**：归档前状态字段仍写「✅ 已批准」⇒ 与实际归档态不符 ⇒ 据实回填）"
roadmap_ref:
  project_id: 通用基础架构 (事务/错误/复位/拓扑/metrics) v1.2 治理完成
---

# cpptlm-tlm-unit-b7-ambiguity-implementation

**主题**: 通用基础架构 (事务/错误/复位/拓扑/metrics) v1.2 治理完成

## 架构依据

- **`ADR-X.22` 2026-12-11 候选集口径裁定 SU**（`docs/adr/ADR-X.22-tlm-unit-assembly-surface-contract.md` 的 `## Status Update` 末条）—— 本载体是该 SU 的**唯一实现面落地载体**，承接其「裁决一~八」与「验收矩阵 T1~T16」。
- **活契约面**：`openspec/specs/tlm-unit-assembly-surface/spec.md:181` / `:195` / `:196`（「候选集含模块实例名与对象实例名」「装配树内某一实例名出现于不同来源」）—— 该 requirement 当前**强于实现**（`src/core/module_factory.cc:816-847` 的 `collect()` 遇同名即 `continue` ⇒ **同名模块的子树不参与收集**）⇒ **假契约**，须由本载体同时修实现与正文。
- **裁定要点**（本载体不得重新解释）：**K1**（单一符号命名空间：候选名 = 装配子树内任一工厂条目的实例名，**不区分动态类型**）+ **T1**（同名**不阻断子树遍历**）；回退形态 = **K1+T0**（⛔ 不叫「K2」或「窄契约」）。
- **既有取证资产**：`cpptlm-tlm-unit-v22-evidence-backfill`（已归档）已提供 **V22-2 / V22-10** 的判别力载体与 4 个决定性变异的记录 ⇒ 本载体**引用**之，⛔ 不重复实现（其 AC-5 的 `exclude` 用例除外，见 AC-7）。

## 范围

- **In Scope**：
  1. **main-spec delta**（4 条语义，缺一即契约/实现漂移复发）：① **K1 精确化**（候选集 = 装配树内**全部**实例名，**含模块实例名**，且**同名不阻断子树收集**）· ② **删除** B-7 requirement 内的 `host_ == nullptr` 句（属 B-3/V22-18 语义，ADR `:318` vs `:321-325`；⛔ 不动 `:160` 的 B-3 面同句）· ③ **F-14 指针正向替换**为 `ADR-X.22` F-14 + 具名载体 `cpptlm-module-group-instance-registry-fix`（⛔ 不改 `openspec/changes/archive/**`）· ④ **dotted `group:` 成员按「实例名部分」命中**（现实现按完整字符串比较 ⇒ **新增语义**）。
  2. **实现**：`collect()` 遇同名**仍遍历其子树**（同来源 / 不同来源皆然；不同来源时**登记歧义**）；判定点改为按**实例名部分**比较 + **专属错误消息**（含被歧义命中的名字）。
  3. **判别用例 T1~T15**（SU「裁决六」）：T1/T2/T3 的专属消息断言（排除 PPR-15 假绿）· T4/T5 钉住 K1 · T6 正控 · T7 `exclude` 前判定 · T8 wildcard · T9 dotted · T10 perspective · T11 顺序无关 · T13 零回归**前后 pass 集合差集** · T14 单跑 + 套件跑 · T15 来源定义的退化读法。
  4. **决定性变异 T12 的两个变体**：① 全量恢复 `collect()` 的 `continue` ⇒ T1/T2/T3 全红；② 半修版（「仅对同来源保留 `continue`」）⇒ **仅 T3 红**（T1/T2 只判全量剪枝）⇒ ⚠️ 半修版期望为**推演**，以**实测**为准并回报。
  5. **零回归（T13）**：覆盖 `grep -l '"group:' configs/*.json examples/**/*.json` 的**全部命中**（planner 实测 **7** 份）+ `[json-assembly]` + module-group + SimModule / GPU 层次测试 + 运行时生成拓扑 ⇒ 差集**为空**。⚠️ `configs/library_gpu_demo.json`（无 `group:` 且连接为空）**不得**充当「group 零新增报错」的核心证据（可作崩溃 / 性能回归）。
  6. **counterfactual witness 限期调查**（「去掉 guard ⇒ 产生错误绑定」）⇒ 结果如实记为「错误绑定 / no-op / PPR-15 / 其他」四选一，⛔ 不得为凑结论改写四选一。
  7. **`exclude` 用例归位**：现标题 / tag 写作 `V22-10`（`test/test_tlm_unit_json_assembly.cc:1183-1204`）⇒ 改到 **B-7 / V22-21 面**，并**同批更正**已入库证据报告（`.rddf/reviews/cpptlm-tlm-unit-v22-evidence-backfill-verify.md` + `-handoff.md`）中的用例计数与过滤口径。
  8. **落序守卫**：proposal 必须引用 architect SU 的 commit ⇒ ⛔ delta **不得**先于该 SU 落地（ADR `:348`）。
- **Out Scope**：⛔ 不改 `ADR-X.22` 正文 / 判据文本 / Status（architect 写集）· ⛔ 不改 `group:` 全局解析机制（`ModuleGroup::resolve` 的进程级组表/实例表）· ⛔ 不改 `exclude` 判定顺序 · ⛔ 不修 F-14 全量（组表按名覆盖 / 跨装配残留 / 失败清理误摘 ⇒ 归 `cpptlm-module-group-instance-registry-fix`）· ⛔ 不做 AC-2 waiver（③）· ⛔ 不把 `ADR-X.22` 转 Accepted · ⛔ 不处理同层重名 / 共享所有权 / 包含环（**独立**配置与所有权校验缺口，`validateConfig` 不查名字唯一性 ⇒ 另立缺口登记，⛔ 不得用「visited 去重」或「后者覆盖前者」合法化）· ⛔ 不改 requirement 标题 · ⛔ 不加实例名全局唯一性 SHALL · ⛔ 不占用 `cpptlm-tlm-unit-b7-ambiguity-candidate-set`（①）/`cpptlm-tlm-unit-v22-evidence-backfill`（②）的既有 AC。

## Why

**契约与实现已经分叉，且分叉的方式是「契约更强」—— 这不是可以靠读码解释掉的缺口。**

- main spec 的 B-7 requirement 说「装配树内某一实例名出现于不同来源」⇒ 蕴含**同名模块的子树也要参与候选集**；而实现的 `collect()` 遇同名即 `continue` ⇒ 该子树**整体不参与** ⇒ **同一份装配里，契约要求的名字收不到，实现收到的名字契约没写**。
- 该分叉在 **2026-12-10 的 closeout 归档时进入 main spec**（本仓已认定的「本次归档即引入 ⇒ 须修」类假契约）⇒ 越早修，越少下游把「实际行为」误当成契约。
- architect 已在 SU 中把目标态收敛为 **K1+T1**（含来源定义、排除项五类、验收矩阵 T1~T16、顺序与权责）⇒ **契约侧的决策已完成，缺的是实现侧与 delta 侧的落地载体** ⇒ 本载体补的正是这个缺口。
- 若不落地：V22-21 永远不可勾（候选集语义已定但实现仍剪枝 ⇒ 判据「实现满足」不成立）⇒ `ADR-X.22` 永远停在 23/24 ⇒ Accepted 的剩余门槛再多一条。

## What Changes

1. **实现**（`src/core/module_factory.cc` 的 `collect()` + Step 6 的 `group:` 判定点）：同名**不阻断子树遍历**；不同来源时**登记歧义**并继续遍历；判定按**实例名部分**比较；错误消息**专属**（含名字）⇒ 排除「任何硬错误都算通过」的假绿。
2. **main spec delta**（MODIFIED `tlm-unit-cross-layer-name-uniqueness`）：按上表 4 条语义改写 ⇒ 契约与实现**同批**落地（⛔ 不得分开先后漂移）。
3. **判别用例 T1~T15** + **决定性变异 T12 两变体** ⇒ 修复前后**有据可判**（不是读码级）。
4. **零回归差集**（T13）⇒ 「既有配置零新增报错」由**命令 + 差集**证明（⛔ 不用 rc=0 充数）。
5. **`exclude` 用例归位 + 同批更正已入库证据口径** ⇒ 证据不再归错判据。
6. **witness 限期调查** ⇒ harm 表述的未证实部分有明确结论位（四选一）。

## Acceptance

- [ ] **AC-1（delta 四条语义 · 一条不少）**：本 change 的 delta spec **显式**含 ① K1 精确化（全集 + 含模块实例名 + 同名不阻断子树收集）② 删除 B-7 requirement 的 `host_` 句（且 `:160` 的 B-3 面该句**仍在**）③ F-14 指针**正向**替换为 `ADR-X.22` F-14 + `cpptlm-module-group-instance-registry-fix` ④ dotted 成员按实例名部分命中；⇒ `grep -n "候选集" openspec/specs/tlm-unit-assembly-surface/spec.md` 逐处确认 `:181`/`:195`/`:196` 三句仍蕴含「装配树内全集」，且 `grep -n "ADR-X.23.*F-14" openspec/specs/tlm-unit-assembly-surface/spec.md` ⇒ **0 命中**。
- [ ] **AC-2（实现 · K1+T1 落地）**：T1/T2/T3 在**修复后**全红前为绿、修复后**专属消息**命中；`git diff --stat -- src/ include/` 在**每次变异后**为空（⛔ 变异残留零容忍）。
- [ ] **AC-3（T1/T2/T3 · 专属消息 + 判别力约束）**：三例均断言**专属错误消息 + 被命中名字**（⛔ 不断言 `ok == false` 即可）；T3 的独有名字**只**存在于「旧实现会剪掉的那一次同名模块」的子树内（若已被第一个同名模块暴露 ⇒ 夹具须重设计）。
- [ ] **AC-4（T4/T5/T9/T10）**：T4（模块名也是候选）· T5（module ↔ 非模块对象同名）· T9（dotted 成员按实例名部分命中）· T10（perspective：内层不歧义 / 外层歧义）各一例，均断言专属消息；T9 须证明**新增语义**确实生效（⛔ 不是沿用完整字符串比较的旧行为）。
- [ ] **AC-5（T12 · 决定性变异两变体）**：① 全量恢复 `continue` ⇒ **T1 / T2 / T3 全红**；② 半修版（「仅对同来源保留 `continue`」）⇒ **仅 T3 红**；⚠️ 半修版期望为**推演** ⇒ 以**实测**为准，实测不同则按实测改写本 AC 并回报 architect（⛔ 不得解释为「顺序无关」）。
- [ ] **AC-6（T13 · 零回归 = 前后 pass 集合差集）**：覆盖 `grep -l '"group:' configs/*.json examples/**/*.json` 的**全部命中** + `[json-assembly]` + module-group + SimModule / GPU 层次测试 + 运行时生成拓扑 ⇒ **差集为空**；命令与逐项结果留档于本 change 的 `design.md`。
- [ ] **AC-7（`exclude` 用例归位 + 同批更正已入库证据口径）**：该用例的标题 / tag 由 `V22-10` 改到 **B-7 / V22-21 面**（设计理由 =「`exclude` 选择连接成员，不能豁免非法歧义引用」）；**同批**更正 `.rddf/reviews/cpptlm-tlm-unit-v22-evidence-backfill-verify.md` 与 `-handoff.md` 中的用例计数与过滤口径（⛔ 不得留下「报告说 3 例、实际 2 例」的不一致）；⚠️ V22-10 判据**不依赖**该用例 ⇒ 其回填证据仍有效（回填行只引用两平面用例的 case 名级证据）。
- [ ] **AC-8（T6/T8/T11/T14/T15）**：T6 正控（歧义集扩大**本身**不报错）· T8 wildcard 与字面成员（隔离进程级注册表状态）· T11 声明顺序反转 / 重跑一致 · T14 每个新用例**单跑** + **随套件跑**结论一致 · T15 退化读法（顶层模块名被 `group:` 引用 ⇒ 正确读法**不**误判）。
- [ ] **AC-9（witness 限期调查 · 四选一）**：counterfactual witness 的调查结果如实记为「错误绑定 / no-op / PPR-15 / 其他」四选一，落盘于本 change 的 `design.md` + `.rddf/reviews/<change>-handoff.md`（⛔ 不得为凑结论改写；⛔ 不得写成「已证跨壳错连」）。
- [ ] **AC-10（落序守卫 · 提案先于 delta）**：本 change 的 `proposal.md` 引用 architect SU 的 commit（`docs/adr/ADR-X.22-tlm-unit-assembly-surface-contract.md` 的 2026-12-11 SU 条）⇒ ⛔ delta 不得先于该 SU 落地（ADR `:348`）；实现与 delta **同批**落地。
- [ ] **AC-11（登记行 + 与 ①③ 的分工 · 不重复写）**：本份在 `.rddf/improvement-suggestions.md` 有登记行；**分工表**写明「① = 契约语义决策包（AC-1 已由 architect SU 闭合，AC-3/5/7 转交本载体）· 本份 = 实现面 + delta 面 + 判别用例 · ③ = 治理面（AC-2 waiver + 具名载体登记）· `cpptlm-module-group-instance-registry-fix` = F-14 组表覆盖 / 跨装配残留 / 失败清理误摘」⇒ 各处**不重复写**同一职责（⛔ 不出现两份 AC 描述同一件事）。

## Capabilities

- **新获得**：
  - **候选集成为可实现的契约语义**：K1+T1 落到实现 ⇒ 「哪些名字算歧义」由**契约 + 判别用例**共同钉住，⛔ 不再由 `collect()` 的实现细节单方决定。
  - **main spec 不再强于实现**：假契约消除 ⇒ 归档态的契约面可信。
  - **判别力载体**：T1~T15 + T12 两变体 ⇒ 后续任何「同名跨壳」相关改动的**回归判据**从「读码判断」升级为「红/绿断言」。
  - **零回归可复算**：T13 的差集口径（命令 + 逐项留档）⇒ 「既有配置零新增报错」成为**可重跑**的判据。

## Impact

- **受影响面**：`src/core/module_factory.cc`（`collect()` + Step 6 `group:` 判定点）· `test/test_tlm_unit_json_assembly.cc`（+T1~T15）· `openspec/specs/tlm-unit-assembly-surface/spec.md`（delta 合入）· `.rddf/reviews/cpptlm-tlm-unit-v22-evidence-backfill-{verify,handoff}.md`（同批更正计数口径）· `.rddf/improvement-suggestions.md`（登记行 + 分工表）。
- **建议执行序**：本载体（实现 + delta + 判别用例）→ architect 回填 **V22-21**（保留「R7 部分闭合 / 跨壳错连未被证实」限定）→ ③ 的 AC-1（AC-2 waiver，需 user 书面授权）与 AC-4（具名载体登记）⇒ `ADR-X.22` 转 Accepted 的其余门槛。
- **角色闸 fallback**：若 `.rddf/improvement-suggestions.md` 的写入被 role-gate 拒绝 ⇒ planner 产出**登记行文本**交 builder 落盘 + 留证（⛔ 不静默跳过）。
- **边界**：⛔ 本载体**不提交** ADR 改动（回填归 architect）· ⛔ 不含 AC-2 waiver（③）· ⛔ 不含 F-14 全量修复。
- **回滚**：实现 + delta **同批**；delta **归档后不可单元 revert** ⇒ 回滚路径 = **另立修正 change**（改窄正文 + 还原 `collect()`）。
- **风险**：

| # | 风险 | 缓解 |
|:--:|---|---|
| R1 | 去剪枝扩大歧义集 ⇒ 既有配置**新**增硬错误 | AC-6 的**前后差集**（命令口径）+ AC-5 的两变体；⚠️ 实测红 ⇒ **停止实现与 delta**，由 architect **追加新 SU** 重裁（⛔ 不得自动回落） |
| R2 | 「同名模块不剪枝」引入 **T3 类假阳性**（同根同名子树内独有名字被误判歧义） | AC-3 的 T3 专属消息断言 + AC-8 的 T10 perspective（内层/外层可不同） |
| R3 | 契约与实现**分批落地** ⇒ 再次出现假契约 | AC-10（同批落地）+ AC-1（delta 四条语义逐条 grep 核对） |
| R4 | dotted 按实例名部分命中 ⇒ **误伤**合法 dotted 连接 | AC-4 的 T9（专属消息）+ AC-6 的差集（含全部 `group:` 配置） |
| R5 | 变异残留污染实现 | AC-2 的「每次变异后 `git diff --stat -- src/ include/` 为空」 |
| R6 | 共享所有权 / 包含环在合法 `unique_ptr` 模型外 ⇒ visited 讨论被误用为合法化 | ⛔ 本载体**不**引入任何 visited（按名 visited 会合并同名不同对象；全局按指针 visited 会漏来源路径）⇒ 归**独立校验缺口**登记 |
| R7 | `exclude` 用例归位 ⇒ **已入库**证据报告的计数口径失效 | AC-7 的**同批更正**（含 verify 报告 + handoff） |
| R8 | R7（`group:` 跨壳错连）危害链**未被证实** ⇒ 契约表述再次漂移 | AC-9 的四选一如实记录 + architect 回填时保留「R7 部分闭合」限定 |
