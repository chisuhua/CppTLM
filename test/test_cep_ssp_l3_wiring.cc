// test/test_cep_ssp_l3_wiring.cc
// **SSP 运行期消费（L3 · S1 机制侧）** 的装配层判据（change `cep-ssp-l3-wiring`）
//
// 覆盖（对应 improvement 的 AC）：
//   · 引擎 param 声明（读取即声明）⇒ 消除「参数被静默忽略」
//   · 准入表登记 ⇒ 未知键装配期失败
//   · `DeclaredInstance` 解析 `protocol_version`（装配期形态判定的前提）
//   · 四类出口逐类可分（计数两两不重合）
//   · 注入 fail-closed（`event_map` 缺该 `ssp_id` ⇒ 装配红）
//   · 跨一致性（`params.ssp_id` ≠ 实例 `user:<ssp-id>` ⇒ 装配红）
//   · 零回归守护（repo-derived SSP 引擎**不被**注入 ⇒ `configs/cep_ssp_soc_minimal.json` 仍绿）
//
// ⚠️ 路径类参数（`event_map_ref`）按 **CWD** 解析（与 `load_instance_assembly_inputs`
//    同一口径）⇒ 本测试须从**仓根**运行（与既有 `test_cep_*` 族一致）。
//
// 作者：CppTLM Team / 日期：2026-11-30
#include "catch_amalgamated.hpp"

#include <fstream>
#include <string>

#include <nlohmann/json.hpp>

#include "core/event_queue.hh"
#include "core/module_factory.hh"
#include "core/param_admission.hh"
#include "tlm_legacy/cep/channel_dependency_graph.hh"
#include "tlm_legacy/cep/ssp_driven_protocol_engine.hh"

using nlohmann::json;

namespace {

constexpr const char* kUserEventMap = "configs/cep_event_maps/user/mesh_cap_ssp.events.json";
constexpr const char* kUserSspId = "mesh_cap_ssp";

bool read_json(const std::string& path, json& out) {
    std::ifstream in(path);
    if (!in) return false;
    in >> out;
    return true;
}

/// 单引擎 + user-defined 桥 的最小装配 config（引擎的 `ssp_id` 可注入）。
/// ⚠️ `connections` 必须显式给（`ModuleFactory::validateConfig` 要求每层含该数组 ——
///    与 `test_minimal_dgpu_soc_e2e.cc:80` / `test_minimal_soc_driver_visible_e2e.cc:68`
///    的「schema 补齐」同源；缺它会在 Step 0 被拒，且**只走 DPRINTF** ⇒ 静默 false）。
json minimal_config(const std::string& engine_ssp_id, const std::string& event_map_ref) {
    return json{
        {"modules", json::array({{{"name", "ssp0"},
                                  {"type", "SspDrivenProtocolEngine"},
                                  {"params", {{"ssp_id", engine_ssp_id},
                                              {"event_map_ref", event_map_ref}}}}})},
        {"connections", json::array()},
        {"cep", {{"protocol_instances", "configs/cep_instances/e2e.json"},
                 {"ssps", "configs/cep"},
                 {"bridges", json::array({{{"name", "cohif_noc"},
                                           {"protocol_instance", "mesh_cap"},
                                           {"bridge_id", 1},
                                           {"modules", json::array({"ssp0"})}}})}}},
    };
}

}  // namespace

TEST_CASE("[cep][ssp][l3] 引擎 param 声明：读取即声明（ssp_id / event_map_ref）", "[cep][ssp][l3]") {
    tlm::cep::SspDrivenProtocolEngine eng("ssp0", nullptr);
    eng.set_config(json{{"ssp_id", kUserSspId}, {"event_map_ref", kUserEventMap}});
    REQUIRE(eng.ssp_id() == kUserSspId);
    REQUIRE(eng.event_map_ref() == kUserEventMap);
}

TEST_CASE("[cep][ssp][l3] 准入表登记 ⇒ 未知键装配期失败", "[cep][ssp][l3]") {
    REQUIRE(cpptlm::is_param_admitted("SspDrivenProtocolEngine"));
    // 准入 ⇒ 未知键检查生效（消除「写了等于没写」）
    tlm::cep::SspDrivenProtocolEngine eng("ssp0", nullptr);
    REQUIRE_THROWS_AS(eng.set_config(json{{"ssp_id", kUserSspId},
                                          {"event_map_ref", kUserEventMap},
                                          {"ssp_idd", "typo"}}),
                      cpptlm::ParamValidationError);
}

TEST_CASE("[cep][ssp][l3] DeclaredInstance 解析 protocol_version", "[cep][ssp][l3]") {
    const json j{{"instances", json::array({{{"id", "mesh_cap"},
                                             {"family", "user-defined"},
                                             {"protocol_version", "user:mesh_cap_ssp"}}})}};
    const auto d = tlm::cep::parse_channel_declaration(j);
    REQUIRE(d.instances.size() == 1);
    REQUIRE(d.instances[0].protocol_version == "user:mesh_cap_ssp");
}

TEST_CASE("[cep][ssp][l3] 四类出口逐类可分（标记类）", "[cep][ssp][l3]") {
    tlm::cep::SspDrivenProtocolEngine eng("ssp0", nullptr);
    eng.mark_not_injected();
    REQUIRE(eng.not_injected() == 1);
    REQUIRE(eng.out_of_scope() == 0);
    REQUIRE(eng.flow_undeclared() == 0);
    REQUIRE(eng.empty_sequence() == 0);

    tlm::cep::SspDrivenProtocolEngine eng2("ssp1", nullptr);
    eng2.mark_out_of_scope();
    REQUIRE(eng2.out_of_scope() == 1);
    REQUIRE(eng2.not_injected() == 0);
}

TEST_CASE("[cep][ssp][l3] 出口计数：未声明 flow 与洞命中**不混计**", "[cep][ssp][l3]") {
    json ssp_doc, ev_doc;
    REQUIRE(read_json("configs/cep/user/mesh_cap_ssp.json", ssp_doc));
    REQUIRE(read_json(kUserEventMap, ev_doc));

    tlm::cep::SspDrivenProtocolEngine eng("ssp0", nullptr);
    REQUIRE(eng.set_ssp_tables(ssp_doc, ev_doc, kUserSspId));
    REQUIRE(eng.ready());

    // `completion` 未在本映射件里声明 ⇒ 计 `flow_undeclared`，⛔ 不得计入洞命中族
    eng.on_completion(1, 0, tlm::cep::Perm::READ, false);
    REQUIRE(eng.flow_undeclared() == 1);
    REQUIRE(eng.violations() == 0);

    // `request.read` 已声明为 `Cap` ⇒ 推进状态，不产生违例
    const std::string before = eng.state_of(0x1000);
    eng.on_request(0x1000, tlm::cep::Perm::READ, 1);
    REQUIRE(eng.violations() == 0);
    REQUIRE(eng.flow_undeclared() == 1);
    REQUIRE(eng.state_of(0x1000) != before);   // none → read_cap
}

TEST_CASE("[cep][ssp][l3] 多引擎状态独立（共享同一 ssp_id 互不影响）", "[cep][ssp][l3]") {
    json ssp_doc, ev_doc;
    REQUIRE(read_json("configs/cep/user/mesh_cap_ssp.json", ssp_doc));
    REQUIRE(read_json(kUserEventMap, ev_doc));

    // 两个**独立实例**共享同一 ssp_id ⇒ `state_` 是实例成员 ⇒ 互不影响。
    tlm::cep::SspDrivenProtocolEngine a("a", nullptr), b("b", nullptr);
    REQUIRE(a.set_ssp_tables(ssp_doc, ev_doc, kUserSspId));
    REQUIRE(b.set_ssp_tables(ssp_doc, ev_doc, kUserSspId));

    const std::string a_before = a.state_of(0x2000);
    const std::string b_before = b.state_of(0x2000);
    REQUIRE(a_before == b_before);      // 同为初始态

    a.on_request(0x2000, tlm::cep::Perm::READ, 1);   // 只推进 a
    REQUIRE(a.state_of(0x2000) != a_before);
    REQUIRE(b.state_of(0x2000) == b_before);         // b 不受影响
}

TEST_CASE("[cep][ssp][l3] 判别力：两份 SSP 仅一格不同 ⇒ state_of 必变", "[cep][ssp][l3]") {
    json doc_a, ev_doc;
    REQUIRE(read_json("configs/cep/user/mesh_cap_ssp.json", doc_a));
    REQUIRE(read_json(kUserEventMap, ev_doc));

    json doc_b = doc_a;
    // 只改一格：`transition[0][0]`（state=none × event=Cap）由 `read_cap` 改为 `write_cap`
    REQUIRE(doc_a["ssps"][0]["transition"][0][0] == "read_cap");
    doc_b["ssps"][0]["transition"][0][0] = "write_cap";

    tlm::cep::SspDrivenProtocolEngine a("a", nullptr), b("b", nullptr);
    REQUIRE(a.set_ssp_tables(doc_a, ev_doc, kUserSspId));
    REQUIRE(b.set_ssp_tables(doc_b, ev_doc, kUserSspId));
    a.on_request(0x3000, tlm::cep::Perm::READ, 1);
    b.on_request(0x3000, tlm::cep::Perm::READ, 1);
    REQUIRE(a.state_of(0x3000) == "read_cap");
    REQUIRE(b.state_of(0x3000) == "write_cap");
    REQUIRE(a.state_of(0x3000) != b.state_of(0x3000));

    // 同文档两次 ⇒ 相同（确定性）
    tlm::cep::SspDrivenProtocolEngine a2("a2", nullptr);
    REQUIRE(a2.set_ssp_tables(doc_a, ev_doc, kUserSspId));
    a2.on_request(0x3000, tlm::cep::Perm::READ, 1);
    REQUIRE(a2.state_of(0x3000) == a.state_of(0x3000));
}

TEST_CASE("[cep][ssp][l3] 注入 fail-closed：event_map 缺该 ssp_id ⇒ 装配红", "[cep][ssp][l3]") {
    // 出厂映射源（`include/tlm_legacy/cep/ssp_event_maps.json`）的 `maps` 为空 ⇒ 无 `mesh_cap_ssp`
    // ⇒ `set_ssp_tables` 必报 `SSPENG-01` ⇒ 装配失败（⛔ 不再静默）。
    EventQueue eq;
    ModuleFactory factory(&eq);
    REQUIRE_FALSE(
        factory.instantiateAll(minimal_config(kUserSspId, "include/tlm_legacy/cep/ssp_event_maps.json")));
}

TEST_CASE("[cep][ssp][l3] 跨一致性：params.ssp_id ≠ 实例 user:<ssp-id> ⇒ 装配红", "[cep][ssp][l3]") {
    // 实例是 `mesh_cap`（protocol_version = user:mesh_cap_ssp），引擎却声明另一个 ssp_id
    EventQueue eq;
    ModuleFactory factory(&eq);
    REQUIRE_FALSE(factory.instantiateAll(minimal_config("other_ssp", kUserEventMap)));
}

TEST_CASE("[cep][ssp][l3] 注入成功：user-defined 实例被真实消费", "[cep][ssp][l3]") {
    EventQueue eq;
    ModuleFactory factory(&eq);
    REQUIRE(factory.instantiateAll(minimal_config(kUserSspId, kUserEventMap)));

    auto* eng = dynamic_cast<tlm::cep::SspDrivenProtocolEngine*>(
        factory.getInstance("ssp0"));
    REQUIRE(eng != nullptr);
    REQUIRE(eng->ready());              // ⇒ 注入成立（本 change 的核心判据）
    REQUIRE(eng->not_injected() == 0);  // ⛔ 不得被判为「未注入」
    REQUIRE(eng->out_of_scope() == 0);  // ⛔ 不得被判为「不在作用域」
}

TEST_CASE("[cep][ssp][l3] 零回归：repo-derived SSP 引擎不被注入（不红）", "[cep][ssp][l3]") {
    // `configs/cep_ssp_soc_minimal.json` 的实例是 `mesif`（`protocol_version: "mesif-1.0"`
    // ⇒ 非 `user:` 形态）⇒ 注入作用域外 ⇒ 装配**成功**（⛔ 不因映射件里没有 `mesif_ssp`
    // 而 `SSPENG-01` 判红）—— 这是「作用域限定」的回归守护。
    json cfg;
    REQUIRE(read_json("configs/cep_ssp_soc_minimal.json", cfg));
    EventQueue eq;
    ModuleFactory factory(&eq);
    REQUIRE(factory.instantiateAll(cfg));
}
