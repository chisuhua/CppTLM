# cpptlm-tlm-unit-d5-blueprint-registry-test-gaps Implementation Plan

> **For agentic workers:** Implement this plan task-by-task, following the TDD 5-step structure below. Steps use checkbox (`- [ ]`) syntax for tracking.

**Goal:** 补齐 D5 类型级蓝图注册表的 3 处中级别 AC 测试覆盖缺口（ApuSoC 显式 topology 正控 / 非法 template null+object / BlueprintGuard 非空旧值恢复），仅修改 `test/test_tlm_unit_blueprint_registry.cc`。

**Architecture:** 只在既有 `D5` 测试 TU 追加 3 个独立 `TEST_CASE`（命名 `D5-GAP AC-1/2/3`，标签 `[tlm_unit][blueprint][blueprint_registry]`），复用已有夹具 `TempJson` / `BlueprintGuard` / `source_path` / `one_module` / `ensure_prod_registered`。不改生产代码、不改 main spec（`skip_specs: true`）。

**Tech Stack:** C++20 · Catch2 v3 · nlohmann::json · CMake（`build/`）· OpenSpec CLI

---

## File Structure

### Tests

| File | Responsibility |
|---|---|
| `test/test_tlm_unit_blueprint_registry.cc` | 追加 3 个 `D5-GAP AC-<n>` 测试用例（唯一改动的实现面文件） |

### Docs / change artifacts

| File | Responsibility |
|---|---|
| `openspec/changes/cpptlm-tlm-unit-d5-blueprint-registry-test-gaps/tasks.md` | 逐步勾选 T1–T4 |
| `openspec/changes/cpptlm-tlm-unit-d5-blueprint-registry-test-gaps/design.md` | 测试设计（已含三条用例的精确断言） |

---

### Task 1: D5-GAP AC-1 — ApuSoC 显式 topology 正控

**Files:**
- Modify: `test/test_tlm_unit_blueprint_registry.cc`
- Test: `test/test_tlm_unit_blueprint_registry.cc`

- [ ] **Step 1: Write the failing test**

在 `test/test_tlm_unit_blueprint_registry.cc` 的 `D5 AC-6: module type guard cleanup and clean baseline` 之后追加：

```cpp
TEST_CASE("D5-GAP AC-1: ApuSoC explicit topologies win over registered default",
          "[tlm_unit][blueprint][blueprint_registry]") {
    ensure_prod_registered();
    const std::string default_bp = source_path("configs/interconnect/cep_mesh_1x2.json");

    BlueprintGuard guard("ApuSoC");
    ModuleFactory::unregisterBlueprint("ApuSoC");
    ModuleFactory::registerBlueprint("ApuSoC", default_bp);

    json cpu_bp{{"modules", json::array({{{"name", "cpu"},
                                          {"type", "CpuCluster"},
                                          {"params", {{"num_cpus", 1}}}}})},
                {"connections", json::array()}};
    json gpu_bp{
        {"modules",
         json::array(
             {{{"name", "gpu"},
               {"type", "GpuCluster"},
               {"params",
                {{"gpc_count", 1},
                 {"tpc_per_gpc", 1},
                 {"cu_per_tpc", 1},
                 {"cu_template", source_path("configs/templates/compute_unit_v1.json")}}}}})},
        {"connections", json::array()}};
    TempJson cpu("gap_apu_cpu", cpu_bp);
    TempJson gpu("gap_apu_gpu", gpu_bp);

    EventQueue eq;
    ModuleFactory factory(&eq);
    REQUIRE(factory.instantiateAll(
        one_module("apu", "ApuSoC",
                   json{{"cpu_topology", cpu.str()}, {"gpu_topology", gpu.str()}})));
    auto* apu = dynamic_cast<cpptlm::tlm::ApuSoC*>(factory.getInstance("apu"));
    REQUIRE(apu != nullptr);

    auto* cpu_inst = dynamic_cast<CpuCluster*>(apu->getInternalInstance("cpu"));
    REQUIRE(cpu_inst != nullptr);
    REQUIRE(cpu_inst->num_cpus() == 1);

    auto* gpu_inst = dynamic_cast<cpptlm::tlm::GpuCluster*>(apu->getInternalInstance("gpu"));
    REQUIRE(gpu_inst != nullptr);
    REQUIRE(gpu_inst->gpc_count() == 1);

    REQUIRE(apu->cpu_topology() == cpu.str());
    REQUIRE(apu->gpu_topology() == gpu.str());
    REQUIRE(ModuleFactory::getBlueprint("ApuSoC") == std::optional<std::string>(default_bp));
}
```

- [ ] **Step 2: Build and confirm the new case is registered**

Run: `cmake --build build -j2 --target cpptlm_tests && ./build/bin/cpptlm_tests "D5-GAP AC-1" -r compact`
Expected: 新用例编译进 binary 并命中（被测行为已由 D5 实现 ⇒ 断言应 PASS；若断言失败说明测试写法或实现有误，停下分类）

- [ ] **Step 3: Write minimal implementation**

本 change 为纯测试增量 —— 无生产实现步骤（Step 1 即全部改动）。若断言失败暴露生产缺陷 ⇒ 停下按 `implementation_gap` 分类，不顺手改 `include/**` / `src/**`。

- [ ] **Step 4: Run test to verify it passes**

Run: `./build/bin/cpptlm_tests "D5-GAP AC-1" -r compact`
Expected: PASS（`All tests passed`，断言包含 `num_cpus()==1` / `gpc_count()==1` / 路径回显 / 注册默认仍在）

- [ ] **Step 5: Defer commit**

按仓库约定，execute 阶段不逐任务 commit；所有变更将在 archive 阶段统一提交。

---

### Task 2: D5-GAP AC-2 — 非法 `template` 类型 `null` / `{}`

**Files:**
- Modify: `test/test_tlm_unit_blueprint_registry.cc`
- Test: `test/test_tlm_unit_blueprint_registry.cc`

- [ ] **Step 1: Write the failing test**

在 Task 1 的用例之后追加：

```cpp
TEST_CASE("D5-GAP AC-2: non-string template values throw even with registered default",
          "[tlm_unit][blueprint][blueprint_registry]") {
    ensure_prod_registered();
    const std::string bp1 = source_path("configs/interconnect/cep_mesh_1x2.json");
    BlueprintGuard guard("CepMeshInterconnect");
    ModuleFactory::unregisterBlueprint("CepMeshInterconnect");
    ModuleFactory::registerBlueprint("CepMeshInterconnect", bp1);

    EventQueue eq;
    ::tlm::cep::CepMeshInterconnect mesh_null("mesh_null", &eq);
    REQUIRE_THROWS_AS(mesh_null.set_config(json{{"template", json(nullptr)}}),
                      cpptlm::ParamValidationError);
    REQUIRE(mesh_null.template_path().empty());
    REQUIRE(ModuleFactory::getBlueprint("CepMeshInterconnect") ==
            std::optional<std::string>(bp1));

    ::tlm::cep::CepMeshInterconnect mesh_obj("mesh_obj", &eq);
    REQUIRE_THROWS_AS(mesh_obj.set_config(json{{"template", json::object()}}),
                      cpptlm::ParamValidationError);
    REQUIRE(mesh_obj.template_path().empty());
    REQUIRE(ModuleFactory::getBlueprint("CepMeshInterconnect") ==
            std::optional<std::string>(bp1));
}
```

- [ ] **Step 2: Build and confirm the new case is registered**

Run: `cmake --build build -j2 --target cpptlm_tests && ./build/bin/cpptlm_tests "D5-GAP AC-2" -r compact`
Expected: 编译后命中新用例并 PASS（`ParamValidationError` 由 `load_param_opt("template", std::string)` 的 string 分支抛出；`set_config` 入口清空 `template_path_`）

- [ ] **Step 3: Write minimal implementation**

无生产实现步骤（纯测试增量）。若 `template: null` / `{}` 未抛 `ParamValidationError` ⇒ 停下按 `implementation_gap` 分类。

- [ ] **Step 4: Run test to verify it passes**

Run: `./build/bin/cpptlm_tests "D5-GAP AC-2" -r compact`
Expected: PASS（两条 `REQUIRE_THROWS_AS` + `template_path().empty()` + registry 仍为 `bp1`）

- [ ] **Step 5: Defer commit**

按仓库约定，execute 阶段不逐任务 commit；所有变更将在 archive 阶段统一提交。

---

### Task 3: D5-GAP AC-3 — `BlueprintGuard` 非空旧值恢复

**Files:**
- Modify: `test/test_tlm_unit_blueprint_registry.cc`
- Test: `test/test_tlm_unit_blueprint_registry.cc`

- [ ] **Step 1: Write the failing test**

在 Task 2 的用例之后追加：

```cpp
TEST_CASE("D5-GAP AC-3: blueprint guard restores non-empty previous value",
          "[tlm_unit][blueprint][blueprint_registry]") {
    const std::string type = "D5GapGuardRestoreType";
    ModuleFactory::unregisterBlueprint(type);
    // 外层失败安全清理：无论断言成败，测试结束都保证该 type 回到 nullopt。
    BlueprintGuard cleanup(type);

    ModuleFactory::registerBlueprint(type, "old.json");
    REQUIRE(ModuleFactory::getBlueprint(type) == std::optional<std::string>("old.json"));
    {
        BlueprintGuard guard(type);
        ModuleFactory::unregisterBlueprint(type);
        ModuleFactory::registerBlueprint(type, "new.json");
        REQUIRE(ModuleFactory::getBlueprint(type) == std::optional<std::string>("new.json"));
    }
    REQUIRE(ModuleFactory::getBlueprint(type) == std::optional<std::string>("old.json"));

    ModuleFactory::unregisterBlueprint(type);
    REQUIRE_FALSE(ModuleFactory::getBlueprint(type).has_value());
}
```

- [ ] **Step 2: Build and confirm the new case is registered**

Run: `cmake --build build -j2 --target cpptlm_tests && ./build/bin/cpptlm_tests "D5-GAP AC-3" -r compact`
Expected: 编译后命中新用例并 PASS；断言 `getBlueprint(type) == "old.json"` 验证 `BlueprintGuard` 析构「先 unregister 当前值再恢复 previous」的非空分支

- [ ] **Step 3: Write minimal implementation**

无生产实现步骤（纯测试增量，测的是测试夹具 `BlueprintGuard`，非生产契约）。

- [ ] **Step 4: Run test to verify it passes**

Run: `./build/bin/cpptlm_tests "D5-GAP AC-3" -r compact`
Expected: PASS（作用域结束后恢复 `old.json`；最终清理后 `nullopt`）

- [ ] **Step 5: Defer commit**

按仓库约定，execute 阶段不逐任务 commit；所有变更将在 archive 阶段统一提交。

---

### Task 4: 交付卫生与回归

**Files:**
- Modify: `test/test_tlm_unit_blueprint_registry.cc`
- Test: `test/test_tlm_unit_blueprint_registry.cc`

- [ ] **Step 1: Run targeted regression**

Run: `./build/bin/cpptlm_tests "[blueprint_registry]" -r compact && ./build/bin/cpptlm_tests "[tlm_unit][blueprint]" -r compact`
Expected: 全绿（新增 3 个用例含在 `[blueprint_registry]` 内）

- [ ] **Step 2: Run strict validate**

Run: `openspec validate cpptlm-tlm-unit-d5-blueprint-registry-test-gaps --strict`
Expected: `Change '...' is valid`（rc=0；`skip_specs: true` 仅 INFO）

- [ ] **Step 3: Check diff hygiene**

Run: `git diff --name-only`
Expected: 实现提交面仅 `test/test_tlm_unit_blueprint_registry.cc` 与本 change 文档（`.rddf/` 台账变动允许；无 `include/**`、`src/**`、`openspec/specs/**`、`configs/**`）

- [ ] **Step 4: Tick tasks.md checkboxes**

把 `openspec/changes/cpptlm-tlm-unit-d5-blueprint-registry-test-gaps/tasks.md` 的 T1–T4 勾为 `- [x]`。

- [ ] **Step 5: Defer commit**

按仓库约定，execute 阶段不逐任务 commit；所有变更将在 archive 阶段统一提交。
