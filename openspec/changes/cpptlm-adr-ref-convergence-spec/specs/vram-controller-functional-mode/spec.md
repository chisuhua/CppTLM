## MODIFIED Requirements

### Requirement: vc-frozen-surface-zero-diff (新, Hard Invariant)

本 change SHALL 保持 4 frozen headers 零 diff + 23 ABI 签名零变更.

#### Scenario: frozen headers 零 diff

- **GIVEN** 本 change 实施完成 (T6 阶段)
- **WHEN** `git diff HEAD -- <4-frozen-headers>` 检查
- **THEN** 4 frozen headers 各自 **0 行变化**:
  - `include/abi/cpptlm_emulator.h` (per ADR-088 §D5)
  - `include/tlm_legacy/gpu/pcie_endpoint_tlm.h`
  - `include/tlm_legacy/gpu/pcie_display_device.hh`
  - `include/tlm_legacy/pcie/pcie_bundles_tlm.hh`
  - `include/tlm_legacy/pcie/pcie_endpoint_ip.hh`

#### Scenario: 23 ABI 签名零变更

- **GIVEN** `git diff HEAD -- include/abi/` 检查
- **THEN** output 为空
- **NOTE**: 现行依据 `ADR-088` §D5（跨仓 Hub 仓 · 本仓无正文，须经 Hub 核实）+ AGENTS.md H3 不动约束; VramController 配置在 abi 层**之后** (DGpuBoard level)

---
