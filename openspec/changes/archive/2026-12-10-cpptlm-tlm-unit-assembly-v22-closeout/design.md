# Design — cpptlm-tlm-unit-assembly-v22-closeout

> **状态**：P2 实施中（本文件由执行该 change 的 agent 撰写；`rdd-builder` P1 只补 `tasks.md`，不生成本文件）。
> **范围**：本 change **零实现改动** —— 只补「契约文本 + 测试 + 交接工件」。
> **判据真源**：`docs/adr/ADR-X.22-tlm-unit-assembly-surface-contract.md`（V22-1~23）+ 2026-12-10 `## Status Update`（V22-18 / V22-21 作用域澄清）+ `.rddf/reviews/ADR-X.22-V22-evidence-audit.md`。

---

## 1. 立项前 spike（improvement §立项前 spike，两项）

### 1.1 Spike 1 —— `instantiateAll` 二次调用安全性

**结论**：**不支持**在同一 factory 上二次调用 ⇒ 「重跑」必须用**新 factory**。

**证据**：

| 位置 | 事实 |
|---|---|
| `include/core/sim_module.hh:115` `SimModule::simulate_instantiate` | 幂等守卫 `already_instantiated()`（已 populate **且**上次成功 ⇒ 短路）；⚠️ 失败路径下 `internal_factory` 可能**部分填充**且**不做回滚** ⇒ 仅看「已 populate」会把「失败」误判为「已完成」⇒ 后续重试被静默吞掉 |
| `src/core/module_factory.cc:422` Step 2 | 实例由 `object_instances` / `module_instances` 持有；二次调用会在同名上**覆盖**映射（`module_instances[name] = new_module.get()`） |
| `src/core/module_factory.cc:131-139` `~ModuleFactory` | 析构逐名 `ModuleGroup::eraseInstance` + `clearAllGroups()` ⇒ **每轮装配都清空注册表** ⇒ 「重跑成功」不能证明被测的 `eraseInstance` 生效 |

**对 AC-3 的影响** ⇒ 「重跑成功」证据强度**弱**（注册表已被上一轮 `~ModuleFactory`（`:131-139` 逐名清名）清空 ⇒ 与被测 `eraseInstance` 无直接因果）⇒ **真正的撤销证据 = factory 存活期内的注册表断言**（新 harness 变体 `run_factory_live`）。

> ⚠️ **2026-12-10 critic 更正（S5）**：上面「析构清名 ⇒ 事后断言恒真」的推理**不成立** —— `instances = std::move(object_instances)` 在 **`src/core/module_factory.cc:2330`**（Step 9 之后），而钩子失败在 `:2273` **提前 return false** ⇒ 失败路径上 `instances` **从未被填充** ⇒ `~ModuleFactory` 的逐名清名循环**遍历空表** ⇒ 失败 factory 的析构**不清任何名**。
> ⇒ 正确表述：**事后断言同样有判别力**（`eraseInstance` 缺失 ⇒ `boom_unit` 在失败后仍留在注册表）；存活期取样是**更早、更直接**的观察点（不依赖析构行为）⇒ 本用例**仍取存活期**（更稳），但**不得**再声称「事后断言恒真/假绿」。
> ⇒ ⛔ improvement AC-3 里「若因 `run_factory` 析构清名导致变异不红 ⇒ 说明用例仍恒真」的**前提有误**（析构在失败路径不清名）⇒ 登记为偏差 **B6**（见 §3）。

### 1.2 Spike 2 —— V22-14 正向 ≥2 层拓扑可达性

**结论**：**可达**，但拓扑有两个非显然约束。

| 约束 | 结论 | 依据 |
|---|---|---|
| **层数** | 单层**不可达** ⇒ 必须 **≥2 层** | 1 层时外层 factory 的 Step 7c 早于 Step 9（钩子）⇒ 钩子尚未绑定 ⇒ 走不到 `isBound()` 守卫；≥2 层时**内层** factory 的 Step 9 在**外层** Step 4.5（`src/core/module_factory.cc:599`）内完成 ⇒ 钩子先绑 ⇒ 外层 Step 7c 见已绑定 |
| **方向** | exposed 端点必须放 **dst 侧**（`peer.pkt_out → mid.E`） | `tlm_pkt_port`（`src/core/module_factory.cc:1979`）对 `kind==1` 按 `want_master` 分流：`src` 侧走 `getInternalOutputPort`（下游/master）、`dst` 侧走 `getInternalInputPort`（上游/slave）。壳的 `pkt_in` 是**上游**端口 ⇒ 放 src 侧时解析为 `nullptr` ⇒ **先被「跨平面连接被拒」短路**（`:2010-2014`）⇒ 到不了 `isBound()` 守卫 |
| **深度** | exposed 内部路径深度须 = **1**（`shell.pkt_in`） | `depth_of` + 单层上限硬错误（`src/core/module_factory.cc:1969`，`depth > 1` ⇒ 硬错误） |

**采用的拓扑**（`test/test_tlm_unit_json_assembly.cc::v22_14_forward_topology`）：

```
top
├── mid      (PktShellUnit)  inputs: [{internal: "shell.pkt_in", external: "E"}]
│   └── shell (PktShellUnit)  ← 其 on_assembled() 把 leaf.pkt_out 内接到 shell.pkt_in
│       └── leaf (PktLeafUnit)
└── peer     (PktLeafUnit)   ← 顶层发起端

connections: [{ "src": "peer.pkt_out", "dst": "mid.E" }]
```

**错误消息链**：`mid.E` 解析为 exposed（kind 1）→ `shell.pkt_in`（`TlmUnitPacketPortTarget`）已被**内层壳钩子**绑定（`BindSource::kShellHook`）⇒ `src/core/module_factory.cc:2019` 的 `isBound()` 守卫命中 ⇒ `fail_hard` ⇒ stderr 含 `source=shell-hook`（`describe_bind`，`:786`）。

### 1.3 变异检验结论 —— 正/向由**两道互补防线**各自兜住（⚠️ 修正 AC-4 的 mutation 声明）

三次变异（均在主仓做，事后**全部恢复**，`git diff src/` 为空）：

| # | 变异 | 期望（improvement AC-4 的声明） | **实测** | 结论 |
|:--:|---|---|---|---|
| M1 | 删 `src/core/module_factory.cc:2271` 的 `ModuleGroup::eraseInstance(name);` | V22-7 必红 | ✅ **红**（存活期快照仍含 `boom_unit`）⇒ V22-7 判据有判别力（非恒真） | 与 AC 一致 |
| M2 | 删 `src/core/module_factory.cc:2021` 的 `isBound()` 守卫 | **正/反两用例同时红** | ⚠️ **仅正向红**；反向用例仍绿 | **AC 声明不成立** —— 反向由**另一道**防线兜住 |
| M3 | 关掉 `src/core/module_factory.cc:2252` 的 `SimplePort::s_bind_guard = true;`（⇒ PortPair ctor 的作用域化守卫失效，`include/core/simple_port.hh:101`） | — | ✅ **仅反向红**；正向用例仍绿 | 两道防线**互补** |

**机制归因（实测 + 读码）**：

| 冲突方向 | 触发时序 | 兜住它的机制 | 落点 |
|---|---|---|---|
| **正向**：壳钩子**先绑** → 外层再引用同一端口 | 内层 Step 9（钩子）先于外层 Step 7c | 外层建 pair 前的 `isBound()` 守卫 | `src/core/module_factory.cc:2021`（Step 7c · D7b 分支） |
| **反向**：外层 exposed **先绑** → 壳钩子重绑 | 外层 Step 7c 先于 Step 9（钩子） | 壳钩子执行期间的**作用域化 bind guard** ⇒ `PortPair` ctor 抛错 ⇒ Step 9 catch | `include/core/simple_port.hh:101`（开关在 `src/core/module_factory.cc:2252`） |

⇒ **推论（对 architect 重要）**：V22-14「正向/反向均硬错误」由**两道独立机制**共同保证；**任何一道单独失效都只暴露一个方向** ⇒ 两道防线**都是承重的**，缺一即回归。
⇒ ⚠️ improvement AC-4 的「删 `:2021` ⇒ 正/反两用例同时红」**不成立**（实测 M2/M3）；其意图「⛔ 不写成『正向守卫』独立存在」**成立且已满足** —— 正向由**既有**通用守卫（`:2021`）捕获，本 change **未新增任何守卫**（`src/core/module_factory.cc` 零 diff）。


---

## 2. 边界登记（improvement Impact 的 5 项）

| # | 边界 | 落点 |
|:--:|---|---|
| ① | 「本次装配收集的歧义名」= **per-factory**，⛔ 非进程级全局注册表计数（防前一装配残留污染）；**候选集 = 装配树内全部实例名（含模块实例名）** —— 实现上 `object_instances` 同时持有 SimModule 实例与普通对象实例（`src/core/module_factory.cc:458-459`）⇒ 模块实例名**也是**候选；歧义判定 = 同一名字出现于**不同来源**（顶层 `<本层>` vs 某直属子树根 / 不同直属子树根）。⚠️ **同一子树根下的同名兄弟不算歧义** ⇒ 该形态的 `group:` 跨壳错连**未被关闭** ⇒ 归 `ADR-X.23` F-14 另立载体（⛔ 不在本 change 修，architect 回填 V22-21 时按「R7 部分闭合」写） | `src/core/module_factory.cc:816-847` Step 5.5（`ambiguous_names` / `owner_of` / `collect`）；判定点在 Step 6 的 `group:` 解析处 `:1073`/`:1096` |
| ② | `group:` 命中判定在 `exclude` 过滤**前**（resolve 结果未过滤即判）⇒ ⛔ 不得让「命中」保持歧义；若将来移到 `exclude` 之后 ⇒ **须另立判据** | `src/core/module_factory.cc:1094` / `:1115`（现状） |
| ③ | **V22-14 ⊇ V22-10**：同一 link 双写 ⇒ 其端口被二次绑定 ⇒ `isBound()` 守卫必触发 ⇒ 正/反两向测后覆盖闭合。⚠️ **待 architect 确认等价性**（审计 §3.1）⇒ 确认结果作为**归档前置** | `src/core/module_factory.cc:2021` |
| ④ | requirement 标题 `tlm-unit-cross-layer-name-uniqueness` **沿用历史名**（改名会波及既有引用）；正文已写「不再断言全局唯一」 | delta spec `## MODIFIED` 第 2 段 |
| ⑤ | V22-14 正向受**单层上限**（`:1969`）约束 ⇒ 正例只写 `shell.pkt_in`（深度 1）；输入端口放 `inputs` | delta spec + 本文件 §1.2 |
| ⑥ | **leaf-adapter 的作用域边界不进契约正文** —— 正向界定（「直接装配的本层」）在正文；「深层（非本层）缺 adapter 由实现了候选数守卫的**生产壳**兜底（`tlm-unit-assembly-production-types` 的「恰好一个 leaf」），普通测试壳不含该守卫」属**实现说明** ⇒ 落在本文件，**不**写成契约负向 SHALL（AC-1 ② + metis N3：负向契约无专测 = 复制病） | 本文件 §2；delta spec **不含**该负向句 |
| ⑦ | `tlm-unit-leaf-adapter-registration` 的**保留场景**（`缺失 leaf adapter 硬错误`）的 WHEN 由「装配一个 leaf 类型未注册 adapter 的 TlmUnit 拓扑」**收窄**为「装配一个由 `TlmUnit` 直接装配的本层 leaf、其类型未注册 adapter 的拓扑」—— 场景名保留（AC-1 ③），但 WHEN 须与收窄后的正文**同真**（旧措辞在新正文下不唯一） | delta spec §1 场景 |
| ⑧ | **B-3 的第二条硬错误分支**（`src/core/module_factory.cc:1331-1337`，adapter **创建失败**）**不在**契约正文覆盖内 —— ⛔ **该分支实际不可达**：`ChStreamAdapterFactory::create` 仅对**未注册类型**返回 nullptr（`include/framework/chstream_adapter_factory.hh:50-53`）⇒ 「已注册但创建失败」不发生 ⇒ 无需进契约（登记以免日后被当成「未覆盖的硬错误面」） | `src/core/module_factory.cc:1331-1337`；`include/framework/chstream_adapter_factory.hh:50-53` |

---

## 3. 与已批准 improvement AC 文本的偏差登记（⛔ 本 change 不单方面改判据文本）

> **处置原则**：improvement 已由 user 批准（`✅ 已批准`）⇒ 其 AC 文本属 planner 工件 ⇒ 本 change（builder）**不单方面改写**。以下三条按「实现真源」执行，并在交接包中登记，供 architect / planner 裁决。

| # | improvement 文本 | 实测 / 读码结论 | 本 change 的执行 |
|:--:|---|---|---|
| **B1** | AC-4 与 What Changes 4 写「落点 = Step 6 `:2019-2033`，**非 7c**」（metis N9 的修正） | `:2019-2023` 位于 **Step 7c**（块首 `src/core/module_factory.cc:1876`「7c. 创建 PortPairs（SimModule 暴露端口 ↔ 顶层 ChStream 端点）」）。⚠️ architect 自己的证据审计 §3.1 原文即写「正向冲突（壳钩子先绑 → **外层 7c** 再引用同一端口）」⇒ **metis N9 的修正方向反了**（把正确的 7c 改成了错的 6）。**行号 `:2019` / `:2021` 正确**，仅段落标签错 | 测试与交接包按 **7c** 标注（行号不变）⇒ 变异删 `:2021` 守卫的判据不受影响 |
| **B2** | What Changes 4 的拓扑草图：`mid.E → peer...`（exposed 在 **src** 侧） | 该方向**到不了**目标守卫 ⇒ 先被「跨平面连接被拒」短路（见 §1.2「方向」行） | 采用 `peer.pkt_out → mid.E`（exposed 在 **dst** 侧）⇒ 命中 `isBound()` 守卫且 stderr 含 `source=shell-hook` |
| **B3** | AC-5：「`[json-assembly]` 用例数 = **28**（26 + 新增 2）」 | 实测当前**全局**标签例数 = **37**（`test/test_tlm_unit_json_assembly.cc` 26 + CEP 系列 5 文件 11）⇒ 「26」是**本文件**的例数，非全局标签例数 | 改按**双口径**判：① 本文件 `TEST_CASE` 数 = **28**（26 + 2）；② 全局 `[json-assembly]` 标签例数 = **39**（37 + 2），下限 `≥ 28` 不变（防新用例漏挂 tag ⇒ 0 失败恒真） |
| **B4** | AC-4：「变异：删 `:2021` 的 `isBound()` 守卫 ⇒ **正/反两用例同时红**」 | 实测（M2/M3，见 §1.3）：删 `:2021` ⇒ **仅正向红**；关掉 scoped bind guard ⇒ **仅反向红** ⇒ 两方向由**两道互补防线**各自兜住，**不存在单一守卫覆盖双向** | 交接包按「每道防线各自一条 mutation 记录」呈现（更精确，且暴露「两道都承重」这一事实）；**未改任何守卫** |
| **B5** | AC-3 的「重跑用新 factory 装配同一合法配置成功」 | 新 factory ⇒ **注册表已被上一轮 dtor 清空** ⇒ 「重跑成功」与被测 `eraseInstance` 无直接因果 ⇒ 证据强度弱（AC 已要求诚实标注 ⇒ 已标注） | 撤销证据 = **存活期断言**（M1 判红）；「重跑」段只作零回归佐证 |
| **B6** | AC-3 的「若因 `run_factory` 析构清名导致变异不红 ⇒ 说明用例仍恒真」 | **前提有误**：`instances = std::move(object_instances)` 在 `src/core/module_factory.cc:2330`（晚于失败返回点 `:2273`）⇒ 失败路径 `instances` 为空 ⇒ 析构**不清名** ⇒ 事后断言**同样有判别力**（critic S5，已复核） | 用例仍取**存活期**取样（更早、更直接、不依赖析构行为），但**不再声称**「事后断言恒真」；注释与交接包同步更正 |

> **S1 修正的连带影响（归档合并预演实测）**：把括注从正文移入 scenario 后，正文段落 ≤ 500 字符 ⇒ `openspec validate` 不再对「Requirement text is very long」告警（合并后 issue 集合 == 基线）。⇒ main spec 的「同名实例」口径最终由 **scenario `歧义名集合口径（同名 + 不同来源）`** 承载，正文只保留 AC-1 ① 要求的 5 个规范短语。


---

## 4. 实现边界（⛔ 本 change 不做）

- ⛔ 不改实现逻辑（`src/core/module_factory.cc` 零 diff）—— 变异检验的临时改动**必须全部恢复**。
- ⛔ 不改 `ADR-X.22` 正文 / 判据 / Status（回填与 `Accepted` 由 architect 在归档后做）。
- ⛔ 不动 `openspec/changes/archive/**`。
- ⛔ 不做 V22-10 独立用例（等价覆盖 ⇒ 待 architect 确认，见边界 ③）。
- ⛔ 不做 F-14 全量修复（模块名 ↔ 叶名同名残留归 F-14 另立载体）。

## 5. 回滚

- **归档前**：可分单元 revert（delta spec / 2 测试 / AC-11 澄清块 / 登记行 / 交接包）。
- **归档后**：main spec 已合并 ⇒ ⛔ 不可单元 revert ⇒ 须另立 change。
