---
name: cpptlm-tlm-unit-payload-type-validation
priority: P1
phase: phase-1
category: core-impl
type: feature
主题: 通用基础架构 (事务/错误/复位/拓扑/metrics) v1.2 治理完成
依赖:
- ADR-X.20
- ADR-X.21
- ADR-X.18
来源: '`ADR-X.21` D2 的 payload_type 条款（端口边界 send/recv 校验 `TxnBlock` 与 `payload_type`）+
  main spec `tlm-unit-packet-plane:24` + `cpptlm-tlm-unit-core-consolidation` 移出的
  M5（`proposal.md:7` 范围收敛条：M4/M5/M6 各为独立 change）'
生成时间: 2026-12-08
状态: ✅ 已归档（2026-12-08 · 归档件 `openspec/changes/archive/2026-12-08-cpptlm-tlm-unit-payload-type-validation`）｜原状态 🟡 待批准（2026-12-08 planner 起草 · metis 1 轮 16 条建议已处置 · 设计待用户批准 · ⚠️ 与 M4 边界校验单一入口为两个独立
  change，不合并 · ✅ `type_id` 语义已裁定 = 方案 D（不引入哨兵）· ✅ 空注册表 / 未注册行为已裁定 = R（拒绝 + 明确消息，user
  2026-12-08）· 可进入 rdd-builder P0）
roadmap_ref:
  project_id: 通用基础架构 (事务/错误/复位/拓扑/metrics) v1.2 治理完成
  phase: phase-1
revision_count: 1
last_feedback_id: feedback-20261208-001
last_feedback_at: '2026-12-08T04:19:50+00:00'
feedback_status: needs-revision
---

# cpptlm-tlm-unit-payload-type-validation: 端口边界 payload_type 校验

**delta**: modified tlm-unit-packet-plane
**语义要求**: tlm-unit-packet-port | 外部 Packet 端口 SHALL 由 `TlmUnitPacketPort`（initiator / target 两个方向）承载，且 SHALL 是 `MasterPort` / `SlavePort` 的薄子类；SHALL NOT 继承 `ChStreamModuleBase`、SHALL NOT 走 `StreamAdapter`。边界 `send` / `recv` SHALL 校验 `TxnBlock` 与 `payload_type`，越界 SHALL 抛 `TlmUnitBoundaryError`；`payload_type` 校验 SHALL 判定 `TxnBlock.type_id` ∈ `payload_type_registry` 的已注册集合（⛔ 不引入「未注册哨兵值」，合法区间为 0..255 全域），未注册 SHALL 抛 `TlmUnitBoundaryError`；边界校验 SHALL 按 **事务类型 → payload 存在性 → `TxnBlock` 身份（handle != 0）→ `payload_type` 已注册** 的固定顺序执行。`TlmUnit` 端点标签 SHALL 非空且 SHALL NOT 为纯数字（与 Step 7b 数字索引语法消歧）。 | PPR-19 —— payload_type 未注册即拒绝 | 边界 `send` / `recv` 收到 `type_id` 未在 `payload_type_registry` 注册的包 | SHALL 抛 `TlmUnitBoundaryError` 且消息含「payload_type」与该 `type_id` 数值；SHALL NOT 抛「缺失 payload」或「缺失 TxnBlock」类消息

## 架构依据

- **决策源**：`ADR-X.21` D2（`docs/adr/ADR-X.21-tlm-unit-packet-plane-contract.md:58`）—— 「新增 `TlmUnitPacketPort`（initiator/target），复用 `PortManager` 注册 + `PortPair` 绑定；边界 `send`/`recv` 校验 `TxnBlock` 与 `payload_type`，越界 ⇒ `TlmUnitBoundaryError`」。⚠️ **D2 的端口族 / 薄子类 / 所有权面已落地**（PPR-02/09/10），**缺的只是 `payload_type` 条款**（⛔ 不得把 D2 整体说成「零实现」）。
- **契约源**：`openspec/specs/tlm-unit-packet-plane/spec.md:24`（`tlm-unit-packet-port` requirement）—— 「边界 `send` / `recv` SHALL 校验 `TxnBlock` 与 `payload_type`，越界 SHALL 抛 `TlmUnitBoundaryError`」⇒ **该条今天被违反**。
- **判据语义源**：`openspec/specs/tlm-unit-kernel/spec.md:124` —— `type_id` 由 `payload_type_registry` **分配** ⇒ 「校验 `payload_type`」的判据 = **`type_id` ∈ 已注册集合**（⛔ 不是「0..255 范围」，⛔ 不是「非 0」）。
- **注册表真源**：`ADR-X.20` D4（`docs/adr/ADR-X.20-tlm-unit-transaction-kernel.md:104`）+ `include/core/payload_type_registry.hh`：
  - 合法 `type_id` 区间 = `[0, 255]`（`kCapacity = 256`），第 **257** 个注册 ⇒ 抛（fail-loud）；
  - 头注释明写「**不设「未注册哨兵值」**（合法区间已含全部 0..255 ⇒ 哨兵会与之冲突）」；
  - API = `register_type(name) → uint8_t`（幂等 · 同名同 id）· `lookup(name) → optional<uint8_t>`（**只 name→id，无 id 反查**）· `size()`。
- **「未设置」的表达**：`include/core/txn_block.hh:43-47`（`ADR-X.20` V-21）—— 「`TxnBlock`（POD，**全 0** 即未携带）」⇒ **「未设置」由全 0 块（`handle == 0`）表达，`type_id` 无独立哨兵语义**。
- **顺序约束**：`ADR-X.18` V-18（`docs/adr/ADR-X.18-tlm-unit-forward-direction-contract.md:180`）—— 非事务类型包（`PKT_CREDIT_RETURN` / `PKT_STREAM_DATA`）到达边界 ⇒ SHALL 抛且消息含「非事务类型包」，**⛔ 不得**是「缺失 payload」类误导消息。
- **已登记债务**：`cpptlm-tlm-unit-core-consolidation` 的 `proposal.md:7`（范围收敛条，oracle+critic 共识）—— 「**M4（边界校验单一入口/ingress）、M5（`payload_type` 强制）、M6（小债）移出本 change，作为后续独立 change**」⇒ 本 change = **M5**，⛔ **不合并 M4**。

### 技术方案（What Changes）

1. **端口边界接入 payload_type 校验（四调用点）**：
   - 判定实现为**独立可搬家谓词**（建议 `bool payload_type_registered(uint8_t)`，落在 `payload_type_registry.hh`）+ 一个 `require_*` 包装（抛 `TlmUnitBoundaryError`）；
   - 四个调用点统一调用该包装 ⇒ ⛔ **不新增第二套判定逻辑**（M4 迁移时只换调用点）。

2. **完整校验顺序（⛔ 本 change 的首要正确性义务）**：

   | 序 | 检查 | 现状 | 失败消息 |
   |---|---|---|---|
   | 1 | `pkt == nullptr` | ✅ 已有 | 「…(nullptr)」 |
   | 2 | **事务类型**（`is_transaction_type`） | ⛔ **端口层无**（仅 codec 层有） | 「非事务类型包（type=…）」 |
   | 3 | payload 存在性 | ✅ 已有 | 「请求/响应缺失 payload」 |
   | 4 | `TxnBlock` 身份（`handle == 0`） | ✅ 已有 | 「strict 模式请求/响应缺失 TxnBlock（handle == 0）」 |
   | 5 | **`payload_type` 已注册** | ⛔ 无 | 「payload_type 未注册（type_id=N）」 |

   - ⇒ 序 2 在前 ⇒ 满足 `ADR-X.18` V-18（⛔ 非事务类型包**不得**被 payload 缺失 / payload_type 两条截胡）；
   - ⇒ 序 4 在序 5 前 ⇒ `test/test_tlm_unit_packet_plane.cc:199` 的 PPR-03（断言「缺失 TxnBlock」）**仍成立**（⛔ 若 payload_type 判定早于 handle 判定，PPR-03 必红）；
   - ⇒ 序 3 在序 2 后 ⇒ ⚠️ **credit 包**（`PKT_CREDIT_RETURN`）在测试中由 `PacketPool::acquire()` 得到、**有 payload 对象**（`test/test_tlm_unit_poc_topology.cc:347-358`）⇒ 序 2 判定先落地才能给出正确消息。

3. **`is_transaction_type` / `type_name` 下沉到 `include/core/packet.hh`**（**依赖选择已定**）：
   - 现状二者定义在 `include/core/tlm_unit_codec.hh:75-83`，只依赖 `PacketType` 枚举（`include/core/packet.hh:24`）；
   - ⛔ **方案 (a) 端口 `#include "core/tlm_unit_codec.hh"`** —— 会带入 `bundles/` + `framework/` ⇒ layering 恶化，**不采用**；
   - ✅ **方案 (b) 下沉** —— `packet.hh` 增两行 inline 函数，codec 改为委托（**codec 2 行 diff**，⛔ 放宽原 AC-8 的「codec 零 diff」，见 AC-9）；
   - ⇒ 端口头只依赖 `packet.hh`（它本就持有 `Packet*`）⇒ 无新增依赖边。

4. **`payload_type_registry` 增补成员判定**：
   - 增 `bool contains_id(uint8_t) const`（实现用 `std::array<bool, kCapacity>` 或 `bitset` ⇒ ⛔ **不维护 `id → name` 反向索引**（membership 不需要；name 诊断若需要可另行加，但**无理由先做**））；
   - ⛔ `register_type` / `lookup` / `size` / `kCapacity` / `kMaxTypeId` 的**签名与语义零变更**（`ADR-X.20` D4 的「单一定义单元」与「不设哨兵」决策不被破坏）；
   - ⚠️ **注册表进程级、无 reset**：既有 `test/test_tlm_unit_kernel.cc:657-664`（A-7）会把单例填满到 256 且不清理 ⇒ 运行期 `register_type` 不可用 ⇒ 测试类型必须**在 `main` 之前完成注册**（**静态初始化的内部链接 registrar**：对象构造在动态初始化期 ⇒ 早于 `main`、早于 A-7 填满 256；⛔ 不用 `inline const` —— 标准允许其动态初始化推迟到首次 odr-use）。

5. **生产注册纪律 + 空注册表行为（✅ 已裁定 R · user 2026-12-08）**：
   - 事实：全仓**唯一的生产注册点**是 `include/poc/poc_units.hh:33`（`register_type("poc.tlm_unit.payload")`，静态期）；`cpptlm_sim` 生产二进制**零注册**（不链 PoC）；
   - ⇒ 边界「已注册」判定的**致命前提** = **注册必须先于首次 `send`**（Meyers singleton 只保证 registry 构造安全，**不保证 id 分配顺序**；跨 TU 静态注册谁拿 0 **不确定** ⇒ 测试**不得**写死 `0` 属某类型，必须用符号常量）；
   - ⇒ **已裁定（user 2026-12-08 · 方案 R）**：未注册 ⇒ **拒绝**并抛 `TlmUnitBoundaryError`（「payload_type 未注册（type_id=N）」）；**registry 为空时同样拒绝**（⛔ 不因「没人注册过」而放行）⇒ 生产路径**必须先注册**；
   - ⇒ 配套义务：「未注册 ⇒ 边界抛」即**早失败**（由独立进程用例取证）· 注册纪律（**生产者**负责、首次 `send` 前完成）写入 `payload_type_registry.hh` 头注释 + `ADR-X.20` D4 · 生产 `TlmUnit` 路径的注册义务在 Scope 显式登记（见 AC-15）。⛔ 本 change **不**新增「装配期检查 / 全局注册函数」机制（今天不存在生产 `TlmUnit` 路径）。

6. **既有 fixture 迁移**：`test/test_tlm_unit_packet_plane.cc` 的 `PPR-09`（`:608` 用 `type_id = 7`，全仓从未注册，却断言 `send` 成功）⇒ 改为**静态注册的测试类型常量**；默认 `type_id = 0` 的边界 fixture（PPR-02 / PPR-03 多处）⇒ 显式注册对应 id。

7. **正反例用例**：合法 id 通过 / 未注册 id 拒绝 / 非事务类型包走序 2 / 事务包缺 TxnBlock 仍报「缺失 TxnBlock」（锁死顺序）/ payload_type 拒绝后池计数归零。

### 显式取舍

（已裁定 + 一项待用户拍板）

#### 已裁定 · `type_id` 语义：**方案 D（不引入哨兵）**

**依据**：`include/core/payload_type_registry.hh` 的头注释明写「合法 `type_id` 区间 = `[0, 255]` 共 **256** 个」+「**不设「未注册哨兵值」**（合法区间已含全部 0..255 ⇒ 哨兵会与之冲突）」；`ADR-X.20` V-21 另确立「`TxnBlock` 全 0 即未携带」⇒ **「未设置」由 `handle == 0` 表达，`type_id` 无独立哨兵语义**。

| 方案 | 内容 | 裁定 |
|---|---|---|
| **D** · **不引入哨兵** | `0..255` 全是普通 id；边界一律要求 `type_id` ∈ 已注册集合（**含 0**）；「未设置」由 `TxnBlock` 全 0 块（`handle == 0`）表达 | ✅ **采纳** —— 与注册表既有决策 + V-21 一致；不改分配起点 ⇒ 不撞 A-7；不改 `TxnBlock` ⇒ 不动 `ADR-X.20` D2 |
| A · 0 保留为「未设置」哨兵 | `register_type` 首个分配改 id 1；`contains_id(0)` 恒 false | ❌ **否决** —— ① A-7 容量测试（`test_tlm_unit_kernel.cc:657-664`）在 `next_id_` 从 1 起时**循环内即抛**（只有 255 个 id）⇒ 破坏既有测试；② 与注册表头「不设哨兵」+「合法区间含全部 0..255」**直接冲突**；③ 与 AC-7「语义零变更」冲突 |
| B · 0 = 首个注册类型 + 扩 `TxnBlock` 加「是否设置」标记 | 不改分配；用 `flags` 位或 `len` 表达「已设置」 | ❌ **否决** —— `TxnBlock` 是 `ADR-X.20` D2 的核心 POD（`static_assert(is_trivially_copyable)` + `validate_block` 对 `flags != 0` 直接抛 + A-21 九条非法值用例）⇒ 改它 = 改 ADR 正文级契约，远超「边界校验」的变更面 |
| C · 只判「已注册之外」（0 放行） | 边界只检查「type_id 非 0 且未注册 ⇒ 拒绝」 | ❌ **否决** —— 留下 main spec `:24` 的违反（`type_id = 0` 路径不被校验）⇒ 与 AC-2 语义冲突 |

#### ✅ 已裁定（2026-12-08 · user）· 空注册表 / 未注册时边界的确定行为 = **方案 R**

**事实**：`cpptlm_sim` 生产链今天**零注册**（唯一注册点是 `include/poc/poc_units.hh:33`）。

| 选项 | 行为 | 代价 |
|---|---|---|
| **R（推荐）· 拒绝 + 明确消息** | 未注册 ⇒ 抛 `TlmUnitBoundaryError`（「payload_type 未注册（type_id=N）」）；⇒ 生产路径**必须先注册** ⇒ 配套：注册纪律写入 `payload_type_registry.hh` 头注释（生产者负责）+「未注册 ⇒ 边界抛」即早失败 | ⇒ 「上线即全红」若生产路径未同步注册 ⇒ 需配套注册纪律（AC-14 之外的 Scope 义务） |
| **P · 放行（未注册即不校验）** | 未注册 ⇒ 放行（只在「已注册」时校验一致性） | ⇒ main spec `:24` 的「SHALL 校验 payload_type」**实质不被满足**（与本 change 的存在理由冲突）⇒ ⛔ 不推荐 |
| **W · 分级：仅在 registry 非空时校验** | registry 为空 ⇒ 放行；非空 ⇒ 严格校验 | ⇒ 行为随「是否有人注册过」漂移 ⇒ **不可预测** ⇒ ⛔ 不推荐（但它是「上线不炸」与「契约严肃」之间的折中） |

**已采纳 R**（user 2026-12-08）：未注册 ⇒ 拒绝 + 明确消息；registry 为空时同样拒绝。配套已落入 Scope #5 / What Changes #5 / AC-15：① 「未注册 ⇒ 边界抛」即**早失败**（独立进程用例取证）+ 注册纪律写入 `payload_type_registry.hh` 头注释与 `ADR-X.20` D4（⛔ 不新增装配期检查 / 全局注册函数）；② 生产 `TlmUnit` 路径的注册义务在 Scope 显式登记。**P / W 未采纳**（P 留下 main spec 违反；W 的行为随「是否有人注册过」漂移 ⇒ 不可预测）。

## 范围

**本 change 交付**：

1. `TlmUnitPacketPort` 的**四个边界调用点**接入 `payload_type` 校验：`initiator.send`（`tlm_unit_packet_port.hh:57`）· `initiator.recvResp`（`:78`）· `target.recvReq`（`:143`）· `target.send`（`:158`）⇒ 越界抛 `TlmUnitBoundaryError`。
2. **完整校验顺序**合规（见 What Changes #2）—— 这是本 change 的**首要正确性义务**。
3. `payload_type_registry` 增补**按 id 的成员判定**能力（`contains_id`；⛔ 只增不改，既有 API 签名与语义零变更）。
4. `is_transaction_type` / `type_name` **下沉**到 `include/core/packet.hh`（端口层复用 ⇒ 见 What Changes #3）。
5. **生产注册纪律**：payload 类型须在首次 `send` 前由**生产者**注册（纪律写入 `payload_type_registry.hh` 头注释 + `ADR-X.20` D4）；**未注册 ⇒ 拒绝 + 明确消息**（✅ 已裁定 R · user 2026-12-08）；**registry 为空时同样拒绝**（⛔ 不因「没人注册过」而放行）。
6. **既有 fixture 迁移**：`test/test_tlm_unit_packet_plane.cc` 的 `PPR-09`（`type_id = 7`，全仓从未注册）与默认 `type_id = 0` 的边界 fixture ⇒ 改为**静态注册的测试类型常量**。
7. 正反例用例（合法 id 通过 / 未注册 id 拒绝 / 非事务类型包走 type 分支 / 拒绝后池计数归零）。

**本 change ⛔ 不含**：

- ⛔ **M4**（边界校验**单一入口**收敛 + ingress 解码恢复 + `ADR-X.18` D2 顺序句 SU）—— 独立 change（`core-consolidation` `proposal.md:7` 裁定）。⚠️ **M4 T4.1 计划「端口**去** payload/`get_txn_block`/方向校验，仅投递+所有权」（`core-consolidation/tasks.md:55`）⇒ 本 change 的端口判定是**过渡落点**，实现须为可搬家的独立谓词**（见 Impact）。
- ⛔ M6（小债）—— 独立 change。
- ⛔ `json-assembly` 的 D3b（binder tag）—— 独立 change，与 Step 6 串行。
- ⛔ **ingress 模式**（`InboundMode::ingress` 是 codec 概念，按 M4 T4.2 才引入生产消费点）⇒ 本 change ⛔ 不引入模式参数。
- ⛔ 冻结面：`include/abi/cpptlm_emulator.h` / `include/tlm/gpu/pcie_endpoint_tlm.h` / `include/bundles/pcie_tlp_bundle.hh` / `include/tlm/gpu/pcie_display_device.hh` 零 diff。

## Why

**契约今天被违反，且违反点恰在「边界」—— 唯一对外承诺 fail-loud 的位置。**

1. **main spec 的 SHALL 无实现**：`openspec/specs/tlm-unit-packet-plane/spec.md:24` 要求「边界 `send`/`recv` SHALL 校验 `TxnBlock` 与 `payload_type`」，而 `include/core/tlm_unit_packet_port.hh` 的 `validate_outbound`（initiator `:116` / target `:197`）**只**查三件事：空包 / 缺 payload / 缺 `TxnBlock` ⇒ **无 `payload_type` 校验**；入向（`recvResp` `:82` / `recvReq` `:146`）同样只查 `TxnBlock`。
2. **F2 = 已登记的契约空洞**（`.rddf/reviews/cpptlm-tlm-unit-poc-arch-conformance.md:14`）：「`decode/encode_external_*`（`tlm_unit_codec.hh`）**不引用** `type_id`/`registry`；`payload_type_registry` 仅 `poc_...` 注册」⇒ 结论行明写「唯一架构缺口 **F2（边界校验深度 + payload_type 零实现）** 是已登记的、由 `core-consolidation` M4/M5 修复的债务」。
3. **它是 DoD-5 的必要条件之一**（⛔ **不是唯一路径**）：DoD-5（`obj-tlm-unit-assembly.md` §2）= 「X.18 的 5 条 pending（V-1/V-2/V-3/V-4/V-12）回填 + X.21 的 V-3f 回填 **∧** M5 落地 ∧ architect 转 Accepted」。⇒ 本 change 只覆盖**其中一格**；X.18 的 5 条 pending 与 X.21 的 V-3f **不在本 change**（前者是 architect 侧回填，后者需补混合形态用例）。⚠️ `ADR-X.22` 的 Accepted 由 **json-assembly 归档**决定（X.22 D2 = `on_assembled()` 装配后钩子，**与 `payload_type` 无关**）⇒ 本 change 不解锁 X.22。
4. **不做则下游按错误前提规划**：main spec 是下游唯一契约面；spec 写着「已校验」而实现零校验 ⇒ 任何读 spec 的实施方都会假设边界已 fail-loud。

**为什么现在做**：`cpptlm-tlm-unit-directional-cycle-detection`（2026-12-08 归档）已把方向子图机制落地 ⇒ 环检测面不再阻塞边界校验面；且 `json-assembly`（下一步）依赖 `TlmUnitPacketPort` 的契约面 ⇒ **边界语义先定死**，避免 json-assembly 在「校验职责未收敛」的契约上继续叠加。

## Acceptance

- [ ] **AC-1（⭐ 决定性 · 正例）**：已注册 `type_id` 的出向请求 ⇒ `send` **不抛** `TlmUnitBoundaryError`，且包正常发出。
- [ ] **AC-2（⭐ 决定性 · 反例 · 出向）**：出向请求携带**未注册**的 `type_id` ⇒ 抛 `TlmUnitBoundaryError`，消息含该 `type_id` 数值 + 「payload_type」字样，⛔ **不含**「缺失 payload」/「缺失 TxnBlock」。
- [ ] **AC-3（⭐ 决定性 · 四调用点覆盖矩阵）**：**逐点**验证 payload_type 拒绝生效于 `initiator.send` / `initiator.recvResp` / `target.recvReq` / `target.send` 四处 ⇒ 变异矩阵「删任一点的判定 ⇒ 对应用例必红」。
- [ ] **AC-4（⭐ 顺序合规 · 序 2 先于序 3/4/5）**：构造「`PKT_CREDIT_RETURN` + **有 payload 对象** + **无 `TxnBlockExt`**」⇒ 抛且消息含「非事务类型包」，⛔ **不含**「payload_type」/「缺失 payload」字样（变异：把 payload_type 判定移到 type 判定**之前** ⇒ 必红）。
- [ ] **AC-5（⭐ 顺序合规 · 序 4 先于序 5）**：构造「事务包（有 payload + **缺 `TxnBlock`**）」⇒ 抛且消息含「缺失 TxnBlock」，⛔ **不含**「payload_type」字样 ⇒ 锁死 PPR-03 语义（变异：把 payload_type 判定移到 handle 判定之前 ⇒ 必红）。
- [ ] **AC-6（registry 成员判定 · 变异有判别力）**：`contains_id` 对已注册 id 返回 true、对未注册 id 返回 false、**对 id 0 亦按「已注册与否」如实返回**（⛔ 无特判）⇒ 变异「`contains_id` 恒返回 true」/「反向索引不同步（注册后立刻查不到）」/「忽略 id 0」三者各自必红。
- [ ] **AC-7（registry 向后兼容）**：`register_type` / `lookup` / `size` / `kCapacity` / `kMaxTypeId` 的**签名与语义零变更**；既有 `include/poc/poc_units.hh:33` 的注册行为不变（幂等 + 同名同 id）；**A-7 容量测试仍绿**（`test/test_tlm_unit_kernel.cc:657-664` 填满 256 ⇒ 第 257 个抛）⇒ ⛔ 本 change 不改分配起点（`next_id_` 恒从 0 起）。
- [ ] **AC-8（既有边界行为零回归）**：`[tlm_unit]` / `[tlm_unit][packet-plane]` / `[tlm_unit][poc]` / `[simmodule]` **全部 0 failures**；归档 verify 报告记录 `cpptlm_tests <tags> -r compact` 摘要（⛔ **不固化断言数** —— 计数随用例增删合法变化，项目纪律亦禁止固化精确值）。
- [ ] **AC-9（冻结面 + codec 最小 diff）**：`git diff --name-only <base> -- include/abi/cpptlm_emulator.h include/tlm/gpu/pcie_endpoint_tlm.h include/bundles/pcie_tlp_bundle.hh include/tlm/gpu/pcie_display_device.hh` 为空（`<base>` = 本 change 起点 commit，`base_branch=main`）；`include/core/tlm_unit_codec.hh` 的 diff **仅限** `is_transaction_type` / `type_name` 的委托（≤ 2 行）。
- [ ] **AC-10（零注册纪律）**：`cpptlm_sim --list-types` 与基线（`git show <base>:...` 记录的快照）逐行一致 ⇒ ⛔ 本 change 不新增 `REGISTER_MODULE` / `REGISTER_CHSTREAM` 类型。
- [ ] **AC-11（测试 fixture 迁移）**：`test/test_tlm_unit_packet_plane.cc` 的 `PPR-09`（`:608` 的 `type_id = 7`）改为**静态注册的测试类型常量**（**静态初始化的内部链接 registrar**：对象构造在动态初始化期 ⇒ 早于 `main`、早于 A-7 填满 256；⛔ 不用 `inline const` —— 标准允许其动态初始化推迟到首次 odr-use）；断言 `TxnBlock` 逐字段相等的语义仍成立；默认 `type_id = 0` 的边界 fixture 全部改为显式注册 id（⛔ 不得依赖「0 恰好被某静态类型占用」—— 跨 TU 静态注册顺序**未定义**）。
- [ ] **AC-12（拒绝路径不泄漏）**：payload_type 拒绝后 `PacketPool::current_usage()` 回到基线（仿 PPR-03 的池计数守护）⇒ ⛔ 新判定必须写在 `send` 的既有 try 内（`tlm_unit_packet_port.hh:56-61`），否则原包泄漏。
- [ ] **AC-13（契约载体 · delta spec）**：delta spec 含 `tlm-unit-packet-plane` 的 `## MODIFIED`（`tlm-unit-packet-port` 的 payload_type 条款改为可执行判据 + 固定校验顺序）**并按场景名保留既有 PPR-02 / PPR-03**（场景守恒）+ 新增 **PPR-19**（payload_type 未注册即拒绝）一个场景（校验顺序写在 requirement 正文 + AC-4/AC-5 覆盖；⛔ 语义要求**只声明 1 条** —— 多条会让生成器产出重复的 requirement 块 ⇒ 既有场景重复）；⛔ 不新开顶层 capability；`openspec validate --strict` = `is valid`。
- [ ] **AC-15（⭐ registry 为空时的确定行为 · 方案 R）**：registry 为空（零注册）⇒ 边界**拒绝**（抛 `TlmUnitBoundaryError`），⛔ **不因「没人注册过」而放行**；⇒ 「未注册 ⇒ 边界抛」即**早失败**（由独立进程用例取证），注册纪律（生产者负责、首次 `send` 前完成）写入 `payload_type_registry.hh` 头注释 + `ADR-X.20` D4（⛔ 不新增装配期检查 / 全局注册函数；今天不存在生产 `TlmUnit` 路径）（变异：把「registry 为空 ⇒ 放行」写进实现 ⇒ AC-15 必红）。
- [ ] **AC-14（并发语义）**：边界在运行期**只读** registry；`contains_id` 与既有 `register_type` 的并发关系有明确声明（⚠️ `ADR-X.20` D3 记录「单线程假设不成立（F-22）」，`payload_type_registry` **无锁**）⇒ 判据 = 「静态注册完成后只读」或「按 D3 范式加锁」二选一并有对应断言。

## Capabilities

- **变更 capability**：`tlm-unit-packet-plane` —— `## MODIFIED`（`tlm-unit-packet-port` 的 payload_type 条款 + 固定校验顺序）+ 新增场景 PPR-19 / PPR-20（既有 PPR-02 / PPR-03 按场景名保留）。⛔ **不新开顶层 capability**（判定与既有 requirement 同域，拆新 capability 会产生两个真源）。
- **无 capability 变更**：`tlm-unit-transaction-kernel`（`ADR-X.20` D4 的注册表单一定义单元**不变**，只增补成员判定能力）。

## Impact

- **文件面（预估）**：`include/core/tlm_unit_packet_port.hh`（四调用点 + 顺序）· `include/core/payload_type_registry.hh` + `src/core/payload_type_registry.cc`（`contains_id`）· `include/core/packet.hh`（下沉 2 个 inline）· `include/core/tlm_unit_codec.hh`（≤ 2 行委托）· `test/test_tlm_unit_packet_plane.cc`（fixture 迁移 + 正反例）· `test/test_tlm_unit_kernel.cc`（registry 成员判定用例）。
- **冻结面**：零 diff（per AC-9）。
- **⚠️ 与 M4 的关系（过渡落点）**：M4 T4.1 计划**移除**端口级 payload / `get_txn_block` / 方向校验（`core-consolidation/tasks.md:55`）⇒ 本 change 的端口判定是**过渡落点** ⇒ 实现**必须**是可搬家的独立谓词，M4 迁移时**只换调用点**，⛔ 不新增第二套判定逻辑。⚠️ 「M5 先、M4 后」目前只是 roadmap 表的顺序（`obj-tlm-unit-assembly.md` §4）+ 本 improvement 的声明，**无机械保证**（M4 未立项）⇒ 降低风险的工程手段 = 谓词独立 + M4 立项时复核落点。
- **对既有 change 的影响**：
  - ✅ `cpptlm-tlm-unit-directional-cycle-detection`（已归档）—— 零影响。
  - ⚠️ `cpptlm-tlm-unit-json-assembly`（下一步，须待 C2 归档后）—— 依赖 `TlmUnitPacketPort` 的契约面 ⇒ 本 change 落地后其 D2 面（`on_assembled()`）的边界校验口径**须按本 change 对齐**；文件面不交（`include/core/tlm_unit.hh` + `module_factory.cc` Step 9 vs 端口 + registry）⇒ **顺序 = 本 change 先**（契约面先定死）。
  - ⚠️ `cpptlm-step6-portpair-double-bind-guard`（B-9）—— 文件面不交，可并行，但**建议本 change 先**（边界契约先冻结）。
- **风险**：
  1. **⚠️ 误拒（最高）** —— 「合法 = 已注册」⇒ **今天「合法但未注册」是常态而非例外**（生产零注册；`PPR-09` 的 `type_id = 7` 从未注册却断言成功）⇒ 上线即全红的风险实在 ⇒ AC-11 的 fixture 迁移 + AC-8 的零回归 + 「待用户拍板」的空注册表行为是三道防线。
  2. **顺序回归** —— 校验顺序写错 ⇒ 违反 `ADR-X.18` V-18 或破坏 PPR-03 ⇒ AC-4 / AC-5 的变异测试是防线。
  3. **哨兵/容量语义** —— ⛔ 本 change **不引入哨兵**（方案 D）⇒ 不撞 A-7 容量测试、不违反注册表「不设哨兵」决策 ⇒ 该风险由方案选择消除。
  4. **跨 DSO** —— `ADR-X.20` D4 记录静态库被多 DSO 各链一份 ⇒ registry 每 DSO 一份 ⇒ 两端 registry 不同 ⇒ **成员判定会误拒** ⇒ 本 change 的成员判定**假设两端共享同一 registry 实例**（跨 DSO 不支持）；载体 = `payload_type_registry.hh` 头注释 + `ADR-X.20` D4（delta spec 是冻结契约载体，不追加注记）。
- **交接说明（⛔ 不属本 change 的 AC）**：本 change 只产出 AC-1~AC-14 的取证材料；**`ADR-X.21` 的 D2 判据回填与 V-3f 回填由 architect 执行**（DoD-5 owner = architect），本 change 不代写 ADR。
- **回滚**：单 commit 可 revert（新增代码集中在端口 + registry + packet.hh；⛔ 不改既有公开签名 ⇒ revert 后回到「无 payload_type 校验」= 今天的状态）。

## metis 结论

> **metis 1 轮（2026-12-08 · planner 起草后）—— 16 条建议，逐条处置如下。**
>
> **P0（7 条）全部已处置**：
> 1. **方案 A → 改用方案 D**（推荐 A 已撤销；A/B/C 保留为被否方案并写明否决依据：A 撞 A-7 容量测试 + 违反注册表「不设哨兵」决策 + 与 AC-7 冲突；B 改 `TxnBlock` = 改 ADR-X.20 D2 核心 POD；C 留下 main spec 违反）⇒ 见「显式取舍」。
> 2. **Why #3 两处事实错误已删** —— 「M5 = DoD-5 唯一实现路径」改为「**必要条件之一**」（DoD-5 另含 X.18 的 5 条 pending + X.21 的 V-3f，均不在本 change）；删除「`ADR-X.22` 的 D2 面依赖同一能力」（X.22 D2 = `on_assembled()`；X.22 Accepted 由 json-assembly 归档决定）⇒ 现文已明确「本 change 不解锁 X.22」。
> 3. **M4 会删除端口判定已写明** —— Impact 现写「M4 T4.1 计划**移除**端口级校验 ⇒ 本 change 是**过渡落点** ⇒ 实现须为**可搬家的独立谓词**，M4 迁移时只换调用点，⛔ 不新增第二套判定逻辑」；并登记「M5 先」无机械保证的风险。
> 4. **注册纪律 + 空注册表行为已补** —— Scope 加「生产注册纪律」（含「注册先于首次 send」+ 静态初始化顺序不保证 id 分配顺序）；What Changes #5 + 「显式取舍」新增**待用户拍板项**（R / P / W 三选，推荐 R）。
> 5. **AC-1/AC-8 与 PPR-09 的互斥已解** —— 新增 **AC-11（fixture 迁移）**（PPR-09 的 `type_id = 7` → 静态注册的测试类型常量；默认 `type_id = 0` 的 fixture 显式注册）；AC-8 改为「全绿 + verify 报告记 compact 摘要」，⛔ 不固化断言数。
> 6. **AC-12（ADR 回填）已移出 Acceptance** ⇒ 改为 Impact 的「交接说明」（architect 执行）。
> 7. **AC-4 / AC-5 的变异已重写** —— AC-4 = 序 2 先于序 3/4/5（fixture = credit 包「有 payload 对象 + 无 `TxnBlockExt`」）；AC-5 = 序 4 先于序 5（fixture = 事务包「有 payload + 缺 `TxnBlock`」⇒ 仍报「缺失 TxnBlock」）；registry 变异改为「恒真 / 反向索引不同步 / 忽略 id 0」。
>
> **P1（9 条）全部已处置**：
> 8. **「non-strict 两模式」已删** —— Scope 明写「⛔ 不引入模式参数；ingress 模式属 M4 T4.2」。
> 9. **依赖选择已写死** —— 选 (b) 下沉 `is_transaction_type` / `type_name` 到 `packet.hh`（理由：codec 依赖带入 `bundles/` + `framework/`）；AC-9 相应放宽为「codec diff ≤ 2 行委托」。
> 10. **反向索引改最小实现** —— `contains_id` 用 `std::array<bool, kCapacity>` / bitset，⛔ 不维护 `id → name`。
> 11. **AC-8/9/10 已改为可执行** —— AC-8 = 0 failures + verify 摘要（不固化计数）；AC-9 = `<base>` 换「本 change 起点 commit，`base_branch=main`」；AC-10 = 基线取 `git show <base>:...` 快照。
> 12. **并发 AC 已补（AC-14）** —— 「静态注册后只读」或「按 D3 范式加锁」二选一 + 断言。
> 13. **跨 DSO 声明已补** —— Impact 风险 4 + `payload_type_registry.hh` 头注释（成员判定假设两端共享同一 registry；跨 DSO 不支持）。
> 14. **Capabilities 已收敛** —— 不新开顶层 capability；`tlm-unit-packet-plane` 下 `## MODIFIED` + `## ADDED`（AC-13 同时覆盖）。
> 15. **拒绝路径池计数 AC 已补（AC-12）** —— payload_type 拒绝后 `PacketPool::current_usage()` 归零；新判定须写在既有 try 内。
> 16. **AC-4 的 fixture 已具体化** —— 两条构造（`PKT_CREDIT_RETURN` + 有 payload 对象 + 无 `TxnBlockExt`；`PKT_STREAM_DATA` 同上）+ 一条「事务包缺 TxnBlock 仍报缺失 TxnBlock」锁死完整顺序。

## Feedback

### feedback-20261208-001

- **source**: rdd-builder
- **kind**: needs-revision
- **created_at**: 2026-12-08T04:19:50+00:00
- **resolution**: open

#### Body

【kind】needs-revision（AC 正文与已审定的实施手段分叉；判定实质不变，仅需回写机制描述）

【阻塞点】3 处（proposal.md 与 .rddf/improvements/<name>.md 同文）
1. AC-11：`...改为静态注册的测试类型常量（namespace-scope inline const，在 main 前注册 ⇒ 避开 A-7 填满）...`
   → proposal.md:153 / improvement.md:149
2. AC-15 第二半句：`⇒ 本 change 提供 canonical 注册路径或装配期「未注册 ⇒ 早失败」检查`
   → proposal.md:156 / improvement.md:152
3. 风险 4：`本 change 的成员判定假设两端共享同一 registry 实例（跨 DSO 不支持），须在 delta spec 注记`
   → proposal.md:137 / improvement.md:170 附近

【需要什么决策】planner 回写上述 3 处机制描述（不改判定实质）：
1. AC-11 改口径为：`改为**静态初始化的内部链接 registrar**（对象构造早于 main ⇒ 早于 A-7 填满 256；⛔ 不用 inline const —— 标准允许其动态初始化推迟到首次 odr-use）`。判定不变：fixture 用已注册 id、断言逐字段相等、默认 0 不再被依赖。
2. AC-15 第二半句改口径为：`⇒「未注册 ⇒ 边界抛」即早失败（由独立进程用例取证）；注册纪律（生产者负责、首次 send 前完成）写入 payload_type_registry.hh 头注释 + ADR-X.20 D4`。⛔ 不新增「装配期检查 / 全局注册函数」机制（今天不存在生产 TlmUnit 路径：TlmUnit 未进 modules_cluster.hh、configs/examples 零 TlmUnit 配置）。
3. 风险 4 改载体为：`payload_type_registry.hh` 头注释 + `ADR-X.20` D4（delta spec 为冻结契约载体，不追加注记）。

依据：critic 第 2 轮（profile=plan）APPROVE_WITH_CONDITIONS，无 BLOCKER；design §2.4 / §2.7 / §5 与 plan Task 3 / Task 5 已按上述口径定稿并通过复审（commits 2db364b5 / 9ec0c281）。

【已完成 / 未完成】
- 已完成：P0 立项（proposal + delta spec，openspec validate --strict = valid）· P1 plan/design/tasks（7 Task，metis 1 轮 + critic 2 轮处置）· critic BLOCKER（入向同口径 5 序）已闭合。
- 未完成：P1.5（deps + 执行模式）· P2 实施 · P2.5 · P3 归档验收。

【建议的下一步指令草案】
`回写 cpptlm-tlm-unit-payload-type-validation 的 AC-11 / AC-15 第二半句 / 风险 4 三处机制描述（按 feedback 中给出的话术），保持判定实质不变；同时确认 proposal.md 与 .rddf/improvements/<name>.md 两处同文一致。完成后交回 builder 进 P1.5。`

