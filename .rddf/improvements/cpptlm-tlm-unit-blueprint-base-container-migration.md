---
name: cpptlm-tlm-unit-blueprint-base-container-migration
priority: P1
phase: phase-1
category: core-impl
type: refactor
主题: 通用基础架构 (事务/错误/复位/拓扑/metrics) v1.2 治理完成
依赖:
  - cpptlm-tlm-unit-blueprint-contract-gate
  - ADR-X.21
来源: "doc16 §5 2026-12-16 D3-α 裁决 + `.rddf/reviews/d3-alpha-container-blueprintization-design-2026-12-16.md`（architect 设计交办）"
生成时间: 2026-12-16
状态: "✅ **已实施并归档**（2026-12-16 · change `cpptlm-tlm-unit-blueprint-base-container-migration` 归档；验收报告 `.rddf/reviews/cpptlm-tlm-unit-blueprint-base-container-migration-verify.md` 4/4 AC PASS）"
roadmap_ref:
  project_id: 通用基础架构 (事务/错误/复位/拓扑/metrics) v1.2 治理完成
  phase: phase-1
---

# cpptlm-tlm-unit-blueprint-base-container-migration

**主题**: 通用基础架构 (事务/错误/复位/拓扑/metrics) v1.2 治理完成

## Why

D3-α（蓝图基座统一）的前置切片 D1 `cpptlm-tlm-unit-blueprint-contract-gate` 已完成（共享 `validate_blueprint` + 三入口接入 + 蓝图契约闸，V16-4 已勾）。但三个蓝图加载入口（`ComputeCluster` / `CepMeshInterconnect` / `ApuSoC`）的**加载/复制实现仍各自手写**：`ComputeCluster` 自己 `loadAndInclude` + 构造 `cu_count` 份拷贝，`CepMeshInterconnect` 自己 `loadAndInclude`，`ApuSoC` 自己加载两份 topology 并包装；尚无统一的蓝图基座 helper。D3-α 其余切片 = 在**不改对外 ChStream 平面**的前提下把这些容器迁移到共享蓝图基座，为后续容器迁移/蓝图化提供单一入口。

## What Changes

- **共享蓝图基座 helper**（`cpptlm::blueprint`，header-only）：在既有 `blueprint_contract.hh` 基础上（或新增 `blueprint_base.hh`）提供 `load_blueprint(path)`（`JsonIncluder::loadAndInclude` + `validate_blueprint`）及可选的 `instantiate_blueprint` / 复制命名 helper；**不新建容器基类、不新增 `BlueModule` 命名、不改继承树**（容器仍为 `SimModule` 子类，非 `TlmUnit`）。
- **迁移三个加载入口**：`ComputeCluster`（`cu_template`）· `CepMeshInterconnect`（`params.template`）· `ApuSoC`（`cpu_topology`/`gpu_topology`）改走 `load_blueprint`；保留 `ComputeCluster` 的 `cu_count` 1..64 钳位、`cu{i}` 命名、`cu_template` 空早退，以及 `CepMeshInterconnect` / `ApuSoC` 既有装配行为。
- **测试/回归**：保留 D1 `[tlm_unit][blueprint]` 负例/正控；新增/补充基座语义与行为保持断言；回归 `[simmodule][gpu]` / `[cep][e2e][mesh]` / `[e2e][config][new-configs]` / `[tlm_unit]` 与 `blueprint_contract_check` ctest。
- **范围边界**：不切换对外 ChStream 平面；不做 D4 `port_count`、D5 类型级蓝图注册表/完整 V16-6、D3-β 外部平面转换、P5/P6。

## Out of Scope

- 不修改 `JsonIncluder` 的 `include` 展开语义；不新增 JSON 键或蓝图格式。
- 不把 `ComputeCluster`/`CepMeshInterconnect` 改成 `TlmUnit` 子类；不做 `TlmUnitPacketPort ↔ ChStream*Port` 混接。
- 不做 D4 / D5 / D3-β / P5 / P6；不改 `Tpu/Gpc/GpuCluster` 仅透传 `cu_template` 的路径（除回归覆盖）。

## Capabilities

- 蓝图加载/校验/（可选）复制统一到共享 helper，三个加载入口不再各写一套 `loadAndInclude`+validate。
- 既有合法蓝图装配行为保持不变（含 `cu_count` 钳位、`cu{i}` 命名、`cu_template` 空早退、`ApuSoC` cpu/gpu 包装语义）。
- 过渡态 5 条边界继续成立：不改外部 ChStream 平面、不引 `TlmUnit` 继承、不碰 D3-β 依赖。

## Impact

- **实现**：`include/utils/blueprint_contract.hh`（或新增 `blueprint_base.hh`）· `src/tlm/cluster/compute_cluster.cc` · `include/tlm/cep/cep_mesh_interconnect.hh` · `src/tlm/cluster/apu_soc.cc`。
- **测试**：`test/test_tlm_unit_blueprint_contract.cc` 扩展或新增 `test/test_tlm_unit_blueprint_base.cc`；回归既有配置/拓扑测试。
- **契约**：行为保持重构，**无 main spec delta**（若实施中发现外部可观察行为变化，须另补 delta 并重审）。
- **风险**：`compute_cluster.cc` / `cep_mesh_interconnect.hh` 与 D1 改动面重叠 ⇒ 必须基于 D1 已落地（顺序依赖）；`ApuSoC::wrap_template_as_module` 语义易改坏 ⇒ 保持原位 + 既有正控；`cu_template` 空早退/钳位回归。
- **回滚**：单 change 可 revert（helper + 三入口 + 测试）。

## Acceptance

- [ ] **AC-1（基座统一）**：`cpptlm::blueprint` 共享 `load_blueprint`（`loadAndInclude` + `validate_blueprint`）及按需复制 helper 存在；`ComputeCluster` / `CepMeshInterconnect` / `ApuSoC` 三入口均走该 helper；grep 无残留手写蓝图 `validate_blueprint`/重复校验路径。
- [ ] **AC-2（行为保持）**：`[tlm_unit][blueprint]` 既有负例/正控全绿；`ComputeCluster` `cu_count` 1..64 钳位、`cu{i}` 命名、`cu_template` 空早退有测试覆盖且不变；`CepMeshInterconnect`/`ApuSoC` 既有正控绿。
- [ ] **AC-3（零回归）**：`[simmodule][gpu]` · `[cep][e2e][mesh]` · `[e2e][config][new-configs]` · `[tlm_unit]` 全绿；ctest `blueprint_contract_check` 绿；`openspec validate --strict` valid。
- [ ] **AC-4（边界守卫）**：无新增 `TlmUnit` 继承、无对外端口平面改动、无新增 JSON 键/公开 API；`git diff` 可证；`docs_sync_check.sh --strict` + `agents_md_lint.py --all --strict` 通过。
