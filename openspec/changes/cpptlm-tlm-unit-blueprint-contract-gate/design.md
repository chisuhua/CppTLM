# Design: cpptlm-tlm-unit-blueprint-contract-gate

## 1. 决策来源

- `docs/architecture/16-tlm-unit-subtopology-system-design.md` §3.3（蓝图 JSON 契约）/ §3.8（蓝图契约闸）/ V16-4。
- 既有规定：`cep-mesh-interconnect-submodule` main spec 已要求蓝图不含 `outputs`/`inputs` 且 `modules` 非空。
- 本 change 是 D3-α（蓝图基座统一）的前置切片，只做**统一校验 + 接入 + 契约闸**，不引入新蓝图格式。

## 2. 共享校验落点

新增 header-only `include/utils/blueprint_contract.hh`：

```cpp
namespace cpptlm::blueprint {
inline void validate_blueprint(const nlohmann::json& bp, const std::string& path);
}
```

**为何放 `include/utils/`**：校验只依赖 nlohmann::json 与标准库，三个加载入口（`src/tlm/cluster/compute_cluster.cc`、
`include/tlm/cep/cep_mesh_interconnect.hh`、`src/tlm/cluster/apu_soc.cc`）共享同一实现，与 `json_includer.hh`
同属「JSON 加载/准入」工具层。header-only ⇒ 不触碰 `CMakeLists` 的显式源清单。

**校验顺序与判据**（违例一律抛 `std::runtime_error`，消息**含蓝图路径**）：

1. `bp` 非对象 / 缺 `modules` / `modules` 非数组 ⇒ 抛（`missing 'modules' array`）
2. `modules` 为空数组 ⇒ 抛（`empty 'modules' array`）
3. 含 `outputs` 键 ⇒ 抛（`'outputs' not allowed`）
4. 含 `inputs` 键 ⇒ 抛（`'inputs' not allowed`）

只查**顶层** `outputs`/`inputs`（蓝图契约约定的是蓝图自身；嵌套模块条目中的非法键由既有的
`parsePortConfigs` / 参数准入负责，不在此扩语义）。

## 3. 接入点

| 加载入口 | 蓝图路径来源 | 校验时机 |
|---|---|---|
| `ComputeCluster::simulate_instantiate` | `cu_template_path_` | `JsonIncluder::loadAndInclude` 之后、构造 `cu_cfg` 之前 |
| `CepMeshInterconnect::simulate_instantiate` | `template_path_` | `loadAndInclude` 之后、`internal_factory->instantiateAll(blueprint)` 之前（替换原手写非空检查） |
| `ApuSoC::simulate_instantiate` | `cpu_topology_` / `gpu_topology_` | 两份模板各自 `loadAndInclude` 之后、`wrap_template_as_module` 之前 |

合法蓝图（现有 5 份）装配路径与结果保持不变。

## 4. 契约闸

`scripts/test/tlm_unit_blueprint_contract_check.sh`：

- 扫描域：`configs/templates/*.json` + `configs/interconnect/*.json`（现为 5 份；缺任一目录/扫描为空 ⇒ 红）。
- 判据：JSON 可解析、顶层 `modules` 为非空数组、顶层无 `outputs`/`inputs`、递归收集的每个模块 `type`
  均在运行时注册表（`cpptlm_sim --list-types --json`）。
- 复用 `config_type_registration_check.sh` 的范式：唯一真源 = 运行时导出；Python 做 JSON 判定；无豁免。
- 反向自测（默认运行）：同一 checker 对临时违例蓝图（缺 `modules` / 空数组 / 含 `outputs` / 含 `inputs` /
  未注册 type）必须判红 ⇒ 证明闸有牙；不达标退出非 0。
- `test/CMakeLists.txt` 注册 ctest `blueprint_contract_check`，`WORKING_DIRECTORY ${CMAKE_SOURCE_DIR}`。

## 5. 测试设计

新增 `test/test_tlm_unit_blueprint_contract.cc`（标签 `[tlm_unit][blueprint]`，随既有
`tlm_unit_kernel` ctest 的 `[tlm_unit]` 执行）：

- 逐入口负例（`ComputeCluster` / `CepMeshInterconnect` / `ApuSoC`），覆盖缺 `modules`、非数组、
  空数组、含 `outputs`、含 `inputs`；断言抛异常且 `what()` **含蓝图路径**。
- 正控：三个入口各用合法蓝图（仓内现有蓝图，经 `CPPTLM_SOURCE_DIR` 绝对化）正常装配。
- 临时文件写入 `std::filesystem::temp_directory_path()` 下唯一路径，RAII 清理。

判别力：改动前 `ComputeCluster` 只查 `contains("modules")`（空数组 / outputs 不抛）、
`CepMeshInterconnect` 不拒 `outputs`/`inputs`、`ApuSoC` 无任何校验 ⇒ 全部负例改前必红。

## 6. 范围边界

- 不修改 `JsonIncluder` 的 `include` 展开语义；不改合法蓝图/配置的装配结果。
- 不做 D4 `port_count`（V16-7）、D5 蓝图注册表/多实例隔离（V16-6）、D3-β 外部平面转换。
- `docs/architecture/16-...md` 的 V16-4 勾选由 architect 在实施后回填。
