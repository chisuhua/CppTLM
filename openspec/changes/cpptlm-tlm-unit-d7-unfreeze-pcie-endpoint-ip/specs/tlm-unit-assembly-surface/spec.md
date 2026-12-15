## MODIFIED Requirements

### Requirement: tlm-unit-frozen-surface

装配面实施 SHALL 保持 `ADR-DGPU-08` §2.4 的 **4 个冻结头**零 diff；真实路径 SHALL 为 `include/abi/cpptlm_emulator.h`、`include/tlm/gpu/pcie_endpoint_tlm.h`、`include/bundles/pcie_bundles_tlm.hh`、`include/tlm/gpu/pcie_display_device.hh`（`ADR-X.22` 2026-12-15 SU：`include/tlm/pcie/pcie_endpoint_ip.hh` 已移出冻结集，`INV-CEP-07-IC5` 无独立真实冻结路径）。

- `simulate_instantiate` 签名 SHALL NOT 变更（`void(const json&)`）。
- IC5 载体中磁盘不存在的路径 SHALL NOT 被引用为证据（恒真 / 假绿）。

#### Scenario: 冻结头零 diff 且签名不变

- **WHEN** 对上述真实路径执行 `git diff`，并尝试把 `simulate_instantiate` 返回值改 `bool`
- **THEN** 路径 diff SHALL 为空；签名改动 SHALL 编译必红（变异）
