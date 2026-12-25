// test/test_cep_ssp_l3_judgeability.cc
// **SSP 判定面上抛**（change `cep-ssp-l3-judgeability`）：引擎 judgeable 比特 +
// 生产 sink 四键写入 / participating 判据 / scope 条件化 / 多引擎 ssp_id 形态。
//
// 作者：CppTLM Team / 日期：2026-12-15
#include "catch_amalgamated.hpp"

#include <fstream>
#include <memory>
#include <stdexcept>
#include <string>
#include <unordered_map>
#include <vector>

#include <nlohmann/json.hpp>

#include "core/event_queue.hh"
#include "experiment/experiment_sink.hh"
#include "tlm_legacy/cep/cohif_responder.hh"
#include "tlm_legacy/cep/e2e_metrics.hh"
#include "tlm_legacy/cep/ssp_driven_protocol_engine.hh"
#include "tlm_legacy/cep/stub_cache_endpoint.hh"

using nlohmann::json;

namespace {

json read_json(const std::string& path) {
    std::ifstream in(path);
    if (!in) throw std::runtime_error("cannot open " + path);
    json j;
    in >> j;
    return j;
}

json ssp_doc_for(const std::string& id) {
    json doc = read_json("configs/cep/user/mesh_cap_ssp.json");
    if (id != "mesh_cap_ssp") doc["ssps"][0]["id"] = id;
    return doc;
}

json event_map_for(const std::string& id) {
    json m = read_json("configs/cep_event_maps/user/mesh_cap_ssp.events.json");
    if (id != "mesh_cap_ssp") {
        m["maps"][id] = m["maps"]["mesh_cap_ssp"];
        m["maps"].erase("mesh_cap_ssp");
    }
    return m;
}

json make_config(const std::vector<std::string>& ssp_ids) {
    json instances = json::array();
    json bridges = json::array();
    for (std::size_t i = 0; i < ssp_ids.size(); ++i) {
        const std::string pid = "inst" + std::to_string(i);
        instances.push_back({{"id", pid},
                             {"family", "user-defined"},
                             {"protocol_version", "user:" + ssp_ids[i]}});
        bridges.push_back({{"name", "cohif_noc"},
                           {"protocol_instance", pid},
                           {"bridge_id", static_cast<int>(i + 1)},
                           {"modules", json::array({"ssp" + std::to_string(i)})}});
    }
    return json{{"cep", {{"protocol_instances", {{"instances", instances}}},
                         {"bridges", bridges}}}};
}

struct SinkFixture {
    EventQueue eq;
    std::unordered_map<std::string, std::unique_ptr<SimObject>> instances;
    json config;
    json metrics = json::object();
    json sim = json::object();
};

}  // namespace

TEST_CASE("[cep][ssp][l3][judgeability] 引擎搬运 judgeable 比特（洞命中 ⇒ false）",
          "[cep][ssp][l3][judgeability]") {
    json doc = ssp_doc_for("mesh_cap_ssp");
    doc["ssps"][0]["transition"][0][0] = nullptr;  // none × Cap 置空洞
    json map = event_map_for("mesh_cap_ssp");
    tlm::cep::SspDrivenProtocolEngine eng("ssp0", nullptr);
    REQUIRE(eng.set_ssp_tables(doc, map, "mesh_cap_ssp"));
    REQUIRE(eng.judgeable());
    eng.on_request(0x1000, tlm::cep::Perm::READ, 1);
    REQUIRE(eng.violations() > 0u);
    REQUIRE_FALSE(eng.judgeable());
}

TEST_CASE("[cep][ssp][l3][judgeability] sink 写四键：洞命中 ⇒ undecidable ∧ v>0 ∧ false",
          "[cep][ssp][l3][judgeability]") {
    SinkFixture f;
    f.config = make_config({"mesh_cap_ssp"});
    f.instances["w"] = std::make_unique<tlm::cep::StubCacheEndpointTLM>("w", &f.eq);
    f.instances["home"] = std::make_unique<tlm::cep::CohIfResponderTLM>("home", &f.eq);
    json doc = ssp_doc_for("mesh_cap_ssp");
    doc["ssps"][0]["transition"][0][0] = nullptr;
    auto eng = std::make_unique<tlm::cep::SspDrivenProtocolEngine>("ssp0", &f.eq);
    REQUIRE(eng->set_ssp_tables(doc, event_map_for("mesh_cap_ssp"), "mesh_cap_ssp"));
    eng->on_request(0x1000, tlm::cep::Perm::READ, 1);
    f.instances["ssp0"] = std::move(eng);

    ExperimentContext ctx;
    ctx.total_cycles = 300;
    ctx.instances = &f.instances;
    ctx.config = &f.config;
    cpptlm::cep::contribute_e2e_metrics(ctx, f.metrics, f.sim);

    REQUIRE(f.metrics["judgeability"] == "undecidable");
    REQUIRE(f.metrics["ssp_violations"].get<std::uint64_t>() > 0u);
    REQUIRE(f.metrics["ssp_judgeable"] == false);
    REQUIRE(f.metrics["ssp_id"] == "mesh_cap_ssp");
}

TEST_CASE("[cep][ssp][l3][judgeability] sink 写四键：仅 flow 未声明 ⇒ undecidable ∧ v==0 ∧ true",
          "[cep][ssp][l3][judgeability]") {
    SinkFixture f;
    f.config = make_config({"mesh_cap_ssp"});
    f.instances["w"] = std::make_unique<tlm::cep::StubCacheEndpointTLM>("w", &f.eq);
    f.instances["home"] = std::make_unique<tlm::cep::CohIfResponderTLM>("home", &f.eq);
    json map = event_map_for("mesh_cap_ssp");
    map["maps"]["mesh_cap_ssp"].erase("request");
    auto eng = std::make_unique<tlm::cep::SspDrivenProtocolEngine>("ssp0", &f.eq);
    REQUIRE(eng->set_ssp_tables(ssp_doc_for("mesh_cap_ssp"), map, "mesh_cap_ssp"));
    eng->on_request(0x1000, tlm::cep::Perm::READ, 1);
    f.instances["ssp0"] = std::move(eng);

    ExperimentContext ctx;
    ctx.total_cycles = 300;
    ctx.instances = &f.instances;
    ctx.config = &f.config;
    cpptlm::cep::contribute_e2e_metrics(ctx, f.metrics, f.sim);

    REQUIRE(f.metrics["judgeability"] == "undecidable");
    REQUIRE(f.metrics["ssp_violations"].get<std::uint64_t>() == 0u);
    REQUIRE(f.metrics["ssp_judgeable"] == true);
    REQUIRE(f.metrics["ssp_exit_classes"]["flow_undeclared"].get<std::uint64_t>() > 0u);
    REQUIRE(f.metrics.dump().find("洞") == std::string::npos);
}

TEST_CASE("[cep][ssp][l3][judgeability] 空事件序列 / 未注入 ⇒ 不计 undecidable",
          "[cep][ssp][l3][judgeability]") {
    SinkFixture f;
    f.config = make_config({"mesh_cap_ssp"});
    f.instances["w"] = std::make_unique<tlm::cep::StubCacheEndpointTLM>("w", &f.eq);
    f.instances["home"] = std::make_unique<tlm::cep::CohIfResponderTLM>("home", &f.eq);
    auto eng = std::make_unique<tlm::cep::SspDrivenProtocolEngine>("ssp0", &f.eq);
    REQUIRE(eng->set_ssp_tables(ssp_doc_for("mesh_cap_ssp"),
                                event_map_for("mesh_cap_ssp"), "mesh_cap_ssp"));
    // request.none = []（合法 no-op）⇒ empty_sequence > 0，但不算不可判
    eng->on_request(0x1000, tlm::cep::Perm::NONE, 1);
    REQUIRE(eng->empty_sequence() > 0u);
    REQUIRE(eng->judgeable());
    f.instances["ssp0"] = std::move(eng);

    ExperimentContext ctx;
    ctx.total_cycles = 300;
    ctx.instances = &f.instances;
    ctx.config = &f.config;
    cpptlm::cep::contribute_e2e_metrics(ctx, f.metrics, f.sim);
    REQUIRE(f.metrics["judgeability"] == "judged");
    REQUIRE(f.metrics["ssp_judgeable"] == true);
    REQUIRE(f.metrics["ssp_violations"].get<std::uint64_t>() == 0u);

    // 未注入引擎（ready()==false）不进 participating ⇒ 四键不写
    SinkFixture g;
    g.config = make_config({"mesh_cap_ssp"});
    g.instances["w"] = std::make_unique<tlm::cep::StubCacheEndpointTLM>("w", &g.eq);
    g.instances["home"] = std::make_unique<tlm::cep::CohIfResponderTLM>("home", &g.eq);
    auto unready = std::make_unique<tlm::cep::SspDrivenProtocolEngine>("ssp0", &g.eq);
    unready->mark_not_injected();
    g.instances["ssp0"] = std::move(unready);
    ExperimentContext gctx;
    gctx.total_cycles = 300;
    gctx.instances = &g.instances;
    gctx.config = &g.config;
    cpptlm::cep::contribute_e2e_metrics(gctx, g.metrics, g.sim);
    REQUIRE_FALSE(g.metrics.contains("judgeability"));
    REQUIRE_FALSE(g.metrics.contains("ssp_violations"));
}

TEST_CASE("[cep][ssp][l3][judgeability] 零 dispatch ⇒ vacuous judged + scope「样本未触达」",
          "[cep][ssp][l3][judgeability]") {
    SinkFixture f;
    f.config = make_config({"mesh_cap_ssp"});
    f.instances["w"] = std::make_unique<tlm::cep::StubCacheEndpointTLM>("w", &f.eq);
    f.instances["home"] = std::make_unique<tlm::cep::CohIfResponderTLM>("home", &f.eq);
    auto eng = std::make_unique<tlm::cep::SspDrivenProtocolEngine>("ssp0", &f.eq);
    REQUIRE(eng->set_ssp_tables(ssp_doc_for("mesh_cap_ssp"),
                                event_map_for("mesh_cap_ssp"), "mesh_cap_ssp"));
    f.instances["ssp0"] = std::move(eng);

    ExperimentContext ctx;
    ctx.total_cycles = 300;
    ctx.instances = &f.instances;
    ctx.config = &f.config;
    cpptlm::cep::contribute_e2e_metrics(ctx, f.metrics, f.sim);

    REQUIRE(f.metrics["judgeability"] == "judged");
    REQUIRE(f.metrics["ssp_judgeable"] == true);
    const std::string scope = f.metrics["verification_scope"].get<std::string>();
    REQUIRE(scope.find("运行期被消费") != std::string::npos);
    REQUIRE(scope.find("运行期无 SSP 消费") == std::string::npos);
    REQUIRE(scope.find("样本未触达") != std::string::npos);
}

TEST_CASE("[cep][ssp][l3][judgeability] 无引擎 ⇒ 四键不写 + scope 逐字保持「运行期无 SSP 消费」",
          "[cep][ssp][l3][judgeability]") {
    SinkFixture f;
    f.config = make_config({"mesh_cap_ssp"});
    f.instances["w"] = std::make_unique<tlm::cep::StubCacheEndpointTLM>("w", &f.eq);
    f.instances["home"] = std::make_unique<tlm::cep::CohIfResponderTLM>("home", &f.eq);

    ExperimentContext ctx;
    ctx.total_cycles = 300;
    ctx.instances = &f.instances;
    ctx.config = &f.config;
    cpptlm::cep::contribute_e2e_metrics(ctx, f.metrics, f.sim);

    for (const char* k : {"judgeability", "ssp_id", "ssp_violations", "ssp_judgeable"}) {
        REQUIRE_FALSE(f.metrics.contains(k));
    }
    const std::string scope = f.metrics["verification_scope"].get<std::string>();
    REQUIRE(scope.find("运行期无 SSP 消费") != std::string::npos);
    REQUIRE(scope.find("运行期被消费") == std::string::npos);
}

TEST_CASE("[cep][ssp][l3][judgeability] 多 distinct ssp_id ⇒ 不写 ssp_id、另三键照写",
          "[cep][ssp][l3][judgeability]") {
    SinkFixture f;
    f.config = make_config({"mesh_cap_ssp", "other_ssp"});
    f.instances["w"] = std::make_unique<tlm::cep::StubCacheEndpointTLM>("w", &f.eq);
    f.instances["home"] = std::make_unique<tlm::cep::CohIfResponderTLM>("home", &f.eq);
    auto ea = std::make_unique<tlm::cep::SspDrivenProtocolEngine>("ssp0", &f.eq);
    REQUIRE(ea->set_ssp_tables(ssp_doc_for("mesh_cap_ssp"),
                               event_map_for("mesh_cap_ssp"), "mesh_cap_ssp"));
    auto eb = std::make_unique<tlm::cep::SspDrivenProtocolEngine>("ssp1", &f.eq);
    REQUIRE(eb->set_ssp_tables(ssp_doc_for("other_ssp"),
                               event_map_for("other_ssp"), "other_ssp"));
    eb->on_request(0x1000, tlm::cep::Perm::READ, 1);
    f.instances["ssp0"] = std::move(ea);
    f.instances["ssp1"] = std::move(eb);

    ExperimentContext ctx;
    ctx.total_cycles = 300;
    ctx.instances = &f.instances;
    ctx.config = &f.config;
    cpptlm::cep::contribute_e2e_metrics(ctx, f.metrics, f.sim);

    REQUIRE_FALSE(f.metrics.contains("ssp_id"));
    REQUIRE(f.metrics.contains("ssp_violations"));
    REQUIRE(f.metrics.contains("ssp_judgeable"));
    REQUIRE(f.metrics.contains("judgeability"));
    REQUIRE(f.metrics["judgeability"] == "judged");
}
