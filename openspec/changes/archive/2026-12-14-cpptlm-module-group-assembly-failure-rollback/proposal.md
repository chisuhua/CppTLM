# cpptlm-module-group-assembly-failure-rollback

**ac_sharing**: full
**source_improvement**: cpptlm-module-group-assembly-failure-rollback
**siblings**: []

> **决策真源** = `docs/adr/ADR-X.24-module-group-assembly-scope.md`（**Accepted**）的 **2026-12-14「S1 收口」SU**（子方案 **(B)** + 10 条 SHALL 约束 + 3 条明示不承诺 + **新增判据 `V24-11` ①~⑧**）。
> **本 change 是该 SU 的实施载体**；⛔ 不改 D1/D4/D5；⛔ 不改 `V24-1~V24-10` 既有文本；⛔ 不改 23-ABI 冻结面。

## Why

`ADR-X.24` D2 的**清理点 1** 在 `instantiateAll` **入口**整批摘除本 owner 的旧代登记（`src/core/module_factory.cc:208` 的 `ctx_->eraseOwner(owner_id_)`，同时清实例表与组表），而对象存活期切换在成功后的 `:2375`（`instances = std::move(object_instances)`）。

⇒ **早退类失败**（`:2375` 之前 return：Step 2 异常 / Step 4.5 / Step 9 钩子）下，旧批对象仍存活在 `instances` 里，但其**实例登记与组定义已被清空**：

| 时刻 | 对象视图（本工厂直接子实例） | 登记视图（整域跨 owner/gen） | 组定义 |
|---|---|---|---|
| 旧代成功 | 旧批 | 旧批名字 | 旧组 |
| 入口 `:208` | 旧批 | **已空** | **已清** |
| 早退失败 | 旧批 | 仍空 | 仍无 |

⚠️ 两视图**作用域不同**（`module_factory.hh:286` 是本工厂子实例；`module_group.hh:109-120` 是整域去重集）⇒ 判据不是「视图相等」，而是**终态三件套**（旧对象仍可取 · 旧实例名仍登记 · 旧组定义仍可用）。

**可达性（生产路径）**：`SimModule::already_instantiated()` = `!getAllInstances().empty() && instantiate_ok_`（`sim_module.hh:63`）⇒ 失败后 `instantiate_ok_=false` ⇒ **重试被允许**，而旧批对象仍在 `instances` 里 ⇒ 重试的 Step 3 `group:` 解析读**域内名字**，解析不到仍存活的旧对象。

**目标（用户 2026-12-14 裁决「S1 = ② 改机制」+ architect 裁定 (B)）**：失败重装配对旧代**登记视图**而言是**原子 no-op**。⛔ 不是「两视图相等」（把旧批清空也满足 —— 即被否的 `(C)` 空集陷阱）。

## What Changes

**In Scope**：

- **`AssemblyContext::detachOwner(OwnerId) -> OwnerSnapshot`**（`[[nodiscard]]`）：**原子地**快照 + 摘除本 owner 的旧代（实例条目 `(owner, gen, name)` + **组定义**）；返回值作为 `AssemblyScope` 的**构造实参**（C++ 实参求值先于构造体 ⇒ 快照必然早于任何本代登记）。
- **`AssemblyContext::restoreOwner(OwnerSnapshot&&)`**：按快照内的 **`(owner, gen_old)`** 恢复实例与组定义；⛔ 不得用当前 `gen`。
- **两个只读访问器**：`ownerInstances(owner)` / `ownerGroups(owner)`（值拷贝；**公共 API**）。
- **`AssemblyScope` 析构顺序**：`ModuleGroup::swapScope(prev)` → `if (committed) return;` → `ctx->eraseGeneration(owner, gen_cur)` → `ctx->restoreOwner(...)`；`noexcept` + 恢复失败 `stderr` 降级（保持今日 S1 形态）。
- **触发条件 = `committed == false`**（⛔ 不绑定 `instantiateAll` 的返回值 —— `:2377-2378` 存在「返回 false 但已提交」）。
- **判别用例**：`V24-11` ①~⑧ 落 `test/test_module_group_assembly_scope.cc`（tag `[assembly-scope]`）。
- **`V24-7` 白名单扩展的落地与复跑**：`module_group.hh` 允许新增 `OwnerSnapshot` / `detachOwner` / `restoreOwner` / `ownerInstances` / `ownerGroups`（其余语义不变）；载体落地后复跑 `V24-7` 并在其回填注追加「白名单已按 2026-12-14 SU 扩展」（⛔ 不改 `ADR-X.24` 正文）。

**Out of Scope**：

- ⛔ 不改清理点 1 的**时机**（`F-12` 依赖「第二次装配只看见自己」）。
- ⛔ 不改 D1/D4/D5 · ⛔ 不改 `ADR-X.22` 判据 · ⛔ 不改 23-ABI 冻结面 · ⛔ 不改组表「按组名覆盖」存储语义 · ⛔ 不动 S4（`addGroupMember` owner 语义）/ S8（组名维度 `conflicts()`）。
- ⛔ 不承诺「他人组名被覆盖后恢复」（`defineGroup` 无覆盖历史）· ⛔ 不承诺装配期可见旧代 · ⛔ 不支持同工厂重入。

## Capabilities

- **新获得**：
  - 失败重装配 = 对旧代**登记视图**的原子 no-op（对象 / 实例名 / 组定义三件套），由 `V24-11` ①~⑧ 钉住。
  - 失败后「重试 + `group:*` 解析」不再解析不到仍存活的旧对象。
  - 新增 2 个只读访问器（`ownerInstances` / `ownerGroups`）供恢复路径与后续诊断复用。
- **不变**：装配期可见性（入口摘除语义保留）· 失败代整批撤销 · B-7 硬错误来源粒度 · 域层冲突只诊断。

## Impact

- **代码**：`include/utils/module_group.hh`（`OwnerSnapshot` + 4 个方法）· `src/core/module_factory.cc`（`:203-228` 区段；`~ModuleFactory` **零 diff**）· `test/test_module_group_assembly_scope.cc`（+2~3 用例）。
- **文档**：`ADR-X.24` 的 `V24-7` 回填注（白名单已扩展）· 本 change 的 `design.md` / `tasks.md`。
- **风险**：新增「快照 → 恢复」失效面（恢复不全会退化成 F-11 形态）· `groups_` 是 `unordered_map` ⇒ 恢复插入会改变迭代序（失败后 topology dump 的组顺序可能偏移；`V24-6` 的逐字节仅成功路径取证）· 公共 API 面 +2 个只读方法。
- **回滚**：删 `OwnerSnapshot` + 4 方法 + 恢复段 ⇒ 行为回到 2026-12-14 之前（S1 形态）。

## 验收标准

> 判据真源 = `ADR-X.24` 的 `V24-11` ①~⑧。统一调用形态：`./build/bin/cpptlm_tests "[assembly-scope]"`（从仓库根）；计数一律命令取。

- [ ] **AC-1（= V24-11 ①）**：gen1 成功 + gen2 **末段失败**（Step 9 / Step 4.5 各一形态）⇒ `registeredInstanceNames()` 与 `resolveGroup("group:*")` **等于 gen1 取值**。
- [ ] **AC-2（= V24-11 ②）**：gen1 定义 `g`(A)，gen2 改成 B 后在 Step 3 之后失败 ⇒ 失败后 `groupMembers("g") == A`。
- [ ] **AC-3（= V24-11 ③）**：gen1 无 `g`、gen2 定义后失败 ⇒ 失败后 `g` **不存在**。
- [ ] **AC-4（= V24-11 ④）**：失败后旧实例仍可被 `group:` 连上（重试成功 + 连接数正确）。
- [ ] **AC-5（= V24-11 ⑤）**：嵌套下失败前后**子 owner** 登记条数不变、无重复。
- [ ] **AC-6（= V24-11 ⑧）**：gen2 装配期 `group:*` 展开**不得**命中 gen1 独有实例名（钉住「不改时机」）。
- [ ] **AC-7（= V24-11 ⑥）**：变异必红 —— ⑴ restore 挪到 `committed` 之后 ⑵ `detachOwner` 拆到本代首次登记之后 ⇒ AC-1/AC-2 之一必红；⑶ 「恢复键用当前 `gen`」由实现侧 debug 断言覆盖；均还原复绿。
- [ ] **AC-8（回归）**：`V24-3` / `V24-3c` / `V24-3d` / `V24-3e` / `V24-3f` / `V24-3g` 全绿（F-12 与失败代撤销均不得退化）。
- [ ] **AC-9（ADR 侧 10 条 SHALL 逐条落地）**：见 `design.md` 的「约束 → 落点」映射表。
- [ ] **AC-10（V24-7 复跑 + 零回归 + 遗留清扫）**：`V24-7` 复跑并在回填注追加白名单扩展 · `[assembly-scope]` + `[module],[group]` + `[pcie]` + `[json-assembly]` 全绿 · `cep_freeze_check.sh` 通过 · 无 `.disabled` / `TODO` / skip。
