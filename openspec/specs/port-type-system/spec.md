# port-type-system Specification

## Purpose
TBD - created by archiving change tgms-phase-3-plus. Update Purpose after archive.

## Requirements

### Requirement: Port role enum

The system SHALL define a PortRole enum with values INITIATOR, TARGET, BI_DIRECTIONAL, NETWORK, and PE to classify port communication directions.

#### Scenario: PortRole enum values present
- **WHEN** a module queries the PortRole of a port
- **THEN** the returned value SHALL be one of: INITIATOR, TARGET, BI_DIRECTIONAL, NETWORK, PE

### Requirement: Bundle type enum

The system SHALL define a BundleType enum with values CACHE_REQ, CACHE_RESP, NOC_FLIT, and GENERIC to classify flit bundle types.

#### Scenario: BundleType enum values present
- **WHEN** a module queries the BundleType of a port
- **THEN** the returned value SHALL be one of: CACHE_REQ, CACHE_RESP, NOC_FLIT, GENERIC

### Requirement: PortSpec static declaration

Each ChStream module SHALL declare its port specifications via a static `get_port_specs()` method returning a vector of PortSpec structs.

#### Scenario: RouterTLM declares 5 ports
- **WHEN** RouterTLM::get_port_specs() is called
- **THEN** it SHALL return vector containing specs for NORTH, EAST, SOUTH, WEST, LOCAL ports, all with role BI_DIRECTIONAL and bundle NOC_FLIT

#### Scenario: NICTLM declares PE and NETWORK ports
- **WHEN** NICTLM::get_port_specs() is called
- **THEN** it SHALL return vector containing spec for PE port (role PE, bundle CACHE_REQ) and NETWORK port (role NETWORK, bundle NOC_FLIT)

### Requirement: Port compatibility matrix

The system SHALL define and enforce a port compatibility matrix governing which port roles can connect to which other roles.

#### Scenario: INITIATOR connects to TARGET
- **WHEN** PortCompatibility::is_compatible(INITIATOR, TARGET) is called
- **THEN** it SHALL return true

#### Scenario: BI_DIRECTIONAL connects to BI_DIRECTIONAL, NETWORK, or PE
- **WHEN** PortCompatibility::is_compatible(BI_DIRECTIONAL, NETWORK) is called
- **THEN** it SHALL return true
- **AND** PortCompatibility::is_compatible(BI_DIRECTIONAL, PE) SHALL return true

#### Scenario: INITIATOR cannot connect to INITIATOR
- **WHEN** PortCompatibility::is_compatible(INITIATOR, INITIATOR) is called
- **THEN** it SHALL return false

### Requirement: Connection validation at bind time

The ModuleFactory SHALL validate port connections using the compatibility matrix before creating PortPairs.

#### Scenario: Valid connection passes validation
- **WHEN** attempting to connect a BI_DIRECTIONAL port to a NETWORK port
- **THEN** validate_connection() SHALL return true

#### Scenario: Invalid connection is rejected
- **WHEN** attempting to connect an INITIATOR port to another INITIATOR port
- **THEN** validate_connection() SHALL return false and print error message

#### Scenario: Bundle type mismatch is detected
- **WHEN** connecting two ports with incompatible BundleTypes and no registered converter
- **THEN** validation SHALL fail with "[BUNDLE ERROR]" message

### Requirement: Step 6 端口双绑守卫（`isBound()` 硬校验）

`ModuleFactory` 在 **Step 6 通用 `connections[]` 路径**创建 `PortPair` 之前 SHALL 对 **两端**（`src_port` 与 `dst_port`）分别调用 `isBound()`。任一端已绑定 SHALL 为**装配期硬错误**：stderr 含「端口已被绑定」与该端侧别（`src` / `dst`）、`connection_failed = true`、`instantiateAll` 返回 false；且 SHALL NOT 创建该 `PortPair`、SHALL NOT 设置链路延迟、SHALL NOT 写入连接去重集合。⛔ SHALL NOT 降级为 warning —— 静默覆盖既有 `PortPair` 仍是缺陷本身。

#### Scenario: 一端已绑定 ⇒ 硬错误终止

- **WHEN** 一条 `connections[]` **经 Step 6** 解析到一个已被既有 `PortPair` 绑定的端口（同一裸名 `src` 被 1→N 展开；或同一带标签端被多次命中**且该端经 Step 6 解析** —— ChStream 的 dotted 端口由 Step 7b 处理、Step 6 里 `getXxxPort(label)` 返回 null，不在此列）
- **THEN** 装配 SHALL fail-loud：stderr 含「端口已被绑定」与 `src` / `dst` 侧别、`connection_failed = true`、`instantiateAll` 返回 false
- **AND** SHALL NOT 静默覆盖既有 `PortPair`

#### Scenario: 同模块不同端口 ⇒ 不误报

- **WHEN** 同一模块的两个**不同**端口各被绑定一次（例如 `a.0 -> x.0` 与 `a.1 -> x.1`，或裸名 N→1 时每条连接各自新建 `dst` 端口）
- **THEN** 装配 SHALL 成功（`instantiateAll` 返回 true）
- **AND** ⛔ 不得因两端属于「同模块」而误判为双绑
