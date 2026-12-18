# cpptlm-tlm-unit-d5-blueprint-registry-test-gaps

**ac_sharing**: full
**source_improvement**: cpptlm-tlm-unit-d5-blueprint-registry-test-gaps
**siblings**: []

## Why

D5（`cpptlm-tlm-unit-d5-blueprint-registry`，V16-6）已归档且 verifier 7/7 AC PASS，但测试覆盖审计发现 3 处中级别 AC 边界缺口（AC 原文已声明、测试未直接断言）：

1. **AC-2**：`ApuSoC` 只测了「注册 default 且无 topology ⇒ 空装配」，未测「注册 default + 显式 `cpu_topology`/`gpu_topology` 仍按显式拓扑装配」正控。
2. **AC-2**：非法 `template` 只测了数字 `123`，未测 `null` / object（AC 明确列出 null/数字/对象均不得回退默认）。
3. **AC-6**：`BlueprintGuard` 只测「原值为 `nullopt` ⇒ 析构清除」，未测「已有旧值 ⇒ 析构恢复旧值且恢复不触发冲突」。

- 真源：`docs/architecture/16-tlm-unit-subtopology-system-design.md` §3.6（类型级蓝图注册表）+ §7 **V16-6**（同一蓝图实例化 ≥2 次，两实例内部状态互不串扰、端口各连各的）。
- 前置已归档：`cpptlm-tlm-unit-d5-blueprint-registry`（2026-12-18 归档：`openspec/changes/archive/2026-12-18-cpptlm-tlm-unit-d5-blueprint-registry/`；实现 `17fc0f71`；验收报告 `.rddf/reviews/cpptlm-tlm-unit-d5-blueprint-registry-verify.md` **7/7 AC PASS**）。
- 契约：main spec `openspec/specs/tlm-unit-assembly-surface/spec.md` 的 `tlm-unit-blueprint-registry`（BLUEPRINT-REGISTRY-01~06）已覆盖本 change 要补测的语义 ⇒ `skip_specs: true`、无 spec delta。
- 缺口来源：D5 验收后测试覆盖审计 —— AC 原文已声明但测试未直接断言的 3 处中级别缺口（`ApuSoC` 显式 topology 正控 / 非法 `template` null+object / `BlueprintGuard` 非空旧值恢复）；对应 main spec `tlm-unit-blueprint-registry` 的 **BLUEPRINT-REGISTRY-02**（解析优先级 / 非法 `template` 类型 / `ApuSoC` 不被消费）与 **BLUEPRINT-REGISTRY-06**（RAII 旧值恢复 / 测试卫生）。

## What Changes

**In Scope**:

- 仅扩展 `test/test_tlm_unit_blueprint_registry.cc`（不修改生产代码）：
    - **AC-1**：补 `ApuSoC` 正控——注册 `ApuSoC` 类型级默认蓝图后，传入显式合法 `cpu_topology` / `gpu_topology`，断言内部 `cpu` / `gpu` 实例由显式拓扑装配（注册默认未被消费）。
    - **AC-2**：补 `CepMeshInterconnect::set_config` 非法 `template` 类型负例：`null`、object 均抛 `cpptlm::ParamValidationError`（不得回退到已注册默认）。
    - **AC-3**：补 `BlueprintGuard` 非空旧值恢复用例：先注册旧路径，guard 内切到新路径，离开作用域后 `getBlueprint` 恢复旧路径且恢复不冲突。
- 验证：`./build/bin/cpptlm_tests "[blueprint_registry]" -r compact`、`openspec validate cpptlm-tlm-unit-d5-blueprint-registry-test-gaps --strict`、`git diff` 卫生（仅测试文件 + 本 change 文档）。

**Out of Scope**:

- ⛔ 不改动任何生产实现（`include/**`、`src/**`）。
- ⛔ 不补上一轮审计中列为低优先级的缺口（`peerAIn != peerBIn` 显式断言、未知短名、direct/root `CepMesh` 错误分层、`--order rand` 自动化、参数维度隔离等），不在本 change 顺带处理。
- ⛔ 不改 main spec 契约（已有 `tlm-unit-blueprint-registry` 覆盖这些语义）→ `skip_specs: true`，无 spec delta。
- ⛔ 不改写已归档的 D5 change 产物。

## Capabilities

- 三个中级别覆盖缺口有可机判测试：`ApuSoC` 显式 topology 正控、`CepMeshInterconnect` 非字符串 `template` 拒绝、`BlueprintGuard` 非空旧值恢复。
- 仅测试增量；不改变 D5 运行时行为/ABI/注册表语义。

## Impact

**受影响面**：仅 `test/test_tlm_unit_blueprint_registry.cc`（追加测试断言/用例；可复用现有 `TempJson`、`BlueprintGuard`、`source_path`、`capture_stderr`、`D5` 标签 `[tlm_unit][blueprint][blueprint_registry]`）。无新类型注册、无生产注册头修改、无 main spec delta。

**风险/回滚**：低；若新用例暴露真实行为缺口，按 `implementation_gap` / `proposal_drift` 单独分类处理，不在本 change 顺手改生产代码；单 commit 可 revert。

## Acceptance

- [ ] **AC-1（ApuSoC 显式 topology 正控）**：注册 `ApuSoC` 默认蓝图（`configs/interconnect/cep_mesh_1x2.json`）后，根 `ModuleFactory::instantiateAll` 以显式合法 `cpu_topology`/`gpu_topology`（CpuCluster/GpuCluster 蓝图绝对路径）装配成功：内部 `cpu` 实例 `dynamic_cast<CpuCluster*>` 非空且 `num_cpus() == 1`、`gpu` 实例 `dynamic_cast<GpuCluster*>` 非空且 `gpc_count() == 1`，`cpu_topology()`/`gpu_topology()` 等于传入显式路径，且 `getBlueprint("ApuSoC")` 仍等于注册默认路径（默认未被消费也未被清除）。
- [ ] **AC-2（非法 template 类型 null/object）**：已注册 `CepMeshInterconnect` 默认蓝图（`bp1`）的前提下，`CepMeshInterconnect::set_config` 传入 `template: null` 与 `template: {}` 均抛 `cpptlm::ParamValidationError`；异常后该实例 `template_path().empty()` 且 `getBlueprint("CepMeshInterconnect") == bp1`（注册表未被改写）；只判当次 `set_config` 不得把非法值当「未给出」而静默接受，不对捕获异常后再调 `simulate_instantiate` 做断言。
- [ ] **AC-3（BlueprintGuard 非空旧值恢复）**：测试夹具 `BlueprintGuard`（非生产契约）在已有旧值时的恢复语义：先注册 `type -> old.json`（断言已生效）→ 构造内层 `BlueprintGuard`（构造时捕获非空旧值）→ 作用域内 `unregisterBlueprint(type)` 后注册 `new.json`（断言当前为 `new.json`）→ 作用域结束后 `getBlueprint(type) == old.json`；外层失败安全清理（RAII 或等价）保证测试最终 `getBlueprint(type) == nullopt`。
- [ ] **AC-4（测试与交付卫生）**：`./build/bin/cpptlm_tests "[blueprint_registry]" -r compact` 与 `./build/bin/cpptlm_tests "[tlm_unit][blueprint]" -r compact` 全绿（新增用例带 `[tlm_unit][blueprint][blueprint_registry]` 标签，命名以 `D5-GAP AC-<n>` 区分既有 `D5 AC-<n>` 用例）；`openspec validate cpptlm-tlm-unit-d5-blueprint-registry-test-gaps --strict` valid；实现提交面 `git diff --name-only` 仅含 `test/test_tlm_unit_blueprint_registry.cc` 与本 change 文档（`.rddf/` 台账变动允许；⛔ 无 `include/**`、`src/**`、`openspec/specs/**`、`configs/**` 改动）。

