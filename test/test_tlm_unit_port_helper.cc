// test/test_tlm_unit_port_helper.cc
// cpptlm-tlm-unit-port-helper 的可机判判据（PORT-HELPER-01 ~ 03）
//
// 关联 change: cpptlm-tlm-unit-port-helper
// 关联决策:   docs/adr/ADR-X.25-tlm-unit-general-infrastructure.md（D25-2）
//
// 作者: CppTLM Team
// 日期: 2026-12-21
#include <catch2/catch_all.hpp>

#include "../examples/tlm_unit_modules/tlm_unit_typical_modules.hh"

#include "core/event_queue.hh"
#include "core/module_factory.hh"
#include "core/tlm_unit.hh"
#include "core/tlm_unit_packet_port.hh"
#include "core/tlm_unit_packet_shell.hh"

#include <nlohmann/json.hpp>

#include <unistd.h>
#include <cstdio>
#include <cstdlib>
#include <fstream>
#include <functional>
#include <iterator>
#include <memory>
#include <string>
#include <vector>

using json = nlohmann::json;
using namespace cpptlm;

namespace {

    /// 三重载探针：target 1 参 / initiator 1 参 canonical / initiator 2 参 legacy Response
    class HelperProbeUnit : public TlmUnit {
    public:
        explicit HelperProbeUnit(const std::string& n, EventQueue* eq) : TlmUnit(n, eq) {
            in_ = declarePacketTargetPort("pkt_in");
            out_ = declarePacketInitiatorPort("pkt_out");
            rsp_ = declarePacketInitiatorPort("rsp_out", cpptlm::PacketDirection::Response);
        }
        std::string get_module_type() const override {
            return "HelperProbeUnit";
        }
        cpptlm::TlmUnitPacketPortTarget* inPort() {
            return in_.get();
        }
        cpptlm::TlmUnitPacketPortInitiator* outPort() {
            return out_.get();
        }
        cpptlm::TlmUnitPacketPortInitiator* rspPort() {
            return rsp_.get();
        }

    private:
        std::unique_ptr<cpptlm::TlmUnitPacketPortTarget> in_;
        std::unique_ptr<cpptlm::TlmUnitPacketPortInitiator> out_;
        std::unique_ptr<cpptlm::TlmUnitPacketPortInitiator> rsp_;
    };

    /// 纯数字标签探针：declare 期不抛；错误保持在 JSON 连接解析期
    class NumericDeclUnit : public TlmUnit {
    public:
        explicit NumericDeclUnit(const std::string& n, EventQueue* eq) : TlmUnit(n, eq) {
            in_ = declarePacketTargetPort("42");
            out_ = declarePacketInitiatorPort("7");
        }
        std::string get_module_type() const override {
            return "NumericDeclUnit";
        }

    private:
        std::unique_ptr<cpptlm::TlmUnitPacketPortTarget> in_;
        std::unique_ptr<cpptlm::TlmUnitPacketPortInitiator> out_;
    };

    /// 空 TlmUnit：直接调用 helper 测标签校验/异常安全
    class BareUnit : public TlmUnit {
    public:
        explicit BareUnit(const std::string& n, EventQueue* eq) : TlmUnit(n, eq) {
        }
        std::string get_module_type() const override {
            return "BareUnit";
        }
    };

    bool g_registered = false;
    void ensure_registered() {
        if (g_registered)
            return;
        ModuleFactory::registerModule<HelperProbeUnit>("HelperProbeUnit");
        ModuleFactory::registerModule<NumericDeclUnit>("NumericDeclUnit");
        g_registered = true;
    }

    std::string capture_stderr(const std::function<void()>& fn) {
        std::fflush(stderr);
        const int saved = dup(fileno(stderr));
        std::string tmpl = "/tmp/opencode/phXXXXXX";
        std::vector<char> buf(tmpl.begin(), tmpl.end());
        buf.push_back('\0');
        const int fd = mkstemp(buf.data());
        dup2(fd, fileno(stderr));
        fn();
        std::fflush(stderr);
        dup2(saved, fileno(stderr));
        close(saved);
        close(fd);
        std::ifstream in(buf.data());
        std::string text((std::istreambuf_iterator<char>(in)), std::istreambuf_iterator<char>());
        std::remove(buf.data());
        return text;
    }

    struct RunResult {
        bool ok = false;
        std::string stderr_text;
    };

    RunResult run_factory(const json& cfg) {
        ensure_registered();
        RunResult r;
        EventQueue eq;
        r.stderr_text = capture_stderr([&] {
            ModuleFactory factory(&eq);
            r.ok = factory.instantiateAll(cfg);
        });
        return r;
    }

} // namespace

TEST_CASE("PORT-HELPER-01: 三重载创建 / 模式无二义 / JSON 可连接",
          "[tlm_unit][port-helper][x25-port-helper]") {
    ensure_registered();
    EventQueue eq;
    HelperProbeUnit u("u", &eq);
    REQUIRE(u.inPort() != nullptr);
    REQUIRE(u.outPort() != nullptr);
    REQUIRE(u.rspPort() != nullptr);
    REQUIRE(u.getPortManager().getUpstreamPort("pkt_in") == u.inPort());
    REQUIRE(u.getPortManager().getDownstreamPort("pkt_out") == u.outPort());
    REQUIRE(u.getPortManager().getDownstreamPort("rsp_out") == u.rspPort());

    REQUIRE(u.inPort()->getName() == "u.pkt_in");
    REQUIRE(u.outPort()->getName() == "u.pkt_out");
    REQUIRE(u.rspPort()->getName() == "u.rsp_out");

    REQUIRE(u.outPort()->mode() == cpptlm::PortDeclMode::Canonical);
    REQUIRE_FALSE(u.outPort()->direction().has_value());
    REQUIRE(u.rspPort()->mode() == cpptlm::PortDeclMode::Legacy);
    REQUIRE(u.rspPort()->direction() == cpptlm::PacketDirection::Response);
    REQUIRE(u.logicEdges().empty());

    auto r = run_factory(json{
        {"modules", json::array({
                        json{{"name", "u"}, {"type", "HelperProbeUnit"}},
                        json{{"name", "v"}, {"type", "HelperProbeUnit"}},
                        json{{"name", "w"}, {"type", "HelperProbeUnit"}},
                    })},
        {"connections", json::array({
                            json{{"src", "u.pkt_out"}, {"dst", "v.pkt_in"}},
                            json{{"src", "u.rsp_out"}, {"dst", "w.pkt_in"}},
                        })},
    });
    INFO("stderr: " << r.stderr_text);
    REQUIRE(r.ok);
}

TEST_CASE("PORT-HELPER-02: 标签校验 / 异常安全无残留 / 纯数字时机",
          "[tlm_unit][port-helper][x25-port-helper]") {
    ensure_registered();
    EventQueue eq;
    BareUnit u("u", &eq);

    REQUIRE_THROWS_AS(u.declarePacketTargetPort(""), TlmUnitBoundaryError);
    REQUIRE_THROWS_AS(u.declarePacketInitiatorPort(""), TlmUnitBoundaryError);
    REQUIRE_THROWS_AS(u.declarePacketInitiatorPort("", cpptlm::PacketDirection::Request),
                      TlmUnitBoundaryError);
    REQUIRE(u.getPortManager().getUpstreamPort("") == nullptr);
    REQUIRE(u.getPortManager().getDownstreamPort("") == nullptr);

    auto in1 = u.declarePacketTargetPort("pkt_in");
    REQUIRE_THROWS_WITH(
        u.declarePacketTargetPort("pkt_in"),
        Catch::Matchers::ContainsSubstring("duplicate mirror upstream port label: pkt_in"));
    REQUIRE(u.getPortManager().getUpstreamPort("pkt_in") == in1.get());

    auto out1 = u.declarePacketInitiatorPort("pkt_out");
    REQUIRE_THROWS_WITH(
        u.declarePacketInitiatorPort("pkt_out"),
        Catch::Matchers::ContainsSubstring("duplicate mirror downstream port label: pkt_out"));
    REQUIRE(u.getPortManager().getDownstreamPort("pkt_out") == out1.get());

    REQUIRE_THROWS_WITH(
        u.declarePacketTargetPort("bad.label"),
        Catch::Matchers::ContainsSubstring("port label must not contain '.': bad.label"));
    REQUIRE_THROWS_WITH(
        u.declarePacketInitiatorPort("bad.out"),
        Catch::Matchers::ContainsSubstring("port label must not contain '.': bad.out"));
    REQUIRE(u.getPortManager().getUpstreamPort("bad.label") == nullptr);
    REQUIRE(u.getPortManager().getDownstreamPort("bad.out") == nullptr);

    auto in2 = u.declarePacketTargetPort("pkt_in2");
    auto out2 = u.declarePacketInitiatorPort("pkt_out2");
    REQUIRE(u.getPortManager().getUpstreamPort("pkt_in2") == in2.get());
    REQUIRE(u.getPortManager().getDownstreamPort("pkt_out2") == out2.get());

    REQUIRE_NOTHROW(NumericDeclUnit("num", &eq));
    auto r = run_factory(json{
        {"modules", json::array({
                        json{{"name", "num"}, {"type", "NumericDeclUnit"}},
                        json{{"name", "v"}, {"type", "HelperProbeUnit"}},
                    })},
        {"connections", json::array({
                            json{{"src", "v.pkt_out"}, {"dst", "num.42"}},
                        })},
    });
    INFO("stderr: " << r.stderr_text);
    REQUIRE_FALSE(r.ok);
    REQUIRE_THAT(r.stderr_text, Catch::Matchers::ContainsSubstring("纯数字"));
}

TEST_CASE("PORT-HELPER-03: 壳/参考模块迁移后模式与标签不变",
          "[tlm_unit][port-helper][x25-port-helper]") {
    EventQueue eq;
    auto canonical_ports = [](TlmUnit& u, const std::vector<std::string>& labels) {
        for (const auto& label : labels) {
            auto* ini = dynamic_cast<cpptlm::TlmUnitPacketPortInitiator*>(
                u.getPortManager().getDownstreamPort(label));
            INFO("label: " << label);
            REQUIRE(ini != nullptr);
            REQUIRE(ini->mode() == cpptlm::PortDeclMode::Canonical);
            REQUIRE_FALSE(ini->direction().has_value());
        }
    };
    {
        TlmUnitPacketShell shell("sh", &eq);
        REQUIRE(shell.getPortManager().getUpstreamPort("req_in") == shell.externalRequestIn());
        auto* rsp = dynamic_cast<cpptlm::TlmUnitPacketPortInitiator*>(
            shell.getPortManager().getDownstreamPort("rsp_out"));
        REQUIRE(rsp != nullptr);
        REQUIRE(rsp == shell.externalResponseOut());
        REQUIRE(rsp->mode() == cpptlm::PortDeclMode::Legacy);
        REQUIRE(rsp->direction() == cpptlm::PacketDirection::Response);
    }
    {
        tlm_unit_examples::PassThroughUnit u("pt", &eq);
        REQUIRE(dynamic_cast<cpptlm::TlmUnitPacketPortTarget*>(
                    u.getPortManager().getUpstreamPort("pkt_in")) != nullptr);
        canonical_ports(u, {"pkt_out"});
        REQUIRE(u.logicEdges().size() == 1);
    }
    {
        tlm_unit_examples::TransformUnit u("tf", &eq);
        canonical_ports(u, {"pkt_out"});
    }
    {
        tlm_unit_examples::MemoryUnit u("mem", &eq);
        REQUIRE(dynamic_cast<cpptlm::TlmUnitPacketPortTarget*>(
                    u.getPortManager().getUpstreamPort("pkt_in")) != nullptr);
    }
    {
        tlm_unit_examples::SplitterUnit u("sp", &eq);
        canonical_ports(u, {"pkt_out[0]", "pkt_out[1]"});
    }
    {
        tlm_unit_examples::MergerUnit u("mg", &eq);
        REQUIRE(dynamic_cast<cpptlm::TlmUnitPacketPortTarget*>(
                    u.getPortManager().getUpstreamPort("pkt_in[0]")) != nullptr);
        REQUIRE(dynamic_cast<cpptlm::TlmUnitPacketPortTarget*>(
                    u.getPortManager().getUpstreamPort("pkt_in[1]")) != nullptr);
        canonical_ports(u, {"pkt_out"});
    }
    {
        tlm_unit_examples::CrossbarUnit u("xb", &eq);
        REQUIRE(dynamic_cast<cpptlm::TlmUnitPacketPortTarget*>(
                    u.getPortManager().getUpstreamPort("pkt_in[0]")) != nullptr);
        REQUIRE(dynamic_cast<cpptlm::TlmUnitPacketPortTarget*>(
                    u.getPortManager().getUpstreamPort("pkt_in[1]")) != nullptr);
        canonical_ports(u, {"pkt_out[0]", "pkt_out[1]"});
    }
    {
        tlm_unit_examples::SpontaneousCounterUnit u("sc", &eq);
        canonical_ports(u, {"pkt_out"});
    }
    {
        tlm_unit_examples::WriteThenReadUnit u("wr", &eq);
        canonical_ports(u, {"pkt_out"});
    }
}
