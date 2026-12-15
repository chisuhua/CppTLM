---
name: cpptlm-tlm-unit-json-assembly
priority: P1
phase: phase-1
category: core-impl
type: feature
主题: 通用基础架构 (事务/错误/复位/拓扑/metrics) v1.2 治理完成
依赖:
  - ADR-X.22
  - ADR-X.21
  - ADR-X.15
  - ADR-X.17
来源: 决策源 `docs/adr/ADR-X.22-tlm-unit-assembly-surface-contract.md`（Proposed · oracle 2 轮 + critic 2 轮 · 最终 PASS / mergeable yes / scope_exceeded false）· Parent = `ADR-X.21`（Proposed）
生成时间: 2026-12-04
状态: "✅ 已归档（2026-12-10；14/14 AC PASS · verdict cache `verification_state=passed` · critic 2 轮：第 1 轮 1 BLOCKER 已闭合，第 2 轮 APPROVE_WITH_CONDITIONS · 归档目录 `openspec/changes/archive/2026-12-10-cpptlm-tlm-unit-json-assembly/` · delta 并入 `openspec/specs/tlm-unit-assembly-surface/spec.md`（12 requirement）· 验收 `.rddf/reviews/cpptlm-tlm-unit-json-assembly-verify.md` · ⚠️ 残留：`ADR-X.22` V22-21/V22-18 字面口径与实现收敛不一致 ⇒ 须 architect 追加 Status Update 澄清。原：🟢 可立项（2026-12-07 解阻：前置 cpptlm-tlm-unit-subtopology 已归档 + TlmUnitPacketPort 已在 include/core/；⚠️ 与 C2 同改 classify_endpoint ⇒ 串行，C2 先；2026-12-04 planner 起草 · 范围 = ADR-X.22 的 D1（param_admission 部分）/D2/D3b/D4/D5/D6/B-3/B-7 + V22 判据 · metis 1 轮 12 条已处置 · ⚠️ D7 per-layer 归 subtopology、方向维度归 C2）"
roadmap_ref:
  project_id: 通用基础架构 (事务/错误/复位/拓扑/metrics) v1.2 治理完成
  phase: phase-1
---

# improvement: cpptlm-tlm-unit-json-assembly

**主题**: 通用基础架构 (事务/错误/复位/拓扑/metrics) v1.2 治理完成
**优先级**: P1 | **来源**: `ADR-X.22`（Proposed，Parent = `ADR-X.21`）
**阶段**: phase-1（通用基础架构） | **分类**: core-impl | **类型**: feature

> ✅ **前置已满足（2026-12-07 复核）**：本 change 的 V22-1/V22-2/V22-3/V22-12 依赖的 `TlmUnitPacketPort`
> （`ADR-X.21` 的 D2 change = `cpptlm-tlm-unit-subtopology`）**已随 subtopology 归档（2026-12-05）落地**
> （`include/core/tlm_unit_packet_port.hh`）⇒ 判据前提齐备。
> 原三条理由的现状：① 用户 2026-12-04 裁决的顺序 —— **已兑现**；② 上述 4 条判据前提缺失 —— **已解**；
> ③ 两 change 同时重排 `classify_endpoint` —— **仍有效**（与 C2 并行 = rebase 冲突 + 判定口径分裂）
> ⇒ 当前约束 = **与 C2 串行（C2 先）**，不再是「不可开工」。
> 可分离子集（D1 构造期注册 / D2 `on_assembled()` / D5 `set_host` + parent 链 / B-3 / B-7）在技术上可先做，
> 但 `ADR-X.22` 回滚单元 **U1**（回滚原子性：D4 判定顺序 + D3 的 L1 fallback 同 commit）要求它们与主体同 commit
> ⇒ 仍按**整体**实施，不拆批。

> **范围声明（关键）**：本 change = `ADR-X.22` 的 **D1~D8 + B-1~B-7 中归「本 change」的项**，即「`TlmUnit` 壳的 JSON 装配面」。
> 它**不**包含 Packet 平面契约本身（`TlmUnitPacketPort` / 平面守卫 / 环检测 / 所有权）—— 那是 `cpptlm-tlm-unit-subtopology`。

> **交叉引用（2026-12-05 build agent 补记，无决策变更）**：`cpptlm-tlm-unit-core-consolidation` 已立项
> （`openspec/changes/cpptlm-tlm-unit-core-consolidation/`），负责**外部 Packet 端口唯一化 + 所有权单一契约 + 边界校验单入口 + `payload_type` 注册强制**。
> 与本 change **无范围重叠**（本 change 仍不碰端口实现/所有权），但本 change 的 **AC-14（生产壳的 Packet 往返）** 以一个稳定、单实现的外部 Packet 端口为前提
> ⇒ 建议 **core-consolidation 先于或并行于本 change 的 M（AC-14）阶段**落地；D3b 的 binder tag / 二次绑定断言与本 change 同源，不受影响。
> `cpptlm-tlm-unit-poc`（PoC，代码已在工作树 59/65）为端口/所有权契约的**验证载体**，其 22 个 `[tlm_unit][poc]` 用例是 core-consolidation 的回归护栏。

## 架构依据

| 依据 | 来源（一手） | 要点 |
|---|---|---|
| 决策真源 | `docs/adr/ADR-X.22-tlm-unit-assembly-surface-contract.md`（**Proposed**） | D1 构造期端口注册 / D2 `TlmUnit::on_assembled()` / D3 L1~L4 引用分层 + 两条禁令 / D3b 绑定来源可判定 / D4 端点判定顺序（仅 TlmUnit）/ D5 `set_host` + parent 链 / D6 实施对象边界 / D7 环检测归属 / D8 `attach_*` 退役时点 |
| 父决策 | `ADR-X.21`（Proposed） | D1~D8 + D7b；本 change ⛔ 不重裁 |
| 端口机制 | `ADR-X.15`（Accepted） | `findInternalPath` + `isBound()` + **单层限制 D6②** |
| 参数准入 | `ADR-X.17`（Accepted） | `param_admission` 白名单（D1「端口集依赖配置 ⇒ 必须准入」的依据） |
| 现状事实 | `ADR-X.22` Context F-1~F-19 | `set_config` 条件调用（F-12）；无 parent 链（F-8）；`ModuleGroup` 全局 instance 表（F-14）；两组冻结头不同（F-18） |

## 范围

- **In Scope**：
  - **D1**：端口注册时机 = **构造期**（唯一无条件执行）；`set_config` 仅可作补充且必须幂等；端口集依赖配置 ⇒ 类型 MUST 进 `param_admission`；⛔ 不让「JSON 写没写 `params`」决定端口存在。
  - **D2**：新增 `virtual void on_assembled()`（声明在 **`TlmUnit`**）；Step 9 对 `module_instances` 做 `dynamic_cast<TlmUnit*>` 过滤后每层各调一次；**幂等**；失败 = `try/catch (std::exception)` ⇒ `instantiateAll` 返回 false + stderr（⛔ 不穿出）；运行期 `TlmUnitBoundaryError` 仍抛穿（两者不混）。
  - **D3**：L1 `module.label`（自身端口，需补 Step 6 fallback，**仅 TlmUnit 端点**）/ L2 `parent.exposed_label` / L3 父 inline `connections`（child↔child）/ L4 Step 7b 纯数字索引（TlmUnit 端点禁用）；禁令①同链双写、禁令②不新增第二套键；exposed label 全局唯一 + 同模块内不同名。
  - **D3b**：壳 `on_assembled()` 绑定集 ∩ exposed 可达集 = ∅；⛔ **单靠 `isBound()`**；**唯一实施 = binder tag + 二次绑定断言**（`PortPair` ctor 或端口侧 bind guard：已绑定的端口再次 bind ⇒ 硬错误）—— ⛔ 不用「已内接不得外露」的约定式方案（它只拦「先内接后外露」；反向「外层 7c 先 bind、内层钩子后重绑」会被 `PortPair` ctor 的无条件 `bind()` **静默劫持**）；**不代裁层数**（归 X.21 D2 change design）。
  - **钩子自建 pair 的归属**：`on_assembled()` 所建 `PortPair` MUST 经 factory 登记进 `port_pairs_`（否则前置 change 的环检测不可见）；⛔ 局部自持导致「钩子接线不入图」。
  - **跨层环禁令承接**：`ADR-X.22` D7 把跨层环声明为范围外并给过渡纪律 ⇒ 本 change MUST 承接其**可执行形态**：`嵌套壳 + 跨层回边` 组合 ⇒ **装配期机判拒绝**（推荐）或**可 grep 的文档禁令 + 显式登记**（二者择一须写死，⛔ 两处互相指认对方负责）。
  - **D4**：端点判定顺序 = 类型 → 自身 `PortManager` 标签 → exposed → 硬错误①；**作用域仅 TlmUnit 端点**（非 TlmUnit 零变化）；三个调用点（Step 5/6/7c）可见标签集不同；登记「硬错误① → 自身命中」行为翻转。
  - **D5**：新增 `ModuleFactory::set_host(SimObject*)`（`SimModule` 构造后设置）；`instantiateAll` 为子实例 `add_child`（幂等）；tick 以 `internal_factory` 为准；层次 `reset()` 递归且不双复位。
  - **B-1/B-2**：限定 X.21 F-10 的「可视化零改动可见」适用范围（mirror 端口不入 vector 是**有意设计**，⛔ 不得塞入）；修 dumper 的 `getOwner()==nullptr` 空指针风险。
  - **B-3**：leaf 类型未注册 `ChStreamAdapterFactory` ⇒ 装配期**硬错误**（现为 Release 静默 + 返回 true）。
  - **B-4（i）**：装配失败路径撤销本层 `ModuleGroup::registerInstance`（`eraseInstance` 已存在）。
  - **B-6**：纪律 —— TlmUnit 子类 ⛔ 不得同时用基类 inline `modules` + 自建装配。
  - **B-7**：同一装配内跨层同名实例 ⇒ 硬错误（`group:` 连接不得跨壳错连）。
- **Out of Scope**：
  - `TlmUnitPacketPort` / 平面守卫 / 所有权 / latency / **per-layer 环检测** ⇒ `cpptlm-tlm-unit-subtopology`（前置）。
  - **跨层环检测** ⇒ `ADR-X.22` D7 显式范围外（归 X.21 D2 change design 或独立 backlog；需 peer 访问 + 端口枚举两项新 core API）。
  - **B-4 全量悬垂修复**、**B-5**（`~ModuleFactory` 全局 `clearAllGroups`）、**B-8**（`kCompositeOnly` 每层拒）⇒ 独立 backlog。
  - **PoC `attach_*` 移除** ⇒ `ADR-X.22` D8 只定退役时点，本 change ⛔ 不移除。
  - 多层 exposed 实现；冻结面改动。
  - **修复 IC5 载体路径假绿**（`test/test_cep_engine_and_numbering_contract.cc:229-231` 的 2 条路径磁盘不存在 ⇒ 恒真）⇒ 另案（backlog：修复 IC5 冻结面载体路径假绿）。
  - **测试夹具**：复用 P0（`cpptlm-tlm-unit-subtopology`）建立的 `TlmUnit` 测试子类与拓扑 JSON，⛔ 各造一套。

## Why

- **现状：外部端口接不上**。Step 6 对 SimModule 自身 `PortManager` 端口不可达 ⇒ 非 exposed 的具名端口被**静默丢弃整条连接**（`module_factory.cc:711-738,781-785`）；业务模块自建端口无法被上层 `connections` 使用。
- **现状：钩子无处安放**。`init()` 在 JSON 路径根本不执行（工厂不调用）、`incorporate_parent` 嵌套双调用且语义是「父已就位」、`ADR-INC-01` 是软失败 —— 三者都不能承载「装配完成后接线 + 失败即装配失败」。
- **现状：parent 链缺失**。`instantiateAll` 零 `add_child` ⇒ `unitName()` 退化、层次 `reset()` 不递归、`TlmUnitBoundaryError` 消息丢失装配路径。
- **现状：端口注册时机无定义**。若绑到 `set_config()`，无 `params` 且未准入的壳**永不注册**（`module_factory.cc:449-491`）⇒ 端口存在与否取决于配置写法，是最坏的一种不确定性。

## What Changes

| # | 改动面 | 落点 | 对应 |
|:--:|---|---|---|
| 1 | `ModuleFactory::set_host` + `SimModule` 构造后设置 + `add_child` | `module_factory.hh/.cc`、`sim_module.hh:76-79` | D5 |
| 2 | `TlmUnit::on_assembled()` + Step 9 `dynamic_cast` 过滤 + try/catch | `include/core/tlm_unit.hh`、`module_factory.cc:1634-1641` | D2 |
| 3 | ~~Step 6 L1 fallback（仅 TlmUnit 端点）~~ **已由 `cpptlm-tlm-unit-subtopology` 落地**（2026-12-05 用户裁决）⇒ 本 change ⛔ 不重复实现，改为**回归守卫**：断言判定顺序重排后既有 L1 接线不被破坏 | `module_factory.cc:711-767` | D3 / D4 |
| 4 | 判定顺序重排 + 三点口径统一 ⚠️ **TlmUnit 端点的 D4 顺序（① 类型 → ② 自身 PortManager → ③ exposed → ④ 硬错误）已由 subtopology 落地**；本 change 的剩余面 = **非 TlmUnit 端点**的口径统一与三点可见集 | `module_factory.cc:711-788, 1400-1432` | D4 |
| 5 | 绑定来源可判定（**binder tag + 二次绑定断言**，唯一方案） | `include/core/simple_port.hh` / `PortPair` ctor | D3b |
| 6 | `B-3` / `B-7` / `B-4(i)` 三处硬错误 | `module_factory.cc:821-825, 492-498` + 跨层同名检查 | B-3 / B-7 / B-4 |
| 7 | exposed label 唯一性 + 同模块内不同名检查 | 装配期（Step 6/7c 之前） | D3 |
| 8 | dumper 空指针修复 + F-10 适用范围限定（文档） | `include/utils/topology_dumper.hh` | B-1 / B-2 |

## Acceptance

- [ ] **AC-1 = V22-1/V22-2**：端口由业务单元类型级声明 + `mirrorExisting*`；构造期注册；同一类在**有/无 `params`** 两份拓扑下注册结果相同（变异：改回只在 `set_config` 注册 ⇒ 必红）。
- [ ] **AC-2 = V22-3**：端口标签非空且非纯数字；纯数字 ⇒ 装配期硬错误。
- [ ] **AC-3 = V22-4/V22-5**：`on_assembled()` 对每个 factory 的顶层 `TlmUnit` **恰好一次**；嵌套不双调用；非 `TlmUnit` 的 `SimModule` 不被调用；调 2 次 pair 数/isBound/计数不变（变异：去幂等守卫 ⇒ 必红）。
- [ ] **AC-4 = V22-6/V22-7**：钩子失败 ⇒ `instantiateAll` 返回 false + stderr 含壳名与组件名，进程不崩（变异：去 Step 9 catch ⇒ 必红）；失败路径撤销本层 `registerInstance`，重跑合法配置仍成功。
- [ ] **AC-5 = V22-8**：JSON 拓扑接线不依赖 `init()`。
- [ ] **AC-6 = V22-9/V22-10/V22-11**：L1~L4 分工；父 inline 引用父自身 ⇒ 硬错误；同链双写 ⇒ 硬错误（变异：去校验 ⇒ 必红）；exposed label 全局唯一 + 同模块内不同名；既有配置零新增报错。
- [ ] **AC-7 = V22-12/V22-13**：判定顺序类型→自身→exposed，且**仅 TlmUnit 端点**（负例：非 TlmUnit 自身标签仍 `WARN` 丢弃）；「硬错误①→自身命中」翻转逐条登记 + 5 份 exposed 配置全量回归。
- [ ] **AC-8 = V22-14（双向）**：壳绑定集 ∩ exposed 可达集 = ∅；绑定来源可区分；**正向**（钩先绑 → 外层 7c 再引用）⇒ 硬错误；**反向**（外层 7c 先绑 → 外层 Step 9 钩子重绑）⇒ 硬错误（⛔ 静默覆盖、⛔ 留孤儿 pair）；孙层再暴露不受本 change 禁止；既有配置零新增报错。
- [ ] **AC-9 = V22-15/V22-16/V22-23**：`unitName()` 含父链全路径；`reset()` 递归且不双复位；重复装配不重复 `add_child`；壳 `tick()` 驱动内层 leaf；既有装配在 parent 链前后 reset/tick 行为一致（变异：去 `set_host` ⇒ 必红）。
- [ ] **AC-10 = V22-17**：PoC 零注册断言保持绿；新生产类型名不含 `poc` 子串；`--list-types` 双二进制分别取证。
- [ ] **AC-11 = V22-18/V22-21**：leaf adapter 缺失 ⇒ 硬错误（变异：还原 `DPRINTF+continue` ⇒ 必红）；跨层同名 ⇒ 硬错误；既有配置零新增报错。
- [ ] **AC-12 = V22-19/V22-20/V22-22**：per-layer 环检测由前置 change 提供、本 change 验证**钩子所建 pair 已入图**；**跨层环禁令有可执行形态**（装配期机判拒绝，或可 grep 的文档禁令 + 登记）；两组冻结头**真实 4 路径**零 diff（`ADR-X.22` 2026-12-15 SU：`include/tlm/pcie/pcie_endpoint_ip.hh` 已移出冻结集，以 `ADR-DGPU-08` §2.4 4 头 + `cep-core-contracts:165` 为准）+ `simulate_instantiate` 签名不变；B-6 纪律可 grep（区分「合法 inline modules」与「二次 instantiateAll」，⛔ 一刀切拒绝）。
- [ ] **AC-13（前置门）**：`cpptlm-tlm-unit-subtopology` 已归档，且其 `TlmUnitPacketPort` / `classify_endpoint` 扩展可被本 change 直接复用（⛔ 不重复实现）。
- [ ] **AC-14（可用物 · 全要素壳）**：至少 **1 个生产 `TlmUnit` 派生类**（同时含 packet 端口 + inline `modules` + 单层 re-exposed + `on_assembled()` 内接）注册进 `ModuleFactory`（leaf 另注册 `ChStreamAdapterFactory`）；**示例拓扑 JSON** 可装配成功；**Packet 往返 1 笔**且 `TxnBlock` 8 字段相等；`cpptlm_sim --list-types` 含该类型。⚠️ 本条回应 metis「两 change 只交付机制、无可用物」——⛔ 不得以测试 fixture 冒充生产壳。

## Capabilities

- `TlmUnit` 壳可由 JSON 实例化：业务模块自建端口 → 构造期注册 → 上层 `connections` 可解析。
- 壳在装配完成后一次性接线（`on_assembled()`），失败即装配失败（不崩、不留半装配）。
- 装配建立 parent 链：`unitName()` 含路径、层次 `reset()` 递归、`tick()` 驱动内层 leaf。
- 连接引用分层可判定：自身端口 / exposed / 内联嵌套 / 数字索引 四形态各归其位，双写与同名均硬错误。
- 装配期对三类静默失效（adapter 缺失、跨层同名、跨平面绑定冲突）给出 fail-loud。

## Impact

- 触及 `module_factory.cc` Step 4.5/6/9 + 7c 与 `sim_module.hh`/`tlm_unit.hh`/`simple_port.hh`；回归面大。
- **对既有 CEP / dGPU 装配线有行为变化**（parent 链、`reset()` 递归、B-3/B-7 硬错误）⇒ 必须按 AC-9/AC-11 做既有配置取证；回滚按 `ADR-X.22` 的 U1~U4 单元拆分。
- **新生命周期**（`init()` / `incorporate_parent` / `on_assembled()`）⇒ 概念负担，以职责分离表压住。
- **前置门**：未等 subtopology 归档即开工 ⇒ 半装配中间态，⛔ 禁止。
- **风险**：R1 判定顺序改动误伤既有 exposed 配置（缓解 AC-7）；R2 端口注册仍落条件调用（缓解 AC-1 双拓扑）；R3 钩子非幂等（AC-3）；R4 钩子异常穿出（AC-4）；R5 绑定冲突误判合法拓扑（AC-8）；R6 跨层同名错连（AC-11）。

## metis 结论

> metis 1 轮（2026-12-04）· 覆盖清单：`cpptlm-tlm-unit-subtopology` + `cpptlm-tlm-unit-json-assembly`（同一轮，逐份处置）。本节只记**本文件**的处置。

| # | Finding | 处置 |
|:--:|---|---|
| N1 | **两 change 都只交付「机制」，无「可用物」**（无生产 `TlmUnit` 派生类 / 示例 JSON / E2E） | **采纳**：新增 **AC-14**（生产派生类 + 示例配置 + packet 往返 + `--list-types`），⛔ 不以 fixture 冒充。 |
| N2 | **D3b「二选一」不等价**：②只拦正向，反向被 `PortPair` ctor 静默劫持 | **采纳**：收窄为**唯一 = binder tag + 二次绑定断言**；AC-8 补**反向**用例。 |
| N3 | **V22-19 后半句无人承接**（跨层环禁令/文档禁令在两份草稿间循环排除） | **采纳**：In Scope 增加「跨层环禁令承接（机判拒绝 或 可 grep 文档禁令，二者择一写死）」，AC-12 同步。 |
| N4 | **钩子自建 pair 的归属未定**（factory 私有 `port_pairs_`） | **采纳**：In Scope 明确「钩子 pair MUST 经 factory 登记进 `port_pairs_`」，AC-12 验证「已入图」。 |
| N5 | **阻塞理由引用错真源**（用回滚原子性 U1 论证「不可提前做」） | **采纳**：改写为三条——用户裁决顺序 / 4 条判据前提缺失 / `classify_endpoint` rebase 成本；U1 保留但降级为「子集提前做无净收益」。 |
| N6 | **「或」字 AC 双端通过** | **采纳**：D3b 唯一化（见 N2）；AC-12 的「环检测归属」保留引用式（由前置提供），但禁令形态二选一已写死。 |
| N7 | **注册时机 / 层数轴 / 硬错误通道 措辞缺失** | **采纳**：注册时机 = 构造期（AC-1 已有）；层数轴与硬错误通道由前置 change 定义（`cpptlm-tlm-unit-subtopology` 的 AC-11 / In Scope），本文件以引用式承接，⛔ 复制定义。 |
| N8 | **缺「全要素壳」集成 AC**（端口 + inline modules + re-exposed + 钩子组合） | **采纳**：并入 AC-14（单一用例覆盖四规则衔接缝）。 |
| N9 | **缺 5 配置同源回归清单** | **采纳**：AC-7 / AC-9 / AC-11 已带「既有配置零新增报错」；具名清单与前置 change 的 AC-6 同源（⛔ 各写一份）。 |
| N10 | **AC-12 冻结面抄 IC5 组名 = 假绿** | **采纳**：AC-12 改「真实 4 路径零 diff」（初稿为 5 路径；2026-12-15 按 `ADR-X.22` 2026-12-15 SU 的 4 头契约修正）；IC5 假绿修复登记为 **另案（backlog：修复 IC5 冻结面载体路径假绿）**。 |
| N11 | **范围声明整段誊写 ADR ⇒ 漂移** | **不采纳（本轮）**：留待 builder P0 生成 `proposal.md` 时以 proposal 为唯一执行真源收敛。 |
| N12 | **双真源：图模型口径寄居下游 `X.22` D7** | **部分采纳**：本文件只以引用式承接（⛔ 不复制定义）；口径真源统一（写进 `X.21` SU）登记为 architect 义务。 |

## 事后澄清（2026-12-10，post-archive amendment）

> **来源**：`ADR-X.22` 2026-12-10 `## Status Update`（V22-18 / V22-21 作用域口径澄清）
> + `.rddf/reviews/ADR-X.22-V22-evidence-audit.md`（V22 逐条证据审计）。
> **变更载体**：change `cpptlm-tlm-unit-assembly-v22-closeout`
> （delta spec `openspec/changes/cpptlm-tlm-unit-assembly-v22-closeout/specs/tlm-unit-assembly-surface/spec.md` 的 `## MODIFIED` × 2）。
> **⛔ 本块不改写 AC-11 历史原文**（归档历史不可变）—— 仅为事后澄清，与上方 AC-11 并列阅读。

- **AC-11（main spec 正文与实现口径一致）** 的补充裁定：
  - **`tlm-unit-cross-layer-name-uniqueness`** —— 跨层同名实例**本身 SHALL NOT** 触发硬错误；
    硬错误仅在 `group:` 连接的 src/dst 解析结果命中**本次装配**收集的歧义名时触发
    （判定在 `exclude` 过滤**前**；`host_ == nullptr` 的顶层 factory 维持既有行为）。
    标题沿用历史名（改名会波及既有引用）⇒ 正文**不再断言实例名全局唯一**。
  - **`tlm-unit-leaf-adapter-registration`** —— 适用范围 = 由 `TlmUnit` 实例的
    `internal_factory` **直接装配的本层** `ChStreamModuleBase` 实例；
    `host_ == nullptr` 或宿主为非 `TlmUnit` 的 factory 维持既有 `DPRINTF + continue`
    （零新增报错）。
- **B-3 作用域收窄**（与上条同源）：`tlm-unit-leaf-adapter-registration` 的硬错误
  **仅**覆盖「宿主是 TlmUnit 壳的 leaf」；⛔ 不得读作「所有 ChStream 模块」。
- **B-7 判定点收敛**（与第 1 条同源）：跨层同名的判定点是 **`group:` 连接命中歧义名**
  （点用点）⇒ 未被 `group:` 引用的兄弟子树同名**不报错**（既有配置零新增报错）。
