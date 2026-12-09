# verify · B-9 Step 6 端口双绑守卫

> **change**: `cpptlm-step6-portpair-double-bind-guard`（已归档：`openspec/changes/archive/2026-12-09-cpptlm-step6-portpair-double-bind-guard/`）
> **判据来源**: `proposal.md` `## Acceptance`（11 条 AC；AC-11 与 AC-2 于 2026-12-09 经 planner 回写机制口径后为最终版）—— 优先级 1（用户本次未另给验收条件）
> **实现锚点**: `3f43b3dd`（实现 commit，直接落在 main；verifier 锚点 = 分支 tip `openspec/<change>` → 同值）
> **判定落盘**: `.rddf/state/verifier/.ac-verdict-cpptlm-step6-portpair-double-bind-guard.json`（schema v2，`verification_state=passed`，`failed_acs=[]`）
> **已用轮次**: 1 / 3（`RDDF_VERIFIER_MAX_LOOPS=3`）

## 1. 判定汇总

11 / 11 AC **pass**，0 fail。

| AC | 主题 | 判定 | 关键证据 |
|---|---|---|---|
| AC-1 | src 端决定性（负例 A + 正控 C/D） | pass | fail-first 红（`failed: !(r.ok)` ×2）→ 加守卫后 `[b9]` 9 assertions / 3 cases 绿 |
| AC-2 | dst 端（**防御性**） | pass | 守卫两端都判（`module_factory.cc:1076-1078`）；实测带标签 dst 路径不可达（PortManager 端口 count=0） |
| AC-3 | 全量零新增报错 | pass | `./test.sh --mode off` rc=0（21 E2E / 0 failed）+ `validate_topology` 97 PASS |
| AC-4 | wildcard 改写防空壳 | pass | wildcard 用例 REQUIRE **7 → 14**；`shared_l1` upstream==4 全 `isBound()`；`group:` 形态保留；未用 `shared_l1.0` |
| AC-5 | 失败形态可机检 | pass | stderr 同时含「端口已被绑定」+ `src` + `dst` + 两端端点全文；`instantiateAll`=false；失败后析构 factory 不崩 |
| AC-6 | 落点/顺序契约 | pass | 守卫在 `if (src_port && dst_port)` 内 / 判否分支内 / `make_unique<PortPair>` 前；失败 `continue` 且不 `insert` / 不 `setDelay` |
| AC-7 | 不误伤 | pass | 两条既有守卫文本各命中 1；`[simmodule][exposed]` 33 assertions / 10 cases 绿 |
| AC-8 | Step 7b 缺口登记 | pass | objective §5 row 7 含 `Step 7b` / `req_out` 文本锚（新增内容未用行号） |
| AC-9 | 依赖登记 | pass | objective 显式声明「json-assembly D3b 先落地 ⇒ B-9 关闭、不另立」 |
| AC-10 | 契约落点（ADDED） | pass | delta 1 Requirement + 2 Scenarios；`openspec validate --strict`=valid；冻结面（`simmodule-nested:91` / `simple_port.hh`）零 diff |
| AC-11 | 破坏面**实测**取证确认 | pass | B9_DIAG 全量 2656 cases：唯一冲突 `shared_l1 -> mem1`；4 个 dotted 配置零触发；探针残留 grep 命中 0 |

## 2. 破坏面实测（AC-11 取证）

**静态普查会误报**：dotted 端口（`xbar.2` / `nic_a.1` / `cpu0_l2cache.l1_0`）在 JSON 里跨 entry 复用同一标签，静态看像双绑；实测它们**不走 Step 6**——ChStream 模块的 dotted 端口由 **Step 7b**（`ch_req_out[src][idx]` / `ch_req_in[dst][idx]`）处理，Step 6 的 `getXxxPort(label)` 返回 null ⇒ 不建 PortPair、不触发守卫。

**诊断探针**（临时，`getenv("B9_DIAG")` 开关，挂在 Step 6 建 pair 前统计两端 `isBound()` 冲突，**不改变任何语义**；跑完即删，`grep -rn 'B9_DIAG' src/ test/ configs/` 命中 0）跑全量 2656 cases：

| 配置 | 静态普查 | **实测** | 结论 |
|---|---|---|---|
| `wildcard_patterns.json` | 同 entry 裸名 src × 2 dst | ✅ `shared_l1 -> mem1` | **真 Step 6 双绑**（本 change 修掉） |
| `example_emitter_soc.json` | 跨 entry 标签 dst `xbar.2/3` | ❌ 零触发 | 走 Step 7b ⇒ **不处置**（不移 `configs/invalid/`、不改生成器） |
| `cep_mesh_e2e.json` | 跨 entry `nic_a.1` src+dst 各 ×2 | ❌ 零触发 | 走 Step 7b ⇒ 不触发 |
| `cep_ssp_e2e.json` | 同上 | ❌ 零触发 | 同上 |
| `library_cpu_demo.json` | 跨 entry `cpu0_l2cache.l1_0/l1_1` | ❌ 零触发 | 同上 |

**成立条件与边界**：`SimObject::getPortManager()` 是 **lazy-create**（`sim_object.hh:244-248`），而 `hasPortManager()` 只看 `port_manager != nullptr`；Step 5 的 `port_creations` 落地条件正是 `hasPortManager()`（`module_factory.cc:868-886`）⇒ ChStream 模块在该时刻 `hasPortManager()==false` ⇒ 带标签端口不落地 ⇒ Step 6 拿不到。⚠️ 该结论对「构造期即建 PortManager 标签端口」的类型**不成立**——当前全仓无此类类型（`addUpstreamPort` / `addDownstreamPort` 调用方仅 `module_factory.cc` 5 处），但若将来出现，dst 端守卫立即变可达 ⇒ 届时须补 dst 端负例（**现状锁定用例**即该护栏：路径改变时转红）。

## 3. 失败项与路由

无（`failed_acs = []`），未触发回环（1/3 轮）。

## 4. 遗留清扫（本次范围）

| 检查 | 结果 |
|---|---|
| TODO / FIXME / 半截实现 | 8 个改动文件命中 0（`module_factory.cc` 的 3 处为**既有** CEP IAG 逻辑；`test_load_new_configs.cc` 的 1 处是 `mkstemp` 模板 `XXXXXX` 误报） |
| 注释掉的代码 | 无 |
| 临时调试日志 | 无（探针 B9_DIAG 已删，残留 grep = 0；临时 dbg 用例已删） |
| 被 skip 的测试 | 无 |
| 未替换的 mock | 无 |
| 临时 fallback 分支 | 无（Step 6 两端守卫是唯一实现点） |
| 空目录 | `openspec/changes/<change>/specs/cpptlm-step6-portpair-double-bind-guard/` 已删 |

## 5. 评审与处置

| 轮次 | 结论 | 处置 |
|---|---|---|
| critic 第 1 轮（plan 档） | **REJECT**（2 BLOCKER：破坏面清单不成立 / `configs/invalid/` 隔离无效） | BLOCKER 1 被**实测推翻**（cep_mesh_e2e 零触发）⇒ scope 收缩为 1 配置 + AC-11 改为取证确认；BLOCKER 2 前提消失（取消 `configs/invalid/` 方案） |
| critic 第 2 轮（plan + build） | **REJECT**（1 BLOCKER：`tasks.md:7` 未同步）+ build 档 APPROVE_WITH_CONDITIONS | BLOCKER 已修（Task 4 改为「破坏面取证」）；SHOULD_FIX 1 用**改代码**闭合（消息两端侧别 ⇒ AC-5 字面可验收，AC-5 文本未动）；SHOULD_FIX 2 部分闭合（design §5 补根因与边界，improvement/proposal 的 AC-2 措辞未同口径 ⇒ 记 backlog）；NITS 3 条全修 |
| 评审预算 | 2 / 2 已用尽 ⇒ 未发起第 3 轮 |

## 6. 遗留项（backlog，非本 change）

1. **improvement / proposal 的 AC-2 措辞未与 design §5 同口径**（缺「当前代码库不可达 + 构造期建 label 端口的类型会令其变可达」的边界）。需 planner 补一句限定语；不影响判定实质（AC-2 已是实测口径）。
2. **Step 7b ChStream 二次绑定**（`ch_req_out[src][idx]` / `ch_resp_out[dst][idx]` 两处 `make_unique<PortPair>` 建前无 `isBound()` 守卫、单端口 `idx=0`）—— 已登记 objective §5 row 7（文本锚 + 关闭条件），**本 change 不修**。
3. `example_emitter_soc` / `cep_*` / `library_cpu_demo` 的「多成员 → 同一带标签端口」在 **Step 7b** 层的静默覆盖可能性，本 change 未取证（不属 Step 6 范围）。

## 7. 环境备注（非 AC 失败，已核实）

- 本 change 为**轻量实施**：实现 commit `3f43b3dd` 直接落在 main（无 worktree、无分支独有提交）⇒ phase3 走 lightweight 路径；分支 `openspec/<change>` 仅作 verifier 锚点（tip=`3f43b3dd`），归档后已删除；`execution_mode_decision` 已如实记入 builder handoff。
- `phase3_archive.sh` 报 `❌ commit_archive_moves: git add failed` —— 同一 gitignore 根因（`openspec/changes/archive/` 被忽略）。已 `git add -f` 补齐并单独提交（`9aa96c34`），与既有归档被跟踪的先例一致。
- 归档后主仓重建通过：`build rc=0` · `[b9]` 绿 · `./test.sh --mode off` rc=0 · `validate_topology` rc=0。
