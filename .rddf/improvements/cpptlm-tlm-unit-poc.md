---
name: cpptlm-tlm-unit-poc
priority: P1
phase: phase-1
category: core-impl
type: feature
主题: 通用基础架构 (事务/错误/复位/拓扑/metrics) v1.2 治理完成
依赖:
  - ADR-X.20
  - ADR-X.18
  - ADR-X.21
来源: 决策源 `docs/adr/ADR-X.18-tlm-unit-forward-direction-contract.md`（Proposed · oracle 2 轮 + critic 1 轮 · 0 BLOCKER）· 判据真源 `docs/architecture/17-tlm-unit-poc-verification.md` §6（45 条 P 判据）· 载体 `docs/architecture/15-tlm-unit-architecture.md` §7 P1.5 行
生成时间: 2026-12-04
状态: "✅ 已归档（2026-12-05 · openspec/changes/archive/2026-12-05-cpptlm-tlm-unit-poc；[tlm_unit][poc] + [poc_ledger] = 28 cases / 291 assertions 绿（22 poc_sNN + 6 对账用例；⛔ 不固化计数，以实跑为准）；P-3.1/3.2/3.4 的 ASan 断言交 CI backlog，见 .rddf/reviews/cpptlm-tlm-unit-poc-verify.md）"
roadmap_ref:
  project_id: 通用基础架构 (事务/错误/复位/拓扑/metrics) v1.2 治理完成
  phase: phase-1
---

# improvement: cpptlm-tlm-unit-poc

**主题**: 通用基础架构 (事务/错误/复位/拓扑/metrics) v1.2 治理完成
**优先级**: P1 | **来源**: `ADR-X.18`（Proposed）· 判据真源 `docs/architecture/17-tlm-unit-poc-verification.md` §6
**阶段**: phase-1（通用基础架构 · 真源 15 §7 **P1.5 行**） | **分类**: core-impl | **类型**: feature

> **交付物锚点（关键）**：本 change 的交付物**不是**「多了几个头文件」，而是**一份可签字的拓扑级证据**：
> 「`TxnBlock` 身份能否穿过**真实** ChStream 搬运而不丢」「『Bundle 不出壳』在**有中间转发单元**时是否仍成立且可证伪」
> 「`ADR-X.21` D5/D6 的所有权与失败语义组合起来，错误路径会不会泄漏或卡死 outstanding 槽」（doc17 §3 的 Q1~Q3）。
> ⇒ 验收重心落在**判据可证伪性**（每条正向判据配变异 + 反向断言），而非「文件存在性」。

> **范围声明（关键）**：本 change 落地 **doc17 §6 的 P0 节（= `ADR-X.18` 的实施）** + **P1~P6 组的拓扑取证**。
> `ADR-X.21` **D2**（`TlmUnitPacketPort` / `ModuleFactory` 装配 / `classify_endpoint` 守卫）**不在本 change 内** —— 那是**装配面**的独立 change。
> 本 change **手工接线**真实 `PortPair`/`MasterPort`/`SlavePort`/`StreamAdapter`，但**不建装配语义**（doc17 §9 R4）。

---

## 架构依据

| 依据 | 来源（一手） | 要点 |
|---|---|---|
| **决策真源（P0 节）** | `docs/adr/ADR-X.18-tlm-unit-forward-direction-contract.md`（**Proposed**，2026-12-04 oracle 2 + critic 1 · 0 BLOCKER） | **D1** 方向由既有 `Packet::type` 承载（⛔ 不给 `TxnBlock` 加字段）· **D2** 边界双向校验方向 + 四值分派（credit/stream ⇒ 「非事务类型包」）· **D3** 新增 `encode_external_request`（出向请求路径）· **D3b** `encode_external_response` 出向打标 `PKT_RESP` · **D4** `ShellOutstanding` 按**配对通道**分槽 + 每通道状态机 + **回声比对全数保留** + **回声驱动选腿**（⛔ 禁 recency）· **D5** V-25 判据形式收敛为「同一配对通道」· **D6** 转发者身份禁令（除 `handle` 外 7 字段原样透传）· **D7** 范围排除（自发事务 / `SenderState` / 同步语义 / 多笔并发）· **D8** `send == false` 语义收窄为「不可投递」 |
| **判据真源** | `docs/architecture/17-tlm-unit-poc-verification.md` v0.3 §6 | **45 条 P 判据**（P0×5 + P0b×1 + P1×10 + P2×4 + P3×7 + P4×5 + P5×10 + P6×3）—— 本 improvement 的 **AC 直接来源**，⛔ 不重新发明 |
| 判据载体 | 同上 §5 裁决 1~6 | 落点（`include/poc/` + `src/poc/` + 独立 target `cpptlm_poc`）· 通道分槽 · tick 驱动 + 同步投递 · **红绿分离** |
| 判据载体 | 同上 §7 | **⛔ 不得删除任何既有测试文件**（4 条实测阻塞理由）· 等价替代 = 四维分层 / 打标 / 入库清单 / 对账闸 |
| 架构真源 | `docs/architecture/15-tlm-unit-architecture.md` §3.2 / §4.2 / §4.3 | 三形态叶子 A/B/C · `TxnBlock` 8 字段 + Bundle 映射表 · **§4.3 七步关联流程**（2026-12-04 由五步扩为七步，X.18 V-13） |
| 契约上游 | `docs/adr/ADR-X.20-tlm-unit-transaction-kernel.md`（**Accepted**） | 唯一真源 `TransactionTracker` + 唯一投影 `TxnBlock`（8 字段）· 三态水位 · I1~I5（I3 回声 / I4 fail-loud / I5 单点写入） |
| 契约旁系 | `docs/adr/ADR-X.21-tlm-unit-packet-plane-contract.md`（**Proposed**） | **D5** 所有权（跨边界一律 deep copy + 入向/出向分离）· **D6** `send` false ⇒ `TlmUnitBoundaryError` · **D4** Packet 平面同步投递（成环 ⇒ 无界递归） |
| 拓扑真源 | `docs/architecture/16-tlm-unit-subtopology-system-design.md` §3.1 / §3.2 | 双端口平面（外 Packet / 内 ChStream）· **Bundle 不出 `TlmUnit` 边界** |
| 端口机制 | `docs/adr/ADR-X.15-simmodule-exposed-port-data-path.md`（Accepted） | 决策 2b：`PortPair` 构造**无条件 bind** ⇒ 二次连接**静默覆盖**（P-4.5 的依据） |
| 真实约束 | `docs/adr/ADR-DGPU-08-abi-freeze-policy.md` §2.4 | `cpptlm_emulator.h` / `pcie_endpoint_tlm.h` / `pcie_display_device.hh` / `pcie_bundles_tlm.hh` **零 diff** |
| 仓内先例 | `docs/implementation/2026-10-22-cep-poc-spike-spec.md` | 硬边界 §1.2（不进 ModuleFactory / 不注册 ABI / 无公共 API）· **修订② 红绿分离** · **修订④ 反向断言有效期** · **修订⑤ 自相矛盾登记** |
| 仓内先例 | `openspec/specs/cep-poc-spike-verification/spec.md` | PoC 判据契约化的**成文样板**（含「判定结论为红 与 判据实现退化 语义分离」Scenario） |
| 外部范式 | gem5 `src/learning_gem5/part2/` + `src/cpu/testers/memtest/` | 单 outstanding 形状（`blockedPacket`）· 收到未发出的响应**当场 assert** · `referenceData` 写后读回对拍 · 活性看门狗 · outstanding 上界 · 「自证完成 vs 被掐断」的 exit cause 区分 |

### 背景事实（逐项 · 读码实测，2026-12-04）

| # | 事实 | 位置 |
|:--:|---|---|
| **B-1** | `TlmUnit` **无任何端口成员**；`sendRequest`/`lastResponse` 是探针式 virtual（基类空实现） | `include/core/tlm_unit.hh:49-53` |
| **B-2** | `TlmUnit::tick()` 递归 `internal_factory->getAllInstances()` 后调 `on_tick()`；**非 final** | `include/core/tlm_unit.hh:30-35` |
| **B-3** | codec 现有 **5 个入口**：`decode_external_request` / `decode_external_response` / `encode_shell_request` / `ShellOutstanding::complete_from_leaf` / `encode_external_response`；⛔ **无 `encode_external_request`** | `include/core/tlm_unit_codec.hh:61/89/109/140/174` |
| **B-4** | `ShellOutstanding` = **单个** `std::optional<TxnBlock> slot_`；`begin()` 见已有槽即抛 | `include/core/tlm_unit_codec.hh:128-134,170` |
| **B-5** | ⚠️ `complete_from_leaf` 的 **throw 发生在 `slot_.reset()` 之前** ⇒ 回声违例后槽**保持占用**（卡死语义） | `include/core/tlm_unit_codec.hh:147-162`（reset 在 `:162`） |
| **B-6** | `Packet` 已有方向域 `PacketType{PKT_REQ, PKT_RESP, PKT_STREAM_DATA, PKT_CREDIT_RETURN}` + `isRequest()/isResponse()` | `include/core/packet.hh:24-28,65-68` |
| **B-7** | ⚠️ `Packet::reset()` 置 `cmd = CMD_INVALID` 且 `type = PKT_REQ`；`PacketPool` **复用** Packet ⇒ 未显式设方向的包默认长得像请求 | `include/core/packet.hh:249-251` |
| **B-8** | ⚠️ `packet.hh:245` 的 `if (payload && !isCredit())` ⇒ **credit 包有意不带 payload** ⇒ 先查 payload 会把「包类型不对」误诊成「包是空的」 | `include/core/packet.hh:245` |
| **B-9** | ⭐ **`PKT_RESP` 在 Packet 平面 0 处赋值** —— 只在 ChStream 适配层（`stream_adapter.hh:136,227` · `dual_port_stream_adapter.hh:171` · `bidirectional_port_adapter.hh:130` · `cep/cohif_direction_traits.hh:37`） | 同左 |
| **B-10** | `clone_for_split()` **复制 `cmd` 与 `type`** ⇒ 克隆出的响应**继承请求的 `PKT_REQ`** | `src/core/packet_clone.cc:15-16` |
| **B-11** | `OutputStreamAdapter::send()` 用 `PacketPool::acquire()` **新建包** + `serialize_bundle`；失败 `release` 并返 false | `include/framework/stream_adapter.hh:136-162` |
| **B-12** | `serialize_bundle` 是整结构体 `memcpy`；`if (len < sizeof(BundleT)) return false`（**静默 false**） | `include/bundles/bundle_serialization.hh:23-27` |
| **B-13** | `SimplePort::send` → `other->recv(pkt)`，**同步递归**；`delay_cycles` 不参与 | `include/core/simple_port.hh:57-63` |
| **B-14** | ⚠️ `PortPair` 构造**无条件 bind**；`isBound()` 守卫**只在 Step 7c** | `include/core/simple_port.hh:38,51-54`；`src/core/module_factory.cc:1598` |
| **B-15** | `ChStreamTargetPort::recvReq` **内部已 `PacketPool::release(pkt)`** ⇒ 调用方 ⛔ 不得二次 release | `include/core/chstream_port.hh:72` |
| **B-16** | ⛔ `CrossbarTLM` **只有 `resp_out[NUM_PORTS]`、无 `req_out`**（就地自应答）⇒ 仓内**无转发型 ChStream 叶子** | `include/tlm/crossbar_tlm.hh:55,106-132` |
| **B-17** | ⛔ `MultiPortStreamAdapter::tick()` **只 flush `resp_out`、从不 flush `req_out`** ⇒ 透传叶子必须配**单端口 `StreamAdapter`** | `include/framework/multi_port_stream_adapter.hh:56-66` |
| **B-18** | `MemoryTLM` 已用 `tlm_unit::from_block(tlm_unit::to_block(req), resp)`（**Memory 叶子已会继承身份**）；无 backing 时写 `0xDEADBEEF`；`set_backing_view()` 注入真 backing | `include/tlm/memory_tlm.hh:249,292,117` |
| **B-19** | `TrafficGenTLM` 写**模块私有**小 handle（`req.txn_handle.write(issued_ + 1)`）；10% 随机触发 + 自有 `current_cycle_` | `include/tlm/traffic_gen_tlm.hh:408,351-375` |
| **B-20** | `src/CMakeLists.txt:175` 是全仓唯一 `add_library(cpptlm_core STATIC ${CORE_SOURCES})`；`:192` 是 `add_library(cpptlm_emulator SHARED …)` ⇒ ⛔ PoC 源文件**绝不进 `CORE_SOURCES`** | `src/CMakeLists.txt:175,192` |
| **B-21** | `test/CMakeLists.txt:6` `file(GLOB TEST_SOURCES "test_*.cc")` · `:24` 单个 `cpptlm_tests` target | `test/CMakeLists.txt:6,24` |
| **B-22** | `EventQueue::run(n)` 处理 `fire_time < cur+n`；`SimObject::initiate_tick()` 每拍自续 | `include/core/event_queue.hh:44-57`；`include/core/sim_object.hh:111-113` |

### 三个契约空洞（本 change 的存在理由）

| # | 空洞 | 证据 | 后果 |
|:--:|---|---|---|
| **H-1** | codec **无「壳 → 外部发请求」路径** ⇒ 透传单元**无法表达**（真源 15 §4.3 原五步流程亦无「外部出（请求）」） | `include/core/tlm_unit_codec.hh:61/89/109/140/174` | 多单元拓扑**结构上不成立** ⇒ 转发不是补漏，是**新增契约**（`ADR-X.18` D3） |
| **H-2** | 边界**不校验方向**：`decode_external_response` 只查 payload / `handle != 0` / `validate_block` / `classify_handle` | `include/core/tlm_unit_codec.hh:89-104`；`include/core/packet.hh:249-251` | 一笔**请求**包送进响应解码，只要 handle 合法就**通过** ⇒ 静默穿透（`ADR-X.18` D2） |
| **H-3** | `ShellOutstanding` **单槽** ⇒ 中间单元在同一条壳↔叶跳上需**同时**持有「A 发来、正等 C 回」与「准备交还 A 的响应」 | `include/core/tlm_unit_codec.hh:170` | 3 单元拓扑的中间单元**装不下**（`ADR-X.18` D4） |

⇒ **三个空洞都只在多单元拓扑上暴露**；单点 codec 测试永远测不到 ⇒ 这正是 PoC 该产出的东西。

---

## 范围

**In Scope**：

- **`include/core/tlm_unit_codec.hh`（改）** —— `ADR-X.18` D1~D4 的 codec 面：
  - **D2**：入向 `decode_external_request` 校验 `isRequest()`；`decode_external_response` 校验 `isResponse()`；校验顺序 = **payload 存在性 → 方向类别（四值分派）→ 身份**；违例 ⇒ `TlmUnitBoundaryError`（含**单元装配路径** + **实际 type 名**）。
  - **D3**：新增 `encode_external_request(Packet&, const TxnBlock&)`（⛔ **不**与 `encode_external_response` 合并为带 `bool` 的单一函数）。
  - **D3b**：`encode_external_response` 出向打标 `pkt.type = PKT_RESP`（**既有函数的行为补全**，X.18 显式授权）。
  - **D4**：`ShellOutstanding` 由单 `optional` 改为 **REQ / RSP 两槽**（各带 `idle` / `awaiting(H)` 状态机）+ **回声比对全数保留** + **回声驱动选腿**。
  - **D8**：`send == false` 的语义在 `TlmUnit` 边界收窄为「不可投递」⇒ 抛 + **释放通道槽**。
- **`include/core/tlm_unit_codec.hh`（改）· `cmd` 保全（P-0.5）** —— 出向响应 SHALL **保留 `Packet::cmd`**（`encode_external_response` 只 `replace_txn_block`、**不动 cmd** ⇒ `PacketPool::acquire()` 的包 cmd 是默认值 ⇒ 「响应携带 `CMD_READ`/`CMD_WRITE`」当前**不成立**）。⚠️ `ADR-X.18` **D1 明文不裁**本项 ⇒ 由本 change 承接。
- **`include/poc/`（新目录）** —— PoC 单元与叶子（**8 头**，见 Impact）；含 **`poc_forward_adapter`** = **方向选择性**的 `StreamAdapter` PoC 本地子类（转发叶子跨**两条** ChStream 链路 ⇒ 核心适配器的无条件 flush + 出向口回落会把响应发到错误的下游口 ⇒ **AC-POC-03**；⛔ **不改核心 `StreamAdapter`**）。
- **接线纪律（2 条，metis 1 轮新发现）** —— ① PoC 拓扑 SHALL 用 `SimObject::add_child()` 建立 parent 链（`addInternalInstance` **不**设 parent ⇒ 否则 `unitName()` 无路径 ⇒ **P-4.1 不可构造**）；② 每个端口 SHALL 有 **PoC 侧具名标识串**（如 `M.req_out`）—— `SimplePort` **无 name 字段** ⇒ **AC-POC-04**。
- **基线纪律** —— 零 diff 守卫的基线 SHALL **钉死**为常量 commit（照 `test/test_cep_module_factory_seam.cc:45` 范式），env **仅作调试覆盖**；⛔ **禁用 `merge-base` 缺省**（`ADR-X.20` 2026-12-03 SU 已点名否决）+ ⛔ 禁用 `git diff HEAD`。
- **`src/poc/`（新目录）** —— `CMakeLists.txt`（独立 STATIC target `cpptlm_poc`，⛔ 禁 GLOB）+ 实现源。
- **测试（新增 2 个）** —— `test/test_tlm_unit_poc_topology.cc`（进程内判据）+ `test/test_tlm_unit_poc_verification.cc`（对账：Scenario→证据映射 + ctest 命中数 + 防陈旧行）。⚠️ **命名一律 `tlm_unit_poc*` 前缀，⛔ 不用 `poc_*`**（CEP 先例自伤教训：`test/test_cep_poc_spike_verification.cc:9-16`）。
- **`test/CMakeLists.txt`（改）** —— 注册 ctest 条目 + LABELS（§7.3 T1' 的 `family:poc` / `strength:*` 两维）。
- **文档** —— `docs/architecture/17-tlm-unit-poc-verification.md` §6 的 P 系列按 **V17-19** 收敛为**指针**（组名 + 计数 + 指向本 change 的 `tasks.md`）——⚠️ **该文件属真源 1（architect 域）**，本 change 只在 `design.md` 登记该义务，由 architect 或 builder 在授权后执行。

**Out of Scope**：

- **`ADR-X.21` D2 全部**（`TlmUnitPacketPort` / `ModuleFactory` 装配 / `classify_endpoint` 守卫 / Step 7c 分流 / 平面守卫）⇒ **独立 change**。本 change 手工接线**真实端口对象**但**不建装配语义**（doc17 §9 R4）。
- **`ADR-X.18` D7 排除项** —— 单元**自发**事务（驱逐 / writeback；`parent` 取 0 还是被驱逐请求 handle？`completion` 谁写？）⇒ 独立立项（doc17 §9 R10）。⛔ PoC **不引入驱逐型叶子**。
- **`SenderState` 等价物** ⇒ 引入即第二套关联机制（违反 `ADR-X.20` 唯一真源）。
- **多笔并行在途**（`ADR-X.20` V-25 / `ADR-X.18` D5：同一配对通道上多笔 ⇒ fail-loud）⇒ 上限是 Phase 5 的独立关联 token。
- **时间层**（真源 15 §6 R0~R4 = P4）⇒ ⛔ 不动 `EventQueue` 排序语义 / 泄漏行为。P-5.6 只**观察不修**。
- **`TxnBlock` 字段集 / Bundle 结构体 / 4 个冻结头** ⇒ **零 diff**。
- **装配期环检测**（`ADR-X.18` B-1 / V-14）⇒ 长期义务登记在 `ADR-X.21` 的 `## Status Update`；**过渡纪律**：D2 落地前，PoC 拓扑 SHALL 经**人工确认无环**并记入审稿报告。⛔ 本 change **不自建**运行时 `hop_count` 守卫（X.18 E-1）。
- **既有测试文件删除** ⇒ ⛔ **零删除**（doc17 §7.2 的 B1~B4 四条实测阻塞理由）。退役 = **分层 + 打标 + 入库清单 + 对账闸**（doc17 §7.3 T1'~T5），且 T5 逐族迁移的前置 = 真源 15 **P5（叶子壳化）** ⇒ **本 change 只落 T1' / T2 / T3 / T4 的骨架**，T5 随 P5/P6 推进。
- **协议正确性 / 性能 / 时序精度 / conformance** ⇒ ⛔ 不裁定。
- **复用 `TrafficGenTLM` 当发起端** ⇒ ⛔ 不复用（10% 随机触发不可复现地影响「≤N 拍」判据 + 自有 `current_cycle_` + 私有 id）。写**专用最小叶子**，并把「壳覆写私有 id」作为 **P-2.4** 的判据而非绕开它。

### 关键场景

- **S1 · 三形态拓扑** —— 发起端 / 透传端 / 接收端各一，**形态 A**（壳包 ChStream）；**同一组判据**另跑**形态 B**（`TlmUnit` 子类自身实现 Packet 端口，⛔ 不含 ChStream 叶子）+ **形态 C**（纯壳冒烟）。
- **S2 · 真实搬运** —— 身份经**真实** `OutputStreamAdapter::send` → `PacketPool::acquire` → `serialize_bundle` → 对端 `deserialize_bundle` 往返；⛔ 测试里**不得**出现 `leaf_->process(bundle)` 式直连。
- **S3 · 方向与通道** —— 方向违例 fail-loud；`ShellOutstanding` 双通道分槽 + 状态机；**回声驱动选腿**（合法交错不误抛；歧义必抛）。
- **S4 · 错误路径** —— `send` 失败 ⇒ 抛 **且** 通道槽回 `idle` + `PacketPool::current_usage()` 归零（⛔ 不卡死、不泄漏）。
- **S5 · 活性** —— 发起端具**活性看门狗**（N 拍无进展**当场**报错）+ `referenceData` **写后读回对拍**。
- **S6 · 终止原因** —— 区分「被测对象**自证完成**」与「**拍数耗尽被掐断**」（⛔ 不断言精确周期数）。
- **S7 · 非回归** —— `[tlm_unit]` 全绿；`--list-types` 与基线**逐行一致**（PoC **不**注册 `ModuleFactory` 类型）。

---

## Why

**P1（`cpptlm-tlm-unit-kernel`）把「事务边界契约」在**单点 codec 往返**上验到了 31/31 PASS —— 但它验的不是拓扑数据流。三个真实空洞（H-1 / H-2 / H-3）都只在多单元拓扑上暴露，而 P1 的测试里 `StreamAdapter` / `PortPair` / `MasterPort` / `SlavePort` / `PacketPool::current_usage()` **零出现**。**

- **契约层完整 ≠ 拓扑层成立**：P1 全部靠手抄 `from_block(to_block(req), resp)` 绕过搬运（doc17 E-1~E-5）⇒ 「`serialize_bundle` 的 `len < sizeof(BundleT)` 会不会静默返 false」至今**未跑过一次**。
- **多单元拓扑今天无法表达**：没有出向请求路径（H-1）⇒ 透传单元无处落地；方向不校验（H-2）⇒ 方向错可静默穿透；单槽（H-3）⇒ 中间单元装不下两个配对通道。⇒ **不是「再写一批测试」，是「补一条契约」**。
- **「跑完了」≠「自证完成了」**：gem5 的 `ref/simple` 的 exit cause 是 `Exiting @ tick 18446744073709551615 because simulate() limit reached`（**被掐断**），而 `ref/test` 是 `because Ruby Tester completed`（**自证**）—— 二者形式上都「跑完了」，含义完全不同。⇒ 只写「≤N 拍完成」的判据**两种情形都为绿 = 恒真风险**。
- **底座锚点会静默腐烂**：gem5 自身的 `simple_memobj_test` 与 `simple_cache_test` 的 verifier **都指向 `ref/hello`** ⇒ 跑的是 memobj/cache、比的却是 hello 的输出 ⇒ **基线配错却仍判绿**。⇒ PoC 必须自带**对账闸**（Scenario→证据映射 + `ctest -R` 恰好命中 N + 防陈旧行）。

⇒ **先让「事务边界在拓扑上成立」成为可执行证据，再谈拆分/聚合（P2/P3）与业务叶子壳化（P5/P6）。**

---

## What Changes

按 6 步（每步编译通过、可独立 revert；**T0 与 T1 必须同批**——见陷阱 1）：

1. **T0 · codec 方向与出向请求路径（`ADR-X.18` D2 / D3 / D3b / D8 / P-0.5）** —— `include/core/tlm_unit_codec.hh` 加 `encode_external_request`；入向双向方向校验 + 四值分派；`encode_external_response` 打标 `PKT_RESP` + **保留 `cmd`**；`send == false` ⇒ 抛 + 释放槽。
   ⚠️ **T0 与 T1 必须同批落地**：只上 D2（方向校验）而无 D3b（出向响应打标）⇒ 经 `clone_for_split` 的响应继承 `PKT_REQ` ⇒ **合法响应全被误拒、快乐路径全红**（X.18 D2 末段 + R4 + V-3 已钉死）。
2. **T1 · `ShellOutstanding` 按配对通道分槽 + 状态机 + 回声驱动选腿（`ADR-X.18` D4）** —— REQ / RSP 两槽（各 `idle` / `awaiting(H)`）+ **事件×迁移表**（E1~E5）+ **回声比对全数保留** + **歧义必抛**（⛔ 禁 recency 猜腿）。
2. **T2 · PoC 落点与独立 target（doc17 裁决 1）** —— `include/poc/` + `src/poc/` + `src/poc/CMakeLists.txt`（`add_library(cpptlm_poc STATIC …)` 显式列源 + `target_include_directories(... PUBLIC ${CMAKE_SOURCE_DIR}/include)` + `target_link_libraries(cpptlm_poc PUBLIC cpptlm_core)`；⛔ **绝不**在 `cpptlm_core` / `cpptlm_emulator` 上链 `cpptlm_poc`）。
3. **T3 · 三个叶子 + 三形态拓扑（doc17 §4 + 裁决 1 文件清单）** —— `PocTrafficGenLeaf`（自造确定性流量）· `PocForwardLeaf`（req_in/req_out/resp_in/resp_out 四件套，**必须配单端口 `StreamAdapter`**，⛔ 不用 `MultiPortStreamAdapter`）· `PocMemoryLeaf`（薄封装 `MemoryTLM` + `set_backing_view`）· `PocBareUnit`（形态 C）· `PocPacketUnit`（形态 B）· `PocTopology`（**手工接线器**：真实 `PortPair` / `MasterPort` / `SlavePort` / `StreamAdapter`）。
4. **T4 · 判据实现（45 条 P 判据的测试侧）** —— `test/test_tlm_unit_poc_topology.cc`（P1~P6 组的行为断言 + 变异配套 fixture）+ `test/test_tlm_unit_poc_verification.cc`（对账：Scenario→证据显式映射表 + `ctest -R tlm_unit_poc` **恰好命中 N** + 防陈旧行 + LABELS 计数对账）。
5. **T5 · 构建与回归接线** —— `test/CMakeLists.txt` 注册 ctest + LABELS（`family:poc` / `strength:smoke|exact|fail-loud`）；`--list-types` 与基线逐行一致；`[tlm_unit]` 全绿；`./build.sh && ./test.sh --mode off` 全绿；文档三闸通过。

> **实施以 `ADR-X.18` D1~D8 为准**：实施中若发现必须改 X.18 的**决策内容**（而非实现细节）⇒ 停该 change 的剩余 task，按 `design_drift` 反馈回 architect，⛔ 不得顺手改已签批/已审结的 ADR。

---

## Acceptance

> **判据口径（doc17 §6 通用要求 · 2026-12-04 metis 1 轮收敛）**：
> ① 每条打**具体数值**（N、拍数、在途数、命中数均给死值），⛔ 不接受「字段相等」式弱断言；「不固化计数」纪律**只约束计数**（用例数 / 断言数），⛔ **不约束行为参数**；
> ② **变异**：⭐ 条目 + P1/P2 组**已逐条给出**（见每条的「变异/反向」列）；其余条目的变异与反向断言在 `design.md` §4 判据落位表补齐，`tasks.md` T5.3 **逐条核对，缺一条判红**（**AC-POC-06**）；
> ③ 正向判据 SHALL 配 **≥1 条反向断言**；
> ④ 反向断言 SHALL 写**有效期**（CEP 修订④教训：条件变化后会恒红）—— 「永久」仅用于**不依赖单 outstanding / deep copy 语义 / 形态假设**的条目；
> ⑤ **⛔ 不固化计数** —— 一切计数用命令取数（`[tlm_unit]` 的断言数随提交漂移 ⇒ 固化即静默腐化）。
>
> **红绿归属图例**：🔴 **判据退化红**（恒真 / 漏检 / 反向断言不红 ⇒ ctest 红 ⇒ **缺陷，必须修**）· 🟢 **结论仍绿**（判定结论为红 ⇒ ctest **仍绿** ⇒ **这就是 PoC 的交付物**，须登记）· ⟢ **观察项**（不作判据，只登记取证）。
>
> **编号约定（三套，各有唯一角色）**：
> - **`P-x.y`** = doc17 §6 的 P 判据（**1:1 保留原编号**，⛔ 不改语义、不换内容）；
> - **`AC-X18-V<n>`** = `ADR-X.18` 自身 `## Verification` 的 V 判据**落点**（X.18 Metadata 义务：「立项后**回填 change AC 编号**」）；
> - **`AC-POC-<nn>`** = 本 change **自有**缺口（metis 1 轮新发现，doc17 §6 无对应编号）；
> - **`V17-<n>`** = doc17 §10 的结构性判据（落点 / 命名 / 退役 / 红绿分离）。
>
> ⚠️ **判据真源的方向（避免双真源）**：**立项后**的判据真源 = `openspec/changes/cpptlm-tlm-unit-poc/proposal.md` 的 `## Acceptance`（本节）；`design.md` 只承载**实施落位表**（变异行 / 观测点 / 有效期），doc17 §6 按 **V17-19** 收敛为**指针**。

### P0 — 前置（`ADR-X.18` 的实施；doc17 §6 P0 节，**编号 1:1**）

- [ ] **P-0.1**（doc17 P0.1 · D3 + D3b · 出向请求路径 + 发请求/发响应不混淆）：`tlm_unit::encode_external_request(Packet&, const TxnBlock&)` **存在且独立**；`encode_external_response` **出向打标 `pkt.type = PKT_RESP`**（⇒ 「发请求」与「发响应」在 `Packet::type` 上**不混淆**）。
  **判据（机判）**：① `static_assert(std::is_same_v<decltype(&tlm_unit::encode_external_request), void(*)(Packet&, const TxnBlock&)>)`；② `grep -rn "encode_external_request(.*bool" include/ src/ test/` **无命中**（⛔ 禁 bool 合并签名）；③ `grep -c "encode_external_request" include/core/tlm_unit_codec.hh` **== 2**（声明 + 定义）；④ `grep -rn "encode_external_packet" include/ src/ test/` **无命中**（**仅作反向提示，不是判据** —— 该名字从未存在过，grep 它恒无命中 ⇒ 无判别力）。
  **变异**：并入 `encode_external_response(..., bool)` ⇒ ①/② 编译失败或判红。**红绿**：🔴。
- [ ] **P-0.2**（doc17 P0.2 · D2 · 双向方向校验 + 四值分派）：`decode_external_request` SHALL 校验 `pkt->isRequest()`；`decode_external_response` SHALL 校验 `pkt->isResponse()`；`PKT_CREDIT_RETURN` / `PKT_STREAM_DATA` 到达边界 SHALL 抛且消息含「**非事务类型包**」。
  **判据**：① `PKT_REQ` 进请求解码**不抛**、`PKT_RESP` 进响应解码**不抛**（正向配套）；② `PKT_REQ` 进响应解码 ⇒ 抛且消息含**单元装配路径** + **实际 type 名**；③ **不带 payload** 的 credit 包 ⇒ 抛且消息**分类正确**（若报「缺失 payload」⇒ 诊断根因错 ⇒ 红）；④ 校验顺序 = **payload 存在性 → 方向类别 → 身份**（方向错的包 SHALL **不推进水位**）。
  **变异**：删 D2 方向断言 ⇒ ②必红；把四值分派并入「缺失 payload」分支 ⇒ ③必红。**红绿**：🔴。⚠️ **必须与 P-0.1 的 D3b 打标同批**。
- [ ] **P-0.3**（doc17 P0.3 · D4 · `ShellOutstanding` 按配对通道分槽 + 每通道状态机 · **结构性判据**）：`ShellOutstanding` SHALL 暴露**两个独立槽**（`REQ` / `RSP`），每槽态 ∈ {`idle`, `awaiting(H)`}；同一壳 SHALL 可**同时**持有 `REQ == awaiting(H1) ∧ RSP == awaiting(H2)`。
  **判据**：① 同一壳同时 arm 两槽 ⇒ **不抛**（结构性前提 ⇒ P-5.4 的「两通道各一笔不抛」才有意义）；② 每槽的 `idle/awaiting` 状态可独立观测；③ 单 outstanding 的**单槽**实现 ⇒ ① 必红（合并回单槽 ⇒ 第二槽 arm 即抛）。
  **变异**：把两槽合并回单 `optional` ⇒ ① 必红。**红绿**：🔴。
- [ ] **P-0.4**（doc17 P0.4 · 零 diff 守卫 · **8 项路径 + 钉死基线**）：`git diff --name-only "$BASELINE" -- <8 paths>` 输出**为空**，`<8 paths>` = 4 个冻结头（`cpptlm_emulator.h` / `pcie_endpoint_tlm.h` / `pcie_display_device.hh` / `pcie_bundles_tlm.hh`）+ `include/core/txn_block.hh` + `include/bundles/cache_bundles_tlm.hh` + `include/ext/txn_block_ext.hh` + `include/framework/transaction_tracker.hh`。
  ⚠️ **基线必须钉死为常量**（照 `test/test_cep_module_factory_seam.cc:45` 的 `constexpr const char* kCepBaselineCommit = "…"` 范式；env `TLM_UNIT_POC_BASELINE_COMMIT` **仅作调试覆盖**）—— ⛔ **禁用 `git merge-base origin/main HEAD` 作缺省**（`ADR-X.20` 2026-12-03 SU 已点名否决：change 合入主干后**必假红**）；⛔ **禁用 `git diff HEAD`**（提交后恒绿 = 没有守门）。
  ⚠️ **PoC 源不进 `CORE_SOURCES`**：判据 = `grep -rn "poc/" src/CMakeLists.txt` **无命中**（比 `nm` 更直接 —— `nm` 查不到「加了源但符号未被引用」的形态）。
  `run_git` 在 git 失败时**抛异常**（不得判成「未改动」）。**红绿**：🔴。
- [ ] **P-0.5**（doc17 P0.5 · `cmd` 保全 + **来源契约**）：出向响应 SHALL **保留 `Packet::cmd`**（读事务 `CMD_READ` / 写事务 `CMD_WRITE`），⛔ 不得是 `CMD_INVALID`；`Packet::type` 独立表达方向 ⇒ **两域各表达各自的东西**。
  ⚠️ **来源契约（实现约束）**：`CacheRespBundle` **无 `is_write` 字段**（只有 `CacheReqBundle` 有）⇒ 壳**无法**在响应方向从 Bundle 取到读写语义 ⇒ 壳 SHALL 在**入向请求**时记住其 `cmd`（随 `TxnBlock` 一起进 outstanding），出向响应时**还原**。
  **变异**：打包响应时 `pkt.cmd = CMD_INVALID` ⇒ 本条必红。**红绿**：🔴。⚠️ `ADR-X.18` D1 **明文不裁**本项 ⇒ 由本 change 承接。

### P0b — 冒烟层（形态 C；doc17 §6 P0b）

- [ ] **P-1.0**（形态 C 冒烟 · **同 fixture 两组断言**）：**3 个空 `TlmUnit`**（无叶子无业务）挂在 **1 个裸壳父单元**下 ⇒ ① 3 个子单元 `onTickCalls()` **每拍各 +1**（跑 **8 拍** ⇒ 各 == 8）；② 父单元 `tick()` 递归推进 3 个子单元（子计数 == 8）且父自身 `on_tick()` 也 **+1**（父计数 == 8）—— ② 即 **P-6.3** 的递归语义（**同一 fixture、不重复实现**）。
  ⚠️ **接线纪律**：父子关系 SHALL 用 `SimObject::add_child()` 建立（`include/core/sim_object.hh:199-202` 会 `set_parent`）—— `SimModule::addInternalInstance()`（`include/core/sim_module.hh:237-243`）**只** `addInstanceForTesting`、**不**设 parent ⇒ 不用 `add_child` 则 `unitName()` 无路径（⇒ **P-4.1 不可构造**）。
  **变异**：删 `TlmUnit::tick()` 里的 `on_tick()` 调用 ⇒ ① 计数恒 0 ⇒ 本条必红。**红绿**：🔴。

### P1 — 拓扑可达 + 事务闭环（doc17 §6 P1）

- [ ] **P-1.1**（闭环）：3 单元装配成功；一笔**读**事务 A→M→C→M→A 全链路闭环，响应回到 A 且 `PocTrafficGenLeaf` **计数 `numRecv == numSent`（各 == 1）**。**变异**：删掉 M 的转发调用 ⇒ 发起端超时未收齐 ⇒ 本条必红。**红绿**：🔴。
- [ ] **P-1.2**（读 · backing 判别力）：读事务的响应数据 == **backing 预置值**（逐字节）；⚠️ **必须 `set_backing_view()` 注入真 backing** —— `MemoryTLM` 无 backing 时写 `0xDEADBEEF`，不注入则「数据正确」判据**失去判别力**。**反向**：不注入 backing ⇒ 本条必红。**红绿**：🔴。
- [ ] **P-1.3**（写）：写入值落到 backing，随后**同地址读回 == 写入值**（逐字节）。**变异**：backing 写成只读 ⇒ 本条必红。**红绿**：🔴。
- [ ] **P-1.4**（I2 不可变）：`handle` **跨 A / M / C 三单元全程逐位不变**，且 == **本次分配返回的值**（⛔ **不用字面常量** —— `next_issued_` 单调推进，固定值在不同用例间必假红；per `ADR-X.20` V-17①）。
  ⚠️ **跳数按形态表述**（⛔ 不写死「4 次 Bundle 转换」）：形态 A = 2 出向 + 2 回向 Packet 跳 + 4 次 Bundle 转换；**形态 B = 0 次 Bundle 转换**（无 ChStream 叶子）⇒ 判据只表述为「三点逐位相等」。
  **变异**：中间单元重分配 handle ⇒ 本条必红。**红绿**：🔴。
- [ ] **P-1.5**（8 字段三点相等 · ADR-X.21 V-8 的拓扑版）：`TxnBlock` **8 字段**（`handle`/`parent`/`sibling_index`/`sibling_total`/`completion`/`type_id`/`len`/`flags`）在 **A / M / C 三个观测点逐字段相等**。**变异**：M 把 `completion` 归零 ⇒ 本条必红。**红绿**：🔴。
- [ ] **P-1.6**（D6① · `parent` 不改写）：中间单元**不改写 `parent`**（前向 ≠ 分裂 ⇒ `parent` 恒 0）。**变异**：M 把 `parent` 写成自身 handle ⇒ 本条必红。**红绿**：🔴。
- [ ] **P-1.7**（`type_id`）：`type_id` 三点一致且来自 `payload_type_registry::register_type()`；⛔ **不用魔法常量**。**双变异**：**主** = 让 M 侧**硬编码** `type_id` 而非查表；**辅** = 改注册表分配顺序（⚠️ 辅变异**单独**做可能不改变已分配的值 ⇒ 主变异才是判别力来源）。**红绿**：🔴。
- [ ] **P-1.8**（方向域 vs 读写域）：读事务 `cmd == CMD_READ ∧ type == PKT_REQ`；其响应 `cmd == CMD_READ ∧ type == PKT_RESP`（**读写信息不被方向覆盖**）；⚠️ `cmd` 的来源见 **P-0.5 的来源契约**。**变异**：打包响应时重置 `cmd` ⇒ 本条必红。**红绿**：🔴。
- [ ] **P-1.9**（⭐ 写后读回对拍 · 非字面常量）：发起端维护 `referenceData[addr]`（**8 字节粒度**）；**写**事务更新它、**读**事务**逐字节比对**；不符 ⇒ fail-loud。⇒ 同时验住「写入路径」与「读出路径」**两个方向**。**变异**：backing 只读（写不落）⇒ 读回旧值 ⇒ 本条必红。**红绿**：🔴。
- [ ] **P-1.10**（⭐ 未发出的响应 ⇒ 当场 assert）：收到**未发出**的响应 ⇒ **在收包点**当场抛（不是「计数对不上再查」）。
  ⚠️ **机制归属**：`classify_handle` 三态 = `InLedger` / `Late` / `Unknown`（`include/core/tlm_unit_codec.hh:42-46`）⇒ 「未发出」= **`Unknown`**（`handle >= next_issued()` 且不在账本）⇒ 抛；**合法迟到** = `Late`（`handle < next_issued()` 且不在账本）⇒ **不**抛（归 **P-4.2**，⛔ 与本条互斥）。
  **反向 fixture**：让 C 回一个**本端从未发出**的 handle（`handle >= next_issued()`）⇒ **必红**（若被静默吞掉 ⇒ 判据退化）。⚠️ 「同一 handle 回**两次**」**不属本条**（第二次落在 `Late` ⇒ codec 层不抛）⇒ 归 **AC-X18-V8**（通道状态机层）。**红绿**：🔴。

### P2 — 真实 ChStream 搬运（doc17 §6 P2 · Q1）

- [ ] **P-2.1**（真实搬运）：身份经**真实** `OutputStreamAdapter::send` → `PacketPool::acquire` → `serialize_bundle` → 对端 `deserialize_bundle` 后 **8 字段完整**；且测试文件里 ⛔ **无** `leaf_->process(bundle)` 式直连。**反向**：把 `serialize_bundle` 的长度判据改严（`len < sizeof+1`）⇒ `send` 返 false ⇒ 必须被 **P-2.3** 抓到，⛔ 不得静默。**红绿**：🔴。
- [ ] **P-2.2**（⭐ 「extension 不存活」被显式证实 · 只判否定面 · **观测点已定**）：跨 ChStream 跳后 `get_txn_block(payload)` 返回**全 0** ⇒ 证实「ChStream 边界重建 Packet ⇒ extension 必丢」（**结构性事实**：`OutputStreamAdapter::send` 用 `PacketPool::acquire()` **新建包** ⇒ 新包无 extension；⛔ 表述为「未携带 `TxnBlockExt`」而非「reset 清空」）。
  ⚠️ **观测点** = 对端 `process_request_input` **内部**、**release 之前**（`ChStreamTargetPort::recvReq` 内部已 `PacketPool::release(pkt)`，`include/core/chstream_port.hh:72`）⇒ ⛔ **不得**在 release 之后读 `pkt->payload`（野指针），⛔ **不得**把 `Packet*` 缓存跨拍（UAF）。
  **变异（当下可执行）**：在 `OutputStreamAdapter::send()` 里、`port->send(pkt)` 之前补一行 `replace_txn_block(*pkt->payload, <原 block>)` ⇒ extension **竟然存活** ⇒ 本条 SHALL 变红。⛔ **若该变异不红 ⇒ 本条恒真、无判别力 ⇒ 判 PoC 缺陷**。**红绿**：🔴。
- [ ] **P-2.3**（`send` 失败 fail-loud · **构造与 P-4.4 互斥**）：payload 长度不足 ⇒ `serialize_bundle` 失败 ⇒ `send` 返 false ⇒ 边界抛 `TlmUnitBoundaryError`。⚠️ **本条的构造只取「payload 长度不足」**；「端口未绑定」归 **P-4.4**（⛔ 两者共用同一 `check_send_result` 机制 ⇒ 构造必须互斥否则判别力重叠）。**变异**：去掉 `check_send_result` ⇒ 事务**静默蒸发** ⇒ **P-1.1 超时红**。**红绿**：🔴。
- [ ] **P-2.4**（I3 壳强制覆写 · **抛点已定**）：壳**强制覆写**叶子身份生效 —— 叶子写**模块私有小 handle**（照 `TrafficGenTLM:408` 的 `issued_+1` 形态），出壳后必须 == **全局 handle**。
  ⚠️ **反向 fixture（抛点 = 回声比对点，⛔ 不是首次覆写点）**：叶子把响应 Bundle 的 `txn_handle` 写成**不同于 outstanding 的非 0 值** ⇒ 壳在**回声比对点**抛（含 expected/actual）；而叶子把 `txn_handle` 写成 **0（漏写）** ⇒ 壳覆写后**不抛**（I3「叶子写错也无害」的例外：0 = 未设置）。**红绿**：🔴。

### P3 — 所有权与生命周期（doc17 §6 P3 · Q3 · ADR-X.21 V-7 的拓扑版）

- [ ] **P-3.1**（池归零）：`PacketPool::current_usage()` 在**成功路径**与**每条失败路径**后都归零（ASan 跑）。⚠️ **口径**：只判「**无本 change 引入的、非 pool-retention 的**新增占用」（`PacketPool` 单例 freelist 不排空 ⇒ LSan 的**既有**留存单列，另立 improvement）。**红绿**：🔴。
- [ ] **P-3.2**（deep copy）：跨边界是 deep copy —— 接收方 release 入向原包后，**发送方副本仍可读**（8 字段仍相等）。**反向**：出向改成「直接转发同一 `Packet*`」⇒ 接收方 release 后发送方读到已回收对象 ⇒ 本条必红（ASan `heap-use-after-free`）。**红绿**：🔴。
- [ ] **P-3.3**（⛔ 不得二次 release）：`ChStreamTargetPort::recvReq` **内部已 release** `Packet*` ⇒ 壳**不得二次 release**。**反向**：壳里补一句 `PacketPool::release(pkt)` ⇒ ASan `double-free` ⇒ 本条必红。**红绿**：🔴。
- [ ] **P-3.4**（响应路径对称 · **可断言形态**）：M→A 的响应被 A release 后，M 侧**无悬垂引用** ⇒ 判据 = **ASan 无 `heap-use-after-free` 报告**（⛔ 「悬垂引用」不是可断言项）。**反向**：M 侧缓存入站 `Packet*` 跨拍 ⇒ 下一拍读已回收对象 ⇒ 本条必红。**红绿**：🔴。
- [ ] **P-3.5**（⭐ `send` 抛异常后槽必须被释放）：`send` 抛异常后 **outstanding 通道槽 SHALL 回 `idle`** ⇒ 后续事务**可继续**。**反向**：故意触发一次 `send` 失败后再跑一笔正常事务 ⇒ 第二笔必红（若槽未释放）。**红绿**：🔴。
- [ ] **P-3.6**（⭐ 槽释放与「可再发」的先后顺序）：抛异常后必须**先清槽、再允许下一笔**，且不得留下「槽已清但下游仍认为在途」的半态。**反向**：把「清槽」挪到「允许下一笔」之后 ⇒ 本条必红。**红绿**：🔴。
- [ ] **P-3.7**（outstanding 上界可观测 · **具体值 + 变异**）：PoC SHALL 断言「**在途数 == 1**」（单 outstanding 拓扑下）⇒ 变异：让壳在**同一通道**再发一笔而不检查 ⇒ 在途数 == 2 ⇒ **本条必红**（若实现仍报告 1 ⇒ 判据退化）。**红绿**：🔴。

### P4 — fail-loud 在拓扑里真的响（doc17 §6 P4）

- [ ] **P-4.1**（缺身份的定位）：中间单元收到**缺 `TxnBlock`** 的外部请求 ⇒ 抛，且消息含**中间单元的装配路径**（`unitName()` 的 `get_parent()` 链）。⚠️ **接线纪律**：PoC 拓扑 SHALL 用 `add_child()` 建立 parent 链（见 **P-1.0** 的接线纪律条）—— `addInternalInstance` **不**设 parent ⇒ 不用 `add_child` ⇒ 本条**不可构造**。**反向**：错误消息只带短名 ⇒ 本条必红。**红绿**：🔴。
- [ ] **P-4.2**（孤儿 vs 合法迟到 · 正反两面）：凭空大 handle（`handle >= next_issued()`）⇒ 孤儿 fail-loud；合法迟到（`handle < next_issued()` 且不在账本）⇒ **不**抛。**反向**：把「不在账本 ⇒ 一律孤儿」⇒ 合法迟到被误杀 ⇒ 本条必红。**红绿**：🔴。
- [ ] **P-4.3**（⭐ 方向违例）：把 `type == PKT_REQ` 的 Packet 送进 `decode_external_response` ⇒ **必须抛**（H-2 的直接回归门）。**变异**：删 D2 断言 ⇒ 本条必红。**红绿**：🔴。
- [ ] **P-4.4**（链路断开 · **构造与 P-2.3 互斥**）：端口**未 `PortPair` 绑定** ⇒ `SimplePort::send` 在 `pair == nullptr` 时**返回 false**（`include/core/simple_port.hh:57-63`，不崩）⇒ 壳出向路径的 `check_send_result` SHALL 抛且错误含**单元名**；⛔ 不得静默丢。**变异**：去掉该处 `check_send_result` ⇒ 本条必红。**红绿**：🔴。
- [ ] **P-4.5**（⭐ 二次 `PortPair` 绑定 ⇒ fail-loud · **本 change 的显式二选一 = PoC 本地接线守卫**）：同一端口二次 `PortPair` 绑定 ⇒ **当场抛**（错误含单元名 + **PoC 侧具名端口串**，见 **AC-POC-04**）。
  **决策理由**：① 核心 `PortPair` 构造即无条件 bind（`include/core/simple_port.hh:46-49`），改它须先**全量回归**确认仓内无既有「静默二次绑定」依赖，风险面远超 PoC；② 核心语义归 **`ADR-X.21` 族**（装配面；`ADR-X.18` Metadata 已明文把 P-4.5 排除出其范围）；③ 裁决 1 的可丢弃性要求 PoC 守卫随 `include/poc/` 一起删除 ⇒ **零生产影响**。
  ⚠️ **与 gem5 的有意分歧**：gem5 `Port::bind` **允许覆盖**并静默解绑旧对端（`src/sim/port.test.cc:107-127` 的 `OverwriteConnection` 正是断言这个行为）⇒ ⛔ 实施者不得拿 gem5 当「可以覆盖」的依据。
  **反向**：守卫去掉 ⇒ 二次绑定静默成功 ⇒ 本条必红。**红绿**：🔴。**遗留**：核心 `PortPair` 的二次绑定语义**仍待独立 change**。

### P5 — tick 驱动与 outstanding（doc17 §6 P5）

- [ ] **P-5.1**（≤N 拍完成 · **N = 12**）：事务在 **≤ 12 拍**内完成（⛔ **不**写「恰好 N 拍」—— 时间层属真源 15 §6 **P4**，钉死精确周期会让 P4 改语义时 PoC 变**假红**）。**红绿**：🔴。
- [ ] **P-5.2**（tick 递归 · **可断言形态**）：每单元每拍 `tick()` 各推进一次 ⇒ 判据 = **各单元 `onTickCalls()` 每拍 +1**（跑 8 拍 ⇒ 三点各 == 8）。**变异**：删 `TlmUnit::tick()` 里的 `on_tick()` 调用 ⇒ 计数不再 +1 ⇒ 本条必红。**红绿**：🔴。
- [ ] **P-5.3**（幂等 · **可断言形态**）：下游未回时，透传单元**不重复发**同一笔 ⇒ 判据 = **M 的 `req_out` 按 `handle` 计的写次数 == 1**。**变异**：去掉幂等守卫 ⇒ 写次数 > 1 ⇒ 本条必红。**红绿**：🔴。
- [ ] **P-5.4**（⭐ 同一配对通道第二笔 ⇒ fail-loud）：**同一配对通道**上第二笔在途 ⇒ 必须 fail-loud；**反向**：两通道各一笔 ⇒ **不得**抛。⇒ 实测 **裁决 4 / `ADR-X.18` D4 有没有把 V-25 掏空**：若「两通道各一笔」也抛 ⇒ 分槽没生效；若不抛**且**下一条也不红 ⇒ 回声恒真。**红绿**：🔴。
- [ ] **P-5.4b**（⭐ 判别力转移到「通道 + 时序」）：① **空通道到达**即违例（叶在无人等待的通道上回交 ⇒ 抛）；② **时序倒置**即违例（响应早于转发到达 ⇒ 抛）。⛔ **不得只靠 handle 比对**判「配对正确」（两通道期望的是**同一个** handle ⇒ handle 相等**不能**区分误投）。**反向**：删掉「空通道到达」检查 ⇒ 本条必红。**红绿**：🔴。
- [ ] **P-5.5**（回程端口反查）：中间单元按**入向槽**取回回程端口正确（响应发回 A 而非误发 C）。**变异**：反向槽记错端口 ⇒ 响应误投 ⇒ 本条必红。⚠️ **有效期**：仅在**单入向**下成立（`ADR-X.18` B-5 明确**不承诺多入向汇聚**）⇒ 引入第 2 个外部入向端口前**须重设**。**红绿**：🔴。
- [ ] **P-5.6**（观察项 · **不作判据 · 已定量**）：tick 驱动会实际跑到 `EventQueue` 每拍 `new TickEvent` 的泄漏（`include/core/event_queue.hh:49-57` 不 `delete` 事件 + `include/core/sim_object.hh:111-113` 每拍新建）。⛔ **不在 PoC 修** —— 属 P4。**登记取证**：跑 **8 拍** ⇒ 记录 `TickEvent` 泄漏**实测计数**（ASan/LSan 报告行数）与**复现命令**，供 P4 立项时定量。**红绿**：⟢ 观察项。
- [ ] **P-5.7**（⭐ 活性看门狗 · 不是末尾断言 · **武装条件已定**）：发起端 SHALL **主动检测**「N 拍没收到响应」并**当场 fail-loud**。⚠️ **武装条件**：看门狗**仅在存在未完成 outstanding 期间武装**；outstanding 清空 ⇒ **立即撤防**（否则一笔事务正常完成后「没发出请求」必然误红）。**红绿**：🔴。
- [ ] **P-5.8**（看门狗自身可证伪）：人为让 M **不转发** ⇒ **必须在 N 拍内由看门狗报错**，⛔ 不得表现为「测试跑完、断言才发现空」。⚠️ **有效期**：仅在**一笔事务、单 outstanding** 内成立；引入聚合（多子事务）后「无进展」的定义会变 ⇒ **需重设**。**红绿**：🔴。
- [ ] **P-5.9**（⭐ 终止原因必须是「自证完成」 · **可观测定义已定**）：**自证完成** = 发起端 `numRecv == numSent ∧ outstanding == 0` **成立**；**被掐断** = 到达拍数上限（12 拍）时该条件**仍未**成立。⇒ 用例 SHALL 断言**前者成立且后者未发生**（后者发生时看门狗先触发 ⇒ 归 **P-5.7 / P-5.8**）。
  ⚠️ **若只写「≤N 拍完成」（P-5.1）则两种情形都为绿 = 恒真风险**（gem5 `ref/simple` = `Exiting @ tick 18446744073709551615 because simulate() limit reached`（**被掐断**）vs `ref/test` = `because Ruby Tester completed`（**自证**）⇒ 二者形式上都「跑完了」，含义完全不同）。
  **反向**：把发起端收齐条件改坏 ⇒ 事务永不到达 ⇒ 必须表现为「被强制停」并被本条判红。**红绿**：🔴。

### P6 — 形态覆盖与汇聚（doc17 §6 P6 · 闭合真源 15 §3.2 的 A/B/C 三形态）

- [ ] **P-6.1**（形态 B 拓扑例 · **可复用集合已圈定**）：一个**不含 ChStream 叶子**、自身实现 Packet 端口的 `TlmUnit` 子类，参与**同一 3 单元链**（替换透传端）⇒ 边界语义与形态 A **同样成立**。
  **可复用 AC 集合** = **{P-1.4, P-1.5, P-4.1, P-4.2, P-4.3, P-4.4, V17-4, V17-6}**（**codec 面 + 身份面**）。
  ⛔ **P-5.4 / P-5.4b / P-5.5 不可复用**（形态 B 无壳↔叶跳 ⇒ 无通道事件 ⇒ 无「配对通道」可言）。
  **红绿**：🔴。
- [ ] **P-6.2a**（多入一出汇聚 · **歧义探针 · 恒绿**）：一个壳带 **2 个外部入向端口**共享同一下游 ⇒ 构造**同 handle 从两入向到达** ⇒ 用例 SHALL 断言「**检出歧义**」（抛 **或** 显式登记），⇒ **本用例恒绿**；结论以机器可读行 `POC_VERDICT=multi_inbound_ambiguous` 登记（载体与格式见 **AC-POC-05**）。
  ⚠️ **与 `ADR-X.18` B-5 / E-3 的边界**：X.18 **只承诺单入向转发** ⇒ 本条属**探索性取证**，其**结论为红也是交付物**。**红绿**：🟢 恒绿（结论型）。
- [ ] **P-6.2b**（多入一出汇聚 · **判据退化必红** · 与 P-6.2a 配对）：**删掉**「按 `handle` 反查入向端口」的歧义检测 ⇒ **P-6.2a 必红**（若 P-6.2a 仍绿 ⇒ 判据退化为恒真）。
  ⚠️ **拆成两条的理由**：一个 Catch2 `TEST_CASE` 只有**一个**退出码 ⇒ 「结论为红仍绿」与「判据退化必红」**不可能在同一用例上同时表达** ⇒ 必须拆开（CEP 先例同款做法：结论以 `S1_VERDICT=FAIL` 机器可读形式登记，用例本身仍绿）。**红绿**：🔴。
- [ ] **P-6.3**（形态 C 冒烟 · **与 P-1.0 同 fixture**）：纯壳（无端口无叶子）作为**容器**参与装配时 `tick()` 递归正确 ⇒ 判据见 **P-1.0** 的断言 ②（父单元递归推进 3 个子单元 + 父自身计数 +1）。⛔ **不重复实现**第二个用例。**红绿**：🔴。

### AC-X18 — `ADR-X.18` 自身 `## Verification` 的 V 判据落点

> ⚠️ **义务来源**：`ADR-X.18` Metadata 的「AC 映射」条明文要求「立项后**回填 change AC 编号**」。V-1 / V-2 / V-3 / V-4 / V-8 已分别由 **P-0.4 / P-0.1 / P-0.1+P-0.2 / P-4.3 / P-5.4+P-5.4b** 承载（见映射表）；**V-11~V-17 = 已执行的收口义务**（不属本 change）。**下列 8 条无既有落点 ⇒ 新增。**

- [ ] **AC-X18-V5**（D3 / B-3 · ingress 分配 + 单链路单次分配）：ingress 分配的 handle 与其出向请求 handle **相同**；单链路内 `allocate_handle()` 调用次数 **== 1**（计数点 = `TransactionTracker` 的分配入口，⛔ 不用字面 handle 值）。**反向**：M 侧再分配一次 handle ⇒ 次数 == 2 ⇒ 本条必红。**红绿**：🔴。
- [ ] **AC-X18-V6**（D6 / B-4 · 转发者禁令 + 校验但不修正）：① 转发前后 `TxnBlock` **除 `handle` 外 7 字段逐位相等**；② **合成 fixture**：`completion = REASSEMBLE ∧ sibling_total = 2 ∧ sibling_index ∈ {0,1}` 的合法块 ⇒ 原样透传**不重置为 `NONE`**；③ 构造**非法** `completion`（∉ {0,1,2}）⇒ **抛**（证明「**校验但不修正**」—— ⛔ 不得把非法值就地改合法）。**变异**：把 ② 改成「M 侧把 `completion` 归零」⇒ 本条必红。**红绿**：🔴。
- [ ] **AC-X18-V7**（B-6 · send 失败释放槽 **且** 回声违例保持占用）：① `send` 失败 ⇒ 抛 **且**该通道回 `idle`（P-3.5 的对侧）；② ⚠️ **回声违例 ⇒ 槽 SHALL 保持占用**（**刻意与 ① 不同**：回声违例 = 配对已不可信 ⇒ fail-loud 即**终态**，⛔ 不得自动复位）⇒ 后续事务**必再抛**。**反向**：实现者若「顺手」在回声违例也释放槽 ⇒ ② 必红（后续事务不抛）。**红绿**：🔴。
- [ ] **AC-X18-V8b**（D4 腿选择 · 双通道同时 awaiting 的合法交错）：`RSP awaiting(H1)` + `REQ awaiting(H2)` 时叶回交 `CacheRespBundle(handle=H1)` ⇒ SHALL 解 **RSP** 且**不抛**；回交 `handle=H2` ⇒ 解 **REQ**；回交 **`handle=0`**（叶漏写）⇒ **抛（歧义）**；回交 `handle=H3`（都不匹配）⇒ **抛**。⚠️ 本条专防「按最近 arm 猜腿」的假阳性回潮。**变异**：把腿选择改回 recency ⇒ 第一例必红。**红绿**：🔴。
- [ ] **AC-X18-V9**（D4 / B-2 · 8 步轨迹逐事件验证）：按 **事件×迁移表**（E1~E5）**逐事件**验证 A→M→C→M→A 的 8 步通道状态轨迹（`REQ_A arm → REQ_M arm → REQ_M idle → REQ_C arm → REQ_C idle → RSP_M arm → RSP_M idle → REQ_A idle`），且**终态全 `idle`**；嵌套壳下 handle 仍逐位不变。**红绿**：🔴。
- [ ] **AC-X18-V10**（D4 完备性 · **机制点名**）：以**穷举驱动测试**覆盖 `E1~E5 × {idle,awaiting} × {请求腿,响应腿}` 全组合（**20 例**）；⛔ 不得存在「无处置」组合。⚠️ **E5 在该展开下恒为 no-op**（它是 E4 的出向半，不独立改状态）⇒ 按 **no-op 断言**，⛔ 不得据此判表不完备。⛔ 本条**不是**人工表审。**红绿**：🔴。
- [ ] **AC-X18-V18**（D2 / E-4 · 非事务类型包的消息分类）：`type == PKT_CREDIT_RETURN` 或 `PKT_STREAM_DATA` 的包到达 `decode_external_request` / `decode_external_response` ⇒ SHALL 抛且消息含「**非事务类型包**」，⛔ 不得是「缺失 payload」类误导消息。⚠️ **构造用例**：**不带 payload** 的 credit 包 ⇒ 断言消息分类正确（若报「缺失 payload」= 诊断根因错 = 本条红）。**红绿**：🔴。
- [ ] **AC-X18-V19**（D8 · `send == false` 语义收窄 + 无重试路径）：① `TlmUnit` 出向 `send` 返 false ⇒ 抛 + 释放槽；② 实现 SHALL **不含**任何「false 表示稍后可重试」的路径（⛔ 不得直接复用 `CreditStream::send`（`include/ext/credit_stream.hh:16-23`）的 false 语义）。**变异**：把出向改用信用式流控 ⇒ ① 或 ② 必红。**红绿**：🔴。

### AC-POC — 本 change 自有缺口（metis 1 轮新发现；doc17 §6 无对应编号）

- [ ] **AC-POC-01**（B-7 有牙化 · 池复用包的默认方向）：从 `PacketPool::acquire()` 出来的包**未经显式打标**时 `type == PKT_REQ` ⇒ 该包送进 `decode_external_response` **必抛**（⛔ 不是静默通过）。**理由**：`Packet::reset()` 置 `type = PKT_REQ` 且 `PacketPool` **复用** Packet ⇒ 「未打标包默认长得像请求」这条事实必须有回归门，否则 D3b 一旦漏打标将**静默穿透**。**反向**：删 D2 方向断言 ⇒ 本条必红。**红绿**：🔴。
- [ ] **AC-POC-02**（D8 边界 · **空转拍不得误抛**）：`OutputStreamAdapter::send()` 在 `!stream_valid_`（**该方向本拍无数据**）时返 false（`include/framework/stream_adapter.hh:136-138`）⇒ 壳 SHALL **不得**把它当「不可投递」抛（否则正常空转拍必然误红）。**判据**：跑一拍无数据的叶子 ⇒ 不抛、且 `stream_valid_` 保持 false。**反向**：把 `send` 的 false 一律抛 ⇒ 本条必红。**红绿**：🔴。
- [ ] **AC-POC-03**（转发叶子的**方向选择性适配** · **实施阻断项**）：`PocForwardLeaf` 需**两条 ChStream 链路**（上游对：收 `req_in` / 发 `resp_out`；下游对：发 `req_out` / 收 `resp_in`）⇒ 判据 SHALL 断言 ① `resp_in` 收到的包 `type == PKT_RESP` 且**落到 `resp_in()`**、`req_in` 收到的 `type == PKT_REQ` 且**落到 `req_in()`**（分派正确）；② **每个方向每拍只 flush 一次**（⛔ `StreamAdapter::tick()` 的 `resp_out_port_ ? resp_out_port_ : req_out_port_` 回落**不得**把响应发到错误的下游口 —— 实测 `include/framework/stream_adapter.hh:225`）。**变体形态**：PoC 侧提供**方向选择性**的 adapter（`StreamAdapter` 的 PoC 本地子类覆写 `tick()` / `process_request_input`）⇒ ⛔ **不改核心 `StreamAdapter`**（那会波及全部 ChStream 模块）。**红绿**：🔴。
- [ ] **AC-POC-04**（端口**具名** · `SimplePort` 无 name 字段）：`SimplePort` **无 name 成员**（`include/core/simple_port.hh:13-43`）⇒ PoC 侧 SHALL 为每个端口提供**具名标识串**（如 `M.req_out`），且**二次绑定 / 未绑定**两类错误的消息 SHALL 含该串 + 单元名。**红绿**：🔴。
- [ ] **AC-POC-05**（结论**登记载体与格式**）：「判定结论为红」的结论 SHALL 登记到**固定路径**的结论文件，格式 `[x][VERDICT] <case> = <PASS|FAIL> UNTIL=<token>`（抄 `test/test_cep_poc_spike_verification.cc:14-16` 的 `[x][VERDICT]` 行先例）；对账用例 SHALL 读该文件并断言「**结论已被登记**」。⚠️ 缺载体 ⇒ 「登记」二字不可机判 ⇒ 归档时无法验证。**红绿**：🔴。
- [ ] **AC-POC-06**（变异 fixture **常驻可执行**）：每条 ⭐ AC SHALL 有 **≥1 条可执行的变异 fixture**（以编译期开关或参数化注入实现，⛔ **不得依赖「人工改一行代码再跑」**）；`tasks.md` SHALL 逐条登记该 fixture 的**启用方式**；**变异未接线 = 判据退化 ⇒ 红**。**红绿**：🔴。
- [ ] **AC-POC-07**（`[tlm_unit]` **零回归** · 独立判据）：`./build/bin/cpptlm_tests "[tlm_unit]" -r compact` **退出码 == 0**（⛔ **不固化计数**）。⚠️ **零 diff ≠ 零回归** —— `encode_external_response` 现在会写 `type = PKT_RESP`，而 P1 的 `test_tlm_unit_kernel.cc` 里有**手工打标**（`ADR-X.18` F-13）⇒ 可能出现**双打标**或**类型断言冲突** ⇒ 必须有一条**独立**的零回归判据。**红绿**：🔴。
- [ ] **AC-POC-08**（ctest 命中数 N 的**真源**）：`ctest -R tlm_unit_poc` 的期望命中数 **N** SHALL 由 `tasks.md` 的**用例清单**（逐 `TEST_CASE` 枚举）给出 ⇒ 对账用例 SHALL 从**该清单**读期望值，⛔ **不得**从 `ctest -N` 的实测值反推（否则「先跑再数」= 循环论证）。**红绿**：🔴。

### V17 — 结构性判据（doc17 §10 · 落点 / 命名 / 退役 / 红绿分离）

- [ ] **V17-1**（落点隔离）：`src/poc/` + `include/poc/` 独立 target `cpptlm_poc`；`cpptlm_core` 与 `cpptlm_emulator` **零 PoC 符号**（`nm` 双向取证 + `--list-types` 与基线**逐行一致**）。**红绿**：🔴。
- [ ] **V17-2**（不注册 + 真接线）：PoC **不**新增 `ModuleFactory` 注册类型（`--list-types` 条数 == 基线）；拓扑靠**手工接线**，但用的是**真实** `PortPair`/`MasterPort`/`SlavePort`/`StreamAdapter`（测试文件里 ⛔ 无 `leaf_->process()` 式直连）。**红绿**：🔴。
- [ ] **V17-3**（读写闭环 + backing 判别力）：3 单元拓扑的**读**与**写**两条事务各自闭环，发起端 `numRecv == numSent`（各 == 1），且 **backing 已注入**（P-1.2 的反向：不注入 backing 时判据**必须**红）。**红绿**：🔴。
- [ ] **V17-4**（真实路径）：`TxnBlock` 8 字段在 A/M/C 三点逐字段相等，且**经真实 `serialize_bundle`/`deserialize_bundle` 路径**（非手抄）。**红绿**：🔴。
- [ ] **V17-5**（否定面被证实）：跨 ChStream 跳后 `get_txn_block()` 返回全 0 被**显式断言**（载体职责的证据，不是推论）。**红绿**：🔴。
- [ ] **V17-6**（方向违例 + clone 继承）：方向违例（`PKT_REQ` 送进响应解码）⇒ `TlmUnitBoundaryError`；**且** `clone_for_split()` 复制 `type` 后该结论**仍成立**。**红绿**：🔴。
- [ ] **V17-7**（错误路径不卡死不泄漏）：`send` 失败路径后 **outstanding 槽已释放** + `PacketPool::current_usage()` 归零。**红绿**：🔴。
- [ ] **V17-8**（通道判别力）：同一**配对通道**第二笔 ⇒ fail-loud；两通道各一笔 ⇒ 不抛；且**空通道到达 / 时序倒置**各自**独立可红**。**红绿**：🔴。
- [ ] **V17-9**（ctest 命中数 · **N 的真源**）：全部 PoC 场景注册 ctest，且 `ctest -R tlm_unit_poc` **恰好命中声明数 N**（N 的真源见 **AC-POC-08**）；对账用例**不**用该前缀命名（CEP 先例的自伤防线）。**红绿**：🔴。
- [ ] **V17-10**（红绿分离 + **登记载体**）：判定结论为红时 ctest **仍绿**且结论**被登记**（载体与格式见 **AC-POC-05**）；**仅**判据退化时红。**红绿**：🔴。
- [ ] **V17-11**（零删除 + 分层对账）：**0 个既有测试文件被删除**；ctest 条目获得 `family:*` LABEL；`[legacy-path]` 用例数 == `test/LEGACY-PATH-MIGRATION.md` 行数（对账闸注册进 ctest）。**红绿**：🔴。
- [ ] **V17-12**（冻结面零 diff）：4 个冻结头零 diff；`TxnBlock` 字段集零 diff；`ADR-X.20` 正文零改动（只允许追加 Status Update）。⚠️ 完整路径清单（8 项）见 **P-0.4**。**红绿**：🔴。
- [ ] **V17-13**（gate 已解除）：`ADR-X.18` 已转 **Proposed**（2026-12-04）⇒ P0 节 gate 解除。⚠️ 「已决」≠「已实施」：X.18 的实施判据仍全部未勾 ⇒ **本 change 就是它的实施**。**红绿**：🔴。
- [ ] **V17-14**（措辞逐条替换）：doc17 全部「未实施」措辞在实施后被**逐条**替换（⛔ 不得整体改「已实施」）。⚠️ **执行者 = architect 或经授权的 builder**（doc17 属真源 1）。**红绿**：🔴。
- [ ] **V17-15**（发起端双机制）：发起端 SHALL 具备 ① **活性看门狗**（N 拍无进展**当场**报错）与 ② **`referenceData` 写后读回对拍**；二者**各配一条反向 fixture**（人为卡死 ⇒ 看门狗红；只读 backing ⇒ 对拍红）。**红绿**：🔴。
- [ ] **V17-16**（`cmd` 保全已落地）：出向响应保留 `Packet::cmd`（P-0.5 的 codec 改动已落地）；否则 V17-3 的读写判据按 `CMD_INVALID` 判定，等于没判读写。**红绿**：🔴。
- [ ] **V17-17**（外部证据纪律）：本文引用的**外部 `file:line` 全部复核到**；`design.md` SHALL 写入「**复核不到 ⇒ 该判据视为未取证、不得据以放行**」。**红绿**：🔴。
- [ ] **V17-18**（可丢弃性成立）：删除 `include/poc/` + `src/poc/` + 2 个 `test/test_tlm_unit_poc_*.cc` + 回退 2 处 CMake 改动后，`cpptlm_core` 与 `cpptlm_emulator` 的符号表、`--list-types` 输出、4 个冻结头**全部零变化**。**红绿**：🔴。
- [ ] **V17-19**（判据收敛 · **双真源防线**）：doc17 §6 的 P 系列条目 SHALL **收敛为指针**（组名 + 计数 + 指向本 change 的 `tasks.md`），⛔ 不得出现「本文与 design.md 各写一份判据、各自演化」的**双真源**。⚠️ **执行者 = architect 或经授权的 builder**。**红绿**：🔴。
- [ ] **V17-20**（三形态齐备）：PoC 集合 SHALL 含 ① **形态 B 拓扑例（P-6.1）**、② **形态 C / 裸对象冒烟例（P-1.0 + P-6.3）**、③ **多入一出汇聚（P-6.2a + P-6.2b）** ⇒ 真源 15 §3.2 的 A/B/C 三形态在**拓扑级**各有 ≥1 例。**红绿**：🔴。
- [ ] **V17-21**（强度档 + 终止原因）：每条 PoC 判据 SHALL 标注**强度档**（`smoke` / `exact` / `fail-loud`）且 SHALL 含**终止原因断言**（P-5.9）⇒ 「跑完不崩」不得冒充「事务闭环」。**红绿**：🔴。
- [ ] **V17-22**（P-4.5 + gem5 分歧登记）：二次 `PortPair` 绑定 ⇒ fail-loud（**本 change = PoC 本地守卫**，见 P-4.5），且实施说明里 SHALL 写明**与 gem5 的有意分歧**。**红绿**：🔴。

### AC ↔ 判据来源映射（回溯表）

| AC 组 | doc17 §6 | `ADR-X.18` | `ADR-X.20` / `ADR-X.21` | 备注 |
|---|---|---|---|---|
| P-0.1 | P0.1（新增出向请求路径 + 发请求/发响应不混淆） | **D3** + **D3b** | X.18 V-2 / V-3 | 签名判据 = `static_assert`（⛔ 不用 `encode_external_packet` 的恒绿 grep） |
| P-0.2 | P0.2（方向校验） | **D2** + D2 末段（四值分派） | X.18 V-3 / V-4 / **V-18** | 与 P-0.1 的 D3b **同批** |
| P-0.3 | P0.3（分槽 + 状态机） | **D4** | X.18 V-25（已按 D5 收敛） | **结构性**判据 |
| P-0.4 | P0.4（零 diff 守卫） | — | X.18 V-1 · X.20 V-15 / V-16 | **8 项路径** + **钉死基线** |
| P-0.5 | P0.5（`cmd` 保全） | D1（范围句 · **明文不裁**） | — | 含 `cmd` **来源契约** |
| P-1.0 | P0b | — | 真源 15 §3.2 C | 与 P-6.3 **同 fixture** |
| P-1.1~P-1.10 | P1（10 条） | D4（8 步轨迹）/ D6 | I2 / I3 / I5 · X.20 V-5 / V-17⑤ / V-8 | P-1.10 的机制 = `Unknown`（⛔ 不是 `Late`） |
| P-2.1~P-2.4 | P2（4 条） | — | X.21 D5 / D6 · X.20 V-20 | P-2.4 的抛点 = **回声比对点** |
| P-3.1~P-3.7 | P3（7 条） | B-6 | X.21 D5 / D6 / V-7 · X.20 V-18 | P-3.7 有具体值（== 1）+ 变异 |
| P-4.1~P-4.5 | P4（5 条） | D2 / D8 | X.15 决策 2b · X.20 V-3d / V-20 | P-4.5 = **PoC 本地守卫**（显式二选一） |
| P-5.1~P-5.9 | P5（10 条） | D4 / D5 | X.20 V-25 | P-5.6 = **观察项**（已定量 8 拍 ⇒ 8 个） |
| P-6.1~P-6.3 | P6（3 条 → **拆为 P-6.2a / P-6.2b**） | B-5 / E-3 | 真源 15 §3.2 | P-6.2a 恒绿 / P-6.2b 必红 |
| **AC-X18-V5~V10 / V18 / V19** | — | **V-5 / V-6 / V-7 / V-8b / V-9 / V-10 / V-18 / V-19** | — | ⛔ 原先**无落点** ⇒ metis 1 轮新增 |
| **AC-POC-01~08** | — | — | — | ⛔ metis 1 轮新发现的本 change 自有缺口 |
| V17-1~V17-22 | doc17 §10（22 条） | V-11~V-19（收口已执行） | X.20 V-1~V-26 · X.21 V-1~V-8 | V17-9 的 N 真源 = **AC-POC-08**；V17-10 的载体 = **AC-POC-05** |

## Capabilities

- MUST：事务身份**只有一套** —— 唯一真源 = 全局 `TransactionTracker`，唯一线上投影 = POD `TxnBlock`（8 字段）；⛔ 本 change **不改** `TxnBlock` 字段集。
- MUST：方向由**既有 `Packet::type`** 承载（`PKT_REQ` / `PKT_RESP`），⛔ **不给 `TxnBlock` 加字段**（`ADR-X.18` D1）。
- MUST：入向边界**双向**校验方向；`PKT_CREDIT_RETURN` / `PKT_STREAM_DATA` 到达边界 ⇒ 报「**非事务类型包**」，⛔ **不得**报成「缺失 payload」类误导消息（校验顺序 = payload 存在性 → 方向类别 → 身份）。
- MUST：出向响应 SHALL 打标 `PKT_RESP` **且保留 `Packet::cmd`** ⇒ **D2 与 D3b 必须同批实施**（⛔ 不得先上 D2 再补 D3b）。
- MUST：`ShellOutstanding` 按**配对通道**（REQ / RSP）分槽，每槽带 `idle` / `awaiting(H)` 状态机；**回声比对全数保留**；腿选择 SHALL 为**回声驱动**（⛔ 禁 recency / 最近 arm 猜测）；**歧义必抛**。
- MUST：转发者 SHALL 原样透传身份 —— ⛔ 不得改写 `TxnBlock` 除 `handle` 外的 7 字段；SHALL 仍调 `validate_block`（**校验但不修正**）；⛔ 不得为转发请求另分新 handle。
- MUST：`send == false` ⇒ `TlmUnitBoundaryError` **且释放通道槽**（⛔ 不得静默丢、⛔ 不重试）。
- MUST：**0 个既有测试文件被删除**；退役 = **分层 + 打标 + 入库清单 + 对账闸**。
- MUST：**红绿分离** —— 判定结论为红 ⇒ ctest **仍绿**且结论登记为交付物；仅判据退化 ⇒ 红。
- MUST NOT：修改 `ADR-DGPU-08` §2.4 的 4 个冻结头；⛔ 不得让 PoC 源文件进 `CORE_SOURCES`（否则经 `cpptlm_core` 进入交付的 SHARED ABI 库）。
- MUST NOT：PoC 类注册进 `ModuleFactory`（`--list-types` 基线必须逐行一致）。
- MUST NOT：实现 `TlmUnitPacketPort` / 改 `ModuleFactory` 装配 / 落 `classify_endpoint` 守卫（属 `ADR-X.21` **D2**，独立 change）。
- MUST NOT：引入 `SenderState` 等价物（第二套关联机制）；引入单元**自发**事务（`ADR-X.18` D7 / E-2）。
- MUST NOT：断言**精确周期数**（时间层属真源 15 §6 **P4**）；⛔ 不得把「≤N 拍完成」当作「自证完成」。
- MUST NOT：动 `EventQueue` 排序语义 / 泄漏行为（属 P4）；P-5.6 只观察不修。
- MUST NOT：顺手改 `TrafficGenTLM` / `MemoryTLM` 的事务 id 写法（PoC 让 TrafficGen 继续写**私有小 handle**，**由壳覆写** —— 这正是 I3 的最佳演示）。

---

## Impact

- **代码**：`include/core/tlm_unit_codec.hh`（**改**：D2/D3/D3b/D4/D8 + `cmd` 保全）；`include/poc/` **新增 8 头**（`poc_unit` / `poc_traffic_gen_leaf` / `poc_forward_leaf` / `poc_forward_adapter` / `poc_memory_leaf` / `poc_bare_unit` / `poc_packet_unit` / `poc_topology`；`poc_forward_adapter` = **方向选择性**的 `StreamAdapter` PoC 本地子类，见 **AC-POC-03**）；`src/poc/` **新增**（`CMakeLists.txt` + 实现源）；`test/` **新增 2 文件**。
- **构建**：`src/poc/CMakeLists.txt` **新增**独立 target `cpptlm_poc`；`test/CMakeLists.txt` **改**（ctest 注册 + LABELS）；`src/CMakeLists.txt` 的 `CORE_SOURCES` **零 diff**；根 `CMakeLists.txt` **零 diff**。
- **ABI**：`cpptlm_emulator.h` 与 4 个冻结头**零 diff** ⇒ 无 ABI 影响。`cpptlm_core` 的符号表零变化（PoC 在独立 target）。
- **契约边界**：`tlm-unit-kernel` capability 的**边界 fail-loud** requirement 发生**行为变更** ⇒ 归档时须写 **MODIFIED delta**（⛔ 不得让 spec 退化成「声称可自动化却无自动化」）。
- **性能**：PoC 只在**测试进程内**跑（3 单元 + ≤N 拍）⇒ 对生产零影响。⚠️ doc17 §7.4 已登记「Catch2 全量 2580 cases / 886,441 断言仅 72 s ⇒ **测试执行本身不是瓶颈**」⇒ 本 change **不**声称缩短回归时长。
- **文档**：doc17 §6 的 P 系列按 **V17-19** 收敛为**指针**（⚠️ 真源 1 域，**architect 或经授权的 builder** 执行）；真源 15 §7 **P1.5 行**的状态标记更新；`AGENTS.md` 的 `WHERE TO LOOK` 需登记 `include/poc/` + `src/poc/`（⚠️ `AGENTS.md` **不在 architect 写集内**，需 builder 或用户授权补）。
- **风险**：**中**。主要风险三类：① **D2 / D3b 不同批** ⇒ 快乐路径全红、被误读为「PoC 发现拓扑不通」（缓解：T0/T1 同批 + P-0.3 的变异）；② **回声驱动选腿实现错** ⇒ 合法交错假阳性抛（缓解：P-5.4 / P-5.4b + X.18 V-8b 的四例）；③ **裁决 4 分槽让 V-25 退化为恒真** ⇒ 回炉重裁（X.18 R1）。
- **已知既有形态（⛔ 不在 PoC 修）**：ASan 下 `PacketPool` freelist 不排空 ⇒ LSan 有**既有**泄漏、`build-on` / Debug+ASan 作业现状**不可能全绿** ⇒ 另立 improvement（见归档验收报告 §七-9）。

---

## metis 结论

> metis 1 轮（2026-12-04）· 6 节输出 · **33 条建议（P0×10 / P1×12 / P2×11）逐条处置如下**。
> ⚠️ metis 输出是**材料**、不是判定行；「有没有审过」的唯一凭据 = **本段已落盘**。
> ⚠️ **metis 的 12 条「未能复核到的事实」已登记在 §末**，其结论一律按「未取证」处理（per V17-17）。

### P0（10 条 · 实施期必卡或判据恒绿）

| # | metis 建议 | 处置 |
|:--:|---|---|
| **P0-1** | **P-0.3 编号错位**：doc17 的 P-0.3 = 「`ShellOutstanding` 按配对通道分槽 + 每通道状态机」，而本稿的 P-0.3 = 「D3b 出向响应打标」⇒ 「编号 = doc17 的 P 编号（1:1）」的承诺在最关键的一格断裂；且 **D4（分槽）缺结构性判据** | ✅ **已改**：**恢复 doc17 原义** —— **P-0.3 = 双槽 + 每通道状态机（结构性判据）**；「D3b 出向响应打标」**并入 P-0.1**（doc17 P-0.1 原文含「「外部 → 壳收响应」与「壳 → 外部发响应」**不混淆**」⇒ 打标本就在其语义内）；映射表首行同步修正 |
| **P0-2** | **P-0.1 的 grep 恒绿**：`grep -rn "encode_external_packet"` 命中该名字**从未存在**（实测 `include/ src/ test/` 命中数 **0**）⇒ 恒无命中 = 无判别力 | ✅ **已改**：改为**可执行的签名断言** —— `static_assert(std::is_same_v<decltype(&tlm_unit::encode_external_request), void(*)(Packet&, const TxnBlock&)>)` + `grep -rn "encode_external_request(.*bool" 无命中` + `grep -c "encode_external_request" include/core/tlm_unit_codec.hh` == 2；原 grep **降级为「仅作反向提示，不是判据」**并显式标注 |
| **P0-3** | **P-0.4 的 `merge-base` 缺省必假红**：`ADR-X.20` 2026-12-03 SU 已点名否决（change 合入主干后必假红）⇒ 改为**钉死基线** | ✅ **已改**：照 `test/test_cep_module_factory_seam.cc:45` 的 `constexpr const char* kCepBaselineCommit = "…"` 范式**钉死基线**；`TLM_UNIT_POC_BASELINE_COMMIT` **仅作调试覆盖**；⛔ 显式禁用 `git merge-base` 与 `git diff HEAD` |
| **P0-4** | **P-6.2 两义不可执行**：一个 Catch2 `TEST_CASE` 只有一个退出码 ⇒ 「结论红仍绿」与「退化必红」不可能同体 | ✅ **已改**：**拆成 P-6.2a**（歧义探针 · **恒绿** · 结论以 `POC_VERDICT=multi_inbound_ambiguous` 机器可读行登记）+ **P-6.2b**（删歧义检测 ⇒ **P-6.2a 必红**）；拆开理由写进判据正文（CEP 先例同款做法） |
| **P0-5** | **`PocForwardLeaf` 四件套 + 单端口 `StreamAdapter` 不自洽**（`resp_in` 永远不会被消费） | ✅ **已改并升级为实施阻断项**：实测 `StreamAdapter` 持有 4 个端口指针（`req_out_port_` / `resp_in_port_` / `resp_out_port_` / `req_in_port_`，`include/framework/stream_adapter.hh:198-201`），但 `tick()` **无条件** flush `module_->req_out()` 与 `module_->resp_out()`，且 `resp_out_port_ ? resp_out_port_ : req_out_port_`（`:225`）的**回落会把响应发到错误的下游口** ⇒ **两链路的转发叶子必须用方向选择性的 adapter** ⇒ 新增 **AC-POC-03**（分派正确 + 每方向每拍只 flush 一次 + PoC 本地子类方案，⛔ 不改核心 `StreamAdapter`） |
| **P0-6** | **P-0.5 / P-1.8 的 `cmd` 来源未定**（`CacheRespBundle` **无 `is_write`** ⇒ 响应方向拿不到读写语义） | ✅ **已改**：P-0.5 增写**来源契约** —— 壳 SHALL 在**入向请求**时记住其 `cmd`（随 `TxnBlock` 进 outstanding），出向响应时**还原**；并注明实测依据（`is_write` 只存在于 `CacheReqBundle`，`include/bundles/cache_bundles_tlm.hh:50`；`CacheRespBundle`（`:78`）无该字段） |
| **P0-7** | **判据口径②「已逐条给出」是过度承诺**（30+ 条无变异/反向字段） | ✅ **已改**：口径② 改为「⭐ 条目 + P1/P2 组**已逐条给出**；其余条目的变异与反向断言在 `design.md` §4 落位表补齐，`tasks.md` T5.3 **逐条核对，缺一条判红**（**AC-POC-06**）」⇒ **不再声称已全部给出** |
| **P0-8** | **X.18 的 V-18（四值分派消息分类）无 AC** | ✅ **已改**：并入 **P-0.2**（判据含「不带 payload 的 credit 包 ⇒ 消息分类正确」）+ 新增 **AC-X18-V18** 作独立落点 |
| **P0-9** | **X.18 的 V-5 / V-6 / V-8b / V-9 / V-10 无 AC 落点** | ✅ **已改**：新增 **AC-X18-V5 / V6 / V8b / V9 / V10**（+ **V7 / V18 / V19** 共 8 条），逐条给出判据与变异；并新增映射段「AC-X18 — `ADR-X.18` 自身 V 判据落点」 |
| **P0-10** | **P-4.1 / P-4.5 在现行接线下不可达**（`addInternalInstance` 不设 parent；`SimplePort` 无 name 字段） | ✅ **已改**：P-1.0 增写**接线纪律**（SHALL 用 `add_child()` 建立 parent 链 —— 实测 `include/core/sim_object.hh:199-202` 会 `set_parent`，而 `include/core/sim_module.hh:237-243` 的 `addInternalInstance` **不**设）；新增 **AC-POC-04**（PoC 侧为每个端口提供**具名标识串**，如 `M.req_out`） |

### P1（12 条 · 影响判别力 / 归档质量）

| # | metis 建议 | 处置 |
|:--:|---|---|
| **P1-11** | **P-1.10 机制归属错**：`classify_handle` 三态 = `InLedger`/`Late`/`Unknown`；「合法迟到」= `Late` ⇒ 不抛 ⇒ 与 P-4.2 互斥 | ✅ **已改**：P-1.10 的机制改为 **`Unknown`**（`handle >= next_issued()`）；反向 fixture 改为「C 回一个**本端从未发出**的 handle」；「回两次」**移出**本条（落 `Late` ⇒ codec 层不抛）⇒ 归 **AC-X18-V8**（通道状态机层） |
| **P1-12** | **P-2.4 的抛点错**（I3 = 壳强制覆写、叶子写错**无害**；只有回声比对阶段才抛） | ✅ **已改**：反向 fixture 改为「叶子把响应 `txn_handle` 写成**不同于 outstanding 的非 0 值** ⇒ 壳在**回声比对点**抛（含 expected/actual）」；并补「叶子写 0（漏写）⇒ 覆写后**不抛**」的正向配套 |
| **P1-13** | **P-1.7 的辅变异可能无效**（改注册表分配顺序**单独**做可能不改变已分配的值） | ✅ **已改**：明定 **主变异 = M 侧硬编码 `type_id`**（判别力来源），**辅变异 = 改注册表分配顺序**（并注明其单独做可能无效） |
| **P1-14** | **P-5.7 与 P-1.1 冲突**（一笔事务完成后「没发出请求」必然成立 ⇒ 误红） | ✅ **已改**：P-5.7 增写**武装条件** —— 看门狗**仅在存在未完成 outstanding 期间武装**，outstanding 清空 ⇒ **立即撤防** |
| **P1-15** | **P-5.9 的「exit cause」在 Catch2 内无对应物** | ✅ **已改**：给出**可观测定义** —— **自证完成** = `numRecv == numSent ∧ outstanding == 0` 成立；**被掐断** = 到达拍数上限（12 拍）时该条件仍未成立；并注明后者发生时看门狗先触发 ⇒ 归 P-5.7 / P-5.8 |
| **P1-16** | **P-2.2 / P-2.4 的观测点未定**（可能读到已 release 的野指针 / 缓存 `Packet*` 跨拍） | ✅ **已改**：P-2.2 增写**观测点** = 对端 `process_request_input` **内部**、**release 之前**（`include/core/chstream_port.hh:72`），⛔ 不得缓存 `Packet*` 跨拍；并把「extension 必丢」的机制改述为「**新包无 extension**」（结构事实）而非「reset 清空」 |
| **P1-17** | **P-0.4 的零 diff 路径清单漏 2 项** | ✅ **已改**：扩为 **8 项**（4 冻结头 + `txn_block.hh` + `cache_bundles_tlm.hh` + `txn_block_ext.hh` + `transaction_tracker.hh`）+ **PoC 源不进 `CORE_SOURCES`** 的机械判据（`grep -rn "poc/" src/CMakeLists.txt` 无命中 —— 比 `nm` 更直接） |
| **P1-18** | **缺「`[tlm_unit]` 零回归」的独立 AC**（零 diff ≠ 零回归；`encode_external_response` 现在会写 `type = PKT_RESP` ⇒ P1 的 8 处手工打标可能双打标） | ✅ **已改**：新增 **AC-POC-07**（`[tlm_unit]` 退出码 == 0，⛔ 不固化计数） |
| **P1-19** | **V17-9 的 N 无真源**（「先跑再数」= 循环论证） | ✅ **已改**：新增 **AC-POC-08**（N 的真源 = `tasks.md` 的用例清单；⛔ 不得从 `ctest -N` 实测值反推），V17-9 指向它 |
| **P1-20** | **V17-10 未指定结论登记载体与格式** | ✅ **已改**：新增 **AC-POC-05**（固定路径结论文件 + 格式 `[x][VERDICT] <case> = <PASS\|FAIL> UNTIL=<token>`，抄 `test/test_cep_poc_spike_verification.cc:14-16`），V17-10 指向它 |
| **P1-21** | **缺「变异 fixture 常驻可执行」判据**（不得「人工改一行再跑」） | ✅ **已改**：新增 **AC-POC-06**（变异 fixture 常驻 + `tasks.md` 逐条登记启用方式 + 未接线 = 退化 ⇒ 红）。⚠️ **不新增 `V17-23`** —— `V17-n` 是 doc17 §10 的编号空间，⛔ 本 change 不自造 doc17 编号 |
| **P1-22** | **反向断言「有效期」大量写「永久」（敷衍）** | ✅ **部分已改**：P-5.5（单入向）/ P-5.8（单笔 + 单 outstanding）/ P-6.2a-b（探索性）已写明；口径④ 增写「「永久」仅用于**不依赖单 outstanding / deep copy 语义 / 形态假设**的条目」⇒ 剩余条目的有效期在 `design.md` §4 落位表**逐条填**（T5.3 核对） |

### P2（11 条 · 表述精度 / 一致性）

| # | metis 建议 | 处置 |
|:--:|---|---|
| **P2-23** | P-1.0 / P-6.3「同一例」含义不定 | ✅ **已改**：明确为「**同一 fixture、两组断言**」（3 个裸单元挂 1 个裸壳父单元下；① 子单元计数 ② 父单元递归 + 父自身计数） |
| **P2-24** | P-1.4 的「4 次 Bundle 转换」写死数字 ⇒ 形态 B（0 次）假红 | ✅ **已改**：改为「跨 A/M/C 三点逐位不变」，跳数**按形态表述**（形态 A = 2+2 跳 + 4 次转换；形态 B = 0 次转换） |
| **P2-25** | P-3.4 / P-5.2 / P-5.3 / P-3.7 / P-5.1 / P-1.0 的「不可断言」措辞 | ✅ **已改**：P-3.4 ⇒「ASan 无 `heap-use-after-free` 报告」；P-5.2 ⇒「各单元 `onTickCalls()` 每拍 +1」；P-5.3 ⇒「M 的 `req_out` 按 `handle` 计的写次数 == 1」；P-3.7 ⇒「在途数 == **1**」+ 变异；P-5.1 ⇒「≤ **12** 拍」；P-1.0 ⇒「跑 **8** 拍 ⇒ 各 == 8」 |
| **P2-26** | P-4.4 与 P-2.3 判据重叠（同一 `check_send_result` 机制） | ✅ **已改**：**构造互斥化** —— P-2.3 只取「payload 长度不足」，P-4.4 只取「端口未 `PortPair` 绑定」（实测 `include/core/simple_port.hh:57-63` 返 false 不崩） |
| **P2-27** | 缺「回声违例后槽**保持占用**」判据（实现者顺手释放 ⇒ P-3.5 不红） | ✅ **已改**：新增 **AC-X18-V7** 的第 ② 半（回声违例 ⇒ 槽保持占用 ⇒ 后续事务**必再抛**） |
| **P2-28** | 缺「池复用包默认 `type == PKT_REQ` ⇒ 响应解码必抛」（B-7 无判据） | ✅ **已改**：新增 **AC-POC-01** |
| **P2-29** | 缺「`send` 在 `!valid`（空转）时返 false ⇒ 壳**不得**抛」（D8 收窄的边界） | ✅ **已改**：新增 **AC-POC-02**（实测 `include/framework/stream_adapter.hh:136-138`） |
| **P2-30** | P-6.1 未圈定可复用集合（实施者会误搬 P-5.4） | ✅ **已改**：明定可复用集合 = {P-1.4, P-1.5, P-4.1, P-4.2, P-4.3, P-4.4, V17-4, V17-6}；⛔ **P-5.4 / P-5.4b / P-5.5 不可复用**（形态 B 无壳↔叶跳 ⇒ 无通道事件） |
| **P2-31** | P-5.6 的「取证」未定量 | ✅ **已改**：定量为「跑 **8 拍** ⇒ 记录 `TickEvent` 泄漏**实测计数**与复现命令」 |
| **P2-32** | Impact 写「6 头」但列了 7 个 | ✅ **已改**：改为「**8 头**」（metis 处置后又增 `poc_forward_adapter`，见 **AC-POC-03**；improvement + proposal 两处） |
| **P2-33** | improvement 的结构性判据段漏了 **V17-19** | ✅ **已改**：补入（与 proposal 对齐） |

### metis 的「未能复核到的事实」登记（按 V17-17「复核不到 ⇒ 未取证」处理）

| # | 事项 | 处置 |
|:--:|---|---|
| **U-1** | `docs/architecture/17-*.md` §12 的 **V17-19** 逐字全文 | ⚠️ 未逐字复核 ⇒ 本 change 引用的 V17-19 表述以 **doc17 §10/§12 的既有措辞**为准，实施期若发现措辞漂移 ⇒ 以 doc17 为准（**不得**由本 change 改写 doc17） |
| **U-2** | `ADR-X.20` 的 **V-2 / V-17⑤** 原文全句 | ⚠️ 未逐字复核 ⇒ 映射表按**组级**引用，⛔ 本 change **不据其措辞**立判据 |
| **U-3** | gem5 侧全部 `file:line`（`memtest.cc:145-147` / `simple_memobj.cc:69` / `port.test.cc:107-127` / `ref/simple` / `ref/test`） | ⚠️ 本机**无 gem5 克隆**，**未复核** ⇒ 这些引用**仅作设计依据**，⛔ **不得**作为 PoC AC 的取证来源；P-5.9 的判据形态（自证 vs 被掐断）**已在仓内给出可观测定义** ⇒ 不依赖外部行号 |
| **U-4** | `include/tlm/tlm_stub.hh` 的 `tlm_generic_payload::reset()` 是否清空 extension | ⚠️ 倾向清空但未逐行读完 ⇒ P-2.2 的机制结论改述为「**新包无 extension**」（结构事实，不依赖 reset 语义） |
| **U-5** | `test/CMakeLists.txt` 的 `add_test` 现存条数 | ⚠️ 未复核当前值 ⇒ ⛔ 本 change **不固化**该计数（口径⑤） |

### 处置后的 AC 集合（**三套编号，各有唯一角色**）

| 编号空间 | 条数 | 来源 | 说明 |
|---|---:|---|---|
| `P-x.y` | **46** | doc17 §6（**1:1 保留原编号**；`P-6.2` 拆为 `P-6.2a` / `P-6.2b` ⇒ 净 +1） | 判据**文本**真源 |
| `AC-X18-V<n>` | **8** | `ADR-X.18` 的 V-5 / V-6 / V-7 / V-8b / V-9 / V-10 / V-18 / V-19 | X.18 Metadata「立项后回填 change AC 编号」义务的落点 |
| `AC-POC-<nn>` | **8** | 本 change 自有缺口（metis 1 轮新发现） | doc17 §6 无对应编号 ⇒ **不自造 doc17 编号** |
| `V17-<n>` | **22** | doc17 §10 | 结构性判据 |
| **合计** | **84** | | 实施期以 `proposal.md` 的 `## Acceptance` 为准 |

⇒ ⚠️ **本轮 metis 1 轮已用尽**（该 improvement 总计 1 轮预算）；实施期若发现新缺口 ⇒ 走 `plan_drift` 反馈回 planner，⛔ 不得在实施期自行扩写判据。
