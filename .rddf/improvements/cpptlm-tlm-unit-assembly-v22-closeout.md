---
name: cpptlm-tlm-unit-assembly-v22-closeout
priority: P1
phase: phase-1
category: core-impl
type: feature
主题: 通用基础架构 (事务/错误/复位/拓扑/metrics) v1.2 治理完成
依赖:
  - ADR-X.22
  - ADR-X.21
  - cpptlm-tlm-unit-json-assembly
来源: >-
  `ADR-X.22` 2026-12-10 `## Status Update`（V22-18 / V22-21 作用域口径澄清）+
  `.rddf/reviews/ADR-X.22-V22-evidence-audit.md`（V22 逐条证据审计 · architect 2026-12-10）+
  `cpptlm-tlm-unit-json-assembly`（2026-12-10 归档）的正文/取证现状。
  目的 = 关闭 `ADR-X.22` 转 Accepted 的两类跨角色前置：① main spec 正文全称 SHALL 与实现冲突
  ② V22-7 / V22-14 正向 无直接测试证据。⚠️ 本 change 是 builder 实施；V22 判据回填与 Accepted 判定
  由 architect 在**本 change 归档后**做（⛔ 不在本 change 内改 ADR）。
生成时间: 2026-12-10
状态: "✅ **已实施并归档**（2026-12-14 planner 状态回填 · 归档目录 `openspec/changes/archive/2026-12-10-cpptlm-tlm-unit-assembly-v22-closeout/`（⛔ 归档目录不入库，per `.gitignore:64`）· 实现链 `bcbe13a4` → 归档合并 `7d35b8b8` · delta 合并进 `openspec/specs/tlm-unit-assembly-surface/spec.md` · ⚠️ **独立验收报告缺失**（`scripts/test/archive_verify_check.sh` 报「归档 change 缺独立验收报告」）⇒ 登记为待补 · ⚠️ **本条为状态漂移修正**：归档前状态字段仍写「✅ 已批准」⇒ 与实际归档态不符 ⇒ 据实回填）"
roadmap_ref:
  project_id: 通用基础架构 (事务/错误/复位/拓扑/metrics) v1.2 治理完成
  phase: phase-1
revision_count: 1
---

# cpptlm-tlm-unit-assembly-v22-closeout

**主题**: 通用基础架构 (事务/错误/复位/拓扑/metrics) v1.2 治理完成

## 架构依据

`cpptlm-tlm-unit-json-assembly` 已于 2026-12-10 归档（14/14 AC PASS，delta 并入 `openspec/specs/tlm-unit-assembly-surface/spec.md`，12 requirement）。architect 随后在 `ADR-X.22` 追加 2026-12-10 `## Status Update` 澄清 V22-18 / V22-21 的**操作语义**（B-3 = TlmUnit 壳内直接装配的本层 leaf；B-7 = `group:` 命中歧义名的点用点判定）。`.rddf/reviews/ADR-X.22-V22-evidence-audit.md`（V22 逐条证据审计）进一步盘点出 `ADR-X.22` 转 Accepted 前仍缺的两类前置：

1. **main spec 正文 ↔ ADR SU ↔ 实现 三方不一致**（正文未随 SU 收敛）：
   - `tlm-unit-cross-layer-name-uniqueness` 正文（`spec.md:181`）仍写全称「同一装配内跨层同名实例 SHALL 为硬错误」，仅场景（`:185`）加了 `group:` 命中条件 ⇒ **场景不能撤销正文的全称 SHALL** ⇒ 与实现（点用点）+ ADR SU 正面冲突。
   - `tlm-unit-leaf-adapter-registration` 正文（`spec.md:160`）「`TlmUnit` leaf 类型未注册 … ⇒ 硬错误」中「leaf」未限定「直接装配的本层」⇒ 与 ADR SU 的 V22-18 作用域存在「半开」措辞差（深层嵌套由生产壳候选数守卫兜底为硬错误，**结果一致但来源不同**）。
2. **V22 证据缺口**（归档 change 的验收报告按**重排后的 AC 列表**判 14/14，未覆盖全部 V22）：
   - **V22-7**：失败撤销 `registerInstance`（`eraseInstance`）有实现，但「失败后 registry 撤销」无**在 factory 存活期内**的断言专测（现 `run_factory` 析构即清名 ⇒ 事后断言恒真）。
   - **V22-14 正向**：`[bind-source]` 仅「反向冲突（外层先绑→钩子重绑）」+「无外层接线（零误伤）」；**「正向冲突（钩子先绑→外层再引用）⇒ 硬错误」无专测**（AC-8 声称正向）。

⇒ 本 change 收口「主线正文」与「证据」两处，使 `ADR-X.22` 的 V22 判据可**逐条诚实回填**并转 Accepted。⛔ 不改 `ADR-X.22` 正文/判据集合（回填与 Accepted 由 architect 在归档后做）。

## 范围

- **In Scope**：
  - **main spec delta（`## MODIFIED` × 2 requirement，⛔ 整段替换须含保留场景）**：
    - `tlm-unit-cross-layer-name-uniqueness`（正文点用点语义 + 保留场景 + 新增负例场景）。
    - `tlm-unit-leaf-adapter-registration`（「leaf」写实为「直接装配的本层」+ 显式列 `host_ == nullptr` 维持既有行为）。
  - **补测**：V22-7（**factory 存活期内** registry 撤销断言）+ V22-14 正向（≥2 层嵌套，钩先绑→外层再引用 ⇒ 硬错误）。
  - **同批**在 `cpptlm-tlm-unit-json-assembly` improvement 文件**末尾**追加独立澄清块（带日期 + 指针，⛔ 不改归档历史原文）。
  - **同批**在 `.rddf/improvement-suggestions.md` 登记本 change（`ADR-X.22` SU 待办 #1 硬要求，SF-1 体例）。
- **Out Scope**（⛔ 不得混入）：
  - ⛔ 不改 `ADR-X.22` 正文 / V22 判据集合 / Status（architect 归档后回填 + 判定 Accepted）。
  - ⛔ 不改实现逻辑（V22-14 正/反向共用 Step 6 TlmUnit Packet 分支的 isBound 守卫 `src/core/module_factory.cc:2021`；**只补测试**）。
  - ⛔ 不单独立 V22-10 用例（与 V22-14 同一失效面；等价性论证见 §design 需登记 ③，**待 architect 确认**后作为归档前置）。
  - ⛔ 不动 F-14 全量修复（跨装配残留 / 失败清理误摘 / 组表覆盖）。
  - ⛔ 不动 `openspec/changes/archive/**` 已归档工件。

## Why

**症状**：`ADR-X.22` 实质条件已备（json-assembly + C2 归档、实现满足收窄口径），但：
- main spec 正文仍是收窄前全称 SHALL ⇒ 按正文判定的 verifier 会把实现判假红，或把正文当失效（契约失真）；
- V22-7 / V22-14 正向 无专测 ⇒ 勾选即「无证据 pass」，违反判据取证纪律。

**为什么现在做**：这是 `ADR-X.22` 转 Accepted 的**最后两类跨角色前置**（architect 已交付 SU + 证据审计）。改动局部（2 requirement 正文 + 2 用例 + 1 澄清块 + 1 登记），可独立 revert（⚠️ 仅**归档前**）。

## 立项前 spike（⛔ 不解决不立项）

1. **`instantiateAll` 二次调用是否安全**：读码已知 `instances` 成员不在入口清空、B-6 记载「二次 `instantiateAll` ⇒ `instances = std::move(...)` 丢首批」⇒ **不支持安全重入**。结论 = V22-7 的「重跑」用**新 factory**（新鲜注册表），而 registry 撤销断言**在首个 factory 存活期内**做（不析构即断言）。⇒ 若 spike 推翻（发现重入受支持），按 AC-3 的 (a) 分支改。
2. **V22-14 正向拓扑可达性**：单层内 Step 6/7c 早于 Step 9（`:2021` 绑定先于 `:2237` 钩子）⇒ 正向冲突**只能在 ≥2 层嵌套**产生（内层 Step 9 由外层 Step 4.5 `:599` 触发、先于外层 Step 6）；且 exposed 受**单层上限**（`depth_of>1` ⇒ 硬错误，`:1969`）⇒ 正例路径写 `shell.pkt_in`（owner = 直接子 TlmUnit）。⇒ 若造拓扑失败，须缩范围并交 architect 裁定 V22-14 的取证形态。

> ⚠️ 上述两项 spike 结论写入 design.md；**任一失败 ⇒ 批准前缩范围**，⛔ 不带病立项。

## What Changes

1. **`tlm-unit-cross-layer-name-uniqueness` MODIFIED**（`spec.md:179-186`，**整段替换含保留场景**）：正文改为
   > 跨层同名实例**本身 SHALL NOT** 触发硬错误。当任一 `group:` 连接的 src/dst 解析结果命中**本次装配**收集的歧义名（同名**对象/叶**实例名出现于不同来源：本层 / 不同直属子树根）时，装配 SHALL 硬错误（`group:` 连接 SHALL NOT 跨壳错连）。`group:` 命中判定在 `exclude` 过滤**前**（resolve 结果未过滤即判，⛔ 不得让「命中」保持歧义）。未被 `group:` 引用的兄弟子树同名 SHALL NOT 仅因同名而报错（既有配置零新增报错）。⚠️ 本 requirement **不再断言实例名全局唯一**（标题沿用历史名，理由见 design）。
   > **精确化**：① 「同名实例」集合 = 装配树内**对象/叶**实例名（模块实例名仅作 root、不作候选）⇒ 「模块名 ↔ 叶名」同名残留**不**在本 requirement 保证内，design Notes 指向 F-14（⛔ 不写成 SHALL）。② **`host_ == nullptr`（顶层）** 与宿主为非 `TlmUnit` 的 factory（含嵌套非 `TlmUnit` 容器）**维持既有行为**。
   > 场景：`跨壳同名实例硬错误`（现有，`group:` 命中）+ **新增** `歧义名未被 group: 引用 ⇒ 不报错`。

2. **`tlm-unit-leaf-adapter-registration` MODIFIED**（`spec.md:158-165`）：正文改为
   > 由 `TlmUnit` 实例的 `internal_factory` **直接装配的本层** `ChStreamModuleBase` 实例，其类型未注册 `ChStreamAdapterFactory` 时，装配 SHALL 硬错误（⛔ Release 下静默且仍返回 true）。`host_ == nullptr` 或宿主为非 `TlmUnit` 的 factory（含嵌套非 `TlmUnit` 容器）维持既有 `DPRINTF + continue` 行为（零新增报错）。
   > ⚠️ **删去**草稿原「⛔ SHALL NOT 递归要求整棵子树 adapter 完整」负向句 —— 该负向契约无专测（避免用措辞当证据）；收窄语义只由正向界定（「直接装配的本层」）表达。「深层非 TlmUnit 容器缺 adapter」由**实现了候选数守卫的生产壳**兜底（`src/core/tlm_unit_packet_shell.cc:76-93`），普通测试壳不含该守卫 ⇒ ⛔ 文本 SHALL NOT 读成普遍保证。

3. **补测 V22-7**（`test/test_tlm_unit_json_assembly.cc`，新 harness 变体）：`run_factory` 在 lambda 内构造并析构 factory，`~ModuleFactory` 逐名 `eraseInstance`（`src/core/module_factory.cc:131-139`）⇒ **事后断言恒真**。新用例改为「**factory 存活期内**（不析构）断言失败壳名不在 `ModuleGroup` 注册表 + `group:` 不解析到悬垂」；「重跑」用**新 factory**（新鲜注册表）装配同一合法配置成功（零回归）。⚠️ 诚实标注：「重跑成功」证据强度弱（注册表已被上一轮 dtor 清空，与被测 `eraseInstance` 无直接因果）—— 真正的撤销证据 = 存活期内断言。

4. **补测 V22-14 正向**（同文件）：**≥2 层嵌套**（top → mid → shell → leaf）：`mid` 声明 exposed（`inputs:[{internal:"shell.pkt_in", external:"E"}]`，⚠️ 输入端口放 `inputs`），顶层 `mid.E → peer...` ⇒ 外层 Step 6 在 `:2021` 见已绑定 ⇒ 硬错误 + stderr 含 `source=shell-hook`。与现有「反向冲突」`[bind-source]`（`source=outer-exposed`）成对。**变异**：删 `:2021` 的 `isBound()` 守卫 ⇒ **正/反两用例同时红**（不存在独立的「正向守卫」）。⚠️ 落点 = Step 6 TlmUnit Packet 分支（`:2019-2033`），**非 7c**。

5. **AC-11 澄清块追加**（`cpptlm-tlm-unit-json-assembly` improvement **文件末尾**，标题 `## 事后澄清（2026-12-10，post-archive amendment）`）：内容含指针 —— 新 change 名 + requirement id（`tlm-unit-cross-layer-name-uniqueness` / `tlm-unit-leaf-adapter-registration`）+ ADR SU 日期 + 操作语义摘要。⛔ 不改 AC-11 历史原文；⛔ 不插入 AC 列表中间。

6. **登记**（`.rddf/improvement-suggestions.md`）：在「2026-12-07 装配面硬化批次」附近追加一行（name / priority / 来源 = ADR-X.22 SU + 审计 / 日期），指向本 improvement。

## Acceptance

> ⚠️ main spec 只在 `openspec archive` 时合并 ⇒ AC-1（change 阶段）与 AC-2（归档阶段）必须分开判。

- [ ] **AC-1（pre-archive · delta spec · ⭐ 决定性）**：`openspec/changes/cpptlm-tlm-unit-assembly-v22-closeout/specs/tlm-unit-assembly-surface/spec.md` 的 `## MODIFIED Requirements` 段（**整段替换**）中：① `tlm-unit-cross-layer-name-uniqueness` 正文**不含**全称「同一装配内跨层同名实例 SHALL 为硬错误」，含「跨层同名本身 SHALL NOT 触发 / `group:` 命中本装配歧义名才硬错误 / `exclude` 前判定 / 未被引用不报错 / `host_ == nullptr` 维持既有」；② `tlm-unit-leaf-adapter-registration` 含「**直接装配的本层**」+「`host_ == nullptr` 维持既有」，**不含**「SHALL NOT 递归要求整棵子树」负向句；③ 两段均**重抄保留的既有场景**。`openspec validate cpptlm-tlm-unit-assembly-v22-closeout --strict` = valid。
- [ ] **AC-2（post-archive · main spec + spec 校验）**：P3 归档执行后，`openspec/specs/tlm-unit-assembly-surface/spec.md` 的 `:179-186` / `:158-166` 已被 AC-1 的正文替换（`grep` 无旧全称句）；`openspec validate --specs --strict` = valid。
- [ ] **AC-3（V22-7 · 存活期 registry 撤销）**：新用例证明「钩子失败 ⇒ `instantiateAll` false ⇒ **factory 存活期内**失败壳名不在 `ModuleGroup` 注册表」；「重跑」用新 factory 装配同一合法配置成功（零回归）。变异：去掉失败路径的 `eraseInstance` ⇒ 存活期断言必红（若因 `run_factory` 析构清名导致变异不红 ⇒ **说明用例仍恒真**，必须改用存活期 harness 变体）。诚实标注「重跑成功」证据强度弱。
- [ ] **AC-4（V22-14 正向 · ≥2 层）**：≥2 层嵌套拓扑「钩先绑 → 外层再引用同一端口」⇒ 硬错误 + stderr 含 `source=shell-hook`；与现有反向用例（`source=outer-exposed`）成对同为绿。变异：删 `:2021` `isBound()` 守卫 ⇒ **正/反两用例同时红**。⛔ 不写成「正向守卫」独立存在。
- [ ] **AC-5（零回归 + 既有配置 + 计数下限）**：`[json-assembly]` 用例数 = **28**（26 + 新增 2；⛔ 下限 `≥28`，防新用例漏挂 tag 导致 0 失败恒真）；`[json-assembly]` failures=0；既有配置 10/10 rc=0 —— 逐份 `<build>/bin/cpptlm_sim configs/<x>.json --cycles <n>`（`dgpu_board_v1` / `dgpu_soc_minimal_v1` / `dgpu_soc_timing_v1` / `example_emitter_nested` / `example_simmodule_nested_2level` / `example_simmodule_nested_3level_static` / `templates/cpu_cluster_2level` / `apu_soc_v1` / `apu_soc_full` / `example_emitter_soc`），且 binary 时间戳新于源（`stat`）。
- [ ] **AC-6（AC-11 澄清块 · 文件末尾独立块）**：`cpptlm-tlm-unit-json-assembly` improvement 文件末尾有 `## 事后澄清（2026-12-10…）` 块，含新 change 名 + 两 requirement id + ADR SU 日期；AC-11 历史原文未被改写。⛔ 无「或降级」分支（若确需不实施，须 architect 出新 SU，不在 builder 选项内）。
- [ ] **AC-7（交接包 · DoD）**：产出交接包（verify 报告或 design 附录），逐条列 V22-7 / 10 / 14 / 18 / 21 → 证据命令 → 证据等级（✅测试 / ◐读码 / ⏳归档后）→ spec 路径 → mutation 记录，使 architect 拿到即**可逐条回填**。含 V22-10 的等价裁定（`待 architect 确认`，作为归档前置）。

## Capabilities

**新获得**：main spec 正文与 ADR SU / 实现三方一致；V22-7 / V22-14 正向 有直接测试证据；交接包使 V22 可逐条诚实回填 ⇒ 为 `ADR-X.22` 转 Accepted 消除最后两类跨角色前置。

**明确不获得**：不改实现逻辑；不改 `ADR-X.22` 正文/判据/Status；不做 V22-10 独立用例（等价覆盖，待确认）；不做 F-14 全量修复。

## Impact

**受影响面**：`openspec/changes/cpptlm-tlm-unit-assembly-v22-closeout/specs/tlm-unit-assembly-surface/spec.md`（delta `## MODIFIED` ×2）· `test/test_tlm_unit_json_assembly.cc`（+2 用例 + harness 变体）· `cpptlm-tlm-unit-json-assembly` improvement（末尾澄清块）· `.rddf/improvement-suggestions.md`（登记行）。

**边界（design 需登记）**：
① 「本次装配收集的歧义名」= per-factory，**非**进程级全局注册表计数（防前一装配残留污染）；且集合 = **对象/叶**实例名（模块名作 root 不入选 ⇒ 模块↔叶同名残留 → F-14 Notes，⛔ 不写 SHALL）。
② `group:` 命中判定在 `exclude` **前**（`:1094`/`:1115` 现状）；若将来移到后，须另立判据（⛔ 不得让「命中」保持歧义）。
③ **V22-14 ⊇ V22-10**：同一 link 双写 ⇒ 其端口被二次绑定 ⇒ `:2021` isBound 守卫必触发；正/反两向测后覆盖闭合。**待 architect 确认等价性**（审计 §3.1），确认结果作为归档前置。
④ 标题 `tlm-unit-cross-layer-name-uniqueness` 沿用理由：改名会波及既有引用；正文已写「不再断言全局唯一」。
⑤ V22-14 正向受**单层上限**（`:1969`）约束 ⇒ 正例只写 `shell.pkt_in`；方向 = 输入端口放 `inputs`。

**回滚**：**归档前**可分单元 revert（delta spec / 2 测试 / 澄清块 / 登记）；**归档后** main spec 已合并 ⇒ ⛔ 不可单元 revert，须另立 change。

**风险**：

| # | 风险 | 缓解 |
|:--:|---|---|
| R1 | 正文仍留全称 ⇒ 与实现继续冲突 | AC-1 变异必红 + 逐句核对；AC-2 归档后 grep |
| R2 | 偷改实现（本应只补测试） | Out Scope 点名不改实现；AC-3/4 只测不改 |
| R3 | V22-7 用例恒真（析构清名） | AC-3 必须**存活期**断言 + 变异检验；立项前 spike 1 |
| R4 | V22-14 正向拓扑造不出（单层上限/方向） | 立项前 spike 2；失败则缩范围交 architect |
| R5 | V22-14 来源标识错位（shell-hook vs outer-exposed） | AC-4 钉 `source=shell-hook`；复用 `BindSource` |
| R6 | 新负向句（SHALL NOT 递归）无专测 = 用措辞当证据 | What Changes 2 删该负向句 |
| R7 | 误动归档历史 / archive 目录 | AC-6 明令不改原文；Out Scope 排除 archive |
| R8 | main spec 阶段判据错位（change 阶段判 main spec） | AC-1/AC-2 拆 pre/post-archive |

## metis 结论

> metis 1 轮（2026-12-10）· 覆盖：`cpptlm-tlm-unit-assembly-v22-closeout`。

| # | Finding | 处置 |
|:--:|---|---|
| N1 | 真实目标是「architect 可逐条回填并判 Accepted」，缺交接包 | **采纳**：AC-7 交接包（V22-7/10/14/18/21 → 命令 → 等级 → 路径 → mutation） |
| N2 | 每条 AC 须零 src 改动可判；AC-4 踩线 | **采纳**：Out Scope 明令只补测试；AC-3/4 只测不改；spike 2 判可达性 |
| N3 | 第 2 条新增「SHALL NOT 递归」负向 SHALL 无专测 = 复制病 | **采纳（P0）**：删该负向句，只留正向界定 |
| N4 | AC-11 落点应是文件末尾独立澄清块 + 指针，非插 AC 中间 | **采纳**：What Changes 5 + AC-6 固定「文件末尾 `## 事后澄清`」 |
| N5 | 漏 `.rddf/improvement-suggestions.md` 登记（SF-1 同型） | **采纳（P0）**：In Scope + What Changes 6 + AC 覆盖 |
| N6 | AC-1/AC-2 指向 main spec，change 阶段不可判 | **采纳（P0）**：拆 AC-1（pre-archive delta）/ AC-2（post-archive main spec + validate --specs） |
| N7 | delta `## MODIFIED` 须整段替换（含保留场景） | **采纳**：AC-1③ 明写重抄保留场景 |
| N8 | AC-3 现 harness 恒真（dtor 清名）；重跑语义未定 | **采纳（P0）**：存活期断言 + 新 factory 重跑 + 诚实标注强度；立项前 spike 1 |
| N9 | AC-4 落点写错 7c（实为 Step 6 `:2019` / 守卫 `:2021`）；1 层不可达 | **采纳（P0）**：≥2 层拓扑 + 钉 `:2019`/`:2021` + 变异删守卫正反同红 |
| N10 | 「同名实例」集合未界定（模块名 vs 叶名） | **采纳**：正文精确化为对象/叶实例名；模块↔叶残留 → design Notes → F-14（不写 SHALL） |
| N11 | 「命中」是否含 `exclude` 未写 | **采纳**：正文钉「`exclude` 前判定」+ design ② |
| N12 | `host_ == nullptr`（顶层）漏写 | **采纳**：两处正文均补「`host_ == nullptr` 维持既有」 |
| N13 | AC-5 恒真风险（0 用例也绿）；10/10 缺命令 | **采纳**：钉 `[json-assembly]` = 28；10 配置取证模板 + 时间戳 |
| N14 | V22-14 ⊇ V22-10 等价性未写清 / 待 architect 确认 | **采纳**：design ③ + AC-7 交接包含「待确认」；作为归档前置 |
| N15 | `:160`「无需改」备选被否理由缺 | **采纳**：架构依据 §1 + What Changes 2 记「正面冲突理由」 |
| N16 | 回滚表述失真（归档后不可单元 revert） | **采纳**：Impact 回滚改为「归档前可分单元 / 归档后另立」 |
| N17 | 依赖缺 json-assembly | **采纳**：frontmatter 依赖补 `cpptlm-tlm-unit-json-assembly` |
| N18 | 三合一是否拆 | **不拆**：三单元服务同一门（ADR→Accepted）+ ADR SU 明写「同批」；但各自独立判据/回滚 + proposal 写「为何不拆」；spike 失败则批准前缩范围 |
| N19 | 缺 `openspec validate --specs --strict`（post-archive） | **采纳**：AC-2 补 |
| N20 | AC-6「或降级」不可判 | **采纳（P0）**：删降级分支；确需不实施须 architect 出新 SU |


---

## 事后澄清块（2026-12-11 · architect 候选集口径裁定 SU 后 · ⛔ 不改写上方历史正文）

> **体例**：本块为**追加**内容，⛔ 上方 `:79` 的「精确化」句与 `:77-80` 的相关表述**保持原样不改**（归档 change 的 improvement 属历史记录，改写即破坏审计链）。
> **触发**：`ADR-X.22` 2026-12-11 的**候选集口径裁定 SU**（经 oracle REJECT → critic APPROVE_WITH_CONDITIONS 两轮审过）已把「候选集口径」从三处互斥措辞收敛为 **K 轴 × T 轴**两维。

| # | 历史表述（`:79` 及其上下文） | 裁定后的状态 | 依据 |
|---|---|---|---|
| C1 | 「同名实例」集合 = 装配树内**对象/叶**实例名（模块实例名仅作 root、不作候选） | ⛔ **作废**（= **K2**） | K2 的唯一依据是「与实现同真」= **循环论证**（`ADR-X.22:344` 明文反对「由实现现状反推契约」）；且「模块实例 vs 对象/叶实例」**不是稳定类型分类**（`TlmUnit` 继承 `SimModule`；测试夹具 `LeafUnitProbe` / `ShellUnitProbe` 同为 `TlmUnit`）⇒ K2 无稳定判据，至多是兼容性收窄，**不构成语义更安全的替代** |
| C2 | 「模块名 ↔ 叶名」同名残留**不**在本 requirement 保证内 | ⛔ **不再作为「不保证」项** | 裁定 **K1**：候选名 = 装配子树内任一工厂条目的**实例名**，**不区分动态类型** ⇒ 该形态**是**候选（`group:` 命中即硬错误）⇒ 属**规范拒绝**类（第一类），⛔ 不是「不保证」 |
| C3 | 「同名兄弟不报错」的读法 | ✅ 保留并**精确化** | 裁定 **T1**：同名**不阻断子树遍历** ⇒ 「排除的是**该名字本身**（同来源下不登记为歧义）」，⛔ **不等于**剪掉该同名模块的子树（否则「装配树内全集」是假契约） |
| C4 | 本 change 的 delta（已归档）实际并入 main spec 的措辞 | ✅ **与 K1 一致** | 归档 delta 与 main spec `:181` / `:195` / `:196` **逐字一致**（活契约面）⇒ 「含模块实例名与对象实例名」= K1 的契约表述 |
| C5 | 「F-14 另立载体」 | ✅ **载体已具名并立项** | 正确载体 = **`ADR-X.22` F-14**（`ModuleGroup` 全局 instance 表按名覆盖）⇒ 具名载体 `cpptlm-module-group-instance-registry-fix`（草稿已建，⛔ **不是** `ADR-X.23` F-14 = EventQueue/TickEvent 泄漏） |

### 后续承接（⛔ 本块不产生新 AC）

- **实现面 + main-spec delta + 判别用例** ⇒ `cpptlm-tlm-unit-b7-ambiguity-implementation`（A）。
- **F-14 残余（组表覆盖 / 跨装配残留 / 失败清理误摘）+ 残余闭合** ⇒ `cpptlm-module-group-instance-registry-fix`。
- **V22-21 的回填** ⇒ architect（待 A + 判别用例落地）⇒ 回填时保留「**R7 仍部分闭合 /『跨壳错连』面未关闭且未证实**」的限定。


---

## 事后更正块 · 时序倒置（2026-12-12 · ⛔ 不改写上方历史正文）

> **更正内容**：本 improvement 及其对应 change 的历史表述把「V22-10 的取证 / 判据回填」写成「**归档前置**」⇒ **时序倒置** —— 实际发生顺序是「**先归档、后裁定**」。
> **事实**：本 change 于 **2026-12-10** 归档；`ADR-X.22` 的 V22 判据回填与候选集裁定发生于 **2026-12-11**（SU + `## Status Update`）⇒ 归档**在先**，裁定**在后**。
> **如实登记位置**：`docs/adr/ADR-X.22-tlm-unit-assembly-surface-contract.md` 的 **2026-12-11 `## Status Update`** 已按「**时序倒置不倒填**」纪律登记该事实（⛔ 不把后发生的裁定伪装成归档时的前置条件）。
> **判据**：`git diff --numstat` 对本文件显示**纯新增**（⛔ 历史正文 0 删除）+ 本块含更正后的表述。
