# ADR-X 存量重整 — Tier 2（ADR-X.16 行号锚点 → 符号锚点）双审记录

- 对象：`docs/adr/ADR-X.16-router-local-port-terminal-credit.md`（Tier 2 · Decision 段触达 · ADR-GOV-01 D2/D5/V-GOV-4）
- 日期：2026-12-25
- 依据：`docs/adr/ADR-GOV-01-adr-factual-revision-policy.md` D2 / D5 / V-GOV-4 / D7 · `.rddf/reviews/adr-x-stocktaking-tier1a-tier1b-review.md`（本项 backlog 来源）· 签发基线 `f7cec214`

## 改动（+12/-10，含 SHOULD_FIX 后附带一致性修正 1 处）

9 处活引用行号锚点 → 符号锚点（F-1~F-7 / §不在范围 / D4 Decision「定位澄清」/ Consequences）+ §关联「相邻独立缺陷 ①」同形态 `现 :143` 行号注记清理（与同批口径一致）。既有 SU 原文零改动；事实陈述与判据不变。

| 位置 | 旧 | 新（符号） |
|---|---|---|
| F-1 | `router_tlm.cc:57` | `RouterTLM::RouterTLM` 构造 + `RouterTLM::on_config_loaded` 重置（`downstream_credits_…`） |
| F-2 | `:300-307`、`:352-367` | `RouterTLM::stage_switch_traversal`：等待 flit 复查 `has_credit`→`consume_credit` 段，以及 SA winners `!has_credit`→`waiting_for_credit = true` 分支（**两段均在 stage_switch_traversal**） |
| F-3 | `:323/359/383` | `RouterTLM::return_credit_to_upstream` 三处调用点 + 定义（`reverse_port`） |
| F-4 | `stream_adapter.hh:30-95` | `InputStreamAdapter` |
| F-5 | `:503-506` | `RouterTLM::credit_safety_reset` |
| F-7 | `wiring.cc:101-157` / `mesh_e2e.cc:408-434` | `EXP-1`/`EXP-2`、`MESH-6` 用例名 |
| §不在范围 | `现 :143` | `BUFFER_DEPTH`（符号） |
| D4（Decision） | `:152-154`「先 `consume()` 再静默丢弃」 | `RouterTLM::stage_buffer_write`：先 `req_adapter.consume()` 再静默丢弃 |
| Consequences | `dual_port_stream_adapter.hh:237-243` / `nic_tlm.cc:80-95` | `DualPortStreamAdapter::process_net_response_input` / `NICTLM::tick`→`handle_net_resp` |

## oracle（审查域: 其他审查 · 2 轮）
- **R1 REJECT（阻塞）**：F-2 把 `:300-307`/`:352-367` 中一段误映射到 `stage_link_traversal`（函数体实无 `has_credit`/`waiting_for_credit`；两段旧锚点在签发基线均位于 `stage_switch_traversal` `:291-397`）。→ 已修：F-2 正文与修订记录清单均删去 `stage_link_traversal`，两段均归 `stage_switch_traversal` 的对应分支。
- **R2 APPROVE**：阻塞 finding 闭合。

## critic（profile: arch）—— `APPROVE_WITH_CONDITIONS` · 0 BLOCKER · `mergeable: yes`
- F-2 映射正确（基线实测：两段均在 `stage_switch_traversal`；`stage_link_traversal` 无 `has_credit`/`waiting_for_credit`）；D4 仅锚点表示变化、判据/结论不变（`stage_buffer_write` 实测 :149 consume + 满缓冲静默丢弃）；F-5 成立（现行 `:503-506` 为 `has_credit` LOCAL 分支，`credit_safety_reset` 实定义 `:570-572`；记录如实说明失效实况）；修订记录 D5 字段齐备、旧→新清单与源码一致、SU 零改动。
- SHOULD_FIX（已处置）：§关联 `:113` 同形态 `现 :143` 残留 —— 已清理并在修订记录括注说明。NIT：D4 `consume()`→`req_adapter.consume()` 为等价精化（记录即可）。

## 机械检查 / consumer
- `docs_adr_revision_check.sh` 0 违规；`gen_adr_index --check` rc=0。
- Catch2：`[router]` 20 ✅ · `[credit]` 13 ✅ · `[simmodule]` 44 ✅。

## 状态
oracle R1 REJECT → R2 APPROVE；critic APPROVE_WITH_CONDITIONS（SHOULD_FIX 已处置）⇒ **X.16 行号锚点 Tier 2 修订通过**。
