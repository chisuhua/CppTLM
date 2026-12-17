# cpptlm-tlm-unit-blueprint-contract-gate

**ac_sharing**: full
**source_improvement**: cpptlm-tlm-unit-blueprint-contract-gate
**siblings**: []

## Why

`docs/architecture/16-tlm-unit-subtopology-system-design.md` **V16-4** 未闭合：蓝图契约违例（空 `modules` / 含 `outputs`/`inputs`）当前并不能在装配期稳定 fail-loud。

现状（只落到 1/3）：
- `ComputeCluster::simulate_instantiate`（`src/tlm/cluster/compute_cluster.cc`）只查 `cu_template` 含 `modules` **键**（空数组不查；`outputs`/`inputs` 不查），消息含路径；
- `CepMeshInterconnect::simulate_instantiate`（`include/tlm/cep/cep_mesh_interconnect.hh`）查非空 `modules`，但**不拒绝** `outputs`/`inputs`；
- `ApuSoC::simulate_instantiate`（`src/tlm/cluster/apu_soc.cc`）加载 `cpu_topology`/`gpu_topology` 路径后直接包装，无契约校验；
- `doc16 §3.8` 的蓝图契约闸 `scripts/test/tlm_unit_blueprint_contract_check.sh` 尚不存在；现有 5 份蓝图（`configs/templates/{compute_unit_v1,cpu_cluster_2level,gpu_2gpc_2tpc_2cu}.json`、`configs/interconnect/cep_mesh_{1x2,2x2}.json`）未被机检。

这是 D3-α（蓝图基座统一）的前置切片（doc16 §5 2026-12-16 裁决）。

## What Changes

**In Scope**：

- 新增统一蓝图契约校验（落点由 design 定）：蓝图必须含**非空数组** `modules`，且**不得含** `outputs` / `inputs`；违例抛异常且错误消息**含蓝图路径**。
- 接入全部蓝图加载入口：`ComputeCluster`（`cu_template`）、`CepMeshInterconnect`（`params.template`）、`ApuSoC`（`cpu_topology`/`gpu_topology`）。
- 新增 `scripts/test/tlm_unit_blueprint_contract_check.sh`（`test/CMakeLists.txt` ctest 注册）：扫描现有蓝图检查非空 `modules` / 无 `outputs` / 无 `inputs` / 模块 `type` ∈ `cpptlm_sim --list-types --json`；含反向自测（违例临时蓝图 ⇒ 非 0 退出）。
- 测试：V16-4 负例（缺 `modules` / 空数组 / 含 `outputs` / 含 `inputs`，覆盖 ≥2 个加载入口，断言错误含路径）+ 合法蓝图正控。
- `openspec/specs/tlm-unit-assembly-surface/spec.md` 通过本 change delta 新增 `tlm-unit-blueprint-contract` Requirement。

**Out of Scope**：

- ⛔ 不做 D4 实例级 `port_count`（V16-7）· D5 类型级蓝图注册表/多实例隔离完整版（V16-6）· D3-β 外部平面转换 · P5/P6 生产拓扑迁移。
- ⛔ 不改 `JsonIncluder` 的 `include` 展开语义；不改合法蓝图/既有配置的装配结果；不新增第二套蓝图格式。

## Capabilities

- 蓝图契约违例（缺/空 `modules`、含 `outputs`/`inputs`）在装配期 fail-loud，错误消息带蓝图路径。
- 现有 5 份蓝图通过 ctest 契约闸（非空 `modules`、禁 `outputs`/`inputs`、`type` 在运行时注册表）。
- 契约闸自身可证伪（反向自测）。

## Impact

**受影响面**：`src/tlm/cluster/compute_cluster.cc` · `include/tlm/cep/cep_mesh_interconnect.hh` · `src/tlm/cluster/apu_soc.cc` · 共享校验落点（design 定）· 测试（新增/扩展）· `scripts/test/tlm_unit_blueprint_contract_check.sh` · `test/CMakeLists.txt`（新 ctest）· `openspec/specs/tlm-unit-assembly-surface/spec.md`（delta）。

**风险**：既有配置若隐含「蓝图可带 `outputs`/`inputs`」会被契约闸/负例先暴露；`cep-mesh-interconnect-submodule` main spec 已规定蓝图不得含 `outputs`/`inputs` 且需非空 `modules` ⇒ 本次为契约对齐，不是新增冲突。

**回滚**：单 change 可 revert（校验 + 闸脚本 + 测试 + delta）。

## Acceptance

- [ ] **AC-1（V16-4 运行时契约）**：`ComputeCluster` / `CepMeshInterconnect` / `ApuSoC` 对「缺/空 `modules`」与「含 `outputs`/`inputs`」均装配期 fail-loud，错误消息含蓝图路径；违例负例与合法蓝图正控成对存在且可复跑。
- [ ] **AC-2（蓝图契约闸）**：`scripts/test/tlm_unit_blueprint_contract_check.sh` 已存在并在 `test/CMakeLists.txt` 注册 ctest；检查现有 5 份蓝图的非空 `modules` / 无 `outputs` / 无 `inputs` / 模块 `type` ∈ 运行时注册表（`cpptlm_sim --list-types --json`）；含反向自测（违例蓝图 ⇒ 非 0）；当前全绿。
- [ ] **AC-3（零回归）**：`[tlm_unit]` · `[simmodule][gpu]` · `[cep][e2e][mesh]` · `[e2e][config][new-configs]` 全绿；既有合法蓝图/配置装配结果不变。
- [ ] **AC-4（契约/同步/交接）**：`openspec validate cpptlm-tlm-unit-blueprint-contract-gate --strict` valid；delta 含 `tlm-unit-blueprint-contract`（ADDED）Requirement；实施后交接 architect 在 `docs/architecture/16-tlm-unit-subtopology-system-design.md` 勾选 **V16-4**；`docs_sync_check.sh --strict` + `agents_md_lint.py --all --strict` 通过；验收报告落 `.rddf/reviews/cpptlm-tlm-unit-blueprint-contract-gate-verify.md`。
