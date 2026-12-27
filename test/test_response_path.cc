// test/test_response_path.cc
#include "catch_amalgamated.hpp"
#include "mock_modules.hh"

#include <cstring>
#include "bundles/cache_bundles_tlm.hh"
#include "core/event_queue.hh"
#include "tlm_legacy/memory_tlm.hh"

TEST_CASE("ResponsePathTest RequestReceivedByConsumer", "[response][path]") {
    EventQueue eq;
    MockProducer producer("producer", &eq);
    MockConsumer consumer("consumer", &eq);

    // 直接创建连接
    producer.getPortManager().addDownstreamPort(&producer, {4}, {0});
    consumer.getPortManager().addUpstreamPort(&consumer, {4}, {0});

    auto pp = std::make_unique<PortPair>(producer.getPortManager().getDownstreamPorts()[0],
                                         consumer.getPortManager().getUpstreamPorts()[0]);

    producer.sendPacket();
    eq.run(1);

    // UpstreamPort::tick() 从 VC 队列取出包并交付给 handleUpstreamRequest
    for (auto* port : consumer.getPortManager().getUpstreamPorts()) {
        port->tick();
    }

    REQUIRE(consumer.received_packets.size() == 1);
    REQUIRE(consumer.received_packets[0]->seq_num == 0);

    // 清理
    for (auto* pkt : consumer.received_packets) {
        PacketPool::get().release(pkt);
    }
}

// ============================================================================
// 真实模块对照（不使用 mock_modules.hh）：MemoryTLM 的 req_in → resp_out 响应链
// ============================================================================
TEST_CASE("ResponsePath RealModule MemoryTLM request→response", "[response][path][real]") {
    EventQueue eq;
    MemoryTLM mem("mem", &eq);

    bundles::CacheReqBundle req;
    req.txn_handle.write(42);
    req.address.write(0x1000);
    req.is_write.write(0);
    req.data.write(0);
    req.size.write(8);
    mem.req_in().consume();
    std::memcpy(&mem.req_in().data(), &req, sizeof(req));
    mem.req_in().set_valid(true);

    mem.tick();

    REQUIRE(mem.resp_out().valid());
    auto resp = mem.resp_out().data();
    REQUIRE(resp.txn_handle.read() == 42);
    REQUIRE(resp.error_code.read() == 0);
}