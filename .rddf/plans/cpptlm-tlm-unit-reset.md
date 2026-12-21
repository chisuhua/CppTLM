# cpptlm-tlm-unit-reset Implementation Plan

> **For agentic workers:** Implement this plan task-by-task, following the TDD 5-step structure below. Steps use checkbox (`- [ ]`) syntax for tracking.

**Goal:** 补齐 TlmUnit reset 契约完整性 —— 端口入向队列析构/复位排空（`PortManager` 只读 visitor）、`TlmUnitPacketShell::do_reset`（按角色收口账本 + 迟到 leaf 响应丢弃）、参考模块 `do_reset`（reset=初始态 + `hier=false` fail-loud + `WriteThenReadUnit` 阶段守卫）与 C1 契约/文档同步。

**Architecture:** 基类 `TlmUnit::do_reset` 经 `PortManager::forEachMirroredPort` 只读遍历镜像的 TlmUnit Packet 端口调 `clearPending()`（零所有权迁移，覆盖全部既有/未来子类）；壳用私有成员 `self_allocated_`/`aborted_handle_` 做角色化账本收口与迟到响应丢弃（不改 `ShellOutstanding` 槽结构）；参考模块 `do_reset` 复位到初始态并经 `cleanupRootLocalTxns()` 清在途根 handle。

**Tech Stack:** C++23 · Catch2 v3.7.0 · CMake（`build` 目录）· OpenSpec CLI

---

## File Structure

### Production Code

| File | Responsibility |
|---|---|
| `include/core/tlm_unit_packet_port.hh` | `TlmUnitPacketPortInitiator/Target::clearPending()` + 析构调用 |
| `include/core/port_manager.hh` | `forEachMirroredPort` 只读 visitor + 不变量 #6/寿命注释澄清 |
| `include/core/tlm_unit.hh` | `do_reset` 镜像排空；`cleanupRootSubtree` 递归化（深度上限）；`cleanupRootLocalTxns()` |
| `include/core/tlm_unit_codec.hh` | `ShellOutstanding::reset()` 清 `last_completed_cmd_`（仅此一处） |
| `include/core/tlm_unit_packet_shell.hh` | `do_reset` 声明；`hasOutstandingRequest()`；私有 `self_allocated_` / `aborted_handle_` |
| `src/core/tlm_unit_packet_shell.cc` | `do_reset` 实现；`tick()` 记录 `self_allocated_` + ③ 迟到 leaf 响应丢弃 |
| `examples/tlm_unit_modules/tlm_unit_typical_modules.hh` | 各参考模块 `do_reset` + `require_tree_reset`；`WriteThenReadUnit` 阶段守卫 |
| `include/core/AGENTS.md` | 壳能力边界行（去「不单独写 do_reset」/ codec 注释同步） |
| `docs/architecture/19-tlm-unit-leaf-shell-pilot-design.md` | O-7 行标注边界 (a) 已修复 |

### Spec Delta（change-local）

| File | Responsibility |
|---|---|
| `openspec/changes/cpptlm-tlm-unit-reset/specs/tlm-unit-assembly-surface/spec.md` | MODIFIED `tlm-unit-leaf-shell`（LEAF-SHELL-08 修订 + LEAF-SHELL-09 新增） |
| `openspec/changes/cpptlm-tlm-unit-reset/specs/tlm-unit-packet-plane/spec.md` | ADDED `tlm-unit-packet-reset`（RESET-01/02） |

### Tests

| File | Responsibility |
|---|---|
| `test/test_tlm_unit_packet_plane.cc` | `clearPending` / 析构 / `forEachMirroredPort` / `do_reset` 排空 / `cleanupRootSubtree` 递归 / `cleanupRootLocalTxns` |
| `test/test_tlm_unit_leaf_shell_pilot.cc` | 壳 reset 四象限矩阵 + 迟到 leaf 响应丢弃 + `hasOutstandingRequest` |
| `test/test_tlm_unit_typical_modules.cc` | 参考模块 `do_reset`（在途延迟响应/route_/计数/阶段守卫/`hier=false` 抛错/二次 reset 幂等） |

---

### Task 1: 端口 `clearPending()` + 析构 + `PortManager::forEachMirroredPort`

**Files:**
- Modify: `include/core/tlm_unit_packet_port.hh`
- Modify: `include/core/port_manager.hh`
- Test: `test/test_tlm_unit_packet_plane.cc`

- [ ] **Step 1: Write the failing test**

在 `test/test_tlm_unit_packet_plane.cc` 末尾追加（`using namespace cpptlm` 已在文件内）：

```cpp
TEST_CASE("RESET-01: clearPending 释放入向队列 / 幂等 / 析构兜底",
          "[tlm_unit][packet-plane][x25-reset]") {
    EventQueue eq;
    const std::size_t pool_base = PacketPool::get().current_usage();
    auto* out = new cpptlm::TlmUnitPacketPortInitiator(
        "u.pkt_out", &eq, nullptr, "u", PacketDirection::Request);
    REQUIRE(out->clearPending() == 0);
    for (int i = 0; i < 3; ++i) {
        Packet* p = PacketPool::get().acquire();
        REQUIRE(out->recvResp(p));
    }
    REQUIRE(PacketPool::get().current_usage() == pool_base + 3);
    REQUIRE(out->clearPending() == 3);
    REQUIRE(PacketPool::get().current_usage() == pool_base);
    REQUIRE(out->clearPending() == 0);  // 幂等
    delete out;                          // 析构调用 clearPending 不泄漏
    REQUIRE(PacketPool::get().current_usage() == pool_base);

    auto* tgt = new cpptlm::TlmUnitPacketPortTarget("u.pkt_in", &eq, nullptr, "u");
    Packet* p = PacketPool::get().acquire();
    REQUIRE(tgt->recvReq(p));
    delete tgt;                          // 析构释放队列内 Packet
    REQUIRE(PacketPool::get().current_usage() == pool_base);
}

TEST_CASE("RESET-02a: PortManager::forEachMirroredPort 只读遍历镜像端口",
          "[tlm_unit][packet-plane][x25-reset]") {
    PortManager pm;
    auto* up = static_cast<SlavePort*>(pm.addUpstreamPort(
        static_cast<SimObject*>(nullptr), {})); // 不会走到：见下改用 TlmUnitProbe 的 mirror
    (void)up;
}
```

> 注：`addUpstreamPort` 要求 Owner 为 SimObject，`RESET-02a` 改为直接对 `TlmUnitProbe` 实例的 `getPortManager()` 做 mirror 遍历断言（在 Step 3 一并重写为下面实现所支持的形态）：

```cpp
TEST_CASE("RESET-02a: PortManager::forEachMirroredPort 只读遍历镜像端口",
          "[tlm_unit][packet-plane][x25-reset]") {
    EventQueue eq;
    TlmUnitProbe u("u", &eq);   // 构造期 mirror pkt_in/pkt_out
    int seen = 0;
    u.getPortManager().forEachMirroredPort([&](SimplePort*) { ++seen; });
    REQUIRE(seen == 2);         // upstream_map 1 + downstream_map 1
}
```

- [ ] **Step 2: Run test to verify it fails**

Run: `nice -n 10 cmake --build build --target cpptlm_tests -j"$(bash $HOME/.config/opencode/scripts/build-budget.sh)" && ./build/bin/cpptlm_tests "[x25-reset]" -r compact`
Expected: 编译失败 —— `clearPending` / `forEachMirroredPort` 不存在。

- [ ] **Step 3: Write minimal implementation**

`include/core/tlm_unit_packet_port.hh` 两个端口类各加：

```cpp
public:
    /// 释放入向队列内全部 Packet 并清空队列（复位/析构用）；返回释放条数；幂等。
    std::size_t clearPending() {
        std::size_t n = 0;
        while (!inbound_.empty()) {
            Packet* p = inbound_.front();
            inbound_.pop();
            if (p) {
                PacketPool::get().release(p);
                ++n;
            }
        }
        return n;
    }
```

并加析构（`MasterPort`/`SlavePort` 虚析构）：

```cpp
    ~TlmUnitPacketPortInitiator() override { clearPending(); }
    ~TlmUnitPacketPortTarget() override { clearPending(); }
```

`include/core/port_manager.hh`（`PortManager` public，`mirrorExisting*` 附近）：

```cpp
    /// 只读遍历镜像注册端口（非拥有；⛔ 不得 delete / 移出 map）。
    /// 不变量 #6「不得遍历 map 作为释放清单」只禁所有权/释放操作；
    /// 此处仅作只读回调（如 TlmUnit::do_reset 调 clearPending）。
    template <class Fn>
    void forEachMirroredPort(Fn&& fn) const {
        for (const auto& kv : upstream_map) {
            if (kv.second) fn(static_cast<SimplePort*>(kv.second));
        }
        for (const auto& kv : downstream_map) {
            if (kv.second) fn(static_cast<SimplePort*>(kv.second));
        }
    }
```

并在不变量 #6 注释处补一句「只读非释放性回调（如 `forEachMirroredPort` 调 `clearPending`）不属释放清单操作」；在 mirror 注释处补「mirror 寿命覆盖 PortManager 使用期；析构不解引用 map 指针，派生成员先于 `SimObject::port_manager` 析构的相对次序不变」。

- [ ] **Step 4: Run test to verify it passes**

Run: `nice -n 10 cmake --build build --target cpptlm_tests -j"$(bash $HOME/.config/opencode/scripts/build-budget.sh)" && ./build/bin/cpptlm_tests "[x25-reset]" -r compact`
Expected: PASS（RESET-01 / RESET-02a）。

- [ ] **Step 5: Defer commit**

按仓库约定，execute 阶段不逐任务 commit；所有变更将在 archive 阶段统一提交。

---

### Task 2: `TlmUnit::do_reset` 镜像排空 + `cleanupRootSubtree` 递归化 + `cleanupRootLocalTxns` + `ShellOutstanding::reset`

**Files:**
- Modify: `include/core/tlm_unit.hh`
- Modify: `include/core/tlm_unit_codec.hh`
- Test: `test/test_tlm_unit_json_assembly.cc`（或 `test/test_tlm_unit_packet_plane.cc`）

- [ ] **Step 1: Write the failing test**

`test/test_tlm_unit_json_assembly.cc`（已有 `ensure_registered()` / `PktPeerUnit` 等夹具）追加：

```cpp
TEST_CASE("RESET-02b: TlmUnit::do_reset 经 forEachMirroredPort 排空镜像 Packet 端口",
          "[tlm_unit][json-assembly][x25-reset]") {
    ensure_registered();
    EventQueue eq;
    TlmUnitProbe u("u", &eq);   // 或本文件等价的双端口夹具
    const std::size_t pool_base = PacketPool::get().current_usage();
    Packet* p = PacketPool::get().acquire();
    REQUIRE(u.inPort()->recvReq(p));
    u.do_reset(ResetConfig{});
    REQUIRE(PacketPool::get().current_usage() == pool_base);
    REQUIRE(u.localTxnCount() == 0);
}

TEST_CASE("RESET-02c: cleanupRootSubtree 递归清理 4 层 + cleanupRootLocalTxns 清活跃条目",
          "[tlm_unit][json-assembly][x25-reset]") {
    ensure_registered();
    EventQueue eq;
    TlmUnitProbe u("u", &eq);
    auto& tracker = TransactionTracker::instance();
    const uint64_t root = tracker.allocate_handle();
    tlm_unit::TxnBlock b{};
    b.handle = root; b.sibling_total = 1; b.len = 8; tracker.upsert(b);
    uint64_t cur = root;
    for (int i = 0; i < 3; ++i) {
        uint64_t child = tracker.allocate_handle();
        tlm_unit::TxnBlock cb{};
        cb.handle = child; cb.parent = cur; cb.sibling_total = 1; cb.len = 8;
        tracker.upsert(cb);
        cur = child;
    }
    u.cleanupRootSubtree(root);
    REQUIRE_FALSE(tracker.contains(root));
    REQUIRE_FALSE(tracker.contains(cur));   // 最深层已清（无幽灵项）
}
```

- [ ] **Step 2: Run test to verify it fails**

Run: `nice -n 10 cmake --build build --target cpptlm_tests -j"$(bash $HOME/.config/opencode/scripts/build-budget.sh)" && ./build/bin/cpptlm_tests "[x25-reset]" -r compact`
Expected: FAIL —— `do_reset` 不排空端口队列（池不回基线）；`cleanupRootSubtree` 只清 2 层（`tracker.contains(cur)` 为 true）。

- [ ] **Step 3: Write minimal implementation**

`include/core/tlm_unit.hh`：
- 顶部 `#include "core/tlm_unit_packet_port.hh"` 与 `#include <functional>`（若 `port_manager.hh` 未传递可见则 `#include "core/port_manager.hh"`）。
- `do_reset` 替换为：

```cpp
    void do_reset(const ResetConfig& config) override {
        (void)config;
        if (hasPortManager()) {
            getPortManager().forEachMirroredPort([this](SimplePort* port) {
                if (!port) return;
                if (auto* ini = dynamic_cast<cpptlm::TlmUnitPacketPortInitiator*>(port)) {
                    ini->clearPending();
                } else if (auto* tgt = dynamic_cast<cpptlm::TlmUnitPacketPortTarget*>(port)) {
                    tgt->clearPending();
                }
            });
        }
        clearLocalTxns();   // 复位排空本地表/墓碑（ADR-X.25 D25-3）
    }
```

- `cleanupRootSubtree` 递归化（深度上限 64）：

```cpp
    void cleanupRootSubtree(uint64_t root_handle) {
        auto& tracker = TransactionTracker::instance();
        static constexpr int kMaxCleanupDepth = 64;
        std::function<void(uint64_t, int)> visit = [&](uint64_t h, int depth) {
            if (depth >= kMaxCleanupDepth) {
                tracker.remove(h);
                return;
            }
            const auto kids = tracker.get_children(h);
            for (uint64_t k : kids) visit(k, depth + 1);
            tracker.remove(h);
        };
        visit(root_handle, 0);
    }
```

- 新增 `cleanupRootLocalTxns()`：

```cpp
    /// 复位/错误收口（仅根所有者角色 2）：清理本地表 active 条目对应的全局子树，再清本地表。
    void cleanupRootLocalTxns() {
        std::vector<uint64_t> active;
        active.reserve(local_txns_.size());
        for (const auto& kv : local_txns_) {
            if (kv.second.active) active.push_back(kv.first);
        }
        for (uint64_t h : active) cleanupRootSubtree(h);
        clearLocalTxns();
    }
```

- `include/core/tlm_unit_codec.hh`：`ShellOutstanding::reset()` 增 `last_completed_cmd_ = CMD_INVALID;`。

- [ ] **Step 4: Run test to verify it passes**

Run: `nice -n 10 cmake --build build --target cpptlm_tests -j"$(bash $HOME/.config/opencode/scripts/build-budget.sh)" && ./build/bin/cpptlm_tests "[x25-reset]" -r compact`
Expected: PASS。

- [ ] **Step 5: Defer commit**

按仓库约定，execute 阶段不逐任务 commit。

---

### Task 3: `TlmUnitPacketShell::do_reset` + 角色账本 + 迟到 leaf 响应丢弃

**Files:**
- Modify: `include/core/tlm_unit_packet_shell.hh`
- Modify: `src/core/tlm_unit_packet_shell.cc`
- Test: `test/test_tlm_unit_leaf_shell_pilot.cc`

- [ ] **Step 1: Write the failing test**

`test/test_tlm_unit_leaf_shell_pilot.cc` 追加（用既有 `PilotDelayedLeaf` / `PilotSpyLeaf` 夹具与 `PilotHost`）：

```cpp
TEST_CASE("RESET-03: shell 在途 reset（role 1 自建 handle）→ 可复通 + 账本/池回基线",
          "[tlm_unit][leaf-shell][x25-reset]") {
    const std::size_t pool_base = PacketPool::get().current_usage();
    auto& tracker = TransactionTracker::instance();
    const std::size_t txn_base = tracker.ledger_size();
    PilotHost host;
    REQUIRE(host.assemble(pilot_shell_config("PilotDelayedLeaf")));
    auto* shell = dynamic_cast<TlmUnitPacketShell*>(host.factory().getInstance("shell"));
    REQUIRE(shell != nullptr);
    // ingress 模式壳 + handle==0 请求（role 1 自建 handle）
    Packet* req = make_pilot_request(/*handle=*/0, 0x1000, CMD_WRITE, 8, 0xABCDEF);
    REQUIRE(shell->submitExternalRequest(req));
    shell->tick();
    REQUIRE(shell->hasOutstandingRequest());
    const uint64_t aborted = TransactionTracker::instance().next_issued() - 1;
    REQUIRE(tracker.contains(aborted));
    shell->reset(ResetConfig(/*hier=*/true));
    REQUIRE_FALSE(shell->hasOutstandingRequest());
    REQUIRE_FALSE(tracker.contains(aborted));
    REQUIRE(tracker.ledger_size() == txn_base);
    REQUIRE(PacketPool::get().current_usage() == pool_base);
    // 之后可重新往返
    Packet* req2 = make_pilot_request(0, 0x1000, CMD_WRITE, 8, 0x55);
    REQUIRE(shell->submitExternalRequest(req2));
    for (int i = 0; i < 10 && shell->hasOutstandingRequest(); ++i) shell->tick();
    REQUIRE_FALSE(shell->hasOutstandingRequest());
}
```

另加 role 4（strict 上游持 handle）用例：

```cpp
TEST_CASE("RESET-03b: shell role 4（strict 上游持 handle）reset 不删上游账本",
          "[tlm_unit][leaf-shell][x25-reset]") {
    auto& tracker = TransactionTracker::instance();
    PilotHost host;
    REQUIRE(host.assemble(pilot_shell_config("PilotDelayedLeaf")));
    auto* shell = dynamic_cast<TlmUnitPacketShell*>(host.factory().getInstance("shell"));
    const uint64_t h = tracker.allocate_handle();
    tlm_unit::TxnBlock b{};
    b.handle = h; b.sibling_total = 1; b.len = 8;
    tracker.upsert(b);
    Packet* req = make_pilot_request(h, 0x2000, CMD_READ, 8, 0);
    REQUIRE(shell->submitExternalRequest(req));
    shell->tick();
    REQUIRE(shell->hasOutstandingRequest());
    shell->reset(ResetConfig(/*hier=*/true));
    REQUIRE_FALSE(shell->hasOutstandingRequest());
    REQUIRE(tracker.contains(h));   // 角色 4 不得 remove 上游条目
    tracker.remove(h);
}
```

（迟到 leaf 响应丢弃用例：`hier=false` 复位后让延迟叶吐出旧响应 / 或直接向 `resp_in` 投递旧 handle 的响应，断言 `tick()` 不抛且不推进新请求槽。）

- [ ] **Step 2: Run test to verify it fails**

Run: `nice -n 10 cmake --build build --target cpptlm_tests -j"$(bash $HOME/.config/opencode/scripts/build-budget.sh)" && ./build/bin/cpptlm_tests "[x25-reset]" -r compact`
Expected: 编译失败 —— `hasOutstandingRequest()` 不存在；`do_reset` 未覆写（reset 后 `outstanding_` 仍 armed ⇒ 再提交抛「单 outstanding」）。

- [ ] **Step 3: Write minimal implementation**

`include/core/tlm_unit_packet_shell.hh` public 增：

```cpp
    void do_reset(const ResetConfig& config) override;
    /// 是否有在途外部请求（观测口；测试/运维用）
    bool hasOutstandingRequest() const { return !outstanding_.empty(); }
```

private 增：

```cpp
    bool self_allocated_ = false;   ///< 当前在途 handle 是否壳自建（role 1 根所有者）
    uint64_t aborted_handle_ = 0;   ///< 最近一次 reset 中止的 handle（迟到 leaf 响应丢弃）
```

`src/core/tlm_unit_packet_shell.cc` 增：

```cpp
void TlmUnitPacketShell::do_reset(const ResetConfig& config) {
    if (const tlm_unit::TxnBlock* inflight = outstanding_.peek()) {
        aborted_handle_ = inflight->handle;
        if (self_allocated_) {
            cleanupRootSubtree(inflight->handle);   // role 1 根所有者收口
        }
        // role 4（strict / 上游持 handle）：不动全局账本
    }
    outstanding_.reset();        // 含 last_completed_cmd_ 清理（codec reset）
    self_allocated_ = false;
    req_out_ad_.reset();
    resp_in_ad_.reset();
    if (req_in_) req_in_->clearPending();
    if (rsp_out_) rsp_out_->clearPending();
    TlmUnit::do_reset(config);
}
```

`tick()` 调整：
- 在结构守卫分支之后、调用 `decode_external_request` 前记录：
```cpp
const bool self_allocated = (inboundMode() == tlm_unit::InboundMode::ingress &&
                             raw.handle == tlm_unit::kInvalidHandle);
```
- 发送成功（`sent == true`）后：`self_allocated_ = self_allocated;`；`if (!sent)` 分支里 `self_allocated_ = false;`。
- `tick()` ③ 开头（在 `complete_from_leaf` 前）：
```cpp
    if (resp_in_ad_.valid()) {
        const tlm_unit::TxnBlock got = tlm_unit::to_block(resp_in_ad_.data());
        if (got.handle != tlm_unit::kInvalidHandle &&
            (got.handle == aborted_handle_ ||
             tlm_unit::classify_handle(TransactionTracker::instance(), got.handle) ==
                 tlm_unit::HandleState::Late)) {
            resp_in_ad_.consume();   // 复位后迟到响应：丢弃，不触碰 ShellOutstanding
            return;
        }
        ... // 既有 complete_from_leaf 路径；完成后把 self_allocated_ = false;
    }
```

- [ ] **Step 4: Run test to verify it passes**

Run: `nice -n 10 cmake --build build --target cpptlm_tests -j"$(bash $HOME/.config/opencode/scripts/build-budget.sh)" && ./build/bin/cpptlm_tests "[x25-reset]" -r compact && ./build/bin/cpptlm_tests "[leaf-shell]" -r compact`
Expected: PASS；`[leaf-shell]` 既有 14 用例全绿。

- [ ] **Step 5: Defer commit**

按仓库约定，execute 阶段不逐任务 commit。

---

### Task 4: 参考模块 `do_reset` + `WriteThenReadUnit` 阶段守卫

**Files:**
- Modify: `examples/tlm_unit_modules/tlm_unit_typical_modules.hh`
- Test: `test/test_tlm_unit_typical_modules.cc`

- [ ] **Step 1: Write the failing test**

`test/test_tlm_unit_typical_modules.cc` 追加：

```cpp
TEST_CASE("RESET-04: MemoryUnit 在途延迟响应 reset → 不泄漏/不投递过期响应",
          "[tlm_unit][typical-modules][x25-reset]") {
    register_types();
    const std::size_t pool_base = PacketPool::get().current_usage();
    EventQueue eq;
    ModuleFactory factory(&eq);
    REQUIRE(factory.instantiateAll(json{
        {"modules", json::array({
            json{{"name", "req"}, {"type", "ProbeRequesterUnit"}},
            json{{"name", "mem"}, {"type", "MemoryUnit"}},
        })},
        {"connections", json::array({
            json{{"src", "req.pkt_out"}, {"dst", "mem.pkt_in"}},
        })},
    }));
    auto* req = dynamic_cast<ProbeRequesterUnit*>(factory.getInstance("req"));
    auto* mem = dynamic_cast<MemoryUnit*>(factory.getInstance("mem"));
    REQUIRE(req != nullptr); REQUIRE(mem != nullptr);
    mem->set_response_delay(5);
    req->outPort()->send(make_req_packet(9501, 0x40, std::array<uint8_t,8>{1}, CMD_READ));
    mem->tick();   // 请求进入 pending_
    REQUIRE_FALSE(req->outPort()->hasResponse());
    mem->reset(ResetConfig(/*hier=*/true));
    REQUIRE(PacketPool::get().current_usage() == pool_base);
    for (int i = 0; i < 10; ++i) mem->tick();
    REQUIRE_FALSE(req->outPort()->hasResponse());   // 过期响应不投递
}

TEST_CASE("RESET-04b: 参考模块 hier=false reset ⇒ TlmUnitBoundaryError",
          "[tlm_unit][typical-modules][x25-reset]") {
    register_types();
    EventQueue eq;
    MemoryUnit mem("mem", &eq);
    REQUIRE_THROWS_AS(mem.reset(ResetConfig(/*hier=*/false)), TlmUnitBoundaryError);
}
```

（`MergerUnit`/`CrossbarUnit` `route_` 清空、`SpontaneousCounterUnit`/`WriteThenReadUnit` 在途 reset `ledger_size` delta 归零、`WriteThenReadUnit` 旧响应不误推阶段、二次 reset 幂等 同步补用例。）

- [ ] **Step 2: Run test to verify it fails**

Run: `nice -n 10 cmake --build build --target cpptlm_tests -j"$(bash $HOME/.config/opencode/scripts/build-budget.sh)" && ./build/bin/cpptlm_tests "[x25-reset]" -r compact`
Expected: FAIL —— `MemoryUnit` reset 不释放 `pending_`（池不回基线）；`hier=false` 不抛。

- [ ] **Step 3: Write minimal implementation**

`examples/tlm_unit_modules/tlm_unit_typical_modules.hh`：

```cpp
inline void require_tree_reset(const ResetConfig& config, const std::string& unit_name) {
    if (!config.hierarchical) {
        throw TlmUnitBoundaryError(unit_name, "参考模块仅支持整树复位（hierarchical=true）");
    }
}
```

- `SinglePortForwardUnit` / `SplitterUnit`：`void do_reset(const ResetConfig& c) override { require_tree_reset(c, unitName()); TlmUnit::do_reset(c); }`
- `MemoryUnit`：
```cpp
    void do_reset(const ResetConfig& config) override {
        require_tree_reset(config, unitName());
        for (auto& p : pending_) if (p.rsp) PacketPool::get().release(p.rsp);
        pending_.clear();
        mem_.clear();
        TlmUnit::do_reset(config);
    }
```
- `MergerUnit` / `CrossbarUnit`：`require_tree_reset` + `route_.clear()` + `TlmUnit::do_reset`。
- `SpontaneousCounterUnit`：`require_tree_reset` + `issued_ = 0; completed_ = 0;` + `cleanupRootLocalTxns();` + `TlmUnit::do_reset`。
- `WriteThenReadUnit`：`require_tree_reset` + `stage_ = Stage::SendWrite; ok_ = false;` + `cleanupRootLocalTxns();` + `TlmUnit::do_reset`。
- `WriteThenReadUnit` 阶段守卫：
  - `enum class Stage` 下方加 `static constexpr uint64_t kWrCtxWrite = 1, kWrCtxRead = 2;`；
  - `send_req(cmd)` 调 `beginSelfTxn(1, 8, out_.get(), cmd == CMD_WRITE ? kWrCtxWrite : kWrCtxRead)`；
  - WaitWriteResp 响应处理：`const auto* e = findLocalTxn(h); if (e && e->active && e->completion_ctx == kWrCtxWrite) { completeRootTxn(h); stage_ = Stage::SendRead; }`（不匹配则只消费响应，不推进阶段）；WaitReadResp 同理以 `kWrCtxRead` 匹配后才 `ok_ = (got == value_); stage_ = Stage::Done;`。

- [ ] **Step 4: Run test to verify it passes**

Run: `nice -n 10 cmake --build build --target cpptlm_tests -j"$(bash $HOME/.config/opencode/scripts/build-budget.sh)" && ./build/bin/cpptlm_tests "[x25-reset]" -r compact && ./build/bin/cpptlm_tests "[x25-typical]" -r compact`
Expected: PASS；`[x25-typical]` 原 14 用例全绿。

- [ ] **Step 5: Defer commit**

按仓库约定，execute 阶段不逐任务 commit。

---

### Task 5: 契约/文档同步 + 全套回归门禁

**Files:**
- Modify: `include/core/AGENTS.md:60-61`（及 line 64 codec 零 diff 注释）
- Modify: `docs/architecture/19-tlm-unit-leaf-shell-pilot-design.md:158`（O-7 行）
- Verify: `openspec/changes/cpptlm-tlm-unit-reset/specs/{tlm-unit-assembly-surface,tlm-unit-packet-plane}/spec.md`

- [ ] **Step 1: Sync docs**

- `include/core/AGENTS.md` 壳能力边界行：去掉「不单独写 `do_reset` —— 继承 `TlmUnit` 默认」，改为「`do_reset` 覆写：仅清本地槽/适配器/端口队列 + 按角色收口账本（`self_allocated_` role1 调 `cleanupRootSubtree`，role4 不动全局账本），再调 `TlmUnit::do_reset`」；「`include/core/tlm_unit_codec.hh` 零 diff」行注明「仅允许 `ShellOutstanding::reset()` 清 `last_completed_cmd_`」。
- `docs/architecture/19-tlm-unit-leaf-shell-pilot-design.md` O-7 行：标注「(a) 已由 `cpptlm-tlm-unit-reset` 修复（壳覆写 `do_reset` + 迟到响应丢弃）」。
- 核对 delta：`specs/tlm-unit-assembly-surface/spec.md`（MODIFIED `tlm-unit-leaf-shell`，LEAF-SHELL-08 修订 + LEAF-SHELL-09 新增）；`specs/tlm-unit-packet-plane/spec.md`（ADDED `tlm-unit-packet-reset`，requirement 正文 <500 字符）。

- [ ] **Step 2: Validate change & docs**

Run:
```bash
openspec validate cpptlm-tlm-unit-reset --strict
bash scripts/test/docs_index_consistency_check.sh
bash scripts/test/docs_sync_check.sh --strict
bash scripts/test/markdown_link_check.sh
```
Expected: 全 rc=0。

- [ ] **Step 3: Full regression**

Run:
```bash
./build/bin/cpptlm_tests "[tlm_unit]" -r compact
./build/bin/cpptlm_tests "[pcie]" -r compact
./build/bin/cpptlm_tests "[cep]" -r compact
./build/bin/cpptlm_tests "[dgpu_soc_timing]" -r compact
./build/bin/cpptlm_tests "[simmodule],[chstream],[phase6]" -r compact
./build/bin/cpptlm_sim --list-types --json | python3 -c "import json,sys;print(json.load(sys.stdin)['count'])"
```
Expected: 全绿；既有 `[tlm_unit]` 250 cases / 2501 assertions 基线不退化（新增用例另计）；`--list-types` count == 65。

- [ ] **Step 4: ASan/LSan + freeze check**

Run:
```bash
ASAN_OPTIONS=detect_leaks=1 nice -n 10 ./build-asan/bin/cpptlm_tests "~[vram_ctrl]" -r compact 2>&1 | tail -5
git diff --exit-code -- include/abi/cpptlm_emulator.h include/tlm/gpu/pcie_endpoint_tlm.h include/bundles/pcie_bundles_tlm.hh include/tlm/gpu/pcie_display_device.hh
```
Expected: `All tests passed`；无 `ERROR: AddressSanitizer`；`port_manager.hh` 帧 0；LSan ≤ 基线 `261066 byte(s) leaked in 1667 allocation(s)`；冻结面零 diff。

- [ ] **Step 5: Defer commit**

所有变更待 archive 阶段统一提交（P2 结束后进入 P2.5 HARD pause 审查）。
