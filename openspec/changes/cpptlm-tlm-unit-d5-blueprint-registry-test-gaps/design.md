# Design: cpptlm-tlm-unit-d5-blueprint-registry-test-gaps

## 1. 目的与边界

补齐 D5（`cpptlm-tlm-unit-d5-blueprint-registry`，已归档）测试覆盖审计中的 3 个中级别缺口：

1. AC-2：`ApuSoC` 注册 default 后显式 `cpu_topology`/`gpu_topology` 正控；
2. AC-2：`CepMeshInterconnect` 收到 `template: null` / `template: {}` 的 `ParamValidationError` 负例；
3. AC-6：`BlueprintGuard` 对非空旧值的恢复语义。

**严格测试增量**：只改 `test/test_tlm_unit_blueprint_registry.cc`，不改 `include/**` / `src/**`，不改 main spec。`.openspec.yaml` 声明 `skip_specs: true`（契约已在 `openspec/specs/tlm-unit-assembly-surface/spec.md` 的 `tlm-unit-blueprint-registry` 中）。

**测试用例命名**：新增独立 `TEST_CASE`（不改既有 12 个 `D5 AC-<n>` 用例），命名以 `D5-GAP AC-<n>` 开头以区分；标签沿用 `[tlm_unit][blueprint][blueprint_registry]`。

## 2. 三条新增用例设计

### 2.1 ApuSoC 显式 topology 正控（AC-1）

沿用 `test/test_tlm_unit_blueprint_contract.cc` 的合法 `ApuSoC` 构造（两个 `TempJson` 必须存活到装配完成之后才析构）：
- `cpu_bp`: `modules[0] = {name:"cpu", type:"CpuCluster", params:{num_cpus:1}}`；
- `gpu_bp`: `modules[0] = {name:"gpu", type:"GpuCluster", params:{gpc_count:1, tpc_per_gpc:1, cu_per_tpc:1, cu_template:<abs compute_unit_v1> }}`。

步骤：
1. `BlueprintGuard guard("ApuSoC")` + `unregisterBlueprint("ApuSoC")` + `registerBlueprint("ApuSoC", cep_mesh_1x2)`；
2. 根 `ModuleFactory::instantiateAll` 装配 `ApuSoC`，params 显式传 `cpu_topology = cpu_bp.str()`、`gpu_topology = gpu_bp.str()`；
3. 断言内部实例类型与可观测状态来自显式蓝图：`dynamic_cast<CpuCluster*>(getInternalInstance("cpu")) != nullptr` 且 `num_cpus() == 1`；`dynamic_cast<GpuCluster*>(getInternalInstance("gpu")) != nullptr` 且 `gpc_count() == 1`；
4. 断言 `apu->cpu_topology() == cpu_bp.str()`、`apu->gpu_topology() == gpu_bp.str()`；
5. 断言 `getBlueprint("ApuSoC") == std::optional<std::string>(cep_mesh_1x2)`（注册默认未被消费也未被清除）。

若未来错误实现让 `ApuSoC` 消费 registry default（覆盖或替代显式参数），上述正控会变红。

### 2.2 非法 template 类型 null / object（AC-2）

新增独立 `TEST_CASE("D5-GAP AC-2: ...", "[tlm_unit][blueprint][blueprint_registry]")`，在已注册 `CepMeshInterconnect` 默认（`bp1`）的前提下，分别用**独立新建**的 `CepMeshInterconnect` 实例调用（JSON 字面量用 `json(nullptr)` / `json::object()` 显式构造，避开 initializer-list 歧义）：
```cpp
REQUIRE_THROWS_AS(mesh_null.set_config(json{{"template", json(nullptr)}}),
                  cpptlm::ParamValidationError);
REQUIRE(mesh_null.template_path().empty());
REQUIRE(ModuleFactory::getBlueprint("CepMeshInterconnect") ==
        std::optional<std::string>(bp1));

REQUIRE_THROWS_AS(mesh_obj.set_config(json{{"template", json::object()}}),
                  cpptlm::ParamValidationError);
REQUIRE(mesh_obj.template_path().empty());
REQUIRE(ModuleFactory::getBlueprint("CepMeshInterconnect") ==
        std::optional<std::string>(bp1));
```
说明：`set_config_with` 的 `load_param_opt("template", std::string)` 在类型不符时抛 `ParamValidationError`（与既有数字 `123` 用例同路径）；`set_config` 入口已重置 `template_path_`。**不对**捕获异常后再调 `simulate_instantiate` 做断言（该路径按现有状态合法回退默认）。

### 2.3 BlueprintGuard 非空旧值恢复（AC-3）

新增独立 `TEST_CASE("D5-GAP AC-3: ...", "[tlm_unit][blueprint][blueprint_registry]")`（该条只测测试夹具 `BlueprintGuard`，非生产契约）：
1. 外层先放一个失败安全清理（如 `BlueprintGuard outer(type)` 在 `unregisterBlueprint(type)` 之后构造，保证测试最终 `getBlueprint(type) == nullopt`）；
2. `registerBlueprint(type, "old.json")` 并断言 `getBlueprint(type) == "old.json"`；
3. 进入作用域：`BlueprintGuard guard(type)`（构造时捕获非空旧值），`unregisterBlueprint(type)` 后 `registerBlueprint(type, "new.json")`，断言 `getBlueprint(type) == "new.json"`；
4. 离开作用域后断言 `getBlueprint(type) == "old.json"`；
5. 外层清理后最终 `getBlueprint(type)` 无值（`nullopt`）。

覆盖 `BlueprintGuard` 析构「先把当前值 unregister 再恢复 previous」的非空分支，防止恢复逻辑在旧值存在时冲突/丢值。

## 3. 测试落点与标签

- 文件：`test/test_tlm_unit_blueprint_registry.cc`
- 标签：新增独立 `TEST_CASE`，命名 `D5-GAP AC-1/2/3`，标签沿用 `[tlm_unit][blueprint][blueprint_registry]`；运行：
  `./build/bin/cpptlm_tests "[blueprint_registry]" -r compact`
- 回归：`./build/bin/cpptlm_tests "[tlm_unit][blueprint]" -r compact`；完成后重跑全量（或按交付要求由 verifier 复跑）。
- 卫生：`git diff --name-only` 仅 `test/test_tlm_unit_blueprint_registry.cc` 与本 change 文档（`.rddf/` 台账允许；禁 `include/**`、`src/**`、`openspec/specs/**`、`configs/**`）。

## 4. 不做的事

- 不修改 `include/` / `src/`；无新生产类型、无 `--list-types` 变化。
- 不增加 spec delta（`skip_specs: true`）；不改归档的 D5 change 文档。
- 不处理低优先级缺口（显式端口指针互异、未知短名、direct/root 错误分层、`--order rand` 自动化等）。
