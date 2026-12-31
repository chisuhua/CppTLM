## MODIFIED Requirements

### Requirement: PcieDisplayDevice injected 端 (set_backing_store API)

PcieDisplayDevice **SHALL** 提供 `set_backing_store(ptr, size)` API (owner/injected 两级; 现行依据 `docs/pcie/display-device-mvp.md` §v1.2), 接收 Board-owned backing。

#### Scenario: set_backing_store 接收注入
- **WHEN** `PcieDisplayDevice::set_backing_store(ptr, size)` 被调用
- **AND** `ptr != nullptr && size > 0`
- **THEN** 内部 `backing_store_ = ptr; backing_size_ = size;`
- **AND** `framebuffer_size()` SHALL 返回 `backing_size_` (优先于 `attach_framebuffer_for_testing` 路径)

#### Scenario: 优先级 backing > framebuffer
- **WHEN** `set_backing_store()` **已**被调用 (D3a-1 注入)
- **AND** `attach_framebuffer_for_testing()` **也已**被调用 (测试用)
- **THEN** `framebuffer_size()` SHALL 返回 `backing_size_` (D3a-1 injected 优先)
- **AND** `framebuffer_data()` SHALL 返回 `backing_store_` (D3a-1 injected 优先)
- **注**: 测试 attach_framebuffer_for_testing 路径仅在 backing 未注入时生效 (兼容)

#### Scenario: 冻结面零修改
- **WHEN** PcieDisplayDevice 添加 `set_backing_store()` 方法
- **THEN** **SHALL NOT** 修改现有 API (attach_framebuffer_for_testing / framebuffer_size / mmio_write / 等)
- **AND** 现有 24 cases `[pcie][pcie-display]` SHALL 全绿 (零回归)

---

### Requirement: bind_display_backings() init 期调用

DGpuBoard **SHALL** 在 `init()` 期调用 `bind_display_backings()`, 类比 `bind_memory_backings()` (per D-AXI v1.4)。

#### Scenario: init 期注入顺序
- **WHEN** `DGpuBoard::init()` 调用
- **THEN** SHALL 调用顺序: `bind_memory_backings()` → `bind_display_backings()` → 后续 init
- **AND** `bind_display_backings()` SHALL 在 `display_fb_size()` > 0 时分配 backing
- **AND** SHALL 调用 `soc_->getInternalInstance("pcie_display")` 查找 PcieDisplayDevice
- **AND** 找到 SHALL 调 `set_backing_store(ptr, size)` 注入

#### Scenario: pcie_display 实例缺失处理
- **WHEN** soc 缺 `pcie_display` 实例
- **THEN** `bind_display_backings()` SHALL 输出 WARN 日志
- **AND** SHALL **NOT** throw / abort (软失败原则; 现行依据 `docs/designs/dgpu-board/architecture.md`)
- **AND** `display_fb_storage_` SHALL 释放 (避免泄漏)

#### Scenario: backing 析构顺序
- **WHEN** `DGpuBoard` 析构
- **THEN** `display_fb_storage_` SHALL 在 PcieDisplayDevice 析构之后释放
- **AND** 沿用 `vram_storage_` 析构模式 (析构顺序协议化; 现行依据 `docs/designs/dgpu-board/architecture.md`)

---

### Requirement: 23 ABI 冻结 + 0 新增

D3a-1 **SHALL NOT** 修改 23 ABI 签名 (现行依据 `ADR-088` §D5 —— 跨仓 Hub 仓 · 本仓无正文，须经 Hub 核实)。

#### Scenario: cpptlm_emulator.h 零 diff
- **WHEN** D3a-1 实施完成
- **THEN** `include/abi/cpptlm_emulator.h` SHALL 零修改 (签名级 + 二进制级)
- **AND** `include/tlm_legacy/gpu/pcie_endpoint_ip.h` SHALL 零修改 (冻结面现行依据 `ADR-X.22` V22-20 / `ADR-X.24` V24-7)
- **AND** PcieDisplayDevice 新增 `set_backing_store()` **不**是 ABI 函数 (per ADR-088 §D5 例外条款: 内部 C++ API)

#### Scenario: driver 视角闭环不破
- **WHEN** UE driver 通过 23 ABI 调用 (`cpptlm_emulator_create` + `cpptlm_emulator_mmio_write/read` 等)
- **AND** 加载 `configs/dgpu_soc_minimal_v1.json`
- **THEN** 8 ABI 步骤 SHALL 全部返回 0 / 接受 deferred (per minimal-dgpu-soc-test-coverage spec)
- **AND** `[abi][minimal_dgpu_soc]` 10 cases SHALL 全绿

---
