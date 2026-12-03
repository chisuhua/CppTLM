# 架构审稿报告 — `cpptlm-tlm-unit-kernel`（实现面）

- **被审对象**: OpenSpec change `cpptlm-tlm-unit-kernel`（ADR-X.20 Phase 1 实现）的**增量 diff**
- **审查者**: `critic`（`review_profile: arch, plan, build`）
- **轮次**: 2 轮（第 1 轮 REJECT / 第 2 轮 APPROVE）
- **基线（钉死）**: `3735f9fdb684d03a2c0720f8eb3f8f36aeed6b1f`
- **最终 commit**: `b3c40f78`（分支 `openspec/cpptlm-tlm-unit-kernel`，未 push）
- **日期**: 2026-12-03
- **产物归属**: builder 收口时从 critic 输出誊写（审查者只读）


> ⚠️ **归档注记（2026-12-03）**：本报告审稿时的 change 路径为 `openspec/changes/cpptlm-tlm-unit-kernel/`；该 change 已归档 ⇒ 现路径 = **`openspec/changes/archive/2026-12-03-cpptlm-tlm-unit-kernel/`**。报告正文保留当时的路径措辞（历史记录不改写）。
---

## 〇 · 意图检查点处置

| 项 | 处置 |
|---|---|
| 意图陈述 | 把仓内并存的三套事务身份收敛为「唯一真源 `TransactionTracker` + 唯一投影 `TxnBlock`」，并落地 `TlmUnit` 边界与边界 codec，使身份不变式违反在仿真期 fail-loud（而非静默错链 / 后续 UAF）；范围 = ADR Phase 1（P2~P6 不动） |
| 是否存在 ≥2 种合理解读 | 否（ADR-X.20 已 Accepted，判据全在 proposal.md `## Acceptance`） |
| 是否调用 `question` | 是 —— BLOCKER 的修法涉及两段**互相冲突**的已签批 ADR 条款（`ADR-X.7` SU 的生效条件 vs「正式取代待另行裁决」），已在实现前向用户列出 A/A′/B/C/D 五条候选路径并请其裁决 |
| 是否先行调 metis | 否（歧义已由用户裁决 + critic 审稿覆盖） |
| 范围边界 | Phase 1；聚合 / `TxnBoundary` / 时间层 / 流水化叶子包壳 / 容器迁移 / RTL 拍字段改名均**明确不做**（critic 复审确认 `scope_exceeded: false`） |

---

## 一 · 第 1 轮（REJECT / mergeable: no）

### BLOCKER（1 条）

**`include/core/tlm_module.hh:56-67` — `createSubTransaction` 保留第二分配器**

- 该函数用函数内 `static std::atomic<uint64_t> g_sub_tid{20000}`（`ADR-X.7` 的 B 空间）签发子事务 id，并写入 `TxnBlock.handle`（`ADR-X.20` 的唯一投影）⇒ 两个 id 空间被**静默合并**。
- 冲突面三处：① `ADR-X.7 ## Status Update`（2026-12-02，已签批）生效条件「自本修订起，`g_sub_tid{20000}` 契约**不得再作为新增子事务 id 的实现依据**（新增子事务的 id 走 `ADR-X.20` 的全局 `handle`）」；② `ADR-X.20` 关联章「两个 id 空间并存登记，**不静默合并**（合并需另案）」；③ proposal A-31③「同一进程内 handle 全局唯一」。
- 危害链：① 合法子事务经 `decode_external_response` 被**误判孤儿**（fail-loud 误杀）；② 被 `decode_external_request` 的 `upsert` 吸收 ⇒ `next_issued_` 抬到 ≥20001 ⇒ **A-20 三态判别对低段 handle 退化为恒真**；③ tracker 计数涨到 20000 后与 B 空间撞号 ⇒ 同 key 重复 upsert **静默覆盖**他人账本条目（= intent 要消灭的「静默错链」）。

### SHOULD_FIX（2 条）

1. `include/tlm/traffic_gen_tlm.hh:48,406` — `issued_` 从 0 起 ⇒ 首笔请求 `txn_handle == 0`，与新契约（0 = 「未携带」哨兵，V-21 / A-4）冲突；同族 `CPUTLM::next_txn_id_` 从 1 起。
2. `openspec/changes/cpptlm-tlm-unit-kernel/design.md` §9 — 遗漏登记「生产 ChStream 签发方仍向 `txn_handle` 写模块私有 id ⇒ 唯一真源目前**只在 codec 路径成立**」。

### NITS（2 条）

1. `include/rtl/fragment_mapper.hh:66,97` — 对 `sibling_total == 0` / `fragment_total == 0` 静默修复为 1（RTL 缝，ADR 明文 Phase 1 不改名）。
2. `include/core/txn_block.hh:120-132` — `narrow8/narrow16` 抛 `std::runtime_error` 而非 `TlmUnitBoundaryError`。

### 处置

| 项 | 处置 |
|---|---|
| BLOCKER | ✅ **已闭合**（见 §二） |
| SHOULD_FIX 1 | ✅ 已修：`traffic_gen_tlm` 写 `issued_ + 1`（handle 从 1 起），`issued_` 计数语义不变 |
| SHOULD_FIX 2 | ✅ 已登记：`design.md` §9 新增该条 |
| NITS | ✅ 已登记：`design.md` §9（RTL 拍缝归「RTL 拍字段改名」独立 change；异常类型归 P2/独立 change，因 `to_block(bundle)` 无 `unit_name` 形参 ⇒ 改唯一转换对签名会波及全部调用点） |

---

## 二 · 第 2 轮（APPROVE / mergeable: yes）

**结论**：0 BLOCKER、0 SHOULD_FIX、2 NITS。`scope_exceeded: false`（唯一越界条目见 NIT-2，已单独标注 `scope_exceeded: true`）。

### BLOCKER 闭合证据（critic 实读核实）

| 闭合面 | 证据 |
|---|---|
| 分配器已切换 | `include/core/tlm_module.hh:62` 改走 `TransactionTracker::instance().allocate_handle()`；全树 `g_sub_tid` 仅剩注释提及，生产代码零残留 |
| ADR 纪律 | 本轮 diff **未触碰任何 ADR 正文 / Status Update**（真源 3 不可变）；`design.md` 只登记实现侧事实，**不代裁**「正式取代」 |
| 无第二分配器 | 全 `include/` 扫 `.handle =` 写入点逐个归类（codec ingress / `packet.hh` 投影 API / `cpu_tlm`+`stub_cache_core` 模块私有 id / `fragment_mapper` RTL 拍缝）⇒ 无 B 空间残留；`uint64_t allocate_handle()` 定义点全树唯一（CEP `sharer_tracker.hh` 的 `snoop_handle_t` 属另一 id 域） |
| `upsert`/`link` 顺序 | allocate → `upsert(child)` → `replace_txn_block` → `link_transactions`；父不在账本时 link 静默 no-op 但**不留不一致**（子的 `parent` 已 upsert 落账；`remove()` / `check_parent_completion_locked` 对缺失父 null-safe；`get_children` 对未登记父返回空集） |
| 3 条新用例可证伪 | A-6④ 抓「整体回退」；A-31③ 的 `contains` + `classify_handle==InLedger` + `decode_external_response` NOTHROW 抓「换分配器但不登记」（孤儿面）；水位断言抓「换分配器但仍 upsert」（水位污染面） |
| 本轮增量未引入新 BLOCKER | ① `traffic_gen_tlm` 基数 0→1：响应匹配是回声式（`txn_issue_time_` 以写入值建键、以回声值查找）⇒ 内部自洽；`issued()` 计数语义不变；CEP 对拍/复现两侧只消费 `issued()` 与地址序列，无测试断言首笔 handle == 0。② 新增 include 无循环依赖：`framework/transaction_tracker.hh` 仅依赖 `core/txn_block.hh`，framework 内无 `tlm_module.hh` 反向边；`core/`→`framework/` 同型边 `core/packet.hh:11` 已先例 |

### NITS（第 2 轮）

| # | 内容 | 处置 |
|---|---|---|
| 1 | 第 2 轮新加的「越过 20000 后 upsert 不静默覆盖」用例断言的是**不同 key** 互不覆盖（平凡为真），未触及同 key 重复 upsert 刷新分支 ⇒ 更接近仪式性锚点 | ✅ **已修**：改为两个有判别力的用例 —— ① 「边界 handle（=20000）在账本内 ⇒ 判 `InLedger` 而非 `Unknown`」（旧实现下该 id 从不入账本 ⇒ 必被判孤儿）；② 「子事务 handle 与 tracker 分配不撞号」（把 tracker 计数置于 20000，使两路分配落到同一点 ⇒ 旧实现下 `child_handle == tracker_handle` ⇒ 静默覆盖）。**变异实测可红**（3 红） |
| 2 | `.rddf/improvements/cpptlm-tlm-module-legacy-cleanup.md:32,43` 的前提表仍以「`createSubTransaction` + `g_sub_tid{20000}`」描述现状 ⇒ 本轮后已事实性过时 | ⛔ **范围外**（`scope_exceeded: true`）⇒ 不进返工队列，记 backlog：pick up 该 improvement 时须先刷新前提表 |

---

## 三 · 审稿结论

**APPROVE_WITH_CONDITIONS → 最终 APPROVE**（`mergeable: yes`）。

- 第 1 轮的 BLOCKER 已闭合并经第 2 轮复审确认闭合；
- 2 条 SHOULD_FIX 已处置（1 修 / 1 登记）；
- 4 条 NITS 全部处置（3 登记 / 1 修；1 条范围外记 backlog）；
- 本轮增量未引入新 BLOCKER。

**已用预算**：critic 2/2 轮（用满）。后续若需再审，本 change 超出单 change 的 critic 预算上限。

---

## 四 · 与验收报告的关系

本报告只覆盖**架构方向与关键决策**的一致性（critic 面）；逐条 AC 的工具证据、边界与错误路径、sanitizer 形态、遗留清扫见 `.rddf/reviews/cpptlm-tlm-unit-kernel-verify.md`（verifier 面，结论 **PASS，A-1~A-31 31/31**）。

两份报告共同覆盖 builder 的固定审查义务：
- **critic**（架构面）：2 轮（REJECT → APPROVE），BLOCKER 全闭合并经复审确认；
- **verifier**（逐 change 验收）：本地验收第 1 轮，PASS。

⚠️ **归档前置**：`openspec/changes/cpptlm-tlm-unit-kernel/tasks.md` 已 8/8 全勾，但 `iteration.json` 的 `tasks_done` 仍为 0（`rddf` CLI 从主仓读未合并前的 `tasks.md`）⇒ 合并到主仓后需由 `rddf` CLI 刷新，`rdd-verifier` skill 的 archive-gate 方能触发。
