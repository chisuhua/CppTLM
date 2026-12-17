## ADDED Requirements

### Requirement: tlm-unit-blueprint-registry

`ModuleFactory` SHALL 提供类型级蓝图默认路径注册表（`registerBlueprint`/`getBlueprint`/`unregisterBlueprint`），键 SHALL 为 JSON `type` 短名；空 type/path SHALL 拒绝，冲突 SHALL 运行期 fail-loud 且先检后插（抛错不改表）；注册期 SHALL NOT 检查文件存在。解析优先级 SHALL 为：显式非空 `params.template` > registry 默认；显式空 `params.template` SHALL 抑制默认；均无 SHALL 保持既有早退。D5 唯一生产消费点 SHALL 为 `CepMeshInterconnect`，`template_path()` SHALL 返回生效路径；R2 容器 SHALL NOT 接入 registry。同一蓝图 ≥2 实例的内部状态/端口 SHALL 独立，既有行为 SHALL 零回归。

#### Scenario: BLUEPRINT-REGISTRY-01 —— 注册表 API、幂等、冲突与清理

- **WHEN** 调用 `registerBlueprint(type, path)` 两次相同 `(type, path)`，或对同一 type 注册不同 path，或传入空 type/path，或调用 `getBlueprint`/`unregisterBlueprint` 查询未注册/空串 type
- **THEN** 相同 `(type, path)` SHALL 幂等；同 type 异 path SHALL 在运行期抛 `std::runtime_error`（消息含 type 与两个 path，表未被改动且旧值保持）；空 type/path SHALL 抛 `std::invalid_argument`；`getBlueprint` 未注册/空串 SHALL 返回 `nullopt`；`unregisterBlueprint` 未注册/空串 SHALL 返回 `false`、已注册 SHALL 返回 `true`；`./a.json` 与 `a.json` SHALL 判为不同 path 并触发冲突；未知短名/FQ 字符串 SHALL NOT 被自动归一
- **AND** 注册不存在的路径 SHALL NOT 在注册期报错，仅在装配期 `load_blueprint` 报错且消息含路径；冲突用例 SHALL 在运行期调用；测试 SHALL 以 RAII snapshot/restore 清理

#### Scenario: BLUEPRINT-REGISTRY-02 —— 解析优先级与显式空抑制

- **WHEN** 某类型已注册默认蓝图，`CepMeshInterconnect` 实例分别经根 `ModuleFactory::instantiateAll` 装配：省略 `params`、`params:{}`、显式非空 `template`、显式空串 `template`，或调用 `unregisterBlueprint` 后再次装配
- **THEN** 省略 `params` 或 `params:{}` SHALL 使用 registry 默认并成功装配；显式非空 `template` SHALL 覆盖默认；显式空 `template` SHALL 抑制默认并保持早退（不装配蓝图）；`unregisterBlueprint` 后 SHALL 恢复「无 template 不装配」既有行为；`template_path()` SHALL 返回生效路径（显式或默认）；`internal_factory` 内部实例 SHALL 来自该蓝图
- **AND** 同一实例多次 `set_config`（非空→省略 / 非空→空 / 空→非空）SHALL 重置显式标志与生效路径、不残留旧 `template_path_`；`template` 为非字符串（null/数字/对象）SHALL 抛 `ParamValidationError`（⛔ 不得回退默认）；默认路径不存在 SHALL 使根装配返回 `false` 且 stderr/异常消息含路径，registry 保持不变、后续合法实例仍可装配；`ComputeCluster` / `ApuSoC` 写 `params.template` SHALL 仍被 unknown-parameter 拒绝；`ApuSoC` 即使注册 blueprint SHALL NOT 被消费，仍按显式 `cpu_topology`/`gpu_topology` 装配

#### Scenario: BLUEPRINT-REGISTRY-03 —— 真实容器多实例状态隔离（双向断言）

- **WHEN** 同一蓝图被 `CepMeshInterconnect` 两个实例装配（至少一条场景两实例均不写 `template`、由一次类型级默认注册驱动，独立两次 `load_blueprint`），或 `ComputeCluster cu_count=2` 共享 `cu_template`
- **THEN** 两实例 SHALL 拥有不同 `internal_factory`、不同内部对象地址/`getStableId()`；修改 A 的内部实例状态/参数 SHALL NOT 影响 B，反向修改 B SHALL NOT 影响 A（双向断言）；全部 SHALL 经生产 `load_blueprint` + `internal_factory->instantiateAll` 路径装配（⛔ 禁止手工 `new` 子叶）；`ComputeCluster cu_count=2` 仅覆盖 `copy_blueprint_instances` JSON 值拷贝语义
- **AND** stateful 叶/测试夹具类型、状态字段与 RAII 清理方式 SHALL 在测试中明确可观测

#### Scenario: BLUEPRINT-REGISTRY-04 —— 端口对偶隔离、正控与 external label 唯一

- **WHEN** 同一蓝图两实例各绑定独立对端后分别向 A / B 注入固定 N 笔事务
- **THEN** 两实例 external label SHALL 互异（同一 root 内同名 SHALL 使根装配返回 `false` 且错误信息含「exposed external label 跨顶层重复」，作为前置子项）；注入接口与 `Packet*` acquire/release SHALL 成对；向 A 注入后 SHALL 先断言 A 对端计数 == N（正控），再断言 B 对端 == 0；向 B 注入后 SHALL 断言 B == N 且 A 保持 N；连接 SHALL 使用显式/层级端口路径（⛔ 禁裸名通配/`group:`）；事务排空后 `PacketPool::current_usage()` SHALL 回到测试开始前记录的基线

#### Scenario: BLUEPRINT-REGISTRY-05 —— 既有行为零回归与 R2 边界

- **WHEN** D5 实施后运行既有容器与配置路径
- **THEN** `ComputeCluster` 无 `cu_template` SHALL 仍为 silent no-op；`TpcCluster` 无 `cu_template` SHALL 仍抛 `std::runtime_error`；`GpcCluster`/`GpuCluster` SHALL 仍透传 `cu_template`（有可观测断言）；`CepMeshInterconnect` 无 template 且未注册 SHALL 仍不装配；`ApuSoC` 无 topology SHALL 仍空装配
- **AND** 临时注册 `ComputeCluster` 默认 + `cu_count=2` SHALL NOT 递归（不得出现额外层）；直接 `simulate_instantiate` 抛异常与根 `instantiateAll` 返回 `false` + stderr 的错误语义 SHALL 分别写清；生产代码（`include/` + `src/`）SHALL 零 `registerBlueprint` 调用且干净基线 `getBlueprint("CepMeshInterconnect") == nullopt`；`[tlm_unit][blueprint]`、`[simmodule][gpu]`、`[cep][e2e][mesh]`、`[e2e][config][new-configs]`、`blueprint_contract_check` SHALL 全绿

#### Scenario: BLUEPRINT-REGISTRY-06 —— 测试卫生与类型注册边界

- **WHEN** 运行 D5 测试并对比装配前后的运行时类型注册表
- **THEN** 测试 SHALL 以 RAII 恢复注册表原值（原 `nullopt` → unregister；有旧值 → 恢复旧值且不冲突）、单跑/全量/乱序结果一致；测试夹具 `registerModule` 后 SHALL RAII `unregisterModule` 且 `getRegisteredTypes()` 无残留未知类型；临时蓝图 SHALL 落在临时目录（⛔ 不进入 `configs/templates|interconnect`），路径 SHALL 使用 `CPPTLM_SOURCE_DIR`/绝对路径；`cpptlm_sim --list-types --json` 变更前后差集 SHALL 为空且生产注册头无新增类型；测试类型名 SHALL NOT 含 `poc` 子串；SHALL NOT 引入新 `TlmUnit` 继承 / 外部 Packet 平面改动 / `BlueModule` 命名
