## ADDED Requirements

### Requirement: tlm-unit-root-cycle-detection

TlmUnit 端口粒度根级全树环检测 SHALL 满足以下场景约束（ADR-X.25 / doc20 §8 为契约真源）。

#### Scenario: ROOT-CYCLE-01 —— WHEN 跨层 TlmUnit 连接或已登记 C++ 逻辑转发边在 Long/Response 子图闭合成环；或合法多跳

- **WHEN** 跨层 TlmUnit 连接或已登记 C++ 逻辑转发边在 Long/Response 子图闭合成环；或合法多跳转发链
- **THEN** 跨层环/真自环硬错误（两桶分别报 witness，含完整跨层端口路径）；合法转发链与独立多通道不误拒

#### Scenario: ROOT-CYCLE-02 —— WHEN 同一 factory 二次 instantiateAll 或装配中途失败

- **WHEN** 同一 factory 二次 instantiateAll 或装配中途失败
- **THEN** AssemblyContext 端口粒度边按 (owner, generation) 归属并在入口/失败时按代清理，不产生上一代残留边假阳性

## MODIFIED Requirements

### Requirement: tlm-unit-assembly-cycle-detection

装配期 SHALL 对解析为 `TlmUnit` Packet 端点的图做**按方向子图分别进行**的环检测：方向 SHALL 来自端口的**显式连接模式声明**（canonical 声明 → Request/Response 两桶各一条双向边；legacy 声明 → 按 `PacketDirection` 单边入桶；未声明/双标 SHALL 为装配期硬错误，⛔ 不得静默丢边），⛔ SHALL NOT 来自 JSON 键或 `getName()` 后缀。判环节点 SHALL 为**端口粒度**稳定键 `(unit_path, port_label)`（⛔ 按 `SimObject*` 实例折叠）；边 SHALL 为 `connections[]` 建成的 `PortPair`（含 mirror 注册的 `TlmUnit` Packet 端口）+ 已登记的 C++ 逻辑转发边（`in_port→out_port` 入 Request 桶、反向入 Response 桶），仅 ChStream pair SHALL 排除出图（不产生假环）；hook 自建 pair（`collectExternalPairs` 采纳）SHALL 纳入图。端口粒度边 SHALL 按 `(owner, generation)` 写入共享 `AssemblyContext`，`instantiateAll` 入口/失败时按代整批撤销（⛔ 不残留上一代边假阳性）；层内检测 SHALL 保留为提前失败，跨层环 SHALL 由自建域根 factory 全树汇总收口（⛔ 按 `host_ == nullptr` 猜根）。

边的**两端** SHALL 均为 `TlmUnitPacketPort*`；任一端解析为裸 `MasterPort` / `SlavePort` SHALL 为**硬错误**（端口级类型判定，落在**端点解析/分类阶段** —— L1 直连与 exposed 路径均覆盖）。模块级平面归属 SHALL 复用 `classify_endpoint`。

命中环 SHALL 为**硬错误**并在 stderr 输出**环路径的节点序列**（含完整跨层端口路径；两桶分别检查、各至多报一个 witness；同输入同结果）。环检测判据 SHALL 抽为 `public static` **纯函数**（边表 → 环路径或空）：同输入两次调用结果相同，且边表 SHALL NOT 被修改（`const` 入参）。非 TlmUnit 旧路径 SHALL 零回归。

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
