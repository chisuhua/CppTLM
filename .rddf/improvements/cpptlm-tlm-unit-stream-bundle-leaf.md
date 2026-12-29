---
name: cpptlm-tlm-unit-stream-bundle-leaf
priority: P1
phase: phase-1
category: core-impl
type: feature
主题: 通用基础架构 (事务/错误/复位/拓扑/metrics) v1.2 治理完成
依赖: [ADR-X.26, ADR-X.17, ADR-X.20, ADR-X.21, ADR-X.22, ADR-X.23, ADR-X.25, docs/architecture/21-stream-bundle-leaf-design.md]
来源: "ADR-X.26（Proposed · oracle APPROVE + critic APPROVE_WITH_CONDITIONS · 0 BLOCKER）· docs/architecture/21-stream-bundle-leaf-design.md（v0.2）· 用户 2026-12-28 三轮拍板（首个 IP、基类+backend 组合、JSON 选 backend 验证面、独立 CMake 开关、细粒度周期对齐、首刀范围）"
生成时间: 2026-12-28
状态: "✅ **已完成并归档**（2026-12-29 归档） · 原记录：✅ **已批准**（2026-12-28 user 指令「切planner 立 OpenSpec change」；metis 1 轮已回填 P0/6+P1/8 全部处置；待 builder P0 生成 proposal）"
roadmap_ref:
  project_id: 通用基础架构 (事务/错误/复位/拓扑/metrics) v1.2 治理完成
  phase: phase-1
---

# cpptlm-tlm-unit-stream-bundle-leaf

**主题**: 通用基础架构 (事务/错误/复位/拓扑/metrics) v1.2 治理完成

## 架构依据

- **决策真源**：`docs/adr/ADR-X.26-stream-bundle-leaf-layer.md`（Proposed · 2026-12-28 · oracle APPROVE（1 轮 BLOCKER 闭合复审 + 2 处文字确认）+ critic arch 档 APPROVE_WITH_CONDITIONS · 0 BLOCKER · 审稿记录 `.rddf/reviews/ADR-X.26.md`）。
- **详细契约**：`docs/architecture/21-stream-bundle-leaf-design.md`（v0.2 · 固定常量、5 流方向/Bundle、单写者信号槽 + 拍前 `last_beat`、Behavioral 两段式语义、CppHdlBackend 相位/复位/`ctx_curr_` 保护、`params.backend` 生命周期、构建开关与双 target、夹具/黑盒 RAM 对拍、非规范壳阶段待裁清单）。
- **既有契约边界**：`ADR-X.21` D3b / `ADR-X.22` D6（Bundle 不越 `TlmUnit` 壳；`spec.md:142` 内层 leaf adapter 义务主语为生产 `TlmUnit` 派生类，本首刀 L3 不挂 `internal_factory`/`children_` ⇒ 不注册 `ChStreamAdapterFactory` 合法）；`ADR-X.25` D25-1（`TlmUnit` 子类可 C++ 直接组合 `ChStreamModuleBase`，无通用壳要求）与 D25-6（`TlmUnit` v1 外部 Packet 面无背压/队列/retry 契约——壳阶段待裁）；`ADR-X.17`（参数读取即声明/未准入语义）；`ADR-X.23`（端口所有权）。
- **CppHDL 版本锚点**：`CppHDL@af302f192a70f7c053e3c5d8d21591abec952246`（2026-12-28 工作树干净；`build/libcpphdl.a` 存在；实施前复核命令见 AC-9a）。CppHDL 构建缓存：`LLVM_DIR=/usr/lib/llvm-18/cmake`、`CH_JIT_ENABLE=ON`、C++ 编译器 `/workspace/main/opt/bin/g++-14`。
- **用户已拍板**：① 首个真实 IP = `ChMemMappedRamSlave`；② 叶子基类形态 = 基类 + backend 组合、同注册类型 + `params.backend` 选 `behavioral`/`cpphdl`；③ JSON 选 backend 验证 = 参数单测 + 测试 TU 内 `ModuleFactory` JSON 集成用例（不注册 adapter、`connections: []`）；④ CppHDL bridge = 新增独立 CMake 选项 + `CPPHDL_ROOT`（不改 `BUILD_RTL`/`cpptlm_rtl`）；⑤ Behavioral 首刀与 CppHDL 细粒度周期语义完全对齐、逐拍差分；⑥ 首刀 = 叶子 + bridge + 直连夹具（不含 MemMapped `TlmUnit` 壳）；⑦ 8 个参考 Packet 模块提升另拆 change。
- **无 spec delta（显式声明）**：本 improvement 不声明 `**delta**`；首刀为新增叶子实现与测试、不改 main specs；新能力契约待壳阶段/后续正式 spec 化。P0 按 opt-in 跳过 delta 生成（不生成 `specs/`；若 `openspec validate --strict` 要求 delta，以 P0 的合法空/略过形态与该验证结果为准，不伪造 delta）。
- **归属**：沿用 TlmUnit 族先例挂 `phase-1`（completed；同 `cpptlm-tlm-unit-p5-leaf-shell-pilot` 等）——纯单 change 改进，不新立 objective（per rdd-planner skill「纯单 change 改进 → improvement 5 段草稿」；objective 仅跨 sprint 复杂目标用）。

## 范围

**In Scope（首刀，全部为新增文件 + 索引/CMake 登记；`tlm_legacy`/`core`/`framework` 既有文件零改动）**：

1. **TLM MemMapped Bundle**（`include/bundles/mem_mapped_bundles_tlm.hh`）：`MemMappedRdReqBundle` / `MemMappedWrAddrBundle`（两个不同 struct）/ `MemMappedRdBeatBundle` / `MemMappedWrBeatBundle` / `MemMappedWrRespBundle`；字段与 canonical 一致（`opcode 4/resp 3/burst 2/size 3/len 8` 及 `addr32/id4/data32/strb4`）；`bundles::ch_uint/ch_bool` + `bundles::bundle_base`；`static_assert` trivially-copyable/standard-layout。
2. **叶子层三类型**（`include/tlm_unit/` + `src/tlm_unit/`）：
   - L1 `StreamBundleLeafBase : ChStreamModuleBase`（非模板）：`set_stream_adapter(cpptlm::StreamAdapterBase*) override`（`nullptr` 接受、**非空抛 `std::runtime_error`**）、通用 `do_reset` 编排；不声明端口、不持 backend；`num_ports()`/`active_port_count()` 不覆写（=1）；**不 include `mem_mapped_*`、不出现 `MemMapped` 标识符**（通用性可机判）。
   - L2 `MemMappedSlaveLeafBase`（非模板）：固定常量单一真源（`kAddrWidth=32, kIdWidth=4, kDataWidth=32, kStrbWidth=4, kWindowBase=0, kWindowSize=1024, kWords=256`）+ `kStreamSpecs[5]` + 5 条单写者直通信号槽（无内部缓冲队列）+ `LastBeat` 快照（每流 `valid/ready/payload` + `fire[5]`）+ 类型化访问器；不注册 `ChStreamAdapterFactory`、不继承 `StreamAdapterBase`、不 mirror 端口。
   - L3 `MemMappedRamLeaf`：构造签名 `(const std::string&, EventQueue*)`（冻结）；持 `std::unique_ptr<MemMappedBackend> backend_`（构造期默认 `BehavioralBackend` 就位）；`tick()` 推进 1 拍；`do_reset()` 清流槽/暂存保 RAM；`on_config_loaded()` 参数契约；`get_module_type()="MemMappedRamLeaf"`；不暴露 `direct_we`/`wr_obs_*`。
3. **`params.backend` 选择**（`include/tlm_unit/mem_mapped_backend.hh` + `src/tlm_unit/mem_mapped_ram_leaf.cc`）：非模板 `MemMappedBackend` 接口（虚析构 + `kind()` ∈ `{"behavioral","cpphdl"}` + `reset()` + `step(MemMappedSlaveLeafBase&)`，无 `BackendConfig`、无 CppHDL 类型）；`has_backend`/`create_mem_mapped_backend`；`on_config_loaded` 固定顺序 = 非 object 拒绝 → `load_param` → 枚举白名单 → 9 个保留键显式拒绝（`window_base, window_size, words, addr_width, id_width, data_width, strb_width, type, mem_type`）→ 未知键白名单（仅 `backend`）→ 工厂存在性（未编入 `cpphdl` 也抛）→ same kind 直接返回（不重建、保 RAM，即使已 tick）→ 异 kind 且已有业务拍则抛 → 临时对象成功后替换；所有手写错误 `reason` 含键名。**业务拍计数语义**：`business_ticks_` 类内计数（不要求公开 getter），仅 `MemMappedRamLeaf::tick()` 递增，**`do_reset()` 不清零**（复位后异 kind `set_config` 仍抛；构造后未 tick 时允许切 kind 且 RAM 为零的隐含前提须断言）。不进 `param_admission`。
4. **BehavioralBackend**（纯 C++，与 L3 同库）：7 状态 FSM（`Idle/Rd/RdErr/WrBeat/WrResp/WrErrDrain/WrErrResp`）+ 4 字节 bank × 256 字（构造零初始化、复位与同 kind `set_config` 保留、跨复位保留）；**两段式语义约束**：输出/合法性/`fire` 只由拍前状态计算并记录 `last_beat`，状态与 RAM 提交只在沿更新（不得提前拉高下一状态输出）；读优先/合计单 outstanding；`Idle` 拍 `wr_beat_ready=0`、非 `Idle` 拍两请求 `ready=0`；任意非法读（含 `len==0` 因窗口/对齐/opcode/size/burst 非法）回截断后 `len+1` 拍 `SlaveErr`（`len=0` 1 拍、`len=255` 256 拍、仅末拍 `last=1`、`data=0`）；`PutFull`/`PutPartial` 均按 `wstrb` 逐字节（`wstrb=0` 不写仍 `Okay`）；`WrErrDrain` 仅按 `wr_beat.last` 结束且全程不写 RAM；合法 `wr_addr` 首拍 `last=0` 不提交并转排空；`burst` 仅 `Incr` 合法；显式掩码（`addr & 0xFFFFFFFFULL`、`wstrb & 0xF`、字节 `&0xFF` 等）。`do_reset()` 后 `last_beat()` 为清零快照直到下一次 `tick()`。
5. **CppHdlBackend**（`src/tlm_unit/mem_mapped_ram_leaf_cpphdl.cc`，独立 target，`CXX_STANDARD 23` + CppHDL，全 PRIVATE）：PIMPL 驱动 `ch::ch_device<ChMemMappedRamSlave<32,4,32,4,256,0,1024>>`；每拍**固定 6 项动作**：① 驱输入（`set_input_value`，`rst_n=1`、`direct_*=0`，OUT `ready` 取自 L2）② `eval_combinational()` ③ `get_port_value` 采样 5 流生成 `last_beat` 并写回叶子拥有的 L2 字段 ④ `simulator_.tick()` 恰好 1 次 ⑤ 不清槽 ⑥ 约束：输入只用 `set_input_value`、读取只用 `get_port_value`，**禁止一切 `set_value` 与 CppHDL `Simulator::reset()` 调用**（判据 = 源码无 `simulator_->reset(`；`std::unique_ptr<Simulator>::reset()` 释放只允许出现在 `~Impl()` 的 `ctx_swap` 作用域内）。复位固定 `rst_n=0` 恰好 1 tick → `rst_n=1` 恰好 1 tick → `eval_combinational()`，构造末尾执行一次；`ctx_swap(device_.context())` 包住 simulator 构造/析构（非 LIFO 多实例安全）；构造后 `set_jit_enabled(false)`（说明：构造期已尝试一次 JIT 并因 `mem_read_port` 跳过）；桥接 `.cc` `static_assert` 对齐 canonical 常量。
6. **构建开关与 target**（根 `CMakeLists.txt` / `src/CMakeLists.txt` / `test/CMakeLists.txt`，仅新增）：`CPPTLM_WITH_MEM_MAPPED_CPPHDL_BRIDGE`（默认 OFF，OFF 完全跳过 CppHDL/LLVM 检查）+ `CPPHDL_ROOT`（默认 `${CMAKE_CURRENT_SOURCE_DIR}/external/CppHDL`；ON 校验 4 文件缺失 `FATAL_ERROR`）；从 `${CPPHDL_ROOT}/build/CMakeCache.txt` 解析 `LLVM_DIR`/`CH_JIT_ENABLE`/`CMAKE_CXX_COMPILER`，`find_package(LLVM CONFIG ...)`（**禁硬编码 `LLVM-22`**）、编译器一致性核对、宏对齐（`CH_LOG_VERBOSE=0`、条件 `CH_JIT_ENABLED=1`）、include 列表补齐（`include`、`include/core`、`include/ast`、`include/abstract`、`include/utils`、`external/inipp`、LLVM include）；target `cpptlm_stream_bundle_leaf`（STATIC，C++17，PUBLIC `cpptlm_core`，**不进 `cpptlm_core`**）、`cpptlm_mem_mapped_cpphdl_bridge`（STATIC，C++23，仅 ON；`libcpphdl.a` 在 LLVM 库前）、独立测试可执行文件 `cpptlm_stream_bundle_tests`（`test/CMakeLists.txt` 在 `add_executable(cpptlm_tests ...)` 前 `list(REMOVE_ITEM TEST_SOURCES ...)` + 显式源 + `catch_amalgamated.cpp` + `add_test`）；`cpphdl` 工厂表用条件 extern `create_mem_mapped_cpphdl_backend()` 拉入（禁静态自注册）；不修改 `BUILD_RTL`/`src/rtl/CMakeLists.txt`/`test/rtl/CMakeLists.txt`。
7. **测试**（`test/test_stream_bundle_mem_mapped.cc`，标签 `[stream_bundle][mem_mapped]`）：直连夹具（`attach(leaf)`，未挂载 `step()` 抛 `std::logic_error`；固定手动步进，不依赖 `EventQueue`/`stable_id`）；单写者/背压/状态方程断言；合法/非法读写 golden；复位矩阵 + 多实例非 LIFO 析构；参数单测 + 测试 TU 内 `ModuleFactory::registerObject`（RAII `unregisterObject`、栈序 `EventQueue eq` → `ModuleFactory mf(&eq)`、`connections: []`、不调 `startAllTicks`）；双 backend 逐拍差分（拍前 `last_beat` 比对 + `valid && !ready` 稳定 + `valid=1` payload）+ 排空后黑盒扫读 256 字 + 覆盖计数下限 + 对拍器负控（人工翻转一拍必报不一致）。**首刀不暴露/不采样 `wr_obs_*` 与 `direct_we`**。
8. **验收证据格式（全部 AC 通用）**：每条 AC 交付时须给出「测试用例名/标签 + 复跑命令 + 输出摘要」；负例须给出「修复/实现前红 → 实现后绿」或明确的不可行性说明；verifier 报告落 `.rddf/reviews/cpptlm-tlm-unit-stream-bundle-leaf-verify.md`。

**Out of Scope（首刀明确不做；写入 change proposal Non-Goals）**：

- MemMapped 专用 `TlmUnit` 壳与外部 Packet E2E（不得把复用 `TlmUnitPacketShell` 当默认方案）；壳阶段装配形态（`internal_factory` adapter 路线 vs `ADR-X.25` D25-1 C++ 组合路线）留待壳阶段裁决。
- JSON `connections[]` 命名流接线；Step 5/6/7a/7b/7c 的 core 装配改造；stream-set adapter（首刀不新增 `StreamAdapterBase` 子类/不注册 `ChStreamAdapterFactory`）。
- `TxnBlock.handle ↔ id` 映射、多拍 `RdBeat` 拼装、错误码 ↔ Packet response status、多 outstanding、exposed 流端口。
- `direct_we`/`wr_obs_*` 公开 API 或任何测试采样接缝；宽度/窗口 JSON 参数化；通用 N 流框架；8 个参考 Packet 模块提升。
- 生产 `ModuleFactory` 注册表与 `param_admission` 准入（只在测试 TU `registerObject`，禁 `REGISTER_CHSTREAM`/`REGISTER_ALL`；禁挂 `TlmUnit` `internal_factory`/`children_`/`startAllTicks`/`initiate_tick`）。
- 不改 `include/tlm_legacy/**`、`include/core/**`、`include/framework/**`、`src/core/**`、`src/framework/**`、`src/tlm/**` 既有文件；不改 4 个冻结头（`include/abi/cpptlm_emulator.h`、`include/bundles/pcie_bundles_tlm.hh`、`include/tlm_legacy/gpu/pcie_endpoint_tlm.h`、`include/tlm_legacy/gpu/pcie_display_device.hh`）与 `src/rtl/CMakeLists.txt`/`test/rtl/CMakeLists.txt`/`include/bundles/cpphdl_types.hh`/`include/bundles/bundle_serialization.hh`/`include/modules_cluster.hh`/`include/chstream_register.hh`；不新增子目录 `AGENTS.md`；不改任何 ADR 正文/设计文档（含 ADR-X.26 元数据/判据回填 = architect 归档后处理；doc21 的 `simulator_.reset()` 命名澄清亦归 architect，见「实现约束/交办」）。
- 无 spec delta（见「架构依据」）；`openspec/changes/<name>/**` 的 proposal/design/tasks 由 builder P0/P1 生成（planner 不手写）。

## 关键场景

- **S1 默认行为模型读写**：直连夹具以 `behavioral`（无 `params`）跑合法写→读，按拍号验证读响在下一拍、写提交在 `last=1` 拍后、`wstrb` 部分写保留邻字节、`id` 回显、窗口/对齐边界（`0x0`/`0x3FC` 合法，`0x400`/`0xFFFFFFFC`/`0x2` 非法）。
- **S2 任意非法读**：窗口外/非对齐/坏 opcode/坏 size/坏 burst × (`len=0` 1 拍 / `len>0`)；`len=255` 恰好 256 拍仅末拍 `last=1`；`len=255` 穿插 `rd_beat.ready=0` 背压 ⇒ 总拍数 >256 且仍只 1 个 `last=1`；`rd_beat.ready=0` 拍数不前进、不重拍。
- **S3 非法写与 bad last**：非法 `wr_addr` 进 `WrErrDrain`（`wr_beat_ready=1`、`wr_resp_valid=0`），终止仅由 `wr_beat.last` 决定，之后 `WrResp(SlaveErr)` + 截断 id；合法 `wr_addr` 首拍 `last=0` 不提交并排空；结束后总线读回整字/全窗口零改动。
- **S4 并发与在途 + 同拍首拍**：同拍 `rd_req.valid && wr_addr.valid` 仅收读（含 `rd_req` 非法时）；同拍 `wr_addr.valid && wr_beat.valid`（`Idle` 拍 `wr_beat_ready=0`，首拍数据拍须下一拍被收、上游保持）；在途六状态期间两请求 `ready=0`；任意拍 `!(rd_beat.valid && wr_resp.valid)`。
- **S5 位宽截断与显式掩码**：`addr=2^32`→0 合法读地址 0；`addr=0x1_0000_0400`→截为 `0x400` 窗口外非法；`len=0x100`→0 回 1 拍 Okay；`len=0x101`→1 非法读 2 拍 `SlaveErr`；`id=0x1F`→`0xF`；`opcode=0x10`→Get；`size=0xA`→2 合法；`burst=4`→Incr；`wstrb=0x1F`→等效 `0xF`。
- **S6 `params.backend`**：默认 behavioral；非法字符串/非字符串/`null`/数字/布尔/数组/对象、非 object `params`（含 `null`）、9 保留键、未知键均抛 `ParamValidationError`；`params` 缺键（`on_config_loaded` 不被调用，成功来自构造期默认）与 `params:{}`（调用 `on_config_loaded` 走默认分支）分别断言；OFF 选 `cpphdl` 抛且 `instantiateAll` false + `getInstance` 空；ON 且 `has_backend("cpphdl")` 为真时可用；非零 RAM 两次 `set_config` backend 指针不变 + RAM 保留；tick 后同 kind 幂等、异 kind 抛且旧实例可继续跑；`do_reset()` 后异 kind 仍抛、同 kind 幂等；测试 TU `registerObject` 的 JSON 用例（`connections: []`）可装配，外部 `cpptlm_sim --list-types` 不含 `MemMappedRamLeaf`。
- **S7 复位与多实例**：`rst_n=0` 1 tick → `rst_n=1` 1 tick → `eval_combinational`；覆盖 `Rd`/`RdErr`/`WrBeat`/`WrErrDrain`/`WrResp`/`WrErrResp` 状态中复位 + `valid && !ready` 保持期间复位（清夹具 `in.valid`、清 OUT 暂存与叶子输出、无残留 payload）后无旧响应、无幽灵 beat、RAM 保留、`last_beat()` 为清零快照；`do_reset` 两次幂等；两 CppHdlBackend 以非 LIFO 顺序销毁安全（`ctx_curr_` 无悬垂）。
- **S8 双 backend 差分 + RAM 黑盒**：同激励（固定种子表 `{1,2,3}`，每 seed 每段最大 2000 拍；每实例每拍固定 PRNG 消耗，按各自 `last_beat.fire` 保持输入）逐拍比对 `last_beat` 的 `valid/ready` 与 `valid=1` payload + `valid&&!ready` 稳定性 + `wr_resp` 背压稳定；每段排空后合法 `rd_req` 扫读 256 字比对；覆盖计数每类 ≥2；对拍器负控（翻转一拍/错算一拍必报不一致）；OFF 构建 behavioral 全绿且 `cpphdl` 被拒。

## Why

1. **CppHDL ch- IP 接入缺叶子层契约**：CppTLM 现有 `ChStreamModuleBase` 各自实现 adapter 接线与业务，无「协议族×角色」公共生命周期，也无「行为模型 / CppHDL 周期模型」共享同一端口集的机制。首刀提供一个可复用叶子基类（L1 通用 + L2/L3 MemMapped）+ backend 组合，后续协议族可照此扩展。
2. **5 条异构单向流装不进现有 ChStream adapter（实测）**：`ChStreamAdapterFactory` 只有 4 种形态（1 对 req/resp、N 同构、2 对异构、N 同构双向），且 Step 7a 对注册了 adapter 的 `ChStreamModuleBase` **无条件**建 4/4N 个 `req_*/resp_*` 假端口并 mirror；现有 `StreamAdapter` 链路无真背压（`ChStreamTargetPort::recvReq` 恒 true 并立即 release）。⇒ 首刀为 L2 内单写者直通信号槽，不注册工厂、不接 JSON `connections[]`；通用 stream-set adapter 与 core Step 5/6/7a/7b/7c 改造推迟到壳阶段。
3. **CppHDL 桥接时序/复位/内存有多处静默风险（实测）**：既有 `HybridCacheWrapper` 的 `set_value → tick → 读输出`、`simulator_.reset()` 与清 `ch_out` 写法在 RAM 上会编译失败（`ch_out` 写值断言）或持续复位（`reset()` 清零 `rst_n`）；`Simulator` 的线程局部 `ctx_curr_` 在非 LIFO 多实例析构后会悬垂；`Simulator` 无公开 RAM 读口；CppHDL 构建用 LLVM 18（现有 `src/rtl` 硬编码 LLVM-22 且路径失配）。⇒ 需要 6 项固定相位/拍前 `last_beat` 快照/固定 1+1 复位/`ctx_swap` 保护/黑盒 RAM 扫读/独立 CMake 开关 + 缓存解析 `LLVM_DIR`。
4. **不做的代价**：每接一个 CppHDL IP 都要重复发明 adapter/相位/复位/验证；或退回「只用 behavioral C++ 模型」而无法用真实 CppHDL 周期模型对拍，桥接正确性失去可判定证据。

## What Changes

- **新增** `include/bundles/mem_mapped_bundles_tlm.hh`：5 个 TLM Bundle + canonical 字段常量（`bundles::ch_uint/ch_bool`，无 CppHDL 类型）。
- **新增** `include/tlm_unit/stream_bundle_leaf.hh`（L1）、`include/tlm_unit/mem_mapped_backend.hh`（非模板接口 + `has_backend`/工厂声明）、`include/tlm_unit/mem_mapped_leaf.hh`（L2 + 常量 + `kStreamSpecs` + `LastBeat` + 访问器）、`include/tlm_unit/mem_mapped_ram_leaf.hh`（L3）。
- **新增** `src/tlm_unit/mem_mapped_ram_leaf.cc`（BehavioralBackend + L3 参数/生命周期 + 条件工厂表）、`src/tlm_unit/mem_mapped_ram_leaf_cpphdl.cc`（CppHdlBackend PIMPL + `create_mem_mapped_cpphdl_backend()`）。
- **新增** `test/test_stream_bundle_mem_mapped.cc`（标签 `[stream_bundle][mem_mapped]`；OFF/ON 分支用 `has_backend("cpphdl")` 运行期判定，测试 TU 不 include CppHDL 头）。
- **修改**（仅登记/接线）：`CMakeLists.txt`（新增选项 + ON 检查 + 子目录/ target）、`src/CMakeLists.txt`（新增 target 登记，不改 `CORE_SOURCES` 语义）、`test/CMakeLists.txt`（`list(REMOVE_ITEM ...)` + 独立测试可执行文件 + `add_test`）、`AGENTS.md`（仅 STRUCTURE 树/子目录 AGENTS 索引登记）、`include/AGENTS.md`（仅新文件表登记）。
- **不改** `include/tlm_legacy/**`、`include/core/**`、`include/framework/**`、`src/core/**`、`src/framework/**`、`src/tlm/**`、`src/rtl/**`、`test/rtl/**`、`BUILD_RTL`、`param_admission.hh`、任何 ADR 正文/设计文档/`docs/adr/README.md`/`docs/architecture/README.md`（后两者为 architect 已产出，属基线前快照）。

## Capabilities

- TLM MemMapped 5 流 Bundle（`RdReq/WrAddr/RdBeat/WrBeat/WrResp`）+ canonical 常量（字段/宽度一致，两个请求 Bundle 为不同类型）。
- L1/L2/L3 叶子层：公共 adapter 守卫与复位编排、5 条单写者直通信号槽 + `last_beat` 拍前快照、类型化访问器；`num_ports()==1`/`active_port_count()==1`、不注册 `ChStreamAdapterFactory`。
- `MemMappedBackend` 组合：构造期默认 `behavioral`；`params.backend` 选择 `behavioral`/`cpphdl`（同类型 + 白名单 + 工厂表 + fail-loud + 幂等 + 不可运行期切 kind；`do_reset` 不清业务拍计数）。
- BehavioralBackend 细粒度周期语义（7 状态 FSM、读优先/单 outstanding、任意非法读 `len+1` 拍、写错误排空/首拍 `last=0` 不提交、`wstrb` 逐字节、显式位宽截断、RAM 零初始化/复位保留）。
- CppHdlBackend（PIMPL，6 项固定相位 + 拍前快照 + 固定 1+1 复位 + `ctx_swap` 多实例安全 + 禁 `set_value`/`Simulator::reset()`），编译期条件接入 `cpphdl` 工厂表。
- 独立 CMake 选项 `CPPTLM_WITH_MEM_MAPPED_CPPHDL_BRIDGE` + `CPPHDL_ROOT` + 缓存解析 `LLVM_DIR`/`CH_JIT_ENABLE`/编译器；双 target（非桥接 C++17 / 桥接 C++23 PRIVATE）+ 独立测试可执行文件 + `add_test`。
- 可判定验收面：单写者/背压/状态方程断言、合法/非法/截断 golden、复位矩阵、多实例非 LIFO 析构、参数/JSON fail-loud、双 backend 逐拍差分 + 黑盒 RAM 扫读 + 覆盖计数 + 对拍器负控。
- 改动面冻结（V26-1 精确白名单 + 基线快照）与 5 条文档闸 + `openspec validate --strict` 可机判。

## Acceptance

> **通用证据格式**：每条 AC 须提供「测试用例名/标签 + 复跑命令 + 输出摘要」；负例给出「实现前红/后绿」或说明为何不可行；verifier 报告落 `.rddf/reviews/cpptlm-tlm-unit-stream-bundle-leaf-verify.md`。

- [ ] **AC-1（V26-1 改动面冻结，基线 = P0 立项时快照）**：P0 立项时记录基线快照（`git rev-parse HEAD` + `git status --porcelain` + 当前工作树既有脏/未跟踪文件清单）；AC 核对以该基线快照为参照，基线前既有改动（`CLAUDE.md` 删除、`.rddf/state/**`、`.rddf/reviews/**`、`.rddf/improvements/**`、`docs/adr/README.md`、`docs/architecture/README.md`、`docs/adr/ADR-X.26-*`、`docs/architecture/21-*`、`.rddf/roadmap/**`、`openspec/changes/cpptlm-tlm-unit-stream-bundle-leaf/**`）全部豁免且须**零 diff**（`docs/adr/ADR-X.26-*`、`docs/architecture/21-*`、两个 docs README 属于 architect 已产出，builder 不得修改；**唯一例外**：本行下方声明的受控治理同步修订——`docs/adr/ADR-X.26-*` 仅追加 `## Status Update` 段且不改 V26-1~V26-15 原文行、`.rddf/improvements/cpptlm-tlm-unit-stream-bundle-leaf.md` 仅同步 AC-1 白名单、change 目录 `design.md` 与 `baseline-snapshot.md` 仅同步白名单/追加修订附录（原 P0 sha256 不覆盖））；冻结目录 `include/{core,framework,tlm_legacy}/**` 与 `src/{core,framework,tlm}/**` 零改动；全路径冻结头 `include/abi/cpptlm_emulator.h`、`include/bundles/pcie_bundles_tlm.hh`、`include/tlm_legacy/gpu/pcie_endpoint_tlm.h`、`include/tlm_legacy/gpu/pcie_display_device.hh` 及 `src/rtl/CMakeLists.txt`、`test/rtl/CMakeLists.txt`、`include/bundles/cpphdl_types.hh`、`include/bundles/bundle_serialization.hh`、`include/modules_cluster.hh`、`include/chstream_register.hh` 零 diff；允许新增仅限精确文件清单（`include/bundles/mem_mapped_bundles_tlm.hh`、`include/tlm_unit/stream_bundle_leaf.hh`、`include/tlm_unit/mem_mapped_backend.hh`、`include/tlm_unit/mem_mapped_leaf.hh`、`include/tlm_unit/mem_mapped_ram_leaf.hh`、`src/tlm_unit/mem_mapped_ram_leaf.cc`、`src/tlm_unit/mem_mapped_ram_leaf_cpphdl.cc`、`test/test_stream_bundle_mem_mapped.cc`）；允许修改既有文件仅精确清单（`CMakeLists.txt`/`src/CMakeLists.txt` 仅加 target/子目录、`test/CMakeLists.txt`、`AGENTS.md` 仅 STRUCTURE 树与子目录 AGENTS 索引登记、`include/AGENTS.md` 仅新文件表登记、`include/utils/var_resolver.hh` 仅 `VarResolver::resolveAll` object 分支 `nlohmann::json result = nlohmann::json::object();` 的 1 行改动（空 object 塌缩修复；依据 2026-12-29 oracle+metis 建议与用户选 A 裁决，保留 `params:null` 的 fail-loud））；不新增子目录 `AGENTS.md`；核对域 = 代码/测试/构建与所列文档路径（`.rddf/` 工作流状态/审稿产物与 `openspec/changes/<name>/**` 不属代码改动面核对范围）；新增 8 个代码/测试文件内 `TODO`/`FIXME`/`XXX`/`static FILE* diag`/调试 `printf`/`std::cerr` 零命中（`grep -rnE` 取证），无 `.disabled` 测试。
- [ ] **AC-2（V26-2 Bundle 契约、C++17 公共头、L1 通用性与链接 smoke）**：5 个 `MemMapped*Bundle` 字段/宽度与 canonical 一致，`static_assert` trivially-copyable + standard-layout + `ch_uint<W>::width` + 字段类型 `is_same` + `!is_same_v<MemMappedRdReqBundle, MemMappedWrAddrBundle>`；全部 5 个公共头以 `${CMAKE_CXX_COMPILER} -std=c++17 -fsyntax-only -Iinclude -Iinclude/core -Iexternal/json` 独立探针编译通过，且不直接 `#include` CppHDL 头、公共声明不暴露 CppHDL 类型（传递包含 `tlm_stub` 豁免）、不 include `core/module_factory.hh`（含 C++23 `<print>`）；`include/tlm_unit/stream_bundle_leaf.hh` 不 include `mem_mapped_*` 且 `grep -c MemMapped` = 0；ON 时桥接 `.cc` 对 canonical 常量（`kOpcodeWidth/kRespWidth/kBurstWidth/kSizeWidth/kLenWidth/kOpGet/kOpPutFull/kOpPutPartial/kRespOkay/kRespSlaveErr/kBurstIncr`）补编译期相等断言；在 build 目录生成临时非测试 smoke `.cc`（不入库）include 公共头并实例化 `MemMappedRamLeaf`，以 `cpptlm_stream_bundle_leaf` 静态库显式链接成功（不链 CppHDL/LLVM/`cpptlm_core` 之外依赖），证明外部消费者可用。
- [ ] **AC-3（V26-3 5 流契约可机判 + 注册面封闭）**：`kStreamSpecs` 恰为指定 5 元组（`rd_req`/`rd_beat`/`wr_addr`/`wr_beat`/`wr_resp` 名字/方向/`Bundle` 类型一一对应，5 名互不相同）；成员函数指针类型 `static_assert` 证明访问器类型错配不可调用；`num_ports()==1 && active_port_count()==1`；`!ChStreamAdapterFactory::get().knows("MemMappedRamLeaf")`；`set_stream_adapter(nullptr)` 不抛、非空 `cpptlm::StreamAdapterBase*` **抛 `std::runtime_error`**；构造签名 `(const std::string&, EventQueue*)` 与 `MemMappedBackend` 接口形状（虚析构、`kind()` 仅返回 `"behavioral"`/`"cpphdl"`、纯虚 `reset()/step()`）编译期断言；顶层 JSON 装配后 `!leaf->hasPortManager()`；禁止 `REGISTER_CHSTREAM`/`REGISTER_ALL`、禁挂 `TlmUnit` `internal_factory`/`children_`、禁 `startAllTicks()`/`initiate_tick()`（源码 grep + 行为断言）。
- [ ] **AC-4（V26-4 `params.backend` fail-loud 与生命周期）**：所有构建下 JSON 无 `params`（`on_config_loaded` 不被调用，成功来自构造期默认 behavioral）/ `params:{}`（调用 `on_config_loaded` 走默认分支）/ `{"backend":"behavioral"}` 均成功且 kind 为 `behavioral`（三者分别断言）；`"cpphdl"` 仅 ON 且 `has_backend("cpphdl")==true` 时装配成功，OFF 时 `set_config` 抛 `ParamValidationError`、`ModuleFactory::instantiateAll` 返回 `false` 且 `getInstance(name)==nullptr`；逐一测 9 个保留键（含 `words`）+ 任意未知键 + 非字符串/`null`/数字/布尔/数组/对象 `backend` + 非 object `params`（含 `null`）；用**非零 RAM** 测两次 `set_config` 幂等（backend 指针不变 + RAM 保留），tick 后同 kind 仍幂等、异 kind 抛且旧实例可继续跑，`do_reset()` 后异 kind 仍抛、同 kind 幂等，构造后未 tick 时允许切 kind 且断言此时 RAM 为零；错误 `reason` 含键名；测试 TU `registerObject` 配 RAII `unregisterObject`、栈顺序 `EventQueue eq` → `ModuleFactory mf(&eq)`、不调 `startAllTicks()`；外部二进制 `build/bin/cpptlm_sim --list-types` 不含 `MemMappedRamLeaf`；不改 `param_admission`。
- [ ] **AC-5（V26-5 单写者信号槽与夹具）**：每拍断言 IN `ready` 严格等于状态方程（`Idle` 拍 `wr_beat_ready=0`、非 `Idle` 拍两请求 `ready=0`、`rd_req_ready=active_idle`、`wr_addr_ready=active_idle && !rd_req_valid`）；OUT `valid/payload` 仅 Backend 写、IN payload/OUT `ready` 仅环境写且互不越权；`valid && !ready` 期间 OUT `valid/payload` 多拍稳定（含 `rd_beat` 与 `wr_resp` 两流）、恢复后恰好交付一次；上游 IN `ready=0` 时保持 `valid+payload` 不丢不重；夹具未 `attach(leaf)`（`leaf_==nullptr`）调 `step()` 抛 `std::logic_error`；夹具步进固定手动、不依赖 `EventQueue`/`stable_id`。
- [ ] **AC-6a（V26-6 单 outstanding 与读优先 + 同拍首拍边界）**：`Idle` 同拍 `rd_req.valid && wr_addr.valid` 仅收读（**含 `rd_req` 非法时**）；`Idle` 同拍 `wr_addr.valid && wr_beat.valid` ⇒ `wr_beat_ready=0`、首拍数据不在同拍被收、上游保持到下一拍被接受；六状态在途期间两请求 `ready=0`（含 `Rd` 响应被 `ready=0` 卡住）；任意拍 `!(rd_beat.valid && wr_resp.valid)`；两 backend 一致。
- [ ] **AC-6b（V26-7 合法路径拍号与 golden）**：拍 k `fire` → 紧邻拍 k+1 响应 `valid=1` → 若拍 k+1 `ready=1` 则拍 k+2 回 `Idle` 且响应 `valid=0`；窗口 `0x0`/`0x3FC` 合法，`0x400`/`0xFFFFFFFC`/偏移 `0x2` 非法；`size!=2`/`len!=0`/`burst=Fixed(1)|Wrap(2)`/写用 `Get`/读用 `PutFull|PutPartial` 非法；写 `0xAABBCCDD (wstrb=0xF)` 再写 `0x11223344 (wstrb=0x5)` → 读回 `0xAA22CC44`；`PutFull` 配部分 `wstrb` 只写选中字节；`wstrb=0` 不改数据仍 `Okay`；`id` 回显；`wr_resp.valid && !wr_resp.ready` 多拍稳定且恢复后只交付一次。
- [ ] **AC-6c（V26-8 任意非法读）**：窗口外/非对齐/坏 opcode/坏 size/坏 burst 各成因 × `len=0`（1 拍 `SlaveErr,last=1,data=0`）与 `len>0`；`len=255` 恰好 256 拍仅第 256 拍 `last=1`；`len=255` 穿插 `rd_beat.ready=0` 背压 ⇒ 总拍数 >256 且仍只 1 个 `last=1`；逐拍 `rd_beat.ready=0` 拍数不前进、恢复后不重拍；`corrupt=0`、`id` 为接受时截断回显 id。
- [ ] **AC-6d（V26-9 非法写/bad last + RAM 证据）**：非法 `wr_addr` 覆盖窗口/对齐/opcode/size/len/burst 各成因；`WrErrDrain` 期间 `wr_beat_ready=1`、`wr_resp_valid=0`，终止严格由 `wr_beat.last` 决定（含 `len=3` 只发 1~2 拍即 `last=1` 立即结束）；`WrErrResp` 回 `SlaveErr` + 截断 id；合法 `wr_addr` 首拍 `last=0`（`wstrb!=0`）⇒ `WrErrDrain` → `SlaveErr`；结束后总线读回整字（最好全窗口）零改动。
- [ ] **AC-6e（V26-10 位宽截断手推期望）**：`addr=2^32`→截为 `0`（合法读地址 0）；`addr=0x1_0000_0400`→截为 `0x400`（窗口外非法）；`len=0x100`→截为 `0`（其余合法时 1 拍 `Okay`）；`len=0x101`→截为 `1`（非法读 2 拍 `SlaveErr`）；`id=0x1F`→`0xF`；`opcode=0x10`→`Get`；`size=0xA`→`2`（合法）；`burst=4`→`Incr`；`wstrb=0x1F`→等效 `0xF`；两 backend 同结果。
- [ ] **AC-7（V26-11 周期相位、复位与多实例）**：**可观测**：1 tick = 1 拍；拍前 `last_beat` 为当前拍不可变快照并在下次 `tick()` 前保持；`do_reset()` 后 `last_beat()` 为清零快照直到下一次 `tick()`；每拍动作顺序外部等价 = 驱输入 → 组合求值 → 采样/写回叶子字段（当前拍）→ 时序推进恰好 1 次 → 不清槽；复位固定 `rst_n=0` 恰好 1 tick → `rst_n=1` 恰好 1 tick → `eval_combinational()`，构造末尾执行一次；复位矩阵覆盖 `Rd`（`ready=0` 卡住）/`RdErr`（中间拍与末拍前）/`WrBeat`（等 beat）/`WrErrDrain`（未到最后与最后一拍前）/`WrResp`/`WrErrResp` 六状态 + `valid && !ready` 保持期间复位（清夹具 `in.valid`、清 OUT 暂存与叶子输出、无残留 payload）后空跑 ≥N 拍无旧响应、复位前写入非零 RAM 读回保留；`do_reset` 两次幂等，`business_ticks_`（仅业务拍递增、`do_reset` 不清零）行为可观测（tick 后异 kind 抛、未 tick 可切）；两 CppHdlBackend 实例以非 LIFO 顺序销毁不崩溃且 `ctx_curr_` 无悬垂（并给出「未加 `ctx_swap` 时该用例应失败」的负控说明或变异验证）；**静态检查**：`mem_mapped_ram_leaf_cpphdl.cc` 无 `simulator_->reset(`（CppHDL `Simulator::reset()` 调用），`std::unique_ptr<Simulator>::reset()` 仅允许出现在 `~Impl()` 的 `ctx_swap` 作用域内，且无 `set_value(` 调用；公共头不出现 CppHdlBackend 定义/PIMPL/LLVM 痕迹。
- [ ] **AC-8（V26-12 逐拍差分 + 黑盒 RAM 等价 + 覆盖与负控）**：拍前 `last_beat` 比对 5 流 `valid/ready`；`valid==1` 时比对全部 payload；`valid && !ready` 拍间断言 `valid` 保持且 payload 逐字段不变（`valid=0` 载荷不比）；每段激励排空至双方 `Idle` 且全 `valid=0` 后用合法 `rd_req` 黑盒扫读全部 256 字比对（复位后、非法写/bad last、部分 `wstrb` 后也回读；严禁 `#define private public`/改 CppHDL/读内部 RAM；首刀不采样/不暴露 `wr_obs_*`）；激励固定种子表 `{1,2,3}`、每 seed 每段最大 2000 拍，每实例每拍消耗同样次数 PRNG、按各自 `last_beat.fire` 维护输入保持；覆盖计数每类 ≥2（合法读/写 fire、非法 `len=0` 读、非法 `len>0` 读、`bad_addr` 排空、`bad_last` 排空、被背压拍（`valid&&!ready`）、同拍 `rd_req`+`wr_addr` 优先、截断请求、非 `Idle` 复位）；对拍器负控：人工翻转一拍快照字段或错算一拍 `RdErr` 必报不一致；OFF 构建 behavioural 全绿且 `cpphdl` 被拒。
- [ ] **AC-9a（V26-13 构建、零回归、ASan 与文档闸）**：默认 OFF 配置/构建/ctest 无新增失败；`BUILD_RTL` 不受影响、`src/rtl` 与 `test/rtl` CMake 零 diff；ON 且 `CPPHDL_ROOT` 无效在独立 build 目录 `FATAL_ERROR`；ON 且有效时 `has_backend("cpphdl")==true`、差分用例真实执行（非 `SUCCEED` 空转）且全绿；ON 解析 `${CPPHDL_ROOT}/build/CMakeCache.txt` 的 `LLVM_DIR`/`CH_JIT_ENABLE`/`CMAKE_CXX_COMPILER`，`find_package(LLVM CONFIG ...)`（不硬编码 LLVM-22）、宏对齐（`CH_LOG_VERBOSE=0`、条件 `CH_JIT_ENABLED=1`，`CH_JIT_ENABLE=OFF` 时正/负检查）、include 列表齐全、`libcpphdl.a` 在匹配 LLVM 库前、CppHDL/LLVM 全部 PRIVATE；目标 `cpptlm_stream_bundle_leaf`（C++17，PUBLIC `cpptlm_core`，不进 core）/`cpptlm_mem_mapped_cpphdl_bridge`（C++23，仅 ON）/独立可执行文件 `cpptlm_stream_bundle_tests`（`REMOVE_ITEM ...` + 显式源 + `catch_amalgamated.cpp` + `add_test`）；CppHDL 版本锚点复核（`git -C /workspace/main/CppHDL rev-parse HEAD` = `af302f192a70f7c053e3c5d8d21591abec952246`；`git -C /workspace/main/CppHDL status --porcelain -- . ':!.rddf'` 为空；`build/libcpphdl.a` 存在且记录构建来源）；**ASan 口径**：仅 `Debug + USE_ASAN=ON` 且 bridge 选项 OFF 下跑 `[stream_bundle][mem_mapped]` 0 ASan/LSan 错误（ON+ASan 不要求；测试不调 `startAllTicks()`）；过闸命令：`openspec validate cpptlm-tlm-unit-stream-bundle-leaf --strict`、`bash scripts/test/docs_sync_check.sh --strict`、`python3 scripts/test/agents_md_lint.py --all --strict`、`bash scripts/test/docs_index_consistency_check.sh`、`bash scripts/test/docs_adr_index_check.sh`、`python3 scripts/test/adr_pointer_resolution_check.py`；无 `.disabled` 测试、无 TODO。
- [ ] **AC-9b（V26-14 推迟清单、归属与无 spec delta）**：change `proposal.md` Non-Goals/Out of Scope 完整写入本 improvement Out of Scope 各条（含不含 `TlmUnit` MemMapped 壳/Packet E2E、不含 JSON `connections[]` 流接线、不含多 outstanding、不暴露流端口、不动 `direct_we`/`wr_obs_*` 公开面、不做宽度参数化、不提升 8 个参考模块、不进生产 `ModuleFactory`/`param_admission`、不挂进 `TlmUnit` `internal_factory`/`children_`、壳阶段装配形态（`internal_factory` adapter 路线 vs `ADR-X.25` C++ 组合路线）留待壳阶段裁决）；本 change 验收条款不含 core Step 5/6/7a/7b/7c 改造；无 spec delta 的声明与 P0 跳过 delta 的结果一致；ADR-X.26 元数据回填/V26-1~14 勾选/Status 转 Accepted 与 doc21 状态回填由 architect 在 change 归档后处理（不在本 change 代码/验收域）。

## 实现约束 / 交办（供 P1 design 决策，不构成 AC）

- Behavioral 建议两段式 `comb(state, regs, ram, inputs)` + `advance_edge(out, inputs)`（函数名/签名由 builder P1 design 决定；AC-7 约束的是可观测相位语义）。
- `business_ticks_` 为内部成员（不要求公开 getter）；语义见范围 #3（仅业务拍递增、`do_reset` 不清零）。
- **交 architect — doc21 §7 命名澄清**：`docs/architecture/21-stream-bundle-leaf-design.md` §7 同时写了析构 `simulator_.reset()` 与「禁止 `simulator_.reset()`」；正确语义 = 禁 CppHDL `Simulator::reset()`（`simulator_->reset(`），`std::unique_ptr<Simulator>` 的释放 `simulator_.reset()` 仅允许在 `~Impl()` 的 `ctx_swap` 作用域内。请 architect 在 builder P1 前把 doc21 §7 措辞与指针命名（如 `sim_`）澄清；improvement AC-7 已按正确语义写死。
- 其他设计澄清（doc21 状态 🟡→定稿、ADR-X.26 关联 change / AC 映射回填）同归 architect 归档后处理。
- 实现时优先跑 OFF 的 C++17 全公共头探针、参数/FSM golden 测试，再开 ON 跑差分与配置负例（避免直接靠差分互比掩盖共同错误）。
- CppHDL 固定 SHA 在 change `design.md` 登记，实施前复核 `libcpphdl.a` 由该源码构建。
- **P0 基线快照的补充取证要求（2026-12-29 oracle 增量审查发现）**：AC-1 的基线快照除 `git rev-parse HEAD` + `git status --porcelain` 路径清单外，对**基线时仍为未跟踪（untracked）但要求零 diff 的文件**（含 `docs/adr/ADR-X.26-*`、`docs/architecture/21-*`、两个 docs README）**必须同时记录每个文件的 sha256 内容哈希**（清单存于 change 目录或 `.rddf/`，不属代码核对域）。⛔ **理由**：未跟踪文件对 `git diff --name-only <base>` **恒不可见** ⇒ 用裸 `git diff` 证明「这些文件零改动」是**假绿**（路径清单亦恒不变）。此为取证补充，**不改 AC-1 正文、不改 Acceptance/Out of Scope**。

## Impact

- **新增文件**（8 代码/测试 + 2 文档已由 architect 落盘）：`include/bundles/mem_mapped_bundles_tlm.hh`、`include/tlm_unit/{stream_bundle_leaf.hh,mem_mapped_backend.hh,mem_mapped_leaf.hh,mem_mapped_ram_leaf.hh}`、`src/tlm_unit/{mem_mapped_ram_leaf.cc,mem_mapped_ram_leaf_cpphdl.cc}`、`test/test_stream_bundle_mem_mapped.cc`。
- **仅登记/接线修改**：`CMakeLists.txt`、`src/CMakeLists.txt`、`test/CMakeLists.txt`、`AGENTS.md`（STRUCTURE/子目录索引）、`include/AGENTS.md`（新文件表）。
- **构建影响**：新选项默认 OFF ⇒ 既有构建/测试零影响；`cpptlm_sim`/`cpptlm_emulator` 不链 CppHDL/LLVM（非桥接叶子在独立库 `cpptlm_stream_bundle_leaf`，未来使用方须显式链接，不能假设链 `cpptlm_core` 即有 L3 符号）；ON 需 `-DCPPHDL_ROOT=/workspace/main/CppHDL`（CppHDL SHA 固定 `af302f192a70f7c053e3c5d8d21591abec952246`，AC-9a 复核）。
- **风险 / 回滚**：全部新增文件 + 默认 OFF 选项 + 索引登记；无 `tlm_legacy`/`core`/`framework` 既有文件改动、无数据迁移。回滚 = 删除新增文件/target/登记（+ 恢复 AGENTS/CMake 登记行）。首刀叶子不能挂 `TlmUnit` 内层工厂（B-3 硬错返回 false）；顶层 `ModuleFactory` 实例化返回 true 但不建端口/不接线（`!hasPortManager()`），仅测试内使用。
- **归档载体**：change `openspec/changes/cpptlm-tlm-unit-stream-bundle-leaf/`（由 rdd-builder P0 从本 improvement 生成 `proposal.md`；design/tasks 由 P1 生成；planner 不手写 proposal）。V26-1 的 `<base>` 基线 commit 在 P0 固化并回填。

## 审查记录

- **metis 1 轮**（2026-12-28）：6 节输出已逐条处置并回填下方「## metis 结论」（P0×6 + P1×8 全采纳；本轮不重复审 ADR 已过 oracle/critic 的技术细节）。

## metis 结论

> 审查者：metis（只读）· 1 轮 · 2026-12-28 · 输入 = 本 improvement 初稿 + ADR-X.26 + doc21 + `.rddf/reviews/ADR-X.26.md`。metis 输出为**材料**（无判定行），以下为 planner 逐条处置。

| metis 发现（优先级） | 处置 | 落盘位置 |
|---|---|---|
| P0 · AC-7 的 `simulator_.reset(` 禁用语与析构 `unique_ptr::reset()` 同名冲突 | **采纳**：AC-7 改为禁 CppHDL `Simulator::reset()`（`simulator_->reset(`），`unique_ptr::reset()` 仅许在 `~Impl()` `ctx_swap` 内；doc21 §7 命名澄清交 architect（列入「实现约束/交办」） | AC-7；实现约束/交办 |
| P0 · P0 固化基线 + AC-1 白名单把 architect 已产出文档/README 列为 builder 可改 | **采纳**：AC-1 改为 P0 立项时记录基线快照 + 基线前既有脏/未跟踪文件豁免且零 diff；`ADR-X.26`/`doc21`/两个 README 从可改清单移除（属 architect 已产出，builder 零 diff）；builder 只允许 8 个代码/测试新增 + CMake/AGENTS 登记 | AC-1；范围；What Changes |
| P0 · `business_ticks_` 可观测性与 `do_reset` 语义未定 | **采纳**：内部成员不要求 getter；仅业务拍递增、`do_reset` 不清零 ⇒ 行为可观测（tick 后异 kind 抛；`do_reset` 后异 kind 仍抛；未 tick 可切且断言 RAM 为零）；`do_reset` 两次幂等 | 范围 #3；AC-4；AC-7；实现约束 |
| P0 · 无 spec delta 未显式声明；roadmap/objective 归属不明 | **采纳**：架构依据新增「无 spec delta（显式声明）」；归属写明沿用 phase-1（completed；TlmUnit 族先例）且纯单 change 改进不新立 objective | 架构依据；AC-9b |
| P0 · ADR 元数据/判据回填与 doc21 状态归属未声明 | **采纳**：AC-9b + 实现约束写明 ADR-X.26 回填/V26 勾选/Status 转 Accepted 与 doc21 状态/命名澄清归 architect（归档后处理，不在本 change 验收域） | AC-9b；实现约束/交办 |
| P0 · 缺 `openspec validate --strict`、CppHDL SHA 复核、非测试 TU 链接 smoke、证据格式 | **采纳**：AC-9a 加 `openspec validate ... --strict` 与 CppHDL SHA/工作树/libcpphdl.a 复核；AC-2 加 build 目录临时非测试 smoke TU 显式链 `cpptlm_stream_bundle_leaf`；Acceptance 前加通用证据格式 | AC-9a；AC-2；Acceptance 前言 |
| P1 · AC-6 五判据塞一条，粒度膨胀 | **采纳**：拆为 AC-6a~6e（一一对应 V26-6~10）；AC-9 拆 AC-9a/9b（V26-13/14） | Acceptance |
| P1 · 实现细节硬写进 AC（`comb/advance_edge` 签名、`business_ticks_` 命名等） | **采纳**：AC-7 只留可观测判据；函数名/签名移入「实现约束（供 P1 design）」 | AC-7；实现约束 |
| P1 · `wr_obs_*`「可选」测试缝 scope 含混 | **采纳（二值化）**：首刀不采样/不暴露 `wr_obs_*` 与 `direct_we`；从 AC-8 与 In Scope 移除可选采样；写明 Out of Scope | 范围 #7；Out of Scope；AC-8 |
| P1 · 边界缺：Idle 同拍 `wr_addr+wr_beat`、`wr_resp` 背压、`len=255` 穿插背压、`0x1_0000_0400` 截断、复位 vs `valid&&!ready`、`do_reset` 后 `set_config`、`last_beat` 复位后 | **采纳**：全部补入 AC/S 场景（AC-6a/6b/6c/6e、AC-5、AC-7、范围 #3 与 S4/S5/S6/S7） | AC-5/6a/6b/6c/6e/7；关键场景 |
| P1 · 模糊判据：异常类型、覆盖计数下限、种子/拍数上限、无 TODO 口径、ASan OFF/ON | **采纳**：`set_stream_adapter` 非空抛 `std::runtime_error`；覆盖计数每类 ≥2；固定种子 `{1,2,3}` + 每 seed 每段 ≤2000 拍；TODO/调试输出 grep 口径与作用域（新增 8 文件）；ASan 仅 `Debug + USE_ASAN=ON` + bridge OFF | AC-1/3/8/9a；S8 |
| P1 · L1 通用性缺最小证据 | **采纳**：AC-2 加 `stream_bundle_leaf.hh` 不 include `mem_mapped_*`、`grep -c MemMapped` = 0 | AC-2；范围 #2 |
| P1 · doc21 状态长期「起草中」 | **采纳**：AC-9b/实现约束写明由 architect 归档后回填（含 ADR 回填同条） | AC-9b；实现约束/交办 |
| P1 · 「6 步」只列 5 动作 | **采纳**：改为「6 项固定动作」①驱输入 ②eval ③采样/写回 ④tick 1 次 ⑤不清槽 ⑥API 约束（仅 set_input_value/get_port_value，禁 set_value/Simulator::reset） | 范围 #5；AC-7 |
| 其他（params 缺键 vs `{}` vs `null` 机制；6 状态 in-flight 复位；`last_beat` 复位后） | **采纳**：AC-4 分三路径断言并注明机制；AC-7 补 `valid&&!ready` 复位与 `last_beat` 清零快照 | AC-4；AC-7；S6/S7 |
