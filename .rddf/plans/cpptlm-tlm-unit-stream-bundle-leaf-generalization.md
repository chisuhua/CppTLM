# cpptlm-tlm-unit-stream-bundle-leaf-generalization Implementation Plan

> **For agentic workers:** Implement this plan task-by-task, following the TDD 5-step structure below. Steps use checkbox (`- [ ]`) syntax for tracking.

**Goal:** 落地 ADR-X.27 首里程碑：三层业务接口 Bundle 契约（POD payload + 编译期字段表/位布局 + Dir/Role 视图）、fail-closed CppHDL 桥帮助层、第二真实组件 `ChMemMappedRegBlockLeaf`（behavioral + ON 真实 CppHDL）、D2 canonical 对齐与 C++23 探针。

**Architecture:** 新增 5 个 C++23 公共头（`interface_bundle.hh`/`interface_channel.hh`/`mem_mapped_reg_block_{spec,leaf,backend}.hh`）+ 1 个 ON 桥私有 header-only 帮助头；L3 复用冻结 `MemMappedSlaveLeafBase`，非模板 `MemMappedRegBlockBackend` + 独立工厂；参考模型位于测试 TU 作 oracle，OFF behavioral 与 ON cpphdl 三方逐拍比对；D2 只在 `mem_mapped_ram_leaf_cpphdl.cc` 匿名 namespace 追加断言。

**Tech Stack:** C++23 · Catch2 v3 · CMake · CppHDL `ChMemMappedRegBlock`（仅 ON，PRIVATE） · ADR-X.27 / doc21

**设计真源:** `openspec/changes/cpptlm-tlm-unit-stream-bundle-leaf-generalization/{proposal,design,baseline-snapshot}.md`；符号/语义/测试载体以 change `design.md` §4~§10 为准（逐字对齐）。

---

## File Structure

### Production Code

| File | Responsibility |
|---|---|
| `include/tlm_unit/interface_bundle.hh` | `PayloadTraits`/`PayloadFieldDesc`/`payload_layout`/golden 比较（纯 POD、无 CppHDL） |
| `include/tlm_unit/interface_channel.hh` | `Dir`/`Role`/`ChannelDesc`/`InterfaceView`/`flip_view`/`SidebandSpec`/`ResetPolicy` traits |
| `include/tlm_unit/mem_mapped_reg_block_spec.hh` | 纯 C++ 寄存器表 `kMemMappedRegBlockTable` + 窗口常量 |
| `include/tlm_unit/mem_mapped_reg_block_leaf.hh` | `MemMappedRegBlockLeaf` + `RegBlockSidebandSnapshot` + 5 流 view/sideband specs + 5 个既有 Bundle 的 `PayloadTraits` 特化 |
| `include/tlm_unit/mem_mapped_reg_block_backend.hh` | 非模板 `MemMappedRegBlockBackend` 接口 + `has_mem_mapped_reg_block_backend` / `create_mem_mapped_reg_block_backend` |
| `src/tlm_unit/cpphdl_bridge_helpers.hh` | ON 桥私有 header-only fail-closed 驱动/采样/归属自检/复位策略/上下文 helper（禁词零出现） |
| `src/tlm_unit/mem_mapped_reg_block_leaf.cc` | behavioral backend（7 态 FSM/SE 晚 1 拍/复位）+ L3 实现 + 条件工厂表 |
| `src/tlm_unit/mem_mapped_reg_block_leaf_cpphdl.cc` | CppHDL `ChMemMappedRegBlock<32,4,32,4,MemMappedRegBlockTestSpec>` 真实桥 + ON 布局/TLM 对账 |
| `src/tlm_unit/mem_mapped_ram_leaf_cpphdl.cc` | **仅匿名 namespace 追加 D2 断言块**（其余零 diff） |
| `src/CMakeLists.txt` | OFF 库加新源 + `cxx_std_23`；ON 桥源列表加新桥 `.cc` |
| `CMakeLists.txt` | ON 存在性检查追加 `include/ch-dev/ch_mem_mapped_reg_block.h` |
| `test/CMakeLists.txt` | `list(REMOVE_ITEM test_stream_bundle_reg_block.cc)` + 独立 `cpptlm_stream_bundle_reg_block_tests` + `add_test` |

### Tests

| File | Responsibility |
|---|---|
| `test/test_stream_bundle_reg_block.cc` | `[stream_bundle][reg_block]`：layout/channel/leaf_api/params/backend/bridge/d2 覆盖 + 独立 `RegBlockRefModel` + 覆盖计数 + 对拍器负控 |
| 运行时临时探针（build 目录或 `/tmp/opencode/regblock_probe/`） | C++23 双探针、C++17 探针、编译负例 TU、静态禁词检查+正对照、外部链接 smoke（**不新增 tracked 文件**） |

### Docs

| File | Responsibility |
|---|---|
| `openspec/changes/cpptlm-tlm-unit-stream-bundle-leaf-generalization/design.md` | 已落盘：符号表/语义/测试载体/复跑命令（本 plan 必须逐条对齐） |
| `docs/architecture/21-stream-bundle-leaf-design.md` | 仅 §2 `CXX_STANDARD 17` 行、§3.1 分层真源口径、文末 follow-up 指针段 |
| `AGENTS.md` | STRUCTURE `src/` 行补首例私有 `.hh` 豁免 1 行 |
| `include/AGENTS.md` | 文件表仅新增 5 个公共头行（不扩白名单） |

---

### Task 1: 接口 Bundle/通道公共头 + 测试载体接线（AC-1/2/3/7 基础）

**Files:**
- Create: `include/tlm_unit/interface_bundle.hh`
- Create: `include/tlm_unit/interface_channel.hh`
- Create: `test/test_stream_bundle_reg_block.cc`（先落 layout/channel 节）
- Modify: `test/CMakeLists.txt`
- Modify: `src/CMakeLists.txt`（仅 `cpptlm_stream_bundle_leaf` 标准声明 `cxx_std_17`→`cxx_std_23` + 注释；新源在 Task 2 加）

- [ ] **Step 1: Write the failing test（layout/channel/View/fire 真值表/负控）**

在 `test/test_stream_bundle_reg_block.cc` 建文件并包含 design §10 的编译期断言与用例：
- `payload_layout<bundles::MemMappedRdReqBundle>()` golden `(addr0/32,opcode32/4,size36/3,len39/8,burst47/2,id49/4; total 53)` + `total_bits < sizeof(payload)*8`（`sizeof=48B`）；
- 测试内 `NestedPayload`（`ch_uint<3> a; struct { ch_bool flag; ch_uint<5> b; } inner; ch_uint<2> tail;`）golden `a 0/3, inner.flag 3/1, inner.b 4/5, tail 9/2; total 11`，特化 `PayloadTraits`；`AppendedPayload` 尾部追加字段断言前缀不变且 `total_bits` 增大；
- 负控：篡改 golden 偏移、交换 field 副本喂 `payload_layout_matches` 必须 `false`；
- `InterfaceView` 5 通道 `Dir`、`RoleView` 不改 `Dir`、`flip_view(flip_view(v))` 类型恒等且 payload golden 不变；`fire()` 四行真值表（`valid/ready` 00/01/10/11）与 one-hot 下标对位；`std::is_same_v` 精确访问器返回类型；
- `ResetPolicyTraits` 静态断言：`RootRstNActiveLow::drives_root_rst_n==true`、`NoRootReset==false`。

Run: `./build.sh --jobs 4`（若尚未接线则先按 Step 3 的 CMake 接线后再跑）
Expected: 编译失败 — `interface_bundle.hh`/`interface_channel.hh` 尚不存在。

- [ ] **Step 2: Run test to verify it fails**

Run: `cmake --build build --target cpptlm_stream_bundle_reg_block_tests -j"$($HOME/.config/opencode/scripts/build-budget.sh)" 2>&1 | tail -20`
Expected: FAIL — 头文件缺失 / 符号未定义。

- [ ] **Step 3: Implement minimal headers + CMake 接线**

按 design §4.1/§4.2 实现 `interface_bundle.hh`（`PayloadTraits` 主模板无定义；`payload_layout<T>()` 递归 `std::array<char,64>` 路径；编译期类型/数量/路径 static_assert；`PayloadFieldLayout`/`PayloadLayout` POD 断言）与 `interface_channel.hh`（`Dir`/`Role`/`ChannelDesc`/`InterfaceView`/`FlipView`/`flip_view`/`RoleView`/`SidebandSpec`/`ResetPolicy`+traits+`DeviceResetPolicy`）。仅在两个头里放 design 锁定符号，不提前加 RegBlock 符号。

`test/CMakeLists.txt`：在 `add_executable(cpptlm_stream_bundle_reg_block_tests ...)` 前确保 `list(REMOVE_ITEM TEST_SOURCES "${CMAKE_CURRENT_SOURCE_DIR}/test_stream_bundle_reg_block.cc")` 位于 `add_executable(cpptlm_tests ...)` 之前；加 target/link（`cpptlm_core` + `cpptlm_stream_bundle_leaf`，ON 时 `cpptlm_mem_mapped_cpphdl_bridge`）与 `add_test(NAME stream_bundle_reg_block ...)`（T2 起链接 `cpptlm_core` 仍可用）。

`src/CMakeLists.txt`：`target_compile_features(cpptlm_stream_bundle_leaf PUBLIC cxx_std_23)` 与注释同步（暂不改源列表）。

- [ ] **Step 4: Run tests to verify pass**

Run: `cmake -S . -B build -DCMAKE_BUILD_TYPE=Release && nice -n 10 cmake --build build --target cpptlm_stream_bundle_reg_block_tests -j"$($HOME/.config/opencode/scripts/build-budget.sh)" && ./build/bin/cpptlm_stream_bundle_reg_block_tests "[stream_bundle][reg_block]" -r compact`
Expected: PASS（layout/channel 用例）。

- [ ] **Step 5: C++23 双探针 + C++17 原 5 头探针 + 提交**

按 design §10 C1/C2/C3 在 `/tmp/opencode/regblock_probe/` 生成探针并逐头跑通（C2 无 CppHDL/`core/module_factory.hh`/路径段末尾 `print` 依赖）；C3 原 5 头 `-std=c++17 -fsyntax-only` 全过。`git add` 后单独 `git commit`（工具层验证门；不 push）。

---

### Task 2: RegBlock 纯 C++ 表/头 + L3/工厂骨架 + params 契约（AC-1/5 静态面）

**Files:**
- Create: `include/tlm_unit/mem_mapped_reg_block_spec.hh`
- Create: `include/tlm_unit/mem_mapped_reg_block_leaf.hh`
- Create: `include/tlm_unit/mem_mapped_reg_block_backend.hh`
- Create: `src/tlm_unit/mem_mapped_reg_block_leaf.cc`（工厂/params/L3 骨架 + behavioral 初版待 T3 完整）
- Modify: `src/CMakeLists.txt`（OFF 库加 `tlm_unit/mem_mapped_reg_block_leaf.cc`）

- [ ] **Step 1: Write failing tests（spec 表 + params 9 步 + leaf API）**

在 `test/test_stream_bundle_reg_block.cc` 增加 `[params]`/`[leaf_api]` 节：
- `kMemMappedRegBlockTable` window `0x10000000/0x1000`、6 项逐字段值、access 编码 0/1/2；
- `MemMappedRegBlockLeaf`：`get_module_type()=="MemMappedRegBlockLeaf"`、`num_ports()==1 && active_port_count()==1`、`set_stream_adapter(nullptr)` 不抛/非空抛 `runtime_error`、`!ChStreamAdapterFactory::get().knows("MemMappedRegBlockLeaf")`、`!hasPortManager()`；
- `has_mem_mapped_reg_block_backend("behavioral")==true`、未知 kind `false`、OFF 时 `"cpphdl"` `false` 且 `create_...("cpphdl")==nullptr`；`set_config({"backend":"cpphdl"})` 抛 `cpptlm::ParamValidationError`（OFF）；
- params 负例：非 object（null/array/scalar）、非字符串 backend、9 保留键、未知键、非法 kind；同 kind 两次 `set_config` 幂等；异 kind tick 后抛且旧实例可继续跑；未 tick 异 kind 替换。
- `ModuleFactory::registerObject<MemMappedRegBlockLeaf>` + RAII `unregisterObject` + `EventQueue` 栈序 + JSON `connections: []` 装配成功；外部 `build/bin/cpptlm_sim --list-types` 不含新叶型。

Run: `cmake --build build --target cpptlm_stream_bundle_reg_block_tests -j"$($HOME/.config/opencode/scripts/build-budget.sh)"`
Expected: FAIL —— RegBlock 头/target 源缺失。

- [ ] **Step 2: Run test to verify it fails**

同上（记录编译错误为红）。

- [ ] **Step 3: Implement headers + skeleton/factory/params**

按 design §4.3/§4.4/§4.5 落 3 个头：
- `mem_mapped_reg_block_spec.hh`：`RegBlockAccess`/`RegBlockSpecEntry`/`MemMappedRegBlockTable`/`kMemMappedRegBlockTable`/window 常量 + 表合法性 static_assert；
- `mem_mapped_reg_block_leaf.hh`：`MemMappedRegBlockInterface`（5 `ChannelDesc`）、`kMemMappedRegBlockSidebandSpecs` 6 项固定 `Dir::In`、5 个 `PayloadTraits` 特化（字段序同 canonical；`RdBeat`/`WrBeat`/`WrResp` 全字段）、`RegBlockSidebandSnapshot`、`MemMappedRegBlockLeaf` 类（构造/析构 out-of-line、`tick`、`on_config_loaded`、`sideband_snapshot`/`set_sideband_snapshot`、`reset_leaf_state`/`reset_backend`、`reset_policy`、`business_ticks_`）；
- `mem_mapped_reg_block_backend.hh`：非模板接口 + 两工厂声明。
- `src/tlm_unit/mem_mapped_reg_block_leaf.cc`：L3 实现 + 9 步 `on_config_loaded`（复用 RAM 首刀同形逻辑，改造类型/工厂名）+ `has/create`（`_cpphdl` 仅宏定义时）+ `add_test`/CMake 接线；`BehavioralBackend` 此处可先落最小占位（不实现完整语义），T3 补全。
- `src/CMakeLists.txt`：OFF 库源列表加 `tlm_unit/mem_mapped_reg_block_leaf.cc`。

Run: `cmake -S . -B build -DCMAKE_BUILD_TYPE=Release && nice -n 10 cmake --build build --target cpptlm_stream_bundle_reg_block_tests -j"$($HOME/.config/opencode/scripts/build-budget.sh)"`

- [ ] **Step 4: Run tests to verify pass**

Run: `./build/bin/cpptlm_stream_bundle_reg_block_tests "[params],[leaf_api]" -r compact`（或按 `[stream_bundle][reg_block]` 全跑）
Expected: PASS —— 所有 params/leaf_api 断言绿。

- [ ] **Step 5: 外部 list-types 与提交**

Run: `./build/bin/cpptlm_sim --list-types | grep -c 'MemMappedRegBlockLeaf'` ⇒ 期望 `0`。检查 `git diff --name-only` 只含白名单文件；`git add`/单独 `git commit`（不 push）。

---

### Task 3: 独立参考模型 + behavioral 完整语义（OFF，AC-3/5 主体）

**Files:**
- Modify: `src/tlm_unit/mem_mapped_reg_block_leaf.cc`
- Modify: `test/test_stream_bundle_reg_block.cc`

- [ ] **Step 1: Write failing tests（RegBlockRefModel + 全语义矩阵 + 背压/复位/SE）**

在测试 TU 实现 `RegBlockRefModel`（只读 `kMemMappedRegBlockTable`，独立 7 态 FSM + 6 寄存器 + SE 寄存器；不复用生产代码）。增加 `[backend]` 用例：
- 逐拍比对：5 流 `{valid,ready}`、`valid==1` 全 payload、全部 6 root sideband（含 `valid==0` 拍 `addr/count` 保持）；
- 合法读/写 golden；RO 写保持原值回 `Okay`；`size=2` 恒要求；绝对地址；
- 非法读逐成因（窗口外/未对齐/无命中/坏 opcode/坏 size/坏 len/坏 burst；`len=0` ⇒ 1 拍、`len>0` ⇒ `len+1` 拍，仅末拍 `last=1`、`data=0`、`corrupt=0`、id 截断回显）；
- 非法写地址/坏字段 ⇒ `WrErrDrain` 排空到 `last` 后 `SlaveErr` 且无 SE；`WrBeat` 中 `!last` ⇒ `bad_last` 排空不提交；
- RW 字节道合并 + width mask；W1C 仅清 `wstrb` 使能且 data=1 位；`wstrb=0` 写无 SE 且回 `Okay`；SE 晚 1 拍、无事件拍 addr/count 保持、读写 count 各自累计；
- 背压：`valid && !ready` ≥2 拍保持 valid+payload 不变，恢复 ready 恰好交付一次（rd_beat/wr_resp）；复位 ≥3 种中间态（Rd/WrBeat/WrResp/RdErr/WrErrDrain 选 3）+ ≥10 拍无残留/幽灵 beat/SE 清零、寄存器恢复 `reset & mask(width)`；
- 覆盖计数表（design §6.4 逐项）与对拍器负控（翻快照/错算参考模型必报不一致）；
- `sideband_snapshot()` 与 `last_beat()` 同拍前采样、`do_reset()` 后清零且下一拍才更新、`valid==0` 拍保持值比对；夹具在 `step()` 前后逐字段断言环境拥有字段未被改写；
- `[channel]` 补充对冻结 L2 5 流 `FlowSlot::fire()`/`LastBeat` 与 `kStreamSpecs` 的 `std::is_same_v` 精确访问器类型断言、包含/不含 `last` 字段 payload 一致生成 `{valid,ready,payload}` 快照；`InterfaceView` variadic 仅元数据（`channel_count=5`，无槽容器）。

Run: `./build/bin/cpptlm_stream_bundle_reg_block_tests "[backend],[channel]" -r compact`
Expected: FAIL（behavioral 占位未实现语义/参考模型比对失败）。

- [ ] **Step 2: Run test to verify it fails**

同上并记录失败模式（行为不匹配）。

- [ ] **Step 3: Implement behavioral backend full semantics**

按 design §6.2 实现 `BehavioralBackend`（7 态 FSM、两段 comb/advance_edge、显式截断、合法性、读写路径、RO/RW/W1C、SE 晚 1 拍/保持/count、复位恢复、backpressure 状态保持）；L3 `tick()` 调 `backend_->step(*this)` 一次 + `business_ticks_++`；`reset_leaf_state()` 调基类并清 `sideband_snapshot_`；`reset_backend()` 调 `backend_->reset()`。保持 OFF 无 CppHDL 依赖。

- [ ] **Step 4: Run tests to verify pass**

Run: `nice -n 10 cmake --build build --target cpptlm_stream_bundle_reg_block_tests -j"$($HOME/.config/opencode/scripts/build-budget.sh)" && ./build/bin/cpptlm_stream_bundle_reg_block_tests "[stream_bundle][reg_block]" -r compact`
Expected: OFF 全部 PASS；确认 `has("cpphdl")==false`。

- [ ] **Step 5: 既有首刀回归 + 提交**

Run: `./build/bin/cpptlm_stream_bundle_tests "[stream_bundle][mem_mapped]" -r compact` 期望全 PASS（首刀零回归）。`git add`/单独 `git commit`（不 push）。

---

### Task 4: 桥帮助头 + fail-closed 探针/静态检查/复位策略（AC-4 基础设施）

**Files:**
- Create: `src/tlm_unit/cpphdl_bridge_helpers.hh`
- Modify: `test/test_stream_bundle_reg_block.cc`（ResetPolicy static_assert + 文档化命令，不新增 tracked 探针文件）

- [ ] **Step 1: Write failing probes/checks（运行时生成，不增 tracked 文件）**

在 `/tmp/opencode/regblock_probe/` 生成：
1. 编译负例 TU（include `cpphdl_bridge_helpers.hh` + CppHDL 头）：
   - 期望宽 ≠ 端口 `ch_width_v` ⇒ 诊断含 `cpphdl_bridge: port width mismatch`；
   - >64-bit（`ExpectedBits=65` 或 `ch_uint<65>`）⇒ 含 `cpphdl_bridge: port width exceeds 64 bits`；
   - `ch_out` 传 `drive_input` ⇒ 含 `cpphdl_bridge: output port passed to input helper`；
   - 正向对照 TU（正确宽调用 + 4-bit 脏值 `0x1F`/`0x10`）必须编译通过。
2. 静态禁词脚本（design §10 C6）：正则扫新增桥 `.cc` + `cpphdl_bridge_helpers.hh` 的 `Simulator::reset`/`set_value`/`set_bundle_value`/`get_bundle_value`/`serialize`/`deserialize`/`ch_cpu_pack`/`ch_cpu_unpack`；正对照字符串（`simulator_->reset(`、`set_value (0)`）必命中。
3. 在测试 TU 增加 `ResetPolicy` 类型 `static_assert`（`DeviceResetPolicy<DummyRoot>` true / `DummyNoRoot` false）与 `mask_to_width` 边界断言（0/1/4/32/63/64 位；脏高位截断）。

Run: 编译负例（预期因头缺失失败）/测试（预期失败）。

- [ ] **Step 2: Run probes to verify red**

执行生成的探针脚本并确认当前红（头缺失/符号缺失）。

- [ ] **Step 3: Implement `cpphdl_bridge_helpers.hh`**

按 design §5 实现 inline/template：`drive_input(ch_in)`（>64/宽度 static_assert、显式掩码、`set_input_value`）、`drive_input(ch_out)` static_assert 诊断、`sample_output`、`verify_bound_input/output`（`impl()`/`size()`/`data_map()` 归属+bitwidth 自检，失败 `throw std::runtime_error("cpphdl_bridge: port is not registered in simulator data_map")`）、`mask_to_width`；无任何禁词（注释也不写）。头为 header-only；不加入公共 `include/`。

- [ ] **Step 4: Run probes/main tests to verify pass**

重新运行编译负例（三条均命中固定诊断）、正向对照 TU 编译通过并运行脏高位逻辑结果等于截断值；静态禁词检查通过且正对照命中；`cpptlm_stream_bundle_reg_block_tests` OFF 回归通过。

- [ ] **Step 5: 同步设计命令与提交**

将实际探针命令/结果摘要记入任务记录（不新建 tracked 脚本），`git add`/单独 `git commit`（不 push）。

---

### Task 5: ON 真实 `ChMemMappedRegBlock` 桥 + 布局对账 + 三方差分（AC-2/4/5）

**Files:**
- Create: `src/tlm_unit/mem_mapped_reg_block_leaf_cpphdl.cc`
- Modify: `src/CMakeLists.txt`（ON 桥源列表加新桥 `.cc`）
- Modify: `CMakeLists.txt`（ON 必需文件加 `ch-dev/ch_mem_mapped_reg_block.h`）
- Modify: `test/test_stream_bundle_reg_block.cc`（ON 节 + 布局对账静态验证 + ctx 哨兵/生命周期）

- [ ] **Step 1: Write failing ON tests**

增加 ON 分支用例（`has_mem_mapped_reg_block_backend("cpphdl")` 判构建）：
- ON：`has("cpphdl")==true`、`create("cpphdl")!=nullptr && kind()=="cpphdl"`；
- cpphdl 对 `RegBlockRefModel` 逐拍比对、behavioral ↔ cpphdl 逐拍差分；覆盖计数表非空（逐项阈值）与对拍器负控；
- `MemMappedRegBlockBackend` 非模板/精确 `step(MemMappedRegBlockLeaf&)` 签名 `static_assert`（`&MemMappedRegBlockBackend::step` 类型）；
- `ctx_swap` 生命周期：测试作用域先构造独立非空 `ch::core::context` 哨兵并由外层 `ctx_swap` 全程持有（`ctx0=&哨兵`），在 ON 分支构造 ≥2 个含 cpphdl backend 的叶实例并**非 LIFO**析构；每次析构后断言 `ch::core::ctx_curr_ == ctx0`（去析构 `ctx_swap` 变异必红）且存活实例继续正确（用测试专用 TU 内的 CppHDL 头只出现在桥 target；测试 TU 不 include CppHDL 头——通过 `MemMappedRegBlockLeaf` 对外接口验证生命周期）；
- 脏高位输入用例：TLM `ch_uint<4>::write(0x1F)`/`0x10` 驱动，断言端口逻辑效果=截断值，Debug 不 assert 中止；
- 复位 ≥3 中间态 + ≥10 拍无残留；仅手动 `tick()`。

Run: `BUILD_DIR=build-on` 配置/构建前预期链接/符号失败（桥 `.cc` 未建）。

- [ ] **Step 2: Run test to verify red**

按 ON 配置构建（`CPPTLM_WITH_MEM_MAPPED_CPPHDL_BRIDGE=ON -DCPPHDL_ROOT=/workspace/main/CppHDL` 在独立 `build-on` 目录）并确认失败。

- [ ] **Step 3: Implement bridge + layout reconciliation + CMake**

按 design §6.3/§7.2 实现 `mem_mapped_reg_block_leaf_cpphdl.cc`：
- `MemMappedRegBlockTestSpec` 别名 + `constexpr`/`static_assert` 与 `kMemMappedRegBlockTable` 逐项对账；`RegBlockDeviceT = ch::ch_device<ch::ch_dev::ChMemMappedRegBlock<32,4,32,4,MemMappedRegBlockTestSpec>>`；
- `Impl` 成员 `device_` 在前、`simulator_` 在后；构造/析构 `ctx_swap`；构造期 `Ports` 从 `device_.io()` 绑定并 `verify_bound_*` 全部输入/输出/6 sideband；`do_reset_sequence()` 1+1 拍；`step()` 固定 6 步（drive→eval_combinational→sample/LastBeat/sideband→tick 1 次→不清槽），`sideband_snapshot` 与 `last_beat` 同拍前采样；
- `consteval` 递归 `get_bundle_layout` 扁平化，对 TLM 5 个 `PayloadTraits` 布局逐项 `static_assert` 对账（含桥内测试专用 CppHDL 嵌套 Bundle 验证 `parent.child` 路径/偏移/叶数/总宽）；附加 `get_bundle_width` 53/41/53/37/8 断言；负控比较器证明字段互换/偏移篡改不匹配；
- 工厂外部函数 `create_mem_mapped_reg_block_cpphdl_backend()`；CMake 源列表与根 ON 存在性检查追加。

- [ ] **Step 4: Run ON tests to verify pass**

Run: `cmake -S . -B build-on -DCMAKE_BUILD_TYPE=Release -DCPPTLM_WITH_MEM_MAPPED_CPPHDL_BRIDGE=ON -DCPPHDL_ROOT=/workspace/main/CppHDL && nice -n 10 cmake --build build-on --target cpptlm_stream_bundle_reg_block_tests -j"$($HOME/.config/opencode/scripts/build-budget.sh)" && ./build-on/bin/cpptlm_stream_bundle_reg_block_tests "[stream_bundle][reg_block]" -r compact`
Expected: ON 全 PASS（含三方差分与覆盖计数）。

- [ ] **Step 5: ON 负例（无效 CPPHDL_ROOT）+ 首刀 ON 回归 + 提交**

独立构建目录验证 `CPPTLM_WITH_MEM_MAPPED_CPPHDL_BRIDGE=ON -DCPPHDL_ROOT=/nonexistent` ⇒ `FATAL_ERROR`（含 `ch_mem_mapped_reg_block.h` 检查）；在 `build-on` 跑 `cpptlm_stream_bundle_tests "[stream_bundle][mem_mapped]"` 全绿；`git add`/单独 `git commit`（不 push）。

---

### Task 6: D2 canonical 对齐 + doc21 §3.1 + 首刀零回归（AC-6）

**Files:**
- Modify: `src/tlm_unit/mem_mapped_ram_leaf_cpphdl.cc`（仅匿名 namespace 追加断言块）
- Modify: `docs/architecture/21-stream-bundle-leaf-design.md`（仅 §2 行/§3.1/文末 follow-up 段）
- Modify: `test/test_stream_bundle_reg_block.cc`（`[d2]` 说明性用例或不新增运行时逻辑，靠编译断言）

- [ ] **Step 1: Check baseline hashes & record failing coverage**

确认 `mem_mapped_ram_leaf_cpphdl.cc` 当前 sha256 与 `baseline-snapshot.md` 一致；确认现有断言缺 4 个 Resp 与未建模/字段布局断言（设计 §8 清单）。

- [ ] **Step 2: Add D2 assertions (red → green via ON build)**

在 `mem_mapped_ram_leaf_cpphdl.cc` 匿名 namespace 末尾追加 design §8 全部 `static_assert`（10 个已建模编码、未建模 opcode/burst 冲突自由、保留范围、5 流 `get_bundle_width`/`get_field_offset` 字段布局；不用 `sizeof`/`offsetof`）。先以故意错误值验证断言能触发编译失败（临时改后还原），再正式落盘。确认除追加块外 `git diff` 无其他行改动（对基线 hash 比对）。

- [ ] **Step 3: Update doc21 §3.1 分层真源口径 + §2 标准行 + follow-up 指针**

仅按 design §8 文案改 doc21 §3.1（协议宽度/编码真源在 CppHDL `fields.h`；TLM 为本地镜像由桥 `.cc` 全量 `static_assert` 对账；7 实例参数为 D26-1 契约）；§2 `CXX_STANDARD 17` 行改 `CXX_STANDARD 23`（若表述为 target 标准声明，注明原 5 头 C++17 探针保留）；文末追加指向 ADR-X.27/本 change 的 follow-up 指针段。确认 `ADR-X.26` 正文/V26 区段零 diff（既有 SU 保留）。

- [ ] **Step 4: Run OFF/ON build + existing regressions**

Run: OFF + ON 构建；`./build/bin/cpptlm_stream_bundle_tests "[stream_bundle][mem_mapped]" -r compact`（OFF）与 `./build-on/bin/cpptlm_stream_bundle_tests ...`（ON）全 PASS；`./build/bin/cpptlm_stream_bundle_reg_block_tests "[stream_bundle][reg_block]"` OFF 全 PASS。验证 D2 断言块在 ON 编译被实际实例化（编译通过即证明）。

- [ ] **Step 5: 白名单机判 + 提交**

运行 design §3.2 的 `git diff --name-only <P0 base>` + `git ls-files --others --exclude-standard` 核对只含 D27-5 允许项；冻结文件 sha256 与 `baseline-snapshot.md` 一致；`git add`/单独 `git commit`（不 push）。

---

### Task 7: 文档同步/全量闸/ASan/最终验收（AC-8）

**Files:**
- Modify: `AGENTS.md`（STRUCTURE `src/` 行 1 行说明）
- Modify: `include/AGENTS.md`（文件表 5 行新增）
- Verify: 其余文档闸与全量测试

- [ ] **Step 1: Write docs rows**

- 根 `AGENTS.md` STRUCTURE `src/` 行补「`src/tlm_unit/cpphdl_bridge_helpers.hh` 首例私有 `.hh` 豁免（仅 ON 桥 CppHDL 类型隔离）」；
- `include/AGENTS.md` 文件表在既有 `tlm_unit/*` 行后新增 5 行（`interface_bundle.hh`、`interface_channel.hh`、`mem_mapped_reg_block_spec.hh`、`mem_mapped_reg_block_leaf.hh`、`mem_mapped_reg_block_backend.hh`，每行简短职责）；不触及其他行/头部历史陈述（known doc debt 留 architect）。

- [ ] **Step 2: Run docs/agent gates**

Run（期望全绿）:
```bash
python3 scripts/docs/gen_adr_index.py --check
bash scripts/test/docs_adr_index_check.sh
bash scripts/test/docs_sync_check.sh --strict
python3 scripts/test/agents_md_lint.py --all --strict
bash scripts/test/docs_index_consistency_check.sh
python3 scripts/test/adr_pointer_resolution_check.py
bash scripts/test/docs_adr_revision_check.sh
openspec validate cpptlm-tlm-unit-stream-bundle-leaf-generalization --strict
```
Expected: 全部 PASS；若 `include/AGENTS.md` 体量超限则删减新增行措辞（硬上限 10240 B）。

- [ ] **Step 3: Run OFF full ctest + C++23/C++17 probes + link smoke**

Run：
- `cmake -S . -B build -DCMAKE_BUILD_TYPE=Release && nice -n 10 cmake --build build -j"$($HOME/.config/opencode/scripts/build-budget.sh)"`
- `nice -n 10 ctest --test-dir build --output-on-failure -j"$($HOME/.config/opencode/scripts/build-budget.sh)"`（对比 `baseline-snapshot.md` 的 6 项既有失败集，要求**新增失败=0**；expect `stream_bundle_reg_block` 在新增通过集，既有 6 项仍红且不归因）
- design §10 C1/C2/C3 探针 + C4 外部链接 smoke（临时 TU include 5 新头、显式链接 `build/lib/libcpptlm_stream_bundle_leaf.a` + `cpptlm_core.a`，退出 0）
- C5 编译负例 + C6 静态禁词检查（含正对照）
Expected: 新增用例全绿、基线失败集之外 0 新增失败、探针/负例/静态检查全符合。

- [ ] **Step 4: Run ASan ON configuration**

Run：
```bash
cmake -S . -B build-asan -DCMAKE_BUILD_TYPE=Debug -DUSE_ASAN=ON \
  -DCPPTLM_WITH_MEM_MAPPED_CPPHDL_BRIDGE=ON -DCPPHDL_ROOT=/workspace/main/CppHDL
nice -n 10 cmake --build build-asan --target cpptlm_stream_bundle_reg_block_tests cpptlm_stream_bundle_tests -j"$($HOME/.config/opencode/scripts/build-budget.sh)"
./build-asan/bin/cpptlm_stream_bundle_reg_block_tests "[stream_bundle][reg_block]" -r compact
./build-asan/bin/cpptlm_stream_bundle_tests "[stream_bundle][mem_mapped]" -r compact
```
Expected: 两个二进制在本 change 用例上无新增 ASan/泄漏（若 LLVM/CppHDL 非插桩库有既有泄漏，先跑干净基线对照并在报告记录 LSan 抑制，确保新增=0）。Debug 脏高位用例不 assert 中止。

- [ ] **Step 5: Final regression + leftover sweep + commit**

- 遗留清扫：全 change diff 内 `grep -RnE 'TODO|FIXME|\.disabled'`（新增/修改行零命中）；确认无临时调试日志/被 skip 测试/未替换 mock/临时 fallback；确认未实现 backlog 候选 1~5 的任何符号/头/CMake 项。
- `git status --short` 只看白名单；冻结目录/文件 diff 为空（对照 baseline sha256）。
- `git add`/单独 `git commit`（不 push；push 等用户确认）。记录全部验证输出摘要交 P2.5/verifier。
