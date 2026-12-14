## MODIFIED Requirements

### Requirement: tlm-unit-cross-layer-name-uniqueness

跨层同名实例本身 SHALL NOT 触发硬错误。当任一 `group:` 连接的 src/dst 解析结果命中**本次装配**收集的歧义名（同一名字对应 ≥2 个不同来源）时，装配 SHALL 硬错误。候选集 = 本次装配子树（当前 factory 本层 + 其后代 internal factory）内任一工厂条目的**实例名**，**不区分动态类型**；来源 = `LOCAL(F)` 或 `ROOT(r)`（`r` 的后代实例，不含 `r` 自身）；同名实例**不阻断**其子树遍历。`group:` 命中判定 SHALL 在 `exclude` 过滤**前**进行（resolve 结果未过滤即判；dotted 成员按**实例名部分**命中；wildcard 展开名同样检查）。未被 `group:` 引用的兄弟子树同名 SHALL NOT 仅因同名而报错（既有配置零新增报错）。本条**不**建立实例名全局唯一性，亦**不**保证跨 factory / 跨装配的 `group:` 解析正确。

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
