# Design: cpptlm-tlm-unit-stream-bundle-leaf

## 1. 目的、依据与边界

本 change 落地「Stream Bundle 叶子层」的首刀：**协议无关叶子基类（L1）+ MemMapped 族基类（L2）+ 具体叶（L3）+ Backend 组合**，并用 `ChMemMappedRamSlave` 的 CppHDL 周期模型做**逐拍差分**验证。

**依据**（决策与取舍以 ADR 为准，本 design 不重复论证）：

- `docs/adr/ADR-X.26-stream-bundle-leaf-layer.md`（Proposed · v0.4）——决策真源；D26-8 记录了跨协议族扩展的真实边界与 4 项未裁决项。
- `docs/architecture/21-stream-bundle-leaf-design.md`（v0.3）——详细字段/相位/状态方程契约。
- `.rddf/reviews/ADR-X.26-component-library-coverage.md`——CppHDL 组件库覆盖核查（93 类组件逐条判定）。
- `.rddf/improvements/cpptlm-tlm-unit-stream-bundle-leaf.md`——AC-1~AC-9b（14 条）与 Out of Scope。

**边界**（首刀不做，详见 §10）：不接 JSON `connections[]`；不改 core Step 5/6/7a/7b/7c；不注册 `ChStreamAdapterFactory`；不暴露 `direct_we`/`wr_obs_*`；不做宽度/窗口 JSON 参数化；不进生产 `ModuleFactory` 注册表与 `param_admission`；不挂进 `TlmUnit` `internal_factory`/`children_`。

**首刀范围外的架构结论**（不在本 change 实现，仅约束实现形态）：L2 是**非模板 + MemMapped 专属**的；扩展缝只覆盖「槽值/快照记录」与「CppHDL flat-leaf 桥接帮助件」，**不覆盖** per-field 叶子映射、协议 FSM、多接口聚合、>64-bit multi-word 桥接（ADR-X.26 D26-8(b)(d)）。⇒ **本 change 的 L2/L3/Backend 形态不得被写成「将来通用」的形状**，避免把未裁决项固化成既成事实。

---

## 2. 分层与类型形态（AC-2 / AC-3）

```
StreamBundleLeafBase  (L1, 非模板, : ChStreamModuleBase)
  │  · set_stream_adapter(cpptlm::StreamAdapterBase*) override —— nullptr 接受 / 非空抛 std::runtime_error
  │  · do_reset(const ResetConfig&) override —— 通用复位编排（清流槽 / 暂存 → backend reset → 基类语义）
  │  · 不声明端口、不持 backend、不含 "MemMapped" 任何标识符
  ▼
MemMappedSlaveLeafBase (L2, 非模板, 固定一组编译期常量)
  │  · 5 条单写者直通信号槽 + kStreamSpecs[5] + LastBeat 快照 + 类型化访问器
  │  · 不注册 ChStreamAdapterFactory、不继承 StreamAdapterBase、不 mirror 端口
  ▼
MemMappedRamLeaf (L3)
     · 持 std::unique_ptr<MemMappedBackend> backend_（构造期默认 BehavioralBackend 就位）
     · tick() / do_reset() / on_config_loaded() / get_module_type()
```

**L1 通用性可机判**：`include/tlm_unit/stream_bundle_leaf.hh` 不得 `#include` 任何 `mem_mapped_*`，且 `grep -c MemMapped` 必须为 0（AC-2）。

**L2 不可泛化**：5 条流的**名字、方向、payload 类型、位宽常量**全部编译期固定（`kAddrWidth=32 / kIdWidth=4 / kDataWidth=32 / kStrbWidth=4 / kWindowBase=0 / kWindowSize=1024 / kWords=256`）。任何新增协议族 = 新增一套 L2/L3/Backend（ADR-X.26 D26-8(d)①③）。

**构造签名冻结**：`(const std::string&, EventQueue*)`（AC-3）。

---

## 3. Bundle 与 5 流契约（AC-2）

TLM 版 Bundle 落 `include/bundles/mem_mapped_bundles_tlm.hh`，用 `bundles::ch_uint` / `bundles::ch_bool` / `bundles::bundle_base`，**不暴露任何 CppHDL 类型**。

| 流 | 方向 | Bundle（类型） | 字段（位宽） | 叶子端口（叶视角） |
|---|---|---|---|---|
| `rd_req` | IN | `MemMappedRdReqBundle` | `addr<32> opcode<4> size<3> len<8> burst<2> id<4>` | 环境写 `valid`+payload；叶子写 `ready` |
| `rd_beat` | OUT | `MemMappedRdBeatBundle` | `data<32> resp<3> corrupt<bool> id<4> last<bool>` | 叶子写 `valid`+payload；环境写 `ready` |
| `wr_addr` | IN | `MemMappedWrAddrBundle` | 同 `rd_req`（**独立 struct**） | 环境写 `valid`+payload；叶子写 `ready` |
| `wr_beat` | IN | `MemMappedWrBeatBundle` | `data<32> wstrb<4> last<bool>` | 环境写 `valid`+payload；叶子写 `ready` |
| `wr_resp` | OUT | `MemMappedWrRespBundle` | `resp<3> corrupt<bool> id<4>` | 叶子写 `valid`+payload；环境写 `ready` |

- `MemMappedRdReqBundle` 与 `MemMappedWrAddrBundle` **必须是两个不同类型**（`static_assert(!std::is_same_v<...>)`）——字段相同但语义不同，禁止合并。
- 每个 Bundle：`static_assert(std::is_trivially_copyable_v<T> && std::is_standard_layout_v<T>)`；字段类型 `std::is_same` 对 `bundles::ch_uint<W>` / `bundles::ch_bool` 精确断言；`ch_uint<W>::width` 对齐位宽。
- 字段编码常量：`opcode ∈ {Get=0, PutFull=1, PutPartial=2}`；`resp ∈ {Okay=0, ExOkay=1, SlaveErr=2, DecErr=3, Retry=4, Denied=5}`；`burst` 合法值仅 `Incr=0`。
- 5 个公共头必须能以 `-std=c++17 -fsyntax-only -Iinclude -Iinclude/core -Iexternal/json` **独立**编译（AC-2）。

---

## 4. 单写者信号槽与拍边界（AC-5 / AC-6a / AC-7）

**槽 = 叶子边界上的信号视图，不是内部缓冲队列**（零额外弹性级）。

- 每条流是一个「信号槽」：环境写侧字段与叶子写侧字段**互不越权**（AC-5 逐字段断言）。
- 握手公理：`fire = valid && ready`；`valid` 不依赖 `ready`；`valid && !ready` 期间生产者保持 `valid/payload` 不变。
- **拍边界 = 沿前当前拍 k**。`MemMappedRamLeaf::tick()` 内部固定 5 步：
  1. 由 L2 槽驱输入（IN `valid`/payload、`rst_n=1`、`direct_*=0`、OUT `ready` 取自 L2）
  2. 组合求值（Behavioral 用同一 `comb` 结果；CppHDL 走 `eval_combinational()`）
  3. 采样生成不可变快照 **`last_beat`**（每流 `valid/ready/payload` + `fire[5]`），并把叶子拥有的字段写回 L2 供观察
  4. 时序推进**恰好 1 次**（Behavioral 走 `advance_edge`；CppHDL 走 `simulator_.tick()`）
  5. **不清槽**（环境字段由夹具维护）
- `last_beat()` 在下次 `tick()` 前保持不变；`do_reset()` 后为**清零快照**（AC-7）。
- 夹具 `step()` 顺序：写环境字段（维持未 `fire` 的 IN `valid`/payload；更新本拍 OUT `ready`）→ `leaf.tick()` → 读 `leaf.last_beat()` 更新 scoreboard → 清已 `fire` 输入的 `valid`。**禁止**用 post-tick 采样自行推算 `fire`。

**状态方程（Behavioral 与 CppHDL 必须逐拍一致）**：

```
rd_req_ready  = (state == Idle)
wr_addr_ready = (state == Idle) && !rd_req_valid        // 读优先：rd_req 非法时也优先读
wr_beat_ready = (state == WrBeat) || (state == WrErrDrain)
// 非 Idle 拍：两请求 ready 均为 0
rd_beat_valid = (state == Rd) || (state == RdErr)
wr_resp_valid = (state == WrResp) || (state == WrErrResp)
// 任意拍：!(rd_beat_valid && wr_resp_valid)
```

---

## 5. Backend 契约与两实现分工（AC-3 / AC-4）

```cpp
class MemMappedBackend {
public:
    virtual ~MemMappedBackend() = default;
    virtual const char* kind() const = 0;                  // "behavioral" | "cpphdl"
    virtual void reset() = 0;                              // 清 FSM/暂存；保 RAM 内容
    virtual void step(MemMappedSlaveLeafBase& leaf) = 0;   // 推进 1 拍（写 last_beat + L2 叶子字段）
};
bool has_backend(const char* kind);
std::unique_ptr<MemMappedBackend> create_mem_mapped_backend(const std::string& kind);
```

- **接口不含 CppHDL 类型**（公共头 `mem_mapped_backend.hh` 只暴露非模板接口 + 工厂声明）。
- **Backend 直接读写 L2 强类型流槽**并写 `last_beat`；不读 JSON、不碰 `Packet`/`TxnBlock`/`PortManager`。
- 两个实现：
  - `BehavioralBackend`（与 L3 同库，纯 C++）：逐拍参考模型。
  - `CppHdlBackend`（独立 target，C++23，PIMPL）：驱动 `ch::ch_device<ChMemMappedRamSlave<32,4,32,4,256,0,1024>>`。
- 工厂表用**编译期条件 extern 函数引用**（`create_mem_mapped_cpphdl_backend()`）拉入桥接 `.o`；**禁止**依赖静态初始化自注册（STATIC 归档可能死剥离）。

---

## 6. BehavioralBackend 语义（AC-6b / AC-6c / AC-6d / AC-6e）

**两段式（强制）**：
- `comb(state, regs, ram, l2_inputs)`：**只由拍前状态**算出 5 流 `ready/valid/payload`、合法性、`fire`（记入 `last_beat`）。
- `advance_edge(out, l2_inputs)`：**只做沿更新**（`next_state`、锁存器、按 `wr_commit` 写 RAM）。⛔ 不得在 `comb` 中改状态或提前拉高下一状态才有的输出。

**FSM（7 态）**：`Idle / Rd / RdErr / WrBeat / WrResp / WrErrDrain / WrErrResp`。

**RAM**：4 字节 bank × `kWords=256`；**小端**；构造零初始化；`reset()` 与同 kind `set_config` **保留**；跨复位保留。

**合法性（先显式截断再判）**：
- 截断：`addr & 0xFFFFFFFFULL`；`id & 0xF`；`len & 0xFF`；`size & 0x7`；`opcode & 0xF`；`burst & 0x3`；`wstrb & 0xF`；`data` 每字节 `&0xFF`。
- `in_window`：`((addr & ~(kWindowSize-1)) == (kWindowBase & mask))`；`aligned4`：`((addr & 0x3) == 0)`。
- 读合法：`in_window && aligned4 && opcode==Get && size==2 && len==0 && burst==Incr`。
- 写合法：`in_window && aligned4 && opcode∈{PutFull,PutPartial} && size==2 && len==0 && burst==Incr`。

**读路径**：合法读接受 → `Rd`（下一拍输出 1 拍 `Okay,last=1`，`data` = 4 字节小端拼装，`id` 回显接受时截断 id）。
**任意非法读**（窗口/对齐/opcode/size/len/burst 任一不合法，**含 `len==0`**）→ `RdErr`，输出**截断后 `len+1` 拍** `SlaveErr`（`len=0`⇒1 拍；`len=255`⇒256 拍；仅末拍 `last=1`；`data=0`；`corrupt=0`）。每拍 `rd_beat_fire` 才递减 `rd_err_rem`；`rd_beat_ready=0` 时**拍数不前进、不重拍**。

**写路径**：`PutFull`/`PutPartial` **都按 `wstrb` 逐 lane 写**（bit i 使能 bank i 的第 i 字节；`wstrb=0` 不写但仍回 `Okay`）。`WrBeat` 拍 `fire && last` ⇒ 提交 RAM 并转 `WrResp`；`fire && !last` ⇒ **不提交**（该拍丢弃）并转 `WrErrDrain`；`WrErrDrain` **只按 `wr_beat.last` 结束**（与 `len` 无关），**全程不写 RAM**，结束转 `WrErrResp`；`WrResp`/`WrErrResp` 在 `wr_resp_fire` 后回 `Idle`；`id` 回显接受 `wr_addr` 时的截断 id。

---

## 7. CppHdlBackend 相位 / 复位 / 生命周期 / API 禁令（AC-7 / AC-8）

**每拍固定 6 项动作**（与 §4 拍边界一致）：
① 驱输入（`set_input_value`；`rst_n=1`；`direct_we/direct_addr/direct_data=0`；OUT `ready` 取自 L2）→ ② `eval_combinational()` → ③ `get_port_value` 采样 5 流生成 `last_beat` 并写回 L2 叶子字段 → ④ `simulator_.tick()` **恰好 1 次** → ⑤ **不清槽** → ⑥ **API 禁令**。

**API 禁令**（源码静态可查，AC-7）：
- 输入**只**用 `set_input_value(ch_in<...>, uint64_t)`；读取**只**用 `get_port_value`。
- ⛔ **禁止一切 `set_value`**（`ch_out` 写值编译期断言失败）。
- ⛔ **禁止 CppHDL `Simulator::reset()`**（判据 = 源码无 `simulator_->reset(`）；`std::unique_ptr<Simulator>::reset()` 释放**只**允许出现在 `~Impl()` 的 `ctx_swap` 作用域内。

**复位（固定拍数）**：`rst_n=0` 恰好 1 tick → `rst_n=1` 恰好 1 tick → `eval_combinational()`；**构造末尾执行一次同一序列**。复位清流槽/暂存，**RAM 数据跨复位保留**（与 Behavioral 一致）；复位前未完成事务不得产生新响应。

**对象生命周期**：`Impl` 成员顺序 `ch::ch_device<RamT> device_` 在前、`std::unique_ptr<ch::Simulator> simulator_` 在后；`~Impl()` 函数体在 `{ ch::core::ctx_swap g(device_.context()); simulator_.reset(); }` 内销毁 simulator（此时 `device_` 仍存活），随后成员逆序析构 `device_`。构造 simulator 同样包在 `ctx_swap(device_.context())` 作用域内 ⇒ 非 LIFO 多实例析构不留悬垂 `ctx_curr_`。构造后 `simulator_->set_jit_enabled(false)`（仅保证后续拍走解释器；构造期已尝试过一次 JIT 并因 `mem_read_port` 跳过）。

**桥接常量对齐**：桥接 `.cc` 用 `static_assert` 对齐 CppHDL canonical 常量（`kOpcodeWidth/kRespWidth/kBurstWidth/kSizeWidth/kLenWidth/kOpGet/kOpPutFull/kOpPutPartial/kRespOkay/kRespSlaveErr/kBurstIncr`）。

---

## 8. `params.backend` 契约（AC-4）

**键名**仅 `"backend"`；**取值** `"behavioral"`（默认）| `"cpphdl"`。

`on_config_loaded()` **固定 9 步顺序**（失败一律抛 `cpptlm::ParamValidationError`，`what()` 只返回 reason，reason 文本**必须含键名**）：

1. `!get_config().is_object()` ⇒ 抛（含 `null`/数组/标量）。
2. `load_param<std::string>("backend", key, std::string("behavioral"))` 读入局部变量（类型不符由 `load_param` 抛）。
3. 枚举白名单 ∉ {`behavioral`,`cpphdl`} ⇒ 抛。
4. **显式拒绝 9 个保留键**（键存在即抛）：`window_base / window_size / words / addr_width / id_width / data_width / strb_width / type / mem_type`。
5. 未知键白名单：遍历 `get_config()` 键，凡不在 `{"backend"}` ⇒ 抛（**不依赖** `enforce_param_contract`——未准入类型该函数直接 return）。
6. 工厂存在性：`has_backend(kind)`；`"behavioral"` 恒真；`"cpphdl"` 仅 ON 构建存在 ⇒ 缺失即抛。
7. 目标 kind == 当前 kind ⇒ **直接返回**（不重建、**保 RAM**，即使已 `business_ticks_>0`）。
8. 目标 kind != 当前 kind 且 `business_ticks_ > 0` ⇒ 抛（**原状态不变**，旧实例可继续跑）。
9. 目标 kind != 当前 kind 且未 tick ⇒ **先构造临时 `unique_ptr` 成功后再替换成员**（强异常安全）。

**计数语义**：`business_ticks_` 仅 `MemMappedRamLeaf::tick()` 递增；**`do_reset()` 不清零**（⇒ 复位后异 kind 仍抛、同 kind 仍幂等）。

**幂等性测试须用非零 RAM**（两次 `set_config` ⇒ backend 指针不变 + RAM 保留）。

**未准入路径**：`params` 键存在 ⇒ `ModuleFactory` 调 `set_config` ⇒ `on_config_loaded`（**与 `param_admission` 无关**）；无 `params` 键 ⇒ 不调用（成功来自**构造期默认 behavioral**）。二者都必须被断言。

---

## 9. 构建与 target 布局（AC-9a）

- 根 `CMakeLists.txt`：`option(CPPTLM_WITH_MEM_MAPPED_CPPHDL_BRIDGE "Build CppHDL MemMapped bridge" OFF)` + `CPPHDL_ROOT`（默认 `${CMAKE_CURRENT_SOURCE_DIR}/external/CppHDL`）。**OFF 完全跳过** CppHDL/LLVM 检查。
- ON 时校验 `${CPPHDL_ROOT}/include/ch.hpp`、`${CPPHDL_ROOT}/include/ch-dev/ch_mem_mapped_ram_slave.h`、`${CPPHDL_ROOT}/build/libcpphdl.a`、`${CPPHDL_ROOT}/build/CMakeCache.txt` 存在，缺失 `FATAL_ERROR`。
- 从 `CMakeCache.txt` 解析 `LLVM_DIR`/`CH_JIT_ENABLE`/`CMAKE_CXX_COMPILER`；`find_package(LLVM CONFIG REQUIRED PATHS "${LLVM_DIR}" NO_DEFAULT_PATH)` ⇒ 取 `LLVM_INCLUDE_DIRS`/`LLVM_LIBRARY_DIRS`/`LLVM_VERSION_MAJOR`；⛔ **禁止硬编码 `LLVM-22`**；链接 `LLVM`/`LLVM-${LLVM_VERSION_MAJOR}` + `target_link_directories`；核对 CppHDL 与 CppTLM 编译器路径一致，不一致报明确诊断。
- 宏对齐（PRIVATE）：`CH_LOG_VERBOSE=0`；**当且仅当** `CH_JIT_ENABLE=ON` 时 `CH_JIT_ENABLED=1`。
- 两个新 target：
  - `cpptlm_stream_bundle_leaf`（STATIC，**C++17**，`PUBLIC` 链 `cpptlm_core`，**不进 `cpptlm_core`**）
  - `cpptlm_mem_mapped_cpphdl_bridge`（STATIC，**C++23**，仅 ON；CppHDL/LLVM 全部 `PRIVATE`；`libcpphdl.a` 在匹配版本 LLVM 库**之前**）
- 测试独立可执行文件 `cpptlm_stream_bundle_tests`：`test/CMakeLists.txt` 在 `add_executable(cpptlm_tests ...)` **之前** `list(REMOVE_ITEM TEST_SOURCES ...)` 移出本测试（否则被 `file(GLOB "test_*.cc")` 收进主二进制且主 target 不链叶子库），显式源 + `catch_amalgamated.cpp`；链 `cpptlm_core` + `cpptlm_stream_bundle_leaf`（ON 时在其后链桥接库）；`add_test(NAME stream_bundle_mem_mapped COMMAND cpptlm_stream_bundle_tests "[stream_bundle][mem_mapped]" -r compact)`。
- ⛔ 不修改 `BUILD_RTL` / `src/rtl/CMakeLists.txt` / `test/rtl/CMakeLists.txt`。

---

## 10. 夹具与测试面（AC-5 / AC-8）

- **夹具是纯 C++ 测试驱动**（不是生产 `ChStreamModuleBase`，不注册工厂）：持 5 条流的环境侧信号；`attach(MemMappedRamLeaf*)` 绑定；未 attach（`leaf_==nullptr`）调 `step()` 抛 `std::logic_error`；步进**不依赖** `EventQueue`/`stable_id`。
- **差分比对对象 = 拍前 `last_beat` 快照**：逐拍比 5 流 `valid/ready`；`valid==1` 时比全部 payload 字段；额外断言 `valid && !ready` 拍间 `valid` 保持且 payload 逐字段不变（`valid=0` 的 payload 不比）。
- **RAM 等价（黑盒）**：每段激励**排空**到双方 FSM 均 `Idle` 且全 `valid=0` 后，用合法 `rd_req` **扫读全部 256 字**比对（复位后 / 非法写 / bad last 排空后 / 部分 `wstrb` 后都回读）。⛔ 严禁 `#define private public` 或改 CppHDL 读内部 RAM；⛔ 首刀**不采样/不暴露** `wr_obs_*` 与 `direct_we`。
- **激励发生器**：每实例每拍消耗**同样次数** PRNG（固定种子表 `{1,2,3}`，每 seed 每段最大 2000 拍）；按各自 `last_beat.fire` 维护输入保持。
- **覆盖计数下限**（每类 ≥2）：合法读/写 fire、非法 `len=0` 读、非法 `len>0` 读、`bad_addr` 排空、`bad_last` 排空、被背压拍、同拍 `rd_req`+`wr_addr` 优先、截断请求、非 `Idle` 复位。
- **对拍器负控**：人为翻转一拍 `last_beat` 副本的某字段或错算一拍 `RdErr` 拍数 ⇒ 比较器**必报不一致**（证明非恒真）。

---

## 11. 冻结面、推迟项与已知边界

**冻结（builder 零 diff）**：`include/{core,framework,tlm_legacy}/**`、`src/{core,framework,tlm}/**`；全路径冻结头 `include/abi/cpptlm_emulator.h`、`include/bundles/pcie_bundles_tlm.hh`、`include/tlm_legacy/gpu/pcie_endpoint_tlm.h`、`include/tlm_legacy/gpu/pcie_display_device.hh`、`include/bundles/cpphdl_types.hh`、`include/bundles/bundle_serialization.hh`、`include/modules_cluster.hh`、`include/chstream_register.hh`；`src/rtl/CMakeLists.txt`、`test/rtl/CMakeLists.txt`。允许新增仅 8 个精确路径，允许修改仅 `CMakeLists.txt`/`src/CMakeLists.txt`/`test/CMakeLists.txt`/`AGENTS.md`（STRUCTURE 树 + 子目录索引两处）/`include/AGENTS.md`（新文件表）、`include/utils/var_resolver.hh`（仅 `VarResolver::resolveAll` object 分支初始化为 `nlohmann::json::object()` 的 1 行）。

**白名单扩项（2026-12-29，用户选 A）**：AC-4 要求 JSON `params:{}` 成功且 `params:null` 抛；但 `VarResolver::resolveAll` 的 object 分支 `nlohmann::json result;` 对空 object 返回 `null` ⇒ 两条路径不可区分。修复 = `include/utils/var_resolver.hh` 1 行（与数组分支 `json::array()` 对称）；`params:null` 语义不变（仍为 `null` → `on_config_loaded` 第一步抛 `ParamValidationError`）。受控治理同步：`docs/adr/ADR-X.26-*` 追加 `## Status Update`（不改 V26-1~15 原文行）、improvement/proposal AC-1 同步白名单、`baseline-snapshot.md` 追加修订附录（原 P0 sha256 不覆盖）。

**推迟（写进 change Non-Goals）**：MemMapped 专用壳与外部 Packet E2E；JSON `connections[]` 命名流接线；core Step 5/6/7a/7b/7c 改造；stream-set adapter；`TxnBlock.handle ↔ id` 映射与多拍拼装；多 outstanding；exposed 流端口；`direct_we`/`wr_obs_*` 公开面；宽度/窗口 JSON 参数化；通用 N 流框架；8 个参考 Packet 模块提升；生产 `ModuleFactory` 注册表与 `param_admission` 准入；挂进 `TlmUnit` `internal_factory`/`children_`。

**已知边界（不在本 change 修，已登记）**：
- **O-1 `wr_obs_*` 观测盲区**：CppHDL 设备有 `wr_obs_valid/addr/data` 三个输出，首刀**不读不比对** ⇒ 「写提交时刻」的分歧在黑盒回读之外不可见。缓解：非法写/bad last 后强制整窗回读。
- **O-2 >64-bit 桥接不覆盖**：CppHDL 全库当前无 >64 位叶子端口（`Axi4Slave` 显式 `static_assert(DATA_WIDTH<=64)`），但 `AW/DW/ID_W` 是模板参数且无 ≤64 封顶 ⇒ 未来 DW>64 实例会**静默截断**。本 change 不覆盖。
- **O-3 多接口聚合未覆盖**：`up+down`（DCache）、`M+S`（Fabric）需接口组组合模型 ⇒ 属 follow-up（ADR-X.26 D26-8(d)②）。
- **O-4 首刀叶子无生产驱动路径**：顶层 `ModuleFactory` 装配返回 true 但**不建端口、不接线**（未注册 adapter 走既有 `DPRINTF+continue` 语义）⇒ 叶子仅由测试夹具手动步进；生产驱动待壳阶段。
