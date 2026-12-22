# 19 — TlmUnit 叶子壳化试点设计（P5 / D6 首切片）

> **版本**: 0.2.1（2026-12-18）
> **状态**: ✅ 已实施并归档（2026-12-20 归档；AC-1~AC-8 全 PASS；设计审稿 oracle + critic APPROVE · 0 BLOCKER）
> **作者**: architect
> **Parent**: `docs/architecture/15-tlm-unit-architecture.md` §7 P5 行 · `docs/architecture/16-tlm-unit-subtopology-system-design.md` §5 D6 行 / §3.1 边界规则
> **关联 change**: `openspec/changes/archive/2026-12-20-cpptlm-tlm-unit-p5-leaf-shell-pilot/`（已归档）
> **AC 映射**: §6 的 V-P5-1~V-P5-8 → change AC-1~AC-8（2026-12-18 已回填）
> **审稿记录**: `.rddf/reviews/19-tlm-unit-leaf-shell-pilot-design.md`
> **前置**: D2 Packet 边界硬化（已落地）· `ADR-X.18` / `ADR-X.20` / `ADR-X.21` / `ADR-X.22`（Accepted）· `ADR-X.23`（所有权）

## 1. 背景与问题

**P5 目标（真源）**：

- `docs/architecture/15-tlm-unit-architecture.md` §7 P5 行：业务叶子先被 `TlmUnit` 壳包住；Bundle 接口只在壳内；对外只暴露 Packet；验收要点 =「**对外仅 Packet；Bundle 不越壳；事务信息 round-trip 不丢失**」。
- `docs/architecture/16-tlm-unit-subtopology-system-design.md` §5 D6 行：叶子壳化试点（Bundle 经 `TlmUnit` 对外）+ Legacy 清退，分批 change。

**现状资产**：`TlmUnitPacketShell`（`include/core/tlm_unit_packet_shell.hh` / `src/core/tlm_unit_packet_shell.cc`，change `cpptlm-tlm-unit-json-assembly` AC-14）已具备：外部 Packet 端口（`req_in`/`rsp_out`）+ 壳内 ChStream 平面 + `on_assembled()` 单叶内接 + `collectExternalPairs()` 移交进环检测图 + `ShellOutstanding` 通道状态机（ADR-X.18 D4）+ 身份 codec（`TxnBlock` 8 字段）。它是**身份往返样板**，尚未承载真实业务数据。

**现状缺口（读码核实）**：

1. **payload 业务字段不越壳**：`encode_shell_request` 只调 `from_block(block, bundle)`（`include/core/tlm_unit_codec.hh:183-190`），`CacheReqBundle` 的 `address`/`size`/`is_write`/`data` 留在全零；`tick()` 的响应侧只调 2 参 `encode_external_response(*rsp, block)`（`src/core/tlm_unit_packet_shell.cc:152`），`CacheRespBundle` 的 `data`/`error_code` 未写回 payload。⇒ 真实叶子（`CacheTLM`）收到的业务请求恒为零值、响应业务结果丢失。
2. **`Packet::cmd` 不保全**：请求侧 `outstanding_.begin(block, unitName())`（`src/core/tlm_unit_packet_shell.cc:126`）未带 `cmd`，响应侧 2 参 `encode_external_response` 也不设 `cmd` ⇒ 违反 doc17 P-0.5「出向响应必须保留 `Packet::cmd`」。
3. **「Bundle 不越壳」只有文档、无装配守卫**：`configs/tlm_unit_packet_shell.json:15-17` 的 `"outputs": [{"internal": "mem.req_out", "external": "req_out"}]` 把壳内叶子的 ChStream 端口暴露成外部标签；当前无 connection 引用它，但一旦被引用，Step 6 的 exposed 分支 / Step 7c 会走通用 exposed ChStream 路径把它与顶层 ChStream 端口直连（`is_tlm_pkt_port` 只认 Packet 端口，ChStream 两端均 false ⇒ 过跨平面守卫）⇒ 旁路壳。无装配期守卫拒绝这类暴露。
4. **无真实业务叶子经壳的判据**：AC-14 只用 `MemoryTLM` 且请求全零（`cmd`/`address`/`data` 未设），删掉字段映射仍绿 ⇒ 反假绿要求未满足；无单 outstanding 交互 / payload 边界 / 壳化配置的判据。
5. **措辞歧义**：doc15 §7 P5 行「ChStream Bundle 接口经壳对外」「旧直连路径下线」「NICTLM 等」按字面可读成「保留 ChStream 对外接口」「试点里就删旧路径」「试点就含 NICTLM」—— 与 §3.1 边界规则（Bundle 不得出现在 `TlmUnit` 外部）和零回归要求冲突，须在本设计修订。

## 2. 目标与非目标

### 2.1 目标

- **G1**：一个**真实业务叶子**（`CacheTLM`）经既有生产壳 `TlmUnitPacketShell` 装配并跑通「写 → 读」业务往返（外部仅 Packet，Bundle 不越壳）。
- **G2**：补齐 **packet payload ↔ Cache Bundle 业务字段映射**（address / 读写 / 有效长度 / data / response_status）与 `Packet::cmd` 还原（P-0.5）。
- **G3**：装配期 **「Bundle 不越壳」守卫**：`TlmUnit` 的内部 ChStream 端口不得经 `outputs`/`inputs` 暴露到壳外（声明期 + 连接期）。
- **G4**：可机判判据（§6）+ 逐字段变异表；零回归；无新增壳类型 / 模板壳 / 新 extension。

### 2.2 非目标（明确 Out of Scope）

- ⛔ **不删旧直连路径**：不改 `configs/**` 既有 ChStream 直连拓扑，不做弃用标记；「旧直连路径下线」归 D6 后续逐项 change（试点配置内该叶不得有壳外 ChStream 边即可）。
- ⛔ 不做 P6 容器迁移、不做 D3-β 外部平面转换（不把 `ComputeCluster` / `CepMeshInterconnect` 等改 `TlmUnit`）。
- ⛔ 不做 NICTLM（NoCFlitBundle 双边界/多 flit）、不做流水化叶子包壳（ADR-X.20 V-25：Phase 1~4 禁止；独立关联 token 是 Phase 5 前置，未定）。
- ⛔ 不做多入向转发（X.18 B-5）/ 单元自发事务（X.18 D7）。
- ⛔ 不模板化 / 不泛化壳、不新增壳类型、不新增基类或编解码注册表（第二 Bundle 族需求另案）。
- ⛔ 不给 `TlmUnitPacketShell` 加 `params`（它是**零参数准入类型**，`include/core/param_admission.hh:110-113`）；映射口径走代码常量 + 本设计。
- ⛔ 不引入新 extension / 不改 `tlm_generic_payload` 核心字段集 / 不改 4 个冻结头 / 不改 23 ABI。

## 3. 设计决策

### 3.1 试点叶子 = `CacheTLM`（D-P5-1）

| 候选 | 结论 | 理由 |
|---|---|---|
| **`CacheTLM`** | ✅ **试点** | 单入单出 ChStream 叶（端口标签 `req_in`/`resp_out`，命中现壳候选判定）；**同拍响应**（`tick()` 消费 req 即写 `resp_out_`，无跨拍 pending ⇒ 天然满足 V-25「同一配对通道单在途」）；`CacheReqBundle`/`CacheRespBundle` 族与现壳一致；生产蓝图有用例（`configs/templates/compute_unit_v1.json`） |
| `MemoryTLM` | ❌ 不作主试点叶（保留为现示例叶；可作可选补充验证） | functional 零延迟模式可用（且 `size`/`error_code` 路径可观测），但 timing-mode 的 `pending_resps_` 队列允许多笔延迟响应 ⇒ 与 `ADR-X.20` V-25 冲突（Phase 1~4 禁止包流水化叶子）；纳入须分模式声明 |
| `NICTLM` | ⏸ D6 后续批次 | 4 端口 Dual（PE 侧 Cache 族 + net 侧 `NoCFlitBundle` 异构）+ 多 flit；需双边界设计，超出「单入口单出口 Cache 族」试点 |
| 测试桩 / 测试叶 | ⛔ 作生产壳 | AC-14 已明令「不得以测试 fixture 冒充生产壳」（**叶侧 spy 夹具仅用于字段观测判据**，壳仍用生产 `TlmUnitPacketShell`） |

**约束**（试点叶资格，供后续 D6 批次沿用）：单外部入向（X.18 B-5）· 每配对通道单在途（V-25）· 无自发事务（X.18 D7）· 叶子的请求/响应 Bundle 属壳支持的 Cache 族。

### 3.2 壳载体：复用 `TlmUnitPacketShell`（D-P5-2）

| 方案 | 结论 | 理由 |
|---|---|---|
| **A. 复用现壳 + 补业务映射 / cmd 还原** | ✅ | 已是唯一注册生产壳（`include/modules_cluster.hh:115`）+ 零参数准入；端口类型级声明、`on_assembled` 单叶内接、`collectExternalPairs` 环检测、`ShellOutstanding` 状态机全部现成 ⇒ 试点只补真缺口 |
| B. 模板化 / 泛型壳（按 Bundle 族 traits） | ❌ 本次 | 第二 Bundle 族（NICTLM / NoCFlit）尚无需求落点 ⇒ 过早抽象（AI slop 风险） |
| C. 新建 Cache 专用壳类型 | ❌ | 双壳并存 ⇒ 双真源；`TlmUnitPacketShell` 本就只覆盖 Cache 族 |

**保持不变的既有契约**：外部端口名 `req_in`（upstream Target）/ `rsp_out`（downstream Initiator）与端口类型；壳内「恰好 1 个 ChStream leaf（`req_in`/`resp_out` 齐备）」的候选判定（含 `V22-18` 收窄后的既有守卫，⛔ 不得改写其语义）；构造期镜像注册（端口存在性不依赖 `params`）；`payload_type_id()` 名称与语义（`"tlm_unit.packet_shell.payload"`；`type_id` 由调用方写进 `TxnBlock`，边界只要求已注册）。

**能力宣称边界**：`TlmUnitPacketShell` 本轮 = **「Cache 族 · 单入向 · 单出口」生产壳**（非通用壳）。

### 3.3 payload ↔ Cache Bundle 业务字段映射（D-P5-3）

**单一真源（三域正交，ADR-X.18 D1）**：`TxnBlock` 管身份 · `Packet::type` 管方向 · **`Packet::cmd` 管读写**。⛔ 不读 `tlm_generic_payload::cmd`（避免双源）；`cmd ∉ {CMD_READ, CMD_WRITE}`（含 `CMD_INVALID`）⇒ `TlmUnitBoundaryError`。

**有效载荷长度** `L := TxnBlock.len`（唯一定义）；`payload->get_data_length()` 只是缓冲容量（`PacketPool::acquire()` 至少 256B，见 `include/core/ext/packet_pool.hh:119-121`）⇒ ⛔ 不得当业务长度。**试点宽度 `1 ≤ L ≤ 8`**（`data` 为 64-bit；`L == 0` ⇒ fail-loud —— 消除 `CacheTLM` 忽略 `size` 与 `MemoryTLM` 按 `size` 拷贝的行为分裂；`L > 8` ⇒ fail-loud，⛔ 不静默截断）。

**校验顺序与既有优先级（不可倒挂）**：
1. 先按 `decode_external_request` 的既有优先级做**结构校验**：空包 → 非事务类型（`is_transaction_type`）→ payload 存在性 → 方向（`PKT_REQ`）→ `handle != 0`（strict）→ `payload_type` 已注册 → `validate_block`。这些分支无副作用、不 `upsert`、不推进水位。其中 `validate_block` 在 `decode_external_request` 内执行（**不纳入**下述前置守卫谓词；其违例同样在 `upsert` 前被 decode 拒掉，无账本/水位副作用）。
2. **仅当结构守卫成立时**才做本族业务校验：`cmd ∈ {CMD_READ, CMD_WRITE}` → `1 ≤ L ≤ 8` → `L ≤ payload->get_data_length()`（容量）。
3. 通过后调 `decode_external_request` 提交入账（`tracker.upsert`；ingress 的 `allocate_handle()` 在此才推进水位）。

**落实写法（方案 A，零改 codec）**：壳的前置业务校验只在结构守卫成立时执行 —— `pkt != nullptr && is_transaction_type(pkt->type) && pkt->isRequest() && pkt->payload != nullptr`，且只读 `raw = get_txn_block(*pkt->payload)` 满足 `raw.handle != kInvalidHandle || inboundMode() == ingress` 且 `payload_type_registry::instance().contains_id(raw.type_id)`。任一不满足 ⇒ **直接落入 `decode_external_request`**，由其按既有优先级抛错（空包 / 非事务类型包 / 缺 payload / 方向违例 / 缺失 `TxnBlock` / `payload_type` 未注册）——⛔ 不得提前解引用 `pkt->payload`，⛔ 不得用 `cmd`/`L` 抢报。通过结构守卫 ⇒ 做 `cmd → 1≤L≤8 → L≤capacity` 三检（失败直接 `TlmUnitBoundaryError`，不调 decode）⇒ 通过再调 `decode_external_request` 入账。**备选 B**（codec 拆无副作用纯校验入口）会改既有 codec 面并放宽 V-P5-7，本稿不取。

**请求（Packet → `CacheReqBundle`）**：

| Packet / TxnBlock | → `CacheReqBundle` | 说明 |
|---|---|---|
| `payload->get_address()` | `address` | 64-bit |
| `Packet::cmd`（`CMD_WRITE`→true / `CMD_READ`→false） | `is_write` | 唯一读写来源 |
| `L` | `size` | 试点口径 `size == len`（≤8 ⇒ 合法；Packet 面当前无独立协议 size 载体，见 §5 O-3 / §6 V-P5-8） |
| `payload->get_data_ptr()` 前 `L` 字节（小端，其余零填充） | `data` | ≤8B |
| `TxnBlock` 8 字段（既有 `from_block`） | `txn_handle` / `parent_handle` / `sibling_*` / `completion` / `type_id` / `payload_len` / `flags` | `payload_len == len` |

**响应（`CacheRespBundle` → Packet）**：

| `CacheRespBundle` | → Packet 侧 | 说明 |
|---|---|---|
| `data` 前 `L` 字节 | 响应 payload data buffer（先 `set_data_length(L)` 再写，高位零） | 使 `payload->get_data_length() == TxnBlock.len == L`（doc15 §5.2 先 resize 后写） |
| `error_code` == 0 / ≠ 0 | `payload->set_response_status(TLM_OK_RESPONSE / TLM_GENERIC_ERROR_RESPONSE)` | 非零分支 `CacheTLM` 恒不触发（`error_code` 恒 0）⇒ 须用测试叶夹具覆盖，⛔ 不得称由 `CacheTLM` 覆盖 |
| `TxnBlock`（覆写后）+ `PKT_RESP` + **`Packet::cmd` 还原** | `encode_external_response(pkt, block, cmd)` **3 参** | `cmd` 在 `complete_from_leaf` 返回后**立即**取 `outstanding_.last_completed_cmd()`（`include/core/tlm_unit_codec.hh:377`）并当场传入；⛔ 2 参形式丢 `cmd`（P-0.5 违反） |
| `is_hit` / `first` / `last` | **不越界**（显式声明，不映射；⛔ 不建新 extension —— doc15 §5.1 只允许 `tlm_generic_payload` 核心 + 唯一 `TxnBlock` extension） | 声明项，不充当判据 |
| `ErrorContextExt`（`Packet::set_error_code`） | **不在本试点** | 归既有错误架构（ADR-X.2），本壳不读不写 |

**落点与失败顺序**：

- 映射代码归**壳侧**（`TlmUnitPacketShell` 私有 helper / 壳专用函数）——⛔ 不写进通用 `encode_shell_request`（跨 Bundle 族共用的身份 codec）。
- **先校验 + 编码，后 `outstanding_.begin(...)` arm**（把 `:126` 的 `begin` 移到 encode 之后）：编码/校验失败不残留 REQ 槽；若保留「先 arm 后 encode」⇒ 失败路径必须显式 `abort_request()`。区分既有语义：回声违例 = 终态（槽保持占用）；编码拒绝 = 请求未发出（释放槽）。
- 请求侧 `begin(block, pkt->cmd, unitName())` 3 参 + 响应侧 3 参 `encode_external_response`。
- **响应包 RAII**：`Packet* rsp = PacketPool::get().acquire()` 之后若映射/校验抛错不得泄漏；释放用 RAII 守卫（`PacketReleaseGuard` 无 `dismiss()`，若用须在 `rsp_out_->send(rsp)` 前把 `guard.p` 置空——`send` **恒消费**，否则双释放）。

### 3.4 装配期不变量「Bundle 不越壳」守卫（D-P5-4）

**不变量**（doc16 §3.1 边界规则的执行）：任何 `TlmUnit` 实例（含递归）的内部 ChStream 端口，不得经宿主 `outputs`/`inputs` 暴露标签在壳外被解析或连接。

**两落点（均装配期 fail-loud，复用 `fail_hard` 单点，⛔ 禁字符串扫 JSON / 测试断言充数）**：

1. **声明期（承重）**：在 `ModuleFactory::instantiateAll` **本层 Step 4.5 之后、Step 5/6 之前**（此时内层 Step 7a 已把子叶 ChStream 端口 mirror 进其 `PortManager`，且早于 Step 6 exposed 预绑定）遍历本层 `module_instances` 中所有 `TlmUnit` 的 `outputs`/`inputs`：解析 internal 路径到实际端口，**解析为 `nullptr` 或非 `TlmUnitPacketPort*`（如 `ChStream*Port`）⇒ 硬错误**。**未被任何 connection 引用也拒**（修「声明表达泄漏」）。每层 `instantiateAll` 各查一次 ⇒ 嵌套壳天然逐层覆盖。端口角色不限（`outputs` 里暴露 `TlmUnitPacketPortTarget` 合法，兼容 AC-6 `test/test_tlm_unit_json_assembly.cc:869-871`）。
2. **连接期兜底**：Step 7c 对 exposed 路径按 `exposed_owner_is_tlm`（`internal_path` 首段属主为 `TlmUnit`）判定，不判 `container` 类型；owner 为 `TlmUnit` 且解析端口非 `TlmUnitPacketPort*` ⇒ 硬错误（现 `is_tlm_pkt_port` 只认 Packet 端口，ChStream 两端均 false ⇒ 漏进通用 exposed ChStream 分支）。⚠️ 声明期拦住全部合法 JSON 后此兜底在正常路径不可达 ⇒ **须有独立变异载体**（声明期之后注入暴露，如测试钩子/`addOutputConfig`，或直接测 Step 7c 判定）证明兜底承重（V-P5-4）。

**不误伤**：`TlmUnit` 暴露**子 `TlmUnit` 的 Packet 端口**仍合法（V22-10 / AC-6 形态）；非 `TlmUnit` 容器的 exposed ChStream（如 `CepMeshInterconnect` 的 D5 AC-4 用例）不受影响。**非 `TlmUnit` 外层容器暴露子 `TlmUnit` 内部 ChStream 端口** ⇒ 按内部路径首段属主判定，同样硬错误（负例见 V-P5-4）。

**示例配置（就地修漏，不换叶）**：删 `configs/tlm_unit_packet_shell.json:15-17` 的 `outputs` 行并改 `description`（「单层 re-exposed」表述与 Bundle 不越壳冲突）；**保持 `MemoryTLM` 叶不动**（该配置被 AC-14 三例 + M4-AC3 复用：`test/test_tlm_unit_json_assembly.cc:898/966/1746`，换叶会牵连候选数/延迟假设）。**试点配置另建独立文件**（见 §3.5）。载体二选一已裁定：示例配置就地删 `outputs`（必须）＋ 试点独立配置。

### 3.5 配置与装配形态（D-P5-5）

- **试点 JSON 保持生产可加载**（独立文件，与示例配置分开）：一个 `TlmUnitPacketShell` 条目 + inline `modules`（1 个 `CacheTLM` 叶）+ 无 `outputs` + `connections: []`（磁盘配置不写测试对端类型——Step 0.3 未注册类型预扫描会拒）。
- **E2E 在测试内注入已注册 `TlmUnit` 对端并走 `connections[]`**（`peer.pkt_out → shell.req_in`、`shell.rsp_out → peer.pkt_in`），覆盖 `is_tlm_unit_spec` 直通（`src/core/module_factory.cc:1162-1166`）的 JSON Packet 接线；不只靠 C++ 手工 `PortPair`（AC-14 形态）。
- 测试夹具（仅测试文件内注册）：**spy 叶夹具**（直读 `CacheReqBundle` 的 `address`/`size`/`is_write`/`data`，逐字段变异判据）· **延迟响应测试叶**（跨拍在途 / V-P5-5）· **报错叶夹具**（`error_code != 0` 覆盖）。
- 装配顺序沿用既有：inline child 实例化 → `on_assembled()` 内接 leaf 的 `req_in`/`resp_out`（`BindSource::kShellHook`）→ `collectExternalPairs()` 移交 factory → 环检测图。
- **旧直连路径**：试点不删不改；试点配置里该叶无壳外 ChStream 边（这是「下线」在试点粒度下的最小可判形态）。

### 3.6 能力边界与过渡态合规（D-P5-6）

- P5 试点完成 ≠ P6 完成 ≠ 外部 Packet 契约全达成；不得宣称「业务拓扑已基于 `TlmUnit`」。
- 不改容器继承、不改容器对外 ChStream 平面、不引入多入向/自发事务（不得引 `P-6.2a/b` 为多入向已支持）。
- 冻结面（`ADR-X.22` `tlm-unit-frozen-surface` 4 头）与 23 ABI 零改动。

## 4. 后果与代价

**正面**：真实业务叶经 Packet 边界闭环可证（含业务字段与 `cmd`）；「Bundle 不越壳」从文档规则变为装配硬错误；壳从身份样板升级为可承载 Cache 族业务；为 D6 后续批次提供可复用样板与判据。

**负面 / 代价**：契约收紧（`Packet::cmd` 必须有效、`1 ≤ len ≤ 8`）——既有 AC-14 / M4-AC3 用例需同步补 `cmd`（此前是桩期漏洞，非回归）；payload 映射固定在壳侧、仅支持 Cache 族（第二族要另立设计）；`size == len` 是试点口径，独立协议 size 不支持；`TlmUnit` 暴露面收紧为「仅 `TlmUnitPacketPort*`（含未引用声明）」。

**回滚**：additive（壳侧映射 + cmd 还原 + 装配守卫 + 示例配置/测试）；单 change 可 revert；无接口/字段/冻结面改动。

## 5. 风险与开放项

| # | 项 | 处置 |
|---|---|---|
| O-1 | 泛型壳 / 模板化（第二 Bundle 族） | 不在本试点；NICTLM 等另立设计 |
| O-2 | 多笔在途 / 独立关联 token | `ADR-X.20` Phase 5 前置；本次不做（V-25 单在途） |
| O-3 | 独立协议 `size` 字段（试点 `size == len`） | 若需独立语义另案（需新载体，不可偷偷扩 Bundle）；本试点须在 ADR SU / spec 记该口径 |
| O-4 | `is_hit`/`first`/`last` 不越界 | 显式声明（非判据）；不造 extension |
| O-5 | 旧直连路径下线判据 | D6 后续逐项 change |
| O-6 | `ErrorContextExt` 与 `error_code` 的关系 | 不在本试点（归 ADR-X.2） |
| O-7 | 已知边界 (a) ~~`TlmUnitPacketShell` 无 `do_reset`（在途 `outstanding_` 不随层次 reset 清空）~~ **已修复（`cpptlm-tlm-unit-reset` C1：壳覆写 `do_reset` + 按角色收口 + 迟到响应丢弃；见 doc20 §4.4 / LEAF-SHELL-09）**；(b) C++ 直取 `getInternalInstance()` 绕开 JSON 暴露守卫；(c) 异构已注册 `type_id`（如 32B `PocWire` 以 `len=8` 送入）按 `len` 语义解码、不检布局 | 登记，不扩 scope（§6 不设判据） |
| O-8 | `MemoryTLM`(functional + `set_backing_view`) 可作可选补充验证 | 可选；不替代 `CacheTLM` 主试点 |
| R-1 | 既有用例不设 `Packet::cmd` | change 内同步改（AC-14 / M4-AC3） |
| R-2 | 守卫误伤合法 exposed（子 `TlmUnit` Packet / 非 `TlmUnit` ChStream） | §6 V-P5-3/V-P5-4 正控覆盖 |
| R-3 | `CacheTLM` 的 `hit_latency`/`miss_latency` 只进 stats 不生效 | 测试不按配置延迟写死循环上界；实测请求→响应拍数写入测试 |
| R-4 | `PacketPool` 默认 256B 容量被误当业务长度 | §3.3 钉死 `L` 为唯一有效长度 + §6 V-P5-1 默认 256B 容量正控 |

## 6. Verification（可勾选验收判据，前瞻）

> **判据回填（2026-12-22 · architect）**：依据 change `cpptlm-tlm-unit-p5-leaf-shell-pilot` 归档验收（`.rddf/reviews/cpptlm-tlm-unit-p5-leaf-shell-pilot-verify.md`，AC-1~AC-8 全 PASS · 已用轮次 1）按上方 AC 映射逐条回填 V-P5-1~V-P5-8；判据文本零变更。

- [x] **V-P5-1（真实叶子业务往返 + 逐字段变异表）**：
  - 真实 `CacheTLM`：**多地址**写入不同非零值 + 交叉读回 + 未写地址读 0（单地址「写→读」杀不死 address / is_write 变异）；响应 `Packet::cmd` 还原（P-0.5）；`TxnBlock` 8 字段逐等、`type_id`/`len` 不丢。
  - **spy 叶夹具**（同一生产壳 `TlmUnitPacketShell` 内）直接断言收到的 `address`/`size`/`is_write`/`data` ⇒ **逐字段变异表**：删 `address` / 删 `size` / `is_write` 恒 true（或恒 false）/ 删 `data` 的各变异**各自独立判红**；若用纯 `CacheTLM` 验 `is_write` 则须加 hit/miss stats 断言。
  - **默认 256B 容量正控**：`PacketPool::acquire()` 后不 `set_data_length`（cap=256），`len=8` 与 `len=4` 经壳通过（防「capacity 当 len / 断言 len==capacity」误实现）。
- [x] **V-P5-2（payload 边界 fail-loud + 账本零残留）**：`cmd == CMD_INVALID` / `L == 0` / `L > 8` / `L > capacity`（构造 `cap=4, L=6`，先过 `L≤8` 检查）/ 缺 payload / 未注册 `payload_type` ⇒ `TlmUnitBoundaryError`（消息含字段名 + 单元路径）；**校验顺序 = `cmd` → `1≤L≤8` → `L≤capacity`**，但**既有错误优先级不得被抢报**：`PKT_CREDIT_RETURN`（非事务类型包）、方向违例、strict 缺 `TxnBlock`（`handle==0`）、未注册 `type_id` 仍报既有专属错误（先于 `cmd`/`L`，见 §3.3 方案 A）。拒绝发生在 `tracker.upsert` 之前 ⇒ 账本无幽灵项、ingress 不推进 handle 水位；REQ 槽不残留（下一笔合法请求可通）；请求/响应池计数回基线（响应 `acquire()` 后写入抛错不泄漏、不双释放）。`error_code != 0` 用测试叶夹具覆盖（CacheTLM 恒 0，不得称由其覆盖）。
- [x] **V-P5-3（Bundle 不越壳 · 声明期）**：`TlmUnit` 条目 `outputs`/`inputs` 解析到 ChStream 端口**或 `nullptr`** ⇒ 装配硬错误，**即使 `connections` 为空**（负例 = 旧示例配置那一行）；断言专属错误消息。正控：`TlmUnit` 暴露子 `TlmUnit` 的 Packet 端口仍装配成功（保 V22-10 / AC-6，含 `outputs` 里暴露 `Target` 的形态）。
- [x] **V-P5-4（Bundle 不越壳 · 连接期兜底独立变异）**：在声明期之后注入暴露（测试钩子/`addOutputConfig`）或直测 Step 7c 判定 ⇒ 连接期守卫独立判红（证明不是声明期单层掩盖）；`shell.<暴露的 ChStream 标签>` ↔ 顶层 ChStream 模块 ⇒ 硬错误 + 专属消息（非 `isBound` 偶发拦截）；**非 `TlmUnit` 外层容器暴露子 `TlmUnit` 内部 ChStream** ⇒ 同样硬错误（按内部路径首段属主判定）⚠️ 构造该负例须避开声明期短路（例如测试夹具把 ChStream 端口直接 mirror 在不带 `outputs` 的 `TlmUnit` 自身 `PortManager` 上，或在声明期之后注入外层暴露）；非 `TlmUnit` 容器 exposed ChStream（`CepMeshInterconnect` 既有用例）仍成功（零误伤）。
- [x] **V-P5-5（单在途边界）**：同拍 `CacheTLM` 往返 + **实测请求→响应拍数**写入测试；跨拍在途用**延迟响应测试叶**（`CacheTLM` 同拍无法触发）：第二笔请求在 REQ awaiting 时到达 ⇒ fail-loud 含「单 outstanding」（不静默丢 / 不泄漏）。
- [x] **V-P5-6（装配形态与示例配置）**：试点 JSON（独立文件）生产可加载（壳 + 单 `CacheTLM`、无 `outputs`、`connections: []`）；E2E 在测试内注入已注册 `TlmUnit` 对端并走 `connections[]`（`peer.pkt_out → shell.req_in`、`shell.rsp_out → peer.pkt_in`）；示例配置就地删 `outputs`（**不换叶**）后 AC-14 三例 + M4-AC3 仍绿（候选数用例不受叶类型更换影响）。
- [x] **V-P5-7（零回归 + 约束可机判）**：`[tlm_unit]` 全套 + `[pcie]`/`[cep]`/`[dgpu_soc_timing]`（V16-8 口径）+ `[simmodule]` + `test_tlm_unit_packet_plane.cc` 全绿；`--list-types` 无新增类型（无新 `TlmUnit` 壳类型 / 模板壳）；`include/core/tlm_unit_codec.hh` 既有身份路径语义不变（只增壳侧 helper）。
- [x] **V-P5-8（契约与文档同步）**：main spec delta（`tlm-unit-assembly-surface` ADDED `tlm-unit-leaf-shell` 或等价 requirement：外部仅 Packet / payload 映射表 / Bundle 不越壳 / fail-loud）+ **`ADR-X.22` SU**（TlmUnit exposed 收窄为「仅 `TlmUnitPacketPort*`（含未引用声明）+ 两落点」；`size == len` 试点口径；`type_id` 只查注册不辨布局）+ `doc15 §7 P5` 措辞修订（「壳内保留 ChStream；对外只暴露 Packet」「旧直连路径试点保留」「`CacheTLM` 先行、NICTLM 归后续批次」）+ `doc16 §5 D6` 指针 + `docs/architecture/README.md` 索引 + `include/core/AGENTS.md` 壳能力边界。

**责任边界**：本设计不含实施代码；立项 / change 由 planner，实施 / 测试由 builder，验收由 verifier。
