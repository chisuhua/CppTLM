# 交接包 — `cpptlm-tlm-unit-v22-evidence-backfill`（→ architect）

> **用途**：`ADR-X.22` 的 V22-2 / V22-10 / V22-23 取证移交。architect 拿到本文件即可**逐条回填**（无需重跑测试）。
> **基线**：`origin/main` → `5bacf2d9`（本 change 分支 `openspec/cpptlm-tlm-unit-v22-evidence-backfill` 自该点切出）。
> **日期**：2026-12-11 · **change**：`openspec/changes/cpptlm-tlm-unit-v22-evidence-backfill/`
> **设计记录**：同目录 `design.md`（拓扑 + 守卫定位 + 变异细节）。

> 📌 **计数口径更正（2026-12-13 · architect · 更正块 + 内联标注，原值保留于文首）**：本包的 `[v22-10]` 计数为 **2 例 / 8 assertions**（原记「3 例 10 assertions」）—— 第 3 例即 **AC-5** 的 `exclude` 顺序载体（`V22-10: group: 命中歧义名且该名在 exclude 列表 ⇒ 仍硬错误`），已于 2026-12-13 随 change `cpptlm-tlm-unit-b7-ambiguity-implementation` 归档**归位**到 **B-7 / V22-21 面**（tag `[b7-ambiguity]` · 新用例名 `B7 T7: group: 命中歧义名且该名在 exclude 列表 ⇒ 仍硬错误（判定在过滤前）` · `test/test_tlm_unit_json_assembly.cc:1641`）⇒ `[v22-10]` 现为 **2 例**（两平面用例）· 联合过滤 `[v22-10],[v22-2],[v22-23]` 现为 **4 例 / 19 assertions**（原记 5 例 21 assertions ⇒ 差值恰为被归位的那 1 例 / 2 assertions）。
> ⚠️ **各条变异判定（M1 / M2 / M2b）的判定对象为两平面用例 ⇒ 未受该归位影响 ⇒ 结论不变**；本次仅更正**用例计数与过滤口径**（下表 §1 / §3 / §4 三处内联标注同此说明）。
> 📌 **§4 的「语义待 architect 裁定」已闭合**：`ADR-X.22` 2026-12-11 SU「裁决二」已裁定 —— `group:` 命中判定 SHALL 在 `exclude` 过滤**之前** ⇒ 「`exclude` 前判定」= **期望**（非缺陷）；该用例的现址见上。

## 0. 一句话结论

| 判据 | 结论 | 等级 | 决定性变异 |
|---|---|---|---|
| **V22-10** | ✅ 两平面各一例，命中各自**实际**承重守卫（Packet `:2019-2023` / 通用 `:2170-2174`） | ✅ 变异反证（两平面**分别**红，互不牵连） | M1 / M2b |
| **V22-2** | ✅ 未准入夹具自证 + 两份拓扑注册结果相同 + 变异仅「未准入+无 params」红 | ✅ 变异反证 | M3 |
| **V22-23** | ✅ parent 链 3 条可观测断言 | ✅ 变异反证（见 §3） | M4 |
| `exclude` 顺序（AC-5） | ✅ 载体已落地；语义**已由 architect 裁定**（2026-12-11 SU「裁决二」= **期望**：命中判定在 `exclude` 过滤**之前**）⇒ 本项已闭合；载体现址 = `[b7-ambiguity]` / B7 T7（📌 见文首） | ✅ 行为取证 | —— |
| NIT-1（AC-6） | main spec `:65` 的 V22-10 契约 SHALL ⇒ 本包 §1 即为**移交证据** | ✅ | —— |

## 1. V22-10 —— 证据命令 / 等级 / 变异记录

**证据命令**：

```bash
./build/bin/cpptlm_tests "[v22-10]"          # **2 例**（📌 计数口径更正见文首：`exclude` 顺序载体已归位到 `[b7-ambiguity]` · B7 T7）
```

**两平面命中守卫**：

| 平面 | 守卫（行号） | 断言的具体文案 | 绑定 case 名 |
|---|---|---|---|
| Packet | `src/core/module_factory.cc:2019-2023`（Step 7c D7b `isBound`） | `TlmUnit Packet 端口已被绑定` + `source=inner-assembly` + `outer.MO -> peer.pkt_in` | `V22-10: 同一 link 同时走 L3 与 L2+外层 ⇒ 硬错误（Packet 平面）` |
| 通用 ChStream | `src/core/module_factory.cc:2170-2174`（Step 7c 暴露端口路径 `isBound`） | `暴露端口连接 'outer.BO -> peer.1' 的端口已被绑定` + `source=inner-assembly` | `V22-10: 同一 link 同时走 L3 与 L2+外层 ⇒ 硬错误（通用 ChStream 平面）` |

**变异记录**：

| 变异 | 改动 | 实测结果 |
|---|---|---|
| **M1** | `:2019` `if (src_pkt->isBound() \|\| dst_pkt->isBound())` → `false && …` | **仅 Packet 平面用例红**（通用平面仍绿）。补充：红线出现在 `:2020` 的具体文案断言上；装配仍失败但改由 `:2252` 的 `s_bind_guard` 兜住（消息为 `TlmUnit on_assembled 失败: outer : PortPair 创建时端口已被绑定（既有绑定 source=outer-exposed）`）⇒ 两道防线各自成立 |
| **M2** | `:1253` B-9（`src_bound \|\| dst_bound`）→ `false && …` | **全绿（2 例 8 assertions passed）**（📌 计数口径更正见文首）⇒ **B-9 对本场景不承重** |
| **M2b** | `:2170` 暴露端口路径 `isBound` → `false && …` | **仅通用平面用例红**：`r.ok` 变 true、stderr **为空** ⇒ 双写静默成功（禁令① 被违反）⇒ 该守卫是唯一防线 |

> ⚠️ **对 AC-1 ② 文本的事实更正**（请 architect 在回填时采用）：改进提案 AC-1 ② 把通用平面的承重守卫写成 `:1250-1262`（B-9），实测**不成立**（M2 全绿）。实际承重 = `:2170-2174`。AC 文本的实质要求「对各自**实际**承重守卫的变异判红且绑定具体 case 名」已满足。

## 2. V22-2 —— 证据 / 变异记录

**证据命令**：

```bash
./build/bin/cpptlm_tests "[v22-2]"
```

**夹具**：`UnadmittedLeafUnit`（只由 `ensure_v22_2_registered()` 做 `registerModule`，⛔ 不调 `register_param_admitted`；⛔ 不进 `ensure_registered()`）。

**反恒真自证**：用例首行 `REQUIRE_FALSE(cpptlm::is_param_admitted("UnadmittedLeafUnit"))` ⇒ 通过（准入表是 function-local static，防进程级污染）。

**结果**：未准入 + 有 `params` 与 未准入 + 无 `params` 两份拓扑 → `"ok/0/pkt_out"` **相等**（`src/core/module_factory.cc:512-517`：未准入且无 `params` ⇒ 跳过 `set_config`；端口由构造期注册）。

**变异 M3**（端口注册从构造函数移入 `set_config`）：

- 未准入 + 无 `params` ⇒ 红（`"ok/0/pkt_out" == "ok/0/no-pkt_out"` 失败）
- 未准入 + 有 `params` ⇒ 绿（`set_config` 被调用）
- 绑定 case 名：`V22-2: 未准入夹具在无 params 拓扑下端口仍存在（变异：注册移入 set_config ⇒ 必红）`

**AC-3（顺序依赖）**：既有 `AC-1: …` 用例开头补 `ensure_registered();` ⇒ `[port-decl]` 单跑全绿。

## 3. V22-23 —— 变异载体

**绑定 case 名**：`V22-23: 变异去掉 set_host ⇒ 父链 / unitName / 层次 reset 必红`

**变异点**：`include/core/sim_module.hh:81` 的 `internal_factory->set_host(this);`

**可观测断言（变异后必红）**：

1. `leaf->get_parent() == shell`
2. `leaf->unitName() == "shell.leaf"`
3. `shell->reset(ResetConfig(hier=true))` ⇒ `leaf->reset_count == 1`

**变异实测（M4）**：把 `include/core/sim_module.hh:81` 的 `internal_factory->set_host(this);` 注释掉 ⇒ 全量重建（广域头，~40 min）⇒ `[v22-23]` **4 条断言全红**：

```
CHECK( leaf->get_parent() == shell )        FAILED: nullptr == 0x...a90
CHECK( shell->get_children().size() == 1 )  FAILED: 0 == 1
CHECK( leaf->unitName() == "shell.leaf" )   FAILED: "leaf" == "shell.leaf"
CHECK( leaf->reset_count == 1 )             FAILED: 0 == 1
```

⇒ 3 条可观测断言**各自独立承重**（断言用 `CHECK` 而非 `REQUIRE` ⇒ 变异后全部执行并逐条报红，证据不因首条失败而截断）。变异已恢复（`git diff --stat -- include/` 为空）。

## 4. `exclude` 顺序载体（AC-5）—— 语义待裁定

**证据命令**：`./build/bin/cpptlm_tests "[b7-ambiguity]"` 的 **`B7 T7`** 用例（`test/test_tlm_unit_json_assembly.cc:1641`）—— 📌 该用例原为 `[v22-10]` 的第 3 例，已于 2026-12-13 **归位**到 B-7 / V22-21 面（计数口径更正见文首）。

**实测**：`ambiguous_names` 判定（`:1073` / `:1096`）**早于** `filterExcluded`（`:1115-1116`）⇒ 歧义名在连接的 `exclude` 列表中也**仍硬错误**（stderr 含 `命中跨层同名实例`）。

**请 architect 裁定**：该语义是**期望**（歧义是结构性错误，不应被局部 `exclude` 掩盖）还是**缺陷**（`exclude` 应先于歧义判定）。本 change 不改语义。

## 5. AC-6 —— SU / 回填请求（登记）

- **请求对象**：architect（`ADR-X.22` V22 判据回填 + `## Status Update`）。
- **请求位置（本文件）**：`.rddf/reviews/cpptlm-tlm-unit-v22-evidence-backfill-handoff.md` · **日期 2026-12-11**。
- **请求内容**：
  1. V22-10 → `[x]`（证据 = §1；两平面各一例 + M1/M2b 分别红）；
  2. V22-2 → `[x]`（证据 = §2；反恒真自证 + M3）；
  3. V22-23 → `[x]`（证据 = §3 + §5 的 M4）；
  4. main spec `:65` 的 V22-10 契约 SHALL ⇒ **本包 §1 为移交证据**（NIT-1 收口）。⚠️ 若 architect 认为该 SHALL 的语义面比 §1 更宽 ⇒ 请提交 SU 请求（本 change 未改 main spec）。
- ⚠️ **本 change 不改判据文本 / Status**（architect 的写集）。

## 5.1 AC-7 实测（tag 覆盖 + 零回归 + 计数）

| 项 | 命令 | 结果 |
|---|---|---|
| ① 计数差值 | `./build/bin/cpptlm_tests --list-tests "[json-assembly]" \| grep "matching test cases"` | **44**（基线 **39**）⇒ 差值 **5** = 新增用例数 ✅ |
| ② tag 显式 | `grep -A1 "^TEST_CASE" test/test_tlm_unit_json_assembly.cc \| grep -c "json-assembly"` | **33**（文件内 `TEST_CASE` 总数；新增 5 例的 tag 行均显式含 `[json-assembly]`） |
| ③ 全绿 | `./build/bin/cpptlm_tests "[json-assembly]"` | **All tests passed（225 assertions in 44 test cases）** |
| ③' 单跑 | `./build/bin/cpptlm_tests "[port-decl]"` | **All tests passed（4 assertions in 2 test cases）**（AC-3 顺序依赖已消除） |
| ④ 既有配置 | 10 份逐份 `./build/bin/cpptlm_sim <cfg> --cycles 1000` | **10/10 rc=0** ✅（清单见下） |

**10 份既有配置（与 v22-closeout handoff §97 同源，⛔ 不另立第二份清单）**：

`configs/dgpu_board_v1.json` · `configs/dgpu_soc_minimal_v1.json` · `configs/dgpu_soc_timing_v1.json` · `configs/example_emitter_nested.json` · `configs/example_simmodule_nested_2level.json` · `configs/example_simmodule_nested_3level_static.json` · `configs/templates/cpu_cluster_2level.json` · `configs/apu_soc_v1.json` · `configs/apu_soc_full.json` · `configs/example_emitter_soc.json` ⇒ 全部 `rc=0`。

> ⚠️ 本 change 未触及 `src/**` / `include/**`（每次变异后均已恢复，`git diff --stat` 为空）⇒ 配置行为与基线**同构**。

## 6. AC-10 —— 变异次数与重建成本

| 变异 | 重建范围 | 成本 |
|---|---|---|
| M1 / M2 / M2b | `src/core/module_factory.cc` + 链接 | 每次 ~2-3 min（增量） |
| M3 | `test/test_tlm_unit_json_assembly.cc` + 链接 | ~1-2 min |
| M4 | `include/core/sim_module.hh`（广域头）⇒ **全量重建 88 个目标** | ~40 min（实测；1 GB 级链接） |
| M2 残留 | `git checkout -- src/core/module_factory.cc` 后再验证 | —— |

**合计 4 次有效变异（M1 / M2b / M3 / M4）+ 1 次无效变异（M2 —— 本身即「B-9 不承重」的证据）**。⚠️ 每次变异后 `git diff --stat -- src/ include/` 均已确认恢复为空。

## 7. 遗留 / 边界

- ⛔ 未改实现；⛔ 未改 main spec；⛔ 未做 V22-21（归 `cpptlm-tlm-unit-b7-ambiguity-candidate-set`）。
- ⚠️ V22-10 的 Packet 平面存在**第二道**防线（`:2252` `s_bind_guard`）⇒ 单点变异（M1）不会让装配成功（只让**文案**变化）⇒ 回填时请按「第一道守卫的具体文案 + 第二道兜底」两层表述。
