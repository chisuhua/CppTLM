# design · M5 端口边界 payload_type 校验

> **change**: `cpptlm-tlm-unit-payload-type-validation`
> **上游**: `.rddf/improvements/cpptlm-tlm-unit-payload-type-validation.md`（5 段 + 15 AC · metis 1 轮 16 条建议已处置）
> **plan**: `.rddf/plans/cpptlm-tlm-unit-payload-type-validation.md`（7 Task：Task 0~5 为 TDD 5 步，Task 6 为检查清单）
> **本文不含新决策** —— 决策真源在 `ADR-X.21` D2 / `ADR-X.20` D4 / `ADR-X.18` V-18；本文只写**怎么实施**。

## 1. 问题定位

`openspec/specs/tlm-unit-packet-plane/spec.md:24` 要求「边界 `send`/`recv` SHALL 校验 `TxnBlock` 与 `payload_type`」，而 `include/core/tlm_unit_packet_port.hh` 的两处 `validate_outbound`（initiator `:116` / target `:197`）只查三件事：空包 / 缺 payload / 缺 `TxnBlock`；两处入向（`recvResp` `:82` / `recvReq` `:146`）只查 `TxnBlock` ⇒ **`payload_type` 零校验**（F2，`.rddf/reviews/cpptlm-tlm-unit-poc-arch-conformance.md:14`）。

判定语义由 `openspec/specs/tlm-unit-kernel/spec.md:124` 给出：`type_id` 由 `payload_type_registry` **分配** ⇒ 「校验 `payload_type`」= **`type_id` ∈ 已注册集合**（⛔ 不是「0..255 范围」，⛔ 不是「非 0」）。

## 2. 技术方案

### 2.1 边界校验的四个调用点

| 调用点 | 位置 | 现状校验 | 目标 |
|---|---|---|---|
| `initiator.send` | `tlm_unit_packet_port.hh:57` → `validate_outbound(pkt)` | 空包 / payload / handle | + type + payload_type |
| `initiator.recvResp` | `:78`（`:80` 查 payload，`:82` 的 handle **仅当 `pkt->isResponse()`**） | payload + 条件式 handle | **统一 5 步 helper（无条件）** |
| `target.recvReq` | `:143`（`:145` 查 payload，`:146` 的 handle **仅当 `pkt->isRequest()`**） | payload + 条件式 handle | **统一 5 步 helper（无条件）** |
| `target.send` | `:158` → `validate_outbound(pkt, is_response=true)` | 空包 / payload / handle | + type + payload_type |

⚠️ **入向与出向同口径（无条件 5 步）** —— 这是本设计的硬约束，理由三条：

1. **契约要求**：delta spec 的 requirement 首句即「边界 `send` / `recv` SHALL 校验 `TxnBlock` 与 `payload_type`」，其后的**固定顺序**（§2.2）**对 send / recv 同效** ⇒ 入向若跳过序 2（事务类型），§2.1 与 §2.2 自相矛盾，且归档后的主 spec 会与代码不一致。
2. **既有用例在「无条件」下全部仍绿**（逐条已核）：
   - `test/test_tlm_unit_poc_topology.cc:692-697`（P-1.10）投 `PKT_RESP` + `handle = next_issued()+1000`（≠ 0）+ `poc::poc_payload_type_id()`（已注册）⇒ 5 步全过 ⇒ **仍入队**（「未知 handle」仍由 drain 点 `tick()` 抛，M1 判据迁移不变）。⚠️ 该用例的注释措辞「端口只校验 payload / 请求身份」在 M5 后应收敛为「payload / 身份 / payload_type」；⛔ 本 change 不改该文件（该注释不影响断言，且 fixture 合法 ⇒ 用例不红）。
   - `:675`（P-4.1）投 `PKT_REQ` 无 `TxnBlock` ⇒ 序 4 抛「缺失 TxnBlock」（与今天同）。
   - `test/test_tlm_unit_packet_plane.cc:241`（PPR-02 入向响应）投 `PKT_RESP` 无 `TxnBlock` ⇒ 序 4 抛（与今天同）。
   - 全仓**无**任何用例「投非事务包到 `recvReq`/`recvResp` 并期望入队」（已 grep：`PKT_CREDIT_RETURN` 仅出现在 `include/framework/bidirectional_port_adapter.hh:323` 的 **ChStream 平面**与 codec 直调用例，不经 `TlmUnitPacketPort`）。
3. **单一实现点**：四个调用点（含入向）都走同一个 `detail::validate_outbound_packet` ⇒ 顺序不变量只有 1 处实现，不存在「出向严 / 入向松」两套判据。

⇒ **可判定化**：① `PKT_CREDIT_RETURN`（有 payload、无 `TxnBlock`）投 `recvReq` 与投 `send` **都**抛「非事务类型包」；② 方向不匹配但身份与类型合法的包（P-1.10 形态）**仍入队**。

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
- ⇒ **唯一实现点**：`tlm_unit_packet_port.hh` 的两份 `validate_outbound`（`:116` initiator / `:197` target）是逐字重复 ⇒ 合并为**一个**文件内 `namespace detail { inline void validate_outbound_packet(const Packet*, const char* what, bool is_response, const std::string& unit) }`（`what` 用于保住 `send(nullptr)` / `recvReq(nullptr)` 的既有措辞）；**四个调用点（`send` / `recvResp` / `recvReq` / target `send`）全部只调它** ⇒ 顺序不变量只有 1 个可能漂移的实现点。
- ⇒ 入向同理：`recvResp` / `recvReq` 现内联的 payload + 条件式 handle 判定**一并迁入**该 helper（`is_response` 参数决定消息措辞）⇒ 入向不再有独立的校验序列。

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
- ⚠️ **进程级 + 无 reset**：既有 A-7 用例把单例填满 256 且不清理 ⇒ **运行期 `register_type` 不可用** ⇒ 测试类型必须在 `main` 之前完成注册。
- ⚠️ **`inline const` 不保证 `main` 前初始化**：`include/poc/poc_units.hh:32` 的 `inline const` 属 inline 变量，标准允许其动态初始化**推迟到首次 odr-use** ⇒ 「静态期注册 ⇒ 避开 A-7」在语义上不成立（当前能工作是实现提前初始化 + 链接顺序偶然）。
- ⇒ **唯一注册写法**：**内部链接**的 registrar 结构体（先例 `test/test_tlm_unit_registry_tu.cc`），且注册点挂在**被 `TEST_CASE` 引用的函数/对象**里（⛔ 裸命名空间变量在静态库 TU 中可能被链接器整文件丢弃 ⇒ 注册静默消失；本仓 test TU 直接链入可执行文件，风险较低，但写法统一走 registrar）。
- ⚠️ **跨 TU 静态注册顺序未定义** ⇒ 谁拿 id 0 不确定 ⇒ 测试**不得**写死「0 属某类型」，必须用符号常量（`lookup("tlm_unit.test.payload")`）。
- ⚠️ **头注记**：成员判定的**跨 DSO 不支持**（每 DSO 一份 registry 实例 ⇒ 两端 id 不一致 ⇒ 成员判定误拒）。

### 2.5 依赖选择：`is_transaction_type` / `type_name` 下沉

`include/core/tlm_unit_codec.hh:75-83` 的两个函数只依赖 `PacketType` 枚举（`include/core/packet.hh:24`）。

| 方案 | 代价 | 裁定 |
|---|---|---|
| (a) 端口 `#include "core/tlm_unit_codec.hh"` | 带入 `bundles/` + `framework/` ⇒ layering 恶化 | ❌ |
| (b) 下沉到 `packet.hh`，codec 改为委托 | codec **≤2 行 diff**（放宽原 AC-8 的「codec 零 diff」） | ✅ **采纳** |

⇒ 端口头零新增依赖边（它本就持有 `Packet*`）。
- **namespace 落点 = 全局**：`PacketType` / `Packet` 在全局命名空间；`is_transaction_type` 现于 `namespace tlm_unit`（`tlm_unit_codec.hh:38`）⇒ 下沉到 `packet.hh` 时落**全局命名空间**，codec 侧直接删除旧定义。
- **零波及证据**：全仓**无** `tlm_unit::is_transaction_type` / `tlm_unit::type_name` 的外部调用者（仅 codec 自身 `:95` / `:98` / `:105` 使用）⇒ 下沉不破任何既有调用。
- ⚠️ `inline const char* type_name(PacketType);` 是**声明** —— `inline` 必须**定义**在同一头里 ⇒ 搬完整 switch 体（4 值）。
- ⚠️ **diff 度量口径**：不是「总变更 ≤2 行」，而是「**新增 ≤2 行**；删除仅为被搬走的定义行数」⇒ 判据用 `git diff --numstat`（新增列 ≤2）。

### 2.6 判定实现 = 可搬家谓词（为 M4 预留）

`cpptlm-tlm-unit-core-consolidation` 的 `tasks.md:55`（T4.1）计划「端口**去** payload/`get_txn_block`/方向校验，仅投递+所有权」⇒ M4 会**移除**端口级校验 ⇒ 本 change 的判定必须是**独立谓词**：

- **可搬家单元 = `payload_type_registry::contains_id`**（⛔ **不在端口类内做 `static bool payload_type_registered` 转发** —— 那是一层无复用价值的转发：M4 仍无法用，且把「可搬家」变成口号）；
- 抛错包装放在端口头的**文件内 namespace**（4 个调用点 + 合并后的唯一 helper 共用）：

```cpp
namespace detail {
    inline void require_payload_type(const TxnBlock& tb, const std::string& unit) {
        if (!payload_type_registry::instance().contains_id(tb.type_id))
            throw TlmUnitBoundaryError(unit, "payload_type 未注册（type_id=" + std::to_string((unsigned)tb.type_id) + "）");
    }
}
```

⇒ M4 迁移时**只搬走这个 5 行 helper + 换调用点**，⛔ 不新增第二套判定逻辑。⚠️ 「M5 先、M4 后」目前只是 roadmap 顺序（`obj-tlm-unit-assembly.md` §4）+ M4 未立项 ⇒ **无机械保证** ⇒ 谓词独立是降低风险的工程手段。

### 2.7 未注册 ⇒ 拒绝（方案 R，user 2026-12-08）

- 未注册 ⇒ 抛 `TlmUnitBoundaryError`「payload_type 未注册（type_id=N）」；
- **registry 为空时同样拒绝**（⛔ 不因「没人注册过」而放行）；
- **注册口径（可执行版）**：**任何 TlmUnit 的 payload 类型必须在进程内首次 `send` 之前注册一次；注册由「生产者」负责 —— 接收方只读全局注册表，不感知对端**（⛔ 「每个模块注册自己会收到的类型」不成立：接收方无法知道发送方的 payload 类型）。
- **今天的事实修正**：`cpptlm_sim` 生产链**零注册**（唯一注册点 `include/poc/poc_units.hh:33`）；且 **`TlmUnit` 未进 `modules_cluster.hh` 注册表、`configs/` 与 `examples/` 零 TlmUnit 配置 ⇒ 今天不存在「生产 TlmUnit 路径」** ⇒ 「上线即全红」不是当前事实（风险面 = 测试 fixture，已由 fixture 迁移覆盖）。
- **AC-15 第二半句的处置（三条，不引入新机制）**：① 保留 `include/poc/poc_units.hh:33` 为当前唯一注册点；② 注册义务写入**真实存在的载体** —— `payload_type_registry.hh` 头注释（「成员判定假设两端共享同一 registry 实例；跨 DSO 不支持；payload 类型须在进程内首次 `send` 之前由**生产者**注册」）+ `ADR-X.20` D4；⚠️ delta spec 是**本轮冻结**的契约载体，⛔ 不在其中追加注记（避免 §3 与 frozen delta 出现「声称有、实际无」的漂移）；③ 「未注册 ⇒ 边界抛」即**早失败**，由**独立进程**用例承担（空注册表在该进程可达）。
- ⛔ **不写「装配期检查」/ 全局注册函数** —— 那是为一个不存在的生产 TlmUnit 引入新机制。

## 2.8 负例必须在独立进程（A-7 陷阱）

`test/test_tlm_unit_kernel.cc:657-664`（A-7）用**单例**把注册表**填满 256 且不清理** ⇒ 全部 `0..255` 已注册 ⇒ **不存在未注册 id**；而 `test/CMakeLists.txt:6` 的 `file(GLOB TEST_SOURCES "test_*.cc")` 把所有测试编进**单一二进制**（`:24`），`add_test(NAME tlm_unit_kernel COMMAND cpptlm_tests "[tlm_unit]" -r compact)`（`:1161`）= AC-8 的**单进程**判据。

⇒ **后果**：负例（未注册 ⇒ 拒绝）在 `[tlm_unit]` 聚合跑里**不可构造** ⇒ 写进主二进制就是「窄过滤跑绿、聚合跑红」的**绿过滤器陷阱**（跨 TU 的 Catch2 执行顺序未定义 ⇒ 还 flaky）。

⇒ **处置**：⛔ 不改既有 A-7（`ADR-X.20` V-13 的验证语义）；⛔ 不加 `reset_for_testing()`（为不存在的生产路径引入新机制）；✅ **负例全部放进独立进程** `test/isolated/tlm_unit_payload_type_probe.cc`（裸 `main()`；⛔ 不匹配 `test_*.cc` GLOB ⇒ 天然不进主二进制）+ `add_executable` + `add_test` ⇒ 该进程**不跑 A-7** ⇒ 表未填满 ⇒ 未注册 id 可构造（用**稠密空位** `reg.size()`）。正例与 fixture 迁移留在主二进制（用显式注册的测试类型常量）。

⚠️ 另两条同源约束：① `TxnBlock{}` 的 `type_id == 0` 且 `handle == 0` ⇒ 「未设置包」永远命中序 4 ⇒ 负例**必须显式 `handle != 0`** 才走得到序 5；② 入向 `recvResp` / `recvReq` **没有 try/release**（所有权在「入队成功」时转移，`:85` / `:149`）⇒ 入向负例必须**自带 `PacketPool::get().release(pkt)`**，否则泄漏并污染后续用例的池基线。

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
| `include/core/tlm_unit_packet_port.hh` | Modify | 4 调用点统一到 1 个 `detail::validate_outbound_packet`（内含 5 序 + 抛错消息）｜两份 `validate_outbound` 删除 |
| `test/test_tlm_unit_kernel.cc` | Modify | registry 用例 |
| `test/test_tlm_unit_packet_plane.cc` | Modify | fixture 迁移（5 处）+ 正例 |
| `test/isolated/tlm_unit_payload_type_probe.cc` | **Create** | 独立进程探针（裸 `main()`）· 全部负例 |
| `test/CMakeLists.txt` | Modify | `add_executable` + `add_test`（探针） |

**冻结面（⛔ 零 diff）**：`include/abi/cpptlm_emulator.h` · `include/tlm/gpu/pcie_endpoint_tlm.h` · `include/bundles/pcie_tlp_bundle.hh` · `include/tlm/gpu/pcie_display_device.hh`（per `ADR-DGPU-08` §2.4）。
**零注册纪律**：⛔ 不新增 `REGISTER_MODULE` / `REGISTER_CHSTREAM` 类型 ⇒ `--list-types` 与基线逐行一致。

## 5. 风险与回滚

| 风险 | 等级 | 对策 |
|---|---|---|
| **误拒** | 中 | 事实修正：今天**不存在生产 TlmUnit 路径**（`cpptlm_sim` 无法实例化 TlmUnit · `configs/`+`examples/` 零配置）⇒ 风险面 = 测试 fixture（已由 fixture 迁移覆盖）+ 未来生产路径的注册义务（§2.7 口径） |
| **绿过滤器陷阱**（窄过滤绿 / 聚合红） | 高 | 负例一律独立进程（§2.8）+ AC-8 的**单进程**判据 |
| **`inline const` 推迟初始化** / 静态库 TU 被丢弃 | 中 | 内部链接 registrar + 注册点挂被引用函数（§2.4） |
| **顺序回归**（违 V-18 或破 PPR-03） | 中 | AC-4 / AC-5 变异测试 + PPR-03 守护 |
| **A-7 容量**（改分配起点） | 低 | ⛔ 方案 D 不改起点 ⇒ AC-7 守护 |
| **跨 DSO**（registry 每 DSO 一份 ⇒ 成员判定误拒） | 中 | `payload_type_registry.hh` 头注释 + `ADR-X.20` D4（⛔ 不写进本轮冻结的 delta spec） |
| **M4 先落地**（T4.1 移除端口校验） | 中 | 谓词独立可搬家；M4 立项时复核落点（objective §5 row 6b） |

**回滚**：单 commit 可 revert（新增代码集中在 registry + packet.hh + 端口三处；⛔ 不改既有公开签名 ⇒ revert 后回到「无 payload_type 校验」= 今天的状态）。

## 6. 未决 / 交接

| 项 | owner | 说明 |
|---|---|---|
| `ADR-X.21` 的 D2 判据回填 + V-3f 回填 | **architect** | 本 change 只产出 AC-1~AC-15 的取证材料（DoD-5 owner = architect） |
| 生产 `TlmUnit` 路径的注册义务落地 | builder / 业务模块 | 口径在 §2.7（**生产者**负责，接收方只读全局表）；今天无生产 TlmUnit 路径 ⇒ 随首个生产 TlmUnit 落地时生效 |
| `payload_type_registry` 头注记的跨 DSO 一行 | 本 change | 已在 §2.4 列（读者实际会看到的位置） |
| M4 的入口收敛 | 后续 change | 本 change 只提供可搬家谓词 |
