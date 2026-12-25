// test/test_cep_source_registry.cc
// 判据:来源类型可机器判(change cpptlm-cep-basis-source-kind-and-cell-free 的 AC-1~AC-4)。
//
// 覆盖:
//   SRK-01 4 载体逐格 ref 可解析(未登记 = 0)
//   SRK-02 按载体 basis ↔ ref_kind 映射 0 违规
//   SRK-03 sources.json ↔ kSources[] 逐条一致
//   SRK-04 CellKind::Free 四态互斥 + 当前 0 格 + adapter 显式分支
//
// 作者: builder  日期: 2026-11-06
#include "catch_amalgamated.hpp"

#include <cstdint>
#include <fstream>
#include <string>
#include <string_view>

#include <nlohmann/json.hpp>

#include "tlm_legacy/cep/cxl_cache_adapter.hh"
#include "tlm_legacy/cep/cxl_state_spec.hh"
#include "tlm_legacy/cep/mesif_state_spec.hh"
#include "tlm_legacy/cep/source_registry.hh"
#include "tlm_legacy/cep/tilelink_c_adapter.hh"
#include "tlm_legacy/cep/tilelink_state_spec.hh"
#include "tlm_legacy/cep/ualink_inc_state_spec.hh"

using namespace tlm::cep;

namespace {

    template <typename Enum> constexpr Enum as_enum(std::uint8_t v) noexcept {
        return static_cast<Enum>(v);
    }

} // namespace

TEST_CASE("SRK-01a: tilelink 主矩阵 12 格 ref 全部可解析", "[cep][source-registry]") {
    std::size_t checked = 0;
    for (std::uint8_t s = 0; s < TileLinkStateSpec::kStateCount; ++s) {
        for (std::uint8_t e = 0; e < TileLinkStateSpec::kEventCount; ++e) {
            const auto t = TileLinkStateSpec::transition(as_enum<TileLinkStateSpec::State>(s),
                                                         as_enum<TileLinkStateSpec::Event>(e));
            const auto r = TileLinkStateSpec::resolve_ref(t);
            INFO("cell state=" << int(s) << " event=" << int(e) << " ref=" << (t.ref ? t.ref : ""));
            REQUIRE(r.registered);
            ++checked;
        }
    }
    REQUIRE(checked == TileLinkStateSpec::kTransitionCellCount);
}

TEST_CASE("SRK-01b: tilelink T3 映射 11 行 ref 全部可解析", "[cep][source-registry]") {
    for (const auto& cell : TileLinkStateSpec::kT3MappingCells) {
        const auto r = TileLinkStateSpec::resolve_t3_ref(cell);
        INFO("row=" << (cell.row_ref ? cell.row_ref : ""));
        REQUIRE(r.registered);
        REQUIRE(TileLinkStateSpec::t3_basis_ref_kind_consistent(cell));
    }
    REQUIRE(TileLinkStateSpec::kT3MappingCells.size() == TileLinkStateSpec::kPlatformIntentCount);
}

TEST_CASE("SRK-01c: cxl 68 格 ref 全部可解析", "[cep][source-registry]") {
    std::size_t checked = 0;
    for (std::uint8_t s = 0; s < CxlStateSpec::kStateCount; ++s) {
        for (std::uint8_t e = 0; e < CxlStateSpec::kEventCount; ++e) {
            const auto t = CxlStateSpec::transition(as_enum<CxlStateSpec::State>(s),
                                                    as_enum<CxlStateSpec::Event>(e));
            const auto r = CxlStateSpec::resolve_ref(t);
            INFO("cell state=" << int(s) << " event=" << int(e) << " ref=" << (t.ref ? t.ref : ""));
            REQUIRE(r.registered);
            ++checked;
        }
    }
    REQUIRE(checked == CxlStateSpec::kTransitionCellCount);
}

TEST_CASE("SRK-01d: mesif 35 转换格 + 5 投影格 ref 全部可解析", "[cep][source-registry]") {
    std::size_t checked = 0;
    for (std::uint8_t s = 0; s < MesifStateSpec::kStateCount; ++s) {
        for (std::uint8_t e = 0; e < MesifStateSpec::kEventCount; ++e) {
            const auto& b = MesifStateSpec::kTable.transition_basis[s][e];
            REQUIRE(MesifStateSpec::resolve_ref(b).registered);
            ++checked;
        }
        const auto& p = MesifStateSpec::kTable.projection_basis[s];
        REQUIRE(MesifStateSpec::resolve_ref(p).registered);
        ++checked;
    }
    REQUIRE(checked == MesifStateSpec::kBasisCount);
}

TEST_CASE("SRK-01e: ualink 11 义务格 + 4 原语格 ref 全部可解析", "[cep][source-registry]") {
    for (const auto& c : ualink_inc::kBasisObligations) {
        INFO("ref=" << std::string(c.ref));
        REQUIRE(ualink_inc::resolve_ref(c.ref).registered);
    }
    for (const auto& c : ualink_inc::kBasisIncOps) {
        INFO("ref=" << std::string(c.ref));
        REQUIRE(ualink_inc::resolve_ref(c.ref).registered);
    }
    REQUIRE(ualink_inc::kBasisObligations.size() == ualink_inc::kObligationCount);
    REQUIRE(ualink_inc::kBasisIncOps.size() == ualink_inc::kIncOpBasisCount);
}

TEST_CASE("SRK-02: 4 载体 basis ↔ ref_kind 映射 0 违规", "[cep][source-registry]") {
    for (std::uint8_t s = 0; s < TileLinkStateSpec::kStateCount; ++s) {
        for (std::uint8_t e = 0; e < TileLinkStateSpec::kEventCount; ++e) {
            const auto t = TileLinkStateSpec::transition(as_enum<TileLinkStateSpec::State>(s),
                                                         as_enum<TileLinkStateSpec::Event>(e));
            INFO("tilelink state=" << int(s) << " event=" << int(e));
            REQUIRE(TileLinkStateSpec::basis_ref_kind_consistent(t));
        }
    }
    for (const auto& cell : TileLinkStateSpec::kT3MappingCells) {
        INFO("tilelink T3 " << (cell.row_ref ? cell.row_ref : ""));
        REQUIRE(TileLinkStateSpec::t3_basis_ref_kind_consistent(cell));
    }
    for (std::uint8_t s = 0; s < CxlStateSpec::kStateCount; ++s) {
        for (std::uint8_t e = 0; e < CxlStateSpec::kEventCount; ++e) {
            const auto t = CxlStateSpec::transition(as_enum<CxlStateSpec::State>(s),
                                                    as_enum<CxlStateSpec::Event>(e));
            INFO("cxl state=" << int(s) << " event=" << int(e)
                              << " basis=" << int(static_cast<std::uint8_t>(t.basis)));
            REQUIRE(CxlStateSpec::basis_ref_kind_consistent(t));
        }
    }
    for (std::uint8_t s = 0; s < MesifStateSpec::kStateCount; ++s) {
        for (std::uint8_t e = 0; e < MesifStateSpec::kEventCount; ++e) {
            INFO("mesif state=" << int(s) << " event=" << int(e));
            REQUIRE(MesifStateSpec::basis_ref_kind_consistent(
                MesifStateSpec::kTable.transition_basis[s][e]));
        }
        REQUIRE(
            MesifStateSpec::basis_ref_kind_consistent(MesifStateSpec::kTable.projection_basis[s]));
    }
    for (const auto& c : ualink_inc::kBasisObligations) {
        INFO("ualink ob " << int(static_cast<std::uint8_t>(c.obligation))
                          << " ref=" << std::string(c.ref));
        REQUIRE(ualink_inc::basis_ref_kind_consistent(c.ref, c.kind));
    }
    for (const auto& c : ualink_inc::kBasisIncOps) {
        INFO("ualink op ref=" << std::string(c.ref));
        REQUIRE(ualink_inc::basis_ref_kind_consistent(c.ref, c.kind));
    }
}

TEST_CASE("SRK-03: sources.json ↔ kSources[] 逐条一致", "[cep][source-registry]") {
    const std::string path = std::string(CPPTLM_SOURCE_DIR) + "/include/tlm_legacy/cep/sources.json";
    std::ifstream in(path);
    REQUIRE(in.good());
    nlohmann::json doc;
    in >> doc;
    const auto& arr = doc.at("sources");
    REQUIRE(arr.size() == kSources.size());

    auto kind_name = [](RefKind k) -> std::string {
        switch (k) {
        case RefKind::SpecClause:
            return "spec_clause";
        case RefKind::PublicNonnormative:
            return "public_nonnormative";
        case RefKind::RepoDerived:
            return "repo_derived";
        case RefKind::UserDefined:
            // 第 4 档（per `ADR-CEP-24` 决策 4 + SU 2026-11-27 · 台账 Entry #562）：
            // ⚠️ 目前 `sources.json` **无** `user_defined` 条目（用户自创协议**无外部来源可登记**
            //    ⇒ ⛔ 不新增条目）⇒ 本 case 是**值域对齐**，供未来条目/载体自足白名单引用。
            return "user_defined";
        }
        return "";
    };

    for (std::size_t i = 0; i < kSources.size(); ++i) {
        INFO("index=" << i);
        REQUIRE(arr.at(i).at("id").get<std::string>() == std::string(kSources[i].id));
        REQUIRE(arr.at(i).at("kind").get<std::string>() == kind_name(kSources[i].kind));
        REQUIRE(arr.at(i).at("title").get<std::string>() == std::string(kSources[i].title));
    }
}

TEST_CASE("SRK-07: RefKind 第 4 档 UserDefined + resolve_explicit 的三条语义",
          "[cep][source-registry]") {
    // 背景（`ADR-CEP-24` 决策 4 + SU 2026-11-27 · 台账 Entry #562 的 A1/A2）：
    // 第 4 档的存在理由 = 把「用户自创（无外部来源）」**显式化**，
    // ⛔ 而不是让 `resolve()` 把它**隐式**落成 `RepoDerived`（仓内现状恰是该伪装：
    //    `mesif_state_spec.hh` 的空 ref ⇒ `resolve("repo")`，而 `repo` 是**已登记**条目
    //    ⇒ `registered = true` ⇒ 连 fail-closed 都不是）。

    // ① 未登记 + **显式声明** ⇒ `UserDefined`（不再是隐式 `RepoDerived`）
    const auto a = resolve_explicit("acme_private_ssp", true);
    REQUIRE(a.kind == RefKind::UserDefined);
    REQUIRE_FALSE(a.registered);
    // ①② 的分界：UserDefined 与 RepoDerived 是**两个不同的档**（⇒ 可机器区分「用户自创」与「本仓推导」）
    REQUIRE(a.kind != RefKind::RepoDerived);

    // ② 未登记 + **未**声明 ⇒ 仍 `RepoDerived` + `registered=false`（**既有 fail-closed 语义零失效**）
    const auto b = resolve_explicit("acme_private_ssp", false);
    REQUIRE(b.kind == RefKind::RepoDerived);
    REQUIRE_FALSE(b.registered);

    // ③ 已登记（不论是否声明）⇒ 仍按**登记**的档（逐格 basis 可挂既有三档 · `ADR-CEP-24:117`）
    const auto c = resolve_explicit("tilelink-c", true);
    REQUIRE(c.kind == RefKind::SpecClause);
    REQUIRE(c.registered);
    const auto d = resolve("tilelink-c");
    REQUIRE(c.kind == d.kind);
    REQUIRE(c.registered == d.registered);

    // ④ `resolve_explicit(id, false)` ≡ `resolve(id)`（逐字等价 · 既有调用方零语义变更）
    for (const auto& e : kSources) {
        const auto r1 = resolve(e.id);
        const auto r2 = resolve_explicit(e.id, false);
        REQUIRE(r1.kind == r2.kind);
        REQUIRE(r1.registered == r2.registered);
    }
}

TEST_CASE("SRK-04: CellKind::Free 四态互斥 + 当前 0 格 + adapter 分支", "[cep][source-registry]") {
    // tilelink: 三态互斥,Free 当前 0。
    std::size_t tl_known = 0, tl_free = 0, tl_unknown = 0;
    for (std::uint8_t s = 0; s < TileLinkStateSpec::kStateCount; ++s) {
        for (std::uint8_t e = 0; e < TileLinkStateSpec::kEventCount; ++e) {
            const auto st = as_enum<TileLinkStateSpec::State>(s);
            const auto ev = as_enum<TileLinkStateSpec::Event>(e);
            const auto t = TileLinkStateSpec::transition(st, ev);
            tl_known += (t.kind == TileLinkStateSpec::CellKind::Known) ? 1 : 0;
            tl_free += (t.kind == TileLinkStateSpec::CellKind::Free) ? 1 : 0;
            tl_unknown += (t.kind == TileLinkStateSpec::CellKind::Unknown) ? 1 : 0;
            REQUIRE(TileLinkCAdapter::transition_is_free(st, ev) ==
                    (t.kind == TileLinkStateSpec::CellKind::Free));
            // ⛔ **无条件**断言(2026-11-06,per oracle 评审):`Free` 不得被 Known/Unknown 吞掉。
            //    ⚠️ 原写法把断言放进 `if (kind == Free)` ⇒ 真实 Free 格 = 0 时**永不进入** = 空转。
            REQUIRE(TileLinkCAdapter::transition_is_known(st, ev) ==
                    (t.kind == TileLinkStateSpec::CellKind::Known));
            REQUIRE(TileLinkCAdapter::transition_is_unknown(st, ev) ==
                    (t.kind == TileLinkStateSpec::CellKind::Unknown));
        }
    }
    REQUIRE(tl_known + tl_free + tl_unknown == TileLinkStateSpec::kTransitionCellCount);
    REQUIRE(tl_free == 0);

    // cxl: 四态互斥,Free 当前 0。
    REQUIRE(CxlStateSpec::count_cells(CxlStateSpec::CellKind::Free) == 0);
    REQUIRE(CxlStateSpec::count_cells(CxlStateSpec::CellKind::Known) +
                CxlStateSpec::count_cells(CxlStateSpec::CellKind::Illegal) +
                CxlStateSpec::count_cells(CxlStateSpec::CellKind::Unknown) +
                CxlStateSpec::count_cells(CxlStateSpec::CellKind::Free) ==
            CxlStateSpec::kTransitionCellCount);
    for (std::uint8_t s = 0; s < CxlStateSpec::kStateCount; ++s) {
        for (std::uint8_t e = 0; e < CxlStateSpec::kEventCount; ++e) {
            const auto st = as_enum<CxlStateSpec::State>(s);
            const auto ev = as_enum<CxlStateSpec::Event>(e);
            REQUIRE_FALSE(CxlCacheAdapter::transition_is_free(st, ev));
        }
    }

    // 枚举值互异(防有人把 Free 定义成 Known 的别名)。
    REQUIRE(static_cast<std::uint8_t>(TileLinkStateSpec::CellKind::Free) !=
            static_cast<std::uint8_t>(TileLinkStateSpec::CellKind::Known));
    REQUIRE(static_cast<std::uint8_t>(TileLinkStateSpec::CellKind::Free) !=
            static_cast<std::uint8_t>(TileLinkStateSpec::CellKind::Unknown));
    REQUIRE(static_cast<std::uint8_t>(CxlStateSpec::CellKind::Free) !=
            static_cast<std::uint8_t>(CxlStateSpec::CellKind::Known));
    REQUIRE(static_cast<std::uint8_t>(CxlStateSpec::CellKind::Free) !=
            static_cast<std::uint8_t>(CxlStateSpec::CellKind::Illegal));
    REQUIRE(static_cast<std::uint8_t>(CxlStateSpec::CellKind::Free) !=
            static_cast<std::uint8_t>(CxlStateSpec::CellKind::Unknown));
}

TEST_CASE("SRK-04b: 决定性变异输入 —— 弱来源配 Direct 必然不一致", "[cep][source-registry]") {
    // 合成格:ref 指向公开非规范来源,cxl `PublicDirect` 语义上**应当**一致;
    // 但若把它错当 `spec_clause` 则不一致 —— 这里验证判据**有鉴别力**。
    using T = CxlStateSpec::Transition;
    T weak{};
    weak.kind = CxlStateSpec::CellKind::Known;
    weak.target = CxlStateSpec::State::S;
    weak.basis = CxlStateSpec::BasisKind::PublicDirect;
    weak.pending = false;
    weak.ref = "D1 p.5 Fig.4 InvalidLoad1";
    weak.note = "synthetic";
    REQUIRE(CxlStateSpec::resolve_ref(weak).kind == RefKind::PublicNonnormative);
    REQUIRE(CxlStateSpec::basis_ref_kind_consistent(weak));

    // 同来源却标 `ArchforgeAnchor` ⇒ 必须不一致(否则说明映射无鉴别力)。
    weak.basis = CxlStateSpec::BasisKind::ArchforgeAnchor;
    REQUIRE_FALSE(CxlStateSpec::basis_ref_kind_consistent(weak));
}

TEST_CASE("SRK-05: Free 格校验器有牙 —— 合法 Free 通过 / 违规 Free 必红",
          "[cep][source-registry]") {
    // ⚠️ 2026-11-06(per oracle 评审):`CellKind::Free` 落地时**校验器必须同步接入**
    //    ⇒ 否则首个真实 Free 格落下即编译红(半落地)。此处用**合成 1×1 矩阵**证明:
    //    ① 合法 Free 格被接受;② 每条违规形态必红。
    using TL = TileLinkStateSpec;
    {
        std::array<std::array<TL::Transition, 1>, 1> ok{};
        ok[0][0] = TL::Transition{TL::CellKind::Free,     0, TL::BasisKind::Direct, false, "TLC-99",
                                  "合成:规范明确实现自由"};
        REQUIRE(TL::transitions_are_valid_for(ok));

        std::array<std::array<TL::Transition, 1>, 1> bad_mask{};
        bad_mask[0][0] =
            TL::Transition{TL::CellKind::Free, 1, TL::BasisKind::Direct, false, "TLC-99", "合成"};
        REQUIRE_FALSE(TL::transitions_are_valid_for(bad_mask)); // 目标掩码 MUST 为 0

        std::array<std::array<TL::Transition, 1>, 1> bad_ref{};
        bad_ref[0][0] =
            TL::Transition{TL::CellKind::Free, 0, TL::BasisKind::Direct, false, "", "合成"};
        REQUIRE_FALSE(TL::transitions_are_valid_for(bad_ref)); // 须有条款级定位

        std::array<std::array<TL::Transition, 1>, 1> bad_basis{};
        bad_basis[0][0] =
            TL::Transition{TL::CellKind::Free, 0, TL::BasisKind::Inferred, true, "TLC-99", "合成"};
        REQUIRE_FALSE(TL::transitions_are_valid_for(bad_basis)); // 不得是本仓推导
    }
    using CX = CxlStateSpec;
    {
        std::array<std::array<CX::Transition, 1>, 1> ok{};
        ok[0][0] = CX::Transition{
            CX::CellKind::Free,         CX::State::S, CX::BasisKind::PublicDirect, false, "D1 p.5",
            "合成:公开来源明确实现自由"};
        REQUIRE(CX::transitions_are_valid_for(ok));

        std::array<std::array<CX::Transition, 1>, 1> bad_ref{};
        bad_ref[0][0] = CX::Transition{
            CX::CellKind::Free, CX::State::S, CX::BasisKind::PublicDirect, false, "", "合成"};
        REQUIRE_FALSE(CX::transitions_are_valid_for(bad_ref));

        std::array<std::array<CX::Transition, 1>, 1> bad_basis{};
        bad_basis[0][0] = CX::Transition{
            CX::CellKind::Free, CX::State::S, CX::BasisKind::SelfDerived, true, "D1 p.5", "合成"};
        REQUIRE_FALSE(CX::transitions_are_valid_for(bad_basis)); // 不得是本仓推导
    }
}

TEST_CASE("SRK-06: cxl 三档计数硬断言(防映射表漂移)", "[cep][source-registry]") {
    // ⚠️ 2026-11-06(per critic 验证建议):把「24 PublicDirect / 44 SelfDerived /
    //    42 Unknown 且 ref 空」**硬断言** ⇒ `07 号` SU · 五 §② 的映射表若与代码漂移即红。
    std::size_t n_public_direct = 0;
    std::size_t n_self_derived = 0;
    std::size_t n_unknown_empty_ref = 0;
    for (std::uint8_t s = 0; s < CxlStateSpec::kStateCount; ++s) {
        for (std::uint8_t e = 0; e < CxlStateSpec::kEventCount; ++e) {
            const auto t = CxlStateSpec::transition(as_enum<CxlStateSpec::State>(s),
                                                    as_enum<CxlStateSpec::Event>(e));
            if (t.basis == CxlStateSpec::BasisKind::PublicDirect) {
                ++n_public_direct;
            }
            if (t.basis == CxlStateSpec::BasisKind::SelfDerived) {
                ++n_self_derived;
            }
            if (t.kind == CxlStateSpec::CellKind::Unknown && t.ref != nullptr && t.ref[0] == '\0') {
                ++n_unknown_empty_ref;
            }
        }
    }
    REQUIRE(n_public_direct == 24);
    REQUIRE(n_self_derived == 44);
    REQUIRE(n_unknown_empty_ref == 42);
    REQUIRE(n_public_direct + n_self_derived == CxlStateSpec::kTransitionCellCount);
    // 与下界常量自洽(pending=false 22 格 + 覆盖率下界 26)。
    REQUIRE(CxlStateSpec::kPendingFalseFloor == 22);
    REQUIRE(CxlStateSpec::kCoverageFloor == 26);
}
