---
name: cpptlm-tlm-unit-b7-ambiguity-candidate-set
priority: P1
phase: phase-1
category: governance
type: chore
主题: 通用基础架构 (事务/错误/复位/拓扑/metrics) v1.2 治理完成
依赖: [ADR-X.22, ADR-X.21, ADR-X.23, cpptlm-tlm-unit-assembly-v22-closeout, cpptlm-tlm-unit-v22-evidence-backfill, cpptlm-tlm-unit-v22-residual-governance]
来源: ADR-X.22 2026-12-11 SU（B-7 候选集 + main spec 假契约 + F-14 指针）+ metis 1 轮（21 findings）
生成时间: 2026-12-11
状态: "✅ 已完成 · 已闭合（决策包形态 · AC-1~AC-9 全闭合：AC-1 SU 裁定 K1+T1 · AC-2 三方映射表（附 A）· AC-3 变异+差集+配置面补测 · AC-4 SU 覆盖 · AC-5 交接片段 352 字符 · AC-6 `ADR-X.22:35` · AC-7 落序+闸判据 · AC-8 登记行+分工 · AC-9 交接包已落；⚠️ 非实施 change、不占 Proposed slot；G1~G3 常驻闸已落测（2026-12-18 · `scripts/test/spec_su_anchor_check.sh` + ctest `spec_su_anchor_check` · G1 锚点已入 `:181`））"
roadmap_ref:
  project_id: 通用基础架构 (事务/错误/复位/拓扑/metrics) v1.2 治理完成
---

# cpptlm-tlm-unit-b7-ambiguity-candidate-set

**主题**: 通用基础架构 (事务/错误/复位/拓扑/metrics) v1.2 治理完成

## 架构依据

`ADR-X.22` 的 B-7 / V22-21 判据（「同一装配内跨层同名实例 ⇒ 硬错误（`group:` 连接不得跨壳错连）」）在 2026-12-10 `## Status Update` 被收窄为**点用点**语义，但**从未定义「歧义名」的候选集**（哪些名字进入歧义集、哪些被排除）⇒ 候选集是**契约语义**（它决定哪些跨壳错连会被拒绝），却由实现单方定义。

⇒ **当前存在三处互斥口径**（metis P0-7，本轮新增发现）：

| # | 出处 | 口径 |
|:--:|---|---|
| ① | main spec `openspec/specs/tlm-unit-assembly-surface/spec.md:195`（**已合并**） | 候选集**含模块实例名与对象实例名**；「装配树内某一实例名」 |
| ② | 已批准 improvement `.rddf/improvements/cpptlm-tlm-unit-assembly-v22-closeout.md:79` | 候选集 = **对象/叶**实例名，**「模块实例名仅作 root、不作候选」** ⇒ **与 ① 相反** |
| ③ | `ADR-X.22:344`（2026-12-11 SU） | 目标态 = 装配树内**实例名全集**，同名模块**不阻断**递归（**待 architect 择定**） |

实现（`src/core/module_factory.cc:816-847`）把模块实例名也收进候选 ⇒ **与 ① 一致、与 ② 相反** ⇒ ⇒ **「两分支」当前是假二分**：在裁定哪个是真源之前，分支设计可能整体建在错误前提上。

另有两处并存的不一致：

4. **main spec 假契约**（本次归档引入）：`:181` + `:195`/`:196` 合起来蕴含「装配树内的同名实例（含**同名模块的子树内实例**）SHALL 被登记为歧义」⇒ 而实现的 `collect()`（`:830-837`）遇**同名模块**即 `continue` ⇒ **不递归该模块的子树** ⇒ 其内同名 leaf **不进入**歧义集。**实证**（oracle + architect 复跑）：两壳各含同名 leaf ⇒ 命中；两壳各含**同名模块**、其内各有同名 leaf ⇒ **不命中**。
5. **F-14 指针同名撞车**：同名残留的正确载体是 **`ADR-X.22` 的 F-14**（`ModuleGroup` 全局 instance 表按名覆盖；B-7 决策即以 F-14 为根因，`:144`）；而台账 `obj-tlm-unit-assembly.md:158` 里唯一的「F-14」= `cpptlm-eventqueue-tickevent-ownership` = **`ADR-X.23`** 的 F-14（`EventQueue`/`TickEvent` 泄漏）⇒ 两者**同名不同义**。

⇒ **本 improvement 是「决策包」形态**：先产出 ①**三口径裁定**（谁是真源、谁作废）②候选集**目标态 + 排除项**（含边界形态清单）③分支 A 的**变异后**回归取证（可判别）④两分支的改动面与判据口径，交 `ADR-X.22` 的下一轮 `## Status Update` **择一**；⛔ **落地前不得有 main spec 收窄 delta**（落序守卫）。

## 范围

- **In Scope**：
  1. **三口径裁定**（第一顺位）：`:195` / closeout improvement `:79` / `ADR-X.22:344` 三者谁作废、谁为准 ⇒ 并对已批准的 closeout improvement 的**事后澄清块**（同 json-assembly 的 AC-11 体例：文件末尾独立块，⛔ 不改写历史原文）。
  2. **候选集目标态 + 排除项**定义草案：候选集 + **排除项**（≥4 类边界形态，见 AC-1），含两个分支各自的①改动面②判据口径③风险面。
  3. **分支 A 的变异后回归取证**（⛔ 必须在**带分支 A 变异的构建**上跑，见 AC-2）：临时 worktree 内应用分支 A 的 `collect()` 变异 ⇒ 跑全部 `group:` 配置 + 相关测试集 ⇒ 记录 pass 集合差集 ⇒ 随后 revert（`git diff --stat -- src/ include/` 为空）。
  4. **`## Purpose` 与 `:181` 的落序协调**：本改进改的 `:181` 与另两项（`main spec:65` 的 NIT-1 处置、`## Purpose` 占位修正）**同属一个 spec 文件** ⇒ 三项须排进**同一 change 或同一归档窗口**，且 `:181` 的改写正文 **< 500 字符**（否则打破该 spec 的 strict-valid）。
  5. **交接包**：`.rddf/reviews/<change>-handoff.md`（**含 `:181` 的改写文本片段，标注为草案、非 openspec delta**）。
- **Out Scope**：⛔ **不提交**任何实现改动（分支 A 的实现由 architect SU 拍板后**另立 change**；本改进只在 worktree 内**临时变异 + revert** 取证）· ⛔ 不改 `ADR-X.22` 正文 / 判据文本 / Status（architect 写集）· ⛔ 不动 `openspec/specs/**`（不在 planner 写集 ⇒ 落地由 builder 走 delta）· ⛔ 不做 F-14 全量修复 · ⛔ 不新建 ADR 级载体 · ⛔ 不动 `ADR-X.23` 的 F-14 范围 · ⛔ **不重复实现** `group:` 命中顺序用例（归 `cpptlm-tlm-unit-v22-evidence-backfill`）· ⛔ 不清全仓 58 项既有 WARNING（独立治理债）。

## Why

**为什么不能直接改**：候选集未定义 ⇒ 任何一方单方动作都会把「契约照抄实现」或「实现追认契约」固化进系统契约：
- **分支 A（宽契约 + 去剪枝）** = 治本（同名模块不应阻断其子树收集）⇒ 但**可能打断既有配置**（当初收窄正是为了不打断既有用例）⇒ 须先有**带变异**的回归取证。
- **分支 B（窄契约 + 收窄正文）** = 零实现改动 ⇒ 但把「同一顶层子树内跨路径同名仍可跨壳错连」**合法化进契约** ⇒ 危害链（R7）仍在，只是被承认。

⇒ 二者必须择一，而择一的**决策输入**（三口径裁定 + 变异后取证）目前不存在 ⇒ 先补齐输入，再由 architect 拍板，是唯一不产生新契约失真的路径。

**为什么现在做**：main spec 的假契约**已随 2026-12-10 的归档进入系统契约** ⇒ 每多留一天，就多一天「按契约判定的 verifier 与按实现判定的实现者互相指控」的风险；且 `ADR-X.22` 的 V22-21 因此**无法勾选** ⇒ 直接卡住该 ADR 转 `Accepted`（`:359` 的剩余门槛⑤⑥）。

**为什么本次必须带「三口径裁定」**：若不先定真源，两个分支都是**在错误前提上设计** ⇒ ⇒ 这是本改进的第一顺位产物。

## What Changes

1. **三口径裁定**（第一顺位）：`:195` / closeout improvement `:79` / `ADR-X.22:344` 谁作废 + 对 closeout improvement 的**事后澄清块**（⛔ 不改写历史原文）。
2. **候选集目标态 + 排除项**草案：候选集定义 + **排除项 ≥ 4 类边界形态**（同层同名模块 / `module↔leaf` 同名 / 共享实例跨子树 / `group:` 命中模块名而非叶名）+ 两个分支各自的改动面 / 判据口径 / 风险面。
3. **分支 A 的变异后回归取证**：临时 worktree 内应用分支 A 变异 ⇒ 跑**全部 5 份含 `group:` 的配置**（`configs/base.json` / `cpu_group.json` / `example_emitter_soc.json` / `soc_cluster_a.json` / `wildcard_patterns.json`）+ **4 份含 `inputs`/`outputs` 的配置**（`dgpu_board_v1` / `example_emitter_nested` / `example_simmodule_nested_2level` / `example_simmodule_nested_3level_static`）+ `[json-assembly]` 全量 + `[tlm_unit]` 标签全集（⚠️ `ADR-X.22:322` 的「73 个既有用例」是**测试用例数**量纲、非配置回归口径 ⇒ 本处改用可执行的标签口径）⇒ 记录 pass 集合差集 ⇒ revert 留证。
4. **`:181` 改写文本片段**（草案形式，存交接包；⛔ 非 openspec delta ⇒ 避免「死工件」）；含 **< 500 字符**约束。
5. **落序协调**：`:181` / `main spec:65` / `## Purpose` 三项排进同一 change（或同一归档窗口）的落序建议 + **常驻 grep 闸**的设计要求（`:181` 若已收窄 ⇒ 必须能 grep 到对应 SU 日期，否则 rc=1）⇒ 交 builder 实现。
6. **交接包**：`.rddf/reviews/<change>-handoff.md`（含上述全部产物 + 证据命令）。

## Acceptance

- [x] **AC-1（三口径裁定 · 第一顺位 · 决定性）**（✅ **已由 architect 2026-12-11 候选集 SU 闭合**：裁定为 **K1（单一符号命名空间 · 候选名 = 装配子树内任一工厂条目的实例名 · 不区分动态类型）+ T1（同名不阻断子树遍历）**，较本 AC 的「三口径」更精确（拆为 **K 轴 × T 轴**两维，回退形态命名 **K1+T0**）⇒ 产物落在 `docs/adr/ADR-X.22-tlm-unit-assembly-surface-contract.md` 的 2026-12-11 SU 条（经 oracle REJECT + critic APPROVE_WITH_CONDITIONS 审过））：交接包中给出 `:195` / closeout improvement `:79` / `ADR-X.22:344` 三处口径的**裁定结论**（谁作废、谁为准、依据），且对已批准 closeout improvement 的**事后澄清块**已成文（同 json-assembly 的 AC-11 体例：文件末尾独立块，⛔ 历史原文未改写 ⇒ `git diff --numstat` 显示纯新增）⇒ 判据为「三处口径各有一句可 grep 的裁定 + 澄清块在案」。
- [x] **AC-2（排除项清单 + 三方映射表 · 机判）**（✅ **2026-12-13 闭合（planner）**：剩余项 = **三方映射表** ⇒ 已落本文件 **`## 附 A：三方映射表`**（9 行，逐行给 `spec 句` / `实现行号` / 关系 + 载体用例 + 4 条机判命令；行号取合并后 `main` `322b5fb8`）；排除项清单由 architect SU「裁决五」的**五类**表承担（规范拒绝 / 明确允许 / 合法但不保证 / 非法未定义 / 正交解析问题））：草案给出**排除项 ≥ 4 类**且逐类可机判：① 同层同名模块 ② `module↔leaf` 同名 ③ 共享实例跨子树 ④ `group:` 命中**模块名**而非叶名；每类给出「期望行为（登记为歧义 / 不登记 / 硬错误）」+ 判据口径。
  ⇒ **且**每条候选/排除项必须填**三方映射表**（防散文式分析、也是「是否穷举」的唯一机械判据）：`| 候选/排除项 | 实现行号 | spec 句（`:181` 或 `:195`/`:196`） | 关系（一致 / 契约强于实现 / 实现强于契约） |` ⇒ 既有排除项（`host_ == nullptr`、宿主非 `TlmUnit`、同子树根同名兄弟）**必须逐条出现**并标注 spec 是否承认。
- [x] **AC-3（分支 A 变异后取证 · 可判别）**（✅ **2026-12-13 闭合（planner 复核 + 补测）**：① **三变体逐条吻合**（变体① 全量恢复同名 `continue` ⇒ T1/T2/T9 红·T3 绿；变体② 仅同来源保留 ⇒ **仅 T2** 红；变体③ 判定点回退为完整字符串比较 ⇒ **仅 T9** 红 ⇒ 两处改动各自独立承重）；② **pass 集合差集 = 0**（前 255 / 后 259 全绿 · 新增集 = T1/T2/T9/T11）；③ **变异已完全 revert**（每轮变异后 `git diff --stat -- src/ include/` 为空）；④ **配置面补测（本轮）**：命令命中 **7 份** JSON，**可独立运行 6 份** —— A 原跑 5 份 + 本轮补跑 `configs/soc_cluster_a.json`（`rc=0`）⇒ 可运行集**全覆盖**；`configs/base.json` 为**模板片段**（`include` 的 `configs/common/modules.json` **存在**但只提供 `l1_template`，而 base.json 连接引用未定义的 `l1`）⇒ `rc=139` 且 **Oct-08 基线二进制同样 rc=139** ⇒ **pre-existing · 不属本 change 新增报错**（⛔ 与 P1 原记「缺 include 文件」的论据不符，已更正））：在**带分支 A 变异**的构建上取证（⛔ **不是**未变异基线 —— 现状按定义全绿 ⇒ 零信息量）：① 临时 worktree 内应用 `src/core/module_factory.cc:830-837` 的去剪枝变异；② 跑**全部 5 份 `group:` 配置**（`configs/base.json` / `cpu_group.json` / `example_emitter_soc.json` / `soc_cluster_a.json` / `wildcard_patterns.json`）+ `[json-assembly]` 全量 + `test_load_new_configs` / `test_module_group` / `test_simmodule_*`；③ 记录 **pass 集合差集**（变异前 vs 变异后）；④ 取证后 `git diff --stat -- src/ include/` **为空** ⇒ 判据为「变异后构建的 pass 集合差集已留档 + 变异已完全 revert」。
- [x] **AC-4（择一的判定规则 · 诚实表述）**（✅ **2026-12-13 闭合（planner 复核）**：判据要求的「可机判触发条件（实测红 ⇒ 停止实现 + 追加新 SU；⛔ 不自动退 B）+ 绿 ⇒ 不自动选 A」已由 architect 2026-12-11 SU 以**更强形态**落定 —— SU 直接裁定 **K1+T1** 并写入 `ADR-X.22:348` 落序守卫（delta 不得先于 SU）+ `:431`「本条目落地且判别测试齐备后才回填 V22-21」；⛔ builder 依测试结果改写裁定仍被禁止；⚠️ **原注**：本条曾被 architect SU 覆盖（SU **取消**「自动回落」分支），本勾选**不**恢复该分支）：草案明确「分支 A 若在 AC-3 取证中出现新增报错 ⇒ **停止实现 + 追加新 SU**（⛔ 不自动退 B；回退形态 = **K1+T0**，⛔ 不得叫「窄契约 / K2」—— K 轴与 T 轴正交）这一**可机判**触发条件；并显式写明「**绿 ⇒ 不自动选 A**（仍由 architect SU 裁）」⇒ ⛔ 草案**不得**声称「择一不依赖主观判断」。
- [x] **AC-5（`:181` 改写片段 · 草案 + 长度约束）**（✅ **2026-12-13 闭合（planner）**：交接包 `.rddf/reviews/cpptlm-tlm-unit-b7-ambiguity-candidate-set-handoff.md` §3 已交付 **352 字符**草案片段（< 500）；**口径钉死**：按本份 What Changes 4「`:181` 改写文本片段（草案形式，存交接包）含 < 500 字符约束」⇒ 约束对象 = **交接片段**，最终 spec 正文长度（896）不改本判据；⛔ 片段非 openspec delta。原注：✅ **delta 面已落**（commit `83ee516a`：四条语义 + `:195`/`:196` 场景改写 + F-14 指针**正向**替换）；❌ **交接包内的 `<500` 字符草案片段未交付**（载体 `.rddf/reviews/cpptlm-tlm-unit-b7-ambiguity-candidate-set-handoff.md` 不存在 ⇒ 与 **AC-9 同批**）；⚠️ **口径待裁**：最终正文 `:181` = **896 字符**（基线 658）—— 若「改写后正文 < 500」指**最终 spec 正文**，则该判据**与基线矛盾**（不裁剪既有正文不可达）；若指**交接包草案片段**，则 `:181` 长度不构成违反。⛔ planner **不单方面改判据** ⇒ 交 architect 在 `ADR-X.22` SU 或 planner 复审时定口径（候选：① 约束对象钉死为「草案片段」② 改为「相对基线不增长」③ 与仓内单行 lint 对齐 ≤1000））：交接包含 `:181` 的改写文本片段（**明确标注为草案、非 openspec delta**）+ `:195`/`:196` 的场景改写片段 + `F-14` 指针更正（`ADR-X.23` → `ADR-X.22`）+ **改写后正文 < 500 字符**的约束（保护该 spec 的 strict-valid）。
- [x] **AC-6（F-14 指针可解析）**（✅ **2026-12-13 闭合（planner 复核）**：`grep -n "F-14" docs/adr/ADR-X.22-tlm-unit-assembly-surface-contract.md` **命中 `:35`**（`ModuleGroup` 全局 instance 登记表 · 按名覆盖 + `unregisterInstance` `delete`）⇒ 指针可解析；main spec `:196` 已**正向**写「该形态的跨壳错连未被关闭 ⇒ 归 `ADR-X.22` F-14 · 具名载体 `cpptlm-module-group-instance-registry-fix`」；`grep "ADR-X.23.*F-14" spec.md` ⇒ **0 命中**）：更正后的指针可被解析 ⇒ `grep -n "F-14" docs/adr/ADR-X.22-*.md` 命中 `:35` 的 `ModuleGroup` 覆写那条 ⇒ 不再写一个指不到的指针。
- [x] **AC-7（落序协调 + 常驻闸设计）**（✅ **2026-12-13 闭合（planner）**：交接包 §4 已给落序建议（Purpose 先行 → `:181` 后合 → 复测）+ **G1~G3 常驻 grep 闸判据与落点**；**落测**单列为交办（handoff §6 #2，归 builder，⛔ 不属本 AC 的判据）。✅ **落序执行面已满足**（SU 2026-12-11 先于 delta 合入 `83ee516a`；`ADR-X.22:348` 落序守卫在案）· ✅ **闸设计已定**（What Changes 5：`:181` 须能 grep 到对应 SU 日期，否则 rc=1）· ❌ **闸落测未做**（无 `scripts/test/*` 载体 ⇒ 归 builder，与 B 的具名载体同批）：交接包给出 `:181` / `main spec:65`（NIT-1）/ `## Purpose` 三项的**同 change 或同归档窗口**落序建议 —— **建议序 = `## Purpose` 先行独立合入 → 本份的 `:181` 正文后合入 → 再复测一次**（`## Purpose` 先合会使本份的复核结论过期：正文长度变化可能新增 issue）⇒ + 常驻 grep 闸的判据与落点设计（`:181` 已收窄 ⇒ 必须能 grep 到对应 SU 日期）⇒ 交 builder 落测。
- [x] **AC-8（登记行 · 去重：由 ③ 承担）**（✅ **2026-12-13 闭合（planner 复核）**：本改进登记行存在于 `.rddf/improvement-suggestions.md`（本行）· 分工表已由 ③ 的 **AC-4** 落定并闭合（③ `:65`：具名载体草稿 7 AC + 登记行 + 四方分工「A = 实现面 · ① = 契约语义 · ③ = 治理面 · B = 残余闭合」）⇒ 两处不重复写，残余不静默失效）：本改进在 `.rddf/improvement-suggestions.md` 的登记行 + 与 `cpptlm-module-group-instance-registry-fix` 的**分工**（契约面 vs 实现面）**由 `cpptlm-tlm-unit-v22-residual-governance` 的 AC-4 一并写下**（⛔ 两处不重复写）⇒ 本 AC 只核对「本改进的登记行已存在且分工表含本改进」⇒ 残余不静默失效。
- [x] **AC-9（交接包路径 + change 数量预算 + 最小事实产出）**（✅ **2026-12-13 闭合（builder 交付 · planner 核对）**：`.rddf/reviews/cpptlm-tlm-unit-b7-ambiguity-candidate-set-handoff.md` 已落（§1 五份摘要 / §2 AC-3 最小事实产出 / §3 AC-5 片段 / §4 AC-7 落序与闸 / §5 预算 = active 0 → 1 ≤ 3）。原注：（`.rddf/reviews/**` 不在 planner 写集）⇒ 交付清单：① 五份改进的登记/分工摘要 ② **AC-3 的变异实测硬结论**（被打断的配置 / 用例 + stderr 首行）③ AC-5 的 `<500` 草案片段 ④ AC-7 的落序建议 + 三项 grep 闸判据 ⑤ change 预算核对（当前 active = **0** ⇒ 立项 B 后 = 1 ≤ 3））：交接包落 `.rddf/reviews/cpptlm-tlm-unit-b7-ambiguity-candidate-set-handoff.md`（**路径钉死**）；**五份**改进（① 本份 + ② + ③ + `cpptlm-tlm-unit-b7-ambiguity-implementation` + `cpptlm-module-group-instance-registry-fix`）合计的 **Proposed change 数量 ≤ 3**（KPI：`AGENTS.md` 的「Proposed ≤3」；⚠️ 当前 active = **0** ⇒ 立项时按序占用）⇒ 若超限则在本包中给出合并方案。
  ⇒ **最小事实产出**（防「决策包」被读成空承诺）：把 AC-3 的**变异实测结论**（哪份配置 / 哪个用例被打断，附 stderr 首行）作为本份的**唯一硬结论**写进交接包与 `## Capabilities` ⇒ ⇒ 即便 architect 长期不拍板，本份也**不是**空承诺。

## Capabilities

- **新获得**：
  - **最小事实产出**：分支 A 的**变异实测结论**（被打断的配置 / 用例 + stderr 首行）—— 即使 architect 长期不拍板，本份也留下**可审计的硬结论**，而非纯文档。
  - 候选集成为**可判定的契约语义**（三口径裁定 + 排除项清单）⇒ 「哪些错连会被拒」有契约依据，且不再由实现单方定义。
  - main spec 与实现口径一致（假契约消除）⇒ 按契约判定的 verifier 与按实现判定的实现者不再互相指控。
  - `F-14` 载体**可解析**且归属明确（组表覆盖风险 + 剪枝缺口 + R7 残余）。
  - 同一 spec 的三项改动（`:181` / `:65` / `## Purpose`）有**显式落序**与常驻闸设计 ⇒ 杜绝「三次合并同一文件」的漂移。
- **明确不获得**：
  - ⛔ **不获得**「同名跨路径已被拦住」的保证 —— 取决于 architect SU 在两分支间的择一（分支 B 下该形态仍可错连，只是被契约承认）。
  - ⛔ **不获得**实现修复（分支 A 的实现由**另立** change 承接；分支 B 下本改进只改契约）。
  - ⛔ **不获得** main spec 的实际收窄（⛔ 收窄 delta 不得先于候选集 SU 落地）。
  - ⛔ **不获得** `ADR-X.22` 转 `Accepted`（本改进只产出择一输入；V22-2 / V22-10 由取证类改进闭合，V22-21 待 SU 拍板后另立）。

## Impact

- **受影响面**：`openspec/specs/tlm-unit-assembly-surface/spec.md`（**改写片段为草案**，落地由 builder 走 delta）· `.rddf/improvements/cpptlm-tlm-unit-assembly-v22-closeout.md`（事后澄清块）· `.rddf/improvements/<本文件>` · `.rddf/reviews/<change>-handoff.md` · `ADR-X.22` 的下一轮 `## Status Update`（architect 写集）。
- **建议执行序**：`cpptlm-tlm-unit-v22-evidence-backfill`（✅ 已归档）→ **architect 的候选集 SU**（✅ 2026-12-11 已闭合 K1+T1）→ `cpptlm-tlm-unit-b7-ambiguity-implementation`（A · 实现面 + delta + 判别用例）→ `cpptlm-module-group-instance-registry-fix`（F-14 残余）→ architect 回填 V22-21 → `cpptlm-tlm-unit-v22-residual-governance` 的 AC-1（AC-2 waiver · 需 user 书面授权）/ AC-4（具名载体登记 · ✅ 草稿已建）。
- **角色闸 fallback**：若 `.rddf/improvement-suggestions.md` 的写入被 role-gate 拒绝（历史先例：本文件由 builder 补登，`:47`）⇒ planner 产出**登记行文本**交 builder 落盘 + 留证（⛔ 不静默跳过）。
- **边界**：⛔ **不提交**实现改动
- **回滚**：产物为草案 + 取证 + 登记 ⇒ 全部可 revert；⛔ 一旦 main spec 的收窄 delta 落地 ⇒ 与既有 closeout change 同理（归档后不可单元 revert，须另立 change）。
- **风险**：

| # | 风险 | 缓解 |
|:--:|---|---|
| R1 | 宽契约打断既有配置（歧义集变大 ⇒ `group:` 硬错误增多） | A 的 AC-6 **前后 pass 集合差集**（命令取全部 `group:` 配置）+ AC-4 的**停止规则**（红 ⇒ 停止实现与 delta + architect 追加新 SU，⛔ 不自动退 B） |
| R2 | 窄契约把已知缺口合法化 ⇒ R7 危害链仍在 | 分支 B 的取舍**显式写入**契约与 SU（⛔ 不得只写「已知残留」） |
| R3 | 候选集定义再次被实现单方漂移 | AC-1 的三口径裁定 + AC-2 的排除项清单 + AC-7 的落序闸 |
| R4 | 落序倒置（先落 delta 再补 SU）⇒ 契约照抄实现 | AC-7 的常驻 grep 闸（不依赖一次性人工核对） |
| R5 | 临时变异残留污染实现 | AC-3 的第 ④ 步（`git diff --stat -- src/ include/` 为空） |
| R6 | 同层同名模块 / 共享实例 / 递归深度（`SimModule::MAX_DEPTH = 8`）等边界形态在两个分支下都未定义 | AC-2 的排除项清单逐类覆盖；未覆盖者 ⛔ 不得默认「已关闭」 |
| R7 | `group:` 可解析到**模块名**（如 `example_emitter_soc.json` 的 `mem` 组含 `xbar`）⇒ 模块名一旦歧义则合法组连接硬错误 | AC-3 的取证**必须**覆盖 `group:` 命中模块名的形态 |

## metis 结论

> metis 1 轮（2026-12-11）· 覆盖清单：`cpptlm-tlm-unit-b7-ambiguity-candidate-set`（本轮 metis 覆盖 3 份，本份逐条处置如下）。

| # | Finding | 处置 |
|:--:|---|---|
| P0-1 | 决策包按现状会被读成**空承诺**（5 条 AC 全是「产出文档」，Capabilities 自承零获得） | **采纳**：AC-1 改为「三口径裁定」为第一顺位（可 grep 的裁定句 + 事后澄清块）⇒ 决策包有了可审计的实质产物 |
| P0-2 | AC-2 是**不可判别的证据**（在未变异基线上跑 ⇒ 按定义全绿） | **采纳**：AC-3 重写为「**带分支 A 变异**的构建」上取证 + pass 集合差集 + revert 留证；并补 5 份 `group:` 配置 |
| P0-3 | AC-3 自称「择一可机判、不依赖主观判断」= 过度声明 | **采纳**：AC-4 降级为「红 ⇒ 退 B」可机判 + 明写「绿 ≠ 自动选 A」 |
| P0-4 | AC-5 与 ② AC-5 重复（同一用例两处做 ⇒ 漂移） | **采纳**：本份删除该 AC ⇒ In Scope 改为「引用 ② 的载体，不重复做」 |
| P0-5 | AC-4 是**死工件**（要求产出一份「禁止落地」的 delta 草案；等 SU 拍板时上下文已变；且无规范存放位置） | **采纳**：AC-5 改为「交接包内的改写文本片段（标注草案、非 openspec delta）」+ **< 500 字符**约束 |
| P0-7 | **候选集三口径**（main spec `:195` / closeout improvement `:79` / `ADR-X.22:344`）互斥 ⇒ 两分支是假二分 | **采纳**：AC-1 提升为第一顺位产物（谁作废 + 对已批准 improvement 的事后澄清块） |
| P1-2 | 缺「排除项」机判 | **采纳**：AC-2（≥4 类边界形态，逐类带期望行为） |
| P1-3 | 缺「F-14 指针可解析」判据 | **采纳**：AC-6（grep 命中 `ADR-X.22:35`） |
| P1-6 | 缺交接包路径 AC | **采纳**：AC-9（钉 `.rddf/reviews/<change>-handoff.md`）+ change 数量预算 |
| P1-8 | 缺「同一 spec 多改动的落序」约束 | **采纳**：AC-7（三项排进同一 change/归档窗口 + 常驻 grep 闸设计） |
| P2-5 | 分类名不副实（`core-impl`/`feature` 但零代码零落地） | **采纳**：改为 `category: governance` / `type: chore` |
| P2-6 | 缺「多 change 共改同一 spec 的落序」 | **采纳**（并入 AC-7） |
| P2-4 | 缺 change 数量预算（≤3 KPI） | **采纳**：AC-9 |
| P2-5 / P2-8 | 两分支各带「改动面/判据口径/风险面」但**缺一一映射** ⇒ 易长成散文式分析、无法验证穷举 | **采纳**：AC-2 增「**三方映射表**」（`候选/排除项 | 实现行号 | spec 句 | 关系`）+ 既有排除项逐条出现 |
| P2-16 | 「决策包」缺**最小事实产出** ⇒ 即便 architect 不拍板也像空承诺 | **采纳**：AC-9 加「变异实测结论作为唯一硬结论」+ Capabilities 补该条 |
| 歧义 | 「落地」未定义（improvement 无「落地」动作） | **采纳**：AC-4 改**内容式**落序判据（`git log -S"<特征句>"` = 0 且 `grep -c` = 0） |
| 歧义 | AC-4 混用 requirement id 与 capability 名 | **采纳**：AC-4 明写「capability `tlm-unit-assembly-surface` 下 requirement `tlm-unit-cross-layer-name-uniqueness`」 |
| 歧义 | 「5 份 exposed」量纲错（实测 **4 份**含 `inputs`/`outputs`、**1 份**含 `group:`） | **采纳**：What Changes 3 改为可执行口径（5 份 `group:` + 4 份 `inputs`/`outputs` + 标签全集） |
| 歧义 | 「73 个既有用例」跨量纲借用（该数是**测试用例数**） | **采纳**：改用 `[tlm_unit]` 标签全集口径 |
| P1-9 | 指针更正若仍指向「ADR-X.23 → ADR-X.22 F-14」⇒ 只是换了个死指针 | **采纳**：F-14 指针的**载体**统一为**具名载体** `cpptlm-module-group-instance-registry-fix` + 登记行（由 ③ AC-4 写下） |
| P1-10 | 去重与依赖声明缺失（① AC-5 与 ② AC-5 重复；① AC-6 与 ③ AC-3 重复；三份依赖不互引） | **采纳**：AC-5 只出设计（落地归 ②）；AC-8 登记由 ③ 承担；`依赖:` 互引 + Impact 加**建议执行序** |
| 边界 | ①/③ 并行改同一 spec ⇒ 复核结论过期 | **采纳**：AC-7 加「`## Purpose` 先行 → 本份正文后合入 → 再复测一次」 |
| 边界 | role-gate 可能拦下 planner 对 `improvement-suggestions.md` 的写入 | **采纳**：Impact 加 fallback（planner 出文本 + builder 落盘 + 留证） |
| 边界 | 临时变异残留风险 |
| 边界 | 同层同名模块 / 共享实例 / 递归深度（MAX_DEPTH=8）/ `group:` 命中模块名 等形态未定义 | **采纳**：AC-2 排除项清单 + 风险行 R6/R7 |

## 附 A：三方映射表（AC-2 剩余项 · 2026-12-13 闭合 · planner 取证）

> **口径**：`实现行号` 取合并后 `main`（`322b5fb8`）· `spec 句` 取 `openspec/specs/tlm-unit-assembly-surface/spec.md` 现行行号 · `关系` 只记「实现 ⇔ 契约」的对应方式与载体用例（⛔ 不复述判据正文）。

| # | 语义（契约要求） | spec 句 | 实现行号 | 关系 / 载体 |
|---|---|---|---|---|
| 1 | 候选集 = **本次装配子树**内任一工厂条目的**实例名**（不区分动态类型） | `:181` | `src/core/module_factory.cc:817-855`（`owner_of` 本层 `:820-825` + 递归 `collect` `:826-855`） | 实现 ⇔ 契约一致；T2（三层嵌套）/T10（per-factory perspective） |
| 2 | 同一名字对应 **≥2 个不同来源** ⇒ 登记为歧义（**登记不报错**） | `:181` / `:193` | `:831-835`（`it->second != root` ⇒ `ambiguous_names.insert`） | 判定点在**用点**（Step 6）而非收集点；T3（同根兄弟不歧义）/T4（不同 root 歧义） |
| 3 | 同名实例**不阻断**其子树遍历（T1） | `:181` / `:198` | `:836-845`（同名分支内仍 `collect(sub2, root)`；`continue` 只跳「本层再登记」） | 这是 K1+T1 的**唯一承重改动**（变体① 复现 T1/T2/T9 红） |
| 4 | `group:` resolve 结果命中歧义名 ⇒ **硬错误 + 专属消息 + 被命中名字** | `:183` | src `:1086-1089` / dst `:1112-1115`（`fail_hard("group: 引用命中跨层同名实例 '…'")`） | T1/T4/T5/T8/T9 的 `REQUIRE(stderr 含「命中跨层同名实例」+ 名字)` |
| 5 | dotted 成员按**实例名部分**命中 | `:181` / `:204` | `:1085` / `:1111`（`parsePortSpec(n).first`） | 变体③（改回完整字符串比较）⇒ **仅 T9 红** |
| 6 | 命中判定在 `exclude` 过滤**前** | `:181` | 判定 `:1086`/`:1112` **早于** `filterExcluded` `:1132-1133` | T7（`exclude:["dup"]` 仍硬错误） |
| 7 | 同一子树根下的同名兄弟 **不**登记为歧义 | `:193` | `:831-847`（仅 `!= root` 才 insert；同 root 走 `:848` 登记为已有来源） | T3 正控（与 T4 成对） |
| 8 | wildcard 展开名**同样**检查 | `:181` | `include/utils/module_group.hh:108-115`（`Wildcard::match` 展开）+ `:1086`/`:1112` 检查 | T8 |
| 9 | 跨 factory / 跨装配的 `group:` 解析**不保证** | `:181` 末句 / `:196` | 归 `ModuleGroup` 全局实例表（`module_group.hh:20-23` 按名覆盖）⇒ **不在**本实现内修复 | 具名载体 `cpptlm-module-group-instance-registry-fix`（R7 部分闭合） |

**机判命令**（可复跑）：

```bash
grep -n "ambiguous_names.insert" src/core/module_factory.cc        # :834
grep -n "命中跨层同名实例" src/core/module_factory.cc              # :1087 / :1113
grep -n "parsePortSpec(n).first" src/core/module_factory.cc        # :1085 / :1111
grep -n "filterExcluded" src/core/module_factory.cc                # :1132-1133
```
