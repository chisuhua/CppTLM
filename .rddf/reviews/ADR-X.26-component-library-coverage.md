# ADR-X.26 · CppHDL 组件库覆盖评估

> **性质**：⛔ **不是** oracle/critic 审稿记录（那份在 `.rddf/reviews/ADR-X.26.md`）；本文件是用户 2026-12-29 要求的**组件库覆盖核查**，输出「架构方案是否满足 CppHDL 组件库全部类型」的逐组件判定与缺口清单。
> **对象**：`docs/adr/ADR-X.26-stream-bundle-leaf-layer.md`（v0.3 · Proposed）· `docs/architecture/21-stream-bundle-leaf-design.md`（v0.2 · 🟡）
> **组件库锚点**：`CppHDL@af302f192a70f7c053e3c5d8d21591abec952246`
> **方法**：组件库全量枚举（`include/` 全树 grep `ch_in<`/`ch_out<` + 类声明提取）→ 逐组件端口拓扑判定 → 桥接机制 API 适用性验证（2 轮 librarian 调研）
> **结论一句话**：**否。** 机制层（桥接 API）经全库验证**通用**；不通用的是**类型层**（L2 / Backend / Behavioral FSM / 参数契约）—— 93 类组件中 1 类完全覆盖、1 类大部分复用、4 类需多接口模型、18 类需协议族新 L2、69 类不适用内存事务叶子模型。

---

## 一、CppHDL 组件库全量清单（≈93 类）

| 目录 | 组件类数 | 组件（穷举） |
|---|:--:|---|
| `include/ch-dev/` | 2 | `ChMemMappedRamSlave` · `ChMemMappedRegBlock` |
| `include/interconnect/fabric/` | 1 | `MemMappedFabric<M,S,...>` |
| `include/ch-cache/` | 2 | `ChStreamDCache` · `ChStreamICache` |
| `include/ch-stream/` | 1 | `ChStreamMux<N,T>` |
| `include/axi4/` | 18 | `Axi4Slave` · `AxiLiteSlave` · `AxiInterconnect4x4` · `AxiLiteCrossbar` · `AxiLiteMatrix2x2` · `AxiToAxiLiteConverter` · `AxiLiteToAxiAdapter` · `AxilMmioMaster` · `AxiDma` · `AxiDmaLiteRegs` · `AxiLiteGpio` · `AxiLiteI2c` · `AxiLitePwm` · `AxiLiteSpi` · `AxiLiteTimer` · `AxiLiteUart` · `TcmAxiPortMux` · `TcmAxiSlave` |
| `include/ch-cpu/` | 22 | `ChDataUnitT` · `ChFetchUnitT` · `ChHazardT` · `ChCpuMemBridge` · `ChPcRegT` · `ChCpuCoreT` · `ChRegfileT` · `ChIfStageT` · `ChIdStageT` · `ChExStageT` · `ChMemStageT` · `ChWbStageT` · `ChCpuAlu` · `ChIdStage`(compat) · `ChExStage`(compat) · `ChMemStage`(compat) · `ChWbStage`(compat) · `ChCpuHazard`(compat) · `ChCpuCsr` · `Rv32iSystemState` · `ChCpuDecoder` · `Rv32iExceptionUnit` |
| `include/cpu/` | 37 | `DCacheAsync` · `DCacheSync` · `DCacheWriteBuffer` · `ICacheAsync` · `ICachePrefetch` · `ICacheSync` · `BranchPredictorV2` · `HazardUnit` · `LoadLaneSelector` · `Rv32iAlu` · `BranchDetector` · `BranchConditionUnit` · `BranchPredictor` · `ControlHazardUnit` · `BranchPredictorState` · `Rv32iDecoder` · `Rv32iFullPipeline` · `Rv32iPipeline` · `Rv32iPc` · `IfIdPipelineReg` · `IdExPipelineReg` · `ExMemPipelineReg` · `MemWbPipelineReg` · `Rv32iRegFile` · `InstrTCM` · `DataTCM` · `BootROM` · `ExStage` · `FullIfStage` · `IdStage` · `IfStage` · `MemStage` · `WbStage` · `AddressDecoder` · `Clint` · `CsrBank` · `ExceptionUnit` |
| `include/noc/` | 2 | `NocMesh2D` · `NocRouter` |
| `include/chlib/` | 8 | `AssertChecker` · `ForwardingUnit` · `ForwardingMux` · `onehot_dec_module` · `onehot_enc_module` · `PipelineStage` · `PipelineStageDual` · `PipelineChain` |
| **合计** | **93** | |

**协议定义层（非 Component，但决定组件端口形态）**

| 层 | 数量 | 清单 |
|---|:--:|---|
| `canonical/` profile | 4 | `mem_mapped`（5 流）· `packet_channel`（N 通道）· `stream_link`（1 流）· `fields`（共享宽度常量） |
| `interconnect/proto/` 协议族 | 14 | AHB-Lite(1) · APB(1) · Avalon-MM(1) · AXI4-Full(5) · AXI4-Lite(4) · AXI4-Stream(1) · CHI(4) · PilotMem(5) · PilotNoC(3) · TileLink-C(5) · TileLink-UH(2) · TileLink-UL(2) · Wishbone-Classic(1) · Wishbone-Pipelined(1) |

---

## 二、ADR-X.26 的 6 个扩展点与复用性

| 扩展点 | ADR-X.26 定义 | 对新组件族的复用性 |
|---|---|---|
| **E1** `StreamBundleLeafBase`（L1） | 非模板；`set_stream_adapter` 守卫；`do_reset` 编排；工具函数；**不声明端口、不持 backend** | ✅ 可复用（但极薄，见 F-6） |
| **E2** `MemMappedSlaveLeafBase`（L2） | 非模板；**固定 5 流** `rd_req/rd_beat/wr_addr/wr_beat/wr_resp`；**固定编译期常量**（AW=32/IDW=4/DW=32/SW=4/Words=256/Window=0/1024）；`kStreamSpecs[5]`；`LastBeat`；类型化访问器 | ❌ 不可复用 |
| **E3** `MemMappedBackend` | `kind()/reset()/step(MemMappedSlaveLeafBase&)` | ❌ 不可复用（`step` 耦合 E2） |
| **E4** `BehavioralBackend` | 7 状态 MemMapped FSM（`Idle/Rd/RdErr/WrBeat/WrResp/WrErrDrain/WrErrResp`） | ❌ 不可复用（协议语义） |
| **E5** `CppHdlBackend` | flat-leaf 驱动 + `rst_n` + `direct_*=0` + `wr_obs_*` 不读 | ✅ **机制通用**（见 F-1），仅参数/端口清单需换 |
| **E6** 参数契约 | `params.backend` ∈ {`behavioral`,`cpphdl`} + 9 保留键 | ⚠ 可复制，保留键集按组件改 |

⇒ **架构预留的扩展缝 = E1（+ E5 的机制）**。E2/E3/E4/E6 全部绑定 MemMapped 语义。

---

## 三、逐组件支持判定（93 类逐条归组）

| 桶 | 组件类数 | 组件（逐条） | 判定 | 缺什么 |
|---|:--:|---|---|---|
| **A · 单接口 MemMapped 5 流** | 1 | `ChMemMappedRamSlave` | ✅ **首刀完全覆盖** | — |
| **B · 同 5 流 + 不同 sideband** | 1 | `ChMemMappedRegBlock` | ⚠ **E2/E3/E4 可直接复用（≈90%）** | 新 L3（RegSpec 驱动 RO/RW/W1C 访问属性）+ `rd_se_*`/`wr_se_*`(6 OUT) sideband 通道 |
| **C · 多接口 MemMapped** | 4 | `ChStreamDCache`（up 5 + down 5 = 10 流）· `ChStreamICache`（同）· `MemMappedFabric<M,S>`（M×5 + S×5）· `ChCpuMemBridge`（CPU 3 流 + fabric 5 流 + `opcode_err`） | ❌ | **多接口聚合模型**（一个 L2 只承载一组 5 流） |
| **D · AXI 协议族** | 18 | `axi4/` 全部 18 类 | ❌ | 字段（`awid`/`awlen`/`awlock`/`awcache`/`awprot`·`bresp` 2-bit·无 `last`）与握手粒度全不同 ⇒ 新 Bundle + 新 L2 + 新 FSM |
| **E · 纯异构原语** | 69 | `cpu/` 37 · `ch-cpu/` 21（除 `ChCpuMemBridge`）· `noc/` 2 · `chlib/` 8 · `ch-stream/` 1 | ❌ | **不适用内存事务叶子模型**（纯组合/流水/CSR/异常/valid-ready 单向流/无握手原语） |

**覆盖率**：完全覆盖 1/93（1.1%）；E2/E3/E4 可复用 1/93（+1.1%）；架构无扩展缝 91/93（97.8%）。

---

## 四、桥接机制适用性验证（F-1，正面结论）

**结论：ADR-X.26 §7 的「只用 `set_input_value(ch_in<...>, uint64_t)` + `get_port_value`」机制对 CppHDL 组件库 100% 成立**，不是首刀特例。

| 验证项 | 证据 | 判定 |
|---|---|---|
| CppHDL 是否存在 bundle 型端口 | `grep -rnE "ch_in<.*[Bb]undle\|ch_out<.*[Bb]undle" include src` → **无匹配**；所有 `ch_stream<` 出现点均为 bundle 类型定义 / 内部 payload / 局部数组 / 注释（`include/bundle/stream_bundle.h:19`、`include/interconnect/canonical/packet_channel.h:24`、`include/ch-stream/ch_stream_mux.h:78` 等） | ✅ 无 bundle 端口 ⇒ flat-leaf 机制全库成立 |
| 是否有 >64 位叶子端口 | `grep -rnE "ch_uint<\s*(6[5-9]\|[7-9][0-9]\|[1-9][0-9]{2,})" include/` → **零命中**；`Axi4Slave` 显式 `static_assert(DATA_WIDTH >= 8 && DATA_WIDTH <= 64)`（`include/axi4/axi4_full.h:96-97`，理由「Verilator 后端拒 >64 bit 端口」） | ✅ 当前全部实例化 ≤64 位 |
| `set_input_value` 重载 | `include/simulator.h:415-417`（`ch_in<T>`）+ `:431-432`（`ch_uint<N>`） | ✅ 覆盖 flat leaf |
| `get_port_value` | `include/simulator.h:110-112`（`port<T,Dir>` 单节点查 `data_map_`） | ✅ 覆盖 flat leaf |
| 未驱动输入端口 | `src/simulator_init.cpp:63` → `data_map_[node_id] = sdata_type(0, size)`；`direct_we=0` ⇒ `direct_fire=false`（`include/ch-dev/ch_mem_mapped_ram_slave.h:273`）⇒ 银行写门控关闭（`:293-300`） | ✅ 无 X 传播；不驱动 = 无操作 |
| 未读输出端口 | `wr_obs_*` 为 `ch_out` 寄存器（`:303-312`），仿真器不对未读输出告警 | ✅ 无副作用，仅观测丢失 |

**残留风险（未声明）**：`set_port_value`（`include/simulator.h:175-176`）对 >64 位端口**静默截断**（不报错）；而 `canonical/mem_mapped.h` 的 `ADDR_W`/`ID_W`/`DATA_W`/`STRB_W` 与 `ch-dev` 的 `AW`/`DW` 均为**模板参数且无 ≤64 编译期封顶** ⇒ 未来实例化 DW>64 会**静默产生错值**。ADR-X.26/doc21 未声明「叶子宽度 ≤64」这条机制边界，也未加 `static_assert`。

---

## 五、端口算术闭合（F-2，修正首轮计数）

| 项 | 数量 | 来源 |
|---|:--:|---|
| `MemMappedMasterPorts` / `MemMappedSlavePorts` 叶子端口 | **33** | `include/interconnect/canonical/mem_mapped.h:173-226` / `:229-282`：rd_req 8 + rd_beat 7 + wr_addr 8 + wr_beat 5 + wr_resp 5 |
| `ChMemMappedRamSlave` 根级 + sideband | 7 | `rst_n`(1) + `direct_we/addr/data`(3) + `wr_obs_valid/addr/data`(3)（`include/ch-dev/ch_mem_mapped_ram_slave.h:85-97`） |
| **RamSlave 端口总数** | **40** | 33 + 7 |

- **设计 §3.2 字段表自洽推出 33**（8+7+8+5+5）⇒ **与 CppHDL 逐条一致，设计无漏端口**。
- ⚠ 首轮调研报「`MemMappedMasterPorts`=34 / RamSlave=46」为**算术误差**，本节以逐端口清单修正为 33 / 40。
- **端口实例名形态**：`up_rd_req_addr`（前缀 `up_` + 叶子名，构造函数 `:208-226` 加前缀）。⚠ 多组端口（`up`/`down`/`fabric`）时叶子名重复 ⇒ 映射表 key **必须**用带前缀全名。

---

## 六、发现清单

| # | 发现 | 性质 | 严重度 | 归属 |
|---|---|---|---|---|
| **F-1** | 桥接机制经全库验证**通用**（无 bundle 端口 / 当前无 >64 位端口）；但「叶子宽度 ≤64」**未声明**、模板宽度**无编译期封顶** ⇒ 未来 DW>64 静默截断 | 正面结论 + 未声明限制 | 中（未来风险） | architect（doc21 §7 补机制边界声明 + `static_assert`） |
| **F-2** | 设计字段清单**正确**（33 叶子）；但**缺 33 行逐叶子端口映射表 + `static_assert`**（端口名/方向/位宽）⇒ 实施期写错前缀无法机械发现 | 硬化缺口 | 中（实施期） | architect（doc21 §3.2/§7 补映射表）/ builder（补 static_assert） |
| **F-3** | **架构扩展缝只有 E1**：E2/E3/E4/E6 绑定 MemMapped；ADR 选项 B（模板化）/C（类型擦除）已否决 ⇒ 每个新组件族 = 复制一整套 L2+E3+E4 | 结构性 | 高（覆盖 91/93） | planner（另立 improvement） |
| **F-4** | **L2 非模板 ⇒ Leaf 类爆炸**：`ChMemMappedRegBlock<...,RegSpecT>` 的 RegSpecT 是**用户自定义类型**（每个 RegSpec 表 = 一个新 C++ 类型）；`MemMappedFabric<M,S>` 是 M×S 组合；crossbar 是 N 主 M 从。ADR 负面代价仅写「一组模板实例」⇒ **代价被低估** | 代价低估 | 中 | architect（ADR 后果章补量级）/ planner |
| **F-5** | 多接口组件（DCache/ICache/Fabric/CpuMemBridge）无聚合模型 | 结构性 | 中 | planner |
| **F-6** | `wr_obs_*`(3) 永不读取/比对 ⇒ **写提交时刻分歧在黑盒回读之外不可见**（已由 metis 判为首刀不采样，但**未登记为已知验证盲区**） | 已知盲区未登记 | 低 | architect（登记）/ builder（known-limitation 说明） |
| **F-7** | D26-1 称 L1「协议无关叶子基类」，实际只提供 adapter 守卫 + reset 编排 + 工具函数（不含流槽/Backend/端口能力）⇒ 通用性在**命名继承层**而非**机制层** | 表述张力 | 低 | architect（措辞） |

**不构成问题的项（已核验通过）**

- `params.backend` 机制可行性：✅ `src/core/module_factory.cc:615-644`（`params` 键存在 ⇒ `set_config` ⇒ `on_config_loaded`，**与 `param_admission` 无关**）+ `include/core/sim_object.hh:338-340`（`set_config` → `begin_param_load` → `on_config_loaded` → `end_param_load`）。首刀不进 `param_admission` 成立。
- Step 7a 假端口门控：✅ `src/core/module_factory.cc:1698-1714`（TlmUnit 宿主 ⇒ 硬错误；顶层 ⇒ `DPRINTF+continue`）。
- `test/CMakeLists.txt` GLOB 冲突：✅ `:6` GLOB → `:13` 已有 `list(REMOVE_ITEM)` 先例 → `:24` `add_executable`；设计位置正确。
- 首刀无生产 tick 驱动：夹具直接调 `leaf.tick()`；顶层 `ModuleFactory` 不建端口/不接线。属首刀范围（不进生产注册表），但**须在 change proposal 显式声明「首刀叶子无生产驱动路径」**。

---

## 七、建议动作（按归属）

| 优先级 | 动作 | 归属 | 载体 |
|:--:|---|---|---|
| P0 | doc21 §7 补「桥接机制适用边界」声明（flat leaf / ≤64 bit / 单接口 / 根级 `rst_n`）+ 补 33 行逐叶子端口映射表与 `static_assert` 要求 | architect | `docs/architecture/21-stream-bundle-leaf-design.md` |
| P0 | doc21 §7 `simulator_.reset()` 命名澄清（**已在 improvement「实现约束/交办」挂账，未销**） | architect | 同上 |
| P1 | 另立 improvement：**通用 N 流框架 / 协议族扩展路径**（含多接口聚合模型 + L2 参数化路线取舍 + sideband 通道模型） | planner | `.rddf/improvements/cpptlm-tlm-unit-stream-bundle-leaf-generalization.md` + `improvement-suggestions.md` 登记 |
| P1 | ADR-X.26 后果章补「Leaf 类爆炸」量级（F-4）；D26-1 措辞补 L1 通用性边界（F-7） | architect | `docs/adr/ADR-X.26-stream-bundle-leaf-layer.md` |
| P2 | `wr_obs_*` 盲区登记（F-6） | architect / builder | doc21 §8 + change proposal known-limitation |
| P2 | change proposal 显式声明「首刀叶子无生产 tick 驱动路径」 | planner（Non-Goals） | `openspec/changes/cpptlm-tlm-unit-stream-bundle-leaf/proposal.md` |

⚠ **评审预算提示**：ADR-X.26 的 oracle（1+1 复审）/critic（1）额度已用尽；F-1/F-2/F-4/F-6/F-7 属**文档级增量**，不重开架构审查，但若改动 ADR **决策正文**则需用户批准新一轮 critic。

---

# 八、收窄范围专项审查（`ch-*` + `interconnect/fabric` + `examples/ch-riscv-soc-common`）

> **触发**：用户 2026-12-29 收窄 —— 只审 CppHDL 端「Stream 接口」组件：`ch-` 开头目录（`ch-cache`/`ch-cpu`/`ch-dev`/`ch-stream`；`chlib/` 无连字符故排除）+ `include/interconnect/fabric/` 内用通用 Stream 接口的组件 + `examples/ch-riscv-soc-common/` 用到的组件。

## 8.1 两个前提被实测推翻

| 前提 | 实测结论 | 证据 |
|---|---|---|
| 「`include/interconnect/fabric/` 内有用通用 Stream 接口的组件」 | ❌ **没有**。该目录仅 4 文件，唯一 Component `MemMappedFabric` 全部用 **canonical MemMapped flat** 端口；`grep ch_stream fabric/` → **0 命中** | `include/interconnect/fabric/mem_mapped_fabric.h:77`（`__io(ch_in<ch_bool> rst_n; Ports ports;)`）· `fabric/fabric_assembly.h` · `fabric/mem_mapped_ports.h` |
| 「`examples/ch-riscv-soc-common/` 体现通用 Stream 接线」 | ❌ **完全不是**。该 example **零** `ch_stream`；全部按 canonical MemMapped **字段级 `<<=` 逐字搬运**接线，并引入 MemMapped 风格地址窗口 | `ch_riscv_soc_port_wiring.h:24-58,67-101`（`<<=` per field）· `ch_riscv_soc_win_map.h:12-13`（3 窗口：RAM 0x80000000/128KB · MMIO 0x10000000/4KB · ext 0x40000000/256MB） |

⚠ **命名陷阱（必须写死）**：`ChStreamDCache` / `ChStreamICache` 名字带 "ChStream"，实际用的是 **canonical MemMapped flat**（`up`/`down` = `MemMappedMaster/SlavePorts`，各 33 叶子），**不是**通用 Stream。`ChStreamMux` 的 `__io` 也是 flat 3 叶子组，`ch_stream<T>` 只出现在其内部 `std::array`（`include/ch-stream/ch_stream_mux.h:197`）。

## 8.2 「通用 Stream 接口」的精确规范

`include/ch-cpu/core/stream_ports.h:19-34`：

```c
template <typename P> struct StreamOutPorts {
    static constexpr unsigned W = get_bundle_width<P>();
    ch_out<ch_uint<W>> payload{"payload"};   // :21
    ch_out<ch_bool>    valid{"valid"};        // :22
    ch_in<ch_bool>     ready{"ready"};        // :23
};
template <typename P> struct StreamInPorts { /* :29-31 方向互反 */ };
```

- 每通道**恰好 3 叶子**：payload（`ch_uint<W>` 单标量）+ valid + ready。
- `ch_stream<T>`（`include/bundle/stream_bundle.h:19-30`）= payload+valid+ready 3 字段 bundle，**从不作为端口**（`grep ch_in<ch_stream` 全库零命中）。
- ⇒ **通用 Stream 通道 ≠ MemMapped 流**：前者 payload 是**单标量**、无 `last`、无 per-field 拆分；后者 payload 是**多字段 Bundle**、带 `last`、拆成 per-field flat 叶子。

## 8.3 27 个 `ch-*` 组件逐条判定

| # | 组件 | path:line | 接口类别 | 通道 / 叶子 | ADR-X.26 支持 |
|:--:|---|---|---|---|---|
| 1 | `ChMemMappedRamSlave` | `ch-dev/ch_mem_mapped_ram_slave.h:56` | canonical MM 5 流 + sideband 6 | 7 flat + up 33 = **40** | ✅ **首刀完全覆盖** |
| 2 | `ChMemMappedRegBlock` | `ch-dev/ch_mem_mapped_reg_block.h:52` | canonical MM 5 流 + sideband 6 | 7 flat + up 33 = **40** | ⚠ **E2/E3/E4 ≈90% 复用**；缺 L3（RO/RW/W1C 属性）+ `rd_se_*`/`wr_se_*`(6 OUT) |
| 3 | `ChStreamDCache` | `ch-cache/ch_stream_d_cache.h:67` | canonical MM **双边** | 3 flat + up 33 + down 33 = **69** | ❌ 需多接口聚合模型 |
| 4 | `ChStreamICache` | `ch-cache/ch_stream_i_cache.h:20` | canonical MM **双边** | **69** | ❌ 同上 |
| 5 | `ChDataUnitT` | `ch-cpu/core/data_unit.h:28` | 通用 Stream + flat sideband | 3 通道 (a/dw/r)，W≈57/46/50，12 flat | ❌ 通用 Stream 族 |
| 6 | `ChFetchUnitT` | `ch-cpu/core/fetch_unit.h:28` | 通用 Stream + flat sideband | 3 通道，W≈57/50/**64**，5 flat | ❌ 通用 Stream 族 |
| 7 | `ChHazardT` | `ch-cpu/core/hazard_unit.h:21` | 纯内部 flat | 21，无通道 | ❌ 不适用（无 stream 通道） |
| 8 | `ChCpuMemBridge` | `ch-cpu/core/mem_bridge.h:59` | **混合**：通用 Stream 3 通道 + canonical MM 5 流 | 2 flat + 9 + fabric 33 = **44** | ❌ 双平面异构 |
| 9 | `ChPcRegT` | `ch-cpu/core/pc_reg.h:22` | 纯内部 flat | 7 | ❌ |
| 10 | `ChCpuCoreT` | `ch-cpu/core/pipeline_core.h:30` | 通用 Stream + flat sideband | **5 通道** (i_a/i_r/d_a/d_dw/d_r)，6 flat | ❌ 通用 Stream 族 |
| 11 | `ChRegfileT` | `ch-cpu/core/regfile.h:21` | 纯内部 flat | 7 | ❌ |
| 12 | `ChIfStageT` | `ch-cpu/core/stages.h:35` | 通用 Stream | 2 通道，W≈64 | ❌ 通用 Stream 族 |
| 13 | `ChIdStageT` | `ch-ch-cpu/core/stages.h:68` | 通用 Stream + flat sideband | 2 通道，17 flat | ❌ 通用 Stream 族 |
| 14 | `ChExStageT` | `ch-cpu/core/stages.h:166` | 通用 Stream | 2 通道，8 flat | ❌ 通用 Stream 族 |
| 15 | `ChMemStageT` | `ch-cpu/core/stages.h:247` | 通用 Stream + flat sideband | 2 通道，17 flat | ❌ 通用 Stream 族 |
| 16 | `ChWbStageT` | `ch-cpu/core/stages.h:360` | 通用 Stream | 2 通道，14 flat | ❌ 通用 Stream 族 |
| 17 | `ChCpuAlu` | `ch-cpu/riscv/rv32i_alu.h:93` | 纯内部 flat | 7 | ❌ |
| 18 | `ChIdStage`(compat) | `ch-cpu/riscv/rv32i_compat.h:52` | 通用 Stream | 2 通道，16 flat | ❌ 通用 Stream 族 |
| 19 | `ChExStage`(compat) | `ch-cpu/riscv/rv32i_compat.h:106` | 通用 Stream | 2 通道，8 flat | ❌ 通用 Stream 族 |
| 20 | `ChMemStage`(compat) | `ch-cpu/riscv/rv32i_compat.h:143` | 通用 Stream | 2 通道，17 flat | ❌ 通用 Stream 族 |
| 21 | `ChWbStage`(compat) | `ch-cpu/riscv/rv32i_compat.h:198` | 通用 Stream | 1 通道 (in only)，15 flat | ❌ 通用 Stream 族 |
| 22 | `ChCpuHazard`(compat) | `ch-cpu/riscv/rv32i_compat.h:248` | 纯内部 flat | 21 | ❌ |
| 23 | `ChCpuCsr` | `ch-cpu/riscv/rv32i_csr.h:22` | 纯内部 flat | 12 | ❌ |
| 24 | `Rv32iSystemState` | `ch-cpu/riscv/rv32i_csr.h:104` | 纯内部 flat | 11 | ❌ |
| 25 | `ChCpuDecoder` | `ch-cpu/riscv/rv32i_decoder.h:268` | 纯内部 flat | 24 | ❌ |
| 26 | `Rv32iExceptionUnit` | `ch-cpu/riscv/rv32i_exception.h:28` | 纯内部 flat | 11 | ❌ |
| 27 | `ChStreamMux` | `ch-stream/ch_stream_mux.h:178` | 通用 Stream | **N+1 通道**（N∈{2,3,4,8}）+ `select` IN，3N+4 叶子 | ❌ 通用 Stream 族 |

**分类汇总**：canonical MM 单接口 **2** · canonical MM 双接口 **2** · **通用 Stream 14** · 纯内部 flat（无 stream 通道）**9** = **27** ✅

## 8.4 `examples/ch-riscv-soc-common/` 组件依赖图

| wrapper | 封装组件 | 对外接口形态 |
|---|---|---|
| `ch_riscv_soc_core.h:35` | `ChRiscvSocCore` | canonical MM（s2 33 叶子）+ direct path（`prog_we/addr/data`）+ `obs_*` |
| `ch_riscv_soc_ip_block.h:31` | `ChRiscvSocIpBlock` | `ChCpuCoreT` + `ChCpuMemBridge`(I/D leg) + canonical MM `SlavePorts`(i_fabric/d_fabric) |
| `ch_riscv_soc_apb_wrapper.h:29` | `ChRiscvSocApbWrapper` | canonical MM ↔ **APB** `ApbSlavePorts` |
| `ch_riscv_soc_axi4_lite_wrapper.h:29` | `ChRiscvSocAxi4LiteWrapper` | canonical MM ↔ **AXI4-Lite** `Axi4LiteSlavePorts` |
| `ch_soc_direct_path.h:23` | `ChSocDirectPath` | canonical MM 直通（up 33 + down 33，字段逐字） |
| `ch_riscv_soc_win_map.h:12` | `ChRiscvSocWinMap` | MemMapped 风格地址窗口（3 窗口） |
| `ch_riscv_soc_port_wiring.h` | 接线助手（非 Component） | canonical MM **字段级 `<<=`** 搬运，**零 `ch_stream`** |

**实际用到的 `ch-` 组件**：`ch-dev::ChMemMappedRamSlave`（`core.h:84`）· `ch-dev::ChMemMappedRegBlock`（`core.h:87`）· `ch-cpu::ChCpuCoreT` + `ch-cpu::ChCpuMemBridge`（`ip_block.h:25-26`）。**无 ch-cache / ch-stream**（mini 档无 cache）。

## 8.5 收窄范围的两条决定性结论

### 结论 A：ADR-X.26 首刀（MemMapped）**与 CppHDL 真实 SoC 装配模式一致** ✅

`ch-riscv-soc-common` 这个旗舰 example 的**全部内层接线**都是 canonical MemMapped flat + 字段级搬运；通用 Stream **只出现在 `ch-cpu` 内部流水线**（即*微架构*关注点），**不出现在任何 SoC 集成边界**。⇒ 「叶子层首刀做 MemMapped 5 流」不是随意取样，而是**对准了 CppHDL 实际的 SoC 集成接口**。这实质**验证了 ADR-X.26 的首刀选型**。

### 结论 B：通用 Stream 族的机制前提**在 payload >64 位处断裂** ❌

`StreamInPorts<P>` 的 `W = get_bundle_width<P>()`，**`stream_ports.h` 无 ≤64 编译期封顶**；实际 stage payload 宽度：`IfIdPayloadT`=64 · `IdExPayload`≈**230** · `ExMemPayload`≈**160** · `MemWbPayload`≈**130**。
⇒ `set_input_value(ch_in<ch_uint<230>>, uint64_t)` 走 `set_port_value`（`simulator.h:175-176,198`）⇒ **高位静默截断**。
⇒ **F-1 的「≤64 bit」机制边界对 canonical MM 族 100% 成立，对通用 Stream 族不成立**（4/13 通用 Stream 组件的 payload >64 位）。

### 结论 C：L2 模板化是**可行**的扩展缝（修正 F-3 的表述）

ADR-X.26 选项表否决「B. 模板化 `LeafBase<BackendT>`」的理由是「双注册类型要两份准入/类型名且用户要求 JSON 切换」—— 这条理由**只针对同一逻辑类型内的双 backend 切换**。对**新增协议族**，模板化 L2 ⇒ 每个族一个具体叶类 ⇒ 一份准入 + 一个类型名 + 一个 `params.backend` 键集 ⇒ **不触发该否决理由**。
⇒ **ADR-X.26 的选项表从未真正评估过「L2 模板化」**（B 评的是 `LeafBase<BackendT>`，即 backend 模板化，不是流槽模板化）。这是选项表的真实缺口，也是 F-3 应当降级为「选型理由需重新裁决」而非「结构性问题」的原因。

**最小可行改造（不破坏首刀 AC）**：`template <unsigned N, typename PayloadT> class StreamLeafBase`，MemMapped = `N=5` 特化，通用 Stream = `N=通道数` 实例。改造点与首刀 AC 影响：

| 改造点 | 首刀 AC 影响 |
|---|---|
| `kStreamSpecs[N]` 变长 | AC-3「恰 5 元组」→ 限定在 `N=5` 特化 |
| `StreamSpec` 的「Bundle 类型」放宽为「payload 类型 + 宽度」 | AC-3 成员函数指针 `static_assert` 类型错配不可调用 → 仅 MemMapped 特化保留 |
| per-field 拆分 → per-channel 3 叶子 | AC-8「33 叶子逐字段比对」→ 仅 MemMapped 特化 |
| `LastBeat` 快照 | 通用 Stream **无 `last` 信号** ⇒ 不需要；MemMapped 保留 |
| payload >64 位 | 通用 Stream 需 multi-word 路径（`set_port_value` 不支持）⇒ **额外工程量，非模板化可解** |

## 8.6 收窄范围修正后的发现

| # | 修正 |
|---|---|
| **F-3 降级** | 「结构性问题」→ **「选项表未评估 L2 模板化」**。扩展缝存在（L2 模板化），但需重新裁决；**不是无解** |
| **F-1 收窄** | 「≤64 bit」边界**只对 canonical MM 族成立**；通用 Stream 族 4/13 组件 payload >64 位 ⇒ 桥接机制在通用 Stream 族**断裂** |
| **F-8 新增** | **`ch-cache` 的 2 个组件与 `ch-riscv-soc-common` example 都不在首刀覆盖内** ⇒ 「多接口聚合模型」是 MemMapped 族内的**下一个**需求（非通用 Stream 族） |
| **F-9 新增** | **`examples/ch-riscv-soc-common` 的外层是 APB / AXI4-Lite** ⇒ 若 CppTLM 要对齐该 example 的**外部**接口面，需要 proto 族 Bundle（范围外，但优先级高于 ch-cpu 内部通用 Stream） |
| **首刀选型** | **得到正面验证** —— MemMapped 与 CppHDL 真实 SoC 装配模式一致（结论 A） |
