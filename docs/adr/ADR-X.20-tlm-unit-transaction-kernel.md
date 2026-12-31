# ADR-X.20: TlmUnit 事务层内核（Packet 边界 + 单元内事务账本 + 分层时序）

## Status

Accepted — **2026-12-02 修订版**（D2/D3/D4 重写 + 新增 D9 + metis/oracle/critic 三审闭环）。取代关系**已随本 ADR 转已决生效**（`ADR-X.1` / `ADR-X.6` / `ADR-X.7` / `ADR-X.8` 的 `## Status Update`）；change 侧 AC 重新对齐（8 条）属 change 义务，不阻塞本 ADR。

> ⚠️ **状态行书写约束**（机械闸 `scripts/docs/gen_adr_index.py`）：状态源 = `## Status` 之后**首个非空行**；判定取该行中**词表命中的最后一个** ⇒ 状态词**必须放在行尾**，后续说明文字**不得**再出现 `Accepted`/`Proposed`/`已签发`/`已实施`/`已确认`/`起草中`/`部分实施`/`提案`/`待确认` 等词。

- 初版（2026-12-02）：oracle 咨询 + 评审闭环；critic 复审 APPROVE_WITH_CONDITIONS，0 BLOCKER。
- 本修订（2026-12-02）：**身份载体收敛为一套** + **Fragment 层级归属**。审稿记录见 `.rddf/reviews/ADR-X.20.md`。

## Metadata

- **Author**: architect（build agent · architect mode）
- **Parent**: 无（新增决策）。**取代** BlueModule 计划（`.rddf/plans/20261201-blueprint-module-unification.md` 所声明的 `ADR-X.18`，**从未签发**）；与 `ADR-X.8`（分片设计）、`ADR-X.19`（TLMModule 删除）的关系见「关联」。
- **关联 change**: `openspec/changes/cpptlm-tlm-unit-kernel/`（已立项）。⚠️ **其 AC 需按本修订重新对齐** —— **A-2 / A-3 / A-4 / A-6 / A-10 / A-11 / A-13 / A-17（8 条）** 基于已退役的 `TxnIdExt` 载体或旧的不变式（详见「Status Update」）。
- **AC 映射**: 本文件 Verification 章 V-1~V-26 为前瞻判据；逐条对应 change AC 见各条标注。
- **审稿报告**: `.rddf/reviews/ADR-X.20.md`
- **序号说明**: `ADR-X.18` 为被取代的 BlueModule 计划保留；本 ADR 取 `X.20`（避免重编号风险）

---

## Context（背景与问题）

### 事实基础（全部读码实测，非推断）

| # | 事实 | 位置 |
|:--:|---|---|
| F-1 | `TransactionContextExt` 已有 `parent_id` / `fragment_id` / `fragment_total`，但**无** `root_tid` / `split_role` / 每跳时间戳 | `include/ext/transaction_context_ext.hh:22-26` |
| F-2 | `Packet` 已有 `original_req` / `dependents`，但只用于延迟统计 / 池引用计数 / xbar 拷贝，**无**拆分聚合逻辑 | `include/core/packet.hh:52-53`；`include/core/master_port.hh:23-24`；`include/core/ext/packet_pool.hh:144-147` |
| F-3 | **ChStream 出向丢元数据**：`OutputStreamAdapter::send` 用 `PacketPool::acquire()` **新建** Packet、只 `serialize_bundle` 写数据、`stream_id` 默认 0，**不携带 `TransactionContextExt`** | `include/framework/stream_adapter.hh:136-162` |
| F-4 | **ChStream 入向秒回收**：`ChStreamTargetPort::recvReq` 在 adapter 处理完**立即** `PacketPool::release(pkt)` | `include/core/chstream_port.hh:67-73` |
| F-5 | `tlm_generic_payload::reset()` **delete 全部 extension**；`PacketPool::acquire` 每次 reset 两次、`release` 再 reset | `include/tlm_legacy/tlm_stub.hh:155-168`；`include/core/ext/packet_pool.hh:70-82,150-160` |
| F-6 | `EventQueue` 比较器**只比 `fire_time`**；`run()` 处理完**从不 delete** `Event*` | `include/core/event_queue.hh:37-57` |
| F-7 | 每个 `SimObject` 每拍调度一个 `TickEvent`；`TickEvent::process` 调 `tick()` 后重新调度 | `include/core/sim_object.hh:115-117,584-587` |
| F-8 | `SimModule::tick` 默认递归子模块（同拍同步） | `include/core/sim_module.hh:215-220` |
| F-9 | `ChStreamModuleBase : SimObject` 与 `SimModule : SimObject` 是**兄弟**（非虚继承） | `include/core/chstream_module.hh:26`；`include/core/sim_module.hh:31` |
| F-10 | `CpuCluster::tick` 与 `PcieEndpointIP::tick` 均覆写 `tick()`（后者带显式定序 INV-3） | `include/tlm_legacy/cluster/cpu_cluster.hh:54`；`include/tlm_legacy/pcie/pcie_endpoint_ip.hh:113-114` |
| F-11 | `DGpuBoard` 自持 `EventQueue`；`main.cpp` 另有 `EventQueue` ⇒ 「全局唯一时钟」当前**不成立** | `src/tlm/gpu/dgpu_board_shell.cc:45-50`；`src/main.cpp:134` |
| F-12 | 33 个 Bundle 类型；`bundle_serialization` 只是同类型 memcpy | `include/bundles/`；`include/bundles/bundle_serialization.hh:24-38` |
| F-13 | 冻结面实况：`cep_freeze_check.sh` 的 `FROZEN_GLOBS` **不含** PCIe/Bundle 头；实际仅 `test_cep_module_factory_seam.cc` 守 `pcie_endpoint_ip.hh`（frozen 向量）与 `cpptlm_emulator.h`（独立 TEST_CASE），另 3 条路径是**不存在的旧路径**（恒绿） | `scripts/test/cep_freeze_check.sh:46-173`；`test/test_cep_module_factory_seam.cc:114-142` |
| F-14 | `set_data_length` 是 **delete[] + new + memset**；`Packet::payload_resize` 因此是「清空」而非「扩容」 | `include/tlm_legacy/tlm_stub.hh:220`；`include/core/packet.hh:234-239` |
| F-15 | 仓内存在 **5 套**事务身份/账本实现，字段集互不相同：`TransactionContextExt`（extension）· `TransactionTracker`/`TransactionRecord`（全局账本）· Bundle 四元组（wire）· `Packet::stream_id` + `get_transaction_id()`（静默回退）· `TxnIdExt`（初版新增，最弱） | `include/ext/transaction_context_ext.hh:22-30`；`include/framework/transaction_tracker.hh:17-35,51-56,305`；`include/bundles/cache_bundles_tlm.hh:39-42`；`include/core/packet.hh:82-89`；`include/ext/txn_id_ext.hh:25-28` |
| F-16 | `TransactionContextExt` **非 POD**（`std::string`×2 + `std::vector<TraceEntry>`）⇒ 无法进 Bundle（`serialize_bundle` 是整结构 `memcpy`）⇒ **它天生不能当 wire format** | `include/ext/transaction_context_ext.hh:22-30`；`include/bundles/bundle_serialization.hh:22-27` |
| F-17 | `TransactionTracker` **已是全局单例账本**：全局 id 分配器 `next_transaction_id_ = 1`（从 1 起）· `parent_child_map_` · `link_transactions` · `set_fragment_info` · `hop_log`；⚠️ `TransactionRecord::payload_` 存**裸 payload 指针**（跨 `PacketPool::release` ⇒ UAF） | `include/framework/transaction_tracker.hh:17-35,51-56,167,192,305` |
| F-18 | `fragment_id` **同名两义**：TLM Bundle 注释 = 「当前**拍**序号」；`TransactionContextExt` 注释 = 「**分片**序号」⇒ `FragmentMapper` 正是在两套语义之间搬运 | `include/bundles/cache_bundles_tlm.hh:41`；`include/ext/transaction_context_ext.hh:23`；`include/rtl/fragment_mapper.hh:22-32` |
| F-19 | RTL 路径**响应方向丢弃分片序号**：`fragment_id = 0; fragment_total = 1;` ⇒ 分片请求的响应在 RTL 路径上已失真 | `src/rtl/hybrid_cache_wrapper.cc:73-75` |
| F-20（外部先例） | gem5 **无事务链结构**：身份 = **对象指针**（`Packet::id = (PacketId)_req.get()`）· 一父多子靠 `MSHR::TargetList`（FIFO）· 唯一 stack 是 per-hop `Packet::senderState`（**回程簿记**，非事务链）· **无 fragment id** · 拆分 = copy-on-split（兄弟**不可辨识**）· `Request::RequestID` / `CoherenceRequestUnit` 在上游**不存在** | gem5 `v25.1.0.0`：`src/mem/packet.hh:74,374,878`；`src/mem/cache/mshr.hh:129-140`；`src/mem/packet.hh:460-472`；`src/mem/request.hh:621` |
| F-21 | ⚠️ **事实修正**：`pcie_bundles_tlm.hh` **含** `trans_id`（**32-bit**）+ `requester_id`（16-bit）⇒ 本 ADR 初稿「该文件不含事务身份字段（已核）」的说法**错误**（当时只 grep `transaction_id|parent_id|fragment_id|fragment_total`，漏 `trans_id`） | `include/bundles/pcie_bundles_tlm.hh:45,68-69` |
| F-22 | ⚠️ **真实并发**：`DGpuBoard::sim_loop` 与 coalesce timer 各跑在 `std::thread`（`dgpu_board_shell.cc:211,257`）· ABI 线程注入受 `inject_mu_` 保护（`:66,76,415+`）· `PacketPool::get()` 自带 `std::mutex`（`packet_pool.hh:19,63,105,141`）⇒ **「全局单例 ⇒ 单线程」不成立** | 同左 |
| F-23 | **CEP 已预留独立事务命名空间**：snoop 用**独立命名空间**（高位定位）· eviction 用 `kEvictTxnBase = 1ULL << 62` 独立段（明写「与 core 分配的 txn 不重叠」）⇒ **全局 handle 空间必须避开高位段** | `include/tlm_legacy/cep/cohif_responder.hh:21`；`include/tlm_legacy/cep/stub_cache_endpoint.hh:51,120,127` |
| F-24 | ⚠️ **窄字段截断**：NoC/fabric 路径把事务 id 截断 —— 64→**32**（`vram_noc_adapter.hh:70`）· 64→**16**（`sdma_noc_adapter.hh:85`）· 再 32→64 放大（`vram_noc_adapter.hh:105`，丢失不可恢复）⇒ **全局 64-bit handle 不能走这些路径** | 同左 |
| F-25 | **响应发送失败静默**：`OutputStreamAdapter::send()` 返回 false（序列化失败 / `port` 空 / `len < sizeof(Bundle)`）被调用点普遍忽略 ⇒ 事务在链路上**静默消失** | `include/framework/stream_adapter.hh:136-162` |
| F-26 | **同一组 4 个身份字段被复制到 3 个结构**：`TransactionContextExt` · `TransactionInfo`（`sim_object.hh:39-48`，字段名与语义完全同构）· Bundle 四元组 ⇒ 实为 **7 套**载体；`Packet` 另有 **7 个** helper（**6 个身份** `get/set_transaction_id`·`get_parent_id`·`set_fragment_info`·`is_fragmented`·`get_group_key` + `add_trace`），其中**两处**静默回退到 `stream_id`（`:88` `get_transaction_id` / `:161` `get_group_key`） | `include/core/sim_object.hh:39-48`；`include/core/packet.hh:82-171` |
| F-27 | **拍语义在 TLM 侧也存在**：`CacheRespBundle.first/last`（`cache_bundles_tlm.hh:93-94`）· `Compute*Bundle.first/last`（`compute_bundles_tlm.hh:81-82`）· `NoCFlitBundle.flit_index/flit_count`（`noc_bundles_tlm.hh:40-41`）⇒ **「拍层只留 RTL 侧」是假陈述** | 同左 |

### 四个结构性问题

1. **事务元数据过不了 ChStream 边界**（F-3/F-4/F-5）：出向新建 Packet 不带 tid，入向包被秒回收。任何「把 root/split/role 放在 payload extension 上等子响应」的模型，在包回收时静默蒸发。
2. **`TlmUnit : SimModule` 不能同时是 `ChStreamModuleBase` 叶子**（F-9）：非虚菱形不可编译；若把 `tick()` 设为 final，`TlmUnit` 自身子类将无法覆写（F-10 是既有 `SimModule` 的覆写，与本条无关）。
3. **时间层没有确定性基础**（F-6/F-7/F-11）：单 key 比较器 + 事件泄漏 + 双 EventQueue。R2「同拍 Delivery 先于 Tick」在当前实现下无法保证。
4. **仓内已有 5 套事务身份载体，语义各不相同**（F-15/F-16/F-17）：`TransactionContextExt`（extension，非 POD，绑 Packet 寿命）· `TransactionTracker`（全局账本，但存裸 payload 指针）· Bundle 四元组（wire）· `Packet::stream_id`（**静默回退**）· 初版新增的 `TxnIdExt`（最弱）。⇒ 任何「在 extension 上再叠一层身份」的做法都是**第 6 套**。

---

## Decision（决策）

**D1 — Unit 层：`TlmUnit : SimModule`；`tick()` 保留可覆写，新增 `on_tick()` 默认钩子。**
`virtual void tick() override { for (child) child->tick(); on_tick(); }`，子类实现 `on_tick()`。**不做多继承**（`ChStreamModuleBase` 是兄弟，非虚菱形）。叶子的定义 = **`SimModule` 壳**：内部组合一个 `ChStreamModuleBase` 叶子（Bundle 只到壳内），或一个纯 `SimObject` 的 Packet 叶子。
- 物理落点：`include/core/`（与 `sim_module.hh` 同层）。
- `tick()` **不做 final** 的理由是给 `TlmUnit` 自身子类保留逃生门；`PcieEndpointIP` 仍派生 `SimModule`（不派生 `TlmUnit`），其 INV-3 定序**不受影响**；`CpuCluster` 等既有覆写迁移到 `TlmUnit` 时再删。

**D2 — 事务身份：唯一真源 + 唯一线上投影。**
- **唯一线上投影** = 唯一 POD `TxnBlock{handle, parent, sibling_index, sibling_total, completion, type_id, len, flags}`（字段定义与载体表见真源 `15-tlm-unit-architecture.md` §4.2）。⚠️ **措辞口径**：三载体**不可能共用内存布局**（extension 须继承 `tlm_extension`；Bundle 须扁平 `ch_uint`）⇒ 准确表述是「**同字段集 + 唯一转换对，语义零有损**」，**不是**「零转换」。
- **唯一真源** = **`TransactionTracker`**（`include/framework/transaction_tracker.hh`，既有实现升级；`TransactionRecord` → `TxnRecord`）。⚠️ **删** `TransactionRecord::payload_` 裸指针（F-17 ⇒ UAF）。
- **三个薄载体共用同一 `TxnBlock`**：① payload extension（**外部** `TlmUnit↔TlmUnit` Packet 跳，不经 ChStream adapter）② Bundle 扁平字段（**壳内** `TlmUnit → ChStream 叶子`）③ 账本条目。**唯一一对** `to_block()`/`from_block()`（真源 §4.2）。⚠️ **Bundle 侧字段名：3 个改名 + 5 个同名** —— 改名者 `handle`→`txn_handle`、`parent`→`parent_handle`、`len`→`payload_len`（避开 `parent_id`/`fragment_id`/`fragment_total` 三个**旧事务级**名字：它们在 D9 后退役 ⇒ **V-16 的 grep 禁词与映射表不得互相矛盾**）；**同名**者 `sibling_index`/`sibling_total`/`completion`/`type_id`/`flags` ⇒ 详见真源 §4.2 映射表。
- **`handle`** = 全局单调计数器分配（**从 1 起，0 保留为 invalid**）⇒ 全局唯一 ⇒ **在事务层内部**跨单元**无需命名空间翻译**、嵌套壳**无需逐层改写**。⚠️ **单写者**：**只允许主 DSO 分配**（`cpptlm_core` 是 STATIC，`TransactionTracker::instance()` 是 header 内函数局部 `static` ⇒ **每 DSO 一份计数器**，各自从 1 起 ⇒ 跨 DSO 会产生**句柄别名**：插件 DSO 分配的 `handle=1` 在主 DSO 查得到（是主程序自己的事务 #1）⇒ **静默跨事务数据污染**）⇒ **跨 DSO 分配 = 禁止项**，装配期检查。⚠️ 代价登记 backlog：需要插件分配时 ⇒ `cpptlm_core` 改 SHARED 或析出 `libtxn_ledger.so`（+ `-fvisibility=hidden`）。⚠️ **作用域限定**：仅限**事务层自己的跳**（外部 Packet 跳 + 壳内 ChStream 跳）；**NoC/fabric/PCIe 路径不得承载全局 handle**（F-21/F-24 窄字段截断 ⇒ 必碰撞）⇒ 那些路径保留各自的本地 id，**显式豁免**（V-24）。⚠️ 本仓**必须**有 id 分配器：ChStream 边界**重建 Packet**（F-3/F-4）⇒ Bundle 只能放标量；gem5 靠对象身份免掉分配器的前提是其 Packet 全程同一对象（F-20）——**本仓不成立**。
- **`completion`** = **由父写入**的「父将如何处理本节点」：`NONE`（父只转发，不聚合不重组）· `REASSEMBLE`（父把多片**拼成一笔**）· `AGGREGATE`（父**聚合**多个独立结果）。⚠️ 「根」由 `parent == 0` **派生** ⇒ **取消 `role` 枚举**（初版 `ROOT/CHILD/FRAGMENT` 作废）；根的 `completion` 恒 `NONE`。**写入者是父**（父即创建者 ⇒ 与 I5 一致）。⚠️ **非法组合**：`completion == NONE && sibling_total > 1` ⇒ **非法**（父对祖父只有 1 条响应，重数未定义 ⇒ 合法配置会产生未定义结果）⇒ fail-loud。合法性矩阵见真源 §4.2。
- ⚠️ **壳内 ChStream 跳 = 单 outstanding**（Phase 1~4）：壳与叶子之间**同时最多 1 笔在途** ⇒ 壳的期望 `handle` 是**独立已知**的 ⇒ **I3 回声校验可证伪**。⚠️ 多笔在途（CEP `stub_cache_core.hh:360` 的 MSHR 等流水化叶子）⇒ 壳只能靠响应自带的 `handle` 配对 ⇒ **循环论证** ⇒ **禁止**在 Phase 1~4 包壳 ⇒ **Phase 5 前置条件**：引入**独立关联 token**（非事务拓扑的链路层局部关联字段）⇒ 登记 backlog。⚠️ **外部 Packet 跳不受此限**（响应自带 `handle` ⇒ 直接查账本配对 ⇒ 可 N 笔在途）。
- **入站两种模式**（解「P5 legacy 叶子先包装」与「strict fail-loud」的冲突）：

  | 模式 | 适用 | 缺 `TxnBlock` 入站时 |
  |---|---|---|
  | `strict` | `TlmUnit↔TlmUnit` | **fail-loud**（V-3a） |
  | `ingress` | 系统入口 / 尚未改造的 legacy 叶子 | **自动分配 handle** + 打 `flags` 标记 ⇒ 该路径**豁免**「唯一载体」判据（V-14） |

- **退役**：`TxnIdExt`（初版新增，**未提交**）**删除**；`TransactionContextExt` 的**身份职责退役**（F-15/F-16）⇒ 身份四字段由 `TxnBlock` 吸收；`trace_log` 归账本 `hop_log`；⚠️ **本决策放弃 `TransactionContextExt` 的观测能力**（`export_path` 现状为空实现，`transaction_tracker.hh:81-89`）⇒ 登记 backlog。`TransactionInfo`（F-26）同批处置（真源 §4.6 处置表）。
- **边界语义**（不变）：外部只暴露 Packet 端口，Bundle 不出 `TlmUnit`；出向响应**必须**携带 `TxnBlock`；**缺失 / `handle == 0` / 回声不匹配 ⇒ 首个响应 fail-loud**（含单元名）。

**D3 — 事务账本：`TransactionTracker`（D2 的唯一真源），Packet 只做搬运。**
账本键 = **全局 `handle`**（非局部 tid ⇒ 无命名空间、无翻译、无「跨壳改写」）。持有 parent↔children、到达位图、deadline、取消传播。边界处**显式转换**（进：读出 `TxnBlock` → `TxnRecord`；出：`TxnRecord` → 打包 `TxnBlock`）。**不以 payload extension 作为跨边界的唯一真源**（F-3/F-5）—— extension 只是**线上投影**，真源是账本。
- **作用域**：**进程级单例**，但**只允许主 DSO 分配**（D2「单写者」）⇒ `TransactionTracker::instance()` 的每-DSO-一份计数器**不得**被跨 DSO 使用（否则句柄别名 ⇒ R15）⇒ **装配期检查**：当前 DSO ≠ 定义 DSO ⇒ 拒绝分配。⚠️ 与 D4 的 `type_id` 退让**不同**：`type_id` 只是「id 空间不共享」；`handle` 是「**跨 DSO 别名会污染数据**」⇒ 不接受同样的豁免。
- **并发**：⚠️ **「单线程假设」不成立**（F-22）⇒ **`TransactionTracker` 加内部 `std::mutex`**（与 `PacketPool` 范式一致），**不**依赖「仿真单线程」。
- **聚合判据唯一真值**：`expected` **不独立存储**，**派生自 `sibling_total`**；⚠️ **派生自哪条记录**：父记录自己的 `sibling_total` 描述的是**父自己的兄弟数**、不是子数 ⇒ **`expected := 首个到达的子块的 `sibling_total``，且全体子块必须一致，不一致 ⇒ fail-loud**（否则第二个子未发出时期望值来源不明）。`arrived_mask` 定宽 `uint64_t` ⇒ **`sibling_total > 64` ⇒ fail-loud**（宽化登记 backlog）。`sibling_total == 0` **非法**；`sibling_index >= sibling_total` ⇒ fail-loud。
- **三态判别用单调水位**：条目在事务**完成且无待收响应**后**真删**；「已完成 / 过期」由单调水位 `next_issued_` 判别（`handle < next_issued_` 且不在账本 ⇒ 已完成/过期；`handle >= next_issued_` ⇒ 未知 ⇒ 孤儿）⇒ 迟到响应**不**被误判为孤儿，同时账本**有界**（V-19）。
- **并发 API 不得外泄内部指针**：`get_transaction()` 现状返回指向 `std::map` 内部的裸指针（`transaction_tracker.hh:205-209`）⇒ 锁内取、锁外用 ⇒ 配合「完成即删」= UAF ⇒ 改为**返回值拷贝**或 `with_record(handle, fn)` 回调形式。查表复杂度 = **`std::map` ⇒ O(log n)**（不是 O(1)；要 O(1) 须换 `unordered_map`）。
- **`reset_for_testing()`**：现状把计数器重置为 1 且清账本（`:296-302`），与「handle 不复用」及多卡在途句柄**冲突**（每卡独立 `EventQueue`）⇒ 改为「**账本非空 ⇒ fail-loud**」或引入 epoch（旧 epoch 句柄判为过期而非复用）⇒ 二选一，V-17 给出判据。
- **handle 空间上限**：必须**避开 CEP 预留的高位段**（F-23：`kEvictTxnBase = 1ULL << 62`）⇒ 计数器上界 `< 2^62`，触顶 ⇒ fail-loud（不得回绕）。
- **生命周期**：条目在事务**完成且无待收响应**后从账本移除；「已完成 / 未知 / 过期」三态**必须可区分** ⇒ 迟到响应不得被误判为「孤儿」（V-19）。

**D4 — 载荷：字节复用 `payload->data`；类型/长度并入 `TxnBlock`（D2）。**
⚠️ **初版的「`ProtoMetaExt` 与 `TxnIdExt` 分立」已被本修订推翻**：分立的两个理由 ——「`TransactionContextExt` 不可改」随其**身份职责退役**而消失；「`ProtoMetaExt` 装不下身份」随**合并**而消失。⇒ **只留 `TxnBlock` 一个载体**（身份 + 载荷元数据），不再有第二个 extension。⚠️ 「唯一载体」= **唯一语义来源**（一处定义 + 唯一转换对），**不是**「三处内存布局相同」。
不用 `std::vector`（重复分配/生命周期）；不用每 Bundle 模板 extension（把 Bundle 类型重新暴露到边界，且 `typeid` 跨 `.so` 不可靠）。
- `type_id` 用**单一定义单元**的显式注册表：`type_registry.cc` 的**外链单例** + 显式 `register_type` 初始化，保证**同一链接单元（可执行 / 静态库）内**唯一。⚠️ 静态库被多个 DSO 各链一次 ⇒ 每个 DSO 一份；跨 DSO 唯一需要共享库或显式导出，**PoC 不支持**。`inline` 函数内 static 同理，不得作为「跨 TU 唯一」的方案。
- 跨 `TlmUnit` 一律 **deep copy**；新增 `Packet::clone_for_split()` 作为拷贝入口（⚠️ 既有手抄点 `coherent_xbar_tlm.cc:50-65` 未迁移 ⇒ **「唯一」不成立**，登记 backlog）。
- **容量边界**：`type_id` ≤ 255、`len` ≤ 65535；越界 ⇒ 边界 **fail-loud**（不得静默截断/回绕）。
- PoC 前必须修 `payload_resize` 的表述与行为（F-14：非增长时不动作；增长时 `set_data_length` 是清空重分配，**必须在写数据之前**）。

**D5 — 时间：`EventQueue` 为（同一装配树内的）唯一全局时钟；稳定身份 tiebreak；先修泄漏。**
- **R0**：断言范围限定为「**同一 `ModuleFactory` 装配树内** event_queue 一致」（不是全进程唯一）；与 `DGpuBoard`「每卡独立 EQ」（`src/tlm/gpu/dgpu_board_shell.cc:26` 注释 #1）并存。
- **R1**：`cur_cycle` 只由 `EventQueue::run` 推进；ChStream 局部 cycle 由 tick 派生。
- **R2**：`Event` 增 `phase_rank` + 稳定逻辑身份 `stable_id`（模块名 / 端口路径）+ **单元内确定性序号 `intra_id`**（端口索引 / 事件种类 / 单元内确定性事件序）+ 单调 `seq`；比较器 `(fire_time, phase_rank, stable_id, intra_id, seq)`，`DELIVERY < TICK`。⚠️ 仅用插入序 `seq` **无法**保证「打乱 JSON `modules` 顺序结果不变」；同一完整 key 出现两个事件 ⇒ fail-loud。同一端口在 `(fire_time, phase_rank)` 内允许多事件时，`intra_id` 必须含**单元内确定性事件序**（非插入序）；无法定义的事件类型禁止在该组多事件（P4 前定死）。
- **R3**：`run()` 必须 `delete ev`（或对象池）；**先修泄漏再谈事务吞吐**。
- **R4**：`tick()` 内产生的 `delay=0` delivery **推到下一拍**（避免同拍重入深递归）。
- **R5（稳定身份）**：无 `stable_id` 的匿名 `Event`（裸 `schedule(callback)`）**不得**参与同 `(fire_time, phase_rank)` 竞争；调度期 fail-loud。
- **开放项**：相位循环 `DELIVER → TICK → COMMIT`（`EventQueue` 退化为跨拍延迟通道）作为更稳的长期备选，**不在本 ADR 裁决**。

**D6 — 分片：记账（框架）+ 机械拆分（边界单元）+ 语义拆分（叶子内部）。**
- 记账：**全局 `TransactionTracker`**（D3；跨单元正确性所必需，超时/取消是全局的）。
- 机械拆分/重组：`TxnBoundary : TlmUnit`（**子类型**，有状态，**禁域状态**：不认识 hit/miss/协议名），按字节/地址边界切开、按 `sibling_index` 拼回。
- 语义拆分：仅叶子内部（sector/multi-beat/interleave），判据 =「必须知道自己是 Cache 还是 Memory 才能决定怎么拆」。
- **不**做无状态连接基类（重组天然有状态）；**不**把分片放进 xbar/互连（`coherent_xbar_tlm.cc:52` 的共享 payload 是反例）。
- ⚠️ **分片字段不进 Bundle** —— 「分片」是事务层语义、「拍」是链路层语义，层级归属见 **D9**。

**D7 — 冻结范围：本 ADR 只放开 `pcie_endpoint_ip.hh`；其余冻结头保持不动。**
- **放开**：`include/tlm_legacy/pcie/pcie_endpoint_ip.hh` —— **不在** `ADR-DGPU-08` §2.4 的 4 头冻结集内；⚠ **2026-12-15（d7 实施前）** Catch2 `frozen` 向量实际守着它 ⇒ **该锁已由 d7 AC-2 移除**（frozen 向量现为 3 个真实 PCIe 头）。
- **保持冻结**：`include/abi/cpptlm_emulator.h`（23 ABI）；`include/tlm_legacy/gpu/pcie_endpoint_tlm.h`、`include/tlm_legacy/gpu/pcie_display_device.hh`、`include/bundles/pcie_bundles_tlm.hh`（`ADR-DGPU-08` §2.4 / Inv-3 的 4 头冻结集）。
- ⚠️ **两条通道**：
  - **CEP manifest**（`scripts/test/cep_freeze_check.sh` 的 `FROZEN_GLOBS`）：**不含** PCIe/Bundle 头 ⇒ `--update --authorized-by` 不适用。
  - **Catch2 守卫**（`test/test_cep_module_factory_seam.cc:114-142`）：`:114-120` 守 `cpptlm_emulator.h`；`:131-142` 的 frozen 向量守 `pcie_endpoint_ip.hh`；另 3 条是**不存在的旧路径**（恒绿）—— ⚠ 均为 **2026-12-15（d7 实施前）** 的状态，d7 AC-2 已把 `pcie_endpoint_ip.hh` 移出向量并把 3 条 bogus 路径改为真实位置。
- **放开 `pcie_endpoint_ip.hh` 的动作**：① 先把 Catch2 `frozen` 向量里 **3 条 bogus 路径**（`include/tlm/pcie/pcie_endpoint_tlm.h` / `pcie_bundles_tlm.hh` / `pcie_display_device.hh`）改成真实位置（`tlm/gpu/` / `bundles/` / `tlm/gpu/`）；`pcie_endpoint_ip.hh` 的路径已正确，不改（欲证明闸有效需人为 touch）；② 从向量移除 `pcie_endpoint_ip.hh` 这一项 + **补替代判据**（wire-format 快照脚本 + 23 ABI test + `[pcie]`/`[e2e]` 全量）；③ 在 ADR / 台账记 provenance。
- **`pcie_display_device.hh` / `pcie_bundles_tlm.hh` 的放开是独立治理决策**：需先给 `ADR-DGPU-08` 追加 `## Status Update` 收窄 §2.4，不在本 ADR 内；登记 backlog。
- **放开 ≠ 净减防护**。

**D8 — 范围与替代关系。**
PoC = **Packet-only 边界 + 容器统一**；拆分/聚合/时间层为 Phase 2。本 ADR **取代** BlueModule 计划（`ADR-X.18` 未签发），但**不是无差别超集** —— 逐条映射：

| BlueModule 计划项 | 本 ADR 处置 |
|---|---|
| R1 JSON 内联嵌套 | 沿用（基线，不改） |
| R2 `ComputeCluster` 蓝图 + 复制 | 继承（`TlmUnit` 容器 + 蓝图） |
| R3 `CepMeshInterconnect` 蓝图 | 继承 |
| R4 `JsonIncluder` | 继承 |
| R5 composite/facade（`GpuInternalFabric` / `PcieControllerIP` / `PcieEndpointIP` / `PcieLinkPhyMuxTLM`） | 作为迁移目标；`PcieEndpointIP` 走冻结放开 |
| R6 硬编码成员容器（`StreamingMultiprocessorTLM`） | **不迁移**（多继承 + 跨仓 `IComputeDevice`），保持叶子 |
| R7 实例级端口数（类型级 → 实例级） | **本 ADR 未覆盖** ⇒ 显式登记为 backlog，不静默丢弃 |

隐藏事实：`ADR-X.19` 删除的是**偏离设计且零使用者**的 `FragmentBuffer` 实现，**不否定分片能力**；本 ADR 不复活 `TLMModule` 钩子/`fragment_buffers_`。D6 的框架层机械重组是**新设计**，需在 `ADR-X.8`/`ADR-X.19` 追加 Status Update（见「关联」）。

**D9 — Fragment 层级归属：事务级分片留在事务层；TLM Bundle 不带事务级 fragment 字段。**
- **判据**：事务级分片的拆分判据是「必须知道自己是 Cache 还是 Memory」（D6 语义拆分）⇒ 是**叶子/边界单元**的知识；Bundle 在**链路**上 ⇒ 链路每跳若要理解**事务级** fragment，就得承担重组能力 ⇒ **职责越界**。gem5 的做法是把拆分放在能理解协议的那一层（F-20）。
- **证据**：`fragment_id` **同名两义**（F-18）；RTL 路径**响应方向已丢弃**分片序号（F-19）⇒ 现状不是「Bundle 需要 fragment 支持」，而是「该支持本身不完整且语义混乱」。
- **分层归属**：

  | 层 | 承载什么 | 载体 |
  |---|---|---|
  | **事务层** | 分片/子事务拓扑 | `TxnBlock`（跨边界）+ `TxnRecord`（账本） |
  | **链路/拍层** | 一笔事务在链路上分几拍送 | **拍字段**（`first`/`last`/`flit_index`/`flit_count`）—— ⚠️ **TLM 侧也存在**（F-27）⇒ 本决策**不宣称**「拍层只留 RTL」 |

- **逐族裁决**（`Cache*` 族本 ADR 覆盖；其余族**显式登记 backlog**，不静默保留）：见真源 `15-tlm-unit-architecture.md` §4.5。
- ⚠️ **事实修正**：本 ADR 初稿曾称「`pcie_bundles_tlm.hh` 不含事务身份字段（已核）」—— **该说法错误**（F-21：该文件含 `trans_id`，32-bit）⇒ 现改为**显式豁免**（PCIe tag 语义独立；32-bit **装不下**全局 handle ⇒ 强行统一必碰撞）。
- **`FragmentMapper`**（`include/rtl/fragment_mapper.hh:3,61-77,102-111`，以 `TransactionContextExt` 为真值源）⇒ **随本决策重写**为 `TxnBlock → beat_*`；`resp_pkt->set_transaction_id(beat.tid)` 一并退役。
- ⚠️ **RTL 侧拍字段改名 + CppHDL AST 同步 = 独立 change**（牵动 `external/CppHDL` submodule）⇒ 本 ADR 只定**分层与归属**，不动 RTL 字段名。

---

## 选项对比

| 选项 | 结论 | 理由 |
|---|---|---|
| **A. 事务层建在 `Packet` + payload extension 上** | ❌ 不采用 | ChStream 边界双向丢元数据（F-3/F-4），池回收删 extension（F-5）⇒ 规模化后每个叶子都要重做 |
| **B. 分片只作为边界单元能力，事务层只记账不做通用 split/aggregate** | ⚠️ 备选 | 砍掉 ~80% 风险面、先交付价值；但父/子聚合仍需账本，不能完全去掉 |
| **C. `TlmUnit` 容器 + Packet-only 边界先行，拆分/聚合/时间分阶段** | ✅ **采用** | 每阶段独立可回滚；先固定「元数据过界 fail-loud」这个分水岭，再上复杂事务 |
| **D. 复活 `TLMModule` 的钩子/`FragmentBuffer`** | ❌ 不采用 | 与 `ADR-X.19` D1/D3 正面冲突（零使用者、偏离 ADR-X.8） |
| **E. 身份收敛：全局 `TransactionTracker` 为唯一真源 + 唯一 POD `TxnBlock` 线上投影** | ✅ **采用** | 消除 5 套并存（F-15）；全局 `handle` ⇒ 无命名空间、无翻译、无「跨壳改写」；投影与真源**同字段集** ⇒ 零有损转换；`TransactionTracker` **已有** id 分配器 + 父子映射 + hop 日志（F-17）⇒ 非新造轮子；删 `payload_` 裸指针顺带修 UAF |
| **F. 以 `TransactionContextExt` 为基础扩字段** | ❌ 不采用 | **非 POD**（F-16）⇒ 进不了 Bundle（`serialize_bundle` 是 memcpy）⇒ 天生不能当 wire format；绑 Packet 寿命 < 事务寿命；混装身份/观测/属性四类语义 |
| **G. 保留 `TxnIdExt` + `ProtoMetaExt` 两载体，仅补字段** | ❌ 不采用 | 仍是**第 6 套**；`root_tid`+role 表达力不足（无直接父、无分片序号）⇒ 与 Bundle 四元组转换**有损**（正是 `encode_shell_request` 硬写 `0/0/1` 的原因）；两个 extension 与 `TransactionContextExt` 三方并存 ⇒ 持续发散 |
| **H. Fragment 字段留在 TLM Bundle** | ❌ 不采用 | 同名两义（F-18）+ RTL 响应方向**已丢**分片序号（F-19）；链路被迫理解事务语义 ⇒ 职责越界；重组责任多义（任何见到 `fragment_total` 的接收方都可能重组）⇒ 不可推理 |
| **I. 账本作用域：进程级 vs 装配树级 vs DSO 级** | ✅ **采用进程级 + 单写者** | 用户裁决全局单例；`TransactionTracker` 现状即进程级（header 内函数局部 static）⇒ 改动最小；⚠️ **每 DSO 一份计数器** ⇒ **只允许主 DSO 分配**（跨 DSO 分配 = 禁止项，见选项 K / V-26）⇒ **不接受**与 `type_id` 同款的「显式豁免」（`type_id` 只是 id 空间不共享，`handle` 是**跨 DSO 别名会污染数据**）；装配树级会与「全局 handle 无需翻译」冲突，且跨卡（`DGpuBoard` 每卡独立 factory）语义更乱 |
| **J. 入站身份：纯 strict vs strict + ingress 双模式** | ✅ **采用双模式** | 纯 strict 会让 P5「legacy 叶子先包装」不可行（既有叶子一律不发 `TxnBlock` ⇒ 全部判死）；ingress 模式自动分配 + 打标记 ⇒ 迁移期可渐进，但**必须有白名单 + 只减不增**（V-14）否则不可证伪 |
| **K. `handle` 分配：共享库单例 vs 单写者（主 DSO）** | ✅ **采用单写者** | `cpptlm_core` 是 STATIC + `dlopen` 插件 ⇒ 每 DSO 一份计数器 ⇒ 跨 DSO **句柄别名**（插件 `handle=1` 命中主程序 `handle=1`）⇒ **静默跨事务污染**，比「孤儿」更难查；共享库单例要改构建形态 + `-fvisibility` ⇒ 影响面远超本 ADR ⇒ 登记 backlog |
| **L. 壳内多笔在途：加独立关联 token vs 收紧到单 outstanding** | ✅ **Phase 1~4 采用单 outstanding** | 多笔在途时壳只能靠响应自带的 `handle` 配对 ⇒ **循环论证** ⇒ 回声判据**恒真**（恒真判据比没有更坏）；单 outstanding 时期望 `handle` **独立已知** ⇒ 判据可证伪。代价：流水化叶子（CEP MSHR）Phase 1~4 不得被包壳 ⇒ **Phase 5 前置条件** = 独立关联 token（backlog） |

---

## Consequences（后果 / 代价）

### 正面

- 拓扑只依赖 `TlmUnit` 的 Packet 边界，内部叶子可替换（ChStream ↔ 直连），Bundle 不再外泄。
- 事务账本独立于 Packet 生命周期，绕开 ChStream 元数据丢失与池回收问题。
- **事务身份从 5 套收敛为「1 真源 + 1 投影」**；投影与真源同字段集 ⇒ **零有损转换**（消除 `TxnIdExt → Bundle` 的信息瓶颈）。
- **全局 `handle` ⇒ 跨单元零翻译**；嵌套壳无需逐层改写身份（初版方案的最大复杂度来源）。
- **Bundle 不再背事务拓扑**（D9）⇒ 链路不再需要理解事务语义。⚠️ **带宽收益被高估**：`ch_uint<W≤64>` 的存储是 `uint64_t value_`（`cpphdl_types.hh:26`）⇒ **每个 `ch_uint<8>` 占 8 字节** ⇒ 删 2 个 `ch_uint<8>`（−16B）但新增 `completion`/`type_id`/`flags`/`payload_len`（+32B）⇒ **净增约 16 字节/Bundle** ⇒ **收益在语义、不在带宽**（且 `serialize_bundle` 的 `len >= sizeof(Bundle)` 检查随之变化，`stream_adapter.hh:144`）。
- 分片/拆分能力以「能力」提供，使用方式由单元内部决定（符合 Cache Hit/Miss/Hom 场景）。
- 时间层获得确定性基础（tiebreak + 泄漏修复 + 单钟断言）。

### 负面 / 代价

- 每个 `TlmUnit` 边界需 codec + 账本查表，存在每跳开销（查表 **`std::map` ⇒ O(log n)**，非 O(1)）。
- **`TransactionContextExt` 身份职责退役波及 20 个文件**（`include/` 6 + `src/` 2 + `test/` 8 + `examples/` 2）⇒ 需分批迁移。
- **`cache_bundles_tlm.hh` 身份字段改版**波及所有使用 `Cache*Bundle` 的模块与测试 ⇒ 与 change 原 AC「⛔ 不改任何 Bundle 结构体」**直接冲突**（见「Status Update」）。
- **并发成本**：`TransactionTracker` 需内部 `std::mutex`（F-22 ⇒ 「单线程假设」不成立）⇒ 每事务 1 次 lock/unlock（与 `PacketPool` 同量级）。
- **窄字段路径需显式豁免**：NoC/fabric/PCIe 路径不得承载全局 handle（F-21/F-24）⇒ 事务身份**不跨这些路径**，边界处需另设映射（登记 backlog）。
- **观测能力取舍**：`TransactionContextExt::trace_log` 退役 ⇒ 观测面从「每 payload 一份 trace」降为「账本 `hop_log`」⇒ 需在 Phase 2 补最小导出（`export_path` 现状空实现）。
- **RTL bundle 拍字段改名 + CppHDL AST 同步**（`external/CppHDL` submodule）风险最高 ⇒ 已拆为独立 change（D9）。
- `EventQueue` 语义变更（tiebreak）会平移同拍顺序，需 golden 回归。
- 迁移面大：NICTLM、容器、配置、测试；需分阶段 + 双轨。
- 冻结面放开需走「两条通道」：改 Catch2 `frozen` 向量 + 补替代判据；CEP manifest 的 `--update --authorized-by` 对 PCIe 头**不适用**。

### 风险

| # | 风险 | 缓解 |
|---|---|---|
| R1 | 出向元数据丢失 ⇒ 聚合器静默挂死 | D2 的 fail-loud（V-3a / V-3b） |
| R2 | 拆分器持有入站 Packet ⇒ UAF | D3 账本拷贝；`clone_for_split` 拷贝入口；**删 `TransactionRecord::payload_`** |
| R3 | `sibling_index`/`sibling_total` 是 `uint8_t`，>255 静默回绕（原 `fragment_id/total` 已按 D9 改名退役） | 显式拒绝；ADR 登记宽化备选 |
| R4 | 仿真结束前超时事件不触发 | 收尾扫描账本，fail-loud |
| R5 | 把 `tick()` 设计成 final 会剥夺 `TlmUnit` 自身子类的逃生门 | D1 不 final + `on_tick` |
| R6 | 冻结放开被误当“净减防护” | D7 替代判据 |
| R7 | 与 `ADR-X.8`/`ADR-X.19` 口径混淆 | D8 显式声明 + 两份 ADR 的 Status Update |
| R8 | **旧载体残留期不一致**：`TransactionContextExt` / `Packet::stream_id` / Bundle 四元组与 `TxnBlock` 并存 ⇒ 同一事务出现两个 id | V-14（机械判据：仓内**不得**再有第二套身份载体）；迁移期新旧并存须**单向**：新路径写 `TxnBlock`，旧路径只读 |
| R9 | **Bundle 身份字段改版漏改点**：`Cache*Bundle` 使用面广 ⇒ 漏改 ⇒ 身份静默丢失 | V-15（Bundle 身份字段与 `TxnBlock` 字段集逐项一致的机械比对）+ 全量回归（V-9） |
| R10 | **回声漏写**：叶子未把身份回声进响应 Bundle ⇒ 断链且难查 | **壳在打包响应前用 outstanding 记录的 `TxnBlock` 覆写**响应 Bundle 身份字段（⇒ 叶子写错也无害）+ 覆写时若发现叶子写了**不同的非 0 handle** ⇒ fail-loud + V-3c。⚠️ **前提**：壳内 ChStream 跳**单 outstanding**（V-25）⇒ 期望 `handle` 独立已知 ⇒ 覆写式配对可证伪；**多笔在途 ⇒ 禁止**覆写式配对（会退化为恒真判据） |
| R11 | **窄字段截断全局 handle**（F-24）⇒ 必碰撞 | 全局 handle **不跨 NoC/fabric/PCIe 路径**；那些路径显式豁免并保留本地 id + V-24 |
| R12 | **迁移期双载体并存** ⇒ 同一事务两个 id | `ingress` 模式只用于 legacy 路径并打标记；`strict` 路径**只认** `TxnBlock`；入站同时带两套 ⇒ **fail-loud**（不静默择一）+ V-14 |
| R13 | **并发下账本撕裂**（F-22）⇒ 迭代器失效 / UAF | `TransactionTracker` 加内部 `std::mutex` + V-22 |
| R14 | **`handle` 与 CEP 高位段 / ABI 设备句柄撞名**（F-23） | 计数器上界 `< 2^62`；真源加命名区分注记（`TxnBlock::handle` = **事务**句柄，≠ `cpptlm_emulator_handle_t` **设备**句柄） |
| R15 | **跨 DSO 句柄别名**（每 DSO 一份计数器，各自从 1 起）⇒ 插件的 `handle=1` 命中主程序的 `handle=1` ⇒ **静默跨事务污染**（比「孤儿」更难查） | D2「**单写者**」：只主 DSO 分配 + 装配期检查；V-3d 的 DSO 豁免**删除** |
| R16 | **`reset_for_testing()` 复用句柄** ⇒ 与「不复用」及多卡在途句柄冲突 | 改为「账本非空 ⇒ fail-loud」或 epoch；V-17 给出判据 |
| R17 | **多笔在途的壳被误包**（CEP MSHR 类）⇒ V-3c 退化为恒真判据 | Phase 1~4 **禁止**包流水化叶子（单 outstanding 前提）；Phase 5 前置条件 = 独立关联 token |

### 回滚路径

**分两档**（因 D9 含**替换型**改动，「PoC 只新增不替换」不再成立）：

| 档 | 内容 | 回滚 |
|---|---|---|
| **新增型** | `TlmUnit` 新基类 + `TxnBlock` + `payload_type_registry` + `Packet::clone_for_split()` + 新测试拓扑 | 纯 revert 该 commit 即回到现状（无既有代码被改） |
| **替换型** | **D9 Bundle 身份字段改版**（`cache_bundles_tlm.hh`：**删** `parent_id` · **改名 3 个** `transaction_id`→`txn_handle` / `fragment_id`→`sibling_index` / `fragment_total`→`sibling_total` · **新增 5 个** `parent_handle`/`completion`/`type_id`/`payload_len`/`flags` ⇒ 身份字段共 8 个，与真源 §4.2 映射表同口径）· `TransactionContextExt` 身份四字段移除 · `TransactionInfo` 身份字段移除 · `Packet` 6 个 helper 改指向 + 2 处静默回退取消 | 可 revert，但**须同步回退**所有 `Cache*Bundle` 使用者与相关测试 ⇒ 单独 revert 会留下编译不过的中间态 ⇒ **按一个 commit 收口**（改版 + 使用者 + 测试同 commit） |

⚠️ **本修订改变了 PoC 的载体形态** ⇒ 初版 PoC 的 `TxnIdExt` / `ProtoMetaExt` 实现（未提交）**整体作废重做**，不回滚到初版载体。

---

## Verification（可勾选验收判据）

- [x] **V-1**（P1 · AC A-1）：`TlmUnit : SimModule` 存在（落点 `include/core/`）；`tick()` **非 final**，含 `on_tick()` 钩子；**无多继承菱形**（编译期 `static_assert` 证明，而非 grep）。
- [x] **V-2**（P1 · AC A-2）：PoC 覆盖两种叶子形态（Packet 直连 + ChStream 叶子被壳包住），**共享同一断言组**、同一边界语义。
- [x] **V-3a**（P1 · 外部跳 · AC A-3）：`strict` 模式下，`TlmUnit↔TlmUnit` 的 Packet 响应缺 `TxnBlock` extension，或 `handle == 0` ⇒ **首个响应解码即 fail-loud**（`TlmUnitBoundaryError`，消息含单元名）。
- [x] **V-3b**（P1 · 壳内跳 · AC A-4 修订）：ChStream 叶子响应 Bundle 的身份块 `handle == 0`（哨兵）而请求 `handle != 0` ⇒ 壳内 codec fail-loud（消息含单元名）。
- [x] **V-3c**（P1 · 回声 · **新**）：壳内响应的 `handle` **≠** outstanding 请求的 `handle` ⇒ fail-loud（含 expected/actual）；**且** `sibling_index` 参与校验 ⇒ 乱序错配的兄弟响应不得静默聚合。⚠️ 机制 = **壳在打包响应前用 outstanding 的 `TxnBlock` 覆写**响应 Bundle 身份字段（叶子写错也无害）；覆写时若叶子写了**不同的非 0 handle** ⇒ fail-loud。⚠️ **可证伪性前提** = 壳内 ChStream 跳**单 outstanding**（D2）⇒ 期望 `handle` 独立已知；多笔在途 ⇒ 本判据**恒真** ⇒ 禁止（V-25）。
- [x] **V-3d**（P1 · 孤儿 · **新**）：响应 `handle` **未知**（`handle >= next_issued_` 且**不在**本地账本）⇒ fail-loud（不得静默丢弃）。⚠️ **无 DSO 豁免**（D2 单写者 ⇒ `handle` 全局唯一 ⇒ 判定全局有效）。⚠️ ⚠️ **不得**把「不在账本」直接当孤儿：已完成事务的条目**真删**（D3/V-19）⇒ `handle < next_issued_` 且不在账本 = **已完成/过期**（合法迟到响应）⇒ **不** fail-loud。
- [x] **V-4**（P2 · AC A-4′）：1 父 → 2 子（不同延迟、乱序完成）聚合出**恰好一个**父响应；错误分支与超时分支均 fail-loud。
- [x] **V-5**（P2 · AC A-5′）：嵌套拆分（父 unit 内子 unit 再拆）父只看到 1 个响应（中间层不误聚合）；**且嵌套壳之间 `handle` 逐位不变**（无需翻译）。
- [x] **V-6**（P4）：Event 不再泄漏（`run()` 后计数归零）；同配置两次运行事件序列 hash 相同；**打乱 JSON `modules` 顺序结果不变**（由 `(stable_id, intra_id)` 保证；同一完整 key 两事件 ⇒ fail-loud）。
- [x] **V-7**（P4）：**同一 `ModuleFactory` 装配树内** `event_queue` 不一致 ⇒ fail-loud；`DGpuBoard` 每卡独立 EQ 仍允许（`src/tlm/gpu/dgpu_board_shell.cc:26`）。
- [x] **V-8**（P2）：10k 事务后 `PacketPool::current_usage()` 归零 + ASan 干净 + 在途事件归零 + 账本内**无残留裸 payload 指针**。
- [x] **V-9**（P1 · AC A-15）：`[cep]` / `[pcie]` / `[dgpu_soc_timing]` 全量无回归。⚠️ `--list-types` 导出的是**模块类型**表 ⇒ 与 payload 注册表无关 ⇒ 本 ADR **不**新增 JSON 模块类型 ⇒ `--list-types` 输出**不变**（作无回归断言）。（2026-12-16 回填 · 证据见 2026-12-16 SU · 口径：`--list-types` 65 行条数对齐，非逐字节 golden diff）
- [x] **V-10**（P1 · 冻结 · AC A-12）：`cpptlm_emulator.h` 零 diff；放开 `pcie_endpoint_ip.hh` = Catch2 `frozen` 向量移除该项 + 替代判据；`pcie_display_device.hh` / `pcie_bundles_tlm.hh` **保持冻结**。⚠️ D9 的 Bundle 改版**不触碰** `pcie_bundles_tlm.hh` —— 但理由由「该文件不含身份字段」更正为「该文件的 `trans_id`（32-bit）**显式豁免**」（F-21）。
- [x] **V-11**（P3）：`TxnBoundary` 违反「禁域状态」契约 ⇒ 红。命令示例：`grep -nE '(hit|miss|mesif|moesi|chi|cxl|tilelink)' include/core/txn_boundary*.hh | grep -v '//'`（命中非注释行 ⇒ 红）。
- [x] **V-12**（P1 · 注册表 · AC A-7/A-8）：`payload_type_registry` ① **幂等** ② **异名** ⇒ 不同 id ③ 第 **257** 个 ⇒ fail-loud ④ 全局注册在 `main` 前**可见**（Meyers singleton，无 SIOF）。⚠️ 「两个 TU 同名返回同一 id」在静态库下**恒真、无判别力** ⇒ 不作判据；跨 DSO 唯一**不保证**。
- [x] **V-13**（P1 · AC A-8）：`type_id > 255` 或 `payload_len > 65535` ⇒ 边界 **fail-loud**。⚠️ **追加**（同一「未定义值 fail-loud」族）：`completion ∉ {0,1,2}` ⇒ fail-loud；`completion == NONE && sibling_total > 1` ⇒ fail-loud（非法组合）；`sibling_total == 0` ⇒ fail-loud；`sibling_index >= sibling_total` ⇒ fail-loud；**`completion == REASSEMBLE && sibling_total < 2` ⇒ fail-loud**（与 D2 合法性矩阵一致）；`flags != 0` ⇒ fail-loud（未定义语义不得静默忽略）；**同一父的全体子块 `sibling_total` 必须一致，不一致 ⇒ fail-loud**（否则 `expected` 无唯一来源）。⚠️ **`first`/`last`（拍层）**不参与**事务身份交叉校验 ⇒ **不**作为 fail-loud 判据（`CacheRespBundle` 默认构造即 `first=true,last=true`（`:96-99`）⇒ 跨层比较会**每一笔** `sibling_index>0` 都误报）；**重组只认 `sibling_*`**，`first`/`last` 只用于拍级流控 ⇒ 二者**不得互相推导**。
- [x] **V-14**（P1 · **唯一真源** · **新**）：仓内**不再存在第二套事务身份载体** —— 判据 = 真源 §4.6 的**逐项处置表**逐行核对（`TransactionContextExt` / `TransactionInfo` / `Packet` 的 7 个 helper / Bundle 6 族 / CEP 4 处本地命名空间 / `stream_id`）+ 机械判据（`TransactionContextExt` 不再含 `transaction_id`/`parent_id`/`fragment_id`/`fragment_total`；`TransactionInfo` 不再含同名字段；`Packet::get_transaction_id()`（`:88`）**与** `Packet::get_group_key()`（`:161`）**都不再静默回退**到 `stream_id`）。⚠️ ⛔ **不使用**「`include/ext/txn_id_ext.hh` 不存在」作判据 —— 该文件**从未存在**（初版草案产物，未提交）⇒ **恒真、无判别力**。⚠️ **`ingress` 模式路径豁免**：必须**显式白名单**（配置或源码级模块清单），判据 = 「白名单条目数**只减不增**」+ 「Phase 6 后 `strict` 为默认、`ingress` 需显式 opt-in」⇒ 否则「5~7 套收敛为 1 套」不可证伪。入站同时带两套载体 ⇒ **fail-loud**（不静默择一）。
- [x] **V-15**（P1 · **唯一投影** · **新**）：`TxnBlock` 是**唯一语义来源**；Bundle 身份字段与 `TxnBlock` 字段集**逐项一致** ⇒ 判据 = 真源 §4.2 的**显式映射表**（`TxnBlock` 字段 ↔ Bundle 字段名 `txn_handle`/`parent_handle`/`sibling_index`/`sibling_total`/`completion`/`type_id`/`payload_len`/`flags` ↔ 宽度）+ 机械比对脚本，不一致 ⇒ 红。⚠️ **映射表与 V-16 的 grep 禁词不得互相矛盾**（禁词 = `parent_id`/`fragment_id`/`fragment_total`，映射表**不含**它们 ⇒ 两条判据同时可判绿）。适用 Bundle 清单见真源 §4.5。
- [x] **V-16**（P1 · **Fragment 分层** · **新**）：**`cache_bundles_tlm.hh` 不含事务级 fragment 字段** ⇒ `grep -nE '\b(parent_id|fragment_id|fragment_total)\b' include/bundles/cache_bundles_tlm.hh` 无命中（注释除外）。⚠️ **只覆盖 `Cache*` 族**；`first`/`last`/`flit_index`/`flit_count` 属**拍语义** ⇒ **保留**（F-27）⇒ V-16 **不得**把它们判红；其余族见真源 §4.5 backlog。⚠️ **`Cache*` 族不得存在 `transaction_id`**（旧 64-bit 字段）⇒ 否则「删 3 个旧名 + 保留 `transaction_id` + 新增 `txn_handle`」会让 Bundle 出现**两个 64-bit handle 字段** ⇒ 机械闸无判别力 ⇒ 判据并入 V-15。
- [x] **V-17**（P1 · **全局 handle** · **新**）：`handle` **相对判据**（⛔ 不得用「首值 = 1」—— 多 `TEST_CASE` 同进程时顺序依赖 ⇒ 脆弱）：① 同一进程内**严格单调递增** ② **同一 epoch 内不复用**（跨 epoch 是否复用取决于 ③ 的选择）③ `reset_for_testing()` **二选一**并落判据：**(a)** 账本非空 ⇒ **fail-loud**（拒绝 reset，全局单调 ⇒ 绝不复用）；或 **(b)** 引入 epoch，旧 epoch 句柄判为**过期**而非复用（⇒ 跨 epoch 可复用，epoch 内绝不复用）④ 计数器上界 `< 2^62`（避开 CEP `kEvictTxnBase`，F-23），触顶 ⇒ fail-loud（不得回绕）⑤ 跨单元携带时 `handle` **逐位不变**。
- [x] **V-18**（P1 · **无裸 payload 指针** · **新**）：`TransactionRecord` **不再持有** `tlm_generic_payload*` ⇒ `grep -n "tlm_generic_payload\*" include/framework/transaction_tracker.hh` 无命中；且跨 `PacketPool::release` 的账本条目在 ASan 下无 UAF。
- [x] **V-19**（P2 · **账本生命周期** · **新**）：① 10k 事务后账本条目数有**上界**（条目**真删**）；② 三态由**单调水位 `next_issued_`** 判别：`handle < next_issued_` 且不在账本 ⇒ **已完成 / 过期**（合法迟到响应）；`handle >= next_issued_` 且不在账本 ⇒ **未知**（⇒ 孤儿 ⇒ V-3d fail-loud）⇒ 迟到响应**不**被误判为孤儿，同时账本有界。
- [x] **V-20**（P1 · **发送失败 fail-loud** · **新**）：`OutputStreamAdapter::send()` 返回 false（序列化失败 / port 空）⇒ **必须**在 `TlmUnit` 边界被检查并 fail-loud（否则事务在链路上**静默消失**，F-25）⇒ 行为用例：构造序列化失败并断言报错。
- [x] **V-21**（P1 · **零值语义** · **新**）：`TxnBlock{}` **全 0**；`handle == 0` 的块在边界被判为**缺失**（与「未携带」等价）；`sibling_total == 0` 非法。
- [x] **V-22**（P1 · **并发安全** · **新**）：`TransactionTracker` 加内部 `std::mutex` ⇒ 多线程注入用例（`DGpuBoard::sim_loop` 在 `std::thread`，F-22）下 **无 TSAN 报告**、无账本撕裂。
- [x] **V-23**（P1 · **CEP 命名空间共存** · **新**）：CEP 的本地事务命名空间（snoop 高位定位 / `kEvictTxnBase` / `ualink` completion 计数 / `mesif`·`chi` 自分配，F-23）与全局 `handle` **并存且不冲突** ⇒ 判据：全局 handle 空间不与 CEP 预留段重叠 + CEP 既有事务不被判为「孤儿」（V-3d）。
- [x] **V-24**（P1 · **窄字段豁免** · **新**）：**全局 `handle` 不得走窄字段路径** ⇒ 判据按 **Bundle 类型名枚举**（不按「已列清单」）：`Cache*`（64-bit，**承载** handle）· `Cr*`（`cr_bundles_tlm.hh:38`，8-bit）· `NoCFlitBundle`（64-bit）· `Dma*`（`dma_bundles_tlm.hh:49,90`，32-bit `tag`）· `PcieTlpBundle`（32-bit `trans_id`）· `PcieDllp*`（`pcie_dllp_bundles_tlm.hh:51`，32-bit）· `Dgpu*`（`dgpu_bundles_tlm.hh:36`，32-bit）· `CohIfBundle` ⇒ **除 `Cache*` 外一律不承载**全局 handle。⚠️ **实际截断点**也须覆盖：`pcie_requester_engine.cc:63`（32→16）· `pcie_completer_engine.cc:167,192,220`（32→8）· `pcie_tlp_wire_bundle.cc:55`（→8）⇒ 判据 = 「**无**把 64-bit handle 塞进窄字段而无断言」的代码路径」+「这些类型上不出现 `txn_handle`」。
- [x] **V-25**（P1 · **单 outstanding 前提** · **新**）：壳内 ChStream 跳在 Phase 1~4 **同时最多 1 笔在途** ⇒ 断言：**同一配对通道**上同时持有多笔 outstanding ⇒ **fail-loud**（⇒ V-3c 不会退化为恒真判据）。⚠️ **判据形式**按本 ADR 2026-12-04 SU 收敛为「同一配对通道」（原表述按字面会误判 D4 双配对通道违规；**意图不变**）；**单 outstanding 仅约束壳内 ChStream 配对通道**，**Packet 链路允许 N outstanding**（per `ADR-X.25` D25-3 · 本 ADR 2026-12-20 SU ③）。⚠️ 流水化叶子（CEP MSHR 类）**不得**被包壳 ⇒ **Phase 5 前置条件** = 独立关联 token（backlog）。
- [x] **V-26**（P1 · **单写者** · **新**）：**跨 DSO 分配 `handle` = 禁止项** ⇒ 装配期检查（当前 DSO ≠ 定义 DSO ⇒ 拒绝分配）⇒ 判据：插件 DSO 内触发分配 ⇒ fail-loud；且**同一进程内** `handle` 全局唯一（不出现两个 DSO 各自发出 `handle=1`）。

---

## 关联

- **取代**：BlueModule 计划（`ADR-X.18` 未签发）—— 继承其容器目标（R2/R3/R4），**R7 未覆盖**（见 D8 映射表），不是无差别超集。
- **取代（已签批/已实施 ADR 的身份载体决策）**：
  | ADR | 状态 | 被取代的范围 | 处置 |
  |---|---|---|---|
  | `ADR-X.1`（事务追踪 ID 分配策略） | ✅ 已实施 | §1「存储位置 = `Packet::stream_id` + `TransactionContextExt::transaction_id` 双层同步」+「传播方式 = `get_transaction_id()` 优先 Extension、回退 `stream_id`」 | **已追加 `## Status Update`**（正文不改）；取代**已随本 ADR 转已决生效** |
  | `ADR-X.6`（事务集成） | ✅ 已实施 | §1「保留 `Packet::stream_id` 作 fallback」+「`get_transaction_id()` 回退 `stream_id`」+「`TransactionContextExt` 存完整上下文」 | **已追加 `## Status Update`** |
  | `ADR-X.7`（事务处理） | ✅ 已实施 | **无**（本 ADR **不取代**其决策）—— 其「`g_sub_tid{20000}` 子事务 id 契约」（`include/core/tlm_module.hh:57-58`）与本 ADR 的**全局 `handle` 构成两个 id 空间** ⇒ **并存登记**，不静默合并（见下方「并存（不合并）」条 + `ADR-X.7` SU） | **已追加 `## Status Update`** |
  | `ADR-X.8`（分片设计） | ✅ 已确认 | §3 标识设计的**载体位置**（TLM Bundle 侧 `parent_id`/`fragment_id`/`fragment_total` 退役 ⇒ 改名 `sibling_*`）；**语义不变** | **已追加 `## Status Update`**（含「同名两义」根因消解） |
  | `ADR-X.19`（TLMModule 删除） | Proposed | **无**（本 ADR 不涉及其「交易生命周期钩子」决策） | — |
- **关系（非取代）**：`ADR-X.8`（分片设计）—— 本 ADR 复用其标识设计，**不复活** `TLMModule` 的 `FragmentBuffer`；`ADR-X.19`（TLMModule 删除）—— 删除的是偏离实现，**不否定分片能力**。⚠️ **D9 改变了分片字段的层级归属**（事务层 vs 链路/拍层）⇒ **已给 `ADR-X.8` 追加 `## Status Update`**（§3 的 `fragment_id`/`fragment_total` 在 TLM Bundle 侧退役、改名 `sibling_*`，在事务层语义保留）。
- **外部先例（参考，非依据）**：gem5 `v25.1.0.0`（F-20）—— 身份=对象指针、一父多子=MSHR 对象图、**无事务链 / 无 fragment id**、per-hop `senderState` 栈只做回程簿记。⚠️ 其「Packet 全程同一对象」的前提在本仓**不成立**（F-3/F-4 边界重建 Packet）⇒ **不可照搬对象身份**，必须自建标量 `handle`。
- **真实约束**：`ADR-CEP-07` 决策 6 / `INV-CEP-07-IC5`（冻结面）；`ADR-DGPU-08` §2.4 / Inv-3（4 头冻结集 + 23 ABI）—— `pcie_display_device.hh` / `pcie_bundles_tlm.hh` 在其内，本 ADR **不动**。⚠️ 理由（F-21）：`pcie_bundles_tlm.hh` 含 **32-bit `trans_id`** ⇒ **显式豁免**（PCIe tag 语义独立 + 32-bit 装不下全局 `handle`）⇒ D9 的 Bundle 改版**不触碰**该文件（V-10 / V-24）。
- **复用（不受影响）**：`ADR-X.15`（SimModule exposed-port 数据通路）—— `TlmUnit` 壳内组合 `ChStreamModuleBase` 叶子时沿用该机制，不推翻。
- **并存（不合并）**：CEP 的**协议本地事务命名空间**（snoop 高位定位 / `kEvictTxnBase = 1<<62` / `ualink` completion 计数 / `mesif`·`chi` 自分配，F-23）⇒ 全局 `handle` 与之**并存**，全局 handle 空间**避开**其预留段（V-17/V-23）。CEP 事务**不被判为「孤儿」**。
- **决策粒度说明**：本 ADR 的身份收敛（D2/D3/D4/D9）是**框架级**决策（影响 CEP / 全部 Bundle 族 / 全部模块），**不是** `TlmUnit` 专属；`TlmUnit` 只是它的首个消费者。⚠️ 若后续继续增长（正文已超 250 行目标），自检结论 = **不是设计规格**（实施形态 / 映射表 / 逐项处置表 / 迁移清单全在真源 §4 与 change `design.md`）⇒ 无需拆分；若再增长则把「身份真源」独立成篇。
- **真源**：`docs/architecture/15-tlm-unit-architecture.md`（本 ADR 的详细架构）、`docs/architecture/02-transaction-architecture.md`（交易处理现状）。

## Status Update

- **2026-12-02 · 载体补漏（无决策变更；已被下条取代）**：D2 要求跨边界携带 `(root_tid, role)` 并 fail-loud，但 D4 的 `ProtoMetaExt{type_id, flags, len}` **装不下** `root_tid`（F-1 已点名 `TransactionContextExt` 缺 `root_tid`/`split_role`）⇒ **V-3a 当时无可判载体**。补法：新增**独立**事务身份载体 `TxnIdExt{uint64_t root_tid; uint8_t role; uint8_t flags;}`（`role ∈ {ROOT, CHILD, FRAGMENT}`），与 `ProtoMetaExt`（载荷类型/长度）**分立**；`TransactionContextExt` **不扩字段**（保 ADR-X.8 §3 标识语义原样）。D2/D4/V-3a 与 `docs/architecture/15-tlm-unit-architecture.md` §5.1/§5.2 同步。D1/D3/D5/D6/D7/D8、选项对比、Verification 判据集合（V-1~V-13）均未变更。
- **2026-12-02 · 修订二：身份收敛的加固与取代登记（**决策变更**；metis + oracle 双审驱动）**。
  - **取代关系（对已签批 / 已实施 ADR）**：`ADR-X.1`（`stream_id` + `TransactionContextExt` 双层同步 + `get_transaction_id()` 静默回退）· `ADR-X.6`（同三项 + `TransactionContextExt` 存完整上下文）· `ADR-X.8`（§3 标识的**载体位置**；语义不变）—— **均已追加 `## Status Update`**（正文不改；取代**待本 ADR 转已决后生效**）；`ADR-X.7` 的 `g_sub_tid{20000}` 子事务 id 契约 ⇒ 与全局 `handle` **并存登记**（两个 id 空间，不静默合并）。
  - **决策变更**：**D2**（唯一真源 + 唯一 POD 投影 `TxnBlock`；`handle` 全局单调 + **单写者**（只主 DSO 分配）；`completion` 取代 `role`；`TxnIdExt`/`ProtoMetaExt` 合并退役；`TransactionContextExt` 身份职责退役；**入站双模式** strict/ingress；**壳内单 outstanding** 前提）· **D3**（账本 = 全局 `TransactionTracker` + **内部 mutex** + 单写者 + **水位三态** + `expected` 派生规则 + API 不外泄内部指针 + `reset_for_testing()` 二选一）· **D4**（载荷元数据并入 `TxnBlock`）· **新增 D9**（Fragment 分层 + 逐族裁决 + `Cache*` Bundle 身份字段改版）。
  - **事实纠错**：初稿称「`pcie_bundles_tlm.hh` 不含事务身份字段（已核）」**错误** —— 该文件含 `trans_id`（`ch_uint<32>`，`:69`）+ `requester_id`（`:68`）⇒ D9 / V-10 改为**显式豁免**（PCIe tag 语义独立 + 32-bit 装不下全局 `handle`）。
  - **Verification 判据集合**：V-1~V-13 → **V-1~V-26**（新增：唯一真源 / 唯一投影 / Fragment 分层 / 全局 handle / 无裸 payload 指针 / 账本生命周期 / 发送失败 fail-loud / 零值语义 / 并发安全 / CEP 命名空间共存 / 窄字段豁免 / 单 outstanding / 单写者），按 Phase（P1~P4）标注 + change AC 映射。
  - **措辞纠正**：「零转换」→「同字段集 + 唯一转换对，语义零有损」；查表 O(1) → **O(log n)**；带宽收益 → **净增约 16 字节/Bundle**（收益在语义不在带宽）。
  - **⚠️ 对已立项 change 的影响**：`openspec/changes/cpptlm-tlm-unit-kernel/` 的 **A-2 / A-3 / A-4 / A-6 / A-10 / A-11 / A-13 / A-17**（8 条）需按 V-3*/V-13~V-26 重新对齐；其中三处**正面冲突**：① **A-4**「⛔ 不改任何 Bundle 结构体」与 **D9** 冲突；② **A-6** 要求 `TxnIdExt`/`ProtoMetaExt` 分立且 `transaction_context_ext.hh` 零 diff ⇒ 与 **D2/D4** 冲突；③ **A-13** 要求 `transaction_context_ext.hh` 零 diff ⇒ 与 **D2** 冲突。**本 ADR 不代改 proposal**（工件归属属 planner / `rdd-builder` P0）。
  - **未变更**：D1 / D5 / D6 / D7 / D8 的决策内容；D7 冻结面**不因本次身份重构而扩大或缩小**。
  - ⚠️ **评审轮次与逐条 finding 的明细**见审稿报告 `.rddf/reviews/ADR-X.20.md`（metis 1 轮 + oracle 2 轮 + critic 1 轮）—— 本段只留**决策变更**与**取代关系**。
- 实施变更以追加本段的方式记录（本 ADR 已转已决；后续变更仍按 ADR 不可变纪律只追加本段）。
- **2026-12-03 · Phase 1（P1）实施完成并归档（无决策变更；仅记录实施事实）**：change `cpptlm-tlm-unit-kernel` 已实施并归档 ⇒ 路径由 `openspec/changes/cpptlm-tlm-unit-kernel/` 迁为 **`openspec/changes/archive/2026-12-03-cpptlm-tlm-unit-kernel/`**（正文两处路径引用按「真源 3 不可变」纪律**不改**，以本段为准）。实施事实：**D2/D3/D4/D9 的 Phase 1 面全部落地** —— 唯一真源 `TransactionTracker`（全局 handle / 内部 mutex / 水位三态 / 单写者 / 无裸 payload 指针）+ 唯一投影 `TxnBlock`（全 0 哨兵）+ 唯一转换对 `to_block`/`from_block` + `Cache*` 族 8 字段改版与全仓使用者迁移 + `TlmUnit` 基类与边界 codec。⚠️ **实现侧的两处合规动作**（均为「按已签批条款执行」，**非新决策**）：① `TLMModule::createSubTransaction` 按 `ADR-X.7` `## Status Update`（2026-12-02）的**生效条件**（「新增子事务的 id 走 `ADR-X.20` 的全局 `handle`」）改走 `allocate_handle()` + `upsert` + `link_transactions`，不再使用 `g_sub_tid{20000}`（**`ADR-X.7` 的「正式取代」仍待其自身另行裁决**，本 ADR 不代裁）；② `traffic_gen_tlm` 的 `txn_handle` 从 1 起（0 = `TxnBlock` 哨兵，V-21）。验收：critic 2 轮（REJECT → APPROVE）+ verifier 本地验收 PASS（A-1~A-31 **31/31**）⇒ 报告 `.rddf/reviews/cpptlm-tlm-unit-kernel-arch-review.md` / `.rddf/reviews/cpptlm-tlm-unit-kernel-verify.md`。**Phase 1 之外（P2 聚合 / P3 分片 / P4 时间层 / P5 试点迁移 / P6 容器迁移）未动**，见 `docs/architecture/15-tlm-unit-architecture.md` §7。
- **2026-12-03 · 目标形态澄清与 BlueModule 计划作废登记（无决策变更；仅收窄表述与承接关系）**：
  - **BlueModule 计划正式作废**：该计划全文以 `BlueModule` 命名；它**从未签发 ADR**（`ADR-X.18`），且其目标（可复用子拓扑统一）已由本 ADR 的 `TlmUnit` 体系承接。**自本条起，仓内所有活文档不得再以 BlueModule 作为待实施目标**；其计划文件 `.rddf/plans/20261201-blueprint-module-unification.md` **已删除**（2026-12-03 用户裁决：内容过期、无需保留；⚠️ 本 ADR Metadata 段的 `Parent` 行仍按「真源 3 不可变」纪律保留该路径作历史指认，**该路径当前不存在**）。本 ADR 正文 D8 映射表保留为**历史承接记录**（R1~R7 逐条处置仍有效），`R7`（实例级端口数）继续为 backlog，落地归属 **P6**。
  - **目标形态（用户裁决，属对 D1/D8 的澄清，不改变决策）**：① `TlmUnit` 是**可复用子拓扑的单位**；② 后续所有业务设计都基于 `TlmUnit` 子类的拓扑构成；③ `TlmUnit` 业务子类可通过**包含子 `TlmUnit` 成员**和 **`ChStreamModuleBase` 成员**实现业务功能；④ `ChStreamModuleBase` 业务子类提供的可传输 Bundle 类型的 Stream 接口**必须经 `TlmUnit` 才能和外部对接**；⑤ `TlmUnit` 隔离 Packet payload 与 Bundle；⑥ `TlmUnit` 层保证事务信息**转换成 Bundle 并从 Bundle 转换回来不丢失**；⑦ `TlmUnit` 实施后**逐步移除 `TLMModule` 等 Legacy 基类**（删除动作归 `ADR-X.19` 承接，本 ADR 不代裁）。落在真源 `15-tlm-unit-architecture.md` §1/§3.2/§3.3/§7 与本文 D1/D2/D8 的口径澄清。
  - **P1 状态措辞收窄**：P1 的产物是**契约层**（基类 / `TxnBlock` / 账本 / codec / 测试），**生产未接线** —— 未注册 `ModuleFactory`、无生产装配、codec/账本主要由 `[tlm_unit]` 测试覆盖。该限定适用于真源 15 / `02-transaction-architecture.md` §10 / 本条以上各段中「已实施」的读法；不影响 P1 的验收结论（critic 2 轮 + verifier 31/31）。
  - **ingress 与 `flags` 的口径澄清（N2，无决策变更）**：D2 正文「ingress 自动分配 handle + 打 `flags` 标记」与 **V-13/A-21⑧「`flags != 0` ⇒ fail-loud」** 冲突。实现选择 = **ingress 不写 `flags`**（恒 0），ingress 身份由「模式 + 白名单」表达（`change design.md §8` 已登记；真源 §4.2 ingress 行同步）。D2 正文按「真源 3 不可变」不改，以本条为准；`flags` 留待后续阶段定义语义后再启用。
  - **规格与测试卫生（2026-12-03 复审发现，随本条同批修复）**：① 主 spec `openspec/specs/tlm-unit-kernel/spec.md` TUK-01 原句「`TxnBlock{}` SHALL 全 0，且 `sibling_total` SHALL 默认 1」**自相矛盾**且与 V-21 冲突 ⇒ 改为「全 0；`sibling_total == 0` 为哨兵/非法」；② `test_tlm_unit_kernel.cc` 的 A-18② 原为恒真常量断言（且「嵌套 tick 深度遵循 MAX_DEPTH」与 `tick()` 无深度检查的事实不符）⇒ 改为**真实三层嵌套 tick + 计数**用例，装配期 `MAX_DEPTH` 仅作常量守卫；③ A-13「必须有 diff」判据原用 `merge-base` ⇒ change 合入主干后**必假红** ⇒ 改为**钉死基线**（与 `test_cep_module_factory_seam.cc:46` 的 `kCepBaselineCommit` 同范式），`TLM_UNIT_BASELINE_COMMIT` 仅作调试覆盖。以上三项均不改变 V-1~V-26 的任何决策语义。
  - ⚠️ **不改变**：D1~D9 决策内容、选项对比、Verification 判据集合、冻结面范围。**不重开** BlueModule 的命名/ADR 序号决策（`ADR-X.18` 永久保留为未签发占位）。
- **2026-12-04 · `ADR-X.18` 承接转发/方向契约 + 本 ADR 序号占位解除（决策形式限定，不改变 D1~D9 决策意图）**：
  - ⚠️ **承接关系**：本 ADR 的 P1 只裁决了「单单元边界」——**关联流程只有五步（外部入 / 壳内出 / 叶子出 / 壳内入 / 外部出*响应*）**，**无「外部出（请求）」**。⇒ 一个 `TlmUnit` 把**不是自己发起**的请求转发给另一个 `TlmUnit`，在 P1 契约层**无路径**。该缺口由 **`ADR-X.18`（TlmUnit 转发与方向契约）** 承接：新增出向请求 codec 路径 + 出向响应方向打标 + `ShellOutstanding` 按配对通道分槽。
  - **V-25 判据形式限定**（X.18 D5）：V-25 现文「壳内 ChStream 跳…**同时最多 1 笔在途** ⇒ 断言：壳同时持有**多笔 outstanding** ⇒ fail-loud」按字面会判「双配对通道」违规。⇒ **判据形式收敛为**：**同一配对通道**上同时持有多笔 ⇒ fail-loud。⚠️ **意图不变**（防的是「同一通道多笔在途 ⇒ 靠响应自带 handle 自证 ⇒ 循环论证 ⇒ V-3c 退化为恒真」），仅表述形式更正 —— 原表述与其自身意图冲突：透传单元在同一条壳↔叶跳上需**同时**持有「请求向」与「响应向」两个配对上下文，二者各自单在途，V-3c 在两条通道上**仍各自可证伪**。
  - **与 D2「外部跳不受此限」的关系（无冲突）**：D2:79 已明文「**外部 Packet 跳不受此限**（响应自带 handle ⇒ 直接查账本配对 ⇒ 可 N 笔在途）」。X.18 的分槽只作用于**壳↔叶跳**，与该条正交；X.18 亦**不**放开外部跳的多笔并发（仍属 Phase 5 前置）。
  - **`complete_from_leaf` 的异常路径补充要求**（X.18 B-6 / V-7）：实测本 ADR 落地的 `complete_from_leaf` 中 `throw` 发生在 `slot_.reset()` **之前**（`include/core/tlm_unit_codec.hh:147-162`）⇒ **回声违例后槽保持占用**。本 ADR 视该行为**有意保留**（配对已不可信 ⇒ fail-loud 即终态，需上层显式 `reset()`）；但 X.18 要求**出向 `send` 失败**路径 SHALL 释放通道槽（否则后续事务永久 fail-loud = 卡死）。⇒ 两条语义不同，勿混。
  - **序号占位解除**：本段此前（2026-12-03「目标形态澄清」条目）登记的「`ADR-X.18` 永久保留为未签发占位」**自本条起失效** —— 2026-12-04 用户裁决「BlueModule 计划已遗弃，无需为其保留编号」⇒ **`X.18` 由 `ADR-X.18-tlm-unit-forward-direction-contract.md` 占用**。⚠️ 历史指认仍成立：BlueModule **从未签发 ADR**、其计划文件 `.rddf/plans/20261201-blueprint-module-unification.md` **已删除**；本 ADR 正文 D8 的 R1~R7 映射表**继续作为历史承接记录有效**，不受编号复用影响。
  - ⚠️ **不改变**：D1~D9 的决策内容、选项对比、Verification 判据集合（V-1~V-26 条目本身不删不改，仅 V-25 的**读法**由本条限定）、冻结面范围。
  - ⛔ **本条不授权实施**：`ADR-X.18` 的 V-13 要求在本 ADR 的**后继真源** `docs/architecture/15-tlm-unit-architecture.md` §4.3 补「外部出（请求）」一步，该补步须待 X.18 转已决后执行。

- **2026-12-09 · 判据回填（实施事实；无决策变更）**：`## Verification` 章的判据 checkbox 按**逐条代码定位 + 当前构建绿灯**回填 —— **已勾 16 条**（V-1 / V-2 / V-3a / **V-3b** / V-3c / V-3d / V-12 / V-13 / V-15 / V-16 / V-17 / V-18 / V-21 / V-23 / V-25 / V-26；其中 **V-3b** 的勾选依据是**同日「判据口径澄清」条目**给出的有效口径，非原判据句）；**未勾 13 条**，分三类：①**未实施的 Phase** —— P2：V-4 / V-5 / V-8；P3：V-11；**P4：V-6 / V-7 —— 当前代码直接违反 R2/R3**（`include/core/event_queue.hh:37-39` 比较器只比 `fire_time`、`:49-57` `run()` 不 delete Event ⇒ 真源 15 §8 的「顺序无关 / Event 不泄漏」当前不成立）②**部分实现** —— V-9（运行级判据，无专属 tag）/ V-10（含两义：D7「放开 `pcie_endpoint_ip.hh`」未执行且与 A-13 相反）/ V-19（缺 10k 上界用例）/ V-20（`check_send_result` 无生产调用点）/ V-22（无 TSAN 取证）/ V-24（窄族枚举不全）③**须裁定** —— V-14（`FragmentBuffer{parent_id,fragment_total}` + `TLMModule::fragment_buffers_` 残留与 `:291` 的「**不复活**」条款冲突）。
  ⚠️ **计数失真登记**：本文正文自称判据集合 = `V-1~V-26`，实为 **29 行**（V-3 拆 a/b/c/d）⇒ 登记待裁定（⛔ 本次不改正文措辞）。
  证据（判据要点 + 实现 `文件:行` + 符号名 + 测试载体 + 可复跑复核命令 + 判定）与**回填清单**见 `.rddf/reviews/tlm-unit-decision-alignment-audit.md`（5 源双向差集为空：29 / 8 / 5 / 5 / 16 条）。⛔ 本段**不代裁**任何判据口径。
- **2026-12-09 · 判据口径澄清（逐条五元组；语义收窄/取代/豁免只登记于本段，Verification 原判据句与编号不动）**：
  - `criterion=V-3b` / `original=SUPERSEDED（取代依据 = **本文 R10** :224 同批；X.18 D4 为**双通道扩展补充**）` / `effective=零回声分情形 —— ①恰有一条 awaiting 且回声为 0 ⇒ 壳覆写并通过；②REQ+RSP 同时 awaiting 且回声为 0 ⇒ 歧义 ⇒ fail-loud；③非 0 且不匹配 ⇒ 由 V-3c 覆盖，不另造重复判据` / `evidence=include/core/tlm_unit_codec.hh:328-348（双通道 awaiting 时拒绝零回声）+ test/test_tlm_unit_kernel.cc:883-919（A-19① 覆写后通过 ⇒ 分支①）+ **test/test_tlm_unit_poc_topology.cc:406-413（[poc_s09] · AC-X18-V8b 第 3 例 · ContainsSubstring("歧义") ⇒ 分支②的 fail-loud 载体）** + docs/adr/ADR-X.20-tlm-unit-transaction-kernel.md:224（R10 覆写机制 · **同批权威**）+ :252（V-3c 机制说明 · **同批权威**）+ docs/adr/ADR-X.18-tlm-unit-forward-direction-contract.md:64-77（双通道分槽规则 · 双通道扩展补充）` / `checkbox=[x]（effective）` / `owner=none`
  - `criterion=V-10` / `original=SPLIT` / `effective=子项 A「`cpptlm_emulator.h` 零 diff」= PASS；子项 B「放开 `pcie_endpoint_ip.hh`（移除 frozen 项）」= PENDING（frozen 项仍在）` / `evidence=test/test_tlm_unit_kernel.cc:797-826（A-12 守 4 头）+ test/test_cep_module_factory_seam.cc:131-141（frozen 向量仍含 pcie_endpoint_ip.hh）+ docs/adr/ADR-X.20-tlm-unit-transaction-kernel.md:125-133（D-7 的解冻前置）` / `checkbox=[ ]（partial —— 拆分后整体不勾）` / `owner=D-7 解冻实施 change（先补替代判据、再移除 frozen 项；⛔ 本轮不代做）`
  - `criterion=V-14` / `original=PARTIAL` / `effective=双层判定 —— ①P1 范围：受控 `TlmUnit` 路径与真源 §4.6 已枚举项已完成、**未新增**第二套身份载体；②仓级终态：legacy `FragmentBuffer` 仍在（由 `TLMModule` 实际读写），待 `ADR-X.19` V-8 删除` / `evidence=include/ext/transaction_context_ext.hh:28 + include/core/sim_object.hh:39-44 + include/core/packet.hh:103-106（身份四字段已退役）· include/core/sim_object.hh:46-54 + include/core/tlm_module.hh:90-103（legacy `FragmentBuffer` 残留）+ docs-archived/adr/ADR-X.19-tlm-module-legacy-removal.md:158（V-8 删除义务）` / `checkbox=[ ]（partial —— 「不复活」≠「不存在」，仓级唯一性未闭合）` / `owner=cpptlm-tlm-module-legacy-cleanup（既有载体，⛔ 不新建重复清退议题）`
  - ⚠️ 「不复活」只禁止**重新采用**、不等于仓内**已不存在**；⛔ 本段不把 legacy 残留豁免成「非身份载体」。


- **2026-12-15 · 覆盖补全回填（实施事实；无决策变更）**：按[覆盖缺口补全]回填 **9 条** checkbox（V-4 / V-5 / V-7 / V-8 / V-10 / V-11 / V-19 / V-22 / V-24）——
  - **V-4 / V-5 / V-8 / V-19**：`TransactionTracker` 新增 `split_transaction` / `complete_child` / `assert_no_outstanding` / `ledger_size`（`include/framework/transaction_tracker.hh`；乱序 `arrived_mask` 聚合、错误/超时 fail-loud、嵌套完成向上传播），用例 `test_tlm_unit_kernel.cc` 的 `V-4` / `V-5` / `V-8/V-19`（`[tlm_unit][tracker]`）。
  - **V-7**：`ModuleFactory::instantiateAll` 增同树 `event_queue` 一致性检查（`src/core/module_factory.cc`），用例 `test_tlm_unit_kernel.cc` 的 `V-7`（正控 + 异 EQ 负例）。
  - **V-10**：`d7` 实施 —— seam/IC5/P-0.4 守卫路径修真实 + exists/已跟踪/baseline≠HEAD；`pcie_endpoint_ip.hh` 移出 frozen 向量与 A-13；替代判据 = 声明面快照 / Bundle 宽度快照 / TLP golden / 23 ABI 独立 case（`test_tlm_unit_kernel.cc` 的 `D7-AC1` / `D7-AC4①` / `D7-AC4④`）。
  - **V-11**：新增 `include/core/txn_boundary.hh`（机械拆分/重组、禁域状态）+ 用例 `V-11`（`[tlm_unit][p3][v11]`）。
  - **V-22**：`scripts/test/tlm_unit_tsan_check.sh`（独立 TSAN harness 8 线程 × 400 轮，0 报告）+ ctest `tlm_unit_tsan_check`。
  - **V-24**：`A-29` 窄族枚举补 `NoCFlitBundle` / `CohIfBundle`（`include/bundles/noc_bundles_tlm.hh` / `cep_coherence_bundles_tlm.hh`）。
  - **实测**：`./build/bin/cpptlm_tests "[tlm_unit]"` = **166 cases / 1427 assertions** 全绿；`[poc_ledger]` 6/201；ctest 9 项全绿；TSAN 0 报告。**仍留未勾 4 条**：V-6（R2 排序键未实施，仅 R3 Event 释放已由 `V6-R3` 用例闭合）、V-9（运行级判据待全量回归）、V-14（legacy `FragmentBuffer` 待 ADR-X.19）、V-20（`check_send_result` 仍仅测试调用点）。
- **2026-12-16 · V-14 仓级② 闭环：Legacy `FragmentBuffer` / `TLMModule` 删除落地（ADR-X.19 A2；无决策变更）**：change `cpptlm-tlm-module-legacy-cleanup` 已实施并归档（删 `include/core/tlm_module.hh`、从 `include/core/sim_object.hh` 移除 `struct FragmentBuffer`；D2/D2b 撤回、不恢复 `g_sub_tid`）。`ADR-X.7` 2026-12-16 SU 已正式退役 `g_sub_tid{20000}` B 空间 ⇒ 本 ADR 关联章/取代表（`:288` / `:303`）「与全局 handle 构成两个 id 空间 ⇒ 并存登记」的历史表述以本段为准（B 空间已退役，当前唯一事务身份真源 = `TransactionTracker` 全局 `handle` + 唯一投影 `TxnBlock`）。V-14 勾选；仓级唯一真源终态闭合（证据：`.rddf/reviews/cpptlm-tlm-module-legacy-cleanup-verify.md` · `git show f76e1852`）。

- **2026-12-16 · V-6 回填（P4 时间层确定性；实施事实；无决策变更）**：独立 change `cpptlm-tlm-unit-v6-event-determinism` 已实施并归档（`openspec/changes/archive/2026-12-16-cpptlm-tlm-unit-v6-event-determinism/`；验收报告 `.rddf/reviews/cpptlm-tlm-unit-v6-event-determinism-verify.md`）。`Event` 增 `phase_rank`/`stable_id`/`intra_id`/`seq`，`EventQueue` 排序键改为 `(fire_time, phase_rank, stable_id, intra_id, seq)`（`DELIVERY(0) < TICK(1)`）；`SimObject::getStableId()` 装配路径 + `initiate_tick()` 赋 `TickEvent.stable_id`/`intra_id=0`；同一完整 key 重复与匿名事件竞争 ⇒ 调度期 fail-loud；`~EventQueue()` 释放未处理事件；测试 `V6-R2`/`V6-R3b`/`V6-AC`（同配置两次运行 + JSON `modules` 乱序 hash 相同）全绿；`[tlm_unit]` 169 cases / 1461 assertions、`[pcie]` 453/36777、`[e2e]` 159/7548 全绿。V-6 勾选；**未勾仅剩 V-9**（运行级全量回归 + `--list-types` 断言）。R4（`delay=0` delivery 推下一拍）当前无生产调度点，登记为后续 backlog（不在本 change）。

- **2026-12-16 · V-20 生产调用点补齐（M4 边界校验单一入口；实施事实；无决策变更）**：M4 change 将端口 `TlmUnitPacketPortInitiator/Target::send` 的投递失败路径统一走 `tlm_unit::check_send_result(ok, unit_name)` ⇒ V-20 的 `send false ⇒ fail-loud` 不再只有测试调用点，生产端口路径有唯一检查点（先释放未送达副本再抛 `TlmUnitBoundaryError`）。证据：`openspec/changes/archive/2026-12-16-cpptlm-tlm-unit-m4-boundary-single-entry/`；`include/core/tlm_unit_packet_port.hh`。

- **2026-12-16 · V-9 回填（P1 运行级零回归；实施事实；无决策变更）**：V-9 运行级复跑全绿（本轮实跑）：
  - `./build/bin/cpptlm_tests "[cep]" -r compact` → `All tests passed (14410 assertions in 666 test cases)`
  - `./build/bin/cpptlm_tests "[pcie]" -r compact` → `All tests passed (36777 assertions in 453 test cases)`
  - `./build/bin/cpptlm_tests "[dgpu_soc_timing]" -r compact` → `All tests passed (12024 assertions in 37 test cases)`
  - `./build/bin/cpptlm_tests "[e2e]" -r compact` → `All tests passed (7548 assertions in 159 test cases)`
  - `./build/bin/cpptlm_sim --list-types | wc -l` → `65`（**条数对齐**，非逐字节 golden diff —— 仓内无 `--list-types` 全量 golden 闸；零 PoC 注册由 `[poc_ledger]` 6/205 与 `X18-V12` 断言提供）；`./build/bin/cpptlm_tests "[poc_ledger]" -r compact` → `All tests passed (205 assertions in 6 test cases)`
  ⇒ 勾选 **V-9**。本 ADR Verification 章判据即全勾；无决策内容变更。

- **2026-12-20 · `ADR-X.25` 实施同步（事务运行时 / 账本复用；append-only · 不改决策文本）**：
  - **触发**：`ADR-X.25` 6 change 实施落地（`cpptlm-tlm-unit-txn-runtime` 等）。
  - **SU 条款**：① `TxnBlock` 8 字段与身份语义**保持零变更**（`V-25` / codec 冻结面零 diff 实测通过）；② `ADR-X.25` D25-3 本地运行时表/入口守卫/自发事务/四角色账本**复用**本 ADR 的 `TransactionTracker`（`complete_transaction` / `split_transaction` / `complete_child` / `remove` 不级联语义），未新造第二套身份/账本真源；③ V-25 单 outstanding 仅约束壳内 ChStream 配对通道，Packet 链路允许 N outstanding（`ADR-X.25` D25-3）；④ `ModuleFactory::detect_cycle` 公开纯函数形态不变。
  - **不改**：本 ADR 其余决策与判据文本、Status（Accepted）。
  - **关联**：`ADR-X.25` · `cpptlm-tlm-unit-txn-runtime`。

- **2026-12-31 · `ADR-X.29` 承载范围澄清同步（append-only · 不改决策文本）**：
  - **SU 条款（唯一性适用范围限定）**：D4「只留 `TxnBlock` 一个载体 / 不再有第二个 extension」与 D2「三个薄载体共用同一 `TxnBlock`」的**唯一性约束对象 = 交易事务身份与事务元数据载体**（`handle` / `parent` / `sibling_*` / `completion` / `type_id` / `len` / `flags`）—— 仍禁止任何承载这些字段的第二套载体；**业务协议内容字段**允许由业务族专属 `tlm_extension<T>` 承载（须不含 `TxnBlock` 8 字段）；`V-14` 的机械判据对象仍是**身份载体**（不得据以禁止业务 extension）。
  - **依据 / 关联**：用户 2026-12-31 裁决原文（`ADR-X.29` Metadata「用户裁决（2026-12-31）」条 ③④）+ `ADR-X.29` D29-7「承载分层契约」+ `docs/architecture/15-tlm-unit-architecture.md` §5.1/§5.2（2026-12-31 真源 1 边界澄清修订）+ SystemC TLM 2.0 官方语义（异构 `tlm_extension<T>` 并存、`deep_copy_from` 深拷贝）。
  - **不改**：本 ADR 其余决策与判据文本、Status（Accepted）、既有 SU 原文。
  - **关联**：`ADR-X.29` · `docs/architecture/15-tlm-unit-architecture.md`。

## 修订记录

- **2026-12-25 · Tier 1a · 事实勘误（路径）**：正文活引用 `include/tlm/` → `include/tlm_legacy/`（6 处 / 行 33,38,42,51）；base commit `d53690a9`；依据 Entry #586 + `.rddf/reviews/adr-x-stocktaking-path-registry.tsv`；**决策语义零变**（仅路径前缀替换，无决策增删改）。

- **2026-12-25 · Tier 2 · 事实勘误（路径 · 冻结清单）+ SU 决策口径回写（V-25 判据形式 · consolidation）**：① `## Decision` D7「冻结范围」段的活引用旧路径 → `include/tlm_legacy/`（3 处 / 行 126,127），并对 D7「两条通道」条（行 130）追加 2026-12-15（d7 实施前）时间定语 + d7 AC-2 后当前状态（`pcie_endpoint_ip.hh` 已移出 frozen 向量、3 条 bogus 路径已改为真实位置）—— ⛔ `ADR-GOV-01` D2 禁区「冻结清单」⇒ 本条按 **Tier 2** 记（双审 + 跑对应 consumer），⛔ **不**按 Tier 1a 无审；② `## Verification` V-25 的判据形式按本 ADR 2026-12-04 SU 收敛为「**同一配对通道**」，并补 2026-12-20 SU ③ 的 Packet 链路 N outstanding 口径。**等价性**：原正文语义 = 「壳同时持有多笔 outstanding ⇒ fail-loud」（按字面会误判 D4 双配对通道违规）+ 单 outstanding 未限定链路 ⇒ 当前有效语义 = 2026-12-04 SU「判据形式收敛为同一配对通道 · **意图不变**」+ 2026-12-20 SU ③「单 outstanding 仅约束壳内 ChStream 配对通道 · Packet 链路允许 N outstanding」⇒ 回写后语义 = 与该二 SU 一致；⛔ V-25 条目集合不变、⛔ `[x]` 状态不变、⛔ 判据意图不变、⛔ D7 冻结面**成员集合**不变（仅路径前缀）。依据 `ADR-GOV-01` D2 禁区 + D3(b) + D5 + 本 ADR 2026-12-04 SU（V-25 判据形式限定）+ 2026-12-20 SU ③；base commit `d53690a9`；oracle + critic 双审（报告 `.rddf/reviews/adr-x-stocktaking-tier2-round2-review.md`）；**决策语义零变**（既有 SU 原文零改动）。
