# Design: cpptlm-tlm-unit-blueprint-base-container-migration

## 1. 决策来源

- `docs/architecture/16-tlm-unit-subtopology-system-design.md` §5 2026-12-16 D3-α 裁决。
- `.rddf/reviews/d3-alpha-container-blueprintization-design-2026-12-16.md`（architect 设计交办）。
- 前置 D1：`cpptlm-tlm-unit-blueprint-contract-gate`（`include/utils/blueprint_contract.hh`、V16-4 已勾）。

## 2. 基座形态

- 不新建容器基类、不新增 `BlueModule` 命名、不改容器继承树。
- 在既有 header-only `include/utils/blueprint_contract.hh` 的 `cpptlm::blueprint` 命名空间补充：
  - `load_blueprint(path)`：`JsonIncluder::loadAndInclude(path)` + `validate_blueprint(bp, path)`。
  - `copy_blueprint_instances(bp, prefix, count, entry_type, entry_params)`：按 `<prefix><i>` 复制 `modules` 为容器条目，`connections` 为空数组；仅复制/命名，`count` 钳位与 `entry_params` 语义由调用方负责。
- 保持 `validate_blueprint` 行为不变（D1 契约）。

## 3. 迁移入口

| 容器 | 迁移前 | 迁移后 |
|---|---|---|
| `ComputeCluster` | `JsonIncluder::loadAndInclude` + `validate_blueprint` + 手写 `cu{i}` 循环 | `load_blueprint` + `copy_blueprint_instances`（`cu_count` 1..64 钳位、`cu{i}` 命名、空模板早退保持） |
| `CepMeshInterconnect` | `loadAndInclude` + `validate_blueprint` | `load_blueprint`（随后 `internal_factory->instantiateAll(blueprint)` 不变） |
| `ApuSoC` | 两处 `loadAndInclude` + `validate_blueprint` + `wrap_template_as_module` | 两处 `load_blueprint` + 原 `wrap_template_as_module`（不改包装语义） |

`TpcCluster` / `GpcCluster` / `GpuCluster` 仅透传 `cu_template`，不改代码。

## 4. 行为保持与边界

- 行为保持：`cu_count` 钳位（<1⇒1, >64⇒64）、`cu{i}` 命名、`cu_template` 空早退、`ApuSoC` `modules[0]` 包装语义、`CepMeshInterconnect` 直接装配蓝图。
- 过渡态 5 条边界继续成立：不改任何容器对外 ChStream 平面；不引入 `TlmUnit` 继承 / L1 裸 ChStream 端口 / 多层 exposed；不宣称 P6/外部 Packet 契约完成；不含多入向/自发事务；回滚单位 = 本 change（无平面切换,不需过渡态白名单）。
- 不做 D4/D5/D3-β/P5/P6；无 JSON 新键、无公开 API 变更、无 main spec delta（`.openspec.yaml` `skip_specs: true`）。

## 5. 测试

- `test/test_tlm_unit_blueprint_contract.cc` 扩展 `[tlm_unit][blueprint]`：
  - base helper：`load_blueprint` 正常加载；`copy_blueprint_instances` 产出 `cu0`/`cu1`、modules 复制、connections 空；缺 modules 负控抛。
  - `ComputeCluster`：`cu_count` 上下界钳位、空 `cu_template` 早退（不建 `cu0`）。
  - 既有三入口 × 5 类违例负例 + 合法正控保持。
- 回归：`[simmodule][gpu]`、`[cep][e2e][mesh]`、`[e2e][config][new-configs]`、`[tlm_unit]`、ctest `blueprint_contract_check`。
