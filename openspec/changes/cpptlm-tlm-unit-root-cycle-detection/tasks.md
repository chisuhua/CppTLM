## Tasks

- [x] ### Task 1: 核心实现与契约落地（AC-1 / AC-2 / AC-3 / AC-4）
  - 端口粒度 `(unit_path, port_label)` 顶点 + 两方向桶环检测（canonical 双向双边 / legacy 单边）；仅 ChStream pair 排除出图
  - `AssemblyContext` 端口粒度边按 `(owner, generation)` 归属 + 按代整批撤销；层内提前失败 + 自建域根 factory 全树收口（跨层环）
  - 基类逻辑转发边 helper（`registerLogicEdge`，Request/Response 反向派生）；`ModuleFactory::detect_cycle` 公开纯函数形态不变
- [x] ### Task 2: 正负例测试与回归验证（AC-1 / AC-2 / AC-3 / AC-4）
  - `test/test_tlm_unit_json_assembly.cc` 的 `[x25-root-cycle]`：跨层环、逻辑边跨层环、合法多跳链、ChStream 双向互连不误报、二次装配 `AssemblyContext` 边计数快照
  - `test/test_tlm_unit_directional_cycle.cc` DC-AC7 文案 / DC-AC12 边表形态按新口径同步（覆盖不减少）；非 TlmUnit 旧路径零回归
- [x] ### Task 3: 契约与状态同步（AC-5）
  - delta：`openspec/changes/cpptlm-tlm-unit-root-cycle-detection/specs/tlm-unit-packet-plane/spec.md`（`## MODIFIED Requirements`：`tlm-unit-assembly-cycle-detection` + PPR-13/14/16/17/18）
  - ADR SU：`ADR-X.21`（D7）/ `ADR-X.22`（D7/V22-19）/ `ADR-X.24` / `ADR-X.25`；doc20/README 状态指针
  - 验证：`openspec validate cpptlm-tlm-unit-root-cycle-detection --strict` 通过；`[x25-root-cycle]` 全绿
