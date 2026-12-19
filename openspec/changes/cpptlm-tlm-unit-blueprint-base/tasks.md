## Tasks

- [x] ### Task 1: 核心实现与契约落地（AC-1 / AC-2 / AC-3 / AC-4）
  - `include/core/tlm_unit.hh`：`simulate_instantiate` 蓝图基座（`params.template` / 类型默认蓝图 / 空串抑制；inline modules + 生效蓝图冲突硬错误；保留内部 connections；单次装配）
  - 蓝图非法输入硬错误：`modules` 非数组/空、含 `outputs`/`inputs`、内部实例名重复、内部 connections 引用未声明模块、循环 include（`include/utils/json_includer.hh` 循环 + 深度上限）
- [x] ### Task 2: 正负例测试与回归验证（AC-1 / AC-2 / AC-3 / AC-4）
  - `test/test_tlm_unit_json_assembly.cc` 的 `[x25-blueprint]`：蓝图基座/冲突/默认蓝图/内部 connections/单次装配实例计数/非法输入/失败原子性/多 bank 独立 reset/跨 bank 迟到响应隔离
  - `test/test_tlm_unit_typical_modules.cc` `[x25-blueprint]`/`[x25-typical]`：层次化多 bank（蓝图 + 同类 inline）
- [x] ### Task 3: 契约与状态同步（AC-5）
  - delta：`openspec/changes/cpptlm-tlm-unit-blueprint-base/specs/tlm-unit-assembly-surface/spec.md`；ADR SU：`ADR-X.22` / `ADR-X.25`；doc16/doc18/doc20/README 指针
  - 验证：`openspec validate cpptlm-tlm-unit-blueprint-base --strict` 通过；`[x25-blueprint]` 全绿
