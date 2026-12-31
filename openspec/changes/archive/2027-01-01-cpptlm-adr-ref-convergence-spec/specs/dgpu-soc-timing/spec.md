## MODIFIED Requirements

### Requirement: 共享 vram_storage_ 真源 (per TInv-1, timing-mode 适用)

DGpuBoard::vram_storage_ SHALL 仍是 SoC 全部访存的唯一 backing owner (单一 VRAM 真源; 现行依据 `docs/pcie/driver-visible-minimal-soc.md` §3.1)。timing-mode **不**重新分配 vram_storage_;与 minimal_v1 **同一份 backing**。

#### Scenario: backing 注入 timing-mode

- **GIVEN** `simulation_mode_=Timing`, `DGpuBoard::vram_storage_` 已分配 (8GB default-init)
- **WHEN** `DGpuBoard::bind_memory_backings()` 调用
- **THEN** MemoryTLM::set_backing_view(vram_storage_.get(), vram_size_) 调用
- **AND** MemoryTLM 写入 backing 字节立即对 Crossbar / SDMA / GMMU 可见(同 cycle 内,per TInv-2 强 ordering)

#### Scenario: backing 路径与 functional-mode 同一来源

- **GIVEN** timing-mode 与 functional-mode 同一 DGpuBoard 实例(共享 vram_storage_)
- **WHEN** 切换 `simulation_mode` JSON 字段
- **THEN** 同一 vram_storage_ 真源
- **AND** 不需要重新分配 (v1.4 B7; 现行依据 `docs/pcie/driver-visible-minimal-soc.md` §3.1)

---
