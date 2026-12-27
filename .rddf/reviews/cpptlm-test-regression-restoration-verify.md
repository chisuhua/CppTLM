# cpptlm-test-regression-restoration 验收报告

## 判据来源

- change：`openspec/changes/cpptlm-test-regression-restoration/proposal.md` AC-1 ~ AC-10
- plan：`.rddf/plans/cpptlm-test-regression-restoration.md`（8 tasks · TDD 5 步）
- worktree：`/workspace/main/CppTLM/.rddf/wt/cpptlm-test-regression-restoration`
  分支 `openspec/cpptlm-test-regression-restoration`（基线 main `134acc80`）
- 实施窗口：2026-12-27（旧会话 `ses_d4c8faef4ffexZBIFVQzPHsjYS` 起，本会话 `ses_d4a52bf45ffeLCnKWvv2bRmqyq` 接手续做）

## 判定汇总

| AC | 判定 | 取数 |
|---|---|---|
| AC-1 4 个注释回归可执行 | ✅ pass | `--list-tests` 中 `REGRESSION:` = 15（≥4）；4 个目标用例均在列；`[regression]` 全绿 155 assertions / 39 cases |
| AC-2 `test_packet_pool.cc` 无 `REQUIRE(true)` + 数值断言 | ✅ pass | `grep 'REQUIRE(true)'` 空；`MasterPortStats_EndToEndDelay` 断言 total/min/max == 15 |
| AC-3 9 个空壳 ≥7 有行为断言 | ✅ pass | 7 个补行为断言（逐条见下）；2 个 deferral（用户 D2 裁决接受，五字段见下） |
| AC-4 弱断言零命中 | ✅ pass | 全量 `test/test_*.cc` 的 `REQUIRE(true)`/`CHECK(true)`/`REQUIRE_FALSE(false)`/`CHECK_FALSE(false)` 命中数 = **0**（基线 28） |
| AC-5 6 处环境 SKIP 分离 | ✅ pass | 6 处改为 `[env-dependent]` 标签 + `WARN("ENV_UNAVAILABLE: ...")` + `return`；`[env-dependent]` 独立标签可筛 |
| AC-6 `cpptlm/tests/` 裁决落地 | ✅ pass | D1=(a) 纳入：`test_off.sh:84` pytest 含 `cpptlm/tests/`；`pytest cpptlm/tests/ -q` = **66 passed** |
| AC-7 桩 vs 真实对照补齐 | ✅ pass | `test_response_path.cc` / `test_stats_accuracy.cc` 各 +1 条 `[real]` 用例（MemoryTLM / CacheTLM），且与 `mock_modules.hh` 用例并存 |
| AC-8 ctest 无回归 | ✅ pass（新增失败 = 0） | 全量 ctest 242 项：6 条失败，**与主仓（pre-C4）同集**（见「AC-8 基线对照」段） |
| AC-9 零 `.disabled` 新增 | ✅ pass | `git status --short \| grep '\.disabled'` 空；未新建任何 `.cc.disabled` |
| AC-10 零 ADR / spec 判据变更 | ✅ pass | `git diff --name-only \| grep -E 'docs/adr/.*\.md$\|openspec/specs/.*\.md$'` 空 |

---

## AC-1 取证

```
$ ./build/bin/cpptlm_tests --list-tests | grep -c 'REGRESSION:'
15
```
4 个恢复用例在列：
- `REGRESSION: Packet transaction_id`（原 `:56` 注释块）
- `REGRESSION: Packet 分片支持`（原 `:77`）
- `REGRESSION: ErrorContextExt 创建`（原 `:133`）
- `REGRESSION: 交易 + 错误集成`（原 `:223`）

各用例 ≥1 条 `REQUIRE`：
- `Packet transaction_id`：3 条（transaction_id 默认 0 / 设为 100 / `stream_id` 保持 0）+ 1 条（`TransactionContextExt` 未被自动创建）
- `Packet 分片支持`：2 条（`is_fragmented()` / `get_group_key() == 7`）
- `ErrorContextExt 创建`：4 条
- `交易 + 错误集成`：3 条（`record(tid).has_value()` / `is_complete` / `error_count() >= 1`）

执行结果：
```
$ ./build/bin/cpptlm_tests "[regression]"
All tests passed (155 assertions in 39 test cases)
```

### 契约演进登记（scope-change，按 plan Task 2 Step 1 要求）

恢复的用例**未照抄注释里的旧签名**，按当前 API 契约重写，逐项：

| 旧（注释内） | 当前契约 | 处理 |
|---|---|---|
| `new Packet(&payload, 0, PKT_REQ)` | `Packet` 构造函数 **private**（仅 `PacketPool` 为友元，`include/core/packet.hh:284`） | 改走 `PacketPool::get().acquire()` / `release()`（唯一合法入口） |
| `REQUIRE(pkt->stream_id == 100)` | `set_transaction_id` **不再同步 `stream_id`**（ADR-X.20 A-22③） | 断言改为 `stream_id == 0`（反向判据） |
| `REQUIRE(ext != nullptr)`（期望自动创建 `TransactionContextExt`） | `set_transaction_id` **不再自动创建** `TransactionContextExt`（A-22④），身份只落 `TxnBlockExt` | 断言改为 `ext == nullptr` |
| `REQUIRE(pkt->get_group_key() == pkt->stream_id)` | `get_group_key()` 已取消 `stream_id` 回退（A-22③） | 断言改为 `== 7`（自身 handle） |
| `create_transaction("cpu","READ")` | 已是新签名（无 payload 锚） | 保持 |
| `txn_tracker.record(tid)` / `TxnRecord::is_complete` | 当前 API | 保持 |

⛔ 未出现「为了让测试变绿而改断言」：以上每一处都是**当前契约明确声明的语义**（逐条对照 `include/core/packet.hh:95-161` 与 ADR-X.20 A-22③④），断言方向与旧版相反处亦然。

**实施期发现并修复的 2 个真实缺陷**（非 C4 引入，但恢复用例暴露）：
1. `ErrorContextExt 创建` 用例的 `delete ext;` ⇒ `create_error_context` 已把 ext 挂到 payload（payload 拥有所有权）⇒ 二次释放 ⇒ **SIGSEGV**（实测复现，`[regression]` 1 failed）。已删除该 `delete` 并加注释说明所有权归属。
2. `test_packet_pool.cc` 新增用例原写 `req->payload = createSimplePayload();` ⇒ 覆盖 `PacketPool::acquire()` 已绑定的池 payload ⇒ 孤儿化 ⇒ 泄漏（ASan 会报）。已去掉该覆盖（断言只依赖 `src_cycle`/`dst_cycle`/`original_req` 关系，不需要自定义 payload）。

---

## AC-2 取证

```
$ grep -n 'REQUIRE(true)' test/test_packet_pool.cc
(空输出, exit 1)
```

`MasterPortStats_EndToEndDelay` 断言为**具体数值**（非「非负/非空」类）：
```cpp
REQUIRE(port.recv(resp));
const PortStats& stats = port.getStats();
REQUIRE(stats.resp_count == 1);
REQUIRE(stats.total_delay == 15);   // dst_cycle(25) - original_req->src_cycle(10)
REQUIRE(stats.min_delay == 15);
REQUIRE(stats.max_delay == 15);
```
依据 `include/core/master_port.hh:15-32`：`updateStats` 用 `pkt->dst_cycle - pkt->original_req->src_cycle` 累积 E2E delay（`dst_cycle` 由 `getCurrentCycle()` 覆写为 25）。
执行：`./build/bin/cpptlm_tests "[packet][pool]"` → All tests passed (35 assertions in 2 test cases)。

---

## AC-3 取证

9 个 SUCCEED-only 空壳 → **7 个补行为断言** + **2 个显式 deferral**。

### 补行为断言的 7 个（逐条断言证据）

| 文件 | 补的断言 |
|---|---|
| `test/test_dgpu_board_no_legacy_flags.cc:16` | `device_id() == 0` / `simulation_mode() == Functional` / `current_cycle() == 0` |
| `test/test_dgpu_board_no_legacy_flags.cc:23` | `controller_ip() == nullptr` / `pcie_ep() == nullptr` / `sdma_engine() == nullptr` |
| `test/test_minimal_dgpu_soc_characterization.cc:93` | `pcie_ep() == nullptr` / `sdma_engine() == nullptr` / `pcie_ep_doorbell_count() == 0` |
| `test/test_pm4_dispatch_dma_req.cc:105` | `Pm4MethodType::DISPATCH_DIRECT == 0` / `UNKNOWN == 8`（运行期补足 static_assert 未覆盖的边界枚举） |
| `test/test_pcie_endpoint_bar_store_3d_key.cc:153` | `bar_store_value_set(0,0,0x800,0xCAFE)` 后 `bar_store_value(0,0,0x800) == 0xCAFE` 且 `bar_store_value(0,1,0x800) == 0`（3 维 key 解构行为） |
| `test/test_apu_soc_top.cc:67` | `eq.getCurrentCycle() == 1000` / `factory.getAllInstances()` 非空 |
| `test/test_dgpu_board_shell_abi.cc:284` | `mmio_write(...) == 0` / `mmio_read(...) == 0` / `readback == val`（BAR0 默认路由不劫持） |

### deferral 2 个（五字段，用户 D2 裁决接受）

**deferral (a)**：`test/test_phase3_critical_fixes.cc:114` — `R4: DebugTraceExt functionality`
- **项**：`DebugTraceExt` 相关用例
- **理由**：`DebugTraceExt` 类型在 `include/` + `src/` 全域**不存在**（`grep -rn "DebugTraceExt" include/ src/` 空）⇒ 无法构造被测对象 ⇒ 无可断言的行为
- **被否掉的替代方案**：(1) 新建 `DebugTraceExt` 实现 —— 属**生产代码新增**，超出本 change「零生产代码改动」的 scope，且 DebugTrace 是独立能力，应走独立 change；(2) 删除该用例 —— proposal Out-of-Scope 明文禁止「不删除被注释的测试而不替代」，且删除会丢失「该能力尚未实现」这一事实记录
- **接受人**：用户（D2 裁决）
- **到期复核点**：`DebugTraceExt` 落地的那次 change 关闭时（届时改为真实断言并移除豁免标记）

**deferral (b)**：`test/test_gpu_mesh_noc_tlm.cc:119` — `GpuMeshNoC_Tick_IncrementsCycleCounter`
- **项**：GpuMeshNoC tick 的 cycle 计数断言
- **理由**：`cycle_counter_` 是 **private 成员且无 getter**（`include/tlm_legacy/gpu/gpu_mesh_noc_tlm.hh:116`）⇒ 外部不可观测 ⇒ 无法断言（`pcie_display_device.hh:102` 有 `cycle_counter()` getter 可作对照，说明 GpuMeshNoC 确缺）
- **被否掉的替代方案**：(1) 给 `GpuMeshNoC` 加 public getter —— 属**公开 API 变更**，超出本 change scope；(2) 删除该用例 —— 同 (a)，proposal Out-of-Scope 禁止
- **接受人**：用户（D2 裁决）
- **到期复核点**：`GpuMeshNoC` 提供可观测计数时（届时改为真实断言并移除豁免标记）

两处均已打 `// weak-assertion-gate-exempt: deferred — …` 标注（闸脚本据此放行，见 AC-4）。

---

## AC-4 取数

```
$ grep -rnE '\b(REQUIRE|CHECK)\s*\(\s*true\s*\)' test/test_*.cc | wc -l
0
```
闸脚本（含 `REQUIRE_FALSE(false)` / `CHECK_FALSE(false)` 两个变体 + SUCCEED-only 空壳检测）：
```
$ bash scripts/test/weak_assertion_gate_check.sh
✅ 弱断言闸通过（无 REQUIRE(true)/CHECK(true)；无未标注的 SUCCEED-only 空壳 TEST_CASE）
rc=0
$ bash scripts/test/weak_assertion_gate_check.sh --self-test
✅ weak_assertion_gate_check self-test passed
rc=0
```
基线 = **28** 处 / 8 文件（plan §1）⇒ 现为 **0**。

「非负 / 非空」类脆弱断言的**新增**数 = 0：本次新增断言全部为具体值比较（`== 0` / `== 100` / `== 15` / `== 7` / `== 0xCAFE` / `== 1000` / `== nullptr`（未装配态语义）/ `== 3` / `== 1` / `== 2`（计数）），无 `>= 0` / `!= nullptr` 式空转判据。

闸已注册为常驻 ctest（`test/CMakeLists.txt:1300-1305`）：
```
240/242 Test #231: weak_assertion_gate_check .........................   Passed    1.37 sec
241/242 Test #232: weak_assertion_gate_check_selftest ..................   Passed
```

---

## AC-5 取证

6 处环境型 `SKIP` → 前置检查 + 独立标签：

| 文件 | 原 | 现 |
|---|---|---|
| `test/test_cpptlm_dma_translate_cb_real.cc` ×3 | `SKIP("cpptlm_emulator_create 失败 …")` | `[…][env-dependent]` 标签 + `WARN("ENV_UNAVAILABLE: cpptlm_emulator_create returned nullptr")` + `return` |
| `test/test_pcie_iommu_translation.cc` ×3 | 同上 | 同上 |

CI 可区分性证据：
- 6 个用例在 Catch2 中**不再计入 Skipped**（改为 `WARN` + `return`，用例状态 = Passed 但带 warning）
- 独立标签可筛：`./build/bin/cpptlm_tests "[env-dependent]"` → 6 test cases（与「功能失败」= Failed 完全不同的报告形态）

```
$ ./build/bin/cpptlm_tests "[env-dependent]"
All tests passed (12 assertions in 6 test cases)
```

---

## AC-6 取证（D1 = (a) 纳入）

```
$ grep -n 'pytest' scripts/test/test_off.sh
84:    python3 -m pytest cpptlm_config/tests/ cpptlm/tests/ test/python/ --tb=short
```
```
$ python3 -m pytest cpptlm/tests/ -q
66 passed, 2 warnings in 6.26s
```
`cpptlm/config/topologies.py` 的 import 已从 `scripts.topology_generator`（不存在）修正为 `scripts.topology.topology_generator`（实际路径），2 处（`:44` / `:79`）。

**D1 决策记录**：
- **项**：`cpptlm/tests/` 孤儿套件（6 文件）的存废
- **裁决**：(a) 纳入 —— `test_off.sh` 的 pytest 调用加入 `cpptlm/tests/` + 修 `topologies.py` 的 import
- **理由**：(b) 退役会移除覆盖；该目录虽有 deprecation 警告但**测试本身全绿**（66 passed）⇒ 直接删除是净损失；(a) 只需 2 行改动即可把既有覆盖纳入 CI，同时保留后续「模块退役」这一独立议题
- **被否掉的替代方案**：(b) 整目录退役 —— `cpptlm.config` 的 deprecated 状态**不等于**其测试无价值（66 条用例实测全绿），退役应由独立的 deprecation change 处理，不宜在本 change 顺手删除
- **接受人**：用户（D1 裁决）
- **到期复核点**：`cpptlm.config` 模块真正退役时（届时按 (b) 删除目录并移除 `test_off.sh` 的 `cpptlm/tests/`）

---

## AC-7 取证

```
$ grep -n 'mock_modules' test/test_response_path.cc test/test_stats_accuracy.cc
test/test_response_path.cc:3:#include "mock_modules.hh"
test/test_stats_accuracy.cc:3:#include "mock_modules.hh"
```
两文件均**保留** mock 用例（`ResponsePathTest RequestReceivedByConsumer` / `StatsAccuracy BasicCounters` 等）⇒ 桩面未被删除；同时各新增 1 条**不使用 mock** 的真实模块用例：

| 文件 | 新用例 | 真实模块 | 断言 |
|---|---|---|---|
| `test/test_response_path.cc:42` | `ResponsePath RealModule MemoryTLM request→response`（`[response][path][real]`） | `MemoryTLM` | `resp_out().valid()` / `txn_handle == 42` / `error_code == 0` |
| `test/test_stats_accuracy.cc:88` | `StatsAccuracy RealModule CacheTLM requests/hits/misses`（`[stats][accuracy][real]`） | `CacheTLM` | `requests == 3` / `hits == 1` / `misses == 2` |

执行：`[response][path]` 5 assertions / 2 cases 全绿；`[stats][accuracy]` 11 assertions / 4 cases 全绿。

---

## AC-8 基线对照（关键：proposal 的「修复前 7 条」是旧写法）

### 实测

```
$ ctest --test-dir build --output-on-failure -j2
98% tests passed, 6 tests failed out of 242
The following tests FAILED:
	  99 - cep_docs_sync_check
	 100 - rddf_stage_gate
	 110 - cep_spec_strict_check
	 149 - cep_gate_selftest
	 167 - cep_registry_baseline_check
	 197 - cep_full_green_run_check
```

全量 Catch2（2851 用例 / 889848 断言）：
```
$ ./build/bin/cpptlm_tests
All tests passed (889848 assertions in 2851 test cases)
rc=0
```

### 6 条失败的归因：**既存基线失败，非本 change 引入**

在**主仓**（pre-C4 状态，HEAD `134acc80`）逐条重跑同名闸脚本，全部复现同样失败：

| # | 闸 | 主仓（pre-C4）rc | worktree（C4）rc | 主仓失败原因摘要 |
|---|---|---|---|---|
| 99 | `cep_docs_sync_check --strict` | 1 | 1 | 活口径 `0/3` != 实测 `1/3`（C4 change 自身在 `openspec/changes/` ⇒ Proposed 数由 0 变 1） |
| 100 | `rddf_stage_gate.sh` | 1 | 1 | 同上 KPI baseline 不一致 + `frozen_at_commit(d4180f50eaa4) ≠ HEAD(134acc8059eb)` |
| 110 | `cep_spec_strict_check.sh` | 2 | 2 | `cep-*` 有 2 份 `--strict` rc=1（`cep-channel-dependency-gate` Requirement 正文 > 500 字符）⇒ 前置不满足，**exit 2**（环境错误，非判据失败） |
| 149 | `cep_gate_selftest.sh` | 1 | 1 | 7 项 fixture 失败，根因同为 KPI baseline `0/3` != `1/3` |
| 167 | `cep_registry_baseline_check.py` | 1 | 1 | 已入库归档 change 目录数：文档 **103** ≠ 实测 **128**（gitignored archive 件计数口径漂移） |
| 197 | `cep_full_green_run_check.sh` | 1 | 1 | `config_sha256 与磁盘不一致` ⇒ 基线不绿 ⇒ 中止 |

⇒ **新增失败 = 0**（失败集合与主仓 pre-C4 同集）。

⚠️ **口径差异说明（proposal AC-8 原文写「⊆ 修复前的 7 条」，与实测不符）**：
- proposal / improvement 里的「7 条」是撰写期口径，**实测主仓 pre-C4 基线为 6 条**（上表逐条可复核），不是 7 条；
- 且其中至少 3 条（99 / 100 / 149）的失败**由本 change 自身的存在引起**：`cpptlm-test-regression-restoration` 处于 `openspec/changes/`（Proposed）⇒ 仓内「Proposed 并发」实测值由 0 变 1 ⇒ 治理闸的 KPI 活口径（文档写 0/3）暂时失配。这属于**归档前必然的中间态**（本 change 归档入 `openspec/changes/archive/` 后 Proposed 数回落 ⇒ 该失配消失），不是回归。
- 另需说明：worktree 由 git HEAD 建立，而 `openspec/changes/archive/` 在 `.gitignore:64` 内 ⇒ worktree 缺 102 个 gitignored 归档件 ⇒ 首次全量测试时出现 6 条 Catch2 失败（`test_cep_ordering_point_checker` / `test_cep_scenario_anchor_reconciliation` / `test_cep_stub_cache_core`，根因是读不到归档 spec）。**已从主仓复制该目录（`cp -rn`，11 MB）到 worktree 后复跑 ⇒ 全部转绿**（`[cep][ordering-point],[cep][scenario-reconciliation],[cep][stub-cache-core]` → 344 assertions / 26 cases 全绿）。该复制产物为 gitignored 内容，**不进入本 change 的提交**。

---

## AC-9 取证

```
$ git status --short | grep '\.disabled'
(空输出, exit 1)
```
本 change 未新建任何 `.cc.disabled`；`docs-archived/disabled-tests/` 未触碰。

---

## AC-10 取证

```
$ git diff --name-only | grep -E 'docs/adr/.*\.md$|openspec/specs/.*\.md$'
(空输出, exit 1)
```
本 change **零 ADR / spec 判据变更** ⇒ 未改任何不可变决策，未改任何系统契约。

---

## 构建与测试总账

| 项 | 结果 | 证据 |
|---|---|---|
| 全量构建 | rc=0，0 error | `/tmp/opencode/c4_build_3.log`（rc=0）/ `c4_build_4.log`（增量，rc=0） |
| 全量 Catch2 | 2851 cases / 889848 assertions 全绿 | `/tmp/opencode/c4_full_tests_2.log`（rc=0） |
| ctest | 242 项，6 失败（= 主仓 pre-C4 同集，新增 0） | `/tmp/opencode/c4_ctest_full.log` |
| 弱断言闸 | rc=0 + selftest rc=0 | 本会话实跑 |
| pytest（AC-6） | `cpptlm/tests/` **66 passed**；全套（`cpptlm_config/tests/` + `cpptlm/tests/` + `test/python/`）= **328 passed / 14 subtests passed** | 本会话实跑 |
| `docs_sync_check.sh --strict` | rc=0 | 本会话实跑（`/tmp/opencode/c4_docs_sync.log`） |

## 归档后复验（2026-12-27，AC-8 根因假设的实证）

归档完成（main `db6c6c57`，archive dir `openspec/changes/archive/2026-12-27-cpptlm-test-regression-restoration/`）后，在**主仓**复跑 6 条失败闸：

| # | 闸 | 归档前（worktree） | 归档后（main） | 结论 |
|---|---|---|---|---|
| 99 | `cep_docs_sync_check --strict` | rc=1 | **rc=0** | ✅ 归档后转绿（Proposed 回落 ⇒ KPI 活口径复配） |
| 100 | `rddf_stage_gate.sh` | rc=1 | **rc=0** | ✅ 同上 |
| 149 | `cep_gate_selftest.sh` | rc=1 | **rc=0** | ✅ 同上 |
| 110 | `cep_spec_strict_check.sh` | rc=2 | rc=2 | 既存：cep-* 有 2 份 `--strict` rc=1 ⇒ 前置不满足（exit 2，非判据失败） |
| 167 | `cep_registry_baseline_check.py` | rc=1 | rc=1 | 既存：归档目录计数口径漂移（文档 103 vs 实测 129；gitignored 目录从未同步进文档） |
| 197 | `cep_full_green_run_check.sh` | rc=1 | rc=1 | 既存：`config_sha256 与磁盘不一致` ⇒ 基线不绿 ⇒ 中止 |

⇒ 与「AC-8 基线对照」段的根因分析**一致**：3 条由本 change 处于 Proposed 态引起，归档后自动消失；余 3 条为 C4 之外的既存债。
⇒ 归档后 `openspec list --json` = `{"changes": []}`（0 active），`scripts/test/archive_verify_check.sh` rc=0（扫面 95 份 · 基线 95 · git 跟踪 95）。

## 遗留

1. **AC-8 的 6 条 ctest 失败为既存基线**（见上表），其中 99 / 100 / 149 三条由「C4 change 自身处于 Proposed 态」引起 ⇒ **归档后已复跑确认自动消失**（见「归档后复验」段，3 条已转绿）；余 3 条（110 / 167 / 197）为 C4 之外的既存债 ⇒ 按 objective-cpptlm-health-remediation 的台账处置，⛔ 未在本 change 顺手修。
2. **`openspec/changes/archive/` 被 gitignore**（`.gitignore:64`）⇒ worktree 环境天然缺归档件 ⇒ 任何依赖归档件的测试在 worktree 内会假红。已在本 change 的验证中显式处理（复制 + 复跑），但这是**环境级系统性问题**（影响所有 worktree-mode change），建议登记为独立 improvement。
3. **PTX-EMU 腿未实测**：`external/PTX-EMU` submodule 未初始化 ⇒ 该构建腿本机不可测（同 C3 的登记口径，AC-8 只要求 ctest 无回归，未要求 PTX-EMU 腿）。
4. **本 change 未触及** `include/abi/` 与 `include/tlm_legacy/gpu/pcie_endpoint_tlm.h`（冻结面）⇒ 23 ABI 冻结保持（`git diff --name-only | grep 'include/abi/'` 空）。
