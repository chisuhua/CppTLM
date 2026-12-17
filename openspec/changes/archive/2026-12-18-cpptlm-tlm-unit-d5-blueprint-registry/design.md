# Design: cpptlm-tlm-unit-d5-blueprint-registry

## 1. 决策来源

- `docs/architecture/16-tlm-unit-subtopology-system-design.md` §3.6（D5 类型级蓝图注册表）/ §7 V16-6。
- `docs/architecture/18-tlm-unit-blueprint-registry-design.md` v0.3（Draft；critic `APPROVE_WITH_CONDITIONS`，0 BLOCKER）+ `.rddf/reviews/18-tlm-unit-blueprint-registry-design.md`。
- `ADR-X.17` D-1/D-3a（参数读取即声明 / 静态准入不读可变表）。
- 前置：D1 蓝图契约闸（V16-4）+ D3-α 蓝图基座与三入口迁移已归档。

## 2. 注册表 API（`include/core/module_factory.hh`）

```cpp
static void registerBlueprint(const std::string& type, const std::string& path);
static std::optional<std::string> getBlueprint(const std::string& type);
static bool unregisterBlueprint(const std::string& type);
```

- 存储：`ModuleFactory` 私有静态 `std::unordered_map<std::string, std::string>`（与 `getModuleRegistry()` 同形；每链接镜像进程级，不承诺跨 DSO）。
- 键 = JSON `type` 短名（如 `CepMeshInterconnect`）；不做 `#T`/FQ 归一/转小写。
- `registerBlueprint`：
  - `type.empty() || path.empty()` ⇒ 抛 `std::invalid_argument`（消息含约束）。
  - 查表：同 type 同 path ⇒ 幂等返回；同 type 异 path ⇒ 抛 `std::runtime_error`（消息含 type 与两个 path），**先检查后插入**（抛错后 `getBlueprint(type)` 仍返回旧 path）。
  - 不检查文件存在性；不校验 type 是否已注册模块类型。
- `getBlueprint`：未注册/空串 ⇒ `std::nullopt`；已注册 ⇒ 原串。
- `unregisterBlueprint`：未注册/空串 ⇒ `false`；已注册移除 ⇒ `true`。

## 3. 解析 helper（`include/utils/blueprint_contract.hh`）

```cpp
inline std::optional<std::string> resolve_blueprint_path(
    bool explicit_present, const std::string& explicit_value,
    const std::optional<std::string>& registered_default);
```

- `explicit_present && !explicit_value.empty()` ⇒ `explicit_value`。
- `explicit_present && explicit_value.empty()` ⇒ `std::nullopt`（**抑制默认**）。
- `!explicit_present`：`registered_default` 有值且非空 ⇒ 返回之；否则 `std::nullopt`。
- `registered_default == std::optional<std::string>{\"\"}` 归一为无默认（返回 `std::nullopt`）。
- 纯函数，不依赖 `ModuleFactory`/核心类型；头分段注释「§1 契约校验 / §2 路径解析」，补 `<optional>` include。

## 4. `CepMeshInterconnect` 消费点（唯一生产消费点）

文件：`include/tlm/cep/cep_mesh_interconnect.hh`。

- 成员分离：
  - `bool explicit_template_present_ = false;`
  - `std::string explicit_template_value_;`（显式非空值）
  - `std::string effective_template_path_;`（解析后生效路径；`template_path()` 返回它）
- `set_config`（每次调用先重置 `explicit_template_present_ = false; explicit_template_value_.clear(); effective_template_path_.clear();`，再走 `set_config_with`）：
  - `load_param_opt("template", path)` 返回 true ⇒ `explicit_template_present_ = true`，`explicit_template_value_ = path`；若 `!path.empty()` 同步 `effective_template_path_ = path`（保持装配前既有 `template_path()` 行为）。
  - 键缺席 ⇒ `explicit_template_present_ = false`（不回退旧值）。
  - 非字符串/非法类型由 `load_param_opt` 抛 `ParamValidationError`（不得吞掉/回退默认）。
  - 不读取 `ModuleFactory` registry（静态参数准入不变）。
- `simulate_instantiate`：
  - `already_instantiated()` 早退（不重新解析 registry）。
  - 先 `SimModule::simulate_instantiate(cfg)`；失败返回。
  - 读一次 registry：`auto def = ModuleFactory::getBlueprint(get_module_type());`
  - `auto resolved = resolve_blueprint_path(explicit_template_present_, explicit_template_value_, def);`
  - `effective_template_path_ = resolved.value_or(std::string{});`
  - 空 ⇒ return（保持早退）；否则 `load_blueprint(effective_template_path_)` + `internal_factory->instantiateAll`；失败行为不变（异常/抛 runtime_error 含路径）。
- `template_path()` 返回 `const std::string&`（持久成员 `effective_template_path_`；装配失败不破坏下一次 `set_config` 重置语义）。

## 5. 边界与零回归

- 不改 `ComputeCluster` / `TpcCluster` / `GpcCluster` / `GpuCluster` / `ApuSoC` 蓝图解析；R2 不从 registry 回退（避免 `cu_template=\"\"` 递归）。
- 不为任何既有类型注册生产默认蓝图（生产 `include/` + `src/` 零 `registerBlueprint` 调用）。
- 仅 `CepMeshInterconnect` 消费 registry；`ApuSoC` 注册成功也不被消费。
- 全局共享设施（EventQueue / TransactionTracker / PacketPool / ModuleGroup）不在隔离范围；`exposed` external label 顶层全局唯一由装配期既有检查保证（同名硬错误）。
- 路径原串保存/比较，不规范化；相对路径按进程 CWD 解析；测试用 `CPPTLM_SOURCE_DIR` 绝对路径/临时目录。
- 冲突测试运行期调用，避免静态初始化 `std::terminate`；测试 RAII snapshot/restore。

## 6. 测试计划

新增 `test/test_tlm_unit_blueprint_registry.cc`（`file(GLOB TEST_SOURCES)` 自动收录；标签 `[tlm_unit][blueprint][blueprint_registry]`）：

1. `resolve_blueprint_path` 全象限（显式非空/空/缺席 × 默认有/无；`optional(\"\")` 归一）。
2. Registry API：空串 `invalid_argument`；同 path 幂等；异 path `runtime_error` 且旧值保持/表未改；未注册 `nullopt`；`unregisterBlueprint` true/false；未知/FQ 不归一；`./a.json` vs `a.json` 冲突；注册不存在路径仅装配期报错。
3. 根 `ModuleFactory::instantiateAll` 优先级：省略 `params` / `params:{}` / 显式非空 / 显式空 / unregister 恢复；`template_path()` 与内部 `r00` 存在性；多次 `set_config` 重置；非法 `template` 类型 `ParamValidationError`；默认路径不存在失败恢复。
4. 真实容器状态隔离：`CepMeshInterconnect` 两实例均不写 `template`（一次类型默认注册）→ 内部工厂/对象地址/`getStableId()` 不同、双向状态修改互不影响；`ComputeCluster cu_count=2` 内部对象隔离；夹具 stateful 类型 RAII 清理。
5. 端口对偶隔离：两实例 external label 互异；同名装配失败（`instantiateAll == false` + 错误含「exposed external label 跨顶层重复」）；独立对端计数正控（N 笔：A==N → B==0，反向 B==N、A==N）；显式层级连接；`PacketPool::current_usage()` 回测试前基线。
6. 零回归/边界：`ComputeCluster` 无 `cu_template` no-op；`TpcCluster` 缺模板抛错；`Gpc/Gpu` 透传；`ApuSoC` 无 topology 空装配/注册不消费；临时注册 `ComputeCluster` 默认 + `cu_count=2` 不递归；生产代码零 `registerBlueprint`；`--list-types` 差集为空；测试类型 `unregisterModule` 清理。
