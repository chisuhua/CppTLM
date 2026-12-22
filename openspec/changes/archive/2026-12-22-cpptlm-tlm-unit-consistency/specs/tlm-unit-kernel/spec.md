## ADDED Requirements

### Requirement: tlm-unit-consistency

`TlmUnit::beginSelfTxn` SHALL 先校验 `type_id` 容量（>255 fail-loud）与 payload 类型已注册，再分配 handle；失败 SHALL 零副作用（不推进 `next_issued`、不写账本/本地表），`beginLocalTxn` 抛错 SHALL 回滚账本。`MemoryUnit` SHALL 对非法 `cmd` 与 `len` fail-loud、异常安全释包、`pending_` 先摘后发。单 outstanding 违例文案 SHALL 在 `tlm_unit_codec.hh` 单源定义（REQ/RSP 原文本不变）。

#### Scenario: CONSISTENCY-01 —— beginSelfTxn 校验顺序、零副作用与账本回滚（I5）

- **WHEN** 以未注册 `type_id`（独立进程探针）或 `type_id > 255`（主二进制）调用 `beginSelfTxn`；或以合法已注册 `type_id` 调用且 `beginLocalTxn` 因同 handle 冲突抛错；或运行参考模块/测试的 `beginSelfTxn` 路径
- **THEN** 未注册 `type_id` SHALL 在 `allocate_handle` 之前 fail-loud（消息含 `payload_type`），`next_issued()`、`ledger_size()` 与本地表条目数 SHALL 保持不变；`type_id > 255` SHALL fail-loud（消息含 `type_id > 255`）且同样零副作用；`beginLocalTxn` 抛错时 SHALL `tracker.remove(handle)` 回滚账本条目且不误删既有本地条目；参考模块与测试 SHALL 用 main 前非 inline 静态 registrar 取得的 id（⛔ 不得硬编码 1/7），同进程先 `[registry]` 后 `[x25-typical]` 与 `--order rand` 抽查 SHALL 通过

#### Scenario: CONSISTENCY-02 —— MemoryUnit fail-loud、异常安全与 pending_ 先摘后发（I6）

- **WHEN** `MemoryUnit` 收到 `cmd == CMD_INVALID`、`TxnBlock.len == 0` 或 `len > 8` 的请求；或延迟响应到期时 `in_->send(rsp)` 抛错后执行 `reset`
- **THEN** 非法 `cmd`/`len` SHALL 抛 `TlmUnitBoundaryError` 且入口 `PacketReleaseGuard` 接管请求包使 `PacketPool::current_usage()` 回基线；延迟响应 SHALL 先从 `pending_` 摘除再 `send` ⇒ `send` 抛错后 `pending_` 不保留已释放指针，`reset` 不 double-free 且池计数保持基线

#### Scenario: CONSISTENCY-03 —— 单 outstanding 文案单源（I7）

- **WHEN** `ShellOutstanding::begin` / `begin_response` 触发单 outstanding 违例，或壳 `tick()` 的单在途预检触发，或调用 `single_outstanding_message(true/false)`
- **THEN** REQ/RSP 文案 SHALL 由 `tlm_unit_codec.hh` 的 `single_outstanding_message` 单源产生且与既有文本逐字一致（`单 outstanding 违例：同一配对通道（REQ/RSP）上多笔在途（ADR-X.18 D5）`）；壳预检 SHALL 共用该单源；既有 A-30 / P5 AC-5 判据 SHALL 保持通过
