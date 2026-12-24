---
name: cpptlm-tlm-unit-kernel
priority: P1
phase: phase-1
category: core-impl
type: feature
主题: 通用基础架构 (事务/错误/复位/拓扑/metrics) v1.2 治理完成
依赖:
  - ADR-X.20
  - ADR-X.15
  - ADR-X.8
  - ADR-X.19
来源: 决策源 `docs/adr/ADR-X.20-tlm-unit-transaction-kernel.md`（Proposed · oracle 咨询 1 + 评审 1 REJECT→修订→闭合 APPROVE + critic 1 REJECT→修订→复审 APPROVE_WITH_CONDITIONS · 0 BLOCKER）· 取代 BlueModule 计划（`ADR-X.18` 未签发）
生成时间: 2026-12-02
状态: "✅ 已归档（2026-12-03 · openspec/changes/archive/2026-12-03-cpptlm-tlm-unit-kernel；A-1~A-31 31/31 PASS，见 .rddf/reviews/cpptlm-tlm-unit-kernel-verify.md）"
roadmap_ref:
  project_id: 通用基础架构 (事务/错误/复位/拓扑/metrics) v1.2 治理完成
  phase: phase-1
---

# improvement: cpptlm-tlm-unit-kernel

**主题**: 通用基础架构 (事务/错误/复位/拓扑/metrics) v1.2 治理完成
**优先级**: P1 | **来源**: `ADR-X.20`（Proposed）· 取代 BlueModule 计划（`ADR-X.18` 未签发）
**阶段**: phase-1（通用基础架构） | **分类**: core-impl | **类型**: feature

> **范围声明（关键）**：本 change 只做 `ADR-X.20` 的 **Phase 1（PoC）** = **容器统一 + Packet-only 边界**。
> `ADR-X.20` 的 Phase 2~6（事务账本聚合 / 拆分重组 / 分片 `TxnBoundary` / 时间层 tiebreak / 容器迁移）**不在本 change 内** ——
> 它们是**独立 change**，以本 change 的产出（可跑的 `TlmUnit` + 边界契约）为前置。
> 逐条归属见「范围 · Out of Scope」的 V 编号清单。

> **交付物锚点（metis 隐藏意图 · 采纳）**：本 change 的价值 = **一份可签字的边界契约**（元数据缺失 ⇒ 可定位的 fail-loud），
> **不是**「多了几个头文件」。⇒ 验收重心落在**异常类型 / 消息模板 / 触发时机 / 单元名定位**四者可被测试断言，
> 而非「文件存在性」（存在性类判据只作**辅助**，不作主判据）。

## 架构依据

| 依据 | 来源（一手） | 要点 |
|---|---|---|
| 决策真源 | `docs/adr/ADR-X.20-tlm-unit-transaction-kernel.md`（**Proposed**） | D1 `TlmUnit : SimModule` + `on_tick()`；D2 两条载荷路径（外部 `TxnIdExt`+`ProtoMetaExt` / 壳内 Bundle 字段）；D3 单元内账本；D4 载荷头；D5 时间层 R0~R5；D6 分片三职责；D7 冻结范围；D8 范围与 BlueModule 映射 |
| 配套真源 | `docs/architecture/15-tlm-unit-architecture.md`（v0.1 规划中） | 四层结构 + 组件清单 + 迁移阶段 P0~P6 |
| 现状真源 | `docs/architecture/02-transaction-architecture.md` §10 | 现状边界事实（ChStream 丢元数据 / EventQueue 无确定性） |
| 端口机制 | `docs/adr/ADR-X.15-simmodule-exposed-port-data-path.md`（Accepted） | `TlmUnit` 壳内组合 ChStream 叶子时**沿用**该机制，不推翻 |
| 分片标识 | `docs/adr/ADR-X.8-fragment-handling.md`（已确认，含 2026-12-01 SU） | §3 标识设计仍有效；§4 `FragmentBuffer` 实现不复活 |
| Legacy 清理 | `docs-archived/adr/ADR-X.19-tlm-module-legacy-removal.md`（Proposed） | 删除偏离实现 ≠ 否定分片能力；**不复活** `TLMModule` 钩子 |
| 真实约束 | `docs/adr/ADR-DGPU-08-abi-freeze-policy.md` §2.4 / Inv-3（4 头冻结集） | `cpptlm_emulator.h` / `pcie_endpoint_tlm.h` / `pcie_display_device.hh` / `pcie_bundles_tlm.hh` **保持冻结** |
| **落点规则** | `include/core/AGENTS.md:87` | 「任何新增文件若需直接依赖 `tlm/` 层，应优先放在 `ext/`」⇒ 本 change 的两个 extension 落 `include/ext/`（**非** `include/core/`） |
| **落点范式** | `include/core/module_factory.hh:69-92`（`getObjectRegistry()` = 函数内 `static unordered_map`）+ `include/AGENTS.md:29,52`（`experiment_sink_registry()` = header `inline` 函数内 static，**跨 TU 唯一**） | 本仓注册表的既有范式 ⇒ 本 change **沿用**（见 A-7 的修订） |
| **守门范式** | `test/test_cep_module_factory_seam.cc:39-45` | ⛔ **不可用 `git diff HEAD`**（提交后恒绿 = 没有守门）；须钉**基线 commit** + `run_git` 失败即抛异常 ⇒ 本 change 的范围/冻结判据**照此范式**（见 A-11/A-12 的修订） |

### 背景事实（逐项 · 读码实测，2026-12-02）

| # | 事实 | 位置 |
|:--:|---|---|
| B-1 | `OutputStreamAdapter::send` 用 `PacketPool::acquire()` **新建** Packet、只 `serialize_bundle` 写数据、`stream_id` 默认 0 ⇒ **不携带** `TransactionContextExt` | `include/framework/stream_adapter.hh:136-162` |
| B-2 | `ChStreamTargetPort::recvReq` 在 adapter 处理完**立即** `PacketPool::release(pkt)` ⇒ 入站 Packet **秒回收** | `include/core/chstream_port.hh:67-73` |
| B-3 | `tlm_generic_payload::reset()` **delete 全部 extension**；`PacketPool::acquire` 两次 reset、`release` 再 reset ⇒ extension **不跨 release 存活** | `include/tlm/tlm_stub.hh:155-168`；`include/core/ext/packet_pool.hh:70-82,150-160` |
| B-4 | `ChStreamModuleBase : SimObject` 与 `SimModule : SimObject` 是**兄弟**（非虚菱形）⇒ 不能多继承 | `include/core/chstream_module.hh:26`；`include/core/sim_module.hh:31` |
| B-5 | `SimModule::tick` 默认递归子模块（同拍同步）；`SimObject::tick` 为纯虚 | `include/core/sim_module.hh:215-220`；`include/core/sim_object.hh:110` |
| B-6 | `CpuCluster::tick` 与 `SimModule::tick` 逐字节同构（冗余覆写）；`PcieEndpointIP::tick` 带显式 INV-3 定序 ⇒ **不能**设 `final` | `include/tlm/cluster/cpu_cluster.hh:54-60`；`include/tlm/pcie/pcie_endpoint_ip.hh:113-114` |
| B-7 | `set_data_length` 是 **delete[] + new + memset**；`Packet::payload_resize` 增长时调它 ⇒ **清空**而非扩容；⚠️ `payload_resize` **全仓零调用点**（仅定义 `include/core/packet.hh:234`） | `include/tlm/tlm_stub.hh:220`；`include/core/packet.hh:234-239` |
| B-8 | `EventQueue` 比较器**只比 `fire_time`**；`run()` 处理完**从不 delete** `Event*`；⚠️ `run()` **全文无 try/catch** ⇒ 异常会穿出并留下半损坏队列 | `include/core/event_queue.hh:37-57` |
| B-9 | `DGpuBoard` **自持** `EventQueue`（每卡独立）+ `main.cpp` 另有 `EventQueue` ⇒ 「全局唯一时钟」当前不成立 | `src/tlm/gpu/dgpu_board_shell.cc:26,45-50`；`src/main.cpp:134` |
| B-10 | 冻结面实况：`cep_freeze_check.sh` 的 `FROZEN_GLOBS` **不含** PCIe/Bundle 头；Catch2 `frozen` 向量实际只守 `pcie_endpoint_ip.hh` + `cpptlm_emulator.h`，另 3 条是**不存在的旧路径**（恒绿） | `scripts/test/cep_freeze_check.sh:46-173`；`test/test_cep_module_factory_seam.cc:114-142` |
| B-11 | `TransactionContextExt` 有 `parent_id`/`fragment_id`/`fragment_total`，**无** `root_tid`/`split_role`；`Packet` 的 `original_req`/`dependents` 仅统计/引用计数，**无**拆分聚合逻辑 | `include/ext/transaction_context_ext.hh:22-26`；`include/core/packet.hh:52-53` |
| B-12 | `SimplePort::send` 同步直调、`delay_cycles` 未使用 ⇒ Packet 节拍需由模块 / `EventQueue` 实现 | `include/core/simple_port.hh` |
| B-13 | `set_extension<T>` **返回旧指针**，**调用方负责 delete**（TLM 2.0 语义）；重复 `set_extension` 不删旧 ⇒ 泄漏风险 | `include/tlm/tlm_stub.hh:235-247` |
| B-14 | `Packet::get_transaction_id()` 在**无 ext 时回退 `stream_id`**；`set_transaction_id()` 会**写 `stream_id` 并自动建 `TransactionContextExt`** ⇒ 与「`TransactionContextExt` 零 diff」的纪律存在暗冲突面 | `include/core/packet.hh:82-104` |
| B-15 | `CacheReqBundle`/`CacheRespBundle`/`NoCFlitBundle` **均已带 `transaction_id`**（`ch_uint<64>`）⇒ 壳内跳可用 Bundle 字段承载身份 | `include/bundles/cache_bundles_tlm.hh:40,88`；`include/bundles/noc_bundles_tlm.hh:28` |
| B-16 | `--list-types` 导出的是 **`ModuleFactory::getRegisteredTypes()`**（**模块类型**表），与 payload 级类型注册表**无关** | `src/main.cpp:106`；`include/core/module_factory.hh` |
| B-17 | `cpptlm_core` 是 **STATIC** 库（`add_library(cpptlm_core STATIC ...)`）⇒ 单一可执行文件内**单一链接单元** | `src/CMakeLists.txt:173` |

### 关键载体设计（本 change 落地的具体形态）

| 载体 | 字段 | 用途 | 归属 |
|---|---|---|---|
| **`TxnIdExt`**（落 `include/ext/txn_id_ext.hh`） | `uint64_t root_tid`；`uint8_t role`（`ROOT`/`CHILD`/`FRAGMENT`）；`uint8_t flags` | 跨 `TlmUnit` 边界的**事务身份**（请求 + 响应两方向） | ADR D2 |
| **`ProtoMetaExt`**（落 `include/ext/proto_meta_ext.hh`） | `uint8_t type_id`；`uint8_t flags`；`uint16_t len` | 载荷**类型/长度**（复用 `payload->data`） | ADR D4 |
| `TransactionContextExt` | **不扩字段** | 保持 ADR-X.8 §3 标识语义原样 | ADR D2 末条 |

⚠️ `TxnIdExt` 与 `ProtoMetaExt` **分立**（事务身份 ≠ 载荷元数据）；两者**都是 payload extension** ⇒ 依赖 B-1/B-2/B-3 的事实：
外部 `TlmUnit↔TlmUnit` 的 Packet 跳**不经过** ChStream adapter ⇒ extension 在**该 Packet 存活期内**可读；
壳内 `TlmUnit → ChStream 叶子` 的跳**必经** adapter ⇒ extension 必丢 ⇒ 该跳只能用 **Bundle 字段**（B-15）。

⚠️ **extension 生命周期铁律（metis 边界发现 · 采纳）**：B-3 ⇒ extension **不跨 `PacketPool::release` 存活** ⇒
**禁止**「把 extension / 入站 `Packet*` 存进跨拍结构」—— codec 必须**入站即拷贝成 record**（否则 UAF + 静默失效）。

## 范围

**In Scope**：

- `include/ext/txn_id_ext.hh`（**新增**）：`TxnIdExt` + `TxnRole` 枚举 + `get/set` 自由函数（对齐 `transaction_context_ext.hh` 的 `get_transaction_context` 体例）。落点依 `include/core/AGENTS.md:87`。
- `include/ext/proto_meta_ext.hh`（**新增**）：`ProtoMetaExt` + `get/set` 自由函数。落点同上。
- `include/core/tlm_unit.hh`（**新增**）：`class TlmUnit : public SimModule`，`tick()` **非 final** + `on_tick()` 默认钩子；容器递归子 `TlmUnit` / ChStream 叶子；叶子 = `SimModule` 壳（内部组合一个 `ChStreamModuleBase` 叶子，Bundle 只到壳内）或纯 `SimObject` 的 Packet 叶子。
- `include/core/tlm_unit_codec.hh`（**新增**）：两段 codec —— ① 外部 Packet ↔ 内部 record；② 外部身份 ↔ Bundle 字段（用 `CacheReqBundle`/`CacheRespBundle`，B-15 已带 `transaction_id`）。**缺 `TxnIdExt` / 非法 `(root_tid, role)` ⇒ fail-loud**。
- `include/core/tlm_unit_error.hh`（**新增**）：`class TlmUnitBoundaryError : public std::runtime_error`，消息模板固定为 `"[TlmUnit:<name>] <what>"`（`<name>` = 单元名）。
- `include/core/payload_type_registry.hh` + `src/core/payload_type_registry.cc`（**新增**）：**单一定义单元**的显式注册表（`register_type` + `lookup`）；命名避开 `ModuleFactory` 的模块类型注册表（B-16）。
- `include/core/packet.hh`（**修改**）：新增 `clone_for_split()`（deep copy 入口）；**文档化** `payload_resize` 的「必须先于写数据」顺序约束（**不改其行为**，见 A-9 的修订）。
- 测试（**新增**）：`test/test_tlm_unit_kernel.cc`，覆盖 A-1~A-13。
- 文档：`docs/architecture/15-tlm-unit-architecture.md` 的 P1 行加**固定文本标记**；`docs/architecture/02-transaction-architecture.md` §10 交叉引用更新。

**Out of Scope**：

- **ADR V-4 / V-5**（父→子聚合、嵌套拆分）⇒ 属 ADR Phase 2（事务账本），独立 change。
- **ADR V-6 / V-7**（时间层 tiebreak、装配树内单钟断言）⇒ 属 ADR Phase 4（时间层），独立 change。⚠️ B-8 的 Event 泄漏与 B-9 的双 EQ 是 Phase 4 的必修项，**本 change 不动**。
- **ADR V-8**（10k 事务池归零）⇒ 依赖 Phase 2 账本。
- **ADR V-10**（放开 `pcie_endpoint_ip.hh`）⇒ 属独立**治理决策**（需改 Catch2 `frozen` 向量 + 替代判据），独立 change；本 change **不动任何冻结面**。
- **ADR V-11**（`TxnBoundary` 禁域状态）⇒ `TxnBoundary` 本体属 ADR Phase 3，本 change 不实现 ⇒ 该判据随之后置。
- **ADR V-12 / V-13**（注册表跨 TU / 载荷容量边界）⇒ 随 Phase 3 的 codec 完整化后置；本 change 只做注册表骨架 + `ProtoMetaExt` 的**构造期**校验（见 A-8 的修订）。
- **任何冻结头的内容修改**（`ADR-DGPU-08` §2.4 的 4 头）⇒ **零 diff**。
- `include/tlm/pcie/pcie_endpoint_ip.hh` 的重构 ⇒ 后续 change；本 change **不碰**。
- 容器迁移（`ComputeCluster` / `CepMeshInterconnect`）⇒ ADR Phase 6。
- `TransactionContextExt` 字段扩展 ⇒ **不做**（ADR D2 末条）。
- `payload_resize` **行为**变更（只文档化顺序约束）⇒ 见 A-9。
- `coherent_xbar_tlm.cc:50-65` 的既有手抄点迁移 ⇒ 另议（见 A-11 的修订）。

### 关键场景

- **S1 · 两种叶子同语义**：一个「壳包 ChStream 叶子」的 `TlmUnit` 与一个「Packet 直连」的 `TlmUnit`，走**同一条**外部 Packet 边界语义。
- **S2 · 分水岭（外部跳）**：**对端 Packet 单元**返回的响应 Packet **未带** `TxnIdExt` ⇒ 本单元 codec 在**该响应解码时**抛 `TlmUnitBoundaryError`，消息含**本单元名**。
- **S3 · 分水岭（壳内跳）**：壳内 ChStream 跳的 Bundle `transaction_id == 0`（哨兵 = 未设置）而请求 tid ≠ 0 ⇒ 壳内 codec fail-loud ⇒ 证明两套载荷路径**各自**被守住。
- **S4 · 非回归**：`[cep]` / `[pcie]` / `[dgpu_soc_timing]` 全量绿；`--list-types` 输出**不变**（本 change 不新增 JSON 模块类型）。

## Why

**现有框架没有「事务边界」这个概念 —— 事务语义散落在 ChStream 的 Bundle 字段和 payload extension 里，而这两条通路都会在边界上把元数据弄丢。**

- **元数据过不了边界**：ChStream 出向新建 Packet 不带 `TransactionContextExt`（B-1），入向 Packet 秒回收（B-2），池回收会 delete 全部 extension（B-3）⇒ 任何「把 root/split/role 放在 payload extension 上等子响应」的模型在规模化后必然静默蒸发。
- **容器与叶子两套基类**：`SimModule`（容器）与 `ChStreamModuleBase`（叶子）是兄弟类（B-4）⇒ 无法表达「既是容器又是节点」；`CpuCluster` 只能靠冗余覆写 `tick()` 模拟递归（B-5/B-6）。
- **时间层无确定性基础**：单 key 比较器 + 每拍泄漏 + 板级双 EQ（B-8/B-9）⇒ 事务层的「父等子」根本没法可靠实现。

⇒ 先立**事务边界**（`TlmUnit` + 明确的元数据载体 + 可定位的 fail-loud 契约），再谈拆分/聚合/分片。没有这一层，后三者都是空中楼阁。

## What Changes

按 4 步（每步编译通过、可独立 revert）：

1. **S1 元数据载体**：`include/ext/txn_id_ext.hh`（`TxnIdExt` + `TxnRole`）+ `include/ext/proto_meta_ext.hh`（`ProtoMetaExt`）+ `include/core/tlm_unit_error.hh`（`TlmUnitBoundaryError`）。**不含** `TlmUnit`。
2. **S2 `TlmUnit` 基类**：`include/core/tlm_unit.hh` —— `TlmUnit : SimModule`，`tick()` 递归子模块后调 `on_tick()`（**非 final**）；提供「壳包 ChStream 叶子」与「Packet 直连」两种叶子的组合口。
3. **S3 codec + fail-loud + 注册表**：`tlm_unit_codec.hh`（两段 codec；**入站即拷贝成 record**）+ `payload_type_registry.{hh,cc}`（单一定义单元注册表）+ `Packet::clone_for_split()` + `payload_resize` 顺序约束文档化。
4. **S4 测试 + 文档**：`test/test_tlm_unit_kernel.cc`（A-1~A-13）+ 15 文档 P1 行固定标记 + 02 §10 交叉引用。

⚠️ **实施以 `ADR-X.20` D1~D4 为准**：本 improvement 的 In Scope 只覆盖 ADR 的 **Phase 1**；实施中若发现必须动 D5/D6/D7 的语义 ⇒ **停该 change 的剩余 task**，按 `plan_drift` 反馈回 planner，不得顺手改 ADR 决策。

## Acceptance

> **判据口径（metis 采纳 · 关键）**：
> ① **存在性类判据只作辅助**（A-1 的文件/类存在），**主判据是行为类**（异常类型 / 消息 / 触发时机 / 定位）。
> ② **所有 `git diff` 类判据必须钉基线**（A-11/A-12/A-13）—— ⛔ 禁用 `git diff HEAD`（提交后恒绿；仓内已钉死此教训，`test/test_cep_module_factory_seam.cc:39-45`）；照抄该文件的 `run_git` + fail-loud 范式（git 失败 ⇒ 抛异常 ⇒ 判红）。
> ③ **基线 commit 由 tasks.md 记录**，运行时读环境变量 `TLM_UNIT_BASELINE_COMMIT`（缺省取 `git merge-base origin/main HEAD`）。
> ④ **不得用恒真判据**（如「两个 TU 同名注册返回同一 id」在单链接单元下必然成立 ⇒ 无判别力）。

- [ ] **A-1**（ADR V-1 · **编译期证明为主**）：`include/core/tlm_unit.hh` 存在；测试内含 `static_assert(std::is_base_of_v<SimModule, TlmUnit>)` **且** `static_assert(!std::is_base_of_v<ChStreamModuleBase, TlmUnit>)`（**证明**无多继承菱形，而非 grep）；并定义 `struct TickOverrideProbe : TlmUnit { void tick() override {} };` —— **该文件编译通过即证 `tick()` 非 final**。辅助判据：`grep -n "class TlmUnit" include/core/tlm_unit.hh` 命中。
- [ ] **A-2**（ADR V-2 · **同断言组**）：`test/test_tlm_unit_kernel.cc` 中存在**一个共享断言函数**（如 `run_external_boundary_semantics(TlmUnit& unit, const char* unit_name)`），被**两个** `TEST_CASE`（壳包 ChStream 叶子 / Packet 直连）调用 —— ⛔ **不得**写成两套手写断言。断言组**必须共同满足**的可观测项：① 请求进入后 `on_tick()` 被调用**恰好一次**；② 出向响应**恰好 1 个**；③ 响应带 `TxnIdExt`，且 `root_tid == 请求的 root_tid`、`role == ROOT`；④ 响应 `payload` 的 `ProtoMetaExt.type_id` **与请求一致**。
- [ ] **A-3**（ADR V-3a · **分水岭 · 外部跳**）：**对端 Packet 单元**返回的响应 Packet **未带** `TxnIdExt` ⇒ 本单元 codec 在**该响应解码时**抛 `TlmUnitBoundaryError`，异常消息**含本单元名**（`REQUIRE_THROWS_WITH(..., Catch::Matchers::ContainsSubstring(unit_name))`）。⚠️ **不写**「ChStream 叶子响应不带 `TxnIdExt`」—— 那不是可制造状态（见 metis P0-1）。
- [ ] **A-4**（ADR V-3b · **分水岭 · 壳内跳**）：壳内 ChStream 跳使用 `CacheReqBundle`/`CacheRespBundle`（B-15 已带 `transaction_id`）；「缺 tid」定义为**哨兵值** `transaction_id == 0`（而请求 tid ≠ 0）⇒ 壳内 codec 抛 `TlmUnitBoundaryError`，消息含单元名。⛔ **不改任何 Bundle 结构体**。
- [ ] **A-5**（**fail-loud 契约化** · metis P0-3）：`TlmUnitBoundaryError` 的消息模板**固定**为 `"[TlmUnit:<name>] <what>"`；`<name>` 取单元名（`getName()`）；**「首个响应」= 每次响应解码的首次校验即抛**（⛔ 不缓存失败、不重试掩盖）。⚠️ **不经 `EventQueue::run()` 的调用路径**（B-8：`run()` 无 try/catch ⇒ 异常会穿出并留下半损坏队列）⇒ 测试**直接调用 codec**，并在 `design.md` 声明 `run()` 的异常传播行为（属 ADR Phase 4 议题）。
- [ ] **A-6**（**载体分立 + 纪律**）：`TxnIdExt{root_tid, role, flags}` 与 `ProtoMetaExt{type_id, flags, len}` **分立**两个 extension，落 `include/ext/`（依 `include/core/AGENTS.md:87`）；`include/ext/transaction_context_ext.hh` **零 diff**（保 ADR-X.8 §3 标识语义）；`role` 取值集合 = `{ROOT, CHILD, FRAGMENT}`（源码级：`enum class TxnRole : uint8_t` 三值枚举）。⚠️ **身份关系明文**（metis 歧义）：`TxnIdExt.root_tid` **独立于** `TransactionContextExt.transaction_id` 与 `Packet::stream_id`/`get_transaction_id()`（B-14）—— 本 change **不调用** `Packet::set_transaction_id()`（否则会写 `stream_id` 并自动建 `TransactionContextExt` ⇒ 违反「零 diff」纪律）。
- [ ] **A-7**（**注册表 · 判别力**）：`payload_type_registry` 定义**不在 header**（落 `src/core/payload_type_registry.cc`）；行为用例：① **幂等** —— 同名注册两次 ⇒ 返回**同一 id**；② **异名** ⇒ 返回**不同 id**（**排除**「恒返回 0」的退化实现 ⇒ 提供判别力）；③ 第 **257** 个注册 ⇒ **fail-loud**（`type_id` 上限 255）。⚠️ **不写**「两个 TU 同名返回同一 id」（B-17 静态库 ⇒ 恒真、无判别力）。⛔ **不禁止** header `inline` 函数内 static（仓内既有范式 `include/AGENTS.md:29,52` 的 `experiment_sink_registry()` 即如此，且是**跨 TU 唯一**）—— 但若采用该范式，须证明**静态初始化顺序安全**（见 A-8）。
- [ ] **A-8**（**静态初始化顺序 · metis P0-6**）：若注册表用**函数内 `static`**（Meyers singleton）⇒ 全局 `register_type` 调用（发生在 `main` 之前）**必须可见** —— 用例：两个 TU 的全局注册在 `main` 前完成后均可查到 ⇒ 证明是 Meyers singleton 而非 file-scope 全局（后者会 SIOF）。若用 file-scope 全局 ⇒ 须显式声明初始化顺序约束。⚠️ **与 A-7 的 ②（异名不同 id）联用**：二者合起来才排除「恒返回 0」与「SIOF」两种退化。
- [ ] **A-9**（**`payload_resize` · 口径二选一 · metis P1-8**）：**只做文档化顺序约束**（`payload_resize` **必须先于写数据**调用），**不改其行为** —— 与 ADR D4 原文一致。判据：`include/core/packet.hh` 的 `payload_resize` 处有显式注释写明该约束；**新增 1 个直接单测**证明「先 resize 再写 ⇒ 数据正确」。⚠️ **不要求**「增长后保留原数据」（那是行为变更，超出本 change）；⚠️ 登记事实：`payload_resize` 当前**零调用点**（B-7）⇒ 本单测是它的**首个**调用点。
- [ ] **A-10**（**extension 生命周期 · metis 边界发现**）：`PacketPool::acquire()` → attach `TxnIdExt` → `release()` → 再 `acquire()` ⇒ `get_extension<TxnIdExt>() == nullptr`（B-3：release 会 delete 全部 extension）⇒ **证明无跨 release 残留**；且 codec 对 `set_extension` 返回的**旧指针**做正确处理（B-13：调用方负责 delete）⇒ ASan 干净、无泄漏。⛔ **禁止**「把 extension / 入站 `Packet*` 存进跨拍结构」⇒ codec **入站即拷贝成 record**（B-2 的 UAF 面）。
- [ ] **A-11**（**`clone_for_split()` · 措辞修正**）：`Packet::clone_for_split()` 存在且为**新增的 deep-copy 入口**；用例断言：标量字段逐一相等、`payload` **深拷贝**（改源 buffer 不影响副本）、`TxnIdExt` 随之克隆。⚠️ **不写**「唯一拷贝入口」（既有手抄点 `coherent_xbar_tlm.cc:50-65` **不在本 change 内** ⇒ 「唯一」恒假）—— 既有手抄点迁移**登记 backlog**。
- [ ] **A-12**（**范围/冻结守卫 · 钉基线**）：判据用 `git diff --name-only "$BASELINE" -- <paths>`（`BASELINE` 取 `TLM_UNIT_BASELINE_COMMIT`，缺省 `git merge-base origin/main HEAD`），**⛔ 禁用 `git diff HEAD`**；照抄 `test/test_cep_module_factory_seam.cc` 的 `run_git` 范式（git 失败 ⇒ 抛异常 ⇒ 判红）。`<paths>` = `include/abi/cpptlm_emulator.h` + `include/tlm/gpu/pcie_endpoint_tlm.h` + `include/tlm/gpu/pcie_display_device.hh` + `include/bundles/pcie_bundles_tlm.hh`（**ADR-DGPU-08 §2.4 的 4 头冻结集**）⇒ **输出为空**。⚠️ `include/tlm/pcie/pcie_endpoint_ip.hh` **不是** §2.4 冻结集（它只被 Catch2 向量守着）⇒ 本 change 同样**零 diff**，但**措辞不称其为「冻结面」**（ADR D7 已如此定）。⚠️ **删除**初稿里的 `include/core/transaction_context_ext.hh`（**该路径不存在**，真源是 `include/ext/transaction_context_ext.hh`）。
- [ ] **A-13**（**范围纪律 · 钉基线**）：`git diff --name-only "$BASELINE" -- <paths>` 输出**不含**：`include/core/event_queue.hh`、`include/ext/transaction_context_ext.hh`、`include/tlm/pcie/pcie_endpoint_ip.hh`、4 个冻结头（⇒ 对 D5/D6/D7 语义零触碰）。⚠️ 同样禁用 `git diff HEAD`。⚠️ **删除**初稿里不存在的 `include/core/transaction_context_ext.hh` 路径。
- [ ] **A-14**（**构建面**）：`src/CMakeLists.txt` 的 `CORE_SOURCES`（`:8` 起）**显式列举** `core/payload_type_registry.cc`（⛔ 禁 GLOB）⇒ 判据 `grep -n "core/payload_type_registry.cc" src/CMakeLists.txt` 命中。⚠️ 新增测试源由 `test/CMakeLists.txt` 的 `file(GLOB TEST_SOURCES "test_*.cc")` **自动收录** ⇒ 无需改 `test/CMakeLists.txt`；⚠️ 但 `ctest` 按 **tag 显式注册** ⇒ 新 tag（如 `[tlm_unit]`）**不会**被 `ctest` 自动跑到 ⇒ 须在 `test/CMakeLists.txt` 的 ctest 表**显式注册**该 tag（判据：文件中出现该 tag 字符串）。
- [ ] **A-15**（**非回归 · 口径修正**）：`./build.sh && ./test.sh --mode off` 全绿；`[cep]` / `[pcie]` / `[dgpu_soc_timing]` 三标签全量无回归。⚠️ **删除**初稿的「新增类型经 `config_type_registration_check.sh`」—— `--list-types` 导出的是**模块类型**表（B-16），与 payload 注册表**无关** ⇒ 本 change 不新增 JSON 模块类型 ⇒ `--list-types` 输出**不变**（作为**无回归**断言）。
- [ ] **A-16**（**文档同步 · 落具体标记**）：`docs/architecture/15-tlm-unit-architecture.md` 的 **P1 行**加**固定文本**（含 change 名 + 日期），判据 `grep -n "P1 .*cpptlm-tlm-unit-kernel" docs/architecture/15-tlm-unit-architecture.md` 命中；⚠️ **同时纠正**该表当前把 P1 标 `✅` 的失真（`✅` 属「独立可回滚」列，**不是**「已实施」）。`docs/architecture/02-transaction-architecture.md` §10 交叉引用与实际实现一致；`bash scripts/test/docs_sync_check.sh --strict` + `python3 scripts/test/agents_md_lint.py --all --strict` 通过。
- [ ] **A-17**（**回滚面 · 措辞修正**）：本 change = **新头文件 + 新测试 + `packet.hh` 增量**（既有类**签名未删改**；`payload_resize` 仅加注释，**行为不变**）⇒ 最坏 revert S1~S4 全部 commit 即回到现状（ADR D8「PoC 只新增不替换」）。⚠️ 初稿「纯新增」与 `payload_resize` 语义修改自相矛盾 —— 本条已修正为「既有类签名未删改」。
- [ ] **A-18**（**边界情况 · metis 边界面**）：① **零子单元** ⇒ `on_tick()` 仍被调用**恰好一次**（⛔ 不因空集合早退）；② **嵌套 `TlmUnit`** ⇒ 递归 `tick()` 深度上限遵循 `SimModule::MAX_DEPTH = 8`（既有机制，`include/core/sim_module.hh:36`），**不新增**无界递归；③ **同名单元** ⇒ 错误消息的单元名取**装配路径**（`internal_path`）而非仅短名 ⇒ 定位不失效；④ **异常不经事件循环** ⇒ A-5 的 codec 失败路径**不被 `EventQueue::run()` 包裹**（B-8）。

## Capabilities

- MUST：本 change 引入的事务边界单元为 `TlmUnit`（既有 `SimModule` 派生类**尚未迁移**，见 ADR Phase 6）—— ⛔ **不得**表述为「唯一事务边界单元」（本 change 后不成立）。
- MUST：跨边界的事务身份**只**由 `TxnIdExt` 承载；载荷元数据**只**由 `ProtoMetaExt` 承载；两者分立。
- MUST：出向响应缺 `TxnIdExt` 或 `(root_tid, role)` 非法 ⇒ **首个响应解码即**抛 `TlmUnitBoundaryError`，消息含**单元名**（模板 `"[TlmUnit:<name>] <what>"`），**禁止**静默挂死。
- MUST：壳内 ChStream 跳**只**用 Bundle 字段承载身份（B-15）；「未设置」以**哨兵值 `transaction_id == 0`** 表达（⛔ Bundle 结构体**不改**）。
- MUST：`tick()` **非 final**，`TlmUnit` 自身子类可覆写（保留逃生门）。
- MUST：codec **入站即拷贝成 record**；⛔ 禁止跨 `PacketPool::release` 保存 extension 或入站 `Packet*`（B-2/B-3）。
- MUST NOT：修改 `ADR-DGPU-08` §2.4 的 4 个冻结头（`cpptlm_emulator.h` / `pcie_endpoint_tlm.h` / `pcie_display_device.hh` / `pcie_bundles_tlm.hh`）。
- MUST NOT：修改 `include/ext/transaction_context_ext.hh`（保 ADR-X.8 §3 标识语义）。
- MUST NOT：修改 `include/core/event_queue.hh` 的排序语义 / 泄漏行为（属 ADR Phase 4）。
- MUST NOT：复活 `TLMModule` 钩子或 `FragmentBuffer`（与 `ADR-X.19` 冲突）。
- MUST NOT：宣称「跨 `.so` 的 `type_id` 唯一」（静态库 per-DSO 副本，见 D4 退让条款）。
- MUST NOT：实现 `TransactionLedger` 聚合 / `TxnBoundary` / 时间层 tiebreak（本 change = Phase 1）。
- MUST NOT：新增 payload 级类型注册到 `--list-types`（那是**模块类型**通道，B-16）。

## Impact

- **代码**：新增 5 个头（`include/ext/` 2 + `include/core/` 3）+ 1 个 `.cc`；修改 `include/core/packet.hh`（新增 `clone_for_split()` + `payload_resize` 注释）；新增 1 个测试文件。
- **构建**：`src/CMakeLists.txt` 的 `CORE_SOURCES` 新增 1 行（`core/payload_type_registry.cc`）；`test/CMakeLists.txt` 的 ctest 表新增 1 个 tag 注册行。**根 `CMakeLists.txt` 零 diff**。
- **ABI**：`cpptlm_emulator.h` 与 4 个冻结头**零 diff** ⇒ 无 ABI 影响。`packet.hh` 的增量**不涉及**冻结面。
- **契约边界**：`type_id` 注册表在**同一链接单元**内唯一；**跨 DSO / `dlopen` 插件不保证唯一**（静态库 per-DSO 副本，B-17）—— 措辞不得写成「跨 `.so` 唯一」。当前无 config 使用 `plugin` 键（实测 `grep -rl '"plugin"' configs/ examples/` = 0）⇒ 影响面为零，但**措辞仍须保留退让声明**。
- **性能**：PoC 只新增扩展与 codec，**不**引入每跳账本查找（账本属 Phase 2）；`clone_for_split()` 是 deep copy，比现有多处手抄更安全但更贵（既有手抄点 `coherent_xbar_tlm.cc:50-65` **不在本 change 内** ⇒ 迁移另议，登记 backlog）。
- **文档**：真源 15（+ P1 行固定标记 + 纠正 `✅` 误标）+ 真源 02 §10 + ADR-X.20（实施状态回填走 `## Status Update`）。
- **风险**：低-中。纯新增为主；主要风险是 **codec 的 fail-loud 语义**在真实拓扑上误报（缓解：S2/S3 先用测试拓扑固化契约）；`payload_resize` **仅文档化不改行为** ⇒ 零回归面。

## metis 结论

> metis 1 轮（2026-12-02）· 6 节输出 · **18 条建议逐条处置如下**（P0×6 / P1×7 / P2×5）。
> ⚠️ 本轮 metis 指出初稿**多处判据恒真 / 恒绿 / 不可达** —— 全部核实成立并已修订（详见各条「✅ 已改」）。

| # | metis 建议 | 处置 |
|:--:|---|---|
| **P0-1** | A-3「ChStream 叶子响应不带 `TxnIdExt`」**不是可制造状态**（B-1/B-2 决定必然不带）⇒ 判据恒真/不可定向触发 | ✅ **已改 A-3**：触发面改为「**对端 Packet 单元**返回的响应 Packet 未带 `TxnIdExt`」；显式禁用旧措辞 |
| **P0-2** | A-4「Bundle 缺 tid」在 C++ 结构体里**不可表示**（字段无「缺席」）⇒ 须用哨兵值；且未指定用哪个 Bundle | ✅ **已改 A-4**：用 `CacheReqBundle`/`CacheRespBundle`（B-15 已带 `transaction_id`）+ 哨兵 `transaction_id == 0`；⛔ 不改 Bundle 结构体 |
| **P0-3** | fail-loud **无契约**（异常类型 / 消息模板 / 「首个」的作用域未定）；`EventQueue::run()` 无 try/catch ⇒ 抛异常会破坏队列 | ✅ **已改 A-5**：新增 `TlmUnitBoundaryError` + 固定消息模板 `"[TlmUnit:<name>] <what>"` + 「首次解码即抛，不缓存失败」+ **不经 `run()`** 的测试路径 |
| **P0-4** | A-11/A-14 的 `git diff --stat` **无基线** ⇒ 提交后**恒绿** = 没有守门（仓内 `test_cep_module_factory_seam.cc:39-45` 已钉死此教训） | ✅ **已改 A-12/A-13**：钉 `TLM_UNIT_BASELINE_COMMIT` 基线 + 照抄 `run_git` fail-loud 范式；⛔ 禁用 `git diff HEAD` |
| **P0-5** | A-6 的越界检查**类型上不可表达**（`uint8_t`/`uint16_t` 字段装不下 `>255`/`>65535`）⇒ 死代码；且与 Out of Scope 的 V-13 后置**矛盾** | ✅ **已改**：删除 A-6 的载荷容量越界条（随 V-13 后置）；容量判据改挂到**注册表第 257 个注册 fail-loud**（A-7 ③，`type_id` 确为 `uint8_t` ⇒ 可表达） |
| **P0-6** | A-7「两个 TU 同名注册返回同一 id」在**静态库单二进制**下**恒真**（B-17）⇒ 无判别力；且「禁 inline static」与仓内既有范式冲突（`ModuleFactory` / `experiment_sink_registry`）并引入 SIOF 风险 | ✅ **已改 A-7/A-8**：删掉恒真条；换成 **异名 ⇒ 不同 id**（排除「恒返回 0」退化）+ **第 257 个注册 fail-loud** + **静态初始化顺序**用例（证明 Meyers singleton 而非 file-scope 全局）；**不再禁止** header `inline` 函数内 static |
| **P1-7** | A-8 混了两种修法（文档顺序约束 vs 行为变更）；`payload_resize` **零调用点** | ✅ **已改 A-9**：**只文档化**顺序约束（与 ADR D4 原文一致），**不改行为**；新增 1 个直接单测（其**首个**调用点） |
| **P1-8** | A-10 的「新增类型经 `config_type_registration_check.sh`」**恒真** —— `--list-types` 是**模块类型**表（B-16），与 payload 注册表无关 | ✅ **已改 A-15**：改为「本 change 不新增 JSON 模块类型 ⇒ `--list-types` 输出**不变**」（无回归断言） |
| **P1-9** | A-12 的「状态可机读」在 15 文档**没有落点**（无状态列）；`✅` 列义 = 可回滚，不是已实施 | ✅ **已改 A-16**：P1 行加**固定文本** + grep 判据；**同时纠正**当前 `✅` 误标 |
| **P1-10** | 头文件落点违反 `include/core/AGENTS.md:87`（依赖 `tlm/` 层应放 `include/ext/`） | ✅ **已改 In Scope**：`txn_id_ext.hh` / `proto_meta_ext.hh` 落 `include/ext/` |
| **P1-11** | `type_registry` **命名撞车**（`ModuleFactory` 的类型注册表 + `--list-types`） | ✅ **已改**：改名 `payload_type_registry`（`include/core/payload_type_registry.{hh,cc}`） |
| **P1-12** | 缺构建/测试注册判据 | ✅ **已改 A-14**：`src/CMakeLists.txt` 的 `CORE_SOURCES` grep 判据 + **ctest tag 须显式注册**（GLOB 只收源不注册 tag） |
| **P1-13** | 缺 extension 生命周期判据（`set_extension` 旧指针责任、release 后无残留） | ✅ **已改 A-10**：acquire→attach→release→acquire 后 `get_extension == nullptr` + ASan 干净 + 「入站即拷贝」铁律 |
| **P2-14** | A-13「纯新增」与 `payload_resize` 语义修改**自相矛盾** | ✅ **已改 A-17**：「新头文件 + 新测试 + `packet.hh` 增量（既有类签名未删改）」 |
| **P2-15** | Capabilities「`TlmUnit` 是唯一事务边界单元」**恒假**（本 change 后不成立） | ✅ **已改**：改为「本 change 引入的事务边界单元为 `TlmUnit`（既有派生类尚未迁移，见 ADR Phase 6）」 |
| **P2-16** | In Scope 的「`sim_module.hh` 只读访问口」**不必要**（`getInternalFactory()` + `getAllInstances()` 已足够） | ✅ **已改**：从 In Scope **删除**该条（减少无谓 diff） |
| **P2-17** | 「`clone_for_split()` 作为**唯一**拷贝入口」**恒假**（既有手抄点不在本 change 内） | ✅ **已改 A-11**：改为「**新增的** deep-copy 入口」；既有手抄点迁移**登记 backlog** |
| **P2-18** | A-14 列了**不存在的路径** `include/core/transaction_context_ext.hh`；A-11 把 `pcie_endpoint_ip.hh` 叫「冻结面」与 ADR D7 相反 | ✅ **已改 A-12/A-13**：只留 `include/ext/transaction_context_ext.hh`；`pcie_endpoint_ip.hh` 改述为「Catch2 向量守卫，非 §2.4 冻结集」 |

⚠️ **metis 的隐藏意图**（「交付可签字的边界契约而非类本身」）**已采纳** ⇒ 新增「交付物锚点」段 + 判据口径段（①存在性只作辅助 ②git diff 须钉基线 ③基线来源 ④禁恒真判据）。
⚠️ **metis 的边界情况面**（零子单元 / 嵌套深度 / 同名单元 / 异常穿事件循环 / ChStream 秒回收 / `payload_resize` 边界 / extension 跨 release 失效）**已全部落成判据**：A-18（①②③④）+ A-10（extension 跨 release）+ A-9（`payload_resize` 边界）。
