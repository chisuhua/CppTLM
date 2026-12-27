# cpptlm-test-regression-restoration — TDD 5-step Plan

**Goal:** 恢复失守的回归保护：4 个被注释 `TEST_CASE` 恢复执行、`REQUIRE(true)`/`CHECK(true)` 零命中、9 个 SUCCEED-only 空壳补行为断言、6 处环境 `SKIP` 分离、`cpptlm/tests/` 二选一落地、桩 vs 真实对照补齐、加一条常驻闸。

**Architecture:** 纯测试面改动（`test/` + `scripts/test/test_off.sh` + `cpptlm/config/` 处置 + 1 个新闸脚本）；**零生产代码改动**（除非按当前 API 契约复核命中「实现漂移」⇒ 停下按 §实施阶段新发现 路由，⛔ 不得为让测试变绿而改断言）。

**Tech Stack:** Catch2 v3.7.0（amalgamated）· CMake/ctest · pytest（Python 侧）· bash 契约闸（`scripts/test/`）

---

## 0. 待裁决（HARD pause 点，不静默绕过）

- [ ] **D1（AC-6）**：`cpptlm/tests/` 二选一 —— **(a) 纳入**：`scripts/test/test_off.sh:84` 的 pytest 调用加入 `cpptlm/tests/` + 修 `cpptlm/config/topologies.py:44` 的 import（`scripts.topology_generator` → `scripts/topology/topology_generator.py` 的实际导入路径）；或 **(b) 退役**：删 `cpptlm/tests/` + 移除 `cpptlm/config/topologies.py` 的 import。**由用户裁决**（proposal AC-6）。
- [ ] **D2（AC-3）**：9 个空壳最多 ≤2 个 deferral（含 {项, 理由, 被否掉的替代方案, 接受人, 到期复核点}）—— **由用户裁决**。

## 1. 基线（2026-12-27 @ main `134acc80` 实测）

- 弱断言：`grep -rnE '^\s*(REQUIRE|CHECK)\(true\)' test/test_*.cc` = **28** 行 / 8 文件（`test_cep_ssp_driven_engine.cc:154` · `test_debug_log_system.cc:62/73/84/103/133` · `test_display_device_injection.cc:82/174` · `test_i_compute_device_interface.cc:91` · `test_pcie_flr_e2e.cc:60/73` · `test_sm_modules.cc:17..105`(12) · `test_streaming_multiprocessor_tlm.cc:32/39/127/135` · `test_tlm_unit_packet_plane.cc:215`）—— AC-4 要求改后 **= 0**
- 4 个被注释 TEST_CASE：`test/test_phase6_regression.cc:56` / `:77` / `:133` / `:223`
- `test/test_packet_pool.cc:167-171`：注释块内含 `//     REQUIRE(true); // 保持测试结构完整性`
- 9 个 SUCCEED-only 空壳：
  `test/test_dgpu_board_no_legacy_flags.cc:16,23` · `test/test_pm4_dispatch_dma_req.cc:105` · `test/test_phase3_critical_fixes.cc:123` · `test/test_minimal_dgpu_soc_characterization.cc:93` · `test/test_pcie_endpoint_bar_store_3d_key.cc:153` · `test/test_gpu_mesh_noc_tlm.cc:129` · `test/test_apu_soc_top.cc:67` · `test/test_dgpu_board_shell_abi.cc:284`
- 6 处 `SKIP(...)`：`test/test_cpptlm_dma_translate_cb_real.cc:55/74/92`（3 个 TEST_CASE）· `test/test_pcie_iommu_translation.cc:57/76/95`（3 个 TEST_CASE）
- `cpptlm/tests/`：6 文件（`test_config.py` `test_result.py` `test_run_context.py` `test_simulation_runner.py` `test_visualization.py`）；`scripts/test/test_off.sh:84` 的 pytest 只有 `cpptlm_config/tests/ test/python/`
- `test/test_response_path.cc`（32 行）· `test/test_stats_accuracy.cc`（78 行）均 `#include "mock_modules.hh"`

## File Structure

| File | 动作 | 职责 |
|---|---|---|
| `test/test_phase6_regression.cc` | Modify | 恢复 4 个被注释 `TEST_CASE`（按当前 API 重写） |
| `test/test_packet_pool.cc` | Modify | `REQUIRE(true)` 占位 → 真实 `PortStats` E2E delay 断言 |
| 8 个含 `REQUIRE(true)` 的 test 文件 | Modify | 恒真断言 → 行为断言 / 编译门卫改形 |
| 9 个空壳 test 文件 | Modify | 补状态/计数/输出值断言 |
| `test/test_cpptlm_dma_translate_cb_real.cc` · `test/test_pcie_iommu_translation.cc` | Modify | 环境 SKIP → 前置检查 + 独立标签 |
| `test/test_response_path.cc` · `test/test_stats_accuracy.cc` | Modify | 补 ≥1 条不用 `mock_modules.hh` 的真实模块用例 |
| `scripts/test/test_off.sh` · `cpptlm/tests/**` · `cpptlm/config/topologies.py` | Modify/Delete（按 D1 裁决） | `cpptlm/tests/` 纳入或退役 |
| 新闸脚本（`scripts/test/weak_assertion_gate_check.sh` 或等价） | Create | 「测试名承诺 vs 断言实际」常驻闸 |

---

### Task 1 — 基线快照与弱断言/空壳盘点（取证）

**Files:**
- Read: `test/test_phase6_regression.cc` · `test/test_packet_pool.cc` · 8 个弱断言文件 · 9 个空壳文件 · 2 个 SKIP 文件
- Create: `/tmp/opencode/c4_baseline.txt`（取证，不入库）

- [ ] **Step 1: 采集弱断言基线**
  Run: `cd /workspace/main/CppTLM && grep -rnE '^\s*(REQUIRE|CHECK)\(true\)' test/test_*.cc | tee /tmp/opencode/c4_weak_baseline.txt | wc -l`
  Expected: `28`

- [ ] **Step 2: 采集注释回归基线**
  Run: `./build/bin/cpptlm_tests --list-tests | grep -c 'REGRESSION:'`
  Expected: 记录 before 值（现存未注释 11 个；AC-1 要求恢复的 4 个名字出现在列表且 `grep -c 'REGRESSION:' ≥ 4`）

- [ ] **Step 3: 逐条核对 improvement 4.3/4.4/4.5 的行号与内容**
  Run: `grep -rn 'SUCCEED' <9 文件>` · `grep -n 'SKIP' <2 文件>` · `ls cpptlm/tests/`
  Expected: 与 §1 基线表一致（若有偏移，以本步实测为准并记录）

- [ ] **Step 4: 记录 ctest 基线失败集（AC-8 判据）**
  Run: `ctest --test-dir build --output-on-failure -j1 2>&1 | tee /tmp/opencode/c4_ctest_baseline.log | tail -15`
  Expected: 记录失败条目集合（基线 7 条为 improvement 口径；以本步实测为准）

- [ ] **Step 5: 无提交**

---

### Task 2 — 恢复 4 个被注释 TEST_CASE（AC-1）

**Files:**
- Modify: `test/test_phase6_regression.cc:56-87`（2 个）、`:133-156`、`:223-256`

- [ ] **Step 1: 核对当前 API 契约（⛔ 不照抄注释旧签名）**
  Run:
  ```bash
  grep -n 'set_transaction_id\|get_transaction_id\|set_fragment_info\|is_fragmented\|get_group_key' include/core/packet.hh
  grep -n 'create_error_context' include/ext/error_context_ext.hh
  grep -n 'create_transaction\|complete_transaction\|record(' include/framework/transaction_tracker.hh
  ```
  Expected: 四组 API 存在。已变契约点（ADR-X.20 A-22③④）：
  - `Packet::set_transaction_id` **不再写 `stream_id`**，**不再自动创建 `TransactionContextExt`**（身份只落 `TxnBlockExt`）
  - `TransactionTracker::create_transaction(source, type)` 新签名（无 payload 参数）；查询用 `record(handle)`（返回 `std::optional<TxnRecord>`）
  - `TxnRecord::is_complete`；`DebugTracker::initialize(bool,bool,bool)` / `record_error(payload, code, message, module)` / `error_count()` / `reset_for_testing()`

- [ ] **Step 2: 取消注释并按新契约重写（示例，实现前按 Step 1 结果核对）**
  ```cpp
  TEST_CASE("REGRESSION: Packet transaction_id", "[regression][phase3]") {
      tlm::tlm_generic_payload payload;
      Packet* pkt = new Packet(&payload, 0, PKT_REQ);
      REQUIRE(pkt->get_transaction_id() == 0);
      pkt->set_transaction_id(100);
      REQUIRE(pkt->get_transaction_id() == 100);
      REQUIRE(pkt->stream_id == 0);                 // 不再同步 stream_id
      TransactionContextExt* ext = nullptr;
      payload.get_extension(ext);
      REQUIRE(ext == nullptr);                      // 不再自动创建 TransactionContextExt
      delete pkt;
  }

  TEST_CASE("REGRESSION: Packet 分片支持", "[regression][phase3]") {
      tlm::tlm_generic_payload payload;
      Packet* pkt = new Packet(&payload, 0, PKT_REQ);
      pkt->set_transaction_id(7);
      pkt->set_fragment_info(1, 4);
      REQUIRE(pkt->is_fragmented() == true);
      REQUIRE(pkt->get_group_key() == 7);           // parent==0 ⇒ 自身 handle
      delete pkt;
  }

  TEST_CASE("REGRESSION: ErrorContextExt 创建", "[regression][phase4]") {
      auto* null_ext = create_error_context(nullptr, ErrorCode::COHERENCE_STATE_VIOLATION,
                                            "Test error", "cache");
      REQUIRE(null_ext == nullptr);
      tlm::tlm_generic_payload payload;
      auto* ext = create_error_context(&payload, ErrorCode::COHERENCE_STATE_VIOLATION,
                                       "Test error", "cache");
      REQUIRE(ext != nullptr);
      REQUIRE(ext->error_code == ErrorCode::COHERENCE_STATE_VIOLATION);
      REQUIRE(ext->error_category == ErrorCategory::COHERENCE);
      delete ext;
  }

  TEST_CASE("REGRESSION: 交易 + 错误集成", "[regression][integration]") {
      auto& txn_tracker = TransactionTracker::instance();
      auto& err_tracker = DebugTracker::instance();
      err_tracker.reset_for_testing();
      err_tracker.initialize(true, true, false);
      tlm::tlm_generic_payload payload;
      const uint64_t tid = txn_tracker.create_transaction("cpu", "READ");
      Packet* pkt = new Packet(&payload, 0, PKT_REQ);
      pkt->set_transaction_id(tid);
      pkt->set_error_code(ErrorCode::TRANSPORT_TIMEOUT);
      err_tracker.record_error(&payload, ErrorCode::TRANSPORT_TIMEOUT, "Timeout", "router");
      txn_tracker.complete_transaction(tid);
      auto rec = txn_tracker.record(tid);
      REQUIRE(rec.has_value());
      REQUIRE(rec->is_complete == true);
      REQUIRE(err_tracker.error_count() >= 1);
      delete pkt;
  }
  ```

- [ ] **Step 3: 构建**
  Run: `cd /workspace/main/CppTLM && nice -n 10 cmake --build build -j"$($HOME/.config/opencode/scripts/build-budget.sh)" 2>&1 | tail -5`
  Expected: rc=0

- [ ] **Step 4: 验证 4 个用例出现在列表并执行**
  Run: `./build/bin/cpptlm_tests --list-tests | grep -c 'REGRESSION:'`（before+4）；`./build/bin/cpptlm_tests "[regression]"`；`grep -c 'REQUIRE' test/test_phase6_regression.cc`
  Expected: 4 个名字均在列表；`[regression]` 全绿；4 个用例各 ≥1 条 `REQUIRE`（若红 ⇒ 按「当前 API 契约」判 实现漂移 vs 契约演进，⛔ 不改断言凑绿）

- [ ] **Step 5: 无提交**

---

### Task 3 — `REQUIRE(true)` / `CHECK(true)` 清零（AC-2 + AC-4）

**Files:**
- Modify: `test/test_packet_pool.cc:167-171` + 8 个含恒真断言的文件（见 §1）

- [ ] **Step 1: `test_packet_pool.cc` 占位 → 真实 `PortStats` E2E delay 断言**
  `PortStats` 字段：`total_delay` / `min_delay` / `max_delay`（`include/core/port_stats.hh`）；`MasterPort::getStats()`（`include/core/master_port.hh`）。删除注释块中的 `REQUIRE(true)`，改为具体数值断言（收包 `src_cycle`=10 / `dst_cycle`=25 ⇒ `total_delay == 15`，如现有 `getDelayCycles`/`getEnd2EndCycles` 断言可复用的写法）。

- [ ] **Step 2: 8 个文件的 28 处恒真断言逐个处置**（`test_cep_ssp_driven_engine.cc` `test_debug_log_system.cc` `test_display_device_injection.cc` `test_i_compute_device_interface.cc` `test_pcie_flr_e2e.cc` `test_sm_modules.cc` `test_streaming_multiprocessor_tlm.cc` `test_tlm_unit_packet_plane.cc`）
  - 有状态可查的：改为真实行为断言（如 `test_sm_modules.cc` 的 tick 后状态/计数、`test_pcie_flr_e2e.cc` 的 config space 读值）
  - 纯编译门卫（`static_assert`/`static_assert` + `REQUIRE(true)`）：删去 `REQUIRE(true)`，在用例名或注释标注「编译门卫」（`static_assert` 已是编译期判据）
  - ⛔ 不得用「非负/非空」类脆弱断言替代；⛔ 不得新加 `REQUIRE(true)`

- [ ] **Step 3: 构建 + 跑受影响标签**
  Run: `nice -n 10 cmake --build build -j"$($HOME/.config/opencode/scripts/build-budget.sh)"`；`./build/bin/cpptlm_tests "[packet][pool]"`；`./build/bin/cpptlm_tests "[sm-unit]"`；`./build/bin/cpptlm_tests "[pcie][flr]"`
  Expected: rc=0，相关用例全绿

- [ ] **Step 4: AC 取数**
  Run: `grep -n 'REQUIRE(true)' test/test_packet_pool.cc`（空）；`grep -rnE '^\s*(REQUIRE|CHECK)\(true\)' test/test_*.cc | wc -l`（= 0）
  Expected: AC-2 / AC-4 满足

- [ ] **Step 5: 无提交**

---

### Task 4 — 9 个 SUCCEED-only 空壳补行为断言（AC-3）

**Files:** 见 §1 的 9 个文件（8 个文件 9 个位置）

- [ ] **Step 1: 逐个读取当前用例，确认可断言的**状态/计数/输出值**
  Run: `sed -n '1,40p' <file>` 等逐文件读
  Expected: 目标 ≥7 个有真实断言；≤2 个 deferral 候选先列给用户（D2）

- [ ] **Step 2: 补行为断言（示例）**
  - `test_gpu_mesh_noc_tlm.cc:119`：tick 5 次后断言 `cycle` 计数/状态变化（当前值 +5 或可观测计数）
  - `test_apu_soc_top.cc:57`：`eq.run(1000)` 后断言周期计数器 / 模块状态
  - `test_pm4_dispatch_dma_req.cc:93`：9 枚举值 → `STATIC_REQUIRE`/逐值断言（编译期 + 运行期）
  - `test_dgpu_board_shell_abi.cc:281`：断言 API 移除（编译门卫标注）或 `static_assert` 替代
  - 其余按同法（⛔ 不写「非负/非空」；⛔ 不改行为）
- [ ] **Step 3: 构建 + 跑相关标签**
  Expected: rc=0，相关用例全绿
- [ ] **Step 4: AC-3 取数**
  Run: 逐个 `grep -nE 'REQUIRE|CHECK|STATIC_REQUIRE' <9 文件>`；deferral（若有）写入验收报告（含 5 字段）
  Expected: ≥7 有行为断言；deferral ≤2 且经用户裁决
- [ ] **Step 5: 无提交**

---

### Task 5 — 6 处环境 SKIP 分离（AC-5）

**Files:**
- Modify: `test/test_cpptlm_dma_translate_cb_real.cc`（3 个 TEST_CASE：`:51` `:70` `:88`）
- Modify: `test/test_pcie_iommu_translation.cc:92`（3 个 TEST_CASE：`:53` `:72` `:92`）

- [ ] **Step 1: 确认 6 处 SKIP 的形态**
  Run: `grep -n 'SKIP(' test/test_cpptlm_dma_translate_cb_real.cc test/test_pcie_iommu_translation.cc`
  Expected: 6 处，条件均为 `cpptlm_emulator_create(nullptr) == nullptr`
- [ ] **Step 2: 改为「前置检查 + 独立标签」**
  给 6 个 TEST_CASE 增加独立标签（如 `[env-dependent]`）；把 `SKIP(...)` 改为可见的前置检查（如 `WARN("ENV_UNAVAILABLE: cpptlm_emulator_create returned nullptr"); return;`）+ 保持对真实路径的断言不变（环境可用时照常断言）
  ⛔ 不得把功能失败也归入该标签
- [ ] **Step 3: 构建 + 跑两组标签**
  Run: `./build/bin/cpptlm_tests "[env-dependent]"`；`./build/bin/cpptlm_tests "[dma_translate]"`；`./build/bin/cpptlm_tests "[iommu]"`
  Expected: 全绿；环境不可用情况下输出含 `ENV_UNAVAILABLE` 标记（CI 可区分）
- [ ] **Step 4: AC-5 取数**
  记录新标签可被 `--list-tests`/ctest 报告区分（`./build/bin/cpptlm_tests "[env-dependent]" --list-tests` 可单列）
  Expected: 6 个用例在独立标签下；CI 输出里可区分「环境不可用」与「功能失败」
- [ ] **Step 5: 无提交**

---

### Task 6 — `cpptlm/tests/` 裁决落地（AC-6）〔D1 待用户裁决〕

**Files:** `scripts/test/test_off.sh:84` · `cpptlm/tests/**` · `cpptlm/config/topologies.py:44`

- [ ] **Step 1: 用户裁决（D1）**：向用户呈现 (a) 纳入 / (b) 退役 二选一 —— ⛔ 不得自行选
- [ ] **Step 2: 按裁决执行**
  - (a)：`test_off.sh:84` 的 pytest 调用加入 `cpptlm/tests/`；修 `cpptlm/config/topologies.py:44` 的 import；`python3 -m pytest cpptlm/tests/ -q` 全绿
  - (b)：删除 `cpptlm/tests/` 目录；移除 `cpptlm/config/topologies.py` 的 import；记录覆盖移除的显式登记
- [ ] **Step 3: 验证**
  Run: `bash scripts/test/test_off.sh`（或等价 python-only 子集）+ `pytest cpptlm/tests/ -q`（若选 a）
  Expected: AC-6 任一分支的可机判证据成立
- [ ] **Step 4: 取数**
  Run: `grep -n 'cpptlm/tests' scripts/test/test_off.sh`（选 a ⇒ 命中）或 `test ! -d cpptlm/tests`（选 b）
  Expected: `⛔ 「留着但不跑」判失败`
- [ ] **Step 5: 无提交**

---

### Task 7 — 桩 vs 真实对照用例（AC-7）

**Files:**
- Modify: `test/test_response_path.cc`
- Modify: `test/test_stats_accuracy.cc`

- [ ] **Step 1: 确认真实模块可用接口**
  Run: `grep -rn 'class CacheTLM\|class RouterTLM\|class MemoryTLM' include/ | head` 及 `test/test_response_path.cc` / `test/test_stats_accuracy.cc` 既有 mock 用法
  Expected: 真实模块构造与事件队列/端口连接方式明确
- [ ] **Step 2: 在两个文件各加 ≥1 条不使用 `mock_modules.hh` 的用例**
  例：`TEST_CASE("ResponsePath RealModules ...", "[response][path][real]")`，实例化真实模块（CacheTLM / RouterTLM / MemoryTLM）→ 端到端跑事件队列 → 断言输出值（计数/响应）
- [ ] **Step 3: 构建 + 跑用例**
  Run: `nice -n 10 cmake --build build -j"$($HOME/.config/opencode/scripts/build-budget.sh)"`；`./build/bin/cpptlm_tests "[response][path]"`；`./build/bin/cpptlm_tests "[stats][accuracy]"`
  Expected: 全绿（时长控制在 CI 预算内）
- [ ] **Step 4: AC-7 取数**
  Run: `grep -c 'mock_modules' <两文件>` 与新增用例并存；新用例内无 mock 引用
  Expected: 两文件各有 ≥1 条不使用 `mock_modules.hh` 的用例
- [ ] **Step 5: 无提交**

---

### Task 8 — 常驻闸 + 汇总验收取证（AC-4/8/9/10 + Capabilities）

**Files:**
- Create: `scripts/test/weak_assertion_gate_check.sh`（或等价；挂 `test/CMakeLists.txt` ctest）
- Read: `/tmp/opencode/c4_baseline.txt` · `/tmp/opencode/c4_ctest_baseline.log`

- [ ] **Step 1: 新增「测试名承诺 vs 断言实际」常驻闸**
  断言全量 `test/test_*.cc` 无 `REQUIRE(true)` / `CHECK(true)` 恒真断言；纯编译门卫（`static_assert` + 无运行时断言）需显式标注为「编译门卫」以免误报；⛔ 不得误伤既有合法测试
- [ ] **Step 2: 注册 ctest 并跑**
  Run: `bash scripts/test/weak_assertion_gate_check.sh`；`ctest --test-dir build -R weak_assertion`
  Expected: Passed；自测负向可红（若加 selftest）
- [ ] **Step 3: 全量回归**
  Run: `./build/bin/cpptlm_tests`（全量 Catch2）；`ctest --test-dir build --output-on-failure -j1`（对照 `/tmp/opencode/c4_ctest_baseline.log`）
  Expected: 失败条目集合 ⊆ 修复前基线（AC-8）；无新增失败
- [ ] **Step 4: 全 AC 取数 + 遗留清扫**
  Run:
  ```bash
  ./build/bin/cpptlm_tests --list-tests | grep -c 'REGRESSION:'
  grep -n 'REQUIRE(true)' test/test_packet_pool.cc
  grep -rnE '^\s*(REQUIRE|CHECK)\(true\)' test/test_*.cc | wc -l
  git status --short | grep '\.disabled'
  git diff --name-only | grep -E 'docs/adr/.*\.md$|openspec/specs/.*\.md$'
  ```
  Expected: AC-1..AC-10 逐条取数；AC-9 无 `.disabled`；AC-10 零 ADR/spec 判据 diff；写 `.rddf/reviews/cpptlm-test-regression-restoration-verify.md`
- [ ] **Step 5: 无提交（commit 留待 archive 阶段）**
