# Verification: cpptlm-tlm-unit-d5-blueprint-registry-test-gaps

- 日期: 2026-12-18
- 判定: **PASS**（AC-1 ~ AC-4 全部通过）
- 已用轮次: 1
- 验证路径: `rdd-verifier` LLM Verification Protocol（`rddf rdd-verify --dry-run` 识别到 1 个 eligible change；`rddf rdd-verify` 落 context 后按协议核对 `## Acceptance` 4 条 AC 并写入 verdict cache）
- 实现提交: `366ab88bd1c2cdc25ffffdb1a70fc3b0b270ba93`（分支 `openspec/cpptlm-tlm-unit-d5-blueprint-registry-test-gaps`）
- 实现基线: `3eb154f8`（main）
- Verdict cache: `.rddf/state/verifier/.ac-verdict-cpptlm-tlm-unit-d5-blueprint-registry-test-gaps.json`（schema_version=2，verification_state=passed，failed_acs=[]）

## 判据来源

1. `openspec/changes/cpptlm-tlm-unit-d5-blueprint-registry-test-gaps/proposal.md` 的 `## Acceptance`（AC-1 ~ AC-4）。
2. main spec `openspec/specs/tlm-unit-assembly-surface/spec.md` 的 `tlm-unit-blueprint-registry`（BLUEPRINT-REGISTRY-01~06，本 change `skip_specs: true`）。
3. 本次变更 design.md、tasks.md、plan。

## 逐条判定与证据

### AC-1（ApuSoC 显式 topology 正控）— PASS

- `test/test_tlm_unit_blueprint_registry.cc` 新增 `TEST_CASE("D5-GAP AC-1: ApuSoC explicit topologies win over registered default", "[tlm_unit][blueprint][blueprint_registry]")`：
  注册 `ApuSoC` 默认蓝图 `configs/interconnect/cep_mesh_1x2.json`，`factory.instantiateAll` 传入显式 `cpu_topology`/`gpu_topology`；
  断言 `dynamic_cast<CpuCluster*>(apu->getInternalInstance("cpu"))` 非空且 `num_cpus() == 1`、`dynamic_cast<GpuCluster*>(...)` 非空且 `gpc_count() == 1`、
  `cpu_topology()`/`gpu_topology()` 等于传入显式路径、`getBlueprint("ApuSoC")` 仍等于注册默认路径。
- 证据：`git diff 3eb154f8..HEAD -- test/test_tlm_unit_blueprint_registry.cc`；`./build/bin/cpptlm_tests "[blueprint_registry]" -r compact` → 163 assertions / 15 test cases PASS。

### AC-2（非法 template 类型 null/object）— PASS

- 新增 `TEST_CASE("D5-GAP AC-2: non-string template values throw even with registered default", ...)`：
  已注册 `CepMeshInterconnect` 默认 `bp1`；`set_config(json{{"template", json(nullptr)}})` 与 `set_config(json{{"template", json::object()}})` 均 `REQUIRE_THROWS_AS(..., cpptlm::ParamValidationError)`；
  异常后 `template_path().empty()` 且 `getBlueprint("CepMeshInterconnect") == bp1`。
- 证据：同上 diff；`./build/bin/cpptlm_tests "[tlm_unit][blueprint]" -r compact` → 229 assertions / 21 test cases PASS。

### AC-3（BlueprintGuard 非空旧值恢复）— PASS

- 新增 `TEST_CASE("D5-GAP AC-3: blueprint guard restores non-empty previous value", ...)`：
  外层 `BlueprintGuard cleanup(type)` 失败安全；先注册 `old.json` 并断言；内层 `BlueprintGuard` 作用域内 `unregisterBlueprint` + 注册 `new.json` 并断言；离开作用域断言 `getBlueprint(type) == old.json`；末尾 `unregisterBlueprint` 断言 `nullopt`。
- 证据：同上 diff；`[blueprint_registry]` 15 cases PASS。

### AC-4（测试与交付卫生）— PASS

- `./build/bin/cpptlm_tests "[blueprint_registry]" -r compact` → `All tests passed (163 assertions in 15 test cases)`。
- `./build/bin/cpptlm_tests "[tlm_unit][blueprint]" -r compact` → `All tests passed (229 assertions in 21 test cases)`。
- `openspec validate cpptlm-tlm-unit-d5-blueprint-registry-test-gaps --strict` → `Change ... is valid`（rc=0，skip_specs INFO）。
- `git diff --name-only 3eb154f8..HEAD` → 仅 `openspec/changes/cpptlm-tlm-unit-d5-blueprint-registry-test-gaps/tasks.md` 与 `test/test_tlm_unit_blueprint_registry.cc`；无 `include/**`、`src/**`、`openspec/specs/**`、`configs/**` 改动。
- 新增用例命名 `D5-GAP AC-<n>`，标签 `[tlm_unit][blueprint][blueprint_registry]`。

## 遗留清扫

- 本次范围内无 TODO / 注释掉代码 / 临时日志 / skip 测试 / 未替换 mock。
- 既有低优先级覆盖缺口（`peerAIn != peerBIn` 显式断言、未知短名等）按 proposal Out of Scope，不在本 change 处理。

## 失败项与路由建议

- 无失败项。
