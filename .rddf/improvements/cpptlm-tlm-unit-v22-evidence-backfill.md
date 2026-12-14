---
name: cpptlm-tlm-unit-v22-evidence-backfill
priority: P1
phase: phase-1
category: core-impl
type: feature
主题: 通用基础架构 (事务/错误/复位/拓扑/metrics) v1.2 治理完成
依赖: [ADR-X.22, cpptlm-tlm-unit-assembly-v22-closeout, cpptlm-tlm-unit-b7-ambiguity-candidate-set]
来源: ADR-X.22 2026-12-11 SU（V22-2 / V22-10 取证缺口 + V22-23 变异载体缺失）+ critic 轮 1 BLOCKER B1 + metis 1 轮（21 findings）
生成时间: 2026-12-11
状态: "✅ **已实施并归档**（2026-12-14 planner 状态回填 · 归档目录 `openspec/changes/archive/2026-12-11-cpptlm-tlm-unit-v22-evidence-backfill/`（⛔ 归档目录不入库，per `.gitignore:64`）· 验收 10/10 PASS · 4 决定性变异 + 1 无效变异 M2 独立复核 · 验收报告 `.rddf/reviews/cpptlm-tlm-unit-v22-evidence-backfill-verify.md` · `ADR-X.22` V22-2 / V22-10 回填 · ⚠️ **本条为状态漂移修正**：归档前状态字段仍写「✅ 已批准」⇒ 与实际归档态不符 ⇒ 据实回填）"
roadmap_ref:
  project_id: 通用基础架构 (事务/错误/复位/拓扑/metrics) v1.2 治理完成
---

# cpptlm-tlm-unit-v22-evidence-backfill

**主题**: 通用基础架构 (事务/错误/复位/拓扑/metrics) v1.2 治理完成

## 架构依据

`ADR-X.22` 的 24 条 V22 判据中 **21 条已勾、3 条未勾**（2026-12-11 SU）。三条未勾的**性质不同**（metis P0-1 更正：V22-23 **已是 `[x]`**）：

| 判据 | 状态 | 性质 | 缺口 |
|---|---|---|---|
| **V22-10** | 未勾 | **取证缺口** | 判据要求「同一 link 同时走 L3 与 L2+外层 ⇒ 硬错误」并带 ⭐ 决定性变异；但本次新增的 V22-14 正向用例**不是** same-link 场景（首绑来源 = `on_assembled()` 的 shell-hook；拓扑内**无 L3 inline `connections`**）⇒ 只证「端口二次绑定」末端防线；通用（非 Packet）平面仅有读码级守卫（`src/core/module_factory.cc:1250-1262`）⇒ **决定性变异未做**。⚠️ 且 `openspec/specs/tlm-unit-assembly-surface/spec.md:65`（`tlm-unit-connection-layering`）**已含该契约**（「同一条 link SHALL NOT 同时出现在 L3 与『L2 + 外层 connections』」）⇒ **系统契约里存在一条无证据支撑的 SHALL**。 |
| **V22-2** | 未勾 | **取证缺口** | 判据要求「有 `params`」与「无 `params`」且**未准入**的两份拓扑；唯一专测 `test/test_tlm_unit_json_assembly.cc:792` **先调 `register_param_admitted("ParamLeafUnit")`** ⇒ 两份拓扑**都已准入** ⇒ 判据要求的「**未准入**」拓扑**从未被装配**；且已准入类型即使无 `params` 也 `cfg_src = &kEmptyParams`（`src/core/module_factory.cc:515-517`）⇒ `set_config` **仍被调用** ⇒ 把端口注册移入 `set_config` 时两份拓扑**仍都会注册** ⇒ 该用例对其 ⭐ 决定性变异**无判别力**（critic 轮 1 BLOCKER B1，architect 复核成立）。 |
| **V22-23** | **已勾** | **载体缺口**（非未勾） | 判据带「**变异**：去掉 `set_host` ⇒ 必红」；行为回归已绿（`[parent]` 用例 + 既有配置 10/10 rc=0），但该变异**无专测载体**（审计 §3.1 记为「手工验证」且**未留存记录**）⇒ 属「已勾但缺决定性变异载体」。 |

⇒ 前两条是**纯取证缺口**（证据不足，⛔ 非实现缺陷）⇒ 补证即可闭合，**不涉及架构决策**、**不需先等 architect SU** ⇒ 可与任何判据类 change 并行开工。

## 范围

- **In Scope**：
  1. **V22-10 same-link 取证**：构造「**L3 inline `connections`** 与 **L2+外层 exposed 引用同一 link**」的拓扑 ⇒ 硬错误 + stderr 含**具体守卫文案**与 `src_full -> dst_full`；**两平面各覆盖**（Packet 平面 = `TlmUnitPacketPort` 体系；通用平面 = `ChStreamPort` 体系 —— 此「两平面」边界为 planner 引入，**须 architect 确认其是否属判据面**）；并对**实际承重守卫**（Packet 平面 `src/core/module_factory.cc:2019-2023`；通用平面 `:1250-1262`）各做一次变异 ⇒ 必红。
  2. **V22-2 未准入夹具**：新增一个**未准入**的 `TlmUnit` 派生夹具（端口集不依赖配置 ⇒ 不必准入；⛔ **不得**放进 `ensure_registered()`）⇒ 在「无 `params`」拓扑下断言端口**存在**；并做「端口注册移入 `set_config`」变异 ⇒ **仅**「未准入 + 无 `params`」分支红，「未准入 + 有 `params`」仍绿。
  3. **V22-23 变异载体**：「去掉 `set_host` ⇒ 必红」的专测载体（行为已绿，只补变异反证），并写明**可观测断言**（如 `unitName()` 不再含父链 / `reset()` 不再递归）。
  4. **`group:` 命中顺序载体**：「`group:` 命中歧义名 **且** 该名在 `exclude` 列表」的用例 ⇒ 钉住「命中判定在 `exclude` 过滤**前**」（该正文 SHALL 现无载体；实现侧一致：`ambiguous_names` 判定在 `:1073`/`:1096`，`filterExcluded` 在 `:1115-1116`）。
  5. **NIT-1 的收口**：`openspec/specs/tlm-unit-assembly-surface/spec.md:65` 的 V22-10 契约 SHALL ⇒ 本次取证结果**移交 architect**；若 AC-1 未覆盖该句 ⇒ **已向 architect 提交 SU 请求并登记请求位置（路径 + 日期）**（⛔ 「由 architect 在 SU 中标注」不可由本 change 完成 ⇒ 不可作为本 AC 的闭合条件）。
  6. **V22-2 夹具顺序依赖**：该用例**不调 `ensure_registered()`** ⇒ 单独跑 `[port-decl]` 红、套件内绿 ⇒ 补该调用（**与第 2 项分开**：此项只解决顺序，不解决变异不红）。
- **Out Scope**：⛔ **不改实现逻辑**（若取证暴露出必须改 ⇒ 按 `plan_drift` 反馈，不在本 improvement 内扩范围）· ⛔ 不改 `ADR-X.22` 判据文本 / Status · ⛔ **不代 architect 在 SU 中标注任何内容**（只提交请求并登记位置）· ⛔ 不做 V22-21 候选集（归 `cpptlm-tlm-unit-b7-ambiguity-candidate-set`）· ⛔ 不动 `openspec/changes/archive/**` · ⛔ 不新建 ADR 级载体 · ⛔ **不重复** ① 的 `group:` 顺序用例设计（① 出设计、本份落测）。

## Why

**为什么是取证而非实现**：3 条的相关实现面**均无缺陷迹象** —— V22-10 的两道防线已被 M2/M3 变异钉死（只是用例场景不同）；V22-2 的「注册结果相同」在套件内成立（只是夹具没覆盖「未准入」）；V22-23 的行为回归绿（只是变异没落载体）⇒ ⇒ 若按「实现有缺陷」处理，会引出不必要的实现改动，反而扩大回归面。

**为什么必须补**：① `ADR-X.22` 的「V22 全勾」门槛因此不可达 ⇒ 该 ADR 无法转 `Accepted`；② `main spec:65` 的 V22-10 契约 SHALL 已进入系统契约 ⇒ 按契约判定的 verifier 无证据可引 ⇒ 会出现「契约要求 vs 无法举证」的僵持；③ 「勾了但证据不足」是本仓已知的失效模式（`ADR-X.22` 自身 V22-19b 的取证纪律）。

**为什么零回归风险**：本 improvement **只加测试**（`test/test_tlm_unit_json_assembly.cc` + 可能的新夹具）⇒ 零实现改动 ⇒ 既有配置行为零变化（仍须跑既有配置回归留档，但**预期零新增报错**）。

## What Changes

1. **V22-10 same-link 专测**（新增用例 + 拓扑 fixture）：L3 inline `connections` 与 L2+外层 exposed 引用同一 link ⇒ 硬错误 + stderr 带**具体守卫文案**与 `src_full -> dst_full`；**两平面各一例**；对各自实际承重守卫做变异 ⇒ 必红 ⇒ 变异记录绑定**具体 test case 名** ⇒ 证据入交接包。
2. **V22-2 未准入夹具**（新增夹具类型 + 用例）：夹具**不进** `ensure_registered()`；用例内 `REQUIRE_FALSE(cpptlm::is_param_admitted("<Type>"))` 自证未准入；「无 `params`」拓扑下端口**存在** ⇒ 与「有 `params`」拓扑注册结果**相同**；变异「端口注册移入 `set_config`」⇒ **仅**「未准入 + 无 `params`」红。
3. **V22-23 变异载体**：构造「去 `set_host`」的变异用例（可观测断言：父链 `unitName()` 缺失 / `reset()` 不递归）⇒ 必红。
4. **`exclude` 顺序用例**：`group:` 命中歧义名且该名在 `exclude` 列表 ⇒ 仍硬错误（命中判定在过滤前）⇒ 并在交接包记录「该语义是**期望**（配置作者写 `exclude` 也挡不住歧义硬错误）还是缺陷」⇒ 请 architect 确认。
5. **V22-2 夹具顺序依赖修复**：该用例补 `ensure_registered()` ⇒ `[port-decl]` 单跑绿（与套件内一致）。
6. **NIT-1 收口**：把 AC-1 的取证结果**移交 architect**；未覆盖 `:65` 时**提交 SU 请求 + 登记请求位置**（路径 + 日期）。
7. **登记行**：本份在 `.rddf/improvement-suggestions.md` 的登记行（SF-1 体例，与 ① / ③ 口径一致）。

## Acceptance

- [ ] **AC-1（V22-10 取证 · 决定性）**：新增用例覆盖 **L3 inline + L2+外层同 link** 的双写场景，**两平面各一例**（Packet 平面 / 通用 ChStream 平面），且：① 断言 stderr 含**具体守卫文案**（`TlmUnit Packet 端口已被绑定` / `端口已被绑定`）**且** 含 `src_full -> dst_full` ⇒ **排除**「因 `processed_connections` 去重旁路（`:1246` 命中即 `DPRINTF` 跳过，不 Error）而假绿」；② 对各自实际承重守卫的变异**判红且绑定具体 test case 名**（Packet 平面 `src/core/module_factory.cc:2019-2023`；通用平面 `:1250-1262`）；③ ⚠️ **退出条件**：若某平面因 `:1969`（TlmUnit exposed 单层上限；`shell.<port>` 深度 = 1 **允许**，≥3 层触限）导致 same-link 拓扑**造不出** ⇒ 本 AC 记 **red** + 交 architect 裁定并在交接包登记，⛔ **不得**降级为「非 L3」用例充数。
- [ ] **AC-2（V22-2 取证 · 决定性）**：新增**未准入**夹具（⛔ 不进 `ensure_registered()`）的用例：① 用例内 `REQUIRE_FALSE(cpptlm::is_param_admitted("<Type>"))` **自证未准入**（防进程级静态污染）；② 「有 `params`」与「无 `params`」两份拓扑**注册结果相同**且端口存在；③ 变异「端口注册移入 `set_config`」⇒ **仅**「未准入 + 无 `params`」分支红，「未准入 + 有 `params`」**仍绿**（⇒ 证明差异确由准入态驱动）⇒ 变异记录入交接包。
- [ ] **AC-3（V22-2 夹具顺序依赖）**：`./build/bin/cpptlm_tests "[port-decl]"` **单跑**全绿（与套件内一致）⇒ 消除「只在套件内绿」的顺序依赖。⚠️ 与 AC-2 **分开**：本项只解决顺序，不解决变异不红。
- [ ] **AC-4（V22-23 变异载体 · 可观测）**：新增用例覆盖「去掉 `set_host` ⇒ 必红」，且**写明可观测断言**（如 `unitName()` 不再含父链 / `reset()` 不再递归到 leaf）⇒ 变异红有**具体对象**，不只是一句「必红」⇒ 变异记录入交接包。
- [ ] **AC-5（`exclude` 顺序载体）**：新增用例「`group:` 命中歧义名 **且** 该名在 `exclude` 列表」⇒ 仍硬错误 ⇒ 该正文 SHALL 获得判别力载体；且交接包记录「此语义为**期望**（配置作者的 `exclude` 挡不住歧义硬错误）还是缺陷」⇒ 请 architect 确认。
- [ ] **AC-6（NIT-1 收口）**：`main spec:65` 的 V22-10 契约 SHALL —— AC-1 的取证结果**已移交 architect**（交接包记录移交位置与日期）；若 AC-1 **未覆盖**该句 ⇒ **已提交 SU 请求并登记请求位置（路径 + 日期）** ⇒ 二者满足其一即可 ⇒ ⛔ 不得停留在「已声明但无证据」状态。
- [ ] **AC-7（tag 覆盖 + 零回归 + 计数）**：① `./build/bin/cpptlm_tests --list-tests "[json-assembly]" | grep "matching test cases"` 的**前后差值** = 本份新增用例数（基线 **39**）⇒ ⛔ **不用**文件级 `grep -c "^TEST_CASE"`（该计数与 tag 无关 ⇒ 无法暴露漏挂）；② 每个新增 `TEST_CASE` 的 tag 行**显式含** `[json-assembly]`（可 grep 核对）；③ `[json-assembly]` 全绿（failures=0）；④ 既有配置 10/10 `rc=0`（逐份命令与结果留档）。
- [ ] **AC-8（交接包 · 路径钉死）**：交接包落 `.rddf/reviews/<change>-handoff.md`，逐条列 V22-2 / V22-10 / V22-23 + `exclude` 顺序 + NIT-1 的证据命令 → 等级（✅ 变异反证 / ◐ 读码）→ **变异记录 + 绑定 case 名** ⇒ architect 拿到即可逐条回填。
- [ ] **AC-9（登记行 · SF-1 体例）**：本份在 `.rddf/improvement-suggestions.md` 有登记行 ⇒ 与 ① / ③ 的登记口径一致（⛔ 不出现「三份中两份有登记、一份没有」的不一致）。
- [ ] **AC-10（验收工作量显式化）**：交接包记录**变异次数与重建成本**（约 6 次变异 × 每次重建 1 GB 级链接）⇒ ⛔ 不得因此把本份降级为「读码级」。

## Capabilities

- **新获得**：
  - `ADR-X.22` 的 **V22-2 / V22-10** 两条未勾判据的**直接判别力证据**（含 ⭐ 决定性变异）+ **V22-23** 的决定性变异载体 ⇒ 勾选后 `ADR-X.22` 达 **23/24**（**24/24 另需 ① 闭合 V22-21**）。
  - 「`group:` 命中判定在 `exclude` 过滤前」这条正文 SHALL 的**判别力载体**。
  - `main spec:65` 的 V22-10 契约 SHALL 获得证据支撑或已提交**带位置的** SU 请求 ⇒ 不再「声明了却无法举证、也无人在跟」。
  - 测试夹具的**自含性**（`[port-decl]` 单跑绿）⇒ 消除顺序依赖型假绿。
- **明确不获得**：
  - ⛔ **不获得** V22-21 的闭合（候选集语义缺口 + 剪枝缺口 ⇒ 归 `cpptlm-tlm-unit-b7-ambiguity-candidate-set`）⇒ ⇒ **本份单独完成时 `ADR-X.22` 只能到 23/24**。
  - ⛔ **不获得**任何实现修复（若取证暴露实现缺陷 ⇒ 走 `plan_drift` 另立）。
  - ⛔ **不获得** `ADR-X.22` 转 `Accepted`（仍需 V22-21 闭合 + 候选集 SU 拍板）。
  - ⛔ **不获得**「两平面」判据面的权威认定（该边界为 planner 引入 ⇒ 须 architect 确认）。

## Impact

- **受影响面**：`test/test_tlm_unit_json_assembly.cc`（新增用例 + 新夹具类型）· `.rddf/reviews/<change>-handoff.md`（交接包）· `ADR-X.22` 的回填输入（architect 写集）。
- **边界**：⛔ 零实现改动 · ⛔ 不改判据文本 · ⛔ 不代 architect 写 SU · ⛔ 不动 `openspec/changes/archive/**` · ⛔ 不新建 ADR 级载体。
- **回滚**：仅测试与交接工件 ⇒ 可整体 revert；⛔ 若同批落地了 main spec 的 NIT-1 标注 delta ⇒ 归档后不可单元 revert。
- **建议执行序**：**本份可立即开工**（零依赖）⇒ ① 待 architect SU ⇒ ③ 的 AC-1 / AC-3 待本份结果 ⇒ ⇒ 本份**不阻塞** ①③ 的准备。
- **风险**：

| # | 风险 | 缓解 |
|:--:|---|---|
| R1 | same-link 拓扑在某平面造不出（`:1969` 单层上限；`shell.<port>` 深度 1 允许、≥3 层触限）⇒ 用例退化为「非 L3」 | AC-1 的**退出条件**：记 red + 交 architect 裁，⛔ 不得降级充数 |
| R2 | 变异走 `processed_connections` 去重旁路（`:1246` ⇒ `DPRINTF` 跳过、不 Error）⇒ 「不红」被误读为判据不成立 | AC-1 要求 stderr 含**具体守卫文案 + `src_full -> dst_full`** |
| R3 | 未准入夹具被同文件其它用例提前准入（`register_param_admitted` 是**进程级静态**）⇒ 未准入语义丢失 | AC-2 的用例内 `REQUIRE_FALSE(is_param_admitted(...))` 自证 + 夹具**不进** `ensure_registered()` |
| R4 | 新用例漏挂 `[json-assembly]` tag ⇒ 计数不增、失败恒真 | AC-7 用 `--list-tests` **前后差值** + 逐个新 `TEST_CASE` 的 tag 行 grep |
| R5 | 变异残留未恢复 ⇒ 污染后续取证 | 每次变异后 `git diff --stat -- src/ include/` 必须为空（交接包留证） |
| R6 | 变异重建成本被压成「读码级」（约 6 次变异 × 1 GB 级链接） | AC-10 显式记录次数与成本 ⇒ 不得降级 |

## metis 结论

> metis 1 轮（2026-12-11 · 两次会话合并）· 覆盖清单：`cpptlm-tlm-unit-b7-ambiguity-candidate-set` · `cpptlm-tlm-unit-v22-evidence-backfill`（本份）· `cpptlm-tlm-unit-v22-residual-governance`。

| # | Finding | 处置 |
|:--:|---|---|
| P0-4 | 事实错误：V22-23 **已是 `[x]`** ⇒ 「3 条未勾」不成立；`21/24 → 24/24` 与「不获得 V22-21 闭合」自相矛盾 | **采纳**：架构依据表改为「2 条未勾（V22-2 / V22-10）+ V22-23 已勾但缺决定性变异载体」；Capabilities 改为「勾后 **23/24**（24/24 另需 ① 闭合 V22-21）」 |
| P0-1 | AC-2 的取证在**未变异基线**上跑 ⇒ 按定义全绿 ⇒ 零信息量（该条针对 ①，同型缺陷不适用于本份） | **采纳（自检）**：本份所有变异类 AC 均**要求**在变异构建上取证（AC-1/AC-2/AC-4）⇒ 无同类恒真风险 |
| P1-6 | AC-7 的计数口径自我拆台（`grep -c "^TEST_CASE"` 与 tag 无关） | **采纳**：AC-7 改为 `--list-tests "[json-assembly]"` **前后差值**（基线 39）+ 逐个新 `TEST_CASE` 的 tag 行 grep |
| P1-7 | AC-2 缺「未准入」的机械断言（`register_param_admitted` 进程级静态 ⇒ 易被污染） | **采纳**：AC-2 加 `REQUIRE_FALSE(is_param_admitted(...))` 自证 + 夹具不进 `ensure_registered()` + 变异后**仅**「未准入+无 params」红 |
| P1-7b | AC-1 变异红须证明**未走 `processed_connections` 去重旁路** | **采纳**：AC-1 加 stderr 具体守卫文案 + `src_full -> dst_full` 断言 |
| P1-7c | AC-1 须把「造不出」的退出条件写进 AC 本体 | **采纳**：AC-1 第③点（记 red + 交 architect，⛔ 不得降级） |
| P2-13 | AC-6 的第二分支（「architect 在 SU 标注」）不可由本 change 闭合 ⇒ AC 永远无法完成 | **采纳**：AC-6 改为「取证结果移交 architect」**或**「已提交 SU 请求并登记请求位置（路径 + 日期）」⇒ 二者满足其一 |
| P2-14 | AC-4 的「必红」缺可观测对象 | **采纳**：AC-4 加可观测断言（`unitName()` / `reset()` 递归） |
| P2-6 | 缺「两平面」的归属判据（判据文本无「两平面」，系 planner 引入） | **采纳**：AC-1 加「该边界须 architect 确认其是否属判据面」+ Capabilities「不获得两平面判据面的权威认定」 |
| P2-3 | 「73 个既有用例」跨量纲借用（该数是**测试用例数**，非配置回归口径） | **采纳**：本份不引用该数 ⇒ 改用可执行的 `[json-assembly]` 标签口径（AC-7） |
| P1-9 / P2-5 | 缺「登记行」AC（① 有、③ 有、本份缺 ⇒ 口径不一致） | **采纳**：AC-9 + What Changes 第 7 点 |
| P2-5' | 缺验收工作量显式化（变异次数 × 重建成本 ⇒ 易被压成读码级） | **采纳**：AC-10 |
| 边界 | 进程级静态污染（`register_param_admitted` / `ModuleGroup` 表） | **采纳**：AC-2 自证 + 风险行 R3 |
| 边界 | 变异重建成本 | **采纳**：AC-10 + 风险行 R6 |
| 边界 | 「两平面」边界归属未确认 | **采纳**：AC-1 + Capabilities |


---

## 事后更正块（2026-12-11 · 通用平面承重守卫行号 · ⛔ 不改写上方历史正文）

> **体例**：追加内容。上方 AC-1 ② 的括注「通用平面 `src/core/module_factory.cc:1250-1262`」**保持原样不改**（该 change 已归档，其文本属历史记录）。
> **更正内容**：该行号**不成立** ⇒ 通用平面的实际承重守卫是 **`:2170-2174`**（Step 7c 暴露端口路径的 `isBound` 守卫）。

| # | 项 | 内容 |
|---|---|---|
| F1 | 结论 | **`:1250-1262`（B-9）对本场景不承重**：变异 M2（关掉 B-9 的 `src_bound \|\| dst_bound`）后 `[v22-10]` **3 例 10 assertions 全绿** ⇒ 该守卫在「L3 inline + L2+外层同 link 双写」场景下**不触发**（暴露端口路径在 B-9 之前就已建立绑定并走自己的守卫） |
| F2 | 实际承重守卫 | **`:2170-2174`**：变异 M2b（关掉 `internal_port->isBound() \|\| peer_stream_port->isBound()`）⇒ **仅通用平面用例红**，且 `r.ok` 变 **true**、stderr **为空** ⇒ 双写**静默成功** ⇒ 该守卫是该场景的**唯一**防线 |
| F3 | AC-1 ② 的实质要求 | ✅ **仍满足**（「对各自**实际**承重守卫的变异判红且绑定具体 test case 名」）⇒ 本更正**不改** AC 的判定结论，只更正**行号指针** |
| F4 | 已在何处落地 | `docs/adr/ADR-X.22-tlm-unit-assembly-surface-contract.md` 的 **V22-10 回填行**（2026-12-11）内已写明「⚠️ **指针更正**：`:340` 所记 `:1250-1262` 经实测**不承重** ⇒ 实际承重 = `:2170-2174`，**以本行为准**」 |
| F5 | 影响面 | ⛔ 本更正**不**使 V22-10 的回填失效（回填行只引用**两平面用例**的 case 名级证据 + M1/M2b 变异，不引用含 `exclude` 用例的整组计数）⇒ 唯一需同步的是：`exclude` 用例的标题 / tag 由 `[v22-10]` 改到 B-7/V22-21 面时，**同批更正** `.rddf/reviews/cpptlm-tlm-unit-v22-evidence-backfill-verify.md` 与 `-handoff.md` 的用例计数与过滤口径（归 `cpptlm-tlm-unit-b7-ambiguity-implementation` 的 AC-7） |
