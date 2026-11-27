# oracle 审稿记录：SSP 流水线三裁决（`SYN-D1` / `SYN-D2` / `SYN-D3`）

> **审稿对象**：`.rddf/reviews/cep-ssp-pipeline-rulings.md`（**v1**）
> **审稿日**：2026-11-27 · **审稿域**：其他审查（⛔ 不涉及治理面）
> **顺序**：oracle 1 轮（**未触发** critic —— 三份是**实施面的形态裁决**，⛔ 不是新建 ADR、⛔ 不是反转既有决策；依据见被审文档首段）

---

## §1 oracle 判定（逐字）

> **判定: REJECT**

**oracle 的根因归类**：v1 有 **3 处事实硬错** + **2 处内部自相矛盾** + **2 处把「已声明的纪律」当成「已生效的闸」** ⇒ 「planner 按它建 change 会得到**不可实现的 AC**」。

## §2 findings 与处置（**9 必改 + 3 可后补 · 全部已落 v2**）

| # | finding（**architect 已逐条实测复核为真**）| 处置 |
|:--:|---|---|
| 1 | **纯虚面是 10 条**（`protocol_engine_base.hh:295-310`），v1 只写 4 条；其中 **6 条是响应面**，而 SSP 只描述稳定态迁移 ⇒ 「event_map 一张表 + 零生成物」**默认无法产出响应** | ✅ v2 §2 事实 #1 改为 10 条；并裁定「**E2E 只激活 5 条跨 Stub↔PE 流**（`kCohIfFlowCount = 5`）」+ **出站策略 = 协议中立固定策略**（不属于 SSP）|
| 2 | **「锚表唯一推导」不成立**：`AnchorInfo` = `{anchor, name, flow, remote}` ⇒ **无判别列**；判别空间 `Perm(4) × SnoopType(3)` 装不下 14 锚 + 私有事件 | ✅ v2 §2 事实 #4/#5 + 裁定「锚 → 回调**不唯一** ⇒ 入站映射**必须声明**」 |
| 3 | **`Cap/Grow/Prune/Report` 不需要 event_map**（本地权限转移，`flow == nullptr`，由 perm 投影承担）⇒ v1 的 V-D2-2 制造「指向虚空」的判据 | ✅ v2 裁定段明确「四锚归 perm 投影」；V-D2-2 只针对**私有事件** |
| 4 | **`cep.ssps` 是「0 形态」不是「三形态」**（措辞与实质不符，让「三形态不破」成空话；且 `cep.ssps` 的解析语义完全未定）| ✅ v2 明确为「**新建**（含第四形态）」+ **写死 9 条解析规则**（含相对路径基准 = CWD）|
| 5 | **D1 规则 #3（根目录零 `.json`）与索引位置自相矛盾** | ✅ v2 **放弃索引文件**，改**目录形态**（根级只放 `std/`、`user/` ⇒ 无冲突）|
| 6 | **D1 的冻结承诺无闸**：`std` 没进 `FROZEN_GLOBS`；`glob.glob` **空匹配静默冻结 0 件** ⇒ 迁移后比现状**退化** | ✅ v2 把「`configs/cep/std/*.json` 入集 + **空 glob 断言（匹配数 > 0）**」列为 `SYN-1` 的**第一条 AC**；V-D1-2 机判 |
| 7 | **D3 把 flit 级计数写 `total_transactions` = 档 0 冒充**（该键定义 = 「**完成事务总数**」，`ADR-CEP-06:57`）| ✅ v2 §3 键义分离表：`total_transactions` / `transactions_per_cycle` **保持 `not-collected`**；**新增 `protocol_path_msgs`** 承载收发计数 |
| 8 | **D2 落点撞 `ADR-CEP-12` 分层**（`protocol_instances.json` 是 ArchForge **派生副本** + 逐字段严格相等）| ✅ v2：`event_map` 落**独立 born-unfrozen 声明源** `include/tlm/cep/ssp_event_maps.json`（同 `perm_upgrades.json` 先例）；⛔ 不落实例声明、⛔ 不落模板 |
| 9 | **D1/C6 的相互作用写反了**：让生成物躲进子目录 = **逃出** IAG 校验 | ✅ v2：生成的示例拓扑**落顶层 + 登记 C6**（⛔ 不躲）|
| 10 | 可后补：`parse_registered_ssp_ids` 改调 loader API | ✅ 收入 `SYN-T1c`（**升级为必做**：文本扫描在目录形态下必然失效）|
| 11 | 可后补：脚本级闸（`cep_ssp_check.sh` 的 D-2/D-3/A-9、`scripts/README.md`）未列入迁移清单 | ✅ 收入 `SYN-T1c` 的「闸」类 |
| 12 | 可后补：wrapper 归属（`h5py` + `render_report.py`）别让 `main.cpp` 承担 HDF5 | ✅ v2 §3 明确 wrapper = `scripts/cep/ssp_e2e_run.sh` |

**另采纳 oracle 的替代方案**：「**目录扫描（第四形态）**」取代「索引文件」—— 无第二层间接 / 无索引漂移闸 / 无嵌套与逃逸 / 冻结边界由目录直接表达。

## §3 已排除的替代方案（留存供审计）

| 方案 | oracle 结论 | 本裁决 |
|---|---|---|
| 第四形态「**路径数组**」 | 否决成立（承载不了文件级冻结）| ⛔ 否决 |
| 第四形态「**目录扫描**」 | ⭐ **推荐作为首选竞品**（v1 **排除过快** —— 它驳的是「数组」，不是「目录」）| ✅ **采纳**（v2）|
| 索引放 `include/tlm/cep/`（born-unfrozen）| 可接受的第二选择 | ⛔ 未采纳（`std/user` 是**用户面**数据，放 `include/` 语义混淆）|
| D2 **代码生成 (b)** | 仍可作 pivot，但**触发条件要改**（不是「某类事件承载不了」，而是「**出站响应策略无法用声明面表达**」）| ✅ v2 采用新触发条件；并**登记为表达力边界** |
| D3 保留 Catch2 + 改名 | 否决理由成立 | ⛔ 未采纳 |
| D3 flit 计数写 `total_transactions` | 否决（键义被弱化 + 正是决策 6 禁令形态）| ⛔ 否决（v2 已改）|

## §4 收口清单

- [x] oracle 1 轮 `REJECT` · **9 条执行前必改全部落进 v2**
- [x] 3 条可后补全部收入（其中 #10 **升级为必做**）
- [x] oracle 推荐的替代方案（目录扫描）已采纳
- [x] **5 处事实修正经 architect 逐条实测复核**（10 纯虚 / `AnchorInfo` 无判别列 / `CohIfBundle` 无事件名且 5 流 / `Perm·SnoopType` 值数 / `ADR-CEP-06:57` 的键义）—— ⛔ 未直接采信 oracle 断言
- [x] v2 新增**表达力边界**登记（完整 6 引擎的响应 glue 不可声明表达）
- [ ] ⚠️ **objective 的相应回填待 planner 执行**（architect 的写集不含 `.rddf/roadmap/**`）—— 回填清单见 architect 的响应正文

## §5 一句话结论

**v1 `REJECT`，v2 已闭合全部必改项**。v2 把「生成插件」的**可达形态**如实收窄为「**SSP 驱动的状态语义 + 声明式 `event_map` + 协议中立出站策略**（限 E2E 骨架内）」，并**登记**完整 6 引擎的响应 glue **不可**由声明表达 —— 这是本裁决最重要的诚实化。
