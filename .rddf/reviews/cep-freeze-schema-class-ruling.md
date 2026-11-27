# architect 裁决记录：`include/tlm/cep/*.schema.json` 的冻结面 membership（class 级收口）

> **裁决日**：2026-11-27 · **角色**：architect
> **触发**：`ADR-CEP-24` SU 第五则 ③ **后续项 ②**（实例面件的 membership 留待独立裁决）+ 目标 `obj-cep-custom-protocol` §5 的冻结面表述与实测不符
> **性质**：**应用已审判据**（SU 第五则 ④⓪ 边际条款 + Entry #56 B1' 先例），⛔ **不是新决策**、⛔ **不是反转既有决策** ⇒ 按 §审查配对 触发条件（「新建 ADR / 反转既有决策」）**不触发** oracle→critic 双审。⚠️ 若本段被读成「新增了一条架构决策」，则该读法**不成立** —— 判据本身已在 SU 第五则经 oracle（`APPROVE`）+ critic（`APPROVE_WITH_CONDITIONS` · 0 BLOCKER）审过，本段只做**归属判定**。

---

## ① 触发的事实（实测 · 逐 `file:line` 核实）

| # | 事实 | 锚点 |
|:--:|---|---|
| 1 | `include/tlm/cep/` 下共 **5 份 schema**：`protocol_instance` / `fabric` / `ssp` / `collective_planes` / `perm_upgrades` | `ls include/tlm/cep/*.schema.json` |
| 2 | 冻结集**只含 3 份**（`protocol_instance` / `fabric` / `ssp`）+ 数据件 `fabric.json` / `ssps.json` | `scripts/test/cep_freeze_check.sh:56` `:57` `:65` `:76` `:77` |
| 3 | ⭐ 目标 objective §5 声明冻结面含 **`include/tlm/cep/*.schema.json`** ⇒ 按此声明，**5 份应全在集**，实测**只 3 份** ⇒ **活文档表述与实测不符** | `.rddf/roadmap/objectives/obj-cep-custom-protocol.md:169` |
| 4 | `collective_planes.schema.json` 被**测试内容级消费**：`REQUIRE` 其 `additionalProperties == false` 且 `required.size() == 3` ⇒ 静默改它 ⇒ **测试红** | `test/test_cep_collective_plane_contract.cc:121-128` |
| 5 | `perm_upgrades.schema.json` 被**闸内容级消费**：以 `referencing` 库做**跨 schema `$ref` 校验** ⇒ 静默改它 ⇒ **对齐闸 verdict 翻转** | `scripts/test/cep_decl_alignment_check.sh:463-468` |
| 6 | 已入集的 3 份 schema 同型：`fabric.schema.json` 被 `channel_dependency_graph.hh`（**运行期代码**）+ `test_cep_schema.cc` 消费；`protocol_instance.schema.json` 被 30+ 头文件/测试消费；`ssp.schema.json` 为**零语义消费者**（用户读得到的契约形状）| `grep -rln` 实测 |

⇒ **事实 1/2/3 + 4/5/6 合并的结论**：`include/tlm/cep/*.schema.json` 这个**类**的每一份，都满足 Entry #56 B1' 的入集判据（**「被闸/测试内容级消费 ⇒ 静默改它能翻转 verdict ⇒ 事实上承载契约语义」**）—— 或（`ssp.schema.json`）满足「用户读得到的契约形状且漂移不可见」的同类判据。

## ② 裁决

**`include/tlm/cep/*.schema.json` 全类纳入 M1 冻结集**（本批补入缺的 **2 份**：`collective_planes.schema.json` + `perm_upgrades.schema.json`）。

- **口径形态**：逐条枚举（⛔ 不加 `include/tlm/cep/*.schema.json` 开放 glob）—— 理由同 SU 第五则 ②：开放 glob 会把**未裁决**的件一并拖入，且 V-24-17 判据（该目录命中集 = 纯文件名、无 glob 元字符）依赖枚举形态。
- **判词**：**schema = 契约形状**（不是例行数据）⇒ 一律入集；此为 SU 第五则 ④⓪「协议面登记 / 实例面装配件」二分中**形状类**的落位。

### ⛔ 本裁决**不**做的事（逐条写明，防再次漂移）

1. **不**把 4 份**实例面数据件**（`protocol_instances.json` / `collective_planes.json` / `perm_upgrades.json` / `sources.json`）纳入本批。
   - 现状：它们亦被闸/代码内容级消费（`adapter_contracts_loader.hh` / `instance_assembly_gate.hh` 的 `[IAG-02~05]` / `source_registry.hh` + `test_cep_source_registry.cc`）⇒ **按 Entry #56 B1' 的判据它们同样合格**。
   - ⛔ **但** SU 第五则 ④⓪ 曾以「变更频率 + 语义扩展性」把它们排除 ⇒ **该口径与 B1' 判据不完全一致**。⇒ 本裁决**不推翻**④⓪（append-only），而是**记录该张力**：后续项 ② 的裁决**必须同时权衡 B1'（内容级消费 ⇒ verdict 翻转）与频率口径**，⛔ 不得只引频率一条。
   - 📌 **目标 objective §5 未声明这 4 件 ⇒ 不存在表述失实**，故本批**无需**为它们动文档。
2. **不**改 SU 第五则的任何结论（正文逐字不动）。
3. **不**把「schema 全类入集」写成**新 ADR**：冻结集 membership 变更沿 Entry #56 / #64 / #70 / #324 / #539 先例 = **台账 Entry + 脚本注释 + 五步链**。

## ③ 对目标 objective 的连带影响（planner 域执行）

| 面 | 动作 |
|---|---|
| `obj-cep-custom-protocol` §5 冻结面行 | **无需改写** —— 本批落地后 `include/tlm/cep/*.schema.json` 声明**成真**（5/5 在集）⇒ **只补一句** `ssps.json`（已入集但 §5 未列）|
| 同上 §5 | ⛔ **不得**把 4 份实例面数据件加进该行（未入集 ⇒ 加了即再失实）|

## ④ 实施落点（⛔ 本记录不实施）

一次五步链（与台账 Entry 同批）：① 台账 Entry（授权）② 产物 commit（`cep_freeze_check.sh` 加 2 行枚举）③ `--update --authorized-by "Entry #N"` ④ 清单**单独** commit ⑤ 无参复验 `rc=0`。
预期清单差集 = **新增 2 · 移出 0 · hash 变更 0** ⇒ `artifact_count` **100 → 102**。

## ⑤ 表述纪律

- ✅ 本批落地后可说：「`include/tlm/cep/*.schema.json` **全类**在 M1 冻结集内」；
- ⛔ **不得**说「CEP 声明面**完整性**已受保护」（`schema ↔ loader` 一致性仍无闸 · 代码侧指向不受管辖）—— 见 `ADR-CEP-24` SU 第五则 ④ 风险①③；
- ⛔ **不得**说 4 份实例面数据件已受保护（**未**入集）。

**关联**：`ADR-CEP-24` SU 第五则 ③ 后续项 ② + ④⓪ 边际条款 · Entry #56 B1'（入集判据先例）· Entry #539（冻结面 + 五步链的 architect 裁定形态）· `.rddf/reviews/cep-ssp-freeze-scope-ruling.md`（SU 第五则的审稿报告）· `obj-cep-custom-protocol` §5 / §6
