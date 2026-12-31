# ADR-X.29 审稿记录（TlmUnit 流量发生器的形态）

> **审稿对象**：`docs/adr/ADR-X.29-tlm-unit-traffic-generator-form.md` · `docs/architecture/22-tlm-unit-traffic-generator-design.md` · `docs/adr/ADR-X.30-traffic-generator-cpphdl-domain-boundary.md`
> **审稿链**：oracle（对抗式，先行）→ critic（arch 档，冲突与一致性）
> **轮次**：**第 1 批（v0.1~v0.3）** oracle 1 轮 · critic 1 轮 · 未触发复审（critic 0 BLOCKER）；**第 2 批（v0.4~v0.5）** oracle 1 轮 BLOCK（B1~B6 + M1~M7 + L1~L5）→ v0.5 逐条闭合 → critic 1 轮 **REJECT**（1 BLOCKER + 2 SHOULD_FIX + 2 NITS）→ 闭合 → 复审 1 轮 **APPROVE**（0 BLOCKER；见 §3bis）
> **作者**：architect（build agent · architect mode）
> ⚠️ **过期表述注记（保留第 1 批历史原文，不改写历史）**：第 1 批记录中的 `local_peer` / `external_packet` 链路模式互斥、`U11`（跨壳传输契约）与「本批次仅 5 个文件」均为 **第 1 批（v0.3）口径**，已分别被第 2 批取代 —— ① 用户 2026-12-31 裁决「首刀即按目标形态（跨壳）」⇒ 跨壳直接入库、无链路模式互斥（见 `ADR-X.29` D29-1/D29-2）；② `U11` 已并入 `U9`（见 doc22 §11）；③ 第 2 批改动面扩为 7 个文档 + 2 条 ADR 的 SU/澄清（见 §4）。

## 1. 意图检查点记录（`prompts/build.md` §oracle 调用前的意图检查点）

| 项 | 内容 |
|---|---|
| 意图是否已定 | ✅ 用户 2026-12-31 拍板三件事：① 激励源平面 = **双层**（壳持身份 + 壳内叶生成）；② backend 表述 = 「Behavioral/(CppHDL MemMappedDriver) backend」；③ 下一步 = 切 architect 出 ADR + 架构文档、**讨论所有场景**。另加同日裁决：**behavioral 模型与 cpphdl 模型之间不需要 cycle 对齐，只需 packet 事务层一致** |
| 是否存在 ≥2 种合理解读 | ①「backend」一词曾指代三种对象（生成器激励引擎 / 对端响应模型 / master 叶 backend）⇒ 已在 `ADR-X.30` D30-1 逐层澄清，并把重解释显式登记为「用户确认点」（Metadata）；②「CppHDL MemMappedDriver backend」的字面歧义 ⇒ 已落 D30-1（`MemMappedDriver` = CppHDL 域内主端激励 BFM，**非** TLM 叶子 backend）与 D30-2（真正可用的 CppHDL 参与 = 对端叶既有 `params.backend="cpphdl"`） |
| 是否需先问用户 | ❌ 不需 —— 歧义可由**选项枚举**解决（`ADR-X.30` 选项表 A~J + 场景矩阵 S6~S8），且用户 2026-12-31 的追加裁决已直接指定了比较粒度 |
| metis 是否先行 | ✅ **是**：单独 1 轮（未与 oracle 同轮并行），材料含 6 节（隐藏意图 / 歧义 13 条 / AI slop 风险 9 条 / 缺失验收标准 / 边界情况 / 建议修改）。**metis 输出为材料、无判定行**；其中 2 条事实更正已采纳并回写：①「`encode_external_request` **已存在**」⇒ 原稿「缺出向请求编码」的表述作废；②「`TlmUnitPacketPortInitiator` 兼有 `send()` + `recvResp()`」⇒ 缺口改为「壳状态机与多 outstanding 账本」 |
| 审查域 | **其他审查**（路径无 `~/.config/opencode/` 前缀 ⇒ 非治理面） |

## 2. oracle 第 1 轮 —— BLOCK（B1~B8）

**判定**：`BLOCK`（含 8 组 finding，其中 3 组指出本稿的**事实性误读**）

### 2.1 逐条处置

| 组 | 要点（压缩） | 处置 | 落点 |
|---|---|---|---|
| **B1** | ① `backend` 一词在三份文档内指代三种对象（生成器激励引擎 / 对端响应模型 / master 叶 backend）⇒ 三重混置；② **「既有桥方向相反、TLM 叶扮演主端去驱从设备」与代码相反**（实测既有桥槽字段映射与 master→从设备**逐项一致**）；③ B1/B2「等价」口径越界（RAM 与 RegBlock 窗口/语义不等价）；④ 用户原表述被实质改义但未标为需用户确认 | ✅ **全部闭合**。②经实测复核后**作废原稿表述**并写入 Context（`src/tlm_unit/mem_mapped_ram_leaf_cpphdl.cc:219-311` 的读/写字段分工），改为「**不需要新写 CppHDL 桥**」；①改为「backend = 对端叶的模型实现档；生成器侧无 backend」；③加「仅对**同设备型号同实例参数**成立」；④写入 Metadata「用户确认点」 | `ADR-X.29` D29-1/D29-4 · `ADR-X.30` D30-1/D30-2 · doc22 §2/§10.1 |
| **B2** | ① 把叶放进 `internal_factory` 的三条路**全堵死**（C++ 成员叶不在 `getAllInstances()` ⇒ 基类 `TlmUnit::tick()` 不会 tick 它；JSON inline `modules` ⇒ Step 7a 对 TlmUnit 宿主 fail_hard；`addInstanceForTesting` 在 `#ifdef CPPTLM_TESTING` 内）；② 字典序 tick + 事后对拷不满足零弹性单写者相位；③ 复位 API 与 `children_` 递归断裂（`reset_leaf_state`/`reset_backend` 是 protected）；④ 环检测引用过期（X.22 D7 已被 X.25 D25-4 取代） | ✅ **全部闭合**。①改采 `ADR-X.25` D25-1 / `ADR-X.26` D26-6 的 **C++ 成员组合**路线（三条替代路径逐条写明为何堵死）；②改为**三相协议**（master comb → 对端 tick → 回填 + master 沿更新）+ 相位级写者表；③改为一次 `leaf->reset(config)` + `add_child` 一次 + 壳不重复 reset；④环检测改引 `ADR-X.25` D25-4 + `registerLogicEdge` | `ADR-X.29` D29-3 · doc22 §3.1~§3.3/§7 |
| **B3** | ① 两条对端路径无互斥/绑定契约，外部端口职责不明；② 跨壳 S4/S5「已裁」是空壳（缺写聚合时点 / 响应回注 / 字段映射 / 两套 `len` 单位）；③ 仓内没有能接 S4/S5 的现成外部 MemMapped 对端 | ✅ **全部闭合**。①引入**链路模式互斥**（`local_peer` 首刀唯一 / `external_packet` 非本 change），`local_peer` 下外部 Packet 端口**声明但不收发**；②S4/S5 改标「非目标（本 change）」+ 新增 `U11`（跨壳传输契约）；③如实记录「本仓无生产 MemMapped 对端壳」 | `ADR-X.29` D29-1/D29-2 · doc22 §4.3/§11/§12 |
| **B4** | ① `U1`（`handle ↔ id`）不是可推迟项而是 S1 账本收口的硬前置，且候选 `id = handle & 0xF` 违反本稿自身硬约束；② `U8` 把 ADR 该裁的参数契约整体推给 planner；③ fail-loud / 节流 / 不变量三种情形混作一团；④ master L3 **无 FSM 表**；⑤ 对端既有约束（单 outstanding、`len==0` 唯一合法）与 S2/S12 标「已裁」冲突；⑥ `U6`/`U7`/`U4` 非自由项 | ✅ **全部闭合**。①闭合为 **16 槽 `id` 租约池 + 两张表 + 分配者是壳**（并**删除** `id = handle & 0xF` 候选）；②给出**参数面表**（键/域/默认/越界处置）；③三分语义写死（配置期 fail-loud / 运行期节流 / 不变量 fail-loud）；④补 **§5 FSM 表**；⑤首刀只产 `len=0`、写数据阶段串行（`U3` ⇒ 非目标）、S12 改「已裁（部分）」；⑥`Retry`/`Denied` 不重投 + 释放 `id` + 计错、复位不合成 `SlaveErr`、`last`/拍数校验落壳侧 fail-loud | `ADR-X.29` D29-5 · doc22 §4/§5/§8/§9/§12 |
| **B5** | 「同 DUT 双驱动 fail-loud」**无可用检测机制**（BFM 不在 TLM 拓扑内；`params` 白名单跨域看不见；`set_input_value` 不增 `num_srcs()`、不入 `ch-verif` 私有 `binding_registry`）⇒ D30-3 当时为**空话** | ✅ **闭合**。改为**构造期私有所有权**结构性满足（既有 `Impl` PIMPL 自持 `device_`/`simulator_` + 端口从自有 `device_.io()` 绑定 + ⛔ 不提供外部注入共享 DUT 的公开 API）；S7/S8 改标「非目标」；「外部注入 + 跨域互斥检测」登记为跨仓独立议题 | `ADR-X.30` D30-3 · doc22 §12 S7/S8 |
| **B6** | ① `cpptlm_core` ↔ `cpptlm_stream_bundle_leaf` **反向依赖 / 静态库环**；② 「注册 ModuleFactory」未指定 `registerModule` 与防死剥离锚点（`modules_cluster.hh` 被 `chstream_register.hh` 拉入 ⇒ 链接义务扩散）；③ 参数准入文件落在自设禁区；④ D30-4 的 C++23 探针**必然判死壳公共头**（`tlm_unit.hh:29` → `module_factory.hh:23` → `<print>`） | ✅ **全部闭合**。①壳**落叶侧库**并声明为对 `ADR-X.22` D6 的 scoped 调整 + 选项 M 否决理由；②`registerModule` + 叶库内自注册 + 显式 `ensure_*_registered()`（⛔ 不进 `modules_cluster.hh`）；③准入表列入**后续实施 change 白名单**；④探针**按类别分**（壳类头显式豁免 `module_factory.hh`/`print`，仍须过 `-fsyntax-only` + 「无 CppHDL 路径」） | `ADR-X.29` D29-2/V29-1 · `ADR-X.30` D30-5/V30-5 |
| **B7** | 账本与响应 API 的具体误用（`beginSelfTxn` 已内部登记 `beginLocalTxn` ⇒ 重复调用必抛；`RequestGuard::DrainLate` 是**入向请求**守卫不用于响应路径；`completeRootTxn` 对重复响应**静默成功**；复位顺序「1+1 拍」是后端内部概念） | ✅ **全部闭合**。改为固定调用序列：`beginSelfTxn` 后**不得**再手工登记；响应走 `decode_external_response` + `Late` 排空 + 先判 `isLocalCompleted` 再 `completeRootTxn`；复位顺序 = 停许可 → `cleanupRootLocalTxns()` → 清 `id` 表/许可 → `TlmUnit::do_reset` | `ADR-X.29` D29-2/D29-5 · doc22 §4/§7 |
| **B8** | 未裁清单承接载体腐化（`U10` 指向**已归档**的 generalization change；`U9` 无活 backlog ID）与三态口径失真（S7 填「否决」、S3 同时「未裁」+「不支持」；「`ADR-X.30` 未裁」与同批已有决策冲突；「已裁」是否等于已签发未说明） | ✅ **全部闭合**。状态列只取三态；`U10` 改指 `ADR-X.27` D27-3 ② 重开条件；`U9` 标「待登记 backlog」并写明登记义务；删除矛盾句；§12 注明「已裁 = 本提案决策文本已定，不代表 ADR 已完成 user Accept」；U 表改分 **A 组（须实现细化）/ B 组（外部 backlog）** | doc22 §11/§12 · `ADR-X.29` D29-6 |

### 2.2 oracle 建议采纳而未在 B 组列出的项

- **B′ 拓扑**（master L3 持 `MemMappedMasterBackend` 包装既有从侧 L3）—— **未采纳其包装形态**，改采更小的等价方案：master L3 **无 backend**，对端叶复用既有 `params.backend`（B1/B2 落在对端叶）⇒ 直接满足 oracle 的「激励序列永远在 master L3」与「不新写 CppHDL 桥」两项要求。
- **D26-8(d)④ / `>64-bit` 出处错引**（`ADR-X.30` v0.1 引 `ADR-X.26` D26-8(d)④）→ 改引 `ADR-X.27` D27-3 ④。
- **`ADR-X.27` D27-3 vs `ADR-X.26` D26-8(d) 编号混引** → 逐处校正。
- **省略号路径**（`docs/architecture/22-…`）→ 全部改为全路径 + 节号（避免 `adr_pointer_resolution_check.py` 静默豁免）。
- **`Parent` 前缀缺失** → 补 `docs/architecture/`。
- **`ADR-X.30` 范围外误锁同批兄弟草稿 `ADR-X.29`** → 改为「不改 `ADR-X.26`~`ADR-X.28` 既有正文；与 `ADR-X.29` 同批起草可对齐互引」。

## 2bis. oracle 第 2 轮（v0.4）—— BLOCK（B1~B6 + M1~M7 + L1~L5）

**判定**：`BLOCK`（6 组阻塞项 + 7 中项 + 5 轻项）。触发原因：用户 2026-12-31 追加「首刀即按目标形态（跨壳）」等 5 条裁决后结构性改写 v0.4，重新走 oracle → critic。

### 2bis.1 阻塞项处置（v0.5 闭合）

| 组 | 要点（压缩） | 处置（v0.5） | 落点 |
|---|---|---|---|
| **B1** | 对端壳 v0.4 的「`TlmUnitPacketPortTarget` + `TlmUnitPacketPortInitiator`(rsp_out)」**接不成对**：Step 6 强制 `src` 须 Initiator / `dst` 须 Target（`src/core/module_factory.cc:1487,1564`），`SimplePort` 只能绑 1 个 `PortPair` ⇒ `rsp_out` 恒未绑定 ⇒ 必抛 | ✅ **闭合**。对端壳外部面改为**仅 1 个 Target（`req_in`）**，响应经同一 PortPair 反向回程（`req_in->send(rsp)`）；生成器壳 = 1 canonical Initiator（`req_out`）⇒ **仅 1 条 `connections[]`**：`gen.req_out → peer.req_in`；canonical pair 自动双边入环图 ⇒ ⛔ 不需 `registerLogicEdge`；`collectExternalPairs` 不再列「复用项」；删「与 `TlmUnitPacketShell` 同形」与 `rsp_out`。先例 `test/test_tlm_unit_json_assembly.cc:2121-2155`（`ADR-X.25` V25-3）+ `TlmUnitPacketPortTarget::send`（`include/core/tlm_unit_packet_port.hh:207-223`） | ADR-X.29 D29-2 / V29-2 · doc22 §1/§3.3/§4.3 |
| **B2** | 缺**壳级桥接责任方与每拍步骤**（两壳何时组包/解包/写槽/回读），且相① 未要求**全量重写** `valid`/`ready` | ✅ **闭合**。新增 **D29-5 壳级桥接契约**：生成器壳 7 步 / 对端壳 7 步固定步骤表；「壳是本地槽链路的唯一桥接驱动者，两壳主客方向相反」；相① 全量重写 5 组 `valid`/`ready`；`beginSelfTxn` **先于** `send` | ADR-X.29 D29-5 / V29-3 · doc22 §3.2/§3.4 |
| **B3** | 字段集：`len` 同名异义（`TxnBlock.len` = payload 有效字节数 vs MemMapped `len` = 拍数−1）；`addr` 双真源；`data` 放进扩展与 `TxnBlock.len` 语义冲突；`last` 缺失 ⇒ 对端壳重建 `wr_beat` 默认 `ch_bool`=false ⇒ 写 100% 卡死；`response_status` 映射未写死 | ✅ **闭合**。拍数字段改名 **`beat_len`**；`addr` 只走 `payload->get_address()`；`data` 回 `payload->data`；`wstrb` 留 ReqExt；`last` 补进 RespExt 且对端壳重建 `wr_beat` 时**显式置 1**；`response_status` 二值映射写死（`Resp∈{Okay,ExOkay} && !corrupt ⇒ TLM_OK_RESPONSE`，其余 ⇒ `TLM_GENERIC_ERROR_RESPONSE`；本仓 `TLM_OK_RESPONSE = 0`）⇒ **U4 闭合** | ADR-X.29 D29-7 / V29-5 · doc22 §8/§10.3 |
| **B4** | 首刀并发口径与 master FSM 串行不一致（`max_outstanding` 域 [1,16] 却宣称多 outstanding；FSM 串行 ⇒ 在途恒 1 ⇒ S5「已裁」空壳） | ✅ **闭合**。`max_outstanding` 域收窄 `[1,1]`（16 槽池保留但只激活 1）；S5 → 非目标（首刀多笔并行在途）；S12 → 由对端壳**单服务槽**准入闸 + 串行 FSM 共同保证 ≤1 | ADR-X.29 D29-5/D29-6 / V29-6 · doc22 §3.4/§5/§9/§12 |
| **B5** | 复位角色分工缺失 + §4.2 与 §7 矛盾（对端壳误用 `cleanupRootLocalTxns` 会删上游拥有的全局账本条目）+ ABA 风险（迟到响应按 id 释放可能释放已重新租出的 id） | ✅ **闭合**。生成器壳 = 角色 2（`cleanupRootLocalTxns()` **先于** `TlmUnit::do_reset` —— 后者末尾 `clearLocalTxns()` 清墓碑 ⇒ 迟到响应无法用 `isLocalCompleted` 拦）；对端壳 = 角色 4（⛔ 禁 `cleanupRootLocalTxns` / `cleanupRootSubtree` / `completeRootTxn`，只清本地服务槽 / FIFO / 本地表）；响应判定用 **`handle` 三态**（`Late` ⇒ 排空释放、**不动 `id` 租约池**；`isLocalCompleted` ⇒ fail-loud；`InLedger` 且 active ⇒ 核 `ext.id` 与 `handle→id` 映射一致才 `completeRootTxn`） | ADR-X.29 D29-6 / V29-6 · doc22 §4.2/§7 |
| **B6** | 范围外把「不改 `ADR-X.20`」写死 ⇒ 与「唯一性适用范围需限定」矛盾；缺 `tlm-unit-kernel` main spec MODIFIED delta 义务；`ADR-X.22` D6 登记被写成四字段横幅 + §6.1（混搭体例） | ✅ **闭合**。范围外改为「不改 `ADR-X.20` 与 `ADR-X.21`~`ADR-X.28` 既有正文，但**允许**向 `ADR-X.20` append 一条 `## Status Update`」（本轮已 append）；实施白名单补 `openspec/changes/<name>/specs/tlm-unit-kernel/spec.md` 的 `## MODIFIED` delta（TUK-01 `:20` / `:124` 改「唯一**交易事务身份/元数据** extension 载荷」，**保留** `:25` grep 禁令）；`ADR-X.22` 登记改为**纯 SU append**（按 `ADR-X.27` D27-4 先例，无四横幅、无 §6.1） | ADR-X.29 Metadata/范围外/V29-8 · ADR-X.20 `## Status Update` · doc15 `## 修订记录` |

### 2bis.2 中项（M）处置

| # | 要点（压缩） | 处置 | 落点 |
|---|---|---|---|
| M1 | 参数转发机制未写（成员叶永不直接收全量 `params`；`window_*` 禁用键） | ✅ 壳按 keys 归属拆包转发（`dut_leaf->set_config({{\"backend\",kind}})` / `master_leaf->set_config(master_params)`）；`window_*` 禁用键 ⇒ 壳不得透传；默认地址按 DUT 型号 | ADR-X.29 D29-6 · doc22 §9 |
| M2 | 不变量判据措辞应为「**强制下发已租出未释放的 `id`**」 | ✅ 三处统一（D29-6 三分语义 / M2 验收点 / S11） | ADR-X.29 D29-6/D29-8 · doc22 §12 S11 |
| M3 | 防复发机械闸正则须**闭合**（剥注释 + `\\b` + 完整词表，禁省略号）+ 落点 + 双向载体 | ✅ 写入 D29-7 / doc22 §10.3 / 实施白名单（`scripts/test/` + ctest 注册；合成 fixture 判红 + 仓内现状判绿） | ADR-X.29 D29-7 / V29-5 |
| M4 | `max_cycles` 计时起点缺失 + 触达动作未二值化 | ✅ 起点 = **首个许可下发拍**；触达 ⇒ fail-loud 抛 `TlmUnitBoundaryError`，**抛前**完成清理（停许可 → 清本壳在途根 handle + 排空端口队列）；S9 拆 S9a/S9b | ADR-X.29 D29-6 · doc22 §9/§12 |
| M5 | master L2 载体与 reset 钩子归属未写 | ✅ `MemMappedMasterLeafBase` 自带 5 `FlowSlot` + `LastBeat` + `last_beat()`；L2 覆写 `reset_leaf_state()` 清 5 槽/`last_beat`；L3 清 FSM（回 `Idle`）/ PRNG 游标 | ADR-X.29 D29-4 / V29-4 · doc22 §5/§7 |
| M6 | `beginSelfTxn` 的 `saved_cmd` 恒 `CMD_INVALID` 未提示 | ✅ 写入 D29-6 + doc22 §4：`cmd` 取自壳 side table / 对端壳 `beginLocalTxn(block, pkt->cmd, ...)` | ADR-X.29 D29-6 · doc22 §4 |
| M7 | `ADR-X.22` 后续登记体例与白名单落点 | ✅ 纯 SU append（无四横幅/无 §6.1）+ 白名单落点写明（spec delta / 机械闸 / 业务 extension 头） | ADR-X.29 Metadata · doc22 §10.3 |

### 2bis.3 轻项（L）处置

- **L1** `docs/architecture/README.md:60` 登记行与 doc22 §11/§12 对齐（`U4` 已闭合、`U11` 删除并入 `U9`、矩阵尾号不固化）— ✅。
- **L2** 「选项 M」→「**选项 H**」（D29-2 scoped 调整的否决理由序号）— ✅。
- **L3** 删 M1 验收点的「复位 1+1 无残留」→「复位后槽/状态无残留（一次 `leaf->reset(config)`）」— ✅。
- **L4** V29-5 / V29-6 / V29-7 标对应 D 号（D29-7 / D29-6 / D29-8）+ M2 判据措辞 — ✅。
- **L5** doc22 边界规则引用改 `ADR-X.26` D26-3 / D26-6 + D29-3 补「D26-5 禁令属首刀夹具上下文」— ✅。

## 3. critic 第 1 轮 —— APPROVE_WITH_CONDITIONS（0 BLOCKER）

**判定**：`APPROVE_WITH_CONDITIONS` · `mergeable: yes` · `scope_exceeded: false`（3 SHOULD_FIX · 4 NITS）

### 3.1 SHOULD_FIX 处置

| # | 要点 | 处置 | 落点 |
|---|---|---|---|
| SF-1 | **doc22 §4 响应侧固定序列的平面归属缺口** —— 该序列整段以 Packet 面词汇写成，但首刀 `local_peer` 流量全在 Bundle 平面、外部 Packet 端口「声明但不收发」⇒ 该序列**首刀恒空转**；而壳在 `local_peer` 下真正观察终结的位置全文未写、且不在 §11 任何 U 项里 | ✅ 闭合。§4 拆为 **§4.1 壳 ↔ master 叶的许可/回执通道**（`permit` / `issued` / `completed` 三信号，承载身份绑定与事务终结）+ **§4.2 Bundle 面重复/错配 fail-loud**（引用基类 completed 墓碑机制）+ **§4.3 Packet 面响应序列（适用范围 = `external_packet` ⇒ 本期不实现，承载体 `U11`）** | doc22 §4.1~§4.3 |
| SF-2 | **U 编号「闭合/未裁」标签跨文档不一致** —— `ADR-X.29` D29-6 把 `U3` 列为「不裁」，doc22 §11 列「已闭合」；D29-5 称「闭合原 `U8`」，doc22 §11 列 A 组未裁 | ✅ 闭合。doc22 §11「已闭合」行加注「**相对 `ADR-X.29` D29-6 清单的首刀收窄** —— 该清单按『本文不裁』列出，本节按『首刀已定』列出，两者是同一批项的不同切面」；同时在 `ADR-X.29` D29-6 补「`U3`/`U8` 的首刀裁决见 doc22 §5/§9」 | `ADR-X.29` D29-6 · doc22 §11 |
| SF-3 | **D29-2 scoped 调整缺双向登记** —— 现只有 `ADR-X.29` 单侧声明偏离 `ADR-X.22` D6；按 `ADR-X.27`→`ADR-X.28` 先例应向 `ADR-X.22` append SU 登记 | ⏸ **按 critic 给出的第二个选项落地**（critic 原文：「在两篇 ADR 签发时（**或实施 change 内**）」）：Tier 2 追加 SU 需 oracle + critic 双审 + 四字段横幅 + 修订记录 + §6.1 登记，超出本轮审稿预算 ⇒ **登记为后续实施 change 的义务**（`ADR-X.29` Metadata「后续实施 change 预期允许修改的既有文件」条目已列明 `ADR-X.22` 的 append 形态 + §6.1 登记行 + `ADR-GOV-01` Tier 2 流程），本 ADR 文档批次不追加 | `ADR-X.29` Metadata · 见 §5 backlog |

### 3.2 NITS 处置（全部采纳）

| # | 要点 | 处置 |
|---|---|---|
| N-1 | `docs/architecture/README.md` 登记行写「未裁决清单 U1~U10」，两端都不准 | ✅ 改为「未裁决清单 A/B 两组（开放 U2/U4/U8/U12 与 U9~U11/U13，已闭合 U1/U3/U5/U6/U7）」 |
| N-2 | doc22 双重否定致句意含混（疑为「也不会查不到」） | ✅ 改为「对端同拍回响应时**也**查得到映射」 |
| N-3 | `ADR-X.29` Metadata 白名单行「或叶库内自注册入口（三选一，按 D29-2）」—— D29-2 已裁单一答案 | ✅ 改为「叶库内自注册入口（按 D29-2）」 |
| N-4 | `ADR-X.29` D29-3「允许的**唯一**合法路线」字面略过读 D26-6（D26-6 给了两条未来路线） | ✅ 加限定「（本批次零 core 改动 scope 内）」，并写明另一条路线须先做 core 改动与 `ADR-X.22` D6 协调 |

### 3.3 critic 验证建议的取证结果

| 建议 | 结果 |
|---|---|
| 跑全套文档闸（7 条） | ✅ 全绿（见 §4） |
| 「48 文件 / 237 处」旧件引用计数 | ⚠️ **critic 指出命令与数字不匹配**（原引用命令未带扩展名过滤 ⇒ 实得 244/58，含 4 个 `__pycache__` 二进制命中）⇒ ✅ 已改为带 `--include` 过滤的命令（`*.cc`/`*.hh`/`*.h`/`*.py`/`*.json` ⇒ **237 处 / 48 文件**），`ADR-X.29` Context 与 doc22 §12 S14 同步 |
| doc22 §3.3 引 `mem_mapped_ram_leaf.cc:41` 读优先公式行号 | ✅ 对码成立（`:40` = `rd_req_slot().ready = idle`；`:41` = `wr_addr_slot().ready = idle && !rd_req_valid; // 读优先`） |
| V25-3「未连接端口不 `send` 即不触发未绑定异常」 | ⏸ 属实施期实证项（本文已引 `ADR-X.25` V25-3 口径），本轮不可执行 |
| 跨仓 spot check `ch_verif_mem_mapped.h` `:292-323 / :742-779 / :807-888` | ✅ **已取证**（支撑 `ADR-X.30` D30-1 选项 C 的否决理由）：`:292-300` `submit_read` 入 `read_queue_` 并返回 ticket；`:742-750` 引脚驱动发生在其后且带 `if (!slot.req_accepted)` 判据；`:807-815` 严格顺序 `req_accepted` + `id` 回显校验 |

## 3bis. critic 第 2 批（v0.5）—— 第 1 轮 REJECT → 闭合 → 复审 APPROVE

**第 1 轮判定**：`REJECT` · `mergeable: no` · `scope_exceeded: false`（1 BLOCKER + 2 SHOULD_FIX + 2 NITS）

| 项 | 要点（压缩） | 处置 | 落点 |
|---|---|---|---|
| **BLOCKER-1** | **typed-slot 三相只以同壳叶对词汇写成，而首刀交付形态 = 跨壳（D29-1）⇒ 目标形态下请求侧握手语义无定义**（实施方无法判 master FSM `WaitReqFire` 退出条件）：① 三相②「对端 `tick()`」在跨壳下不可由生成器壳执行，三相①③的「对端叶对应槽」/`peer->last_beat()` 目标形态下壳内不存在；② 请求侧 `ready`/`fire` 无载体（Packet 面无逐拍 ack）；③ 零弹性「两侧同拍同 `fire`」与 0/1 拍交付自相矛盾；④ doc22 §4.1 `issued`「本拍请求已 fire」与步骤表顺序冲突 | ✅ **闭合**。D29-3 新增「适用范围（v0.5 收窄）」：信号槽三相 / `peer->last_beat()` /「两侧同拍同 `fire`」**仅适用于同壳中间态**（M1~M4）；D29-5 新增「跨壳环境侧映射（目标形态）」——每壳 = **自家叶的环境侧**（逐槽写入字段分工与 D29-4 方向表吻合）；**请求侧 `ready` 判定者 = 生成器壳（恒 1；无背压 ⇒ 无 stall）**；**FSM 的 `fire` 一律取自各自叶的 `last_beat().fire`**；`issued` 重定义为**壳接受语义**（非对端接受），同拍 `beginSelfTxn → 组包 → send`；生成器壳步骤表改为 **5 步**（每步读写对象均在**本壳内**可解析）；补跨壳时序（映射先于响应可处理） | ADR-X.29 D29-3 / D29-5 / V29-3 · doc22 §3.2/§3.3/§3.4/§4.1/§5 |
| **SF-1** | Metadata 多轮 BLOCK/APPROVE 流水写进 ADR 正文，应收敛为「审稿记录」指针 | ✅ 两篇 ADR 删「审稿轮次」行（见 `.rddf/reviews`） | ADR-X.29/ADR-X.30 Metadata |
| **SF-2** | 「响应判定 `handle` 三态（`classify_handle`）」命名与枚举双重失真：`classify_handle` 三值 = `InLedger/Late/Unknown`；遗漏 `Unknown ⇒ fail-loud` | ✅ 改「**四分支**（`classify_handle` 三值 + `isLocalCompleted` 预检）」，补 `Unknown ⇒ fail-loud`；V29-6 / doc22 §4.2 同步（`decode_external_response` 实码 `tlm_unit_codec.hh:180-183` 已判 Unknown） | ADR-X.29 D29-6/V29-6 · doc22 §4.2/§4.3 |
| **NIT-1** | 步骤表未列 `permit` 交付步骤 | ✅ 补「`permit` 交付并入生成器壳相①（步骤 2）；`max_cycles` 计时起点 = 首个 `permit` 下发拍」 | ADR-X.29 D29-5 · doc22 §3.4 |
| **NIT-2** | 两处残留同壳词汇未标 scope（`max_cycles`「对端永不 ready 兜底」；「壳内 backpressure 真实（对端 ready 由其 FSM 决定）」） | ✅ 均标注同壳中间态 + 跨壳等价症状 = 响应永不 `fire`（处置 S9b） | ADR-X.29 D29-6 · doc22 §6 |

**复审判定**（继承第 2 批第 1 轮 arch 档）：`APPROVE` · `mergeable: yes` · `scope_exceeded: false`（0 BLOCKER / 0 SHOULD_FIX；NIT 已闭合）。复审逐断点实读核对：scope 收窄与环境侧映射未引入新载体矛盾；与 D29-1「跨壳无背压」、doc22 §4.1 结算顺序、`ADR-X.25` D25-6 一致；`Unknown` 分支与实码一致；本轮新增 diff 未发现新 BLOCKER、未回归既有已签批契约面。

## 4. 机械闸取证（收口时实跑，全绿）

```
python3 scripts/docs/gen_adr_index.py --write      ⇒ ✓ 已重写生成区间: 67 份 ADR
python3 scripts/docs/gen_adr_index.py --check      ⇒ ✓ 已同步（rc=0）
bash scripts/test/docs_adr_index_check.sh          ⇒ ✓ 判据①逐系列计数(4 系列/合计 67) ②逐份状态(67 份) ③生成器 --check rc=0
bash scripts/test/docs_index_consistency_check.sh   ⇒ ✓ 覆盖(13 目录顶层 .md 全登记) 链接可达 状态符号(23 份)
bash scripts/test/docs_sync_check.sh --strict      ⇒ ✓ 所有路径引用都有效 / AGENTS.md 结构·体量·行长合规
python3 scripts/test/agents_md_lint.py --all --strict ⇒ ✓
python3 scripts/test/adr_pointer_resolution_check.py ⇒ ✓ 全部 ADR 指针已解析
bash scripts/test/docs_adr_revision_check.sh       ⇒ ✓ 27 份 ADR-X* 通过（0 违规）
```

**改动面核对（第 2 批 · v0.5）**：`docs/adr/ADR-X.29-*.md`（新增）· `docs/adr/ADR-X.30-*.md`（新增）· `docs/architecture/22-*.md`（新增）· `docs/architecture/15-tlm-unit-architecture.md`（§5.1/§5.2 承载范围澄清 + `## 修订记录` 4 处修正）· `docs/adr/ADR-X.20-tlm-unit-transaction-kernel.md`（纯 `## Status Update` append，+6 行）· `docs/adr/README.md`（生成区间重生成）· `docs/architecture/README.md`（doc22 登记行）· `.rddf/reviews/ADR-X.29.md` / `ADR-X.30.md`（本记录）⇒ 与 Metadata「范围外（本 ADR 文档批次）」一致（第 1 批为 4 文件，见 §3 历史记录）。
**行数**：ADR-X.29 250 / ADR-X.30 138 / doc22 305（ADR ≤ 250 满足 V29-8）。

## 5. 未决 / backlog（交后续）

| # | 事项 | 承接 |
|---|---|---|
| B-1 | 向 `ADR-X.22` append 一条 `## Status Update`（**纯 SU append**，按 `ADR-X.27` D27-4 先例：无四字段横幅、无 §6.1），登记「D6 落点条款被 `ADR-X.29` D29-2 scoped 调整」 | 后续实施 change（白名单已列） |
| B-2 | `U9`（typed-slot 命名流连接面 JSON 装配化）须在 `.rddf/improvement-suggestions.md` 登记具名 backlog 后才算活载体（`U11` 已并入 `U9`） | planner 起草 improvement 时登记（本轮 architect 写集不含该文件） |
| B-3 | `U9` 外部 backlog 自身 + `U13`（任意 CppHDL DUT 的 master 侧桥）| 各自另立 ADR / 适用时登记 backlog |
| B-4 | 旧 `TrafficGenTLM` 去留（弃用 / 迁移 / 并存）| 独立决策 |
| B-5 | 旧件 `req.data.write(0)` 的修复（CEP 证据档位）| 独立 change |
| B-6 | 已知既有漂移（**不在本轮范围**）：`docs/adr/ADR-X-SUMMARY.md` 已滞后 `ADR-X.26`~`ADR-X.28`；`docs/README.md` §3.1 的份数 cell 与实际 ADR 份数漂移 | 登记为 backlog，**本次不趁机清理** |
| B-7 | OpenSpec main spec delta 义务（后续实施 change）：`openspec/changes/<name>/specs/tlm-unit-kernel/spec.md` 的 `## MODIFIED` delta（`:20` TUK-01 与 `:124` 改「唯一交易事务身份/元数据 extension 载荷」，保留 `:25` grep 禁令） | 后续实施 change（`ADR-X.29` Metadata 白名单已列） |
| B-8 | 新增 Packet 层业务无关机械闸（`scripts/test/` + ctest 注册；闭合正则 + 双向 fixture） | 后续实施 change（`ADR-X.29` D29-7 / Metadata 已列） |

## 6. 结论

- **ADR-X.29**：`Status` 由起草中转 **Proposed**（决策已作出、待实施 / 待立项）；关联 change 仍用 `backlog: cpptlm-tlm-unit-traffic-generator` 占位，立项后由 planner 回填 openspec 路径与 AC 映射（AC 映射行注明「V29-1~V29-8 为决策前瞻判据，feature 级 AC 落 improvement 草稿」）。
- **ADR-X.30**：同批签发（`Status` **Proposed**）；`MemMappedDriver` 身份裁决与**用户 2026-12-31「无需 cycle 对齐、事务层一致」裁决**落在 D30-4 与 doc22 §10.2。
- **第 2 批评审**：oracle 1 轮 BLOCK → 逐条闭合；critic 1 轮 REJECT（1 BLOCKER）→ 闭合 → 复审 1 轮 **APPROVE**；NITS 2 条已闭合。
