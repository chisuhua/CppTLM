# TlmUnit 测试用例覆盖盘点（2026-12-15 覆盖补全）

> 性质：只读盘点 + 覆盖补全记录（非 ADR / 非验收报告）· 基线：`main @ 544c7d30`（含本轮未提交改动）
> 真源：`docs/architecture/{15,16,17}-tlm-unit-*.md` · `docs/adr/ADR-X.{18,20,21,22,23,24}`
> 执行角色：general（会话默认）· 实测命令均为本轮实跑

## 0. 本轮补全后的实测总览

| 命令 | 结果 |
|---|---|
| `./build/bin/cpptlm_tests "[tlm_unit]" -r compact` | **All tests passed (1427 assertions in 166 test cases)** |
| `./build/bin/cpptlm_tests "[poc_ledger]" -r compact` | **All tests passed (202 assertions in 6 test cases)** |
| `./build/bin/cpptlm_tests "[step7b]" -r compact` | **All tests passed (9 assertions in 2 test cases)** |
| `./build/bin/cpptlm_tests "[assembly-scope]" -r compact` | **All tests passed (128 assertions in 20 test cases)** |
| `./build/bin/cpptlm_tests "[module][group]" -r compact` | **All tests passed (139 assertions in 23 test cases)** |
| `./build/bin/cpptlm_tests "[virtual][channel]" -r compact` | **All tests passed (8 assertions in 3 test cases)** |
| `./build/bin/cpptlm_tests "[stats][accuracy]" -r compact` | **All tests passed (5 assertions in 3 test cases)** |
| `./build/bin/cpptlm_tests "[vram_ctrl]" -r compact` | **All tests passed (22 assertions in 5 test cases)** |
| `./build/bin/cpptlm_tests "[cep][module-factory-seam]" -r compact` | **All tests passed (359 assertions in 12 test cases)** |
| `./build/bin/cpptlm_tests "[cep][null-engine]" -r compact` | **All tests passed (1264 assertions in 8 test cases)** |
| `./build/bin/cpptlm_tests "[pcie]" -r compact` | **All tests passed (36777 assertions in 453 test cases)** |
| `./build/bin/cpptlm_tests "[e2e]" -r compact` | **All tests passed (7548 assertions in 159 test cases)** |
| `bash scripts/test/tlm_unit_tsan_check.sh` | **PASS：8 线程 × 400 轮，0 条 ThreadSanitizer 报告**（ctest `tlm_unit_tsan_check` Passed） |
| ctest 新增 9 项（tlm_unit_kernel / module_group_assembly_scope / module_group / step7b / virtual_channel / stats_accuracy / vram_controller_tlm / tlm_unit_tsan_check / poc_ledger_reconcile） | **9/9 Passed** |
| `ASAN_OPTIONS=detect_leaks=0 build-asan/bin/cpptlm_tests "[tlm_unit][poc][poc_s20]"` | **All tests passed (7 assertions in 1 test case)**（旧 ASan 产物；CI ASan 腿仍以 CI 为准） |

> ⚠️ `[tlm_unit]` 计数从补全前 154 cases / 1213 assertions 增至 **166 / 1427**；
> `[poc_ledger]` 201→202（P-0.4 冻结路径清单修正 + baseline≠HEAD 断言）。

## 1. 测试文件清单（补全后）

| 文件 | 用例数 | 标签 | 覆盖 |
|---|---:|---|---|
| `test/test_tlm_unit_kernel.cc` | 54+ | `[tlm_unit]`（`codec/packet/tracker/registry/guard/bundle/payload-type/v3f?`） | P1 契约 + 本轮新增 V-4/V-5/V-7/V-8/V-11/V-12/R3/M4/T4.3/T4.4/D7/新增 |
| `test/test_tlm_unit_packet_plane.cc` | 27 | `[tlm_unit][packet-plane]` | PPR-01~15 + M5 + **V-3f 混合形态** |
| `test/test_tlm_unit_json_assembly.cc` | 44 | `[tlm_unit][json-assembly]`（含 b7 12） | D1~D6/B-3/B-7/V22-* / AC-14 生产壳 |
| `test/test_tlm_unit_directional_cycle.cc` | 16 | `[tlm_unit][directional-cycle]` | AC1~AC13 / PPR-16~18 / B9* |
| `test/test_tlm_unit_poc_topology.cc` | 22 | `[tlm_unit][poc][poc_sNN]` | doc17 P0~P6 |
| `test/test_tlm_unit_poc_verification.cc` | 6 | `[poc_ledger]` | V17 对账 / P-0.4 冻结路径（7 项真实路径） |
| `test/test_tlm_unit_registry_tu.cc` | 0 | — | A-8 第二 TU 静态注册 |
| `test/isolated/tlm_unit_payload_type_probe.cc` | 独立 main | — | M5 空注册表负例 |
| `test/test_port_manager_ownership.cc` | 9 | `[port_manager]` | C1 所有权 / teardown |
| `test/test_module_group_assembly_scope.cc` | 20 | `[module][group][assembly-scope]` | ADR-X.24 D1~D5 / V24-*（**本轮补 ctest 注册**） |
| `test/test_module_group.cc` | 3 | `[module][group]` | ModuleGroup 基础语义（**本轮补 ctest 注册**） |
| `test/test_virtual_channel.cc` | 3 | `[virtual][channel]` | VC 语义 + **F-17 析构归零**（补 ctest） |
| `test/test_stats_accuracy.cc` | 3 | `[stats][accuracy]` | **F-18 裸 new 修复** + 补 ctest |
| `test/test_vram_controller_tlm.cc` | 5 | `[vram_ctrl]` | **F-20 backing 越界修复** + 补 ctest |
| `test/test_load_new_configs.cc` | 13 | `[e2e][config][new-configs]` | B-9 + **Step 7b src/dst 双绑负例** |

## 2. 架构内容覆盖对照（补全后）

| 架构内容 | 状态 | 证据（用例/命令） |
|---|---|---|
| doc15 §3.1 TlmUnit/tick/on_tick/嵌套深度 | ✅ 覆盖 | A-1 / A-18①② / P-5.2 / P-5.9 |
| doc15 §3.2 两种叶子 + 形态 B/C | ✅ 覆盖 | A-2 / P-6.1 / P-1.0 / P-6.3 |
| doc15 §4.1 TransactionTracker（身份/水位/三态/单写者/mutex/DSO） | ✅ 覆盖 | A-20/A-24/A-25/A-27/A-28/A-31，**V-22 TSAN 0 报告** |
| doc15 §4.2 TxnBlock 8 字段 / 唯一投影 / Cache* 映射 | ✅ 覆盖 | A-6/A-21/A-23/A-29、P-1.5、AC-14 往返 |
| doc15 §4.3 关联不变式 I1~I5 / codec 七步 / 转发 / 方向 | ✅ 覆盖 | A-3/A-4/A-19/A-30、P-0.x、P-4.3、P-5.4/5.4b、**X.18 V-4 消息断言**、**V-12 零回归 tag** |
| doc15 §4.4 拆分/聚合（V-4/V-5/V-8/V-19） | ✅ 覆盖（**本轮新增**） | `TransactionTracker::split_transaction` / `complete_child` / `assert_no_outstanding` / `ledger_size`；用例 `V-4` / `V-5` / `V-8/V-19`（乱序聚合、错误/超时 fail-loud、嵌套传播、10k 有界） |
| doc15 §4.5 分片/TxnBoundary（V-11） | ✅ 覆盖（**本轮新增**） | 新增 `include/core/txn_boundary.hh`（机械拆分/重组 + 禁域状态守卫）+ 用例 `V-11` |
| doc15 §5 载荷层（extension/clone/长度/payload_type/边界） | ✅ 覆盖 | A-9/10/11、P-2.2、PPR-09/10、M5 系列 + 独立探针；**M4 T4.3 类型优先 + T4.4 ingress 正反例**（本轮新增） |
| doc15 §6 时间层 R0~R4（V-6/V-7） | 🟡 **部分覆盖** | **V-7 已实现 + 用例**（ModuleFactory 同树 event_queue 一致性，正/负控）；**R3 已实现 + 用例**（`EventQueue::run` delete Event，`V6-R3`）；**R2 排序键 `(stable_id,intra_id)` 未实施** ⇒ V-6 仍不勾 |
| doc16 D1 蓝图 schema / 闸（V16-4/6/7） | ❌ 未实施 | 属 D3 蓝图基座（见下） |
| doc16 D2 Packet 平面硬化 | ✅ 覆盖 | PPR-01~15、M5、P-3.x、P-4.x、**V-3f** |
| doc16 D3~D6 容器迁移/实例端口数/类型蓝图注册表/叶子壳化+Legacy 清退 | ❌ 未实施 | 架构规划阶段（D3~D6），无实现无测试 |
| doc17 PoC P0~P6 | ✅ 覆盖（P-3.x ASan 交 CI） | `poc_s01~s22` 22 例 + `poc_ledger` 6 例；ASan 腿见 CI |
| ADR-X.18 转发/方向 D2/D3/D3b/D4 | ✅ 覆盖 | P-0.x / P-4.3 / P-5.4 / P-5.4b + **V-4/V-12 补齐** |
| ADR-X.19 Legacy TLMModule/TLMModule 清退 | ⛔ 阻塞（决策冲突） | `ADR-X.19`（2026-12-01）V-3/V-5 要求 `g_sub_tid{20000}` 局部计数器；但后续 `ADR-X.20` 2026-12-03 SU 已把 `createSubTransaction` 改走全局 handle，且 `A-6④`/`A-31③` 断言「无第二分配器」⇒ 直接实施 `ADR-X.19` 会撞现行契约 ⇒ 需 architect/user 裁定（V-14 仍留未勾） |
| ADR-X.20 V-24 / 窄字段枚举 | ✅ 覆盖（**本轮补 NoCFlitBundle/CohIfBundle**） | `A-29` 7 族 + 5 截断点 |
| ADR-X.20 V-22 / 并发 | ✅ 覆盖（**本轮补 TSAN**） | `scripts/test/tlm_unit_tsan_check.sh` + ctest `tlm_unit_tsan_check` |
| ADR-X.20 V-7 / 同树 EQ | ✅ 覆盖（**本轮新增**） | `src/core/module_factory.cc` 一致性检查 + `V-7` 用例 |
| ADR-X.20 V-10 / 冻结面解冻 | ✅ 覆盖（d7） | `d7` 守卫真实路径 + 替代判据（声明面/宽度快照/TLP golden/23 ABI）；`[pcie]`/`[e2e]` 全绿 |
| ADR-X.21 V-3f 混合形态 | ✅ 覆盖（**本轮新增**） | `test_tlm_unit_packet_plane.cc` 的 `V-3f` |
| ADR-X.22 装配面 D1~D6/B-3/B-7/V22-* | ✅ 覆盖 | `json-assembly` 44 例 + B7 12 例 |
| ADR-X.23 端口所有权/生命周期 | ✅ 覆盖 | `[port_manager]` 9 例 + teardown 脚本 |
| ADR-X.24 装配域隔离/失败回滚 | ✅ 覆盖（**补 ctest 注册**） | `[assembly-scope]` 20 例 + `[module][group]` 3 例（ctest Passed） |
| M4 T4.1/T4.2 端口单一入口 / ingress 生产消费点 | 🟡 **部分** | T4.3/T4.4 已覆盖；T4.1/T4.2（端口只投递+codec 单一入口）需 spec delta + 触及 PPR 边界校验契约 ⇒ 未做 |
| Step 7b ChStream 二次绑定守卫 | ✅ 覆盖（**本轮实现**） | `src/core/module_factory.cc` 请求/响应两腿 isBound 守卫；`[step7b]` 2 例 + `[e2e]` 修复遗留配置 |
| F-14 EventQueue/TickEvent 泄漏（R3） | ✅ 修复（**本轮**） | `EventQueue::run` unique_ptr 释放；`V6-R3` 用例 |
| F-17 VC 队列残留 Packet* | ✅ 修复（**本轮**） | `virtual_channel.hh` InputVC/OutputVC 析构释放；`[virtual][channel]` 3 例 |
| F-18 测试侧裸 new PortPair | ✅ 修复（**本轮**） | `test_stats_accuracy.cc` 改 `make_unique`；ctest `stats_accuracy` |
| F-20 vram 测试 heap-buffer-overflow | ✅ 修复（**本轮**） | `test_vram_controller_tlm.cc` backing 64KB+8；ctest `vram_controller_tlm` 5 例 |
| 多入向汇聚 / 单元自发事务 / 跨层环检测 / on_assembled 代码级转发 | ⚪ 显式范围外 | ADR-X.18 B-5 / ADR-X.22 D7；已有 P-6.2a/b 探针与 D7 边界登记（不得判为已支持） |
| P5/P6 生产拓扑迁移（业务叶子壳化 / 容器迁移 / 蓝图化） | ❌ 未实施 | 仅 `configs/tlm_unit_packet_shell.json` 示例拓扑；无 dGPU/CEP 生产配置迁移 |

## 3. 遗留（本轮未闭合 / 需裁决）

1. **ADR-X.20 V-6（R2 排序键）**：`EventQueue` 仍只按 `fire_time` 比较，缺少 `(phase_rank, stable_id, intra_id, seq)` 排序键与重复 key fail-loud；R3 已修。需独立 change（含 JSON 顺序无关事件序列 hash 判据）。
2. **ADR-X.20 V-14 / ADR-X.19 Legacy 清退**：`TLMModule` + `FragmentBuffer{parent_id,fragment_total}` 仍在；`ADR-X.19` V-3/V-5 与 `ADR-X.20` 2026-12-03 SU（全局 handle 分配器）+ `A-6④`/`A-31③` 正面冲突 ⇒ **需 architect/user 裁决**（保留并收窄 ADR-X.19 为只删 TLMModule/FragmentBuffer、create_sub_transaction 走全局 handle？）。
3. **ADR-X.20 V-20**：`check_send_result` 仍仅测试调用点（端口内联检查覆盖同一行为）；建议统一为单一 helper（M4 T4.1 同一批）。
4. **M4 T4.1/T4.2**：端口边界校验单一入口重构需 `tlm-unit-packet-plane` ## MODIFIED delta + `ADR-X.21` SU，未做。
5. **D3~D6 蓝图/迁移与 P5/P6 生产迁移**：未实施；需按 doc16 §5 独立 change 立项。
6. **ADR-X.20 V-9**：`[cep]`/`[pcie]`/`[dgpu_soc_timing]` 全量回归与 `--list-types` 无回归（本轮 `[pcie]`/[e2e] 已实测绿；全量 ctest 结果见本轮最终输出/后续补记）。

## 4. 本轮关键改动文件（摘）

- 测试/守卫：`test_cep_module_factory_seam.cc`、`test_cep_engine_and_numbering_contract.cc`、`test_tlm_unit_poc_verification.cc`（bogus 路径 + 存在/跟踪/baseline≠HEAD + 3→7 项清单）、`test_tlm_unit_kernel.cc`（新增 V-4/V-5/V-7/V-8/V-11/V-12/R3/M4/D7 用例）、`test_tlm_unit_packet_plane.cc`（V-3f）、`test_load_new_configs.cc`（Step7b 正负例）、`test_e2e_crossbar_response.cc`（显式 fan-in 修正）、`test_stats_accuracy.cc`、`test_virtual_channel.cc`、`test_vram_controller_tlm.cc`。
- 实现：`include/framework/transaction_tracker.hh`（split/aggregate/propagate/assert_no_outstanding/ledger_size）、`include/core/txn_boundary.hh`（新建）、`include/core/event_queue.hh`（delete Event）、`include/core/tlm_unit_codec.hh`（type-first）、`include/core/virtual_channel.hh`（VC 析构释放）、`src/core/module_factory.cc`（Step 7b isBound 守卫 + V-7 同树 EQ 一致性）、注释同步 `include/core/sim_module.hh` / `test_nested_failure_propagation.cc` / `src/tlm/pcie/pcie_endpoint_ip.cc` / `docs/implementation/module-param-baseline.md`。
- 构建/文档：`test/CMakeLists.txt`（新增 ctest 注册）、`scripts/test/tlm_unit_tsan_check.sh`、`openspec/changes/cpptlm-tlm-unit-d7-unfreeze-pcie-endpoint-ip/{design,tasks}.md`、`docs/adr/ADR-X.{18,20,21}-*.md` 判据回填 + Status Update。

## 5. 全量 ctest 附带修复（2026-12-15 夜间）

首轮全量 `ctest`（255 项）7 项失败已逐项定位并处理：
- **5 项 KPI baseline 0/3 vs 实测 1/3**（`cep_all` / `cep_docs_sync_check` / `rddf_stage_gate` / `cep_gate_selftest` / `cep_registry_baseline_check`）：因 d7 active change 存在（`openspec list` = 1 active），活口径文档仍写 0/3（d7 P0 立项前基线）⇒ 已按实测同步 6 份活文档 + `obj-cep-platform-remaining.md` §0.1：KPI `1/3`；上述 5 项复跑均 Passed。
- **`module_group_deprecated_check`**：`virtual_channel.hh` 新引入 `packet_pool.hh` 传递 include 需要 `-I include/core`；脚本 INCLUDES 补该 include 路径后 Passed。
- **`cep_tilelink_adapter` / `cep_all`**：`test_cep_tilelink_adapter.cc:760` 断言工作区 `docs/adr` == HEAD（永久冻结面）；ADR-X.18/20/21 覆盖回填已落盘 ⇒ 提交 `5e885653 docs(adr): TlmUnit 覆盖补全判据回填（X.18/X.20/X.21）` 后复跑均 Passed。
- `[dgpu_soc_timing]` 37 cases / 12024 assertions 全绿；`cpptlm_sim --list-types` 65 行。

> 全量 `ctest --test-dir build --output-on-failure -j2` 重跑：**255/255 Passed（100% tests passed, 0 tests failed），Total Test time 554.04 sec**；`[dgpu_soc_timing]` 37 cases / 12024 assertions 全绿；`cpptlm_sim --list-types` 65 行。
