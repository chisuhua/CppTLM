// test/test_simmodule_infra_clusters.cc
// P4 基础设施 3 类集成测试
// 验证 CacheCluster + MemoryCluster + GpuNoC
// 参考: docs/superpowers/specs/2026-06-19-simmodule-complex-hierarchies-design.md §7.4
// 作者: Sisyphus / 日期: 2026-06-19
#include "chstream_register.hh"
#include "core/module_factory.hh"
#include "core/sim_module.hh"
#include "modules.hh"
#include "modules_cluster.hh"
#include "tlm_legacy/cluster/cache_cluster.hh"
#include "tlm_legacy/cluster/gpu_noc_cluster.hh"
#include "tlm_legacy/cluster/memory_cluster.hh"
#include "utils/json_includer.hh"
#include <catch2/catch_all.hpp>

using json = nlohmann::json;

namespace {
    auto _register_infra = []() {
        ModuleFactory::registerObject<MemoryTLM>("MemoryTLM");
        ModuleFactory::registerObject<tlm::RouterTLM>("RouterTLM");
        ModuleFactory::registerObject<ArbiterTLM<2>>("ArbiterTLM2");
        ModuleFactory::registerObject<ArbiterTLM<4>>("ArbiterTLM4");
        return 0;
    }();
} // namespace

TEST_CASE("CacheCluster auto-generates L1xN + L2", "[simmodule][infra]") {
    EventQueue eq;
    auto* cluster = new CacheCluster("cc0", &eq);
    json params = {{"l1_count", 2}, {"l1_size", "16KB"}, {"l2_size", "256KB"}};
    cluster->set_config(params);
    cluster->simulate_instantiate({});
    REQUIRE(cluster->getInternalFactory().getAllInstances().size() == 3);
    REQUIRE(cluster->getInternalInstance("l2") != nullptr);
    REQUIRE(cluster->getInternalInstance("l1_0") != nullptr);
    REQUIRE(cluster->getInternalInstance("l1_1") != nullptr);
    delete cluster;
}

TEST_CASE("MemoryCluster multi-channel", "[simmodule][infra]") {
    EventQueue eq;
    auto* mc = new MemoryCluster("mc0", &eq);
    // ⚠️ `memory_type` 已于 2026-11-18 落**态②**（无内存类型模型 ⇒ 写了即失败）⇒ 不再传
    json params = {{"channel_count", 4}, {"channel_size", "1GB"}};
    mc->set_config(params);
    REQUIRE(mc->get_module_type() == "MemoryCluster");
    mc->simulate_instantiate({});
    REQUIRE(mc->getInternalFactory().getAllInstances().size() == 5);
    REQUIRE(mc->getInternalInstance("arbiter") != nullptr);
    delete mc;
}

TEST_CASE("GpuNoC mesh 2x2 with 4 routers", "[simmodule][infra]") {
    EventQueue eq;
    auto* noc = new GpuNoC("noc0", &eq);
    json params = {{"mesh_size", 2}, {"routing", "XY"}};
    noc->set_config(params);
    REQUIRE(noc->get_module_type() == "GpuNoC");
    noc->simulate_instantiate({});
    REQUIRE(noc->getInternalFactory().getAllInstances().size() == 4);
    REQUIRE(noc->getInternalInstance("router_0") != nullptr);
    REQUIRE(noc->getInternalInstance("router_3") != nullptr);
    delete noc;
}

TEST_CASE("MemoryCluster channel_count=2 uses ArbiterTLM2", "[simmodule][infra][boundary]") {
    EventQueue eq;
    auto* mc = new MemoryCluster("mc", &eq);
    mc->set_config({{"channel_count", 2}});
    mc->simulate_instantiate({});
    // 期望 2 channel + 1 arbiter = 3 个
    REQUIRE(mc->getInternalFactory().getAllInstances().size() == 3);
    REQUIRE(mc->getInternalInstance("channel_0") != nullptr);
    REQUIRE(mc->getInternalInstance("channel_1") != nullptr);
    REQUIRE(mc->getInternalInstance("arbiter") != nullptr);
    delete mc;
}

TEST_CASE("GpuNoC mesh_size=3 generates 9 routers", "[simmodule][infra][boundary]") {
    EventQueue eq;
    auto* noc = new GpuNoC("noc", &eq);
    noc->set_config({{"mesh_size", 3}});
    noc->simulate_instantiate({});
    REQUIRE(noc->getInternalFactory().getAllInstances().size() == 9);
    REQUIRE(noc->getInternalInstance("router_0") != nullptr);
    REQUIRE(noc->getInternalInstance("router_8") != nullptr);
    REQUIRE(noc->getInternalInstance("router_9") == nullptr);
    delete noc;
}

TEST_CASE("CacheCluster l1_count=0 generates only L2", "[simmodule][infra][boundary]") {
    EventQueue eq;
    auto* cc = new CacheCluster("cc", &eq);
    cc->set_config({{"l1_count", 0}});
    cc->simulate_instantiate({});
    REQUIRE(cc->getInternalFactory().getAllInstances().size() == 1); // 仅 l2
    REQUIRE(cc->getInternalInstance("l2") != nullptr);
    REQUIRE(cc->getInternalInstance("l1_0") == nullptr);
    delete cc;
}

TEST_CASE("CacheCluster get_module_type returns CacheCluster", "[simmodule][infra]") {
    EventQueue eq;
    auto* cc = new CacheCluster("cc", &eq);
    REQUIRE(cc->get_module_type() == "CacheCluster");
    delete cc;
}
