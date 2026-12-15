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

---

# 附：候选集口径裁定 SU 的审稿记录（2026-12-11 · architect）

> **用途**：`ADR-X.22` 的 **V22-21** 判据（「同一装配内跨层同名实例 ⇒ `group:` 跨壳错连 ⇒ 硬错误」）因**契约语义未定** + **实现缺口**而无法勾选 ⇒ 本记录承载该 SU 裁定的**推导与证据**（metis gap 分析 / oracle 对抗式审查 / critic 审稿 / 事实核对），ADR 正文只留**决策本体**。
> **本 SU 不勾 V22-21、不转 Accepted**（`ADR-X.22:355-359` 其余门槛原样保留）。

## 六、口径分解与事实核对（architect 自查）

### 6.1 三处措辞的逐字比对

| 口径 | 位置 | 措辞要点 | 状态 |
|---|---|---|---|
| **A** | `openspec/specs/tlm-unit-assembly-surface/spec.md:181/:195/:196` | 「装配树内某一实例名…；**候选集含模块实例名与对象实例名**」；「同一子树根下的同名兄弟 SHALL NOT 视为歧义」 | **活契约面**（与已归档 delta **逐字一致**） |
| **B** | `.rddf/improvements/cpptlm-tlm-unit-assembly-v22-closeout.md:79`（+ 归档 change `proposal.md:56`） | 「同名实例集合 = 装配树内**对象/叶**实例名（模块实例名仅作 root、不作候选）」 | **未进 main spec**：被 critic **S1 反转**（理由「与实现同真」）⇒ 属 improvement↔spec 的**描述漂移** |
| **C** | `ADR-X.22:344` | 「候选集应由**设计**定义（装配树内的**实例名全集**，同名模块**不阻断**其子树收集），而非由实现的『同名即剪枝』现状反推」 | ADR 的**目标态描述**（未择一） |

### 6.2 关键事实核对（architect 实测）

| # | 事实 | 证据 |
|---|---|---|
| F1 | main spec 与**已归档** delta **逐字一致** ⇒ A 是活契约面；B 从未进入契约面 | `diff` archive delta vs main spec ⇒ 0 差异 |
| F2 | **缺口精确表述**：同名**模块本身会被登记为歧义**，但 `continue` ⇒ **其子树不被递归** ⇒ 子树内实例名不入候选集 ⇒ A 的「装配树内某一实例名…」**强于实现** ⇒ 假契约 | `src/core/module_factory.cc:816-847` |
| F3 | 「与实现同真」是**循环论证**（ADR `:344` 明文反对「由实现现状反推契约」）⇒ 不能作为 K 选择的理由 | `ADR-X.22:344` |
| F4 | 「模块实例 vs 对象/叶实例」**不是稳定类型分类**：`TlmUnit` 继承 `SimModule`；测试里的 `LeafUnitProbe` / `ShellUnitProbe` **同为** `TlmUnit` ⇒ K2 无稳定判据 | `include/core/tlm_unit.hh` + `test/test_tlm_unit_json_assembly.cc:74-90` |
| F5 | **per-factory 范围是 ADR 既有裁定**（非本轮新造）：「每个 factory 使用**本次装配树**收集的歧义名，**不**以进程级全局注册表计数」 | `ADR-X.22:322` 操作口径① |
| F6 | **`host_` 句在 ADR 自身也不属 B-7**：`ADR-X.22:318` 的 `host_` 句在 **B-3 / V22-18** 段；**V22-21** 的操作语义段 `:321-325` **无**此句 ⇒ main spec 的 B-7 requirement 误置 | `ADR-X.22:318` vs `:321-325` |
| F7 | **实现对 `host_` 无门控** ⇒ 删除该句**不改行为**；⛔ 收窄为「仅 TlmUnit 宿主」会**撤销**非 TlmUnit 容器的既有防线（`CpuCluster : SimModule` 是真实形态） | `src/core/module_factory.cc:816-847`；`configs/example_simmodule_nested_2level.json` |
| F8 | **顶层正例确实在 `host_ == nullptr` 的 factory**：`run_factory` 建默认 `ModuleFactory` ⇒ `host_` 为 null ⇒ 与 main spec `:181` 的该句**直接矛盾** | `test/test_tlm_unit_json_assembly.cc:299-307` / `:611-629` |
| F9 | **harm 链未闭合**：`ModuleGroup::resolve()` 返回**字符串**、不取实例指针（字面成员原样加入；wildcard 只取名字）；Step 6 随后在**当前 factory 局部** `object_instances`/`module_instances` 查 ⇒ 「全局表按名覆盖 ⇒ 连到另一棵子树」**不能**由现有实现直接推出 | `include/utils/module_group.hh:97-121`；`src/core/module_factory.cc:1118-1179` |
| F10 | 既有正例只证明**专属 guard 触发**；其 `dst` 可能独立触发 **PPR-15** ⇒ 「修复前也红」⇒ 用例必须断言**专属消息**才具判别力 | `test/…:611-629`；`src/core/module_factory.cc:1168-1179` |
| F11 | **静态层新增报错面 = 0**：扫描 86 份 config ⇒ 跨子树同名 **0**；含 `group:` 引用的 7 份（`base`/`cpu_group`/`example_emitter_soc`/`soc_cluster_a`/`wildcard_patterns`/`dual_cluster_soc`/`soc_cluster`）引用名**均不跨子树同名** | architect 静态扫描（脚本见 §8） |
| F12 | **同层重名不是「后者覆盖前者」**：`module_instances[name] = new_module.get()`（`:458`）与 `object_instances[name] = std::move(new_module)`（`:459`）**不同步** ⇒ 旧 module 被析构而 `module_instances[name]` **无 erase** ⇒ 留下**悬垂 raw 指针** ⇒ 属**非法输入 / 独立校验缺口**（`validateConfig` `src/core/module_factory_validate.cc:200` **不查**名字唯一性） | `src/core/module_factory.cc:455-466` |
| F13 | `library_gpu_demo.json` **无 `group:` 且连接为空** ⇒ 不可作「group 零新增报错」的核心证据（可作崩溃 / 性能回归） | `configs/library_gpu_demo.json:100-103` |
| F14 | 顶层模块**同时**进 `module_instances` 与 `object_instances`（同一实例两张表）⇒ 顶层模块名**天然**进入候选集 ⇒ 与 SU 的「不区分动态类型」一致 | `src/core/module_factory.cc:458-459` |
| F15 | `ROOT(r)` 的 `r` 可为任意 `SimModule` 派生（**含** `TlmUnit` 派生，如 `TlmUnitPacketShell`）⇒ SU 的「直属 `SimModule`」表述已涵盖 | `src/core/module_factory.cc:452-459` |
| F16 | F-14 指针误引确认：`ADR-X.22` F-14 = `ModuleGroup` 全局 instance 表按名覆盖（**正确载体**）；`ADR-X.23` F-14 = EventQueue/TickEvent 泄漏 ⇒ main spec `:196` 误引 | `ADR-X.22:35` vs `ADR-X.23:40` |
| F17 | 具名载体 `cpptlm-module-group-instance-registry-fix` **尚未立项**（无草稿、无登记行）⇒ 按 SF-1 体例「义务无活载体 ⇒ 静默失效」，当前处于失效态 | `grep` 全仓 |

## 七、metis gap 分析（1 轮 · 2026-12-11 · 21 findings 全采纳）

> metis 产出为**材料**（无判定行）⇒ 逐条采纳记录于 §7.2；其**关键修正**见 §7.1。

### 7.1 metis 抓到的 3 处 architect 判断缺口（已修正）

| # | architect 原判断 | metis 修正 | 处置 |
|---|---|---|---|
| M1 | 「三口径互斥 ⇒ 择一」 | 实为 **K 轴（候选资格）× T 轴（遍历完整性）两维**：A/C 只在 K1 上一致；B 是 K2 且**对 T 轴无完整答案** ⇒ 「选 (a)」不等于「所有问题都定了」 | SU 改为 **K×T 显式决策**，回退形态命名 **K1+T0** |
| M2 | 「main spec 的 `host_` 句与顶层正例矛盾」 | 更强：**该句在 ADR 自身也不属 B-7**（属 B-3/V22-18）⇒ 是 main spec **偏离 ADR 操作语义**的第三处假契约 | SU 明确「**删除**（非收窄）」，并引 F6/F7 |
| M3 | 「harm 改写为『禁止 `group:` 使用歧义裸名』」 | 还需补 **harm witness 缺口**（现有正例只证 guard 触发）与 **同层重名≠覆盖语义**（F12） | SU 6.3 收窄 harm + witness 登记为**限期调查**；第四类排除项改按 F12 表述 |

### 7.2 metis findings 处置表（21 条）

| # | metis 结论摘要 | 处置 |
|---|---|---|
| 1 | 「本次装配」无 per-factory / 整棵定义 | **采纳** ⇒ SU 6.2 写死「当前 factory `F` 的本层 + 后代 internal factory 构成的有限所有权子树」 |
| 2 | 「来源：顶层 / 直属子树根」无操作定义 | **采纳** ⇒ SU 6.2 定义 `LOCAL(F)` / `ROOT(r)`（r = F 的直属 `SimModule`，其整棵子树共享同一 root） |
| 3 | 「同名实例」= 次数还是对象身份 | **采纳** ⇒ 6.2「歧义名 = 同一名字对应 ≥2 个不同来源；同来源多次不新增歧义」+ 第四类排除项（共享 / 环 = 非法输入） |
| 4 | 「排除名字 ≠ 剪掉子树」 | **采纳** ⇒ SU 6.1 T1「同名不阻断子树遍历」（T3 夹具据此设计） |
| 5 | `host_` 条款与顶层正例冲突 | **采纳** ⇒ SU 6.4 删除（并按 F7 拒绝「收窄为 TlmUnit 宿主」） |
| 6 | B 的状态「被丢弃」不准确（实为同 change 内被 S1 反转） | **采纳** ⇒ §6.1 改写为「被 critic S1 反转 ⇒ 未进 main spec」+ 交办 planner **末尾追加事后澄清块**（不改写历史） |
| 7 | 「零新增报错」判据口径不清（rc=0 / stderr / 硬错误） | **采纳** ⇒ T13 改为**前后 pass 集合差集** + T6 正控（歧义集扩大本身不报错） |
| 8 | 「`group:` 命中」= 字面成员还是 wildcard 展开后 | **采纳** ⇒ T8（wildcard 展开名同样检查，且隔离进程级注册表状态） |
| 9 | 「跨壳错连」缺 witness | **采纳** ⇒ SU 6.3 收窄 harm + witness 限期调查（不预设为必能构造） |
| 10 | 「R7 只关闭 group: 跨壳错连」中「跨壳」无定义 | **采纳** ⇒ SU 6.3 明确本条只保证**当前 factory 装配子树内**；跨 factory / 跨装配 ⇒ F-14 |
| 11-21 | （AI slop 风险 / 缺失验收标准 / 边界情况 / 建议修改 的其余条目） | **采纳并落入 SU 6.4~6.8**（`exclude` 用例已存在不重复交办、`library_gpu_demo` 不作核心证据、同层重名单列、禁止「自动回落」、禁 visited、禁 slop 文本） |

> **验收矩阵的 16 条（T1~T16）经 oracle 修正后落为 SU 6.6 的 T1~T15**（T16「排除项表四列表格」并入 6.5 的五类表 + owner 映射）。

## 八、oracle 对抗式审查（2026-12-11 · 裁定层 · REJECT ⇒ 已按 12 条建议重写）

> **判定**：**REJECT**（方向**保留** K1+T1；要求修正 harm 表述 / 作用域表述 / 取消「自动回落」/ 集合语义改写 / 禁 visited / 排除项五类化 / 验收矩阵修正）。
> **审查域**：其他审查（非治理面）· 意图陈述已含「要解决的问题 + 范围边界」。

### 8.1 oracle 的 12 条建议 ⇒ 逐条处置

| # | oracle 建议 | 处置 |
|---|---|---|
| O1 | **harm 链未由实现支撑**：`ModuleGroup::resolve()` 返回字符串、不取指针；Step 6 在本 factory 局部表查 ⇒ 「跨壳错连」不能由现有实现推出；现有正例只证 guard 触发（`dst` 可能独立触发 PPR-15） | **采纳** ⇒ SU「裁决三」把收益收窄为「**禁止用 `group:` 引用多来源实例名（目标标识不确定）**」+ ⛔ 不声称错连已证 + **R7 仍部分闭合** + 缓解列读法以本条为准（同 `:329` 体例） |
| O2 | **K1 理由过强 / K2 无操作分类**（`TlmUnit` 继承 `SimModule`；`LeafUnitProbe`/`ShellUnitProbe` 同为 `TlmUnit`） | **采纳** ⇒ 改用「**单一符号命名空间**」理由（schema 未建立两个命名空间；歧义性先于端口/动态类型解析）+ ⛔ 不用「同一错连向量」+ K2 明文作废 |
| O3 | **per-factory 边界下「禁止歧义裸名」不自洽**（组表/实例表是进程级） | **采纳** ⇒ 保留局部边界（`:322` ① 已是 ADR 既有裁定）+ 显式写「本条只保证**当前 factory 装配子树内**；⛔ 不保证跨 factory / 跨装配 / 进程级 group 解析正确」+ 跨 factory 归 F-14 |
| O4 | **「裸名」前提不完整**（dotted 成员 `dup.pkt_out`；现实现按完整字符串比较） | **采纳** ⇒ SU「裁决二」判定点写「按**实例名部分**命中」+ T9 专测 + **delta 范围显式含该条**（critic SF5 追认） |
| O5 | **条件式落地把裁定权责交给回归结果** | **采纳** ⇒ **取消自动回落**：本条直接裁定 K1+T1；实测红 ⇒ 停止实现与 delta + **architect 追加新 SU**；回退形态命名 **K1+T0** |
| O6a | `host_` 句：删除 ✅ 但**不得收窄**（收窄会撤销非 TlmUnit 容器的既有防线） | **采纳** ⇒ SU「裁决四」= 删除，并按 F7 说明收窄的反效果 |
| O6b | **同层重名 ≠「后者覆盖前者」**（两表不同步 ⇒ 悬垂 raw 指针） | **采纳** ⇒ 第四类排除项改按 F12 表述；⛔ 不得写「visited 去重」合法化 |
| O6c | **`library_gpu_demo.json` 无判别力**（无 `group:` 且连接为空） | **采纳** ⇒ T13 改为**前后 pass 集合差集** + 明确该配置**不得**作核心证据 |
| O7 | **验收矩阵需补判别力而非加数量** | **采纳** ⇒ T1/T2 断言专属消息；T2 改三层；T3 的 `y` 只存在于「会被剪掉的那次」子树内；T8 覆盖 wildcard + 字面；T9 dotted；T10 perspective；T13 差集；T14 单跑 + 套件跑；新增 T15 退化读法 |
| O8 | **排除项表四类不够** | **采纳** ⇒ 扩为**五类**（规范拒绝 / 明确允许 / 合法但不保证 / 非法未定义 / 正交解析问题），并把「正交解析问题」**拆三行**（critic SF10 追认） |
| O9 | **SU 须显式处理既有工件冲突** | **采纳** ⇒ SU「裁决七」对齐 `:324` / `:348` / `:355-359`；「裁决八」把 closeout improvement 事后澄清块、③ 条件式范围改确定、main-spec F-14 正向断言、①/② 边界全部列入交办 |
| O10 | **禁止 slop 文本**（「相关实例」「自动窄契约」「零回归 ⇔ 错连证明」等） | **采纳** ⇒ 全部改写为可枚举判据（命令取完备性、专属消息断言、差集判据）；「零回归」⛔ 不再被用作错连证明 |

### 8.2 oracle 抓到的、本轮**新增**的事实更正

| # | 更正 | 影响 |
|---|---|---|
| N1 | **AC-1② 的通用平面承重守卫行号错误**（`:1250-1262` B-9 不承重；实际 `:2170-2174`） | 已写入 V22-10 回填行 + 交办 planner 回落 improvement 文本（见「九」） |
| N2 | **本轮新增的 `exclude` 用例标题/tag 写作 `V22-10`，实属 B-7 / V22-21 面** | 交办 builder 改 tag + **同批更正**已入库证据报告的计数与过滤口径（critic SF6 追认） |
| N3 | **`host_` 句在 ADR 自身也不属 B-7**（`:318` vs `:321-325`） | 第三处假契约 ⇒ SU「裁决四」删除 |

## 九、critic 审稿（arch 档 · 2026-12-11 · 轮 1）

### 9.1 结论

- **判定**：`APPROVE_WITH_CONDITIONS` · **mergeable: yes** · **scope_exceeded: false** · **0 BLOCKER**
- **审查对象**：本轮增量（候选集 SU 段 + V22-2 / V22-10 两行回填）· ⛔ 未重审 D1~D8 正文与既有 V22 判据文本。
- **critic 认定的 BLOCKER 四类逐项核对**：未与已签批 ADR 冲突（K1/T1 与 `:344` 同向；per-factory 与 `:322` ① 一致；`exclude` 前判定与 `:324` ② + main spec `:181` 一致；K2 走**取代流程**而非静默冲突）· 备选与取舍齐备（K1/K2 有理由、T1/T0 有命名与差分、回滚单列）· 无二义到无法实施（来源定义由 T13/T15 兜底）· 未把未决写成已决（三个未闭合点均有处置）。

### 9.2 SHOULD_FIX（10 条）逐条处置

| # | critic 意见 | 处置（已落盘） |
|---|---|---|
| SF1 | `ROOT(r)` 写「整棵子树」⇒ 含 `r` 自身 ⇒ 每个直属模块名恒为歧义（与 T13、perspective 自相矛盾） | **已改**：「`ROOT(r)` = **`r` 的后代实例（不含 `r` 自身）**；`r` 自身的实例名归 `LOCAL(F)`」+ ⚠️ 退化读法警示 + **T15** 专测 |
| SF2 | T12「半修版 ⇒ T1/T2/T3 全红」与 T1/T2 互斥（半修版下 T1 仍绿、T2 仍绿） | **已改**：T12 分列 ⇒ ① 全量恢复 `continue` ⇒ T1/T2/T3 全红；② 半修版 ⇒ **仅 T3 红**（T1/T2 只判全量剪枝）+ ⚠️ 半修版期望为**推演**，builder 以实测为准并回报 |
| SF3 | counterfactual witness 调查项**无承接方**（重演「义务无活载体 ⇒ 静默失效」） | **已补**：「裁决八」builder 行新增 witness 限期调查 + **记录位置**（新 change 的 `design.md` + handoff）+ 四选一如实记录 |
| SF4 | 与 ① AC-4 的「退回分支 B」触发条件**相斥** | **已补**：「裁决七」② 明写 ① AC-4 的触发条件**被本条覆盖** ⇒ 改为「停止实现 + 追加新 SU」；并入 planner 交办第 ⑦ 项 |
| SF5 | delta 范围清单**漏两条**已裁定语义 | **已补**：「裁决八」planner（delta 范围）行显式含 ① K1 精确化（全集 + 含模块实例名 + 同名不阻断子树收集）② 删除 `host_` 句 ③ F-14 指针正向替换 ④ **dotted 成员按实例名部分命中** |
| SF6 | T7 改 tag 与**本 commit 的 V22-10 回填证据**冲突（`[v22-10]` 3 例 10 assertions 口径失效） | **已改两处**：(a) V22-10 回填行**只引用两平面用例**（case 名级证据 + M1/M2b 变异），⛔ 不引用含 exclude 用例的整组计数 ⇒ 改 tag 不使回填失效；(b) T7 交办加「**同批更正**已入库证据报告中的用例计数与过滤口径」 |
| SF7 | V22-10 回填行未承接 `:340` 的**过期指针**（`:1250-1262` 读码级守卫） | **已改**：回填行加「⚠️ **指针更正**：`:340` 所记 `:1250-1262` 经实测**不承重**（关掉 B-9 后用例仍全绿）⇒ 实际承重 = `:2170-2174`，**以本行为准**」 |
| SF8 | 「R7 仍部分闭合」与 `:324` ③「本条只关闭 R7」未显式对齐（实施方会读到两条互斥陈述） | **已改**：「裁决三」写明「**`R7` 缓解列（`:193`）的读法以本条为准**（同 `:329` 体例）：本条关闭的是『**歧义引用**』面；『**跨壳错连**』面**未关闭且未证实**」 |
| SF9 | 缺**本决策自身**的回滚路径（delta 归档后不可单元 revert ⇒ 实现回滚后契约变宽） | **已补**：「裁决七」⑤ 回滚单元 = T1 实现 + delta **同批**；归档后不可单元 revert ⇒ 回滚路径 = **另立修正 change**（改窄正文 + 还原 `collect()`） |
| SF10 | 排除项 ⑤ 一行混装三类归属不同的形态 | **已改**：⑤ 拆成 **⑤a dotted**（归本条）/ **⑤b 未注册字面成员**（既有 Step 6 行为，不由本条规范）/ **⑤c 组名覆盖**（F-14 组表面）三行，各自给「进入候选集 / 是否硬错误 / 载体」 |

### 9.3 NITS（5 条）逐条处置

| # | nit | 处置 |
|---|---|---|
| N1 | 「裁决二」把共享所有权 / 包含环指向「第五类」 | **已改** ⇒ 指向**第四类**（非法 / 未定义输入） |
| N2 | 回填日期写「2026-12-12」（未来日期） | **已改** ⇒ 全部改为 **2026-12-11** |
| N3 | reviews 编号体例（既有中文数字 `一`~`五`） | **已改** ⇒ 本轮各节用「六」~「九」，SU 段内交叉引用亦改中文数字 |
| N4 | T13「现存全部含 `group:` 的配置」应可枚举 | **已改** ⇒ 写明命令口径 `grep -l '"group:' configs/*.json examples/**/*.json`（architect 实测 **7** 份） |
| N5 | T1~T16 与新 change 的 AC 会形成双份真源 | **已改** ⇒ T16 ⑥ 加「**change 的 AC 由本矩阵单向派生**，矩阵不随 change 漂移」 |

### 9.4 critic 的验证建议（4 条）⇒ 交办 / 本轮处置

| # | 建议 | 处置 |
|---|---|---|
| V1 | 实测 T12 两个变体的红绿（推演：全量恢复 ⇒ T1/T2/T3 红；半修版 ⇒ 仅 T3 红） | **交办 builder**（T12 + ⚠️ 推演标注 + 实测回报） |
| V2 | 验证来源定义的退化读法（顶层模块名被 `group:` 引用） | **已入矩阵 T15** |
| V3 | 复核 `[v22-10]` 3 例 10 assertions 的可复算来源（改 tag 时同步计数口径） | **已改**（SF6 的两处处置） |
| V4 | delta 落地后逐句核对 main spec `:181`/`:195`/`:196` 仍蕴含「装配树内全集」，且 `:160` 仍自带 `host_` 句 | **已入矩阵 T16 ②⑤** |

## 十、本轮交办登记（architect 登记 · 承接方见「裁决八」）

| # | 交办项 | 承接方 | 载体 / 落点 | 状态 |
|---|---|---|---|---|
| 1 | 去剪枝实现 + main-spec delta 的**新 change**（含 K1/T1 精确化、删除 `host_` 句、F-14 指针正向替换、dotted 实例名部分命中） | planner（立项）→ builder（实施） | 新 change（⛔ 不占用 ① ② 的既有 AC） | ⏳ 待立项 |
| 2 | ③ `v22-residual-governance` 的「条件式范围」改为**确定包含剪枝修复** | planner | `.rddf/improvements/cpptlm-tlm-unit-v22-residual-governance.md` | ⏳ 待改 |
| 3 | closeout improvement `:79` 的 K2 句 **末尾追加事后澄清块**（⛔ 不改写历史） | planner | `.rddf/improvements/cpptlm-tlm-unit-assembly-v22-closeout.md` | ⏳ 待追加 |
| 4 | 立项并登记 `cpptlm-module-group-instance-registry-fix`（F-14 全量范围） | planner | `.rddf/improvements/**` + `improvement-suggestions.md` | ⏳ 待立项（**当前无活载体 ⇒ SF-1 失效态**） |
| 5 | 回落 ② 的 AC-1② 行号更正（通用平面承重守卫 = `:2170-2174`） | planner | `.rddf/improvements/cpptlm-tlm-unit-v22-evidence-backfill.md` | ⏳ 待改 |
| 6 | 修正 `improvement-suggestions.md` 中 ② 的状态列（🟡 → ✅） | planner | `.rddf/improvement-suggestions.md` | ⏳ 待改 |
| 7 | 改写 ① AC-4 的触发条件为「停止实现 + 追加新 SU」 | planner | `.rddf/improvements/cpptlm-tlm-unit-b7-ambiguity-candidate-set.md` | ⏳ 待改 |
| 8 | T1~T15 判别用例 + T12 两个变异变体 | builder | 新 change | ⏳ 待实施 |
| 9 | `exclude` 用例标题/tag 由 `V22-10` 改到 B-7 / V22-21 面 + **同批更正**已入库证据报告的计数与过滤口径 | builder | `test/test_tlm_unit_json_assembly.cc` + `.rddf/reviews/cpptlm-tlm-unit-v22-evidence-backfill-{verify,handoff}.md` | ⏳ 待实施 |
| 10 | counterfactual witness 限期调查（四选一如实记录） | builder | 新 change 的 `design.md` + handoff | ⏳ 待调查 |
| 11 | V22-21 回填（待 1 + 8 完成） | architect | `docs/adr/ADR-X.22…` | ⏳ 阻塞中 |
| 12 | AC-2 waiver（`openspec validate --specs --strict` 字面不可满足） | **user**（书面授权） | ③ 的 AC-1 | ⏳ 待授权 |


---

## 十一、验收矩阵口径修正 SU（2026-12-12 · architect · 追加）

> **触发**：builder 实施 A（去剪枝实现 + delta）时实测发现 2026-12-11 SU「裁决六」的 **T3** 判别力**方向错位** ⇒ 本次**追加**修正验收矩阵口径与承载归属（⛔ **不改写** 2026-12-11 SU 条；冲突处以新条为准，同 `:329` 体例）。
> **产物**：`docs/adr/ADR-X.22-tlm-unit-assembly-surface-contract.md` 的 **2026-12-12 · 验收矩阵口径修正 SU** 条（6.1 T3 正控 + 加固 · 6.2 T12 期望表 · 6.3 判别力归属表 · 6.4 裁决五归属同步 · 6.5 交办）。

### 11.1 oracle 复核（裁定层 · REJECT ⇒ 7 条建议全吸收）

| # | oracle 建议 | 处置 |
|---|---|---|
| O1 | T3 正控须**加固**（补 `r.ok == true`；⛔ 不得靠省略断言放行）+ 与 T4 构成「仅来源关系不同」的**成对**夹具 | **采纳** ⇒ 6.1 写明 T4 **必触发 B-7 专属硬错误**（消息模板 `:1074`）/ T3 **必装配成功**（rc=0 + 无专属消息） |
| O2 | **⛔ 不得**据「探针未见 `m2`」判定 T2 无效（`owner_of` 是「名字→单一来源」map ⇒ 第二个同名 `m` 本就不产生新键；且**变体② 下 T1 绿 / T2 红恰是三层夹具应具备的差分**） | **采纳** ⇒ 6.5 明写该推理无效；T2 **保留** + 交办 builder 补**实际对象链结构断言**（通过则保留；失败须**换载体**） |
| O3 | T12 必须同步 ⇒ 改用三变体 × 四用例的期望表 | **采纳** ⇒ 6.2 表（① 全量剪枝 ⇒ T1/T2/T9 红、T3 绿 · ② 仅同来源剪枝 ⇒ **T2 红** · ③ 判定点回退 ⇒ 仅 T9 红） |
| O4 | 裁决五①**删 T3**（归②）；②补「同一来源重名即使被 `group:` 引用也不登记为歧义」+ 保留「⛔ 不保证不会错连」 | **采纳** ⇒ 6.4 两处同步 |
| O5 | 判别力归属表**单设**（⛔ 不伪装成新的 T17 行） | **采纳** ⇒ 6.3 单设 |
| O6 | **「只 oracle」路径不成立**（本次属既有验收决策的**实质修订** ⇒ 须 oracle → critic） | **采纳** ⇒ 已获 user 批准第 3 轮 critic ⇒ 11.2 |
| O7 | **delta 契约硬伤**：「只在一侧出现的实例名」却被要求登记为**跨来源**歧义 ⇒ 单一来源按 K1 不可能歧义 | **采纳** ⇒ 登记为交办 builder（**⛔ 不得**默默通过） |

### 11.2 critic 第 3 轮（arch 档 · 增量复核 · APPROVE_WITH_CONDITIONS · mergeable yes · scope_exceeded false · **0 BLOCKER**）

> ⚠️ **critic 独立复核了核心断言**（非转述 builder 实测）：按 `src/core/module_factory.cc:830-837` 逐路径复算 ⇒ 剪枝发生在「名字已登记」分支 ⇒ 被剪的是「第二个遇到」的那一侧（取决于无序遍历顺序）⇒ 原 T3 不可控；并**独立推出更强结论**：**同 root 同名兄弟的剪枝在 B-7 硬错误通道上不可观测** ⇒ 任何同 root 夹具都无法成为稳定判别载体 ⇒ **T3 降级不损失任何变异覆盖**。

| # | critic 意见（SHOULD_FIX / NITS） | 处置 |
|---|---|---|
| SF1 | 6.1 末条「红/绿」与 6.2 表的「红/绿」**同词异义**（此处红 = 硬错误触发，表内红 = 用例失败）⇒ 实施方会误解 T4 的期望 | **已改** ⇒ 显式措辞「T4 **必触发 B-7 专属硬错误**（消息模板 `:1074` / `:1097`）/ T3 **必装配成功**（rc=0 且 stderr 无该专属消息）」 |
| SF2 | 6.3 表 T2 行写死 `✅ 变异反证` 与 6.5「结构断言待补」**口径不齐** ⇒ 把未闭合点写成已闭合 | **已改** ⇒ 「✅（红绿**已实测**；**结构断言待补** ⇒ 若失败须**换载体**，⛔ 不得以「T1 足够」抹掉 T 轴）」 |
| SF3 | **被拒方案未落纸**（把 T3 重设计为同 root 判别载体）⇒ 后续会重新推导一遍 | **已补** ⇒ 6.1 落纸被拒方案与拒绝理由（引 critic 独立推出：**该形态的剪枝在硬错误通道上不可观测 ⇒ 不存在确定性判别夹具 ⇒ 降级不损失覆盖**） |
| SF4 | 6.3 表 T13 行「✅ 差集为空」像**已达成**（T13 差集尚未跑）⇒ 与「V22-21 未勾」并存会误读 | **已改** ⇒ 「⏳ **待跑**（零回归差集；⚠️ 截至本条尚未执行 ⇒ ⛔ 不得读作已取证）」 |
| NIT1 | 未点出 T3 降级的**净收益**（新 T3 覆盖 main spec `:196` 这条**此前无载体**的条款 ⇒ 覆盖面净增不减） | **已补** ⇒ 6.3 表前显式说明 |
| NIT2 | 新 T3 夹具的连接**不会实际绑定**（成员 `m` 是嵌套实例 ⇒ 走 `:1271-1272` 的 `DPRINTF` 非硬错误）⇒ 且 dst 端**不得**命中 TlmUnit（否则 PPR-15 先硬错误 ⇒ `r.ok == true` 永不可满足） | **已补** ⇒ 6.1 两条实施约束（⛔ 不要求连接实际绑定；触发 PPR-15 ⇒ **改 dst 端点**，⛔ 不得删 `r.ok` 断言） |
| NIT3 | 6.2 表「承载的缺口」格并列 T1 与 T9 ⇒ 与 6.3 的「缺口↔载体」一对一映射不一致 | **已改** ⇒ 拆为「T1 ⇒ 不同 root 全量剪枝 · T9 ⇒ 判定点按实例名部分」 |

### 11.3 本次修正的边界与未闭合项

- ⛔ 未动 K1 / T1 / harm / 排除项其余四类 / V22 判据文本 / Status；⛔ **未勾** V22-21；⛔ **未转** Accepted。
- ⏳ **未闭合**（交办 builder）：T2 实际对象链结构断言 · T3 的 `r.ok == true` + 与 T4 的成对夹具 · **delta 的单来源硬伤修正** · 三类变异重跑并绑定 case 名 · 其余 T 条目（T4/T5/T6/T7/T8/T10/T11/T14/T15）· **T13 零回归差集** · **witness 四选一**。
- ⏳ **交办 planner**：同步 proposal 的 AC-2 / AC-3 / AC-5 与本表的载体归属。
- ⛔ **交办 architect（后续）**：T7 的 `exclude` 用例改 tag ⇒ **同批更正**已入库证据报告（`.rddf/reviews/cpptlm-tlm-unit-v22-evidence-backfill-{verify,handoff}.md`）的用例计数与过滤口径。
- ⚠️ **前次 critic 的 SF2**（「半修版下 T2 仍绿」的推演）**同步作废** ⇒ 以 6.2 的实测期望表为准。

---

## 十二、V22-21 回填附录（2026-12-13 · architect）

> **范围**：本附录只覆盖 **V22-21 回填 + 措辞落差对齐 + 两份已入库证据报告的计数口径更正**这一批改动（ADR 的 `## Status Update` 2026-12-13 条 + 两份报告的更正块/内联标注）。⛔ 不含 D1~D8 正文改动 · ⛔ 不含 V22 判据文本改动（`:237` 仅**勾选** + 追加回填标注）· ⛔ 不含 `Status` 转换（仍 **Proposed**）。

### 12.1 结论

| 项 | 结果 |
|---|---|
| oracle | **REJECT**（第 1 轮）⇒ 修文后**无需重跑任何测试取证**即可落盘 |
| critic | **APPROVE_WITH_CONDITIONS** · `mergeable: yes` · `scope_exceeded: true` · **0 BLOCKER** |
| 落盘后自检 | 勾选 **24/24** · 未勾 **0** · `Status` 仍 Proposed · `ADR-X.23.*F-14` 0 命中 |

### 12.2 oracle 第 1 轮（REJECT）· finding 处置

| # | finding（oracle 原文要点） | 处置 | 闭合证据 |
|---|---|---|---|
| 1 | **MUST_FIX-1** —— 草案写「剩余门槛 = ③ 的 AC-2 waiver（user 书面授权）」**前提已过期**：waiver 已由 user 2026-12-11 授权 planner 代签并落 `.rddf/improvement-approved.md`、③ 的 AC-1 已 `[x]`；但该记录**明文**「⛔ 不构成转 Accepted 的授权」⇒ 剩余门槛 = 具名载体**实现** + waiver 之外的用户裁决；且 `:309` / `:359` / `improvement-approved.md` 对「具名载体**立项** vs **实现**」口径漂移 | ✅ **已修**：SU 的「⛔ 本条不做」条改写为「waiver 已授权代签并闭合 · 但明文不授权 Accepted ⇒ 剩余门槛 = 具名载体的实现/残余闭合 + 本 waiver 之外的用户裁决」，并列全 ③ 的未闭合 AC（AC-2 ◐ / AC-5 ❌ / AC-7 ◐ / AC-9 ❌）；口径漂移**单列为交办项**（architect 不代为择一） | ADR `## Status Update` 2026-12-13 条「门槛口径漂移」+「⛔ 本条不做」两条 |
| 2 | **MUST_FIX-2** —— `.rddf/reviews/ADR-X.22.md`「附录」指针**悬空**（文件止于 §十一）；归档目录 `openspec/changes/archive/2026-12-13-…/design.md` 按 `.gitignore:64` **不入库** ⇒ fresh clone 断链 | ✅ **已修**：**本附录**（§十二）随同批落盘 ⇒ `:237` 的指针不再悬空；归档路径改标「按 `.gitignore:64` 不入库 · 引用仅限本地」，主证据锚定 commit `9ffebe61` / `83ee516a` + 两份**已入库**报告 | 本文件 §十二 + ADR SU「关联」条 |
| 3 | **SHOULD_FIX-3** —— `:237` 缺限定；勾选须锚定 SU 读法 | ✅ **已修**：`:237` 追加「操作语义以 2026-12-10 SU（`:323`/`:329`）+ 2026-12-11 SU（`:376-380`）+ 2026-12-12 SU 为准，⛔ 非按本条字面全称读法」+「◐ 限定：R7 **部分闭合** —— 本条关闭的是『歧义引用』面；『跨壳错连』面**未关闭且未证实**」 | `:237` |
| 4 | **SHOULD_FIX-4** —— T13 措辞「259 例 + 新增 4 例」易被误读；复测点漏 `:196` | ✅ **已修**：改为「**前 255 例 / 后 259 例全绿** · 回归差集 = 0 · 新增集 = 4 例」；复测义务补「**`:181` 与 `:196` 须一并复核**」 | ADR SU 证据③ + 「后续复测义务」条 |
| 5 | **Q2** —— 措辞对齐理由①过宽（同批 delta **新增**了 K1+T1 / dotted / wildcard 语义 ⇒「可执行内容未变」不成立） | ✅ **已修**：收窄为「**就该括注所在的规范句**而言，可执行义务未变（dotted / wildcard / 不剪枝属同批 delta 的正向增强）」；并补「若保留该复述括注为独立全称 SHALL，反而与 `:196` 字面冲突 ⇒ 移除消除的是潜在矛盾，而非撤销义务」 | ADR SU「措辞落差对齐」条 |
| 6 | **Q3** —— 四者组合的自洽性需显式锚定 SU 优先级与 `:196` 复测点 | ✅ **已修**：SU「读法声明」条显式援引 `:329`（「字面全称 SHALL 仅作条目编号锚」）+ `:378`（裁决三已「⛔ 不再声称移除 guard 会产生跨壳错连」）+ `:379`（R7 部分闭合） | ADR SU「读法声明」+ 证据④ + 限定条 |
| 7 | （可选）`:12` 旧行不改，只在 SU 写「已 supersede」 | ✅ **已采纳**（并扩至 `:214` / `:5` / `:359` 三处同类滞后） | ADR SU「📌 元数据滞后」条 |

### 12.3 critic 第 1 轮（APPROVE_WITH_CONDITIONS · 0 BLOCKER）· finding 处置

| # | finding（critic 原文要点） | 处置 | 闭合证据 |
|---|---|---|---|
| 1 | **SHOULD_FIX** —— `:237` 的 §十二 指针**仍悬空**（本 diff 不含该文件）⇒ 合并态断链 | ✅ **已修**：本附录随同批落盘（同一提交）⇒ 指针有效 | 本文件 §十二 |
| 2 | **SHOULD_FIX** —— `:214` 仍写「V22-2 的取证仍未闭合」⇒ 同文档两种陈述（2026-12-11 引入 · `scope_exceeded`） | ✅ **已修**（不改旧行，只在 SU 写 supersede） | ADR SU「📌 元数据滞后」条 |
| 3 | **SHOULD_FIX** —— b7 机读判决 `partial_acs: ["AC-7"]` 未随本次更正同步 | ✅ **已处置（交办）**：AC-7 partial 的**实质**已闭合（计数已改 2 例）；机读缓存属 **verifier 写集** ⇒ ⛔ architect 不代改 ⇒ 交办 verifier 更新 | ADR SU「📌 b7 验收的 AC-7 partial」条 |
| 4 | **SHOULD_FIX** —— 配置面计数口径未对齐（P1 未闭合） | ✅ **已修**：SU 证据③补「『5 份』为当前可运行子集 · 枚举完备性口径（P1）未闭合 ⇒ 结论以 T13 全套差集为准」 | ADR SU 证据③ |
| 5 | **NIT** —— `:5` `## Status` 行「待立项」过期 | ✅ **已随 supersede 说明覆盖**（不改 `:5` 旧行） | ADR SU「📌 元数据滞后」条 |
| 6 | **NIT** —— 两份报告的更正块标「append-only」，但内联 3 处为原地改写 | ✅ **已修**：标签改为「**更正块 + 内联标注，原值保留于文首**」 | 两份报告文首块标题 |
| 7 | **NIT** —— b7 验收报告头的 `codebase_commit` 指针陈旧（报告写 `ff067d43…` · 缓存实为 `34d699b6…`） | ✅ **已修**（事实更正，判定结论不变） | b7 验收报告头 + §6 第 1 项（AC-7 闭合） |

### 12.4 §10 交办清单核销（本附录落盘 ⇒ 9 / 10 / 11 三项闭合）

| # | 原交办 | 状态 |
|---|---|---|
| 9 | `exclude` 用例标题/tag 由 `V22-10` 改到 B-7 / V22-21 面 + **同批更正**已入库证据报告的计数与过滤口径 | ✅ **已闭合**（2026-12-13）：用例归位（tag `[b7-ambiguity]` · `B7 T7` · `test/test_tlm_unit_json_assembly.cc:1641`）· 两份报告的计数口径更正已落（`[v22-10]` 2 例 / 8 assertions · 联合过滤 4 例 / 19 assertions）· §4 的「语义待裁定」由 2026-12-11 SU「裁决二」闭合（= **期望**） |
| 10 | counterfactual witness 限期调查（四选一如实记录） | ✅ **已闭合**（2026-12-13）：四选一 = **`no-op`**（跨壳形态：连接被**静默丢弃** · stderr 全空）· 子形态 W3 = 错误绑定 / W4 = PPR-15 ⇒ 与 2026-12-11 SU「裁决三」（`:378`）**一致** ⇒ 记入 ADR SU 证据④ + 限定条 |
| 11 | V22-21 回填（待 1 + 8 完成） | ✅ **已闭合**（2026-12-13）：`:237` 勾选 + 24/24；⛔ `Status` 仍 Proposed（剩余门槛见 SU「⛔ 本条不做」条） |

### 12.5 落盘后自检（architect 自跑）

- `grep -c '^- \[x\]' docs/adr/ADR-X.22-tlm-unit-assembly-surface-contract.md` ⇒ **24** · `grep -c '^- \[ \]'` ⇒ **0**
- `grep -n "ADR-X.23.*F-14" openspec/specs/tlm-unit-assembly-surface/spec.md` ⇒ **0 命中**
- `grep -n "跨壳错连" openspec/specs/tlm-unit-assembly-surface/spec.md` ⇒ 仅 `:196` 一处（「未被关闭 ⇒ F-14」正向表述）⇒ 旧括注确已移除且残余风险未被删除
- `git diff --numstat` ⇒ 两份报告 = 纯新增 + 4 处内联标注；ADR = 判据行 1 处替换 + Status Update 追加
- 计数三方一致：`[v22-10]` = 2 例（test 文件 tag 仅 2 处）· `[b7-ambiguity]` = 12 例 · B7 T7 用例名与 `test/test_tlm_unit_json_assembly.cc:1641` 逐字一致

---

## 十三、2026-12-15 V22-20 路径集 5→4 SU 审稿（architect · oracle → critic）

> 对应 ADR 追加条：`docs/adr/ADR-X.22-tlm-unit-assembly-surface-contract.md` 2026-12-15 SU；同日联动 `docs/adr/ADR-X.24-module-group-assembly-scope.md` 2026-12-15 SU。

### 13.1 意图与范围
- 意图：`cpptlm-tlm-unit-d7-unfreeze-pcie-endpoint-ip` AC-6 前置① —— 修正 V22-20 冻结头路径集 5→4（移除 `include/tlm/pcie/pcie_endpoint_ip.hh`），对齐 `ADR-DGPU-08` §2.4 4 头 + `cep-core-contracts:165`。
- 范围：只 append SU；不改 D1~D8 / 判据正文 / Status / 其他 SU；不放开其余 4 头；不改 `simulate_instantiate` 签名。

### 13.2 oracle 第 1 轮（REJECT）与窄复审（APPROVE）
- **第 1 轮 REJECT**：草案只 supersede「路径集」未 supersede「两组零 diff / IC5 组合法约束」；遗漏 main spec `tlm-unit-frozen-surface:169` 与 `ADR-X.24:99-100/:151` 绑定面；锚点 `cep-core-contracts:163→165`、`ADR-DGPU-08:116` 笔误未校正；D5 `:110` / E `:156` 失效理由未登记；`ADR-DGPU-15:23` 指针未登记。
- **处置**：SU 增补 precedence 句、main spec / ADR-X.24 / json-assembly AC-12 交办、失效理由登记与跨 ADR 指针；同批起草 ADR-X.24 同口径 SU。
- **窄复审 APPROVE**：6 项 must-fix 逐项闭合，无未闭合项。

### 13.3 critic（arch 档 · APPROVE_WITH_CONDITIONS · 0 BLOCKER · mergeable yes · scope_exceeded false）
| # | critic finding | 处置 |
|---|---|---|
| S1 | 「不属任何一组的冻结面」与 `ADR-X.20` F-13/D7 实况冲突：该头当前仍被 seam frozen 向量（`test_cep_module_factory_seam.cc:136`）+ A-13（`test_tlm_unit_kernel.cc:816`）机器锁着 | ✅ 改仓内措辞：契约上不属 §2.4 4 头冻结集；当前仍被两处守卫锁着（移除由 d7 AC-2/AC-3 承接）；补「不读作 IC5 判据面整体 = 4 头」限定 |
| S2 | 交办 1 未点名 d7 improvement `:29/:93/:117` 的「无需/无 spec delta」与 main spec `:169` 冲突 | ✅ 交办 1 增补：planner 校正 d7 improvement 并列为第三前置（delta 落盘前不得改该头）；`:163→:165` 锚点校正 |
| S3 | 交办漏其他「5 路径」载体（obj Entry #579 ⑤ / 归档 proposal :81） | ✅ 增补交办 4（历史散文按本条 precedence 读、归档件不改） |
| N1/N2 | 失效注释面 `pcie_endpoint_ip.cc:187/:620`、`module-param-baseline.md:119`、obj `:26016/:26610`；ADR-X.24 超集逻辑 | ✅ SU 增补指针待同步 + d7 AC-8 补两处；ADR-X.24 SU 补「5 路径超集 ⇒ 子集仍成立」 |

### 13.4 落盘自检
- `git diff --numstat -- docs/adr/ADR-X.22-tlm-unit-assembly-surface-contract.md docs/adr/ADR-X.24-module-group-assembly-scope.md` ⇒ 仅追加（`+12/-0` · `+6/-0`），无已有行删除/改写（append-only）。
- 裁定四路径均真实存在（`include/abi/cpptlm_emulator.h` / `include/tlm/gpu/pcie_endpoint_tlm.h` / `include/bundles/pcie_bundles_tlm.hh` / `include/tlm/gpu/pcie_display_device.hh`）。
- 审稿结论：**无 BLOCKER；mergeable=yes**。剩余 SHOULD_FIX 已全部并入 SU 文本。
