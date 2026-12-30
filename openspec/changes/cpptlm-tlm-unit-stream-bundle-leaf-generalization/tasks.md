## Tasks

> **配套**: `design.md`（符号表/语义/测试载体/复跑命令）· `proposal.md`（AC-1~AC-8）· `baseline-snapshot.md`（P0 基线）
> **纪律**: 每条以 AC 取数命令/测试输出实测为准；不实现 backlog 候选 1~5；白名单严格按 ADR-X.27 D27-5。

### Task 1 · 接口 Bundle/通道公共头 + 测试载体接线（AC-1/2/3/7 基础）

- [ ] 1.1 写 `test/test_stream_bundle_reg_block.cc` 失败用例：RdReq 53-bit golden、NestedPayload 11-bit 嵌套 golden、AppendedPayload 前缀不变、golden 篡改负控、Dir/Role/flip_view 恒等、fire 四行真值表/one-hot/精确 `is_same_v`、ResetPolicy traits 断言。
- [ ] 1.2 运行验证测试红（头文件缺失编译失败）。
- [ ] 1.3 实现 `include/tlm_unit/interface_bundle.hh`（PayloadTraits/PayloadFieldDesc/payload_field/payload_layout/payload_layout_matches；类型/数量/路径 static_assert；POD 断言）。
- [ ] 1.4 实现 `include/tlm_unit/interface_channel.hh`（Dir/Role/ChannelDesc/InterfaceView/FlipView/flip_view/RoleView/SidebandSpec/ResetPolicy traits/DeviceResetPolicy；flip 双补恒等 static_assert）。
- [ ] 1.5 `test/CMakeLists.txt`：`list(REMOVE_ITEM ...)` + 独立 `cpptlm_stream_bundle_reg_block_tests` target（链 core/leaf，ON 链桥）+ `add_test(NAME stream_bundle_reg_block ...)`；`src/CMakeLists.txt` `cxx_std_17`→`cxx_std_23` + 注释同步。
- [ ] 1.6 构建并运行 `[stream_bundle][reg_block]` layout/channel 用例 PASS。
- [ ] 1.7 跑 design §10 C1/C2/C3 探针（C++23 双探针 + 原 5 头 C++17 探针）全通过；提交（不 push）。

### Task 2 · RegBlock 表/头 + L3/工厂骨架 + params 契约（AC-1/5）

- [ ] 2.1 写失败用例：`kMemMappedRegBlockTable` 6 项值与 access 编码；`MemMappedRegBlockLeaf` 类型/num_ports/adapter 拒绝/`!knows`/`!hasPortManager`；`has/create` OFF 行为；params 9 步负例/幂等/切换；JSON `connections: []` 装配；`--list-types` 不含新叶型。
- [ ] 2.2 运行验证测试红。
- [ ] 2.3 实现 `include/tlm_unit/mem_mapped_reg_block_spec.hh`（纯 C++ 表/常量/表合法性断言）。
- [ ] 2.4 实现 `include/tlm_unit/mem_mapped_reg_block_leaf.hh`（`MemMappedRegBlockInterface`、sideband specs 6 项 dir=In、5 个既有 Bundle 的 `PayloadTraits` 特化、`RegBlockSidebandSnapshot`、L3 声明）。
- [ ] 2.5 实现 `include/tlm_unit/mem_mapped_reg_block_backend.hh`（非模板接口 + 查询/工厂声明）。
- [ ] 2.6 实现 `src/tlm_unit/mem_mapped_reg_block_leaf.cc` 骨架（9 步 `on_config_loaded`、工厂条件表、L3 构造/析构/tick/reset；behavioral 最小占位）并在 `src/CMakeLists.txt` OFF 源列表加入。
- [ ] 2.7 构建并运行 params/leaf_api 用例 PASS；验证 `build/bin/cpptlm_sim --list-types` 无 `MemMappedRegBlockLeaf`；提交（不 push）。

### Task 3 · 独立参考模型 + behavioral 完整语义（OFF，AC-3/5）

- [ ] 3.1 写测试 `RegBlockRefModel`（纯 C++ 表 oracle，独立 7 态 FSM/寄存器/SE）+ `[backend]` 全语义矩阵：合法读写、RO/RW/W1C、wstrb=0、SE 晚 1 拍/保持/count、非法读 7 成因、非法写/bad_last 排空、截断、背压 ≥2 拍、≥3 中间态复位 ≥10 拍、覆盖计数、对拍器负控、sideband 同拍采样/复位清零/valid=0 保持、环境字段夹具断言。
- [ ] 3.2 运行验证测试红。
- [ ] 3.3 实现 `BehavioralBackend` 完整语义（两段式 comb/advance_edge、7 态 FSM、合法/非法路径、SE 寄存/保持/计数、复位恢复、背压保持）并接入 L3 tick/reset。
- [ ] 3.4 构建并运行 OFF `[stream_bundle][reg_block]` 全 PASS；确认 `has("cpphdl")==false`。
- [ ] 3.5 跑既有 `cpptlm_stream_bundle_tests "[stream_bundle][mem_mapped]"` 零回归；提交（不 push）。

### Task 4 · 桥帮助层 + fail-closed 探针/静态检查/复位策略（AC-4）

- [ ] 4.1 在 `/tmp/opencode/regblock_probe/` 生成编译负例（宽不一致/>64/ch_out 传入/正向对照脏高位）与静态禁词检查+正对照；测试 TU 增加 ResetPolicy static_assert 与 `mask_to_width` 边界断言。
- [ ] 4.2 运行验证探针红。
- [ ] 4.3 实现 `src/tlm_unit/cpphdl_bridge_helpers.hh`（drive_input/sample_output/verify_bound_input/output/mask_to_width；固定诊断子串；无禁词；header-only）。
- [ ] 4.4 编译负例逐条命中固定诊断、正向对照编译并跑通脏高位截断、静态禁词检查过且正对照命中；OFF 测试回归通过。
- [ ] 4.5 记录探针命令/结果摘要（不新增 tracked 脚本）；提交（不 push）。

### Task 5 · ON 真实 `ChMemMappedRegBlock` 桥 + 布局对账 + 三方差分（AC-2/4/5）

- [ ] 5.1 写 ON 分支测试：`has/create("cpphdl")`、cpphdl 对参考模型、behavioral↔cpphdl 差分、覆盖计数/负控、非模板 Backend 签名 static_assert、非 LIFO 双实例 `ctx_curr_==ctx0` 哨兵、脏高位 `ch_uint<4>` 用例、复位/背压。
- [ ] 5.2 配置/构建 ON 验证红（桥 `.cc` 缺失）。
- [ ] 5.3 实现 `src/tlm_unit/mem_mapped_reg_block_leaf_cpphdl.cc`：`MemMappedRegBlockTestSpec`+表对账、真实 `ChMemMappedRegBlock`、构造期端口绑定/verify_bound、ctx_swap 生命周期、1+1 复位、固定 6 步 step、sideband 同拍采样、ON `get_bundle_layout` 递归对账（含嵌套 Bundle 类型与负控比较器）。
- [ ] 5.4 `src/CMakeLists.txt` ON 桥源列表加新 `.cc`；根 `CMakeLists.txt` ON 存在性检查加 `ch_mem_mapped_reg_block.h`。
- [ ] 5.5 构建并运行 ON `[stream_bundle][reg_block]` 全 PASS；验证无效 `CPPHDL_ROOT` 独立配置 FATAL_ERROR；ON 首刀 `[stream_bundle][mem_mapped]` 全绿；提交（不 push）。

### Task 6 · D2 canonical 对齐 + doc21 §3.1 + 首刀零回归（AC-6）

- [ ] 6.1 核对 `mem_mapped_ram_leaf_cpphdl.cc` 基线 sha256；确认缺失断言清单（4 个 Resp、未建模/保留、字段布局）。
- [ ] 6.2 在匿名 namespace 追加 D2 全量 static_assert（10 已建模编码、未建模 opcode/burst 冲突自由、保留范围、5 流宽度/字段偏移；不用 sizeof/offsetof），并做一次临时错值编译红验证后还原。
- [ ] 6.3 仅按 design §8 修改 doc21 §3.1 分层真源口径、§2 `CXX_STANDARD` 行、文末 follow-up 指针段。
- [ ] 6.4 OFF/ON 构建通过；OFF 与 ON 既有 `[stream_bundle][mem_mapped]` 全 PASS；OFF 新 `[stream_bundle][reg_block]` 全 PASS；确认 `ADR-X.26` 正文/V26 区段零 diff。
- [ ] 6.5 白名单机判（`git diff --name-only <base>` + `git ls-files --others --exclude-standard` + 冻结文件 sha256 比对）通过；提交（不 push）。

### Task 7 · 文档同步/全量闸/ASan/最终验收（AC-8）

- [ ] 7.1 根 `AGENTS.md` STRUCTURE `src/` 行补私有 `.hh` 豁免说明；`include/AGENTS.md` 文件表仅新增 5 个公共头行。
- [ ] 7.2 文档/Agent/OpenSpec 闸全绿（`gen_adr_index --check`、`docs_adr_index_check`、`docs_sync_check --strict`、`agents_md_lint --all --strict`、`docs_index_consistency_check`、`adr_pointer_resolution_check.py`、`docs_adr_revision_check`、`openspec validate --strict`）。
- [ ] 7.3 OFF 全量构建 + `ctest --test-dir build`：相对 baseline 6 项既有失败新增失败=0；跑 C1/C2/C3 探针、C4 外部链接 smoke、C5 编译负例、C6 静态禁词（含正对照）。
- [ ] 7.4 ASan ON 配置（Debug+USE_ASAN+BRIDGE=ON）构建并跑 `cpptlm_stream_bundle_reg_block_tests` 与 `cpptlm_stream_bundle_tests`，本 change 新增 ASan/泄漏=0（既有非插桩库泄漏需基线对照+记录抑制）。
- [ ] 7.5 遗留清扫（新增/修改 diff 无 TODO/FIXME/.disabled/调试日志/跳过测试/未替换 mock/临时 fallback；未实现 backlog 候选符号）；最终提交（不 push，push 等用户确认）。
