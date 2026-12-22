## MODIFIED Requirements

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
