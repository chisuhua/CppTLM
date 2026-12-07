# port-manager-ownership Specification

## Purpose

定义 `PortManager` 的端口所有权模型：自建端口（`add{Up,Down}streamPort`）由本类唯一持有并随其析构释放，mirror 端口（`mirrorExisting*`）仍由外部拥有。该能力把「属主唯一」升为编译期事实（拷贝/移动删除），并给出可判定的所有权不变量与 teardown 纪律。

## Requirements

### Requirement: port-manager-owns-self-built-ports

`PortManager` SHALL 唯一拥有由 `add{Up,Down}streamPort` 创建的端口对象，并在其析构时释放这些对象。

- 属主容器 SHALL 为 `std::vector<std::unique_ptr<SlavePort>>` / `std::vector<std::unique_ptr<MasterPort>>`（元素类型为**基类**）—— 因 `add*Port` 是模板方法，`UpstreamPort<Owner>` 实例在类作用域不可用，而 `SimplePort` 有虚析构 ⇒ 类型擦除删除安全。
- `PortManager` SHALL NOT 可拷贝、可移动（`= delete`）⇒ 「属主唯一」成为编译期事实。
- 端口寿命 SHALL 等于属主 `SimObject` 的 `port_manager` 成员寿命（晚于 `~SimModule` 体、在 `SimObject` 成员析构阶段释放）；嵌套模块端口随其 `internal_factory` 先于外层端口死亡。

#### Scenario: 自建端口随属主析构释放

- **WHEN** 构造 `PortManager pm`，调用 `pm.addUpstreamPort(owner, {4})` 与 `pm.addDownstreamPort(owner, {4})`，随后 `pm` 出作用域
- **THEN** 两个端口对象 SHALL 已释放，且 ASan/LSan 报告 SHALL 为 0 泄漏

#### Scenario: 跨 Owner 模板实参共存

- **WHEN** 同一 `PortManager` 依次 `addUpstreamPort<OwnerA>` 与 `addUpstreamPort<OwnerB>`（模板实参不同），随后析构
- **THEN** 两个端口 SHALL 均被释放且 SHALL 为 0 泄漏（属主元素类型为基类 ⇒ 可容纳不同 `Owner` 的端口）

#### Scenario: 拷贝与移动被编译期拒绝

- **WHEN** 对 `PortManager` 求值 `std::is_copy_constructible_v` / `std::is_move_constructible_v`
- **THEN** 两者 SHALL 均为 `false`

### Requirement: port-manager-view-owner-same-order

`PortManager` 的只读视图 SHALL 与属主容器同长同序，且公开 getter 的 `id` 语义 SHALL NOT 变更。

- 视图（既有 `std::vector<SlavePort*>` / `std::vector<MasterPort*>`）SHALL 仅由 `add{Up,Down}streamPort` 写入（两者为 `private`）⇒ 属主集合与视图集合恒等。
- 对每个 `i`，SHALL 满足 `view[i] == owner[i].get()`；对每个有效 `id`，`getUpstreamPort(id)` / `getDownstreamPort(id)` SHALL 返回同一个指针（非同一逻辑项）。
- `get{Up,Down}streamPorts()` / `get{Up,Down}streamPort(id)` 的签名 SHALL NOT 变更（`include/utils/topology_dumper.hh` 与 6 个 `add*Port` 调用点零 diff）。

#### Scenario: 视图与属主逐位地址相等

- **WHEN** 注册若干端口后比对 `getUpstreamPorts()[i]` 与属主容器第 `i` 项
- **THEN** 两者 SHALL 为同一地址；且 `getUpstreamPort(i)` 返回的指针 SHALL 与之一致

#### Scenario: 同标签重复注册两个对象都存活

- **WHEN** `addUpstreamPort(o, {4}, "p")` 被调用两次
- **THEN** 两个对象 SHALL 均存活（0 泄漏），`getUpstreamPort("p")` SHALL 返回第二个，`getUpstreamPort(0)` SHALL 返回第一个 ⇒ `id` 索引 SHALL NOT 漂移（⛔ 不得通过缩短 vector 实现去重）

### Requirement: port-manager-non-owning-mirror

由 `mirrorExisting{Downstream,Upstream}Port` 注册的端口 SHALL 由外部拥有；`PortManager` 析构 SHALL NOT 释放它们。

- mirror 面 SHALL 只写 `label→map`，SHALL NOT 创建对象，SHALL NOT 进入视图 vector。
- `port_manager.hh` 中「非拥有型注册表」的陈述 SHALL 限定为「**仅就 mirror 面成立**」；自建端口由本类持有。
- label map（`upstream_map` / `downstream_map`）SHALL 是查找索引、SHALL NOT 参与所有权；其基数与视图 vector 基数 SHALL NOT 被断言为相等或不等。

#### Scenario: 外部属主在 PortManager 析构后仍可解引用

- **WHEN** 外部以 `std::unique_ptr<UpstreamPort<X>>` 持有端口并经 `mirrorExistingUpstreamPort` 注册，随后 `PortManager` 析构
- **THEN** 外部属主 SHALL 仍可安全解引用该端口，且 SHALL NOT 出现 use-after-free 或 double-free

#### Scenario: 模块析构后禁解引用其端口

- **WHEN** 某 `SimModule` 已析构
- **THEN** 代码 SHALL NOT 解引用其端口的 `PortPair` 或对端 `SimplePort*`（teardown 顺序为显式不变量，由静态判据与 teardown 测试共同把守）
