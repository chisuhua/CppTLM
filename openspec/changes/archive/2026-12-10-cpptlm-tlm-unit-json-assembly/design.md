# cpptlm-tlm-unit-json-assembly · Design

> 决策真源 = `docs/adr/ADR-X.22-tlm-unit-assembly-surface-contract.md`（D1~D8 + V22-1~V22-23）。本文只记录**实现选择**与**回滚/守卫边界**，不重述决策。

## 1. 契约面（delta spec）

`openspec/changes/cpptlm-tlm-unit-json-assembly/specs/tlm-unit-assembly-surface/spec.md`（`## ADDED Requirements`，11 个 requirement）：

| Requirement | 对应 |
|---|---|
| `tlm-unit-port-declaration` | D1 / V22-1~3 |
| `tlm-unit-assembly-hook` | D2 / V22-4~5 |
| `tlm-unit-assembly-hook-failure` | D2 / V22-6~8 |
| `tlm-unit-connection-layering` | D3 / V22-9~11 |
| `tlm-unit-endpoint-classification-order` | D4 / V22-12~13 |
| `tlm-unit-binding-source-discriminate` | D3b / V22-14 |
| `tlm-unit-parent-chain` | D5 / V22-15~16、V22-23 |
| `tlm-unit-assembly-production-types` | D6 / V22-17 |
| `tlm-unit-leaf-adapter-registration` | B-3 / V22-18 |
| `tlm-unit-frozen-surface` | V22-20 |
| `tlm-unit-cross-layer-name-uniqueness` | B-7 / V22-21 |
| `tlm-unit-inline-modules-exclusive` | B-6 / V22-22 |

⚠️ **V22-19 / V22-19b 不在此 delta 重复**：per-layer 环检测（V22-19）已由 `cpptlm-tlm-unit-subtopology`（AC-10）+ 本 ADR `:125/:127` 覆盖；方向维度（V22-19b）已由 `cpptlm-tlm-unit-directional-cycle-detection`（2026-12-08 归档）覆盖 ⇒ 本 change 只**验证钩子所建 pair 已入图**（AC-12）。

## 2. 实现选择（ADR 留白项）

### 2.1 D3b：落 `binder tag`（方案 ①）

`SimplePort` 增加**最小可诊断字段**（`binder_tag` 枚举 / peer 名），`PortPair` 构造时写入。判定：

- 壳 `on_assembled()` 绑定集 ∩ exposed 可达集 = ∅；
- 冲突时按 tag 区分「壳自接」vs「外层双写」⇒ 硬错误；
- ⛔ 不用 `isBound()` 单布尔承载（AC-8 明令）。
- ⚠️ 只加可诊断字段，**不加新禁令**；`PortPair`/`SimplePort` 不在冻结面 ⇒ 不撞 A-13。

#### 2.1.1 方案 A 的具体落点（跨层 link 登记 = 端口上的 binder 状态）

**四条机制前提（已逐条取证）**：

1. **单一端口族**：`ChStreamInitiatorPort : MasterPort` · `ChStreamTargetPort : SlavePort` ·
   `TlmUnitPacketPortInitiator/Target : Master/SlavePort` · `ShellInletPort : SlavePort`
   ⇒ 全部派生自 `SimplePort` ⇒ **一个 binder 字段覆盖 ChStream 平面与 Packet 平面**。
2. **跨层对象同一性**：Step 7a 以 `pm.mirrorExistingDownstreamPort("req_out", req_out_vec[i])`
   把**同一个** `ChStreamInitiatorPort*` 同时放进 `ch_req_out[]` 与该对象的 `PortManager`
   ⇒ 内层 L3（Step 7b 用 `ch_req_out[]`；Step 6 用 `PortManager`）与外层 exposed
   （Step 7c 用 `getInternalOutputPort()`）落到**同一 `SimplePort*`** ⇒ peer 比对跨层成立。
3. **时序**：外层 Step 4.5 → 内层 `instantiateAll`（Step 6/7b/7c + Step 9 钩子）→ 外层
   Step 5/6/7b/7c ⇒ **内层绑定恒早于外层校验** ⇒ 外层可读到内层留下的 binder 状态。
4. ⚠️ **顶层壳的钩子在本层 Step 9** ⇒ 晚于本层 Step 7c ⇒ 钩子重绑**不在**外层守卫覆盖范围内。

⇒ 结论：**不需要新 registry 对象**；跨层登记的载体就是端口自身的 binder 状态
（`SimplePort::pair` 指针跨 factory 可见，同进程同对象）。

**既有覆盖与真实缺口（逐点核对 `module_factory.cc`）**：

| 场景 | 现状 | 本 change 的动作 |
|---|---|---|
| **正向**：内层 L3 先绑 → 外层 exposed 再绑（禁令① 同 link 双写） | ✅ **已覆盖**：Step 7c 的 `isBound()` 守卫（`module_factory.cc:2011`）已硬错误 | **只增强消息**：带绑定来源 + 区分「同一 link 双写」/「同一端口异 peer」 |
| **反向**：外层 exposed 先绑 → 壳钩子随后重绑 | ❌ **静默覆盖**（`PortPair` ctor 无条件 bind） | **新增**：钩子执行期作用域化 bind guard（§2.1.2） |
| **同层**：Step 6 已绑 → 壳钩子重绑 | ❌ 静默覆盖 | 同上（guard 与层无关） |
| **来源可判定**（D3b 明令 ⛔ 不得用 `isBound()` 单布尔承载） | ❌ 无来源信息 | **新增** binder source tag |

- **字段**（`include/core/simple_port.hh`，纯增量，不改既有语义）：
  - `enum class BindSource { kNone, kInnerAssembly, kOuterExposed, kShellHook, kTopLevelAssembly, kManual }`
  - `bind_source_` + `boundPeer()`（peer 由 `pair->side_a/side_b` 推导）；
  - `PortPair` ctor 增加**带默认值**的第三参（source）⇒ 既有 12 处构造点零改动。
- **打标时机**（由 factory 自身上下文判定层）：
  | 绑定来源 | 打标 | 上下文 |
  |---|---|---|
  | 内层 L3（父 inline `connections`，child↔child） | `kInnerAssembly` | `host_ != nullptr`（嵌套层 factory） |
  | 外层 L2 + 外层 `connections`（exposed 路径） | `kOuterExposed` | `host_ == nullptr` 且端点经 exposed 解析 |
  | 顶层 ChStream（Step 7b） | `kTopLevelAssembly` | 顶层 factory 的 ChStream 路径 |
  | 壳 `on_assembled()` 内的绑定 | `kShellHook` | 由壳自身建 pair 时显式指定 |
- **禁令① 检出**（同一 link 不得既在 L3 又在 L2 + 外层）：外层建 pair 前取 `internal_port` 的
  既有 binder 状态 —— 既有 peer **==** 本次对端 ⇒ **同一 link 双写**；既有 peer **≠** 本次对端
  ⇒ **同一端口异 peer**；两者均硬错误，**消息须含既有 source**（⇒「壳自接」与「外层双写」可区分）。
- **生效范围**：⛔ 不改全局 `PortPair` 构造语义（既有 `PortPair` ctor 仍无条件 bind）；
  新守卫只在**钩子执行期**与**装配器建 pair 的 TlmUnit 相关路径**启用
  （非 TlmUnit 端点 ⇒ 零变化，X.21 D3 口径）。
- **零回归风险点**：Step 6 / Step 7c 的既有 `isBound()` 守卫**保留**，仅升级为**带 source 的消息**
  ⇒ 硬错误语义与判定范围**不变**；纯 ChStream 既有路径不新增硬错误
  ⇒ `dgpu_board_v1` / nested 2/3level / `apu_soc` 行为不变。

#### 2.1.2 反向冲突：作用域化 bind guard（钩子路径）

⚠️ **顶层壳的钩子在本层 Step 9** ⇒ 晚于本层 Step 7c ⇒ 「外层先绑、钩子随后重绑」这一**反向**冲突
无法由外层检出（外层已跑完）⇒ 需在钩子执行期间启用**作用域化守卫**：

- `SimplePort` 增一个**线程局部**开关 `s_bind_guard`（默认关）；
- `ModuleFactory` 在调用 `on_assembled()` **前后**开/关该开关（作用域化 ⇒ 装配器其它路径不受影响）；
- 开关开启期间，`PortPair` ctor 检测到任一端 `isBound()` ⇒ 抛 `std::runtime_error`
  ⇒ 被 Step 9 的 `try/catch` 吞并 ⇒ `instantiateAll` 返回 false + stderr（含壳名/组件名）⇒ **硬错误**；
- ⛔ 开关关闭时 `PortPair` ctor 行为与现状**逐字节等价** ⇒ 既有 12 处构造点零影响。

⇒ 两个方向都有检出：**正向**（钩子先绑 → 外层 7c 既有守卫命中，消息增强带 source）；
**反向**（外层/Step 6 先绑 → 钩子期 guard 抛错）。

### 2.2 D5：`set_host` + `add_child` 幂等

- 新增 `ModuleFactory::set_host(SimObject*)`，由 `SimModule` 构造后设置；
- 挂点 = `instantiateAll` 内（Step 4.5 之后 = Step 4.6 段），⛔ 不挂 `SimModule::simulate_instantiate`；
- `add_child` 非拥有 + 幂等（重复装配不重复 push）；
- **挂载范围 = 全量 `object_instances`**（SimModule + 普通 `SimObject`），**不是**仅 `module_instances`。
  `ChStreamModuleBase : SimObject` ⇒ leaf 可以是 plain object（如 `MemoryTLM` 走
  `REGISTER_CHSTREAM` ⇒ `registerObject`，只进 `object_instances`）。漏挂 ⇒ `SimObject::reset`
  只走 `children_` ⇒ 层次 reset 跳过 plain-object leaf（V22-15「递归覆盖 leaf」不成立）。
- ⚠️ **不变量**（复审 §9.3b SHOULD_FIX ② 登记）：`children_` 当前**唯一**消费者是
  `SimObject::reset` 的层次递归（`getChildren()`/`has_children()` 无消费者）⇒ 挂载范围放宽到
  全量 `object_instances` 今日无副作用。⇒ **若将来新增 `children_` 消费者**（tick 驱动 / 析构序遍历等），
  **必须先复核本挂载范围**（否则作用面会静默扩大）。
- **reset 双复位判定**：`SimObject::reset` 走 `children_`、`SimModule::tick` 走 `internal_factory`
  ⇒ 两条路径不重叠；全仓 `do_reset` 覆写均不自递归内部 ⇒ 加链后仅多一次**正确**递归。
  （`add_child` 幂等 ⇒ `module_instances` 与 `object_instances` 的重叠不重复 push。）
- **B-4 失败撤销**：钩子失败通道与 B-3 两条新硬错误路径都 `ModuleGroup::eraseInstance(name)`
  （只摘表不 delete，⛔ 不用会 delete 的 `unregisterInstance`）。

### 2.3 D2：钩子异常吞并 vs 运行期异常

装配期 `on_assembled()` 异常 ⇒ catch ⇒ `return false` + stderr（含壳名/组件名）+ 撤销本层 `registerInstance`；运行期 `TlmUnitBoundaryError` 仍抛穿（不改）。

### 2.3b D3(b)：父 inline `connections` 引用父自身 ⇒ 硬错误

- 内层 factory（`host_ != nullptr`）处理父 inline `connections` 时，端点的**模块名 == 宿主名**
  ⇒ 硬错误（此前该引用在 `module_instances` 中查不到 ⇒ 静默丢弃）。
- ⛔ 只判「模块名 == 宿主名」这一条；端点端口名不做任何额外解释
  ⇒ 零误伤面（子模块名与宿主名同名属非法 JSON，另由既有唯一性口径覆盖）。
- 依赖 U3 的 `set_host`（无宿主指针则内层 factory 无从知道父是谁 ⇒ 本项必须排在 U3 之后）。

#### 2.3b.1 判定点必须在**原始端点串**（展开之前）—— Step 6 端点展开的语义陷阱

⚠️ **实测踩坑**：把判定放在 Step 6 的 `src_names` 展开**之后** ⇒ 判据**永不触发**
（消息未出现、只看到上层 `nested assembly failed`）。根因 = Step 6 的端点展开语义：

| 事实 | 证据 |
|---|---|
| `Wildcard::match(pattern, str)` 的**首参是模式** | `include/utils/wildcard.hh:10` |
| 展开条件写作 `Wildcard::match("*", src_spec)` | `module_factory.cc` Step 6 ⇒ 恒为 **true**（`^.*$` 匹配任意串） |
| ⇒ **恒走通配展开分支**，`else { src_names.push_back(src_spec); }` 是**死代码** | 同上 |
| 展开分支按**字面**匹配**实例名**（非 `regex:` 前缀 ⇒ `Wildcard::match(spec, name)`） | ⇒ dotted 端点（`shell.pkt_out`）**永不进入** `src_names` |

⇒ Step 6 实际只解析：① 裸实例名（`"xbar"` 字面匹配自身）、② `group:` 引用、
③ `regex:`/通配模式、④ **L1 直通**（dotted spec 指向壳自身的 Packet 端口）。
⇒ **D3(b) 的判定必须落在原始端点串 `conn["src"]` / `conn["dst"]` 上**（展开前）。

⚠️ 附带观察（**本 change 不改**）：上述「`else` 分支死代码」是既有实现的语义地雷，
但修正它会**全局改变连接解析语义** ⇒ 超出本 change 范围 ⇒ 仅登记（供后续独立立项评估）。

### 2.4 AC-14 生产壳（全要素）

≥1 个**生产** `TlmUnit` 派生类（packet 端口 + inline modules + 单层 re-exposed + `on_assembled()`）+ 示例 JSON + packet 往返 1 笔（`TxnBlock` 8 字段相等）+ **注册 `payload_type`**（M5 已落地，否则边界校验拒收）+ `--list-types` 含该类型。
⚠️ **「双二进制」口径 = `cpptlm_sim` 与 `cpptlm_tests` 两个可执行文件分别取证**（per ADR V22-17 原文），**不是** `build/` + `build-on/` 两个构建目录 —— worktree 内无 `build-on/`，按后者取证的阻塞项是凭空的。⛔ 不得以测试 fixture 冒充生产壳。

### 2.5 AC-14 生产壳的具体形态

| 要素 | 落地选择 |
|---|---|
| 落点 | `include/core/tlm_unit_packet_shell.hh` —— TlmUnit 全族已在 `include/core/`（`tlm_unit.hh` / `tlm_unit_codec.hh` / `tlm_unit_error.hh` / `tlm_unit_packet_port.hh` / `tlm_unit_packet_guard.hh` / `tlm_unit_shell_port.hh`）⇒ **不新增目录** ⇒ 免 `AGENTS.md` STRUCTURE 树同步；仅需 `include/core/AGENTS.md` 文件表补一行 + `docs/REPO-MAP.md` 逐文件清单补一行 |
| 类型名 | `TlmUnitPacketShell`（⛔ 不含 `poc` 子串，per V22-17） |
| 注册 | `include/modules_cluster.hh` 追加 `const bool _reg_tlmunitpacketshell = (REGISTER_MODULE(TlmUnitPacketShell), true);`（沿用该文件 13 条先例的形态 + 注释）；实现文件进 `src/CMakeLists.txt` 的显式源清单（⛔ 禁 GLOB） |
| 端口形态 | 壳**自持** `std::unique_ptr<TlmUnitPacketPortInitiator/Target>`（方向必填 —— 无方向构造已被 `= delete`），构造期经 `mirrorExisting{Downstream,Upstream}Port` 注册进 `PortManager` ⇒ 类型级声明 + 单一对象（⛔ 不用 `add*Port`：它只能产出普通 `MasterPort`，无法产出类型化 Packet 端口，见 `port_manager.hh:160/176`） |
| `payload_type` | 进程内首次跨边界发送**之前**注册（`payload_type_registry::instance().register_type("...")`；边界校验 `contains_id` 会拒收未注册 id）⇒ 生产壳的静态初始化注册点或首次 `on_assembled()` 前置注册 |
| leaf | 复用既有已注册 `ChStreamAdapterFactory` 的 ChStream 类型（`MemoryTLM` 等）⇒ 满足「leaf 另注册 `ChStreamAdapterFactory`」且⛔不新写 leaf 类 |
| `on_assembled()` 内接 | 钩子内按**约定**从 `internal_factory->getAllInstances()` 找出唯一 ChStream leaf 并建 pair ⇒ **不依赖 `params`**（⇒ AC-1「有 params / 无 params 端口注册结果相同」不被牵连）；⛔ 建 pair 走 `PortPair` 的**带 source 第三参**（`kShellHook`）⇒ 与 Task 9 的 binder tag 同源 |
| 往返判据 | 1 笔 Packet 经壳入向 → leaf → 出向，`TxnBlock` **8 字段**逐一相等 |
| 双二进制取证 | `cpptlm_sim --list-types` 输出含 `TlmUnitPacketShell`；`cpptlm_tests`（Catch2 不接受 `--list-types`）取**同一** `ModuleFactory::getRegisteredTypes()` 进程内断言（V22-17「两二进制分别取证」的可执行形态） |
| 入向 Packet 释放 | 壳 `tick()` 用 `tlm_unit::PacketReleaseGuard`（ADR-X.21 D5）⇒ 解码/编码抛错时也释放，无双释放（`send` 恒消费、`drainRequest` 单次移交） |

⚠️ **doc 同步义务**（Task 11 收口时必做）：`include/core/AGENTS.md` 文件表 + `docs/REPO-MAP.md` 逐文件清单 +（若新增 `src/` 文件）`src/core/AGENTS.md`。

#### 2.5.1 实际落地（与实现一致）

| 要素 | 实际落点 |
|---|---|
| 类 | `include/core/tlm_unit_packet_shell.hh` + `src/core/tlm_unit_packet_shell.cc`（`core/tlm_unit_packet_shell.cc` 进 `src/CMakeLists.txt` 的显式源清单） |
| 注册 | `include/modules_cluster.hh` ⇒ `const bool _reg_tlmunitpacketshell = (ModuleFactory::registerModule<TlmUnitPacketShell>("TlmUnitPacketShell"), true);` |
| 参数准入 | `include/core/param_admission.hh` 白名单 += `"TlmUnitPacketShell"`（⇒ AC-1 的「端口存在性不依赖 `params`」在**生产类型**上也成立） |
| 示例拓扑 | `configs/tlm_unit_packet_shell.json`（壳 + `MemoryTLM` leaf + 单层 re-exposed `mem.req_out → req_out`） |
| 方向约定 | 外部请求入口 = `TlmUnitPacketPortTarget`（`recvReq` 入队）；外部响应出口 = `TlmUnitPacketPortInitiator`（`direction=Response` ⇒ 落环检测 resp 子图）；壳内请求出口 = `ChStreamInitiatorPort`；壳内响应入口 = `ShellInletPort<CacheRespBundle>` |
| 身份流转 | 外部请求 ⇒ `decode_external_request` ⇒ `ShellOutstanding::begin`（请求腿 arm）⇒ `encode_shell_request` ⇒ 壳内 Bundle；leaf 响应 ⇒ `ShellOutstanding::complete_from_leaf`（**强制覆写身份** ⇒ 叶子漏写无害）⇒ `encode_external_response` ⇒ 外部 Packet |
| 环检测入图 | 钩子自建的 2 条 pair 经 `collectExternalPairs()` 移交 ⇒ 由**调用钩子的 factory** 采纳进 `port_pairs_` ⇒ Step 9 的环检测图可见（AC-12） |
| 判据 | `[tlm_unit][json-assembly][ac14]`：示例拓扑可装配 + 类型已注册 + 类型名无 `poc` 子串；Packet 往返 1 笔且 `TxnBlock` **8 字段**逐一相等 |

#### 2.5.1 生产壳的接线三步（Packet 平面 ↔ 壳内 ChStream 平面）

壳同时持有**两个平面**的端口（⛔ 平面不可混 —— `ADR-X.21 D3b`）：

| 平面 | 端口 | 类型 | 用途 |
|---|---|---|---|
| 外部 Packet | `pkt_out` / `pkt_in` | `cpptlm::TlmUnitPacketPortInitiator` / `...Target` | 边界收发（`send` 消费包） |
| 壳内 ChStream | `req_out` / `resp_in` | `cpptlm::ChStreamInitiatorPort` / `ShellInletPort<CacheRespBundle>` | 与 leaf 的 2 端口接线（leaf 侧只需 `req_in` / `resp_out`） |

三步（`on_assembled()` 内）：

1. **接线**：**恰好 1 个** ChStream leaf（`req_in` + `resp_out` 标签齐备）⇒ 2 个 `PortPair`
   （shell.req_out ↔ leaf.req_in、leaf.resp_out ↔ shell.resp_in）——
   源标记 `BindSource::kShellHook`（D3a）⇒ 冲突可判定。候选数 ≠ 1 ⇒ 硬错误（0 = 壳无链路；
   ≥2 = 选中不确定）。
2. **入向请求**：外部 `pkt_in` 收到 `Packet` ⇒ `tlm_unit::decode_external_request` 得 `TxnBlock`
   ⇒ `tlm_unit::encode_shell_request` 得 `CacheReqBundle` ⇒ 发往 leaf.req_in。
3. **出向响应**：leaf.resp_out 收到 `CacheRespBundle` ⇒ `tlm_unit::encode_external_response`
   得 `Packet` ⇒ 经外部 `pkt_out` 发回（`TxnBlock` **8 字段**逐字段相等 = AC-14 往返判据）。

⚠️ **AC-12 的「钩子所建 pair 已入图」**：钩子自建的 `PortPair` 目前**不在** factory 的
`port_pairs_` ⇒ 不进环检测图 ⇒ 需一条「壳把自建 pair 交给 factory」的接口
（`ModuleFactory::adoptExternalPair(std::unique_ptr<PortPair>)`；`internal_factory` 对
`TlmUnit` 派生类可见 ⇒ 壳可直接调用）⇒ 归 Task 10 落地。

### 2.6 B-3 / B-7 实现落点（读码结论）

**B-3（TlmUnit 壳内 leaf 缺 adapter ⇒ 硬错误）**

- 落点 = `module_factory.cc` Step 7a 的两处 `DPRINTF + continue`
  （`No adapter factory for ChStream type` / `Failed to create adapter`）。
- ⚠️ **作用域 = 「宿主是 TlmUnit 壳的 factory」**（判据：`host_ != nullptr &&
  dynamic_cast<TlmUnit*>(host_) != nullptr`）⇒ 即「**TlmUnit 壳内的 leaf**」。
  - 依据 = ADR 的真实危害面 **F-10 / R9**：「leaf adapter 缺失 ⇒ Release 静默 + **壳无链路**」
    ⇒ 危害只在「TlmUnit 的 leaf 缺 adapter ⇒ 壳无链路却报成功」时成立。
  - ⛔ **顶层** ChStream 模块缺 adapter **不在**危害面内（可能只参与协议桥、不走 ChStream
    数据面）⇒ 维持既有 `DPRINTF + continue` ⇒ **零回归**。
- ⚠️ **踩坑记录**：首版实现对**所有** ChStream 模块硬错误 ⇒ 打断既有 CEP 用例
  `CC-05 ② 桥被 ModuleFactory 消费(注册与消费成对)`（其夹具 `TestProtocolEngine` 是
  顶层 ChStream 模块且无 adapter）⇒ `[cep]` 由 6 个已知环境例外涨到 7 个失败
  ⇒ 收窄作用域后恢复。**教训**：B-3 的「既有配置零新增报错」是硬判据，
  实现时必须先确认危害面（ADR 的 F-/R- 行），不能按字面「leaf 类型」一刀切。

**B-7（跨层同名 ⇒ `group:` 跨壳错连 ⇒ 硬错误）**

- ⚠️ **关键事实**：`ModuleGroup::clearAllGroups()` 只清**组表**、**不清实例注册表**
  （清注册表的 `clearAll()` 因 cascade destruction double-free 被弃用 —— `module_factory.cc:130-140` 注释）
  ⇒ 全局实例表**跨整个进程累积**且**按名覆盖**（后注册者胜）⇒ 跨层同名**静默覆盖**，
  且 `group:` 解析（`ModuleGroup::resolve`）走的是这张全局表 ⇒ **跨壳错连**。
- ⇒ 判别口径**不能**用「全局注册计数」（被前一装配的残留污染 ⇒ 假红），
  也不用「查全局表的父指针」（残留指针已悬垂 ⇒ UB）。
- **采用「本装配内按层收集」判据**（纯装配期状态，无全局依赖）：
  在 Step 5.5（parent 链已建立）之后，对本层每个子实例**递归收集其后代名字**
  （`getInternalFactory().getAllInstances()` 逐层下探）⇒ 名字出现在**不同来源**
  （本层 / 不同子树根）⇒ 记入 `ambiguous_names`（**只登记，不报错**）。
- ⚠️ **判定点 = `group:` 解析处**（Step 6）：`group:` 解析出的名字若 ∈ `ambiguous_names`
  ⇒ **硬错误**（消息含名字）。理由与实测证据：
  - ADR 的危害链是「同名 ⇒ **`group:` 连接跨壳错连**」⇒ 危害发生在**歧义名被 `group:` 命中**时；
  - 「树上任何重名即硬错误」会打断本仓既有的**兄弟子树重名**惯例（GPU 层级里每个兄弟集群
    下各有一份 `cu0` / `compute0`）⇒ **实测打断 73 个既有用例**（ApuSoC / minimal dgpu soc /
    LWC / timing-soc / PCIe driver 等）；
  - ⇒ 按 V22-21 的「**既有配置零新增报错**」收敛为**点用点判定**（歧义登记 + 用点拦截）。
- **既有配置影响面**：
  - 静态扫描 `configs/**/*.json` + `examples/**/*.json` ⇒ 「跨层同名」**0 处**；
  - 兄弟子树同名（如 `cu0`）存在但**无 `group:` 引用** ⇒ 不触发 ⇒ 零新增报错。
- `group:` 现役用法（`configs/base.json` / `cpu_group.json` / `example_emitter_soc.json` /
  `wildcard_patterns.json` / `examples/demo_configs/{dual_cluster_soc,soc_cluster}.json`）
  **全部为顶层组成员** ⇒ 不受影响。

> ⚠️ **建议 architect 在 `ADR-X.22` 的 Status Update 中澄清 V22-21 的口径**：
> 该判据字面写「同一装配内跨层同名实例 ⇒ 硬错误」，但**同一条判据内**又要求
> 「既有配置零新增报错」—— 而本仓既有的 **GPU 集群层级**（每个兄弟集群下各有一份
> `cu0` / `compute0`）与字面口径**直接冲突**（实测按字面实现会打断 73 个既有用例）。
> ⇒ 本 change 按**点用点判定**实现（歧义名被 `group:` 命中 ⇒ 硬错误），
> 与本 change 的 **delta spec 场景**（「两个壳内同名 leaf + `group:` 命中该名 ⇒ 硬错误；
> 既有配置零新增报错」）**逐条吻合** ⇒ 不构成 `design_drift`；
> 但 ADR 正文措辞与实现口径的差异**属 architect 域** ⇒ 本 change **不改 ADR 正文**，仅登记。

## 3. 回滚单元（ADR-X.22 §回滚路径）

| 单元 | 内容 | 可独立 revert |
|---|---|---|
| **U1** | D4 类型判定 + D3 的 L1 fallback（**同 commit**，否则半装配） | ❌ 拆开 |
| **U2** | D2 `on_assembled()`（限 `TlmUnit` 家族） | ✅ |
| **U3** | D5 `set_host` + parent 链（影响既有 JSON 装配的 `unitName()` / 层次 `reset()`） | ✅（须先过 V22-23） |
| **U4** | B-3 / B-7 / D3b（各自独立） | ✅ 各自 |

⛔ 不得把 U3/U4 与 U1 合并回滚。

## 4. 守卫与冻结面（A-13）

- **本 change 不动 6 条冻结头**（`event_queue.hh` / `pcie_endpoint_ip.hh` / `cpptlm_emulator.h` / `pcie_endpoint_tlm.h` / `pcie_display_device.hh` / `pcie_bundles_tlm.hh`）⇒ A-13 `must_not_change` 应直接通过；若撞 A-13 = 越界，先停。
- V22-20 用**真实 5 路径**取证（`ADR-X.22:236`）；IC5 载体里的 bogus 路径（`test_cep_engine_and_numbering_contract.cc:229-231`）**不得**引用为证据（假绿）。
- `simulate_instantiate` 签名不变（`void(const json&)`）。

## 5. 行为变化面（须「既有配置零新增报错」取证）

触及 `module_factory.cc` 的 Step 4.5/6/9 + 7c 与 `sim_module.hh` / `tlm_unit.hh` / `simple_port.hh` ⇒ 对既有 CEP/dGPU 装配线有行为变化。同批取证配置（与前置 change 同源，⛔ 各写一份）：`cep_mesh_e2e` / `cep_ssp_e2e` / `dgpu_board_v1` / `example_simmodule_nested_2level` / `example_simmodule_nested_3level_static` / `apu_soc` / cluster 系 + `test_simmodule_exposed_port_wiring.cc`。

## 6. D3b 顺带闭合

objective §5 row 7（Step 7b ChStream 二次绑定，`ADR-X.22:296` 同型缺口）在 D3b binder tag 落地后**一并关闭**（关闭动作 = planner §11 追加 `scope-change` 行 + architect 追加 SU）。

## 7. 已知限制（显式登记）

- **跨层环**（`top → mid.exposed → leaf → top`）per-layer 结构性漏检，属范围外（ADR-X.22 D7）；过渡纪律：嵌套壳 + 跨层回边 ❌ 禁用（文档级禁令可 grep）。
- **B-4 全量悬垂修复**不在本 change（只做「失败撤销本层 registerInstance」）。
- **B-5/B-8** 不在本 change。

## 8. C2 的 AC-14 盲区③ 退役说明（台账 obj-tlm-unit-assembly §11 item 5 的载体）

⛔ **不改已归档的 C2 文本**（归档语义不可改）⇒ 本节是**修正说明**的载体。

**盲区③ 原文**（`cpptlm-tlm-unit-directional-cycle-detection` 的 AC-14 登记③）：
「**同一端口被两个 pair 绑定**时（Step 6 通用路径无 `isBound()` 守卫）⇒ 该端口的**单个**方向属性
被多条边共享、无法表达「不同 pair 承载不同方向」；且被覆盖的第一条 pair 是**单向半孤儿**
（`src` 侧被改路、`dst1.send()` 仍落 src）⇒ 其方向语义**不可信**、处置**未定义**。」

**本 change 落地 ⇒ 盲区③ 退役**（台账的退役条件「B-9 或 D3b 落地」已满足，且二者均已落地）：

| 盲区③ 的子面 | 现状（本 change 后） | 证据 |
|---|---|---|
| 「同一端口被两个 pair 绑定」可静默发生 | ⛔ **不再可能**：Step 6 的 B-9 `isBound()` 守卫 + Step 7c 的 exposed/Packet 守卫 + **壳钩子期的作用域化 bind guard**（§2.1.2）三处覆盖 ⇒ 撞已绑定端口 ⇒ 硬错误 | 判据 `[tlm_unit][json-assembly][bind-source]`（反向冲突正例 + 零误伤负例） |
| 「端口的单个方向属性被多条边共享」 | ⛔ 不再出现：绑定唯一 ⇒ 方向属性有唯一归属（`BindSource` 与 `direction()` 一一对应） | §2.1.1 的打标表 + `describe_bind()` 诊断 |
| 「被覆盖的第一条 pair 是单向半孤儿 ⇒ 方向语义不可信」 | ⛔ 半孤儿不再产生（覆盖即硬错误 ⇒ 不存在「被覆盖」这一步） | 同上 |
| 「处置未定义」 | ✅ **已定义**：硬错误 + stderr 指明既有绑定的**来源**与对端（`source=…` / `peer=…`） | §2.1.1 的消息增强（3 处 `isBound` 守卫） |

⚠️ **仍属范围外**（⛔ 不因本节退役而声称闭合）：盲区①（同层**代码级**转发成环不在图内）与
盲区②（`getOwner()==nullptr` 的 pair 被静默丢弃）⇒ 二者仍按 C2 的登记处理。
