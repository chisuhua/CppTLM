---
name: cpptlm-tlm-unit-blueprint-contract-gate
priority: P1
phase: phase-1
category: core-impl
type: feature
主题: 通用基础架构 (事务/错误/复位/拓扑/metrics) v1.2 治理完成
依赖:
  - ADR-X.21
  - doc16 §3.3/§3.8
来源: "doc16 §5 2026-12-16 裁决 D3-α 前置（`V16-4` 蓝图契约违例）；doc16 §3.3 蓝图 JSON 契约 + §3.8 蓝图契约闸"
生成时间: 2026-12-16
状态: "✅ **已实施并归档**（2026-12-16 · change `cpptlm-tlm-unit-blueprint-contract-gate` 归档；验收报告 `.rddf/reviews/cpptlm-tlm-unit-blueprint-contract-gate-verify.md` 4/4 AC PASS；V16-4 已勾）"
roadmap_ref:
  project_id: 通用基础架构 (事务/错误/复位/拓扑/metrics) v1.2 治理完成
  phase: phase-1
---

# cpptlm-tlm-unit-blueprint-contract-gate

**主题**: 通用基础架构 (事务/错误/复位/拓扑/metrics) v1.2 治理完成

## Why

`docs/architecture/16-tlm-unit-subtopology-system-design.md` 的 **V16-4** 仍未闭合，且 D3-α（蓝图基座统一）以它为核心：当前蓝图契约校验只落到 1/3 ——

- `ComputeCluster::simulate_instantiate`（`src/tlm/cluster/compute_cluster.cc`）只检查 `cu_template` 是否含 `modules` **键**（`requires` 但不查空数组，也不查 `outputs`/`inputs`），错误消息含路径但覆盖面不足；
- `CepMeshInterconnect::simulate_instantiate`（`include/tlm/cep/cep_mesh_interconnect.hh`）检查非空 `modules`，但**不拒绝** `outputs`/`inputs`；
- `ApuSoC::simulate_instantiate`（`src/tlm/cluster/apu_soc.cc`）对 `cpu_topology`/`gpu_topology` 路径直接 `loadAndInclude` 并包装，无契约校验；
- 没有蓝图契约闸（`doc16 §3.8` 的 `scripts/test/tlm_unit_blueprint_contract_check.sh` 尚未建立），现有 5 份蓝图（`configs/templates/*` + `configs/interconnect/*`）没有被机检覆盖。

⇒ 需要把「蓝图必须含非空 `modules`、不得含 `outputs`/`inputs`、违例 ⇒ 装配失败且错误含蓝图路径」统一落盘，并为现有蓝图建立 ctest 契约闸。

## What Changes

- **统一蓝图契约校验**：抽取共享校验（落点由 design 定，例如 `validate_blueprint(json, path)`），拒：
  1. 缺 `modules` / `modules` 非数组 / `modules` 为空；
  2. 含 `outputs` 或 `inputs`（端口暴露归宿主，蓝图不允许自带）。
  违例抛出异常且消息**含蓝图路径**。接入所有蓝图加载点：`ComputeCluster`（`cu_template`）、`CepMeshInterconnect`（`params.template`）、`ApuSoC`（`cpu_topology`/`gpu_topology`），保留合法蓝图既有装配行为。
- **蓝图契约闸脚本**：新增 `scripts/test/tlm_unit_blueprint_contract_check.sh`（`test/CMakeLists.txt` ctest 注册）：扫描仓内蓝图 JSON（当前 5 份 + 可扩展清单）检查非空 `modules` / 无 `outputs` / 无 `inputs` / 模块 `type` ∈ 运行时注册表（`cpptlm_sim --list-types --json`）；含反向自测（构造违例临时蓝图 ⇒ 必红）。
- **测试**：为 V16-4 补负例（缺 `modules` / 空数组 / 含 `outputs` / 含 `inputs`，覆盖 ≥2 个加载入口与错误含路径）和正控（现有蓝图/既有配置零回归）。

**Out of Scope**：

- 不做 D4 实例级 `port_count`（V16-7）· D5 类型级蓝图注册表（V16-6 完整多实例隔离）· D3-β 外部平面转换 · P5/P6 生产迁移。
- 不改变任何合法蓝图/既有配置的装配语义；不修改 `JsonIncluder` 的 `include` 语义。

## Capabilities

- 蓝图契约统一可机检：缺/空 `modules`、含 `outputs`/`inputs` ⇒ 装配失败，错误含蓝图路径。
- 所有现存蓝图通过契约闸（非空 modules + 禁 outputs/inputs + type 在运行时注册表）。
- 契约闸注册进 ctest，违例可证伪（含反向自测）。

## Impact

- **实现**：`src/tlm/cluster/compute_cluster.cc` · `include/tlm/cep/cep_mesh_interconnect.hh` · `src/tlm/cluster/apu_soc.cc`（+ 共享校验落点，design 定；可能 `include/utils/blueprint_contract.hh` 或复用 `json_includer.hh`）。
- **测试/闸**：`test/CMakeLists.txt` 新增 ctest；新增/扩展蓝图契约测试；`scripts/test/tlm_unit_blueprint_contract_check.sh`。
- **真源**：`docs/architecture/16-tlm-unit-subtopology-system-design.md` V16-4（architect 回填）；`openspec/specs/tlm-unit-assembly-surface/spec.md` 的 ADDED requirement（change delta）。
- **风险**：若仓内存在隐含依赖「蓝图带 outputs/inputs」的旧配置 ⇒ ctest 契约闸与负例会先暴露；已有 `cep-mesh-interconnect-submodule` spec 已规定禁 outputs/inputs 且需非空 modules ⇒ 对齐而非新增冲突。
- **回滚**：单 change 可 revert（校验 + 闸脚本 + 测试）。

## Acceptance

- [ ] **AC-1（V16-4 运行时契约）**：`ComputeCluster` / `CepMeshInterconnect` / `ApuSoC` 加载蓝图时对「缺/空 `modules`」与「含 `outputs`/`inputs`」均 fail-loud；异常消息含蓝图路径；每个违例至少一个可复跑测试且与合法正控成对。
- [ ] **AC-2（蓝图契约闸）**：`scripts/test/tlm_unit_blueprint_contract_check.sh` 存在（ctest 注册，名称 `blueprint_contract_check` 或等价）：对现有 5 份蓝图检查非空 `modules` / 无 `outputs` / 无 `inputs` / 模块 `type` ∈ `cpptlm_sim --list-types --json`；含反向自测（违例临时蓝图 ⇒ 退出非 0）；当前全绿。
- [ ] **AC-3（零回归）**：现有配置/拓扑测试全绿（至少 `[tlm_unit]` · `[simmodule][gpu]` · `[cep][e2e][mesh]` · `[e2e][config][new-configs]`）；不改变合法蓝图装配结果。
- [ ] **AC-4（同步与交接）**：proposal/spec delta 经 `openspec validate --strict` valid；实施后交接 architect 回填 `doc16` **V16-4**；`docs_sync_check.sh --strict` + `agents_md_lint.py --all --strict` 通过。
