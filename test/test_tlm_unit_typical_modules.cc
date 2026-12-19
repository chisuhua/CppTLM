// test/test_tlm_unit_typical_modules.cc
// ADR-X.25 V25-11~V25-18 典型逻辑模块与端到端协同示例（参考实现：examples/tlm_unit_modules）
// 标签: [tlm_unit][typical-modules][x25-typical]
#include "../examples/tlm_unit_modules/tlm_unit_typical_modules.hh"

#include "core/event_queue.hh"
#include "core/module_factory.hh"
#include "core/tlm_unit.hh"
#include "core/tlm_unit_packet_port.hh"
#include "core/tlm_unit_packet_shell.hh"
#include "ext/txn_block_ext.hh"
#include "framework/transaction_tracker.hh"
#include "utils/json_includer.hh"

#include <catch2/catch_all.hpp>
#include <nlohmann/json.hpp>

using json = nlohmann::json;
using namespace tlm_unit_examples;

namespace {

class BankHostUnit : public TlmUnit {
public:
    explicit BankHostUnit(const std::string& n, EventQueue* eq) : TlmUnit(n, eq) {}
    std::string get_module_type() const override { return "BankHostUnit"; }
};

class PlainPeerUnit : public TlmUnit {
public:
    explicit PlainPeerUnit(const std::string& n, EventQueue* eq) : TlmUnit(n, eq) {
        in_ = std::make_unique<cpptlm::TlmUnitPacketPortTarget>(n + ".pkt_in", eq, this, n);
        getPortManager().mirrorExistingUpstreamPort("pkt_in", in_.get());
    }
    std::string get_module_type() const override { return "PlainPeerUnit"; }

private:
    std::unique_ptr<cpptlm::TlmUnitPacketPortTarget> in_;
};

void register_types() {
    static bool once = false;
    if (once) return;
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
    once = true;
}

}  // namespace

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
            json{{"name", "bank1"}, {"type", "BankHostUnit"},
                 {"modules", json::array({
                     json{{"name", "pt"}, {"type", "PassThroughUnit"}},
                     json{{"name", "mem"}, {"type", "MemoryUnit"}},
                 })},
                 {"connections", json::array({
                     json{{"src", "pt.pkt_out"}, {"dst", "mem.pkt_in"}},
                 })}},
            json{{"name", "bank2"}, {"type", "BankHostUnit"},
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
