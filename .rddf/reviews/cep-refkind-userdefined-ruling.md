# architect 裁决：`ADR-CEP-24` 决策 4 的落点（**路径 A** · 第 4 档 `RefKind::UserDefined`）

> **裁决日**：2026-11-27 · **角色**：architect · **用户裁决**：**选 A**（补第 4 档）
> **触发**：台账 Entry #557 ⑥ 的后续遗留 + 上一轮核查发现 —— 决策 4 的**载体在仓内无落点**（`ADR-CEP-24` 的 **V-24-7 判据状态仍是「待落地」**）
> **性质**：**落实已签发 ADR 的实施前置义务**（决策 4 逐字裁定「新增第 4 档 `UserDefined`」）⇒ ⛔ **不改写**决策本身 ⇒ 本裁决只**定落点与形状**
> **审查**：`.rddf/reviews/cep-refkind-userdefined-oracle.md`（oracle 1 轮）

---

## ① 事实底稿（实测 · 逐 `file:line`）

| # | 事实 | 锚点 |
|:--:|---|---|
| 1 | ADR 决策 4 的裁定逐字：新增第 4 档 **`UserDefined`**（⛔ 不计入 `Direct` · ⛔ 不计入 `B3b` · **未登记 id 保持 fail-closed** · `Basis.ref` **可空**但其余四字段必填 · 须**显式声明**「本声明为用户自定义」· ⛔ **不得隐式落 `RepoDerived`**）| `ADR-CEP-24:113-121` |
| 2 | ADR 自己的判据 **V-24-7** 状态 = 「**待落地**（`source_registry.hh` 第 4 档 + `sources.json` + 载体自足白名单）」 | `ADR-CEP-24:222` |
| 3 | `RefKind` **仍只有 3 档** | `include/tlm/cep/source_registry.hh:28-32` |
| 4 | 全仓 `UserDefined` 只出现在 `ProtocolFamily`（协议**族**的 4th 值，批① 落地）—— **与 `RefKind` 无关** | `protocol_family.hh:47,61,89,116` |
| 5 | `resolve()`：未登记 id ⇒ `{kind = RepoDerived, registered = false}` ⇒ **静默落 RepoDerived**（ADR 点名的伪装）| `source_registry.hh:96-101` |
| 6 | 载体侧 `mesif_state_spec.hh` 的 `resolve_ref`：**空 `ref` ⇒ 隐式 `resolve("repo")` ⇒ `RepoDerived`**（ADR 引为「仓内现状恰是本决策否决的伪装」）。⚠️ **且 `"repo"` 是 `sources.json` 里一条**已登记**条目 ⇒ 伪装的结果是 `registered = true`**（⛔ 连 fail-closed 都不是）⇒ 伪装**双重**成立 | `ADR-CEP-24:119` 引 `mesif_state_spec.hh:103-108` · `source_registry.hh:96-101` |
| 7 | 批① design **D-3** 显式收窄：SSP 声明面**不比较 / 不表达** `basis.ref` / `basis.note` ⇒ **用户协议的来源在声明面无处可写** | `openspec/changes/archive/2026-11-26-cep-ssp-declaration/design.md:30,34-35` |
| 8 | 「用户自定义」的**协议级**显式声明**已存在**：实例面 `family = user-defined` | `protocol_instance.schema.json` 的 enum + `protocol_family.hh:47` + `instance_assembly_gate.hh:228` |
| 9 | `source_registry.hh` 的纪律逐字：「⛔ 本头**不**定义任何载体的 basis 枚举 —— 4 载体语义不同，映射由各载体 `basis_ref_kind_consistent()` 按**载体**规则断言」⇒ **第 4 档的载体映射不在本头** | `source_registry.hh:11-13` |

## ② 关键设计问题的裁定（这是本裁决的实质）

**Q. 「显式声明『本声明为用户自定义』」的机器落点在哪？**

| 候选 | 裁定 | 理由 |
|---|---|---|
| ① 实例面 `family = user-defined` | ❌ **不足以单独承担** | 事实 8：它确实显式声明了「用户自定义」⇒ **协议级的诚实性成立**；但它**只在实例面**，而 ADR 决策 4 要治的是**逐格 basis 的来源伪装**（事实 5/6）⇒ 且**层次倒置**：手写载体（`mesif_state_spec.hh` 等）是**协议内**的，让它知道**实例属性** `family` ⇒ 不可取 |
| ② `source_registry` 层登记一条 `user_defined` 条目 | ❌ **语义不通** | `sources.json` 的条目 = **外部来源**（规范条款 / 论文 / 仓内锚点）⇒ 用户自创协议**没有外部来源** ⇒ 无条目可登记 ⇒ 第 4 档是「**来源类型**」，不是「**来源条目**」 |
| ③ **SSP 声明面加协议级字段**（本裁决采纳）| ✅ **采纳** | SSP 声明面**就是**「用户协议的自描述面」⇒ 「本协议为用户自定义、无外部来源」在此自述最自然；⛔ 不与 4 个手写载体耦合（层次正确）；⛔ 不扩**实例面** 14 属性（ADR 决策 2 的冻结面）|

⇒ **裁定 ③**：SSP 声明面新增**协议级**字段承载「用户自定义」声明；`RefKind` 第 4 档提供**类型语义**；二者配套，缺一不可。

## ③ 落点（**路径 A** 的可实施形态 · 7 步）

| 步 | 落点 | 内容 | 冻结面? |
|:--:|---|---|---|
| **A1** | `include/tlm/cep/source_registry.hh:28-32` | `RefKind` 增第 4 档 `UserDefined = 3`（⛔ 不计入 `Direct` · ⛔ 不计入 `B3b` · ⛔ **不改**既有三档语义 ⇒ 既有判据零失效）| ❌ 非冻结面 |
| **A2** | 同头 | 增**显式**解析入口（如 `resolve_explicit(id, declared_user_defined)`）：未登记 id **且**显式声明 ⇒ `{kind = UserDefined, registered = false}`；⛔ **保留**「未登记且未声明 ⇒ `RepoDerived`」的既有 fail-closed 语义（事实 5 不变 ⇒ 既有判据零失效）| ❌ |
| **A3** | `include/tlm/cep/ssp.schema.json` | SSP **协议级**增可选字段（建议名 `source`，值域**恰 1**：`user_defined`）⇒ 声明「**本协议的出处 = 用户自创**」；**未出现** = 有外部来源（⛔ 不许「省略即用户自定义」）。⚠️ 字段语义**只管协议出处** ⇒ ⛔ **不得**读成「全格统一挂 `UserDefined`」（`ADR-CEP-24:117` 禁令）⇒ B2 的 spec 文本须照此写 | ✅ **在集** ⇒ 五步链 |
| **A4** | `include/tlm/cep/ssp_loader.hh` | 新红因码 **E15**：① `source` 值域外 ⇒ 红 ② `source: user_defined` **且**该 SSP 带**非空** `basis.ref` ⇒ 矛盾 ⇒ 红（⚠️ **今日不可达**：`ssp.schema.json:71` 的 `additionalProperties: false` + 批① D-3 已移除 `basis.ref` ⇒ 本条是**前向守卫**）③ 声明了 `source: user_defined` **且**其事件含**核心锚** ⇒ 红 —— ⛔ **已弃**（与 `ADR-CEP-24:117` 冲突，见 ⑤ 待裁项 ①）| ❌ 非冻结面 |
| **A5** | `include/tlm/cep/sources.json` + 载体自足白名单 | `kind` 值域增 `user_defined`（**值域**对齐；⛔ 不新增条目 —— 无外部来源可登记）| `sources.json` **当前不在**冻结集（4 份实例面数据件之一 · **membership 待裁**）· 白名单随 `source_registry.hh`（**非**冻结面）|
| **A6** | `openspec/specs/cep-refkind-coverage/spec.md` + `openspec/specs/cep-basis-source-kind/spec.md` | 文本 3 档 → 4 档 + 第 4 档的计数语义（⛔ 不计入 Direct / 不计入 B3b）+ 「未登记 id 仍 fail-closed」逐字保留 | ✅ **在集** ⇒ 五步链 |
| **A7** | `docs/adr/ADR-CEP-24-*.md` 文末 | **append-only SU**：登记「决策 4 的落点 = ③ + A1~A6」+ **V-24-7 判据状态**「待落地」→ 已落地 · ⚠️ **并须重锚 V-24-7 的判据文本**（现判据按「注册表 / 载体」模型书写：「移除一个 `UserDefined` id ⇒ 必红；`note` 置空 ⇒ 必红」⇒ 路径 A 下**不新增** `sources.json` 条目、SSP 面**无** `note` 字段 ⇒ 该判据**不可原样沿用**）⇒ 新判据建议 = 「移除**被实例引用**的 user SSP id ⇒ `[IAG-09]` 红」+「`source` 值域外 ⇒ `E15①` 红」| ✅ **在集** ⇒ 五步链 |

**同批附带（CP-W-1 三项 · 本批一次性做完，避免「注释说四档、代码只有三档」）**：`source_registry.hh:13` + `:27-28` 注释（三档 → 四档）· `include/tlm/cep/AGENTS.md:41` 铁律 2（四类允许面已含 SSP 数据文件 ⇒ **实测已是四类** ⇒ 只需核）· 两 spec 文本（= A6）。

## ④ 代价 / 影响面（诚实列）

| 面 | 影响 |
|---|---|
| **冻结面** | A3（`ssp.schema.json`）+ A6（2 份 main spec）+ A7（ADR）⇒ **一次五步链**（3 类冻结件同批）⇒ ⛔ A3 是**既有** schema 的字段扩展 ⇒ **不新增** main spec ⇒ `artifact_count` **102 不变**，**hash 变更 = 4**（schema 1 + spec 2 + ADR 1）|
| **既有判据** | ⛔ **零失效**：`RefKind` 三档语义不变 · 「未登记 id ⇒ fail-closed」不变 · `source_registry.hh` 的「4 载体各自映射」纪律不变 |
| **载体** | ⛔ **不动** 4 个手写载体（层次正确性：SSP 面自述，载体不感知 family）⇒ **无** `mesif_state_spec.hh` / `cxl_*` / `nvlink_*` / `ualink_*` 改动 ⇒ 无手写面回归面 |
| **可扩展性** | ✅ 用户协议可**自述**「我是用户自定义」⇒ 「不得隐式落 RepoDerived」的防线**首次有机器载体**（此前只有协议级 `family`，逐格层面无）|
| **成本** | A1/A2/A4/A5 = 3 个头/数据件 + 1 个红因码；A3 = 1 个 schema 字段；A6/A7 = 文本；测试 = 第 4 档载体自足 + E15 正反 + 既有判据零回归 |
| **⛔ 风险** | E15③（「用户协议不得含核心锚」）**过强** —— 用户协议**可以**基于公开论文设计（**`ADR-CEP-24:117`** 决策 4 自我澄清：「`UserDefined` 是**无锚点格**的**兜底档**…用户**可以**基于公开论文设计自有协议，**有外部锚点的格仍应挂既有三档**」）⇒ **E15③ 不可采纳** ⇒ 见 ⑤ 待裁项 ① |

## ⑤ 待裁项（须在本裁决落地前答掉）

1. **E15③ 的强度**：用户协议**可否**使用核心锚？**`ADR-CEP-24:117`** 逐字澄清了「可以」（有外部锚点的格仍挂既有三档）⇒ ⛔ **E15③ 不可采纳** ⇒ 改为：`source: user_defined` 只约束**协议出处**，⛔ **不**约束**事件锚**（⛔ 也不得读成「全格统一挂 `UserDefined`」—— 同一条禁令）。
   ⚠️ **引证更正（oracle 2026-11-27）**：该澄清的权威出处是 **`ADR-CEP-24:117`**，⛔ **不是** CP-Q-1a §4.1（后者是**事件锚覆盖缺口**，与 basis 来源无关）⇒ 本裁决与审计的引证已统一改为 `ADR-CEP-24:117`。
2. **`source` 字段的必填性**：⛔ 建议**可选**（缺省 = 有外部来源）⇒ 现有 2 个内置 SSP（MESIF / TileLink）**零改动**即可继续合法 ⇒ ⛔ 不制造新的迁移负担。
3. ⭐ **「实例面 `family` × 声明面 `source`」一致性校验 = B2 的具名任务（不再是待裁项）**：D-3 已收窄「声明面不表达 ref」⇒ **空 ref 天然成立** ⇒ `UserDefined` 档的**载体侧映射**落在**实例面 `family` 与声明面 `source` 的组合**（二者一致 ⇒ `UserDefined`；不一致 ⇒ 判红）⇒ **落点 = 装配闸**（扩 `[IAG-09]` 或新 `[IAG-10]`），⛔ **不**落手写载体。
   ⚠️ **不留口的理由（oracle 2026-11-27）**：若不做这一步 ⇒ 决策 4 的保证链在「**未声明** `source` 的用户协议」侧留口（`family = user-defined` + 声明面无 `source` ⇒ 仍走隐式 `RepoDerived`）⇒ ⛔ **必须**在 B2 同批落闸。

## ⑥ 表述纪律

- ✅ 本裁决**只**回答「落点与形状」；⛔ **不**代表已实施（实施 = 一次五步链 + 3 个头/数据件 + 2 spec + ADR SU）。
- ⛔ **不得**表述为「决策 4 已落地」—— V-24-7 的状态要到 A7 的 SU 才变更。
- ⛔ 本裁决**不改**决策 4 的任何结论；⛔ **不新增** invariant 编号。

**关联**：`ADR-CEP-24` 决策 4（`:113-121` · 自我澄清 `:117`）/ V-24-7（`:222`）/ §4 E3 · `.rddf/reviews/cep-CP-Q-1a-adjudication.md`（事件字母表裁决 · 私有事件事实）· `.rddf/reviews/cep-freeze-schema-class-ruling.md`（同类裁决的形态先例）· **oracle 审稿记录 = `.rddf/reviews/cep-refkind-userdefined-oracle.md`**（2026-11-27 · 判定 `APPROVE` · 4 处执行前必改已全部处置）· `source_registry.hh` / `ssp.schema.json` / `ssp_loader.hh` · 台账 Entry #561 ⑧（后续项登记处）
