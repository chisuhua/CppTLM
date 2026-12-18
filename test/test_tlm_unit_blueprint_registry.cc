// test/test_tlm_unit_blueprint_registry.cc
// D5 类型级蓝图注册表（V16-6）判据：API/优先级/真实容器隔离/端口对偶/零回归/卫生。
//
// 作者: CppTLM Team / 日期: 2026-12-17
#include <catch2/catch_all.hpp>

#include "chstream_register.hh"
#include "core/event_queue.hh"
#include "core/module_factory.hh"
#include "core/param_errors.hh"
#include "core/packet.hh"
#include "core/packet_pool.hh"
#include "core/simple_port.hh"
#include "core/sim_module.hh"
#include "tlm/cep/cep_mesh_interconnect.hh"
#include "tlm/cluster/apu_soc.hh"
#include "tlm/cluster/compute_cluster.hh"
#include "tlm/cluster/gpc_cluster.hh"
#include "tlm/cluster/gpu_cluster.hh"
#include "tlm/cluster/tpc_cluster.hh"
#include "tlm/router_tlm.hh"
#include "utils/blueprint_contract.hh"

#include <nlohmann/json.hpp>

#include <algorithm>
#include <cstdio>
#include <filesystem>
#include <fstream>
#include <functional>
#include <iterator>
#include <memory>
#include <optional>
#include <stdexcept>
#include <string>
#include <unistd.h>
#include <vector>

using json = nlohmann::json;

namespace {

    namespace fs = std::filesystem;

    struct TempJson {
        fs::path path;
        TempJson(const std::string& tag, const json& content) {
            static int counter = 0;
            path = fs::temp_directory_path() /
                   ("cpptlm_d5_blueprint_" + std::to_string(::getpid()) + "_" + tag + "_" +
                    std::to_string(counter++) + ".json");
            std::ofstream out(path, std::ios::binary | std::ios::trunc);
            out << content.dump();
        }
        ~TempJson() {
            std::error_code ec;
            fs::remove(path, ec);
        }
        TempJson(const TempJson&) = delete;
        TempJson& operator=(const TempJson&) = delete;
        std::string str() const { return path.string(); }
    };

    std::string source_path(const std::string& rel) {
        return (fs::path(CPPTLM_SOURCE_DIR) / rel).string();
    }

    std::string capture_stderr(const std::function<void()>& fn) {
        std::fflush(stderr);
        const int saved = dup(fileno(stderr));
        const std::string tmpl = "/tmp/opencode/d5errXXXXXX";
        std::vector<char> buf(tmpl.begin(), tmpl.end());
        buf.push_back('\0');
        const int fd = mkstemp(buf.data());
        REQUIRE(fd >= 0);
        dup2(fd, fileno(stderr));
        try {
            fn();
        } catch (...) {
            std::fflush(stderr);
            dup2(saved, fileno(stderr));
            close(saved);
            close(fd);
            std::remove(buf.data());
            throw;
        }
        std::fflush(stderr);
        dup2(saved, fileno(stderr));
        close(saved);
        close(fd);
        std::ifstream in(buf.data());
        std::string text((std::istreambuf_iterator<char>(in)), std::istreambuf_iterator<char>());
        std::remove(buf.data());
        return text;
    }

    /// 蓝图注册表 RAII：析构恢复进入前值（原值 nullopt ⇒ 移除；有旧值 ⇒ 移除后恢复）。
    struct BlueprintGuard {
        std::string type;
        std::optional<std::string> previous;
        explicit BlueprintGuard(std::string t)
            : type(std::move(t)), previous(ModuleFactory::getBlueprint(type)) {}
        ~BlueprintGuard() {
            ModuleFactory::unregisterBlueprint(type);
            if (previous.has_value()) {
                try {
                    ModuleFactory::registerBlueprint(type, *previous);
                } catch (...) {
                }
            }
        }
        BlueprintGuard(const BlueprintGuard&) = delete;
        BlueprintGuard& operator=(const BlueprintGuard&) = delete;
    };

    /// 测试夹具类型注册 RAII（不进生产注册头；析构注销）。
    struct ModuleTypeGuard {
        std::string type;
        explicit ModuleTypeGuard(std::string t) : type(std::move(t)) {}
        ~ModuleTypeGuard() { ModuleFactory::unregisterModule(type); }
        ModuleTypeGuard(const ModuleTypeGuard&) = delete;
        ModuleTypeGuard& operator=(const ModuleTypeGuard&) = delete;
    };

    void ensure_prod_registered() {
        static bool once = false;
        if (once) return;
        REGISTER_ALL
        once = true;
    }

    /// 测试夹具：带可观测状态的生产路径内部叶（不注册进生产头）。
    class D5StatefulProbe : public SimModule {
    public:
        explicit D5StatefulProbe(const std::string& n, EventQueue* eq) : SimModule(n, eq) {}
        std::string get_module_type() const override { return "D5StatefulProbe"; }
        int value = 0;
    };

    /// 测试夹具：捕获输出端口（MasterPort），挂到 PortManager 供 exposed 接线。
    class D5CaptureMasterPort : public MasterPort {
    public:
        explicit D5CaptureMasterPort(const std::string& n) : MasterPort(n) {}
        bool recvResp(Packet*) override { return true; }
        void tick() override {}
        uint64_t getCurrentCycle() const override { return 0; }
        SimObject* getOwner() override { return nullptr; }
    };

    class D5PortLeaf : public SimModule {
    public:
        explicit D5PortLeaf(const std::string& n, EventQueue* eq)
            : SimModule(n, eq), out_(std::make_unique<D5CaptureMasterPort>("req_out")) {
            getPortManager().mirrorExistingDownstreamPort("req_out", out_.get());
        }
        std::string get_module_type() const override { return "D5PortLeaf"; }
        MasterPort* req_out() { return out_.get(); }

    private:
        std::unique_ptr<D5CaptureMasterPort> out_;
    };

    json one_module(const std::string& name, const std::string& type, json params = nullptr) {
        json m{{"name", name}, {"type", type}};
        if (!params.is_null()) m["params"] = std::move(params);
        return json{{"modules", json::array({m})}, {"connections", json::array()}};
    }

    json minimal_blueprint(const std::vector<json>& modules) {
        json j;
        j["modules"] = json::array();
        for (const auto& m : modules) j["modules"].push_back(m);
        j["connections"] = json::array();
        return j;
    }

} // namespace

// ---------------------------------------------------------------------------
// AC-1: resolve helper 全象限 + registry API 边界
// ---------------------------------------------------------------------------
TEST_CASE("D5 AC-1: resolve_blueprint_path precedence", "[tlm_unit][blueprint][blueprint_registry]") {
    using cpptlm::blueprint::resolve_blueprint_path;
    REQUIRE(resolve_blueprint_path(true, "explicit.json", std::optional<std::string>("def.json")) ==
            std::optional<std::string>("explicit.json"));
    REQUIRE(resolve_blueprint_path(true, "explicit.json", std::nullopt) ==
            std::optional<std::string>("explicit.json"));
    REQUIRE_FALSE(resolve_blueprint_path(true, "", std::optional<std::string>("def.json")).has_value());
    REQUIRE_FALSE(resolve_blueprint_path(true, "", std::nullopt).has_value());
    REQUIRE(resolve_blueprint_path(false, "", std::optional<std::string>("def.json")) ==
            std::optional<std::string>("def.json"));
    REQUIRE_FALSE(resolve_blueprint_path(false, "", std::nullopt).has_value());
    REQUIRE_FALSE(resolve_blueprint_path(false, "", std::optional<std::string>("")).has_value());
}

TEST_CASE("D5 AC-1: blueprint registry API, conflict and cleanup",
          "[tlm_unit][blueprint][blueprint_registry]") {
    const std::string type = "D5RegistryApiType";
    BlueprintGuard guard(type);
    ModuleFactory::unregisterBlueprint(type);

    REQUIRE_THROWS_AS(ModuleFactory::registerBlueprint("", "a.json"), std::invalid_argument);
    REQUIRE_THROWS_AS(ModuleFactory::registerBlueprint(type, ""), std::invalid_argument);
    REQUIRE_FALSE(ModuleFactory::getBlueprint(type).has_value());
    REQUIRE_FALSE(ModuleFactory::getBlueprint("").has_value());
    REQUIRE_FALSE(ModuleFactory::unregisterBlueprint(type));
    REQUIRE_FALSE(ModuleFactory::unregisterBlueprint(""));

    ModuleFactory::registerBlueprint(type, "a.json");
    ModuleFactory::registerBlueprint(type, "a.json"); // idempotent
    REQUIRE(ModuleFactory::getBlueprint(type) == std::optional<std::string>("a.json"));

    REQUIRE_THROWS_AS(ModuleFactory::registerBlueprint(type, "b.json"), std::runtime_error);
    REQUIRE(ModuleFactory::getBlueprint(type) == std::optional<std::string>("a.json"));
    try {
        ModuleFactory::registerBlueprint(type, "./a.json"); // exact-string comparison => conflict
        FAIL("expected conflict for ./a.json vs a.json");
    } catch (const std::runtime_error& e) {
        const std::string msg = e.what();
        REQUIRE(msg.find(type) != std::string::npos);
        REQUIRE(msg.find("a.json") != std::string::npos);
        REQUIRE(msg.find("./a.json") != std::string::npos);
    }
    REQUIRE(ModuleFactory::getBlueprint(type) == std::optional<std::string>("a.json"));

    REQUIRE(ModuleFactory::unregisterBlueprint(type));
    REQUIRE_FALSE(ModuleFactory::getBlueprint(type).has_value());

    // 注册不存在路径不报错；未知短名/FQ 作为普通键，不自动归一
    const std::string fq = "tlm::cep::CepMeshInterconnect";
    BlueprintGuard fq_guard(fq);
    ModuleFactory::registerBlueprint(fq, "/no/such/file.json");
    REQUIRE(ModuleFactory::getBlueprint(fq) == std::optional<std::string>("/no/such/file.json"));
    REQUIRE_FALSE(ModuleFactory::getBlueprint("CepMeshInterconnect") ==
                  std::optional<std::string>("/no/such/file.json"));
}

TEST_CASE("D5 AC-6: blueprint guard restores previous value",
          "[tlm_unit][blueprint][blueprint_registry]") {
    const std::string type = "D5GuardRestoreType";
    ModuleFactory::unregisterBlueprint(type);
    {
        BlueprintGuard guard(type);
        ModuleFactory::registerBlueprint(type, "first.json");
        REQUIRE(ModuleFactory::getBlueprint(type) == std::optional<std::string>("first.json"));
    }
    REQUIRE_FALSE(ModuleFactory::getBlueprint(type).has_value());
}

// ---------------------------------------------------------------------------
// AC-2: CepMeshInterconnect root instantiateAll precedence
// ---------------------------------------------------------------------------
TEST_CASE("D5 AC-2: CepMeshInterconnect registry default and explicit override",
          "[tlm_unit][blueprint][blueprint_registry]") {
    ensure_prod_registered();
    const std::string bp1 = source_path("configs/interconnect/cep_mesh_1x2.json");
    const std::string bp2 = source_path("configs/interconnect/cep_mesh_2x2.json");
    BlueprintGuard guard("CepMeshInterconnect");
    ModuleFactory::unregisterBlueprint("CepMeshInterconnect");
    ModuleFactory::registerBlueprint("CepMeshInterconnect", bp1);

    SECTION("omitted params consumes default") {
        EventQueue eq;
        ModuleFactory factory(&eq);
        REQUIRE(factory.instantiateAll(one_module("mesh", "CepMeshInterconnect")));
        auto* mesh = dynamic_cast<::tlm::cep::CepMeshInterconnect*>(factory.getInstance("mesh"));
        REQUIRE(mesh != nullptr);
        REQUIRE(mesh->template_path() == bp1);
        REQUIRE(mesh->getInternalInstance("r00") != nullptr);
        REQUIRE(mesh->getInternalInstance("r01") != nullptr);
        REQUIRE(mesh->getInternalFactory().getAllInstances().size() == 2);
    }

    SECTION("empty params consumes default") {
        EventQueue eq;
        ModuleFactory factory(&eq);
        REQUIRE(factory.instantiateAll(one_module("mesh", "CepMeshInterconnect", json::object())));
        auto* mesh = dynamic_cast<::tlm::cep::CepMeshInterconnect*>(factory.getInstance("mesh"));
        REQUIRE(mesh != nullptr);
        REQUIRE(mesh->template_path() == bp1);
        REQUIRE(mesh->getInternalInstance("r00") != nullptr);
    }

    SECTION("explicit non-empty overrides default") {
        EventQueue eq;
        ModuleFactory factory(&eq);
        REQUIRE(factory.instantiateAll(
            one_module("mesh", "CepMeshInterconnect", json{{"template", bp2}})));
        auto* mesh = dynamic_cast<::tlm::cep::CepMeshInterconnect*>(factory.getInstance("mesh"));
        REQUIRE(mesh != nullptr);
        REQUIRE(mesh->template_path() == bp2);
        REQUIRE(mesh->getInternalInstance("r11") != nullptr);
        REQUIRE(mesh->getInternalFactory().getAllInstances().size() == 4);
    }

    SECTION("explicit empty suppresses default (early return)") {
        EventQueue eq;
        ModuleFactory factory(&eq);
        REQUIRE(factory.instantiateAll(
            one_module("mesh", "CepMeshInterconnect", json{{"template", ""}})));
        auto* mesh = dynamic_cast<::tlm::cep::CepMeshInterconnect*>(factory.getInstance("mesh"));
        REQUIRE(mesh != nullptr);
        REQUIRE(mesh->template_path().empty());
        REQUIRE(mesh->getInternalFactory().getAllInstances().empty());
    }

    SECTION("unregister restores no-template early return") {
        ModuleFactory::unregisterBlueprint("CepMeshInterconnect");
        EventQueue eq;
        ModuleFactory factory(&eq);
        REQUIRE(factory.instantiateAll(one_module("mesh", "CepMeshInterconnect")));
        auto* mesh = dynamic_cast<::tlm::cep::CepMeshInterconnect*>(factory.getInstance("mesh"));
        REQUIRE(mesh != nullptr);
        REQUIRE(mesh->template_path().empty());
        REQUIRE(mesh->getInternalFactory().getAllInstances().empty());
    }
}

TEST_CASE("D5 AC-2: set_config reset, invalid template and missing default file",
          "[tlm_unit][blueprint][blueprint_registry]") {
    ensure_prod_registered();
    const std::string bp1 = source_path("configs/interconnect/cep_mesh_1x2.json");
    const std::string bp2 = source_path("configs/interconnect/cep_mesh_2x2.json");
    BlueprintGuard guard("CepMeshInterconnect");
    ModuleFactory::unregisterBlueprint("CepMeshInterconnect");
    ModuleFactory::registerBlueprint("CepMeshInterconnect", bp1);

    EventQueue eq;
    ::tlm::cep::CepMeshInterconnect mesh("mesh", &eq);
    mesh.set_config({{"template", bp2}});
    REQUIRE(mesh.template_path() == bp2);
    mesh.set_config({{"template", ""}});
    REQUIRE(mesh.template_path().empty());
    mesh.set_config(json::object());
    REQUIRE(mesh.template_path().empty());
    mesh.simulate_instantiate(json::object());
    REQUIRE(mesh.template_path() == bp1);
    REQUIRE(mesh.getInternalInstance("r00") != nullptr);

    ::tlm::cep::CepMeshInterconnect bad("bad", &eq);
    REQUIRE_THROWS_AS(bad.set_config({{"template", 123}}), cpptlm::ParamValidationError);

    // 默认路径不存在：根装配失败且错误含路径；失败后 registry 不变，后续合法实例可装配
    const std::string missing = "/tmp/opencode/cpptlm_d5_missing_" + std::to_string(::getpid()) +
                                ".json";
    BlueprintGuard missing_guard("CepMeshInterconnect");
    ModuleFactory::unregisterBlueprint("CepMeshInterconnect");
    ModuleFactory::registerBlueprint("CepMeshInterconnect", missing);
    bool ok = true;
    const std::string err = capture_stderr([&] {
        EventQueue eq2;
        ModuleFactory factory(&eq2);
        ok = factory.instantiateAll(one_module("m", "CepMeshInterconnect"));
    });
    REQUIRE_FALSE(ok);
    REQUIRE(err.find(missing) != std::string::npos);
    REQUIRE(ModuleFactory::getBlueprint("CepMeshInterconnect") ==
            std::optional<std::string>(missing));

    ModuleFactory::unregisterBlueprint("CepMeshInterconnect");
    ModuleFactory::registerBlueprint("CepMeshInterconnect", bp1);
    EventQueue eq3;
    ModuleFactory factory3(&eq3);
    REQUIRE(factory3.instantiateAll(one_module("m", "CepMeshInterconnect")));
}

TEST_CASE("D5 AC-2: non-consumer containers reject template and ApuSoC registration is not consumed",
          "[tlm_unit][blueprint][blueprint_registry]") {
    ensure_prod_registered();
    const std::string bp = source_path("configs/interconnect/cep_mesh_1x2.json");

    SECTION("ComputeCluster template rejected") {
        EventQueue eq;
        ModuleFactory factory(&eq);
        bool ok = true;
        capture_stderr([&] {
            ok = factory.instantiateAll(
                one_module("cc", "ComputeCluster", json{{"template", bp}}));
        });
        REQUIRE_FALSE(ok);
    }

    SECTION("ApuSoC template rejected") {
        EventQueue eq;
        ModuleFactory factory(&eq);
        bool ok = true;
        capture_stderr([&] {
            ok = factory.instantiateAll(one_module("apu", "ApuSoC", json{{"template", bp}}));
        });
        REQUIRE_FALSE(ok);
    }

    SECTION("ApuSoC registered blueprint is not consumed") {
        BlueprintGuard guard("ApuSoC");
        ModuleFactory::unregisterBlueprint("ApuSoC");
        ModuleFactory::registerBlueprint("ApuSoC", bp);
        EventQueue eq;
        ModuleFactory factory(&eq);
        REQUIRE(factory.instantiateAll(one_module("apu", "ApuSoC")));
        auto* apu = dynamic_cast<cpptlm::tlm::ApuSoC*>(factory.getInstance("apu"));
        REQUIRE(apu != nullptr);
        REQUIRE(apu->cpu_topology().empty());
        REQUIRE(apu->gpu_topology().empty());
        REQUIRE(apu->getInternalFactory().getAllInstances().empty());
    }
}

// ---------------------------------------------------------------------------
// AC-3: real container state isolation (default-driven) + ComputeCluster copy semantics
// ---------------------------------------------------------------------------
TEST_CASE("D5 AC-3: CepMeshInterconnect two instances from one type default are isolated",
          "[tlm_unit][blueprint][blueprint_registry]") {
    ensure_prod_registered();
    ModuleTypeGuard type_guard("D5StatefulProbe");
    ModuleFactory::unregisterModule("D5StatefulProbe");
    ModuleFactory::registerModule<D5StatefulProbe>("D5StatefulProbe");

    TempJson bp("stateful", minimal_blueprint({json{{"name", "probe"},
                                                    {"type", "D5StatefulProbe"},
                                                    {"params", json::object()}}}));
    BlueprintGuard guard("CepMeshInterconnect");
    ModuleFactory::unregisterBlueprint("CepMeshInterconnect");
    ModuleFactory::registerBlueprint("CepMeshInterconnect", bp.str());

    EventQueue eq;
    ModuleFactory factory(&eq);
    json cfg{{"modules",
              json::array({json{{"name", "meshA"}, {"type", "CepMeshInterconnect"}},
                           json{{"name", "meshB"}, {"type", "CepMeshInterconnect"}}})},
             {"connections", json::array()}};
    REQUIRE(factory.instantiateAll(cfg));
    auto* meshA = dynamic_cast<::tlm::cep::CepMeshInterconnect*>(factory.getInstance("meshA"));
    auto* meshB = dynamic_cast<::tlm::cep::CepMeshInterconnect*>(factory.getInstance("meshB"));
    REQUIRE(meshA != nullptr);
    REQUIRE(meshB != nullptr);
    REQUIRE(meshA->template_path() == bp.str());
    REQUIRE(meshB->template_path() == bp.str());
    REQUIRE(&meshA->getInternalFactory() != &meshB->getInternalFactory());

    auto* probeA = dynamic_cast<D5StatefulProbe*>(meshA->getInternalInstance("probe"));
    auto* probeB = dynamic_cast<D5StatefulProbe*>(meshB->getInternalInstance("probe"));
    REQUIRE(probeA != nullptr);
    REQUIRE(probeB != nullptr);
    REQUIRE(probeA != probeB);
    REQUIRE(probeA->getStableId() != probeB->getStableId());

    probeA->value = 11;
    REQUIRE(probeA->value == 11);
    REQUIRE(probeB->value == 0);
    probeB->value = 22;
    REQUIRE(probeB->value == 22);
    REQUIRE(probeA->value == 11);
}

TEST_CASE("D5 AC-3: ComputeCluster cu_count=2 copy semantics isolate inner objects",
          "[tlm_unit][blueprint][blueprint_registry]") {
    ensure_prod_registered();
    const std::string bp = source_path("configs/templates/compute_unit_v1.json");
    EventQueue eq;
    ModuleFactory factory(&eq);
    REQUIRE(factory.instantiateAll(one_module(
        "cc", "ComputeCluster", json{{"cu_template", bp}, {"cu_count", 2}})));
    auto* cc = dynamic_cast<cpptlm::tlm::ComputeCluster*>(factory.getInstance("cc"));
    REQUIRE(cc != nullptr);
    auto* cu0 = dynamic_cast<cpptlm::tlm::ComputeCluster*>(cc->getInternalInstance("cu0"));
    auto* cu1 = dynamic_cast<cpptlm::tlm::ComputeCluster*>(cc->getInternalInstance("cu1"));
    REQUIRE(cu0 != nullptr);
    REQUIRE(cu1 != nullptr);
    auto* s0 = cu0->getInternalInstance("scalar_cache");
    auto* s1 = cu1->getInternalInstance("scalar_cache");
    REQUIRE(s0 != nullptr);
    REQUIRE(s1 != nullptr);
    REQUIRE(s0 != s1);
    REQUIRE(s0->getStableId() != s1->getStableId());
}

// ---------------------------------------------------------------------------
// AC-4: port dual isolation + positive control + exposed label uniqueness
// ---------------------------------------------------------------------------
TEST_CASE("D5 AC-4: exposed ports on two instances bind to independent peers",
          "[tlm_unit][blueprint][blueprint_registry]") {
    ensure_prod_registered();
    ModuleTypeGuard type_guard("D5PortLeaf");
    ModuleFactory::unregisterModule("D5PortLeaf");
    ModuleFactory::registerModule<D5PortLeaf>("D5PortLeaf");

    TempJson bp("port", minimal_blueprint({json{{"name", "leaf"},
                                                 {"type", "D5PortLeaf"},
                                                 {"params", json::object()}}}));
    BlueprintGuard guard("CepMeshInterconnect");
    ModuleFactory::unregisterBlueprint("CepMeshInterconnect");
    ModuleFactory::registerBlueprint("CepMeshInterconnect", bp.str());

    json meshA{{"name", "meshA"},
               {"type", "CepMeshInterconnect"},
               {"outputs",
                json::array({json{{"internal", "leaf.req_out"}, {"external", "a_req_out"}}})}};
    json meshB{{"name", "meshB"},
               {"type", "CepMeshInterconnect"},
               {"outputs",
                json::array({json{{"internal", "leaf.req_out"}, {"external", "b_req_out"}}})}};
    json peerA{{"name", "peerA"},
               {"type", "RouterTLM"},
               {"params", {{"node_x", 0}, {"node_y", 0}, {"mesh_x", 2}, {"mesh_y", 2}}}};
    json peerB{{"name", "peerB"},
               {"type", "RouterTLM"},
               {"params", {{"node_x", 1}, {"node_y", 0}, {"mesh_x", 2}, {"mesh_y", 2}}}};
    json cfg{{"modules", json::array({meshA, meshB, peerA, peerB})},
             {"connections", json::array({json{{"src", "meshA.a_req_out"}, {"dst", "peerA.1"}},
                                          json{{"src", "meshB.b_req_out"}, {"dst", "peerB.1"}}})}};

    const size_t pool_baseline = PacketPool::get().current_usage();
    EventQueue eq;
    ModuleFactory factory(&eq);
    REQUIRE(factory.instantiateAll(cfg));
    auto* mA = dynamic_cast<::tlm::cep::CepMeshInterconnect*>(factory.getInstance("meshA"));
    auto* mB = dynamic_cast<::tlm::cep::CepMeshInterconnect*>(factory.getInstance("meshB"));
    auto* pA = dynamic_cast<::tlm::RouterTLM*>(factory.getInstance("peerA"));
    auto* pB = dynamic_cast<::tlm::RouterTLM*>(factory.getInstance("peerB"));
    REQUIRE(mA != nullptr);
    REQUIRE(mB != nullptr);
    REQUIRE(pA != nullptr);
    REQUIRE(pB != nullptr);
    auto* leafA = dynamic_cast<D5PortLeaf*>(mA->getInternalInstance("leaf"));
    auto* leafB = dynamic_cast<D5PortLeaf*>(mB->getInternalInstance("leaf"));
    REQUIRE(leafA != nullptr);
    REQUIRE(leafB != nullptr);
    REQUIRE(leafA != leafB);
    REQUIRE(leafA->req_out()->isBound());
    REQUIRE(leafB->req_out()->isBound());

    auto* peerAIn = pA->getPortManager().getUpstreamPort("req_in[1]");
    auto* peerBIn = pB->getPortManager().getUpstreamPort("req_in[1]");
    REQUIRE(peerAIn != nullptr);
    REQUIRE(peerBIn != nullptr);
    const uint64_t baseA = peerAIn->getStats().req_count;
    const uint64_t baseB = peerBIn->getStats().req_count;

    constexpr int N = 3;
    auto inject = [](D5PortLeaf* leaf) {
        for (int i = 0; i < N; ++i) {
            Packet* pkt = PacketPool::get().acquire();
            pkt->type = PKT_REQ;
            REQUIRE(leaf->req_out()->send(pkt));
        }
    };
    inject(leafA);
    // 正控：先证明 A 真的到达（防静默失败假绿），再证明 B 为零
    REQUIRE(peerAIn->getStats().req_count == baseA + N);
    REQUIRE(peerBIn->getStats().req_count == baseB);
    inject(leafB);
    REQUIRE(peerBIn->getStats().req_count == baseB + N);
    REQUIRE(peerAIn->getStats().req_count == baseA + N);
    REQUIRE(PacketPool::get().current_usage() == pool_baseline);
}

TEST_CASE("D5 AC-4: duplicate exposed external label across top-level is hard error",
          "[tlm_unit][blueprint][blueprint_registry]") {
    ensure_prod_registered();
    ModuleTypeGuard type_guard("D5PortLeaf");
    ModuleFactory::unregisterModule("D5PortLeaf");
    ModuleFactory::registerModule<D5PortLeaf>("D5PortLeaf");
    TempJson bp("port_dup", minimal_blueprint({json{{"name", "leaf"},
                                                     {"type", "D5PortLeaf"},
                                                     {"params", json::object()}}}));
    BlueprintGuard guard("CepMeshInterconnect");
    ModuleFactory::unregisterBlueprint("CepMeshInterconnect");
    ModuleFactory::registerBlueprint("CepMeshInterconnect", bp.str());

    json meshA{{"name", "meshA"},
               {"type", "CepMeshInterconnect"},
               {"outputs",
                json::array({json{{"internal", "leaf.req_out"}, {"external", "dup_req_out"}}})}};
    json meshB{{"name", "meshB"},
               {"type", "CepMeshInterconnect"},
               {"outputs",
                json::array({json{{"internal", "leaf.req_out"}, {"external", "dup_req_out"}}})}};
    json cfg{{"modules", json::array({meshA, meshB})}, {"connections", json::array()}};
    bool ok = true;
    const std::string err = capture_stderr([&] {
        EventQueue eq;
        ModuleFactory factory(&eq);
        ok = factory.instantiateAll(cfg);
    });
    REQUIRE_FALSE(ok);
    REQUIRE(err.find("exposed external label 跨顶层重复") != std::string::npos);
}

// ---------------------------------------------------------------------------
// AC-5: zero regression, R2 boundary, clean baseline, direct vs root error semantics
// ---------------------------------------------------------------------------
TEST_CASE("D5 AC-5: R2 containers do not consume registry; existing behavior preserved",
          "[tlm_unit][blueprint][blueprint_registry]") {
    ensure_prod_registered();
    const std::string cu_bp = source_path("configs/templates/compute_unit_v1.json");
    const std::string mesh_bp = source_path("configs/interconnect/cep_mesh_1x2.json");

    SECTION("ComputeCluster without cu_template is still silent no-op even with registry default") {
        BlueprintGuard guard("ComputeCluster");
        ModuleFactory::unregisterBlueprint("ComputeCluster");
        ModuleFactory::registerBlueprint("ComputeCluster", mesh_bp);
        EventQueue eq;
        ModuleFactory factory(&eq);
        REQUIRE(factory.instantiateAll(one_module("cc", "ComputeCluster", json{{"cu_count", 2}})));
        auto* cc = dynamic_cast<cpptlm::tlm::ComputeCluster*>(factory.getInstance("cc"));
        REQUIRE(cc != nullptr);
        REQUIRE(cc->getInternalFactory().getAllInstances().empty());
    }

    SECTION("temporary ComputeCluster default does not cause recursion with cu_count=2") {
        BlueprintGuard guard("ComputeCluster");
        ModuleFactory::unregisterBlueprint("ComputeCluster");
        ModuleFactory::registerBlueprint("ComputeCluster", cu_bp);
        EventQueue eq;
        ModuleFactory factory(&eq);
        REQUIRE(factory.instantiateAll(one_module(
            "cc", "ComputeCluster", json{{"cu_template", cu_bp}, {"cu_count", 2}})));
        auto* cc = dynamic_cast<cpptlm::tlm::ComputeCluster*>(factory.getInstance("cc"));
        REQUIRE(cc != nullptr);
        auto* cu0 = dynamic_cast<cpptlm::tlm::ComputeCluster*>(cc->getInternalInstance("cu0"));
        REQUIRE(cu0 != nullptr);
        REQUIRE(cu0->getInternalInstance("cu0") == nullptr);
        REQUIRE(cu0->getInternalFactory().getAllInstances().size() == 2);
    }

    SECTION("TpcCluster missing cu_template still throws (direct vs root)") {
        EventQueue eq;
        cpptlm::tlm::TpcCluster tpc("tpc", &eq);
        REQUIRE_THROWS_AS(tpc.simulate_instantiate(json::object()), std::runtime_error);
        EventQueue eq2;
        ModuleFactory factory(&eq2);
        bool ok = true;
        capture_stderr([&] { ok = factory.instantiateAll(one_module("tpc", "TpcCluster")); });
        REQUIRE_FALSE(ok);
    }

    SECTION("GpcCluster/GpuCluster still pass through cu_template observably") {
        EventQueue eq;
        ModuleFactory factory(&eq);
        REQUIRE(factory.instantiateAll(one_module(
            "gpc", "GpcCluster",
            json{{"gpc_id", 0}, {"tpc_per_gpc", 1}, {"cu_per_tpc", 1}, {"cu_template", cu_bp}})));
        auto* gpc = dynamic_cast<cpptlm::tlm::GpcCluster*>(factory.getInstance("gpc"));
        REQUIRE(gpc != nullptr);
        REQUIRE(gpc->getInternalInstance("tpc0") != nullptr);
        EventQueue eq2;
        ModuleFactory factory2(&eq2);
        REQUIRE(factory2.instantiateAll(
            one_module("gpu", "GpuCluster",
                       json{{"gpc_count", 1}, {"tpc_per_gpc", 1}, {"cu_per_tpc", 1},
                            {"cu_template", cu_bp}})));
        auto* gpu = dynamic_cast<cpptlm::tlm::GpuCluster*>(factory2.getInstance("gpu"));
        REQUIRE(gpu != nullptr);
        REQUIRE(gpu->getInternalInstance("gpc0") != nullptr);
    }

    SECTION("ApuSoC without topology still assembles empty") {
        EventQueue eq;
        ModuleFactory factory(&eq);
        REQUIRE(factory.instantiateAll(one_module("apu", "ApuSoC")));
        auto* apu = dynamic_cast<cpptlm::tlm::ApuSoC*>(factory.getInstance("apu"));
        REQUIRE(apu != nullptr);
        REQUIRE(apu->getInternalFactory().getAllInstances().empty());
    }

    SECTION("CepMeshInterconnect without template and without registration does not assemble") {
        ModuleFactory::unregisterBlueprint("CepMeshInterconnect");
        EventQueue eq;
        ModuleFactory factory(&eq);
        REQUIRE(factory.instantiateAll(one_module("mesh", "CepMeshInterconnect")));
        auto* mesh = dynamic_cast<::tlm::cep::CepMeshInterconnect*>(factory.getInstance("mesh"));
        REQUIRE(mesh != nullptr);
        REQUIRE(mesh->template_path().empty());
        REQUIRE(mesh->getInternalFactory().getAllInstances().empty());
    }
}

// ---------------------------------------------------------------------------
// AC-6: hygiene — production zero default, fixture cleanup, --list-types baseline
// ---------------------------------------------------------------------------
TEST_CASE("D5 AC-6: module type guard cleanup and clean baseline",
          "[tlm_unit][blueprint][blueprint_registry]") {
    ensure_prod_registered();
    {
        ModuleTypeGuard guard("D5CleanupProbe");
        ModuleFactory::unregisterModule("D5CleanupProbe");
        ModuleFactory::registerModule<D5StatefulProbe>("D5CleanupProbe");
        const auto types = ModuleFactory::getRegisteredTypes();
        REQUIRE(std::find(types.begin(), types.end(), "D5CleanupProbe") != types.end());
    }
    const auto types = ModuleFactory::getRegisteredTypes();
    REQUIRE(std::find(types.begin(), types.end(), "D5CleanupProbe") == types.end());
    REQUIRE_FALSE(ModuleFactory::getBlueprint("CepMeshInterconnect").has_value());
}

// ---------------------------------------------------------------------------
// D5-GAP AC-1: ApuSoC explicit topologies win over registered default
// ---------------------------------------------------------------------------
TEST_CASE("D5-GAP AC-1: ApuSoC explicit topologies win over registered default",
          "[tlm_unit][blueprint][blueprint_registry]") {
    ensure_prod_registered();
    const std::string default_bp = source_path("configs/interconnect/cep_mesh_1x2.json");

    BlueprintGuard guard("ApuSoC");
    ModuleFactory::unregisterBlueprint("ApuSoC");
    ModuleFactory::registerBlueprint("ApuSoC", default_bp);

    json cpu_bp{{"modules", json::array({{{"name", "cpu"},
                                          {"type", "CpuCluster"},
                                          {"params", {{"num_cpus", 1}}}}})},
                {"connections", json::array()}};
    json gpu_bp{
        {"modules",
         json::array(
             {{{"name", "gpu"},
               {"type", "GpuCluster"},
               {"params",
                {{"gpc_count", 1},
                 {"tpc_per_gpc", 1},
                 {"cu_per_tpc", 1},
                 {"cu_template", source_path("configs/templates/compute_unit_v1.json")}}}}})},
        {"connections", json::array()}};
    TempJson cpu("gap_apu_cpu", cpu_bp);
    TempJson gpu("gap_apu_gpu", gpu_bp);

    EventQueue eq;
    ModuleFactory factory(&eq);
    REQUIRE(factory.instantiateAll(
        one_module("apu", "ApuSoC",
                   json{{"cpu_topology", cpu.str()}, {"gpu_topology", gpu.str()}})));
    auto* apu = dynamic_cast<cpptlm::tlm::ApuSoC*>(factory.getInstance("apu"));
    REQUIRE(apu != nullptr);

    auto* cpu_inst = dynamic_cast<CpuCluster*>(apu->getInternalInstance("cpu"));
    REQUIRE(cpu_inst != nullptr);
    REQUIRE(cpu_inst->num_cpus() == 1);

    auto* gpu_inst = dynamic_cast<cpptlm::tlm::GpuCluster*>(apu->getInternalInstance("gpu"));
    REQUIRE(gpu_inst != nullptr);
    REQUIRE(gpu_inst->gpc_count() == 1);

    REQUIRE(apu->cpu_topology() == cpu.str());
    REQUIRE(apu->gpu_topology() == gpu.str());
    REQUIRE(ModuleFactory::getBlueprint("ApuSoC") == std::optional<std::string>(default_bp));
}

// ---------------------------------------------------------------------------
// D5-GAP AC-2: non-string template values throw even with registered default
// ---------------------------------------------------------------------------
TEST_CASE("D5-GAP AC-2: non-string template values throw even with registered default",
          "[tlm_unit][blueprint][blueprint_registry]") {
    ensure_prod_registered();
    const std::string bp1 = source_path("configs/interconnect/cep_mesh_1x2.json");
    BlueprintGuard guard("CepMeshInterconnect");
    ModuleFactory::unregisterBlueprint("CepMeshInterconnect");
    ModuleFactory::registerBlueprint("CepMeshInterconnect", bp1);

    EventQueue eq;
    ::tlm::cep::CepMeshInterconnect mesh_null("mesh_null", &eq);
    REQUIRE_THROWS_AS(mesh_null.set_config(json{{"template", json(nullptr)}}),
                      cpptlm::ParamValidationError);
    REQUIRE(mesh_null.template_path().empty());
    REQUIRE(ModuleFactory::getBlueprint("CepMeshInterconnect") ==
            std::optional<std::string>(bp1));

    ::tlm::cep::CepMeshInterconnect mesh_obj("mesh_obj", &eq);
    REQUIRE_THROWS_AS(mesh_obj.set_config(json{{"template", json::object()}}),
                      cpptlm::ParamValidationError);
    REQUIRE(mesh_obj.template_path().empty());
    REQUIRE(ModuleFactory::getBlueprint("CepMeshInterconnect") ==
            std::optional<std::string>(bp1));
}

// ---------------------------------------------------------------------------
// D5-GAP AC-3: blueprint guard restores non-empty previous value
// ---------------------------------------------------------------------------
TEST_CASE("D5-GAP AC-3: blueprint guard restores non-empty previous value",
          "[tlm_unit][blueprint][blueprint_registry]") {
    const std::string type = "D5GapGuardRestoreType";
    ModuleFactory::unregisterBlueprint(type);
    // 外层失败安全清理：无论断言成败，测试结束都保证该 type 回到 nullopt。
    BlueprintGuard cleanup(type);

    ModuleFactory::registerBlueprint(type, "old.json");
    REQUIRE(ModuleFactory::getBlueprint(type) == std::optional<std::string>("old.json"));
    {
        BlueprintGuard guard(type);
        ModuleFactory::unregisterBlueprint(type);
        ModuleFactory::registerBlueprint(type, "new.json");
        REQUIRE(ModuleFactory::getBlueprint(type) == std::optional<std::string>("new.json"));
    }
    REQUIRE(ModuleFactory::getBlueprint(type) == std::optional<std::string>("old.json"));

    ModuleFactory::unregisterBlueprint(type);
    REQUIRE_FALSE(ModuleFactory::getBlueprint(type).has_value());
}
