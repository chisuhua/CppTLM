---
id: objective-tlm-unit-audit-closeout
status: completed
created: 2026-12-22
last_revised: 2026-12-23
review_by: 2027-03-22
owner: rdd-planner
priority: P1
manual_deps: []
theme: TlmUnit 归档后审计收口（spec/测试对齐 + 嵌套端口报错装配路径 + 指南/AGENTS 与状态台账同步）
kind: objective
phase_refs:
  - phase-1
---

# objective-tlm-unit-audit-closeout: TlmUnit 审计收口实施路径

> **写入权**: rdd-planner（唯一写入方；per ADR-0028 / ADR-0054 D5）。
> **schema**: `_lib/schemas/objective_schema.json` v1（六段骨架 `## 1./2./3./9./10./11.`）· 另用 `## 4./5./12.` 承载实施路径 / 状态表 / 更新协议（同 `obj-tlm-unit-assembly.md` 形态，不在 schema 必需集内）。
> **定位**: **实施路径与状态跟踪真源** —— 跟踪 2026-12-22 TlmUnit 全量审计的**批次 2/3 残余项**（批次 1 文档回填已由 architect 以 commit `81b1c5af` 关闭）的立项 / 实施 / 收口。
> **不替代**: 决策真源 = `docs/adr/ADR-X.{18,19,20,21,22,23,24,25}`（均 Accepted）；技术真源 = `docs/architecture/{15,16,17,19,20}-tlm-unit-*.md`；提案真源 = `.rddf/improvements/*.md`；归档验收 = `.rddf/reviews/cpptlm-tlm-unit-*-verify.md`。
> **计数纪律**: 用例数 / 断言数 / 判据勾选数一律以命令取数；本文件出现的数字是快照（附日期），⛔ 不作为常量引用。

---

## 1. 驱动诊断（Why now）

2026-12-22 对 CppTLM 的 TlmUnit 资产（31 个已归档 change、5 份 main spec、6 份核心 ADR、`include/core/tlm_unit*` / `src/core/tlm_unit*` / `include/poc` / `examples/tlm_unit_modules` / `test/test_tlm_unit_*.cc`）做全量只读审计，得三类结论：

1. **主体成熟**：P1~P5 + 通用基础设施 V25-1~V25-18 + hardening C1~C4 均已实施并归档；5 份 main spec 中 4 份 strict valid；文档三闸与 ADR 索引一致；冻结面零 diff。
2. **批次 1（architect，2026-12-22 commit `81b1c5af`）已关闭**：`ADR-X-SUMMARY` v9（补 X.24/X.25、纠正 X.18~X.23 为 Accepted、关闭 O-3）、`docs/architecture/{02,15,16,17,19,20}` 与 `README.md` 状态对齐、`doc19` V-P5-1~8 / `doc20` V25-1~18 / `ADR-X.25` Verification 复选框回填、doc17 P-3 ASan 注补 2026-12-20 证据。
3. **仍留批次 2/3 残余（本 objective 范围）**：

| # | 严重度 | 问题 | 证据（2026-12-22 核实） | 归属层 |
|---|---|---|---|---|
| **A1** | 高 | `openspec/specs/tlm-unit-port-consolidation/spec.md` strict 校验失败：`requirements[0]` 文本 >500 字符（WARNING ⇒ valid=false） | `openspec validate tlm-unit-port-consolidation --type spec --strict --json`（2026-12-22 复现） | spec |
| **A2** | 中 | 同 spec `:6-7` 仍写 `ADR-X.21`/`ADR-X.18` 为 `Proposed`，且称 M4 边界单入口 / M5 `payload_type` / M6 为「后续独立 change」（M4/M5 已归档，ADR 均 Accepted） | `openspec/specs/tlm-unit-port-consolidation/spec.md:6-7` | spec |
| **A3** | 中 | `openspec/specs/tlm-unit-poc-verification/spec.md:6` 仍写 `ADR-X.18` 为 `Proposed` | 同上 | spec |
| **A4** | 高 | 测试 `V17-13` 语义过期且为假通过：标题写「ADR-X.18 状态为 Proposed」，断言仅 `adr.find("Proposed") != npos`；ADR-X.18 已 Accepted，当前能绿只因历史 `## Status Update` 文本残留 `Proposed` | `test/test_tlm_unit_poc_verification.cc:385-392`；`docs/adr/ADR-X.18-...md` `## Status` 末词 `Accepted` | test |
| **D1** | 中（待在测试确认） | 嵌套 TlmUnit 的 Packet 端口错误用**构造期捕获**的 `unit_name_`（`include/core/tlm_unit.hh:229/240/252` 取 `unitName()`），而父链在 `ModuleFactory` Step 4.6 `add_child` 才建立（`src/core/module_factory.cc:745-764`）⇒ 嵌套单元端口层 `send(nullptr)` / `send 失败` 的 `TlmUnitBoundaryError` 可能只带局部名而非装配路径（契约：`openspec/specs/tlm-unit-kernel/spec.md:50` / `include/core/tlm_unit_error.hh:19-22`「`<name>` 取装配路径」）；当前无嵌套端口错误路径测试 | `include/core/tlm_unit_packet_port.hh:94,107,195,208`；`test/test_tlm_unit_poc_verification.cc` 无该例 | code/test |
| **B6** | 中 | `docs/guide/TLM_UNIT_DEVELOPER_GUIDE.md:258` 写「基类 `TlmUnit::do_reset` 只做 `clearLocalTxns()`」，实际 `include/core/tlm_unit.hh:257-272` 已经 `PortManager::forEachMirroredPort` 排空镜像端口；§3.1/§3.2 未列 `cleanupRootLocalTxns()`（参考模块已用：`examples/tlm_unit_modules/tlm_unit_typical_modules.hh:411,445`） | 同上 | docs（builder 写集） |
| **B7** | 低 | 用例计数过期：`docs/guide/TLM_UNIT_EXAMPLES.md:7` 写 14 个用例、`docs/guide/README.md:20` 写「5 个逐字段判别用例」；`test/test_tlm_unit_typical_modules.cc` 实际 20 个 `TEST_CASE` | `grep -c '^TEST_CASE' test/test_tlm_unit_typical_modules.cc` = 20 | docs（builder 写集） |
| **B8** | 低 | AGENTS 域说明过期：`include/core/AGENTS.md:3` 写「23 文件」（实际 `include/core/*.hh` = 41）；`src/core/AGENTS.md` 写 3 文件/745 行、`module_factory.cc` 528 行（实际 3055 行） | `wc -l src/core/module_factory.cc`；`ls include/core/*.hh \| wc -l` | docs（builder 写集） |
| **B9** | 低 | `docs/ONBOARDING.md`（最后更新 2026-06-04）全篇无 `TlmUnit`，但根 `AGENTS.md` 把它列为新 agent「First read」 | `grep -c TlmUnit docs/ONBOARDING.md` = 0 | docs（builder 写集） |
| **B10** | 低 | `include/core/tlm_unit_packet_shell.hh:68-69` 注释称 `payload_type` 校验「见 `tlm_unit_packet_port.hh`」，M4 后单一校验入口在 `include/core/tlm_unit_codec.hh` | 同上 | code comment（builder） |
| **D2** | 低 | 格式债：`test/test_tlm_unit_consistency.cc` / `test/test_tlm_unit_port_helper.cc` 仍 `format.sh --check` 红（C2/C3 新文件，C4/I10 的 13 文件 format commit 未覆盖） | `./scripts/build/format.sh --check \| grep tlm_unit` | test/format |
| **D3** | 低 | 「移入 backlog」未落登记：I12（tick 排序缓存 / 探针）、`TlmUnitPacketPort*::send` 去重声称移 backlog，但 `.rddf/improvement-suggestions.md` 无对应条目 | `.rddf/improvements/cpptlm-tlm-unit-hardening.md:56,168,189-191`；suggestions 无项 | planner 登记 |
| **D4** | 低 | doc17 `V17-17` / `V17-21` 仍 `[ ]`（最小闭环条件见 `.rddf/reviews/tlm-unit-coverage-actions-2026-12-16.md`）⇒ 需裁决「完成」或 `deferral-rationale` 显式接受 | `docs/architecture/17-tlm-unit-poc-verification.md:531,540` | 裁决（planner + architect） |
| **C1** | 高 | `.rddf/state/iteration.json` 漂移：`cpptlm-tlm-unit-kernel` = `in_worktree 0/7`（实为 2026-12-03 已归档）、`cpptlm-tlm-unit-p5-leaf-shell-pilot` = `proposed / tasks_done=None / 7`（2026-12-20 已归档）、12 个已归档 TlmUnit change 缺失（poc / core-consolidation / blueprint-contract-gate / blueprint-base-container-migration / instance-port-count / assembly-surface-purpose-fix / general-resolver / root-cycle-detection / txn-runtime / blueprint-base / typical-modules / e2e-scenarios） | 2026-12-22 python 实测 | 状态机（`rddf` CLI，⛔ 不手写） |
| **C2** | 中 | `.rddf/state/.planner-handoff.json` 的 `proposals_ready` 仍列 4 个已归档 hardening change（reset/port-helper/consistency/spec-doc-hygiene），notes 仍「待 builder P0」 | 2026-12-22 实测 | planner（本轮修） |
| **C3** | 中 | `.rddf/improvements/cpptlm-tlm-unit-{reset,port-helper,p5-leaf-shell-pilot}.md` `状态:` 仍「已批准…待 builder P0」（实际已归档）；`.rddf/improvements/cpptlm-tlm-unit-hardening.md` AC-1~AC-9 复选框全未勾 | 2026-12-22 实测 | planner |
| **C4** | 中 | `obj-tlm-unit-assembly.md` rows 18~22 仍「已立项 / 可立项 待 builder P0」；§3.1 `ADR-X.18` 仍 `Proposed`、`ADR-X.20` 仍写「P1 已实施；P2+ 未立项」 | 2026-12-22 实测 | planner（本轮修） |

> **已接受 / 非新缺陷**（不纳入本 objective，只留指针）：`doc17` V17-17/V17-21 见 D4；P-6.2a 多入向回程探针在 fixture 下不可达（doc17 §6 已登记）；M6 小债 4 项已按 2026-12-18 user 裁决 deferral（`obj-tlm-unit-assembly.md` §11）；`TlmUnit` 的 P6（容器迁移 / D3-β / Legacy 生产清零）不在审计收口范围。

---

## 2. 目标愿景 + 完成判据

把 TlmUnit 归档后残余的「spec / 测试 / 指南 / 状态台账」失真清干净：使 5 份 main spec 全部 `strict valid`、判据测试不再假通过、嵌套端口错误消息与契约一致（或明确豁免有判据）、开发指南/AGENTS/ONBOARDING 与 C1~C4 后代码实况一致、两条遗留 backlog 有登记、状态文件与台账不再滞后。**不新增任何 TlmUnit 契约行为、不动冻结面。**

**DoD（`- [ ]` 复选框；每条给判定者 / 判定证据）**：

- [x] **DoD-1（spec 收敛 · 判定者 = CL-1 verifier）**：`openspec/specs/tlm-unit-port-consolidation/spec.md` 与 `openspec/specs/tlm-unit-poc-verification/spec.md` 的 Purpose 中 `ADR-X.18`/`ADR-X.21` 不再写 `Proposed`；M4/M5 不再称「后续独立 change」；5 份 TlmUnit main spec 全 `openspec validate <spec> --type spec --strict --json` `valid=true`。✅ 2026-12-23（`.rddf/reviews/cpptlm-tlm-unit-spec-and-test-alignment-verify.md` AC-1/AC-2/AC-6 PASS）。
- [x] **DoD-2（V17-13 真断言 · 判定者 = CL-1 verifier）**：`test/test_tlm_unit_poc_verification.cc` V17-13 断言改为校验 `## Status` 行的真实状态（ADR-X.18 = Accepted）而⛔ 非 substring `Proposed`；`[poc_ledger]` 与 `[tlm_unit]` 全绿；对「改回 Proposed」的语义（或断言对比历史 SU 文本）能证明不再假绿。✅ 2026-12-23（同上 AC-3/AC-4/AC-5 PASS；红绿证据见 verify 报告）。
- [x] **DoD-3（嵌套端口装配路径 · 判定者 = CL-2 verifier）**：先补一条嵌套 TlmUnit 端口错误负例测试确认 D1（存在/不存在 gap）；若 gap 存在 ⇒ 修复使 `TlmUnitBoundaryError` 的单元名/路径为装配路径（符合 `tlm-unit-kernel` spec 与 `tlm_unit_error.hh` 契约）；若确认不存在或以契约口径豁免 ⇒ 落 `deferral-rationale` / architect finding，⛔ 不得静默关闭。✅ 2026-12-23（`.rddf/reviews/cpptlm-tlm-unit-nested-port-error-path-verify.md` AC-1~AC-5 PASS；D1 实证存在（嵌套报局部名 `inner`）→ 修复 `errorUnitName()` 取 `owner_->getStableId()`（nullptr 回落 `unit_name_`）+ 4 处取名点覆盖矩阵负例 + 红→绿证据；归档 `2026-12-23-cpptlm-tlm-unit-nested-port-error-path`；提交 `a929345d/87ac2d8e/8ed00f6f`）。
- [x] **DoD-4（指南/AGENTS/ONBOARDING 同步 · 判定者 = CL-3 verifier）**：B6~B10 逐条修复（`docs/guide/TLM_UNIT_DEVELOPER_GUIDE.md` do_reset 描述 + `cleanupRootLocalTxns`、`TLM_UNIT_EXAMPLES.md` / `docs/guide/README.md` 计数、`include/core/AGENTS.md` / `src/core/AGENTS.md`、`docs/ONBOARDING.md` 补 TlmUnit 入口段、`include/core/tlm_unit_packet_shell.hh` 注释指针）；三文档闸全过。✅ 2026-12-23（`.rddf/reviews/cpptlm-tlm-unit-doc-guide-agents-sync-verify.md` AC-1~AC-15 PASS；三文档闸 rc=0；归档 `2026-12-23-cpptlm-tlm-unit-doc-guide-agents-sync`；提交 `6600611a/b924d51e/140bd8ad`）。
- [x] **DoD-5（格式债 · 判定者 = CL-3 verifier）**：TlmUnit 测试文件（`test/test_tlm_unit_consistency.cc`、`test/test_tlm_unit_port_helper.cc`、以及 CL-1 引入的 `test/test_tlm_unit_poc_verification.cc`）format-only 独立 commit 落地；`./scripts/build/format.sh --check | grep tlm_unit` 0 红（⛔ 不以整仓全量 `format.sh --check` 为判据 —— 其余非 TlmUnit 文件不在本 objective）。✅ 2026-12-23（同 verify 报告 AC-16~AC-18 PASS；format-only commit `1e3381ad` 恰含 3 文件；`format.sh --check | grep tlm_unit` 0 红）。
- [x] **DoD-6（backlog / 裁决落盘 · 判定者 = planner）**：D3 两项（I12 tick 排序缓存/探针、`TlmUnitPacketPort*::send` 去重）登记进 `.rddf/improvement-suggestions.md`（待起草行或 improvement 草稿）；D4（doc17 V17-17/V17-21）给出「完成」或 `deferral-rationale`（含接受理由/被否方案/接受人/到期复核点）。✅ 2026-12-23：D3 已登记（两条 `待起草` 行在 suggestions）；D4 = **`deferral-rationale`（user 2026-12-23 裁决选 A）**，落盘见 §11 末条（含接受理由 / 被否方案 / 接受人 / 到期复核点 2027-03-22）；doc17 复选框属 architect 写集，保持 `[ ]` 不代勾。
- [x] **DoD-7（状态对账 · 判定者 = planner）**：C1 通过 `rddf` 侧入口修复（iteration.json：kernel/p5 状态与 12 个缺失 change 对齐归档实况；⛔ 不手改 status 文件）；C2~C4 已修正（handoff / improvements 状态 / hardening AC 复选框 / 旧 objective rows 18~22 与 §3.1 状态）；旧 objective `obj-tlm-unit-assembly` 已 `completed`。✅ 2026-12-23：C1=`rddf archive-sync` ×14（32/32 tlm-unit archived）；C2~C4 本轮补 CL-1 回执（handoff/improvement/suggestions/approved/objective）；旧 objective 已 `completed`。
- [x] **DoD-8（横向零回归 · 判定者 = 各 change verifier）**：`[tlm_unit]` / `[poc_ledger]` / `[pcie]` / `[cep]` / `[dgpu_soc_timing]` / `[simmodule],[chstream],[phase6]` 全绿；冻结面 4 头 + 23 ABI + `TxnBlock` 8 字段 + `tlm_unit_codec.hh` 身份语义零 diff；`--list-types` 65；Debug+ASan 无 `ERROR: AddressSanitizer`、`port_manager.hh` 帧 0、LSan ≤ 基线 261066 B。✅ CL-1 轮证据见 verify 报告（2026-12-23）；CL-2 / CL-3 轮证据见各自 verify 报告（2026-12-23：`[tlm_unit]` 2771/274、`[pcie]` 36777/453、`[cep]` 14414/666、`[dgpu_soc_timing]` 12024/37、`[simmodule],[chstream],[phase6]` 443/102；Debug+ASan 889069/2851 绿、0 ASan 错、`port_manager.hh` 帧 0、LSan 261066 B 基线；冻结面零 diff；`--list-types count=65`；文档三闸 rc=0）。

> **G4（收口）**：DoD-1~DoD-8 全满足或带 `deferral-rationale` 显式接受 ⇒ 本 objective 转 `completed`。

---

## 3. 架构依据

### 3.1 ADR 决策状态（2026-12-22 核实，以各 ADR `## Status` 为唯一真源）

| ADR | 状态 | 与本 objective 的关系 |
|---|---|---|
| `ADR-X.18` | ✅ Accepted（2026-12-18） | V17-13 / spec A3 / spec A2 的「Proposed」引用已过期（判据文本不可改，只改引用与测试） |
| `ADR-X.19` | ✅ Accepted（2026-12-16） | 无直接关系（Legacy 清退已在 P6 口径） |
| `ADR-X.20` | ✅ Accepted | 决策源，无需改 |
| `ADR-X.21` | ✅ Accepted（2026-12-16） | `tlm-unit-port-consolidation` Purpose 的 `Proposed` 过期；M4/M5 已落地 |
| `ADR-X.22` | ✅ Accepted（2026-12-14） | 无直接关系 |
| `ADR-X.23` | ✅ Accepted（2026-12-07） | 无直接关系 |
| `ADR-X.24` | ✅ Accepted（2026-12-14） | 无直接关系 |
| `ADR-X.25` | ✅ Accepted（2026-12-22） | V25 判据均已回填（批次 1） |

**状态取数**：`python3 scripts/docs/gen_adr_index.py --check`（rc=0 表示索引与 ADR 同源）· 各 ADR `## Status` 行。

### 3.2 技术真源指针

- 真源 1：`docs/architecture/15-tlm-unit-architecture.md` · `16-tlm-unit-subtopology-system-design.md` · `17-tlm-unit-poc-verification.md` · `19-tlm-unit-leaf-shell-pilot-design.md` · `20-tlm-unit-design-container-infrastructure.md`
- 契约：`openspec/specs/tlm-unit-{kernel,packet-plane,assembly-surface,poc-verification,port-consolidation}/spec.md`
- 指南：`docs/guide/TLM_UNIT_DEVELOPER_GUIDE.md` · `docs/guide/TLM_UNIT_EXAMPLES.md` · `docs/guide/README.md`
- 审计证据：`.rddf/reviews/cpptlm-tlm-unit-general-infrastructure-v25-mapping.md` · `.rddf/reviews/tlm-unit-coverage-actions-2026-12-16.md` · `docs/validation/2026-12-20-tlm-unit-v25-verification.md`
- 归档验收：`.rddf/reviews/cpptlm-tlm-unit-{reset,port-helper,consistency,spec-doc-hygiene,p5-leaf-shell-pilot}-verify.md`
- 批次 1 交付：commit `81b1c5af`（architect，2026-12-22）

---

## 4. 实施路径（候选 change 与约束）

```
CL-1  cpptlm-tlm-unit-spec-and-test-alignment   P1（A1/A2/A3/A4）
 │
CL-2  cpptlm-tlm-unit-nested-port-error-path      P1（D1 · 先补测试确认）
 │
CL-3  cpptlm-tlm-unit-doc-guide-agents-sync       P2（B6~B10 + D2 format）
 │
非 change：D3/D4 登记与裁决（planner）· C1 iteration 对账（rddf CLI）· C2~C4 台账对账（本轮已修）
```

| 序 | 候选 change | 范围（审计项） | 关键文件 | 依赖 |
|---|---|---|---|---|
| CL-1 | `cpptlm-tlm-unit-spec-and-test-alignment` | A1/A2/A3/A4 | `openspec/specs/tlm-unit-port-consolidation/spec.md`（拆 requirement / 移示例进 scenario 使 strict valid）· `openspec/specs/tlm-unit-poc-verification/spec.md:6` · `test/test_tlm_unit_poc_verification.cc:385-392` | — |
| CL-2 | `cpptlm-tlm-unit-nested-port-error-path` | D1 | `include/core/tlm_unit_packet_port.hh`（错误名动态取 `owner_->getStableId()` + `unit_name_` fallback）· `include/poc/poc_unit.hh`（仅 :187-188 偏差注释同步）· 新增嵌套负例测试（`test/test_tlm_unit_*.cc`） | —（与 CL-1 文件面不交；若需改契约语义 ⇒ 走 architect `design_drift`，见 §9 G1） |
| CL-3 | `cpptlm-tlm-unit-doc-guide-agents-sync` | B6~B10 + D2（+ B6附 CL-2 口径一行） | `docs/guide/TLM_UNIT_*.md` · `docs/guide/README.md` · `include/core/AGENTS.md` · `src/core/AGENTS.md` · `docs/ONBOARDING.md` · `include/core/tlm_unit_packet_shell.hh`（仅注释）· `test/test_tlm_unit_{consistency,port_helper,poc_verification}.cc`（独立 format commit；poc_verification 为 CL-1 引入） | CL-1 归档（已满足）；CL-2 **无阻塞**（仅 B6附 一行口径同步；CL-2 新测试 format 自担） |

**硬约束（不得违反）**：

1. **立项纪律**：三个 change 各须先有 improvement（5 段 + AC）并经 **metis + user 批准**，才进 builder P0（planner 不手写 `proposal.md`）；`openspec/changes/` 同时刻 active ≤ 1（AGENTS.md Proposed ≤3 政策 + 串行纪律）；本 objective 的 §5 状态表 + 对应 improvement + §11 台账三处同步。
2. **不新增契约行为**：CL-1 仅收敛 spec 表述/结构与测试断言；CL-2 仅在契约已声明「装配路径」口径内修错误消息；CL-3 仅文档与注释。⛔ 不动 `TxnBlock` 8 字段 / 冻结 4 头 / 23 ABI / `tlm_unit_codec.hh` 身份语义 / `--list-types` 65。
3. **不越 architect 写集**：`docs/adr/**`、`docs/architecture/**`、`docs/designs/**` 不在本 objective 的 builder 任务里（批次 1 已由 architect 关闭；若 D4 需要 architect 追加 SU/ADR 记录 ⇒ 交 architect，planner 只登记）。
4. **不手改 `iteration.json`**：C1 由 `rddf` 侧入口/状态机对账（builder 或 planner 跑 CLI），⛔ 直接编辑 JSON 状态。
5. **格式判据限定 TlmUnit 文件**：D2 只看 `format.sh --check` 输出里 `test_tlm_unit_*.cc` 归零（2026-12-23 当前红项=3：`test_tlm_unit_consistency.cc` / `test_tlm_unit_port_helper.cc` / `test_tlm_unit_poc_verification.cc`；后者为 CL-1 引入 ⇒ CL-3 scope 已显式纳入）。整仓其他非 TlmUnit 文件不在本 objective（另案 backlog）。
6. **共享门禁**：每个 change 结束跑 DoD-8 清单（`[tlm_unit]`（含 `[poc_ledger]`）/ `[pcie]` / `[cep]` / `[dgpu_soc_timing]` / `[simmodule],[chstream],[phase6]`；Debug+ASan `~[vram_ctrl]` 0 ASan 错误 / `port_manager.hh` 帧 0 / LSan ≤ 261066 B 基线；冻结面零 diff；`--list-types --json` count==65；文档三闸 `docs_index_consistency_check.sh` / `docs_sync_check.sh --strict` / `markdown_link_check.sh`）。

---

## 5. 状态跟踪

> **状态词**（同 `obj-tlm-unit-assembly.md` §5）：`⏳ 待立项` / `🟢 可立项` / `🟡 待批准` / `🟢 已起草` / `🟢 已立项` / `🔵 实施中` / `✅ 已归档` / `⛔ 阻塞` / `❌ 取消` / `🔵 台账处理`（非 change 的 planner 动作）。
> **每次状态变更必须同时更新**：本表 + 对应 improvement `状态:` + §11 台账追加一行。

| # | change / 工件 | 优先级 | 状态 | 前置 | 判据来源 | AC 载体 | 证据指针 |
|---|---|---|---|---|---|---|---|
| 1 | `cpptlm-tlm-unit-spec-and-test-alignment` | P1 | ✅ 已归档（2026-12-23 · `2026-12-23-cpptlm-tlm-unit-spec-and-test-alignment` · AC-1~AC-6 PASS · 验收 `.rddf/reviews/cpptlm-tlm-unit-spec-and-test-alignment-verify.md` · `openspec validate --strict` 通过；提交 `83df64b0/3af48843/3d280a70/47d40398`） | — | 审计 A1~A4 | 有（AC-1~AC-6） | `.rddf/reviews/cpptlm-tlm-unit-spec-and-test-alignment-verify.md` · `openspec/changes/archive/2026-12-23-cpptlm-tlm-unit-spec-and-test-alignment/` |
| 2 | `cpptlm-tlm-unit-nested-port-error-path` | P1 | ✅ 已归档（2026-12-23 · `2026-12-23-cpptlm-tlm-unit-nested-port-error-path` · AC-1~AC-5 PASS · 验收 `.rddf/reviews/cpptlm-tlm-unit-nested-port-error-path-verify.md`；提交 `a929345d/87ac2d8e/8ed00f6f`） | — | 审计 D1 | 有（AC-1~AC-5） | `.rddf/reviews/cpptlm-tlm-unit-nested-port-error-path-verify.md` · `openspec/changes/archive/2026-12-23-cpptlm-tlm-unit-nested-port-error-path/` · `.rddf/improvements/cpptlm-tlm-unit-nested-port-error-path.md` · `include/core/tlm_unit_packet_port.hh:94,107,195,208` · `include/core/tlm_unit_error.hh:18-22` · `include/core/tlm_unit.hh:65-75,220-257` · `src/core/module_factory.cc:745-764` |
| 3 | `cpptlm-tlm-unit-doc-guide-agents-sync` | P2 | ✅ 已归档（2026-12-23 · `2026-12-23-cpptlm-tlm-unit-doc-guide-agents-sync` · AC-1~AC-6 PASS · 验收 `.rddf/reviews/cpptlm-tlm-unit-doc-guide-agents-sync-verify.md`；提交 `6600611a/1e3381ad/b924d51e/140bd8ad`） | 1 归档（已满足）；CL-2 无阻塞（仅 B6附 一行口径同步，CL-2 新测试 format 自担） | 审计 B6~B10 + D2 | 有（AC-1~AC-6） | `.rddf/reviews/cpptlm-tlm-unit-doc-guide-agents-sync-verify.md` · `openspec/changes/archive/2026-12-23-cpptlm-tlm-unit-doc-guide-agents-sync/` · `.rddf/improvements/cpptlm-tlm-unit-doc-guide-agents-sync.md` · `docs/guide/TLM_UNIT_DEVELOPER_GUIDE.md:258` · `docs/guide/TLM_UNIT_EXAMPLES.md:7` · `docs/guide/README.md:20` · `include/core/AGENTS.md:3` · `src/core/AGENTS.md:3-9` · `docs/ONBOARDING.md` · `include/core/tlm_unit_packet_shell.hh:68-69` · `test/test_tlm_unit_{consistency,port_helper}.cc` · `test/test_tlm_unit_poc_verification.cc`（CL-1 引入的 format 债，见 §11） |
| 4 | D3 backlog 登记（I12 / `send` 去重） | P2 | ✅ 已登记（2026-12-23 复核：`.rddf/improvement-suggestions.md` 已含 `cpptlm-tlm-unit-i12-tick-cache-probe` / `cpptlm-tlm-unit-send-dedupe` 行，标注「待起草」；⛔ 未立项） | — | 审计 D3 | 无 change | `.rddf/improvement-suggestions.md`（`## 2026-12-22 · TlmUnit hardening 后续 backlog`） · `.rddf/improvements/cpptlm-tlm-unit-hardening.md:56,168,189-191` |
| 5 | D4 `V17-17` / `V17-21` 处置 | P2 | ✅ 已裁决 = `deferral-rationale`（2026-12-23 user 选 A；落盘见 §11；doc17 复选框 `[ ]` 保持） | — | 审计 D4 | 无 change | `docs/architecture/17-tlm-unit-poc-verification.md:531,540` · `.rddf/reviews/tlm-unit-coverage-actions-2026-12-16.md` · §11 末条 |
| 6 | C1 `iteration.json` 对账 | — | ✅ 已对账（2026-12-23 · `rddf archive-sync` ×14 tlm-unit change；32/32 tlm-unit 条目 `archived`；`.rddf/state/iteration.json` 为 gitignore，本地状态） | — | 审计 C1 | 无 change | `.rddf/state/iteration.json`（本地；`rddf archive-sync <name>`） |
| 7 | C2~C4 台账对账 | — | 🔵 台账处理（2026-12-22 planner 已修；2026-12-23 本轮补 CL-1 回执） | — | 审计 C2~C4 | 无 change | `.rddf/state/.planner-handoff.json` · `.rddf/improvements/cpptlm-tlm-unit-{reset,port-helper,consistency,spec-doc-hygiene,p5-leaf-shell-pilot,hardening}.md` · `obj-tlm-unit-assembly.md` rows 18~22 / §3.1 |
| 8 | 旧 objective `obj-tlm-unit-assembly` 收口 | — | ✅ 已收口（2026-12-22 · `status: completed`） | DoD-1b | G4 | — | `.rddf/roadmap/objectives/obj-tlm-unit-assembly.md` |

**上一批已关闭工件（仅留指针，⛔ 不在本表跟踪）**：批次 1 文档回填（architect `81b1c5af`）· P5 + hardening C1~C4 + 通用基础设施 6 change（均归档，见 `obj-tlm-unit-assembly.md` §5）。

---

## 9. 目标依赖与 Decision Gate

### 9.1 前置 objective 依赖

`obj-tlm-unit-assembly`（2026-12-22 收口 `completed`）：本 objective 承接其归档后审计残余；`manual_deps: []`。两者同属 `phase-1`。

### 9.2 Go / No-Go Decision Gate

| Gate | 触发点 | 判据 | No-Go 处置 |
|---|---|---|---|
| **G1 · CL-2 确认门（D1）** | CL-2 进 builder P0 前 | 先补嵌套 TlmUnit 端口错误负例测试确认 D1：① 若实际消息已含装配路径 ⇒ 记 `no-op` + 证据（关闭 D1）；② 若仅含局部名且修法在「错误消息」内（契约已声明装配路径）⇒ 按 AC 修；③ 若需改契约语义 / 公共 API / 冻结面 ⇒ 停，按 `design_drift` 交 architect（planner 不自行放宽） | ②按 AC 走；③交 architect 裁（ADR SU / 新 ADR）后重评；①关闭 D1 并删/简化 CL-2 |
| **G2 · 立项门** | 每个 CL-x 起草 improvement 后 | improvement 5 段 + AC 已落盘 + metis 1 轮已回填 + user 明确批准（落 `.rddf/improvement-approved.md` + improvement `状态:` + `.planner-handoff.json`） | 未批准 ⇒ 不得进 builder P0；先回 planner 收敛 |
| **G3 · 验收门** | 每个 CL-x 归档前 | verifier 逐条 AC 工具证据 + 遗留清扫；`openspec validate <change> --strict` 通过；共享门禁（约束 6）全绿 | 路由回 builder（`implementation_gap`）或 planner（`plan_drift`） |
| **G4 · 本 objective 收口** | §2 DoD 判定 | DoD-1~DoD-8 全部满足或带 `deferral-rationale`；每条带判定证据 | 转 `deferred` 并登记 `deferral-rationale` |

---

## 10. next_sprint_candidates

**本 sprint 推荐主动作（唯一）**：

- **等待 user 批准 CL-2（`cpptlm-tlm-unit-nested-port-error-path`）** —— improvement 已起草 + metis 1 轮已回填（2026-12-23）；批准后落三处（`.rddf/improvement-approved.md` + improvement `状态:` + `.planner-handoff.json`）由 builder P0 立项。理由：D1 已实证（2026-12-23，本地探针）：嵌套 `box.inner` 的端口错误报 `[TlmUnit:inner] ...` / `error.unitName()=inner`，而契约要求 `<name>` 取装配路径；范围写死为端口层报错名取 `owner_->getStableId()` + `unit_name_` fallback，不动冻结面/codec 身份/公共 API。

**候选（⛔ 不与主动作并进；立项前须在 §11 追加 `go-decision` 行）**：

- **D4 裁决（user）**：已于 2026-12-23 裁决 = **A `deferral-rationale`**（落盘见 §11 末条；row 5 ✅）。
- **CL-3 已起草（`cpptlm-tlm-unit-doc-guide-agents-sync`）** —— docs-only + format；improvement + metis 1 轮已回填（2026-12-23），待 user 批准；scope = B6~B10（+ B6附 CL-2 口径一行）+ **3** 个 TlmUnit format 红文件。注意 `docs/guide/**` 不在 architect 写集 ⇒ builder 写。
- **后续迭代清扫**：补 `iteration.json` 中 `cpptlm-tlm-unit-spec-and-test-alignment` 若 archive-sync 漏登记（本轮已用 CLI 对账 14 项；再跑一次幂等即可）。

---

## 11. 跟踪台账（append-only）

> `kind` 取值：`deferral-rationale` / `go-decision` / `sprint-review` / `scope-change` / `adr-amendment`。只追加，不改写旧行。

| Sprint | kind | 内容 | Decision/调整 | 原因 |
|--------|------|------|---------------|------|
| sprint-2026-12 | sprint-review | 2026-12-22 TlmUnit 全量审计完成；批次 1（architect `81b1c5af`）清掉 B1~B5 + Verification 回填；残余 A1~A4 / D1~D4 / B6~B10 / C1~C4 登记为本 objective | — | 审计结论需要可跟踪载体，避免口头散落 |
| sprint-2026-12 | sprint-review | 新建 objective `objective-tlm-unit-audit-closeout`；旧 objective `objective-tlm-unit-assembly` 收口 `completed`（DoD-1b 达成 + rows 18~22 同步归档状态 + §3.1 ADR 状态同步） | — | 旧 objective 全部 DoD 达成；后续残余另立 objective 跟踪 |
| sprint-2026-12 | sprint-review | C2/C3/C4 对账（本轮 planner）：`.planner-handoff.json` 清理已归档 proposals、`improvements/{reset,port-helper,p5-leaf-shell-pilot}` 状态改「已完成并归档」、`hardening.md` AC-1~AC-9 回填、旧 objective rows 18~22 与 §3.1 更新 | — | 归档后 planner 侧单写台账未同步（审计 C2~C4） |
| sprint-2026-12 | scope-change | objective §5 新增 row 4（D3 backlog 登记）/ row 5（D4 V17-17/V17-21 裁决）/ row 6（C1 iteration 对账）为非 change 工件 | — | 审计项里非 change 性质的三项需要有跟踪位 |
| sprint-2026-12 | go-decision | 起草 CL-1 `cpptlm-tlm-unit-spec-and-test-alignment` improvement（5 段 + AC-1~AC-6）→ metis 1 轮 gap 分析并逐条处置回填（P0 全采纳：A1 方案/delta 结构固定、模拟合并+归档后复验、SHALL 映射表、A2/A3 正向断言+M6 deferral、AC-4 解析规则+强制负例） | 状态 `🟢 已起草`（待 user 批准）；row 1 状态同步 | 来源 = 审计 A1~A4 / objective §5 row 1；metis 材料已落盘「## metis 结论」 |
| sprint-2026-12 | go-decision | **user 批准 CL-1**（2026-12-22「批准」）⇒ 落三处（`.rddf/improvement-approved.md` + improvement `状态:` + `.planner-handoff.json::proposals_ready`）；row 1 → `🟢 可立项`（待 builder P0 生成 proposal） | 批准进入 rdd-builder P0（CL-1 先行，CL-2/CL-3 串行）；D4 未裁决不阻塞 | 用户指令「批准」；metis 1 轮已回填 |
| sprint-2026-12 | sprint-review | CL-1 `cpptlm-tlm-unit-spec-and-test-alignment` 归档收口（2026-12-23；`2026-12-23-cpptlm-tlm-unit-spec-and-test-alignment`；AC-1~AC-6 PASS；`83df64b0/3af48843/3d280a70/47d40398`）。planner 回执：row 1 → `✅ 已归档`；row 4 D3 复核为已登记（suggestions 两条 `待起草` 行存在）→ `✅ 已登记`；row 6 C1 通过 `rddf archive-sync` ×14 对账（32/32 tlm-unit 条目 `archived`）→ `✅ 已对账`；DoD-1/DoD-2/DoD-8 勾选，DoD-6 标记部分满足（D4 待裁决），DoD-7/C2~C4 本轮补 CL-1 回执；§4 约束 6 补「格式闸（TlmUnit 范围）`format.sh --check | grep tlm_unit` 0 红」。另：`feedback-20261222-001` 经 `rddf feedback resolve` 落盘 resolved（实现已落地 per user A）；frontmatter `feedback_status` 仍为 `needs-revision`（`rddf feedback resolve` 只改条目 resolution，不改 frontmatter——planner 手工归一为 `resolved` 以反映已收口事实，见本行证据）。 | — | verifier PASS（`.rddf/reviews/cpptlm-tlm-unit-spec-and-test-alignment-verify.md`）+ user 指令（先 P0 台账/format gate） |
| sprint-2026-12 | scope-change | CL-3 scope 显式纳入第 3 个 TlmUnit format 红文件 `test/test_tlm_unit_poc_verification.cc`（CL-1 触碰但未 format；`format.sh --check | grep tlm_unit` 当前 3 红）。DoD-5 文案同步扩为 3 文件。 | — | 防 CL-3 漏项（D2 原只列 2 文件） |
| sprint-2026-12 | go-decision | 起草 CL-2 `cpptlm-tlm-unit-nested-port-error-path` improvement（5 段 + AC-1~AC-5）→ metis 1 轮并逐条回填（P0/P1 全采纳：仅失败分支解析、两端口类 × 两错误路径 4 处覆盖矩阵 + 夹具前提断言、`poc_unit.hh:187-188` 偏差注释同步、红→绿证据格式固定、AC-4 去重指针化、公共 API 零变更判据、`owner_` 优先级与不缓存） | 状态 `🟢 已起草`（待 user 批准）；row 2 状态同步 | 来源 = 审计 D1 / objective §5 row 2；metis 材料已落盘「## metis 结论」 |
| sprint-2026-12 | go-decision | 起草 CL-3 `cpptlm-tlm-unit-doc-guide-agents-sync` improvement（5 段 + AC-1~AC-6）→ metis 1 轮并逐条回填（P0/P1 全采纳：ONBOARDING §2.9 手工增补 + 头部快照声明、B6 角色 2 前置与落位、B8 计数带命令口径、D2 逐文件 `clang-format` + token 比对、删 CL-2 硬依赖改 B6附 一行口径同步、B7 RESET 族口径、禁新增 scripts 闸） | 状态 `🟢 已起草`（待 user 批准）；row 3 状态同步 | 来源 = 审计 B6~B10 + D2 / objective §5 row 3 |
| sprint-2026-12 | go-decision | **user 批准 CL-2 / CL-3**（2026-12-23「批准」）⇒ 落三处（`.rddf/improvement-approved.md` + 两份 improvement `状态:` 行 + `.rddf/state/.planner-handoff.json::proposals_ready` 两条 approved:true）；row 2 / row 3 → `🟢 可立项`（待 builder P0 生成 proposal；CL-2 先行 → CL-3 串行，同时刻 active ≤1） | 批准进入 rdd-builder P0 | 用户指令「批准」；metis 1 轮均已回填 |
| sprint-2026-12 | deferral-rationale | D4（doc17 V17-17 / V17-21 保持 `[ ]`，不新开 change）：① 接受理由 = V17-17 须在可访问环境按钉死 commit 复核外部 gem5 `file:line`（本环境克隆权限被拒，2026-12-16 oracle 复核确认无法实测），且仓内行号漂移 / design 引用块改正文规则涉 architect / 归档历史文件；V17-21 需统一强度档词表 + 拆 smoke 例 LABEL + §6 补强度列 + `scripts/test/tlm_unit_migration_ledger_check.sh` 补 T1'④ 计数对账 —— 属真实 PoC 准则/终止断言补强，超本轮审计收口范围；② 被否方案 = B（立 CL-4 补证据/补强后再勾选；V17-17 受环境阻塞且成本 > 收口收益）；③ 接受人 = user（2026-12-23 裁决选 A）；④ 到期复核点 = 2027-03-22（objective `review_by`），届时按 `.rddf/reviews/tlm-unit-coverage-actions-2026-12-16.md` §四 与 doc17 §10 最小闭环条件重评（环境可访问 / 有预算则转立项） | DoD-6 满足；row 5 → ✅ 已裁决；doc17 复选框不代勾（architect 写集） | user 2026-12-23 裁决（question 选 A）；D4 不阻塞 CL-2/CL-3 |
| sprint-2026-12 | sprint-review | CL-2 `cpptlm-tlm-unit-nested-port-error-path` 归档收口（2026-12-23；`2026-12-23-cpptlm-tlm-unit-nested-port-error-path`；AC-1~AC-5 PASS（context AC-1~AC-21 全 pass）；`a929345d/87ac2d8e/8ed00f6f`；verifier PASS `.rddf/reviews/cpptlm-tlm-unit-nested-port-error-path-verify.md`）。planner 回执：row 2 → `✅ 已归档`；DoD-3 勾选（D1 实证存在 → `errorUnitName()` 取 `owner_->getStableId()` + 4 处取名点 + 红→绿证据）；DoD-8 共享门禁证据见 verify 报告（889069/2851 绿、0 ASan 错、`port_manager.hh` 帧 0、LSan 261066 B 基线、冻结面零 diff、`--list-types count=65`、文档三闸 rc=0） | — | verifier PASS + builder P3 archive |
| sprint-2026-12 | sprint-review | CL-3 `cpptlm-tlm-unit-doc-guide-agents-sync` 归档收口（2026-12-23；`2026-12-23-cpptlm-tlm-unit-doc-guide-agents-sync`；AC-1~AC-6 PASS（context AC-1~AC-22 全 pass）；`6600611a/1e3381ad/b924d51e/140bd8ad`；verifier PASS `.rddf/reviews/cpptlm-tlm-unit-doc-guide-agents-sync-verify.md`）。planner 回执：row 3 → `✅ 已归档`；DoD-4 / DoD-5 勾选（B6~B10 逐条修复 + 三文档闸 rc=0；format-only commit `1e3381ad` 恰含 3 文件、`format.sh --check | grep tlm_unit` 0 红）；DoD-8 共享门禁证据见 verify 报告；同步 `.rddf/improvement-suggestions.md` 与 `.rddf/improvement-approved.md` 的 CL-2/CL-3 状态为已归档 | — | verifier PASS + builder P3 archive |
| sprint-2026-12 | sprint-review | **本 objective 收口**（2026-12-23 · planner）：DoD-1~DoD-8 全满足（DoD-1/2 CL-1 · DoD-3 CL-2 · DoD-4/5 CL-3 · DoD-6 D3 登记 + D4 deferral-rationale（到期复核 2027-03-22）· DoD-7 C1~C4 对账 · DoD-8 各 change verifier 共享门禁）⇒ `status: completed`；`openspec/changes/` active = 0；iteration CL-2 4/4、CL-3 6/6 均 `archived`；worktree/分支无残留 | `status: completed` | G4 达成（DoD 逐条带判定证据） |

---

## 12. 状态更新协议

**谁写**：`rdd-planner`（唯一写入方）。其他角色发现状态不一致 ⇒ 报告并交 planner，⛔ 不手改本文件。

**何时写**（任一触发）：① change 立项 / 归档；② improvement `状态:` 变化；③ 候选 change 顺序 / 范围变化；④ 判据勾选数变化；⑤ D3/D4/C1 处置结果变化。

**写什么**（四步，缺一不可）：① §5 状态跟踪表；② §11 台账追加一行；③ 对应 `.rddf/improvements/<name>.md` 的 `状态:` 字段；④ 若涉 ADR/架构文档 ⇒ 提示 architect（planner 不写 `docs/adr/**` / `docs/architecture/**`）。

**一致性校验**（每次写后跑）：

```bash
# 1) 已立项集合 ↔ 目录（只比「🟢 已立项 / 🔵 实施中」）
ls openspec/changes/ | grep -v archive

# 2) 归档集合 ↔ 本表（逐条按名核）
for n in cpptlm-tlm-unit-spec-and-test-alignment cpptlm-tlm-unit-nested-port-error-path cpptlm-tlm-unit-doc-guide-agents-sync; do
  ls -d openspec/changes/archive/*-"$n" >/dev/null 2>&1 || echo "MISSING $n"
done

# 3) 证据指针存在性（只取反引号内路径）
grep -oE '`[^`]*(\.rddf|openspec|docs)/[^`]*`' .rddf/roadmap/objectives/obj-tlm-unit-audit-closeout.md \
  | tr -d '`' | sed 's/[:#].*$//' | sort -u | while read p; do
  ls -d $p >/dev/null 2>&1 || echo "DANGLING $p"
done

# 4) main spec 全 strict valid + 假通过测试仍在位
for s in tlm-unit-assembly-surface tlm-unit-kernel tlm-unit-packet-plane tlm-unit-poc-verification tlm-unit-port-consolidation; do
  openspec validate "$s" --type spec --strict --json | grep -q '"valid": true' || echo "INVALID $s"
done
```

**到期动作**（`review_by` = 2027-03-22 前）：§11 追加 `sprint-review` 行 + 重跑上述 4 条校验 + 输出「§5 ↔ 磁盘 ↔ 证据指针」差异清单；差异非空 ⇒ 逐条修正后再追加一行记录（⛔ 不得静默改）。
