# ADR-GOV-01 审稿报告（oracle → critic）

- 对象：`docs/adr/ADR-GOV-01-adr-factual-revision-policy.md`
- 日期：2026-12-25
- 角色：architect（主审流程）+ oracle / critic subagent（只读审查）

## 1. oracle 首轮（审查模式 · 其他审查）

**判定: REJECT**。finding（5 类）：
1. Tier 1 / Tier 2 边界被打穿：把 `ADR-X.22/X.24` 冻结头 5→4（SU 明写 `supersede`）误列为 Tier 1b 事实回写；缺「正文+有效 SU 语义」比较基线。
2. Tier 2 取代标记缺 Scope：`X.7` 生命周期钩子不得标归 `X.20`；`X.8 §3` 仍有效；漏 `X.6`。
3. 全局规则与 CEP 冻结/行号锚点/⑨ 专项纪律冲突（`ADR-CEP-*` 在冻结面 + `ADR-CEP-00A` 行数不变 + `(file,line,symbol)` 机器锚点）。
4. 可追溯性与验收偏弱：SU 批准证据/有效链未定义；`grep -v` 整行过滤与抽检不可证伪。
5. 规则同步（根 `AGENTS.md` / `docs/README.md` 等）必须是前置而非可选 follow-up；重复日志体系（X.17 已有 `## 变更记录`）。

## 2. oracle 复审（只验闭合）

**判定: APPROVE**，未闭合项：无。逐条闭合：
1. 新增 D0 有效语义基线；D2 禁区 + 「SU 决策合并永不进 Tier 1」；D3(b) consolidation 双审 + 三阶段等价记录；D5 追溯字段；D7 consumer 审查配对。
2. D3 四字段横幅 + 首版 Scope 清单（X.1/X.6/X.7/X.8）+ 扩展≠取代 + 禁写入 Status。
3. D1 首版仅 ADR-X（排除 CEP）；选项表加 E（CEP 不可变 + 生成式有效视图）；D6 同步前置、D7 配对。
4. 既有 SU 永久 append-only；V-GOV-2 全量 TSV 分类；V-GOV-3 结构闸 + 反向 fixture；V-GOV-4 符号锚点；V-GOV-6 X.17 覆盖范围。
5. D6 + V-GOV-1 写为前置，标明 architect/builder 写集归属。
6. D5 复用既有记录区（X.17 用 `## 变更记录`）。

## 3. critic 审稿（profile: arch）

**结论：APPROVE_WITH_CONDITIONS** · `mergeable: yes` · `scope_exceeded: false` · 0 BLOCKER。

SHOULD_FIX（2 项，已处置）：
1. `X.6` 的 `g_sub_tid` 归属重叠 → 已改为「X.6 仅三项（存储位置/回退/完整上下文）；`g_sub_tid` 裁决主体见 X.7 SU，不并入 X.6 横幅」。
2. V-GOV-3 最小违例类未覆盖「Tier 1a 触达机器消费/规范性文本」 → 已加为第 5 类，与 D2 禁区对齐。

NITS（2 项，已采纳）：
1. 横幅落点固定为「紧随 `## Metadata` 之后、`## Context` 之前」。
2. D5 明确「含 Tier 1a」；V-GOV-3「缺修订记录」含 Tier 1a。

验证建议（已执行）：`gen_adr_index.py --check` / `docs_adr_index_check.sh` / `docs_sync_check.sh --strict`（结果见 ledger/commit）。

## 4. 状态转换

oracle 首轮 REJECT → 修订 → 复审 APPROVE → critic APPROVE_WITH_CONDITIONS（0 BLOCKER，SHOULD_FIX 已处置）⇒ `## Status` 由 `Proposed` 转 `Accepted`（2026-12-25）。
