# D3-α 其余切片设计交办：蓝图基座统一 + 容器蓝图化（2026-12-16 · architect）

> 性质：architect 设计交办（供 planner 草案 improvement/change 的输入；非 ADR）
> 依据：`docs/architecture/16-tlm-unit-subtopology-system-design.md` §3.3 / §5（2026-12-16 D3-α/D3-β 裁决）
> 前置状态：D1 `cpptlm-tlm-unit-blueprint-contract-gate` 已实施且验收 PASS（commit `b8687670`，verify `.rddf/reviews/cpptlm-tlm-unit-blueprint-contract-gate-verify.md`；`doc16` V16-4 已勾）
> 范围：仅在 doc16 §5 已批准的 **D3-α** 内；不改对外 ChStream 平面；不含 D3-β / P5 / P6 / D4 / D5

## 一、基座形态（核心设计决定）

**采用共享 helper 层，不新增容器基类、不新增 `BlueModule` 命名、不改继承树。**

- 落点：`include/utils/blueprint_contract.hh`（D1 已建立 `cpptlm::blueprint::validate_blueprint`）扩展为蓝图基座 helper 层，或新增同目录 `include/utils/blueprint_base.hh`（header-only，namespace `cpptlm::blueprint`）；最终文件名由 builder design 定，但须满足下述 API 语义。
- 原因：doc16「纪律」明令「⛔ 不得新增 `BlueModule` 命名或并行容器基类」；现有容器均为 `SimModule`（经 `internal_factory` 装配），共享 helper 不会引入第二继承树，也不会把容器变成 `TlmUnit`（`dynamic_cast<TlmUnit*>` 端点语义会触发跨平面约束）。
- **helper 语义（D3-α 最小面）**：
  1. `load_blueprint(path)`：`JsonIncluder::loadAndInclude(path)` + `validate_blueprint(bp, path)`（统一 `#include` 展开 + 契约校验，违例错误含路径；D1 已有校验）。
  2. `instantiate_blueprint(ModuleFactory&, const json&)`（薄封装 `internal_factory->instantiateAll` 或由容器直接调用；语义与现有一致，不吞错）。
  3. 复制/命名规范化 helper（仅当能消重时提取）：把蓝图 `modules` 扩展为 `count` 份、名称为 `<prefix><i>`（当前 `ComputeCluster` 的 `cu0..cuN` 语义），`connections` 语义保持现状（每份初始 `connections` 为空/按现有实现）；`count` 钳位 `1..64` 保持在 `ComputeCluster`（模块自身语义，不塞进通用 helper）。
- 不做：不引入 JSON 新键、不改变 `cu_template` / `params.template` / `cpu_topology` / `gpu_topology` 的参数名与语义；不新增蓝图格式。

## 二、迁移对象与行为保持

| 容器 | 现有蓝图入口 | D3-α 迁移动作 | 必须保持 |
|---|---|---|---|
| `ComputeCluster` | `cu_template_path_`（`src/tlm/cluster/compute_cluster.cc`） | 用 `load_blueprint` 替代手写 `loadAndInclude`+校验；复制逻辑复用 helper（若提取） | `cu_template` 为空早退（子 ComputeCluster 场景）；`cu_count` 1..64 钳位；`cu{i}` 命名；内联 `modules`/`connections` 语义 |
| `CepMeshInterconnect` | `template_path_`（`include/tlm/cep/cep_mesh_interconnect.hh`） | 用 `load_blueprint` 替代手写加载+校验；直接 `instantiateAll(blueprint)` 语义不变 | 主拓扑 `outputs`/`inputs` 仍由基类解析；蓝图不带 `outputs`/`inputs`（D1 契约） |
| `ApuSoC` | `cpu_topology_` / `gpu_topology_`（`src/tlm/cluster/apu_soc.cc`） | 用 `load_blueprint` 替代两处加载+校验；`wrap_template_as_module` 保持现状（是否抽 helper 另行判定，非本切片必做） | 包装成 `cpu`/`gpu` 子模块、`modules[0]` 语义、递归 `simulate_instantiate` 行为 |
| `TpcCluster` / `GpcCluster` / `GpuCluster` | 不直接加载蓝图（`cu_template` 透传） | **不迁移代码**（只做回归覆盖；如发现直接加载点再纳入 design） | `cu_template` 透传、层级参数与命名 |

**不做**：不把上述容器改为 `TlmUnit` 子类；不切换外部端口到 Packet 平面；不做 `port_count`（D4）；不做类型级蓝图注册表（D5）；不做 CPU/GPU 生产拓扑到 TlmUnit 的迁移（P5/P6）。

## 三、过渡态 5 条边界复核（doc16 §5 2026-12-16 裁决，全部继续适用）

1. **平面边界**：D3-α 不改任何容器对外 ChStream 接口；`TlmUnitPacketPort ↔ ChStream*Port` 直连仍绝对禁止（`ADR-X.21` D3b 不豁免）。
2. **类型绊线边界**：容器不作为 `TlmUnit` 继承；不在 `PortManager` 注册 L1 裸 ChStream 端口；不新增「直接属主为 `TlmUnit`」的多层 exposed 引用；带 `latency` 的 ChStream 边仍留在非 `TlmUnit` 端点路径。
3. **能力宣称边界**：D3-α 完成 ≠ P6 完成 ≠ 外部 Packet 契约达成；不得称「业务拓扑已基于 TlmUnit」。
4. **语义排除边界**：多入向转发（X.18 B-5）与单元自发事务（X.18 D7）仍不支持；不得引 `P-6.2a/b` 为已支持。
5. **时效与回滚边界**：本切片不涉及平面切换 ⇒ 无需按容器列过渡态白名单；回滚单位 = 本 change（helper + 各容器迁移 + 测试），按父链子树规则仍适用于未来 D3-β。

## 四、变更切分与验收建议（供 planner 草案）

- 建议 **独立 change**（依赖 `cpptlm-tlm-unit-blueprint-contract-gate`），不并入已完成的 D1 change；不触碰 D3-β/P5/P6/D4/D5。
- 建议 AC：
  - **AC-1（基座统一）**：共享 `cpptlm::blueprint` 加载/校验（及可选的复制 helper）存在；`ComputeCluster` / `CepMeshInterconnect` / `ApuSoC` 均经该 helper 加载蓝图；无第二套手写 validate 逻辑（grep 验证）。
  - **AC-2（行为保持）**：D1 的 `[tlm_unit][blueprint]` 负例/正控全部保留并绿；`ComputeCluster` 的 `cu_count` 钳位/`cu{i}` 命名与 `cu_template` 空早退有现有测试覆盖且不变；`CepMeshInterconnect` / `ApuSoC` 既有正控绿。
  - **AC-3（零回归）**：`[simmodule][gpu]` · `[cep][e2e][mesh]` · `[e2e][config][new-configs]` · `[tlm_unit]` 全绿；`blueprint_contract_check` ctest 绿。
  - **AC-4（边界守卫）**：不新增 `TlmUnit` 继承 / 不新增公开 API/JSON 键；`git diff` 证明无端口平面/继承树改动；`openspec validate --strict` valid（若无需 main spec delta，须在 proposal 明确说明"行为保持 refactor，无 spec delta"）。
- 不在本切片：`V16-6`（类型级注册表 / 完整多实例隔离，归 D5）、`V16-7`（`port_count`，归 D4）。

## 五、开放问题（进入 planner/design 前需确认，默认按建议）

1. **复制 helper 是否在本切片提取**：`ComputeCluster` 是当前唯一复制者；建议提取最小「按 prefix/count 复制 modules」helper 以符合 doc16「复制」目标，但不把 `1..64` 钳位与 `cu_template` 默认空值语义挪进 helper。
2. **`wrap_template_as_module` 是否纳入 helper**：仅 `ApuSoC` 使用；建议本切片保持原位（避免提炼成无第二个用户的抽象），如 D5 有复用再提。
3. **是否给 `tlm-unit-assembly-surface` 加 requirement**：本切片为行为保持重构，建议**无 main spec delta**（如实施中发现外部可观察行为变化，再补 delta 并重走评审）。
