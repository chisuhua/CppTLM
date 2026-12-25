# ADR-X.25: TlmUnit 通用逻辑/IP 模块基础设施（端口/事务运行时/层次拓扑契约）

## Status

2026-12-19 · v0.5（用户指定 oracle+metis+critic 审查：oracle 3 BLOCKER + critic 2 BLOCKER 已修，critic 闭合复审 APPROVE_WITH_CONDITIONS · 0 BLOCKER；审稿报告 `.rddf/reviews/ADR-X.25.md`）· 关联 change 已立项并实施（6 change）· 2026-12-22 user D2 裁决转 Accepted（见 `## Status Update`）— Accepted

## Metadata

- **Author**: architect（build agent · architect mode）
- **Parent**: `docs/architecture/15-tlm-unit-architecture.md` · `docs/architecture/16-tlm-unit-subtopology-system-design.md` · `docs/architecture/20-tlm-unit-design-container-infrastructure.md`（详细契约正文）· `ADR-X.20`（事务内核）· `ADR-X.21`（Packet 平面）· `ADR-X.22`（装配面）· `ADR-X.18`（转发/方向）· `ADR-X.24`（装配域 `AssemblyContext`）
- **关联 change**: `cpptlm-tlm-unit-general-resolver`（#1 · V25-2/V25-3/V25-7 解析器）· `cpptlm-tlm-unit-root-cycle-detection`（#2 · V25-7 环检测）· `cpptlm-tlm-unit-txn-runtime`（#3 · V25-4/V25-5/V25-6/V25-10）· `cpptlm-tlm-unit-blueprint-base`（#4 · V25-8）· `cpptlm-tlm-unit-typical-modules`（#5 · V25-1/V25-11~V25-15）· `cpptlm-tlm-unit-e2e-scenarios`（#6 · V25-16~V25-18/V25-9/V25-10 门禁）；拆分规格 `.rddf/roadmap/tlm-unit-general-infrastructure-change-split.md`
- **AC 映射**: 见下表 `### AC 映射（V25-1~V25-18 → change AC）` 与 .rddf/reviews/cpptlm-tlm-unit-general-infrastructure-v25-mapping.md（逐条测试载体 + 变异证据）
- **审稿记录**: `.rddf/reviews/ADR-X.25.md`（oracle → critic；审查者只读，由 architect 誊写）
- **序号说明**: `ADR-X.1`~`ADR-X.24` 已占；本文取 **X.25**
- **范围外**: 非零 latency/背压/timing 调度（v1 明确不支持，后续另立调研/ADR）；JSON 声明端口（违背 `ADR-X.22` D1 类型级单真源）；通用内部 Bundle 拓扑 DSL（内部逻辑由 TlmUnit 子类 C++ 自由组合）；生产运行期 watchdog（登记 backlog/后续）

---

## Context（背景与问题）

### 事实基础（读码/文档，2026-12-19）

| # | 事实 | 位置 |
|---|---|---|
| F-1 | `TlmUnit` 是容器+节点基类，可包含子 `TlmUnit` / `ChStreamModuleBase`；外部只暴露 Packet，Bundle 不出 TlmUnit | `include/core/tlm_unit.hh`；doc15 §3.2/§4 |
| F-2 | 外部 Packet 端口由子类构造期 `mirrorExisting*Port` 注册，JSON 经 `connections[]` + `instance.port` 引用；TlmUnit 自身端口校验为 `TlmUnitPacketPortInitiator/Target` | `include/core/tlm_unit_packet_port.hh`；`src/core/module_factory.cc` |
| F-3 | `TlmUnitPacketPortInitiator/Target` 是 `MasterPort`/`SlavePort` 薄子类；物理 pair 双向可承载请求/响应，但既有示例采用 `req_in`（Target）+ `rsp_out`（Initiator(Response)）分端口；且仓内既有 JSON 测试**尚未跑通** canonical `Initiator↔Target` pair 的同 pair 反向响应回程 | `include/core/tlm_unit_packet_port.hh`；`test/test_tlm_unit_packet_plane.cc`；`test/test_tlm_unit_json_assembly.cc` |
| F-4 | `ADR-X.18` B-5 明文单入向，D7/E-2 排除自发事务；实现若引入须先扩 ADR | `docs/adr/ADR-X.18-tlm-unit-forward-direction-contract.md` |
| F-5 | 仅支持单层 exposed；`parsePortSpec` 三份拷贝均按首个 `.` 切；`getInternal*Port` 不递归；非 TlmUnit dotted 路径会落恒真 wildcard 静默吞连接；`parent.child.label` 不可表达；父 inline `connections` 不能引用父自身 | `docs/architecture/16-...md` §3.3；`src/core/module_factory.cc`；`include/core/sim_module.hh`；`src/core/connection_resolver.cc` |
| F-6 | 环检测 per-layer 且按 Initiator 单 `PacketDirection` 单桶；跨层环声明范围外；`on_assembled()` 代码级转发无 pair 边 | `src/core/module_factory.cc` 环检测块；`ADR-X.22` D7 / 2026-12-07 SU |
| F-7 | `TxnBlock` 8 字段 + 全局 `TransactionTracker` 账本；无来源端口/`saved_cmd`/完成上下文；`decode_external_request` upsert、`decode_external_response` 不 complete/remove；`allocate_handle` 只发号不登记；`Late` 不抛 | `include/core/txn_block.hh`；`include/framework/transaction_tracker.hh`；`include/core/tlm_unit_codec.hh` |
| F-8 | V-25 单 outstanding 仅约束壳内 ChStream 配对通道；外部 Packet 跳已允许 N 笔在途 | doc15 §4 注 |
| F-9 | 蓝图注册表/契约（D1/D5）已落地但仅少数容器消费；`SimModule::simulate_instantiate` 与 `ModuleFactory` 不自动消费 `getBlueprint`；`CepMeshInterconnect` 先基类后二次 `instantiateAll` 会覆盖首批实例；`copy_blueprint_instances` 会丢蓝图 `connections` | `include/utils/blueprint_contract.hh`；`include/core/module_factory.hh`；`include/tlm_legacy/cep/cep_mesh_interconnect.hh` |
| F-10 | `TlmUnit::tick()` 遍历 `unordered_map`（迭代序不定）；port `inbound_` 析构不释放元素；`SimObject::do_reset` 默认空、`TlmUnitPacketShell` 无 `do_reset` | `include/core/tlm_unit.hh`；`include/core/sim_object.hh`；`include/core/tlm_unit_packet_port.hh` |
| F-11 | Packet 平面**注册投递**（`send` 同步入队、`tick` drain 处理）、link latency=0、禁非零 latency；无背压/重试/时序调度契约 | `include/core/tlm_unit_packet_port.hh`；`src/core/module_factory.cc`；`ADR-X.21` D4 |

### 问题

用户要求把 `TlmUnit` 作为通用逻辑/IP 模块基类（C++ 声明任意 Packet 端口与内部 ChStream/Bundle 逻辑，JSON 配层次化拓扑，多入 + 自发事务 + 多 bank 复制；不需要逻辑通用壳）。现状缺口：单入/无自发被 ADR-X.18 明文排除；只有单层 exposed 且跨层端口不可表达；事务运行时缺来源端口/`saved_cmd`/完成上下文/账本生命周期协议；通用 TlmUnit 蓝图与多 bank 复用未统一；环检测 per-layer/单桶/跨层范围外。

---

## Decision（决策）

**D25-1 — `TlmUnit` 是通用逻辑/IP 模块基类；不需要通用壳。**
业务模块继承 `TlmUnit`，C++ 类声明任意 Packet 端口并自由实现内部 ChStream/Bundle 逻辑；`TlmUnitPacketShell` 仅作 Cache 参考实现（“非通用壳”只描述其示例范围）。内部逻辑不要求通用 JSON 拓扑；外部只暴露 Packet，Bundle 不越壳。详见 doc20 §2/§6。

**D25-2 — 端口模型：保留 `Initiator`/`Target` 命名；规范连接 = 一条 `Initiator ↔ Target` pair（双向请求/响应），并显式声明连接模式。**
- 端口语义等价 Master/Slave：Initiator 发请求/收响应；Target 收请求/回响应；请求 Initiator→Target、响应 Target→Initiator 走同一 pair；运行时方向唯一真源 `Packet::type`。
- **连接模式显式且唯一，且仅挂 Initiator 单端**（Target 不挂模式属性 ⇒ 不存在两端不一致态；实现提供显式正向声明通道，不得靠名字/角色/属性缺失猜测）：① canonical 双向模式 = Initiator 显式声明 canonical（pair 产生 Request 边 `Initiator→Target` + Response 边 `Target→Initiator`，不使用 `PacketDirection` 属性）；② legacy 单向模式 = Initiator 显式声明 `PacketDirection::Request|Response`（只产生该方向单边，供旧分端口示例兼容）。两模式互斥；**未声明任何模式 ≠ canonical**（缺失）/ 同时声明两种 / 角色错配 ⇒ 装配硬错误。canonical 声明通道 SHALL 保持既有编译期护栏：`TlmUnitPacketPortInitiator` 的无方向 4 参构造 `= delete` 断言（AC-6）不得被破坏或恢复；「缺模式/双标」负例经合法测试夹具 API/profile 构造（如既有 protected 方向标签构造路径）。`PacketDirection` 不再用于 canonical pair 分桶。
- 端口由 C++ 类型构造期声明：任意多个、非空、非纯数字、实例内唯一、**不含 `.`** 标签；`mirrorExisting*Port` 注册；**重复 mirror 标签硬错误**（禁静默覆盖）；⛔ JSON 不声明端口；⛔ 禁用 `add*Port`；任意多端口可为 Target（多入）/Initiator（多出）。
- JSON TlmUnit 连接强制 `src` 解析为 Initiator、`dst` 为 Target；同角色/写反给专属错误消息；TlmUnit Packet↔ChStream 混合硬错误。详见 doc20 §3。

**D25-3 — 事务运行时契约（多入回程 + 自发事务 + 多 outstanding + 生命周期）。**
- `TxnBlock` 8 字段不变；`handle` 全局唯一；转发不改写；响应按 handle 配对。每 TlmUnit 维护本地运行时表：`handle → {saved_txn_block, saved_cmd, reply_route, completion_ctx, state}`；`saved_cmd` 等响应重建上下文**逐 handle 保存**（不得用单标量覆盖乱序完成）；全局 `TransactionTracker` 仍是身份/父子/账本唯一真源，本地表只存投递/完成上下文。
- **回程**：paired 模式响应经同一 Target 端口回原 Initiator；legacy 分端口模式（`req_in`+`rsp_out`）在本地表逐 handle 显式记录 `reply_route`；多入请求的响应必须回正确来源端口；转发单元记录 `handle→来源端口`，找不到/无法匹配 ⇒ fail-loud。**同一 handle 在途从多个 Target 端口再入 ⇒ fail-loud 冲突**（禁静默 upsert 覆盖路由）。
- **请求入口守卫（防幽灵账本复活；仅角色 3/4）**：角色 3 中间转发方 / 角色 4 下游终端应答方在 `decode_external_request`（无条件 `upsert`）**之前** SHALL 先做本地 active 冲突预检 + `classify_handle` 水位判定：`Late`（已收口/取消）⇒ 排空释放、不转发、不重新建账；`Unknown` ⇒ fail-loud；`InLedger` 正常处理。守卫**只读**（不 `upsert`、不分配 handle），保留既有 codec 顺序（`require_direction` 先于身份，`InLedger` 路径方向错的包不推进水位、仍报方向诊断）。**角色 1（域入口边界接收方）**绑定既有 `inboundMode()==ingress` 白名单（`decode_external_request` 对 `handle==0` 在该模式自动分配 handle 并登记），不受 `Late` 守卫拦截；**角色 2（自发发起单元）**绑定本单元 `allocate_handle` + `upsert` 建根 handle。预检必须先于 `decode_external_request`（后者对已存在 handle 会覆写拓扑字段）。`handle == 0` 到达**角色 3/4**（非 ingress 白名单）⇒ fail-loud（`strict`，不得另发号）。「错误」= decode 失败 / `send` 失败 / 业务校验失败 / 回声违例失败：根所有者负责清全局账本与本地条目并留墓碑；v1 无 cancel 传播契约 ⇒ 下游本地 active 条目/端口队列由各自 reset 排空（入口守卫保证被排空的迟到请求不会复活账本）。
- **全局账本归属协议（互斥四角色）**：① **域入口边界接收方**（事务自 TlmUnit 装配域之外进入，如 host/driver 入口）与 ② **自发事务发起单元**（`allocate_handle` + `upsert` 建根 handle）是**根所有者**，唯一有权在完成/错误/复位时收口全局账本并清本地条目；③ **中间转发方**只维护本地路由、不做全局生命周期收口（`handle != 0` 不得另发号，`handle == 0` fail-loud；响应成功回送上游后清本地 active 项）；④ **下游终端应答方**应答上游已建 handle，**非**根所有者，正常完成只清本地条目并回响应、⛔ 不得 `remove` 全局条目。角色判据以「谁创建/登记根 handle 或位于装配域入口」为准（非字面「外部入向」）。收口时序：单笔 `A→C` 由 A 收响应后 `complete_transaction(H)` + `remove(H)` 并留墓碑；拆分/聚合由 A 走 `split_transaction`，应答方不得删子条目，A 收子响应先 `complete_child(Hi)`（更新 `arrived_mask`）再按账本规则 `remove`；复位/错误时根所有者 SHALL 清理其派发的全部在途子条目（`TransactionTracker::remove` 不级联子条目，须经其记录的拆分关系逐一 / `TransactionTracker::get_children` 等子树枚举 helper 收口）⇒ `ledger_size()` 回基线；不得手写父子字段绕过账本。
- **自发事务**：无外部入向请求时，单元经 Initiator 端口发起；分配唯一 handle（`parent=0`、`sibling_total=1`、`completion=NONE` 默认根）；父子/聚合须走既有账本 API；响应经同一 Initiator 端口返回并分派给发起单元 `completion_ctx`；无外部入向请求也可闭环；可与入向事务并存。
- **重复 vs 迟到**：根所有者在本地表保留 completed 墓碑（至少到 reset），重复响应 fail-loud 以该本地墓碑为准；非根所有者本地无 active 且全局 `classify_handle` 判 `Late` 的响应按迟到排空、不投递、不抛；reset 清空本地表/墓碑/队列后，符合既有 X.20 `Late` 口径的迟到响应排空释放不投递、不抛；未知响应/无法匹配 outstanding ⇒ fail-loud。异常中途（`send`/同步链抛 `TlmUnitBoundaryError`）须回滚已建本地项并排空端口队列，不得泄漏。`TlmUnit` 基类契约要求 `do_reset`（及端口析构）排空释放端口队列/本地表/完成上下文，池计数回基线。
- **多 outstanding**：TlmUnit↔TlmUnit Packet 链路支持 N 笔在途、乱序按 handle 配对；ADR-X.20 V-25 单在途保留于壳内 ChStream 配对通道，不外推。
- **确定性**：`TlmUnit::tick()` 子模块遍历使用**单一规则**稳定顺序（按完整实例名/路径字典序，同级 tie-break 同名不允许；不依赖 `unordered_map` 序）；跨单元传播测试用有界 tick watchdog（以最大 tick 数为断言上界），不承诺隐含固定拍数。详见 doc20 §4。

**D25-4 — 层次化 JSON 拓扑：唯一递归端点解析器 + 递归别名 + 根级全树环检测。**
- 合并三份 `parsePortSpec` 为**唯一递归端点解析器**（Step 5 latency、Step 6、Step 7c、声明期守卫、环检测共用）；TlmUnit 端点绕开 ConnectionResolver 自动建 VC 端口；实例名/端口标签均禁 `.`；`parent.child.label` 等任意深度路径可解析（v1 无 `/` 根锚点，顶层作用域即根相对）；TlmUnit Packet 端点解析失败（缺失路径/含点/角色错配等）⇒ fail-loud 硬错误。**非 TlmUnit 既有端点保持 `ADR-X.21` D3 / `ADR-X.22` D4（`V22-12`）与主 spec `tlm-unit-endpoint-classification` 的 `WARN+continue` / wildcard 零回归口径**（含非 TlmUnit 跨容器 dotted 路径，不新增严格化）。**共用解析器中的非纯数字/禁点标签、角色校验、`latency != 0` 硬错误仅作用于 TlmUnit Packet 端点**；非 TlmUnit 既有端点保留 `module.<数字索引>`（如 `xbar.0`）与既有 exposed latency 口径，不得误伤（V25-9 零回归）。
- 连接相对其声明作用域解析（顶层相对根、模块条目 inline connections 相对其内部实例命名空间）；`outputs`/`inputs` 作为**角色无关**的边界别名（同一对外标签命名空间），**多层递归**解析到最终 `TlmUnitPacketPort*`（ChStream/Bundle 目标仍硬错误）；兄弟同名别名冲突/歧义、别名与本单元自身 C++ 端口标签同名、别名循环（单单元内跨层级联）/解析上限硬错误（上限为固定常数，由实现声明）；错误含完整实例路径+端口标签+本地在途表。
- **父子边界语义（v1 明确）**：逻辑父模块自身对外端口 ↔ 子端口**不得**用 `on_assembled()` `PortPair` 桥接（`SimplePort` 单 pair 绑定 + Step 6/7c 先绑/Step 9 后 `on_assembled()` 下 `s_bind_guard` 会抛冲突）；只能走：① 纯结构容器用 `outputs`/`inputs` 递归别名（或上层全路径）直达最终子端口；② 父模块设**独立内部端口**与子端口建 `PortPair`（该 pair 边入环图并承载请求/响应双向投递），父在「对外端口 ↔ 该内部端口」间的 C++ 转发经 `tick()` 实现并登记逻辑边。`collectExternalPairs()` 仅移交**不外露的内部 pair**（如壳内 ChStream pair）。**父 inline `connections` 引用父自身端口在 v1 不支持**（有意范围外；G-3 该子项保留不支持）。
- **根级全树环检测（端口粒度节点 + `AssemblyContext` 汇总）**：判环图**顶点唯一键 = 稳定 `(unit_path, port_label)`**（`unitName()` 仅用于 witness 路径展示；受 `ADR-X.24` 装配域约束）：各层 factory 在 Step 9/`on_assembled()` 之后把端口粒度有向边（含 `TlmUnitPacketPort*` 的 `PortPair` 边与已登记逻辑边，**排除仅 ChStream 的 pair**）按 `(owner, generation)` 归属写入共享 `AssemblyContext`（`assembly_context()`），并在该 factory `instantiateAll` 入口按代整批撤销（与 `ADR-X.24` D2 清理点 1 同构，防二次装配残留边假阳性）；**仅由未注入的自建根 factory** 在提交 `instances` 前统一两桶判环（不得用 `host_ == nullptr` 猜根，遵从 `ADR-X.24`）。canonical pair 在 Request 桶加 `src→dst`、Response 桶加 `dst→src`；C++ 自身端口间 Packet 转发逻辑边在同向桶连接本单元 `in_port→out_port`（Response 桶反向），须经基类逻辑边登记 helper 声明（未登记属违约）。端口粒度使转发链为无环链、独立多通道不产生假环，同时捕获跨层环与真自环；两桶分别判环（PPR-18）。层内 per-layer 检测保留为**提前失败**（同端口粒度/两桶，命中即止不重复报）；跨层环由根级全树检测收口并硬错误（取代 X.22 D7 范围外）；详见 doc20 §5.1/§5.3。`ModuleFactory::detect_cycle` 公开形态（static 纯函数 / const 入参 / 同输入同输出 / 不改入参边表）保持不变（顶点键/边表元素映射由调用方负责）。

**D25-5 — 通用 TlmUnit 蓝图基座与多 bank 实例复用。**
- 蓝图加载/契约校验（非空 `modules`、禁 `outputs`/`inputs`、`JsonIncluder`、保留内部 `connections`）下沉 `TlmUnit` 基类/强制 helper，**单次** `instantiateAll` 前决定 inline modules vs 蓝图；类型级默认蓝图注册表与实例 `params.template` 覆盖/空抑制复用；**inline `modules` 与生效蓝图（非空 `params.template` 或类型默认蓝图）同时出现 ⇒ 硬错误**（禁 `CepMeshInterconnect` 式二次 `instantiateAll` 覆盖；`params.template=""` 显式空串抑制默认蓝图 + inline `modules` 属合法抑制）。涉及 params 读取须登记 `param_admission`。
- 多 bank = 同一 `TlmUnit` 类型/蓝图在 JSON 中多次实例化（不同 name）；每实例独立 `internal_factory`/状态/端口绑定/`do_reset`。v1 不强制新增 `count` 批量语法（显式重复条目即可；通用蓝图不得依赖会丢 `connections` 的 `copy_blueprint_instances` 有损路径）。详见 doc20 §5.2。

**D25-6 — v1 仅同步零延迟；非零 latency/背压明确延期。**
TlmUnit Packet 连接 `latency` 必须为 0（含 dotted/递归路径；沿用 ADR-X.21 D4）；不提供端口队列/背压/retry/timing 调度契约；内部 ChStream tick 语义不变；未来时序能力另立调研/ADR。详见 doc20 §7。

**D25-7 — 与既有决策的显式扩展/修订关系。**

| 既有决策 | 本 ADR 处理 |
|---|---|
| `ADR-X.18` B-5 / E-3（只承诺单入向） | **扩展**：允许任意多 Target 端口（多入）；回程/冲突按 D25-3 |
| `ADR-X.18` D7 / E-2 与 2026-12-18 SU 残余 #3（自发事务排除）；#2 = B-5 多入 | **扩展**：支持自发事务与完成归属/账本协议（多入对应上行 B-5/E-3 行） |
| `ADR-X.18` 2026-12-07 SU 选项 C 窄豁免 / 方向属性 | **修订**：canonical pair 不再用 `PacketDirection` 单桶；`PacketDirection` 仅 legacy 单向模式；`Packet::type` 仍唯一运行时真源 |
| `ADR-X.20` V-25 单 outstanding / `TxnBlock` 8 字段 | **保持不变**：单在途仅壳内 ChStream 配对通道；Packet 链路允许 N outstanding；`TxnBlock` 8 字段与身份语义不变；复用 `complete_transaction`/`split_transaction`/`complete_child` |
| `ADR-X.21` D4（latency=0） / D7 仅单层 exposed / D3 非 TlmUnit 端点分类 / SU 残余 ②④⑤ | D4 **保持**；D7 单层限制在 TlmUnit Packet 平面 **解除**（任意深度递归解析/别名）；D3 非 TlmUnit `WARN+continue`/wildcard 零回归 **保持不变**（严格化仅 TlmUnit Packet 平面）；残余⑤ 生产 watchdog 仍登记 backlog，v1 以装配期跨层环检测 + 测试有界 watchdog 缓解 |
| `ADR-X.22` D3「`parent.child.label` 不可表达」/ L2 单层 / `V22-9` | **修订**：TlmUnit Packet 平面支持任意深度 `instance_path.port` 解析；父自身端口↔子端口静态绑定 v1 仍不做（C++ 独立端口转发/别名，非 `PortPair` 桥接），`V22-9` 相关口径在实施 SU 更新 |
| `ADR-X.22` D7 跨层环范围外 / `V22-19`；2026-12-07 SU 单桶方向 / `V22-19b` | **修订**：根级全树环检测 + canonical pair 双向双边入图 + 逻辑边登记；`V22-19/V22-19b` 相关口径在实施 SU 更新 |
| `ADR-X.24` 装配域 `AssemblyContext`（D1/D2 等） | **保持不变并复用**：根级全树环检测的边汇总与根判定经共享 `assembly_context()` 统一域，不新造根判定/第二套域 |
| `ADR-X.15` D6② ChStream 单层限制 | **不变**（仅 TlmUnit Packet 平面扩展；ChStream 单层/不暴露仍成立） |
| `ADR-X.23` 端口所有权/生命周期 | **不变**，继续适用 |

实施后须对相关 ADR 追加 `## Status Update`，同步 doc15/16/19 状态指针与 main spec delta：
- `tlm-unit-packet-plane`：Requirement **正文级 MODIFIED**（环检测节点粒度 = `(unit_path, port_label)`；C++ 逻辑转发边纳入判环图；方向来源 = canonical/legacy 模式声明） + 场景 **PPR-12 / PPR-14**（层上限/自环与环检测口径） + PPR-13/16/17/18、exposed 深度（仅 TlmUnit 平面）；`tlm-unit-endpoint-classification` 保持零回归不动；`detect_cycle` 公开纯函数形态不变；实施 change 内同步改写因 D25-2/D25-4 口径变更而必然翻红的既有断言（`test/test_tlm_unit_packet_plane.cc` PPR-12 层上限、`test/test_tlm_unit_directional_cycle.cc` DC-AC7 文案与 DC-AC12 边表形态；覆盖不得减少）。
- `tlm-unit-assembly-surface`：L2/L3 条款、跨层环禁令。

---

## 选项对比

| 选项 | 结论 | 理由 |
|---|---|---|
| **A. 扩展现有 `TlmUnit` + `TlmUnitPacketPort*`（保留 Initiator/Target）+ 显式连接模式 + 事务运行时 + 唯一递归解析器 + 根级环检测 + 基类蓝图** | ✅ **采用** | 复用既有类型/装配/所有权；满足通用基类、多入/自发/多 outstanding、任意深度层次/多 bank、旧示例兼容；无需通用壳 |
| B. 新建 Master/Slave 平行端口族或新容器基类 | ❌ 不采用 | 与现有端口族构成第二真源，违反 X.21/X.22/X.23；迁移/回归面大且无表达力增益 |
| C. JSON 声明端口 schema | ❌ 不采用 | 破坏 X.22 D1 类型级单真源/类型安全/方向校验；需要另一套 schema 体系 |
| D. 保持现状（单入/无自发/单层）各自绕过 | ❌ 不采用 | 不满足用户明确需求；各模块自造路由/运行时导致语义分裂与假绿 |
| E. 同时引入非零 latency/背压/timing | ⏸ 延期 | 用户明确 v1 先不支持；与 EventQueue/时序耦合，另立调研/ADR，避免提前承诺与假实现 |
| F. `PacketDirection` 单桶继续同时用于 canonical 双向 pair | ❌ 不采用 | 与双向物理 pair/跨层环/自发多链路矛盾；须显式模式区分并用双边入图 |
| G. 父自身对外端口经 `on_assembled()` `PortPair` 桥接子端口 | ❌ 不采用 | `SimplePort` 单 pair 绑定 + Step 6/7c 先绑/Step 9 `s_bind_guard` 必抛冲突；改走递归别名或父独立端口 C++ 转发+逻辑边登记 |

---

## Consequences（后果 / 代价）

### 正面

- 用户可基于 `TlmUnit` 基类编写任意逻辑/IP 模块：C++ 声明任意 Packet 端口、内部自由组合 ChStream/Bundle；JSON 构建任意深度层次拓扑；多入、自发事务、多 outstanding、多 bank 蓝图复用有统一契约与能力阶梯（L0~L3）。
- 保留 `Initiator/Target` 命名与既有端口/所有权/账本/冻结面；旧 `TlmUnitPacketShell` Cache 示例继续可用。
- 环检测/方向/解析器/蓝图/事务生命周期一次性钉死，减少后续实施返工与假绿。
- v1 零延迟范围明确，不提前承诺背压/时序。

### 负面 / 代价

- `ModuleFactory` 解析器升级为唯一递归实现 + 根级全树环检测 + 逻辑边登记；改动面大，需严格保证非 TlmUnit 旧路径零回归（非 TlmUnit 跨容器 dotted 路径维持既有 `WARN+continue`/wildcard 语义，不得改为严格化或绕过 latency 检查）。
- 本地事务运行时表（saved_cmd/reply_route/completion_ctx/墓碑）与账本收口协议需要基类 helper/测试；`do_reset`/队列排空为新增契约（既有壳无 do_reset 需补）。
- 端口声明/连接角色校验收紧；canonical 双向 pair 回程为**新取证路径**（仓内既有测试未覆盖，须专测 V25-3/4）；legacy 分端口模式需显式模式标记。
- 蓝图基座下沉与 inline/模板冲突硬错误可能影响既有自定义容器模式；`CepMeshInterconnect` 二次 `instantiateAll` 范式须在实施 change 规避/迁移（不得照抄）。
- 不改非零 latency 限制复杂 timing IP 建模；`on_assembled()` 代码级转发须遵守逻辑边登记契约，未登记为契约违约（非自动可检测面需测试/审查约束）。
- 生产运行期 watchdog 不在 v1，极端漏检成环仍可能队列增长（依赖装配期根级全树环检测 + 测试 watchdog 缓解）。
- 资源边界（v1 明示）：completed 墓碑/本地表保留到 reset（活跃期增长）；无背压端口入向队列在 v1 无界，不提供容量/拒绝语义。

---

## Verification（可勾选验收判据，前瞻）

详细契约与能力阶梯见 doc20 §8（**判据细则以 doc20 §8 为唯一规范源**，本节为索引摘要，冲突以 doc20 §8 为准）；以下为通过判据（实施 change 建测试载体）：

> **判据回填（2026-12-22 · architect）**：V25-1~V25-18 已勾，逐条 change AC 映射 / 测试载体 / 变异证据见 `.rddf/reviews/cpptlm-tlm-unit-general-infrastructure-v25-mapping.md` 与 `docs/architecture/20-tlm-unit-design-container-infrastructure.md` §8；判据文本零变更。

- [x] **V25-1** 非 `TlmUnitPacketShell` 的自定义 `TlmUnit` 子类声明自有 Packet 端口并包含任意 `ChStreamModuleBase`+自定义 Bundle 内部逻辑；JSON 装载并完成外部 Packet↔内部业务往返，断言非零 address/data 与读写 `cmd` 逐字段（含删 address/删 data/is_write 恒真等变异各自判红）；Bundle 不出现在外部端口；无需通用壳。
- [x] **V25-2** C++ 声明 ≥2 标签多个 Initiator/Target 端口；JSON 仅按 `inst.port` 连接；非法标签（含 `.`/纯数字/重复 mirror 标签覆盖）硬错误（仅 TlmUnit 端口；非 TlmUnit 既有 `module.<数字索引>` 如 `xbar.0` 零回归）；Initiator↔Target 角色匹配（`src` Initiator、`dst` Target；写反/同角色专属报错）；TlmUnit Packet↔ChStream 直连硬错误；canonical 双向模式与 legacy 单向模式**各有显式正向声明通道且仅挂 Initiator 单端**（未声明=缺失、legacy 漏声明方向/模式 ⇒ 装配必红，不得缺省升级为 canonical；二义硬错误）；canonical 声明不破坏 `TlmUnitPacketPortInitiator` 4 参 `= delete`（AC-6 编译期断言）；`Packet::type` 为运行时方向真源；`TxnBlock` 8 字段往返不变；端口所有权/池计数零泄漏。
- [x] **V25-3** ≥2 个自定义 TlmUnit 仅用 JSON `connections[]` 建多端口同级拓扑；canonical pair 请求→响应正向与**同 pair 反向回程**均通过；纯 JSON 连接 `TlmUnitPacketShell`（`req_in`+`rsp_out`）与对端 TlmUnit 做真实业务往返；重复绑定硬错误；**悬空端口**定义为「JSON 端点不可解析」硬错误（声明但未连接的 C++ 端口不在此列，运行期未绑定 `send` 抛 `TlmUnitBoundaryError`；既有空 `connections` 示例保留）；`latency != 0` 硬错误且零延迟正常路径通过。
- [x] **V25-4** TlmUnit 声明 ≥2 Target 端口（无单入限制）；不同入端口请求的响应按 handle 回正确来源端口无串扰；转发单元回程正确；同一 handle 从两个 Target 端口在途到达 ⇒ fail-loud 冲突且**冲突预检先于 `decode_external_request`**（不得先污染根所有者全局拓扑字段）；**请求入口守卫仅角色 3/4**：已收口/复位后的 `Late` 请求排空、不转发、不重新建账（不得复活幽灵条目），`Unknown` 请求与 `handle == 0` 到转发方/终端均 fail-loud；守卫只读（不 upsert/不分配，方向错包仍报方向诊断）；角色 1 `inboundMode()==ingress` 白名单 `handle==0` 仍自动分配登记（不被 `Late` 排空）；根所有者在收响应后完成/清理全局账本，下游终端应答方不得提前 `remove` 全局条目或子条目（拆分/聚合走 `complete_child`）；本地/全局账本清理、池基线回归；旧单入示例仍通过。
- [x] **V25-5** 无外部入向请求时 TlmUnit（`tick()` 驱动）经 Initiator 端口发起自发事务：分配唯一 handle、默认 `parent=0`/`sibling_total=1`/`completion=NONE`；响应经同一 Initiator 端口回内部完成上下文；自发与入向事务可并存；完成后 `TransactionTracker::ledger_size()` 回基线且不误删他人条目；复位/错误时根所有者经记录的拆分关系（如 `get_children` 子树枚举）清理其派发的全部在途子条目（不产生幽灵项）后 `ledger_size()` 回基线；**错误路径**（decode/send/业务校验失败）与**异常中途抛出**后本地 active 表/端口队列/池清零断言；正常完成后重复响应（以根所有者本地墓碑为准抛）vs 复位后迟到响应（排空不投递不抛）分别断言；无泄漏。
- [x] **V25-6** 同一 TlmUnit Packet 端口/链路 ≥2 笔 outstanding、乱序响应按 handle 正确配对（含多入混合）；逐 handle 断言 `cmd`+payload（专杀单标量 `last_completed_cmd_`）；**同 `tick()` 调用栈内立即回响应（重入）**与异步乱序响应均正确配对；不触发单 outstanding 错误、不丢响应、账本清理；旧壳内单在途 ChStream 语义不受影响；有界 tick watchdog（以最大 tick 数为断言上界）。
- [x] **V25-7** 2~3 层 TlmUnit 嵌套；作用域相对路径与全路径 JSON 示例均通过（v1 无 `/` 根锚点，顶层即根相对）；顶层/父 inline `connections` 连接子/孙端口；`outputs`/`inputs` 别名（角色无关）多层递归解析到孙层 Packet 端口并成功外部连接；负例（**TlmUnit 端点**）：缺失路径/兄弟同名别名冲突/别名与自身端口同名/含点标签/dotted 路径 `latency != 0`/别名循环/超解析上限/跨层环/**已登记 C++ 逻辑转发边跨层闭合成环**均硬错误且消息含完整路径；合法跨层双向 pair 与含 C++ 逻辑转发的多跳无环链正控通过（端口粒度节点：转发链不误拒、独立多通道不产生假环）；**非 TlmUnit 旧路径零回归**（单段 `module.port` 与跨容器非 TlmUnit dotted 路径维持 `WARN+continue`/wildcard 语义，与改动前一致；`xbar.0` 数字索引与既有 exposed latency 不变）；Bundle 越壳仍拒。
- [x] **V25-8** 同一 TlmUnit 类型/蓝图实例化 ≥2 bank；内部 ChStream 状态与端口绑定独立互不串扰；JSON 分别连接不同 bank；蓝图 `modules`/内部 `connections` 生效且蓝图无 `outputs`/`inputs`；inline `modules` 与 `params.template` 冲突硬错误；注册默认蓝图与实例覆盖/空抑制语义；每 bank 独立 `do_reset`（在途包排空、互不影响；**单 bank reset 不重置全局 handle 水位**、邻 bank 在途正常完成，迟到响应按 `Late` 排空且入口守卫不复活账本）；异常中途抛出后本地项/队列/池清零；池计数清零。
- [x] **V25-9** 零回归与冻结面：`[tlm_unit]` 全量（含 P5 leaf-shell / json-assembly / packet_plane / poc / blueprint 等）在**新模型口径下**全绿（允许实施 change 内同步改写因 D25-2/D25-4 口径变更必然翻红的既有断言——`packet_plane` PPR-12 层上限、`directional_cycle` DC-AC7 文案 / DC-AC12 边表形态，覆盖不得减少）+ `[pcie]`/`[cep]`/`[dgpu_soc_timing]`/`[simmodule]`/`[chstream]`/`[phase6]` 全绿；Debug+ASan（过滤 `~[vram_ctrl]` 已知测试侧问题）0 UAF/0 F-3 端口泄漏（对齐 V23-4）；`--list-types` 无意外增删（V25-11~18 参考实现若有新增类型按白名单）；4 冻结头（`include/abi/cpptlm_emulator.h`、`include/tlm_legacy/gpu/pcie_endpoint_tlm.h`、`include/bundles/pcie_bundles_tlm.hh`、`include/tlm_legacy/gpu/pcie_display_device.hh`）+ 23 ABI + `include/core/tlm_unit_codec.hh` 身份语义零 diff；`TxnBlock` 8 字段不变；旧 `TlmUnitPacketShell` 示例配置可加载运行；失败/环检测输出含完整路径与本地在途表。
- [x] **V25-10** 时延/背压范围与确定性钉死：TlmUnit Packet 连接 `latency != 0`（含 dotted/递归路径）装配硬错误（仅 TlmUnit 端点）；无 retry-queue/timing API/JSON 键承诺；内部 ChStream tick 行为不变；`TlmUnit::tick()` 子模块遍历按**单一稳定规则**（完整实例路径字典序）可复现（不依赖 `unordered_map`），不同子模块注册顺序装配同一拓扑的 tick 序列一致；跨层/多跳测试带有界 tick watchdog；未来时序扩展须另立 ADR。

**典型逻辑模块设计验收阶梯（从简单到复杂；V25-11~V25-15）**：每个典型模块 SHALL 以自定义 `TlmUnit` 子类（C++ 声明端口/内部逻辑）+ JSON 拓扑实现，不得依赖通用壳；逐级必须同时有正控与决定性变异/负例：

- [x] **V25-11 L0 透传/变换模块（无状态）**：1 Target + 1 Initiator 的零延迟同步直通/字段变换模块（如改写 `cmd`/address 或 payload 编解码转换）；C++ 声明端口、JSON 连接对端，正向/反向断言请求与响应逐字段（直通/变换变异各自判红）；无需内部 ChStream（纯边界逻辑）即可达标；端口所有权/池计数零泄漏。
- [x] **V25-12 L1 分流/汇合模块（1→N splitter + N→1 merger）**：自定义 `TlmUnit` 实现 `1 Target → N Initiator` 按地址/类型分流与 `M Target → 1 Initiator` 按 handle 汇合并回正确来源端口；同级 JSON `connections[]` 组装；断言多路响应无串扰、同 handle 冲突 fail-loud、汇合回程正确（落地 V25-4 多入判据）。
- [x] **V25-13 L2 仲裁/交叉开关模块（N Target ↔ M Initiator）**：自定义 `TlmUnit` 实现路由表 + 仲裁（固定/轮询）与多 outstanding 乱序响应按 handle 配对；断言路由正确、逐 handle `cmd`+payload（杀单标量）、乱序不丢不错配、有界 tick watchdog（落地 V25-3/4/6）。
- [x] **V25-14 L2 有状态服务模块（tick 驱动状态机 + 自发事务）**：自定义 `TlmUnit` 内部状态机（计数器/FIFO/周期生成器）由 `tick()` 驱动经 Initiator 端口自发事务，可与外部入向事务并发；断言默认根事务身份、完成归属/账本收口、复位清状态与在途、无泄漏（落地 V25-5/6）；另以一个无自发但有状态响应模块（寄存器类）作正控区分。
- [x] **V25-15 L3 层次化多 bank 系统**：顶层 `TlmUnit` 嵌套 2~3 层子模块（如 top → bank 阵列 → leaf）并用蓝图/同类多实例复制实现 ≥2 bank（**至少一组经蓝图实例化**，蓝图与同类多实例均须被覆盖）；JSON 作用域相对路径 + 递归别名连接；断言各 bank 独立互不串扰、跨层连接/别名/环检测正负例、外部只暴露 Packet 且 Bundle 不越壳、每 bank 独立 `do_reset`（落地 V25-7/8）。

**端到端典型协同示例（V25-16~V25-18）**：把上述典型逻辑模块经 JSON `connections[]` 组成为真实读写业务链；每级须断言**写后读回的数据/地址/cmd 逐字段值与响应回程**，并有决定性变异/负例：

- [x] **V25-16 L1 最小读写事务链（发生 → 透传 → 内存接收）**：读写事务发生模块（自定义 `TlmUnit`，发起写/读事务并校验读回数据）→ 透传/变换模块（零延迟 link 注册投递转发或字段变换）→ 内存接收模块（有状态应答：写存数据、读回数据）→ 响应沿同一 pair 反向回发生模块；三者均 C++ 声明端口、JSON 仅配连接；断言先写后读逐字段（address/data/cmd/is_write，变异各自判红）、handle 配对、**同 tick 调用栈立即回响应（重入）**与乱序响应均正确、无串扰、账本/池计数回基线。
- [x] **V25-17 L2 多入口并发读写拓扑（多发生 → 分流/汇合/仲裁 → 多内存 bank）**：≥2 个读写事务发生模块（含一个自发事务发生模块）→ 分流/汇合与仲裁/交叉开关模块 → ≥2 个内存接收模块；并发多 outstanding 且响应乱序；断言各请求响应按 handle 回**正确来源模块**、读写值互不串扰、同 handle 冲突 fail-loud、自发与入向事务并存、账本/池回基线、有界 tick watchdog。
- [x] **V25-18 L3 层次化多 bank 端到端系统**：顶层 `TlmUnit` 层次容器（递归别名/全路径 JSON 连接）封装 ≥2 bank（每 bank 内含透传+内存接收子模块；**至少一组经蓝图实例化**，蓝图与同类多实例均须被覆盖）+ 顶层读写事务发生模块；断言跨层读写事务端到端正确、各 bank 状态独立、每 bank 独立 `do_reset`（在途排空、互不影响）、外部只暴露 Packet 且 Bundle 不越壳、跨层环/别名负例 fail-loud。

**能力阶梯（验证对齐）**：L0 单模块（V25-1/2/11）→ L1 简单拓扑（V25-2/3/12；端到端 V25-16）→ L2 并发事务（V25-4/5/6/13/14；端到端 V25-17）→ L3 层次化系统（V25-7/8/15；端到端 V25-18）+ 横向门禁（V25-9/10）。

**责任边界**：本 ADR 只含架构契约，不含实施代码/计划；实施由 builder 按后续 change（planner 立项）承接，验收由 verifier 对照 V25 判据与能力阶梯。

### 回滚路径

- 设计契约 + 后续单一（或按序）实施 change 落地，**无持久化格式/无数据结构迁移** ⇒ 单个 change 未归档前可直接 revert 该 change。
- **delta 归档后不可单元 revert**（遵循 `ADR-X.22` 先例）⇒ 若实施后发现需撤回/修正：另立修正 change 对 main spec 与代码做反向 MODIFIED（节点粒度/逻辑边/方向模式声明三处逐项回退到 `ADR-X.21`/`ADR-X.22` 口径）。
- 不受影响面：4 冻结头 + 23 ABI + `TxnBlock` 8 字段 + `include/core/tlm_unit_codec.hh` 身份语义在本次契约中零变更 ⇒ 回滚不触碰这些面；`ModuleFactory::detect_cycle` 公开纯函数签名/形态保持，边表元素映射变化可在修正 change 内回退；非 TlmUnit 旧路径（`WARN+continue` / 数字端口索引 / exposed latency）不受本次改动影响，回滚不涉及其它子系统。

### AC 映射（V25-1~V25-18 → change AC）

> 逐条测试载体与变异证据见 `.rddf/reviews/cpptlm-tlm-unit-general-infrastructure-v25-mapping.md`（实施期产物，不改本 ADR 判据文本）。

| V25 | 主责 change（AC） | 实施测试标签 / 载体 |
|---|---|---|
| V25-1 | `cpptlm-tlm-unit-typical-modules` AC-1 | `[x25-typical]` V25-11/16（内部 ChStream/Bundle 往返 + 逐字段变异） |
| V25-2 | `cpptlm-tlm-unit-general-resolver` AC-1 | `[x25-resolver]` V25-2 模式声明/标签/角色/数字索引零回归 |
| V25-3 | `cpptlm-tlm-unit-general-resolver` AC-2 | `[x25-resolver]` V25-3 canonical 反向回程、P5 shell 纯 JSON 往返 |
| V25-4 | `cpptlm-tlm-unit-txn-runtime` AC-1 | `[x25-txn]` 守卫/四角色/冲突预检/`cleanupRootSubtree` |
| V25-5 | `cpptlm-tlm-unit-txn-runtime` AC-2 | `[x25-txn]` 自发事务/错误与异常清理/迟到排空 |
| V25-6 | `cpptlm-tlm-unit-txn-runtime` AC-3 | `[x25-typical]` 多 outstanding 乱序 + 同 tick 重入 |
| V25-7 | `cpptlm-tlm-unit-general-resolver` AC-2/AC-3 + `cpptlm-tlm-unit-root-cycle-detection` AC-1/AC-2/AC-3/AC-4 | `[x25-resolver]` `[x25-root-cycle]` 递归别名/跨层环/ChStream 不入图/二次装配无残留边 |
| V25-8 | `cpptlm-tlm-unit-blueprint-base` AC-1~AC-4 + `cpptlm-tlm-unit-txn-runtime` AC-5 | `[x25-blueprint]` 蓝图单次装配/多 bank/独立 reset/非法输入/跨 bank 迟到隔离 |
| V25-9 | `cpptlm-tlm-unit-e2e-scenarios` AC-4 | 横向门禁：`[tlm_unit]` / `[pcie]` / `[cep]` / `[dgpu_soc_timing]` / `[simmodule]` / `[chstream]` / `[phase6]` |
| V25-10 | `cpptlm-tlm-unit-txn-runtime` AC-4 + `cpptlm-tlm-unit-e2e-scenarios` AC-5 | `[x25-txn]` 稳定 tick 顺序；`[x25-resolver]` dotted latency!=0 |
| V25-11 | `cpptlm-tlm-unit-typical-modules` AC-1 | `[x25-typical]` L0 透传/变换 |
| V25-12 | `cpptlm-tlm-unit-typical-modules` AC-2 | `[x25-typical]` L1 分流/汇合 + Merger 冲突 |
| V25-13 | `cpptlm-tlm-unit-typical-modules` AC-3 | `[x25-typical]` L2 仲裁/交叉开关多 outstanding 乱序 |
| V25-14 | `cpptlm-tlm-unit-typical-modules` AC-4 | `[x25-typical]` L2 有状态自发事务 |
| V25-15 | `cpptlm-tlm-unit-typical-modules` AC-5 | `[x25-typical]` L3 层次化多 bank（蓝图 + 同类 inline） |
| V25-16 | `cpptlm-tlm-unit-e2e-scenarios` AC-1 | `[x25-typical]` 最小读写链 + 同 tick 重入 |
| V25-17 | `cpptlm-tlm-unit-e2e-scenarios` AC-2 | `[x25-typical]` 多入口并发读写拓扑（乱序/自发并存） |
| V25-18 | `cpptlm-tlm-unit-e2e-scenarios` AC-3 | `[x25-typical]` 层次化多 bank 端到端（蓝图 + 递归别名 + 独立 reset） |

## Status Update

- **2026-12-20 · 实施落地回填（planner 6 change 已立项并实施；append-only）**：
  - **触发**：拆分规格 `.rddf/roadmap/tlm-unit-general-infrastructure-change-split.md` 的 6 个 change（`general-resolver` → `root-cycle-detection` → `txn-runtime` → `blueprint-base` → `typical-modules` → `e2e-scenarios`）实施落地，覆盖 V25-1~V25-18 判据。
  - **契约同步（不改 D25-1~D25-7 决策文本）**：
    1. `tlm-unit-packet-plane` main spec delta：`general-resolver` 改写 `tlm-unit-exposed-packet-routing` 的 PPR-12（TlmUnit Packet 平面递归解析深度上限常数 32；非 TlmUnit 既有 exposed 单层上限保持不变）；`root-cycle-detection` 正文级 MODIFIED `tlm-unit-assembly-cycle-detection`（端口粒度节点 / 逻辑转发边 / canonical-legacy 模式 / `AssemblyContext` 按代归属 / 根级全树收口）与 PPR-13/14/16/17/18。
    2. 相关 ADR SU：`ADR-X.18`（多入/自发扩展）、`ADR-X.20`（`TxnBlock` 8 字段不变、账本复用）、`ADR-X.21`（D7 单层限制在 TlmUnit Packet 平面解除，D3 零回归）、`ADR-X.22`（D3/D7 任意深度与根级环检测口径）、`ADR-X.24`（装配域复用不变）均已追加 2026-12-20 SU。
    3. `docs/architecture/20-tlm-unit-design-container-infrastructure.md` / `docs/architecture/README.md` 状态指针已从「待立项」更新为「已立项并实施」。
  - **不改**：D25-1~D25-7 正文 / `V25-1`~`V25-18` 判据文本 / Status 词表值（仍 Proposed，转 Accepted 待 user 显式裁决）。
  - **关联**：`.rddf/reviews/cpptlm-tlm-unit-general-infrastructure-v25-mapping.md`（逐条测试载体与变异证据）；6 个 change 目录 `openspec/changes/cpptlm-tlm-unit-*/`。

- **2026-12-22 · Status: Proposed → Accepted（无决策变更；user 2026-12-21 D2 裁决）**：
  - 触发：hardening 母提案 `.rddf/improvements/cpptlm-tlm-unit-hardening.md` D2（user 2026-12-21 按推荐裁决）+ producer `cpptlm-tlm-unit-spec-doc-hygiene`（C4/I9）。
  - 依据：6 个 change + `p5-leaf-shell-pilot` + C1/C2/C3 均已实施并归档；V25-1~V25-18 判据载体见 `.rddf/reviews/cpptlm-tlm-unit-general-infrastructure-v25-mapping.md`。
  - Status 处置：`## Status` 行末词由 `Proposed` 改为 `Accepted`；`docs/adr/README.md` 由 `scripts/docs/gen_adr_index.py --write` 重生成。
  - 不改：D25-1~D25-7 决策正文、`V25-1`~`V25-18` 判据文本。

- **2026-12-22 · Verification 回填（V25-1~V25-18 勾选；无决策变更）**：
  - 依据：`.rddf/reviews/cpptlm-tlm-unit-general-infrastructure-v25-mapping.md`（逐条映射 + M1~M6 变异）、`docs/validation/2026-12-20-tlm-unit-v25-verification.md`、doc20 §8。
  - 处置：Verification 章 18 条复选框置 `[x]`（仅勾选 + 证据指针；判据文本、D25-1~D25-7、Status 均不变）。

## 修订记录

- **2026-12-25 · Tier 1a · 事实勘误（路径）**：正文活引用 `include/tlm/` → `include/tlm_legacy/`（1 处 / 行 33）；base commit `d53690a9`；依据 Entry #586 + `.rddf/reviews/adr-x-stocktaking-path-registry.tsv`；**决策语义零变**（仅路径前缀替换，无决策增删改）。

- **2026-12-25 · Tier 2 · 事实勘误（路径 · Verification 段冻结清单活引用）**：`## Verification` V25-9 的 4 冻结头清单中 2 处活引用旧路径 `include/tlm/gpu/pcie_endpoint_tlm.h` / `include/tlm/gpu/pcie_display_device.hh` → `include/tlm_legacy/gpu/...`；⛔ `ADR-GOV-01` D2 禁区「冻结清单 / Verification」⇒ 本条按 **Tier 2** 记（双审 + 跑对应 consumer），⛔ **不**按 Tier 1a 无审。依据 `ADR-GOV-01` D2 + D5 + Entry #586 + `.rddf/reviews/adr-x-stocktaking-path-registry.tsv`（X.25:147 活指针）；base commit `d53690a9`；oracle + critic 双审（报告 `.rddf/reviews/adr-x-stocktaking-tier2-round2-review.md`）；**决策语义零变**（仅路径前缀替换；4 冻结头的**成员集合**与判据不变 —— 仍为 `include/abi/cpptlm_emulator.h` + `pcie_endpoint_tlm.h` + `pcie_display_device.hh` + `pcie_bundles_tlm.hh`）。
