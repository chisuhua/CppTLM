---
name: cpptlm-tlm-unit-contract-alignment
priority: P1
phase: phase-1
category: core-impl
type: doc-fix
主题: 通用基础架构 (事务/错误/复位/拓扑/metrics) v1.2 治理完成
依赖:
  - ADR-X.20
  - ADR-X.21
  - ADR-X.22
  - ADR-X.15
  - ADR-X.18
来源: "2026-12-09 决策↔代码对齐审计（ADR-X.20 判据逐条定位 + 4 份 tlm-unit main spec 的 24 条 Requirement 三方核对 + POC 判据集合对账）暴露的契约/判据失真"
生成时间: 2026-12-09
状态: "✅ 已归档（2026-12-09 · rdd-builder P2 实施（commit 19bb6409）+ rdd-verifier 9/9 AC PASS + P3 归档（openspec/changes/archive/2026-12-09-cpptlm-tlm-unit-contract-alignment/）· 验收 .rddf/reviews/cpptlm-tlm-unit-contract-alignment-verify.md · AC 措辞已与归档 proposal 逐字同步）"
roadmap_ref:
  project_id: 通用基础架构 (事务/错误/复位/拓扑/metrics) v1.2 治理完成
  phase: phase-1
---

# cpptlm-tlm-unit-contract-alignment

**主题**: 通用基础架构 (事务/错误/复位/拓扑/metrics) v1.2 治理完成

## 架构依据

- `ADR-X.20` D2（事务身份唯一真源 = `TxnBlock`）· D4（载荷元数据并入 `TxnBlock`）· `ADR-X.20:291`（**不复活** `TLMModule` 的 `FragmentBuffer`）· `ADR-X.24` 位（**窄字段豁免 = V-24**，非 V-14）
- `ADR-X.21` D2（边界固定校验序）· `ADR-X.22` D2/D4（装配面）· `ADR-X.15` 决策 2b（建 pair 前两侧 `isBound()`）· `ADR-X.18` D1~D3b
- 真源 `docs/architecture/15-tlm-unit-architecture.md` §7（Phase 表：P0/P1/P1.5 ✅ · P2~P6 ⏸ 规划中）· §8（风险：R2 排序键 / R3 顺序无关）
- 真源 `docs/architecture/16-tlm-unit-subtopology-system-design.md` §Verification（V16-4~V16-8）· `docs/architecture/17-tlm-unit-poc-verification.md` §6（P 判据集）

**本 change 不含新决策** —— 决策真源在上述 ADR / 真源；本 change 只做「把决策与代码的真实度对齐」。⚠️ **凡涉及「规范 vs 实现谁为准」的取舍（本文仅一处：PPR-18）一律交 architect 裁决，本 change 不代裁。**

## 范围

三块：

1. **契约文本失真（main spec 层，builder 可做）** —— 三处**一起**收口，⛔ 不只改一处：
   - **POR-01**（`tlm-unit-port-consolidation`）括号写「`recvReq` 只做三项（`nullptr` / 缺 payload / `isRequest && handle==0`）—— **不含方向/身份**」；而 `include/core/tlm_unit_packet_port.hh` 实际是**固定五序**（空包 → 事务类型 → payload → `TxnBlock` 身份 → `payload_type`）⇒ ①枚举**过时**（M5 引入）、②「不含身份」**自相矛盾**（第 4 序就是身份）、③与 `tlm-unit-packet-plane` 的 **4 步**措辞**不一致**（`nullptr` 是否计为「序 1」未定）
   - **所有权表述冲突**：`tlm-unit-packet-plane` 的 `tlm-unit-packet-ownership` 无条件写「入向原包由接收方拥有并在处理完成后释放」，与 port-consolidation 的「所有权在**入队成功时**转移」冲突；且 **`recvResp` 未入队即抛的所有权归属在任何 scenario 里都无覆盖**
   - **引用错引**：`include/core/tlm_unit_packet_port.hh:87` 指向不存在的 spec `tlm-unit-packet-ownership`（实为 packet-plane 的一条 **Requirement**）；`:38` 引 `PPR-03` 但 PPR-03 是「纯数字标签即硬错误」⇒ 引用指错条目
2. **POC 判据集与测试标签集不对齐（可机检化）** —— 真源 doc17 §6 的**判据集**（P 编号集合）与测试侧**标签集**（从 `TEST_CASE` / `SECTION` 名抽取的 P 编号）**不是同一个集合**：`P-5.2` 有行为载体（`test_tlm_unit_poc_topology.cc:73-77` 断言 `onTickCalls() == 8`）却**无标签**；`P-6.2` 只出现在 `test_tlm_unit_poc_topology.cc:7` 的**注释**里（测试侧实际是 `P-6.2a`/`P-6.2b`）；spec 里的「`P-0.1`~`P-6.3`」是**区间记法**（缺 `P-5.2`、多 a/b）⇒ 不是集合定义 ⇒ **不可执行**。⚠️ 既有 ledger（`test_tlm_unit_poc_verification.cc:175-212`）的 N = **`poc_sNN` 用例数**，与「判据条数」是**不同分母**，⛔ 不得混用
3. **PPR-18 装配层双环**（`tlm-unit-packet-plane`）：规范要求「两方向子图各含一环 ⇒ **分别报出**」，而 `src/core/module_factory.cc` 的环检测在**第一个环命中即 `fail_hard` + `return false`** ⇒ 第二个环不会被报出；现有用例只对**纯函数** `detect_cycle` 测两套边表 ⇒ **装配层无「两个不相交环」用例** ⇒ 规范字面未被满足、也未被测试钉住。⚠️ **修实现还是收窄规范 = 架构决策 ⇒ 归 architect**（本 change 只取证 + 交付裁决请求）
4. **ADR / 真源的判据回填与失真修订（architect 侧）** —— 涉及 **ADR-X.20 / ADR-X.15 / ADR-X.18 + 真源 15（§7 Phase 表行 + §8 R2/R3 行）/ 真源 16 / 真源 17**；本 change **只交付对照表与回填清单**，不代改 ADR / 真源正文

## Why

**决策与代码之间存在系统性的真实度失真，且已累积到「无法从 ADR 判断某条是否已做」的程度**：

| 载体 | 现象 | 定性 |
|---|---|---|
| `ADR-X.20`（kernel） | Verification 章的判据**零回填**（正文自称判据集 = `V-1~V-26`，实为更多行 ⇒ **ADR 自身失真**） | 逐条定位后：多数已由代码满足，少数属 **P2/P3/P4** 未实施，个别需裁定 ⇒ **不能整体回填**，须逐条分 Phase 标注 |
| `ADR-X.15`（exposed port） | 判据零回填 | V-3「无静默覆盖」已由 **B-9** 落地（Step 6 两端 `isBound()` 硬校验） |
| `ADR-X.18`（转发方向） | 判据零回填 | 正是 objective §5.1 的**转 Accepted 门槛** ⇒ 最接近闭环 |
| 真源 16 | 4 条未勾 | V16-8 的「待主仓复跑」阻塞**已解除**（本轮实测 `[pcie]` / `[cep]` / `[dgpu_soc_timing]` 全绿，且 Step 6 对非 TlmUnit 端点仍 WARN+continue）⇒ **V16-8 现在可勾** |
| 真源 17 | 多条未勾 | PoC 判据集的宿主文档，与 §6 的 P 编号集合必须同源 |
| 真源 15 §7 | P1.5 行写「change 待归档」 | 实况 `cpptlm-tlm-unit-poc` 已归档 ⇒ 失真 |

> ⚠️ **具体计数一律以审计文档为准**（`.rddf/reviews/tlm-unit-decision-alignment-audit.md`）—— 本文只留规则与定性，避免审计落地后本文陈旧。
> ⚠️ **`ADR-X.20` 的 V-6 / V-7（P4 时间层）当前被代码直接违反**（`EventQueue` 无 `stable_id`/`intra_id` 排序键、`run()` 不释放 Event ⇒ 真源 15 §8 的 R2/R3 当前不成立）—— **仅证据登记，不在本 change 修复**（P4 需独立 change + 架构决策；此处显式标记以防 scope 扩张）。

**为什么现在做**：M5 / B-9 刚落库，正是回填判据与修正契约文本的窗口；再往后叠加 json-assembly，ADR 与 main spec 的偏差会更大、届时无法区分「未做」与「做但没回填」。

## What Changes

1. **main spec delta（MODIFIED）**
   - `tlm-unit-port-consolidation`：**POR-01** 括号 ⇒ ①删本地枚举，改引「`tlm-unit-packet-port` 的固定校验序」；②删「不含方向/身份」中与第 4 序冲突的「身份」（**保留「不含方向」**）；③与 packet-plane 的步数措辞**统一约定**（明确 `nullptr` 是否计为「序 1」）
   - `tlm-unit-packet-plane`：**`tlm-unit-packet-ownership`** ⇒ 「入向原包由接收方拥有」加限定「**入队成功后**」；并为 **`recvResp` 未入队即抛**补所有权句（未入队 ⇒ 调用方仍持有）
   - `tlm-unit-poc-verification`：「恰好 N 条」⇒ 改为**集合定义**（「判据集 = doc17 §6 的 P 编号集合」）+ **删除「`P-0.1`~`P-6.3`」区间记法**（⛔ 区间不是集合定义：缺 `P-5.2`、多 a/b）
2. **测试侧标签对齐**
   - 补 `P-5.2` 标签（其行为载体已存在：`test_tlm_unit_poc_topology.cc:73-77`）
   - `P-6.2` 与 `P-6.2a`/`P-6.2b` 的口径统一（更新 doc17 §6 收录 a/b **或** 测试侧标签回改，**二选一并写明**）
   - 新增**可执行断言**：**从 doc17 §6 抽取的 P 编号集合 == 从测试侧 `TEST_CASE`/`SECTION` 名抽取的 P 编号集合**（逐条相等；⛔ **注释不计入**；⛔ **不写死数字**）⇒ 今后任何漏标签 / 多标签 / 编号漂移都会红
3. **PPR-18 取证 + 裁决请求**（⛔ 不擅自改实现语义）
4. **交付审计产物** `.rddf/reviews/tlm-unit-decision-alignment-audit.md`：
   - 判据↔代码**对照表**（每条 V 编号 → 判据要点 → 实现 `文件:行` + 符号名 → 测试载体 `[tag]` → **复核命令** → 判定）
   - **回填清单**（①可勾 ②须标「未实施 + Phase」③须裁定 —— 每类附依据）
   - 3 处「代码存在但规范未覆盖」的**重分类**登记（见 AC-6）
5. **零回归**（含**基线记录**）

## Acceptance

- [ ] **AC-1（三处契约文本一起收口 + 引用错引登记）**：①`tlm-unit-packet-plane` 的 `tlm-unit-packet-port` **纳入本 change 的 delta** ⇒ 边界校验固定序由 4 序改为 **5 序**（**空包 → 事务类型 → payload 存在性 → `TxnBlock` 身份（handle != 0）→ `payload_type` 已注册**；`nullptr` 为**第 1 序**、第 4 序为**身份**；⛔ **端口层序不含方向序** —— 方向判定在 codec 层 `require_direction`）⇒ 该 Requirement 成为**唯一枚举处**；②`tlm-unit-port-consolidation` 的 POR-01 **删除本地枚举**、只留引用（⛔ 「端口层只做三项 / 不含方向·身份」表述**作废**）；③`tlm-unit-packet-plane` 的 `tlm-unit-packet-ownership` 加「**入队成功后**」限定 + 写明「`recvReq` 与 `recvResp` **同规则**」（未入队 ⇒ 调用方仍持有）；④`include/core/tlm_unit_packet_port.hh:87`（指向不存在的 spec）与 `:38`（`PPR-03` 错引）两条**引用错引**在审计表中登记 + **写明 follow-up 归属与时限**（⛔ 本 change 不改 `include/**` ⇒ 由 architect 侧修）；⑤`openspec validate --strict` 通过；**所有权结论未被削弱**（未入队 ⇒ 调用方仍持有）。
- [ ] **AC-2（判据覆盖 + 标签不越界，两条非恒真判据）**：①**补齐测试侧标签**：补 `P-5.2`（行为载体已存在：`test/test_tlm_unit_poc_topology.cc:73-77` 断言 `onTickCalls()==8`）、补 `P-5.9`（行为载体 = `self_proved()`，现仅出现在 `test_tlm_unit_poc_topology.cc:107` 的**注释**里）、并在 `P-6.2a`/`P-6.2b` 的用例名中**保留父编号 `P-6.2`** ⇒ doc17 §6 的每个 P 编号都在测试侧名中出现；②**新增可执行断言**（**两条**，锚 = 真源 doc17 §6 ⇒ **不属本 change 的写集** ⇒ 非恒真）：**doc17 §6 的每个 P 编号在测试侧标签集中出现 ≥1 次**（漏标签 ⇒ 红）**且** **测试侧标签集不超出「doc17 §6 ∪ 已登记拆分项（`P-6.2a`/`P-6.2b`）」**（编号漂移 ⇒ 红）；③**抽取规则写死**：`TEST_CASE(` / `SECTION(` 的**首个字符串字面量**内抽 `P-[0-9]+\.[0-9]+[a-z]?`；范围 = `test/test_tlm_unit_poc_topology.cc` + `test/test_tlm_unit_poc_verification.cc`；⛔ **注释不计入**；⛔ **不新增 `TEST_CASE`**（避免 `[poc_ledger]` 用例数漂移 —— 审计表 §10 记 6 cases；⛔ **不是**因为 `tags == manifest` 对账 —— 它只读 `test_tlm_unit_poc_topology.cc`）；④spec 的「恰好 N 条」改为**集合定义**并**删除「`P-0.1`~`P-6.3`」区间记法**；⑤⛔ **不写死任何计数**（数字只活在审计文档里）；⑥⛔ 断言真源**不取归档 `tasks.md`**（归档物会被清理/改名 ⇒ 断言因与契约无关的原因 fail）。
- [ ] **AC-3（PPR-18 取证 + 五要素裁决请求 + follow-up 归属）**：①**取证用例**（落 `test/test_tlm_unit_directional_cycle.cc`，复用既有 `BidiProbe` + `run_factory` + `capture_stderr`）：4 个双端口实例形成 **req 2-环 + resp 2-环**（两个**互不相交**环：`A.req_out→B.req_in` + `B.req_out→A.req_in` + `C.resp_out→D.resp_in` + `D.resp_out→C.resp_in`；两端均为 `TlmUnitPacketPort*` ⇒ 跨平面守卫不触发），断言 ①`instantiateAll` 返回 false ②**resp 环的实例名（`C`/`D`）不出现在 stderr**（实现先查 req 桶、命中即 `fail_hard` + `return false` ⇒ resp 桶永不被检；⛔ **不用「出现次数」计数** —— 环路径形如 `A -> B -> A`，同一实例名在路径内出现 2 次）；②**裁决请求五要素**：实测事实（命令 + 输出）/ 两选项**成本**（改实现 vs 收窄规范各影响哪些测试与判据）/ 受影响条款清单（⛔ 注意 `tlm-unit-assembly-cycle-detection` 只要求「输出环路径」，**仅** PPR-18 scenario 要求「分别报出」）/ 建议 / 归属与时限；③**follow-up 归属写明**：若 architect 选「收窄规范」，收窄 delta 由**谁**在**何时**写（⛔ 不得悬空）；④⛔ 本 change **不擅自选边、不改实现语义**。
- [ ] **AC-4（对照表落盘：判定口径 + 复核命令列 + 未实施占位规则 + 双向差集机检）**：`.rddf/reviews/tlm-unit-decision-alignment-audit.md` 存在，覆盖 **ADR-X.20 / ADR-X.15 / ADR-X.18 + 真源 15（§7 Phase 表行 + §8 R2/R3 行）/ 真源 16 / 真源 17**；每行含 **6 列**：判据要点 · 实现 `文件:行` + 符号名 · 测试载体 `[tag]` · **可复跑复核命令**（行号漂移以命令输出为准）· 判定 · 备注。**判定口径**：「已实现」= ①代码点 ②≥1 条 `[tag]` 测试载体 ③该 tag 在当前构建**绿**（三缺一 ⇒ 不得判「已实现」）。**未实施行**的「测试载体」列必须写 `—（未实施，属 P<Phase>）`，⛔ 不得留空（否则结构机检会逼出编造）。**「无遗漏」的机检式定义**：审计表 ADR-X.20 段的 V id 集合与 `grep '^- \[ \] \*\*V-' docs/adr/ADR-X.20-*.md` 的抽取集合**双向差集为空**，且**该命令与其输出内嵌在审计文档中**。
- [ ] **AC-5（回填清单 + 一处新失真列入裁决）**：回填清单三分类 —— ①**可勾**（附证据）②**须标「未实施 + Phase」**（附所属 Phase 与依据）③**须裁定**（附裁定问题与建议选项）；覆盖 ADR-X.20 全部判据行（以 AC-4 的双向差集为空为前提）；并把「**ADR 正文自称判据集 = `V-1~V-26`，实为更多行**」列入**须裁定**（⛔ 不代改 ADR 正文）。
- [ ] **AC-6（3 处残留按「已裁决 / 冲突 / 登记」重分类）**：①`TLMModule::fragment_buffers_` / `FragmentBuffer` ⇒ 分类为「**已裁决不覆盖**」（`ADR-X.20:291` 明写不复活 + `ADR-X.19` 待删），⛔ **不得**登记为「缺口」（否则会诱导复活被裁定退役的能力）；②`Compute*` 族 Bundle 的 `parent_id`/`fragment_id`/`fragment_total` 与 `cache_bundles_rtl.hh` 身份族 ⇒ 分类为「**与 V-14（唯一真源）/ V-15（映射表）/ V-16（禁词 · **只覆盖 `Cache*` 族**，其余族见真源 §4.5 backlog）冲突，须裁定**」，附精确条款号（⛔ 窄字段豁免是 **V-24**，**不是** V-14 —— 引错条款会让裁决走错分支）；③三处均在审计表登记 + 给出建议口径（⛔ 本 change **不改这三处代码**）。
- [ ] **AC-7（零回归 + 基线记录）**：**先记基线**（日期 + `./test.sh --mode off` 的 case/assertion 数 + `openspec validate --strict` = valid）⇒ 改动后逐项对照；含 `[cep]` / `[pcie]` / `[dgpu_soc_timing]` / `[tlm_unit]` / `[poc]` / **`[poc_ledger]`**（两条新判据写在既有 `[poc_ledger]` 用例内 ⇒ **`[poc]` 跑不到**）全绿；⛔ 本 change **不改任何 ADR 正文**（`docs/adr/**` 零 diff）—— 判据勾选与真源失真修订归 architect。
- [ ] **AC-8（文件白名单 + 可执行越界判据）**：**只**允许改 —— `openspec/specs/tlm-unit-{port-consolidation,poc-verification,packet-plane}/spec.md`（经 delta）· `test/test_tlm_unit_poc_{topology,verification}.cc` · `test/test_tlm_unit_directional_cycle.cc` · `.rddf/reviews/tlm-unit-decision-alignment-audit.md` · `.rddf/roadmap/objectives/obj-tlm-unit-assembly.md` · `.rddf/plans/cpptlm-tlm-unit-contract-alignment.md` · `openspec/changes/<name>/**`；**其余一律禁**（⛔ 尤其 `src/**` 与 `include/**` —— 本 change 不改实现；`include/core/tlm_unit_packet_port.hh` 的两条引用错引只**登记**，由 architect 侧修）。**越界判据（可机检）**：`git status --porcelain`（**全量，含 untracked**）与白名单前缀做**差集为空**（⛔ 不得只用 `git diff --name-only` —— 它漏掉 untracked 新文件；⛔ 不得只用 `src/`+`include/` 与 `docs/` 两条窄检查 —— 白名单外的 `openspec/specs/**` 其他 capability、`test/**` 其他文件、`configs/**`、`scripts/**`、`docs/**` 其余路径都会被漏掉）。
- [ ] **AC-9（治理声明）**：①本 change **含可执行断言**（AC-2 新增集合相等断言 + AC-3 新增取证用例）⇒ **消耗** `openspec/changes/` 的 Proposed ≤3 KPI slot（⛔ 不按 doc-only cleanup 免计）；②**不写死任何未实跑核实的计数**（计数只在审计文档里）；③审计文档的**行号以复核命令输出为准**（行号会漂移）。

## Capabilities

**新获得**：

- 决策↔代码的**真实度可核查**：每条判据都有「实现 `文件:行` + 符号名 + 测试载体 + **可复跑复核命令** + 判定（**三要素口径**）」，architect 回填时不必重新取证
- POC 判据集的**完整性变成可机检断言**（集合逐条相等 ⇒ 今后漏标签/多标签/编号漂移都红）
- main spec 的**不可执行区间记法**换成集合定义；所有权表述与固定校验序在**三处文本**上收口
- 3 处「代码存在但规范未覆盖」的残留**按正确分类登记**（已裁决不覆盖 / 冲突须裁定），⛔ 不再诱导复活退役能力

**明确不获得**（⛔ 不在本 change）：

- 不改任何 ADR 判据内容 / Status / `docs/architecture/**` 真源（**architect**）
- 不实现 **P2**（聚合/生命周期）/ **P3**（分片）/ **P4**（时间层：**V-6/V-7 —— EventQueue 无 `stable_id`/`intra_id` 排序键、`run()` 不释放 Event ⇒ 真源 15 §8 的 R2/R3 当前不成立**）—— 各自需独立 change + 架构决策；**本 change 仅证据登记**
- 不做 **ADR-X.19**（Legacy 清退）与 **ADR-X.22**（归 `cpptlm-tlm-unit-json-assembly`）
- 不改 `src/**` 实现语义（AC-8）；不改 `include/**`（AC-8）
- 不动 **Step 7b ChStream 二次绑定**（objective §5 row 7；由 json-assembly 的 D3b 顺带闭合）
- 不代裁 **PPR-18**（AC-3）

## Impact

**受影响面**：

- `openspec/specs/tlm-unit-port-consolidation/spec.md`（POR-01 枚举 + 身份措辞 · delta MODIFIED）
- `openspec/specs/tlm-unit-packet-plane/spec.md`（`tlm-unit-packet-ownership` 所有权限定 + `recvResp` 所有权句 · delta MODIFIED；⛔ PPR-18 只取证不改）
- `openspec/specs/tlm-unit-poc-verification/spec.md`（集合定义 + 删区间记法 · delta MODIFIED）
- `test/test_tlm_unit_poc_topology.cc`（补 `P-5.2` 标签 + 可能的标签回改）
- `test/test_tlm_unit_poc_verification.cc`（新增集合相等断言）
- `test/test_tlm_unit_directional_cycle.cc`（新增装配层双环取证用例）
- `.rddf/reviews/tlm-unit-decision-alignment-audit.md`（**新** —— 对照表 + 回填清单 + 3 处重分类登记）
- `.rddf/roadmap/objectives/obj-tlm-unit-assembly.md`（§5 表行 3b 状态 + §11 台账追加）
- `openspec/changes/<name>/{proposal,design,tasks}.md`（**新** —— 本 change 的工件）

**冻结面**：⛔ `docs/adr/**`（architect 侧）· ⛔ `docs/architecture/**`（architect 侧）· ⛔ `src/**` · ⛔ `include/core/tlm_unit*.hh` / `include/core/txn_block.hh` / `include/core/packet.hh` / `include/core/payload_type_registry.hh` · ⛔ `include/core/simple_port.hh` / `include/core/port_manager.hh` · ⛔ 新增 JSON 字段。

## metis 结论

> ⚠️ **后续修正（2026-12-09 · critic 第 1 轮）**：AC-2 的判据口径在 metis 结论之后**再次修正** —— 拆成**两条非恒真判据**、锚统一到真源 doc17 §6（不属本 change 写集 ⇒ 非恒真；⛔ 弃用「双向逐条相等」，因 `P-6.2a/b` 拆分是红绿分离的硬要求 ⇒ 相等恒不成立 ⇒ 会冻一条假 SHALL）；AC-1 / AC-3 / AC-6 / AC-8 同步修正（详见 archived proposal 的 `## Acceptance`）。⇒ **以本文件 `## Acceptance` 段为准**（已与归档 proposal **逐字一致**）。

**第 1 轮（2026-12-09）11 条建议全部处置**：

| # | metis finding | 处置 |
|---|---|---|
| P0-1 | AC-2 的「46 + `tags.size()==46`」会造**第二真源**，且 46 是**注释伪值**（`P-6.2` 只在 `test_tlm_unit_poc_topology.cc:7` 注释里） | **AC-2 重写**：改为「**判据集（doc17 §6）与测试侧标签集逐条相等**」+ 补 `P-5.2` 标签 + **不写死数字** + ⛔ 不与 `poc_sNN` 用例数混用 + ⛔ 真源取 doc17 §6（不取归档 `tasks.md`）⇒ **spec 的「45」是对的，错的是测试侧集合** |
| P0-2 | AC-1 只改 POR-01 会留两处失真（packet-plane:82 所有权无条件句 + `recvResp` 无覆盖）+ 引用错引 | **AC-1 重写**：三处文本一起收口 + 两条引用错引**登记**（AC-8 禁 `include/**` ⇒ 只登记不改） |
| P0-3 | AC-5「无遗漏」缺机检式定义；ADR 正文写 `V-1~V-26` 实为更多行（ADR 自身失真） | **AC-4** 加双向差集为空 + 命令与输出内嵌；**AC-5** 把该失真列入须裁定 |
| P0-4 | AC-6 三项分类错误（`FragmentBuffer` 实为**已裁决不覆盖**；`Compute*`/RTL 应归 V-14/V-15 冲突；窄字段豁免 = **V-24** 非 V-14） | **AC-6 重写**为三分类（已裁决不覆盖 / 冲突须裁定 / 登记）+ 精确条款号 |
| P1-5 | AC-3 取证对象未定、无载体 | **AC-3 升级**：给出**取证用例**（复用 `run_factory` + `capture_stderr`，4 实例 req/resp 双环，stderr **出现次数**计数）+ **五要素裁决请求** + **follow-up 归属**（谁在何时写收窄 delta） |
| P1-6 | 「已实现」判定口径未定义；每行缺复核命令；行号已开始漂 | **AC-4** 定义三要素判定口径 + **6 列**（含可复跑复核命令）+ **未实施占位规则**（`—（未实施，属 P<Phase>）`） |
| P1-7 | 真源 15 §7 P1.5 失真无归属 | **AC-4** 定义真源 15 的行集合 = §7 Phase 表行 + §8 R2/R3 行；本 change 只登记，修订归 architect |
| P1-8 | 未记录基线 ⇒ 「零回归」不可判 | **AC-7** 增「先记基线（日期 + case/assertion 数 + validate=valid）再对照」 |
| P2-9 | AC-8 的冻结面不够 | **AC-8 改为文件白名单** + Impact 补 `openspec/changes/<name>/{proposal,design,tasks}.md` |
| P2-10 | 正文重复计数 ⇒ 审计落地后立即陈旧；KPI slot 归属未声明 | Why 表加「计数以审计文档为准」；**AC-9** 声明含可执行断言 ⇒ **消耗** Proposed ≤3 slot |
| P2-11 | Why 表「V-6/V-7 当前代码直接违反 R2/R3」句强，易诱导 scope creep | 加「**仅证据登记，不在本 change 修复**」显式标记 |
