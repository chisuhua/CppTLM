# 任务 — `cpptlm-module-group-instance-registry-fix`

> 判据来源 = `ADR-X.24` V24-1~V24-10 → proposal 的 AC-1~AC-13。
> ⛔ 每条「实现」项须配「旧实现 / 变异必红」的取证（见 `## 取证`）。

## T1 · 域类型与分表（`include/utils/module_group.hh`）

- [x] T1.1 `AssemblyContext`：`instance_table_` 按 `owner → generation → name`（`std::map` 保序）
- [x] T1.2 组定义 `GroupEntry{owner, generation, members}`
- [x] T1.3 `eraseInstance` / `eraseGeneration` / `eraseOwner` / `clearAll`
- [x] T1.4 `registeredInstanceNames()`（owner 升序去重，同名取最小 owner）
- [x] T1.5 `conflicts()`（诊断面：名字 → ≥2 owner；⛔ 不升级硬错误）
- [x] T1.6 静态 API 全部按 `tls.ctx` 分流到域 / 退回默认表
- [x] T1.7 D5 无域回退 `warnDefaultFallback()` 一次告警
- [x] T1.8 D3 语义（`unregisterInstance` 不 delete + `[[deprecated]]`）保持

## T2 · 工厂归属与注入（`include/core/module_factory.hh` · `src/core/module_factory.cc`）

- [x] T2.1 `owner_id_`（构造时原子单调分配）
- [x] T2.2 `assembly_generation_`（每次 `instantiateAll` 自增）
- [x] T2.3 `ctx_` + `set_assembly_context` / `assembly_context`
- [x] T2.4 未注入 ⇒ 首次 `instantiateAll` 自建并缓存（⛔ 不以 `host_` 判根）
- [x] T2.5 创建后**立即**注入子工厂（早于 `set_config` / `simulate_instantiate`）
- [x] T2.6 `sim_module.hh` 非 const `getInternalFactory()`

## T3 · 三处清理点

- [x] T3.1 入口 `eraseOwner(owner_id_)`（清旧代 + 旧组）
- [x] T3.2 `AssemblyScope` RAII：`committed == false` ⇒ `eraseGeneration`
- [x] T3.3 成功路径 `committed = true`
- [x] T3.4 `~ModuleFactory` 按 owner 整批摘（⛔ 不再 `clearAllGroups()`）
- [x] T3.5 删除 B-4 的单名 `eraseInstance` 撤销点（改由整批回滚）

## T4 · post-assembly 显式化（D5）

- [x] T4.1 工厂访问器 `resolveGroup` / `groupMembers` / `groupNames` / `registeredInstanceNames`
- [x] T4.2 `topology_dumper.hh` 3 处改 `factory.*`
- [x] T4.3 `test_config_inheritance.cc` 3 处改 `factory.resolveGroup`
- [x] T4.4 `test_tlm_unit_json_assembly.cc` 1 处改 `factory.registeredInstanceNames`

## T5 · 判别用例（`test/test_module_group_assembly_scope.cc`）

- [x] T5.1 V24-1 组表按域隔离
- [x] T5.2 V24-2a 跨域隔离（含不互报冲突）
- [x] T5.3 V24-2b 同域多 owner 同名（真实嵌套兄弟）⇒ `conflicts()` 2 owner 且装配成功
- [x] T5.4 V24-3 ① 失败早退无残留 + ② 二次装配无悬垂名
- [x] T5.5 V24-4 提前销毁 A 不误摘 B
- [x] T5.6 V24-8 域自建 / 独立 / 嵌套共享 / `set_config` 早注入 / standalone / 复位
- [x] T5.7 构建 + `[assembly-scope]` 全绿（6 例 / 43 assertions）
- [x] T5.8 **V24-3c**（critic S2 引入）：失败早退点位于 Step 3「解析 groups」**之后**（嵌套壳装配失败）⇒ 组定义同批撤销（`groupNames()` / `groupMembers()` / `registeredInstanceNames()` 均空）

## T6 · 变异 / 旧实现必红（取证）

- [x] T6.1 V24-3 变异（两处独立）：① 禁 `AssemblyScope` 回滚 ⇒ `registeredInstanceNames().empty()` **必红**（`ok1` 残留）；② 禁入口 `eraseOwner` ⇒ `== {"r2"}` **必红**（`{"clean","r2"}`）—— 还原后复绿
- [x] T6.2 V24-10 变异：来源粒度 → owner 粒度 ⇒ **`B7 T3` 必红**（`group: 引用命中跨层同名实例 'm' ⇒ 跨壳错连（拒绝）`）—— 还原后复绿

## T7 · 零回归（V24-6 / AC-7）

- [x] T7.1 标签集合 `--list-tags` 动态取，含 `[json-assembly]` `[b7-ambiguity]` `[group]` `[config]` `[simmodule]` `[connection]` `[dgpu]` `[realip]` `[dgpu_soc_timing]` 全绿（272/55 · 49/12 · 54/9 · 417/60 · 184/44 · 14/7 · 239/58 · 366/51 · 12024/37）
- [x] T7.2 已入库 5 份 `group:` 配置：4 份 `rc=0` + `dual_cluster_soc` pre-existing `rc=1`（`.out/.err` 与基线逐字节同）
- [x] T7.3 `topology.dot` 逐字节相同（4 份可比配置）+ 结构等价（nodes/edges/subgraphs 集合相同）

## T8 · 冻结面（V24-7 / AC-8）

- [x] T8.1 5 真实路径存在性断言 + 零 diff（`git diff --quiet HEAD` 全 zero-diff）
- [x] T8.2 `SimModule::simulate_instantiate` 签名 / `SimModule` 尺寸不变（diff 仅新增非 const `getInternalFactory()` 重载，无成员变量）

## T9 · witness 复测（V24-9 / AC-10）

- [x] T9.1 重跑 `ADR-X.22` 2026-12-13 SU 的 witness ⇒ **`no-op`**（移除守卫后 outer 视角装配成功 + stderr 空 ⇒ 连接静默丢弃），与 SU 结论一致 ⇒ 不触发「复核 main spec `:181`/`:196`」分支（详见 `design.md` §D-9）

## T10 · spec delta（AC-12）

- [x] T10.1 `module-group-wildcard` clarifying delta（Requirement 标题不变）
- [x] T10.2 `openspec validate --strict` 通过
- [x] T10.3 **S6 修正**：delta 正文「组定义同样按 `owner` 存储」⇒ 改为「**带** `(owner, generation)` 归属 + 域内按组名单键、后写覆盖」（避免归档冻错契约）
- [x] T10.4 **S7 增补**：delta 增第二个 capability `tlm-unit-assembly-surface`（MODIFIED `tlm-unit-assembly-hook-failure`）⇒ 机制括注更新为「按 `(owner, generation)` 整批撤销」（标题与 SHALL 不变）

## T11 · 收口

- [x] T11.1 遗留清扫（AC-13）：本次范围 8 文件内 TODO/FIXME/半截实现/临时日志/注释代码 = 0；静态 API 残留调用点核查（装配期 `registerInstance`/`define`/`resolve` 为 D1 设计内 + `test_module_group.cc` 5 处 D3 判别用例合法）；全部变异体已还原（`MUTATION` 计数 = 0，工作树与提交态零 diff）
- [x] T11.2 验收报告落盘：`.rddf/reviews/cpptlm-module-group-instance-registry-fix-verify.md`（13 / 13 AC pass · 4 处变异必红 · critic 8 SHOULD_FIX + 5 NIT 逐条应答）
- [x] T11.3 归档：`openspec archive cpptlm-module-group-instance-registry-fix`（**默认合并** delta ⇒ `module-group-wildcard` + `tlm-unit-assembly-surface` 两份 main spec 更新并入库；归档目录按 `.gitignore:64` 不入库）
- [x] T11.4 **跨角色交办**：`ADR-X.24` 的 `## Status Update` 回填（**architect** 写集）—— ✅ 已完成（2026-12-13/14 · architect 阶段）：实施落地记录 + AC 映射（**弱化映射**注）+ delta 评估 + **逐条判据取证等级表** + 三处取证缺口 + 3 项 backlog 按可达性分档 + `## Status` 行描述更新（行末 `— Proposed` 未动 ⇒ 索引零变化）+ 判据逐条勾选（11/11）+ 2026-12-14 builder 补夹具闭合记录。审稿链 = oracle 3 轮（REJECT → REJECT → **APPROVE** · 0 BLOCKER）。
- [x] T11.5 **跨角色交办**：improvement `cpptlm-module-group-instance-registry-fix.md` 的 AC 状态同步（**planner** 写集）—— ✅ 已完成（2026-12-14 · planner 阶段）：AC-1~AC-7 逐条勾选 + **实测证据载体**逐条注 + 新增「已知缺口与交办」段（G-1 交接包载体错配 / G-2 change AC 弱化差异 / G-3 `ADR-X.22` 残余回填（architect）/ G-4 转 Accepted 待 user 裁决 / G-5 三项 critic backlog 待 architect 决策）+ front-matter 状态与 `.rddf/improvement-suggestions.md` 登记行同步为「✅ 已实施」（附未闭合限定）。

## T12 · critic finding 处置（2026-12-13 · `plan, build` 档 · APPROVE_WITH_CONDITIONS · 0 BLOCKER）

> 逐条应答见 `.rddf/reviews/cpptlm-module-group-instance-registry-fix-verify.md` §八；处置明细见 `design.md` §D-11。
> ⛔ **BLOCKER = 0 ⇒ 不触发复审**（本 change 评审预算 2 轮，仅用 1 轮）。

- [x] T12.1 **S2**（组定义未同批撤销）⇒ `eraseGeneration` 同时撤该 `(owner, gen)` 的组条目 + 新增判别用例 `V24-3c`；**变异必红已取证**：移除该组清理循环 ⇒ `V24-3c` **FAILED**（`REQUIRE( f.groupNames().empty() )` → `false`，失败代定义的组 `g` 残留）⇒ 还原后与 HEAD 零 diff
- [x] T12.2 **S3**（`clearAllGroups` 语义被静默扩大）⇒ 路由分支改调新增的 `AssemblyContext::clearGroups()`（只清组表）+ 路由时不碰默认表 ⇒ 与默认分支对称
- [x] T12.3 **S5**（D5 告警只覆盖 3 个 API）⇒ `warnDefaultFallback` 扩到 `getMembers` + `isInstanceRegistered`
- [x] T12.4 **S6**（delta 正文与实现不符）⇒ 见 T10.3
- [x] T12.5 **S7**（main spec 机制括注过期）⇒ 见 T10.4
- [x] T12.6 **NIT 1~5**（措辞对齐 5 处）⇒ 注释修正（`同名去重 + 升序` · `集合等价 + 顺序升序` ×2 · `unordered_map` 组表 · `assembly_context()` · B-7 判定点「当前装配域」）
- [x] T12.7 **S1 / S4 / S8** ⇒ **登记为 backlog**（`design.md` §D-11.2）：修它们需新增机制或扩 `ADR-X.24` D4 决策面 ⇒ ⛔ builder 不得单方面扩；范围外既有缺陷（`topology_dumper.hh:111` 空指针保护）另记既有 backlog
