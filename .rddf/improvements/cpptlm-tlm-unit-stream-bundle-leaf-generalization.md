---
name: cpptlm-tlm-unit-stream-bundle-leaf-generalization
priority: P2
phase: phase-1
category: core-impl
type: feature
状态: "✅ **已完成并归档**（2026-12-30 归档） · 原记录：✅ 已批准（2026-12-30 user 批准方案 A + 要求登记后续候选 · metis 1 轮已回填 · 待 rdd-builder P0 生成 proposal）"
主题: 通用基础架构 (事务/错误/复位/拓扑/metrics) v1.2 治理完成
依赖: [ADR-X.27, ADR-X.26, ADR-X.25, ADR-X.20, ADR-X.21, docs/architecture/21-stream-bundle-leaf-design.md]
来源: "ADR-X.27（Proposed · oracle APPROVE + critic APPROVE · 0 BLOCKER · `.rddf/reviews/ADR-X.27.md`）· ADR-X.26 D26-8(d) 移交 · 用户 2026-12-29/30 拍板 A/B1/C2/D2 与方案 A"
生成时间: 2026-12-30
roadmap_ref:
  project_id: 通用基础架构 (事务/错误/复位/拓扑/metrics) v1.2 治理完成
  phase: phase-1
---

# cpptlm-tlm-unit-stream-bundle-leaf-generalization

**主题**: 通用基础架构 (事务/错误/复位/拓扑/metrics) v1.2 治理完成

## 架构依据

- **决策真源**：`docs/adr/ADR-X.27-business-interface-bundle-and-cpphdl-bridge.md`（Proposed · 2026-12-30 · oracle → critic 双审 APPROVE · 0 BLOCKER · 审稿记录 `.rddf/reviews/ADR-X.27.md`）。本提案落实 D27-1~D27-5 与 V27-1~V27-8。
- **承接依据**：`ADR-X.26` D26-8(d) 已由 ADR-X.27 承接（`ADR-X.26` 2026-12-30 `## Status Update`）；D26-7 中 `cpptlm_stream_bundle_leaf` target 的标准声明 scoped 更新为 `cxx_std_23`（`PUBLIC`），V26-2 原 5 个 MemMapped 公共头 C++17 探针义务不变。首刀 change `cpptlm-tlm-unit-stream-bundle-leaf` 已归档，本提案以首刀零回归为前提。
- **边界依据**：业务接口 Bundle 仅在 `StreamBundleLeaf` 叶层/壳内使用，不出 `TlmUnit`、不跨 Packet 平面（`ADR-X.20` D2/D9、`ADR-X.21` D3b、`ADR-X.25` D25-1/D25-6 保持有效）；本文所述业务接口 Bundle 区别于 `ADR-CEP-19` 的 `CohIfBundle`。
- **候选判据**：`docs/architecture/21-stream-bundle-leaf-design.md` §9.1 `EXT-AC-1~6`（实际行 234/237；ADR-X.27 中 `doc21:233` 为行号偏差，以实际内容为准；不引用已废止的 `GAC-1~10`）；CppHDL `ADR-042 Decision 5`（CppHDL@7360bdd7，顶层 `__io` 叶子为 `ch_in/ch_out`，不以 Bundle 对象作 IO）。
- **用户已拍板**：A（逐通道 `Dir` 为方向/单写者唯一真源，`Role` 仅编译期视图；根 sideband 不翻转/不计 `fire`；禁止按端口类名推断方向）；B1（第二真实组件 `ChMemMappedRegBlock`）；C2（新公共接口头统一 C++23 探针；`cpptlm_stream_bundle_leaf` `cxx_std_17`→`cxx_std_23`；原 5 头 C++17 探针保留）；D2（canonical 对齐并入本 change 首里程碑，不改 5 个既有 `MemMapped*Bundle` struct 字段布局）。
- **消费者与字段表落点**：`MemMappedRegBlockLeaf` 通过 `interface_channel.hh` 暴露其 5 流编译期接口视图，并与冻结 `MemMappedSlaveLeafBase::kStreamSpecs` 对齐（不改 L2 头/槽）；5 个既有 `MemMapped*Bundle` 的显式字段描述表定义在 `mem_mapped_reg_block_leaf.hh`（引用冻结 `mem_mapped_bundles_tlm.hh`，不改该头），ON 桥 `.cc` 用该表对账 CppHDL canonical 扁平 Bundle（`ch::interconnect::canonical::MemMappedRdReq<32,4>` 等）以及桥内测试专用嵌套 Bundle 类型；测试合成 payload 用于验证嵌套/异构/方向视图。具体符号/签名由 change `design.md` 统一锁定，不得新增白名单外头文件。
- **无 spec delta（显式声明）**：本提案不声明 `**delta**`；沿用首刀先例，契约以 ADR-X.27 + `docs/architecture/21-stream-bundle-leaf-design.md` 为准。P0 按 opt-in 跳过 delta；若 `openspec validate --strict` 要求，再按正式流程处理，不伪造 delta。
- **归属**：pure 单 change 改进，沿用 phase-1（`通用基础架构 ...` 主题），不新立 objective。

## 范围

**In Scope（方案 A 首里程碑，严格按 ADR-X.27 D27-5 与 V27-1~V27-8）**：

1. **业务接口 Bundle 三层契约**：新增 `include/tlm_unit/interface_bundle.hh`、`include/tlm_unit/interface_channel.hh`；POD payload Bundle（仅 `ch_uint<W>`/`ch_bool`/嵌套 payload，`is_trivially_copyable && is_standard_layout`）+ 显式编译期字段描述表（字段名/`string_view` + 成员指针，递归拼接 `parent.child`）+ 编译期 `Dir`/`Role` 接口视图 + wire 位布局契约（顺序/偏移/宽度/总宽，独立于 `sizeof`）；不引入运行期端口描述符/`std::any`/字符串键表。
2. **桥帮助层与第二真实组件（B1）**：新增 `src/tlm_unit/cpphdl_bridge_helpers.hh`（仅 ON 桥私有头；CppHDL 类型隔离）、`include/tlm_unit/mem_mapped_reg_block_leaf.hh`、`include/tlm_unit/mem_mapped_reg_block_backend.hh`、`include/tlm_unit/mem_mapped_reg_block_spec.hh`；实现 `MemMappedRegBlockLeaf`（复用冻结 `MemMappedSlaveLeafBase`，持有 `ResetPolicy` 与 root sideband 观测面，侧带快照访问器独立命名如 `sideband_snapshot()`，与 `last_beat()` 同拍前采样相位、`do_reset()` 后清零快照直到下一拍、记录 `valid` 与 `addr/count` 保持值）、**非模板** `MemMappedRegBlockBackend`（`kind()`/`reset()`/`step(MemMappedRegBlockLeaf&)`）、`has_mem_mapped_reg_block_backend`/`create_mem_mapped_reg_block_backend` 工厂及 `MemMappedRegBlockBackend` 的 behavioral 实现；`params.backend` fail-closed（非 object/非字符串/未知键/非法 kind 抛 `ParamValidationError`；仅接受 `backend` 键；默认 behavioral；OFF 时 `"cpphdl"` 拒绝、`create_...("cpphdl")` 返回 `nullptr`；ON 时 `"cpphdl"` 可用；同 kind 幂等；design 须写明是否沿用首刀保留键语义）；ON 时用真实 `ch::ch_device<ch::ch_dev::ChMemMappedRegBlock<32,4,32,4, MemMappedRegBlockTestSpec>>`。参考模型（`kMemMappedRegBlockTable`）为 oracle：OFF 的 behavioral 后端、ON 的 behavioral 与 cpphdl 后端分别对参考模型逐拍比对，ON 另做 behavioral ↔ cpphdl 逐拍差分；设计需明确三者关系。
3. **纯 C++ 表与桥私有 CppHDL Spec 双名分置**：`mem_mapped_reg_block_spec.hh` 只放纯 C++23 无 CppHDL 类型的 `MemMappedRegBlockTable`/`kMemMappedRegBlockTable`（window base `0x1000'0000`、size `0x1000`、6 项：`(0x00,32,0x11111111,RW)`、`(0x04,32,0x5,RO)`、`(0x08,32,0xF,W1C)`、`(0x0C,32,0,RW,read_se=true)`、`(0x10,32,0,RW,write_se=true)`、`(0x14,8,0xFF,RW)`）；`MemMappedRegBlockTestSpec` 作为 CppHDL `ChRegSpec` 别名只在桥私有 `.cc` 定义；桥内 `consteval`/`static_assert` 对账 `window`、`tuple_size_v`、各属性与 `static_cast<unsigned>(E::access)`。
4. **D2 canonical 对齐（并入首里程碑）**：在冻结的 `src/tlm_unit/mem_mapped_ram_leaf_cpphdl.cc` 仅匿名 namespace 追加 `static_assert`/`consteval` 断言块（其余行零 diff），补全 10 个已建模编码值断言（3 `Opcode` + 6 `Resp` + 1 `Burst`，补当前漏掉的 4 个 `Resp`）、未建模 opcode/burst 冲突自由断言；`docs/architecture/21-stream-bundle-leaf-design.md` §3.1 分层真源口径修订；不改 5 个既有 struct 字段布局，不新增 `Opcode`/`Burst` 枚举成员。
5. **C2 C++23 标准与探针**：新 `include/` 公共头分别执行两条独立命令：① `-std=c++23 -fsyntax-only`（不带 `-M`）；② `-std=c++23 -M`（合并续行后匹配，依赖无 CppHDL 路径/`core/module_factory.hh`/路径段末尾 `print`）；实现时把 `cpptlm_stream_bundle_leaf` 的 `cxx_std_17` 改为 `cxx_std_23`；原 5 个 MemMapped 公共头及 C++17 探针保留。
6. **真实组件 E2E、测试与构建接线**：新增 `src/tlm_unit/mem_mapped_reg_block_leaf.cc`、`src/tlm_unit/mem_mapped_reg_block_leaf_cpphdl.cc`、`test/test_stream_bundle_reg_block.cc`；独立可执行文件 `cpptlm_stream_bundle_reg_block_tests`（`catch_amalgamated.cpp` + 显式源，链 `cpptlm_core`/`cpptlm_stream_bundle_leaf`，ON 链桥库；标签 `[stream_bundle][reg_block]`；`test/CMakeLists.txt` 在 `add_executable(cpptlm_tests ...)` 前 `list(REMOVE_ITEM ...)`）；根 `CMakeLists.txt` ON 存在性检查补 `ch_mem_mapped_reg_block.h`；根 `AGENTS.md` STRUCTURE `src/` 行同步 `src/tlm_unit/cpphdl_bridge_helpers.hh` 首例私有 `.hh` 豁免说明。

**Out of Scope（本提案不做；后续候选登记见文末专节）**：

- 通用 variadic 槽模板（如 `StreamLeafBase<N, PayloadT>`）/ 逐通道异构 payload 槽容器；本期不抽公共 variadic 槽模板，`EXT-AC-2` 的 `N=0`/`tuple_size_v`/`extent_v` 子项按 `doc21:234/237` 前提不触发（在 change design 写明理由）。`interface_channel.hh` 允许用 variadic 参数包声明**纯编译期元数据视图**（通道描述符/`Dir`/`Role`/`flip_view`），但**不得**定义槽存储、`StreamLeafBase<N, PayloadT>` 或运行期通道容器（与 ADR-X.27 D27-3③/D26-8(a) 不冲突）。
- 通用 `pack_words/unpack_words`、`layout_id` 手工版本机制、>64-bit multi-word packed 桥接（本期裁决为 ≤64-bit 端口叶桥接；>64 在帮助件编译期拒绝，TLM 侧宽 `ch_uint` 存储不截断）。
- 多接口聚合（`MemMappedFabric`、DCache/ICache `up+down`、接口组组合模型）、proto 族（APB/AXI4-Lite）接入、通用 Stream 族（`ch-cpu` 内部 >64-bit payload 族）。
- JSON `connections[]` 流接线、stream-set adapter、`TlmUnit` 壳装配、`internal_factory`、生产 `param_admission`、`REGISTER_CHSTREAM`/`REGISTER_ALL`。
- 修改已归档首刀 change 的 AC/代码、`ADR-X.26` 正文/V26 区段、共享 CppHDL 仓、5 个既有 `MemMapped*Bundle` struct 字段布局与 `Opcode`/`Burst` 枚举成员集合。
- 不修改 `include/tlm_legacy/**`、`include/core/**`、`include/framework/**`、`src/core/**`、`src/framework/**`、`src/tlm/**` 既有文件；不改冻结 ABI/头；不新增子目录 `AGENTS.md`。

## 关键场景

- **S1 布局契约与 `sizeof` 分离**：GIVEN 含 `ch_uint<W>`/`ch_bool`/嵌套 payload 的非字节对齐样例与 `MemMappedRdReq`，WHEN 计算布局，THEN 逐叶 `(field_path, bit_offset, bit_width, total_bits)` 手推 golden 精确匹配，`MemMappedRdReq` 总宽 53 bit 而 `sizeof=48B`，且 `total_bits < sizeof*8`；ON 桥 `.cc` 递归 `get_bundle_layout` 对账叶数/局部 `name`/拼接 `field_path`/偏移/宽度/总宽全等。
- **S2 方向/槽/单写者**：GIVEN 两个异构 payload（一个含 `last`、一个不含）与 `IN/OUT` 混合，WHEN 验证 `Dir`/`Role` 视图与槽快照，THEN `Dir` 是唯一真源、`flip_view` 互补且布局不变、根 sideband 固定 `Dir` 不翻转不计 `fire`、`fire = valid && ready` 四行真值表与 one-hot 跨通道下标对位成立、环境拥有字段在 `step()` 前后未被改写。
- **S3 桥帮助件 fail-closed**：GIVEN 超宽脏值（如 `ch_uint<4>::write(0x1F)`）、字段期望宽 ≠ 端口 `ch_width_v`、`ch_out` 传给输入帮助件、端口不在 `data_map_` 或跨实例端口，WHEN 编译/构造/驱动，THEN 编译负例带固定诊断子串被拒、Debug/Release 均先显式掩码无 assert 中止、归属自检 `throw std::runtime_error`；非 LIFO 析构后外层哨兵 `ch::core::ctx_curr_ == ctx0`。
- **S4 RegBlock 端到端**：GIVEN 真实 `ChMemMappedRegBlock<32,4,32,4,MemMappedRegBlockTestSpec>` 与 `kMemMappedRegBlockTable` 参考模型，WHEN 读写/背压/违规请求/中间态复位/SE sideband，THEN 逐拍比对全部流与 root sideband（含 `valid=0` 拍 `addr/count` 保持）、RO 写回 `Okay`、`size=2`、绝对地址、W1C `wstrb` 门控、`wstrb=0` 无 SE、SE 晚 1 拍、复位恢复 `E::reset` 且无幽灵 beat；对拍器负控必报不一致。
- **S5 C2/D2/回归**：GIVEN OFF/ON 全构建与冻结文件，WHEN 跑 C++23/C++17 探针、D2 断言、OFF 全量 ctest、ON RegBlock E2E、ASan ON 桥与文档/Agent 闸，THEN 首刀 `[stream_bundle][mem_mapped]` 零回归、`ADR-X.26` 正文/V26 零 diff（仅保留既有 SU）、冻结文件零 diff、无新增 TODO/`.disabled`。

## Why

1. **ADR-X.26 首刀只验证了 MemMapped RAM 单族闭环**：`MemMapped*Bundle` 扁平且与 canonical 耦合，桥 `.cc` 逐字段手写驱动；要承接 CppHDL IP/逻辑模块接入，必须先建立「POD payload + 编译期方向/角色视图 + 独立 wire 位布局」的业务接口 Bundle 契约，并给出正确的桥接驱动边界。
2. **CppHDL Bundle 序列化不能直接作 TLM POD 接口**：`bundle_base` 含虚析构/string/节点指针，`serialize()` 返回需活动 context 的 AST `ch_uint<W>` 且 >64 位字面量被夹断；错误复用会把 CppHDL 运行期依赖、内存 UB 与 OFF 隔离一起破坏。ADR-X.27 已定以布局元数据作编译期契约真源、显式 per-family adapter 作驱动主路线。
3. **不做的代价**：每接一个 IP 继续复制字段表/相位/复位/断言胶水；第二真实组件（带根 `rst_n` 与 `rd_se_*/wr_se_*` sideband 的 `ChMemMappedRegBlock`）无法验证复用与 sideband 契约；D2 的 canonical 常量/布局口径漂移继续靠人工记忆；C++17/C++23 探针口径继续混用。

## What Changes

- **新增公共头**：`include/tlm_unit/interface_bundle.hh`、`include/tlm_unit/interface_channel.hh`、`include/tlm_unit/mem_mapped_reg_block_leaf.hh`、`include/tlm_unit/mem_mapped_reg_block_backend.hh`、`include/tlm_unit/mem_mapped_reg_block_spec.hh`。
- **新增私有桥文件**：`src/tlm_unit/cpphdl_bridge_helpers.hh`（仅 ON 桥 include CppHDL 类型，不进公共头）、`src/tlm_unit/mem_mapped_reg_block_leaf.cc`、`src/tlm_unit/mem_mapped_reg_block_leaf_cpphdl.cc`。
- **新增测试**：`test/test_stream_bundle_reg_block.cc`（标签 `[stream_bundle][reg_block]`；独立 target `cpptlm_stream_bundle_reg_block_tests`）。
- **允许的既有文件修改**：`src/tlm_unit/mem_mapped_ram_leaf_cpphdl.cc`（仅匿名 namespace 追加 D2 断言块，其余零 diff）；`src/CMakeLists.txt`（`cpptlm_stream_bundle_leaf` 标准声明 `cxx_std_17`→`cxx_std_23`、注释同步；**OFF 库 `cpptlm_stream_bundle_leaf` 源列表新增 `tlm_unit/mem_mapped_reg_block_leaf.cc`**；ON 桥 target 源列表新增 `tlm_unit/mem_mapped_reg_block_leaf_cpphdl.cc`）；根 `CMakeLists.txt`（ON 存在性检查补 `ch_mem_mapped_reg_block.h`）；`test/CMakeLists.txt`（`list(REMOVE_ITEM ...)`、新独立可执行文件与 `add_test`）；`docs/architecture/21-stream-bundle-leaf-design.md`（仅 §2 `CXX_STANDARD 17` 行、§3.1 分层真源口径、追加 follow-up 指针段）；根 `AGENTS.md`（仅 STRUCTURE `src/` 行及同约定处的私有头豁免注记）；`include/AGENTS.md`（仅文件表新增行；头部「C++17」「`src/` 仅 `.cc`」历史陈述与根 `AGENTS.md` 第 41 行一致性列为 known doc debt，交 architect 后续处理，不在本 change 扩大白名单）。**不改** `include/bundles/AGENTS.md`（本 change 无新增 bundle 文件）；**不改** `docs/adr/README.md`（ADR-X.27 状态/索引由 architect 归档后处理）。
- **不改**：首刀 4 个 `include/tlm_unit/` 头、`include/bundles/mem_mapped_bundles_tlm.hh`、`src/tlm_unit/mem_mapped_ram_leaf.cc`、`test/test_stream_bundle_mem_mapped.cc`、冻结目录/头、首刀 change 目录、`ADR-X.26` 正文/V26 区段、共享 CppHDL 仓。
- **已完成前置（architect，不属本 change 改动面）**：ADR-X.27 落盘与审稿报告、`ADR-X.26` 追加 SU、doc21 §9.1 承接指针、ADR 索引重生成。

## Capabilities

- 业务接口 Bundle 三层契约：POD payload 字段描述表 + 编译期 `Dir`/`Role` 接口视图 + 独立 wire 位布局（递归叶路径/偏移/宽度/总宽，golden 身份）；新层有真实生产消费者（`MemMappedRegBlockLeaf` 的 5 流编译期接口视图 + 既有 5 个 `MemMapped*Bundle` 字段表），不重造 L2 槽容器。
- CppHDL 桥帮助层（本 change 目前唯一桥消费者是新 RegBlock 桥；不要求改造既有 RAM 桥；无独立共享 `.cc`）：`const ch::core::ch_in<T>&` 输入、构造期端口绑定、逐叶显式掩码、`data_map()` 归属/位宽自检、`ctx_swap` 生命周期与 `ResetPolicy`。
- 第二真实组件 `ChMemMappedRegBlock`：纯 C++ 表与桥私有 CppHDL `ChRegSpec` 同源对账、非模板 `MemMappedRegBlockBackend`（behavioral + cpphdl）、真实 ON E2E + OFF 拒绝、参考模型（RO/RW/W1C/复位/错误/SE）与逐拍/sideband 对拍；`params.backend` fail-loud。
- D2 canonical 对齐：10 个已建模编码值断言、未建模 opcode/burst 冲突自由断言、桥 `.cc` 常量/布局 `static_assert`（断言字段类型/宽度/顺序/常量，不用 `sizeof`/`offsetof` 推导偏移）、doc21 §3.1 分层真源口径；既有 5 struct 布局与枚举集合不变。
- C2 C++23 标准与双探针（`-fsyntax-only` + 独立 `-M`）；独立测试可执行文件与 `list(REMOVE_ITEM)` 接线；公共头外部链接 smoke；文档/Agent 闸与基线快照取证。
- 后续可选能力以 backlog 候选记录（见「后续调研 / 提案候选」），**builder 不得在本 change 实现候选 1~5 的任何符号/头/CMake 项**，不纳入本期 Capabilities/验收。

## 技术约束

- **MUST**：payload 叶只允许 `ch_uint<W>`/`ch_bool`/嵌套 payload Bundle，`is_trivially_copyable && is_standard_layout` 断言只套 payload/快照/布局结构；布局偏移/宽度不得来自 `sizeof`/`offsetof`；`Dir` 为方向/单写者唯一真源，`Role` 仅视图；根 sideband 每项固定 `Dir`、不翻转、不计 `fire`；输入帮助件形参锁 `const ch::core::ch_in<T>&`，端口构造期从自有 `device_.io()` 绑定；初始自检失败抛 `std::runtime_error`；`MemMappedRegBlockBackend` 非模板且 `step(MemMappedRegBlockLeaf&)`；纯 C++ 表与 CppHDL Spec 别名分离，ON 对账包含 `name`/`field_path`/叶数/总宽；测试 TU 不 include CppHDL 头。
- **MUST NOT**：不得直接复用 CppHDL `bundle_base`/`serialize`/`deserialize`/`ch_cpu_pack`/`ch_cpu_unpack`/`set_bundle_value`/`get_bundle_value` 作 TLM POD 或驱动路径；不得调用 `Simulator::reset()` 或 `set_value` 驱动已连接设计；不得按 `MasterPorts`/`SlavePorts` 类名推断方向；不得把 role/dir/握手元数据放进 payload；不得让公共头 include CppHDL 头/暴露 CppHDL 类型；不得沿用旧 `create_mem_mapped_backend("cpphdl")` 给 RegBlock；不得新增 `Opcode`/`Burst` 枚举成员或改 5 个既有 struct 字段布局；不得改 `ADR-X.26` 正文/V26 区段、归档 change AC/代码或共享 CppHDL 仓；不得把新测试源误收进 `cpptlm_tests`。
- **SHOULD**：先跑 OFF 布局 golden/行为测试再 ON 递归对账与真实 RegBlock 差分；编译期负例带固定诊断子串并附正向对照 TU；静态禁词检查覆盖新增桥 `.cc` 与 `cpphdl_bridge_helpers.hh`（无独立共享 `.cc`）并带自测正对照；实施前在 change `baseline-snapshot.md` 记录 CppHDL `HEAD`、全量 `git diff HEAD` sha256、未跟踪清单、`libcpphdl.a` sha256/mtime 与只读兼容核对结论。

## Acceptance

> **通用证据格式**：每条 AC 须提供「测试用例名/标签 + 复跑命令 + 输出摘要」；负例给出「实现前红/实现后绿」或说明为何不可行；verifier 报告落 `.rddf/reviews/cpptlm-tlm-unit-stream-bundle-leaf-generalization-verify.md`。

- [ ] **AC-1（V27-1 三层契约与公共头约束）**：新增公共头按 D27-5 清单落盘；payload 字段描述表**类型系统**仅接受 `ch_uint<W>`/`ch_bool`/嵌套 payload（非允许字段类型编译失败；不以弱 grep 断言 role/dir 不存在）；POD/布局断言只套 payload/快照/布局结构；`include/` 下每个新增公共头分别执行 `-std=c++23 -fsyntax-only` 与独立 `-std=c++23 -M` 探针（无 CppHDL 路径、无 `core/module_factory.hh`、无路径段末尾 `print`；`src/tlm_unit/cpphdl_bridge_helpers.hh` 除外）；原 5 个 MemMapped 头零 diff 且原 C++17 探针命令复跑通过；OFF 默认构建无 CppHDL/LLVM 链接；`has_mem_mapped_reg_block_backend("behavioral")==true`、未知 kind `false`、`set_config({"backend":"cpphdl"})` 抛 `ParamValidationError`、`create_...("cpphdl")` 返回 `nullptr`；`params` 非 object/非字符串 `backend`/未知键/非法 kind 均抛 `ParamValidationError`；测试 TU `registerObject`（RAII `unregisterObject`、`EventQueue` 栈序、不调 `startAllTicks`）配 JSON `connections: []` 装配成功且 `!hasPortManager()`；外部 `build/bin/cpptlm_sim --list-types` 不含新叶型。
- [ ] **AC-2（V27-2 位布局契约、存储布局 ≠ 位布局、递归对账）**：TLM 字段表给出逐叶 `(field_path, bit_offset, bit_width, total_bits)`；手推 golden 含 `MemMappedRdReq`（偏移 `0,32,36,39,47,49`、总宽 53 bit、`sizeof=48B`）与非字节对齐嵌套子 Bundle 样例，断言 `total_bits < sizeof(payload)*8`；ON 桥 `.cc` 以 `static_assert`/`consteval` 对账递归展开后的 `get_bundle_layout`：叶数、局部 `name`、拼接 `field_path`、偏移、宽度、`total_bits`/`get_bundle_width` 全等（含 CppHDL 侧嵌套 Bundle 类型）；字段互换/偏移篡改负控证明比较器必报不匹配。
- [ ] **AC-3（V27-3 方向/`Role`/槽与快照/单写者）**：`Dir` 显式声明为唯一真源；`Role` 视图 `flip_view` 互补且 `flip_view(flip_view(v))==v`、payload 布局 golden 不变；根 sideband 固定 `Dir` 不翻转且不计 `fire`；对**冻结 L2 的 5 流槽 + `LastBeat` 快照、新 `MemMappedRegBlockLeaf` 的 `sideband_snapshot()`** 测 `fire = valid && ready` 全 4 行真值表、one-hot 跨通道 `fire` 下标对位、含/不含 `last` payload 一致生成 `{valid,ready,payload}` 快照、描述表第 `i` 项与访问器 `i` 槽类型 `std::is_same_v`（返回类型经 `std::invoke_result_t` 精确绑定，禁裸 `std::is_invocable_v`）；`sideband_snapshot()` 与 `last_beat()` 同拍前采样、`do_reset()` 后清零快照直到下一拍、`valid==0` 拍保持值可比；夹具在 `step()` 前后逐字段断言环境拥有字段未被改写；新 `MemMappedRegBlockLeaf` 满足 `num_ports()==1 && active_port_count()==1`、`set_stream_adapter(nullptr)` 不抛、非空抛、`!ChStreamAdapterFactory::get().knows(...)`、`!hasPortManager()`；`interface_channel.hh` 的 variadic 仅限编译期元数据视图，不含槽容器；因本期不抽 variadic 槽模板，`EXT-AC-2` 的 variadic 子项按 `doc21:234/237` 前提不触发并在 change design 写明理由。
- [ ] **AC-4（V27-4 桥帮助件 fail-closed、生命周期与复位）**：编译负例（固定诊断子串 + 正向对照 TU；**生成在 build 目录或 `/tmp/opencode` 的临时探针 TU，不新增 tracked 文件**；复跑命令在 change design 固化）证明字段期望宽 ≠ 端口 `ch_width_v`、>64-bit 端口、`ch_out` 传给 `const ch::core::ch_in<T>&` 帮助件均被拒；初始化自检按 `port.impl()!=nullptr && port.impl()->size()==ExpectedBits && sim.data_map().count(id)==1 && map.at(id).bitwidth()==ExpectedBits` 验证（节点不在 `data_map()` 时 `throw std::runtime_error`）；端口在 adapter 构造期从 `device_.io()` 绑定；输入字段显式掩码，Debug 与 Release 均跑脏高位值（如 TLM `ch_uint<4>::write(0x1F)`/`0x10`）用例断言端口逻辑效果等于截断值且 Debug 不 assert 中止；`ctx_swap(device_.context())` 构造/析构保护，声明顺序 `device_` 在 `simulator_` 前；测试作用域先构造独立非空 `ch::core::context` 哨兵并由外层 `ch::core::ctx_swap` 全程持有（进入 swap 前构造，`ctx0=&哨兵` 异于各实例 `device_.context()`），≥2 实例非 LIFO 析构后每次断言 `ch::core::ctx_curr_ == ctx0`（去析构 `ctx_swap` 变异必红）且存活实例继续正确；静态检查覆盖新增桥 `.cc` 与 `cpphdl_bridge_helpers.hh`（不要求改造旧 RAM 桥，无独立共享 `.cc`），带词边界/可选空白正则禁 `Simulator::reset`、`set_value`、`set_bundle_value`/`get_bundle_value`、`serialize`/`deserialize`/`ch_cpu_pack`/`ch_cpu_unpack` 并带自测正对照（探针/检查脚本运行时生成，不新增 tracked 文件）；`cpphdl_bridge_helpers.hh` 为 header-only/inline 以避 ODR；每拍相位以拍级 golden/状态推进与单次脉冲不丢不重证明（`ticks_` 无 getter）；`ResetPolicy` 覆盖 ≥3 种中间态 + 复位后 ≥10 拍无残留/无幽灵 beat/SE 清零；无根 `rst_n` 组件以 policy 选择类型 `static_assert` 验证。
- [ ] **AC-5（V27-5 第二真实组件 `ChMemMappedRegBlock` 端到端，EXT-AC-1）**：ON 由桥 `.cc` 以 CppHDL 别名 `MemMappedRegBlockTestSpec` 实例化真实 `ch::ch_device<ch::ch_dev::ChMemMappedRegBlock<32,4,32,4, MemMappedRegBlockTestSpec>>`，测试 TU 不 include CppHDL 头；OFF 下 `set_config({"backend":"cpphdl"})` 抛 `ParamValidationError`、`create_...("cpphdl")==nullptr`，behavioral 参考回归仍跑；`MemMappedRegBlockBackend` 为非模板类、`step(MemMappedRegBlockLeaf&)` 精确签名（无 `BackendBase<LeafT>`）；ON `has_mem_mapped_reg_block_backend("cpphdl")==true` 且 `create_...("cpphdl")!=nullptr && kind()=="cpphdl"`，`has_...("behavioral")==true`；参考模型（`kMemMappedRegBlockTable`）为 oracle：OFF 的 behavioral、ON 的 behavioral 与 cpphdl 分别对参考模型逐拍比对，ON 另做 behavioral ↔ cpphdl 逐拍差分，且真实 ON 差分非空转（有覆盖计数与失败负控，不能用 `SUCCEED` 直接通过）；参考模型与两后端实现 RO 写保持原值回 `Okay`、`size=2`、绝对地址、**非法读/写逐项成因**（窗口外/未对齐/无寄存器命中/opcode 非 `Get`/`size≠2`/`len≠0`/`burst≠Incr`；非法读拍数=截断后 `len+1`、仅末拍 `last=1`、`data=0`、`corrupt=0`、`id` 截断回显；非法写 `wr_beat` 排空到 `last` 后回 `SlaveErr` 且无 SE）、RW 字节道掩码、W1C `wstrb` 门控、`wstrb==0` 无 SE、SE 晚 1 拍与 `addr/count` 保持旧值、读 SE `rd_se_count` 单调/递增语义与写 SE 在 `wr_commit & wstrb!=0` 触发、复位恢复 `E::reset` 与 SE 归零；逐拍比对拍前快照 `valid/ready`、所有 `valid==1` 流全 payload 及全部 root sideband 字段（含 `valid==0` 拍保持值）；`valid && !ready` 相邻拍 `valid` 保持 1 且 payload 逐字段不变、恢复 `ready=1` 恰好交付一次（背压 ≥2 拍）；≥3 种中间态触发复位后 ≥10 拍无旧响应/幽灵 beat/残留 sideband；对拍器负控（人工翻转快照/错算参考模型必报不一致）；仅手动 `tick()`（不调 `startAllTicks()`/`initiate_tick()`）；命名覆盖计数器表每项 ≥2（若为单次语义则 ≥1 且在 change design 明列），至少含：`rd_beat` 背压拍、`wr_resp` 背压拍、RO 写提交、W1C 部分清位、`wstrb=0` 写无 SE、窗口外/未对齐/未命中/坏 opcode/坏 size/坏 len/坏 burst 非法读各 ≥1、bad_last 排空、复位打断在途事务。
- [ ] **AC-6（V27-6 D26-8(d) 闭合、首刀零回归与 D2 首里程碑）**：proposal/design 对 D26-8(d)①~④ 给出与 D27-3 一致结论；D2 落点按 D27-5（`mem_mapped_ram_leaf_cpphdl.cc` 仅匿名 namespace 追加断言块；`static_assert` 断言字段类型/宽度/顺序/常量，不用 `sizeof`/`offsetof` 推导布局偏移）且 10 个已建模编码值（3 Opcode+6 Resp+1 Burst）、未建模 opcode/burst 冲突自由断言、字段布局断言与 doc21 §3.1 分层真源口径全部落地；不改 5 个既有 struct 字段布局、不新增 `Opcode`/`Burst` 枚举成员；零 diff 精确清单按 D27-5 逐条机判（`git diff --name-only <base>` + `git ls-files --others --exclude-standard` + 未跟踪文件 sha256）：`include/tlm_unit/stream_bundle_leaf.hh`、`include/tlm_unit/mem_mapped_backend.hh`、`include/tlm_unit/mem_mapped_leaf.hh`、`include/tlm_unit/mem_mapped_ram_leaf.hh`、`include/bundles/mem_mapped_bundles_tlm.hh`、`src/tlm_unit/mem_mapped_ram_leaf.cc`、`test/test_stream_bundle_mem_mapped.cc`、`src/rtl/CMakeLists.txt`、`test/rtl/CMakeLists.txt`、`include/abi/cpptlm_emulator.h`、`include/bundles/pcie_bundles_tlm.hh`、`include/tlm_legacy/gpu/pcie_endpoint_tlm.h`、`include/tlm_legacy/gpu/pcie_display_device.hh`、`include/bundles/cpphdl_types.hh`、`include/bundles/bundle_serialization.hh`、`include/modules_cluster.hh`、`include/chstream_register.hh`、`include/utils/var_resolver.hh`、既有冻结目录 `include/{core,framework,tlm_legacy}/**` 与 `src/{core,framework,tlm}/**`；既有 `[stream_bundle][mem_mapped]` OFF/ON 全绿；`ADR-X.26` 正文/V26 区段零 diff 且既有 SU 不破坏 `docs_adr_revision_check.sh`；新测试载体 `list(REMOVE_ITEM)` + 独立可执行文件 + `[stream_bundle][reg_block]` 标签 + `add_test` 落盘。
- [ ] **AC-7（V27-7 扩展与布局兼容）**：布局身份 = 完整 golden 元组（叶数/路径/名/偏移/宽度/`total_bits`），不设手动 `layout_id` 豁免；绑定特定 IP 精确全等（尾部追加增大 `total_bits` 必须与旧 IP golden 失配，除非 adapter 显式更新）；C++ 类型源码演进测试断言「尾部追加字段后既有字段 `(path,offset,width)` 前缀不变」；负例：篡改偏移表/交换字段副本喂给比较器必报不匹配，插入/重排字段触发编译失败或 golden 失配；本期只承诺同仓重编译 + golden，不声称跨进程 ABI/版本协商。
- [ ] **AC-8（V27-8 构建、标准、验收闸与文档闸）**：`cpptlm_stream_bundle_leaf` `cxx_std_17`→`cxx_std_23` 并有新头 C++23 双探针证据（① `-fsyntax-only` ② 独立 `-M` 依赖闭包）；原 5 头 C++17 探针保留并在 change design 固化复跑命令（`${CMAKE_CXX_COMPILER} -std=c++17 -fsyntax-only -Iinclude -Iinclude/core -Iexternal/json`，逐头或原探针脚本）；新公共头外部链接 smoke（临时非测试 TU include 新公共头并显式链 `cpptlm_stream_bundle_leaf`，不入库）；OFF/ON 构建通过（ON 且 `CPPHDL_ROOT` 无效的独立 build 目录 `FATAL_ERROR`；ON 存在性检查含 `ch_mem_mapped_reg_block.h`）；`openspec validate cpptlm-tlm-unit-stream-bundle-leaf-generalization --strict` 通过；默认 OFF 全量 `ctest` 相对 **P0 `baseline-snapshot.md` 固化的 OFF ctest 既有失败用例集**新增失败 = 0（不得把既有 6 项等基线失败误判为本 change 失败）；ASan 配置组合 `Debug + USE_ASAN=ON + CPPTLM_WITH_MEM_MAPPED_CPPHDL_BRIDGE=ON`，同时跑新 `cpptlm_stream_bundle_reg_block_tests` 与含首刀非 LIFO `ctx_swap` 用例的 `cpptlm_stream_bundle_tests`；若 LLVM/CppHDL 非插桩库有既有泄漏则要求干净基线对照 + 有记录 LSan 抑制，且本 change 新增泄漏/ASan 错误 = 0；实施前在 change `baseline-snapshot.md` 记录 CppHDL `HEAD` + 全量 `git diff HEAD` sha256 + 未跟踪文件路径清单及 sha256 + `af302f19..HEAD` 区间 diff 哈希 + `libcpphdl.a` sha256/mtime 与只读兼容核对结论（有实质 ABI 差异交跨仓属主/用户裁决，不改共享 CppHDL）；同时记录 P0 OFF ctest 失败用例集、untracked 冻结文件 sha256 清单、doc21 相对 P0 副本的「仅允许部位」diff 基线；冻结目录/头零 diff；`docs_sync_check.sh --strict`、`agents_md_lint.py --all --strict`（含根 `AGENTS.md` STRUCTURE `src/` 行同步）、`docs_index_consistency_check.sh`、`docs_adr_index_check.sh`、`adr_pointer_resolution_check.py`、`docs_adr_revision_check.sh` 全绿；新增文件及修改文件新增 diff 行无 `TODO`/`FIXME`、无新增 `.disabled`。

### EXT-AC 映射（doc21 §9.1 `EXT-AC-1~6`，实际行 234/237）

| 候选判据 | 本 change 映射 | 说明 |
|---|---|---|
| `EXT-AC-1` 真实 CppHDL 第二组件桥接缝 | **AC-5** | 真实 `ChMemMappedRegBlock` + 背压/握手/复位；无根 `rst_n` 特化仅做 policy 类型静态验证（不额外引入第二个无 `rst_n` IP） |
| `EXT-AC-2` 槽容器单测 | **AC-3**（非 variadic 子项） | `ready=0` 负控、one-hot 跨通道对位、精确返回类型；`N=0`/`tuple_size_v`/`extent_v` 等 variadic 子项按 `doc21:234/237` 前提不触发（本 change 不抽公共 variadic 槽模板） |
| `EXT-AC-3` Backend 面积 | **AC-5** | 新 `MemMappedRegBlockBackend` 按族非模板（`kind()/reset()/step(Leaf&)`），不引入 `BackendBase<LeafT>` |
| `EXT-AC-4` 快照与元数据 | **AC-3** | 对冻结 L2 5 流 `LastBeat` 与新 `sideband_snapshot()` 验证 `{valid,ready,payload}` 与 `fire`；`extent_v`/`tuple_size_v` 的 variadic 子项不触发 |
| `EXT-AC-5` 通道描述完整性 | **AC-3** | 新 `interface_channel.hh` 通道描述含 `Dir` + 逐通道 `Payload`；不采用单 `PayloadT` 通用解 |
| `EXT-AC-6` 未裁决项闭合 | **AC-6** | proposal/design 对 D26-8(d)①~④ 逐项给出与 ADR-X.27 D27-3 一致的结论 |

## 实现约束 / 交办

- **ADR-X.27 收口归属**：arch 侧在 change 归档后回填 `ADR-X.27` Metadata（关联 change 路径、AC 映射）、勾选 `V27-1~V27-8`、按词表把 Status 从 Proposed 转 Accepted、运行 `python3 scripts/docs/gen_adr_index.py --write` 并复跑文档闸；builder 不改 `ADR-X.27` 正文/Metadata。arch 已前置完成的部分（ADR-X.27 落盘、审稿报告、`ADR-X.26` SU、doc21 §9.1 指针、索引）不在本 change 改动面。
- **符号表锁定**：change `design.md` 必须先锁定 TLM 侧公开符号/签名与头归属（字段描述符/entry/布局结果/布局查询、`Dir`/`Role`/`flip_view`、接口视图、`ResetPolicy`、`sideband_snapshot()`、`get_module_type()` 字符串、构造签名、工厂函数签名），并与 AC-1~AC-8 对齐；任何新增/改名按 D27-5 白名单对账。
- **P0 基线快照**：P0 立项时记录 `git rev-parse HEAD`、`git status --porcelain`、既有脏/未跟踪文件清单与 sha256、**P0 时 OFF 全量 ctest 失败用例集**、untracked 冻结文件 sha256、doc21 相对 P0 副本的「仅允许部位」diff 基线；冻结文件/ADR-X.26 正文/V26 区段用内容哈希而非裸 `git diff` 核对；change 目录存 `baseline-snapshot.md`。
- **测试载体与探针**：`test/test_stream_bundle_reg_block.cc` 是 `test_*.cc`，须在 `test/CMakeLists.txt` 的 `add_executable(cpptlm_tests ...)` 前 `list(REMOVE_ITEM ...)`，并新建独立 `cpptlm_stream_bundle_reg_block_tests`（显式源 + `catch_amalgamated.cpp` + `add_test`），避免误入 `cpptlm_tests`；编译负例/静态禁词/双探针/正向对照 TU **不在 `scripts/test/` 新增 tracked 文件**，由 change design 固化命令并在 build 目录或 `/tmp/opencode` 运行时生成（D27-5 白名单外的新增文件须先按 ADR-GOV-01 Tier 1b 受控修订 ADR-X.27，本 change 不做）。
- **CppHDL 类型隔离与 ON 对账类型**：`MemMappedRegBlockTestSpec`（`ChRegSpec` 别名）与 `ch_device` 实例化只在桥目标 `.cc`；测试 TU 不 include CppHDL 头；`cpphdl_bridge_helpers.hh` 为 `src/` 首例私有 `.hh`（header-only/inline），按 ADR-X.27 豁免并同步根 `AGENTS.md`；ON 对账的 CppHDL 侧类型具名为 canonical 扁平 Bundle（如 `ch::interconnect::canonical::MemMappedRdReq<32,4>` 等 5 流）与桥 `.cc` 内测试专用嵌套 Bundle 类型（用于验证递归 `parent.child` 展开）。
- **ChRegSpec 约束**：`RegEntry` 要求 `WIDTH ∈ [1,32]`、`offset % 4 == 0`、不重叠，窗口 `size` 为 2 的幂且 `base` 对齐 `size`；设计必须记录这些编译期约束，当前 6 项表合法（`(0x14,8,0xFF,RW)` 也在界内）。
- **先 OFF 后 ON**：先跑 OFF 字段/布局 golden、参数/Behavioral 测试，再跑 ON 递归 `get_bundle_layout` 对账与真实 RegBlock 差分，避免相互掩盖共同错误。
- **CppHDL 锚点**：当前锚点 `7360bdd77601e1aa3b87b20aa7711ee8e4faa54b`（`af302f19…` 为祖先；`include/ch-dev`/`include/interconnect/canonical` 零 diff；工作树另有他人脏文件）。实施前按 AC-8 记录全量基线并核对旧 `libcpphdl.a` 兼容性；不在本 change 改 CppHDL 仓。
- **文档同步**：`ADR-X.26` SU、doc21 §9.1 承接指针、ADR-X.27 索引已由 architect 前置完成；本 change 只按 D27-5 允许部位同步 doc21 §2/§3.1、根 `AGENTS.md`、`include/AGENTS.md`（仅文件表新增行）；**不改 `include/bundles/AGENTS.md`**（无新增 bundle）与 `docs/adr/README.md`（architect 归档后处理）；`include/AGENTS.md` 头部「C++17」「`src/` 仅 `.cc`」历史陈述与根 `AGENTS.md` 第 41 行一致性记为 known doc debt（architect 后续处理，不在本 change 扩白名单）。
- **不手写 OpenSpec proposal**：按 rdd-workflow 分工，planner 只落 improvement 与 handoff；`openspec/changes/cpptlm-tlm-unit-stream-bundle-leaf-generalization/` 的 proposal/design/tasks 由 `rdd-builder` P0/P1 生成。

## 后续调研 / 提案候选（backlog；不属本 change，保留后续探索）

> 用户 2026-12-30 明确要求记录以下可能性：本提案只做方案 A 最小首里程碑，以下方向保留为后续调研/独立提案候选，**不纳入本 change 的范围、AC 或 Capabilities**。**builder 不得在本 change 实现候选 1~5 的任何符号/头/CMake 项**（与 D27-5 白名单双保险）。

1. **通用 variadic 槽模板**：`StreamLeafBase<N, PayloadT>` 类逐通道异构 payload 槽容器、`N=0` 编译负例、`tuple_size_v`/`extent_v`、跨通道 `fire` 下标对位与精确 `std::invoke_result_t`/`std::is_same_v` 类型绑定。ADR-X.27 D27-3 本期明确不抽该模板（`EXT-AC-2` 的 variadic 子项按 `doc21:234/237` 条件不触发）；**重开触发 = 第三个真实多通道/异构组件接入提案或共享槽层出现可证消费者**，届时须独立走 oracle → critic 新 ADR/提案，不直接复活单 `PayloadT` 方案。
2. **通用 `pack_words/unpack_words` 与 >64-bit multi-word 桥接**：包括 packed port 字格式、跨 64-bit 边界、高位脏值掩码、>64-bit `ch_uint` 内部往返与 CppHDL AST 字面量宽度夹断处理（`StreamInPorts<P>`/`StreamOutPorts<P>` 等 ch-cpu 物理打包口，实测 payload 约 230/160/130 bit）。ADR-X.27 本期裁决 ≤64-bit 端口叶桥接、帮助件编译拒绝 >64，**重开触发 = 出现真实 >64-bit 消费者且物理端口本身是 packed payload**；须独立提案并评估 CppHDL `serialize`/`ch_cpu_pack` 边界与多字布局对账。
3. **多接口聚合模型**：`MemMappedFabric`、DCache/ICache `up+down`、接口组组合与 per-interface-shape 显式组合之外的统一聚合抽象。ADR-X.27 D26-8(d)② 本期只做 per-interface-shape 显式建模、不建跨接口组扁平通道下标空间；**重开触发 = 第三个真实多接口组件接入提案**（优先级按 ADR-X.26 D26-8(d)：MemMapped 派生族优先于通用 Stream 族）。
4. **proto 族接入**：APB/AXI4-Lite 等 proto Ports 与 canonical 之外的协议家族。**重开触发 = 用户在 RegBlock 首里程碑后明确选择该族排期**；须独立评估端口形态（`proto/**` 平铺端口）与 `StreamBundleLeaf` 适配器，不把 proto 族混入本 change。
5. **跨进程 ABI / 版本协商 / `layout_id`**：当前只承诺同仓重编译 + 完整 golden 元组；未来若需跨进程/跨版本兼容，另立提案定义版本协商与 `layout_id` 语义，禁止在本 change 引入可手工 bump 的豁免开关。

## Impact

- **新增文件**：5 个公共头 + 1 个桥私有头 + 2 个新 `.cc` + 1 个新测试文件；新增独立测试可执行文件与 ON 桥源列表接线。
- **允许的既有改动**：`mem_mapped_ram_leaf_cpphdl.cc` 仅匿名 namespace 追加 D2 断言块；`src/CMakeLists.txt`（标准声明 + OFF/ON 源列表）、根 `CMakeLists.txt`、`test/CMakeLists.txt`、doc21 允许部位、根 `AGENTS.md`（STRUCTURE 约定行与私有头豁免注记）、`include/AGENTS.md`（仅文件表新增行）；**不改** `include/bundles/AGENTS.md` 与 `docs/adr/README.md`；首刀冻结头/源/测试零 diff。
- **构建影响**：默认 OFF 不引入 CppHDL/LLVM；`cpptlm_stream_bundle_leaf` 标准声明改 `cxx_std_23`（原 5 头独立 C++17 探针仍保留）；ON 使用既有 `CPPTLM_WITH_MEM_MAPPED_CPPHDL_BRIDGE` 与 `CPPHDL_ROOT`，新增 RegBlock 桥目标源与 `ch_mem_mapped_reg_block.h` 存在性检查。
- **风险 / 回滚**：风险集中在位布局与 `sizeof` 混淆、嵌套 layout 漏递归、`set_input_value` 静默截断/宽值 assert、端口串接、`fire` 误判、SE 晚 1 拍漏测、首刀回归、跨仓漂移与旧 `libcpphdl.a` 兼容、过度设计；分别由 AC-2~AC-8 与 backlog 边界约束。回滚 = 删除新增文件/target/登记，回到 ADR-X.26 首刀形态；已归档首刀不受影响。
- **后续候选**：通用 variadic 槽模板 / `pack_words` / 多接口聚合 / proto 族 / 跨进程 ABI 已登记于「后续调研 / 提案候选」，不占本 change 范围，builder 不得实现，后续按触发条件独立走 add-improve/ADR 流程。

## 审查记录

- **用户设计批准**：2026-12-30，用户批准方案 A，并要求记录后续通用 variadic 槽模板 / `pack_words`、多接口聚合 / proto 族接入可能性（已落「后续调研 / 提案候选」）。
- **metis 审查**：1 轮（2026-12-30）返回 6 节；P0/P1/P2 建议已逐项处置并回填下方「## metis 结论」。

## metis 结论

> 审查者：metis（只读）· 1 轮 · 2026-12-30 · 输入 = 本 improvement 初稿 + ADR-X.27 + doc21 §9.1 + 首刀先例。metis 输出为材料（无判定行），以下为 planner 逐条处置。

| metis 发现（优先级） | 处置 | 落盘位置 |
|---|---|---|
| P0 · 新 interface 层无生产消费者 / 字段表落点未定 | **采纳**：定义 `MemMappedRegBlockLeaf` 的 5 流接口视图（`interface_channel.hh`）与 5 个既有 `MemMapped*Bundle` 字段表（`mem_mapped_reg_block_leaf.hh`，不改冻结 bundle 头）；测试合成 payload 验证嵌套/异构/方向。 | 架构依据「消费者与字段表落点」；范围 #1/#2 |
| P0 · ON 对账 CppHDL 侧类型未具名 | **采纳**：canonical 扁平类型（如 `ch::interconnect::canonical::MemMappedRdReq<32,4>`）+ 桥 `.cc` 内测试专用嵌套 Bundle 类型；测试 TU 不 include CppHDL。 | 实现约束「CppHDL 类型隔离与 ON 对账类型」；AC-2 |
| P0 · TLM API 符号/签名/头归属缺失 | **采纳**：change `design.md` 必须先锁定符号表（字段描述符/布局/`Dir`/`Role`/`flip_view`/`ResetPolicy`/`sideband_snapshot`/`get_module_type`/构造签名/工厂），并与人 AC 对齐。 | 实现约束「符号表锁定」 |
| P0 · 三套实现关系与 behavioral 验收未定 | **采纳**：参考模型 `kMemMappedRegBlockTable` 为 oracle；OFF behavioral、ON behavioral 与 cpphdl 分别对参考模型逐拍比对，ON 另做 behavioral↔cpphdl 差分；补 `params.backend` fail-closed 契约。 | 范围 #2；AC-1/AC-5 |
| P0 · 编译负例/静态检查/探针载体未定，且 scripts/test 不在白名单 | **采纳**：运行时在 build 目录或 `/tmp/opencode` 生成临时探针 TU/检查脚本，不新增 tracked 文件；复跑命令在 change design 固化；若确需 `scripts/test/` 新文件则须先按 ADR-GOV-01 Tier 1b 修订 ADR-X.27（本 change 不做）。 | 实现约束「测试载体与探针」；AC-4 |
| P0 · `src/CMakeLists.txt` 改动漏 OFF 库新源 | **采纳**：补 OFF `cpptlm_stream_bundle_leaf` 源列表加 `tlm_unit/mem_mapped_reg_block_leaf.cc`；ON 桥源列表加 `_cpphdl.cc`。 | What Changes；Impact |
| P0 · ADR-X.27 收口（关联 change/AC 映射/V27 勾选/Status/Accepted/索引）无归属 | **采纳**：归 architect 在 change 归档后处理（builder 不改 ADR 正文/Metadata）。 | 实现约束「ADR-X.27 收口归属」 |
| P1 · `--list-types` 恒真 / `no role/dir` 弱断言 | **采纳**：`--list-types` 绑定测试 TU `registerObject` + JSON `connections: []` 装配 + 外部二进制断言；payload 字段表改为类型系统排除非允许字段类型。 | AC-1 |
| P1 · 槽/快照抽象未具名、variadic 边界不清 | **采纳**：具名冻结 L2 5 流 `LastBeat` + 新 `sideband_snapshot()`；写明 `interface_channel.hh` 仅编译期元数据 variadic，禁止槽容器/单 `PayloadT`；doc21 行号改 234/237。 | AC-3；技术约束；实现约束 |
| P1 · EXT-AC 映射缺失 / doc21 行号偏差 | **采纳**：补 `EXT-AC-1~6` 映射表；`doc21:234/237` 为准并记录 ADR-X.27 行号偏差。 | 「EXT-AC 映射」节；架构依据 |
| P1 · AC-6 零 diff 清单用「等」、AC-8 基线/openspec validate/旧 5 头探针缺 | **采纳**：AC-6 逐条列冻结文件/头/目录；AC-8 补 P0 OFF ctest 失败集、untracked sha256、doc21 基线 diff、`openspec validate --strict`、link smoke、C++17 探针命令。 | AC-6；AC-8；实现约束「P0 基线快照」 |
| P1 · `include/AGENTS.md` / `include/bundles/AGENTS.md` 文件表与陈旧表述 | **部分采纳**：本 change 仅改 `include/AGENTS.md` 文件表新增行；不改 `include/bundles/AGENTS.md`（无新增 bundle）；`include/AGENTS.md` 头部 C++17/`src/` 仅 `.cc` 与根 `AGENTS.md` 第 41 行一致性列为 known doc debt 交 architect 后续，不扩大白名单。 | What Changes；实现约束「文档同步」 |
| P1 · `include/AGENTS.md` 体量余量 | **记录**：新增行保持简短并通过 `agents_md_lint.py --all --strict`（硬上限 10240 B；当前 8839 B）。 | AC-8 |
| P2 · `sideband_snapshot()` 相位/复位后取值、非法成因清单、SE `addr/count`/`count`、ChRegSpec 约束 | **采纳**：AC-3 写同拍前采样/`do_reset()` 清零；AC-5 逐项列非法成因、SE 保持与 `count` 递增；实现约束记 ChRegSpec 4B 对齐/宽度 1..32/窗口 2 次幂约束。 | AC-3；AC-5；实现约束 |
| P2 · 后续候选隔离需加 builder 禁止句 | **采纳**：Capabilities 与候选节均写明 builder 不得实现候选 1~5 任何符号/头/CMake 项。 | Capabilities；后续调研 / 提案候选 |
| P2 · 后续候选记录已清楚、无 slop | **确认**：保持 `## 后续调研 / 提案候选` 独立且不纳入 AC/Capabilities。 | 后续调研 / 提案候选 |
