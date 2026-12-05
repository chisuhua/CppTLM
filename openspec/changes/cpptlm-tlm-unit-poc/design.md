# cpptlm-tlm-unit-poc — Design

> **AC 编号真源** = `proposal.md` 的 `## Acceptance`；本文的判据表是**同一批判据的实施落位视图**（含变异行 + 反向断言 + 有效期），⛔ 不得演化成第二份独立判据真源。
> ⚠️ **2026-12-04 metis 1 轮已收敛**（33 条逐条处置见 `.rddf/improvements/cpptlm-tlm-unit-poc.md` 的「## metis 结论」段）：AC 集合 = **84 条** = `P-x.y`（46 · doc17 §6 1:1，**P-6.2 拆为 P-6.2a / P-6.2b**）+ `AC-X18-V<n>`（8 · `ADR-X.18` 自身 V 落点）+ `AC-POC-<nn>`（8 · 本 change 自有缺口）+ `V17-<n>`（22）。
> ⚠️ **§4 落位表已按 metis 的 5 处修正同步**：① **P-0.3 = `ShellOutstanding` 双槽 + 状态机**（结构判据），**D3b 打标并入 P-0.1**；② P-0.1 的 grep 判据换成 `static_assert` 签名断言；③ P-0.4 的基线**钉死**（⛔ 不用 `merge-base`）+ 路径清单扩到 8 项 + `CORE_SOURCES` 机械判据；④ P-1.10 的机制 = `classify_handle == Unknown`（⛔ 不是 `Late`）；⑤ P-6.2 拆两条（a 恒绿 / b 必红）。

**决策源**：`docs/adr/ADR-X.18-tlm-unit-forward-direction-contract.md`（**Proposed** · oracle 2 轮 + critic 1 轮 · 0 BLOCKER）
**判据真源**：`docs/architecture/17-tlm-unit-poc-verification.md` v0.3 §6（45 条 P 判据）+ §5 裁决 1~6 + §10（V17-1~V17-22）
**架构真源**：`docs/architecture/15-tlm-unit-architecture.md` §3.2 / §4.2 / §4.3（**七步**关联流程）

---

## 1. Context（只记实施形态所需的现状与约束）

### 1.1 现状三条（读码实测，2026-12-04）

| # | 事实 | 位置 | 对本 change 的含义 |
|---|---|---|---|
| **F-1** | `TlmUnit` **无端口成员**；`sendRequest`/`lastResponse` 是探针式 virtual | `include/core/tlm_unit.hh:49-53` | PoC 的端口必须**由 PoC 单元自己持有**（`MasterPort`/`SlavePort` 成员 + 手工 `PortPair`） |
| **F-2** | codec 现有 5 个入口，**出向只有响应** | `include/core/tlm_unit_codec.hh:61/89/109/140/174` | ⇒ 需新增 `encode_external_request`（D3） |
| **F-3** | `ShellOutstanding` = 单 `optional` 槽 | `include/core/tlm_unit_codec.hh:170` | ⇒ 需改双槽 + 状态机（D4） |
| **F-4** | `Packet::reset()` 置 `type = PKT_REQ`；`PacketPool` **复用** Packet | `include/core/packet.hh:249-251` | ⇒ 未显式打标的包**默认长得像请求** ⇒ D3b 是正确性前提，不是锦上添花 |
| **F-5** | `clone_for_split()` 复制 `cmd` 与 `type` | `src/core/packet_clone.cc:15-16` | ⇒ 克隆出的响应**继承请求的 `PKT_REQ`** ⇒ D2 单独上 ⇒ 合法响应全被误拒 |
| **F-6** | `SimplePort::send` → 对端 `recv` **同步递归**；`delay_cycles` 不参与 | `include/core/simple_port.hh:57-63` | ⇒ 拓扑**必须无环**（`ADR-X.18` B-1 / 人工确认纪律）；⛔ 不用 `latency` 造时序 |
| **F-7** | `PortPair` 构造**无条件 bind**；`isBound()` 守卫**只在 Step 7c** | `include/core/simple_port.hh:51-54`；`src/core/module_factory.cc:1598` | ⇒ 手工接线**绕过 Step 7c** ⇒ P-4.5 的守卫须**自带**（本 change 决策见 §3.6） |
| **F-8** | `ChStreamTargetPort::recvReq` **内部已 release** `Packet*` | `include/core/chstream_port.hh:72` | ⇒ 壳**不得二次 release**（P-3.3） |
| **F-9** | ⛔ `CrossbarTLM` 无 `req_out`（就地自应答）；⛔ `MultiPortStreamAdapter::tick()` 只 flush `resp_out` | `include/tlm/crossbar_tlm.hh:55`；`include/framework/multi_port_stream_adapter.hh:56-66` | ⇒ 仓内**无转发型 ChStream 叶子** ⇒ `PocForwardLeaf` 必须**新写**且**必须配单端口 `StreamAdapter`** |
| **F-10** | `MemoryTLM` 已用 `from_block(to_block(req), resp)`；无 backing 时写 `0xDEADBEEF`；`set_backing_view()` 注入真 backing | `include/tlm/memory_tlm.hh:249,292,117` | ⇒ 接收侧叶子可薄封装 `MemoryTLM`；⚠️ **必须注入 backing**，否则读判据失去判别力（P-1.2） |
| **F-11** | `TrafficGenTLM` 写**模块私有**小 handle（`issued_+1`）+ 10% 随机触发 | `include/tlm/traffic_gen_tlm.hh:408,351-375` | ⇒ **不复用**它当发起端；专用最小叶子 + **壳覆写私有 id** 作为 P-2.4 的判据（I3 最佳演示） |
| **F-12** | `src/CMakeLists.txt:175` 唯一 `add_library(cpptlm_core STATIC ${CORE_SOURCES})`；`:192` `cpptlm_emulator SHARED` | 同左 | ⇒ PoC 源**绝不进 `CORE_SOURCES`** |
| **F-13** | `test/CMakeLists.txt:6` `file(GLOB "test_*.cc")`；`:24` 单 target `cpptlm_tests` | 同左 | ⇒ 新测试文件**自动收录**；但 **ctest 需显式注册** |
| **F-14** | ⭐ `StreamAdapter` 持有 4 个端口指针（`req_out_port_` / `resp_in_port_` / `resp_out_port_` / `req_in_port_`），但 `tick()` **无条件** flush `module_->req_out()` 与 `module_->resp_out()`，且出向口取 `resp_out_port_ ? resp_out_port_ : req_out_port_`（**回落**） | `include/framework/stream_adapter.hh:198-201,216-231`（回落见 `:225`） | ⇒ 转发叶子需**两条** ChStream 链路 ⇒ 核心 adapter 的无条件 flush + 回落会**把响应发到错误的下游口** ⇒ PoC 必须用**方向选择性** adapter（`AC-POC-03`） |
| **F-15** | `OutputStreamAdapter::send()` 在 `!stream_valid_` 时**返 false 不抛**；`SimplePort::send` 在 `pair == nullptr` 时**返 false 不崩** | `include/framework/stream_adapter.hh:136-138`；`include/core/simple_port.hh:57-63` | ⇒ `send == false` 有**两种**来源（空转 vs 不可投递）⇒ `AC-POC-02`（空转不得抛）+ `P-2.3` / `P-4.4`（构造必须互斥） |
| **F-16** | `SimObject::add_child()` **会** `set_parent`；`SimModule::addInternalInstance()` **不**设 parent | `include/core/sim_object.hh:199-202`；`include/core/sim_module.hh:237-243` | ⇒ PoC 拓扑**必须**用 `add_child()` 建立 parent 链，否则 `unitName()` 无路径 ⇒ `P-4.1` 不可构造 |
| **F-17** | `SimplePort` **无 name 字段**；`CacheReqBundle` 有 `is_write` 而 `CacheRespBundle` **无** | `include/core/simple_port.hh:13-43`；`include/bundles/cache_bundles_tlm.hh:50` vs `:78` | ⇒ 端口名由 PoC 侧提供（`AC-POC-04`）；`cmd` 的来源 = 壳在入向请求时记住（`P-0.5` 的来源契约） |

### 1.2 三形态（真源 15 §3.2）

| 形态 | 定义 | 本 change 的载体 |
|---|---|---|
| **A** | 壳包 ChStream 叶子（双平面） | `PocTrafficGenUnit` / `PocPassthroughUnit` / `PocMemoryUnit`（主拓扑） |
| **B** | `TlmUnit` 自身实现 Packet 端口（**无 ChStream 叶子**） | `PocPacketUnit`（替换透传端，P-6.1） |
| **C** | 纯壳（无端口无叶子） | `PocBareUnit`（P-1.0 + P-6.3，**同一例**） |

### 1.3 拓扑（主链 = 形态 A）

```
        ┌── PocTrafficGenUnit ──┐   ┌── PocPassthroughUnit ──┐   ┌── PocMemoryUnit ──┐
 外部    │  Packet 端口 (req/resp)│   │  Packet 端口 (req/resp) │   │  Packet 端口        │
 Packet  └───────┬──────▲────────┘   └─────┬──────────▲───────┘   └──────┬─────▲───────┘
 平面(同步)      │Bundle│Bundle             │Bundle    │Bundle            │     │
         ┌───────▼──────┴────────┐   ┌─────▼──────────┴───────┐   ┌──────▼─────┴───────┐
 壳内    │ PocTrafficGenLeaf     │   │ PocForwardLeaf         │   │ PocMemoryLeaf       │
 ChStream│  : ChStreamModuleBase │   │  : ChStreamModuleBase  │   │  : ChStreamModuleBase│
 (一拍一跳)│ req_out / resp_in     │   │ req_in/req_out/        │   │ req_in / resp_out   │
         └───────────────────────┘   │ resp_in/resp_out       │   └─────────────────────┘
                                     └────────────────────────┘
```

⚠️ **装配纪律**：`PocForwardLeaf` 的 **req_out / resp_out 必须用单端口 `StreamAdapter`**（⛔ 不用 `MultiPortStreamAdapter` —— 它的 `tick()` 从不 flush `req_out`，见 F-9）。
⚠️ **无环纪律**（`ADR-X.18` B-1）：Packet 平面是**同步递归**投递 ⇒ 拓扑**必须人工确认无环**（A→M→C→M→A 是**有向无环**的：请求向下、响应向上）⇒ 确认结论记入审稿报告。

---

## 2. Goals / Non-Goals

### Goals

1. 让 `ADR-X.18` D1~D8 **从「已决」变成「已实施」**，并用**拓扑级证据**证明（doc17 §3 的 Q1~Q3）。
2. 把 doc17 §6 的 **45 条 P 判据**变成**可执行 + 可证伪**的测试（每条含变异 / 反向断言 / 红绿归属）。
3. 落地**独立 target** `cpptlm_poc`，**零生产污染 + 可丢弃**（删目录 + 回退 2 处 CMake ⇒ 生产库与 ABI 零变化）。
4. 落实**红绿分离**：判定结论为红 ⇒ ctest 仍绿且结论登记为交付物。

### Non-Goals

- ⛔ `ADR-X.21` D2 全部（装配面）· ⛔ 时间层（真源 15 §6 P4）· ⛔ 单元自发事务（X.18 D7）· ⛔ `SenderState` · ⛔ 多笔并行在途 · ⛔ 协议正确性 / 性能 / conformance · ⛔ 删既有测试文件 · ⛔ 改 `TxnBlock` / Bundle / 4 冻结头。

---

## 3. Decisions（实施形态的关键选择）

### 3.1 落点与独立 target（doc17 裁决 1 · 不可省略的四条配套约束）

| 约束 | 内容 | 强制手段 |
|---|---|---|
| 1 | ⛔ PoC 类**不进 `ModuleFactory`** ⇒ `--list-types` 基线**逐行一致** | `nm` + `--list-types` 双向取证（V17-1 / V17-2） |
| 2 | ⛔ PoC 头**不进任何生产 include 路径** ⇒ `cpptlm_core` / `cpptlm_emulator` **不**链 `cpptlm_poc` | `target_include_directories(cpptlm_poc PUBLIC ${CMAKE_SOURCE_DIR}/include)` + 单向 `target_link_libraries(cpptlm_poc PUBLIC cpptlm_core)` |
| 3 | ⛔ **零冻结面改动**（`ADR-DGPU-08` §2.4 的 4 头） | `git diff --name-only "$BASELINE" -- <4 头>` 输出为空（⛔ 禁 `git diff HEAD`） |
| 4 | ✅ 允许**复用**既有生产对象（`MemoryTLM` / `StreamAdapter` / `PortPair` / `PacketPool`）—— **使用 ≠ 注册** | 判据：无 `REGISTER_*` 调用 |

```cmake
# src/poc/CMakeLists.txt —— 三条硬约束（缺一即退回「污染形态」）
add_library(cpptlm_poc STATIC poc_topology.cc)
target_include_directories(cpptlm_poc PUBLIC ${CMAKE_SOURCE_DIR}/include)   # 复用生产头
target_link_libraries(cpptlm_poc PUBLIC cpptlm_core)                        # 使用，不被使用
# ⛔ 绝不在 cpptlm_core / cpptlm_emulator 上加 target_link_libraries(... cpptlm_poc)
```

⚠️ **可丢弃性自检**（V17-18）：`rm -rf include/poc src/poc` + 删 2 个 `test/test_tlm_unit_poc_*.cc` + 回退 2 处 CMake 改动 ⇒ 生产库与 ABI 零变化。⛔ 做不到即说明约束被破坏。

⚠️ **方向选择性 adapter（`AC-POC-03` · **前提被实施证伪**）**：原假设「`PocForwardLeaf` 需**两条** ChStream 链路 ⇒ 必须写 `poc_forward_adapter`」。**实测结论**：`ChStreamLink` 把**壳侧** `req_out/resp_out` 与**叶侧** `req_in/resp_in` **全部**绑到**同一条** 4 端口链路上，生产 `StreamAdapter` 的 4 accessor（`req_in/req_out/resp_in/resp_out`）即可承载转发叶子的双向搬运 ⇒ **无需** `poc_forward_adapter`，也⛔ 不改核心 `StreamAdapter`。判据收敛为「方向分派正确 + 每方向每拍一次 flush」。

### 3.2 codec 改动面（`ADR-X.18` D2 / D3 / D3b / D8 + P-0.5）

| 改动 | 形态 | 同批约束 |
|---|---|---|
| **D2 入向双向校验** | `decode_external_request` 校验 `isRequest()`；`decode_external_response` 校验 `isResponse()`。⚠️ **校验顺序 = payload 存在性 → 方向类别（四值分派）→ 身份**；违例 ⇒ `TlmUnitBoundaryError(unit_name, "...type=<名>...")`，消息含**单元装配路径** + **实际 type 值** | ⛔ **必须与 D3b 同批** |
| **D2 末段 · 四值分派** | `PKT_CREDIT_RETURN` / `PKT_STREAM_DATA` ⇒ 报「**非事务类型包（type=<名>）**」，⛔ **不得**落进「请求缺失 payload」那条**误导性**消息（`packet.hh:245` 的 `if (payload && !isCredit())` 说明 credit 包**本就有意不带 payload**） | 与 D2 同体 |
| **D3 出向请求路径** | `encode_external_request(Packet&, const TxnBlock&, const std::string& unit_name)`：置 `pkt.type = PKT_REQ` + `replace_txn_block` + `validate_block`（**3 参** = `validate_block` 需单元装配路径）。⛔ **不得**与 `encode_external_response` 合并为带 `bool` 的单一函数（响应带回声义务、请求带分配义务，合并诱使传错） | — |
| **D3b 出向响应打标** | `encode_external_response` 置 `pkt.type = PKT_RESP`（**既有函数的行为补全**，X.18 显式授权）。⚠️ **出向打标是幂等规范化，⛔ 不得给它加前置校验** | ⛔ **必须与 D2 同批** |
| **P-0.5 `cmd` 保全** | 出向响应 SHALL **保留 `Packet::cmd`**（读事务 `CMD_READ` / 写事务 `CMD_WRITE`），⛔ 不得是 `CMD_INVALID`。⚠️ `ADR-X.18` **D1 明文不裁**本项 ⇒ 由本 change 承接 | — |
| **D8 `send == false`** | 边界上 `send == false` **只有「不可投递」一种含义** ⇒ 抛 + **释放通道槽**；⛔ **不得**引入「false = 稍后可重试」的路径（⛔ 不得复用 `CreditStream::send` 的 false 语义） | 与 D4 的槽释放同体 |

### 3.3 `ShellOutstanding` 双通道 + 状态机（`ADR-X.18` D4）

**槽结构**：`REQ`（E1 arm / E2 或 E4 解）· `RSP`（E3 arm / E4 解）。两槽在**同一条壳↔叶跳**上，各态 ∈ {`idle`, `awaiting(H)`}。

| 事件 | 违例前置（⇒ throw） | 动作 | 迁移 |
|---|---|---|---|
| **E1** 壳→叶下发请求 | `REQ != idle` | `encode_shell_request` | `REQ: idle → awaiting(H)` |
| **E2** 叶→壳回交**转发请求** | `REQ != awaiting`；或回声不符；或 `RSP` 是唯一 awaiting 通道（腿错） | `encode_external_request` | `REQ: awaiting → idle` |
| **E3** 壳→叶上交下游响应 | `RSP != idle`；或 `decode_external_response` 拒 | 交给叶子 | `RSP: idle → awaiting(H)` |
| **E4** 叶→壳回交**响应** | 当前配对周期内**无任一**通道 awaiting；或回声不匹配任何 awaiting 通道；或回声为 0 且两条通道同时 awaiting（**歧义**） | `encode_external_response` + **D3b 打标** | 回声匹配上的那条 `awaiting → idle` |
| **E5** 外部响应发出 | — | E4 的出向半 | 无（E4 已复位） |

⭐ **腿选择 = 回声驱动**（⛔ 禁 recency / 最近 arm / 到达顺序猜测）：
- `CacheReqBundle` 回交 ⇒ **恒解 `REQ`**（`RSP` 不承载请求 ⇒ 无歧义）；
- `CacheRespBundle` 回交 ⇒ 解**回声 handle 匹配的那条 awaiting 通道**（handle 全局唯一 ⇒ 至多一条）；**都不匹配 ⇒ fail-loud**；
- 回声为 **0**（叶子漏写）⇒ **恰有一条** awaiting 时按 I3 覆写语义解它；**两条同时 awaiting ⇒ fail-loud（歧义）**。

⭐ **回声比对全数保留**（V-3c）：每通道单在途 ⇒ 期望 handle 独立已知 ⇒ `handle ∈ {0, expected}` 且 `sibling_index == expected.sibling_index` ⇒ 三条违例是**增量、不是替代**。

⭐ **A→M→C→M→A 快乐路径 8 步通道轨迹**（V-9 的逐事件判据底稿）：
`①A: leaf 产请求 → REQ_A arm(H) → 发出` ｜ `②M: E1 → REQ_M arm(H)` ｜ `③M: E2 回声 H → REQ_M idle → encode_external_request 发下游` ｜ `④C: E1 → REQ_C arm(H)` ｜ `⑤C: E4(RCacheResp, REQ_C 腿合法) 回声 H → encode_external_response + 置 PKT_RESP → REQ_C idle` ｜ `⑥M: E3 isResponse ✓ → RSP_M arm(H)` ｜ `⑦M: E4 回声 H → RSP_M idle → 发回上游` ｜ `⑧A: decode_external_response 通过 → REQ_A idle，闭环`。

⚠️ **端点（发起方 A）的 arm/解**：`REQ` 的 arm = E1（作为转发者收外部请求）**或** D3 出向路径（自己产生请求）；A 的**外部入向响应解 `REQ`** 属**外部平面配对**（靠 `TxnBlock.handle` 查 tracker）⇒ **不经 E1~E4** ⇒ V-9 逐事件验证时，端点这两步 SHALL 按 tracker 配对判定，⛔ 不得套用腿选择规则。

### 3.4 转发者身份禁令（`ADR-X.18` D6）

- ⛔ 不得改写 `TxnBlock` 除 `handle` 外的 **7 字段**（`parent`/`sibling_index`/`sibling_total`/`completion`/`type_id`/`len`/`flags`）；
- SHALL 仍调 `validate_block`（**校验但不修正** —— ⛔ 不得把非法值就地改合法）；
- ⛔ 不得为转发的请求**另分新 handle**；
- `completion = REASSEMBLE/AGGREGATE` 的块（上游父写的）**原样透传**，⛔ 不得因「我不聚合」改成 `NONE`（P-1.6 / V-6 的判据）。

### 3.5 错误路径的槽释放（`ADR-X.18` B-6）

- **send 失败** ⇒ 抛前 SHALL **释放已占通道槽**回 `idle`（否则后续永久 fail-loud = 卡死）；
- ⚠️ 与「**回声违例**后槽保持占用」**刻意不同**：send 失败 = 本笔作废、通道可复用；回声违例 = 配对已不可信，⛔ 不得自动复位（fail-loud 即终态，需上层显式 `reset()`）。

### 3.6 P-4.5 的二选一（**本 change 显式决策**）

> **决策 = PoC 侧加本地接线守卫；⛔ 不改核心 `PortPair`。**

| 理由 | 内容 |
|---|---|
| ① 风险面 | 核心 `PortPair` 构造即**无条件 bind**（F-7）⇒ 改它须先**全量回归**确认仓内无既有「静默二次绑定」依赖 ⇒ 风险面远超 PoC |
| ② 归属 | 核心语义属**装配面** ⇒ 归 `ADR-X.21` 族；`ADR-X.18` Metadata 已明文把 P-4.5 **排除出其范围** |
| ③ 可丢弃性 | 守卫随 `include/poc/` 目录一起删除 ⇒ **零生产影响**（裁决 1 的可丢弃性要求） |

⚠️ **必须登记与 gem5 的有意分歧**：gem5 `Port::bind` **允许覆盖**并静默解绑旧对端（`src/sim/port.test.cc:107-127` 的 `OverwriteConnection` 正是断言这个行为）⇒ 我们把二次绑定判为**错误** ⇒ ⛔ 实施者不得拿 gem5 当「可以覆盖」的依据（V17-22）。
⚠️ **遗留**：核心 `PortPair` 的二次绑定语义**仍待独立 change** ⇒ 本 change **不代为裁决**。

### 3.7 红绿分离（doc17 裁决 6 · 照抄 CEP 先例修订②）

| 情形 | ctest | 语义 |
|---|:---:|---|
| **判据实现退化**（恒真 / 漏检 / 反向断言不红） | 🔴 **红** | **缺陷**，必须修 |
| **判定结论为红**（实测发现某契约确实不成立） | 🟢 **仍绿** | **这就是 PoC 的交付物**，须登记 |

⇒ 实现纪律：**每条用例的注释必须写明它属于哪一面**；「结论为红」的用例 SHALL **同时**报告结论（打印 + 登记文件），⛔ 不得把结论吞掉。
⇒ **登记载体与格式**（`AC-POC-05`）：结论登记到**固定路径**的结论文件，格式 `[x][VERDICT] <case> = <PASS|FAIL> UNTIL=<token>`（抄 `test/test_cep_poc_spike_verification.cc:14-16`）⇒ 对账用例读该文件并断言「结论**已被登记**」。⚠️ 缺载体 ⇒ 「登记」二字不可机判。
⇒ **P-6.2 拆两条**（一个 Catch2 `TEST_CASE` 只有一个退出码 ⇒ 两义不可同体）：**P-6.2a** = 歧义探针 · **恒绿**（检出歧义 ⇒ 登记 `POC_VERDICT=multi_inbound_ambiguous`）；**P-6.2b** = 删歧义检测 ⇒ **P-6.2a 必红**。
⇒ **反向断言 SHALL 写有效期**（CEP 修订④）：P-5.5 / P-5.8 的有效期 = **单入向 + 单 outstanding**；引入聚合或第 2 个外部入向端口前 SHALL 重设。

### 3.8 外部证据纪律（V17-17）

> **PoC 的 `design.md` SHALL 写入**：「引用任何外部 `file:line`，**复核不到 ⇒ 该判据视为未取证，不得据以放行**。」

（gem5 侧的可复核点见 doc17 附录 A；`ref/simple` 与 `ref/test` 的 exit cause 差异是 P-5.9 的直接依据。）

---

## 4. 判据落位表（**84 条** AC → 用例组 / 变异行 / 反向断言 / 有效期）

> ⚠️ **AC 编号 = doc17 §6 的 P 编号**（1:1）。本表是**实施落位视图**（哪条 AC 落在哪个 `TEST_CASE`、变异改哪一行、反向断言是什么、有效期到何时），**不是新的判据真源** —— 判据文本以 `proposal.md` 的 `## Acceptance` 为准。

### P0 / P0b — 前置 + 冒烟（7 条）

| AC | 落点（`TEST_CASE` 组） | 变异行（改哪一行 ⇒ 哪条红） | 反向断言 | 有效期 |
|---|---|---|---|---|
| **P-0.1** | `codec_outward` | `encode_external_request` 并入 `encode_external_response(..., bool)` ⇒ 编译失败 | `static_assert(std::is_same_v<decltype(&tlm_unit::encode_external_request), void(*)(Packet&, const TxnBlock&)>)` + `grep -rn "encode_external_request(.*bool" 无命中` + `grep -c "encode_external_request" include/core/tlm_unit_codec.hh` == 2；**并** `encode_external_response` 出向打标 `PKT_RESP`（`clone_for_split` 后仍成立） | 永久（与 P-0.2 同批） |
| **P-0.2** | `codec_direction` | 删 `decode_external_request` / `decode_external_response` 的方向断言；把四值分派并入「缺失 payload」分支 | `PKT_REQ` 进请求解码不抛；`PKT_RESP` 进响应解码不抛；**不带 payload 的 credit 包** ⇒ 消息分类为「非事务类型包」 | 永久（与 P-0.1 同批） |
| **P-0.3** | `channel_slots`（结构性） | 把两槽合并回单 `optional` ⇒ 第二槽 arm 即抛 | 同一壳可同时持有 `REQ awaiting(H1) ∧ RSP awaiting(H2)`（**不抛**） | 永久 |
| **P-0.4** | `scope_guards`（`git diff --name-only "$BASELINE" -- <8 paths>`） | —（守卫本身） | `run_git` 失败 ⇒ **抛异常**；`grep -rn "poc/" src/CMakeLists.txt` 无命中（PoC 源不进 `CORE_SOURCES`） | 基线**钉死**为常量 commit（照 `test_cep_module_factory_seam.cc:45`）；env 仅调试覆盖；⛔ 禁 `merge-base` / `git diff HEAD` |
| **P-0.5** | `codec_outward` | 出向打包时 `pkt.cmd = CMD_INVALID` | 读事务响应 `cmd == CMD_READ` ∧ 写事务响应 `cmd == CMD_WRITE`；**来源** = 壳在入向请求时记住并还原 | 永久 |
| **P-1.0** | `smoke_bare_unit` | 删 `TlmUnit::tick()` 里的 `on_tick()` 调用 | 3 个裸单元挂 1 个裸壳父单元下（`add_child` 建 parent 链）：跑 **8 拍** ⇒ 3 个子单元 `onTickCalls()` 各 == 8、父自身 == 8（**②即 P-6.3**） | 永久 |

### P1 — 拓扑可达 + 事务闭环（10 条）

| AC | 落点 | 变异行 | 反向断言 | 有效期 |
|---|---|---|---|---|
| **P-1.1** | `topology_read` / `topology_write` | 删 `PocForwardLeaf` 的转发调用 | `numRecv == numSent`；⛔ 不得只断言「最终有响应」 | 永久 |
| **P-1.2** | `topology_read` | 不调用 `set_backing_view()` | 读到 `0xDEADBEEF` ⇒ **必红** | 永久 |
| **P-1.3** | `topology_write` | backing 设为只读 | 同地址读回 == 写入值 | 永久 |
| **P-1.4** | `identity_points` | 中间单元重新 `allocate_handle()` | `handle` 三点**逐位**相等且 == 发起分配值 | 永久 |
| **P-1.5** | `identity_points` | M 把 `completion` 归零 | 8 字段三点**逐字段**相等 | 永久 |
| **P-1.6** | `identity_points` | M 把 `parent` 写成自身 handle | `parent` 恒 0 | 永久 |
| **P-1.7** | `identity_points` | **改注册表分配顺序** 或 **让 M 侧硬编码 `type_id`** | 三点 `type_id` 一致且 == 注册表查得值 | ⛔ **变异不得写「硬编码 42」** |
| **P-1.8** | `codec_outward` | 打包响应时重置 `cmd` | 读事务 `cmd==CMD_READ ∧ type==PKT_REQ`；响应 `cmd==CMD_READ ∧ type==PKT_RESP` | 永久 |
| **P-1.9** | `topology_write` + `topology_read` | backing 只读（写不落） | `referenceData[addr]` 逐字节比对 | 永久 |
| **P-1.10** | `error_unexpected_response` | 让 C 回一个**本端从未发出**的 handle（`handle >= next_issued()` ⇒ `classify_handle == Unknown`） | 在**收包点**抛；⚠️ **合法迟到（`Late`）不属本条**（归 P-4.2）；「同一 handle 回两次」归 **AC-X18-V8** | 永久 |

### P2 — 真实 ChStream 搬运（4 条）

| AC | 落点 | 变异行 | 反向断言 | 有效期 |
|---|---|---|---|---|
| **P-2.1** | `identity_points` | 把 `serialize_bundle` 的长度判据改严（`len < sizeof+1`）⇒ `send` 返 false | 测试文件里 ⛔ 无 `leaf_->process(bundle)`；失败必须被 P-2.3 抓到 | 永久 |
| **P-2.2** | `extension_lifetime` | 在 `OutputStreamAdapter::send()` 里、`port->send(pkt)` **之前**补 `replace_txn_block(*pkt->payload, <原 block>)` | 跨 ChStream 跳后 `get_txn_block()` 返回**全 0**（**观测点** = 对端 `process_request_input` 内部、release 之前、⛔ 不缓存 `Packet*` 跨拍） | ⚠️ **只判否定面**；肯定面由 P-1.4/P-1.5 承载。⛔ 变异不红 ⇒ 判 PoC 缺陷 |
| **P-2.3** | `error_send_failure` | 去掉 `check_send_result` ⇒ 事务静默蒸发 | **构造只取「payload 长度不足」** ⇒ `serialize_bundle` 失败 ⇒ `send` 返 false ⇒ 抛 | 永久 |
| **P-2.4** | `identity_points` | 叶子把响应 Bundle 的 `txn_handle` 写成**不同于 outstanding 的非 0 值** ⇒ 壳在**回声比对点**抛（含 expected/actual） | 叶子写私有小 handle ⇒ 出壳后 == 全局 handle；叶子写 **0（漏写）** ⇒ 覆写后**不抛**（I3） | 永久 |

### P3 — 所有权与生命周期（7 条）

| AC | 落位 | 变异行 | 反向断言 | 有效期 |
|---|---|---|---|---|
| **P-3.1** | `ownership`（`PacketPool::current_usage()`） | — | 成功路径 + 每条失败路径后归零 | ⚠️ 只判「**无本 change 引入的**新增占用」（pool freelist 既有留存单列） |
| **P-3.2** | `ownership` | 出向改成「直接转发同一 `Packet*`」 | 接收方 release 后发送方副本仍可读 | 永久 |
| **P-3.3** | `ownership` | 壳里补一句 `PacketPool::release(pkt)` ⇒ ASan double-free | 壳**不**二次 release | 永久 |
| **P-3.4** | `ownership` | M 侧缓存入站 `Packet*` 跨拍 | M 侧无悬垂引用 | 永久 |
| **P-3.5** | `error_send_failure` | 故意触发一次 `send` 失败后再跑一笔正常事务 | 槽回 `idle` ⇒ 第二笔**不抛** | 永久 |
| **P-3.6** | `error_send_failure` | 把「清槽」挪到「允许下一笔」之后 | 先清槽、再允许下一笔；无半态 | 永久 |
| **P-3.7** | `outstanding_observability` | — | 在途数 == 期望值（⛔ 不只看最终结果） | 永久 |

### P4 — fail-loud 在拓扑里真的响（5 条）

| AC | 落位 | 变异行 | 反向断言 | 有效期 |
|---|---|---|---|---|
| **P-4.1** | `error_missing_identity` | 错误消息只带短名（不带装配路径） | 消息含 `unitName()` 的 `get_parent()` 链 | 永久 |
| **P-4.2** | `error_orphan_vs_late` | 把「不在账本 ⇒ 一律孤儿」 | 合法迟到**不**抛；凭空大 handle 抛 | 永久 |
| **P-4.3** | `codec_direction` | 删 D2 方向断言 | `PKT_REQ` 送进响应解码 ⇒ 抛 | 永久 |
| **P-4.4** | `error_link_down` | 去掉该处 `check_send_result` | **构造只取「端口未 `PortPair` 绑定」** ⇒ `SimplePort::send` 返 false（不崩）⇒ 壳出向路径抛且含单元名；⛔ 不静默丢 | 永久 |
| **P-4.5** | `error_double_bind` | 去掉本地接线守卫 ⇒ 二次绑定静默成功 | 二次 `PortPair` 绑定 ⇒ 当场抛（含单元名 + **PoC 侧具名端口串** `M.req_out`，见 **AC-POC-04**） | 永久；⚠️ **与 gem5 的分歧必须写进实施说明** |

### P5 — tick 驱动与 outstanding（10 条）

| AC | 落位 | 变异行 | 反向断言 | 有效期 |
|---|---|---|---|---|
| **P-5.1** | `topology_read` / `topology_write` | — | ≤N 拍完成（⛔ **不**断言恰好 N 拍） | ⛔ 时间层属 P4 ⇒ 精确周期数**禁止** |
| **P-5.2** | `smoke_bare_unit` + `topology_*` | 删 `on_tick()` 调用 | 各单元 `onTickCalls()` 每拍 +1（跑 8 拍 ⇒ 三点各 == 8） | 永久 |
| **P-5.3** | `topology_idempotence` | 去掉幂等守卫 | M 的 `req_out` 按 `handle` 计的写次数 == 1 | 永久 |
| **P-5.4** | `channel_slots` | 让两通道各一笔也抛 ⇒ 分槽没生效 | 同通道第二笔 ⇒ 抛；两通道各一笔 ⇒ **不**抛 | 永久 |
| **P-5.4b** | `channel_slots` | 删「空通道到达」检查 | 空通道到达 ⇒ 抛；时序倒置 ⇒ 抛 | 永久 |
| **P-5.5** | `channel_slots` | 反向槽记错端口 ⇒ 响应误投 | 响应发回 A 而非误发 C | ⚠️ **单入向内**成立；引入第 2 个外部入向端口前**须重设** |
| **P-5.6** | `observation_only` | — | **不作判据**：登记跑 **8 拍** 后 `TickEvent` 泄漏的**实测计数** + 复现命令 | ⚠️ **观察项**，⛔ 不在 PoC 修（属 P4） |
| **P-5.7** | `watchdog` | — | N 拍无进展 ⇒ **当场** fail-loud；⚠️ **仅在 outstanding 非空期间武装**，清空即撤防 | 永久 |
| **P-5.8** | `watchdog`（反向 fixture） | 人为让 M 不转发 ⇒ 看门狗**必须在 N 拍内报错** | ⛔ 不得表现为「测试跑完、断言才发现空」 | ⚠️ **单笔事务 + 单 outstanding** 内成立；引入聚合后**须重设** |
| **P-5.9** | `termination_cause` | 把发起端收齐条件改坏 ⇒ 事务永不到达 | **自证完成** = `numRecv == numSent ∧ outstanding == 0` 成立；**被掐断** = 到达 **12 拍**上限仍未成立 | 永久 |

### P6 — 形态覆盖与汇聚（**4 条**：P-6.2 拆 a/b）

| AC | 落位 | 变异行 | 反向断言 | 有效期 |
|---|---|---|---|---|
| **P-6.1** | `form_b_topology`（透传端换 `PocPacketUnit`） | — | 可复用集合 = **{P-1.4, P-1.5, P-4.1, P-4.2, P-4.3, P-4.4, V17-4, V17-6}**；⛔ **P-5.4 / P-5.4b / P-5.5 不可复用**（形态 B 无壳↔叶跳） | 永久 |
| **P-6.2a** | `form_multi_inbound`（2 个外部入向共享同一下游） | — | 构造同 handle 从两入向到达 ⇒ 用例断言「**检出歧义**」⇒ **恒绿**；结论以 `POC_VERDICT=multi_inbound_ambiguous` 登记 | 🟢 **恒绿**（结论型） |
| **P-6.2b** | `form_multi_inbound`（与 a 配对） | 删「按 `handle` 反查入向端口」的歧义检测 ⇒ **P-6.2a 必红** | — | 🔴 **必红** |
| **P-6.3** | `smoke_bare_unit` | — | 纯壳 `tick()` 递归正确；**与 P-1.0 同一例不重复实现** | 永久 |

### AC-X18 — `ADR-X.18` 自身 V 判据的落点（8 条）

| AC | 落点 | 变异行 | 反向断言 | 有效期 |
|---|---|---|---|---|
| **AC-X18-V5** | `identity_points` | M 侧再分配一次 handle ⇒ `allocate_handle()` 次数 == 2 | 单链路内 `allocate_handle()` 次数 **== 1**；⛔ 不用字面 handle 值 | 永久 |
| **AC-X18-V6** | `identity_points` | M 侧把 `completion` 归零 | ① 转发前后除 `handle` 外 7 字段逐位相等 ② **合成 fixture** `completion=REASSEMBLE ∧ sibling_total=2 ∧ sibling_index∈{0,1}` 原样透传**不重置** ③ 非法 `completion`（∉{0,1,2}）⇒ **抛**（**校验但不修正**） | 永久 |
| **AC-X18-V7** | `error_send_failure` + `error_echo_violation` | 实现者若在回声违例时也释放槽 ⇒ 后续事务不抛 | ① send 失败 ⇒ 抛且通道回 `idle` ② ⚠️ **回声违例 ⇒ 槽保持占用**（fail-loud 即终态）⇒ 后续事务**必再抛** | 永久 |
| **AC-X18-V8b** | `channel_slots` | 把腿选择改回 recency ⇒ 第一例必红 | 双通道同时 awaiting × 回声 = 匹配 H1 / 匹配 H2 / **0（歧义）** / 不匹配 H3 | 永久 |
| **AC-X18-V9** | `channel_slots`（逐事件） | — | 8 步通道轨迹逐事件验证 + **终态全 `idle`**；嵌套壳下 handle 逐位不变 | 永久 |
| **AC-X18-V10** | `channel_slots`（穷举驱动） | — | `E1~E5 × {idle,awaiting} × {请求腿,响应腿}` **20 例**；⛔ 不得存在「无处置」组合（E5 按 **no-op** 断言） | 永久 |
| **AC-X18-V18** | `codec_direction` | 把四值分派并入「缺失 payload」分支 | **不带 payload** 的 credit 包 ⇒ 抛且消息含「**非事务类型包**」 | 永久 |
| **AC-X18-V19** | `error_send_failure` | 把出向改用信用式流控 | ① `send == false` ⇒ 抛 + 释放槽 ② 实现 **不含**「false = 稍后可重试」的路径 | 永久 |

### AC-POC — 本 change 自有缺口（8 条 · metis 1 轮新发现）

| AC | 落点 | 变异行 | 反向断言 | 有效期 |
|---|---|---|---|---|
| **AC-POC-01** | `codec_direction` | 删 D2 方向断言 | 池里 `acquire()` 出来**未打标**的包（`type == PKT_REQ`）进 `decode_external_response` ⇒ **必抛** | 永久 |
| **AC-POC-02** | `error_send_failure` | 把 `send` 的 false 一律抛 | `!stream_valid_`（空转拍）⇒ **不抛**，`stream_valid_` 保持 false | 永久 |
| **AC-POC-03** | `forward_leaf` | —（前提被证伪：单链路 4 端口即够，无需方向选择性 adapter） | ① `resp_in` 收到的包 `type == PKT_RESP` 且落 `resp_in()`、`req_in` 收到的 `type == PKT_REQ` 且落 `req_in()` ② **每方向每拍只 flush 一次**（tick 后出向 `valid()` 为 false） | 永久（引入第二链路前须重设） |
| **AC-POC-04** | `error_double_bind` | — | 二次绑定 / 未绑定两类错误消息含**单元名 + PoC 侧具名端口串**（如 `M.req_out`） | 永久 |
| **AC-POC-05** | `verification_ledger` | — | 结论登记到**固定路径**文件，格式 `[x][VERDICT] <case> = <PASS\|FAIL> UNTIL=<token>`；对账用例断言「结论**已被登记**」 | 永久 |
| **AC-POC-06** | `mutation_fixtures` | 变异 fixture 未接线 ⇒ 对应用例不红 | 每条 ⭐ AC 有 **≥1 条常驻可执行**的变异 fixture（⛔ 不得「人工改一行再跑」）；`tasks.md` 逐条登记启用方式 | 永久 |
| **AC-POC-07** | `scope_guards` | — | `./build/bin/cpptlm_tests "[tlm_unit]" -r compact` **退出码 == 0**（⛔ 不固化计数） | 永久 |
| **AC-POC-08** | `verification_ledger` | 从 `ctest -N` 实测值反推 N ⇒ 恒真 | N 的真源 = `tasks.md` 的**用例清单**；对账用例从该清单读期望值 | 永久 |

### 结构性判据（V17-1~V17-22，22 条）

| AC | 落点 | 关键判据形态 |
|---|---|---|
| **V17-1** | `scope_guards` | 独立 target + `nm` 双向取证 + `--list-types` 逐行一致 |
| **V17-2** | `scope_guards` | `ModuleFactory` 注册数 == 基线；测试里 ⛔ 无 `leaf_->process()` |
| **V17-3** | `topology_read` / `topology_write` | 读 + 写各自闭环 + `numRecv == numSent` + backing 已注入 |
| **V17-4** | `identity_points` | 8 字段三点相等，**经真实 `serialize_bundle`/`deserialize_bundle`** |
| **V17-5** | `extension_lifetime` | `get_txn_block()` 全 0 被**显式断言** |
| **V17-6** | `codec_direction` | 方向违例抛；**且** `clone_for_split` 复制 `type` 后结论**仍成立** |
| **V17-7** | `error_send_failure` | 槽已释放 + `current_usage()` 归零 |
| **V17-8** | `channel_slots` | 同通道第二笔抛 / 两通道不抛 / 空通道 & 时序倒置各自独立可红 |
| **V17-9** | `verification_ledger` | `ctest -R tlm_unit_poc` **恰好命中声明数**；对账用例 ⛔ 不用该前缀 |
| **V17-10** | `verification_ledger` | 结论红 ⇒ 仍绿 + 登记；仅退化红 |
| **V17-11** | `retirement_ladder` | 0 个既有测试文件被删；LABELS 分层 + `[legacy-path]` 计数 == 清单行数 |
| **V17-12** | `scope_guards` | 4 冻结头 + `TxnBlock` 字段集 + `ADR-X.20` 正文零 diff |
| **V17-13** | `scope_guards` | `ADR-X.18` 状态 == `Proposed`（gate 已解除） |
| **V17-14** | 文档闸（**architect 或经授权的 builder**） | doc17 的「未实施」措辞**逐条**替换（⛔ 不得整体改） |
| **V17-15** | `watchdog` + `topology_write` | 看门狗 + `referenceData` 对拍，**各配一条反向 fixture** |
| **V17-16** | `codec_outward` | 出向响应保留 `Packet::cmd`（P-0.5 已落地） |
| **V17-17** | 文档闸 | 外部 `file:line` 复核纪律写入本文件 §3.8 |
| **V17-18** | `scope_guards` | 可丢弃性：删目录 + 回退 2 处 CMake ⇒ 符号表 / `--list-types` / 4 冻结头零变化 |
| **V17-20** | `form_b_topology` / `smoke_bare_unit` / `form_multi_inbound` | A/B/C 三形态在**拓扑级**各有 ≥1 例 |
| **V17-21** | `verification_ledger` | 每条判据标**强度档**（`smoke`/`exact`/`fail-loud`）+ 终止原因断言（P-5.9） |
| **V17-22** | `error_double_bind` | P-4.5 fail-loud + **与 gem5 的有意分歧**写入实施说明 |

---

## 5. Risks / Trade-offs

| # | 风险 | 缓解 |
|---|---|---|
| **R-1** | **D2 与 D3b 不同批** ⇒ 合法响应继承 `PKT_REQ` ⇒ 快乐路径全红、被误读为「PoC 发现拓扑不通」 | T0/T1 同批 + P-0.3 的变异（删打标必红） |
| **R-2** | **回声驱动选腿实现错** ⇒ 合法交错假阳性抛 | P-5.4 / P-5.4b + `ADR-X.18` V-8b 的四例（双通道 awaiting × 回声 0 / 不匹配） |
| **R-3** | **裁决 4 / D4 分槽让 V-25 退化为恒真** | P-5.4 的双面断言；若测出恒真 ⇒ **D4 作废回 architect 重裁**（X.18 R1） |
| **R-4** | 拓扑**成环** ⇒ 同步递归 ⇒ 栈溢出（不可诊断） | 人工确认无环 + 记入审稿报告；长期义务归 `ADR-X.21` SU（X.18 V-14，已执行） |
| **R-5** | **PoC 类误进 `CORE_SOURCES`** ⇒ 经 `cpptlm_core` 进入交付的 SHARED ABI 库 | 裁决 1 约束 1~4 + V17-1 的 `nm` 双向取证 + V17-18 可丢弃性 |
| **R-6** | **ctest 前缀撞车** ⇒ `ctest -R tlm_unit_poc` 命中数对不上 | 命名一律 `tlm_unit_poc*`；对账用例 ⛔ 不用该前缀（CEP 先例自伤教训） |
| **R-7** | **ASan 既有泄漏** ⇒ 「无泄漏」判据永远红 | 口径：只判「**无本 change 引入的**新增占用」；pool freelist 既有留存**单列**并另立 improvement |
| **R-8** | **反过来说**：PoC 若**正确工作**，可能测出某契约确实不成立 ⇒ 若不分红绿 ⇒ **不可归档** ⇒ KPI slot 卡死 ⇒ 级联阻塞 | 裁决 6 的红绿分离 + 每条用例注释标注归属 |

---

## 6. Migration Plan（实施顺序与回滚）

### 6.1 顺序（不可调）

1. **T0** codec 方向 + 出向请求路径 + `cmd` 保全 + `send` 失败语义（D2/D3/D3b/D8/P-0.5）
2. **T1** `ShellOutstanding` 双通道 + 状态机 + 回声驱动选腿（D4）—— **与 T0 同批**（P-0.2 ⇔ P-0.3）
3. **T2** PoC 落点 + 独立 target `cpptlm_poc`
4. **T3** 三形态叶子 + 拓扑接线器
5. **T4** 判据实现（45 条 + 22 条结构性）
6. **T5** 构建 / 回归 / 文档三闸接线

⚠️ **T0 与 T1 必须同批落地**（X.18 D2 末段 + R4 + V-3 已钉死）⇒ 实际是**一个 commit**。

### 6.2 回滚

- **T0/T1** = **改既有 codec 行为**（新增 1 函数 + 内部结构改造 + 1 处既有函数行为补全 + 2 处断言）⇒ 不可单独 revert 其一半 ⇒ **一个 commit 收口**；
- **T2~T5** = 纯新增（`include/poc/` + `src/poc/` + 2 测试文件 + 2 处 CMake）⇒ 可逐个 revert；
- ⛔ 不改 `TxnBlock` / Bundle 结构体 / 任何既有签名 ⇒ **单 revert 回现状**；
- ⚠️ **Status Update 类是 append-only 文本义务** ⇒ 回滚时需在对应 SU 内标注失效，⛔ 不能靠删提交撤销。

---

## 7. Open Questions（**无** —— 全部已在 `ADR-X.18` / doc17 裁决）

⚠️ 有意留空：本 change 的每个取舍都有**已决载体**（`ADR-X.18` D1~D8 / B-1~B-7 / E-1~E-4 · doc17 裁决 1~6），⛔ 不得在实施期「顺手」引入新的开放问题（那属于 `design_drift` ⇒ 停该 change 的剩余 task 并反馈回 architect）。
