# cpptlm-tlm-unit-json-assembly · Design

> 决策真源 = `docs/adr/ADR-X.22-tlm-unit-assembly-surface-contract.md`（D1~D8 + V22-1~V22-23）。本文只记录**实现选择**与**回滚/守卫边界**，不重述决策。

## 1. 契约面（delta spec）

`openspec/changes/cpptlm-tlm-unit-json-assembly/specs/tlm-unit-assembly-surface/spec.md`（`## ADDED Requirements`，11 个 requirement）：

| Requirement | 对应 |
|---|---|
| `tlm-unit-port-declaration` | D1 / V22-1~3 |
| `tlm-unit-assembly-hook` | D2 / V22-4~5 |
| `tlm-unit-assembly-hook-failure` | D2 / V22-6~8 |
| `tlm-unit-connection-layering` | D3 / V22-9~11 |
| `tlm-unit-endpoint-classification-order` | D4 / V22-12~13 |
| `tlm-unit-binding-source-discriminate` | D3b / V22-14 |
| `tlm-unit-parent-chain` | D5 / V22-15~16、V22-23 |
| `tlm-unit-assembly-production-types` | D6 / V22-17 |
| `tlm-unit-leaf-adapter-registration` | B-3 / V22-18 |
| `tlm-unit-frozen-surface` | V22-20 |
| `tlm-unit-cross-layer-name-uniqueness` | B-7 / V22-21 |
| `tlm-unit-inline-modules-exclusive` | B-6 / V22-22 |

⚠️ **V22-19 / V22-19b 不在此 delta 重复**：per-layer 环检测（V22-19）已由 `cpptlm-tlm-unit-subtopology`（AC-10）+ 本 ADR `:125/:127` 覆盖；方向维度（V22-19b）已由 `cpptlm-tlm-unit-directional-cycle-detection`（2026-12-08 归档）覆盖 ⇒ 本 change 只**验证钩子所建 pair 已入图**（AC-12）。

## 2. 实现选择（ADR 留白项）

### 2.1 D3b：落 `binder tag`（方案 ①）

`SimplePort` 增加**最小可诊断字段**（`binder_tag` 枚举 / peer 名），`PortPair` 构造时写入。判定：

- 壳 `on_assembled()` 绑定集 ∩ exposed 可达集 = ∅；
- 冲突时按 tag 区分「壳自接」vs「外层双写」⇒ 硬错误；
- ⛔ 不用 `isBound()` 单布尔承载（AC-8 明令）。
- ⚠️ 只加可诊断字段，**不加新禁令**；`PortPair`/`SimplePort` 不在冻结面 ⇒ 不撞 A-13。

### 2.2 D5：`set_host` + `add_child` 幂等

- 新增 `ModuleFactory::set_host(SimObject*)`，由 `SimModule` 构造后设置；
- 挂点 = `instantiateAll` 内（Step 4.5 之后），⛔ 不挂 `SimModule::simulate_instantiate`；
- `add_child` 非拥有 + 幂等（重复装配不重复 push）。

### 2.3 D2：钩子异常吞并 vs 运行期异常

装配期 `on_assembled()` 异常 ⇒ catch ⇒ `return false` + stderr（含壳名/组件名）+ 撤销本层 `registerInstance`；运行期 `TlmUnitBoundaryError` 仍抛穿（不改）。

### 2.4 AC-14 生产壳（全要素）

≥1 个**生产** `TlmUnit` 派生类（packet 端口 + inline modules + 单层 re-exposed + `on_assembled()`）+ 示例 JSON + packet 往返 1 笔（`TxnBlock` 8 字段相等）+ **注册 `payload_type`**（M5 已落地，否则边界校验拒收）+ `--list-types` 含该类型（`build/` + `build-on/` 双二进制）。⛔ 不得以测试 fixture 冒充生产壳。

## 3. 回滚单元（ADR-X.22 §回滚路径）

| 单元 | 内容 | 可独立 revert |
|---|---|---|
| **U1** | D4 类型判定 + D3 的 L1 fallback（**同 commit**，否则半装配） | ❌ 拆开 |
| **U2** | D2 `on_assembled()`（限 `TlmUnit` 家族） | ✅ |
| **U3** | D5 `set_host` + parent 链（影响既有 JSON 装配的 `unitName()` / 层次 `reset()`） | ✅（须先过 V22-23） |
| **U4** | B-3 / B-7 / D3b（各自独立） | ✅ 各自 |

⛔ 不得把 U3/U4 与 U1 合并回滚。

## 4. 守卫与冻结面（A-13）

- **本 change 不动 6 条冻结头**（`event_queue.hh` / `pcie_endpoint_ip.hh` / `cpptlm_emulator.h` / `pcie_endpoint_tlm.h` / `pcie_display_device.hh` / `pcie_bundles_tlm.hh`）⇒ A-13 `must_not_change` 应直接通过；若撞 A-13 = 越界，先停。
- V22-20 用**真实 5 路径**取证（`ADR-X.22:236`）；IC5 载体里的 bogus 路径（`test_cep_engine_and_numbering_contract.cc:229-231`）**不得**引用为证据（假绿）。
- `simulate_instantiate` 签名不变（`void(const json&)`）。

## 5. 行为变化面（须「既有配置零新增报错」取证）

触及 `module_factory.cc` 的 Step 4.5/6/9 + 7c 与 `sim_module.hh` / `tlm_unit.hh` / `simple_port.hh` ⇒ 对既有 CEP/dGPU 装配线有行为变化。同批取证配置（与前置 change 同源，⛔ 各写一份）：`cep_mesh_e2e` / `cep_ssp_e2e` / `dgpu_board_v1` / `example_simmodule_nested_2level` / `example_simmodule_nested_3level_static` / `apu_soc` / cluster 系 + `test_simmodule_exposed_port_wiring.cc`。

## 6. D3b 顺带闭合

objective §5 row 7（Step 7b ChStream 二次绑定，`ADR-X.22:296` 同型缺口）在 D3b binder tag 落地后**一并关闭**（关闭动作 = planner §11 追加 `scope-change` 行 + architect 追加 SU）。

## 7. 已知限制（显式登记）

- **跨层环**（`top → mid.exposed → leaf → top`）per-layer 结构性漏检，属范围外（ADR-X.22 D7）；过渡纪律：嵌套壳 + 跨层回边 ❌ 禁用（文档级禁令可 grep）。
- **B-4 全量悬垂修复**不在本 change（只做「失败撤销本层 registerInstance」）。
- **B-5/B-8** 不在本 change。
