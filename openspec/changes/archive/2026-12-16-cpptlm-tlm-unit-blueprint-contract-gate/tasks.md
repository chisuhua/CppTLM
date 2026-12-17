# Tasks: cpptlm-tlm-unit-blueprint-contract-gate

- [x] **T1（AC-1 共享校验）**：新增 `include/utils/blueprint_contract.hh`（`cpptlm::blueprint::validate_blueprint(bp, path)`），违例抛 `std::runtime_error` 且消息含蓝图路径：缺 `modules` / 非数组 / 空数组 / 含 `outputs` / 含 `inputs`。
- [x] **T2（AC-1 接入三入口）**：`src/tlm/cluster/compute_cluster.cc` · `include/tlm/cep/cep_mesh_interconnect.hh` · `src/tlm/cluster/apu_soc.cc` 加载蓝图后装配前调用共享校验（ApuSoC 对 `cpu_topology`/`gpu_topology` 各一次）；删除 `CepMeshInterconnect` 原手写非空检查。
- [x] **T3（AC-1 测试）**：新增 `test/test_tlm_unit_blueprint_contract.cc`（`[tlm_unit][blueprint]`）：三入口 × {缺 modules, 非数组, 空数组, outputs, inputs} 负例（断言错误含路径）+ 三入口合法蓝图正控。
- [x] **T4（AC-2 契约闸）**：新增 `scripts/test/tlm_unit_blueprint_contract_check.sh`（扫描 `configs/templates/*.json` + `configs/interconnect/*.json`；非空 modules / 无 outputs/inputs / type ∈ 运行时注册表；含反向自测）；`test/CMakeLists.txt` 注册 ctest `blueprint_contract_check`。
- [x] **T5（AC-3 回归与 AC-4 同步）**：构建通过；`[tlm_unit]` · `[simmodule][gpu]` · `[cep][e2e][mesh]` · `[e2e][config][new-configs]` 全绿；`blueprint_contract_check` 全绿；`openspec validate cpptlm-tlm-unit-blueprint-contract-gate --strict` valid；`docs_sync_check.sh --strict` + `agents_md_lint.py --all --strict` 通过；交接 architect 回填 doc16 V16-4。
