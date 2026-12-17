# cpptlm-tlm-unit-blueprint-base-container-migration

**ac_sharing**: full
**source_improvement**: cpptlm-tlm-unit-blueprint-base-container-migration
**siblings**: []

## Why

D3-α（doc16 §5 2026-12-16 裁决）把「蓝图基座统一（加载/校验/复制）+ 容器类迁移」定为先行切片。其前置 D1 `cpptlm-tlm-unit-blueprint-contract-gate` 已完成（统一 `validate_blueprint` + 三入口接入 + 蓝图契约闸；V16-4 已勾，commit `b8687670`）。

现状：三个蓝图加载入口仍各自手写加载流程：
- `ComputeCluster::simulate_instantiate`（`src/tlm/cluster/compute_cluster.cc`）自行 `JsonIncluder::loadAndInclude` + 构造 `cu_count` 份拷贝；
- `CepMeshInterconnect::simulate_instantiate`（`include/tlm/cep/cep_mesh_interconnect.hh`）自行 `loadAndInclude`（D1 后调校验但加载未统一）；
- `ApuSoC::simulate_instantiate`（`src/tlm/cluster/apu_soc.cc`）自行加载 `cpu_topology`/`gpu_topology` 并包装。

⇒ D3-α 其余切片应在**不改对外 ChStream 平面**的前提下，把这些容器迁移到共享蓝图基座，为后续容器蓝图化提供单一入口。

## What Changes

**In Scope**：

- 共享蓝图基座 helper（`cpptlm::blueprint`，header-only）：`load_blueprint(path)` = `JsonIncluder::loadAndInclude(path)` + `validate_blueprint(bp, path)`；按需提供复制/命名 helper（`<prefix><i>`，仅做消重，不搬 `cu_count` 钳位语义）。
- 迁移三入口：`ComputeCluster`（`cu_template`）· `CepMeshInterconnect`（`params.template`）· `ApuSoC`（`cpu_topology` / `gpu_topology`）改走共享 `load_blueprint`；保持 `ComputeCluster` 的 `cu_count` 1..64 钳位、`cu{i}` 命名、`cu_template` 空早退，保持 `CepMeshInterconnect` / `ApuSoC` 既有行为。
- 测试：保留/扩展 `[tlm_unit][blueprint]` 负例/正控；补基座语义与行为保持断言；回归既有拓扑配置。

**Out of Scope**：

- ⛔ 不新增并行容器基类 / 不新增 `BlueModule` 命名 / 不改继承树（容器仍 `SimModule`，非 `TlmUnit`）。
- ⛔ 不切换对外 ChStream 平面；不改 `cu_template` / `params.template` / `cpu_topology` / `gpu_topology` 的语义；不新增 JSON 键。
- ⛔ 不做 D4 `port_count`（V16-7）· D5 类型级蓝图注册表/完整 V16-6 · D3-β 外部平面转换 · P5/P6。
- ⛔ 无 main spec delta（行为保持重构；若实施发现外部行为变化，另补 delta 并重审）。

## Capabilities

- 蓝图加载/校验（及可选复制）统一到 `cpptlm::blueprint` helper；三入口消除重复加载路径。
- 既有蓝图装配行为保持不变（`cu_count` 钳位 / `cu{i}` 命名 / `cu_template` 空早退 / `ApuSoC` 包装）。
- D3-α 过渡态 5 条边界继续成立（不改 ChStream 平面、不引 `TlmUnit` 类型绊线、不碰 D3-β 依赖）。

## Impact

**受影响面**：`include/utils/blueprint_contract.hh`（或新增 `include/utils/blueprint_base.hh`）· `src/tlm/cluster/compute_cluster.cc` · `include/tlm/cep/cep_mesh_interconnect.hh` · `src/tlm/cluster/apu_soc.cc` · 测试文件（扩展/新增）。

**风险**：与 D1 改动面重叠 ⇒ 顺序依赖 D1 已落地；`ApuSoC::wrap_template_as_module` 语义易改坏；`ComputeCluster` 钳位/空早退易回归。

**回滚**：单 change 可 revert（helper + 三入口 + 测试）；行为保持 ⇒ 无数据/配置迁移。

## Acceptance

- [ ] **AC-1（基座统一）**：`cpptlm::blueprint::load_blueprint`（`loadAndInclude` + `validate_blueprint`）与可选复制 helper 存在；`ComputeCluster` / `CepMeshInterconnect` / `ApuSoC` 三入口均走该 helper；grep 无残留手写蓝图加载/重复校验路径。
- [ ] **AC-2（行为保持）**：`[tlm_unit][blueprint]` 既有负例/正控全绿；`ComputeCluster` `cu_count` 1..64 钳位、`cu{i}` 命名、`cu_template` 空早退有测试覆盖且不变；`CepMeshInterconnect`/`ApuSoC` 既有正控绿。
- [ ] **AC-3（零回归）**：`[simmodule][gpu]` · `[cep][e2e][mesh]` · `[e2e][config][new-configs]` · `[tlm_unit]` 全绿；ctest `blueprint_contract_check` 绿；`openspec validate cpptlm-tlm-unit-blueprint-base-container-migration --strict` valid。
- [ ] **AC-4（边界守卫）**：新增 diff 不含 `TlmUnit` 继承/对外端口平面/JSON 键/公开 API 变更；`docs_sync_check.sh --strict` + `agents_md_lint.py --all --strict` 通过；验收报告落 `.rddf/reviews/cpptlm-tlm-unit-blueprint-base-container-migration-verify.md`。
