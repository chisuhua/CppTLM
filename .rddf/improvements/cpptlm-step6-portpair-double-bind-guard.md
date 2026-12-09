---
name: cpptlm-step6-portpair-double-bind-guard
priority: P1
phase: phase-1
category: core-impl
type: bugfix
主题: 通用基础架构 (事务/错误/复位/拓扑/metrics) v1.2 治理完成
依赖:
  - ADR-X.23
  - ADR-X.22
  - ADR-X.15
来源: "`ADR-X.23` 2026-12-07 归档验收登记的 F-19 + `ADR-X.22` B-9 + `ADR-X.15` 决策 2b（Step 7c 既有守卫的可比先例）"
生成时间: 2026-12-08
状态: "✅ 已归档（2026-12-09 · rdd-builder P2 实施（commit 3f43b3dd）+ rdd-verifier 11/11 AC PASS + P3 归档 · 归档件 openspec/changes/archive/2026-12-09-cpptlm-step6-portpair-double-bind-guard/ · 验收 .rddf/reviews/cpptlm-step6-portpair-double-bind-guard-verify.md）"
roadmap_ref:
  project_id: 通用基础架构 (事务/错误/复位/拓扑/metrics) v1.2 治理完成
  phase: phase-1
---

# cpptlm-step6-portpair-double-bind-guard

**主题**: 通用基础架构 (事务/错误/复位/拓扑/metrics) v1.2 治理完成

## 架构依据

`PortPair` 构造**无条件** `bind`（`include/core/simple_port.hh:48-53`）⇒ 对同一端口二次绑定会**静默覆盖**既有 `PortPair`（flit 被劫持、零报错）。`SimplePort::isBound()` 已存在（`:38`），`ADR-X.15` 决策 2b 要求「建 pair 前两侧 `isBound()` 硬校验」。

**双绑的精确发生条件（metis 纠正，⛔ 不是「任何 1↔N / N↔1」）**：`PortManager::add{Up,Down}streamPort` **每次调用都新建端口**（`include/core/port_manager.hh:191-226`；label map 仅覆盖写）。Step 6 中 **src default 端口按每个 `src_full` 建一次**（dst 循环外，`:1023-1026`），**dst default 端口按每个 `(src,dst)` 建一次**（dst 循环内，`:1084-1087`）。据此：

| 形态 | 是否双绑 |
|---|---|
| **1 个裸名 src → N dst** | ✅ **src 双绑**（同一 src 端口被 N 个 pair 绑定）—— `wildcard_patterns.json` 的 `shared_l1 → group:mems` 即此 |
| N 个裸名 src → 1 裸名 dst | ❌ 不双绑（每连接新建 dst 端口） |
| **任一「带标签」端口**（`xbar.2` / `x.0` / exposed 内部路径）被 ≥2 次命中 | ✅ 双绑（两端均可能） |
| 同一 `(src,dst)` 原始串重复 | 先建端口、后按 `processed_connections` 去重跳过（孤儿端口，见边界） |

**守卫现状（行号为 C2 落地后口径，**实施前会漂移**，AC 一律用文本锚）**：

| 建 pair 点 | 语义锚 | `isBound()` 守卫 |
|---|---|---|
| **Step 6 通用路径** | `processed_connections.insert` + `make_unique<PortPair>(src_port, dst_port)` | ❌ **无**（B-9 本体） |
| Step 7b ChStream | `ch_req_out[src_name][src_idx]` 两处 `make_unique<PortPair>` | ❌ 无（**独立同型缺口**，见 Out） |
| Step 7c TlmUnit Packet | `TlmUnit Packet 端口已被绑定` 文案 | ✅ 有 |
| Step 7c exposed ChStream | `internal_port->isBound() \|\| peer_stream_port->isBound()` | ✅ 有 |
| PoC | `include/poc/poc_topology.hh` `bind_pair_once` | ✅ 有（PoC 本地） |

**为什么现在重要**：Step 6 是通用 `connections[]` 路径（L1 直连、wildcard/group 展开、default 端口创建）⇒ 1→N 与带标签复用会在此静默双绑；且**当前 `configs/wildcard_patterns.json` 正是 1→N 形态** ⇒ 守卫加上后该配置必先改写。

**契约真源**：`openspec/specs/port-type-system/spec.md`「Connection validation at bind time」（`The ModuleFactory SHALL validate port connections using the compatibility matrix before creating PortPairs`）是更贴切的落点；`simmodule-nested:91` 的 WHEN 限定「暴露端口连接」，**不**把 Step 6 塞进去（会自相矛盾）。

## 范围

- **In Scope**：
  - Step 6 通用路径建 `PortPair` 前，对 **`src_port` 与 `dst_port` 两端**分别 `isBound()` 校验；任一已绑定 ⇒ `fail_hard`（stderr + `connection_failed` + `instantiateAll` 返回 false）。
  - **前置改写** `configs/wildcard_patterns.json`：消除 `shared_l1 → group:mems` 的 1→N src 双绑，保留 `group:` 展开形态，并同批更新 `test/test_load_new_configs.cc` 断言（**不得净减少 REQUIRE**）。
  - **不处置 `configs/example_emitter_soc.json`**（实测证伪：`group:compute → xbar.2`、`group:mem → xbar.3` 走 Step 7b 的 `ch_req_in[idx]`，B-9 的 Step 6 守卫**不触发**；该配置 B-9 后仍合法装配）—— 见 AC-11 取证。
  - 契约 **ADDED requirement**（`port-type-system` 的 bind-time 校验）：两条 scenario。

- **Out Scope**（⛔ 不得混入本 change）：
  - **Step 7b ChStream 二次绑定缺口**（`ch_req_out[src_name][src_idx]` 两处无守卫 + 单端口 `idx=0`）—— 独立同型缺口，**登记进 `.rddf/roadmap/objectives/obj-tlm-unit-assembly.md` 同表（带稳定 ID）**，另立，⛔ 不并入。
  - **json-assembly D3b**（binder tag）—— 若先落地覆盖 Step 6 绑定语义 ⇒ B-9 关闭、不另立。
  - **裸名多连接复用同一 src 仍静默错接**（每次新建端口 ⇒ 不触发守卫）—— 本 change **不解决**，写入「明确不获得」。
  - **自连 `x.0 → x.0`**（两端均未绑定 ⇒ 不拦）—— 登记为 out-of-scope。
  - 不改 `PortPair`/`SimplePort` 的 `bind` 语义；不新增 JSON 字段；不修「孤儿端口」。

## Why

**症状（当前即存在）**：`configs/wildcard_patterns.json` 的 `shared_l1 → group:mems` 展开后，`shared_l1` 的**同一个** default downstream 端口被两个 `PortPair` 依次 `bind` ⇒ 第二次覆盖第一次 ⇒ `mem0` 方向被劫持（`shared_l1.send()` 只到 `mem1`），**零报错**。

**为什么是「静默」**：`PortPair` 构造直接 `bind`，Step 6 未调 `isBound()`。

**目标边界**：本 change 的目标是「消除静默覆盖（1→N 裸 src + 带标签端复用）」；「让 4 CPU 真正共享一个 cache」**不是**目标，本 change 不交付该能力（那是 `json-assembly` / 真实 ChStream 接线的事）。

## What Changes

1. **守卫落点（Step 6）**：在 `if (src_port && dst_port)` 内、`processed_connections.count(conn_key)` 判否的 else 分支中、`port_pairs_.push_back(...)` **之前**，对 `src_port->isBound()` 与 `dst_port->isBound()` **分别**判定。任一 true ⇒ `fail_hard("端口已被绑定，拒绝静默覆盖既有 PortPair（" + <src|dst> + "）: " + src_full + " -> " + dst_full)` + `continue`（不建 pair、不 `setDelay`、**不** `insert` 进 `processed_connections`）。
2. **前置配置改写（`configs/wildcard_patterns.json`）**：推荐形态 —— `group:cpus → shared_l1`（4→1，裸名 dst ⇒ 每连接新建端口 ⇒ 合法）替代原 4 条显式 `cpus_N → shared_l1` + 删除 `shared_l1 → group:mems`（1→N 双绑源）；`mem0/mem1` 可保留为未连接模块或按需清理（builder 定稿）。⛔ **不可**用 `shared_l1.0`/`shared_l1.1` 表达不同下游端口（Step 6 早于 Step 7a mirror，`getDownstreamPort("0")` 为 null ⇒ 只 WARN 丢弃、配置成空壳）。
3. **不误伤既有守卫**：Step 7c 两条分支（文本锚 `TlmUnit Packet 端口已被绑定` / `internal_port->isBound() || peer_stream_port->isBound()`）**不改**；守卫只插 Step 6。
4. **独立缺口登记**：Step 7b 在 objective 同表登记（稳定 ID），不修。
5. **契约**：`openspec/specs/port-type-system/spec.md` ADDED「Step 6 通用路径建 pair 前两侧 `isBound()` 校验 ⇒ 已绑定即硬错误」，两条 scenario（①一端已绑定 ⇒ 报错终止；②同模块不同端口 ⇒ 不误报）。⛔ **不** MODIFIED `simmodule-nested:91`。

## Acceptance

- [ ] **AC-1（⭐ 决定性，src 端；含正控）**：(a) `1 裸 src → N dst`（如 `shared_l1 → group:mems` 形态）⇒ `instantiateAll` **false** + stderr 含守卫文案 + 指明 `src`；(b) **正控**：同模块组、每端口唯一绑定（如 `a.0 → x.0` 与 `a.1 → x.1`，或裸名 N→1）⇒ `instantiateAll` **true**。二者同文件相邻，`INFO` 打印配置，证明失败可归因于双绑。
- [ ] **AC-2（dst 端，防御性）**：守卫对**两端**都判（`src_bound` / `dst_bound` 各自 `isBound()`；评审锚点 = `src/core/module_factory.cc` Step 6 守卫分支）；⚠️ **实测（2026-12-09）**：Step 6 的「带标签 dst 被多次命中」路径在**当前代码库不可达** —— 带标签端口（`x.0` / `xbar.2` / `nic_a.1`）的 PortManager 端口数为 0（不经 Step 6 的 `getUpstreamPort(label)`），走 Step 7b（`ch_req_in[idx]`）/ exposed ⇒ **无独立自动 dst 负例**；**成立条件** = `getPortManager()` 为 lazy-create ⇒ Step 5 apply 时 `hasPortManager()==false` ⇒ `port_creations` 不落地（当前全仓无「构造期即建 PortManager 标签端口」的类型；**若将来出现，该路径将变可达 ⇒ 须补 dst 端负例**，现状锁定用例即该护栏）；dst 端覆盖 = 「两端判代码 + AC-1 负例 A（src 端）+ 正控 C/D」。
- [ ] **AC-3（合法零新增报错，全量）**：`./test.sh --mode off`（含 `[phase6]`/`[chstream]`/`[cep]`/`[dgpu]`/`[simmodule]` + python 配置测试）+ `cmake --build build --target validate_topology` 全绿；⚠️ `test_dgpu_board_shell_full_abi.cc` 的 `nullptr→SUCCEED` 测试**无判别力**，不得作为证据。
- [ ] **AC-4（⭐ 前置改写，可判定，⛔ 防空壳）**：`configs/wildcard_patterns.json` 改写后 ①`group:` 出现在**展开 ≥2** 的连接中（断言目标模块自建端口数 == 展开数）；②展开产生的**每个端口 `isBound()==true`**（证明无 silent drop）；③`test/test_load_new_configs.cc` wildcard 用例 **REQUIRE 条数不减少** 且新增 ≥2 条绑定类断言；④⛔ 靠删连接/放松断言达成绿。
- [ ] **AC-5（失败形态，可机检）**：复用 `test/test_tlm_unit_directional_cycle.cc` 的 `capture_stderr`（`dup/dup2` 版），断言 stderr 同时含 `src` 字面、`dst` 字面、守卫特有子串「端口已被绑定」；断言 `instantiateAll` 返回 false；断言失败后再析构 `factory` 不崩。
- [ ] **AC-6（落点/顺序契约）**：守卫 MUST 位于 `if (src_port && dst_port)` **之内**、`if (dst_hard_fail) continue;` 之后、`processed_connections.count(conn_key)` 判否分支内、`port_pairs_.push_back` 之前；MUST NOT 在 `src_port`/`dst_port` 为 null 时调用 `isBound()`（⛔ 上提到 `if` 之外 = nullptr 解引用）；判否分支 MUST NOT `processed_connections.insert`；失败时 MUST NOT `setDelay`。
- [ ] **AC-7（不误伤）**：diff **不触碰** `TlmUnit Packet 端口已被绑定` 与 `internal_port->isBound() || peer_stream_port->isBound()` 两条既有分支（文本 grep）；`[simmodule][exposed]` 全绿。⚠️ 当前**不存在** exposed 双绑负例测试 ⇒ 本 AC **不**声称「既有负例仍报错」；如需该负例，本 change 新建（或删去该断言）。
- [ ] **AC-8（独立缺口登记，可 grep）**：`.rddf/roadmap/objectives/obj-tlm-unit-assembly.md` 同表新增 Step 7b 缺口行（稳定 ID），文本含 `Step 7b` / `req_out` 二次绑定语义；⛔ 不用行号（实施后漂移）。
- [ ] **AC-9（依赖登记，可 grep）**：文档显式声明「若 `cpptlm-tlm-unit-json-assembly` D3b 先落地并覆盖 Step 6 绑定语义 ⇒ B-9 关闭、不另立」。
- [ ] **AC-10（契约落点，ADDED）**：`openspec/specs/port-type-system/spec.md` 新增（或 change delta ADDED）「bind-time 两侧 `isBound()` 校验 ⇒ 已绑定即硬错误」requirement + 两条 scenario（①一端已绑定 ⇒ 报错终止；②同模块不同端口 ⇒ 不误报）；`openspec validate --strict` 通过；⛔ 不改 `simmodule-nested:91`。
- [ ] **AC-11（破坏面取证确认）**：以**实际装配**取证（诊断探针统计 Step 6 `PortPair` 建前两侧 `isBound()` 冲突）跑全量 `cpptlm_tests`，确认 Step 6 双绑**仅** `configs/wildcard_patterns.json` 一处；`example_emitter_soc` / `cep_mesh_e2e` / `cep_ssp_e2e` / `library_cpu_demo` 走 Step 7b / exposed 内部路径，**不触发** Step 6 守卫（B-9 后仍合法装配）。⛔ 不得仅凭静态 grep 断言破坏面（静态普查会把 Step 7b 的 dotted 端口误报为 Step 6 双绑）。Step 7b 缺口另属 objective §5 row 7，不并入 B-9。

## Capabilities

**新获得**：

- Step 6 通用路径的「1→N 裸 src」与「带标签端复用」从**静默覆盖**变为**装配期硬错误**（与 Step 7c 口径统一）。
- 一份**合法**的 wildcard/group 示例配置（不再 latent 双绑、不再 silent drop）。
- 契约从「Step 7c exposed」补齐到「Step 6 通用路径」（ADDED requirement）。

**明确不获得**（⛔ 不在本 change）：

- **不**修 Step 7b ChStream 二次绑定 / `idx=0`（独立同型缺口，另立）。
- **不**让「裸名多连接复用同一 src」变成错误（每次新建端口 ⇒ 不触发守卫 ⇒ 仍静默错接）。
- **不**拦自连 `x.0 → x.0`。
- **不**提供「4 CPU 真正共享一个 cache」的数据流（只做装配期守卫）。
- **不**实现 binder tag（`json-assembly` D3b）。
- **不**改 `PortPair`/`SimplePort` 绑定语义；**不**新增 JSON 字段。

## Impact

**受影响面（实测口径）**：`src/core/module_factory.cc`（Step 6 两端守卫）· `configs/wildcard_patterns.json`（去 1→N + 保留 group:）· `test/test_load_new_configs.cc`（wildcard/bulk 断言同步 + 正/负控用例）· `.rddf/roadmap/objectives/obj-tlm-unit-assembly.md`（Step 7b 登记行）· `openspec/specs/port-type-system/spec.md`（ADDED requirement）或 change delta。⛔ 不含 `configs/example_emitter_soc.json` / `examples/generate_via_emitter.py`（实测走 Step 7b，B-9 不触发）。

**守卫点覆盖矩阵（design 需落）**：Step 6（本 change）/ Step 7b（缺口，另立）/ Step 7c Packet（已有）/ Step 7c exposed（已有）/ PoC `bind_pair_once`（本地已有）。`CacheTLM::connectBus` / `CrossbarTLM` 构造期 `PortPair` 用的是 `mem_side`/`cpu_side` 等 **构造期端口**，与 Step 6 的 default 端口不重叠（`port_manager.hh` 每次新建）⇒ 不会误报；如将来配置引用这些 label 需重评。

**合法裸名复用配置（⛔ 不得清洗）**：`configs/{ring_8_tlm,hierarchical_2x2_tlm,noc_mesh,cpu_group,base,hierarchy_tree_3level,example_emitter_nested}.json` 大量复用裸名 src/dst，但「每次新建端口」⇒ **不会双绑，不应改动**。按「出现次数」批量清洗会改出真正空配置。

**回滚**：只动 Step 6 一处守卫 + 测试配置 ⇒ 可独立 revert；revert 后 double-bind 恢复静默（既有行为），不影响其它 change 的 CI 绿门。

**风险**：

| # | 风险 | 缓解 |
|:--:|---|---|
| R1 | 加守卫后 `wildcard_patterns.json` 直接红 | AC-3/AC-4 前置改写同批 |
| R2 | 只判 src ⇒ dst 双绑仍静默 | AC-2（dst 端为**防御性**：路径实测不可达，由两端判代码覆盖） |
| R3 | 误改 Step 7b ⇒ 范围膨胀 | AC-8（登记不修） |
| R4 | 双绑当 warning ⇒ 仍静默 | AC-5（fail_hard + false） |
| R5 | 空壳配置蒙混（silent drop） | AC-4（展开数 + isBound 断言 + REQUIRE 不减） |
| R6 | 负例空绿（正控缺失） | AC-1（src 端负例 A + 正控 C/D）；AC-2 无自动负例（路径不可达） |
| R7 | 破坏面被静态 grep 误判（Step 7b 配置误当 Step 6 双绑）⇒ 守卫范围/处置对象错 | AC-11（实测取证） |
| R8 | 守卫插错位置（nullptr 解引用 / 污染去重键） | AC-6（顺序契约） |
| R9 | json-assembly D3b 先落地 ⇒ 重复实现 | AC-9（关闭条件） |

## metis 结论

> metis 1 轮（2026-12-08）· 覆盖：`cpptlm-step6-portpair-double-bind-guard`（单份）。本节为落盘载体。

| # | Finding（摘要） | 处置 |
|:--:|---|---|
| N1 | 真实诉求可能是「关债」而非「修正确语义」 | **采纳**：Why「目标边界」写明目标是「消除静默覆盖」，不交付「4 CPU 共享 cache」能力 |
| N2 | `wildcard_patterns.json` 今天就是「假连接示例」（default 端口非 ChStream adapter 端口） | **采纳**：What Changes §2 定为「pattern 展开演示」定位；改写后断言展开端口数 + 全 `isBound()`，不假装真数据流 |
| N3 | 双绑发生条件写错（「任何 1↔N」不对） | **采纳（P0）**：架构依据改为可判定二分法（1→N 裸 src / 带标签端复用；裸名 N→1 不双绑） |
| N4 | 只判 src 已能防覆盖，判 dst 是捕获另一形态 —— 理由需写明 | **实测修正（2026-12-09）**：AC-2 降级为防御性 —— 带标签 dst 形态走 Step 7b/exposed，Step 6 不可达；代码仍两端都判（Resolver 行为变化时生效） |
| N5 | `fail_hard` 语义未说清（报错后 continue vs 静默 continue；失败后状态） | **采纳**：AC-5（fail_hard + false + 析构不崩）；AC-6（失败分支不 insert/不 setDelay） |
| N6 | AC-4「rc=0 机检」可被空壳配置蒙混（`shared_l1.0` 在 Step 6 不存在 ⇒ silent drop） | **采纳（P0）**：AC-4 重写为展开数 + `isBound()` 断言 + REQUIRE 不减；What Changes §2 明令 `shared_l1.0` 不可行 |
| N7 | AC-3 覆盖范围不足 + dGPU nullptr→SUCCEED 无判别力 | **采纳**：AC-3 扩为 `./test.sh --mode off` + validate_topology + python，并声明 dGPU nullptr 测试无判别力 |
| N8 | AC-6 引用不存在的先例（无 exposed 双绑负例测试） | **采纳**：AC-7 去行号 + 明写「不存在 exposed 双绑负例；本 AC 不声称既有负例仍报错」 |
| N9 | 3 条文档 grep AC 且行号锚点已腐烂（`:1645` vs suggestions `:1568`） | **采纳**：AC-7/AC-8 全部去行号，改文本锚；AC-8 登记进 objective 同表（稳定 ID） |
| N10 | 宣称解决全部，但裸名多 src 复用仍静默 | **采纳**：Capabilities「明确不获得」+3（裸名复用仍静默 / 自连不拦 / group 只能表达展开演示） |
| N11 | 「保留 group:」会制造语义为空的死配置 | **采纳**：What Changes §2 选「4→1 合法展开」形态 + AC-4 断言展开数/绑定数（非空壳） |
| N12 | 契约 AC-9 是万能逃生门；应走 ADDED 且不用 `simmodule-nested:91` | **采纳（P0）**：AC-10 明定 `port-type-system` ADDED requirement + 2 scenario，⛔ 不改 `simmodule-nested:91` |
| N13 | `example_emitter_soc.json` 是第二双绑现场（计划遗漏） | **实测证伪（2026-12-09）**：`xbar.2/3` 走 Step 7b（`ch_req_in[idx]`），B-9 后仍合法；全量诊断仅 wildcard 1 处 Step 6 双绑 ⇒ AC-11 改为取证确认，不处置该配置 |
| N14 | 合法裸名复用配置不得批量清洗 | **采纳**：Impact 列出「⛔ 不得清洗」清单 |
| N15 | 顺序契约缺失（守卫位置 / nullptr / 去重键污染） | **采纳（P0）**：新增 AC-6 顺序契约 |
| N16 | 失败级联 N 次报错、`CacheTLM::connectBus` 潜在交互、`x.0→x.0` 自连 | **采纳**：Impact 写「错误数 = 违规连接数」+ 覆盖矩阵注明 connectBus 不重叠；自连登记 out-of-scope |
