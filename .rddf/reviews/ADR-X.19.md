# 审稿报告 — `ADR-X.19-tlm-module-legacy-removal.md`

- **ADR**: `docs-archived/adr/ADR-X.19-tlm-module-legacy-removal.md`
- **Status 转换**: `Draft` → **`Proposed`**
- **日期**: 2026-12-01
- **审查者**: oracle（先行）→ critic（复审）
- **审查轮次**: oracle 1 轮（REJECT，findings 逐条修订）+ critic 1 轮（APPROVE_WITH_CONDITIONS，0 BLOCKER）· **未触发复审**（按评审预算：只有 BLOCKER 触发返工与复审）
- **产物归属**: architect 收口时从两份审稿输出誊写（审查者本身只读）

---

## 〇 · 意图检查点处置（§oracle 调用前）

| 项 | 处置 |
|---|---|
| 意图陈述 | 「移除零生产派生类的 Legacy V2 遗留基类 `TLMModule`；把唯一有价值契约（全局唯一子 TID）抽为框架层自由函数；清偿 4 个零断言空壳测试」—— 要解决的问题 + 范围边界（IN/OUT 见 ADR Metadata）在送入 oracle 前写定 |
| 是否存在 ≥2 种合理解读 | 否（取舍由 ADR 选项对比表承担；architect 的职责即做该取舍） |
| 是否调用 `question` | 否（用户已在 `.rddf/plans/20261201-tlm-module-legacy-cleanup.md` 给出完整意图与范围） |
| 是否先行调 metis | 否（意图已定，歧义与边界已在 ADR「不在本 ADR 范围」与风险表枚举） |
| oracle 判定行原文 | `判定: REJECT` |

---

## 一 · oracle 审查（审查域：其他审查）—— **判定 REJECT**

### 结论要点（4 节摘录）

**根因**：核心决策（D1/D4/D5）站得住，但**决策记录本身不能当真相用** —— 三条判据在删除后的树上恒假或互相矛盾（V-2 / V-7 / V-8），一处事实引证错误（D3 的 T12.7 引证），一处真实语义漂移未登记（`virtual` 消失），且真源 02 仍宣称已删能力存在。

### 高影响建议（H1–H6）—— 逐条处置

| # | 建议 | 处置 |
|:--:|---|---|
| H1 | 重写 V-2/V-7/V-8：V-2 允许 `test_phase6_regression.cc:298` 注释改写；V-7 收窄到具名用例；V-8 补齐 `ONBOARDING.md:53/:134` + `include/core/AGENTS.md:36` | ✅ **已采纳**：V-2 把注释改写列为 D4 交付项；V-7 改为按 Fix1/Fix2/Fix3 各含 ≥1 `REQUIRE` 判定并声明 T10.3 为既有债不在范围；V-8 补齐三处文档面 |
| H2 | 修正 D3 引证：T12.7 只断言枚举，不用 `TransactionInfo` | ✅ **已采纳**：D3 改为「`TransactionAction` 由 T12.7 依赖；`TransactionInfo` 无使用者，登记为已知孤儿」 |
| H3 | D2 等价性清单扩到五条（`stream_id` 级联 / ext 自动创建使 else 分支不可达 / 守卫形态钉死） | ✅ **已采纳**：D2 五条 + 守卫形态 `if (!parent_pkt || !child_pkt) return tid;` 写入 V-4 |
| H4 | 显式登记 `virtual` → 非虚自由函数 | ✅ **已采纳**：新增 D2b + V-10（人工评审项） |
| H5 | 重写真源 02 的 §6.3 / §8（TLM 侧无重组实现，分片元数据由 Bundle + `fragment_mapper` 承载） | ✅ **已采纳**：§6.3 / §8 已改；§4.1 转换型行亦收窄（见 critic SF-1） |
| H6 | 收窄 `ADR-X.8` 处置措辞（仅 TLM 侧重组载体移除，标识设计与透传原则仍有效） | ✅ **已采纳**：关联章改为精确表述 |

### 中等建议（M1–M5）—— 逐条处置

| # | 建议 | 处置 |
|:--:|---|---|
| M1 | 重写选项 C/D 理由（C：`SimObject` 是所有模块基类；D：CacheTLM 走 Bundle 无 `Packet`，不适用） | ✅ **已采纳**（D 的理由按实测 `CacheReqBundle` 写；**C 未采用 oracle 的 `RTLModule` 依据** —— 见下方「审查者事实勘误」） |
| M2 | D5 补命名耦合边界（不重开 BlueModule 定名决策） | ✅ **已采纳** |
| M3 | D2 补「保留/删除」按能力的判据 + `Packet::is_fragmented`/`get_group_key` 孤儿登记 | ✅ **已采纳** |
| M4 | D4 补 T12.3 改名（标题含 `TLMModule` 实际测 `CrossbarTLM`） | ✅ **已采纳** |
| M5 | Fix2 标题收窄（从未测片缓冲清理） | ✅ **已采纳** |

### 低优先建议（L1–L4）—— 逐条处置

| # | 建议 | 处置 |
|:--:|---|---|
| L1 | V-3 追加「自由函数必须 `inline`」 | ✅ **已采纳** |
| L2 | `cpptlm_detail` 命名空间零先例，与「同族」论据不一致 | ✅ **已采纳**：`g_sub_tid` 放**全局命名空间**（与 `create_transaction_context` 同族），ADR 与真源片段同步 |
| L3 | D4 补 `TestTLM` 类 / `hop_count` 删除 | ✅ **已采纳** |
| L4 | 实际跑闸确认悬空引用是否判红 | ✅ **已执行**：读 `docs_sync_check.sh` 的 `path_exists`/`INCLUDE_PATH_PREFIXES` 与 `agents_md_lint.py` 的 `ANNOTATIONS` 机制确认（裸路径经 `include/core/` 前缀解析 ⇒ 删后必红；AGENTS.md 行需含标注词）；两闸当前绿是因文件尚未删，**不作为已通过证据** |

### 审查者事实勘误（architect 记录）

- oracle 的 M1 引证 `include/core/rtl_module.hh` 与 `RTLModule` 在代码中**零命中**（`grep -rn "RTLModule" include/ src/ test/` = 0）⇒ 该依据**未采用**。C 的理由改用可核实事实（`SimObject` 是所有模块基类 + `sim_object.hh` 的 include 面）。
- 该既有文档漂移（真源 02 的 `RTLModule`）已登记为 ADR Consequences 的「范围外残留」。

---

## 二 · critic 审查（profile: arch）—— **APPROVE_WITH_CONDITIONS**

**`mergeable: yes` · `scope_exceeded: false` · 0 BLOCKER**

### BLOCKER（四类判据逐一核过 → 无）

- 与既有 ADR：对 `ADR-X.7` 载体与 `ADR-X.8` 分片的取代走 Status Update 流程，未见绕过修订。
- 决策完备性：选项 A–F、代价、回滚路径齐备。
- 自相矛盾 / 伪决策：D2 五条等价语义与源码逐字吻合，决定可执行。

### SHOULD_FIX（4 条）—— 逐条处置

| # | 建议 | 处置 |
|:--:|---|---|
| SF-1 | 真源 02 §4.1 / §6.2 把 `create_sub_transaction` 写成 CacheTLM 的现行载体，与选项 D 矛盾 | ✅ **已修**：§4.1 改为「当前无生产宿主」；§6.2 加前置说明「当前无生产宿主，仅测试锚点」 |
| SF-2 | D4 未列出 TEST_CASE 标题 / GIVEN 串 / 文件头注释中的 `TLMModule` 字样 | ✅ **已修**：D4 补 `test_phase8:161-162/198-200/219-221` 与 `test_p3_2:7` |
| SF-3 | 取代范围表述：钩子是整体删除（非换载体）；X.8 §2「TLM 侧重组成熟」失效 | ✅ **已修**：Parent 与关联章改为「钩子 API 整体删除、零使用者、不重建」+ X.8 §2 失效 |
| SF-4 | 文档面清单漏 `docs/architecture/03/04/11` 的 Legacy V2 代码样例 | ✅ **已修**：Consequences「范围外残留」点名三处（含 `04` 引用的 `save_snapshot` 在当前实现中不存在） |

### NITS（2 条）—— 逐条处置

| # | 建议 | 处置 |
|:--:|---|---|
| NIT-1 | `create_sub_transaction` 本次后同样零生产调用者，应按同口径登记 | ✅ **已修**：ADR「不在本 ADR 范围」新增该条（与 `TransactionInfo` 同属仅测试契约的孤儿 API） |
| NIT-2 | V-2 的 grep 面未点明不含 `docs-archived/` | ✅ **已修**：V-2 注明不含 `docs-archived/` / `docs/archive/` |

---

## 三 · 收口结论

- **0 BLOCKER**；oracle 的 6 高 + 5 中 + 4 低、critic 的 4 SHOULD_FIX + 2 NITS **全部逐条处置完毕**（含 1 处审查者事实勘误未采用）。
- ADR 状态：`Draft` → **`Proposed`**。
- **未完成项（按流程留给后续阶段）**：关联 change 以 `backlog: cpptlm-tlm-module-legacy-cleanup` 占位，由 planner 立项后回填 AC 编号；5 份历史 ADR 的 `## Status Update` 由实施阶段（builder）在删除动作落地时追加。
- **验证证据待补**：`docs_sync_check.sh --strict` / `agents_md_lint.py --all --strict` 的「删后转绿」须由 builder/verifier 实跑（当前绿不构成证据）。

---

## 四 · 补充审阅（2026-12-01 · 措辞收窄，无决策变更）

**触发**：用户要求把「分片标识设计 / 透传原则 / 生产侧承载」表述精确化，并把分片通路背景写入真源。

**范围**：`ADR-X.19` 关联章 1 条 bullet + `## Status Update`；`docs/architecture/02-transaction-architecture.md` §6.3 背景段 + §8 表格行。D1–D5 / 选项对比 / Verification **零改动**。

### oracle 第 2 轮（聚焦复核）—— 判定 REJECT → 已闭合

| # | finding | 处置 |
|:--:|---|---|
| O2-1 | `02`「TLM 侧**没有**重组器」为**假**：`NICTLM::reassemble`（`src/tlm/nic_tlm.cc:151-205`）是默认构建（mesh 拓扑）下的活跃**flit 层** packet 重组 | ✅ 改为「没有**事务分片**（`parent_id`/`fragment_id` 语义）重组器」，并补 `NICTLM` 属另一层语义（以 flit 聚合、不读 `fragment_*`） |
| O2-2 | `02`「框架层按 `fragment_id` 记录细粒度追踪」**未实现**：`TransactionTracker` 在 `src/` 零调用；`record_hop()` 不读 `enable_fine_grained_` | ✅ 改为「追踪**骨架**、`src/` 未接线；`ADR-X.8` §6 的 `fragment_hop_log` 草图未实现」（§6.3 + §8 同步） |
| O2-3 | 「生产侧由 Bundle 承载标识」易读成「生产侧在分片」：四参分片构造器零调用，生产路径恒 `fragment_total=1` | ✅ 补「字段就位但无产出方」 |
| O2-4 | `HybridCacheWrapper` 是唯一调用方，但仅 `BUILD_RTL=ON` 编译（默认 OFF）、无 config 装配 | ✅ 补构建前提 |
| O2-5 | `ADR-X.8` §2 的「追踪」半块未定性；§3 `get_group_key` 的重组用途随载体归零 | ✅ 关联 bullet 改为三能力逐项定性 + `get_group_key` 按 D3 孤儿同口径 |

**复核基准**（本报告作者已独立核对）：`src/tlm/nic_tlm.cc:151-205`、`include/tlm/nic_tlm.hh:78,133,172`、`include/framework/transaction_tracker.hh:131-143`、`src/` 的 `TransactionTracker` 调用数 = 0、`cache_bundles_tlm.hh:54-57` 调用数 = 0、`CMakeLists.txt` 的 `BUILD_RTL OFF`、`include/chstream_register.hh:287-294` 的 no-op 守卫。

### 实施阶段注意（builder）

1. **`ADR-X.8` 的 Status Update 措辞**：原始计划 `.rddf/plans/20261201-tlm-module-legacy-cleanup.md:134` 写「分片重组能力**整体**移除」——该表述**已过时**，与收窄后的口径冲突。实施时须写「**TLM 侧有状态重组载体移除；§2 追踪仅骨架；§3 标识字段与谓词保留**」，不得写「整体移除」。
2. **疑似无关缺陷（不在本 change 范围）**：`src/rtl/hybrid_cache_wrapper.cc:94` 把 `is_write` 赋值为 `beat.last`，疑似字段错配；建议另立条目核验。
3. **diff 拆分建议**：`02` 的未提交 diff 含此前结构改写（§2 图 / §4.1 / §4.2 / §6.1-6.2）与本轮措辞收窄；若后续需要「仅两处」的 diff 证据，应拆成两个 commit（本报告不代做提交）。

### oracle 第 3 次调用（闭合复审，只验 O2-1~O2-5）—— 判定 **APPROVE**

| # | 结论 |
|:--:|---|
| O2-1 | **PASS** —— `NICTLM::reassemble` 只按 `transaction_id` + `flit_index` 聚合 `NoCFlitBundle`，全文无 `fragment_*` |
| O2-2 | **PASS** —— `src/` 的 `TransactionTracker` 调用 = 0；`record_hop` 不读 `enable_fine_grained_`；`fragment_hop_log` 仅 `ADR-X.8:559` 草图 |
| O2-3 | **PASS** —— 四参构造器零外部调用；生产路径无 `fragment_total>1` 写入 |
| O2-4 | **PASS** —— `BUILD_RTL=OFF` 默认；`configs/` 无 `HybridCacheWrapper` |
| O2-5 | **PASS** —— `ADR-X.8:26` 三能力与 `ADR-X.19:166` 逐项定性一致；`get_group_key` 孤儿口径一致 |

**非阻断打磨（已采纳）**：`02` 的分片标识行标注「(Packet 路径) / (ChStream 生产路径)」；「无产出方」改为「无『>1 值』产出方」。

**结论**：本轮措辞收窄循环结束（oracle APPROVE）。ADR 仍为 `Proposed`，D1–D5 / 选项对比 / Verification 零改动。

---

## 五 · 2026-12-16 A2 收窄审稿（architect · oracle → critic）

> 对应：`ADR-X.19` 2026-12-16 A2 SU（撤回 D2/D2b/V-3/V-4/V-5/V-10，保留 D1/D3/D4/D5）+ `ADR-X.7` 2026-12-16 SU（`g_sub_tid{20000}` B 空间正式退役）+ X.1/X.3/X.6/X.8/SUMMARY 引用同步 + `docs/architecture/02-transaction-architecture.md` + `openspec/changes/cpptlm-tlm-module-legacy-cleanup/` + improvement。

### 5.1 意图与范围
- 意图：解决 ADR-X.19（Proposed）D2 保留 `g_sub_tid{20000}` 与 ADR-X.20（Accepted）D2/D3+V-17 全局唯一 handle / 无第二分配器（A-6④/A-31③）的冲突；用户裁决方案 A2 = 只删 `TLMModule` + `FragmentBuffer`，不抽 `create_sub_transaction`、不保留 `g_sub_tid`。
- 范围：ADR SU + 架构文档 02 + improvement/plan/proposal/design/tasks；代码与测试迁移由 change `cpptlm-tlm-module-legacy-cleanup` 实施；不改 ADR-X.20 正文（V-14 闭环 SU 待归档后追加）。

### 5.2 oracle 第 1 轮 REJECT → 修复 → 窄复审 APPROVE
- **第 1 轮 REJECT**：A2 收窄本身成立，但文档把「决策已收窄」误写成「删除已落地」；`docs/architecture/02` 引入不存在的 `txn_block_from_ledger` / 裸 `2` / 未判 optional；`ADR-X.19` SU 漏失效条款清单、D4 矛盾、V-5' 缺失、水位表述不准确；`ADR-X-SUMMARY` 新增 `## Status Update` 违反其 v8.0 纪律；`ADR-X.7` §6→§7 引证错误；行号 `58-76`→`58-74`。
- **处置**：时态统一为「由 change `cpptlm-tlm-module-legacy-cleanup` 实施删除」；02 示例改用 `tracker.record()` optional 检查 + `replace_txn_block` + `static_cast<uint8_t>(tlm_unit::Completion::AGGREGATE)`，并同步 §5.1/§6.1/§6.3 现役接口；X.19 SU 补失效条款清单、D4 表述、`V-5'`、水位措辞与行号；SUMMARY 移除 SU 段改为更新 `:35`/`:503` 摘要行；X.7 引证改 §7。
- **窄复审 APPROVE**：原 must-fix 各项均闭合，无未闭合项。

### 5.3 critic 第 1 轮 REJECT → 修复 → 第 2 轮 APPROVE_WITH_CONDITIONS（0 BLOCKER）
- **第 1 轮 BLOCKER**：change 工件/improvement 5 处仍要求「`ADR-X-SUMMARY.md` 追加 `## Status Update`（正文零 diff）」，与 X.19 A2 SU / SUMMARY v8.0 纪律矛盾 ⇒ 判据假且不可满足；修法 = 统一为「5 份 ADR（X.1/X.3/X.6/X.7/X.8）追加 SU；SUMMARY 按自身 v8.0 纪律更新摘要行（不新增 SU 段）」。
- **第 1 轮 SHOULD_FIX 1~5（已随批修）**：补「不在本 ADR 范围」第 2 条失效；补「现行采用 = 选项 A 删除面子集」；关闭联动改「X.7 SU 已落盘，X.20 SU 待归档后追加」；V-5' 改 `child_block.parent == parent_tid`；X.6 SU 注明退役主体在 X.7；X.7 SU 补无额外回滚面；行 185 改「删除前」。
- **第 2 轮 APPROVE_WITH_CONDITIONS**（mergeable yes · scope_exceeded true · 0 BLOCKER）：原 BLOCKER 闭合，新增 diff 无新 BLOCKER；余下 SHOULD_FIX 为措辞级（proposal Impact/AC-3、plan S3、`obj-tlm-unit-assembly.md:125`），已在本批/归档收口中处理；02 既有 X.20 历史漂移入 backlog（不在本 change 返工）。

### 5.4 落盘自检
- `grep -c "^## Status Update" docs/adr/ADR-X-SUMMARY.md` = **0**；SUMMARY diff 仅 `:35`/`:503` 摘要行。
- `python3 scripts/docs/gen_adr_index.py --check` ⇒ rc=0（ADR-X.19 状态词抽取未破）。
- 结论：**无 BLOCKER；mergeable=yes**；ADR-X.19 仍为 Proposed（删除面由 change 实施后回填/闭环）。
