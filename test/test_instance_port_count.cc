// test/test_instance_port_count.cc
// D4 / V16-7 实例级端口数（params.port_count）判据：
//   收缩正例 / 缺省等价 / K=1 命名 / 越界与非法值 fail-loud /
//   不支持类型 fail-loud / 引用未激活索引 fail-loud / 运行期未激活端口 fail-loud
#include <catch2/catch_all.hpp>

#include "chstream_register.hh"
#include "core/event_queue.hh"
#include "core/module_factory.hh"
#include "core/packet_pool.hh"
#include "framework/bidirectional_port_adapter.hh"
#include "framework/multi_port_stream_adapter.hh"
#include "tlm_legacy/arbiter_tlm.hh"
#include "tlm_legacy/coherent_xbar_tlm.hh"
#include "tlm_legacy/crossbar_tlm.hh"
#include "tlm_legacy/router_tlm.hh"

#include <nlohmann/json.hpp>

#include <cstdio>
#include <cstdlib>
#include <filesystem>
#include <fstream>
#include <functional>
#include <iterator>
#include <stdexcept>
#include <string>
#include <unistd.h>
#include <vector>

using json = nlohmann::json;

namespace {

std::string tmp_dir() {
    if (std::filesystem::exists("/tmp/opencode")) return "/tmp/opencode";
    return "/tmp";
}

std::string capture_stderr(const std::function<void()>& fn) {
    std::fflush(stderr);
    const int saved = dup(fileno(stderr));
    std::string tmpl = tmp_dir() + "/cpptlm_pcXXXXXX";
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
    std::string err;
};

RunResult run_config(const json& cfg) {
    REGISTER_ALL;
    RunResult r;
    EventQueue eq;
    r.err = capture_stderr([&] {
        ModuleFactory f(&eq);
        try {
            r.ok = f.instantiateAll(cfg);
        } catch (const std::exception& e) {
            r.ok = false;
            r.err += e.what();
        }
    });
    return r;
}

json one_module(const std::string& name, const std::string& type, const json& params = json::object()) {
    return json{{"modules", json::array({{{"name", name}, {"type", type}, {"params", params}}})},
                {"connections", json::array()}};
}

}  // namespace

TEST_CASE("D4: CrossbarTLM port_count shrink / default / K=1 naming", "[port_count]") {
    REGISTER_ALL;
    // 收缩 K=2
    {
        EventQueue eq;
        ModuleFactory f(&eq);
        bool ok = false;
        const std::string err = capture_stderr([&] {
            ok = f.instantiateAll(one_module("xb", "CrossbarTLM", {{"port_count", 2}}));
        });
        INFO("stderr: " << err);
        REQUIRE(ok);
        REQUIRE(err.find("WARN") != std::string::npos);
        REQUIRE(err.find("port_count=2") != std::string::npos);
        auto* xb = f.getInstance<CrossbarTLM>("xb");
        REQUIRE(xb != nullptr);
        REQUIRE(xb->num_ports() == 4);
        REQUIRE(xb->active_port_count() == 2);
        auto& pm = xb->getPortManager();
        REQUIRE(pm.getDownstreamPort("req_out[0]") != nullptr);
        REQUIRE(pm.getDownstreamPort("req_out[1]") != nullptr);
        REQUIRE(pm.getDownstreamPort("req_out[2]") == nullptr);
        REQUIRE(pm.getUpstreamPort("resp_in[2]") == nullptr);
        REQUIRE(pm.getUpstreamPort("req_in[2]") == nullptr);
        REQUIRE(pm.getDownstreamPort("resp_out[2]") == nullptr);
    }
    // 缺省 port_count ⇒ MAX_N (4) 现状等价
    {
        EventQueue eq;
        ModuleFactory f(&eq);
        REQUIRE(f.instantiateAll(one_module("xb", "CrossbarTLM")));
        auto* xb = f.getInstance<CrossbarTLM>("xb");
        REQUIRE(xb != nullptr);
        REQUIRE(xb->active_port_count() == 4);
        REQUIRE(xb->getPortManager().getDownstreamPort("req_out[3]") != nullptr);
    }
    // K=1 仍保留多端口 [0] 命名
    {
        EventQueue eq;
        ModuleFactory f(&eq);
        REQUIRE(f.instantiateAll(one_module("xb", "CrossbarTLM", {{"port_count", 1}})));
        auto* xb = f.getInstance<CrossbarTLM>("xb");
        REQUIRE(xb != nullptr);
        REQUIRE(xb->active_port_count() == 1);
        auto& pm = xb->getPortManager();
        REQUIRE(pm.getDownstreamPort("req_out[0]") != nullptr);
        REQUIRE(pm.getDownstreamPort("req_out") == nullptr);
        REQUIRE(pm.getDownstreamPort("req_out[1]") == nullptr);
    }
}

TEST_CASE("D4: first-wave types honor active_port_count", "[port_count]") {
    REGISTER_ALL;
    // RouterTLM MAX5 -> K=3
    {
        EventQueue eq;
        ModuleFactory f(&eq);
        const json params = {{"node_x", 0}, {"node_y", 0}, {"mesh_x", 2}, {"mesh_y", 2},
                             {"port_count", 3}};
        REQUIRE(f.instantiateAll(one_module("r", "RouterTLM", params)));
        auto* r = f.getInstance<tlm::RouterTLM>("r");
        REQUIRE(r != nullptr);
        REQUIRE(r->num_ports() == 5);
        REQUIRE(r->active_port_count() == 3);
        auto& pm = r->getPortManager();
        REQUIRE(pm.getDownstreamPort("req_out[2]") != nullptr);
        REQUIRE(pm.getDownstreamPort("req_out[3]") == nullptr);
    }
    // ArbiterTLM2 MAX2 -> K=1
    {
        EventQueue eq;
        ModuleFactory f(&eq);
        REQUIRE(f.instantiateAll(one_module("a", "ArbiterTLM2", {{"port_count", 1}})));
        auto* a = f.getInstance<ArbiterTLM<2>>("a");
        REQUIRE(a != nullptr);
        REQUIRE(a->num_ports() == 2);
        REQUIRE(a->active_port_count() == 1);
        REQUIRE(a->getPortManager().getDownstreamPort("req_out[0]") != nullptr);
        REQUIRE(a->getPortManager().getDownstreamPort("req_out[1]") == nullptr);
    }
    // CoherentXBarTLM MAX4 -> K=2
    {
        EventQueue eq;
        ModuleFactory f(&eq);
        REQUIRE(f.instantiateAll(one_module("cx", "CoherentXBarTLM", {{"port_count", 2}})));
        auto* cx = f.getInstance<cpptlm::tlm::CoherentXBarTLM>("cx");
        REQUIRE(cx != nullptr);
        REQUIRE(cx->active_port_count() == 2);
        REQUIRE(cx->getPortManager().getDownstreamPort("req_out[1]") != nullptr);
        REQUIRE(cx->getPortManager().getDownstreamPort("req_out[2]") == nullptr);
    }
    // ArbiterTLM4 MAX4 -> K=3
    {
        EventQueue eq;
        ModuleFactory f(&eq);
        REQUIRE(f.instantiateAll(one_module("a4", "ArbiterTLM4", {{"port_count", 3}})));
        auto* a4 = f.getInstance<ArbiterTLM<4>>("a4");
        REQUIRE(a4 != nullptr);
        REQUIRE(a4->num_ports() == 4);
        REQUIRE(a4->active_port_count() == 3);
        REQUIRE(a4->getPortManager().getDownstreamPort("req_out[2]") != nullptr);
        REQUIRE(a4->getPortManager().getDownstreamPort("req_out[3]") == nullptr);
    }
}

TEST_CASE("D4: invalid/out-of-range port_count fail-loud", "[port_count]") {
    auto expect_fail = [](const json& params) {
        const auto r = run_config(one_module("xb", "CrossbarTLM", params));
        INFO("stderr: " << r.err);
        REQUIRE_FALSE(r.ok);
        REQUIRE(r.err.find("port_count") != std::string::npos);
        REQUIRE(r.err.find("xb") != std::string::npos);
        REQUIRE(r.err.find("CrossbarTLM") != std::string::npos);
    };
    expect_fail({{"port_count", 0}});
    expect_fail({{"port_count", 5}});
    expect_fail({{"port_count", -1}});
    expect_fail({{"port_count", 1.5}});
    expect_fail({{"port_count", "2"}});

    // RouterTLM（已准入类型，port_count 消费声明不得先于统一校验抛错）
    const json router_params = {{"node_x", 0}, {"node_y", 0}, {"mesh_x", 2}, {"mesh_y", 2},
                                {"port_count", 6}};
    const auto r = run_config(one_module("r", "RouterTLM", router_params));
    INFO("stderr: " << r.err);
    REQUIRE_FALSE(r.ok);
    REQUIRE(r.err.find("port_count") != std::string::npos);
    REQUIRE(r.err.find("RouterTLM") != std::string::npos);
    REQUIRE(r.err.find("[1, 5]") != std::string::npos);
}

TEST_CASE("D4: unsupported types with port_count fail-loud", "[port_count]") {
    // 单端口类型
    {
        const auto r = run_config(one_module("c", "CacheTLM", {{"port_count", 1}}));
        INFO("stderr: " << r.err);
        REQUIRE_FALSE(r.ok);
        REQUIRE(r.err.find("not supported") != std::string::npos);
        REQUIRE(r.err.find("port_count") != std::string::npos);
    }
    // DualPort 类型（NICTLM）
    {
        const json params = {{"node_id", 0}, {"mesh_x", 2}, {"mesh_y", 2}, {"port_count", 1}};
        const auto r = run_config(one_module("n", "NICTLM", params));
        INFO("stderr: " << r.err);
        REQUIRE_FALSE(r.ok);
        REQUIRE(r.err.find("not supported") != std::string::npos);
        REQUIRE(r.err.find("NICTLM") != std::string::npos);
    }
    // 未审计（未声明支持）的多端口类型（PcieMemoryDevice）
    {
        const auto r = run_config(one_module("pm", "PcieMemoryDevice", {{"port_count", 1}}));
        INFO("stderr: " << r.err);
        REQUIRE_FALSE(r.ok);
        REQUIRE(r.err.find("not supported") != std::string::npos);
        REQUIRE(r.err.find("PcieMemoryDevice") != std::string::npos);
    }
}

TEST_CASE("D4: connection to inactive port index fails hard", "[port_count]") {
    const json cfg = {
        {"modules",
         json::array({{{"name", "c"}, {"type", "CacheTLM"}},
                      {{"name", "xb"}, {"type", "CrossbarTLM"}, {"params", {{"port_count", 2}}}}})},
        {"connections", json::array({{{"src", "c"}, {"dst", "xb.2"}, {"latency", 0}}})},
    };
    const auto r = run_config(cfg);
    INFO("stderr: " << r.err);
    REQUIRE_FALSE(r.ok);
}

TEST_CASE("D4: runtime traffic to inactive port fails loudly", "[port_count]") {
    EventQueue eq;
    CrossbarTLM xb("xb", &eq);
    cpptlm::MultiPortStreamAdapter<CrossbarTLM, bundles::CacheReqBundle, bundles::CacheRespBundle, 4>
        adapter(&xb);
    adapter.set_active_port_count(2);
    REQUIRE(adapter.active_port_count() == 2);
    REQUIRE_THROWS_AS(adapter.set_active_port_count(5), std::runtime_error);

    Packet* pkt = PacketPool::get().acquire();
    REQUIRE(pkt != nullptr);
    REQUIRE(pkt->payload != nullptr);
    REQUIRE_THROWS_AS(adapter.process_request_input(pkt, 2), std::runtime_error);
    PacketPool::get().release(pkt);

    tlm::RouterTLM router("r", &eq);
    cpptlm::BidirectionalPortAdapter<tlm::RouterTLM, bundles::NoCFlitBundle, 5> bidi(&router);
    bidi.set_active_port_count(3);
    REQUIRE(bidi.active_port_count() == 3);
    REQUIRE_THROWS_AS(bidi.set_active_port_count(6), std::runtime_error);
    Packet* pkt2 = PacketPool::get().acquire();
    REQUIRE(pkt2 != nullptr);
    REQUIRE(pkt2->payload != nullptr);
    REQUIRE_THROWS_AS(bidi.process_request_input(pkt2, 3), std::runtime_error);
    PacketPool::get().release(pkt2);
}
