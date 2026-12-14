# cpptlm-port-manager-ownership-lifetime · Design

> 决策真源 = `docs/adr/ADR-X.23-tlm-unit-port-ownership-lifecycle.md`（D1~D8）。本文只记录**实现选择**，不重述决策。

## 1. 归属模型（D1/D2）

**双容器**：`upstream_owner_` / `downstream_owner_`（`std::vector<std::unique_ptr<SlavePort|MasterPort>>`）为属主；既有 `upstream_ports` / `downstream_ports`（裸指针 vector）降为**只读视图**。

**为什么元素类型是基类而不是 `UpstreamPort<Owner>`**：`addUpstreamPort` 是模板方法，`UpstreamPort<Owner>` 的具现化发生在成员函数模板实例化点 —— 类作用域拿不到该类型，无法声明成员容器。`SlavePort` / `MasterPort` 均有 `virtual ~...() = default` ⇒ `unique_ptr<基类>` 删除安全，且天然支持同一 `PortManager` 持有不同 `Owner` 的端口（AC-12）。

**为什么保留裸指针视图**：`getUpstreamPorts()` / `getDownstreamPorts()` 返回 `const std::vector<T*>&`，被 `topology_dumper.hh` 与 `module_factory.cc` 的 6 个调用点直接消费。改成 `unique_ptr` 容器会让 6 处调用点全部改类型 ⇒ 违反 AC-6「零 diff」。视图与属主同长同序（`view[i] == owner[i].get()`），由 `add*Port` 同时 push 保证。

**`= delete` 的取舍**：拷贝/移动删除使「属主唯一」成为编译期事实（AC-7）。全仓无按值复制 `PortManager` 的用法（全部经 `getPortManager()` 返回引用），因此零破坏。

## 2. 寿命边界（D4）

`PortManager` 现在有**隐式析构**（编译器生成的：析构两个 `unique_ptr` 容器）。`SimObject::port_manager` 是 `std::unique_ptr<PortManager>` ⇒ 释放发生在 `SimObject` 的**成员析构阶段**（`~SimObject` 体之后），因此端口寿命 = `port_manager` 成员寿命（不变量 3）。

⚠️ **新增失败模式 = UAF（而非泄漏）**：这是本 change 的核心权衡。兜底 = AC-9 的静态判据（析构函数体内禁解引用端口）+ AC-13 的 teardown 顺序测试。

## 3. mirror 面（D5）

`mirrorExisting{Down,Up}streamPort` 保持原样：只写 label map、不 new、不入 owner 容器。注释改写为「非拥有**仅就 mirror 面**成立」，与 `include/core/AGENTS.md` 的登记一致。

**map 与 vector 无等长保证**（不变量 6）：标签为空时只入 vector 不入 map；mirror 只入 map 不入 vector。因此 ⛔ 不得以 map 基数断言所有权集合。

## 4. 自包含（AC-18）

`port_manager.hh` 补 `#include "sim_core.hh"`（`DPRINTF` 宏）与 `<memory>` / `<type_traits>`。

**为什么 `sim_core.hh` 是必需要**：本文件类体内使用 `DPRINTF(VC, ...)`。缺该宏时编译器把它当函数调用，`VC` 被解析为未声明标识符 ⇒ 单文件 `-fsyntax-only` 失败（既有缺陷，本 change 顺带修复）。`sim_core.hh` 只含 `<cstdint>` / `<cinttypes>` ⇒ 引入成本为零。

## 5. 判据的分层（D7）

| 层 | 判据 | 载体 |
|---|---|---|
| 编译期 | AC-7（`= delete`）| `STATIC_REQUIRE` |
| 局部运行期 | AC-11（局部 fixture 0 泄漏）| `[port_manager][ownership][leak]` |
| 结构 | AC-2（视图/属主逐位相等）| `[port_manager][ownership]` |
| 静态 | AC-9（析构体禁解引用）| `scripts/test/port_manager_teardown_check.sh` |
| 全量 | AC-4 / AC-17（分组 + 普查表）| ASan 构建 |

**为什么 AC-11 是主判据**：全量 ASan 跑一次的成本比局部 fixture 高两个数量级，而泄漏的传导路径（`add*Port` → `unique_ptr` 析构）在局部即可完整覆盖。

## 6. 实现顺序

1. 属主容器 + `= delete` + 自包含（Task 1）
2. 局部 fixture 泄漏判据（Task 2）
3. mirror 语义与注释（Task 3）
4. 6 条不变量落盘（Task 4）
5. 同标签语义 + 编译期拒绝（Task 5）
6. teardown 顺序（Task 6）
7. 静态判据 + 反向 fixture（Task 7）
8. 零回归 + 普查表 + 文档登记（Task 8）
