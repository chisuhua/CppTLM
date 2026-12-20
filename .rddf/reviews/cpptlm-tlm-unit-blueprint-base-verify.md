# Verification: cpptlm-tlm-unit-blueprint-base

- 日期: 2026-12-20
- 角色: verifier（`rddf rdd-verify --dry-run` 无 eligible change ⇒ 本地验收路径）
- 判定: **PASS**（AC-1 ~ AC-5 全部通过）
- 已用轮次: 1
- 实现范围: `c8e16311` / `e72f6e04` / `df33d091`（含 `JsonIncluder` 循环/深度守卫 + 蓝图内部校验）；回归基线 `10f83fb3`

## 判据来源

1. `openspec/changes/cpptlm-tlm-unit-blueprint-base/proposal.md` 的 `## Acceptance`（AC-1 ~ AC-5）。
2. change delta spec `openspec/changes/cpptlm-tlm-unit-blueprint-base/specs/tlm-unit-assembly-surface/spec.md`（ADDED `tlm-unit-blueprint-base` / BLUEPRINT-BASE-01/02）。
3. `docs/adr/ADR-X.22` / `ADR-X.25` 2026-12-20 SU 与 `docs/architecture/16/18/20/README` 指针。

## 逐条判定与证据

### AC-1（V25-8 蓝图基座）— PASS

- `./build/bin/cpptlm_tests "[x25-blueprint]"` → `All tests passed (60 assertions in 9 test cases)`；用例：`ADR25-V25-8: TlmUnit 蓝图基座（params.template）+ 多 bank 独立实例`、`ADR25-V25-8: 蓝图内部 connections 生效 + 契约违例硬错误`、`ADR25-V25-8: 蓝图单次装配实例计数 + 非法输入 + 失败原子性`。
- 实现载体：`include/core/tlm_unit.hh` `simulate_instantiate`（蓝图基座/单次装配）与 `include/utils/json_includer.hh`（include 递归/深度/循环）；断言单次装配实例计数 == 2、内部 connections 生效、无重复创建/pair。

### AC-2（V25-8 冲突/覆盖/准入）— PASS

- 冲突/抑制：`ADR25-V25-8: 蓝图冲突（inline modules + 生效蓝图）硬错误；空串抑制合法`、`ADR25-V25-8: 类型级默认蓝图 + 非法 template 类型`（`[x25-blueprint]`）全绿；`[blueprint_registry]` 等既有用例含在 `[blueprint]` 21 cases / 229 assertions 全绿。
- JsonIncluder 边界：`./build/bin/cpptlm_tests "[includer]"` → `All tests passed (10 assertions in 5 test cases)`；新增 `JsonIncluderTest CyclicIncludeRejected`、`IncludeDepthLimitRejected`（深度上限 32）、`JsonObjectOverloadCycleRejected`；实现 `include/utils/json_includer.hh:29` `kMaxIncludeDepth = 32`、`:39-44` 循环/深度硬错误；`blueprint_contract` 的内部 connections 保留与既有 `CepMeshInterconnect` 范式由 `[tlm_unit]` 250/2501 与 `[blueprint]` 全绿覆盖。

### AC-3（V25-8 多 bank）— PASS

- `ADR25-V25-8: TlmUnit 蓝图基座（params.template）+ 多 bank 独立实例`、`ADR25-V25-8: 多 bank 独立 do_reset（单 bank 复位不影响邻 bank 在途条目）`、`ADR25-V25-8: 多 bank 跨 bank 迟到响应隔离 + 单 bank reset 不重置全局水位` 全绿（`[x25-blueprint]` 9 cases / 60 assertions）；独立状态/端口/复位与跨 bank 迟到隔离断言均通过。

### AC-4（负例/原子性/零回归）— PASS

- 负例：`ADR25-V25-8: 蓝图非法输入（内部重名/未声明模块引用/循环 include）⇒ 硬错误`、`ADR25-V25-8: 蓝图模块条目缺 name ⇒ 契约违例硬错误`、`modules` 非数组/空/含 `outputs`/`inputs` 等在 `blueprint_contract` / `[x25-blueprint]` 覆盖；`[tlm_unit]` 250/2501 全绿。
- 原子性：`ADR25-V25-8: 蓝图单次装配实例计数 + 非法输入 + 失败原子性` 验证失败后同 factory 可重新成功装配（无残留半实例/边）。
- `copy_blueprint_instances` 未被新 `TlmUnit` 蓝图路径依赖：`grep -rn "copy_blueprint_instances" include/ src/ test/` 仅见 `include/utils/blueprint_contract.hh` 定义、`src/tlm/cluster/compute_cluster.cc` 旧范式与 `test_tlm_unit_blueprint_contract.cc` 单测；`[tlm_unit]` / `[pcie]` / `[cep]` / `[dgpu_soc_timing]` / `[simmodule],[chstream],[phase6]` 均通过。
- 冻结面：`git diff --stat 10f83fb3..HEAD -- include/abi/cpptlm_emulator.h include/tlm/gpu/pcie_endpoint_tlm.h include/bundles/pcie_bundles_tlm.hh include/tlm/gpu/pcie_display_device.hh include/core/tlm_unit_codec.hh` 为空。

### AC-5（契约同步）— PASS

- delta 落位：`openspec/changes/cpptlm-tlm-unit-blueprint-base/specs/tlm-unit-assembly-surface/spec.md` → ADDED `tlm-unit-blueprint-base`（BLUEPRINT-BASE-01/02）。
- ADR SU：`ADR-X.22` 2026-12-20 SU（`D3/D7/V22-19 口径扩展`）与 `ADR-X.25` 2026-12-20 SU 在位；`docs/architecture/20-...` 关联 change/AC 映射、`docs/architecture/README.md` 第 59 行已更新；`docs/adr/ADR-X.17` 未改决策文本（param_admission 按既有契约）。
- `openspec validate cpptlm-tlm-unit-blueprint-base --strict` → `Change ... is valid`（rc=0）。

## 遗留清扫

- 范围内无 TODO / 注释掉代码 / 临时日志 / skip 测试 / 未替换 mock；`JsonIncluder` 循环/深度守卫有正负例。
- 未发现阻塞项。

## 失败项与路由建议

- 无失败项。
