// test/test_fragment_mapper.cc
// FragmentMapper 单元测试：以 `TxnBlock`（唯一投影）为真值源
// 覆盖：单拍/多拍序列化、缺失身份哨兵、X.13 安全写入、辅助函数、round-trip
//
// ⚠️ 2026-12-02（ADR-X.20 D9）：RTL beat 字段名保持不变；TLM 侧身份改由
//    `TxnBlock` 提供（旧 `TransactionContextExt` 身份字段已退役）。
#include "core/packet_pool.hh"
#include "rtl/fragment_mapper.hh"
#include "tlm_legacy/tlm_stub.hh"
#include <catch2/catch_all.hpp>

using namespace cpptlm;
using namespace cpptlm::rtl;

namespace {

    void set_txn(tlm::tlm_generic_payload* p, uint64_t tid, uint64_t parent = 0,
                 uint8_t sibling_index = 0, uint8_t sibling_total = 1) {
        tlm_unit::TxnBlock block{};
        block.handle = tid;
        block.parent = parent;
        block.sibling_index = sibling_index;
        block.sibling_total = sibling_total;
        tlm_unit::replace_txn_block(*p, block);
    }

} // namespace

TEST_CASE("FragmentMapper: serialize single-beat (root) transaction", "[rtl][fragment]") {
    Packet* pkt = PacketPool::get().acquire();
    pkt->type = PKT_REQ;
    pkt->stream_id = 100;

    // 关键：acquire() 触发 reset() 会 delete[] data; data=nullptr; len=0
    // 必须先 set_data_length() 分配数据 buffer
    pkt->payload->set_data_length(sizeof(uint64_t));
    pkt->payload->set_address(0x1000);
    uint64_t data = 0xDEADBEEFCAFEBABEULL;
    std::memcpy(pkt->payload->get_data_ptr(), &data, sizeof(uint64_t));

    // 根事务：parent=0, sibling 0/1
    set_txn(pkt->payload, 100, 0, 0, 1);

    auto beat = FragmentMapper::serialize_req(pkt);

    REQUIRE(beat.tid == 100);
    REQUIRE(beat.parent_id == 0);
    REQUIRE(beat.fragment_id == 0);
    REQUIRE(beat.fragment_total == 1);
    REQUIRE(beat.first == true);
    REQUIRE(beat.last == true);
    REQUIRE(beat.addr == 0x1000);
    REQUIRE(beat.data == 0xDEADBEEFCAFEBABEULL);
    REQUIRE(beat.strb == 0xFF);

    PacketPool::get().release(pkt);
}

TEST_CASE("FragmentMapper: serialize multi-beat transaction (middle beat)", "[rtl][fragment]") {
    Packet* pkt = PacketPool::get().acquire();
    pkt->type = PKT_REQ;
    pkt->stream_id = 201;

    pkt->payload->set_data_length(sizeof(uint64_t));
    pkt->payload->set_address(0x2000);
    uint64_t data = 0x1122334455667788ULL;
    std::memcpy(pkt->payload->get_data_ptr(), &data, sizeof(uint64_t));

    // 分片事务：parent=200, 当前是 sibling 1/4
    set_txn(pkt->payload, 201, 200, 1, 4);

    auto beat = FragmentMapper::serialize_req(pkt);

    REQUIRE(beat.tid == 201);       // 每拍独立 tid
    REQUIRE(beat.parent_id == 200); // 共享 parent
    REQUIRE(beat.fragment_id == 1);
    REQUIRE(beat.fragment_total == 4);
    REQUIRE(beat.first == false); // 不是首拍
    REQUIRE(beat.last == false);  // 不是末拍
    REQUIRE(beat.addr == 0x2000);
    REQUIRE(beat.data == 0x1122334455667788ULL);

    PacketPool::get().release(pkt);
}

TEST_CASE("FragmentMapper: serialize without TxnBlock yields zero identity (no stream_id fallback)",
          "[rtl][fragment]") {
    Packet* pkt = PacketPool::get().acquire();
    pkt->type = PKT_REQ;
    pkt->stream_id = 42;
    pkt->payload->set_data_length(sizeof(uint64_t));
    pkt->payload->set_address(0x3000);
    // 注意：未创建 TxnBlock

    auto beat = FragmentMapper::serialize_req(pkt);

    REQUIRE(beat.tid == 0); // 已取消 stream_id 静默回退（ADR-X.20 A-22③）
    REQUIRE(beat.parent_id == 0);
    REQUIRE(beat.fragment_id == 0);
    REQUIRE(beat.fragment_total == 1);
    REQUIRE(beat.first == true);
    REQUIRE(beat.last == true);
    REQUIRE(beat.addr == 0x3000);

    PacketPool::get().release(pkt);
}

TEST_CASE("FragmentMapper: serialize first/last fragments correctly", "[rtl][fragment]") {
    SECTION("First fragment") {
        Packet* pkt = PacketPool::get().acquire();
        pkt->stream_id = 300;
        set_txn(pkt->payload, 300, 250, 0, 3);
        auto beat = FragmentMapper::serialize_req(pkt);
        REQUIRE(beat.first == true);
        REQUIRE(beat.last == false);
        PacketPool::get().release(pkt);
    }

    SECTION("Last fragment") {
        Packet* pkt = PacketPool::get().acquire();
        pkt->stream_id = 302;
        set_txn(pkt->payload, 302, 250, 2, 3);
        auto beat = FragmentMapper::serialize_req(pkt);
        REQUIRE(beat.first == false);
        REQUIRE(beat.last == true);
        PacketPool::get().release(pkt);
    }
}

TEST_CASE("FragmentMapper: serialize_beat_at overrides fragment_id", "[rtl][fragment]") {
    Packet* pkt = PacketPool::get().acquire();
    pkt->stream_id = 400;
    pkt->payload->set_data_length(sizeof(uint64_t));
    pkt->payload->set_address(0x4000);
    set_txn(pkt->payload, 400, 350, 2, 4); // 起始 sibling_index=2

    SECTION("Beat 0: override to first") {
        auto beat = FragmentMapper::serialize_beat_at(pkt, 0);
        REQUIRE(beat.fragment_id == 0);
        REQUIRE(beat.first == true);
        REQUIRE(beat.last == false);
        // tid/parent_id/total 保留自 TxnBlock
        REQUIRE(beat.tid == 400);
        REQUIRE(beat.parent_id == 350);
        REQUIRE(beat.fragment_total == 4);
    }

    SECTION("Beat 3: override to last") {
        auto beat = FragmentMapper::serialize_beat_at(pkt, 3);
        REQUIRE(beat.fragment_id == 3);
        REQUIRE(beat.first == false);
        REQUIRE(beat.last == true);
    }

    PacketPool::get().release(pkt);
}

TEST_CASE("FragmentMapper: write_resp creates TxnBlock with X.13 safety", "[rtl][fragment]") {
    Packet* resp = PacketPool::get().acquire();
    resp->type = PKT_RESP;
    resp->payload->set_data_length(sizeof(uint64_t)); // 分配 data buffer

    CacheRespBeatRTL beat;
    beat.tid = 500;
    beat.parent_id = 450;
    beat.fragment_id = 1;
    beat.fragment_total = 2;
    beat.data = 0xAABBCCDDEEFF0011ULL;
    beat.hit = true;
    beat.error_code = 0;
    beat.first = false;
    beat.last = false;

    FragmentMapper::write_resp(resp, beat);

    const tlm_unit::TxnBlock block = tlm_unit::get_txn_block(*resp->payload);
    REQUIRE(block.handle == 500);
    REQUIRE(block.parent == 450);
    REQUIRE(block.sibling_index == 1);
    REQUIRE(block.sibling_total == 2);

    // Packet 身份 helper 读同一投影（stream_id 不再承载身份）
    REQUIRE(resp->get_transaction_id() == 500);

    // payload 数据已写入
    uint64_t roundtrip = 0;
    std::memcpy(&roundtrip, resp->payload->get_data_ptr(), sizeof(uint64_t));
    REQUIRE(roundtrip == 0xAABBCCDDEEFF0011ULL);

    PacketPool::get().release(resp);
}

TEST_CASE("FragmentMapper: write_resp replaces old TxnBlock (X.13 safe)", "[rtl][fragment]") {
    Packet* resp = PacketPool::get().acquire();
    resp->type = PKT_RESP;
    resp->payload->set_data_length(sizeof(uint64_t)); // 分配 data buffer

    // 预存旧身份
    set_txn(resp->payload, 999, 0, 0, 1);

    // 新 beat 覆盖
    CacheRespBeatRTL new_beat;
    new_beat.tid = 600;
    new_beat.parent_id = 550;
    new_beat.fragment_id = 0;
    new_beat.fragment_total = 1;
    new_beat.data = 0x12345678ULL;
    new_beat.first = true;
    new_beat.last = true;

    FragmentMapper::write_resp(resp, new_beat);

    // 验证替换成功（不是累积）
    const tlm_unit::TxnBlock block = tlm_unit::get_txn_block(*resp->payload);
    REQUIRE(block.handle == 600);
    REQUIRE(block.parent == 550);
    REQUIRE(resp->get_transaction_id() == 600);

    PacketPool::get().release(resp);
}

TEST_CASE("FragmentMapper: beats_remaining computation", "[rtl][fragment]") {
    CacheReqBeatRTL beat;

    beat.fragment_id = 0;
    beat.fragment_total = 4;
    REQUIRE(FragmentMapper::beats_remaining(beat) == 3);

    beat.fragment_id = 1;
    beat.fragment_total = 4;
    REQUIRE(FragmentMapper::beats_remaining(beat) == 2);

    beat.fragment_id = 2;
    beat.fragment_total = 4;
    REQUIRE(FragmentMapper::beats_remaining(beat) == 1);

    beat.fragment_id = 3;
    beat.fragment_total = 4; // last
    REQUIRE(FragmentMapper::beats_remaining(beat) == 0);

    // 边界：fragment_total=0
    beat.fragment_total = 0;
    REQUIRE(FragmentMapper::beats_remaining(beat) == 0);
}

TEST_CASE("FragmentMapper: group_key uses parent when set", "[rtl][fragment]") {
    CacheReqBeatRTL beat;

    beat.tid = 201;
    beat.parent_id = 200;
    REQUIRE(FragmentMapper::group_key(beat) == 200);

    beat.parent_id = 0; // 根事务
    REQUIRE(FragmentMapper::group_key(beat) == 201);
}

TEST_CASE("FragmentMapper: is_single_beat detection", "[rtl][fragment]") {
    CacheReqBeatRTL beat;

    beat.fragment_total = 1;
    REQUIRE(FragmentMapper::is_single_beat(beat) == true);

    beat.fragment_total = 4;
    REQUIRE(FragmentMapper::is_single_beat(beat) == false);

    beat.fragment_total = 0; // 边界
    REQUIRE(FragmentMapper::is_single_beat(beat) == true);
}

TEST_CASE("FragmentMapper: serialize_req on null packet is safe", "[rtl][fragment]") {
    auto beat_null = FragmentMapper::serialize_req(nullptr);
    REQUIRE(beat_null.tid == 0);
    REQUIRE(beat_null.first == true);
    REQUIRE(beat_null.last == true);
}

TEST_CASE("FragmentMapper: write_resp on null packet is safe", "[rtl][fragment]") {
    CacheRespBeatRTL beat;
    beat.tid = 100;
    FragmentMapper::write_resp(nullptr, beat);
    REQUIRE(beat.tid == 100); // null packet 被忽略，beat 未被改写
}

TEST_CASE("FragmentMapper: serialize_req on packet with null payload is safe", "[rtl][fragment]") {
    Packet* pkt = PacketPool::get().acquire();
    pkt->type = PKT_REQ;
    pkt->stream_id = 555;
    auto* saved_payload = pkt->payload;
    pkt->payload = nullptr;
    auto beat = FragmentMapper::serialize_req(pkt);
    REQUIRE(beat.tid == 0);
    REQUIRE(beat.first == true);
    REQUIRE(beat.last == true);
    pkt->payload = saved_payload;
    PacketPool::get().release(pkt);
}

// =============================================================================
// Round-trip 测试
// =============================================================================

TEST_CASE("FragmentMapper: round-trip single-beat preserves all fields",
          "[rtl][fragment][roundtrip]") {
    Packet* req = PacketPool::get().acquire();
    req->type = PKT_REQ;
    req->stream_id = 700;
    req->payload->set_data_length(sizeof(uint64_t));
    req->payload->set_address(0xABCD);
    uint64_t original_data = 0x1122334455667788ULL;
    std::memcpy(req->payload->get_data_ptr(), &original_data, sizeof(uint64_t));
    set_txn(req->payload, 700, 0, 0, 1);

    auto req_beat = FragmentMapper::serialize_req(req);
    REQUIRE(req_beat.tid == 700);
    REQUIRE(req_beat.addr == 0xABCD);
    REQUIRE(req_beat.data == 0x1122334455667788ULL);
    REQUIRE(req_beat.first == true);
    REQUIRE(req_beat.last == true);

    Packet* resp = PacketPool::get().acquire();
    resp->type = PKT_RESP;
    resp->payload->set_data_length(sizeof(uint64_t));
    CacheRespBeatRTL resp_beat;
    resp_beat.tid = 700; // 同一 tid
    resp_beat.parent_id = 0;
    resp_beat.fragment_id = 0;
    resp_beat.fragment_total = 1;
    resp_beat.data = 0xDEADBEEF00000000ULL;
    resp_beat.hit = true;
    resp_beat.error_code = 0;
    resp_beat.first = true;
    resp_beat.last = true;
    FragmentMapper::write_resp(resp, resp_beat);

    REQUIRE(resp->get_transaction_id() == 700);
    const tlm_unit::TxnBlock block = tlm_unit::get_txn_block(*resp->payload);
    REQUIRE(block.handle == 700);
    REQUIRE(block.sibling_index == 0);
    REQUIRE(block.sibling_total == 1);
    uint64_t resp_data = 0;
    std::memcpy(&resp_data, resp->payload->get_data_ptr(), sizeof(uint64_t));
    REQUIRE(resp_data == 0xDEADBEEF00000000ULL);

    PacketPool::get().release(req);
    PacketPool::get().release(resp);
}

TEST_CASE("FragmentMapper: round-trip multi-beat preserves fragment metadata",
          "[rtl][fragment][roundtrip]") {
    // 多拍事务:tid 100, parent 50, 4 beats
    Packet* req = PacketPool::get().acquire();
    req->type = PKT_REQ;
    req->stream_id = 100;
    req->payload->set_data_length(sizeof(uint64_t));
    req->payload->set_address(0x100);
    uint64_t d = 0xCAFE;
    std::memcpy(req->payload->get_data_ptr(), &d, sizeof(uint64_t));
    set_txn(req->payload, 100, 50, 0, 4);

    // 序列化 4 个 beat
    std::vector<CacheReqBeatRTL> beats;
    for (uint8_t i = 0; i < 4; i++) {
        beats.push_back(FragmentMapper::serialize_beat_at(req, i));
    }

    for (uint8_t i = 0; i < 4; i++) {
        REQUIRE(beats[i].tid == 100);
        REQUIRE(beats[i].parent_id == 50);
        REQUIRE(beats[i].fragment_total == 4);
        REQUIRE(beats[i].fragment_id == i);
        REQUIRE(beats[i].first == (i == 0));
        REQUIRE(beats[i].last == (i == 3));
    }

    REQUIRE(FragmentMapper::group_key(beats[0]) == 50);
    REQUIRE(FragmentMapper::group_key(beats[3]) == 50);

    std::vector<Packet*> resp_pkts(4, nullptr);
    for (uint8_t i = 0; i < 4; i++) {
        resp_pkts[i] = PacketPool::get().acquire();
        resp_pkts[i]->type = PKT_RESP;
        resp_pkts[i]->payload->set_data_length(sizeof(uint64_t));

        CacheRespBeatRTL resp_beat;
        resp_beat.tid = beats[i].tid;
        resp_beat.parent_id = beats[i].parent_id;
        resp_beat.fragment_id = beats[i].fragment_id;
        resp_beat.fragment_total = beats[i].fragment_total;
        resp_beat.data = 0xBEEF0000ULL + i;
        resp_beat.hit = true;
        resp_beat.error_code = 0;
        resp_beat.first = beats[i].first;
        resp_beat.last = beats[i].last;

        FragmentMapper::write_resp(resp_pkts[i], resp_beat);

        const tlm_unit::TxnBlock block = tlm_unit::get_txn_block(*resp_pkts[i]->payload);
        REQUIRE(block.handle == 100);
        REQUIRE(block.parent == 50);
        REQUIRE(block.sibling_index == i);
        REQUIRE(block.sibling_total == 4);
        REQUIRE((block.sibling_index == 0) == (i == 0));
        REQUIRE((block.sibling_index + 1 >= block.sibling_total) == (i == 3));
        REQUIRE(resp_pkts[i]->get_transaction_id() == 100);
        REQUIRE((block.parent != 0 ? block.parent : block.handle) == 50);
    }

    for (auto* p : resp_pkts)
        PacketPool::get().release(p);
    PacketPool::get().release(req);
}

// =============================================================================
// 边界条件测试
// =============================================================================

TEST_CASE("FragmentMapper: serialize_req with partial data length (< 8 bytes)",
          "[rtl][fragment][edge]") {
    Packet* pkt = PacketPool::get().acquire();
    pkt->type = PKT_REQ;
    pkt->stream_id = 800;
    pkt->payload->set_data_length(3); // 只 3 字节
    pkt->payload->set_address(0x2000);
    uint8_t partial[3] = {0xAA, 0xBB, 0xCC};
    std::memcpy(pkt->payload->get_data_ptr(), partial, 3);
    set_txn(pkt->payload, 800, 0, 0, 1);

    auto beat = FragmentMapper::serialize_req(pkt);

    REQUIRE(beat.tid == 800);
    REQUIRE(beat.addr == 0x2000);
    REQUIRE((beat.data & 0xFFFFFF) == 0x00CCBBAAULL); // little-endian
    REQUIRE(beat.strb == 0xFF);

    PacketPool::get().release(pkt);
}

TEST_CASE("FragmentMapper: serialize_beat_at marks last when beat_index >= fragment_total-1",
          "[rtl][fragment][edge]") {
    Packet* pkt = PacketPool::get().acquire();
    pkt->type = PKT_REQ;
    pkt->stream_id = 900;
    pkt->payload->set_data_length(sizeof(uint64_t));
    pkt->payload->set_address(0x3000);
    set_txn(pkt->payload, 900, 800, 0, 4);

    auto beat = FragmentMapper::serialize_beat_at(pkt, 10);
    REQUIRE(beat.fragment_id == 10);
    REQUIRE(beat.fragment_total == 4);
    REQUIRE(beat.first == false);
    REQUIRE(beat.last == true);

    PacketPool::get().release(pkt);
}

TEST_CASE("FragmentMapper: write_resp with empty data length (no data buffer)",
          "[rtl][fragment][edge]") {
    Packet* resp = PacketPool::get().acquire();
    resp->type = PKT_RESP;
    // 不调用 set_data_length,保持 len=0
    CacheRespBeatRTL beat;
    beat.tid = 1000;
    beat.parent_id = 950;
    beat.fragment_id = 0;
    beat.fragment_total = 1;
    beat.data = 0;
    beat.hit = false;
    beat.error_code = 1;
    beat.first = true;
    beat.last = true;

    FragmentMapper::write_resp(resp, beat);

    const tlm_unit::TxnBlock block = tlm_unit::get_txn_block(*resp->payload);
    REQUIRE(block.handle == 1000);
    REQUIRE(block.parent == 950);
    REQUIRE(resp->get_transaction_id() == 1000);

    PacketPool::get().release(resp);
}
