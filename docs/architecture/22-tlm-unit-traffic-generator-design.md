# 22 — TlmUnit 流量发生器设计契约（目标形态 + 业务 extension 承载 + 场景矩阵）

> **状态**: 🟡 起草中（2026-12-31 v0.5；对应 `ADR-X.29` 形态决策 + `ADR-X.30` CppHDL 域边界决策）
> **真源优先级**: 决策与取舍以 `docs/adr/ADR-X.29-tlm-unit-traffic-generator-form.md`（形态）与 `docs/adr/ADR-X.30-traffic-generator-cpphdl-domain-boundary.md`（CppHDL 域边界）为准；本文展开接口 / 字段 / 相位 / 承载 / 场景契约。
> **关联 change**: 尚未立项（占位 `backlog: cpptlm-tlm-unit-traffic-generator`；立项后回填）
> **Parent**: `docs/architecture/15-tlm-unit-architecture.md`（§5.1/§5.2 承载范围 2026-12-31 澄清）· `docs/architecture/21-stream-bundle-leaf-design.md`
> **关联**: `ADR-X.18`（转发与方向 · D3 出向请求 codec 路径）· `ADR-X.20`（事务内核 · D2 唯一线上投影 / D2:79 外部跳 N outstanding / D5 R2 时间层确定性 / 本地 id 口径）· `ADR-X.21`（Packet 面契约 · D4 同步投递）· `ADR-X.22`（装配面契约）· `ADR-X.25`（TlmUnit 通用基础设施 · D25-3 复位与四角色 / D25-4 环检测 / D25-6 v1 零延迟边界）· `ADR-X.26`（Stream Bundle 叶子层 · D26-3/D26-6）· `ADR-X.27`（业务接口 Bundle + CppHDL 桥）· `ADR-X.28`（RegBlock spec 单一真源）
> **用户裁决（2026-12-31）**: ① 目标形态 = 跨壳双层，首刀即按目标形态设计 ② 协议字段由**业务专属 `tlm_extension`** 承载；**⛔ 其他 extension 不得承载交易事务**，**✅ 不得禁止业务 extension 承载业务内容** ③ Packet 层保持 TlmUnit 通信建模、不受业务影响 ④ **behavioral 与 cpphdl 模型之间不需要 cycle 对齐，只需在 packet 事务层一致**

## 1. 术语与边界

| 术语 | 含义 | 平面 |
|---|---|---|
| **生成器壳** | 新建 **initiator 形态** `TlmUnit` 派生类：外部面 = 1 个 canonical `TlmUnitPacketPortInitiator`（标签 `req_out`；出向请求 + 入向响应）；持 `TxnBlock` 身份 / 账本 / 上界 / `id` 租约 / 复位收口 | Packet |
| **对端壳** | 新建 **MemMapped 族 target 形态** `TlmUnit` 派生类：外部面 = **仅 1 个 `TlmUnitPacketPortTarget`**（标签 `req_in`；响应经同一 PortPair 反向回程 `req_in->send(rsp)`）；**不设** `rsp_out` | Packet |
| **master 叶** | 新增 MemMapped 族 **master 侧 L2**（`MemMappedMasterLeafBase`）+ L3（生成 FSM + 激励序列）；**无 backend** | Bundle |
| **DUT 叶** | 既有 MemMapped 族 **slave 侧 L3**（`MemMappedRamLeaf` / `MemMappedRegBlockLeaf`）；持 `params.backend` 模型档 | Bundle |
| **typed-slot 链路** | 壳 ↔ 自托管叶 的逐槽连接（三相协议，`ADR-X.29` D29-3）；**两侧壳共用同一机制** | Bundle 内部 |
| **壳级桥接** | 两壳各自的每拍固定步骤（`ADR-X.29` D29-5）；**壳是本地槽链路的唯一桥接驱动者**，两壳主客方向相反 | Packet ↔ Bundle |
| **业务 extension** | 业务族自有的 `tlm_extension` 派生类型（MemMapped 族：`MemMappedReqExt` / `MemMappedRespExt`），承载协议字段跨壳 | Packet 载荷 |

**边界规则**：`Bundle` 不越壳（`ADR-X.21` D3b）；叶子不感知 `Packet` / `TxnBlock` / `TransactionTracker`（`ADR-X.26` D26-3 / D26-6）；`Dir` 是方向与单写者归属的唯一真源（`ADR-X.27` D27-1(b)）；**交易事务只由 `TxnBlock` 承载**（`doc15` §5.1/§5.2，2026-12-31 澄清）。

## 2. 职责边界（承接 `ADR-X.29` D29-1）

| 事项 | 生成器壳 | master 叶 | 对端壳 | DUT 叶 |
|---|---|---|---|---|
| `TxnBlock` 身份分配 / 全局账本 | ✅ 唯一持有（`beginSelfTxn`） | ⛔ | ⛔ | ⛔ |
| Packet 边界校验（`type_id` 注册 / 方向 / 身份） | ✅ | ⛔ 不感知 Packet | ✅ | ⛔ |
| 生成模式 / 地址序列 / PRNG | ⛔ | ✅ 唯一持有 | ⛔ | ⛔ |
| 5 流时序 | ⛔ 不逐槽对拷 | ✅ 请求侧产生 / 响应侧消费 | ⛔ 不逐槽对拷 | ✅ 请求侧消费 / 响应侧产生 |
| 壳级桥接（组包 / 解包 / 槽写入与回读） | ✅ | ⛔ | ✅ | ⛔ |
| 协议字段跨壳承载 | ⛔ 只做**通用**映射 | ⛔ | ⛔ 只做**通用**映射 | ⛔ |
| 模型实现档 | ⛔ | ⛔ **无 backend** | ⛔ | ✅ 既有 `params.backend` |
| outstanding 上界 / 总请求数 / `id` 租约 | ✅ 唯一持有并强制 | ✅ 按许可发射 | ⛔ | ⛔ |
| 复位收口 | ✅ 账本 + 墓碑（角色 2） | ✅ 槽 + 状态 | ✅ **仅本地**（角色 4） | ✅ 既有 `do_reset` |

> ⛔ **双写禁令**：同一职责不得被壳与叶同时持有；激励序列**只在 master 叶**（⇒ `ADR-X.30` D30-4「同一条事务序列」前提）。

## 3. typed-slot 链路与壳级桥接（承接 `ADR-X.29` D29-3 / D29-5）

### 3.1 路线与生命周期

- 壳以 `std::unique_ptr` **C++ 直接组合**自托管叶（⛔ 不进 `internal_factory`、⛔ 不用 JSON inline `modules`、⛔ 不用 `addInstanceForTesting` —— 生产库不可用）。
- 构造期 `add_child(leaf.get())` ⇒ `SimObject::reset(hierarchical=true)` 自动递归一次；壳 `do_reset` 内**不重复**手动 reset 同一子叶。
- ⚠ `ADR-X.26` D26-5 的「⛔ 禁止挂进 `TlmUnit` `internal_factory`/`children_`」是**首刀纯 C++ 夹具上下文**（那批夹具不接 `TlmUnit`）⇒ **不适用于**本路线（`add_child` 只用于 `SimObject::reset` 递归）。

### 3.2 每拍三相顺序（**仅同壳中间态**：master 叶与 DUT 叶在同一壳内；跨壳映射见 §3.4）

| 相 | 执行者 | 动作 |
|---|---|---|
| ① master comb | master 叶 | 写请求侧 `valid`+`payload` 与响应侧 `ready` 到**对端叶的对应槽**；**全量重写 5 组 `valid`/`ready`**（L2/L3 **不清**环境侧 `valid` ⇒ 否则残留 `wr_addr.valid` ⇒ 二次发射同一写请求）；master 自身槽派生同一份值 |
| ② 对端 tick | 对端叶 | `peer->tick()` 一次（内部：comb → 拍前快照 → 沿更新） |
| ③ 回填 + master 沿更新 | master 叶 | 从 `peer->last_beat()`（拍 k 不可变快照）取请求侧 `ready` 与响应侧 `valid`+`payload` 写回 master 槽；master 的 `last_beat.fire[5]` 与对端逐项一致；再推进 master FSM（**不**再改槽字段） |

> **适用范围（v0.5 收窄）**：本表 / 「`peer->last_beat()`」/「两侧同拍同 `fire`」**仅适用于同壳中间态**（M1~M4 验证手段）。**目标形态（跨壳）下生成器壳内只有 master 叶、对端壳内只有 DUT 叶** ⇒ 每壳作为**自家叶的环境侧**驱动（映射见 §3.4 首段）；跨壳下「对端叶」不在一壳内。

### 3.3 相位级写者表（同壳中间态；按「master 叶 vs 对端叶」列）

| 槽 | 方向（相对 master） | ① master comb 写 | ② 对端 comb 写 | ③ master 读回 |
|---|---|---|---|---|
| `rd_req` | Out | `valid`+`payload` | `ready` | `ready`（经 `last_beat`） |
| `rd_beat` | In | `ready` | `valid`+`payload` | `valid`+`payload`（经 `last_beat`） |
| `wr_addr` | Out | `valid`+`payload` | `ready` | `ready`（经 `last_beat`） |
| `wr_beat` | Out | `valid`+`payload` | `ready` | `ready`（经 `last_beat`） |
| `wr_resp` | In | `ready` | `valid`+`payload` | `valid`+`payload`（经 `last_beat`） |

- **同一槽同一相位只有一个写者** ⇒ 无竞态；⛔ 不得引入第二套写者。
- **零弹性保证（同壳中间态）**：`valid && !ready` 期间 master 请求的 `valid`+`payload` 逐字段稳定；恢复 `ready=1` 恰交付一次；两侧同拍同 `fire`。⚠️ 跨壳下 master 侧请求 `ready` 恒 1（无背压）⇒ 不产生 `valid && !ready` 拍。
- 对端读优先（`wr_addr_slot().ready = idle && !rd_req_valid`，`src/tlm_unit/mem_mapped_ram_leaf.cc:41`）⇒ master 同拍**不得**同时拉起 `rd_req` 与 `wr_addr`。
- **环检测**：typed-slot 连接**不产生** `TlmUnitPacketPort*` 边 ⇒ 不进 `ADR-X.25` D25-4 的 Packet 环图；两壳间**只有 1 条** canonical pair（`gen.req_out → peer.req_in`，Request 桶 `src→dst` / Response 桶 `dst→src` 自动双边入图）⇒ ⛔ 不登记 `registerLogicEdge`（仅在自有 Packet 端口间做 C++ 转发时才须登记）。

### 3.4 壳级桥接每拍步骤表（`ADR-X.29` D29-5）

**跨壳环境侧映射（目标形态；§3.2 三相仅同壳中间态）**：目标形态下每壳只持**自家叶**（生成器壳 = master 叶 / 对端壳 = DUT 叶）⇒ 壳 = 自家叶的**环境侧**：
- 生成器壳（master 叶的环境侧）：写请求侧（Out 槽）`ready` 与响应侧（In 槽）`valid`+`payload`（来自响应暂存 FIFO）；master 叶写请求侧 `valid`+`payload` 与响应侧 `ready`。
- 对端壳（DUT 叶的环境侧）：写请求侧（In 槽）`valid`+`payload` 与响应侧（Out 槽）`ready`；DUT 叶写请求侧 `ready` 与响应侧 `valid`+`payload`。
- **请求侧 `ready` 的判定者 = 生成器壳**（恒 1；跨壳无背压 + Packet 队列无界 + `send` 同步必成功 ⇒ **无 stall**）；请求 `fire` 的判定 = master 叶 `last_beat().fire`（**非**「对端接受」语义 —— 跨壳无逐拍 ack 通道）。
- **FSM 的 `fire` 一律取自各自叶的 `last_beat().fire`**（同壳 = `peer->last_beat()`；跨壳 = 自家叶 `last_beat()`）。
- **时序**：请求 fire 的同一壳拍内 `beginSelfTxn` → 组包 → `send`；跨壳 0/1 拍交付 ⇒ 响应只在后续 `drainResponse()` 被取走 ⇒ `handle→id` 映射先于响应可处理；同拍内仍「先建映射后解映射」。

**生成器壳 = 主**（出向请求 / 入向响应；每步读写对象均在**本壳内**可解析）：

| # | 步骤 |
|---|---|
| 1 | 从 `req_out->drainResponse()` 取入向响应（空 ⇒ 跳过）→ `decode_external_response`（类型 / 方向 / `TxnBlock` 全量校验）→ 按 `handle` **四分支**判定（§4.2）→ 合法响应写壳内响应暂存 FIFO（`Late` 直接排空释放；命中墓碑 / Unknown ⇒ fail-loud） |
| 2 | 相①（壳 = master 叶的环境侧）：响应侧 In 槽 `valid`+`payload` ← 暂存 FIFO（有则拉高）；请求侧 Out 槽 3 个 `ready` ← 1（跨壳无背压） |
| 3 | 相②：`master_leaf->tick()` 一次（内部 comb → 拍前快照 → 沿更新） |
| 4 | 相③：读 `master_leaf->last_beat()` —— 请求槽 `fire`（`issued` 回执）⇒ `beginSelfTxn`（身份与 `id` 绑定）→ 组包（`encode_external_request` + `MemMappedReqExt`）→ `req_out->send(pkt)`；响应槽 `fire`（`completed` 回执）⇒ `completeRootTxn` + 释放 `id` |
| 5 | 更新壳内状态（响应暂存 FIFO / `id` 租约表 / 计数与许可） |

**对端壳 = 客**（入向请求 / 出向响应；壳 = DUT 叶的环境侧）：

| # | 步骤 |
|---|---|
| 1 | 请求 FIFO：`req_in->drainRequest()` + **单服务槽**准入闸（仅 1 笔在服务；其余留队） |
| 2 | `guardIncomingRequest`（角色 4 入口守卫：`Late` ⇒ 排空释放；`Unknown` ⇒ fail-loud；只读、不 `upsert`） |
| 3 | `decode_external_request`（`InLedger` 正常；`upsert` 在此发生） |
| 4 | 解码结果 → 写 DUT 叶槽（相①**全量重写** 5 组 `valid`/`ready`） |
| 5 | `dut_leaf->tick()`（内部 comb → 拍前快照 → 沿更新） |
| 6 | 读 `dut_leaf->last_beat()` 结算（`wr_resp.fire` / `rd_beat` 末拍） |
| 7 | 组响应（`MemMappedRespExt` + `encode_external_response`；`last` **显式置 1**）→ `req_in->send(rsp)`（同 PortPair 反向回程） |

- **`permit` 交付**：并入生成器壳相①（步骤 2）—— 壳在 master 叶 `Idle` 期间写 `permit`（含租约 `id`）；`max_cycles` 计时起点 = 首个 `permit` 下发拍。
- **首刀并发口径**：master FSM 串行（§5）⇒ 端到端在途恒 1；对端壳**单服务槽**准入闸 + 串行 FSM 互补 ⇒ **共同保证 ≤1** ⇒ `max_outstanding` 域 `[1,1]`（16 槽 `id` 池保留但只激活 1）。S5 = 非目标。

## 4. 身份、账本与响应判定（承接 `ADR-X.29` D29-6）

- **请求侧身份**：`beginSelfTxn(type_id, txn_len_bytes, reply_route, completion_ctx)`（`include/core/tlm_unit.hh:160`）⇒ ⚠️ 其**内部已** `beginLocalTxn`（`:178-183`）⇒ ⛔ 不得再手工登记；身份取 `findLocalTxn(h)->saved_block`。
- **每请求附加上下文**（协议 `id`、读写方向、期望拍数）由壳自有 side table 保存，以 `completion_ctx` token 索引。
- ⚠️ `beginSelfTxn` 写入的 `LocalTxn.saved_cmd` 恒为 `CMD_INVALID` ⇒ `cmd` 取自壳 side table / 对端壳 `beginLocalTxn(block, pkt->cmd, ...)`。
- **`type_id`**：MemMapped 族须注册自己的 `type_id`（`payload_type_registry::register_type`，构造期注册，⛔ 不硬编码数值 id）⇒ 该表**只查注册不辨布局** ⇒ **布局约定落在业务 extension 类自身**。

### 4.1 壳 ↔ master 叶的许可 / 回执通道

| 信号 | 方向 | 语义 |
|---|---|---|
| `permit` | 壳 → master 叶 | 允许发射下一笔；携带**租约 `id`**（空 ⇒ 无许可） |
| `issued` | master 叶 → 壳 | 本拍请求槽 `fire`（取自 master 叶 `last_beat().fire`；**壳接受语义**，非「对端接受」—— 跨壳无逐拍 ack 通道）；携带 `id` ⇒ 壳在**同一拍**（§3.4 步骤 4）`beginSelfTxn` → 组包 → `send` |
| `completed` | master 叶 → 壳 | 该笔事务**终结**（`wr_resp.fire` 或 `last==1` 的 `rd_beat.fire`，取自 master 叶 `last_beat().fire`）；携带 `id` ⇒ 壳释放 `id` + `completeRootTxn` |

- **身份绑定**：壳是**唯一**身份分配者（master 叶不分配、不改写）。
- **`id` 跨壳保真**：协议 `id` 属**链路层局部量**（`ADR-X.20` D2:79「NoC/fabric/PCIe 路径保留各自的本地 id」口径）⇒ 由业务 extension 承载、**壳对协议 `id` 透明** ⇒ **对端壳不维护 `id` 映射表**（两侧壳各只管 `handle`）。
- **租约池（发起壳侧唯一）**：16 槽 `id` 池 + `id → handle` / `handle → id` 两张表；⛔ **禁止** `id = handle & 0xF`（`handle` 全进程递增 ⇒ 会撞号）；首刀只激活 1 槽。
- **结算顺序**：**先**处理本拍请求 `fire`（建映射）**再**处理本拍响应 `fire`（解映射）⇒ 对端同拍回响应时**也**查得到映射。

### 4.2 响应判定 `handle` 四分支（`classify_handle` 三值 + `isLocalCompleted` 预检）

| 态 | 判据 | 处置 |
|---|---|---|
| `Late` / 过期 | `handle < next_issued()` 且不在账本 | **排空释放**；**全程不动 `id` 租约池**（防 ABA：旧 `id` 可能已租给新事务） |
| `isLocalCompleted(h)` | 本地 completed 墓碑命中 | **fail-loud**（重复响应；基类既有机制 `include/core/tlm_unit.hh:112-123`） |
| `InLedger` 且 active | 账本在册 | 核 `ext.id` 与 `handle→id` 映射**一致**才 `completeRootTxn(h)`（不一致 ⇒ fail-loud） |
| `Unknown` | `handle >= next_issued()` 且不在账本 | fail-loud（孤儿响应；`decode_external_response` 已判） |

- 壳侧**必须**先判 `isLocalCompleted(h)` 再调 `completeRootTxn`（其内部对不存在 / 已完成项**静默成功**，`include/framework/transaction_tracker.hh:198-199`）。
- `completed(id)` 回执的 `id` 无对应 active 租约 / 无 `handle` 映射 ⇒ **fail-loud**（⛔ 不得静默丢弃）；同一 `id` 未终结时再次 `completed` ⇒ **fail-loud**。

### 4.3 跨壳 Packet 面的响应路径

- **对端壳**（应答侧）：读 `dut_leaf->last_beat()` 结算 → 组响应（`MemMappedRespExt` + `encode_external_response(pkt, block, cmd)` 还原 `cmd`；`last` 显式置 1）→ `req_in->send(rsp)`（同 PortPair 反向回程）。
- **生成器壳**（发起侧）：入向响应从 `req_out->drainResponse()` 取 → `decode_external_response` → §4.2 四分支 → `handle→id` 核对后 `completeRootTxn` + 释放 `id`；`response_status` 按 §10.3 二值映射取自业务 extension。
- ⛔ 两侧**不**共用 `ShellOutstanding`（既有 `TlmUnitPacketShell` 的每通道单在途 + 分端口 `rsp_out` 形态已被 `ADR-X.29` D29-2 取代）。

## 5. master 叶 FSM（承接 `ADR-X.29` D29-4 / D29-6）

| 状态 | 含义 | 允许动作 | 迁移 |
|---|---|---|---|
| `Idle` | 无在途 | 许可到达 ⇒ 填请求 payload（`len=0`,`size=2`,`burst=Incr`）+ 租约 `id` ⇒ 拉起 `rd_req.valid` 或 `wr_addr.valid` | 拉起 ⇒ `WaitReqFire` |
| `WaitReqFire` | 请求已拉起、未 `fire` | **保持** `valid`+`payload` 不变 | `rd_req.fire` ⇒ `WaitRdResp`；`wr_addr.fire` ⇒ `WaitWrData` |
| `WaitWrData` | 写地址已接受 | 拉起 `wr_beat.valid`（`data`/`wstrb`/`last`） | `wr_beat.fire` ⇒ `WaitWrResp` |
| `WaitRdResp` | 等读响应 | 置 `rd_beat.ready` | 收到 `rd_beat`（`last==1`）⇒ 收口 ⇒ `Idle` |
| `WaitWrResp` | 等写响应 | 置 `wr_resp.ready` | 收到 `wr_resp` ⇒ 收口 ⇒ `Idle` |

- **FSM 串行**（首刀）：任一时刻**至多 1 笔**在途 ⇒ 端到端在途恒 1（§3.4）；并发写数据阶段串行（`U3` 非目标）。
- **`fire` 的来源**：一律取自**各自叶**的 `last_beat().fire` —— 同壳中间态 = `peer->last_beat()`；跨壳 = 自家叶的 `last_beat()`（`WaitReqFire` 的退出条件 = master 叶 `rd_req`/`wr_addr` 槽 `fire`，其 `ready` 由生成器壳相①置 1 ⇒ 当拍 fire；跨壳无逐拍 ack）。
- **公开方法命名**：master L3 的组合推进 = `comb()`（只算 `valid`/`ready`/payload，不改状态）与 `settle_from_fire()`（依 `last_beat.fire` 推进 FSM）；与 L2 三相（§3.2）对齐。
- **相①全量重写 5 组 `valid`/`ready`**（§3.2）：⛔ 不得依赖环境侧默认值（L2/L3 不清环境 `valid`）。
- **首刀只产单拍**（`len=0`）⇒ 多拍开放与否 = `U2`。
- **同拍不得同时拉起 `rd_req` 与 `wr_addr`**（对端读优先，§3.3）。
- **reset**：master L3 **无 backend** ⇒ `reset_leaf_state()` 覆写清 5 槽 / `last_beat` / FSM（回 `Idle`）/ PRNG 游标 ⇒ 否则复位后卡在 `WaitRdResp`。

## 6. 背压（承接 `ADR-X.29` D29-1）

- **跨壳 hop 无 credit / 背压 / 容量 / 重试 / 非零 latency**（`ADR-X.25` D25-6 + F-11；`recvReq`/`recvResp` 只 `inbound_.push(pkt)` ⇒ **无界队列**）⇒ 生成器**看不到**对端 DUT 的背压 ⇒ **首刀不得宣称跨壳可测背压**；跨壳背压属 **M6**（前置 = `cpptlm-tlm-unit-nonzero-latency-backpressure-research` 立项）。
- **壳内 typed-slot 链路内**（**同壳中间态**）：背压**真实**（对端 `ready` 由其 FSM 决定）⇒ `valid && !ready` 持续期间 `valid`+`payload` 逐字段稳定；恢复 `ready=1` 恰交付一次。⚠️ 跨壳下壳内 `ready` 恒 1（无背压）⇒ 对应症状是**响应永不 `fire`**（处置见 S9b）。
- **跨壳的 cycle 结构（≠ 背压）**：`SimplePort::send()` **同步入队**、**不产生 `DELIVERY` 事件**；接收方在**下一个尚未执行的 `tick()`** drain ⇒ 同拍按 `TickEvent.stable_id` 字典序 ⇒ **交付延迟 0/1 拍**（`ADR-X.20` D5 R2 + `ADR-X.25` D25-3；固定配置可复现）⇒ behavioral 与 cpphdl 对端的完成拍号可能不同（⇒ 判据见 §10.2）。
- **非法访问**（越窗 / 未对齐 / `size≠2` / `burst≠Incr` / 保留 opcode）由**对端叶**判非法并回 `Resp::SlaveErr`；生成器是否允许故意注入非法流 = `inject_illegal` 开关（默认 `false`）。

## 7. 复位（角色分工；承接 `ADR-X.29` D29-6）

- **一次** `leaf->reset(config)`（公开入口 `SimObject::reset` → 虚 `do_reset` → L1 编排 `reset_leaf_state()` + `reset_backend()`）；⛔ 壳不得直调 protected 钩子、⛔ 不得摆「1+1 拍」（1+1 是 CppHDL 后端 `rst_n` 序列的内部语义）。
- **生成器壳 = 角色 2**（自发事务发起单元 / 根所有者）固定顺序：① 停止新发射许可 → ② `cleanupRootLocalTxns()`（**必须先于** `TlmUnit::do_reset` —— 后者末尾 `clearLocalTxns()` 会清空墓碑 ⇒ 复位后迟到响应无法用 `isLocalCompleted` 拦 ⇒ 与「Late 排空不抛」冲突）→ ③ 清壳 `id` 表 / 队列 / 计数与许可状态 → ④ `TlmUnit::do_reset(config)`。
- **对端壳 = 角色 4**（下游终端应答方）：⛔ **禁** `cleanupRootLocalTxns()` / `cleanupRootSubtree()` / `completeRootTxn()`（会删掉上游拥有的全局 tracker 条目）；只清本地服务槽 / 请求 FIFO / 本地表。
- **不合成响应**：不合成、不补发 `Resp::SlaveErr`，不计成功 completed；复位后迟到响应按 `Late` 排空（§4.2）。
- 复位**不**重置全局 handle 水位（`ADR-X.25` D25-3）；多次 reset cycle 可重入。
- **master 叶 reset**：L3 覆写 `reset_leaf_state()` 清 FSM（回 `Idle`）/ `last_beat` / PRNG 游标（master L3 无 backend）；L2 基类清 5 槽 + `last_beat`。

## 8. 错误码（承接 `ADR-X.29` D29-6 / D29-7）

- MemMapped `Resp` 6 值（`Okay`/`ExOkay`/`SlaveErr`/`DecErr`/`Retry`/`Denied`）+ `corrupt` 位。
- **已裁**：终结 `Retry` / `Denied` **绝不重投**（v1 无 retry 契约）⇒ 释放 `id` + 收口 handle + 计**错误计数**（不计 `Okay` 成功数）。
- **已裁**：`last` / 拍数一致性校验方 = **壳侧**；违例 ⇒ **fail-loud** + 按 `ADR-X.25` D25-3 错误路径清理该根子树，⛔ 不得静默截断。
- **已裁（v0.5，`U4` 闭合）**：`Resp` 6 值 + `corrupt` ↔ Packet 响应的承载 = **业务 extension 内结构化字段**（`MemMappedRespExt`），`response_status` 二值映射写死：`Resp ∈ {Okay, ExOkay} && !corrupt ⇒ TLM_OK_RESPONSE`，其余 ⇒ `TLM_GENERIC_ERROR_RESPONSE`（本仓 stub `TLM_OK_RESPONSE = 0`，⛔ 不用「>0 为 OK」判据）。

## 9. 参数面（承接 `ADR-X.29` D29-6）

| 键 | 归属 | 域 | 默认 | 越界处置 |
|---|---|---|---|---|
| `max_outstanding` | 生成器壳 | **首刀 `[1,1]`** | 1 | `ParamValidationError`（不钳制；16 槽 `id` 池保留但只激活 1 槽） |
| `num_requests` | 生成器壳 | ≥ 0 | 0（不限） | `ParamValidationError` |
| `max_cycles` | 生成器壳 | ≥ 1 | 实现默认 | `ParamValidationError`；计时起点 = **首个许可下发拍**；触达 ⇒ fail-loud 抛 `TlmUnitBoundaryError`，**抛前**完成清理（停许可 → 清本壳在途根 handle + 排空端口队列） |
| `inject_illegal` | master 叶 | 布尔 | `false` | `ParamValidationError` |
| `backend` | **DUT 叶**（既有） | ∈ {`behavioral`,`cpphdl`} | `behavioral` | OFF 下 `cpphdl` ⇒ 既有 `ParamValidationError` |
| 地址 / 模式 / 种子 | master 叶 | 族级白名单 | **按 DUT 型号**：RAM `[0,1024)` 4B 对齐；RegBlock 只用 RW 偏移 `0x00/0x0C/0x10`（避开 RO `0x04`、W1C `0x08`、8-bit `0x14`） | 不一致 ⇒ 默认配置全部越窗 ⇒ `Resp::SlaveErr` |

- 机制 = `ADR-X.17` D-1/D-2/D-3 + `param_admission`；⛔ 不得只引 `ADR-X.26` D26-8(b)。
- **壳按 keys 归属拆包转发**（成员叶**永不**直接收壳的全量 `params`）：`dut_leaf->set_config({{\"backend\", kind}})` / `master_leaf->set_config(master_params)`；叶的 `window_*` 是**禁用键**（写了抛 `ParamValidationError`）⇒ 壳不得透传。

## 10. 承载与模型档

### 10.1 模型档（承接 `ADR-X.30` D30-1 / D30-2）

| 档 | DUT 叶的 `params.backend` | 实现 | 在 TLM 拓扑内 | 经 TLM 流槽 | 首刀 |
|---|---|---|---|---|---|
| **B1** Behavioral | `behavioral` | 纯 C++ 参考模型（既有 `BehavioralBackend`） | ✅ | ✅ | ✅ 默认 |
| **B2** CppHDL 周期模型 | `cpphdl` | 既有 `CppHdlBackend` + 既有 ON 桥 target | ✅ | ✅ | ✅ 复用既有，**零新桥** |
| **B3** CppHDL 域内 BFM | — | `MemMappedDriver` / `MemMappedResponder` | ❌ | ❌ | ⛔ **非目标** |

### 10.2 跨模型一致性（用户 2026-12-31 裁决；承接 `ADR-X.30` D30-4）

- **义务（最低要求 / 下界）**：同一条**事务序列** ⇒ behavioral 模型与 cpphdl 模型产生**同一条事务层可观测结果序列**——每笔事务的**响应 payload / `resp` / `corrupt` / `id` 回显 / 对端副作用 / 完成与否**一致。
- **判据方向**：`response_status` 比对本仓 stub 取值（`TLM_OK_RESPONSE = 0`）⇒ ⛔ 不用「>0 为 OK」。
- **对端副作用观测落点**：以对端**回读序列**为准；RegBlock SE sideband 属**壳内观测量** ⇒ 首刀跨壳判据**不含** SE。
- **非义务**：**cycle 对齐** —— 两模型**不必**在同一仿真 cycle 产生同一事件；逐 cycle 时序、延迟、stall 相位、任意 cycle 在途笔数**允许不同**；⛔ 不得据 cycle 差异判失败；⛔ 不得把逐拍波形比对作为跨模型一致性判据。
- **前提事实（避免误读）**：跨壳**有** cycle 结构（`SimplePort::send` 同步入队、不产生 `DELIVERY` 事件；接收方在下一个尚未执行的 `tick()` drain ⇒ 按 `TickEvent.stable_id` 字典序 ⇒ 0/1 拍交付延迟，§6）⇒ 正因两模型延迟本就不同，才必须排除 cycle 对齐。两者不矛盾。
- **适用范围**：仅对**同设备型号、同实例参数**成立 ⇒ ⛔ 不得跨型号比较。
- **与既有判据的关系**：`ADR-X.26` V26-12 / `ADR-X.27` V27-5 的**拍级**差分判据**继续有效**；本条是**更弱的下界**，⛔ 不放宽任何已签发判据；**载体不同**（V26-12 / V27-5 = 叶级夹具；本条 = 跨壳端到端对拍）。
- **生成器自身判据同粒度**：跨模型对拍**只比事务层**（响应序列 / 事务结果 / 错误码 / 副作用）⇒ ⛔ 不逐拍比对。
- **激励序列单源（两条硬约束）**：PRNG **只在许可消费时步进一次**；**比对窗口 = `num_requests` 笔全完成**，窗口内 ⛔ 不得触发 `max_cycles` 中止（触发 ⇒ 两模型不可比 ⇒ 判无效）。
- **推论**：cycle 级可观测性（延迟分布 / stall 计数 / 队列深度曲线）跨模型**不可比** ⇒ ⛔ 不得据此做性能结论。

### 10.3 业务 extension 承载面（承接 `ADR-X.29` D29-7）

**三层承载分工**：

| 层 | 承载 | 定义者 | 业务相关 |
|---|---|---|---|
| Packet 核心面 | 方向 `Packet::type` · 读写 `Packet::cmd` · 事务字节数 `TxnBlock.len` · 粗粒度 `response_status`（5 值，本议题只用 OK / 通用错误）· 身份 `TxnBlock`（extension） | core | ❌ |
| 业务 extension | 协议字段全集（MemMapped：`opcode` / `size` / `beat_len` / `burst` / `id` / `wstrb` / `resp` / `corrupt` / `last`） | 业务族 | ✅ |
| Bundle 层 | 壳内扁平字段 | 族 | ✅ |

**扩展类型与字段集（v0.5 修正）**：
- `MemMappedReqExt`：`opcode` · `size` · **`beat_len`**（拍数−1；**改名**以免与 `TxnBlock.len` 同名异义）· `burst` · `id` · `wstrb`（写事务）。
- `MemMappedRespExt`：`resp` · `corrupt` · `id` · **`last`**（读事务）。
- **`addr` 只走 `payload->get_address()`**（⛔ 删业务 extension 内 `addr`，去双真源）。
- **`data` 回 `payload->data`**（保 `TxnBlock.len` = payload 有效字节数语义，`include/core/txn_block.hh:56`；⛔ 不得放进业务 extension）。
- **`last` 对端壳重建 `wr_beat` 时显式置 1**（默认构造 `ch_bool` = false ⇒ 写 100% 卡死）。
- 文件名由 change design 锁定；落 `include/ext/`。
- ⛔ 两者**不得**含 `handle` / `parent` / `sibling_*` / `completion` / `type_id` / `len` / `flags` 等**交易事务字段**。

**通用面 ↔ 业务面的映射（无损）**：

| MemMapped 字段 | 通用面承载 | 业务 extension 承载 |
|---|---|---|
| `addr`(32) | `payload->get_address()` | —（不设） |
| `data`(32) | `payload->data` | —（不设） |
| 读 / 写 | `Packet::cmd`（`Get ⇒ CMD_READ`；`Put* ⇒ CMD_WRITE`） | `opcode`（`Get`/`PutFull`/`PutPartial` **保真**） |
| `wstrb`(4) | — | ✅ ReqExt |
| `id`(4) | — | ✅（跨壳保真，壳对协议 `id` 透明） |
| `size`(3) / `beat_len`(8) / `burst`(2) | — | ✅（首刀恒 `2` / `0` / `Incr`） |
| `resp`(3) / `corrupt`(1) / `last`(1) | `response_status`（**粗粒度二值**：`Resp∈{Okay,ExOkay} && !corrupt ⇒ TLM_OK_RESPONSE`，其余 ⇒ `TLM_GENERIC_ERROR_RESPONSE`） | ✅ **全保真** |

**实现纪律**：落 `include/ext/`；头只 include `tlm_legacy/tlm_stub.hh` + `<cstdint>`；手写 `clone()` / `copy_from()` 且用 `override`（⛔ 无宏；样板 `include/ext/mem_exts.hh:8-143`）；`set_extension` **返回旧指针** ⇒ **必须**按 `include/ext/txn_block_ext.hh:45-50` 体例回收旧指针（⛔ 泄漏）；两端壳**构造期注册同一 `type_id`**；解码后须查 extension 非空（`get_extension<T>()` 为空 ⇒ fail-loud）；跨壳 / 跨拆分保真由 `deep_copy_from` / `clone_for_split` 自动承担（`tlm_stub.hh:200-213`；`src/core/packet_clone.cc:29-38`）。

**防复发（可机判）**：新增机械闸 —— 目标文件 `include/core/packet.hh` + `include/core/tlm_unit_codec.hh`（实测 0 命中）**不得出现协议标识符**；闭合正则 = 剥 `//` 与块注释后匹配 + `\b` 词边界 + 完整词表（`MemMapped|opcode|wstrb|burst|corrupt|RdReq|RdBeat`）；双向载体（合成 fixture 判红 + 仓内现状判绿）；落 `scripts/test/` + ctest 注册（写入后续实施白名单）。

## 11. 未裁决清单（承接载体）

> **A 组 = 本 improvement 起草须给出实现细化**；**B 组 = 本 change 明确不裁决的外部 backlog**。

| # | 组 | 未裁项 | 承接载体 |
|---|---|---|---|
| U2 | A | 多拍请求（`beat_len>0`）是否开放；多拍响应拼装 | improvement 草稿（首刀只产 `len=0`） |
| U8 | A | 生成侧地址 / 模式 / 种子键的具体键名与默认值 | improvement 草稿（约束见 §9） |
| U12 | A | master 拉低 `ready` 对下游施加背压的可用性（首刀单 outstanding 从端不回压） | improvement 草稿 |
| U9 | B | typed-slot 是否需要可 JSON 装配的命名流连接面（含 `ADR-X.26` 选项 D 复活条件；原 `U11` 并入本项） | **具名 backlog（待登记）**；触发面含 doc21 §9 Q2 的协调面（`V22-18` / `tlm-unit-assembly-surface` spec / Step 7a 假端口改造） |
| U10 | B | 多接口聚合模型 | `ADR-X.27` D27-3 ② 的重开条件（第三个真实多接口组件提案） |
| U13 | B | 以**任意** CppHDL DUT 为对端的 master 侧桥 | `ADR-X.30` D30-2 的非首刀提案 |
| U14 | B | **Packet 平面 credit / 跨壳背压** | `cpptlm-tlm-unit-nonzero-latency-backpressure-research`（P3 backlog）= `ADR-X.29` M6 的前置 |

> 已闭合：`U1`（`id` 租约池 + 跨壳保真，§4.1）· `U3`（并发写多拍 ⇒ 首刀串行，§5）· `U4`（`Resp` + `corrupt` 承载 = 业务 extension + `response_status` 二值映射，§8/§10.3）· `U5`（负控 ⇒ `inject_illegal`，§6）· `U6`（`Retry`/`Denied` 处置，§8）· `U7`（复位中止语义，§7）。

## 12. 场景枚举矩阵（**不是验收判据**；状态列只取 `已裁 / 未裁 / 非目标`）

> **「已裁」= 本提案决策文本已定方案**，不代表 ADR 已完成 user Accept。

| # | 场景 | 链路 / 对端 | 事务 | 背压 | 状态 | 处置 / 后果 |
|---|---|---|---|---|---|---|
| S1 | 生成器 → 壳内 DUT 叶（B1），单拍读写 | 壳内 / B1 | 单拍 | 有 | 已裁 | 中间态验证形态；typed-slot 内背压真实 |
| S2 | 生成器 → 壳内 DUT 叶（B1），读多拍 `beat_len>0` | 壳内 / B1 | 多拍 | 有 | 未裁 | `U2`：首刀只产 `len=0`；对端非法错误多拍排空按 §8 规则 |
| S3 | 生成器 → 壳内 DUT 叶（B1），并发写多拍 | 壳内 / B1 | 多拍 | 有 | 非目标（首刀） | `U3`：`wr_beat` 无 `id` ⇒ 首刀写数据阶段串行 |
| S4 | **生成器壳 → Packet → 对端壳 → DUT 叶（B1）** | **跨壳** / B1 | 单拍 | **无** | **已裁** | **目标形态**；流量出壳 ⇒ 可被 DUT 消费 / 外部可观测；无背压 ⇒ 首刀不得宣称可测背压 |
| S5 | 跨壳 + 多 outstanding | 跨壳 | 单拍 | 无 | **非目标（首刀）** | 首刀 master FSM 串行 + 对端壳单服务槽准入闸 ⇒ 在途恒 1；`max_outstanding` 域 `[1,1]` |
| S6 | 跨壳 → 对端壳内 DUT 叶（B2，CppHDL 周期模型） | 跨壳 / B2 | 单拍 | 无 | 已裁 | 复用既有 `params.backend="cpphdl"`；**零新桥**；跨模型一致性按 §10.2（事务层一致、⛔ 不要求 cycle 对齐） |
| S7 | 生成器（TLM）+ `MemMappedDriver`（B3）同 DUT | — | — | — | 非目标 | 构造期私有所有权结构性杜绝（`ADR-X.30` D30-3） |
| S8 | `MemMappedDriver` 作域内对拍参照 | B3 独立场景 | — | — | 非目标 | B3 仅登记为 CppHDL 域内独立激励源 |
| S9a | 对端永不 `ready`（**壳内**） | 壳内 | — | 有 | 已裁 | `max_cycles` 触达（起点 = 首个许可下发拍）⇒ 超时动作：fail-loud 抛 `TlmUnitBoundaryError`，抛前完成清理（清在途根 handle + 排空端口队列） |
| S9b | 对端永不 `ready`（**跨壳**） | 跨壳 | — | **无** | 已裁 | 无背压信号 ⇒ 生成器唯一可判 = `max_cycles` 超时（同 S9a 动作） |
| S10 | 复位期间在途事务 | 任意 | — | — | 已裁 | §7 角色分工；不合成 `SlaveErr`、不计 completed；迟到响应按 `Late` 排空（不动 `id` 池） |
| S11 | 已占用 `id` 被再次下发（强制下发已租出未释放的 `id`） | 任意 | — | — | 已裁 | 实现不变量被破坏 ⇒ **fail-loud**（区别于运行期饱和的节流） |
| S12 | `id` 4-bit 饱和（16 在途） | 任意 | — | — | 已裁（首刀收窄） | 配置 `>1` ⇒ `ParamValidationError`（域 `[1,1]`）；运行期饱和 ⇒ 节流；**实际在途 ≤1 由对端壳单服务槽准入闸 + 串行 FSM 共同保证** |
| S13 | 生成器故意注入非法流（负控） | 任意 | — | — | 已裁 | `inject_illegal`（默认 `false`）；对端判非法并回 `SlaveErr` |
| S14 | 生成器替换旧 `TrafficGenTLM` | — | — | — | 非目标 | 协议族不同 + 48 文件 / 237 处；旧件去留另立独立决策 |
| S15 | 用新生成器提升 CEP 证据档位 | — | — | — | 非目标 | 新件协议族为 MemMapped，**不能**喂进 CEP 的 Cache/CohIf 引擎 |
| S16 | 生成器 + 多接口组件 | — | — | — | 非目标 | 多接口聚合模型未裁决（`U10`） |
| S17 | 生成器 → >64-bit 端口的 CppHDL DUT | B2 | — | — | 非目标 | 桥帮助件编译期拒绝（`ADR-X.27` D27-3 ④） |
| S18 | 跨壳 flow 建模（延迟 / 拥塞） | 跨壳 | — | — | 非目标 | 跨壳无 credit / 非零 latency（`ADR-X.25` D25-6）⇒ 需 `U14` backlog 立项 |

## 13. 关联与后续

- 决策真源 = `ADR-X.29`（形态）+ `ADR-X.30`（CppHDL 域边界）；承载边界澄清 = `docs/architecture/15-tlm-unit-architecture.md` §5.1/§5.2（2026-12-31）。
- 里程碑 M1~M6 见 `ADR-X.29` D29-8；**首刀 = M1~M5**（M6 前置 backlog 未立项）。
- 承接载体 = improvement 草稿 `cpptlm-tlm-unit-traffic-generator`（**尚未起草**；须逐条处置 §11 的 A 组项）。
- 架构面索引登记见 `docs/architecture/README.md`；ADR 索引由 `python3 scripts/docs/gen_adr_index.py --write` 机械重生成。
