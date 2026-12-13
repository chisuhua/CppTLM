# cpptlm-module-group-instance-registry-fix

**ac_sharing**: full
**source_improvement**: cpptlm-module-group-instance-registry-fix
**siblings**: []

## Why

`ModuleGroup` 的实例表是**进程级静态单表**，而 `ModuleFactory` 的生命周期 ≠ 单次装配 ⇒ F-14 四类缺口全部出在「登记/清理的作用域」上。

- **G-1 组表按名覆盖**：`registerInstance` 为 `[name] = obj`，`define` 为 `[name] = members` ⇒ 同进程两份配置定义同名组时后装配者**静默改写**前者 ⇒ 前者后续 `group:` 解析得到错误成员。
- **G-2 跨装配残留**：`instances = std::move(object_instances)` 在早退点之后（`src/core/module_factory.cc:2347`）⇒ 失败装配的析构遍历**空表**；同一 `internal_factory` 二次装配直接析构旧批对象却**不摘名** ⇒ 悬垂名（F-11 / F-12）。
- **G-3 按名误摘**：`~ModuleFactory` 逐名 `eraseInstance(name)` ⇒ 两个 factory 注册同名 `x` 时先销毁者摘掉后者的 `x`。
- **G-4 `delete` 语义冲突**：`unregisterInstance` 会 `delete`，与 `unique_ptr` 所有权冲突（**已由先行 change `cpptlm-module-group-unregister-delete-removal` 落地 D3 拆除**）。

根因不在「守卫不够严」而在**存储/清理粒度是名字而不是装配**：B-7（`ADR-X.22` V22-21）只看本次装配的 `ambiguous_names`，覆盖不到组定义覆盖、wildcard 残留、按名误摘。

决策真源 = **`ADR-X.24`（Proposed）D1/D2/D4/D5**；D3 已独立落地归档。本 change 是 `ADR-X.24` 的**实施载体**，V24-1~V24-10 即本 change 的验收判据来源。

## What Changes

**In Scope**:

- **D1 装配域**：新增 `AssemblyContext`（`include/utils/module_group.hh`）；`ModuleFactory` 持 `shared_ptr<AssemblyContext> ctx_` + 稳定 `owner_id_` + 每次 `instantiateAll` 自增的 `assembly_generation_`；父工厂在**创建子模块对象之后、`set_config` / `simulate_instantiate` 之前**把域注入子工厂（唯一注入点）；未被注入的工厂在首次 `instantiateAll` **自建域并缓存**（根）。装配期以 `thread_local` `ModuleGroup::Scope` RAII 把无参静态 API 路由到当前域；无工厂可路由时退回进程级默认表并 **WARN 一次**（D5）。
- **D2 按 `(owner, generation)` 存储与批清理**：实例条目按 `owner → generation → name` 分表；三个清理点 = `instantiateAll` **入口**清本 owner 旧代 · **失败早退整批**撤销本代 · `~ModuleFactory` 按 owner 整批摘除且**只清本 owner 的组定义**。
- **D4 域层去重 + 诊断**：合并视图按 owner 序号确定序去重（同名以**最小 owner**为准）；`conflicts()` 输出「名字 → 参与的 owner 集合」**仅供诊断**；⛔ **不**升级为硬错误（硬错误仍归 B-7 的来源粒度）。
- **D5 post-assembly 显式化**：新增 `ModuleFactory::resolveGroup` / `groupMembers` / `groupNames` / `registeredInstanceNames` 访问器；`include/utils/topology_dumper.hh` 3 处改走 `factory.*`；`test/test_config_inheritance.cc` 3 处、`test/test_tlm_unit_json_assembly.cc` 1 处改显式访问器。
- **main-spec delta（clarifying）**：`module-group-wildcard` 的「currently registered / all registered module instances」读作「**当前装配域内**；无工厂可路由 = 进程级默认表」。
- **判别用例**：V24-1 / 2a / 2b / 3 / 4 / 8 落 `test/test_module_group_assembly_scope.cc`；V24-5 复用 D3 既有证据；V24-6 / 7 / 9 / 10 为取证与变异检验。

**Out of Scope**:

- ⛔ 不改 `ADR-X.22` / `ADR-X.24` 正文与判据文本（architect 写集）· ⛔ 不转 Accepted · ⛔ 不改 `openspec/specs/**` 的正文（除本 change 的 delta 在归档时合并）· ⛔ 不改 23-ABI 冻结面（`ADR-DGPU-08` §2.4 的 4 头 + `INV-CEP-07-IC5` 的 `pcie_endpoint_ip.hh`）· ⛔ 不改 `SimModule::simulate_instantiate` 签名 / `SimModule` 尺寸 · ⛔ 不改 `ModuleGroup::resolve` 返回类型（`vector<string>`）· ⛔ 不建立实例名全局唯一性 · ⛔ 不把域层冲突升级为硬错误 · ⛔ 不处理同层重名 / 共享所有权 / 包含环（独立缺口）· ⛔ 不含 `collect()` 剪枝实现（已由 `cpptlm-tlm-unit-b7-ambiguity-implementation` 归档）· ⛔ 不重复 D3（已归档）。

## Capabilities

- **新获得**：
  - **`group:` 解析作用域可判**：组定义与实例登记按装配域隔离 ⇒ 同一进程并存的独立装配互不可见、互不覆盖。
  - **清理粒度 = 装配**：失败早退 / 二次装配 / 乱序销毁都按 `(owner, gen)` 整批处理 ⇒ 无残留名、无误摘。
  - **诊断可观测**：同域多 owner 同名经 `conflicts()` 可见（⛔ 不改变硬错误判据）。
- **行为变更（收窄）**：组/实例可见性从「进程级」收紧为「同一装配域」；post-assembly 静态读改为显式访问器（静态 API 仍保留，退回默认表时告警）。

## Impact

- **受影响文件**：`include/utils/module_group.hh`（域类型 + 分表 + 静态转发 + D3）· `include/core/module_factory.hh`（`ctx_` / `owner_id_` / `assembly_generation_` / 注入与访问器）· `src/core/module_factory.cc`（`AssemblyScope` RAII / 创建后注入 / 三处清理 / 访问器实现）· `include/core/sim_module.hh`（非 const `getInternalFactory()`）· `include/utils/topology_dumper.hh`（3 处显式取域）· `test/test_config_inheritance.cc`（3 处）· `test/test_tlm_unit_json_assembly.cc`（1 处）· `test/test_module_group_assembly_scope.cc`（新增判别用例）· `openspec/specs/module-group-wildcard/spec.md`（归档时合并 clarifying delta）。
- **冻结面**：⛔ 不涉及 `ADR-DGPU-08` §2.4 的 4 头与 `INV-CEP-07-IC5` 的 `pcie_endpoint_ip.hh` ⇒ 零 diff。
- **回滚**：单 change，无持久化格式/数据结构迁移 ⇒ revert 即回滚。⛔ 不能靠「context() 恒返回默认域」回到旧行为（`(owner, gen)` 存储一旦落地，按名覆盖/残留语义已变）。
- **风险**：注入遗漏 ⇒ 域分裂（缓解：注入点唯一 + V24-8 ②/③）· 组可见性收紧打断外部「父定义/子使用」配置（缓解：仓内配置均同文件定义 + V24-6 零回归）· 默认表回退被绕过（缓解：V24-8 ⑥ 断言装配后复位）。

## 验收标准

> 每条要求 **① 正向断言 + ②「旧实现必红」或「变异必红」**；计数用命令取，⛔ 不以「代码看起来对」替代运行。AC 编号与 `ADR-X.24` 的 V24-* 一一对应。

- [ ] **AC-1（V24-1 · G-1 组表隔离）**：A、B 两个独立装配**同时存活**，各自定义同名组 `g`（成员不同）⇒ 各自上下文 `groupMembers("g")` 各得**自己的**成员。**旧实现必红**（全局表后写覆盖）。
- [ ] **AC-2（V24-2a · 跨域隔离）**：A、B 两个独立域同时存活，各注册 `dup` 与独有实例，组 `all: ["*"]` ⇒ A 解析含 `{dup, a_only}` 且**不含** `b_only`（双向）；跨域**不互报冲突**。**旧实现必红**。
- [ ] **AC-3（V24-2b · 同域冲突诊断不升级）**：同一域下两个兄弟工厂各注册 `dup` ⇒ 域层 `conflicts()` 含 `dup` 且列出 **2 个 owner**；**同时断言 B-7 硬错误不触发**（`ambiguous_names` 不含该名 · `B7 T3` 保持绿）。**变异必红**（把 Step 6 改 owner 粒度 ⇒ 本夹具转红），详见 AC-11。
- [ ] **AC-4（V24-3 · G-2 残留）**：① 失败早退后的下一个装配；② 同一 `internal_factory` 二次 `instantiateAll` ⇒ 两次均**无幻影名 / 无重复名**（wildcard 命中计数为预期值）。**旧实现必红**（F-11 / F-12）。⛔ 不用「成功装配 → 正常析构 → 装配」作夹具（旧实现即绿）。
- [ ] **AC-5（V24-4 · G-3 误摘）**：A、B 同线程并存（B 后装配），**提前销毁 A** ⇒ B 的 `x` 与 B 的同名组 `g` **同时存活**，A 的 `a_only` 已清除。**旧实现必红**（按名误摘）。
- [ ] **AC-6（V24-5 · G-4 D3）**：复用 D3 归档 change 的既有证据（`unregisterInstance` 不 `delete` + `[[deprecated]]` + 编译诊断闸 + ASan）⇒ 本 change 不重复实现，只做**复核**。
- [ ] **AC-7（V24-6 · 零回归）**：标签集合用 `--list-tags` 动态取，含 `[json-assembly]` `[b7-ambiguity]` `[group]` `[config]` `[simmodule]` `[connection]` `[dgpu]` `[realip]` `[dgpu_soc_timing]`；已入库 5 份可运行 `group:` 配置（`configs/cpu_group.json` / `configs/example_emitter_soc.json` / `configs/wildcard_patterns.json` / `examples/demo_configs/dual_cluster_soc.json` / `examples/demo_configs/soc_cluster.json`）`rc=0`；`topology.dot` 逐字节相同（另做结构等价断言）。⚠️ `configs/soc_cluster_a.json` 不在版本库、`configs/base.json` 为片段 ⇒ ⛔ 不作判据对象。
- [ ] **AC-8（V24-7 · 冻结面）**：`ADR-DGPU-08` §2.4 的 4 头（*真实路径*：`include/tlm/gpu/pcie_endpoint_tlm.h` / `include/tlm/gpu/pcie_display_device.hh` / `include/bundles/pcie_bundles_tlm.hh` / `include/abi/cpptlm_emulator.h`）+ `INV-CEP-07-IC5` 的 `include/tlm/pcie/pcie_endpoint_ip.hh` **零 diff**，且**先断言文件存在**；`SimModule::simulate_instantiate` 签名与 `SimModule` 尺寸不变。
- [ ] **AC-9（V24-8 · 域归属）**：① 独立顶层装配前**无域** ⇒ 装配中**有域**；② 同树嵌套共享**同一域 id**；③ 并存第二个独立装配得**不同域 id**；④ 乱序销毁各自域互不污染；⑤ `DGpuBoard` 多卡 / standalone `SimModule::simulate_instantiate` / `PcieEndpointIP::set_config` 早触发三条入口各有断言；⑥ `instantiateAll` 返回后域状态复位（不吞并后续独立装配）。
- [ ] **AC-10（V24-9 · witness 复测）**：重跑 `ADR-X.22` 2026-12-13 SU 的 witness，按四选一（错误绑定 / `no-op` / PPR-15 / 其他）**如实记录**；`no-op` 合法。若结论变为**错误绑定** ⇒ 一并复核 main spec 的 `tlm-unit-cross-layer-name-uniqueness` Requirement / Scenario 标题。
- [ ] **AC-11（V24-10 · D4 契约守卫变异）**：把 B-7 的来源粒度（`LOCAL` / `ROOT(r)`）变异为 owner 粒度 ⇒ **`B7 T3`（同子树根兄弟同名 · 正控）必红**；还原后复绿。
- [ ] **AC-12（spec delta）**：`module-group-wildcard` 的 clarifying delta 经 `openspec validate --strict` 通过，并在归档时合入 main spec（Requirement 标题不变）。
- [ ] **AC-13（遗留清扫）**：本次范围内的 TODO / 半截实现 / 注释掉的代码 / 临时调试日志 / 被 skip 的测试 / 未替换的 mock / 临时 fallback 全部清零（或写明「本次不做」交用户裁决）；范围外历史遗留只记录、不趁机清理。
