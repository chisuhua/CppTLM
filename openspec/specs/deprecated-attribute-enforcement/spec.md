# deprecated-attribute-enforcement Specification

## Purpose
确保仓内 `[[deprecated]]` 属性写在 `class`/`struct` 关键字**之后**（否则 GCC 静默忽略，`-Wattributes` 仅报 `attribute ignored in declaration`），从而让“已废弃”声明在编译器层真实生效；并以**位置闸 + 行为闸**双常驻闸防回归，同时约束弃用告警的处置只能做**局部化、带理由**的抑制（⛔ 禁止全局关闭）。

## Requirements

### Requirement: deprecated 属性必须写在 class/struct 关键字之后

C++ 中 `[[deprecated]]` 写在 `class` / `struct` 关键字**之前**会被编译器**静默忽略**（GCC `-Wattributes` 报 `attribute ignored in declaration`）⇒ 「已废弃」声明在语言层零强制。本仓 SHALL 把 `[[deprecated]]` 一律写在类关键字**之后**，使弃用成为编译器可判的事实。

#### Scenario: 属性写在 class 之前 ⇒ 编译器忽略 ⇒ 零弃用强制

- **WHEN** 声明形如 `[[deprecated("use X")]] class Foo` 且 TU 内引用 `Foo`
- **THEN** 编译器 SHALL 报 `attribute ignored in declaration`（`-Wattributes`）
- **AND** SHALL **不**产生任何 `-Wdeprecated-declarations` 诊断

#### Scenario: 属性写在 class 之后 ⇒ 编译器采纳 ⇒ 使用点被强制告警

- **WHEN** 声明形如 `class [[deprecated("use X")]] Foo` 且 TU 内引用 `Foo`
- **THEN** 编译器 SHALL 产生 `-Wdeprecated-declarations` 诊断
- **AND** 输出 SHALL **不**含 `attribute ignored in declaration`

#### Scenario: 仓内 3 个已废弃类的属性位置

- **WHEN** 检查 `PcieEndpointTLM`（`include/tlm_legacy/gpu/pcie_endpoint_tlm.h`）、`CoherenceDomain` 与 `DomainRegistry`（`include/core/coherence_domain.hh`）
- **THEN** 三者的 `[[deprecated]]` SHALL 位于类关键字**之后**
- **AND** 三者的**方法签名与实现** SHALL **零变更**（`src/core/coherence_domain.cc` 整体零 diff）

### Requirement: 弃用告警的抑制 SHALL 局部化且带理由

弃用告警的使用点 SHALL **逐条裁决**（仍在承重 / 迁移未完成）；确需保留该引用时 SHALL 用**局部**抑制并附**理由注释**，⛔ 不得以任何**全局**开关关闭 `-Wdeprecated-declarations`。

#### Scenario: 全局关闭弃用告警 ⇒ 判红

- **WHEN** 构建配置（`CMakeLists.txt` / `cmake/` / `test/`）出现 `-Wno-deprecated-declarations`
- **THEN** 闸 SHALL **判红**

#### Scenario: 局部抑制必须附理由注释

- **WHEN** 某 TU 引用已废弃符号且仍需保留该引用
- **THEN** 抑制 SHALL 为**局部**作用域（文件级 `#pragma GCC diagnostic push/ignored/pop` 或等价）
- **AND** SHALL 附**理由注释**（说明该使用点为何仍在承重 / 迁移未完成）

### Requirement: deprecated 写法 SHALL 有常驻双闸（形态面 + 行为面）

`[[deprecated]]` 写法 SHALL 受**两个互补**的常驻闸约束：位置闸（源码**文本形态**面）与行为闸（编译器**实际行为**面）—— 单靠形态闸看不出「写法对但属性未被采纳」。

#### Scenario: 位置闸检出旧写法 ⇒ 判红

- **WHEN** `include/` `src/` `test/` `examples/` 下出现 `[[deprecated(...)]]` 紧跟 `class` / `struct`
- **THEN** `scripts/test/deprecated_attribute_position_check.sh` SHALL **判红**并报出 `file:line`
- **AND** 扫描 SHALL **排除** `external/` 与 `build*/`，并**剥离注释与字符串字面量**

#### Scenario: 位置闸自测（负向可归因）

- **WHEN** 以 `--self-test` 运行位置闸
- **THEN** 旧写法样本 SHALL **被判红**、当前仓形态 SHALL **被判绿**（2/2）

#### Scenario: 行为闸断言属性真生效

- **WHEN** 运行 `scripts/test/deprecated_attribute_effect_check.sh`
- **THEN** 探针 TU（`scripts/test/deprecated_attribute_effect_probe.cc`，`-fsyntax-only`、**不进任何构建目标**）SHALL 对 `PcieEndpointTLM` / `CoherenceDomain` / `DomainRegistry` **各自**产生 `-Wdeprecated-declarations` 诊断
- **AND** 输出 SHALL **不含** `attribute ignored in declaration`
- **AND** 退出码 SHALL为 **0**

#### Scenario: 行为闸的负向判别力（位置错位 ⇒ 判红）

- **WHEN** 构造一份「属性位置错位」的副本供探针编译
- **THEN** 行为闸 SHALL **判红**
- **AND** 诊断形态 SHALL 为 `attribute ignored in declaration` 且弃用诊断为 **0**

#### Scenario: 双闸互补（形态合规但属性未被采纳 ⇒ 判红）

- **WHEN** 源码写法形态合规、但编译器未采纳该属性
- **THEN** 位置闸 SHALL **判绿**（形态面不可见）
- **AND** 行为闸 SHALL **判红**
