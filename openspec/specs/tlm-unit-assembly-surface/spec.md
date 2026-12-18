# tlm-unit-assembly-surface Specification

## Purpose
本能力定义在用户自写拓扑中装配 TlmUnit 容器时的对外契约：声明与装配的时机和顺序、层间连接与父子链接的形态约束、同名实例在组连接中的处理，以及蓝图和实例级多端口复用的可观测语义。

## Requirements

### Requirement: tlm-unit-port-declaration

`TlmUnit` 派生类的端口 SHALL 以**类型级 C++ 声明**并经 `mirrorExisting{Downstream,Upstream}Port` 注册，注册时机 SHALL 为**构造期**（唯一无条件执行的时机）。

- ⛔ SHALL NOT 引入 JSON 端口声明键（无第二真源）；⛔ SHALL NOT 用 `add{Up,Down}streamPort` 建端口（会建第二对象 ⇒ 边界校验落空）。
- `set_config()` SHALL 仅作补充且幂等；端口存在性 SHALL NOT 取决于「JSON 是否写 `params`」—— 该类型 SHALL 进 `param_admission` 白名单。
- 端口标签 SHALL 非空且非纯数字；同标签多端口 SHALL 用 `label[i]` 消歧。基类 `TlmUnit` SHALL NOT 预置固定端口集。

#### Scenario: 有 params 与无 params 注册结果相同

- **WHEN** 同一 `TlmUnit` 派生类分别在「有 `params`（已准入）」与「无 `params`（未准入）」两份拓扑下装配
- **THEN** 两次端口注册结果 SHALL 相同（变异：改为只在 `set_config` 注册 ⇒ 无 `params` 那份必红）

#### Scenario: 纯数字标签硬错误

- **WHEN** `connections[]` 引用某 `TlmUnit` 端点的纯数字标签
- **THEN** 装配 SHALL 硬错误（⛔ 不得解释为 ChStream 端口索引）

### Requirement: tlm-unit-assembly-hook

`TlmUnit` SHALL 提供 `virtual void on_assembled()`；`ModuleFactory` 的装配后阶段 SHALL 对**本层 `module_instances`** 做 `dynamic_cast<TlmUnit*>` 过滤后**每层各调用一次**。

- 钩子 SHALL 幂等：同一壳被调 2 次 ⇒ pair 数 / `isBound()` / 计数不变。
- ⛔ SHALL NOT 复用 `init()` 或 `incorporate_parent` 承担钩子职责。

#### Scenario: 每层恰好一次且非 TlmUnit 不调用

- **WHEN** 装配含嵌套壳的拓扑，壳内 leaf 注入计数器
- **THEN** `on_assembled()` 对每个 factory 的顶层 `TlmUnit` SHALL 恰好调用一次；嵌套壳 SHALL NOT 被调用两次；非 `TlmUnit` 的 `SimModule` SHALL NOT 被调用

#### Scenario: 幂等

- **WHEN** 对同一壳连续调用 `on_assembled()` 两次
- **THEN** pair 数 / `isBound()` / 计数 SHALL 不变（变异：去幂等守卫 ⇒ 必红）

### Requirement: tlm-unit-assembly-hook-failure

钩子失败 SHALL 由装配后阶段 `try/catch (const std::exception&)` 捕获 ⇒ `instantiateAll` 返回 false + stderr 含壳实例名与组件名；⛔ 异常 SHALL NOT 穿出。

- 失败路径 SHALL 撤销本层 `registerInstance`；撤销粒度为**按 `(owner, generation)` 整批**撤销（装配域 `AssemblyContext`，per `ADR-X.24` D2 清理点 2）—— 撤销范围**不少于**单名撤销；全量悬垂修复 SHALL NOT 作为本契约判据。
- 装配期吞并的异常与运行期 `TlmUnitBoundaryError` 的抛出语义 SHALL NOT 混同。
- JSON 拓扑接线 SHALL NOT 依赖 `init()`。

#### Scenario: 钩子失败转装配失败并撤销注册

- **WHEN** `on_assembled()` 抛异常
- **THEN** `instantiateAll` SHALL 返回 false，stderr SHALL 含壳名与组件名，进程 SHALL NOT 崩溃；本层 `registerInstance` SHALL 被撤销，重跑合法配置 SHALL 仍成功（变异：去 `catch` ⇒ 必红）

#### Scenario: JSON 接线不依赖 init

- **WHEN** 装配 JSON 拓扑且工厂不调用 `init()`
- **THEN** 接线 SHALL 仍成立

### Requirement: tlm-unit-connection-layering

连接引用 SHALL 按四层分工解析：L1 `module.label`（自身端口）、L2 `parent.exposed_label`（父引用子，单层走通用路径 / 多层走 exposed）、L3 父 inline `connections`（child↔child）、L4 `module.<纯数字>`（ChStream 索引）。

- 同一条 link SHALL NOT 同时出现在 L3 与「L2 + 外层 `connections`」（唯一真源）；违例 SHALL 硬错误。
- 父 inline `connections` 引用父自身 SHALL 硬错误；`parent.child.label`（跨层引用子自身端口）不可表达 ⇒ SHALL 有明确报错。
- exposed external label SHALL 跨顶层全局唯一；同模块内 exposed label SHALL NOT 与自身标签同名；违例 SHALL 硬错误。
- ⛔ SHALL NOT 新增第二套连接键；L3 嵌套 SHALL NOT 等同于多层 exposed。

#### Scenario: 同一 link 双写硬错误

- **WHEN** 同一 link 既在内层 inline `connections`（L3）出现，又经 exposed（L2）+ 外层 `connections` 出现
- **THEN** 装配 SHALL 硬错误（变异：去校验 ⇒ 静默覆盖 ⇒ 必红）

#### Scenario: 父 inline 引用父自身硬错误

- **WHEN** 父模块 entry 的 inline `connections` 的 `src`/`dst` 指向父自身
- **THEN** 装配 SHALL 硬错误

#### Scenario: exposed label 唯一性违例硬错误

- **WHEN** 两个顶层模块的 exposed external label 同名，或同模块内 exposed label 与自身标签同名
- **THEN** 装配 SHALL 硬错误

### Requirement: tlm-unit-endpoint-classification-order

端点判定顺序 SHALL 为：**① 类型判定（TlmUnit 端点）→ ② 自身 `PortManager` 标签 → ③ exposed 路径 → ④ 硬错误**，且该顺序 **SHALL 仅适用于被判定为 TlmUnit 端点的分支**。

- 非 `TlmUnit` 端点 SHALL 保持现状零变化（Step 6 fallback SHALL NOT 启用）。
- 「声明过 exposed + 连接引用**它自己的** PortManager 标签」的行为翻转（旧硬错误① → 新自身命中）SHALL 逐条登记并全量回归既有 exposed 配置。
- ② 分支 SHALL 只认构造期 / `set_config` 注册的标签（mirror 端口在装配后阶段才可见）。

#### Scenario: 仅 TlmUnit 端点按新顺序

- **WHEN** 某端点模块为 `TlmUnit` 且连接引用其自身标签，同时该模块声明过 exposed
- **THEN** 该连接 SHALL 命中「自身端口」分支而非硬错误①（变异：恢复旧顺序 ⇒ 必红）

#### Scenario: 非 TlmUnit 端点零变化

- **WHEN** 某端点模块非 `TlmUnit` 且连接引用其自身标签
- **THEN** SHALL 维持既有 `WARN` 静默丢弃行为（Step 6 fallback 不启用）

### Requirement: tlm-unit-binding-source-discriminate

壳 `on_assembled()` 已绑定的端口集合，与任何 exposed 路径可达的端口集合 **SHALL 互斥**；绑定来源 SHALL 可区分。

- ⛔ SHALL NOT 仅用 `isBound()` 单布尔承载该禁令（不区分「壳自接」与「外层双写」）。
- 实施 SHALL 二选一：① 给 `SimplePort` 加最小可诊断字段（binder tag / peer 名）；② 约定「被 `on_assembled()` 绑定的端口不得同时经 `outputs`/`inputs` 暴露」。
- 孙层再暴露是否合法 SHALL NOT 由本 requirement 裁决（归前置 subtopology design）。

#### Scenario: 正向冲突硬错误

- **WHEN** 壳钩子先绑定某端口，外层 exposed 路径随后再引用该端口
- **THEN** 装配 SHALL 硬错误（⛔ 静默覆盖、⛔ 留孤儿 pair）

#### Scenario: 反向冲突硬错误

- **WHEN** 外层 exposed 先绑定某端口，壳钩子随后重绑
- **THEN** 装配 SHALL 硬错误

### Requirement: tlm-unit-parent-chain

JSON 装配 SHALL 建立 parent 链（宿主 `SimModule` 经其 `internal_factory` 设置 `ModuleFactory::set_host`）。

- `unitName()` SHALL 含父链全路径；`TlmUnitBoundaryError` SHALL 含该路径。
- `reset()` SHALL 递归覆盖 leaf 且 SHALL NOT 双复位（`children_` 递归与 `internal_factory` 两路径幂等）。
- 重复装配 SHALL NOT 重复 `add_child`；`add_child` SHALL 非拥有（无双删）。
- 壳 `tick()` SHALL 驱动内层 factory 的 leaf；⛔ SHALL NOT 挂 `SimModule::simulate_instantiate`。

#### Scenario: unitName 含父链且 reset 不双复位

- **WHEN** 装配嵌套壳后调用 `unitName()` 与层级 `reset()`
- **THEN** 名称 SHALL 含父链全路径；`reset()` SHALL 覆盖 leaf 且 SHALL NOT 双复位；重复装配 SHALL NOT 重复 `add_child`

#### Scenario: 壳 tick 驱动 leaf

- **WHEN** 对壳调用 `tick()`
- **THEN** 内层 leaf 的 tick 计数 SHALL 递增

### Requirement: tlm-unit-assembly-production-types

生产 `TlmUnit` 派生类 SHALL 进 `cpptlm_core` 并注册 `ModuleFactory`（leaf 另需注册 `ChStreamAdapterFactory`）；PoC 类 SHALL 保持零注册。

- 新生产类型名 SHALL NOT 含 `poc` 子串。
- 生产 `TlmUnit` 壳在 `on_assembled()` 中 SHALL 绑定**恰好 1 个** ChStream leaf（`req_in` + `resp_out` 标签齐备）；候选数 0 或 ≥2 SHALL 硬错误（⛔ 静默跳过 ⇒ 壳无链路且装配报成功；⛔ 取首个 ⇒ `unordered_map` 迭代序不确定 ⇒ 不可复现）。
- 注册表真源 SHALL 两二进制分别取证：`cpptlm_sim --list-types` 直接输出；`cpptlm_tests`（Catch2 不接受 `--list-types`）取同一 `ModuleFactory::getRegisteredTypes()` 的进程内断言。新增类型不触发「无 poc 子串」闸的红。

#### Scenario: PoC 零注册保持且新类型名无 poc

- **WHEN** 装配全套并分别取两二进制的注册表真源（`cpptlm_sim --list-types` / `cpptlm_tests` 进程内注册表）
- **THEN** PoC 零注册断言 SHALL 保持绿；新生产类型名 SHALL 不含 `poc` 子串

#### Scenario: 生产壳的 ChStream leaf 候选数不为 1 ⇒ 硬错误

- **WHEN** 装配一个生产 `TlmUnit` 壳，其内 ChStream leaf 候选数为 0（无 leaf / leaf 非 ChStream）或 ≥2
- **THEN** 装配 SHALL 硬错误，stderr SHALL 含壳名与候选名（变异：还原「取首个候选」或「静默跳过 0 pair」⇒ 必红）

### Requirement: tlm-unit-leaf-adapter-registration

由 `TlmUnit` 实例的 `internal_factory` **直接装配的本层** `ChStreamModuleBase` 实例，其类型未注册 `ChStreamAdapterFactory` 时，装配 SHALL 硬错误（⛔ Release 下静默且仍返回 true）。`host_ == nullptr`（顶层）或宿主为非 `TlmUnit` 的 factory（含嵌套非 `TlmUnit` 容器）维持既有 `DPRINTF + continue` 行为（零新增报错）。

#### Scenario: 缺失 leaf adapter 硬错误

- **WHEN** 装配一个由 `TlmUnit` 直接装配的本层 leaf、其类型未注册 adapter 的拓扑
- **THEN** 装配 SHALL 硬错误（变异：还原「DPRINTF + continue」⇒ 必红）

### Requirement: tlm-unit-frozen-surface

装配面实施 SHALL 保持 `ADR-DGPU-08` §2.4 的 **4 个冻结头**零 diff；真实路径 SHALL 为 `include/abi/cpptlm_emulator.h`、`include/tlm/gpu/pcie_endpoint_tlm.h`、`include/bundles/pcie_bundles_tlm.hh`、`include/tlm/gpu/pcie_display_device.hh`（`ADR-X.22` 2026-12-15 SU：`include/tlm/pcie/pcie_endpoint_ip.hh` 已移出冻结集，`INV-CEP-07-IC5` 无独立真实冻结路径）。

- `simulate_instantiate` 签名 SHALL NOT 变更（`void(const json&)`）。
- IC5 载体中磁盘不存在的路径 SHALL NOT 被引用为证据（恒真 / 假绿）。

#### Scenario: 冻结头零 diff 且签名不变

- **WHEN** 对上述真实路径执行 `git diff`，并尝试把 `simulate_instantiate` 返回值改 `bool`
- **THEN** 路径 diff SHALL 为空；签名改动 SHALL 编译必红（变异）

### Requirement: tlm-unit-cross-layer-name-uniqueness

跨层同名实例本身 SHALL NOT 触发硬错误。当任一 `group:` 连接的 src/dst 解析结果命中**本次装配**收集的歧义名（同一名字对应 ≥2 个不同来源）时，装配 SHALL 硬错误。候选集 = 本次装配子树（当前 factory 本层 + 其后代 internal factory）内任一工厂条目的**实例名**，**不区分动态类型**；来源 = `LOCAL(F)` 或 `ROOT(r)`（`r` 的后代实例，不含 `r` 自身）；同名实例**不阻断**其子树遍历。`group:` 命中判定 SHALL 在 `exclude` 过滤**前**进行（resolve 结果未过滤即判；dotted 成员按**实例名部分**命中；wildcard 展开名同样检查）。未被 `group:` 引用的兄弟子树同名 SHALL NOT 仅因同名而报错（既有配置零新增报错）。本条**不**建立实例名全局唯一性，亦**不**保证跨 factory / 跨装配的 `group:` 解析正确。（口径见 `ADR-X.22` 2026-12-13 SU）

#### Scenario: 跨壳同名实例硬错误

- **WHEN** 两个壳内各有同名实例，且 `group:` 连接命中该名
- **THEN** 装配 SHALL 硬错误；既有配置 SHALL 零新增报错（同批取证）

#### Scenario: 歧义名未被 group: 引用 ⇒ 不报错

- **WHEN** 两个壳内各有同名实例，但无任何 `group:` 连接引用该名（兄弟子树重名惯例）
- **THEN** 装配 SHALL NOT 报错（零回归）

#### Scenario: 歧义名集合口径（同名 + 不同来源）

- **WHEN** 装配树内某一实例名出现于**不同来源**（当前 factory 本层 / 不同直属子树根的后代）；候选集含模块实例名与对象实例名，同名实例**不阻断**其子树遍历
- **THEN** 该名 SHALL 被登记为歧义（命中它的 `group:` 连接 SHALL 硬错误）；**同一子树根下的同名兄弟 SHALL NOT** 视为歧义（该名字本身不登记，⛔ 但**不**等于剪掉其子树）；该形态的**跨壳错连未被关闭** ⇒ 归 **`ADR-X.22` F-14**（`ModuleGroup` 全局 instance 表按名覆盖）· 具名载体 **`cpptlm-module-group-instance-registry-fix`**；本 requirement **不再断言**实例名全局唯一（标题沿用历史名）

#### Scenario: 同名模块的子树内实例名仍进入候选集

- **WHEN** 两个壳内各有同名**模块**，其各自子树内**各有同名**实例名（该名在两侧都出现），且 `group:` 连接命中该名
- **THEN** 该名 SHALL 被登记为歧义并使装配硬错误（⛔ 不因同名模块而剪掉其子树 ⇒ 两侧的该名都被收集 ⇒ 跨来源）
  - ⚠️ **单来源的名字按本 requirement 的 K1 口径不可能歧义** ⇒ 该场景**必须**让目标名在**两个来源**都出现；⛔ 不得写成「只在一侧出现 ⇒ 登记为歧义」

#### Scenario: dotted group 成员按实例名部分命中

- **WHEN** `group:` 的成员为 dotted 形式（如 `dup.pkt_out`），且 `dup` 命中歧义名
- **THEN** 装配 SHALL 硬错误（按实例名部分判定，⛔ 不按完整字符串比较）

### Requirement: tlm-unit-inline-modules-exclusive

`TlmUnit` 子类同时使用基类 inline `modules` 与自建装配 SHALL 被拒（或由可 grep 的文档禁令禁止）。

#### Scenario: inline modules 与自建装配互斥

- **WHEN** 某 `TlmUnit` 子类既声明基类 inline `modules` 又覆写 `simulate_instantiate` 做自建装配并二次 `instantiateAll`
- **THEN** 该形态 SHALL 被拒，或文档禁令 SHALL 可 grep 到

### Requirement: tlm-unit-blueprint-contract

可复用子拓扑蓝图 JSON SHALL 满足统一契约： MUST 含**非空数组** `modules`（缺失 / 非数组 / 空数组 ⇒ 装配期 fail-loud）；SHALL NOT 含 `outputs` 或 `inputs`（端口暴露归宿主，⛔ 端口两个真源）。所有蓝图加载入口（`ComputeCluster::cu_template` · `CepMeshInterconnect::params.template` · `ApuSoC::cpu_topology`/`gpu_topology`）SHALL 在加载后、装配前执行同一契约校验，违例 SHALL 抛异常且错误消息**包含蓝图路径**。合法蓝图（非空 `modules` 且无 `outputs`/`inputs`）的既有装配行为 SHALL 保持不变。仓内现有蓝图 SHALL 由 ctest 契约闸机检（非空 `modules` / 无 `outputs` / 无 `inputs` / 模块 `type` ∈ 运行时注册表）。

#### Scenario: BLUEPRINT-01 —— 缺或空 `modules` 即装配失败

- **WHEN** 任一蓝图加载入口读取一份缺少 `modules`、`modules` 非数组或 `modules` 为空数组的蓝图
- **THEN** 装配 SHALL fail-loud（抛异常 / 装配失败），且错误消息 SHALL 包含该蓝图路径

#### Scenario: BLUEPRINT-02 —— 含 `outputs`/`inputs` 即装配失败

- **WHEN** 任一蓝图加载入口读取一份含 `outputs` 或 `inputs` 键的蓝图
- **THEN** 装配 SHALL fail-loud，且错误消息 SHALL 包含该蓝图路径（⛔ 不得静默忽略或当作宿主端口合并）

#### Scenario: BLUEPRINT-03 —— 合法蓝图正控与现存蓝图闸

- **WHEN** 加载一份含非空 `modules` 且无 `outputs`/`inputs` 的合法蓝图，或运行蓝图契约 ctest 闸扫描现有蓝图
- **THEN** 合法蓝图 SHALL 正常装配；现有蓝图 SHALL 全部通过契约闸（含模块 `type` 存在于 `cpptlm_sim --list-types --json` 的运行时注册表）
- **AND** 契约闸含反向自测：构造违例临时蓝图 ⇒ 闸退出非 0

### Requirement: tlm-unit-instance-port-count

壳内同构多端口 ChStream 叶子 SHALL 支持实例级端口收缩：`params.port_count = K`（整数，`1 <= K <= MAX_N`）时只创建并绑定前 K 组 ChStream 端口；缺省等价于 `K = MAX_N`。多端口类型命名后缀按 `MAX_N > 1` 决定（`K=1` 仍 `[0]`）。越界/非整数/不支持类型 ⇒ 装配期 fail-loud。首期支持类型：`CrossbarTLM` · `CoherentXBarTLM` · `ArbiterTLM2` · `ArbiterTLM4` · `RouterTLM`；其叶子 tick/驱动循环 SHALL 使用 `active_port_count()`。`TlmUnit` 外部 Packet 端口 SHALL NOT 受影响。`K < MAX_N` 仅装配期 WARN；运行期未激活端口流量 SHALL fail-loud。

#### Scenario: PORT-COUNT-01 —— 收缩正例 / 默认等价 / K=1 命名

- **WHEN** 首期支持类型实例配置 `params.port_count = K`（`1 <= K < MAX_N`），或省略 `port_count`，或 `K = 1`
- **THEN** SHALL 仅创建/绑定前 K 组端口且 `active_port_count() == K`；省略时 K = MAX_N 且行为与现状等价；K=1 仍使用 `[0]` 命名后缀
- **AND** 引用未激活索引（`idx >= K`）的连接 SHALL 在装配期 fail-loud

#### Scenario: PORT-COUNT-02 —— 越界与非法值 fail-loud

- **WHEN** `params.port_count` 为 `0`、负数、非整数或 `> MAX_N`（如 CrossbarTLM `5`、RouterTLM `6`）
- **THEN** 装配 SHALL fail-loud，错误消息 SHALL 含实例名、`port_count` 与合法边界/MAX_N

#### Scenario: PORT-COUNT-03 —— 不支持类型写 port_count fail-loud

- **WHEN** `DualPortStreamAdapter` 类型（如 `NICTLM`）、单端口类型或未声明支持的多端口类型配置 `params.port_count`
- **THEN** 装配 SHALL fail-loud（⛔ 不得静默忽略或静默忽略键）

#### Scenario: PORT-COUNT-04 —— 装配期 WARN 与运行期未激活端口 fail-loud

- **WHEN** `K < MAX_N`，或运行期有流量/调用到达未激活端口索引（`port_idx >= active_port_count()`）
- **THEN** 装配期 SHALL 产生可观测的 WARN（不失败）；运行期未激活端口到达流量 SHALL fail-loud（异常含模块/端口/active/MAX，⛔ 不得静默丢包）

### Requirement: tlm-unit-blueprint-registry

`ModuleFactory` SHALL 提供类型级蓝图默认路径注册表（`registerBlueprint`/`getBlueprint`/`unregisterBlueprint`），键 SHALL 为 JSON `type` 短名；空 type/path SHALL 拒绝，冲突 SHALL 运行期 fail-loud 且先检后插（抛错不改表）；注册期 SHALL NOT 检查文件存在。解析优先级 SHALL 为：显式非空 `params.template` > registry 默认；显式空 `params.template` SHALL 抑制默认；均无 SHALL 保持既有早退。D5 唯一生产消费点 SHALL 为 `CepMeshInterconnect`，`template_path()` SHALL 返回生效路径；R2 容器 SHALL NOT 接入 registry。同一蓝图 ≥2 实例的内部状态/端口 SHALL 独立，既有行为 SHALL 零回归。

#### Scenario: BLUEPRINT-REGISTRY-01 —— 注册表 API、幂等、冲突与清理

- **WHEN** 调用 `registerBlueprint(type, path)` 两次相同 `(type, path)`，或对同一 type 注册不同 path，或传入空 type/path，或调用 `getBlueprint`/`unregisterBlueprint` 查询未注册/空串 type
- **THEN** 相同 `(type, path)` SHALL 幂等；同 type 异 path SHALL 在运行期抛 `std::runtime_error`（消息含 type 与两个 path，表未被改动且旧值保持）；空 type/path SHALL 抛 `std::invalid_argument`；`getBlueprint` 未注册/空串 SHALL 返回 `nullopt`；`unregisterBlueprint` 未注册/空串 SHALL 返回 `false`、已注册 SHALL 返回 `true`；`./a.json` 与 `a.json` SHALL 判为不同 path 并触发冲突；未知短名/FQ 字符串 SHALL NOT 被自动归一
- **AND** 注册不存在的路径 SHALL NOT 在注册期报错，仅在装配期 `load_blueprint` 报错且消息含路径；冲突用例 SHALL 在运行期调用；测试 SHALL 以 RAII snapshot/restore 清理

#### Scenario: BLUEPRINT-REGISTRY-02 —— 解析优先级与显式空抑制

- **WHEN** 某类型已注册默认蓝图，`CepMeshInterconnect` 实例分别经根 `ModuleFactory::instantiateAll` 装配：省略 `params`、`params:{}`、显式非空 `template`、显式空串 `template`，或调用 `unregisterBlueprint` 后再次装配
- **THEN** 省略 `params` 或 `params:{}` SHALL 使用 registry 默认并成功装配；显式非空 `template` SHALL 覆盖默认；显式空 `template` SHALL 抑制默认并保持早退（不装配蓝图）；`unregisterBlueprint` 后 SHALL 恢复「无 template 不装配」既有行为；`template_path()` SHALL 返回生效路径（显式或默认）；`internal_factory` 内部实例 SHALL 来自该蓝图
- **AND** 同一实例多次 `set_config`（非空→省略 / 非空→空 / 空→非空）SHALL 重置显式标志与生效路径、不残留旧 `template_path_`；`template` 为非字符串（null/数字/对象）SHALL 抛 `ParamValidationError`（⛔ 不得回退默认）；默认路径不存在 SHALL 使根装配返回 `false` 且 stderr/异常消息含路径，registry 保持不变、后续合法实例仍可装配；`ComputeCluster` / `ApuSoC` 写 `params.template` SHALL 仍被 unknown-parameter 拒绝；`ApuSoC` 即使注册 blueprint SHALL NOT 被消费，仍按显式 `cpu_topology`/`gpu_topology` 装配

#### Scenario: BLUEPRINT-REGISTRY-03 —— 真实容器多实例状态隔离（双向断言）

- **WHEN** 同一蓝图被 `CepMeshInterconnect` 两个实例装配（至少一条场景两实例均不写 `template`、由一次类型级默认注册驱动，独立两次 `load_blueprint`），或 `ComputeCluster cu_count=2` 共享 `cu_template`
- **THEN** 两实例 SHALL 拥有不同 `internal_factory`、不同内部对象地址/`getStableId()`；修改 A 的内部实例状态/参数 SHALL NOT 影响 B，反向修改 B SHALL NOT 影响 A（双向断言）；全部 SHALL 经生产 `load_blueprint` + `internal_factory->instantiateAll` 路径装配（⛔ 禁止手工 `new` 子叶）；`ComputeCluster cu_count=2` 仅覆盖 `copy_blueprint_instances` JSON 值拷贝语义
- **AND** stateful 叶/测试夹具类型、状态字段与 RAII 清理方式 SHALL 在测试中明确可观测

#### Scenario: BLUEPRINT-REGISTRY-04 —— 端口对偶隔离、正控与 external label 唯一

- **WHEN** 同一蓝图两实例各绑定独立对端后分别向 A / B 注入固定 N 笔事务
- **THEN** 两实例 external label SHALL 互异（同一 root 内同名 SHALL 使根装配返回 `false` 且错误信息含「exposed external label 跨顶层重复」，作为前置子项）；注入接口与 `Packet*` acquire/release SHALL 成对；向 A 注入后 SHALL 先断言 A 对端计数 == N（正控），再断言 B 对端 == 0；向 B 注入后 SHALL 断言 B == N 且 A 保持 N；连接 SHALL 使用显式/层级端口路径（⛔ 禁裸名通配/`group:`）；事务排空后 `PacketPool::current_usage()` SHALL 回到测试开始前记录的基线

#### Scenario: BLUEPRINT-REGISTRY-05 —— 既有行为零回归与 R2 边界

- **WHEN** D5 实施后运行既有容器与配置路径
- **THEN** `ComputeCluster` 无 `cu_template` SHALL 仍为 silent no-op；`TpcCluster` 无 `cu_template` SHALL 仍抛 `std::runtime_error`；`GpcCluster`/`GpuCluster` SHALL 仍透传 `cu_template`（有可观测断言）；`CepMeshInterconnect` 无 template 且未注册 SHALL 仍不装配；`ApuSoC` 无 topology SHALL 仍空装配
- **AND** 临时注册 `ComputeCluster` 默认 + `cu_count=2` SHALL NOT 递归（不得出现额外层）；直接 `simulate_instantiate` 抛异常与根 `instantiateAll` 返回 `false` + stderr 的错误语义 SHALL 分别写清；生产代码（`include/` + `src/`）SHALL 零 `registerBlueprint` 调用且干净基线 `getBlueprint("CepMeshInterconnect") == nullopt`；`[tlm_unit][blueprint]`、`[simmodule][gpu]`、`[cep][e2e][mesh]`、`[e2e][config][new-configs]`、`blueprint_contract_check` SHALL 全绿

#### Scenario: BLUEPRINT-REGISTRY-06 —— 测试卫生与类型注册边界

- **WHEN** 运行 D5 测试并对比装配前后的运行时类型注册表
- **THEN** 测试 SHALL 以 RAII 恢复注册表原值（原 `nullopt` → unregister；有旧值 → 恢复旧值且不冲突）、单跑/全量/乱序结果一致；测试夹具 `registerModule` 后 SHALL RAII `unregisterModule` 且 `getRegisteredTypes()` 无残留未知类型；临时蓝图 SHALL 落在临时目录（⛔ 不进入 `configs/templates|interconnect`），路径 SHALL 使用 `CPPTLM_SOURCE_DIR`/绝对路径；`cpptlm_sim --list-types --json` 变更前后差集 SHALL 为空且生产注册头无新增类型；测试类型名 SHALL NOT 含 `poc` 子串；SHALL NOT 引入新 `TlmUnit` 继承 / 外部 Packet 平面改动 / `BlueModule` 命名
