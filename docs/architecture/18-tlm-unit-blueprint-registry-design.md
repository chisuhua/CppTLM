# 18 — TlmUnit 类型级蓝图注册表与多实例隔离设计（D5 / V16-6）

> **版本**: 0.4（2026-12-18 状态更新：D5 已实施并归档）
> **状态**: ✅ 已实施（2026-12-18 归档；7/7 AC PASS；测试缺口补齐 4/4 AC PASS）
> **作者**: architect
> **关联**: `docs/architecture/16-tlm-unit-subtopology-system-design.md` §3.3 / §3.6 / §5 D5 / §7 V16-6 · `.rddf/reviews/d3-alpha-container-blueprintization-design-2026-12-16.md` · `.rddf/reviews/d4-instance-port-count-design-2026-12-17.md`
> **Parent**: `docs/architecture/16-tlm-unit-subtopology-system-design.md` §3.6（D5）/ §7（V16-6）
> **关联 change**: `openspec/changes/archive/2026-12-18-cpptlm-tlm-unit-d5-blueprint-registry/`（已归档）· 测试缺口补齐 `openspec/changes/archive/2026-12-18-cpptlm-tlm-unit-d5-blueprint-registry-test-gaps/`（已归档）
> **AC 映射**: §4.2 V16-6a~f ↔ doc16 Verification **V16-6**；2026-12-18 已由 architect 回填（V16 8/8）
> **审稿记录**: `.rddf/reviews/18-tlm-unit-blueprint-registry-design.md`
> **前置**: D1 蓝图契约闸（V16-4）、D3-α 蓝图基座与容器迁移（2026-12-16 已归档）

## 1. 背景与问题

`doc16` Verification 在设计时点的唯一未勾判据为 **V16-6**：

> 同一蓝图实例化 ≥2 次，两实例内部状态互不串扰、端口各连各的。

D3-α 已落地蓝图基座 helper（`include/utils/blueprint_contract.hh`）：

- `validate_blueprint` / `load_blueprint`：统一契约校验 + `include` 展开（D1/V16-4）；
- `copy_blueprint_instances`：按 `prefix` / `count` 复制容器实例条目（供 `ComputeCluster` 的 R2 子原型复制使用）。

当前缺口：

1. **类型级蓝图默认路径注册表缺失**（doc16 §3.6）：`ModuleFactory` 只有模块类型注册表，没有 blueprint 注册表。
2. **生产消费点缺失**：`CepMeshInterconnect` 只认显式 `params.template`，无默认蓝图解析；`ComputeCluster` 的 `cu_template` 是 **R2 子原型复制参数**（见 §2.1），不能作为类型级默认。
3. **V16-6 证据不足**：现有 `test/test_simmodule_gpu_hierarchy.cc` 只断言 `cu0`/`cu3` 存在，无状态隔离 / 端口对偶断言；`copy_blueprint_instances` 只测 JSON 形状。
4. **解析优先级、键口径与隔离边界未定义**。

### 2.1 术语澄清：R2 子原型复制 vs R3 容器自蓝图（关键）

doc16 区分两类蓝图用法，**D5 只覆盖 R3**：

| 轴 | 代表 | 现有参数 | 语义 | D5 是否纳入类型级默认 |
|---|---|---|---|---|
| **R2 子原型复制** | `ComputeCluster` / `TpcCluster` / `GpcCluster` / `GpuCluster` | `cu_template` + `cu_count` | 父容器显式给出子原型路径，复制 N 份子容器（`copy_blueprint_instances`） | ❌ **不纳入**；`cu_template` 保持父容器显式解析/下传 |
| **R3 容器自蓝图** | `CepMeshInterconnect`（及未来 opt-in 容器） | `template`（模块 params 对象内键） | 单实例容器的自拓扑蓝图；`params.template` 是唯一覆盖键 | ✅ 纳入：`params.template`（非空）> 类型级注册表默认 |

**排除 R2 的理由（oracle 复核）**：`ComputeCluster::simulate_instantiate` 生成的子 `cu{i}` 带 `{"cu_template": "", "cu_count": 0}` 且已有内联 `modules`；若把 `cu_template` 接入「空串回退类型默认」链，注册 `ComputeCluster` 默认蓝图后子实例会再次解析默认并复制，形成递归套娃直到 `MAX_DEPTH`。因此 D5 **明确不把 R2 容器纳入 registry 回退链**；`ComputeCluster` 无 `cu_template` 仍 silent no-op，`TpcCluster` 无 `cu_template` 仍抛错（`tpc_cluster.cc:36-38`），`GpcCluster`/`GpuCluster` 仍透传 `cu_template`。

## 2. 目标与非目标

### 2.1 目标

- 在 `ModuleFactory` 内新增**类型级蓝图注册表**（R3 单槽容器默认路径），提供 `registerBlueprint` / `getBlueprint` / `unregisterBlueprint` 语义。
- **`CepMeshInterconnect` 作为 D5 生产消费点**接入解析：显式 `template`（非空）覆盖类型默认；无默认且无显式 ⇒ 保持现有不装配蓝图的早退行为；显式空 `template` 抑制默认。
- 通过**真实容器**（`CepMeshInterconnect` / `ComputeCluster cu_count=2`）+ 最小测试夹具证明同一蓝图 ≥2 实例的：
  - 内部对象/工厂/状态隔离；
  - 端口各自绑定到独立对端，注入不串扰。
- 产出可机判的 V16-6 判据与负控/变异说明。

### 2.2 非目标（明确 Out of Scope）

- ⛔ 不把 `ComputeCluster` / `TpcCluster` / `GpcCluster` / `GpuCluster` 的 `cu_template` 接入 registry 回退链（R2 边界，见 §2.1）。
- ⛔ 不新增 `params.template` 给 `ComputeCluster` / `ApuSoC` 等未 opt-in 容器；`ApuSoC` 的 `cpu_topology`/`gpu_topology` 双槽保持显式参数；`ApuSoC` 传 `template` 仍 unknown-parameter fail-loud。
- ⛔ 不为既有容器注册官方默认蓝图（`ComputeCluster` 无 `cu_template` silent no-op 等既有语义不变）；D5 交付「机制 + 示例/取证」，是否给既有类型注册默认是独立决策（O-2）。
- ⛔ 不新增容器基类、`BlueModule` 命名、第二继承树；不改容器继承/外部 ChStream 平面（D3-β / P5 / P6 仍暂缓）。
- ⛔ 不改蓝图 JSON 格式或 `JsonIncluder` include 语义；不改变 D1 契约校验规则。
- ⛔ 不实现 D4 `port_count` / D6 叶子壳化 / Legacy 生产路径清退。
- ⛔ D5 不提供 `#T` 自动键宏（`REGISTER_BLUEPRINT(T,path)`）；使用显式 `registerBlueprint("JSON 短名", path)`。

## 3. 设计决策

### 3.1 注册表落点与 API（决策 D5-1）

**决策**：注册表作为 `ModuleFactory` 的静态 map（与 `getModuleRegistry()` / `getModuleScopeRegistry()` 同形），不另造注册仪式。

```cpp
// include/core/module_factory.hh（设计示意）
static void registerBlueprint(const std::string& type, const std::string& path);
static std::optional<std::string> getBlueprint(const std::string& type);
static bool unregisterBlueprint(const std::string& type);   // 测试/清理用
```

**约束**：

- **键** = JSON `"type"` 使用的**短名**（与 `get_module_type()` 返回值/模块注册短名一致，如 `"CepMeshInterconnect"`）；⛔ 不用 `#T`（`CepMeshInterconnect` 的 `#T` 是 `tlm::cep::CepMeshInterconnect`，与配置短名错配），不自动生成 FQ 别名，不用 RTTI/`typeid`。
- **值** = 蓝图路径字符串，与 `load_blueprint` / `JsonIncluder` 同一路径口径（通常仓库根相对路径或测试用绝对路径）。
- **重复语义**：同一 `(type, path)` 重复注册幂等；同一 `type` 注册**不同 path** ⇒ 运行期 `registerBlueprint` 抛 `std::runtime_error`（消息含 type + 两个 path），且**先检查后插入**（抛错不改表）。
- **空串拒绝**：`type` 或 `path` 为空 ⇒ 抛异常。
- **注册期不做文件存在/内容检查**：只在 `load_blueprint` 装配期检查（文件打开 / D1 契约校验），错误含路径；避免静态初始化 I/O 与 CWD 依赖。
- **静态初始化冲突**：若在静态初始化期使用注册调用且发生冲突，抛异常会导致 `std::terminate` ⇒ 冲突用例必须在运行期直接调用 `registerBlueprint`；D5 不提供可能在静态初始化期隐式冲突的宏。
- **测试清理**：提供 `unregisterBlueprint(type)`（未注册返回 `false`）；测试必须用 RAII guard 记录 `getBlueprint(type)` 原值并在析构恢复（兼容 Catch2 `SECTION` 重入），避免跨 TEST_CASE 污染。
- **作用域**：与 `getModuleRegistry()` 一致，**每个链接镜像内进程级**（`cpptlm_tests` 与 `libcpptlm_emulator.so` 各一份），不承诺跨 DSO 共享。

**选项对比**：

| 方案 | 结论 | 理由 |
|---|---|---|
| `ModuleFactory` 静态 map + 显式 `registerBlueprint(type, path)` | ✅ 采用 | doc16 §3.6「并入 ModuleFactory」；无新注册仪式；无 `#T` 错配 |
| `REGISTER_BLUEPRINT(T, path)` `#T` 宏 | ❌ 否决（D5） | `#T` 对命名空间类型与 JSON 短名不一致；静态初始化冲突不可诊断 |
| 独立 `BlueprintRegistry` 单例 | ❌ 否决 | 双注册面 + 与模块类型名漂移；违背 doc16 §3.6 |
| `typeid`/RTTI 键 | ❌ 否决 | 跨 DSO/编译器不稳定，与配置 `type` 不同源 |

### 3.2 生产消费点与解析优先级（决策 D5-2）

**决策**：D5 首期唯一生产消费者 = `CepMeshInterconnect`（R3 容器自蓝图）。解析规则（在 `simulate_instantiate` 真正加载蓝图前执行，一次装配只读一次）：

1. **显式 `params.template`（非空）**：直接使用该路径（无论该类型是否在注册表注册）。
2. **显式 `params.template` 存在但为空串**：**抑制**类型默认（本次不装配蓝图，保持既有早退行为）；用于显式 opt-out 及避免「空 vs 缺席」歧义。
3. **未给出 `template`**：查询 `ModuleFactory::getBlueprint(get_module_type())`；命中则使用注册的默认路径。
4. 均无 ⇒ 保持既有行为（`CepMeshInterconnect` 不装配蓝图并返回）。

**生效路径观测**：解析后 `CepMeshInterconnect::template_path()` 返回**生效路径**（显式覆盖或 registry 默认；均无则空串）；显式路径既有语义不变。V16-6b 以 `template_path()` + `internal_factory` 实例存在性作为观测面。

**参数准入（静态，不读可变 map）**：

- `CepMeshInterconnect` 的 `template` 已在 `param_admission` 声明（现有键），`set_config` **静态**消费/记录「是否显式给出」与值；是否命中 registry **不在 `set_config` 中用于判定未知参数**。
- `ComputeCluster` / `TpcCluster` / `GpcCluster` / `GpuCluster` / `ApuSoC` **不在 D5 接受 `template`**（既有参数表不变；`ApuSoC` 写 `template` 仍 unknown parameter 报错）。
- 若未来其他 R3 容器 opt-in 类型默认，须在其 `set_config` 静态声明 `template` 键并按同样规则解析（独立 change）。

**辅助解析（最小 helper）**：`include/utils/blueprint_contract.hh` 可提供纯函数

```cpp
// 语义：explicit_present=true 且 value 非空 ⇒ value；
//       explicit_present=true 且 value 为空 ⇒ nullopt（抑制默认，调用方不再回退）；
//       explicit_present=false ⇒ registered_default（可空）
inline std::optional<std::string> resolve_blueprint_path(
    bool explicit_present, const std::string& explicit_value,
    const std::optional<std::string>& registered_default);
```

容器读取 `ModuleFactory::getBlueprint(get_module_type())` 后传入；helper 不依赖 `ModuleFactory`/核心类型，便于单测。仅在第二个 R3 消费者出现时考虑更重抽象，D5 不提前泛化。若 helper 落 `blueprint_contract.hh`，头注释按「§1 契约校验 / §2 路径解析」分段（或独立 `blueprint_path_resolution.hh`，成本极低，不单开 change）。

**选项对比**：

| 方案 | 结论 | 理由 |
|---|---|---|
| R3 单槽容器：`template` 显式 > registry 默认；R2 容器不接入 | ✅ 采用 | 消除 `ComputeCluster cu_template=""` 递归；保持参数准入静态；与 doc16 §3.3/§3.6 一致 |
| 所有容器统一 `params.template` > 专用键 > default | ❌ 否决 | `param_admission` 静态模型冲突；R2 递归；`ApuSoC` 双槽无法表达三级优先级 |
| 运行时按 `getBlueprint` 非空决定 `template` 是否合法 | ❌ 否决 | 参数合法性依赖可变静态表，违背 ADR-X.17 D-3 静态准入；Catch2 SECTION 重跑会翻转合法性 |
| 给 `CepMeshInterconnect` 也设置默认蓝图（如 `cep_mesh_2x2.json`） | ❌ 否决（D5 首期） | 改变「无 template 不装配」既有语义；留待 O-2 独立决策 |

### 3.3 逐容器责任表与既有行为保持（决策 D5-3）

| 容器 | 蓝图用途 | D5 是否改代码 | 无路径参数时既有行为（必须保持） |
|---|---|---|---|
| `CepMeshInterconnect`（R3） | 单实例自拓扑；`template` 键 | ✅ **唯一生产迁移点**：`template` 解析加 registry 默认 + 显式空抑制 | 无 template 且未注册 ⇒ 不装配蓝图、早退（不报错）；已有 `outputs`/`inputs` 仍由基类解析 |
| `ComputeCluster`（R2） | 子原型复制；`cu_template` + `cu_count` | ❌ 不改（不接入 registry） | 无 `cu_template` ⇒ silent no-op；`cu_count` 1..64 钳位；`cu{i}` 命名 |
| `TpcCluster`（R2 透传） | 把 `cu_template` 传给子 `ComputeCluster` | ❌ 不改 | 无 `cu_template` ⇒ **抛 `std::runtime_error`**（`tpc_cluster.cc:36-38`，不得顺手改为 no-op） |
| `GpcCluster` / `GpuCluster`（R2 透传） | 透传 `cu_template` 给下层 | ❌ 不改 | 空串继续下传（保持既有） |
| `ApuSoC`（双槽显式） | `cpu_topology` / `gpu_topology` 显式 | ❌ 不改 | 无 topology ⇒ 空装配；`params.template` 为未知键报错；`registerBlueprint("ApuSoC", ...)` 可注册但不被消费（注册表通用；D5 消费点仅 `CepMeshInterconnect`） |
| 其他容器/叶子 | — | ❌ 不改 | 零变化 |

**`ApuSoC` 与单默认注册的显式结论**：`ApuSoC` 有双蓝图槽，**不消费**单路径 `getBlueprint("ApuSoC")`。**注册表保持通用 API**（不引入注册期白名单、不硬编码单类型）；`registerBlueprint("ApuSoC", path)` 可以注册成功，但 **注册成功 ≠ 被消费** —— 消费与否由容器自身解析逻辑决定（registry 不参与参数准入判定，符合 ADR-X.17 D-3a 静态准入）。D5 交付与测试仅把 `CepMeshInterconnect` 作为消费点；对 `ApuSoC` 的注册行为测试锁定为「已注册也不被消费，仍按显式 `cpu_topology`/`gpu_topology` 装配」。后续若增加消费方 opt-in 标记/白名单，另立开放项 O-5（不属 D5 已决范围）。

**示例/取证形态（D5 交付物）**：

- **生产容器取证**：`CepMeshInterconnect`（临时/测试用蓝图）两实例共享同一蓝图（默认注册或显式同 path）验证状态/端口隔离；`ComputeCluster` `cu_count=2` 或两个共享 `cu_template` 的 `ComputeCluster` 验证 R2 复制下内部对象/状态隔离。
- **测试夹具**：仅当现有生产模块没有可观测内部状态时，使用测试 TU 内的最小 stateful probe 类型（**不**加入生产 `REGISTER_MODULE`/`modules_cluster.hh`，不进 `cpptlm_sim --list-types`）；夹具必须走生产 `load_blueprint` + `internal_factory->instantiateAll` 路径，禁止手工 `new` 子叶伪造隔离。
- **临时蓝图落点**：测试专用蓝图放临时目录（沿用 `TempJson` 或测试目录），⛔ 不放 `configs/templates|configs/interconnect`（否则被 `tlm_unit_blueprint_contract_check.sh` 以「不在 `--list-types`」判红）；路径用 `CPPTLM_SOURCE_DIR` 拼绝对路径，避免 `ctest` 工作目录差异。
- **单次 `instantiateAll` 合并**：若夹具容器同时支持内联 `modules` 与蓝图，须合并为单次 `instantiateAll`（参考 `ApuSoC` 的合并写法），不得照抄 `CepMeshInterconnect` 两次调用导致内联子模块被覆盖。

### 3.4 多实例隔离机制与边界（决策 D5-4）

**决策**：注册表只保存路径字符串，不缓存共享蓝图对象；每次实例装配独立加载/独立工厂/独立状态/独立端口。

1. **独立加载**：每个实例在自己的 `simulate_instantiate` 调 `load_blueprint(path)`（或自己的 `copy_blueprint_instances` 副本）；⛔ 不共享可变 `nlohmann::json` 蓝图缓存。
2. **独立工厂/对象**：每个 `SimModule` 实例拥有自己的 `internal_factory`；同名内部对象（如 `c0`/`c1` 内的 `scalar_cache`）必须是不同对象地址/不同 `getStableId()`。
3. **独立状态**：同一蓝图内的有状态模块在各实例中为不同对象；修改 A 状态不影响 B，修改 B 也不影响 A（双向断言）。
4. **独立端口**：各实例对外端口由各自 `PortManager`/`PortPair` 承载；显式连接各自的独立对端；向 A 注入 N 笔只到 A 对端，B 对端计数 == 0；反向亦然。
5. **复制语义**：`copy_blueprint_instances` 对 `modules` 做 JSON 值拷贝（当前实现依赖 nlohmann::json 值语义），不得在实例间共享可变引用；值拷贝以 helper 单元级断言覆盖，生产实例侧以「修改 A 的内部实例参数/状态不影响 B」作为可观测断言。

**全局共享设施免责声明（不属 V16-6 隔离范围）**：

- 同一装配树共享 `EventQueue`（时钟）；`TransactionTracker` 是进程级全局 handle 账本；`PacketPool` 为全局池；`ModuleGroup` 裸名/`group:` 全局回退表存在同名覆盖语义。
- **`exposed` external label 顶层全局唯一**（`src/core/module_factory.cc:992-998`）：同 root factory 内两容器同名 external label ⇒ 装配期硬错误。同一蓝图的两实例内部名相同（如 `r00`），其 external label 必须互异（如 `meshA.node0_req_out` / `meshB.node0_req_out`）；内部端口解析按容器作用域（`sim_module.hh:186-201`）各自解析到自身对象，隔离机制本身成立。
- ⇒ V16-6 的端口/状态隔离测试 SHALL 使用**显式端口/层级路径**连线，禁用裸名通配/`group:`；两实例 external label 必须互异；事务排空后断言 `PacketPool::current_usage()` 回到基线。
- 这些进程级设施不因 D5 而改变；D5 只保证容器内部对象/状态/端口不被多实例共享。

### 3.5 生命周期、错误与路径边界（决策 D5-5）

- **注册时机**：与 `REGISTER_MODULE` 相同的静态初始化期或运行期显式调用；`getBlueprint` 只读。
- **未注册查询**：`getBlueprint` 返回 `std::nullopt`，容器回退既有行为。
- **失败语义**：非法蓝图仍由 D1 `validate_blueprint`/`load_blueprint` 抛异常（消息含路径）；注册期不吞错、不做文件检查。
- **路径与 CWD**：`load_blueprint` 相对路径按**进程 CWD** 解析（`JsonIncluder` 语义）；注册表保存原串、不规范化、不做路径归一；冲突比较按精确字符串相等（`./a.json` 与 `a.json` 视为不同 path 并触发冲突异常，属有意取舍）。测试用 `CPPTLM_SOURCE_DIR` 绝对路径或从仓根运行，避免 `ctest` cwd 差异。
- **线程安全**：与既有静态注册表一致——注册只在初始化/单线程测试阶段；装配读取不发生并发写；不引入锁。

## 4. 实施切分与验收

### 4.1 建议 change 切分

1. **Registry API + resolution helper**：`include/core/module_factory.hh`（+ 如需 `.cc`）实现 `registerBlueprint/getBlueprint/unregisterBlueprint`（显式短名键、同 path 幂等、异 path fail-loud、先检后插）；`include/utils/blueprint_contract.hh` 增 `resolve_blueprint_path`（纯函数，显式空抑制默认）；`CepMeshInterconnect` 在 `set_config` 记录显式存在性、在 `simulate_instantiate` 解析并调用 `load_blueprint`。
2. **成熟契约同步**：`openspec/specs/tlm-unit-assembly-surface/spec.md` 通过 change delta ADDED `tlm-unit-blueprint-registry`（含解析优先级、显式空抑制、默认注册、隔离判据；与 D4 同体例）。
3. **测试**：真实容器隔离（`CepMeshInterconnect` 两实例同蓝图；`ComputeCluster cu_count=2`）；registry API/冲突/清理；负例（`ApuSoC`/`ComputeCluster` 不接受 `template`、`TpcCluster` 缺 `cu_template` 仍抛错）；误差路径；`--list-types` 对账；测试 RAII 恢复。
4. **不修改**：`ComputeCluster` / `TpcCluster` / `GpcCluster` / `GpuCluster` / `ApuSoC` 的蓝图解析代码；生产类型注册表；`scripts/test/tlm_unit_blueprint_contract_check.sh` 扫描面（仍扫现有 5 份生产蓝图）。

### 4.2 Verification（可勾选验收判据）

> **判据回填（2026-12-18 · architect）**：六条判据均已由 change `cpptlm-tlm-unit-d5-blueprint-registry`（7/7 AC PASS）与测试缺口补齐 change `cpptlm-tlm-unit-d5-blueprint-registry-test-gaps`（4/4 AC PASS）验收；证据见 `.rddf/reviews/cpptlm-tlm-unit-d5-blueprint-registry-verify.md` 与 `.rddf/reviews/cpptlm-tlm-unit-d5-blueprint-registry-test-gaps-verify.md`。

- [x] **V16-6a（注册表 API 与冲突）**：`registerBlueprint` 同 `(type,path)` 幂等；同 type 不同 path fail-loud（消息含 type 与两个 path，抛错不改表）；空 type/path 拒绝；`getBlueprint` 未注册返回 `nullopt`、已注册返回原串；`unregisterBlueprint` 对未注册返回 `false`、已注册移除返回 `true`；键 = JSON `type` 短名（`CepMeshInterconnect` 先例）；注册不存在的路径仅装配期报错且消息含路径（注册期不报错）；冲突用例走运行期调用（不得在静态初始化期触发）。
- [x] **V16-6b（生产消费与解析优先级）**：`CepMeshInterconnect` 注册类型默认 → 实例不传 `template` 装配成功且 `template_path()` 返回生效路径 / `internal_factory` 内部实例来自该蓝图；显式非空 `template` 覆盖默认；显式空 `template` 抑制默认（不装配蓝图，保持早退）；`unregisterBlueprint` 后恢复既有「无 template 不装配」行为；`ComputeCluster`/`ApuSoC` 写 `template` 仍 unknown-parameter 拒绝；`ApuSoC` 注册不被消费、仍按 `cpu_topology`/`gpu_topology` 显式装配。
- [x] **V16-6c（状态隔离，真实容器 + 双向断言）**：`CepMeshInterconnect` 两实例共享同一蓝图（含 stateful 生产/测试叶），断言 `&getInternalFactory()` 不同、内部对象地址/`getStableId()` 不同；A 改状态 → A 已变且 B 不变；B 改状态 → B 已变且 A 保持；修改 A 的内部实例参数/状态不影响 B；`ComputeCluster cu_count=2` 同样断内部对象隔离；全部经生产 `load_blueprint` + `internal_factory->instantiateAll` 路径（禁止手工 `new` 子叶）。
- [x] **V16-6d（端口对偶隔离 + 正控）**：两实例 external label 互异（同名 ⇒ 装配期硬错误，作为前置子项）；两实例各自绑定独立对端（`PortPair`/端口地址互异）；向 A 注入 N 笔 ⇒ 先断言 A 对端计数 == N（正控，非静默失败），再断言 B 对端 == 0；反向向 B 注入 N 笔 ⇒ B == N、A 保持 N；使用显式/层级端口路径（禁裸名通配/`group:`）；事务排空后 `PacketPool::current_usage()` 回基线。
- [x] **V16-6e（零回归与既有行为保持）**：逐条验证既有行为：`ComputeCluster` 无 `cu_template` silent no-op（`test/test_tlm_unit_blueprint_contract.cc:165-176`；`test_simmodule_gpu_hierarchy.cc:22-36` 覆盖带模板正控）；`TpcCluster` 无 `cu_template` 抛错；`GpcCluster`/`GpuCluster` 透传；`CepMeshInterconnect` 无 template/未注册不装配；`ApuSoC` 无 topology 空装配；`[tlm_unit][blueprint]`、`[simmodule][gpu]`、`[cep][e2e][mesh]`、`[e2e][config][new-configs]`、`blueprint_contract_check` 全绿。
- [x] **V16-6f（卫生与可机判边界）**：测试用 RAII snapshot/restore，测试结束 `getBlueprint` 回到原值；单跑/全量/乱序一致；测试类型名不含 `poc` 子串；测试临时蓝图不在 `configs/templates|interconnect`；路径用 `CPPTLM_SOURCE_DIR`/绝对路径（`ctest` cwd 无关）；`--list-types --json` 变更前后差集为空且生产注册头（`include/modules_cluster.hh` / `REGISTER_MODULE` / `REGISTER_CHSTREAM`）无新增类型；无新 `TlmUnit` 继承 / 无外部 Packet 平面改动 / 无 `BlueModule` 命名。
- [x] **文档回填**：验收报告将 V16-6c/d 明确映射到**真实容器**测试用例（夹具仅作辅助证据），由 architect 勾选 `doc16` **V16-6**（唯一剩余 V16 判据）并同步 §3.6 / §5 D5 / §7 状态；**能力宣称边界**：V16-6 闭合 = 蓝图多实例隔离已证，**类型级默认蓝图的生产使用（官方默认 / 第二消费点）不在 V16-6 内（O-2 / O-3）**；同时把 doc16 §5 D5 回滚列同步为「注册表 API + `CepMeshInterconnect` 解析分支（单 change 可 revert；未注册默认时行为等价）」。⚠️ **回填（2026-12-18 · architect）**：V16-6 已勾（见 doc16 §7）；§5 D5 回滚列已在 `d11ae7ee` 同步。

### 4.3 变异/负控说明（验收报告须记录）

- 若实现退化为**共享 `internal_factory`/共享内部对象** ⇒ V16-6c 对象地址或 `getStableId()` 断言必红；
- 若导致**共享可变状态/静态计数器** ⇒ V16-6c 双向状态断言必红；
- 若导致**端口共享/重复绑定** ⇒ V16-6d 端口对偶 + A/B 计数互斥断言必红；
- 若**A 注入静默失败**（端口未绑/适配器缺失）⇒ V16-6d 正控（A 对端 == N）先红，避免假绿；
- 若 **共享可变状态/参数引用** ⇒ V16-6c「修改 A 的内部实例参数/状态不影响 B」断言必红；
- 若误把 `cu_template` 接入 registry 回退 ⇒ 新增递归回归（临时注册 `ComputeCluster` 默认 + `cu_count=2` 不得递归/不得出现额外层）在 V16-6e 绿色即可证伪；同时 `TpcCluster` 缺 `cu_template` 抛错检查防回归。

## 5. 后果、开放项与风险

**正面**：R3 容器获得类型级默认蓝图 + 实例覆盖的稳定机制；`CepMeshInterconnect` 有真实生产消费点；同一蓝图多实例隔离有可证伪判据；既有 R2 容器语义/参数准入/外部 ChStream 平面零改动。

**负面 / 代价**：`ModuleFactory` 新增一个进程级静态 map（每链接镜像一份，测试需 RAII 清理）；`CepMeshInterconnect` 增加一条配置解析分支与显式空语义；D5 仅覆盖单槽 R3 容器，双槽 `ApuSoC` 仍需显式参数。

**回滚**：本设计为 additive（注册表 API + `CepMeshInterconnect` 解析分支 + 测试 + spec delta），单 change 可 revert；未注册默认蓝图时行为与现状等价。

| # | 项 | 影响 / 处置 |
|---|---|---|
| O-1 | 长尾：为 `ApuSoC` 双槽做类型级 named-slot | 不在 D5；保留显式参数；若未来需要 `registerBlueprint(type, slot, path)` 另立扩展 |
| O-2 | 既有容器是否要官方默认蓝图（如 `ComputeCluster` / `CepMeshInterconnect` 的出厂默认） | 不在 D5；需独立决策并处理「无模板 no-op」/`TpcCluster` 抛错语义与测试；若做，按 R3 原则仅适用于单槽容器 |
| O-3 | `params.template` 准入扩展到 `ComputeCluster` 等 R2 容器 | 不在 D5；R2 与 R3 混用需要单独设计（含递归防护） |
| O-4 | 可运行示例是否放 `examples/` | D5 用测试/夹具作示例；独立产品示例另案 |
| O-5 | 未来消费方 opt-in 标记 / 注册期白名单 | D5 不引入（注册表通用；注册成功 ≠ 被消费）；若未来有多个 R3 消费方/需要拒绝无消费者注册，另案 |
| R-1 | 静态 map 测试间污染 / 静态初始化冲突 | RAII snapshot/restore + 唯一测试名；冲突测试运行期调用；宏不提供（避免静态初始化期 terminate） |
| R-2 | 伪隔离（共享 JSON/工厂/端口/`static` 状态） | §3.4 约束 + §4.3 变异说明；V16-6c/d 对象地址+双向计数+正控 |
| R-3 | 跨 DSO 注册表不共享 | 与 `getModuleRegistry()` 同口径，文档声明；插件不得依赖跨 `.so` 蓝图注册 |
| R-4 | 测试 cwd/路径差异（`ctest` 从 `build/` 运行） | 测试用 `CPPTLM_SOURCE_DIR` 绝对路径/临时文件；不依赖 cwd |
| R-5 | 误把 D5 当作 P6/D3-β 完成 | 本设计不改容器继承/外部平面；沿用 doc16 5 条过渡态边界 |

## 6. 审查状态

- **已实施并归档**（2026-12-18）：change `cpptlm-tlm-unit-d5-blueprint-registry`（7/7 AC PASS）与测试缺口补齐 change `cpptlm-tlm-unit-d5-blueprint-registry-test-gaps`（4/4 AC PASS）。独立审查结论、逐条处置与审稿记录见 `.rddf/reviews/18-tlm-unit-blueprint-registry-design.md`；验收报告见 `.rddf/reviews/cpptlm-tlm-unit-d5-blueprint-registry-verify.md`。

## 7. 相关文档

- `docs/architecture/16-tlm-unit-subtopology-system-design.md` §3.3 / §3.6 / §5 D5 / §7 V16-6
- `docs/architecture/15-tlm-unit-architecture.md` §7 迁移阶段
- `.rddf/reviews/d3-alpha-container-blueprintization-design-2026-12-16.md`
- `include/utils/blueprint_contract.hh` · `include/core/module_factory.hh` · `include/core/param_admission.hh`
- 实现载体（已归档）：`openspec/changes/archive/2026-12-18-cpptlm-tlm-unit-d5-blueprint-registry/` · `openspec/changes/archive/2026-12-18-cpptlm-tlm-unit-d5-blueprint-registry-test-gaps/`
