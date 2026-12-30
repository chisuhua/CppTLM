# 21 — Stream Bundle 叶子层详细契约（首刀：CppHDL MemMapped Ram Slave）

> **状态**: ✅ 已实施并归档（与 `ADR-X.26` 配套的详细设计契约，v0.3 · 2026-12-29；本版新增 §9.1 协议族扩展缝候选边界（非规范性，移交 follow-up）；对应 change 于 2026-12-29 归档）
> **真源优先级**: 决策与取舍以 `docs/adr/ADR-X.26-stream-bundle-leaf-layer.md` 为准；本文展开接口/字段/相位/测试契约。
> **关联 change**: `openspec/changes/archive/2026-12-29-cpptlm-tlm-unit-stream-bundle-leaf/`（已归档；验收报告 `.rddf/reviews/cpptlm-tlm-unit-stream-bundle-leaf-verify.md`）
> **Parent**: `docs/architecture/15-tlm-unit-architecture.md` · `16-tlm-unit-subtopology-system-design.md` · `19-tlm-unit-leaf-shell-pilot-design.md` · `20-tlm-unit-design-container-infrastructure.md`
> **CppHDL 版本锚点**: `CppHDL@af302f192a70f7c053e3c5d8d21591abec952246`（2026-12-28 工作树干净；签发前复核 `build/libcpphdl.a` 由该源码构建）

## 1. 术语与边界

| 术语 | 含义 | 平面 |
|---|---|---|
| **TlmUnit 壳** | `TlmUnit` 子类（既有 `TlmUnitPacketShell` 为 Cache 参考实现）；未来 MemMapped 壳形态留待壳阶段裁决 | Packet（`TlmUnit` 边界） |
| **Bundle 叶子（leaf）** | `ChStreamModuleBase` 派生类，本文 L1/L2/L3；首刀**不经 `TlmUnit` 装配**，仅直连夹具 | Bundle |
| **Backend** | `MemMappedBackend` 实现（`BehavioralBackend` / `CppHdlBackend`），只读写 L2 流槽 | Bundle 内部 |
| **流槽（stream slot）** | L2 声明的**单写者直通信号槽**：`valid` + `ready` + 强类型 payload（无内部缓冲、无额外弹性级） | Bundle 内部 |

**边界规则（不可违反）**：Bundle 不越 `TlmUnit` 壳（`ADR-X.21` D3b / `ADR-X.22` D6）；叶子不感知 `Packet`/`TxnBlock`/`TransactionTracker`/`PortManager`；首刀叶子不进 `ChStreamAdapterFactory`、不 mirror 流端口、不接 JSON `connections[]`、不挂进 `TlmUnit` `internal_factory`/`children_`。首刀叶子是「尚未作为 `TlmUnit` 内层 JSON leaf 交付的前置叶子组件」，故不适用 `ADR-X.22` D6/main spec `spec.md:142` 的内层 leaf adapter 义务（`spec.md:158-160` 只管 `internal_factory` 直接装配且宿主为 `TlmUnit` 的情形）。未来壳形态或走 `ADR-X.25` D25-1 的 C++ 组合路线，或走专用壳 + `internal_factory` JSON 路线（后者须先做 adapter/core 改动与 `V22-18` 协调）；`ADR-X.25` D25-6 规定 `TlmUnit` v1 外部 Packet 面无背压/队列/retry 契约——5 流 3 入 2 出多拍背压如何映射，留壳阶段裁决（§9）。

## 2. 文件与构建布局（首刀）

| 文件 / target | 内容 |
|---|---|
| `include/bundles/mem_mapped_bundles_tlm.hh` | TLM 版 5 个 `MemMapped*Bundle` + canonical 字段宽度常量 |
| `include/tlm_unit/stream_bundle_leaf.hh` | L1 `StreamBundleLeafBase`（非模板） |
| `include/tlm_unit/mem_mapped_backend.hh` | 非模板 `MemMappedBackend` 接口 + `has_backend(kind)` + 工厂声明（无 CppHDL 类型） |
| `include/tlm_unit/mem_mapped_leaf.hh` | L2 `MemMappedSlaveLeafBase`：固定常量、5 流槽、`kStreamSpecs`、类型化访问器、`last_beat` 快照类型 |
| `include/tlm_unit/mem_mapped_ram_leaf.hh` | L3 `MemMappedRamLeaf`：`params.backend` 加载、backend 持有、`tick/do_reset` |
| `src/tlm_unit/mem_mapped_ram_leaf.cc` | BehavioralBackend + L3 实现 + 编译期条件工厂表 |
| `src/tlm_unit/mem_mapped_ram_leaf_cpphdl.cc` | `CppHdlBackend` 全部定义（PIMPL）与 `create_mem_mapped_cpphdl_backend()`；仅桥接 target 编译（C++23 + CppHDL） |
| `test/test_stream_bundle_mem_mapped.cc` | 夹具 + Behavioral/差分/参数/装配用例（标签 `[stream_bundle][mem_mapped]`） |
| target `cpptlm_stream_bundle_leaf`（STATIC） | 非桥接叶子实现（`mem_mapped_ram_leaf.cc` + ADR-X.27 新增 RegBlock）；`CXX_STANDARD 23`（ADR-X.27 D27-4 scoped 更新；原 5 个公共头 C++17 探针保留）；`PUBLIC` 链 `cpptlm_core`；**不进 `cpptlm_core`** |
| target `cpptlm_mem_mapped_cpphdl_bridge`（STATIC，仅 ON） | 桥接实现；`CXX_STANDARD 23`；CppHDL/LLVM include/定义/库全部 `PRIVATE` |
| target `cpptlm_stream_bundle_tests`（可执行） | 在 `test/CMakeLists.txt` 的 `add_executable(cpptlm_tests ...)` **之前** `list(REMOVE_ITEM TEST_SOURCES ...)` 移出本测试，显式源 + `catch_amalgamated.cpp`；链 `cpptlm_core` + `cpptlm_stream_bundle_leaf`（ON 时在其后链 `cpptlm_mem_mapped_cpphdl_bridge`）；`add_test(NAME stream_bundle_mem_mapped COMMAND cpptlm_stream_bundle_tests "[stream_bundle][mem_mapped]" -r compact)` |

**构建开关（根 `CMakeLists.txt`，OFF 完全跳过相关检查）**：
- `option(CPPTLM_WITH_MEM_MAPPED_CPPHDL_BRIDGE "Build CppHDL MemMapped bridge" OFF)`；`set(CPPHDL_ROOT "${CMAKE_CURRENT_SOURCE_DIR}/external/CppHDL" CACHE PATH "...")`。
- ON 时校验 `${CPPHDL_ROOT}/include/ch.hpp`、`${CPPHDL_ROOT}/include/ch-dev/ch_mem_mapped_ram_slave.h`、`${CPPHDL_ROOT}/build/libcpphdl.a`、`${CPPHDL_ROOT}/build/CMakeCache.txt` 存在，缺失 `FATAL_ERROR`。
- 从 `${CPPHDL_ROOT}/build/CMakeCache.txt` 解析 `LLVM_DIR`、`CH_JIT_ENABLE`、`CMAKE_CXX_COMPILER`；`find_package(LLVM CONFIG REQUIRED PATHS "${LLVM_DIR}" NO_DEFAULT_PATH)`（或显式 `CPPHDL_LLVM_DIR` 覆盖并校验版本一致）取 `LLVM_INCLUDE_DIRS`/`LLVM_LIBRARY_DIRS`/`LLVM_VERSION_MAJOR`；**禁止硬编码 `LLVM-22`**；链接 `LLVM` / `LLVM-${LLVM_VERSION_MAJOR}` 并加 `target_link_directories(... ${LLVM_LIBRARY_DIRS})`；核对 CppTLM 与 CppHDL `CMAKE_CXX_COMPILER` 路径一致，不一致报明确诊断。
- 桥接 target 的 include 目录（全部 PRIVATE）：`${CPPHDL_ROOT}/include`、`include/core`、`include/ast`、`include/abstract`、`include/utils`、`external/inipp`、`${LLVM_INCLUDE_DIRS}`；编译定义 PRIVATE 对齐 `CH_LOG_VERBOSE=0`，且当且仅当 `CH_JIT_ENABLE=ON` 定义 `CH_JIT_ENABLED=1`；链接 PRIVATE `${CPPHDL_ROOT}/build/libcpphdl.a` 在匹配版本 LLVM 库之前。
- 工厂表：`mem_mapped_ram_leaf.cc` 内编译期条件分支；ON 时 `"cpphdl"` 项引用 `create_mem_mapped_cpphdl_backend()`（桥接 `.cc` 定义的外部链接函数，强制链接器拉出该 `.o`）；OFF 不引用该符号且 `"cpphdl"` 不在表中。**禁止**依赖静态初始化自注册（STATIC 归档可能死剥离）。
- 不修改 `BUILD_RTL`、`src/rtl/CMakeLists.txt`、`test/rtl/CMakeLists.txt`。

## 3. Canonical MemMapped 5 流契约

### 3.1 常量（分层真源：协议编码真源在 CppHDL，实例参数为 D26-1 契约）

**分层真源口径（ADR-X.27 D27-5 / D2）**：协议字段宽度与编码（`Opcode`/`Resp`/`Burst` 及 `kOpcodeWidth`/`kRespWidth`/`kBurstWidth`/`kSizeWidth`/`kLenWidth`）的真源是 CppHDL `interconnect/canonical/fields.h`；TLM 侧 `include/bundles/mem_mapped_bundles_tlm.hh` 的常量/枚举是**本地镜像**，由桥接 `.cc` 的全量 `static_assert` 对账（ADR-X.27 D2 首里程碑补齐 10 个已建模编码值、未建模 opcode/burst 冲突自由断言与字段布局断言）。`kAddrWidth/kIdWidth/kDataWidth/kStrbWidth/kWindowBase/kWindowSize/kWords` 这 7 个实例参数是 **D26-1 的本侧实例契约**（同时作为 `ChMemMappedRamSlave<AW,IDW,DW,SW,Words,WindowBase,WindowSize>` 模板实参）。

`namespace tlm_unit::mem_mapped` 内 `constexpr`（同时是 CppHDL `ChMemMappedRamSlave<AW,IDW,DW,SW,Words,WindowBase,WindowSize>` 的模板实参，桥接 `.cc` 用 `static_assert` 对齐 CppHDL canonical 常量）：

| 常量 | 值 | 约束来源 |
|---|---|---|
| `kAddrWidth` | 32 | `AW >= 8` |
| `kIdWidth` | 4 | `IDW >= 1` |
| `kDataWidth` | 32 | `DW == 32`（CppHDL static_assert） |
| `kStrbWidth` | 4 | `SW == 4`（CppHDL static_assert） |
| `kWindowBase` | 0 | 对齐 `WindowSize`、窗不越 `2^AW` |
| `kWindowSize` | 1024 | 2 的幂 |
| `kWords` | 256 | `Words * (DW/8) == WindowSize` |

字段编码常量：`kOpcodeWidth=4, kRespWidth=3, kBurstWidth=2, kSizeWidth=3, kLenWidth=8`；`opcode ∈ {Get=0, PutFull=1, PutPartial=2}`；`resp ∈ {Okay=0, ExOkay=1, SlaveErr=2, DecErr=3, Retry=4, Denied=5}`；`burst` 合法值仅 `Incr=0`（`Fixed=1` 也非法）。上述编码为 CppHDL `fields.h` 的本地镜像（见本节首段分层真源口径）。

### 3.2 5 条流（叶子视角方向冻结）

| 逻辑名 | 叶子方向 | TLM Bundle | 字段（`bundles::` 类型） | CppHDL `up` 信号（device 作从端） |
|---|---|---|---|---|
| `rd_req` | **IN** | `MemMappedRdReqBundle` | `addr<32>, opcode<4>, size<3>, len<8>, burst<2>, id<4>` | `rd_req_*` 为 `ch_in` |
| `rd_beat` | **OUT** | `MemMappedRdBeatBundle` | `data<32>, resp<3>, corrupt<ch_bool>, id<4>, last<ch_bool>` | `rd_beat_*` 为 `ch_out` |
| `wr_addr` | **IN** | `MemMappedWrAddrBundle` | 同 `RdReq` 字段（独立 struct） | `wr_addr_*` 为 `ch_in` |
| `wr_beat` | **IN** | `MemMappedWrBeatBundle` | `data<32>, wstrb<4>, last<ch_bool>` | `wr_beat_*` 为 `ch_in` |
| `wr_resp` | **OUT** | `MemMappedWrRespBundle` | `resp<3>, corrupt<ch_bool>, id<4>` | `wr_resp_*` 为 `ch_out` |

> ⚠️ 方向以 `ChMemMappedRamSlave::up` 的 `__io`（`MemMappedMasterPorts`）为准——它是**设备侧**视图，不得按类名字面推断 master/slave 方向。`MemMappedRdReqBundle` 与 `MemMappedWrAddrBundle` 是**两个不同 struct**（`static_assert(!std::is_same_v<...>)`）；`ch_uint<W>` 不自动截断、`ch_bool` 为 explicit 构造。

### 3.3 单写者信号槽与握手公理

**零额外弹性级**：槽只是叶子边界上的信号视图，**不是**内部缓冲队列。每个字段只有一个写者：

| 流 | 环境/夹具写 | 叶子/Backend 写 |
|---|---|---|
| `rd_req` | `valid` + 全部 payload | `ready` |
| `wr_addr` | `valid` + 全部 payload | `ready` |
| `wr_beat` | `valid` + `data/wstrb/last` | `ready` |
| `rd_beat` | `ready`（下游接收能力） | `valid` + 全部 payload |
| `wr_resp` | `ready`（下游接收能力） | `valid` + 全部 payload |

- `fire = valid && ready`；上游 `valid` 不依赖 `ready`（避免组合环）；`valid && !ready` 期间生产者保持 `valid/payload` 不变；槽满/背压表现为 `ready=0`，不丢、不重、不覆写。
- **Backend `tick()` 内不清环境拥有的字段；环境不改叶子拥有的字段**（测试可逐拍断言）。
- 叶子 `ready` 是**状态机的组合输出**，不是「槽空即 1」：`Idle` 拍 `rd_req_ready=1`、`wr_addr_ready = !rd_req_valid`、`wr_beat_ready=0`；非 `Idle` 拍两请求 `ready=0`、`wr_beat_ready` 仅在 `WrBeat`/`WrErrDrain` 为 1。
- **拍边界 = 沿前当前拍 k**：`MemMappedRamLeaf::tick()` 顺序 ① 由 L2 槽驱 CppHDL 输入（IN `valid/payload`、`rst_n=1`、`direct_*=0`、OUT `ready` 取自 L2 `ready`）→ ② `eval_combinational()` → ③ 读回全部 5 流生成不可变快照 **`last_beat`**（每流 `valid,ready,payload` + `fire[5]`），并把叶子拥有的 `in.ready`/`out.valid`/`out.payload` 写回 L2 视图供观察 → ④ `simulator_.tick()` **恰好 1 次**（Behavioral 用同一 `comb` 结果做 `advance_edge`）→ ⑤ **不清槽**。`last_beat()` 在下次 `tick()` 前保持。
- 夹具 `step()`：写环境拥有字段（维持未 `fire` 的 IN `valid/payload`，更新本拍 OUT `ready`）→ `leaf.tick()` → 从 `leaf.last_beat()` 读取拍 k `fire` 与快照更新 scoreboard、清已 `fire` 输入的 `valid`（**禁止**用 post-tick 采样的信号自行算 `fire`）。

## 4. L1/L2/L3 类契约

### 4.1 L1 `StreamBundleLeafBase : public ChStreamModuleBase`

- 构造签名 `(const std::string& name, EventQueue* eq)`。
- `void set_stream_adapter(cpptlm::StreamAdapterBase* a) override`（**必须限定 `cpptlm::`**；`nullptr` 接受，非空抛 `std::runtime_error`，防 Step 7a 注入假端口）。
- `num_ports()` / `active_port_count()` 不覆写（保持基类默认 `1`）。
- 提供通用复位编排与工具函数；**不持有 backend、不声明端口**。

### 4.2 L2 `MemMappedSlaveLeafBase : public StreamBundleLeafBase`

- 声明 5 个强类型流槽成员 + `static constexpr StreamSpec kStreamSpecs[5]`（`{name, LeafDirection::In/Out, bundle traits}`）；5 名唯一且恰为 `rd_req/rd_beat/wr_addr/wr_beat/wr_resp`。
- 强类型访问器返回流槽/Payload 引用；成员函数指针类型可由 `static_assert` 验证（类型错配不可调用）。
- 固定契约：合计**单 outstanding**、**读优先**（`Idle` 同拍 `rd_req_valid && wr_addr_valid` 仅收读，含 `rd_req` 非法时）、`len==0` 是唯一合法长度（其他长度走错误路径）。
- 不注册 `ChStreamAdapterFactory`、不继承 `StreamAdapterBase`、不 mirror 端口；流标签不占 `req_in`/`resp_out`/`req_out`/`resp_in`/`rsp_out`。
- 提供 `last_beat()` 只读访问；定义 `LastBeat` 快照结构（每流 `{valid, ready, payload}` + `fire[5]`）。

### 4.3 L3 `MemMappedRamLeaf : public MemMappedSlaveLeafBase`

- 持有 `std::unique_ptr<MemMappedBackend> backend_`；默认 `BehavioralBackend` 在**构造期**创建并生效。
- `get_module_type()` = `"MemMappedRamLeaf"`；`tick()` 调 `backend_->step(*this)` 一次并递增 `business_ticks_`（仅业务拍，不把构造/复位内部 tick 算入）；`do_reset()` 走 L1 复位编排（清流槽/暂存 → backend reset → 基类复位语义，RAM 保留）。
- `on_config_loaded()` 见 §5；不暴露 `direct_we`/`wr_obs_*`（`direct_we` 恒 0）。

## 5. `params.backend` 参数与生命周期契约

**键名**：仅 `"backend"`；**取值**：`"behavioral"`（默认）| `"cpphdl"`。

`on_config_loaded()` 固定顺序（失败一律抛 `cpptlm::ParamValidationError`，手写错误的 reason 文本必须含键名；`what()` 只返回 reason）：
1. 若 `!get_config().is_object()`（含 JSON `null`/数组/标量）⇒ 抛。
2. `load_param<std::string>("backend", key, std::string("behavioral"))` 读入局部变量（类型不符由 `load_param` 抛）。
3. 枚举白名单：不在 `{behavioral, cpphdl}` ⇒ 抛。
4. 显式拒绝 9 个保留键（键存在即抛）：`window_base`、`window_size`、`words`、`addr_width`、`id_width`、`data_width`、`strb_width`、`type`、`mem_type`。
5. 未知键白名单：遍历 `get_config()` 键，凡不在 `{"backend"}` ⇒ 抛（不依赖 `enforce_param_contract`；未准入类型该函数直接 return）。
6. 工厂存在性：查 `has_backend(kind)`（`"behavioral"` 恒真；`"cpphdl"` 仅 ON 构建存在）；缺失 ⇒ 抛。
7. 目标 kind 与当前 kind 相同 ⇒ **直接返回**（不重建、保 RAM，即使已 `business_ticks_>0`）。
8. 目标 kind 不同且 `business_ticks_ > 0` ⇒ 抛（原状态不变）。
9. 不同 kind 且未 tick：先构造临时 `unique_ptr` 成功后再替换成员（强异常安全）。

**测试注意**：`load_param` 依赖 `param_ctx_.cfg_`，须经 `set_config(json)` 触发（不能对新对象裸调 `on_config_loaded()`）；幂等性测试**调两次 `set_config`** 且在**非零 RAM** 上验证 backend 指针不变与 RAM 保留。

**`MemMappedBackend` 接口**（无 `BackendConfig`，常量直接从 §3.1 单一真源读取）：

```cpp
class MemMappedBackend {
public:
    virtual ~MemMappedBackend() = default;
    virtual const char* kind() const = 0;                     // "behavioral" | "cpphdl"
    virtual void reset() = 0;                                 // 清 FSM/暂存；保 RAM 内容
    virtual void step(MemMappedSlaveLeafBase& leaf) = 0;      // 推进 1 拍（写 last_beat + L2 叶子字段）
};
bool has_backend(const char* kind);                           // 运行期查询（测试 TU 不 include CppHDL）
std::unique_ptr<MemMappedBackend> create_mem_mapped_backend(const std::string& kind);
```

## 6. BehavioralBackend 细粒度语义（两段式，与 CppHDL 逐拍等价）

状态机：`Idle / Rd / RdErr / WrBeat / WrResp / WrErrDrain / WrErrResp`（与 CppHDL 同名同义）；RAM = 4 字节 bank × `kWords`（小端，**构造零初始化**）。

**两段式（强制）**：
- `auto out = comb(state, regs, ram, l2_inputs)`：只由**拍前状态**算 5 流 `ready/valid/payload`、合法性、`fire`（输出记录进 `last_beat`）；正常业务拍 `rst_n` 恒 1（复位走同步 `reset()`）。
- `advance_edge(out, l2_inputs)`：只做沿更新（`next_state`、锁存器、按 `wr_commit` 写 RAM）。不得在 `comb` 中改状态或提前拉高下一状态才有的输出。

**状态方程（`comb` 摘要）**：
- `active_idle = (state == Idle)`；`rd_req_ready = active_idle`；`wr_addr_ready = active_idle && !rd_req_valid`；`wr_beat_ready = (state==WrBeat || state==WrErrDrain)`；`rd_req_fire`/`wr_addr_fire`/`wr_beat_fire`/`rd_beat_fire`/`wr_resp_fire` 均按 `valid && ready`。
- `rd_beat_valid = (state==Rd || state==RdErr)`；`Rd`：`resp=Okay, corrupt=0, data=该字 4 字节小端拼装, id=rd_id_r, last=1`；`RdErr`：`resp=SlaveErr, corrupt=0, data=0, id=rd_id_r, last=(rd_err_rem==0)`。
- `wr_resp_valid = (state==WrResp || state==WrErrResp)`；`resp=Okay/SlaveErr`、`corrupt=0`、`id=wr_id_r`。
- 任意拍 `!(rd_beat_valid && wr_resp_valid)`；`Idle` 拍两请求可被接受而 `wr_beat_ready=0`（同拍 `wr_addr` + 首拍 `wr_beat` 不同拍收数据拍，上游保持到下一拍）。

**合法性（先显式截断再判）**：
- 截断：`addr & 0xFFFFFFFFULL`（等价 `addr & ((uint64_t{1} << kAddrWidth) - 1)`）、`id & 0xF`、`len & 0xFF`、`size & 0x7`、`opcode & 0xF`、`burst & 0x3`、`wstrb & 0xF`、`data` 取 4 字节（每字节 `&0xFF`）。
- `rd_legal = in_window && aligned4 && opcode==Get && size==2 && len==0 && burst==Incr`（窗口：`(addr & ~(kWindowSize-1)) == (kWindowBase & mask)`；`aligned4 = (addr & 0x3)==0`）。
- `wr_legal = in_window && aligned4 && opcode∈{PutFull,PutPartial} && size==2 && len==0 && burst==Incr`。
- 写路径：`PutFull`/`PutPartial` 都按 `wstrb` 逐 lane 写（bit i 使能 bank i = 第 i 字节；`wstrb=0` 不写仍回 `Okay`）；`WrBeat` 拍 `fire && last` ⇒ 提交 RAM 并转 `WrResp`；`fire && !last` ⇒ **不提交**（该拍丢弃）并转 `WrErrDrain`；`WrErrDrain` 只按 `wr_beat.last` 结束（与 `len` 无关），**全程不写 RAM**，结束转 `WrErrResp`；`WrResp`/`WrErrResp` 在 `wr_resp_fire` 后回 `Idle`；`id` 回显接受 `wr_addr` 时的截断 id。
- 读路径：合法读接受到 `Rd`（下一拍输出 1 拍 `Okay,last=1`）；接受**任意非法读**（窗口/对齐/opcode/size/len/burst 任一不合法，**含 `len==0`**）到 `RdErr`，输出截断后 **`len+1` 拍** `SlaveErr`（`len=0` ⇒ 1 拍、`len=255` ⇒ 256 拍，仅末拍 `last=1`），每拍 `rd_beat_fire` 递减 `rd_err_rem`，`rd_beat_ready=0` 时拍数不前进、不重拍；`id` 回显接受时截断 id。
- `WrBeat`/`WrErrDrain` 的 `wr_beat_ready=1`；`WrResp`/`WrErrResp` 期间 `wr_resp_valid=1` 且保持到 `ready=1`。

**复位/生命周期**：`reset()` 清 FSM→`Idle`、全部锁存/`rd_err_rem`/出向 `valid`/暂存；**RAM 字节数组保留**；构造时 RAM 全 0；同 kind `set_config` 不清 RAM。首刀 `direct_we` 恒 0、`wr_obs_*` 不暴露。`valid=0` 时的输出 payload 为 don't-care（差分比对只比 `valid==1` 的 payload）。

## 7. CppHdlBackend 周期相位、复位与对象生命周期

**时序**：`1 次叶子 tick() == 1 个总线拍 == 1 次 simulator tick`。

每拍固定 6 步（与 §3.3 拍边界一致）：
1. **驱输入**：从 L2 槽驱 CppHDL 输入：IN 流 `valid` + payload（`set_input_value`）、`rst_n=1`、`direct_we=0`/`direct_addr=0`/`direct_data=0`、OUT 流 `rd_beat_ready`/`wr_resp_ready`（取自 L2 的 `ready`）。
2. `simulator_.eval_combinational()`。
3. 用 `simulator_.get_port_value(...)` 读回全部 5 流 `valid/ready/payload`，形成不可变 `last_beat` 快照并计算 `fire[5]`；把叶子拥有的 `in.ready`/`out.valid`/`out.payload` 写回 L2 视图。
4. `simulator_.tick()` **恰好 1 次**（内部含时钟沿与收尾 `eval`）。
5. 不做清槽（环境字段由夹具在读取 `last_beat` 后维护）。
6. 所有输入驱动只用 `set_input_value(ch_in<...>, uint64_t)`、读取只用 `get_port_value`；**禁止一切 `set_value`、禁止 `simulator_.reset()`**（`ch_uint/ch_bool` 重载的 `set_value` 无方向 `static_assert`，`reset()` 会清零 `rst_n` 等全部节点）。

**复位（`reset()`，固定拍数）**：
- 流槽与暂存由叶子 L1/ L2 清；Runtime 侧：`rst_n=0`、`direct_we=0`、全部 IN `valid=0`、OUT `ready=0`；`simulator_.tick()` **恰好 1 次** → `rst_n=1`；`simulator_.tick()` **恰好 1 次** → `eval_combinational()`。
- RAM 数据跨复位保留（CppHDL 硬件不清 bank；与 Behavioral 一致）；复位前未完成事务不得产生新响应。
- 构造末尾执行一次同一 1+1 拍复位序列，再开放首拍。

**对象生命周期与 `ctx_curr_`**：
- `Impl` 成员顺序：`ch::ch_device<RamT> device_;` 在前，`std::unique_ptr<ch::Simulator> simulator_;` 在后；`~Impl()` 函数体在 `{ ch::core::ctx_swap g(device_.context()); simulator_.reset(); }` 内销毁 simulator（此时 `device_` 仍存活）后由成员逆序析构 `device_`。构造 simulator 同样包在 `ch::core::ctx_swap(device_.context())` 作用域内。⇒ 无论多少实例以何顺序析构，`ctx_curr_` 不长期被占用，非 LIFO 析构不留悬垂。
- 构造后 `simulator_->set_jit_enabled(false)`（说明：构造函数内部已尝试一次 JIT 并因 `mem_read_port` 跳过；禁用只保证后续拍走解释器，不声称避免构造期尝试）。
- `CppHdlBackend` 类定义整体在 `mem_mapped_ram_leaf_cpphdl.cc`；公共头 `mem_mapped_backend.hh` 仅含非模板接口与工厂声明。桥接 `.cc` 用 `static_assert` 对齐 CppHDL canonical 常量。

**方向映射表**：

| 流 | L2 方向 | CppHDL `up` 信号 | 每拍动作 |
|---|---|---|---|
| `rd_req` | IN | `rd_req_valid` + payload → `set_input_value`；`rd_req_ready` ← `get_port_value` | 驱 IN，采样 ready |
| `rd_beat` | OUT | `rd_beat_valid/payload` ← `get_port_value`；`rd_beat_ready` → `set_input_value` | 采样 OUT，驱 ready |
| `wr_addr` | IN | `wr_addr_*` 同 rd_req | 驱 IN，采样 ready |
| `wr_beat` | IN | `wr_beat_*` 同 rd_req | 驱 IN，采样 ready |
| `wr_resp` | OUT | `wr_resp_*` 同 rd_beat | 采样 OUT，驱 ready |

（`rst_n` 在 device 根端口；`direct_we/addr/data` 驱 0。）

## 8. 首刀夹具与测试契约

- **夹具**：纯 C++ 测试驱动（不是生产 `ChStreamModuleBase`，不注册工厂），持有 5 个对应流槽的环境侧信号；`attach(MemMappedRamLeaf*)` 绑定，未 `attach`（`leaf_==nullptr`）调 `step()` 抛 `std::logic_error`。`step()` 固定顺序：写环境拥有字段（维持未 `fire` 的 IN `valid/payload`，更新本拍 OUT `ready`）→ `leaf.tick()` → 读 `leaf.last_beat()` 更新 scoreboard、清已 `fire` 输入的 `valid`。不依赖 `EventQueue`/`stable_id`。
- **差分比对对象**：拍前 `last_beat` 快照：逐拍比 5 流 `valid/ready`；`valid==1` 时比全部 payload 字段；额外断言 `valid && !ready` 拍间 `valid` 保持且 payload 逐字段不变（`valid=0` 的 payload 不比）。
- **RAM 等价（黑盒）**：每个定向/随机分段结束时，先把激励排空到双方 FSM 均 `Idle` 且全 `valid=0`，再用合法 `rd_req` 扫读全部 256 字比对读回数据（至少覆盖写过/边界字）；复位后、非法写/bad last 排空后、部分 `wstrb` 后也回读。可选：CppHdlBackend 内部只读采样根端口 `wr_obs_valid/addr/data` 与 Behavioral `wr_commit` 拍脉冲对拍（**不暴露**公开 API、绝不 `set_value`）。**严禁** `#define private public` 或改 CppHDL 读内部 RAM。
- **激励发生器**：每个实例每拍固定消耗同样次数 PRNG；按该实例 `last_beat.fire` 更新输入保持状态；覆盖计数下限 >0：合法读/写 fire、非法 `len=0` 读、非法 `len>0` 读、`bad_addr` 排空、`bad_last` 排空、被背压拍数（`valid && !ready`）、同拍 `rd_req`+`wr_addr` 优先级、截断请求、各非 `Idle` 状态复位次数。
- **对拍器负控**：测试侧人为翻转一拍 `last_beat` 比较副本的某字段或错算一拍 `RdErr` 拍数，断言比较器必报不一致（证明非恒真）。
- **OFF/ON 分支**：测试 TU 不 include CppHDL 头，用 `has_backend("cpphdl")` 判构建：OFF 下 behavioral 套件全绿且 `set_config({"backend","cpphdl"})` 抛、`instantiateAll` 返回 false；ON 下 `"cpphdl"` 可用并跑全差分。
- **参数/装配用例**：`set_config` 各负例（9 个保留键、未知键、非字符串/`null`/数字/布尔/数组/对象 backend、非 object `params` 含 `null`）；非零 RAM 上两次 `set_config` 幂等（后端指针不变 + RAM 保留）；tick 后同 kind 幂等、异 kind 抛且旧实例可继续跑；测试 TU 内 `ModuleFactory::registerObject<MemMappedRamLeaf>` + RAII `unregisterObject` guard + 栈顺序 `EventQueue eq` → `ModuleFactory mf(&eq)` + `connections: []`（不注册 adapter、不调 `startAllTicks()`）；外部二进制 `build/bin/cpptlm_sim --list-types` 不含 `MemMappedRamLeaf`；顶层 JSON 装配后 `!leaf->hasPortManager()`。

## 9. 壳阶段待裁决问题清单（非规范性，不构成本 change 验收条款）

1. **壳形态**：`ADR-X.25` D25-1 的 `TlmUnit` 子类 C++ 直接组合成员叶子，还是专用 MemMapped 壳 + `internal_factory` JSON 装配？
2. **若走 adapter 路线**：stream-set adapter 如何绑定（首刀 `set_stream_adapter` 拒非空，不得默认复用；须明确新接口或修改守卫），以及与 `ADR-X.22` D6/main spec `tlm-unit-assembly-surface/spec.md:142`、`V22-18`（B-3）的协调或修订。
3. **Packet 面映射**：5 流 3 入 2 出与多拍背压如何映射到 `TlmUnit` Packet 面（`ADR-X.25` D25-6：v1 外部 Packet 面无背压/队列/retry），`TxnBlock.handle ↔ id` 身份映射、多拍 `RdBeat` 拼装、错误码 ↔ response status、`latency != 0` 拒绝规则。

### 9.1 协议族扩展缝候选边界（非规范性，移交 follow-up；不构成本 change 验收条款）

> **决策真源 = `docs/adr/ADR-X.26-stream-bundle-leaf-layer.md` 的选项 J 与 D26-8**（本节仅展开 D26-8(b)/(d)，**不新增能力**）。本节**不占用** `V26-*` 编号、不映射为首刀实现 AC。
> **背景**：2026-12-29 对「L2 流槽模板化」的正式评估（底稿见 `.rddf/reviews/ADR-X.26-l2-templating-option.md`），结论 = **首刀维持非模板**，边界移交 follow-up improvement `cpptlm-tlm-unit-stream-bundle-leaf-generalization`。
> **2026-12-30 承接**：D26-8(d) 已由 `docs/adr/ADR-X.27-business-interface-bundle-and-cpphdl-bridge.md` 承接（D27-1~D27-5；本期结论与实施白名单以 ADR-X.27 为准）；本节保留为历史候选边界，不重写 `EXT-AC-*` 原文。

**已裁边界**（= D26-8(b)）：

| 类别 | 内容 |
|---|---|
| *候选共享①*（槽值与快照记录） | 每流槽值与拍前快照 `{valid, ready, payload}`、`fire`（`valid && ready`）谓词、`valid && !ready` 期间稳定性检查。⚠ **`last_beat` 是拍 k 快照，结构恒为 `{valid, ready, payload}`，与 payload 是否含 `last` 字段无关** |
| *候选共享②*（CppHDL flat-leaf 桥接帮助件） | ≤64-bit 校验的 `set_input_value`/`get_port_value` 包装、`ctx_swap` 保护的 simulator 构造/析构生命周期、1+1 复位与「驱输入 → `eval_combinational` → 拍前采样 → 1 tick → 不清槽」相位骨架 |
| *不由槽层解决* | per-field 叶子映射与端口前缀（`up_`/`down_`）；协议 FSM 与 Behavioral 语义；族级 `params` 白名单/保留键集；**多接口聚合模型**（DCache `up+down`、Fabric `M+S` 的**接口组组合**）；非流 sideband 与**无根级 `rst_n`** 的组件（`ChStreamMux` 的 `select`）；>64-bit CppHDL 端口的 multi-word 桥接（TLM 侧宽 `ch_uint<W>` 不截断，截断在桥接 I/O 入口） |

**follow-up 的验收判据候选**（`EXT-AC-*`，**非** `V26-*`；仅在 follow-up 决定抽公共槽模板/桥接帮助层时适用）：

- `EXT-AC-1`（**桥接缝主判据**）：选**一个真实 CppHDL 第二组件**（叶子宽度须 ≤64-bit；若无根级 `rst_n` 须显式特化复位驱动并说明 sideband），跑通「背压保持 ≥2 拍 + 一次真实握手交付 + 复位后无残留」并与参考模型核对。⛔ **禁止用纯 TLM 1 通道 mock 冒充桥接缝证明**。
- `EXT-AC-2`（**槽容器单测**）：若抽公共槽模板，用 **2 通道异构 struct payload（一含 `last` 字段、一不含）+ IN/OUT 混合方向**；必含 `ready=0` 负控（杀 `fire = valid` 变异）、跨通道 `fire` 下标对位、`N=0` 编译期拒绝、逐通道**精确返回类型相等**断言（`std::invoke_result_t` + `std::is_same_v`；⛔ 裸 `std::is_invocable_v` 对 0 参访问器判不出返回类型错配）。
- `EXT-AC-3`（**Backend 面积**）：默认按族非模板接口（约 7 行/族）；若提议公共 `BackendBase<LeafT>`，须给出与非模板基线的**逐行对比**（派生 `step` 覆写行数不得声称减少）+ `kind()`/`reset()` 行为等价测试。
- `EXT-AC-4`（**快照与元数据**）：`last_beat` 对有无 `last` 字段的通道**一致**生成 `{valid,ready,payload}`；`fire` 长度用 `std::extent_v`/`std::tuple_size_v` 断言（⛔ 不用 `sizeof`）；`kStreamSpecs` 第 `i` 项 tag 与该通道访问器返回槽类型 `is_same`（⛔ 不写 `decltype(accessor_i)` 之类不可编译的伪码）；MemMapped 的 `kStreamSpecs[5]`、具名访问器断言与 `V26-3` 原样保留。
- `EXT-AC-5`（**通道描述完整性**）：若采用 variadic 槽列表，通道描述必须含 `Dir`（方向，决定单写者归属）+ `Payload`（异构逐通道类型）；⛔ **单 `PayloadT` 不得作为异构族通用解**。
- `EXT-AC-6`（**未裁决项闭合**）：follow-up 提案须对 D26-8(d) 的 4 项未裁决项**逐项给出结论**；未列出项不得重开。

## 10. 验收判据与测试载体对照

| 判据 | 主测试载体 / 取证方式 |
|---|---|
| V26-1 改动面冻结 | 基线 diff + 未跟踪清单 + 两张白名单核对（脚本取证） |
| V26-2 Bundle/C++17 | 5 个公共头 `-std=c++17 -fsyntax-only` 探针 + `static_assert` + 桥接常量断言 |
| V26-3 5 流契约可机判 | 编译期 `static_assert` + `set_stream_adapter` 抛 + `num_ports()` + `!knows` + `!hasPortManager()` |
| V26-4 参数/装配 fail-loud | 参数单测（9 保留键/未知键/类型/非 object/幂等）+ 测试 TU `ModuleFactory` JSON 集成用例（OFF/ON 分支） |
| V26-5 单写者槽/夹具 | 夹具定向断言（单写者字段/背压稳定/未 attach 抛） |
| V26-6 单 outstanding/读优先 | 同拍并发（含非法 `rd_req`）/在途拒绝/互斥断言 |
| V26-7 合法路径 | 拍号 + 窗口/对齐/字段 + golden `0xAABBCCDD`/`0x11223344`→`0xAA22CC44` |
| V26-8 任意非法读 | 各非法成因 × `len=0`/`>0` + `len=255` 256 拍 + 逐拍背压 |
| V26-9 非法写/bad last | `WrErrDrain` 拍数/终止/不提交、`WrErrResp` id、结束后总线回读零改动 |
| V26-10 截断 | 手推期望表（`2^32`→0、`0x100`→0、`0x101`→1、`0x1F`→`0xF`、`0x10`→Get、`0xA`→2、`4`→Incr、`0x1F`→`0xF`） |
| V26-11 相位/复位/多实例 | 固定 1+1 拍复位 + 6 状态复位矩阵 + 保 RAM + 无旧响应 + 源码静态检查 + 非 LIFO 双实例析构 |
| V26-12 差分/黑盒 RAM/负控 | 拍前 `last_beat` 比对 + 扫读 256 字 + 覆盖计数 + 对拍器负控 + OFF/ON |
| V26-13 构建/零回归/文档闸 | OFF/ON 构建正负例 + 独立测试可执行文件 + ASan/LSan 过滤集 + 5 条文档闸命令 |
| V26-14 推迟清单 | proposal Non-Goals/Out of Scope 核对 + 无 core Step 5/6/7a/7b/7c 条款 |

## 11. Follow-up 承接指针（ADR-X.27 / generalization change，非规范性）

首刀之后的「业务接口 Bundle 抽象 + CppHDL 桥接契约 + 第二真实组件 `ChMemMappedRegBlock` + D2 对齐 + C2 C++23 探针」由 `docs/adr/ADR-X.27-business-interface-bundle-and-cpphdl-bridge.md` 承接（D27-1~D27-5 / V27-1~V27-8），实施载体为 `openspec/changes/archive/2026-12-30-cpptlm-tlm-unit-stream-bundle-leaf-generalization/`（已归档；proposal/design/tasks/baseline-snapshot）。本节原 `EXT-AC-1~6` 保留为历史候选边界，实施口径以 ADR-X.27 与对应 change 为准。

## 12. Follow-up 承接指针（ADR-X.28 / RegBlock spec 单一真源，非规范性）

RegBlock 寄存器描述的**来源形态**（原 ADR-X.27 D27-3 双表手工分置）由 `docs/adr/ADR-X.28-regblock-spec-single-source-generated-table.md` 部分取代（D28-1~D28-6 / V28-1~V28-8）：唯一人工真源 = CppHDL `ch::ch_dev::ChRegSpec`（私有头 `src/tlm_unit/mem_mapped_reg_block_spec_cpphdl.hh`），构建期由独立生成器（`cpptlm_mem_mapped_reg_block_spec_gen`）产出纯 C++ 表 `include/tlm_unit/mem_mapped_reg_block_spec.hh` 并提交入库；OFF 消费提交件（零 CppHDL），ON 注册 `add_test(regblock_spec_freshness)`（`--check` 字节级 fail-closed）。实施载体为 `openspec/changes/archive/2026-12-30-cpptlm-tlm-unit-regblock-spec-single-source/`（已归档；验收报告 `.rddf/reviews/cpptlm-tlm-unit-regblock-spec-single-source-verify.md`）；寄存器语义与 6 项数值不变，ADR-X.27 其余判据仍有效。
