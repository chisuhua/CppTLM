# ADR-X.20: TlmUnit 事务层内核（Packet 边界 + 单元内事务账本 + 分层时序）

## Status

Proposed — 2026-12-02（oracle 咨询 + 评审闭环；critic 复审 APPROVE_WITH_CONDITIONS，0 BLOCKER；审稿报告见 `.rddf/reviews/ADR-X.20.md`）

## Metadata

- **Author**: architect（build agent · architect mode）
- **Parent**: 无（新增决策）。**取代** BlueModule 计划（`.rddf/plans/20261201-blueprint-module-unification.md` 所声明的 `ADR-X.18`，**从未签发**）；与 `ADR-X.8`（分片设计）、`ADR-X.19`（TLMModule 删除）的关系见「关联」。
- **关联 change**: `backlog: cpptlm-tlm-unit-kernel`（待 planner 立项；立项后回填 AC 编号）
- **AC 映射**: 本文件 Verification 章 V-1~V-13 为前瞻判据；立项后回填 change AC 编号
- **审稿报告**: `.rddf/reviews/ADR-X.20.md`（oracle 3 次 + critic 复审）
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
| F-5 | `tlm_generic_payload::reset()` **delete 全部 extension**；`PacketPool::acquire` 每次 reset 两次、`release` 再 reset | `include/tlm/tlm_stub.hh:155-168`；`include/core/ext/packet_pool.hh:70-82,150-160` |
| F-6 | `EventQueue` 比较器**只比 `fire_time`**；`run()` 处理完**从不 delete** `Event*` | `include/core/event_queue.hh:37-57` |
| F-7 | 每个 `SimObject` 每拍调度一个 `TickEvent`；`TickEvent::process` 调 `tick()` 后重新调度 | `include/core/sim_object.hh:115-117,584-587` |
| F-8 | `SimModule::tick` 默认递归子模块（同拍同步） | `include/core/sim_module.hh:215-220` |
| F-9 | `ChStreamModuleBase : SimObject` 与 `SimModule : SimObject` 是**兄弟**（非虚继承） | `include/core/chstream_module.hh:26`；`include/core/sim_module.hh:31` |
| F-10 | `CpuCluster::tick` 与 `PcieEndpointIP::tick` 均覆写 `tick()`（后者带显式定序 INV-3） | `include/tlm/cluster/cpu_cluster.hh:54`；`include/tlm/pcie/pcie_endpoint_ip.hh:113-114` |
| F-11 | `DGpuBoard` 自持 `EventQueue`；`main.cpp` 另有 `EventQueue` ⇒ 「全局唯一时钟」当前**不成立** | `src/tlm/gpu/dgpu_board_shell.cc:45-50`；`src/main.cpp:134` |
| F-12 | 33 个 Bundle 类型；`bundle_serialization` 只是同类型 memcpy | `include/bundles/`；`include/bundles/bundle_serialization.hh:24-38` |
| F-13 | 冻结面实况：`cep_freeze_check.sh` 的 `FROZEN_GLOBS` **不含** PCIe/Bundle 头；实际仅 `test_cep_module_factory_seam.cc` 守 `pcie_endpoint_ip.hh`（frozen 向量）与 `cpptlm_emulator.h`（独立 TEST_CASE），另 3 条路径是**不存在的旧路径**（恒绿） | `scripts/test/cep_freeze_check.sh:46-173`；`test/test_cep_module_factory_seam.cc:114-142` |
| F-14 | `set_data_length` 是 **delete[] + new + memset**；`Packet::payload_resize` 因此是「清空」而非「扩容」 | `include/tlm/tlm_stub.hh:220`；`include/core/packet.hh:234-239` |

### 三个结构性问题

1. **事务元数据过不了 ChStream 边界**（F-3/F-4/F-5）：出向新建 Packet 不带 tid，入向包被秒回收。任何「把 root/split/role 放在 payload extension 上等子响应」的模型，在包回收时静默蒸发。
2. **`TlmUnit : SimModule` 不能同时是 `ChStreamModuleBase` 叶子**（F-9）：非虚菱形不可编译；若把 `tick()` 设为 final，`TlmUnit` 自身子类将无法覆写（F-10 是既有 `SimModule` 的覆写，与本条无关）。
3. **时间层没有确定性基础**（F-6/F-7/F-11）：单 key 比较器 + 事件泄漏 + 双 EventQueue。R2「同拍 Delivery 先于 Tick」在当前实现下无法保证。

---

## Decision（决策）

**D1 — Unit 层：`TlmUnit : SimModule`；`tick()` 保留可覆写，新增 `on_tick()` 默认钩子。**
`virtual void tick() override { for (child) child->tick(); on_tick(); }`，子类实现 `on_tick()`。**不做多继承**（`ChStreamModuleBase` 是兄弟，非虚菱形）。叶子的定义 = **`SimModule` 壳**：内部组合一个 `ChStreamModuleBase` 叶子（Bundle 只到壳内），或一个纯 `SimObject` 的 Packet 叶子。
- 物理落点：`include/core/`（与 `sim_module.hh` 同层）。
- `tick()` **不做 final** 的理由是给 `TlmUnit` 自身子类保留逃生门；`PcieEndpointIP` 仍派生 `SimModule`（不派生 `TlmUnit`），其 INV-3 定序**不受影响**；`CpuCluster` 等既有覆写迁移到 `TlmUnit` 时再删。

**D2 — 边界：外部只暴露 Packet 端口，Bundle 不出 `TlmUnit`；两条载荷路径显式分开。**
- **外部 `TlmUnit↔TlmUnit` 的 Packet 跳**（请求与响应**两个方向**）：事务身份用 **`TxnIdExt{uint64_t root_tid; uint8_t role; uint8_t flags;}`**（extension 随 Packet 存活；该跳**不经过** ChStream adapter）；载荷类型/长度用 `ProtoMetaExt`（D4）。
- **壳内 `TlmUnit → ChStream 叶子` 的跳**：用 **Bundle 字段**（ChStream 边界会丢 extension，F-3/F-4；`ChStreamTargetPort` 入向还会秒回收 Packet）。壳单元在边界做显式转换（shell ↔ 外部身份 ↔ Bundle 字段）。
- **角色语义**：`role ∈ {ROOT, CHILD, FRAGMENT}`（`ROOT` = 根事务；`CHILD` = 父事务派生的子事务；`FRAGMENT` = 分片）。
- codec 负责两段互转；出向响应必须携带 `(root_tid, role)`；**缺失或非法 ⇒ 首个响应 fail-loud**（装配期只能校验类型注册，`root_tid` 属运行期）。
- ⚠️ **事务身份与载荷元数据是两层语义**，故 `TxnIdExt` 与 `ProtoMetaExt` **分立**（D4）。`TransactionContextExt` **不扩字段** —— 保持 ADR-X.8 §3 的 `parent_id`/`fragment_id`/`fragment_total` 标识语义原样（F-1）。

**D3 — 事务账本：单元内 `TransactionLedger`，Packet 只做搬运。**
账本键 = 局部 tid，持有 root↔children、期望片数、到达位图、deadline、取消传播。边界处**显式转换**（进：从 Packet/Bundle 读出 → record；出：record → 打包到 Packet/Bundle）。**不以 payload extension 作为跨边界的唯一真源**（F-3/F-5）。

**D4 — 载荷：`ProtoMetaExt{uint8_t type_id; uint8_t flags; uint16_t len;}` + 复用 `payload->data`。**
⚠️ **只管载荷类型/长度**；**事务身份走 `TxnIdExt`（D2）** —— 两者分立，不合并。
不用 `std::vector`（重复分配/生命周期）；不用每 Bundle 模板 extension（把 Bundle 类型重新暴露到边界，且 `typeid` 跨 `.so` 不可靠）。
- `type_id` 用**单一定义单元**的显式注册表：`type_registry.cc` 的**外链单例** + 显式 `register_type` 初始化，保证**同一链接单元（可执行 / 静态库）内**唯一。⚠️ 静态库被多个 DSO 各链一次 ⇒ 每个 DSO 一份；跨 DSO 唯一需要共享库或显式导出，**PoC 不支持**。`inline` 函数内 static 同理，不得作为「跨 TU 唯一」的方案。
- 跨 `TlmUnit` 一律 **deep copy**；新增 `Packet::clone_for_split()` 作为**唯一**拷贝入口。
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
- 记账：`TransactionLedger`（跨单元正确性所必需，超时/取消是全局的）。
- 机械拆分/重组：`TxnBoundary : TlmUnit`（**子类型**，有状态，**禁域状态**：不认识 hit/miss/协议名），按字节/地址边界切开、按 `split_id` 拼回。
- 语义拆分：仅叶子内部（sector/multi-beat/interleave），判据 =「必须知道自己是 Cache 还是 Memory 才能决定怎么拆」。
- **不**做无状态连接基类（重组天然有状态）；**不**把分片放进 xbar/互连（`coherent_xbar_tlm.cc:52` 的共享 payload 是反例）。

**D7 — 冻结范围：本 ADR 只放开 `pcie_endpoint_ip.hh`；其余冻结头保持不动。**
- **放开**：`include/tlm/pcie/pcie_endpoint_ip.hh` —— **不在** `ADR-DGPU-08` §2.4 的 4 头冻结集内；Catch2 `frozen` 向量实际守着它。
- **保持冻结**：`include/abi/cpptlm_emulator.h`（23 ABI）；`include/tlm/gpu/pcie_endpoint_tlm.h`、`include/tlm/gpu/pcie_display_device.hh`、`include/bundles/pcie_bundles_tlm.hh`（`ADR-DGPU-08` §2.4 / Inv-3 的 4 头冻结集）。
- ⚠️ **两条通道**：
  - **CEP manifest**（`scripts/test/cep_freeze_check.sh` 的 `FROZEN_GLOBS`）：**不含** PCIe/Bundle 头 ⇒ `--update --authorized-by` 不适用。
  - **Catch2 守卫**（`test/test_cep_module_factory_seam.cc:114-142`）：`:114-120` 守 `cpptlm_emulator.h`；`:131-142` 的 frozen 向量守 `pcie_endpoint_ip.hh`；另 3 条是**不存在的旧路径**（恒绿）。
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

---

## 选项对比

| 选项 | 结论 | 理由 |
|---|---|---|
| **A. 事务层建在 `Packet` + payload extension 上** | ❌ 不采用 | ChStream 边界双向丢元数据（F-3/F-4），池回收删 extension（F-5）⇒ 规模化后每个叶子都要重做 |
| **B. 分片只作为边界单元能力，事务层只记账不做通用 split/aggregate** | ⚠️ 备选 | 砍掉 ~80% 风险面、先交付价值；但父/子聚合仍需账本，不能完全去掉 |
| **C. `TlmUnit` 容器 + Packet-only 边界先行，拆分/聚合/时间分阶段** | ✅ **采用** | 每阶段独立可回滚；先固定「元数据过界 fail-loud」这个分水岭，再上复杂事务 |
| **D. 复活 `TLMModule` 的钩子/`FragmentBuffer`** | ❌ 不采用 | 与 `ADR-X.19` D1/D3 正面冲突（零使用者、偏离 ADR-X.8） |

---

## Consequences（后果 / 代价）

### 正面

- 拓扑只依赖 `TlmUnit` 的 Packet 边界，内部叶子可替换（ChStream ↔ 直连），Bundle 不再外泄。
- 事务账本独立于 Packet 生命周期，绕开 ChStream 元数据丢失与池回收问题。
- 分片/拆分能力以「能力」提供，使用方式由单元内部决定（符合 Cache Hit/Miss/Hom 场景）。
- 时间层获得确定性基础（tiebreak + 泄漏修复 + 单钟断言）。

### 负面 / 代价

- 每个 `TlmUnit` 边界需 codec + 账本，存在每跳开销。
- `EventQueue` 语义变更（tiebreak）会平移同拍顺序，需 golden 回归。
- 迁移面大：NICTLM、容器、配置、测试；需分阶段 + 双轨。
- 冻结面放开需走「两条通道」：改 Catch2 `frozen` 向量 + 补替代判据；CEP manifest 的 `--update --authorized-by` 对 PCIe 头**不适用**。

### 风险

| # | 风险 | 缓解 |
|---|---|---|
| R1 | 出向元数据丢失 ⇒ 聚合器静默挂死 | D2 的 fail-loud（V-3a / V-3b） |
| R2 | 拆分器持有入站 Packet ⇒ UAF | D3 账本拷贝；`clone_for_split` 唯一入口 |
| R3 | `fragment_id/total` 是 `uint8_t`，>255 静默回绕 | 显式拒绝；ADR 登记宽化备选 |
| R4 | 仿真结束前超时事件不触发 | 收尾扫描账本，fail-loud |
| R5 | 把 `tick()` 设计成 final 会剥夺 `TlmUnit` 自身子类的逃生门 | D1 不 final + `on_tick` |
| R6 | 冻结放开被误当“净减防护” | D7 替代判据 |
| R7 | 与 `ADR-X.8`/`ADR-X.19` 口径混淆 | D8 显式声明 + 两份 ADR 的 Status Update |

### 回滚路径

每个 Phase 独立 commit；PoC 只新增不替换（`TlmUnit` 新基类 + 新测试拓扑），最坏 revert 该 Phase 即回到现状。

---

## Verification（可勾选验收判据）

- [ ] **V-1**：`TlmUnit : SimModule` 存在（落点 `include/core/`）；`tick()` **非 final**，含 `on_tick()` 钩子；无多继承菱形。
- [ ] **V-2**：PoC 覆盖两种叶子形态（Packet 直连 + ChStream 叶子被壳包住），同一边界语义。
- [ ] **V-3a**（外部跳）：`TlmUnit↔TlmUnit` 的 Packet 响应缺 `TxnIdExt` 或 `(root_tid, role)` 非法 ⇒ **首个响应 fail-loud**（装配期仅校验类型注册），错误含单元名。
- [ ] **V-3b**（壳内跳）：ChStream 叶子响应缺 tid ⇒ 壳内 codec fail-loud；证明两套载荷路径都被守住。
- [ ] **V-4**：1 父 → 2 子（不同延迟、乱序完成）聚合出**恰好一个**父响应；错误分支（一个 child error）与超时分支（仿真结束仍未完成）均 fail-loud。
- [ ] **V-5**：嵌套拆分（父 unit 内子 unit 再拆）父只看到 1 个响应（中间层不误聚合）。
- [ ] **V-6**：Event 不再泄漏（`run()` 后计数归零）；同配置两次运行事件序列 hash 相同；**打乱 JSON `modules` 顺序结果不变**（由 `(stable_id, intra_id)` 保证；同一完整 key 两事件 ⇒ fail-loud）。
- [ ] **V-7**：**同一 `ModuleFactory` 装配树内** `event_queue` 不一致 ⇒ fail-loud；`DGpuBoard` 每卡独立 EQ 仍允许（`src/tlm/gpu/dgpu_board_shell.cc:26`）。
- [ ] **V-8**：10k 事务后 `PacketPool::current_usage()` 归零 + ASan 干净 + 在途事件归零。
- [ ] **V-9**：`[cep]` / `[pcie]` / `[dgpu_soc_timing]` 全量无回归；`--list-types` 新增类型经 `config_type_registration_check.sh`。
- [ ] **V-10**（冻结）：`cpptlm_emulator.h` 零 diff；放开 `pcie_endpoint_ip.hh` = Catch2 `frozen` 向量移除该项 + 替代判据（wire-format 快照 + 23 ABI test + `[pcie]`/`[e2e]` 全量）；`pcie_display_device.hh` / `pcie_bundles_tlm.hh` **保持冻结**。
- [ ] **V-11**：`TxnBoundary` 违反「禁域状态」契约 ⇒ 红。命令示例：`grep -nE '\b(hit|miss|mesif|moesi|chi|cxl|tilelink)\b' include/core/txn_boundary*.hh | grep -v '//'`（命中非注释行 ⇒ 红）。
- [ ] **V-12**：同一链接单元内两个 TU `register_type` 同名 ⇒ 返回**同一 id**；跨 DSO 不保证（与 D4 退让条款一致）。
- [ ] **V-13**：`type_id > 255` 或 `len > 65535` ⇒ 边界 **fail-loud**（不得回绕/截断）。

---

## 关联

- **取代**：BlueModule 计划（`ADR-X.18` 未签发）—— 继承其容器目标（R2/R3/R4），**R7 未覆盖**（见 D8 映射表），不是无差别超集。
- **关系（非取代）**：`ADR-X.8`（分片设计）—— 本 ADR 复用其标识设计，**不复活** `TLMModule` 的 `FragmentBuffer`；`ADR-X.19`（TLMModule 删除）—— 删除的是偏离实现，**不否定分片能力**。
- **真实约束**：`ADR-CEP-07` 决策 6 / `INV-CEP-07-IC5`（冻结面）；`ADR-DGPU-08` §2.4 / Inv-3（4 头冻结集 + 23 ABI）—— `pcie_display_device.hh` / `pcie_bundles_tlm.hh` 在其内，本 ADR **不动**。
- **复用（不受影响）**：`ADR-X.15`（SimModule exposed-port 数据通路）—— `TlmUnit` 壳内组合 `ChStreamModuleBase` 叶子时沿用该机制，不推翻。
- **真源**：`docs/architecture/15-tlm-unit-architecture.md`（本 ADR 的详细架构）、`docs/architecture/02-transaction-architecture.md`（交易处理现状）。

## Status Update

- **2026-12-02 · 载体补漏（无决策变更）**：D2 要求跨边界携带 `(root_tid, role)` 并 fail-loud，但 D4 的 `ProtoMetaExt{type_id, flags, len}` **装不下** `root_tid`（F-1 已点名 `TransactionContextExt` 缺 `root_tid`/`split_role`）⇒ **V-3a 当时无可判载体**。补法：新增**独立**事务身份载体 `TxnIdExt{uint64_t root_tid; uint8_t role; uint8_t flags;}`（`role ∈ {ROOT, CHILD, FRAGMENT}`），与 `ProtoMetaExt`（载荷类型/长度）**分立**；`TransactionContextExt` **不扩字段**（保 ADR-X.8 §3 标识语义原样）。D2/D4/V-3a 与 `docs/architecture/15-tlm-unit-architecture.md` §5.1/§5.2 同步。D1/D3/D5/D6/D7/D8、选项对比、Verification 判据集合（V-1~V-13）均未变更。
- 本 ADR 为 Proposed；实施变更以追加本段的方式记录。
