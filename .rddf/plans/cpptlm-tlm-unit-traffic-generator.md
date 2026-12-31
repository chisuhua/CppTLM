# cpptlm-tlm-unit-traffic-generator Implementation Plan

> **For agentic workers:** Implement this plan task-by-task, following the TDD 5-step structure below. Steps use checkbox (`- [x]`) syntax for tracking.

**Goal:** 交付 M1~M5 纵切的跨壳双层流量发生器（生成器壳 ⇄ Packet ⇄ 对端壳 ⇄ DUT 叶）—— master 侧叶（L2+L3+FSM+PRNG 单源）· 业务 extension 承载 · MemMapped 族 target 壳 · 生成器壳（`TxnBlock` 身份/账本/`id` 租约/上界）· 两壳 Packet 接线与事务层判据。

**Architecture:** master L2 (`MemMappedMasterLeafBase`) 与 master L3 (`MemMappedMasterGenLeaf`，无 backend) 落 `cpptlm_stream_bundle_leaf`；两壳 `MemMappedTrafficGeneratorShell` / `MemMappedTargetShell` 落同一叶侧库（`unique_ptr` C++ 成员组合 + `add_child` 一次）；业务 extension 落 `include/ext/`；Packet 层保持业务无关（机械闸）；`ADR-X.22` D6 落点 scoped 调整以纯 SU append 收口。

**Tech Stack:** C++23（两壳/叶、`<print>` 派生链）· Catch2 v3 · CMake 独立测试 target（`cpptlm_traffic_generator_tests`）· OpenSpec `tlm-unit-kernel` MODIFIED delta · bash 机械闸脚本。

> 决策真源：`ADR-X.29`（v0.5 · Proposed）/ `ADR-X.30`（v0.5 · Proposed）；详细契约 `docs/architecture/22-tlm-unit-traffic-generator-design.md`；本 change 锁定细节见 `openspec/changes/cpptlm-tlm-unit-traffic-generator/design.md`。

---

## File Structure

| File | Responsibility |
|---|---|
| `include/ext/mem_mapped_protocol_exts.hh` | `MemMappedReqExt` / `MemMappedRespExt`（`tlm_extension<T>` 派生；只 include `tlm_stub.hh` + `<cstdint>`） |
| `include/tlm_unit/mem_mapped_master_leaf.hh` | master L2 `MemMappedMasterLeafBase`（5 `FlowSlot` + `LastBeat` + 方向反转 `kStreamSpecs`） |
| `include/tlm_unit/mem_mapped_master_gen_leaf.hh` + `src/tlm_unit/mem_mapped_master_gen_leaf.cc` | master L3（五态 FSM + `comb()`/`settle_from_fire()` + SplitMix64 PRNG 单源 + U8 参数 + `inject_illegal`） |
| `include/tlm_unit/mem_mapped_traffic_generator_shell.hh` + `src/tlm_unit/mem_mapped_traffic_generator_shell.cc` | 生成器壳（`req_out` 单 Initiator；`id` 租约池；`handle` 四分支；`max_cycles`/`num_requests`；复位角色 2；错误计数；`ensure_*_registered`） |
| `include/tlm_unit/mem_mapped_target_shell.hh` + `src/tlm_unit/mem_mapped_target_shell.cc` | 对端壳（`req_in` 单 Target + 同 pair 反向回程；`dut_model` 选叶；单服务槽；`last` 校验；复位角色 4；`ensure_*_registered`） |
| `include/core/param_admission.hh` | 追加两壳类型名 |
| `src/CMakeLists.txt` | `cpptlm_stream_bundle_leaf` 源列表追加 3 个 `.cc`；ON 源列表零变更 |
| `test/test_mem_mapped_traffic_gen_master.cc` | M1/M2 测试 |
| `test/test_mem_mapped_protocol_exts.cc` | M3 测试（extension 字段/纪律） |
| `test/test_mem_mapped_traffic_gen_shell.cc` | M4/M5 测试（两壳 + E2E + 复位 + 探针 + governance 面） |
| `test/CMakeLists.txt` | 独立 target + `list(REMOVE_ITEM ...)` + ctest 注册（3 Catch2 + 2 闸） |
| `scripts/test/tlm_unit_packet_business_neutral_check.sh` | Packet 层业务无关机械闸 + `--selftest` |
| `scripts/README.md` | 通用契约闸表登记新闸 |
| `docs/adr/ADR-X.22-tlm-unit-assembly-surface-contract.md` | 纯 SU append（无四横幅 / 无 §6.1 / 不改正文） |
| `openspec/changes/cpptlm-tlm-unit-traffic-generator/specs/tlm-unit-kernel/spec.md` | `## MODIFIED` delta（P0 已生成） |

---

### Task 1: 业务 extension 头 + 往返/纪律测试（M3 前半）

**Files:**
- Create: `include/ext/mem_mapped_protocol_exts.hh`
- Create: `test/test_mem_mapped_protocol_exts.cc`

- [x] **Step 1: Write the failing test**

`test/test_mem_mapped_protocol_exts.cc`（标签 `[traffic_gen][ext]`）：字段集断言（`MemMappedReqExt` 含 `opcode/size/beat_len/burst/id/wstrb`；`MemMappedRespExt` 含 `resp/corrupt/id/last`）· `clone()` 深拷贝互不影响 · `copy_from()` 逐字段 · `set_extension` 旧指针回收 · `clone_for_split` 后两 payload 的 extension 独立 · `get_extension<T>() == nullptr` 时解码侧 fail-loud 判据 · 静态检查（头只 include `tlm_stub.hh` + `<cstdint>`；`clone`/`copy_from` 带 `override`；⛔ 无 `TxnBlock` 8 字段名）。

- [x] **Step 2: Run test to verify it fails**

`cmake --build build -j"$($HOME/.config/opencode/scripts/build-budget.sh)" --target cpptlm_traffic_generator_tests`（先建 target）→ 编译失败（头不存在）。

- [x] **Step 3: Write minimal implementation**

新建 `include/ext/mem_mapped_protocol_exts.hh`；`register_type` 用法由壳侧构造期调用；`type_id` 获取经 `payload_type_registry::register_type("MemMappedReqExt")` 返回值（⛔ 硬编码）。

- [x] **Step 4: Run test to verify it passes**

`./build/bin/cpptlm_traffic_generator_tests "[traffic_gen][ext]"` → 全绿。

- [x] **Step 5: Commit（工具层验证门）**

`git add` 后单独 `git commit`（commit 单独成段，见根纪律）。

### Task 2: master L2 + master L3（M1/M2）+ 同壳中间态夹具

**Files:**
- Create: `include/tlm_unit/mem_mapped_master_leaf.hh`
- Create: `include/tlm_unit/mem_mapped_master_gen_leaf.hh`
- Create: `src/tlm_unit/mem_mapped_master_gen_leaf.cc`
- Create: `test/test_mem_mapped_traffic_gen_master.cc`

- [x] **Step 1: Write the failing test**

`test/test_mem_mapped_traffic_gen_master.cc`（`[traffic_gen][master]`）：master L2 5 槽方向反转 + `LastBeat`；**测试 TU 桩叶**制造 `valid && !ready` ≥2 拍 stall（不进生产库）；同壳中间态三相 + 两侧同拍同 `fire`；相①全量重写（残留 `wr_addr.valid` 不复现）；`leaf->reset(config)` 一次后无残留；`add_child` 一次 / `do_reset` 不重复 reset（桩叶 pin 计数）；FSM 五态迁移全覆盖；`comb()`/`settle_from_fire()`；同拍不同时 `rd_req`+`wr_addr`；`fire` 取自 `last_beat()`；SplitMix64 golden（同 `rng_seed` 两次逐笔相同；`rng_seed = 0` / `UINT64_MAX`）；PRNG 只许可消费步进一次；U8 键值域/默认；`inject_illegal` 五类轮转且不耗 PRNG；`max_cycles` 默认 `10000`；`num_requests` 达量。

- [x] **Step 2: Run test to verify it fails**

`build/bin/cpptlm_traffic_generator_tests "[traffic_gen][master]"` → 编译失败（master 头不存在）。

- [x] **Step 3: Write minimal implementation**

按 `design.md` §4 实现：`MemMappedMasterLeafBase`（L2）+ `MemMappedMasterGenLeaf`（L3：五态 `State`、`comb()`/`settle_from_fire()`/`tick()`、`MasterPermit`、SplitMix64、U8 参数校验、`inject_illegal` 五类、`reset_leaf_state()`）。

- [x] **Step 4: Run test to verify it passes**

`build/bin/cpptlm_traffic_generator_tests "[traffic_gen][master]"` → 全绿。

- [x] **Step 5: Commit**

`git add` + 单独 `git commit`。

### Task 3: 生成器壳（M5 壳侧：id 租约 / 四分支 / 上界 / 复位角色 2）

**Files:**
- Create: `include/tlm_unit/mem_mapped_traffic_generator_shell.hh`
- Create: `src/tlm_unit/mem_mapped_traffic_generator_shell.cc`
- Create: `test/test_mem_mapped_traffic_gen_shell.cc`（本 task 先建，后续 task 追加）

- [x] **Step 1: Write the failing test**

`[traffic_gen][shell]`（生成器壳板）：5 步顺序（用 record 顺序的可观测桩/钩子）；`id` 池 16 槽 + `id↔handle` 两表；分配时机 = 许可下发拍（两阶段断言）；请求 `fire` 绑 `beginSelfTxn` handle；终结响应 `fire` 释放 + `completeRootTxn`；⛔ `handle & 0xF` 负例；强制下发已租未释放 `id` ⇒ fail-loud；`max_outstanding` 越界 ⇒ `ParamValidationError`；`num_requests` 优雅 drain；`max_cycles` 触达 fail-loud + 清理解析断言；`handle` 四分支（Late/`isLocalCompleted`/`InLedger`/Unknown）+ 回执异常；`saved_cmd == CMD_INVALID`；`cmd` 来源；错误计数 `okResponses`/`errorResponses`；`Retry`/`Denied`/`SlaveErr`/`DecErr` 终结；角色 2 复位顺序（`cleanupRootLocalTxns` 先于 `TlmUnit::do_reset`）；`do_reset` 不重复 reset 子叶。

- [x] **Step 2: Run test to verify it fails**

编译失败（壳头不存在）。

- [x] **Step 3: Write minimal implementation**

按 `design.md` §6 实现：`MemMappedTrafficGeneratorShell`（`req_out_` 单 Initiator；`unique_ptr<MemMappedMasterGenLeaf>`；`on_config_loaded` 参数拆包；`tick` 5 步；`do_reset` 角色 2；`ensure_mem_mapped_traffic_generator_shell_registered()`）。

- [x] **Step 4: Run test to verify it passes**

`build/bin/cpptlm_traffic_generator_tests "[traffic_gen][shell]"` → 生成器壳用例全绿。

- [x] **Step 5: Commit**

`git add` + 单独 `git commit`。

### Task 4: 对端壳 + DUT 叶接入（M4：单 Target / 单服务槽 / `last` 校验 / 角色 4）

**Files:**
- Create: `include/tlm_unit/mem_mapped_target_shell.hh`
- Create: `src/tlm_unit/mem_mapped_target_shell.cc`
- Modify: `test/test_mem_mapped_traffic_gen_shell.cc`

- [x] **Step 1: Write the failing test**

`[traffic_gen][shell]`（对端壳板）：外部面仅 `req_in` 单 Target（⛔ 无 `rsp_out`）；`req_in->send(rsp)` 同 pair 反向回程可被对端 `drainResponse()` 收到；`dut_model` ∈ `{ram, reg_block}` 选叶；单服务槽准入闸（在服务期间新请求留队）；`guardIncomingRequest` 分支；相①全量重写 5 组 `valid`/`ready`；`last` / 拍数一致性违例 ⇒ fail-loud + 清根子树；壳化前后 DUT 事务语义一致；复位角色 4 负例（不调 3 个收口 API）；FIFO 非空复位后不残留。

- [x] **Step 2: Run test to verify it fails**

编译失败（target 壳头不存在）。

- [x] **Step 3: Write minimal implementation**

按 `design.md` §7 实现；`ensure_mem_mapped_target_shell_registered()`。

- [x] **Step 4: Run test to verify it passes**

`build/bin/cpptlm_traffic_generator_tests "[traffic_gen][shell]"` → 全绿。

- [x] **Step 5: Commit**

`git add` + 单独 `git commit`。

### Task 5: CMake 接线 / 注册 / 准入 / 跨壳 E2E + 事务层判据（M5）

**Files:**
- Modify: `test/CMakeLists.txt`
- Modify: `src/CMakeLists.txt`
- Modify: `include/core/param_admission.hh`
- Modify: `test/test_mem_mapped_traffic_gen_shell.cc`
- Create/Modify: `scripts/test/tlm_unit_packet_business_neutral_check.sh`（Task 6 实际创建）

- [x] **Step 1: Write the failing test**

跨壳 E2E（`[traffic_gen][shell]`）：生成器壳 → Packet → 对端壳 → DUT 叶 → 响应回生成器壳（Ram 与 RegBlock 两型号）；`handle` 往返一致；`id` 跨壳保真；事务层判据（响应 payload / `resp` / `corrupt` / `id` 回显 / 回读序列副作用 / 完成与否；⛔ 不逐拍比对；⛔ 不跨型号）；同配置两次运行 hash 相同；0/1 拍交付「响应与请求 `fire` 同拍到达」构造；`params.backend="cpphdl"` OFF 抛 `ParamValidationError`；JSON 装配 1 条 `connections[]`（`gen.req_out → peer.req_in`）+ 无环假阳性 + canonical 角色错配报错；两壳 `ensure_*_registered()` 幂等 + 经其装配可链接；`--list-types` 含两壳；`config_type_registration_check.sh` 绿。

- [x] **Step 2: Run test to verify it fails**

`cmake --build build -j"$($HOME/.config/opencode/scripts/build-budget.sh)" --target cpptlm_traffic_generator_tests` → 链接失败/用例红。

- [x] **Step 3: Write minimal implementation**

`test/CMakeLists.txt` 增独立 target（把 3 个 `test_mem_mapped_*.cc` 从 `TEST_SOURCES` `REMOVE_ITEM`）+ 3 个 ctest；`src/CMakeLists.txt` 叶库源列表追加 3 `.cc`；`param_admission.hh` 追加两壳类型名。

- [x] **Step 4: Run test to verify it passes**

`ctest --test-dir build -R "traffic_generator" --output-on-failure` → 全绿；`bash scripts/test/config_type_registration_check.sh` 绿。

- [x] **Step 5: Commit**

`git add` + 单独 `git commit`。

### Task 6: Packet 层业务无关机械闸 + ctest 注册

**Files:**
- Create: `scripts/test/tlm_unit_packet_business_neutral_check.sh`
- Modify: `test/CMakeLists.txt`
- Modify: `scripts/README.md`

- [x] **Step 1: Write the failing test**

`bash scripts/test/tlm_unit_packet_business_neutral_check.sh --selftest` 先实现自测：合成 fixture（含禁词 → 红；仅注释内禁词 → 绿；干净 → 绿）；仓内目标现状 → 绿。

- [x] **Step 2: Run selftest to verify it fails**

脚本不存在 → 失败。

- [x] **Step 3: Write minimal implementation**

按 `design.md` §8：剥 `//` + `/* */` 注释（⛔ 不剥字符串字面量）→ 大小写敏感 `\b(MemMapped|opcode|wstrb|burst|corrupt|RdReq|RdBeat)\b`；退出码 0/1/2；`--selftest` 双向载体。

- [x] **Step 4: Run to verify it passes**

`bash scripts/test/tlm_unit_packet_business_neutral_check.sh --selftest` 绿；`ctest --test-dir build -R tlm_unit_packet_business_neutral_check` 绿；`scripts/README.md` 登记行在。

- [x] **Step 5: Commit**

`git add` + 单独 `git commit`。

### Task 7: 公共头探针（AC-16）+ 治理/文档面

**Files:**
- Edit: `docs/adr/ADR-X.22-tlm-unit-assembly-surface-contract.md`（纯 SU append）
- Edit: `openspec/changes/cpptlm-tlm-unit-traffic-generator/specs/tlm-unit-kernel/spec.md`（复核 P0 产物）
- Verify: 7 条文档闸 + 白名单 + 冻结面

- [x] **Step 1: Write the failing test / probe**

新增公共头探针（落 `test/test_mem_mapped_traffic_gen_shell.cc` 的静态检查段或独立命令行）：非壳头（master L2/L3、`mem_mapped_protocol_exts.hh`）两条命令 —— `-std=c++23 -fsyntax-only` 自包含 + `-M` 依赖闭包不含 `CPPHDL_ROOT`/`/CppHDL/`/`core/module_factory.hh`/`print`；壳头豁免 `module_factory.hh`/`print` 两项但仍须过前两条（无 CppHDL 路径）。

- [x] **Step 2: Run to verify it fails**

- [x] **Step 3: Write minimal implementation**

`ADR-X.22` 纯 SU append（按 `ADR-X.27` D27-4 先例：⛔ 无 `Superseded-By` 四字段横幅、⛔ 无 §6.1 登记行、不改正文）；复核 spec delta 措辞（requirement 正文改写 + `TUK-01a`/`TUK-09a` 场景）。

- [x] **Step 4: Run all verification**

`./build.sh && ./test.sh`（或 `ctest` 目标集）· 7 条文档闸 · `git diff --name-only <base>` + `git ls-files --others --exclude-standard` 对白名单 · 冻结面零 diff · 无新增 `TODO`/`FIXME`/`.disabled` · 无临时调试残留。

- [x] **Step 5: Commit**

`git add` + 单独 `git commit`；归档前由 verifier 复核 AC-1~AC-24。

### Task 8: 收口（验收轮 + 归档准备）

**Files:**
- Create: `.rddf/reviews/cpptlm-tlm-unit-traffic-generator-verify.md`（verifier）
- Archive: `openspec/changes/cpptlm-tlm-unit-traffic-generator/`

- [ ] **Step 1: Verify acceptance**

verifier 按 `AC-1~AC-24` 逐条取证（OFF 可机判 + ON 手工证据 conditional），失败回 Task 1~7。

- [ ] **Step 2: Archive**

`openspec archive`（delta 合入 main specs）+ `ADR-X.22` 纯 SU append 已在 Task 7。

- [ ] **Step 3: Post-archive**

`rddf` 归档收口 + iteration.json 状态 + 台账记录。

---

## 关键约束速查（实现时逐条对照）

- **零新 CppHDL 桥**：无新文件引入 CppHDL；ON 源列表零变更；⛔ `include/ch-verif/` / `MemMappedDriver` 引入 TLM 侧。
- **⛔ `addr` / `data` 进业务 extension**（`addr` → `payload->get_address()`，`data` → `payload->data`）；`beat_len` 恒 0（生成侧）；`last` 重建 `wr_beat` 时显式置 1。
- **⛔ `TLM_OK_RESPONSE` 方向**：`TLM_OK_RESPONSE = 0`，二值映射写死（⛔ 不用「>0 为 OK」）。
- **⛔ `id = handle & 0xF`**；`id` 分配时机 = 许可下发拍；`handle` 四分支按 order。
- **复位**：生成器壳角色 2（`cleanupRootLocalTxns` 先于 `TlmUnit::do_reset`）；对端壳角色 4（⛔ 三个收口 API）；`add_child` 一次 ⇒ 壳 `do_reset` 不重复 `leaf->reset()`。
- **参数面**：壳按 keys 归属拆包转发；`window_*` 禁用键 ⇒ `ParamValidationError`；`max_outstanding ∈ [1,1]`；`max_cycles` 默认 `10000`。
- **机械闸**：剥注释（不剥字符串字面量）+ 大小写敏感 + `\b` 词表闭合。
- **白名单/冻结面**（见 `design.md` §2）：不落白名单的改动一律回滚；`ADR-X.22` 仅纯 SU append。
