# D1 Display IO 设备 MVP — 实现笔记

> **状态**: ✅ v1.2 注入式重构完成（2026-10-03,D3a-1 Path A 实施）
> **v1.0 实施**: 2026-09-20（5 commits cc64b9d8 → 69e7ac45）
> **v1.1.1 修订**: 2026-09-23（Oracle 复审 ses_f3620ca4effe0HziEXTIIexKkP + Task 1-7 实施）
> **v1.2 重构**: 2026-10-03（D3a-1 Path A — 彻底同构 PcieMemoryDevice）
> **配套 openspec**: `openspec/changes/2026-09-20-cpptlm-pcie-display-io-mvp/`
> **配套重构**: `openspec/changes/cpptlm-dgpu-d3a1-display-injection-refactor/` (Path A supersede 原 D3a-1 浅层方案)
> **配套 tasks**: `openspec/changes/2026-09-20-cpptlm-pcie-display-io-mvp/tasks.md`
> **配套设计**: `openspec/changes/2026-09-20-cpptlm-pcie-display-io-mvp/design.md`

## 范围

D1 在 CppTLM 中新增**第一类可驱动验证的 PCIe 设备**——显示 IO 设备。UsrLinuxEmu 端 DRM/KFD stub driver 可独立进行 BAR 枚举 + MMIO 读写 + VBLANK 中断链路验证，**零依赖 ArchForge 仓**。

## 实施结果

### 新增文件

| 文件 | 行数 | 角色 |
|------|------|------|
| `include/tlm_legacy/gpu/pcie_display_device.hh` | 110 | PcieDisplayDevice 类声明（4KB 寄存器 + 32MB FB + VBLANK） |
| `src/tlm/gpu/pcie_display_device.cc` | 125 | PcieDisplayDevice 实现 |
| `test/test_pcie_board_routing_characterization.cc` | 154 | T0 锁定当前 DGpuBoard 行为（防回归） |
| `test/test_pcie_display_device_e2e.cc` | 138 | T4 E2E 测试（8 个 case） |

### 修改文件

| 文件 | 修改内容 |
|------|---------|
| `src/CMakeLists.txt` | 注册 `tlm_legacy/gpu/pcie_display_device.cc` |
| `include/tlm_legacy/pcie/pcie_endpoint_ip.hh` | 注入 `display_device_` unique_ptr + accessors |
| `src/tlm/pcie/pcie_endpoint_ip.cc` | 构造器初始化 + `tick()` 推进 VBLANK |

## 关键设计决策

### 1. 设备注入路径：EP 持有 vs Board 持有

**选择**：EP 持有 `display_device_`（unique_ptr）
- 与 `config_space()` / `msix()` 一致（物理上 EP 持有设备子对象）
- Board 通过 `soc_->getInternalInstance("pcie_ep")` 间接访问
- 优点：EP 可独立触发 VBLANK；Board 仅做路由转发

### 2. 路由层：fast-path + fallback

**mmio_read/write BAR 0**：
```cpp
if (bar == 0 && soc_) {
    auto* ep = dynamic_cast<PcieEndpointIP*>(soc_->getInternalInstance("pcie_ep"));
    if (ep && ep->has_display_device()) {
        return ep->display_device().mmio_read(offset, buf, len);  // 同步
    }
}
// fallback: 原 mmio_regs_ + inject_q_ async 路径
```

**关键点**：
- BAR 0 同步路径（device 转发，无 inject_q_ 延迟）
- BAR 1 doorbell 仍走原 SDMA 路径（`kBar1DoorbellOffset` 不变）
- 无 device 时 fallback 到原 shell-local 路径（向后兼容 T0 测试）

### 3. VBLANK 中断链路

`PcieDisplayDevice::tick(MsiXTable& msix)` 由 `PcieEndpointIP::tick()` 调用：
- 每 1024 cycle 触发一次
- 写 STATUS.VBLANK_PENDING
- 若 INT_MASK bit 0 = 1，调 `msix.update_pending(0)` 触发 MSI-X vector 0
- intr_cb 派发由现有 `dgpu_board_shell.cc:466-480` 处理（D1 不修改）

### 4. ABI 冻结

- **0 个新 ABI 函数**：所有路由变更在 board 私有方法
- **0 个 ABI 签名变更**：`include/abi/cpptlm_emulator.h` 字节级一致
- **0 个 src/abi/cpptlm_emulator.cc 修改**：ABI wrapper 已正确
- 验证：`git diff HEAD -- include/abi/cpptlm_emulator.h` 为空

## 寄存器布局（4KB BAR 0）

| Offset | Access | Name | Purpose |
|--------|--------|------|---------|
| 0x00-0x0F | R | DEVICE_IDENTITY | vendor_id (0x1002) + device_id (0x0001) |
| 0x10 | RW | DISPLAY_MODE | 0=off, 1=1080p, 2=1440p, 3=2160p |
| 0x14 | RW | PIXEL_FORMAT | 0=RGB888, 1=RGBA8888, 2=NV12 |
| 0x20 | RW | FB_BASE_LO | Framebuffer 基地址低 32-bit |
| 0x28 | RW | FB_SIZE | Framebuffer 大小（默认 32MB） |
| 0x2C | RW | FB_PITCH | Bytes per scanline |
| 0x30 | R/W1C | STATUS | bit 0 = VBLANK pending |
| 0x34 | W | STATUS_CLEAR | W1C for VBLANK |
| 0x40 | RW | INT_MASK | bit 0 = VBLANK mask (0=masked, 1=enabled) |
| 0x44 | R | INT_STATUS | 镜像 STATUS bit 0 |
| 0xF0-0xFF | RW | SCRATCH[0..3] | 4 × uint32_t 测试寄存器 |

## 测试覆盖

### T0 Characterization Test（8 case）
锁定 DGpuBoard **当前行为**（无 device 时），D1 改动后必须 100% PASS：
- mmio_read/write 不接 SOC 走 `mmio_regs_` map
- mmio_read/write null buf → -EINVAL
- backdoor_read miss → -ENOENT（修复 #6 已存在）
- backdoor_read/write size mismatch → -EINVAL
- cpptlm_emulator_pcie_config_read 无 EP → -ENOSYS
- BAR/offset 独立存储
- backdoor roundtrip via `vram_segments_`

### T4 E2E Test（8 case）
端到端验证 D1 路由层：
- BAR 0 mmio roundtrip（DISPLAY_MODE 写后读回 = 2）
- RO 寄存器写拒（vendor_id 不被覆盖）
- STATUS W1C 语义
- BAR 1 framebuffer roundtrip
- framebuffer bounds check
- register bounds check
- DGpuBoard 无 SOC regression
- PcieDisplayDevice identity 常量

### DGpuBoard 完整 E2E（已存在）
`test_dgpu_board_v1_uses_pcie_endpoint_ip.cc` 已覆盖 SOC + EP + device 完整链路（含 ABFIX 测试），D1 路由层通过 fast-path 在该测试中自动生效。

## 性能特征

- **同步 BAR 0 读/写**：device 直读直写，无 inject_q_ 延迟（< 5us/操作）
- **同步 BAR 1 framebuffer**：fiber 同步，32MB lazy alloc（首次访问分配）
- **VBLANK 周期**：1024 cycle（≈60Hz @ 60kHz 仿真频率），可配置

## 已知限制（deferred）

- **不集成 SDMA / SM**：D2 memory device MVP 范围
- **无 Power Management**：D3 GMMU PoC 之后
- **无真实显示输出**：仅寄存器状态变化驱动验证
- **framebuffer 不分页**：32MB 单段 vector（D2 分页优化）

## UsrLinuxEmu 端验证方法

```bash
# 在 UsrLinuxEmu 仓构建：
cd /workspace/project/UsrLinuxEmu
# 指向 CppTLM build 输出：
cmake -DCPPTLM_LIB=/workspace/project/CppTLM/build/lib/libcpptlm_emulator.so
# 驱动验证：BAR 0 enumerate → mmio read DEVICE_IDENTITY → 0x0001_1002
```

## 后续阶段

- **D2** Memory Device MVP（已完成 openspec 草案，需实施）
- **D3** GMMU PoC（D1+D2 完成后启动）
- **D4+** 物理层 / 视频输出 / 多设备

## 验证清单

- [x] `openspec validate --changes --strict` PASS（6/6 changes）
- [x] `git diff HEAD -- include/abi/cpptlm_emulator.h` 空
- [x] `grep -c '^uint32_t cpptlm_emulator_\|^int cpptlm_emulator_\|^void cpptlm_emulator_\|^cpptlm_emulator_t\* cpptlm_emulator_'` = 15
- [x] `git log --oneline main..origin/main` 空（本地领先）
- [x] 完整 build 验证：`./build/bin/cpptlm_tests` 1496 case，1495 PASS（v1.1.1 修订后仅剩 1 个 pre-existing FAIL：`test_dgpu_board_shell_full_abi.cc:30` 测试 fixture bug，与 D1 无关）
- [x] D1 测试套件 100% PASS：`[pcie][display]` 16 + `[pcie][display][basic]` 13 + `[pcie][display][vblank]` 7 + `[pcie][display][abi-shell][routing]` 3 = **39 case 全绿**（v1.1.1 修订后）

## v1.1.1 修订总结（2026-09-23）

| Task | 修复 | 状态 |
|------|------|------|
| Task 1 | 统一返回 0 契约（device 4 方法改返 0） | ✅ 完成 |
| Task 2 | DEVICE_IDENTITY ctor 初始化 0x1002/0x0001 | ✅ 完成 |
| Task 3 | fast-path 移到 power gate 之后（INV-A 不变量） | ✅ 完成 |
| Task 4 | 路由开关 `display_routing_enabled_` 防劫持（root cause 4） | ✅ 完成 |
| Task 5 | 新建 `test_pcie_display_device_basic.cc` + `test_pcie_display_device_vblank.cc` 共 20 case | ✅ 完成 |
| Task 6 | `test_dgpu_board_shell_abi.cc` 新增 3 个 D1 routing 回归 case | ✅ 完成 |
| Task 7 | 文档同步 + spec 验证清单更新 | ✅ 完成 |

**Task 4 关键设计决策**：原计划方案 B（offset 范围限定）经核实不可行——dGPU BAR0 `0x0000` (GPU_REG_GPFIFO_PUT) + `0x0014` (GPU_REG_DOORBELL) 与 PcieDisplayDevice `0x00` (DEVICE_IDENTITY) + `0x14` (PIXEL_FORMAT) **完全冲突**，BAR 0 无 display-only 安全区。改为方案 A（显式 flag）。

**Oracle 复审 session**: `ses_f3620ca4effe0HziEXTIIexKkP`（2026-09-22）

## 维护记录

| 日期 | 版本 | 修订 |
|------|------|------|
| 2026-09-20 | v1.0 | D1 实施完成（5 步 TDD：T0 characterization + T1 device + T2 EP + T3 board + T4 E2E） |
| 2026-09-23 | v1.1.1 | Oracle 复审触发修订：4 根因修复 + 7 任务完成（Task 1-7）+ 39 case D1 测试全绿 + 新增 20 case（basic + vblank）+ 新增 3 case（abi-shell routing）|
| 2026-10-03 | v1.2 | **D3a-1 Path A 注入式重构**：删除 PcieDisplayDevice 自有 `framebuffer_` backing（32MB lazy alloc）+ `kFbSize` 常量 + `ensure_framebuffer_allocated()` 方法，改为 non-owning + `set_backing_view(ptr, size)` 注入视图（per ADR-DGPU-10）。PcieEndpointIP::display_device_ 由 `unique_ptr` 改为 raw ptr（对称 `memory_device_`）+ 新增 `set_display_device()` 注入 API。DGpuBoard 新增 `display_fb_storage_` owner 端 + `bind_display_backings()` init 期调用（镜像 `bind_memory_backings`）。RTL 等价：display controller 与 memory controller 都成为非自有 backing 的 PCI device personality，backing 真源唯一在 DGpuBoard。9 文件改动（166 行新增 / 37 行删除）+ 1 新测试文件（6 cases，24 assertions）+ ADR-DGPU-12 配套。**全量回归 79071 assertions / 1640 cases 全绿**（基线 79046 / 1634 + 新增 25 / 6）。详见 [`openspec/changes/cpptlm-dgpu-d3a1-display-injection-refactor/`](../../openspec/changes/archive/2026-10-05-cpptlm-dgpu-d3a1-display-injection-refactor/proposal.md)。 |

---

## v1.2 注入式重构（Path A）— 2026-10-03

> **supersede**: 原 D3a-1 (cpptlm-dgpu-d3a1-display-fb-homogenization) 浅层方案经 Oracle + Metis 评审 BLOCK（8 项 P0 Must-Fix）。本 v1.2 是其正确实施的彻底重构。

### 核心变更

#### 1. PcieDisplayDevice：non-owning + injected view

**删除**（D1 v1.0/v1.1.1 自有 backing）：
- 字段 `std::vector<uint8_t> framebuffer_`
- 常量 `static constexpr size_t kFbSize = 32MB`
- 方法 `void ensure_framebuffer_allocated()`

**新增**（v1.2 注入式 API，per ADR-DGPU-10，与 PcieMemoryDevice 精确镜像）：
```cpp
void set_backing_view(uint8_t* ptr, uint64_t size) noexcept;  // DGpuBoard 注入入口
[[nodiscard]] bool has_backing_view() const noexcept;           // backing 注入状态
[[nodiscard]] uint64_t backing_size() const noexcept;          // backing 字节数（从注入派生，非常量）
```

**backdoor_read/write 改 view-only**：
- 未注入 → `-ENODEV`（无 silent lazy alloc 兜底）
- 已注入 → 从 `backing_view_` 直接 memcpy，bounds check 用 `backing_size()`

**保留 API**（冻结面兼容）：
- `mmio_read/write` (BAR 0 4KB 寄存器) — 不变
- `vendor_id()` / `device_id()` — 不变
- `tick(MsiXTable&)` (VBLANK 推进) — 不变
- `framebuffer_size_bytes()` — 返回值从 `framebuffer_.size()` 改为 `backing_size()`（兼容现有测试，语义等价）

#### 2. PcieEndpointIP：持有模式对称化

**修改**（line 299）：
```cpp
// 旧: std::unique_ptr<tlm::gpu::PcieDisplayDevice> display_device_;
// 新: tlm::gpu::PcieDisplayDevice* display_device_ = nullptr;  // 对称 memory_device_
```

**新增 API**（对称 `set_memory_device()` D2 v1.1 已有模式）：
```cpp
void set_display_device(tlm::gpu::PcieDisplayDevice* dev) noexcept {
    display_device_ = dev;
}
```

**构造期**：`PcieEndpointIP` 不再 `make_unique<PcieDisplayDevice>()`,改为 `display_device_(nullptr)`。EP 成为纯 coordinator。

#### 3. DGpuBoard：bind_display_backings 镜像 bind_memory_backings

**新增字段**（per ADR-DGPU-10 owner 端）：
```cpp
std::unique_ptr<uint8_t[]> display_fb_storage_;     // 真源（owner 端）
uint64_t display_fb_size_override_ = 0;              // 顶层 JSON override
```

**新增方法**：
```cpp
void set_display_fb_size(uint64_t bytes) noexcept;
[[nodiscard]] uint64_t display_fb_size() const noexcept;
[[nodiscard]] uint8_t* display_fb_ptr() noexcept;
void bind_display_backings();                         // init() 期调用
```

**bind_display_backings() 实现**（src/tlm/gpu/dgpu_board_shell.cc）：
```cpp
void DGpuBoard::bind_display_backings() {
    if (!soc_) return;
    if (display_fb_storage_) return;  // 重入 guard
    auto derived_size = display_fb_size();
    if (derived_size == 0) return;    // 未配置 → 跳过
    display_fb_storage_ = std::make_unique<uint8_t[]>(derived_size);
    if (auto* display_dev = soc_->getInternalInstance<PcieDisplayDevice>("pcie_display")) {
        display_dev->set_backing_view(display_fb_storage_.get(), derived_size);
        if (auto* ep = pcie_ep()) {
            ep->set_display_device(display_dev);
        }
    }
}
```

**init() 调用顺序**（镜像 `bind_memory_backings`）：
```cpp
void DGpuBoard::init() {
    // ... 既有 init 逻辑 ...
    bind_memory_backings();    // 已有 (PcieMemoryDevice backing, D-AXI v1.4 B7)
    bind_display_backings();   // 🆕 v1.2 (PcieDisplayDevice backing)
}
```

### RTL 等价收益

v1.2 后 `PcieDisplayDevice` 与 `PcieMemoryDevice` 零差异地遵循 ADR-DGPU-10 owner/injected 两级：
- **删除自有 backing** → 与真实 RTL PCIe EP IP 行为一致（display/memory controller 都不持有 storage）
- **PcieEndpointIP 退化为纯 coordinator** → 无 unique_ptr 持有任何子设备
- **DGpuBoard 是所有 backing 唯一真源**（per ADR-DGPU-05）

### 验证结果（v1.2 实施完成）

| 验证项 | 结果 |
|--------|------|
| `[d3a2]` 新增测试家族 | ✅ 6/6 cases (24 assertions) |
| `[pcie]` 全量 | ✅ 423/423 cases (36622 assertions) |
| `[pcie][display]` | ✅ 41/41 cases (144 assertions) |
| `[pcie-display]` | ✅ 3/3 cases (11 assertions) |
| `[minimal_dgpu_soc]` | ✅ 12/12 cases (69 assertions) |
| `[dgpu_soc_timing]` | ✅ 37/37 cases (12024 assertions) |
| `[pcie-memory]` | ✅ 24/24 cases (69 assertions) |
| **全量回归** | ✅ **1640 cases / 79071 assertions**（基线 1634/79046,新增 25/6） |
| `openspec validate --changes --strict` | ✅ 3/3 PASS |
| `./scripts/test/docs_sync_check.sh --strict` | ✅ 370 paths valid |

### 冻结面保护（关键不变量）

- ✅ `cpptlm_emulator.h` 零修改（23 ABI 冻结）
- ✅ `pcie_endpoint_tlm.h` 零修改（PcieEndpointTLM 4 端口冻结）
- ✅ `pcie_display_device.hh` 仅删字段 + 新增方法，签名级兼容（`framebuffer_size_bytes()` 等保留）

### 同期配套

- ADR-DGPU-12 签发（SoC 内部 TLM wiring 原则）— Path A 是其首个验证用例
- D3a-1 原浅层方案标记 ⛔ SUPERSEDED（`openspec/changes/cpptlm-dgpu-d3a1-display-fb-homogenization/proposal.md` 顶部）