## MODIFIED Requirements

### Requirement: Freeze Surface Untouched

D-AXI SHALL NOT modify any freeze surface file (pcie_endpoint_tlm.h / cpptlm_emulator.h / pcie_display_device.hh / pcie_bundles_tlm.hh)。**Where**: `include/tlm_legacy/gpu/pcie_endpoint_tlm.h` + `include/abi/cpptlm_emulator.h` + `include/tlm_legacy/gpu/pcie_display_device.hh` + `include/bundles/pcie_bundles_tlm.hh`

#### Scenario: pcie_endpoint_tlm.h not modified
- **WHEN**: `git diff HEAD -- include/tlm_legacy/gpu/pcie_endpoint_tlm.h`
- **THEN**: 输出为空 (PcieEndpointTLM 4 端口冻结头保持不变)

#### Scenario: cpptlm_emulator.h not modified
- **WHEN**: `git diff HEAD -- include/abi/cpptlm_emulator.h`
- **THEN**: 输出为空 (ABI 冻结)

#### Scenario: pcie_display_device.hh not modified
- **WHEN**: `git diff HEAD -- include/tlm_legacy/gpu/pcie_display_device.hh`
- **THEN**: 输出为空 (D1 保持不变)

#### Scenario: pcie_bundles_tlm.hh not modified
- **WHEN**: `git diff HEAD -- include/bundles/pcie_bundles_tlm.hh`
- **THEN**: 输出为空 (PcieTlpBundle board-level 边界保持不变; D-AXI 新建 AxiMemBundle 严格分离)

---
