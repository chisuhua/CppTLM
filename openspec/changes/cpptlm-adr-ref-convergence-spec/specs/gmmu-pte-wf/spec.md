## MODIFIED Requirements

### Requirement: gc-frozen-surface-zero-diff (Hard Invariant)

本 change SHALL 保持 23 ABI 零 diff + 5 frozen headers 零 diff (23 ABI 现行依据 `ADR-088` §D5；5 frozen headers 现行依据 `ADR-X.22` V22-20 / `ADR-X.24` V24-7 + AGENTS.md H3). 修改范围**仅限于**: GmmuTLM wire-format, SocInternalNoc route_flit 升级, DGpuBoard bind_memory_backings lambda 删除, JSON connection 调整.

#### Scenario: 23 ABI 签名零变更

- **GIVEN** `git diff HEAD -- include/abi/` 检查
- **THEN** output 为空 (per ADR-088 §D5)

#### Scenario: 5 frozen headers 零 diff (per AGENTS.md 锁定)

- `include/abi/cpptlm_emulator.h`: 0 diff
- `include/tlm_legacy/gpu/pcie_endpoint_tlm.h`: 0 diff
- `include/tlm_legacy/gpu/pcie_display_device.hh`: 0 diff
- `include/tlm_legacy/pcie/pcie_bundles_tlm.hh`: 0 diff
- `include/tlm_legacy/pcie/pcie_endpoint_ip.hh`: 准 frozen (AddChang B 准 frozen, additive only); 本 change 不动

#### Scenario: GMMU translate 异步路径 back-compat

- **GIVEN** `gmmu.translate(iova, size, &paddr)` 公共 API
- **WHEN** mem_view_ 注入 (现有 timing-mode `translate_timing()` 路径)
- **THEN** sync 路径 (timing-mode) 保持行为不变
- **AND** mem_view_ 注入 (functional mode) 走 async chip-internal AXI PTE fetch 路径

---
