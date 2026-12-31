# CppTLM TlmUnit 事务层架构

> **版本**: 0.5（2026-12-22 状态同步：P1~P5 已实施 / P6 规划中；生产装配已接通）
> **日期**: 2026-12-22
> **状态**: 🟡 **P1 契约层已实施 / P1.5 PoC 已实施 / P2 账本拆分聚合、P3 `TxnBoundary`、P4 时间层 R2/R3 + 同树 EQ 断言已实施 / P5 已实施并归档（2026-12-20）/ 通用基础设施（`ADR-X.25` V25-1~V25-18，含典型模块与端到端场景）已实施并归档 / P6 规划中**（决策源 = `docs/adr/ADR-X.20-tlm-unit-transaction-kernel.md` + `docs/adr/ADR-X.25-tlm-unit-general-infrastructure.md`，**均 Accepted**；生产壳 `TlmUnitPacketShell` 已注册 `ModuleFactory`（`include/modules_cluster.hh:115`））
> **PoC 退役注（2026-12-23）**: 原 P1.5 PoC 目录/测试（`include/poc/` / `src/poc/` / `test/test_tlm_unit_poc_*.cc` / `cpptlm_poc`）已随 change `cpptlm-tlm-unit-retire-poc` 退役；判据已迁移至标准 TlmUnit 测试面（`test_tlm_unit_kernel.cc` / `test_tlm_unit_typical_modules.cc`）。本文中涉及 PoC 文件的下文为历史记述。
> **定位**: 真源 1 的**演进方向**文档。**P1~P5 已落地**（契约/基类/codec + 生产装配与 Packet 平面 + 聚合 / `TxnBoundary` / 时间层 + 流水化叶子壳化试点 + 通用基础设施）；**容器迁移（P6）、Legacy 生产路径清零（D6）仍属 P6 目标形态** ⇒ 既有 ChStream 直连路径在 P6 前继续存在。逐 Phase 状态见 §7 表。
> **关联**: `01-hybrid-architecture-v2.1.md`（分层）、`02-transaction-architecture.md`（交易处理现状）、`06-inter-module-network.md`（Bundle 基线）、`ADR-X.8`（分片标识）、`ADR-X.19`（Legacy 清理 / TLMModule 退役）

---

## 1. 目标与边界

把「单元」统一为一个**事务边界**，并把 `TlmUnit` 定位为**可复用子拓扑的单位**：

- `TlmUnit` 既是**容器**（递归子 `TlmUnit` / `ChStreamModuleBase` 叶子），也是**节点**（作为叶子参与拓扑）。
- **后续所有业务设计都基于 `TlmUnit` 子类的拓扑构成**；可复用子拓扑通过 `TlmUnit` 子类表达与复用。
- `TlmUnit` 的业务子类可以通过**包含子 `TlmUnit` 成员**和 **`ChStreamModuleBase` 成员**来实现业务功能。
- **Bundle 不出 `TlmUnit` 边界**：`ChStreamModuleBase` 的业务子类提供的、可传输 Bundle 类型的 Stream 接口，**必须经 `TlmUnit` 才能和外部对接**（外部只暴露 Packet 端口）。
- `TlmUnit` **隔离 Packet payload 与 Bundle**：Bundle↔payload 的编解码、`type_id`/`len`/`flags` 等元数据、事务身份字段只在 `TlmUnit` 边界 codec 处理。
- `TlmUnit` 层要保证**完整的事务信息**，包括转换成 Bundle、并从 Bundle 转换回来；`TxnBlock`（含 `handle`/`parent`/`sibling_*`/`completion`/`type_id`/`len`/`flags`）**不得丢失或被静默改写**。
- 框架提供**能力**（父/子事务记账、拆分聚合、分片重组）；**是否使用、如何拆分由单元内部逻辑决定**（如 Cache 的 Hit/Miss/Hom 路径）。
- 全局时间由**同一装配树内的** `EventQueue` 推进；ChStream 只做局部时序。
- **事务身份只有一套**：唯一真源（全局 `TransactionTracker`）+ 唯一线上投影（`TxnBlock`）。

**不在本文范围**：RTL beat 级微架构、协议语义、冻结 ABI。

---

## 2. 四层结构

```
┌─ Unit 层 ──────────────────────────────────────────────┐
│ TlmUnit : SimModule                                     │
│   tick() 非 final → 子单元 tick() + on_tick()            │
│   容器：递归子 TlmUnit / ChStreamModuleBase              │
│   叶子：SimModule 壳（内部组合 ChStream 叶子 / 直连）     │
├─ 事务层 ────────────────────────────────────────────────┤
│ TransactionTracker（**全局单例**，键 = 全局 handle）      │
│   parent↔children / 期望子数 / 到达位图 / deadline / 取消 │
│ TxnSplitter（能力）· TxnBoundary（机械拆分/重组，子类型） │
├─ 载荷层 ────────────────────────────────────────────────┤
│ tlm_generic_payload 核心（cmd/addr/data/len）            │
│ TxnBlock{handle,parent,sibling_*,completion,type_id,len} │ ← 唯一载体
│ codec（bytes ↔ Bundle，单元内部）· type_id 注册表         │
├─ 时间层 ────────────────────────────────────────────────┤
│ EventQueue（装配树唯一时钟）                             │
│ 排序键 (fire_time, phase_rank, stable_id, intra_id, seq) │
│ ChStream 局部 cycle 由 tick 派生                         │
└─────────────────────────────────────────────────────────┘
```

---

## 3. Unit 层

### 3.1 基类与 tick

```cpp
class TlmUnit : public SimModule {
public:
    // 不 final：给 TlmUnit 自身子类保留逃生门；PcieEndpointIP 仍派生 SimModule（INV-3 不受影响）
    void tick() override {
        for (auto& [name, child] : internal_factory->getAllInstances())
            if (child) child->tick();
        on_tick();
    }
protected:
    virtual void on_tick() {}   // 叶子/容器自身行为
};
```

### 3.2 叶子的定义与对外交付

`TlmUnit : SimModule` 与 `ChStreamModuleBase : SimObject` 是**兄弟**（非虚菱形）⇒ 业务子类**不是**「同时继承两者」，而是通过**组合**实现：

| 业务子类形态 | 结构 | 适用 |
|---|---|---|
| **A. 壳包 ChStream** | `TlmUnit` 子类**内部包含**一个 `ChStreamModuleBase` 子类成员；Bundle 只到壳内，壳做 Packet↔Bundle 编解码与 `TxnBlock` 保护 | 现有 TLM 叶子（Cache/NIC/…）迁移后形态 |
| **B. Packet 直连** | `TlmUnit` 子类**自身实现 Packet 端口**，可内部再包含子 `TlmUnit` / ChStream 叶子 | 纯事务单元、测试桩、聚合器 |
| **C. 纯壳/容器** | `TlmUnit` 子类**仅 `internal_factory` + 子 TlmUnit 组合**，无端口 | 容器级可复用子拓扑 |

**硬约束**：`ChStreamModuleBase` 的业务子类提供的可传输 Bundle 类型的 Stream 接口，**不得**直接暴露给 `TlmUnit` 外部；对外一律经 `TlmUnit` 的 Packet 端口。这样可保证事务身份（`TxnBlock`）与 payload/Bundle 边界的单一归属。

---

### 3.3 可复用子拓扑单位

`TlmUnit` 是**可复用子拓扑的单位**。由 `TlmUnit` 体系承接「可复用子拓扑」目标（详见 ADR-X.20 D8 与 Status Update）。可复用单元的复用通过以下方式表达（均属于 `TlmUnit` 子类设计）：

- 通过 `internal_factory` 递归装配子 `TlmUnit` / `ChStreamModuleBase` 叶子；
- 通过配置驱动实例化（参数下发到子单元），具体 JSON 装配契约以后续 P5/P6 的迁移设计为准；
- 实例级端口数/复制策略等**仍属开放项**（见 §8）。

> ⚠️ **归属纪律**：可复用子拓扑的**契约细节**（蓝图 JSON 形态、装配步骤、端口绑定、实例级端口数机制、契约闸）**唯一载体 = `16-tlm-unit-subtopology-system-design.md` §3.3/§3.4/§3.8**；本节只声明**定位**（`TlmUnit` = 可复用子拓扑的单位），⛔ 不在此展开、⛔ 两处不得各自演化。

---

## 4. 事务层

### 4.1 唯一真源：全局 `TransactionTracker`

ADR-X.20 D2/D3 裁决：事务身份**只有一个真源** = **全局** `TransactionTracker`（**用户裁决：全局单例，非每单元一个**）。

| 载体 | 装什么 | 落点 |
|---|---|---|
| **真源** | `TxnRecord{ TxnBlock id; arrived_mask; deadline; cancelled; … }` | `include/framework/transaction_tracker.hh` |
| **线上投影** | `TxnBlock`（**唯一 POD**） | `include/core/txn_block.hh`（新建） |

`TransactionTracker` 现状**已具备**（⇒ 非新造轮子）：全局 id 分配器 `next_transaction_id_ = 1` · `parent_child_map_` · `link_transactions` · `set_fragment_info` · `hop_log`。
⚠️ 现状 `TransactionRecord::payload_` 是**裸 payload 指针** ⇒ 跨 `PacketPool::release` ⇒ UAF ⇒ **必须删**（ADR V-18）。

| 维度 | 决策 | 理由 |
|---|---|---|
| **作用域** | **进程级**，但**只允许主 DSO 分配**（**单写者**） | `instance()` 是 header 内函数局部 `static` ⇒ 每 DSO 一份计数器、各自从 1 起 ⇒ 跨 DSO **句柄别名** ⇒ **静默跨事务污染**（比「孤儿」更难查）⇒ 装配期检查；共享库单例方案 = backlog |
| **并发** | **加内部 `std::mutex`**；**API 不得外泄 map 内裸指针**（改值拷贝或 `with_record(handle, fn)` 回调） | ⚠️ **「仿真单线程」不成立**：`DGpuBoard::sim_loop` 在 `std::thread`（`dgpu_board_shell.cc:211`）· ABI 线程注入受 `inject_mu_` 保护 · `PacketPool::get()` 自带 mutex ⇒ 范式取自 `PacketPool`；⚠️ 现状 `get_transaction()` 返回 map 内裸指针 ⇒ 与「完成即删」组合 = UAF |
| **`handle` 上界** | 计数器 **`< 2^62`**，触顶 ⇒ fail-loud（不得回绕） | 避开 CEP 预留段 `kEvictTxnBase = 1ULL << 62`（`stub_cache_endpoint.hh:51`） |
| **聚合判据** | `expected` **不独立存储**，**派生自 `sibling_total`** —— 且**派生自「首个到达的子块」的 `sibling_total``，**同一父的全体子块必须一致，不一致 ⇒ fail-loud**；`arrived_mask` 定宽 `uint64_t` ⇒ `sibling_total > 64` ⇒ fail-loud | 消除双重真值 + 期望值唯一来源（父记录自己的 `sibling_total` 是**父自己的兄弟数**、不是子数 ⇒ 不可用） |
| **生命周期** | 事务**完成且无待收响应**后**真删**条目；三态由**单调水位 `next_issued_`** 判别（`handle < next_issued_` 且不在账本 ⇒ 已完成/过期；`>= next_issued_` ⇒ 未知⇒孤儿） | 迟到响应**不**被误判为「孤儿」+ 账本**有界**（V-19） |
| **`reset_for_testing()`** | **二选一**：**(a)** 账本非空 ⇒ **fail-loud**（拒绝 reset）；**(b)** 引入 epoch，旧 epoch 句柄判为**过期**而非复用 | 现状重置计数器为 1 且清账本（`:296-302`）⇒ 与「不复用」及多卡在途句柄冲突（R16/V-17） |
| **查表复杂度** | **`std::map` ⇒ O(log n)** | 要 O(1) 须换 `unordered_map`；**不得**在文档里写 O(1) |

### 4.2 唯一线上投影：`TxnBlock`

```cpp
// include/core/txn_block.hh —— 唯一身份投影（POD，trivially copyable）
struct TxnBlock {
    uint64_t handle        = 0;  // 全局唯一事务句柄（0 = 未设置 / invalid）
    uint64_t parent        = 0;  // 直接父句柄（0 = 根事务）
    uint8_t  sibling_index = 0;  // 同父下的序号（0-based）
    uint8_t  sibling_total = 0;  // 同父下的总数（0 = 哨兵/非法；真实事务由 ingress/父显式置 >= 1）
    uint8_t  completion    = 0;  // 父侧动作分类：NONE / REASSEMBLE / AGGREGATE
    uint8_t  type_id       = 0;  // 载荷类型（payload_type_registry 分配）
    uint16_t len           = 0;  // payload->data 中有效字节数
    uint8_t  flags         = 0;  // 预留位（Phase 1 恒 0；非 0 ⇒ fail-loud）
};
```

⚠️ **全部字段有默认初始化器** ⇒ `TxnBlock{}` **全 0** ⇒ `handle == 0` 即「未设置」（V-21）。⚠️ `sibling_total` 默认 **0**（不是 1）⇒ 零值块是**哨兵**而非合法事务；真实事务由 ingress/父单元显式置 `sibling_total >= 1`（与 ADR V-21 一致）。

**三个薄载体共用同一 `TxnBlock`**（⚠️ 准确口径 = **同字段集 + 唯一转换对，语义零有损**；**不是**「零转换」—— extension 须继承 `tlm_extension`，Bundle 须扁平 `ch_uint`，两者**不可能**共用内存布局）：

| 载体 | 路径 | 装法 | 为什么 |
|---|---|---|---|
| **payload extension** | 外部 `TlmUnit↔TlmUnit` Packet 跳（**不经** ChStream adapter） | `tlm_extension<TxnBlock>` | 该跳 Packet 不重建 ⇒ extension 存活 |
| **Bundle 扁平字段** | 壳内 `TlmUnit → ChStream 叶子` | 下表映射 | ChStream 边界**重建 Packet**（`OutputStreamAdapter::send` → `PacketPool::acquire()`）⇒ extension 必丢 |
| **账本条目** | 内部 | `TxnRecord::id` | 真源 |

**显式映射表（V-15 机械判据的载体）** —— Bundle 侧字段名**不叫** `handle`（避免与设备句柄混淆），宽度以 `ch_uint` 模板参数为准：

| `TxnBlock` 字段 | 类型 | Bundle 字段名（`Cache*` 族） | Bundle 宽度 | 备注 |
|---|---|---|---|---|
| `handle` | `uint64_t` | **`txn_handle`** | `ch_uint<64>` | ⚠️ **刻意不叫** `transaction_id`（旧名易与协议语义混）；旧字段退役 ⇒ V-16 禁词不含它 |
| `parent` | `uint64_t` | **`parent_handle`** | `ch_uint<64>` | ⚠️ **刻意不叫** `parent_id`（旧名在 V-16 禁词里 ⇒ 映射表与禁词**不得矛盾**） |
| `sibling_index` | `uint8_t` | **`sibling_index`** | `ch_uint<8>` | ⚠️ **刻意不叫** `fragment_id`（旧名 = 拍序号，语义已变 ⇒ 同名两义根因） |
| `sibling_total` | `uint8_t` | **`sibling_total`** | `ch_uint<8>` | 同上 |
| `completion` | `uint8_t` | `completion` | `ch_uint<8>` | **新增**字段 |
| `type_id` | `uint8_t` | `type_id` | `ch_uint<8>` | **新增**字段 |
| `len` | `uint16_t` | **`payload_len`** | `ch_uint<16>` | **新增**字段；⚠️ **与 `size` 是两个不同的量**：`payload_len` = `payload->data` 有效字节（**传输**语义，壳的）；`size` = 请求大小（**协议**语义，叶子的）⇒ 不是双重真值 |
| `flags` | `uint8_t` | `flags` | `ch_uint<8>` | **新增**字段；⚠️ `ch_uint<8>` 仍占 **8 字节**（`cpphdl_types.hh:26`）⇒ 净增约 16 字节/Bundle |

⇒ 唯一一对 `to_block()` / `from_block()`（**唯一转换点**）；`flags`/`type_id`/`len`/`completion` 是 **D9 新增/改名**的 Bundle 字段 ⇒ 属**结构体变更** ⇒ 与 change 原 AC「⛔ 不改任何 Bundle 结构体」**直接冲突**（见 ADR「Status Update」）。

**`handle` 语义**：全局单调计数器分配（**从 1 起**，0 = invalid）⇒ 全局唯一 ⇒ **在事务层内部**跨单元**无需命名空间翻译**、嵌套壳**无需逐层改写**。
⚠️ **单写者**：**只允许主 DSO 分配**（每 DSO 一份计数器 ⇒ 跨 DSO 句柄别名 ⇒ 静默跨事务污染）⇒ 装配期检查（V-26）。
⚠️ **作用域限定**：**仅限事务层自己的跳**（外部 Packet 跳 + 壳内 ChStream 跳）。**NoC/fabric/PCIe 路径不得承载全局 handle** —— 那些路径把事务 id 截断到 32/16-bit（`vram_noc_adapter.hh:70` / `sdma_noc_adapter.hh:85`）⇒ 必碰撞 ⇒ 保留各自本地 id，**显式豁免**（V-24）。
⚠️ gem5 靠**对象身份**免掉 id 分配器，但其前提是「Packet 全程同一对象」—— **本仓不成立**（ChStream 边界重建 Packet）⇒ 必须有标量 `handle`。

**`completion` 语义（取代初版 `role` 枚举）**：**由父写入**的「父将如何处理本节点」。

| 值 | 语义 | 父的动作 | 合法性 |
|---|---|---|---|
| `NONE`（0） | 父只转发，不聚合不重组 | 逐个转发 | 根恒为 `NONE`；⚠️ **`NONE` + `sibling_total > 1` = 非法**（父对祖父只有 1 条响应 ⇒ 重数未定义）⇒ fail-loud |
| `REASSEMBLE`（1） | 本节点是父事务的一片 | **拼字节**成一笔 | 需 `sibling_total ≥ 2` |
| `AGGREGATE`（2） | 本节点是独立子事务 | **聚合**结果 | 任意 N ≥ 1 |

「根」由 `parent == 0` **派生** ⇒ **无 `role` 枚举**。`completion ∉ {0,1,2}` ⇒ fail-loud；`NONE` + `sibling_total>1` ⇒ fail-loud。Phase 1 只产生 `NONE`；另两值在 Phase 2 落地。

**入站两种模式**（解「legacy 叶子先包装」与「strict fail-loud」的冲突）：

| 模式 | 适用 | 缺 `TxnBlock` 入站时 | 对「唯一载体」判据 |
|---|---|---|---|
| `strict` | `TlmUnit↔TlmUnit` | **fail-loud**（V-3a） | 受约束 |
| `ingress` | 系统入口 / 尚未改造的 legacy 叶子 | **自动分配 handle**；`flags` 在 Phase 1 **恒 0**（`flags != 0` ⇒ fail-loud），ingress 身份由「模式 + 白名单」表达 | **豁免**（V-14） |

### 4.3 关联不变式（保证不断链）

| # | 不变式 | 保障 |
|---|---|---|
| **I1 唯一性** | `handle` 全局唯一、从 1 起、0 = invalid、`< 2^62` | 全局计数器（+ mutex） |
| **I2 不可变** | `handle` 全生命周期逐位不变；中间单元只读 | 结构约束 |
| **I3 回声** | 响应的 `handle` 必须 == 请求的 `handle`（**且 `sibling_index` 一致**） | **壳在打包响应前用 outstanding 的 `TxnBlock` 覆写**响应 Bundle 身份字段（⇒ 叶子写错也无害）；覆写时若叶子写了**不同的非 0 handle** ⇒ fail-loud。⚠️ **可证伪前提** = 壳内跳**单 outstanding**（见下） |
| **I4 fail-loud** | `handle == 0`，或 `handle` **未知**（`handle >= next_issued_` 且不在本地账本）⇒ 抛 `TlmUnitBoundaryError`（含单元名 + handle） | 边界 codec（V-3a/V-3b/V-3d）。⚠️ **不得**把「不在账本」直接当孤儿：已完成事务的条目**真删**（§4.1 水位三态）⇒ `handle < next_issued_` 且不在账本 = **已完成/过期**（合法迟到响应）⇒ **不** fail-loud |
| **I5 单点写入** | 只有创建者（父）写事务上下文 | 结构约束 |

> ⚠️ **单 outstanding 前提**（Phase 1~4）：壳与叶子之间**同时最多 1 笔在途** ⇒ 壳的期望 `handle` **独立已知** ⇒ **I3 可证伪**。多笔在途（CEP MSHR 类流水化叶子）⇒ 壳只能靠响应自带的 `handle` 配对 ⇒ **循环论证** ⇒ **恒真判据** ⇒ **禁止包壳**（V-25）⇒ **Phase 5 前置条件** = 独立关联 token（backlog）。⚠️ **外部 Packet 跳不受此限**（响应自带 `handle` ⇒ 直接查账本配对 ⇒ 可 N 笔在途）。
>
> ⚠️ **不写**「响应 Bundle 身份字段只读拷贝 ⇒ 漏写编译不过」—— 现有 `CacheRespBundle` 有默认构造 + 公开字段（`cache_bundles_tlm.hh:96-99`），**没有**构造期入口能强制 ⇒ 该断言**不可实现**。改由 **I3 的「壳强制覆写」**保证（可实现、可检测）。

**关联流程**（壳 = `TlmUnit` 包 ChStream 叶子）：

> ⚠️ **2026-12-04 由五步扩为七步**（`ADR-X.18` 转已决后按其 **V-13** 补齐）：原五步只覆盖「入向请求 → 出向响应」的闭环，**无「外部出（请求）」** ⇒ 转发（把不是自己发起的请求转给另一个 `TlmUnit`）在契约层无路径。新增内容标注 `[X.18]`；同时补齐**方向校验**与**出向响应打标**两条此前只隐含的前提。

```
[X.18 D2] 入向先校验方向: require pkt.isRequest()
    ⚠️ 必须先判方向再判身份 —— PacketPool 复用包 + Packet::reset() 默认 type = PKT_REQ
       ⇒ 方向错的包若先过身份校验会**推进水位**（把不该推进的 handle 记进账本）
外部入 : Packet → 壳
    block = payload->get_extension<TxnBlock>()        // 缺 ⇒ fail-loud（strict 模式）
    require block.handle != 0                          // I4
    tracker.upsert(block)                              // 首次见到 ⇒ 登记（不改 handle）
壳内出 : 壳 → 叶子
    bundle.<身份字段> = to_block(block)                // 唯一转换点
    tracker.outstanding[block.handle] = block          // 兜底双检
叶子出 : 叶子 → 壳（响应）
    壳在打包前：block2 = to_block(bundle_resp)         // 读叶子写的（前提：单 outstanding，V-25）
    若 block2.handle != 0 且 != outstanding.handle ⇒ fail-loud（叶子写错）
    ⚠️ 多笔在途 ⇒ 禁止此覆写式配对（期望 handle 不独立已知 ⇒ 判据恒真）
    bundle_resp.<身份字段> = to_block(outstanding)     // ★ 壳强制覆写 ⇒ 叶子漏写也无害
壳内入 : 响应 → 壳
    block2 = to_block(bundle_resp)
    require block2.handle == outstanding.handle          // I3（壳刚覆写 ⇒ 恒等；检测的是叶子错写）
    // I4：仅「未知」（handle >= next_issued_ 且不在账本）⇒ 孤儿 ⇒ fail-loud；
    //     handle < next_issued_ 且不在账本 = 已完成/过期（合法迟到）⇒ 不 fail-loud
    require tracker.contains(block2.handle) or block2.handle < next_issued_
    按 block2.completion 聚合 / 重组   ← ⛔ 只读**自己写入的子块**的 completion；
                                        #  自己的「入站 completion」仅供其父使用，非父不得消费
外部出 : 壳 → 外部（响应）
    payload->set_extension(new TxnBlock(block2))        // handle 不变（I2）
[X.18 D3b] pkt.type = PKT_RESP
    ⚠️ 此前**无人打标**：clone_for_split 会继承请求的 PKT_REQ
       ⇒ 不打标则上面的入向方向校验会把**合法响应全判违例**（D2 与 D3b 必须同批）

── 以下两步只在**转发型**单元（透传）发生；终端应答方不走这两步 ──  [X.18]
壳内出(转) : 叶子 → 壳（回交**转发请求**，CacheReqBundle）
    腿选择 = 回声驱动（⛔ 禁止按「最近 arm」猜腿）:
        CacheReqBundle ⇒ 恒解 REQ 通道（RSP 不承载请求，无歧义）
        回声 handle ∈ {0, expected} 且 sibling_index 相等，否则 fail-loud（I3 全数保留）
        REQ 必须处于 awaiting(H)，否则 fail-loud（同通道第二笔 / 无在途）
    透传身份禁令: ⛔ 不改写 parent / sibling_* / completion / type_id / len / flags
                  ⛔ 不得为转发的请求另分新 handle（否则跨单元身份断链）
                  仍调 validate_block（**校验但不修正**，⛔ 不得把非法值就地改合法）
外部出(请) : 壳 → 外部（**请求**）        ← 本步即此前缺失的那一步
    require block.handle != 0 且 validate_block(block)
    pkt.type = PKT_REQ                                  // 幂等规范化（⛔ 勿加前置校验）
    payload->set_extension(new TxnBlock(block))          // handle 不变（I2）
```

> ⚠️ **通道分槽与状态机（[X.18] D4）**：壳↔叶跳上需**两个配对通道**（REQ / RSP），各带 idle | awaiting(H)；两通道在**同一条跳**上、各自单在途。⇒ **V-25 的读法已按 X.18 D5 收敛为「同一配对通道上多笔 ⇒ fail-loud」**。完整「事件 × 迁移表」与 A→M→C→M→A 的 8 步通道轨迹见 `ADR-X.18` D4，本图不重复。
> ⚠️ **本文只承诺单入向转发**（X.18 B-5）：一个壳带第 2 个外部入向端口时回程端口会有歧义 ⇒ 多入向须先扩 X.18。⛔ 单元**自发事务**（驱逐 / writeback 无入向请求对应）不在本文与 X.18 范围（X.18 D7 / E-2）。

⚠️ **发送失败必须 fail-loud**：`OutputStreamAdapter::send()` 返回 false（序列化失败 / port 空）被调用点普遍忽略 ⇒ 事务在链路上**静默消失** ⇒ 边界必须检查返回值（V-20）。

### 4.4 拆分/聚合

- 拆分点：`split(parent_record, n)` → 子事务；子事务携带 `handle`/`parent`/`sibling_index`/`sibling_total`/`completion`（**父写入** `completion`）。
- 聚合：按 `sibling_index` 索引 + `arrived_mask`（定宽 `uint64_t`）；**乱序**完成可处理；`expected` **不独立存储**，**派生自「首个到达的子块」的 `sibling_total``，且**全体子块一致**（不一致 ⇒ fail-loud）。
- 错误：任一 child error ⇒ 父立即完成并带错，其余 child 取消；迟到响应不得写入已完成的父。
- 超时：仿真收尾扫描账本非空项，**fail-loud**。
- 嵌套：`depth` + 「只由拆分者聚合」硬规则；**嵌套壳之间 `handle` 逐位不变**（无需翻译）。

### 4.5 分片策略（三职责）与逐族裁决

| 职责 | 载体 | 判据 |
|---|---|---|
| **记账** | 全局 `TransactionTracker` | 跨单元正确性（超时/取消是全局的） |
| **机械拆分/重组** | `TxnBoundary : TlmUnit`（有状态、**禁域状态**） | 按字节/地址边界切开、按 `sibling_index` 拼回 |
| **语义拆分** | 叶子内部 | 只有知道「我是 Cache/Memory」才能决定怎么拆 |

`TxnBoundary` 是**子类型**，不新增基类；契约测试守「不认识 hit/miss/协议名」。

⚠️ **逐族裁决**（ADR-X.20 D9）—— ⚠️ **不宣称普适**：拍语义在 TLM 侧**也存在**（`CacheRespBundle.first/last`、`Compute*Bundle.first/last`、`NoCFlitBundle.flit_index/flit_count`）：

| 族 | 处置 | 理由 / 判据 |
|---|---|---|
| `Cache*`（`cache_bundles_tlm.hh`） | ✅ **本 ADR 覆盖**：删 `parent_id`/`fragment_id`/`fragment_total`；**`transaction_id` → `txn_handle`（旧 64-bit 字段亦退役）**；`fragment_id`→`sibling_index`、`fragment_total`→`sibling_total`；新增 `parent_handle`/`completion`/`type_id`/`payload_len`/`flags` | 事务级字段（V-15/V-16）；⚠️ **不得**保留 `transaction_id` ⇒ 否则 Bundle 出现两个 64-bit handle 字段 |
| `NoCFlitBundle`（`noc_bundles_tlm.hh:40-41`） | ⏸ **保留** `flit_index`/`flit_count`（拍语义） | 不是事务分片 ⇒ **不得**被 V-16 判红 |
| `CacheRespBundle.first/last`（`cache_bundles_tlm.hh:93-94`）· `Compute*Bundle.first/last`（`compute_bundles_tlm.hh:81-82`） | ⏸ **保留**（拍语义） | 同上 |
| `Cr*`（`cr_bundles_tlm.hh:38`，`ch_uint<8> transaction_id`）· `Dma*`（`dma_bundles_tlm.hh:49,90`，32-bit `tag`）· `PcieDllp*`（`pcie_dllp_bundles_tlm.hh:51`，32-bit `trans_id`）· `Dgpu*`（`dgpu_bundles_tlm.hh:36`，32-bit `trans_id`）· `CohIfBundle` · `Compute*` 其余字段 | ⛔ **不承载全局 `handle`**（窄字段 ⇒ 必碰撞）· 保留本地 id · 逐族裁决 = **独立 change** | V-24 判据按**类型名枚举**（不按清单） |
| `PcieTlpBundle.trans_id`（`pcie_bundles_tlm.hh:69`，**32-bit**） | ⛔ **显式豁免** | PCIe tag 语义独立；32-bit **装不下**全局 handle ⇒ 强行统一必碰撞（V-24） |

⇒ **拍层与事务层是两件事**：事务级分片留事务层；拍级序列化归链路/拍层，**改名**（`beat_*`）+ CppHDL AST 同步 = **独立 change**（本 ADR 不动 RTL 字段名）。

⚠️ **窄字段实际截断点**（V-24 覆盖）：`vram_noc_adapter.hh:70`（64→32）· `sdma_noc_adapter.hh:85`（64→16）· `pcie_requester_engine.cc:63`（32→16）· `pcie_completer_engine.cc:167,192,220`（32→8）· `pcie_tlp_wire_bundle.cc:55`（→8）⇒ 这些路径上**不得**出现 `txn_handle`。

### 4.6 逐项处置表（V-14 的判据载体）

| # | 载体 | 现状 | 处置 | 判据 |
|---|---|---|---|---|
| 1 | `include/ext/txn_id_ext.hh` | 初版草案新增（**从未落盘** ⇒ 该判据**恒真、无判别力** ⇒ **不作判据**） | **删除** | ⛔ 不作判据 |
| 2 | `TransactionContextExt` 身份四字段 | `transaction_id`/`parent_id`/`fragment_id`/`fragment_total` | **移除**，语义由 `TxnBlock` 吸收 | 字段不存在 |
| 3 | `TransactionContextExt::trace_log` / `source_module` / `type` / `priority` | 观测 + 属性 | `trace_log` → 账本 `hop_log`；其余**不跨边界**（观测能力取舍 + backlog） | — |
| 4 | `TransactionInfo`（`sim_object.hh:39-48`） | 与 `TransactionContextExt` **同构** | 同批处置 | 字段不存在 |
| 5 | `Packet::get/set_transaction_id` · `get_parent_id` · `set_fragment_info` · `is_fragmented` · `get_group_key` · `add_trace` | 6 个身份 helper + 1 个 trace helper；**两处**静默回退（`:88` / `:161`） | **改指向 `TxnBlock`** 或删；**去掉两处静默回退** | 无 `return stream_id;` 回退分支 |
| 6 | `Packet::stream_id` | `send()` 第三参 + `get_transaction_id()` 回退源 | **不再承载身份**（可保留为链路序号语义） | 无身份用途 |
| 7 | `Cache*Bundle` 四元组 | `transaction_id`/`parent_id`/`fragment_id`/`fragment_total` | 按 §4.2 映射表改版 | V-15/V-16 |
| 8 | `Compute*Bundle` / `NoCFlitBundle` / `CohIfBundle` / `dgpu_fabric` / `PcieTlpBundle` | 各自字段 | ⏸ backlog / 显式豁免（§4.5） | — |
| 9 | CEP 4 处本地事务命名空间 | snoop 高位 / `kEvictTxnBase` / `ualink` / `mesif`·`chi` | ⏸ **并存 + 豁免**（不判孤儿、不与全局 handle 冲突） | V-23 |
| 10 | `ingress` 模式路径 | 缺 `TxnBlock` 的 legacy 入口 | **自动分配 + 打标记** ⇒ 豁免「唯一载体」判据 | V-14（**白名单 + 只减不增** + Phase 6 后需显式 opt-in ⇒ 否则不可证伪） |
| 11 | 跨 DSO `handle` 分配 | 每 DSO 一份计数器 | **禁止**（单写者）+ 装配期检查 | V-26 |
| 12 | 壳内多笔在途（CEP MSHR 类） | 流水化叶子 | Phase 1~4 **禁止包壳**；Phase 5 需独立关联 token | V-25（backlog） |

---

## 5. 载荷层

### 5.1 边界契约

- 外部：`Packet`，只带 `tlm_generic_payload` 核心 + **唯一** `TxnBlock` extension。
  - ⚠️ **「唯一」的适用范围 = 交易事务（身份 / 元数据）载体**：⛔ 不得存在**第二个**承载 `handle` / `parent` / `sibling_*` / `completion` / `type_id` / `len` / `flags` 的载体（初版 `ProtoMetaExt` 与 `TxnIdExt` 即属此类，**已退役**，见 §5.2）。
  - ✅ **业务专属 extension 允许**：协议 / 业务的**内容**字段可由业务族自有的 `tlm_extension` 派生类型承载（例：`tlm_unit::mem_mapped::MemMappedReqExt` / `MemMappedRespExt`），随 `tlm_generic_payload` 深拷贝（`deep_copy_from` 克隆全部 extension）跨 `TlmUnit` 边界；⛔ 业务 extension **不得**承载交易事务字段（身份 / 元数据仍只由 `TxnBlock` 承载）。
- 内部：Bundle（ChStream）或直连数据。
- 出向响应**必须**携带 `TxnBlock`（`handle != 0`）；**首个响应解码即 fail-loud**（含单元名）。

### 5.2 载荷字节与元数据

- **载荷字节复用 `payload->get_data_ptr()`**，不另开 `std::vector`。
- **元数据（`type_id`/`len`/`flags`）已并入 `TxnBlock`** ⇒ **不再有第二个承载交易事务的 extension**（初版的 `ProtoMetaExt` 与 `TxnIdExt` **均已退役**；`TransactionContextExt` 的**身份职责**亦退役）。⚠️ 「不再有第二个 extension」**仅指交易事务载体**；**业务专属 extension 不受此限**（见 §5.1）⇒ ⛔ 机械判据 `ADR-X.20` V-14「仓内不得再有第二套**身份**载体」**只针对身份载体**，不得据以禁止业务 extension。
- `type_id` 由**单一定义单元**的显式注册表分配（`type_registry.cc` 外链单例 + `register_type`）；未注册 ⇒ 装配期 fail-loud。⚠️ `inline` 函数内 static 在**每个 DSO 各一份** ⇒ 跨 `.so` 不可靠；header-only 场景必须声明「插件 DSO 不共享注册表」。
- ⚠️ **容量边界**：`type_id` ≤ 255、`len` ≤ 65535；越界 ⇒ 边界 fail-loud（不得静默截断/回绕）。
- ⚠️ `set_data_length` 是 `delete[] + new + memset`（`include/tlm_legacy/tlm_stub.hh:220`）⇒ 先 resize 再写；`Packet::payload_resize` 当前是「清空」，PoC 前必须修或删。

### 5.3 拷贝

- 跨 `TlmUnit` 一律 deep copy（接收端秒回收）。
- 新增 `Packet::clone_for_split()` 作为拷贝入口（现每个拆分点手抄 14 字段，`coherent_xbar_tlm.cc:50-65`）；⚠️ 既有手抄点**未迁移** ⇒ 「唯一」不成立，登记 backlog。

---

## 6. 时间层

| 规则 | 内容 |
|---|---|
| **R0** | 断言范围 = **同一 `ModuleFactory` 装配树内** `event_queue` 一致（不是全进程唯一）；与 `DGpuBoard` 每卡独立 EQ 并存 |
| **R1** | `cur_cycle` 只由 `EventQueue::run` 推进；ChStream 局部 cycle 由 tick 派生 |
| **R2** | 排序键 `(fire_time, phase_rank, stable_id, intra_id, seq)`；`stable_id` = 模块名/端口路径，`intra_id` = 单元内确定性序号（端口索引/事件种类）；仅插入序不满足 JSON 顺序无关；同一完整 key 两事件 ⇒ fail-loud；`DELIVERY(0) < TICK(1)` |
| **R3** | `run()` 必须 `delete ev` 或对象池化（现状每拍泄漏一个 `TickEvent`） |
| **R4** | `tick()` 内 `delay=0` 的 delivery 推到下一拍（避免同拍重入深递归） |

**长期备选**：相位循环 `DELIVER → TICK → COMMIT`，`EventQueue` 退化为跨拍延迟通道（确定性结构性成立，堆操作 O(1)）；是否采用见 ADR 开放项。

---

## 7. 迁移阶段与实施路径

| 阶段 | 内容 | 状态 | 独立可回滚 | 验收要点 |
|---|---|---|:---:|---|
| P0 | 本 ADR + 本文档 | ✅ 已完成 | ✅ | ADR Accepted，真源 15 存在 |
| P1 | `TlmUnit` 容器 + Packet-only 边界 + 两种叶子 + `TxnBlock`/`TransactionTracker` + 边界 codec（change `cpptlm-tlm-unit-kernel` · 2026-12-02/03） | ✅ **已实施**（契约层；生产装配由 P1.5~P5 接通：`TlmUnitPacketShell` 已注册 `ModuleFactory`） | ✅ | `[tlm_unit]` 绿；冻结头零 diff；P1 时点以零注册为前提（PoC 口径），生产注册由 json-assembly 落地 |
| **P1.5** | **转发与方向契约**：`Packet::type` 承载方向 + 入向边界双向校验 + 出向请求 codec 路径 + **出向响应打标** + `ShellOutstanding` 按配对通道分槽 + V-25 判据形式收敛（change `cpptlm-tlm-unit-poc` 的 P0 节；决策源 `ADR-X.18`，**Accepted（2026-12-18）/ 已实施（PoC 22 用例绿）**） | ✅ **已实施（PoC 22 用例绿；change 已归档 2026-12-05）** | ✅ | 对象层判据绿（本文 §4.3 七步全通）+ 3 单元拓扑 PoC 取证（doc17 §6 P0~P6；`[tlm_unit][poc]` 22 cases / 289 assertions，2026-12-05）|
| P2 | 事务账本全闭环 + 拆分/聚合（含 error/超时/嵌套）+ `remove()`/完成语义落地 | 🟡 **部分实施（2026-12-15：split_transaction/complete_child/超时/10k 有界用例 V-4/V-5/V-8/V-19）** | ✅ | 账本有界、迟到响应不误判、聚合 fail-loud 可证伪 |
| P3 | 分片（记账 + `TxnBoundary` + 语义拆分）+ 其他 Bundle 族逐族裁决 | 🟡 **部分实施（2026-12-15：`include/core/txn_boundary.hh` 机械拆分/重组 + V-11 用例；语义拆分仍归叶子）** | ✅ | `sibling_*` 语义与拍层分离；逐族不静默保留 |
| P4 | 时间层 tiebreak + 泄漏修复 + 单钟断言 | ✅ **已实施（2026-12-16：V-6 独立 change — R2 `(fire_time, phase_rank, stable_id, intra_id, seq)` 排序键 + 重复 key/匿名竞争 fail-loud；R3 Event 释放 + 析构清理；V-7 同树 EQ 断言）** | ✅ | 同配置事件序列 hash 稳定；无 `Event` 泄漏（R3 ✅ / R2 ✅）|
| P5 | 试点迁移：**业务叶子先被 `TlmUnit` 壳包住**（Cache 族单入单出叶先行：`CacheTLM`；NICTLM 归后续批次）；壳内保留 ChStream Bundle 接口、**对外只暴露 Packet**；旧直连路径试点阶段保留（下线归后续逐项 change）。设计见 `docs/architecture/19-tlm-unit-leaf-shell-pilot-design.md` | ✅ 已实施并归档（2026-12-20） | ✅ | 对外仅 Packet；Bundle 不越壳；事务信息 round-trip 不丢失 |
| P6 | 容器迁移（ComputeCluster / CepMeshInterconnect 等）+ 可复用子拓扑蓝图化（承接 R2/R3/R4/R7）+ `TLMModule` 等 Legacy 基类生产路径清零；仅放开 `pcie_endpoint_ip.hh`（其余冻结头不动） | ⏸ 规划中 | 需治理流程 | 新业务拓扑均为 `TlmUnit` 子类；无 `TLMModule` 等 Legacy 派生 |

**实施路径纪律**：
- `TlmUnit` **P1~P5 已落地**，生产壳 `TlmUnitPacketShell` 已注册 `ModuleFactory` ⇒ 新代码**不得**直接新增 `TLMModule` 派生；既有 `TLMModule` 已按 `ADR-X.19` 删除（`cpptlm-tlm-module-legacy-cleanup` 已归档），其余 Legacy 路径按 P6 逐步清退。
- 任何 P5/P6 的壳化改造必须同时满足：Bundle 只在 `TlmUnit` 内部可见；外部接口只暴露 Packet；`TxnBlock` round-trip 有测试守卫。
- `PcieTlpBundle` 等显式豁免路径不承载全局 handle（V-24），迁移时不得误统一。

---

## 8. 风险与开放项

- **双时序源**：R0/R1 不落实则不确定。
- **性能**：每跳 codec + 账本 + 事件调度；需基准。
- **确定性**：R2 排序键是语义变更，需 golden；仅插入序不满足「JSON 顺序无关」。
- **33 种 Bundle 的 codec 维护**：注册表 + 归属规则；跨 DSO 需单一定义单元。
- **CEP `ProtocolBridge`**：Packet 边界与协议桥职责需划清（可能绕过桥）。
- **冻结面**：本 ADR 只放开 `pcie_endpoint_ip.hh`（不在 `ADR-DGPU-08` §2.4 的 4 头冻结集内）；`pcie_display_device.hh` / `pcie_bundles_tlm.hh` 的放开需先给 ADR-DGPU-08 追加 Status Update，属独立治理决策。两条通道（CEP manifest / Catch2 向量）不能混。
- **`fragment_id/total` 已从 TLM Bundle 退役**（ADR-X.20 D9）⇒ 事务级分片字段在 `TxnBlock`（`sibling_index`/`sibling_total`，`uint8_t` ⇒ >255 回绕，宽化需兼容性说明）；RTL 侧拍字段改名 = 独立 change。
- ✅ **开放项 · 外部出向请求（转发）契约已闭合**（2026-12-04 登记；2026-12-18 状态同步）：已由 **`ADR-X.18`（TlmUnit 转发与方向契约，Accepted 2026-12-18）** 承接，§4.3 关联流程已按其 **V-13** 扩为七步（补「外部出（请求）」与「壳内出（转）」）；边界方向校验 / 出向响应打标 / 双配对通道分槽均已实施（doc17 P0 节 PoC 取证）。残余限制见 `ADR-X.18` 2026-12-18 SU。
- ✅ **开放项 · Packet 端口装配（已闭合，2026-12-22 更新）**：原登记的四项缺口均已落地 —— ① TlmUnit 端点缺失/拼错 ⇒ 装配硬错误（`ADR-X.21` D3，非 TlmUnit 端点仍 `WARN+continue`）；② TlmUnit Packet 连接 `latency != 0` ⇒ 硬错误（`ADR-X.21` D4/`ADR-X.25` V25-10）；③ `TxnBlock` / `payload_type` 边界语义已由 M4 单一入口 + M5 落地；④ `TlmUnitPacketShell` 已注册 `ModuleFactory`（`include/modules_cluster.hh:115`）。外部 Packet 平面、装配面、端口所有权、通用基础设施（`ADR-X.25`）与叶子壳化试点均实施并归档；设计方案见 `16-tlm-unit-subtopology-system-design.md` §3.2/§3.5 与 §1.3（G1~G4）。残余限制见各 ADR 的 Status Update。
- **开放项 · 可复用子拓扑蓝图化（承接 BlueModule R2/R3/R4/R7）**：BlueModule 计划已作废；R2/R3/R4/R7 由 `TlmUnit` 体系承接。**蓝图基座已落地**（`blueprint-base` / `blueprint-base-container-migration` / `d5-blueprint-registry` / `blueprint-contract-gate` 已归档：源码内联 `modules` / `params.template` 蓝图 / 类型级蓝图注册表 / 实例级端口数 `port_count`）；**未完成** = 容器对外 Plane 转换（`D3-β`）、Legacy 生产路径清零（`D6`）与 P6 其余目标。**在该设计落地前，不得新增 BlueModule 命名或并行容器基类。**
- **开放项 · 相位循环**：`DELIVER→TICK→COMMIT` 作为长期备选，未在本 ADR 裁决。
- **开放项 · TLMModule 等 Legacy 基类清退**：`ADR-X.19` 已裁决移除 `TLMModule`；生产侧清零与测试锚点迁移按 P6 路径推进，期间不得新增 `TLMModule` 派生。其余 Legacy 模块以「TlmUnit 承接能力 → 旧路径下线」同口径清退，逐项按独立 change 立项，不并入本架构。
- **开放项 · `Packet::stream_id` 语义真空**：身份职责退役后 `set_transaction_id` 不再同步 `stream_id`，当前生产代码无写入者 ⇒ §4.6 第 6 行「可保留为链路序号语义」**尚无实现**。在定义链路序号语义或删除该字段前，任何按 `stream_id` 关联的代码会静默拿到 0；当前无生产调用点，影响面为零，登记待决。
- **已知不一致 · `sibling_total == 0` 的兜底口径**：`tlm_module.hh::handle_fragment_reassembly` 用 `block.sibling_total`（可为 0 哨兵）填 `fragment_total`，而 `rtl/fragment_mapper.hh` 对 0 静默改 1 ⇒ 同一语义两处兜底。两者均属待清退/待重写的 Legacy 路径（`ADR-X.19` / D9），随 `TlmUnit` P2/P3 落地统一为「0 ⇒ fail-loud」，不在本次文档修订内改代码。

---

## 9. 相关文档

| 文档 | 关系 |
|---|---|
| `../archive/architecture/17-tlm-unit-poc-verification-archived-2026-12.md` | **PoC 验证方案**（设计目标，v0.3 —— **2026-12-24 已归档**：PoC 代码面与 spec 随 change `cpptlm-tlm-unit-retire-poc` 退役，§6 判据按退役 `design.md` §3 四类处置 `migrated`/`covered`/`drop`/`superseded`）：3 单元 tick 驱动拓扑的判据集 + `src/poc/` 落点裁决 + 测试退役流水线；把本文件的纸面契约转成可执行证据 |
| `16-tlm-unit-subtopology-system-design.md` | 基于 TlmUnit 的业务系统拓扑构建（双端口平面 / 可复用子拓扑 / Packet 装配硬化；设计目标） |
| `19-tlm-unit-leaf-shell-pilot-design.md` | **P5 叶子壳化试点设计**：`CacheTLM` 经 `TlmUnitPacketShell` 壳化 + payload↔Bundle 业务字段映射 + 「Bundle 不越壳」装配守卫 |
| `02-transaction-architecture.md` | 当前交易处理实现（本文件所替代的当前实现） |
| `06-inter-module-network.md` | Bundle 与网络基线 |
| `ADR-X.20` | 本架构的决策记录（**Accepted**，2026-12-02 修订版） |
| `ADR-X.21` | TlmUnit 外部 **Packet 平面**契约（**Accepted**，oracle 2 + critic 1，0 BLOCKER）—— 本文件 §8 缺口 ①②③④ 的决策载体 |
| `ADR-X.18` | TlmUnit **转发与方向**契约（**Accepted** 2026-12-18，判据 20/20 已勾；双审：oracle 一审 2 BLOCKER→复审判均闭合、critic 0 BLOCKER；残余限制见其 2026-12-18 SU）—— 承接本文件 §4.3 缺失的「外部出（请求）」一步（其 V-13）+ 修订本架构所引 `ADR-X.20` 的 V-25 判据形式 |
| `ADR-X.8` | 分片标识设计（复用，不复活 `FragmentBuffer`） |
| `ADR-X.19` | `TLMModule` 删除（删除偏离实现，不否定能力） |
| `ADR-CEP-07` / `ADR-DGPU-08` | 冻结面与 23 ABI 约束 |

---

## 修订记录

- **2026-12-31 · 真源 1 边界澄清修订（真源 1 变更路径；仅借用 ADR-GOV-01 D5 记录字段体例）· 载荷层 §5.1/§5.2 承载范围澄清（业务专属 extension 允许）**：
  - **旧→新**：① §5.1 首条「只带 `tlm_generic_payload` 核心 + **唯一** `TxnBlock` extension」⇒ 保留原句，并**追加适用范围限定**：「唯一」= **交易事务（身份/元数据）载体**唯一（⛔ 第二个身份载体仍禁止）；**新增**一条「✅ **业务专属 extension 允许**」+ 其禁止项（⛔ 业务 extension 不得承载交易事务字段）。② §5.2 第二条「**不再有第二个 extension**（初版 `ProtoMetaExt` 与 `TxnIdExt` 均已退役）」⇒ 改为「**不再有第二个承载交易事务的 extension**」+ **适用范围注解**（「仅指交易事务载体；业务专属 extension 不受此限」+ 指向 §5.1 + 澄清 `ADR-X.20` V-14 机械判据**只针对身份载体**）。
  - **Tier / 变更路径**：**真源 1 边界澄清修订**（真源 1 变更路径：真源 1 变更须 Oracle 评审或 ADR 触发，per 根 `AGENTS.md` 真源分级；`ADR-GOV-01` 首版适用范围为 `ADR-X` 系列 ⇒ **本文不属 `ADR-GOV-01` 的适用范围对象**，仅**借用** `ADR-GOV-01` D5 的记录字段体例：旧→新 / base commit / 依据 / 审查报告 / 语义比较基线声明）⇒ 本轮按 **oracle + critic 双审**执行。
  - **base commit**: `2d046201`（HEAD；本修订前的 `docs/architecture/15-tlm-unit-architecture.md` 版本）。
  - **依据**：`ADR-X.29` D29-7「业务 extension 承载 + 分层承载契约」+ `ADR-X.20` 2026-12-31 `## Status Update`（D2/D4 唯一性适用范围限定）+ `ADR-X.20` D2「三个薄载体共用同一 `TxnBlock`：① payload extension（外部 Packet 跳）② Bundle 扁平字段（壳内）③ 账本条目」+ `ADR-X.20` R8 / V-14（机械判据的对象是**身份载体**）+ **SystemC TLM 2.0 官方语义**（Accellera 参考实现：`tlm_extension<T>::ID = register_extension(typeid(T))` 允许异构 extension 并存；`deep_copy_from` 对 extensions 走 `clone()`/`copy_from()` 深拷贝；官方头注释把 extension 定位为「向 GP 附加协议/实现专属字段」的正规机制）+ 仓内既有业务 extension 形态（`include/ext/mem_exts.hh` 6 类 + `include/ext/error_context_ext.hh` 有生产消费点）+ `include/tlm_legacy/tlm_stub.hh:1-3`（自述「Stub of SystemC TLM 2.0 `tlm_generic_payload`」）。
  - **审查报告**：`.rddf/reviews/ADR-X.29.md`（本轮 oracle → critic，含本条澄清）。
  - **语义比较基线声明**：相对 base commit，本条**仅**改 §5.1 首条（追加两条限定子项）与 §5.2 第二条（限定措辞 + 追加注解）两处文本；§1~§4、§5 其余条目、§6~§9 零 diff；既有判据 / 引用 / 数值 / 表项**逐字不变** ⇒ **唯一扩展允许集的变化**：由「身份载体（`TxnBlock`）唯一」扩为「身份载体唯一 + 业务专属 extension 允许」；其余语义（`TxnBlock` 8 字段冻结、`type_id` 注册语义、`get_data_ptr()` 载荷字节复用）**无扩缩**。
