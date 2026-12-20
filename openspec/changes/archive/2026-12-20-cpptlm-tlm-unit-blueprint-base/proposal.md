# cpptlm-tlm-unit-blueprint-base

**ac_sharing**: full
**source_improvement**: cpptlm-tlm-unit-blueprint-base
**siblings**: [cpptlm-tlm-unit-general-resolver, cpptlm-tlm-unit-root-cycle-detection, cpptlm-tlm-unit-txn-runtime, cpptlm-tlm-unit-typical-modules, cpptlm-tlm-unit-e2e-scenarios]

## Why

类型级蓝图注册表/契约已落地但仅少数容器消费，`ModuleFactory` 不自动消费 `getBlueprint`，`CepMeshInterconnect` 二次 `instantiateAll` 会覆盖首批实例，`copy_blueprint_instances` 会丢 `connections`，通用 TlmUnit 蓝图/多 bank 未统一。ADR-X.25 D25-5 已定契约；本 change 落通用蓝图基座。

## What Changes

**In Scope**:

- 通用 TlmUnit 蓝图基座：蓝图加载/契约校验下沉基类/强制 helper；单次 `instantiateAll` 决定 inline vs 蓝图。
- 复用类型级默认蓝图 + `params.template` 覆盖/空抑制；inline `modules` + 生效蓝图硬错误；`params.template=""` 空抑制 + inline 合法；`param_admission` 准入（含嵌套 `SimModule` 递归登记）。
- 多 bank 多次实例化独立 `internal_factory`/状态/端口/`do_reset`；JSON 分别连接；不用有损 `copy_blueprint_instances`；v1 无 `count` 语法。
- 蓝图内部 `connections` 跟随递归解析器；蓝图不声明外部端口。
- **`param_admission` 语义**：`params.template`/蓝图消费 params 按 `ADR-X.17` 既有准入契约（未登记消费行为按既有契约：明确诊断/硬错误，以测试钉死）；嵌套 `SimModule` 递归 `simulate_instantiate` 与 `template` 准入登记可机判测试。
- **`JsonIncluder` 边界**：相对路径基准、缺文件硬错误、嵌套深度/循环、include 后内部 `connections` 保留。
- **蓝图负例**：自引用/循环 include、`modules` 非对象/空、内部 `connections` 引用未声明模块、内部实例名冲突均硬错误；装配失败原子性（不残留半实例/pair/边）。
- **判别断言**：单次 `instantiateAll` 不重复创建子实例/不重复绑 pair（计数断言）；`copy_blueprint_instances` 未被新路径依赖（静态/测试守卫）。
- **跨 bank 迟到响应隔离**：bank A 的迟到响应不得完成 bank B 同 handle（排空不误配）。

**Out of Scope**:

- ⛔ 解析器/端口声明/别名（→ `cpptlm-tlm-unit-general-resolver`）；环检测（→ `cpptlm-tlm-unit-root-cycle-detection`）；事务运行时（→ `cpptlm-tlm-unit-txn-runtime`）。
- ⛔ 典型模块与端到端示例（→ `cpptlm-tlm-unit-typical-modules`、`cpptlm-tlm-unit-e2e-scenarios`）。
- ⛔ 不迁移既有自定义容器（`CepMeshInterconnect` 另案）；不新增 `count` 语法；不改冻结面/23 ABI/`TxnBlock` 8 字段/身份 codec。

## Capabilities

- TlmUnit 蓝图/inline 单次装配与冲突可机判；空抑制语义正确。
- 多 bank 独立状态/端口/`do_reset` 互不串扰；蓝图内部 `connections` 保留生效。

## Impact

- **实现**：`include/core/tlm_unit.hh`、`src/core/module_factory.cc`、`include/utils/blueprint_contract.hh`、`include/core/param_admission.hh`（如需要）；蓝图/多实例测试。
- **契约同步**：`tlm-unit-assembly-surface` delta（Requirement/Scenario 名逐项列明）；`doc16`/`docs/architecture/18-tlm-unit-blueprint-registry-design.md`/`ADR-X.25` SU 清单 + doc20/README 状态指针。
- **零回归面**：按 split §3 共享门禁（`[tlm_unit]` 全量 + `[blueprint_registry]`/`[m4]`/`[legacy-path]` + `--list-types --json` 快照 diff 为空 + 4 冻结头/23 ABI/`tlm_unit_codec.hh` 文件级零 diff + 回基线快照）。
- **风险/回滚**：单 change 可 revert；隔离 `CepMeshInterconnect` 既有范式；依赖 #2/#3（蓝图内部 connections 入判环图 / do_reset 与全局水位），串行合并。

## Acceptance

- [ ] **AC-1（V25-8 蓝图基座）**：蓝图加载/契约校验（非空 `modules`、禁 `outputs`/`inputs`、`JsonIncluder`、保留内部 `connections`）；单次 `instantiateAll` 决定 inline vs 蓝图；蓝图内部 `connections` 生效（不丢）；单次装配不重复创建子实例/不重复绑 pair（计数断言）。
- [ ] **AC-2（V25-8 冲突/覆盖/准入）**：inline `modules` + 非空 `params.template`/默认蓝图硬错误；`params.template=""` 空抑制 + inline 合法；类型默认蓝图 + 实例覆盖/空抑制；`param_admission` 未登记消费行为按 `ADR-X.17` 钉死测试 + 嵌套 `SimModule` 递归登记测试；`JsonIncluder` 边界（相对路径/缺文件/循环/深度 + 内部 connections 保留）；既有 `CepMeshInterconnect` 范式零回归。
- [ ] **AC-3（V25-8 多 bank）**：≥2 bank 独立状态/端口/`do_reset`；JSON 分别连接；单 bank reset 不重置全局水位；跨 bank 迟到响应不得完成另一 bank 同 handle。
- [ ] **AC-4（负例/原子性/零回归）**：蓝图自引用/循环 include、`modules` 非对象/空、内部 connections 引用未声明模块、内部实例名冲突均硬错误；装配失败原子性（无残留半实例/pair/边）；`copy_blueprint_instances` 未被新路径依赖（静态/测试守卫）；按 split §3 门禁。
- [ ] **AC-5（契约同步，builder P0/P1 后验）**：`tlm-unit-assembly-surface` delta + 相关 ADR SU（列名）+ doc 指针；builder 补齐后 `openspec validate cpptlm-tlm-unit-blueprint-base --strict` 通过。
