# design · TlmUnit 契约/判据对齐

> **change**: `cpptlm-tlm-unit-contract-alignment`
> **上游**: `.rddf/improvements/cpptlm-tlm-unit-contract-alignment.md`（5 段 + 9 AC · metis 1 轮 11 条建议已处置并回填）
> **本文不含新决策** —— 决策真源 = `ADR-X.20` / `ADR-X.21` / `ADR-X.22` / `ADR-X.15` / `ADR-X.18` + 真源 15/16/17；本文只写**怎么实施**。
> ⚠️ **唯一需要 architect 裁决的取舍 = PPR-18**（规范「分别报出」vs 实现「首个环即拒」）—— 本 change **只取证 + 交付裁决请求**，不代裁。

## 1. 问题定位

三类失真同时存在，**都不是能力缺失，而是「决策 ↔ 代码 ↔ 契约」三方的记录失真**：

| # | 载体 | 现象 | 归因 |
|---|---|---|---|
| ① | `tlm-unit-port-consolidation` POR-01 | 「端口层只做三项（`nullptr` / 缺 payload / `isRequest && handle==0`）—— **不含方向/身份**」 | ① 枚举**过时**（M5 加了事务类型与 `payload_type` 两序）②「不含身份」**与固定序第 4 序自相矛盾**（第 4 序就是身份）③ 与 packet-plane 的 4 步措辞**不一致** |
| ② | `tlm-unit-packet-plane` `tlm-unit-packet-ownership` | 无条件写「入向原包由接收方拥有并在处理完成后释放」；`recvResp` 未入队即抛的所有权**无 scenario 覆盖** | 与 port-consolidation 的「所有权在**入队成功时**转移」冲突 |
| ③ | `tlm-unit-poc-verification` `tlm-unit-poc-judgement-set` | 「**恰好 45 条**（`P-0.1`~`P-6.3`）」 | **区间记法不是集合定义**（缺 `P-5.2`、多 `P-6.2a/b`）；且「45」**不可执行**（无任何用例断言 N）；真实问题是**测试侧标签集 ≠ 判据集** |
| ④ | ADR-X.20 / X.15 / X.18 + 真源 15/16/17 | 判据 **零回填** ⇒ 无法从 ADR 判断某条是否已做；ADR-X.20 正文自称判据集 `V-1~V-26` 而实为更多行（**ADR 自身失真**）；真源 15 §7 P1.5 行「change 待归档」实况已归档 | 落地后未回填 |
| ⑤ | `tlm-unit-packet-plane` PPR-18 | 规范要求「两方向子图各含一环 ⇒ **分别报出**」；实现是**首个环命中即 `fail_hard` + `return false`** ⇒ 第二个环永不报出；装配层无「双不相交环」用例 | 规范 vs 实现不符 |

## 2. 契约文本收口（AC-1）

### 2.1 三处一起改，⛔ 不只改一处

只改 POR-01 会留下两处新失真（所有权冲突 + `recvResp` 空白），故本 change 同时改三处：

| 处 | 现状 | 改成 |
|---|---|---|
| **packet-plane `tlm-unit-packet-port`**（**纳入 delta**） | 固定序写 **4 序**（事务类型 → payload 存在性 → `TxnBlock` 身份 → `payload_type`）**不含空包** ⇒ 与实现的 5 序不符 | 改为 **5 序**（**空包 → 事务类型 → payload 存在性 → `TxnBlock` 身份（handle != 0）→ `payload_type` 已注册**）⇒ 该 Requirement 成为**唯一枚举处**（`nullptr` = 第 1 序、第 4 序 = **身份**；⛔ **端口层序不含方向序** —— 方向判定在 codec 层 `require_direction`） |
| port-consolidation POR-01 | 「端口层只做三项…不含方向/身份」 | **删本地枚举**、只留引用（指向 packet-plane 的唯一枚举处）；并**删「不含方向/身份」**（固定序含方向序与身份序） |
| packet-plane ownership | 「入向原包由接收方拥有并在处理完成后释放」 | 加「**所有权仅在入队成功后转移**——校验阶段抛 ⇒ 未被接管 ⇒ 调用方仍持有」；并写明「**`recvReq` 与 `recvResp` 同规则**」 |
| poc-verification judgement-set | 「恰好 45 条（`P-0.1`~`P-6.3`）」 | 「判据集 = doc17 §6 的 P 编号集合」+ **两条非恒真判据**（见 §3.3）+ **删区间记法** |

### 2.2 「`nullptr` 是否计为序 1」的统一 —— **单一枚举处**

两份 spec 的步数措辞不一致（4 步 vs 5 步），根源是「`nullptr` 检查算不算一序」未定义。**裁定（实现侧既定事实）**：代码里 `nullptr` 是**第一个**检查 ⇒ 固定序 = **5 序**，`nullptr` 为**第 1 序**、第 4 序为**身份**。⛔ **端口层序不含方向序** —— 端口层全程只判**事务类型**（`is_transaction_type`），方向违例在 codec 层 `require_direction`（drain 阶段抛）⇒ 序标注**不得**把「方向」写进端口层（critic 第 2 轮 BLOCKER：上轮写成「第 2 序即方向」仍是错的）。

**落地方式（critic 第 1 轮 BLOCKER 3 的要求）**：**枚举只写一处** —— `tlm-unit-packet-port`（packet-plane）改为 5 序并声明自己是**唯一枚举真源**；`tlm-unit-port-consolidation` 侧**只留引用**、不再复述枚举 ⇒ 归档后两份 main spec 不会对同一代码路径给出不同的固定顺序 SHALL（AC-1 ①②）。

### 2.3 两条引用错引（只登记，不改）

`include/core/tlm_unit_packet_port.hh:87` 指向**不存在的** spec `tlm-unit-packet-ownership`（实为 packet-plane 的一条 **Requirement**）；`:38` 引 `PPR-03` 但 PPR-03 是「纯数字标签即硬错误」⇒ 引用指错条目。⛔ AC-8 禁改 `include/**` ⇒ **只登记进审计表 + 给出建议改法**（由 architect 侧修）。

## 3. POC 判据集与标签集对齐（AC-2）

### 3.1 口径（三个分母必须分开；⛔ 数字只活在审计文档里）

| 分母 | 定义 | 抽取规则（机检） |
|---|---|---|
| **判据集** | doc17 §6 的 **P 编号集合** | 从 doc17 §6 章节区间抽 `P-[0-9]+\.[0-9]+[a-z]?` |
| **测试侧 P 标签集** | 测试侧的 P 编号 | 从 `TEST_CASE(` / `SECTION(` 的**首个字符串字面量**内抽；范围 = `test/test_tlm_unit_poc_topology.cc` + `test/test_tlm_unit_poc_verification.cc`；⛔ **注释不计入** |
| **ledger 的 N** | `poc_sNN` **用例数**（既有 `[poc_ledger]` 对账） | ⛔ 与前两者是**不同分母**，不得混用 |

⚠️ **含注释的 `grep -rhoE` 是伪值**（`P-6.2` 只出现在 `test/test_tlm_unit_poc_topology.cc:7` 的**注释**里）⇒ **基线命令必须用名抽取**，⛔ 不得用含注释 grep 记基线。**spec 的「45」是对的，错的是测试侧标签集**。

### 3.2 三处对齐动作（critic 第 1 轮 BLOCKER 2 的修正）

名抽取实测（critic 提供）：doc17 §6 = 45；测试侧 `TEST_CASE` 名 = 44；差集 `doc17 \ 名` = **{`P-5.2`, `P-5.9`, `P-6.2`}**、`名 \ doc17` = **{`P-6.2a`, `P-6.2b`** ⇒ 补 `P-5.2` **不足**，还差 `P-5.9` 与父编号 `P-6.2`。

1. **补 `P-5.2`**：行为载体已存在（`test/test_tlm_unit_poc_topology.cc:73-77` 断言 `onTickCalls() == 8`），该 `TEST_CASE` 只挂 `P-1.0/P-6.3` ⇒ 补挂。
2. **补 `P-5.9`**：行为载体 = `self_proved()`，现**只存在于 `test/test_tlm_unit_poc_topology.cc:107` 的注释**里 ⇒ 补挂到对应用例名。
3. **父编号 `P-6.2` 保留**：拆分 `P-6.2a`/`P-6.2b` 是**红绿分离的硬要求**（一个 `TEST_CASE` 一个退出码 ⇒ 「结论为红」与「判据退化」必须拆成两条）⇒ **不可回改为单条 `P-6.2`** ⇒ 改为在 a/b 的用例名中**同时保留父编号 `P-6.2`**（⇒ 名抽取得 {`P-6.2`, `P-6.2a`, `P-6.2b`}）⚠️ 连带：doc17 §6 收录 a/b 属 **architect 侧**同步项（见 §3.3）。

### 3.3 doc17 §6 的同步（architect 侧项）

doc17 §6 需 ①收录 `P-6.2a`/`P-6.2b`（拆分事实）②`P-6.2` 标为「已拆分」③其 **Purpose 段**（`tlm-unit-poc-verification` main spec 的 Purpose 同样写「45 条判据」，而 **Purpose 不在 delta 可改范围**）⇒ 两者均登记为 **architect 侧同步项**（objective §5 row 3c + 审计表「须裁定」清单），⛔ 本 change 不代改 `docs/architecture/**`。

### 3.4 ⚠️ 两条**非恒真**判据（critic 第 1 轮 BLOCKER 1 的修正）

critic 指出：原写法三处互相矛盾（proposal 说「真源取 doc17 §6」、design 说「真源 = 审计表清单」、delta 写「判据集 = doc17 §6 集合 + 标签集逐条相等」），且**两条路都不可验收**：①绑定 doc17 §6 ⇒ 归档会把一条**当前为假**的 SHALL 冻进 main spec；②用审计表清单 ⇒ 清单/标签/断言三者皆由 builder 写 ⇒ **自证恒真**。

**修正：把「判据集完整性」与「标签集对齐」拆成两条判据，锚统一到 doc17 §6（不属本 change 写集 ⇒ 非恒真）**：

| 判据 | 表述 | 锚 | 非恒真性 | 当前可过 |
|---|---|---|---|---|
| ①**判据集完整性** | doc17 §6 的**每个** P 编号 SHALL 在测试侧标签集中出现 ≥1 次（漏标签 ⇒ 红） | doc17 §6（**architect 写集**） | 漏标签 ⇒ 红 ⇒ 非恒真 | ✅ 补 `P-5.2`/`P-5.9`/`P-6.2` 三个标签后成立 |
| ②**标签集不越界** | 测试侧标签集 SHALL NOT 超出「doc17 §6 ∪ **已登记拆分项**（`P-6.2a`/`P-6.2b`）」 | doc17 §6 | 出现未登记的新 P 编号 ⇒ 红 ⇒ 非恒真 | ✅ 当前多出的只有 a/b（已登记） |

**为什么不用「双向逐条相等」**：`P-6.2a`/`P-6.2b` 是红绿分离的**硬要求**（一个 `TEST_CASE` 一个退出码）⇒ doc17 §6 收录 a/b 之前，双向相等**恒不成立** ⇒ 会冻一条假 SHALL。⇒ 用「覆盖 + 不越界」两条，**既非恒真又当前可过**。

⛔ **恒真句已删**：delta 里「判据集 SHALL 与 doc17 §6 的 P 编号集合逐条相等」在「判据集 = doc17 §6 集合」的前提下**无判别力** ⇒ 改为上表两条。
⛔ **不写死任何数字**（数只活在审计文档里）。

### 3.5 「不得用区间记法」的落地

spec 里「`P-0.1`~`P-6.3`」这类区间表述**全部删除** ⇒ 改为集合定义。区间不是集合定义（缺 `P-5.2`、多 a/b），且它掩盖了「标签集 ≠ 判据集」这个真问题。

## 4. PPR-18 取证 + 裁决请求（AC-3）

### 4.1 取证用例（落 `test/test_tlm_unit_directional_cycle.cc`）

复用该文件既有的 `run_factory` + `capture_stderr`（`dup/dup2` 版）+ `BidiProbe`（双向端口探针，各有 `req_out`/`resp_out`/`req_in`/`resp_in`）：

- 构造 **4 个双端口实例**：req 2-环（`A.req_out→B.req_in` + `B.req_out→A.req_in`）+ resp 2-环（`C.resp_out→D.resp_in` + `D.resp_out→C.resp_in`）⇒ 两个**互不相交**环；两端均为 `TlmUnitPacketPort*` ⇒ 跨平面守卫不触发；分桶按 `side_a` 的 `direction()` ⇒ req/resp 各成一个 2-环（critic 已核实**可构造**）
- 断言 ① `instantiateAll` 返回 **false** ② **resp 环的实例名（`C`/`D`）不出现在 stderr**（实现先查 req 桶、命中即 `fail_hard` + `return false` ⇒ resp 桶永不被检）—— ⛔ **不用「出现次数」计数**：环路径形如 `A -> B -> A`，同一实例名在路径内出现 2 次 ⇒ 次数计数会误判（critic 第 1 轮 SHOULD_FIX 1）

### 4.2 裁决请求五要素

| 要素 | 内容 |
|---|---|
| 实测事实 | 命令 + 输出（stderr 出现次数 = 1） |
| 两选项**成本** | ①改实现（收集全部环后统一报出）：动 `src/core/module_factory.cc` 环检测循环 ⇒ 影响 `tlm-unit-assembly-cycle-detection` 的**全部** scenario 措辞（它只要求「输出环路径」）+ 需新增「多环」用例 ②收窄规范（改 scenario 措辞为「首个检测到的环即拒」）：**零实现改动**，但规范能力下降 |
| 受影响条款 | ⛔ 注意：`tlm-unit-assembly-cycle-detection` 只要求「输出环路径」；**仅** PPR-18 scenario 要求「分别报出」⇒ 两者**不等价** |
| 建议 | 交 architect 裁（本文不选边）；本 change 侧建议 = ①（规范优先），理由 = 「环是装配期错误，首个环已足以定位；多环报出需额外的图论遍历与去重」 |
| 归属与时限 | 若选②「收窄规范」，收窄 delta 由 **architect** 在 row 3c 回填窗口写（⛔ 不得悬空 ⇒ 归档前须有 owner + 时限） |

## 5. 对照表与回填清单（AC-4 / AC-5 / AC-6）

### 5.1 对照表结构（6 列，缺一即结构失真）

| 列 | 内容 |
|---|---|
| 判据编号 + 要点 | 逐字引判据 |
| 实现 `文件:行` + **符号名** | ⛔ 不得编造行号 |
| 测试载体 `[tag]` | ⛔ 未实施行写 `—（未实施，属 P<Phase>）`，**不得留空** |
| **可复跑复核命令** | 如 `grep -n "<符号>" <file>`；声明「行号漂移以命令输出为准」 |
| 判定 | 三要素口径（见下） |
| 备注 | Phase / 裁定 / 覆盖范围 |

**「已实现」的判定口径（三要素，缺一不得判已实现）**：① 代码点（`文件:行` + 符号名）② ≥1 条 `[tag]` 测试载体 ③ 该 tag 在**当前构建绿**。

**「无遗漏」的机检式定义**：审计表 ADR-X.20 段的 V id 集合 与 `grep '^- \[ \] \*\*V-' docs/adr/ADR-X.20-*.md` 的抽取集合 **双向差集为空**；且**该命令与其输出内嵌在审计文档中**。

### 5.2 覆盖范围

ADR-X.20（其 Verification 章全部判据行）/ ADR-X.15 / ADR-X.18 / 真源 15（**§7 Phase 表行 + §8 R2/R3 行**）/ 真源 16 / 真源 17。

### 5.3 3 处残留的**重分类**（AC-6）

| 残留 | **正确分类** | 依据 |
|---|---|---|
| `TLMModule::fragment_buffers_` / `FragmentBuffer`（`sim_object.hh:46-53` + `tlm_module.hh:18,92`） | **已裁决不覆盖**（⛔ 不是缺口） | `ADR-X.20:291` 明写**不复活** `TLMModule` 的 `FragmentBuffer`；`ADR-X.19` 计划删除 `TLMModule` ⇒ 登记成「缺口」会诱导复活被裁定退役的能力 |
| `Compute*` 族 Bundle 的 `parent_id`/`fragment_id`/`fragment_total`（`compute_bundles_tlm.hh:34-36` + `:75-77`；⚠️ 行号以 `grep -n "fragment_total" include/bundles/compute_bundles_tlm.hh` 的输出为准） | **与 V-14（唯一真源）/ V-15（映射表）/ V-16（禁词 · **只覆盖 `Cache*` 族**，其余族见真源 §4.5 backlog）冲突 ⇒ 须裁定** | 引错条款会让裁决走错分支（V-14 = 删第二套载体；V-16 = 禁词的**族边界**；**窄字段豁免 = V-24**） |
| `cache_bundles_rtl.hh` 身份族（`:35-37` + `:82-84`） | 同上（与 V-14/V-15/V-16 冲突 ⇒ 须裁定） | 同上 |

⛔ 本 change **不改这三处代码**，只登记 + 给出建议口径。

## 6. 文件面（AC-8 白名单）

**只**允许改：`openspec/specs/tlm-unit-{port-consolidation,poc-verification,packet-plane}/spec.md`（经 delta）· `test/test_tlm_unit_poc_{topology,verification}.cc` · `test/test_tlm_unit_directional_cycle.cc` · `.rddf/reviews/tlm-unit-decision-alignment-audit.md` · `.rddf/roadmap/objectives/obj-tlm-unit-assembly.md` · `openspec/changes/<name>/**`。
**其余一律禁**（⛔ 尤其 `src/**` 与 `include/**`）。

## 7. 风险与回滚

| 风险 | 档次 | 对策 |
|---|---|---|
| 断言绑定 architect 未同步的 doc17 §6 ⇒ 恒红 | 高 | **锚 = doc17 §6**（architect 写集，**不属本 change 写集**）⇒ 非恒真；doc17 §6 增删 P 编号时须**同步补/删测试标签**，否则判据①恒红 ⇒ 已登记为 architect 侧同步项（§3.3） |
| 改 spec 措辞时把「所有权」语义改弱 | 高 | AC-1 明写「所有权结论未被削弱」（未入队 ⇒ 调用方仍持有）；delta 的所有权句逐条对照 port-consolidation |
| 区间记法残留（其他 spec 也用） | 中 | 本 change 只改本 capability 的 3 处；其余登记（不在 scope） |
| 审计表「逐条」被质疑不可机检 | 中 | §5.1 的双向差集 + 命令输出内嵌 + 6 列结构 |
| 范围膨胀到实现 | 中 | AC-8 白名单 + `git diff --name-only` **全量** vs 白名单前缀**差集为空** |
| 白名单越界检查漏面 | 中 | 越界判据用**全量** `git diff --name-only` + 白名单前缀差集（⛔ 不用 `src/`+`include/` 两条窄检查 —— 白名单外的 `openspec/specs/**` 其他 capability、`test/**` 其他文件、`configs/**`、`scripts/**`、`docs/**` 其余路径都会被漏掉） |
| main spec **Purpose** 仍写「45 条判据」 | 中 | Purpose **不在 delta 可改范围** ⇒ 登记为 architect 侧同步项（§3.3 + objective §5 row 3c），⛔ 本 change 不代改 `docs/architecture/**` |
| delta 的 WHEN 换证据源被误读为「只是措辞」 | 低 | design §2.1 记录理由：证据源由「本 Requirement + 归档 proposal 的 `## Acceptance`」改为「真源 doc17 §6 + 测试侧标签」= **语义变更**（可执行性来源），非纯措辞 |
| PPR-18 裁决悬空 | 中 | AC-3 ③ 写明 follow-up 归属与时限；⛔ 归档前须有 owner |

**回滚**：3 份 delta（可独立 revert）+ 2 个测试文件（标签/断言）+ 1 份审计报告 ⇒ 逐项可回滚；revert 后回到「失真但不改代码」的原状，不影响其它 change 的绿门。
