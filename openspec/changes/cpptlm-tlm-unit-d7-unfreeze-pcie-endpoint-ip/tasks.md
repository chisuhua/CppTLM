# Tasks: cpptlm-tlm-unit-d7-unfreeze-pcie-endpoint-ip

- [x] **T1（AC-1 / AC-2 前半）** 修 bogus 路径：`test/test_cep_module_factory_seam.cc`（3 条）、
      `test/test_cep_engine_and_numbering_contract.cc`（`pcie_bundles_tlm.hh` 1 条 + 删 `pcie_endpoint_ip.hh` 项）、
      `test/test_tlm_unit_poc_verification.cc`（3 条同型 bogus）；每个守卫路径补
      `std::filesystem::exists` + `git ls-files --error-unmatch` 断言。
- [x] **T2（AC-1③）** 三处冻结守卫补 `baseline != HEAD` 断言（防 `*_BASELINE_COMMIT=HEAD` 全绿）。
- [x] **T3（AC-2）** `seam` frozen 向量移除 `pcie_endpoint_ip.hh`（保留 3 个 PCIe 头）；
      IC5 manifest 只留 3 个 PCIe 头 + ABI；`cpptlm_emulator.h` 独立 case 保留。
- [x] **T4（AC-3）** `test/test_tlm_unit_kernel.cc` A-13 `must_not_change` 移除
      `include/tlm/pcie/pcie_endpoint_ip.hh`；同日 P4 R3/F-14 覆盖补全又解冻
      `include/core/event_queue.hh`（`EventQueue::run` delete Event；替代判据 `V6-R3`）
      ⇒ 当前 4 条冻结头（原 AC-3 的 5 条含 `event_queue.hh`，已随本批更新）；
      `must_change` 3 条正控保留。
- [x] **T5（AC-4④ / AC-5）** 新增 `D7-AC4④`：`PcieEndpointIP` 声明面（成员函数签名 + override 集）
      与钉死基线一致 + 负控；新增 `D7-AC1`：守卫路径存在/跟踪 + baseline != HEAD。
- [x] **T6（AC-4①）** 新增 `D7-AC4①`：`PcieTlpBundle` / `MsiXDeliveryBundle` 字段宽度清单快照
      + TLP golden 载体存在 + 负控。
- [x] **T7（AC-8）** `design.md` 记录解冻理由/替代判据/A-13 移除/既往 IC5 复核/不对称登记；
      同步 `include/core/sim_module.hh`、`test/test_nested_failure_propagation.cc`、
      `src/tlm/pcie/pcie_endpoint_ip.cc`、`docs/implementation/module-param-baseline.md` 失效注释。
- [x] **T8（AC-4②③ / AC-6 / AC-7）** 终验：`[tlm_unit]` 166 cases / 1427 assertions 全绿（含
      `[tlm_unit][guard]`）；`[cep][module-factory-seam]` 359 assertions 全绿（23 ABI 零 diff case 在内）；
      `[cep][null-engine]` 1264 assertions 全绿；`[pcie]` 453 cases / 36777 assertions 全绿；
      `[e2e]` 159 cases / 7548 assertions 全绿；`openspec validate cpptlm-tlm-unit-d7-unfreeze-pcie-endpoint-ip --strict` = valid。
      证据：`.rddf/reviews/tlm-unit-test-coverage-audit.md`；`[poc_ledger]` 6/202 全绿。
