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

外部 Packet 端口 SHALL 由 `TlmUnitPacketPort`（initiator / target 两个方向）承载，且 SHALL 是 `MasterPort` / `SlavePort` 的薄子类；SHALL NOT 继承 `ChStreamModuleBase`、SHALL NOT 走 `StreamAdapter`。端口层 SHALL **只负责投递 + 所有权**（细则见 PPR-02）；边界校验 SHALL 有**唯一入口** = codec 的 `decode_external_request` / `decode_external_response`（固定顺序与 `payload_type` 规则见 PPR-19）。`TlmUnit` 端点标签 SHALL 非空且 SHALL NOT 为纯数字（与 Step 7b 数字索引语法消歧）。

#### Scenario: PPR-02 —— 端口族与边界校验

- **WHEN** 编译期检查 `TlmUnitPacketPort`
- **THEN** `static_assert(std::is_base_of<MasterPort, TlmUnitPacketPortInitiator>)` 与 target 侧对称断言 SHALL 成立
- **AND** ⛔ SHALL NOT 存在第三端口族
- **AND** 端口 `send` / `recv` SHALL NOT 调用 payload / `TxnBlock` / 方向 / `payload_type` 校验（校验在 codec 解码入口）
- **AND** 端口层 SHALL **只负责投递 + 所有权**（`send` clone 副本、恒消费原包、投递失败 `check_send_result` fail-loud；`recvReq` / `recvResp` 入队即转移所有权），⛔ SHALL NOT 在端口层做 payload / `TxnBlock` / 方向 / `payload_type` 校验

#### Scenario: PPR-03 —— 纯数字标签即硬错误

- **WHEN** 一条 `connections[]` 引用 `unit.0`（`unit` 为 `TlmUnit`）
- **THEN** 装配 SHALL fail-loud 为硬错误（`connection_failed=true` + stderr + `instantiateAll` 返回 false）
- **AND** SHALL NOT 被解释为 Step 7b 的 ChStream 端口索引

#### Scenario: PPR-19 —— payload_type 未注册即拒绝

- **WHEN** `decode_external_request` / `decode_external_response` 收到 `type_id` 未在 `payload_type_registry` 注册的包
- **THEN** SHALL 抛 `TlmUnitBoundaryError` 且消息含「payload_type」与该 `type_id` 数值；SHALL NOT 抛「缺失 payload」或「缺失 TxnBlock」类消息
- **AND** 校验顺序 SHALL 满足：空包 → 事务类型 → payload 存在性 → 方向 → `TxnBlock` 身份 → `payload_type`
- **AND** 固定顺序 SHALL 为 **空包 → 事务类型 → payload 存在性 → 方向（`require_direction`）→ `TxnBlock` 身份（handle != 0）→ `payload_type` 已注册 → `validate_block`**（`nullptr` 检查为第 1 序；类型先于 payload 防止 credit 包被「缺失 payload」截胡；方向先于身份防止方向错的包推进水位）
- **AND** `payload_type` 校验 SHALL 判定 `TxnBlock.type_id` ∈ `payload_type_registry` 的已注册集合（⛔ 不引入「未注册哨兵值」，合法区间为 0..255 全域），未注册 SHALL 抛 `TlmUnitBoundaryError`（消息含「payload_type」与 `type_id` 数值，⛔ 不得抛「缺失 payload」或「缺失 TxnBlock」类消息）；`TxnBlock` 身份缺失 SHALL 先于 `payload_type` 报出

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

端口声明 SHALL 为类型级 C++ 声明 + `mirrorExisting{Downstream,Upstream}Port` 注册；⛔ SHALL NOT 用 `add{Up,Down}streamPort` 新建端口、⛔ SHALL NOT 新增 `packet_ports` JSON 键。Step 7c SHALL 对 `TlmUnit` 端点分流：宿主 exposed 子 `TlmUnit` 端口、双 exposed 子 `TlmUnit` 互连 SHALL 走 Packet 接线，且分流 SHALL 先于 Step 7c 硬错误 ④/⑤。TlmUnit Packet 平面的端点解析（含 `outputs`/`inputs` 递归别名）SHALL 由唯一递归端点解析器支持任意深度，解析深度上限 SHALL 为固定常数 `kMaxTlmResolveDepth=32`，超限 SHALL 为硬错误且消息 SHALL 含「深度上限」；非 TlmUnit 既有 exposed 引用深度上限（单层）SHALL 保持不变，超限 SHALL 为硬错误且消息 SHALL 含「层数上限」。

#### Scenario: PPR-11 —— exposed ↔ exposed 成功

- **WHEN** `hostA.ext ↔ hostB.ext`（两侧均为声明过的 exposed 标签，均指向子 `TlmUnit` 端口）
- **THEN** 装配 SHALL 成功（不落四后缀 / 顶层对端规则、不触发硬错误⑤）

#### Scenario: PPR-12 —— 超出层数上限显式拒绝

- **WHEN** ① 非 TlmUnit 既有 exposed 引用深度超过单层上限；或 ② TlmUnit Packet 平面递归解析/别名深度超过固定常数上限
- **THEN** ① 装配 SHALL 硬错误，且 stderr SHALL 含「层数上限」字样；② 装配 SHALL 硬错误，且 stderr SHALL 含「深度上限」字样
- **AND** ⛔ SHALL NOT 静默按单层解释；TlmUnit Packet 平面内 2~3 层全路径与递归别名合法解析并成功接线，非 TlmUnit 端点 `WARN+continue`/wildcard 零回归

### Requirement: tlm-unit-assembly-cycle-detection

装配期 SHALL 对解析为 `TlmUnit` Packet 端点的图做**按方向子图分别进行**的环检测（方向、节点、边与按代撤销细则见 PPR-20）。命中环 SHALL 为**硬错误**并在 stderr 输出**环路径的节点序列**；判据 SHALL 抽为 `public static` **纯函数**；非 TlmUnit 旧路径 SHALL 零回归。

#### Scenario: PPR-13 —— 跨实例环

- **WHEN** `connections[]` 在**同一方向子图**内形成 `A → B → A`（含跨层 TlmUnit 连接或已登记逻辑转发边闭合）
- **THEN** 装配 SHALL 硬错误，stderr SHALL 含节点序列（完整跨层端口路径）
- **AND** SHALL NOT 无界递归至栈溢出

#### Scenario: PPR-14 —— 自环与嵌套层内环

- **WHEN** ① `u.p_out -> u.p_in`；② 嵌套壳的内层 factory 内各自成环；③ 同一 factory 二次 `instantiateAll` 或装配中途失败后重装配
- **THEN** ①② 两形态 SHALL 均为硬错误（嵌套场景在每一层 factory 各跑一次检测 + 根 factory 全树收口）
- **AND** ③ 旧代端口粒度边 SHALL 按 `(owner, generation)` 撤销，不产生上一代残留边假阳性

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

#### Scenario: PPR-20 —— 方向子图 / 节点 / 边 / 按代撤销细部判据

- **WHEN** 装配期对 `TlmUnit` Packet 端点图做环检测（canonical / legacy / 未声明或双标；嵌套层内与跨层；二次 `instantiateAll` 或失败后重装配）
- **THEN** 方向 SHALL 来自端口的**显式连接模式声明**（canonical 声明 → Request/Response 两桶各一条双向边；legacy 声明 → 按 `PacketDirection` 单边入桶；未声明/双标 SHALL 为装配期硬错误，⛔ 不得静默丢边），⛔ SHALL NOT 来自 JSON 键或 `getName()` 后缀
- **AND** 判环节点 SHALL 为**端口粒度**稳定键 `(unit_path, port_label)`（⛔ 按 `SimObject*` 实例折叠）；边 SHALL 为 `connections[]` 建成的 `PortPair`（含 mirror 注册的 `TlmUnit` Packet 端口）+ 已登记的 C++ 逻辑转发边（`in_port→out_port` 入 Request 桶、反向入 Response 桶），仅 ChStream pair SHALL 排除出图（不产生假环）；hook 自建 pair（`collectExternalPairs` 采纳）SHALL 纳入图
- **AND** 端口粒度边 SHALL 按 `(owner, generation)` 写入共享 `AssemblyContext`，`instantiateAll` 入口/失败时按代整批撤销（⛔ 不残留上一代边假阳性）；层内检测 SHALL 保留为提前失败，跨层环 SHALL 由自建域根 factory 全树汇总收口（⛔ 按 `host_ == nullptr` 猜根）
- **AND** 边的**两端** SHALL 均为 `TlmUnitPacketPort*`；任一端解析为裸 `MasterPort` / `SlavePort` SHALL 为**硬错误**（端口级类型判定，落在**端点解析/分类阶段** —— L1 直连与 exposed 路径均覆盖）。模块级平面归属 SHALL 复用 `classify_endpoint`
- **AND** 命中环 SHALL 为**硬错误**并在 stderr 输出**环路径的节点序列**（含完整跨层端口路径；两桶分别检查、各至多报一个 witness；同输入同结果）
- **AND** 环检测判据 SHALL 抽为 `public static` **纯函数**（边表 → 环路径或空）：同输入两次调用结果相同，且边表 SHALL NOT 被修改（`const` 入参）

### Requirement: tlm-unit-wildcard-exclusion

`group:` 或通配展开后产生的 **`TlmUnit` 实例裸名** SHALL 为硬错误；⛔ SHALL NOT 落 `add{Up,Down}streamPort` 默认端口分支、⛔ SHALL NOT 被静默 `continue`。

#### Scenario: PPR-15 —— 通配展开含 TlmUnit 即拒

- **WHEN** `connections[]` 使用 `group:g0` 且 `g0` 含 `TlmUnit` 实例
- **THEN** 装配 SHALL 硬错误并指名该实例
- **AND** SHALL NOT 为其新建默认端口

### Requirement: tlm-unit-general-resolver

TlmUnit 通用端口契约与唯一递归端点解析器 SHALL 满足以下场景约束（ADR-X.25 / doc20 §8 为契约真源）。

#### Scenario: RESOLVER-01 —— WHEN TlmUnit 声明多个 Initiator/Target 端口并显式声明 canonical 或 legac

- **WHEN** TlmUnit 声明多个 Initiator/Target 端口并显式声明 canonical 或 legacy 连接模式（仅 Initiator 单端）
- **THEN** JSON connections 按 inst.port 装配成功；未声明模式/双标/角色写反硬错误；非 TlmUnit 既有数字索引（如 xbar.0）与 WARN+continue 零回归

#### Scenario: RESOLVER-02 —— WHEN 2~3 层 TlmUnit 嵌套并通过全路径或 outputs/inputs 递归别名连接，或路径非法（缺失/

- **WHEN** 2~3 层 TlmUnit 嵌套并通过全路径或 outputs/inputs 递归别名连接，或路径非法（缺失/含点/别名循环/超深度）
- **THEN** 合法路径与别名解析到最终 TlmUnitPacketPort 成功连接；非法路径硬错误并输出完整路径与最小字段集

### Requirement: tlm-unit-root-cycle-detection

TlmUnit 端口粒度根级全树环检测 SHALL 满足以下场景约束（ADR-X.25 / doc20 §8 为契约真源）。

#### Scenario: ROOT-CYCLE-01 —— WHEN 跨层 TlmUnit 连接或已登记 C++ 逻辑转发边在 Long/Response 子图闭合成环；或合法多跳

- **WHEN** 跨层 TlmUnit 连接或已登记 C++ 逻辑转发边在 Long/Response 子图闭合成环；或合法多跳转发链
- **THEN** 跨层环/真自环硬错误（两桶分别报 witness，含完整跨层端口路径）；合法转发链与独立多通道不误拒

#### Scenario: ROOT-CYCLE-02 —— WHEN 同一 factory 二次 instantiateAll 或装配中途失败

- **WHEN** 同一 factory 二次 instantiateAll 或装配中途失败
- **THEN** AssemblyContext 端口粒度边按 (owner, generation) 归属并在入口/失败时按代清理，不产生上一代残留边假阳性

### Requirement: tlm-unit-typical-modules

TlmUnit 典型逻辑模块参考实现（L0~L3） SHALL 满足以下场景约束（ADR-X.25 / doc20 §8 为契约真源）。

#### Scenario: TYPICAL-MODULES-01 —— WHEN 以自定义 TlmUnit 参考实现构建透传/变换（L0）、分流/汇合（L1）、仲裁/交叉开关与有状态自发事务（

- **WHEN** 以自定义 TlmUnit 参考实现构建透传/变换（L0）、分流/汇合（L1）、仲裁/交叉开关与有状态自发事务（L2）
- **THEN** 各自正负例与逐字段断言通过，多路无串扰、冲突 fail-loud、自发事务账本回收基线

#### Scenario: TYPICAL-MODULES-02 —— WHEN 构建 2~3 层层次化多 bank 系统（蓝图与同类多实例均覆盖）

- **WHEN** 构建 2~3 层层次化多 bank 系统（蓝图与同类多实例均覆盖）
- **THEN** 各 bank 独立、每 bank 独立 do_reset、环/别名负例硬错误、参考实现可编译且不注册生产注册表

### Requirement: tlm-unit-e2e-scenarios

TlmUnit 端到端协同示例与横向门禁 SHALL 满足以下场景约束（ADR-X.25 / doc20 §8 为契约真源）。

#### Scenario: E2E-SCENARIOS-01 —— WHEN 读写事务发生模块 -> 透传 -> 内存接收模块组成最小链，或组成多入口并发读写拓扑

- **WHEN** 读写事务发生模块 -> 透传 -> 内存接收模块组成最小链，或组成多入口并发读写拓扑
- **THEN** 先写后读逐字段逐项断言通过，同 tick 重入与乱序响应按 handle 回正确来源、互不串扰、冲突 fail-loud、账本/池回基线

#### Scenario: E2E-SCENARIOS-02 —— WHEN 层次化多 bank 端到端系统与全量横向门禁（V25-9/V25-10）

- **WHEN** 层次化多 bank 端到端系统与全量横向门禁（V25-9/V25-10）
- **THEN** 跨层读写正确、bank 独立、Bundle 不越壳、latency!=0 硬错误、冻结面/23 ABI/tlm_unit_codec.hh 零 diff、--list-types 快照一致

### Requirement: tlm-unit-packet-reset

`TlmUnitPacketPort{Initiator,Target}::clearPending()` SHALL 释放入向队列内全部 Packet 并返回释放条数（空队列返 0、重复调用幂等）；端口析构 SHALL 调用 `clearPending()`。`TlmUnit::do_reset` SHALL 经 `PortManager::forEachMirroredPort` 对镜像的 TlmUnit Packet 端口统一 `clearPending()` 后再 `clearLocalTxns()`；`cleanupRootSubtree` SHALL 递归清理（带深度上限）；`cleanupRootLocalTxns()` SHALL 清理活跃本地条目并回基线。

#### Scenario: RESET-01 —— clearPending 释放队列（幂等/析构/池基线）

- **WHEN** `TlmUnitPacketPortInitiator/Target` 的入向队列为空，或投递 N 条 Packet 后调用 `clearPending()`，或端口对象析构（投递后直接析构）
- **THEN** 空队列 `clearPending()` SHALL 返回 0；投递 N 条后 SHALL 返回 N 且队列清空、全部 Packet 释放到 `PacketPool`（`current_usage()` 回 delta 基线）；再次调用 SHALL 返回 0（幂等）；端口析构 SHALL 调用 `clearPending()`（投递后析构 ⇒ 池回基线，无泄漏）

#### Scenario: RESET-02 —— TlmUnit::do_reset 经 PortManager 只读遍历统一排空镜像端口

- **WHEN** 任意 `TlmUnit` 子类（经 `mirrorExisting*Port` 注册的 TlmUnit Packet 端口，含未使用 helper 的既有子类与 `poc::`）执行 `do_reset`，或 `PortManager::forEachMirroredPort` 被调用，或 `cleanupRootSubtree` 清理 ≥3 层拆分树，或 `cleanupRootLocalTxns` 清理活跃本地条目
- **THEN** `do_reset` SHALL 通过 `PortManager::forEachMirroredPort` 遍历镜像端口，对 `TlmUnitPacketPortInitiator`/`TlmUnitPacketPortTarget` 调 `clearPending()` 后再 `clearLocalTxns()`（零迁移要求：未用 helper 的既有子类端口队列同样被排空）；`forEachMirroredPort` SHALL 为只读非拥有遍历（不修改/不删除 PortManager map，违不变量 #6 的释放清单禁令不成立）；`cleanupRootSubtree` SHALL 递归清理全部层级（深度上限 64）且无幽灵项；`cleanupRootLocalTxns()` SHALL 清理活跃本地条目对应全局子树并回账本基线
