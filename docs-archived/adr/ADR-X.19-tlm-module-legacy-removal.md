# ADR-X.19: 移除 Legacy V2 遗留基类 `TLMModule`，子事务 TID 契约抽为框架层自由函数

## Status

Accepted — 2026-12-16（2026-12-01 oracle 1 轮 REJECT → findings 逐条修订；critic APPROVE_WITH_CONDITIONS，0 BLOCKER；A2 收窄后由 change `cpptlm-tlm-module-legacy-cleanup` 归档；Verification 回填见 2026-12-16 SU）

## Metadata

- **Author**: architect（build agent · architect mode）
- **Parent**: 无（新增决策）；**取代** `ADR-X.7` 决策 1 的「交易生命周期钩子放在 `TLMModule` 上」这一**载体**选择 —— 钩子 API（`onTransactionStart/Hop/End`）随类**整体删除、零使用者、不重建**（非「换载体」）；`ADR-X.7` 的「钩子归 SimObject 派生类而非 SimObject 基类」分层原则保留，但当前无载体
- **关联 change**: `backlog: cpptlm-tlm-module-legacy-cleanup`（待 planner 立项；立项后回填 AC 编号）
- **AC 映射**: 本文件 Verification 章 V-1~V-10 为前瞻判据；立项后回填 change AC 编号
- **审稿报告**: `.rddf/reviews/ADR-X.19.md`（oracle 1 轮 REJECT + critic 1 轮 APPROVE_WITH_CONDITIONS · 0 BLOCKER · findings 已逐条处置）
- **序号说明**: `ADR-X.18` 为已被取代的 BlueModule 计划保留（该计划未签发、已作废，见 `ADR-X.20` Status Update 2026-12-03）；本 ADR 取 `X.19`（避免重编号风险）

---

## Context（背景与问题）

### 事实基础（全部读码实测，非推断）

| # | 事实 | 位置 |
|:--:|---|---|
| F-1 | `TLMModule : public SimObject`（header-only，128 行），提供 4 项能力：交易生命周期钩子 / `createSubTransaction` 子事务 / 分片重组 / `do_reset` 清理 | `include/core/tlm_module.hh:14,30-52,55-68,74-109,114-125` |
| F-2 | **生产代码 0 个派生类**：`grep -rn "\bTLMModule\b" include/ src/ examples/`（排除自身头）命中数 = 0 | 实测（2026-12-01） |
| F-3 | 全仓唯一使用者 = **2 个测试内局部子类** `TestTLM` / `Phase8TestTLM` | `test/test_p3_2_tlm_integration.cc:24-41`；`test/test_phase8_performance_stress.cc:16-35` |
| F-4 | 已被既有 ADR 明确标注为 Legacy 遗留：「子交易机制由 **Legacy V2 模块的 `TLMModule` 基类**提供」 | `docs/adr/ADR-X.7-transaction-handling.md:251` |
| F-5 | 而 Legacy V2 层已于 **v2.2 完全删除**（`include/modules/legacy/` + `BUILD_LEGACY_MODULES`）⇒ 基类服务的对象**早就不存在** | `openspec/specs/legacy-modules-removal/spec.md` |
| F-6 | 分片重组实现**已偏离** `ADR-X.8` 原设计：原设计是 `onFragmentReceived(Packet*)` + `handlePacket(Packet*)`，现实现是 `processWithFragmentation()` + `onFragmentGroupComplete()` —— 两套 API **均无调用方** | `docs/adr/ADR-X.8-fragment-handling.md:113-132` vs `include/core/tlm_module.hh:74-109` |
| F-7 | `createSubTransaction` 用**函数内 `static std::atomic<uint64_t> g_sub_tid{20000}`** 保证子 TID 全局唯一并避开用户 TID 空间 | `include/core/tlm_module.hh:55-68` |
| F-8 | `g_sub_tid` 契约被两份 ADR 登记（`ADR-X.6:221` 的线程安全计数器 / `ADR-X.7:73-75,332` 的 `g_sub_tid{20000}` 对照表） | 同左 |
| F-9 | 6 个引用测试中**仅 2 个有真实断言依赖**（Fix1 的 4 条 + Fix3 的 5 条）；T12.5/T12.6 是**零断言空壳**（只调方法 + `SUCCEED`）；T12.7 测的是 `TransactionAction` 枚举（`sim_object.hh`）；Fix2 测的是 `SimObject::reset` | 见「决策 D4」表 |
| F-10 | `FragmentBuffer` 全仓唯一使用者是 `tlm_module.hh`；`sim_object.hh` 非冻结面，struct 为 header-only 无 ABI 符号 | `include/core/sim_object.hh:50-58`；`include/core/tlm_module.hh:16` |
| F-11 | `include/core/packet.hh` **已** include `ext/transaction_context_ext.hh`（:8）与 `<atomic>`（:11）⇒ 自由函数落此处**零新增依赖** | `include/core/packet.hh:7-11` |
| F-12 | `create_transaction_context(p, tid, pid=0, frag_id=0, frag_total=1)` 与 `get_transaction_context(p)` 均为 `inline` 自由函数，snake_case | `include/ext/transaction_context_ext.hh:73,93-108` |
| F-13 | `Packet::set_transaction_id(uint64_t)` 存在；Fix3 断言 `child->get_transaction_id() == child_tid` | `include/core/packet.hh:95`；`test/test_phase8_performance_stress.cc:246` |

### 问题

一个**零生产派生类**的 Legacy 基类仍在仓库里：它 4 项能力中 3 项（钩子 / 分片 / reset）零有效使用者，唯一有真实断言依赖的是 `createSubTransaction` 的「全局唯一子 TID」契约。同时 4 个零断言空壳测试让它看起来「有覆盖」—— **假覆盖**比无覆盖更危险：它把「有测试」当成事实。

### 不在本 ADR 范围

- **`TransactionInfo` / `TransactionAction` 的去留**：`TransactionAction` 被 T12.7 直接依赖 ⇒ 保留；`TransactionInfo` 无使用者，按 D3 登记为「已知孤儿 API（保留）」，本 ADR 不删。
- **`create_sub_transaction` 的生产宿主**：本 ADR 只保留契约与测试锚点（Fix1/Fix3），**不**为它新增生产调用者（`CacheTLM` 走 Bundle 路径，无 `Packet`）—— 该 API 因此与 `TransactionInfo` 同属「仅测试契约的孤儿 API」。
- **可复用子拓扑机制（原 BlueModule 计划）**：该计划已作废，目标由 `TlmUnit` 体系承接（见 D5）；本 ADR 不含其设计。

---

## Decision（决策）

**D1 — 删除 `include/core/tlm_module.hh`（`TLMModule` 类）整体。**
依据：零生产派生类（F-2）+ 既有 ADR 已标注 Legacy（F-4）+ 其服务对象 Legacy V2 层已删除（F-5）。

**D2 — 唯一仍有真实契约的 `createSubTransaction` 抽为 `include/core/packet.hh` 的自由函数 `create_sub_transaction(Packet*, Packet*)`。**

**保留/删除的判据（按能力，不按 ADR 编号）**：保留的是 **TID 命名空间契约**（子 TID 全局唯一、自 20000 起、避开用户 TID 空间）—— 它是无状态、跨模块的命名约束，重引入成本高且易漂移；删除的是**有状态的缓冲**（`fragment_buffers_` 的 map + `PacketPool` 生命周期管理）—— 它已偏离原设计（F-6）且零使用者，重建成本远低于维护错误实现的成本。

- 计数器 `g_sub_tid` 用 **C++17 `inline` 变量**（**全局命名空间**，与 `create_transaction_context` / `get_transaction_context` 同族；不新开命名空间），**非文件内 `static`**。
  - ⚠️ 澄清：原实现的函数内 `static` 因成员函数隐式 `inline` **已是进程唯一**（vague linkage）⇒ 本项是**风格对齐与防误写**，不是修正既有多实例缺陷（R1 按此口径表述）。
- 自由函数必须 **`inline`**（头文件定义，否则多重定义）。
- 命名用 **snake_case**，与 `create_transaction_context` / `get_transaction_context` 家族同族。
- ⚠️ **行为等价（五条，逐字保留）**：
  1. **先 `fetch_add(1)` 取号，再判空** —— 即使 `parent`/`child` 为 nullptr 也消耗一个 TID（保证 `>= 20000` 断言语义不漂移）；
  2. **守卫形态钉死为 `if (!parent_pkt || !child_pkt) return tid;`**（两参皆判）—— 写成 `if (child)` 会让 `parent == nullptr` 时解引用空指针；
  3. **非空时先 `child->set_transaction_id(tid)`** —— Fix3 断言 `child->get_transaction_id() == child_tid`（F-13），**漏掉此行会让 Fix3 变红**；
  4. `set_transaction_id` 的**级联副作用必须保留**：它除写 `TransactionContextExt` 外还写 `stream_id = tid`（`include/core/packet.hh:95-107`），且在 ext 缺失时**自动创建 ext**（`packet.hh:102-104`）；
  5. `get_transaction_context(child->payload)` **命中则只改 `parent_id`、不改 `transaction_id`**；未命中才 `create_transaction_context(..., tid, parent_tid, 0, 1)`。
     - ⚠️ 因第 4 条的自动创建，`payload != nullptr` 时**必命中** ⇒ `else` 分支实际只在 `payload == nullptr` 时可达（此时 `create_transaction_context` 自身 `if (!p) return nullptr` 空转）。**保留该分支是为了零行为变化，不是因为它有独立意义**。

**D2b — `virtual` → 非虚自由函数：本 ADR 唯一的真实行为变化。**
原 `createSubTransaction` 是 `virtual`（`include/core/tlm_module.hh:56`）。删除基类后无任何派生类 ⇒ **无 override 可丢**，但该变化**不可由机器判据检出**，登记为人工评审项（V-10）。

**D3 — 删除 `struct FragmentBuffer`（`sim_object.hh:50-58`）；保留 `TransactionInfo` + `TransactionAction`，但纠正引证。**

- `FragmentBuffer` 唯一使用者是待删的 `TLMModule`（F-10）⇒ 删。
- `TransactionAction`：`P3.2-T12.7` **直接依赖**其 4 个枚举值（`test/test_p3_2_tlm_integration.cc:126-132`）⇒ 保留。
- `TransactionInfo`：⚠️ **`T12.7` 不使用它**（只断言枚举值）⇒ 保留的真实依据是 `ADR-X.7` 文本登记的动作分类契约类型，**显式登记为「已知孤儿 API（保留，非本 change 删除）」**，不得再以「T12.7 依赖」为理由。
- 同批登记**新增孤儿**（因 `tlm_module.hh:79,86` 删除后生产侧零调用）：`Packet::is_fragmented()`（`packet.hh:142`）与 `Packet::get_group_key()`（`packet.hh:155`）⇒ 与 `TransactionInfo` 同口径登记，不删（删它们会把本 change 扩成「删交易抽象类型」）。

**D4 — 4 个零断言空壳测试的处置（清偿假覆盖）。**

| 测试 | 处置 | 理由 |
|---|---|---|
| `P3.2-T12.5` Fragment Reassembly Buffering | **删** | 零断言；被测能力（分片重组）随基类整体移除 |
| `P3.2-T12.6` TLMModule Reset Cleanup | **删** | 零断言（只 `reset()` + `SUCCEED`）；`do_reset` 随类走 |
| `P3.2-T12.7` TransactionAction Enum | **保留，去 `tlm_module.hh` include** | 测的是 `sim_object.hh` 的枚举，与基类无关 |
| `P3.2-T12.3`（标题 `TLMModule Inheritance and Setup`，实际测 `CrossbarTLM`） | **改名** | 删基类后标题在说谎（`test/test_p3_2_tlm_integration.cc:47`）；一行改名 |
| `TestTLM` 类（`test_p3_2_tlm_integration.cc:24-41`） | **删** | T12.5/T12.6 删后无使用者；其 `hop_count` 一并删 |
| `Phase8TestTLM` 的 `hop_count`（`test_phase8_performance_stress.cc:23,26`） | **删** | 全文件只写不读 |
| `Fix1` / `Fix3` | **改写**：调 `create_sub_transaction`；**标题 / GIVEN 串去 `TLMModule` 字样**（`test_phase8_performance_stress.cc:161-162` / `:219-221`） | 4 条 + 5 条真断言原样保留 |
| `Fix2` Reset Ordering | **改写**：`Phase8TestTLM` 改派生 `SimObject`；**标题 / GIVEN 串去 `TLMModule` 字样**（`:198-200`）；标题收窄 | 断言测的是 `SimObject::reset`；标题现称「Fragment Buffers Cleared」但 GIVEN 是「no pending state」，从未测过片缓冲清理 ⇒ 改名以免永久化错误承诺 |
| `test/test_p3_2_tlm_integration.cc:7` 文件头注释 | **改写** | 注释含 `TLMModule` 字样（「保留 TestTLM (TLMModule 派生类)」）⇒ 否则 V-2 恒红 |
| `test/test_phase6_regression.cc:298` 注释 | **改写** | 注释指向已删类（「错误注入测试应在 TLMModule 派生类中覆盖」）⇒ 否则 V-2 恒红 |

⇒ **不补断言，而删空壳**：给已删能力补断言等于为已移除的 Legacy 能力重新造实现。

**D5 — 与 `TlmUnit` 体系（`ADR-X.20`）的关系：删除独立、目标承接、逐步清退。**
`TLMModule` 是 `SimObject` 派生（Legacy 叶子基类），而 `TlmUnit`（`ADR-X.20`）是 `SimModule` 派生（容器/事务边界）—— 语义不同、注册表不同。本 ADR 的**删除动作**独立于 `TlmUnit` 的落地进度（可独立 revert），两者**串行推进**以免回归面叠加。
⚠️ **目标承接关系（2026-12-03 修订）**：原 BlueModule 计划（`ADR-X.18`，未签发）**已作废**；可复用子拓扑的目标由 `TlmUnit` 体系承接（`ADR-X.20` D8 / 真源 `15-tlm-unit-architecture.md` §3.3）。因此本 ADR 删除 `TLMModule` 后，**不再有 BlueModule 承载容器语义**；后续业务拓扑一律基于 `TlmUnit` 子类。**本 ADR 不改变**其 D1~D4 的删除结论，也不重开 ADR 序号决策。

---

## 选项对比

| 选项 | 结论 | 理由 |
|---|---|---|
| **A. 删基类 + 抽自由函数（选中）** | ✅ 采用 | 零生产派生类；唯一有价值契约（全局唯一子 TID）以**零新增依赖**落 `packet.hh`（F-11）；每步可独立 revert |
| **B. 保留基类，只删空壳测试 / 补断言** | ❌ 不采用 | 基类已无生产使用者且分片实现偏离原 ADR（F-6）⇒ 保留 = 维护死代码；补断言 = 为已删能力重造实现 |
| **C. 把 `createSubTransaction` 并入 `SimObject` 基类** | ❌ 不采用 | `SimObject` 是**所有**模块的基类（`ChStreamModuleBase`、`SimModule` 容器、RTL 包装类都经它派生）⇒ 把 `Packet*` 级 TID 分配塞进基类，等于让**非交易型模块**也背上子事务语义；且会让 `sim_object.hh` 新增对 `ext/transaction_context_ext.hh` 的依赖（该头是全仓 include 面最广的文件）。⚠️ 理由**不是**「污染基类」—— `sim_object.hh:32-58` 本就放着 `TransactionAction`/`TransactionInfo` |
| **D. 把 `createSubTransaction` 下沉到 `CacheTLM` 等具体模块** | ❌ 不采用 | **不适用**：`CacheTLM : ChStreamModuleBase` 走 Bundle 路径，链路里没有 `Packet`（`test/test_p3_2_tlm_integration.cc:67-69` 用 `CacheReqBundle`）⇒ `create_sub_transaction(Packet*, Packet*)` 在 ChStream 路径上无宿主。⚠️ 理由**不是**「复制实现」—— 只有一份 `CacheTLM`，无从复制 |
| **E. 保持现状（仅登记为已知遗留）** | ❌ 不采用 | 4 个空壳测试是**真实测试债**（假覆盖）；ADR 引用悬空（5 份 ADR + SUMMARY）会持续误导审计 |
| **F. 做成 `ChStreamModuleBase` 的成员** | ❌ 不采用 | 比 C 好（不碰容器），比 A 差：会让**所有** ChStream 模块链上 `ext/` 依赖，且 `Packet*` 签名与 Bundle 路径语义不搭 |

---

## Consequences（后果 / 代价）

### 正面

- 移除一个零生产派生类的 Legacy 基类，减少「看起来可用实则无对象」的 API 面。
- 唯一有价值的子 TID 契约以**自由函数**保留，且 `packet.hh` 零新增 include ⇒ 无构建影响。
- 4 个零断言空壳测试清偿 ⇒ 把「假覆盖归零」变成**正向判据**（Verification V-7）。

### 负面 / 代价

- 5 份 ADR（X.1 / X.3 / X.6 / X.7 / X.8）+ `ADR-X-SUMMARY` 出现历史引用悬空 ⇒ 须逐份追加 `## Status Update`（ADR 不可变，只追加）。
- 真源 `docs/architecture/02-transaction-architecture.md` 的类层次图、代码示例与分片能力描述含 `TLMModule` / 已不存在的重组实现 ⇒ 须同步改写（含 §6.3 / §8）。
- 文档面另有 3 处悬空引用须改写（否则 V-9 的两道闸红）：`docs/ONBOARDING.md:53` / `:134`（裸路径经 `INCLUDE_PATH_PREFIXES` 解析到 `include/core/tlm_module.hh`）、`include/core/AGENTS.md:36`（该行须含「已删除」等 `ANNOTATIONS` 标记，或删除该行）。
- 2 个测试文件 + 1 处代码注释需改写。
- **真实行为变化一处**：`virtual` → 非虚自由函数（D2b），不可由机器判据检出。

⚠️ **范围外残留（不在本 change 处理）**：真源 02 仍含其他已不存在的类名 —— §7.1 的 Legacy V2 类（`CPUSim` / `CrossbarTLMV2` / `CacheV2` / `MemoryTLMV2`）与 §2 图 / §4.3 的 `RTLModule`（代码中零命中）。同类残留另见 `docs/architecture/03-error-debug-architecture.md:705,762`、`04-reset-checkpoint-architecture.md:689-785`、`11-coherence-domain-readiness.md:94`（`class ...V2 : public TLMModule` 样例，且 `04` 引用的 `TLMModule::save_snapshot` 在当前实现中亦不存在）。它们与本次删除决策无关，另行登记，不在本 ADR 的删除范围。

### 风险

| # | 风险 | 缓解 |
|---|---|---|
| R1 | 实现者把 `g_sub_tid` 误写成文件内 `static` ⇒ 跨 TU 多实例 ⇒ Fix1「全局唯一」红 | C++17 `inline` 变量；V-3 判据锁定。⚠️ 注：原实现的函数内 `static` 本就因成员函数隐式 `inline` 而进程唯一 ⇒ 本项是**防误写**，非修正既有缺陷 |
| R2 | 抽取时改变 TID 分配行为（漏 `set_transaction_id` / 改判空顺序 / 漏 `stream_id` 级联） | D2 逐字等价五条 + V-4 判据锁定 |
| R3 | 删空壳测试被误读为「覆盖率下降」 | 本 ADR 登记空壳性质；V-7 把「假覆盖归零」变成正向判据 |

### 回滚路径

纯删除 + 一处新增自由函数；实施按「先加后删」分步 commit ⇒ 单步 revert 即可回到现状。无数据迁移。

---

## Verification（可勾选验收判据）

- [x] **V-1**：`include/core/tlm_module.hh` 文件不存在；`grep -rn "tlm_module\.hh" include/ src/ test/ examples/` = 0。
- [x] **V-2**：`grep -rn "\bTLMModule\b" include/ src/ test/ examples/` = 0 —— 其中 `test/test_phase6_regression.cc:298` 的注释改写与 D4 列出的标题/GIVEN/文件头注释改写**列为交付项**（不是豁免）；grep 面**不含** `docs-archived/` / `docs/archive/`（已归档件不改）。
- ⛔ ~~**V-3（A2 撤回，不再适用）**~~：`create_sub_transaction(Packet*, Packet*)` 存在于 `include/core/packet.hh` 且为 **`inline`**；`g_sub_tid` 为**全局命名空间**的 `inline std::atomic<uint64_t>`（**非 `static`**）。
- ⛔ ~~**V-4（A2 撤回，不再适用）**~~：`include/core/packet.hh` **零新增 include**（`ext/transaction_context_ext.hh` + `<atomic>` 本已存在）；自由函数体保留 D2 的五条行为，其中**守卫形态必须为 `if (!parent_pkt || !child_pkt) return tid;`**（源码级断言，防 `parent == nullptr` 解引用）。
- ⛔ ~~**V-5（A2 撤回，不再适用）**~~：Fix1 的 4 条断言仍绿（含 `child_tids[0] >= 20000` 与两两不等）；Fix3 的 5 条断言仍绿（含 `child->get_transaction_id() == child_tid` 与 `ext->parent_id == parent_tid`）。
- [x] **V-6**：`P3.2-T12.7`（`TransactionAction` 枚举）仍绿。
- [x] **V-7**（假覆盖清偿，**按具名用例判定**）：`P3.2-T12.5` / `P3.2-T12.6` 已不存在；`Fix1` / `Fix2` / `Fix3` 各含 ≥1 条 `REQUIRE`；`P3.2-T12.3` 标题不再含 `TLMModule`。⚠️ `T10.3`（`test_phase8_performance_stress.cc:121-157`，零 `REQUIRE`）是**既有测试债，不在本 change 判定范围**（另立 change），不得据此判本项失败。
- [x] **V-8**：`struct FragmentBuffer` 已从 `include/core/sim_object.hh` 移除；`TransactionInfo` + `TransactionAction` 仍保留；`Packet::is_fragmented` / `get_group_key` 按 D3 登记为孤儿（保留）；5 份 ADR + `ADR-X-SUMMARY.md` 均已追加 `## Status Update`（ADR 正文零 diff）；真源 `docs/architecture/02-transaction-architecture.md` 的类层次图、代码示例、§6.3 / §8 的分片能力描述均不再含 `TLMModule` 或「TLM 侧自动重组」；`docs/ONBOARDING.md:53` / `:134` 与 `include/core/AGENTS.md:36` 已改写（后者含 `ANNOTATIONS` 标记或已删除该行）。
- [x] **V-9**（回归 + 闸）：`./build.sh && ./test.sh` 全绿；`bash scripts/test/docs_sync_check.sh --strict` + `python3 scripts/test/agents_md_lint.py --all --strict` 通过。
- ⛔ ~~**V-10（A2 撤回，不再适用）**~~（人工评审项，不可机判）：确认 `create_sub_transaction` 为**非虚**自由函数，且该变化已在本 ADR 登记（D2b）—— 无派生类可丢 override。

- [x] **V-5'（A2 替代判据）**：`Fix1` 的 4 条真断言与 `Fix3` 真断言仍绿（child != 0 / child != parent / `child->get_transaction_id() == child_tid` / `child_block.parent == parent_tid` / `tracker.contains(child_tid)`）；测试迁移到 `TransactionTracker::allocate_handle()` / `split_transaction()` + `TxnBlock` 投影（`replace_txn_block` / `set_transaction_id`）。
---

## 关联

- **取代/修正**：`ADR-X.7`（决策 1 的**载体**选择 —— 钩子 API `onTransactionStart/Hop/End` **整体删除、零使用者、不重建**）；`ADR-X.8`（§2 三能力逐项定性：**可识别分片 → 保留**（标识字段）、**重组 → 移除**（`FragmentBuffer` / `processWithFragmentation` / `onFragmentGroupComplete`）、**追踪 → 仅保留 API 骨架**（`TransactionTracker` 在 `src/` 零调用、细粒度分支未实现）；§3 的**标识字段与分片谓词**仍有效（⚠️ `get_group_key()` 的重组分组用途随载体归零，按 D3 孤儿同口径登记）；RTL 侧「简单透传、不感知交易」原则仍有效；生产侧由 **Bundle 字段承载标识**、`FragmentMapper` 做 **Packet↔Beat 转写**；⚠️ **本仓无「事务分片」统一重组器**（`NICTLM::reassemble` 是 flit 层另一语义），不得表述为「生产侧仍有事务分片重组实现」）
- **引用**：`ADR-X.6`（子 TID 计数器登记）；`ADR-X.1`（TID 空间）；`ADR-X.3`（reset 策略中的 `TLMModule::do_reset` 示例）
- **真源**：`docs/architecture/02-transaction-architecture.md`
- **相邻 change**：`cpptlm-tlm-unit-kernel`（`ADR-X.20`，`TlmUnit` 体系；本 ADR 的删除动作与其串行推进、目标承接见 D5）

## Status Update

- **2026-12-01 · 措辞收窄（无决策变更）**：关联章对 `ADR-X.8` 的处置表述精确化为「**§2 三能力逐项**：可识别分片→保留 / 重组→移除 / 追踪→仅骨架；§3 标识字段与谓词有效（`get_group_key` 重组用途归零）；RTL 侧透传原则有效；生产侧标识由 **Bundle 字段**承载、**`FragmentMapper`** 转写；**本仓无事务分片统一重组器**」。决策条目 D1–D5、选项对比、Verification 均未变更。
- **2026-12-01 · 真源 02 口径收窄**：§6.3 新增「分片元数据的真实通路」背景段并修正两条绝对断言 —— ① 重组限定为「**事务分片（`parent_id`/`fragment_id` 语义）**」；`NICTLM::reassemble`（flit 层）属另一层，不并入；② 框架层追踪改为「**骨架、`src/` 未接线**」（`TransactionTracker` 零生产调用，`record_hop` 不读 `enable_fine_grained_`）。§8 表格行同步。
- 本 ADR 为 Proposed；实施 change 立项后由 planner 回填 AC 编号。
- **2026-12-01 · 与 `ADR-X.20` 的口径对齐**：`ADR-X.20` D6 引入框架层 `TxnBoundary` 做**机械拆分/重组**（新设计，非复活 `FragmentBuffer`）。本条「本仓无事务分片统一重组器」应读作「**当前**不存在」；`ADR-X.20` 是**未来**机制，不改变本 ADR D1/D3 的删除结论。
- **2026-12-03 · D5 改写：BlueModule 计划作废，目标由 `TlmUnit` 承接（D5 表述变更，D1~D4 决策不变）**：原 BlueModule 计划（`ADR-X.18`，未签发）已作废（`ADR-X.20` Status Update 2026-12-03），可复用子拓扑目标由 `TlmUnit` 体系承接。D5 标题与正文由「与 BlueModule change 的关系：独立、串行、零技术耦合」改为「与 `TlmUnit` 体系的关系：删除独立、目标承接、逐步清退」；删除范围（D1~D4）、Verification 判据均未变更。相邻 change 引用同步更新为 `cpptlm-tlm-unit-kernel`。
  - ⚠️ **清退时序**：`TLMModule` 的删除动作可在 `TlmUnit` P1 契约层落地后**独立执行**（无需等 P5/P6 生产接线），但**新增业务代码不得**在两者并存的窗口期新增 `TLMModule` 派生（真源 `15-tlm-unit-architecture.md` §7 实施路径纪律）。
- **2026-12-04 · `ADR-X.18` 编号复用后的序号陈述更正（无决策变更）**：
  - ⚠️ 本 ADR 的 Metadata「序号说明」（`:14`）与 D5 相关段（`:100`）曾写「`ADR-X.18` 为已被取代的 BlueModule 计划**保留**（未签发）」/「原 BlueModule 计划（`ADR-X.18`，未签发）已作废」。⇒ **自 2026-12-04 起该「保留」表述不再准确**：编号 `X.18` 已由 **`ADR-X.18-tlm-unit-forward-direction-contract.md`（TlmUnit 转发与方向契约）占用**；`ADR-X.20` 的 `## Status Update` 2026-12-04 条目已同步解除该占位登记。
  - **仍然成立的历史事实**（本条不推翻）：BlueModule 计划**从未签发 ADR**、其计划文件 `.rddf/plans/20261201-blueprint-module-unification.md` **已删除**、其「可复用子拓扑」目标由 `TlmUnit` 体系承接。⇒ 读上述两处时，「`ADR-X.18`」应理解为「**原拟编号占位（从未落地）**」，而当前 `X.18` 号文件是另一份 ADR。
  - **对本 ADR 决策的影响**：**无**。D1~D4 的 `TLMModule` 删除范围、D5 的「清退时序 = `TlmUnit` P1 契约层落地后可独立执行」、Verification 判据集合均不变。
  - ⚠️ **对下游规划的提醒**：本 ADR 仍是 **Proposed** 且 Legacy 清退正在规划中 ⇒ 若清退工作引用「X.18」，SHALL 以**文件名**而非编号为准（`ADR-X.18-tlm-module-legacy-removal.md` 不存在；X.19 是本文件，X.18 是转发契约）。
- **2026-12-16 · A2 收窄：撤回 D2/D2b 与 V-3/V-4/V-5/V-10，只保留删除面（用户裁决）**：
  - **冲突依据**：`ADR-X.20`（2026-12-02 已 Accepted）D2/D3 + V-17 确立事务身份唯一真源 = `TransactionTracker` 全局单调 `handle`（单写者、无第二分配器）；`ADR-X.7` 2026-12-02 SU 已明文「`g_sub_tid{20000}` 不得再作为新增子事务 id 的实现依据；正式取代待 `ADR-X.20` 转已决后另行裁决」。`ADR-X.20` 已转 Accepted ⇒ 该条件成立；删除前（2026-12-16 前）的 `include/core/tlm_module.hh:58-74` 的 `createSubTransaction` 也已改走 `allocate_handle()` + `upsert` + `link_transactions`（零生产调用者，仅测试调用）。⇒ 按原 D2 抽 `create_sub_transaction` + 保留 `g_sub_tid{20000}` 会重新引入第二分配器，与 `A-6④` / `A-31③` / V-14 / V-17 正面冲突。
  - **本 ADR 决策收窄（A2）**：**撤回 D2（抽自由函数）与 D2b（`virtual` → 非虚自由函数）**；不新增 `create_sub_transaction`，**不保留 `g_sub_tid{20000}`**。子事务身份统一走 `ADR-X.20` 的全局 `handle`（`TransactionTracker::allocate_handle()` / `split_transaction()` + `TxnBlock` + `upsert`/`link_transactions`）。**D1（删 `TLMModule`）/ D3（删 `FragmentBuffer`、保留 `TransactionInfo` + `TransactionAction`、`Packet::is_fragmented`/`get_group_key` 登记为孤儿保留）/ D5（接 `TlmUnit` 体系）不变；D4 的处置原则不变（删空壳 T12.5/T12.6、T12.3 改名、Fix2 改派生 `SimObject`），但 `Fix1`/`Fix3` 的实施目标 API 按本节重写**。
  - **失效条款清单（A2）**：本 ADR 正文的标题（「子事务 TID 契约抽为框架层自由函数」）、选项对比的选项 A「删基类 + 抽自由函数（选中）」、Consequences 正面第 2 条（自由函数保留）、负面「真实行为变化 D2b」、风险 R1/R2、回滚路径「纯删除 + 一处新增自由函数」、**「不在本 ADR 范围」第 2 条（`create_sub_transaction` 的生产宿主）** 均随 A2 **失效**；回滚路径改为「**纯删除，单步 revert 即可**」。D2/D2b 撤回；D1/D3/D4（目标 API 重写）/D5 有效。**现行采用 = 选项 A 的删除面子集（D1+D3+D4+D5）；D2 相关取舍不再适用。**
  - **判据重写**：**V-3 / V-4 / V-5 / V-10 撤回（不再适用）**；V-1 / V-2 / V-6 / V-7 / V-9 不变；V-8 在原有文档面要求外，`docs/architecture/02-transaction-architecture.md` 不再出现 `create_sub_transaction` / `g_sub_tid`（其中 SUMMARY 的「追加 `## Status Update`」按 `ADR-X-SUMMARY` 自身 v8.0 纪律改为更新其摘要行，不新增 SU 段）；测试处置按 A2 迁移 —— `A-6④` 改为「`include/core/tlm_module.hh` 不存在 + `include/`/`src/`/`test/` 全树无 `g_sub_tid` + `allocate_handle()` 定义点唯一」；`A-31③` 迁到 `TransactionTracker::split_transaction`（或 `allocate_handle` + `upsert` + `link_transactions`）并保留「非孤儿 / 父子关联 / 20000 边界不撞号 / 水位不因 B 空间跳升到 ≥20001（仅按实际分配推进）」；`Fix1`/`Fix3` 改调 `TransactionTracker` API；`Fix2` 改派生 `SimObject`。
  - **V-5'（A2 替代判据，前瞻）**：`Fix1` 的 4 条真断言与 `Fix3` 的真断言（child != 0 / child != parent / `child->get_transaction_id() == child_tid` / `child_block.parent == parent_tid` / `tracker.contains(child_tid)`）仍绿（`TransactionContextExt` 身份字段已退役，现断言在 `TxnBlock` 上）；测试迁移必须同时写 `TxnBlock` 投影（`replace_txn_block` / `set_transaction_id`），否则 `child->get_transaction_id() == child_tid` 不成立。
  - **未来**：若 P5/P6 迁移出现真实 `Packet` 路径子事务调用者，再按需以 `TransactionTracker` 原语组合并另立契约，本 ADR 不预置无调用者 API。
  - **关闭联动**：`ADR-X.7` 2026-12-16 SU 已落盘（`g_sub_tid{20000}` B 空间已正式退役）；本 ADR 删除面落地并归档后，由 architect 在 `ADR-X.20` 追加 SU 记 V-14 仓级② 闭环（并记 B 空间退役取代 `ADR-X.20` 正文「并存登记」行）。

- **2026-12-16 · A2 实施收口回填（Verification 逐条取证；无决策变更）**：change `cpptlm-tlm-module-legacy-cleanup` 已实施并归档（`openspec/changes/archive/2026-12-16-cpptlm-tlm-module-legacy-cleanup/`，验收报告 `.rddf/reviews/cpptlm-tlm-module-legacy-cleanup-verify.md`，15/15 AC PASS）。本 ADR Status 转 **Accepted**；Verification 章按 2026-12-16 A2 SU「判据重写」回填：
  - **已勾（有效判据）**：V-1（`include/core/tlm_module.hh` 不存在；`grep -rn "tlm_module\.hh\|TLMModule" include src test examples` = 0）· V-2（同前 grep TLMModule = 0）· V-6（`P3.2-T12.7` 仍绿，`*T12*` 3 cases / 13 assertions）· V-7（`T12.5`/`T12.6` 已不存在；`Fix1`/`Fix2`/`Fix3` 各含 ≥1 `REQUIRE`；`Fix*` 3 cases / 13 assertions；`T12.3` 标题无 `TLMModule`）· V-8（`FragmentBuffer` 已从 `include/core/sim_object.hh` 移除；`TransactionInfo` / `TransactionAction` / `Packet::is_fragmented` / `Packet::get_group_key` 保留为孤儿；5 份 ADR SU + `ADR-X-SUMMARY` 摘要行已同步；`docs/architecture/02` 无 `TLMModule`/`create_sub_transaction`/`g_sub_tid`；`docs/ONBOARDING.md` / `include/core/AGENTS.md` 已改写）· V-9（构建/测试绿 + `docs_sync_check.sh --strict` / `agents_md_lint.py --all --strict` 通过）· **V-5'**（`Fix*` 3/13 + `[tlm_unit]` 166 cases / 1436 assertions 绿；测试迁到 `TransactionTracker::allocate_handle()` / `split_transaction()` + `TxnBlock`）。
  - **撤回（不再适用）**：V-3 / V-4 / V-5 / V-10（A2 撤回 D2/D2b 的直接后果，见 2026-12-16 A2 SU）。
  - **证据**：实现 commit `f76e1852`；测试迁移 commit 同批；`grep -rn "TLMModule\|FragmentBuffer\|g_sub_tid\|create_sub_transaction" include src test examples` = 0；`allocate_handle()` 定义点唯一（1 处）。
