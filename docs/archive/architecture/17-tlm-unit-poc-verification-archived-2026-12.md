# CppTLM TlmUnit PoC 验证方案

> **⚠️ [已归档 2026-12-24]**
>
> **原路径 → 新路径**: `docs/architecture/17-tlm-unit-poc-verification.md` → `docs/archive/architecture/17-tlm-unit-poc-verification-archived-2026-12.md`（`git mv` 保留 git 历史，`git log --follow` 可追溯）。
>
> **归档原因**: TlmUnit PoC 验证方案（§6 P 判据的作者源）—— PoC 代码面（`include/poc/` + `src/poc/` + `test/test_tlm_unit_poc_*.cc` + `cpptlm_poc` target）与 spec `tlm-unit-poc-verification` 已随 change `cpptlm-tlm-unit-retire-poc` 退役（commit `69ac52f1`）；仍具判别力的判据已迁至标准 TlmUnit 测试（`test/test_tlm_unit_kernel.cc` / `test/test_tlm_unit_typical_modules.cc`）；本文 §5 裁决 3/4 已升格 `ADR-X.18`（Accepted，Verification 20/20 已勾）⇒ 不再属「活跃契约载体」，按 `docs/archive/README.md` 归档判据 ①（结论已固化到别处）+ ③（被取代的设计稿）移出真源 1。
>
> **判据去向（⛔ 非全部迁移）**: §6 的 P 判据（审计口径 **47** 条 —— 2026-12-09 收录 `P-6.2a`/`P-6.2b` 后；此前 45）按退役 `openspec/changes/archive/2026-12-24-cpptlm-tlm-unit-retire-poc/design.md` §3 **分别**处置为 `migrated` / `covered` / `drop` / `superseded` 四类 ⇒ **⛔ 非全部迁移**。
>
> **不损失判据价值**: 本文是 `ADR-X.18`（Accepted）声明的**载体文档** —— 其 §6 P0 节是 `ADR-X.18` 的实施判据；本文裁决 4 的「可证伪性来自通道+状态」措辞是 `ADR-X.18` D4 的收紧依据。**保留全文以维持该决策链的可追溯性**；⛔ 归档件只读、不重写（正文与相对链接均按历史原样保留，与本目录既有 5 件先例一致）。⚠️ `ADR-X.18`「关联」段原指本文 **v0.2**，本快照为 **v0.3**。
>
> **判据与义务结算**: 本文仅剩 **V17-17 / V17-21** 两条未勾判据；其 `deferral-rationale`（D4）**仅关闭本轮审计 objective**，**复核义务延续至 2027-03-22**（登记见 `.rddf/roadmap/objectives/obj-tlm-unit-audit-closeout.md` 的 D4 行 + `.rddf/improvement-suggestions.md`「未到期」）⇒ ⛔ **归档不代勾、不勾销**；两条判据的闭环条件涉及「修正本文 §6」，而归档件只读 ⇒ **实施承接载体待另案指定**（不阻塞归档：义务已在台账在案且到期复核点明确）。
>
> **决策记录**: `.rddf/reviews/17-tlm-unit-poc-verification-archive.md` · ADR 侧登记见 `docs/adr/ADR-X.18-tlm-unit-forward-direction-contract.md` `## Status Update`（2026-12-24 条目）

> **版本**: 0.3（设计目标 / Draft；0.2 → 0.3 = critic 轮 0 BLOCKER + 1 SHOULD_FIX(通用要求口径) + 3 NIT 已闭，并补 R11 无环义务 / P-4.5 归属缺口 / H-1 流程图归属更正；0.1 → 0.2 = 依第二克隆 `/workspace/main/gem5` 复核，修正 `SimpleMemobj` 形态误标 + 端口基类误引，并补 6 处覆盖缺口：P-1.0 冒烟层 / P-4.5 二次绑定 / P-5.9 终止原因 / P-6 形态与汇聚组 / T1' 强度与构建维 / R10 自发事务）
> **日期**: 2026-12-04
> **状态**: ✅ **已实施（2026-12-05）→ ⛔ 已退役（2026-12-23，change `cpptlm-tlm-unit-retire-poc`）**。本文定义「如何用一组 `TlmUnit` 拓扑例证，证明 P1 事务边界契约在真实数据流上成立」；`include/poc/` + `src/poc/` 落点、22 个 `poc_sNN` 用例 + 6 个对账用例已落地（change `cpptlm-tlm-unit-poc`，`[tlm_unit][poc]` + `[poc_ledger]` = **28 cases / 291 assertions**（22 `poc_sNN` + 6 对账用例；2026-12-05 复测口径，⛔ 不固化计数，以实跑为准）绿，2026-12-05）。§5 的裁决 3/4 两项**已升格为 `ADR-X.18`**（**Accepted**（2026-12-18），见 §9 R1）。
> **退役注（2026-12-23）**: 本文产出的 PoC 目录/测试/`cpptlm_poc` target/spec `tlm-unit-poc-verification` 已退役删除；仍具判别力的判据已迁移至标准 TlmUnit 测试（`test/test_tlm_unit_kernel.cc` / `test/test_tlm_unit_typical_modules.cc`），其余随 PoC 形态取消（映射见 `openspec/changes/archive/2026-12-24-cpptlm-tlm-unit-retire-poc/design.md` §3）。本文正文保留为历史设计档案，文中 `include/poc/` / `src/poc/` / `test/test_tlm_unit_poc_*.cc` 路径均已不存在。
> **定位**: 真源 1 的**设计目标**文档，承接 `15-tlm-unit-architecture.md`（事务层）与 `16-tlm-unit-subtopology-system-design.md`（系统拓扑），把二者的「契约」转成**可执行证据**。
> **决策源**: `ADR-X.20`（Accepted，事务层内核）· `ADR-X.21`（Accepted，外部 Packet 平面契约）
> **审稿**: `oracle` 1 轮 · **APPROVE_WITH_CONDITIONS**（0 BLOCKER，S1~S6 已逐条处置）· 报告 = `.rddf/reviews/17-tlm-unit-poc-verification.md`；0.2 的复核（外部证据二次核查 + 覆盖缺口）同记于该报告 §六
> **关联**: `02-transaction-architecture.md` · `06-inter-module-network.md` · `docs/implementation/2026-10-22-cep-poc-spike-spec.md`（仓内既有 PoC 先例）

---

## 1. 背景：P1 契约完整 ≠ PoC 完整

`change cpptlm-tlm-unit-kernel` 已归档，A-1~A-31 **31/31 PASS**（`.rddf/reviews/cpptlm-tlm-unit-kernel-verify.md`），含变异取证与 ASan/TSAN 证据。**P1 的契约层是完整的。**

但它验证的是**单点 codec 往返**，不是**拓扑数据流**。逐条读码的五处证据：

| # | 事实 | 证据 |
|---|---|---|
| E-1 | 核心断言组 `run_external_boundary_semantics()` 是**一个单元的 loopback**；响应 Packet 由单元自己 `acquire()` 存本地 | `test/test_tlm_unit_kernel.cc:387-426`、`:263-273` |
| E-2 | **`TlmUnit` 没有任何端口成员**；`sendRequest`/`lastResponse` 是探针式 virtual（基类空实现） | `include/core/tlm_unit.hh:49-53` |
| E-3 | **壳内 ChStream 跳从未真实搬运**：叶子 `set_stream_adapter` 是空实现，靠 `leaf_->process(bundle)` 直接 C++ 调用 | `test/test_tlm_unit_kernel.cc:296-297`、`:353` |
| E-4 | **`tick()` 是探针不是驱动器**（手调一次只为断言计数） | `test/test_tlm_unit_kernel.cc:262`、`:351` |
| E-5 | 真实 `StreamAdapter` / `PortPair` / `MasterPort` / `SlavePort` / `PacketPool::current_usage()` 在整个 PoC 测试文件里**零出现** | grep `test/test_tlm_unit_kernel.cc` |

⇒ 验收报告 §七-2 自己也登记了这件事：

> 「壳内 ChStream 跳未经真实 `OutputStreamAdapter` 搬运 ⇒ A-4/A-19/A-26/A-30 目前是 **codec 级可证伪，非端到端生产路径**。」

### 1.1 本轮新发现的 3 个真实空洞

比 E-1~E-5 更严重的是：把 P1 代码与 gem5 的同类底座对照后，暴露出**三个此前未被任何 AC 覆盖的契约空洞**。

| # | 空洞 | 证据 | 后果 |
|---|---|---|---|
| **H-1** | **codec 没有「壳 → 外部发请求」的路径**。`tlm_unit_codec.hh` 只有 `decode_external_request` / `decode_external_response` / `encode_shell_request` / `encode_external_response`（写的是响应）+ `ShellOutstanding::complete_from_leaf` | `include/core/tlm_unit_codec.hh:61/89/109/125/174` | **透传单元无法实现**。**真源 15** §4.3 的关联流程也只有 5 步、无「外部出（请求）」（⚠️ 该流程图在真源 15，不在 ADR-X.20 —— 后者 Decision 用 D1~D9、无编号小节） ⇒ 转发不是补漏，是**新增契约** |
| **H-2** | **边界不校验方向**。`Packet` 早有方向位 `PacketType{PKT_REQ, PKT_RESP,...}` 与 `isRequest()/isResponse()`，但 `decode_external_response` **不查** `isResponse()` | `include/core/packet.hh:24-26,65-66`；`tlm_unit_codec.hh:89-104` | ⚠️ **可被静默穿透**：`Packet::reset()` 把 `type` 默认置 `PKT_REQ`（`packet.hh:251`），且 `PacketPool` 复用 Packet ⇒ 一笔**请求** Packet 送进 `decode_external_response`，只要 handle 合法就**通过**。gem5 的同类对象第一行就 `panic_if(!isRead && !isWrite, "Received packet %i is not a response")` |
| **H-3** | **`ShellOutstanding` 只有一个槽**（`std::optional<TxnBlock>`），无法同时持有「A 发来、正等 C 回的请求上下文」与「准备交还给 A 的响应上下文」⇒ 中间单元在同一条壳↔叶跳上需要**两个配对通道** | `include/core/tlm_unit_codec.hh:170` | 3 单元拓扑的中间单元**结构上装不下**（修法见裁决 4） |

⇒ **本文的存在理由**：H-1/H-2/H-3 都只在**多单元拓扑**上才暴露。单点 codec 测试永远测不到它们。这正是 PoC 该产出的东西。

---

## 2. gem5 范式提取（外部调研结论）

调研对象 = `github.com/powerjg/learning_gem5` + 其解读的上游 gem5 源码。

⚠️ **仓库性质（实测）**：`learning_gem5` 是 **Sphinx 文档仓**（`part1~part3/*.rst` + `_static/scripts/` 下载件），**不含可编译的测试体系**；代码真源在 gem5 上游 `src/learning_gem5/part2/`（`HelloObject` / `SimpleObject` / `SimpleMemobj` / `SimpleCache`）+ `configs/learning_gem5/` + **回归测试 `tests/gem5/learning_gem5/`**。⇒ **本节一切代码事实取上游，不取教程仓。**

### 2.1 最有分量的结论：**端口连接语义有单测，事务往返一条都没有**

实测（本地 gem5 克隆）：

| 事实 | 取证 |
|---|---|
| 全仓 **66~73 个** gtest（两个独立克隆分别计数，随 commit 变动），后缀是 **`.test.cc`**（不是 `_test.cc`）；`src/sim/` 下 8~9 个 | `find src -name "*.test.cc" \| wc -l` ⇒ **本仓口径一律实测取数，不在文中固化** |
| `src/sim/port.test.cc` 测的是**连接语义**：`GetId` / `OneSidedConnection` / `TwoSidedConnection` / ⭐ **`OverwriteConnection`** / `TakeOver*` ⇒ 且 `PortDeathTest.TakeOverNoPort/Disconnected/Connected/OneSided` **4 条是 `ASSERT_DEATH` 式负例** | `src/sim/port.test.cc:47-213` |
| ⭐ **两个克隆中，引用 `sendTimingReq` / `recvTimingResp` 的 gtest 均 = 0 个** | `grep -rl "sendTimingReq\|recvTimingResp" src --include="*.test.cc" \| wc -l` ⇒ **0 / 0**（跨版本稳定） |

⇒ **gem5 的分界线画在**：*端口能不能连上* → gtest；*一笔事务能不能往返* → **只有 config 级集成例**（`tests/gem5/learning_gem5/`）。

**这恰好是 CppTLM 现状的镜像**：我们有 **45 case 的 codec 单测**（P1；断言数以 `./build/bin/cpptlm_tests "[tlm_unit]" -r compact` 实跑为准，⛔ 不在本文固化 —— 归档报告的 715 现已漂到 721），但**拓扑级事务往返 = 0**（§1 的 E-1~E-5）。⇒ **两边缺的是同一块。**

⇒ 判定：**用户提的「构造 tick 驱动的 3 单元拓扑测试」方向正确**，且**再加 codec 单测边际收益极低**——gem5 用 73 个 gtest 覆盖了底座，却刻意不在事务往返层写单测。

### 2.2 事务往返的锚点设备（四个真例 + 一条映射局限 + 一组不存在）

| gem5 设备 | 位置 | 关键机制 | 采纳度 |
|---|---|---|---|
| ⭐ **`MemTest`**（自检型 tester） | `src/cpu/testers/memtest/memtest.{hh,cc}` | ① outstanding 表 `outstandingAddrs`（`:271,296,303`）；② **收到未发出的响应 ⇒ 直接 assert**：`assert(remove_addr != outstandingAddrs.end())`（`:145-147`）；③ ⭐ **写后读回对拍**：`referenceData[addr]` 记账，读回不等 ⇒ `panic`（`:162,174,180,209`）；④ ⭐ **活性看门狗** `noRequestEvent`/`noResponseEvent`：N 拍无进展**主动 panic**，outstanding 非空则持续 reschedule、清空即 deschedule（`:86-87,126,220-223`）；⑤ outstanding **上界** `panic_if(size > 100, ...)`（`:306`）；⑥ 消费者 `delete pkt`（`:216`） | ★★★ **发起端主蓝本**（P-1.x / P-5.7） |
| **`BaseTrafficGen`**（多笔在途） | `src/cpu/testers/traffic_gen/base.{hh,cc}` | `waitingResp` **以 `pkt->req` 为 key 的 map** + `panic_if(iter == waitingResp.end(), "Received unexpected response")`（`:561-579`）；`maxOutstandingReqs` 控并发（`:78`） | ★★★（证明「单 outstanding」是**我们的选择**而非唯一解，见裁决 4） |
| ⭐ **`SimpleMemobj`**（教程的透传单元，**= 我们形态 B，不是形态 A**） | `src/learning_gem5/part2/simple_memobj.{hh,cc}` | `CPUSidePort : **ResponsePort**`（`:54`）+ `MemSidePort : **RequestPort**`（`:136`）；⛔ **全文 0 处 bundle/adapter，只操作 `PacketPtr`（10 处）** ⇒ 它是「对象自己做全部边界逻辑」的形态 B；⭐ **`blockedPacket` 只有一个槽**；⭐ **已阻塞再发 ⇒ panic**（`:69`、`:132`）；`needRetry` 置位/清除与槽释放的**先后**（`:88`、`:106`）；retry 回调里 `assert(blockedPacket != nullptr)`（`:117`、`:151`）；**两个 CPU 侧端口（inst/data）汇聚到一个 mem 侧端口** = 多入一出 | ★★★ **形态 B 透传端主蓝本**（→ **P-6.1 / P-6.2**）；其「单槽 + 满即 panic」的形状为裁决 4 提供**跨形态类比**（⚠️ 不是形态 A 的同构证据，见下行） |
| ⚠️ **映射局限（必须写）** | gem5 **没有 Bundle / StreamAdapter 这一层** | 形态 A（`TlmUnit` 壳 + 内含 `ChStreamModuleBase` 叶子 + 双平面）**在上游无对应物** ⇒ **裁决 4 用于形态 A 时属无先例可依**，其可证伪性只能由 PoC 自证（P-5.4 / P-5.4b），不能拿 gem5 当背书 | ⛔ 不得把 §2.2 的 `blockedPacket` 结论直接宣称为「形态 A 的同构证据」——它是**形态 B** 的 |
| **`Packet::SenderState` 栈** | `src/mem/packet.hh:569-602` | `pushSenderState()`/`popSenderState()`/`findNextSenderState<T>()`；注释明文「**响应必须带回请求上挂的 senderState，即使新建了包**」 | ★★ 回程路由参照（P-5.5） |
| ✗ `PacketTestObject` / `PacketGen` / `Pacer` / `ExampleBridge` / `Pinger`·`Pong` | **均不存在**（`src/dev/test/` 无此目录；`grep -rln "class PacketGen\|class Pacer" src` ⇒ 空） | —— | ⛔ **不得引用**（见 §9 R0） |

**所有权 API 的确切集合**（`src/mem/packet.hh` 实测）：`needsResponse()`（`:240`、`:655`）· `makeResponse()`（`:1129`，内含 `assert(needsResponse())` 前置）· `deleteData()`（`:1423`）· `pushSenderState`/`popSenderState`（`:573`、`:583`）。⛔ **不存在** `deletePrimary()` / `deleteSecondary()` / `needResp()`。

### 2.3 目录与构建组织（3 文件同目录范式）

`learning_gem5` part2 加一个可被拓扑拉起的对象，实际只需 3 个源文件 + 2 处登记：

```
src/learning_gem5/part2/SimpleMemobj.py     type / cxx_header / cxx_class / Param_* / Port(...)
src/learning_gem5/part2/simple_memobj.hh    C++ 类声明
src/learning_gem5/part2/simple_memobj.cc    实现 + Params::create()
src/learning_gem5/part2/SConscript          SimObject('SimpleMemobj.py', sim_objects=[...]) + Source(...) + DebugFlag(...)
configs/learning_gem5/part2/simple_memobj.py  装配 + m5.instantiate() + m5.simulate()
```

⇒ **例证与生产代码同库、同构建**（`src/learning_gem5/` 编进 gem5 本体），被 `configs/` 拉起、被 `tests/gem5/learning_gem5/` 回归 —— **不是可丢弃物**。这是本文**裁决 1** 选 `src/poc/` 的上游依据。
⇒ 另一条：**gtest 与源码同目录**（`src/sim/port.cc` ⇒ `src/sim/port.test.cc`），后缀 **`.test.cc`**。

### 2.4 测试分层与**退役**机制（回答「如何安全地退役旧测试」）

| 层 | 位置 | 判定方式 |
|---|---|---|
| L1 gtest | `src/**/*.test.cc`（73 个） | `ASSERT_EQ` / `ASSERT_DEATH`；**只测连接与数据结构，不测事务往返** |
| L2 pyunit | `tests/gem5/pyunit/` | 无文件断言 ⇒ 以 return code 为准 |
| L3 system | `tests/gem5/<suite>/*_test.py` | ⭐ **`ref/` 基线对拍**：`gem5_verify_config(name=..., verifiers=(verifier.MatchStdoutNoPerf(joinpath(ref_path,"hello")),), config=..., valid_isas=...)`（`part2_test.py:27-65`） |
| **退役** | ⭐ **`tests/deprecated/`**（`weekly.sh` / `nightly.sh` / `jenkins/*` / `compiler-tests.sh`） | **移目录 + 降频触发，不删文件** |

⭐ **两条可直接落地的观察**：

1. **底座回归锚的期望基线小到 3–5 行**：`tests/gem5/learning_gem5/ref/{hello,hello_goodbye,simple,test,threads}` 各 3–5 行（合计 18 行）。⇒ 「PoC 充当架构底座快门锚点」**成本极低**，支撑 §7.3 T1'。
2. **gem5 的退役机制是「隔离 + 降频」，不是「删除」**：`tests/deprecated/{weekly.sh,nightly.sh,compiler-tests.sh,jenkins/*}`。⇒ 直接改写了我原本只提 LABELS 分层的方案（§7.3 T1'）。分层另靠 `length=`（`quick_tag`/`long_tag`）+ `valid_isas=` + **`valid_hosts=(constants.x86_tag,)`**（`part3_test.py:34`）+ suite 子目录，**没有**集中 YAML 清单。

⭐ **三条本轮新提取（第二克隆 `/workspace/main/gem5` 复核所得，初稿遗漏）**：

| # | gem5 事实 | 对本方案的含义 |
|---|---|---|
| **G-a** | **断言强度是三档，不是两档**：`verifiers=()`（`part1_test.py:31-49`，**空元组** = 只保证跑完不崩）／`verifier.MatchStdout(ref)`（精确逐行）／`verifier.MatchStdoutNoPerf(ref)`（忽略性能行） | ⇒ T1' 的 LABELS 只有**频率**一维、缺**强度**一维 ⇒ 补 `strength:smoke\|exact\|perf-agnostic`（§7.3 T1'），并新增 **P-1.0 冒烟层** |
| **G-b** | ⭐ `ref/simple` 的 exit cause = **`Exiting @ tick 18446744073709551615`**（= MAX Tick，**被外部掐断**）；对照 `ref/test` = `because **Ruby Tester completed**`、`ref/hello_goodbye` = `because Goodbye hello!! ×6`、`ref/threads` = `Validating...Success!` | ⇒ **「跑完了」≠「自证完成了」**。只断言「≤N 拍内完成」无法区分「对象自己收齐退出」与「拍数耗尽被强制停」⇒ 新增 **P-5.9 终止原因判据** |
| **G-c** | `SimpleMemobj` 是 **2 个 `CPUSidePort`（inst/data）→ 1 个 `MemSidePort`** 的**多入一出汇聚**（`simple_memobj.hh:54`、`:136`） | ⇒ 本文 §4 的 1:1 链**没压到汇聚场景**：一个壳有**多个外部入向端口共享同一下游**时，通道分槽还够不够？⇒ 新增 **P-6.2** |

⚠️ **反面教训（gem5 自身的锚点腐烂，逐条实测）**：

| # | 缺陷 | 证据 |
|---|---|---|
| N-1 | ⭐ `simple_memobj_test` 与 `simple_cache_test` 的 verifier **都指向 `ref/hello`** —— 跑的是 memobj / cache，比的是 **hello 的输出** ⇒ **基线配错却仍判绿** | `part2_test.py:49-65`；✅ **两个独立克隆均复核成立**，非版本偏差 |
| **N-1b** | ⭐ **比 N-1 更严重**：`part3_test.py` 头部注释 `# Note: This isn't going to work because MSI caches won't be built. Need to think more about this.` —— **明知跑不通仍留在回归集**，未移入 `tests/deprecated/` | `part3_test.py:21-23` |
| N-2 | 配置脚本硬编码 ISA / 宿主，只能靠注释与 `valid_hosts` 兜 | `part2_test.py:52-56`；`part3_test.py:33-34` |
| N-3 | 回归集里留着**未完成 TODO**：`# Note: for simple memobj and simple cache I want to use the traffic generator as well` | `part2_test.py:66-67` |
| N-4 | 布局不对称：`src/learning_gem5/` **只有 `part2`/`part3`**，`part1` 示例落在 `configs/learning_gem5/part1/` ⇒ 示例与测试目录的映射**不是稳定的可枚举关系** | `ls src/learning_gem5/` |

⇒ **底座锚点一旦没有对账闸，会静默腐烂到「跑错东西也比绿」（N-1）、「明知坏仍留在集合里」（N-1b）的程度。** 这正是 §7.3 T4 对账闸要防的形态，也是本节最有价值的**负面**结论。

### 2.5 明确**不采纳**清单（含理由）

| gem5 机制 | 不采纳理由 |
|---|---|
| **背压重试**（`needRetry` + `blockedPacket` + `recvReqRetry`/`recvRespRetry`） | 已签批 `ADR-X.21` **D6**：`send` false ⇒ `TlmUnitBoundaryError`，**不重试、不静默丢弃**。PoC 判据是「静默丢包**能被抓到**」，不是「背压能恢复」。⚠️ **有意分歧**（不写明则后续读者会拿 gem5 要求改 D6）。⚠️ 但**槽与标志位的先后顺序纪律照抄**（`simple_memobj.cc:86-88` 的 `needRetry` 清除时机）⇒ 落成 **P-3.6** |
| **`makeResponse()` 复用同一 Packet 对象**（`packet.hh:1129`） | `ADR-X.21` **D5** 明文「跨边界一律以**副本**出向 + deep copy」⇒ 不复用原包；响应靠 `TxnBlock.handle` 配对，不靠对象身份 |
| **`SenderState` 虚基类继承体系** | 我们已有 `TxnBlock.handle` + `ShellOutstanding`；再引入状态栈 = **第二套关联机制**（违反 ADR-X.20「唯一真源」）。⚠️ 但**「响应必须带回请求上的发起方状态」这条契约照抄**，落成 **P-5.5** |
| **`waitingResp` 以 `pkt->req` 指针为 key** | 指针作 key 与对象池复用叠加 ⇒ **句柄别名风险**（正是 ADR-X.20 V-26 单写者判据防的那类问题）。我们按 `handle` 配对 |
| `PacketId = (PacketId)_req.get()` 当业务 id | 它是 Request 指针值、仅调试用；我们 `handle` 全局单调分配（ADR-X.20 D2） |
| `SimObject`/`ClockedObject`/`Descendants` 三级 + `Param_*` 生成链 | 我们有 `ModuleFactory` + JSON + `REGISTER_{OBJECT,MODULE,CHSTREAM}`（`include/AGENTS.md`），不重造参数生成链 |
| **`MasterPort`/`SlavePort` 命名** | ⚠️ gem5 已把它们标 `[[deprecated]]`（`class [[deprecated]] MasterPort : public RequestPort` / `... SlavePort : public ResponsePort`，行号随 commit 漂移：一克隆 `:355/:560`、另一克隆 `:332/:545`）并改名 `RequestPort`/`ResponsePort`——**按方向拆角色**。⭐ **且教程代码本身已完成迁移**：`SimpleMemobj` 实际用的就是 `ResponsePort`/`RequestPort`（`simple_memobj.hh:54`、`:136`），说明迁移是**已落地的事实**而非提案。我们的 `MasterPort`/`SlavePort` 是 `SimplePort` 的**双向**子类（`include/core/master_port.hh:41-65`），**同名不同义**。⇒ 不改 `ADR-X.21` D2（我们的既有决策），但**登记为命名风险**（§9 R9） |
| SConscript / `.test.cc` 后缀 / `GTest()` | 我们是 CMake + Catch2；`test/CMakeLists.txt:6` 是 `file(GLOB "test_*.cc")` ⇒ 新测试文件自动收录 |
| `EventQueue` 的 scope 标志 / stage 位 | EventQueue 语义改造属真源 15 §6 **P4** |
| 手写 `bindPort` 连线 | 复用 `PortPair`（`ADR-X.21` D1） |
| **`tests/deprecated/` 的「移目录」具体做法** | ⚠️ **部分采纳**：采纳「隔离 + 降频、不删除」的精神，但**不搬目录**——我们 205 个 `add_test` 按 Catch2 标签过滤，搬目录会断 `add_test` 源路径。⇒ 落成 LABELS（§7.3 T1'） |

---

## 3. 目标：PoC 要裁定什么

PoC 不是「再写一批测试」，是**用可执行证据裁定三个只能靠拓扑回答的问题**：

| # | 待裁定问题 | 纸面辩论为何不够 |
|---|---|---|
| **Q1** | `TxnBlock` 身份能否穿过**真实** ChStream 搬运（Bundle 进 Packet payload 裸字节 → 对端还原）而不丢？ | P1 全部靠手抄 `from_block(to_block(req), resp)` 绕过搬运；只有真跑才知道 `serialize_bundle` 的 `len < sizeof(BundleT)` 会不会静默返 false |
| **Q2** | 「外部只暴露 Packet、Bundle 不出壳」这条硬约束，在**有中间转发单元**时是否仍然成立且可证伪？ | 单点 loopback 里根本没有「出壳」这条边，约束无从违反也无从验证 |
| **Q3** | `ADR-X.21` D5/D6 的所有权与失败语义（deep copy / 入向释放 / `send` false 抛）组合起来，**错误路径会不会泄漏或卡死 outstanding 槽**？ | 三条决策各自有判据、但**从未被组合验证过**；槽未释放 = 后续事务永久 fail-loud |

⚠️ **PoC 不裁定**：协议正确性、性能、时序精度（真源 15 P4）、装配期守卫（`ADR-X.21` D2）—— 见 §8「明确不做」。

---

## 4. 拓扑形态

```
        ┌── PocTrafficGenUnit ──┐   ┌── PocPassthroughUnit ──┐   ┌── PocMemoryUnit ──┐
外部    │  Packet 端口 (req/resp)│   │  Packet 端口 (req/resp) │   │  Packet 端口        │
Packet  └───────┬──────▲────────┘   └─────┬──────────▲───────┘   └──────┬─────▲───────┘
平面(同步)      │Bundle│Bundle             │Bundle    │Bundle            │     │
        ┌───────▼──────┴────────┐   ┌─────▼──────────┴───────┐   ┌──────▼─────┴───────┐
壳内    │ PocTrafficGenLeaf     │   │ PocForwardLeaf         │   │ PocMemoryLeaf       │
ChStream│  : ChStreamModuleBase │   │  : ChStreamModuleBase  │   │  : ChStreamModuleBase│
(一拍一跳)│ CacheReqBundle 出     │   │  req_in/req_out/       │   │  CacheReq 入 /        │
        │ resp_in 入            │   │  resp_in/resp_out      │   │  CacheResp 出         │
        └───────────────────────┘   └────────────────────────┘   └─────────────────────┘
```

| 单元 | 叶子形态（真源 15 §3.2） | 业务模块 | 边界语义覆盖 |
|---|---|---|---|
| **发起端** | A 壳包 ChStream | `PocTrafficGenLeaf`（自造流量，不复用 `TrafficGenTLM` —— 理由见 §8 末条） | 出向请求 |
| **透传端** | A 壳包 ChStream | `PocForwardLeaf`（仓内**不存在**转发型叶子，见裁决 1 前置） | 入向请求 + 出向请求 + 入向响应 + 出向响应 **四种全覆盖** |

> ⚠️ **形态选择的口径**：§4 三单元全取**形态 A**，是因为**你的要求**「每个 TlmUnit 内有一个 `ChStreamModuleBase` 业务模块」。⚠️ 但 gem5 的透传锚点 `SimpleMemobj` 是**形态 B** ⇒ 我们的形态 A 透传**没有上游先例可比**，故必须补 **P-6.1**（把透传端换成形态 B 再跑一遍同一组判据），否则「形态 A 的边界语义成立」这个结论永远缺少与上游对齐的基线。
| **接收端** | A 壳包 ChStream | `PocMemoryLeaf`（可复用 `MemoryTLM`，它已用 `from_block(to_block(req),resp)` 继承身份，`include/tlm/memory_tlm.hh:249`） | 入向请求 + 出向响应 |

> ⚠️ **本拓扑只覆盖真源 15 §3.2 的形态 A，形态 B / C 缺位** —— 这是初稿的**覆盖漏洞**，非有意划界：
> ① 真源 15 §3.2 定义 **A（壳包 ChStream）/ B（Packet 直连）/ C（纯壳）** 三形态，P1 的 A-2 只验了 A 与 B 的**单点**语义，**拓扑级一例都没有**；
> ② 本轮复核发现 **gem5 的 `SimpleMemobj` 恰是形态 B**（全文 0 处 bundle/adapter，只操作 `PacketPtr`），而 `SimpleObject` 是形态 C 的对应物（`.hh` 仅 15 行、无端口无行为，只证明「裸对象可被构造 + 调度」）⇒ **上游最小锚点是「先 B/C，后 A」**，我们反了过来；
> ③ ⇒ 必须补 **P-6 组**（见 §6）：形态 B 拓扑例 + 形态 C 冒烟例 + 多入一出汇聚。
> ⛔ **不得**因「§4 图里全是 A」就以为三形态都被覆盖。

---

## 5. 裁决

> ⚠️ **编号约定**：本文的裁决记作 **裁决 1~6**，**刻意不用 `D<n>`** —— 因为 `ADR-X.20`（D1~D9）、`ADR-X.21`（D1~D8）、`ADR-X.18`（D1~D8）都已占用 `D<n>` 且**含义完全不同**（⚠️ 现已是**三套同名不同义**的 `D<n>`）。跨文档引用 SHALL 带文档名（如「`ADR-X.21` D4」），只写「D4」一律视为歧义。
>
> ⚠️ **本约定的适用边界（实测偏差，不粉饰）**：原写「`ADR-X.18` 起草时须沿用本约定」，但 **X.18 实际沿用了 ADR 惯例的 `D1~D8`**（与本仓 `ADR-X.20`/`X.21` 同形）—— ADR 正文用 `D<n>` 是本仓既有约定，主题文档用「裁决 N」，两者**并未统一**。⇒ 结论：**约定降级为「仅约束主题文档」**；ADR 侧的歧义靠「引用必带文档名」这条兜底，⛔ 不要再试图统一编号体系（改 X.20/X.21 的编号 = 打断全仓引用链，代价远大于收益）。

### 裁决 1 — PoC 代码落 `include/poc/` + `src/poc/`，**独立 CMake target `cpptlm_poc`**，不并入 `cpptlm_core`

**定位**：**永久回归锚设备**（gem5 `src/learning_gem5/` 同性质 —— 例证对象编进本体、被 `configs/` 拉起、被 `tests/gem5/learning_gem5/` 回归），**不是可丢弃 spike**。

**选项对比**：

| 选项 | 结论 | 理由 |
|---|---|---|
| **A. `include/poc/` + `src/poc/`，独立 STATIC target `cpptlm_poc`，仅 `cpptlm_tests` / PoC 可执行文件链接** | ✅ **采用** | 满足用户诉求，且**零生产污染**：`src/CMakeLists.txt:175` 是全仓唯一的 `add_library(cpptlm_core STATIC ${CORE_SOURCES})`，`:192` 是 `add_library(cpptlm_emulator SHARED abi/cpptlm_emulator.cc)` ⇒ 若把 PoC 追加进 `CORE_SOURCES`，PoC 符号会经 `cpptlm_core` 进入**交付的 SHARED ABI 库**。独立 target 让「删目录 + 删一个 target」即完整回滚 |
| **B. `src/poc/` + `include/poc/` 加入 `CORE_SOURCES`（gem5 原样做法）** | ❌ 不采用 | gem5 的例证对象（`src/learning_gem5/`、`src/cpu/testers/{memtest,traffic_gen}/`）确实**编进生产库并被 config 复用**，因为它们**永久且被真实 config 引用**。我们此刻还不知道这些壳会不会被 `ADR-X.21` D2 的重设计推翻 ⇒ 先进 `cpptlm_core` = 把未定形态焊死进**交付的 SHARED ABI 库**（`src/CMakeLists.txt:192`），这正是 `cep-poc-spike-spec` §1.2 硬边界 1 要防的。且违反 AGENTS.md「零债务原则」 |
| **C. 全放 `test/`（`test/poc_units.hh` + `test/test_poc_*.cc`）** | ❌ 不采用 | ① `test/CMakeLists.txt:24` 是 `add_executable(cpptlm_tests ${TEST_SOURCES} ...)`，而 `${TEST_SOURCES}` 来自 `:6` 的 `file(GLOB "test_*.cc")` ⇒ **单一大二进制**，PoC 类无法被 `examples/` 的独立可执行复用；② 若要复用就得在 `test/` 下再开一个 target 并把 PoC 头**移出 GLOB 覆盖范围**（`:6` 只收 `test_*.cc`，`.hh` 本就不收，但独立 target 要与 `cpptlm_tests` 共享同一批源会**破坏「GLOB 自动收录」这条 test/ 专有纪律**，且需手工排除）⇒ 复杂度直接转嫁给构建层；③ 本仓 `test/mock_modules.hh` 的先例是给**替身**用的，不是给**被测底座**用的 |
| **D. 全放 `examples/`（CEP spike 先例）** | ❌ 不采用 | CEP 的 S1/S2/S3 是**单文件可丢弃**（`examples/CMakeLists.txt:94-128`），无共享头。本 PoC 的类需被**多处**复用（进程内 ASan 断言 + 独立示例）⇒ 单文件会逼出两份类定义（**双实现**，违反 doc16 §3.2「禁双实现」纪律） |

**配套约束**（不可省略，否则 B 的问题重演）：

1. ⛔ **PoC 类不进 `ModuleFactory` 注册表**（`--list-types` 基线不变，继承 A-15 纪律）⇒ 拓扑**手工接线**。
   - 合规性依据 = **现状必然**，非新授权：`ADR-X.21` **F-11**（「`TlmUnit` 未注册 `ModuleFactory`、无生产装配」）+ doc16 §1.3 **G4**（`attachChStreamLeaf` 仅 `CPPTLM_TESTING`、codec 仅测试调用）⇒ 在 D2 落地前，手工接线是**唯一可用路径**。
   - ⚠️ 真源 15 §8 **原文曾**写「PoC 可手工接线规避」，该句已于 `0044af64`（2026-12-03「状态措辞收窄」）**删除** ⇒ 本文**不得**再把它当授权条文引用。现行 §8 只说 `connections[]` + Step 5/6 **已是 Packet 装配路径**、真实缺口是「无 `TxnBlock`/`payload_type` 边界语义」（现行真源已列 **①②③④ 四项**：④ = `TlmUnit` 自身未注册 `ModuleFactory`、无生产装配，载体 = `ADR-X.21` D2）。
2. ⛔ **PoC 头不进任何生产 include 路径**：`cpptlm_poc` 用 `target_include_directories(... PRIVATE)`；`cpptlm_core` / `cpptlm_emulator` **不**链它。
3. ⛔ **零冻结面改动**（`ADR-DGPU-08` §2.4 的 4 头）。
4. ✅ 允许 PoC 复用既有生产对象（`MemoryTLM`、`StreamAdapter`、`PortPair`、`PacketPool`）——**使用**不是**注册**。

**落地文件清单（裁决 1 的具体形态）**：

```
include/poc/                         # 新增目录（与 src/poc/ 配对，遵守「.hh 在 include/」约定）
  poc_unit.hh                        # PocTlmUnit：TlmUnit 子类公共基（含两通道 outstanding 接线骨架）
  poc_traffic_gen_leaf.hh            # 发起侧 ChStreamModuleBase 叶子（自造确定性流量，非 TrafficGenTLM）
  poc_forward_leaf.hh                # 透传侧 ChStreamModuleBase 叶子（req_in/req_out/resp_in/resp_out 四件套）
  poc_memory_leaf.hh                 # 接收侧叶子（可薄封装复用 MemoryTLM + set_backing_view）
  poc_topology.hh                    # 3 单元手工接线器（真实 PortPair / MasterPort / SlavePort / StreamAdapter）
src/poc/
  CMakeLists.txt                     # add_library(cpptlm_poc STATIC ...) —— 显式列源，禁 GLOB
  poc_traffic_gen_leaf.cc            # （header-only 的类可无 .cc，但需在 CMake 里显式说明）
  poc_topology.cc
test/
  test_tlm_unit_poc_topology.cc      # 进程内判据：P1~P5 全部（含 ASan 面 current_usage）
  test_tlm_unit_poc_verification.cc  # 对账：Scenario→证据 映射表 + ctest 恰好命中 N + 防陈旧行
                                     # ⚠️ 命名一律 tlm_unit_poc* 前缀，⛔ 不用 poc_* （避开与判据用例撞 ctest -R 前缀）
```

```cmake
# src/poc/CMakeLists.txt 关键三条（缺一即退回裁决 1 选项 B 的污染形态）
add_library(cpptlm_poc STATIC poc_topology.cc poc_traffic_gen_leaf.cc)
target_include_directories(cpptlm_poc PUBLIC ${CMAKE_SOURCE_DIR}/include)   # 复用生产头
target_link_libraries(cpptlm_poc PUBLIC cpptlm_core)                        # 使用，不被使用
# ⛔ 绝不在 cpptlm_core / cpptlm_emulator 上加 target_link_libraries(... cpptlm_poc)
```

⇒ **注册 ctest**（`test/CMakeLists.txt`）：`add_test(NAME tlm_unit_poc_topology COMMAND cpptlm_tests "[tlm_unit][poc]" -r compact)`；LABELS 见 §7.3 T1'。
⇒ **可丢弃性自检**：`rm -rf include/poc src/poc` + 删 2 个测试文件 + 回退 2 处 CMake 改动 ⇒ 生产库与 ABI 零变化。⛔ 若做不到，说明裁决 1 的约束被破坏。

### 裁决 2 — 与仓内既有 PoC 先例的**有意分歧**（必须显式登记）

`docs/implementation/2026-10-22-cep-poc-spike-spec.md` §1.2 硬边界 1 写 PoC「单文件 / 不进 ModuleFactory / 不注册 ABI / 无公共 API」。

| 条 | 本 PoC | 分歧？ |
|---|---|---|
| 不进 `ModuleFactory` | **一致**（裁决 1 约束 1） | 无 |
| 不注册 ABI | **一致** | 无 |
| 无公共 API | **一致**（`PRIVATE` include） | 无 |
| 单文件 | **多文件 + 独立 target** | ⚠️ **分歧** |
| 可丢弃 | **永久回归锚** | ⚠️ **分歧** |

**分歧理由**：CEP spike 裁定的是**一个协议表达力的纸面问题**（判据 (b)），答完即可弃；本 PoC 裁定的是**底座机制是否自洽**（Q1~Q3），其结论要长期作为回归门 —— 性质对应 gem5 的 `src/learning_gem5/` + `src/cpu/testers/`（编进本体、被 config 复用的永久锚），**不对应 spike**。⚠️ 升格 ADR 时须把这条分歧写进去，否则会被后续评审判为违反既有规格。

### 裁决 3 — 方向承载：用**既有** `Packet::type`，⛔ 不给 `TxnBlock` 加字段

`TxnBlock` 8 字段无方向位，且已合入 `openspec/specs/tlm-unit-kernel/spec.md`（加字段 = 动 ADR-X.20 + spec + 全族 Bundle 映射表 V-15）。

⇒ 裁决：方向由 **`Packet::type`**（`PKT_REQ`/`PKT_RESP`，`include/core/packet.hh:24-26`）承载；`TxnBlock` 保持「身份」单一职责。依据：
- 该字段**已存在**、已被 P1 测试使用（`test_tlm_unit_kernel.cc:264`）、已被 `clone_for_split()` 复制（`src/core/packet_clone.cc:17`）；
- `CmdType{CMD_READ,CMD_WRITE}`（`packet.hh:19-21`）表达读写、`PacketType` 表达方向 —— 两域正交，无冗余；
- **壳内 Bundle 跳**的方向由 Bundle **类型**表达（`CacheReqBundle` vs `CacheRespBundle`），无需字段 —— 与裁决 3 同构（方向不进 `TxnBlock`）。

⇒ 派生判据（补 H-2）：`decode_external_request` SHALL 校验 `pkt->isRequest()`；`decode_external_response` SHALL 校验 `pkt->isResponse()`；违例 ⇒ `TlmUnitBoundaryError`（含单元名 + 实际 `type` 名）。**这是对既有边界契约的新增 fail-loud 条件** ⇒ 属 §9 的 ADR 升格范围。

### 裁决 4 — `ShellOutstanding` 按**配对通道**分槽（采纳 gem5 的通道分槽形状，不引入 VC）

**要解决的问题**（H-3）：透传单元在**同一条壳↔叶跳**上，需要**同时**持有两笔上下文 —— 「A 发来的、正等 C 回」与「准备交还给 A 的响应」。单 `optional` 槽装不下。

**裁决**：`ShellOutstanding` 从「单 `optional`」改为「**两个配对通道槽**，每槽各带状态（`idle` / `awaiting`）」：

| 通道 | 承载 | 槽内期望 |
|---|---|---|
| `request_channel` | 壳→叶（A 的请求下发）／叶→壳（叶决定转发的请求回交） | `TxnBlock` H |
| `response_channel` | 壳→叶（下游响应上交）／叶→壳（本叶产出的响应回交） | `TxnBlock` H |

**V-25 前提不被破坏的论证（已按评审更正）**：

⚠️ ⛔ 两个**错误论据**不得使用（本文初稿曾写，已删）：
- ✗「不同方向即不同跳」—— **错**。两通道在**同一条**壳↔叶跳上；
- ✗「两次时序相异的使用」—— **错**，且与 H-3「需同时持有」自相矛盾（若真时序相异，单槽就够，裁决 4 无存在必要）。

✅ **正确论据 = 每个配对通道各自单在途 ⇒ 该通道的期望 `handle` 独立已知 ⇒ I3 回声在该通道上仍可证伪。** ⚠️ **口径已收紧**：回声比对 SHALL 保留，「通道 + 状态」是**增量而非替代**（详见 `ADR-X.18` D4；本文初稿「可证伪性来自通道+状态，不来自 handle 差异」单独读可能被误解为可删回声比对）。
 V-25 的**意图**是防「同一配对通道多笔在途 ⇒ 靠响应自带 handle 自证 ⇒ 恒真」，不是防「一条跳上有两类上下文」。

⚠️ **必须诚实登记的一点判别力损失**：因为 I2 规定 `handle` 全程不变（`ADR-X.20` D2），透传单元的**两个通道期望的都是同一个 H** ⇒ `handle` 相等**不能**区分「响应被误投到请求通道」。⇒ 判别力**转移到两个新信号**，二者都需显式判据：
1. **空通道到达**即违例（叶在无人等待的通道上回交 ⇒ `ShellOutstanding` 现有 `:142-144`「壳无在途请求」抛，但需按通道化后逐通道成立）；
2. **时序倒置**即违例（响应早于转发到达）。
⇒ 因此 **裁决 4 的成立条件是「分槽 + 每槽状态机」，仅分槽不够**（列为 P-5.4 / P-5.4b）。

⚠️ **形状依据（实测两条，互为佐证）**：
- ⚠️ **跨形态类比，非同构证据**：`SimpleMemobj` 是**形态 B**（0 处 bundle/adapter），我们是**形态 A**（壳内含 ChStream 叶）—— 上游**没有形态 A 的对应物**（gem5 无 Bundle/adapter 层，见 §2.2 映射局限）。可借的只是它的**形状**：透传实现**只有一个 `blockedPacket` 槽**，且「已阻塞还想再发」是 **panic 而非排队**（`simple_memobj.cc:69`、`:132`）⇒ 「一个通道 = 一个槽 + 满即 panic」。形态 A 的双通道是否成立，**只能由 PoC 自证**（P-5.4 / P-5.4b）；
- `BaseTrafficGen` 需要真正的多笔并发时才升级为 **map**（`waitingResp`，`src/cpu/testers/traffic_gen/base.cc:561-579`）⇒ 「分槽」到「表」是一条连续谱，我们停在「按通道分槽」是**有意的最简档**，不是能力缺失。
⚠️ **这是 PoC 要实测的设计假设，不是已证事实**：**P-5.4 / P-5.4b** 专门验证「分槽 + 状态机后 V-25 的可证伪性未被削弱」。若测出回声判据变恒真 ⇒ **裁决 4 作废，回 architect 重裁**（§9 R3）。
⚠️ **回程端口怎么知道**：gem5 靠 `SenderState` 栈把 `respPort` 一路带回（`src/mem/packet.hh:569-602`，注释明文「响应必须带回请求上挂的 senderState」）。本 PoC **不引入 senderState**（§2.5）⇒ 中间单元按 `handle` 从入向槽取回回程端口。这条列为 PoC 实测项（**P-5.5**）——⚠️ 它是裁决 4 里**风险最高**的一环：不引入状态栈而靠 handle 反查端口，等价于把 senderState 的职责压进 outstanding 表，一旦同 handle 跨两个入向就会歧义。

### 裁决 5 — 时序：ChStream 平面 **tick 驱动**（一拍一跳），Packet 平面 **同步投递**

- 事实：`SimplePort::send` → `other->recv(pkt)` **同步递归**，`delay_cycles` 不参与（`include/core/simple_port.hh:57-63`）；`ADR-X.21` **D4** 明文 D2 保持同步、`latency != 0` 装配期 fail-loud、EventQueue 调度 = 独立 backlog。
- 事实：ChStream 侧**本来**就是 tick 驱动（`MemoryTLM` 在 `tick()` 里消费/应答 `include/tlm/memory_tlm.hh:240-352`；`OutputStreamAdapter::send` 由 adapter `tick()` flush）。

⇒ 裁决：PoC **混合驱动** —— 壳↔叶走真实 `StreamAdapter` 且**每拍一跳**；单元↔单元走 `PortPair` 同步。
⇒ 断言形态：**「事务在 ≤N 拍内完成」**，⛔ 不断言「恰好 N 拍」——时间层属真源 15 §6 **P4**，钉死精确周期会让 P4 改语义时 PoC 变**假红**。

### 裁决 6 — 红绿分离（照抄 CEP 先例的既有纪律）

沿用 `cep-poc-spike-spec` 修订②：

| 情形 | ctest | 语义 |
|---|:---:|---|
| **判据实现退化**（恒真 / 漏检 / 反向断言不红） | 🔴 **红** | 缺陷，必须修 |
| **判定结论为红**（例如实测发现 H-1 成立：转发路径确实不存在） | 🟢 **仍绿** | **这就是 PoC 的交付物**，须登记 |

⇒ **没有这条，一个正确工作的 PoC 会因「暴露了缺陷」而不可归档 ⇒ KPI slot 无法释放 ⇒ 级联阻塞后续 change。** 本仓已因此踩过一次（修订②原文）。

---

## 6. PoC 判据集

> ⚠️ **P-6.2 拆分的实施偏差登记（2026-12-09）**：`P-6.2` 在**实现侧**已拆为 `P-6.2a` / `P-6.2b`（两个独立 `TEST_CASE` —— 红绿分离要求「一断言一退出码」）；但**「按 `handle` 反查入向端口」尚未实现**，且**子句②「回程正确分流到各自入向端口」在当前 fixture 下不可达**（场景在「同通道第二笔在途」检查处即 fail-loud，从未执行到回程分流）⇒ **①②③ 均未取证** —— 检测点为「同通道第二笔在途」。⇒ ⛔ **不得据此宣称「多入向汇聚」已获支持**；`P-6.2` 保留为父分组。

> 通用要求（继承 P1 纪律，**2026-12-04 按 critic 结论收窄口径**）：① 每条打**具体数值**，不接受「字段相等」式弱断言；② ⭐ **带 ⭐ 标记的条目 + P1/P2 组**必须在本文内给出「改哪一行 ⇒ 哪条红」的变异；其余条目（P-1.0 / P-3.x / P-4.x / P-5.1~5.3 / P-6.x）的变异与反向断言 **在誊入 change 的 `design.md`/`tasks.md` 时补齐**（见 V17-19 的收敛约定）—— 本文是判据**清单**，不是判据**实现**；③ 正向判据 SHALL 配 ≥1 条反向断言，同上分期；④ 反向断言 SHALL 写**有效期**（CEP 修订④教训：条件变化后会恒红）。
> ⚠️ 本条口径与 §6 表格实际列数的差异**不是遗漏**：缺变异列的组，其变异在实施期补；若实施期仍缺 ⇒ V17-19 的对账判红。
> 🔒 **判据清单冻结（V17-19，2026-12-05）**：本节 P0~P6 明细为判据**作者源**（明文清单 + 变异/反向断言细节）；实施与 verdict 状态**不**在本节演化，一律以 change `cpptlm-tlm-unit-poc` 的 `tasks.md`（用例清单 `poc_s01~s22` + 判据落位索引）与 `.rddf/reviews/cpptlm-tlm-unit-poc-verdicts.txt` 为准 ⇒ 消除「本文与 `tasks.md` 各写一份判据」的双真源。⚠️ 未物理收敛为纯指针，是因为 §6 的**变异/反向断言细节** `tasks.md` 未逐条覆盖（物理删除会丢证据）；此偏差作为 V17-19 的**可接受落法**登记，若 architect 要求纯指针收敛，需先把变异细节迁入 `design.md` 再删本节。

### P0 — 前置（裁决 3/4 的 ADR 未签发前，本节不得开工）

| # | 判据 |
|---|---|
| P-0.1 | codec 新增「壳 → 外部发请求」路径（`encode_external_request`）+ 「外部 → 壳收响应」与「壳 → 外部发响应」不混淆（补 H-1） |
| P-0.2 | `decode_external_request`/`decode_external_response` 各加 `isRequest()`/`isResponse()` 校验（补 H-2，裁决 3） |
| P-0.3 | `ShellOutstanding` 按**配对通道**分槽 **+ 每通道状态机**（补 H-3，裁决 4） |
| P-0.4 | ⛔ 以上三项**均不改 `TxnBlock` 字段集、不改 Bundle 结构体**（V-15 映射表零 diff 守卫） |
| ⭐ P-0.5 | **新增（评审发现）**：出向响应**必须保留** `Packet::cmd`。现行 `encode_external_response`（`include/core/tlm_unit_codec.hh:174-177`）只 `replace_txn_block`、**不动 cmd**，而 `PacketPool::acquire()` 出来的包 cmd 是默认值 ⇒ 「响应携带 `CMD_READ`/`CMD_WRITE`」**当前不成立**。⇒ P-1.8 是**新增行为**，须在此登记对应 codec 改动，⛔ 不得当成既有行为直接断言 |

### P0b — 冒烟层（依据 = gem5 `part1_test.py` 的 `verifiers=()` 与 `SimpleObject` 裸对象例）

| # | 判据 | 为什么必须先有它 |
|---|---|---|
| ⭐ P-1.0 | **3 个空 `TlmUnit`（形态 C，无叶子无业务）能被 tick 驱动 N 拍不崩、不泄漏、`on_tick()` 计数正确** | 缺这层时，一旦接线坏掉 ⇒ P1~P5 **整片红、无法定位**。gem5 的锚点集正是从 `run_simple.py`（裸对象）起步，再到 memobj（有端口）、再到 cache（有状态）⇒ **强度递增的三级台阶**，我们只有最后一级 |

### P1 — 拓扑可达 + 事务闭环

| # | 判据 | 变异（必须可红） |
|---|---|---|
| P-1.1 | 3 单元装配成功；一笔读事务 A→M→C→M→A 全链路闭环，**响应回到 A 且 `PocTrafficGenLeaf` 计数 `numRecv == numSent`**（gem5 `complete()` = `numPktsRecv >= numSim` 同款） | 删掉 M 的转发调用 ⇒ 发起端超时未收齐 ⇒ 红 |
| P-1.2 | **读**：响应数据 == backing 预置值（必须 `set_backing_view()` 注入真 backing —— `MemoryTLM` 无 backing 时写 `0xDEADBEEF`，不注入则「数据正确」判据失去判别力） | 去掉 backing 注入 ⇒ 拿到 `0xDEADBEEF` ⇒ 红 |
| P-1.3 | **写**：写入值落到 backing，随后同地址读回 == 写入值 | backing 写成只读 ⇒ 红 |
| P-1.4 | `handle` 跨 **3 单元 + 2 次 Packet 跳 + 4 次 Bundle 转换**逐位不变（I2），且 == 发起时分配值 | 中间单元重分配 handle ⇒ 红 |
| P-1.5 | **8 字段在 A / M / C 三个观测点逐字段相等**（`handle`/`parent`/`sibling_index`/`sibling_total`/`completion`/`type_id`/`len`/`flags`）—— ADR-X.21 **V-8** 的拓扑版 | M 把 `completion` 归零 ⇒ 红 |
| P-1.6 | 中间单元**不改写 `parent`**（前向 ≠ 分裂 ⇒ `parent` 恒 0） | M 把 `parent` 写成自身 handle ⇒ 红 |
| P-1.7 | `type_id` 三点一致且来自 `payload_type_registry::register_type()`；⛔ 不用魔法常量 | ⚠️ 变异**不能**写「硬编码 42」（注册表恰好给 42 时判据失效）⇒ 正确变异 = **改注册表分配顺序 / 让 M 侧硬编码而非查表** ⇒ 三点不一致 ⇒ 红 |
| P-1.8 | `Packet::cmd` 与 `Packet::type` **两个域各表达各自的东西**：读事务 `cmd==CMD_READ ∧ type==PKT_REQ`，其响应 `cmd==CMD_READ ∧ type==PKT_RESP`（读写信息不被方向覆盖） | 打包响应时重置 cmd ⇒ 红 |
| ⭐ P-1.9 | **写后读回对拍用参考表，不用字面常量**：发起端维护 `referenceData[addr]`，写事务更新它、读事务逐字节比对；不符 ⇒ fail-loud（依据 = `MemTest::completeRequest()` 的 `referenceData` 机制，`memtest.cc:162,174,180,209`）。⇒ 这比「断言等于某个预设值」强：**它同时验住了「写入路径」与「读出路径」两个方向**，任一侧错都会红 | backing 只读（写不落）⇒ 读回旧值 ⇒ 红 |
| ⭐ P-1.10 | **收到未发出的响应 ⇒ 当场 assert**，不是「计数对不上再查」（依据 = `memtest.cc:145-147` `assert(remove_addr != outstandingAddrs.end())` + `base.cc:563` `panic_if(iter == waitingResp.end(), "Received unexpected response")`）⇒ 我们侧对应 `classify_handle == Unknown`，但**必须在收包点抛**，不在收尾点查 | 让 C 对同一 handle 回两次 ⇒ 第二次必须红（若被静默吞掉则判据退化） |

### P2 — 真实 ChStream 搬运（Q1）

| # | 判据 | 反向断言 |
|---|---|---|
| P-2.1 | 身份经**真实** `OutputStreamAdapter::send` → `PacketPool::acquire` → `serialize_bundle` → 对端 `deserialize_bundle` 后 8 字段完整（今天这条路 P1 **从未执行过一次**） | 把 `serialize_bundle` 的长度判据改严（`len < sizeof+1`）⇒ `send` 返 false ⇒ 必须被 P-2.3 抓到，而非静默 |
| P-2.2 | ⭐ **「extension 不存活」被显式证实**（只判**否定面**）：跨 ChStream 跳后 `get_txn_block(payload)` 返回**全 0**。⇒ 证实 `ADR-X.20` §4.2「ChStream 边界重建 Packet ⇒ extension 必丢」这条**此前只是断言、从未被测**的前提。**肯定面**（身份确实存活）由 **P-1.4 / P-1.5** 承载，本条不重复主张 | ⚠️ **当下可执行的变异**（不是未来时）：在 `include/framework/stream_adapter.hh:136-162` 的 `OutputStreamAdapter::send()` 里，`port->send(pkt)` 之前补一行 `replace_txn_block(*pkt->payload, <原 block>)` ⇒ extension **竟然存活** ⇒ P-2.2 SHALL 变红（红 = 载体职责需重划）。⛔ 若该变异不红 ⇒ 本条判据恒真、无判别力 ⇒ 判 PoC 缺陷 |
| P-2.3 | `send` 返 false ⇒ `TlmUnitBoundaryError`（A-26 / ADR-X.21 V-6）。构造：payload 长度不足使 `serialize_bundle` 失败 | 去掉 `check_send_result` ⇒ 事务静默蒸发 ⇒ P-1.1 超时红 |
| P-2.4 | 壳**强制覆写**叶子身份生效：叶子写模块私有小 handle（照 `TrafficGenTLM:408` 的 `issued_+1` 形态），出壳后必须 == 全局 handle（I3） | 叶子写**不同的非 0** handle ⇒ 必须抛，不是覆写 |

### P3 — 所有权与生命周期（Q3，ADR-X.21 V-7 的拓扑版）

| # | 判据 |
|---|---|
| P-3.1 | `PacketPool::current_usage()` 在**成功路径**与**每条失败路径**后都归零（ASan 跑） |
| P-3.2 | 跨边界是 deep copy：接收方 release 入向原包后，发送方副本仍可读（证明不是「原包转发不复制」） |
| P-3.3 | ⚠️ 易踩坑显式覆盖：`ChStreamTargetPort::recvReq` **内部已 release** `Packet*` ⇒ 壳不得二次 release（double-free） |
| P-3.4 | 响应路径对称：M→A 的响应被 A release 后，M 侧无悬垂引用 |
| P-3.5 | ⭐ **`send` 抛异常后 outstanding 槽必须被释放**（裁决 4 的槽 + 裁决 6 的错误路径组合，此前**从未被组合验证**）：否则后续所有事务永久 fail-loud = **卡死** |
| P-3.6 | ⭐ **槽释放与「可再发」标志的先后顺序**：抛异常后必须**先清槽、再允许下一笔**，且异常路径不得留下「槽已清但下游仍认为在途」的半态。依据 = gem5 `SimpleMemobj` 里 `needRetry` 与 `blockedPacket` 的清除时机是**显式分步**的（`simple_memobj.cc:73→86-88→106`），且 retry 回调里 `assert(blockedPacket != nullptr)`（`:117`、`:151`）——顺序错了就是**丢包或双发** |
| P-3.7 | outstanding 有**上界**并可观测（gem5 `panic_if(outstandingAddrs.size() > 100, ...)`，`memtest.cc:306`）：PoC 至少 SHALL 断言「在途数 == 期望值」而非只看最终结果 |

### P4 — fail-loud 在拓扑里真的响（不是单点）

| # | 判据 |
|---|---|
| P-4.1 | 中间单元收到缺 `TxnBlock` 的外部请求 ⇒ 抛，且消息含**中间单元的装配路径**（`unitName()` 的 `get_parent()` 链，`include/core/tlm_unit.hh:38-44`）——A-5/A-18③ 今天只在单单元验过 |
| P-4.2 | 凭空大 handle ⇒ 孤儿 fail-loud；合法迟到（`handle < next_issued()` 且不在账本）⇒ **不**抛（正反两面都要，A-20 形态） |
| P-4.3 | ⭐ **方向违例**：把 `type == PKT_REQ` 的 Packet 送进 `decode_external_response` ⇒ 必须抛（H-2 的直接回归门） |
| P-4.4 | 链路断开（端口未 `PortPair` 绑定）⇒ 抛，且错误含单元名；⛔ 不得静默丢（对照 gem5 `UnconnectedPort` 的 panic 消息带端口名 + 已建连接清单） |
| ⭐ P-4.5 | **同一端口二次 `PortPair` 绑定 ⇒ 必须 fail-loud**。依据 = `SimplePort::isBound()`（`include/core/simple_port.hh:38`）与其注释：「`PortPair` 构造**无条件** bind ⇒ 二次连接会**静默覆盖**既有 PortPair（flit 被劫持且零报错）」（ADR-X.15 决策 2b）。⚠️ **我们与 gem5 有意不同**：gem5 `Port::bind` **允许**覆盖并静默解绑旧对端（`src/sim/port.test.cc:107-127` 的 `OverwriteConnection` 正是断言这个行为），我们把二次绑定判为**错误** ⇒ 该差异必须写明，否则实施者会拿 gem5 当「可以覆盖」的依据 |
| ⚠️ **P-4.5 的实施归属缺口**（doc16 审查轮发现） | **当前无任何文档认领该实现**：`isBound()` 守卫只存在于 Step 7c（`src/core/module_factory.cc:1598`），而 PoC 手工接线**绕过 Step 7c** ⇒ 本条要么改核心 `PortPair`（`include/core/simple_port.hh:51-54` 构造即无条件 bind，改它须先全量回归确认仓内无既有「静默二次绑定」依赖），要么在 PoC 侧加**本地接线守卫**。⇒ **PoC change 立项时 SHALL 显式二选一**，⛔ 不得默认「守卫已就位」 |

### P5 — tick 驱动与 outstanding

| # | 判据 |
|---|---|
| P-5.1 | 事务在 **≤N 拍**完成（⛔ 不写恰好 N 拍） |
| ⭐ P-5.7 | **活性看门狗（不是末尾断言）**：单元 SHALL 主动检测「连续 N 拍没发出请求」/「N 拍没收到响应」并**当场 fail-loud**，而不是等测试收尾才发现没收到。依据 = `MemTest` 的 `noRequestEvent`/`noResponseEvent`（`memtest.cc:86-87,126`）+ outstanding 非空则持续 reschedule、清空即 deschedule（`:220-223`）。⇒ **这是 P-5.1 的加强版**：P-5.1 只在成功路径断言，P-5.7 在**卡死路径**上也能红（静默卡死是 Q3 的核心风险） |
| P-5.8 | 看门狗自身可证伪（反向断言）：人为让 M 不转发 ⇒ **必须在 N 拍内由看门狗报错**，⛔ 不得表现为「测试跑完、断言才发现空」。⚠️ **有效期**：仅在一笔事务、单 outstanding 内成立；引入 P2 聚合（多子事务）后「无进展」的定义会变，需重设 |
| P-5.2 | 每单元每拍 `tick()` 各推进一次（`TlmUnit::tick()` 递归子 + `on_tick()`，`include/core/tlm_unit.hh:30-35`）；`onTickCalls()` 三点一致 |
| P-5.3 | 下游未回时，透传单元**不重复发**同一笔（幂等） |
| P-5.4 | ⭐ **同一配对通道**第二笔在途 ⇒ 必须 fail-loud（反向：两通道各一笔 ⇒ **不得**抛）。⇒ 这条实测 **裁决 4 有没有把 V-25 掏空**：若「两通道各一笔」也抛，说明分槽没生效；若不抛**且**下一条也不红，说明回声恒真 |
| P-5.4b | ⭐ **判别力转移到「通道 + 时序」**（依裁决 4 的更正：两通道期望的都是同一个 `handle`，故 handle 相等**不能**区分误投）：① **空通道到达**即违例（叶在无人等待的通道上回交 ⇒ 抛）；② **时序倒置**即违例（响应早于转发到达 ⇒ 抛）。⛔ 不得只靠 handle 比对判「配对正确」 |
| P-5.5 | 中间单元按入向槽取回回程端口正确（响应发回 A 而非误发 C）| 变异：反向槽记错端口 ⇒ 响应误投 ⇒ 红 |
| P-5.6 | 观察项（**不作判据**）：tick 驱动会实际跑到 `EventQueue` 每拍 `new TickEvent` 的泄漏（真源 15 §6 **R3** 已自陈）。⛔ 不在 PoC 修 —— 属 P4。仅登记取证 + 复现命令，供 P4 立项时定量 |
| ⭐ P-5.9 | **终止原因必须是「被测对象自证完成」，不是「拍数耗尽被强制停」**：PoC SHALL 区分并断言 exit cause 类别。依据 = gem5 `ref/simple` 是 `Exiting @ tick 18446744073709551615 because simulate() limit reached`（**被掐断**）而 `ref/test` 是 `because Ruby Tester completed`（**自证**）⇒ 二者形式上都「跑完了」，含义完全不同。⚠️ 若 PoC 只写「≤N 拍完成」（P-5.1）则**两种情形都为绿 = 恒真风险** | 把发起端收齐条件改坏 ⇒ 事务永不到达 ⇒ 必须表现为「被强制停」并被本条判红 |

### P6 — 形态覆盖与汇聚（本轮复核新增，闭合 §4 声明的缺口）

| # | 判据 |
|---|---|
| ⭐ P-6.1 | **形态 B 拓扑例**：一个**不含 ChStream 叶子**、自身实现 Packet 端口的 `TlmUnit` 子类，参与同一 3 单元链（替换透传端）⇒ 边界语义与形态 A **同样成立**（P-1.4 / P-1.5 / P-4.x 全组复用）。依据 = gem5 `SimpleMemobj` 即形态 B（0 bundle/adapter，纯 `PacketPtr`）⇒ **上游的最小透传锚是无 Bundle 层的**，我们必须有一例对齐它，否则「形态 A 独有」的结论无法与上游可比 |
| ⭐ P-6.2 | **多入一出汇聚**：一个壳带 **2 个外部入向端口**共享同一下游（对应 `SimpleMemobj` 的 inst/data → mem_side）⇒ ① 两个入向各 1 笔时通道分槽是否仍成立；② 回程能否正确分流到各自的入向端口（**这是 P-5.5 在汇聚下的高危版本**）；③ 不引入 `senderState` 的前提下，按 `handle` 反查入向端口**是否产生歧义** |
| ⭐ P-6.2a | **多入一出汇聚 —— 歧义探针**：探索性探针；**当前 fixture 下只绿于「检出歧义」分支**（`:269` 的子串断言使「未检出」分支必红 ⇒ 源码注释自称「恒绿」与代码不符，属既有缺陷）；必须登记机器可读 verdict，且检查池水位恢复 | 载体：`test/test_tlm_unit_poc_topology.cc`「P-6.2/P-6.2a」用例（:241-272） |
| ⭐ P-6.2b | **多入一出汇聚 —— 检测承重**：判别力守卫；同一 fixture 必须由「**同一配对通道**」检查**实际抛出**，并检查池水位恢复 | 载体：`test/test_tlm_unit_poc_topology.cc`「P-6.2/P-6.2b」用例（:939-959）  |
| P-6.3 | **形态 C 冒烟**：纯壳（无端口无叶子）作为容器参与装配时 `tick()` 递归正确（真源 15 §3.2 C），且与 P-1.0 同一例不重复实现 |

---

## 7. 测试退役策略 —— 对用户「移除非架构底层测试」的独立判定

### 7.1 实测盘点（口径与复现命令一并入表，避免计数腐化）

| 量 | 值 | 复现命令 | 口径 |
|---|---:|---|---|
| 非业务面（候选「架构底层」）文件数 | **119** | 见下方脚本 | 是否 `#include` 业务面头 |
| 非业务面行数 | **25,327** | `cat $(cat core.txt) \| wc -l` | 同上 |
| 业务面（候选退役对象）文件数 | **275** | 同上取反 | 同上 |
| 业务面行数 | **63,272** | 同上 | 同上 |
| ctest 条目 | **205** | `grep -c "^add_test" test/CMakeLists.txt` | — |
| CEP 契约闸**文件**数 | **60** | `ls scripts/test/cep_*.sh \| wc -l` | ⛔ 不是「43」 |
| 其中**引用** ctest / `cpptlm_tests` 的**文件**数 | **23** | `grep -lE 'ctest\|cpptlm_tests' scripts/test/cep_*.sh \| wc -l` | ⚠️ 43 是**匹配行数**（`grep -rn \| wc -l`），不是文件数 |
| 其中匹配**行**数 | 43 | `grep -rn 'ctest\|cpptlm_tests' scripts/test/cep_*.sh \| wc -l` | 仅作行数，不得当闸数用 |

> 分类脚本口径 = `grep -qE '#include *[<"](tlm/(pcie|cep|gpu|cluster)|abi/|rtl/|bundles/(pcie|dgpu|coh_if|noc))' <file>`。⚠️ **这是粗筛口径，不是裁决**：它把 `test_cep_*.cc` 里约 12 个含 `bundles/coh_if` 的文件算作业务面，也把纯框架测试（如 `test_cache_tlm_comprehensive.cc`）算作非业务面。**逐族裁决属 T3 清单，须人工确认。**

### 7.2 ⛔ 判定：**不得删除**

三条硬阻塞 + 一条已实测的连带失效面，逐条有证据：

| # | 阻塞 | 证据 |
|---|---|---|
| **B1** | 这 275 个文件是**已归档 change 的唯一验收凭据**。CEP `[cep]` 659 cases / PCIe `[pcie]` 452 cases / dGPU timing 37 cases 均是 PHASE STATE 里**已交付**能力的契约载体 | `.rddf/reviews/cpptlm-tlm-unit-kernel-verify.md:52-54` |
| **B2** | **23 个 `scripts/test/cep_*.sh` 契约闸直接调 ctest / `cpptlm_tests`** ⇒ 删测试文件 = 闸变哑门（声称在守、实际不守） | 实测 `grep -lE 'ctest\|cpptlm_tests' scripts/test/cep_*.sh \| wc -l` = 23 |
| **B3** | 已归档 change 的 delta spec **已合入** `openspec/specs/`。删测试不删 spec ⇒ spec 退化成「**声称可自动化却无自动化**」—— 本仓自己命名过的 **M-2 病根** | `test/test_cep_poc_spike_verification.cc:9-16`；`.rddf/improvements/cep-invariant-modeling-batch2.md:111`（「rc=0 但实为 0 判据」同类） |

**B4（连带失效面，机制已实测更正）**：多条 improvement 的 AC **直接以 `cpptlm_tests '<tag>'` 命令为判据**（例证：`.rddf/improvements/cpptlm-cep-flow-support-assertions.md:101`、`cep-tier2-verification-closure.md:171`、`cpptlm-cep-mesif-adapter.md:172`、`cpptlm-cep-cxl-nonsymmetric.md:188`）。删掉带该 tag 的用例后：

- ⚠️ **不是** `rddf_stage_gate.sh:372` 那条 —— 该分支只做 `[ -x ./build/bin/cpptlm_tests ]` 可执行检查（二进制在即 ok，**删测试不红**）；
- ✅ 真正生效的是 `:379` 的**通用 cmd 执行分支**（`bash -c "$target $anchor"` 判退出码）；
- ✅ 且实测无匹配的 tag 过滤器 ⇒ **Catch2 `rc=2` + 输出 `No tests ran`**（本地复现：`./build/bin/cpptlm_tests "[__nonexistent_tag_xyz__]" -r compact; echo $?` ⇒ `2`）⇒ **AC 判红**，不是假绿。

⇒ 结论不变（删测试会打挂存量 AC），但**失效路径**是「tag 过滤器无匹配 ⇒ rc=2」，与 `:372` 的可执行检查无关。

⇒ **删除是单向门**（证据销毁不可逆），而 PoC 尚未验收 ⇒ 先删再验 = 拿已被证明成立的能力去给未证明的能力让路。**顺序反了。**

### 7.3 ✅ 采纳的等价方案：**分层 + 打标 + 入库清单 + 对账闸**

用户诉求里真正有价值的部分是「业务测试最终应骑在 TlmUnit 底座上，而不是各自的 ChStream 直连路径」—— 这在真源 15 §7 里**有名字**：就是 **P5（叶子壳化）+ P6（容器迁移）**。所以不该新造机制，该把它接进既有阶段表：

| 步 | 做法 | 先例（实测） |
|---|---|---|
| **T1' 四维分层** | `test/CMakeLists.txt` 给 205 个 `add_test` 补 `set_tests_properties(... LABELS ...)`，**三个正交维度**：<br>① **族** `family:cep\|pcie\|dgpu\|foundation\|poc`<br>② **频率** `slow`（⛔ 用 `ctest -LE slow` 日常排除，而非删）<br>③ ⭐ **断言强度** `strength:smoke\|exact\|perf-agnostic`（新增，依 gem5 `verifiers=()` / `MatchStdout` / `MatchStdoutNoPerf` 三档）<br>④ ⭐ **构建/宿主** `build:off\|ptx-emu\|both`（新增，依 gem5 `valid_isas=` / `valid_hosts=` ⇒ 把「这个用例适用于哪个构建目录」写成**声明属性**，而不是靠两个目录各跑一遍）<br>快门 = `ctest -L poc -L foundation -L smoke`。⛔ **文件与用例一个都不删** | ⭐ gem5 的退役就是**「隔离 + 降频」**：`tests/deprecated/{weekly.sh,nightly.sh,compiler-tests.sh,jenkins/*}` 是**按频率分组的入口脚本**，不是删除；分层另靠 `length=`（quick/long）+ `valid_isas=`（`part2_test.py:27-65`） |
| **T2 打标** | 待迁移用例统一加 Catch2 标签 `[legacy-path]`（走旧 ChStream 直连、未上 `TlmUnit` 底座） | gem5 用 `[[deprecated]]` 把旧名**保留为别名**而非删除（`src/mem/port.hh:355`、`:560`）⇒ 同类精神；本仓先例 = `PcieEndpointTLM` 的 `[[deprecated("use PcieEndpointIP")]]`（AGENTS.md KEY INVARIANTS） |
| **T3 入库清单** | 新建 `test/LEGACY-PATH-MIGRATION.md`：每行 = family × 用例名 × 目标 Phase（P5/P6）× 状态。⚠️ **文件名与用例名均须避开 `poc` 前缀**（CEP 先例：对账用例不得与被判据用例撞 `ctest -R` 前缀） | gem5 把回归基线**入库**（`tests/gem5/learning_gem5/ref/` 共 18 行）⇒ 「锚点的期望必须可 diff」；但 ⛔ **不采纳 stdout 文本对拍**，理由 = §2.4 N-1 实测「verifier 指向错基线仍判绿」 |
| **T4 对账闸** | `scripts/test/tlm_unit_migration_ledger_check.sh`（注册 ctest）：① 清单条目数 **==** `--list-tags` 里 `[legacy-path]` 用例数；② 每条清单项指向的用例**实际存在**（防陈旧行）；③ 已迁移条目 SHALL 从清单移除且 `[legacy-path]` 计数下降（**只减不增**）；④ ⭐ **每个 LABELS 组的用例数 SHALL 与清单一致**（防 T1' 的分层被静默掏空） | 照抄 `test/test_cep_poc_spike_verification.cc:9-16` 的三件套：「Scenario→证据 显式映射表」+「防陈旧行」+「`ctest -R` 恰好命中 N」；**④ 是本文新增**，堵住 §2.4 N-1 那类「配错仍判绿」 |
| **T5 逐族迁移** | 每族迁移的**前置** = 该族叶子已完成壳化（真源 15 P5）；迁移一个族 ⇒ 清单减一条 ⇒ 闸绿。**无一次性大删除** | `ADR-X.19`（`TLMModule` 清退）同口径 |

⇒ **效果**：退役进度变成**可机判、可 diff、可回滚**的账；全量回归时长问题由 T1' 的「LABELS 快门 + `slow` 降频」解决 —— 这正是 gem5 面对同一问题（底座稳定 + 用例庞大）实际采用的手段，**而不是删文件**。

### 7.4 ⚠️ 两句必须说的实话（避免本方案被当成已解决所有痛点）

1. **「缩短回归时长」这个痛点缺现状数据，且可能不在测试本身。** 实测：Catch2 全量 `2580 cases / 886,441 断言` 仅耗时 **72 s**（`.rddf/reviews/cpptlm-tlm-unit-kernel-verify.md:51`）。⇒ **测试执行本身不是瓶颈**。真正更贵的很可能是：① 双构建目录（`build` OFF + `build-on` PTX-EMU）各跑一遍；② 205 个 ctest 条目的**进程启动开销**（每条起一次 `cpptlm_tests` 并重新装配）；③ 21 条 E2E（`./test.sh --mode off`）；④ 编译时长。⇒ **T1' 只覆盖 ②（ctest 分层）**，①③④ 需另测才能定论。**PoC 立项时应先测这三项的耗时占比再决定分层粒度**，否则可能分了层但没省时。
2. **T1'~T5 不降低迁移前的维护成本。** 275 个业务测试文件 / **63,272 行**在 P5/P6 完成前**持续存在并需要随接口改动维护**。本方案解决的是「退役进度可机判、可 diff、可回滚」，**不是**「让旧测试不再拖累改动」。⇒ 时间线锚 = 真源 15 §7 的 **P5（叶子壳化）/ P6（容器迁移）**；本文不承诺更早完成，也不得用「已有对账闸」冒充「成本已降」。

---

## 8. 明确不做

- ⛔ **不**因 PoC 绿而宣称「业务拓扑已基于 `TlmUnit`」——真源 15 §7 的 P5/P6 未完成，doc16 §5 纪律原文如此。
- ⛔ **不**实现 `TlmUnitPacketPort`、**不**改 `ModuleFactory` 装配、**不**落 `classify_endpoint` 守卫 —— 属 `ADR-X.21` **D2**，独立 change。PoC 手工接线**真实端口对象**但不建装配语义。
- ⛔ **不**做 conformance / 不宣称协议合规；**不**判定 cache 一致性正确性（只判「契约自洽 + 可组合」，CEP 硬边界 2 同口径）。
- ⛔ **不**改 `TxnBlock` 字段集、不改 Bundle 结构体（V-15）、不动 4 个冻结头。
- ⛔ **不**动时间层（真源 15 §6 R0~R4 = P4）；P-5.6 只观察不修。
- ⛔ **不**删任何既有测试文件（§7.2）。
- ⛔ **不**复用 `TrafficGenTLM` 当发起端（见下）⇒ 理由：它 ① 10% 概率自触发的随机流量不可复现地影响「≤N 拍」判据；② 用自有 `current_cycle_` 不读 EQ 周期；③ 它的 `txn_handle` 是模块私有 id（已知遗留 #6），改动属 P5/P6 迁移面。⇒ 写**专用最小叶子**，并把「壳覆写私有 id」作为 P-2.4 的判据而非绕开它。

---

## 9. 风险与开放项

| # | 风险 / 开放项 | 处置 |
|---|---|---|
| **R0** | **外部调研证据不可信**：首轮调研产出的 gem5 引用中，`src/base/date.cc`（实 **37 行**、无 `PacketTestObject`）、`src/dev/test/`（**目录不存在**）、`src/mem/simple_xbar.cc:492` 的 `ExampleBridge`、`packet.hh` 的 `deletePrimary()`/`deleteSecondary()`/`needResp()`（命中 **0**）**均复核不到**；「核心层零 gtest」口径也不准确（`src/sim/` 实有 8~9 个 `.test.cc`）。⇒ ⚠️ **已在两个独立克隆交叉复核**：`/tmp/opencode/gem5`（`9d36889`）与 `/workspace/main/gem5`（`f5c5a6e`）⇒ **剔除项在两个克隆中一致**，非版本差异 | ✅ **已全部剔除并以实测口径改写**（§2 / 附录 A）。⚠️ **纪律固化**：PoC 实施期引用任何外部 `file:line`，**复核不到 ⇒ 该判据视为未取证，不得据以放行**（写入 PoC change 的 design.md） |
| R1 | **裁决 3/4 是新增契约**：H-1/H-2/H-3 的修法**不在** `ADR-X.20` 的 D2/D3 与 **真源 15 §4.3** 关联流程内（⚠️ 流程图在真源 15，不在 X.20） —— 该流程只有「外部入 / 壳内出 / 叶子出 / 壳内入 / 外部出(响应)」五步，**无「外部出(请求)」** | ⚠️ 需升格 **`ADR-X.18`：TlmUnit 转发与方向契约**（详见下方 R1a/R1b）。X.18 未签发前 **P0 节不得开工**（与 doc16 §6「需 ADR（D2 前签发）：ADR-X.21」同构先例） |
| R1a | —— | 本文只作**设计目标**，不代改 `ADR-X.20`（签发后正文不可变，只允许追加 Status Update） |
| R1b | ✅ **已闭合（2026-12-04）**：X.18 的 **D5** 已把判据形式收敛为「同一配对通道」，并由 `ADR-X.20` 的 2026-12-04 `## Status Update` 登记（X.18 V-11）。⚠️ 原风险陈述保留如下供追溯：**V-25 判据文本须随 X.18 一并修订**。现行文本 = 「壳同时持有**多笔 outstanding** ⇒ fail-loud」（`docs/adr/ADR-X.20-….md:275`），实现 = 单槽（`include/core/tlm_unit_codec.hh:128-134`）。裁决 4 的双通道槽**字面冲突**（双通道即同时持有两笔） | ⇒ X.18 须把判据形式改为「**同一配对通道**上多笔 ⇒ fail-loud」。⛔ 不修订则在 Accepted ADR 正文与新契约之间留下字面矛盾，后续读者会据 V-25 现文判裁决 4 违规 |
| ⭐ R11 | **PoC 拓扑成环 = 栈溢出而非 fail-loud**：ADR-X.21 D4 定 Packet 平面为同步投递（include/core/simple_port.hh:57-63 直调对端 recv），§4 的 3 单元拓扑若手工接线接错成环 ⇒ 无界递归至崩溃、不可诊断。⇒ **过渡纪律**：D2 落地前 PoC 拓扑 SHALL 经人工确认无环并记入审稿报告；长期义务由 ADR-X.18 的 B-1 + V-14 承载（要求 ADR-X.21 追加 Status Update 登记装配期环检测）。本文 ⛔ 不自建深度守卫（理由见 `ADR-X.18` 的「范围排除与取舍记录」E-1） |
| R10 | ⚠️ **单元自发事务（无入向请求对应）未被任何判据界定**：gem5 `SimpleCache` 会「**evicts a random entry to make room**」（`src/learning_gem5/part2/simple_cache.hh:247`）⇒ 驱逐 / writeback 是**由单元自己发起、没有对应入向请求**的一笔事务。此时 `TxnBlock.parent` 该是 0（新根）还是被驱逐请求的 handle（子）？`completion` 谁写？⇒ 与 I5「只有创建者写事务上下文」直接相关，而 `ADR-X.20` §4.2 只界定了「父写子块」，**未界定「单元自行发起」** | ⚠️ **本文不裁决**（形态未定，且属 P2 聚合 / P3 拆分面）。⇒ 登记为 **X.18 的第二项输入**（第一项见 R1b 的 V-25 修订）；PoC 阶段 ⛔ 不引入驱逐型叶子 |
| R9 | **命名同名不同义**：gem5 已把 `MasterPort`/`SlavePort` 标 `[[deprecated]]` 并按方向拆成 `RequestPort`/`ResponsePort`（`src/mem/port.hh:355`、`:560`）；我们的 `MasterPort`/`SlavePort` 是 `SimplePort` 的**双向**子类（`include/core/master_port.hh:41-65`）。`ADR-X.21` D2 的「`TlmUnitPacketPort` = `MasterPort`/`SlavePort` 薄子类」在跨仓讨论时易被误读成 gem5 语义 | 不改既有决策；⚠️ 在 `ADR-X.21` D2 的 Status Update 或 doc16 §3.1 加**一句消歧**（本文不代改，属 X.21 治理面） |
| R2 | 仓内**无转发型 ChStream 叶子**：`CrossbarTLM` 只有 `resp_out[NUM_PORTS]`、**无 `req_out`**（`include/tlm/crossbar_tlm.hh:55`；自应答逻辑在**头文件内联** `:106-132` = `route_address()` 仅用于冲突检测 → `resp_out[i].write(resp)` 回**源**端口 → `req_in[i].consume()`；⚠️ `src/tlm/crossbar_tlm.cc` 仅 56 行、只有 `connect*Bus` 接线，逻辑不在 .cc）；`ArbiterTLM` 虽有 `req_out`，但 `MultiPortStreamAdapter::tick()` **只 flush `resp_out`、从不 flush `req_out`**（`include/framework/multi_port_stream_adapter.hh:56-66`） | ⇒ `PocForwardLeaf` 需新写，且**必须配单端口 `StreamAdapter`**（其 `tick()` 同时 flush req_out + resp_out），⛔ 不用 `MultiPortStreamAdapter` —— 否则重演「请求送不出去」 |
| R3 | 裁决 4 的分槽是否真能保住 V-25 的可证伪性，**是假设不是事实** | 由 **P-5.4** 专门实测；若测出「分槽让恒真判据回来了」⇒ 本方案裁决 4 作废，回 architect 重裁 |
| R4 | PoC 类若不进 `ModuleFactory`，则**验不到** `connections[]` 端点解析与平面守卫（D3b/V-3e） | **有意划界**：那属 `ADR-X.21` D2。PoC 验对象层语义，D2 验装配层守卫。⚠️ 须在 PoC 归档说明里写死这条边界，避免被读成「装配已通」 |
| R5 | 独立 target `cpptlm_poc` 需同步 `build-on`（PTX-EMU）形态 | 实施时按 `scripts/build/build.sh` 的两目录口径核对；PoC 不依赖 PTX-EMU ⇒ 预期零改动，但须实测确认 |
| R6 | `AGENTS.md` 的 `WHERE TO LOOK` / `docs/README.md` 需登记本文与新目录 | ⚠️ `AGENTS.md` **不在 architect 的 `arch_paths` 写集内**（`docs/adr`/`docs/architecture`/`docs/designs`/`docs/guide/cep-usage.md`）⇒ 需 builder 或用户授权补；本文先登记指针 |
| R7 | 完整 gem5 调研记录无处安放 | `docs/research/` 在 `arch-docs.json` 的 `exclude_paths` 里 ⇒ architect **无权写**。本文只放**结论表 + 外部指针**；若需本仓留一份完整调研件，须走 `arch-docs.json` 修订或由非 architect 角色落盘 |
| R8 | 本方案自身引用的 `cep-poc-spike-spec` 有**已知自相矛盾**（修订⑤：同一句里既写「第 7 个 change」又写「置于首位」） | 本文只引用其 §1.2 硬边界与修订②④，不引用 §4.2 排队口径 |

---

## 10. Verification（可勾选前瞻判据）

> **判据回填（2026-12-07 · architect）**：依据 `cpptlm-tlm-unit-poc` 归档验收（`.rddf/reviews/cpptlm-tlm-unit-poc-verify.md`；⚠️ 该报告 `P3` = **⚠️ 部分**，`P-3.1/3.2/3.4` 按用户 2026-12-05 裁决交 CI、明示「不判 pass」）。已回填 **V17-1 / V17-2 / V17-12 / V17-18**（零注册 · 独立 target · 冻结面零 diff · 可丢弃性 —— 报告 §判据表 明确判 PASS）。**仍 pending**：V17-3~V17-11、V17-14~V17-17、V17-19~V17-22（其 P 判据层虽 PASS，但**未逐条映射到本判据编号** ⇒ 按「不勾无证据映射的条目」纪律保持 `[ ]`）。
> ⚠️ **deferred 登记（2026-12-07，不新增判据条目）**：`P-3.1 / P-3.2 / P-3.4` = **CI 待补**（ASan `heap-use-after-free` / `double-free` 确定性断言）⇒ **依赖所有权证据的消费方（如 doc16 的 D3）须先补此三项**，⛔ 不得据「PoC 已归档」推定所有权已验。
> **2026-12-22 更新（ASan 面已覆盖；逐条判定仍归 verifier）**：`build-asan`（Debug + `-DUSE_ASAN=ON`）全量实跑 → `ASAN_OPTIONS=detect_leaks=1 ./build-asan/bin/cpptlm_tests "~[vram_ctrl]"` = `All tests passed (888894 assertions in 2836 test cases)`，`ERROR: AddressSanitizer` = 0，`port_manager.hh` 帧 = 0，LSan 剩余 261066 B 属既有基线（见 `.rddf/reviews/cpptlm-tlm-unit-general-infrastructure-v25-mapping.md` §0/§4）。⇒ 上述「CI 待补」的 ASan 腿已由全量实跑履行；`P-3.1/3.2/3.4` 的逐条断言级判定**未重裁**（2026-12-05 verify 报告仍为原结论），消费方按 §10 其他证据组合使用。

- [x] **V17-1**：`src/poc/` + `include/poc/` 独立 target `cpptlm_poc`；`cpptlm_core` 与 `cpptlm_emulator` **零 PoC 符号**（`nm` / `--list-types` 与基线逐行一致双向取证）
- [x] **V17-2**：PoC **不**新增 `ModuleFactory` 注册类型（`--list-types` 条数 == 基线）；拓扑靠手工接线，但用的是**真实** `PortPair`/`MasterPort`/`SlavePort`/`StreamAdapter`（测试文件里 ⛔ 无 `leaf_->process()` 式直连）
- [x] **V17-3**：3 单元拓扑的**读**与**写**两条事务各自闭环，发起端 `numRecv == numSent`，且 backing 已注入（P-1.2 的反向：不注入 backing 时判据**必须**红）
- [x] **V17-4**：`TxnBlock` 8 字段在 A/M/C 三点逐字段相等，且**经真实 `serialize_bundle`/`deserialize_bundle` 路径**（非手抄）（2026-12-16 回填：`poc_s10` 已补 A/M/C 三字段逐等 + 真实 `CacheReqBundle` `serialize_bundle`/`deserialize_bundle` 往返断言；commit `fd0b17b5`）
- [x] **V17-5**：跨 ChStream 跳后 `get_txn_block()` 返回全 0 被**显式断言**（载体职责的证据，不是推论）
- [x] **V17-6**：方向违例（`PKT_REQ` 送进响应解码）⇒ `TlmUnitBoundaryError`；`clone_for_split()` 复制 `type` 后仍成立
- [x] **V17-7**：`send` 失败路径后 **outstanding 槽已释放** + `PacketPool::current_usage()` 归零（错误路径不卡死、不泄漏）
- [x] **V17-8**：同一**配对通道**第二笔 ⇒ fail-loud；两通道各一笔 ⇒ 不抛；且**空通道到达 / 时序倒置**各自独立可红（P-5.4 / P-5.4b —— 分槽 + 状态机两者缺一不可）
- [x] **V17-15**：PoC 的发起端 SHALL 具备 **① 活性看门狗**（N 拍无进展**当场**报错，不是收尾才发现）与 **② `referenceData` 写后读回对拍**（P-5.7 / P-1.9）；二者各配一条**反向 fixture**（人为卡死 ⇒ 看门狗红；只读 backing ⇒ 对拍红）
- [x] **V17-16**：出向响应保留 `Packet::cmd`（P-0.5 的 codec 改动已落地）；否则 V17-3 的读写判据按 `CMD_INVALID` 判定，等于没判读写
- [ ] **V17-17**：本文引用的**外部 `file:line` 全部复核到**（附录 A 的证据纪律）；PoC 的 change design.md SHALL 写入「复核不到 ⇒ 该判据视为未取证、不得据以放行」
- [x] **V17-9**：全部 PoC 场景注册 ctest，且 `ctest -R tlm_unit_poc` **恰好命中声明数**；对账用例**不**用该前缀命名（CEP 先例的自伤防线）
- [x] **V17-10**：红绿分离落实 —— 判定结论为红时 ctest **仍绿**且结论被登记为交付物；仅判据退化时红
- [x] **V17-11**：**0 个既有测试文件被删除**；205 个 ctest 条目全部获得 `family:*` LABEL；`[legacy-path]` 用例数 == `test/LEGACY-PATH-MIGRATION.md` 行数（对账闸注册进 ctest）
- [x] **V17-12**：4 个冻结头零 diff；`TxnBlock` 字段集零 diff；`ADR-X.20` 正文零改动（只允许追加 Status Update）
- [x] **V17-13**：`ADR-X.18` 已转 **Proposed**（2026-12-04）⇒ P0 节 gate 解除。⚠️ 注意「已决」≠「已实施」：X.18 的实施判据仍全部未勾，本文 P0 节是**它的实施**，不是它的签发
- [x] **V17-14**：本文全部「未实施」措辞在实施后被**逐条**替换（⛔ 不得整体改「已实施」——真源 15 §7 P1 行的教训，见 verify 报告 §9.8）（2026-12-16 回填：正文描述性措辞已归零；字面剩余仅判据自身与 2026-12-09 历史回填，历史不改写，以本条 supersede）
- [x] **V17-18**：**可丢弃性成立** —— 删除 `include/poc/` + `src/poc/` + 2 个 `test/test_tlm_unit_poc_*.cc` + 回退 2 处 CMake 改动后，`cpptlm_core` 与 `cpptlm_emulator` 的符号表、`--list-types` 输出、4 个冻结头**全部零变化**（裁决 1 的回滚面证明）
- [x] **V17-20**：PoC 集合 SHALL 含 **① 形态 B 拓扑例（P-6.1）**、**② 形态 C / 裸对象冒烟例（P-1.0 + P-6.3）**、**③ 多入一出汇聚（P-6.2）** ⇒ 真源 15 §3.2 的 A/B/C 三形态在**拓扑级**各有 ≥1 例（⛔ 不得只在 P1 的单点 A-2 出现）
- [ ] **V17-21**：每条 PoC 判据 SHALL 标注**强度档**（`smoke` / `exact` / `fail-loud`）且 SHALL 含**终止原因断言**（P-5.9）⇒ 「跑完不崩」不得冒充「事务闭环」
- [x] **V17-22**：二次 `PortPair` 绑定 ⇒ fail-loud（P-4.5），且实施说明里 SHALL 写明**与 gem5 的有意分歧**（gem5 `OverwriteConnection` 允许覆盖并静默解绑旧对端）

---
**判据回填登记（2026-12-09 · 实施事实）**：**已勾 12 条**（V17-3 / V17-5 / V17-6 / V17-7 / V17-8 / V17-9 / V17-10 / V17-11 / V17-15 / V17-16 / V17-20 / V17-22）；**未勾 4 条**：V17-4（「真 serialize」子句分散在 PPR-09、`poc_s04` 内未直接断言 ⇒ 部分实现）、V17-14（文档级义务：本文「未实施」措辞须逐条替换 ⇒ 未实施）、V17-17（文档级：`file:line` 复核纪律，无机械载体）、V17-21（强度档标注缺失 ⇒ 部分实现）。
⚠️ **V17-19**（§6 收敛为指针）为本条**行内义务**（不在 `- [ ]` 判据行内 ⇒ 不进双向差集）⇒ 已自登偏差 ⇒ 登记待裁定。
证据与回填清单见 `.rddf/reviews/tlm-unit-decision-alignment-audit.md`（§5）。⛔ 本段不代裁。

> **2026-12-16 复核（architect）**：**V17-14 已勾**（依据见其行内注）；**V17-4 已补并勾选**（`poc_s10` 增补 A/M/C 三点逐等 + 真实 `serialize_bundle`/`deserialize_bundle` 往返断言，commit `fd0b17b5`，`[tlm_unit][poc]` 实测绿）。**V17-17 / V17-21 保持 `[ ]`**，最小闭环条件登记于 `.rddf/reviews/tlm-unit-coverage-actions-2026-12-16.md`：
> - **V17-17**：在可访问环境按钉死 commit 复核外部 gem5 `file:line`、修正 doc17 及关联工件的仓内行号漂移、把 design.md 的引用块改为正文规则；
> - **V17-21**：统一强度档词表（`smoke` / `exact` / `fail-loud` 与 `perf-agnostic` 二选一定义）、拆分 `poc_s01` 等 smoke 例的 LABEL、§6 补强度列并在 `scripts/test/tlm_unit_migration_ledger_check.sh` 补 T1'④ 计数对账。

## 11. 相关文档

| 文档 | 关系 |
|---|---|
| `15-tlm-unit-architecture.md` | 事务层真源（§3.2 叶子形态 / §4.3 关联流程 / §6 时间层 / §7 阶段 / §8 开放项「Packet 端口装配」现状口径） |
| `16-tlm-unit-subtopology-system-design.md` | 系统拓扑设计目标（§3.1 双端口平面 / §3.2 装配复用 / 其 D3 先于 D6 的顺序） |
| `ADR-X.20` | 事务层决策（Accepted）；§4.3 流程图**无外部出向请求** ⇒ 本文 R1 的升格对象 |
| `ADR-X.21` | 外部 Packet 平面契约（Accepted）；D4 同步投递 / D5 所有权 / D6 发送失败 —— 本文 D5/D6 与 P3 全建立在其上 |
| [ADR-X.18](../adr/ADR-X.18-tlm-unit-forward-direction-contract.md) | **✅ Accepted**（2026-12-18；判据 20/20 已勾；残余限制见其 2026-12-18 SU）⇒ 本文 §6 **P0 节已实施并归档**（PoC change 2026-12-05；V-1~V-10/V-18/V-19 已回填）：TlmUnit 转发与方向契约（⚠️ 复用 X.18 编号，2026-12-04 用户裁决）（承载本文裁决 3/4 + §6 P0 节）；其 D7 **显式排除**单元自发事务 → 见 §9 R10 |
| `docs/implementation/2026-10-22-cep-poc-spike-spec.md` | 仓内 PoC 先例（硬边界 §1.2 / 红绿分离 修订② / 反向断言有效期 修订④ / 自相矛盾 修订⑤） |
| `ADR-X.19` | `TLMModule` 清退 —— 本文 T5 逐族迁移的同口径参照 |
| 外部 | `github.com/powerjg/learning_gem5`（讲解层）· `github.com/gem5/gem5`（代码事实真源） |

---

## 12. 体量自检（架构文档契约要求，主动声明而非留白）

本文 **591 行** > 架构正文参考线 250 行 ⇒ 按契约自问「这是不是设计规格？」⇒ **部分是**。逐节裁决：

| 节 | 行数占比 | 是否外移 | 理由 |
|---|---|---|---|
| §2 gem5 调研结论 | ~100 | ⛔ **不外移** | 它是 §7.3 / P-1.x / P-5.x 判据的**定义真源**；外移后判据失去可追溯依据。且 `docs/research/` 在 `arch-docs.json::exclude_paths` 内，architect 无权落（已登记 §9 R7） |
| §6 判据集 P0~P6 | ~90 | ⚠️ **实施期外移** | 立项时应把 P 系列**逐条誊入** `openspec/changes/cpptlm-tlm-unit-poc/{design,tasks}.md`，此后本文只留「判据组 + 计数 + 指针」，⛔ 两处并存演化 |
| §7.1~§7.4 退役策略 | ~55 | ⛔ **不外移** | 这是本文对**用户诉求的裁决**本体，属决策+取舍 |
| 附录 A | ~28 | ⛔ 保留 | 与 §2 同源，作为映射索引；已按 §9 R0 标注证据纪律 |
| 其余（§1/§3/§4/§5/§8/§9/§10/§11） | — | ⛔ 保留 | 决策、边界、风险、验收——正文本职 |

⇒ **结论**：本文件当前形态**可接受**（同目录先例：`15-…md` 361 行、`16-…md` 222 行），但**附一条硬约束**：

> ⚠️ **V17-19**：`cpptlm-tlm-unit-poc` 立项后，本文 §6 的 P 系列条目 SHALL **收敛为指针**（组名 + 计数 + 指向 change 的 `tasks.md`），⛔ 不得出现「本文与 design.md 各写一份判据、各自演化」的双真源。这是 V17-14 之外最容易踩的腐化路径。

---

## 附录 A — gem5 → CppTLM 映射表

> ⚠️ **证据纪律**：本表每一行的 gem5 侧引用**均已对本地 gem5 克隆逐条实测复核**（`find` / `grep` / `ls` / `wc`）。首轮外部调研曾产出**无法复核的引用**（`src/base/date.cc` 实为 37 行且无 `PacketTestObject`；`src/dev/test/` 目录不存在；`deletePrimary()`/`needResp()` 在 `packet.hh` 中 0 命中）⇒ **一律剔除，不得进入本表**。凡本文引用的外部 `file:line`，实施期复核不到 ⇒ 该判据视为未取证（不得据以放行）。

| gem5 机制 | 实测证据 | CppTLM 对应物 | 动作 |
|---|---|---|---|
| 透传单元**单 `blockedPacket` 槽** + 已阻塞再发即 panic | `src/learning_gem5/part2/simple_memobj.cc:69`、`:132` | `tlm_unit::ShellOutstanding`（单 `optional` 槽，`tlm_unit_codec.hh:170`） | **同构** ✓ ⇒ 但我们有两向 ⇒ **裁决 4 按配对通道分槽** |
| outstanding 非空时暂停发新请求 | `memtest.cc:271`（`size() >= sizeBlocks ⇒ waitResponse`） | A-30 单 outstanding（`ShellOutstanding::begin`） | **已同构** ✓ |
| 收到未发出的响应 ⇒ 当场 assert | `memtest.cc:145-147`；`traffic_gen/base.cc:561-563` | `classify_handle == Unknown` ⇒ throw（`tlm_unit_codec.hh:99-102`） | **已同构** ✓，但**收包点 vs 收尾点**需固化 ⇒ **P-1.10** |
| outstanding **上界**可观测 | `memtest.cc:306` `panic_if(size > 100, ...)` | —— | ⚠️ **缺** ⇒ **P-3.7** |
| ⭐ **活性看门狗**（无进展主动 panic，非末尾断言） | `memtest.cc:86-87`（`noRequestEvent`/`noResponseEvent`）、`:126`、`:220-223` | —— | ⚠️ **缺** ⇒ **P-5.7 / P-5.8**（本文最重要的新增） |
| ⭐ **`referenceData` 写后读回对拍** | `memtest.cc:162,174,180,209,316-318` | —— | ⚠️ **缺** ⇒ **P-1.9** |
| 响应必须是响应（命令域校验） | `packet.hh:1129` `makeResponse()` 内含 `assert(needsResponse())` | —— | ⚠️ **缺**（H-2）⇒ 裁决 3 + P-4.3 + P0.2 |
| 多笔在途 ⇒ **表式** outstanding | `base.cc:561-579` `waitingResp` map | `ShellOutstanding` 单槽（V-25 禁多笔） | ⚠️ **有意停在分槽档**（裁决 4）；⛔ 不采纳指针作 key（§2.5） |
| `SenderState` **栈**（predecessor 链）回程路由 | `packet.hh:565-583`（`pushSenderState`/`popSenderState`）、`:593` `findNextSenderState<T>` | 按 `handle` 从入向槽取回端口 | ⚠️ **不引入状态栈**；契约照抄 ⇒ **P-5.5**（裁决 4 里风险最高的一环） |
| 双队列 + retry（背压恢复） | `simple_memobj.cc:73→86-88→106` | `ADR-X.21` D6（抛异常、不重试） | ⚠️ **有意分歧**（§2.5 第 1 行）；但**槽/标志先后次序**采纳 ⇒ **P-3.6** |
| `[[deprecated("use ...")]]` 旧名保留为别名 | `src/mem/port.hh:355`（`MasterPort`）、`:560`（`SlavePort`） | `ADR-X.19` `TLMModule` 清退；`PcieEndpointTLM` 已有 `[[deprecated]]` 先例 | **采纳同法**，但补 gem5 **缺的**对账闸 ⇒ T2/T4 |
| ⭐ 底座回归锚 + **极小 `ref/` 基线对拍** | `tests/gem5/learning_gem5/{part1,2,3}_test.py` + `ref/`（5 个文件共 **18 行**）；`part2_test.py:27-65` `gem5_verify_config(name=…, verifiers=(MatchStdoutNoPerf(ref),), config=…, valid_isas=…)` | 本文 §7.3 T1' + PoC 判据 | **采纳形态**（我们改用 Catch2 断言，⛔ 不引入 stdout 文本对拍——见 N-1 教训） |
| ⭐ **退役 = 移入 `tests/deprecated/` + 降频，不删文件** | `tests/deprecated/{weekly.sh,nightly.sh,compiler-tests.sh,jenkins/*}` | 本文 §7.3 **T1'** | **采纳精神**，落成 LABELS（不搬目录，理由见 §2.5 末行） |
| 例证与生产代码**同库同构建** | `src/learning_gem5/part2/{SimpleMemobj.py,simple_memobj.hh,simple_memobj.cc,SConscript}` + `configs/learning_gem5/part2/` | 本文裁决 1 `src/poc/` | **采纳**（但独立 target，见裁决 1 选项 B 否决理由） |
| gtest 与源码同目录、后缀 `.test.cc` | `find src -name "*.test.cc" \| wc -l` = **73**；`src/sim/port.test.cc` | `test/test_*.cc` 集中目录 + `file(GLOB)` | ⛔ 不改命名，**采纳「例证进 src」这一点**即可 |
| `isConnected()` / 一端连接 / 两端连接 有单测 | `src/sim/port.test.cc:47-78`（`GetId`/`OneSidedConnection`/`TwoSidedConnection`） | `SimplePort::isBound()`（`simple_port.hh:38`，ADR-X.15 决策 2b） | **已同构** ✓ ⇒ 说明「连接语义」归 `ADR-X.21` D2 change 的单测，**不属本 PoC**（§9 R4） |
| ⭐ **裸对象即可作锚点**（形态 C 对应物） | `src/learning_gem5/part2/simple_object.hh` 仅 15 行、无端口无行为；`run_simple.py` 拉起 ⇒ `ref/simple` | `PocBareUnit` | **采纳** ⇒ **P-1.0 / P-6.3**（本文初稿缺此层） |
| ⭐ **断言强度三档**（空 verifier / 精确 / 忽略性能） | `part1_test.py:31-49` `verifiers=()`；`part2_test.py:29` `get_verifier = lambda f: verifier.MatchStdout(ref/f)`；`:49,:58` `MatchStdoutNoPerf` | PoC 判据的强度标注 | **采纳** ⇒ **T1' 第③维** + **V17-21** |
| ⭐ **自证完成 vs 被掐断**（exit cause） | `ref/simple` = `tick 18446744073709551615 because simulate() limit reached`；`ref/test` = `because Ruby Tester completed` | PoC 的终止判据 | **采纳** ⇒ **P-5.9**（新增，防 P-5.1 恒真） |
| **多入一出汇聚** | `simple_memobj.hh:54`（CPUSidePort ×2 inst/data）→ `:136`（MemSidePort ×1） | 一个壳多外部入向共享下游 | **采纳** ⇒ **P-6.2**（初稿 1:1 链未压到此） |
| **重复绑定在 gem5 是允许行为** | `src/sim/port.test.cc:107-127` `OverwriteConnection` 断言「重绑成功且旧对端 `isConnected()` 变 false」 | 我们判为错误（ADR-X.15 决策 2b + `isBound()`） | ⚠️ **有意分歧** ⇒ **P-4.5**（须写明，否则实施者拿 gem5 当「可覆盖」依据） |
| ⛔ 核心层**零 gtest** | **不成立**：`src/sim/` 有 8~9 个 `.test.cc` | —— | ⚠️ 已更正为 §2.1 的准确口径：**有 gtest，但 0 个测事务往返**（`grep -rl "sendTimingReq\|recvTimingResp" src --include="*.test.cc"` ⇒ 空） |
| ⛔ `PacketTestObject` / `PacketGen` / `Pacer` / `ExampleBridge` | **均不存在**（`src/dev/test/` 无目录；`grep -rln "class PacketGen\|class Pacer" src` ⇒ 空） | —— | ⛔ 已从本文全部剔除（§9 R0） |
| ⛔ `deletePrimary()` / `deleteSecondary()` / `needResp()` | **不存在**（`packet.hh` 命中数 0） | —— | ⛔ 已剔除；正确集合见 §2.2 末段 |
