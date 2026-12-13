# module-group-wildcard Specification

## Purpose
TBD - created by archiving change tgms-phase-3-plus. Update Purpose after archive.

## Requirements

### Requirement: Wildcard pattern expansion

The ModuleGroup::resolve() SHALL expand wildcard patterns (using `*` and `?`) against the set of currently registered module instances, returning only the matched instance names rather than the raw pattern strings. 「currently registered module instances」 SHALL be read as **scoped to the current assembly domain**（一次顶层装配及其嵌套子树共享的同一 `AssemblyContext`，见 `Instance registration tracking`）；无工厂可路由时退回进程级默认表（legacy 独立脚本 / 纯静态调用）。同一进程内并存的独立装配 SHALL NOT 通过 wildcard 匹配到对方的实例。

#### Scenario: Single wildcard at end
- **WHEN** ModuleGroup has `define("nics", {"nic_*"})` and instances "nic_0_0", "nic_0_1", "nic_1_0", "nic_1_1" are registered
- **THEN** resolve("group:nics") SHALL return ["nic_0_0", "nic_0_1", "nic_1_0", "nic_1_1"]

#### Scenario: Multiple wildcards in pattern
- **WHEN** ModuleGroup has `define("matching", {"*_0_*"})` and instances "a_0_x", "b_0_y", "c_1_z" are registered
- **THEN** resolve("group:matching") SHALL return ["a_0_x", "b_0_y"]

#### Scenario: Question mark single character wildcard
- **WHEN** ModuleGroup has `define("routes", {"router_?_?"})` and instances "router_0_1", "router_1_2", "router_2_0" are registered
- **THEN** resolve("group:routes") SHALL return ["router_0_1", "router_1_2", "router_2_0"]

#### Scenario: No matches returns empty
- **WHEN** ModuleGroup has `define("empty", {"xyz_*"})` and no instances starting with "xyz_" exist
- **THEN** resolve("group:empty") SHALL return []

#### Scenario: Mixed literal and wildcard patterns
- **WHEN** ModuleGroup has `define("mixed", {"type_a", "type_b_*"})` and instances "type_a", "type_b_0", "type_b_1", "type_c" exist
- **THEN** resolve("group:mixed") SHALL return ["type_a", "type_b_0", "type_b_1"]

#### Scenario: Non-wildcard pattern passes through unchanged
- **WHEN** ModuleGroup has `define("exact", {"specific_name"})` and no wildcard characters present
- **THEN** resolve("group:exact") SHALL return ["specific_name"]

### Requirement: Instance registration tracking

The ModuleGroup SHALL maintain a registry of registered module instances accessible during wildcard resolution. The registry SHALL be **scoped to the current assembly domain**：每条**实例**登记带 `owner`（工厂稳定序号）与 `generation`（每次装配自增）归属；**组定义同样带** `(owner, generation)` 归属，但组在域内按**组名单键**存储（同名组**后定义者覆盖**先定义者，与既有语义一致），并据此按 owner 精确清理。同一进程内并存的独立装配 SHALL NOT 看见对方的实例或组定义；`~ModuleFactory` SHALL 只清理**本 owner** 的登记与组定义（⛔ 不做全域清）。无工厂可路由时 SHALL 退回进程级默认表（legacy 行为）。

#### Scenario: New instance registration affects subsequent resolve
- **WHEN** ModuleGroup has `define("dynamic", {"dyn_*"})`, resolve is called with only "dyn_0" registered, then "dyn_1" is registered, and resolve is called again
- **THEN** first resolve returns ["dyn_0"] and second resolve returns ["dyn_0", "dyn_1"]

#### Scenario: Instance removal does not affect already-resolved groups
- **WHEN** ModuleGroup has `define("persistent", {"perm_*"})` and resolve returns ["perm_0", "perm_1"]; then "perm_0" is removed
- **THEN** the previously returned list remains valid; subsequent resolve call returns ["perm_1"]

#### Scenario: Independent assemblies are isolated
- **WHEN** two independent assembly domains coexist in one process, each registers an instance with the same name `dup` plus its own unique instance, and each defines a group `all` with member `*`
- **THEN** each domain's `resolve("group:all")` SHALL contain only its own instances, and neither domain SHALL report a conflict against the other
