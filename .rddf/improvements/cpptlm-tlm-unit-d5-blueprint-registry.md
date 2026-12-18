---
name: cpptlm-tlm-unit-d5-blueprint-registry
priority: P1
phase: phase-1
category: core-impl
type: feature
主题: 通用基础架构 (事务/错误/复位/拓扑/metrics) v1.2 治理完成
依赖:
  - doc16 §3.6
  - cpptlm-tlm-unit-blueprint-base-container-migration
  - cpptlm-tlm-unit-blueprint-contract-gate
来源: "doc16 §3.6（D5 类型级蓝图注册表 / V16-6）+ `docs/architecture/18-tlm-unit-blueprint-registry-design.md`（v0.3）+ `.rddf/reviews/18-tlm-unit-blueprint-registry-design.md`（architect 设计交办）"
生成时间: 2026-12-17
状态: "✅ **已实施并归档**（2026-12-18 · change 归档为 `openspec/changes/archive/2026-12-18-cpptlm-tlm-unit-d5-blueprint-registry/`；验收报告 `.rddf/reviews/cpptlm-tlm-unit-d5-blueprint-registry-verify.md` 7/7 AC PASS；实现 `17fc0f71`；doc16 V16-6 回填待 architect）"
roadmap_ref:
  project_id: 通用基础架构 (事务/错误/复位/拓扑/metrics) v1.2 治理完成
  phase: phase-1
---

# cpptlm-tlm-unit-d5-blueprint-registry

**主题**: 通用基础架构 (事务/错误/复位/拓扑/metrics) v1.2 治理完成

## 架构依据

- 真源：`docs/architecture/16-tlm-unit-subtopology-system-design.md` §3.6（类型级蓝图注册表）+ §7 **V16-6**（当前唯一未勾 V16 判据：同一蓝图实例化 ≥2 次，两实例内部状态互不串扰、端口各连各的）。
- 架构设计：`docs/architecture/18-tlm-unit-blueprint-registry-design.md`（v0.3，Draft；critic `APPROVE_WITH_CONDITIONS`，0 BLOCKER，mergeable: yes）与审稿记录 `.rddf/reviews/18-tlm-unit-blueprint-registry-design.md`。
- 既有基座：D1 蓝图契约闸（V16-4）与 D3-α 蓝图基座/三入口迁移已归档；`include/utils/blueprint_contract.hh` 已有 `validate_blueprint` / `load_blueprint` / `copy_blueprint_instances`。
- 关键边界（R2/R3 解耦）：`ComputeCluster` / `TpcCluster` / `GpcCluster` / `GpuCluster` 的 `cu_template` 是 **R2 子原型复制**，不接入类型级 registry 回退链（否则 `cu_template=""` 递归套娃至 `MAX_DEPTH`）；**R3 单槽容器自蓝图**由 `CepMeshInterconnect` 作为 D5 唯一生产消费点。

## 范围

- **In Scope**：
  - `ModuleFactory` 静态类型级蓝图注册表：`registerBlueprint` / `getBlueprint` / `unregisterBlueprint`。
  - 最小纯 helper `resolve_blueprint_path`（显式非空 > registry 默认；显式空抑制默认；均无 `nullopt`）。
  - `CepMeshInterconnect` 接入解析优先级与生效路径观测（`template_path()`）；`set_config` 静态准入不变。
  - 真实容器多实例隔离取证（`CepMeshInterconnect` 同蓝图两实例 + `ComputeCluster cu_count=2`）与 V16-6a~f 判据。
  - `openspec/specs/tlm-unit-assembly-surface/spec.md` 的 ADDED delta：`tlm-unit-blueprint-registry`。
  - 实施验收后交 architect 回填 doc16 **V16-6** 与 §3.6 / §5 D5 / §7 状态。
- **Out of Scope**：
  - ⛔ 不把 `ComputeCluster` / `TpcCluster` / `GpcCluster` / `GpuCluster` 的 `cu_template` 接入 registry；不改这些容器蓝图解析代码。
  - ⛔ 不给 `ComputeCluster` / `ApuSoC` 等未 opt-in 容器新增 `params.template`；`ApuSoC` 双槽（`cpu_topology` / `gpu_topology`）保持显式，注册 blueprint 成功但不被消费。
  - ⛔ 不为既有容器注册官方默认蓝图；不新增生产容器类型；不引入 `BlueModule` 命名/新容器基类。
  - ⛔ 不做 D3-β / P5 / P6 / D6；不改外部 ChStream 平面；不改蓝图 JSON 格式与 `JsonIncluder` include 语义；不改 D1 契约校验规则。
  - ⛔ 不提供 `#T` 自动键宏（`REGISTER_BLUEPRINT`）或 RTTI 键。

## Why

doc16 **V16-6** 仍未闭合：`ModuleFactory` 只有模块类型注册表，没有蓝图类型默认路径注册表；`CepMeshInterconnect` 只认显式 `params.template`，无默认蓝图解析；现有 `test_simmodule_gpu_hierarchy.cc` 仅断 `cu0`/`cu3` 存在，缺状态隔离与端口对偶断言；`copy_blueprint_instances` 只测 JSON 形状。需要落地「类型级默认蓝图 + 实例覆盖」机制，并以真实容器取证同一蓝图 ≥2 实例互不串扰。

## What Changes

- **Registry API**（`include/core/module_factory.hh` 及如需 `.cc`）：键 = JSON `type` 短名（如 `"CepMeshInterconnect"`）；同 `(type, path)` 幂等；同 type 异 path **先检后插**、运行期抛 `std::runtime_error`（消息含 type 与两个 path，抛错不改表且旧值保持）；空 type/path 抛 `std::invalid_argument`；注册期不做文件存在检查；`getBlueprint` 未注册/空串返回 `nullopt`；`unregisterBlueprint` 未注册/空串返回 `false`；API 不校验 type 是否在模块注册表内（未知短名/FQ 字符串按普通键处理，不自动归一/别名）；进程/链接镜像级作用域（与既有静态注册表同口径）。
- **解析 helper**（固定落点 `include/utils/blueprint_contract.hh`，分段注释）：`resolve_blueprint_path(explicit_present, explicit_value, registered_default)` 纯函数；显式非空 > 默认；显式空抑制默认；`optional("")` 默认归一为无默认；全象限单测。
- **生产消费点**：`CepMeshInterconnect` 在 `set_config` 静态记录 `template` 显式性（不读可变 registry 判定未知参数；每次 `set_config` 重置显式标志与生效路径，避免旧值残留）；`simulate_instantiate` 按「显式非空 > registry 默认 > 无（保持早退）」解析一次并写入持久生效成员后 `load_blueprint`；`template_path()` 返回该成员（装配后为生效路径；装配前为显式值或空串；装配失败/`unregisterBlueprint` 不污染下一次 `set_config`）。
- **测试**：新增 `test/test_tlm_unit_blueprint_registry.cc`（`test/CMakeLists.txt` 已 GLOB 自动收录源文件，无需改源列表；仅按需增 `add_test` 命名的 ctest 项）：V16-6a~f 实现容器取证、external label 顶层唯一前置、正控、既有行为逐条回归、卫生/`--list-types` 对账、递归回归、RAII 清理、根 `ModuleFactory::instantiateAll` 全路径（省略 params / `params:{}` / 空 template / 非空覆盖）、多次 `set_config` 清理、非法 `template` 类型负例、默认路径不存在失败与恢复、生产代码零 `registerBlueprint` 基线。
- **契约**：main spec `tlm-unit-assembly-surface` ADDED `tlm-unit-blueprint-registry`（delta）。
- **交接**：实施验收后由 architect 勾 doc16 V16-6 并同步 §3.6 / §5 D5 / §7；能力宣称边界 = V16-6 闭合仅证蓝图多实例隔离，生产类型级默认使用（官方默认 / 第二消费点）不在 V16-6 内（O-2 / O-3）。

## Capabilities

- `ModuleFactory::registerBlueprint/getBlueprint/unregisterBlueprint` 类型级默认蓝图注册与查询；冲突 fail-loud 且不改表；测试可清理。
- `resolve_blueprint_path` 统一优先级语义：显式非空覆盖默认；显式空抑制默认；无默认时保持旧行为。
- `CepMeshInterconnect` 无 `template` 时消费类型默认并可观测生效路径；显式/空/未注册语义可机判。
- 同一蓝图 ≥2 真实容器实例：内部工厂/对象/状态独立（双向断言），端口各自绑定独立对端且注入不串扰（正控防假绿），既有 R2 容器语义零回归。

## Impact

- **实现**：`include/core/module_factory.hh`（+ `src/core/module_factory.cc` 如需）· `include/utils/blueprint_contract.hh`（固定落点，分段注释）· `include/tlm/cep/cep_mesh_interconnect.hh`（+ `.cc` 如需）· 不改 `ComputeCluster`/`TpcCluster`/`GpcCluster`/`GpuCluster`/`ApuSoC` 蓝图解析。
- **测试/契约**：新增 `test/test_tlm_unit_blueprint_registry.cc` + ctest；`openspec/specs/tlm-unit-assembly-surface/spec.md` ADDED requirement delta；回归 `[tlm_unit][blueprint]` · `[simmodule][gpu]` · `[cep][e2e][mesh]` · `[e2e][config][new-configs]` · `blueprint_contract_check`。
- **风险**：静态 map 测试间污染（RAII snapshot/restore；冲突用例运行期调用避免静态初始化 `std::terminate`）；伪隔离（共享 JSON/工厂/端口/static 状态）；`exposed` external label 顶层全局唯一（同名硬错误，两实例须互异 label）；测试路径受 `ctest` cwd 影响（`CPPTLM_SOURCE_DIR` 绝对路径）；跨 DSO 注册表不共享。
- **回滚**：单 change 可 revert（注册表 API + `CepMeshInterconnect` 解析分支 + 测试 + spec delta；未注册默认蓝图时行为与现状等价）。

## Acceptance

- [ ] **AC-1（V16-6a 注册表 API 与冲突）**：`registerBlueprint` 同 `(type,path)` 幂等；同 type 不同 path 运行期 fail-loud（消息含 type 与两个 path，抛错不改表且旧值保持）；空 type/path 抛 `std::invalid_argument`；`getBlueprint` 未注册/空串返回 `nullopt`、已注册返回原串；`unregisterBlueprint` 未注册/空串返回 `false`、已注册返回 `true`；键 = JSON `type` 短名（未知短名/FQ 不归一，按普通键处理）；`./a.json` 与 `a.json` 判不同 path 冲突；注册不存在路径仅装配期报错且消息含路径；冲突用例运行期调用；`resolve_blueprint_path` 全象限单测（含 `optional("")` 归一为无默认）。
- [ ] **AC-2（V16-6b 生产消费与解析优先级）**：经根 `ModuleFactory::instantiateAll` 全路径覆盖：省略 `params` / `params:{}` ⇒ 使用注册默认并装配成功；显式非空 `template` 覆盖默认；显式空 `template` 抑制默认并保持早退；`unregisterBlueprint` 后恢复「无 template 不装配」；`template_path()` 返回生效路径且 `internal_factory` 内部实例来自该蓝图；多次 `set_config`（非空→省略 / 非空→空 / 空→非空）不残留旧 `template_path_`；`template` 为非字符串（null/数字/对象）⇒ `ParamValidationError`（不得回退默认）；默认路径不存在 ⇒ 根装配返回 `false` 且 stderr/异常消息含路径，registry 保持不变、后续合法实例可装配；`ComputeCluster`/`ApuSoC` 写 `template` 仍 unknown-parameter 拒绝；`ApuSoC` 注册不被消费，仍按 `cpu_topology`/`gpu_topology` 显式装配。
- [ ] **AC-3（V16-6c 状态隔离，真实容器 + 双向断言）**：至少一条 `CepMeshInterconnect` 两实例**均不写 `template`**、由一次类型级默认注册驱动的场景（独立两次 `load_blueprint`），断 `&getInternalFactory()` 不同、内部对象地址/`getStableId()` 不同；A 改状态 → A 已变且 B 不变，B 改状态 → B 已变且 A 保持；修改 A 的内部实例参数/状态不影响 B；`ComputeCluster cu_count=2` 仅覆盖 `copy_blueprint_instances` JSON 值拷贝语义（一次加载+拷贝），同样断内部对象隔离；全部经生产 `load_blueprint` + `internal_factory->instantiateAll` 路径（禁手工 `new` 子叶）；明确 stateful 叶/夹具类型、状态字段与 RAII 清理方式。
- [ ] **AC-4（V16-6d 端口对偶隔离 + 正控）**：两实例 external label 互异（同名在根 `instantiateAll` 返回 `false` + 错误信息含「exposed external label 跨顶层重复」，作为前置子项）；各自绑定独立对端（`PortPair`/端口地址互异）；测试固定 N（如 3）、明确注入端口与 `Packet*` acquire/release 成对；向 A 注入 N 笔 ⇒ 先断言 A 对端计数 == N（正控），再断言 B 对端 == 0；反向向 B 注入 N 笔 ⇒ B == N、A 保持 N；显式/层级端口路径（禁裸名通配/`group:`）；事务排空后 `PacketPool::current_usage()` 回到**测试开始前记录的基线**（不硬编码 0）。
- [ ] **AC-5（V16-6e 零回归与既有行为保持）**：逐条验证（区分直接 `simulate_instantiate` 抛异常 vs 根 `instantiateAll` 返回 `false` + stderr）：`ComputeCluster` 无 `cu_template` silent no-op（`test/test_tlm_unit_blueprint_contract.cc:165-176`）；`TpcCluster` 无 `cu_template` 抛错；`GpcCluster`/`GpuCluster` 透传有可观测断言；`CepMeshInterconnect` 无 template/未注册不装配；`ApuSoC` 无 topology 空装配；临时注册 `ComputeCluster` 默认 + `cu_count=2` 不得递归；生产代码（`include/` + `src/`）零 `registerBlueprint` 调用且干净状态下 `getBlueprint("CepMeshInterconnect") == nullopt`；`[tlm_unit][blueprint]`、`[simmodule][gpu]`、`[cep][e2e][mesh]`、`[e2e][config][new-configs]`、`blueprint_contract_check` 全绿。
- [ ] **AC-6（V16-6f 卫生与可机判边界）**：测试 RAII snapshot/restore 且结束后 `getBlueprint` 回原值（原值 `nullopt` → `unregister`，有旧值 → 恢复旧值，恢复不触发冲突）；测试夹具 `registerModule` 后 RAII `unregisterModule`，进程内 `getRegisteredTypes()` 无残留未知类型；单跑/全量/乱序一致；测试类型名不含 `poc` 子串；临时蓝图不在 `configs/templates|interconnect`；路径用 `CPPTLM_SOURCE_DIR`/绝对路径（`ctest` cwd 无关）；`--list-types --json` 变更前后差集为空且生产注册头无新增类型；无新 `TlmUnit` 继承 / 无外部 Packet 平面改动 / 无 `BlueModule` 命名。
- [ ] **AC-7（契约/同步/交接）**：builder P0 补齐 `.openspec.yaml` + `specs/tlm-unit-assembly-surface/spec.md` delta（`## ADDED Requirements` `tlm-unit-blueprint-registry`，scenarios 一一映射 V16-6a~f 及上述边界）后 `openspec validate cpptlm-tlm-unit-d5-blueprint-registry --strict` valid；实施后交接 architect 回填 doc16 V16-6 并同步 §3.6 / §5 D5 / §7；能力宣称边界（生产类型级默认使用不在 V16-6 内 O-2/O-3）写明；docs/agents 闸通过；验收报告落 `.rddf/reviews/cpptlm-tlm-unit-d5-blueprint-registry-verify.md`。

## metis 结论

> **metis 1 轮（2026-12-17 · planner 起草后）**—— 已逐条处置：**P0×5 + P1×5 采纳**。planner 写集不含 `specs/`、`design.md`、`tasks.md`、`.openspec.yaml`（role-gate 拒绝），这些 change 资产交 **builder P0/P1** 补齐；planner 已把可执行边界写入本 improvement/proposal：

1. **生产全路径可证伪**：AC-2 补根 `instantiateAll` 四路径（省略 params / `params:{}` / 空 template / 非空覆盖）、多次 `set_config` 清理、非法 template 类型、默认路径不存在失败与恢复；明确 `set_config` 重置显式标志/生效路径，`simulate_instantiate` 单次解析落持久成员。
2. **干净基线与 R2 解耦可证伪**：AC-5 补生产代码零 `registerBlueprint` 基线 + 各既有容器回归的可观测断言（含 Gpc/Gpu 透传、`ComputeCluster` 临时默认不递归、`ApuSoC` 注册不消费）。
3. **立项资产齐全**：planner 已落 improvement/proposal/suggestions/objective/handoff；`.openspec.yaml`、spec delta、`design.md`、`tasks.md` 由 builder P0/P1 补（planner role-gate 写集限制，见 handoff notes）。
4. **V16-6c/d 证据载体与观测面**：AC-3 固定「两实例均不写 template 的一次类型级默认 + 独立两次 `load_blueprint`」并区分 `ComputeCluster cu_count=2` 仅证 JSON 值拷贝；AC-4 固定 N、注入接口与 Packet 所有权、排空、`PacketPool` 测试前基线、正控顺序。
5. **注册表 API 边界**：AC-1 固定 helper 落点 `include/utils/blueprint_contract.hh`；明确空串查询/注销、未知短名/FQ 不归一、`./a.json` vs `a.json` 冲突、异常类型 `std::invalid_argument`、冲突后旧值保持、helper 全象限单测。
6. **错误路径/分层语义**：AC-5/AC-2 区分直接 `simulate_instantiate` 抛异常与根 `instantiateAll` 返回 `false` + stderr；失败后 registry 不变、后续合法实例可装配。
7. **防 slop**：Out of Scope 与 AC 保持禁止官方默认蓝图、R2 回退、新注册宏/`#T`/RTTI、独立单例、路径规范化、注册期文件检查、线程锁/缓存、生产类型污染；测试源由 CMake GLOB 自动收录，不强改源文件清单。
8. **测试与治理卫生**：AC-6 补夹具 RAII `unregisterModule` + `getRegisteredTypes()` 无残留；临时蓝图绝对路径/不进生产配置目录；单跑/全量/乱序一致。
9. **审稿状态**：doc18 仍为 Draft、critic 结论为 `APPROVE_WITH_CONDITIONS`（非无条件 APPROVE），oracle 仅对 v0.1 判过 REJECT（v0.3 未复审）；doc18 关联 change 指针（backlog→实际路径）与审稿记录头部版本由 architect 后续同步（planner 不改 `docs/architecture/**`）。
10. **工具备注**：metis 只读分析中一次 `sed` 被拒已改用 read 完成，不影响结论。
