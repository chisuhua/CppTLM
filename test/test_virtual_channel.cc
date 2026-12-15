// test/test_virtual_channel.cc
#include "catch_amalgamated.hpp"
#include "core/packet_pool.hh" // 添加PacketPool头文件
#include "core/virtual_channel.hh"
#include "mock_modules.hh"

TEST_CASE("VC destructor releases residual Packet* (F-17)", "[virtual][channel][f17]") {
    const size_t baseline = PacketPool::get().current_usage();
    {
        InputVC in(0, 4);
        in.enqueue(PacketPool::get().acquire());
        OutputVC out(0, 4);
        out.enqueue(PacketPool::get().acquire());
        REQUIRE(PacketPool::get().current_usage() == baseline + 2);
    }
    REQUIRE(PacketPool::get().current_usage() == baseline);
}

TEST_CASE("VirtualChannel Basic", "[virtual][channel]") {
    EventQueue eq;
    MockSim module("test_module", &eq);

    eq.run(5);

    REQUIRE(module.getName() == "test_module");
}

TEST_CASE("VirtualChannelTest InOrderPerVC_OutOfOrderAcrossVC", "[virtual][channel]") {
    EventQueue eq;
    MockProducer producer("producer", &eq);
    MockConsumer consumer("consumer", &eq);

    // 2 VC: [4, 4] buffers
    producer.getPortManager().addDownstreamPort(&producer, {4, 4}, {0, 1});
    consumer.getPortManager().addUpstreamPort(&consumer, {4, 4}, {0, 1});

    auto pp = std::make_unique<PortPair>(producer.getPortManager().getDownstreamPorts()[0],
                                         consumer.getPortManager().getUpstreamPorts()[0]);

    // 交错发送 VC0 和 VC1
    producer.sendPacket(0); // VC0
    producer.sendPacket(1); // VC1
    producer.sendPacket(0); // VC0
    producer.sendPacket(1); // VC1

    // 启动 tick 循环并运行事件队列
    producer.initiate_tick();
    consumer.initiate_tick();
    eq.run(10);

    // 验证同 VC 内保序
    REQUIRE(consumer.received_vcs.size() > 0); // 至少有一些包被接收
    // 不能保证跨 VC 顺序，但同 VC 必须有序
    int seq0 = -1, seq1 = -1;
    for (size_t i = 0; i < consumer.received_packets.size(); ++i) {
        Packet* pkt = consumer.received_packets[i];
        if (pkt->vc_id == 0) {
            REQUIRE((int)pkt->seq_num > seq0);
            seq0 = pkt->seq_num;
        } else if (pkt->vc_id == 1) {
            REQUIRE((int)pkt->seq_num > seq1);
            seq1 = pkt->seq_num;
        }
    }

    // 清理
    for (auto* pkt : consumer.received_packets) {
        PacketPool::get().release(pkt);
    }
}