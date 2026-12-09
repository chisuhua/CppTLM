# verify · B-10 TlmUnit 契约/判据对齐

> **change**: `cpptlm-tlm-unit-contract-alignment`（已归档：`openspec/changes/archive/2026-12-09-cpptlm-tlm-unit-contract-alignment/`）
> **判据来源**: `proposal.md` `## Acceptance`（**9 条 AC**；AC-1/AC-2/AC-3/AC-6/AC-8 于 2026-12-09 按 critic 第 1 轮修正后为最终版）—— 优先级 1（用户本次未另给验收条件）
> **实现锚点**: `19bb6409`（实现 commit，直接落在 main；verifier 锚点 = 分支 tip `openspec/<change>` → 同值）
> **判定落盘**: `.rddf/state/verifier/.ac-verdict-cpptlm-tlm-unit-contract-alignment.json`（schema v2，`verification_state=passed`，`failed_acs=[]`）
> **已用轮次**: 1 / 3（`RDDF_VERIFIER_MAX_LOOPS=3`）
> **交付物**: `.rddf/reviews/tlm-unit-decision-alignment-audit.md`（判据↔代码对照表 + 回填清单）

## 1. 判定汇总

9 / 9 AC **pass**，0 fail。

| AC | 主题 | 判定 | 关键证据 |
|---|---|---|---|
| AC-1 | 三处契约文本一起收口 + 引用错引登记 | pass | 3 份 delta MODIFIED；`tlm-unit-packet-port` 纳入 ⇒ **5 序含空包**且为唯一枚举真源，⛔ 端口层序不含方向序；port-consolidation 只留引用；ownership 加「入队成功后」限定 + `recvReq`/`recvResp` 同规则；`validate --strict` = valid |
| AC-2 | 两条**非恒真**判据（锚 = doc17 §6） | pass | 名抽取实测：doc17 §6 = **45**、测试侧 = **44 → 47**（补 `P-5.2`/`P-5.9`/`P-6.2` 父编号）；`[poc_ledger]` 168 assertions 绿；⛔ 未新增 `TEST_CASE`（`[poc]` 179/22 不变） |
| AC-3 | PPR-18 取证 + 五要素裁决请求 | pass | `DC-B9`（4 实例 req/resp 双不相交环）⇒ **resp 环实例名 `RsC`/`RsD` 不出现在 stderr** ⇒ 「分别报出」当前未满足；五要素裁决请求落审计表 §6b（含 follow-up 归属与时限）；⛔ 未代裁、未改实现 |
| AC-4 | 对照表 6 列 + 双向差集机检 | pass | 63 条判据 6 列表（判据要点·实现 `文件:行`+符号名·测试载体·复核命令·判定·备注）；**5 源双向差集全空**（29/8/5/5/16；⚠️ ADR-X.15 判据行无闭合 `**` ⇒ 须用宽松模式）；命令与实跑输出内嵌 |
| AC-5 | 回填清单三分类 + ADR 计数失真列入裁定 | pass | ①可勾（附证据）②须标「未实施 + Phase」③须裁定（共 **7 条**）+ §8 代码确实缺失 **8 条**；「ADR-X.20 正文自称 `V-1~V-26` 而实为 29 行」已列入须裁定 |
| AC-6 | 3 处残留**重分类** | pass | `FragmentBuffer`/`fragment_buffers_` = **已裁决不覆盖**（`ADR-X.20:291` 不复活）；`Compute*` / `cache_bundles_rtl` 身份族 = **与 V-14/V-15/V-16 冲突须裁定**（窄字段豁免 = **V-24**，非 V-14） |
| AC-7 | 零回归 + 基线记录 | pass | `./test.sh --mode off` rc=0（21 E2E / 0 failed）；7 标签组全绿；基线已记（`[tlm_unit]` +6/+1 = 新增 `DC-B9`，非回归）；`docs/adr/` 零 diff |
| AC-8 | 文件白名单 + 可执行越界判据 | pass | `git status --porcelain`（全量含 untracked）vs 白名单前缀差集 = **空**；`src/` 与 `include/` **零改动** |
| AC-9 | 治理声明 | pass | 含可执行断言 ⇒ **消耗** Proposed ≤3 KPI slot；计数不写死（审计表分列「基线 44 → 当前 47」）；行号以复核命令输出为准 |

## 2. 本次审计揭示的三类失真（决策 ↔ 代码 ↔ 契约）

| # | 载体 | 现象 | 处置 |
|---|---|---|---|
| ① | `tlm-unit-port-consolidation` POR-01 | 「端口层只做三项…**不含方向/身份**」——枚举**过时**（M5 加了事务类型与 `payload_type` 两序）且**与第 4 序自相矛盾**（第 4 序就是身份）；与 packet-plane 的 4 步措辞亦不一致 | 改为**只留引用**（唯一枚举处 = `tlm-unit-packet-port`，5 序含空包） |
| ② | `tlm-unit-packet-plane` ownership | 「入向原包由接收方拥有」**无条件**⇒ 与 port-consolidation 的「入队成功时转移」冲突；`recvResp` 未入队即抛的所有权**无 scenario 覆盖** | 加「入队成功后」限定 + `recvReq`/`recvResp` 同规则 |
| ③ | `tlm-unit-poc-verification` | 「**恰好 45 条**（`P-0.1`~`P-6.3`）」——**区间记法不是集合定义**（缺 `P-5.2`、多 `P-6.2a/b`）且**不可执行** | 改**集合定义** + 删区间记法 + 两条**非恒真**判据 |

**关键澄清（实测推翻了一个流行判断）**：**spec 的「45」是对的，错的是测试侧标签集** —— `P-6.2` 只出现在 `test/test_tlm_unit_poc_topology.cc:7` 的**注释**里 ⇒ 「grep 得 46」是**注释伪值**；真实缺的是 `P-5.2`（有行为载体却无标签）与 `P-5.9`（`self_proved()` 载体原仅在注释里）。

## 3. 失败项与路由

无（`failed_acs = []`），未触发回环（1/3 轮）。

## 4. 遗留清扫（本次范围）

| 检查 | 结果 |
|---|---|
| TODO / FIXME / 半截实现 | 3 个改动文件命中 0 |
| 临时调试日志 | 无（诊断探针 `B9_DIAG` 用完即删，残留 grep = 0） |
| 临时用例 | 无（`[b9][dbg]` 诊断用例已删；**未新增** `[poc_sNN]` 用例 ⇒ 既有 `tags == manifest` 对账不受影响） |
| 注释掉的代码 / 未替换的 mock / 临时 fallback | 无 |
| 空目录 | `openspec/changes/<change>/specs/cpptlm-tlm-unit-contract-alignment/` 已删 |
| 越界 | `git status --porcelain` 全量 vs 白名单 = 空；`src/`+`include/` 零 diff |

## 5. 评审与处置（critic 2 轮 · 预算 2/2 已用尽）

| 轮次 | 结论 | 处置 |
|---|---|---|
| 第 1 轮（plan） | **REJECT**（3 BLOCKER：断言真源三处矛盾且 design 方案使断言自证 / 补 `P-5.2` 后集合仍不等（漏 `P-5.9`）且算术用含注释伪值 / 两份 main spec 对同一代码路径给出不同固定顺序且「第 3 序即方向」误标） | ①拆成**两条非恒真判据**、锚统一到 doc17 §6（不属本 change 写集）、删恒真句；②补 **3 个**标签 + 抽取规则写死 + 删除伪值算术；③`tlm-unit-packet-port` **纳入 delta**（4→5 序含空包）成为唯一枚举处 + 事实误标改正 |
| 第 2 轮（plan + build） | **REJECT**（1 BLOCKER：「方向为第 2 序」仍是错的 + 同句自相矛盾；3 SHOULD_FIX：风险表对策退回自证 / 验证命令 `[poc]` 跑不到新断言 / `DC-B9` 与选项 ① 的耦合未登记；3 NITS） | 全部修完：端口层序**不含方向序**（方向在 codec `require_direction`）；风险表对策改「锚 = doc17 §6」；验证命令改 `[poc_ledger]` + AC-7 补标签；§6b 补 `DC-B9` 重设/删除归属；3 NITS 修完 |

**第 2 轮的一个正面确认**：两条判据**确实非恒真且当前同时成立**（判据①锚在 architect 写集 ⇒ 漏标签必红；判据②的例外清单是 delta 里写死的两项枚举 ⇒ 新增 P 编号仍判红 ⇒ 不退化）。

## 6. 遗留项（backlog）

1. **上游 improvement 的 AC-1/2/3/6/8 措辞未同步**（`proposal.md` 已按 critic 修正，`.rddf/improvements/cpptlm-tlm-unit-contract-alignment.md` 仍是旧口径）⇒ 属 **planner** 工件；**执行真源 = proposal + design + plan**（已随归档入跟踪）
2. **ADR / 真源判据回填**（objective §5 row 3c · architect 侧）：63 条中 **34 条已由代码满足**可勾、11 条须标「未实施 + Phase」、7 条须裁定、8 条代码确实缺失 ⇒ 输入 = 审计表 `.rddf/reviews/tlm-unit-decision-alignment-audit.md`
3. **doc17 §6 收录 `P-6.2a`/`P-6.2b` + main spec Purpose 的「45 条」残留**（Purpose 不在 delta 可改范围）⇒ architect 侧同步项
4. **P2 / P3 / P4 阶段能力不实现**（`ADR-X.20` V-4/V-5/V-8 聚合与生命周期 · V-11 分片 · **V-6/V-7 时间层** —— `EventQueue` 只比 `fire_time` 且 `run()` 不 delete Event ⇒ **真源 15 §8 的 R2/R3 当前不成立**）—— 各自独立 change + 架构决策
5. **`ADR-X.19`**（Legacy 清退，10 条判据）与 **`ADR-X.22`**（22 条判据 ⇒ 归 `cpptlm-tlm-unit-json-assembly`）不在本 change

## 7. 环境备注（非 AC 失败，已核实）

- 本 change 为**轻量实施**：实现 commit `19bb6409` 直接落在 main（无 worktree、无分支独有提交）⇒ phase3 走 lightweight 路径；分支 `openspec/<change>` 仅作 verifier 锚点，归档后已删除；`execution_mode_decision` 已如实记入 builder handoff。
- `phase3_archive.sh` 报 `❌ commit_archive_moves: git add failed` —— 同一 gitignore 根因（`openspec/changes/archive/` 被忽略）。已 `git add -f` 补齐并单独提交（`132481e8`），与既有归档被跟踪的先例一致。
- 归档后主仓：`openspec validate --strict` = valid · `./test.sh --mode off` rc=0 · `openspec list` = **0 active**。
