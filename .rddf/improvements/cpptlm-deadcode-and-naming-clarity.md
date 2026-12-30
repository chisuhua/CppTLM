---
name: cpptlm-deadcode-and-naming-clarity
priority: P2
phase: phase-12
category: core-impl
type: chore
状态: "✅ **已批准**（2026-12-26 · user 会话指令「切 planner 起草 objective → 起提案 → 立项」· metis gap 分析已内联完成（6 检查面落盘于本文件六段）· 待 rdd-builder P0 生成 openspec proposal）"
主题: 工程健康度与技术债治理 (Health / Debt Remediation)
依赖: ADR-DGPU-08
来源: 2026-12-25 全量健康检查（2 个零引用头 · 1 个未注册模块 · 1 个仅测试可达 · AXI 文件名互换 · ns 当 cycle）
生成时间: 2026-12-26
---

# cpptlm-deadcode-and-naming-clarity: 死代码裁决 + 命名陷阱 + 时间单位语义收口

**主题**: 工程健康度与技术债治理 (Health / Debt Remediation)


## 架构依据

### 5.1 两个完全零引用的头文件（实测）

按「`#include` 命中数 = 0」判据（`src/` + `test/` + `include/` + `examples/` + `cpptlm/` 全域）：

| 头文件 | 行数 | 内容 | `#include` 命中 |
|---|---:|---|---:|
| `include/bundles/dgpu_bundles_tlm.hh` | ~90 | `Pm4DispatchBundle`（`:32`）· `CtaDescriptorBundle`（`:56`） | **0**（仅 2 处注释提及：`include/bundles/dma_bundles_tlm.hh:83` · `include/tlm_legacy/gpu/command_processor_mvp.hh:27`） |
| `include/tlm_legacy/pcie/pcie_acs_extended_cap.hh` | ~45 | `ACS_EXT_CAP_HEADER`（`:18`）· `install_acs_extended_cap`（`:21`）· `set_acs_bit_enabled`（`:33`） | **0**（仅 `include/tlm_legacy/pcie/AGENTS.md:24` 文本提及） |

⇒ 两组符号（5 个）**在全仓无任何调用点**，且头文件本身**从未被包含**。

⚠️ **必须区分的两种情况**（本 change 的核心判定）：
- (a) **设计草稿 / 未接线的能力** —— `pcie_acs_extended_cap.hh` 的命名与「PCIe ACS Extended Capability 安装 + Control Reg RMW」
  高度契合 `ADR-DGPU-08` 系列的 PCIe EP 能力面 ⇒ **可能是已规划未实施的能力** ⇒ 裁决 = **接线**或**明确标注为未实施**。
- (b) **被取代的旧资产** —— `dgpu_bundles_tlm.hh` 的两个 Bundle 是「PM4 Dispatch」与「CTA Descriptor」，
  而 PM4 的**实际实现**在 `include/tlm_legacy/gpu/command_processor_mvp.hh`（用 `dma_bundles_tlm.hh` 的
  `Pm4DispatchBundle`? ⇒ 需实测确认是否**同名不同定义**）⇒ 若已有等价物 ⇒ 裁决 = **删除**。

⇒ ⚠️ **不得凭文件名判断**「是草稿还是旧资产」⇒ AC-2 要求**逐条实测语义等价性**。

### 5.2 `PcieAxiBridgeIP`：未注册 ⇒ 不可实例化

`include/tlm_legacy/pcie/pcie_axi_bridge_ip.hh:32` 定义 `class PcieAxiBridgeIP : public SimModule`。
`include/modules_cluster.hh:74-81` 的注释明确写「PcieAxiBridgeIP **REMOVED from REGISTER_MODULE**」，
且全仓**无** `REGISTER_MODULE(PcieAxiBridgeIP)` / `REGISTER_MODULE_COMPOSITE_ONLY(PcieAxiBridgeIP)`。

引用实测：`src/tlm/pcie/pcie_axi_bridge_ip.cc:3` 包含其头（**src=1**）；`test/` = **0**。

⇒ 一个 **81 行**（`src/tlm/pcie/pcie_axi_bridge_ip.cc` 实测 27 行 / 6 注释行 —— 全 `src/` 注释密度最高）
的已编译实现，**无法通过 JSON 拓扑实例化**，且**零测试**。
⚠️ `include/modules.hh:39-44` 的注释说该宏「是**未来 composite 类型预留**」⇒ 与「已 REMOVED」并存 ⇒
**状态本身就不自洽**。

### 5.3 `LwcBusHub`：src=0 / test=2 ⇒ 仅测试可达

`include/tlm_legacy/lwc/lwc_bus_hub.hh:41`（header-only，AGENTS.md 记载「LWC 总线 hub（header-only, 32-port cap）」
+ 同步路由契约 + 32-port cap 编译期锁）。实测：`src/` = **0** 引用，`test/` = **2**
（`test/test_lwc_bus_hub.cc:22` · `test/test_param_effect_landing.cc:41`），已注册（`include/chstream_register.hh:204`）。

⚠️ AGENTS.md KEY INVARIANTS 把 LWC 列为**已交付能力**（「同步路由 + 32-port cap」⇒ 有 spec
`openspec/specs/lwc-bus-hub-mvp/spec.md`）⇒ 但**生产代码零引用** ⇒ 该能力**从未被真实拓扑使用**。

### 5.4 AXI 转换的文件名与函数名互换（命名陷阱）

实测（2026-12-25）：

| 文件 | 实际定义的函数 | 头文件声明 |
|---|---|---|
| `src/framework/axi4_signal_to_bundle.cc:11` | **`bundle_to_signal`** | `include/framework/axi4_signal_to_bundle.hh:58` |
| `src/framework/axi4_bundle_to_signal.cc:11` | **`signal_to_bundle`** | `include/framework/axi4_bundle_to_signal.hh:22` |

⇒ **文件名与函数名互换** ⇒ 任何人按文件名找实现都会找错 ⇒ 两文件各 29 行 / 16 字段**逐行镜像**。

### 5.5 ns 当 cycle 用（单位语义混用）

`src/tlm/gpu/pcie_bar_router_mvp.cc:83`：

```cpp
const uint64_t latency_cycles = Doorbell::MIN_LATENCY_NS; // 250 cycles (cycle_ns=1)
```

⚠️ 常量名带 `_NS`（纳秒），变量名带 `_cycles`（周期）⇒ **同一行混用两个单位**。
当前数值成立**只因**本仓的时间锚点是 `kSimCycleNs = 1`（`include/tlm_legacy/vram_controller_tlm.hh:43`：
「1 sim_cycle = 1 ns @ 1 GHz」）⇒ 任何对 `kSimCycleNs` 的改动都会**静默**改变这里的延迟语义。

⚠️ 全仓 ns↔cycle 换算**无单一锚点**，4 个模块各一套：
`src/tlm/gpu/doorbell_mvp.cc:37` · `src/tlm/gpu/pcie_bar_router_mvp.cc:83` ·
`src/tlm/gpu/gpu_mesh_noc_tlm.cc:37-56` · `include/tlm_legacy/vram_controller_tlm.hh:42`（1 GHz / 1 ns-per-cycle 锚）。

## 范围

- **In-Scope**：
  1. **2 个零引用头的裁决**：逐条实测语义（是否已有等价实现 / 是否是已规划能力）⇒
     **删除** or **接线并补测** or **明确标注「未实施 · 已规划」并登记**。三选一，逐个记录理由。
  2. **`PcieAxiBridgeIP` 裁决**：接线（补 `REGISTER_MODULE_COMPOSITE_ONLY` + 补测）or
     **标注「非工厂可实例化」+ 加守护测试**（防误入 JSON 拓扑）or **删除**。
  3. **`LwcBusHub` 裁决**：接线进真实拓扑 or **从生产注册面隔离**（保留为库能力）or **标注 + 补真实拓扑用例**。
  4. **AXI 文件名与函数名对齐**（消除互换陷阱）+ 把 16 字段的转换**收敛为一份字段清单驱动两个方向**
     （可选；若工期不足 ⇒ 只做改名）。
  5. **ns↔cycle 换算收敛到 `kSimCycleNs` 单一锚点** —— 至少修 `pcie_bar_router_mvp.cc:83` 这一处语义混用。
- **Out-Scope**：
  - ⛔ **不改 `include/abi/cpptlm_emulator.h`**（ABI 冻结面）。
  - ⛔ **不重构 `ModuleFactory::instantiateAll`**（⇒ 独立 change `cpptlm-module-factory-decomposition`）。
  - ⛔ **不收敛 `sharer_tracker.hh` 的 3 份同型实现 / `PcieTlpSerializer` vs `PcieTlpCodec` 双编码器**
    （缺 ADR「有意重复 vs 技术债」的判定 ⇒ objective §11 已登记为 backlog）。
  - ⛔ **不重构 `DGpuBoard` 的 4 条同形 MMIO / backdoor 路径**（与 `instantiateAll` 同文件面 ⇒ 排在其后）。
  - ⛔ **不改 `include/tlm_legacy/vram_controller_tlm.hh` 的 `kSimCycleNs` 值**（1 ns/cycle 是已签发 ADR 的锚点，
    per `ADR-DGPU-11`）—— 本 change 只**引用**它，不改它。

## Why

**不做的代价**：① 2 个零引用头（~135 行）+ 1 个 27 行实现 + 1 个 header-only hub = **「看起来是能力、实际不可达」的资产**，
⇒ 读者（人或 agent）会基于「仓里有 LWC hub / ACS capability」的错误前提做规划；
② AXI 文件名互换是**主动误导**：任何人（包括 agent）按文件名定位实现都会改错文件；
③ ns 当 cycle 用是**定时炸弹**：它今天成立只因 `kSimCycleNs == 1`，而这个值是 1 GHz 假设的文档化锚点
⇒ 任何频率相关改动会让这里**静默错**。

**为什么「裁决」比「删掉」是正确动作**：本仓的纪律（AGENTS.md 真源原则 + ADR 不可变）要求**决策可追溯**。
删除一个**已规划**的能力（如 ACS capability，若它对应某条 ADR 的未来路线）会**静默丢失决策** ⇒
正确动作是「接线」或「明确标注未实施 + 登记」⇒ 让决策**显式**。

**为什么 ns/cycle 收敛只做一处而不是全部 4 处**：4 处收敛涉及多个模块的延迟语义 ⇒ 工程量与风险都高
⇒ 本 change **只修语义混用最明确的一处**（`pcie_bar_router_mvp.cc:83`，ns 常量当 cycles 用），
其余 3 处登记为 backlog（⇒ objective §11）。⇒ 范围最小化。

**为什么 AXI 改名是低风险高收益**：改名（文件 + 头 + CMake 源列表）是纯机械操作 ⇒ 零行为变更，
但消除一个**主动误导**的陷阱 ⇒ 收益/风险比极高。

## What Changes

| # | 变更 | 文件 | 约束 |
|:--:|---|---|---|
| 1 | 2 个零引用头的**裁决落地** | `include/bundles/dgpu_bundles_tlm.hh` · `include/tlm_legacy/pcie/pcie_acs_extended_cap.hh` | 逐条实测语义后三选一；⛔ 不得「先删再说」 |
| 2 | `PcieAxiBridgeIP` 裁决落地 | `include/tlm_legacy/pcie/pcie_axi_bridge_ip.hh` · `src/tlm/pcie/pcie_axi_bridge_ip.cc` · `include/modules_cluster.hh` | 若接线 ⇒ 必须补 `REGISTER_MODULE_COMPOSITE_ONLY` + JSON 顶层实例化**必须失败**的守护测试 |
| 3 | `LwcBusHub` 裁决落地 | `include/tlm_legacy/lwc/lwc_bus_hub.hh` · `include/chstream_register.hh` | 裁决三选一（接线 / 隔离 / 标注 + 真实拓扑用例） |
| 4 | AXI 文件名 ↔ 函数名对齐 | `src/framework/axi4_signal_to_bundle.cc` ↔ `src/framework/axi4_bundle_to_signal.cc`（**互换回来**）+ 头文件 + `src/CMakeLists.txt` | 纯机械改名；**零行为变更**；CMake 源列表同步 |
| 5 | AXI 16 字段转换**清单化**（可选） | `src/framework/axi4_*.cc` | 一份字段清单驱动两个方向 ⇒ 消 26 行镜像；⛔ 工期不足则只做第 4 项 |
| 6 | ns→cycle 换算走 `kSimCycleNs` 锚点 | `src/tlm/gpu/pcie_bar_router_mvp.cc:83` | 用 `kSimCycleNs` 显式换算；⛔ **不改** `kSimCycleNs` 的值 |

**第 4 项的落点**：源文件改名 ⇒ `src/CMakeLists.txt` 的 `set(CORE_SOURCES ...)` 显式列举（AGENTS.md：**禁 GLOB**）
⇒ 必须同步改 CMake 列表（⛔ 漏改 ⇒ 链接期 undefined reference）。

## 关键场景

- **S1 零引用头裁决**：GIVEN `dgpu_bundles_tlm.hh` 与 `pcie_acs_extended_cap.hh` 两个零 `#include` 头，WHEN 逐条实测语义等价性，THEN 每个头在「删除 / 接线并补测 / 标注未实施并登记」中三选一并在验收报告写明依据；保留者 `#include` ≥1，删除者文件不存在 ⇒ 零引用头数量 = 0。
- **S2 `PcieAxiBridgeIP` 可达性**：GIVEN 该类型未注册（不可 JSON 实例化），WHEN 裁决落地，THEN 二选一：注册则 `--list-types` 包含且有守护测试；未注册则头文件显式标注且有守护测试断言其**不在** `--list-types`。
- **S3 `LwcBusHub` 可达性**：GIVEN 生产零引用（仅 test 可达），WHEN 裁决落地，THEN 二选一：至少 1 个 `configs/*.json` 真实使用；或隔离/标注 + 同步 `AGENTS.md` 的 LWC 不变式措辞。
- **S4 AXI 文件名 ↔ 函数名对齐**：GIVEN 两文件互换的命名陷阱，WHEN 改回 + 同步 `src/CMakeLists.txt`，THEN `grep -l` 核对文件名与函数名双向一致、`cpptlm_tests "[axi]"` 的 case 数 / assertion 数完全相等、全量构建 0 error。
- **S5 ns→cycle 与边界零扩散**：GIVEN `pcie_bar_router_mvp.cc:83` 的 `_NS` 常量赋给 `_cycles` 变量，WHEN 改用 `kSimCycleNs` 显式换算，THEN 该文件引用 `kSimCycleNs` 且不再出现该直赋写法；`include/abi/` 零 diff、全量 ctest 失败集 ⊆ 修复前 7 条、ADR/spec 零 diff。

## Acceptance

- [ ] **AC-1**：**零引用头数归零** —— 取数：对每个「裁决后仍保留」的头，`grep -rc '#include "<basename>"' src/ test/ include/`
      **≥1**；对每个「裁决为删除」的头，文件**不存在**。⇒ **零引用头的数量 = 0**。
- [ ] **AC-2**：**每个零引用头的裁决有实测依据** —— 取数：验收报告里每个头都有一条
      「语义等价性实测结论」（如「`dma_bundles_tlm.hh` 已有等价 Bundle ⇒ 本件为旧资产」）+
      三选一的处置 + 理由（⛔ 「看起来没用所以删」不算依据）。
- [ ] **AC-3**：**`PcieAxiBridgeIP` 的可达性已裁决** —— 取数：二选一证据：
      (a) 已注册 ⇒ `cpptlm_sim --list-types` 包含它 **且** 有守护测试（JSON 顶层实例化该类型**必须失败**）；
      或 (b) 未注册 ⇒ 头文件有显式标注 + 有守护测试（断言它**不在** `--list-types` 里）。
- [ ] **AC-4**：**`LwcBusHub` 的可达性已裁决** —— 取数：二选一证据：
      (a) 生产可达 ⇒ 至少 1 个 `configs/*.json` 拓扑**真实使用**它；
      或 (b) 隔离/标注 ⇒ 头文件有显式标注 + AGENTS.md 的 LWC 不变式措辞同步（⛔ 不得继续宣称「已交付能力」而生产零引用）。
- [ ] **AC-5**：**AXI 文件名与函数名一致** —— 取数：`grep -l 'bundle_to_signal' src/framework/axi4_*.cc`
      的文件名**含** `bundle_to_signal`（且另一文件对应 `signal_to_bundle`）⇒ 两者文件名 ↔ 函数名**双向对齐**。
- [ ] **AC-6**：**AXI 改名后行为零变更** —— 取数：改名前后 `cpptlm_tests "[axi]"` 的
      case 数 / assertion 数**完全相等**；且全量构建 **0 error**（⛔ 漏改 CMake 源列表 ⇒ 链接失败 ⇒ 判失败）。
- [ ] **AC-7**：**ns→cycle 语义已显式** —— 取数：`pcie_bar_router_mvp.cc` 内**不再出现**
      「`_NS` 常量直接赋给 `_cycles` 变量」的写法；且该文件引用 `kSimCycleNs`。
- [ ] **AC-8**：**ABI 零 diff** —— 取数：`git diff --name-only | grep 'include/abi/'` 输出为空。
- [ ] **AC-9**：**ctest 无回归** —— 取数：全量 ctest 的失败条目集合 ⊆ 修复前的 7 条。
- [ ] **AC-10**：**零 ADR / spec 判据变更** —— 取数：`git diff --name-only | grep -E 'docs/adr/.*\.md$|openspec/specs/.*\.md$'` 输出为空。

## Capabilities

- **新增**：
  - **「零引用资产」的常驻判据**（一条闸，断言「每个保留的头都有引用」）⇒ 防同类沉积。
  - **AXI 转换的单一字段清单**（若第 5 项落地）⇒ 16 字段不再两处手写。
  - **ns↔cycle 的单一锚点引用面**（`kSimCycleNs` 成为唯一换算依据）。
- **恢复**：**「仓里有的能力 = 可达的能力」**这条隐含保证（当前有 4 处违反）。
- **澄清**：4 个资产的**真实状态**（已接线 / 已规划未实施 / 旧资产 / 库能力隔离）。

## Impact

- **正面**：
  - 「仓里有 = 可达」恢复为真 ⇒ 读者（人或 agent）的规划前提不再被误导。
  - AXI 命名陷阱消除 ⇒ 后续改 AXI 的人/agent 不会再改错文件。
  - ns/cycle 混用消除 ⇒ 频率相关改动不再有静默错误面。
  - 「零引用资产」闸 ⇒ 死代码不再沉积（这是本仓「零债务原则」的**机器面**，此前只有人工纪律）。
- **负面 / 风险**：
  - **删除资产可能丢失已规划能力** ⇒ AC-2 的实测依据是硬约束（⛔ 不得「先删再说」）。
  - **AXI 改名的 CMake 同步漏改 ⇒ 链接失败** ⇒ AC-6 的「0 error + case 数相等」双判据兜底。
  - **`LwcBusHub` 若选「隔离」** ⇒ AGENTS.md 需同步改不变式措辞 ⇒ 与 C7 的 AGENTS.md 改动**文件面重叠**
    ⇒ ⚠️ **C8 必须在 C7 之后**（objective §2 的波次顺序已保证）。
  - **「零引用资产」闸的误报**：某些头可能**故意**只被文档/AGENTS.md 提及（如仅作 API 文档载体）
    ⇒ 闸的判据须允许**显式登记的例外**（⛔ 不得为了闸绿而删掉有意的文档载体）。
- **影响面**：`include/bundles/` · `include/tlm_legacy/pcie/` · `include/tlm_legacy/lwc/` ·
  `src/framework/` · `src/tlm/gpu/pcie_bar_router_mvp.cc` · `src/CMakeLists.txt` · `AGENTS.md`（LWC 措辞）。
  **零 ABI 变更** · **零行为变更**（除 AXI 镜像消除的可选收敛）。
