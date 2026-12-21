## MODIFIED Requirements

### Requirement: tlm-unit-leaf-shell

`TlmUnitPacketShell` SHALL 作为 **「Cache 族 · 单入向 · 单出口」** 生产壳承载单入单出 ChStream 叶子（试点 = `CacheTLM`）经外部 Packet 平面的业务往返；外部端口 SHALL 仅为 Packet 平面（`req_in` / `rsp_out`），壳内 ChStream Bundle 端口 SHALL NOT 经宿主 `TlmUnit` 的 `outputs`/`inputs` 暴露到壳外。payload 业务字段映射、有效长度与命令白名单、响应还原、错误优先级、Bundle 不越壳两落点守卫、单在途与试点配置 SHALL 满足下述 scenarios 的约束。

#### Scenario: LEAF-SHELL-01 —— 真实 CacheTLM 业务往返与逐字段映射保真

- **WHEN** 真实 `CacheTLM` 经生产 `TlmUnitPacketShell` 装配，驱动多地址写入不同非零值、交叉读回、未写地址读 0，并分别以 `CMD_WRITE` / `CMD_READ` 请求（含 `L=8` 与 `L=4`）
- **THEN** 响应业务数据 SHALL 与写入值一致、未写地址 SHALL 读 0；响应 `rsp->cmd` SHALL 等于原请求 `cmd` 且 `get_response_status() == TLM_OK_RESPONSE`；响应 `payload->get_data_length() == L`，`L=4` 时请求 `data` 高 4 字节为零填、响应只写低 4 字节（小端序）；响应 `TxnBlock` 8 字段 SHALL 逐等且 `type_id` / `len` 不丢
- **AND** 业务映射 SHALL 以 `Packet` payload 为来源：请求 `address` ← `payload->get_address()`、`is_write` ← `Packet::cmd`（唯一读写来源，⛔ 不读 `payload->cmd`）、`size` ← `TxnBlock.len`（试点口径 `size == len`）、`data` ← payload 前 `L` 字节小端序（`L<8` 高字节零填）；响应 `data` 低 `L` 字节写回 payload（先 `set_data_length(L)`）、`error_code == 0` → `TLM_OK_RESPONSE` / `≠0` → `TLM_GENERIC_ERROR_RESPONSE`；`TxnBlock` 8 字段经既有 `encode_shell_request` / `complete_from_leaf` / `from_block` 保真。有效长度 SHALL 为 `L := TxnBlock.len`（`get_data_length()` 仅容量；默认 `PacketPool::acquire()` ≥256B 不得当业务长度）；试点宽度 SHALL 为 `1 ≤ L ≤ 8`；`Packet::cmd` SHALL 属 `{CMD_READ, CMD_WRITE}` 白名单（`CMD_INVALID` 与非枚举值拒绝）；校验顺序 SHALL 为 `cmd → 1≤L≤8 → L≤capacity` 且在 `decode_external_request` 之前执行（拒绝不 `upsert`、不推进水位、不 arm REQ 槽）
- **AND** `Packet::cmd` 还原 SHALL 用 3 参 `outstanding_.begin(block, cmd, unitName())` + `complete_from_leaf` 后立即取 `outstanding_.last_completed_cmd()` 传 3 参 `encode_external_response(pkt, block, cmd)`（⛔ 2 参形式丢 `cmd`）
- **AND** spy 叶夹具（同为生产壳 `TlmUnitPacketShell` 内）SHALL 观测到请求 Bundle 的 `address` / `size` / `is_write` / `data` 精确值与 `payload_len == len`、`size == len`；**逐字段变异表**（删 address / 删 size / `is_write` 恒 true / 删 data）SHALL 各自独立判红；默认 256B 容量正控（`PacketPool::acquire()` 不 `set_data_length`）下 `L=8` 与 `L=4` SHALL 通过

#### Scenario: LEAF-SHELL-02 —— payload 边界 fail-loud、既有错误优先级与账本零残留

- **WHEN** 外部请求分别携带：`Packet::cmd == CMD_INVALID`、非枚举值（如 `static_cast<CmdType>(99)`）、`L == 0`、`L > 8`、`L > capacity`（`acquire()` 后 `payload->set_data_length(4)` 且 `block.len = 6`）、以及合法业务字段但触发既有结构错误（空包、`PKT_CREDIT_RETURN`、方向违例、strict 缺 `TxnBlock`、未注册 `payload_type`、`validate_block` 违例）
- **THEN** 壳侧业务校验失败 SHALL 抛 `TlmUnitBoundaryError`，消息 SHALL 含对应固定字段名（`cmd` / `len` / `capacity` 之一）与 `unitName()`；校验顺序 SHALL 为 `cmd → 1≤L≤8 → L≤capacity`；拒绝发生在 `decode_external_request` 之前 ⇒ `TransactionTracker` 无幽灵项、`next_issued()` 不推进、REQ 槽不残留（后续合法请求可通）、`PacketPool::current_usage()` 回基线且无泄漏/双释放
- **AND** 既有结构错误 SHALL 保留既有专属消息（不含 `cmd`/`len`/`capacity` 抢报文案）；未注册 `payload_type` 负例 SHALL 在隔离进程执行（避开进程级注册表被填满的顺序依赖）；正常/报错叶响应 SHALL 分别断言 `TLM_OK_RESPONSE` / `TLM_GENERIC_ERROR_RESPONSE`

#### Scenario: LEAF-SHELL-03 —— 响应包 RAII 与 `cmd` 还原

- **WHEN** 响应经 `CacheRespBundle` → 响应 `Packet` → `TlmUnitPacketPortInitiator::send` 发出（含正常路径与映射/编码异常路径）
- **THEN** 响应包 `acquire()` 后由壳内局部 RAII 托管，发送前置空守卫指针后调用 `send`（`send` 恒消费原包），SHALL NOT 出现泄漏或双释放，排空后 `PacketPool::current_usage()` 回基线；响应 `Packet::cmd` SHALL 为入向请求的 `cmd`（`encode_external_response` 3 参调用，2 参形式会判红）；`include/core/tlm_unit_packet_guard.hh` 公共 API SHALL 零改动

#### Scenario: LEAF-SHELL-04 —— Bundle 不越壳：声明期（含未引用 / nullptr / 角色无关）

- **WHEN** 本层 `TlmUnit` 条目的 `outputs` 或 `inputs` 声明解析为 ChStream 端口（如 `mem.req_out`）或无法解析（`nullptr`），且 `connections` 为空或非空；或 `outputs` 指向子 `TlmUnit` 的 Packet 端口（Target，如 `leaf2.pkt_in`）
- **THEN** 解析为 ChStream 端口或 `nullptr` SHALL 使装配硬错误（即使 `connections` 为空），错误消息 SHALL 含 `TlmUnit`、`ChStream`、内部路径与单元名；检查 SHALL 覆盖**声明期**（本层 Step 4.5 后、Step 5/6 前）且按**角色无关**解析（`outputs` 与 `inputs` 均同时尝试 `getInternalOutputPort` / `getInternalInputPort`）
- **AND** `TlmUnit` 暴露子 `TlmUnit` 的 Packet 端口（含 `ExposeShellUnit` 的 `outputs`→`leaf2.pkt_in` Target 形态、`PktShellUnit` / `v22_14`）SHALL 仍装配成功（零误伤）；非 `TlmUnit` 容器上的非法 exposed 旧错误文案 SHALL 保持不变

#### Scenario: LEAF-SHELL-05 —— Bundle 不越壳：连接期 Step 7c 兜底独立变异

- **WHEN** 非 `TlmUnit` 外层容器的 `outputs` 暴露其子 `TlmUnit` 自身 `PortManager` 上 mirror 的 ChStream 端口，并通过 `connections[]` 引用该 exposed 标签（对端为顶层 ChStream 模块 + 数字索引）；或 TlmUnit 暴露子 TlmUnit 的合法 Packet 端口；或非 TlmUnit 容器（如 `CepMeshInterconnect`）的 exposed ChStream 既有用例
- **THEN** 连接期 Step 7c 按 `exposed_owner_is_tlm` 发现 owner 为 `TlmUnit` 且解析端口非 `TlmUnitPacketPort*` SHALL 硬错误，消息 SHALL 含 exposed label 与内部路径且 SHALL NOT 为 `端口已被绑定` / `isBound` 文案（独立于声明期短路，证明兜底承重）
- **AND** 非 `TlmUnit` 容器 exposed ChStream SHALL 仍成功（零误伤）；实现 SHALL NOT 为测试新增生产钩子 / `CPPTLM_TESTING` 分支 / Step 7c 内部谓词导出

#### Scenario: LEAF-SHELL-06 —— 单在途边界与同拍往返

- **WHEN** 真实 `CacheTLM` 经壳完成同拍往返；以及延迟响应测试叶在 REQ awaiting 期间收到第二笔外部请求
- **THEN** 同拍场景 SHALL 显式断言 `ticks == 1`（一次 `shell.tick()` 后 `peer_rsp_in.hasResponse()` 为 true）；第二笔在途请求 SHALL 抛 `TlmUnitBoundaryError` 且消息含「单 outstanding」，第一笔响应仍可收到、第二笔包已释放（池基线回归）、`TransactionTracker::next_issued()` 不变（预检在 `decode_external_request` 前、不静默丢 / 不泄漏）
- **AND** 延迟响应叶 SHALL 驱动跨拍在途（`CacheTLM` 同拍无法触发），测试 SHALL NOT 按 `hit_latency` / `miss_latency` 配置写死循环上界

#### Scenario: LEAF-SHELL-07 —— 试点配置与示例配置装配形态

- **WHEN** 以 `configs/tlm_unit_leaf_shell_pilot.json` 生产加载装配；以及测试读取该配置后在内存中追加已注册 `TlmUnit` 对端并加入 `connections[]`（`peer.pkt_out → shell.req_in`、`shell.rsp_out → peer.pkt_in`）执行 E2E；并以修改后的 `configs/tlm_unit_packet_shell.json` 运行既有 AC-14 / M4-AC3 用例
- **THEN** 试点配置 SHALL 可被 `cpptlm_sim` 生产加载（壳 + 单 `CacheTLM`、无 `outputs`、`connections: []`、无 `params`）；E2E SHALL 经 JSON `connections[]` 完成 Packet 接线；磁盘配置 SHALL NOT 写入测试夹具类型名
- **AND** 示例配置删 `outputs`（不换叶）后读该配置的 2 个 AC-14 用例与 M4-AC3 SHALL 仍绿（既有夹具补 `Packet::cmd` 属契约收紧，非回归）；另两个内联候选数 AC-14 用例 SHALL 不回归

#### Scenario: LEAF-SHELL-08 —— 零回归、冻结面与契约文档同步

- **WHEN** 实施后运行 `[tlm_unit]` 全套与 `[pcie]`/`[cep]`/`[dgpu_soc_timing]`/`[simmodule]`/`[chstream]`/`[phase6]`（或等价既有直连回归）及 `test_tlm_unit_packet_plane.cc`，并检查 `cpptlm_sim --list-types` 与冻结面 diff
- **THEN** 回归集 SHALL 全绿；`cpptlm_sim --list-types` SHALL 无新增类型（基线改动前取；测试夹具不入生产表）；4 冻结头 + `include/abi/cpptlm_emulator.h` SHALL `git diff --exit-code` 零 diff；`include/core/tlm_unit_codec.hh` 身份字段/语义 SHALL 不变（本 change 允许 `ShellOutstanding::reset()` 清理 `last_completed_cmd_`）；`configs/**` SHALL 仅 `tlm_unit_packet_shell.json` 与新增试点配置两处变更
- **AND** change spec delta SHALL 通过 `openspec validate cpptlm-tlm-unit-p5-leaf-shell-pilot --strict`；`include/core/AGENTS.md` 壳能力边界、`ADR-X.22` 追加 `## Status Update`（exposed 收窄为仅 `TlmUnitPacketPort*` 含未引用声明 + 两落点；`size == len` 试点口径；`type_id` 仅查注册不辨布局）、`docs/architecture/19-...` 头 `关联 change`/状态行与 `docs/architecture/README.md` 状态行 SHALL 同步在位
- **AND** 本壳能力 SHALL 限定为 Cache 族 · 单入向 · 单出口生产壳（⛔ 非通用壳；不模板化 / 不新增壳类型或基类 / 不加 `params` / 不改 `payload_type_id()`）；`is_hit` / `first` / `last` SHALL NOT 映射（不建 extension），`ErrorContextExt` 不在试点，`type_id` SHALL 仅查已注册不校验载荷布局；`cache` / `MemoryTLM` / `ChStreamModuleBase` 业务行为 SHALL 零改动；`ShellOutstanding` 状态机 SHALL 保持既有单在途/回声驱动语义（本 change 允许其 `reset()` 清理 `last_completed_cmd_`）；`include/core/tlm_unit_packet_guard.hh` 公共 API SHALL 零改动

#### Scenario: LEAF-SHELL-09 —— do_reset 按角色收口账本与迟到响应丢弃

- **WHEN** 壳在 REQ 在途时被 `reset`（`hier=true` 或 `hier=false`），或复位后叶补发旧响应（含新请求在途），或输入模式为 `ingress`（`handle==0` 壳自建 handle）或 `strict`（上游持 handle）
- **THEN** `do_reset` SHALL 清 `outstanding_`（含 `last_completed_cmd_`）、清 `req_out_ad_`/`resp_in_ad_`、无条件排空 `req_in_`/`rsp_out_` 入向队列并调 `TlmUnit::do_reset`；仅 `inboundMode()==ingress && raw.handle==0` 的壳自建 handle（角色 1）由壳执行 `cleanupRootSubtree(handle)`，`strict`/上游非零 handle（角色 4）只清本地槽、不 remove/cleanup 全局账本、不调 `complete_transaction`/不建墓碑、不重置全局水位
- **AND** 复位后 `tick()` ③ 在调 `complete_from_leaf` 之前，对 `got.handle != 0 && (got.handle == aborted_handle_ || classify_handle(tracker, got.handle)==Late)` 的迟到 leaf 响应 SHALL consume 丢弃且不触碰 `ShellOutstanding`（含 role 4 × `hier=false` × 上游仍持旧 handle 在账本（`InLedger`）象限，及新请求在途情形），不得抛「无在途请求」或「回声不匹配」
