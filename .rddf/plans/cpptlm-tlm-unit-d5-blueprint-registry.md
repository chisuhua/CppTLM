# cpptlm-tlm-unit-d5-blueprint-registry Implementation Plan

> **For agentic workers:** Implement task-by-task with the TDD 5-step structure (`Red → Green → Refactor → Verify → Record`). 判据编号 = `openspec/changes/cpptlm-tlm-unit-d5-blueprint-registry/proposal.md` 的 `## Acceptance`（AC-1~AC-7）。

**Goal:** 为 TlmUnit R3 单槽容器提供类型级蓝图注册表 + `CepMeshInterconnect` 解析接入，并用真实容器取证同一蓝图 ≥2 实例的状态/端口隔离（doc16 V16-6）。

**Architecture:** 决策源 = `docs/architecture/18-tlm-unit-blueprint-registry-design.md` v0.3；本变更设计 = `openspec/changes/cpptlm-tlm-unit-d5-blueprint-registry/design.md`；`ModuleFactory` 静态注册表 + `blueprint_contract.hh` 纯 helper + `CepMeshInterconnect` 解析分支；R2 容器不接入 registry。

**Tech Stack:** C++17 · Catch2 v3.7.0 · CMake（`src/` 显式列举，`test/` GLOB）· TLM 2.0 stub

**基线（base）:**
- 基线（base）: main → d11ae7eeefb329d68b578ae27bfe8d7b6ebcaf29

**范围边界（严格）:** 只做类型级蓝图注册表 + `CepMeshInterconnect` 消费 + 真实容器隔离取证；不改 `ComputeCluster`/`TpcCluster`/`GpcCluster`/`GpuCluster`/`ApuSoC` 蓝图解析；不做官方默认蓝图、D3-β/P5/P6/D6、外部 ChStream 平面、`BlueModule` 命名。实施中发现必须扩范围 ⇒ 停下按 `plan_drift` 反馈。

## File Structure

| File | 动作 | Responsibility |
|---|---|---|
| `include/core/module_factory.hh` | 修改 | `registerBlueprint` / `getBlueprint` / `unregisterBlueprint` 静态注册表（+ 私有静态 map） |
| `include/utils/blueprint_contract.hh` | 修改 | `resolve_blueprint_path` 纯函数（分段注释 + `<optional>`） |
| `include/tlm/cep/cep_mesh_interconnect.hh` | 修改 | 显式标志/生效路径成员、`set_config` 重置、`simulate_instantiate` 解析 registry 默认、`template_path()` 生效路径 |
| `test/test_tlm_unit_blueprint_registry.cc` | 新建 | AC-1~AC-6 判据（API/helper/优先级/真实容器隔离/端口正控/零回归/卫生） |
| `test/CMakeLists.txt` | 可选修改 | 如需命名 ctest 项 `tlm_unit_blueprint_registry`；源文件已由 `file(GLOB)` 自动收录 |
| `openspec/changes/cpptlm-tlm-unit-d5-blueprint-registry/specs/tlm-unit-assembly-surface/spec.md` | 已起草 | ADDED `tlm-unit-blueprint-registry` delta |

### Task 1: 注册表 API + 解析 helper（Red→Green）

**Files:** `include/core/module_factory.hh` · `include/utils/blueprint_contract.hh` · `test/test_tlm_unit_blueprint_registry.cc`

- [ ] **Step 1 (Red)**：写 `resolve_blueprint_path` 全象限单测 + registry API 单测（空串、幂等、异 path 抛错且旧值保持、未知/FQ 不归一、`./a.json` vs `a.json`、unregister true/false、get nullopt）。
- [ ] **Step 2 (Green)**：实现 `ModuleFactory` 静态 map + 三 API（空串 `std::invalid_argument`；冲突 `std::runtime_error` 先检后插）；在 `blueprint_contract.hh` 加 `<optional>`、分段注释与 `resolve_blueprint_path`（`optional("")` 归一为无默认）。
- [ ] **Step 3 (Refactor/Verify)**：编译 `cpptlm_tests`；跑 `[blueprint_registry]` 子集；确认无新增生产类型注册。
- [ ] **Step 4 (Record)**：勾选 AC-1 相关任务，记入 tasks.md。

### Task 2: `CepMeshInterconnect` 解析接入 + 根装配全路径

**Files:** `include/tlm/cep/cep_mesh_interconnect.hh` · `test/test_tlm_unit_blueprint_registry.cc`

- [ ] **Step 1 (Red)**：写根 `ModuleFactory::instantiateAll` 用例：省略 `params` / `params:{}` / 显式非空 / 显式空 / `unregisterBlueprint` 恢复；`template_path()` 与内部 `r00` 观测；多次 `set_config`（非空→省略 / 非空→空 / 空→非空）重置；非法 `template` 类型 `ParamValidationError`；默认路径不存在失败恢复；`ComputeCluster`/`ApuSoC` 写 `template` 仍拒绝、`ApuSoC` 注册不消费。
- [ ] **Step 2 (Green)**：`CepMeshInterconnect` 增 `explicit_template_present_`/`explicit_template_value_`/`effective_template_path_`；`set_config` 每调用重置再 `load_param_opt`；`simulate_instantiate` 先基类、再读一次 `getBlueprint` + `resolve_blueprint_path` 写持久成员、空则早退、否则 `load_blueprint` + 装配。
- [ ] **Step 3 (Verify)**：跑 Task 2 用例与既有 `[param][migrate][batch2][cepm]`/`[f4]` 回归；`template_path()` 既有显式路径语义保持。
- [ ] **Step 4 (Record)**：勾选 AC-2 任务。

### Task 3: 真实容器隔离 + 端口对偶正控

**Files:** `test/test_tlm_unit_blueprint_registry.cc`（必要时测试辅助头/夹具）

- [ ] **Step 1 (Red)**：写 `CepMeshInterconnect` 两实例均不写 template（一次类型默认）→ 断不同 `internal_factory`/对象地址/`getStableId()`、双向状态修改互不影响；`ComputeCluster cu_count=2` 内部对象隔离；端口对偶：external label 互异 + 同名根装配失败（含「exposed external label 跨顶层重复」）、A/B 独立对端计数正控（N 笔，先 A==N 再 B==0，反向 B==N、A==N）、显式层级连接、`PacketPool` 回测试前基线；stateful 夹具 RAII 清理。
- [ ] **Step 2 (Green)**：按设计补齐所需夹具（测试 TU 内注册，不进生产注册头）与断言；不手工 `new` 子叶，全部走 `load_blueprint` + `internal_factory->instantiateAll`。
- [ ] **Step 3 (Verify)**：跑本任务用例；变异自检（共享状态/共享工厂/正控缺失应红）。
- [ ] **Step 4 (Record)**：勾选 AC-3/AC-4 任务。

### Task 4: 零回归、卫生与全量验证

**Files:** `test/test_tlm_unit_blueprint_registry.cc` · `openspec/changes/cpptlm-tlm-unit-d5-blueprint-registry/specs/tlm-unit-assembly-surface/spec.md`（如有必要仅修 typo 不改语义）

- [ ] **Step 1 (Red)**：写零回归/边界用例：`ComputeCluster` 无 `cu_template` silent no-op、`TpcCluster` 缺模板抛错（直接调用与根装配语义分别断言）、`GpcCluster`/`GpuCluster` 可观测透传、`CepMeshInterconnect` 无 template/未注册不装配、`ApuSoC` 无 topology 空装配、临时注册 `ComputeCluster` 默认 + `cu_count=2` 不递归；生产 `include/`+`src/` 零 `registerBlueprint` 基线断言；`getRegisteredTypes()` 无残留/`--list-types` 差集为空/单跑乱序一致。
- [ ] **Step 2 (Green)**：补齐缺失的回归/卫生测试或实现修正（不扩大生产范围）。
- [ ] **Step 3 (Verify)**：`./test.sh --mode off` 全量 + `openspec validate cpptlm-tlm-unit-d5-blueprint-registry --strict` + `docs_sync_check.sh --strict` + `agents_md_lint.py --all --strict`；重点标签 `[blueprint_registry]`、`[tlm_unit][blueprint]`、`[simmodule][gpu]`、`[cep][e2e][mesh]`、`[e2e][config][new-configs]`、`blueprint_contract_check`。
- [ ] **Step 4 (Record)**：写验收证据摘要，交 verifier；验收通过后交接 architect 回填 doc16 V16-6（含能力宣称边界：生产类型级默认使用不在 V16-6 内 O-2/O-3）。
