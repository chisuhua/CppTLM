// test/test_cep_ssp_event_map.cc
// 「回调 → SSP 事件」声明式映射的校验器（change `cep-topology-synthesis` · SYN-T2b）
//
// 覆盖：
//   ① 形态：schema 字面量 / maps 对象 / 值的三形态（事件名 / 数组 / 空数组）
//   ② 键集 = 载荷域**全组合**（request 4 · completion 4 · snoop 3 · snoop_resp **20** · writeback 2）
//   ③ 五个固定红因：SSPENG-01 / 02 / 03 / 04 / 05
//   ④ 正控：`Cap`/`Grow`/`Prune`/`Report`（本地权限转移）**不要求**映射
//   ⑤ 正控：**空 `maps`**（本 change 的出厂形态）合法
//
// ⚠️ 判据纪律：⛔ 「rc≠0」不构成红因；每个反例必须断言**红因签名命中**。
//
// 作者：CppTLM Team / 日期：2026-11-27
#include "catch_amalgamated.hpp"

#include <fstream>
#include <string>
#include <vector>

#include <nlohmann/json.hpp>

#include "tlm_legacy/cep/ssp_event_map_loader.hh"

namespace {

namespace ssp = tlm::cep::ssp;
using nlohmann::json;

/// 造一份最小 SSP 文档：一个 ssp，含给定事件（每条形如 {name, anchor?, flow?}）
json make_ssp_doc(const std::string& id, const std::vector<json>& events,
                  const std::vector<std::string>& states = {"I", "S", "E", "M"}) {
    json evs = json::array();
    for (const auto& e : events) evs.push_back(e);
    json s = json::object();
    s["id"] = id;
    s["events"] = evs;
    s["states"] = states;
    json doc = json::object();
    doc["schema"] = "cep-ssp-declaration/v1";
    doc["ssps"] = json::array({s});
    return doc;
}

json ev_anchored(const std::string& n, const std::string& anchor, const std::string& flow = "") {
    json e = json::object();
    e["name"] = n;
    if (!anchor.empty()) e["anchor"] = anchor;
    if (!flow.empty()) e["flow"] = flow;
    return e;
}

json ev_private(const std::string& n, const std::string& flow) {
    json e = json::object();
    e["name"] = n;
    e["flow"] = flow;
    e["architect_approval"] = "test-fixture";
    return e;
}

/// 造一份**键集完备**的 flow 对象（所有键 → 给定事件名或空数组）
json full_keys(const std::string& flow, const std::string& event_name) {
    json o = json::object();
    for (const auto& k : ssp::detail::payload_keys(flow)) o[k] = event_name;
    return o;
}

json map_doc(const std::string& ssp_id, const json& flows) {
    json maps = json::object();
    maps[ssp_id] = flows;
    json doc = json::object();
    doc["schema"] = "cep-ssp-event-maps/v1";
    doc["maps"] = maps;
    return doc;
}

}  // namespace

// ══════════════════════════════════════════════════════════════════════════
// ① / ⑤ 形态与正控
// ══════════════════════════════════════════════════════════════════════════

TEST_CASE("[cep][ssp][event-map] 出厂形态：空 maps 合法（本 change 不转写任何内置协议映射）",
          "[cep][ssp][event-map]") {
    // 读**真文件**（出厂形态必须是合法的空表）
    std::ifstream in(std::string(CPPTLM_SOURCE_DIR) + "/include/tlm_legacy/cep/ssp_event_maps.json");
    REQUIRE(in.good());
    json real;
    in >> real;
    REQUIRE(real["schema"] == "cep-ssp-event-maps/v1");
    REQUIRE(real["maps"].is_object());
    REQUIRE(real["maps"].empty());

    const auto doc = make_ssp_doc("demo_ssp", {ev_anchored("Rd", "ReadShared")});
    const auto chk = ssp::check_event_map(doc, real);
    REQUIRE(chk.ok);
}

TEST_CASE("[cep][ssp][event-map] 值的三形态：事件名 / 事件名数组（序列）/ 空数组（不产生事件）",
          "[cep][ssp][event-map]") {
    const auto doc = make_ssp_doc("demo_ssp",
                                  {ev_anchored("Rd", "ReadShared"),
                                   ev_anchored("Wr", "Write")});

    json flows = json::object();
    // ① 单事件名
    json req = full_keys("request", "Rd");
    flows["request"] = req;
    // ② 序列（对应手写引擎的「一回调 ⇒ 两事件」形态）
    json comp = full_keys("completion", "");
    comp["read"] = json::array({"Rd", "Wr"});
    // ⚠️ `full_keys(flow, "")` 会把每个键设成**空串** ⇒ 非法；改为显式空数组
    for (auto it = comp.begin(); it != comp.end(); ++it)
        if (it.value().is_string() && it.value().get<std::string>().empty())
            it.value() = json::array();
    flows["completion"] = comp;
    // ③ 空数组（全部键都 []）⇒ **非法**（某 flow 全空 ⇒ SSPENG-01）
    const auto chk_seq = ssp::check_event_map(doc, map_doc("demo_ssp", flows));
    REQUIRE(chk_seq.ok);

    // ③' 单键空数组是合法的（只要该 flow 至少一个键产生非空事件）
    json flows2 = json::object();
    json req2 = full_keys("request", "Rd");
    req2["read"] = json::array();   // 该键静默
    flows2["request"] = req2;
    const auto chk2 = ssp::check_event_map(doc, map_doc("demo_ssp", flows2));
    REQUIRE(chk2.ok);
}

// ══════════════════════════════════════════════════════════════════════════
// ② 键集 = 载荷域全组合
// ══════════════════════════════════════════════════════════════════════════

TEST_CASE("[cep][ssp][event-map] snoop_resp 的键集恰 20（hit2 × dirty2 × line_state5）",
          "[cep][ssp][event-map]") {
    REQUIRE(ssp::detail::payload_keys("request").size() == 4u);
    REQUIRE(ssp::detail::payload_keys("completion").size() == 4u);
    REQUIRE(ssp::detail::payload_keys("snoop").size() == 3u);
    REQUIRE(ssp::detail::payload_keys("snoop_resp").size() == 20u);
    REQUIRE(ssp::detail::payload_keys("writeback").size() == 2u);
    // 键形示例
    const auto k = ssp::detail::payload_keys("snoop_resp");
    REQUIRE(k.count("hit1|dirty0|S") == 1u);
    REQUIRE(k.count("hit0|dirty1|M") == 1u);
}

TEST_CASE("[cep][ssp][event-map] 键集不足 ⇒ [SSPENG-01]（⛔ 无默认分支/通配符）",
          "[cep][ssp][event-map]") {
    const auto doc = make_ssp_doc("demo_ssp", {ev_anchored("Rd", "ReadShared")});
    json flows = json::object();
    json req = full_keys("request", "Rd");
    req.erase("none");   // 少一键
    flows["request"] = req;
    const auto chk = ssp::check_event_map(doc, map_doc("demo_ssp", flows));
    REQUIRE_FALSE(chk.ok);
    REQUIRE(chk.code == "SSPENG-01");
}

TEST_CASE("[cep][ssp][event-map] 非法 flow ⇒ [SSPENG-01]（只收 5 条跨边界流）",
          "[cep][ssp][event-map]") {
    const auto doc = make_ssp_doc("demo_ssp", {ev_anchored("Rd", "ReadShared")});
    json flows = json::object();
    flows["forward_data"] = full_keys("request", "Rd");   // 不跨 Stub↔PE
    const auto chk = ssp::check_event_map(doc, map_doc("demo_ssp", flows));
    REQUIRE_FALSE(chk.ok);
    REQUIRE(chk.code == "SSPENG-01");
}

TEST_CASE("[cep][ssp][event-map] 某 flow 全为空数组 ⇒ [SSPENG-01]（与「忘配」不可区分）",
          "[cep][ssp][event-map]") {
    const auto doc = make_ssp_doc("demo_ssp", {ev_anchored("Rd", "ReadShared")});
    json flows = json::object();
    json req = json::object();
    for (const auto& k : ssp::detail::payload_keys("request")) req[k] = json::array();
    flows["request"] = req;
    const auto chk = ssp::check_event_map(doc, map_doc("demo_ssp", flows));
    REQUIRE_FALSE(chk.ok);
    REQUIRE(chk.code == "SSPENG-01");
}

// ══════════════════════════════════════════════════════════════════════════
// ③ 五个固定红因
// ══════════════════════════════════════════════════════════════════════════

TEST_CASE("[cep][ssp][event-map] [SSPENG-02] 私有事件未映射 ⇒ 红", "[cep][ssp][event-map]") {
    const auto doc = make_ssp_doc("demo_ssp",
                                  {ev_anchored("Rd", "ReadShared"),
                                   ev_private("PrivRd", "request")});
    json flows = json::object();
    flows["request"] = full_keys("request", "Rd");   // 只映射了 Rd
    const auto chk = ssp::check_event_map(doc, map_doc("demo_ssp", flows));
    REQUIRE_FALSE(chk.ok);
    REQUIRE(chk.code == "SSPENG-02");
    REQUIRE(chk.detail.find("PrivRd") != std::string::npos);
}

TEST_CASE("[cep][ssp][event-map] [SSPENG-03] 引用不存在的事件 ⇒ 红", "[cep][ssp][event-map]") {
    const auto doc = make_ssp_doc("demo_ssp", {ev_anchored("Rd", "ReadShared")});
    json flows = json::object();
    flows["request"] = full_keys("request", "NoSuchEvent");
    const auto chk = ssp::check_event_map(doc, map_doc("demo_ssp", flows));
    REQUIRE_FALSE(chk.ok);
    REQUIRE(chk.code == "SSPENG-03");
}

TEST_CASE("[cep][ssp][event-map] [SSPENG-04] 未登记的 ssp_id ⇒ 红", "[cep][ssp][event-map]") {
    const auto doc = make_ssp_doc("demo_ssp", {ev_anchored("Rd", "ReadShared")});
    json flows = json::object();
    flows["request"] = full_keys("request", "Rd");
    const auto chk = ssp::check_event_map(doc, map_doc("not_registered_ssp", flows));
    REQUIRE_FALSE(chk.ok);
    REQUIRE(chk.code == "SSPENG-04");
}

TEST_CASE("[cep][ssp][event-map] [SSPENG-05] 事件自带 flow 与所在 flow 不符 ⇒ 红",
          "[cep][ssp][event-map]") {
    // 私有事件自带 flow=snoop，却被放在 request 下 ⇒ 红
    const auto doc = make_ssp_doc("same_ssp", {ev_private("PrivSnp", "snoop")});
    json flows = json::object();
    flows["request"] = full_keys("request", "PrivSnp");
    const auto chk = ssp::check_event_map(doc, map_doc("same_ssp", flows));
    REQUIRE_FALSE(chk.ok);
    REQUIRE(chk.code == "SSPENG-05");
}

// ══════════════════════════════════════════════════════════════════════════
// ④ 正控：本地权限转移事件**不要求**映射
// ══════════════════════════════════════════════════════════════════════════

TEST_CASE("[cep][ssp][event-map] Cap/Grow/Prune/Report 不要求出现在 event_map（perm 投影承担）",
          "[cep][ssp][event-map]") {
    const auto doc = make_ssp_doc("cap_ssp",
                                  {ev_anchored("Cap", "Cap"),
                                   ev_anchored("Grow", "Grow"),
                                   ev_anchored("Rd", "ReadShared")});
    json flows = json::object();
    flows["request"] = full_keys("request", "Rd");   // 只映射网络事件
    const auto chk = ssp::check_event_map(doc, map_doc("cap_ssp", flows));
    REQUIRE(chk.ok);
}
