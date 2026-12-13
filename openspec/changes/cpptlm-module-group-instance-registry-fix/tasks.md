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

## T11 · 收口

- [x] T11.1 遗留清扫（AC-13）：本次范围 8 文件内 TODO/FIXME/半截实现/临时日志/注释代码 = 0；静态 API 残留调用点核查（装配期 `registerInstance`/`define`/`resolve` 为 D1 设计内 + `test_module_group.cc` 5 处 D3 判别用例合法）；全部变异体已还原（`MUTATION` 计数 = 0，工作树与提交态零 diff）
- [ ] T11.2 验收报告 + 归档（verifier）· `ADR-X.24` SU 回填（architect）· improvement AC 同步（planner）
