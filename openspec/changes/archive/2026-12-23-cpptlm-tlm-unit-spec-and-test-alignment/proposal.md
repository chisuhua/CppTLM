# cpptlm-tlm-unit-spec-and-test-alignment

**ac_sharing**: full
**source_improvement**: cpptlm-tlm-unit-spec-and-test-alignment
**siblings**: []

## Why

1. `openspec validate tlm-unit-port-consolidation --type spec --strict --json` 当前 `valid=false`（`requirements[0]` >500 字符 WARNING）；5 份 TlmUnit main spec 中唯一失败项，C4/I8 只收敛了 `tlm-unit-packet-plane`（见 `.rddf/reviews/cpptlm-tlm-unit-spec-doc-hygiene-verify.md`）⇒ 审计 A1。
2. 该 spec Purpose 仍引用 `ADR-X.21`/`ADR-X.18` 为 `Proposed`、且称 M4/M5/M6「后续独立 change」，与实况（ADR Accepted；M4/M5 已归档；M6 已 deferral 接受）矛盾 ⇒ 下游按 spec 规划会基于过期前提。
3. `tlm-unit-poc-verification` Purpose 仍写 `ADR-X.18` `Proposed`（2026-12-18 已 Accepted）⇒ 同一类过期引用。
4. `test/test_tlm_unit_poc_verification.cc` 的 `V17-13` 断言仅匹配全文 `Proposed` ⇒ 在 ADR 已 Accepted（且 `## Status Update` 历史含 `Proposed`）的情况下**假绿**；既是过期判据也是假阳性测试，须改成可证伪的真实状态校验。

- 决策真源：`docs/adr/ADR-X.18-tlm-unit-forward-direction-contract.md`（Accepted 2026-12-18）· `docs/adr/ADR-X.21-tlm-unit-packet-plane-contract.md`（Accepted 2026-12-16）· `docs/adr/ADR-X.25-tlm-unit-general-infrastructure.md`（Accepted 2026-12-22）。
- 契约真源：`openspec/specs/tlm-unit-port-consolidation/spec.md` · `openspec/specs/tlm-unit-poc-verification/spec.md`。
- 审计来源：2026-12-22 TlmUnit 全量只读审计（残余 A1~A4）；跟踪载体 objective `.rddf/roadmap/objectives/obj-tlm-unit-audit-closeout.md` §1 / §5 row 1。
- 先例（交付方式）：C4 `cpptlm-tlm-unit-spec-doc-hygiene`（I8 收敛 `tlm-unit-packet-plane` strict 失败）—— 见 `.rddf/improvements/cpptlm-tlm-unit-spec-doc-hygiene.md`、`.rddf/reviews/cpptlm-tlm-unit-spec-doc-hygiene-verify.md`（AC-1 用「delta spec + 模拟归档合并副本验证」；不改 main spec 直到归档）。

## What Changes

**In Scope**:

- **A1（`tlm-unit-port-consolidation` strict 收敛）**：`openspec/specs/tlm-unit-port-consolidation/spec.md` 的 requirement `tlm-unit-port-ownership-single-source` 正文 > 500 字符（`openspec validate ... --type spec --strict --json` 报 `requirements[0]` WARNING ⇒ `valid=false`）。**已定方案（metis 处置）**：**保留 requirement ID 与 scenario 标题不变**，把正文瘦身到 validator 通过（≤500 字符，以 validator 判定为准），把解释性括注/边界细则移入现有 scenarios `POR-01` / `POR-02` 的 WHEN/THEN/AND 判据（允许补 `AND ... SHALL ...` 句，⛔ 不新增空壳 scenario）。**若 builder 认为必须拆条**：必须用 `## MODIFIED Requirements` 改原 ID（原 ID 不消失）+ `## ADDED Requirements` 新 ID，保留 `POR-01`/`POR-02` 标题与全部 SHALL 语义，且把拆分理由写入 design。**delta 形态**：`openspec/changes/cpptlm-tlm-unit-spec-and-test-alignment/specs/tlm-unit-port-consolidation/spec.md`（不直接改 main spec；按 C4 先例由 `openspec archive` 合并）；builder 在 design/验证中落**「原 spec 规范句 → 新位置」逐条映射表**，证明 missing=0、无删减、无重复矛盾。
- **A2（同 spec Purpose 过期引用）**：`tlm-unit-port-consolidation/spec.md:6-7` 的 `ADR-X.21` / `ADR-X.18` 状态词 `Proposed` → 统一改为 **`Accepted`**（⛔ 不得删状态词/删行）；`:7` 的「M4 边界单入口 / M5 `payload_type` / M6 小债为后续独立 change」改为：M4（`cpptlm-tlm-unit-m4-boundary-single-entry`，2026-12-16 归档）与 M5（`cpptlm-tlm-unit-payload-type-validation`，2026-12-08 归档）**已落地**；M6 写为「按 2026-12-18 user 裁决 **deferral**（4 项小债显式接受，⛔ 非已实现）」。
- **A3（`tlm-unit-poc-verification` Purpose 过期引用）**：`tlm-unit-poc-verification/spec.md:6` 的 `ADR-X.18` 状态词 `Proposed` → `Accepted`（⛔ 不删行）。delta 形态同上（`specs/tlm-unit-poc-verification/spec.md` 的 `## MODIFIED Requirements` 对应 requirement 的 body 不含 Purpose——**若 Purpose 不属 requirement、delta 无法表达**：则 builder 按现有 OpenSpec 能力选择「`openspec` 支持的方式修改 Purpose」或**直接最小改 main spec 该行（独立提交，注明原因）**，并在 tasks 写明；两种都必须达成 AC-3 的正向断言）。
- **A4（V17-13 假通过测试修正）**：`test/test_tlm_unit_poc_verification.cc:385-392` 的 `V17-13` 用例改为**校验 ADR-X.18 真实 `## Status` 段的终态词**：
  - **解析规则与 `scripts/docs/gen_adr_index.py` 同源**：精确匹配 `## Status` 标题行（⛔ 不匹配 `## Status Update`）→ 取其**后首个非空行** → 用 `VOCAB` 封闭词表取**最后一个命中词**（当前 ADR-X.18 该行词尾为 `— Accepted`）→ 断言 == `Accepted`；
  - 解析器放**测试文件内局部静态小函数**（⛔ 不引入公共 helper / 新框架）；缺 `## Status`、段后无词、无状态词 ⇒ 测试**必须失败**（不得返回空串被忽略）；
  - **强制负例 fixture（两类都要）**：① 把读入文本的 `## Status` 首行末词替换为 `Proposed` ⇒ 断言判失败（证明不再假绿）；② 保留 `## Status Update` 历史段中含 `Proposed`/`Accepted` 的文本 ⇒ 判定结果不变（仍 `Accepted`）；
  - 用例标题与注释同步（`TEST_CASE` 名不再含「状态为 Proposed」；注释注明：ADR 未来状态合法变更时须同步更新本判据；`docs/architecture/17-tlm-unit-poc-verification.md:537` 的 V17-13 原文保留为**历史判据文本**，⛔ 不属本 change 写集、不改）；保持 `[poc_ledger]` 标签。
- **A5（scope 扩项 · A-16 既有回归修复，2026-12-23 user 裁决）**：批次1（commit `81b1c5af`）已把 `docs/architecture/02-transaction-architecture.md` §10 文案从「Phase 1 契约层已实施」同步为「P1 契约层已实施」，但 `test/test_tlm_unit_kernel.cc:877`（A-16）仍断言旧文案 ⇒ `[tlm_unit]` 在 HEAD 基线 1 failed。**扩 scope**：仅把 A-16 断言与相邻注释同步到当前 doc02 §10 文案（⛔ 不改 `docs/architecture/**`），恢复共享门禁 `[tlm_unit]` 全绿。

**Out of Scope**:

- ⛔ 不改 ADR 正文 / `docs/adr/**`、`docs/architecture/**`（architect 写集；`doc17:537` 属历史判据文本，不在本 change 重写）。
- ⛔ 不改生产代码（`include/**`、`src/**`）；D1（嵌套端口错误装配路径）归 CL-2，本 change 不碰。
- ⛔ 不改其他 main spec（另 3 份已 strict valid）；不改 `tlm-unit-packet-plane/spec.md`；不改 `tlm-unit-kernel/spec.md`。
- ⛔ 不修其他测试/文档残留（B6~B10 → CL-3；D2 格式债 → CL-3；D3/D4/C1 台账 → 非 change；**例外**：A-16 断言同步按 2026-12-23 user 裁决纳入本 change，见 A5）。
- ⛔ 不新增公共 API / 不改冻结面 4 头 / 23 ABI / `TxnBlock` 8 字段 / `tlm_unit_codec.hh` 身份语义 / `--list-types` 65。

## Capabilities

- `tlm-unit-port-consolidation` main spec（归档合并后）：strict valid（`valid=true` / `issues=[]`）+ Purpose 状态/推进口径与 ADR/归档实况一致，所有权契约语义不删减（ID 与 scenario 标题保留）。
- `tlm-unit-poc-verification` main spec：Purpose 上游决策状态与 ADR 实况一致。
- `test/test_tlm_unit_poc_verification.cc`：`V17-13` 用与 `gen_adr_index.py` 同源的解析规则校验 ADR-X.18 `## Status` 终态词（Accepted），两类负例证明不再假绿、不被历史 SU 文本干扰。
- 5 份 TlmUnit main spec 子集全部 strict valid（无新增失败 spec）。

## Impact

- **规格/测试面（归档后最终 4 文件）**：`openspec/specs/tlm-unit-port-consolidation/spec.md` · `openspec/specs/tlm-unit-poc-verification/spec.md` · `test/test_tlm_unit_poc_verification.cc`（仅 `V17-13` 块及注释/标题）· `test/test_tlm_unit_kernel.cc`（仅 A-16 断言与相邻注释）。
- **归档前 change 载体**：`openspec/changes/cpptlm-tlm-unit-spec-and-test-alignment/{proposal.md,design.md,tasks.md,.openspec.yaml}` + `specs/tlm-unit-port-consolidation/spec.md`（+ `specs/tlm-unit-poc-verification/spec.md` 若 delta 可表达 Purpose；A3 的落法见 In Scope）。
- **实现面**：无生产代码改动；无 API / 冻结面 / schema 变更。
- **回归面**：共享门禁真源 = `obj-tlm-unit-audit-closeout.md` §4 约束 6（见 AC-5；本 improvement 不复制基线计数/字节数，避免双处漂移）。
- **风险/回滚**：低（spec 文本收敛 + 单测试断言 + Purpose 行）；无生产语义改动；delta 归档后如需回退按既有先例另立修正 change。

## Acceptance

- [ ] **AC-1（A1 · delta + strict 收敛 + 语义保全）**：
  - `openspec validate cpptlm-tlm-unit-spec-and-test-alignment --strict` → `Change ... is valid`（delta 校验通过）；
  - **合并后验证（按 C4 先例模拟归档合并 / 归档后 main spec）**：`openspec validate tlm-unit-port-consolidation --type spec --strict --json` → `valid=true`、`issues=[]`（rc=0），requirement 正文 ≤500 字符（以 validator 判定为准）；**5 份 TlmUnit main spec 子集**逐个 `valid=true`（失败集合差集（本 5 份子集内）= ∅；⛔ 不拿全仓其他既有告警作基线）；
  - **ID/结构稳定**：requirement `tlm-unit-port-ownership-single-source` 仍存在（若拆条，新 ID 记录且原 ID 不消失）；scenario 标题 `POR-01`、`POR-02` 保留（未被改写/丢弃）；每条 requirement 至少 1 个 `#### Scenario:` 且 scenario 归属正确（无漏挂/错挂；人工+脚本核对）；
  - **SHALL 语义保全（可判定证据）**：design 内落「原规范句 → 新位置」逐条映射表，missing=0；至少覆盖：① 入向原包由接收方用统一 RAII 守卫释放；② 所有权在入队成功时转移、`recvReq` 抛异常 ⇒ 入参未被端口接管（调用方仍拥有）；③ 出向 `send()` 一经调用即消费原包（成功/校验失败/投递失败含未投递全部路径）；④ 调用方永不释放（含 catch 中、含端口未绑定副本由 send 内部释放）；⑤ 禁止第二套外部 Packet 平面端口实现（含 `include/poc/`）；⑥ 入向校验序以 `tlm-unit-packet-port` 为唯一枚举处（本 Requirement 不复述）；⑦ 既有「端口层只做三项/不含方向·身份」类表述作废（固定序含身份序、不含方向序）。
- [ ] **AC-2（A2 · `tlm-unit-port-consolidation` Purpose 正向+负向）**：
  - `sed -n '/^## Purpose/,/^## Requirements/p' openspec/specs/tlm-unit-port-consolidation/spec.md` 中：`Proposed` 计数 = 0；**正向**：仍含 `ADR-X.21` 与 `ADR-X.18` 且各自状态词为 `Accepted`；含 M4 已归档口径（`cpptlm-tlm-unit-m4-boundary-single-entry` / 2026-12-16）与 M5 已归档口径（`cpptlm-tlm-unit-payload-type-validation` / 2026-12-08）；M6 含 deferral 口径（2026-12-18 + 显式接受/deferral，⛔ 不得表述为「已实现」）；
  - 全文件级：`grep -c 'Proposed' openspec/specs/tlm-unit-port-consolidation/spec.md` = 0；
  - 后续归档 change 指针若写入 Purpose 属可选（⛔ 不参与 pass/fail）。
- [ ] **AC-3（A3 · `tlm-unit-poc-verification` Purpose 正向+负向）**：
  - `sed -n '/^## Purpose/,/^## Requirements/p' openspec/specs/tlm-unit-poc-verification/spec.md`：`Proposed` 计数 = 0；**正向**：仍含 `ADR-X.18` 且状态词为 `Accepted`；
  - 全文件级：`grep -c 'Proposed' openspec/specs/tlm-unit-poc-verification/spec.md` = 0；除 Purpose 该行外其它内容零改动（diff 证明）。
- [ ] **AC-4（A4 · V17-13 真断言 + 强制负例 + 标题/注释）**：
  - `test/test_tlm_unit_poc_verification.cc` 的 `V17-13` 解析 ADR-X.18 的 `## Status` 段（规则与 `scripts/docs/gen_adr_index.py` 同源：精确标题行 `## Status`、后首个非空行、VOCAB 最后命中词），断言 == `Accepted`；
  - **强制负例 fixture 两类**：① 把读入文本的 Status 首行末词改为 `Proposed` ⇒ 判定失败（测试内断言证明）；② `## Status Update` 历史段含 `Proposed`/`Accepted` 时判定不变（仍 `Accepted`）；缺失 `## Status` / 段后无状态词 ⇒ 判失败（不可静默空串）；
  - **标题/注释检查**：`TEST_CASE("V17-13` 行不含 `Proposed`（grep = 0）；注释注明「状态变化须同步本判据」与 `doc17:537` 历史文本指针；
  - 保持 `[poc_ledger]` 标签；实跑 `./build/bin/cpptlm_tests "[poc_ledger]" -r compact` 与 `./build/bin/cpptlm_tests "[tlm_unit]" -r compact` 全绿（计数以实跑为准，⛔ 不固化）。
- [ ] **AC-5（共享门禁）**：真源 = `obj-tlm-unit-audit-closeout.md` §4 约束 6；至少实跑该条列出的全部门禁：`[tlm_unit]`（含 `[poc_ledger]`）· `[pcie]` · `[cep]` · `[dgpu_soc_timing]` · `[simmodule],[chstream],[phase6]` 全绿；Debug+ASan（`~[vram_ctrl]`，无 `ERROR: AddressSanitizer`、`port_manager.hh` 帧 0、LSan ≤ 基线）；冻结面 4 头 + 23 ABI + `TxnBlock` 8 字段 + `tlm_unit_codec.hh` 身份语义零 diff；`--list-types --json` count==65；文档三闸（`docs_index_consistency_check.sh` / `docs_sync_check.sh --strict` / `markdown_link_check.sh`）全过。⛔ 用例数/字节数只写「以实跑为准 + 基线见 objective」，不在此硬编码。
- [ ] **AC-6（收口卫生 + diff 白名单）**：
  - 归档后复验 5 份 TlmUnit main spec strict valid（防 delta 合并引入新 >500 字符 requirement；已知 `test/CMakeLists.txt:438-440` 指出 `validate <change>` 不查 `MODIFIED` 长度）；
  - **A-16 断言同步（2026-12-23 user 裁决扩 scope）**：`test/test_tlm_unit_kernel.cc:877` 断言 `docs/architecture/02-transaction-architecture.md` 含当前文案 `P1 契约层已实施`（非旧文案 `Phase 1 契约层已实施`）且 `[tlm_unit]` 全绿；
  - **diff 白名单**：归档前 = `openspec/changes/cpptlm-tlm-unit-spec-and-test-alignment/**`（含 delta spec）+ `test/test_tlm_unit_poc_verification.cc` + `test/test_tlm_unit_kernel.cc`（仅 A-16 断言与相邻注释）；归档后 = 上述 4 个最终文件（2 spec + 2 test）+ 归档移动目录；**禁止** `docs/adr/**`、`docs/architecture/**`、`include/**`、`src/**`、其它 main spec；
  - 遗留清扫：无 TODO / 注释掉代码 / 临时日志 / skip 测试 / 未替换 mock。

