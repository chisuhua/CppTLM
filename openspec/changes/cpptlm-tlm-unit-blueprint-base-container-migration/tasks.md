# Tasks: cpptlm-tlm-unit-blueprint-base-container-migration

- [x] **T1（AC-1 基座 helper）**：`include/utils/blueprint_contract.hh` 增 `load_blueprint(path)`（`loadAndInclude` + `validate_blueprint`）+ `copy_blueprint_instances(...)`；不新建容器基类/不改继承树。
- [x] **T2（AC-1 迁移三入口）**：`src/tlm/cluster/compute_cluster.cc`（`load_blueprint` + `copy_blueprint_instances`）· `include/tlm/cep/cep_mesh_interconnect.hh`（`load_blueprint`）· `src/tlm/cluster/apu_soc.cc`（两处 `load_blueprint`）迁移；保留 `cu_count` 钳位、`cu{i}` 命名、`cu_template` 空早退、`ApuSoC` 包装语义。
- [x] **T3（AC-2 测试）**：`test/test_tlm_unit_blueprint_contract.cc` 增 base helper 与 `ComputeCluster` 行为保持用例；既有负例/正控保持。
- [x] **T4（AC-3 回归）**：构建；`[tlm_unit][blueprint]` · `[simmodule][gpu]` · `[cep][e2e][mesh]` · `[e2e][config][new-configs]` · `[tlm_unit]` 全绿；ctest `blueprint_contract_check` 绿；`openspec validate --strict` valid；docs/agents 闸通过。
- [ ] **T5（AC-4 边界守卫）**：diff 不含 `TlmUnit` 继承/端口平面/JSON 键/公开 API 变更；验收报告落 `.rddf/reviews/cpptlm-tlm-unit-blueprint-base-container-migration-verify.md`；交接 verifier。
