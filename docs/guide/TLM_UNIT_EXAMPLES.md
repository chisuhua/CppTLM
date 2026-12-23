# TlmUnit 典型模块与端到端示例指南

> **版本**: 1.1（2026-12-24；用例计数同步 20→22：新增 2 个 PoC 迁移判据）
> **定位**: 回答「TlmUnit 能搭什么系统、去哪跑、各示例验证什么」—— 参考模块一览 + 端到端场景索引 + 运行命令。契约条文以真源为准，本文只做索引与导读。
> **契约真源**: [`docs/architecture/20-tlm-unit-design-container-infrastructure.md`](../architecture/20-tlm-unit-design-container-infrastructure.md)（§8 验证判据与能力阶梯 V25-1~V25-18）
> **模块开发**: [`TLM_UNIT_DEVELOPER_GUIDE.md`](./TLM_UNIT_DEVELOPER_GUIDE.md)（如何写一个自己的 `TlmUnit` 子类）
> **代码落点**: [`examples/tlm_unit_modules/tlm_unit_typical_modules.hh`](../../examples/tlm_unit_modules/tlm_unit_typical_modules.hh)（8 个参考模块，header-only）· [`test/test_tlm_unit_typical_modules.cc`](../../test/test_tlm_unit_typical_modules.cc)（22 个用例 = 9 端到端场景 + 5 模块级逐字段判别用例 + 2 个 PoC 迁移判据 + 6 个 `RESET-04` 族用例；取数 `grep -c '^TEST_CASE' test/test_tlm_unit_typical_modules.cc` @2026-12-24）

---

## 1. 快速运行

```bash
# 首次（或代码变更后）构建
./build.sh

# 端到端与模块级判别用例（[x25-typical] 标签）
./build/bin/cpptlm_tests "[x25-typical]"

# TlmUnit 全量（含本组 + 解析器/环检测/事务运行时/蓝图/壳试点）
./build/bin/cpptlm_tests "[tlm_unit]"

# P5 真实 IP 经壳试点
./build/bin/cpptlm_tests "[leaf-shell]"

# 生产配置加载（试点壳 / 旧壳示例）
./build/bin/cpptlm_sim configs/tlm_unit_leaf_shell_pilot.json --cycles 1
./build/bin/cpptlm_sim configs/tlm_unit_packet_shell.json --cycles 1
```

- 参考模块是 **header-only** 且**刻意不注册**进生产 `cpptlm_sim` 类型表（`--list-types` 不新增类型）；测试里经 `ModuleFactory::registerModule<...>()` 按需注册。
- 所有场景都由 JSON `ModuleFactory::instantiateAll(...)` 装配，再逐 `tick()` 驱动（各用例带有界 tick watchdog，见场景表「驱动」列）。

---

## 2. 参考模块一览（8 个）

全部在 `examples/tlm_unit_modules/tlm_unit_typical_modules.hh`，命名空间 `tlm_unit_examples`。

| 模块 | 层级 | 端口 | 业务行为 | 对应 V25 |
|---|---|---|---|---|
| `PassThroughUnit` | L0 | 1 Target `pkt_in` + 1 Initiator `pkt_out`（canonical pair） | 无状态直通；构造时注册逻辑边 in→out | V25-11 |
| `TransformUnit` | L0 | 同 `PassThroughUnit` | 请求 `address += 0x10`（响应原样回程） | V25-11 |
| `MemoryUnit` | L0/L2 | 1 Target `pkt_in` | 有状态内存接收：写存 / 读回；未写地址读回全零；`set_response_delay(ticks)` 控制响应拍数（0 = 同 tick 回） | V25-11 |
| `SplitterUnit` | L1 | 1 Target + 2 Initiator（`pkt_out[0]` / `pkt_out[1]`） | 请求按 `address bit0` 分流；多路响应回同一 Target | V25-12 |
| `MergerUnit` | L1 | 2 Target（`pkt_in[0]` / `pkt_in[1]`）+ 1 Initiator | 汇合后按 handle 回正确来源 Target；**同 handle 在途冲突 / 无来源响应当场抛 `TlmUnitBoundaryError`**（并释放包） | V25-12 |
| `CrossbarUnit` | L2 | 2 Target（`pkt_in[0/1]`）+ 2 Initiator（`pkt_out[0/1]`） | 固定优先（先 in0 后 in1）+ `address bit0` 路由；按 handle 回正确上游；同 handle 冲突 fail-loud | V25-13 |
| `SpontaneousCounterUnit` | L2 | 1 Initiator `pkt_out` | tick 驱动**自发**读事务（默认 3 笔，`set_limit` / `completed()`）：`beginSelfTxn` 分配 handle → 响应后 `completeRootTxn` | V25-14 |
| `WriteThenReadUnit` | L1 | 1 Initiator `pkt_out` | 端到端读写事务发生：先写后读并校验读回值；`set_target(addr, value)`、`done()`、`ok()` | V25-16 |

**共同写法**（也是写自己模块的最小样板，详见 `TLM_UNIT_DEVELOPER_GUIDE.md`）：

1. 继承 `TlmUnit`，在构造里 `in_ = declarePacketTargetPort("pkt_in"); out_ = declarePacketInitiatorPort("pkt_out");` 声明端口（canonical 1 参；legacy 用 2 参显式 `PacketDirection`）；
2. mirror 已由 helper 完成（直接构造端口时需 `getPortManager().mirrorExisting{Upstream,Downstream}Port("标签", port.get())`）；
3. 转发型模块 `registerLogicEdge(in, out)` 登记逻辑边（环检测用）；
4. `tick()` 先调 `TlmUnit::tick()`，再 `hasRequest()/drainRequest()/hasResponse()/drainResponse()` 收发并转发。

**测试辅助夹具（3 个，仅在测试文件内定义，不在 examples header）**：

| 夹具 | 形态 | 用途 |
|---|---|---|
| `BankHostUnit` | 空 `TlmUnit` | 作为嵌套组件宿主（bank1/bank2）承载 inline `modules` 与 `connections` |
| `PlainPeerUnit` | 1 Target `pkt_in` | 被动接收端；手动 `recvReq` / `drainRequest` / 回响应，逐字段断言用 |
| `ProbeRequesterUnit` | 1 Initiator `pkt_out` | 手动发起端；`send(req)` / `hasResponse` / `drainResponse`，逐字段断言用 |

---

## 3. 端到端场景（9 个）

全部标签 `[tlm_unit][typical-modules][x25-typical]`。拓扑里 `→` 代表一条 JSON `connections[]` 条目。

| # | 场景 | 拓扑要点 | 驱动 / 关键断言 | V25 | 用例（`test/test_tlm_unit_typical_modules.cc`） |
|---|---|---|---|---|---|
| S1 | L0 最小读写链 | `WriteThenRead → PassThrough / Transform → Memory` | ≤200 tick；`done() && ok()`；两种中继各跑一遍 | V25-11/16 | `ADR25-V25-11/16: L0 透传/变换 + 端到端最小读写链（发生→透传→内存接收）` |
| S2 | L1 分流/汇合链 | `WriteThenRead → Merger.pkt_in[0] → Splitter → Memory` | ≤300 tick；`done() && ok()` | V25-12 | `ADR25-V25-12: L1 分流/汇合模块（requester→merger→splitter→memory）` |
| S3 | L2 多入口并发读写 | `2×WriteThenRead → Crossbar(2×2) → 2×Memory` | ≤400 tick；两路各自 `done() && ok()` | V25-13/17 | `ADR25-V25-13/17: L2 仲裁/交叉开关 + 多入口并发读写拓扑` |
| S4 | L2 有状态服务（自发） | `SpontaneousCounter → Memory` | ≤300 tick 至 `completed() == 3`；`TransactionTracker::ledger_size()` 回基线 | V25-14 | `ADR25-V25-14: L2 有状态服务（tick 驱动自发事务 + 响应收口）` |
| S5 | L3 层次化多 bank（inline） | 2×`BankHostUnit`（各自 inline `pt + mem` + 内部 `connections`）；顶层用全路径连接 `bank1.pt.pkt_in` / `bank2.pt.pkt_in` | ≤600 tick；双路 `done() && ok()` | V25-15/18 | `ADR25-V25-15/18: L3 层次化多 bank（含嵌套 pass-through+memory）端到端` |
| S6 | 延迟响应乱序 | 同 S3 拓扑；`req1 → mem0`（`delay=3`，偶地址 `0x40`）、`req2 → mem1`（`delay=0`，奇地址 `0x41`） | ≤800 tick；两路 `done() && ok()`（响应乱序仍按 handle 归位）；**账本与 `PacketPool` 用量回基线** | V25-17 | `ADR25-V25-17: 多入口并发读写 + 延迟响应乱序（crossbar 按 handle 回正确来源）` |
| S7 | 同 tick 重入投递 | `WriteThenRead → Memory` | `req->tick()` 发写后 `!hasResponse()`；`mem->tick()` 同调用栈内处理后 `hasResponse()` 为真（同步投递到入向队列）；继续至 `done() && ok()` | V25-16 | `ADR25-V25-16: 同 tick 调用栈立即回响应（重入投递）` |
| S8 | 负例：Merger 同 handle 冲突 | `Merger + PlainPeer`（`mg.pkt_out → peer.pkt_in`） | 两个入口各投同 handle 请求 ⇒ `tick()` 抛 `TlmUnitBoundaryError`；清理 peer 队列后 `PacketPool` 加量归零 | V25-12 | `ADR25-V25-12: Merger 同 handle 在途冲突 fail-loud` |
| S9 | 蓝图 + inline 混合多 bank + 递归别名 + 独立 reset | `bank1` 由 `params.template` 蓝图实例化（pt+mem）；`bank2` 同类 inline；顶层 `outputs` 递归别名 `pt.pkt_in → IN1/IN2`；顶层连接 `req1 → bank1.IN1`、`req2 → bank2.IN2` | ≤600 tick；随后 `bank1->reset(hier=true)` ⇒ `bank1` 内 `mem` 的 `localTxnCount()==0`、`bank2` 在途 handle 仍 `hasActiveLocalTxn`；账本回基线 | V25-18 | `ADR25-V25-18: 层次化多 bank（蓝图 bank + 同类 inline bank + 递归别名 + 独立 do_reset）` |

### S1 — L0 最小读写链

```
WriteThenReadUnit(req) --req.pkt_out--> pt.pkt_in  PassThroughUnit / TransformUnit
                                                      |
                                               pt.pkt_out
                                                      |
                                               MemoryUnit(mem).pkt_in
```

- `WriteThenReadUnit` 默认目标 `addr=0x40, value=0xAB`：先写后读，读回值等于写入值才 `ok()`。
- `TransformUnit` 把请求地址整体 `+0x10`，写/读走同一偏移故读回一致。

### S9 — 层次化多 bank（蓝图 + inline 混合）

```
                 ┌─ bank1 (BankHostUnit, params.template=蓝图文件)
                 │    pt(PassThroughUnit) → mem(MemoryUnit)
req1.pkt_out ──→ bank1.IN1   （outputs 别名: internal "pt.pkt_in" → external "IN1"）
                 │
                 ├─ bank2 (BankHostUnit, inline modules/connections)
                 │    pt(PassThroughUnit) → mem(MemoryUnit)
req2.pkt_out ──→ bank2.IN2   （outputs 别名: internal "pt.pkt_in" → external "IN2"）
```

- 蓝图文件由用例写到 `/tmp/opencode/x25_bank_bp.json`（`modules` 含 `pt`/`mem`，`connections` 含 `pt.pkt_out → mem.pkt_in`；不含 `outputs`/`inputs`）。
- 蓝图样例 JSON（`params.template` 指向的文件内容）：

```json
{
  "modules": [
    { "name": "pt",  "type": "PassThroughUnit" },
    { "name": "mem", "type": "MemoryUnit" }
  ],
  "connections": [
    { "src": "pt.pkt_out", "dst": "mem.pkt_in" }
  ]
}
```

- 两种 bank 均跑通后用 `bank1->reset(ResetConfig(/*hier=*/true))` 单独复位 `bank1`：`bank1` 本地表清零，而 `bank2` 经 `beginSelfTxn` 的在途 handle 仍有效（bank 状态独立）。最后清理 tracker（`remove(h1)` / `completeRootTxn(h2)`）确认账本回到基线。

### S8 — Merger 同 handle 冲突（fail-loud 负例）

```
MergerUnit(mg) --mg.pkt_out--> PlainPeerUnit(peer).pkt_in
       ^ pkt_in[0] / pkt_in[1] 各投一笔 handle=7001
```

- 同一 handle 从两个 Target 端口在途到达 ⇒ `mg->tick()` 抛 `TlmUnitBoundaryError`（消息含 `Merger 同 handle 在途冲突`）。
- 异常后冲突请求已释放，排空 peer 队列后 `PacketPool::get().current_usage()` 回到基线。

---

## 4. 模块级逐字段判别用例（支撑 9 个场景）

同一标签 `[x25-typical]`，用 `ProbeRequesterUnit` / `PlainPeerUnit` 手动收发，逐字段核对 type / cmd / address / data / length / handle，且均断言 `PacketPool` 回基线。

| 用例 | 验证点 |
|---|---|
| `ADR25-V25-11: PassThrough 透传 / Transform address += 0x10 逐字段` | 正向逐字段（`Transform` 地址 `0x40→0x50`，其余不变）；反向响应原路回程不被篡改；`handle` 保持 9001；池回基线 |
| `ADR25-V25-11: MemoryUnit 写存/读回逐字节 + 未写地址返回零` | 写后读回逐字节相等；未写地址 `0x48` 读回全零（无串地址）；响应 type/cmd/handle/len 正确；池回基线 |
| `ADR25-V25-12: Splitter 按 address bit0 分流 + 多路响应无串扰` | 偶地址 `0x40` → `pkt_out[0]`、奇地址 `0x41` → `pkt_out[1]`；逆序回响应（p1 先、p0 后）按 handle 正确回到发起方，数据无串扰；池回基线 |
| `ADR25-V25-12: Merger 按 handle 回正确来源 + 汇合回程无串扰` | 两路 `r0`/`r1` → `mg` → `sink`；逆序响应按 handle 回正确来源端口，逐字节数据对应；池回基线 |
| `ADR25-V25-13: Crossbar 按 address 路由 + 按 handle 回正确上游` | 交叉路由：`r0` 发奇数地址 → `p1`、`r1` 发偶数地址 → `p0`；响应按 handle 回到正确上游且数据对应；池回基线 |

判别力证据（代码级变异 M1~M6 实测必红）：见 `.rddf/reviews/cpptlm-tlm-unit-general-infrastructure-v25-mapping.md` §2。

另有 2 个 2026-12-24 从已退役 PoC 测试面迁移到标准 TlmUnit 设计的判据用例（同标签 `[x25-typical]`）：

| 用例 | 验证点 |
|---|---|
| `ADR25-V25-11/16: 3 单元链 8 字段身份逐字段不变（迁移自 PoC P-1.4~P-1.8）` | `ProbeRequesterUnit → PassThroughUnit → PlainPeerUnit` 3 单元链经标准 JSON 装配；`TxnBlock` 8 字段（handle/parent/sibling_index/sibling_total/completion/type_id/len/flags）逐字段不变；type/cmd/address/data 不变；池回基线 |
| `ADR25-V25-11/16: 端到端读写 + 每笔事务只分配一次句柄（迁移自 PoC AC-X18-V5）` | `WriteThenReadUnit → PassThroughUnit → MemoryUnit` 端到端 `done() && ok()`；`TransactionTracker::next_issued()` 增量 == 2（写 + 读各只分配一次，中间单元不另行分配） |

另有 6 个 `RESET-04*` 用例（标签 `[x25-reset]`）：参考模块在途延迟响应 / `WriteThenReadUnit` / `Merger`·`Crossbar` / `SpontaneousCounterUnit` 的 reset 不泄漏、账本与池回基线（`grep -n '^TEST_CASE("RESET-04' test/test_tlm_unit_typical_modules.cc`）。

---

## 5. 真实 IP 经壳试点（P5 · JSON 装配）

TlmUnit 端到端不只典型逻辑模块；真实 ChStream 叶（`CacheTLM`）经生产壳 `TlmUnitPacketShell` 走 Packet 边界的场景在 P5 试点：

| 项 | 内容 |
|---|---|
| 试点配置 | [`configs/tlm_unit_leaf_shell_pilot.json`](../../configs/tlm_unit_leaf_shell_pilot.json)：`TlmUnitPacketShell` 壳 + 单 `CacheTLM` 叶（无 `outputs`、`connections: []`） |
| 旧壳示例 | [`configs/tlm_unit_packet_shell.json`](../../configs/tlm_unit_packet_shell.json)：生产壳 + `MemoryTLM` 叶（已删 `outputs`），保留为可加载回归样本 |
| 测试 | [`test/test_tlm_unit_leaf_shell_pilot.cc`](../../test/test_tlm_unit_leaf_shell_pilot.cc)，标签 `[tlm_unit][leaf-shell]` |
| 关键场景 | `P5 AC-6`：测试内追加对端夹具并经 JSON `connections[]`（`peer.pkt_out → shell.req_in`、`shell.rsp_out → peer.pkt_in`）完成 CacheTLM 写→读往返；`P5 AC-1`：CacheTLM 经壳写→读、多地址、未写读 0、`cmd` 还原、256B 容量正控；`P5 AC-5`：同拍往返 `ticks == 1` / 跨拍在途第二笔被拒；`P5 AC-3/4`：Bundle 不越壳装配守卫负例 |
| 设计 | [`docs/architecture/19-tlm-unit-leaf-shell-pilot-design.md`](../architecture/19-tlm-unit-leaf-shell-pilot-design.md) |

---

## 6. 能力阶梯 ↔ V25 对应

摘自契约真源 §8.2 的对应关系（完整判据条文以 [`docs/architecture/20-...`](../architecture/20-tlm-unit-design-container-infrastructure.md) §8 为准）：

| 级别 | 典型逻辑模块 | 端到端协同示例 | 本文场景 | 对齐判据 |
|---|---|---|---|---|
| L0 单模块 | V25-11 透传/变换模块 | — | 模块级用例（§4） | V25-1, V25-2, V25-11 |
| L1 简单拓扑 | V25-12 分流/汇合模块 | V25-16 最小读写链 | S1, S2, S7, S8 | V25-2, V25-3, V25-12, V25-16 |
| L2 并发事务 | V25-13 仲裁/交叉开关；V25-14 有状态服务 | V25-17 多入口并发读写拓扑 | S3, S4, S6 | V25-4, V25-5, V25-6, V25-13, V25-14, V25-17 |
| L3 层次化系统 | V25-15 层次化多 bank 系统 | V25-18 层次化多 bank 端到端系统 | S5, S9 | V25-7, V25-8, V25-15, V25-18 |
| 横向门禁 | — | — | `[tlm_unit]` 全量 + ASan（见 V25 映射文档） | V25-9, V25-10 |

---

## 7. 文件索引

| 文件 | 内容 |
|---|---|
| [`examples/tlm_unit_modules/tlm_unit_typical_modules.hh`](../../examples/tlm_unit_modules/tlm_unit_typical_modules.hh) | 8 个参考模块 + `make_response_packet` helper（header-only，不注册生产表） |
| [`test/test_tlm_unit_typical_modules.cc`](../../test/test_tlm_unit_typical_modules.cc) | 22 个用例 = 9 个端到端场景 + 5 个模块级判别用例 + 2 个 PoC 迁移判据（`[x25-typical]`）+ 6 个 `RESET-04` 族用例（`[x25-reset]`）；取数 `grep -c '^TEST_CASE' test/test_tlm_unit_typical_modules.cc` @2026-12-24 |
| [`test/test_tlm_unit_leaf_shell_pilot.cc`](../../test/test_tlm_unit_leaf_shell_pilot.cc) | P5 真实 IP 经壳试点（`[leaf-shell]`） |
| [`configs/tlm_unit_leaf_shell_pilot.json`](../../configs/tlm_unit_leaf_shell_pilot.json) · [`configs/tlm_unit_packet_shell.json`](../../configs/tlm_unit_packet_shell.json) | 生产壳配置样本（试点 / 旧壳） |
| [`docs/architecture/20-tlm-unit-design-container-infrastructure.md`](../architecture/20-tlm-unit-design-container-infrastructure.md) | 契约真源（§8 V25 判据与能力阶梯） |
| [`docs/guide/TLM_UNIT_DEVELOPER_GUIDE.md`](./TLM_UNIT_DEVELOPER_GUIDE.md) | 模块开发指南（如何写自己的 TlmUnit 子类） |
| `openspec/changes/archive/2026-12-20-cpptlm-tlm-unit-e2e-scenarios/proposal.md` | 对应 change 提案（AC-1~AC-5） |
