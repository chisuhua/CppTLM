# design · M5 端口边界 payload_type 校验

> **change**: `cpptlm-tlm-unit-payload-type-validation`
> **上游**: `.rddf/improvements/cpptlm-tlm-unit-payload-type-validation.md`（5 段 + 15 AC · metis 1 轮 16 条建议已处置）
> **plan**: `.rddf/plans/cpptlm-tlm-unit-payload-type-validation.md`（8 Task × TDD 5 步）
> **本文不含新决策** —— 决策真源在 `ADR-X.21` D2 / `ADR-X.20` D4 / `ADR-X.18` V-18；本文只写**怎么实施**。

## 1. 问题定位

`openspec/specs/tlm-unit-packet-plane/spec.md:24` 要求「边界 `send`/`recv` SHALL 校验 `TxnBlock` 与 `payload_type`」，而 `include/core/tlm_unit_packet_port.hh` 的两处 `validate_outbound`（initiator `:116` / target `:197`）只查三件事：空包 / 缺 payload / 缺 `TxnBlock`；两处入向（`recvResp` `:82` / `recvReq` `:146`）只查 `TxnBlock` ⇒ **`payload_type` 零校验**（F2，`.rddf/reviews/cpptlm-tlm-unit-poc-arch-conformance.md:14`）。

判定语义由 `openspec/specs/tlm-unit-kernel/spec.md:124` 给出：`type_id` 由 `payload_type_registry` **分配** ⇒ 「校验 `payload_type`」= **`type_id` ∈ 已注册集合**（⛔ 不是「0..255 范围」，⛔ 不是「非 0」）。

## 2. 技术方案

### 2.1 边界校验的四个调用点

| 调用点 | 位置 | 现状校验 | 目标 |
|---|---|---|---|
| `initiator.send` | `tlm_unit_packet_port.hh:57` → `validate_outbound(pkt)` | 空包 / payload / handle | + type + payload_type |
| `initiator.recvResp` | `:78`（`:82` 查 handle，**仅当 `pkt->isResponse()`**） | handle（条件式） | + type + payload_type（**同 `isResponse()` 门**） |
| `target.recvReq` | `:143`（`:146` 查 handle，**仅当 `pkt->isRequest()`**） | handle（条件式） | + type + payload_type（**同 `isRequest()` 门**） |
| `target.send` | `:158` → `validate_outbound(pkt, is_response=true)` | 空包 / payload / handle | + type + payload_type |

⚠️ **入向的方向门不可省**：`:82`/`:146` 的 handle 判定是**条件式**（只看匹配方向的包）⇒ 新增的 payload_type 判定若**无条件**施加，会把「方向不匹配的包」按错误类别拒绝，改变诊断语义 ⇒ 两个入向调用点的 payload_type 判定**必须包在同方向的 `isRequest()` / `isResponse()` 条件内**。

### 2.2 校验顺序（权威，不可调换）

| 序 | 检查 | 失败消息 | 依据 |
|---|---|---|---|
| 1 | `pkt == nullptr` | 「…(nullptr)」 | 现状 |
| 2 | **事务类型**（`is_transaction_type`） | 「非事务类型包（type=…）」 | `ADR-X.18` V-18 |
| 3 | payload 存在性 | 「请求/响应缺失 payload」 | 现状 |
| 4 | `TxnBlock` 身份（`handle == 0`） | 「strict 模式请求/响应缺失 TxnBlock（handle == 0）」 | 现状 + PPR-03 |
| 5 | **`payload_type` 已注册** | 「payload_type 未注册（type_id=N）」 | 本 change |

- ⇒ 序 2 在前：非事务类型包（`PKT_CREDIT_RETURN` / `PKT_STREAM_DATA`）**不得**被序 3/5 的消息截胡（V-18 要求消息含「非事务类型包」且**不是**「缺失 payload」类误导）。
- ⇒ 序 4 在序 5 前：PPR-03（`test/test_tlm_unit_packet_plane.cc:199` 断言「缺失 TxnBlock」）必须仍绿 ⇒ payload_type 判定**不得**早于 handle 判定。
- ⇒ 序 3 在序 2 后不影响结果，但**序 2 必须最先**（否则 credit 包会先撞 payload 缺失 —— 注：测试里的 credit 包由 `PacketPool::acquire()` 得到、**有 payload 对象**，`test/test_tlm_unit_poc_topology.cc:347-358`，故序 3 实际不会先触发；仍按序 2 优先实现以免真实场景踩坑）。

### 2.3 `type_id` 语义 = 方案 D（不引入哨兵）

`include/core/payload_type_registry.hh` 头注释已定：「合法 `type_id` 区间 = `[0, 255]`」+「**不设「未注册哨兵值」**（合法区间已含全部 0..255 ⇒ 哨兵会与之冲突）」；`ADR-X.20` V-21 另定「`TxnBlock` 全 0 即未携带」⇒ **「未设置」由 `handle == 0` 表达，`type_id` 无独立哨兵**。

⇒ 边界一律要求「id ∈ 已注册集合」（含 0）；`register_type` 的分配起点**不变**（`next_id_ = 0`）。
⇒ 被否方案：A（0 = 未设置哨兵）会撞 A-7 容量测试（`test/test_tlm_unit_kernel.cc:657-664` 填满 256 ⇒ `next_id_` 从 1 起时循环内即抛）+ 违反上述注册表决策；B（扩 `TxnBlock`）改 `ADR-X.20` D2 核心 POD（`static_assert(is_trivially_copyable)` + `validate_block` 对 `flags != 0` 抛 + A-21 九条非法值用例）；C（只判「已注册之外」）留下 main spec 违反。

### 2.4 `payload_type_registry` 的增补（只增不改）

```cpp
bool contains_id(uint8_t id) const { return id < kCapacity && registered_[id]; }
std::array<bool, kCapacity> registered_{};     // ⛔ 不维护 id → name（membership 不需要）
```

- `register_type` 内同步置位；⛔ `register_type` / `lookup` / `size` / `kCapacity` / `kMaxTypeId` 的签名与语义零变更。
- ⚠️ **进程级 + 无 reset**：既有 A-7 用例把单例填满 256 且不清理 ⇒ **运行期 `register_type` 不可用** ⇒ 测试类型必须**静态期注册**（namespace-scope `inline const`）。
- ⚠️ **跨 TU 静态注册顺序未定义** ⇒ 谁拿 id 0 不确定 ⇒ 测试**不得**写死「0 属某类型」，必须用符号常量。

### 2.5 依赖选择：`is_transaction_type` / `type_name` 下沉

`include/core/tlm_unit_codec.hh:75-83` 的两个函数只依赖 `PacketType` 枚举（`include/core/packet.hh:24`）。

| 方案 | 代价 | 裁定 |
|---|---|---|
| (a) 端口 `#include "core/tlm_unit_codec.hh"` | 带入 `bundles/` + `framework/` ⇒ layering 恶化 | ❌ |
| (b) 下沉到 `packet.hh`，codec 改为委托 | codec **≤2 行 diff**（放宽原 AC-8 的「codec 零 diff」） | ✅ **采纳** |

⇒ 端口头零新增依赖边（它本就持有 `Packet*`）。

### 2.6 判定实现 = 可搬家谓词（为 M4 预留）

`cpptlm-tlm-unit-core-consolidation` 的 `tasks.md:55`（T4.1）计划「端口**去** payload/`get_txn_block`/方向校验，仅投递+所有权」⇒ M4 会**移除**端口级校验 ⇒ 本 change 的判定必须是**独立谓词**：

```cpp
static bool payload_type_registered(std::uint8_t id);      // 纯判定
static void require_payload_type(const TxnBlock& tb);      // 抛错包装（携带 unit_name_）
```

⇒ M4 迁移时**只换调用点**，⛔ 不新增第二套判定逻辑。⚠️ 「M5 先、M4 后」目前只是 roadmap 顺序（`obj-tlm-unit-assembly.md` §4）+ M4 未立项 ⇒ **无机械保证** ⇒ 谓词独立是降低风险的工程手段。

### 2.7 未注册 ⇒ 拒绝（方案 R，user 2026-12-08）

- 未注册 ⇒ 抛 `TlmUnitBoundaryError`「payload_type 未注册（type_id=N）」；
- **registry 为空时同样拒绝**（⛔ 不因「没人注册过」而放行）；
- 配套：业务模块在**构造期**显式 `register_type`（canonical 注册路径）⇒ 生产路径的注册义务在 improvement 的 Scope 里显式登记。
- 事实：`cpptlm_sim` 生产链今天**零注册**（唯一注册点 `include/poc/poc_units.hh:33`）⇒ 生产路径同步注册是本 change 的**落地前置**，登记在 DoD-5 的风险项。

## 3. 契约载体

delta spec（`openspec/changes/<name>/specs/tlm-unit-packet-plane/spec.md`）：

- `## MODIFIED Requirements` → `### Requirement: tlm-unit-packet-port`
  - **正文改写**：payload_type 条款 → 「SHALL 判定 `TxnBlock.type_id` ∈ `payload_type_registry` 的已注册集合（⛔ 不引入「未注册哨兵值」，合法区间为 0..255 全域），未注册 SHALL 抛 `TlmUnitBoundaryError`」+ **固定校验顺序**（事务类型 → payload 存在性 → `TxnBlock` 身份 → `payload_type`）；
  - **既有场景按名保留**：PPR-02（端口族与边界校验）/ PPR-03（纯数字标签即硬错误）（场景守恒，`assert_scenarios_conserved` 把关）；
  - **新增场景**：**PPR-19 —— payload_type 未注册即拒绝**。
- ⚠️ **语义要求只声明 1 条** —— 多条会让生成器产出**多个 requirement 块** ⇒ 既有场景重复 ⇒ 归档时 openspec abort（实测）。
- 顺序约束的可执行判据由 **AC-4 / AC-5** 承担（requirement 正文亦已写明顺序）。

## 4. 文件面

| 路径 | 动作 | 备注 |
|---|---|---|
| `include/core/payload_type_registry.hh` | Modify | +`contains_id` +`registered_` |
| `src/core/payload_type_registry.cc` | Modify | `register_type` 同步置位 |
| `include/core/packet.hh` | Modify | +2 inline（type 判定 + 名字） |
| `include/core/tlm_unit_codec.hh` | Modify | 委托，⛔ ≤2 行 diff |
| `include/core/tlm_unit_packet_port.hh` | Modify | 4 调用点 + 顺序 + 2 个静态谓词 |
| `test/test_tlm_unit_kernel.cc` | Modify | registry 用例 |
| `test/test_tlm_unit_packet_plane.cc` | Modify | fixture 迁移 + 正反例 |

**冻结面（⛔ 零 diff）**：`include/abi/cpptlm_emulator.h` · `include/tlm/gpu/pcie_endpoint_tlm.h` · `include/bundles/pcie_tlp_bundle.hh` · `include/tlm/gpu/pcie_display_device.hh`（per `ADR-DGPU-08` §2.4）。
**零注册纪律**：⛔ 不新增 `REGISTER_MODULE` / `REGISTER_CHSTREAM` 类型 ⇒ `--list-types` 与基线逐行一致。

## 5. 风险与回滚

| 风险 | 等级 | 对策 |
|---|---|---|
| **误拒**（生产零注册 ⇒ 上线即全红） | 高 | AC-15（registry 为空也拒绝 = **裁定**）+ canonical 注册路径 + AC-8 零回归 |
| **顺序回归**（违 V-18 或破 PPR-03） | 中 | AC-4 / AC-5 变异测试 + PPR-03 守护 |
| **A-7 容量**（改分配起点） | 低 | ⛔ 方案 D 不改起点 ⇒ AC-7 守护 |
| **跨 DSO**（registry 每 DSO 一份 ⇒ 成员判定误拒） | 中 | delta spec 注记「成员判定假设两端共享同一 registry 实例；跨 DSO 不支持」（`ADR-X.20` D4） |
| **M4 先落地**（T4.1 移除端口校验） | 中 | 谓词独立可搬家；M4 立项时复核落点（objective §5 row 6b） |

**回滚**：单 commit 可 revert（新增代码集中在 registry + packet.hh + 端口三处；⛔ 不改既有公开签名 ⇒ revert 后回到「无 payload_type 校验」= 今天的状态）。

## 6. 未决 / 交接

| 项 | owner | 说明 |
|---|---|---|
| `ADR-X.21` 的 D2 判据回填 + V-3f 回填 | **architect** | 本 change 只产出 AC-1~AC-15 的取证材料（DoD-5 owner = architect） |
| 生产 `TlmUnit` 路径的注册义务落地 | builder / 业务模块 | canonical 注册路径在 §2.7；`cpptlm_sim` 零注册是落地前置 |
| M4 的入口收敛 | 后续 change | 本 change 只提供可搬家谓词 |
