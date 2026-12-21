# design — cpptlm-tlm-unit-consistency（hardening C3）

> **来源**：`.rddf/improvements/cpptlm-tlm-unit-consistency.md`（母提案 `.rddf/improvements/cpptlm-tlm-unit-hardening.md` I5~I7；D1~D8 已由 user 2026-12-21 按推荐裁决）· 拆分规格 `.rddf/roadmap/tlm-unit-hardening-change-split.md`。
> **契约真源**：`docs/architecture/20-tlm-unit-design-container-infrastructure.md` §4（事务运行时/身份码元/错误 fail-loud）· `docs/adr/ADR-X.25-tlm-unit-general-infrastructure.md` D25-3。

## 1. 目标与范围

- **I5**：`TlmUnit::beginSelfTxn` 先校验 `type_id` 容量（>255 fail-loud）与 payload 类型已注册，再 `allocate_handle` ⇒ 失败零副作用（不推进 `next_issued`、不写账本/本地表）；`beginLocalTxn` 抛错时 `try/catch` 回滚 `tracker.remove(handle)`。参考模块/测试改用 main 前非 inline 静态 registrar 取得的 id；未注册 `type_id` 负例落 `test/isolated/tlm_unit_payload_type_probe.cc`（进程级注册表未填满），主二进制测 `type_id > 255`。
- **I6**：`MemoryUnit` 入口 `PacketReleaseGuard` 接管请求包；显式校验 `cmd ∈ {CMD_READ, CMD_WRITE}` 与 `len ∈ [1,8]`，非法即抛 `TlmUnitBoundaryError`；`pending_` 到期响应先摘除再 `send`（`send` 抛错不留已释放指针 ⇒ reset 不 double-free）。
- **I7**：「单 outstanding 违例」文案在 `include/core/tlm_unit_codec.hh` 单源（`single_outstanding_message(bool request_channel)` 按 REQ/RSP 参数化，文本逐字不变）；`ShellOutstanding::begin` / `begin_response` 与壳 `tick()` 预检共用。

Out of Scope 见 proposal.md（不重做 C1/C2；不改端口 `send` 去重；不改冻结面 4 头/23 ABI/`TxnBlock` 8 字段/codec 身份语义；不新增生产注册类型 `--list-types` 65；不处理 C4）。

## 2. 设计决策（落地口径）

| 项 | 落地口径 |
|---|---|
| I5 校验顺序 | ① `tlm_unit::validate_type_id(type_id, unitName())`（对 `uint16_t` 入参，先于 `static_cast<uint8_t>`）→ ② 构造 `TxnBlock` 并设 `block.type_id = static_cast<uint8_t>(type_id)`，调 `tlm_unit::require_registered_payload_type(block, unitName())`（先于 `allocate_handle`）→ ③ `tracker.allocate_handle()` → ④ 填 `parent=0/sibling_index=0/sibling_total=1/completion=NONE/len/flags=0` → ⑤ `validate_block` → ⑥ `tracker.upsert(block)` → ⑦ `try { beginLocalTxn(...) } catch (...) { tracker.remove(block.handle); throw; }` |
| I5 失败副作用 | ①/② 失败时未调用 `allocate_handle` ⇒ `next_issued()` 不变、账本/本地表零变化；⑦ 失败时只回滚该 handle 的账本条目（`next_issued()` 由 `allocate_handle` 推进属分配语义，不要求回退），既有本地条目不受影响 |
| I5 注册 id | 测试/参考模块用匿名命名空间**非 inline** 静态 registrar 在 main 前注册（`register_type` 同名幂等）并取 `.id`；⛔ 不用 `inline const`（可推迟初始化 ⇒ A-7 填满 256 后惰性注册必抛）；⛔ 不硬编码 1/7。替换点：`test/test_tlm_unit_json_assembly.cc`（2099/2636-2637/2801-2802）· `test/test_tlm_unit_typical_modules.cc`（486-487）· `test/test_tlm_unit_packet_plane.cc`（848；C1 新增调用点一并替换为文件内既有 `g_m5_payload_type.id`）· `examples/tlm_unit_modules/tlm_unit_typical_modules.hh`（SpontaneousCounterUnit / WriteThenReadUnit）· `docs/guide/TLM_UNIT_DEVELOPER_GUIDE.md` §3.2 示例 |
| I5 isolated probe | 扩展 `test/isolated/tlm_unit_payload_type_probe.cc`：注册表仅含少量类型 ⇒ 取未注册 id 调 `beginSelfTxn` ⇒ 断言抛 `payload_type` 且 `next_issued()`/`ledger_size()`/`localTxnCount()` 零变化（主二进制因 A-7 填满不可判） |
| I6 MemoryUnit | `while (in_->hasRequest())` 内 `tlm_unit::PacketReleaseGuard req_guard(req)`；先校验 `cmd`（`CMD_READ`/`CMD_WRITE` 之外抛 `TlmUnitBoundaryError(unitName(), "...")`）与 `block.len == 0 || block.len > 8`（抛 `TlmUnitBoundaryError`）；`len` 直接用 `block.len`（不再静默截断）；`make_response_packet` 后 `release` 语义由 guard 在作用域结束释放 `req`（send/入队成功后 `req` 不再被使用） |
| I6 pending_ | 到期循环改为：`Packet* rsp = it->rsp; it = pending_.erase(it); if (rsp) in_->send(rsp);`（先摘后发）；`do_reset` 释放剩余 `pending_` 时不再有已释放指针 |
| I7 文案单源 | `namespace tlm_unit { inline std::string single_outstanding_message(bool request_channel); }` 放在 `tlm_unit_codec.hh`（`ShellOutstanding` 之前）；REQ 文本 `单 outstanding 违例：同一配对通道（REQ）上多笔在途（ADR-X.18 D5）`、RSP 文本同构；`ShellOutstanding::begin` 传 `true`、`begin_response` 传 `false`；`src/core/tlm_unit_packet_shell.cc` 预检传 `tlm_unit::single_outstanding_message(true)` |
| 契约/文档同步 | delta `openspec/changes/cpptlm-tlm-unit-consistency/specs/tlm-unit-kernel/spec.md` ADDED `tlm-unit-consistency`（CONSISTENCY-01/02/03）；guide §3.2 示例 + 静态 registrar 片段 |

## 3. 接口与实现细节

### 3.1 `TlmUnit::beginSelfTxn`（`include/core/tlm_unit.hh`）

```cpp
    uint64_t beginSelfTxn(uint16_t type_id, uint16_t len, SimplePort* reply_route = nullptr,
                          uint64_t completion_ctx = 0) {
        // ① 容量校验（先于 static_cast<uint8_t>）
        tlm_unit::validate_type_id(type_id, unitName());
        tlm_unit::TxnBlock block{};
        block.type_id = static_cast<uint8_t>(type_id);
        // ② 注册校验先于 allocate_handle（失败不消耗 handle / 不推进水位 / 不污染账本）
        tlm_unit::require_registered_payload_type(block, unitName());

        auto& tracker = TransactionTracker::instance();
        block.handle = tracker.allocate_handle();
        block.parent = 0;
        block.sibling_index = 0;
        block.sibling_total = 1;
        block.completion = static_cast<uint8_t>(tlm_unit::Completion::NONE);
        block.len = len;
        block.flags = 0;
        tlm_unit::validate_block(block, unitName());
        tracker.upsert(block);
        try {
            beginLocalTxn(block, CMD_INVALID, reply_route, completion_ctx);
        } catch (...) {
            tracker.remove(block.handle);
            throw;
        }
        return block.handle;
    }
```

### 3.2 静态 registrar（examples / guide / tests）

- `examples/tlm_unit_modules/tlm_unit_typical_modules.hh`：命名空间 `tlm_unit_examples` 内匿名命名空间定义非 inline 静态 registrar（类型名如 `"tlm_unit.typical.payload"`），`SpontaneousCounterUnit`/`WriteThenReadUnit` 调 `beginSelfTxn(g_typical_modules_payload_type.id, ...)`；header 增 include `core/payload_type_registry.hh` 与 `core/tlm_unit_packet_guard.hh`。
- `docs/guide/TLM_UNIT_DEVELOPER_GUIDE.md` §3.2：给出匿名命名空间非 inline 静态 registrar 片段，`beginSelfTxn` 示例改用 `g_my_payload_type.id`（替换硬编码 `/*type_id=*/1`），并说明类型须 main 前注册。
- 测试：`test/test_tlm_unit_json_assembly.cc` 新增 `JsonAssemblyPayloadTypeRegistrar`（`"tlm_unit.json_assembly.payload"`）替换 4 处硬编码；`test/test_tlm_unit_typical_modules.cc` 新增 `TypicalModulesTestPayloadTypeRegistrar` 替换 486-487；`test/test_tlm_unit_packet_plane.cc:848` 改用文件内已存在的 `g_m5_payload_type.id`；新增 `test/test_tlm_unit_consistency.cc`（自带 registrar，标签 `[tlm_unit][consistency][x25-consistency]`）。

### 3.3 `MemoryUnit`（`examples/tlm_unit_modules/tlm_unit_typical_modules.hh`）

- `tick()` 请求处理：`PacketReleaseGuard req_guard(req)` 后校验 `req->cmd`（仅 `CMD_READ`/`CMD_WRITE`，否则抛 `TlmUnitBoundaryError(unitName(), "MemoryUnit 不支持的命令: cmd=" + ...)`）与 `block.len == 0 || block.len > 8`（抛 `TlmUnitBoundaryError(unitName(), "MemoryUnit 非法 len（须 1..8）: " + std::to_string(block.len))`）；`len = block.len`。校验失败不写 `mem_`、不创建响应、guard 释放 `req` ⇒ 池回基线。
- 到期响应：`Packet* rsp = it->rsp; it = pending_.erase(it); if (rsp) in_->send(rsp);`。

### 3.4 单 outstanding 文案（`include/core/tlm_unit_codec.hh` / `src/core/tlm_unit_packet_shell.cc`）

```cpp
/// 单 outstanding 违例文案（单源；按配对通道参数化，文本与既有逐字一致）
inline std::string single_outstanding_message(bool request_channel) {
    return request_channel
        ? "单 outstanding 违例：同一配对通道（REQ）上多笔在途（ADR-X.18 D5）"
        : "单 outstanding 违例：同一配对通道（RSP）上多笔在途（ADR-X.18 D5）";
}
```

- `ShellOutstanding::begin` / `begin_response` 改抛 `single_outstanding_message(true/false)`；`src/core/tlm_unit_packet_shell.cc` 单在途预检改抛 `tlm_unit::single_outstanding_message(true)`；文本逐字不变。

### 3.5 新单测 `test/test_tlm_unit_consistency.cc`

- I5：`type_id` 256/300 fail-loud + `next_issued()/ledger_size()/localTxnCount()` 零变化；合法注册 id 成功落账本/本地表（`completion_ctx` 保真）+ `completeRootTxn` 回基线；`set_next_handle_for_testing(next_issued())` + 预置同 handle 本地 active 条目 ⇒ `beginSelfTxn` 抛 `TlmUnitBoundaryError` 后 `tracker.contains(predicted)==false` 且既有本地条目仍在。
- I6：`MemoryUnit` 对 `CMD_INVALID` / `len==0` / `len>8` 各抛 `TlmUnitBoundaryError` 且 `PacketPool::current_usage()` 回基线；`set_response_delay(1)` 下 `tick` 到期 `send` 未绑定抛错后池回基线、`reset` 不 double-free（`REQUIRE_NOTHROW` + 池计数不变）。
- I7：`single_outstanding_message(true/false)` 返回原文；`ShellOutstanding::begin`/`begin_response` 二次调用异常消息含对应常量文本。
- isolated probe 扩展：未注册 `type_id` 调 `beginSelfTxn` 抛含 `payload_type` 且 `next_issued()/ledger_size()/localTxnCount()` 零变化。

### 3.6 不变量

- 不改 `TxnBlock` 8 字段布局；`tlm_unit_codec.hh` 仅新增文案 helper + 替换两处 throw 文案（身份字段/语义不变）。
- 冻结面 4 头零 diff；`--list-types` 65；不新增生产注册类型。
