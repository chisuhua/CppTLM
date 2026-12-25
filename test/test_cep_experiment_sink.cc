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
#include "tlm_legacy/cep/e2e_metrics.hh"

namespace {

std::string read_all(const std::filesystem::path& p) {
    std::ifstream in(p, std::ios::binary);
    return std::string((std::istreambuf_iterator<char>(in)), std::istreambuf_iterator<char>());
}

}  // namespace

TEST_CASE("SINK-1 注册表幂等 + run_all_sinks 调用", "[cep][e2e][sink]") {
    static int calls = 0;
    // ⚠️ 断言只钉**本 sink 独有**的键（`_sink1_calls`）：`run_all_sinks` 同时会调起
    //    全局已注册的 CEP sink ⇒ 用 `total_cycles` / `simulation_mode` 这类键做断言，
    //    结论会由两个 sink 共同满足 ⇒ 隔离性归零。
    auto fn = [](const ExperimentContext& ctx, nlohmann::json& m, nlohmann::json& c) {
        ++calls;
        m["_sink1_calls"] = calls;
        c["_sink1_mode"] = "functional";
        (void)ctx;
    };
    register_experiment_sink("_sink1", fn);
    register_experiment_sink("_sink1", fn);  // 同名 ⇒ 覆盖，不重复

    ExperimentContext ctx;
    ctx.total_cycles = 11;
    nlohmann::json m = nlohmann::json::object();
    nlohmann::json c = nlohmann::json::object();
    run_all_sinks(ctx, m, c);
    REQUIRE(calls == 1);
    REQUIRE(m["_sink1_calls"] == 1);   // 本 sink 独有键 ⇒ 幂等（注册两次只调一次）
    REQUIRE(c["_sink1_mode"] == "functional");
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

TEST_CASE("SINK-3a CEP collector：不适用 ⇒ 只写 absent 标记", "[cep][e2e][sink]") {
    // ⚠️ 适用性谓词（critic BLOCKER-1）：无 config / 无本装置 ⇒ ⛔ 不得写任何
    //    档位 / 预登记 / 实测键（否则对别的 run 是**假陈述**）。
    ExperimentContext ctx;  // config = nullptr，instances = nullptr
    nlohmann::json m = nlohmann::json::object();
    nlohmann::json c = nlohmann::json::object();
    cpptlm::cep::contribute_e2e_metrics(ctx, m, c);

    REQUIRE(m["cep_e2e_device"] == "absent");
    REQUIRE(c["cep_e2e_device"] == "absent");
    REQUIRE_FALSE(m.contains("_measured"));
    REQUIRE_FALSE(m.contains("protocol_path_msgs"));
    REQUIRE_FALSE(m.contains("total_cycles"));
    REQUIRE_FALSE(c.contains("hypothesis_id"));
    REQUIRE_FALSE(c.contains("verification_scope"));
    REQUIRE_FALSE(c.contains("simulation_mode"));
}

TEST_CASE("SINK-4 真实拓扑：谓词成立 ⇒ 完整口径 + 双向计数各自 > 0", "[cep][e2e][sink]") {
    const auto cfg_path = std::filesystem::path(CPPTLM_SOURCE_DIR) / "configs" / "cep_ssp_e2e.json";
    REQUIRE(std::filesystem::exists(cfg_path));
    std::ifstream in(cfg_path);
    REQUIRE(in.good());
    nlohmann::json cfg;
    in >> cfg;

    REGISTER_ALL;
    EventQueue eq;
    ModuleFactory factory(&eq);
    REQUIRE(factory.instantiateAll(cfg));  // 含装配闸（[IAG-09]/[IAG-10]）
    factory.startAllTicks();
    for (int i = 0; i < 300; ++i) eq.run(1);

    ExperimentContext ctx;
    ctx.total_cycles = 300;
    ctx.config_path = cfg_path.string();
    ctx.instances = &factory.getAllInstances();
    ctx.config = &cfg;
    nlohmann::json m = nlohmann::json::object();
    nlohmann::json c = nlohmann::json::object();
    run_all_sinks(ctx, m, c);

    // ① 谓词成立
    REQUIRE(m["cep_e2e_device"] == "present");
    REQUIRE(c["cep_e2e_device"] == "present");

    // ② 13 必纳：`total_cycles` 实测，其余 12 项 not-collected + 逐项原因
    const char* const* keys = cpptlm::cep::required_metrics_13();
    for (int i = 0; i < 13; ++i) {
        INFO(keys[i]);
        if (std::string(keys[i]) == "total_cycles") {
            REQUIRE(m["total_cycles"].is_number());
            REQUIRE_FALSE(m["_not_collected"].contains("total_cycles"));
            continue;
        }
        REQUIRE(m[keys[i]] == "not-collected");
        REQUIRE_FALSE(m["_not_collected"][keys[i]].get<std::string>().empty());
    }

    // ③ `_measured` 恰两项；`protocol_path_msgs` 是附加键（⛔ 不进 `_not_collected`）
    REQUIRE(m["_measured"].size() == 2u);
    REQUIRE(m["_measured"][0] == "total_cycles");
    REQUIRE(m["_measured"][1] == "protocol_path_msgs");
    REQUIRE(m.contains("protocol_path_msgs"));
    REQUIRE_FALSE(m["_not_collected"].contains("protocol_path_msgs"));

    // ④ 双向计数各自 > 0（防 `emit_completions:false` 时加总仍绿）
    const auto& dir = m["observation_keys"]["protocol_path_msgs_by_direction"];
    INFO(dir.dump());
    REQUIRE(dir["requests_consumed"].get<std::uint64_t>() > 0u);
    REQUIRE(dir["net_completions_in"].get<std::uint64_t>() > 0u);
    REQUIRE(m["protocol_path_msgs"].get<std::uint64_t>() ==
            dir["requests_consumed"].get<std::uint64_t>() +
                dir["net_completions_in"].get<std::uint64_t>());
    REQUIRE(m["total_cycles"].get<std::uint64_t>() == 300u);

    // ⑤ 档位声明 + 预登记偏离
    REQUIRE(c["simulation_mode"] == "functional");
    REQUIRE(c["hypothesis_id"] == "H9");
    REQUIRE(c["preregistration_deviation"]["key"] == "total_cycles");
    const auto scope = c["verification_scope"].get<std::string>();
    REQUIRE(scope.find("运行期无 SSP 消费") != std::string::npos);
    REQUIRE(scope.find("非模型测得延迟") != std::string::npos);
    REQUIRE(scope.find("不承诺语义") != std::string::npos);
}

TEST_CASE("SINK-5 有端点但**无** user-defined 绑定 ⇒ 仍判 absent（BLOCKER-1 回归）",
          "[cep][e2e][sink]") {
    // ⚠️ `configs/cep_chi_rnf_e2e_a.json` **同样**含 StubCacheEndpointTLM + CohIfResponderTLM
    //    ⇒ 只判「两端在场」会把普通 E2E run 贴上「SSP 档 0」标签（对它是假陈述）。
    const auto cfg_path = std::filesystem::path(CPPTLM_SOURCE_DIR) / "configs" / "cep_chi_rnf_e2e_a.json";
    REQUIRE(std::filesystem::exists(cfg_path));
    std::ifstream in(cfg_path);
    REQUIRE(in.good());
    nlohmann::json cfg;
    in >> cfg;

    REGISTER_ALL;
    EventQueue eq;
    ModuleFactory factory(&eq);
    REQUIRE(factory.instantiateAll(cfg));
    factory.startAllTicks();
    for (int i = 0; i < 50; ++i) eq.run(1);

    ExperimentContext ctx;
    ctx.total_cycles = 50;
    ctx.instances = &factory.getAllInstances();
    ctx.config = &cfg;
    nlohmann::json m = nlohmann::json::object();
    nlohmann::json c = nlohmann::json::object();
    run_all_sinks(ctx, m, c);

    REQUIRE(m["cep_e2e_device"] == "absent");
    REQUIRE_FALSE(m.contains("_measured"));      // ⛔ 不写实测声明
    REQUIRE_FALSE(m.contains("protocol_path_msgs"));
    REQUIRE_FALSE(c.contains("hypothesis_id"));  // ⛔ 不绑 H9
    REQUIRE_FALSE(c.contains("verification_scope"));
    REQUIRE_FALSE(c.contains("simulation_mode"));
}
