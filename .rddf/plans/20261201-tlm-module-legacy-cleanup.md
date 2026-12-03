# TLMModule Legacy 遗留基类清理

## 目标

移除 `include/core/tlm_module.hh`（`TLMModule`）—— 一个**零生产派生类**的 Legacy V2 遗留基类；把其中唯一仍有真实断言依赖的能力（子事务 TID 全局唯一）抽成框架层自由函数保住契约；同时清偿 4 个**零断言空壳测试**带来的假覆盖。

## 背景与动机

### `TLMModule` 是什么

`include/core/tlm_module.hh:14` — `class TLMModule : public SimObject`（header-only，128 行），4 项能力：

| 能力 | 成员 | 说明 |
|---|---|---|
| 事务生命周期钩子 | `onTransactionStart/Hop/End` → `TransactionInfo` | 事务起/中/止三态回调 |
| 子事务创建 | `createSubTransaction(parent, child)` → `uint64_t` | 用**全局 `static atomic` `g_sub_tid{20000}`** 保证子 TID 全局唯一、且避开用户 TID 空间 |
| 分片重组 | `enableFragmentReassembly()` / `processWithFragmentation()` / `onFragmentGroupComplete()` / `fragment_buffers_` | 按 `group_key` 聚合分片 |
| reset 清理 | `do_reset()` override | 清空 `fragment_buffers_` 并 `PacketPool::release` |

### 谁在用：生产代码 **0 个派生类**

全仓仅 **2 个测试内的局部子类**：
- `TestTLM`（`test/test_p3_2_tlm_integration.cc:24`）
- `Phase8TestTLM`（`test/test_phase8_performance_stress.cc:16`）

### 关键证据：它已被 ADR 明确标注为 Legacy 遗留

`docs/adr/ADR-X.7-transaction-handling.md:251`：

> **注意**：新 ChStream 架构的 CacheTLM 不调用 `createSubTransaction()`。**子交易机制由 Legacy V2 模块的 `TLMModule` 基类提供。**

而 Legacy V2 层在 **v2.2 已完全删除**（`include/modules/legacy/` + `BUILD_LEGACY_MODULES`，per `openspec/specs/legacy-modules-removal/spec.md`）⇒ **它服务的对象早就不存在了，基类还留着。**

**实现已偏离其 ADR**：`ADR-X.8-fragment-handling.md:113-132` 的原始设计是 `onFragmentReceived(Packet*)` + `handlePacket(Packet*)`，当前实现却是 `processWithFragmentation()` + `onFragmentGroupComplete()` —— 无任何调用方，两套 API 都不是。

### 6 个引用它的测试，逐个验实质

| 测试 | 实质断言 | 真依赖 `TLMModule`？ |
|---|---|---|
| `P3.2-T12.5: Fragment Reassembly Buffering`（`test/test_p3_2_tlm_integration.cc:91-107`） | ❌ **零断言** —— 只调 `enableFragmentReassembly(true)` 然后啥也不干；注释自承「we verify the method doesn't crash」 | 是，但测不出东西 |
| `P3.2-T12.6: TLMModule Reset Cleanup`（`:109-122`） | ❌ **零断言** —— 只 `mod.reset()` + `SUCCEED(...)` | 同上 |
| `P3.2-T12.7: TransactionAction Enum`（`:124-132`） | ✅ 测 `TransactionAction` 枚举（定义在 `sim_object.hh`） | ❌ **无关** |
| `Fix1: Child TID Uniqueness`（`test/test_phase8_performance_stress.cc:161-196`） | ✅ 4 条断言 | ✅ **真依赖** `createSubTransaction` 的全局原子计数器 |
| `Fix2: Reset Ordering`（`:198-217`） | ✅ 2 条（`is_reset_pending()`）—— 测的是 `SimObject::reset` | ❌ 实质无关（`TLMModule::do_reset` 因 map 空而空转） |
| `Fix3: Lifecycle (Child TID)`（`:219-257`） | ✅ 5 条断言 | ✅ **真依赖** `createSubTransaction` |

⇒ **6 个里只有 2 个（Fix1/Fix3）真依赖**，其余 4 个是零断言空壳或与它无关。

### 为什么独立立项（与 `TlmUnit` 体系解耦）

1. **语义错配不会因腾名而消失**：`TlmUnit`（容器/事务边界）是 `SimModule` 派生，`TLMModule` 是 `SimObject` 派生 ⇒ 即便删掉旧名，两者语义边界仍须清楚区分。
2. **追溯性**：一个 change 同时做「删 Legacy 基类 + 加框架层新基类」⇒ 回归面叠加、失败难二分；且本清理带 **6 份 ADR + 2 份架构/引导文档**的引用悬空 —— 纯文档面工作，与蓝图机制零技术耦合。
3. **它本身就值得单独做**：4 个零断言空测试是**真实测试债**（让「有测试覆盖」变成假象）。

---

## 设计方案

### 处置矩阵（逐资产）

| 资产 | 位置 | 处置 | 理由 |
|---|---|---|---|
| `createSubTransaction` + `g_sub_tid{20000}` | `tlm_module.hh:55-68` | ⇒ **抽成自由函数** `create_sub_transaction(Packet*, Packet*)` | Fix1/Fix3 是真断言；契约被 `ADR-X.6:221` / `ADR-X.7:73-75,332` 登记 |
| `onTransactionStart/Hop/End` | `tlm_module.hh:30-52` | **删** | 零有效使用者 |
| `enableFragmentReassembly` / `processWithFragmentation` / `onFragmentGroupComplete` / `fragment_buffers_` | `tlm_module.hh:16,36,74-109` | **删** | 零有效使用者；且实现已偏离 ADR-X.8 原设计 |
| `do_reset` override | `tlm_module.hh:114-125` | **删** | 随类走 |
| `include/core/tlm_module.hh` | — | **删文件** | — |
| `struct FragmentBuffer` | `sim_object.hh:50-58` | **删** | 全仓唯一使用者是 `tlm_module.hh`（已核实）；`sim_object.hh` 非冻结面，struct 为 header-only 无 ABI 符号 |
| `struct TransactionInfo` | `sim_object.hh:39-47` | **保留** | `TransactionAction` 枚举是 ADR-X.7 契约的一部分；`TransactionInfo` 与之同族，登记为「已知孤儿 API（保留）」 |
| `TransactionAction` 枚举 | `sim_object.hh` | **保留** | ADR-X.7 契约；T12.7 测试直接依赖 |

### 自由函数设计（放 `include/core/packet.hh`）

**位置决策**：`include/core/packet.hh`（**不新建头**）——
- `Packet` 类定义在此，函数操作 `Packet*` ⇒ 归属自然；
- `packet.hh` **已经** include `ext/transaction_context_ext.hh`（:8）与 `<atomic>`（:11）⇒ **零新增依赖**；
- 与 `create_transaction_context` / `get_transaction_context` 家族（`ext/transaction_context_ext.hh:73,93`，snake_case）同族 ⇒ 命名用 **snake_case**。

```cpp
// include/core/packet.hh（新增，C++17 inline 变量 ⇒ 跨 TU 唯一实例）
namespace cpptlm_detail {
inline std::atomic<uint64_t> g_sub_tid{20000};   // ⛔ 必须是 inline 变量
}

/// 创建子事务并登记父子关联
/// ⚠️ 返回的子 TID 全局唯一（自 20000 起，避开用户 TID 空间）
/// @see docs/adr/ADR-X.7-transaction-handling.md §2
inline uint64_t create_sub_transaction(Packet* parent_pkt, Packet* child_pkt) {
    uint64_t tid = cpptlm_detail::g_sub_tid.fetch_add(1);
    if (!parent_pkt || !child_pkt) return tid;
    if (auto* ext = get_transaction_context(child_pkt->payload)) {
        ext->parent_id = parent_pkt->get_transaction_id();
    } else {
        create_transaction_context(child_pkt->payload, tid,
                                   parent_pkt->get_transaction_id(), 0, 1);
    }
    return tid;
}
```

⚠️ **行为等价性要求（逐字保留）**：
- 起始值 `20000` + `fetch_add(1)` 语义不变；
- **先 `fetch_add` 再判空**（原实现即使 `parent`/`child` 为 nullptr 也会消耗一个 TID）—— 保持不变，避免 Fix1 的 `>= 20000` 断言语义漂移；
- `get_transaction_context` 命中则**只改 `parent_id`、不改 `transaction_id`**；未命中才 `create_transaction_context` 写入 `tid` —— 逐字保留。

### 测试处置

| 测试 | 处置 | 具体 |
|---|---|---|
| `TestTLM` 类（`test_p3_2_tlm_integration.cc:24-41`） | **删** | T12.5/T12.6 删后无使用者 |
| `Phase8TestTLM` 类（`test_phase8_performance_stress.cc:16-35`） | **改为派生 `SimObject`** | 保留 `tick()` override；删 `hop_count` 成员（**已核实：全文件只写不读**）；删 `using TLMModule::createSubTransaction` |
| `P3.2-T12.5`（`test_p3_2_tlm_integration.cc:91-107`） | **删** | 零断言空壳，被测能力随类移除 |
| `P3.2-T12.6`（`:109-122`） | **删** | 零断言空壳，被测能力随类移除 |
| `P3.2-T12.7`（`:124-132`） | **保留，去依赖** | 测的是 `TransactionAction` 枚举（在 `sim_object.hh`）⇒ 删 `#include "core/tlm_module.hh"` 即可，测试体不动 |
| `Fix1`（`test_phase8_performance_stress.cc:161-196`） | **改写** | `cache.createSubTransaction(parent, child)` → `create_sub_transaction(parent, child)`；4 条断言原样保留 |
| `Fix2`（`:198-217`） | **改写** | `Phase8TestTLM` 改派生 `SimObject`；`is_reset_pending()` / `reset()` 是 `SimObject` 的 ⇒ 断言原样保留 |
| `Fix3`（`:219-257`） | **改写** | 同 Fix1；`get_transaction_context` 需 include `ext/transaction_context_ext.hh` |

⚠️ **测试编号可追溯性**：T12.5/T12.6 与 `openspec/changes/archive/2026-10-10-cpptlm-dgpu-soc-arch-truth-cleanup` 里的 T12.x **同名不同物**（那里是「编辑 AGENTS.md」任务）⇒ 删除**不丢** OpenSpec 追溯性。

### 文档同步

| 文件 | 动作 | 出口 |
|---|---|---|
| `include/core/AGENTS.md:36` | 改写为「`tlm_module.hh`（**已删除** · Legacy V2 遗留基类，2026-12-01 移除）」 | 命中 `agents_md_lint.py` 的 `ANNOTATIONS`「已删除」⇒ 路径不校验存在性 |
| `docs/ONBOARDING.md:53` | 改写：基类列表去掉 `tlm_module.hh`（裸路径会被 `PATH_REGEX` 命中并经 `include/core/` 前缀解析到待删文件 ⇒ 判红） | 改写即解，不需 VIRTUAL_PATHS |
| `docs/ONBOARDING.md:134` | 改写：§4 表去掉 `include/core/tlm_module.hh` 行 | 同上 |
| `docs/architecture/02-transaction-architecture.md:28` | 改写类层次图（`:28` 图中含 `TLMModule` 节点） | 真源 1，可改 |
| `docs/architecture/02-transaction-architecture.md:237,243` | 改写代码示例块 | 同上 |
| `docs/adr/ADR-X.1-transaction-id.md:187` | 追加 `## Status Update` | ADR 不可变（只追加） |
| `docs/adr/ADR-X.3-reset-strategy.md:78,448,455,473` | 追加 `## Status Update`（含 `CacheV2 : public TLMModule` 的 Legacy 表述） | 同上 |
| `docs/adr/ADR-X.6-transaction-integration.md:221,290` | 追加 `## Status Update` | 同上 |
| `docs/adr/ADR-X.7-transaction-handling.md:12,49,52,...` | 追加 `## Status Update`（含 `:251` 的 Legacy 表述、`:332` 对照表） | 同上 |
| `docs/adr/ADR-X.8-fragment-handling.md:113-132` | 追加 `## Status Update`（分片重组能力整体移除） | 同上 |
| `docs/adr/ADR-X-SUMMARY.md:179` | 追加 `## Status Update`（`createSubTransaction()` 载体迁移） | 同上 |
| `test/test_phase6_regression.cc:298` | 改写注释：「错误注入测试应在 TLMModule 派生类 (…) 中覆盖」⇒ 指向已删类 | 代码注释，非文档闸范围 |
| `scripts/test/docs_sync_check.sh` `VIRTUAL_PATHS` | **仅在文档中仍需提及该路径时**才补 `"include/core/tlm_module.hh"` | 首选改写文档，不用此出口 |

---

## 实施步骤

⚠️ **顺序铁律：先加后删**（S1 加自由函数 → S2 改测试 → S3 删旧类）⇒ **每一步都编译通过、测试可跑** ⇒ 回归失败可精确二分。

### S0｜真源 + ADR + OpenSpec 提案

1. 起草 `docs/adr/ADR-X.19-tlm-module-legacy-removal.md`：
   - 决策 1：移除 `TLMModule`（零生产派生类 + ADR-X.7:251 Legacy 定位）
   - 决策 2：`create_sub_transaction` 抽为 `include/core/packet.hh` 自由函数，`g_sub_tid` 用 **C++17 inline 变量**保证跨 TU 唯一
   - 决策 3：移除 `FragmentBuffer`（零使用者）；保留 `TransactionInfo` + `TransactionAction`（ADR-X.7 契约）
   - 决策 4：4 个零断言空壳测试的处置与登记
   - 决策 5：与 `TlmUnit` 体系（`ADR-X.20`）的关系（**删除独立、目标承接、逐步清退**；原 BlueModule 计划已作废）
   - ⚠️ **ADR 序号说明**：`ADR-X.18` 为已作废的 BlueModule 计划保留（未签发）⇒ 本 change 用 `ADR-X.19`（不重编号）
2. 更新真源 `docs/architecture/02-transaction-architecture.md`（真源 1；含类层次图 + 代码示例）—— **按真源原则须先改**
3. Oracle 评审 → 放行后签发 ADR
4. 建 OpenSpec change `openspec/changes/cpptlm-tlm-module-legacy-cleanup/`（proposal / design / tasks）；⚠️ `openspec/changes/` 当前 0 active（KPI 0/3）⇒ 提案位充足

### S1｜先加自由函数（不删任何东西）

5. `include/core/packet.hh` 新增 `cpptlm_detail::g_sub_tid`（**inline** 变量）+ `create_sub_transaction(Packet*, Packet*)`（**逐字保留原语义**：先 `fetch_add` 再判空 / 命中则只改 `parent_id`）
6. 加一条临时判据测试，锁定「跨 TU 唯一 + 起始 20000 + 两两不等」（此时旧类仍在，双实现共存不冲突 —— 计数器仍是两个独立实例，**但测试只测新的那个**）

### S2｜改写测试（此时旧类仍在，可随时回退）

7. `test/test_phase8_performance_stress.cc`：`Phase8TestTLM` 改派生 `SimObject`；`Fix1`/`Fix3` 改调 `create_sub_transaction`；删 `hop_count` 成员；`Fix2` 断言原样保留
8. `test/test_p3_2_tlm_integration.cc`：删 `TestTLM` 类 + 删 T12.5/T12.6 两个空壳测试；T12.7 去掉 `tlm_module.hh` include
9. `test/test_phase6_regression.cc:298` 改写注释
10. 跑 `./build.sh && ./test.sh` ⇒ **此刻应全绿**（旧类还在，只是没人用了）

### S3｜删旧类

11. 删 `include/core/tlm_module.hh`
12. `include/core/sim_object.hh`：删 `struct FragmentBuffer`（:50-58）
13. 删 `include/core/AGENTS.md:36` 那一行（或改写为「已删除」标注行）
14. 改写 `docs/ONBOARDING.md:53` / `:134`
15. 改写 `docs/architecture/02-transaction-architecture.md:28` / `:237` / `:243`
16. 5 份 ADR + `ADR-X-SUMMARY.md` 追加 `## Status Update`
17. 跑全量回归 ⇒ 全绿

### S4｜闸 + 收尾

18. `bash scripts/test/docs_sync_check.sh --strict` + `python3 scripts/test/agents_md_lint.py --all --strict` ⇒ 通过
19. `openspec validate --changes --strict` ⇒ 通过
20. 归档 OpenSpec change（`openspec archive cpptlm-tlm-module-legacy-cleanup`）

---

## 验收标准

- [ ] **AC1**：`include/core/tlm_module.hh` 文件不存在；`grep -rn "tlm_module\.hh" include/ src/ test/ examples/` 命中数 = 0
- [ ] **AC2**：`grep -rn "\bTLMModule\b" include/ src/ test/ examples/` 命中数 = 0（ADR / 架构文档中的历史引用不计，其归属见 AC11）
- [ ] **AC3**：`create_sub_transaction(Packet*, Packet*)` 存在于 `include/core/packet.hh`；`g_sub_tid` 为 **C++17 inline 变量**（`inline std::atomic<uint64_t>`，非 `static`）
- [ ] **AC4**：`include/core/packet.hh` **零新增 include**（`ext/transaction_context_ext.hh` 与 `<atomic>` 本已存在）
- [ ] **AC5**：Fix1 的 **4 条断言**仍绿（含 `child_tids[0] >= 20000` 与两两不等）；Fix3 的 **5 条断言**仍绿（含 `ext->parent_id == parent_tid`）
- [ ] **AC6**：`P3.2-T12.7`（`TransactionAction` 枚举）仍绿
- [ ] **AC7**（假覆盖清偿）：`grep -c "SUCCEED(" test/test_p3_2_tlm_integration.cc` = **0**；`test/test_phase8_performance_stress.cc` 中无零断言 `TEST_CASE`
- [ ] **AC8**：`struct FragmentBuffer` 已从 `include/core/sim_object.hh` 移除；`grep -rn "FragmentBuffer" include/ src/` = 0
- [ ] **AC9**：`TransactionInfo` + `TransactionAction` **仍保留**在 `sim_object.hh`（ADR-X.7 契约不破）
- [ ] **AC10**：`python3 scripts/test/agents_md_lint.py --all --strict` 通过；`bash scripts/test/docs_sync_check.sh --strict` 通过
- [ ] **AC11**：5 份 ADR（`ADR-X.1` / `X.3` / `X.6` / `X.7` / `X.8`）+ `ADR-X-SUMMARY.md` **均已追加 `## Status Update`** 记录本次移除（ADR 正文零 diff）
- [ ] **AC12**：真源 `docs/architecture/02-transaction-architecture.md` 的类层次图与代码示例**不再含** `TLMModule`
- [ ] **AC13**（回归）：`./build.sh && ./test.sh` 全绿；且 `[P3.2] [P2] [performance] [stress] [TLM] [fragment] [reset]` 标签全跑
- [ ] **AC14**：`openspec validate --changes --strict` 通过；change 已归档（`openspec/changes/` 回到 0 active）

---

## 风险与回滚

| # | 风险 | 缓解 | 回滚 |
|---|---|---|---|
| R1 | `g_sub_tid` 抽取时变成多实例 ⇒ Fix1「全局唯一」断言红 | 用 C++17 **inline** 变量（非 `static`）；AC3 明确判据 | revert S1 |
| R2 | 抽取时改变 TID 分配行为 ⇒ 其它测试的 TID 假设破 | `20000` 起始值 + `fetch_add` 语义 + **先取号后判空**逐字保留；AC5 锁定 | revert S1 |
| R3 | 删空壳测试 ⇒ 「覆盖率下降」的表象 | ADR 登记「T12.5/T12.6 为零断言空壳，被测能力随 Legacy 基类移除」；AC7 把「假覆盖归零」变成**正向判据** | — |
| R4 | ADR 引用悬空 ⇒ 审计追问 | 5 份 ADR + SUMMARY 全部追加 `## Status Update`（AC11 逐份点名） | — |
| R5 | `agents_md_lint.py` 判红 | 改写为含「已删除」的标注行 ⇒ 命中 `ANNOTATIONS` 豁免 | — |
| R6 | `docs_sync_check.sh` 判红（`ONBOARDING.md` 裸路径 `tlm_module.hh` 会经 `include/core/` 前缀解析到待删文件） | 改写 `ONBOARDING.md:53` / `:134`；必要时补 `VIRTUAL_PATHS` | — |
| R7 | `FragmentBuffer` 移除 ⇒ 潜在外部依赖 | 全仓零使用者已核实；`sim_object.hh` 非冻结面、struct header-only 无 ABI 符号 | 单独 revert 该 struct |
| R8 | 与 `TlmUnit` 体系（`ADR-X.20`）的落地时序冲突 | 删除动作与 `TlmUnit` P1 契约层解耦、可独立执行；新增业务代码不得在并存窗口期新增 `TLMModule` 派生（真源 15 §7） | — |
| R9 | `test_phase6_regression.cc:298` 注释指向已删类 ⇒ 误导后续读者 | S2 步骤 9 同步改写 | — |

**总体回滚策略**：S0~S4 各自独立 commit；S1/S2 是**纯增量**（先加后删），可独立 revert；S3 的删文件是单点；最坏情况 revert 全部 commit 即回到现状（该 change 是纯删除，无数据迁移）。

---

## 引用

### 探索结果

- 调研方式：plan agent 直读代码 + 用户提问触发的定向核查（`TLMModule` 用途 / 可移除性）
- 关键结论：**零生产派生类**；ADR-X.7:251 明确标注其为 Legacy V2 遗留（而 Legacy V2 v2.2 已删）；6 个引用测试中**仅 2 个有真实断言依赖**；实现已偏离 `ADR-X.8` 原设计；唯一有价值的资产是 `create_subTransaction` 的**全局唯一子 TID 契约**（起始 20000，避开用户 TID 空间）

### 相关代码（file:line）

| 主题 | 位置 |
|---|---|
| 类定义与 4 项能力 | `include/core/tlm_module.hh:14,30-52,55-68,74-109,114-125` |
| 唯一生产外的 2 个派生类 | `test/test_p3_2_tlm_integration.cc:24-41` · `test/test_phase8_performance_stress.cc:16-35` |
| 4 个零断言空壳 / 无关测试 | `test/test_p3_2_tlm_integration.cc:91-107`（T12.5）· `:109-122`（T12.6）· `:124-132`（T12.7 无关） |
| 2 个真依赖测试 | `test/test_phase8_performance_stress.cc:161-196`（Fix1）· `:219-257`（Fix3） |
| `hop_count` 只写不读 | `test/test_phase8_performance_stress.cc:23,26` |
| `FragmentBuffer` 定义与唯一使用者 | `include/core/sim_object.hh:50-58` · `include/core/tlm_module.hh:16` |
| `TransactionInfo` / `TransactionAction`（保留） | `include/core/sim_object.hh:39-47` |
| `create_transaction_context` 签名 | `include/ext/transaction_context_ext.hh:93-108` |
| `packet.hh` 已有依赖（零新增） | `include/core/packet.hh:7-11`（含 `ext/transaction_context_ext.hh` + `<atomic>`） |
| ADR 定位 | `docs/adr/ADR-X.7-transaction-handling.md:12,49,52,251,320,332` · `ADR-X.6:221,290` · `ADR-X.1:187` · `ADR-X.3:78,448,455,473` · `ADR-X.8:113-132` |
| 文档引用（须改写） | `docs/architecture/02-transaction-architecture.md:28,237,243` · `docs/ONBOARDING.md:53,134` · `include/core/AGENTS.md:36` |
| 闸的判据与出口 | `scripts/test/agents_md_lint.py:45-55`（判据 ③ + `ANNOTATIONS`）· `scripts/test/docs_sync_check.sh:54,62,66,205-217,249-257`（`PATH_REGEX` / `MD_PATH_REGEX` / `VIRTUAL_PATHS` / `INCLUDE_PATH_PREFIXES`） |

### 方案取舍理由

| 决策 | 选择 | 理由 |
|---|---|---|
| 自由函数落点 | **`include/core/packet.hh`**（不新建头） | `Packet` 定义在此；**零新增 include**（`ext/transaction_context_ext.hh` + `<atomic>` 已在）；与 `create_transaction_context` 家族同族 |
| 计数器形态 | **C++17 `inline` 变量** | 跨 TU 唯一 ⇒ Fix1 的「全局唯一」断言不破；`static` 成员会随类删除而消失 |
| `FragmentBuffer` | **删** | 零使用者；`sim_object.hh` 非冻结面；struct header-only 无 ABI 符号 |
| `TransactionInfo` / `TransactionAction` | **保留** | ADR-X.7 契约的一部分（枚举被 T12.7 直接依赖）⇒ 只登记「已知孤儿 API」 |
| 空壳测试 | **删**（而非补断言） | 被测能力（分片重组）随 Legacy 基类整体移除 ⇒ 补断言等于给已删能力重新造实现 |
| `TransactionInfo` 的孤儿化 | **登记不删** | 与 `TransactionAction` 同族；删除会连带破 ADR-X.7 对照表 |
| 变更顺序 | **先加后删**（S1→S2→S3） | 每步编译通过 ⇒ 回归失败可精确二分 |
| 与 `TlmUnit` 体系的关系 | **删除独立、目标承接、逐步清退** | 原 BlueModule 计划已作废（`ADR-X.20` SU 2026-12-03）；可复用子拓扑目标由 `TlmUnit` 承接 |
