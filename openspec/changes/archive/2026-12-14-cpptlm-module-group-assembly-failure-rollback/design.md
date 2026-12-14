# design — cpptlm-module-group-assembly-failure-rollback

> 判据真源 = `ADR-X.24` 的 2026-12-14「S1 收口」SU（子方案 **(B)** + 10 条 SHALL + **`V24-11` ①~⑧**）。
> 本文件只写**怎么落**，⛔ 不重复 ADR 的取舍论证。

## 1. 机制骨架

```
instantiateAll(config):
    ctx_ = ctx_ ? ctx_ : make_shared<AssemblyContext>()
    gen  = ++assembly_generation_
    scope_guard = AssemblyScope(ctx_, owner_id_, gen, ctx_->detachOwner(owner_id_))
    ↑ 实参求值先于构造体 ⇒ 快照必然早于任何本代登记（SU 约束 1）
    ... 装配 ...
    instances = std::move(object_instances)   // :2375
    scope_guard.committed = true              // :2377
    return !connection_failed

~AssemblyScope() noexcept:
    ① ModuleGroup::swapScope(prev)          // ambient 最前复位
    ② if (committed) return                 // 快照只丢弃（旧批已析构，⛔ 绝不 deref）
    ③ ctx->eraseGeneration(owner, gen)      // 本代整批撤销（现状不变）
    ④ try { ctx->restoreOwner(owner, move(snapshot)) } catch (...) { stderr WARN }
```

## 2. SU 约束 → 落点映射（AC-9）

| # | SU 约束 | 落点 | 可审方式 |
|---|---|---|---|
| 1 | 快照与摘除**原子** | `AssemblyContext::detachOwner` + `AssemblyScope` 第 4 构造实参（`module_factory.cc:211-228`） | 全文件对 `eraseOwner` 的直接调用只剩 `~ModuleFactory` |
| 2 | 恢复顺序 ①→④ | `~AssemblyScope()` | 读码 + `V24-11-3`（gen2 新组不得复活） |
| 3 | 恢复键用 `gen_old` | `restoreOwner` 遍历 `snap.instances` 的 `gen` 键 | 实现侧 debug 断言（见 §4） |
| 4 | 触发绑定 `committed == false` | ② 分支 | 读码（⛔ 不读返回值） |
| 5 | owner 封闭 | `detachOwner`/`restoreOwner` 只取 `owner` 形参 | `V24-11-5`（子 owner 不重复/不丢失） |
| 6 | `noexcept` + 降级 | `~AssemblyScope() noexcept` + `try/catch(...)` + stderr | 读码 |
| 7 | 值拷贝形态 + **ctx 级** API | `ownerInstances`/`ownerGroups`（值拷贝）；`restoreOwner` 直接写 `instance_table_`/`groups_`（⛔ 不经静态 `ModuleGroup::*`） | 读码 |
| 8 | `V24-7` 白名单扩展 | `module_group.hh` 新增 `OwnerSnapshot` + 4 方法 | 载体落地后复跑 `V24-7` 并更新其回填注 |
| 9 | 装配期可见性不变 | 入口 `detachOwner` 保留（语义 = 旧 `eraseOwner`） | `V24-11-8` |
| 10 | 恢复指针 ∈ `instances` | debug 断言（`#ifndef NDEBUG`） | 见 §4 |

## 3. 明确不做（与 SU 一致）

- ⛔ 不改清理点 1 的时机；⛔ 不改 `defineGroup` 按名覆盖；⛔ 不改 `GroupEntry` 单 owner（S4）；
- ⛔ 不改 `resolve` 返回类型；⛔ 不改 `clearAll` / `clearGroups`；⛔ `~ModuleFactory` 零 diff。

## 4. 断言（defense-in-depth）

- **恢复代键**：`restoreOwner` 内（仅 debug）断言 `entry.generation == 快照内 gen`；对实例表隐含成立（按 key 写入）。
- **指针 ∈ instances**：`~AssemblyScope` 恢复后（仅 debug）断言快照里每个 `SimObject*` 都出现在 `instances` 的地址集合中 —— 若有人把快照扩成整域/整子树，本断言会在 `object_instances`（`:452`）先于 `scope_guard`（`:228`）析构的顺序下必红。

## 5. 失败模式与降级

| 情形 | 行为 |
|---|---|
| 恢复分配失败（`bad_alloc`） | `catch(...)` ⇒ stderr WARN ⇒ 保持 ③ 之后状态（= 今日 S1 形态）· ⛔ 不 `terminate` |
| `committed == true` 但 `return false`（`connection_failed`） | ② 直接返回 ⇒ ⛔ 不对已析构旧批做登记 |
| 嵌套子 owner | 不在快照内 ⇒ 不恢复（其登记本来就还在） |

## 6. 验证策略

- 正向：`V24-11-1` / `1b` / `2` / `3` / `4` / `5` / `8`（`[assembly-scope]`）。
- 变异（AC-7）：⑴ restore 挪到 `committed` 之后 ⑵ `detachOwner` 拆到本代首次登记之后 ⇒ 各须令 `V24-11-1`/`-2` 之一转红；⑶ 恢复键改当前 `gen` ⇒ 由 debug 断言覆盖（现有读口不暴露 gen 标签）。
- 回归：`V24-3` 系列 + `[module],[group]` + `[pcie]` + `[json-assembly]` + `cep_freeze_check.sh`。
