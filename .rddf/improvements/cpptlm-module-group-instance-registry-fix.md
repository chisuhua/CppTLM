---
name: cpptlm-module-group-instance-registry-fix
priority: P1
phase: phase-1
category: core-impl
type: bugfix
主题: 通用基础架构 (事务/错误/复位/拓扑/metrics) v1.2 治理完成
依赖: [ADR-X.22, ADR-X.23, cpptlm-tlm-unit-b7-ambiguity-implementation]
来源: ADR-X.22 2026-12-11 候选集口径裁定 SU（裁决八第 ④ 项 · 具名载体立项登记）+ ③ `cpptlm-tlm-unit-v22-residual-governance` AC-4（条件式范围已解除）+ ADR-X.22:325（2026-12-10 SU「F-14 全量修复另立载体」）
生成时间: 2026-12-11
状态: "✅ 已实施（2026-12-14 planner 同步 · AC-1~AC-7 **实质内容**均已达成：实现由两个**已归档** change 承接 —— D3 = `cpptlm-module-group-unregister-delete-removal` · D1/D2/D4/D5 = `cpptlm-module-group-instance-registry-fix`（验收报告 `.rddf/reviews/cpptlm-module-group-instance-registry-fix-verify.md` · 13/13 AC pass · 判别用例 9 例 / 66 assertions · 4 处决定性变异必红）· 决策真源 `ADR-X.24`（Proposed · oracle 3 轮 0 BLOCKER）· ⛔ **未完全闭合**：G-1 交接包载体错配（待 builder/verifier 补建）· G-2 change AC 弱化差异（`V24-2b` 已闭合 / `V24-3` ① 未取证）· G-3 `ADR-X.22` 残余回填（✅ 已回填 2026-12-14 architect）· G-4 转 Accepted 待 user 裁决 · G-5 三项 critic backlog（✅ 已裁决 2026-12-14 architect：三项均维持 backlog、均不升为 D2/D4 修订；S1 的两个可选口径待 user 裁决）—— 详见「已知缺口与交办」段）"
roadmap_ref:
  project_id: 通用基础架构 (事务/错误/复位/拓扑/metrics) v1.2 治理完成
---

# cpptlm-module-group-instance-registry-fix

**主题**: 通用基础架构 (事务/错误/复位/拓扑/metrics) v1.2 治理完成

## 架构依据

- **`ADR-X.22` F-14**（`docs/adr/ADR-X.22-tlm-unit-assembly-surface-contract.md:35`）：「`ModuleGroup` 全局 instance 登记表：每层都 `registerInstance(name, obj)`（`[name]=obj` **覆盖**）；`unregisterInstance` 会 **`delete`**」⇒ **B-7 决策自身以 F-14 为根因**（`:144`）。
- **`ADR-X.22:325`**（2026-12-10 SU 操作口径③）：「本条只关闭 R7，⛔ 不关闭 F-14 的**跨装配残留 / 失败清理误摘 / 组表覆盖风险**（**F-14 全量修复另立载体**）」⇒ 本载体 = 那个「另立载体」。
- **本载体此前无活载体 ⇒ SF-1 失效态**：`cpptlm-module-group-instance-registry-fix` 只在 `cpptlm-tlm-unit-b7-ambiguity-candidate-set`（①）与 `cpptlm-tlm-unit-v22-residual-governance`（③）的 improvement 草稿中被**提及**，既无草稿也无 `.rddf/improvement-suggestions.md` 登记行 ⇒ 按 SF-1 体例「义务无活载体 ⇒ 静默失效」，该义务处于**失效态** ⇒ 本载体把它接回来。
- ⚠️ **指针更正**：`ADR-X.23` 的 F-14 是 `EventQueue` / `TickEvent` 泄漏（**另一条**），与本载体**无关** ⇒ main spec `:196` 的「归 `ADR-X.23` F-14」是**误引**，正确载体 = **`ADR-X.22` F-14 = 本载体**。

## 范围

- **In Scope**（F-14 的四类缺口，每类独立取证 + 独立判据）：
  1. **组表按名覆盖**：`ModuleGroup` 的**进程级** instance 表每层都 `registerInstance(name, obj)` ⇒ `[name]=obj` **覆盖** ⇒ 同名实例跨子树/跨装配**静默覆盖** ⇒ `group:` 解析走该表 ⇒ 可解析到**另一棵子树**的同名实例。
  2. **跨装配残留**：失败路径上 `instances = std::move(object_instances)` **从未执行**（`src/core/module_factory.cc:2330` 在早退点之后）⇒ `~ModuleFactory` 的逐名清名循环遍历**空表** ⇒ 失败 factory 的析构**不清任何名** ⇒ 上一装配的实例名**残留**在进程级表里 ⇒ 影响下一次装配的 `group:` 解析。
  3. **失败清理误摘**：`ModuleGroup::eraseInstance` **只摘表不 delete**；而 `unregisterInstance` 会 **`delete`** ⇒ 两条清理路径语义不一致 ⇒ 失败路径的「撤销注册」可能**误摘**他人注册的同名条目（或 delete 掉非己方对象）。
  4. **剪枝缺口**（`collect()` 遇同名即 `continue`）—— ⚠️ **其实现由 `cpptlm-tlm-unit-b7-ambiguity-implementation`（A）承接** ⇒ 本载体只承接其**登记面与残余闭合**（⛔ 不重复实现，⛔ 不重复写判别用例）。
- **Out Scope**：⛔ 不改 `ADR-X.22` / `ADR-X.23` 正文与判据文本（architect）· ⛔ 不做 AC-2 waiver（③）· ⛔ 不改 `group:` 的**歧义命中**语义（K1+T1 归 A）· ⛔ 不修 `EventQueue` / `TickEvent` 泄漏（`ADR-X.23` F-14，另立 backlog）· ⛔ 不处理同层重名 / 共享所有权 / 包含环（**独立**配置与所有权校验缺口，`validateConfig` 不查名字唯一性 ⇒ 另立缺口登记）· ⛔ 不引入任何「visited 去重」来合法化非法拓扑 · ⛔ 不改 requirement 标题 · ⛔ 不转 Accepted。

## Why

**F-14 是 B-7 决策的根因，而它的修复面一直挂在「另立载体」这句话上，从未有人接。**

- `ADR-X.22:144` 明确：B-7 之所以要「用点拦截」而非「依赖全局表」，根因就是 F-14 的**按名覆盖**。⇒ 只在**用点**加守卫（F-14 的下游）是治标。
- 三类残留（跨装配残留 / 失败清理误摘 / 组表覆盖）都会让「用点拦截」的判定依据本身**不可靠**：歧义集是 per-factory 收集的，而 `group:` 解析走的是**进程级**表 ⇒ 两者的作用域不一致 ⇒ 上层守卫再严，底层表仍可能把名字解析到**别的装配**的实例。
- 本载体是 `ADR-X.22` Accepted 门槛清单里的**具名载体**（`:359` ⑥）⇒ 没有它，「F-14 残余有 owner」这句话不成立 ⇒ SF-1 失效态持续。

## What Changes

1. **四类缺口的现状取证**（每类：现状行为 + 实证命令 + 判别用例设计）⇒ 交接包落 `.rddf/reviews/cpptlm-module-group-instance-registry-fix-handoff.md`。
2. **组表按名覆盖**的修复方案比选（作用域化分表 / owner 校验 / 结构化 key）⇒ 决策以 **ADR 形式**落（⛔ 实现归 builder）。
3. **跨装配残留 + 失败清理误摘**的清理路径统一（`eraseInstance` vs `unregisterInstance` 的 delete 语义、失败路径的逐名撤销、析构清名的空表盲区）。
4. **剪枝缺口的登记面闭合**：A 的实现落地后，本载体把「剪枝缺口」从残余清单移入已闭合，并保留**残余声明**（R7 部分闭合）。
5. **登记行 + 分工表**（A / ① / ③ / 本载体四方的职责不重复）。

## Acceptance

- [x] **AC-1（四类缺口的现状取证 · 逐类可复算）**：交接包给出 F-14 四类缺口各自的**实证命令 + 输出摘要**（组表按名覆盖的覆盖证据 · 失败路径的残留名证据 · 两条清理路径的 delete 语义差异证据 · 剪枝缺口的 T1/T3 证据引用 A）⇒ 每类至少 1 条工具证据。 （2026-12-14 planner 同步 · **内容达成**，载体为 `ADR-X.24` §Context「事实基础」表 F-1~F-7 + 逐条事实锚点行号（组表按名覆盖 = F-2 · 跨装配残留 = F-1/F-6 + `module_factory.cc` 早退点 · delete 语义差异 = F-3/F-4 · 剪枝缺口 = 引用 A）⇒ **判据字面要求的「交接包」载体未创建** ⇒ 本条按「实质内容达成 + 载体错配」勾选，载体错配另登记于下方「已知缺口与交办」§G-1）
- [x] **AC-2（修复方案的备选与取舍）**：组表按名覆盖的修复给出 **≥3 个备选**（含「作用域化分表」「owner 校验」「结构化 key」）+ 各自的**代价**与**失败模式** + 择一理由 ⇒ 决策落 **ADR**（⛔ 不得只在交接包里口头择一）。 （2026-12-14 planner 同步 · **达成**：`ADR-X.24` §选项对比 **5 行**（①采纳 · ②等价备选(存储布局) · ③否决 · ④部分采纳(拆 D3) · ⑤否决）+ 各行「结论 + 理由」+ §Decision D1~D5 + §Consequences（正面/负面/风险/回滚路径）⇒ ≥3 备选 + 代价 + 失败模式 + 择一理由 + 决策落 ADR 五项齐备）
- [x] **AC-3（清理路径统一的判别用例设计）**：给出「失败装配后 `group:` 不得解析到上一装配残留名」的判别用例设计（复用 A 的 harness 思路：失败 factory + 新 factory + 存活期取样）⇒ ⛔ 不得用「事后断言恒真」的口径（已被 `~ModuleFactory` 析构清名的行为证伪）。 （2026-12-14 planner 同步 · **达成且判别力已实测**：判别用例落 `test/test_module_group_assembly_scope.cc`（`V24-3` 失败早退无残留 / `V24-3c` 组定义同批撤销 / `V24-3d` 复合壳二次装配形态），**存活期取样**（`registeredInstanceNames()` / `groupNames()` / `resolveGroup()` 在**同一 factory 存活期内**读取）⇒ ⛔ 非「事后断言恒真」；**4 处决定性变异全部必红**并还原复绿（禁 `AssemblyScope` 回滚 / 禁入口 `eraseOwner` / 移除 `eraseGeneration` 组清循环 / B-7 来源粒度→owner 粒度）⇒ 证据见 `.rddf/reviews/cpptlm-module-group-instance-registry-fix-verify.md` §二）
- [x] **AC-4（剪枝缺口 · 不重复实现 + 残余闭合声明）**：交接包写明「剪枝缺口的**实现**由 `cpptlm-tlm-unit-b7-ambiguity-implementation`（A）承接；本载体只承接登记面与残余闭合」⇒ A 的 AC 与本载体 AC **不重复描述同一件事**；A 落地后本载体把该条从残余清单移入已闭合，并保留**残余声明**（R7 仍部分闭合）。 （2026-12-14 planner 同步 · **达成**：`A` = `cpptlm-tlm-unit-b7-ambiguity-implementation` 已落地归档（2026-12-13）⇒ 本载体**未重复实现**剪枝面；**残余声明保留**：`ADR-X.22:350`「R7 部分闭合」+ `:379`「R7 仍为部分闭合 · 本条关闭的是『歧义引用』面 ·『跨壳错连』面未关闭且未证实」+ `ADR-X.22:237` V22-21 回填的「◐ 限定：R7 部分闭合」⇒ ⛔ **未**写「R7 完全闭合」；「移入已闭合」的落点是 `ADR-X.22` 的残余登记（**architect** 写集）⇒ 交办见下方 §G-3）
- [x] **AC-5（决策的不可逆性声明）**：交接包写明「`ModuleGroup` 表结构若变更 ⇒ 跨仓契约面（`include/utils/module_group.hh` 的公开 API）变化 ⇒ 须走 ADR + 冻结面评审」⇒ ⛔ 不得在实现里静默改表结构。 （2026-12-14 planner 同步 · **达成**：`ModuleGroup` 表结构**确已变更**（新增 `AssemblyContext` + 按 `owner`/`generation` 分表 + `shared_ptr` 缓存）⇒ **未静默**：走 `ADR-X.24`（oracle 2 轮 + critic 2 轮 · 0 BLOCKER）+ **冻结面评审**（V24-7 两组 5 路径零 diff 实测 · `SimModule` 尺寸/签名不变）+ 判别用例（`[assembly-scope]` 9 例 / 66 assertions）⇒ 证据见 `.rddf/reviews/cpptlm-module-group-instance-registry-fix-verify.md` §二）
- [x] **AC-6（登记行 + 四方分工表 · 不重复写）**：本份在 `.rddf/improvement-suggestions.md` 有登记行；分工表写明「A = 候选集实现面 + delta + 判别用例 · ① = 契约语义决策包（AC-1 已由 architect SU 闭合）· ③ = 治理面（AC-2 waiver + 本载体登记）· **本载体 = F-14 组表覆盖 / 跨装配残留 / 失败清理误摘 + 残余闭合**」⇒ 各处**不重复写**同一职责。 （2026-12-14 planner 同步 · **达成**：登记行在 `.rddf/improvement-suggestions.md`；四方分工表见本文件「What Changes」第 5 项 + `ADR-X.22:427`（architect 侧分工表）⇒ 各处**不重复写**同一职责）
- [x] **AC-7（R7 残余的显式登记 · ⛔ 不得写「R7 完全闭合」）**：交接包保留「R7 仍为**部分闭合**；『跨壳错连』面未关闭且**未证实**」的限定；witness 四选一结论（由 A 的 AC-9 产出）如实引用；⛔ 不得因本载体修复了组表覆盖就把 R7 写成已闭合。 （2026-12-14 planner 同步 · **达成**：witness 四选一 **= `no-op`**（由本载体 change 复测 · 移除 B-7 守卫后 outer 视角装配成功 + stderr 全空 ⇒ 连接被静默丢弃）**如实引用**（`ADR-X.24` §Status Update 2026-12-13「witness 四选一如实记录」条 + `.rddf/reviews/cpptlm-module-group-instance-registry-fix-verify.md` §二 AC-10）⇒ 与 `ADR-X.22` 2026-12-13 SU 的 `no-op` 结论一致；**R7 仍部分闭合**的限定见 `ADR-X.22:350`/`:379`/`:237` ⇒ ⛔ **未**写成已闭合）

## 已知缺口与交办（2026-12-14 · planner 同步 · AC 状态同步的附注）

> 本段登记「AC 已勾选但**载体/口径**存在缺口」的事实 ⇒ ⛔ **不得**据此宣称本载体**全部**闭合。
> 判据来源 = `ADR-X.24` §Status Update 2026-12-13/2026-12-14 条 + `ADR-X.24` 审稿结论（oracle 3 轮：REJECT → REJECT → APPROVE · 0 BLOCKER）。

| # | 缺口 | 性质 | 归属 | 处置 |
|---|---|---|---|---|
| **G-1** | **交接包载体从未创建** → **✅ 已建（2026-12-14 builder · commit `93cd6fca`）** | **载体已补齐** | **builder**（已完成） | 载体 = `.rddf/reviews/cpptlm-module-group-instance-registry-fix-handoff.md`：**引用式汇聚**（交付索引 / AC→证据指针 / 判别用例现状 / 决定性变异实测 / V24 闭合边界 / 未闭合项承接人 / 复跑命令），⛔ 不复述 `ADR-X.24` 决策正文与验收证据 ⇒ AC-1/3/5/7 的**字面载体**现已存在；原「载体错配」判定消解 |
| **G-2** | **change AC 相对 V24 判据的弱化差异**：`V24-2b → AC-3` 的 AC 文本**缺「同一 `ROOT`」**限定（⇒ AC-3 pass 推不出 V24-2b 闭合）；`V24-3 → AC-4` 的 AC 文本**缺「Step 4.5 / 7a / 9 之一」**与三种复合壳形态（⇒ AC-4 pass 推不出 V24-3 闭合） | **判据弱化**（已由 architect 显式登记于 `ADR-X.24` `:12`） | **planner**（improvement / change AC 口径面） | ⛔ **不得**以 AC pass 反推 V24 闭合；`V24-2b` 已在 2026-12-14 由 builder 补夹具闭合（`B7 T3` 形状 + `group:` 引用 + owner 粒度变异必红实测）；`V24-3` ① 的失败点步骤与后两种复合壳（`TpcCluster` / `CepMeshInterconnect`）**仍未取证** |
| **G-3** | **残余清单「移入已闭合」的落点在 `ADR-X.22`**（architect 写集） | **跨角色回填** | **architect** | ✅ **已回填**（2026-12-14 architect · `ADR-X.22` §Status Update「G-3 回填」条 · commit `d09eabba`）：`:347` 的「F-14 载体具名」义务**已履行**（立项登记 + 两个已归档 change + `ADR-X.24` + 验收报告）⇒ F-14 三面已闭合；⛔ 旧行按 append-only **不改**（SU supersede 记录）⇒ **保留**「R7 部分闭合 · 跨壳错连面未关闭且未证实」限定（⛔ 不得写「R7 完全闭合」） |
| **G-4** | **`ADR-X.24` 转 Accepted 的门槛未达** → **✅ 已裁决 = Accept 且已执行（2026-12-14）** | **已闭合** | **architect（已完成 · commit `4c8611e3`）** | 裁决原文 = 「G4: Accept」⇒ ADR-X.22 / ADR-X.24 **转 Accepted**；剩余缺口（`V24-1`/`V24-2a`/`V24-4` 的 ② 论证级 · `V24-5` ASan 未实跑 · `V24-8` ⑤ 的 `DGpuBoard` 代理 · R7 部分闭合）**不阻塞决策生效**，按**已知残留**写入 SU（⛔ 不得写成「已全部验证」）。原剩余门槛：① **user 显式裁决** ② ~~`V24-3` ① 的失败点步骤 + 后两种复合壳形态取证~~ → **✅ 已闭合（2026-12-14 builder：`V24-3e` / `V24-3f` / `V24-3g`）** ③ `V24-1` / `V24-2a` / `V24-4` 的 ② 论证级、`V24-5` 的 ASan 未实跑、`V24-8` ⑤ 的 `DGpuBoard` 多卡并存为 `DGpuSoc` 代理（`set_config` 早触发面已用真实类 `PcieEndpointIP`） |
| **G-5** | **3 项 critic backlog**（**不得**由实施侧单方面扩 `ADR-X.24` 的 D2/D4 决策面）：**S1**（失败路径下旧批对象仍存活但其登记已被入口 `eraseOwner` 清掉 ⇒ 两视图不自洽；**可达**；属 D2 清理点 1 的**已知代价**）⇒ **✅ 已裁决 = ② 改机制（2026-12-14 user）· 机制已落 ADR**：子方案 = **(B) 失败时恢复旧代登记**（`ADR-X.24` §Status Update 2026-12-14「S1 收口」条 · oracle APPROVE · critic APPROVE_WITH_CONDITIONS · 0 BLOCKER · 新增判据 `V24-11` ①~⑧）· 实施载体 = `cpptlm-module-group-assembly-failure-rollback`（已起草 · AC 已按 V24-11 重写 · **待 user 批准**）· **S4**（`addGroupMember` 跨 owner 误清；**latent**）· **S8**（组名覆盖在域层无诊断面；扩 `conflicts()` = 扩 D4 决策面） | **已裁决（2026-12-14 architect）** | architect 已裁决（`ADR-X.24` §Status Update「G-5 收口」条 · commit `d09eabba`） | **三项均维持 backlog、均不升为 D2/D4 修订** ⇒ D1/D2/D4/D5 决策文本不变。**S1**：D2 文本**未被违背**（清理点 1 只规定「入口先整批摘除」，实现照做）⇒ 代价**未被计价**；两个可选口径（① 显式化边界 = 决策文本补充 ⇒ **须 user 裁决** + critic 复审；② 改机制 = D2 清理点 1 机制变更 ⇒ 另立 change）**均未决** ⇒ **不宣称闭合**。**S4**：触发条件 = 出现首个生产调用点 ⇒ 以独立 change 处理。**S8**：扩到组名维度 = 取代 D4 + 改 main spec ⇒ 独立 change，先出设计再动 D4 |

**本载体当前的诚实结论**：**AC-1 ~ AC-7 的实质内容均已达成**（判别力已实测、冻结面零 diff、witness 四选一如实、R7 限定保留）⇒ **G-1 已消解（交接包已建）· G-3 已回填 · G-5 已裁决**；仍未消解者 = **G-2（AC 弱化映射，按 `ADR-X.24:12` 的「⛔ 不得以 AC pass 反推 V24 闭合」处理）** 与 **G-4（转 Accepted，须 user 裁决）** ⇒ ⛔ **不得**宣称「本载体已完全闭合」。

## Capabilities

- **新获得**：
  - **F-14 四类残余有 owner**：跨装配残留 / 失败清理误摘 / 组表覆盖三条从「写在 ADR 里没人接」变为**有载体、有判据、有取证**。
  - **`group:` 解析的作用域可判**：全局表与 per-factory 歧义集的作用域不一致这一**结构性事实**被显式登记 ⇒ 后续任何「`group:` 解析到别的装配」的 bug 都有可查的归属。
  - **SF-1 失效态解除**：ADR `:359` ⑥ 的「具名载体」从**空指针**变为**真实载体**。

## Impact

- **受影响面**：`include/utils/module_group.hh`（公开 API ⇒ 跨仓契约面）· `src/core/module_factory.cc`（注册 / 撤销 / 析构清名路径）· `test/`（判别用例）· `docs/adr/`（新增 ADR ⇒ architect）· `.rddf/reviews/`（交接包）· `.rddf/improvement-suggestions.md`（登记行）。
- **建议执行序**：A（去剪枝实现 + delta）→ **本载体**（F-14 修复 + 残余闭合）→ architect 回填 V22-21 → ③ 的 AC-1（AC-2 waiver，需 user 书面授权）。
- **角色闸 fallback**：若 `.rddf/improvement-suggestions.md` 的写入被 role-gate 拒绝 ⇒ planner 产出**登记行文本**交 builder 落盘 + 留证（⛔ 不静默跳过）。
- **边界**：⛔ 本载体**不提交** ADR 正文（决策由 architect 落）· ⛔ 不含 AC-2 waiver（③）· ⛔ 不含剪枝缺口的实现（A）。
- **回滚**：表结构变更的归档 delta **不可单元 revert** ⇒ 回滚路径 = 另立修正 change；纯代码侧改动可 revert。
- **风险**：

| # | 风险 | 缓解 |
|:--:|---|---|
| R1 | `ModuleGroup` 是**公开 API**（跨仓契约面）⇒ 表结构变更影响面外溢 | AC-5 的不可逆性声明 + ADR 决策路径（⛔ 不在实现里静默改） |
| R2 | 清理路径统一可能**误删**仍被引用的对象（`unregisterInstance` 会 `delete`） | AC-1 的 delete 语义差异取证 + AC-3 的判别用例设计（存活期取样口径） |
| R3 | 修复组表覆盖后，`group:` 解析行为变化 ⇒ 既有配置受影响 | 复用 A 的 T13 差集口径（命令 + 逐项留档）作回归门 |
| R4 | 本载体与 A 的职责重叠 ⇒ 两处各写一半、互相漂移 | AC-4 + AC-6 的分工表（⛔ 不重复描述同一件事） |
| R5 | 修了组表覆盖就宣称「R7 完全闭合」⇒ 结论失准 | AC-7 的显式限定（⛔ 保留「部分闭合 / 未证实」） |
