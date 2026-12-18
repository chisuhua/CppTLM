# cpptlm-tlm-unit-p5-leaf-shell-pilot

**ac_sharing**: full
**source_improvement**: cpptlm-tlm-unit-p5-leaf-shell-pilot
**siblings**: []

## Why

doc15 §7 P5 要求业务叶子先被 `TlmUnit` 壳包住（对外仅 Packet；Bundle 不越壳；事务信息 round-trip 不丢失），doc16 §5 D6 要求叶子壳化试点。现 `TlmUnitPacketShell` 只是 AC-14 的「身份 8 字段」样板：

1. payload 业务字段完全未映射（`CacheReqBundle.address/size/is_write/data` 恒零值），真实叶子（`CacheTLM`）无法被业务驱动；
2. `Packet::cmd` 未记录（`begin(block, unitName())` 2 参）且响应 2 参 `encode_external_response` 不设 `cmd` ⇒ 违 doc17 P-0.5；
3. `configs/tlm_unit_packet_shell.json:15-17` 的 `outputs` 把壳内 ChStream 端口暴露为外部标签，且无装配守卫拒绝（「Bundle 不越壳」只有文档、无执行）；
4. 无真实业务叶子经壳的判据，AC-14 全零夹具删掉映射仍绿（假绿风险）。

- 设计真源：`docs/architecture/19-tlm-unit-leaf-shell-pilot-design.md`（v0.2.1 Draft，已审：oracle 复审 APPROVE + critic arch APPROVE，0 BLOCKER；审稿记录 `.rddf/reviews/19-tlm-unit-leaf-shell-pilot-design.md`）。
- 阶段真源：`docs/architecture/15-tlm-unit-architecture.md` §7 P5 行 + `docs/architecture/16-tlm-unit-subtopology-system-design.md` §3.1 边界规则 / §5 D6 行。
- 既有决策边界：`ADR-X.18`（B-5 单入向 / D7 自发事务排除 / D4 通道状态机 / doc17 P-0.5）· `ADR-X.20`（V-25 同一配对通道单在途；Phase 1~4 禁止包流水化叶子）· `ADR-X.21` D3b · `ADR-X.22`（assembly surface）· `ADR-X.23`（所有权）。

## What Changes

**In Scope**:

- 试点叶子 = `CacheTLM`（`req_in`/`resp_out` 标签、同拍响应、Cache 族）；壳载体 = 复用现 `TlmUnitPacketShell`（不模板化、不新建壳类型；保持零参数准入）。
- 壳侧 payload ↔ `CacheReqBundle`/`CacheRespBundle` 业务字段映射 + `Packet::cmd` 还原（`ShellOutstanding::begin` 3 参 + 3 参 `encode_external_response`）；映射 helper 全在 `include/core/tlm_unit_packet_shell.hh` 私有 / `src/core/tlm_unit_packet_shell.cc` 匿名命名空间（`include/core/tlm_unit_codec.hh` 方案 A 零 diff）。
- 请求路径固定顺序：① `drainRequest()` + `PacketReleaseGuard` → ② 结构守卫（不成立直接落入 `decode_external_request`，不抢报既有错误）→ ③ 单在途预检（`outstanding_.request_awaiting()`，前移至 decode 前 ⇒ 在途拒绝零账本残留）→ ④ 壳侧业务校验（`Packet::cmd` 白名单 `{CMD_READ, CMD_WRITE}` → `1 ≤ L := TxnBlock.len ≤ 8` → `L ≤ payload->get_data_length()`；失败 `TlmUnitBoundaryError` 不调 decode）→ ⑤ `decode_external_request`（唯一 `upsert` / ingress `allocate_handle()`）→ ⑥ 映射 + `encode_shell_request` → ⑦ `outstanding_.begin(block, pkt->cmd, unitName())` → ⑧ `req_out_ad_.write(bundle)` + `send`（失败 `abort_request()` + fail-loud）。
- 响应映射：`bundle.data` 低 `L` 字节（小端序）写入响应 payload（先 `set_data_length(L)` 再写，`get_data_length() == L`；`L=4` 只写低 4 字节、高 4 字节丢弃）；`error_code == 0 → TLM_OK_RESPONSE`、`≠ 0 → TLM_GENERIC_ERROR_RESPONSE`；`complete_from_leaf` 后立即取 `outstanding_.last_completed_cmd()` 传 3 参 `encode_external_response(*rsp, block, cmd)`；响应包用壳内局部 RAII（不改 `include/core/tlm_unit_packet_guard.hh` API，发送前置空指针）防泄漏/双释放。
- 装配期「Bundle 不越壳」守卫两落点（`src/core/module_factory.cc`，`fail_hard` 单点）：声明期（本层 Step 4.5 后、Step 5/6 前；遍历本层 `TlmUnit` 的 `outputs`/`inputs`，**角色无关解析**（同时尝试 `getInternalOutputPort` / `getInternalInputPort` 或直接查子实例 PortManager 上下游）；解析为 `nullptr` 或非 `TlmUnitPacketPort*` ⇒ 硬错误，未引用也拒）+ 连接期 Step 7c 兜底（`exposed_owner_is_tlm`；置于通用 ChStream Step 7c 分支之前；消息含 label + 内部路径，非 `端口已被绑定` isBound 文案）。
- 配置：删 `configs/tlm_unit_packet_shell.json:15-17` 的 `outputs` 行 + 改 `description`（**不换叶**，保留 `MemoryTLM`）；新增 `configs/tlm_unit_leaf_shell_pilot.json`（壳 + 单 `CacheTLM`、无 `outputs`、`connections: []`）。
- 测试：新增 `test/test_tlm_unit_leaf_shell_pilot.cc`（`[tlm_unit][leaf-shell]`）；夹具 spy 叶 / 延迟响应叶 / 报错叶（`ChStreamModuleBase` + `ChStreamAdapterFactory`，`req_in`/`resp_out` 标签，仅测试内注册/局部清理）；既有夹具改点 `test/test_tlm_unit_json_assembly.cc:883-892`（`make_external_request` 补 `pkt->cmd`）+ `:1769-1774`（M4-AC3 手造请求补 `req->cmd`）。
- 契约与同步：delta 落 `openspec/changes/cpptlm-tlm-unit-p5-leaf-shell-pilot/specs/tlm-unit-assembly-surface/spec.md` 的 `## ADDED Requirements`（requirement 固定名 `tlm-unit-leaf-shell`）；`ADR-X.22` SU；`include/core/AGENTS.md` 壳能力边界；`docs/architecture/19-...` 头 `关联 change`/状态行 + `docs/architecture/README.md` 状态行。

**Out of Scope**:

- ⛔ 不删旧直连路径 / 不做弃用标记（下线归 D6 后续逐项 change）。
- ⛔ 不做 P6 容器迁移、不做 D3-β 外部平面转换。
- ⛔ 不做 NICTLM（NoCFlitBundle 双边界/多 flit）、不做流水化叶子包壳（V-25）、不做多入向（X.18 B-5）/ 单元自发事务（X.18 D7）。
- ⛔ 不模板化 / 不泛化壳、不新增壳类型或基类、不新增 `TlmUnitPacketPort` 族、不改 `payload_type_id()` 名称/值。
- ⛔ 不给 `TlmUnitPacketShell` 加 `params`（零参数准入：`include/core/param_admission.hh:110-113`）；不改 `param_admission.hh`；试点配置不给 `CacheTLM` 写 `params`。
- ⛔ 不改 `CacheTLM` / `MemoryTLM` / `ChStreamModuleBase` 业务行为；不改 `ShellOutstanding` 状态机/通道语义；不改 `include/core/tlm_unit_packet_guard.hh` 公共 API（不加 `dismiss()`）；不补 `do_reset`（O-7a）、不修 C++ 直取绕过（O-7b）/ 异构 `type_id` 不检布局（O-7c）。
- ⛔ 不加生产测试钩子 / `CPPTLM_TESTING` 分支 / 静态开关（守卫只在生产装配路径）。
- ⛔ 不引入新 extension、不改 `tlm_generic_payload` 核心字段集、不改 4 个冻结头 / 23 ABI、不改 `include/core/tlm_unit_codec.hh`（方案 A 零 diff）。
- ⛔ 不覆盖 `is_hit` / `first` / `last` 越界（显式声明不映射）；`ErrorContextExt` 不在本 change。
- ⛔ 不改除 `configs/tlm_unit_packet_shell.json` 与新增试点配置外的 `configs/**`；不重写已落盘 doc15/doc16/README 正文（仅状态/指针核对）。

## Capabilities

- 真实 `CacheTLM` 经 `TlmUnitPacketShell`：外部 Packet 端口（`req_in`/`rsp_out`）完成写→读业务往返（address/is_write/data 驱动叶子），响应业务数据 + `Packet::cmd` 还原 + `TxnBlock` 8 字段保真。
- payload 边界 fail-loud 可机判：壳侧 `cmd`（白名单）/ `L`（`1≤L≤8`）/ 容量（`L≤capacity`）校验失败 ⇒ `TlmUnitBoundaryError` 带固定字段名；既有 decode 结构错误（非事务类型 / 方向 / strict 缺 TxnBlock / 未注册 `type_id` / `validate_block`）保留既有专属消息；拒绝不污染账本、不残 REQ 槽、不泄漏。
- 装配期「Bundle 不越壳」可机判：TlmUnit 暴露内部 ChStream（声明期含未引用 / 连接期）⇒ 硬错误；合法 exposed（子 TlmUnit Packet / 非 TlmUnit ChStream）零误伤。

## Impact

- **实现**：`src/core/tlm_unit_packet_shell.cc` + `include/core/tlm_unit_packet_shell.hh`（壳侧 helper）· `src/core/module_factory.cc`（守卫两落点）· `configs/tlm_unit_packet_shell.json`（删 `outputs` + description）· 新增 `configs/tlm_unit_leaf_shell_pilot.json` · 新增 `test/test_tlm_unit_leaf_shell_pilot.cc` · `test/test_tlm_unit_json_assembly.cc`（`:883-892`、`:1769-1774` 补 `cmd`）· spec delta `tlm-unit-leaf-shell` · `docs/architecture/19-...` 状态/`关联 change` · `docs/architecture/README.md` 状态行 · `include/core/AGENTS.md` · `ADR-X.22` SU。
- **零回归面**：`[tlm_unit]` 全套 + `[pcie]`/`[cep]`/`[dgpu_soc_timing]`（V16-8 口径）+ `[simmodule]` + `[chstream]`/`[phase6]`（或等价既有直连回归）+ `test_tlm_unit_packet_plane.cc`；`./build/bin/cpptlm_sim --list-types` 无新增类型；4 冻结头（以 `ADR-X.22` `tlm-unit-frozen-surface` 清单为准）+ `include/abi/cpptlm_emulator.h` `git diff --exit-code` 零 diff；`include/core/tlm_unit_codec.hh` 零 diff；`configs/**` 仅两处变更。
- **风险/回滚**：additive（壳侧映射 + cmd 还原 + 装配守卫 + 配置/测试）；单 change 可 revert；契约收紧（`Packet::cmd` 必须有效、`1≤L≤8`）——既有 AC-14 / M4-AC3 夹具需同步补 `cmd`（桩期漏洞，非回归）。

## Acceptance

- [ ] **AC-1（V-P5-1 · 真实叶子业务往返 + 逐字段变异表）**：真实 `CacheTLM` 经壳：多地址写入不同非零值 + 交叉读回 + 未写地址读 0；`CMD_WRITE` 与 `CMD_READ` 各一笔；响应 `rsp->cmd == 原请求 cmd` 且状态码 `TLM_OK_RESPONSE`；响应 `payload->get_data_length() == L`（L=8 与 L=4；L=4 时响应只写低 4 字节、请求 `data` 高 4 字节零填，小端；请求 Bundle `payload_len == len`、`size == len`）；`TxnBlock` 8 字段逐等、`type_id`/`len` 不丢（spy 叶收到的 `CacheReqBundle` 断言）。**spy 叶夹具**（同一生产壳 `TlmUnitPacketShell` 内、`ChStreamModuleBase` + adapter、`req_in`/`resp_out` 标签、仅测试内注册）：直接断言 `address`/`size`/`is_write`/`data`；逐字段变异各自独立判红：删 address / 删 size / is_write 恒 true / 删 data（纯 `CacheTLM` 验 `is_write` 须加 hit/miss stats 断言）。**默认 256B 容量正控**：`PacketPool::acquire()` 后不 `set_data_length`（cap=256），`len=8` 与 `len=4` 经壳通过。
- [ ] **AC-2（V-P5-2 · payload 边界 fail-loud + 账本零残留）**：壳侧新增业务校验：`Packet::cmd == CMD_INVALID`、`cmd` 非枚举值（如 `static_cast<CmdType>(99)`，验证白名单）、`L == 0`、`L > 8`、`L > capacity`（`PacketPool::get().acquire()` 后 `pkt->payload->set_data_length(4)` 且 `block.len = 6`；⛔ 不用 `acquire_with_min_size(4)` —— 夹到 ≥256B 假绿；⛔ 不复用 `make_external_request` 的 `set_data_length(8)`）⇒ `TlmUnitBoundaryError`，消息含固定字段名 needle（`cmd` / `len` / `capacity` 之一）+ `unitName()`；顺序固定 `cmd → 1≤L≤8 → L≤capacity`；失败在 `decode_external_request` 前 ⇒ `tracker` 无幽灵项、`next_issued_` 不推进、REQ 槽不残留、`PacketPool::get().current_usage()` 回基线、无泄漏/双释放。既有 decode 结构校验（优先级不被抢报）：空包（`pkt == nullptr`）、`PKT_CREDIT_RETURN`（非事务类型）、缺 payload、方向违例、strict 缺 `TxnBlock`（`handle == 0`）、未注册 `type_id`、`validate_block` 违例（`flags != 0` / `sibling_total == 0`）⇒ 仍报既有专属消息（非 `cmd`/`len`/`capacity`）；⚠️ ingress 未注册 `payload_type` 的既有 decode 分支先 `allocate_handle()` 再 `require_registered_payload_type`（`include/core/tlm_unit_codec.hh:139`）⇒ 不纳入「水位不推进」断言（既有行为，不在本 change 修）；未注册 `payload_type` 负例放隔离进程（`test/isolated/tlm_unit_payload_type_probe.cc` 或等价隔离可执行），避开 `test_tlm_unit_kernel.cc:667` A-7 填满 0..255 的顺序依赖。响应侧：`error_code == 0 ⇒ TLM_OK_RESPONSE`；`error_code != 0`（测试报错叶夹具）⇒ `TLM_GENERIC_ERROR_RESPONSE`；`payload->get_data_length() == L`。响应包 RAII：不改 `tlm_unit_packet_guard.hh` API；壳内局部 guard / 发送前 `guard.p = nullptr`；正常与异常路径不泄漏、不双释放（不要求构造「写入抛错」注入点）。
- [ ] **AC-3（V-P5-3 · Bundle 不越壳 · 声明期）**：`TlmUnit` 条目 `outputs`/`inputs` 解析到 ChStream 端口**或 `nullptr`** ⇒ 装配硬错误，**即使 `connections` 为空**（负例 = 原 `configs/tlm_unit_packet_shell.json` 的 `outputs` 行 `mem.req_out`）；错误消息含固定子串（`TlmUnit` + ChStream / 内部路径 `mem.req_out` + 单元路径）；**角色无关解析**：对 `outputs` 与 `inputs` 均同时尝试 `getInternalOutputPort` / `getInternalInputPort`（或直接查子实例 PortManager 上下游）；正控：`ExposeShellUnit`（`outputs`→`leaf2.pkt_in` Target，`test/test_tlm_unit_json_assembly.cc:867-872`）与 `PktShellUnit` / `v22_14` 形态仍装配成功（保 V22-10 / AC-6）。
- [ ] **AC-4（V-P5-4 · Bundle 不越壳 · 连接期 Step 7c 兜底独立变异）**：固定载体 = **非 `TlmUnit` 外层容器 `outputs` 暴露子 `TlmUnit` 自身 `PortManager` 上 mirror 的 ChStream 端口 + 一条 `connections[]` 引用该 exposed 标签（对端为顶层 ChStream 模块 + 数字索引）**，声明期守卫只扫 TlmUnit 条目 ⇒ 不短路，直到 Step 7c 才拒 ⇒ 硬错误 + 专属消息（含 exposed label + 内部路径，且**不含** `端口已被绑定` / `isBound` 文案）；⛔ 不加生产测试钩子/`addOutputConfig` 注入窗口/直测 Step 7c 的内部谓词；非 `TlmUnit` 容器 exposed ChStream（`CepMeshInterconnect` 既有用例）仍成功（零误伤）。
- [ ] **AC-5（V-P5-5 · 单在途边界）**：同拍 `CacheTLM` 往返 + 实测拍数显式断言（一次 `shell.tick()` 后外部 `peer_rsp_in.hasResponse()` 为 true，`ticks == 1`，`REQUIRE` 固定，非注释）；跨拍在途用延迟响应测试叶：第二笔请求在 REQ awaiting 时到达 ⇒ 抛 `TlmUnitBoundaryError` 含「单 outstanding」（接既有 `ShellOutstanding` 文案）、不静默丢、第一笔仍能收到响应、第二笔包已释放（池 `current_usage()` 回基线、无泄漏）、`tracker` 无幽灵项（单在途预检在 decode 前）；不按 `hit_latency`/`miss_latency` 写死循环上界。
- [ ] **AC-6（V-P5-6 · 装配形态与示例配置）**：试点 JSON `configs/tlm_unit_leaf_shell_pilot.json` 生产可加载（壳 + 单 `CacheTLM`、无 `outputs`、`connections: []`，`./build/bin/cpptlm_sim configs/tlm_unit_leaf_shell_pilot.json --cycles 1` 路径可加载）；E2E 在测试内注入已注册 `TlmUnit` 对端并走 `connections[]`（`peer.pkt_out → shell.req_in`、`shell.rsp_out → peer.pkt_in`；对端夹具需同时有 `pkt_out`/`pkt_in`，`PktPeerUnit` 只有 `pkt_in` ⇒ 用 `PktLeafUnit` 或新增测试夹具；磁盘配置不写测试对端类型避免 Step 0.3 预扫描拒绝）；示例配置 `configs/tlm_unit_packet_shell.json` 就地删 `outputs`（不换叶）后，读该配置的用例仍绿：`test/test_tlm_unit_json_assembly.cc:895`（装配+类型）、`:963`（Packet 往返，需 `:883-892` `make_external_request` 补 `pkt->cmd`）、M4-AC3（`:1743` 起，`:1769-1774` 手造请求补 `req->cmd`）；另两个 AC-14 候选数用例（`:920`、`:939` 内联 JSON）不回归。
- [ ] **AC-7（V-P5-7 · 零回归 + 约束可机判）**：`[tlm_unit]` 全套 + `[pcie]`/`[cep]`/`[dgpu_soc_timing]`（V16-8 口径）+ `[simmodule]` + `[chstream]`/`[phase6]`（或等价既有直连回归）+ `test_tlm_unit_packet_plane.cc` 全绿；`./build/bin/cpptlm_sim --list-types` 无新增类型（基线在改动前取，生产 `include/`/`src/` 无新增 `registerModule`/`registerObject`/类型名；测试夹具类型不入生产表）；4 冻结头 + `include/abi/cpptlm_emulator.h` `git diff --exit-code` 零 diff；`include/core/tlm_unit_codec.hh` 零 diff（方案 A，helper 全在壳侧）；`configs/**` 仅 `tlm_unit_packet_shell.json` 与新增试点配置两处变更。
- [ ] **AC-8（V-P5-8 · 契约与文档同步）**：delta 落 `openspec/changes/cpptlm-tlm-unit-p5-leaf-shell-pilot/specs/tlm-unit-assembly-surface/spec.md` 的 `## ADDED Requirements`（requirement 固定名 `tlm-unit-leaf-shell`：外部仅 Packet / payload 映射表 / `L := len`（`1≤L≤8`、试点 `size == len`）/ `Packet::cmd` 白名单与还原 / `type_id` 只查注册不辨布局 / Bundle 不越壳两落点与角色无关解析 / fail-loud 契约）；`openspec validate cpptlm-tlm-unit-p5-leaf-shell-pilot --strict` 通过；**`ADR-X.22` SU**（TlmUnit exposed 收窄为「仅 `TlmUnitPacketPort*`（含未引用声明）+ 两落点」；`size == len` 试点口径；`type_id` 只查注册不辨布局）；`include/core/AGENTS.md` 壳能力边界（「Cache 族 · 单入向 · 单出口」非通用壳）；`docs/architecture/19-...` 头 `关联 change`/状态行 + `docs/architecture/README.md` 状态行；doc15 §7 P5 措辞 / doc16 §5 D6 指针已随设计落盘（commit `10f83fb3`，验收时核对在位，不改正文）。
