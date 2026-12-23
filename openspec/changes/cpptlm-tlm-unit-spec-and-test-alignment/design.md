# Design: cpptlm-tlm-unit-spec-and-test-alignment

## 1. 目的、依据与边界

收敛 TlmUnit 审计残余 A1~A4：`tlm-unit-port-consolidation` main spec strict 通过 + 两份 main spec 的 Purpose 过期引用更正 + `V17-13` 测试从假通过改为真实 `## Status` 段状态词断言。

- 需求真源：`.rddf/improvements/cpptlm-tlm-unit-spec-and-test-alignment.md`（5 段 + AC-1~AC-6；metis 1 轮已回填）。
- 跟踪：`objective-tlm-unit-audit-closeout`（`.rddf/roadmap/objectives/obj-tlm-unit-audit-closeout.md` §5 row 1）。
- 决策真源：`ADR-X.18`（Accepted 2026-12-18）· `ADR-X.21`（Accepted 2026-12-16）· `ADR-X.25`（Accepted 2026-12-22）。
- 先例：C4 `cpptlm-tlm-unit-spec-doc-hygiene`（delta spec + 模拟归档合并验证）；Purpose 直改先例 `cpptlm-tlm-unit-assembly-surface-purpose-fix`（Purpose 不属 requirement，delta 无法表达 ⇒ main spec 直改）。

**变更面**：

| 类型 | 路径 | 说明 |
|---|---|---|
| change 载体 | `openspec/changes/cpptlm-tlm-unit-spec-and-test-alignment/{proposal.md,design.md,tasks.md,.openspec.yaml}` | P0/P1 生成/撰写 |
| delta spec | `openspec/changes/cpptlm-tlm-unit-spec-and-test-alignment/specs/tlm-unit-port-consolidation/spec.md` | `## MODIFIED Requirements` · 仅 `tlm-unit-port-ownership-single-source`（A1） |
| main spec（直改） | `openspec/specs/tlm-unit-port-consolidation/spec.md`（Purpose 两行）· `openspec/specs/tlm-unit-poc-verification/spec.md`（Purpose 一行） | A2/A3：Purpose 不属 requirement，delta 无法表达（先例 `assembly-surface-purpose-fix`） |
| 测试 | `test/test_tlm_unit_poc_verification.cc`（仅 `V17-13` 块 + 注释/标题 + 局部解析 helper） | A4 |
| 测试（scope 扩项） | `test/test_tlm_unit_kernel.cc`（仅 A-16 断言 + 相邻注释） | A5：同步批次1 `81b1c5af` doc02 §10 文案（2026-12-23 user 裁决） |

**Out of Scope（⛔ 不碰）**：`docs/adr/**`、`docs/architecture/**`（doc17:537 历史判据文本保留）· `include/**`、`src/**` · 其它 main spec · 其它测试（例外：A-16 断言同步按 2026-12-23 user 裁决纳入，见 §4.1）· `TxnBlock` / 冻结面 4 头 / 23 ABI / `--list-types`。

---

## 2. A1：`tlm-unit-port-consolidation` strict 收敛（delta）

### 2.1 方案

采用 metis 固定方案：**保留 requirement ID `tlm-unit-port-ownership-single-source` 与 scenario 标题 `POR-01` / `POR-02`**；requirement 正文瘦身（核心规范句保留，≤500 字符由 validator 判定），解释性括注/边界细则移入现有 scenarios 的 `AND ... SHALL ...` 判据。

- delta 文件：`openspec/changes/cpptlm-tlm-unit-spec-and-test-alignment/specs/tlm-unit-port-consolidation/spec.md`（`## MODIFIED Requirements`，包含 `POR-01` / `POR-02` 两条既有 scenario（按名保留），不新增 requirement / scenario）。
- 不直接改该 requirement 的 main spec 正文；由 `openspec archive` 合并（模拟合并已验证 `~ 1 modified`，`openspec validate --type spec --strict --json` → `valid=true, issues=[]`，5 份 TlmUnit spec 全 valid）。
- 要求正文改动：

**原正文**（>500 字符）：
> 跨 `TlmUnit` 外部 Packet 端口的所有权 SHALL 只有一条契约，由 `include/core/` 的端口实现承载：入向原包由接收方用统一 RAII 守卫释放（所有权在入队成功时转移——`recvReq` 抛异常 ⇒ 该次 `recvReq` 的入参未被端口接管）；出向 `send()` 一经调用即消费原包（成功 / 校验失败 / 投递失败【含「未投递」】全部路径）⇒ 调用方永不释放（⛔ 含 `catch` 中；⛔ 含「端口未绑定」——该副本亦由 `send` 内部释放）。⛔ SHALL NOT 存在第二套外部 Packet 平面端口实现（含 `include/poc/`）。入向端口的校验序 SHALL 以 `tlm-unit-packet-port` 的固定顺序为准（该 Requirement 是唯一枚举处）⇒ 本 Requirement 不复述本地枚举；⛔ 「端口层只做三项 / 不含方向·身份」类表述作废（固定序含身份序；⛔ 不含方向序 —— 方向违例在 codec 层 `require_direction` / drain 阶段判定）。

**新正文**（delta 中）：核心句保留；细则展开到 `POR-01` 的 AND 条目（含「`recvReq` 抛异常入参未被接管」「`send()` 全路径 + catch/未绑定」「校验序引用 + 含身份序/不含方向序 + 方向违例判定位置」）与 `POR-02` 的 AND 条目（「⛔ SHALL NOT 存在第二套外部 Packet 平面端口实现（含 `include/poc/`）」）。

### 2.2 SHALL 语义保全映射表（AC-1 证据；missing=0）

| # | 原规范句（关键语义） | 新位置 |
|---|---|---|
| 1 | 所有权 SHALL 只有一条契约，由 `include/core/` 的端口实现承载 | requirement 正文首句（保留） |
| 2 | 入向原包由接收方用统一 RAII 守卫释放 | requirement 正文 + `POR-01` THEN（`PacketReleaseGuard`） |
| 3 | 所有权在**入队成功时**转移 | requirement 正文（保留） |
| 4 | `recvReq` 抛异常 ⇒ 该次 `recvReq` 的入参**未被端口接管**（调用方仍拥有） | `POR-01` THEN 子项 + `POR-01` AND 条目「入向端口 `recvReq` 抛异常时，该次 `recvReq` 的入参 SHALL NOT 被端口接管（调用方仍拥有并负责释放）」 |
| 5 | 出向 `send()` 一经调用即**消费原包**（成功 / 校验失败 / 投递失败含「未投递」全部路径） | requirement 正文（保留全部路径括注）+ `POR-01` AND 条目（成功/校验失败/投递失败含未投递全部路径） |
| 6 | 调用方**永不释放**（⛔ 含 `catch` 中；⛔ 含「端口未绑定」——副本由 `send` 内部释放） | requirement 正文「调用方永不释放」+ `POR-01` AND 条目（⛔ 含 catch / ⛔ 含端口未绑定） |
| 7 | ⛔ SHALL NOT 存在第二套外部 Packet 平面端口实现（含 `include/poc/`） | requirement 正文 + `POR-02` AND 条目（⛔ SHALL NOT 存在第二套…） |
| 8 | 入向端口校验序 SHALL 以 `tlm-unit-packet-port` 的固定顺序为准（该 Requirement 是**唯一**枚举处；本 Requirement 不复述） | requirement 正文 + `POR-01` AND 条目（固定顺序为准 / 唯一枚举处 / 不复述本地枚举） |
| 9 | 「端口层只做三项 / 不含方向·身份」类表述**作废**（固定序含身份序、⛔ 不含方向序；方向违例在 codec 层 `require_direction` / drain 阶段判定） | requirement 正文（作废句）+ `POR-01` AND 条目（含身份序 / 不含方向序 / 方向违例判定位置） |

### 2.3 验证（已预演，实施后须在 worktree 复跑）

- `openspec validate cpptlm-tlm-unit-spec-and-test-alignment --strict` → `Change ... is valid`;
- 模拟归档合并（scratch `/tmp/opencode/sim2`：`openspec archive ... --yes`）→ `openspec/specs/tlm-unit-port-consolidation/spec.md` `~ 1 modified`；5 份 TlmUnit spec `--type spec --strict --json` 均 `valid=true, issues=[]`。

---

## 3. A2 / A3：Purpose 过期引用（main spec 直改）

依据 `cpptlm-tlm-unit-assembly-surface-purpose-fix` 先例：`## Purpose` 不属 requirement，delta 无法表达 ⇒ 直接最小改 main spec 对应行（独立于 delta 合并，模拟归档合并后 Purpose 行保持）。

- **A2** `openspec/specs/tlm-unit-port-consolidation/spec.md:6-7`：
  - `ADR-X.21` / `ADR-X.18` 的 `Proposed` → `Accepted`（保留原 D4/D5 与 SU 说明）；
  - `:7` 改为：M4 边界单入口（`cpptlm-tlm-unit-m4-boundary-single-entry`，2026-12-16 归档）与 M5 `payload_type`（`cpptlm-tlm-unit-payload-type-validation`，2026-12-08 归档）已落地；M6 小债按 2026-12-18 user 裁决 **deferral**（4 项小债显式接受，⛔ 非已实现）。
- **A3** `openspec/specs/tlm-unit-poc-verification/spec.md:6`：`ADR-X.18` 的 `Proposed` → `Accepted`。
- 验证：Purpose 段 `Proposed` 计数 0；正向含正确 ADR 指针 + `Accepted` + M4/M5 归档日期 + M6 deferral 口径；全文件 `Proposed` 计数 0；A3 除该行外零改动。

---

## 4. A4：`V17-13` 真断言 + 强制负例

`test/test_tlm_unit_poc_verification.cc` 的匿名命名空间新增两个局部 helper（⛔ 不引入新公共 helper）：

- `adr_status_line_section(const std::string& text)`：按行扫描，**精确**匹配标题行 `## Status`（⛔ 不匹配 `## Status Update`）→ 其后**首个非空行**（遇到下一个 `## ` 标题前）；缺失 ⇒ 返回 `""`。
- `adr_status_word_section(const std::string& text)`：取上一行原始文本，用封闭词表（同 `scripts/docs/gen_adr_index.py::VOCAB`：已签发/已实施/已确认/Accepted/Proposed/起草中/部分实施/提案/待确认）找**最后命中词**（同 `normalize` 语义）；无命中/空行 ⇒ 返回 `""`。

`TEST_CASE("V17-13: ADR-X.18 状态为 Accepted（gate 已解除）", "[poc_ledger]")`：

1. `status = adr_status_word_section(read_file(ADR-X.18))`；`REQUIRE_FALSE(status.empty())`；`REQUIRE(status == "Accepted")`；
2. **负例 1**：取 `adr_status_line_section(adr)`，将其中的 `Accepted` 替换为 `Proposed` 后构造变异文本 ⇒ `REQUIRE(adr_status_word_section(mutated) == "Proposed")`（证明不会假绿）；
3. **负例 2**：在 adr 文本后追加 `## Status Update\n\n- 历史：Proposed -> Accepted。\n` ⇒ `REQUIRE(adr_status_word_section(with_history) == "Accepted")`（历史 SU 不干扰）；
4. **缺失边界**：`# ADR\n\n## Context\n` ⇒ 空串；`## Status\n\n## Context\n` ⇒ 空串；状态段无词表命中 ⇒ 空串（调用方 REQUIRE 失败，⛔ 不静默）；
5. 注释与标题更新（`TEST_CASE("V17-13` 行**不含** `Proposed`）；注释注明：ADR 状态合法变更时须同步本判据；`docs/architecture/17-tlm-unit-poc-verification.md:537` 的 V17-13 原文保留为历史判据文本（architect 写集，不改）。

---

## 4.1 A-16 既有回归修复（scope 扩项，2026-12-23 user 裁决）

- **根因**：批次1 commit `81b1c5af` 将 `docs/architecture/02-transaction-architecture.md` §10 文案从 `Phase 1 契约层已实施 / 生产未接线` 同步为 `P1 契约层已实施（...）`；`test/test_tlm_unit_kernel.cc:877`（A-16）仍断言旧字面量 `Phase 1 契约层已实施` ⇒ HEAD 基线 `[tlm_unit]` 1 failed（主仓同失败）。
- **修法（最小）**：仅把该断言同步为当前文案 `P1 契约层已实施`，并更新相邻注释；`TxnBlock` 断言保持不变；⛔ 不改 `docs/architecture/**`。
- **验证**：`./build/bin/cpptlm_tests "[tlm_unit]" -r compact` 全绿（计数以实跑为准）。

---

## 5. 回归面与门禁（AC-5）

共享门禁真源 = `obj-tlm-unit-audit-closeout.md` §4 约束 6：

- `[tlm_unit]`（含 `[poc_ledger]`）· `[pcie]` · `[cep]` · `[dgpu_soc_timing]` · `[simmodule],[chstream],[phase6]` 全绿；
- Debug+ASan `~[vram_ctrl]`：无 `ERROR: AddressSanitizer`、`port_manager.hh` 帧 0、LSan ≤ `.rddf/reviews/cpptlm-tlm-unit-general-infrastructure-v25-mapping.md` §4 基线（`261066 byte(s) leaked in 1667 allocation(s)`）；
- 冻结面 4 头零 diff（`include/abi/cpptlm_emulator.h` / `include/tlm/gpu/pcie_endpoint_tlm.h` / `include/bundles/pcie_bundles_tlm.hh` / `include/tlm/gpu/pcie_display_device.hh`）、`TxnBlock` 8 字段不变、`include/core/tlm_unit_codec.hh` 身份语义不变；
- `./build/bin/cpptlm_sim --list-types --json` count==65；
- 文档三闸：`scripts/test/docs_index_consistency_check.sh` · `docs_sync_check.sh --strict` · `markdown_link_check.sh` 全过；
- 用例数/断言数只记「实跑值」不硬编码。

## 6. Diff 白名单（AC-6）

- **归档前**：`openspec/changes/cpptlm-tlm-unit-spec-and-test-alignment/**`（proposal/design/tasks/.openspec.yaml/specs delta）+ `test/test_tlm_unit_poc_verification.cc` + `test/test_tlm_unit_kernel.cc`（仅 A-16 断言与相邻注释）+ 2 份 main spec 的 Purpose 两行（A2/A3 直改）；⛔ 无 `docs/adr/**`、`docs/architecture/**`、`include/**`、`src/**`、其它 main spec。
- **归档后**：4 个最终文件（`openspec/specs/tlm-unit-port-consolidation/spec.md` · `openspec/specs/tlm-unit-poc-verification/spec.md` · `test/test_tlm_unit_poc_verification.cc` · `test/test_tlm_unit_kernel.cc`）+ 归档移动目录。

## 7. AC → Task 映射

| Task | AC |
|---|---|
| Task 1（A1 delta + 模拟合并 strict） | AC-1 / AC-6 |
| Task 2（A2/A3 Purpose 直改 + 正负断言） | AC-2 / AC-3 |
| Task 3（A4 V17-13 真断言 + 负例） | AC-4 |
| Task 4（共享门禁 + 收口卫生） | AC-5 / AC-6 |
| Task 5（A-16 既有回归修复 · scope 扩项） | AC-5 / AC-6 |
