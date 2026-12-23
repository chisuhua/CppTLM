// test/test_tlm_unit_typical_modules.cc
// ADR-X.25 V25-11~V25-18 典型逻辑模块与端到端协同示例（参考实现：examples/tlm_unit_modules）
// 标签: [tlm_unit][typical-modules][x25-typical]
#include "../examples/tlm_unit_modules/tlm_unit_typical_modules.hh"

#include "core/event_queue.hh"
#include "core/module_factory.hh"
#include "core/packet_pool.hh"
#include "core/tlm_unit.hh"
#include "core/tlm_unit_packet_port.hh"
#include "core/tlm_unit_packet_shell.hh"
#include "ext/txn_block_ext.hh"
#include "framework/transaction_tracker.hh"
#include "utils/json_includer.hh"

#include <catch2/catch_all.hpp>
#include <nlohmann/json.hpp>

#include <array>
#include <cstring>
#include <fstream>

using json = nlohmann::json;
using namespace tlm_unit_examples;

namespace {

    /// I5：非 inline 静态 registrar（匿名命名空间 ⇒ main 前注册；A-7 填满容量前可见）
    struct TypicalModulesTestPayloadTypeRegistrar {
        std::uint8_t id = payload_type_registry::instance().register_type(
            "tlm_unit.typical_modules.test.payload");
    };
    const TypicalModulesTestPayloadTypeRegistrar g_typical_modules_test_payload_type;

    class BankHostUnit : public TlmUnit {
    public:
        explicit BankHostUnit(const std::string& n, EventQueue* eq) : TlmUnit(n, eq) {
        }
        std::string get_module_type() const override {
            return "BankHostUnit";
        }
    };

    class PlainPeerUnit : public TlmUnit {
    public:
        explicit PlainPeerUnit(const std::string& n, EventQueue* eq) : TlmUnit(n, eq) {
            in_ = std::make_unique<cpptlm::TlmUnitPacketPortTarget>(n + ".pkt_in", eq, this, n);
            getPortManager().mirrorExistingUpstreamPort("pkt_in", in_.get());
        }
        std::string get_module_type() const override {
            return "PlainPeerUnit";
        }

        cpptlm::TlmUnitPacketPortTarget* inPort() {
            return in_.get();
        }

    private:
        std::unique_ptr<cpptlm::TlmUnitPacketPortTarget> in_;
    };

    /// 手动驱动请求的发起单元（逐字段断言用；不自动发请求）
    class ProbeRequesterUnit : public TlmUnit {
    public:
        explicit ProbeRequesterUnit(const std::string& n, EventQueue* eq) : TlmUnit(n, eq) {
            out_ = std::make_unique<cpptlm::TlmUnitPacketPortInitiator>(
                n + ".pkt_out", eq, this, n, cpptlm::TlmUnitPacketPortInitiator::CanonicalTag{});
            getPortManager().mirrorExistingDownstreamPort("pkt_out", out_.get());
        }
        std::string get_module_type() const override {
            return "ProbeRequesterUnit";
        }
        cpptlm::TlmUnitPacketPortInitiator* outPort() {
            return out_.get();
        }

    private:
        std::unique_ptr<cpptlm::TlmUnitPacketPortInitiator> out_;
    };

    Packet* make_req_packet(uint64_t handle, uint64_t addr, const std::array<uint8_t, 8>& data,
                            CmdType cmd) {
        Packet* p = PacketPool::get().acquire();
        p->type = PKT_REQ;
        p->cmd = cmd;
        p->payload->set_data_length(8);
        p->payload->set_address(addr);
        std::memcpy(p->payload->get_data_ptr(), data.data(), 8);
        tlm_unit::TxnBlock b{};
        b.handle = handle;
        b.sibling_total = 1;
        b.len = 8;
        tlm_unit::replace_txn_block(*p->payload, b);
        return p;
    }

    void register_types() {
        static bool once = false;
        if (once)
            return;
        ModuleFactory::registerModule<PassThroughUnit>("PassThroughUnit");
        ModuleFactory::registerModule<TransformUnit>("TransformUnit");
        ModuleFactory::registerModule<MemoryUnit>("MemoryUnit");
        ModuleFactory::registerModule<SplitterUnit>("SplitterUnit");
        ModuleFactory::registerModule<MergerUnit>("MergerUnit");
        ModuleFactory::registerModule<CrossbarUnit>("CrossbarUnit");
        ModuleFactory::registerModule<SpontaneousCounterUnit>("SpontaneousCounterUnit");
        ModuleFactory::registerModule<WriteThenReadUnit>("WriteThenReadUnit");
        ModuleFactory::registerModule<BankHostUnit>("BankHostUnit");
        ModuleFactory::registerModule<PlainPeerUnit>("PlainPeerUnit");
        ModuleFactory::registerModule<ProbeRequesterUnit>("ProbeRequesterUnit");
        once = true;
    }

} // namespace

TEST_CASE("ADR25-V25-11/16: L0 透传/变换 + 端到端最小读写链（发生→透传→内存接收）",
          "[tlm_unit][typical-modules][x25-typical]") {
    register_types();
    for (const char* pt_type : {"PassThroughUnit", "TransformUnit"}) {
        EventQueue eq;
        ModuleFactory factory(&eq);
        REQUIRE(factory.instantiateAll(json{
            {"modules", json::array({
                            json{{"name", "req"}, {"type", "WriteThenReadUnit"}},
                            json{{"name", "pt"}, {"type", pt_type}},
                            json{{"name", "mem"}, {"type", "MemoryUnit"}},
                        })},
            {"connections", json::array({
                                json{{"src", "req.pkt_out"}, {"dst", "pt.pkt_in"}},
                                json{{"src", "pt.pkt_out"}, {"dst", "mem.pkt_in"}},
                            })},
        }));
        auto* req = dynamic_cast<WriteThenReadUnit*>(factory.getInstance("req"));
        auto* pt = dynamic_cast<TlmUnit*>(factory.getInstance("pt"));
        auto* mem = dynamic_cast<MemoryUnit*>(factory.getInstance("mem"));
        REQUIRE(req != nullptr);
        REQUIRE(pt != nullptr);
        REQUIRE(mem != nullptr);
        for (int i = 0; i < 200 && !req->done(); ++i) {
            req->tick();
            pt->tick();
            mem->tick();
        }
        INFO("module=" << pt_type);
        REQUIRE(req->done());
        REQUIRE(req->ok());
    }
}

TEST_CASE("ADR25-V25-12: L1 分流/汇合模块（requester→merger→splitter→memory）",
          "[tlm_unit][typical-modules][x25-typical]") {
    register_types();
    EventQueue eq;
    ModuleFactory factory(&eq);
    REQUIRE(factory.instantiateAll(json{
        {"modules", json::array({
                        json{{"name", "req"}, {"type", "WriteThenReadUnit"}},
                        json{{"name", "mg"}, {"type", "MergerUnit"}},
                        json{{"name", "sp"}, {"type", "SplitterUnit"}},
                        json{{"name", "mem"}, {"type", "MemoryUnit"}},
                    })},
        {"connections", json::array({
                            json{{"src", "req.pkt_out"}, {"dst", "mg.pkt_in[0]"}},
                            json{{"src", "mg.pkt_out"}, {"dst", "sp.pkt_in"}},
                            json{{"src", "sp.pkt_out[0]"}, {"dst", "mem.pkt_in"}},
                        })},
    }));
    auto* req = dynamic_cast<WriteThenReadUnit*>(factory.getInstance("req"));
    auto* mg = dynamic_cast<MergerUnit*>(factory.getInstance("mg"));
    auto* sp = dynamic_cast<SplitterUnit*>(factory.getInstance("sp"));
    auto* mem = dynamic_cast<MemoryUnit*>(factory.getInstance("mem"));
    REQUIRE(req != nullptr);
    REQUIRE(mg != nullptr);
    REQUIRE(sp != nullptr);
    REQUIRE(mem != nullptr);
    for (int i = 0; i < 300 && !req->done(); ++i) {
        req->tick();
        mg->tick();
        sp->tick();
        mem->tick();
    }
    REQUIRE(req->done());
    REQUIRE(req->ok());
}

TEST_CASE("ADR25-V25-13/17: L2 仲裁/交叉开关 + 多入口并发读写拓扑",
          "[tlm_unit][typical-modules][x25-typical]") {
    register_types();
    EventQueue eq;
    ModuleFactory factory(&eq);
    REQUIRE(factory.instantiateAll(json{
        {"modules", json::array({
                        json{{"name", "req1"}, {"type", "WriteThenReadUnit"}},
                        json{{"name", "req2"}, {"type", "WriteThenReadUnit"}},
                        json{{"name", "xbar"}, {"type", "CrossbarUnit"}},
                        json{{"name", "mem0"}, {"type", "MemoryUnit"}},
                        json{{"name", "mem1"}, {"type", "MemoryUnit"}},
                    })},
        {"connections", json::array({
                            json{{"src", "req1.pkt_out"}, {"dst", "xbar.pkt_in[0]"}},
                            json{{"src", "req2.pkt_out"}, {"dst", "xbar.pkt_in[1]"}},
                            json{{"src", "xbar.pkt_out[0]"}, {"dst", "mem0.pkt_in"}},
                            json{{"src", "xbar.pkt_out[1]"}, {"dst", "mem1.pkt_in"}},
                        })},
    }));
    auto* r1 = dynamic_cast<WriteThenReadUnit*>(factory.getInstance("req1"));
    auto* r2 = dynamic_cast<WriteThenReadUnit*>(factory.getInstance("req2"));
    auto* xb = dynamic_cast<CrossbarUnit*>(factory.getInstance("xbar"));
    auto* m0 = dynamic_cast<MemoryUnit*>(factory.getInstance("mem0"));
    auto* m1 = dynamic_cast<MemoryUnit*>(factory.getInstance("mem1"));
    REQUIRE(r1 != nullptr);
    REQUIRE(r2 != nullptr);
    REQUIRE(xb != nullptr);
    REQUIRE(m0 != nullptr);
    REQUIRE(m1 != nullptr);
    for (int i = 0; i < 400 && !(r1->done() && r2->done()); ++i) {
        r1->tick();
        r2->tick();
        xb->tick();
        m0->tick();
        m1->tick();
    }
    REQUIRE(r1->done());
    REQUIRE(r2->done());
    REQUIRE(r1->ok());
    REQUIRE(r2->ok());
}

TEST_CASE("ADR25-V25-14: L2 有状态服务（tick 驱动自发事务 + 响应收口）",
          "[tlm_unit][typical-modules][x25-typical]") {
    register_types();
    auto& tracker = TransactionTracker::instance();
    const std::size_t base = tracker.ledger_size();
    EventQueue eq;
    ModuleFactory factory(&eq);
    REQUIRE(factory.instantiateAll(json{
        {"modules", json::array({
                        json{{"name", "sp"}, {"type", "SpontaneousCounterUnit"}},
                        json{{"name", "mem"}, {"type", "MemoryUnit"}},
                    })},
        {"connections", json::array({json{{"src", "sp.pkt_out"}, {"dst", "mem.pkt_in"}}})},
    }));
    auto* sp = dynamic_cast<SpontaneousCounterUnit*>(factory.getInstance("sp"));
    auto* mem = dynamic_cast<MemoryUnit*>(factory.getInstance("mem"));
    REQUIRE(sp != nullptr);
    REQUIRE(mem != nullptr);
    for (int i = 0; i < 300 && sp->completed() < 3; ++i) {
        sp->tick();
        mem->tick();
    }
    REQUIRE(sp->completed() == 3);
    REQUIRE(tracker.ledger_size() == base);
}

TEST_CASE("ADR25-V25-15/18: L3 层次化多 bank（含嵌套 pass-through+memory）端到端",
          "[tlm_unit][typical-modules][x25-typical]") {
    register_types();
    EventQueue eq;
    ModuleFactory factory(&eq);
    REQUIRE(factory.instantiateAll(json{
        {"modules", json::array({
                        json{{"name", "req1"}, {"type", "WriteThenReadUnit"}},
                        json{{"name", "req2"}, {"type", "WriteThenReadUnit"}},
                        json{{"name", "bank1"},
                             {"type", "BankHostUnit"},
                             {"modules", json::array({
                                             json{{"name", "pt"}, {"type", "PassThroughUnit"}},
                                             json{{"name", "mem"}, {"type", "MemoryUnit"}},
                                         })},
                             {"connections", json::array({
                                                 json{{"src", "pt.pkt_out"}, {"dst", "mem.pkt_in"}},
                                             })}},
                        json{{"name", "bank2"},
                             {"type", "BankHostUnit"},
                             {"modules", json::array({
                                             json{{"name", "pt"}, {"type", "PassThroughUnit"}},
                                             json{{"name", "mem"}, {"type", "MemoryUnit"}},
                                         })},
                             {"connections", json::array({
                                                 json{{"src", "pt.pkt_out"}, {"dst", "mem.pkt_in"}},
                                             })}},
                    })},
        {"connections", json::array({
                            json{{"src", "req1.pkt_out"}, {"dst", "bank1.pt.pkt_in"}},
                            json{{"src", "req2.pkt_out"}, {"dst", "bank2.pt.pkt_in"}},
                        })},
    }));
    auto* r1 = dynamic_cast<WriteThenReadUnit*>(factory.getInstance("req1"));
    auto* r2 = dynamic_cast<WriteThenReadUnit*>(factory.getInstance("req2"));
    auto* b1 = dynamic_cast<BankHostUnit*>(factory.getInstance("bank1"));
    auto* b2 = dynamic_cast<BankHostUnit*>(factory.getInstance("bank2"));
    REQUIRE(r1 != nullptr);
    REQUIRE(r2 != nullptr);
    REQUIRE(b1 != nullptr);
    REQUIRE(b2 != nullptr);
    for (int i = 0; i < 600 && !(r1->done() && r2->done()); ++i) {
        r1->tick();
        r2->tick();
        b1->tick();
        b2->tick();
    }
    REQUIRE(r1->done());
    REQUIRE(r2->done());
    REQUIRE(r1->ok());
    REQUIRE(r2->ok());
}

TEST_CASE("ADR25-V25-17: 多入口并发读写 + 延迟响应乱序（crossbar 按 handle 回正确来源）",
          "[tlm_unit][typical-modules][x25-typical]") {
    register_types();
    auto& tracker = TransactionTracker::instance();
    const std::size_t txn_base = tracker.ledger_size();
    const std::size_t pool_base = PacketPool::get().current_usage();
    EventQueue eq;
    ModuleFactory factory(&eq);
    REQUIRE(factory.instantiateAll(json{
        {"modules", json::array({
                        json{{"name", "req1"}, {"type", "WriteThenReadUnit"}},
                        json{{"name", "req2"}, {"type", "WriteThenReadUnit"}},
                        json{{"name", "xbar"}, {"type", "CrossbarUnit"}},
                        json{{"name", "mem0"}, {"type", "MemoryUnit"}},
                        json{{"name", "mem1"}, {"type", "MemoryUnit"}},
                    })},
        {"connections", json::array({
                            json{{"src", "req1.pkt_out"}, {"dst", "xbar.pkt_in[0]"}},
                            json{{"src", "req2.pkt_out"}, {"dst", "xbar.pkt_in[1]"}},
                            json{{"src", "xbar.pkt_out[0]"}, {"dst", "mem0.pkt_in"}},
                            json{{"src", "xbar.pkt_out[1]"}, {"dst", "mem1.pkt_in"}},
                        })},
    }));
    auto* r1 = dynamic_cast<WriteThenReadUnit*>(factory.getInstance("req1"));
    auto* r2 = dynamic_cast<WriteThenReadUnit*>(factory.getInstance("req2"));
    auto* xb = dynamic_cast<CrossbarUnit*>(factory.getInstance("xbar"));
    auto* m0 = dynamic_cast<MemoryUnit*>(factory.getInstance("mem0"));
    auto* m1 = dynamic_cast<MemoryUnit*>(factory.getInstance("mem1"));
    REQUIRE(r1 != nullptr);
    REQUIRE(r2 != nullptr);
    REQUIRE(xb != nullptr);
    REQUIRE(m0 != nullptr);
    REQUIRE(m1 != nullptr);
    r1->set_target(0x40, 0x11); // even -> mem0 (slow)
    r2->set_target(0x41, 0x22); // odd  -> mem1 (fast)
    m0->set_response_delay(3);
    m1->set_response_delay(0);
    for (int i = 0; i < 800 && !(r1->done() && r2->done()); ++i) {
        r1->tick();
        r2->tick();
        xb->tick();
        m0->tick();
        m1->tick();
    }
    REQUIRE(r1->done());
    REQUIRE(r2->done());
    REQUIRE(r1->ok());
    REQUIRE(r2->ok());
    REQUIRE(tracker.ledger_size() == txn_base);
    REQUIRE(PacketPool::get().current_usage() == pool_base);
}

TEST_CASE("ADR25-V25-16: 同 tick 调用栈立即回响应（重入投递）",
          "[tlm_unit][typical-modules][x25-typical]") {
    register_types();
    EventQueue eq;
    ModuleFactory factory(&eq);
    REQUIRE(factory.instantiateAll(json{
        {"modules", json::array({
                        json{{"name", "req"}, {"type", "WriteThenReadUnit"}},
                        json{{"name", "mem"}, {"type", "MemoryUnit"}},
                    })},
        {"connections", json::array({
                            json{{"src", "req.pkt_out"}, {"dst", "mem.pkt_in"}},
                        })},
    }));
    auto* req = dynamic_cast<WriteThenReadUnit*>(factory.getInstance("req"));
    auto* mem = dynamic_cast<MemoryUnit*>(factory.getInstance("mem"));
    REQUIRE(req != nullptr);
    REQUIRE(mem != nullptr);
    req->tick(); // 发出写请求（入 mem 端口队列）
    REQUIRE_FALSE(req->outPort()->hasResponse());
    mem->tick(); // 同 tick 调用栈内处理并回响应（同步投递到 req 端口入向队列）
    REQUIRE(req->outPort()->hasResponse());
    for (int i = 0; i < 100 && !req->done(); ++i) {
        req->tick();
        mem->tick();
    }
    REQUIRE(req->done());
    REQUIRE(req->ok());
}

TEST_CASE("ADR25-V25-12: Merger 同 handle 在途冲突 fail-loud",
          "[tlm_unit][typical-modules][x25-typical]") {
    register_types();
    const std::size_t pool_base = PacketPool::get().current_usage();
    EventQueue eq;
    ModuleFactory factory(&eq);
    REQUIRE(factory.instantiateAll(json{
        {"modules", json::array({
                        json{{"name", "mg"}, {"type", "MergerUnit"}},
                        json{{"name", "peer"}, {"type", "PlainPeerUnit"}},
                    })},
        {"connections", json::array({
                            json{{"src", "mg.pkt_out"}, {"dst", "peer.pkt_in"}},
                        })},
    }));
    auto* mg = dynamic_cast<MergerUnit*>(factory.getInstance("mg"));
    auto* peer = dynamic_cast<PlainPeerUnit*>(factory.getInstance("peer"));
    REQUIRE(mg != nullptr);
    REQUIRE(peer != nullptr);
    auto make_req = [](uint64_t handle) {
        Packet* p = PacketPool::get().acquire();
        p->type = PKT_REQ;
        p->cmd = CMD_READ;
        p->payload->set_data_length(8);
        tlm_unit::TxnBlock b{};
        b.handle = handle;
        b.sibling_total = 1;
        tlm_unit::replace_txn_block(*p->payload, b);
        return p;
    };
    mg->inPort0()->recvReq(make_req(7001));
    mg->inPort1()->recvReq(make_req(7001));
    REQUIRE_THROWS_AS(mg->tick(), TlmUnitBoundaryError);
    while (peer->inPort()->hasRequest()) {
        Packet* p = peer->inPort()->drainRequest();
        if (p)
            PacketPool::get().release(p);
    }
    REQUIRE(PacketPool::get().current_usage() == pool_base);
}

TEST_CASE("ADR25-V25-18: 层次化多 bank（蓝图 bank + 同类 inline bank + 递归别名 + 独立 do_reset）",
          "[tlm_unit][typical-modules][x25-typical]") {
    register_types();
    const std::string bp_path = "/tmp/opencode/x25_bank_bp.json";
    {
        std::ofstream f(bp_path);
        f << json{
                 {"modules", json::array({
                     json{{"name", "pt"}, {"type", "PassThroughUnit"}},
                     json{{"name", "mem"}, {"type", "MemoryUnit"}},
                 })},
                 {"connections", json::array({
                     json{{"src", "pt.pkt_out"}, {"dst", "mem.pkt_in"}},
                 })},
             }
                 .dump();
    }
    auto& tracker = TransactionTracker::instance();
    const std::size_t txn_base = tracker.ledger_size();
    EventQueue eq;
    ModuleFactory factory(&eq);
    auto bank_cfg = [&](const char* name, const char* ext, bool use_bp) -> json {
        json m{{"name", name},
               {"type", "BankHostUnit"},
               {"outputs", json::array({json{{"internal", "pt.pkt_in"}, {"external", ext}}})}};
        if (use_bp) {
            m["params"] = json{{"template", bp_path}};
        } else {
            m["modules"] = json::array({
                json{{"name", "pt"}, {"type", "PassThroughUnit"}},
                json{{"name", "mem"}, {"type", "MemoryUnit"}},
            });
            m["connections"] = json::array({
                json{{"src", "pt.pkt_out"}, {"dst", "mem.pkt_in"}},
            });
        }
        return m;
    };
    REQUIRE(factory.instantiateAll(json{
        {"modules", json::array({
                        json{{"name", "req1"}, {"type", "WriteThenReadUnit"}},
                        json{{"name", "req2"}, {"type", "WriteThenReadUnit"}},
                        bank_cfg("bank1", "IN1", true),
                        bank_cfg("bank2", "IN2", false),
                    })},
        {"connections", json::array({
                            json{{"src", "req1.pkt_out"}, {"dst", "bank1.IN1"}},
                            json{{"src", "req2.pkt_out"}, {"dst", "bank2.IN2"}},
                        })},
    }));
    auto* r1 = dynamic_cast<WriteThenReadUnit*>(factory.getInstance("req1"));
    auto* r2 = dynamic_cast<WriteThenReadUnit*>(factory.getInstance("req2"));
    auto* b1 = dynamic_cast<BankHostUnit*>(factory.getInstance("bank1"));
    auto* b2 = dynamic_cast<BankHostUnit*>(factory.getInstance("bank2"));
    REQUIRE(r1 != nullptr);
    REQUIRE(r2 != nullptr);
    REQUIRE(b1 != nullptr);
    REQUIRE(b2 != nullptr);
    r1->set_target(0x40, 0xAA);
    r2->set_target(0x41, 0xBB);
    for (int i = 0; i < 600 && !(r1->done() && r2->done()); ++i) {
        r1->tick();
        r2->tick();
        b1->tick();
        b2->tick();
    }
    REQUIRE(r1->done());
    REQUIRE(r2->done());
    REQUIRE(r1->ok());
    REQUIRE(r2->ok());

    // 每 bank 独立 do_reset：bank1 复位清其本地表，bank2 在途条目不受影响
    auto* mem1 = dynamic_cast<TlmUnit*>(b1->getInternalInstance("mem"));
    auto* mem2 = dynamic_cast<TlmUnit*>(b2->getInternalInstance("mem"));
    REQUIRE(mem1 != nullptr);
    REQUIRE(mem2 != nullptr);
    const uint64_t h1 = mem1->beginSelfTxn(g_typical_modules_test_payload_type.id, 8, nullptr, 0);
    const uint64_t h2 = mem2->beginSelfTxn(g_typical_modules_test_payload_type.id, 8, nullptr, 0);
    b1->reset(ResetConfig(/*hier=*/true));
    REQUIRE(mem1->localTxnCount() == 0);
    REQUIRE(mem2->hasActiveLocalTxn(h2));
    tracker.remove(h1);
    mem2->completeRootTxn(h2);
    REQUIRE(tracker.ledger_size() == txn_base);
}

TEST_CASE("ADR25-V25-11: PassThrough 透传 / Transform address += 0x10 逐字段",
          "[tlm_unit][typical-modules][x25-typical]") {
    register_types();
    for (const char* pt_type : {"PassThroughUnit", "TransformUnit"}) {
        EventQueue eq;
        ModuleFactory factory(&eq);
        REQUIRE(factory.instantiateAll(json{
            {"modules", json::array({
                            json{{"name", "req"}, {"type", "ProbeRequesterUnit"}},
                            json{{"name", "pt"}, {"type", pt_type}},
                            json{{"name", "peer"}, {"type", "PlainPeerUnit"}},
                        })},
            {"connections", json::array({
                                json{{"src", "req.pkt_out"}, {"dst", "pt.pkt_in"}},
                                json{{"src", "pt.pkt_out"}, {"dst", "peer.pkt_in"}},
                            })},
        }));
        auto* req = dynamic_cast<ProbeRequesterUnit*>(factory.getInstance("req"));
        auto* pt = dynamic_cast<TlmUnit*>(factory.getInstance("pt"));
        auto* peer = dynamic_cast<PlainPeerUnit*>(factory.getInstance("peer"));
        REQUIRE(req != nullptr);
        REQUIRE(pt != nullptr);
        REQUIRE(peer != nullptr);

        const std::size_t pool_base = PacketPool::get().current_usage();
        const std::array<uint8_t, 8> wdata{0x10, 0x21, 0x32, 0x43, 0x54, 0x65, 0x76, 0x87};
        req->outPort()->send(make_req_packet(9001, 0x40, wdata, CMD_WRITE));
        pt->tick();
        REQUIRE(peer->inPort()->hasRequest());
        Packet* got = peer->inPort()->drainRequest();
        REQUIRE(got != nullptr);
        REQUIRE(got->type == PKT_REQ);
        REQUIRE(got->cmd == CMD_WRITE);
        const uint64_t expected_addr = std::string(pt_type) == "TransformUnit" ? 0x50ULL : 0x40ULL;
        REQUIRE(got->payload->get_address() == expected_addr);
        REQUIRE(got->payload->get_data_length() == 8);
        REQUIRE(std::memcmp(got->payload->get_data_ptr(), wdata.data(), 8) == 0);
        const tlm_unit::TxnBlock gb = tlm_unit::get_txn_block(*got->payload);
        REQUIRE(gb.handle == 9001);

        // 反向：响应经 pt 原路回 req，字段不被篡改
        peer->inPort()->send(make_response_packet(gb, CMD_WRITE, wdata.data(), 8));
        PacketPool::get().release(got);
        pt->tick();
        REQUIRE(req->outPort()->hasResponse());
        Packet* back = req->outPort()->drainResponse();
        REQUIRE(back != nullptr);
        REQUIRE(back->type == PKT_RESP);
        REQUIRE(back->cmd == CMD_WRITE);
        REQUIRE(tlm_unit::get_txn_block(*back->payload).handle == 9001);
        REQUIRE(back->payload->get_data_length() == 8);
        REQUIRE(std::memcmp(back->payload->get_data_ptr(), wdata.data(), 8) == 0);
        PacketPool::get().release(back);
        REQUIRE(PacketPool::get().current_usage() == pool_base);
    }
}

TEST_CASE("ADR25-V25-11: MemoryUnit 写存/读回逐字节 + 未写地址返回零",
          "[tlm_unit][typical-modules][x25-typical]") {
    register_types();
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
    REQUIRE(req != nullptr);
    REQUIRE(mem != nullptr);

    const std::size_t pool_base = PacketPool::get().current_usage();
    const std::array<uint8_t, 8> wdata{0x01, 0x02, 0x03, 0x04, 0x05, 0x06, 0x07, 0x08};
    const std::array<uint8_t, 8> zeros{};

    // 写
    req->outPort()->send(make_req_packet(9401, 0x40, wdata, CMD_WRITE));
    mem->tick();
    REQUIRE(req->outPort()->hasResponse());
    Packet* wr = req->outPort()->drainResponse();
    REQUIRE(wr != nullptr);
    REQUIRE(wr->type == PKT_RESP);
    REQUIRE(wr->cmd == CMD_WRITE);
    REQUIRE(tlm_unit::get_txn_block(*wr->payload).handle == 9401);
    REQUIRE(wr->payload->get_data_length() == 8);
    REQUIRE(std::memcmp(wr->payload->get_data_ptr(), wdata.data(), 8) == 0);
    PacketPool::get().release(wr);

    // 读回同一地址
    req->outPort()->send(make_req_packet(9402, 0x40, zeros, CMD_READ));
    mem->tick();
    REQUIRE(req->outPort()->hasResponse());
    Packet* rd = req->outPort()->drainResponse();
    REQUIRE(rd != nullptr);
    REQUIRE(rd->type == PKT_RESP);
    REQUIRE(rd->cmd == CMD_READ);
    REQUIRE(tlm_unit::get_txn_block(*rd->payload).handle == 9402);
    REQUIRE(rd->payload->get_data_length() == 8);
    REQUIRE(std::memcmp(rd->payload->get_data_ptr(), wdata.data(), 8) == 0);
    PacketPool::get().release(rd);

    // 未写地址读回全零（无串地址）
    req->outPort()->send(make_req_packet(9403, 0x48, zeros, CMD_READ));
    mem->tick();
    REQUIRE(req->outPort()->hasResponse());
    Packet* rz = req->outPort()->drainResponse();
    REQUIRE(rz != nullptr);
    REQUIRE(tlm_unit::get_txn_block(*rz->payload).handle == 9403);
    REQUIRE(rz->payload->get_data_length() == 8);
    REQUIRE(std::memcmp(rz->payload->get_data_ptr(), zeros.data(), 8) == 0);
    PacketPool::get().release(rz);

    REQUIRE(PacketPool::get().current_usage() == pool_base);
}

TEST_CASE("ADR25-V25-12: Splitter 按 address bit0 分流 + 多路响应无串扰",
          "[tlm_unit][typical-modules][x25-typical]") {
    register_types();
    EventQueue eq;
    ModuleFactory factory(&eq);
    REQUIRE(factory.instantiateAll(json{
        {"modules", json::array({
                        json{{"name", "req"}, {"type", "ProbeRequesterUnit"}},
                        json{{"name", "sp"}, {"type", "SplitterUnit"}},
                        json{{"name", "p0"}, {"type", "PlainPeerUnit"}},
                        json{{"name", "p1"}, {"type", "PlainPeerUnit"}},
                    })},
        {"connections", json::array({
                            json{{"src", "req.pkt_out"}, {"dst", "sp.pkt_in"}},
                            json{{"src", "sp.pkt_out[0]"}, {"dst", "p0.pkt_in"}},
                            json{{"src", "sp.pkt_out[1]"}, {"dst", "p1.pkt_in"}},
                        })},
    }));
    auto* req = dynamic_cast<ProbeRequesterUnit*>(factory.getInstance("req"));
    auto* sp = dynamic_cast<SplitterUnit*>(factory.getInstance("sp"));
    auto* p0 = dynamic_cast<PlainPeerUnit*>(factory.getInstance("p0"));
    auto* p1 = dynamic_cast<PlainPeerUnit*>(factory.getInstance("p1"));
    REQUIRE(req != nullptr);
    REQUIRE(sp != nullptr);
    REQUIRE(p0 != nullptr);
    REQUIRE(p1 != nullptr);

    const std::size_t pool_base = PacketPool::get().current_usage();
    const std::array<uint8_t, 8> dEven{0xA1, 0xA2, 0xA3, 0xA4, 0xA5, 0xA6, 0xA7, 0xA8};
    const std::array<uint8_t, 8> dOdd{0xB1, 0xB2, 0xB3, 0xB4, 0xB5, 0xB6, 0xB7, 0xB8};
    const std::array<uint8_t, 8> rEven{0xC1, 0xC2, 0xC3, 0xC4, 0xC5, 0xC6, 0xC7, 0xC8};
    const std::array<uint8_t, 8> rOdd{0xD1, 0xD2, 0xD3, 0xD4, 0xD5, 0xD6, 0xD7, 0xD8};

    req->outPort()->send(make_req_packet(9101, 0x40, dEven, CMD_WRITE));
    req->outPort()->send(make_req_packet(9102, 0x41, dOdd, CMD_WRITE));
    sp->tick();

    REQUIRE(p0->inPort()->hasRequest());
    REQUIRE(p1->inPort()->hasRequest());
    Packet* got0 = p0->inPort()->drainRequest();
    Packet* got1 = p1->inPort()->drainRequest();
    REQUIRE(got0 != nullptr);
    REQUIRE(got1 != nullptr);
    REQUIRE(got0->payload->get_address() == 0x40);
    REQUIRE(tlm_unit::get_txn_block(*got0->payload).handle == 9101);
    REQUIRE(got1->payload->get_address() == 0x41);
    REQUIRE(tlm_unit::get_txn_block(*got1->payload).handle == 9102);
    REQUIRE_FALSE(p0->inPort()->hasRequest());
    REQUIRE_FALSE(p1->inPort()->hasRequest());

    // 逆序回响应：p1 先回（handle 9102），p0 后回（handle 9101）
    p1->inPort()->send(
        make_response_packet(tlm_unit::get_txn_block(*got1->payload), CMD_WRITE, rOdd.data(), 8));
    p0->inPort()->send(
        make_response_packet(tlm_unit::get_txn_block(*got0->payload), CMD_WRITE, rEven.data(), 8));
    PacketPool::get().release(got0);
    PacketPool::get().release(got1);
    sp->tick();

    uint64_t seen_a = 0;
    uint64_t seen_b = 0;
    std::array<uint8_t, 8> rsp_a{};
    std::array<uint8_t, 8> rsp_b{};
    while (req->outPort()->hasResponse()) {
        Packet* r = req->outPort()->drainResponse();
        REQUIRE(r->type == PKT_RESP);
        const uint64_t h = tlm_unit::get_txn_block(*r->payload).handle;
        std::array<uint8_t, 8> d{};
        std::memcpy(d.data(), r->payload->get_data_ptr(), 8);
        if (h == 9101) {
            seen_a = h;
            rsp_a = d;
        } else if (h == 9102) {
            seen_b = h;
            rsp_b = d;
        }
        PacketPool::get().release(r);
    }
    REQUIRE(seen_a == 9101);
    REQUIRE(seen_b == 9102);
    REQUIRE(rsp_a == rEven);
    REQUIRE(rsp_b == rOdd);
    REQUIRE(PacketPool::get().current_usage() == pool_base);
}

TEST_CASE("ADR25-V25-12: Merger 按 handle 回正确来源 + 汇合回程无串扰",
          "[tlm_unit][typical-modules][x25-typical]") {
    register_types();
    EventQueue eq;
    ModuleFactory factory(&eq);
    REQUIRE(factory.instantiateAll(json{
        {"modules", json::array({
                        json{{"name", "r0"}, {"type", "ProbeRequesterUnit"}},
                        json{{"name", "r1"}, {"type", "ProbeRequesterUnit"}},
                        json{{"name", "mg"}, {"type", "MergerUnit"}},
                        json{{"name", "sink"}, {"type", "PlainPeerUnit"}},
                    })},
        {"connections", json::array({
                            json{{"src", "r0.pkt_out"}, {"dst", "mg.pkt_in[0]"}},
                            json{{"src", "r1.pkt_out"}, {"dst", "mg.pkt_in[1]"}},
                            json{{"src", "mg.pkt_out"}, {"dst", "sink.pkt_in"}},
                        })},
    }));
    auto* r0 = dynamic_cast<ProbeRequesterUnit*>(factory.getInstance("r0"));
    auto* r1 = dynamic_cast<ProbeRequesterUnit*>(factory.getInstance("r1"));
    auto* mg = dynamic_cast<MergerUnit*>(factory.getInstance("mg"));
    auto* sink = dynamic_cast<PlainPeerUnit*>(factory.getInstance("sink"));
    REQUIRE(r0 != nullptr);
    REQUIRE(r1 != nullptr);
    REQUIRE(mg != nullptr);
    REQUIRE(sink != nullptr);

    const std::size_t pool_base = PacketPool::get().current_usage();
    const std::array<uint8_t, 8> d0{0x11, 0x12, 0x13, 0x14, 0x15, 0x16, 0x17, 0x18};
    const std::array<uint8_t, 8> d1{0x21, 0x22, 0x23, 0x24, 0x25, 0x26, 0x27, 0x28};
    const std::array<uint8_t, 8> rsp0{0x31, 0x32, 0x33, 0x34, 0x35, 0x36, 0x37, 0x38};
    const std::array<uint8_t, 8> rsp1{0x41, 0x42, 0x43, 0x44, 0x45, 0x46, 0x47, 0x48};

    r0->outPort()->send(make_req_packet(9201, 0x10, d0, CMD_WRITE));
    r1->outPort()->send(make_req_packet(9202, 0x21, d1, CMD_WRITE));
    mg->tick();

    REQUIRE(sink->inPort()->hasRequest());
    Packet* s0 = sink->inPort()->drainRequest();
    Packet* s1 = sink->inPort()->drainRequest();
    REQUIRE(s0 != nullptr);
    REQUIRE(s1 != nullptr);
    REQUIRE_FALSE(sink->inPort()->hasRequest());
    REQUIRE(tlm_unit::get_txn_block(*s0->payload).handle == 9201);
    REQUIRE(tlm_unit::get_txn_block(*s1->payload).handle == 9202);
    REQUIRE(s0->payload->get_address() == 0x10);
    REQUIRE(s1->payload->get_address() == 0x21);

    // 逆序回响应：9202 先回，9201 后回
    sink->inPort()->send(
        make_response_packet(tlm_unit::get_txn_block(*s1->payload), CMD_WRITE, rsp1.data(), 8));
    sink->inPort()->send(
        make_response_packet(tlm_unit::get_txn_block(*s0->payload), CMD_WRITE, rsp0.data(), 8));
    PacketPool::get().release(s0);
    PacketPool::get().release(s1);
    mg->tick();

    REQUIRE(r0->outPort()->hasResponse());
    REQUIRE(r1->outPort()->hasResponse());
    Packet* b0 = r0->outPort()->drainResponse();
    REQUIRE(b0 != nullptr);
    REQUIRE(b0->type == PKT_RESP);
    REQUIRE(tlm_unit::get_txn_block(*b0->payload).handle == 9201);
    std::array<uint8_t, 8> bd0{};
    std::memcpy(bd0.data(), b0->payload->get_data_ptr(), 8);
    REQUIRE(bd0 == rsp0);
    PacketPool::get().release(b0);

    Packet* b1 = r1->outPort()->drainResponse();
    REQUIRE(b1 != nullptr);
    REQUIRE(b1->type == PKT_RESP);
    REQUIRE(tlm_unit::get_txn_block(*b1->payload).handle == 9202);
    std::array<uint8_t, 8> bd1{};
    std::memcpy(bd1.data(), b1->payload->get_data_ptr(), 8);
    REQUIRE(bd1 == rsp1);
    PacketPool::get().release(b1);

    REQUIRE_FALSE(r0->outPort()->hasResponse());
    REQUIRE_FALSE(r1->outPort()->hasResponse());
    REQUIRE(PacketPool::get().current_usage() == pool_base);
}

TEST_CASE("ADR25-V25-13: Crossbar 按 address 路由 + 按 handle 回正确上游",
          "[tlm_unit][typical-modules][x25-typical]") {
    register_types();
    EventQueue eq;
    ModuleFactory factory(&eq);
    REQUIRE(factory.instantiateAll(json{
        {"modules", json::array({
                        json{{"name", "r0"}, {"type", "ProbeRequesterUnit"}},
                        json{{"name", "r1"}, {"type", "ProbeRequesterUnit"}},
                        json{{"name", "xb"}, {"type", "CrossbarUnit"}},
                        json{{"name", "p0"}, {"type", "PlainPeerUnit"}},
                        json{{"name", "p1"}, {"type", "PlainPeerUnit"}},
                    })},
        {"connections", json::array({
                            json{{"src", "r0.pkt_out"}, {"dst", "xb.pkt_in[0]"}},
                            json{{"src", "r1.pkt_out"}, {"dst", "xb.pkt_in[1]"}},
                            json{{"src", "xb.pkt_out[0]"}, {"dst", "p0.pkt_in"}},
                            json{{"src", "xb.pkt_out[1]"}, {"dst", "p1.pkt_in"}},
                        })},
    }));
    auto* r0 = dynamic_cast<ProbeRequesterUnit*>(factory.getInstance("r0"));
    auto* r1 = dynamic_cast<ProbeRequesterUnit*>(factory.getInstance("r1"));
    auto* xb = dynamic_cast<CrossbarUnit*>(factory.getInstance("xb"));
    auto* p0 = dynamic_cast<PlainPeerUnit*>(factory.getInstance("p0"));
    auto* p1 = dynamic_cast<PlainPeerUnit*>(factory.getInstance("p1"));
    REQUIRE(r0 != nullptr);
    REQUIRE(r1 != nullptr);
    REQUIRE(xb != nullptr);
    REQUIRE(p0 != nullptr);
    REQUIRE(p1 != nullptr);

    const std::size_t pool_base = PacketPool::get().current_usage();
    const std::array<uint8_t, 8> d0{0x01, 0x11, 0x21, 0x31, 0x41, 0x51, 0x61, 0x71};
    const std::array<uint8_t, 8> d1{0x02, 0x12, 0x22, 0x32, 0x42, 0x52, 0x62, 0x72};
    const std::array<uint8_t, 8> rsp0{0x0A, 0x1A, 0x2A, 0x3A, 0x4A, 0x5A, 0x6A, 0x7A};
    const std::array<uint8_t, 8> rsp1{0x0B, 0x1B, 0x2B, 0x3B, 0x4B, 0x5B, 0x6B, 0x7B};

    // 交叉路由：r0 发奇数地址（→ p1），r1 发偶数地址（→ p0）
    r0->outPort()->send(make_req_packet(9301, 0x41, d0, CMD_WRITE));
    r1->outPort()->send(make_req_packet(9302, 0x40, d1, CMD_WRITE));
    xb->tick();

    REQUIRE(p0->inPort()->hasRequest());
    REQUIRE(p1->inPort()->hasRequest());
    Packet* got_p0 = p0->inPort()->drainRequest();
    Packet* got_p1 = p1->inPort()->drainRequest();
    REQUIRE(got_p0 != nullptr);
    REQUIRE(got_p1 != nullptr);
    REQUIRE(tlm_unit::get_txn_block(*got_p0->payload).handle == 9302);
    REQUIRE(got_p0->payload->get_address() == 0x40);
    REQUIRE(tlm_unit::get_txn_block(*got_p1->payload).handle == 9301);
    REQUIRE(got_p1->payload->get_address() == 0x41);
    REQUIRE_FALSE(p0->inPort()->hasRequest());
    REQUIRE_FALSE(p1->inPort()->hasRequest());

    p0->inPort()->send(
        make_response_packet(tlm_unit::get_txn_block(*got_p0->payload), CMD_WRITE, rsp0.data(), 8));
    p1->inPort()->send(
        make_response_packet(tlm_unit::get_txn_block(*got_p1->payload), CMD_WRITE, rsp1.data(), 8));
    PacketPool::get().release(got_p0);
    PacketPool::get().release(got_p1);
    xb->tick();

    REQUIRE(r0->outPort()->hasResponse());
    REQUIRE(r1->outPort()->hasResponse());
    Packet* b0 = r0->outPort()->drainResponse();
    REQUIRE(b0 != nullptr);
    REQUIRE(tlm_unit::get_txn_block(*b0->payload).handle == 9301);
    std::array<uint8_t, 8> bd0{};
    std::memcpy(bd0.data(), b0->payload->get_data_ptr(), 8);
    REQUIRE(bd0 == rsp1);
    PacketPool::get().release(b0);

    Packet* b1 = r1->outPort()->drainResponse();
    REQUIRE(b1 != nullptr);
    REQUIRE(tlm_unit::get_txn_block(*b1->payload).handle == 9302);
    std::array<uint8_t, 8> bd1{};
    std::memcpy(bd1.data(), b1->payload->get_data_ptr(), 8);
    REQUIRE(bd1 == rsp0);
    PacketPool::get().release(b1);

    REQUIRE_FALSE(r0->outPort()->hasResponse());
    REQUIRE_FALSE(r1->outPort()->hasResponse());
    REQUIRE(PacketPool::get().current_usage() == pool_base);
}


// ───────────────────────────────────────────────────────────────────────────
// C1 cpptlm-tlm-unit-reset：参考模块 do_reset（reset=初始态 / hier=false fail-loud /
// 在途账本清理 / WriteThenRead 阶段守卫 / route_ 清空）
// ───────────────────────────────────────────────────────────────────────────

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
    REQUIRE(req != nullptr);
    REQUIRE(mem != nullptr);
    mem->set_response_delay(5);
    const std::array<uint8_t, 8> d{1, 2, 3, 4, 5, 6, 7, 8};
    req->outPort()->send(make_req_packet(9501, 0x40, d, CMD_WRITE));
    mem->tick();
    REQUIRE_FALSE(req->outPort()->hasResponse());
    mem->reset(ResetConfig(/*hier=*/true));
    REQUIRE(PacketPool::get().current_usage() == pool_base);
    for (int i = 0; i < 10; ++i)
        mem->tick();
    REQUIRE_FALSE(req->outPort()->hasResponse());
}

TEST_CASE("RESET-04c: 参考模块 hier=false reset ⇒ TlmUnitBoundaryError",
          "[tlm_unit][typical-modules][x25-reset]") {
    register_types();
    EventQueue eq;
    MemoryUnit mem("mem", &eq);
    REQUIRE_THROWS_AS(mem.reset(ResetConfig(/*hier=*/false)), TlmUnitBoundaryError);
}

TEST_CASE("RESET-04b: WriteThenReadUnit 在途 reset → 账本/池回基线",
          "[tlm_unit][typical-modules][x25-reset]") {
    register_types();
    auto& tracker = TransactionTracker::instance();
    const std::size_t txn_base = tracker.ledger_size();
    const std::size_t pool_base = PacketPool::get().current_usage();
    EventQueue eq;
    ModuleFactory factory(&eq);
    REQUIRE(factory.instantiateAll(json{
        {"modules", json::array({
                        json{{"name", "req"}, {"type", "WriteThenReadUnit"}},
                        json{{"name", "mem"}, {"type", "MemoryUnit"}},
                    })},
        {"connections", json::array({
                            json{{"src", "req.pkt_out"}, {"dst", "mem.pkt_in"}},
                        })},
    }));
    auto* req = dynamic_cast<WriteThenReadUnit*>(factory.getInstance("req"));
    auto* mem = dynamic_cast<MemoryUnit*>(factory.getInstance("mem"));
    REQUIRE(req != nullptr);
    REQUIRE(mem != nullptr);
    mem->set_response_delay(5);
    req->tick(); // SendWrite -> 发写请求（handle 入账本 + 本地表）
    REQUIRE(tracker.ledger_size() == txn_base + 1);
    REQUIRE(req->localTxnCount() == 1);
    req->reset(ResetConfig(/*hier=*/true));
    REQUIRE(tracker.ledger_size() == txn_base);
    REQUIRE(req->localTxnCount() == 0);
    REQUIRE_FALSE(req->done());
    mem->reset(ResetConfig(/*hier=*/true));
    REQUIRE(PacketPool::get().current_usage() == pool_base);
}

TEST_CASE("RESET-04d: WriteThenReadUnit 旧响应不误推阶段（阶段守卫）",
          "[tlm_unit][typical-modules][x25-reset]") {
    register_types();
    auto& tracker = TransactionTracker::instance();
    const std::size_t txn_base = tracker.ledger_size();
    const std::size_t pool_base = PacketPool::get().current_usage();
    EventQueue eq;
    ModuleFactory factory(&eq);
    REQUIRE(factory.instantiateAll(json{
        {"modules", json::array({
                        json{{"name", "req"}, {"type", "WriteThenReadUnit"}},
                        json{{"name", "peer"}, {"type", "PlainPeerUnit"}},
                    })},
        {"connections", json::array({
                            json{{"src", "req.pkt_out"}, {"dst", "peer.pkt_in"}},
                        })},
    }));
    auto* req = dynamic_cast<WriteThenReadUnit*>(factory.getInstance("req"));
    auto* peer = dynamic_cast<PlainPeerUnit*>(factory.getInstance("peer"));
    REQUIRE(req != nullptr);
    REQUIRE(peer != nullptr);
    req->tick(); // 发写请求 -> peer.pkt_in 队列
    REQUIRE(peer->inPort()->hasRequest());
    Packet* old_req = peer->inPort()->drainRequest();
    REQUIRE(old_req != nullptr);
    const auto old_block = tlm_unit::get_txn_block(*old_req->payload);
    PacketPool::get().release(old_req);
    Packet* old_rsp = make_response_packet(old_block, CMD_WRITE, nullptr, 0);
    req->reset(ResetConfig(/*hier=*/true));
    REQUIRE(tracker.ledger_size() == txn_base);
    peer->inPort()->send(old_rsp); // 旧 handle 响应进入 req.out_ 入向队列
    req->tick();                   // stage SendWrite -> 发新写请求（新 handle）
    REQUIRE(peer->inPort()->hasRequest());
    Packet* new_req = peer->inPort()->drainRequest();
    REQUIRE(new_req != nullptr);
    const auto new_block = tlm_unit::get_txn_block(*new_req->payload);
    REQUIRE(new_block.handle != old_block.handle);
    req->tick(); // WaitWriteResp：先消费旧响应 -> 守卫不推进阶段
    REQUIRE(req->localTxnCount() == 1);
    REQUIRE(req->hasActiveLocalTxn(new_block.handle));
    REQUIRE_FALSE(req->done());
    req->reset(ResetConfig(/*hier=*/true));
    REQUIRE(tracker.ledger_size() == txn_base);
    PacketPool::get().release(new_req);
    peer->inPort()->clearPending();
    REQUIRE(PacketPool::get().current_usage() == pool_base);
}

TEST_CASE("RESET-04e: Merger/Crossbar route_ 随 reset 清空（同 handle 复用不冲突）",
          "[tlm_unit][typical-modules][x25-reset]") {
    register_types();
    for (const char* kind : {"MergerUnit", "CrossbarUnit"}) {
        const std::size_t pool_base = PacketPool::get().current_usage();
        const std::string sw_out =
            (std::string(kind) == "MergerUnit") ? "sw.pkt_out" : "sw.pkt_out[0]";
        EventQueue eq;
        ModuleFactory factory(&eq);
        REQUIRE(factory.instantiateAll(json{
            {"modules", json::array({
                            json{{"name", "req"}, {"type", "ProbeRequesterUnit"}},
                            json{{"name", "sw"}, {"type", kind}},
                            json{{"name", "peer"}, {"type", "PlainPeerUnit"}},
                        })},
            {"connections", json::array({
                                json{{"src", "req.pkt_out"}, {"dst", "sw.pkt_in[0]"}},
                                json{{"src", sw_out}, {"dst", "peer.pkt_in"}},
                            })},
        }));
        auto* req = dynamic_cast<ProbeRequesterUnit*>(factory.getInstance("req"));
        auto* sw = dynamic_cast<TlmUnit*>(factory.getInstance("sw"));
        auto* peer = dynamic_cast<PlainPeerUnit*>(factory.getInstance("peer"));
        REQUIRE(req != nullptr);
        REQUIRE(sw != nullptr);
        REQUIRE(peer != nullptr);
        const std::array<uint8_t, 8> d{7, 7, 7, 7, 7, 7, 7, 7};
        req->outPort()->send(make_req_packet(9601, 0x10, d, CMD_READ));
        sw->tick();
        if (peer->inPort()->hasRequest()) {
            Packet* p = peer->inPort()->drainRequest();
            PacketPool::get().release(p);
        }
        sw->reset(ResetConfig(/*hier=*/true));
        req->outPort()->send(make_req_packet(9601, 0x10, d, CMD_READ));
        sw->tick(); // route_ 若未清空 ⇒ 抛同 handle 冲突
        REQUIRE(peer->inPort()->hasRequest());
        Packet* p2 = peer->inPort()->drainRequest();
        REQUIRE(p2 != nullptr);
        PacketPool::get().release(p2);
        sw->reset(ResetConfig(/*hier=*/true));
        REQUIRE(PacketPool::get().current_usage() == pool_base);
    }
}

TEST_CASE("RESET-04f: SpontaneousCounterUnit 在途 reset → 计数/账本回基线与二次 reset 幂等",
          "[tlm_unit][typical-modules][x25-reset]") {
    register_types();
    auto& tracker = TransactionTracker::instance();
    const std::size_t txn_base = tracker.ledger_size();
    const std::size_t pool_base = PacketPool::get().current_usage();
    EventQueue eq;
    ModuleFactory factory(&eq);
    REQUIRE(factory.instantiateAll(json{
        {"modules", json::array({
                        json{{"name", "sp"}, {"type", "SpontaneousCounterUnit"}},
                        json{{"name", "peer"}, {"type", "PlainPeerUnit"}},
                    })},
        {"connections", json::array({
                            json{{"src", "sp.pkt_out"}, {"dst", "peer.pkt_in"}},
                        })},
    }));
    auto* sp = dynamic_cast<SpontaneousCounterUnit*>(factory.getInstance("sp"));
    auto* peer = dynamic_cast<PlainPeerUnit*>(factory.getInstance("peer"));
    REQUIRE(sp != nullptr);
    REQUIRE(peer != nullptr);
    sp->set_limit(2);
    sp->tick();
    sp->tick();
    REQUIRE(tracker.ledger_size() == txn_base + 2);
    REQUIRE(sp->localTxnCount() == 2);
    sp->reset(ResetConfig(/*hier=*/true));
    REQUIRE(tracker.ledger_size() == txn_base);
    REQUIRE(sp->localTxnCount() == 0);
    REQUIRE(sp->completed() == 0);
    // 二次 reset 幂等
    sp->reset(ResetConfig(/*hier=*/true));
    REQUIRE(tracker.ledger_size() == txn_base);
    REQUIRE(sp->localTxnCount() == 0);
    // issued_ 复位后可再次自发（新 handle 入账本）
    sp->tick();
    REQUIRE(tracker.ledger_size() == txn_base + 1);
    REQUIRE(peer->inPort()->hasRequest());
    // 收尾
    sp->reset(ResetConfig(/*hier=*/true));
    peer->inPort()->clearPending();
    REQUIRE(tracker.ledger_size() == txn_base);
    REQUIRE(PacketPool::get().current_usage() == pool_base);
}

// ────────────────────────────────────────────────────────────────────────────
// 2026-12-23 · 迁移自 PoC 测试面（change cpptlm-tlm-unit-retire-poc）
//   3 单元链 8 字段身份逐字段不变 + 端到端读写与单链路每笔只分配一次句柄
// ────────────────────────────────────────────────────────────────────────────

TEST_CASE("ADR25-V25-11/16: 3 单元链 8 字段身份逐字段不变（迁移自 PoC P-1.4~P-1.8）",
          "[tlm_unit][typical-modules][x25-typical]") {
    register_types();
    EventQueue eq;
    ModuleFactory factory(&eq);
    REQUIRE(factory.instantiateAll(json{
        {"modules", json::array({
                        json{{"name", "req"}, {"type", "ProbeRequesterUnit"}},
                        json{{"name", "pt"}, {"type", "PassThroughUnit"}},
                        json{{"name", "peer"}, {"type", "PlainPeerUnit"}},
                    })},
        {"connections", json::array({
                            json{{"src", "req.pkt_out"}, {"dst", "pt.pkt_in"}},
                            json{{"src", "pt.pkt_out"}, {"dst", "peer.pkt_in"}},
                        })},
    }));
    auto* req = dynamic_cast<ProbeRequesterUnit*>(factory.getInstance("req"));
    auto* pt = dynamic_cast<TlmUnit*>(factory.getInstance("pt"));
    auto* peer = dynamic_cast<PlainPeerUnit*>(factory.getInstance("peer"));
    REQUIRE(req != nullptr);
    REQUIRE(pt != nullptr);
    REQUIRE(peer != nullptr);

    auto& tracker = TransactionTracker::instance();
    const std::size_t pool_base = PacketPool::get().current_usage();

    // 8 字段取可区分的合法值（parent 非 0、sibling 2 选 1、REASSEMBLE、注册 type_id、len=8）
    tlm_unit::TxnBlock b{};
    b.handle = tracker.allocate_handle();
    b.parent = tracker.allocate_handle();
    b.sibling_index = 1;
    b.sibling_total = 2;
    b.completion = static_cast<uint8_t>(tlm_unit::Completion::REASSEMBLE);
    b.type_id = g_typical_modules_test_payload_type.id;
    b.len = 8;
    b.flags = 0;

    Packet* p = PacketPool::get().acquire();
    p->type = PKT_REQ;
    p->cmd = CMD_WRITE;
    p->payload->set_data_length(8);
    p->payload->set_address(0x40);
    const std::array<uint8_t, 8> wdata{0x11, 0x22, 0x33, 0x44, 0x55, 0x66, 0x77, 0x88};
    std::memcpy(p->payload->get_data_ptr(), wdata.data(), 8);
    tlm_unit::replace_txn_block(*p->payload, b);

    req->outPort()->send(p); // 消费原包（出向副本）
    pt->tick();
    REQUIRE(peer->inPort()->hasRequest());
    Packet* got = peer->inPort()->drainRequest();
    REQUIRE(got != nullptr);
    const tlm_unit::TxnBlock gb = tlm_unit::get_txn_block(*got->payload);
    REQUIRE(gb.handle == b.handle);
    REQUIRE(gb.parent == b.parent);
    REQUIRE(gb.sibling_index == b.sibling_index);
    REQUIRE(gb.sibling_total == b.sibling_total);
    REQUIRE(gb.completion == b.completion);
    REQUIRE(gb.type_id == b.type_id);
    REQUIRE(gb.len == b.len);
    REQUIRE(gb.flags == b.flags);
    REQUIRE(got->cmd == CMD_WRITE);
    REQUIRE(got->payload->get_address() == 0x40);
    REQUIRE(std::memcmp(got->payload->get_data_ptr(), wdata.data(), 8) == 0);

    PacketPool::get().release(got);
    REQUIRE(PacketPool::get().current_usage() == pool_base);
}

TEST_CASE("ADR25-V25-11/16: 端到端读写 + 每笔事务只分配一次句柄（迁移自 PoC AC-X18-V5）",
          "[tlm_unit][typical-modules][x25-typical]") {
    register_types();
    auto& tracker = TransactionTracker::instance();
    const uint64_t wm = tracker.next_issued();

    EventQueue eq;
    ModuleFactory factory(&eq);
    REQUIRE(factory.instantiateAll(json{
        {"modules", json::array({
                        json{{"name", "req"}, {"type", "WriteThenReadUnit"}},
                        json{{"name", "pt"}, {"type", "PassThroughUnit"}},
                        json{{"name", "mem"}, {"type", "MemoryUnit"}},
                    })},
        {"connections", json::array({
                            json{{"src", "req.pkt_out"}, {"dst", "pt.pkt_in"}},
                            json{{"src", "pt.pkt_out"}, {"dst", "mem.pkt_in"}},
                        })},
    }));
    auto* req = dynamic_cast<WriteThenReadUnit*>(factory.getInstance("req"));
    auto* pt = dynamic_cast<TlmUnit*>(factory.getInstance("pt"));
    auto* mem = dynamic_cast<MemoryUnit*>(factory.getInstance("mem"));
    REQUIRE(req != nullptr);
    REQUIRE(pt != nullptr);
    REQUIRE(mem != nullptr);

    for (int i = 0; i < 200 && !req->done(); ++i) {
        req->tick();
        pt->tick();
        mem->tick();
    }
    REQUIRE(req->done());
    REQUIRE(req->ok());

    // 单链路每笔事务只分配一次句柄（写 + 读 = 2 次 allocate_handle；中间单元不另行分配）
    REQUIRE(tracker.next_issued() - wm == 2);
}
