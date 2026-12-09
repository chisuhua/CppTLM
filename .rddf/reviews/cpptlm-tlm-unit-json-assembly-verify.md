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
testcases=3090  failed=6      新增失败=0   已知例外缺失=0
```

6 个失败**精确匹配**已知环境例外（`openspec/changes/archive/**` 被 `.gitignore` 排除 ⇒ worktree 内读不到）：
`CEP OrderingPoint: S1-7 (β) 裁决登记` · `CEP delta: 每个 capability 的 Scenario 数 == 锚点数` ·
`CEP delta: 锚点点名的仓内文件真实存在` · `CEP delta: 两个 capability 的锚点文件并集覆盖 ≥ 2 个文件` ·
`CEP delta: 锚点点名的 ctest 用例真实存在` · `CEP Stub: 不可验证条款(#1/#4)降级登记且不进 spec`。

⇒ **主仓同 3 组用例全绿**（`[cep][ordering-point]` 76/8 · `[cep][scenario-reconciliation]` 44/4 · `[cep][stub-cache-core]` 224/14）⇒ 环境例外**非本次引入**。

**目标标签**：`[tlm_unit]` 1095/130 · `[simmodule][exposed]` 33/10 · `[chstream]` 190/49 · `[pcie]` 36773/452 · `[axi]` 563/61 · `[poc_ledger]` 172/6 ⇒ **fail=0**；`[cep]` 6 failed（= 已知例外）。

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

- **验收轮次**：1 轮（无失败项 ⇒ 无返工轮）。
- **实施期返工**：3 次（均在本 change 内修正 ⇒ 非跨 change 返工）：
  ① D3(b) 判定点错放在端点展开之后 ⇒ 判据红 ⇒ 移到原始端点串；
  ② B-3/B-7 首版作用域过宽 ⇒ 分别打断 `CC-05 ②`（+1 失败）与 73 个既有用例 ⇒ 收窄；
  ③ AC-14 的两处**测试代码**缺陷（`std::any_of` 跨临时容器的迭代器；exposed dst 指向发起端端口）⇒ 修正判据。
- **已知环境例外**：6 个（**非本次引入**，主仓同 3 组全绿 ⇒ 已证）。

---

## 8. 结论

**14/14 AC PASS**；全量回归零新增失败；冻结面零 diff；遗留清扫干净 ⇒
**`cpptlm-tlm-unit-json-assembly` 的实施与验收完成，可进入归档流程**（归档 = `openspec archive` + delta spec 合并进 `openspec/specs/tlm-unit-assembly-surface/`，属 planner/rdd-builder P3 阶段，**不在本报告范围**）。
