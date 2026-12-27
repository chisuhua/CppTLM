// test/test_cep_ssp_driven_engine.cc
// **SSP 驱动的通用协议引擎**（change `cep-topology-synthesis` · SYN-T2a）
//
// 覆盖（对应 proposal 的 AC-1 / AC-2 / 洞命中 / fail-closed）：
//   AC-1 数据驱动判别力：两份**只差一格**的 SSP ⇒ 目标态不同；同文档两次 ⇒ 相同
//   AC-2 三层可判：① `static_assert(!is_abstract)` ② 5 条**非**激活流「计数 + 状态不变」
//                   ③ 5 条**激活流**各一条「按 event_map 变化」
//   洞命中：违例计数 + 该地址状态**不变** + 序列继续（⛔ 不 panic ⛔ 不静默跳过）
//   fail-closed：非法 SSP / 非法映射 ⇒ `ready()==false` + 固定 `error_code()`
//
// ⚠️ 引擎**不读文件**（既有纪律）⇒ 本测试全部用**内存内**声明（⛔ 不改冻结的 `configs/cep/std/`）。
//
// 作者：CppTLM Team / 日期：2026-11-27
#include "catch_amalgamated.hpp"

#include <map>
#include <memory>
#include <string>
#include <type_traits>
#include <vector>

#include <nlohmann/json.hpp>

#include "tlm_legacy/cep/ssp_driven_protocol_engine.hh"

namespace {

namespace ssp = tlm::cep::ssp;
using nlohmann::json;

// 6 态 / 5 事件：每个 flow 的选定键从 S0 出发到**不同**目标态（便于逐流观测）
constexpr std::size_t kNStates = 6;
constexpr std::size_t kNEvents = 5;

/// 事件名（下标与 transition 列对齐）
const char* const kEventNames[kNEvents] = {"Rd", "Wr", "SnpS", "SnpR", "EvictD"};
/// 事件锚（逐事件与 event_alphabet 的 14 锚对齐）
const char* const kEventAnchors[kNEvents] = {"ReadShared", "Write", "SnoopShared",
                                             "SnoopShared", "EvictDirty"};

/// 合成 SSP：`read_target` 决定 [S0][Rd] 的目标态；`read_hole` ⇒ 该格为洞
json synth_ssp(const std::string& read_target = "S1", bool read_hole = false) {
    json states = json::array();
    json perm = json::array();
    for (std::size_t i = 0; i < kNStates; ++i) {
        states.push_back("S" + std::to_string(i));
        perm.push_back("none");
    }
    json events = json::array();
    for (std::size_t j = 0; j < kNEvents; ++j) {
        json e = json::object();
        e["name"] = kEventNames[j];
        e["anchor"] = kEventAnchors[j];
        events.push_back(e);
    }
    // transition[i][j]：仅 S0 行的 5 个事件分别指向 S1..S5；其余全洞
    json trans = json::array();
    json bk = json::array();
    json bp = json::array();
    for (std::size_t i = 0; i < kNStates; ++i) {
        json row = json::array();
        json brow = json::array();
        json prow = json::array();
        for (std::size_t j = 0; j < kNEvents; ++j) {
            if (i == 0) {
                if (j == 0 && read_hole) {
                    row.push_back(nullptr);
                } else if (j == 0) {
                    row.push_back(read_target);
                } else {
                    row.push_back("S" + std::to_string(j + 1));
                }
            } else {
                row.push_back(nullptr);
            }
            brow.push_back("primary");
            prow.push_back(false);
        }
        trans.push_back(row);
        bk.push_back(brow);
        bp.push_back(prow);
    }
    json pk = json::array();
    json pp = json::array();
    for (std::size_t i = 0; i < kNStates; ++i) {
        pk.push_back("primary");
        pp.push_back(false);
    }

    json s = json::object();
    s["id"] = "synth_engine_ssp";
    s["states"] = states;
    s["events"] = events;
    s["transition"] = trans;
    s["perm"] = perm;
    s["basis_kind"] = bk;
    s["basis_pending"] = bp;
    s["basis_projection_kind"] = pk;
    s["basis_projection_pending"] = pp;

    json doc = json::object();
    doc["schema"] = "cep-ssp-declaration/v1";
    doc["ssps"] = json::array({s});
    return doc;
}

/// 合成事件映射：键集 = 载荷域全组合（⛔ 无通配符/默认分支）
json synth_map() {
    auto fill = [](const std::string& flow, const std::string& chosen_key,
                   const std::string& ev) {
        json o = json::object();
        for (const auto& k : ssp::detail::payload_keys(flow)) o[k] = json::array();
        o[chosen_key] = ev;
        return o;
    };
    json flows = json::object();
    flows["request"] = fill("request", "read", "Rd");
    flows["completion"] = fill("completion", "read", "Wr");
    flows["snoop"] = fill("snoop", "invalidate", "SnpS");
    flows["snoop_resp"] = fill("snoop_resp", "hit1|dirty0|S", "SnpR");
    flows["writeback"] = fill("writeback", "dirty1", "EvictD");

    json maps = json::object();
    maps["synth_engine_ssp"] = flows;
    json doc = json::object();
    doc["schema"] = "cep-ssp-event-maps/v1";
    doc["maps"] = maps;
    return doc;
}

/// 造一个已注入、`ready()` 的引擎
/// ⚠️ SimObject 系**不可拷贝**（`unique_ptr<PortManager>`）⇒ 一律以 `unique_ptr` 持有
std::unique_ptr<tlm::cep::SspDrivenProtocolEngine> make_engine(const json& ssp_doc,
                                                               const json& map_doc,
                                                               bool* ok_out = nullptr) {
    auto eng = std::make_unique<tlm::cep::SspDrivenProtocolEngine>("ssp_drv", nullptr);
    const bool ok = eng->set_ssp_tables(ssp_doc, map_doc, "synth_engine_ssp");
    if (ok_out != nullptr) *ok_out = ok;
    return eng;
}

}  // namespace

// ══════════════════════════════════════════════════════════════════════════
// AC-2 ①：10 条纯虚全部实现（类型系统 + 静态断言）
// ══════════════════════════════════════════════════════════════════════════

TEST_CASE("[cep][ssp][engine] 引擎非抽象（10 条 canonical 流全部实现）", "[cep][ssp][engine]") {
    static_assert(!std::is_abstract_v<tlm::cep::SspDrivenProtocolEngine>,
                  "SspDrivenProtocolEngine 必须实现全部 10 条纯虚");
    static_assert(std::is_base_of_v<tlm::cep::ProtocolEngineBase<2>,
                                    tlm::cep::SspDrivenProtocolEngine>,
                  "须派生自 ProtocolEngineBase<2>");
    // 编译门卫：以上 static_assert 即判据（无运行期判据）
}

// ══════════════════════════════════════════════════════════════════════════
// fail-closed：声明异常在**注入期**判定（⛔ 不留到运行期静默降级）
// ══════════════════════════════════════════════════════════════════════════

TEST_CASE("[cep][ssp][engine] 注入非法 SSP ⇒ ready()==false + 固定 error_code（E 码）",
          "[cep][ssp][engine]") {
    auto bad = synth_ssp();
    bad["ssps"][0]["transition"][0][0] = "NoSuchState";   // E6
    bool ok = true;
    auto eng = make_engine(bad, synth_map(), &ok);
    REQUIRE_FALSE(ok);
    REQUIRE_FALSE(eng->ready());
    REQUIRE(eng->error_code() == "E6");
}

TEST_CASE("[cep][ssp][engine] 注入非法映射 ⇒ ready()==false + 固定 error_code（SSPENG 码）",
          "[cep][ssp][engine]") {
    auto bad = synth_map();
    bad["maps"]["synth_engine_ssp"]["request"].erase("none");   // 键集不足 ⇒ SSPENG-01
    bool ok = true;
    auto eng = make_engine(synth_ssp(), bad, &ok);
    REQUIRE_FALSE(ok);
    REQUIRE_FALSE(eng->ready());
    REQUIRE(eng->error_code() == "SSPENG-01");
}

TEST_CASE("[cep][ssp][engine] 未登记的 ssp_id ⇒ SSPENG-04", "[cep][ssp][engine]") {
    tlm::cep::SspDrivenProtocolEngine eng("ssp_drv", nullptr);
    const bool ok = eng.set_ssp_tables(synth_ssp(), synth_map(), "no_such_ssp");
    REQUIRE_FALSE(ok);
    REQUIRE(eng.error_code() == "SSPENG-04");
}

// ══════════════════════════════════════════════════════════════════════════
// AC-1：SSP 数据驱动 + 判别力
// ══════════════════════════════════════════════════════════════════════════

TEST_CASE("[cep][ssp][engine] AC-1 两份只差一格 ⇒ 目标态不同；同文档两次 ⇒ 相同",
          "[cep][ssp][engine]") {
    // 文档 A：[S0][Rd] → S1 ；文档 B：只改这一格 → S2
    auto doc_a = synth_ssp("S1");
    auto doc_b = synth_ssp("S2");
    const auto map = synth_map();

    auto eng_a = make_engine(doc_a, map);
    auto eng_b = make_engine(doc_b, map);
    REQUIRE(eng_a->ready());
    REQUIRE(eng_b->ready());

    eng_a->on_request(0x1000, tlm::cep::Perm::READ, 1);
    eng_b->on_request(0x1000, tlm::cep::Perm::READ, 1);
    REQUIRE(eng_a->state_of(0x1000) == "S1");
    REQUIRE(eng_b->state_of(0x1000) == "S2");
    REQUIRE(eng_a->state_of(0x1000) != eng_b->state_of(0x1000));

    // 同文档两次解释 ⇒ 同结果
    auto eng_a2 = make_engine(doc_a, map);
    eng_a2->on_request(0x1000, tlm::cep::Perm::READ, 1);
    REQUIRE(eng_a2->state_of(0x1000) == eng_a->state_of(0x1000));
}

// ══════════════════════════════════════════════════════════════════════════
// AC-2 ③：5 条激活流各一条「按 event_map 变化」
// ══════════════════════════════════════════════════════════════════════════

TEST_CASE("[cep][ssp][engine] AC-2 ③ 五条激活流各自驱动状态变化", "[cep][ssp][engine]") {
    const auto doc = synth_ssp();
    const auto map = synth_map();

    SECTION("request.read ⇒ S1") {
        auto eng = make_engine(doc, map);
        eng->on_request(0xA, tlm::cep::Perm::READ, 1);
        REQUIRE(eng->state_of(0xA) == "S1");
    }
    SECTION("completion.read ⇒ S2") {
        auto eng = make_engine(doc, map);
        eng->on_completion(1, 0, tlm::cep::Perm::READ, false);
        REQUIRE(eng->state_of(0) == "S2");
    }
    SECTION("snoop.invalidate ⇒ S3") {
        auto eng = make_engine(doc, map);
        eng->on_snoop(0xB, tlm::cep::SnoopType::INVALIDATE, 1);
        REQUIRE(eng->state_of(0xB) == "S3");
    }
    SECTION("snoop_resp.hit1|dirty0|S ⇒ S4") {
        auto eng = make_engine(doc, map);
        eng->on_snoop_resp(0xC, true, tlm::cep::LineState::S, false, 0, 1);
        REQUIRE(eng->state_of(0xC) == "S4");
    }
    SECTION("writeback.dirty1 ⇒ S5") {
        auto eng = make_engine(doc, map);
        eng->on_writeback(0xD, 0, true);
        REQUIRE(eng->state_of(0xD) == "S5");
    }
}

// ══════════════════════════════════════════════════════════════════════════
// AC-2 ②：5 条**非**激活流 = 计数 + **状态不变**
// ══════════════════════════════════════════════════════════════════════════

TEST_CASE("[cep][ssp][engine] AC-2 ② 五条非激活流只计数、任何地址状态不变",
          "[cep][ssp][engine]") {
    auto eng = make_engine(synth_ssp(), synth_map());
    REQUIRE(eng->ready());
    // 先让 0xE 有状态（S1），再逐条调用非激活流
    eng->on_request(0xE, tlm::cep::Perm::READ, 1);
    REQUIRE(eng->state_of(0xE) == "S1");

    tlm::cep::AddressResolveResult out;
    eng->on_forward_data(1, 2, 3, tlm::cep::Perm::READ, 1);
    eng->on_back_invalidate(0xE, tlm::cep::SnoopType::INVALIDATE, 1);
    eng->on_address_resolve(0xE, 7, out);
    eng->on_barrier(0, 1);
    eng->on_snoop_completion_ack(0xE, 7, 1);

    // 计数各自 +1
    const auto& c = eng->nonactive_calls();
    REQUIRE(c[0] == 1u);
    REQUIRE(c[1] == 1u);
    REQUIRE(c[2] == 1u);
    REQUIRE(c[3] == 1u);
    REQUIRE(c[4] == 1u);
    // 状态**不变**（这是「不静默 no-op」的可判形态）
    REQUIRE(eng->state_of(0xE) == "S1");
    REQUIRE(eng->violations() == 0u);
}

// ══════════════════════════════════════════════════════════════════════════
// 洞命中：违例 + 状态不变 + 序列继续
// ══════════════════════════════════════════════════════════════════════════

TEST_CASE("[cep][ssp][engine] 洞命中 ⇒ 违例计数 + 状态不变（⛔ 不 panic ⛔ 不跳过）",
          "[cep][ssp][engine]") {
    auto eng = make_engine(synth_ssp("S1", /*read_hole=*/true), synth_map());
    REQUIRE(eng->ready());
    eng->on_request(0xF, tlm::cep::Perm::READ, 1);
    REQUIRE(eng->state_of(0xF) == "S0");   // 洞 ⇒ 保持初始态
    REQUIRE(eng->violations() == 1u);
}
