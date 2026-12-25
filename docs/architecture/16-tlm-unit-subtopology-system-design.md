# CppTLM 基于 TlmUnit 的业务系统拓扑构建架构

> **版本**: 0.6（2026-12-22 状态同步）
> **日期**: 2026-12-22
> **状态**: 🟡 **部分实施**：`D1`（蓝图契约闸 / V16-4）已实施并归档（2026-12-16）；`D3-α`（蓝图基座 + 容器迁移，不改对外 ChStream 平面）已实施并归档（2026-12-16）；`D4`（实例级端口数 / V16-7）已实施并归档（2026-12-17）；`D5`（类型级蓝图注册表 / V16-6）已实施并归档（2026-12-18）；`D2`（端口子类 + 装配守卫 + 时序契约 + 所有权）与 `G3 payload_type`（M5）已落地；`P5`（叶子壳化试点）已实施并归档（2026-12-20）。**未完成**：`D3-β`（外部平面转换，暂缓）· `D6`（Legacy 生产路径清退）· `P6`。`V16` 判据 8/8 已勾（2026-12-18 回填）。
> **PoC 退役注（2026-12-23）**: 原 PoC 目录/测试（`include/poc/` / `src/poc/` / `test/test_tlm_unit_poc_*.cc` / `cpptlm_poc`）已随 change `cpptlm-tlm-unit-retire-poc` 退役；本文中涉及 PoC 文件存在性的下文为历史记述。
> **定位**: 真源 1 的**设计目标**文档，承接 `15-tlm-unit-architecture.md` 目标形态与 `ADR-X.20` 决策，解决已作废 **BlueModule 计划**指向的「可复用子拓扑统一」问题。
> **决策源**: `docs/adr/ADR-X.20`（Accepted）。本文不含新决策；凡需取舍处给推荐 + 备选，D2 前需签发的 ADR 见 §6。
> **关联**: `15-tlm-unit-architecture.md`、`02-complex-topology-architecture.md`、`06-inter-module-network.md`、`02-transaction-architecture.md` §10、`ADR-X.15`（暴露端口）、`ADR-X.19`（`TLMModule` 清退）

---

## 1. 背景与问题

### 1.1 现状调研（复用轴，读码核实）

| # | 机制 | 载体 | 结构复用 | 复制 | 参数化 | 端口面 |
|---|---|---|:---:|:---:|:---:|---|
| R1 | JSON 内联嵌套 | `SimModule::simulate_instantiate`（`cfg["modules"]`） | — | ❌ | ✅ | `outputs`/`inputs` |
| R2 | 蓝图 + 复制 N 份 | `ComputeCluster`（`cu_template`+`cu_count`，`src/tlm/cluster/compute_cluster.cc:39-73`） | ✅ | ✅ | ✅ | `outputs`/`inputs` |
| R3 | 蓝图 + 单实例 | `CepMeshInterconnect`（`params.template`，`include/tlm_legacy/cep/cep_mesh_interconnect.hh:76-103`） | ✅ | ❌ | ✅ | `outputs`/`inputs` |
| R4 | JSON 文件 include | `JsonIncluder`（`"include"` 键，key-merge） | 片段 | — | — | — |
| R5 | 复合包装 / facade | `GpuInternalFabric`·`PcieControllerIP`·`PcieLinkPhyMuxTLM`·`PcieEndpointIP` | — | — | — | 自管 adapter |
| R6 | 硬编码成员容器 | `StreamingMultiprocessorTLM`（12 个 `unique_ptr`） | — | — | ✅ | 自有 ChStream 端口 |
| R7 | adapter 端口数 | `ChStreamAdapterFactory::port_count_[type]`（`include/framework/chstream_adapter_factory.hh:114`） | — | — | ❌ **类型级编译期** | — |

现存 **8 份蓝图**（`configs/templates/` 3 + `configs/interconnect/` 2 + `configs/cep_templates/` 3），**0 份 schema、0 道契约闸**。

### 1.2 三个真实缺口

1. **R2/R3 逻辑重复**：`ComputeCluster` 与 `CepMeshInterconnect` 做同一件事（加载蓝图 → 校验非空 `modules` → `internal_factory->instantiateAll`），只是参数名、错误文案、蓝图契约不同。
2. **R7 端口数不可实例级参数化**：`ChStreamAdapterFactory` 的 `port_count_` 是类型级 map ⇒ 「同一类型、不同实例、不同端口数」做不到。
3. **蓝图无契约闸**：8 份蓝图无 schema、无校验；`JsonIncluder` 的 `"include"` 键合并语义与「挂载模块」语义混在同一套工具里。

### 1.3 现有 Packet 装配路径与真实缺口（0.2 修正）

**既有事实（读码）**：`include/core/master_port.hh:41-65` 与 `include/core/simple_port.hh:46-63` 的 `MasterPort`/`SlavePort`/`PortPair` **就是 `Packet*` 端口**；`SimplePort::send` 同步把 `Packet*` 递到对端 `recv`。`src/core/module_factory.cc:711-788`（Step 5/6）经 `ConnectionResolver` + `PortManager` + `findInternalPath` 解析 `connections[]` 并建 `PortPair`。`ChStreamInitiatorPort`/`ChStreamTargetPort` 只是 `MasterPort`/`SlavePort` 的**子类**（`include/core/chstream_port.hh:17,56`）。

⇒ **「Packet 平面」已经存在**，就是既有 `connections[]` + Step 5/6。真正的缺口是：

> ✅ **2026-12-22 状态注**：以下 G1~G4 均已于 2026-12-05 ~ 2026-12-20 闭合（G1 → `ADR-X.21` D3 强解析；G2 → `ADR-X.21` D4 / `ADR-X.25` V25-10 对 TlmUnit 端点 `latency != 0` 硬错误；G3 → M4/M5 边界语义；G4 → `TlmUnitPacketShell` 已注册 `ModuleFactory`，`include/modules_cluster.hh:115`）。下列条目保留为设计时点（2026-12-03）的问题登记。

- **G1 静默容错**：Step 6 端点找不到时是 `DPRINTF(CONN, "[WARN] ...") + continue`（`module_factory.cc:781-785`），**不报错** ⇒ 拼写错误会静默断开。
- **G2 latency 惰性**：`PortPair` 构造后 `src_port->setDelay(latency)`（`module_factory.cc:777`），但 `SimplePort::send` **同步投递、不读 `delay_cycles`**；`getDelay` 的唯一消费者是拓扑可视化（`include/utils/topology_dumper.hh:177`）⇒ **Packet 平面无时序建模**。
- **G3 无事务边界语义**：Packet 平面上没有 `TxnBlock` fail-loud、没有 `payload_type` 校验、没有 `PacketPool` 所有权/回收点约定 ⇒ 事务可在链路上静默蒸发。
- **G4 TlmUnit 未注册/未接线**：`TlmUnit`（`include/core/tlm_unit.hh`）无 `ModuleFactory` 注册、无生产装配；`attachChStreamLeaf` 仅 `CPPTLM_TESTING`；codec（`include/core/tlm_unit_codec.hh`）仅测试调用。

### 1.4 与 BlueModule 计划的关系

原 BlueModule 计划（`ADR-X.18`，从未签发）**已作废**，由 `TlmUnit` 体系承接（`ADR-X.20` Status Update 2026-12-03）。

> ⚠️ **序号消歧（2026-12-04）**：上文「`ADR-X.18`」指 **BlueModule 占位**（从未签发、计划文件已删除）。该编号自 2026-12-04 起由 [`ADR-X.18-tlm-unit-forward-direction-contract.md`](../adr/ADR-X.18-tlm-unit-forward-direction-contract.md)（TlmUnit 转发与方向契约）**复用**（用户裁决：BlueModule 已遗弃，无需保留占位）。本句及上文历史陈述按 append-only 纪律**不改写**。本文按用户 7 条目标形态重新给出**基于 `TlmUnit` 的解决方案**，不复用其命名或并行基类。

---

## 2. 设计原则

1. **`TlmUnit` 是可复用子拓扑的单位**：后续业务拓扑一律由 `TlmUnit` 子类构成；不新增容器基类、不新增第三端口族。
2. **组合优先于继承**：业务子类通过包含子 `TlmUnit` 成员与 `ChStreamModuleBase` 成员实现功能（两者是 `SimObject` 下兄弟，非虚菱形）。
3. **单一外部端口面**：`TlmUnit` 外部只暴露 Packet 端口；`ChStreamModuleBase` 的 Bundle Stream **必须经 `TlmUnit` 才能对外**。
4. **载荷隔离**：payload↔Bundle 编解码、`type_id`/`len`/`flags` 与事务身份字段只在 `TlmUnit` 边界 codec 处理。
5. **事务保真**：`TxnBlock` 经 Packet → Bundle → Packet 往返**不丢失、不被静默改写**（fail-loud 优先于静默修正）。
6. **复用既有装配、只补硬化**：Packet 平面复用 `connections[]` + Step 5/6 + `PortPair`；只补「严格解析 + 边界语义 + 时序/所有权契约」，不再造一套连接键。

---

## 3. 目标架构

### 3.1 双端口平面（复用既有机制）

| 平面 | 载体 | 谁可见 | 连接机制 |
|---|---|---|---|
| **Packet 平面**（外部） | `TlmUnit` 的 Packet 端口（`MasterPort`/`SlavePort` 薄子类） | 上层拓扑 / 兄弟 `TlmUnit` | **既有** `connections[]` + Step 5/6 + `PortPair` |
| **ChStream 平面**（壳内） | `ChStreamModuleBase` 的 Bundle Stream | 仅 `TlmUnit` 内部 | `StreamAdapter` + ChStream 端口 |

**边界规则**：任何 Bundle 类型的 Stream 不得直接出现在 `TlmUnit` 外部；跨 `TlmUnit` 边界一律是 Packet。壳负责 payload↔Bundle 编解码与 `TxnBlock` 保真。

```
外部 Packet ──▶ [TlmUnit 壳] ──encode──▶ [ChStreamModuleBase 叶子] (Bundle)
                    │  ▲                          │
             TxnBlock 保真 / 隔离          Bundle（只在壳内可见）
                    └──decode──────────────────────┘
```

### 3.2 Packet 端口与装配（复用 + 硬化，**不新增 `packet_connections`**）

**0.1 的教训**：既有 `connections[]` 已承载 Packet 连接，新造 `packet_connections` 会让可视化/校验/发射器（`topology_dumper.hh`、`cpptlm/visualization/topology.py`、`cpptlm/library/*`）对新键**失明**，制造两套真源。因此 **0.2 改为复用既有路径**：

1. **端口实现**：`TlmUnit` 的外部 Packet 端口实现为 `MasterPort`/`SlavePort` 的**薄子类**（如 `TlmUnitPacketPort`），复用 `PortManager` 注册与 `PortPair` 绑定。⛔ 不新建与 `MasterPort`/`SlavePort` 平行的第三端口族。
2. **连接**：兄弟 `TlmUnit` 之间、`TlmUnit` 与顶层 Packet 端点之间，一律走既有 `connections[]`；跨层引用复用 `findInternalPath`。
3. **暴露**：宿主暴露子 `TlmUnit` 端口，复用既有 `outputs[].internal` / `inputs[].internal`（与 `ComputeCluster` 的 `tpc0.cu0.req_out` 跨层引用同构）。
4. **硬化（新增，不改变既有 ChStream 行为；最终口径见 `ADR-X.21` D3/D3b/D7b；其中 G3 的 `TxnBlock`/`payload_type` 边界校验载体 = `ADR-X.21` **D2**）**：
   - **G1 失败路径**：解析为/声明为 `TlmUnit` 的端点未解析（含裸名、拼错）⇒ **硬错误**，不落入 Step 6 wildcard；非 TlmUnit 端点保持 `WARN+continue`（零回归）。
   - **G1b 成功路径**：任一端为 `TlmUnitPacketPort`、另一端为 `ChStream*Port`（含 Step 7a mirror 端口）⇒ **硬错误**（跨平面直连一律拒）。
   - **G1c Step 7c 分流**：宿主 exposed 端点解析到子 `TlmUnit` 的 Packet 端口时，⛔ 不走「四后缀 + 顶层 ChStream 对端」，路由到 Packet 接线；判定复用 `classify_endpoint`（禁双实现）。
   - **G3**：`TlmUnitPacketPort::send/recv` 执行 `TxnBlock` fail-loud 与 `payload_type` 校验；越界即抛 `TlmUnitBoundaryError`（⚠️ **M4 2026-12-16 实施同步**：边界校验落入 codec 单一入口 `decode_external_*`，端口只保留投递 + 所有权；见 `ADR-X.21` 2026-12-16 SU）。
   - **注册 API**：端口用 `mirrorExisting{Downstream,Upstream}Port` 注册既有成员（⛔ 禁用 `add*`，否则成员端口与注册端口成两个对象）；端点名禁纯数字。
   - **G2/G4**：时序与所有权契约见 §3.5，D2 前钉死。

> ⚠️ 0.1 曾提出 `packet_ports` + 独立 `packet_connections` 键；0.2 **删除该键**（既有 `connections[]` 已足够），避免双平面配置与工具链失明。该取舍是否升格 ADR 见 §6。

### 3.3 可复用子拓扑（蓝图契约）

可复用子拓扑 = **一个 `TlmUnit` 子类 + 一份蓝图 JSON**。蓝图描述内部组成与内部连接；**对外端口归宿主**。

**蓝图 JSON 契约**（沿用 `ComputeCluster`/`CepMeshInterconnect` 既有约定）：

```jsonc
{
  "modules":     [ ... ],   // ✅ 必填、非空
  "connections":[ ... ],   // ✅ 可选（ChStream 或 Packet 端点，默认 []）
  // ⛔ "outputs" / "inputs" 一律禁止 —— 对外端口归宿主，否则端口两个真源
}
```

**装配 5 步（顺序不可颠倒）**：

1. `SimModule::simulate_instantiate(cfg)` —— 幂等守卫 + 宿主 `outputs`/`inputs` 解析 + 宿主内联 `modules`
2. `JsonIncluder::loadAndInclude(path)` —— 加载 + 展开 `include`
3. `validate_blueprint(bp, path)` —— 契约校验，违例 ⇒ 抛错
4. 复制 `count` 份：`<instance_prefix><i>` —— 名字规范化（泛化 `ComputeCluster` 写死的 `cu{i}`）
5. `internal_factory->instantiateAll(merged)` —— 装配（含子 `TlmUnit` 递归激活）

**宿主端口绑定**：宿主用既有 `outputs[].internal` / `inputs[].internal` 指向蓝图内子 `TlmUnit` 的端口路径，由 `findInternalPath` 解析（与 `ComputeCluster` 的跨层暴露同构）。⇒ 蓝图禁 `outputs`/`inputs` 不会造成「无处表达」，因为绑定在**宿主侧**、不在蓝图。

> ⚠️ **适用范围 = 单层**（宿主直指其**子** `TlmUnit` 的端口，经 `ADR-X.21` D7b 分流）。**孙层再暴露当前无已批准路径**：`parsePortSpec` 按**第一个点**切分（`include/core/sim_module.hh:287-293`）⇒ 多跳内部路径在中间层 `PortManager` 查不到（exposed 标签只存于 `internal_to_external_map`，`sim_module.hh:267`，从不物化为端口），命中 Step 7c **硬错误②**「嵌套容器暴露当前不支持」（`src/core/module_factory.cc:1559-1567`）；`ADR-X.15:105` 明文「仅支持单层 exposed」；`ADR-X.21` D7 亦明文「**不承诺多层**，V-3f/V-3g 仅覆盖单层」。⇒ 已登记为 §6 开放项，归口 **D2 change design**（多层若实现则另补判据）。

### 3.4 实例级端口数（解 R7）

**类型级 MAX + 实例级 ACTIVE**：类型注册时给 `MAX_N`；实例 `params.port_count = K ≤ MAX_N` 时只创建并绑定前 K 组端口。

- 适用：同构 multi-port（`MultiPortStreamAdapter` / `BidirectionalPortAdapter`）；不适用 `DualPortStreamAdapter`（固定 2、两侧 bundle 异构）。
- 三条契约：① 越界（`K<1` 或 `K>MAX_N`）⇒ 装配期**硬错误**；② 叶子须用 `active_port_count()` 判断不驱动未绑定端口；③ adapter 对未绑定端口加兜底告警。
  - ⚠️ 契约③是「未绑定端口属声明内子集（`K ≤ MAX`）的可见性告警」，与原则 6 的 fail-loud 不冲突：**越界才 fail-loud，声明内子集只告警** —— 且 ⚠️ 该告警**仅限装配期**（绑定期盘点「声明 MAX 但只激活 K」）。⭐ **运行期在未绑定端口上到达流量 = 契约②被违反 = 缺陷**，SHALL fail-loud，⛔ 不得降级为兜底告警（否则与原则 4「fail-loud 优先」形成实质张力）。
- 作用面：端口数参数化**只作用于壳内 ChStream 叶子端口组**；`TlmUnit` 自身走 Packet 平面，不受其影响。⭐ **命名继承既有约定** `req_out[i]` / `req_in[i]` / `resp_out[i]` / `resp_in[i]`（`src/core/module_factory.cc:845-874`，mirror 进 `PortManager`，非纯数字、属 Step 7b 域）⇒ 与 `ADR-X.21` D2 的「`TlmUnit` 端点禁纯数字」**不冲突**（该禁令只针对 TlmUnit 端点）。
- ⛔ **「K 组」不得被读成 `TlmUnit` 的外部 Packet 端口组**：`ADR-X.21` D7 定端口类型为 C++ 级声明 ⇒ 外部端口数**恒为类型级**、不在本机制内；「实例级 ACTIVE」只降叶子侧。⚠️ 若将来需要「外部可达第 k 组」，其契约**本文未定义** ⇒ 须先扩本文，⛔ 不得由 D4 实施者各自发明命名（双真源）。

### 3.5 Packet 平面时序与所有权契约（D2 前必须钉死）

- **时序**：现状 `SimplePort::send` 同步投递、`delay_cycles` 不参与调度（G2）。`TlmUnit` 边界**必须**明确：同步投递 vs 经 `EventQueue` 调度（对齐 `ADR-X.20` D5-R4「delay=0 推下一拍」）。**D2 不实现事件调度就必须在文档/schema 禁 `latency` 字段**，不得留下静默假承诺。
- **背压**：`send` 返回 false 时谁重试、是否 `TlmUnitBoundaryError`。
- **所有权**：`Packet*` 的 `PacketPool` 回收点（对照 `ADR-X.20` F-4 ChStream 侧秒回收）——跨 `TlmUnit` 边界是否 deep copy、谁负责 `release`。
- 以上三项属 **D2 立项前置**；未定则 D2 不得立项。

### 3.6 类型级蓝图注册表

蓝图路径登记在**类型**上，实例只给覆盖参数。并入 `ModuleFactory`（不另造注册仪式），与既有静态 map 同形：`registerBlueprint(type, path)` / `getBlueprint(type)`。优先级：实例 `params.template` **覆盖**类型级默认。

### 3.7 事务信息保真（复用 `ADR-X.20` / 真源 15）

- 请求：`decode_external_request` → `encode_shell_request`（写 `TxnBlock` 到 Bundle 8 字段）。
- 响应：叶子 Bundle → `decode_shell_response` → **壳强制覆写**身份字段 → 外部 Packet 带 `TxnBlock` extension。
- 判据：`to_block`/`from_block` 往返逐字段相等；`handle`/`parent`/`sibling_*`/`completion`/`type_id`/`len`/`flags` 零丢失、零静默改写；缺身份/零 handle/回声不匹配 ⇒ `TlmUnitBoundaryError`。

### 3.8 蓝图契约闸

新增 `scripts/test/tlm_unit_blueprint_contract_check.sh`（ctest 注册）：蓝图含非空 `modules`（缺 ⇒ 红）· 不含 `outputs`/`inputs`（含 ⇒ 红）· 每个 `type` 在运行时注册表（复用 `--list-types --json`）。8 份现存蓝图补 `*.schema.json` 并先全绿。

---

## 4. 逐条解决 R1~R7

| 原缺口 | `TlmUnit` 方案 | 对应本文 |
|---|---|---|
| R1 JSON 内联嵌套 | 沿用 `simulate_instantiate`（基线，不改） | §3.3 |
| R2 蓝图 + 复制 N 份 | 蓝图契约 + `count`/`instance_prefix` + 每实例独立 `internal_factory`（状态隔离） | §3.3 |
| R3 蓝图 + 单实例 | 同一契约（`count=1`）；`ComputeCluster`/`CepMeshInterconnect` 迁移为 `TlmUnit` 子类后共享实现 | §3.3 §5 |
| R4 JsonIncluder | 沿用（作为蓝图加载步骤） | §3.3 |
| R5 复合/facade | **D6 迁移目标**；`PcieEndpointIP` 走**冻结放开（独立治理，`ADR-X.20` D7/D8）**，非永久排除 | §5 §6 |
| R6 硬编码成员容器（SM） | **不迁移**（多继承 + 跨仓 `IComputeDevice`），保持叶子 | §5 §6 |
| R7 实例级端口数 | 类型级 MAX + 实例级 ACTIVE | §3.4 |

**蓝图「宿主无 outputs」的取舍**：端口暴露归宿主拓扑，蓝图只描述内部组成 ⇒ 宿主与蓝图各一份真源，避免端口两个真源。宿主绑定复用 `outputs[].internal`（见 §3.3）。

---

## 5. 实施路径

| 阶段 | 内容 | 前置 | 回滚 |
|---|---|---|---|
| D1 | 本文 + 蓝图 schema + 契约闸 | 无 | 纯文档/脚本 |
| D2 | Packet 边界硬化（`TlmUnitPacketPort` + 严格解析 + 时序/所有权契约，§3.5） | `TlmUnit` P1 契约层 | additive，删代码即回滚 |
| D3 | 可复用子拓扑基座（蓝图加载/校验/复制）+ 迁移 `ComputeCluster`/`CepMeshInterconnect` | D2 **+ `ADR-X.18` 签发（且其后续 ADR 覆盖多入向 / 自发事务，见 §6）** | ⛔ 非单容器：= **整棵父链子树同批**，或登记**显式过渡态豁免**（理由见 §5 连带阻塞②） |
| D4 | 实例级端口数（类型级 MAX + 实例 ACTIVE，additive） | D2 | 不改既有类型时零影响 |
| D5 | 类型级蓝图注册表 + 示例（同一蓝图实例化 ≥2 次、状态不串扰） | D3 | 注册表 API + `CepMeshInterconnect` 解析分支（单 change 可 revert；未注册默认时行为等价；V16-6 闭合 ≠ 生产类型级默认使用） |
| D6 | 叶子壳化试点（壳内保留 Bundle、**对外只暴露 Packet**）+ `TLMModule` 等 Legacy 清退 | D2/D3 | 分批 change（P5 试点设计：`docs/architecture/19-tlm-unit-leaf-shell-pilot-design.md`） |

**D3 先于 D6 的理由（2026-12-04 重写 —— 原前提经读码证伪）**

⚠️ 原句「D3 迁移的是容器级（子 `TlmUnit` 之间走 Packet，**不涉 Bundle 编解码**）」**为假**，实测：本文 §5 点名的两个 D3 目标，其蓝图子**今天都不是 `TlmUnit`**，而是 ChStream 模块 ——

| 目标 | 蓝图子 | 连接形态 | 证据 |
|---|---|---|---|
| `ComputeCluster` | **`CacheTLM`** ×2 | ChStream Bundle | `configs/templates/compute_unit_v1.json` |
| `CepMeshInterconnect` | **`RouterTLM`** ×N | **数字索引 ChStream 直连 + `latency`**（`{"src":"r00.1","dst":"r01.3","latency":1,"bandwidth":100}`） | `configs/interconnect/cep_mesh_2x2.json` |

⇒ 且按本文**自己的排序**，叶子壳化要到 **D6** 才发生 ⇒ 「子 TlmUnit 之间走 Packet」是把**未来时当现在时**；而 §3.1 边界规则（`:73`「壳负责 payload↔Bundle 编解码」）意味着迁移后的容器边界**必然做编解码** ⇒ **「D3 不涉 Bundle 编解码」与 §3.1 自相矛盾**。

✅ **修正后的理由（顺序保留，前提更换）**：D3 之所以可先于 D6，**不是**因为「不涉编解码」，而是因为 —— ① **codec 能力已由 P1 落地**（`ADR-X.20` 的 `TxnBlock` + `tlm_unit_codec` 五路径），其**对象层单点语义已由 P1 验收取证**（change `cpptlm-tlm-unit-kernel`，A-1~A-31 **31/31 PASS**，形态 = **单单元 loopback**，见 doc17 §1 的 E-1~E-5），D3 不待 D6 即有可用 codec；② **D6 的语义是「叶子规模化迁移 + Legacy 清退」，不是「codec 存在性」** ⇒ D3 依赖的是 codec **存在 + 对象层已验**，不依赖叶子**已迁完**。

⚠️ **验证载体必须分清（易误引点，特此钉死；2026-12-07 按归档实况重写）**：doc17 的 **PoC（拓扑数据流层）已实施并归档**（2026-12-05）—— `include/poc/` + `src/poc/` + `test/test_tlm_unit_poc_{topology,verification}.cc` 均存在，独立 target `cpptlm_poc`；doc17 `:5` 状态 = 「✅ 已实施（2026-12-05）」；change `cpptlm-tlm-unit-poc` 已归档。⚠️ **判据实况必须按组读（⛔ 不得概括为「P-0~P-6 PASS」）**：`P0 / P0b / P1 / P2 / P4 / P5 / P6` 与 `AC-POC-01~08`、`V17-1/2/12/18` = ✅ PASS；**`P3`（所有权/生命周期）= ⚠️ 部分** —— `P-3.5/3.6/3.7` PASS，而 **`P-3.1 / P-3.2 / P-3.4`（依赖 ASan 的 `heap-use-after-free` / `double-free` 确定性断言）按用户 2026-12-05 裁决交 CI，verify 报告明示「不判 pass」**（`.rddf/reviews/cpptlm-tlm-unit-poc-verify.md` §受阻/交 CI）。⇒ **结论更新**：D3 所需的**拓扑层证据载体已可用** —— 缺口 ① 的 ASan 面已由 2026-12-20 Debug+ASan 全量实跑覆盖（`ASAN_OPTIONS=detect_leaks=1 ./build-asan/bin/cpptlm_tests "~[vram_ctrl]"` → 2836 cases / 888894 assertions 绿，0 UAF，见 `.rddf/reviews/cpptlm-tlm-unit-general-infrastructure-v25-mapping.md` §0/§4）；缺口 ② doc17 的 V17 已回填 **19/21**（余 V17-17 / V17-21 文档级义务，见 doc17 §10 登记）。⚠️ D3 确实涉边界编解码，工作量估算须含此项，⛔ 不得再引用「不涉编解码」作减负依据。

**与真源 15 §7 的相位映射（桥接，非遗漏）**：`D2 → (P5 前置) Packet 平面` ｜ `D3 ↔ P6 容器迁移` ｜ `D6 ↔ P5 叶子壳化 + Legacy 清退`。⇒ ⚠️ 本文 **D3 先于 D6**（容器在前）与 doc15 §7 **P5 先于 P6**（叶子在前）**相位序相反**，这是**有意**的：本文 D3 只取「蓝图基座统一 + 容器类迁移」这一纯机制切片，而真源 15 的 P5 指的是「叶子壳化试点依赖 codec 成熟」⇒ 两者讨论的不是同一件事的前后件。旧句曾把 P6 归因为「只依赖 Packet 平面」，该归因在 doc15 无出处，已随本轮删除；**桥接关系本身保留作读者定位用**。

⚠️ **D3 的两个连带阻塞（必须与上段同时读，否则 D3 规划偏乐观）**：

1. **依赖 `ADR-X.18` 且落在其显式排除区**：`CepMeshInterconnect` 是**转发者**（入向请求 → 另一边界端口出向）⇒ 需 X.18 D3 出向请求路径 + D4 双通道槽；但 mesh 是**多入向**，而 X.18 **B-5 明文「只承诺单入向转发」**。`ComputeCluster` 的 cache miss 外发是**叶子自发请求** ⇒ 命中 X.18 **D7 显式排除**的「单元自发事务」（同登记见 doc17 §9 R10）。⇒ 状态**以 `ADR-X.18` 自身的 `## Status` 段为唯一真源**（本文不复述审稿轮次 —— 复述必然随其推进而陈旧）；且即便已签发也不覆盖这两类边界语义 ⇒ D3 的点名目标需要 **X.18 的后续 ADR** 或 D3 自身重定范围。
2. **迁移期父链仍是 ChStream ⇒ 触发 `ADR-X.21` D3b 跨平面硬错误**：现有父链 `GpuCluster→GpcCluster→TpcCluster→ComputeCluster`（`configs/**/gpu_2gpc_2tpc_2cu.json`）与 CEP 主拓扑（经 `outputs.internal` 指向 `r00` 等、四后缀 ChStream）**全是 ChStream 面** ⇒ 单个容器就地转 Packet 面会立刻撞上 D3b（`TlmUnitPacketPort ↔ ChStream*Port` 一律硬错误）⇒ **V16-8 的零回归必红**。⇒ ⛔ §5 表中「迁移子类可单独 revert」**低估了耦合面**：D3 的 revert 单位不是单容器，而是**整棵父链子树**。

⇒ 处置二选一（D3 立项前必须定，不留未决）：**① 按修正理由推进 D3，但同批处理父链拓扑**（该子树整体迁 or 显式过渡态豁免并登记）；**② 把 D3 重定为「蓝图基座统一 + 容器类迁移，外部平面转换待该子树 P5 完成后跟进」**，并写明过渡态豁免。评审判定顺序对调**不必要**（蓝图基座统一是纯机制、零边界语义，值得先行）。

**2026-12-16 裁决（architect，oracle 复核 APPROVE）**：采用上述**处置②**，并把 D3 显式拆成 **D3-α / D3-β**（旧 D3 行的「外部平面转换」部分由本条限定；旧行历史表述保留为原始设计目标）：

- **D3-α（先行，可立项）**：蓝图基座统一（蓝图 schema / 校验 / 复制，闭 `V16-4` 为其前置）+ 容器类迁移至蓝图基座；**不切换对外平面**（对外边界仍走 ChStream 现状），不依赖 X.18 后续 ADR。D4（实例级端口数）可独立并行，D5（类型级蓝图注册表）依赖 D3-α。
- **D3-β（延期，不在当前 D3）**：外部平面转换（容器对外转 `TlmUnit` Packet 边界、多入向转发、单元自发事务边界语义）。前置 = 该子树 **P5 叶子壳化完成** + **X.18 后续 ADR**（覆盖 B-5 多入向 / D7 单元自发事务）+ 父链子树同批迁移或显式过渡态豁免登记；另立 change / ADR，不纳入 D3-α。
- **过渡态豁免 5 条边界（D3-α 期间必须遵守）**：
  1. **平面边界**：豁免期内迁移容器对外仍走 ChStream；豁免对象是 §3.1 / `ADR-X.20` D2「外部仅 Packet」的**目标态**，⛔ 不是允许 `TlmUnitPacketPort ↔ ChStream*Port` 直连混接（`ADR-X.21` D3b 始终绝对禁止）。
  2. **类型绊线边界**：D3-β 之前，改继承 `TlmUnit` 的容器**不得**在自身 `PortManager` 注册 L1 裸 ChStream 端口（`src/core/module_factory.cc:745/757`），不得新增「直接内部属主为 `TlmUnit`」的多层 exposed 引用（`:939/:2067`）；`CepMeshInterconnect` 带 `latency:1` 的 ChStream 边须留在非 `TlmUnit` 端点路径。
  3. **能力宣称边界**：D3-α 完成 ≠ P6 完成 ≠ 外部 Packet 契约达成；`V16-6` 仅证蓝图多实例隔离。
  4. **语义排除边界**：多入向转发（X.18 B-5）与单元自发事务（X.18 D7）仍不支持，归 P5 后的后续 ADR；不得引 `P-6.2a/b` 为「多入向已支持」。
  5. **时效与回滚边界**：豁免按容器列白名单（退出条件 = 该子树 P5 + 后续 ADR + D3-β 完成）；回滚单位按父链子树计（见 §5 连带阻塞②）。

**纪律**：D1~D6 每段独立可验证、独立可 revert；⛔ 不得在 `TlmUnit` 生产装配就绪前宣称「业务拓扑已基于 TlmUnit」；⛔ 不得新增 `BlueModule` 命名或并行容器基类。

---

## 6. 风险与开放项

- **G2 时序未定**：Packet 平面现状无事件调度（§3.5）⇒ D2 前必须钉死「同步 vs 调度」；否则 `latency` 是静默假承诺。
- **G3 所有权未定**：`PacketPool` 回收点未约定 ⇒ UAF / 泄漏风险（对照 `ADR-X.20` F-4/F-5）。
- **G1 严格解析的回归面**：Step 6 WARN+continue 对既有非 TlmUnit 路径必须保留 ⇒ 严格化只对 `TlmUnit` 端点生效（白名单/类型判定），否则破坏 V16-8 零回归。⚠️ 端点名**拼错且对端是 TlmUnit** 的判定洞由 `ADR-X.21` **D3** 封死（「连接任一端声明/解析为 `TlmUnit` ⇒ 整条 connection 硬错误」）。
- **冻结面**：`pcie_endpoint_ip.hh` 的放开属独立治理（`ADR-DGPU-08` SU）；本设计不扩大冻结面。`PcieEndpointIP` 是 **D6 迁移目标（走冻结放开）**，**不是永久排除**（与 §4 / `ADR-X.20` D7/D8 一致）。
- **R6 例外**：`StreamingMultiprocessorTLM` 保持叶子（多继承 + 跨仓 `IComputeDevice`）。
- **需 ADR（D2 前签发）**：`ADR-X.21-tlm-unit-packet-plane-contract.md`（**Accepted**，oracle 2 轮 + critic 1 轮，0 BLOCKER）—— 复用 `connections[]` vs 新增键口径、`TlmUnit` 端点失败/成功双侧守卫（D3/D3b）、Step 7c 分流（D7b）、时序/所有权/背压（D4/D5/D6）、`mirrorExisting*` 注册 API（D7）。类型级 MAX 模板化（additive 可 revert）留 D4 change design，不必升 ADR。
- **跨平面直连与 Step 7c 分流是硬约束**：`TlmUnit` Packet ↔ ChStream Bundle 直连（含 Step 7a mirror 端口）⇒ 硬错误；宿主 exposed 子 `TlmUnit` 端口必须走 Packet 接线而非四后缀规则。二者缺一则「Bundle 只在 TlmUnit 内部」不成立。
- ✅ **开放项 · 多层 exposed（已闭合，2026-12-22 更新）**：原 2026-12-04 登记的「多层 exposed 无已批准路径」已由 **`ADR-X.25` D25-4 / PPR-12** 解除 —— TlmUnit Packet 平面支持**任意深度递归解析与 `outputs`/`inputs` 别名**（解析深度上限常数 `32`）；非 TlmUnit 既有 exposed 单层上限保持不变。实现载体 = change `cpptlm-tlm-unit-general-resolver`（已归档，2026-12-20），判据 = `[x25-resolver]` 的 V25-7 用例。
- ⚠️ **D3 对 `ADR-X.18` 的依赖 + 排除区**（2026-12-04 登记，详见 §5 重写段；**2026-12-16 裁决后：该依赖仅属 D3-β，D3-α 蓝图基座不依赖**）：`CepMeshInterconnect`（转发者·多入向）命中 X.18 **B-5**「只承诺单入向」；`ComputeCluster`（cache miss 自发外发）命中 X.18 **D7**「不裁单元自发事务」。⇒ 状态**以 `ADR-X.18` 自身 `## Status` 段为唯一真源**（本文不复述审稿轮次 —— 复述必随其推进而陈旧）；且即便已签发也不覆盖上述两类 ⇒ D3-β 前置 = X.18 已决 **+** 其后续 ADR（多入向 / 自发事务）+ P5。⚠️ 规划 D3 时读到「X.21 已 Accepted」**不等于** D3-β 前置全清。
- ⚠️ **D3-β 的 revert 单位 = 整棵父链子树，非单容器**（2026-12-04 更正；**2026-12-16 裁决后适用 D3-β**）：现有父链（GpuCluster→Gpc→Tpc→ComputeCluster；CEP 主拓扑经 `outputs.internal` + 四后缀 ChStream）全是 ChStream 面 ⇒ 单容器转 Packet 面即触发 X.21 **D3b** 硬错误 ⇒ V16-8 零回归必红。⇒ 同批处理该子树或登记显式过渡态豁免；D3-α 的豁免边界见 §5 裁决。
- **未实施声明（2026-12-07 历史快照；2026-12-18 更新：D1/D3-α/D4/D5 已完成归档；2026-12-22 更新：P5 已归档 2026-12-20，现行未完成仅 D3-β/D6-清退/P6）**：**D3~D6 中 D3-β / D6 未实施**（D3-α / D4 / D5 已归档；D2 部分实施，见下），本文涉及未实施项的表述均为设计目标。⚠️ **D2 已部分实施**（随 `cpptlm-tlm-unit-subtopology` 归档，AC-1~AC-14 PASS，**AC-6 附 worktree 环境例外**）：**已落地** = 端口薄子类（AC-2）+ 装配守卫 G1/G1b/G1c（AC-3/4/5/13/14）+ **时序契约**（`latency≠0` 硬错误，AC-7）+ **背压/发送失败**（`send` false ⇒ `TlmUnitBoundaryError`，AC-8）+ **所有权**（入向接收方释放 / 出向副本 / 池归零 / ASan 零 UAF，AC-8）；环检测（AC-10）**属 `ADR-X.18` V-14 义务，⛔ 不计入 D2 定义项**。**D2 的 G3 `payload_type` 严格解析已由 M5 补齐（2026-12-08）；`ADR-X.21` V-3f 混合形态用例已于 2026-12-15 补齐**。⚠️ §5 D2 行的「严格解析」**术语过载**：G1（端点严格，**已落地**）≠ G3（`payload_type`，**已落地（M5，2026-12-08）**）—— 引用时须消歧。

---

## 7. Verification（可勾选验收判据，前瞻）

> **判据回填（2026-12-07 · architect）**：依据 `cpptlm-tlm-unit-subtopology` 归档验收（`.rddf/reviews/cpptlm-tlm-unit-subtopology-verify.md`，AC-1~AC-14 PASS）与 `cpptlm-tlm-unit-poc` 归档验收（`.rddf/reviews/cpptlm-tlm-unit-poc-verify.md`；⚠️ 该报告 `P3` = **部分**，见 §6 的 P-3 交 CI 说明）。映射：**V16-2 ← AC-4**（PPR-06 跨平面直连拒绝 / PPR-07 legacy 端口拒绝）· **V16-3 ← AC-1 + AC-3**（复用 `connections[]` 绑定 / PPR-04 TlmUnit 端点拼错 ⇒ 硬错误）· **V16-5 ← AC-9**（PPR-09 跨边界往返 8 字段逐等 + 池计数归零）。**V16-8 已回退 `[ ]`**（理由见其行内注：`[cep]` 6 条在 worktree 内红，可复跑、非不可达）。**仍 pending（5 条）**：V16-1（业务子类菱形证明，D3 范围）· V16-4（蓝图契约，D5）· V16-6（多实例不串扰，D5）· V16-7（`port_count`，D4）· V16-8（零回归，待主树复跑）。⚠️ 判据集合**零变更**，只更新状态。

- [x] **V16-1**：`TlmUnit` 业务子类可包含子 `TlmUnit` 成员与 `ChStreamModuleBase` 成员，编译期证明无多继承菱形（`static_assert(!is_base_of<ChStreamModuleBase, TlmUnit>)`）。
- [x] **V16-2**：契约闸解析 `connections[]` 的端点类型，命中「`TlmUnit` Packet 端口 ↔ `ChStreamModuleBase` 的 Bundle Stream 任意直连」⇒ 红（不靠 grep 文本，靠端点类型解析；不只限宿主方向）。
- [x] **V16-3**：Packet 连接复用既有 `connections[]` + Step 5/6 成功绑定；`TlmUnit` 端点解析缺失 ⇒ 硬错误（非 TlmUnit 端点仍 WARN）。
- [x] **V16-4**：蓝图契约违例（空 `modules` / 含 `outputs`/`inputs`）⇒ 装配失败且错误含蓝图路径。⚠️ **判据回填（2026-12-16 · architect）**：按 change `cpptlm-tlm-unit-blueprint-contract-gate` 验收 —— 共享校验 `include/utils/blueprint_contract.hh` 接入 `ComputeCluster` / `CepMeshInterconnect` / `ApuSoC`；负例 + 正控 `test/test_tlm_unit_blueprint_contract.cc`（`[tlm_unit][blueprint]`）；契约闸 `scripts/test/tlm_unit_blueprint_contract_check.sh` 注册 ctest `blueprint_contract_check`；证据见 `.rddf/reviews/cpptlm-tlm-unit-blueprint-contract-gate-verify.md`。
- [x] **V16-5**：`TxnBlock` 经 Packet → Bundle → Packet 往返逐字段相等（8 字段），无静默改写。⚠️ **载体 = Bundle 扁平字段，非 extension 存活**（ChStream 边界重建 Packet ⇒ extension 必丢，见 `ADR-X.20` D2 / doc17 P-2.2）⇒ 本条与 **V17-4（肯定面：8 字段逐等）/ V17-5（否定面：extension 跨 ChStream 跳必死）** 是同一不变量的两层表述（本条 = D2/D6 的设计目标验收，V17-4/V17-5 = PoC 先行取证），**有意分层，非重复**。
- [x] **V16-6**：同一蓝图实例化 ≥2 次，两实例内部状态互不串扰、端口各连各的。⚠️ **判据回填（2026-12-18 · architect）**：按 change `cpptlm-tlm-unit-d5-blueprint-registry` 验收（7/7 AC PASS，`.rddf/reviews/cpptlm-tlm-unit-d5-blueprint-registry-verify.md`；实现 `17fc0f71`）—— `ModuleFactory` 类型级蓝图注册表（`registerBlueprint` / `getBlueprint` / `unregisterBlueprint`）+ `CepMeshInterconnect` 解析接入（显式非空覆盖类型级默认 / 显式空抑制默认）；真实容器多实例隔离取证（`CepMeshInterconnect` 两实例共享同一类型级默认、`ComputeCluster cu_count=2`：内部对象地址 / `getStableId()` 互异、双向状态修改互不影响、端口各绑独立对端且 A/B 注入计数互斥、`PacketPool` 回基线）；测试缺口补齐 change `cpptlm-tlm-unit-d5-blueprint-registry-test-gaps`（4/4 AC PASS，`.rddf/reviews/cpptlm-tlm-unit-d5-blueprint-registry-test-gaps-verify.md`）补 `ApuSoC` 显式 topology 正控 / 非法 `template`（`null` + object）拒绝 / `BlueprintGuard` 非空旧值恢复；判据 `test/test_tlm_unit_blueprint_registry.cc`（`[blueprint_registry]` 15 cases / 163 assertions；`[tlm_unit][blueprint]` 21 cases / 229 assertions）；归档 `openspec/changes/archive/2026-12-18-cpptlm-tlm-unit-d5-blueprint-registry/`。能力宣称边界：V16-6 闭合 = 蓝图多实例隔离已证，**类型级默认蓝图的生产使用**不在 V16-6 内（O-2/O-3）。
- [x] **V16-7**：`port_count` 收缩生效（只绑前 K 组）；越界 ⇒ 硬错误；未给 ⇒ 与现状行为等价。⚠️ **判据回填（2026-12-17 · architect）**：按 change `cpptlm-tlm-unit-instance-port-count` 验收（4/4 AC PASS，`.rddf/reviews/cpptlm-tlm-unit-instance-port-count-verify.md`）—— `ChStreamModuleBase::active_port_count()` + adapter active 计数；`ModuleFactory` Step 7 只建前 K 组端口；首期 5 类型（`CrossbarTLM` / `CoherentXBarTLM` / `ArbiterTLM2` / `ArbiterTLM4` / `RouterTLM`）；`[port_count]` 判据 `test/test_instance_port_count.cc`；归档 `openspec/changes/archive/2026-12-17-cpptlm-tlm-unit-instance-port-count/`。
- [x] **V16-8**：不含新增语义的既有配置**零回归**（`[pcie]`/`[cep]`/`[dgpu_soc_timing]` 全绿）；Step 6 对非 TlmUnit 端点仍 WARN+continue。（2026-12-09 回填：主仓工作树复跑 `[pcie]`/`[cep]`/`[dgpu_soc_timing]` 全绿，WARN+continue 分支在位；2026-12-20 Debug+ASan 全量复跑亦绿，见 v25-mapping §0）

---
**判据回填登记（2026-12-09 · 实施事实）**：**V16-1**（编译期无多继承菱形）与 **V16-8**（既有配置零回归 + Step 6 对非 TlmUnit 端点仍 WARN+continue）**已勾** —— 后者的旧「未勾理由」（worktree 内 `.gitignore:64` 使归档目录不可见）**已解除**：2026-12-09 主仓工作树复跑 `[pcie]` 36773/452 · `[cep]` 14346/659 · `[dgpu_soc_timing]` 12024/37 全绿，且 `src/core/module_factory.cc:1094/1096` 的 WARN+continue 分支仍在 ⇒ **判据字面满足**。
**未勾 3 条（2026-12-09 时点；后续回填见下方 2026-12-16 / 2026-12-17 / 2026-12-18 三条）**：V16-4（蓝图契约面只落到 1/3：只查 `modules` 键存在，不查空数组 / `outputs`/`inputs` ⇒ 部分实现）、V16-6（多实例只证「可建」，无隔离 / 端口对偶断言 ⇒ 部分实现）、V16-7（实例级端口数收缩未实施 ⇒ 属 D4 / backlog R7）。
证据与回填清单见 `.rddf/reviews/tlm-unit-decision-alignment-audit.md`（§4）。⛔ 本段不代裁。

**判据回填（2026-12-16 · architect）**：**V16-4 已勾** —— change `cpptlm-tlm-unit-blueprint-contract-gate` 已实施：共享蓝图契约校验接入三个加载入口（`ComputeCluster` / `CepMeshInterconnect` / `ApuSoC`），违例抛错且错误消息含蓝图路径；负例 + 合法正控 `test/test_tlm_unit_blueprint_contract.cc`（`[tlm_unit][blueprint]`）；蓝图契约闸 `scripts/test/tlm_unit_blueprint_contract_check.sh`（ctest `blueprint_contract_check`，含反向自测）。**现行未勾 2 条**：V16-6 · V16-7。证据见 `.rddf/reviews/cpptlm-tlm-unit-blueprint-contract-gate-verify.md`。

**判据回填（2026-12-17 · architect）**：**V16-7 已勾** —— change `cpptlm-tlm-unit-instance-port-count` 已实施并归档（4/4 AC PASS）：`ChStreamModuleBase::active_port_count()` / `set_active_port_count` + adapter active 计数；`ModuleFactory` 校验 `params.port_count ∈ [1, MAX_N]` 且只创建/绑定前 K 组端口（缺省 = MAX_N 等价现状，K=1 保 `[0]` 命名）；首期 5 类型叶子循环消费 `active_port_count()`；越界/非法/不支持类型/未激活连接/运行期未激活投递 fail-loud，`K<MAX_N` 装配期 WARN；判据 `test/test_instance_port_count.cc`（`[port_count]`），全量回归 `887944 assertions / 2764 cases` 全绿。**现行未勾 1 条**：V16-6。证据见 `.rddf/reviews/cpptlm-tlm-unit-instance-port-count-verify.md`。

**判据回填（2026-12-18 · architect）**：**V16-6 已勾** —— change `cpptlm-tlm-unit-d5-blueprint-registry` 已实施并归档（7/7 AC PASS）：`ModuleFactory` 类型级蓝图注册表（`registerBlueprint` / `getBlueprint` / `unregisterBlueprint`）+ `CepMeshInterconnect` 解析接入（显式非空覆盖类型级默认 / 显式空抑制默认 / 未注册时行为等价现状）；真实容器多实例隔离取证（`CepMeshInterconnect` 两实例共享同一类型级默认、`ComputeCluster cu_count=2`：内部对象地址 / `getStableId()` 互异、双向状态互不影响、端口各绑独立对端且 A/B 注入计数互斥、池回基线）；测试缺口补齐 change `cpptlm-tlm-unit-d5-blueprint-registry-test-gaps`（4/4 AC PASS）补 `ApuSoC` 显式 topology 正控 / 非法 `template`（`null` + object）拒绝 / `BlueprintGuard` 非空旧值恢复；判据 `test/test_tlm_unit_blueprint_registry.cc`（`[blueprint_registry]` / `[tlm_unit][blueprint]`）。**V16 判据 8/8 全勾**（判据集合零变更，只更新状态）。证据见 `.rddf/reviews/cpptlm-tlm-unit-d5-blueprint-registry-verify.md` 与 `.rddf/reviews/cpptlm-tlm-unit-d5-blueprint-registry-test-gaps-verify.md`。

## 8. 相关文档

| 文档 | 关系 |
|---|---|
| `15-tlm-unit-architecture.md` | 事务层真源（§3.2 叶子形态 / §7 迁移 / §8 开放项） |
| `19-tlm-unit-leaf-shell-pilot-design.md` | P5 叶子壳化试点设计（D6 首切片）：`CacheTLM` 经 `TlmUnitPacketShell` 壳化 + payload↔Cache Bundle 映射 + Bundle 不越壳守卫 |
| `ADR-X.20` | `TlmUnit` 决策源（Accepted）；D7/D8 冻结面与迁移目标 |
| `02-complex-topology-architecture.md` | 复杂拓扑现状与既有 JSON 格式（Step 5/6 连接语义） |
| `06-inter-module-network.md` | Bundle 与互联基线（L4 StreamAdapter / L3 ChStream） |
| `02-transaction-architecture.md` | §10 演进方向（P1~P5 已实施 / P6 规划中） |
| `ADR-X.15` | SimModule 暴露端口数据通路（`outputs[].internal` + `findInternalPath`） |
| `ADR-X.19` | `TLMModule` 等 Legacy 基类清退（D6） |
