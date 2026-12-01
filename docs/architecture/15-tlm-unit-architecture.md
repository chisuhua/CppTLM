# CppTLM TlmUnit 事务层架构（规划中）

> **版本**: 0.1 Draft
> **日期**: 2026-12-01
> **状态**: 🟡 规划中（决策源 = `docs/adr/ADR-X.20-tlm-unit-transaction-kernel.md`，Draft）
> **定位**: 真源 1 的**演进方向**文档；当前实现仍是 `02-transaction-architecture.md` + ChStream 叶子。本文描述目标形态，不代表已实施。
> **关联**: `01-hybrid-architecture-v2.1.md`（分层）、`02-transaction-architecture.md`（交易处理现状）、`06-inter-module-network.md`（Bundle 基线）、`ADR-X.8`（分片标识）、`ADR-X.19`（Legacy 清理）

---

## 1. 目标与边界

把「单元」统一为一个**事务边界**：

- `TlmUnit` 既是**容器**（递归子 TlmUnit / ChStream 叶子），也是**节点**（作为叶子参与拓扑）。
- **外部只暴露 Packet 端口**；Bundle 是 `TlmUnit` 的内部实现，不出边界。
- 框架提供**能力**（父/子事务记账、拆分聚合、分片重组）；**是否使用、如何拆分由单元内部逻辑决定**（如 Cache 的 Hit/Miss/Hom 路径）。
- 全局时间由**同一装配树内的** `EventQueue` 推进；ChStream 只做局部时序。

**不在本文范围**：RTL beat 级微架构、协议语义、冻结 ABI。

---

## 2. 四层结构

```
┌─ Unit 层 ──────────────────────────────────────────────┐
│ TlmUnit : SimModule                                     │
│   tick() 非 final → 子单元 tick() + on_tick()            │
│   容器：递归子 TlmUnit / ChStreamModuleBase              │
│   叶子：SimModule 壳（内部组合 ChStream 叶子 / 直连）     │
├─ 事务层 ────────────────────────────────────────────────┤
│ TransactionLedger（单元内，键 = 局部 tid）               │
│   root↔children / 期望片数 / 到达位图 / deadline / 取消  │
│ TxnSplitter（能力）· TxnBoundary（机械拆分/重组，子类型） │
├─ 载荷层 ────────────────────────────────────────────────┤
│ tlm_generic_payload 核心（cmd/addr/data/len）            │
│ ProtoMetaExt{ type_id, flags, len }（极小元数据头）       │
│ codec（bytes ↔ Bundle，单元内部）· type_id 注册表         │
├─ 时间层 ────────────────────────────────────────────────┤
│ EventQueue（装配树唯一时钟）                             │
│ 排序键 (fire_time, phase_rank, stable_id, intra_id, seq) │
│ ChStream 局部 cycle 由 tick 派生                         │
└─────────────────────────────────────────────────────────┘
```

---

## 3. Unit 层

### 3.1 基类与 tick

```cpp
class TlmUnit : public SimModule {
public:
    // 不 final：给 TlmUnit 自身子类保留逃生门；PcieEndpointIP 仍派生 SimModule（INV-3 不受影响）
    void tick() override {
        for (auto& [name, child] : internal_factory->getAllInstances())
            if (child) child->tick();
        on_tick();
    }
protected:
    virtual void on_tick() {}   // 叶子/容器自身行为
};
```

### 3.2 叶子的定义

`TlmUnit : SimModule` 与 `ChStreamModuleBase : SimObject` 是**兄弟**（非虚菱形）⇒ 叶子**不是**「同时继承两者」，而是：

| 叶子形态 | 结构 | 适用 |
|---|---|---|
| **A. 壳包 ChStream** | `TlmUnit` 内部组合一个 `ChStreamModuleBase` 叶子；Bundle 只到壳内 | 现有 TLM 叶子（Cache/NIC/…） |
| **B. Packet 直连** | `TlmUnit` 自身实现 Packet 端口，无内部 ChStream | 纯事务单元、测试桩 |
| **C. 纯壳** | 仅 `internal_factory`，无端口 | 容器 |

---

## 4. 事务层

### 4.1 账本

`TransactionLedger`（每个 `TlmUnit` 一个）：

| 字段 | 用途 |
|---|---|
| `local_tid` | 键 |
| `root_tid` / `parent_tid` | 父子关联 |
| `role` | ROOT / CHILD / FRAGMENT |
| `expected` / `arrived` 位图 | 聚合判据 |
| `deadline` | 超时 |
| `cancelled` | 取消传播 |
| `parent_record` | 父上下文**拷贝**（不持有入站 Packet 指针） |

**硬约束**：入站 Packet 在 `ChStreamTargetPort::recvReq` 后被回收（`include/core/chstream_port.hh:67-73`）⇒ 账本必须在首次使用前把所需字段拷成 record。

### 4.2 拆分/聚合

- 拆分点：`split(parent_record, n)` → 子事务；子事务携带 `root_tid`/`role`。
- 聚合：按 `split_id` 索引 + 到达位图；**乱序**完成可处理。
- 错误：任一 child error ⇒ 父立即完成并带错，其余 child 取消；迟到响应不得写入已完成的父。
- 超时：仿真收尾扫描账本非空项，**fail-loud**（`EventQueue::run` 以 `fire_time < end_cycle` 截断，未触发超时不会自动报错）。
- 嵌套：`depth` + 「只由拆分者聚合」硬规则。

### 4.3 分片策略（三职责）

| 职责 | 载体 | 判据 |
|---|---|---|
| **记账** | 框架 `TransactionLedger` | 跨单元正确性（超时/取消是全局的） |
| **机械拆分/重组** | `TxnBoundary : TlmUnit`（有状态、**禁域状态**） | 按字节/地址边界切开、按 split_id 拼回；链路属性 |
| **语义拆分** | 叶子内部 | 只有知道「我是 Cache/Memory」才能决定怎么拆 |

`TxnBoundary` 是**子类型**，不新增基类；契约测试守「不认识 hit/miss/协议名」。

---

## 5. 载荷层

### 5.1 边界契约

- 外部：`Packet`，只带 `tlm_generic_payload` 核心 + 极小 `ProtoMetaExt` + `TxnIdExt`。
- 内部：Bundle（ChStream）或直连数据。
- 出向响应**必须**携带 `(root_tid, role)` 等元数据；**首个响应 fail-loud**（装配期仅校验类型注册）。

### 5.2 `ProtoMetaExt` 与 `TxnIdExt`

```cpp
// 载荷元数据：类型 + 长度
struct ProtoMetaExt : public tlm::tlm_extension<ProtoMetaExt> {
    uint8_t  type_id = 0;   // 字符串注册表分配的稳定 id
    uint8_t  flags   = 0;
    uint16_t len     = 0;   // payload->data 中有效字节数
    // clone/copy_from 深拷贝
};

// 事务身份：跨 TlmUnit 边界的唯一载体（请求 + 响应两方向）
enum class TxnRole : uint8_t { ROOT = 0, CHILD = 1, FRAGMENT = 2 };

struct TxnIdExt : public tlm::tlm_extension<TxnIdExt> {
    uint64_t root_tid = 0;  // 0 = 非法
    uint8_t  role     = static_cast<uint8_t>(TxnRole::ROOT);
    uint8_t  flags    = 0;
    // clone/copy_from 深拷贝
};
```

- **载荷复用 `payload->get_data_ptr()`**，不另开 `std::vector`。
- `type_id` 由**单一定义单元**的显式注册表分配（`type_registry.cc` 外链单例 + `register_type`）；未注册 ⇒ 装配期 fail-loud。⚠️ `inline` 函数内 static 在**每个 DSO 各一份** ⇒ 跨 `.so` 不可靠；header-only 场景必须声明「插件 DSO 不共享注册表」。
- ⚠️ **两条载荷路径**：外部 `TlmUnit↔TlmUnit` 的 Packet 跳（请求 + 响应）用 **extension**（`TxnIdExt` 事务身份 + `ProtoMetaExt` 载荷类型/长度；随 Packet 存活）；壳内→ChStream 叶子用 **Bundle 字段**（ChStream 边界会丢 extension）。codec 负责两段互转。
- ⚠️ **`TxnIdExt` 与 `ProtoMetaExt` 分立**：事务身份（`root_tid`/`role`）与载荷元数据（`type_id`/`flags`/`len`）是两层语义。`TransactionContextExt` 不扩字段（保 ADR-X.8 §3 标识语义）。
- ⚠️ **容量边界**：`type_id` ≤ 255、`len` ≤ 65535；越界 ⇒ 边界 fail-loud（不得回绕/截断）。
- ⚠️ `set_data_length` 是 `delete[] + new + memset`（`include/tlm/tlm_stub.hh:220`）⇒ 先 resize 再写；`Packet::payload_resize` 当前是「清空」，PoC 前必须修或删。

### 5.3 拷贝

- 跨 `TlmUnit` 一律 deep copy（接收端秒回收）。
- 新增 `Packet::clone_for_split()` 作为**唯一**拷贝入口（现每个拆分点手抄 14 字段，`coherent_xbar_tlm.cc:50-65`）。

---

## 6. 时间层

| 规则 | 内容 |
|---|---|
| **R0** | 断言范围 = **同一 `ModuleFactory` 装配树内** `event_queue` 一致（不是全进程唯一）；与 `DGpuBoard` 每卡独立 EQ 并存 |
| **R1** | `cur_cycle` 只由 `EventQueue::run` 推进；ChStream 局部 cycle 由 tick 派生 |
| **R2** | 排序键 `(fire_time, phase_rank, stable_id, intra_id, seq)`；`stable_id` = 模块名/端口路径，`intra_id` = 单元内确定性序号（端口索引/事件种类）；仅插入序不满足 JSON 顺序无关；同一完整 key 两事件 ⇒ fail-loud；`DELIVERY(0) < TICK(1)` |
| **R3** | `run()` 必须 `delete ev` 或对象池化（现状每拍泄漏一个 `TickEvent`） |
| **R4** | `tick()` 内 `delay=0` 的 delivery 推到下一拍（避免同拍重入深递归） |

**长期备选**：相位循环 `DELIVER → TICK → COMMIT`，`EventQueue` 退化为跨拍延迟通道（确定性结构性成立，堆操作 O(1)）；是否采用见 ADR 开放项。

---

## 7. 迁移阶段

| 阶段 | 内容 | 独立可回滚 |
|---|---|---|
| P0 | 本 ADR + 本文档 | ✅ |
| P1 | `TlmUnit` 容器 + Packet-only 边界 + 两种叶子 | ✅ |
| P2 | 事务账本 + 拆分/聚合（含 error/超时/嵌套） | ✅ |
| P3 | 分片（记账 + `TxnBoundary` + 语义拆分） | ✅ |
| P4 | 时间层 tiebreak + 泄漏修复 + 单钟断言 | ✅ |
| P5 | 试点迁移（NICTLM 先包装后内部） | ✅ |
| P6 | 容器迁移（ComputeCluster / CepMeshInterconnect）；仅放开 `pcie_endpoint_ip.hh`（其余冻结头不动） | 需治理流程 |

---

## 8. 风险与开放项

- **双时序源**：R0/R1 不落实则不确定。
- **性能**：每跳 codec + 账本 + 事件调度；需基准。
- **确定性**：R2 排序键是语义变更，需 golden；仅插入序不满足「JSON 顺序无关」。
- **33 种 Bundle 的 codec 维护**：注册表 + 归属规则；跨 DSO 需单一定义单元。
- **CEP `ProtocolBridge`**：Packet 边界与协议桥职责需划清（可能绕过桥）。
- **冻结面**：本 ADR 只放开 `pcie_endpoint_ip.hh`（不在 `ADR-DGPU-08` §2.4 的 4 头冻结集内）；`pcie_display_device.hh` / `pcie_bundles_tlm.hh` 的放开需先给 ADR-DGPU-08 追加 Status Update，属独立治理决策。两条通道（CEP manifest / Catch2 向量）不能混。
- **`fragment_id/total` 是 `uint8_t`**：>255 回绕；宽化需兼容性说明。
- **开放项 · Packet 端口 JSON 装配**：现有 `connections[]` 是 ChStream/PortPair 语义；Packet 端口如何装配未定（PoC 可手工接线规避）。
- **开放项 · 实例级端口数（BlueModule R7）**：本 ADR 未覆盖，登记 backlog。
- **开放项 · 相位循环**：`DELIVER→TICK→COMMIT` 作为长期备选，未在本 ADR 裁决。

---

## 9. 相关文档

| 文档 | 关系 |
|---|---|
| `02-transaction-architecture.md` | 当前交易处理实现（本文件所替代的当前实现） |
| `06-inter-module-network.md` | Bundle 与网络基线 |
| `ADR-X.20` | 本架构的决策记录（Draft） |
| `ADR-X.8` | 分片标识设计（复用，不复活 `FragmentBuffer`） |
| `ADR-X.19` | `TLMModule` 删除（删除偏离实现，不否定能力） |
| `ADR-CEP-07` / `ADR-DGPU-08` | 冻结面与 23 ABI 约束 |
