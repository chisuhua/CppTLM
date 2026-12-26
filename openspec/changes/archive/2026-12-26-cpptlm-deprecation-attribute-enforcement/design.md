# Design: cpptlm-deprecation-attribute-enforcement

> 关联：proposal.md（判据真源）· 计划 `.rddf/plans/cpptlm-deprecation-attribute-enforcement.md`
> 架构依据：ADR-DGPU-08 §2.3（ABI 冻结面）· ADR-CEP-07A IC1（CoherenceDomain/DomainRegistry 退役）· ADR-GOV-01

## §1 目标与范围

仅让既有「已废弃」声明在编译器层生效：

1. 3 处 `[[deprecated]]` 属性位置修正（`[[...]] class X` → `class [[...]] X`）——C++ 属性语法要求属性跟在被修饰实体声明之后。
2. 属性生效后暴露的使用点警告逐条处置（`src/` 裁决 / `test/` 局部抑制 / `include/` 注册点处置）。
3. 新增常驻闸：扫描 `include/` `src/` `test/` 下源码，禁止 `[[deprecated...]]` 写在 `class`/`struct` 之前。

⛔ Out of Scope：不改 `include/abi/cpptlm_emulator.h`；不改 3 个类的方法签名/实现；不删除类；不整体迁移调用点；不改任何 ADR 决策（若需改「类是否应废弃」判定 ⇒ 停手转 architect `design_drift`）。

## §2 决策与取舍

| 决策 | 取舍 |
|---|---|
| 只修属性位置，不删属性 / 不改调用点 | 属性被 GCC 忽略 ⇒ 修位置是「恢复既有声明意图」；删属性 = 放弃 ADR 记录的事实；迁移调用点 = 独立工程量 |
| `test/` 用局部 `#pragma GCC diagnostic` 抑制 | 逐文件带理由，⛔ 不引入全局 `-Wno-deprecated-declarations`（AC-8） |
| `src/` 使用点逐条裁决（不一律抑制） | proposal In-Scope 2：仍有承重 ⇒ 记录裁决；迁移未完成 ⇒ 本 change 处置或收窄属性；裁决记录落验收报告 |
| 新闸独立脚本 + ctest 注册 | 与既有 `scripts/test/` 契约闸同形；扫描面限 `include/ src/ test/`（排除 `external/` `build*/`） |

## §3 风险

- 使用点警告噪声上升 ⇒ 按上述处置收敛，`src/` 逐条有裁决记录、`test/` 局部抑制。
- 属性生效后若触发编译错误 ⇒ 仅可能是既有代码把该类用于需要非弃用上下文的场景 ⇒ 逐点判定，不得升级为改类签名。
