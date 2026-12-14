## MODIFIED Requirements

### Requirement: tlm-unit-leaf-adapter-registration

由 `TlmUnit` 实例的 `internal_factory` **直接装配的本层** `ChStreamModuleBase` 实例，其类型未注册 `ChStreamAdapterFactory` 时，装配 SHALL 硬错误（⛔ Release 下静默且仍返回 true）。`host_ == nullptr`（顶层）或宿主为非 `TlmUnit` 的 factory（含嵌套非 `TlmUnit` 容器）维持既有 `DPRINTF + continue` 行为（零新增报错）。

#### Scenario: 缺失 leaf adapter 硬错误

- **WHEN** 装配一个由 `TlmUnit` 直接装配的本层 leaf、其类型未注册 adapter 的拓扑
- **THEN** 装配 SHALL 硬错误（变异：还原「DPRINTF + continue」⇒ 必红）

### Requirement: tlm-unit-cross-layer-name-uniqueness

跨层同名实例本身 SHALL NOT 触发硬错误。当任一 `group:` 连接的 src/dst 解析结果命中**本次装配**收集的歧义名（同名**实例名**出现于不同来源：顶层 / 不同直属子树根）时，装配 SHALL 硬错误（`group:` 连接 SHALL NOT 跨壳错连）。`group:` 命中判定 SHALL 在 `exclude` 过滤**前**进行（resolve 结果未过滤即判）。未被 `group:` 引用的兄弟子树同名 SHALL NOT 仅因同名而报错（既有配置零新增报错）。`host_ == nullptr`（顶层 factory）与宿主为非 `TlmUnit` 的 factory（含嵌套非 `TlmUnit` 容器）维持既有行为（零新增报错）。

#### Scenario: 跨壳同名实例硬错误

- **WHEN** 两个壳内各有一个同名 leaf，且 `group:` 连接命中该名
- **THEN** 装配 SHALL 硬错误；既有配置 SHALL 零新增报错（同批取证）

#### Scenario: 歧义名未被 group: 引用 ⇒ 不报错

- **WHEN** 两个壳内各有一个同名 leaf，但无任何 `group:` 连接引用该名（兄弟子树重名惯例）
- **THEN** 装配 SHALL NOT 报错（零回归）

#### Scenario: 歧义名集合口径（同名 + 不同来源）

- **WHEN** 装配树内某一实例名出现于**不同来源**（顶层 / 不同直属子树根）；候选集含模块实例名与对象实例名
- **THEN** 该名 SHALL 被登记为歧义（命中它的 `group:` 连接 SHALL 硬错误）；**同一子树根下的同名兄弟 SHALL NOT** 视为歧义（该形态的跨壳错连未被关闭 ⇒ 归 `ADR-X.23` F-14 另立载体）；本 requirement **不再断言**实例名全局唯一（标题沿用历史名）
