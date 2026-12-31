---
name: cpptlm-tlm-unit-traffic-generator
priority: P2
phase: phase-1
category: core-impl
type: feature
状态: "✅ **已完成并归档**（2026-12-31 归档） · 原记录：✅ **已批准**（2026-12-31 · user 指令「批准，按你建议的顺序走 1 -> 2 -> 3」· metis 1 轮已回填（P0×8 + P1×5 + P2×7 逐条处置）· 待 rdd-builder P0 生成 openspec proposal）"
主题: 通用基础架构 (事务/错误/复位/拓扑/metrics) v1.2 治理完成
依赖: [ADR-X.29, ADR-X.30, ADR-X.20, ADR-X.22, ADR-X.25, ADR-X.26, ADR-X.27, ADR-X.28, docs/architecture/22-tlm-unit-traffic-generator-design.md]
来源: "ADR-X.29（Proposed · v0.5 · oracle 第 2 批 BLOCK→闭合 · critic REJECT→闭合→复审 APPROVE）· ADR-X.30（Proposed · v0.5 · 同批复审 APPROVE）· 用户 2026-12-31 五条裁决 · `.rddf/improvement-suggestions.md` 2026-12-31 登记"
生成时间: 2026-12-31
roadmap_ref:
  project_id: 通用基础架构 (事务/错误/复位/拓扑/metrics) v1.2 治理完成
  phase: phase-1
---

# cpptlm-tlm-unit-traffic-generator

**主题**: 通用基础架构 (事务/错误/复位/拓扑/metrics) v1.2 治理完成

> **spec-delta 声明**（per D3 契约）：本 change 须产出 `tlm-unit-kernel` 的 **MODIFIED** delta（`ADR-X.29` Metadata 白名单已列）。
> 落点 = `openspec/changes/<name>/specs/tlm-unit-kernel/spec.md`。

**delta**: modified tlm-unit-kernel

**语义要求**: tlm-unit-transaction-identity | 事务身份 SHALL 只有**一套**：唯一真源 = 进程级全局 `TransactionTracker`；唯一线上投影 = POD `TxnBlock`（8 字段：`handle`/`parent`/`sibling_index`/`sibling_total`/`completion`/`type_id`/`len`/`flags`）。跨边界 SHALL 只经**唯一转换对** `to_block()` / `from_block()`。**「唯一」的约束对象 SHALL 限于交易事务身份/元数据载体**；业务专属内容字段 SHALL 允许由业务族专属 `tlm_extension<T>` 承载（须不含 `TxnBlock` 8 字段）；三处 grep 禁令（`TxnIdExt`/`ProtoMetaExt`/`TxnRole`）SHALL 保留 | TUK-01a —— 业务专属 extension SHALL 不受「唯一」约束 | 仓内存在业务族专属 `tlm_extension<T>`（如 `MemMappedReqExt`/`MemMappedRespExt`） | 该 extension SHALL 允许存在且 SHALL NOT 含 `TxnBlock` 8 字段；仓内 `TxnIdExt`/`ProtoMetaExt`/`TxnRole` grep 仍 SHALL 无命中
**语义要求**: tlm-unit-payload-metadata | 载荷元数据（`type_id` / `len` / `flags`）SHALL 并入 `TxnBlock`，**不再有第二个承载交易事务的 extension**；**业务专属内容 extension SHALL 不受此限**；`type_id` SHALL 由**单一定义单元**的显式注册表分配 | TUK-09a —— 业务专属内容 extension SHALL 不受此限 | 仓内存在业务族专属 `tlm_extension<T>`（承载业务协议字段） | 该 extension SHALL 允许存在；「不再有第二个 extension」的禁令 SHALL 限于承载交易事务（身份/元数据）的 extension

## 架构依据

- **决策真源**：`docs/adr/ADR-X.29-tlm-unit-traffic-generator-form.md`（v0.5 · **Proposed** · 250 行 · oracle 第 2 批 BLOCK → 闭合 → critic 1 轮 REJECT（1 BLOCKER）→ 闭合 → 复审 **APPROVE**（0 BLOCKER）· `.rddf/reviews/ADR-X.29.md`）—— 本提案落实 **D29-1~D29-9** 与 **V29-1~V29-8**。
- **同批真源**：`docs/adr/ADR-X.30-traffic-generator-cpphdl-domain-boundary.md`（v0.5 · **Proposed** · 138 行 · 同批复审 APPROVE · `.rddf/reviews/ADR-X.30.md`）—— 落实 **D30-1~D30-5** 与 **V30-1~V30-6**。
- **详细契约**：`docs/architecture/22-tlm-unit-traffic-generator-design.md`（v0.5 · 305 行）—— 接口 / 字段 / 相位 / 承载 / 场景矩阵（S 系列）+ 未裁决清单（A/B 组）。
- **用户 2026-12-31 五条裁决**（ADR-X.29 Metadata 原文）：① 激励源平面 = 双层（壳持身份 + 壳内叶生成）；② **首刀即按目标形态（跨壳）设计**；③ Packet 承载面走**业务专属 `tlm_extension`**；④ 禁止其他 extension 承载交易事务是对的，**但不得禁止业务 extension 承载业务内容**；⑤ behavioral 与 cpphdl 模型之间**不需要 cycle 对齐，只需 packet 事务层一致**。
- **前置真源（已签批）**：`ADR-X.20` D2/D5 R2/R8/V-14 + **2026-12-31 SU**（唯一性**适用范围限定** = 交易事务身份/元数据载体）· `ADR-X.25` D25-1/D25-3（四角色 + 本地表/入口守卫/自发事务）/D25-4（环检测）/D25-6（v1 零延迟）· `ADR-X.26` D26-1/D26-3/D26-5/D26-6/D26-7 · `ADR-X.27` D27-1(b)/D27-3/D27-4 · `ADR-X.28` D28-6 · `docs/architecture/15-tlm-unit-architecture.md` §5.1/§5.2（2026-12-31 承载范围澄清）· `docs/architecture/21-stream-bundle-leaf-design.md` · `ADR-X.22` D6（**scoped 调整待本 change 内纯 SU append**）。
- **无新 objective**：pure 单 change 改进，沿用 phase-1（主题 = `通用基础架构 (事务/错误/复位/拓扑/metrics) v1.2 治理完成`）。
- **首刀 = M1~M5**（ADR-X.29 D29-8）；本 change = 一个 change 内按 M1→M5 里程碑纵切（不拆多 change）。

## 范围

> **交付物 vs 验证手段**：**交付物** = 跨壳目标形态（生成器壳 ⇄ Packet ⇄ 对端壳 ⇄ DUT 叶）。**同壳中间态**（master 叶 + 从侧叶同壳）只是 M1~M4 的**验证手段 / 测试夹具**（不出现在生产拓扑）。契约正文以 `ADR-X.29` / `ADR-X.30` / `docs/architecture/22-tlm-unit-traffic-generator-design.md` 为准，本文件只写落点 / 判据 / 条款指针（冲突时以 ADR/doc22 为准）。

**In Scope（M1~M5；按 ADR-X.29 D29-1~D29-9 / ADR-X.30 D30-1~D30-5 / doc22 §3~§12）**：

1. **M1（typed-slot 链路 + master L2 载体）**：
   - 新公共头（文件名由 change design 锁定）：`MemMappedMasterLeafBase`（合 `ADR-X.29` D29-4；自带 5 个 `FlowSlot` + `LastBeat` + `last_beat()`，与既有 `MemMappedSlaveLeafBase` 同构、方向相反）；L2 覆写 `reset_leaf_state()` 清 5 槽 + `last_beat`；不抽公共 master/slave 基类 / variadic 槽模板（`ADR-X.26` D26-1 / D26-8(a)(c)）。
   - typed-slot **三相协议（仅同壳中间态）** + 相位级写者表（doc22 §3.2/§3.3）；零弹性不变量（`valid && !ready` 稳定、两侧同拍同 `fire`）；相①全量重写 5 组 `valid`/`ready`；C++ 成员组合路线（`unique_ptr` + `add_child` 一次，⛔ 不进 `internal_factory` / JSON inline `modules` / `addInstanceForTesting`）。
2. **M2（master 侧叶：L2 + L3 + FSM + `id` 租约 + 激励序列 PRNG 单源）**：
   - master L3（无 backend）FSM 按 doc22 §5：`Idle`/`WaitReqFire`/`WaitWrData`/`WaitRdResp`/`WaitWrResp`；公开方法 `comb()` / `settle_from_fire()`；**串行**（在途恒 1）；`fire` 取自自家叶 `last_beat().fire`。
   - **生成模式 / 地址序列 / PRNG 只在 master L3 一处**（`ADR-X.29` D29-4；`ADR-X.30` D30-4 单源前提：PRNG **只在许可消费时步进一次**）。
   - 生成器壳侧：`id` 租约池（16 槽 + `id↔handle` 两表；分配者 = 生成器壳）；`beginSelfTxn` 绑定 / 终结响应 `fire` 释放 + `completeRootTxn`；⛔ `id = handle & 0xF`；`max_outstanding` 域 `[1,1]`（16 槽池保留只激活 1）；`permit`/`issued`/`completed` 三信号通道（doc22 §4.1）。
   - 参数面（doc22 §9）：`max_outstanding`/`num_requests`/`max_cycles`/`inject_illegal`/地址·模式·种子键（**U8 已细化，见下**）+ `backend`（对端叶既有）。
3. **M3（业务 extension 承载 + 分层映射 + Packet 层业务无关机械闸）**：
   - 新业务 extension 头落 `include/ext/`：`MemMappedReqExt`（`opcode/size/beat_len/burst/id` + `wstrb`）/ `MemMappedRespExt`（`resp/corrupt/id/last`）；**`addr` 只走 `payload->get_address()`**、**`data` 回 `payload->data`**（保 `TxnBlock.len` 语义）；`response_status` 二值映射写死（`Resp∈{Okay,ExOkay} && !corrupt ⇒ TLM_OK_RESPONSE`，其余 ⇒ `TLM_GENERIC_ERROR_RESPONSE`；本仓 `TLM_OK_RESPONSE = 0`）。
   - 实现纪律：头只 include `tlm_legacy/tlm_stub.hh` + `<cstdint>`；手写 `clone()`/`copy_from()` 用 `override`；`set_extension` 旧指针回收；两端壳构造期注册同一 `type_id`；解码后查 extension 非空；⛔ 不含 `TxnBlock` 8 字段。
   - **新增机械闸**（`scripts/test/` + ctest 注册）：目标 `include/core/packet.hh` + `include/core/tlm_unit_codec.hh` 剥 `//` 与块注释后按 `\b` 匹配闭合词表（`MemMapped|opcode|wstrb|burst|corrupt|RdReq|RdBeat`）；双向载体（合成 fixture 判红 + 仓内现状判绿）。
4. **M4（MemMapped 族 target 壳 + 身份往返 + 「Bundle 不越壳」守卫）**：
   - 新 target 壳（外部面**仅 1 个 `TlmUnitPacketPortTarget`，标签 `req_in`**；响应经**同一 PortPair 反向回程** `req_in->send(rsp)`；⛔ 无 `rsp_out`）；两种 DUT 叶（`MemMappedRamLeaf` / `MemMappedRegBlockLeaf`）均接入。
   - 壳级桥接每拍步骤表（doc22 §3.4 对端壳 7 步 + 生成器壳 5 步）；**跨壳环境侧映射**（每壳 = 自家叶的环境侧；请求侧 `ready` 判定者 = 生成器壳且恒 1）；**壳是本地槽链路唯一桥接驱动者**；两壳主客方向相反。
   - 落点 = 叶侧库 `cpptlm_stream_bundle_leaf`（不进 `cpptlm_core`）⇒ 对 `ADR-X.22` D6 的 **scoped 调整**（本 change 内对 `ADR-X.22` 做**纯 SU append**，按 `ADR-X.27` D27-4 先例：⛔ 无四字段横幅、⛔ 无 §6.1 登记行）；`ModuleFactory::registerModule<ShellT>` + 壳 `.cc` 内自注册 + 幂等 `ensure_*_registered()`（⛔ 不进 `modules_cluster.hh`）；`include/core/param_admission.hh` 登记两壳类型；「Bundle 不越壳」守卫复用 doc19 §3.4 两落点（声明期 Step 4.5 后 + 连接期 Step 7c 兜底）。
5. **M5（两壳 Packet 接线 + 事务层结果判据）**：
   - 生成器壳外部面 = 1 个 canonical `TlmUnitPacketPortInitiator`（`req_out`）；装配只有 **1 条 `connections[]`**（`gen.req_out → peer.req_in`）；canonical pair 自动双边入环图（⛔ 不需 `registerLogicEdge`；`collectExternalPairs` 不再列复用项）。
   - 生成器壳每拍 5 步（doc22 §3.4）：drain 响应 → `decode_external_response` → `handle` **四分支**判定（Late / `isLocalCompleted` / `InLedger` / **Unknown**）→ 写响应暂存 FIFO → 相①写 master 叶环境侧 → `master_leaf->tick()` → 相③读 `last_beat()`（请求 `fire` ⇒ `beginSelfTxn` 先于组包先于 `send`；响应 `fire` ⇒ `completeRootTxn` + 释放 `id`）。
   - 复位角色分工（`ADR-X.25` D25-3）：**生成器壳 = 角色 2**（`cleanupRootLocalTxns()` **先于** `TlmUnit::do_reset`）；**对端壳 = 角色 4**（⛔ 禁 `cleanupRootLocalTxns`/`cleanupRootSubtree`/`completeRootTxn`，只清本地服务槽 / 请求 FIFO / 本地表）。
   - 判据 = **事务层**（响应序列 / 事务结果 / 错误码 / 副作用逐笔相同；⛔ 不逐拍比对）；behavioral ↔ cpphdl 跨模型按 doc22 §10.2（`ADR-X.30` D30-4；复用既有 `params.backend="cpphdl"`，**零新 CppHDL 桥**）。
   - 生产装配入口调用 `ensure_*_registered()`（落点由 change design 锁定；若触及 `src/core/module_factory.cc` 须写入白名单）。

**Out of Scope（明确不做；B 组 backlog 见下）**：

- **M6 跨壳背压 / credit**（U14，前置 backlog 未立项）；多 outstanding 并行在途（首刀 `max_outstanding ∈ [1,1]`，S5 非目标）。
- **多拍（`beat_len>0`）请求/响应拼装**（U2 处置 = 首刀单拍；见下）。
- **master 侧主动背压注入**（U12 处置 = 首刀 `ready` 恒 1；见下）。
- `U9`（typed-slot 命名流 JSON 连接面）· `U10`（多接口聚合）· `U13`（任意 CppHDL DUT 的 master 侧桥）—— 外部 backlog，见下。
- 旧 `TrafficGenTLM` 的弃用/迁移/替代；提升 CEP 证据档位（协议族不同）。
- 不改 `ADR-X.29`/`ADR-X.30` 正文；不改 `ADR-X.20`/`ADR-X.21`/`ADR-X.23`~`ADR-X.28` 正文（唯一例外 = `ADR-X.22` 纯 SU append）；不改 CppHDL 仓；不改冻结 ABI/头（`include/abi/**`、`include/tlm_legacy/gpu/pcie_endpoint_tlm.h`、`include/bundles/pcie_bundles_tlm.hh`、`include/tlm_legacy/gpu/pcie_display_device.hh`）；不新增 `.disabled` 测试；不手写 OpenSpec proposal（归 `rdd-builder` P0）。

## 关键场景

- **S1（M1 · typed-slot 三相与 zero-elastic）**：GIVEN 同壳中间态的 master 叶 + 从侧叶，WHEN 逐拍驱动（含对端 `ready=0` ≥2 拍），THEN 同拍同 `fire`；`valid && !ready` 期间请求侧 `valid`+`payload` 逐字段稳定；恢复 `ready=1` 恰交付一次；相①后 5 组 `valid`/`ready` 全量重写（无残留 `wr_addr.valid`）；一次 `leaf->reset(config)` 后 5 槽/状态无残留。
- **S2（M2 · master FSM 与 PRNG 单源）**：GIVEN 固定 `rng_seed` 与许可序列，WHEN 驱动 FSM，THEN 状态迁移按 doc22 §5；同拍不同时拉起 `rd_req` 与 `wr_addr`；PRNG 只在许可消费时步进一次（未许可/重读拍不步进）；同 seed 两次运行请求序列逐笔相同（golden）；`max_cycles` 从首个 `permit` 下发拍起算，触达 ⇒ fail-loud 抛 `TlmUnitBoundaryError` 且抛前完成清理。
- **S3（M2 · `id` 租约池 / 四分支）**：GIVEN 16 槽 `id` 池与 `id↔handle` 两表，WHEN 请求 `fire` / 终结响应 `fire` / 强制下发已租出未释放 `id` / 迟到响应 / 重复响应 / 孤儿响应，THEN 绑定与释放按 doc22 §4.1；强制下发 ⇒ fail-loud；`Late` ⇒ 排空释放且**不动 `id` 池**（ABA 防）/ `isLocalCompleted` ⇒ fail-loud / `InLedger` 核 `ext.id` 一致才 `completeRootTxn` / `Unknown` ⇒ fail-loud。
- **S4（M3 · 业务 extension round-trip）**：GIVEN 读写各一笔（含 `wstrb`、`id`、`size`/`burst`、`beat_len=0`、`last`），WHEN 经 `encode_external_request` + `MemMappedReqExt` 跨壳并由对端壳/生成器壳解码，THEN 字段逐项保真（`addr` 走 `payload->get_address()`、`data` 走 `payload->data`）；`cmd` 还原（Get⇒CMD_READ / Put*⇒CMD_WRITE）；`response_status` 按二值映射；`clone_for_split` 深拷贝后两侧互不影响；旧指针回收无泄漏。
- **S5（M3 · 机械闸）**：GIVEN 目标两文件与合成 fixture，WHEN 跑机械闸，THEN 仓内现状判绿（0 命中）、含禁词的合成 fixture 判红；注释内出现禁词不误报（剥注释）；ctest 注册可列出并执行。
- **S6（M4 · target 壳 + 守卫）**：GIVEN RAM / RegBlock 两叶与壳化前后同一事务序列，WHEN 比对，THEN 壳化前后 DUT 事务语义一致；「Bundle 不越壳」守卫两落点各自负例均命中；外部面只有 `req_in` 单 Target + 同 pair 反向回程（`req_in->send(rsp)`）；JSON 装配 1 条 `connections[]` 即连通且无环假阳性。
- **S7（M5 · 跨壳端到端事务闭环）**：GIVEN 生成器壳 + 对端壳（`Ram` 与 `RegBlock` 两型号）+ 一条 `connections[]`，WHEN 跑 `num_requests` 笔，THEN 事务层闭环（响应回生成器壳、`handle` 往返一致、`id` 跨壳保真）；同配置两次运行 hash 相同；**⛔ 不逐拍比对**；跨壳 0/1 拍交付下 behavioral 与 cpphdl 事务层结果序列一致（`params.backend="cpphdl"` 复用既有 ON 桥，零新桥）。
- **S8（M5 · 复位与角色分工）**：GIVEN 在途事务 + 复位，WHEN 生成器壳 / 对端壳分别复位，THEN 生成器壳 `cleanupRootLocalTxns()` 先于 `TlmUnit::do_reset`；对端壳不调三个收口 API（只清本地）；不合成 `SlaveErr`、不计 completed；复位后迟到响应按 `Late` 排空不抛；全局 handle 水位不重置；reset cycle 可重入。
- **S9（参数面 / 转发 / 约束）**：GIVEN 壳 `params` 与成员叶，WHEN 加载与越界配置，THEN 壳按 keys 归属拆包转发（成员叶不直接收全量 params）；`window_*` 禁用键抛 `ParamValidationError`；`max_outstanding ∈ [1,1]` 之外 ⇒ `ParamValidationError`；默认地址按 DUT 型号（RAM `[0,1024)` 4B 对齐；RegBlock 只用 RW 偏移 `0x00/0x0C/0x10`）。
- **S10（治理/文档面）**：GIVEN 本 change 的增量 diff，WHEN 跑白名单/文档闸/spec delta 校验，THEN 只落白名单；`tlm-unit-kernel` MODIFIED delta 在线（改 `:20`/`:124` 措辞、保留 `:25` grep 禁令）；`ADR-X.22` 纯 SU append（无四横幅/无 §6.1）；冻结面零 diff；无 TODO/FIXME/`.disabled`。

## Why

1. **用户 2026-12-31 目标**：在 TlmUnit 体系下建立**可复用的流量发生器**（替代不同协议族的旧 `TrafficGenTLM` 方向），并按用户五条裁决**首刀即按跨壳目标形态**落地（壳持身份 + 壳内叶生成；协议字段走业务专属 extension；Packet 层保持业务无关；跨模型只需事务层一致）。
2. **决策已就绪、前置已签批**：`ADR-X.29` / `ADR-X.30` 已 Proposed（oracle → critic 闭环，0 BLOCKER）；`ADR-X.20` 的 SU（唯一性适用范围）、`doc15` §5.1/§5.2 承载范围澄清已落盘；`ADR-X.25`/`ADR-X.26`/`ADR-X.27`/`ADR-X.28` 的叶层与基础设施已归档 ⇒ 本 change 可直接实施 M1~M5。
3. **不做的代价**：没有可复用的 MemMapped 流量发生器 ⇒ 每条 DUT 通路继续手写激励夹具；typed-slot 成对链路、业务 extension 承载、master 侧叶子粒度与 `id` 租约都没有可复用载体；`ADR-X.22` 的 D6 落点偏差继续悬空（须在本 change 内以纯 SU append 收口）。

## What Changes

**允许新增（白名单；文件名由 change design 锁定）**：
- `include/tlm_unit/` 新公共头：`MemMappedMasterLeafBase`（master L2）+ master L3 头（+ 必要的 5 流 Bundle 复用，不新增 Bundle struct 字段）
- `include/tlm_unit/` 两壳类头（生成器壳 / MemMapped 族 target 壳；`TlmUnit` 派生）
- `include/ext/` 业务 extension 头：`MemMappedReqExt` / `MemMappedRespExt`（只 include `tlm_legacy/tlm_stub.hh` + `<cstdint>`）
- `src/tlm_unit/` 对应 `.cc`（master L3 实现、两壳实现 + `ensure_*_registered()`、注册段）
- `test/` 新增测试（typed-slot / master FSM / 业务 extension / 机械闸双向 fixture / target 壳 / 跨壳端到端 / 复位/四分支 / 参数面）
- `scripts/test/` 新增「Packet 层业务无关」机械闸脚本 + ctest 注册
- 允许产物：`openspec/changes/cpptlm-tlm-unit-traffic-generator/**`、`.rddf/plans/cpptlm-tlm-unit-traffic-generator.md`、`.rddf/reviews/cpptlm-tlm-unit-traffic-generator-verify.md`、`.rddf/improvements/cpptlm-tlm-unit-traffic-generator.md`（本文件）

**允许修改（白名单，仅指定部位）**：
- `include/core/param_admission.hh`（两壳类型登记 + 族级白名单键集）
- `src/CMakeLists.txt`（`cpptlm_stream_bundle_leaf` 源列表新增 master L3 + 两壳 `.cc`；如新增 ON 桥零变更 ⇒ 不改 ON 源列表）
- `test/CMakeLists.txt`（新增测试源 / 独立可执行文件 / `add_test` 注册）
- `scripts/README.md`（通用契约闸表登记新机械闸 —— `AGENTS.md` DOC HYGIENE「结构调整 PR 必含 sync `scripts/README.md`」）
- `openspec/changes/<name>/specs/tlm-unit-kernel/spec.md`（`## MODIFIED` delta：`:20` TUK-01 与 `:124` 改写；保留 `:25` grep 禁令）
- `docs/adr/ADR-X.22-tlm-unit-assembly-surface-contract.md`（**仅**纯 SU append，按 `ADR-X.27` D27-4 先例：⛔ 无 `Superseded-By` 四字段横幅、⛔ 无 `docs/adr/README.md` §6.1 登记行、不改正文）
- **M5 装配入口首选方案** = 装配入口本身（新建文件 / 壳自身注册）承载 `ensure_*_registered()` 调用；**默认不扩既有文件**。若设计确实要求改既有调用点（如 `src/core/module_factory.cc`），须在 change design 的精确白名单中显式列入并说明理由。
- ⚠ **白名单粒度**：本文件的目录级清单 = **允许集合**；AC-14 检验的是 **change design 锁定的精确路径白名单**（change 须产出该清单，boundary 由它消费）。

**零 diff（冻结）**：
- `include/abi/**`、`include/tlm_legacy/gpu/pcie_endpoint_tlm.h`、`include/bundles/pcie_bundles_tlm.hh`、`include/tlm_legacy/gpu/pcie_display_device.hh`、`include/core/txn_block.hh`、`include/core/payload_type_registry.hh`
- 既有从侧叶 `include/tlm_unit/mem_mapped_leaf.hh` / `mem_mapped_ram_leaf.*` / `mem_mapped_reg_block_*` / 其桥 `.cc`（`ADR-X.28` D28-6 零 diff 清单）
- `include/core/packet.hh`、`include/core/tlm_unit_codec.hh`（机械闸目标 = 必须零命中）
- `ADR-X.20`/`ADR-X.21`/`ADR-X.23`~`ADR-X.28` 正文、`CppHDL` 仓、`docs/architecture/22-*.md` 正文（决策真源不回写）

**architect 前置产物（已落盘；不属本 change 改动面）**：`ADR-X.29`/`ADR-X.30`（Proposed）· `docs/architecture/22-*.md` · `ADR-X.20` 2026-12-31 SU · `doc15` §5.1/§5.2 澄清 + `## 修订记录` · 索引重生成 · `.rddf/reviews/ADR-X.29.md` / `ADR-X.30.md`。

**未裁项处置（A 组，本 improvement 给出实现细化）**：

| # | 处置（首刀） | 实现细化 |
|---|---|---|
| **U2** 多拍 | **首刀只产单拍**（`beat_len == 0`）；多拍请求 / 多拍响应拼装 = **Out of Scope** | `MemMappedReqExt.beat_len` 字段保留但生成侧恒置 0；非 0 只在**防御性断言**处出现（⛔ 不产生；`inject_illegal` 关闭时不可触发）；重建 `wr_beat` 时 `last` 显式置 1；多拍 = 具名 backlog **`cpptlm-tlm-unit-traffic-generator-multibeat`**（本轮登记 `.rddf/improvement-suggestions.md`；reopen 条件 = 首个真实多拍 DUT 场景） |
| **U8** 键名/默认 | 生成侧地址·模式·种子键**键名/域/默认**见下表（落 `param_admission` 族级白名单） | 见下「U8 键表」 |
| **U12** 背压注入 | **首刀不提供 master 侧背压注入**：① master 叶响应侧 `ready` 恒 1；② 生成器壳相① 写请求侧 3 个 `ready` 恒 1（跨壳无背压）；同壳中间态下游背压由 DUT 叶 FSM 自然产生（仍受 `valid && !ready` 稳定性判据约束） | 不新增背压注入参数；跨壳背压 = `U14` backlog（`cpptlm-tlm-unit-nonzero-latency-backpressure-research`）立项后另案 |

**U8 键表（默认按 DUT 型号；`addr_*` 单位 = 字节）**：

| 键 | 归属 | 域 | 默认 | 越界处置 |
|---|---|---|---|---|
| `addr_base` | master 叶 | uint64，4B 对齐 | RAM `0x0`；RegBlock `0x1000'0000` | 非 4B 对齐 ⇒ `ParamValidationError`；落在对端窗口外 ⇒ **运行期** 对端叶 `Resp::SlaveErr`（刻意保留为负控路径，⛔ 不配置期校验窗口） |
| `addr_span` | master 叶（**仅 RAM 型号**） | 4 的倍数，∈ `[4, 1024]`（**单位 = 字节**） | `1024` | 越界 ⇒ `ParamValidationError`；RegBlock 型号出现该键 ⇒ `ParamValidationError`（**族级白名单内 + 壳按 DUT 型号二次拒绝**） |
| `op_mode` | master 叶 | 词表 `{read, write, mixed}`（逐字） | `mixed` | 其他字面量 ⇒ `ParamValidationError` |
| `rng_seed` | master 叶 | uint64 | `1` | （全域合法） |
| （公共）`max_cycles` | 生成器壳 | ≥ 1 | **`10000`** | `ParamValidationError` |

- 地址序列规则：RAM = `addr_base + 4 * (r % (addr_span/4))`；RegBlock = `addr_base + {0x00, 0x0C, 0x10}[r % 3]`（`read`/`write` 共用同一地址序列——`op_mode` 只决定读写方向，不换地址序列）。
- `mixed` 模式：每次许可消费取 1 次 PRNG 游标，`bit0` 决定读写（`read`/`write` 模式忽略），其余位决定地址索引；**PRNG 算法由 change design 锁定并在测试 golden 固化**；⛔ 不得用 `std::uniform_int_distribution` / `random_device` / 实现定义分布（同 seed 跨编译器一致）；`rng_seed = 0` 与 `UINT64_MAX` 合法；复位后游标回初始（同 seed 重跑同序列）。
- `inject_illegal`（布尔，默认 `false`）：首刀注入类别**闭合词表** = `{out_of_window, misaligned, bad_size, bad_burst, reserved_opcode}`；启用时按**许可消费序** `idx % 5` 轮转取类（⛔ 不消耗 PRNG 游标，与 `rng_seed` 单源解耦）；非法流由对端叶判非法并回 `Resp::SlaveErr`。
- `max_cycles`：触达判据 = 自**首个 `permit` 下发拍**起累计拍数 `>= max_cycles`；`num_requests = 0`（默认，不限笔数）仍由 `max_cycles` 兜底；`num_requests` 达到后停止新 `permit`、排空在途（**优雅 drain**）、不抛错。

**B 组外部 backlog（不在本 change）**：

| # | 事项 | 承接载体 |
|---|---|---|
| **U9** | typed-slot 是否需要可 JSON 装配的命名流连接面（含 `ADR-X.26` 选项 D 复活条件；原 `U11` 并入） | **具名 backlog（本轮 planner 登记）**：`.rddf/improvement-suggestions.md` 的 `cpptlm-tlm-unit-typed-slot-json-connection` 行；触发面 = doc21 §9 Q2 / `V22-18` / `tlm-unit-assembly-surface` spec / Step 7a 假端口改造 |
| **U10** | 多接口聚合模型 | **具名 backlog（本轮 planner 登记）**：`cpptlm-tlm-unit-multi-interface-aggregation` 行 + `ADR-X.27` D27-3 ② 的重开条件（第三个真实多接口组件提案） |
| **U13** | 以**任意** CppHDL DUT 为对端的 master 侧桥 | **具名 backlog（本轮 planner 登记）**：`cpptlm-tlm-unit-arbitrary-cpphdl-dut-master-bridge` 行 + `ADR-X.30` D30-2 的非首刀提案；**跨仓基线义务** = 记录 CppHDL `HEAD` 与 `libcpphdl.a` sha256（`ADR-X.28` D28-8 先例） |
| **U14** | Packet 平面 credit / 跨壳背压 | `cpptlm-tlm-unit-nonzero-latency-backpressure-research`（既有 P3 backlog）= M6 前置 |

## Acceptance

- [ ] **AC-1（M1 · typed-slot 三相链路 · 同壳中间态）**：master L2 类 `MemMappedMasterLeafBase` 自带 5 `FlowSlot` + `LastBeat` + `last_beat()`；同壳中间态三相（comb → 对端 tick → 回填+沿更新）与相位级写者表落地；`valid && !ready` ≥2 拍稳定判据 + 两侧同拍同 `fire` 测试通过（**用测试 TU 内的桩叶**制造 stall —— 真实 `MemMappedRamLeaf` 在读优先 + 串行 FSM 下不保证可造稳定 stall；桩叶不进生产库）；相①全量重写 5 组 `valid`/`ready`（负例：残留 `wr_addr.valid` 不复现）；`leaf->reset(config)` 一次后 5 槽/`last_beat`/状态无残留（L3 覆写清 FSM/PRNG 游标）；`add_child` 只调一次、壳 `do_reset` 不重复 `leaf->reset()`；`unique_ptr` 成员组合（⛔ 不进 `internal_factory` / JSON inline `modules` / `addInstanceForTesting`）；「未开口 `set_stream_adapter` / 未进 `ChStreamAdapterFactory`」复用既有 `ADR-X.26` D26-1 断言（不另造功能测试）。
- [ ] **AC-2（M2 · master FSM）**：FSM 五态按 doc22 §5 实现并在测试覆盖全部迁移；公开方法 `comb()` / `settle_from_fire()` 存在；串行（在途 ≤1）；同拍不同时拉起 `rd_req`/`wr_addr`；`fire` 取自自家叶 `last_beat().fire`；`beginSelfTxn` 内部已 `beginLocalTxn`（⛔ 不重复登记）；master L3 **无 `backend`**（无 `params.backend` 键）。
- [ ] **AC-3（M2 · 激励单源 + U8 键）**：生成模式/地址/PRNG 只在 master L3；PRNG 只在许可消费时步进一次（未许可/重读拍不步进断言）；同 seed 两次运行请求序列逐笔相同；⛔ 无 `std::uniform_int_distribution`/`random_device`（跨编译器 stable）；U8 四键（`addr_base`/`addr_span`/`op_mode`/`rng_seed`）键名/域/默认按表落地（`addr_span` 单位 = 字节；RegBlock 型号出现 `addr_span` ⇒ `ParamValidationError`；`addr_base` 越窗走运行期 `SlaveErr`；`addr_span=4` / `addr_span=1024` / `addr_base=0x3FC` 边界用例）；`max_cycles` 默认 `10000`；`inject_illegal` 闭合五类（`out_of_window`/`misaligned`/`bad_size`/`bad_burst`/`reserved_opcode`，按 `idx % 5` 轮转、不耗 PRNG）。
- [ ] **AC-4（M2 · `id` 租约池 + 并发收窄）**：16 槽 `id` 池 + `id↔handle` 两表；分配者 = 生成器壳；⛔ `id = handle & 0xF`（构造 `handle` 低位恰等于已租 `id` 的输入 ⇒ 断言分配到的 `id ≠ handle & 0xF`）；请求 `fire` 绑定 `beginSelfTxn` handle、终结响应 `fire` 释放 + `completeRootTxn`；强制下发已租出未释放 `id` ⇒ fail-loud；`max_outstanding` 域 `[1,1]`（>1 ⇒ `ParamValidationError`；16 槽池保留但只激活 1）；**运行期饱和节流首刀不可达（`[1,1]` 下）—— 语义不删、不设测试**。
- [ ] **AC-5（M3 · 业务 extension 字段集与保真）**：`MemMappedReqExt`/`MemMappedRespExt` 字段集按 doc22 §10.3；`addr` 只走 `payload->get_address()`（Ext 内无 `addr`）；`data` 回 `payload->data`（Ext 内无 `data`）；`response_status` 二值映射写死（`TLM_OK_RESPONSE = 0`，其余 ⇒ `TLM_GENERIC_ERROR_RESPONSE`）；逐字段跨壳 round-trip（含 `clone_for_split` 深拷贝互不影响）；`set_extension` 旧指针回收（无泄漏测试）；两端壳构造期注册同一 `type_id`（多实例构造复用同 id、不耗尽 256 槽）；解码后查 extension 非空（负例 fail-loud）；⛔ 不含 `TxnBlock` 8 字段；**实现纪律可机判**：头只 include `tlm_stub.hh` + `<cstdint>`、`clone()`/`copy_from()` 带 `override`、`register_type` 返回值被使用（⛔ 硬编码数值 id）。
- [ ] **AC-6（M3 · Packet 层业务无关机械闸）**：`scripts/test/` 新增机械闸 + ctest 注册（可列出并执行）；目标 `include/core/packet.hh` + `include/core/tlm_unit_codec.hh` 剥 `//` 与块注释后 `\b` 匹配闭合词表（`MemMapped|opcode|wstrb|burst|corrupt|RdReq|RdBeat`）；**不剥字符串字面量、大小写敏感**；仓内现状判绿（0 命中）+ 含禁词的合成 fixture 判红 + 仅注释内禁词的 fixture 判绿（双向载体 + 注释负控）。
- [ ] **AC-7（M4 · target 壳 + 两叶 + 守卫）**：MemMapped 族 target 壳（外部面**仅 1 个 `TlmUnitPacketPortTarget`，标签 `req_in`**、响应同 pair 反向回程 `req_in->send(rsp)`、⛔ 无 `rsp_out`）；`MemMappedRamLeaf` / `MemMappedRegBlockLeaf` 两叶接入；壳化前后 DUT 事务语义一致判据；「Bundle 不越壳」守卫两落点负例均命中（声明期 Step 4.5 后 + 连接期 Step 7c 兜底）。
- [ ] **AC-8（M4 · 落点/注册/准入）**：两壳落叶侧库 `cpptlm_stream_bundle_leaf`（不进 `cpptlm_core`，无静态库环）；`ModuleFactory::registerModule<ShellT>` + 壳 `.cc` 内自注册 + **幂等** `ensure_*_registered()`（连续调用两次结果一致、不重复注册；经 `ensure_*_registered()` 的装配测试锁静态库链接可达性；⛔ 不进 `modules_cluster.hh`）；`include/core/param_admission.hh` 登记两壳类型；新类型名**不含 `poc` 子串**；两壳出现在 `--list-types`（`cpptlm_sim` 与 `cpptlm_tests` 两二进制）；`config_type_registration_check.sh` 不红。
- [ ] **AC-9（M5 · 生成器壳 + 装配面）**：生成器壳外部面 = 1 个 canonical `TlmUnitPacketPortInitiator`（`req_out`）；JSON 装配仅 1 条 `connections[]`（`gen.req_out → peer.req_in`）；canonical pair 双边自动入环图（⛔ 不 `registerLogicEdge`）；`collectExternalPairs` 不再列复用项；无环假阳性；canonical 角色错配负例仍按既有 Step 6 报错。
- [ ] **AC-10（M5 · 跨壳端到端事务闭环）**：生成器壳 → Packet → 对端壳 → DUT 叶 → 响应回生成器壳；`handle` 往返一致；`id` 跨壳保真；**事务层**判据（响应 payload / `resp` / `corrupt` / `id` 回显 / 回读序列副作用 / 完成与否；⛔ 不逐拍比对、⛔ 不跨型号）；同配置两次运行 hash 相同；0/1 拍交付下含「响应与请求 `fire` 同拍到达」构造（同拍先建映射后解映射）；`params.backend="cpphdl"` 复用既有 ON 桥、**零新 CppHDL 桥**（Grep 无新桥文件 / 无 `include/ch-verif/` 引用 / `MemMappedDriver` 不引入 TLM 侧 / ON 源列表零变更）；OFF 下 `cpphdl` 仍抛 `ParamValidationError`（既有口径）；跨模型对拍仅事务层（`ADR-X.30` D30-4）。
- [ ] **AC-11（M5 · 复位角色分工 + `handle` 四分支）**：生成器壳 = 角色 2（`cleanupRootLocalTxns()` 先于 `TlmUnit::do_reset`，顺序断言）；对端壳 = 角色 4（负例/静态断言：不调 `cleanupRootLocalTxns`/`cleanupRootSubtree`/`completeRootTxn`，只清本地）；`handle` 四分支测试（Late 排空且不动 `id` 池；`isLocalCompleted` fail-loud；`InLedger` 核 `ext.id` 后 `completeRootTxn`；Unknown fail-loud）；回执异常分支测试（同一 `id` 未终结再次 `completed(id)` ⇒ fail-loud；`completed(id)` 无对应 active 租约 ⇒ fail-loud）；复位后迟到响应不抛；响应暂存 FIFO / 对端壳请求 FIFO 非空时复位后不残留；reset cycle 可重入。
- [ ] **AC-12（M2/M5 · 参数面与转发）**：壳按 keys 归属拆包转发（成员叶不直接收全量 params；测试断言）；`window_*` 禁用键负例抛 `ParamValidationError`；`max_cycles` 起点 = 首个 `permit` 下发拍，触达 fail-loud 抛 `TlmUnitBoundaryError` 且抛前完成清理（停许可 → 清本壳在途根 handle + 排空端口队列；catch 后断言账本/队列/端口队列为空）；`inject_illegal` 负控可用（非法流回 `SlaveErr`、`response_status = TLM_GENERIC_ERROR_RESPONSE`）；`Retry`/`Denied` 不重投 + 释放 `id` + 计错；`SlaveErr`/`DecErr` 同为终结语义（不重投、释放 `id`、计错）；错误计数器名与判据由 change design 锁定。
- [ ] **AC-13（治理 · spec delta + `ADR-X.22` 纯 SU append）**：`openspec/changes/<name>/specs/tlm-unit-kernel/spec.md` 的 `## MODIFIED` delta 在线（TUK-01 `:20` 与 `:124` 改为「唯一**交易事务身份/元数据** extension 载荷」口径；**保留** `:25` 的 grep 禁令）；`docs/adr/ADR-X.22-...md` 仅追加纯 SU（⛔ 无四横幅、⛔ 无 §6.1 登记行、不改正文）。
- [ ] **AC-14（白名单 / 文档闸 / 冻结面）**：增量 diff（`git diff --name-only <base>` + `git ls-files --others --exclude-standard`）只落 **change design 锁定的精确路径白名单**（本文件的目录级清单 = 允许集合）；7 条文档闸全绿：`gen_adr_index.py --write/--check` · `docs_adr_index_check.sh` · `docs_index_consistency_check.sh` · `docs_sync_check.sh --strict` · `agents_md_lint.py --all --strict` · `adr_pointer_resolution_check.py` · `docs_adr_revision_check.sh`（`ADR-X.22` 纯 SU 插入 ⇒ 不触发 `body_changed`，判据 `docs_adr_revision_check.sh:151-155`）；零冻结面 diff；无新增 `TODO`/`FIXME`/`.disabled`；无临时调试残留。
- [ ] **AC-15（U2/U12 首刀口径）**：`MemMappedReqExt.beat_len` 生成侧恒 0（非 0 ⇒ 防御性断言，⛔ 不产生；`inject_illegal` 关闭时不可触发）；重建 `wr_beat` 时 `last` 显式置 1；**两个 ready 对象分别断言**：① master 叶响应侧 `ready` 恒 1；② 生成器壳相① 写请求侧 3 个 `ready` 恒 1；⛔ 无背压注入参数；`inject_illegal` 仍可产生非法流（对照 AC-12）。
- [ ] **AC-16（公共头探针 · V30-5 / `ADR-X.27` D27-4）**：新增公共头两类各自取证 —— **非壳头**（master L2/L3 头、业务 extension 头、接口类头）：① `-std=c++23 -fsyntax-only` 自包含；② `-std=c++23 -M` 依赖闭包不含 `CPPHDL_ROOT`/`/CppHDL/`、不含 `core/module_factory.hh`、不含路径段末尾 `print`；**壳类头**（`TlmUnit` 派生）：**显式豁免** `module_factory.hh`/`print` 两项，仍须过 ① 与「依赖闭包不含任何 CppHDL 路径」。
- [ ] **AC-17（master L3 无 backend + 切档不改请求序列）**：master L3 无 `backend` 概念（无 `params.backend` 键）；同 `rng_seed`/同 params 下 behavioral 与 cpphdl 两轮对端**请求序列逐笔相同**（截在壳侧 `MemMappedReqExt`/`handle` 序列上，事务层判据）。
- [ ] **AC-18（`num_requests` 优雅 drain / `max_cycles` 兜底）**：`num_requests = N` 达到后停止新 `permit`、排空在途、不抛错、不丢响应（事务层计数 = N）；`num_requests = 0`（不限）+ 未传 `max_cycles` ⇒ 采用默认 `10000`（不无限跑）；`max_cycles >=`（含等号）触达 ⇒ fail-loud（见 AC-12）。
- [ ] **AC-19（`id` 分配时机两阶段）**：`id` 在**许可下发拍**分配并随 `permit` 交给 master 叶填入请求的协议 `id`（分配事件可观测）；请求 `fire` 拍绑定 `beginSelfTxn` handle（两阶段分别断言，⛔ 不得延到 `fire` 才分配）；`id = handle & 0xF` 负例见 AC-4。
- [ ] **AC-20（`saved_cmd` / `cmd` 来源）**：`beginSelfTxn` 写出的 `LocalTxn.saved_cmd` 恒为 `CMD_INVALID`（实测/断言）；`cmd` 取自壳 side table / 对端壳 `beginLocalTxn(block, pkt->cmd, ...)`；响应 `encode_external_response(pkt, block, cmd)` 3 参形式还原 `cmd`（`Get⇒CMD_READ` / `Put*⇒CMD_WRITE`）。
- [ ] **AC-21（`last` / 拍数一致性）**：校验方 = **壳侧**；违例（如单拍首刀的 `rd_beat.last == 0` / `wr_resp` 拍数不符）⇒ fail-loud + 按 `ADR-X.25` D25-3 错误路径清理该根子树，⛔ 不得静默截断；多拍响应在首刀被此判据拦（负例可机判）。
- [ ] **AC-22（`ensure_*_registered()` 幂等 + `--list-types`）**：连续调用两次 `ensure_*_registered()` 结果一致且不重复注册；经该函数装配的路径可链接（静态库对象不被丢弃）；两壳出现在 `--list-types`（`cpptlm_sim` 与 `cpptlm_tests` 双二进制）；新类型名不含 `poc` 子串；`config_type_registration_check.sh` 绿。
- [ ] **AC-23（业务 extension 实现纪律可机判）**：见 AC-5 后半；另：两端壳构造期注册同一 `type_id` 且多实例重复构造不耗尽 256 槽（幂等 `register_type` 断言）。
- [ ] **AC-24（V30-3 跨模型硬约束）**：比对窗口 = `num_requests` 笔全完成；窗口内 ⛔ 不得触发 `max_cycles` 中止（触发 ⇒ 判无效）；比对字段清单 = 响应 payload / `resp` / `corrupt` / `id` 回显 / 回读序列副作用 / 完成与否；⛔ 不跨型号比较（仅同设备型号同实例参数）；`RegBlock` SE sideband 属壳内观测量、**首刀跨壳判据不含 SE**。

## V→AC 映射（`ADR-X.29` V29-1~V29-8 · `ADR-X.30` V30-1~V30-6）

| V | 判据要点 | 承接 AC / 说明 |
|---|---|---|
| **V29-1** | 目标形态 = 跨壳双层 | AC-9 / AC-10 / AC-14（ADR 文档形态自证） |
| **V29-2** | 两壳形态与落点 | AC-7 / AC-8 / AC-9 |
| **V29-3** | typed-slot 链路与壳级桥接 | AC-1 / AC-2 / AC-10 / AC-11 / AC-12 |
| **V29-4** | master 叶粒度与方向真源 | AC-1 / AC-2 / AC-17 |
| **V29-5** | 承载分层契约 | AC-5 / AC-6 / AC-23 |
| **V29-6** | identity / `id` / 三分 / 参数面 / 复位 | AC-4 / AC-11 / AC-12 / AC-18 / AC-19 / AC-20 / AC-21 |
| **V29-7** | 里程碑计划 | AC-1~AC-12（M1→M5 纵切；M6 非首刀 = Out of Scope） |
| **V29-8** | 文档形态与闸 | **无实施义务**（Proposed ADR 自证；本 change 的文档闸在 AC-14） |
| **V30-1** | 术语分层（backend 属对端叶） | AC-17 / AC-10 |
| **V30-2** | 无新桥 + 事实更正 | AC-10（零新桥 grep / 无 ch-verif 依赖 / ON 源列表零变更） |
| **V30-3** | 事务层一致 / 无 cycle 对齐 / 前提事实 | AC-10 / AC-17 / AC-24 |
| **V30-4** | 角色互斥 = 构造期私有所有权 | 既有实现保持（`ADR-X.30` D30-3）；本 change 无新动作（AC-10 零新桥 grep 间接覆盖） |
| **V30-5** | OFF/ON 与探针分类 | AC-16 / AC-10 |
| **V30-6** | 文档形态与闸 | **无实施义务**（同 V29-8） |

> **`ADR-X.29` / `ADR-X.30` Metadata「AC 映射：待 planner 立项后回填」的回填**：本表为回填输入；写入 ADR Metadata 属 **architect 文档收口义务**（planner 写集不含 `docs/adr/**`，见「交办」）。

## Capabilities

- **MemMapped 族 master 侧叶子**：`MemMappedMasterLeafBase`（5 `FlowSlot` + `LastBeat` + `last_beat()`）+ master L3（FSM + 激励序列 + PRNG 单源；无 backend）。
- **两个新壳（落叶侧库）**：生成器壳（canonical Initiator `req_out`；`TxnBlock` 身份/账本/`id` 租约池/上界）；MemMapped 族 target 壳（单 Target `req_in` + 同 pair 反向回程；单服务槽准入闸）；壳级桥接每拍步骤表 + 跨壳环境侧映射。
- **业务 extension 承载**：`MemMappedReqExt`/`MemMappedRespExt` 跨壳保真（含深拷贝）；Packet 层保持业务无关（机械闸防复发）。
- **typed-slot 链路 + 同壳中间态验证形态**（M1~M4 验证手段）；跨壳端到端事务闭环（M5）。
- **重置角色分工 / `handle` 四分支 / `id` 租约池**与首刀并发 `[1,1]`。
- **U8 生成侧参数面**（键名/域/默认）+ DUT 型号默认地址策略。
- 复用 CppHDL `params.backend="cpphdl"`（零新桥）与跨模型事务层一致判据。

## Impact

- **影响面**：新增叶侧库源（`cpptlm_stream_bundle_leaf`）/新增公共头/新增 `include/ext/` 头；`param_admission` 登记；测试与 ctest；`ADR-X.22` 纯 SU append；`tlm-unit-kernel` spec delta；新增机械闸脚本。**不改**冻结 ABI / `TxnBlock` / `payload_type_registry` / 既有从侧叶与桥 / `packet.hh` / `tlm_unit_codec.hh`。
- **兼容性**：`cpptlm_stream_bundle_leaf` 既有使用者零回归；OFF 默认构建零 CppHDL 依赖（`cpphdl` 档既有拒绝口径）；ON 下复用既有桥。
- **风险**：新机制面较大（M1~M5 五套机制）⇒ 以里程碑纵切；跨壳无背压 & 首刀 `max_outstanding ∈ [1,1]` 为已知边界；新增 `ext` 类型须注册 `type_id`（⛔ 硬编码）；机械闸词表闭合（禁省略号）。
- **Backlog 承接**：U9/U10/U13/U2 具名 backlog（本轮登记：`cpptlm-tlm-unit-typed-slot-json-connection` / `cpptlm-tlm-unit-multi-interface-aggregation` / `cpptlm-tlm-unit-arbitrary-cpphdl-dut-master-bridge` / `cpptlm-tlm-unit-traffic-generator-multibeat`）；U14 = 既有 `cpptlm-tlm-unit-nonzero-latency-backpressure-research`。明细见范围表。

## 交办 / 治理义务（实施 change 内）

- `docs/adr/ADR-X.22-tlm-unit-assembly-surface-contract.md`：**纯 SU append**（无四字段横幅、无 §6.1）登记 D6 落点 scoped 调整。
- `openspec/changes/<name>/specs/tlm-unit-kernel/spec.md`：`## MODIFIED` delta（`tuk-01` / `tuk-09` 措辞；保留 `:25` grep 禁令）。
- 新增 `scripts/test/` 机械闸 + ctest 注册（登记入白名单 + `scripts/README.md` 闸表）。
- 本 change 不收口 `ADR-X.29`/`ADR-X.30` 的 Status（已 Proposed；实施后回填由 architect 处理）。

**architect 文档收口义务（planner 写集不含 `docs/adr/**` / `docs/architecture/**`，交 architect）**：
- `ADR-X.29` / `ADR-X.30` Metadata 的「**AC 映射**：待 planner 立项后回填」行 → 按上面 `## V→AC 映射` 表回填（ADR 不可改正文 ⇒ 走 `## Status Update` 或 Metadata 行按其规则处理）。
- `docs/architecture/22-tlm-unit-traffic-generator-design.md`：§11 的 `U9`「待登记」与 §13「improvement 尚未起草」在本轮起草后已失真 → 由 architect 做**最小状态更新**（本 change 不修该文件）。

## metis 结论

**metis 2026-12-31 · 1 轮**：P0 × 8 · P1 × 5 · P2 × 7（共 20 条）→ **逐条已处置**（P0/P1 全闭合；P2 已采纳 6 条、1 条交 architect）。

| # | 级别 | 要点（压缩） | 处置 | 落点 |
|---|---|---|---|---|
| 1 | P0 | 缺 **V→AC 映射表**（V29-1~8 / V30-1~6）；ADR Metadata「AC 映射待回填」悬空 | ✅ 新增 `## V→AC 映射` 表（逐 V → AC，V29-8/V30-6 标「无实施义务」）；Metadata 回填登记为 architect 文档收口义务 | `## V→AC 映射` · 交办 |
| 2 | P0 | 缺**公共头探针 AC**（V30-5 / D27-4） | ✅ AC-16（非壳头：两条探针；壳头豁免 `module_factory.hh`/`print` 但仍 `-fsyntax-only` + 无 CppHDL 路径） | AC-16 |
| 3 | P0 | AC-10 的 cpphdl 对拍在 OFF-only CI 不可执行 | ✅ 拆 OFF 可机判（零新桥 grep / 无 ch-verif 依赖 / ON 源列表零变更 / OFF `cpphdl` 抛错 / 事务层字段清单）+ ON 手工证据（显式 `CPPHDL_ROOT` + CppHDL HEAD + `libcpphdl.a` sha256；Skipped ≠ 通过） | AC-10 · AC-24 |
| 4 | P0 | 缺 `last`/拍数一致性 fail-loud AC（doc22 §8） | ✅ AC-21（壳侧校验方；违例 fail-loud + 清根子树；多拍响应被拦） | AC-21 |
| 5 | P0 | U8 键表未闭合（`max_cycles` 默认/触发边界、`addr_span` 单位、RegBlock 拒绝机制、`addr_base` 窗口关系、`op_mode`/`inject_illegal` 词表） | ✅ U8 键表补全（`max_cycles` 默认 `10000`；`addr_span` 单位字节 + 族白名单内壳二次拒绝；`addr_base` 越窗=刻意运行期负控；`op_mode`/`inject_illegal` 闭合词表） | U8 键表 · AC-3 |
| 6 | P0 | 缺三条硬 AC（`num_requests` drain、`id` 分配时机、`saved_cmd`/`cmd`） | ✅ AC-18 / AC-19 / AC-20 | AC-18~20 |
| 7 | P0 | AC-1/AC-15 未标同壳/跨壳 scope + `valid&&!ready` 夹具不可得 | ✅ 标注 scope；AC-1 指定**测试 TU 桩叶**（不进生产库） | AC-1 / AC-15 |
| 8 | P0 | U12 两个 `ready` 对象未分写 + 错字 | ✅ AC-15 两条分别断言（master 响应侧 + 生成器壳相①请求侧）；修「無」→「无」 | AC-15 |
| 9 | P1 | 白名单缺 `scripts/README.md`（新闸登记） | ✅ 列入允许修改 + 交办 | What Changes · 交办 |
| 10 | P1 | 白名单粒度不可机判 + M5 装配入口“视情况” | ✅ 显式：本文件 = 允许集合，AC-14 消费 change design 的**精确路径白名单**；M5 装配入口**首选** = 新文件 / 壳自身（默认不扩既有文件） | What Changes |
| 11 | P1 | 「7 条文档闸」未具名；`docs_adr_revision_check.sh` 对纯 SU 是否放行 | ✅ AC-14 逐条具名 + 引 `docs_adr_revision_check.sh:151-155` 纯 SU 插入判据 | AC-14 |
| 12 | P1 | U2 backlog 非具名（不可检索） | ✅ 具名 backlog `cpptlm-tlm-unit-traffic-generator-multibeat`（本轮登记） | U2 行 · suggestions |
| 13 | P1 | U10/U13 具名载体缺失；U13 缺跨仓基线义务 | ✅ 具名 backlog `cpptlm-tlm-unit-multi-interface-aggregation` / `cpptlm-tlm-unit-arbitrary-cpphdl-dut-master-bridge`；U13 带 CppHDL HEAD + `libcpphdl.a` sha256 义务 | B 组表 · suggestions |
| 14 | P2 | M1~M5/AC 与 ADR/doc22 重复抄写 ⇒ 第二真源风险；交付物 vs 验证手段未分 | ✅ `## 范围` 顶部加「交付物 vs 验证手段」+「契约以 ADR/doc22 为准」声明 | 范围 |
| 15 | P2 | 状态字段自相矛盾（「已回填」vs「待回填」） | ✅ 回填本节后统一 | 本节 |
| 16 | P2 | doc22 §11/§13 冻结漂移（U9 待登记 / improvement 未起草） | ⏸ **交 architect 文档收口义务**（本 change 不修 `docs/architecture/22-*.md`；planner 写集不含） | 交办 |
| 17 | P2 | AC-1 的「未开口 `set_stream_adapter`」应为既有闸非功能 AC | ✅ 改为「复用既有 `ADR-X.26` D26-1 断言，不另造功能测试」 | AC-1 |
| 18 | P2 | 机械闸词表细节（剥字符串？大小写？注释 fixture） | ✅ AC-6：剥注释、**不剥字符串字面量**、大小写敏感、注释负控 fixture | AC-6 |
| 19 | P2 | `--list-types` / `poc` 子串 / `config_type_registration_check` 漏验 | ✅ AC-8 / AC-22 | AC-8 · AC-22 |
| 20 | P2 | 首刀不可达语义（`id` 运行期饱和节流）未声明 | ✅ AC-4 明写「首刀不可达 —— 语义不删、不设测试」 | AC-4 |
