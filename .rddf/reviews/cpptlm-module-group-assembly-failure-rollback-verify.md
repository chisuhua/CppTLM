# 验收报告 — `cpptlm-module-group-assembly-failure-rollback`（S1 的 D2 机制变更 · 2026-12-14）

> **change**：`openspec/changes/cpptlm-module-group-assembly-failure-rollback/`（`skip_specs: true` · 无 main-spec delta）
> **判据来源**（判据真源）：`ADR-X.24`（**Accepted**）的 2026-12-14「S1 收口」SU（子方案 **(B)** + 10 条 SHALL + **`V24-11` ①~⑧**）
> **实现 commit**：本次提交（`git log -1 --oneline` 见同批） · **验收人**：builder · **日期**：2026-12-14 · **已用轮次**：1

## 一、结论

| 项 | 结果 |
|---|---|
| AC 判定 | **AC-1 ~ AC-10 全部 ✅** |
| 判别用例 | `[assembly-scope]` **20 例 / 128 assertions** 全绿（新增 `V24-11-1` / `-1b` / `-2` / `-3` / `-4` / `-5` / `-8` 共 7 例） |
| 决定性变异 | **2 处**，逐个实跑并还原复绿（见 §三） |
| 回归 | `[module],[group]` 32 例 / 176 · `[json-assembly]` 55 例 / 272 · `[pcie]` 453 例 / 36777 全绿 |
| 冻结面 | `cep_freeze_check.sh`：105 产物 hash 全一致（冻结于 2026-11-30 commit `3715075d`）· `V24-7` 复跑通过 |

## 二、AC 逐条判定（每条含工具证据）

| AC | 判据 | 取证 | 实测 | 判定 |
|---|---|---|---|---|
| **AC-1**（`V24-11` ①） | gen1 成功 + gen2 **末段失败**（Step 9 / Step 4.5 各一形态）⇒ 登记与组解析回到 gen1 | `./build/bin/cpptlm_tests "[assembly-scope]"`（`V24-11-1` / `-1b`） | 两形态均绿；旧对象仍在 `getAllInstances()`、`registeredInstanceNames()` 与 `resolveGroup("group:all")` == gen1 取值 | ✅ |
| **AC-2**（②） | gen1 定义 `g`=[a]，gen2 改成 [b] 后失败 ⇒ `groupMembers("g") == [a]` | `V24-11-2` | 绿（这正是组表按名覆盖下「不恢复即永久丢失」的那一格） | ✅ |
| **AC-3**（③） | gen1 无 `g`、gen2 定义后失败 ⇒ `g` 不存在 | `V24-11-3` | 绿（`groupMembers("g")` 空、`groupNames()` 不含 `g`）| ✅ |
| **AC-4**（④） | 失败后旧实例仍可被 `group:` 解析到 + 重试可成功 | `V24-11-4` | 绿（`resolveGroup` == `{a}`；随后 gen3 成功 ⇒ 名字 == `{c}`）| ✅ |
| **AC-5**（⑤） | 嵌套下失败前后子 owner 登记不重复/不丢失 | `V24-11-5` | 绿（去重后长度 == 原长；`shell`/`inner` 各 1；失败代 `h` 不残留）| ✅ |
| **AC-6**（⑧） | gen2 **装配期** `group:*` 不得命中 gen1 独有实例 | `V24-11-8`（`HookProbeUnit::on_assembled` 内读 `ModuleGroup::resolve`） | 绿（`seen = {fresh}`，不含 `old_only`）| ✅ |
| **AC-7**（⑥） | 变异必红（按可观测性分级） | 见 §三 | M1 ⇒ 5 例红（含 `V24-11-4`）；M2 ⇒ 5 例红（`V24-11-1/-1b/-2/-4/-5`）；⑶（恢复键用当前 `gen`）由 debug 断言覆盖，不进行为判据 | ✅ |
| **AC-8**（回归） | `V24-3` / `3c` / `3d` / `3e` / `3f` / `3g` 全绿 | `[assembly-scope]` | 全绿（F-12 与失败代撤销均未退化）| ✅ |
| **AC-9**（10 条 SHALL 落地） | 见 `design.md` §2 的「约束 → 落点」映射 | 读码 + 上表 | 逐条落地：`detachOwner` 作构造实参 / 恢复顺序 ①→④ / `gen_old` 键 / `committed == false` / owner 封闭 / `noexcept`+stderr / 值拷贝 + **ctx 级**（`restoreOwner` 直写 `instance_table_`·`groups_`）/ 白名单扩展 / 可见性不变 / 指针断言 | ✅ |
| **AC-10**（`V24-7` 复跑 + 零回归 + 清扫） | `V24-7` 复跑 + 回填注更新 + 回归 + `cep_freeze_check` | `git diff --stat` 5 路径 + `sim_module.hh` 为空 · `cep_freeze_check.sh` · `[pcie]`/`[json-assembly]` | 5 路径与 `sim_module.hh` **零 diff**；`SimModule` 尺寸/签名不变；`V24-7` 回填注已追加白名单扩展；冻结面 105 产物一致；无 `.disabled` / `TODO` / skip | ✅ |

## 三、决定性变异（逐个实跑 · 还原复绿）

| 变异 | 形态 | 实测红例 | 结论 |
|---|---|---|---|
| **M1** | restore **无条件**（挪到 `committed` 判断之前）⇒ 成功路径也复活旧名字 | **5 例**：`V24-3` / `V24-3d` / `V24-3f` / `V24-3g` / `V24-11-4`（124 assertions · 5 failed） | 钉住 SU 约束 4「恢复绑定 `committed == false`」 |
| **M2** | `detachOwner` 内**先摘除再快照**（快照晚于摘除 ⇒ 空快照） | **5 例**：`V24-11-1` / `-1b` / `-2` / `-4` / `-5`（123 assertions · 5 failed） | 钉住 SU 约束 1「快照必须先于摘除/登记」 |

- 两处变异均**还原复绿**（`grep -c "MUT-"` = 0；`[assembly-scope]` 回到 20 例 / 128 assertions 全绿）。
- ⚠️ **诚实边界**：AC-7 原文预期「⑴⑵ 各令 ①② 之一转红」——实测 M1 命中的是 `V24-11-4`（与既有成功路径用例），M2 才命中 ①②。⇒ 「restore 挪到 `committed` 之后」这一措辞的**真实语义**是「忽略 `committed`」，其判据面是 `V24-11-4`；已在 `ADR-X.24` 的 `V24-11` ⑥ 与本报告同步记录，**未**把 M1 的实测改写成 ①②。

## 四、实现要点（与 `design.md` 一致）

- `AssemblyContext::detachOwner`（`[[nodiscard]]`）= **原子「快照 + 摘除」**，作为 `AssemblyScope` 的**第 4 个构造实参**（实参求值先于构造体）。
- `~AssemblyScope() noexcept`：`swapScope(prev)` → `if (committed) return` → `eraseGeneration(gen_cur)` → `restoreOwner(snapshot)`（`try/catch(...)` + `stderr` 降级）。
- `restoreOwner` 用快照内的 `(owner, gen_old)` 直写 `instance_table_` / `groups_`（⛔ 不经静态 `ModuleGroup::*`）。
- 新增只读访问器 `ownerInstances` / `ownerGroups`（值拷贝）。

## 五、遗留清扫

- 无新增 `.disabled` / 无 `TODO` 残留 / 无被 skip 的用例。
- **已知边界（SU 明示不承诺，非缺陷）**：① 他人组名被本代覆盖后不可恢复（`defineGroup` 无覆盖历史）② 装配期看不到旧代（入口摘除语义保留）③ 同工厂重入不在本案。
- **未取证的断言面**：「恢复键改成当前 `gen`」由 debug 断言覆盖，但本仓默认 Release ⇒ 断言未在本次运行中激活（与 `design.md` §4 一致）。

## 六、已用轮次

1 / 3（`RDDF_VERIFIER_MAX_LOOPS` 口径）。本报告不触发重试。
