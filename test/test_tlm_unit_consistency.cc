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
        explicit ConsistencyProbeUnit(const std::string& n, EventQueue* eq) : TlmUnit(n, eq) {
        }
        std::string get_module_type() const override {
            return "ConsistencyProbeUnit";
        }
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

} // namespace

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

TEST_CASE("I5: beginSelfTxn 合法注册类型成功并落账本", "[tlm_unit][consistency][x25-consistency]") {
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

TEST_CASE("I5: beginLocalTxn 抛错时回滚账本", "[tlm_unit][consistency][x25-consistency]") {
    EventQueue eq;
    ConsistencyProbeUnit u("u", &eq);
    auto& tracker = TransactionTracker::instance();
    const uint64_t predicted = tracker.next_issued();
    tracker.set_next_handle_for_testing(predicted);

    tlm_unit::TxnBlock pre{};
    pre.handle = predicted;
    pre.sibling_total = 1;
    pre.type_id = g_consistency_payload_type.id;
    u.beginLocalTxn(pre, CMD_READ); // 预置同 handle active ⇒ beginSelfTxn 的 beginLocalTxn 冲突

    REQUIRE_THROWS_AS(u.beginSelfTxn(g_consistency_payload_type.id, 8), TlmUnitBoundaryError);
    REQUIRE_FALSE(tracker.contains(predicted)); // 账本已回滚
    REQUIRE(u.localTxnCount() == 1);            // 预置条目未被误删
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
    mem.tick(); // 处理请求：延迟响应进入 pending_
    REQUIRE(PacketPool::get().current_usage() == base + 1);

    REQUIRE_THROWS_AS(mem.tick(), TlmUnitBoundaryError); // pending 到期、未绑定端口 send 失败
    REQUIRE(PacketPool::get().current_usage() == base);  // send 已消费 rsp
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
    REQUIRE_THROWS_WITH(
        so.begin(b, CMD_READ, "u"),
        Catch::Matchers::ContainsSubstring(tlm_unit::single_outstanding_message(true)));

    tlm_unit::ShellOutstanding so_rsp;
    so_rsp.begin_response(b, CMD_READ, "u");
    REQUIRE_THROWS_WITH(
        so_rsp.begin_response(b, CMD_READ, "u"),
        Catch::Matchers::ContainsSubstring(tlm_unit::single_outstanding_message(false)));
}
