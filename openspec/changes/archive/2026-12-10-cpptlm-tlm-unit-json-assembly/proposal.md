# cpptlm-tlm-unit-json-assembly

**ac_sharing**: full
**source_improvement**: cpptlm-tlm-unit-json-assembly
**siblings**: []
**优先级**: P1


## Why

- **现状：外部端口接不上**。Step 6 对 SimModule 自身 `PortManager` 端口不可达 ⇒ 非 exposed 的具名端口被**静默丢弃整条连接**（`module_factory.cc:711-738,781-785`）；业务模块自建端口无法被上层 `connections` 使用。
- **现状：钩子无处安放**。`init()` 在 JSON 路径根本不执行（工厂不调用）、`incorporate_parent` 嵌套双调用且语义是「父已就位」、`ADR-INC-01` 是软失败 —— 三者都不能承载「装配完成后接线 + 失败即装配失败」。
- **现状：parent 链缺失**。`instantiateAll` 零 `add_child` ⇒ `unitName()` 退化、层次 `reset()` 不递归、`TlmUnitBoundaryError` 消息丢失装配路径。
- **现状：端口注册时机无定义**。若绑到 `set_config()`，无 `params` 且未准入的壳**永不注册**（`module_factory.cc:449-491`）⇒ 端口存在与否取决于配置写法，是最坏的一种不确定性。

| 依据 | 来源（一手） | 要点 |
|---|---|---|
| 决策真源 | `docs/adr/ADR-X.22-tlm-unit-assembly-surface-contract.md`（**Proposed**） | D1 构造期端口注册 / D2 `TlmUnit::on_assembled()` / D3 L1~L4 引用分层 + 两条禁令 / D3b 绑定来源可判定 / D4 端点判定顺序（仅 TlmUnit）/ D5 `set_host` + parent 链 / D6 实施对象边界 / D7 环检测归属 / D8 `attach_*` 退役时点 |
| 父决策 | `ADR-X.21`（Proposed） | D1~D8 + D7b；本 change ⛔ 不重裁 |
| 端口机制 | `ADR-X.15`（Accepted） | `findInternalPath` + `isBound()` + **单层限制 D6②** |
| 参数准入 | `ADR-X.17`（Accepted） | `param_admission` 白名单（D1「端口集依赖配置 ⇒ 必须准入」的依据） |
| 现状事实 | `ADR-X.22` Context F-1~F-19 | `set_config` 条件调用（F-12）；无 parent 链（F-8）；`ModuleGroup` 全局 instance 表（F-14）；两组冻结头不同（F-18） |

## What Changes

**In Scope**:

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

**Out of Scope**:

- `TlmUnitPacketPort` / 平面守卫 / 所有权 / latency / **per-layer 环检测** ⇒ `cpptlm-tlm-unit-subtopology`（前置）。
- **跨层环检测** ⇒ `ADR-X.22` D7 显式范围外（归 X.21 D2 change design 或独立 backlog；需 peer 访问 + 端口枚举两项新 core API）。
- **B-4 全量悬垂修复**、**B-5**（`~ModuleFactory` 全局 `clearAllGroups`）、**B-8**（`kCompositeOnly` 每层拒）⇒ 独立 backlog。
- **PoC `attach_*` 移除** ⇒ `ADR-X.22` D8 只定退役时点，本 change ⛔ 不移除。
- 多层 exposed 实现；冻结面改动。
- **修复 IC5 载体路径假绿**（`test/test_cep_engine_and_numbering_contract.cc:229-231` 的 2 条路径磁盘不存在 ⇒ 恒真）⇒ 另案（backlog：修复 IC5 冻结面载体路径假绿）。
- **测试夹具**：复用 P0（`cpptlm-tlm-unit-subtopology`）建立的 `TlmUnit` 测试子类与拓扑 JSON，⛔ 各造一套。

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
- [ ] **AC-12 = V22-19/V22-20/V22-22**：per-layer 环检测由前置 change 提供、本 change 验证**钩子所建 pair 已入图**；**跨层环禁令有可执行形态**（装配期机判拒绝，或可 grep 的文档禁令 + 登记）；两组冻结头**真实 5 路径**零 diff + `simulate_instantiate` 签名不变；B-6 纪律可 grep（区分「合法 inline modules」与「二次 instantiateAll」，⛔ 一刀切拒绝）。
- [ ] **AC-13（前置门）**：`cpptlm-tlm-unit-subtopology` 已归档，且其 `TlmUnitPacketPort` / `classify_endpoint` 扩展可被本 change 直接复用（⛔ 不重复实现）。
- [ ] **AC-14（可用物 · 全要素壳）**：至少 **1 个生产 `TlmUnit` 派生类**（同时含 packet 端口 + inline `modules` + 单层 re-exposed + `on_assembled()` 内接）注册进 `ModuleFactory`（leaf 另注册 `ChStreamAdapterFactory`）；**示例拓扑 JSON** 可装配成功；**Packet 往返 1 笔**且 `TxnBlock` 8 字段相等；`cpptlm_sim --list-types` 含该类型。⚠️ 本条回应 metis「两 change 只交付机制、无可用物」——⛔ 不得以测试 fixture 冒充生产壳。

