// test/test_cep_experiment_sink.cc
// **实验 sink 通用面 + CEP collector** 的判据（change `cep-ssp-e2e-demo`）
//
//   SINK-1 注册表幂等 + `run_all_sinks` 按注册调用
//   SINK-2 `write_experiment_dir` 落两件且**字节稳定**（无时间戳 ⇒ 同输入同字节）
//   SINK-3 CEP collector：13 必纳全 `not-collected` + 逐项原因；`_measured` **恰**两项；
//          `hypothesis_id=H9` + `preregistration_deviation`；scope 含「运行期无 SSP 消费」
//   SINK-4 真实拓扑：生成物可装配 + 300 cycles 后**双向**计数各自 > 0（防加总假绿）
//
// ⚠️ 本文件**不产出**实验证据（证据由 `scripts/cep/ssp_e2e_run.sh` 用**仿真器**产出）；
//    这里只判 collector 与落盘的**形态与口径**。
//
// 作者: CppTLM Team / 日期: 2026-11-29
#include "catch_amalgamated.hpp"

#include <cstdint>
#include <filesystem>
#include <fstream>
#include <string>
#include <vector>

#include <nlohmann/json.hpp>

#include "chstream_register.hh"
#include "core/event_queue.hh"
#include "core/module_factory.hh"
#include "experiment/experiment_sink.hh"
#include "tlm/cep/e2e_metrics.hh"

namespace {

std::string read_all(const std::filesystem::path& p) {
    std::ifstream in(p, std::ios::binary);
    return std::string((std::istreambuf_iterator<char>(in)), std::istreambuf_iterator<char>());
}

}  // namespace

TEST_CASE("SINK-1 注册表幂等 + run_all_sinks 调用", "[cep][e2e][sink]") {
    static int calls = 0;
    auto fn = [](const ExperimentContext& ctx, nlohmann::json& m, nlohmann::json& c) {
        ++calls;
        m["total_cycles"] = ctx.total_cycles;
        c["simulation_mode"] = "functional";
    };
    register_experiment_sink("_sink1", fn);
    register_experiment_sink("_sink1", fn);  // 同名 ⇒ 覆盖，不重复

    ExperimentContext ctx;
    ctx.total_cycles = 11;
    nlohmann::json m = nlohmann::json::object();
    nlohmann::json c = nlohmann::json::object();
    run_all_sinks(ctx, m, c);
    REQUIRE(calls == 1);
    REQUIRE(m["total_cycles"] == 11);
    REQUIRE(c["simulation_mode"] == "functional");
}

TEST_CASE("SINK-2 落盘两件且字节稳定", "[cep][e2e][sink]") {
    const auto dir = std::filesystem::temp_directory_path() / "cep-exp-sink-test";
    std::filesystem::remove_all(dir);

    nlohmann::json m = {{"total_cycles", 3}, {"_measured", nlohmann::json::array({"total_cycles"})}};
    nlohmann::json c = {{"simulation_mode", "functional"}};
    write_experiment_dir(dir.string(), m, c);
    REQUIRE(std::filesystem::exists(dir / "metrics.json"));
    REQUIRE(std::filesystem::exists(dir / "simulation_config.json"));
    const auto first = read_all(dir / "metrics.json");

    write_experiment_dir(dir.string(), m, c);
    REQUIRE(read_all(dir / "metrics.json") == first);  // 无时间戳 ⇒ 字节相同

    // 目录里只有两件（⛔ 不留 .tmp）
    std::size_t n = 0;
    for (const auto& e : std::filesystem::directory_iterator(dir)) {
        (void)e;
        ++n;
    }
    REQUIRE(n == 2u);
    std::filesystem::remove_all(dir);
}

TEST_CASE("SINK-3 CEP collector 的口径", "[cep][e2e][sink]") {
    ExperimentContext ctx;  // 零实例 ⇒ 计数 0（形态判据，不依赖运行）
    nlohmann::json m = nlohmann::json::object();
    nlohmann::json c = nlohmann::json::object();
    cpptlm::cep::contribute_e2e_metrics(ctx, m, c);

    const char* const* keys = cpptlm::cep::required_metrics_13();
    for (int i = 0; i < 13; ++i) {
        INFO(keys[i]);
        if (std::string(keys[i]) == "total_cycles") {
            // `total_cycles` 是**实测项**（tick 数）⇒ ⛔ 不得写成 not-collected，
            // 且 ⛔ 不得在 `_not_collected` 里给它原因（三支判据：实测 / 未采集 / 漏声明）。
            REQUIRE(m["total_cycles"].is_number());
            REQUIRE_FALSE(m["_not_collected"].contains("total_cycles"));
            continue;
        }
        REQUIRE(m[keys[i]] == "not-collected");
        REQUIRE_FALSE(m["_not_collected"][keys[i]].get<std::string>().empty());
    }
    // `_measured` **恰**两项（⛔ 多一项即口径漂移）
    REQUIRE(m["_measured"].size() == 2u);
    REQUIRE(m["_measured"][0] == "total_cycles");
    REQUIRE(m["_measured"][1] == "protocol_path_msgs");
    // `protocol_path_msgs` 是**附加键**（不在 13 必纳内，也⛔ 不进 `_not_collected`）
    REQUIRE(m.contains("protocol_path_msgs"));
    REQUIRE_FALSE(m["_not_collected"].contains("protocol_path_msgs"));
    REQUIRE(m["observation_keys"].contains("protocol_path_msgs_by_direction"));

    REQUIRE(c["simulation_mode"] == "functional");
    REQUIRE(c["hypothesis_id"] == "H9");
    REQUIRE(c["preregistration_deviation"]["key"] == "total_cycles");
    const auto scope = c["verification_scope"].get<std::string>();
    REQUIRE(scope.find("运行期无 SSP 消费") != std::string::npos);
    REQUIRE(scope.find("非模型测得延迟") != std::string::npos);
    REQUIRE(scope.find("不承诺语义") != std::string::npos);
}

TEST_CASE("SINK-4 真实拓扑双向计数各自 > 0", "[cep][e2e][sink]") {
    const auto cfg_path = std::filesystem::path(CPPTLM_SOURCE_DIR) / "configs" / "cep_ssp_e2e.json";
    REQUIRE(std::filesystem::exists(cfg_path));

    REGISTER_ALL;
    std::ifstream in(cfg_path);
    REQUIRE(in.good());
    nlohmann::json cfg;
    in >> cfg;

    EventQueue eq;
    ModuleFactory factory(&eq);
    REQUIRE(factory.instantiateAll(cfg));  // 含装配闸（[IAG-09]/[IAG-10]）
    factory.startAllTicks();
    for (int i = 0; i < 300; ++i) eq.run(1);

    ExperimentContext ctx;
    ctx.total_cycles = 300;
    ctx.config_path = cfg_path.string();
    ctx.instances = &factory.getAllInstances();
    nlohmann::json m = nlohmann::json::object();
    nlohmann::json c = nlohmann::json::object();
    run_all_sinks(ctx, m, c);

    const auto& dir = m["observation_keys"]["protocol_path_msgs_by_direction"];
    INFO(dir.dump());
    REQUIRE(dir["requests_consumed"].get<std::uint64_t>() > 0u);  // 请求方向
    REQUIRE(dir["net_completions_in"].get<std::uint64_t>() > 0u); // 完成方向
    REQUIRE(m["protocol_path_msgs"].get<std::uint64_t>() ==
            dir["requests_consumed"].get<std::uint64_t>() +
                dir["net_completions_in"].get<std::uint64_t>());
    REQUIRE(m["total_cycles"].get<std::uint64_t>() == 300u);
}
