# tlm-unit-packet-plane Specification

## Purpose

定义 TlmUnit 壳在 JSON 装配框架 Packet 平面上的契约：外部 Packet 端口由业务模块在构造期创建并以
`mirrorExisting*` 注册，装配器仅在端点解析为 TlmUnit Packet 端口时套用本组规则（四值端点分类），
壳间连接一律经 TlmUnit 中转。本能力同时约束跨平面直连拒绝、latency==0 校验、包所有权与副本语义、
exposed 引用深度上限与装配期环检测，使 TlmUnit 可嵌入 SimModule 层级拓扑而不与 ChStream 平面混淆。

## Requirements

### Requirement: tlm-unit-packet-connection-reuse

`TlmUnit` 外部 Packet 平面的连接机制 SHALL 复用既有 `connections[]` + `ModuleFactory` Step 5/6 + `PortPair`；仓内配置与 schema SHALL NOT 新增 `packet_connections` 键或任何平行连接键。既有 `latency` 等字段语义 SHALL 保持不变。

#### Scenario: PPR-01 —— 不引入第二套连接键

- **WHEN** 扫描仓内全部 `configs/**`、`examples/**` 与配置 schema
- **THEN** SHALL NOT 出现 `packet_connections`（或任何 `packet_` 前缀的连接键）
- **AND** 一条写在 `connections[]` 中的 `TlmUnit` 端口对连接 SHALL 经 Step 5/6 建成 `PortPair`

### Requirement: tlm-unit-packet-port

外部 Packet 端口 SHALL 由 `TlmUnitPacketPort`（initiator / target 两个方向）承载，且 SHALL 是 `MasterPort` / `SlavePort` 的薄子类；SHALL NOT 继承 `ChStreamModuleBase`、SHALL NOT 走 `StreamAdapter`。端口层 SHALL **只负责投递 + 所有权**（`send` clone 副本、恒消费原包、投递失败 `check_send_result` fail-loud；`recvReq` / `recvResp` 入队即转移所有权），⛔ SHALL NOT 在端口层做 payload / `TxnBlock` / 方向 / `payload_type` 校验。边界校验 SHALL 有**唯一入口** = codec 的 `decode_external_request` / `decode_external_response`，固定顺序 SHALL 为 **空包 → 事务类型 → payload 存在性 → 方向（`require_direction`）→ `TxnBlock` 身份（handle != 0）→ `payload_type` 已注册 → `validate_block`**（`nullptr` 检查为第 1 序；类型先于 payload 防止 credit 包被「缺失 payload」截胡；方向先于身份防止方向错的包推进水位）。`payload_type` 校验 SHALL 判定 `TxnBlock.type_id` ∈ `payload_type_registry` 的已注册集合（⛔ 不引入「未注册哨兵值」，合法区间为 0..255 全域），未注册 SHALL 抛 `TlmUnitBoundaryError`（消息含「payload_type」与 `type_id` 数值，⛔ 不得抛「缺失 payload」或「缺失 TxnBlock」类消息）；`TxnBlock` 身份缺失 SHALL 先于 `payload_type` 报出。`TlmUnit` 端点标签 SHALL 非空且 SHALL NOT 为纯数字（与 Step 7b 数字索引语法消歧）。

#### Scenario: PPR-02 —— 端口族与边界校验

- **WHEN** 编译期检查 `TlmUnitPacketPort`
- **THEN** `static_assert(std::is_base_of<MasterPort, TlmUnitPacketPortInitiator>)` 与 target 侧对称断言 SHALL 成立
- **AND** ⛔ SHALL NOT 存在第三端口族
- **AND** 端口 `send` / `recv` SHALL NOT 调用 payload / `TxnBlock` / 方向 / `payload_type` 校验（校验在 codec 解码入口）

#### Scenario: PPR-03 —— 纯数字标签即硬错误

- **WHEN** 一条 `connections[]` 引用 `unit.0`（`unit` 为 `TlmUnit`）
- **THEN** 装配 SHALL fail-loud 为硬错误（`connection_failed=true` + stderr + `instantiateAll` 返回 false）
- **AND** SHALL NOT 被解释为 Step 7b 的 ChStream 端口索引

#### Scenario: PPR-19 —— payload_type 未注册即拒绝

- **WHEN** `decode_external_request` / `decode_external_response` 收到 `type_id` 未在 `payload_type_registry` 注册的包
- **THEN** SHALL 抛 `TlmUnitBoundaryError` 且消息含「payload_type」与该 `type_id` 数值；SHALL NOT 抛「缺失 payload」或「缺失 TxnBlock」类消息
- **AND** 校验顺序 SHALL 满足：空包 → 事务类型 → payload 存在性 → 方向 → `TxnBlock` 身份 → `payload_type`

### Requirement: tlm-unit-endpoint-classification

`TlmUnit` 端点判定 SHALL 复用**唯一**实现 `classify_endpoint`（⛔ 平行检查）。凡端点解析为 `TlmUnit` 端口、或端点所属模块声明为 `TlmUnit` 但名字未解析（含裸名、拼错），SHALL 走 `TlmUnit` Packet 规则；解析失败 SHALL 为**硬错误**，SHALL NOT 落入 Step 6 wildcard 默认端口分支、SHALL NOT 落入 Step 7c 四后缀路径。非 `TlmUnit` 端点 SHALL 保持既有 `WARN + continue` 与 wildcard 语义（零回归）。

#### Scenario: PPR-04 —— 拼错即硬错误

- **WHEN** `connections[]` 引用 `unit.pkt_outt`（`unit` 声明为 `TlmUnit`，标签不存在）
- **THEN** 装配 SHALL 硬错误并指名实例名与标签
- **AND** SHALL NOT 产生 `add{Up,Down}streamPort` 默认端口

#### Scenario: PPR-05 —— 非 TlmUnit 端点零回归

- **WHEN** 一条普通 ChStream 连接引用了不存在的端点
- **THEN** 行为 SHALL 与改动前一致（`WARN + continue`；未解析端点仍可落 wildcard）

### Requirement: tlm-unit-plane-guard

装配期任一端解析为 `TlmUnitPacketPort` 时，另一端 SHALL 也是 `TlmUnitPacketPort`；另一端为 `ChStream*Port`（**含 Step 7a mirror 注册的端口**）或普通 legacy `MasterPort` / `SlavePort` 时，SHALL 为**硬错误**。

#### Scenario: PPR-06 —— 跨平面直连被拒

- **WHEN** `connections[]` 写 `unitA.pkt_out -> xbar.req_in[0]`，两端均可解析
- **THEN** 装配 SHALL 硬错误（跨平面守卫）
- **AND** 守卫评估点 SHALL 在 Step 7a mirror 之后（mirror 端口彼时才存在）

#### Scenario: PPR-07 —— legacy 端口也不可直连

- **WHEN** `TlmUnit` 端口与一个普通（非 ChStream）`MasterPort`/`SlavePort` 相连
- **THEN** 装配 SHALL 硬错误（本 change 对 `ADR-X.21` D3b 未覆盖开口的收窄）

### Requirement: tlm-unit-latency-zero

`TlmUnit` packet connection 的 `latency` SHALL 为 0；非零 SHALL 为装配期 fail-loud。检查点 SHALL 位于 **Step 5 去重循环内、分类之后、去重之前**，作用于**原始** connection 条目。非 `TlmUnit` 连接的 `latency` 惰性 SHALL 保持不变（已接受债务，不在本 change 处理）。

#### Scenario: PPR-08 —— 去重副本不能逃逸

- **WHEN** 同一 `src->dst` 出现两条，首条 `latency=0`、副本 `latency=5`
- **THEN** 装配 SHALL 硬错误（证明检查作用于原始条目而非去重幸存者）

### Requirement: tlm-unit-packet-ownership

跨 `TlmUnit` 边界的所有权 SHALL 按入向 / 出向分离：入向原包由接收方拥有并在处理完成后释放（**所有权在入队成功时转移** —— 端口层只投递不校验，因此 `recvReq` / `recvResp` 入队成功即由接收方接管）；出向 SHALL 一律以 `clone_for_split()` 副本发出，成功则所有权转移给对端、失败则由**发送方释放**；发送方 `send` 返回后 SHALL NOT 再访问原 `Packet*` 及其 payload 别名。`send` 返回 false SHALL 抛 `TlmUnitBoundaryError`（fail-loud，不重试、不静默丢弃）。
**入向 `recvReq` 与 `recvResp` SHALL 同规则**：入向包入队后由接收方在消费（codec 解码 / `PacketReleaseGuard`）时释放；边界校验失败（方向 / 身份 / `payload_type` 等）发生在接收方 codec 解码入口，已入队原包 SHALL 由接收方释放（⛔ 端口不得在入队前校验/拒收）。

#### Scenario: PPR-09 —— 无泄漏与无 UAF

- **WHEN** 跑含 `TlmUnit` 边界的收发用例（Debug + ASan）
- **THEN** `PacketPool::current_usage()` SHALL 归零、ASan SHALL 无 UAF / 泄漏报告
- **AND** `TxnBlock` 8 字段经边界往返 SHALL 逐字段相等

#### Scenario: PPR-10 —— 发送失败 fail-loud 且不泄漏

- **WHEN** `send` 返回 false
- **THEN** SHALL 抛 `TlmUnitBoundaryError`
- **AND** 未送达副本 SHALL 由发送方释放（池计数不增长）

### Requirement: tlm-unit-exposed-packet-routing

端口声明 SHALL 为类型级 C++ 声明 + `mirrorExisting{Downstream,Upstream}Port` 注册；⛔ SHALL NOT 用 `add{Up,Down}streamPort` 新建端口、⛔ SHALL NOT 新增 `packet_ports` JSON 键。Step 7c SHALL 对 `TlmUnit` 端点分流：宿主 exposed 子 `TlmUnit` 端口、双 exposed 子 `TlmUnit` 互连 SHALL 走 Packet 接线，且分流 SHALL 先于 Step 7c 硬错误 ④/⑤。exposed 引用深度 SHALL 有明确定义的上限（单层），超限 SHALL 为硬错误且消息 SHALL 含「层数上限」。

#### Scenario: PPR-11 —— exposed ↔ exposed 成功

- **WHEN** `hostA.ext ↔ hostB.ext`（两侧均为声明过的 exposed 标签，均指向子 `TlmUnit` 端口）
- **THEN** 装配 SHALL 成功（不落四后缀 / 顶层对端规则、不触发硬错误⑤）

#### Scenario: PPR-12 —— 超出层数上限显式拒绝

- **WHEN** exposed 引用深度超过本 change 定义的上限（单层）
- **THEN** 装配 SHALL 硬错误，且 stderr SHALL 含「层数上限」字样
- **AND** ⛔ SHALL NOT 静默按单层解释

### Requirement: tlm-unit-assembly-cycle-detection

装配期 SHALL 对解析为 `TlmUnit` Packet 端点的图做**按方向子图分别进行**的环检测：方向 SHALL 来自端口的 **C++ 类型级声明**（仅 `TlmUnitPacketPortInitiator` 携带方向属性，取值 `Request` / `Response`），⛔ SHALL NOT 来自 JSON 键、`getName()` 后缀或 `dynamic_cast` 角色。节点 SHALL 为**实例指针**（⛔ 按名字），边 SHALL 为 `connections[]` 建成的 `PortPair`（含 mirror 注册的 `TlmUnit` Packet 端口），⛔ SHALL NOT 含代码级转发边。

边的**两端** SHALL 均为 `TlmUnitPacketPort*`；任一端解析为裸 `MasterPort` / `SlavePort` SHALL 为**硬错误**（端口级类型判定，落在**端点解析/分类阶段** —— L1 直连与 exposed 路径均覆盖；该判定是**新增**能力）。模块级平面归属 SHALL 复用 `classify_endpoint`。

命中环 SHALL 为**硬错误**并在 stderr 输出**环路径的节点序列**。检测 SHALL 扫描 `port_pairs_` **全量**且 SHALL 可在 Step 9 之后重跑（以覆盖装配后新增的 pair）。

环检测判据 SHALL 抽为 `public static` **纯函数**（边表 → 环路径或空）：同输入两次调用结果相同，且边表 SHALL NOT 被修改（`const` 入参）。环路径 SHALL 以内部节点标识序列表示，节点名解析 SHALL 由调用方完成。

#### Scenario: PPR-13 —— 跨实例环

- **WHEN** `connections[]` 在**同一方向子图**内形成 `A → B → A`
- **THEN** 装配 SHALL 硬错误，stderr SHALL 含节点序列（如 `A -> B -> A`）
- **AND** SHALL NOT 无界递归至栈溢出

#### Scenario: PPR-14 —— 自环与嵌套层内环

- **WHEN** ① `u.p_out -> u.p_in`；② 嵌套壳的内层 factory 内各自成环
- **THEN** 两形态 SHALL 均为硬错误
- **AND** 嵌套场景 SHALL 在**每一层** factory 各跑一次检测（⛔ 只跑最外层）

#### Scenario: PPR-16 —— 合法双向单元对装配成功

- **WHEN** A 的 `req_out`（方向 `Request`）→ M 的 `req_in`，M 的 `resp_out`（方向 `Response`）→ A 的 `resp_in`
- **THEN** `instantiateAll` SHALL 返回成功，stderr SHALL NOT 含环字样
- **AND** 该双向对 SHALL NOT 被合成 `A → M → A` 的同向环（两方向分属不同子图）

#### Scenario: PPR-17 —— 端口级类型判定（裸端口 ⇒ 硬错误）

- **WHEN** `TlmUnit` 派生类经 `mirrorExistingDownstreamPort` 注册**裸 `MasterPort`**（非 `TlmUnitPacketPort*`），并被 `connections[]` 连接到**非 `TlmUnit` 模块**的端口
- **THEN** 装配 SHALL 硬错误
- **AND** 该错误 SHALL 在**端点解析/分类阶段**产生（⛔ 不得只在环检测的图构造处判定 —— 另一端非 `TlmUnit` 时不进图，会漏报）

#### Scenario: PPR-18 —— 两方向子图各含一环

- **WHEN** 合成边表形成**两个互不相交的方向子图**，每个各含一个 2-环
- **THEN** 装配 SHALL **分别**报出两个环路径（⛔ 不得合并判环后只报一个）

### Requirement: tlm-unit-wildcard-exclusion

`group:` 或通配展开后产生的 **`TlmUnit` 实例裸名** SHALL 为硬错误；⛔ SHALL NOT 落 `add{Up,Down}streamPort` 默认端口分支、⛔ SHALL NOT 被静默 `continue`。

#### Scenario: PPR-15 —— 通配展开含 TlmUnit 即拒

- **WHEN** `connections[]` 使用 `group:g0` 且 `g0` 含 `TlmUnit` 实例
- **THEN** 装配 SHALL 硬错误并指名该实例
- **AND** SHALL NOT 为其新建默认端口
