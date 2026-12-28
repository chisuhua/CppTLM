## MODIFIED Requirements

### Requirement: lwc-frozen-surface-zero-diff (新增, Hard Invariant)

本 change SHALL 保持 23 ABI 签名零变更 + 5 frozen headers 零 diff.

#### Scenario: 23 ABI 签名零变更

- **GIVEN** `git diff HEAD -- include/abi/` 检查
- **THEN** output 为空
- **NOTE**: 现行依据 `ADR-088` §D5（跨仓 Hub 仓 · 本仓无正文，须经 Hub 核实）+ AGENTS.md H3

#### Scenario: 5 frozen headers 仅新增 API (per H-B5 + H-B8)

- `include/abi/cpptlm_emulator.h`: 0 diff
- `include/tlm_legacy/gpu/pcie_endpoint_tlm.h`: 0 diff
- `include/tlm_legacy/gpu/pcie_display_device.hh`: 0 diff
- `include/tlm_legacy/pcie/pcie_bundles_tlm.hh`: 0 diff
- `include/tlm_legacy/pcie/pcie_endpoint_ip.hh`: 0 改动 (per v1.0.1 B-H1, 整段移除; quasi-frozen 0)

---
