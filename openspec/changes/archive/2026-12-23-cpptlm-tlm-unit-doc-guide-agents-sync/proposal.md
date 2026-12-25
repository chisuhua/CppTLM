# cpptlm-tlm-unit-doc-guide-agents-sync

**ac_sharing**: full
**source_improvement**: cpptlm-tlm-unit-doc-guide-agents-sync
**siblings**: []

## Why

1. `docs/guide/TLM_UNIT_DEVELOPER_GUIDE.md:258` 对基类 `do_reset` 的描述与实现（`tlm_unit.hh:257-272` 已含 `forEachMirroredPort` 排空）相反；§3.1/3.2 缺 `cleanupRootSubtree` / `cleanupRootLocalTxns` ⇒ 模块作者照指南写会漏排空 / 找不到收口 helper。
2. `TLM_UNIT_EXAMPLES.md:7` 写「14 个用例」（实际 20 个 `TEST_CASE`）、`README.md:20` 的计数描述与实况不一致 ⇒ 读者对覆盖规模误判（且原数字写死后再过期，故本次附取数命令与日期）。
3. `include/core/AGENTS.md` 写「23 文件」（目录实况 41 个顶层 `.hh`）、`src/core/AGENTS.md` 写「3 文件/745 行」且 `module_factory.cc` 写 528 行（实际 ~3.1k 行、共 12 个 `.cc`）⇒ AGENTS 域说明严重过期。
4. `docs/ONBOARDING.md` 被根 `AGENTS.md` 列为「First read」却全篇无 `TlmUnit`（`grep -c` = 0）⇒ 新 agent 沿首读入口找不到 TlmUnit 主线（15+ 归档 change / 5 份 spec）。
5. `include/core/tlm_unit_packet_shell.hh:68-69` 注释指针指向已过时的单一校验入口（M4 后为 `tlm_unit_codec.hh`）。
6. `format.sh --check` 当前 3 个 TlmUnit 测试文件红（`test_tlm_unit_consistency.cc` / `test_tlm_unit_port_helper.cc` / `test_tlm_unit_poc_verification.cc`）⇒ TlmUnit 文件格式债未清零。

- 决策 / 契约真源：`docs/architecture/{15,16,17,19,20}-tlm-unit-*.md` · `openspec/specs/tlm-unit-{kernel,packet-plane,assembly-surface,poc-verification,port-consolidation}/spec.md`；文档真源原则 = 根 `AGENTS.md` §DOC HYGIENE / §真源原则。
- 审计来源：2026-12-22 TlmUnit 全量只读审计残余 B6~B10 + D2（`obj-tlm-unit-audit-closeout.md` §1 / §5 row 3）。
- 先例：C4 `cpptlm-tlm-unit-spec-doc-hygiene` I10（TlmUnit 相关格式债独立 format-only commit；判据只看 TlmUnit 范围，⛔ 不以整仓 `format.sh --check` 充当通过条件）。
- 写集归属：`docs/guide/**`、`docs/ONBOARDING.md`、`include/core/AGENTS.md`、`src/core/AGENTS.md`、`include/core/tlm_unit_packet_shell.hh`（仅注释）、`test/test_tlm_unit_*.cc` 均在 **builder** 写集（非 architect 的 `arch_paths`）。
- 与 CL-2 的关系：**无阻塞依赖**（CL-2 改端口错误名取 `owner_->getStableId()`，与 `unitName()` 同口径 ⇒ 指南 §6 `[TlmUnit:<unitName>]` 文案无需改）。CL-2 交接一件小同步：指南 §1.2 `:92` 直接构造参数 `unitName` 的语义 → 补一行说明「`owner != nullptr` 时错误名动态取 `owner` 装配路径，该参数是 `owner == nullptr` 的 fallback」（CL-2 口径同步，见 In Scope「B6 附」）。

## What Changes

**In Scope**:

- **B6（`docs/guide/TLM_UNIT_DEVELOPER_GUIDE.md` 过期说明）**：
  - `:258` 表格行「基类 `TlmUnit::do_reset` 只做 `clearLocalTxns()`」过期 —— 实际基类 `TlmUnit::do_reset` 先经 `PortManager::forEachMirroredPort` 排空镜像 Packet 端口入向队列（`tlm_unit.hh:257-272`），再 `clearLocalTxns()`；改为准确描述（保留「覆写须保全排空契约」的劝告句）；
  - §3.1 本地运行时表**新增两行**：`cleanupRootSubtree(root_handle)`（枚举 `get_children` 清理子树 + 根）与 `cleanupRootLocalTxns()`（本地表 active 条目对应全局子树清理 + 清本地表）；**必须写明 `cleanupRootLocalTxns()` 仅根所有者（角色 2）调用**（`tlm_unit.hh:209` 注释）；§3.2 `:168` 处加一句交叉引用（两者按 handle vs 全表）并提及参考模块用例（`examples/tlm_unit_modules/tlm_unit_typical_modules.hh:411,445`）。
- **B6 附（CL-2 口径同步一行）**：§1.2 `:92` 的 `TlmUnitPacketPortInitiator(name, eq, this, unitName, ...)` 描述补「`unitName` 参数仅在 `owner == nullptr` 时作 fallback；`owner` 非空时错误名动态取 `owner` 的装配路径（`owner_->getStableId()`）」。
- **B7（用例计数同步 · 防再次过期）**：
  - `docs/guide/TLM_UNIT_EXAMPLES.md:7` 的「14 个用例」过期 → 改为带口径与取数命令的快照：**20 个用例（9 端到端场景 + 5 模块级逐字段判别用例 + 6 个 `RESET-04*` 用例；取数 `grep -c '^TEST_CASE' test/test_tlm_unit_typical_modules.cc` @2026-12-23）**；
  - `docs/guide/TLM_UNIT_EXAMPLES.md:187` 文件索引行同步（9 端到端 + 5 判别 + 6 RESET 族，或标总数 20）；可在 §4 增一行 `RESET-04*` 族归属说明（★ 解除「无章节可挂」矛盾）；
  - `docs/guide/README.md:20` 的 `TLM_UNIT_EXAMPLES.md` 描述同步为同一口径（总数 + 拆分，不与之矛盾）；
  - 计数以实施时 `grep -c '^TEST_CASE'` 实跑为准（只数顶格 `TEST_CASE`；`TEST_CASE_METHOD` 若有另计并注明）；⛔ 不得留残余过期数字（`grep -rn '14 个用例' docs/guide/` 为空）。
- **B8（子目录 AGENTS 域说明过期）**：
  - `include/core/AGENTS.md:3`：`（23 文件）` → 事实口径 = 顶层 `*.hh` 41 个（**不含 `ext/`**），表为「关键文件（非穷举）」；写法带取数命令 + 日期（`ls include/core/*.hh | wc -l` @2026-12-23），⛔ 不写死无出处的绝对断言；同步「关键文件」表若漏新 `tlm_unit_*.hh` 则按需补行（仅补缺，不重排）；
  - `src/core/AGENTS.md`：头部「3 文件，745 行」→ 实况口径（当前 12 个 `.cc` / `wc -l src/core/*.cc` = 4663 行 @2026-12-23，带取数命令）；文件表**不逐个穷举精确行数**（遵循子目录 AGENTS 模板「分组列关键文件，⛔ 不逐个罗列全部文件」与 ≤10 KiB 体量守门）⇒ 改为关键 `.cc` 分组 + 缺失文件的归组/一行作用说明 + 指向 `ls src/core/*.cc`；`module_factory.cc` 行数改为量级（如 `~3.1k`）或带日期快照；
  - 流程段 `Step 1~8` 与 `:42` `~528 行` 的过期：最小修 —— 改为「步骤编号/规模以 `src/core/module_factory.cc` 文件头为准（含 Step 0.x/4.5/4.6/7c/7d）」（一行）；
  - 须过 `python3 scripts/test/agents_md_lint.py --all --strict`（体量 ≤10 KiB / 单行 ≤1000 字符等）。
- **B9（`docs/ONBOARDING.md` 全篇无 TlmUnit · 手工增补 + 快照声明）**：
  - **落位写死**：`docs/ONBOARDING.md` §2 新增 `### 2.9 TlmUnit 事务单元（2026-12 起主线）`，并把 §2 开头「按职能归并为 8 大领域」同步为「9 大领域」；
  - 段落内容 = TlmUnit 入口清单（**逐文件真实路径，⛔ 不用 `{}`/通配写法** —— 会被 docs_sync_check 绕过）：`docs/guide/TLM_UNIT_DEVELOPER_GUIDE.md` · `docs/guide/TLM_UNIT_EXAMPLES.md` · `docs/architecture/15-tlm-unit-architecture.md` · `16-tlm-unit-subtopology-system-design.md` · `17-tlm-unit-poc-verification.md` · `19-tlm-unit-leaf-shell-pilot-design.md` · `20-tlm-unit-design-container-infrastructure.md` · `docs/adr/ADR-X.20-tlm-unit-transaction-kernel.md` · `ADR-X.21-tlm-unit-packet-plane-contract.md` · `ADR-X.25-tlm-unit-general-infrastructure.md` · `include/core/tlm_unit*.hh`（列关键文件实名）· `openspec/specs/tlm-unit-{kernel,packet-plane,assembly-surface,poc-verification,port-consolidation}/spec.md`（逐个实名）；
  - **快照声明**：文件头部元数据区加一行「⚠️ 快照说明（2026-12-23 手工增补）：本文件为 2026-06-04 知识图谱快照，权威口径以根 `AGENTS.md` 为准；TlmUnit 入口见 §2.9」；段内注明手工增补（刷新 `/understand-onboard` 时需保留）；
  - ⛔ **显式禁止本 change 重跑 `/understand-onboard` / 全量重生成 ONBOARDING**（会不可控替换整篇快照；如未来需刷新 → 另案 backlog）。
- **B10（`include/core/tlm_unit_packet_shell.hh:68-69` 注释指针过期）**：注释称 `payload_type` 校验「见 `tlm_unit_packet_port.hh`」—— M4 后单一校验入口在 `include/core/tlm_unit_codec.hh`（`require_registered_payload_type`，`tlm_unit_codec.hh:55-61`）；仅改注释指针（代码零变更，`#include` 保留不动）。
- **D2（TlmUnit format 债 · 3 个文件）**：对 `test/test_tlm_unit_consistency.cc`、`test/test_tlm_unit_port_helper.cc`、`test/test_tlm_unit_poc_verification.cc`（后者为 CL-1 引入）执行 **format-only 独立 commit**：
  - ⛔ **禁跑无参 `./scripts/build/format.sh`**（会格式化整仓红文件、炸 diff 白名单）；改用 `clang-format -style=file -i` 逐文件执行；
  - commit 的 `git show --name-only --format=` 恰为 3 文件 + 先例 I10 的 token 比对（去注释/字符串/空白后等价）证明仅格式变化；
  - 判据：`./scripts/build/format.sh --check 2>&1 | grep '✗' | grep tlm_unit` 输出为空（⛔ 不按 pipeline rc 判定；`format.sh` 因整仓既有红会 exit 1）；
  - **预置规则**：实施时若 `grep '✗' | grep tlm_unit` 多于 3 文件（例如 CL-2 新测试文件未 format 引入）⇒ 扩入同一 format-only commit，或停并回 planner；CL-2 新测试文件的 format 由 CL-2 自担（见其 Out of Scope）；
  - pre-commit 因整仓既有红拦截时，记录绕过方式（如 `SKIP=clang-format`）并在 verify 报告注明仍自跑了本范围判据与 docs-sync 闸。

**Out of Scope**:

- ⛔ 不改 `docs/adr/**`、`docs/architecture/**`、`docs/designs/**`（architect 写集）；不改 `openspec/specs/**`（CL-1 已归档）；
- ⛔ 不改生产代码逻辑（`include/core/tlm_unit_packet_shell.hh` 仅注释；`include/core/tlm_unit.hh`、`include/core/tlm_unit_packet_port.hh` 等零改）；不改 `include/poc/**`；
- ⛔ 不修整仓其它非 TlmUnit 文件 format 债（另案 backlog）；⛔ 不跑无参 `format.sh`；⛔ 不刷新 ONBOARDING 其余章节 / 不重跑 `/understand-onboard`；
- ⛔ 不顺手改 `TLM_UNIT_DEVELOPER_GUIDE.md` §8/§9、`DEVELOPER_GUIDE.md`、旧 `docs/` 归档文件；不改 `TLM_UNIT_DEVELOPER_GUIDE.md:6`（「9 个端到端场景」当前准确 ✅）；
- ⛔ **不新增/修改 `scripts/test/*` 闸脚本**（不得用新增闸充当验收）；
- ⛔ 不拆成 CL-3a/CL-3b（10 文件、<100 行变更，拆分会多一整套 change 生命周期）；
- ⛔ 不新增公共 API / 不改冻结面 4 头 / 23 ABI / `TxnBlock` 8 字段 / `tlm_unit_codec.hh` 身份语义 / `--list-types` 65；
- ⛔ 不碰 CL-2 文件面（`include/core/tlm_unit_packet_port.hh` 与嵌套端口测试）。

## Capabilities

- `docs/guide/TLM_UNIT_DEVELOPER_GUIDE.md`：`do_reset` 描述与实现一致；§3.1 含 `cleanupRootSubtree` / `cleanupRootLocalTxns`（含角色 2 前置）；§1.2 注明 `unitName` 参数为 owner==nullptr fallback。
- `docs/guide/TLM_UNIT_EXAMPLES.md` / `docs/guide/README.md`：用例计数带取数命令与日期，与 `test/test_tlm_unit_typical_modules.cc` 实际一致。
- `include/core/AGENTS.md` / `src/core/AGENTS.md`：域说明计数带命令口径、关键文件表不穷举；流程段行号指针不过期；`agents_md_lint.py --all --strict` 通过。
- `docs/ONBOARDING.md`：§2.9 TlmUnit 入口段（真实路径）+ 头部快照声明 + §2 领域数同步。
- `include/core/tlm_unit_packet_shell.hh`：注释指针改为 `tlm_unit_codec.hh`（代码零变）。
- 3 个 TlmUnit 测试文件 `format.sh --check` 归零（独立 format-only commit，token 比对证明）。

## Impact

- **文档/注释面（预计 7 文件）**：`docs/guide/TLM_UNIT_DEVELOPER_GUIDE.md` · `docs/guide/TLM_UNIT_EXAMPLES.md` · `docs/guide/README.md` · `include/core/AGENTS.md` · `src/core/AGENTS.md` · `docs/ONBOARDING.md` · `include/core/tlm_unit_packet_shell.hh`（仅注释）。
- **格式面（3 文件，独立 format-only commit）**：`test/test_tlm_unit_consistency.cc` · `test/test_tlm_unit_port_helper.cc` · `test/test_tlm_unit_poc_verification.cc`。
- **归档前 change 载体**：`openspec/changes/cpptlm-tlm-unit-doc-guide-agents-sync/{proposal.md,design.md,tasks.md,.openspec.yaml}`（由 builder P0/P1 生成；planner 不手写 proposal）。
- **实现面**：无生产代码逻辑改动；无 API / 冻结面 / schema 变更。
- **回归面**：共享门禁真源 = `obj-tlm-unit-audit-closeout.md` §4 约束 6（见 AC-5）。
- **风险 / 回滚**：低（文档 + 注释 + 格式）；格式 commit 可独立回退；`ONBOARDING.md` 为自动生成文档，手工补段已在头部/段内留声明。

## Acceptance

- [ ] **AC-1（B6 + B6附）**：`docs/guide/TLM_UNIT_DEVELOPER_GUIDE.md`：
  - `:258` 行不再含「只做 `clearLocalTxns()`」，且含 `forEachMirroredPort` 排空描述（grep 核对）；
  - §3.1 表格含 `cleanupRootSubtree(root_handle)` 与 `cleanupRootLocalTxns()` 两行，后者含「仅根所有者（角色 2）」前置条件；§3.2 含两者关系（按 handle vs 全表）的交叉引用；
  - §1.2 含「`unitName` 参数仅 `owner == nullptr` fallback；`owner` 非空时错误名取 owner 装配路径」语义（grep 核对）。
- [ ] **AC-2（B7 · 计数一致 + 无过期数字）**：
  - `grep -rn '14 个用例' docs/guide/` 为空；
  - `TLM_UNIT_EXAMPLES.md` / `README.md` 的计数与实跑一致：总数 == `grep -c '^TEST_CASE' test/test_tlm_unit_typical_modules.cc`；拆分口径（端到端 9 / 模块级判别 5 / RESET-04 族 6）逐类计数经 `grep` 核对一致且相加 == 总数；计数行附取数命令/日期；
  - §4 或 §7 有 `RESET-04*` 族归属说明（无「无处安放」矛盾）。
- [ ] **AC-3（B8 · 域说明事实化 + lint）**：
  - `include/core/AGENTS.md` 域说明的计数与 `ls include/core/*.hh | wc -l` 一致（口径写明「顶层 `.hh`，不含 `ext/`」）并附取数命令/日期；关键文件表标注非穷举；
  - `src/core/AGENTS.md` 头部计数与 `ls src/core/*.cc | wc -l` 一致、总行数与 `wc -l src/core/*.cc` 一致（附命令/日期）；文件表**未穷举全部逐文件精确行数**（分组/量级 + 指路命令）；Step 编号 / 规模描述不再引用过期 `Step 1~8` / `~528 行` 硬断言（改为以 `module_factory.cc` 文件头为准 / 量级）；
  - `python3 scripts/test/agents_md_lint.py --all --strict` 通过（且 `wc -c src/core/AGENTS.md` ≤ 10 KiB）。
- [ ] **AC-4（B9 + B10）**：
  - `docs/ONBOARDING.md` 含 `### 2.9 TlmUnit` 小节、§2 领域数同步为 9；新增段含 5 类入口的**真实文件路径**（指南 2 份 / architecture 5 份 / ADR 3 份 / include/core 关键 tlm_unit 头 / specs 5 份；⛔ 无 `{}`/通配写法）；头部含快照声明行（含日期与「权威口径以根 `AGENTS.md` 为准」）；`grep -c TlmUnit docs/ONBOARDING.md` ≥ 1 且集中在 §2.9 + 头部声明；
  - `include/core/tlm_unit_packet_shell.hh:68-69` 附近注释指针改为 `tlm_unit_codec.hh`（grep 核对）；该文件 diff hunk **仅注释行**（token 比对证明代码零变；`#include` 保留不动）。
- [ ] **AC-5（D2 + 共享门禁）**：
  - 独立 format-only commit：`git show --name-only --format= <commit>` 恰为 3 个 TlmUnit 测试文件；token 比对（去注释/字符串/空白）等价证明仅格式变化；format 后重新编译并复跑 `[tlm_unit]` / `[poc_ledger]` 全绿；
  - `./scripts/build/format.sh --check 2>&1 | grep '✗' | grep tlm_unit` 输出为空（⛔ 不按 pipeline rc 判定；⛔ 不以整仓全绿为判据）；
  - 共享门禁真源 = `obj-tlm-unit-audit-closeout.md` §4 约束 6；实跑命令与输出摘要记入 verify 报告（改前基线可引 CL-1 verify 2026-12-23；文档三闸以 `markdown_link_check.sh --strict` 为准，任一门禁红须先区分既有红 vs 本次引入）。
- [ ] **AC-6（diff 白名单 + 收口卫生）**：
  - **diff 白名单**：归档前 = `openspec/changes/cpptlm-tlm-unit-doc-guide-agents-sync/**` + 上列 7 文档/注释文件 + 3 个 format 文件；**禁止** `docs/adr/**`、`docs/architecture/**`、`docs/designs/**`、`openspec/specs/**`、`include/core/tlm_unit*.hh` 代码行（除 packet_shell 注释）、`src/core/*.cc`、`scripts/test/*`；
  - 遗留清扫：无 TODO / 注释掉代码 / 临时日志 / skip 测试 / 未替换 mock。

