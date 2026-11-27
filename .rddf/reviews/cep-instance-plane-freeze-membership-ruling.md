# architect 裁决：4 份**实例面数据件**的冻结集 membership（逐件 · 含**移出 2 件**）

> **裁决日**：2026-11-27 · **角色**：architect · **触发**：oracle 2026-11-27 指出决策 4 路径 A 的 **A5 落点存在或然依赖**（`sources.json` 的 membership 未定 ⇒ B2 的五步链范围不定）⇒ 本裁决**先行落地**以消除该依赖
> **性质**：**落实已签批 ADR 的既有口径**（`ADR-CEP-12` SU 2026-11-26 裁决 ① · `ADR-CEP-24` SU 第五则 ④⓪ 边际条款）⇒ ⛔ **不改**任何 ADR 正文（口径变更走 SU）
> **审查**：`.rddf/reviews/cep-ssp-taxonomy-test-audit-oracle.md`（oracle 1 轮 · 判定 `APPROVE` · 建议「membership 独立裁决先于（或与）B2 同批落地」）

---

## ① 关键事实：这 4 件**自带冻结口径**（隐蔽字段 `derived_from.freeze_state`）

| 文件 | 自带 / 已签批口径（逐字）| 锚点 |
|---|---|---|
| `perm_upgrades.json` + **配套 schema** | 「落**新**文件 `include/tlm/cep/perm_upgrades.json` + 配套 schema，**诞生即不冻结**」（理由：①②③ 三条）| **`ADR-CEP-12` SU(2026-11-26) 决策 ①**（`docs/adr/ADR-CEP-12-protocol-engine-capability-map.md:412`）|
| `collective_planes.json` + **配套 schema** | 「**诞生即不冻结**（per 队列 #4 `protocol_instances.json` 先例）；**S1-4 复核口径**：首个 implemented 实例消费后可考虑入冻结集。⚠️ **冻结前置（2026-11-03 登记,per 台账 Entry #187）**：schema 的 `registered_regions` 项**无实例归属键** ⇒ 若本声明入冻结集，**须先加 `owner_instance` 键**（否则一个 region 归哪个实例将不可判定）」| `include/tlm/cep/collective_planes.json` 的 `derived_from.authority_note` |
| `protocol_instances.json` | 「…此后按 **S1-4 复核口径评估是否纳入 M1 冻结集**（本批未纳入）」+「`status` 是**本仓权威字段**（『本仓是否已实现』）⇒ ⑥ 镜像闸跳过该键」+「本文件**不再**是 ArchForge 的**纯**派生副本」（含 `repo_owned_instance_ids[]` 本仓域实例）| `include/tlm/cep/protocol_instances.json` 的 `derived_from.freeze_state` / `mirror_note` |
| `sources.json` | **无**自带 `freeze_state`（`schema` + `note` + `sources` 8 条）· 内容级消费 = `test_cep_source_registry.cc:148-175` 逐条比对（SRK-03）+ `cep_source_effect_check.sh` | `include/tlm/cep/sources.json` |

### ⛔ 本次裁决要**纠正本会话此前的两处判断**（诚实登记）

1. **Entry #561 的 B 批冻结了 2 件与已签批口径冲突的件** —— `collective_planes.schema.json`（冻结前置未满足）+ `perm_upgrades.schema.json`（`ADR-CEP-12` SU 决策 ① 逐字「诞生即不冻结」）⇒ **必须在 B2 同批移出**（移出须走台账**声明行**，见 ③）。
2. **我上一轮 ④⓪ 边际条款的「频率口径」表述不精确** —— 我把这 4 件统称为「例行实验操作的数据」；**实测它们是声明注册表**（`instances` 8 条 / `plane_binding` / `perm_upgrade` / `sources` 8 条）⇒ **不是**每次实验都变 ⇒ 频率论只对**其中一件**成立（见 ② 的 `protocol_instances.json` 行）⇒ ④⓪ 须由本裁决**逐件精确化**（改口径走 ADR SU，⛔ 不改 SU 第五则正文）。

> ⚠️ **过程教训（须写进后续所有 membership 判定）**：判「某件是否该进 M1」时，除了查「**谁消费它**」，**必须**再查「**它自己（或其所属 ADR）声明了什么冻结口径**」—— 仓内把这个口径写在 `derived_from.freeze_state` / `authority_note` **字段值里**（JSON 内的长文本，⛔ 极易漏读）；本次的 2 处误判**全部**源于漏读这一层。

## ② 逐件裁定

| 件 | 裁定 | 理由（双口径：B1' 内容级消费 + 自带/ADR 口径）|
|---|---|---|
| `include/tlm/cep/sources.json` | ⭐ **纳入 M1**（B2 同批）| ① **自带口径**：无 `freeze_state` ⇒ 无「不冻结」承诺 ② **B1' 判据成立**：SRK-03 逐条比对（`test_cep_source_registry.cc:148-175`）+ `cep_source_effect_check.sh` ⇒ 静默改它**翻转来源登记的 verdict** ③ **决策 4 的必需件**：A5 要给 `kind` 值域增 `user_defined` ⇒ 它**必须**入集，否则「改了不受保护」|
| `include/tlm/cep/protocol_instances.json` | ⛔ **维持不冻结** | ① **频率口径在此**确实成立：`status` 是**本仓权威字段**，**每个协议实现落地就翻 `implemented`** ⇒ 整文件冻结 ⇒ 每次实现落地都要走一次授权链（成本真实）② 其余 12 键是 ArchForge 镜像域（低频）⇒ 若要保护镜像域，应**分字段/分文件**冻结（把镜像子集抽成独立件）⇒ 属 §8 **F3** 议题 ③ 自带口径明写「**S1-4 复核口径评估是否纳入**」⇒ **开放条件**，⛔ 不等于「应纳入」|
| `include/tlm/cep/collective_planes.json` + `collective_planes.schema.json` | ⛔ **维持不冻结**（且 schema **须移出**）| **冻结前置未满足**：`registered_regions` 无实例归属键 ⇒ 归属不可判定 ⇒ 冻结即固化一个**不可判定**的面（自带口径明写「若本声明入冻结集，**须先加 `owner_instance` 键**」）⇒ 前置属 §8 F3 / `ADR-CEP-01` 议题 |
| `include/tlm/cep/perm_upgrades.json` + `perm_upgrades.schema.json` | ⛔ **维持不冻结**（且 schema **须移出**）| **已签批 ADR 逐字「诞生即不冻结」**（`ADR-CEP-12` SU 2026-11-26 决策 ①）⇒ 与已签批决策冲突 ⇒ ⛔ 不得冻结（除非另立 ADR 修订该裁决）|

## ③ B2 的**移出声明行**（台账 Entry 正文须**逐字**含这两行 —— 五步链 C-1b 硬要求）

```
- 冻结面移出 `include/tlm/cep/collective_planes.schema.json`:与 `ADR-CEP-01` 自带冻结前置冲突（`registered_regions` 无实例归属键 · 前置未满足）
- 冻结面移出 `include/tlm/cep/perm_upgrades.schema.json`:与 `ADR-CEP-12` SU 2026-11-26 决策 ①「诞生即不冻结」逐字冲突
```

> ⚠️ 声明行格式**严格**（per `cep_freeze_check.sh` 的 `DECL_OUT_RE`）：`- 冻结面移出 \`<相对路径>\`:<理由>`，须在**该 Entry 的 `### Entry #N` 段内**、路径形态合法（无尖括号/空格、含 `/`）、且该路径**在本次 `removed` 集内** ⇒ 三者缺一 ⇒ **声明不生效**（fail-safe）。⛔ **不得**用「正文提及该路径」当授权。

## ④ B2 修正后的五步链数字

| 项 | 值 |
|---|---|
| 移出 | **2**（`collective_planes.schema.json` · `perm_upgrades.schema.json`）|
| 新增 | **1**（`sources.json`）|
| hash 变更 | **4**（`ssp.schema.json` 1 + 2 份 main spec + `ADR-CEP-24` 1）|
| `artifact_count` | **102 → 101** |
| `globs` | **27 → 26** |

## ⑤ 连带（须在同一 SU/Entry 内处理）

1. **`ADR-CEP-24` SU 第五则 ④⓪ 的逐件精确化**（append-only ⇒ **新 SU**，⛔ 不改前则正文）：把「协议面登记 / 实例面装配件」的二分改为「**逐件双口径**：自带/ADR 口径优先 ⇒ 其次 B1'（内容级消费）⇒ 最后频率（仅 `protocol_instances.json` 成立）」。
2. **CP-W-1 ①③ 的口径对齐**：`source_registry.hh:13` + `:27-28` 注释（「三档 → 四档」）**仍然成立**（第 4 档本身要加）⇒ ⛔ 不受本次 membership 影响。
3. ⛔ **不得**据此表述「实例面已受 M1 保护」（`sources.json` 除外）。

**关联**：`ADR-CEP-12` SU(2026-11-26) 决策 ① · `ADR-CEP-24` SU 第五则 ③ 后续项 ② + ④⓪ 边际条款 · `.rddf/reviews/cep-freeze-schema-class-ruling.md`（schema 类 class 裁决）· `.rddf/reviews/cep-refkind-userdefined-ruling.md`（决策 4 落点 · A5 依赖本裁决）· `.rddf/reviews/cep-ssp-taxonomy-test-audit.md` · 台账 Entry #561 ⑤.1（本次**修正**其「不纳入 + 后续裁决」的登记 ⇒ 新 Entry 登记逐件裁定）
