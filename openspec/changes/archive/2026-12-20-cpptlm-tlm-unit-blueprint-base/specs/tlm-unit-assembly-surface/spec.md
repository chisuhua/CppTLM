## ADDED Requirements

### Requirement: tlm-unit-blueprint-base

TlmUnit 通用蓝图基座与多 bank SHALL 满足以下场景约束（ADR-X.25 / doc20 §8 为契约真源）。

#### Scenario: BLUEPRINT-BASE-01 —— WHEN TlmUnit 条目使用 params.template/类型默认蓝图或显式空串抑制，且可能同时声明 inli

- **WHEN** TlmUnit 条目使用 params.template/类型默认蓝图或显式空串抑制，且可能同时声明 inline modules
- **THEN** 蓝图加载/契约校验并保留内部 connections 单次装配；inline modules 与生效蓝图冲突硬错误；空串抑制 + inline 合法；非法 template 类型拒绝

#### Scenario: BLUEPRINT-BASE-02 —— WHEN 同一 TlmUnit 类型/蓝图实例化 >=2 bank

- **WHEN** 同一 TlmUnit 类型/蓝图实例化 >=2 bank
- **THEN** 各 bank 内部状态/端口绑定/do_reset 独立互不串扰，跨 bank 迟到响应不完成另一 bank 同 handle
