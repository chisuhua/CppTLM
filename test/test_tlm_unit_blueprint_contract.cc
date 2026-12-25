// test/test_tlm_unit_blueprint_contract.cc
// 蓝图契约校验（doc16 §3.3 / V16-4）的运行时判据：
//   三个蓝图加载入口（ComputeCluster / CepMeshInterconnect / ApuSoC）
//   对「缺 modules / 非数组 / 空数组 / 含 outputs / 含 inputs」均 fail-loud，
//   且错误消息包含蓝图路径；合法蓝图正控正常装配。
//
// 作者: CppTLM Team / 日期: 2026-12-16
#include <catch2/catch_all.hpp>

#include "chstream_register.hh"
#include "core/event_queue.hh"
#include "tlm_legacy/cep/cep_mesh_interconnect.hh"
#include "tlm_legacy/cluster/apu_soc.hh"
#include "tlm_legacy/cluster/compute_cluster.hh"
#include "utils/blueprint_contract.hh"

#include <nlohmann/json.hpp>

#include <cstdio>
#include <exception>
#include <filesystem>
#include <fstream>
#include <memory>
#include <string>
#include <utility>
#include <vector>

#include <unistd.h>

using json = nlohmann::json;

namespace {

    namespace fs = std::filesystem;

    /// 临时蓝图文件（唯一名 + 析构清理）
    struct TempJson {
        fs::path path;

        TempJson(const std::string& tag, const json& content) {
            static int counter = 0;
            path =
                fs::temp_directory_path() / ("cpptlm_blueprint_" + std::to_string(::getpid()) +
                                             "_" + tag + "_" + std::to_string(counter++) + ".json");
            std::ofstream out(path, std::ios::binary | std::ios::trunc);
            out << content.dump();
        }

        ~TempJson() {
            std::error_code ec;
            fs::remove(path, ec);
        }

        TempJson(const TempJson&) = delete;
        TempJson& operator=(const TempJson&) = delete;

        std::string str() const {
            return path.string();
        }
    };

    std::string source_path(const std::string& rel) {
        return (fs::path(CPPTLM_SOURCE_DIR) / rel).string();
    }

    json valid_blueprint() {
        return json{{"modules", json::array({{{"name", "leaf"}, {"type", "CacheTLM"}}})},
                    {"connections", json::array()}};
    }

    /// 5 类违例 × 各自 tag
    std::vector<std::pair<std::string, json>> invalid_blueprints() {
        return {
            {"missing_modules", json{{"connections", json::array()}}},
            {"modules_not_array", json{{"modules", json::object()}}},
            {"empty_modules", json{{"modules", json::array()}, {"connections", json::array()}}},
            {"has_outputs", json{{"modules", valid_blueprint()["modules"]},
                                 {"connections", json::array()},
                                 {"outputs", json::array()}}},
            {"has_inputs", json{{"modules", valid_blueprint()["modules"]},
                                {"connections", json::array()},
                                {"inputs", json::array()}}},
        };
    }

    /// 执行并返回异常消息；未抛返回空串。
    template <typename Fn> std::string capture_error(Fn&& fn) {
        try {
            fn();
        } catch (const std::exception& e) {
            return e.what();
        }
        return "";
    }

    void check_compute_cluster(const std::string& tag, const json& bad) {
        TempJson f(tag, bad);
        EventQueue eq;
        auto cluster = std::make_unique<ComputeCluster>("c", &eq);
        cluster->set_config({{"cu_template", f.str()}, {"cu_count", 1}});
        std::string err = capture_error([&] { cluster->simulate_instantiate(json::object()); });
        INFO("entry=ComputeCluster tag=" << tag << " path=" << f.str());
        REQUIRE_FALSE(err.empty());
        REQUIRE(err.find(f.str()) != std::string::npos);
    }

    void check_cep_mesh(const std::string& tag, const json& bad) {
        TempJson f(tag, bad);
        EventQueue eq;
        auto mesh = std::make_unique<tlm::cep::CepMeshInterconnect>("fabric", &eq);
        mesh->set_config({{"template", f.str()}});
        std::string err = capture_error([&] { mesh->simulate_instantiate(json::object()); });
        INFO("entry=CepMeshInterconnect tag=" << tag << " path=" << f.str());
        REQUIRE_FALSE(err.empty());
        REQUIRE(err.find(f.str()) != std::string::npos);
    }

    void check_apu_soc(const std::string& tag, const json& bad, const std::string& key) {
        TempJson f(tag, bad);
        EventQueue eq;
        auto soc = std::make_unique<cpptlm::tlm::ApuSoC>("apu", &eq);
        soc->set_config({{key, f.str()}});
        std::string err = capture_error([&] { soc->simulate_instantiate(json::object()); });
        INFO("entry=ApuSoC tag=" << tag << " key=" << key << " path=" << f.str());
        REQUIRE_FALSE(err.empty());
        REQUIRE(err.find(f.str()) != std::string::npos);
    }

} // namespace

TEST_CASE("blueprint base helper: load_blueprint + copy_blueprint_instances",
          "[tlm_unit][blueprint]") {
    json bp_json = json{{"modules", json::array({
                                        {{"name", "a"}, {"type", "CacheTLM"}},
                                        {{"name", "b"}, {"type", "CacheTLM"}},
                                    })},
                        {"connections", json::array()}};
    TempJson f("helper_valid", bp_json);
    const json bp = cpptlm::blueprint::load_blueprint(f.str());
    REQUIRE(bp.contains("modules"));
    REQUIRE(bp["modules"].size() == 2);

    const json params = {{"cu_template", ""}, {"cu_count", 0}};
    const json copies =
        cpptlm::blueprint::copy_blueprint_instances(bp, "cu", 2, "ComputeCluster", params);
    REQUIRE(copies.is_array());
    REQUIRE(copies.size() == 2);
    REQUIRE(copies[0]["name"] == "cu0");
    REQUIRE(copies[1]["name"] == "cu1");
    REQUIRE(copies[0]["type"] == "ComputeCluster");
    REQUIRE(copies[0]["params"] == params);
    REQUIRE(copies[0]["modules"].size() == 2);
    REQUIRE(copies[1]["modules"].size() == 2);
    REQUIRE(copies[0]["connections"].is_array());
    REQUIRE(copies[0]["connections"].empty());

    // 负控：缺 modules 的蓝图交给 copy helper ⇒ 抛（不会产出空/半成品）
    const json bad = {{"connections", json::array()}};
    REQUIRE_THROWS_AS(
        cpptlm::blueprint::copy_blueprint_instances(bad, "cu", 1, "ComputeCluster", params),
        std::runtime_error);
}

TEST_CASE("ComputeCluster empty cu_template early-return and cu_count clamp preserved",
          "[tlm_unit][blueprint]") {
    EventQueue eq;
    auto cluster = std::make_unique<ComputeCluster>("c", &eq);
    cluster->set_config({{"cu_count", 100}});
    REQUIRE(cluster->cu_count() == 64); // 上界钳位保持
    cluster->set_config({{"cu_count", 0}});
    REQUIRE(cluster->cu_count() == 1); // 下界钳位保持
    // 无 cu_template（子 ComputeCluster 形态）⇒ 早退，不装配 cu* 实例
    REQUIRE_NOTHROW(cluster->simulate_instantiate(json::object()));
    REQUIRE(cluster->getInternalInstance("cu0") == nullptr);
}

TEST_CASE("ComputeCluster rejects invalid blueprints and reports path", "[tlm_unit][blueprint]") {
    for (const auto& [tag, bad] : invalid_blueprints()) {
        check_compute_cluster(tag, bad);
    }
}

TEST_CASE("CepMeshInterconnect rejects invalid blueprints and reports path",
          "[tlm_unit][blueprint]") {
    for (const auto& [tag, bad] : invalid_blueprints()) {
        check_cep_mesh(tag, bad);
    }
}

TEST_CASE("ApuSoC rejects invalid cpu_topology/gpu_topology blueprints and reports path",
          "[tlm_unit][blueprint]") {
    for (const std::string key : {"cpu_topology", "gpu_topology"}) {
        for (const auto& [tag, bad] : invalid_blueprints()) {
            check_apu_soc(tag, bad, key);
        }
    }
}

TEST_CASE("Valid blueprints still assemble across all three entry points",
          "[tlm_unit][blueprint]") {
    SECTION("ComputeCluster") {
        TempJson f("valid_cc", valid_blueprint());
        EventQueue eq;
        auto cluster = std::make_unique<ComputeCluster>("c", &eq);
        cluster->set_config({{"cu_template", f.str()}, {"cu_count", 2}});
        REQUIRE_NOTHROW(cluster->simulate_instantiate(json::object()));
        REQUIRE(cluster->getInternalInstance("cu0") != nullptr);
        REQUIRE(cluster->getInternalInstance("cu1") != nullptr);
    }

    SECTION("CepMeshInterconnect (existing configs/interconnect blueprint)") {
        EventQueue eq;
        auto mesh = std::make_unique<tlm::cep::CepMeshInterconnect>("fabric", &eq);
        mesh->set_config({{"template", source_path("configs/interconnect/cep_mesh_1x2.json")}});
        REQUIRE_NOTHROW(mesh->simulate_instantiate(json::object()));
        REQUIRE(mesh->getInternalInstance("r00") != nullptr);
        REQUIRE(mesh->getInternalInstance("r01") != nullptr);
    }

    SECTION("ApuSoC") {
        // ApuSoC 把蓝图 modules[0] 包装成 cpu/gpu 容器条目 ⇒ 蓝图首项须是集群条目
        // （gpu 的 cu_template 用绝对路径，避免依赖测试 CWD）。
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
        TempJson cpu("valid_apu_cpu", cpu_bp);
        TempJson gpu("valid_apu_gpu", gpu_bp);
        EventQueue eq;
        auto soc = std::make_unique<cpptlm::tlm::ApuSoC>("apu", &eq);
        soc->set_config({{"cpu_topology", cpu.str()}, {"gpu_topology", gpu.str()}});
        REQUIRE_NOTHROW(soc->simulate_instantiate(json::object()));
        REQUIRE(soc->getInternalInstance("cpu") != nullptr);
        REQUIRE(soc->getInternalInstance("gpu") != nullptr);
    }
}
