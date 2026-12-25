# 20 — TlmUnit 通用逻辑/IP 模块基础设施契约（设计容器 + Packet 拓扑 + 事务运行时）

> **版本**: 0.5（2026-12-19 · 契约修订稿）
> **状态**: ✅ 已实施并归档（2026-12-20 归档；6 change 覆盖 V25-1~V25-18，全部 AC PASS；oracle 3 BLOCKER + critic 2 BLOCKER 已修，critic 闭合复审 APPROVE_WITH_CONDITIONS · 0 BLOCKER）
> **作者**: architect
> **Parent**: `docs/architecture/15-tlm-unit-architecture.md` · `docs/architecture/16-tlm-unit-subtopology-system-design.md` · `docs/adr/ADR-X.20-tlm-unit-transaction-kernel.md` · `docs/adr/ADR-X.21-tlm-unit-packet-plane-contract.md` · `docs/adr/ADR-X.22-tlm-unit-assembly-surface-contract.md` · `docs/adr/ADR-X.24-module-group-assembly-scope.md` · `docs/architecture/19-tlm-unit-leaf-shell-pilot-design.md`
> **关联 change**: `cpptlm-tlm-unit-general-resolver` / `cpptlm-tlm-unit-root-cycle-detection` / `cpptlm-tlm-unit-txn-runtime` / `cpptlm-tlm-unit-blueprint-base` / `cpptlm-tlm-unit-typical-modules` / `cpptlm-tlm-unit-e2e-scenarios`（2026-12-20 归档至 `openspec/changes/archive/`；拆分规格 `.rddf/roadmap/tlm-unit-general-infrastructure-change-split.md`）
> **AC 映射**: §8 `V25-1`~`V25-18` 逐条映射见 `ADR-X.25` 的 `### AC 映射` 表与 `.rddf/reviews/cpptlm-tlm-unit-general-infrastructure-v25-mapping.md`
> **审稿记录**: `.rddf/reviews/ADR-X.25.md`
> **前置**: `ADR-X.20` / `ADR-X.21` / `ADR-X.22` / `ADR-X.23`（Accepted）· `ADR-X.24`（装配域 `AssemblyContext`，复用）· `ADR-X.18`（Accepted；B-5/D7 等由本契约扩展，见 ADR-X.25「与既有决策关系」）

## 1. 背景与用户目标

**用户目标**：

1. `TlmUnit` 是用户**逻辑模块/IP 模块的通用容器基类**：模块作者用 C++ 在子类里声明自己需要的 Packet 端口与内部业务逻辑；JSON 负责实例化模块并配置 TlmUnit 之间的 Packet 拓扑连接。
2. **模块间连接一律是 Packet Port**（Master/Slave 语义；本文沿用现有 `Initiator`/`Target` 命名）；连接由 JSON 构建，支持**层次化 TlmUnit**。
3. **内部逻辑不做通用拓扑强制**：TlmUnit 子类内部可以自由设计自己的 ChStream 逻辑与 Bundle（继承 `ChStreamModuleBase` 的内部模块），只要 Bundle 不越过 TlmUnit 边界即可；复杂内部逻辑可通过**多层嵌套 TlmUnit** 表达（例如多 bank = 复制多个同类型 TlmUnit 实例）。
4. 必须支持**多个入端口**与**单元自发事务**（无外部入向请求时由单元自己发起请求）。
5. 端口灵活性 = **模块 C++ 类自己声明任意端口，JSON 只配连接**；JSON 不声明端口类型/列表。
6. 非零 latency / 背压：**v1 先不支持非零 latency**（保留后续调研是否能灵活配置的余地）；当前底层同时存在 cycle 推进与组合逻辑非 cycle 推进，本契约不改变内部 ChStream tick 语义。

**用户对现状的澄清（2026-12-19）**：

- 不要求框架提供“逻辑通用的万能壳”；`TlmUnitPacketShell` 是 Cache 逻辑模块的**参考实现**，其他业务可基于 `TlmUnit` 基类独立设计逻辑/IP 模块；
- 不要求 TlmUnit 内部逻辑拓扑用 JSON 通用表达（内部由模块 C++ 实现自由组合 ChStream/Bundle）；
- 多 bank 可通过**复制多个 TlmUnit 实例**（同类多次实例化）实现。

**现状缺口（相对上述目标）**：

| # | 现状 | 与目标的差距 |
|---|---|---|
| G-1 | `ADR-X.18` B-5 明文只承诺**单入向**转发 | 不支持多入端口汇聚/回程路由 |
| G-2 | `ADR-X.18` D7 明文**排除单元自发事务** | 无入向请求时无法合法发起事务；`parent`/`completion`/完成归属未定义 |
| G-3 | `doc16 §3.3` / `ADR-X.15` / `ADR-X.21` / `ADR-X.22` 仅支持**单层 exposed**；`parent.child.label` 跨层自身端口不可表达；父 inline `connections` 不能引用父自身 | 任意深度层次化 TlmUnit 连接无通用路径（**「父 inline `connections` 引用父自身端口」v1 明确不支持 = 有意范围外**；父自身端口↔子端口见 §5.1 父子边界语义） |
| G-4 | 事务运行时无统一「来源端口/`cmd`/完成上下文/多 outstanding」记录；全局账本只有 `TxnBlock` 账本条目且谁 upsert/remove 生命周期未统一 | 多入回程、自发事务、乱序多 outstanding 缺统一基础设施契约 |
| G-5 | 类型级蓝图（D5）与蓝图契约（D1）已落地但仅少数容器消费；通用 TlmUnit 蓝图/多 bank 复用未纳入统一契约 | 多 bank / 可复用 TlmUnit 模块缺少通用基础设施口径 |
| G-6 | 环检测 per-layer、方向单桶（`PacketDirection` 单属性）；跨层环声明范围外；无跨层全树汇总 | 层次化/双向/逻辑转发场景会漏检或误拒 |

> 非缺口（已确认）：`TlmUnit` 作为基类、自定义 Packet 端口在 C++ 类型层声明、`TlmUnitPacketShell` 作为 Cache 参考模块、内部任意 ChStream/Bundle 逻辑。

## 2. 总原则与能力边界

- **P-1 基类统一**：所有业务逻辑/IP 模块与容器继承 `TlmUnit`；不要求通用壳，不禁止专用壳/参考实现（如 `TlmUnitPacketShell`）。
- **P-2 端口类型级声明**：端口由 C++ 类型在构造期声明并 `mirrorExisting*Port` 注册；JSON 仅按 `instance.port` 引用并连接。⛔ 不新增 JSON `ports` 声明键（单一真源）。
- **P-3 双平面隔离**：TlmUnit 外部只暴露 Packet 端口；Bundle/ChStream 端口不得越过 TlmUnit 边界（沿用 `ADR-X.21` D3b 与 P5 两落点守卫，扩展到递归层次）。
- **P-4 内部逻辑自由**：TlmUnit 内部的 ChStream/Bundle 选择与拓扑由模块作者 C++ 决定（可含 inline JSON `modules` / 蓝图），框架不强制通用内部拓扑表达。
- **P-5 身份唯一**：`TxnBlock` 8 字段保持唯一事务身份投影；`handle` 全局唯一；转发不得改写；响应按 `handle` 配对，不按到达顺序猜测；本地运行时表只存**投递/完成上下文**（`reply_port` / `saved_cmd` / `completion_ctx`），不是第二套身份真源。
- **P-6 零延迟注册投递（v1）**：TlmUnit Packet 连接 link `latency` 必须为 0；投递语义为**注册投递**（`send` 同步入队、`tick` drain 处理，沿用 `ADR-X.21` 既有语义），**不等于**响应必须同步当场返回——模块可在后续 `tick` 处理请求/回响应；不提供背压/重试/时序调度契约（后续独立调研，见 §7）。
- **P-7 fail-loud**：端口缺失、角色不匹配、重复标签/重复绑定、别名循环、跨层环、非法响应配对、Bundle 越壳等均装配期或运行期硬错误，不静默降级。
- **P-8 向后兼容**：既有 `TlmUnitPacketShell` 示例、P5 测试、非 TlmUnit 装配路径与冻结面语义保持；旧单向分端口用法（`req_in` + `rsp_out`）继续可用但不再是通用拓扑的推荐形态。
- **P-9 确定性**：`TlmUnit::tick()` 的子模块遍历顺序 SHALL 按**单一规则**确定为完整实例路径字典序（不依赖 `unordered_map` 迭代序；同级不允许同名实例），跨单元/多 bank 行为可复现；测试对多跳传播使用有界 tick watchdog（以最大 tick 数为断言上界），不假设未定义的跳间拍数。详见 §4.5。

## 3. 端口契约

### 3.1 端口角色（保留 Initiator/Target 命名）

**保留现有类名** `TlmUnitPacketPortInitiator` / `TlmUnitPacketPortTarget`（语义等价 Master/Slave；不重命名，避免 API 迁移成本；不新增平行端口族）：

| 端口角色 | 基类 | 发送方向 | 接收方向 | 语义 |
|---|---|---|---|---|
| **Initiator** (Master) | `MasterPort` 薄子类 | 发起请求（`send`） | 接收响应（`recvResp`） | 连接发起端（requester） |
| **Target** (Slave) | `SlavePort` 薄子类 | 回响应（`send` / `sendResp` 语义） | 接收请求（`recvReq`） | 连接响应端（responder） |

**D-Port-1 — 规范连接 = 一条 `Initiator ↔ Target` pair，物理 pair 双向承载请求/响应**：
- 请求 Initiator → Target；响应 Target → Initiator（经同一 pair 的 `Target::send` → Initiator `recvResp`）；运行时方向唯一真源仍是 `Packet::type`（ADR-X.18 D1）。
- 新通用模块优先采用规范双向 pair；现有 `TlmUnitPacketShell` 的 **legacy 分端口形态**（`req_in` Target 收请求 + `rsp_out` Initiator(Response) 发响应，两条单向链路）继续兼容，但非新模块推荐形态。
- **端口连接模式必须显式且唯一**（两种模式各有**显式正向声明通道**，由实现提供声明 helper；不得靠名字/角色/属性缺失猜测）：
  0. **模式仅挂 Initiator 单端**（Target 不挂模式属性 ⇒ 不存在两端声明不一致态）。
  1. **Canonical 双向模式**：**显式声明 canonical**（不使用 `PacketDirection` 属性）的 Initiator ↔ Target；该 pair 在装配结构图中产生 **两条有向边**：`Initiator→Target` 进 Request 子图、`Target→Initiator` 进 Response 子图（见 §5.3）。
  2. **Legacy 单向模式**：Initiator **显式声明** `PacketDirection::Request|Response`，该 pair 只产生该方向的单条边（现行行为）；供既有分端口示例/测试使用；`PacketDirection` 不再用于 canonical pair 的分桶。
  3. **未声明任何模式 ≠ canonical**（缺失）/ 同一端口同时声明两种模式 / 角色错配 ⇒ 装配期硬错误；不允许同一 pair 同时按两种规则入图（二义即拒）；legacy 漏声明方向/模式标记 ⇒ 装配必红（不得静默升级为 canonical）。canonical 声明通道 SHALL 保持既有编译期护栏：`TlmUnitPacketPortInitiator` 无方向 4 参构造 `= delete`（AC-6 断言）不得破坏；「缺模式/双标」负例经合法测试夹具 API/profile 构造（如既有 protected 方向标签构造路径）。
- JSON TlmUnit 连接校验：一端 Initiator + 一端 Target；`src` 侧为 Initiator（发起端口）、`dst` 侧为 Target（响应端口）；写反或同角色（Initiator↔Initiator / Target↔Target）给**专属角色错配消息**并硬错误；TlmUnit Packet ↔ ChStream 混合仍硬错误（既有跨平面守卫）。

### 3.2 端口声明与标签

- 任意数量、任意**非空、非纯数字、实例内唯一、不含 `.`**标签（**此字符集规则仅约束 TlmUnit Packet 端口**；非 TlmUnit 既有端点保留 `module.<数字索引>` 如 `xbar.0` 与既有 exposed latency 口径，零回归）；由模块 C++ 构造期声明（`unique_ptr` 成员持有 + `mirrorExisting{Downstream,Upstream}Port` 注册）。
- **重复 mirror 标签硬错误**：`mirrorExisting*Port` 若同一实例以同一标签重复注册（含不同端口对象重标签覆盖）⇒ 装配期/注册期硬错误（现实现静默覆盖必须收口）。
- 允许带索引语义的标签（如 `req_out[0]`）由模块作者显式声明为独立端口；框架不自动发明端口数组语法。
- 端口数量/标签属于**类型级**（同一类型实例共享端口集）；多 bank 通过**多个实例**复制，而非外部端口数参数化（与 `ADR-X.21` D7/`doc16 §3.4` 口径一致）。
- TlmUnit 端口存在性不依赖 JSON `params`；⛔ 禁用 `add*Port`（沿用 ADR-X.22 D1 / ADR-X.23 归属）。
- 端口声明 API 可由框架提供便捷 helper（不改变上述语义）；本契约只约束行为，不约束 helper 命名。

## 4. 事务运行时契约

### 4.1 身份、配对与本地运行时表

- `TxnBlock` 8 字段不变；`handle` 全局唯一（`TransactionTracker` 分配器）；非发起单元转发不得改写 handle（沿用 ADR-X.18 B-4）。
- **响应按 `handle` 配对**，不依赖端口名/到达顺序；允许乱序返回；多 outstanding 时每笔响应必须匹配本地对应的未完成记录。
- 每 TlmUnit 维护**本地事务运行时表**（基类 helper 可提供；⛔ 不得把本地表冒充全局身份真源）：
  ```
  handle → { saved_txn_block, saved_cmd, reply_route, completion_ctx, state }
  ```
  - `saved_cmd` / 响应重建所需业务上下文**按 handle 逐条保存**（不得使用单个 `last_completed_cmd_` 标量覆盖 N 笔乱序完成）；
  - `reply_route` 见 §4.2（paired 模式 = 入向 Target 自身；legacy 分端口模式 = 显式出向响应端口）；
  - `completion_ctx` 见 §4.3（自发事务内部完成队列/回调）；
  - `state` 含 active / completed 墓碑（用于重复响应判定，见 §4.4）。
- 全局 `TransactionTracker` 仍是身份/父子/账本唯一真源；本地表只保存投递上下文与响应重建上下文。
- **同 handle 在途冲突**：同一 handle 已在本单元 active 表中再次从任何 Target 端口到达 ⇒ fail-loud（**冲突预检先于 `decode_external_request`**，不得让 `upsert` 先覆写根所有者全局拓扑字段）。
- **请求入口守卫（仅角色 3/4）**：中间转发方/下游终端 SHALL 在 `decode_external_request`（对非零 handle 无条件 `upsert`）**之前**做本地 active 冲突预检 + `classify_handle` 水位判定：`Late`（已收口/取消）⇒ 排空释放、不转发、不重新建账；`Unknown` ⇒ fail-loud；`InLedger` 正常处理。守卫**只读**（不 `upsert`/不分配 handle），保留既有 codec 顺序（`require_direction` 先于身份，`InLedger` 路径方向错包不推进水位且仍报方向诊断）。**角色 1** 绑定既有 `inboundMode()==ingress` 白名单（该模式下 `decode_external_request` 对 `handle==0` 自动分配 handle 并登记，不被 `Late` 排空）；**角色 2** 绑定本单元 `allocate_handle` + `upsert` 建根 handle。`handle == 0` 到达**角色 3/4**（非 ingress 白名单）⇒ fail-loud（`strict`，不得另发号）。

### 4.2 多入端口与回程路由

- TlmUnit 可声明**任意多个 Target 端口**（多入；扩展 ADR-X.18 B-5）。
- 每个入向请求必须确定其**来源 Target 端口**（由接收端口队列提供，不靠“最近请求”猜测）；响应回程规则：
  - **paired 模式**（默认规范）：响应从**同一 Target 端口**经 `Target::send` 回到原 Initiator；
  - **legacy 分端口模式**（`req_in` 收 / `rsp_out` Initiator(Response) 发）：在本地运行时表中显式记录 `reply_route` 指定的响应出向端口；多入 + 该模式必须逐 handle 记录，不得共用单一全局响应口；
- 转发单元：入向 Target 端口收到请求 → 经某 Initiator 端口转发；本地表记录 `handle → 来源 Target 端口/链路口`；响应从下游 Initiator 返回后按 `handle` 找回来源端口并回送；找不到记录 ⇒ 按既有 codec/handle 状态规则 fail-loud（不得静默丢或错投）。
- 多个 Target 端口共享下游时回程不得产生歧义；旧 `TlmUnitPacketShell` 可继续按单入示例实现，但框架不再声明单入限制。
- **全局账本归属协议**（防泄漏/防提前删；**互斥四角色**，判据 = 谁创建/登记根 handle 或位于装配域入口，非字面「外部入向」）：
  1. **域入口边界接收方**（事务自 TlmUnit 装配域之外进入，如 host/driver 入口）：`decode_external_request` 按既有 codec `upsert`/水位规则并登记本地表，是**根所有者**；
  2. **自发事务发起单元**（调用全局分配器 `allocate_handle` + `upsert` 建根 handle）：是**根所有者**；
  3. **中间转发方**：可复用 codec 校验/upsert 同一 handle（不得新建 handle/改写；`handle != 0` 不得另发号，`handle == 0` fail-loud），只维护本地路由条目，**不是**全局生命周期所有者，完成时不 `remove` 全局账本（响应成功回送上游后清本地 active 项）；
  4. **下游终端应答方**：应答上游已建 handle，**不是**根所有者；正常完成仅清本地条目并按 `reply_route` 回响应，⛔ 不得 `remove` 全局条目或其子条目；
  - **根所有者**（仅角色 1 / 2）是唯一有权在完成/错误/复位时调用 `complete_transaction` + `remove`（或既有等价账本收口 API）并清理本地条目的角色；
  - **「错误」定义**：decode 失败 / `send` 失败 / 业务校验失败 / 回声违例失败；根所有者负责清全局账本与本地条目并留墓碑；v1 无 cancel 传播契约 ⇒ 下游本地 active 条目/端口队列由各自 reset 排空（请求入口守卫保证被排空的迟到请求不复活账本）。
  - **收口时序**：单笔 `A→C` = A 收响应 → `complete_transaction(H)` + `remove(H)` 并留 local 墓碑；拆分/聚合 = A 调 `split_transaction` 建子 handle `Hi`，应答方不得删 `Hi`，A 收子响应先 `complete_child(Hi)`（更新 `arrived_mask`）再按账本规则 `remove`；⛔ 不得手写父子字段绕过账本；
  - **复位/错误收口**：`TransactionTracker::remove` 不级联子条目 ⇒ 根所有者 SHALL 依其记录的拆分关系（逐一，或经 `TransactionTracker::get_children` 等子树枚举 helper）清理其派发的全部在途子条目，不得留下幽灵项；
  - 账本收口后各单元本地 active 条目清空，`TransactionTracker` 无幽灵条目、`PacketPool` 回基线。

### 4.3 单元自发事务

- **定义**：TlmUnit 在没有外部入向请求对应的情况下，由内部逻辑主动经某 Initiator 端口发起事务（扩展 ADR-X.18 D7/E-2）。
- 默认身份：发起单元调用全局分配器分配 `handle` 并登记；`parent = 0`、`sibling_total = 1`、`completion = NONE`（缺省根事务）；如需要父子/聚合关系，必须按既有 `TxnBlock` 合法性规则并走 `split_transaction`/`complete_child` 等账本 API 显式建立，框架不强制统一聚合语义。
- **完成归属**：发起单元持有该事务的完成上下文（内部完成队列/回调/状态）；响应经**同一 Initiator 端口**返回（`recvResp`），按 `handle` 分派给发起单元 `completion_ctx`；无需外部入向请求即可完成闭环。
- 自发事务可由单元 `tick()` 驱动发起或由内部逻辑触发；与外部入向事务可并存（多 outstanding），各自按 handle 配对。
- 生命周期：完成/错误/复位/析构时清理本地表、完成上下文与待处理包；异常中途（`send`/同步链抛 `TlmUnitBoundaryError`）须回滚已建本地项并排空端口队列；根所有者在复位/错误时一并清理其在途子条目（§4.2 复位收口），`TransactionTracker::ledger_size()` 回基线（无泄漏）。

### 4.4 重复响应、迟到响应与错误

- **重复响应（正常完成后 / active 态重复）**：根所有者在本地表保留 completed 墓碑（至少保留到 reset），同一 handle 再次响应且条目处于 completed（或 active 态收到第二份响应）⇒ `TlmUnitBoundaryError` fail-loud（不重复交付完成上下文）；**重复响应判重以根所有者本地墓碑为准**（全局条目 `remove` 后 `classify_handle` 恒判 `Late`）；非根所有者本地无 active 且全局判 `Late` 的响应按迟到排空（不无限留存墓碑）。
- **迟到响应（复位/取消/超时后）**：reset 清空本地表/墓碑与队列后，符合既有 X.20 `HandleState::Late` 口径（handle < next_issued 且不在账本）的响应按既有规则**排空释放、不投递完成上下文、不抛**；未知孤儿（`Unknown`）仍按既有 fail-loud。壳类单元（`TlmUnitPacketShell`）另对被复位中止的 handle（`aborted_handle_`）的响应按迟到口径丢弃（即使该 handle 仍在账本，如上游持 handle 的 strict 角色 4），不触碰本地 outstanding。
- 除上述复位中止 handle 外，未知响应/无法匹配本地 outstanding 的响应 ⇒ fail-loud（不得静默丢弃）。
- **复位/析构清理**：`TlmUnit` 基类契约要求 `do_reset`（及各端口析构）排空并释放所有端口入向队列、本地运行时表、完成上下文；模块子类覆写 `do_reset` 时须先/后保全此契约（提供基类可调用 helper）。**单 bank/子树 reset 的范围**：只清该子树本地状态；不重置全局 `TransactionTracker` 水位（`next_issued`）；邻 bank 在途事务不受影响，被排空的迟到响应按 `Late` 口径排空且入口守卫不复活账本（V25-8/15/18 的「回基线」断言区分全局 vs 子树）。清除后在途包不泄漏、`PacketPool::current_usage()` 回基线。**资源边界（v1 明示）**：completed 墓碑/本地表保留到 reset（活跃期增长）；无背压端口入向队列无界——v1 不提供容量/拒绝语义，写入 Consequences/资源约束。

### 4.5 多 outstanding、tick 顺序与看门狗

- **TlmUnit↔TlmUnit Packet 链路支持 N 笔 outstanding**（每端口/本地表按需使用；响应按 handle 乱序配对）。`ADR-X.20` 对外部 Packet 跳已允许 N 笔在途；本契约明确这是通用 TlmUnit 模块基本能力。
- `ADR-X.20` V-25 单在途限制保留在**壳内 ChStream 配对通道**既有语义（如 `TlmUnitPacketShell` 单叶协议）；⛔ 不得外推为整个 TlmUnit Packet 拓扑限制。
- **tick 确定性与传播**：`TlmUnit::tick()` 遍历内部子模块 SHALL 使用**单一稳定规则**（完整实例路径字典序；同级同名实例不允许；不依赖 `unordered_map` 迭代序）；零延迟 pair 的跨单元传播可能因 tick 相位需要多拍，契约不对固定拍数作隐含承诺；测试必须使用有界 tick watchdog（以最大 tick 数为断言上界，不得按配置 latency 写死无界循环），并显式断言观察结果。生产运行期 watchdog 不在 v1 契约（若后续需要，另立 backlog/ADR）。


## 5. 层次化 TlmUnit 与 JSON 拓扑契约

### 5.1 唯一递归端点解析器（任意深度）

- **唯一实现**：合并当前多份 `parsePortSpec` 为一份**递归端点解析器**，供 Step 5 latency 检查、Step 6、Step 7c、声明期 Bundle 越壳守卫、全树环检测共用（⛔ 禁多份首点切分实现漂移；五处入口共用同一函数，对同一非法路径给一致错误）。TlmUnit 端点绕开 `ConnectionResolver` 自动建 VC 端口路径。
- **端点语法**：`instance_path.port_label`；`instance_path` 由任意层嵌套实例名组成（`a.b.c`），最后一段是端口标签；**实例名与端口标签均不得含 `.`**；端口标签按 §3.2（非空、非纯数字、实例内唯一）。**v1 无 `/` 根锚点语法**；顶层作用域即根相对，嵌套 inline `connections` 只能引用本作用域及其子孙实例（不能回引祖先/根）。
- **作用域解析**：连接声明在**所在配置作用域**解析：顶层 `connections` 相对顶层根；某 TlmUnit 条目的 inline `connections` 相对该 TlmUnit 的内部实例命名空间。解析器递归遍历嵌套实例（经 `internal_factory`/`PortManager`）直到最终端口 owner；支持任意深度（**仅 TlmUnit Packet 平面**取消单层 exposed 限制）。
- **校验适用范围（防零回归误伤）**：共用解析器中的**非纯数字/禁点标签、角色校验、`latency != 0` 硬错误仅作用于 TlmUnit Packet 端点**；非 TlmUnit 既有端点保留 `module.<数字索引>`（如 `xbar.0`）与既有 exposed latency 口径。**非 TlmUnit 既有端点**（单段 `module.port` 与跨容器 dotted 路径）维持 `ADR-X.21` D3 / `ADR-X.22` D4（`V22-12`）与主 spec `tlm-unit-endpoint-classification` 的 `WARN+continue` / wildcard 语义**零回归**（不新增严格化；严格化仅限 TlmUnit Packet 端点）。
- **连接角色**：JSON `src` 必须解析到 Initiator、`dst` 必须解析到 Target；写反/同角色给专属角色错配消息并硬错误（含完整路径）。
- **边界别名**：`TlmUnit` 的 `outputs`/`inputs` 作为**角色无关**别名映射 `external_label → 内部端口路径`（`outputs`/`inputs` 共享同一对外标签命名空间）；别名解析**递归**（多层级联），最终必须落到 `TlmUnitPacketPort*`；Bundle/ChStream 目标继续硬错误（既有声明期 + 连接期守卫升级为递归覆盖）。同一子树内**兄弟同名别名冲突/歧义**、**别名与本单元自身 C++ 端口标签同名** ⇒ 硬错误（不得按 `unordered_map` 序取首个）；别名循环（单单元内跨层级联）⇒ 硬错误；**解析上限为固定常数**（由实现声明并在文档化），超出 ⇒ 硬错误。
- **装配期硬错误**：端点未解析/拼错、非法标签/含点、角色错配、重复绑定同一端口、别名循环/超过解析上限、跨层环、Bundle 越壳；**错误消息最小字段集**：完整实例路径 + 端口标签 + `handle`（若适用）+ 状态 + 本地在途表条目摘要（可观测性，V25-9 断言按此字段判定）。
- **父子边界语义（v1 明确）**：
  - 逻辑父模块的**自身对外端口 ↔ 子端口** **不得**用 `on_assembled()` `PortPair` 桥接（`SimplePort` 单 pair 绑定 + Step 6/7c 先绑 / Step 9 `s_bind_guard` 下构造 pair 必抛冲突；见 ADR-X.25 选项 G）；只能走：① 纯结构容器用 `outputs`/`inputs` 递归别名（或上层全路径）直达最终子端口；② 父模块设**独立内部端口**与子端口建 `PortPair`（该 pair 边入环图并承载请求/响应双向投递）；父在「对外端口 ↔ 该内部端口」间的 C++ 转发经 `tick()` 实现并登记逻辑边（逻辑边与 `PortPair` 边分别入图，不重复）。
  - `collectExternalPairs()` 仅用于**不外露的内部 pair**（如壳内 ChStream pair），不得用于父对外端口桥接。
  - **父 inline `connections` 引用父自身端口在 v1 明确不支持**（有意范围外）。
- **跨层环检测（根级全树，端口粒度节点 + `AssemblyContext`）**：
  - 判环图**顶点唯一键 = 稳定 `(unit_path, port_label)`**（`unitName()` 仅用于 witness 路径展示）；
  - **按 `ADR-X.24` 装配域汇总**：各层 factory 在 Step 9 / `on_assembled()` 之后把端口粒度有向边（含 `TlmUnitPacketPort*` 的 `PortPair` 边与已登记逻辑边，**排除仅 ChStream 的 pair**）按 **`(owner, generation)` 归属**写入共享 `AssemblyContext`（`assembly_context()`），并在该 factory `instantiateAll` 入口按代整批撤销（与 `ADR-X.24` D2 清理点 1 同构，防二次装配残留边假阳性）；**仅由未注入的自建根 factory** 在提交 `instances` 前统一两桶判环（⛔ 不得用 `host_ == nullptr` 猜根，遵从 `ADR-X.24`）；`ModuleFactory::detect_cycle` 公开形态（static 纯函数 / const 入参 / 同输入同输出 / 不改入参边表）保持不变；
  - `PortPair` 边：canonical pair 在 Request 桶加 `src_port→dst_port`、Response 桶加 `dst_port→src_port`；legacy 单向 pair 只加该方向单边；各层 factory 采纳的 hook pair 同样纳入；
  - 逻辑转发边：任何模块通过 C++ 逻辑在自身端口间做 Packet 转发（无 `PortPair` 边）时，SHALL 通过基类提供的逻辑边登记 helper 声明，在同向桶连接本单元 `in_port→out_port`（Response 桶反向）；未登记属契约违约；
  - **端口粒度**使转发链（如 `U.i→A.t_in→A.i_out→D.t`）为无环链、单元内独立多通道不产生假环，同时精确捕获跨层环与真自环；
  - **层间分工**：层内 per-layer 环检测保留为**提前失败**（同端口粒度 + 两桶，命中即止不重复报）；跨层环由根级全树检测收口；
  - 环检测/失败输出完整跨层路径（witness）；跨层环 SHALL 硬错误（取代 ADR-X.22 D7「跨层环范围外」）。

### 5.2 多实例 / 多 bank 与蓝图

- JSON `modules` 可重复实例化同一 `TlmUnit` 类型（不同 `name`）作为多 bank；每实例独立 `internal_factory`、内部 ChStream 状态/端口绑定（沿用并扩展 D5 多实例隔离判据）。
- **通用 TlmUnit 蓝图基座**：蓝图加载/契约校验下沉 `TlmUnit` 基类（或强制调用的基类 helper），**单次** `instantiateAll` 前合并/决定 inline `modules` 与蓝图；复用 `doc16 §3.3/§3.6` 蓝图契约（非空 `modules`、禁 `outputs`/`inputs`、`JsonIncluder`）；类型级默认蓝图注册表（`ModuleFactory::registerBlueprint`）与实例 `params.template` 覆盖/空抑制语义可复用；蓝图描述内部组成与内部 `connections`（`connections` 必须保留，不得丢失）。
- **冲突规则**：同一 TlmUnit 条目同时声明 inline `modules` 与**生效蓝图**（非空 `params.template` 或类型默认蓝图）⇒ 装配硬错误（单真源；不允许 `CepMeshInterconnect` 式基类+二次 `instantiateAll` 覆盖实例表）；**`params.template=""` 显式空串抑制默认蓝图 + inline `modules` 属合法抑制**（沿用 `blueprint_contract.hh::resolve_blueprint_path` 既有语义）。`params`/`template` 读取依赖 `param_admission` 白名单（`ADR-X.17`）；新 TlmUnit 子类若消费 params 必须登记准入。
- 多实例复制不要求额外 `count` JSON 语法作为 v1 契约（显式重复条目或既有蓝图复制工具均可；注意既有 `copy_blueprint_instances` 会清空 `connections`，通用蓝图不得依赖该有损工具；若未来引入批量语法/修正工具，另立补充决策）。
- 蓝图内部 `connections` 支持的子模块连接遵循 §5.1 解析器；蓝图不声明外部端口；宿主用别名/路径连接内部端口。

### 5.3 端口分桶与环检测方向规则

- 端口连接模式见 §3.1：canonical 双向 pair 产生 Request 边 `Initiator→Target` **和** Response 边 `Target→Initiator`；legacy 单向 pair（Initiator 携带 `PacketDirection`）只产生该方向的单条边（现行行为）。
- 两个方向子图分别判环（保持 PPR-18：两桶都检查后统一失败、各取至多一个 witness）；根级汇总全树边且**按端口粒度建点**（§5.1）；逻辑转发边按同向桶加 `in_port→out_port`（Response 桶反向）；缺失/非法模式属性 ⇒ 装配期硬错误（⛔ 不得静默丢边漏检）。
- 既有非 TlmUnit 端点行为、ChStream 路径零回归；TlmUnit Packet 连接 `latency != 0` 仍硬错误（§7）。

## 6. 内部 ChStream/Bundle 与参考模块边界

- `TlmUnit` 子类可自由包含任意 `ChStreamModuleBase` 模块与任意 Bundle 类型逻辑；可通过 C++ 组合或 inline JSON `modules` / 蓝图创建内部模块；内部 ChStream 连接可按现有方式（C++ 或内部 `connections[]`）实现，框架不要求泛化的内部 Bundle 拓扑契约。
- 可选通用 helper（Packet ↔ ChStream 适配、codec、端口接线辅助）可降低样板代码，但**不强制**所有模块使用；模块可自行实现边界编解码（参考 `TlmUnitPacketShell`）。
- Bundle 永不向外暴露；`TlmUnitPacketShell` 的 Cache 业务映射/单在途实现保留为**Cache 参考实现**；其范围措辞不限制其他 `TlmUnit` 子类。
- **基类最小 helper 面（模块作者无需手写四角色账本）**：`TlmUnit` 基类 SHALL 提供可调用的最小 helper 集合 —— 端口/模式声明、请求入口预检/本地表建项、响应配对与根所有者收口、`do_reset` 排空、逻辑边登记、蓝图单次装配；蓝图内嵌套 `SimModule` 的递归 `simulate_instantiate` 与 `template` 的 `param_admission` 由基类统一登记；子条目清理可借 `TransactionTracker::get_children` 等现成 API。模块作者按 helper 使用即可满足 §4 运行时契约。
- **典型模块（V25-11~18）交付形态**：至少以可编译参考实现（`examples/` 或 `include/tlm_legacy/` 之一，落点由实施 change tasks 指定，并列出 `--list-types` 预期增量白名单）交付，不得仅为内联测试夹具；可复用参考实现与验收测试均须覆盖对应 V25 判据。
- 既有 codec/`TxnBlock`/所有权规则（`ADR-X.20`/`X.21`/`X.23`）继续适用；`include/core/tlm_unit_codec.hh` 身份语义不变。

## 7. 时延与背压范围（v1）

- TlmUnit Packet 端口连接在 v1 采用**零延迟注册投递**语义（`send` 同步入队、`tick` drain；沿用 `ADR-X.21` 既有语义，**不等于**响应必须同步当场返回——模块可在后续 `tick` 处理请求/回响应）；`connections[].latency != 0` 维持装配期硬错误（ADR-X.21 D4），**仅作用 TlmUnit Packet 端点**（非 TlmUnit 既有 exposed latency 口径零回归）。dotted/递归路径连接同样受该检查（不得绕过）。
- v1 **不承诺**非零 latency、端口 FIFO 背压、send 失败重试（retry）或 EventQueue 调度事务；模块内部可自行实现队列/状态机，但不构成框架级端口契约。无背压端口入向队列在 v1 **无界**（不提供容量/拒绝语义）。
- 现有内部 ChStream tick 推进不受影响。未来是否支持 cycle 驱动/时序端口、可配置背压与延时，另立调研/ADR；本契约不提前引入相应 JSON 字段/API 保证。

## 8. 验证判据与能力阶梯（V25-1 ~ V25-18）

验证必须同时覆盖正控、负例与零回归；判据实现落点由后续 change 的测试承载。每条均须带可机判断言与决定性负例/变异；仅装配成功或池计数不算充分证据。**本节为判据细则唯一规范源**（ADR-X.25 Verification 为索引摘要，冲突以本节为准）。

> **判据回填（2026-12-22 · architect）**：V25-1~V25-18 已按 `.rddf/reviews/cpptlm-tlm-unit-general-infrastructure-v25-mapping.md`（逐条 change AC 映射 + 测试载体 + M1~M6 代码级变异）与 `docs/validation/2026-12-20-tlm-unit-v25-verification.md`（索引）逐条勾选；判据文本零变更。横向门禁（V25-9）证据 = v25-mapping §0（`[tlm_unit]`/`[pcie]`/`[cep]`/`[dgpu_soc_timing]`/`[simmodule],[chstream],[phase6]` 全绿、Debug+ASan 2836 cases 0 UAF、冻结面零 diff）。

### 8.1 单项判据

- [x] **V25-1 通用基类与内部任意 ChStream/Bundle**：非 `TlmUnitPacketShell` 的自定义 `TlmUnit` 子类可在 C++ 中声明自己的 Packet 端口并包含任意 `ChStreamModuleBase` + 自定义 Bundle 内部逻辑；JSON 实例化并完成外部 Packet ↔ 内部业务往返，断言**非零 address/data 与读写 `cmd` 逐字段值**（含逐字段变异可判红：删 address/删 data/is_write 恒真）；Bundle 不出现在外部端口；无需通用壳。
- [x] **V25-2 端口声明与语义**：C++ 声明 ≥2 种标签的多个 Initiator/Target 端口；JSON `connections[]` 仅按 `inst.port` 引用；标签非法（含 `.` / 纯数字 / 重复 mirror 标签覆盖）硬错误（仅 TlmUnit 端口；非 TlmUnit 既有 `module.<数字索引>` 如 `xbar.0` 零回归）；Initiator↔Target 角色匹配（`src` 为 Initiator、`dst` 为 Target；写反/同角色给专属错误消息）；TlmUnit Packet↔ChStream 直连硬错误；canonical 双向 pair 与 legacy 单向 pair **各有显式正向声明通道且仅挂 Initiator 单端**；未声明模式、legacy 漏声明方向/模式标记（不得缺省升级为 canonical）、同时声明两种模式均装配必红；canonical 声明不破坏 `TlmUnitPacketPortInitiator` 4 参 `= delete`（AC-6 编译期断言）；`Packet::type` 为运行时方向真源；`TxnBlock` 8 字段往返不变；端口所有权/池计数零泄漏。
- [x] **V25-3 同级 TlmUnit JSON 拓扑**：≥2 个自定义 TlmUnit 模块（含 requester/responder/forwarder）仅通过 JSON `connections[]` 建立多端口同级拓扑；canonical Initiator↔Target pair 完成请求→响应正向与**同 pair 反向回程**（非分端口）；**纯 JSON** 连接 `TlmUnitPacketShell`（`req_in`+`rsp_out`）与已注册 TlmUnit 对端做真实业务往返（空连接加载不算兼容证据）；重复绑定硬错误；**悬空端口**定义为「JSON 端点不可解析」硬错误（声明但未连接的 C++ 端口不在此列，运行期未绑定 `send` 抛 `TlmUnitBoundaryError`；既有空 `connections` 示例保留）；`latency != 0` 硬错误且零延迟正常路径通过。
- [x] **V25-4 多入端口与回程路由**：TlmUnit 声明 ≥2 个 Target 端口（无单入限制）；不同入端口请求的响应按 handle 返回**正确来源端口**（无串扰）；转发单元入→出→回程路由正确；**同一 handle 从两个 Target 端口在途到达 ⇒ fail-loud 冲突且冲突预检先于 `decode_external_request`**（不得先污染根所有者全局拓扑字段）；**请求入口守卫仅角色 3/4**：已收口/复位后的 `Late` 请求排空、不转发、不重新建账，`Unknown` 请求与 `handle == 0` 到转发方/终端均 fail-loud；守卫只读（不 upsert/不分配，方向错包仍报方向诊断）；角色 1 `inboundMode()==ingress` 白名单 `handle==0` 仍自动分配登记（不被 `Late` 排空）；根所有者在收响应后收口全局账本、下游终端应答方不得提前 `remove` 全局条目或子条目（拆分/聚合走 `complete_child`）；本地记录/全局账本清理、池基线回归；旧单入 `TlmUnitPacketShell` 示例仍通过。
- [x] **V25-5 单元自发事务**：无外部入向请求时，TlmUnit 内部逻辑（`tick()` 驱动）经 Initiator 端口发起自发事务：分配唯一 handle、默认 `parent=0`/`sibling_total=1`/`completion=NONE`，响应经同一 Initiator 端口返回并送达内部完成上下文；自发与入向事务可并存；完成后 `TransactionTracker::ledger_size()` 回基线且不误删他人条目；复位/错误时根所有者经记录的拆分关系（如 `get_children` 子树枚举）清理其派发的全部在途子条目（不产生幽灵项）后 `ledger_size()` 回基线；**错误路径**（decode/send/业务校验失败）与**异常中途抛出**后本地 active 表/端口队列/池清零断言；未知/重复响应（以根所有者本地墓碑为准 ⇒ 抛）vs 复位后迟到响应（排空不投递、不抛）分别断言；无泄漏。
- [x] **V25-6 多 outstanding**：同一 TlmUnit Packet 端口/链路 ≥2 笔 outstanding，响应**乱序**返回逐 handle 正确配对（含混合多入）；逐 handle 断言 `cmd` + payload（专杀 `last_completed_cmd_` 单标量）；**同 `tick()` 调用栈内立即回响应（重入）**与异步乱序响应均正确配对；不触发单 outstanding 错误、不丢响应、本地/全局账本清理；旧壳内单在途 ChStream 语义不受影响；测试用有界 tick watchdog（以最大 tick 数为断言上界）。
- [x] **V25-7 层次化 JSON 连接（多层级）**：2~3 层 TlmUnit 嵌套；给出作用域相对路径与全路径的具体 JSON 示例并跑通（v1 无 `/` 根锚点，顶层即根相对）；顶层/父层 inline `connections` 连接子/孙层端口；`outputs`/`inputs` 别名（角色无关）多层递归解析到孙层 Packet 端口并成功外部连接；补负例（**TlmUnit 端点**）：缺失路径、兄弟容器同名别名冲突、别名与自身端口同名、含点标签、dotted 路径 `latency != 0`、别名循环、超解析上限、跨层环、**已登记 C++ 逻辑转发边跨层闭合成环**均硬错误且消息含完整路径；合法跨层双向 pair 与含 C++ 逻辑转发的多跳无环链正控通过（端口粒度节点：转发链不误拒、独立多通道不产生假环）；**非 TlmUnit 旧路径零回归**（单段 `module.port` 与跨容器非 TlmUnit dotted 路径维持 `WARN+continue`/wildcard 语义，与改动前一致；`xbar.0` 数字索引与既有 exposed latency 不变）；Bundle 越壳仍拒。
- [x] **V25-8 多实例/多 bank 蓝图复用**：同一 TlmUnit 类型/蓝图实例化 ≥2 个 bank；各实例内部 ChStream 状态与端口绑定独立互不串扰（地址/数据/状态修改互不影响）；JSON 分别连接不同 bank；蓝图 `modules`/内部 `connections` 生效且蓝图不含 `outputs`/`inputs`；补负例：inline `modules` 与 `params.template` 冲突硬错误、注册默认蓝图与实例覆盖/空抑制语义；每 bank 独立 `do_reset`（在途包排空、状态清空、互不影响；单 bank reset 不重置全局 handle 水位、邻 bank 在途正常完成，迟到响应按 `Late` 排空且入口守卫不复活账本）；异常中途抛出后本地项/队列/池清零；池计数清零。
- [x] **V25-9 零回归与冻结面**：既有 `[tlm_unit]` 全量（含 P5 leaf-shell / json-assembly / packet_plane / poc / blueprint 等）在**新模型口径下**全绿（允许实施 change 内同步改写因 D25-2/D25-4 口径变更必然翻红的既有断言——`packet_plane` PPR-12 层上限、`directional_cycle` DC-AC7 文案 / DC-AC12 边表形态，覆盖不得减少）+ `[pcie]`/`[cep]`/`[dgpu_soc_timing]`/`[simmodule]`/`[chstream]`/`[phase6]` 全绿；Debug+ASan（过滤 `~[vram_ctrl]` 已知测试侧问题）0 UAF / 0 F-3 端口泄漏（对齐 V23-4）；`--list-types` 无意外增删（V25-11~18 参考实现若有新增类型按白名单）；4 冻结头（X.22 V22-20 真实路径：`include/abi/cpptlm_emulator.h`、`include/tlm_legacy/gpu/pcie_endpoint_tlm.h`、`include/bundles/pcie_bundles_tlm.hh`、`include/tlm_legacy/gpu/pcie_display_device.hh`）+ 23 ABI + `include/core/tlm_unit_codec.hh` 身份语义零 diff；`TxnBlock` 8 字段不变；旧 `TlmUnitPacketShell` 示例配置可加载运行；失败/环检测输出含完整路径与本地在途表（可观测性）。
- [x] **V25-10 时延/背压范围与确定性钉死**：TlmUnit Packet 连接 `latency != 0` 装配硬错误（含 dotted/递归路径；仅 TlmUnit 端点）；无 retry-queue/timing API/JSON 键承诺；内部 ChStream tick 行为不变；`TlmUnit::tick()` 子模块顺序按**单一稳定规则**（完整实例路径字典序）可复现（不依赖 `unordered_map`），不同注册顺序装配同一拓扑的 tick 序列一致；跨层/多跳测试带有界 tick watchdog；未来时序扩展须另立 ADR。

- [x] **V25-11 L0 透传/变换模块（无状态）**：自定义 `TlmUnit` 子类实现 1 Target + 1 Initiator 零延迟同步直通/字段变换（改写 `cmd`/address 或 payload 编解码转换）；C++ 声明端口、JSON 连接对端；正/反向请求与响应逐字段断言（直通/变换变异各自判红）；无需内部 ChStream 即可达标；端口所有权/池计数零泄漏。
- [x] **V25-12 L1 分流/汇合模块（1→N splitter + N→1 merger）**：自定义 `TlmUnit` 实现 `1 Target → N Initiator` 按地址/类型分流与 `M Target → 1 Initiator` 按 handle 汇合并回正确来源端口；同级 JSON `connections[]` 组装；断言多路响应无串扰、同 handle 冲突 fail-loud、汇合回程正确（落地 V25-4 多入判据）。
- [x] **V25-13 L2 仲裁/交叉开关模块（N Target ↔ M Initiator）**：自定义 `TlmUnit` 实现路由表 + 仲裁（固定/轮询）与多 outstanding 乱序响应按 handle 配对；断言路由正确、逐 handle `cmd`+payload（杀单标量）、乱序不丢不错配、有界 tick watchdog（落地 V25-3/4/6）。
- [x] **V25-14 L2 有状态服务模块（tick 驱动状态机 + 自发事务）**：自定义 `TlmUnit` 内部状态机（计数器/FIFO/周期生成器）由 `tick()` 驱动经 Initiator 端口自发事务，可与外部入向事务并发；断言默认根事务身份、完成归属/账本收口、复位清状态与在途、无泄漏（落地 V25-5/6）；另以无自发但有状态响应模块（寄存器类）作正控区分。
- [x] **V25-15 L3 层次化多 bank 系统**：顶层 `TlmUnit` 嵌套 2~3 层子模块（如 top → bank 阵列 → leaf）+ 蓝图/同类多实例复制实现 ≥2 bank（**至少一组经蓝图实例化**，蓝图与同类多实例均须被覆盖）；JSON 作用域相对路径 + 递归别名连接；断言各 bank 独立互不串扰、跨层连接/别名/环检测正负例、外部只暴露 Packet 且 Bundle 不越壳、每 bank 独立 `do_reset`（落地 V25-7/8）。
- [x] **V25-16 L1 最小读写事务链（端到端协同）**：读写事务发生模块（自定义 `TlmUnit`，发起写/读事务并校验读回数据）→ 透传/变换模块（零延迟 link 注册投递转发或字段变换）→ 内存接收模块（有状态应答：写存数据、读回数据）→ 响应沿同一 pair 反向回发生模块；三者 C++ 声明端口、JSON 仅配连接；断言先写后读逐字段（address/data/cmd/is_write，变异各自判红）、handle 配对、**同 tick 调用栈立即回响应（重入）**与乱序响应均正确、无串扰、账本/池计数回基线。
- [x] **V25-17 L2 多入口并发读写拓扑（端到端协同）**：≥2 个读写事务发生模块（含一个自发事务发生模块）→ 分流/汇合与仲裁/交叉开关模块 → ≥2 个内存接收模块；并发多 outstanding 且响应乱序；断言响应按 handle 回**正确来源模块**、读写值互不串扰、同 handle 冲突 fail-loud、自发与入向事务并存、账本/池回基线、有界 tick watchdog。
- [x] **V25-18 L3 层次化多 bank 端到端系统（端到端协同）**：顶层 `TlmUnit` 层次容器（递归别名/全路径 JSON 连接）封装 ≥2 bank（每 bank 内含透传+内存接收子模块；**至少一组经蓝图实例化**，蓝图与同类多实例均须被覆盖）+ 顶层读写事务发生模块；断言跨层读写事务端到端正确、各 bank 状态独立、每 bank 独立 `do_reset`（在途排空、互不影响）、外部只暴露 Packet 且 Bundle 不越壳、跨层环/别名负例 fail-loud。

### 8.2 简单 → 复杂能力阶梯（验证对齐）

| 级别 | 可构建的系统形态 | 典型逻辑模块（§8.1 V25-11~15） | 端到端协同示例（V25-16~18） | 对齐判据 |
|---|---|---|---|---|
| **L0 单模块** | 一个自定义 `TlmUnit` 逻辑/IP 模块（内部任意 ChStream/Bundle 逻辑）经 Packet 边界工作 | V25-11 透传/变换模块 | — | V25-1, V25-2, V25-11 |
| **L1 简单拓扑** | 多个 TlmUnit（requester/responder/forwarder，多端口）仅用 JSON `connections[]` 互连并完成请求/响应 | V25-12 分流/汇合模块 | V25-16 最小读写链（发生→透传→内存接收） | V25-2, V25-3, V25-12, V25-16 |
| **L2 并发事务** | 多入端口 + 单元自发请求 + 多 outstanding 乱序响应在同一系统中共存 | V25-13 仲裁/交叉开关模块；V25-14 有状态服务模块 | V25-17 多入口并发读写拓扑（多发生→分流/汇合/仲裁→多内存 bank） | V25-4, V25-5, V25-6, V25-13, V25-14, V25-17 |
| **L3 层次化系统** | 多层嵌套 TlmUnit + 递归别名边界 + 多 bank（同类实例复制）+ 跨层环/绑定校验 | V25-15 层次化多 bank 系统 | V25-18 层次化多 bank 端到端系统 | V25-7, V25-8, V25-15, V25-18 |
| **横向门禁** | 旧功能/契约全量零回归、冻结面不变、零延迟/背压边界明确 | — | — | V25-9, V25-10 |
