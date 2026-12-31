# ADR-X.29: TlmUnit 流量发生器的形态（跨壳双层 + 业务 extension 承载 + 里程碑计划）

## Status

2026-12-31 · v0.5 · Proposed

## Metadata

- **Author**: architect（build agent · architect mode）
- **Date**: 2026-12-31
- **Parent**: `docs/architecture/15-tlm-unit-architecture.md`（§5.1/§5.2 承载范围已于 2026-12-31 澄清）· `docs/architecture/21-stream-bundle-leaf-design.md` · `ADR-X.18` · `ADR-X.20` · `ADR-X.21` · `ADR-X.22` · `ADR-X.25` · `ADR-X.26` · `ADR-X.27` · `ADR-X.28`
- **关联 change**: `backlog: cpptlm-tlm-unit-traffic-generator`（尚未立项；立项后回填 openspec 路径与 AC 映射）
- **AC 映射**: 待 planner 立项后回填（本 ADR 的 `V29-1`~`V29-8` 为**决策前瞻判据**；feature 级 AC 落 improvement 草稿）
- **详细契约**: `docs/architecture/22-tlm-unit-traffic-generator-design.md`
- **审稿记录**: `.rddf/reviews/ADR-X.29.md`（oracle → critic；轮次与逐组 finding 处置见该文件）
- **范围外（本 ADR 文档批次）**：不改任何源文件 / 配置 / 测试 / openspec 工件；**不改 `ADR-X.20` 与 `ADR-X.21`~`ADR-X.28` 既有正文**；**唯一的 ADR 正文例外** = 向 `ADR-X.20` append 一条 `## Status Update`（登记 D2/D4 唯一性适用范围，见 `## Status Update`）—— 另 `docs/architecture/15-tlm-unit-architecture.md` §5.1/§5.2 的承载范围澄清（+ 其 `## 修订记录`）；`docs/adr/README.md`（生成区间）与 `docs/architecture/README.md`（登记行）机械更新
- **后续实施 change 预期允许修改的既有文件（**仅登记，非本批次改动**）**：`include/core/param_admission.hh` · `src/CMakeLists.txt` · `test/CMakeLists.txt` · `openspec/changes/<name>/specs/tlm-unit-kernel/spec.md`（`## MODIFIED` delta：`openspec/specs/tlm-unit-kernel/spec.md:20` TUK-01 与 `:124` 改为「唯一**交易事务身份/元数据** extension 载荷」口径，**保留** `:25` 的 grep 禁令）· `docs/adr/ADR-X.22-tlm-unit-assembly-surface-contract.md`（**仅** append 一条 `## Status Update`，按 `ADR-X.27` D27-4 先例：⛔ 不加 `Superseded-By` 四字段横幅、⛔ 不进 `docs/adr/README.md` §6.1 —— 登记「D6 落点条款被 `ADR-X.29` D29-2 scoped 调整」）· `scripts/test/` 下新增 Packet 层业务无关机械闸 + ctest 注册 · 新增叶侧头与 `.cc`（含 `include/ext/` 下的业务 extension 头）
- **序号说明**: `ADR-X.28` 已占，本文取 `X.29`；CppHDL 域参与方式另立 `ADR-X.30`
- **一文档一决策**: 本文只裁「流量发生器的形态」（目标形态 · 壳形态 · 壳↔叶链路 · master 侧叶子粒度 · **壳级桥接契约** · outstanding / `id` / 复位 · 业务承载契约 · 里程碑计划）；CppHDL 域参与方式见 `ADR-X.30`
- **用户裁决（2026-12-31）**：① 激励源平面 = **双层**（壳持身份 + 壳内叶生成）；② **首刀即按目标形态（跨壳）设计**；③ Packet 承载面走 **业务专属 `tlm_extension`**；④ **禁止其他 extension 承载交易事务是对的**（身份/元数据仍只由 `TxnBlock` 承载），**但不得禁止其他 extension 承载业务内容**；⑤ **behavioral 与 cpphdl 模型之间不需要 cycle 对齐，只需 packet 事务层一致**（落 `ADR-X.30` D30-4）

## Context（背景与问题）

### 事实基础（读码实测，2026-12-31）

- **叶子层只有从设备视角**：`include/tlm_unit/mem_mapped_leaf.hh:38` 的 L2 `MemMappedSlaveLeafBase` 固定 5 流槽 = `rd_req(In) / rd_beat(Out) / wr_addr(In) / wr_beat(In) / wr_resp(Out)`；`include/tlm_unit/interface_channel.hh` 全篇只有编译期元数据 ⇒ **不含槽存储**。
- **Stream Bundle 叶层至今没有任何连接机制**：`include/tlm_unit/stream_bundle_leaf.hh:24-30` 的 L1 基类 `set_stream_adapter` **拒非空 adapter** ⇒ 叶不 mirror ChStream 端口；`docs/architecture/21-stream-bundle-leaf-design.md` §1 明文「首刀叶子不进 `ChStreamAdapterFactory`、不 mirror 流端口、不接 JSON `connections[]`」；`src/core/module_factory.cc:1694-1714` 对 TlmUnit 宿主的未注册 leaf 直接 `fail_hard`（`ADR-X.22` V22-18 / B-3）；`ModuleFactory::addInstanceForTesting` 在 `#ifdef CPPTLM_TESTING` 内（`include/core/module_factory.hh:486-492`）⇒ **把叶放进 `internal_factory` 的三条路全堵死** ⇒ 唯一合法路线 = `ADR-X.25` D25-1 / `ADR-X.26` D26-6 的 **C++ 直接组合成员叶**。
- **既有从侧叶的三段相位**：`src/tlm_unit/mem_mapped_ram_leaf.cc:35-165` = **comb**（只算 `ready`/`valid`/payload，不改状态）→ **拍前快照**（拍 k）→ **advance_edge**；`src/tlm_unit/mem_mapped_ram_leaf_cpphdl.cc:219-338` 同构。`wr_addr.ready = idle && !rd_req_valid`（`:41`，读优先，同拍组合依赖请求 `valid`）⇒ master 侧必须严格遵守「先写请求 → 对端 tick → 再读回对端字段」。
- **既有桥的槽字段映射与 master→从设备一致**：`src/tlm_unit/mem_mapped_ram_leaf_cpphdl.cc:219-285` 读 L2 请求侧 `valid`+`payload` 与响应侧 `ready` → 驱 CppHDL `ch_in`；`:297-311` 回写请求侧 `ready` 与响应侧 `valid`+`payload` ← `ch_out` ⇒ 差别仅在 **C++ 接口参数类型**（锁 `step(MemMappedSlaveLeafBase&)`）与既有文件冻结面（`ADR-X.28` D28-6 零 diff 清单含 `src/tlm_unit/mem_mapped_ram_leaf*.cc`）⇒ **不需要新写 CppHDL 桥**。
- **Packet 平面有 cycle 结构，但无 credit / 背压**：投递 = `SimplePort::send()` **同步直调**对端 `recv()`（`include/core/simple_port.hh:115-121`）⇒ 入队发生在发送方 `tick()` 栈内、**不产生 DELIVERY 事件**；消费在接收方**下一个尚未执行的 `tick()`** ⇒ 同拍内按 `TickEvent.stable_id`（= `getStableId()`）字典序决定 ⇒ **0 拍或 1 拍**（`ADR-X.20` D5 R2 + `ADR-X.25` D25-3 确定性条）⇒ 固定配置确定可复现。但 `recvReq`/`recvResp` 只 `inbound_.push(pkt)`（**无界 `std::queue`**，无容量 / 拒绝 / 等待 —— `include/core/tlm_unit_packet_port.hh:119-124,171,198-203,250`）⇒ `ADR-X.25` D25-6 + F-11 明文 v1 **不提供**背压 / retry / timing 契约；credit 机制**不在 Packet 平面**（`CreditStream` 是 36 行 0 引用 stub；真实实现是 NoC `RouterTLM` + `BidirectionalPortAdapter` 与 PCIe `FcTokenBucket`）⇒ 跨壳背压 = 已登记 backlog `cpptlm-tlm-unit-nonzero-latency-backpressure-research`（P3 暂缓）。
- **Packet 跳允许 N outstanding**：`ADR-X.20` D2:79 + 2026-12-20 SU ③「**外部 Packet 跳不受此限**（响应自带 `handle` ⇒ 查账本配对 ⇒ 可 N 笔在途）」⇒ outstanding 上限来自 MemMapped `id` 仅 4 bit，**不**来自 outstanding 机制。
- **`id` 是链路层局部量**：`ADR-X.20` D2:79「作用域限定：仅限事务层自己的跳（外部 Packet 跳 + 壳内 ChStream 跳）；NoC/fabric/PCIe 路径**保留各自的本地 id**，显式豁免」⇒ 协议 `id` 与全局 `handle` 正交。
- **载荷面与 extension 机制**：`Packet::payload` = `tlm::tlm_generic_payload*`（`include/core/packet.hh:58-79`）；载荷核心字段 = `cmd` / `addr` / `data` / `len` / `response_status`（**5 值**：`OK/INCOMPLETE/GENERIC_ERROR/ADDRESS_ERROR/COMMAND_ERROR`，`include/tlm_legacy/tlm_stub.hh:51-57`；**本仓 stub `TLM_OK_RESPONSE = 0`**，与 SystemC 参考实现方向相反）⇒ **无任何协议专属命名字段**。extension 挂在 **`tlm_generic_payload`** 上（`set/get/clear/release_extension<T>()`，`tlm_stub.hh:125-277`），`deep_copy_from` **克隆全部 extension**（`:200-213`），`Packet::clone_for_split()` 深拷贝 payload + 全部 extension（`src/core/packet_clone.cc:29-38`）⇒ **跨壳 / 跨拆分保真**。⚠️ `TLM_EXTENSION`/`TLM_EXTENSIONS` 宏**不存在**（旧 `GEMSC_TLM_EXTENSION_DEF` 已于 2026-06-10 删除）⇒ 现用法 = 手写 `class X : public tlm::tlm_extension<X>` + `clone`/`copy_from`（样板：`include/ext/mem_exts.hh:8-143`）。⚠️ `set_extension` **返回旧指针** ⇒ 必须按 `include/ext/txn_block_ext.hh:45-50` 体例回收旧指针。
- **「唯一 extension」的真实对象是身份载体**：`ADR-X.20` D2「**三个薄载体共用同一 `TxnBlock`**：① payload extension（**外部** Packet 跳）② Bundle 扁平字段（壳内）③ 账本条目」；`ADR-X.20` R8 / V-14 的机械判据是「仓内不得再有第二套**身份**载体」；`docs/architecture/15-tlm-unit-architecture.md` §5.2 的退役对象 `ProtoMetaExt`（type_id/len/flags）与 `TxnIdExt`（root_tid/role/flags）**均为身份/元数据载体** ⇒ **业务专属 extension 不在其禁止范围**（该边界已由 doc15 §5.1/§5.2 于 2026-12-31 澄清，见该文件 `## 修订记录`）。仓内既有业务 extension 形态：`include/ext/mem_exts.hh`（6 类形态样板）+ `include/ext/error_context_ext.hh`（**有生产消费点**，`include/framework/debug_tracker.hh:140,152`）。
- **`type_id` 只查注册不辨布局**：`include/core/payload_type_registry.hh:35-69` + `src/core/payload_type_registry.cc:9-34`（幂等注册、`uint8_t` id、容量 256、无哨兵、只 `contains_id`）⇒ **布局约定落在承载类自身**（类型化 ⇒ 自描述）。
- **既有壳的族映射是 Cache 族的最小集**：`src/core/tlm_unit_packet_shell.cc:56-72` 只映射 `address` / `size`(=`block.len`) / `is_write`(=`cmd==CMD_WRITE`) / `data`(≤`L` 字节)；响应只映射 `data` + `response_status`；`CacheRespBundle` 的 `is_hit`/`first`/`last` **被丢弃**（`docs/architecture/19-tlm-unit-leaf-shell-pilot-design.md` §3.3 明写「**不越界**（显式声明，不映射；⛔ 不建新 extension）」）⇒ **该约束的代价：Cache 族 = 3 个字段，MemMapped 族 = 9 个字段**（`opcode/size/beat_len/burst/id/wstrb/resp/corrupt/last`）。
- **库分层**：`src/CMakeLists.txt:193-202` 的 `cpptlm_stream_bundle_leaf` = STATIC / C++23 / `PUBLIC` 链 `cpptlm_core`，**不进** `cpptlm_core`（`ADR-X.26` D26-7）⇒ 壳若在 `cpptlm_core` 内构造叶类型 ⇒ **静态库环**。
- **旧件不同协议族**：`include/tlm_legacy/traffic_gen_tlm.hh` 走 ChStream + Cache Bundle；全仓引用实测 **48 个文件 / 237 处**（`grep -rn "TrafficGenTLM\|traffic_gen" --include="*.cc" --include="*.hh" --include="*.h" --include="*.py" --include="*.json" include/ src/ test/ configs/ examples/ scripts/ | wc -l`）⇒ 与新件不同族；旧件硬伤 `:412` `req.data.write(0)`、`:385` `is_write = (cur_addr_ % 8 == 0)`。

### 问题

用户 2026-12-31 拍板：流量发生器取**双层**形态（壳持身份 + 壳内叶产生流量）、**首刀即按目标形态（跨壳）设计**、Packet 承载面走**业务专属 extension**、**禁止其他 extension 承载交易事务**但**不得禁止业务 extension**、**跨模型判据只需事务层一致**。落到代码上要回答：**① 目标形态的壳↔壳、壳↔叶各怎么接**（现有两条绑定路径都接不上 Stream Bundle 叶）；**② 协议字段怎么跨壳**（载荷核心面无协议字段槽位）；**③ master 侧 5 槽的粒度**；**④ outstanding / `id` 边界**；**⑤ 两个壳各自在每拍做什么**。

---

## Decision

**D29-1 · 目标形态 = 跨壳双层（生成器壳 ⇄ Packet ⇄ 对端壳 ⇄ DUT 叶）**

```
生成器壳（initiator · 持 TxnBlock 身份/账本/上界/id 租约/复位）⇄ Packet ⇄ 对端壳（target · 持 DUT 叶）
   └── master 叶（master 侧 L2+L3 · 持 FSM + 激励序列 + PRNG · 无 backend）   └── DUT 叶（既有 slave 侧 L3 · 持 params.backend 模型档）
```

- **首刀交付形态 = 本目标形态**（不再以「同壳」为形态；同壳仅作 M1~M4 的**中间态验证手段**）。
- **跨壳 hop 的固有性质（须如实登记，不得回避）**：**有** cycle 结构（同步投递 + 0/1 拍交付延迟 + 稳定 tick 顺序 ⇒ 可复现）；**无** credit / 背压 / 容量 / 重试 / 非零 latency（`ADR-X.25` D25-6 + F-11）⇒ 生成器**看不到**对端 DUT 的背压 ⇒ 首刀**不得**宣称跨壳可测背压；生成器侧三档上界（`max_outstanding` / `num_requests` / `max_cycles`）是**唯一**闸；跨壳背压属 **M6**（前置 = 上述 backlog 立项）。
- **职责表**（逐项落责任方；⛔ 不得越界）：

| 事项 | 生成器壳 | master 叶 | 对端壳 | DUT 叶 |
|---|---|---|---|---|
| `TxnBlock` 身份分配 / 全局账本 | ✅ 唯一持有（`beginSelfTxn`） | ⛔ | ⛔ | ⛔ |
| Packet 边界校验（`type_id` 注册 / 方向 / 身份） | ✅ | ⛔ 不感知 Packet | ✅ | ⛔ |
| 生成模式 / 地址序列 / PRNG | ⛔ | ✅ 唯一持有 | ⛔ | ⛔ |
| 5 流时序（`valid`/`ready`/payload） | ⛔ 不逐槽对拷 | ✅ 请求侧产生 / 响应侧消费 | ⛔ 不逐槽对拷 | ✅ 请求侧消费 / 响应侧产生 |
| 壳级桥接（组包 / 解包 / 槽写入与回读） | ✅ | ⛔ | ✅ | ⛔ |
| 协议字段跨壳承载 | ⛔ 只做**通用**映射 | ⛔ | ⛔ 只做**通用**映射 | ⛔ |
| 模型实现档（behavioral / cpphdl） | ⛔ | ⛔ **无 backend** | ⛔ | ✅ 既有 `params.backend` |
| outstanding 上界 / 总请求数 / `id` 租约 | ✅ 唯一持有并强制 | ✅ 按许可发射 | ⛔ | ⛔ |
| 复位收口 | ✅ 账本 + 墓碑（角色 2） | ✅ 槽 + 状态 | ✅ 仅本地（角色 4） | ✅ 既有 `do_reset` |

**D29-2 · 两个壳的形态（生成器壳 = 1 canonical Initiator；对端壳 = 1 个 Target + 同 pair 反向回程；均落叶侧库）**

- **生成器壳**：**新的 `TlmUnit` 派生类**（initiator 形态）；外部 Packet 面 = **1 个 canonical `TlmUnitPacketPortInitiator`（标签 `req_out`；出向请求 + 入向响应）**；端口类**不新造** —— `send()`/`recvResp()` 已在 `include/core/tlm_unit_packet_port.hh:101,119`；**不复用** `TlmUnitPacketShell`（它是 target 形态 + `ShellOutstanding` 每通道单在途）；类型名不含 `poc` 子串（`ADR-X.22` D6）。
- **对端壳（MemMapped 族 target）**：外部面 = **仅 1 个 `TlmUnitPacketPortTarget`（标签 `req_in`）**；**响应经同一 PortPair 反向回程**（`req_in->send(rsp)` ⇒ 对端 `req_out->recvResp` 入向队列）。
  - ⛔ **不得**再声明 `rsp_out`（第二 Initiator 端口）：Step 6 强制 `src` 须 Initiator / `dst` 须 Target（`src/core/module_factory.cc:1487,1564`），`SimplePort` 只能绑 1 个 `PortPair` ⇒ 第二个出向端口恒未绑定 ⇒ 必抛。
  - **仓内跑通先例**：`test/test_tlm_unit_json_assembly.cc:2121-2155`（`ADR-X.25` V25-3：1 条 `connections[]` + `b->pktIn()->send(rsp)` ⇒ `a->pktOut()->hasResponse()`）；`TlmUnitPacketPortTarget::send` 存在（`include/core/tlm_unit_packet_port.hh:207-223`）。
  - **装配面只有 1 条 `connections[]`**：`gen.req_out → peer.req_in`；canonical pair 双边自动入环图（Request 桶 `src→dst` / Response 桶 `dst→src`，`ADR-X.25` D25-4）⇒ ⛔ **不需要** `registerLogicEdge`；`collectExternalPairs` 不再列「复用项」。
- **壳内链路换 typed-slot**、**族内编码换 MemMapped envelope**（D29-7）⇒ **不新写一套装配面**（Step 5/6/7a/7b/7c / `classify_endpoint` / 环检测全部复用）。
- **壳内叶 = 两种既有 slave 侧 L3**：`MemMappedRamLeaf`（窗口 base 0 / size 1024）与 `MemMappedRegBlockLeaf`（窗口 `0x1000'0000` + 6 项寄存器 + SE sideband）⇒ **壳通用、差异在叶**（与 doc19「壳载体通用 / 试点叶子 = `CacheTLM`」的先例同形）。
- **落点 = 叶侧库** `cpptlm_stream_bundle_leaf`（或同族新叶侧静态库），**不进 `cpptlm_core`** ⇒ 避免静态库环（`src/CMakeLists.txt:193-202`）⇒ **对 `ADR-X.22` D6「进 `cpptlm_core`」的 scoped 调整**（选项 H 否决理由 + 三处登记：本 ADR · `ADR-X.22` 的后续纯 SU append · 后续实施 change）。
- **注册**：`ModuleFactory::registerModule<ShellT>`（进 `module_instances` ⇒ `simulate_instantiate` / `on_assembled` 被调）；⛔ **不**放 `include/modules_cluster.hh`（该头被 `chstream_register.hh` 拉入 ⇒ 叶库链接义务扩散到 `cpptlm_emulator` 等所有目标）⇒ 注册函数置壳所在 `.cc`，导出幂等 `ensure_*_registered()`（`std::once_flag`），由 JSON 装配入口显式调用。
- **参数准入**：两个壳类型须登记进 `include/core/param_admission.hh`（否则无 `params` 时不调 `set_config`、未知键不被 `enforce_param_contract` 拒绝）⇒ 属**后续实施 change 白名单**。
- **「Bundle 不越壳」守卫**：复用 `docs/architecture/19-tlm-unit-leaf-shell-pilot-design.md` §3.4 的**两落点**（声明期 Step 4.5 后 + 连接期 Step 7c 兜底）⇒ 零新增机制。

**D29-3 · 壳↔叶链路 = typed-slot 三相协议（两侧壳共用同一机制）**

- 壳以 `std::unique_ptr` **C++ 直接组合**自托管叶（⛔ 不进 `internal_factory` / ⛔ 不用 JSON inline `modules` / ⛔ 不用 `addInstanceForTesting`）；构造期 `add_child(leaf.get())`（`include/core/sim_object.hh:195-208` 幂等 + 设 parent）⇒ `SimObject::reset(hierarchical=true)` 自动递归一次 ⇒ 壳 `do_reset` 内**不重复**手动 reset 同一子叶。⚠ `ADR-X.26` D26-5 的「⛔ 禁止挂进 `TlmUnit` `internal_factory`/`children_`」是**首刀纯 C++ 夹具上下文**（那批夹具不接 `TlmUnit`）⇒ **不适用于**本路线（`add_child` 只用于 `SimObject::reset` 递归，不进 `internal_factory`）。
- **适用范围（v0.5 收窄）**：本条的**信号槽三相信号契约**（「对端叶的对应槽」/「`peer->last_beat()`」/「两侧同拍同 `fire`」）**仅适用于同壳中间态**（M1~M4 验证手段：master 叶与 DUT 叶在同一壳内）。**目标形态（跨壳）下生成器壳内只有 master 叶、对端壳内只有 DUT 叶 ⇒ 「对端叶」不在一壳内** ⇒ 跨壳映射见 **D29-5「跨壳环境侧映射」**（每壳作为自家叶的环境侧）。
- **每拍三相（同壳中间态）**：① **master comb**：master 写请求侧 `valid`+`payload` 与响应侧 `ready` 到**对端叶的对应槽**；② **对端 `tick()`** 一次（内部 comb → 拍前快照 → 沿更新）；③ **回填 + master 沿更新**：从 `peer->last_beat()`（拍 k 不可变快照）取请求侧 `ready` 与响应侧 `valid`+`payload` 写回 master 槽，master 的 `last_beat.fire[5]` 与对端逐项一致，再推进 master FSM（**不**再改槽字段）。
- **零弹性保证（同壳中间态）**：`valid && !ready` 期间 master 请求的 `valid`+`payload` 逐字段稳定；恢复 `ready=1` 恰交付一次；两侧同拍同 `fire`；对端读优先 ⇒ master 同拍**不得**同时拉起 `rd_req` 与 `wr_addr`。⚠️ 跨壳下 master 侧请求 `ready` 恒 1（无背压）⇒ 不产生 `valid && !ready` 拍（见 D29-5）。
- **不触碰**：`ADR-X.26` D26-1 的 L1 守卫（不开口 `set_stream_adapter`）、`ADR-X.26` 选项 D（不进 `ChStreamAdapterFactory`）、`ADR-X.22` D6 的 leaf 准入、`core` 装配面。
- **环检测**：typed-slot 连接**不产生** `TlmUnitPacketPort*` 边 ⇒ 不进 `ADR-X.25` D25-4 的 Packet 环图；两壳间**只有 1 条** canonical pair（`gen.req_out → peer.req_in`，双边自动入图，见 D29-2）⇒ ⛔ 不登记 `registerLogicEdge`（仅当壳在自有 Packet 端口间做 C++ 转发时才必须登记）。
- **未裁**：「typed-slot 是否需要可 JSON 装配的命名流连接面」⇒ 未裁（承接载体见 D29-9 / doc22 §11 `U9`）。

**D29-4 · master 侧叶子粒度 = 新增 MemMapped 族专用 L2 + L3（非模板；master L3 无 backend）**

| 槽 | 从侧 L2（既有） | master L2（本 ADR） | master 叶（生产方） | 对端叶（消费方） |
|---|---|---|---|---|
| `rd_req` | `In` | **`Out`** | 写 `valid`+`payload` | 写 `ready` |
| `rd_beat` | `Out` | **`In`** | 写 `ready` | 写 `valid`+`payload` |
| `wr_addr` | `In` | **`Out`** | 写 `valid`+`payload` | 写 `ready` |
| `wr_beat` | `In` | **`Out`** | 写 `valid`+`payload` | 写 `ready` |
| `wr_resp` | `Out` | **`In`** | 写 `ready` | 写 `valid`+`payload` |

- **master L2 载体**：新增 `MemMappedMasterLeafBase` —— 自带 5 个 `FlowSlot` + `LastBeat` 快照 + `last_beat()`（与既有 `MemMappedSlaveLeafBase` 同构、方向相反）；**reset 钩子归属** = 壳 `do_reset` 只调一次 `leaf->reset(config)`；L2 覆写 `reset_leaf_state()` 清 5 槽 + `last_beat`；L3 覆写清 FSM（回 `Idle`）/ `last_beat` / PRNG 游标（master L3 **无 backend** ⇒ 无 `reset_backend` 钩子）。
- **master L3 不持 backend**：生成器侧只产 Bundle 流量与状态；「对端是 behavioral 还是 cpphdl 模型」是**对端叶的既有 `params.backend`** ⇒ 生成器与对端模型档**解耦** ⇒ **切档不改变请求序列**。
- **不抽公共 master/slave 基类、不抽公共 variadic 槽模板**（合 `ADR-X.26` D26-1 / D26-8(a)(c) 与 `ADR-X.27` D27-3）；重开条件 = 对称槽 / 快照字段漂移实证。
- `Dir` 仍以**通道描述符**为方向与单写者归属的唯一真源（`ADR-X.27` D27-1(b)）；⛔ 不按 CppHDL 端口束类名推方向；⛔ 不把 `flip_view` 当槽复用依据（它只有编译期元数据）。

**D29-5 · 壳级桥接契约（两壳每拍固定步骤表；壳是本地槽链路的唯一桥接驱动者）**

- **两壳主客方向相反**：生成器壳 = 主（出向请求 / 入向响应）；对端壳 = 客（入向请求 / 出向响应）。**壳是本地槽链路的唯一桥接驱动者**（逐槽 `valid`/`ready`/payload 的写入与回读只发生在壳内，叶不感知 Packet）。
- **跨壳环境侧映射（v0.5 · 目标形态；D29-3 三相只用于同壳中间态）**：目标形态下**每壳只持自家叶**（生成器壳 = master 叶 / 对端壳 = DUT 叶）⇒ 壳 = **自家叶的环境侧**，驱动该叶的全部环境字段并读回其 `last_beat()`：
  - **生成器壳（master 叶的环境侧）**：写请求侧（Out 槽 `rd_req`/`wr_addr`/`wr_beat`）的 `ready` 与响应侧（In 槽 `rd_beat`/`wr_resp`）的 `valid`+`payload`（来自壳内响应暂存 FIFO）；master 叶写请求侧 `valid`+`payload` 与响应侧 `ready`。
  - **对端壳（DUT 叶的环境侧）**：写请求侧（In 槽 `rd_req`/`wr_addr`/`wr_beat`）的 `valid`+`payload` 与响应侧（Out 槽 `rd_beat`/`wr_resp`）的 `ready`；DUT 叶写请求侧 `ready` 与响应侧 `valid`+`payload`。
  - **请求侧 `ready` 的判定者 = 生成器壳**：跨壳无背压（`ADR-X.25` D25-6）+ Packet 入向队列无界 + `send` 同步必成功 ⇒ 壳在相① 将 3 个请求侧 `ready` 置 1 ⇒ master 的 `valid` 当拍 `fire`（**无 stall**；零弹性条款只在同壳中间态有意义）。请求 `fire` 的**判定** = master 叶 `last_beat().fire`（**不是**「对端接受」语义 —— 跨壳无逐拍 ack 通道，响应 Packet 只在 DUT 完成后才返回）。
  - **FSM 的 `fire` 一律取自各自叶的 `last_beat().fire`**：同壳中间态 = `peer->last_beat()`（「两侧同拍同 `fire`」仅在此成立）；跨壳 = **自家叶**的 `last_beat()`（请求 fire = 壳已接受；响应 fire = 壳已交付）。
  - **时序**：请求 fire 的**同一壳拍**内 `beginSelfTxn` → 组包 → `req_out->send`（`beginSelfTxn` 先于 `send`）；跨壳 0/1 拍交付（同步入队、无 `DELIVERY` 事件）⇒ 响应 Packet 只在**后续**的 `drainResponse()` 被取走 ⇒ `handle→id` 映射必先于响应可处理而存在；同拍内仍按「先建映射后解映射」（D29-6）。
- **生成器壳每拍固定步骤（按序；全部读写对象均在**本壳内**可解析）**：

| # | 步骤 |
|---|---|
| 1 | 从 `req_out->drainResponse()` 取入向响应（空 ⇒ 跳过）→ `decode_external_response`（类型/方向/`TxnBlock` 全量校验）→ 按 `handle` **四分支**判定（D29-6）→ 合法响应写壳内响应暂存 FIFO（`Late` 直接排空释放；命中墓碑/Unknown ⇒ fail-loud） |
| 2 | 相①（壳 = master 叶的环境侧）：响应侧 In 槽 `valid`+`payload` ← 暂存 FIFO（有则拉高）；请求侧 Out 槽 3 个 `ready` ← 1（跨壳无背压） |
| 3 | 相②：`master_leaf->tick()` 一次（内部 comb → 拍前快照 → 沿更新） |
| 4 | 相③：读 `master_leaf->last_beat()` —— 请求槽 `fire`（`issued` 回执）⇒ `beginSelfTxn`（身份与 `id` 绑定）→ 组包（`encode_external_request` + `MemMappedReqExt`）→ `req_out->send(pkt)`；响应槽 `fire`（`completed` 回执）⇒ `completeRootTxn` + 释放 `id` |
| 5 | 更新壳内状态（响应暂存 FIFO / `id` 租约表 / 计数与许可） |

- **对端壳每拍固定步骤（按序；壳 = DUT 叶的环境侧）**：

| # | 步骤 |
|---|---|
| 1 | 请求 FIFO：`req_in->drainRequest()` + **单服务槽**准入闸（仅 1 笔在服务；其余留队） |
| 2 | `guardIncomingRequest`（角色 4 入口守卫：`Late` ⇒ 排空释放；`Unknown` ⇒ fail-loud；只读、不 `upsert`） |
| 3 | `decode_external_request`（`InLedger` 正常；`upsert` 在此发生） |
| 4 | 解码结果 → 写 DUT 叶槽（相①**全量重写** 5 组 `valid`/`ready` —— L2/L3 **不清**环境侧 `valid` ⇒ 否则残留 `wr_addr.valid` ⇒ 二次发射同一写请求） |
| 5 | `dut_leaf->tick()`（内部 comb → 拍前快照 → 沿更新） |
| 6 | 读 `dut_leaf->last_beat()` 结算（`wr_resp.fire` / `rd_beat` 末拍） |
| 7 | 组响应（`MemMappedRespExt` + `encode_external_response`；`last` **显式置 1**）→ `req_in->send(rsp)`（同 PortPair 反向回程） |

- **`permit` 交付**：并入生成器壳相①（步骤 2）—— 壳在 master 叶 `Idle` 期间写 `permit`（含租约 `id`）；`max_cycles` 计时起点 = 首个 `permit` 下发拍。
- **首刀并发口径（收窄）**：master FSM 串行（D29-6）⇒ 端到端在途恒 1；对端壳**单服务槽**准入闸与串行 FSM 互补 ⇒ **共同保证 ≤1** —— `max_outstanding` 域收窄为 `[1,1]`（16 槽 `id` 池结构保留但首刀只激活 1 槽）；S5（多笔并行在途）= 非目标。

**D29-6 · outstanding / `id` 租约 / 三分语义 / 参数面 / 复位角色分工**

- **三档上界**：`max_outstanding`（首刀域 **`[1,1]`**；因协议 `id` 仅 4 bit ⇒ 结构上限 16，16 槽池保留但只激活 1）· `num_requests`（≥ 0）· `max_cycles`（≥ 1；同壳中间态 = 对端永不 `ready` 的兜底；跨壳下等价症状 = 响应永不 `fire`）。
- **`id` 租约池（发起壳侧唯一）**：16 槽 `id` 池 + `id → handle` / `handle → id` 两张表；**分配者是生成器壳**（许可下发时分配，随许可交给 master 叶填入请求的协议 `id` 字段）；请求 `fire` ⇒ 绑定 `beginSelfTxn` 的 `handle`；终结响应 `fire` ⇒ 释放 `id` + `completeRootTxn`。
  - ⛔ **禁止** `id = handle & 0xF`（`handle` 全进程递增 ⇒ 低位截断会撞号）。
  - ✅ **`id` 跨壳保真**：协议 `id` 属**链路层局部量**（`ADR-X.20` D2:79 口径）⇒ 由业务 extension 承载、**壳对协议 `id` 透明** ⇒ **对端壳不维护 `id` 映射表**（两侧壳各只管 `handle`）。
- **三分语义**：配置越界 ⇒ **fail-loud**（`ParamValidationError`，⛔ 不钳制）· 运行期饱和 ⇒ **节流**（不再发起新请求，⛔ 不抛错）· 不变量破坏（**强制下发已租出未释放的 `id`**）⇒ **fail-loud**。
- **`num_requests` 触达 = 优雅 drain**（停止新发、排空在途）；**`max_cycles` 触达 = 超时动作**（计时起点 = **首个许可下发拍**；触达 ⇒ fail-loud 抛 `TlmUnitBoundaryError`，**抛前**完成清理：停许可 → 清理本壳在途根 handle + 排空端口队列 ⇒ ⛔ 不得静默结束）。
- **参数面**（族级白名单，落壳 / L3，⛔ 不进 L2）：`max_outstanding`（域 `[1,1]`，默认 1）/ `num_requests` / `max_cycles` / `inject_illegal`（默认 `false`）/ 生成侧地址·模式·种子键 / 对端叶的 `backend`（既有）；机制 = `ADR-X.17` D-1/D-2/D-3 + `param_admission`。
  - **壳按 keys 归属拆包转发**（成员叶**永不**直接收壳的全量 `params`）：`dut_leaf->set_config({{\"backend\", kind}})` / `master_leaf->set_config(master_params)`；叶的 `window_*` 是**禁用键**（写了抛 `ParamValidationError`）⇒ 壳不得透传。
  - **生成侧默认地址须按 DUT 型号**：RAM = `[0,1024)` 4B 对齐；RegBlock = 只用 RW 偏移 `0x00/0x0C/0x10`（避开 RO `0x04`、W1C `0x08`、8-bit `0x14`）⇒ 否则默认配置全部越窗 ⇒ `Resp::SlaveErr`。
- **复位角色分工（按 `ADR-X.25` D25-3 四角色）**：
  - **生成器壳 = 角色 2**（自发事务发起单元 / 根所有者）：**固定顺序** = ① 停止新发射许可 → ② `cleanupRootLocalTxns()`（**必须先于** `TlmUnit::do_reset` —— 后者末尾 `clearLocalTxns()` 会清空墓碑 ⇒ 复位后迟到响应无法用 `isLocalCompleted` 拦 ⇒ 与「Late 排空不抛」冲突）→ ③ 清壳 `id` 表 / 队列 / 许可 → ④ `TlmUnit::do_reset(config)`。
  - **对端壳 = 角色 4**（下游终端应答方）：⛔ **禁** `cleanupRootLocalTxns()` / `cleanupRootSubtree()` / `completeRootTxn()`（会删掉上游拥有的全局 tracker 条目）；只清本地服务槽 / 请求 FIFO / 本地表。
- **响应判定 `handle` 四分支**（`classify_handle` 三值 `InLedger` / `Late` / `Unknown`，`include/core/tlm_unit_codec.hh:48-53` + `isLocalCompleted(h)` 本地墓碑预检）：① `Late` / 过期 ⇒ 排空释放，**全程不动 `id` 租约池**（防 ABA：旧 `id` 可能已租给新事务）；② `isLocalCompleted(h)` ⇒ **fail-loud** 重复响应；③ `InLedger` 且 active ⇒ 核 `ext.id` 与 `handle→id` 映射一致才 `completeRootTxn(h)`（不一致 ⇒ fail-loud）；④ `Unknown`（`handle >= next_issued()` 且不在账本）⇒ **fail-loud**（孤儿响应；`decode_external_response` 已判）。
- ⚠️ `beginSelfTxn` 内部已 `beginLocalTxn`（`include/core/tlm_unit.hh:178-183`）⇒ ⛔ 不得再手工登记；其 `saved_cmd` 恒为 `CMD_INVALID` ⇒ `cmd` 取自壳 side table / 对端壳 `beginLocalTxn(block, pkt->cmd, ...)`。

**D29-7 · 承载分层契约：交易事务只由 `TxnBlock` 承载；业务内容由业务专属 extension 承载**

- **两条边界（缺一不可）**：
  1. ⛔ **禁止任何其他 extension 承载交易事务**（身份 / 元数据：`handle` / `parent` / `sibling_*` / `completion` / `type_id` / `len` / `flags`）⇒ 唯一载体 = `TxnBlock`（`ADR-X.20` D2 + R8 / V-14 的机械判据对象；`docs/architecture/15-tlm-unit-architecture.md` §5.1/§5.2 已于 2026-12-31 澄清适用范围；`ADR-X.20` 2026-12-31 SU 同此）。
  2. ✅ **允许业务专属 extension 承载业务内容**（协议字段全集）⇒ 由业务族自有的 `tlm_extension` 派生类型承载（MemMapped 族：`MemMappedReqExt` / `MemMappedRespExt`，文件名由 change design 锁定）⇒ 随 `tlm_generic_payload` 深拷贝跨边界（`deep_copy_from` 克隆全部 extension；`clone_for_split` 亦深拷贝）⇒ **协议字段跨壳保真**。
- **三层承载分工（Packet 层业务无关）**：

| 层 | 承载 | 定义者 | 业务相关 |
|---|---|---|---|
| Packet 核心面 | 方向 `Packet::type` · 读写 `Packet::cmd` · 事务字节数 `TxnBlock.len` · 粗粒度状态 `response_status`（5 值，本议题只用 OK / 通用错误二值）· 身份 `TxnBlock`（extension） | core | ❌ |
| 业务层 | 协议字段全集（MemMapped：`opcode` / `size` / `beat_len` / `burst` / `id` / `wstrb` / `resp` / `corrupt` / `last`） | 业务族 | ✅ |
| Bundle 层 | 壳内扁平字段 | 族 | ✅ |

- **字段归属（v0.5 修正，逐项写死）**：
  - `addr` 只走 `payload->get_address()`（**删** business extension 内 `addr` 字段 ⇒ 去双真源）。
  - **`data` 回 `payload->data`**（保 `TxnBlock.len` = payload 有效字节数语义，`include/core/txn_block.hh:56`；⛔ **不得**放进业务 extension）。
  - 协议拍数字段改名 **`beat_len`**（与 `TxnBlock.len` 同名异义：`beat_len` = 拍数−1）。
  - `wstrb` 留 ReqExt；**`last` 补进 RespExt**，对端壳重建 `wr_beat` 时**显式置 1**（默认构造 `ch_bool` = false ⇒ 写 100% 卡死）。
  - `response_status` 二值映射写死：`Resp ∈ {Okay, ExOkay} && !corrupt ⇒ TLM_OK_RESPONSE`，其余 ⇒ `TLM_GENERIC_ERROR_RESPONSE`（本仓 stub `TLM_OK_RESPONSE = 0`，`include/tlm_legacy/tlm_stub.hh:51-57`；⛔ 不用「>0 为 OK」判据）⇒ `U4` 随之闭合。
- **读写语义的业务无关映射**：`opcode = Get ⇒ cmd = CMD_READ`；`opcode ∈ {PutFull, PutPartial} ⇒ cmd = CMD_WRITE` ⇒ **无损**（`PutFull` vs `PutPartial` 由业务 extension 的 `opcode` + `wstrb` 保真）。
- **业务 extension 实现纪律**：落 `include/ext/`；头只 include `tlm_legacy/tlm_stub.hh` + `<cstdint>`；手写 `clone()` / `copy_from()` 且用 `override`（⛔ 无宏；样板 `include/ext/mem_exts.hh:8-143`）；`set_extension` **返回旧指针** ⇒ **必须**按 `include/ext/txn_block_ext.hh:45-50` 体例回收旧指针（⛔ 泄漏）；两端壳**构造期注册同一 `type_id`**（`payload_type_registry::register_type`，⛔ 不硬编码数值 id）；解码后须查 extension 非空（为空 ⇒ fail-loud）；⛔ 业务 extension **不得**含 `handle` / `parent` / `sibling_*` / `completion` / `type_id` / `len` / `flags` 等交易事务字段。
- **防复发（可机判）**：新增机械闸 —— 目标文件 `include/core/packet.hh` + `include/core/tlm_unit_codec.hh`（实测 0 命中）**不得出现协议标识符**；闭合正则 = **剥 `//` 与块注释后**匹配、`\b` 词边界、完整词表（`MemMapped|opcode|wstrb|burst|corrupt|RdReq|RdBeat`）；双向载体（含禁词的合成 fixture 判红 + 仓内现状判绿）；落 `scripts/test/` + ctest 注册（写入后续实施白名单）⇒ 任何「Packet 层新增协议语义」的提案必须先证明「不能由业务 extension 表达」。

**D29-8 · 目标形态的里程碑计划（首刀 = 目标形态；M1~M5 纵切，M6 不在首刀）**

| 里程碑 | 内容 | 可机判验收点 | 依赖 |
|---|---|---|---|
| **M1** | typed-slot 壳↔叶链路（三相协议）+ 相位级写者表 | 同拍同 `fire`；`valid && !ready` 稳定 ≥2 拍；复位后槽/状态无残留（一次 `leaf->reset(config)`） | — |
| **M2** | master 侧叶（L2 + L3 + FSM + `id` 租约 + 激励序列 PRNG 单源） | `id` 池耗尽 ⇒ 节流不发射；**强制下发已租出未释放的 `id` ⇒ fail-loud**；激励序列单源 | M1 |
| **M3** | 业务 extension 承载（`MemMappedReqExt` / `MemMappedRespExt`）+ 分层映射（通用面）+ Packet 层业务无关机械闸 | 协议字段**逐字段**跨壳 round-trip；`cmd` 还原；业务 extension 无交易事务字段；机械闸对协议标识符必红 | — |
| **M4** | MemMapped 族 target 壳（Ram / RegBlock 两叶）+ 身份往返 + 「Bundle 不越壳」守卫 | 壳化前后 DUT 事务语义一致；守卫两落点负例 | M1 · M3 |
| **M5** | 两壳 Packet 接线（`connections[]` + 环检测）+ **事务层**结果判据 | 跨壳事务闭环（生成器 → DUT → 响应回生成器）；`handle` 往返一致；**⛔ 不逐拍比对** | M2·M3·M4 |
| **M6** | Packet 平面 credit / 跨壳背压 | — | ⛔ 前置 = `cpptlm-tlm-unit-nonzero-latency-backpressure-research` 立项 |

**D29-9 · 范围外与未裁项登记**

- **不承诺**弃用 / 迁移 / 替代 `include/tlm_legacy/traffic_gen_tlm.hh`（48 文件 / 237 处引用，且属不同协议族）；**不承诺**提升 CEP 证据档位（新件协议族为 MemMapped，**不能**喂进 CEP 的 Cache/CohIf 引擎）。
- 未裁项与承接载体见 `docs/architecture/22-tlm-unit-traffic-generator-design.md` §11。

---

## 选项对比表

| 方案 | 结论 | 理由 |
|---|---|---|
| **A. 目标形态 = 跨壳双层（生成器壳 ⇄ Packet ⇄ 对端壳 ⇄ DUT 叶）** | ✅ **采用** | 与用户拍板一致；流量**出壳** ⇒ 可被 DUT 消费 / 可被外部观察器观测 / 可作 drop-in 成员；Packet 跳允许 N outstanding（`ADR-X.20` D2:79） |
| B. 目标形态 = 同壳（生成器 + DUT 同壳） | ❌ 否决 | 流量**不出壳** ⇒ 外部不可观测、不可作 drop-in 成员 ⇒ 只作 M1~M4 的中间态验证手段 |
| C. 承载 = **业务专属 extension**（`MemMappedReqExt`/`MemMappedRespExt`） | ✅ **采用** | 协议字段跨壳**保真**且**自动深拷贝**；⛔ 不占 data 区 ⇒ `TxnBlock.len` 语义不变；类型化 ⇒ 自描述（契合「`type_id` 不辨布局」）；业务无关的 Packet 层得以保持 |
| D. 承载 = data 区 memcpy envelope（族内 POD + 族自定义 `L` 上界） | ⏸ 备选（若业务 extension 不可行） | 零 core 改动但需族内布局约定 + `L` 上界 + 布局与 `type_id` 脱节；v0.4 让位于 C |
| E. 承载 = 扩 `PacketPayload` / 第二 extension | ❌ 否决（本期） | 改 core + 触碰 doc15 §5.1/§5.2（已澄清的允许集已含业务 extension ⇒ 无需再动 core） |
| F. 壳形态 = 复用 `TlmUnitPacketShell` 作对端壳 | ❌ 否决 | 它是 Cache 族（`fill_cache_req_bundle` 写死 Cache 语义）⇒ 须新写 MemMapped 族 target 壳（**外部面 / 装配面 / 守卫 / 身份往返全部复用其做法**） |
| G. 壳形态 = 复用 `TlmUnitPacketShell` 作生成器壳 | ❌ 否决 | target 形态 + 单 outstanding 语义与生成器（反向 + 多在途）相反 |
| H. 壳落 `cpptlm_core` | ❌ 否决 | 静态库环（叶库 `PUBLIC` 链 core） |
| I. Bundle 平面连接 = 改 L1 守卫走既有 ChStream 端口平面 | ❌ 否决 | 触碰 `ADR-X.26` D26-1 冻结 + `V22-18`；且**既有 ChStream 链路无真背压**（`recvReq` 恒返 true、`recvResp` 无界入队）⇒ 到不了引脚级背压 |
| J. Bundle 平面连接 = 命名流适配器进 `ChStreamAdapterFactory` | ⏸ **本期不采用（推迟，非否定后续评估）** | Step 7a 会加 4 个假 mirror 端口；触及 core 装配面与 `tlm-unit-assembly-surface` spec ⇒ 登记 `U9` |
| K. master 叶 = 抽公共 master/slave 基类 / variadic 槽模板 | ❌ 否决 | 合 `ADR-X.27` D27-3「本期不抽公共模板」 |
| L. 旧件 = 弃用 / 迁移 | ⏸ **非目标（本文不裁）** | 协议族不同 + 48 文件 / 237 处；去留另立独立决策 |

---

## 后果 / 代价

- **正面**：流量**跨壳** ⇒ 可被 DUT 消费 / 可被外部观察器观测 / 生成器可作 drop-in 成员；协议字段跨壳**保真**且**自动深拷贝**；Packet 层保持**业务无关**（分层契约 + 机械闸 ⇒ 防复发）；CppHDL 参与 = 复用对端叶既有 `params.backend="cpphdl"` ⇒ **零新 CppHDL 桥**；`id` 跨壳保真 ⇒ 对端壳不维护 `id` 映射表；两壳相接**只需 1 条 `connections[]`**。
- **负面**：首刀要吃下 **5 套新机制**（typed-slot 链路 · master 叶 · 业务 extension · MemMapped target 壳 · 两壳接线）⇒ 以 M1~M5 里程碑切分爆炸半径；**每族一套壳**（MemMapped 族一对）；**无 JSON 可装配的流拓扑**（typed-slot 是编译期直连）；壳↔叶不进 Packet 环图；`tlm_extension` **无宏** ⇒ 业务 extension 需手写 `clone`/`copy_from`；`set_extension` 返回旧指针 ⇒ 须回收旧指针（否则泄漏）；**跨壳无 credit / 背压** ⇒ 首刀不得宣称跨壳可测背压；首刀 `max_outstanding` 收窄 `[1,1]`（串行）。
- **风险与边界**：跨壳 hop 的 0/1 拍交付延迟 ⇒ behavioral 与 cpphdl 对端的**完成拍号不同**（⇒ 判据必须事务层，见 `ADR-X.30` D30-4）；Packet 入向队列**无界** ⇒ 生成器三档上界是唯一闸；`id` 4 bit ⇒ 在途 ≤ 16；业务 extension 与 `type_id` 注册表须一致（⛔ 不硬编码 id）；doc15 §5.1/§5.2 已澄清（**双审 + 修订记录**，见该文件）；复位角色分工错误（对端壳误调 `cleanupRootLocalTxns`）会删掉上游账本 ⇒ 按角色写死。

---

## Verification（可勾选验收判据，前瞻）

> 本节是**决策前瞻判据**（可机判），非实测记录；feature 级 AC 落 improvement 草稿。

- [ ] **V29-1（目标形态可机判）**（对应 D29-1）：Decision 明示目标形态 = 跨壳双层（含 ASCII 拓扑图 + 职责表逐项落责任方）；明示首刀交付形态 = 目标形态、同壳仅作中间态验证手段；明示跨壳 hop 的固有性质（**有** cycle 结构 / **无** credit·背压·容量·重试·非零 latency）与其判据后果。
- [ ] **V29-2（两个壳的形态与落点）**（对应 D29-2）：Decision 明示生成器壳 = 新建 initiator 形态（1 canonical Initiator `req_out`）、对端壳 = 新建 MemMapped 族 target 形态（**仅 1 个 Target `req_in`** + 响应经同一 PortPair 反向回程 `req_in->send(rsp)` + 仅 1 条 `connections[]` + canonical pair 自动入环图，无 `rsp_out`）；明示壳落**叶侧库**（对 `ADR-X.22` D6 的 scoped 调整）+ `registerModule` + 叶库内自注册 + 准入表入实施白名单 + 「Bundle 不越壳」守卫复用 doc19 §3.4 两落点。
- [ ] **V29-3（typed-slot 链路与壳级桥接）**（对应 D29-3 / D29-5）：Decision 明示 C++ 成员组合路线（三条替代路径逐条写明为何堵死）+ 三相顺序（**显式 scope 到同壳中间态**：信号槽三相 / `peer->last_beat()` / 两侧同拍同 `fire`）+ `add_child` 一次且壳不重复 reset 子叶 + 零弹性保证（同壳）+ 不触碰 L1 守卫 / `ChStreamAdapterFactory` / core 装配面 + **D26-5 禁令属首刀夹具上下文**；**另有 D29-5 壳级桥接**：跨壳环境侧映射（每壳 = 自家叶的环境侧；请求侧 `ready` 判定者 = 生成器壳且恒 1；FSM `fire` 取自自家叶 `last_beat()`）+ 两壳每拍固定步骤表（生成器壳 5 步 / 对端壳 7 步，含 `beginSelfTxn` 先于 `send`、相①全量重写 5 组 `valid`/`ready`、单服务槽准入闸）+「壳是本地槽链路的唯一桥接驱动者 / 两壳主客方向相反」；步骤表每步读写对象均在**本壳内**可解析（无跨壳叶指针、无「对端 tick」动作）；相位级写者表落 `docs/architecture/22-tlm-unit-traffic-generator-design.md` §3。
- [ ] **V29-4（master 叶粒度与方向真源）**（对应 D29-4）：Decision 给出 master L2 的 5 槽方向表与逐槽写者 + **master L2 载体**（`MemMappedMasterLeafBase` 自带 5 个 `FlowSlot` + `LastBeat` + `last_beat()`）与 reset 钩子归属（L2 清 5 槽/`last_beat`，L3 清 FSM/PRNG 游标）；明示 master L3 **无 backend**（模型档属对端叶 ⇒ 切档不改请求序列）；明示 `Dir` 以通道描述符为唯一真源、⛔ 不按 CppHDL 端口类名推方向、⛔ `flip_view` 无槽存储；零触碰 `ADR-X.26` D26-1 / D26-8(a)(c) 冻结面。
- [ ] **V29-5（承载分层契约可机判）**（对应 D29-7）：Decision 含**两条边界**（⛔ 其他 extension 承载交易事务被禁；✅ 业务专属 extension 承载业务内容被允许）+ 三层承载分工表 + 读写语义业务无关映射 + **v0.5 字段归属**（`addr` 只走 `payload->get_address()`；`data` 回 `payload->data`；协议拍数改名 `beat_len`；`wstrb` 留 ReqExt；`last` 补进 RespExt 且对端壳重建 `wr_beat` 显式置 1；`response_status` 二值映射写死，⛔ 不用「>0 为 OK」）+ 业务 extension 实现纪律（落 `include/ext/`、只 include `tlm_stub.hh` + `<cstdint>`、手写 `clone`/`copy_from` 用 `override`、旧指针回收、两端壳注册同一 `type_id`、解码后查 extension 非空、⛔ 不得含交易事务字段）+ **Packet 层业务无关机械闸**（剥注释 + `\b` + 闭合完整词表，对合成 fixture 判红 / 对仓内现状判绿）与 `type_id` 注册要求。
- [ ] **V29-6（identity / `id` / 三分 / 参数面 / 复位）**（对应 D29-6）：Decision 给出 `id` 租约池（16 槽 + 两张表 + 分配者是生成器壳 + 释放时机）与 ⛔ 删除 `id = handle & 0xF`；明示 `id` **跨壳保真**；给出配置期 fail-loud / 运行期节流 / 不变量 fail-loud 三分（不变量措辞 = **强制下发已租出未释放的 `id`**）；给出 `num_requests` 优雅 drain 与 `max_cycles` 超时动作（起点 = 首个许可下发拍、fail-loud 抛 `TlmUnitBoundaryError` 且抛前完成清理）；给出参数面键集 + **拆分转发**（`window_*` 禁用键）+ 生成侧默认地址按 DUT 型号；给出**复位角色分工**（生成器壳 = 角色 2 且 `cleanupRootLocalTxns` 先于 `TlmUnit::do_reset`；对端壳 = 角色 4 ⛔ 禁三个收口 API，只清本地）+ **`handle` 四分支**（`classify_handle` 三值 + `isLocalCompleted` 预检：Late 排空且不动 `id` 池 / `isLocalCompleted` fail-loud / InLedger 核 `ext.id` 后 `completeRootTxn` / **Unknown ⇒ fail-loud**）+ `saved_cmd` 恒 `CMD_INVALID` 提示；给出首刀 `max_outstanding` 域 `[1,1]`（16 槽池保留但只激活 1）。
- [ ] **V29-7（里程碑计划）**（对应 D29-8）：Decision 含 M1~M6 表（内容 / 可机判验收点 / 依赖）；明示 M5 的判据为**事务层**（⛔ 不逐拍比对）；M2 验收点措辞 = 「强制下发已租出未释放的 `id` ⇒ fail-loud」；明示 M6 ⛔ 前置 = `cpptlm-tlm-unit-nonzero-latency-backpressure-research` 立项 ⇒ **不在首刀**。
- [ ] **V29-8（文档形态与闸）**：本文标题集合为 {`## Status`,`## Metadata`,`## Context（背景与问题）`,`## Decision`,`## 选项对比表`,`## 后果 / 代价`,`## Verification（可勾选验收判据，前瞻）`,`## Status Update`,`## 修订记录`}；全文行数 ≤ 250；场景矩阵**只**在 `docs/architecture/22-tlm-unit-traffic-generator-design.md`；`Status` 行状态词位于行尾且命中 `docs/adr/README.md` §7.2 封闭词表；`docs/architecture/15-tlm-unit-architecture.md` §5.1/§5.2 的承载范围澄清已含 `## 修订记录`（字段齐：Tier / base commit / 依据 / 旧→新 / 审查报告 / 语义比较基线声明）；`gen_adr_index.py --write` + `docs_adr_index_check.sh` + `docs_index_consistency_check.sh` + `docs_sync_check.sh --strict` + `agents_md_lint.py --all --strict` + `adr_pointer_resolution_check.py` + `docs_adr_revision_check.sh` 全绿；新增 diff 行不含未完成标记与临时调试残留；无新增 `.disabled` 文件。

---

## Status Update

- **2026-12-31 · v0.5 收口（起草中 → Proposed）**：第 2 批 oracle BLOCK（B1~B6 + M1~M7 + L1~L5）→ v0.5 逐条闭合；critic 第 2 批第 1 轮 REJECT（1 BLOCKER：跨壳目标形态下 typed-slot 三相 / 请求路径无定义）→ 闭合（D29-3 scope 到同壳中间态 + D29-5 跨壳环境侧映射 + 生成器壳 5 步表 + `handle` 四分支 + Metadata 审稿轮次收敛）→ 复审 **APPROVE**（0 BLOCKER / 0 SHOULD_FIX；2 NITS 已闭合）。决策已作出、待实施 / 待立项；关联 change 仍 `backlog: cpptlm-tlm-unit-traffic-generator`；审稿明细见 `.rddf/reviews/ADR-X.29.md`。

## 修订记录

- **2026-12-31 · 起草期修订（v0.4 → v0.5）**：新增 D29-5 壳级桥接契约（两壳每拍步骤表 + 跨壳环境侧映射），原 D29-5~D29-8 顺延为 D29-6~D29-9；D29-2 对端壳外部面改为仅 1 个 Target（`req_in`）+ 同 pair 反向回程；D29-6 补复位角色分工 + `handle` 四分支 + 首刀 `max_outstanding` 域 `[1,1]`；D29-7 字段集修正（`beat_len` / `addr` 走 `get_address` / `data` 回 `payload->data` / `last` 显式置 1 / `response_status` 二值）；范围外允许 `ADR-X.20` 纯 SU append；Metadata 删「审稿轮次」流水行。
