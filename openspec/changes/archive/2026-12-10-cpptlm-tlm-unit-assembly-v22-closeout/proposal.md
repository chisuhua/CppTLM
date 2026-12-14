# cpptlm-tlm-unit-assembly-v22-closeout

**ac_sharing**: full
**source_improvement**: cpptlm-tlm-unit-assembly-v22-closeout
**siblings**: []

## Why

**症状**：`ADR-X.22` 实质条件已备（json-assembly + C2 归档、实现满足收窄口径），但：
- main spec 正文仍是收窄前全称 SHALL ⇒ 按正文判定的 verifier 会把实现判假红，或把正文当失效（契约失真）；
- V22-7 / V22-14 正向 无专测 ⇒ 勾选即「无证据 pass」，违反判据取证纪律。

**为什么现在做**：这是 `ADR-X.22` 转 Accepted 的**最后两类跨角色前置**（architect 已交付 SU + 证据审计）。改动局部（2 requirement 正文 + 2 用例 + 1 澄清块 + 1 登记），可独立 revert（⚠️ 仅**归档前**）。

`cpptlm-tlm-unit-json-assembly` 已于 2026-12-10 归档（14/14 AC PASS，delta 并入 `openspec/specs/tlm-unit-assembly-surface/spec.md`，12 requirement）。architect 随后在 `ADR-X.22` 追加 2026-12-10 `## Status Update` 澄清 V22-18 / V22-21 的**操作语义**（B-3 = TlmUnit 壳内直接装配的本层 leaf；B-7 = `group:` 命中歧义名的点用点判定）。`.rddf/reviews/ADR-X.22-V22-evidence-audit.md`（V22 逐条证据审计）进一步盘点出 `ADR-X.22` 转 Accepted 前仍缺的两类前置：

1. **main spec 正文 ↔ ADR SU ↔ 实现 三方不一致**（正文未随 SU 收敛）：
   - `tlm-unit-cross-layer-name-uniqueness` 正文（`spec.md:181`）仍写全称「同一装配内跨层同名实例 SHALL 为硬错误」，仅场景（`:185`）加了 `group:` 命中条件 ⇒ **场景不能撤销正文的全称 SHALL** ⇒ 与实现（点用点）+ ADR SU 正面冲突。
   - `tlm-unit-leaf-adapter-registration` 正文（`spec.md:160`）「`TlmUnit` leaf 类型未注册 … ⇒ 硬错误」中「leaf」未限定「直接装配的本层」⇒ 与 ADR SU 的 V22-18 作用域存在「半开」措辞差（深层嵌套由生产壳候选数守卫兜底为硬错误，**结果一致但来源不同**）。
2. **V22 证据缺口**（归档 change 的验收报告按**重排后的 AC 列表**判 14/14，未覆盖全部 V22）：
   - **V22-7**：失败撤销 `registerInstance`（`eraseInstance`）有实现，但「失败后 registry 撤销」无**在 factory 存活期内**的断言专测（现 `run_factory` 析构即清名 ⇒ 事后断言恒真）。
   - **V22-14 正向**：`[bind-source]` 仅「反向冲突（外层先绑→钩子重绑）」+「无外层接线（零误伤）」；**「正向冲突（钩子先绑→外层再引用）⇒ 硬错误」无专测**（AC-8 声称正向）。

⇒ 本 change 收口「主线正文」与「证据」两处，使 `ADR-X.22` 的 V22 判据可**逐条诚实回填**并转 Accepted。⛔ 不改 `ADR-X.22` 正文/判据集合（回填与 Accepted 由 architect 在归档后做）。

## What Changes

**In Scope**:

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

**Out of Scope**:

- (no items specified)

## Capabilities

- (no items specified)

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

## Acceptance

> ⚠️ main spec 只在 `openspec archive` 时合并 ⇒ AC-1（change 阶段）与 AC-2（归档阶段）必须分开判。

- [ ] **AC-1（pre-archive · delta spec · ⭐ 决定性）**：`openspec/changes/cpptlm-tlm-unit-assembly-v22-closeout/specs/tlm-unit-assembly-surface/spec.md` 的 `## MODIFIED Requirements` 段（**整段替换**）中：① `tlm-unit-cross-layer-name-uniqueness` 正文**不含**全称「同一装配内跨层同名实例 SHALL 为硬错误」，含「跨层同名本身 SHALL NOT 触发 / `group:` 命中本装配歧义名才硬错误 / `exclude` 前判定 / 未被引用不报错 / `host_ == nullptr` 维持既有」；② `tlm-unit-leaf-adapter-registration` 含「**直接装配的本层**」+「`host_ == nullptr` 维持既有」，**不含**「SHALL NOT 递归要求整棵子树」负向句；③ 两段均**重抄保留的既有场景**。`openspec validate cpptlm-tlm-unit-assembly-v22-closeout --strict` = valid。
- [ ] **AC-2（post-archive · main spec + spec 校验）**：P3 归档执行后，`openspec/specs/tlm-unit-assembly-surface/spec.md` 的 `:179-186` / `:158-166` 已被 AC-1 的正文替换（`grep` 无旧全称句）；`openspec validate --specs --strict` = valid。
- [ ] **AC-3（V22-7 · 存活期 registry 撤销）**：新用例证明「钩子失败 ⇒ `instantiateAll` false ⇒ **factory 存活期内**失败壳名不在 `ModuleGroup` 注册表」；「重跑」用新 factory 装配同一合法配置成功（零回归）。变异：去掉失败路径的 `eraseInstance` ⇒ 存活期断言必红（若因 `run_factory` 析构清名导致变异不红 ⇒ **说明用例仍恒真**，必须改用存活期 harness 变体）。诚实标注「重跑成功」证据强度弱。
- [ ] **AC-4（V22-14 正向 · ≥2 层）**：≥2 层嵌套拓扑「钩先绑 → 外层再引用同一端口」⇒ 硬错误 + stderr 含 `source=shell-hook`；与现有反向用例（`source=outer-exposed`）成对同为绿。变异：删 `:2021` `isBound()` 守卫 ⇒ **正/反两用例同时红**。⛔ 不写成「正向守卫」独立存在。
- [ ] **AC-5（零回归 + 既有配置 + 计数下限）**：`[json-assembly]` 用例数 = **28**（26 + 新增 2；⛔ 下限 `≥28`，防新用例漏挂 tag 导致 0 失败恒真）；`[json-assembly]` failures=0；既有配置 10/10 rc=0 —— 逐份 `<build>/bin/cpptlm_sim configs/<x>.json --cycles <n>`（`dgpu_board_v1` / `dgpu_soc_minimal_v1` / `dgpu_soc_timing_v1` / `example_emitter_nested` / `example_simmodule_nested_2level` / `example_simmodule_nested_3level_static` / `templates/cpu_cluster_2level` / `apu_soc_v1` / `apu_soc_full` / `example_emitter_soc`），且 binary 时间戳新于源（`stat`）。
- [ ] **AC-6（AC-11 澄清块 · 文件末尾独立块）**：`cpptlm-tlm-unit-json-assembly` improvement 文件末尾有 `## 事后澄清（2026-12-10…）` 块，含新 change 名 + 两 requirement id + ADR SU 日期；AC-11 历史原文未被改写。⛔ 无「或降级」分支（若确需不实施，须 architect 出新 SU，不在 builder 选项内）。
- [ ] **AC-7（交接包 · DoD）**：产出交接包（verify 报告或 design 附录），逐条列 V22-7 / 10 / 14 / 18 / 21 → 证据命令 → 证据等级（✅测试 / ◐读码 / ⏳归档后）→ spec 路径 → mutation 记录，使 architect 拿到即**可逐条回填**。含 V22-10 的等价裁定（`待 architect 确认`，作为归档前置）。

