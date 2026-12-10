# ADR-X.22 审稿报告

- **产物**: `docs/adr/ADR-X.22-tlm-unit-assembly-surface-contract.md`
- **档位**: `arch`（oracle 审查域 = 其他审查）
- **审查者**: oracle（2 轮）→ critic（2 轮）
- **结论**: oracle 第 1 轮 REJECT → 第 2 轮 11/11 闭合但新引入 1 BLOCKER → 已修；critic 第 1 轮 REJECT（1 BLOCKER）→ 第 2 轮 **PASS / mergeable: yes / scope_exceeded: false**
- **预算**: oracle 1 + 1 复审（ADR 级）；critic 2（上限 2，已用尽）

> 本文件为**过程日志**（审稿轮次与 finding），⛔ 不进 ADR 正文（per `docs/adr/README.md` §7.1/§7.2 与仓级文档卫生纪律）。

---

## 一、oracle 第 1 轮（REJECT）

| # | Finding | 严重度 | 处置 |
|:--:|---|---|---|
| R1 | D5 归属不可实施：`ModuleFactory` 无宿主指针 ⇒「内层 factory 建 parent 链」无落点 | BLOCKER | 改「宿主经 `internal_factory`」+ 新增 `ModuleFactory::set_host()`；⛔ 不挂 `simulate_instantiate` |
| R2 | D1 依赖条件调用：无 `params` 且非 param-admitted ⇒ `set_config` 跳过 | BLOCKER | 注册时机改**构造期**；端口集依赖配置 ⇒ 必须 param-admitted |
| R3 | V22-7 现状不可满足；失败路径留 `ModuleGroup` 悬垂 | BLOCKER | 拆为 (i) 本 change 撤销 `registerInstance` + (ii) 全量归 B-4 |
| R4 | D4 三事混写：现状**无类型判定**（是引入非改序）；与 X.21 D2 不同轴；作用域未定 | BLOCKER | 订正事实、作用域仅 TlmUnit 端点、理据与 X.21 D2 解耦、登记行为翻转 |
| R5 | D2×D3 缺衔接：`isBound()` 无法区分绑定来源 | BLOCKER | 新增 D3b（绑定来源可判定 + 互斥） |
| R6 | D7 停在「(A) 的义务 + (B) 的实现能力」中间态 | BLOCKER | 显式选 (B) + 归属 + 过渡纪律 |
| R7 | `ModuleGroup` 跨层同名覆盖未登记；V22-18 引错冻结头组 | BLOCKER | 新增 B-7 + V22-20 改两组真实路径 |
| R8 | 钩子声明位置未定（`SimModule` vs `TlmUnit` 差一个量级） | BLOCKER | 声明在 `TlmUnit` + Step 9 `dynamic_cast` |
| R9 | 新生产类型名若含 `poc` 会打红现绿断言 | BLOCKER | D6 命名约束 + V22-17 |
| R10 | 前置依赖漏「X.21 D2 change 实施」 | BLOCKER | Metadata / D6 / Verification 三处一致标注前瞻 |
| R11 | 用户裁决「移除 `attach_*`」无承载 | BLOCKER | 新增 D8（退役时点 + 并存期） |

## 二、oracle 第 2 轮（只验闭合）= REJECT

- **R1~R11：全部闭合**（逐条独立核对代码与文件）。
- **新引入 BLOCKER（类别③ 自相矛盾）**：回滚路径仍写「唯一有行为变化的是 D4」，与 D5（parent 链影响既有 JSON 装配的 `unitName()` / 层次 `reset()`）矛盾；且 D5 无零回归判据。
- **处置**：回滚拆 U1~U4（含 U3 = `set_host` + parent 链）；新增 V22-23（既有装配 reset/tick 一致性 + 变异「去 `set_host` ⇒ 必红」）；V22-18/V22-21 补「既有配置零新增报错」。
- **NITS 已修**：选项 E 的 override 行号（`pcie_endpoint_ip.cc:161` / `apu_soc.cc:51`）；V22-20 改**真实路径**并订正签名锁源归因（`include/core/sim_module.hh:104-107`，非 X.20 D4）；标注现有 IC5 载体 2 条路径磁盘不存在 ⇒ 恒真假绿、⛔ 不得引用。

## 三、critic 第 1 轮（REJECT，mergeable: no）

| # | Finding | 严重度 | 处置 |
|:--:|---|---|---|
| C1 | D3b「⛔ 禁止直指孙层 leaf」与 `ADR-X.21:81` D7「宿主**允许**再暴露孙层」冲突，且未走登记通道（讹 ①+③） | BLOCKER | 采 critic 方案②：撤总禁令，只裁「同一端口 ⛔ 不得既内接又外露」，层数归 X.21 D2；行为面入 U4 + V22-14 |
| SF-1 | D7 正文要求「配置层禁令 + 文档登记」，V22-19 写「或」⇒ 执行层级未定死；出向图模型未定义（代码边？） | SHOULD_FIX | 过渡纪律改显式**文档级禁令**（实施 change 须显式选择机判/文档级）+ 新增「图模型口径」条 |
| SF-2 | 未触发 `ADR-X.18` E-1（用户自写 JSON ⇒ 深度守卫 SHALL 独立立项重议） | SHOULD_FIX | D7 归属行并置登记 E-1 |
| SF-3 | D3 L1 fallback 未声明作用域（可能翻转 F-2 对非 TlmUnit 的行为） | SHOULD_FIX | L1 行限定「仅端点类型判定为 TlmUnit 时启用」+ V22-12 负例 |
| SF-4 | V22-11 未带「既有配置零新增报错」 | SHOULD_FIX | 已补（同批取证） |
| NIT-1 | F-20 无判据引用 | NIT | 删行 |
| NIT-2 | 选项表缺 H 行（疑删列残留） | NIT | 合并行改为 `G/H` 标签 |
| NIT-3 | parent 链后 `reset()` 可能双遍历（`children_` 与 `internal_factory`） | NIT | V22-15 加「不双复位（两路径幂等）」 |

## 四、critic 第 2 轮（只验闭合）= PASS

- **BLOCKER 闭合**：全文 grep「禁止直指孙层」零命中；`ADR-X.21:81` 原文未动；X.22 两处「孙层」均为「归 X.21 D2 / 不受本 ADR 禁止」；新裁定属 X.21 D7 未覆盖的组合面增量，不构成收窄 ⇒ 方案② 成立。
- **新引入 BLOCKER**：无（四类判据逐条过）。
- **判定**: `PASS` · `mergeable: yes` · `scope_exceeded: false`。

## 五、取证面与遗留

- critic 未实跑 `./test.sh`（只读审查），R4 的「既有 exposed 配置大概率仍绿」属**静态判定** ⇒ 实施 change 必须以 `configs/dgpu_board_v1.json`、`cep_ssp_e2e`、`test_simmodule_exposed_port_wiring.cc` 全量回归收口。
- 审查者报告其 `shell` 权限被拒一次（无法跑 `git diff`）；本侧已补证：`git status --porcelain docs/adr/ADR-X.21*` = `M `（staged），`git diff --cached` 内容为 2026-12-04 的 `## Status Update`（7 行），**本轮零改动**。
- **实施前必补测**：V22-1/2/3/12 在 X.21 D2 change 落地前不可执行（前瞻判据）。

---

# 附：V22 判据回填审稿（2026-12-10 · architect）

> **对象**：`docs/adr/ADR-X.22-tlm-unit-assembly-surface-contract.md` 的 **V22-1~V22-23 判据回填**（2026-12-10）。
> **性质**：判据**状态推进**（勾选 + `## Status Update` 记录），⛔ **不改 D1~D8 正文、不改判据文本、不改判据集合**。
> **审查链**：oracle（裁定复核 · REJECT · 见 §三）→ critic（arch 档 · 见 §四）⇒ 由 architect 誊写（审查者只读）。
> **关联**：change `cpptlm-tlm-unit-assembly-v22-closeout`（2026-12-10 归档）· 交接包 `.rddf/reviews/cpptlm-tlm-unit-assembly-v22-closeout-handoff.md` · 证据审计 `.rddf/reviews/ADR-X.22-V22-evidence-audit.md`。

## 一、结论

| 项 | 结论 |
|---|---|
| **V22 勾选** | **21 / 24 已勾**（V22-19 / V22-19b 为 2026-12-08 已勾；本次新勾 19 条） |
| **未勾** | **V22-2**（判据的「未准入」拓扑从未被装配 ⇒ ⭐ 决定性变异无判别力）· **V22-10**（same-link 场景未取证 · 决定性变异未做）· **V22-21**（候选集口径未定义 + 实现存在剪枝缺口） |
| **Status** | **仍为 Proposed**（「V22 判据全勾」未达成 ⇒ 不转 Accepted） |
| **本次新发现** | ① main spec 出现**假契约**（`:181` + `:195`/`:196` 合起来蕴含「装配树内同名实例（含同名模块子树内）SHALL 被登记为歧义」> 实现）② F-14 载体**误引 + 同名撞车**（应为 `ADR-X.22` F-14，且该载体**无活载体**）③ 剪枝缺口**实证**（同名模块 ⇒ 子树不递归）④ V22-2 的「未准入」场景从未被装配 ⇒ ⭐ 变异无判别力 ⑤ main spec `:65` 存在**未取证**的 V22-10 契约 SHALL ⑥ V22-2 专测**夹具顺序依赖**（既有） |

## 二、逐条证据表

> **等级约定（critic SF-3 后拆四档）**：
> **✅ 专测+变异反证** = 有专测**且**有变异反证记录 · **✅ 专测（断言自证）** = 有专测，且该断言**本身**即「变异必红」的充分条件（去守卫 ⇒ pair 数变 / 去 catch ⇒ 异常穿出 / 还原 `DPRINTF+continue` ⇒ `instantiateAll` 返 true ⇒ `REQUIRE_FALSE` 失败）——⚠️ **未单独跑该变异** · **◐ 读码/清单级** = 无专测，靠读码或文档级清单 · **⛔ 未取证** = 判据语义或决定性场景未闭合。
> **命令口径**：`./build/bin/cpptlm_tests "<filter>"`（worktree 权威二进制，2026-12-10 归档前复跑）；配置回归 = `./build/bin/cpptlm_sim <cfg> --cycles 10`。

| 判据 | 证据（命令 → 结果） | 等级 | 限定 / 备注 |
|---|---|---|---|
| **V22-1** | 读码：`TlmUnitPacketShell` 构造期 `mirrorExisting*`（`src/core/tlm_unit_packet_shell.cc:35-36`）+ `param_admission` 白名单；`[port-decl]` | ◐ 读码/清单级 | ⛔ `add{Up,Down}streamPort` 仍在 **Step 6 通用路径**（`module_factory.cc:985/987/1006`）⇒ 本条 ⛔ 限定于「TlmUnit 端口声明面」 |
| **V22-2** | — | ⛔ | **不勾（critic B1）**：唯一专测 `AC-1: 有 params / 无 params 的端口注册结果相同`（`test/test_tlm_unit_json_assembly.cc:792`）**先调 `register_param_admitted("ParamLeafUnit")`** ⇒ 两份拓扑**都已准入** ⇒ 判据要求的「**未准入**」拓扑**从未被装配**；且已准入类型即使无 `params` 也 `cfg_src = &kEmptyParams`（`module_factory.cc:515-517`）⇒ `set_config` **仍被调用** ⇒ 把端口注册移入 `set_config` 时**两份拓扑仍都会注册** ⇒ 该用例对其 ⭐ 决定性变异**无判别力**（与 V22-10/21 **同口径**）。⚠️ main spec 同场景（`tlm-unit-assembly-surface/spec.md` 的「有 params 与无 params 注册结果相同」）**同样带「未准入」限定** ⇒ 契约侧同源未取证。⚠️ 另：该用例**不调 `ensure_registered()`** ⇒ 单独跑 `[port-decl]` 红、套件内绿（夹具顺序依赖，**既有缺陷**）—— ⚠️ **补这一行只解决夹具顺序，不解决「未准入」缺失与「变异不红」** |
| **V22-3** | `AC-2: 纯数字端口标签 ⇒ 硬错误` `[port-decl]` → 绿（单跑亦绿） | ✅ 专测（**断言自证**：纯数字标签 ⇒ 端点分类失败 ⇒ 硬错误） | ⛔ 未单独跑该变异 |
| **V22-4** | `AC-3: on_assembled 对顶层 TlmUnit 恰好一次…` + `嵌套壳每层各一次` `[hook]` → 绿 | ✅ 专测 | — |
| **V22-5** | `AC-3: on_assembled 幂等（守卫内首次执行只 1 次）` `[hook]` → 绿 | ✅ 专测（**断言自证**：去守卫 ⇒ body 执行 2 次 ⇒ 该断言必红） | ⛔ **未单独跑该变异** |
| **V22-6** | `AC-4: 钩子失败 ⇒ instantiateAll false + stderr 含壳名（不崩）` `[hook]` → 绿 | ✅ 专测（**断言自证**：去 Step 9 的 `catch` ⇒ 异常穿出 ⇒ 该断言必红） | ⛔ **未单独跑该变异** |
| **V22-7** | **本次新增** `V22-7: 钩子失败 ⇒ 撤销本层 registerInstance（存活期）…` `[v22-7]` → 绿（6 assertions）；**变异 M1**（删 `module_factory.cc:2271` 的 `eraseInstance`）⇒ **判红** | ✅ 专测+变异反证 | 撤销落点 `module_factory.cc:2271`（Step 9 钩子 catch）；⚠️ AC-3 原述「析构清名致事后恒真」前提**被证伪**（`instances = move(object_instances)` 在 `:2330` 晚于失败返回点 `:2273`）⇒ 用例仍取存活期取样 |
| **V22-8** | 读码：`module_factory.cc` **全文件无 `->init()` 调用** ⇒ Step 6/7c 接线不依赖 `init()` | ◐ 读码/清单级 | 无专测（判据本身无变异要求）；⚠️ 前序 json-assembly 验收报告 AC-5 曾声称有专测「JSON 接线不依赖 init」⇒ `grep -rn "不依赖 init" test/` **零命中**（**前序报告过 claim**，本表按读码级计） |
| **V22-9** | `D3(b): 父 inline connections 引用父自身 ⇒ 硬错误` `[layering]` → 绿 | ✅ 专测 | L1~L4 分工为**结构性读码** ◐ |
| **V22-10** | — | ⛔ | **不勾**：① V22-14 正向用例**非** same-link 场景（首绑源 = `on_assembled()`/shell-hook，拓扑内无 L3 inline `connections`）⇒ 只证「端口二次绑定末端防线」；② 通用平面仅读码级守卫（`:1250-1262`）⇒ **决定性变异未做** |
| **V22-11** | `D3: exposed label 与自身端口同名 ⇒ 硬错误` + `跨顶层重复 ⇒ 硬错误` `[layering]` → 绿 | ✅ 专测 | — |
| **V22-12** | `AC-6: D4 判定顺序 —— TlmUnit 自身端口优先于 exposed` `[classification]` → 绿 | ✅ 专测+变异反证 | 变异记录见 json-assembly 验收报告（`.rddf/reviews/cpptlm-tlm-unit-json-assembly-verify.md` §1 AC-2 记「恢复旧顺序 ⇒ 必红」）；负例（非 TlmUnit 零变化）在同用例内 |
| **V22-13** | 既有配置 10/10 `rc=0`（含 5 份 exposed 配置）；行为翻转清单登记于 json-assembly change 的 design.md | ✅ 专测（回归） | 清单本身 ◐（文档级） |
| **V22-14** | **本次新增** `V22-14: 正向冲突（壳钩子先绑 → 外层再引用同一端口）` `[bind-source]` → 绿（3 例）；**变异 M2**（删 `:2021` 的 `isBound()`）⇒ **仅正向红**；**变异 M3**（关 `:2252` 的 `s_bind_guard`）⇒ **仅反向红** | ✅ 专测+变异反证 | ⚠️ 正/向由**两道互补防线**兜住（`:2019` isBound / `simple_port.hh:101` scoped bind guard），**各管一个方向**、均承重 ⇒ 原 AC「删 `:2021` ⇒ 正反同红」**不成立**（已更正） |
| **V22-15** | `D5: parent 链 + unitName + reset 不双复位 + 壳 tick 驱动 leaf` + `层次 reset 覆盖 plain SimObject leaf` + `D5: add_child 幂等` `[parent]` → 绿 | ✅ 专测 | — |
| **V22-16** | `D5: … + 壳 tick 驱动 leaf` `[parent]` → 绿 | ✅ 专测 | — |
| **V22-17** | `AC-14: 生产壳示例拓扑可装配 + 类型已注册` + `getRegisteredTypes()` 断言 `[ac14]` → 绿；`cpptlm_sim --list-types --json` → `count=65`、**0** 个类型名含 `poc` 子串、`TlmUnitPacketShell` 在册 | ✅ 专测 | **双二进制**取证 |
| **V22-18** | `B-3: TlmUnit 壳内 leaf 缺 adapter ⇒ 硬错误` + `B-3: 顶层 ChStream 模块缺 adapter ⇒ 非硬错误` `[adapter]` → 绿；main spec 正文 `:158-166` **已合并**（`直接装配的本层` ×2） | ✅ 专测（**断言自证**：还原 Step 7a `DPRINTF+continue` ⇒ `instantiateAll` 返 true ⇒ `REQUIRE_FALSE` 必红） | ⛔ **未单独跑该变异**；作用域按 2026-12-10 SU 裁定（「直接装配的本层」） |
| **V22-19** | （2026-12-08 已勾）`cpptlm-tlm-unit-subtopology` 归档（AC-10 PASS） | ✅ | — |
| **V22-19b** | （2026-12-08 已勾）`cpptlm-tlm-unit-directional-cycle-detection` 15/15 AC PASS | ✅ | ⚠️ 其判据面为「**同一方向子图内**」⇒ PPR-18 的「两方向**分别报出**」不属本条；且该场景落在 **X.21 的 capability** ⇒ 本条已勾状态**不被推翻**（见 §五 残留 2） |
| **V22-20** | `AC-12` `static_assert`（`simulate_instantiate` 签名不变）+ `git diff --stat` **5 条冻结头 = 0 行** | ✅ 专测+变异反证 | 5 路径：`cpptlm_emulator.h` / `pcie_endpoint_tlm.h` / `pcie_bundles_tlm.hh` / `pcie_display_device.hh` / `pcie_endpoint_ip.hh` |
| **V22-21** | — | ⛔ | **不勾**：① 「SU 未定义候选集 ⇒ 实现说了算」是**循环论证**（候选集 = 契约语义）；② 实现**不满足**宽候选集 —— `collect()`（`module_factory.cc:828-841`）遇**同名模块**即 `continue` ⇒ **子树不递归** ⇒ 其内同名 leaf 不进歧义集（**实证**：两壳各含同名 leaf ⇒ 命中；两壳各含**同名模块**、其内各有同名 leaf ⇒ **不命中**）⇒ 与 main spec 现正文 `:181`/`:195`/`:196` **不符**（⚠️ 该处实际措辞是「候选集**含**模块实例名与对象实例名」；「装配树内全部实例名」只在归档 change 的 `design.md:80` ⇒ **不可**按后者检索 main spec） |
| **V22-22** | `B-6: 『自建装配 + 基类 inline modules』禁令可 grep` `[b6]` → 绿 | ✅ 专测 | 文档级禁令可 grep（`include/core/tlm_unit.hh`） |
| **V22-23** | `[parent]` 用例 + 既有配置 10/10 `rc=0` ⇒ **行为回归绿** | ◐ 读码/清单级 | ⚠️ 判据的「**变异去 `set_host` 必红**」**无专测载体**（审计 §3.1 记为**手工验证**、无命令与记录留存 ⇒ 本表按「**手工验证未留存记录**」计）⇒ 与 V22-10 同口径登记 |

### 2.1 逐条隔离扫描（2026-12-10 回填时复跑）

25 个判据专测**逐个单跑**：**24 绿**，唯一例外 = V22-2 的专测（夹具顺序依赖）⇒ 除该例外外，各判据证据**不依赖其它用例先跑**。

### 2.2 归档后核对（AC-2 口径）

| 项 | 值 |
|---|---|
| main spec 旧全称句 `同一装配内跨层同名实例 SHALL 为硬错误` | **0 命中** ✅ |
| main spec 新正文 `直接装配的本层` | **2 命中** ✅ |
| `openspec validate --specs --strict` | 归档前后**同为** `94 passed / 58 failed`（152 items）⇒ **未新增 issue** ✅ |
| 58 项的等级 | **全部 WARNING（0 error）**：46 条 Purpose 占位 + 72 条 Requirement 过长 ⇒ 仓级治理债，**非**结构错误 |

## 三、oracle 复核（裁定层 · 2026-12-10）

> **输入**：拟议的三项裁定（V22-10 等价覆盖并勾选 / V22-21 勾选 + 登记 R7 部分闭合 / AC-2 改用「issue 集合与基线一致」判据）。
> **结论**：**REJECT**（审查域 = 其他审查）。
> **architect 的复核**：oracle 的四项指控经独立复核**全部成立** ⇒ 本次回填按修正后的方案执行（V22-10 / V22-21 不勾、AC-2 不单方面降判据、Status 保持 Proposed）。

| oracle 指控 | 独立复核 | 采纳 |
|---|---|---|
| V22-14 用例非 same-link 场景（无 L3 inline `connections`；首绑源 = shell-hook） | ✅ 成立 | ✅ ⇒ V22-10 不勾 |
| `collect()` 遇同名模块 `continue` ⇒ 子树剪枝 ⇒ 与 main spec `:181`/`:195`/`:196` 不符 | ✅ **实证**（FLAT 命中=1 / NESTED 命中=0） | ✅ ⇒ V22-21 不勾 + main spec 假契约须修 |
| PPR-18 是独立阻塞 | ✅ 实现证实（`fail_hard` 后 `return false`）**但归属 X.21 的 capability** ⇒ **阻塞 X.21 而非 X.22**；V22-19b 判据面为「同一方向子图内」⇒ 已勾不被推翻 | ◐ 部分采纳（归属修正后采纳） |
| AC-2 替代判据 = 降判据 + 集合比较法不严（`tail -2` 只比计数） | ✅ 成立 | ✅ ⇒ architect 不降判据，交 planner/AC owner 出 waiver |
| 「归档前置」时序倒置 | ✅ 成立 | ✅ ⇒ 如实登记，不倒填 |

## 四、critic 审稿（arch 档）

### 4.1 轮 1（2026-12-11 · REJECT · `mergeable: no` · `scope_exceeded: true`）

**1 BLOCKER + 5 SHOULD_FIX + 4 NITS。** architect 的独立复核结论：

| critic 条目 | 复核 | 处置 |
|---|---|---|
| **B1**（BLOCKER）**V22-2 勾选依据不足**：唯一专测**先 `register_param_admitted("ParamLeafUnit")`** ⇒ 两份拓扑**都已准入** ⇒ 判据要求的「**未准入**」拓扑**从未被装配**；且已准入类型即使无 `params` 也 `cfg_src = &kEmptyParams`（`module_factory.cc:515-517`）⇒ `set_config` **仍被调用** ⇒ 该用例对其 ⭐ 决定性变异**无判别力** | ✅ **完全成立**（三处独立复核：夹具已准入 / `set_config` 仍被调用 / main spec 同场景同带「未准入」限定）⇒ **V22-2 回退为不勾** | **已修**：V22-2 → `[ ]`；SU「本次不勾 2 条」→ **3 条**并补其理由（判据文本未改）；§一 口径 22/24 → **21/24**；§二 该行等级 ⛔ + 理由；§五 拆出「未准入夹具 + 决定性变异」follow-up（⚠️ 与「夹具顺序依赖」**分开登记** —— 后者只解决顺序、不解决变异不红） |
| **SF-1** 假契约处置缺备选/取舍/载体三要素 + **无活载体** | ✅ 成立（本 ADR 2026-12-07 SU 的 SF-1 体例；suggestions 实测无登记行） | **已修**：SU 该条补「目标态（待定）+ 两条备选（宽契约+修剪枝 / 窄契约+收窄正文）+ 本轮不择一（属架构决策）+ **该义务当前无活载体 ⇒ 须 planner 新建 change 并在 suggestions 登记（SF-1 体例）**」 |
| **SF-2** 「归 F-14 全量修复载体」指向**不存在且同名撞车**的载体（台账 `:158` 的 F-14 = `cpptlm-eventqueue-tickevent-ownership` = `ADR-X.23` F-14） | ✅ 成立 | **已修**：SU 改为**具名载体** `cpptlm-module-group-instance-registry-fix` + 明写「**当前无活载体 ⇒ 须 planner 立项登记**」 |
| **SF-3** 等级表把「✅ = 含变异反证」套到无变异记录的 V22-2/5/6/18；V22-23 的「手工验证」口径两处不一致 | ✅ 成立 | **已修**：等级表拆**四档**（✅ 专测+变异反证 / ✅ 专测（断言自证）/ ◐ 读码或清单级 / ⛔ 未取证）；V22-5/6/18 标「断言自证」并写明理由 + ⛔ 未单独跑该变异；V22-23 统一为「手工验证**未留存记录**」 |
| **SF-4** `:214` 的「前瞻判据（不可执行）」与本轮勾选并存冲突；`:12` 的 AC 映射未回填 | ✅ 成立 | **已修**：`:214` 改为「**前瞻属性解除**（前置已落地）+ V22-2 取证仍未闭合」；`:12` 补本轮 AC 映射（并明示「以审稿报告 §2 为准」） |
| **SF-5** main spec 的误引指针仍在系统契约 | ✅ 成立（且与 SF-1/SF-2 叠加：delta 无载体） | **已修**：SU 指针更正段补「同批 delta 一并修正」+ 并入「无活载体 ⇒ 须 planner 立项」的登记义务 |
| **NIT-1** main spec `:65`（`tlm-unit-connection-layering`）含 **V22-10 的契约** ⇒ V22-10 未取证 ⇒ 该 SHALL 无证据支撑 | ✅ 成立 | **已修**：SU 残留登记新增该条（性质 = 「未取证」，异于 V22-21 的「强于实现」）⇒ 与 V22-10 取证 change 同批闭合 |
| **NIT-2** 前序 json-assembly 验收报告 AC-5 声称的「不依赖 init」专测在 `test/` 零命中 | ✅ 成立（**前序报告过 claim**，非本轮引入） | **已修**：§二 V22-8 行按「读码级」计 + 记录前序过 claim（⛔ 不改前序归档件） |
| **NIT-3** AC-2 waiver 的「逐项 issue 集合相等」需**可归档的基线快照文件** | ✅ 成立 | **已修**：SU AC-2 条补「须附**可归档的基线快照文件**」 |
| **NIT-4** critic 结论占位符保留（审查者只读、由 architect 誊写） | — | **已按此体例誊写**（本节即誊写结果） |

**critic 焦点三问的答复（architect 已采纳）**：① 20 条勾选中 **19 条可接受**、**V22-2 不可接受** ⇒ 已回退；② 「不勾 V22-10 / V22-21」**结论成立、不严不松**，但**表述须分层**（V22-10 = 取证缺口 / V22-21 = 契约语义缺口 + 实现缺口）⇒ 已在 SU 三分；③ 「已知假契约暂留系统契约 + ADR 保持 Proposed」**有条件可接受** ⇒ 已补「落序守卫 + 责任划分 + 无活载体登记义务」。

### 4.2 轮 2（2026-12-11 · 只验轮 1 BLOCKER 闭合 · `APPROVE_WITH_CONDITIONS` · `mergeable: yes` · `scope_exceeded: false` · **0 BLOCKER**）

**B1 已闭合**（critic 独立复核，非引用 architect 结论）：

| 环节 | critic 的独立复核 | 结论 |
|---|---|---|
| 事实① 夹具已准入 | `test/test_tlm_unit_json_assembly.cc:795` `register_param_admitted("ParamLeafUnit")` 在 AC-1 之前执行，而 `cfg_with`(:812) / `cfg_without`(:817) **同为 `ParamLeafUnit`** ⇒ 两份拓扑都准入 | 成立 ⇒ 判据要求的「未准入」拓扑从未被装配 |
| 事实② `set_config` 仍被调 | `module_factory.cc:514-517` `kEmptyParams` → `cfg_src`（已准入类型）⇒ `:527` `set_config` 仍调用 ⇒ 端口注册移入 `set_config` 时两份拓扑**都注册** ⇒ ⭐ 变异不红 | 成立 |
| 事实③ 契约侧同源 | `openspec/specs/tlm-unit-assembly-surface/spec.md:18`「无 `params`（**未准入**）」 | 成立 |
| 回退真伪 | `git blame -L 217` ⇒ V22-2 行归属 `f92cd1ea`（**未进 diff**），`git diff -U0` 中该行**不出现** ⇒ 与 HEAD **逐字一致**、`[ ]`、无证据指针 | 回退彻底（**非附注豁免**） |
| 口径分层 | SU `:339-342` 三条不勾按性质分层；§二 `:88` V22-2 = ⛔ + 三处复核；§五 `:174-175` 拆成两条独立 follow-up | 一致 |
| 计数自洽 | Verification 24 条 → 21 `[x]` / 3 `[ ]`（V22-2 / V22-10 / V22-21）；SU「本次勾选 19 条」清单实为 19 项 + 既有 V22-19/V22-19b = 21 ⇒ 与 §一「21/24」、§二 24 行、§五 16 项**全部对齐** | 一致 |
| SF-1 / SF-2 / SF-5 义务具名 | SF-1（目标态 + 两条备选 + 不择一 + 「无活载体 ⇒ planner 新建 change 并在 suggestions 登记」）；SF-2（具名载体 `cpptlm-module-group-instance-registry-fix`）；SF-5（main spec `:196` 指针仍误引，已并入同批 delta 修正义务） | 均已具名且可执行 |

**轮 2 的 SHOULD_FIX 1 条（已修）**：SU 与本报告把「候选集 = 装配树内**全部实例名**」当作 **main spec 场景正文**引用 ⇒ 该措辞实为**归档 change 的 `design.md:80`** ⇒ planner 按 SU 检索 main spec 会 **0 命中** ⇒ 可能判定「假契约不存在」而丢弃 follow-up；且两条备选 (a)(b) 正是以该错引措辞为编辑目标。
⇒ **已改**：SU 与本报告改引 **`:181`（requirement 正文）+ `:195` / `:196`（scenario）** 三句原文，并补「**合并后文本的「候选集」范围介于「装配树内全集」与「实现实际收集到的」之间 ⇒ 正是下一轮 architect SU 须择一的点**」；备选 (a)(b) 的措辞改为「**requirement 正文 `:181` 的候选集口径**」。⇒ **假契约结论本身成立**（critic 复核：`[x]` + `[y]` 蕴含「装配树内同名 ⇒ SHALL 登记为歧义」，而实现重名分支 `continue` ⇒ 子树不参与收集）⇒ 本条只改**引用与措辞**，不改结论、不改处置。

**轮 2 的 NITS 2 条（已修）**：
- **NIT-1 悬空指针**：`:12` 与 `:214` 两处写「见 `## Status Update` **2026-12-12** 条」，而该 SU 条实际标题为 **2026-12-11** ⇒ 已统一为 `2026-12-11`（含 `:12`「已回填（2026-12-12）」与 `:214`「前瞻属性解除（2026-12-12）」两处日期标签）。
- **NIT-2 C2 误指**：`:214` 括注把「X.21 的 D2 change」指向 C2；X.21 的 D2 change 实为 `cpptlm-tlm-unit-subtopology`（产物 `include/core/tlm_unit_packet_port.hh`，commit `f92cd1ea`），C2 = `cpptlm-tlm-unit-directional-cycle-detection`（方向维度载体）⇒ 括注已改为「其来源 change `cpptlm-tlm-unit-subtopology` 已归档（2026-12-05）」。⚠️ 「前置已落地」的结论本身正确（头文件在册）⇒ 仅括注误指。

**critic 的工具权限自报**（如实记录）：轮 2 的 `shell` 的 `sed` / 管道 `grep` 被拒（`Permission denied`）⇒ 改用 `read` / `grep` 完成全部核验，**未改写命令绕过**；`git status/log/diff/blame/show` 可用。

**轮 2 未实跑构建/测试**（只读审查）⇒ §二 表中的「专测绿 / 变异判红 / 单跑红」沿用 architect 侧证据（`.rddf/reviews/ADR-X.22-V22-evidence-audit.md` + worktree 二进制），**未经 critic 复核**。

## 五、残留与交办（⛔ 本回合不修）

> **本表是 architect 交给 planner / builder 的清单**（`openspec/specs/**` 与 `.rddf/improvements/**` 均**不在 architect 写集** ⇒ 一律交办，不自改）。

| # | 残留 | 性质 | 归属 / 交办对象 |
|:--:|---|---|---|
| 1 | **main spec 假契约**：`:181` + `:195`/`:196` 合起来蕴含「装配树内同名实例（含同名模块子树内）SHALL 被登记为歧义」⇒ 强于实现（同名模块 ⇒ 子树不递归）⇒ 须 delta 收窄（**或**按「宽契约 + 修剪枝」改实现） | 契约文本 + 实现 | **planner**（新建 change + 登记）→ **builder**（delta + 实现） |
| 2 | **F-14 指针误引**（main spec 内那处）：应指 `ADR-X.22` F-14，非 `ADR-X.23` F-14（后者 = EventQueue/TickEvent 泄漏，且台账 `:158` 同名撞车） | 契约文本 | **builder / planner**（同批 delta） |
| 3 | **V22-10 取证**：真 same-link（L3 inline + L2 exposed 双写）拓扑 × **两平面各覆盖** × 对**实际承重守卫**变异 | 取证缺口 | **planner**（新建 change）→ **builder**（测试） |
| 4 | **V22-21 候选集**：先由 SU 定义**目标态 + 排除项**（并如实记「当前未满足」）⇒ 再修剪枝缺口 + 补 `exclude` 顺序用例 | 契约语义 + 实现 | **architect**（下一轮 SU，须在 delta 之前）→ **builder** |
| 5 | **V22-2 未准入夹具 + 决定性变异**：现专测把两份拓扑**都准入** ⇒ 判据的「未准入」场景从未被装配 ⇒ ⭐ 变异不红 | 取证缺口 | **builder**（新增未准入夹具 + 变异必红） |
| 6 | **V22-2 夹具顺序依赖**（不调 `ensure_registered()` ⇒ 单跑红）—— ⚠️ **与第 5 项分开**：本项只解决夹具顺序 | 测试质量 | **builder**（一行修复） |
| 7 | **V22-23 决定性变异无专测**（去 `set_host`；审计记「手工验证」但**未留存记录**） | 取证缺口 | **builder**（补专测载体或补留存记录） |
| 8 | **NIT-1 · main spec `:65`** 含 **V22-10 的契约**（「同一条 link SHALL NOT 同时出现在 L3 与 L2+外层」）⇒ V22-10 未取证 ⇒ 该 SHALL 无证据支撑 | 未取证 | **builder / planner**（与第 3 项同批闭合或显式标注未取证） |
| 9 | **`group:` 命中顺序（`exclude` 前）无判别力载体**：现有 `[naming]` 用例均不带 `exclude` | 取证缺口 | **builder**（补用例） |
| 10 | **AC-2 waiver**：post-hoc amendment 授权 + 归档前后**逐项** issue 集合 diff + **可归档的基线快照文件** | 判据 | **planner / AC owner** |
| 11 | **具名载体立项**：`cpptlm-module-group-instance-registry-fix`（承接组表覆盖风险 + 剪枝缺口 + R7 残余）—— ⚠️ **当前无活载体** ⇒ 依 SF-1 体例**静默失效**风险 | 载体 | **planner**（立项 + 在 `.rddf/improvement-suggestions.md` 登记） |
| 12 | **全仓 58 项 WARNING 治理债**（46 Purpose 占位 + 72 Requirement 过长；0 error）⇒ 「全仓 `--specs --strict` = valid」不可满足 | 仓级 | **planner**（建议优先把本 spec 自身 Purpose 改真 ⇒ 本 spec strict-valid） |
| 13 | **PPR-18 两桶报出**：实现首环后即 `return false` ⇒ 第二桶永不报出（`openspec/specs/tlm-unit-packet-plane/spec.md`）⇒ 落在 **X.21 的 capability** ⇒ 阻塞 **X.21**（不阻塞 X.22） | 实现 | **X.21 载体**（`cpptlm-tlm-unit-ppr18-two-bucket-cycle-report` 已起草） |
| 14 | **时序倒置表述**：V22-10 的「归档前置」表述须在 follow-up 的 improvement 文本中更正（实际先归档后裁定） | 文本 | **planner** |
| 15 | **落序守卫**：main spec 的收窄 delta **不得先于 architect 的候选集 SU** 落地 | 流程 | **architect（下一轮 SU）** + planner（立项时登记该前置） |
| 16 | **NIT-2 · 前序 json-assembly 验收报告 AC-5** 声称的「不依赖 init」专测在 `test/` 零命中（前序报告过 claim） | 记录 | **仅记录**（⛔ 不改前序归档件） |
