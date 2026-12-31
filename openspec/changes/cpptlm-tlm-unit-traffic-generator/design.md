# design: cpptlm-tlm-unit-traffic-generator

> 决策真源：`ADR-X.29`（v0.5 · Proposed）+ `ADR-X.30`（v0.5 · Proposed）；详细契约 `docs/architecture/22-tlm-unit-traffic-generator-design.md`（v0.5）；AC 来源 `.rddf/improvements/cpptlm-tlm-unit-traffic-generator.md`（AC-1~AC-24）。
> 本文只锁定**可执行细节**（文件名 / 类名 / 参数面 / PRNG 定式 / 错误计数 / 测试与闸 / 精确白名单）；与 ADR 冲突时以 ADR 为准。

## 1. 目标与边界

- 首刀 = M1~M5 纵切，交付**跨壳目标形态**：生成器壳 ⇄ Packet ⇄ 对端壳 ⇄ DUT 叶。
- 同壳中间态（master 叶 + DUT 叶同壳）**仅作 M1~M4 验证手段**（测试夹具），不出现在生产拓扑。
- 首刀边界：单拍（`beat_len=0`）· 串行（在途 ≤1，`max_outstanding ∈ [1,1]`）· 跨壳无背压（请求侧 `ready` 恒 1）· 零新 CppHDL 桥（复用既有 `params.backend`）。
- `ADR-X.29` D29-1~D29-9 / `ADR-X.30` D30-1~D30-5 的其余细节**不在本文件重复**（避免第二真源）。

## 2. 文件落点与精确白名单

**允许新增（精确路径）**：

| 路径 | 内容 |
|---|---|
| `include/tlm_unit/mem_mapped_master_leaf.hh` | master L2 `MemMappedMasterLeafBase` |
| `include/tlm_unit/mem_mapped_master_gen_leaf.hh` | master L3 `MemMappedMasterGenLeaf` 声明 |
| `src/tlm_unit/mem_mapped_master_gen_leaf.cc` | master L3 FSM / PRNG / 参数实现 |
| `include/ext/mem_mapped_protocol_exts.hh` | 业务 extension：`MemMappedReqExt` / `MemMappedRespExt` |
| `include/tlm_unit/mem_mapped_traffic_generator_shell.hh` | 生成器壳声明 |
| `src/tlm_unit/mem_mapped_traffic_generator_shell.cc` | 生成器壳实现 + 注册 |
| `include/tlm_unit/mem_mapped_target_shell.hh` | 对端壳声明 |
| `src/tlm_unit/mem_mapped_target_shell.cc` | 对端壳实现 + 注册 |
| `test/test_mem_mapped_traffic_gen_master.cc` | M1/M2 测试（master L2/L3 + 同壳中间态 + PRNG + U8 + inject_illegal） |
| `test/test_mem_mapped_protocol_exts.cc` | M3 业务 extension 测试 |
| `test/test_mem_mapped_traffic_gen_shell.cc` | M4/M5 两壳 + 跨壳 E2E + 复位/四分支/参数 + 探针 |
| `scripts/test/tlm_unit_packet_business_neutral_check.sh` | Packet 层业务无关机械闸（含 selftest 模式） |
| `openspec/changes/cpptlm-tlm-unit-traffic-generator/**` | change 工件（本 change 目录） |
| `.rddf/plans/cpptlm-tlm-unit-traffic-generator.md` | 本 change 实施计划 |

**允许修改（仅指定部位）**：

| 路径 | 改动 |
|---|---|
| `include/core/param_admission.hh` | 追加 2 个壳类型名（`MemMappedTrafficGeneratorShell` / `MemMappedTargetShell`） |
| `src/CMakeLists.txt` | `cpptlm_stream_bundle_leaf` 的源列表追加 3 个 `.cc`（master L3 + 两壳）；**ON 源列表零变更** |
| `test/CMakeLists.txt` | 新增独立测试 target `cpptlm_traffic_generator_tests` + `list(REMOVE_ITEM ...)`（master/shell 两测试源；`test_mem_mapped_protocol_exts.cc` 留在 `cpptlm_tests` 内承载 AC-22 双二进制进程内注册表断言）+ `cpptlm_tests` 链 `cpptlm_stream_bundle_leaf` + `add_test` 注册（3 个 Catch2 + 2 个机械闸 + `traffic_generator_registry_in_cpptlm_tests`） |
| `scripts/README.md` | 通用契约闸表登记新闸 |
| `docs/adr/ADR-X.22-tlm-unit-assembly-surface-contract.md` | **仅**纯 SU append（按 `ADR-X.27` D27-4 先例：⛔ 无 `Superseded-By` 四字段横幅、⛔ 无 §6.1 登记行、不改正文） |
| `openspec/changes/cpptlm-tlm-unit-traffic-generator/specs/tlm-unit-kernel/spec.md` | `## MODIFIED` delta（P0 已生成） |

**零 diff 冻结面**：`include/abi/**` · `include/tlm_legacy/gpu/pcie_endpoint_tlm.h` · `include/bundles/pcie_bundles_tlm.hh` · `include/tlm_legacy/gpu/pcie_display_device.hh` · `include/core/txn_block.hh` · `include/core/payload_type_registry.hh` · `include/core/packet.hh` · `include/core/tlm_unit_codec.hh` · 既有从侧叶/桥（`src/tlm_unit/mem_mapped_ram_leaf*.cc` / `mem_mapped_reg_block_leaf*.cc` / `include/tlm_unit/mem_mapped_leaf.hh` / `mem_mapped_ram_leaf.hh` / `mem_mapped_reg_block_leaf.hh`）· `docs/adr/ADR-X.29`/`ADR-X.30` 正文 · `docs/architecture/22-*.md`（architect 遗留另行处理）。

## 3. 锁定命名（AC 引用点）

| 项 | 锁定值 |
|---|---|
| master L2 | `tlm_unit::mem_mapped::MemMappedMasterLeafBase`（namespace 同从侧 L2） |
| master L3 | `tlm_unit::mem_mapped::MemMappedMasterGenLeaf` |
| 生成器壳 | `tlm_unit::mem_mapped::MemMappedTrafficGeneratorShell` |
| 对端壳 | `tlm_unit::mem_mapped::MemMappedTargetShell` |
| 业务 extension | `tlm_unit::mem_mapped::MemMappedReqExt` / `MemMappedRespExt`（`tlm_extension<T>` 派生） |
| 注册入口 | `void ensure_mem_mapped_traffic_generator_shell_registered();` · `void ensure_mem_mapped_target_shell_registered();`（`std::once_flag`，幂等） |
| `get_module_type()` | 两壳 = 类名字符串（`"MemMappedTrafficGeneratorShell"` / `"MemMappedTargetShell"`） |
| 机械闸脚本 | `scripts/test/tlm_unit_packet_business_neutral_check.sh`（`--selftest` 模式内建双向 fixture） |
| 机械闸 ctest | `tlm_unit_packet_business_neutral_check`（仓内现状）+ `tlm_unit_packet_business_neutral_check_selftest`（双向 fixture） |
| 测试可执行 | `cpptlm_traffic_generator_tests`（独立 target；链 `cpptlm_core` + `cpptlm_stream_bundle_leaf`，ON 时另链既有桥） |
| 测试 ctest 名 | `traffic_generator_master`（`[traffic_gen][master]`）· `traffic_generator_ext`（`[traffic_gen][ext]`）· `traffic_generator_shell`（`[traffic_gen][shell]`） |

## 4. master 叶（M1 · L2 + L3）

### 4.1 master L2 `MemMappedMasterLeafBase`

- 与既有从侧 L2 同构、**方向相反**：5 个 `FlowSlot` 成员（同名 `rd_req_`/`rd_beat_`/`wr_addr_`/`wr_beat_`/`wr_resp_`，同 payload 类型）；`kFlowCount=5` + 5 个 `kIndex*` 常量（同从侧取值）；`kStreamSpecs` 的 `direction` 取反（`rd_req`/`wr_addr`/`wr_beat` = `Out`，`rd_beat`/`wr_resp` = `In`）。
- `LastBeat` 结构体（字段名同从侧：`valid[5]`/`ready[5]`/`fire[5]` + 5 个 `*_payload`）；`last_beat()` / `set_last_beat()`；5 个 `*_slot()` 访问器 + 5 个 `*_payload()` 访问器。
- `tick()` override：L2 空拍；L3 覆写。
- `reset_leaf_state()` override：清 5 槽 + `last_beat_`。
- 继承 `tlm_unit::StreamBundleLeafBase`（L1：`set_stream_adapter` 拒非空 + `do_reset` 编排）。

### 4.2 master L3 `MemMappedMasterGenLeaf`

- 继承 `MemMappedMasterLeafBase`；**无 backend**（无 `params.backend` 键）。
- FSM 五态：`enum class State : std::uint8_t { Idle, WaitReqFire, WaitWrData, WaitRdResp, WaitWrResp };`（迁移表按 doc22 §5）。
- 公开方法：`void comb()`（只写自身槽：Out 槽写 `valid`+`payload`，In 槽写 `ready`；不改 FSM 状态）· `void settle_from_fire()`（只依 `last_beat().fire` 推进 FSM / 收口）· `void tick() override`。
- `tick()` 语义：`comb()` → 生成 `LastBeat` 快照（拍 k，取当前槽字段）→ `settle_from_fire()`。（跨壳时由生成器壳在步骤 2/3/4 调用；同壳中间态由测试夹具按 doc22 §3.2 三相驱动：master `comb()` → 把输出字段拷到 peer 槽 → `peer->tick()` → 把 peer 输出字段拷回 master 槽 → master `settle_from_fire()`。）
- 许可通道：`struct MasterPermit { bool valid = false; std::uint8_t id = 0; };` + `void set_permit(const MasterPermit& p)` / `void clear_permit()`（`permit.valid` 且状态 `Idle` ⇒ 消费一次许可：生成地址/方向、填请求 payload、拉起 `rd_req.valid` 或 `wr_addr.valid`，并锁定协议 `id = permit.id`）。
- `inject_illegal`（bool，默认 `false`）：`permit_index_`（许可消费 0-based 计数）→ `idx % 5` 依次 `out_of_window` / `misaligned` / `bad_size` / `bad_burst` / `reserved_opcode`；**不消耗 PRNG 游标**。
  - `out_of_window`: `addr = window_base + window_size`（RAM `0x400`；RegBlock `0x1000'1000`）
  - `misaligned`: 合法地址 `+ 2`
  - `bad_size`: `size = 1`（合法 `2`）
  - `bad_burst`: `burst = 1`（合法 `Incr = 0`）
  - `reserved_opcode`: `opcode = 0xF`（保留值）
- 单拍：`len = 0`（首刀恒 0）；`wr_beat` 重建时 `last` **显式写 1**；写 `wstrb = 0xF`；写 `opcode = PutFull`、读 `opcode = Get`。
- 同拍不得同时拉起 `rd_req` 与 `wr_addr`（串行 FSM 自然满足）。
- `reset_leaf_state()` override：`MemMappedMasterLeafBase::reset_leaf_state()` + FSM 回 `Idle` + `permit_` 清空 + PRNG 游标回 `rng_seed` + `permit_index_ = 0`。

### 4.3 激励序列单源（PRNG + 地址/方向）

- **PRNG = SplitMix64**（`std::uint64_t rng_state_`，初值 `rng_seed`）：
  ```cpp
  std::uint64_t next_rand() {
      std::uint64_t z = (rng_state_ += 0x9E3779B97F4A7C15ULL);
      z = (z ^ (z >> 30)) * 0xBF58476D1CE4E5B9ULL;
      z = (z ^ (z >> 27)) * 0x94D049BB133111EBULL;
      return z ^ (z >> 31);
  }
  ```
  **只在许可消费时调用一次**（未许可拍 / 重读拍不步进）。⛔ `std::uniform_int_distribution` / `random_device`。
- 取 `r = next_rand()`：
  - 方向：`op_mode ∈ {"read","write"}` ⇒ 固定；`"mixed"` ⇒ `(r & 1) == 0 ? read : write`。
  - 地址：`dut_model == "ram"` ⇒ `idx = (r >> 1) % (addr_span / 4)`，`addr = addr_base + 4 * idx`；`dut_model == "reg_block"` ⇒ `idx = (r >> 1) % 3`，`addr = addr_base + {0x00, 0x0C, 0x10}[idx]`（`read`/`write` 共用地址序列）。
- U8 键（默认值）：`addr_base`（按 `dut_model`：ram `0x0` / reg_block `0x1000'0000`；4B 对齐，否则 `ParamValidationError`）· `addr_span`（RAM 专用；4 的倍数 ∈ `[4,1024]`，默认 `1024`；reg_block 出现 ⇒ `ParamValidationError`）· `op_mode`（`{read,write,mixed}` 默认 `mixed`）· `rng_seed`（uint64 默认 `1`；`0` 与 `UINT64_MAX` 合法）· `inject_illegal`（bool 默认 `false`）。
- **`dut_model`（design 锁定补充键）**：`{"ram","reg_block"}`，默认 `"ram"`；用于「按 DUT 型号定默认地址与地址序列」（同时出现在两壳参数；对端壳用它选叶）。理由：U8 表格的「默认按 DUT 型号」需要一个可配置选择器；该键不改变 U8 四键的键名/域/默认。

## 5. 业务 extension（M3）

- 头 `include/ext/mem_mapped_protocol_exts.hh`，namespace `tlm_unit::mem_mapped`；只 include `tlm_legacy/tlm_stub.hh` + `<cstdint>`；手写 `clone()` / `copy_from()` 并带 `override`；`print()`（可选）。
- `MemMappedReqExt`（`tlm::tlm_extension<MemMappedReqExt>`）：`std::uint8_t opcode` · `size` · `beat_len` · `burst` · `id` · `wstrb`（`std::uint8_t` 各字段）。
- `MemMappedRespExt`：`resp` · `corrupt` · `id` · `last`（`std::uint8_t` / `bool`；具体类型在实现时以「POD 可复制」为准，design 不另锁宽度）。
- ⛔ 不含 `addr`（走 `payload->get_address()`）· `data`（走 `payload->data`）· `TxnBlock` 8 字段。
- `type_id`：两端壳构造期用 `payload_type_registry::register_type`（返回值被使用；⛔ 硬编码数值）。
- 映射（`encode_external_request`：3 参 `(pkt, block, unit_name)` + `Packet::cmd`；`decode_external_*`；`encode_external_response(pkt, block, cmd)` 3 参还原 `cmd` 取自对端壳 side table）。
- `response_status` 二值映射：`Resp ∈ {Okay, ExOkay}` 且 `!corrupt` ⇒ `TLM_OK_RESPONSE`（`0`）；否则 ⇒ `TLM_GENERIC_ERROR_RESPONSE`。
- 扩展挂载：`set_extension` 返回旧指针 ⇒ 必须回收旧指针（按 `include/ext/txn_block_ext.hh:45-50` 体例）。
- 解码后 `get_extension<...>() == nullptr` ⇒ fail-loud（`TlmUnitBoundaryError`）。

## 6. 生成器壳 `MemMappedTrafficGeneratorShell`（M5）

- `TlmUnit` 派生；外部面 = 1 个 `cpptlm::TlmUnitPacketPortInitiator`（标签 `req_out`）；accessor `reqOut()`。
- 内部持 `std::unique_ptr<MemMappedMasterGenLeaf>`（`add_child` 一次）。
- 参数（`on_config_loaded`）：`max_outstanding`（域 `[1,1]`，默认 1）· `num_requests`（≥0，默认 0=不限）· `max_cycles`（≥1，默认 `10000`）· `dut_model` · `addr_base` / `addr_span` / `op_mode` / `rng_seed` / `inject_illegal`（转发给 master 叶：`master_leaf->set_config(...)`；⛔ 透传 `window_*` 禁用键）。
- 每拍 5 步（doc22 §3.4 / ADR-X.29 D29-5）：① `req_out->drainResponse()` → `decode_external_response` → `handle` 四分支；② 相①：响应侧 In 槽 `valid`+`payload`（来自壳内响应暂存 FIFO）+ 请求侧 Out 槽 3 个 `ready` ← 1 + `permit`（`id` 租约）；③ `master_leaf->tick()`；④ 读 `last_beat()`：请求 `fire` ⇒ `beginSelfTxn` → 组包 `encode_external_request` + `MemMappedReqExt` → `req_out->send(pkt)`；响应 `fire` ⇒ `completeRootTxn` + 释放 `id`（**先建映射后解映射**）；⑤ 更新 FIFO/租约表/计数/许可。
- `id` 租约池：16 槽；`id → handle` 与 `handle → id` 两表；分配时机 = **许可下发拍**（随 `MasterPermit.id`）；请求 `fire` 绑 `beginSelfTxn` handle；终结响应 `fire` 释放；⛔ `id = handle & 0xF`；强制下发已租未释放 `id` ⇒ fail-loud；`max_outstanding > 1` ⇒ `ParamValidationError`；运行期饱和节流首刀不可达（语义保留不设测试）。
- 第 4 步之外：`num_requests` 达到后停新 `permit`、排空在途、不抛错；`max_cycles` 自首个 `permit` 拍起算（每 tick `elapsed_cycles_++`），`elapsed_cycles_ >= max_cycles` 且未完成 ⇒ 抛 `TlmUnitBoundaryError`；抛前清理：停许可 → 清本壳在途根 handle（`cleanupRootLocalTxns()`）→ 排空 `req_out` 端口队列。
- 错误计数：`std::uint64_t issuedRequests() const` · `okResponses() const` · `errorResponses() const`（`ok = resp∈{Okay,ExOkay} && !corrupt`；其余含 `SlaveErr`/`DecErr`/`Retry`/`Denied` ⇒ error；终结前者不计重试）。错误响应与 `Retry`/`Denied` 同为终结（不重投、释放 `id`）。
- `handle` 四分支：`Late` ⇒ 排空且不动 `id` 池；`isLocalCompleted` ⇒ fail-loud；`InLedger` ⇒ 核 `ext.id` 与 `handle→id` 一致后 `completeRootTxn`；`Unknown` ⇒ fail-loud。回执异常：同一 `id` 未终结再次 `completed` / `completed` 无 active 租约 ⇒ fail-loud。
- 复位（角色 2）：① 停许可 → ② `cleanupRootLocalTxns()`（**先于** `TlmUnit::do_reset`）→ ③ 清 `id` 表/FIFO/计数 → ④ `TlmUnit::do_reset(config)`。
- 自身 `do_reset` 不重复 `leaf->reset(config)`（`add_child` 递归一次）。
- `ensure_mem_mapped_traffic_generator_shell_registered()`：`std::once_flag` + `ModuleFactory::registerModule<MemMappedTrafficGeneratorShell>`。

## 7. 对端壳 `MemMappedTargetShell`（M4）

- `TlmUnit` 派生；外部面 = 仅 1 个 `cpptlm::TlmUnitPacketPortTarget`（标签 `req_in`）；accessor `reqIn()`；响应经同一 PortPair `req_in->send(rsp)`（⛔ 无 `rsp_out`）。
- `dut_model` ∈ `{ram, reg_block}` 决定内部 `std::unique_ptr<MemMappedSlaveLeafBase>` 的具体叶（`MemMappedRamLeaf` / `MemMappedRegBlockLeaf`）；`backend` 原样转发给该叶（`dut_leaf->set_config({{"backend", kind}})`）。
- 每拍 7 步（doc22 §3.4）：① 请求 FIFO（`req_in->drainRequest()`）+ **单服务槽准入闸**；② `guardIncomingRequest`（`Late` ⇒ 排空释放；`Unknown` ⇒ fail-loud；只读不 upsert）；③ `decode_external_request(..., strict, ...)`；④ 解码 → 写 DUT 叶槽（相①**全量重写** 5 组 `valid`/`ready`）；⑤ `dut_leaf->tick()`；⑥ 读 `last_beat()` 结算；⑦ 组响应（`MemMappedRespExt` + `encode_external_response(pkt, block, cmd)`；`last` 显式置 1）→ `req_in->send(rsp)`。
- 复位（角色 4）：⛔ **禁** `cleanupRootLocalTxns()` / `cleanupRootSubtree()` / `completeRootTxn()`；只清本地服务槽 / 请求 FIFO / 本地表。
- `last` / 拍数一致性校验方 = 壳侧；违例（如单拍 `rd_beat.last == 0`）⇒ fail-loud + 按 `ADR-X.25` D25-3 错误路径清理该根子树。
- `ensure_mem_mapped_target_shell_registered()`（同 `std::once_flag`）。

## 8. 机械闸（M3）

- `scripts/test/tlm_unit_packet_business_neutral_check.sh`：
  - 目标默认：`include/core/packet.hh` `include/core/tlm_unit_codec.hh`（可传参覆盖）；
  - 剥 `//` 与 `/* */` 注释；**不剥字符串字面量**；大小写敏感；`grep -E` 词边界词表 `\b(MemMapped|opcode|wstrb|burst|corrupt|RdReq|RdBeat)\b`；
  - 0 命中 ⇒ exit 0；命中 ⇒ exit 1 并打印 `file:line`；
  - `--selftest`：自造临时 fixture（含禁词红线 case / 仅在注释内禁词的负控 case / 干净 case）逐一断言期望退出码；`--` 退出 0。
- ctest 注册（`test/CMakeLists.txt`）：`tlm_unit_packet_business_neutral_check`（默认目标）+ `..._selftest`。
- `scripts/README.md` 通用契约闸表登记新闸。

## 9. 测试与证据

- `test/test_mem_mapped_traffic_gen_master.cc`（ctest `traffic_generator_master`，标签 `[traffic_gen][master]`）：
  - M1：master L2 5 槽/`LastBeat`/方向反转；同壳中间态三相 + 测试 TU 桩叶（造 `valid && !ready` ≥2 拍 stall，**不进生产库**）；相①全量重写（残留 `wr_addr.valid` 不复现）；`leaf->reset(config)` 一次后无残留；`add_child` 只调一次 / `do_reset` 不重复 reset（用桩叶计数）。
  - M2：FSM 五态迁移全覆盖；`comb`/`settle_from_fire`；串行；同拍不同时 `rd_req`+`wr_addr`；`fire` 来自 `last_beat()`；PRNG 单步进 + golden（同 seed 两次一致，含 `0` 与 `UINT64_MAX`）；U8 键 + 边界（`addr_span=4/1024`、`addr_base=0x3FC`）；`inject_illegal` 五类轮转不耗 PRNG；`max_cycles` 默认 10000；`num_requests` 达量。
- `test/test_mem_mapped_protocol_exts.cc`（ctest `traffic_generator_ext`，标签 `[traffic_gen][ext]`）：
  - 字段逐项 round-trip（`clone_for_split` 深拷贝互不影响 / `set_extension` 旧指针回收无泄漏 / 解码后 extension 非空 fail-loud / `type_id` 幂等注册复用 / ⛔ 不含 8 字段 / 只 include 允许的两头 / `override` / `response_status` 二值）。
- `test/test_mem_mapped_traffic_gen_shell.cc`（ctest `traffic_generator_shell`，标签 `[traffic_gen][shell]`）：
  - M4：target 壳单 Target `req_in` + 同 pair 反向回程 + 壳化前后事务一致 + 两落点守卫负例；重启角色 4（负例：不调三收口 API）。
  - M5：生成器壳 5 步 / 单 `connections[]` 装配 / 无环假阳性 / 错配报错；跨壳端到端（Ram + RegBlock）；`handle` 四分支 + 回执异常；`id` 池 16 槽、分配时机两阶段、⛔ `handle & 0xF` 负例；`max_cycles` 触达失败+清理；`num_requests` 优雅 drain；`saved_cmd == CMD_INVALID`；错误计数器 + `Retry`/`Denied`/`SlaveErr`/`DecErr` 终结；复位角色 2 顺序；公共头探针（`-fsyntax-only` + `-M` 依赖闭包）；`--list-types` 两壳可见；`ensure_*` 幂等；`config_type_registration_check.sh`。
  - **AC-22 双二进制取证口径**（同 `cpptlm-tlm-unit-json-assembly` design §双二进制）：`cpptlm_sim --list-types` 直接输出含两壳；`cpptlm_tests`（Catch2 不接受 `--list-types`）经 `[traffic_gen][ext]` 内进程内 `ModuleFactory::getRegisteredTypes()` 断言（`cpptlm_tests` 链 `cpptlm_stream_bundle_leaf`，`ensure_*_registered()` 链接可达）。
- **ON 手工证据（conditional）**：`params.backend="cpphdl"` 复用既有桥的跨模型对拍（需显式 `CPPHDL_ROOT`；记录 CppHDL `HEAD` 与 `libcpphdl.a` sha256；OFF-only CI 上 Skipped ≠ 通过）。

## 10. 治理义务与已知边界

- `tlm-unit-kernel` spec delta：P0 已生成（`openspec/changes/cpptlm-tlm-unit-traffic-generator/specs/tlm-unit-kernel/spec.md`）。**注**：openspec 1.14.3 的 MODIFIED 场景守恒按场景名键控 ⇒ TUK-01 场景名不能改名；澄清以 **requirement 正文改写 + 新增场景 `TUK-01a` / `TUK-09a`** 落地（既有场景名按守恒保留）。
- `ADR-X.22` 仅纯 SU append；`docs/adr/README.md` §6.1 不新增行；`docs_adr_revision_check.sh` 判据 `:151-155` 纯 SU 插入不触发 `body_changed`。
- 7 条文档闸（AC-14）：`gen_adr_index.py --write/--check` · `docs_adr_index_check.sh` · `docs_index_consistency_check.sh` · `docs_sync_check.sh --strict` · `agents_md_lint.py --all --strict` · `adr_pointer_resolution_check.py` · `docs_adr_revision_check.sh`。
- 已知边界：跨壳无背压（请求侧 `ready` 恒 1）；`max_outstanding=1`；`beat_len=0` 单拍；`U2` / `U9` / `U10` / `U13` / `U14` 外部 backlog（见 improvement）。
- `docs/architecture/22-*.md` §11/§13 已失真（improvement 已起草）⇒ 属 **architect** 文档收口义务，本 change 不修。
