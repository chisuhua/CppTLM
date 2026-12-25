# ADR-X 系列议题决策汇总

> **版本**: 9.1
> **日期**: 2026-12-25
> **状态**: 覆盖 `ADR-X.1` ~ `ADR-X.25` 共 **25 份**。⚠️ **本文件是给人看的索引；状态词以各 ADR 自身 `## Status` 段为唯一真源**（可机读导出：`python3 scripts/docs/gen_adr_index.py --json`）。
> **v9.0 → v9.1 变更**: ① 路径改名登记 `include/tlm/` → `include/tlm_legacy/`（`X.13` 实施行）；② 同步 ADR-GOV-01 分层修订策略（见 `docs/adr/README.md` §6.4）。  
> **v8.0 → v9.0 变更**: ① 补齐 **X.24**（ModuleGroup 装配域隔离）/ **X.25**（TlmUnit 通用基础设施）；② 校正 X.18/X.19/X.21/X.22/X.23/X.25 为 Accepted、移除「生产未接线」等过期状态描述；③ 刷新 TlmUnit 族推进现状（含 P5 与 hardening C1~C4）。  
> **关联**: 架构 v2.0, 交易处理架构 v1.0, 错误调试架构 v1.0, 复位检查点架构 v1.0, TGMS Phase 3+, ADR-X.9/X.10/X.11/X.12 v3.0/v2.0

---

## 📊 议题总览

图例：**✅ 已决/已落地** ｜ **🟢 Proposed**（已决未实施）｜ **📋 提案/待确认** ｜ **🟡 部分实施** ｜ ⚠️ = 已被取代（正文保留、效力让位）

| ADR | 议题 | 状态 | 被取代于 | 决策要点 |
|---|---|---|---|---|
| **X.1** | 事务追踪 ID 分配 | ✅ 已实施 ⚠️（已归档） | → **X.20** D2 | 上游分配 + 分层 ID ⇒ 身份载体已让位给 `TxnBlock` 唯一投影；2026-12-25 Tier 3 归档至 `docs-archived/adr/` |
| **X.2** | 错误处理策略 | ✅ 已确认 | — | 分层错误码 + TLM Extension + DebugTracker |
| **X.3** | 复位策略 | 📋 **待确认** | — | 层次化复位 + 可选快照。⚠️ reset 叙述与 X.20/代码不符 → 见 O-1 |
| **X.4** | 插件系统 | ✅ 已实施 | — | v2.0 静态链接 + v2.1 可选动态库。⚠️ 与 X.20 V-26「仅主 DSO 可分配 handle」相邻：`dlopen` 路径不共享注册表 |
| **X.5** | 构建系统 | ✅ 已实施 | — | CMake+Ninja + ccache + 本地 SystemC 桩 |
| **X.6** | TransactionContext 整合 | ✅ 已实施 ⚠️ | → **X.20** D2 | Extension 机制 + Packet 共存；身份四字段已退役（A-22①②） |
| **X.7** | 模块/框架职责划分 | ✅ 已实施 ⚠️（已归档） | → **X.20** D2 | 声明式虚方法 + 框架自动追踪；`g_sub_tid{20000}` 第二分配器已退役；2026-12-25 Tier 3 归档至 `docs-archived/adr/` |
| **X.8** | 细粒度分片处理 | ✅ 已确认 ⚠️ | → **X.20** D9（部分） | TLM 智能处理 + RTL 透传；事务级分片归 `sibling_*`，RTL 拍字段改名另立 change |
| **X.9** | Phase 3+ 端口类型系统 | ✅ 已实施 | — | nlohmann/json 序列化 + 端口索引定义 + 端口组 |
| **X.10** | Phase 3+ 参数框架 | 🟡 部分实施 | 部分 → **X.17** | 决策 4.6 已落地；4.5/5/6/7 未落地 |
| **X.11** | 配置继承与缺陷修复 | ✅ 已实施 | — | 深合并 + 层级拓扑 + Credit Flow 扩展 |
| **X.12** | Python 配置生成器 | 📋 提案 | — | Pydantic v2 + 可视化 + 版本管理 |
| **X.13** | tlm_stub 多 Extension 升级 | ✅ 已实施 | — | `tlm_array<T>` + 线程安全 API。⚠️ 与 X.20「唯一线上投影」**不冲突**（见 O-4） |
| **X.14** | `coherence_domains` 字段 stub 标记 | ✅ Accepted | — | `[STUB]` 警告 + 文档同步 |
| **X.15** | **SimModule 暴露端口的真实数据通路接入** | ✅ Accepted | — | 暴露端口 + `findInternalPath`；**决策 2b** = `isBound()` 防 `PortPair` 静默覆盖；**仅支持单层 exposed** |
| **X.16** | Router LOCAL 端口 terminal credit | ✅ Accepted | — | `has_credit(LOCAL,·)` 恒真 + 不扣减（等价无穷预算）+ stall 日志节流 |
| **X.17** | 模块参数「读取即声明」 | 🟡 部分实施 | — | 内联加载 + 消费即登记，不用宏 |
| **X.18** | **TlmUnit 转发与方向契约** | ✅ Accepted（2026-12-18） | — | `Packet::type` 承载方向 + 出向请求 codec 路径 + **出向响应打标** + `ShellOutstanding` 按配对通道分槽 + **V-25 判据形式收敛** |
| **X.19** | 移除 Legacy 基类 `TLMModule`（2026-12-16 A2 收窄：只删 `TLMModule` + `FragmentBuffer`，不抽自由函数/不保留 `g_sub_tid`；删除由 change `cpptlm-tlm-module-legacy-cleanup` 实施） | ✅ Accepted（2026-12-16；2026-12-24 用户裁决例外归档至 `docs-archived/adr/`） | — | 删除偏离实现、不否定能力；目标由 TlmUnit 体系承接 |
| **X.20** | **TlmUnit 事务层内核** | ✅ Accepted | —（**取代 X.1/6/7/8**） | 唯一真源 `TransactionTracker` + 唯一投影 `TxnBlock` + 三态水位 + 边界 codec。**P1~P5 与 V25 通用基础设施已实施**（残余见各 ADR SU） |
| **X.21** | **TlmUnit 外部 Packet 平面契约** | ✅ Accepted（2026-12-16） | — | 复用 `connections[]` + Step 5/6（⛔ 不新增 `packet_connections`）+ `TlmUnitPacketPort` + 平面守卫 D3/D3b + D7b 分流 + 所有权/背压 |
| **X.22** | **TlmUnit 装配面契约** | ✅ Accepted（2026-12-14） | — | 端口注册时机 / 装配后接线 / 连接引用分层；**B-9**（Step 6 `isBound()` 守卫登记）；方向属性语义以 2026-12-07 SU 为准 |
| **X.23** | **端口所有权与生命周期** | ✅ Accepted（2026-12-07） | — | `PortManager` 自持**自建端口**（双 vector：属主 `unique_ptr` + 只读视图）+ mirror 外部拥有 + 寿命边界 / teardown 不变量 |
| **X.24** | **ModuleGroup 装配域隔离与按 owner 归属** | ✅ Accepted（2026-12-14） | — | `AssemblyContext` 显式注入 + `(owner, generation)` 归属/按代清理；`unregisterInstance` 去 `delete` + `[[deprecated]]`；已知残留见 ADR SU |
| **X.25** | **TlmUnit 通用逻辑/IP 模块基础设施** | ✅ Accepted（2026-12-22） | — | 通用基类 + 多入/自发事务/多 outstanding 运行时 + 唯一递归端点解析器 + 根级全树环检测 + 蓝图基座（V25-1~V25-18 已实施） |

### ⚠️ 编号复用 = 本仓既有做法（非新发明）

| 编号 | 原占用者 | 现占用者 |
|---|---|---|
| **X.15** | `cpptlm-v3-dgpu-extract` → 已归档至 `docs-archived/adr/` | `simmodule-exposed-port-data-path` |
| **X.16** | `cpptlm-v05-redo` → 已归档至 `docs-archived/adr/` | `router-local-port-terminal-credit` |
| **X.18** | *BlueModule 计划占位（**从未签发 ADR**、计划文件已删除；2026-12-03 曾登记「永久保留」）* | `tlm-unit-forward-direction-contract`（2026-12-04 用户裁决解除保留；`ADR-X.20` SU 已登记） |

⇒ **引用纪律**：编号可复用 ⇒ 跨文档 / 跨会话引用 SHALL 以**文件名**为准，⛔ 不以裸编号「X.15」为准。本文件 v6.0 把 X.15 记成 `cpptlm-v3-dgpu-extract` 正是该陷阱的实例（旧条目移入 §历史条目）。

### 已知不一致（本轮审查发现，均未在本轮修）

| # | 不一致 | 处置建议 |
|---|---|---|
| **O-1** | `ADR-X.3-reset-strategy.md:330` 称 reset 会调 `TransactionTracker::instance().clear_all()` —— ⚠️ 该方法属 **`DebugTracker`**（`include/framework/debug_tracker.hh:254`）；`TransactionTracker` 实为 **`reset_for_testing_or_fail()`**（`include/framework/transaction_tracker.hh:304`，账本非空 ⇒ fail-loud，per X.20 A-24③(a)）⇒ X.3 叙述与 **X.20 裁定 + 代码现状双重不符** | X.3 是 **📋 待确认**（非已签发）⇒ 正文不受不可变纪律保护，**可直接修**；宜由 X.3 接手人一并校订 |
| **O-2** | 索引器 `scripts/docs/gen_adr_index.py` 的 `VOCAB` 为**封闭 9 项、无 Superseded 态** ⇒ X.1/6/7/8 被取代后索引仍显示「✅ 已实施/已确认」⇒ **对读者误导**。⚠️ 但四者的 `## Status Update` 其实**已正确登记取代关系**（本轮实测确认） | 属治理层、影响全仓 70 份 ADR ⇒ 单开 improvement。本表已先用「被取代于」列 + ⚠️ 做**文档级缓解** |
| **O-3** | ~~X.18 / X.19 / X.21 同为 🟢 Proposed ⇒ TlmUnit「事务内核之外的一切」目前无一份 Accepted~~ **已关闭（2026-12-22）**：X.18 / X.19 / X.21 / X.22 / X.23 / X.24 / X.25 均已 Accepted（见各 ADR `## Status`） | 无需处置（历史记录保留） |
| **O-4** | X.13（多 extension 共存）与 X.20（唯一线上投影）表面冲突，实为**不同命题**：X.20 裁「**身份**只有一个载体」，非「payload 只能挂一个 extension」。✅ 实测可并存：`ErrorContextExt` 与 `TxnBlockExt` 同时活跃（`include/ext/error_context_ext.hh:180,198`），且 `replace_txn_block` 的 `delete p.set_extension(ext)` 按 SystemC 语义**只回收同类型旧指针** | ⛔ 不需修；**防误读登记**（后续若有人据 X.20 删多 extension 支持即违反 X.13） |

---
## ✅ 已确认议题详情

### ADR-X.1: 事务追踪 ID 分配

**决策**: 上游分配 + 分层 ID

```cpp
// Initiator 模块分配 ID
req.transaction_id = (node_id << 32) | (local_counter++ & 0xFFFFFFFF);
```

**理由**:
- 简单，无需协调
- 支持多 Initiator 并发
- 与 AXI/CHI 协议一致

**文档**: `ADR-X.6-transaction-integration.md`

---

### ADR-X.2: 错误处理策略

**决策**: 分层错误码 + TLM Extension + DebugTracker

| 问题 | 决策 |
|------|------|
| Q1: 错误分类 | 分层（传输/资源/一致性/协议/安全/性能） |
| Q2: Extension 设计 | 多 Extension（ErrorContext + DebugTrace） |
| Q3: 追踪方式 | 内存索引 + 查询接口（非 CSV） |
| Q4: 回放支持 | replay_transaction / replay_address_history |
| Q5: 与交易整合 | 共享 DebugTracker 框架 |

**核心架构**:
```
ErrorContextExt (错误上下文)
DebugTraceExt (调试追踪)
TransactionContextExt (交易上下文)
    ↓
DebugTracker (统一追踪器)
    - 错误记录（按 transaction_id 索引）
    - 状态快照（按地址索引）
    - 查询/回放接口
```

**文档**: `ADR-X.2-error-handling.md`, `02-architecture/03-error-debug-architecture.md`

---

### ADR-X.3: 复位策略

**决策**: 层次化复位 + 可选快照（分阶段实施）

| 问题 | 决策 |
|------|------|
| Q1: 复位粒度 | 层次化（父→子） |
| Q2: 复位时机 | 全部支持（仿真前/异常后/手动） |
| Q3: 状态保存 | 可选快照（JSON 格式） |
| Q4: 与交易整合 | 可配置（保留/清除） |
| Q5: 与错误整合 | 可配置（保留用于调试） |

**分阶段实施**:
- **v2.0**: 轻量级复位（`reset()` 接口）
- **v2.1**: 状态快照（JSON 格式，多配置对比）
- **v2.2**: 完整检查点（事件队列持久化）

**文档**: `ADR-X.3-reset-strategy.md`, `02-architecture/04-reset-checkpoint-architecture.md`

---

### ADR-X.4: 插件系统

**决策**: v2.0 静态链接 + v2.1 可选动态库

| 问题 | 决策 |
|------|------|
| Q1: v2.0 是否需要插件？ | 不需要（静态链接） |
| Q2: v2.1 是否添加动态库？ | 可选（按需实现） |
| Q3: 插件接口复杂度？ | 中等 |
| Q4: 第三方 IP 需求？ | 未来（v2.1） |
| Q5: 实施时机？ | v2.1 |

**v2.0 实现**:
```cpp
REGISTER_MODULE(cache_v2, CacheV2)
SimObject* module = ModuleRegistry::instance().create_module(type, name);
```

**文档**: `ADR-X.4-plugin-system.md`

---

### ADR-X.5: 构建系统

**决策**: CMake+Ninja + ccache + TLM stub（USE_SYSTEMC option 已删除）

| 问题 | 决策 |
|------|------|
| Q1: 构建工具？ | CMake + Ninja |
| Q2: ccache 支持？ | 自动检测并启用 |
| Q3: SystemC 支持？ | (历史决策) Phase 3a/3b 已删除 USE_SYSTEMC option |
| Q4: SystemC 来源？ | (历史决策) external/systemc/ 已删除 |
| Q5: 测试框架？ | Catch2 |
| Q6: 依赖管理？ | FetchContent |
| Q7: CI/CD? | GitHub Actions |

**构建命令**:
```bash
# 标准构建（自动使用 ccache）
./scripts/build.sh

# 运行测试
./scripts/test.sh

# 查看 ccache 统计
ccache -s
```

**文档**: `ADR-X.5-build-system.md`

---

### ADR-X.6: TransactionContext 整合

**决策**: Extension 机制 + Packet 共存

```
Packet::stream_id ←→ TransactionContextExt::transaction_id（同步）
```

**理由**:
- 复用现有机制
- 向后兼容
- 模块层简化（只调用 get/set_transaction_id()）

**文档**: `ADR-X.6-transaction-integration.md`

---

### ADR-X.7: 模块/框架职责划分

**决策**: 声明式虚方法 + 框架自动追踪

**三种模块类型**:
| 类型 | 重写方法 | action | 示例 |
|------|---------|--------|------|
| 透传型 | `onTransactionHop()` | PASSTHROUGH | Crossbar |
| 转换型 | `createSubTransaction()` | TRANSFORM | Cache |
| 终止型 | `onTransactionEnd()` | TERMINATE | Memory |

**文档**: `../docs-archived/adr/ADR-X.7-transaction-handling.md`（已归档）

---

### ADR-X.8: 细粒度分片处理

**决策**: TLM 智能处理 + RTL 简单透传

| 特性 | TLM 模块 | RTL 模块 |
|------|---------|---------|
| 分片识别 | ✅ parent_id + fragment_id | ❌ 不感知 |
| 分片重组 | ✅ 目的模块可重组 | ❌ 不支持 |
| 交易追踪 | ✅ 可记录 trace_log | ❌ 透传 |

**分片标识**:
```cpp
struct TransactionContextExt {
    uint64_t transaction_id;   // 分片 ID
    uint64_t parent_id;        // 父交易 ID（所有分片共享）
    uint8_t  fragment_id;      // 分片序号
    uint8_t  fragment_total;   // 总分片数
};
```

**文档**: `ADR-X.8-fragment-handling.md`

---

## 📁 文档位置

| 文档 | 位置 |
|------|------|
| 架构 v2.0 | `../archive/architecture/01-hybrid-architecture-v2-archived-2026-10.md` (v2.0, 2026-10-19 归档, supersede by v2.1.10) |
| 交易处理架构 | `02-architecture/02-transaction-architecture.md` |
| 错误调试架构 | `02-architecture/03-error-debug-architecture.md` |
| 复位检查点架构 | `02-architecture/04-reset-checkpoint-architecture.md` |
| ADR-X.2 错误处理 | `ADR-X.2-error-handling.md` |
| ADR-X.3 复位策略 | `ADR-X.3-reset-strategy.md` |
| ADR-X.4 插件系统 | `ADR-X.4-plugin-system.md` |
| ADR-X.5 构建系统 | `ADR-X.5-build-system.md` |
| ADR-X.6 交易整合 | `ADR-X.6-transaction-integration.md` |
| ADR-X.7 交易处理 | `../docs-archived/adr/ADR-X.7-transaction-handling.md`（已归档） |
| ADR-X.8 分片处理 | `ADR-X.8-fragment-handling.md` |
| 本汇总 | `ADR-X-SUMMARY.md` |

---

## 📊 架构文档结构

```
docs/architecture/
├── 01-hybrid-architecture-v2.md         # 架构 v2.0 ✅ (2026-10-19 归档至 archive/, supersede by v2.1.10)
├── 02-transaction-architecture.md       # 交易处理架构 ✅
├── 03-error-debug-architecture.md       # 错误调试架构 ✅
├── 04-reset-checkpoint-architecture.md  # 复位检查点架构 ✅
└── examples/                            # 示例代码
    ├── bundles/
    ├── tlm/
    ├── rtl/
    └── framework/

docs/adr/
├── README.md                            # ADR 索引 ✅
├── ADR-P1-TEMPLATE.md                   # P1 级议题 ✅
├── ADR-X-SUMMARY.md                     # X 系列汇总 ✅
├── ADR-X.2-error-handling.md            # 错误处理 ✅
├── ADR-X.3-reset-strategy.md            # 复位策略 ✅
├── ADR-X.4-plugin-system.md             # 插件系统 ✅
├── ADR-X.5-build-system.md              # 构建系统 ✅
├── ADR-X.6-transaction-integration.md   # 交易整合 ✅
├── ../docs-archived/adr/ADR-X.7-transaction-handling.md  # 交易处理（已归档）
└── ADR-X.8-fragment-handling.md         # 分片处理 ✅
```

---

## 🎯 核心架构决策汇总

### 交易处理架构

| 决策 | 方案 |
|------|------|
| ID 分配 | 上游分配 + 分层 ID |
| 分片标识 | parent_id + fragment_id |
| 模块职责 | TLM 智能 + RTL 透传 |
| 追踪方式 | TransactionTracker 单例 |
| 粒度配置 | 粗/细可配置 |

### 错误处理架构

| 决策 | 方案 |
|------|------|
| 错误分类 | 分层（传输/资源/一致性/协议/安全/性能） |
| Extension | ErrorContext + DebugTrace |
| 追踪器 | DebugTracker 内存索引 |
| 回放支持 | replay_transaction / replay_address |
| 与交易整合 | 共享框架 |

### 复位与检查点架构

| 决策 | 方案 |
|------|------|
| 复位粒度 | 层次化（父→子） |
| 快照格式 | JSON（人类可读） |
| 实施策略 | 分阶段（v2.0→v2.1→v2.2） |
| 与交易整合 | 可配置保留/清除 |

### 插件系统

| 决策 | 方案 |
|------|------|
| v2.0 | 静态链接（ModuleRegistry） |
| v2.1 | 可选动态库（按需实现） |
| 模块注册 | 编译时注册 + 配置创建 |

### 构建系统

| 决策 | 方案 |
|------|------|
| 构建工具 | CMake 3.16+ + Ninja |
| 编译加速 | ccache 自动检测 |
| SystemC | 可选启用 + 本地头文件 |
| 测试框架 | Catch2 |
| 依赖管理 | FetchContent |
| CI/CD | GitHub Actions |

---

### ADR-X.9: Phase 3+ 端口类型系统

**决策**: nlohmann/json 结构体序列化 + 端口索引定义 + 端口组支持

| 问题 | 决策 |
|------|------|
| 端口规格声明方式 | nlohmann/json 结构体序列化（PortSpec struct + JSON 宏） |
| 端口索引定义 | 端口索引是端口类型的物理实现，提供 Python API 枚举（RouterPort/NICPort） |
| 兼容性检查 | 三层矩阵：方向 → Bundle 匹配 → 宽度 |
| 别名解析位置 | parsePortSpec() 中集中解析 |
| 连接规则 | INITIATOR→TARGET, BI_DIRECTIONAL↔任意, PE→NETWORK(仅 NICTLM) |
| 弃用命名格式 | .E_out, .NORTH 等标记为 DEPRECATED，Phase 4 移除 |
| 端口组支持 | 端口组是逻辑端口容器，组内端口共享 BundleType 和连接策略 |

**文档**: `ADR-X.9-port-type-system.md` (v3.0)

---

### ADR-X.10: Phase 3+ 参数框架

**决策**: nlohmann/json 结构体序列化 + 双重验证 + ParamRule 统一验证

| 问题 | 决策 |
|------|------|
| 参数规则声明 | nlohmann/json 结构体序列化（ParamRule struct + JSON 宏） |
| 推导表达式格式 | 字符串三元表达式: "(cond) ? v1 : v2" |
| 验证机制 | 双重验证：Pydantic（生成时验证）+ ModuleFactory（运行时验证） |
| ParamRule 验证 | 统一验证逻辑，避免重复实现 |
| 异常处理 | set_config() 验证失败时抛出 ParamValidationError 异常 |
| 类型转换 | latency/latency 单位解析, address 支持 0x/MB/GB |

**文档**: `ADR-X.10-parameter-framework.md` (v3.0)

---

### ADR-X.11: 配置继承与缺陷修复策略

**决策**: 深合并语义 + 延迟绑定 + 两阶段去重 + 层级拓扑 + Credit Flow 扩展

| 问题 | 决策 |
|------|------|
| extends 合并策略 | modules 按名深合并, connections 追加, groups 按名合并 |
| 循环引用保护 | depth > 10 检查（简单有效） |
| ModuleGroup 绑定 | resolve() 时延迟绑定（支持任意注册顺序） |
| DEF-03 修复范围 | 仅限定 RouterTLM（未来新类型需更新） |
| DEF-04 处理策略 | all_digits 检查 + WARNING 日志（Phase 3.2 改进） |
| DEF-02 去重 | 两阶段：Step 5 ConnectionResolver + Step 6 PortPair 创建前 |
| CFG-08 验证器 | validateConfig() 函数，快速失败模式 |
| **决策 8: 层级拓扑** | 子网络独立编号，ConfigBuilder 支持 add_subnetwork() |
| **决策 9: Credit Flow** | credit_capacity 自动计算，credit_return_latency = latency × 2 |

**文档**: `ADR-X.11-config-inheritance-and-fixes.md` (v3.0)

---

### ADR-X.12: Python 配置生成器

**决策**: Pydantic v2 + 类型安全 API + 可视化集成 + 版本管理 + 验证器集成

| 问题 | 决策 |
|------|------|
| Python 框架选择 | Pydantic v2 (验证 + JSON Schema 生成) |
| API 层次 | 3 层：枚举类型 → Pydantic Models → ConfigBuilder |
| 与 topology_generator 集成 | TopologyAdapter 封装复用 |
| 最低 Python 版本 | Python 3.10+ (Pydantic v2 要求) |
| 用户工作流 | ConfigBuilder → ModuleSpec/ConnectionSpec → JSON |
| **决策 4.5: 可视化集成** | ConfigSchema 包含可视化元数据，PortSpec 增加 layout_hint |
| **决策 5: 版本管理** | SemVer 规范，ConfigMetadata 包含版本和变更日志 |
| **决策 6: 技术栈** | pyproject.toml 声明依赖，Pydantic v2 约束 |
| **决策 7: 验证器集成** | topology_validator.py 整合为 cpptlm_config.validator，两阶段验证 |
| **决策 8: 端口组** | ConfigBuilder 提供 add_port_group() 方法 |

**核心 API**:
```python
builder = ConfigBuilder(name="mesh_2x2")
builder.add_module(ModuleSpec(name="cpu0", type=ModuleType.CPU_TLM))
builder.add_connection(ConnectionSpec(src="cpu0", dst="ni0.0"))
config = builder.build()
config.save("configs/mesh_2x2.json")
```

**文档**: `ADR-X.12-python-config-generator.md` (v2.0)

---

### ADR-X.13: tlm_stub 多 Extension 升级

**决策**: 升级 stub 至 Accellera SystemC TLM 2.0 标准实现 — `tlm_array<tlm_extension_base*>` 替代单指针 + `tlm_extension_registry` Meyers-singleton + thread-safe `set/get/clear/release_extension<T>()` + `set_extension` 返回旧指针（**调用方负责 delete**，匹配 SystemC 2.0 语义）

**理由**: 原单指针 `set_extension<T>()` 静默 delete 前一个扩展，导致 `modules_v2.hh:79` 错误路径 `set_error_code()` 静默删除上游 `TransactionContextExt`，与 ADR-X.2 设计意图冲突

**实施**: `include/tlm_legacy/tlm_stub.hh` 94 → 283 行 + 5 个原子 commit (1a~1.5) + 12 个 multi_ext 测试

**文档**: `ADR-X.13-stub-multi-extension.md`

---

### ADR-X.14: `coherence_domains` 字段 stub 标记

**决策**: `coherence_domains` JSON 字段标记为 stub — `src/core/topology_parser.cc:106-111` 加 `DPRINTF(PARSER, "[STUB] ...")` 日志 + 文档同步 (`configs/AGENTS.md` + `02-transaction-architecture.md`)

**理由**: 字段被解析但完全未使用（`parse_hierarchy_tree_with_validation` 的 `coherence_json` 参数未消费），4 个 APU configs 声明 MESI/MOESI_AMD_6_STATE 协议但零运行时效果，会误导用户

**实施**: 0 行代码删除，仅加日志；现有 configs 继续运行

**文档**: `ADR-X.14-coherence-domains-stub.md`

---

### ADR-X.15: SimModule 暴露端口的真实数据通路接入（**现行** · ✅ Accepted）

- **决策**：SimModule 经 @outputs[]@/@inputs[]@ 声明暴露端口 + @ExposedPortConfig@（JSON 键 @internal@/@external@）+ @findInternalPath@ 跨层解析，把内部子模块端口接成真实数据通路；@SimplePort::isBound()@ 用于**防 @PortPair@ 静默覆盖**（决策 2b）。
- **⛔ 硬边界**：**仅支持单层 exposed**（内部路径直指同层子模块端口）；**嵌套容器暴露一律硬错误**。⇒ 这是 doc16 §3.3「孙层再暴露无已批准路径」的机制根因。
- **文档**: @ADR-X.15-simmodule-exposed-port-data-path.md@
- ⚠️ **与旧 X.15 无关**：本编号曾属 @cpptlm-v3-dgpu-extract@（已归档 @docs-archived/adr/@，见下一节 §历史条目）。

---

### ADR-X.15（历史条目）: cpptlm-v3-dgpu-extract (角色反转 + BREAKING bump + 11 项物理删除)

> ⚠️ **该 ADR 已不在 @docs/adr/@**，编号 @X.15@ 已被上节重新占用。以下为**历史指认**（原文件见 @docs-archived/adr/ADR-X.15-cpptlm-v3-dgpu-extract.md@），⛔ 不得再作为现行决策引用。

**决策**: 4 个核心决策
- **D1 角色反转**: CppTLM 从"桥接层"转变为"被驱动 dGPU 板卡"（PCIe 设备语义：CFG + BAR0 MMIO + Doorbell SQ tail + CQ）
- **D2 v3.0.0 BREAKING bump**: CMakeLists 2.1.0 → 3.0.0；新建 `include/cpptlm_version.h`
- **D3 CPPTLMBRIDGE_VERSION 永久冻结于 2**: 任何解冻触发 HSK-7（per `PTX-EMU@ccd34155:include/cudart/AGENTS.md` "CPPTLMBRIDGE_VERSION bump 治理"）
- **D4 11 项物理删除**: HSK-6 §2.1 表 1-11（MemoryBridge / IPtxEmuDriver / DriverWrapper / 4 全局/ABI 入口 / shim / 4 vendored cudart 头）

**理由**: UsrLinuxEmu ADR-076 v1 模式违反 ADR-036 three-way separation；CppTLM 物理上回归纯设备仿真（对齐 gem5 full-system GPU 工业惯例）

**P0-1 门禁已完成** (commit `fa2b3ec`): G-D4 17 条 static_assert 迁至 `include/cudart/abi_guards.h` (16 from `cpptlm_bridge.h:243-306` + 1 from `ptx_emu_driver.hh:27`)；双重验证（`grep -c` + 反向故意失败 + 全部测试 846 PASS）

**实施路线**: 9 周 P0-P4 (W1-W9)
- P0 (W1): G-D4 迁 ✅ + Mode A 冻结（待）
- P1 双轨 (W1-3): PtxEmuSubmodule + DGpuBar/Doorbell/SQ/CQ + CompletionRing
- P2 收敛 (W4-6): ISmExecutor 汇合 + E2E
- P3 重构 (W6-8): KernelLaunchTLM + dual-rail E2E (5 类 microbenchmark, ±15% tolerance)
- P4 物理删除 (W8-9): 11 项 + v3.0.0 + 808 测试 baseline + tag

**文档**: `ADR-X.15-cpptlm-v3-dgpu-extract.md`

---

**维护**: DevMate  
**版本**: v7.0 (2026-08-18 增 X.13/X.14/X.15)

---

### ADR-X.16: Router LOCAL 端口 terminal credit（✅ Accepted）

- **决策**：`has_credit(LOCAL, vc)` 恒返回真、`consume_credit(LOCAL, vc)` 不扣减（等价于 LOCAL 的 credit 预算为无穷）+ `note_credit_stall` 诊断日志按 `(port, vc)` 每 16 cycles 节流。
- **与 X.18 的关系**：X.18 **D8** 明文「`TlmUnit` 边界上 `send` 返 false **只**表示不可投递」⇒ 本仓信用耗尽的正确表达是**排队 + stall 观测**（`src/tlm/router_tlm.cc:510-520`），⛔ 不是 `send` 返 false。⚠️ 但 `include/ext/credit_stream.hh:16-23` 存在**以 false 表示信用耗尽**的另一套语义 ⇒ 见 X.18 D8/V-19。
- **文档**: `ADR-X.16-router-local-port-terminal-credit.md`（⚠️ 编号曾属 `cpptlm-v05-redo`，已归档）

---

## 🧩 TlmUnit 事务层族（2026-12 新增 · 跨 ADR-X.18/20/21/22/23/25 + 相邻 X.19/X.24 + 真源 15/16/19/20）

| 层 | 载体 | 内容 | 状态 |
|---|---|---|---|
| **决策** | `ADR-X.20` | 事务内核：唯一真源 `TransactionTracker` + 唯一投影 `TxnBlock`（8 字段）+ 三态水位 + 边界 codec + I1~I5 不变式 | ✅ Accepted · **P1~P5 与通用基础设施已实施**（残余限制见各 change/ADR SU） |
| **决策** | `ADR-X.21` | 外部 **Packet 平面**契约：复用 `connections[]` + Step 5/6（⛔ 不新增 `packet_connections`）+ `TlmUnitPacketPort` = `MasterPort`/`SlavePort` 薄子类 + 失败路径 D3 / 成功路径 D3b 双侧守卫 + D7b Step 7c 分流 + D5 所有权 / D6 发送失败 | ✅ Accepted（2026-12-16 user Accept）· 装配面已实施；判据 11/11 已勾；D2 `payload_type` 由 M5+M4 落地；PPR-18 已闭环（`684feea6`）；残余限制/已接受债务见 ADR 2026-12-16 SU |
| **决策** | `ADR-X.22` | **装配面**契约：端口注册时机 / 装配后接线 / 连接引用分层；**B-9**（Step 6 通用路径 `isBound()` 守卫登记）；方向属性语义以 2026-12-07 SU 为准（去掉「唯一 `PortPair`」全称依赖） | ✅ Accepted（2026-12-14）· 装配面/端口/在线接线已实施并归档（json-assembly / v22-closeout / b7-ambiguity 等） |
| **决策** | `ADR-X.23` | **端口所有权与生命周期**：`PortManager` 自持**自建端口**（属主 `unique_ptr` + 只读视图双 vector）+ `mirrorExisting*` 外部拥有 + 寿命边界 / teardown 不变量（6 条） | ✅ Accepted（2026-12-07）· C1 `cpptlm-port-manager-ownership-lifetime` 已归档（V23 9/9） |
| **决策** | `ADR-X.18` | **转发与方向**契约：方向由 `Packet::type` 承载（⛔ 不给 `TxnBlock` 加字段）+ D2 边界双向校验方向 + D3 出向请求路径 + **D3b 出向响应打标** + D4 按配对通道分槽（**回声驱动选腿**）+ D5 收敛 V-25 判据形式 + D6 转发者身份禁令 + D8 `send` false 语义收窄 | ✅ Accepted（2026-12-18）· 判据 20/20 已勾；D2/D3/D3b/D5 已由 PoC 实施；残余限制见 ADR 2026-12-18 SU |
| **决策** | `ADR-X.19` | 移除 Legacy 基类 `TLMModule`（A2 收窄：删 `TLMModule` + `FragmentBuffer`，不抽自由函数/不保留 `g_sub_tid`；删除由 change `cpptlm-tlm-module-legacy-cleanup` 实施并归档）；目标由 TlmUnit 体系承接 | ✅ Accepted（2026-12-16；2026-12-24 用户裁决例外归档至 `docs-archived/adr/`） |
| **决策** | `ADR-X.24` | `ModuleGroup` 装配域隔离与按 owner 归属：显式注入 `AssemblyContext` + `(owner, generation)` 清理；`unregisterInstance` 去 `delete` | ✅ Accepted（2026-12-14）· 已实施（D1/D2/D4/D5 + D3）；已知残留见 ADR SU |
| **决策** | `ADR-X.25` | TlmUnit 通用逻辑/IP 模块基础设施：通用基类 + 端口模式声明 + 多入/自发事务/多 outstanding 运行时 + 唯一递归端点解析器 + 根级全树环检测 + 蓝图基座 | ✅ Accepted（2026-12-22）· 6 change 已归档；V25-1~V25-18 已实施（doc20 §8） |
| **真源 1** | `docs/architecture/15-tlm-unit-architecture.md` | 事务层架构（四层 / §3.2 三形态叶子 A·B·C / §4.3 关联流程**已扩为七步** / §7 阶段 P0~P6 / §8 开放项） | 🟡 P1 契约层与通用基础设施已实施；P1.5~P5 已归档；P6 规划中 |
| **真源 1** | `docs/architecture/16-tlm-unit-subtopology-system-design.md` | 业务系统拓扑构建（双端口平面 / 蓝图契约 / 实例级端口数 / Packet 装配） | 🟡 **部分实施**：D1/D3-α/D4/D5/P5 已归档（V16 判据 8/8）；D2 与 G3 `payload_type`（M5）已落地；余 D3-β / D6 / P6 未实施 |
| **验证方案** | `docs/archive/architecture/17-tlm-unit-poc-verification-archived-2026-12.md` | **PoC 验证方案**（2026-12-24 归档）：3 单元 tick 驱动拓扑（发起→透传→接收）判据集 P-0~P-6（**47 条**；2026-12-09 收录 `P-6.2a`/`P-6.2b` 后，此前 45）+ `src/poc/` 落点裁决 + gem5 范式提取 + 业务测试「四维分层 / 打标 / 入库清单 / 对账闸」退役流水线（⛔ 不删除） | 🟢 **PoC 已归档**（2026-12-05；P-3 ASan 面已由 2026-12-20 Debug+ASan 全量实跑覆盖；载体文档于 2026-12-24 随 change `cpptlm-tlm-unit-retire-poc` 退役移入 `docs/archive/architecture/` —— 保留全文以维持 `ADR-X.18` 的判据来源可追溯） |
| **验证方案** | `docs/architecture/19-tlm-unit-leaf-shell-pilot-design.md` · `docs/architecture/20-tlm-unit-design-container-infrastructure.md` | P5 叶子壳化试点设计（V-P5 8/8）· TlmUnit 通用基础设施契约（V25-1~V25-18） | ✅ 均已实施并归档（2026-12-20） |

### 该族的依赖与推进现状

`方向：真源/决策 → 验证方案 → change 立项 → 实施`；**截至 2026-12-22 已推进到实施完成阶段**：TlmUnit 族 31 个 change 已归档，最近批次 = 通用基础设施 6 change（general-resolver / root-cycle-detection / txn-runtime / blueprint-base / typical-modules / e2e-scenarios）+ p5-leaf-shell-pilot + hardening C1~C4（reset / port-helper / consistency / spec-doc-hygiene）。

1. ✅ **P1 已闭环**：`cpptlm-tlm-unit-kernel` 已归档（2026-12-03，A-1~A-31 31/31 PASS）；形态是**单单元 loopback**（doc17 §1 的 E-1~E-5）。
2. 🟢 **PoC 已闭环**：`cpptlm-tlm-unit-poc` 已归档（2026-12-05，`[tlm_unit][poc]` **22 cases / 174 assertions** 绿（2026-12-05 复测口径；⛔ 不固化计数，以实跑为准）；P-3.1/3.2/3.4 的 ASan 面现已由 2026-12-20 Debug+ASan 全量实跑覆盖（见 doc17 2026-12-22 注））⇒ X.18 的 **V-5~V-10 / V-8b / V-18 / V-19 已有直接用例**（`test/test_tlm_unit_poc_topology.cc` 的 `AC-X18-V*` 锚点），回填见 X.18 2026-12-07 SU。
3. ✅ **X.21 装配面 D1/D3/D3b/D4/D5/D6/D7/D7b 已实施**：`cpptlm-tlm-unit-subtopology` 已归档（2026-12-05，AC-1~AC-14 PASS，**AC-6 附 worktree 环境例外**）⇒ `TlmUnitPacketPort` / 装配守卫 / 环检测**均已落码**；D2 `payload_type` 边界校验已由 M5+M4 落地、V-3f 混合形态用例已于 2026-12-15 补齐、判据 11/11 全勾（2026-12-16 user 显式 Accept → **Accepted**；残余限制见其 2026-12-16 SU）。
4. ✅ **core-consolidation 已归档**（2026-12-06，M1~M3：外部 Packet 端口唯一化 + `PacketReleaseGuard` 下沉 + 壳端口下沉）；M4 边界单入口 / M5 `payload_type` 均已落地，M6 小债按 2026-12-18 裁决显式接受。
5. ✅ **json-assembly 已归档**（2026-12-10，14/14 AC PASS）⇒ X.22 的 D2/D3b/D5 已落地；后续 P5 叶子壳化试点（2026-12-20，8/8 AC PASS）与通用基础设施 6 change（2026-12-20 归档）完成。
6. **推进顺序（2026-12-07 修订，现已全部执行）**：C1（CI ASan 绿门）→ C2 / B-9 并行 → json-assembly（C2 之后）→ legacy-cleanup。⚠️ **串行 / 去重条件**：json-assembly 与 B-9 **同改 Step 6** ⇒ 二者**串行**；⚠️ **B-9 先行不覆盖 D3b** —— B-9 只是 Step 6 两端 `isBound()` 守卫，**不具备 D3b 要求的「绑定来源可判定」**（`ADR-X.22` D3b 明禁「用 `isBound()` 单布尔承载禁令①」）⇒ json-assembly 的 binder tag 仍**必须**实施，B-9 只关闭「Step 6 通用路径二次绑定」这一窄面；C2 的 AC-14 盲区③退役为**条件式**（B-9 或 D3b 落地且同批修正 `:1729` 错述 ⇒ 退役；否则保留登记）。X.18（2026-12-18）/ X.19（2026-12-16）/ X.21（2026-12-16）/ X.22（2026-12-14）/ X.23（2026-12-07）/ X.25（2026-12-22）均已转 **Accepted**（残余限制见各自 SU）。

---

## 📌 文档定位（v8.0 起）

- 本文件是 **ADR-X 系列的索引 + 当前决策要点摘要**；**状态词与判据真源 = 各 ADR 自身的 `## Status` / `## Verification` 段**（可机读导出：`python3 scripts/docs/gen_adr_index.py --json`）。
- 已移除的四类过程内容（v8.0，2026-12-07）：`## Status Update`（脚本路径重构历史，已由 `scripts/README.md` 承载）· `## 下一步行动`（2026-06 v2.0 计划，早已完成/废弃）· `## 实施优先级`（同上）· `## 完成度统计`（时点快照，随 ADR 增长即失真）。
- 过程日志、审稿轮次、finding 编号一律落各 ADR 的 `## Status Update` 段或 `.rddf/reviews/`，⛔ 不进本文件。

---

## 修订记录

- **2026-12-25 · 汇总文档变更（非 ADR 决策正文）**：`include/tlm/` → `include/tlm_legacy/` 路径改名登记（`X.13` 实施行）；版本 9.0 → 9.1。依据 Entry #586 + `.rddf/reviews/adr-x-stocktaking-path-registry.tsv`。
