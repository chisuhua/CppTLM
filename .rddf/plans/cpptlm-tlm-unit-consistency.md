# cpptlm-tlm-unit-consistency Implementation Plan

> **For agentic workers:** Implement this plan task-by-task, following the TDD 5-step structure below. Steps use checkbox (`- [ ]`) syntax for tracking.

**Goal:** 完成 TlmUnit hardening C3 —— `beginSelfTxn` 类型校验前置/失败零副作用/账本回滚（I5）、`MemoryUnit` fail-loud + 异常安全 + `pending_` 先摘后发（I6）、单 outstanding 文案单源（I7）。

**Architecture:** `beginSelfTxn` 在校验（容量 + payload 注册）通过后才 `allocate_handle`，`beginLocalTxn` 抛错时回滚账本；参考模块/测试用 main 前非 inline 静态 registrar 取 payload type id（不用硬编码 1/7），未注册负例走 isolated probe；`MemoryUnit` 用 `PacketReleaseGuard` + 显式 cmd/len 校验，延迟响应先 erase 后 send；`tlm_unit_codec.hh` 提供 `single_outstanding_message(bool)` 单源文案。

**Tech Stack:** C++23 · Catch2 v3.7.0 · CMake（`build` 目录）· OpenSpec CLI

---

## File Structure

### Production Code

| File | Responsibility |
|---|---|
| `include/core/tlm_unit.hh` | `beginSelfTxn`：容量/注册校验前置 + `beginLocalTxn` 抛错回滚 |
| `include/core/tlm_unit_codec.hh` | `single_outstanding_message(bool)` 单源文案；`ShellOutstanding::begin/begin_response` 改用 |
| `src/core/tlm_unit_packet_shell.cc` | 单在途预检改用 `single_outstanding_message(true)` |
| `examples/tlm_unit_modules/tlm_unit_typical_modules.hh` | 静态 registrar + SpontaneousCounter/WriteThenRead 用 id；`MemoryUnit` fail-loud/Guard/先摘后发 |

### Spec Delta（change-local）

| File | Responsibility |
|---|---|
| `openspec/changes/cpptlm-tlm-unit-consistency/specs/tlm-unit-kernel/spec.md` | ADDED `tlm-unit-consistency`（CONSISTENCY-01/02/03） |

### Docs

| File | Responsibility |
|---|---|
| `docs/guide/TLM_UNIT_DEVELOPER_GUIDE.md` | §3.2 静态 registrar 片段 + `beginSelfTxn` 示例改用 registrar id |

### Tests

| File | Responsibility |
|---|---|
| `test/test_tlm_unit_consistency.cc` | 新增：I5/I6/I7 可机判判据（`[consistency]`） |
| `test/isolated/tlm_unit_payload_type_probe.cc` | 扩展：未注册 `type_id` 调 `beginSelfTxn` fail-loud 且零副作用 |
| `test/test_tlm_unit_json_assembly.cc` | 静态 registrar + 替换 4 处硬编码 type_id（2099/2636-2637/2801-2802） |
| `test/test_tlm_unit_typical_modules.cc` | 静态 registrar + 替换 2 处硬编码 type_id（486-487） |
| `test/test_tlm_unit_packet_plane.cc` | 848 行改用文件内 `g_m5_payload_type.id` |

---

### Task 1: I5 `beginSelfTxn` 校验顺序/零副作用/账本回滚 + 静态 registrar 迁移 + isolated probe

**Files:**
- Modify: `include/core/tlm_unit.hh`
- Create: `test/test_tlm_unit_consistency.cc`
- Modify: `test/isolated/tlm_unit_payload_type_probe.cc`
- Modify: `test/test_tlm_unit_json_assembly.cc`
- Modify: `test/test_tlm_unit_typical_modules.cc`
- Modify: `test/test_tlm_unit_packet_plane.cc`
- Modify: `examples/tlm_unit_modules/tlm_unit_typical_modules.hh`
- Modify: `docs/guide/TLM_UNIT_DEVELOPER_GUIDE.md`

- [ ] **Step 1: Write the failing test**

新建 `test/test_tlm_unit_consistency.cc`：

```cpp
// test/test_tlm_unit_consistency.cc
// C3 cpptlm-tlm-unit-consistency 可机判判据（I5/I6/I7）
//
// 关联 change: cpptlm-tlm-unit-consistency
// 关联决策:   docs/adr/ADR-X.25-tlm-unit-general-infrastructure.md（D25-3）
//
// 作者: CppTLM Team
// 日期: 2026-12-22
#include <catch2/catch_all.hpp>

#include "../examples/tlm_unit_modules/tlm_unit_typical_modules.hh"

#include "core/event_queue.hh"
#include "core/packet_pool.hh"
#include "core/payload_type_registry.hh"
#include "core/tlm_unit.hh"
#include "core/tlm_unit_codec.hh"
#include "core/tlm_unit_packet_guard.hh"
#include "core/tlm_unit_packet_port.hh"
#include "ext/txn_block_ext.hh"
#include "framework/transaction_tracker.hh"

#include <cstdint>
#include <memory>
#include <string>

using namespace cpptlm;

namespace {

/// I5：非 inline 静态 registrar（匿名命名空间 ⇒ main 前注册；A-7 填满容量前可见）
struct ConsistencyPayloadTypeRegistrar {
    std::uint8_t id =
        payload_type_registry::instance().register_type("tlm_unit.consistency.payload");
};
const ConsistencyPayloadTypeRegistrar g_consistency_payload_type;

class ConsistencyProbeUnit : public TlmUnit {
public:
    explicit ConsistencyProbeUnit(const std::string& n, EventQueue* eq) : TlmUnit(n, eq) {}
    std::string get_module_type() const override { return "ConsistencyProbeUnit"; }
};

Packet* make_req(CmdType cmd, std::uint16_t len, std::uint8_t type_id) {
    Packet* pkt = PacketPool::get().acquire();
    pkt->type = PKT_REQ;
    pkt->cmd = cmd;
    pkt->payload->set_data_length(8);
    tlm_unit::TxnBlock b{};
    b.handle = 1000;
    b.sibling_total = 1;
    b.type_id = type_id;
    b.len = len;
    tlm_unit::replace_txn_block(*pkt->payload, b);
    return pkt;
}

}  // namespace

TEST_CASE("I5: beginSelfTxn type_id > 255 fail-loud 且零副作用",
          "[tlm_unit][consistency][x25-consistency]") {
    EventQueue eq;
    ConsistencyProbeUnit u("u", &eq);
    auto& tracker = TransactionTracker::instance();
    const uint64_t wm_before = tracker.next_issued();
    const std::size_t ledger_before = tracker.ledger_size();

    REQUIRE_THROWS_WITH(u.beginSelfTxn(256, 8),
                        Catch::Matchers::ContainsSubstring("type_id > 255"));
    REQUIRE_THROWS_WITH(u.beginSelfTxn(300, 8),
                        Catch::Matchers::ContainsSubstring("type_id > 255"));
    REQUIRE(tracker.next_issued() == wm_before);
    REQUIRE(tracker.ledger_size() == ledger_before);
    REQUIRE(u.localTxnCount() == 0);
}

TEST_CASE("I5: beginSelfTxn 合法注册类型成功并落账本",
          "[tlm_unit][consistency][x25-consistency]") {
    EventQueue eq;
    ConsistencyProbeUnit u("u", &eq);
    auto& tracker = TransactionTracker::instance();
    const std::size_t base = tracker.ledger_size();
    const uint64_t h = u.beginSelfTxn(g_consistency_payload_type.id, 8, nullptr, 0x5);
    REQUIRE(h != 0);
    REQUIRE(tracker.contains(h));
    auto rec = tracker.record(h);
    REQUIRE(rec.has_value());
    REQUIRE(rec->id.type_id == g_consistency_payload_type.id);
    REQUIRE(rec->id.len == 8);
    REQUIRE(u.hasActiveLocalTxn(h));
    REQUIRE(u.findLocalTxn(h)->completion_ctx == 0x5);
    u.completeRootTxn(h);
    REQUIRE(tracker.ledger_size() == base);
}

TEST_CASE("I5: beginLocalTxn 抛错时回滚账本",
          "[tlm_unit][consistency][x25-consistency]") {
    EventQueue eq;
    ConsistencyProbeUnit u("u", &eq);
    auto& tracker = TransactionTracker::instance();
    const uint64_t predicted = tracker.next_issued();
    tracker.set_next_handle_for_testing(predicted);

    tlm_unit::TxnBlock pre{};
    pre.handle = predicted;
    pre.sibling_total = 1;
    pre.type_id = g_consistency_payload_type.id;
    u.beginLocalTxn(pre, CMD_READ);   // 预置同 handle active ⇒ beginSelfTxn 的 beginLocalTxn 冲突

    REQUIRE_THROWS_AS(u.beginSelfTxn(g_consistency_payload_type.id, 8), TlmUnitBoundaryError);
    REQUIRE_FALSE(tracker.contains(predicted));   // 账本已回滚
    REQUIRE(u.localTxnCount() == 1);              // 预置条目未被误删
    u.clearLocalTxns();
}

TEST_CASE("I6: MemoryUnit 非法 cmd/len fail-loud + PacketPool 回基线",
          "[tlm_unit][consistency][x25-consistency]") {
    EventQueue eq;
    tlm_unit_examples::MemoryUnit mem("mem", &eq);
    const std::size_t base = PacketPool::get().current_usage();

    auto run_negative = [&](CmdType cmd, std::uint16_t len) {
        Packet* req = make_req(cmd, len, g_consistency_payload_type.id);
        REQUIRE(mem.inPort()->recvReq(req));
        REQUIRE_THROWS_AS(mem.tick(), TlmUnitBoundaryError);
        REQUIRE(PacketPool::get().current_usage() == base);
    };
    run_negative(CMD_INVALID, 8);
    run_negative(CMD_READ, 0);
    run_negative(CMD_WRITE, 9);
}

TEST_CASE("I6: MemoryUnit pending_ 先摘后发（send 抛错后 reset 不 double-free）",
          "[tlm_unit][consistency][x25-consistency]") {
    EventQueue eq;
    tlm_unit_examples::MemoryUnit mem("mem", &eq);
    mem.set_response_delay(1);
    const std::size_t base = PacketPool::get().current_usage();

    Packet* req = make_req(CMD_READ, 8, g_consistency_payload_type.id);
    REQUIRE(mem.inPort()->recvReq(req));
    mem.tick();   // 处理请求：延迟响应进入 pending_
    REQUIRE(PacketPool::get().current_usage() == base + 1);

    REQUIRE_THROWS_AS(mem.tick(), TlmUnitBoundaryError);   // pending 到期、未绑定端口 send 失败
    REQUIRE(PacketPool::get().current_usage() == base);    // send 已消费 rsp
    REQUIRE_NOTHROW(mem.reset(ResetConfig(/*hier=*/true)));
    REQUIRE(PacketPool::get().current_usage() == base);
}

TEST_CASE("I7: 单 outstanding 文案常量 REQ/RSP 原文本不变且单源",
          "[tlm_unit][consistency][x25-consistency]") {
    REQUIRE(tlm_unit::single_outstanding_message(/*request_channel=*/true) ==
            "单 outstanding 违例：同一配对通道（REQ）上多笔在途（ADR-X.18 D5）");
    REQUIRE(tlm_unit::single_outstanding_message(/*request_channel=*/false) ==
            "单 outstanding 违例：同一配对通道（RSP）上多笔在途（ADR-X.18 D5）");

    tlm_unit::ShellOutstanding so;
    tlm_unit::TxnBlock b{};
    b.handle = 1;
    b.sibling_total = 1;
    so.begin(b, CMD_READ, "u");
    REQUIRE_THROWS_WITH(so.begin(b, CMD_READ, "u"),
                        Catch::Matchers::ContainsSubstring(
                            tlm_unit::single_outstanding_message(true)));

    tlm_unit::ShellOutstanding so_rsp;
    so_rsp.begin_response(b, CMD_READ, "u");
    REQUIRE_THROWS_WITH(so_rsp.begin_response(b, CMD_READ, "u"),
                        Catch::Matchers::ContainsSubstring(
                            tlm_unit::single_outstanding_message(false)));
}
```

- [ ] **Step 2: Run build/test to verify fail**

```bash
cmake -S . -B build -DCMAKE_BUILD_TYPE=Release >/dev/null
nice -n 10 cmake --build build --target cpptlm_tests -j"$(bash $HOME/.config/opencode/scripts/build-budget.sh)" 2>&1 | tail -20
```

Expected: 编译失败（`single_outstanding_message` 未声明）或测试失败（无 `single_outstanding_message`）。

- [ ] **Step 3: Implement I5 in `include/core/tlm_unit.hh`**

`beginSelfTxn` 替换为（详见 `design.md` §3.1）：

```cpp
    uint64_t beginSelfTxn(uint16_t type_id, uint16_t len, SimplePort* reply_route = nullptr,
                          uint64_t completion_ctx = 0) {
        tlm_unit::validate_type_id(type_id, unitName());
        tlm_unit::TxnBlock block{};
        block.type_id = static_cast<uint8_t>(type_id);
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

- [ ] **Step 4: Implement I7 + static registrars**

1. `include/core/tlm_unit_codec.hh`（`ShellOutstanding` 前）新增 `single_outstanding_message(bool request_channel)`（文本见 `design.md` §3.4）；`ShellOutstanding::begin` 与 `begin_response` 改用该函数；`src/core/tlm_unit_packet_shell.cc` 单在途预检改用 `tlm_unit::single_outstanding_message(true)`。
2. `examples/tlm_unit_modules/tlm_unit_typical_modules.hh`：include `core/payload_type_registry.hh`；命名空间 `tlm_unit_examples` 内匿名命名空间定义非 inline 静态 registrar（`"tlm_unit.typical.payload"`）；`SpontaneousCounterUnit`/`WriteThenReadUnit` 的 `beginSelfTxn` 第一参改 `g_typical_modules_payload_type.id`。
3. `test/test_tlm_unit_json_assembly.cc`：匿名命名空间加 `JsonAssemblyPayloadTypeRegistrar`（`"tlm_unit.json_assembly.payload"`）；2099、2636-2637、2801-2802 的硬编码 type_id 改为 `g_json_assembly_payload_type.id`。
4. `test/test_tlm_unit_typical_modules.cc`：匿名命名空间加 `TypicalModulesTestPayloadTypeRegistrar`（`"tlm_unit.typical_modules.test.payload"`）；486-487 改 `g_typical_modules_test_payload_type.id`。
5. `test/test_tlm_unit_packet_plane.cc:848`：`beginSelfTxn(/*type_id=*/1, ...)` 改 `beginSelfTxn(g_m5_payload_type.id, ...)`。
6. `docs/guide/TLM_UNIT_DEVELOPER_GUIDE.md` §3.2：补静态 registrar 片段（匿名命名空间非 inline），`beginSelfTxn` 示例改 `/*type_id=*/g_my_payload_type.id`。

- [ ] **Step 5: Extend isolated probe**

`test/isolated/tlm_unit_payload_type_probe.cc`：include `core/tlm_unit.hh`；加 `SelfTxnProbeUnit : public TlmUnit`；在 `main()` 末尾（`if (g_fail != 0)` 前）追加：取未注册 id（`reg.contains_id` 扫描）→ 记录 `wm_before`/`ledger_before` → `expect_throw([&]{ u.beginSelfTxn(unreg, 8); }, "payload_type", nullptr, ...)` → 断言 `next_issued()`、`ledger_size()`、`localTxnCount()` 零变化。

- [ ] **Step 6: Build + run targeted tests**

```bash
nice -n 10 cmake --build build --target cpptlm_tests cpptlm_tlm_unit_payload_type_probe -j"$(bash $HOME/.config/opencode/scripts/build-budget.sh)" 2>&1 | tail -10
./build/bin/cpptlm_tests "[consistency]" -r compact
./build/bin/cpptlm_tlm_unit_payload_type_probe
```

Expected: `[consistency]` 6 cases 全绿（I6 两用例的断言通过意味着 I6 已实现；若 Task 2 尚未做则先失败；建议按序先做 Step 3-4 再跑）；isolated probe `All payload_type/codec probe checks passed`。

- [ ] **Step 7: Commit**

```bash
git add include/core/tlm_unit.hh include/core/tlm_unit_codec.hh src/core/tlm_unit_packet_shell.cc examples/tlm_unit_modules/tlm_unit_typical_modules.hh test/test_tlm_unit_consistency.cc test/isolated/tlm_unit_payload_type_probe.cc test/test_tlm_unit_json_assembly.cc test/test_tlm_unit_typical_modules.cc test/test_tlm_unit_packet_plane.cc docs/guide/TLM_UNIT_DEVELOPER_GUIDE.md
git commit -m "feat(tlm-unit): C3 beginSelfTxn 校验前置/账本回滚（I5）+ 单 outstanding 文案单源（I7）+ 静态 registrar 迁移"
```

---

### Task 2: I6 `MemoryUnit` fail-loud + 异常安全 + `pending_` 先摘后发

**Files:**
- Modify: `examples/tlm_unit_modules/tlm_unit_typical_modules.hh`
- Test: `test/test_tlm_unit_consistency.cc`（已在 Task 1 建立）

- [ ] **Step 1: Implement MemoryUnit（`examples/tlm_unit_modules/tlm_unit_typical_modules.hh`）**

- include `core/tlm_unit_packet_guard.hh`。
- 请求循环入口 `PacketReleaseGuard req_guard(req);`，校验：
  - `req->cmd != CMD_READ && req->cmd != CMD_WRITE` ⇒ `throw TlmUnitBoundaryError(unitName(), "MemoryUnit 不支持的命令: cmd=" + std::to_string(static_cast<int>(req->cmd)));`
  - `block.len == 0 || block.len > 8` ⇒ `throw TlmUnitBoundaryError(unitName(), "MemoryUnit 非法 len（须 1..8）: " + std::to_string(block.len));`
- `const uint16_t len = block.len;`（去静默截断）；`make_response_packet(block, req->cmd, data.data(), len)`；不显式 `release(req)`（guard 作用域结束释放）。
- 到期响应循环：`if (--it->remaining <= 0) { Packet* rsp = it->rsp; it = pending_.erase(it); if (rsp) in_->send(rsp); } else { ++it; }`（先摘后发）。

- [ ] **Step 2: Build + run I6 tests + typical regression**

```bash
nice -n 10 cmake --build build --target cpptlm_tests -j"$(bash $HOME/.config/opencode/scripts/build-budget.sh)" 2>&1 | tail -10
./build/bin/cpptlm_tests "[consistency]" -r compact
./build/bin/cpptlm_tests "[x25-typical]" -r compact
```

Expected: `[consistency]` 6/… 全绿；`[x25-typical]` 14 cases / 219 assertions 全绿。

- [ ] **Step 3: Commit**

```bash
git add examples/tlm_unit_modules/tlm_unit_typical_modules.hh
git commit -m "fix(tlm-unit): C3 MemoryUnit fail-loud/异常安全/pending 先摘后发（I6）"
```

---

### Task 3: 契约校验 + 全套共享门禁

**Files:**
- Verify: `openspec/changes/cpptlm-tlm-unit-consistency/specs/tlm-unit-kernel/spec.md`
- Verify: 全量测试 + 横向标签 + ASan/LSan + 冻结面 + 注册表 + 文档闸 + 遗留清扫

- [ ] **Step 1: `openspec validate`**

```bash
openspec validate cpptlm-tlm-unit-consistency --strict
```

Expected: valid（rc=0）。

- [ ] **Step 2: `[tlm_unit]` 全量 + 同进程 `[registry]` 后 `[x25-typical]` + `--order rand`**

```bash
./build/bin/cpptlm_tests "[tlm_unit]" -r compact
./build/bin/cpptlm_tests "[registry],[x25-typical]" -r compact
./build/bin/cpptlm_tests "[tlm_unit]" --order rand -r compact
```

Expected: 全绿（基线 266 cases / 2707 assertions + 新增 6 cases）。若 `--order rand` 发现静态注册/轨迹顺序问题须修复（不得用固定顺序绕过）。

- [ ] **Step 3: 横向门禁**

```bash
./build/bin/cpptlm_tests "[pcie]" -r compact
./build/bin/cpptlm_tests "[cep]" -r compact
./build/bin/cpptlm_tests "[dgpu_soc_timing]" -r compact
./build/bin/cpptlm_tests "[simmodule],[chstream],[phase6]" -r compact
```

Expected: 全绿（基线 453/36777、666/14414、37/12024、102/443；worktree 缺 ignored 历史 archive 目录时临时软链主仓 archive 再跑 `[cep]`）。

- [ ] **Step 4: Debug + ASan/LSan**

```bash
cmake -S . -B build-asan -DCMAKE_BUILD_TYPE=Debug -DUSE_ASAN=ON
nice -n 10 cmake --build build-asan --target cpptlm_tests cep_poc_spike_s1 cep_poc_spike_s2 cep_poc_spike_s3 cep_channel_dependency_gate tlm_unit_payload_type_probe -j"$(bash $HOME/.config/opencode/scripts/build-budget.sh)" 2>&1 | tail -10
ASAN_OPTIONS=detect_leaks=1 ./build-asan/bin/cpptlm_tests "~[vram_ctrl]" -r compact > /tmp/opencode/c3_asan.log 2>&1; echo rc=$?
grep -c "ERROR: AddressSanitizer" /tmp/opencode/c3_asan.log
grep -c "port_manager.hh" /tmp/opencode/c3_asan.log
grep "SUMMARY: AddressSanitizer" /tmp/opencode/c3_asan.log
```

Expected: 全用例通过；ASan ERROR 0；`port_manager.hh` 帧 0；LSan ≤ `261066 byte(s) leaked in 1667 allocation(s)`。

- [ ] **Step 5: 冻结面 + 类型注册表 + 文档闸**

```bash
git diff --exit-code <base>..HEAD -- include/abi/cpptlm_emulator.h include/tlm/gpu/pcie_endpoint_tlm.h include/bundles/pcie_bundles_tlm.hh include/tlm/gpu/pcie_display_device.hh
./build/bin/cpptlm_sim --list-types --json | python3 -c "import json,sys; print('count=', json.load(sys.stdin)['count'])"
bash scripts/test/config_type_registration_check.sh
bash scripts/test/docs_index_consistency_check.sh
bash scripts/test/docs_sync_check.sh --strict
bash scripts/test/markdown_link_check.sh
```

Expected: 冻结面零 diff；`count==65`；各闸 rc=0。

- [ ] **Step 6: 遗留清扫**

- 新增行扫描 `TODO|FIXME|fprintf|printf|std::cerr|std::cout|static FILE|DISABLED|SKIP|HACK` 0 命中。
- grep 全仓 `beginSelfTxn` 调用点无硬编码 `1`/`7`（参考模块/测试/guide 均用 registrar `.id`）；仅 `test`/`docs` 说明文本可保留示例编号。
- 确认 `tlm_unit_codec.hh` 仅文案 helper 与两处 throw 文案替换（身份字段/语义零变化）。
- `tasks.md` 勾选齐全；无临时日志/调试代码。
