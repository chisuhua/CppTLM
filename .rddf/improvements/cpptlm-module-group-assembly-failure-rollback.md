---
name: cpptlm-module-group-assembly-failure-rollback
priority: P1
phase: phase-10
category: governance
type: feature
主题: "`ModuleGroup` 装配域 —— 二次装配**失败路径**的终态一致性（D2 清理点 1 的机制变更）"
依赖:
  - ADR-X.24
状态: "✅ **已实施并归档**（2026-12-14 · change `cpptlm-module-group-assembly-failure-rollback` 归档 · `openspec archive` tasks 8/8 · 实现 commit `5630b365` · 归档 `855dd98a` · 验收报告 `.rddf/reviews/cpptlm-module-group-assembly-failure-rollback-verify.md`（AC-1~AC-10 全 ✅ · 2 处决定性变异 · `[assembly-scope]` 20 例/128 · 回归 `[pcie]` 453/36777）· 台账 Entry **#582**）〔批准记录：2026-12-14 user 批准 · 承接 S1 裁决「② 改机制」· metis 1 轮已回填 · **Q-1 已决 = (B)**（`ADR-X.24` SU · oracle APPROVE · critic 0 BLOCKER）· AC 已按 `V24-11` ①~⑧ 重写 · **Q-2 = 走 OpenSpec change**：实现须新增 `OwnerSnapshot` + 4 个公共方法（`detachOwner`/`restoreOwner`/`ownerInstances`/`ownerGroups`）⇒ 触及公共 API ⇒ 按仓规先提案〕"
created: 2026-12-14
---

# cpptlm-module-group-assembly-failure-rollback: 二次装配失败路径的终态一致性

**主题**: `ModuleGroup` 装配域 —— 二次装配**失败路径**的终态一致性

> **范围纪律**: ⛔ **不改 `ADR-X.24` 的 D1/D4/D5**（只针对 D2 的**清理点 1 机制**走 SU 修订）· ⛔ **不改 `ADR-X.22` 判据文本**（V22-* 不动）· ⛔ **不改 23-ABI 冻结面**（两组 5 路径）· ⛔ **不给 B-7 的硬错误判据加条件**（域层冲突仍只做去重 + 诊断）· ⛔ **不扩 V24-7 的 `module_group.hh` diff 白名单**（除 architect 在 SU 中显式批准的只读访问器）· ⛔ **不改组表的「按组名覆盖」存储语义**（见 `(A)` 的硬伤）。
> **前置**：`ADR-X.24` 已转 Accepted（user 2026-12-14 裁决）⇒ 对 D2 的机制修订**必须**以 SU 追加（签发后不改正文），且**须 architect 出 SU 文本**。

## Why

### 现象（`ADR-X.24` §Status Update 2026-12-14「G-5 收口」条的 S1）

清理点 1 在 `instantiateAll` **入口**整批摘除本 owner 的旧代登记（`src/core/module_factory.cc:208` 的 `eraseOwner(owner_id_)`），对象存活期切换在成功后的 `:2375`（`instances = std::move(object_instances)`）。

⇒ **早退类失败**（`:2375` 之前 return，如 Step 2 异常 `:560`、Step 4.5 `:652`、Step 9 钩子 `:2318`）下：

| 时刻 | `getAllInstances()`（本工厂直接子实例） | `registeredInstanceNames()`（**整域**跨 owner/gen 去重） | 组定义 |
|---|---|---|---|
| 旧代成功 | 旧批 | 旧批名字 | 旧组 |
| 入口 `:208` | 旧批 | **已空** | **已清**（`eraseOwner` 同时清 `groups_`，`module_group.hh:80-85`） |
| 早退失败 | 旧批 | 仍空 | 仍无 |

⚠️ **注意两视图作用域不同**（metis 指出）：`getAllInstances()` 返回**本工厂直接子实例**（`include/core/module_factory.hh:286`），`registeredInstanceNames()` 返回**整域去重集**（`module_group.hh:109-120`）⇒ **二者本就不可直接比较**（反例：`test/test_module_group_assembly_scope.cc:303-308` 中 `registeredInstanceNames()` 含嵌套的 `cu0/scalar_cache/l1_cache`，而 `getAllInstances()` 只有 `cu`）。⇒ 判据必须是**终态三件套**，不是「视图相等」。

⚠️ **两类「失败」必须分开**：Step 6/7a/7c/9 的硬错误只置 `connection_failed`，**仍会走到 `:2375` 并置 `committed=true`**，最后 `return !connection_failed` ⇒ 返回 false 但对象视图**已换成新批**、两视图本就一致 ⇒ **不是本单元要修的那一类**。

### 可达性（生产路径）

`SimModule::already_instantiated()` = `internal_factory && !getAllInstances().empty() && instantiate_ok_`（`include/core/sim_module.hh:63`）⇒ **失败后 `instantiate_ok_=false` ⇒ 重试被允许**，而旧批对象仍在 `instances` 里 ⇒ 「失败 → 重试」是真实路径：重试的 Step 3 `group:` 解析（`src/core/module_factory.cc:1106/1136` → `module_group.hh:345`）读**域内名字**，此时旧代名字已不在域内 ⇒ `group:*` 解析不到仍存活的旧对象。

### 目标（用户裁决 = ② 改机制）

失败重装配后应是**对旧代原子 no-op**：**旧对象仍可取 · 旧实例名仍登记 · 旧组定义仍可用**。⛔ 不是「两视图相等」（把旧批清空也满足，见 `(C)` 的陷阱）。

## What Changes

> ⚠️ **子方案未定**（Q-1）。下表按 metis 建议改为**四格不变式**（失败后终态），architect 可直接照表裁。

| 子方案 | 对象仍可取 | 实例名仍登记 | **组定义仍可用** | 装配期可见性 / 其它 | 代价 |
|---|---|---|---|---|---|
| **现状** | ✅ | ❌ | ❌ | — | （即 S1） |
| **(B) 失败时恢复旧代登记**（推荐评估） | ✅ | ✅（需快照 `(owner, gen, name)` **+ 组定义**） | ✅ | 装配期不可见（与现状一致） | 新增「快照 → 恢复」失效面；restore 须用**捕获的 `ctx`**（⛔ 不读 `thread_local` scope）、须 **noexcept**（`AssemblyScope` 析构可能处于栈展开） |
| **(A) 清理推到 commit 点** | ✅ | ✅ | **❌ 永久丢失** | ⚠️ 装配期 `resolve("group:*")` 可能匹配**仅存在于旧代**的名字（`:1106/:1136`）⇒ 可观测语义变更 | ⚠️ **组表按组名覆盖**（`module_group.hh` 注释 + `openspec/specs/module-group-wildcard/spec.md:38`）：gen2 定义同名组 `g` 覆盖 gen1，gen2 失败被 `eraseGeneration(gen2)` 删 ⇒ 旧代 `g` **不可恢复**（修它须改组存储语义 ⇒ 超范围） |
| **(C) 入口析构旧批** | ❌ | ❌ | ❌ | 空集 ⇒ 「三件套」平凡满足 | ⚠️ **与「失败不做回滚 / 旧批仍可用」的既有行为冲突**（该行为**无契约断言** ⇒ 冲突强度 = 代码事实，非契约）；且改变 `PcieEndpointIP:624` 的「`!getAllInstances().empty()` = 已装配」guard 语义 |

⇒ **`(C)` 不建议**（探针：若选它，AC-1 必须加非空约束，且须显式推翻既有行为）。**(A) 的组名格是红的** ⇒ 若不接受组定义丢失，只剩 `(B)`。

- 落点：`src/core/module_factory.cc`（入口 / `AssemblyScope` / `:2375`）；`(B)` 若需快照访问器 ⇒ `include/utils/module_group.hh`（**须 architect 在 SU 里扩 V24-7 白名单**）。
- **ADR 侧**：`ADR-X.24` 追加 SU（architect 写），把 D2 清理点 1 的机制更新为所选子方案，⛔ 不动 D1/D4/D5。

## Acceptance

> 统一调用形态：`./build/bin/cpptlm_tests "[assembly-scope]"`（从仓库根）· 计数**一律命令取**（⛔ 不写死）。
> **判据真源 = `ADR-X.24` 的 `V24-11` ①~⑧**（2026-12-14 SU 新增）⇒ 本节的 AC 与之逐条对齐；⛔ 原「两视图名字集合相等」判据**作废**（作用域不同 + 可被 (C) 空集平凡满足）。

- [x] **AC-1（= V24-11 ①）**：gen1 装配成功；gen2 **末段失败**（Step 9 钩子 / Step 4.5 各一形态）⇒ `registeredInstanceNames()` 与 `resolveGroup("group:*")` **等于 gen1 的取值**。
- [x] **AC-2（= V24-11 ② · 本机制的价值所在）**：gen1 定义组 `g`（members=A），gen2 把 `g` 改成 B 后在 **Step 3 之后**失败 ⇒ 失败后 `groupMembers("g") == A`。
- [x] **AC-3（= V24-11 ③）**：gen1 **无** `g`，gen2 定义 `g` 后失败 ⇒ 失败后 `g` **不存在**（证明清理点 2 未被 restore 破坏）。
- [x] **AC-4（= V24-11 ④）**：失败后旧实例仍可被 `group:` 连上 —— 重试装配成功后连接数正确。
- [x] **AC-5（= V24-11 ⑤）**：嵌套形态下，失败前后**子 owner** 的登记条数不变、无重复条目（对应 SU 约束 10 的「指针 ∈ `instances`」断言）。
- [x] **AC-6（= V24-11 ⑧ · 钉住「不改清理点 1 时机」）**：gen1 唯一实例名 `old_only`；gen2 的 config 带 `group:*` 通配连接 ⇒ gen2 **装配期**展开**不得**命中 `old_only`。⛔ 若实现改推 (A)，本条必红。
- [x] **AC-7（= V24-11 ⑥ · 变异必红，按可观测性分级）**：⑴ restore 挪到 `committed` 之后 ⇒ AC-1/AC-2 之一必红；⑵ `detachOwner` 拆到**本代首次登记之后** ⇒ AC-1/AC-2 之一必红；⑶ 「恢复键改成当前 `gen`」**不进入行为判据**（gen 标签不可观测）⇒ 由实现侧 debug 断言（`GroupEntry.owner == owner_id_ && GroupEntry.generation == gen_old`）覆盖。三处均须还原复绿。
- [x] **AC-8（成功路径不回退 + 失败路径无残留）**：`V24-3` / `V24-3d` / `V24-3f` / `V24-3g` 全绿（F-12 不改）· `V24-3c` / `V24-3e` 全绿（失败代整批撤销不改）。
- [x] **AC-9（ADR 侧约束落地 · 每条可审）**：① 快照与摘除**原子化**（`detachOwner` 返回值作 `AssemblyScope` 构造实参，⛔ 两条独立语句）② 恢复顺序 = `swapScope(prev)` → `if (committed) return` → `eraseGeneration(gen_cur)` → `restoreOwner` ③ 恢复键用 `gen_old` ④ 触发绑定 `committed == false`（⛔ 不用返回值）⑤ owner 封闭 ⑥ `~AssemblyScope() noexcept` + 恢复失败 stderr 降级 ⑦ 用 **ctx 级** `AssemblyContext::registerInstance/defineGroup`（⛔ 静态 `ModuleGroup::*`）。
- [x] **AC-10（V24-7 复跑 + 零回归 + 遗留清扫）**：`V24-7` 已复跑并在其回填注追加「白名单已按 2026-12-14 SU 扩展」· `[assembly-scope]` + `[module],[group]` + `[pcie]` + `[json-assembly]` + `[b7-ambiguity]` 全绿（基线现场取）· `bash scripts/test/cep_freeze_check.sh` 通过 · 无新增 `.disabled` / 无 `TODO` / 无被 skip 用例 · `git diff` 只含本单元列出的文件。

## Capabilities

- **新获得**：
  - 失败重装配 = 对旧代**原子 no-op**（对象 / 实例名 / 组定义三件套），有判别用例钉住（AC-1 + AC-7 三段链）。
  - 失败后「重试 + `group:*` 解析」不再解析不到仍存活的旧对象。
- **不变**：D4 的域层去重/诊断面不扩；B-7 硬错误仍按来源粒度；23-ABI 冻结面零改动。

## Impact

- **影响面**：`src/core/module_factory.cc`（入口 / `AssemblyScope` / 提交点）· 可能 `include/utils/module_group.hh`（`(B)` 的快照访问器 ⇒ **须扩 V24-7 白名单**）· `test/test_module_group_assembly_scope.cc`（+2~3 用例）· `docs/adr/ADR-X.24-*.md`（**仅 SU**）。
- **风险**：
  - `(B)`：快照/恢复是新失效面（恢复不全会退化成 F-11 形态）；`groups_` 是 `unordered_map`（`module_group.hh:176`）⇒ 恢复插入会改变迭代序 ⇒ 失败后 topology dump 的组顺序可能偏移（`V24-6` 的逐字节只在成功路径取过证）。
  - `(A)`：组定义永久丢失（见上表）· 装配期 `resolve` 可能匹配旧代名字（可观测语义变更，须 SU 显式接受）。
  - `(C)`：推翻既有行为 + 改变 `PcieEndpointIP:624` 的装配 guard 语义。
- **不做**：⛔ 不改 D1/D4/D5 · ⛔ 不动组名维度的 `conflicts()`（S8）· ⛔ 不动 `addGroupMember` 的 owner 语义（S4，latent）· ⛔ 不改组表存储语义。

## 待裁决项

| # | 待裁 | 选项 | 归属 |
|---|---|---|---|
| **Q-1** | D2 清理点 1 的新机制 | ✅ **已裁决 = (B) 失败时恢复旧代登记**（2026-12-14 architect · `ADR-X.24` §Status Update「S1 收口」条 · oracle APPROVE · critic APPROVE_WITH_CONDITIONS）—— (A) 因装配期幻影 + 组覆盖丢失被否 · (C) 空集陷阱被否 | 已落 ADR；本载体按 `V24-11` ①~⑧ 实施 |
| **Q-2** | 执行模式 | ✅ **已裁定 = OpenSpec change**（2026-12-14 builder P0 判定）：(B) 的实现须新增 `OwnerSnapshot` + 4 个公共方法 ⇒ **公共 API 变更** ⇒ 按 `AGENTS.md` ANTI-PATTERNS 先提案；spec 影响核查结论 = `module-group-wildcard:10,38`（域内注册 / 组名覆盖）与 `tlm-unit-assembly-surface:47`（按 `(owner,gen)` 整批撤销）**均无 delta**（本机制只加「上一代恢复」，不改既有 SHALL） | builder（已判定） |

## metis 结论（2026-12-14 · 1 轮 · 6 节 · P0 5 / P1 5 / P2 2 + 6 条边界）

> **证据边界**：metis 会话内 `shell` 被拒 ⇒ 其计数与基线未实跑；本节的关键代码事实已由调用方复核（见「处置」列）。

| metis 结论 | 处置 | 依据 |
|---|---|---|
| **P0-1** AC-1 用「两视图相等」可被 `(C)` 空集平凡满足；目标应是「失败 = 对旧代原子 no-op」 | **✅ 采纳**：AC-1 改为**终态三件套**（对象同一指针 / 登记名 / **组定义**），「相等」删除 | 目标由 user 裁决（② 改机制）+ `(C)` 会清空旧批 |
| **P0-2** 两视图作用域不同（`getAllInstances()` = 本工厂直接子实例 vs `registeredInstanceNames()` = 整域） | **✅ 采纳**：Why 增加「作用域不同」小节 + 反例用例引用；AC-1 明写单 owner/扁平前提、禁直接比 | `module_factory.hh:286` · `module_group.hh:109-120` · `test_module_group_assembly_scope.cc:303-308`（已复核） |
| **P0-3** 失败阶段二义（早退类 vs `connection_failed` 类） | **✅ 采纳**：Why 增「两类失败必须分开」；AC-1 钉早退类、排除 `connection_failed` | `:2375` 的 move-assign + `:2377` committed 与 `return !connection_failed`（已复核） |
| **P0-4** `(B)` 须快照**组定义**；restore 用捕获 ctx、noexcept | **✅ 采纳**：四格表补「组定义」列；AC-9 固化为实现契约 | `eraseOwner` 同时清 `groups_`（`module_group.hh:80-85`，已复核） |
| **P0-5** `(A)` 的真实风险不是 `conflicts()`（按 owner 计数）而是 `resolve` 匹配旧代名 + **组定义永久丢失** | **✅ 采纳**：风险表重写；`(A)` 组名格标 ❌ | `conflicts()` 按 `set<OwnerId>` 判 ≥2（`module_group.hh:122-139`，已复核）；组表「按组名覆盖（后定义者胜）」（`module_group.hh` 组段注释 + `module-group-wildcard:38`） |
| **P1-6** `(C)` 应降级（空集恒真） | **✅ 采纳**：标注「不建议」+ 若选则 AC-1 须加非空约束 | — |
| **P1-7** AC-7 应写三段证据链（现状红→实现绿→变异红） | **✅ 采纳**：AC-7 重写 + 要求 AC-2/AC-3 全程绿 | — |
| **P1-8** Why 缺生产可达性 | **✅ 采纳**：新增「可达性」小节（`already_instantiated()` 的失败可重试 + 旧批仍存活 + `group:` 解析读域内名字） | `sim_module.hh:63` · `module_factory.cc:1106/1136` → `module_group.hh:345`（已复核） |
| **P1-9** 硬编码计数漂移（`[pcie]` 453/36777 vs 台账 452/36779）· 零回归集合不全 | **✅ 采纳**：AC-6 改「命令现场取」+ 补 `[json-assembly]` / `[b7-ambiguity]` + `cep_freeze_check.sh`；AC-5 去掉 `73/73` 硬编码 | 台账 `obj-cep-platform.md:25059` 与本轮实测不一致 ⇒ 正说明不该固化 |
| **P1-10** Q-2 门槛口径写错（不是「spec delta」，是 ≥2 模块 / 公共 API / schema） | **✅ 采纳**：Q-2 重写，并要求先做 spec 影响核查 | `AGENTS.md` ANTI-PATTERNS |
| **P2-11** 边界用例（嵌套父失败 / 连续两代失败 / 旧批含 SimModule / `(B)` 组顺序漂移） | **✅ 采纳**：AC-8 收前两条；后两条进 Impact 风险 | — |
| **P2-12** 范围纪律应加「不扩 V24-7 白名单」 | **✅ 采纳**：范围纪律 + Impact 双向写明 | `ADR-X.24` V24-7 |
| **metis 称「`(C)` 冲突的是契约」** | **⛔ 修正**：全仓**无**「失败后旧批仍可用」的断言（`getAllInstances()` 的 23 处用法均为正向/计数）⇒ 冲突强度 = **代码事实**，非契约 | 已复核 `grep getAllInstances()` 的生产用法 |
