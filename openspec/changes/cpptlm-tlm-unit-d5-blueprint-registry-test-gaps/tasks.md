# Tasks: cpptlm-tlm-unit-d5-blueprint-registry-test-gaps

- [ ] **T1（AC-1）**：在 `test/test_tlm_unit_blueprint_registry.cc` 增加独立 TEST_CASE `D5-GAP AC-1`：注册 `ApuSoC` 默认蓝图后以显式 `cpu_topology`/`gpu_topology` 装配，断言 `CpuCluster`/`GpuCluster` 类型与 `num_cpus()==1`/`gpc_count()==1`、路径回显、`getBlueprint("ApuSoC")` 仍等于注册默认。
- [ ] **T2（AC-2）**：增加独立 TEST_CASE `D5-GAP AC-2`：`CepMeshInterconnect::set_config` 传入 `template: null` / `template: {}` ⇒ `ParamValidationError`；异常后 `template_path().empty()` 且 `getBlueprint("CepMeshInterconnect") == bp1`。
- [ ] **T3（AC-3）**：增加独立 TEST_CASE `D5-GAP AC-3`：`BlueprintGuard` 非空旧值恢复（old.json → guard 内 new.json → 作用域结束恢复 old.json；外层失败安全清理最终回 `nullopt`）。
- [ ] **T4（AC-4）**：构建并运行 `[blueprint_registry]` 与 `[tlm_unit][blueprint]`；运行 `openspec validate cpptlm-tlm-unit-d5-blueprint-registry-test-gaps --strict`；确认 `git diff --name-only` 仅测试文件 + change 文档（`.rddf/` 台账允许）；如需 verifier，按常规验收留痕。
