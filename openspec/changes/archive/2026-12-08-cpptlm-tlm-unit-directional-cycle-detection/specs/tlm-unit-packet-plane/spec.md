## MODIFIED Requirements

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
