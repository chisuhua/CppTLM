---
name: cpptlm-tlm-unit-subtopology
priority: P0
phase: phase-1
category: core-impl
type: feature
主题: 通用基础架构 (事务/错误/复位/拓扑/metrics) v1.2 治理完成
依赖:
- ADR-X.21
- ADR-X.20
- ADR-X.15
- ADR-X.18
来源: 决策源 `docs/adr/ADR-X.21-tlm-unit-packet-plane-contract.md`（Proposed · oracle 2
  轮 + critic 1 轮 · 0 BLOCKER）+ 其 2026-12-04 Status Update（装配期环检测义务，由 `ADR-X.18` V-14
  提出）· 上游真源 `ADR-X.20`（已实施归档）
生成时间: 2026-12-04
状态: "✅ 已归档（2026-12-05 · openspec/changes/archive/2026-12-05-cpptlm-tlm-unit-subtopology；AC-1~AC-14 PASS（AC-6 附 worktree 环境例外），见 .rddf/reviews/cpptlm-tlm-unit-subtopology-verify.md）"
roadmap_ref:
  project_id: 通用基础架构 (事务/错误/复位/拓扑/metrics) v1.2 治理完成
  phase: phase-1
last_feedback_id: feedback-20261204-004
last_feedback_at: '2026-12-04T18:54:50+00:00'
feedback_status: noted
---

# improvement: cpptlm-tlm-unit-subtopology

**主题**: 通用基础架构 (事务/错误/复位/拓扑/metrics) v1.2 治理完成
**优先级**: P0 | **来源**: `ADR-X.21`（Proposed）· 环检测义务来自其 2026-12-04 SU
**阶段**: phase-1（通用基础架构） | **分类**: core-impl | **类型**: feature

> **范围声明（关键）**：本 change = **`ADR-X.21` 的 D1~D8 + D7b + SU 环检测**，即「`TlmUnit` 外部 Packet 平面」。
> 它**不**包含 JSON 装配面（构造期注册 / `on_assembled()` / parent 链 / 端点判定顺序 / 嵌套引用分层）—— 那是
> `cpptlm-tlm-unit-json-assembly`（依赖本 change 先落地）。
> **本 change 必须回答一个 X.21 明确留给它的问题**：`TlmUnit` Packet 分支的**层数上限**（X.21 D7 末段：由 D2 change design 定义）。

> **交付物锚点**：本 change 的价值 = **装配期可判定的平面契约**（解析 / 守卫 / 所有权 / 环）= 可被测试断言的 fail-loud 行为，
> **不是**「多了一个端口类」。⇒ 验收重心落在「越界 ⇒ 硬错误」「零回归」「ASan 无泄漏/UAF」「环 ⇒ 硬错误」四者可机判，
> 文件存在性只作辅助。

## 架构依据

| 依据 | 来源（一手） | 要点 |
|---|---|---|
| 决策真源 | `docs/adr/ADR-X.21-tlm-unit-packet-plane-contract.md`（**Proposed**） | D1 复用 `connections[]` / D2 `TlmUnitPacketPort` 薄子类 / D3 失败路径硬错误 / D3b 平面守卫 / D4 latency 禁非零 / D5 入向出向所有权 / D6 send false fail-loud / D7 mirrorExisting 注册 / D7b Step 7c 分流 / D8 范围与冻结 |
| 环检测义务 | 同文件 `## Status Update`（2026-12-04） | 装配期 SHALL 对 TlmUnit Packet 出向图做环检测，命中 ⇒ 硬错误并输出环路径；复用 `classify_endpoint`，禁双实现；⛔ 不采纳运行时 `hop_count` 阈值 |
| 上游内核 | `docs/adr/ADR-X.20-tlm-unit-transaction-kernel.md`（Accepted，已实施归档） | D3 `TxnBlock` 入账本 / D4 跨 TlmUnit deep copy / V-20 发送失败 fail-loud；`include/core/tlm_unit.hh` 已存在 |
| 端口机制 | `docs/adr/ADR-X.15-simmodule-exposed-port-data-path.md`（Accepted） | `outputs[].internal` + `findInternalPath` + Step 7c 分类；**单层限制 D6②**（仅约束 ChStream 路径） |
| 设计目标 | `docs/architecture/16-tlm-unit-subtopology-system-design.md` §3.2 / §3.5 | 外部 Packet / 内部 ChStream Bundle 的边界形态 |
| 现状事实 | 本改进的代码锚点 | `classify_endpoint` 现状**无类型判定**（`module_factory.cc:1400-1432`）；Step 6 SimModule 自身端口不可达（`:711-738`）；mirror 在 Step 7a 产生（`:870-873`）；去重先于分类（`:594-620` vs `:711`） |

## 范围

- **In Scope**（逐条映射到 `ADR-X.21` 的 D / V）：
  - **D1**：Packet 连接一律走既有 `connections[]` + Step 5/6 + `PortPair`；⛔ 不新增 `packet_connections` 键。
  - **D2**：新增 `TlmUnitPacketPort`（initiator/target），为 `MasterPort`/`SlavePort` 薄子类；不继承 `ChStreamModuleBase`、不走 `StreamAdapter`；边界校验 `TxnBlock` / `payload_type`，越界 ⇒ `TlmUnitBoundaryError`；`TlmUnit` 端点**禁纯数字标签**。
  - **D3**：扩 `classify_endpoint` 识别 `TlmUnit` 端点；解析失败（含裸名 / 拼错）⇒ 装配**硬错误**；⛔ 不落 wildcard、不落 Step 7c 四后缀；非 `TlmUnit` 端点**零回归**。
  - **D3b**：平面守卫 —— 一端 `TlmUnitPacketPort`、另一端 `ChStream*Port`（含 Step 7a mirror 端口）⇒ 硬错误。
  - **D4**：`TlmUnit` packet connection `latency != 0` ⇒ fail-loud；检查点**前置到 Step 5 去重循环内**（分类后、去重前）。
  - **D5**：入向原包由接收方释放；出向一律 `clone_for_split()` 副本；成功所有权转移、失败发送方释放；`send` 返回后不得再访问原包。
  - **D6**：`send` 返回 false ⇒ `TlmUnitBoundaryError`（fail-loud，不重试不静默丢弃）。
  - **D7**：端口类型级 C++ 声明 + `mirrorExisting*` 注册；⛔ 禁 `add{Up,Down}streamPort`；⛔ 无 `packet_ports` 键。
  - **D7b**：Step 7c TlmUnit 分流 —— 宿主 exposed 子 `TlmUnit` 端口 / 双 exposed 子 `TlmUnit` 互连 ⇒ 走 Packet 接线，不被四后缀/顶层对端/硬错误⑤ 判死。
  - **X.21 SU（2026-12-04）**：装配期环检测（TlmUnit Packet 出向图），命中 ⇒ 硬错误 + 输出环路径。
  - **层数上限**：本 change design **必须**定死 —— 轴 = **exposed 引用深度**（⛔ 不是 `SimModule::MAX_DEPTH=8` 的内联 `modules` 嵌套轴）；建议 **单层**；超限由 **Step 7c 的 TlmUnit 分支主动拒**（消息含「层数上限」字样），⛔ 不得静默按单层解释、⛔ 不得用单层绿宣称多层已支持。
  - **硬错误通道（唯一定义）**：装配期硬错误 = `connection_failed=true` + stderr（含实例名 / 环路径 / 标签）+ `instantiateAll` 返回 false；⛔ 与运行期 `TlmUnitBoundaryError`（来自 `send`）混用。
  - **D3b 开口收窄**：`TlmUnitPacketPort` 的另一端 ⛔ **必须是** `TlmUnitPacketPort` —— ChStream（含 Step 7a mirror 端口）与普通 legacy `MasterPort`/`SlavePort` 一律硬错误。⚠️ 本条是 X.21 D3b 未覆盖开口的收窄；若 architect 判定越界 ⇒ 在 change design 阶段回退并登记义务，⛔ 静默选择性实现。
  - **钩子自建 pair 的归属（为 P1 预留）**：P1 的 `on_assembled()` 所建 `PortPair` MUST 经 factory 登记进 `port_pairs_`（否则环检测不可见）；本 change 的 pass MUST 扫 `port_pairs_` **全量**且**可在 Step 9 之后重跑**。
- **Out of Scope**：
  - `EventQueue` 延迟调度（`ADR-X.21` 选项 E，独立 backlog）。
  - 非 `TlmUnit` Packet 连接的 `latency` 惰性（X.21 已接受债务）。
  - JSON 装配面（构造期端口注册 / `on_assembled()` / parent 链 / 端点判定顺序 / L1~L4 引用分层）⇒ `cpptlm-tlm-unit-json-assembly`。
  - 多层 exposed 的实现（本 change 只定上限）。
  - 跨层环检测（`ADR-X.22` D7 已声明为本契约面之外；需 peer 访问 + 端口枚举两项新 core API）。
  - PoC `attach_*` 退役（`ADR-X.22` D8 只定时点）。
  - 冻结面改动（`ADR-X.21` D8：`ADR-DGPU-08` §2.4 四头 / CEP 冻结面）。
  - **修复 IC5 载体路径假绿**：`test/test_cep_engine_and_numbering_contract.cc:229-231` 的 4 条路径中 `include/tlm/pcie/pcie_bundles_tlm.hh` 与 `include/tlm/gpu/pcie_endpoint_ip.hh` **磁盘不存在** ⇒ `file_modified` 恒 false、断言恒真。另案（backlog：修复 IC5 冻结面载体路径假绿）。
  - **测试夹具共享头**：本 change 与 `cpptlm-tlm-unit-json-assembly` 共用一套 `TlmUnit` 测试子类与拓扑 JSON（P1 复用 P0 类型），⛔ 各造一套近重复 fixture；抽出时点在 P0（本 change 只承诺「类型可被 P1 复用」）。

## Why

- **阻塞下游**：`ADR-X.22`（JSON 装配面）的 V22-1/V22-2/V22-3/V22-12 判据**以 `TlmUnitPacketPort` 存在为前提**，本 change 不落地则下游 change 不可开工。
- **现状是静默失败面**：`classify_endpoint` 无类型判定 ⇒ TlmUnit 端点解析失败会落 `WARN+continue` 或 wildcard 建默认端口（`module_factory.cc:781-785,733-738`）；跨平面直连会被 Step 7a mirror「静默建成」而无守卫。二者都必须变成 fail-loud。
- **环 = 进程崩溃**：Packet 平面为同步投递（`simple_port.hh:57-63`），`unitA → unitB → unitA` 无界递归至栈溢出，⛔ 不可诊断。装配期检测是唯一 fail-loud 出口。
- **所有权是真实泄漏面**：入向不释放 / 出向失败不释放 / 成功后误 release（UAF）三种形态必须由契约钉死，否则 ASan 与 `PacketPool::current_usage()` 只能事后发现。

## What Changes

| # | 改动面 | 落点 | 对应 |
|:--:|---|---|---|
| 1 | 新增 `TlmUnitPacketPort`（initiator/target） | 新头（`include/core/` 或 `include/tlm/`，由 change design 定） | D2 |
| 2 | `classify_endpoint` 提取为共享函数并前置到 Step 5 去重循环 | `src/core/module_factory.cc:594-620` → `:1400-1432` | D3 / D4 |
| 3 | `classify_endpoint` 增加 `TlmUnit` 类型分支（失败路径硬错误） | 同上 | D3 |
| 4 | Step 6/7a 之后增加平面守卫（含 mirror 端口） | `module_factory.cc:711-788, 861-874` | D3b |
| 5 | Step 7c 增加 TlmUnit 分流（先于硬错误④/⑤） | `module_factory.cc:1399-1519` | D7b |
| 6 | 新增装配期环检测 pass（TlmUnit Packet 出向图） | 装配期（Step 7 之后 / Step 9 之前，由 design 定） | X.21 SU |
| 7 | 边界所有权 / deep copy / send false | `TlmUnitPacketPort::send/recv` + `TlmUnit` 边界处 | D5 / D6 |
| 8 | 层数上限定义 + 判据 | change design + 测试 | D7 末段 |

## Acceptance

- [ ] **AC-1 = V-1**：仓内配置/schema 不出现 `packet_connections`；Packet 连接全部走 `connections[]`。
- [ ] **AC-2 = V-2**：`TlmUnitPacketPort` 满足 `static_assert(std::is_base_of<MasterPort/SlavePort, ...>)`；端口经 `mirrorExisting*` 注册（⛔ `add*`）；⛔ 无第三端口族。
- [ ] **AC-3 = V-3**：端点解析为/声明为 `TlmUnit` 但未解析（裸名 / 拼错）⇒ 装配**硬错误**，不落 wildcard / 7c。
- [ ] **AC-4 = V-3e**：`unitA.pkt_out -> xbar.req_in[0]`（两端可解析）⇒ 装配**硬错误**（跨平面守卫）。
- [ ] **AC-5 = V-3f/V-3g（引用形态已钉死 · 2026-12-05 用户裁决修订）**：**exposed ↔ exposed** 形态（`hostA.ext ↔ hostB.ext`，两侧均为声明过的 exposed 标签）⇒ 装配**成功**；**自身端口**形态（`unit.pkt_out` / `sibling.pkt_in`）由**本 change 的 Step 6 L1 fallback** 解析并接线。⚠️ 原条款「自身端口形态属 D3 硬错误面、其成功化归 P1 的 L1 fallback」与 **AC-4**（跨平面守卫要求该形态**先可解析**才谈得上被守卫拦）及 spec `tlm-unit-endpoint-classification`（「凡端点**解析为 TlmUnit 端口** SHALL 走 TlmUnit Packet 规则」）**互相矛盾**；2026-12-05 用户裁决：**按 spec + AC-4 为准，L1 fallback 留在本 change**。
- [ ] **AC-6 = V-4 零回归（具名清单）**：非 `TlmUnit` 端点缺失 ⇒ 仍 `WARN+continue` + wildcard；具名回归集 = `configs/cep_mesh_e2e.json` / `cep_ssp_e2e.json` / `dgpu_board_v1.json` / `example_simmodule_nested_2level.json` / `example_simmodule_nested_3level_static.json` + `test/test_simmodule_exposed_port_wiring.cc` + `test/test_simmodule_exposed_port_data_path.cc` 全绿；change 级判据 = `./test.sh --mode both` 与 `ctest --test-dir build --output-on-failure` 全绿。
- [ ] **AC-6b（报错存在性不变）**：既有 exposed **拼写错误**配置 ⇒ 报错**存在性**不变（时机可从 7c 前移到 Step 5，但 ⛔ 不得消失、⛔ 不得改判为通过）；Step 5 前置调用只能做**类型探测**，失败/硬错误分支按调用点门控。
- [ ] **AC-7 = V-5（含决定性变异）**：`latency != 0` ⇒ fail-loud；`latency == 0` 正常；**变异用例**：同一 `src->dst` 出现两条、首条 `latency=0` 副本 `latency=5` ⇒ **仍硬错误**（证明检查作用于原始条目而非去重幸存者）。
- [ ] **AC-8 = V-6/V-7**：`send` false ⇒ `TlmUnitBoundaryError`；入向释放 / 出向副本 / 失败发送方释放；ASan 无 UAF/泄漏 + `current_usage()` 归零。
- [ ] **AC-9 = V-8**：`TxnBlock` 8 字段经边界往返逐字段相等。
- [ ] **AC-10 = SU 环检测（三形态 + 图模型 + 可重跑）**：① **自环** `u.p_out → u.p_in`；② **跨实例环** `A→B→A`；③ **嵌套层内环**（内层 factory 各自跑 pass）；三者均 ⇒ 装配**硬错误**，stderr 含**环路径节点序列**（实例名序列，⛔ 只报「有环」）。节点身份 = **实例指针**（⛔ 按名字，防同名跨层误判/漏判）。图模型 = `port_pairs_` 中解析为 `TlmUnit` Packet 端点的边（含 mirror 端口），⛔ 不含代码级转发。pass MUST 扫 `port_pairs_` **全量**且**可在 Step 9 之后重跑**。判定复用 `classify_endpoint`（⛔ 另起识别逻辑）。
- [ ] **AC-11 = 层数上限（轴 = exposed 引用深度）**：change design 明写上限（建议单层，⛔ 与 `MAX_DEPTH=8` 内联嵌套轴混谈）；超出上限的配置 ⇒ **Step 7c 主动硬错误**且消息含「层数上限」字样（⛔ 沿用硬错误② 的通用文案冒充、⛔ 静默按单层解释）。
- [ ] **AC-12 = 冻结面（真实路径 + base ref）**：对 `git diff --name-only <base> -- <path>` 逐条断言空 —— `include/abi/cpptlm_emulator.h`、`include/tlm/gpu/pcie_endpoint_tlm.h`、`include/bundles/pcie_bundles_tlm.hh`、`include/tlm/gpu/pcie_display_device.hh`、`include/tlm/pcie/pcie_endpoint_ip.hh`；`SimModule::simulate_instantiate` 签名不变（锁源 `include/core/sim_module.hh:104-107`）。⚠️ ⛔ 引用现有 IC5 载体（其中 2 条路径磁盘不存在 ⇒ 恒真假绿）。
- [ ] **AC-13 = wildcard/group × TlmUnit**：`group:` 或通配展开后产生的 **TlmUnit 实例裸名** ⇒ **硬错误**（⛔ 落 `add{Up,Down}streamPort` 默认端口、⛔ 被 D3 判成「未解析」后静默 continue）。
- [ ] **AC-14 = 三点可见集**：`classify_endpoint` 提取后，Step 5（mirror 与 pair 都不可见）/ Step 6 / Step 7c（均可见）三点的**结果差异**被显式断言：同一 TlmUnit 连接在 Step 5 不得被误判为「标签未声明」。

## Capabilities

- `TlmUnit` 外部 Packet 端口可被 `ModuleFactory` 装配（`connections[]` 解析 + `PortPair`）。
- 跨平面直连、TlmUnit 端点拼错、非零 latency、出向成环四类错误在**装配期** fail-loud。
- 边界 `Packet*` 所有权有确定归属（入向接收方 / 出向副本 / 失败发送方），可被 ASan 与池计数验证。
- 宿主 exposed 子 `TlmUnit` 端口可正常连线（不再被 Step 7c 四后缀规则判死）。

## Impact

- **触及 `module_factory.cc` 的 Step 5 / 6 / 7a / 7c**（核心热文件）+ 新增端口头；回归面大，零回归必须逐条登记。
- **对既有 ChStream 路径零变化**（D8）：`classify_endpoint` 只对 `TlmUnit` 端点改行为；非 TlmUnit 保持 `WARN+continue`。
- **下游门**：`cpptlm-tlm-unit-json-assembly` 的 V22-1/2/3/12 依赖本 change；本 change 未归档前下游不可开工。
- **风险**：
  - R1 类型判定误伤非 TlmUnit 端点 ⇒ 零回归失守（缓解：AC-6 全量配置回归）。
  - R2 平面守卫评估点落在 mirror 之前 ⇒ 漏检（缓解：AC-4 显式要求 mirror 之后）。
  - R3 latency 检查被去重副本逃逸（缓解：AC-7 固定检查点）。
  - R4 环检测的「出向图」口径不清 ⇒ 漏检（缓解：口径 = `connections[]` 建成的 `PortPair` 边，⛔ 不含代码级转发）。
- **回滚**：D1~D7b 全为新增/硬化，单独 revert 回到现状，无数据迁移；但环检测与平面守卫必须与 `classify_endpoint` 扩展**同 commit** revert（否则中间态漏检）。

## metis 结论

> metis 1 轮（2026-12-04）· 覆盖清单：`cpptlm-tlm-unit-subtopology` + `cpptlm-tlm-unit-json-assembly`（同一轮，逐份处置）。本节只记**本文件**的处置。

| # | Finding | 处置 |
|:--:|---|---|
| M1 | **是否拆成多个 change** | **不拆**（采纳 metis 判据）：① 环检测/守卫与 `classify_endpoint` 扩展**同 commit revert**（原子性）⇒ 拆开产生半装配中间态；② openspec Proposed 存量 = poc + 2 = **3 已触顶**（新提案需先归档）⇒ 再拆直接堵死治理通道；③ 环检测图模型口径与 P1 对齐，拆开会让 P0 反向依赖 P1 真源。⇒ 仅在 builder 估算 >3 人周时启用备选切线（甲 = 装配期 / 乙 = 运行期边界）。 |
| M2 | **AC-5 按字面做不成**（`sibling.pkt_in` 自身端口在 P0 必然命中 D3 硬错误） | **采纳主句（2026-12-05 部分推翻后半句）**：AC-5 主句改为 **exposed↔exposed** ✅ 保留；但「自身端口形态属硬错误面、成功化归 P1」这半句与 AC-4 + spec 冲突 ⇒ 用户裁决 **L1 fallback 留在本 change**（见 AC-5 条款）。 |
| M3 | **环检测 pass 钉在 Step 9 之前 ⇒ P1 钩子建的 pair 永不进图** | **采纳**：AC-10 改为「pass 扫 `port_pairs_` **全量** + **可在 Step 9 后重跑**」；并在 In Scope 登记「P1 钩子所建 pair MUST 经 factory 登记进 `port_pairs_`」。 |
| M4 | **节点身份若按名字 ⇒ 跨层同名误判**（`ModuleGroup` 全局覆盖） | **采纳**：AC-10 钉死「节点 = **实例指针**」。 |
| M5 | **AC-10 缺三形态与路径断言** | **采纳**：补自环 / 跨实例环 / 嵌套层内环 + stderr 含**节点序列**。 |
| M6 | **D3b「二选一」不等价**（②只拦正向；反向被 `PortPair` ctor 静默劫持） | **采纳**：在 P1 收窄为**唯一 = binder tag + 二次绑定断言**（本文件只登记，P0 不实现）。 |
| M7 | **`TlmUnitPacketPort` ↔ 普通 legacy 端口无 AC** | **采纳**：In Scope 增加「另一端 ⛔ 必须也是 `TlmUnitPacketPort`」收窄；⚠️ 标注「若 architect 判定越界 ⇒ change design 阶段回退并登记」。 |
| M8 | **AC-12 抄 IC5 组名 = 假绿**（2 条路径磁盘不存在） | **采纳**：AC-12 改**真实 5 路径 + base ref 断言**，并显式禁引现有载体；IC5 假绿修复登记为 **另案（backlog：修复 IC5 冻结面载体路径假绿）**。 |
| M9 | **P0 无具名回归清单** | **采纳**：AC-6 补 5 份配置 + 2 个测试文件 + `./test.sh --mode both` / `ctest` 全绿。 |
| M10 | **AC-7 检查点不可直接断言** | **采纳**：补决定性变异（首条 0 / 副本 5 ⇒ 仍硬错误）。 |
| M11 | **层数轴未命名**（exposed 深度 vs `MAX_DEPTH=8`）+ 超限判定主体不明 | **采纳**：AC-11 钉死轴 = exposed 引用深度，判定 = Step 7c 主动拒 + 消息含「层数上限」。 |
| M12 | **「硬错误」无通道定义** | **采纳**：In Scope 增加唯一定义（`connection_failed` + stderr + 返回 false）。 |
| M13 | **裸名 × wildcard/group 未覆盖** | **采纳**：新增 AC-13。 |
| M14 | **三点可见集差异会提前触发硬错误①** | **采纳**：新增 AC-6b（报错存在性不变）+ AC-14（三点结果差异断言）；Step 5 只做类型探测。 |
| M15 | **「第一个生产 TlmUnit 壳 + 示例 JSON + E2E」无人认领** | **采纳**：归 `cpptlm-tlm-unit-json-assembly` 的新增 AC（生产派生类 + 示例配置 + 往返），本文件只承诺「测试类型可被 P1 复用」。 |
| M16 | **夹具各造一套近重复** | **采纳**：Out of Scope 登记「共享夹具头，P1 复用 P0 类型」。 |
| M17 | **范围声明整段誊写 ADR ⇒ 漂移** | **不采纳（本轮）**：改为引用式需重排全文，留待 builder P0 生成 `proposal.md` 时收敛（届时以 `proposal.md` 为唯一执行真源）。 |
| M18 | 环检测图模型口径寄居下游 `X.22` D7 | **部分采纳**：本文件已把口径写进 AC-10（自持一份），并登记「口径真源统一（写进 X.21 SU）属 architect 义务」⇒ 漂移风险显式化，⛔ 不静默双写。 |

## Feedback

### feedback-20261204-001

- **source**: rdd-builder
- **kind**: noted
- **created_at**: 2026-12-04T15:24:03+00:00
- **resolution**: open

#### Body

存量缺陷登记（不在本 change 修）：src/core/module_factory.cc Step 6 的端点展开条件 Wildcard::match("*", src_spec) 参数序反了（pattern/str 颠倒）⇒ 恒真 ⇒ 所有 spec 都进通配分支；而通配匹配的是实例名 ⇒ 带点号的 spec（unit.pkt_out）匹配不到任何实例 ⇒ src_names 为空 ⇒ Step 6 根本不处理 dotted 端点（dotted 端点只在 Step 7c 生效）。本 change 的处置：不修（修了会翻转全仓 dotted 连接的解析面 ⇒ 高回归风险），改用作用域受限的直通（is_tlm_unit_spec：仅当 spec 的模块部分确实是 TlmUnit 实例时把 spec 本身加入 src_names/dst_names ⇒ 非 TlmUnit 端点零回归）。⇒ 建议独立立项修参数序（需全仓 dotted 连接解析面回归）。

### feedback-20261204-002

- **source**: rdd-builder
- **kind**: noted
- **created_at**: 2026-12-04T17:48:15+00:00
- **resolution**: open

#### Body

worktree 环境下「读仓库文件」型判据恒红：test_cep_scenario_anchor_reconciliation.cc:140/155/194/232、test_cep_ordering_point_checker.cc:303、test_cep_stub_cache_core.cc:458 全量回归报 6 失败，逐条均为 REQUIRE_FALSE(read_repo_file(...).empty()) —— 断言的是「文件存在」，而 worktree 从 HEAD 建、HEAD 未提交这批 openspec archive/docs 文件（它们只在主仓工作树的未提交集合里）。三条判定依据：①三个测试文件内 grep instantiateAll|ModuleFactory|PacketPool|TlmUnit 无命中（只读文件）；②主仓同一批测试（CPPTLM_SOURCE_DIR 指向主仓）全通过；③失败形态是「文件为空」而非「行为不符」。⇒ 与 cpptlm-tlm-unit-subtopology 无关，但会让后续任何 rdd-builder worktree 流程的 AC 判定失真。建议：把这类测试加「文件缺失 ⇒ SKIP + 显式报告」守卫，或确保判据依赖的 spec/docs 先进基线。

### feedback-20261204-003

- **source**: rdd-builder
- **kind**: noted
- **created_at**: 2026-12-04T18:16:38+00:00
- **resolution**: open

#### Body

rdd-builder worktree 流程会让一批「读仓内文件 / 读 gitignored 证据」型闸恒红：本 change 的 ctest 跑出 13 项失败，逐条双树对照后全部定性为存量或 worktree 隔离所致，零条归因代码。三类机制：① HEAD 落后主仓未提交集合 —— cep_registry_baseline_check 报「文档记 182 个归档 change、实测只有 82」、cep_stub_cache_core / cep_scenario_anchor_reconciliation / cep_all / cep_doc_ref_check / cep_docs_sync_check 均因缺文件红；② 依赖 gitignored 证据 —— cep_full_green_run_check 的 RUN_DIR=experimental/run-20261113-151310-cep-full-green，而 .gitignore:124 排除 experimental/run-*/* ⇒ 新 worktree 天生没有 report.html ⇒ 「基线不绿 ⇒ 变异无意义 ⇒ 中止」；③ ctest 上下文相关 —— cep_e2e_reconcile_mutations 与 cep_ssp_declaration 在主仓 ctest 里同样失败、但手动跑同一脚本两者都绿。另有一条纯存量：rddf_stage_gate 的 P-5 七项（KPI 活口径文档记 0/3）在主仓也红（实测 2/3），先于本 change 存在；cep_gate_selftest 的 7 项 fixture 红全为该项派生。建议：要么在 worktree 创建流程里 carry 这批证据/归档文件，要么给这类闸加「证据缺失 ⇒ SKIP 并显式报告」的守卫，否则每个 change 的 AC-6 判定都要重做一次双树对照。

### feedback-20261204-004

- **source**: rdd-builder
- **kind**: noted
- **created_at**: 2026-12-04T18:54:50+00:00
- **resolution**: open

#### Body

精确机制修正（取代 feedback-002 里「HEAD 落后未提交」的推测）：.gitignore:64 整条排除 openspec/changes/archive/ ⇒ 归档目录只有 379 个文件是历史遗留 tracked，其余全是 gitignored 未跟踪内容。实测：主仓磁盘 184 个归档目录 vs worktree 磁盘 82 个，而两棵树 git ls-files openspec/changes/archive/ 均为 379 ⇒ 102 个归档目录仅存在于主仓工作树。连带后果：① cep_registry_baseline_check 报「文档记 182 ≠ 实测 82」；② 4 个 Catch2 用例（test_cep_scenario_anchor_reconciliation:140/155/194/232、test_cep_stub_cache_core:458、test_cep_ordering_point_checker:303）因 read_repo_file 读不到归档件而 REQUIRE_FALSE(text.empty()) 红；③ 同类还有 experimental/run-*/* 亦被 .gitignore:124 排除 ⇒ cep_full_green_run_check 在 worktree 恒红。⇒ 这不是「该提交未提交」问题，而是**判据依赖被刻意忽略的证据**与 worktree 隔离模型冲突。建议二选一：(a) 把这些证据纳入版本控制（或建独立 evidence 分支并在 worktree 创建时 checkout）；(b) 给读文件型闸统一加「证据缺失 ⇒ SKIP + 显式报告」守卫。否则 rdd-builder 每个 worktree change 的 AC-6 都要重做一次双树对照。
