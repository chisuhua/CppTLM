---
name: cpptlm-module-group-assembly-failure-rollback
priority: P1
phase: phase-10
category: governance
type: feature
主题: "`ModuleGroup` 装配域 —— 二次装配**失败路径**的登记/对象视图一致性（D2 清理点 1 的机制变更）"
依赖:
  - ADR-X.24
状态: "🟢 已起草（2026-12-14 · 承接 user 的 S1 裁决「② 改机制（另立 change）」· ⚠️ 子方案待 architect 裁决（Q-1）· metis 待跑）"
created: 2026-12-14
---

# cpptlm-module-group-assembly-failure-rollback: 二次装配失败路径的两视图一致性

**主题**: `ModuleGroup` 装配域 —— 二次装配**失败路径**的登记/对象视图一致性

> **范围纪律**: ⛔ **不改 `ADR-X.24` 的 D1/D4/D5**（只针对 D2 的**清理点 1 机制**走 SU 修订）· ⛔ **不改 `ADR-X.22` 判据文本**（V22-* 不动）· ⛔ **不改 23-ABI 冻结面**（两组 5 路径）· ⛔ **不给 B-7 的硬错误判据加条件**（域层冲突仍只做去重 + 诊断）· ⛔ **不适配实例名全局唯一性**。
> **前置**：`ADR-X.24` 已转 Accepted（user 2026-12-14 裁决）⇒ 本载体对 D2 的任何机制修订**必须**以 SU 追加形式落到 `ADR-X.24`（签发后不改正文），且**须 architect 出 SU 文本**。

## Why

`ADR-X.24` D2 的**清理点 1** 在 `instantiateAll` **入口**就整批摘除本 owner 的旧代登记（`src/core/module_factory.cc:208` 的 `eraseOwner(owner_id_)`），而对象存活期的切换发生在装配成功后的 `:2375`（`instances = std::move(object_instances)`）。

⇒ 二者**不重叠**带来一个**可达**的视图不一致（G-5 的 **S1**，`ADR-X.24` §Status Update 2026-12-14「G-5 收口」条已判定「D2 文本未被违背，但代价未被计价」）：

| 时刻 | 对象视图（`getAllInstances()`） | 登记视图（`registeredInstanceNames()`） |
|---|---|---|
| 旧代装配成功 | 旧批对象 | 旧批名字 |
| 二次装配**入口**（`:208`） | 旧批对象**仍存活** | **已空**（旧代登记被整批摘除） |
| 二次装配**失败**（早退） | 旧批对象**仍存活** | **仍空**（本代由 `AssemblyScope` 撤销） |

⇒ 失败路径下两视图**不同源**：调用方若经 `getAllInstances()` 拿对象、经 `registeredInstanceNames()` / `ModuleGroup::*` 拿名字，会看到「有对象但没名字」。**旧实现（进程级单表）下二者一致** ⇒ 这是本 change 系列**新增**的可达差异（非既有缺陷）。

**用户裁决（2026-12-14）**：S1 取 **② 改机制（另立 change）** ⇒ 本载体。

## What Changes

> ⚠️ **子方案未定**（Q-1）：下列三条都要改 D2 清理点 1 的**时机/语义**，差别在**风险面**。⛔ 本载体**不替 architect 决策**。

| 子方案 | 做法 | 代价 / 风险 | 对既有判据的影响 |
|---|---|---|---|
| **(A) 清理推到 commit 点** | 入口只记「本代开始」，旧代登记**保留**到本代成功提交时再整批摘除；失败则旧代原样保留 | 装配**期间**旧代与本代并存 ⇒ `registeredInstanceNames()` 短暂含两代同名项；需保证 `conflicts()` 不把这种并存报成真冲突 | F-12（二次装配悬垂名）**仍须闭合** ⇒ 提交点必须在 `move-assign` 之后、返回之前 |
| **(B) 失败时恢复旧代登记** | 入口照旧摘除，但先快照旧代 `(owner, name)` 集；`AssemblyScope` 失败析构时恢复 | 需要快照/恢复结构（额外内存与一处新失效面）；恢复期间若新代已部分登记需先清 | 不改成功路径语义 ⇒ F-12 / V24-3 系列不受影响 |
| **(C) 入口同时析构旧批对象** | 不保留旧对象 ⇒ 不存在「存活但无登记」 | 可能触发对象析构的可见副作用（钩子/tick 停止），且会**破坏**「二次装配失败后旧批仍可用」的既有行为 | 与「失败不做回滚（design D-4）」的既有裁决**正面冲突** ⇒ 需 architect 明确是否推翻 |

- 落点（无论选哪条）：`src/core/module_factory.cc` 的 `instantiateAll` 入口 / `AssemblyScope` / `:2375`；`include/utils/module_group.hh` 的 `AssemblyContext` 若需快照能力则加只读访问器。
- **ADR 侧**：`ADR-X.24` 追加 SU（architect 写），把 D2 清理点 1 的机制描述更新为所选子方案，并**显式保留**「D4 不收窄、不升级硬错误」不变。

## Acceptance

> 统一调用形态：`./build/bin/cpptlm_tests "[assembly-scope]"`（须从仓库根运行）· 复合命令须注明。

- [ ] **AC-1（新增判别用例 · 决定性）**：构造「装配 1 成功 → 装配 2 失败」⇒ 断言 `registeredInstanceNames()` 与 `getAllInstances()` 的**名字集合一致**（当前实现必红：前者空、后者含旧批）。
- [ ] **AC-2（成功路径不回退）**：`V24-3` / `V24-3d` / `V24-3f` / `V24-3g` 全绿（F-12 二次装配悬垂名仍闭合）。
- [ ] **AC-3（失败路径无残留）**：`V24-3` / `V24-3c` / `V24-3e` 全绿（失败代名字与组定义仍整批撤销）。
- [ ] **AC-4（组表同源）**：同一夹具下 `groupNames()` / `groupMembers()` 对失败代**无残留**，且与登记视图一致。
- [ ] **AC-5（ADR 侧记录）**：`ADR-X.24` 的 SU 已落盘（D2 清理点 1 机制 = 所选子方案），且 `docs_adr_index_check` 73/73 保持一致（SU 追加不改 Status 抽取）。
- [ ] **AC-6（零回归）**：`[assembly-scope]` 全绿 + `[module],[group]` 全绿 + `[pcie]` 全绿（当前基线：13 例/93、24 例/137、453 例/36777）。
- [ ] **AC-7（决定性变异）**：把所选机制**回退**为「入口先摘旧代」⇒ AC-1 的用例**必红**（证明新用例钉住的是机制而非噪声）；还原复绿。
- [ ] **AC-8（遗留清扫）**：无新增 `.disabled` / 无 `TODO` 残留 / 无被 skip 的用例；`git diff` 只含本单元列出的文件。

## Capabilities

- **新获得**：
  - 失败路径下**对象视图与登记视图同源** ⇒ 调用方不再需要自行推断「有对象无名字」。
  - 该一致性有**判别用例**钉住（AC-1 + AC-7 变异）。
- **不变**：
  - D4 的域层去重/诊断面**不扩**；B-7 的硬错误仍按来源粒度。
  - 23-ABI 冻结面零改动。

## Impact

- **影响面**：`src/core/module_factory.cc`（入口 / `AssemblyScope` / 提交点）· 可能 `include/utils/module_group.hh`（快照访问器，取决子方案）· `test/test_module_group_assembly_scope.cc`（+1 用例）· `docs/adr/ADR-X.24-*.md`（**仅 SU**）。
- **风险**：
  - **(A)** 装配期两代并存可能让 `conflicts()` 产生**瞬时**误报（须验证 `conflicts()` 的调用时机不在装配中）。
  - **(B)** 快照/恢复是新的失效面（恢复不全会退化成 F-11 形态）。
  - **(C)** 会推翻「失败不做回滚」的既有裁决 ⇒ **须 architect 明确**，否则不建议。
- **不做**：⛔ 不改 D1/D4/D5 · ⛔ 不动组名维度的 `conflicts()`（S8）· ⛔ 不动 `addGroupMember` 的 owner 语义（S4，latent）。

## 待裁决项

| # | 待裁 | 选项 | 归属 |
|---|---|---|---|
| **Q-1** | D2 清理点 1 的新机制 | **(A)** 清理推到 commit 点 · **(B)** 失败时恢复旧代登记 · **(C)** 入口析构旧批（与「失败不回滚」冲突） | **architect**（须同时出 `ADR-X.24` 的 SU 文本） |
| **Q-2** | 本单元执行模式 | `rdd-quick`（无 delta spec）· OpenSpec change | builder P0（本单元零 spec delta ⇒ 倾向 quick） |

## metis 结论

（待跑 · 1 轮）
