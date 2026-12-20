## Tasks

- [x] ### Task 1: 核心实现与契约落地（AC-1 / AC-2 / AC-3）
  - 唯一递归端点解析器 `tlm_resolve_rel`（深度上限 `kMaxTlmResolveDepth = 32`）；TlmUnit Packet 端点任意深度路径 + `outputs`/`inputs` 递归别名
  - 显式连接模式声明（canonical / legacy，仅挂 Initiator 单端；未声明/双标硬错误）；端口标签/角色校验；非 TlmUnit 旧路径 `WARN+continue`/wildcard/数字索引零回归
  - 嵌套 inline connections 引用祖先/根硬错误；父子边界与 `collectExternalPairs()`；实现：`src/core/module_factory.cc`、`include/core/tlm_unit_packet_port.hh`
- [x] ### Task 2: 正负例测试与回归验证（AC-1 / AC-2 / AC-3 / AC-4）
  - `test/test_tlm_unit_json_assembly.cc` 的 `[x25-resolver]`：V25-2 模式/标签/角色/数字索引零回归正控、V25-3 canonical 反向回程、V25-7 递归别名/祖先引用/别名循环/超深度、V25-10 dotted latency!=0
  - 既有断言按新模型口径同步改写（覆盖不减少）：`test/test_tlm_unit_packet_plane.cc`、`test/test_tlm_unit_directional_cycle.cc`
- [x] ### Task 3: 契约与状态同步（AC-5）
  - delta：`openspec/changes/cpptlm-tlm-unit-general-resolver/specs/tlm-unit-packet-plane/spec.md`（含 `## MODIFIED Requirements`：`tlm-unit-exposed-packet-routing` / PPR-12 递归解析深度）
  - ADR SU：`ADR-X.21` / `ADR-X.22` / `ADR-X.24` / `ADR-X.25`；doc20 + `docs/architecture/README.md` 状态指针；「嵌套 inline 引用祖先/根 ⇒ 硬错误」rationale 登记于 design 说明
  - 验证：`openspec validate cpptlm-tlm-unit-general-resolver --strict` 通过；`[x25-resolver]` 全绿
