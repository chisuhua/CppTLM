# include/core/ — 核心框架

**域**: 仿真框架核心基类与基础设施（23 文件）
**作用**: SimObject 层次结构、ModuleFactory、Port 端口、ChStream 协议、插件加载

## 类层次结构

```
SimObject (基类 — 所有仿真模块)
├── ChStreamModuleBase (ChStream 模块基类 — TLM 模块统一标识)
│   ├── CacheTLM      (include/tlm/)
│   ├── CrossbarTLM   (include/tlm/)
│   └── MemoryTLM     (include/tlm/)
└── SimModule (多层容器基类 — 见 include/tlm/cluster/)
```

## 关键文件

| 文件 | 行数 | 作用 |
|------|------|------|
| `sim_object.hh` | 300+ | SimObject 基类: tick/init/reset/层次结构/PortManager/TxnInfo |
| `module_factory.hh` | 168 | ModuleFactory: 双注册表, instantiateAll, StreamAdapter 注入 |
| `chstream_module.hh` | 56 | ChStreamModuleBase: set_stream_adapter(), num_ports() |
| `chstream_port.hh` | — | ChStream 端口: MasterPort/SlavePort/ChStream initiator/target |
| `simple_port.hh` | — | 简单端口实现（Legacy Port 回调机制） |
| `sim_module.hh` | — | SimModule 基类（带 Layout 特性的模块） |
| `sim_core.hh` | — | SimCore: 事件调度核心 |
| `event_queue.hh` | — | 事件队列 |
| `connection_resolver.hh` | — | 连接解析器（模块间拓扑连线） |
| `port_manager.hh` | — | 端口管理（**自建端口由本类持有**；ADR-X.23） |
| `plugin_loader.hh` + `dynamic_loader.cc` | — | 动态插件加载（SO/DLL） |
| `packet.hh` | — | 数据包定义（trans_id/addr/data/vc_id） |
| `packet_pool.hh` | — | 对象池 |
| `error_category.hh` | — | 错误分类 |
| `cmd.hh` | — | 仿真命令 |
| `tlm_module.hh` | — | TLM 模块基类（Legacy；ADR-X.19 规划清退） |
| `txn_block.hh` | — | `TxnBlock` 唯一事务身份投影（POD，`ADR-X.20` D2/D4） |
| `tlm_unit.hh` | — | `TlmUnit : SimModule` 事务边界基类（`on_tick()`；`ADR-X.20` D1） |
| `tlm_unit_codec.hh` | — | 边界 codec（Packet payload ↔ Bundle，`ADR-X.20` D2/D9）；**唯一 core→bundles 依赖点** |
| `tlm_unit_error.hh` | — | `TlmUnitBoundaryError` 边界异常 |
| `tlm_unit_packet_port.hh` | — | `TlmUnitPacketPortInitiator/Target`（外部 Packet 平面薄端口；`ADR-X.21` D2 / `ADR-X.22` D1）|
| `tlm_unit_packet_guard.hh` | — | `tlm_unit::PacketReleaseGuard`（入向 Packet 的 RAII 释放守卫；**所有权单一真源**；`ADR-X.21` D5） |
| `tlm_unit_shell_port.hh` | — | `tlm_unit::ShellInletPort<BundleT>`（壳↔叶 ChStream 入向端口：交付适配器后释放原包；`ADR-X.22` D6） |
| `tlm_unit_packet_shell.hh` | — | `TlmUnitPacketShell`（**生产** TlmUnit 壳：外部 Packet 平面 + 壳内 ChStream 平面 + `on_assembled()` 内接；`ADR-X.22` D6 / AC-14 可用物）|
| `payload_type_registry.hh` | — | payload `type_id` 注册表（单一定义单元） |

## core ↔ poc 边界（2026-12-06 M1~M3 确立）

`include/poc/` 是**手工接线夹具**（独立 target `cpptlm_poc`；不进 `cpptlm_core` / `ModuleFactory` 注册表），
但**可复用件必须下沉 core**。当前**唯一真源**：

| 能力 | 真源（core） | poc 侧形态 |
|---|---|---|
| 外部 Packet 平面端口 | `tlm_unit_packet_port.hh`（`TlmUnitPacketPortInitiator/Target`） | ⛔ **不得**再定义第二套（`PacketInPort`/`PacketOutPort` 已删除） |
| 入向 Packet 释放守卫 | `tlm_unit_packet_guard.hh`（`tlm_unit::PacketReleaseGuard`） | ⛔ **不得**再定义同义类 |
| 壳↔叶 ChStream 入向端口 | `tlm_unit_shell_port.hh`（`tlm_unit::ShellInletPort<BundleT>`） | `poc::ShellInPort<B>` = **别名**（保 `ADR-X.22:72` 引用解析） |
| 生产壳样板 | `tlm_unit_packet_shell.hh`（`TlmUnitPacketShell`） | ⛔ 不得以测试 fixture 冒充生产壳（AC-14）；后续壳照此实现 |
| 壳→叶 ChStream 出向端口 | —（生产 `cpptlm::ChStreamInitiatorPort` 即可） | `poc::ShellOutletPort`（覆写 `recvResp` 释放+计数 / `getCurrentCycle` null 守卫） |

⚠️ **平面不可混**：外部 Packet 平面（`TlmUnitPacketPort*`）与壳↔叶 ChStream 平面（`ChStream*Port`）是**两个平面**
（`ADR-X.21` D3b）—— ChStream 包无 `TxnBlockExt` ⇒ ⛔ 壳→叶出向**不得**用 `TlmUnitPacketPortInitiator`。

## 约定

- **双注册表**: `getObjectRegistry()` vs `getModuleRegistry()` — SimObject 与 SimModule 分离
- **create 函数签名**: `CreateSimObjectFunc = std::function<SimObject*(const std::string&, EventQueue*)>` vs `CreateSimModuleFunc`
- **实例存储**: `std::unordered_map<std::string, SimObject*> instances` — 按名称索引
- **StreamAdapter 存储**: `std::vector<std::unique_ptr<cpptlm::StreamAdapterBase>>` — 自动生命周期管理

### 双注册表动机

`ModuleFactory` 维护两个独立的 `static unordered_map`：`getObjectRegistry()`（`std::function<SimObject*>`）与 `getModuleRegistry()`（`std::function<SimModule*>`）。这一"不对称"设计是**类型系统强制约束**，而非冗余或历史遗留：

1. **构造签名不兼容**：`SimModule` 派生类（如 `CpuCluster`）的构造函数签名可能与 `SimObject` 不同（`SimModule` 引入 Layout/拓扑属性）。合并注册表将迫使 `register<T>` 接受所有类型，丢失编译期类型检查。
2. **`static_assert` 边界保护**：`registerModule<T>` 实现包含 `static_assert(std::is_base_of_v<SimModule, T>, "T must derive from SimModule")`。`ChStreamModuleBase` 继承 `SimObject` 而非 `SimModule`，因此**必须**用 `registerObject` 注册，无法混入 `registerModule`。
3. **职责分离**：`SimObject` 通用调度（tick/init/reset）由仿真核心统一管理；`SimModule` 引入层次化 Layout 语义，需要独立构造路径。合并后 `unregister/clear/getRegisteredTypes/listRegisteredTypes` 都要做联合遍历，增加调用点判断开销。
4. **StreamAdapter 解耦**：`ChStreamModuleBase` 派生类通过 `ChStreamAdapterFactory::get().registerAdapter/...` 单独注册 StreamAdapter（与对象注册解耦），通过 `REGISTER_CHSTREAM` 复合宏保证两者原子注册。`REGISTER_CHSTREAM` 内部仍调用 `ModuleFactory::registerObject<T>`，**复用**对象注册表而非另起炉灶。
5. **REGISTER_OBJECT 与 REGISTER_MODULE 互斥**：当前 `include/modules.hh` 同时定义两者，调用方按需选择其一。若合并为单一 `REGISTER`，将丧失 `SimModule` 子树与 `SimObject` 子树的语义边界。

**结论**：双注册表是有意设计，受 `static_assert` 与继承层次保护，任何"统一为单注册表"的提议都会破坏类型安全与 Layout 语义。详见 `include/AGENTS.md` "注册宏体系" 与 `include/modules.hh` 文件头注释。

## 注意事项

- `module_factory.hh` 中 `stream_adapters_`/`ch_initiator_ports_`/`ch_target_ports_` 成员由 Step 7 注入阶段使用
- **Step 7c（`cpptlm-simmodule-exposed-port-wiring` / ADR-X.15）**：`src/core/module_factory.cc` 新增隔离连接阶段，把 `SimModule` 暴露端口（`outputs`/`inputs`）与顶层 ChStream 端点建成真实 `PortPair`。方向按内部端口名后缀推导（`req_in`↔对端`req_out`、`resp_in`↔`resp_out`、`req_out`↔`req_in`、`resp_out`↔`resp_in`），单向、无自动响应镜像；失败一律硬错误；仅支持**单层** exposed（嵌套暴露报错）；`SimplePort::isBound()` 用于防 PortPair 静默覆盖。⚠️ 未声明 exposed 的 SimModule 的 `<实例>.<端口>` 引用（如 `pcie_ep.axi_slave_in`）维持既有普通端口语义，不受影响。
- `parsePortSpec(full_name)` — 解析 `"xbar.0"` → `("xbar", "0")` 端口索引语法
- PluginLoader 使用 `dlopen/dlsym` 动态加载共享库

## 架构层次说明

### core/ext/ 子目录

`include/core/ext/` 现**仅** `packet_pool.hh`。曾在此的 `cmd_exts.hh`（TLM 扩展宏 `GEMSC_TLM_EXTENSION_DEF`）已于 **2026-06-10 删除**（随之 `packet_to_payload.hh` / `payload_to_packet.hh` 也已移除）。

⚠️ 因此「`core/ext/` 允许直接依赖 `tlm/` 层」这条旧规则**已失效** —— 该目录现已无任何跨层依赖；TLM 扩展宏统一走 `include/ext/`（见下）。

### ext/ 层依赖

`include/ext/` 层（`transaction_context_ext.hh`、`error_context_ext.hh`、`mem_exts.hh`、`credit_stream.hh`）也直接依赖 `tlm/` 层——这些是 TLM 扩展的实现，按设计需要继承 `tlm::tlm_extension<T>`。

### core/packet.hh 的依赖链

`include/core/packet.hh` 不再直接包含 `tlm/tlm_stub.hh` 或 SystemC 的 `tlm.h`，依赖通过下列传递性 include 解决：

```
core/packet.hh
  ├─ core/error_category.hh
  ├─ ext/transaction_context_ext.hh  → tlm/tlm_stub.hh
  ├─ ext/error_context_ext.hh       → tlm/tlm_stub.hh
  └─ framework/transaction_tracker.hh  → 账本 hop_log（ADR-X.20 D2/D3）
```

**结论**：`core/ext/` 和 `ext/` 是 TLM 扩展桥接层，是架构的有意例外，不是分层违规。任何新增文件若需直接依赖 `tlm/` 层，应优先放在 `ext/`，仅在 `core/ext/` 的适配器需要时才放入 `core/ext/`。

### core→framework/bundles 例外边（ADR-X.20 登记）

`core/txn_block.hh` 自述「不依赖 bundles/ 与 tlm/」仍成立；但 `TlmUnit` 边界 codec 必须做 Packet payload ↔ Bundle 转换，因此以下两条边是**已登记的例外**（不扩为一般规则）：

- `core/packet.hh` → `framework/transaction_tracker.hh`（身份 helper 的 `record_hop`）
- `core/tlm_unit_codec.hh` → `bundles/*_bundles_tlm.hh` + `framework/`

⚠️ **第三条例外边（2026-12-06，M3 登记）**：`core/tlm_unit_shell_port.hh` → `framework/stream_adapter.hh`（`cpptlm::InputStreamAdapter<BundleT>`）——
本文件**只做前向声明**（⛔ 不 `#include` framework）⇒ **不产生 include 级依赖边**；但默认模板参数**指名**了该 framework 类型 ⇒ 属**名义依赖**，按纪律登记于此。
⚠️ 由此产生的**实例化约束**：`ShellInletPort<BundleT, AdapterT = cpptlm::InputStreamAdapter<BundleT>>` 的 `recvReq` 是**虚函数** ⇒ 类实例化即实例化其体 ⇒ **实例化点须能见到 `AdapterT` 的完整定义**（即须引 `framework/stream_adapter.hh`）。调用方自带 adapter 类型时可显式给出第二模板参数以解除该约束。

- ⚠️ **第四条例外边（2026-12-10，`cpptlm-tlm-unit-json-assembly` 登记）**：`core/tlm_unit_packet_shell.hh` → `bundles/cache_bundles_tlm.hh` + `framework/stream_adapter.hh` + `framework/transaction_tracker.hh` —— 生产 `TlmUnit` 壳（ADR-X.22 D6）需在壳内做 Packet↔Bundle 编解码与身份 hop 记账，属边界 codec 例外；⛔ 不扩为一般规则。

⚠️ 新增 core 文件仍按上一条原则优先落 `ext/`；只有边界 codec 这类「core 层定义的转换契约」才允许直接引 bundles，且必须在此登记。
