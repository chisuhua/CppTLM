# Verification: cpptlm-tlm-unit-blueprint-base-container-migration

- 日期: 2026-12-16
- 角色: verifier（source: user）
- 判定: **PASS**（AC-1 ~ AC-4 全部通过）
- 已用轮次: 1 / 3
- 验证路径: 本地验收（`rddf rdd-verify --dry-run` → `No eligible changes to verify (empty queue)`：本 change `tasks.md` T5 未勾且 proposal 验收段为 `## Acceptance` ⇒ 未触发 `rdd-verifier` skill）
- 基线: `86c1fd5f`（implementation commit）· 工作树另有 `.rddf/state/role-claims.json` 运行时租约状态差异（非实现改动）

## 判据来源

1. `openspec/changes/cpptlm-tlm-unit-blueprint-base-container-migration/proposal.md` 的 `## Acceptance`（AC-1 ~ AC-4）
2. `docs/architecture/16-tlm-unit-subtopology-system-design.md` §5 2026-12-16 D3-α 裁决 + §3.3/§3.8
3. `.rddf/reviews/d3-alpha-container-blueprintization-design-2026-12-16.md`（architect 设计交办）
4. `openspec/changes/cpptlm-tlm-unit-blueprint-base-container-migration/{design.md,tasks.md}`

## 逐条判定与证据

### AC-1（基座统一）— PASS

- `grep -rn "loadAndInclude\|validate_blueprint\|load_blueprint\|copy_blueprint_instances" src/tlm/cluster/compute_cluster.cc include/tlm/cep/cep_mesh_interconnect.hh src/tlm/cluster/apu_soc.cc include/utils/blueprint_contract.hh`：
  - `ComputeCluster`: `src/tlm/cluster/compute_cluster.cc:55` `load_blueprint` + `:57` `copy_blueprint_instances`；
  - `CepMeshInterconnect`: `include/tlm/cep/cep_mesh_interconnect.hh:94` `load_blueprint`；
  - `ApuSoC`: `src/tlm/cluster/apu_soc.cc:68` / `:72` `load_blueprint`（cpu/gpu）；
  - 共享 helper：`include/utils/blueprint_contract.hh:22` `validate_blueprint`、`:42` `load_blueprint`（`JsonIncluder::loadAndInclude` + `validate_blueprint`）、`:50` `copy_blueprint_instances`。
- 三入口无残留手写蓝图 `loadAndInclude`/重复 `validate_blueprint`（grep 仅命中 `blueprint_contract.hh` 内部实现与 `cep_mesh_interconnect.hh:15` 的历史注释）。
- 未新建容器基类/未引入 `BlueModule` 命名：`git show --stat 86c1fd5f` 仅 7 文件（helper / 三入口实现 / 测试 / design+tasks），无新增容器继承类。

### AC-2（行为保持）— PASS

- `./build/bin/cpptlm_tests "[tlm_unit][blueprint]" -r compact` → `All tests passed (66 assertions in 6 test cases)` rc=0。
  - 既有 D1 负例/正控保留（三入口 × 5 类违例 + 三入口合法蓝图正控）；
  - 新增 base helper 用例：`load_blueprint` + `copy_blueprint_instances`（`cu0`/`cu1`、modules 复制、connections 空、缺 modules 负控抛）；
  - 新增 `ComputeCluster` 行为用例：`cu_count` 上界 100→64、下界 0→1、无 `cu_template` 早退不建 `cu0`。
- 补充行为回归：`./build/bin/cpptlm_tests "[computecluster]" -r compact` → `All tests passed (12 assertions in 1 test case)`；`./build/bin/cpptlm_tests "[simmodule][apu]" -r compact` → `All tests passed (19 assertions in 7 test cases)`。
- `ApuSoC::wrap_template_as_module` 与 `CepMeshInterconnect` 直接 `instantiateAll(blueprint)` 语义未改（diff 仅替换加载/校验调用与 `ComputeCluster` 复制循环）。

### AC-3（零回归）— PASS

- `./build/bin/cpptlm_tests "[tlm_unit]" -r compact` → `All tests passed (1555 assertions in 176 test cases)`
- `./build/bin/cpptlm_tests "[simmodule][gpu]" -r compact` → `All tests passed (21 assertions in 8 test cases)`
- `./build/bin/cpptlm_tests "[cep][e2e][mesh]" -r compact` → `All tests passed (113 assertions in 10 test cases)`
- `./build/bin/cpptlm_tests "[e2e][config][new-configs]" -r compact` → `All tests passed (104 assertions in 12 test cases)`
- `ctest --test-dir build --output-on-failure -R '^(blueprint_contract_check|tlm_unit_kernel)$'` → `2/2 Passed`
- `openspec validate cpptlm-tlm-unit-blueprint-base-container-migration --strict` → `Change ... is valid`（`skip_specs: true`，零 delta 符合行为保持重构声明）

### AC-4（边界守卫）— PASS

- `git show --stat 86c1fd5f`：仅 7 文件（`include/tlm/cep/cep_mesh_interconnect.hh`、`include/utils/blueprint_contract.hh`、`src/tlm/cluster/apu_soc.cc`、`src/tlm/cluster/compute_cluster.cc`、`test/test_tlm_unit_blueprint_contract.cc`、change `design.md`/`tasks.md`）。
- diff 检查：无 `class ... : public TlmUnit`、无 `addUpstreamPort`/`addDownstreamPort`、无对外端口平面/JSON 键/既有公开函数签名变更；`blueprint_contract.hh` 仅新增 `cpptlm::blueprint` 内部 helper（`load_blueprint`/`copy_blueprint_instances`，AC-1 要求）。
- `bash scripts/test/docs_sync_check.sh --strict` → rc=0；`python3 scripts/test/agents_md_lint.py --all --strict` → rc=0；`git diff --check` rc=0。
- 本验收报告落盘于 `.rddf/reviews/cpptlm-tlm-unit-blueprint-base-container-migration-verify.md`。

## 失败项与路由建议

- 无失败项；无需路由回 build / planner / architect。
- 观察项（非 AC 失败）：`openspec/changes/cpptlm-tlm-unit-blueprint-base-container-migration/tasks.md` 的 T5 仍为 `[ ]`（verifier 写集不含 `openspec/changes/**`）⇒ 本报告落盘后由 builder 勾选 T5；随后可按流程归档 change 并同步 improvement 状态。

## 遗留清扫结果

- 改动代码/测试范围内 `TODO` / `FIXME` / `XXX` / 临时调试输出：grep 0 命中；无被 `DISABLED`/`SKIP` 的测试；无未替换 mock；无新增临时文件。
- 临时蓝图文件均由 `TempJson` RAII 清理（测试后 `/tmp/cpptlm_blueprint_*` 无残留）。
- 工作树仅 `.rddf/state/role-claims.json` 运行时状态差异（非实现代码）。
