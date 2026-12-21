# design — cpptlm-tlm-unit-reset（hardening C1）

> **来源**：`.rddf/improvements/cpptlm-tlm-unit-reset.md`（母提案 `.rddf/improvements/cpptlm-tlm-unit-hardening.md` I1~I3；D1~D8 已由 user 2026-12-21 按推荐裁决）· 拆分规格 `.rddf/roadmap/tlm-unit-hardening-change-split.md`。
> **契约真源**：`docs/architecture/20-tlm-unit-design-container-infrastructure.md` §4.2/§4.4/§3 · `docs/adr/ADR-X.25-tlm-unit-general-infrastructure.md`（D25-3 / F-10）。

## 1. 目标与范围

实现 TlmUnit reset 契约完整性：

- **I2**：端口 `clearPending()` + 析构排空；`PortManager::forEachMirroredPort` 只读 visitor；`TlmUnit::do_reset` 遍历镜像的 TlmUnit Packet 端口统一 `clearPending()` 后再 `clearLocalTxns()`；`cleanupRootSubtree` 递归化（深度上限）；新增 `cleanupRootLocalTxns()`。
- **I1**：`TlmUnitPacketShell::do_reset`（按角色收口账本 + 清适配器/队列/`outstanding_`）；`tick()` ③ 复位后迟到 leaf 响应丢弃；`hasOutstandingRequest()` 观测 API；`ShellOutstanding::reset()` 清 `last_completed_cmd_`。
- **I3**：参考模块 `do_reset`（reset=初始态；`hier=false` 抛 `TlmUnitBoundaryError`；`WriteThenReadUnit` 阶段守卫；`MemoryUnit` 释放 `pending_`）；在途 handle 经 `cleanupRootLocalTxns()` 清理。
- **契约/文档同步（D7/D8）**：C1 delta（`tlm-unit-assembly-surface` LEAF-SHELL-08 修订/新增 LEAF-SHELL-09；`tlm-unit-packet-plane` 新增 `tlm-unit-packet-reset`）；`include/core/AGENTS.md` 与 `docs/architecture/19-…:158` 同步。

Out of Scope 见 proposal.md（不触 C2/C3/C4 项，不改冻结面/23 ABI/`TxnBlock` 8 字段/`--list-types` 65）。

## 2. 设计决策（D1~D8 已裁决，落地口径）

| # | 决策 | 落地 |
|---|---|---|
| D1 | 端口排空 = `PortManager` 只读 visitor | `port_manager.hh` 新增 `template<class Fn> void forEachMirroredPort(Fn&& fn) const`，遍历 `upstream_map`/`downstream_map` 回调 `SimplePort*`（非拥有/非释放清单；补充不变量 #6 注释）。`TlmUnit::do_reset` 在 `hasPortManager()` 时遍历，`dynamic_cast` 到 `TlmUnitPacketPortInitiator`/`Target` 后调用 `clearPending()`，再 `clearLocalTxns()`。覆盖所有经 `mirrorExisting*Port` 注册的端口（既有/未来子类、`poc::`、未用 helper 的夹具，零迁移）。 |
| D2 | `ADR-X.25` 转 Accepted | 属 architect/C4（I9）落点；本 change 不改 ADR。 |
| D3 | `MemoryUnit` fail-loud | 属 C3（I6）；本 change 只做 `do_reset` 释放 `pending_` + 清 `mem_`。 |
| D4 | 壳 reset 账本按角色收口 | 壳私有成员 `bool self_allocated_ = false;`：`tick()` 在结构守卫通过后判 `(inboundMode()==InboundMode::ingress && raw.handle == kInvalidHandle)`，在发送成功后置位；`do_reset` 中仅 `self_allocated_ == true` 才调 `cleanupRootSubtree(peek()->handle)`；`self_allocated_ == false`（role 4，上游持 handle）不得 `remove`/`cleanupRootSubtree`。reset 是中止：不调 `complete_transaction`、不建墓碑。**不改 `ShellOutstanding` 槽结构/不改 codec 结构**。 |
| D5 | 壳 `hier=false` 迟到 leaf 响应丢弃 | 壳私有成员 `uint64_t aborted_handle_ = 0;`：`do_reset` 在 `outstanding_.reset()` 前取 `outstanding_.peek()->handle`（若存在）写入。`tick()` ③ 在调 `complete_from_leaf` 前：若 `got.handle != kInvalidHandle && (got.handle == aborted_handle_ || classify_handle(tracker, got.handle) == HandleState::Late)` ⇒ `resp_in_ad_.consume()` 丢弃、不触碰 `ShellOutstanding`（含 role 4 × `hier=false` 上游仍持 `H_old` 在账本 `InLedger` 与「新请求在途」象限）。`got.handle == 0` 仍走 `complete_from_leaf` 既有「回声为 0 ⇒ 单在途按 I3 覆写、双在途抛歧义」语义。 |
| D6 | 参考模块 reset = 初始态 / 仅支持整树复位 | 各参考模块 `do_reset`：`!config.hierarchical` ⇒ 抛 `TlmUnitBoundaryError(unitName(), "参考模块仅支持整树复位（hierarchical=true）")`；清本地状态（见 §3）；根所有者（`SpontaneousCounterUnit`/`WriteThenReadUnit`）调 `cleanupRootLocalTxns()` 清在途 handle；不补 `guardIncomingRequest`（raw-packet 夹具 handle 不在账本）。`WriteThenReadUnit` 阶段守卫用 `completion_ctx` token（`kWrCtxWrite=1` / `kWrCtxRead=2`）匹配 `findLocalTxn(h)`（`saved_cmd` 默认 `CMD_INVALID`，不用于区分阶段）。 |
| D7 | `type_id > 255` fail-loud | 属 C3（I5）。 |
| D8 | 覆写 shell `do_reset` 并同步三处文档/spec | `openspec/changes/cpptlm-tlm-unit-reset/specs/tlm-unit-assembly-surface/spec.md`（MODIFIED `tlm-unit-leaf-shell`：LEAF-SHELL-08 修订 + 新增 LEAF-SHELL-09）、`specs/tlm-unit-packet-plane/spec.md`（ADDED `tlm-unit-packet-reset`）、`include/core/AGENTS.md` 壳能力边界行、`docs/architecture/19-…:158` O-7 行。 |

## 3. 接口与实现细节

### 3.1 端口 `clearPending` / 析构（`include/core/tlm_unit_packet_port.hh`）

```cpp
// 两个端口类均新增：
std::size_t clearPending() {
    std::size_t n = 0;
    while (!inbound_.empty()) {
        Packet* p = inbound_.front();
        inbound_.pop();
        if (p) { PacketPool::get().release(p); ++n; }
    }
    return n;
}
~TlmUnitPacketPortInitiator() override { clearPending(); }
~TlmUnitPacketPortTarget() override    { clearPending(); }
```

- 空队列返回 0；重复调用幂等；析构排空覆盖 doc20 §4.4「及各端口析构」与 ADR-X.25 F-10 的 `inbound_` 泄漏面。

### 3.2 `PortManager::forEachMirroredPort`（`include/core/port_manager.hh`）

```cpp
template <class Fn>
void forEachMirroredPort(Fn&& fn) const {
    for (const auto& kv : upstream_map)   if (kv.second) fn(static_cast<SimplePort*>(kv.second));
    for (const auto& kv : downstream_map) if (kv.second) fn(static_cast<SimplePort*>(kv.second));
}
```

- 只读、非拥有遍历；不变量 #6 的「不得遍历 map 作为释放清单」只禁 delete/所有权移交，非释放性 `clearPending()` 不违反 —— 在 #6 注释处补充一句澄清。
- `port_manager.hh` 镜像寿命注释澄清：「mirror 端口寿命覆盖 PortManager 使用期；析构不解引用 map 指针，派生成员先于 `SimObject::port_manager` 析构的现有相对次序不变」。

### 3.3 `TlmUnit`（`include/core/tlm_unit.hh`）

- 新增 include `core/tlm_unit_packet_port.hh`（无循环依赖；`port_manager.hh` 已由 `sim_object.hh` 引入，若不可见补 include）。
- `do_reset`：
```cpp
void do_reset(const ResetConfig& config) override {
    (void)config;
    if (hasPortManager()) {
        getPortManager().forEachMirroredPort([this](SimplePort* port) {
            if (!port) return;
            if (auto* ini = dynamic_cast<cpptlm::TlmUnitPacketPortInitiator*>(port)) ini->clearPending();
            else if (auto* tgt = dynamic_cast<cpptlm::TlmUnitPacketPortTarget*>(port)) tgt->clearPending();
        });
    }
    clearLocalTxns();
}
```
- `cleanupRootSubtree` 递归化（深度上限 `kMaxCleanupDepth = 64`）：
```cpp
void cleanupRootSubtree(uint64_t root_handle) {
    auto& tracker = TransactionTracker::instance();
    static constexpr int kMaxCleanupDepth = 64;
    std::function<void(uint64_t, int)> visit = [&](uint64_t h, int depth) {
        if (depth >= kMaxCleanupDepth) { tracker.remove(h); return; }
        const auto kids = tracker.get_children(h);
        for (uint64_t k : kids) visit(k, depth + 1);
        tracker.remove(h);
    };
    visit(root_handle, 0);
}
```
- 新增 `cleanupRootLocalTxns()`：
```cpp
void cleanupRootLocalTxns() {
    std::vector<uint64_t> active;
    active.reserve(local_txns_.size());
    for (const auto& kv : local_txns_) if (kv.second.active) active.push_back(kv.first);
    for (uint64_t h : active) cleanupRootSubtree(h);
    clearLocalTxns();
}
```
- 语义：`TlmUnit::do_reset` 不清理全局账本（角色 3/4 不得 remove）；根所有者（shell role1 / 参考模块 role2）在各自治 `do_reset` 显式收口。

### 3.4 `TlmUnitPacketShell`（`include/core/tlm_unit_packet_shell.hh` / `src/core/tlm_unit_packet_shell.cc`）

- 头文件新增：
  - `void do_reset(const ResetConfig& config) override;`
  - `bool hasOutstandingRequest() const { return !outstanding_.empty(); }`
  - 私有 `bool self_allocated_ = false;` · `uint64_t aborted_handle_ = 0;`
- `ShellOutstanding::reset()`（`tlm_unit_codec.hh`）增 `last_completed_cmd_ = CMD_INVALID;`。
- `do_reset`（顺序）：取 `outstanding_.peek()` handle 写 `aborted_handle_`（若有）；若 `self_allocated_` 则 `cleanupRootSubtree(handle)`；`outstanding_.reset()`；`self_allocated_ = false`；`req_out_ad_.reset(); resp_in_ad_.reset();`；无条件 `req_in_->clearPending(); rsp_out_->clearPending();`；`TlmUnit::do_reset(config)`。
- `tick()`：在 `decode_external_request` 前 `structured` 判定处可得 `raw.handle`；在 `outstanding_.begin` 成功且 `sent==true` 后置 `self_allocated_ = (inboundMode()==ingress && raw.handle==kInvalidHandle)`；发送失败 `abort_request()` 时置 `false`。`tick()` ③ 迟到丢弃（见 D5）在 `complete_from_leaf` 之前；正常完成响应后置 `self_allocated_ = false`。
- `ShellOutstanding::reset()` 也用于清 `last_completed_cmd_`；不改 codec 其余结构/身份语义。

### 3.5 参考模块（`examples/tlm_unit_modules/tlm_unit_typical_modules.hh`）

- 公共 helper（示例命名空间）：
```cpp
inline void require_tree_reset(const ResetConfig& config, const std::string& unit_name) {
    if (!config.hierarchical) {
        throw TlmUnitBoundaryError(unit_name, "参考模块仅支持整树复位（hierarchical=true）");
    }
}
```
- `SinglePortForwardUnit::do_reset`（覆盖 PassThrough/Transform）：`require_tree_reset(...); TlmUnit::do_reset(config);`
- `SplitterUnit::do_reset`：`require_tree_reset(...); TlmUnit::do_reset(config);`
- `MemoryUnit::do_reset`：`require_tree_reset(...)`；逐个 `PacketPool::get().release(p.rsp)` 并清 `pending_`；`mem_.clear()`；`TlmUnit::do_reset(config)`。
- `MergerUnit::do_reset` / `CrossbarUnit::do_reset`：`require_tree_reset(...)`；`route_.clear()`；`TlmUnit::do_reset(config)`。
- `SpontaneousCounterUnit::do_reset`：`require_tree_reset(...)`；`issued_ = 0; completed_ = 0;`；`cleanupRootLocalTxns()`；`TlmUnit::do_reset(config)`。
- `WriteThenReadUnit::do_reset`：`require_tree_reset(...)`；`stage_ = Stage::SendWrite; ok_ = false;`；`cleanupRootLocalTxns()`；`TlmUnit::do_reset(config)`。
- `WriteThenReadUnit` 阶段守卫：`send_req(cmd)` 调 `beginSelfTxn(1, 8, out_.get(), cmd == CMD_WRITE ? 1 : 2)`；响应处理取 `e = findLocalTxn(h)`；仅当 `e != nullptr && e->active && e->completion_ctx == 期望值` 时 `completeRootTxn(h)` 并推进 `stage_`；不匹配（复位后旧响应）消费并丢弃、不推进阶段。

### 3.6 文档/规格同步（同批）

- `include/core/AGENTS.md`（壳能力边界行）：去掉「不单独写 `do_reset`」，改为说明 `do_reset` 覆写排空本地槽/适配器/端口队列 + 按角色收口账本；「`include/core/tlm_unit_codec.hh` 零 diff」行注明允许 `ShellOutstanding::reset()` 清 `last_completed_cmd_`。
- `docs/architecture/19-tlm-unit-leaf-shell-pilot-design.md` O-7 行：标注边界 (a) 已由 `cpptlm-tlm-unit-reset` 修复（壳 `do_reset` 已覆写）。
- `docs/architecture/20-tlm-unit-design-container-infrastructure.md` §4.4：补「壳类被复位中止 handle（`aborted_handle_`）的响应按迟到口径丢弃」措辞对齐（D5 行为）。
- delta：`specs/tlm-unit-assembly-surface/spec.md`（MODIFIED `tlm-unit-leaf-shell`：LEAF-SHELL-08 修订 + 新增 LEAF-SHELL-09）+ `specs/tlm-unit-packet-plane/spec.md`（ADDED `tlm-unit-packet-reset`）。

## 4. 测试计划（对应 AC）

- **AC-1（shell reset 矩阵）**：在 `test/test_tlm_unit_leaf_shell_pilot.cc`（`[tlm_unit][leaf-shell][x25-reset]` 或新段）：
  - 需要测试用「延迟响应叶 / spy 壳」驱动在途请求（沿用既有 `PilotHost`/延迟叶夹具）；
  - 覆盖：`hier=true/false` × 槽空/新请求在途 × ingress 自建 handle（role 1）/ strict 上游持 handle（role 4，handle 由 `decode_external_request` 前手工登记或使用既有 `create` 路径；注意 tracker 账本初始 delta）；断言 `hasOutstandingRequest()==false`、新请求可完成、`PacketPool::current_usage()`/`ledger_size()` 回 delta 基线、上游 handle 在壳 reset 后仍在账本（role 4）、role 1 reset 后账本回基线且 `next_issued()` 不变、`req_out_ad_`/`resp_in_ad_` 清、迟到 leaf 响应丢弃不抛（含 `hier=false` + 新请求在途 + `InLedger`）。
  - 实现 `hasOutstandingRequest()`、`do_reset`、`aborted_handle_`、`self_allocated_`。
- **AC-2（端口排空 + visitor + cleanup helper）**：`test/test_tlm_unit_packet_plane.cc` 或 `test/test_tlm_unit_kernel.cc` 新增：
  - `clearPending()` 空队列 0 / 投递 N 条后返回 N / 重复调用幂等 / `PacketPool` 回基线；端口投递后析构 → `PacketPool` 回基线；
  - `PortManager::forEachMirroredPort` 遍历数量/只读（map 不释放）；`TlmUnit::do_reset` 对镜像 TlmUnit Packet 端口生效（用包装 `TlmUnit` 子类或既有 `ExposeShellUnit`/`PktLeafUnit`）；
  - `cleanupRootSubtree` 4 层链（root→child→grandchild→great-grandchild）全清、无幽灵项；`cleanupRootLocalTxns` 清 active 本地条目、回账本基线。
- **AC-3（参考模块 do_reset）**：`test/test_tlm_unit_typical_modules.cc` 新增用例：
  - `MemoryUnit` 延迟响应在途 reset → `PacketPool` delta 归零、无过期响应、后续新事务可通；
  - `MergerUnit`/`CrossbarUnit` `route_` 清空（after reset 新请求工作正常、旧 route 不残留）；
  - `SpontaneousCounterUnit`/`WriteThenReadUnit` 在途 reset → `ledger_size()` delta 归零；`WriteThenReadUnit` 旧响应不误推阶段；
  - `reset(ResetConfig(/*hier=*/false))` 抛 `TlmUnitBoundaryError`；
  - 二次 reset 幂等；`[x25-typical]` 原 14 用例全绿。
- **AC-4（契约/文档同步）**：delta 校验 `openspec validate cpptlm-tlm-unit-reset --strict`；文档状态/sync 检查；C1 delta 合并后主 spec 无新增 >500 字符 requirement（本 change 的 `tlm-unit-packet-reset` 要求正文 <500 字符）。
- **AC-5（共享门禁）**：见拆分规格 §3；C1 结束时 `[tlm_unit]` 全量（250/2501 基线 + 新增）、`[pcie]`、`[cep]`、`[dgpu_soc_timing]`、`[simmodule,chstream,phase6]`；Debug+ASan `~[vram_ctrl]`；冻结面零 diff；`--list-types` 65。

## 5. 风险 / 回滚

- **风险**：`PortManager::forEachMirroredPort` visitor 在 `TlmUnit::do_reset` 期间 `dynamic_cast`/回调可能触发重入（`clearPending()` 只释放 Packet 不回调 owner，安全）；`self_allocated_`/`aborted_handle_` 私有成员不改 codec 槽结构（符合 AC-9 codec 白名单）；参考模块 `do_reset` `hier=false` 抛错需在测试夹具/用例中不误触（`SimObject::reset(ResetConfig())` 默认 `hierarchical=true`）。
- **回滚**：单 change 可 revert；C1 delta 与主 spec 合并同批；不触冻结面。
