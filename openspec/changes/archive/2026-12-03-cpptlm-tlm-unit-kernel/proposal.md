# cpptlm-tlm-unit-kernel
**优先级**: P1

> **本次修订（2026-12-02）**：`ADR-X.20` 已转 **Accepted**（修订版：身份载体收敛为「唯一真源 + 唯一线上投影」+ 新增 D9）。本 proposal 的 **A-2 / A-3 / A-4 / A-6 / A-10 / A-11 / A-13 / A-17** 按 `V-3*` / `V-13~V-26` 重排，并新增 **A-19~A-31**；Why / Capabilities / 依据表同步改写（初版仍在描述已退役的 `TxnIdExt` + `ProtoMetaExt` 分立载体）。逐条对照见 §验收标准 的 AC↔V 映射表。


## Why

**现有框架没有「事务边界」这个概念 —— 事务语义散落在 ChStream 的 Bundle 字段和 payload extension 里，而这两条通路都会在边界上把元数据弄丢；更糟的是，仓内同时存在 5~7 套互不相同的身份载体，谁也说不清哪一套是权威。**

- **元数据过不了边界**：ChStream 出向新建 Packet 不带扩展（B-1），入向 Packet 秒回收（B-2），池回收 delete 全部 extension（B-3）⇒ 任何「把事务身份放在 payload extension 上等子响应」的模型在规模化后必然静默蒸发。
- **身份载体分裂**：`TransactionContextExt`（非 POD，进不了 Bundle）· `TransactionTracker`（全局账本，但存裸 payload 指针）· Bundle 四元组（wire）· `Packet::stream_id` + 两处**静默回退** · 初版新增的 `TxnIdExt`（B-18）⇒ 再加一层就是第 6、第 7 套。**`fragment_id` 同名两义**（Bundle = 拍序号 / `TransactionContextExt` = 分片序号，B-19）是这一分裂的直接症状。
- **容器与叶子两套基类**：`SimModule`（容器）与 `ChStreamModuleBase`（叶子）是兄弟类（B-4）⇒ 无法表达「既是容器又是节点」；`CpuCluster` 只能靠冗余覆写 `tick()` 模拟递归（B-5/B-6）。
- **时间层无确定性基础**：单 key 比较器 + 每拍泄漏 + 板级双 EQ（B-8/B-9）⇒ 事务层的「父等子」根本没法可靠实现。

⇒ 先立**事务边界**（`TlmUnit`）+ **把身份收敛成「唯一真源（全局 `TransactionTracker`）+ 唯一线上投影（POD `TxnBlock`）」** + 可定位的 fail-loud 契约，再谈拆分/聚合/分片。没有这一层，后三者都是空中楼阁。

| 依据 | 来源（一手） | 要点 |
|---|---|---|
| 决策真源 | `docs/adr/ADR-X.20-tlm-unit-transaction-kernel.md`（**Accepted**，2026-12-02 修订版） | D1 `TlmUnit : SimModule` + `on_tick()`；**D2 唯一真源 + 唯一投影（`TxnBlock`）**；D3 全局账本 `TransactionTracker`；D4 载荷（`type_id`/`len` 并入 `TxnBlock`）；D5 时间层 R0~R5；D6 分片三职责；D7 冻结范围；D8 范围与 BlueModule 映射；**D9 Fragment 层级归属** |
| 判据真源 | 同上，`## Verification` | V-1~V-26（P1 子集 = V-1/2/3a/3b/3c/3d/9/10/12/13/14/15/16/17/18/20/21/22/23/24/25/26） |
| 架构真源 | `docs/architecture/15-tlm-unit-architecture.md`（v0.2） | §2 四层结构 · §4.1 真源 · **§4.2 `TxnBlock` 与 Bundle 映射表** · §4.3 不变式 I1~I5 · §4.5 逐族裁决 · §4.6 逐项处置表 |
| 现状真源 | `docs/architecture/02-transaction-architecture.md` §10 | 现状边界事实（ChStream 丢元数据 / EventQueue 无确定性） |
| 端口机制 | `docs/adr/ADR-X.15-simmodule-exposed-port-data-path.md`（Accepted） | `TlmUnit` 壳内组合 ChStream 叶子时**沿用**该机制，不推翻 |
| 分片标识 | `docs/adr/ADR-X.8-fragment-handling.md`（已确认 + 2026-12-02 SU） | §3 标识**语义**不变；**载体位置**随 D9 改版（`sibling_*`）；§4 `FragmentBuffer` 不复活 |
| Legacy 清理 | `docs-archived/adr/ADR-X.19-tlm-module-legacy-removal.md`（Proposed） | 删除偏离实现 ≠ 否定分片能力；**不复活** `TLMModule` 钩子 |
| 取代关系 | `ADR-X.1` / `ADR-X.6` / `ADR-X.8` 的 `## Status Update` | 初版的「`stream_id` + `TransactionContextExt` 双层同步」「`get_transaction_id()` 静默回退」**已随 ADR-X.20 转已决被取代** |
| 真实约束 | `docs/adr/ADR-DGPU-08-abi-freeze-policy.md` §2.4 / Inv-3（4 头冻结集） | `cpptlm_emulator.h` / `pcie_endpoint_tlm.h` / `pcie_display_device.hh` / `pcie_bundles_tlm.hh` **保持冻结** |
| 落点规则 | `include/core/AGENTS.md:87` | 「新增文件若需直接依赖 `tlm/` 层，应优先放在 `ext/`」⇒ 本 change 的 `TxnBlock` 落 `include/core/`（**不依赖 `tlm/`**，它与 `sim_module.hh` 同层且被 `bundles/` 与 `framework/` 共用） |
| 守门范式 | `test/test_cep_module_factory_seam.cc:39-45` | ⛔ **不可用 `git diff HEAD`**（提交后恒绿 = 没有守门）；须钉**基线 commit** + `run_git` 失败即抛异常 ⇒ 本 change 的范围/冻结判据照此范式（A-12/A-13） |

### 背景事实（逐项 · 读码实测，2026-12-02）

| # | 事实 | 位置 |
|:--:|---|---|
| B-1 | `OutputStreamAdapter::send` 用 `PacketPool::acquire()` **新建** Packet、只 `serialize_bundle` 写数据、`stream_id` 默认 0 ⇒ **不携带** `TransactionContextExt` | `include/framework/stream_adapter.hh:136-162` |
| B-2 | `ChStreamTargetPort::recvReq` 在 adapter 处理完**立即** `PacketPool::release(pkt)` ⇒ 入站 Packet **秒回收** | `include/core/chstream_port.hh:67-73` |
| B-3 | `tlm_generic_payload::reset()` **delete 全部 extension**；`PacketPool::acquire` 两次 reset、`release` 再 reset ⇒ extension **不跨 release 存活** | `include/tlm/tlm_stub.hh:155-168`；`include/core/ext/packet_pool.hh:70-82,150-160` |
| B-4 | `ChStreamModuleBase : SimObject` 与 `SimModule : SimObject` 是**兄弟**（非虚菱形）⇒ 不能多继承 | `include/core/chstream_module.hh:26`；`include/core/sim_module.hh:31` |
| B-5 | `SimModule::tick` 默认递归子模块（同拍同步）；`SimObject::tick` 为纯虚 | `include/core/sim_module.hh:215-220`；`include/core/sim_object.hh:110` |
| B-6 | `CpuCluster::tick` 与 `SimModule::tick` 逐字节同构（冗余覆写）；`PcieEndpointIP::tick` 带显式 INV-3 定序 ⇒ **不能**设 `final` | `include/tlm/cluster/cpu_cluster.hh:54-60`；`include/tlm/pcie/pcie_endpoint_ip.hh:113-114` |
| B-7 | `set_data_length` 是 **delete[] + new + memset**；`Packet::payload_resize` 增长时调它 ⇒ **清空**而非扩容；⚠️ `payload_resize` **全仓零调用点**（仅定义 `include/core/packet.hh:234`） | `include/tlm/tlm_stub.hh:220`；`include/core/packet.hh:234-239` |
| B-8 | `EventQueue` 比较器**只比 `fire_time`**；`run()` 处理完**从不 delete** `Event*`；⚠️ `run()` **全文无 try/catch** | `include/core/event_queue.hh:37-57` |
| B-9 | `DGpuBoard` **自持** `EventQueue`（每卡独立）+ `main.cpp` 另有 `EventQueue` ⇒ 「全局唯一时钟」当前不成立 | `src/tlm/gpu/dgpu_board_shell.cc:26,45-50`；`src/main.cpp:134` |
| B-10 | 冻结面实况：`cep_freeze_check.sh` 的 `FROZEN_GLOBS` **不含** PCIe/Bundle 头；Catch2 `frozen` 向量实际只守 `pcie_endpoint_ip.hh` + `cpptlm_emulator.h`，另 3 条是**不存在的旧路径**（恒绿） | `scripts/test/cep_freeze_check.sh:46-173`；`test/test_cep_module_factory_seam.cc:114-142` |
| B-11 | `TransactionContextExt` 有 `parent_id`/`fragment_id`/`fragment_total`，**无** `root_tid`/`split_role`；`Packet` 的 `original_req`/`dependents` 仅统计/引用计数，**无**拆分聚合逻辑 | `include/ext/transaction_context_ext.hh:22-26`；`include/core/packet.hh:52-53` |
| B-12 | `SimplePort::send` 同步直调、`delay_cycles` 未使用 ⇒ Packet 节拍需由模块 / `EventQueue` 实现 | `include/core/simple_port.hh` |
| B-13 | `set_extension<T>` **返回旧指针**，**调用方负责 delete**（TLM 2.0 语义）；重复 `set_extension` 不删旧 ⇒ 泄漏风险 | `include/tlm/tlm_stub.hh:235-247` |
| B-14 | `Packet::get_transaction_id()` 在**无 ext 时回退 `stream_id`**（`:88`）；`set_transaction_id()` 会**写 `stream_id` 并自动建 `TransactionContextExt`**；`get_group_key()` 同样回退（`:161`） | `include/core/packet.hh:82-104,150-171` |
| B-15 | `CacheReqBundle`/`CacheRespBundle` 均带 `transaction_id`（`ch_uint<64>`）；`NoCFlitBundle` 带 `transaction_id`（`ch_uint<64>`）⇒ 壳内跳**可用** Bundle 字段承载身份 | `include/bundles/cache_bundles_tlm.hh:40,88`；`include/bundles/noc_bundles_tlm.hh:28` |
| B-16 | `--list-types` 导出的是 **`ModuleFactory::getRegisteredTypes()`**（**模块类型**表），与 payload 级类型注册表**无关** | `src/main.cpp:106`；`include/core/module_factory.hh` |
| B-17 | `cpptlm_core` 是 **STATIC** 库（`add_library(cpptlm_core STATIC ...)`）⇒ 单一可执行文件内**单一链接单元**；`dlopen` 插件则是**每 DSO 一份** | `src/CMakeLists.txt:173` |
| B-18 | 仓内 **5~7 套**身份载体并存，字段集互不相同：`TransactionContextExt`（extension，**非 POD**：`std::string`×2 + `std::vector`）· `TransactionTracker`/`TransactionRecord`（账本，**含裸 `payload_` 指针**）· Bundle 四元组（wire）· `TransactionInfo`（`SimObject` 侧，与 `TransactionContextExt` 同构）· `Packet::stream_id`（静默回退源） | ADR F-15/F-16/F-17/F-26；`include/ext/transaction_context_ext.hh:22-30`；`include/framework/transaction_tracker.hh:17-35,305`；`include/core/sim_object.hh:39-48` |
| B-19 | **`fragment_id` 同名两义**：TLM Bundle 注释 = 「当前**拍**序号」；`TransactionContextExt` 注释 = 「**分片**序号」；且 RTL 路径**响应方向已丢弃**分片序号（`fragment_id = 0; fragment_total = 1;`） | `include/bundles/cache_bundles_tlm.hh:41`；`include/ext/transaction_context_ext.hh:23`；`src/rtl/hybrid_cache_wrapper.cc:73-75` |
| B-20 | ⚠️ **真实并发**：`DGpuBoard::sim_loop` 与 coalesce timer 各跑在 `std::thread`；`PacketPool::get()` 自带 `std::mutex` ⇒ **「全局单例 ⇒ 单线程」不成立** | `src/tlm/gpu/dgpu_board_shell.cc:211,257`；`include/core/ext/packet_pool.hh:19,63` |
| B-21 | **CEP 已预留独立事务命名空间**：eviction 用 `kEvictTxnBase = 1ULL << 62`（明写「与 core 分配的 txn 不重叠」）；snoop 用高位定位 ⇒ 全局 `handle` 空间必须**避开**高位段 | `include/tlm/cep/stub_cache_endpoint.hh:51,120`；`include/tlm/cep/cohif_responder.hh:21` |
| B-22 | ⚠️ **窄字段截断**：NoC/fabric 路径把事务 id 截断 —— 64→**32**（`vram_noc_adapter.hh:70`）· 64→**16**（`sdma_noc_adapter.hh:85`）· 再 32→64 放大（不可恢复）⇒ **全局 64-bit handle 不能走这些路径**；`PcieTlpBundle.trans_id` 是 **32-bit** | ADR F-24/F-21；`include/bundles/pcie_bundles_tlm.hh:68-69` |
| B-23 | **响应发送失败静默**：`OutputStreamAdapter::send()` 返回 false（序列化失败 / port 空 / `len < sizeof(Bundle)`）被调用点普遍忽略 ⇒ 事务在链路上**静默消失** | `include/framework/stream_adapter.hh:136-162` |
| B-24 | **拍语义在 TLM 侧也存在**：`CacheRespBundle.first/last` · `Compute*Bundle.first/last` · `NoCFlitBundle.flit_index/flit_count` ⇒ 「拍层只留 RTL」是假陈述 | `include/bundles/cache_bundles_tlm.hh:93-94`；`include/bundles/compute_bundles_tlm.hh:81-82`；`include/bundles/noc_bundles_tlm.hh:40-41` |

### 关键载体设计（本 change 落地的具体形态）

**唯一真源** = 全局 `TransactionTracker`（既有实现升级，`TransactionRecord` → `TxnRecord`，**删 `payload_` 裸指针**）；
**唯一线上投影** = POD `TxnBlock`（`include/core/txn_block.hh`）。三个薄载体**共用同一 `TxnBlock`**（同字段集 + 唯一转换对，语义零有损；⚠️ **不是**「零转换」—— extension 须继承 `tlm_extension`、Bundle 须扁平 `ch_uint`，不可能共用内存布局）。

| 载体 | 形态 | 路径 | 为什么是这个形态 |
|---|---|---|---|
| **payload extension** | POD `TxnBlock` + `TxnBlockExt : tlm_extension<TxnBlockExt>` 薄包装 | 外部 `TlmUnit↔TlmUnit` Packet 跳（**不经** ChStream adapter） | 该跳 Packet 不重建 ⇒ extension 存活；⚠️ `TxnBlock` 必须保持 trivially copyable ⇒ **不能**直接继承 `tlm_extension`（继承即非 POD） |
| **Bundle 扁平字段** | 8 个 `ch_uint` 字段（下表） | 壳内 `TlmUnit → ChStream 叶子` | ChStream 边界**重建** Packet（B-1）⇒ extension 必丢 |
| **账本条目** | `TxnRecord{ TxnBlock id; arrived_mask; deadline; cancelled; … }` | `include/framework/transaction_tracker.hh` | 真源 |

**`TxnBlock` 字段与 Bundle 字段的显式映射**（V-15 的判据载体；与真源 §4.2 逐项一致）：

| `TxnBlock` 字段 | 类型 | Bundle 字段名（`Cache*` 族） | Bundle 宽度 | 备注 |
|---|---|---|---|---|
| `handle` | `uint64_t` | **`txn_handle`**（改名） | `ch_uint<64>` | ⚠️ 刻意**不叫** `transaction_id`（旧名易与协议语义混） |
| `parent` | `uint64_t` | **`parent_handle`**（改名） | `ch_uint<64>` | ⚠️ 刻意**不叫** `parent_id`（旧名在 V-16 禁词里） |
| `sibling_index` | `uint8_t` | `sibling_index`（**同名**，原 `fragment_id`） | `ch_uint<8>` | 消解 B-19 的「同名两义」 |
| `sibling_total` | `uint8_t` | `sibling_total`（**同名**，原 `fragment_total`） | `ch_uint<8>` | 同上 |
| `completion` | `uint8_t` | `completion`（新增） | `ch_uint<8>` | 取代初版 `role` 枚举 |
| `type_id` | `uint8_t` | `type_id`（新增） | `ch_uint<8>` | `payload_type_registry` 分配 |
| `len` | `uint16_t` | **`payload_len`**（新增） | `ch_uint<16>` | ⚠️ 与叶子的 `size`（协议语义）**不是**双重真值 |
| `flags` | `uint8_t` | `flags`（新增） | `ch_uint<8>` | Phase 1 恒 0；非 0 ⇒ fail-loud |

⚠️ **Bundle 改版 = 结构体变更**（删 `parent_id` + **改名 3** + **新增 5**）；初版 A-4 的「⛔ 不改任何 Bundle 结构体」与 `ADR-X.20` **D9 正面冲突**，本修订已改（见 A-4）。影响面：**51 个文件**使用 `Cache*Bundle` 类型，**57 处** `FragmentMapper` 引用 ⇒ 属本 change 主体工作量之一。

**三条语义要点**：

1. **`handle`** = 全局单调计数器（**从 1 起，0 = invalid**）+ **单写者**（只允许主 DSO 分配，B-17/B-18）；上界 `< 2^62`（避开 CEP 预留段，B-21）。⇒ 事务层内部跨单元**无需命名空间翻译**、嵌套壳**无需逐层改写**。**NoC/fabric/PCIe 路径不得承载全局 handle**（B-22 截断）⇒ 保留各自本地 id，**显式豁免**（A-29）。
2. **`completion`** = **由父写入**的「父将如何处理本节点」：`NONE`(0) / `REASSEMBLE`(1) / `AGGREGATE`(2)。**根由 `parent == 0` 派生** ⇒ **取消 `role` 枚举**。非法组合：`completion ∉ {0,1,2}`、`NONE && sibling_total > 1`、`sibling_total == 0`、`sibling_index >= sibling_total` ⇒ fail-loud（A-21）。
3. **壳内 ChStream 跳 = 单 outstanding**（Phase 1~4）：壳与叶子之间同时最多 1 笔在途 ⇒ 期望 `handle` **独立已知** ⇒ **回声判据可证伪**（A-30）。⚠️ 多笔在途 ⇒ 壳只能靠响应自带的 `handle` 配对 ⇒ **循环论证** ⇒ 流水化叶子（CEP MSHR 类）**禁止包壳**。

### 关键场景
- **S1 · 两种叶子同语义**：一个「壳包 ChStream 叶子」的 `TlmUnit` 与一个「Packet 直连」的 `TlmUnit`，走**同一条**外部 Packet 边界语义，**共享同一断言组**。
- **S2 · 分水岭（外部跳）**：`strict` 模式下，对端 Packet 单元返回的响应**未带** `TxnBlock`（或 `handle == 0`）⇒ 本单元 codec 在**该响应解码时**抛 `TlmUnitBoundaryError`，消息含**本单元名**。
- **S3 · 分水岭（壳内跳）**：壳内 ChStream 跳的 Bundle `txn_handle == 0`（哨兵 = 未设置）而请求 `handle != 0` ⇒ 壳内 codec fail-loud。
- **S4 · 回声**：壳收到的响应 `handle` ≠ outstanding 请求的 `handle` ⇒ fail-loud（含 expected/actual）；**壳在打包响应前用 outstanding 的 `TxnBlock` 覆写**响应身份字段 ⇒ 叶子漏写无害，叶子写了**不同的非 0** `handle` ⇒ fail-loud。
- **S5 · 合法迟到（正向用例）**：`handle < next_issued_` 且**已出账本**的响应 ⇒ **合法迟到**（已完成/过期）⇒ ⛔ **不得** fail-loud；`handle >= next_issued_` 且不在账本 ⇒ 孤儿 ⇒ fail-loud。
- **S6 · 非回归**：`[cep]` / `[pcie]` / `[dgpu_soc_timing]` 全量绿；`--list-types` 输出**不变**（本 change 不新增 JSON 模块类型）。

## What Changes

**In Scope**（Phase 1 = ADR `P1`）：

- `include/core/txn_block.hh`（**新增**）：POD `TxnBlock`（8 字段 + 默认初始化器）+ `to_block()` / `from_block()` **唯一转换对** + `validate_block()` 合法性校验（A-21）。⚠️ 该文件**不依赖** `tlm/`（POD 只用 `cstdint`）⇒ 依 `include/core/AGENTS.md:87` 可落 `core/`。
- `include/ext/txn_block_ext.hh`（**新增**）：`TxnBlockExt : tlm_extension<TxnBlockExt>`（唯一 extension 薄包装）+ `get_txn_block()` / `replace_txn_block()`（后者负责 delete 旧指针，B-13）。⚠️ **依赖 `tlm/`** ⇒ 依同一条规则落 `ext/`（`include/core/*.hh` 现状**零** `#include "tlm/"`，不得破例）。
- `include/framework/transaction_tracker.hh`（**升级**，唯一真源）：`TransactionRecord` → `TxnRecord`（收 `TxnBlock`）· **删 `payload_` 裸指针** · **内部 `std::mutex`** · `allocate_handle()`（全局单调、`< 2^62`、单写者检查）· `upsert(block)` / `with_record(handle, fn)`（**不外泄 map 内指针**）· `next_issued_` 水位 · `remove(handle)`（完成即真删）· `reset_for_testing()` 二选一。
- `include/bundles/cache_bundles_tlm.hh`（**改版**）：`CacheReqBundle` / `CacheRespBundle` 身份字段按映射表改（删 `parent_id`，改名 3，新增 5）+ 谓词随之改（`is_root()` 改判 `parent_handle == 0`；分片谓词改由 `first`/`last` 承担）。
- **全仓 `Cache*Bundle` 使用者迁移**（51 文件）：字段改名 + 谓词改名，**同一 commit 收口**（单独一半改动 = 编译不过的中间态）。
- `include/ext/transaction_context_ext.hh`（**身份职责退役**）：移除 `transaction_id`/`parent_id`/`fragment_id`/`fragment_total`；`trace_log` 归账本 `hop_log`。
- `include/core/sim_object.hh` 的 `TransactionInfo`（**同批处置**）：身份字段移除。
- `include/core/packet.hh`（**改向 + 去静默回退**）：6 个身份 helper 改指向 `TxnBlock`（或删）；**取消两处静默回退**（`:88` / `:161`）；新增 `clone_for_split()`；`payload_resize` 仅**文档化**顺序约束（**不改行为**）。
- `include/core/tlm_unit.hh`（**新增**）：`class TlmUnit : public SimModule`，`tick()` **非 final** + `on_tick()` 默认钩子；叶子 = `SimModule` 壳（内部组合 `ChStreamModuleBase`）或纯 `SimObject` 的 Packet 叶子。
- `include/core/tlm_unit_codec.hh`（**新增**）：`to_block()`/`from_block()` 的边界用法 —— `strict` / `ingress` 双模式 + **壳强制覆写** + 四类 fail-loud（S2/S3/S4/S5）。
- `include/core/tlm_unit_error.hh`（**新增**）：`class TlmUnitBoundaryError : public std::runtime_error`，消息模板固定 `"[TlmUnit:<name>] <what>"`。
- `include/core/payload_type_registry.hh` + `src/core/payload_type_registry.cc`（**新增**）：单一定义单元的显式注册表（`type_id ≤ 255`）。
- `include/rtl/fragment_mapper.hh`（**改向**）：`TransactionContextExt` → `TxnBlock → beat_*`；`resp_pkt->set_transaction_id(beat.tid)` 退役。⚠️ **RTL 侧拍字段改名 + CppHDL AST 同步不在本 change**。
- 测试（**新增/改写**）：`test/test_tlm_unit_kernel.cc` 覆盖 A-1~A-31；既有 `[cep]`/`[pcie]` 测试随 Bundle 改版同步。
- 文档：`docs/architecture/15-tlm-unit-architecture.md` 的 **P1 行**加固定标记；`docs/architecture/02-transaction-architecture.md` §10 交叉引用更新。

**Out of Scope**：

- **ADR V-4 / V-5**（父→子聚合、嵌套拆分）⇒ Phase 2。
- **ADR V-8 / V-19①**（10k 事务池归零、账本上界压测）⇒ Phase 2。⚠️ **V-19② 的三态水位判别在 P1 内**（V-3d 的判据依赖它）。
- **ADR V-11**（`TxnBoundary` 禁域状态）⇒ Phase 3。
- **ADR V-6 / V-7 与 D5 R0~R5**（时间层 tiebreak、Event 泄漏、单钟断言）⇒ Phase 4。⚠️ B-8/B-9 是 Phase 4 必修项，**本 change 不动 `event_queue.hh`**。
- **Phase 5 前置**：流水化叶子（CEP MSHR 类）包壳 ⇒ 需**独立关联 token**（backlog）。
- **容器迁移**（`ComputeCluster` / `CepMeshInterconnect`）⇒ Phase 6。
- **任何冻结头的内容修改**（`ADR-DGPU-08` §2.4 的 4 头）⇒ **零 diff**；`pcie_bundles_tlm.hh` 的 `trans_id`（32-bit）**显式豁免**。
- `include/tlm/pcie/pcie_endpoint_ip.hh` 的重构 ⇒ 后续 change；本 change **不碰**。
- **RTL 拍字段改名 + CppHDL AST 同步** ⇒ 独立 change（牵动 submodule）。
- **跨 DSO 共享库句柄**（`libtxn_ledger.so` / `-fvisibility=hidden`）⇒ backlog；P1 只做**单写者检查**。
- `coherent_xbar_tlm.cc:50-65` 的既有手抄点迁移 ⇒ backlog（见 A-11）。
- `TransactionContextExt` 的**观测能力**（`export_path` 现状为空实现）⇒ 登记 backlog。

## Capabilities

- MUST：事务身份**只有一套** —— 唯一真源 = 全局 `TransactionTracker`，唯一线上投影 = POD `TxnBlock`；⛔ 不得新增第二个 extension（初版 `TxnIdExt` + `ProtoMetaExt` **已退役**）。
- MUST：`handle` 全局唯一（从 1 起、0 = invalid、`< 2^62`）、全生命周期**逐位不变**、**单写者**（只主 DSO 分配）。
- MUST：**I3 回声** —— 响应 `handle` 必须等于请求 `handle`（且 `sibling_index` 一致）；壳在打包响应前**用 outstanding 的 `TxnBlock` 覆写**响应身份字段。
- MUST：**I4 fail-loud** —— `handle == 0`，或 `handle` **未知**（`>= next_issued_` 且不在账本）⇒ `TlmUnitBoundaryError`（含单元名 + handle）；⛔ **不得**把「不在账本」直接当孤儿（`< next_issued_` = 合法迟到）。
- MUST：**I5 单点写入** —— 只有创建者（父）写事务上下文。
- MUST：跨边界一律 **deep copy**（入站即拷贝成 `TxnRecord`）；⛔ 禁止跨 `PacketPool::release` 保存 extension 或入站 `Packet*`（B-2/B-3）。
- MUST：`tick()` **非 final**，`TlmUnit` 自身子类可覆写（保留逃生门）。
- MUST：`Cache*Bundle` 身份字段与 `TxnBlock` **逐项一致**（映射表）；⛔ `Cache*Bundle` 不含事务级 fragment 字段（`parent_id`/`fragment_id`/`fragment_total`）。
- MUST：壳内 ChStream 跳在 Phase 1~4 **同时最多 1 笔在途**（否则回声判据恒真）。

## Impact

- MUST NOT：修改 `ADR-DGPU-08` §2.4 的 4 个冻结头（`cpptlm_emulator.h` / `pcie_endpoint_tlm.h` / `pcie_display_device.hh` / `pcie_bundles_tlm.hh`）。
- MUST NOT：修改 `include/core/event_queue.hh` 的排序语义 / 泄漏行为（属 Phase 4）。
- MUST NOT：复活 `TLMModule` 钩子或 `FragmentBuffer`（与 `ADR-X.19` 冲突）。
- MUST NOT：宣称「跨 `.so` 的 `type_id` 唯一」或「跨 DSO 的 `handle` 唯一」（静态库 per-DSO 副本，B-17/D4 退让条款；跨 DSO 分配 = **禁止项**）。
- MUST NOT：实现 `TransactionLedger` 聚合 / `TxnBoundary` / 时间层 tiebreak（本 change = Phase 1）。
- MUST NOT：新增 payload 级类型注册到 `--list-types`（那是**模块类型**通道，B-16）。
- ⚠️ **影响面诚实登记**：本 change **改 Bundle 结构体 + 退役 3 套身份载体** ⇒ 触达 `Cache*Bundle` 使用者 **51 文件**、`FragmentMapper` **57 处**、`TransactionContextExt` **15 文件**、`Packet` 事务 helper **34 处**。⇒ 这不是「纯新增」change（初版 A-17 的「PoC 只新增不替换」**不再成立**）。

## Acceptance

> **判据口径（metis 采纳 · 关键）**：
> ① **存在性类判据只作辅助**，**主判据是行为类**（异常类型 / 消息 / 触发时机 / 定位）。
> ② **所有 `git diff` 类判据必须钉基线**（A-12/A-13）—— ⛔ 禁用 `git diff HEAD`（提交后恒绿）；照抄 `test/test_cep_module_factory_seam.cc:39-65` 的 `run_git` + fail-loud 范式。
> ③ **基线 commit 由 tasks.md 记录**，运行时读环境变量 `TLM_UNIT_BASELINE_COMMIT`（缺省取 `git merge-base origin/main HEAD`）。
> ④ **不得用恒真判据**（如「两个 TU 同名注册返回同一 id」在单链接单元下必然成立；「两个 DSO 各自 handle=1」在单进程测试里造不出来 ⇒ 用**可制造状态**）。
> ⑤ **正向用例与负向用例成对**：凡「X ⇒ fail-loud」的判据，必须同时给「合法情形 ⇒ **不** fail-loud」的用例（否则实现可以用「一律抛」通过）。

- [ ] **A-1**（V-1 · **编译期证明为主**）：`include/core/tlm_unit.hh` 存在；测试内含 `static_assert(std::is_base_of_v<SimModule, TlmUnit>)` **且** `static_assert(!std::is_base_of_v<ChStreamModuleBase, TlmUnit>)`（**证明**无多继承菱形，而非 grep）；并定义 `struct TickOverrideProbe : TlmUnit { void tick() override {} };` —— **该文件编译通过即证 `tick()` 非 final**；`on_tick()` 默认实现为空且可覆写。辅助判据：`grep -n "class TlmUnit" include/core/tlm_unit.hh` 命中。
- [ ] **A-2**（V-2 · **同断言组** · **重写**）：`test/test_tlm_unit_kernel.cc` 中存在**一个共享断言函数**（如 `run_external_boundary_semantics(TlmUnit& unit, const char* unit_name)`），被**两个** `TEST_CASE`（壳包 ChStream 叶子 / Packet 直连）调用 —— ⛔ **不得**写成两套手写断言。断言组**必须共同满足**：① 请求进入后 `on_tick()` 被调用**恰好一次**；② 出向响应**恰好 1 个**；③ 响应携带 `TxnBlock`，且 `handle == 请求的 handle`、`parent == 请求的 parent`、`sibling_index == 请求的 sibling_index`（**I2/I3**）；④ 响应 `type_id` / `len` 与请求一致（**唯一投影无有损**）。⚠️ **删除**初版的「`root_tid` 相同 + `role == ROOT`」（`role` 已退役）。
- [ ] **A-3**（V-3a · **分水岭 · 外部跳** · **重写**）：`strict` 模式下，**对端 Packet 单元**返回的响应 Packet **未带** `TxnBlock` extension，或 `handle == 0` ⇒ 本单元 codec 在**该响应解码时**抛 `TlmUnitBoundaryError`，消息**含本单元名**（`REQUIRE_THROWS_WITH(..., ContainsSubstring(unit_name))`）。⚠️ **正向配套**：同一 codec 对**合法**响应**不抛**（A-2 的共享断言组即正向面）。
- [ ] **A-4**（V-3b · **分水岭 · 壳内跳** · **重写**）：壳内 ChStream 跳使用 `CacheReqBundle`/`CacheRespBundle` 的**身份字段块**（映射表 8 字段）；「缺身份」定义为**哨兵** `txn_handle == 0`（而请求 `handle != 0`）⇒ 壳内 codec 抛 `TlmUnitBoundaryError`，消息含单元名。⚠️ **删除**初版的「⛔ 不改任何 Bundle 结构体」—— 与 `ADR-X.20` **D9** 冲突；正确判据 = Bundle 身份字段**按映射表改版**（A-23）。
- [ ] **A-5**（**fail-loud 契约化**）：`TlmUnitBoundaryError` 的消息模板**固定**为 `"[TlmUnit:<name>] <what>"`；`<name>` 取单元的**装配路径**（`internal_path`，同名单元不失效）；**「首个响应」= 每次响应解码的首次校验即抛**（⛔ 不缓存失败、不重试掩盖）。⚠️ **不经 `EventQueue::run()`**（B-8：`run()` 无 try/catch）⇒ 测试**直接调用 codec**，并在 `design.md` 声明 `run()` 的异常传播行为（属 Phase 4 议题）。
- [ ] **A-6**（**唯一载体** · **重写**）：身份载体**只有一套** —— `TxnBlock`（落 `include/core/txn_block.hh`，POD：`static_assert(std::is_trivially_copyable_v<TxnBlock>)`）；`TxnBlockExt` 是**唯一** extension，且**不含** `TxnBlock` 之外的业务字段。判据：① 仓内**不存在** `TxnIdExt` / `ProtoMetaExt`（`grep -rn "class TxnIdExt\|class ProtoMetaExt\|TxnRole" include/ src/ test/` **无命中**）；② `include/ext/transaction_context_ext.hh` **不再含** `transaction_id`/`parent_id`/`fragment_id`/`fragment_total`（**删除**初版的「零 diff」要求 —— 与 D2「身份职责退役」冲突）；③ 测试断言 `TxnBlock{}` 全 0 且 `is_trivially_copyable`。
- [ ] **A-7**（**注册表 · 判别力**）：`payload_type_registry` 定义**不在 header**（落 `src/core/payload_type_registry.cc`）；行为用例：① **幂等** —— 同名注册两次 ⇒ 返回**同一 id**；② **异名** ⇒ 返回**不同 id**（**排除**「恒返回 0」的退化实现）；③ 第 **257** 个注册 ⇒ **fail-loud**（合法 id = `0..255` 共 256 个，与 V-13「`type_id > 255` ⇒ fail-loud」同口径）。⚠️ **不写**「两个 TU 同名返回同一 id」（B-17 静态库 ⇒ 恒真、无判别力）。⚠️ **不禁止** header `inline` 函数内 static（仓内既有范式 `include/AGENTS.md:29,52`）—— 但若采用须证明**静态初始化顺序安全**（A-8）。
- [ ] **A-8**（**静态初始化顺序**）：若注册表用**函数内 `static`**（Meyers singleton）⇒ 全局 `register_type` 调用（发生在 `main` 之前）**必须可见** —— 用例：两个 TU 的全局注册在 `main` 前完成后均可查到 ⇒ 证明是 Meyers singleton 而非 file-scope 全局（后者会 SIOF）。⚠️ **与 A-7 的 ② 联用**：二者合起来才排除「恒返回 0」与「SIOF」两种退化。
- [ ] **A-9**（**`payload_resize`**）：**只做文档化顺序约束**（必须先于写数据），**不改其行为**；判据：`include/core/packet.hh` 的 `payload_resize` 处有显式注释写明该约束；**新增 1 个单测**证明「先 resize 再写 ⇒ 数据正确」（B-7：该函数当前**零调用点** ⇒ 本单测是首个）。⚠️ **不要求**「增长后保留原数据」（行为变更，超出本 change）。
- [ ] **A-10**（**extension 生命周期** · **重写**）：`PacketPool::acquire()` → attach `TxnBlockExt` → `release()` → 再 `acquire()` ⇒ `get_extension<TxnBlockExt>() == nullptr`（B-3）⇒ **证明无跨 release 残留**；且 codec 对 `set_extension` 返回的**旧指针**正确处理（B-13）⇒ ASan 干净、无泄漏。⛔ 禁止「把 extension / 入站 `Packet*` 存进跨拍结构」⇒ codec **入站即拷贝成 `TxnRecord`**（B-2 的 UAF 面）。⚠️ **正向配套**：同一 `Packet` 存活期内 extension **可读**（证明判据不是「一律 nullptr」）。
- [ ] **A-11**（**`clone_for_split()`** · **重写**）：`Packet::clone_for_split()` 存在且为**新增的 deep-copy 入口**；断言：标量字段逐一相等、`payload` **深拷贝**（改源 buffer 不影响副本）、**`TxnBlock` 随之克隆且逐位相等**（`handle` 不变 ⇒ I2）。⚠️ **不写**「唯一拷贝入口」（既有手抄点 `coherent_xbar_tlm.cc:50-65` **不在本 change 内**）⇒ 迁移登记 backlog。
- [ ] **A-12**（**冻结守卫 · 钉基线**）：判据用 `git diff --name-only "$BASELINE" -- <paths>`（`BASELINE` 取 `TLM_UNIT_BASELINE_COMMIT`，缺省 `git merge-base origin/main HEAD`），**⛔ 禁用 `git diff HEAD`**；`run_git` 在 git 失败时**抛异常**（不得把「git 出错」判成「未改动」）。`<paths>` = `include/abi/cpptlm_emulator.h` + `include/tlm/gpu/pcie_endpoint_tlm.h` + `include/tlm/gpu/pcie_display_device.hh` + `include/bundles/pcie_bundles_tlm.hh`（**4 头冻结集**）⇒ **输出为空**。⚠️ `include/tlm/pcie/pcie_endpoint_ip.hh` **不是** §2.4 冻结集（只被 Catch2 向量守着）⇒ 本 change 同样**零 diff**，但**措辞不称其为「冻结面」**。
- [ ] **A-13**（**范围纪律 · 钉基线** · **重写**）：`git diff --name-only "$BASELINE" -- <paths>` 输出**不含**：`include/core/event_queue.hh`、`include/tlm/pcie/pcie_endpoint_ip.hh`、4 个冻结头（对 D5/D7 语义零触碰）。⚠️ **删除**初版的「不含 `include/ext/transaction_context_ext.hh`」—— **反面要求**：该文件的身份四字段**必须**在本 change 内移除（A-22）；同理 `include/bundles/cache_bundles_tlm.hh` **必须**被改（A-23）、`include/core/packet.hh` **必须**被改。
- [ ] **A-14**（**构建面**）：`src/CMakeLists.txt` 的 `CORE_SOURCES` **显式列举** `core/payload_type_registry.cc`（⛔ 禁 GLOB）⇒ `grep -n "core/payload_type_registry.cc" src/CMakeLists.txt` 命中。⚠️ 新增测试源由 `test/CMakeLists.txt` 的 `file(GLOB TEST_SOURCES "test_*.cc")` 自动收录；但 `ctest` 按 **tag 显式注册** ⇒ 须在 `test/CMakeLists.txt` 的 ctest 表**显式注册** `[tlm_unit]`（判据：文件中出现该 tag 字符串）。
- [ ] **A-15**（**非回归**）：`./build.sh && ./test.sh --mode off` 全绿；`[cep]` / `[pcie]` / `[dgpu_soc_timing]` 三标签全量无回归（⚠️ **Bundle 改版必然触达 CEP 使用者** ⇒ 这条是硬门）。`--list-types` 输出**不变**（本 change 不新增 JSON 模块类型，B-16）。
- [ ] **A-16**（**文档同步**）：`docs/architecture/15-tlm-unit-architecture.md` 的 **P1 行**加**固定文本**（含 change 名 + 日期），`grep -n "P1 .*cpptlm-tlm-unit-kernel" docs/architecture/15-tlm-unit-architecture.md` 命中；`docs/architecture/02-transaction-architecture.md` §10 交叉引用与实际实现一致；`bash scripts/test/docs_sync_check.sh --strict` + `python3 scripts/test/agents_md_lint.py --all --strict` 通过。
- [ ] **A-17**（**回滚面** · **重写**）：本 change 属**替换型**（Bundle 身份字段改版 + 3 套载体退役 + `Packet` helper 改向）⇒ **不能**单独 revert 任一文件（会留下编译不过的中间态）；判据：`design.md` 声明「**改版 + 使用者 + 测试同 commit 收口**」，且回滚方案 = **一次 revert 整个 change 的 commit 集**（回到 `TLM_UNIT_BASELINE_COMMIT`）。⚠️ **删除**初版的「PoC 只新增不替换」（与 D9/D2 冲突）。
- [ ] **A-18**（**边界情况**）：① **零子单元** ⇒ `on_tick()` 仍被调用**恰好一次**（⛔ 不因空集合早退）；② **嵌套 `TlmUnit`** ⇒ 递归 `tick()` 深度上限遵循 `SimModule::MAX_DEPTH = 8`，**不新增**无界递归；③ **同名单元** ⇒ 错误消息取**装配路径**（A-5）；④ **异常不经事件循环** ⇒ A-5 的 codec 失败路径**不被 `EventQueue::run()` 包裹**（B-8）。
- [ ] **A-19**（V-3c · **回声校验** · **新增**）：壳内响应 `handle` ≠ outstanding 请求的 `handle` ⇒ fail-loud（消息含 expected/actual）；**且 `sibling_index` 参与校验** ⇒ 乱序错配的兄弟响应不得静默聚合。⚠️ 机制 = **壳在打包响应前用 outstanding 的 `TxnBlock` 覆写**响应身份字段 ⇒ 用例：① 叶子**漏写**（全 0）⇒ 壳覆写后**通过**；② 叶子写了**不同的非 0** `handle` ⇒ fail-loud；③ 叶子写了**相同** `handle` 但 `sibling_index` 不同 ⇒ fail-loud。⚠️ ⛔ **不写**「漏写编译不过」（`CacheRespBundle` 有默认构造 + 公开字段 ⇒ 该断言不可实现）。
- [ ] **A-20**（V-3d + V-19② · **三态水位** · **新增**）：账本条目在事务**完成且无待收响应**后**真删**；三态由单调水位 `next_issued_` 判别：① `handle < next_issued_` 且**不在**账本 ⇒ **已完成/过期** ⇒ **不** fail-loud（**正向用例**：先完成一笔，再投一份同 `handle` 的迟到响应，断言**不抛**）；② `handle >= next_issued_` 且**不在**账本 ⇒ **未知** ⇒ fail-loud（**负向用例**：凭空构造大 `handle`）；③ 在账本内且未完成 ⇒ 正常处理。⚠️ ⛔ **不得**用「不在账本 ⇒ 一律 orphan」的简化实现（那会让合法迟到响应被误杀 ⇒ A-20① 会红）。⚠️ **无 DSO 豁免**（`handle` 全局唯一 ⇒ 判定全局有效）。
- [ ] **A-21**（V-13 + V-21 · **非法值 / 零值矩阵** · **新增**）：以下**逐一** fail-loud（`TlmUnitBoundaryError`），且**合法对应值不抛**：① `type_id > 255`；② `len > 65535`；③ `completion ∉ {0,1,2}`；④ `completion == NONE && sibling_total > 1`；⑤ `sibling_total == 0`；⑥ `sibling_index >= sibling_total`；⑦ `completion == REASSEMBLE && sibling_total < 2`；⑧ `flags != 0`（Phase 1）；⑨ `sibling_total > 64`（`arrived_mask` 定宽 `uint64_t`）。零值语义：`TxnBlock{}` 全 0；`handle == 0` 在边界**视同缺失**（与「未携带」等价 ⇒ A-3）。
- [ ] **A-22**（V-14 · **旧载体退役** · **新增**）：按真源 §4.6 **逐项处置表**核对，每行给一条工具证据：① `TransactionContextExt` 身份四字段**不存在**（`grep -nE "\b(transaction_id|parent_id|fragment_id|fragment_total)\b" include/ext/transaction_context_ext.hh` 无命中，注释除外）；② `TransactionInfo`（`include/core/sim_object.hh`）身份字段**不存在**；③ `Packet` 的 `get_transaction_id()` / `get_group_key()` **不再回退 `stream_id`**（`grep -n "return stream_id" include/core/packet.hh` 无命中）；④ `Packet::set_transaction_id()` **不再**自动创建 `TransactionContextExt`；⑤ `packet.hh` 的身份 helper 全部改指向 `TxnBlock`（或已删）。⚠️ **`ingress` 模式路径**（缺 `TxnBlock` 的 legacy 入口）属**豁免**（自动分配 + 打标记）⇒ 须落**白名单 + 只减不增**（`design.md` 声明），否则判据不可证伪。
- [ ] **A-23**（V-15 + V-16 · **唯一投影 + 映射表** · **新增**）：`Cache*Bundle` 的身份字段与 `TxnBlock` **逐项一致**（8 行）：① 字段存在性 —— `txn_handle`(64) / `parent_handle`(64) / `sibling_index`(8) / `sibling_total`(8) / `completion`(8) / `type_id`(8) / `payload_len`(16) / `flags`(8)；② **禁词** —— `grep -nE "\b(parent_id|fragment_id|fragment_total)\b" include/bundles/cache_bundles_tlm.hh` 无命中（注释除外）；③ 拍语义字段 `first`/`last` **保留**（B-24）⇒ ⛔ 不得被②判红；④ `Chan`-级转换 —— `to_block(bundle)` / `from_block(block, bundle)` 双向**往返相等**（8 字段逐一、含 `ch_uint` 宽度截断检查）。⚠️ **只覆盖 `Cache*` 族**；其余族（`Cr*` / `Dma*` / `PcieDllp*` / `Dgpu*` / `CohIfBundle` / `NoCFlitBundle`）**不承载**全局 `handle`（A-29）。
- [ ] **A-24**（V-17 · **全局 handle 语义** · **新增**）：**相对判据**（⛔ 不得用「首值 = 1」—— 多 `TEST_CASE` 同进程时顺序依赖）：① 同一进程内**严格单调递增**；② **同一 epoch 内不复用**；③ `reset_for_testing()` **二选一**并落判据：**(a)** 账本非空 ⇒ **fail-loud**（拒绝 reset），或 **(b)** 引入 epoch（旧 epoch 句柄判为**过期**而非复用）；④ 计数器**上界 `< 2^62`**，触顶 ⇒ fail-loud（不得回绕）—— 用例：把内部计数器置到 `(1ULL<<62)-1` 后分配 ⇒ 抛异常（**可制造状态**，须提供测试钩子）。
- [ ] **A-25**（V-18 · **无裸 payload 指针** · **新增**）：`TxnRecord`（原 `TransactionRecord`）**不再持有** `tlm_generic_payload*` ⇒ `grep -n "tlm_generic_payload\*" include/framework/transaction_tracker.hh` 无命中；且跨 `PacketPool::release` 的账本条目在 ASan 下无 UAF（用例：登记 → release Packet → 查询记录 ⇒ 不崩、无 UAF 报告）。
- [ ] **A-26**（V-20 · **发送失败 fail-loud** · **新增**）：`OutputStreamAdapter::send()` 返回 false（序列化失败 / port 空）⇒ **必须**在 `TlmUnit` 边界被检查并 fail-loud（否则事务在链路上**静默消失**，B-23）⇒ 行为用例：构造序列化失败（`len < sizeof(Bundle)` 或空 port）并断言报错。⚠️ **正向配套**：正常发送 ⇒ 不抛。
- [ ] **A-27**（V-22 · **并发安全** · **新增**）：`TransactionTracker` 加内部 `std::mutex`；用例：N 线程（≥4）并发 `allocate_handle()` + `upsert()` ⇒ ① **无 TSAN 报告**（`-fsanitize=thread` 构建下运行该用例；⚠️ 若 CI 无 TSAN 构建 ⇒ 退化为：并发分配 **handle 无重复** + 账本条目数一致，并在 `design.md` 声明该退化），② 无账本撕裂。
- [ ] **A-28**（V-23 · **CEP 命名空间共存** · **新增**）：CEP 的本地事务命名空间（`kEvictTxnBase = 1ULL << 62` / snoop 高位定位）与全局 `handle` **并存且不冲突** ⇒ ① 全局 handle 空间**不与** CEP 预留段重叠（`>= 2^62` 永不产生，见 A-24④）；② `[cep]` 既有事务**不被判为「孤儿」**（A-20 的判定对 CEP 路径不误杀）⇒ 用例：`[cep]` 全量绿 + 一条显式「CEP 本地 id 不走 `TxnBlock` 判定」的断言。
- [ ] **A-29**（V-24 · **窄字段豁免** · **新增**）：**全局 `handle` 不得走窄字段路径** ⇒ 判据按 **Bundle 类型名枚举**（不按「已列清单」）：`Cache*`（64-bit，**承载** handle）· `NoCFlitBundle`（64-bit）· `Cr*`（8-bit）· `Dma*`（32-bit `tag`）· `PcieTlpBundle`（32-bit `trans_id`）· `PcieDllp*`（32-bit `trans_id`）· `Dgpu*`（32-bit `trans_id`）⇒ **后 5 族不得出现 `txn_handle`/`parent_handle`**（`grep` 逐族核）；且 B-22 的截断点（`vram_noc_adapter` / `sdma_noc_adapter` / `pcie_requester_engine` / `pcie_completer_engine` / `pcie_tlp_wire_bundle`）**不新增** `handle` 传递。
- [ ] **A-30**（V-25 · **单 outstanding** · **新增**）：壳内 ChStream 跳在 Phase 1~4 **同时最多 1 笔在途** ⇒ 断言：壳同时持有多笔 outstanding ⇒ **fail-loud**（⇒ A-19 不会退化为恒真判据）。⚠️ 判据必须**可证伪**：单笔在途时 A-19② 的「叶子写错 handle」**确实**被捕获（若实现改成「一律用 outstanding 覆写、完全不校验」⇒ A-19② 必须红）。
- [ ] **A-31**（V-26 · **单写者** · **新增**）：**跨 DSO 分配 `handle` = 禁止项** ⇒ 装配期检查（当前 DSO ≠ 定义 DSO ⇒ 拒绝分配）⇒ 判据：① 定义 DSO 内分配正常；② 「非定义 DSO」入口被调用 ⇒ fail-loud（**须提供可注入的测试钩子** —— 单进程测试造不出第二个 DSO，故用「判定函数 + 伪造 DSO 身份」的可制造状态；⛔ 不得写成「启动 dlopen 插件」）；③ 同一进程内 `handle` 全局唯一（不出现两个分配器各发 `handle=1` —— 由 A-24① 覆盖）。

### AC ↔ ADR Verification 映射

| AC | ADR 判据 | Phase | 状态 |
|---|---|---|---|
| A-1 | V-1 | P1 | 保留 |
| A-2 | V-2 | P1 | **重写**（`role` 退役 ⇒ 改判 `handle` 回声） |
| A-3 | V-3a | P1 | **重写**（`TxnIdExt` ⇒ `TxnBlock`；加正向配套） |
| A-4 | V-3b | P1 | **重写**（删「不改 Bundle」；哨兵改 `txn_handle`） |
| A-5 | —（契约化） | P1 | 保留 |
| A-6 | —（唯一载体） | P1 | **重写**（载体分立 ⇒ 唯一载体） |
| A-7 / A-8 | V-12 | P1 | 保留 |
| A-9 | —（`payload_resize`） | P1 | 保留 |
| A-10 | —（extension 生命周期） | P1 | **重写**（`TxnIdExt` ⇒ `TxnBlockExt`） |
| A-11 | —（`clone_for_split`） | P1 | **重写**（加 `TxnBlock` 克隆断言） |
| A-12 | V-10 | P1 | 保留 |
| A-13 | —（范围纪律） | P1 | **重写**（`transaction_context_ext.hh` 从「零 diff」改为「必须改」） |
| A-14 / A-15 / A-16 | V-9 | P1 | 保留 |
| A-17 | —（回滚面） | P1 | **重写**（只新增 ⇒ 替换型） |
| A-18 | —（边界情况） | P1 | 保留 |
| A-19 | V-3c | P1 | **新增** |
| A-20 | V-3d + V-19② | P1 | **新增** |
| A-21 | V-13 + V-21 | P1 | **新增** |
| A-22 | V-14 | P1 | **新增** |
| A-23 | V-15 + V-16 | P1 | **新增** |
| A-24 | V-17 | P1 | **新增** |
| A-25 | V-18 | P1 | **新增** |
| A-26 | V-20 | P1 | **新增** |
| A-27 | V-22 | P1 | **新增** |
| A-28 | V-23 | P1 | **新增** |
| A-29 | V-24 | P1 | **新增** |
| A-30 | V-25 | P1 | **新增** |
| A-31 | V-26 | P1 | **新增** |
| —（Out of Scope） | V-4 / V-5 / V-8 / V-19① | P2 | 后续 change |
| —（Out of Scope） | V-11 | P3 | 后续 change |
| —（Out of Scope） | V-6 / V-7 | P4 | 后续 change |

⚠️ **ADR 内联标注的偏差登记**：`V-13` 在 ADR 正文写作「AC A-8」、`V-3b` 写作「AC A-4 修订」—— 前者属初版编号（A-8 实际是注册表 SIOF），本 proposal 以**上表**为唯一编号真源（ADR 正文按不可变纪律不改，差异在此登记）。
