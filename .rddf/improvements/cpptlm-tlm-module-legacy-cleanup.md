---
name: cpptlm-tlm-module-legacy-cleanup
priority: P1
phase: phase-10
category: refactor
type: chore
状态: 🟢 **已起草**（2026-12-01 · 决策源 = `docs/adr/ADR-X.19-tlm-module-legacy-removal.md`（Proposed）· metis 1 轮 13 条已处置 · 背景 B-1~B-7 已补）
created: 2026-12-01
---

# improvement: cpptlm-tlm-module-legacy-cleanup

**主题**：移除零生产派生类的 Legacy V2 遗留基类 `TLMModule`（`include/core/tlm_module.hh`），把唯一仍有真实契约的子事务 TID 分配抽为框架层自由函数 `create_sub_transaction`（`include/core/packet.hh`），并清偿 4 个零断言空壳测试带来的假覆盖。

## 架构依据

| 依据 | 来源（一手） | 要点 |
|---|---|---|
| 决策真源 | `docs/adr/ADR-X.19-tlm-module-legacy-removal.md`（**Proposed** · oracle 2 轮〔首审 REJECT→修订；措辞收窄复核 APPROVE〕+ critic 1 轮 APPROVE_WITH_CONDITIONS · 0 BLOCKER） | D1 删基类 / D2 抽自由函数（五条等价语义）/ D3 删 `FragmentBuffer`、保留 `TransactionInfo`+`TransactionAction` / D4 测试处置 / D5 与 BlueModule 解耦 |
| Legacy 定位 | `docs/adr/ADR-X.7-transaction-handling.md:251` | 「子交易机制由 Legacy V2 模块的 `TLMModule` 基类提供」 |
| 服务对象已不存在 | `openspec/specs/legacy-modules-removal/spec.md` | Legacy V2 层（`include/modules/legacy/` + `BUILD_LEGACY_MODULES`）已于 v2.2 完全删除 |
| 零生产派生类（实测） | `grep -rn "\bTLMModule\b" include/ src/ examples/`（排除自身头） | 命中数 = 0（2026-12-01） |
| 实施计划 | `.rddf/plans/20261201-tlm-module-legacy-cleanup.md` | 先加后删（S1→S2→S3）、逐步可编译 |

### 背景事实（逐项 · 读码实测，2026-12-01）

#### B-1 · `TLMModule` 的 4 项能力与真实使用者

| 能力 | 成员 | 生产使用者 | 测试使用者 |
|---|---|---|---|
| 交易生命周期钩子 | `onTransactionStart/Hop/End` | **0** | 仅旧 `TestTLM`/`Phase8TestTLM` 的 override |
| 子事务 | `createSubTransaction` + 函数内 `static atomic g_sub_tid{20000}` | **0** | Fix1（4 断言）/ Fix3（5 断言） |
| 分片重组 | `enableFragmentReassembly` / `processWithFragmentation` / `onFragmentGroupComplete` / `fragment_buffers_` | **0** | T12.5（零断言） |
| reset 清理 | `do_reset` override | **0** | Fix2 实际测的是 `SimObject::reset` |

#### B-2 · 6 个引用测试逐项

| 测试 | 实质断言 | 真依赖 `TLMModule` | 处置 |
|---|---|---|---|
| `P3.2-T12.5` Fragment Reassembly | ❌ 零断言（只调方法） | 是，但测不出 | 删 |
| `P3.2-T12.6` Reset Cleanup | ❌ 零断言（只 `SUCCEED`） | 是，但测不出 | 删 |
| `P3.2-T12.7` TransactionAction | ✅ 枚举 4 值 | ❌（测 `sim_object.hh`） | 保留、去 include |
| `Fix1` Child TID Uniqueness | ✅ 4 条 | ✅ `createSubTransaction` | 改调自由函数 |
| `Fix2` Reset Ordering | ✅ 2 条 | ❌（测 `SimObject::reset`） | 改派生 `SimObject` |
| `Fix3` Lifecycle | ✅ 5 条 | ✅ `createSubTransaction` | 改调自由函数 |

#### B-3 · 子事务自由函数的 5 条等价语义（ADR D2，实施必须逐字保留）

1. **先 `fetch_add(1)` 取号、再判空**（nullptr 也消耗一个 TID ⇒ `>= 20000` 断言语义不漂移）；
2. **守卫两参皆判**：`if (!parent_pkt || !child_pkt) return tid;`（写成 `if (child)` 会解引用空 `parent`）；
3. **先 `child_pkt->set_transaction_id(tid)`**（Fix3 断言 `child->get_transaction_id() == child_tid`）；
4. `set_transaction_id` 的**级联副作用**：写 `stream_id`（`packet.hh:96`）+ ext 缺失时自动创建 ext（`packet.hh:102-104`）；
5. 命中 ext 时**只改 `parent_id`**；未命中才 `create_transaction_context(..., tid, parent_tid, 0, 1)`（因第 4 条，`payload != nullptr` 必命中，else 分支仅 `payload == nullptr` 可达）。

#### B-4 · 分片的生产通路（与 `TLMModule` 无关）

- **标识字段**：`CacheReqBundle` / `CacheRespBundle` 的 `parent_id` / `fragment_id` / `fragment_total`（`include/bundles/cache_bundles_tlm.hh:40-42, 87-89`）。⚠️ 四参分片构造器（`:54-57`）全仓零调用 ⇒ **生产路径恒 `fragment_total=1`**（字段就位，无 >1 值产出方）。
- **`FragmentMapper` 只做格式转写**：`Packet` + `TransactionContextExt` ↔ RTL Beat，全 `static`、零数据成员（`include/rtl/fragment_mapper.hh`）⇒ **不是重组器**。
- **唯一调用方**：`HybridCacheWrapper`（`src/rtl/hybrid_cache_wrapper.cc`），走单拍 `serialize_beat_at(..., 0)`；仅 `BUILD_RTL=ON` 编译（**默认 OFF**），当前无 config 装配。
- **不要混淆**：`NICTLM::reassemble`（`src/tlm/nic_tlm.cc:151-205`）是 **NoC flit 层** packet 重组（默认 mesh 拓扑在用），以 flit 聚合、**不读** `fragment_*` 字段。
- **框架层追踪是骨架**：`TransactionTracker` 在 `src/` 零调用（仅测试/示例），`record_hop()` 不读 `enable_fine_grained_`，`ADR-X.8` §6 的 `fragment_hop_log` 未实现。

#### B-5 · 边界与隐藏假设

- `g_sub_tid` 作为 header `inline` 变量在**同一链接单元（可执行 + 静态库）内**唯一；**跨 DSO / `dlopen` 插件不保证唯一**（每个 `.so` 各持一份）。当前无插件调用。
- `payload == nullptr` 时：原实现靠 `set_transaction_id` 写 `stream_id` 后返回 tid；若漏掉该行，`create_transaction_context(nullptr,…)` 空转 ⇒ 返回值变 0（行为漂移但 Fix1/Fix3 仍绿 ⇒ 测试不可见）。
- `tlm_module.hh` **不在** 23 ABI 冻结面，也未登记为对外契约；「本仓零派生类 = 可删」对下游仓（ArchForge / examples）不构成证明。

#### B-6 · 原始计划的已知缺陷（实施以 ADR D2 为准）

- 计划样例（`.rddf/plans/20261201-tlm-module-legacy-cleanup.md`）**漏 `child_pkt->set_transaction_id(tid)`**；
- 计划样例用 `cpptlm_detail` 命名空间，与 ADR D2 的**全局命名空间**冲突；
- 计划 AC7「整文件无零断言 TEST_CASE」不可满足（`T10.3` 零 `REQUIRE` 属既有债）⇒ 本 improvement 已改为具名判据（A-5）。

#### B-7 · ADR 序号与相邻 change

- `ADR-X.18` 为已作废的 BlueModule 计划保留（未签发）⇒ 本 change 用 `ADR-X.19`（不重编号）。
- 与 `TlmUnit` 体系（`ADR-X.20`）**删除独立、目标承接、逐步清退**；原 BlueModule 计划已作废，本 change 不重开其定名决策。

## 范围

**In Scope**：

- 删 `include/core/tlm_module.hh`（`TLMModule` 整体）
- `include/core/packet.hh` 新增 `inline std::atomic<uint64_t> g_sub_tid{20000}` + `inline uint64_t create_sub_transaction(Packet*, Packet*)`（五条等价语义见 ADR D2）
- `include/core/sim_object.hh` 删 `struct FragmentBuffer`；保留 `TransactionInfo` + `TransactionAction`
- 测试：删 `TestTLM` 类与 `P3.2-T12.5`/`T12.6`；`P3.2-T12.7` 去 include；`P3.2-T12.3` 改名；`Fix1`/`Fix3` 改调自由函数；`Fix2` 改派生 `SimObject`；标题/GIVEN/文件头注释去 `TLMModule`
- `test/test_phase6_regression.cc:298` 注释改写
- 文档：真源 `docs/architecture/02-transaction-architecture.md`（已由 architect 改写）；`docs/ONBOARDING.md:53/:134`；`include/core/AGENTS.md:36`；5 份 ADR（X.1/X.3/X.6/X.7/X.8）+ `ADR-X-SUMMARY.md` 追加 `## Status Update`

**Out of Scope**：

- `TransactionInfo` / `TransactionAction` 删除（ADR-X.7 契约；`TransactionAction` 被 T12.7 依赖）
- 为 `create_sub_transaction` 新增生产调用者（CacheTLM 走 Bundle，无 `Packet`）
- 可复用子拓扑蓝图化（原 BlueModule 计划已作废，由 `TlmUnit` 体系承接；不属本 change）
- 真源 02 的其余历史漂移（`RTLModule` / Legacy V2 类名）与 `docs/architecture/03/04/11` 的同类样例 —— ADR 已登记为范围外残留

## Why

**一个零生产派生类的 Legacy 基类仍在仓库里，且带着 4 个假覆盖测试。**

- `TLMModule` 的 4 项能力中 3 项（交易钩子 / 分片重组 / `do_reset`）**零有效使用者**；分片重组实现已偏离 `ADR-X.8` 原设计且两套 API 均无调用方。
- 6 个引用它的测试里只有 2 个（Fix1/Fix3）有真实断言依赖；`T12.5`/`T12.6` 是**零断言空壳**（只调方法 + `SUCCEED`），`T12.7`/`Fix2` 测的是别的东西。⇒ **假覆盖**让「有测试」变成假象。
- 它服务的 Legacy V2 层早就不存在（v2.2 删除），基类却还留着 ⇒ 5 份 ADR + SUMMARY 的引用悬空，持续误导审计。
- 唯一有价值的是「全局唯一子 TID（起始 20000，避开用户 TID 空间）」契约 —— 抽为自由函数即可保留，且 `packet.hh` 已 include 所需依赖（零新增 include）。

## What Changes

按「先加后删」四步（每步编译通过、可独立 revert）：

1. **S0 决策 + 提案**：ADR-X.19（architect 已完成）+ 本 improvement + rdd-builder P0 生成 proposal（planner 不写 proposal）。
2. **S1 先加**：`packet.hh` 加 `g_sub_tid` + `create_sub_transaction`。⚠️ **不新增「跨 TU 唯一」临时测试** —— 单 TU 测不出跨 TU，且 ADR F-7 已承认原实现本就进程唯一；「两两不等 + 起始 20000」由 Fix1/Fix3 现有断言承担。
3. **S2 改测试**：`Fix1`/`Fix3` 改调自由函数（并补 3 条边界断言，见 A-3）；`Phase8TestTLM` 改派生 `SimObject`，**删除 `onTransactionHop` 整段 + `hop_count` + `using TLMModule::createSubTransaction`，仅保留 `tick()`**；删 `TestTLM` 与 T12.5/T12.6；`P3.2-T12.3` 改名为 **`P3.2-T12.3: CrossbarTLM Setup`**；Fix2 改名为 **`Fix2: SimObject Reset Ordering (No Pending State)`**；T12.7 去 include；`test_phase6_regression.cc:298` 注释改写 ⇒ **此刻应全绿**（旧类仍在）。
4. **S3 删旧类 + 同步文档**：删 `tlm_module.hh`；删 `FragmentBuffer`（**保留 `sim_object.hh` 的 `<map>` include**，见 A-14）；改写 ONBOARDING / include/core/AGENTS.md；5 份 ADR + SUMMARY 追加 Status Update；在 `design.md` 建「已知孤儿 API 清单」⇒ 全量回归。
5. **S4 闸 + 归档**：`docs_sync_check.sh --strict` + `agents_md_lint.py --all --strict` + `openspec validate --changes --strict` 通过；归档 change。

⚠️ **原始计划样例不可照抄（metis P0-1/P0-2）**：`.rddf/plans/20261201-tlm-module-legacy-cleanup.md` 的自由函数样例 ① **漏了 `child_pkt->set_transaction_id(tid)`**（会导致 `stream_id` 不写、`payload==nullptr` 时行为漂移，且 Fix1/Fix3 仍绿 ⇒ 不可见）② 用 `cpptlm_detail` 命名空间，与 ADR D2/V-3 的「全局命名空间」冲突。⇒ **实施以 `ADR-X.19` D2 为准**，计划样例须修正或忽略。

## Acceptance

- [ ] **A-1**（ADR V-1/V-2）：`include/core/tlm_module.hh` 不存在；`grep -rn "tlm_module\.hh" include/ src/ test/ examples/` = 0；`grep -rn "\bTLMModule\b" include/ src/ test/ examples/` = 0（含测试标题/GIVEN/文件头注释改写；不含 `docs-archived/`）
- [ ] **A-2**（ADR V-3/V-4）：`create_sub_transaction` 在 `packet.hh` 且 `inline`；`g_sub_tid` 为**全局命名空间**的 `inline std::atomic<uint64_t>`（**非 `static`**，**不新开 namespace**）；`packet.hh` 零新增 include；守卫形态 `if (!parent_pkt || !child_pkt) return tid;`；**函数体含 `child_pkt->set_transaction_id(tid)`**（源码级 grep 判据）
- [ ] **A-3**（ADR V-5）：Fix1 的 4 条断言仍绿（含 `child_tids[0] >= 20000` 与两两不等）；Fix3 的 5 条断言仍绿（含 `child->get_transaction_id() == child_tid` 与 `ext->parent_id == parent_tid`）；**新增 3 条边界断言**：① `child->stream_id == child_tid`（锁 `stream_id` 级联）② 预置 ext 后调用，`transaction_id` 被覆盖（锁 hit 分支）③ `payload == nullptr` 的 Packet 返回 `tid`（锁 D2 第 5 条边界）
- [ ] **A-4**（ADR V-6）：`P3.2-T12.7`（`TransactionAction` 枚举）仍绿
- [ ] **A-5**（ADR V-7，**按具名用例，非文件级**）：`P3.2-T12.5`/`T12.6` 已不存在；`Fix1`/`Fix2`/`Fix3` 各含 ≥1 `REQUIRE`；`P3.2-T12.3` 标题不含 `TLMModule`。⚠️ **不得**用「整文件无零断言 TEST_CASE」判（`T10.3` 为既有债，另立 change）
- [ ] **A-6**（ADR V-8）：`FragmentBuffer` 已移除；`TransactionInfo`+`TransactionAction` 仍保留；`Packet::is_fragmented`/`get_group_key` **仍在**（未被误删）且已在「已知孤儿 API 清单」点名；5 份 ADR + SUMMARY 均追加 `## Status Update`（正文零 diff）
- [ ] **A-7**（ADR V-8）：真源 `docs/architecture/02-transaction-architecture.md` 不再含 `TLMModule` / 「TLM 侧自动重组」；`docs/ONBOARDING.md:53/:134` 与 `include/core/AGENTS.md:36` 已改写
- [ ] **A-8**（ADR V-9）：`./build.sh && ./test.sh` 全绿；`docs_sync_check.sh --strict` + `agents_md_lint.py --all --strict` 通过
- [ ] **A-9**（ADR V-10，人工）：`create_sub_transaction` 为**非虚**自由函数，且变化已在 ADR D2b 登记
- [ ] **A-10**：`openspec validate --changes --strict` 通过；change 归档后 `openspec/changes/` 回到 0 active
- [ ] **A-11**：`Phase8TestTLM` 改派生 `SimObject` 后，`onTransactionHop` 整段 + `hop_count` + `using TLMModule::createSubTransaction` **均已删除**（否则 `override` 编译失败），仅保留 `tick()`
- [ ] **A-12**：「已知孤儿 API 清单」（`TransactionInfo` / `Packet::is_fragmented` / `Packet::get_group_key`，含保留理由 + 日期）已落在 `design.md`（无 design 时落 ADR `## Status Update`）
- [ ] **A-13**：`docs/architecture/03/04/11` 的 `class ...V2 : public TLMModule` 残留**已在 ADR-X.19 登记为范围外**（不要求本 change 改写，但须确认登记存在）
- [ ] **A-14**：`sim_object.hh` 的 `<map>` include **保留**（删除 `FragmentBuffer` 后虽无直接使用者，但该头 include 面最广，删除可能断裂下游传递 include）；如需删除须单独说明并经 A-8 全量重编译验证

## Capabilities

- 框架层不再保留「看起来可用实则无对象」的 Legacy 基类 API。
- 子 TID 命名空间契约（全局唯一、避开用户 TID 空间）以无状态自由函数形式保留，且零新增依赖。
- 4 个零断言空壳测试清偿 ⇒ 测试覆盖不再有假象。

## Impact

- **代码**：删除 1 个头文件 + 1 个 struct；新增 1 个 inline 变量 + 1 个 inline 函数；2 个测试文件改写；1 处注释改写。
- **构建**：零新增 include / 零新增源文件 ⇒ 无构建面影响。
- **ABI**：`sim_object.hh` 非冻结面，`FragmentBuffer` 为 header-only struct 无 ABI 符号 ⇒ 无 ABI 影响。⚠️ **隐藏假设外化**：`tlm_module.hh` 既**不在** 23 ABI 冻结面（`include/tlm/gpu/pcie_endpoint_tlm.h` / `include/abi/cpptlm_emulator.h`）**也未登记为对外契约**；「本仓零派生类 = 可删」对**下游仓**（ArchForge / examples）不构成证明 —— 若下游曾 include 该头，需其自行复核（本仓无法验证）。
- **契约边界（metis P2-10）**：`g_sub_tid` 作为 header `inline` 变量在**同一链接单元（可执行 + 静态库）内**唯一；**跨 DSO / `dlopen` 插件不保证唯一**（每个 `.so` 各持一份）。当前无插件调用该函数，但措辞不得写成「跨 DSO 唯一」。
- **文档**：真源 02（architect 已完成）+ ONBOARDING + include/core/AGENTS.md + 5 份 ADR + SUMMARY。
- **风险**：低。纯删除 + 一处新增；S1/S2 纯增量可独立 revert；最坏 revert 全部 commit 即回到现状。

## V-14 仓级关闭条件（ADR-X.20 派生 · 2026-12-09 追加）

> 来源：`ADR-X.20` 2026-12-09 `## Status Update` 的 `criterion=V-14`（`owner=cpptlm-tlm-module-legacy-cleanup`，即本载体）。本节为**登记**，不改变本 change 的删除范围。

- **V-14 仓级双层判定② 的关闭条件** = `ADR-X.19` V-8 落地：删除 `struct FragmentBuffer{parent_id, fragment_total}`（`include/core/sim_object.hh:50-58`）+ `TLMModule::fragment_buffers_`。
- **本载体与之一致**：本 change 的 D3/V-8（删除 `FragmentBuffer` + `TLMModule` 及其 `fragment_buffers_`）**就是** V-14 关闭所需的删除面 ⇒ **本 change 归档 = V-14 仓级② 的关闭条件满足**。
- **关闭动作**：本 change 归档后，由 **architect** 在 `ADR-X.20` 追加 `## Status Update` 记 V-14 闭环（planner/builder ⛔ 不改 ADR 正文）。
- **⛔ 不新建重复议题**：V-14 关闭挂在本载体（既有），不另立 improvement。

## metis 结论

> metis 1 轮（2026-12-01）· 6 节输出 · 13 条建议（P0×4 / P1×5 / P2×4）逐条处置如下。

| # | metis 建议 | 处置 |
|:--:|---|---|
| P0-1 | 计划样例漏 `child_pkt->set_transaction_id(tid)`，会静默违反 ADR D2 | ✅ **已纳入 A-2 源码级判据** + What Changes 顶部警告「以 ADR D2 为准，计划样例不可照抄」 |
| P0-2 | 命名空间口径冲突（ADR 全局 vs 计划 `cpptlm_detail`） | ✅ **已采纳 ADR 口径**：A-2 写死「全局命名空间、不新开 namespace」 |
| P0-3 | AC7 文件级绝对断言不可满足（`T10.3` 零 REQUIRE） | ✅ **已改为具名判据**（A-5），并显式声明不得用文件级判据 |
| P0-4 | `Phase8TestTLM` 的 `onTransactionHop override` 未交代 ⇒ 编译失败 | ✅ **已补 A-11** + What Changes S2 明确「删除整段 + hop_count + using，仅保留 tick()」 |
| P1-5 | 补 3 条测试判据（`stream_id` 级联 / hit 分支 / `payload==nullptr`） | ✅ **已补入 A-3** |
| P1-6 | S1 临时测试最终去留不明；单 TU 测不出跨 TU | ✅ **已决定不新增**（What Changes S1），由 Fix1/Fix3 现有断言承担 |
| P1-7 | 「孤儿登记」无 machine-checkable 落点 | ✅ **已补 A-12**：清单落 `design.md`（无 design 时落 ADR Status Update） |
| P1-8 | `docs/architecture/03/04/11` 残留无 AC | ✅ **已补 A-13**（确认范围外登记存在，不要求改写） |
| P1-9 | `sim_object.hh` 的 `<map>` 处置未定 | ✅ **已补 A-14**：保留，删除须单独说明 + 全量重编译 |
| P2-10 | 「跨 TU 唯一」应限定「同一链接单元内」；线程安全措辞边界 | ✅ **已写入 Impact 契约边界**（DSO 不保证唯一） |
| P2-11 | 两处改名目标未定名 | ✅ **已定名**（`P3.2-T12.3: CrossbarTLM Setup` / `Fix2: SimObject Reset Ordering (No Pending State)`） |
| P2-12 | `tlm_module.hh` 的 API 面归属未外化 | ✅ **已写入 Impact**（非冻结面、非对外契约；下游仓需自行复核） |
| P2-13 | 评估合并 S1/S2 | ⚠️ **不采纳（保留分步）**：S1 加函数、S2 改测试各自独立可 revert，失败可二分；流程开销 < 二分收益。理由记此 |

⚠️ **metis 的隐藏意图分析**（「消除审计噪声 + 收回框架 API 面」）**已采纳为 Why 的标尺**：A-1/A-6/A-7 的文档面判据（grep=0、5 份 ADR 追加、孤儿保留）即按此设计，防止实施者「只删类不看文档」。
