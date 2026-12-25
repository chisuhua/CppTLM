// test/test_cep_ssp_runtime.cc
// CEP SSP 运行时（批 2 `cep-ssp-batch2`）—— ⑦ 解释器 + ⑨ 掩码格扩展
//
// 覆盖:
//   ⑨ 掩码格扩展（contract 面）—— `transition` 单元支持 `{"target_mask": N}` 两形态
//      · 正控:掩码形态**合法** ⇒ loader 不红
//      · 反控:掩码格**非法**形态 ⇒ 红因码 `E14`（缺键 / 多键 / 非整数 / 负 / 越位宽）
//      · ★ V-24-2 两形态 killer:掩码形态的 SSP 与 `tilelink_state_spec.hh` 的
//        `kTransitions` **逐位**相等（转置对齐:手写面 [event][state] ↔ SSP [state][event]）
//      · 反向 fixture:JSON 侧改一位 ⇒ 与手写面不等（判别力见证）
//   ⑦ functional-only 解释器 —— 状态迁移 + perm 投影 + **洞命中违例计数**
//   ★ 2026-11-27(审计 D-1 / G-5 / G-8 · B1 批):**掩码位宽边界**
//      · 掩码位宽曾为 **8 位**(解释器 `std::uint8_t` 收 `target_mask`)⇒ states ≥ 9 的协议
//        其**合法**掩码格被**静默截断** ⇒ 运行期误判为「洞命中」(实验判「不可判」)
//      · 修法:位宽改 **64 位**(与 loader 的 `unsigned long long` 对齐)+ 防御性钳位
//        + loader 显式拒 `states > 64`(红因 **E16**)
//      · 本节用例 = **判别力见证**(修前红 / 修后绿)
//
// ⚠️ **零时序**:解释器输出结构**不承载**任何时长 / 延迟 / hop（属 S2 `ADR-CEP-25`）。
//
// 作者: CppTLM Team / 日期: 2026-11-27
#include "catch_amalgamated.hpp"

#include <cstdint>
#include <fstream>
#include <string>
#include <vector>

#include <nlohmann/json.hpp>

#include "tlm_legacy/cep/ssp_interpreter.hh"
#include "tlm_legacy/cep/ssp_loader.hh"
#include "cep_ssp_surface.hh"  // 合并后 SSP 声明面（目录形态）
#include "tlm_legacy/cep/tilelink_state_spec.hh"

namespace {

using tlm::cep::TileLinkStateSpec;
namespace ssp = tlm::cep::ssp;

nlohmann::json load_ssps_doc() {
    // 目录形态 ⇒ 走**合并后**文档(loader API;⛔ 不再各自读单文件)
    return cpptlm::cep::load_builtin_ssps_doc();
}

/// 合成一份 **N 态**的 SSP 声明（单事件 · 单掩码格）—— 用于掩码**位宽边界**用例。
/// ⚠️ 掩码位 `bit i` 对应 `states[i]`（**声明顺序**）⇒ 测第 9 位即需 N ≥ 9。
nlohmann::json synth_ssp(std::size_t nstates, unsigned long long mask) {
    nlohmann::json states = nlohmann::json::array();
    nlohmann::json perm = nlohmann::json::array();
    for (std::size_t i = 0; i < nstates; ++i) {
        states.push_back("S" + std::to_string(i));
        perm.push_back("none");
    }
    nlohmann::json events = nlohmann::json::array();
    nlohmann::json ev = nlohmann::json::object();
    ev["name"] = "Ev";
    ev["anchor"] = "ReadShared";
    events.push_back(ev);

    nlohmann::json transition = nlohmann::json::array();
    nlohmann::json basis_kind = nlohmann::json::array();
    nlohmann::json basis_pending = nlohmann::json::array();
    for (std::size_t i = 0; i < nstates; ++i) {
        nlohmann::json row = nlohmann::json::array();
        nlohmann::json cell = nlohmann::json::object();
        cell["target_mask"] = mask;
        row.push_back(cell);
        transition.push_back(row);
        nlohmann::json brow = nlohmann::json::array();
        nlohmann::json prow = nlohmann::json::array();
        brow.push_back("primary");
        prow.push_back(false);
        basis_kind.push_back(brow);
        basis_pending.push_back(prow);
    }
    nlohmann::json proj_kind = nlohmann::json::array();
    nlohmann::json proj_pending = nlohmann::json::array();
    for (std::size_t i = 0; i < nstates; ++i) {
        proj_kind.push_back("primary");
        proj_pending.push_back(false);
    }

    nlohmann::json s = nlohmann::json::object();
    s["id"] = "synth_ssp";
    s["states"] = states;
    s["events"] = events;
    s["transition"] = transition;
    s["perm"] = perm;
    s["basis_kind"] = basis_kind;
    s["basis_pending"] = basis_pending;
    s["basis_projection_kind"] = proj_kind;
    s["basis_projection_pending"] = proj_pending;

    nlohmann::json doc = nlohmann::json::object();
    doc["schema"] = "cep-ssp-declaration/v1";
    doc["ssps"] = nlohmann::json::array({s});
    return doc;
}

const nlohmann::json& find_ssp(const nlohmann::json& doc, const std::string& id) {
    for (const auto& s : doc["ssps"])
        if (s.value("id", "") == id) return s;
    FAIL("合并声明面缺 " << id);
    return doc["ssps"][0];
}

}  // namespace

// ══════════════════════════════════════════════════════════════════════════
// ⑨ 掩码格扩展（contract 面）
// ══════════════════════════════════════════════════════════════════════════

TEST_CASE("[cep][ssp][mask] transition 单元支持掩码形(target_mask)⇒ 合法不红",
          "[cep][ssp][mask]") {
    auto doc = load_ssps_doc();
    // 把 `mesif_ssp` 的 [0][0]（I + Rd → S）换成掩码对象
    // ⚠️ `mesif_ssp` 有 5 态 ⇒ 掩码位宽上限 = 0b11111 = 31
    doc["ssps"][0]["transition"][0][0] = {{"target_mask", 3}};
    const auto r = ssp::check_ssp_document(doc);
    INFO("red code=" << r.code << " detail=" << r.detail);
    REQUIRE(r.ok);
}

TEST_CASE("[cep][ssp][mask] 掩码格的非法形态 ⇒ 红因码 E14", "[cep][ssp][mask]") {
    auto doc = load_ssps_doc();

    SECTION("缺 target_mask") {
        doc["ssps"][0]["transition"][0][0] = {{"mask", 3}};
        const auto r = ssp::check_ssp_document(doc);
        INFO("red code=" << r.code << " detail=" << r.detail);
        REQUIRE_FALSE(r.ok);
        REQUIRE(r.code == "E14");
    }
    SECTION("带多余键") {
        doc["ssps"][0]["transition"][0][0] = {{"target_mask", 3}, {"extra", 1}};
        const auto r = ssp::check_ssp_document(doc);
        INFO("red code=" << r.code << " detail=" << r.detail);
        REQUIRE_FALSE(r.ok);
        REQUIRE(r.code == "E14");
    }
    SECTION("target_mask 非整数") {
        doc["ssps"][0]["transition"][0][0] = {{"target_mask", "3"}};
        const auto r = ssp::check_ssp_document(doc);
        INFO("red code=" << r.code << " detail=" << r.detail);
        REQUIRE_FALSE(r.ok);
        REQUIRE(r.code == "E14");
    }
    SECTION("target_mask 为负") {
        doc["ssps"][0]["transition"][0][0] = {{"target_mask", -1}};
        const auto r = ssp::check_ssp_document(doc);
        INFO("red code=" << r.code << " detail=" << r.detail);
        REQUIRE_FALSE(r.ok);
        REQUIRE(r.code == "E14");
    }
    SECTION("target_mask 越出 states 数的位宽(5 态 ⇒ 上限 31)") {
        doc["ssps"][0]["transition"][0][0] = {{"target_mask", 32}};
        const auto r = ssp::check_ssp_document(doc);
        INFO("red code=" << r.code << " detail=" << r.detail);
        REQUIRE_FALSE(r.ok);
        REQUIRE(r.code == "E14");
    }
}

// ══════════════════════════════════════════════════════════════════════════
// ★ V-24-2 两形态 killer —— 掩码形态与手写面逐位相等（双向）
// ══════════════════════════════════════════════════════════════════════════

TEST_CASE("[cep][ssp][mask] ★ V-24-2 两形态 —— 掩码形态与 kTransitions 逐位相等",
          "[cep][ssp][mask]") {
    const auto doc = load_ssps_doc();
    const auto& s = find_ssp(doc, "tilelink_cap_ssp");

    // ① 维度
    REQUIRE(s["states"].size() == TileLinkStateSpec::kStateCount);
    REQUIRE(s["events"].size() == TileLinkStateSpec::kEventCount);
    REQUIRE(s["transition"].size() == TileLinkStateSpec::kStateCount);

    // ② 态名 / 事件名逐字（顺序须与枚举值序一致 ⇒ 掩码 bit i ↔ states[i]）
    for (std::size_t i = 0; i < TileLinkStateSpec::kStateCount; ++i) {
        INFO("state[" << i << "]");
        REQUIRE(s["states"][i].get<std::string>() == TileLinkStateSpec::kStableStateNames[i]);
    }
    for (std::size_t j = 0; j < TileLinkStateSpec::kEventCount; ++j) {
        INFO("event[" << j << "]");
        REQUIRE(s["events"][j].value("name", "") == TileLinkStateSpec::kEventNames[j]);
    }

    // ③ 转移逐位（⚠️ **转置**:手写面 kTransitions[event][state] ↔ SSP transition[state][event]）
    for (std::size_t si = 0; si < TileLinkStateSpec::kStateCount; ++si) {
        for (std::size_t ei = 0; ei < TileLinkStateSpec::kEventCount; ++ei) {
            INFO("transition[" << si << "][" << ei << "]");
            const auto& cell = TileLinkStateSpec::kTransitions[ei][si];
            // ⚠️ 手写面此载体**全部**格为 `Known` ⇒ 掩码形可完整表达
            REQUIRE(cell.kind == TileLinkStateSpec::CellKind::Known);
            const auto& jcell = s["transition"][si][ei];
            REQUIRE(jcell.is_object());
            REQUIRE(jcell.contains("target_mask"));
            REQUIRE(jcell.at("target_mask").get<int>() == static_cast<int>(cell.target_mask));
        }
    }

    // ④ perm 投影逐格（4 值锁 · CEN-Ib11）
    for (std::size_t i = 0; i < TileLinkStateSpec::kStateCount; ++i) {
        INFO("perm[" << i << "]");
        const char* want = "none";
        switch (TileLinkStateSpec::kPermProjection[i]) {
            case TileLinkStateSpec::Perm::NONE: want = "none"; break;
            case TileLinkStateSpec::Perm::READ: want = "read"; break;
            case TileLinkStateSpec::Perm::UNIQUE: want = "unique"; break;
            case TileLinkStateSpec::Perm::WRITEBACK: want = "writeback"; break;
        }
        REQUIRE(s["perm"][i].get<std::string>() == want);
    }
}

TEST_CASE("[cep][ssp][mask] V-24-2 两形态反向:JSON 侧改一位 ⇒ 与手写面不等", "[cep][ssp][mask]") {
    auto doc = load_ssps_doc();
    // 把掩码形态的 [0][0]（Nothing + Cap）由 0b111 改成 0b110
    doc["ssps"][1]["transition"][0][0] = {{"target_mask", 6}};
    const auto& cell = TileLinkStateSpec::kTransitions[0][0];  // Cap × Nothing
    REQUIRE(doc["ssps"][1]["transition"][0][0].at("target_mask").get<int>() !=
            static_cast<int>(cell.target_mask));
}

// ══════════════════════════════════════════════════════════════════════════
// ★ 掩码位宽边界（审计 D-1 / G-5 / G-8 · B1 批 · 判别力见证）
// ══════════════════════════════════════════════════════════════════════════

TEST_CASE("[cep][ssp][mask] 掩码第 9 位可寻址(9 态)⇒ 解释命中 states[8] 而非洞命中",
          "[cep][ssp][mask]") {
    // ⚠️ **修前**(解释器用 `std::uint8_t` 收 mask):bit 8 被截断 ⇒ 命中不到 states[8]
    //    ⇒ 走「洞命中」分支 ⇒ target_state 空 + violation_count=1 + judgeable=false
    // ⇒ 本用例即**判别力见证**。
    const auto doc = synth_ssp(9, 1ULL << 8);   // 只有 bit 8 置位 ⇒ 目标 = states[8]

    // ① loader 侧：位宽 9 ≤ states 数 9 ⇒ **合法**（不红）
    const auto chk = ssp::check_ssp_document(doc);
    REQUIRE(chk.ok);
    REQUIRE(chk.code.empty());

    // ② 解释侧：**必须**命中 states[8]（⛔ 不得是洞命中）
    const auto r = ssp::interpret_ssp(doc, "synth_ssp", "S0", std::vector<std::string>{"Ev"});
    REQUIRE(r.ok);
    REQUIRE(r.steps.size() == 1u);
    REQUIRE(r.steps[0].source_state == "S0");
    REQUIRE(r.steps[0].target_state == "S8");
    REQUIRE(r.violation_count == 0u);
    REQUIRE(r.judgeable);

    // ③ 步级掩码记录**不截断**（8 位时此处会是 0）
    REQUIRE(r.masks.size() == 1u);
    REQUIRE(r.masks[0] == (1ULL << 8));
}

TEST_CASE("[cep][ssp][mask] states > 64 ⇒ loader 红 E16(掩码位宽不可表达)",
          "[cep][ssp][mask]") {
    // 65 态 ⇒ 掩码(64 位)无法寻址 states[64] ⇒ 整份声明**被拒**
    // ⇒ ⛔ 不静默「只让前 64 个可达」（那会让合法声明在运行期被误判为洞命中）
    const auto doc = synth_ssp(65, 1ULL << 8);
    const auto chk = ssp::check_ssp_document(doc);
    REQUIRE_FALSE(chk.ok);
    REQUIRE(chk.code == "E16");

    // 边界正控：恰好 64 态 ⇒ 合法
    const auto doc64 = synth_ssp(64, 1ULL << 8);
    REQUIRE(ssp::check_ssp_document(doc64).ok);
}

TEST_CASE("[cep][ssp][mask] 掩码位宽边界:8 位以内仍逐位一致(回归)",
          "[cep][ssp][mask]") {
    // 3 态 + bit 2（既有内置形态的量级）⇒ 修前修后**都**绿 ⇒ 零回归
    const auto doc = synth_ssp(3, 0b100ULL);
    REQUIRE(ssp::check_ssp_document(doc).ok);
    const auto r = ssp::interpret_ssp(doc, "synth_ssp", "S0", std::vector<std::string>{"Ev"});
    REQUIRE(r.ok);
    REQUIRE(r.steps[0].target_state == "S2");
    REQUIRE(r.violation_count == 0u);
    REQUIRE(r.judgeable);
}

// ══════════════════════════════════════════════════════════════════════════
// 协议级 `source` 字段（`ADR-CEP-24` 决策 4 · 台账 Entry #562 的 A3/A4）
// ══════════════════════════════════════════════════════════════════════════

TEST_CASE("[cep][ssp] 协议级 source 字段：值域恰 user_defined（E15）+ 缺省即「有外部来源」",
          "[cep][ssp]") {
    auto doc = synth_ssp(3, 0b100ULL);
    auto& entry = doc["ssps"][0];

    // ① **缺省**（无 `source`）⇒ 合法 = 「有外部来源」⇒ ⛔ 不许「省略即用户自定义」
    REQUIRE_FALSE(entry.contains("source"));
    REQUIRE(ssp::check_ssp_document(doc).ok);

    // ② `source: user_defined` ⇒ 合法（协议自述「用户自创 · 无外部来源」）
    entry["source"] = "user_defined";
    REQUIRE(ssp::check_ssp_document(doc).ok);

    // ③ 值域外 ⇒ **E15**（唯一合法值 ⇒ ⛔ 不接受 "builtin" / "user" 等近义写法）
    entry["source"] = "builtin";
    {
        const auto chk = ssp::check_ssp_document(doc);
        REQUIRE_FALSE(chk.ok);
        REQUIRE(chk.code == "E15");
    }

    // ④ 非字符串 ⇒ **E15**
    entry["source"] = 42;
    {
        const auto chk = ssp::check_ssp_document(doc);
        REQUIRE_FALSE(chk.ok);
        REQUIRE(chk.code == "E15");
    }

    // ⑤ 零回归（⚠️ 口径修正 · change `cep-ssp-e2e-demo`）：
    //   `configs/cep/std/` 的**内置**声明**均无** `source`（⛔ 不改数据）；
    //   `configs/cep/user/` 的**用户**声明**必须**带 `source: user_defined`（SYN-1 规则 7）
    //   ⇒ 「合并文档里全部无 source」不再是全局不变量（旧断言会把合法的用户声明误判成违约）。
    const auto real = load_ssps_doc();
    REQUIRE(ssp::check_ssp_document(real).ok);
    // ⚠️ **按 id 身份判**（⛔ 不用 `n_builtin >= 2` 这种计数代理：多一份无 `source` 的声明
    //    就能掩盖「某个内置声明被塞了 `source: user_defined`」）。
    const auto* mesif = ssp::find_ssp_entry(real, "mesif_ssp");
    const auto* tl = ssp::find_ssp_entry(real, "tilelink_cap_ssp");
    REQUIRE(mesif != nullptr);
    REQUIRE(tl != nullptr);
    REQUIRE_FALSE(mesif->contains("source"));   // 内置声明 ⛔ 不得带 source
    REQUIRE_FALSE(tl->contains("source"));
    // 用户声明（`configs/cep/user/`）必须自述 user_defined（SYN-1 规则 7 / ADR-CEP-24 决策 4）
    const auto* user = ssp::find_ssp_entry(real, "mesh_cap_ssp");
    REQUIRE(user != nullptr);
    REQUIRE(user->value("source", std::string{}) == "user_defined");
}

// ══════════════════════════════════════════════════════════════════════════
// ⑦ functional-only 解释器
// ══════════════════════════════════════════════════════════════════════════

TEST_CASE("[cep][ssp][interp] 解释器做状态迁移 + perm 投影", "[cep][ssp][interp]") {
    const auto doc = load_ssps_doc();

    // `mesif_ssp`: 态 I →(Rd)→ S →(RdUnique)→ E
    const auto r = ssp::interpret_ssp(doc, "mesif_ssp", "I", std::vector<std::string>{"Rd", "RdUnique"});
    REQUIRE(r.ok);
    REQUIRE(r.steps.size() == 2u);

    // ① 每步:目标状态 + perm 投影（4 值锁）
    //    ⚠️ perm 投影取**目标状态**的投影 —— `mesif_ssp` 的 perm = [none, read, unique, writeback, writeback]
    REQUIRE(r.steps[0].source_state == "I");
    REQUIRE(r.steps[0].target_state == "S");
    REQUIRE(r.steps[0].perm == "read");      // perm[S]
    REQUIRE(r.steps[1].source_state == "S");
    REQUIRE(r.steps[1].target_state == "E");
    REQUIRE(r.steps[1].perm == "unique");    // perm[E]

    // ② 洞命中 = 0 ⇒ 该次实验**可判**
    REQUIRE(r.violation_count == 0u);
    REQUIRE(r.judgeable);
}

TEST_CASE("[cep][ssp][interp] 洞命中 ⇒ 显式违例计数 + 该次实验判「不可判」",
          "[cep][ssp][interp]") {
    auto doc = load_ssps_doc();
    // 制造一个洞：把 I + Rd 的目标改成 null（空洞）
    doc["ssps"][0]["transition"][0][0] = nullptr;

    const auto r = ssp::interpret_ssp(doc, "mesif_ssp", "I", std::vector<std::string>{"Rd"});
    // ⛔ 洞命中**不是**错误路径 ⇒ 不得 panic ⇒ `ok` 仍为 true
    REQUIRE(r.ok);
    REQUIRE(r.steps.size() == 1u);
    REQUIRE(r.steps[0].target_state.empty());   // 洞 ⇒ 无目标状态
    REQUIRE(r.violation_count == 1u);            // 显式计数
    REQUIRE_FALSE(r.judgeable);                 // 该次实验判「不可判」
}
