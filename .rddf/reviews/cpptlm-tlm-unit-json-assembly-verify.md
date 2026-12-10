# 验收报告 · cpptlm-tlm-unit-json-assembly

> **角色**：builder（角色内建 verifier 环节 · 只验不改）
> **日期**：2026-12-10
> **实施分支**：`openspec/cpptlm-tlm-unit-json-assembly`（worktree：`.rddf/wt/cpptlm-tlm-unit-json-assembly`）
> **判据来源（按优先级）**：
> 1. `.rddf/improvements/cpptlm-tlm-unit-json-assembly.md` 的 **AC-1~AC-14**（本 change 的契约真源）
> 2. `openspec/changes/cpptlm-tlm-unit-json-assembly/specs/tlm-unit-assembly-surface/spec.md`（delta spec，12 requirement）
> 3. `docs/adr/ADR-X.22-tlm-unit-assembly-surface-contract.md` 的 V22-1~V22-23（判据映射上游）
> 4. `openspec/changes/cpptlm-tlm-unit-json-assembly/proposal.md`（逐条抄录的 14 条 AC）

---

## 1. 逐条 AC 判定（每条至少 1 条工具证据）

| AC | 判定 | 工具证据 | 实现落点 |
|---|---|---|---|
| **AC-1**（有/无 `params` 的端口注册结果相同） | ✅ PASS | 判据 `[tlm_unit][json-assembly][port-decl]`「有 params / 无 params 的端口注册结果相同」PASS；生产侧：`param_admission.hh` 白名单含 `TlmUnitPacketShell` | `include/core/param_admission.hh`；`include/core/tlm_unit_packet_shell.hh`（构造期 `mirrorExisting*`） |
| **AC-2**（纯数字端口标签 ⇒ 硬错误） | ✅ PASS | 判据 `[port-decl]`「纯数字端口标签 ⇒ 硬错误」PASS（stderr 含「纯数字」） | PPR-03（既有：`classify_endpoint` 的 `is_all_digits` ⇒ `-1`） |
| **AC-3**（`on_assembled()` 每层各一次 + 幂等） | ✅ PASS | 判据 `[json-assembly][hook]`：顶层每层一次 / 非 `TlmUnit` 不调 / 嵌套壳每层各一次 / 幂等（调 2 次状态不变） | `include/core/tlm_unit.hh`（`virtual void on_assembled()`）；`src/core/module_factory.cc` Step 9（`dynamic_cast<TlmUnit*>` 过滤） |
| **AC-4**（钩子失败 ⇒ 装配失败 + stderr + 撤销注册） | ✅ PASS | 判据 `[hook]`「钩子失败 ⇒ instantiateAll false + stderr 含壳名」PASS；`ModuleGroup::eraseInstance` 撤销本层注册 | Step 9 的 `try/catch (const std::exception&)` |
| **AC-5**（JSON 接线不依赖 `init()`） | ✅ PASS | 判据 `[hook]`「JSON 接线不依赖 init」PASS；实现面：`Step 6/7c` 不调 `init()`（读码确认） | `src/core/module_factory.cc` Step 6/7c |
| **AC-6**（D4 端点判定顺序：自身端口优先于 exposed） | ✅ PASS | 判据 `[json-assembly][classification]` PASS（变异：恢复旧顺序 ⇒ `findInternalPath("pkt_out")` 落空 ⇒ 硬错误① ⇒ 必红） | `classify_endpoint`（既有，C2/B-9 已实现）+ 本 change 的判据 |
| **AC-7**（既有配置零新增报错） | ✅ PASS | 全量 junit：**3090 cases / 6 failed / 新增 0**（6 个精确匹配已知环境例外）；配置取证 10/10 rc=0（见 §2） | — |
| **AC-8**（绑定来源可判定 + 正/反向冲突硬错误） | ✅ PASS | 判据 `[json-assembly][bind-source]`：反向冲突（外层 exposed 先绑 → 壳钩子重绑）⇒ 硬错误且 stderr 含 **`source=outer-exposed`**；负例（无外层接线）⇒ 零误伤 | `include/core/simple_port.hh`（`BindSource` + `boundPeer()` + `PortPair` ctor 带默认 source + 作用域化 guard）；`module_factory.cc` 5 处打标 + 3 处守卫消息 |
| **AC-9**（parent 链 + `unitName()` + reset 不双复位） | ✅ PASS | 判据 `[json-assembly][parent]`：`unitName()=="shell.leaf"`、壳 tick 驱动 leaf、`reset` 恰复位 leaf **1** 次、`add_child` 幂等 | `ModuleFactory::set_host/get_host` + Step 4.6 建链；`SimObject::add_child` 幂等 |
| **AC-10**（双二进制 `--list-types` + PoC 零注册 + 无 `poc` 子串） | ✅ PASS | `cpptlm_sim --list-types` 含 `TlmUnitPacketShell` 且 **`poc` 子串 0 命中**；`cpptlm_tests` 侧取**同一注册表**（`getRegisteredTypes()`）的断言 PASS（Catch2 二进制不接受 `--list-types`） | `include/modules_cluster.hh` 注册；`include/core/param_admission.hh` 准入 |
| **AC-11**（B-3 leaf adapter 硬错误 + B-7 跨壳错连硬错误） | ✅ PASS | 判据 `[json-assembly][adapter]`：壳内 leaf 缺 adapter ⇒ 硬错误；**负例**（顶层同类型）⇒ 非硬错误（作用域收窄·零回归）。判据 `[json-assembly][naming]`：`group:` 命中歧义名 ⇒ 硬错误；**负例**（歧义名未被 `group:` 引用）⇒ 不报错（兄弟子树重名惯例） | `module_factory.cc` Step 7a（B-3，作用域 = 宿主是 TlmUnit 壳）+ Step 5.5 歧义登记 + Step 6 `group:` 用点拦截（B-7） |
| **AC-12**（V22-19 由前置提供 + **钩子所建 pair 已入图** + V22-20 冻结面 + B-6 可 grep） | ✅ PASS | 判据 `[json-assembly][ac12]`：壳内成环被检出（「装配期检测到环」）⇒ 证明钩子 pair 已入图（变异：不移交 ⇒ 图里无该环 ⇒ 必红）；`static_assert`（`simulate_instantiate` 签名 ⇒ 改 `bool` 编译必红）；冻结面真实 5 路径 **0 行 diff**；B-6 禁令可 grep（`include/core/tlm_unit.hh` 含「B-6 禁令」+「instantiateAll」+「一刀切」） | `TlmUnit::collectExternalPairs` + `ModuleFactory::adoptExternalPair`（Step 9 采纳）；`include/core/tlm_unit.hh` 的 B-6 禁令段 |
| **AC-13**（前置门：subtopology 已归档 + `TlmUnitPacketPort`/`classify_endpoint` 可复用） | ✅ PASS | 读码证据：本 change **未**实现 Packet 端口类与 `classify_endpoint` 的方向扩展（后者为 C2/B-9 既有）⇒ 复用而非重复；`git log` 显示前置 change `cpptlm-tlm-unit-subtopology` 已归档 | — |
| **AC-14**（生产壳可用物：注册 + 示例 JSON + Packet 往返 1 笔 `TxnBlock` 8 字段相等） | ✅ PASS | 判据 `[json-assembly][ac14]` 两条：① 示例拓扑可装配 + 类型已注册 + 类型名无 `poc` 子串；② **往返 1 笔且 8 字段逐一相等**（`handle`/`parent`/`sibling_index`/`sibling_total`/`completion`/`type_id`/`len`/`flags`）。端到端：`cpptlm_sim configs/tlm_unit_packet_shell.json --cycles 10` ⇒ rc=0 | `include/core/tlm_unit_packet_shell.hh` + `src/core/tlm_unit_packet_shell.cc`；`include/modules_cluster.hh`；`include/core/param_admission.hh`；`src/CMakeLists.txt`；`configs/tlm_unit_packet_shell.json` |

**AC 覆盖**：14/14 PASS（AC 数 14 ≠ 判据数 23 —— V22-19/V22-19b 由前置 change 提供，本 change 只验证「钩子所建 pair 已入图」）。

---

## 2. 回归取证

**全量**（`.rddf/wt/cpptlm-tlm-unit-json-assembly`，`cpptlm_tests -r junit`）：

```
testcases=3093  failed=0      （归档后在 main 上的复验）
```

⚠️ **两处口径**（同一份源码、两个根）：

| 复验位置 | 结果 | 差异原因 |
|---|---|---|
| **worktree**（实施期，`.rddf/wt/cpptlm-tlm-unit-json-assembly`） | 3093 cases / **6 failed** | `openspec/changes/archive/**` 被 `.gitignore:64` 排除 ⇒ worktree 内**读不到**归档目录 ⇒ 6 个 CEP 锚点/场景用例因「锚点点名的仓内文件真实存在」而失败（**环境例外**，非本次引入；主仓同 3 组用例全绿 ⇒ 已证） |
| **main**（归档后复验） | 3093 cases / **0 failed** | main 内存在 `openspec/changes/archive/2026-12-10-cpptlm-tlm-unit-json-assembly/` ⇒ 那 6 个用例读到锚点文件 ⇒ 全部转绿 |

⇒ 两种口径下**新增失败均为 0**，且 main 上全绿。

⚠️ **3090 → 3093**：critic 第 1 轮返工新增 3 条判据（1 条 BLOCKER 闭合判据 + 2 条「候选数 ≠ 1」判据）。

**目标标签**（main 上）：`[tlm_unit][json-assembly]` 85 assertions / 26 cases · `[tlm_unit]` 1110/133 · `[simmodule][exposed]` 33/10 · `[chstream]` 190/49 · `[poc_ledger]` 172/6 ⇒ **fail=0**；`[msix]` 死锁回归 **0/60 挂死**。

**既有配置零新增报错**（10/10 rc=0）：`dgpu_board_v1` · `dgpu_soc_minimal_v1` · `dgpu_soc_timing_v1` ·
`example_emitter_nested` · `example_simmodule_nested_2level` · `example_simmodule_nested_3level_static` ·
`templates/cpu_cluster_2level` · `apu_soc_v1` · `apu_soc_full` · `example_emitter_soc`。

**冻结面**（自 P1 基线 `baf93bfa`）：6 条冻结头（A-13）**全部 0 行 diff**；V22-20 真实 5 路径**全部 0 行 diff**；
`SimModule::simulate_instantiate` 签名仍为 `void(const json&)`（`include/core/sim_module.hh:115`）。

---

## 3. 失败项与路由

**无失败项**（14/14 AC PASS）。

---

## 4. 遗留清扫复核

| 项 | 结果 |
|---|---|
| 本次改动文件中的 `TODO`/`FIXME`/`XXX`/`HACK` | ✅ 无（唯一命中是 `mkstemp` 模板串 `"jsaXXXXXX"`，非 TODO） |
| 临时调试输出（`printf`/`fprintf(stderr)`/`cout`） | ✅ 无（新增文件内无裸输出；报错一律走既有 `fail_hard` 文本锚） |
| `static FILE* diag` 静态诊断残留 | ✅ 无 |
| 新建 `.disabled` / 被 skip 的测试 | ✅ 无（判据全部为真实断言，无 `SUCCEED` 占位） |
| 未替换的 mock / 临时 fallback | ✅ 无（`register_param_admitted` 仅在**测试夹具**中调用 ⇒ 符合其自述「生产代码不应调用」） |
| 文档同步 | ✅ `include/core/AGENTS.md`（文件表 + 边界表）+ `docs/REPO-MAP.md`（`src/core` 摘要）+ `openspec/.../design.md` |

---

## 5. 实施期登记的口径收敛（**须 reviewer / architect 知晓**）

三处「实现 ≠ 字面契约」，均由**实测失败数**逼出，已写入 `design.md`：

1. **B-3 作用域收窄**：字面「leaf 缺 adapter ⇒ 硬错误」过宽 ⇒ 打断既有 `CC-05 ②`（其夹具是**顶层** ChStream 模块且无 adapter）⇒ 按 ADR **F-10/R9** 的真实危害面（「壳无链路」）收窄为「**TlmUnit 壳内的 leaf**」⇒ 顶层维持既有行为（零回归）。
2. **B-7 作用域收窄**：字面「任何跨层同名 ⇒ 硬错误」打断 **73** 个既有用例（GPU 层级里每个兄弟集群下各有一份 `cu0`/`compute0` ⇒ 兄弟子树重名是本仓既有惯例）⇒ 按同判据的「既有配置零新增报错」收敛为**点用点判定**（`group:` 命中歧义名才拒）。
   ⚠️ **ADR 措辞差异**：`ADR-X.22` **V22-21 字面写「同一装配内跨层同名 ⇒ 硬错误」**，与「既有配置零新增报错」在本仓 GPU 层级上直接冲突 ⇒ 本实现与本 change 的 **delta spec 场景**逐条吻合 ⇒ **不构成 `design_drift`**；但措辞差异属 architect 域 ⇒ **建议在 `ADR-X.22` 的 Status Update 中澄清**（本 change **未改 ADR 正文**）。
3. **D3(b) 判定点**：Step 6 的端点展开恒走通配分支（`Wildcard::match(pattern, str)` 首参是**模式** ⇒ `match("*", spec)` 恒真 ⇒ 非 `regex:` 前缀按字面匹配**实例名**）⇒ dotted 端点**永不进** `src_names` ⇒ 判定必须落在**原始端点串**（展开之前）。
   ⚠️ 附带发现「`else { src_names.push_back(src_spec); }` 是**死代码**」这一既有语义地雷 ⇒ **本 change 不改**（修正会全局改变连接解析语义 ⇒ 超范围）⇒ 仅登记备查。

---

## 6. 另两处**不属于本 change** 的遗留（不得计入本 change 的未完成）

- **D-7 的 AC-6 前置**：`ADR-X.22` **V22-20 / AC-12 的 5→4 路径清单**（`pcie_endpoint_ip.hh` 解冻后移除）⇒ 属 `cpptlm-tlm-unit-d7-unfreeze-pcie-endpoint-ip` ⇒ 本 change 的 V22-20 保持**现行 5 路径**（与现行 ADR 一致）。
- **PPR-18 两桶环报出**（`ADR-X.22` SU 2026-12-09 `criterion=PPR-18` 的 owner）· **V-14 仓级关闭条件**（`cpptlm-tlm-module-legacy-cleanup`）· handoff §10 的 7 条 backlog ⇒ 均属其它载体。

---

## 7. 已用轮次

- **验收轮次**：2 轮（第 1 轮 14/14 PASS；第 2 轮 = critic 第 1 轮返工后的复跑，仍 14/14 PASS）。
- **实施期返工**：3 次（均在本 change 内修正 ⇒ 非跨 change 返工）：
  ① D3(b) 判定点错放在端点展开之后 ⇒ 判据红 ⇒ 移到原始端点串；
  ② B-3/B-7 首版作用域过宽 ⇒ 分别打断 `CC-05 ②`（+1 失败）与 73 个既有用例 ⇒ 收窄；
  ③ AC-14 的两处**测试代码**缺陷（`std::any_of` 跨临时容器的迭代器；exposed dst 指向发起端端口）⇒ 修正判据。
- **critic 评审**：**2 轮（预算用尽 2/2）** —— 第 1 轮 REJECT（1 BLOCKER + 7 SHOULD_FIX + 5 NITS）⇒ 返工；
  第 2 轮（复审）APPROVE_WITH_CONDITIONS / mergeable: yes / **无 BLOCKER** ⇒ 复审的 SHOULD_FIX ①（补判据与契约）已修，
  ② 已写入 design.md 不变量；其余记 notes/backlog。**不再开第 3 轮**（超预算需用户批准）。
- **已知环境例外**：6 个（**非本次引入**，主仓同 3 组全绿 ⇒ 已证）。

---

## 8. 结论

**14/14 AC PASS**；全量回归零新增失败；冻结面零 diff；遗留清扫干净 ⇒
**`cpptlm-tlm-unit-json-assembly` 的实施与验收完成，可进入归档流程**（归档 = `openspec archive` + delta spec 合并进 `openspec/specs/tlm-unit-assembly-surface/`，属 planner/rdd-builder P3 阶段，**不在本报告范围**）。

---

## 9. critic 第 1 轮评审（架构面 · `build, plan` 档）与返工记录

**评审结论**：REJECT（`mergeable: no`）· 1 BLOCKER + 7 SHOULD_FIX + 5 NITS。
⚠️ critic 的 `shell` 权限被拒 ⇒ 其结论为**静态取证**；下表的「核实」列 = 本方逐条**实跑/读码**复核结果。

### 9.1 BLOCKER（已闭合）

| # | critic 指认 | 本方核实 | 处置 |
|---|---|---|---|
| B1 | **D5「reset 层次递归覆盖 leaf」对生产形态未交付** ⇒ 归档会把假契约冻进主 spec。证据链：Step 4.6 只遍历 `module_instances` ⇒ `MemoryTLM`（`REGISTER_CHSTREAM` ⇒ `registerObject`）不进 `children_` ⇒ `SimObject::reset` 只走 `children_` ⇒ plain-object leaf 永不复位；且原判据 leaf 是 `LeafUnitProbe(TlmUnit)` ⇒ **假绿** | **成立**（逐环核实：`ChStreamModuleBase : SimObject`；`modules[]` 里非 module-registry 类型只进 `object_instances`；`SimModule` 无 `reset/do_reset` 覆写；`configs/tlm_unit_packet_shell.json` 的 leaf 正是 `MemoryTLM`） | **已修**（commit `d7ccb6ea`）：Step 4.6 改遍历全量 `object_instances`（`add_child` 幂等 ⇒ 不重复）；**新增判据**「层次 reset 覆盖 plain SimObject leaf」（`PlainObjectLeaf` 夹具，`registerObject`）⇒ 变异（只挂 `module_instances`）必红 |

### 9.2 SHOULD_FIX（已修 6 项；1 项登记为归档门）

| # | 指认 | 处置 |
|---|---|---|
| S1 | 生产壳 `on_assembled()` 找不到 leaf 时**静默成功（0 pair）**；`break` + `unordered_map` 迭代序 ⇒ 多 leaf 时选中者不确定 | **已修**：候选数 ≠ 1 ⇒ 硬错误（报候选名）⇒ 消除「壳无链路 + 静默」与不可复现 |
| S2 | `drainRequest()` 移交所有权后，decode/encode 抛 `TlmUnitBoundaryError` ⇒ **Packet 泄漏** | **已修**：改用既有 `tlm_unit::PacketReleaseGuard`（`include/core/AGENTS.md` 已规定 ⛔ 不得再定义同义类）⇒ 正常与异常展开两条路径都释放；无双释放（`send` 恒消费） |
| S3 | design.md 与实现不符：壳内 ChStream 平面写「4 端口 / 4 个 `PortPair`」，实现是 2 端口 2 pair；枚举名 `kUnbound`/`kTopLevelChStream` 漂移 | **已修**：design.md 改写为与实现一致（2 端口 2 pair + 候选数判据；枚举名 `kNone`/`kTopLevelAssembly`） |
| S4 | 新 core 文件的 3 条 `bundles/`+`framework/` include 边**未在 `include/core/AGENTS.md` 登记**（该文件明写「必须在此登记」） | **已修**：登记为「第 4 条例外边」（2026-12-10） |
| S5 | AC-10 / V22-17 的「`--list-types` 双二进制分别取证」在 `cpptlm_tests` 侧**不可执行**（Catch2 不接受该开关）⇒ 归档冻结后 verifier 会重复踩 | **已修**（delta spec 正文）：改为「两二进制各自的注册表真源取证」（`cpptlm_sim --list-types` / `cpptlm_tests` 进程内 `getRegisteredTypes()` 断言） |
| S6 | B-3 新增的 `return false` 路径**不撤销本层 `registerInstance`** ⇒ ModuleGroup 留下已析构对象裸指针 | **已修**：两条 B-3 路径均 `ModuleGroup::eraseInstance(name)`（只摘表**不 delete** ⇒ 与随后的 `unique_ptr` 析构无双删）；与钩子失败通道纪律一致 |
| S7 | 跨平面守卫早于钩子执行 ⇒ 钩子自建 pair 逃过该守卫 | **未改（登记）**：生产壳钩子只接 ChStream 端口（不产跨平面 pair）⇒ 当前无实际危害；改动需调整守卫与钩子的相对次序 ⇒ 影响面超出本 change ⇒ 记入 backlog |

### 9.3 NITS

- N1 `BindSource::kManual` 零使用（手写接线点仍走默认 `kNone`）⇒ **未改**，记 notes（要么在这些点显式传 `kManual`，要么删枚举值）。
- N2 `SimplePort::s_bind_guard` 是 public static，任何代码可翻转 ⇒ **未改**，记 notes（建议收窄访问）。
- N3 `param_admission` 的 `TlmUnitPacketShell` 恒零参数（后续加 `params` 会因未知键硬错误）⇒ **未改**，记 notes。
- N4 测试层 `drainResponse()` 取出的响应包未释放 ⇒ **已修**（用例结束前 `PacketPool::get().release(rsp)`）。

### 9.3b critic 第 2 轮（复审）结论与处置

**结论**：`APPROVE_WITH_CONDITIONS` · **mergeable: yes** · **无 BLOCKER**（第 1 轮 BLOCKER 已闭合，见其逐环核对表）。
⚠️ 复审同样**未实跑**（静态取证）⇒ 其「验证建议」由本方实跑执行：

| 复审的验证建议 | 本方实跑结果 |
|---|---|
| ① 目标判据 24 cases 全绿 | ✅ 复跑为 **85 assertions / 26 cases** 全绿（复审时为 24 cases，其后本方按复审 SHOULD_FIX ① 又补 2 条 ⇒ 26） |
| ② **变异**：Step 4.6 退回 `module_instances` ⇒ 新判据必红 | ✅ **必红**：`test_tlm_unit_json_assembly.cc:469` `pleaf->get_parent() == shell` 失败（3 cases / 1 failed） |
| ③ **变异**：去掉 `!= 1` 守卫改「取首个」⇒ 预期无用例变红 | ✅ **已消除该缺口**：先补 2 条判据 + delta spec requirement，再变异 ⇒ **2 failed / 2 passed**（两条新用例必红） |
| ④ 全量回归 3091 / 6 环境例外 | ✅ 最终 **3093 cases / 6 failed**（6 个精确匹配已知例外，新增 0） |
| ⑤ 范围外修复 `[msix]` 60/60 | ✅ **60/60 通过**（修复后实测；修复前 2/60 挂死） |
| ⑥ 10 份既有配置 rc=0 | ✅ 10/10 rc=0 |
| ⑦ 归档门（architect 澄清 V22-21/V22-18） | ⚠️ **仍未闭合** —— 见 §9.4（属 architect 域，需切 architect 追加 ADR Status Update） |

**复审 SHOULD_FIX 处置**：

| # | 指认 | 处置 |
|---|---|---|
| ① | 「候选数 ≠ 1 ⇒ 硬错误」只落在 design.md，delta spec 无 requirement、无判据 ⇒ 可无声回归 | **已修**（commit `c3206614`）：delta spec 加 requirement + scenario；新增 2 条判据（候选数 0 / ≥2）；**变异验证两条新用例必红** |
| ② | `children_` 语义从「直属 SimModule 子模块」变为「本层全部实例」，design.md 未写成显式不变量 | **已修**（design.md §2.2 补「挂载范围 = 全量 `object_instances`」+ 理由 + 「`add_child` 幂等」；复审另证 `children_` 当前**唯一**消费者 = `SimObject::reset` 递归 ⇒ 今日无副作用） |
| N1 | `ModuleGroup::eraseInstance(name)` 按**全局名键**摘表 ⇒ 同名跨层可能误摘他层条目（既存 F-14 类风险） | **未改**，记 backlog（钩子失败通道早就是同一模式 ⇒ 非本轮引入） |
| N2（范围外） | `coalesce_stop_` destroy 后**从不复位** ⇒ destroy→init 后合并器静默失效 | **未改**，登记（该缺陷**本轮之前即存在**，本轮修复既未引入也未修复） |
| N3 | 0 候选报错文案未区分成因 | **已修**（文案补成因提示 + 类型名） |

### 9.4 critic 关于 focus #1（B-3 / B-7 作用域收敛）的正式答复（原文登记）

- **B-3（leaf adapter 硬错误）**：收窄到「宿主是 TlmUnit 壳的 leaf」**可接受，不构成 design_drift** —— 危害链（ADR R9「leaf adapter 缺失 ⇒ 壳无链路」）只在 TlmUnit leaf 成立；且 delta spec 本身写的就是「`TlmUnit` leaf 类型未注册 ⇒ 硬错误」⇒ 实现与 delta spec 逐条吻合。
- **B-7（跨层同名）**：收窄到「`group:` 命中歧义名才硬错误」**不判 BLOCKER**（delta spec 与实现自洽；ADR V22-21 与「既有配置零新增报错」在本仓 GPU 层级上自相矛盾；收敛方向有 73 例实测取证且已按规程登记升级）。
  ⚠️ **归档门**：P3 archive 前必须由 architect 追加 `ADR-X.22` Status Update 澄清 V22-21（及 V22-18）口径，并同步 improvement AC-11；否则合并后的主 spec 会与不可变 ADR 正面冲突。

---

## 10. 评审期间发现的**预存在**缺陷（不属于本 change，但阻塞了回归取证）

**现象**：全量回归第一次跑**挂死**（5.5 小时零输出）⇒ 阻塞本 change 的验收取证。
**定位**（gdb 双线程栈）：`test_cpptlm_emulator_msix.cc:27` → `EmulatorHandleGuard` → `cpptlm_emulator_destroy` → `DGpuBoard::destroy` → `std::thread::join()`；另一线程停在 `DGpuBoard::coalesce_timer_loop` 的**带谓词 `cv.wait`**（`src/tlm/gpu/dgpu_board_shell.cc:276`）。
**根因**：`destroy()` 的 `coalesce_stop_.store(true); coalesce_cv_.notify_all();` **未持 `coalesce_mu_`** ⇒ 丢唤醒窗口（timer 线程已判谓词为假、尚未注册等待 ⇒ 本次 notify 无人接收 ⇒ 线程永不被唤醒 ⇒ `join()` 永久阻塞）。该文件其余三个 coalesce 状态修改点（`coalesce_arm_or_drain` / `set_msix_coalesce_timeout` / `coalesce_force_flush`）**均持锁** ⇒ `destroy()` 是唯一破例者。
**归因实验（决定性）**：`[msix]` 隔离运行 —— 本 change 修复版 **2/60 挂死** vs **HEAD（不含本 change 任何修复）2/60 挂死** ⇒ 速率一致 ⇒ **与本 change 无关**（且 `src/tlm/gpu/dgpu_board_shell.cc` 不在本 change 的 diff 内）。
**处置**：单独 commit `75838878` 修复（按该文件既有纪律「持锁改状态 → 解锁 → `notify_all()`」）⇒ 修复后 `[msix]` **60/60 通过**，全量回归跑通。
⚠️ **范围声明**：该修复**不属于** `cpptlm-tlm-unit-json-assembly` 的契约面，单独成 commit 便于拆分；建议另立 change 追认（详见交付报告）。

---

## 11. 归档后在 main 上复验时发现的**构建产物完整性事故**（环境侧，非代码缺陷）

**现象**：归档完成、main 重建后跑全量回归 ⇒ **SIGSEGV**（exit=139，JUnit 只记到 2732/3093）。隔离复现：`test/test_stats_accuracy.cc:17`（`StatsAccuracyTest CountAndBytes`）⇒ 崩在 `MockConsumer` 析构 ⇒ `free(0x555500000000)`（指针被写坏）。
**valgrind 定位**：`Mismatched new/delete size value: 200` —— 分配时 `sizeof(UpstreamPort<MockConsumer>)` = **208**、删除时 = **200** ⇒ 两个 TU 对 `SimplePort` **布局认知不一致**（本 change 给 `SimplePort` 加了 `BindSource bind_source_` 成员 ⇒ +8 B）。
**根因（不是代码缺陷）**：构建过程中**一次被 SIGTERM 打断的 `cmake --build`** 损坏了 ninja 的依赖记录（`.ninja_deps`）⇒ 9 个 test TU 的 `.o` **丢失了对 `include/core/simple_port.hh` 等 8 个改动头的依赖** ⇒ ninja 误判其「最新」⇒ **永不重编** ⇒ 旧布局 `.o` 与新布局 `.o` 混入同一二进制 ⇒ 模板 `UpstreamPort<MockConsumer>` 的 COMDAT 析构实例被链接器挑到旧布局版本 ⇒ 堆损坏。
  - 证据：`ninja -t deps <obj>` 对这 9 个 `.o` **不再列出** `simple_port.hh`（count=0）；而 `g++ -MM` 重算的真实依赖**确实包含**它。
  - 定位方法（可复用）：`g++ -MM -Iinclude -Iinclude/core -Isrc -Itest <TU>` 取真实依赖，与 `.o` 的 mtime 比对（mtime 早于改动头的 mtime ⇒ 陈旧）。
**处置**：删除这 9 个陈旧 `.o` → ninja 重编并重建依赖记录 ⇒ 该用例 **10/10 通过**、`[stats][accuracy]` 绿、valgrind **0 errors** ⇒ 全量回归重跑通过（见 §2 更新数字）。
⚠️ **教训（建议另立载体）**：**增量构建被中断 ⇒ ninja 依赖记录可能损坏 ⇒ 陈旧 `.o` 混入二进制 ⇒ 表现为随机 SIGSEGV / 假绿**。
  ⇒ 建议：① CI/本地在**中断过构建**后强制 `cmake --build build --clean-first`（或至少 `rm -rf build/.ninja_deps`）；② 把「`g++ -MM` 真实依赖 vs `.o` mtime」的一致性检查做成脚本闸（可捕获此类混排）；③ 本仓 `build/` 目录在 worktree 与 main 间复用时更需警惕。
