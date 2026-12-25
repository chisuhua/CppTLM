// include/tlm_legacy/cep/source_registry.hh
// 来源类型注册表 —— 把 `07 号` SU 2026-11-06 · 四 D-1 的「效力不可机器判」补成可机器判。
//
// 功能:
//   1. `RefKind` **四档**唯一真源(SpecClause / PublicNonnormative / RepoDerived /
//      **UserDefined**)—— 第 4 档 per `ADR-CEP-24` 决策 4 + SU 2026-11-27（路径 A 落点）;
//   2. `kSources[]` 编译期查找表(与 `sources.json` 逐条一致,由
//      `test/test_cep_source_registry.cc` 比对);
//   3. `resolve()` 把 source id 解析为 {kind, registered}。
//
// 纪律:
//   · ⛔ 本头**不**定义任何载体的 basis 枚举 —— 4 载体语义不同,映射由各载体
//     `basis_ref_kind_consistent()` 按**载体**规则断言(见 change design D-2);
//   · ⛔ 未登记 id 一律返回 `registered=false` + `RepoDerived`(fail-closed,由测试判红) ——
//     ⚠️ **唯一例外** = 调用方**显式声明**「本条为用户自定义 · 无外部来源」⇒ `resolve_explicit()`
//     返回 `UserDefined`（per `ADR-CEP-24` 决策 4：⛔ **不得**把「用户自创」隐式落成 `RepoDerived`）。
//
// 关联: `07 号` SU 2026-11-06 · 四(台账 Entry #249)· `ADR-CEP-12` SU 2026-11-06 ·
//       `ADR-CEP-11`(版本锁定)· change `cpptlm-cep-basis-source-kind-and-cell-free` ·
//       **`ADR-CEP-24` 决策 4**(第 4 档 `UserDefined` · 台账 Entry #562)
#ifndef CPPT_LM_CEP_SOURCE_REGISTRY_HH
#define CPPT_LM_CEP_SOURCE_REGISTRY_HH

#include <array>
#include <cstddef>
#include <cstdint>
#include <string_view>

namespace tlm::cep {

/// 证据来源类型(**四档**,per `07 号` SU · 四 D-1 + `ADR-CEP-24` 决策 4 的第 4 档)。
enum class RefKind : std::uint8_t {
    SpecClause = 0,         ///< 规范正文 §/Table/Figure 级 ⇒ 可计 `Direct`
    PublicNonnormative = 1, ///< 公开非规范来源(论文/内核文档/厂商补丁/webinar)⇒ ⛔ 不计入 B3b
    RepoDerived = 2,        ///< 本仓/跨仓已签锚点或本仓推导
    UserDefined = 3         ///< **用户自定义声明 · 无外部来源**(per `ADR-CEP-24` 决策 4)⇒
                            ///< ⛔ 不计入 `Direct` · ⛔ 不计入 `B3b`；
                            ///< ⚠️ 它是「**无锚点格**的**兜底档**」，⛔ **不是**「用户协议的协议级统一档」
                            ///<    —— 逐格 basis 按内容选档，有外部锚点的格仍应挂既有三档（`ADR-CEP-24:117`）
};

/// 单条来源登记。`id` 同时是载体 `ref` 的来源前缀。
struct SourceEntry {
    std::string_view id;
    RefKind kind;
    std::string_view title;
    std::string_view locator;
    std::string_view sha256;   ///< 完整值或已取字节的截断摘要;取不到时为 "n/a"
    std::string_view retrieved; ///< 抓取 / 签批日期(ISO 8601)
    std::string_view license;
};

/// 注册表(与 `sources.json` 逐条一致 —— 顺序、id、kind、title 均须对齐)。
inline constexpr std::array<SourceEntry, 8> kSources{{
    {"tilelink-c", RefKind::SpecClause,
     "SiFive TileLink Specification (free and open standard)",
     "https://static.dev.sifive.com/docs/tilelink/tilelink-spec-1.7.1.pdf",
     "sha256:30c09b5f…a2dd", "2026-11-02", "© SiFive（只记条款定位，不复制原文）"},
    {"tilelink-t3-anchor", RefKind::SpecClause,
     "TileLink-C T3 映射锚点摘要（规范条款结论的仓内转述，不复制原文）",
     "docs/research/2026-11-06-cep-tilelink-t3-mapping-anchor-summary.md §2/§4",
     "n/a（仓内摘要，条款定位见文档）", "2026-11-06", "仓内（转述 SiFive 条款定位）"},
    {"cxl-d1", RefKind::PublicNonnormative,
     "Tan / Donaldson / Wickerson, Formalising CXL Cache Coherence (ASPLOS'25)",
     "arXiv:2410.15908v2", "sha256:n/a（pin=strong，2026-11-01 已取字节）",
     "2026-11-01", "CC-BY-4.0"},
    {"cxl-d2", RefKind::PublicNonnormative,
     "Sharma / Blankenship / Berger, An Introduction to the CXL Interconnect (ACM CSUR 2024)",
     "arXiv:2306.11227v3", "sha256:n/a（pin=strong，许可 absent）",
     "2026-11-01", "许可 absent（元数据/页脚均无声明）"},
    {"archforge", RefKind::RepoDerived,
     "ArchForge 真源文档（32 号 / 42 号）",
     "ArchForge:docs/soc_arch/…（跨仓已签锚点）", "n/a（仓内文档）",
     "2026-10-25", "仓内"},
    {"ualink-c10", RefKind::RepoDerived,
     "ADR-CEP-04 SU 2026-11-06 的 ualink_4 锚点 C-10（非规范公开来源支撑的建模声明）",
     "ADR-CEP-04 §Status Update 2026-11-06", "n/a（仓内已签锚点）",
     "2026-11-06", "仓内"},
    {"ualink-pending", RefKind::PublicNonnormative,
     "UALink INC 待核白名单 N-1 ~ N-9（Evaluation Copy 约束，未读正文）",
     "ADR-CEP-04 / ualink_inc_state_spec pending 白名单", "n/a（禁读正文）",
     "2026-11-04", "受限（Evaluation Copy）"},
    {"repo", RefKind::RepoDerived,
     "本仓推导（无外部锚点 / 缺失项编号 R-n）",
     "n/a", "n/a", "2026-11-06", "仓内"},
}};

/// 按 id 查登记条目;未登记返回 nullptr。
constexpr const SourceEntry* find_source(std::string_view id) noexcept {
    for (const auto& s : kSources) {
        if (s.id == id) {
            return &s;
        }
    }
    return nullptr;
}

/// 解析结果(未登记 ⇒ `registered=false`,`kind=RepoDerived` fail-closed)。
struct SourceResolution {
    std::string_view id;
    RefKind kind;
    bool registered;
};

constexpr SourceResolution resolve(std::string_view id) noexcept {
    const SourceEntry* e = find_source(id);
    return SourceResolution{id, e != nullptr ? e->kind : RefKind::RepoDerived, e != nullptr};
}

/// **显式**解析入口（per `ADR-CEP-24` 决策 4 · 台账 Entry #562 的 A2）—— 给「用户自定义声明」一个
/// 可机器判的落点，取代 `resolve()` 的隐式 `RepoDerived` 兜底。
///
/// 语义（三条，逐条可判）：
///   ① 未登记 **且** 显式声明 ⇒ `{kind = UserDefined, registered = false}`
///      （⇒ ⛔ **不再**把「用户自创」隐式落成 `RepoDerived`）
///   ② 未登记 **且** **未**声明 ⇒ `{kind = RepoDerived, registered = false}`
///      （⇒ **既有** fail-closed 语义**零失效** —— 未登记的 id 仍判红）
///   ③ 已登记（不论是否声明）⇒ 仍按**登记**的档
///      （⇒ 逐格 basis 可挂既有三档；⛔ 声明「用户自定义」**不**覆盖逐格已有的外部锚点）
///
/// ⚠️ 与 `resolve()` 的关系：`resolve_explicit(id, false)` ≡ `resolve(id)`（**逐字等价**）。
constexpr SourceResolution resolve_explicit(std::string_view id,
                                            bool declared_user_defined) noexcept {
    if (!declared_user_defined) {
        return resolve(id);
    }
    const SourceEntry* e = find_source(id);
    if (e != nullptr) {
        return SourceResolution{id, e->kind, true};
    }
    return SourceResolution{id, RefKind::UserDefined, false};
}

constexpr bool starts_with(std::string_view s, std::string_view prefix) noexcept {
    return s.size() >= prefix.size() && s.compare(0, prefix.size(), prefix) == 0;
}

constexpr bool contains(std::string_view s, std::string_view needle) noexcept {
    return s.find(needle) != std::string_view::npos;
}

}  // namespace tlm::cep

#endif  // CPPT_LM_CEP_SOURCE_REGISTRY_HH
