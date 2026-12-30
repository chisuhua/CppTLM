# ADR-X.26: Stream Bundle 叶子层与 CppHDL MemMapped 首刀（LeafBase + Backend 组合）

## Status

2026-12-29 · v0.4（选项 J / D26-8 增量评审：metis→oracle REJECT→修订→critic APPROVE_WITH_CONDITIONS，0 BLOCKER）；2026-12-29 change 归档（见 `## Status Update`）— Accepted

> ⚠️ **状态行书写约束**（机械闸 `scripts/docs/gen_adr_index.py`）：状态源 = `## Status` 之后首个非空行；判定取行内词表命中的**最后一个** ⇒ 状态词必须放在行尾，后续说明不得再出现其他状态词。

## Metadata

- **Author**: architect（build agent · architect mode）
- **Parent**: `docs/architecture/15-tlm-unit-architecture.md` · `16-tlm-unit-subtopology-system-design.md` · `19-tlm-unit-leaf-shell-pilot-design.md` · `20-tlm-unit-design-container-infrastructure.md` · `ADR-X.17` · `ADR-X.20` · `ADR-X.21` · `ADR-X.22` · `ADR-X.23` · `ADR-X.25`
- **关联 change**: `openspec/changes/archive/2026-12-29-cpptlm-tlm-unit-stream-bundle-leaf/`（2026-12-29 已归档）
- **AC 映射**: Verification 的 V26-1~V26-14 已在 change 验收中逐条核销（映射到 change AC-1~AC-9b，2026-12-29 验收 `passed`、`failed_acs=[]`、`partial_acs=[AC-13]`，报告 `.rddf/reviews/cpptlm-tlm-unit-stream-bundle-leaf-verify.md`）；**V26-15 为决策文档判据**，于决策落盘时核销（**不映射为首刀实现任务**）
- **详细契约**: `docs/architecture/21-stream-bundle-leaf-design.md`
- **审稿记录**: `.rddf/reviews/ADR-X.26.md`（oracle → critic；成稿后誊写）
- **序号说明**: `ADR-X.25` 已占，本文取 `X.26`
- **范围外**: 8 个参考 Packet 模块提升（另立 change）· MemMapped 专用壳与外部 Packet E2E · JSON `connections[]` 命名流接线 · 宽度/窗口 JSON 化 · `tlm_legacy`/`core`/`framework` 既有文件任何改动 · 多协议族通用 stream-set 框架 · `direct_we`/`wr_obs_*` 公开 API

---

## Context（背景与问题）

要把 CppHDL 侧 ch- IP 接进 CppTLM，首个候选是 `ChMemMappedRamSlave`（canonical MemMapped 5 条异构单向流）。现行架构已定：`TlmUnit` 对外只暴露 Packet，Bundle 不出 `TlmUnit`（`ADR-X.21` D3b / `ADR-X.22` D6）；`ADR-X.25` D25-1 允许 `TlmUnit` 子类在 C++ 中直接组合 `ChStreamModuleBase` 成员（不要求通用壳），D25-6 规定 `TlmUnit` v1 外部 Packet 面**无背压/队列/retry/时序调度契约**。缺失的是「Bundle 叶子公共层」与「CppHDL 桥接」的契约：每个 `ChStreamModuleBase` 各自实现 adapter 接线与业务，既无公共生命周期，也没有把「行为模型 / CppHDL 周期模型」统一在同一端口集上的机制。

### 事实基础（读码实测；CppHDL 版本锚点 = `CppHDL@af302f192a70f7c053e3c5d8d21591abec952246`，2026-12-28 工作树干净）

| # | 事实 | 位置 |
|:--:|---|---|
| F-1 | `ChStreamModuleBase`：`set_stream_adapter(StreamAdapterBase*)` 纯虚；`num_ports()` = 类型级**同构端口组** MAX_N；`active_port_count()` = 实例级活跃组数 | `include/core/chstream_module.hh:26-111` |
| F-2 | `ChStreamAdapterFactory` 仅 4 种形态；`create(type,obj,config)` 的 config 实参在唯一调用点传 `nullptr`；重复注册按类型名静默覆盖 | `include/framework/chstream_adapter_factory.hh:34-119`；`src/core/module_factory.cc:1758` |
| F-3 | Step 7a 对每个 `ChStreamModuleBase` 且 `factory.knows(type)` 的实例**无条件**建 4（或 4N）个 `req_out/resp_in/req_in/resp_out` 端口并 mirror 进 `PortManager`；未注册类型在顶层 `DPRINTF+continue`（不建端口、不建 PortManager），在 `TlmUnit` 宿主内硬错误（`V22-18`/B-3） | `src/core/module_factory.cc:1688-1713, 1786-1822` |
| F-4 | 生产壳 `TlmUnitPacketShell` 只认恰好 1 个 `ChStreamModuleBase` 候选，端口标签必须 `req_in`/`resp_out`；业务硬编码 Cache 族与单在途 | `src/core/tlm_unit_packet_shell.cc:120-147, 220-260` |
| F-5 | 未准入类型 + 无 `params` 时 `on_config_loaded()` **不被调用**；未准入类型 `enforce_param_contract()` 直接 return（不拒未知键）；准入表是硬编码 core 表；`load_param` 依赖 `begin_param_load` 设置的 cfg 上下文 | `src/core/module_factory.cc:615-641`；`include/core/sim_object.hh:532-540`；`include/core/param_admission.hh:33-135`；`include/core/param_loader.hh:47-77,128` |
| F-6 | canonical 5 流方向（设备作从端）：`rd_req`/`wr_addr`/`wr_beat` 为 `ch_in`（叶子 IN），`rd_beat`/`wr_resp` 为 `ch_out`（叶子 OUT）；`MemMappedMasterPorts` 是设备侧视图，不得按类名字面推断方向 | `CppHDL@af302f1:include/interconnect/canonical/mem_mapped.h:5,31-125,174-262`；`include/ch-dev/ch_mem_mapped_ram_slave.h:8,64-75` |
| F-7 | CppHDL Bundle 含 `ch::core::ch_uint` AST 节点，不能作 CppTLM 线上 Bundle；TLM 序列化是整结构 `memcpy`；`bundles::ch_uint<W>` **不自动截断**、`ch_bool` 为 explicit 构造 | `CppHDL@af302f1:include/interconnect/canonical/mem_mapped.h:9-14`；`include/bundles/bundle_serialization.hh:23-36`；`include/bundles/cpphdl_types.hh:23-31,148-153` |
| F-8 | RAM 从端由 `static_assert` 锁死 `DW==32, SW==4, AW>=8, IDW>=1, Words*(DW/8)==WindowSize`；`WindowBase/WindowSize` 为非类型模板实参；FSM 7 状态、合计单 outstanding、读优先、`len==0` 唯一合法长度；`wr_beat_ready` 在 `Idle` 为 0；`burst` 合法值仅 `Incr(0)` | `CppHDL@af302f1:include/ch-dev/ch_mem_mapped_ram_slave.h:54-73, 218-222, 250-270, 343-360` |
| F-9 | CppHDL `Simulator` 构造期尝试一次 JIT（本设计因 `mem_read_port` 跳过）；`reset()` 清零含 `rst_n` 的全部节点值；`ctx_curr_` 为线程局部、`Simulator` 构造置为自身 context、析构无条件写回备份值（非 LIFO 多实例析构会残留悬垂） | `CppHDL@af302f1:src/simulator.cpp:41-42,51-59,116,424-443,498-508`；`src/core/context.cpp:18,39-55,70-78` |
| F-10 | 现有 ChStream 端口无真背压：`ChStreamTargetPort::recvReq` 处理完立刻 `release` 且恒 `return true`；`ChStreamInitiatorPort::recvResp` 无界入队 | `include/core/chstream_port.hh:26-74` |
| F-11 | CppHDL 构建缓存为 `LLVM_DIR=/usr/lib/llvm-18/cmake`（LLVM 18）、`CH_JIT_ENABLE=ON`、`CMAKE_CXX_COMPILER=/workspace/main/opt/bin/g++-14`，`libcpphdl` 用 C++23；`src/rtl/CMakeLists.txt` 依赖不存在的 `external/CppHDL` 且硬编码 `LLVM-22`、缺库仅 `message(WARNING)`；实际 `libcpphdl.a` 在 CppHDL 仓 `build/` | `CppHDL@af302f1:CMakeLists.txt:33,76,79-88,164-170,249-252`；`CppHDL@af302f1:build/CMakeCache.txt:24,40,306`；`src/rtl/CMakeLists.txt:4-11,44` |
| F-12 | `simulator_.tick()` 自带两次 `eval` 与时钟沿；官方 ch_dev 复位范式为 `rst_n=0 → tick → rst_n=1 → tick → eval_combinational`（恰好各 1 拍）；硬件复位不清 4 个 RAM bank | `CppHDL@af302f1:src/simulator.cpp:319-340`；`CppHDL@af302f1:tests/test_ch_dev.cpp:117-123, 170-209`；`include/ch-dev/ch_mem_mapped_ram_slave.h:293-300` |
| F-13 | `Simulator` 无公开 RAM 读 API（`get_memory` 为 `#ifdef ENABLE_MEMORY_API` 空桩，`instr_map_` 私有）；`test/CMakeLists.txt` 默认 `file(GLOB test_*.cc)`，新增测试需在 `add_executable(cpptlm_tests ...)` 前 `list(REMOVE_ITEM ...)` 走显式独立可执行文件；`agents_md_lint.py` 不带 `--all --strict` 时问题也返回 0 | `CppHDL@af302f1:include/simulator.h:589-592,594,647-648`；`CppHDL@af302f1:src/simulator.cpp:161-168`；`test/CMakeLists.txt:6-15,24`；`scripts/test/agents_md_lint.py:411-412,435` |

### 问题

1. **叶子公共层缺位**：没有「协议族×角色」公共基类；直接建带 5 流的 `ChStreamModuleBase` 并注册工厂会被 F-3 强加 4 个假端口（污染 `PortManager`、误导壳候选）。
2. **backend 选择无机制**：无配置驱动 adapter/backend 先例；`on_config_loaded` 时序、未准入未知键、幂等性与 fail-loud 需定死。
3. **CppHDL 桥接相位不明**：`1 次 CppTLM tick` ↔ CppHDL 求值次数、拍前/拍后采样时点、复位语义未定；照抄既有 wrapper 会引入持续性复位、`set_value` 编译错误与错拍。
4. **构建/验证事实未闭合**：CppHDL 用 LLVM 18 + C++23 且宏定义目录级、RAM 无公开读口、现有 `src/rtl` 路径失配（F-11/F-13）。

---

## Decision（决策）

**单一决策：建立「Stream Bundle 叶子层」—— 协议无关叶子基类 + 协议族×角色基类 + `MemMappedBackend` 组合，并以 `ChMemMappedRamSlave`（5 条异构单向流）作首刀直连夹具验证。**

### D26-1 分层与类型形态
- **L1 `StreamBundleLeafBase : ChStreamModuleBase`**（非模板）：`void set_stream_adapter(cpptlm::StreamAdapterBase*) override`（`nullptr` 接受、**非空抛**）、通用 `do_reset` 编排、工具函数；**不声明 Bundle 端口、不持有 backend**。
- **L2 `MemMappedSlaveLeafBase`**（非模板，固定一组编译期常量）：声明 5 条**单向信号流槽**与元数据表 `kStreamSpecs`（逻辑名/方向/Bundle 类型）；类型化访问器；**不注册 `ChStreamAdapterFactory`、不继承 `StreamAdapterBase`、不 mirror 流端口**。
- **L3 `MemMappedRamLeaf`**：持有 `std::unique_ptr<MemMappedBackend> backend_`，实现 `tick()` / `do_reset()` / `on_config_loaded()` / `get_module_type()`；首刀固定宽度/窗口 `AW=32, IDW=4, DW=32, SW=4, Words=256, WindowBase=0, WindowSize=1024`，单一 `constexpr` 真源同时喂 Behavioral 与 CppHDL 模板实参；JSON 宽度/窗口等键显式拒绝。
- `num_ports()` / `active_port_count()` 不覆写（保持基类默认 `1`；5 流由 `kStreamSpecs` 描述）。

### D26-2 Bundle 与 5 流契约
- 新建 TLM 版 Bundle（`include/bundles/mem_mapped_bundles_tlm.hh`，`bundles::ch_uint/ch_bool` + `bundles::bundle_base`，`static_assert` trivially-copyable/standard-layout）：`MemMappedRdReqBundle` / `MemMappedWrAddrBundle`（**两个不同 struct**，字段同为 `addr,opcode,size,len,burst,id`）/ `MemMappedRdBeatBundle`（`data,resp,corrupt,id,last`）/ `MemMappedWrBeatBundle`（`data,wstrb,last`）/ `MemMappedWrRespBundle`（`resp,corrupt,id`）。
- **叶子视角方向**（冻结）：`rd_req`/`wr_addr`/`wr_beat` = IN；`rd_beat`/`wr_resp` = OUT。逻辑流名不占用 `req_in`/`resp_out`/`req_out`/`resp_in`/`rsp_out`。

### D26-3 Backend 组合与配置选择
- `MemMappedBackend` 为非模板接口（`kind()/reset()/step(MemMappedSlaveLeafBase&)`），直接读写 L2 强类型流槽；**不读 JSON、不碰 `Packet`/`TxnBlock`/`PortManager`、不暴露 CppHDL 类型**。删去无消费者的 `BackendConfig`。
- 两实现：`BehavioralBackend`（纯 C++，与 L3 同库）与 `CppHdlBackend`（PIMPL，类定义整体在独立 `.cc`/独立 target，C++23；公共头仅见非模板接口）。
- `params.backend`：键名固定 `"backend"`（不用 `type`）；缺省 `"behavioral"` **构造期即就位**；`on_config_loaded()` 顺序固定：非 object 拒绝 → `load_param` 读局部值 → 枚举白名单 `{behavioral, cpphdl}` → 显式拒绝 9 个保留键（`window_base, window_size, words, addr_width, id_width, data_width, strb_width, type, mem_type`）→ 未知键白名单（仅 `backend`）→ 工厂存在性（当前构建未编入 `"cpphdl"` ⇒ 抛）→ same kind 直接返回（不重建、保 RAM，即使已 tick）→ 不同 kind 且已业务 tick 则抛 → 临时构造成功后替换。所有手写错误 `reason` 含键名（`ParamValidationError::what()` 只返回 reason）。

### D26-4 周期相位、拍前快照与复位契约
- **1 次叶子 `tick()` = 1 个总线拍**。5 流槽为**零额外弹性级的单写者直通信号槽**（环境写 IN 的 `valid/payload` 与 OUT 的 `ready`，叶子/Backend 写 IN 的 `ready` 与 OUT 的 `valid/payload`）；握手公理 `fire = valid && ready`、`valid` 不依赖 `ready`、`valid && !ready` 期间生产者保持 `valid/payload` 不变；Backend `tick()` 不清环境拥有的字段，环境不改叶子拥有的字段。
- **拍边界 = 沿前当前拍 k**：`tick()` 内 ① 由 L2 槽驱 CppHDL 输入（`rst_n=1`、`direct_*=0`）→ ② `eval_combinational()` → ③ 读回全部 5 流生成不可变快照 **`last_beat`**（每流 `valid,ready,payload` 与 `fire[5]`），并把叶子拥有的 `in.ready/out.valid/out.payload` 写回 L2 视图供观察 → ④ `simulator_.tick()` **恰好 1 次**（Behavioral 用同一个 `comb` 结果做 `advance_edge`）→ ⑤ **不清槽**。夹具在 `leaf.tick()` 后从 `leaf.last_beat()` 读取拍 k 的 `fire` 结算并清已 `fire` 输入的 `valid`。
- **BehavioralBackend 两段式**：`comb(state, regs, ram, l2_inputs)` 只由拍前状态算 5 流输出/合法性/`fire` → 记录 `last_beat` → `advance_edge(out, inputs)` 只做沿更新（FSM/锁存/RAM 提交）。关键语义：任意非法读（含 `len==0` 因窗口/对齐/opcode/size/burst 非法）回截断后 `len+1` 拍 `SlaveErr`（`len=0` ⇒ 1 拍、`len=255` ⇒ 256 拍，仅末拍 `last=1`、`data=0`）；`Idle` 拍 `wr_beat_ready=0`，非 `Idle` 拍两请求 `ready=0`；读优先（`wr_addr_ready = active_idle && !rd_req_valid`，含 `rd_req` 非法时）；`PutFull` 与 `PutPartial` 均按 `wstrb` 逐字节写（`wstrb=0` 不写仍回 `Okay`）；`WrErrDrain` 仅按 `wr_beat.last` 结束、不按 `len`、全程不写 RAM；合法 `wr_addr` 首拍 `last=0` ⇒ 不提交并转排空；RAM 构造零初始化、复位与同 kind `set_config` 均不清；输入按 `AW/IDW/kLenWidth/kSizeWidth/kOpcodeWidth/kBurstWidth` 与 `wstrb&0xF`/字节 `&0xFF` 显式截断。
- **CppHdlBackend 复位与 API**：禁止 `simulator_.reset()` 与**一切 `set_value`**（输入只用 `set_input_value(ch_in<...>, uint64_t)`、读取只用 `get_port_value`）；复位固定为 `rst_n=0` 恰好 1 tick → `rst_n=1` 恰好 1 tick → `eval_combinational()`，构造末尾执行一次该序列；清流槽/暂存但 RAM 数据保留；PIMPL 内 `device_` 先于 `simulator_`，构造/析构 simulator 均在 `ch::core::ctx_swap(device_.context())` 作用域内以保护非 LIFO 多实例析构的线程局部 `ctx_curr_`；`set_jit_enabled(false)` 只保证后续拍走解释器（构造期 JIT 尝试已因 `mem_read_port` 跳过）。
- `MemMappedRamLeaf::tick()` 递增 `business_ticks_`（仅业务拍，不含构造/复位内部 tick）。

### D26-5 首刀装配、夹具与测试
- 首刀 **不接 JSON `connections[]`**、不 mirror 流端口进 `PortManager`；夹具为纯 C++ 单写者信号槽直连 + 固定手动步进（`attach(leaf)` 未挂载调 `step()` 抛 `std::logic_error`）。
- 若验证 `ModuleFactory` JSON 选 backend：**只在测试 TU 内** `ModuleFactory::registerObject`（配 RAII `unregisterObject` guard），**禁止 `REGISTER_CHSTREAM`/`REGISTER_ALL`**；`connections: []`；**禁止挂进 `TlmUnit` `internal_factory`/`children_`、禁止 `startAllTicks()`/`initiate_tick()`**（顶层 Step 7a 对未注册 adapter 跳过 ⇒ 不建端口不建 `PortManager`；内层会因 B-3 硬错返回 false）。
- 测试独立可执行文件 `cpptlm_stream_bundle_tests`（`test/CMakeLists.txt` 在 `add_executable(cpptlm_tests ...)` 前 `list(REMOVE_ITEM ...)` + 显式源 + `add_test`），避免与 GLOB 冲突并把 `registerObject` 副作用隔离在独立进程。

### D26-6 与既有契约的关系与推迟项
- **不适用内层 leaf adapter 义务**：`ADR-X.22` D6/main spec `tlm-unit-assembly-surface/spec.md:142` 的「leaf 另需注册 `ChStreamAdapterFactory`」主语是生产 `TlmUnit` 派生类；B-3 实现与 `spec.md:158-160` 只管 `TlmUnit` `internal_factory` 直接装配。首刀 L3 是**尚未作为 `TlmUnit` 内层 JSON leaf 交付的前置叶子组件**，故不注册 adapter 合法；且与用户最初「同意新增 stream-set adapter」相比是**首刀范围内的有意收敛**（stream-set adapter/第二步 core 改动推迟到壳阶段）。
- **壳形态不预裁**：未来既可走 `ADR-X.25` D25-1 的 `TlmUnit` 子类 C++ 组合路线，也可走专用壳 + `internal_factory` JSON 路线（后者须先完成 stream-set adapter/core 分支并协调 `V22-18`/main spec）；`ADR-X.25` D25-6 的「v1 外部 Packet 面无背压」与 5 流 3 入 2 出多拍背压的映射、`latency != 0` 拒绝规则均留待壳阶段裁决（见设计 §9 非规范性清单）。
- **现在冻结的叶子稳定边界**：构造签名 `(const std::string&, EventQueue*)`；5 流「逻辑名+方向+Bundle 类型」三元组；`tick()=1 拍` 与拍前 `last_beat` 快照语义；`do_reset` 清状态/流槽但保 RAM；标准 ready/valid 单写者背压规则；流标签不占 `req_in`/`resp_out`/`rsp_out`；Backend 不依赖 `Packet/TxnBlock/PortManager`。
- **推迟**：MemMapped 专用壳与 Packet E2E · JSON `connections[]` 流接线 · `TxnBlock↔id` 映射与多拍拼装 · 多 outstanding · exposed 流端口 · `direct_we`/`wr_obs_*` API · 宽度参数化 · 8 个参考 Packet 模块提升 · 生产 `ModuleFactory` 注册表与 `param_admission` 准入（壳阶段把本叶纳入 `param_admission`（键集 `{backend}`）时须对账收敛：内联未知键白名单退役或证明与准入表同源派生，避免同一语义出现两份 C++ 真源）。

### D26-7 构建开关与目标落点
- 根 `CMakeLists.txt` 新增独立选项 `CPPTLM_WITH_MEM_MAPPED_CPPHDL_BRIDGE`（默认 OFF，**OFF 完全跳过 `CPPHDL_ROOT`/库/LLVM 检查**）与 `CPPHDL_ROOT`（默认 `${CMAKE_CURRENT_SOURCE_DIR}/external/CppHDL`，ON 时由用户传 `/workspace/main/CppHDL`）。
- ON 时校验 `include/ch.hpp`、`include/ch-dev/ch_mem_mapped_ram_slave.h`、`build/libcpphdl.a`、`build/CMakeCache.txt` 存在，缺失 `FATAL_ERROR`；从缓存解析 `LLVM_DIR`/`CH_JIT_ENABLE`/`CMAKE_CXX_COMPILER`，`find_package(LLVM CONFIG ...)` 取 include/lib/version（**禁止硬编码 `LLVM-22`**），核对 CppTLM 与 CppHDL 编译器路径一致；桥接 TU 对齐 CppHDL 目录级宏（`CH_LOG_VERBOSE=0`、`CH_JIT_ENABLED=1` 当且仅当缓存为 ON）。
- 两个新 target：非桥接叶子静态库 `cpptlm_stream_bundle_leaf`（`CXX_STANDARD 17`，`PUBLIC` 链 `cpptlm_core`，**不进 `cpptlm_core`**，`cpptlm_sim`/`cpptlm_emulator` 零 CppHDL/LLVM 依赖）；桥接静态库 `cpptlm_mem_mapped_cpphdl_bridge`（`CXX_STANDARD 23`，CppHDL include/宏/库全部 `PRIVATE`，`libcpphdl.a` 在匹配版本 LLVM 库之前）。`cpphdl` 工厂表由**编译期条件 extern 函数引用**（`create_mem_mapped_cpphdl_backend()`）拉入桥接 `.o`，不依赖静态初始化自注册。不修改 `BUILD_RTL` / `src/rtl/CMakeLists.txt`。

### D26-8 协议族扩展缝边界（首刀不实施；已裁边界与未裁决项移交 follow-up）
- **D26-8(a) 首刀冻结重申**：本首刀维持 D26-1 的 L1/L2 非模板形态、D26-3 的非模板 `MemMappedBackend`、Metadata 范围外「多协议族通用 stream-set 框架」与 V26-14 推迟项**逐字不变**。选项 B 的否决理由（双注册类型 / 双准入）**不构成本选项的否决依据**；本选项不采用**仅针对首刀实现窗口**，不否定后续扩展评估。
- **D26-8(b) 缝的真实边界（已裁部分）**：区分「候选共享」与「不由槽层解决」——
  - *候选共享①（槽值与快照记录）*：每流槽值与拍前快照记录 `{valid, ready, payload}`、`fire` 谓词（`valid && ready`）与 `valid && !ready` 期间的稳定性检查。⚠ **`last_beat` 是「拍 k 的快照」，结构为 `{valid, ready, payload}`，与 payload 是否含 `last` 字段无关**——不含 `last` 字段的流同样产生拍前快照、同样进入 `last_beat`（`last` 只是部分 payload 的内部字段）。
  - *候选共享②（CppHDL flat-leaf 桥接帮助件）*：≤64-bit 校验的 `set_input_value`/`get_port_value` 包装、`ctx_swap` 保护的 simulator 构造/析构生命周期、1+1 复位与「驱输入 → `eval_combinational` → 拍前采样 → 1 tick → 不清槽」相位骨架。
  - *不由槽层解决（按族/按接口组特化或另立模型）*：per-field 叶子映射与端口前缀（`up_`/`down_` 等）；协议 FSM 与 Behavioral 语义；族级 `params` 白名单/保留键集；**多接口聚合模型**（DCache `up+down`、Fabric `M+S` 的**接口组组合**，而非扁平通道下标空间）；非流 sideband 与**无根级 `rst_n`** 的组件（如 `ChStreamMux` 的 `select`）；>64-bit CppHDL 端口的 multi-word 桥接（TLM 侧宽 `ch_uint<W>` 存储不截断，截断发生在桥接 I/O 入口）。
- **D26-8(c) Backend 形态裁决**：首刀 Backend **不模板化**；后续协议族默认采用**按族非模板接口** `step(OwnLeaf&)`（接口声明约 7 行/族）。模板化 Backend 接口**不省**派生类 `step` 覆写签名（参数类型两种写法完全相同），净收益仅约 4 行基类成员声明，不足以支撑改动 D26-3 的非模板契约。若 future 提案引入公共 `BackendBase<LeafT>`，须以**真实代码**证明相对非模板基线的净收益且不改既有族外部契约。
- **D26-8(d) 显式未裁决项与承接载体**：仍须 follow-up 裁决的 4 项——① 下一真实组件族选择与优先级（MemMapped 派生多接口 / RegBlock / proto AXI4-Lite·APB / `ch-cpu` 通用 Stream）；② 多接口聚合模型（候选方向：**接口组组合** 优于扁平 variadic L2 继承，须实证）与 sideband 模型；③ 若采用 variadic 槽列表，通道描述必须含 **`Dir`（方向，决定单写者归属）+ `Payload`（异构逐通道类型）**，单 `PayloadT` **不得**作为异构族通用解；具体族 L2 保留**具名访问器**（成员函数指针类型契约不丢），类型绑定用**精确返回类型相等**（`std::invoke_result_t` + `std::is_same_v`）而非裸 `std::is_invocable_v`；④ >64-bit multi-word 桥接。承接载体 = 已登记的 P2 improvement `cpptlm-tlm-unit-stream-bundle-leaf-generalization`（`.rddf/improvement-suggestions.md`，待起草）：已裁边界引用本条即可，未裁决项在 follow-up 提案内逐项闭合。

---

## 选项对比

| 选项 | 结论 | 理由 |
|---|---|---|
| **A. 非模板 L1/L2/L3 + 固定编译期常量 + `MemMappedBackend` 组合 + 同类型 `params.backend`** | ✅ **采用** | 单类型单准入；同一拓扑只改 `params` 即可切 backend；CppHDL 宽度/窗口本就编译期锁死（F-8）；组合避免两棵端口继承树漂移 |
| B. 模板化 `LeafBase<BackendT>` / 不同注册类型名 | ❌ 不采用 | 模板化基类仍需非模板落点；双注册类型要两份准入/类型名且用户要求 JSON 切换；已有 `SspDrivenProtocolEngine` 准入失效先例 |
| C. 类型擦除端口表（`std::any` / 字符串键值） | ❌ 不采用 | 丢编译期 Bundle 类型检查，类型错配从编译错变成运行错 |
| D. 注册继承 `StreamAdapterBase` 的 stream-set adapter 进 `ChStreamAdapterFactory` | ❌ 不采用（首刀） | Step 7a 无条件加 4 个假 `req_*/resp_*` 端口（F-3）并误导壳候选；不进 Step 7a 则成死注册；现有 adapter 链路无真背压（F-10） |
| E. 一次到位改 core Step 5/6/7a/7b/7c 支持命名流 | ❌ 不采用（首刀） | 触及 30+ change 依赖的核心装配；非 TlmUnit 端点 `WARN+continue` 与 Step 5 自动建 VC 端口是既有契约；与「core 尽量不动」冲突 ⇒ 推迟为壳阶段待裁决问题（§9） |
| F. L2 流槽做成「容量 1 内部缓冲队列」 | ❌ 不采用 | `ready` 由队列占用决定会与 CppHDL 状态机 `ready` 方程分叉（`Idle` 时 `wr_beat_ready=0` 等），且平白增加弹性级/延迟；单写者直通信号槽 + `last_beat` 快照才与引脚级协议一一对应 |
| G. 照抄 `HybridCacheWrapper` 时序（`set_value → tick → 读输出`、`simulator_.reset()`、post-tick 采样） | ❌ 不采用 | 对 `ch_out` 写值编译错；`reset()` 清零 `rst_n` 导致持续复位；先 tick 后采样会把第 k+1 拍当第 k 拍结算（F-9/F-12） |
| H. 复用 `BUILD_RTL` / 修正 `src/rtl/CMakeLists.txt` / 硬编码 LLVM-22 | ❌ 不采用 | 触碰既有 `cpptlm_rtl`/`HybridCacheWrapper`；LLVM 版本与 CppHDL 缓存不符（LLVM 18）且缺库仅 warning；新增独立选项 + 缓存解析零回归 |
| I. 逐拍直读 CppHDL 内部 RAM / 给 5 Bundle 加 `TxnBlock` 8 字段对接现壳 | ❌ 不采用 | `Simulator` 无公开 RAM 读口（F-13），`#define private public` 属 hack；现壳是 Cache 单包往返模型，装不下 `wr_addr`+`wr_beat` 与多拍 `rd_beat`，加 8 字段还混淆流级 `id` 与事务 `handle` |
| J. L2 流槽 / 原语层模板化（区别于 B 的 `LeafBase<BackendT>` 与 C 的类型擦除） | ❌ 不采用（**首刀窗口**；不否定后续扩展评估） | 槽层本体仅「值槽 + `fire`/快照记录」——`fire` 就是 `valid && ready` 一个布尔式、快照是一次聚合拷贝，**无队列状态机、无握手推进逻辑**；模板化 Backend 接口**不省**派生 `step` 覆写签名（净省约 4 行基类成员声明）；首刀真实难点在 per-field 叶子映射/端口前缀、协议 FSM、>64-bit 桥接与**尚未定型的多接口聚合**——均不在槽模板化可解决范围内。首刀维持 D26-1/D26-3 非模板；已裁边界与未裁决项见 **D26-8** |

---

## Consequences（后果 / 代价）

### 正面
- 首个可复用的「Bundle 叶子」底座：L1/L2/L3 职责固定，**L1 守卫模式与 L3 组合模式**可供后续协议族/角色参照；**跨协议族扩展的真实边界见 D26-8**（不覆盖 per-field 叶子映射/端口前缀、协议 FSM、多接口聚合、sideband、>64-bit 多字桥接）；`tlm_legacy`/`core`/`framework` 既有文件零改动。
- 行为模型与 CppHDL 周期模型**同端口、同拍前快照、逐拍差分 + 总线回读**可验证；同一 `params.backend` 切换，非法值 fail-loud；CppHDL 仅隔离在独立 target/测试可执行文件。
- 首刀不碰 Step 5/6/7a/7b/7c，不新增假端口/第二套端口机制；叶子稳定边界冻结，壳阶段不返工。

### 负面 / 代价
- 首刀不能经 JSON `connections[]` 接线，只能夹具直连；壳阶段另立 change 裁决壳形态与装配（含 stream-set adapter 与 `V22-18`/main spec 协调）。
- 顶层 `ModuleFactory` 能实例化出一个**无端口、无人驱动**的叶子并返回 true（未注册 adapter 走 `DPRINTF+continue` 的既有语义）⇒ 首刀只靠测试纪律禁止挂进 `TlmUnit` 内层工厂/`children_`；内层工厂会因 B-3 硬错返回 false。
- 非桥接叶子放在独立静态库 `cpptlm_stream_bundle_leaf`（不进 `cpptlm_core`）⇒ 后续壳 change 的使用方 target 须显式链接该库，不能假设链 `cpptlm_core` 就有 L3 符号。
- 固定宽度/窗口常量意味着首刀只支持一组 CppHDL 模板实例；多宽度另开 change。
- BehavioralBackend 要对齐 7 状态细粒度语义与位宽截断，实现成本高于「功能模型」。
- 各协议族 L2 槽声明与 Backend 接口保留少量**按族样板**（Backend 接口约 7 行/族）；首刀**有意不为消除该样板而模板化**——通用化的净收益待真实第二族落地后另行裁决（D26-8(b)/(c)）。

### 风险

| # | 风险 | 缓解 |
|---|---|---|
| R1 | 叶子被 `ModuleFactory` 装配时被强加假端口/误认壳候选 | 不注册 `ChStreamAdapterFactory`、禁 `REGISTER_CHSTREAM`；`set_stream_adapter` 拒非空；流标签不占 `req_in`/`resp_out`；V26-3 |
| R2 | `params.backend` 非法值静默回落 behavioral | 枚举白名单 + 工厂表 + 未编入 `cpphdl` 同样抛；未知键/保留键显式拒绝；V26-4 |
| R3 | Behavioral 与 CppHDL 语义漂移（任意非法读拍数 / 写错误排空 / 截断 / `Idle` 时 `wr_beat_ready=0`） | 两段式 `comb/advance_edge` + 拍前 `last_beat` 差分 + 手推 golden（V26-7~12） |
| R4 | 相位/采样错位（先 tick 后采样、清槽、缓冲队列） | 单写者信号槽 + 拍前快照 + 夹具只读 `last_beat`；V26-5/V26-11 |
| R5 | CppHDL 构建路径/LLVM 版本/宏定义不一致 ⇒ ON 链接失败或 ABI 隐患 | 独立选项 + 缓存解析 `LLVM_DIR` + 宏对齐 + 编译器一致性检查 + 缺失 `FATAL_ERROR`；V26-13 |
| R6 | 多实例非 LIFO 析构残留 `ctx_curr_` 悬垂指针 | `ctx_swap` 作用域包住 simulator 构造/析构；多实例交叉销毁测试；V26-11 |
| R7 | 契约依赖 CppHDL 内部语义，上游变化后漂移 | 版本锚点 = `CppHDL@af302f192a70f7c053e3c5d8d21591abec952246`（签发前复核工作树干净且 `libcpphdl.a` 由该源码构建）+ 差分/回读判据 |
| R8 | 跨复位幽灵 beat/响应泄漏或 RAM 被误清 | 两 backend 同步 reset 契约（清槽/暂存保 RAM）+ 多状态复位矩阵；V26-11 |

### 回滚路径
首刀全部为新增文件/新增 target（新 Bundle 头、新域目录、新 CMake 选项 OFF、新测试可执行文件）+ 索引/CMake 登记；不修改 `tlm_legacy`/`core`/`framework` 既有文件与 `BUILD_RTL`/`cpptlm_rtl`。回滚 = 删除新增文件与 target，无数据迁移、无既有路径行为变化。

---

## Verification（可勾选验收判据，前瞻）

- [x] **V26-1（改动面冻结）**：相对 change 基线 commit 的 `git diff --name-only <base>` + 未跟踪文件清单核对：冻结目录 `include/{core,framework,tlm_legacy}/**` 与 `src/{core,framework,tlm}/**` 零改动；全路径冻结头 `include/abi/cpptlm_emulator.h`、`include/bundles/pcie_bundles_tlm.hh`、`include/tlm_legacy/gpu/pcie_endpoint_tlm.h`、`include/tlm_legacy/gpu/pcie_display_device.hh` 及 `src/rtl/CMakeLists.txt`、`test/rtl/CMakeLists.txt`、`include/bundles/cpphdl_types.hh`、`include/bundles/bundle_serialization.hh`、`include/modules_cluster.hh`、`include/chstream_register.hh` 零 diff；允许新增仅限精确文件清单（`include/bundles/mem_mapped_bundles_tlm.hh`、`include/tlm_unit/stream_bundle_leaf.hh`、`include/tlm_unit/mem_mapped_backend.hh`、`include/tlm_unit/mem_mapped_leaf.hh`、`include/tlm_unit/mem_mapped_ram_leaf.hh`、`src/tlm_unit/mem_mapped_ram_leaf.cc`、`src/tlm_unit/mem_mapped_ram_leaf_cpphdl.cc`、`test/test_stream_bundle_mem_mapped.cc`、`docs/architecture/21-stream-bundle-leaf-design.md`、`docs/adr/ADR-X.26-stream-bundle-leaf-layer.md`）；允许修改既有文件仅精确清单（`CMakeLists.txt`/`src/CMakeLists.txt` 仅加 target/子目录、`test/CMakeLists.txt`、`docs/architecture/README.md`、`docs/adr/README.md`、`AGENTS.md` 仅 STRUCTURE 树与子目录 AGENTS 索引两处登记、`include/AGENTS.md` 仅新文件表登记）；不新增子目录 `AGENTS.md`。核对域 = 代码/测试/构建与所列文档路径（`include/`、`src/`、`test/`、`CMakeLists.txt` 及所列 docs 文件）；`openspec/changes/<name>/**`（立项与 tasks 勾选）及 `.rddf/` 工作流状态/审稿产物不属本代码改动面核对范围（非本 change 的既有脏文件按基线前快照豁免）。
- [x] **V26-2（Bundle 契约与 C++17 公共头）**：5 个 `MemMapped*Bundle` 字段/宽度与 canonical 一致，`static_assert` trivially-copyable + standard-layout + `ch_uint<W>::width` + 字段类型 `is_same` + `!is_same_v<MemMappedRdReqBundle, MemMappedWrAddrBundle>`；全部 5 个公共头以 `${CMAKE_CXX_COMPILER} -std=c++17 -fsyntax-only -Iinclude -Iinclude/core -Iexternal/json` 独立探针编译通过，且不直接 `#include` CppHDL 头、公共声明不暴露 CppHDL 类型（传递包含 `tlm_stub` 豁免）、不 include `core/module_factory.hh`（含 C++23 `<print>`）；ON 时桥接 `.cc` 对 canonical 常量（`kOpcodeWidth/kRespWidth/kBurstWidth/kSizeWidth/kLenWidth/kOpGet/kOpPutFull/kOpPutPartial/kRespOkay/kRespSlaveErr/kBurstIncr`）补编译期相等断言。
- [x] **V26-3（5 流契约可机判）**：`kStreamSpecs` 恰为指定 5 元组（名字/方向/Bundle 类型一一对应，5 名互不相同）；成员函数指针类型 `static_assert` 证明访问器类型错配不可调用；`num_ports()==1 && active_port_count()==1`；`!ChStreamAdapterFactory::get().knows("MemMappedRamLeaf")`；`set_stream_adapter(nullptr)` 不抛、非空 `cpptlm::StreamAdapterBase*` 抛；顶层 JSON 装配后 `!leaf->hasPortManager()`。
- [x] **V26-4（backend 选择 fail-loud）**：所有构建下 JSON 无 `params`/`{}`/`{"backend":"behavioral"}` 均成功且 kind 为 `behavioral`；`"cpphdl"` 仅 ON 且 `has_backend("cpphdl")==true` 时装配成功，OFF 时 `set_config` 抛 `ParamValidationError`、`ModuleFactory::instantiateAll` 返回 `false` 且 `getInstance(name)==nullptr`；逐一测 9 个保留键（含 `words`）+ 任意未知键 + 非字符串/`null`/数字/布尔/数组/对象 `backend` + 非 object `params`（含 `null`）；用**非零 RAM** 测两次 `set_config` 幂等（backend 指针不变 + RAM 保留），tick 后同 kind 仍幂等、异 kind 抛且旧实例可继续跑；测试 TU `registerObject` 配 RAII `unregisterObject`、栈顺序 `EventQueue eq` → `ModuleFactory mf(&eq)`、不调 `startAllTicks()`；外部二进制 `build/bin/cpptlm_sim --list-types` 不含 `MemMappedRamLeaf`。
- [x] **V26-5（单写者信号槽与夹具）**：每拍断言 IN `ready` 严格等于状态方程、OUT `valid/payload` 仅在 Backend 写、环境字段不被 Backend 改且反向亦然；环境拉 `rd_beat.ready`/`wr_resp.ready=0` 时 OUT `valid/payload` 多拍稳定、恢复后恰好交付一次；上游在 IN `ready=0` 时保持 `valid+payload` 不丢不重；夹具未 `attach(leaf)`（`leaf_==nullptr`）调 `step()` 抛 `std::logic_error`；夹具步进不依赖 `EventQueue`/`stable_id`。
- [x] **V26-6（单 outstanding 与读优先边界）**：`Idle` 同拍 `rd_req.valid && wr_addr.valid` 仅收读（**含 `rd_req` 本身非法时**，因 `wr_addr_ready = active_idle && !rd_req_valid`）；在途 `Rd/RdErr/WrBeat/WrErrDrain/WrResp/WrErrResp` 期间两请求 `ready` 均 0（含 `Rd` 响应被 `ready=0` 卡住时）；任意拍 `!(rd_beat.valid && wr_resp.valid)`；两 backend 一致。
- [x] **V26-7（合法路径拍号与 golden）**：拍 k 发生 `fire` → 紧邻拍 k+1 响应 `valid=1` → 若拍 k+1 `ready=1`，拍 k+2 回 `Idle` 且响应 `valid=0`；窗口边界 `0x0`、`0x3FC` 合法；`0x400`、`0xFFFFFFFC` 窗口外非法；偏移 `0x2` 非对齐非法；`size!=2`、`len!=0`、`burst=Fixed(1)` 或 `Wrap(2)`、写用 `Get`、读用 `PutFull`/`PutPartial` 均非法；写 `0xAABBCCDD (wstrb=0xF)` 再写 `0x11223344 (wstrb=0x5)` → 读回 `0xAA22CC44`；`PutFull` 配部分 `wstrb` 只写选中字节；`wstrb=0` 不改数据仍回 `Okay`；`id` 回显。
- [x] **V26-8（任意非法读）**：窗口外/非对齐/坏 opcode/坏 size/坏 burst 各成因均同时测 `len=0`（1 拍 `SlaveErr,last=1,data=0`）与 `len>0`；`len=255` 断言恰好 **256** 拍、仅第 256 拍 `last=1`；逐拍 `rd_beat.ready=0` 背压下拍数不前进、恢复后不重拍；`corrupt=0`、`id` 为接受时截断回显 id。
- [x] **V26-9（非法写/bad last 与 RAM 证据）**：非法 `wr_addr` 覆盖窗口/对齐/opcode/size/len/burst 各成因；`WrErrDrain` 期间 `wr_beat_ready=1`、`wr_resp_valid=0`，排空终止严格由 `wr_beat.last` 决定（含 `len=3` 非法写只发 1~2 拍即 `last=1` 立即结束）；`WrErrResp` 回 `SlaveErr` 且 `id` 为接受 `wr_addr` 时截断 id；合法 `wr_addr` 首拍 `last=0`（`wstrb!=0`）⇒ `WrErrDrain` → `SlaveErr`；结束后用总线读回断言整字（最好全窗口）零改动。
- [x] **V26-10（位宽截断手推期望）**：`addr=2^32` → 截为 `0`（合法读地址 0）；`len=0x100` → 截为 `0`（其余合法时回 1 拍 `Okay`）；`len=0x101` → 截为 `1`（非法读回 2 拍 `SlaveErr`）；`id=0x1F` → 回显 `0xF`；`opcode=0x10` → `Get`；`size=0xA` → `2`（合法）；`burst=4` → `Incr`；`wstrb=0x1F` → 等效 `0xF`；两 backend 同结果。
- [x] **V26-11（相位、复位与多实例）**：复位固定 `rst_n=0` 恰好 1 tick → `rst_n=1` 恰好 1 tick → `eval_combinational()`；复位矩阵覆盖 `Rd`（`ready=0` 卡住）、`RdErr`（中间拍与末拍前）、`WrBeat`（等 beat）、`WrErrDrain`（未到最后与最后一拍前）、`WrResp`、`WrErrResp`；复位同步清夹具 `in.valid` 与 scoreboard，复位后空跑 ≥N 拍无旧响应，复位前写入的非零 RAM 读回保留；相位用外部可观测断言 + 源码静态检查 `mem_mapped_ram_leaf_cpphdl.cc` 无 `simulator_.reset(`、无 `set_value(`；两 CppHdlBackend 实例以非 LIFO 顺序销毁不崩溃且 `ctx_curr_` 无悬垂（多实例交叉销毁测试）。
- [x] **V26-12（逐拍差分 + 黑盒 RAM 等价 + 覆盖与负控）**：拍前 `last_beat` 比对 5 流 `valid/ready`；`valid==1` 时比对全部 payload；`valid && !ready` 拍间断言 `valid` 保持且 payload 逐字段不变（`valid=0` 载荷不比）；每段激励排空至双方 `Idle` 且全 `valid=0` 后用合法 `rd_req` 黑盒扫读全部 256 字比对（复位后、非法写/bad last、部分 `wstrb` 后也回读；可选只读 `wr_obs_*` 采样对拍）；每实例每拍消耗同样 PRNG、按各自 `last_beat.fire` 维护输入保持；覆盖计数下限 >0（合法读/写 fire、非法 `len=0` 读、非法 `len>0` 读、bad_addr 排空、bad_last 排空、被背压拍、同拍 rd/wr 优先、截断请求、非 Idle 复位）；对拍器负控：人工翻转一拍快照字段或错算一拍 `RdErr` 必报不一致；OFF 构建 behavioural 全绿且 `cpphdl` 被拒。
- [x] **V26-13（构建与文档闸）**：默认 OFF 配置/构建/ctest 无新增失败；`BUILD_RTL` 不受影响、`src/rtl` 与 `test/rtl` CMake 零 diff；ON 且 `CPPHDL_ROOT` 无效在独立 build 目录 `FATAL_ERROR`；ON 且有效时 `has_backend("cpphdl")==true`、差分用例真实执行（非 `SUCCEED` 空转）且全绿；测试为独立可执行文件 + `add_test` 显式源；`Debug + USE_ASAN=ON` 下跑 `[stream_bundle][mem_mapped]` 0 ASan/LSan 错误（测试不调 `startAllTicks()`）；过闸命令：`bash scripts/test/docs_sync_check.sh --strict`、`python3 scripts/test/agents_md_lint.py --all --strict`、`bash scripts/test/docs_index_consistency_check.sh`、`bash scripts/test/docs_adr_index_check.sh`、`python3 scripts/test/adr_pointer_resolution_check.py`；无 `.disabled` 测试、无 TODO。
- [x] **V26-14（推迟清单落盘）**：change `proposal.md` 的 Non-Goals/Out of Scope 写明 D26-6 推迟项（含不含 `TlmUnit` MemMapped 壳/Packet E2E、不含 JSON `connections[]` 流接线、不含多 outstanding、不暴露流端口、不动 `direct_we`/`wr_obs_*` 公开面、不做宽度参数化、不提升 8 个参考模块、不进生产 `ModuleFactory`/`param_admission`、不挂进 `TlmUnit` `internal_factory`/`children_`），并写明**壳阶段装配形态（`internal_factory` adapter 路线 vs `ADR-X.25` C++ 组合路线）留待壳阶段裁决**；本 change 验收条款不含 core Step 5/6/7a/7b/7c 改造。
- [x] **V26-15（选项 J / D26-8 决策落盘，纯文档判据）**：选项表恰有 1 行以 `| J.` 开头、且既有 `| G.`（`HybridCacheWrapper` 时序选项）原样保留；D26-8 含 D26-8(a)~(d) 及「接口组组合 / `last_beat` 与 `last` 字段无关 / >64-bit / `cpptlm-tlm-unit-stream-bundle-leaf-generalization`」锚点；D26-1~D26-7、V26-1~V26-14、Metadata 范围外行相对**本轮决策修订前的 sha256 区段快照**逐字一致（⚠ **禁止对未入 git 文件使用裸 `git diff`**——ADR-X.26/doc21 当前为 untracked，`git diff` 对其恒为空）；本项仅核对文档，由 architect 于 P0 前核验并勾选，**不映射为首刀实现 AC、不要求任何模板或第二族代码**。

---

## Status Update

### 2026-12-29 · V26-1 允许修改清单扩项（`include/utils/var_resolver.hh` 1 行）

**背景**：change `cpptlm-tlm-unit-stream-bundle-leaf` 的 AC-4 要求 `ModuleFactory::instantiateAll` 的 JSON 中 `params:{}` 走 `on_config_loaded` 默认分支并成功，同时 `params:null` 抛 `ParamValidationError`。实测 `include/utils/var_resolver.hh::VarResolver::resolveAll` 的 object 分支修复前为 `nlohmann::json result;`（默认是 `null`），空 object 零循环 ⇒ 返回 `null`（与数组分支已修为 `json::array()` 的 commit `458a9d7` 同构遗留）。`src/core/module_factory.cc:311` 对整棵 config 过该函数 ⇒ JSON `params:{}` 与 `params:null` 在 `on_config_loaded` 不可区分。

**决定**：扩项 V26-1 的允许修改既有文件清单，加入 `include/utils/var_resolver.hh`，**仅限** `VarResolver::resolveAll` object 分支初始化为 `nlohmann::json result = nlohmann::json::object();` 的 1 行语义改动（与数组分支对称）。`params:null` / 非 object / 数组 / 标量语义不变。不改 `src/core/**`、不改 main spec 契约面（`skip_specs: true` 与 AC-9b 无 spec delta 不变）。测试断言并入白名单内 `test/test_stream_bundle_mem_mapped.cc`（不改 `test/test_var_resolver.cc`）。

**范围与语义**：V26-1~V26-15 原文行一字不动（V26-15 的区段 sha256 保持可复现）；本段为有效追加。同期受控治理同步：`.rddf/improvements/cpptlm-tlm-unit-stream-bundle-leaf.md` 与 `openspec/changes/cpptlm-tlm-unit-stream-bundle-leaf/proposal.md` 的 AC-1 白名单同步；`design.md` §11 与 `baseline-snapshot.md` 追加修订记录（原 P0 sha256 不覆盖）。

**依据**：2026-12-29 oracle + metis 咨询（空 object 塌缩根因 / 回归风险静态评估低 / 推荐路径 A）与用户裁决「选 A」。

### 2026-12-29 · change 归档与 V26-1~V26-14 核销

**归档**：change `cpptlm-tlm-unit-stream-bundle-leaf` 已归档至 `openspec/changes/archive/2026-12-29-cpptlm-tlm-unit-stream-bundle-leaf/`（实现分支 `openspec/cpptlm-tlm-unit-stream-bundle-leaf` 已合入 `main`；归档 commit `6254a31e`）。

**验收**：`.rddf/reviews/cpptlm-tlm-unit-stream-bundle-leaf-verify.md` / 机读判决 `.rddf/state/verifier/.ac-verdict-cpptlm-tlm-unit-stream-bundle-leaf.json`：`verification_state = passed`、`failed_acs = []`；AC-13 记 partial（CppHDL 共享仓 HEAD 已漂移至 `49d885f8`，锚点 `af302f19` 为其祖先且 `include/ch-dev`、`include/interconnect/canonical` 零 diff；全量 OFF ctest 6 项失败与主仓基线 `a1cfd80c` 同集同因，本 change 新增失败 0）。V26-1~V26-14 逐条核销为 `[x]`（对应 change AC-1~AC-9b；其中 AC-9a 即 AC-13 记 partial，仅剩 CppHDL HEAD 锚点字面项）；V26-15 已于决策落盘时核销。

**状态**：由 Proposed 转 Accepted（决策已由归档 change 实施并验收）。

### 2026-12-30 · D26-8(d) 移交 ADR-X.27 承接 + D26-7 target 标准声明 scoped 更新

- `ADR-X.27`（业务接口 Bundle 抽象与 CppHDL 桥接契约，Proposed）已承接 D26-8(d)①~④ 的本期裁决（B1 `ChMemMappedRegBlock`；per-interface-shape 显式组合；本期不抽公共 variadic 槽模板；≤64-bit 桥接、>64-bit multi-word 留待真实消费者），详见 ADR-X.27 D27-3。
- D26-7 中 `cpptlm_stream_bundle_leaf` target 的标准声明经 ADR-X.27 D27-4 **scoped 更新为 `cxx_std_23`（`PUBLIC`）**（因新增公共接口头为 C++23）；V26-2 的 5 个 MemMapped 公共头 C++17 `-fsyntax-only` 探针义务不变、不取代，原 5 头与已归档 change AC 不动。
- 实施范围、精确白名单与验证判据以 ADR-X.27 D27-5 / V27-1~V27-8 为准；本段仅 append 有效语义说明（per ADR-GOV-01 D0），不改本 ADR 既有正文与 V26 区段。
