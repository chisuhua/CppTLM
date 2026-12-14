# cpptlm-tlm-unit-subtopology

**ac_sharing**: full
**source_improvement**: cpptlm-tlm-unit-subtopology
**siblings**: []
**优先级**: P0


## Why

- **阻塞下游**：`ADR-X.22`（JSON 装配面）的 V22-1/V22-2/V22-3/V22-12 判据**以 `TlmUnitPacketPort` 存在为前提**，本 change 不落地则下游 change 不可开工。
- **现状是静默失败面**：`classify_endpoint` 无类型判定 ⇒ TlmUnit 端点解析失败会落 `WARN+continue` 或 wildcard 建默认端口（`module_factory.cc:781-785,733-738`）；跨平面直连会被 Step 7a mirror「静默建成」而无守卫。二者都必须变成 fail-loud。
- **环 = 进程崩溃**：Packet 平面为同步投递（`simple_port.hh:57-63`），`unitA → unitB → unitA` 无界递归至栈溢出，⛔ 不可诊断。装配期检测是唯一 fail-loud 出口。
- **所有权是真实泄漏面**：入向不释放 / 出向失败不释放 / 成功后误 release（UAF）三种形态必须由契约钉死，否则 ASan 与 `PacketPool::current_usage()` 只能事后发现。

| 依据 | 来源（一手） | 要点 |
|---|---|---|
| 决策真源 | `docs/adr/ADR-X.21-tlm-unit-packet-plane-contract.md`（**Proposed**） | D1 复用 `connections[]` / D2 `TlmUnitPacketPort` 薄子类 / D3 失败路径硬错误 / D3b 平面守卫 / D4 latency 禁非零 / D5 入向出向所有权 / D6 send false fail-loud / D7 mirrorExisting 注册 / D7b Step 7c 分流 / D8 范围与冻结 |
| 环检测义务 | 同文件 `## Status Update`（2026-12-04） | 装配期 SHALL 对 TlmUnit Packet 出向图做环检测，命中 ⇒ 硬错误并输出环路径；复用 `classify_endpoint`，禁双实现；⛔ 不采纳运行时 `hop_count` 阈值 |
| 上游内核 | `docs/adr/ADR-X.20-tlm-unit-transaction-kernel.md`（Accepted，已实施归档） | D3 `TxnBlock` 入账本 / D4 跨 TlmUnit deep copy / V-20 发送失败 fail-loud；`include/core/tlm_unit.hh` 已存在 |
| 端口机制 | `docs/adr/ADR-X.15-simmodule-exposed-port-data-path.md`（Accepted） | `outputs[].internal` + `findInternalPath` + Step 7c 分类；**单层限制 D6②**（仅约束 ChStream 路径） |
| 设计目标 | `docs/architecture/16-tlm-unit-subtopology-system-design.md` §3.2 / §3.5 | 外部 Packet / 内部 ChStream Bundle 的边界形态 |
| 现状事实 | 本改进的代码锚点 | `classify_endpoint` 现状**无类型判定**（`module_factory.cc:1400-1432`）；Step 6 SimModule 自身端口不可达（`:711-738`）；mirror 在 Step 7a 产生（`:870-873`）；去重先于分类（`:594-620` vs `:711`） |

## What Changes

**In Scope**:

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

**Out of Scope**:

- `EventQueue` 延迟调度（`ADR-X.21` 选项 E，独立 backlog）。
- 非 `TlmUnit` Packet 连接的 `latency` 惰性（X.21 已接受债务）。
- JSON 装配面（构造期端口注册 / `on_assembled()` / parent 链 / 端点判定顺序 / L1~L4 引用分层）⇒ `cpptlm-tlm-unit-json-assembly`。
- 多层 exposed 的实现（本 change 只定上限）。
- 跨层环检测（`ADR-X.22` D7 已声明为本契约面之外；需 peer 访问 + 端口枚举两项新 core API）。
- PoC `attach_*` 退役（`ADR-X.22` D8 只定时点）。
- 冻结面改动（`ADR-X.21` D8：`ADR-DGPU-08` §2.4 四头 / CEP 冻结面）。
- **修复 IC5 载体路径假绿**：`test/test_cep_engine_and_numbering_contract.cc:229-231` 的 4 条路径中 `include/tlm/pcie/pcie_bundles_tlm.hh` 与 `include/tlm/gpu/pcie_endpoint_ip.hh` **磁盘不存在** ⇒ `file_modified` 恒 false、断言恒真。另案（backlog：修复 IC5 冻结面载体路径假绿）。
- **测试夹具共享头**：本 change 与 `cpptlm-tlm-unit-json-assembly` 共用一套 `TlmUnit` 测试子类与拓扑 JSON（P1 复用 P0 类型），⛔ 各造一套近重复 fixture；抽出时点在 P0（本 change 只承诺「类型可被 P1 复用」）。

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

## Acceptance

- [ ] **AC-1 = V-1**：仓内配置/schema 不出现 `packet_connections`；Packet 连接全部走 `connections[]`。
- [ ] **AC-2 = V-2**：`TlmUnitPacketPort` 满足 `static_assert(std::is_base_of<MasterPort/SlavePort, ...>)`；端口经 `mirrorExisting*` 注册（⛔ `add*`）；⛔ 无第三端口族。
- [ ] **AC-3 = V-3**：端点解析为/声明为 `TlmUnit` 但未解析（裸名 / 拼错）⇒ 装配**硬错误**，不落 wildcard / 7c。
- [ ] **AC-4 = V-3e**：`unitA.pkt_out -> xbar.req_in[0]`（两端可解析）⇒ 装配**硬错误**（跨平面守卫）。
- [ ] **AC-5 = V-3f/V-3g（引用形态已钉死 · 2026-12-05 用户裁决修订）**：**exposed ↔ exposed** 形态（`hostA.ext ↔ hostB.ext`，两侧均为声明过的 exposed 标签）⇒ 装配**成功**；**自身端口**形态（`unit.pkt_out` / `sibling.pkt_in`）由**本 change 的 Step 6 L1 fallback** 解析并接线，成功路径的 AC 断言以 **exposed ↔ exposed** 为主（PPR-11），自身端口形态额外覆盖硬错误类断言（PPR-03/04/06/07/13/14）与正控。
  > ✅ **原冲突已消解（2026-12-05 用户裁决）**：本条原写「自身端口形态属 D3 硬错误面、其成功化归 `cpptlm-tlm-unit-json-assembly` 的 L1 fallback」，与 **AC-4**（跨平面守卫要求该形态**先可解析**）、spec `tlm-unit-endpoint-classification`（「凡端点**解析为 TlmUnit 端口** … SHALL 走 TlmUnit Packet 规则」）、ADR-X.22 **D3**（L1 = `module.label`，「同层 Step 6，需补 fallback，仅端点类型判定为 TlmUnit 时启用」）与 **D4**（判定顺序第 ② 步 = 自身 PortManager 标签）四处互相矛盾。
  > **裁决 = 按 spec + AC-4 + ADR-X.22 D3/D4 为准**，L1 fallback 留在本 change。⇒ 连带影响：`cpptlm-tlm-unit-json-assembly` 的实施对象表 #3 已标注为「已由 subtopology 落地 ⇒ 本 change 不重复实现，改为回归守卫」，#4 收窄为「非 TlmUnit 端点的口径统一」。原逐条对照表保留在 `design.md §4.1`（作为决策史）。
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

