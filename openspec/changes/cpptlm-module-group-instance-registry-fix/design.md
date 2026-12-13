# 设计 — `cpptlm-module-group-instance-registry-fix`

> 决策真源 = `ADR-X.24` D1/D2/D4/D5（Proposed）· D3 已由先行 change 落地归档。
> 本文件只写**实现落点与顺序**，不重复 ADR 的取舍理由。

## D-1 数据结构（`include/utils/module_group.hh`）

`AssemblyContext`（每个装配域一个实例，`shared_ptr` 由工厂持有/共享）：

```
instance_table_:  std::map<OwnerId, std::map<Generation, std::map<std::string, SimObject*>>>
groups_:          std::unordered_map<std::string, GroupEntry{owner, generation, members}>
```

- **实例表用 `std::map`**：遍历序确定 ⇒ D4 去重与 wildcard 扇出可复现。
- **组表用 `unordered_map`**（critic NIT3 · 2026-12-13 修正）：语义上组名顺序无意义，且**沿用旧进程级组表的遍历序类别**（旧实现即 `unordered_map`）⇒ `topology.dot` 的 group 子图输出保持稳定、可与改动前**逐字节**比对（V24-6）。
- **实例按 `(owner, gen, name)` 分表** ⇒ 同名可跨 owner 共存（替代旧的 `[name] = obj` 覆盖）。
- **组定义带 `(owner, gen)`** ⇒ 可按 owner 精确清理；域内仍按组名后写覆盖（与旧语义一致：父 Step 3 先定义、子装配后定义 ⇒ 子覆盖父）。

## D-2 归属维度（`include/core/module_factory.hh`）

| 字段 | 语义 | 初始化 |
|---|---|---|
| `owner_id_` | 工厂稳定序号（域内登记的 owner） | 构造时 `nextOwnerId()`（`static std::atomic`，单调递增） |
| `assembly_generation_` | 每次 `instantiateAll` 自增 | 0 起步，入口 `++` |
| `ctx_` | 本工厂所属装配域（`shared_ptr`） | 未注入 ⇒ 首次 `instantiateAll` 自建并缓存 |

> `assembly_context()` 恒返回缓存值（不沿 `host_` 链重算）⇒ Step 4.6 挂链后域**不翻转**。
> ⛔ 不以 `host_ == nullptr` 判根（`DGpuSoc` 由 `make_unique` 构造、`host_ != nullptr` 但仍无外层工厂可注入）。

## D-3 注入点（唯一）

`instantiateAll` Step 2 的创建循环：`create()` 返回后**立即** `set_assembly_context(ctx_)`，
**早于**同循环内的 `set_config`（`:527`）与 Step 4.5 的 `simulate_instantiate`（`:616`）。

- `PcieEndpointIP::set_config` 会在 Step 2 内触发 composite 装配（`ensure_composite_instantiated`）⇒ 依赖此早注入时序；V24-8 ⑤b 以探针 `set_config` 内读取 `assembly_context()` 断言「已注入」。
- `simulate_instantiate` 内部调 `internal_factory->instantiateAll(...)` ⇒ 此时 `ctx_` 已注入 ⇒ 嵌套与顶层**同域**（V24-8 ②）。

## D-4 静态 API 路由（`ModuleGroup::Scope`）

- `thread_local Scope{ctx, owner, generation}`，由 `instantiateAll` 的 `AssemblyScope` RAII 设置/恢复。
- 所有无参静态 API（`registerInstance` / `eraseInstance` / `define` / `addMember` / `getMembers` / `resolve` / `isInstanceRegistered` / `getRegisteredInstanceNames` / `getAllGroupNames` / `listAllGroups` / `clearAllGroups`）按 `tls.ctx != nullptr` 分流：有域走 `AssemblyContext`，无域退回进程级默认表。
- **D5 诚实计价**：无域回退时 `getRegisteredInstanceNames` / `resolve` / `getAllGroupNames` 调 `warnDefaultFallback()`（`DPRINTF(GROUP, "[WARN] ...")` 一次）⇒ ⛔ 不静默读空集。
- `clearAllGroups()` 保留（显式全清），但 `~ModuleFactory` **不再调用**它（D2 改为按 owner 精确清理）。

## D-5 三个清理点（`(owner, generation)` 粒度）

| # | 位置 | 行为 |
|---|---|---|
| 1 | `instantiateAll` **入口** | `ctx_->eraseOwner(owner_id_)` ⇒ 清本 owner 旧代登记 + 旧组（修复 F-12 二次装配悬垂名） |
| 2 | **失败早退** | `AssemblyScope` 析构：`committed == false` ⇒ `ctx_->eraseGeneration(owner, gen)` 整批撤销本代（修复 F-11 单名残留） |
| 3 | `~ModuleFactory` | `ctx_->eraseOwner(owner_id_)` ⇒ 整批摘本 owner 实例 + **只清本 owner** 的组（消除嵌套析构抹全表） |

> **commit 语义**：`instances = std::move(object_instances)` 成功后置 `committed = true`（对象存活 ⇒ 登记不撤）。
> 注意 `fail_hard` 路径（Step 5/7/8）可能 `return !connection_failed` 时对象仍在 `instances` 里 ⇒ 属「对象存活但返回 false」的既有语义 ⇒ **仍算 commit**（登记与存活对象一致）。

## D-6 D4 去重与诊断

- `registeredInstanceNames()`：按 owner 升序遍历，同名以**最小 owner** 为准（`std::set` 去重），返回域内合并视图（供 wildcard 展开）。
- `conflicts()`：名字 → 参与的 owner 集合（仅 ≥2 owner）；**仅供诊断**（`DPRINTF` / topology dump 标注）。
- ⛔ 域层冲突**不得**升级为硬错误：硬错误仍由 B-7 按来源粒度（`LOCAL(F)` / `ROOT(r)`）判定 ⇒ V24-10 以「改来源粒度」变异守住（否则现绿正控 `B7 T3` 转红）。

## D-7 post-assembly 显式化（D5）

- 新增工厂访问器：`resolveGroup` / `groupMembers` / `groupNames` / `registeredInstanceNames`，**只读** `ctx_`。
- 调用点改造（命令取全量，⛔ 不靠人工枚举）：
  - `include/utils/topology_dumper.hh` 3 处（`getAllGroupNames` / `getMembers`）→ `factory.groupNames()` / `factory.groupMembers()`。
  - `test/test_config_inheritance.cc` 3 处 `resolve` → `factory.resolveGroup`。
  - `test/test_tlm_unit_json_assembly.cc` 1 处 `getRegisteredInstanceNames` → `factory.registeredInstanceNames`。
  - `src/main.cpp:170` 经 `TopologyDumper::dumpToDot(factory, ...)` 间接取值 ⇒ 随 dumper 改造覆盖，无需直接改。

## D-8 文件清单

```
include/utils/module_group.hh     域类型 + 分表 + 静态转发 + D3（已落地）
include/core/module_factory.hh    ctx_ / owner_id_ / assembly_generation_ / 注入与访问器
include/core/sim_module.hh        非 const getInternalFactory()（注入入口）
src/core/module_factory.cc        AssemblyScope RAII / 创建后注入 / 三处清理 / 访问器实现
include/utils/topology_dumper.hh  3 处显式取域
test/test_config_inheritance.cc   3 处显式访问器
test/test_tlm_unit_json_assembly.cc 1 处显式访问器
test/test_module_group_assembly_scope.cc  新增判别用例（V24-1/2a/2b/3/4/8）
```

## D-9 witness 四选一复测（V24-9 / AC-10 · 2026-12-13）

> 口径 = `ADR-X.22` 2026-12-13 SU 的 counterfactual：「去掉守卫 ⇒ 产生错误绑定」四选一
> （错误绑定 / `no-op` / PPR-15 / 其他）。⛔ 如实记录，不得为凑结论改写四选一。

**复测方法**：临时移除 B-7 守卫（`src/core/module_factory.cc` 的 src/dst 两处
`fail_hard("group: 引用命中跨层同名实例 …")`）⇒ 增量重建 ⇒ 跑 `B7 T10`（**同一物理拓扑**，
只差「哪一层用 `group:` 引用」）⇒ 还原并复绿。

**实测结果（guard 移除态）**：

| 视角 | 拓扑 | 装配 | stderr | 判定 |
|---|---|---|---|---|
| inner | 壳的 inline `connections` 引用该名 | `r.ok == true` | 空 | 不歧义（per-factory 语义成立） |
| outer | **外层**用 `group:` 引用该名（重复实例**只在嵌套壳内**） | `r.ok == true` | **空** | 连接被**静默丢弃** |

⇒ **witness 四选一 = `no-op`**（与 `ADR-X.22` 2026-12-13 SU 的 `no-op` 结论**一致**）。

**结论外溢**：AC-10 的「若结论变为**错误绑定** ⇒ 一并复核 main spec 的
`tlm-unit-cross-layer-name-uniqueness` Requirement / Scenario 标题」分支**不触发** ⇒
main spec `:181` / `:196` 维持现状（`:196` 的「跨壳错连未被关闭」仍归 `ADR-X.22` F-14）。

**为何仍是 `no-op`（机制说明）**：`ModuleGroup::resolve` 仍返回**字符串**（本 change ⛔ 未改
返回类型），Step 6 仍在**当前 factory 的局部表**按名查找 ⇒ 嵌套壳内的实例名在顶层查不到 ⇒
连接被丢弃。本 change 把 resolve 的**数据源**从进程级全局表换成**当前装配域**（`D1`），
但**查找与绑定语义未变** ⇒ witness 前提未被本次改动动摇。

**附记（非 witness 口径）**：`B7 T1` 形态的 `dst` 是 TlmUnit Packet 端口 ⇒ 即使移除守卫，
**跨平面闸**先触发（stderr = 「跨平面连接被拒（TlmUnit Packet 端口 ↔ 非 TlmUnit 端口）」）
⇒ 该形态落在「PPR-15」类而**非** `no-op`；这由**端点类型**决定，与守卫语义无关 ⇒
witness 复测须用 SU 口径形态（`B7 T10` outer：非 TlmUnit 对端）。

## D-10 风险与缓解（实现面）

| # | 风险 | 缓解 |
|---|---|---|
| R1 | 注入遗漏 ⇒ 子工厂自建域（域分裂） | 注入点唯一（创建后立即）；V24-8 ② 断言嵌套同域 |
| R2 | 组可见性收紧打断外部配置 | 仓内配置均同文件定义；V24-6 零回归 + `topology.dot` 比对 |
| R3 | 默认表回退被绕过 | V24-8 ⑥ 断言装配后 `currentContext() == nullptr`；赋值点全在 `AssemblyScope` 内 |
| R4 | 遍历序漂移影响输出 | 合并/去重按 owner 序号排序（`std::map`）；V24-6 逐字节比对 |
| R5 | 失败路径 `fail_hard` 与 commit 语义混淆 | D-5 注释写明「对象存活 ⇒ commit」；V24-3 用 Step 2 早退（对象被析构）作判别 |

## D-11 critic 遗留（2026-12-13 · `plan, build` 档 · APPROVE_WITH_CONDITIONS · 0 BLOCKER）

> critic 结论：`mergeable: yes` · `scope_exceeded: true` · **0 BLOCKER** · 8 SHOULD_FIX · 5 NIT。
> 逐条处置见 `.rddf/reviews/cpptlm-module-group-instance-registry-fix-verify.md` §八。
> ⛔ **BLOCKER = 0 ⇒ 不触发复审**（本 change 评审预算 2 轮，仅用 1 轮）。

### D-11.1 本轮已修（实现补齐 / 注释对齐 / delta 措辞）

| finding | 处置 |
|---|---|
| **S2** 失败早退的整批撤销只覆盖实例表、组表不撤 | `AssemblyContext::eraseGeneration` 同时撤该 `(owner, gen)` 的组条目（组条目带 owner/gen ⇒ 可精确撤）⇒ 与 `design.md` 的「整批撤销本代」措辞一致；新增判别用例 `V24-3c`（失败点位于 Step 3 **之后** ⇒ 覆盖原缺口）。**变异必红已取证**：移除组清理循环 ⇒ `V24-3c` FAILED（`groupNames()` 残留失败代的组） |
| **S3** `clearAllGroups()` 路由分支被静默扩大为「整域全清」 | 路由分支改调新增的 `AssemblyContext::clearGroups()`（**只清组表**）+ 路由时**不碰**默认表 ⇒ 与默认分支**对称**；`clearAll()` 保留「域级全清」语义并加显式注释 |
| **S5** D5 的「静默降级必须可诊断」只覆盖 3 个 API | `warnDefaultFallback` 扩到 `getMembers` 与 `isInstanceRegistered`（⛔ 不得静默读空集 —— `getMembers` 恰是本 change 迁走的读口） |
| **S6** delta 正文「组定义同样按 `owner` 存储」与实现不符（归档会冻错契约） | delta 正文改为「组定义同样**带** `(owner, generation)` 归属，但组在域内按**组名单键**存储（同名组**后定义者覆盖**先定义者）」；Requirement **标题不变** |
| **S7** 在效 main spec `tlm-unit-assembly-surface` 的机制括注过期（指向已删的单名 `eraseInstance`） | 本 change 的 delta 增补第二个 capability 的 MODIFIED（`tlm-unit-assembly-hook-failure`）：**标题与 SHALL 不变**，仅把机制括注更新为「按 `(owner, generation)` 整批撤销（撤销范围**不少于**单名撤销）」 |
| NIT 1 / NIT 2 / NIT 3 / NIT 4 / NIT 5 | 措辞对齐：「同名去重 + 输出序 `(owner, gen, name)` 升序」（⛔ 非指针选择语义）·「输出**集合**等价 + 顺序改为确定性升序」（2 处）· 组表用 `unordered_map`（D-1 修正）· `assembly_context()`（公开符号名）· B-7 判定点注释改为「当前装配域」（⛔ 非「全局实例表（按名覆盖）」） |

### D-11.2 登记为 backlog（⛔ 本轮不做 —— 需 architect 决策 / 范围外 / latent）

| finding | 登记理由 | 建议归属 |
|---|---|---|
| **S1** 二次装配**失败**时，旧批对象仍存活但其登记已被入口 `eraseOwner` 清掉 ⇒ `getAllInstances()` 与 `registeredInstanceNames()` 两个视图不自洽 | 修它需要**新增机制**（失败时恢复旧代登记 / 把清理推到 commit 点 / 入口同时析构旧批）⇒ 属 **ADR 层决策**（`ADR-X.24` D2 的三个清理点已定稿），⛔ builder 不得单方面扩机制。窗口**窄**（仅「装配 2 失败且不再装配」的期间，且该工厂处于废弃态）⇒ 如实登记，不静默 | architect（`ADR-X.24` Status Update 登记已知缺口，或后续 change） |
| **S4** `addGroupMember` 往已存在的组加成员时保留原 owner ⇒ B 加的成员归属 A ⇒ `eraseOwner(B)` 清不掉、`eraseOwner(A)` 误清 B 的成员 | **零生产调用点**（latent）⇒ 修它需改 `GroupEntry` 的 owner 语义（单 owner → owner 集合）⇒ 中等成本的结构改动。登记为已知缺口 | 后续 change（与 S1/S8 合并考虑） |
| **S8** G-1 的核心形态（**组名覆盖**）在域层完全不可观测（`conflicts()` 只统计实例名） | 扩 `conflicts()` 到组名维度 = **扩 `ADR-X.24` D4 的决策面** ⇒ ⛔ 需 architect 决策；且组表当前只存「最后定义者」⇒ 需加覆盖历史 | architect（D4 范围评估） |
| 范围外既有缺陷：`topology_dumper.hh:111` 对 `factory.getInstance(member)` **无空指针保护** | critic 已标 `scope_exceeded: true`；本 change 把 dumper 输入从进程全局组表**收窄**到装配域 ⇒ 暴露面**减小**但未消除（嵌套壳的组成员仍不在顶层 factory 实例表里） | 既有 backlog（`ADR-X.24` F-14 同族） |
