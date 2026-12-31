## MODIFIED Requirements

### Requirement: resizable-bar-abi-entry (v1.1 删除)

`cpptlm_emulator_resize_bar()` SHALL **不实现** (v1.1 删除). HostPcieTestStub 通过既有 `DGpuBoard::resize_bar()` C++ 入口触发 resize.

#### Scenario: HostPcieTestStub trigger_resize_bar() 入口 (per AC G4, v1.1 改写)

- **GIVEN** `DGpuBoard* board` (per `cpptlm_emulator_create("configs/dgpu_*.json")`)
- **WHEN** `HostPcieTestStub(board, config).trigger_resize_bar(2, 0x100000000ULL)` (uint64) 调
- **THEN** 转发到 `board->resize_bar(2, 0x100000000)` → `PcieEndpointIP::handle_resize_bar(2, 4GB)` → `ResizableBarRuntime::commit()`
- **AND** **0 新增 ABI 函数** (per CRITICAL C2: 0 新增 ABI 约束 —— 现行依据 `ADR-088` §D5（跨仓 Hub 仓 · 本仓无正文，须经 Hub 核实）)
- **AND** `find include/abi/cpptlm_emulator_resizable_bar.h` = 0 匹配 (v1.1 删除确认)

---
