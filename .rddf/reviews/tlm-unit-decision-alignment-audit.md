# TlmUnit 决策↔代码 对照表与回填清单

> **change**: `cpptlm-tlm-unit-contract-alignment`
> **用途**: 供 **architect** 据以勾选 ADR / 真源的 Verification 判据 checkbox（judgement 输入）；本表**不代改** ADR / 真源正文
> **判据来源**: `docs/adr/ADR-X.20` · `docs/adr/ADR-X.15` · `docs/adr/ADR-X.18` · `docs/architecture/16-tlm-unit-subtopology-system-design.md` · `docs/architecture/17-tlm-unit-poc-verification.md`
> **取证方式**: 逐条 grep/read 定位（**行号来自实际输出，⛔ 不得编造**）；判定口径见 §0

## 0. 口径

**列定义**（每行 6 列，以 `|` 分隔）：

| 列 | 内容 |
|---|---|
| 判据编号 + 要点 | 逐字引判据（要点 ≤ 40 字） |
| 实现载体 | `文件:行` + **符号名** |
| 测试载体 | `[tag]` 标签；⛔ 未实施行写 `—（未实施，属 P<Phase>）`，**不得留空** |
| 复核命令 | 可复跑的一行命令（行号漂移以命令输出为准） |
| 判定 | `已实现` / `部分实现` / `未实施` / `需裁定` |
| 备注 | Phase + 需裁定的问题 |

**「已实现」的判定口径（三要素，缺一不得判已实现）**：① 有代码点 ② ≥1 条 `[tag]` 测试载体 ③ 该 tag 在**当前构建绿**。

**「无遗漏」的机检式定义**：§1 段的 V id 集合与源集合**双向差集为空**（命令与输出内嵌于 §9）。

**统计**：63 条判据 = ADR-X.20（29）· ADR-X.15（8）· ADR-X.18（5）· 真源 16（5）· 真源 17（16）。
**分布**：**已实现 40** · **部分实现 12** · **未实施 10** · **需裁定 1**（2026-12-09 oracle 裁定后更新）。

---

<!-- SECTION: ADR-X.20 -->

## 1. `ADR-X.20`（kernel · 29 条）

- [x] **V-1** | `TlmUnit : SimModule`，`tick()` 非 final，含 `on_tick()`，编译期证无菱形 | `include/core/tlm_unit.hh:24` `class TlmUnit : public SimModule`；`:30` `tick()`；`:62` `on_tick()` | `[tlm_unit]`（`test/test_tlm_unit_kernel.cc:432` A-1 三条 `static_assert`） | `grep -n "class TlmUnit\|void on_tick" include/core/tlm_unit.hh` | 已实现 | P1
- [x] **V-2** | 两种叶子形态（Packet 直连 + ChStream 被壳包）共享同一断言组 | `include/core/tlm_unit.hh:56-58` `attachChStreamLeaf` | `[tlm_unit][codec]`（`test/test_tlm_unit_kernel.cc:479/485` 同调 `run_external_boundary_semantics`） | `grep -n "run_external_boundary_semantics" test/test_tlm_unit_kernel.cc` | 已实现 | P1
- [x] **V-3a** | strict 模式响应缺 `TxnBlock` 或 `handle==0` ⇒ 首个响应解码即 fail-loud（含单元名） | `include/core/tlm_unit_codec.hh:134-150` `decode_external_response`（`:141-143` 抛） | `[tlm_unit][codec]`（`test/test_tlm_unit_kernel.cc:496` A-3，含 `ContainsSubstring("strict_u")`） | `grep -n "decode_external_response" include/core/tlm_unit_codec.hh` | 已实现 | P1
- [x] **V-3b**|响应身份块 `handle==0` 而请求 `handle!=0` ⇒ **fail-loud**|`include/core/tlm_unit_codec.hh:346-348` `complete_from_leaf` **覆写**（`:155-162` `encode_shell_request` 只守请求方向）|`[tlm_unit][codec]`（`test/test_tlm_unit_kernel.cc:883` A-19① 正断言「漏写 ⇒ 覆写后**通过**」）|`grep -n "from_block(out, response)" include/core/tlm_unit_codec.hh`|已实现（effective 口径）|P1；判据 = fail-loud vs 实现 = 覆写（A-19）⇒ 正面冲突；⇒ **已裁定**，见 §7 与 `ADR-X.20` SU 2026-12-09 
- [x] **V-3c** | 壳内响应 `handle` ≠ outstanding ⇒ fail-loud；`sibling_index` 参与校验 | `include/core/tlm_unit_codec.hh:171-189` `check_echo`；`:315-327` 回声选腿 | `[tlm_unit][codec]`（`test/test_tlm_unit_kernel.cc:903` A-19②、`:921` A-19③） | `grep -n "check_echo" include/core/tlm_unit_codec.hh` | 已实现 | P1
- [x] **V-3d** | 响应 `handle` 未知（`>=next_issued_` 且不在账本）⇒ fail-loud，无 DSO 豁免 | `include/core/tlm_unit_codec.hh:49-53` `classify_handle`；`:145-148` 抛孤儿 | `[tlm_unit][codec]`（`test/test_tlm_unit_kernel.cc:960` A-20） | `grep -n "HandleState::Unknown" include/core/tlm_unit_codec.hh` | 已实现 | P1
- [ ] **V-4** | 1 父 → 2 子乱序完成出**恰好一个**父响应；错误/超时 fail-loud | `include/framework/transaction_tracker.hh:44-46` 仅预留 `child_transactions`/`arrived_mask`，**无聚合逻辑** | —（未实施，属 P2） | `grep -n "arrived_mask" include/framework/transaction_tracker.hh` | 未实施 | P2
- [ ] **V-5** | 嵌套拆分父只见 1 响应；嵌套壳 `handle` 逐位不变 | 无拆分实现；逐位不变面见 `test/test_tlm_unit_poc_topology.cc:150` | —（拆分未实施，属 P2）；`[poc]` 仅覆盖「逐位不变」半条 | `grep -rn "TxnBoundary\|sibling_total" include/core/txn_boundary*.hh` | 未实施 | P2
- [ ] **V-6** | Event 不泄漏 + 事件序列 hash 稳定 + 打乱 JSON 顺序结果不变 | `include/core/event_queue.hh:37-39` 比较器**只比 `fire_time`**；`:49-57` `run()` **不 delete**；`Event`（`:9-14`）**无 `phase_rank/stable_id/intra_id`** | —（未实施，属 P4） | `grep -n "fire_time\|delete ev" include/core/event_queue.hh` | 未实施 | P4；**代码层直接违反真源 15 §8 的 R2/R3**
- [ ] **V-7** | 同一装配树内 `event_queue` 不一致 ⇒ fail-loud | 无（无 `EventQueue` 归属检查 API） | —（未实施，属 P4） | `grep -rn "same_queue\|event_queue.*!=" include/core/` | 未实施 | P4
- [ ] **V-8** | 10k 事务后 `current_usage()` 归零 + ASan 干净 + 账本无裸 payload 指针 | `include/framework/transaction_tracker.hh:34-48`（无裸指针 ✅）；无 10k 用例 | —（未实施，属 P2）；单场景池归零见 `[tlm_unit][poc][poc_s20]` | `grep -n "10000\|10k" test/test_tlm_unit_kernel.cc` | 未实施 | P2
- [ ] **V-9** | `[cep]`/`[pcie]`/`[dgpu_soc_timing]` 全量无回归；`--list-types` 不变 | 无单点代码；`--list-types` 基线断言在 `test/test_tlm_unit_poc_verification.cc:322` | `[cep]`/`[pcie]`/`[dgpu_soc_timing]`（套件级）+ `[poc_ledger]` | `./build/bin/cpptlm_tests "[cep],[pcie],[dgpu_soc_timing]"` | 部分实现 | P1；运行级判据，无单点 tag；**本轮实测全绿**（36773/452 · 14346/659 · 12024/37）
- [ ] **V-10**|`cpptlm_emulator.h` 零 diff；放开 `pcie_endpoint_ip.hh` = 移除 frozen 项|`test/test_tlm_unit_kernel.cc:797` 守 4 头；**`test/test_cep_module_factory_seam.cc:131-136` frozen 向量仍含 `pcie_endpoint_ip.hh`**；`kernel:811-826` 反要求它零改动|`[tlm_unit][guard]`（A-12）、`[cep][module-factory-seam]`|`grep -n "pcie_endpoint_ip.hh" test/test_cep_module_factory_seam.cc`|部分实现（拆分后：子项 A PASS / 子项 B PENDING）|P1；D7「放开」未执行（与 A-13 相反）⇒ **含两义**，建议拆分
- [ ] **V-11** | `TxnBoundary` 违反禁域状态契约 ⇒ 红 | `include/core/txn_boundary*.hh` **不存在** | —（未实施，属 P3） | `ls include/core/txn_boundary*.hh` | 未实施 | P3
- [x] **V-12** | `payload_type_registry` 幂等/异名/第 257 个 fail-loud/main 前可见 | `include/core/payload_type_registry.hh:35-69`；`src/core/payload_type_registry.cc` | `[tlm_unit][registry]`（`test/test_tlm_unit_kernel.cc:634` A-7、`:671` A-8） | `grep -n "register_type" include/core/payload_type_registry.hh` | 已实现 | P1（M5 落地）
- [x] **V-13** | `type_id>255`/`len>65535` + completion/sibling/flags 非法组合 ⇒ fail-loud | `include/core/txn_block.hh:84-116` `validate_block`（8 条检查） | `[tlm_unit]`（`test/test_tlm_unit_kernel.cc:1003` A-21） | `grep -n "validate_block" include/core/txn_block.hh` | 已实现 | P1；⚠️ 「同一父全体子块 `sibling_total` 一致」子项**未实现**（属 P2 聚合器）
- [ ] **V-14**|仓内**不再有第二套事务身份载体**（逐项处置表 + 机械判据）|`include/ext/transaction_context_ext.hh:28`（身份四字段已删，仅注释）；`include/core/sim_object.hh:39-44` `TransactionInfo`；`include/core/packet.hh:103-106` 无回退；**但 `include/core/sim_object.hh:46-54` `FragmentBuffer{parent_id, fragment_total}` + `include/core/tlm_module.hh:18` `fragment_buffers_` 仍在**|`[tlm_unit][guard]`（`test/test_tlm_unit_kernel.cc:602` A-6①②、`:1106` A-22①②、`:1130` A-22③④⑤）|`grep -n "struct FragmentBuffer" include/core/sim_object.hh`|部分实现（P1 范围达成 · 仓级待 ADR-X.19 V-8）|P1；`ADR-X.20:291` 明写「不复活 `FragmentBuffer`」而代码仍在
- [x] **V-15** | `TxnBlock` 唯一语义来源；Bundle 字段集逐项一致 | `include/core/txn_block.hh:49-58` + `:143-168` `to_block/from_block`；`include/bundles/cache_bundles_tlm.hh:40-47,79-86` | `[tlm_unit][bundle]`（`test/test_tlm_unit_kernel.cc:1167` A-23①、`:1210` A-23④） | `grep -n "to_block" include/core/txn_block.hh` | 已实现 | P1
- [x] **V-16** | `cache_bundles_tlm.hh` 不含事务级 fragment 字段（**只覆盖 `Cache*` 族**） | `include/bundles/cache_bundles_tlm.hh:40-47,79-92`（无 `parent_id/fragment_*`；`first/last` 保留 `:90-91`） | `[tlm_unit][bundle]`（`test/test_tlm_unit_kernel.cc:1191` A-23②③） | `grep -nE "parent_id\|fragment_id\|fragment_total" include/bundles/cache_bundles_tlm.hh` | 已实现 | P1；**其余族见真源 15 §4.5 backlog**（⇒ §6 的 ② 争点）
- [x] **V-17** | `handle` 严格单调 / 同 epoch 不复用 / `reset_for_testing` 二选一 / 上界<2^62 / 跨单元逐位不变 | `include/framework/transaction_tracker.hh:75-88` `allocate_handle`；`:304-314` `reset_for_testing_or_fail`（方案 a）；`include/core/txn_block.hh:35` `kMaxHandle` | `[tlm_unit][tracker]`（`test/test_tlm_unit_kernel.cc:1255` A-24） | `grep -n "reset_for_testing_or_fail" include/framework/transaction_tracker.hh` | 已实现 | P1
- [x] **V-18** | `TransactionRecord` 不再持有 `tlm_generic_payload*` | `include/framework/transaction_tracker.hh:34-48` `TxnRecord` | `[tlm_unit][tracker]`（`test/test_tlm_unit_kernel.cc:1305` A-25） | `grep -n "tlm_generic_payload\*" include/framework/transaction_tracker.hh` | 已实现 | P1
- [ ] **V-19** | 10k 后账本有界（条目真删）+ 三态由水位判别 | `include/framework/transaction_tracker.hh:147-168` `remove`/`next_issued`；`include/core/tlm_unit_codec.hh:49-53` 三态 | `[tlm_unit][codec]`（`test/test_tlm_unit_kernel.cc:960` A-20 覆盖三态；**无 10k 上界用例**） | `grep -n "next_issued" include/framework/transaction_tracker.hh` | 部分实现 | P2；上界未取证
- [ ] **V-20** | `OutputStreamAdapter::send()` 返 false ⇒ 必须在 `TlmUnit` 边界 fail-loud | `include/core/tlm_unit_codec.hh:59-63` `check_send_result`（**无生产调用点**；端口路径另有内联检查 `include/core/tlm_unit_packet_port.hh:112-115,192-195`） | `[tlm_unit][codec]`（`test/test_tlm_unit_kernel.cc:1329` A-26）、`[poc][poc_s11/s12]` | `grep -rn "check_send_result" include/ src/` | 部分实现 | P1；helper 仅测试内调用（**两套实现**：helper + 端口内联）⇒ 建议统一
- [x] **V-21** | `TxnBlock{}` 全 0；`handle==0` 视同缺失；`sibling_total==0` 非法 | `include/core/txn_block.hh:49-58`（全 0 默认）+ `:96-98` | `[tlm_unit]`（`test/test_tlm_unit_kernel.cc:586` A-6③） | `grep -n "sibling_total = 0" include/core/txn_block.hh` | 已实现 | P1
- [ ] **V-22** | `TransactionTracker` 加内部 `std::mutex`；多线程无 TSAN、无撕裂 | `include/framework/transaction_tracker.hh:376` `mutable std::mutex mu_` | `[tlm_unit][tracker]`（`test/test_tlm_unit_kernel.cc:1342` A-27，**无 TSAN 取证**） | `grep -n "std::mutex mu_" include/framework/transaction_tracker.hh` | 部分实现 | P1；TSAN 未跑
- [x] **V-23** | 全局 handle 空间不与 CEP 预留段重叠；CEP 事务不被判孤儿 | `include/core/txn_block.hh:35` `kMaxHandle=(1ULL<<62)-1` | `[tlm_unit][tracker]`（`test/test_tlm_unit_kernel.cc:1381` A-28） | `grep -n "kEvictTxnBase" test/test_tlm_unit_kernel.cc` | 已实现 | P1
- [ ] **V-24** | 全局 handle 不得走窄字段路径（按 Bundle 类型名枚举 + 实际截断点） | 代码面无 `txn_handle` 进窄 Bundle（A-29 覆盖 5 族 + 5 截断点；**缺 `NoCFlitBundle` / `CohIfBundle` 枚举**） | `[tlm_unit][guard]`（`test/test_tlm_unit_kernel.cc:1393` A-29） | `grep -n "narrow_bundles" test/test_tlm_unit_kernel.cc` | 部分实现 | P1；枚举覆盖不全（⛔ 与 V-14 无关）
- [x] **V-25** | 「同一配对通道」同时多笔在途 ⇒ fail-loud（**按 `ADR-X.20:322` 收敛后的读法**） | `include/core/tlm_unit_codec.hh:244-270` `begin`/`begin_response`（REQ/RSP 分槽） | `[tlm_unit][codec]`（`test/test_tlm_unit_kernel.cc:938` A-30）+ `[poc][poc_s09]` | `grep -n "同一配对通道" include/core/tlm_unit_codec.hh` | 已实现 | P1；⛔ **不得按原文「整个壳内跳最多 1 笔」字面判**
- [x] **V-26** | 跨 DSO 分配 `handle` = 禁止项（装配期检查） | `include/framework/transaction_tracker.hh:77-80` `is_owner_dso_locked` ⇒ throw；`:349-356` | `[tlm_unit][tracker]`（`test/test_tlm_unit_kernel.cc:1425` A-31） | `grep -n "跨 DSO 分配" include/framework/transaction_tracker.hh` | 已实现 | P1

<!-- /SECTION -->

<!-- SECTION: ADR-X.15 -->

## 2. `ADR-X.15`（exposed port data path · 8 条）

⚠️ 该 ADR 的判据行格式为 `- [ ] **V-n 标题**`（无闭合 `**`）⇒ 抽取命令用 `grep -oE '\*\*V-[0-9]+'`（**不用** `\u002a\u002aV-...\u002a\u002a` 模式，否则抽空）。

- [x] **V-1** | 最小探针：单容器 1 in/1 out + 外部 ChStream 双向可通；嵌套负例硬错误 | `src/core/module_factory.cc:1680-1980`（Step 7c）；端口解析 `:1900-1918`；嵌套深度 `:1762-1773` | `[simmodule][exposed]`（`test/test_simmodule_exposed_port_wiring.cc:103` EXP-1、`:255` EXP-6） | `grep -n "Step 7c" src/core/module_factory.cc` | 已实现 | —
- [x] **V-2** | 方向按内部端口后缀（4 组配对）；`cpu0_to_bus` 正控 | `src/core/module_factory.cc:1858-1930`（后缀分派 `req_in/resp_in/req_out/resp_out`） | `[simmodule][exposed]`（`test_simmodule_exposed_port_wiring.cc:150` EXP-2） | `grep -n "suffix_part" src/core/module_factory.cc` | 已实现 | —
- [x] **V-3** | 建 pair 前两侧 `isBound()==false`；同端二次连接 ⇒ 装配期报错 | `include/core/simple_port.hh:38` `isBound()`；`src/core/module_factory.cc:1963-1964` | `[simmodule][exposed]`（`:193` EXP-3） | `grep -n "isBound" src/core/module_factory.cc` | 已实现 | **B-9 已把同型守卫加到 Step 6 通用路径**（⇒ 两处口径需 architect 对齐）
- [x] **V-4**|纯 ChStream 零回归：`[cep]`/`[e2e]`/`[mesh]` 全绿且扁平逐断言一致|无代码改动（Step 7b 原样）|`[cep][e2e][mesh]`（套件级）|`./build/bin/cpptlm_tests "[cep],[e2e],[mesh]"`|已实现（effective 口径）|字面「逐断言一致」已被 2026-11-17 SU 有意重基线（MESH-3 → 3a/3b）⇒ 实质结论仍成立，字面已被取代
- [x] **V-5**|`CepMeshInterconnect` 装配后 `nic_b_recv_dst_node==3`、`last_recv_hops>=1`|无（观测由拓扑测试采集）|`[cep][e2e][mesh]`（`test/test_cep_mesh_e2e.cc:309` MESH-3a、`:341` MESH-3b）|`grep -n "MESH-3a" test/test_cep_mesh_e2e.cc`|已实现（effective 口径）|原判据被其自身 SU 判定「不可作等价性判据」（credit 污染）⇒ 勾选依据应改用 MESH-3a/3b
- [x] **V-6**|Step 6 wildcard 分支无改动（`git diff`）|无（Step 6 未动 —— 但 **B-9 改了 Step 6** ⇒ 该判据的前提已被本 change 改变）|—（无自动载体，属机械复核项）|`git diff <baseline> -- src/core/module_factory.cc \|grep -n "isRegexPattern"`|已实现（historical 口径）|纯 diff 断言无 tag 可挂 ⇒ 需以基线 commit 人工复核；⚠️ **B-9 落地后该 diff 不再为空** ⇒ 判据须重新定义
- [x] **V-7** | 四类失败（`findInternalPath` 空 / 端口空含嵌套 / 索引越界 / 后缀非四类）装配期报错 | `src/core/module_factory.cc:1858-1863`（后缀 ④）、`:1900-1930`（空端口 ②）、`:1816-1832`（isBound）、Step 7c `fail_hard` | `[simmodule][exposed]`（`:218` EXP-4、`:235` EXP-5、`:255` EXP-6、`:282` EXP-7、`:298` EXP-8） | `grep -n "fail_hard" src/core/module_factory.cc` | 已实现 | —
- [ ] **V-8** | （可选 lint）同一内部 router 端口只声明 in 未声明 out ⇒ WARN | **无**（Step 7c 无该 WARN） | —（未实施） | `grep -n "只声明\|仅声明 in" src/core/module_factory.cc` | 未实施 | 可选判据（⛔ 措辞含「（可选 lint）」⇒ 可标注为「可选 · 未实施」而非缺口）

<!-- /SECTION -->

<!-- SECTION: ADR-X.18 -->

## 3. `ADR-X.18`（转发与方向契约 · 5 条）

- [x] **V-1** | `TxnBlock` 8 字段零变化、Cache 族 Bundle 零 diff；方向读 `Packet::type` | `include/core/txn_block.hh:49-58`；`include/bundles/cache_bundles_tlm.hh:40-47`；`include/core/packet.hh:46` `is_transaction_type`、`:83` `isResponse` | `[tlm_unit][poc][poc_s08]`（`test/test_tlm_unit_poc_topology.cc:305`）+ `[poc_ledger]`（`test_tlm_unit_poc_verification.cc:302` V17-12 钉基线零 diff） | `grep -n "is_transaction_type" include/core/packet.hh` | 已实现 | —
- [x] **V-2** | `encode_external_request` 存在且独立（禁 `(..., bool)` 合并签名） | `include/core/tlm_unit_codec.hh:428-439` | `[tlm_unit][poc][poc_s08]`（`test/test_tlm_unit_poc_topology.cc:306-311` `static_assert` 3 参签名） | `grep -n "encode_external_request" include/core/tlm_unit_codec.hh` | 已实现 | —
- [x] **V-3** | `PKT_REQ` 进请求解码不抛；出壳响应 `type==PKT_RESP` 且可进响应解码 | `include/core/tlm_unit_codec.hh:451-461`（D3b 打标）、`:103-124` | `[tlm_unit][poc][poc_s08]`（`:332-337`） | `grep -n "PKT_RESP" include/core/tlm_unit_codec.hh` | 已实现 | D2+D3b 同批 ✅
- [ ] **V-4** | `PKT_REQ` 进响应解码 ⇒ `TlmUnitBoundaryError`，消息含**装配路径 + 实际 type 名** | `include/core/tlm_unit_codec.hh:80-94` `require_direction`（消息含 `unit_name` + `type_name(...)`） | `[tlm_unit][poc][poc_s14]`（`test/test_tlm_unit_poc_topology.cc:721-733` **仅断言异常类型**） | `grep -n "方向违例" include/core/tlm_unit_codec.hh` | 部分实现 | 消息**子句**无断言（对比 `:356` 对 V-18 断言了子串）⇒ 建议补断言
- [ ] **V-12** | 零回归 + B-5 划界：`[tlm_unit]` 全绿、`--list-types` 与基线逐行一致、4 冻结头零 diff | 无单点代码 | `[tlm_unit]`（套件级）+ `[poc_ledger]`（`test_tlm_unit_poc_verification.cc:322`）+ `[tlm_unit][guard]`（A-12） | `./build/bin/cpptlm_tests "[tlm_unit]"` | 部分实现 | 纯**运行级**判据，无专属 tag；ADR 明写「计数以实跑为准」⇒ **与 ADR-X.20 V-9 同口径**（同为套件级载体）判「部分实现」

<!-- /SECTION -->

<!-- SECTION: TRUTH16 -->

## 4. 真源 16（subtopology · 5 条未勾）

- [x] **V16-1** | `TlmUnit` 业务子类可包含子 `TlmUnit` 成员与 `ChStreamModuleBase` 成员，编译期证明无多继承菱形（`static_assert(!is_base_of<ChStreamModuleBase, TlmUnit>)`） | `include/core/tlm_unit.hh:24`（`TlmUnit : SimModule` ⇒ 该 `static_assert` 天然成立） | `[tlm_unit]`（`test/test_tlm_unit_kernel.cc:432` A-1 编译期断言组） | `grep -n "class TlmUnit" include/core/tlm_unit.hh` | 已实现 | D5；**编译期性质** ⇒ 判别 = 编译通过
- [ ] **V16-4** | 蓝图契约违例（空 `modules` / 含 `outputs`/`inputs`）⇒ 装配失败且错误含蓝图路径 | `src/tlm/cluster/compute_cluster.cc:55-59`（只查 `modules` **键存在** + 消息含路径；**不查空数组 / 不查 `outputs`/`inputs`**） | —（无 V16 tag；`test/test_simmodule_gpu_hierarchy.cc:78` 覆盖的是「缺 `cu_template` ⇒ 静默 no-op」**反向**） | `grep -n "must contain 'modules'" src/tlm/cluster/compute_cluster.cc` | 部分实现 | D5；契约面只落到 1/3
- [ ] **V16-6** | 同一蓝图实例化 ≥2 次，两实例状态互不串扰、端口各连各的 | `src/tlm/cluster/compute_cluster.cc:63-71`（`cu_count` 循环建 `cuN`；`params={cu_template:"",cu_count:0}` 防重复） | `[simmodule][gpu]`（`test/test_simmodule_gpu_hierarchy.cc:22` 断言 `cu0`/`cu3` 存在） | `grep -n "cu_template\", \"\"" src/tlm/cluster/compute_cluster.cc` | 部分实现 | D5；只证「多实例可建」，**无隔离/端口对偶断言**
- [ ] **V16-7** | `port_count` 收缩生效（只绑前 K 组）；越界 ⇒ 硬错误；未给 ⇒ 现状等价 | **无**（`include/framework/chstream_adapter_factory.hh:47` 是**类型级** `port_count_`，非实例级收缩；`ADR-X.20` D8 `R7` = backlog） | —（未实施，属 D4） | `grep -rn "instance_port_count\|只绑前" include/ src/` | 未实施 | D4
- [x] **V16-8** | 既有配置零回归（`[pcie]`/`[cep]`/`[dgpu_soc_timing]` 全绿）；Step 6 对非 TlmUnit 仍 WARN+continue | `src/core/module_factory.cc` Step 6 WARN 分支保留（`:1094`/`:1096`）；非 TlmUnit 端点走 `test/test_tlm_unit_packet_plane.cc:317` PPR-05 | `[pcie]`/`[cep]`/`[dgpu_soc_timing]`（套件级） | `./build/bin/cpptlm_tests "[pcie],[cep],[dgpu_soc_timing]"` | 已实现 | 未勾理由（worktree 内归档目录不可见）**已解除** ⇒ 2026-12-09 主仓工作树复跑：三套件全绿（36773/452 · 14346/659 · 12024/37）+ Step 6 的 WARN+continue 仍在 ⇒ **判据字面满足，已勾** 

<!-- /SECTION -->

<!-- SECTION: TRUTH17 -->

## 5. 真源 17（PoC 验证 · 16 条未勾）

- [x] **V17-3** | 3 单元拓扑读/写各自闭环，`numRecv==numSent`，backing 已注入（反向必红） | `include/poc/poc_unit.hh`（`PocTopology`/traffic gen） | `[tlm_unit][poc][poc_s02]`（`test/test_tlm_unit_poc_topology.cc:88`）+ 反向 `[poc_s03]`（`:124`） | `grep -n "num_recv" test/test_tlm_unit_poc_topology.cc` | 已实现 | —
- [ ] **V17-4** | `TxnBlock` 8 字段 A/M/C 三点逐字段相等，且经**真实 `serialize_bundle`** 路径 | `include/poc/poc_unit.hh`；`include/bundles/bundle_serialization.hh` | `[tlm_unit][poc][poc_s04]`（`:150`）+ `[tlm_unit][packet-plane]`（`test/test_tlm_unit_packet_plane.cc:613` PPR-09 真序列化往返） | `grep -n "blocks_equal" test/test_tlm_unit_poc_topology.cc` | 部分实现 | 「真 serialize」子句分散在 PPR-09，`poc_s04` 内未直接断言
- [x] **V17-5** | 跨 ChStream 跳后 `get_txn_block()` 返回全 0 被**显式断言** | `include/core/tlm_unit_codec.hh`（边界重建 Packet）；`include/poc/poc_unit.hh` | `[tlm_unit][poc][poc_s10]`（`test/test_tlm_unit_poc_topology.cc:516`，标题直写 V17-5） | `grep -n "V17-5" test/test_tlm_unit_poc_topology.cc` | 已实现 | —
- [x] **V17-6** | 方向违例 ⇒ `TlmUnitBoundaryError`；`clone_for_split()` 复制 `type` 后仍成立 | `src/core/packet_clone.cc:15-16`；`include/core/tlm_unit_codec.hh:80-94` | `[tlm_unit][poc][poc_s14]`（`test/test_tlm_unit_poc_topology.cc:744-756`） | `grep -n "V17-6" test/test_tlm_unit_poc_topology.cc` | 已实现 | —
- [x] **V17-7** | `send` 失败后 outstanding 槽已释放 + 池计数归零 | `include/core/tlm_unit_codec.hh:389-399` `abort_request/abort_response` | `[tlm_unit][poc][poc_s12]`（`test/test_tlm_unit_poc_topology.cc:580` 标题含 V17-7） | `grep -n "abort_request" include/core/tlm_unit_codec.hh` | 已实现 | —
- [x] **V17-8** | 同通道第二笔 ⇒ fail-loud；两通道各一笔 ⇒ 不抛；空通道/时序倒置各自独立可红 | `include/core/tlm_unit_codec.hh:244-270`、`:306-356` | `[tlm_unit][poc][poc_s09]`（`test/test_tlm_unit_poc_topology.cc:368`） | `grep -n "AC-X18-V8b" test/test_tlm_unit_poc_topology.cc` | 已实现 | —
- [x] **V17-9** | 全部 PoC 场景注册 ctest，`ctest -R tlm_unit_poc` 恰好命中声明数 | `test/CMakeLists.txt`（`cpptlm_poc` target 逐 `TEST_CASE` 注册） | `[poc_ledger]`（`test/test_tlm_unit_poc_verification.cc:207` AC-POC-08/V17-9） | `grep -n "V17-9" test/test_tlm_unit_poc_verification.cc` | 已实现 | —
- [x] **V17-10** | 红绿分离：判红时 ctest 仍绿且结论登记为交付物 | `test/test_tlm_unit_poc_verification.cc:281`（读固定路径 verdict 交付物） | `[poc_ledger]`（`:281`） | `grep -n "V17-10" test/test_tlm_unit_poc_verification.cc` | 已实现 | —
- [x] **V17-11** | 0 个既有测试文件被删除；205 ctest 条目获 `family:*`；legacy 清单对账 | `test/test_tlm_unit_poc_verification.cc:373`（`test/LEGACY-PATH-MIGRATION.md` 行数对账） | `[poc_ledger]`（`:373`） | `grep -n "V17-11" test/test_tlm_unit_poc_verification.cc` | 已实现 | —
- [ ] **V17-14** | 本文全部「未实施」措辞实施后**逐条**替换 | 无机制（纯文档义务） | —（未实施） | `grep -c "未实施" docs/architecture/17-tlm-unit-poc-verification.md` | 未实施 | 文档级；⛔ **不得**整体改成「已实施」
- [x] **V17-15** | 发起端活性看门狗（N 拍无进展当场报错）+ `referenceData` 写后读回对拍，各配反向 fixture | `include/poc/`（traffic gen watchdog） | `[tlm_unit][poc][poc_s16]`（`test/test_tlm_unit_poc_topology.cc:802`）+ `[poc_s03]`（只读 backing 必红） | `grep -n "V17-15" test/test_tlm_unit_poc_topology.cc` | 已实现 | —
- [x] **V17-16** | 出向响应保留 `Packet::cmd`（否则读写判据退化为 `CMD_INVALID`） | `include/core/tlm_unit_codec.hh:457-461` `encode_external_response(pkt,block,cmd)`；`:238-241` `peek_request_cmd` | `[tlm_unit][poc][poc_s08]`（`test/test_tlm_unit_poc_topology.cc:339-344`） | `grep -n "last_completed_cmd" include/core/tlm_unit_codec.hh` | 已实现 | —
- [ ] **V17-17** | 本文引用的外部 `file:line` 全部复核到（附录 A 证据纪律） | 无机制 | —（未实施） | `grep -n "V17-17" test/test_tlm_unit_poc_verification.cc` | 未实施 | 文档级判据，无机械载体
- [x] **V17-20** | PoC 集合含形态 B / 形态 C 冒烟 / 多入一出汇聚（三形态各有 ≥1 拓扑级例） | `include/poc/`（形态 A/B/C 构造器） | `[poc][poc_s06]`（`test/test_tlm_unit_poc_topology.cc:220` 形态 B）、`[poc_s01]`（`:64` 形态 C）、`[poc_s07]`（`:241` 多入一出） | `grep -n "P-6.1\|P-1.0\|P-6.2" test/test_tlm_unit_poc_topology.cc` | 已实现 | 集合级判据，3 条 tag 齐
- [ ] **V17-21** | 每条判据标**强度档**（smoke/exact/fail-loud）+ 含终止原因断言（P-5.9） | 终止原因断言 `self_proved()`（`include/poc/` traffic gen）；**强度档无载体** | `[poc][poc_s02]`（`test/test_tlm_unit_poc_topology.cc:107-109` P-5.9 自证完成） | `grep -rn "smoke\|exact" test/test_tlm_unit_poc_topology.cc` | 部分实现 | 强度档未标注（⛔ 与 §7 的 P-5.9 标签补齐相关）
- [x] **V17-22** | 二次 `PortPair` 绑定 ⇒ fail-loud，且实施说明写明与 gem5 的有意分歧 | `include/core/simple_port.hh:38` `isBound()`；PoC 本地守卫（`include/poc/`） | `[poc][poc_s13]`（`test/test_tlm_unit_poc_topology.cc:622` 标题含 V17-22） | `grep -n "V17-22" test/test_tlm_unit_poc_topology.cc` | 已实现 | 「与 gem5 分歧说明」属文档子句

<!-- /SECTION -->

## 6. 3 处残留的**重分类**（⛔ 不得登记为「缺口」）

| 残留 | **正确分类** | 依据 | 处置 |
|---|---|---|---|
| `TLMModule::fragment_buffers_` / `FragmentBuffer{parent_id, fragment_total}`（`include/core/sim_object.hh:46-54` + `include/core/tlm_module.hh:18,92`） | **已裁决不覆盖**（⛔ 不是缺口） | `ADR-X.20:291` 明写**不复活** `TLMModule` 的 `FragmentBuffer`；`ADR-X.19` 计划删除 `TLMModule` | 随 `ADR-X.19` legacy 清退一并删除 ⇒ 登记为「已裁决不覆盖」，⛔ **不得**登记为缺口（否则会诱导复活被裁定退役的能力） |
| `ComputeReqBundle`/`ComputeRespBundle` 的 `parent_id`/`fragment_id`/`fragment_total`（`include/bundles/compute_bundles_tlm.hh:34-36` + `:75-77`；⚠️ 行号以 `grep -n "fragment_total" include/bundles/compute_bundles_tlm.hh` 输出为准） | **与 V-14（唯一真源）/ V-15（映射表）/ V-16（禁词 · **只覆盖 `Cache*` 族**，其余族见真源 15 §4.5 backlog）冲突 ⇒ 须裁定** | V-16 的族边界即此 | 交 architect 裁定：`Compute*` / `Cache*Rtl` 族是否纳入「窄字段豁免」范围（窄字段豁免 = **V-24**） |
| `cache_bundles_rtl.hh` 身份族（`:35-37` + `:82-84`） | 同上 | 同上 | 同上 |

## 6b. PPR-18 裁决请求（五要素 · AC-3）

| 要素 | 内容 |
|---|---|
| **实测事实** | 命令：`cmake --build build -j2 && ./build/bin/cpptlm_tests "[tlm_unit][directional-cycle]" -r compact`（本 change 新增用例 `DC-B9`）。输出：`instantiateAll` 返回 **false**、stderr 含「环」与 req 环路径（`RqA` / `RqB`），而 **resp 环的实例名 `RsC` / `RsD` 不出现** ⇒ 实现**先查 req 桶**、命中即 `fail_hard` + `return false` ⇒ **resp 桶永不被检** ⇒ `PPR-18`「两方向子图各含一环 ⇒ **分别**报出」的字面要求**当前未被满足** |
| **两选项成本** | ①**按规范改实现**（收集全部环后统一报出）：动 `src/core/module_factory.cc` 环检测循环 ⇒ 影响 `tlm-unit-assembly-cycle-detection` 的**全部** scenario 措辞（它只要求「输出环路径」）+ 需新增「多环」用例 + 图论遍历/去重成本；②**按实现收窄规范**（scenario 措辞改为「首个检测到的环即拒」）：**零实现改动**，但规范能力下降（两环只报一环） |
| **受影响条款** | ⛔ 注意：`tlm-unit-assembly-cycle-detection` 只要求「输出环路径」；**仅** `PPR-18` scenario 要求「**分别**报出」⇒ 两者**不等价** ⇒ 收窄 `PPR-18` 不影响前者 |
| **建议（⛔ 不代裁）** | 建议 ①（规范优先）：环是装配期错误，**首个环已足以定位**；多环报出需额外的图论遍历与去重，收益低于成本 ⇒ 若取 ①，判据「分别报出」须同时给出「多环时的报出格式」 |
| **方向已裁定（2026-12-09 oracle）** | **① 按规范改实现**（⛔ 非收窄规范）—— 固定 Request、Response 顺序各取至多**一个**环 witness；两桶都检查后统一失败；`fail_hard` 只打印并置标志（`src/core/module_factory.cc:744-751`）可分别调用；⛔ 不要求枚举同方向全部环、⛔ 不要求跨环去重。报出格式：`[ModuleFactory] TlmUnit 装配期检测到环（Request）: RqA -> RqB -> RqA`（Response 同形） |
| **归属与时限** | 后续 **PPR-18 实现 change**（改两桶报出逻辑 **+ 同步改写 `DC-B9`** —— 其断言 `RsC`/`RsD` 不出现在 stderr 的两条在实现改为分别报出后**必红** ⇒ 须重设/删除；owner = 该 change 的 builder）。⛔ 无需 main spec 收窄（`tlm-unit-assembly-cycle-detection` 只要求「输出环路径」，不受影响）。⚠️ 成本口径：取 ① 的理由是「规范明确且实现成本很小」，⛔ **不是**「首个环已足够」—— 后者支持 ② |

## 7. 裁定状态（2026-12-09 oracle 裁定后）

**须裁定（剩 1 条）**

| # | 判据 | 争点 | 状态 |
|---|---|---|---|
| 1 | 真源 17 **V17-19** | 「§6 的 P 系列**收敛为指针**，禁『本文与 tasks.md 双真源』」 | ⏳ **未迁移** —— 目标形态 = §6 保留**显式 P-ID 索引 + 指向归档 proposal（判据文本）/ design（落位·变异）/ tasks（用例清单）/ verdicts（结论）**，删除重复的规范性细节；⛔ 不接受「登记偏差」作为完成 ⇒ 迁移完成前 V17-19 保持 open（不在 `- [ ]` 判据行内 ⇒ 不进双向差集） |

**已裁定（方向已定，落笔于各载体的 `## Status Update`）**

| 判据 | 裁定 | 落笔 |
|---|---|---|
| `ADR-X.20` **V-3b** | `original=SUPERSEDED`；有效口径 = **零回声分情形**（单 awaiting 零回声 ⇒ 覆写通过；REQ+RSP 同时 awaiting 零回声 ⇒ fail-loud；非 0 不匹配 ⇒ 由 V-3c 覆盖）⇒ **已勾** | `ADR-X.20` SU（2026-12-09） |
| `ADR-X.20` **V-10** | `original=SPLIT`（子项 A PASS / 子项 B PENDING）⇒ **整体不勾** | 同上 |
| `ADR-X.20` **V-14** | **双层判定**：P1 范围达成（未新增第二套载体）；仓级终态待 `ADR-X.19` V-8 ⇒ **保持未勾**（「不复活」≠「不存在」） | 同上 |
| `ADR-X.15` **V-4 / V-5** | `original=SUPERSEDED`；有效口径 = 实质零回归 / MESH-3a+3b ⇒ **已勾**（⚠️ 不用 MESH-8 的 `dst==3`/`hops==3` 重新证明跨装配等价） | `ADR-X.15` SU（2026-12-09） |
| `ADR-X.15` **V-6** | `original=HISTORICAL-PASS`（实施时点零改动已归档）；B-9 **有意**改变 Step 6 双绑行为 ⇒ 当前只声称「名称展开控制流未变」⇒ **已勾（historical）** | 同上 |
| `ADR-X.22` **PPR-18** | **① 按规范改实现**（⛔ 非收窄规范）：固定 Request、Response 顺序各取至多**一个**环 witness，两桶都检查后统一失败；⛔ 不要求全环枚举 / 跨环去重；⛔ 无需 main spec 收窄 | `ADR-X.22` SU（2026-12-09） |
| 真源 17 **`P-6.2a` / `P-6.2b`** | **本次收录**（`P-6.2` 保留为父分组）；⚠️ 同时登记**实施偏差**：「按 `handle` 反查入向端口」尚未实现（检测点 = 同通道第二笔在途）⇒ 不得宣称「多入向汇聚」已获支持 | 真源 17 §6（2026-12-09） |

## 8. 代码确实缺失（须另立 change）

| # | 判据 | 缺失内容 | 归属 |
|---|---|---|---|
| 1 | `ADR-X.20` **V-4 / V-5** | `include/framework/transaction_tracker.hh:44-46` 只有 `child_transactions`/`arrived_mask` 字段，**无聚合器**（1 父 → 2 子出恰好一个父响应；嵌套拆分） | **P2** |
| 2 | `ADR-X.20` **V-8** | 无 10k 事务 + ASan + 在途事件归零用例 | **P2** |
| 3 | `ADR-X.20` **V-6 / V-7** | `include/core/event_queue.hh:37-39` 单键比较器（只比 `fire_time`）+ `:49-57` `run()` **不 delete** Event；`Event` 无 `phase_rank/stable_id/intra_id`（全仓仅文档出现）⇒ **真源 15 §8 的 R2/R3 当前不成立** | **P4**（需 architect 先定排序键设计） |
| 4 | `ADR-X.20` **V-11** | `include/core/txn_boundary*.hh` **不存在** | **P3** |
| 5 | `ADR-X.15` **V-8** | Step 7c 无「只声明 in 未声明 out」WARN | 可选 lint |
| 6 | 真源 16 **V16-7** | 只有**类型级** `chstream_adapter_factory.hh:47` `port_count_`，无**实例级**收缩 | D4（backlog R7） |
| 8 | **ADR-X.20 正文的同批自相矛盾** | R10（`:224`「壳在打包响应前用 outstanding 的 `TxnBlock` 覆写…+ 覆写时若发现叶子写了**不同的非 0 handle** ⇒ fail-loud」）与 V-3c 机制说明（`:252`）与 **Verification V-3b 的字面句**（「响应 `handle==0` ⇒ fail-loud」）在同一决策内互相矛盾 | ⛔ **真源 3 不可变**（Verification 原判据句本轮不能改）⇒ 本轮只登记 + 用 `original=SUPERSEDED`（取代依据 = 本文 R10）标注；**彻底收口须走未来的 ADR 修订流程**（记 backlog） |
| 7 | 真源 17 **V17-14 / V17-17** | 文档级义务（措辞逐条替换 / `file:line` 复核），无机械载体 | architect 文档侧 |

## 9. 「无遗漏」机检（命令 + **实跑输出**内嵌）

**口径**：两侧都只抽**未勾**判据行 —— 源侧 `grep -E '^- \[ \] \*\*V-'`；审计侧先按 `SECTION:` 截段、再 `grep -E '^- \[ \]'` ⇒ 断言「**审计表覆盖了全部未勾判据、且无凭空条目**」（已勾判据不在对账范围内 —— 它们不需要被审）。

```bash
A=.rddf/reviews/tlm-unit-decision-alignment-audit.md
chk() {  # $1=段名 $2=源文件 $3=V id 正则
  grep -E '^- \[ \] \*\*' "$2" | grep -oE "\*\*$3" | tr -d '*' | sed 's/[[:space:]]*$//' | sort -u > /tmp/src.txt
  sed -n "/SECTION: $1/,\/SECTION/p" "$A" | grep -E '^- \[ \] \*\*' | grep -oE "\*\*$3" \
    | tr -d '*' | sed 's/[[:space:]]*$//' | sort -u > /tmp/aud.txt
  diff -q /tmp/src.txt /tmp/aud.txt >/dev/null && echo "$1: ✅ 空（$(wc -l < /tmp/src.txt) 条）" || { echo "$1: ❌"; diff /tmp/src.txt /tmp/aud.txt; }
}
chk ADR-X.20 docs/adr/ADR-X.20-tlm-unit-transaction-kernel.md 'V-[0-9]+[a-z]*'
chk ADR-X.15 docs/adr/ADR-X.15-simmodule-exposed-port-data-path.md 'V-[0-9]+'
chk ADR-X.18 docs/adr/ADR-X.18-tlm-unit-forward-direction-contract.md 'V-[0-9]+'
chk TRUTH16 docs/architecture/16-tlm-unit-subtopology-system-design.md 'V16-[0-9]+'
chk TRUTH17 docs/architecture/17-tlm-unit-poc-verification.md 'V17-[0-9]+'
```

**实跑输出（2026-12-09 · 勾选后复跑）**：

```
ADR-X.20: ✅ 空（13 条）
ADR-X.15: ✅ 空（1 条）
ADR-X.18: ✅ 空（2 条）
TRUTH16:  ✅ 空（3 条）
TRUTH17:  ✅ 空（4 条）
```

## 10. 附：本轮取证基线

| 项 | 值 |
|---|---|
| `[cep]` | 14346 assertions / 659 cases 绿 |
| `[pcie]` | 36773 assertions / 452 cases 绿 |
| `[dgpu_soc_timing]` | 12024 assertions / 37 cases 绿 |
| `[poc]` | 179 assertions / 22 cases 绿（**用例数未变** —— B-10 未新增 `TEST_CASE`） |
| `[poc_ledger]` | 168 assertions / 6 cases 绿（含 B-10 新增的两条判据断言） |
| `[directional-cycle]` | 41 assertions / 13 cases 绿（含 B-10 的 PPR-18 取证用例） |
| `./test.sh --mode off` | rc=0（21 E2E passed / 0 failed） |
| 判据集（doc17 §6，名抽取） | **47**（2026-12-09 收录 `P-6.2a`/`P-6.2b` 后；此前 45） |
| 测试侧 P 标签集（名抽取，注释不计） | **基线 44 → 当前 47**（补 `P-5.2`/`P-5.9`/`P-6.2` 父编号后）；doc17 §6 收录 a/b 后 **两侧同为 47** ⇒ 判据①覆盖、判据②不越界均成立 |
