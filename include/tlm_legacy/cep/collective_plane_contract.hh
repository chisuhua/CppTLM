// include/tlm_legacy/cep/collective_plane_contract.hh
// Fabric Collective Plane 的**跨平面契约判据** —— 把 ADR 的「说辞」变成「机器可判」
//
// 功能:5 条可机器检查的契约(零调用边 / canonical 10 流零 diff / collective VC 预留不冲突 /
//       区域互斥(同源)/ 抓取点可测性登记)+ 独立声明源的加载与校验 + 三态 SKIP/PASS/FAIL。
// 作者: CppTLM Team / 日期: 2026-10-26
//
// ── 定位(per delta capability `cep-collective-plane-contract`)────────
// 本文件是**判据层**,与行为面(`collective_plane.hh`)**分离**但**共享**同一判据实现 ——
// 区域互斥尤其:判据与 `LocalCollectivePlane` 走**同一条**代码路径(禁双实现,per 队列 #4 纪律)。
//
// ── 红绿(per 项目铁律)────────────────────────────────────────────────
// 「判据实现退化」= 用例红;「判定结论为红」= 用例**仍绿**且结论作为交付物登记。
//
// ── 三态(per 队列 #4 `cep-channel-dependency-gate` 先例)──────────────
//   · PASS = 契约成立
//   · FAIL = 契约**被违反**(**含**「配置错误」:声明源缺失/畸形 ⇒ FAIL,而非 SKIP)
//   · SKIP = **无可检查对象**(如未提供声明源路径 ⇒ 不检查)—— 与 FAIL 严格区分
//
// ── 禁写恒真 / 恒 SKIP 判据(per design Non-Goals)─────────────────────
// 本 Stage 物理不可测的条款(跨平面 ordering A/B/E、fabric 组播投递单实现)SHALL **不**进本文件。
//
// ── 声明源(诞生即不冻结)──────────────────────────────────────────────
// `include/tlm_legacy/cep/collective_planes.json` + 配套 schema。

#ifndef INCLUDE_TLM_CEP_COLLECTIVE_PLANE_CONTRACT_HH_
#define INCLUDE_TLM_CEP_COLLECTIVE_PLANE_CONTRACT_HH_

#include <charconv>
#include <cstddef>
#include <cstdint>
#include <fstream>
#include <map>
#include <set>
#include <sstream>
#include <string>
#include <system_error>
#include <vector>

#include <nlohmann/json.hpp>

#include "tlm_legacy/cep/collective_plane.hh"
// ⚠️ **C-4 的未检验项登记**由**规约载体**提供(唯一真源)⇒ 判据面**不复制** U-1 / U-2
//   (⛔ 禁双实现)。本仓当前**唯一** M-2 使用方 = 队列 #14 ⇒ 该 include 成立;
//   若将来出现第二个 M-2 使用方 ⇒ 须把 `UntestedRegistry` 提升为**入参**形态。
#include "tlm_legacy/cep/ualink_inc_state_spec.hh"

namespace tlm::cep {

// ─────────────────────────────────────────────────────────────────────
// 判据三态 + verdict 行(格式与队列 #4 同源:`[verdict] <rule-id> PASS|FAIL|SKIP (detail)`)
// ─────────────────────────────────────────────────────────────────────
enum class ContractVerdict : std::uint8_t {
    PASS = 0,
    FAIL = 1,
    SKIP = 2,
};

inline const char* contract_verdict_name(ContractVerdict v) {
    switch (v) {
        case ContractVerdict::PASS:
            return "PASS";
        case ContractVerdict::FAIL:
            return "FAIL";
        case ContractVerdict::SKIP:
            return "SKIP";
    }
    return "?";
}

/// 判据规则编号(与 `ADR-CEP-01 §3.3` 抓取点一一对应)
enum class ContractRule : std::uint8_t {
    /// 哨兵:**无覆盖**(该抓取点不由任何判据覆盖 —— 推迟 / 已满足 / 行为面覆盖)
    /// ⚠️ 不能拿某条真实规则兼作哨兵 —— 那样「未绑定」与「绑定到该规则」无法区分。
    None = 0,
    /// 抓取点 1 —— 零调用边(include-graph 闸)
    ZeroCallEdge = 1,
    /// 抓取点 4 —— canonical 10 流零 diff
    CanonicalFlows = 2,
    /// 抓取点 3 —— collective VC 预留与 coherence VC 绑定不冲突(声明层)
    VcReservation = 3,
    /// CEP-13 —— 区域互斥(与行为面同源)
    RegionExclusion = 4,
    /// 完成域判别 —— `group_id` 等 group-scoped 字段不得出现在 coherence 侧
    CompletionDomain = 5,
    /// 抓取点可测性登记(逐条核对 ADR-CEP-01 的 Status Update 表格)
    CatchpointCoverage = 6,
};

inline constexpr std::size_t kContractRuleCount = 6;

inline const char* contract_rule_id(ContractRule r) {
    switch (r) {
        case ContractRule::None:
            return "??";
        case ContractRule::ZeroCallEdge:
            return "CP-01";
        case ContractRule::CanonicalFlows:
            return "CP-02";
        case ContractRule::VcReservation:
            return "CP-03";
        case ContractRule::RegionExclusion:
            return "CP-04";
        case ContractRule::CompletionDomain:
            return "CP-05";
        case ContractRule::CatchpointCoverage:
            return "CP-06";
    }
    return "??";
}

struct ContractVerdictLine {
    ContractRule rule = ContractRule::ZeroCallEdge;
    ContractVerdict verdict = ContractVerdict::SKIP;
    std::string detail;
};

/// 契约报告
struct ContractReport {
    ContractVerdict verdict = ContractVerdict::SKIP;
    std::vector<ContractVerdictLine> lines;
    std::vector<std::string> errors;
    std::string skip_reason;
    std::string log;

    const std::string& to_log() const { return log; }

    std::size_t count(ContractVerdict v) const {
        std::size_t n = 0;
        for (const auto& l : lines)
            if (l.verdict == v)
                ++n;
        return n;
    }
    bool has(ContractRule r) const {
        for (const auto& l : lines)
            if (l.rule == r)
                return true;
        return false;
    }
    ContractVerdict verdict_of(ContractRule r) const {
        for (const auto& l : lines)
            if (l.rule == r)
                return l.verdict;
        return ContractVerdict::SKIP;
    }
};

// ─────────────────────────────────────────────────────────────────────
// 声明源(集体平面声明)
// ─────────────────────────────────────────────────────────────────────
/// **`collective_vc_reservation` 为空时的显式声明**(per `ADR-CEP-01` 的 SU 2026-11-03 · **Decision D**)
///
/// ⚠️ **为什么需要它**:预留表为空时旧实现**直接返回 PASS** ⇒ CP-03 **恒真**
/// (违反铁律「纯负向断言须配正控」)。Decision D 把「空」从「默认合格」改成
/// 「**必须显式声明不可用**」—— 声明本身成为**可判定对象**(四字段齐全 ⇒ PASS;缺任一 ⇒ FAIL)。
/// **证书作用域**的一�� —— `(plane, network)`(per `ADR-CEP-01` SU#4 **E.6**:
/// 「声明源 SHALL 记录证书适用的 `(plane, network)` 清单,未列入清单者 SHALL 视为**不在** M-2 覆盖内」)
struct CertificateScopeEntry {
    std::string plane;   ///< plane 名(须在 plane 注册表登记)
    std::string network; ///< 网络名(须在 `fabric.json` 的 `networks` 登记)
};

struct VcReservationDeclaration {
    /// 契约值域 = **2 值**(per `ADR-CEP-01` SU#4 **E.6** 取代 D.4 的 `V6-a`):
    /// `"unavailable"`(本拓扑不提供隔离 VC)· `"shared_no_isolation"`(M-2:共享 VC + 四条证书)
    std::string status;
    std::string reason;            ///< 不可用 / 共享原因(须可归因)
    std::string owner;             ///< 重访责任人(裁决方 / 队列号)
    std::string revisit_trigger;   ///< 何时必须重访
    bool present = false;          ///< 声明键是否存在于 JSON

    /// **证书作用域**(M-2 专用;`status == "shared_no_isolation"` 时**必填且非空**)
    std::vector<CertificateScopeEntry> certificate_scope;

    bool complete() const {
        return !status.empty() && !reason.empty() && !owner.empty() && !revisit_trigger.empty();
    }
};

struct CollectivePlaneDeclaration {
    /// 协议实例 → 绑定的 plane(空串 / 未列 = 不启用)
    std::map<std::string, std::string> plane_binding;
    /// ⚠️ **集合平面自带独立 VC 绑定**块(`collective_plane_vc_binding`)是否出现在声明源里
    /// —— per `ADR-CEP-01` SU#4 **E.3.1 的 C-1′**(「集合平面 SHALL **不声明**自己的 VC 绑定」)
    /// 与 **E.9** 的 C-1′ 反 fixture(「在 `collective_planes.json` 注入 `collective_plane_vc_binding`
    /// 块 ⇒ 必红」)⇒ 该块**一旦出现** ⇒ **C-1′ 必红**(结构面有牙)。
    /// ⚠️ **为何用「运行期检测」而非「schema 拒绝」**:schema 根级 `additionalProperties: false`
    ///   本就会让该块**非法** ⇒ 但**判据必须自己抓**(⛔ 不能只靠 schema ⇒ 否则「注入 ⇒ 必红」
    ///   这条前瞻判据将依赖**另一个**工具的行为)。
    bool collective_plane_vc_binding_present = false;
    /// 该块内的条目(逐条文本,供 detail 点名)—— 形如 `plane -> network:vc`
    std::vector<std::string> collective_plane_vc_binding_entries;
    /// 已注册 region:range → (gid, mode)
    std::vector<std::pair<AddrRange, std::pair<group_id_t, AccessMode>>> registered_regions;
    /// collective VC 预留:network → vc_id
    std::vector<std::pair<std::string, unsigned>> vc_reservation;
    /// 预留为空时的显式声明(Decision D)
    VcReservationDeclaration vc_reservation_declaration;

    /// **配置错误**(声明源缺失 / 畸形 / 类型非法)—— 与「无可检查对象 ⇒ SKIP」严格区分
    bool source_error = false;
    std::string source_error_detail;

    bool empty() const {
        return plane_binding.empty() && registered_regions.empty() && vc_reservation.empty() &&
               !vc_reservation_declaration.present;
    }
};

inline AccessMode parse_access_mode(const std::string& s, bool& ok) {
    ok = true;
    if (s == "normal")
        return AccessMode::Normal;
    if (s == "nc_drop_cacheable")
        return AccessMode::NcDropCacheable;
    ok = false;
    return AccessMode::Normal;
}

inline CollectivePlaneDeclaration parse_collective_plane_declaration(const nlohmann::json& doc) {
    CollectivePlaneDeclaration d;
    if (!doc.is_object()) {
        d.source_error = true;
        d.source_error_detail = "声明源根不是对象";
        return d;
    }
    if (doc.contains("plane_binding")) {
        if (!doc["plane_binding"].is_object()) {
            d.source_error = true;
            d.source_error_detail = "plane_binding 不是对象";
        } else {
            for (auto it = doc["plane_binding"].begin(); it != doc["plane_binding"].end(); ++it) {
                if (it.value().is_null()) {
                    // 显式 null = 该实例**不启用** collective —— 必须**保留该键**
                    // (跳过会让 map 为空,与「未声明此实例」无法区分)
                    d.plane_binding[it.key()] = {};
                    continue;
                }
                if (!it.value().is_string()) {
                    d.source_error = true;
                    d.source_error_detail = "plane_binding[" + it.key() + "] 既非字符串也非 null";
                    continue;
                }
                d.plane_binding[it.key()] = it.value().get<std::string>();
            }
        }
    }
    if (doc.contains("registered_regions")) {
        if (!doc["registered_regions"].is_array()) {
            d.source_error = true;
            d.source_error_detail = "registered_regions 不是数组";
        } else {
            for (const auto& r : doc["registered_regions"]) {
                if (!r.is_object() || !r.contains("lo") || !r.contains("hi") ||
                    !r.contains("group") || !r.contains("mode")) {
                    d.source_error = true;
                    d.source_error_detail = "registered_regions 某项缺 lo/hi/group/mode";
                    continue;
                }
                AddrRange range;
                range.lo = r["lo"].get<std::uint64_t>();
                range.hi = r["hi"].get<std::uint64_t>();
                if (!range.valid()) {
                    d.source_error = true;
                    d.source_error_detail = "registered_regions 某项区间非法(lo > hi)";
                    continue;
                }
                bool ok = false;
                const AccessMode mode = parse_access_mode(r["mode"].get<std::string>(), ok);
                if (!ok) {
                    d.source_error = true;
                    d.source_error_detail = "registered_regions 某项 mode 非法";
                    continue;
                }
                d.registered_regions.emplace_back(
                    range, std::make_pair(r["group"].get<group_id_t>(), mode));
            }
        }
    }
    if (doc.contains("collective_vc_reservation")) {
        if (!doc["collective_vc_reservation"].is_array()) {
            d.source_error = true;
            d.source_error_detail = "collective_vc_reservation 不是数组";
        } else {
            for (const auto& v : doc["collective_vc_reservation"]) {
                if (!v.is_object() || !v.contains("network") || !v.contains("vc_id")) {
                    d.source_error = true;
                    d.source_error_detail = "collective_vc_reservation 某项缺 network/vc_id";
                    continue;
                }
                d.vc_reservation.emplace_back(v["network"].get<std::string>(),
                                             v["vc_id"].get<unsigned>());
            }
        }
    }
    // **预留为空时的显式声明**(Decision D)。
    // ⚠️ **归因纪律**:声明节点内的缺陷(缺字段 / 非字符串)**不**置 `source_error` ——
    //    否则 `run_collective_plane_contract` 会在 CP-03 之前早退,报告里**没有 CP-03 行**,
    //    与 `ADR-CEP-01` D.4 的反向 fixture「删 revisit_trigger ⇒ 必红(**CP-03**)」不符。
    //    ⇒ 置 `present=true` + 缺的字段留空,由 `evaluate_vc_reservation` 判 FAIL 并点名缺项。
    // ⚠️ **C-1′ 结构面**(per `ADR-CEP-01` E.9 的反 fixture):声明源里若出现
    //   `collective_plane_vc_binding` 块(集合平面**自带**独立 VC 绑定)⇒ 记录并由判据判红。
    if (doc.contains("collective_plane_vc_binding")) {
        d.collective_plane_vc_binding_present = true;
        const auto& cpvb = doc["collective_plane_vc_binding"];
        if (cpvb.is_object()) {
            for (auto it = cpvb.begin(); it != cpvb.end(); ++it) {
                d.collective_plane_vc_binding_entries.push_back(
                    it.key() + " -> " + it.value().dump());
            }
        } else {
            d.collective_plane_vc_binding_entries.emplace_back(
                std::string("(非对象) ") + cpvb.dump());
        }
    }
    if (doc.contains("vc_reservation_declaration")) {
        const auto& vd = doc["vc_reservation_declaration"];
        if (!vd.is_object()) {
            d.source_error = true;
            d.source_error_detail = "vc_reservation_declaration 不是对象";
        } else {
            d.vc_reservation_declaration.present = true;
            const auto take = [&](const char* key, std::string& dst) {
                if (vd.contains(key) && vd[key].is_string())
                    dst = vd[key].get<std::string>();
            };
            take("status", d.vc_reservation_declaration.status);
            take("reason", d.vc_reservation_declaration.reason);
            take("owner", d.vc_reservation_declaration.owner);
            take("revisit_trigger", d.vc_reservation_declaration.revisit_trigger);
            // ⚠️ **归因纪律**(同上):`certificate_scope` 的畸形**不**置 `source_error`
            //   ⇒ 记为**缺字段的空项** ⇒ 由 `evaluate_vc_reservation` 判 FAIL 并点名。
            if (vd.contains("certificate_scope")) {
                const auto& cs = vd["certificate_scope"];
                if (!cs.is_array()) {
                    d.vc_reservation_declaration.certificate_scope.push_back(
                        CertificateScopeEntry{});
                } else {
                    for (const auto& item : cs) {
                        if (!item.is_object() || !item.contains("plane") ||
                            !item.contains("network") || !item["plane"].is_string() ||
                            !item["network"].is_string()) {
                            d.vc_reservation_declaration.certificate_scope.push_back(
                                CertificateScopeEntry{});
                            continue;
                        }
                        d.vc_reservation_declaration.certificate_scope.push_back(
                            CertificateScopeEntry{item["plane"].get<std::string>(),
                                                 item["network"].get<std::string>()});
                    }
                }
            }
        }
    }
    return d;
}

/// 加载声明源文件
inline CollectivePlaneDeclaration load_collective_plane_declaration(const std::string& path) {
    CollectivePlaneDeclaration d;
    std::ifstream in(path);
    if (!in) {
        d.source_error = true;
        d.source_error_detail = "声明源不可读: " + path;
        return d;
    }
    std::ostringstream ss;
    ss << in.rdbuf();
    try {
        d = parse_collective_plane_declaration(nlohmann::json::parse(ss.str()));
    } catch (const std::exception& exc) {
        CollectivePlaneDeclaration bad;
        bad.source_error = true;
        bad.source_error_detail = std::string("声明源 JSON 畸形: ") + path + " (" + exc.what() + ')';
        return bad;
    }
    return d;
}

/// 声明源缺省路径(相对仓库根;与 CLI 共用同一常量)
inline constexpr const char* kDefaultCollectiveDeclarationPath =
    "include/tlm_legacy/cep/collective_planes.json";

// ─────────────────────────────────────────────────────────────────────
// 判据实现(逐条)
// ─────────────────────────────────────────────────────────────────────

/// **CP-01 零调用边** —— 扫 collective 侧头文件的直接 include,禁 directory / ordering / sharer 侧。
///
/// ⚠️ **两条口径必须同时成立**(per critic BLOCKER 复评):
///   1. **去注释后**再扫 —— 否则 `// #include "tlm_legacy/cep/sharer_tracker.hh"` 这类**注释行**误报;
///   2. 按 **include 路径**判定(而非整行子串)—— 否则 `#include <directory>`(C23 标准头)
///      这类**字面命中**也误报。
/// 与行为面的静态扫描**正交**:行为面查「include 指令里出现禁用**关键字**」,
/// 本判据查「include 指令解析出的**路径**是否命中禁用**文件名/目录**」—— 两份实现不同。
inline std::string strip_cpp_comments(const std::string& src) {
    std::string out;
    bool in_line = false, in_block = false;
    for (std::size_t i = 0; i < src.size(); ++i) {
        if (!in_block && !in_line && i + 1 < src.size() && src[i] == '/' && src[i + 1] == '/') {
            in_line = true;
            ++i;
            continue;
        }
        if (!in_block && !in_line && i + 1 < src.size() && src[i] == '/' && src[i + 1] == '*') {
            in_block = true;
            ++i;
            continue;
        }
        if (in_line && src[i] == '\n') {
            in_line = false;
            out.push_back('\n');
            continue;
        }
        if (in_block && i + 1 < src.size() && src[i] == '*' && src[i + 1] == '/') {
            in_block = false;
            ++i;
            continue;
        }
        if (!in_line && !in_block)
            out.push_back(src[i]);
    }
    return out;
}

/// 从源码里抽出全部 `#include` 的**路径**(尖括号 / 引号两种)
inline std::vector<std::string> extract_include_paths(const std::string& src) {
    std::vector<std::string> paths;
    std::istringstream in(src);
    std::string line;
    while (std::getline(in, line)) {
        const auto pos = line.find("#include");
        if (pos == std::string::npos)
            continue;
        const auto open = line.find_first_of("<\"", pos);
        if (open == std::string::npos)
            continue;
        const char close_ch = (line[open] == '<') ? '>' : '"';
        const auto close = line.find(close_ch, open + 1);
        if (close == std::string::npos)
            continue;
        paths.push_back(line.substr(open + 1, close - open - 1));
    }
    return paths;
}

/// 某 include 路径是否指向**禁用侧**(directory / ordering / sharer)
inline bool include_path_is_forbidden(const std::string& path) {
    static const char* kForbidden[] = {"/sharer_tracker", "/address_resolver", "/ordering_point",
                                       "/channel_dependency", "/stub_cache_core", "/directory"};
    for (const char* f : kForbidden) {
        if (path.find(f) != std::string::npos)
            return true;
    }
    return false;
}

/// 供测试用的单文件形态:该头文件(去注释后)是否含**指向禁用侧**的 include
inline bool header_include_is_forbidden(const std::string& header_text) {
    const std::string stripped = strip_cpp_comments(header_text);
    for (const auto& p : extract_include_paths(stripped)) {
        if (include_path_is_forbidden(p))
            return true;
    }
    return false;
}

inline ContractVerdict evaluate_zero_call_edge(const std::vector<std::string>& header_paths,
                                                std::string& detail) {
    for (const auto& hp : header_paths) {
        std::ifstream in(hp);
        if (!in) {
            detail = "collective 侧头文件不可读: " + hp;
            return ContractVerdict::FAIL;
        }
        std::ostringstream ss;
        ss << in.rdbuf();
        const std::string stripped = strip_cpp_comments(ss.str());
        for (const auto& p : extract_include_paths(stripped)) {
            if (include_path_is_forbidden(p)) {
                detail = "collective 侧头文件 " + hp + " include 了禁用侧的头 `" + p +
                         "` ⇒ 层级纠缠(per ADR-CEP-01 §3.3 抓取点 1)";
                return ContractVerdict::FAIL;
            }
        }
    }
    detail = "collective 侧头文件(" + std::to_string(header_paths.size()) +
             " 个)未 include 任何 directory / ordering / sharer 侧的头";
    return ContractVerdict::PASS;
}

/// **截取 canonical 10 流表的权威位置** —— `ADR-CEP-02` 的 `## 2.` 段(到下一个 `## ` 为止)。
///
/// ⚠️ **为什么必须限定范围**(per 台账 **Entry #142** ④ / **Entry #149**):
///   canonical 10 流表只存在于 `## 2.` 段;而 ADR 是**不可变**文档 ⇒ 状态变化
///   **只能追加** `## Status Update` 段 / 附录 ⇒ 若解析器扫**全文**,任何
///   「首格为 ASCII 数字 + 第二格为新标识符」的表格都会被**误收为流名**
///   ⇒ CP-02 判据**假红** ⇒ 判据惩罚了 ADR 的正常演进。
///
/// ⚠️ **失败方向安全**:若 `## 2.` 段被改名 / 移位 ⇒ 本函数返回**空**
///   ⇒ 解析出 **0** 条 ⇒ 判据**红** + detail 提示「权威源格式已变」
///   ⇒ **不引入漏检**(静默通过才是危险方向)。
///
/// ⚠️ `## 2.` 的匹配是**前缀精确**(`## 2.`):`### 2.1` 这类 h3 **不**终止本段
///   (真实 ADR 的 §2 段内含 `### 决策 1/2/3` 三个子节)。
inline std::string slice_canonical_flow_section(const std::string& adr_text) {
    std::istringstream in(adr_text);
    std::string line;
    std::string out;
    bool inside = false;
    while (std::getline(in, line)) {
        if (line.compare(0, 5, "## 2.") == 0) {
            inside = true;
            continue;
        }
        if (inside && line.compare(0, 3, "## ") == 0) {
            break;  // 下一个 h2 ⇒ 本段结束
        }
        if (inside) {
            out += line;
            out += "\n";
        }
    }
    return out;
}

/// **CP-02 canonical 10 流零 diff** —— 解析 `ADR-CEP-02 §2` 的流清单表。
/// canonical 流名**不得**出现在 collective 侧(collective 是**旁路**,不扩事务集)。
///
/// ⚠️ **解析范围限定在 `## 2.` 段**(per `slice_canonical_flow_section` 的论证)
///   ⇒ ADR 的**合法追加**(SU / 附录 / 其它章节的表格)**不**影响解析结果。
inline std::set<std::string> parse_canonical_flow_names(const std::string& adr_text) {
    std::set<std::string> names;
    std::istringstream in(slice_canonical_flow_section(adr_text));
    std::string line;
    while (std::getline(in, line)) {
        const auto s = line.find('|');
        if (s == std::string::npos)
            continue;
        // 表格行形如: | N | `flow_name` | ... |
        const auto b1 = line.find('|', s + 1);
        if (b1 == std::string::npos)
            continue;
        const auto b2 = line.find('|', b1 + 1);
        if (b2 == std::string::npos)
            continue;
        std::string num = line.substr(s + 1, b1 - s - 1);
        std::string name = line.substr(b1 + 1, b2 - b1 - 1);
        // 去空格
        const auto trim = [](std::string& v) {
            while (!v.empty() && (v.front() == ' ' || v.front() == '\t'))
                v.erase(v.begin());
            while (!v.empty() && (v.back() == ' ' || v.back() == '\t' || v.back() == '\r'))
                v.pop_back();
        };
        trim(num);
        trim(name);
        if (num.empty() || name.empty())
            continue;
        bool all_digit = true;
        for (char c : num)
            if (c < '0' || c > '9')
                all_digit = false;
        if (!all_digit)
            continue;
        if (name.size() >= 2 && name.front() == '`' && name.back() == '`')
            name = name.substr(1, name.size() - 2);
        names.insert(name);
    }
    return names;
}

inline ContractVerdict evaluate_canonical_flows(const std::string& adr_path,
                                                const std::string& collective_header_path,
                                                std::string& detail) {
    std::ifstream adr(adr_path);
    if (!adr) {
        detail = "canonical 流权威源不可读: " + adr_path;
        return ContractVerdict::FAIL;
    }
    std::ostringstream as;
    as << adr.rdbuf();
    const std::set<std::string> flows = parse_canonical_flow_names(as.str());
    if (flows.size() != 10) {
        detail = "canonical 流清单解析出 " + std::to_string(flows.size()) + " 条(期望 10)—— 权威源格式已变";
        return ContractVerdict::FAIL;
    }
    std::ifstream hdr(collective_header_path);
    if (!hdr) {
        detail = "collective 头文件不可读: " + collective_header_path;
        return ContractVerdict::FAIL;
    }
    std::ostringstream hs;
    hs << hdr.rdbuf();
    const std::string text = strip_cpp_comments(hs.str());
    for (const auto& f : flows) {
        // collective 侧**不得**出现 canonical 流名作为接口标识符。
        // ⚠️ 匹配面必须覆盖**多种形态**:`name(` / `name (` / `struct name` / `typedef … name` /
        //    变量名 —— 只查 `name(` 会漏检 `struct request {…}` 这类用法(per critic)。
        // ⚠️ 同时必须**词边界**:裸子串会把 `collective_barrier(` 误判成 `barrier(`、
        //    把 `make_completion(` 误判成 `completion(` —— 二者是 collective 平面**自有**标识符。
        std::size_t pos = 0;
        while ((pos = text.find(f, pos)) != std::string::npos) {
            const bool left_ok =
                (pos == 0) || !(std::isalnum(static_cast<unsigned char>(text[pos - 1])) ||
                                 text[pos - 1] == '_');
            const std::size_t after = pos + f.size();
            const bool right_ok =
                (after >= text.size()) || !(std::isalnum(static_cast<unsigned char>(text[after])) ||
                                            text[after] == '_');
            if (left_ok && right_ok) {
                detail = std::string("collective 侧出现 canonical 流名 `") + f +
                         "` ⇒ 旁路平面不得扩 Coherence Interface 事务集";
                return ContractVerdict::FAIL;
            }
            pos = after;
        }
    }
    detail = "canonical 10 流解析成功(" + std::to_string(flows.size()) +
             " 条),collective 侧未出现任何 canonical 流名";
    return ContractVerdict::PASS;
}

/// **CP-03 collective VC 预留** —— 值域 0-3 + `< 该网络 vc_count` + 与既有 coherence
/// `vc_binding` **不冲突**。
///
/// ⚠️ **权威位置**:既有 `vc_binding` 在 `protocol_instances.json` 的 `instances[].vc_binding`
/// (**不是** `fabric.json` —— 后者只有 `networks[].vc_count`)。per planner 产出的实施期校准 T0-4。
struct VcBindingSnapshot {
    /// network → 该网络上已被 coherence 协议占用的 VC 集合
    std::map<std::string, std::set<unsigned>> used;
    /// network → vc_count
    std::map<std::string, unsigned> vc_count;
    /// network → **逐实例**的映射(`class → vc_id`)——
    /// ⚠️ **为什么需要**:`used` 只有**并集** ⇒ 无法判定 **C-1′** 的「该网全部有绑定的既有实例
    ///   的映射**逐类相等**」(两个实例可能用**同一对** vc ⇒ 并集相同但映射不同)⇒ 必须保留**逐实例**形态。
    std::map<std::string, std::vector<std::map<std::string, unsigned>>> per_network_mappings;
    /// network → **逐实例**的 `(instance_id, {vc(string) → ordering})`
    ///
    /// ⚠️ **收集口径 = 该 network 上「有 `vc_binding`」的实例** ——「有」的定义 MUST
    ///   **逐字复刻** `per_network_mappings` 的 push 条件(下方 loader 的
    ///   `if (!mapping.empty())`)⇒ **该 network 的 `vc_binding` 至少含一个整数值**。
    ///   ⛔ **不是**「`vc_binding` 有该 network 键」—— 值全非整数的条目会被 loader 跳过,
    ///   两个口径分叉 ⇒ (a) 与 (b) 的实例集合不同 ⇒ L-1 空转 / AC-9 误报。
    ///
    /// ⚠️ **⛔ 不以 `ordering_assumption` 为驱动** —— 否则「有 `vc_binding` 却缺
    ///   `ordering_assumption`」的实例会被**静默排除**(per AC-9)⇒ 某实例该 network 的
    ///   `ordering_assumption` 缺失时,其 entry 的 ordering 映射为**空**(表示「未声明」)。
    ///
    /// ⚠️ **key 保持字符串形态** —— ⛔ **不在快照层做数值化 / 规范化**:
    ///   否则「`"04"`(前导零)」这类 key 会被静默折成 `"4"` ⇒ AC-10② 的「前导零 ⇒ FAIL」
    ///   将**无法检出**(per design D-2 ④)。
    std::map<std::string,
             std::vector<std::pair<std::string, std::map<std::string, std::string>>>>
        per_network_orderings;
    bool source_error = false;
    std::string source_error_detail;
};

inline VcBindingSnapshot load_vc_binding_snapshot(const std::string& protocol_instances_path,
                                                   const std::string& fabric_path) {
    VcBindingSnapshot snap;
    std::ifstream fab(fabric_path);
    if (!fab) {
        snap.source_error = true;
        snap.source_error_detail = "fabric 声明源不可读: " + fabric_path;
        return snap;
    }
    try {
        const auto fdoc = nlohmann::json::parse(fab);
        if (fdoc.contains("networks") && fdoc["networks"].is_object()) {
            for (auto it = fdoc["networks"].begin(); it != fdoc["networks"].end(); ++it) {
                if (it.value().is_object() && it.value().contains("vc_count")) {
                    snap.vc_count[it.key()] = it.value()["vc_count"].get<unsigned>();
                }
            }
        }
    } catch (const std::exception& exc) {
        snap.source_error = true;
        snap.source_error_detail = std::string("fabric 声明源 JSON 畸形: ") + exc.what();
        return snap;
    }
    std::ifstream proto(protocol_instances_path);
    if (!proto) {
        snap.source_error = true;
        snap.source_error_detail = "协议实例声明源不可读: " + protocol_instances_path;
        return snap;
    }
    try {
        const auto pdoc = nlohmann::json::parse(proto);
        if (pdoc.contains("instances") && pdoc["instances"].is_array()) {
            std::set<std::string> seen_ids;
            for (const auto& inst : pdoc["instances"]) {
                if (!inst.is_object())
                    continue;
                if (!inst.contains("vc_binding"))
                    continue;
                const auto& vb = inst["vc_binding"];
                if (!vb.is_object())
                    continue;
                // ── `instance_id` —— `per_network_orderings` 的逐实例标识 ──
                // ⚠️ **缺 `id` / `id` 非字符串 / `id` 重复 ⇒ `source_error`**(配置错误)
                //   ⇒ ⛔ **不静默排除** —— 否则红因指认不到人(per design D-2 的 loader 畸形口径表)。
                if (!inst.contains("id") || !inst["id"].is_string()) {
                    snap.source_error = true;
                    snap.source_error_detail = "协议实例声明源某实例缺 `id` 或 `id` 非字符串";
                    return snap;
                }
                const std::string instance_id = inst["id"].get<std::string>();
                if (!seen_ids.insert(instance_id).second) {
                    snap.source_error = true;
                    snap.source_error_detail = "协议实例声明源 `id` 重复: " + instance_id;
                    return snap;
                }
                for (auto net = vb.begin(); net != vb.end(); ++net) {
                    if (!net.value().is_object())
                        continue;
                    std::map<std::string, unsigned> mapping;
                    for (auto cls = net.value().begin(); cls != net.value().end(); ++cls) {
                        if (cls.value().is_number_integer()) {
                            snap.used[net.key()].insert(cls.value().get<unsigned>());
                            mapping[cls.key()] = cls.value().get<unsigned>();
                        }
                    }
                    // ⚠️ **判定 MUST 在 `std::move` 之前取** —— `mapping` 被 move 后即为空
                    //   ⇒ 事后判 `mapping.empty()` 恒真 ⇒ 会把**全部**实例跳过(实测踩过)。
                    const bool has_mapping = !mapping.empty();
                    if (has_mapping)
                        snap.per_network_mappings[net.key()].push_back(std::move(mapping));
                    // ── `per_network_orderings` —— 收集 `ordering_assumption[network]` ──
                    // ⚠️ **收集口径 MUST 逐字复刻上行的 push 条件**(`!mapping.empty()`)
                    //   ⇒ 两个字段的实例集合**恒等**(per design D-2 ② / metis P0-3)。
                    // ⚠️ **⛔ 不以 `ordering_assumption` 为驱动** —— 该 network 缺声明时
                    //   本实例**仍**要被收集(其 ordering 映射为**空** = 「未声明」),
                    //   否则缺声明的实例会被静默排除(per AC-9)。
                    // ⚠️ **key 保持字符串** ⇒ 不做数值化 / 规范化(per design D-2 ④)。
                    if (!has_mapping)
                        continue;
                    std::map<std::string, std::string> orderings;
                    if (inst.contains("ordering_assumption") &&
                        inst["ordering_assumption"].is_object()) {
                        const auto& oa = inst["ordering_assumption"];
                        const auto oit = oa.find(net.key());
                        // ⚠️ `ordering_assumption[network]` **非对象** ⇒ 按「缺声明」处理
                        //   (空映射)⇒ 由 (b) 的完备性判红(per design D-2 的 loader 畸形口径表)。
                        if (oit != oa.end() && oit->is_object()) {
                            for (auto vc = oit->begin(); vc != oit->end(); ++vc) {
                                if (vc.value().is_string())
                                    orderings[vc.key()] = vc.value().get<std::string>();
                            }
                        }
                    }
                    snap.per_network_orderings[net.key()].emplace_back(instance_id,
                                                                        std::move(orderings));
                }
            }
        }
    } catch (const std::exception& exc) {
        snap.source_error = true;
        snap.source_error_detail = std::string("协议实例声明源 JSON 畸形: ") + exc.what();
        return snap;
    }
    return snap;
}

inline ContractVerdict evaluate_vc_reservation(const CollectivePlaneDeclaration& decl,
                                                const VcBindingSnapshot& snap,
                                                std::string& detail) {
    if (decl.vc_reservation.empty()) {
        // **Decision D**(`ADR-CEP-01` 的 SU 2026-11-03):空预留**不再**默认 PASS。
        // 必须由声明源显式声明「本拓扑不提供隔离 VC」的四字段 ⇒ 否则判红。
        const auto& vd = decl.vc_reservation_declaration;
        if (!vd.present) {
            detail = "collective_vc_reservation 为空且缺 vc_reservation_declaration —— "
                     "空预留须显式声明不可用(per ADR-CEP-01 Decision D),"
                     "否则 CP-03 对不同拓扑**恒真**、不具鉴别力";
            return ContractVerdict::FAIL;
        }
        std::string missing;
        const auto need = [&](bool ok, const char* k) {
            if (ok)
                return;
            if (!missing.empty())
                missing += '/';
            missing += k;
        };
        need(!vd.status.empty(), "status");
        need(!vd.reason.empty(), "reason");
        need(!vd.owner.empty(), "owner");
        need(!vd.revisit_trigger.empty(), "revisit_trigger");
        if (!missing.empty()) {
            detail = "vc_reservation_declaration 四字段不全(缺 " + missing + ')';
            return ContractVerdict::FAIL;
        }
        // ⚠️ **`status` 值域 = 2 值**(per `ADR-CEP-01` SU#4 **E.6** 取代 D.4 的 `V6-a`):
        //   `"unavailable"`(本拓扑不提供隔离 VC)· `"shared_no_isolation"`(M-2:共享 VC + 四条证书)
        if (vd.status != "unavailable" && vd.status != "shared_no_isolation") {
            detail = "vc_reservation_declaration.status 非 2 值之一(\"unavailable\" | "
                     "\"shared_no_isolation\")(实为 \"" + vd.status + "\")";
            return ContractVerdict::FAIL;
        }
        if (vd.status == "shared_no_isolation") {
            // **M-2**:预留表为空是**预期**形态(集合平面**继承**既有实例的 VC 空间)
            // ⇒ 由 **V6-d** 的四条证书守门(⛔ **不**在此处判「预留为空 ⇒ 不合格」)
            if (vd.certificate_scope.empty()) {
                detail = "status = \"shared_no_isolation\" 但 certificate_scope 为空 ⇒ "
                         "M-2 覆盖范围不可判定";
                return ContractVerdict::FAIL;
            }
            for (const auto& e : vd.certificate_scope) {
                if (e.plane.empty() || e.network.empty()) {
                    detail = "certificate_scope 某项缺 plane / network";
                    return ContractVerdict::FAIL;
                }
                if (snap.vc_count.find(e.network) == snap.vc_count.end()) {
                    detail = "certificate_scope 的 network \"" + e.network +
                             "\" 未在 fabric 声明源登记(NS-R1:单点权威在 fabric.json)";
                    return ContractVerdict::FAIL;
                }
            }
            detail = "M-2 共享模式(status = shared_no_isolation);证书作用域 " +
                     std::to_string(vd.certificate_scope.size()) +
                     " 项 ⇒ 由 V6-d 的四条证书守门(per ADR-CEP-01 SU#4 E.6)";
            return ContractVerdict::PASS;
        }
        detail = "未预留任何 collective VC;已显式声明 unavailable(owner=" + vd.owner +
                 ";per ADR-CEP-01 Decision D)";
        return ContractVerdict::PASS;
    }
    for (const auto& [net, vc] : decl.vc_reservation) {
        if (vc > 3u) {
            detail = net + ".vc" + std::to_string(vc) + " 超出值域 0-3(per noc_bundles_tlm.hh)";
            return ContractVerdict::FAIL;
        }
        auto cit = snap.vc_count.find(net);
        if (cit == snap.vc_count.end()) {
            detail = net + " 未在 fabric 声明源登记(NS-R1:单点权威在 fabric.json)";
            return ContractVerdict::FAIL;
        }
        if (vc >= cit->second) {
            detail = net + ".vc" + std::to_string(vc) + " 越界(该网络 vc_count = " +
                     std::to_string(cit->second) + ")";
            return ContractVerdict::FAIL;
        }
        auto uit = snap.used.find(net);
        if (uit != snap.used.end() && uit->second.count(vc) != 0) {
            detail = net + ".vc" + std::to_string(vc) +
                     " 已被 coherence 协议的 vc_binding 占用 ⇒ 死锁通道隔离被破坏(抓取点 3)";
            return ContractVerdict::FAIL;
        }
    }
    detail = "collective VC 预留(" + std::to_string(decl.vc_reservation.size()) +
             " 条)与 coherence vc_binding 不冲突";
    return ContractVerdict::PASS;
}

/// **V6-c 前提约束**(per `ADR-CEP-01` SU 2026-11-03(#1) D.4)——
/// 声明 `status: unavailable` 时,拓扑中**不得**存在**真实 fabric 集合流量载体**(仅本地模型)。
///
/// ⚠️ **归因 id = `CP-03-VC-PRECONDITION`**(per `ADR-CEP-01` SU 2026-11-03(#3) I.1 —— **唯一** id)
/// ⇒ ⛔ **不新增** `ContractRule`(`kContractRuleCount == 6` 是被测试硬断言的契约面)
/// ⇒ 本函数作为 **`CP-03` 行**的**子判据**:调用方把结论**折进** `CP-03` 的 verdict,
///    并在 `detail` 头部加 **`[CP-03-VC-PRECONDITION]`** 前缀 ⇒ 反向 fixture 按
///    **精确相等**匹配该前缀(⛔ 不用子串前缀匹配 —— 否则 `CP-03` 会命中它)。
///
/// ⚠️ **判据口径**(per 台账 Entry #187 · oracle R2 / metis):
///   ① 只判**非空**绑定值(loader 把 `null` 物化成**空串**以保留键 ⇒ 空串**不**判 FAIL);
///   ② `plane_binding` 为**零键** ⇒ **SKIP**(⛔ 禁 vacuous PASS);
///   ③ 白名单**从 plane 注册表派生**(`collective_plane.hh` 的 `kCollectivePlaneRegistry`
///      —— **单源在定义点**)⇒ **未登记**的 plane 名 ⇒ **FAIL**
///      (⇒ 新增 plane 实现却漏登记 ⇒ 绑定到它时**必红** ⇒ 不可能「静默通过」)。
inline ContractVerdict evaluate_vc_precondition(const CollectivePlaneDeclaration& decl,
                                                std::string& detail) {
    static const char* kPrefix = "[CP-03-VC-PRECONDITION] ";
    const auto& vd = decl.vc_reservation_declaration;
    if (!vd.present || vd.status.empty()) {
        detail = std::string(kPrefix) +
                 "未声明 vc_reservation_declaration ⇒ V6-c 不适用(交由 CP-03 空预留门判定)";
        return ContractVerdict::SKIP;
    }
    if (vd.status != "unavailable") {
        detail = std::string(kPrefix) + "声明 status = \"" + vd.status +
                 "\"(非 unavailable)⇒ V6-c 前提约束不适用"
                 "(M-2 共享模式下改由 **V6-d** 的四条证书守门,per ADR-CEP-01 SU#4 E.6)";
        return ContractVerdict::SKIP;
    }
    if (decl.plane_binding.empty()) {
        detail = std::string(kPrefix) +
                 "plane_binding 为空(零键)⇒ 无可检查对象 ⇒ SKIP(禁 vacuous PASS)";
        return ContractVerdict::SKIP;
    }
    for (const auto& [instance, plane] : decl.plane_binding) {
        if (plane.empty())
            continue; // `null` 绑定 ⇒ 该实例**不启用** collective ⇒ 不判
        const CollectivePlaneRegistryEntry* e = find_collective_plane(plane.c_str());
        if (e == nullptr) {
            detail = std::string(kPrefix) + "实例 `" + instance + "` 绑定的 plane `" + plane +
                     "` **未在** plane 注册表登记 ⇒ 声明不自洽(新 plane 实现必须登记局部性)";
            return ContractVerdict::FAIL;
        }
        if (!e->is_local_model) {
            detail = std::string(kPrefix) + "实例 `" + instance + "` 绑定的 plane `" + plane +
                     "` **不是本地模型** ⇒ 违反 V6-c(声明 unavailable 时不得存在真实 fabric 集合流量载体)";
            return ContractVerdict::FAIL;
        }
    }
    detail = std::string(kPrefix) + "全部绑定均为**本地模型**(" +
             std::to_string(decl.plane_binding.size()) + " 个绑定)⇒ V6-c 前提约束成立";
    return ContractVerdict::PASS;
}

// ═══════════════════════════════════════════════════════════════════════
// **未检验项登记**(C-4 的输入)—— **唯一真源** = 规约载体
// ═══════════════════════════════════════════════════════════════════════
// ⚠️ **为什么是「输入」而不是「判据面自己读」**:C-4 判的是「未检验项**存在、非空、
//   且未被冒充成已满足**」⇒ 未检验项的**内容**归**规约载体**(U-1 / U-2)⇒ 判据面
//   **只判形式** ⇒ ⛔ **不复制** U-1 / U-2 表(禁双实现)。
struct UntestedRegistry {
    /// 每项 = `(ref, statement)`
    std::vector<std::pair<std::string, std::string>> items;
};

/// **默认登记** —— 由规约载体 `ualink_inc_state_spec.hh` 提供(⛔ **不复制**)
inline UntestedRegistry default_untested_registry() {
    UntestedRegistry reg;
    for (const auto& u : ualink_inc::kUntestedItems)
        reg.items.emplace_back(std::string(u.ref), std::string(u.statement));
    return reg;
}

// ═══════════════════════════════════════════════════════════════════════
// **V6-d 共享模式证书** —— per `ADR-CEP-01` SU#4 的 **E.3.1**(四条判据 + 归因 id 纪律)
//                              与 **E.6**(取代 D.4 的 `V6-a` 行)
// ═══════════════════════════════════════════════════════════════════════
// ⚠️ **归因 id 纪律**(per E.3.1):四条**共用** `CP-03-VC-CERTIFICATE`,靠 `detail`
//   **子标记**区分;C-2 **复用** `ADR-CEP-09` 既有的 `CP-09-IC1`(⛔ **不新造**)。
//   ⇒ 前缀按**完整精确相等**匹配(⛔ 不用子串前缀匹配 —— 否则 `CP-03` 会命中)。
// ⚠️ **不新增** `ContractRule`(`kContractRuleCount == 6` 是被测试硬断言的契约面)
//   ⇒ 本函数作为 **`CP-03` 行**的**子判据**:调用方把结论**折进** `CP-03` 的 verdict。
// ⚠️ ⛔ **不得**以「重跑 `evaluate_channel_dependency_gate`」当证书(per **E.4**:
//   边按 network 声明 ⇒ 诱导子图恒无环 ⇒ 该闸对 `vc_binding` 的语义分配**恒真**)。
inline ContractVerdict evaluate_shared_mode_certificate(const CollectivePlaneDeclaration& decl,
                                                         const VcBindingSnapshot& snap,
                                                         const UntestedRegistry& untested,
                                                         std::string& detail) {
    static const char* kC1 = "[CP-03-VC-CERTIFICATE/C-1\u2032] ";
    static const char* kC2 = "[CP-09-IC1] ";
    static const char* kC3 = "[CP-03-VC-CERTIFICATE/C-3] ";
    static const char* kC4 = "[CP-03-VC-CERTIFICATE/C-4] ";
    // ⚠️ **新判据的 tag**(per 台账 Entry #344 ⑨ 的 K-2):共用 `CP-03-VC-CERTIFICATE` 前缀
    //   + `detail` 子标记;⛔ **不用** `C-1′-b` —— `C-1′` 在 `ADR-CEP-01 §E.3.1` 只定义
    //   「槽位语义继承」⇒ 借其名会掩盖这是新决策(per K-2 的选项 C 否决)。
    // ⚠️ **尾部空格**是既有约定(`:884-888` 四个常量均以 `] ` 结尾)⇒ 本常量**必须**同样带。
    static const char* kR1b = "[CP-03-VC-CERTIFICATE/R1-b] ";
    // ⚠️ **C-1′-S 的 tag**(per K-2):锚点 = `ADR-CEP-01` 末尾 `## Status Update`
    //   (它是 `E.3.3` 的**适用域判据化** ⇒ 主题归属 `ADR-CEP-01`)。
    static const char* kR1c = "[CP-03-VC-CERTIFICATE/R1-c] ";
    static const char* kAll = "[CP-03-VC-CERTIFICATE] ";

    const auto& vd = decl.vc_reservation_declaration;
    if (!vd.present || vd.status.empty()) {
        detail = std::string(kAll) +
                 "未声明 vc_reservation_declaration ⇒ V6-d 不适用(交由 CP-03 空预留门判定)";
        return ContractVerdict::SKIP;
    }
    if (vd.status != "shared_no_isolation") {
        detail = std::string(kAll) + "声明 status = \"" + vd.status +
                 "\"(非 shared_no_isolation)⇒ V6-d 不适用(由 V6-c 守门)";
        return ContractVerdict::SKIP;
    }
    if (vd.certificate_scope.empty()) {
        detail = std::string(kAll) + "certificate_scope 为空 ⇒ M-2 覆盖范围不可判定";
        return ContractVerdict::FAIL;
    }
    for (const auto& entry : vd.certificate_scope) {
        if (entry.plane.empty() || entry.network.empty()) {
            detail = std::string(kAll) + "certificate_scope 某项缺 plane / network";
            return ContractVerdict::FAIL;
        }
        const auto mit = snap.per_network_mappings.find(entry.network);
        // ── **C-1′ 槽位语义继承** ────────────────────────────────────────
        // ① **结构面**:集合平面**不得**自带独立 VC 绑定(声明源里**不得**出现
        //    `collective_plane_vc_binding` 块)—— per `ADR-CEP-01` E.3.1 的 C-1′ 与 **E.9** 的反 fixture。
        if (decl.collective_plane_vc_binding_present) {
            detail = std::string(kC1) + "声明源含 `collective_plane_vc_binding` 块(" +
                     std::to_string(decl.collective_plane_vc_binding_entries.size()) +
                     " 条:" + (decl.collective_plane_vc_binding_entries.empty()
                                   ? std::string("(空)")
                                   : decl.collective_plane_vc_binding_entries.front()) +
                     ")⇒ 集合平面**自带独立 VC 绑定** ⛔ 载体必须是**继承**";
            return ContractVerdict::FAIL;
        }
        if (mit == snap.per_network_mappings.end() || mit->second.empty()) {
            detail = std::string(kC1) + "网络 `" + entry.network +
                     "` **无任何有 vc_binding 的既有实例** ⇒ 继承**无主体**(⛔ 禁 vacuous PASS)";
            return ContractVerdict::FAIL;
        }
        {
            const auto& first = mit->second.front();
            for (std::size_t i = 1; i < mit->second.size(); ++i) {
                const auto& other = mit->second[i];
                if (other.size() != first.size()) {
                    detail = std::string(kC1) + "网络 `" + entry.network +
                             "` 的实例映射**类集合不一致** ⇒ 继承不良定义";
                    return ContractVerdict::FAIL;
                }
                for (const auto& [cls, vc] : first) {
                    const auto oit = other.find(cls);
                    if (oit == other.end() || oit->second != vc) {
                        detail = std::string(kC1) + "网络 `" + entry.network +
                                 "` 的实例映射在类 `" + cls + "` 上**不一致** ⇒ 继承不良定义";
                        return ContractVerdict::FAIL;
                    }
                }
            }
        }
        // ── **C-2 VC 覆盖完整** ─────────────────────────────────────────
        {
            const auto cit = snap.vc_count.find(entry.network);
            if (cit == snap.vc_count.end()) {
                detail = std::string(kC2) + "网络 `" + entry.network + "` 未在 fabric 声明源登记";
                return ContractVerdict::FAIL;
            }
            std::set<unsigned> image;
            for (const auto& mapping : mit->second)
                for (const auto& [cls, vc] : mapping) {
                    (void)cls;
                    image.insert(vc);
                }
            for (unsigned vc = 0; vc < cit->second; ++vc) {
                if (image.count(vc) == 0) {
                    detail = std::string(kC2) + "网络 `" + entry.network +
                             "` 的继承映射**未覆盖** vc" + std::to_string(vc) +
                             "(该网 vc_count = " + std::to_string(cit->second) + ")";
                    return ContractVerdict::FAIL;
                }
            }
        }
        // ── **(b) / `R1-b` 排序假设逐 VC 一致** ─────────────────────────
        // 位置 = **C-2 之后、C-3 之前**(per design D-6):(b) 的完备性基准 =
        // `snap.vc_count[network]` ⇒ 需先由 C-2 保证该 network 已在 fabric 登记。
        //
        // ⚠️ **作用域 = 条件化口径**(per `T-C2-⓪`):**仅** `certificate_scope` 内的 network
        //   参与 ⇒ `compute_noc` 按 `ADR-CEP-01 §E.3.3` **不属 M-2** ⇒ 允许不一致。
        // ⚠️ **实例集合 = 该 network 上所有有 `vc_binding` 的实例** —— 由
        //   `per_network_orderings` 直接给出(收集口径与 `per_network_mappings` 恒等)
        //   ⇒ ⛔ **不得**改以 `ordering_assumption` 为驱动(否则缺声明的实例被静默排除)。
        {
            const auto oit = snap.per_network_orderings.find(entry.network);
            // b-1 集合非空 —— ⚠️ **结构性不可达**(C-1′ `:923-926` 已先判同一情形并 return)
            //   ⇒ 保留**仅作防御**,⛔ **不得**被读作一条独立判据。
            if (oit == snap.per_network_orderings.end() || oit->second.empty()) {
                detail = std::string(kR1b) + "网络 `" + entry.network +
                         "` **无任何有 vc_binding 的既有实例** ⇒ 排序假设**无主体**(⛔ 禁 vacuous PASS)";
                return ContractVerdict::FAIL;
            }
            const auto& vcit = snap.vc_count.find(entry.network);
            // ⚠️ C-2 已保证该 network 在 fabric 登记 ⇒ 此处 `vc_count` 必然存在。
            const unsigned vc_count = (vcit == snap.vc_count.end()) ? 0u : vcit->second;
            // ── b-2 key 形态 → b-2.5 越界 → b-3 完备 → b-4 跨实例全等 ──
            std::map<unsigned, std::string> reference;  // vc → ordering(首个实例为参照)
            bool have_reference = false;
            for (const auto& [instance_id, orderings] : oit->second) {
                std::map<unsigned, std::string> parsed;
                for (const auto& [vc_key, ordering] : orderings) {
                    // b-2 **key 形态**:非空 ∧ 全 ASCII 数字 ∧ (长度 > 1 ⇒ 首位非 '0')
                    //   ⇒ ⛔ **不用** `stoul` —— 它接受 `" 4"`、静默接受 `"04"`。
                    bool shape_ok = !vc_key.empty();
                    for (char ch : vc_key) {
                        if (ch < '0' || ch > '9')
                            shape_ok = false;
                    }
                    if (shape_ok && vc_key.size() > 1 && vc_key.front() == '0')
                        shape_ok = false;  // 前导零 ⇒ 规范化拒绝(与 `"4"` 语义分裂)
                    if (!shape_ok) {
                        detail = std::string(kR1b) + "实例 `" + instance_id + "` 在网络 `" +
                                 entry.network + "` 的 ordering key `" + vc_key +
                                 "` **非规范十进制**(⛔ 须为规范十进制整数,⛔ 无前导零)";
                        return ContractVerdict::FAIL;
                    }
                    // 形态合法 ⇒ 转换(`from_chars`;溢出 ⇒ 越界)
                    unsigned vc = 0;
                    const char* first = vc_key.data();
                    const char* last = first + vc_key.size();
                    const auto res = std::from_chars(first, last, vc);
                    if (res.ec != std::errc{} || res.ptr != last) {
                        // b-2.5 **越界/溢出** ⇒ ⛔ 不得抛异常、⛔ 不得当作 0
                        detail = std::string(kR1b) + "实例 `" + instance_id + "` 在网络 `" +
                                 entry.network + "` 的 ordering key `" + vc_key +
                                 "` **数值溢出或越界**(该网 vc_count = " +
                                 std::to_string(vc_count) + ")";
                        return ContractVerdict::FAIL;
                    }
                    if (vc >= vc_count) {
                        // b-2.5 **越界** —— ⚠️ **必须先判越界再判缺失**:
                        //   否则 `"3"` → `"4"` 的变异会误报成「完备性不足」⇒ 归因不稳。
                        detail = std::string(kR1b) + "实例 `" + instance_id + "` 在网络 `" +
                                 entry.network + "` 的 ordering key `" + vc_key +
                                 "` **越界**(该网 vc_count = " + std::to_string(vc_count) + ")";
                        return ContractVerdict::FAIL;
                    }
                    parsed[vc] = ordering;
                }
                // b-3 **完备**:该实例的 key 集合 SHALL 恰为 `0 .. vc_count-1`
                for (unsigned vc = 0; vc < vc_count; ++vc) {
                    if (parsed.count(vc) == 0) {
                        detail = std::string(kR1b) + "实例 `" + instance_id + "` 在网络 `" +
                                 entry.network + "` 的 ordering **未覆盖** vc" + std::to_string(vc) +
                                 "(该网 vc_count = " + std::to_string(vc_count) + ")";
                        return ContractVerdict::FAIL;
                    }
                }
                // b-4 **跨实例全等**:同一 vc 上各实例的 ordering 值 SHALL 相同
                if (!have_reference) {
                    reference = parsed;
                    have_reference = true;
                } else {
                    for (const auto& [vc, ordering] : reference) {
                        const auto pit = parsed.find(vc);
                        if (pit == parsed.end() || pit->second != ordering) {
                            detail = std::string(kR1b) + "网络 `" + entry.network + "` 的实例 `" +
                                     instance_id + "` 在 `vc" + std::to_string(vc) +
                                     "` 上的排序假设**与其它实例不一致** ⇒ 混排语义漂移";
                            return ContractVerdict::FAIL;
                        }
                    }
                }
            }
        }
        // ── **C-3 控制面与数据面互斥**(声明级)──────────────────────────
        {
            const CollectivePlaneRegistryEntry* e = find_collective_plane(entry.plane.c_str());
            if (e == nullptr) {
                detail = std::string(kC3) + "plane `" + entry.plane +
                         "` **未在** plane 注册表登记 ⇒ 声明不自洽";
                return ContractVerdict::FAIL;
            }
            if (e->is_local_model) {
                detail = std::string(kC3) + "plane `" + entry.plane +
                         "` 是**本地模型** ⇒ 不承载真实 fabric 集合流量 ⇒ 不在 M-2 覆盖内";
                return ContractVerdict::FAIL;
            }
            if (!e->enforces_control_plane_exclusion) {
                detail = std::string(kC3) + "plane `" + entry.plane +
                         "` **未声明**承担 C-3(控制面与数据面互斥)";
                return ContractVerdict::FAIL;
            }
        }
    }
    // ── **(C-1′-S) / `R1-c` scope 完备性** ────────────────────────────
    // 位置 = **scope 项循环之后、C-4 之前**(per design D-5 / D-6 的**修订**)。
    //
    // ⚠️ **⛔ 为什么不是「循环之前」**(实测证据):既有 C-3 的两条反向 fixture
    //   (`test/test_cep_ualink_inc.cc` 的 C-3 段)采用「**改写** `certificate_scope[0].plane`」
    //   的变异形态 ⇒ 若本判据在循环前,它会**先于** C-3 判红(membership 因 plane 被改写而不成立)
    //   ⇒ 既有断言 `rfind("[CP-03-VC-CERTIFICATE/C-3]", 0) == 0` **必失败** ⇒ **抢归因**。
    //   ⇒ 「循环后」使既有 6 条反向 fixture **零改动**。
    // ⚠️ **代价(L-6)**:first-failure-wins ⇒ 若 scope 漏登记**同时**循环内有别的失败,
    //   先报循环内的失败 ⇒ scope 缺口**可能被遮蔽** ⇒ ⛔ 不得声称「一次失败报出全部问题」。
    //
    // ⚠️ **方向 = 声明 ⇒ scope 完备性**(⛔ 不是「scope 项 ⇒ 声明支持」方向):
    //   后者**检不出**「scope 漏登记」⇒ 本判据遍历 `decl.plane_binding`(**声明**侧),
    //   ⛔ 不遍历 `certificate_scope`(那是循环内的事)。
    {
        for (const auto& [instance, plane] : decl.plane_binding) {
            // s-1 显式 `null`(loader 物化成空串)⇒ 该实例**不启用** collective ⇒ 跳过
            //   (与 V6-c 的判据口径同型;per `ADR-CEP-01` E.3.3 的「`plane_binding` 为 null
            //    的实例**不在**范围内」)。
            if (plane.empty())
                continue;
            // s-2 **plane 未登记** ⇒ FAIL
            //   ⚠️ **诚实差异**:`V6-c` 的同类检查只在 `status == "unavailable"` 时生效;
            //   M-2 模式(`shared_no_isolation`)下 V6-c 为 **SKIP** ⇒ 若本判据也跳过,
            //   「plane 未登记」在 M-2 下**无任何载体** ⇒ 本判据**自带**这半步(否则是覆盖洞)。
            const CollectivePlaneRegistryEntry* e = find_collective_plane(plane.c_str());
            if (e == nullptr) {
                detail = std::string(kR1c) + "实例 `" + instance + "` 绑定的 plane `" + plane +
                         "` **未在** plane 注册表登记 ⇒ 声明不自洽";
                return ContractVerdict::FAIL;
            }
            // s-3 **本地模型** ⇒ 跳过(不承载真实 fabric 集合流量 ⇒ 不在 M-2 覆盖内;
            //   与 C-3 的 `is_local_model` 语义同型)。`nvlink_4 → LocalCollectivePlane` 走此分支。
            if (e->is_local_model)
                continue;
            // s-4 该实例**无任何** `vc_binding` ⇒ M-2 **无主体** ⇒ FAIL
            //   (对称 C-1′ 的「无实例 ⇒ FAIL」;⛔ 禁 vacuous PASS)。
            //   ⚠️ 判定口径 = 在 `per_network_orderings` 的**任一** network 下能查到该实例
            //     (该字段的收集口径 = 「有 `vc_binding`」⇒ 查不到 ⟺ 无 `vc_binding`)。
            std::vector<std::string> instance_networks;
            for (const auto& [network, entries] : snap.per_network_orderings) {
                for (const auto& [instance_id, orderings] : entries) {
                    if (instance_id == instance) {
                        instance_networks.push_back(network);
                        break;
                    }
                }
            }
            if (instance_networks.empty()) {
                detail = std::string(kR1c) + "实例 `" + instance + "` 绑定到真实 fabric plane `" +
                         plane + "` 但**无任何 `vc_binding`** ⇒ M-2 **无主体**(⛔ 禁 vacuous PASS)";
                return ContractVerdict::FAIL;
            }
            // s-5 该实例 `vc_binding` 的**每个** network N ⇒ `(plane, N)` MUST 在 scope 内
            for (const auto& network : instance_networks) {
                bool in_scope = false;
                for (const auto& scope_entry : vd.certificate_scope) {
                    if (scope_entry.plane == plane && scope_entry.network == network) {
                        in_scope = true;
                        break;
                    }
                }
                if (!in_scope) {
                    // ⚠️ **红因文本**:本文本 MUST **含**「不在 `certificate_scope`」
                    //   且 ⛔ **不含** s-2 的措辞 ⇒ 两条判据的归因**可区分**(AC-5 的硬要求)。
                    detail = std::string(kR1c) + "实例 `" + instance + "` 绑定 plane `" + plane +
                             "` 且其 `vc_binding` 含网络 `" + network + "` ⇒ 但 `(" + plane +
                             ", " + network +
                             ")` **不在 `certificate_scope`** 内 ⇒ M-2 覆盖范围**不完备**";
                    return ContractVerdict::FAIL;
                }
            }
        }
    }
    // ── **C-4 未检验项显式登记** ───────────────────────────────────────
    if (untested.items.empty()) {
        detail = std::string(kC4) + "未检验项登记**为空** ⇒ 未检验项未被显式登记";
        return ContractVerdict::FAIL;
    }
    for (const auto& item : untested.items) {
        if (item.first.empty()) {
            detail = std::string(kC4) + "未检验项登记某项**缺 ref**";
            return ContractVerdict::FAIL;
        }
        if (item.second.find("已验证") != std::string::npos ||
            item.second.find("已满足") != std::string::npos) {
            detail = std::string(kC4) + "未检验项 `" + item.first +
                     "` 的表述含「已验证 / 已满足」⇒ 未检验项被冒充成已满足";
            return ContractVerdict::FAIL;
        }
    }
    detail = std::string(kAll) +
             "M-2 共享模式**六条**证书全绿(C-1′ / C-2 / R1-b / C-3 / R1-c / C-4);作用域 " +
             std::to_string(vd.certificate_scope.size()) + " 项;未检验项 " +
             std::to_string(untested.items.size()) + " 项已登记";
    return ContractVerdict::PASS;
}

/// **CP-04 区域互斥** —— 与行为面**同源**:判据直接调 `LocalCollectivePlane` 的注册路径,
/// 而不是**另写一份**重叠检测(禁双实现,per 队列 #4 纪律)。
inline ContractVerdict evaluate_region_exclusion(const CollectivePlaneDeclaration& decl,
                                                 std::string& detail) {
    LocalCollectivePlane plane;
    std::size_t ok_count = 0;
    // 按**声明的 group 编号**建 group(per critic)—— 每个 gid 一个 group,
    // 同 gid 的多个 region 走**同一个** group ⇒ 与真实场景(group 持有多 region)一致。
    std::map<group_id_t, group_id_t> gid_map;
    for (const auto& [range, gm] : decl.registered_regions) {
        auto git = gid_map.find(gm.first);
        if (git == gid_map.end()) {
            const group_id_t created = plane.group_create({1, 2, 3}, GroupAttrs{});
            git = gid_map.emplace(gm.first, created).first;
        }
        const group_id_t gid = git->second;
        const Status st = plane.group_register_region(gid, range, gm.second);
        if (st == Status::Ok) {
            ++ok_count;
            continue;
        }
        if (st == Status::RegionOverlap) {
            detail = "registered_regions 存在重叠区间 ⇒ 违反区域互斥(CEP-13)";
            return ContractVerdict::FAIL;
        }
        detail = std::string("registered_regions 某项注册失败: ") + status_name(st);
        return ContractVerdict::FAIL;
    }
    detail = "已注册 region " + std::to_string(ok_count) + " 条,无重叠(CEP-13 成立)";
    return ContractVerdict::PASS;
}

/// **CP-05 完成域判别** —— group-scoped 字段**不得**出现在 coherence 侧接口/契约。
///
/// ⚠️ **2026-11-03 扩展**(per 队列 #13 实现层 · 台账 Entry #187):
///   ① 标识清单**补** `collective_region_table` —— coherence 侧**不得**出现区域表类型
///      (per `ADR-CEP-03` SU(#2) F.4「标识清单补 `collective_region_table`」+ **复用** `CP-05`);
///   ② 扫描面**可扩展**(多个 coherence / 源端侧文件)⇒ 由 `ContractPaths.coherence_side_extra` 注入。
///
/// ⚠️ **扩展面必须是「真正的 coherence / 源端侧」文件** —— ⛔ **不得**把 collective 侧的
///   adapter 头塞进来(那只会「证明没扫错文件」= 恒真);adapter 的「不暴露区域表」
///   由 `NVA-01` 独立承担(⇒ 不构成第二处归因)。
inline ContractVerdict evaluate_completion_domain(const std::vector<std::string>& coherence_side_paths,
                                                   std::string& detail) {
    static const char* kGroupScoped[] = {"group_id", "member_set", "CollectiveReq", "CollectiveEvt",
                                         "group_create", "group_register_region",
                                         "collective_barrier", "collective_region_table"};
    for (const auto& path : coherence_side_paths) {
        std::ifstream in(path);
        if (!in) {
            detail = "coherence 侧契约不可读: " + path;
            return ContractVerdict::FAIL;
        }
        std::ostringstream ss;
        ss << in.rdbuf();
        // ⚠️ **去注释**后再查 —— 否则 coherence 侧注释里提及 `group_id` 即假阳性 FAIL
        const std::string text = strip_cpp_comments(ss.str());
        for (const char* g : kGroupScoped) {
            if (text.find(g) != std::string::npos) {
                detail = std::string("coherence 侧(") + path + ")出现 group-scoped 标识 `" + g +
                         "` ⇒ 违反完成域判别规则(requester-scoped → Coherence / group-scoped → Collective)";
                return ContractVerdict::FAIL;
            }
        }
    }
    detail = "coherence 侧(" + std::to_string(coherence_side_paths.size()) + " 个文件)未出现任何 group-scoped 标识";
    return ContractVerdict::PASS;
}

/// **CP-05 完成域判别** —— **单路径**入口(**保持既有行为**,既有测试依赖此签名)。
inline ContractVerdict evaluate_completion_domain(const std::string& coherence_side_path,
                                                   std::string& detail) {
    return evaluate_completion_domain(std::vector<std::string>{coherence_side_path}, detail);
}


/// **CP-06 抓取点可测性登记** —— 解析 `ADR-CEP-01` 的 Status Update 表格,
/// 逐条核对 7 个抓取点的覆盖状态。
///
/// ⚠️ 权威源 = ADR 文本里的**表格**(per planner 产出的 S4 修);
/// 禁「文档里有这张表就通过」与「测试自建期望集 vs 自建实际集」的恒真写法。
struct CatchpointCoverage {
    /// 抓取点编号 → 该抓取点的可测性裁决文本
    std::map<std::string, std::string> verdicts;
    /// 解析到的抓取点条数
    std::size_t parsed = 0;
    bool source_error = false;
    std::string source_error_detail;
};

/// 该段内是否含**抓取点登记表**的表格形态(行首 `| **N**(`)—— 与标题措辞解耦
inline bool segment_has_catchpoint_table(const std::string& seg) {
    std::istringstream in(seg);
    std::string line;
    while (std::getline(in, line)) {
        std::size_t k = 0;
        while (k < line.size() && (line[k] == ' ' || line[k] == '\t' || line[k] == '>'))
            ++k;
        if (k >= line.size() || line[k] != '|')
            continue;
        // 行内出现 `**N**(` 形态
        std::size_t pos = 0;
        while ((pos = line.find("**", pos)) != std::string::npos) {
            const auto e = line.find("**", pos + 2);
            if (e == std::string::npos)
                break;
            const std::string token = line.substr(pos + 2, e - pos - 2);
            bool all_digit = !token.empty();
            for (char c : token)
                if (c < '0' || c > '9')
                    all_digit = false;
            if (all_digit && token.size() == 1 && line.find('(', e) != std::string::npos &&
                line.find('(', e) < line.find('|', e))
                return true;
            pos = e + 2;
        }
    }
    return false;
}

inline CatchpointCoverage parse_catchpoint_coverage(const std::string& adr_text) {
    CatchpointCoverage cov;
    // ⚠️ **必须限定在**「Status Update 2026-10-26 —— §3.3 抓取点的可测性裁决」段内:
    //    ADR 正文里的加粗数字(如 `**7 条**`、`**1**`)会污染全文级解析。
    // ⚠️ **不得硬编码日期 / 不得依赖标题关键词** —— 本仓铁律是「ADR 不可变 = 追加新 Status Update」,
    //    未来对抓取点的**重判**会写进**新**段 ⇒ 硬编码旧日期、或靠标题含「抓取点」三字
    //    (标题可能写成「§3.3 评审检查单更新」)⇒ 重判不可见、闸仍绿(per critic)。
    // ⇒ 判据 = **该段内含抓取点登记表的表格形态**(行首 `| **N**(`)⇒ 与标题措辞解耦。
    std::string scope;
    std::size_t search_from = 0;
    while (true) {
        const auto marker = adr_text.find("## Status Update", search_from);
        if (marker == std::string::npos)
            break;
        const auto next_h2 = adr_text.find("\n## ", marker + 4);
        const std::string seg = (next_h2 == std::string::npos)
                                    ? adr_text.substr(marker)
                                    : adr_text.substr(marker, next_h2 - marker);
        if (segment_has_catchpoint_table(seg))
            scope = seg;  // 保留**最后**一个含抓取点登记表的段
        search_from = (next_h2 == std::string::npos) ? adr_text.size() : next_h2 + 1;
    }
    if (scope.empty())
        scope = adr_text;
    // 抓取点编号在 ADR 里形如 `**1**(高)` / `**2**(高)` / … / `**7**(低)`
    // 裁决文本在同一表格行内。逐行取「首个 **N**(…) 后的单元格」。
    std::istringstream in(scope);
    std::string line;
    while (std::getline(in, line)) {
        if (line.find('|') == std::string::npos)
            continue;
        // 只认**表格行** —— 行首(可含 `> ` blockquote 前缀)必须是 `|`;
        // 正文里的 `**N**` 不算。
        // ⚠️ 必须容忍 `>` 前缀:ADR 的 Status Update 段把表格包在 blockquote 里
        //    (`> | 抓取点 | … |`)⇒ 只认 `|` 会把 7 条抓取点**全部**漏掉(实测 parsed=0)。
        {
            std::size_t k = 0;
            while (k < line.size() &&
                   (line[k] == ' ' || line[k] == '\t' || line[k] == '>'))
                ++k;
            if (k >= line.size() || line[k] != '|')
                continue;
        }
        // 定位 `**N**` 形态
        std::size_t pos = 0;
        while (true) {
            const auto b = line.find("**", pos);
            if (b == std::string::npos)
                break;
            const auto e = line.find("**", b + 2);
            if (e == std::string::npos)
                break;
            const std::string token = line.substr(b + 2, e - b - 2);
            bool all_digit = !token.empty();
            for (char c : token)
                if (c < '0' || c > '9')
                    all_digit = false;
            if (all_digit && token.size() == 1) {
                if (cov.verdicts.count(token) == 0) {
                    // 按**列**取「本 Stage 可测性」列(第 3 列):
                    // | 抓取点 | 内容 | 本 Stage 可测性 | 处置 |
                    // 逐行取整行文本会把第 2 列的「内容」也混进来 ⇒ 关键词匹配失真。
                    std::string rest = line.substr(e + 2);
                    std::string cell3;
                    int col = 0;
                    std::string cur;
                    for (char c : rest) {
                        if (c == '|') {
                            ++col;
                            // ⚠️ 列计数:`rest` 从 `**N**` **之后**开始 ⇒ 第 1 个 `|` 结束的是
                            //    **第 1 列**(如 `**1**(高) |`),第 2 个结束第 2 列(内容),
                            //    **第 3 个**才结束第 3 列(本 Stage 可测性)⇒ 取 col == 3。
                            if (col == 3) {
                                cell3 = cur;
                                break;
                            }
                            cur.clear();
                            continue;
                        }
                        cur.push_back(c);
                    }
                    // 去掉首尾空白
                    const auto trim = [](std::string& v) {
                        while (!v.empty() && (v.front() == ' ' || v.front() == '\t'))
                            v.erase(v.begin());
                        while (!v.empty() && (v.back() == ' ' || v.back() == '\t' || v.back() == '\r'))
                            v.pop_back();
                    };
                    trim(cell3);
                    cov.verdicts[token] = cell3;
                }
            }
            pos = e + 2;
        }
    }
    cov.parsed = cov.verdicts.size();
    return cov;
}

/// 抓取点 → 判据的**显式映射表**。
///
/// ⚠️ 禁「测试自建期望集 vs 自建实际集」的恒真写法:本表是**代码里的显式数据**,
/// 被测的是「**ADR 声称的覆盖 ⊆ 本表的覆盖** 且 判据**实跑通过**」——
/// 即 ADR 若把某个抓取点改判为「可机器检查」而本表未绑定规则 ⇒ 报红。
struct CatchpointBinding {
    const char* id;       // 抓取点编号("1".."7")
    ContractRule rule;    // 覆盖它的判据(ZeroCallEdge 兼作「无覆盖」哨兵)
    bool behavior_side;   // true = 由**行为面**测试覆盖(不在判据清单里)
    bool declared_measurable;  // ADR 声称该抓取点「本 Stage 可机器检查 / 仅声明层可测」
};

inline const std::vector<CatchpointBinding>& catchpoint_bindings() {
    static const std::vector<CatchpointBinding> v = {
        {"1", ContractRule::ZeroCallEdge, false, true},   // 零调用边
        {"2", ContractRule::None, false, false},          // 组播投递单实现 —— 推迟
        {"3", ContractRule::VcReservation, false, true},  // 死锁通道隔离(仅声明层)
        {"4", ContractRule::CanonicalFlows, false, true}, // canonical 10 流零 diff
        {"5", ContractRule::None, false, false},          // barrier 分类规则已在正文 —— 已满足
        {"6", ContractRule::None, true, true},            // partial failure —— 行为面覆盖
        {"7", ContractRule::None, false, false},          // 复合流编排 —— 推迟
    };
    return v;
}

inline ContractVerdict evaluate_catchpoint_coverage(const CatchpointCoverage& cov,
                                                    const ContractReport& self,
                                                    std::string& detail) {
    if (cov.source_error) {
        detail = "抓取点可测性登记解析失败: " + cov.source_error_detail;
        return ContractVerdict::FAIL;
    }
    if (cov.parsed != 7) {
        detail = "抓取点可测性登记解析出 " + std::to_string(cov.parsed) + " 条(期望 7)";
        return ContractVerdict::FAIL;
    }
    // 映射表必须**穷举 7 条**(缺一条 ⇒ 映射表本身失守)
    if (catchpoint_bindings().size() != 7) {
        detail = "抓取点映射表条目数 " + std::to_string(catchpoint_bindings().size()) + " ≠ 7";
        return ContractVerdict::FAIL;
    }
    for (const auto& binding : catchpoint_bindings()) {
        const auto vit = cov.verdicts.find(binding.id);
        if (vit == cov.verdicts.end()) {
            detail = std::string("抓取点 ") + binding.id + " 未在 ADR 登记中解析到";
            return ContractVerdict::FAIL;
        }
        const std::string& verdict_text = vit->second;
        // ADR 的可测性裁决 → 分类
        const bool says_measurable =
            verdict_text.find("可机器检查") != std::string::npos ||
            verdict_text.find("仅声明层可测") != std::string::npos;
        const bool says_deferred = verdict_text.find("不可测") != std::string::npos ||
                                   verdict_text.find("推迟") != std::string::npos;
        const bool says_satisfied = verdict_text.find("已满足") != std::string::npos;
        // ⚠️ **无法分类 ⇒ FAIL**(per critic):三类措辞全不命中时**不得**静默通过 ——
        //   否则「ADR 把措辞改成无法识别的说法」即可绕过闸(判据失效却仍绿)。
        if (!says_measurable && !says_deferred && !says_satisfied) {
            detail = std::string("抓取点 ") + binding.id +
                     " 的可测性裁决**无法分类**(三类措辞均不命中): \"" + verdict_text +
                     "\" ⇒ 判红(避免「换个措辞即绕过闸」)";
            return ContractVerdict::FAIL;
        }

        // ⚠️ **交叉核对**:映射表声明的「本 change 承诺覆盖」必须与 ADR 的措辞分类**一致** ——
        //    不一致(ADR 说可测而本 change 没承诺 / 本 change 承诺而 ADR 说不测)⇒ 判红。
        //    该字段原先**只写不读**(与已删除的 `collective_enabled` 死字段同类)——
        //    现在它承担「承诺 vs 声明」的对账,不再是死字段。
        if (says_measurable != binding.declared_measurable) {
            detail = std::string("抓取点 ") + binding.id + " 的覆盖声明与 ADR 措辞不一致:ADR " +
                     (says_measurable ? "声称可机器检查" : "标为推迟/已满足") + ",但本 change 的映射表 " +
                     (binding.declared_measurable ? "承诺覆盖" : "未承诺覆盖") +
                     " ⇒ 判红(避免「改了 ADR 措辞而闸无感」)";
            return ContractVerdict::FAIL;
        }

        if (says_measurable) {
            // ADR 声称可测 ⇒ 映射表必须绑定规则(判据侧或行为面侧),且判据须实跑通过
            if (binding.behavior_side)
                continue;  // 由行为面测试覆盖
            if (binding.rule == ContractRule::None) {
                detail = std::string("抓取点 ") + binding.id +
                         " 在 ADR 声称可机器检查,但映射表未绑定任何判据";
                return ContractVerdict::FAIL;
            }
            const ContractVerdict v = self.verdict_of(binding.rule);
            if (v == ContractVerdict::SKIP) {
                detail = std::string("抓取点 ") + binding.id + " 声称可机器检查,但对应判据 " +
                         contract_rule_id(binding.rule) + " 未出现在判据清单里";
                return ContractVerdict::FAIL;
            }
            if (v != ContractVerdict::PASS) {
                detail = std::string("抓取点 ") + binding.id + " 声称可机器检查,但对应判据 " +
                         contract_rule_id(binding.rule) + " 实跑为 " +
                         contract_verdict_name(v);
                return ContractVerdict::FAIL;
            }
        }
        if (says_deferred || says_satisfied) {
            // ADR 说「推迟 / 已满足」⇒ **不得**有判据绑定(否则是「禁写恒真判据」的破口)
            if (!binding.behavior_side && binding.rule != ContractRule::None) {
                detail = std::string("抓取点 ") + binding.id +
                         " 在 ADR 标为推迟/已满足,却有判据 " +
                         contract_rule_id(binding.rule) + " 绑定 ⇒ 禁写恒真判据";
                return ContractVerdict::FAIL;
            }
        }
    }
    detail = "7 条抓取点登记解析成功;声称可测的条目均有对应判据且实跑通过,推迟/已满足项无判据绑定";
    return ContractVerdict::PASS;
}

// ─────────────────────────────────────────────────────────────────────
// 判据编排
// ─────────────────────────────────────────────────────────────────────

/// 契约判据的输入路径集合(相对仓库根;与 CLI 共用同一常量组)
inline constexpr const char* kCollectiveHeaderPath = "include/tlm_legacy/cep/collective_plane.hh";
inline constexpr const char* kCollectiveContractHeaderPath =
    "include/tlm_legacy/cep/collective_plane_contract.hh";
inline constexpr const char* kCanonicalFlowsAdrPath =
    "docs/adr/ADR-CEP-02-coherence-barrier-semantics-clarification.md";
inline constexpr const char* kCatchpointAdrPath = "docs/adr/ADR-CEP-01-fabric-collective-plane.md";
inline constexpr const char* kCoherenceSidePath = "include/tlm_legacy/cep/ordering_point_checker.hh";
inline constexpr const char* kProtocolInstancesPath = "include/tlm_legacy/cep/protocol_instances.json";
inline constexpr const char* kFabricPath = "include/tlm_legacy/cep/fabric.json";

struct ContractPaths {
    std::string root = ".";
    std::string collective_header = kCollectiveHeaderPath;
    std::string collective_contract_header = kCollectiveContractHeaderPath;
    std::string canonical_flows_adr = kCanonicalFlowsAdrPath;
    std::string catchpoint_adr = kCatchpointAdrPath;
    std::string coherence_side = kCoherenceSidePath;
    /// CP-05 的**扩展扫描面**(队列 #13 实现层新增):**真正的 coherence / 源端侧**文件
    /// ⇒ ⛔ **不得**放 collective 侧的 adapter 头(那只会「证明没扫错文件」= 恒真)
    std::vector<std::string> coherence_side_extra;
    std::string protocol_instances = kProtocolInstancesPath;
    std::string fabric = kFabricPath;
    std::string declaration = kDefaultCollectiveDeclarationPath;
};

/// ⚠️ **入参注入点**(per critic 审计 2026-11-04 的 SHOULD_FIX ③):`UntestedRegistry` 由调用方
///   注入 ⇒ 本仓当前**唯一** M-2 使用方(队列 #14)默认取 `default_untested_registry()`
///   (规约载体 `ualink_inc_state_spec.hh`)⇒ 将来出现第二个 M-2 使用方时**不必**改契约头。
inline ContractReport run_collective_plane_contract(
    const ContractPaths& paths,
    const UntestedRegistry& untested = default_untested_registry()) {
    ContractReport r;
    const std::string root = paths.root.empty() ? std::string(".") : paths.root;
    const auto at = [&](const std::string& rel) {
        // 绝对路径直接用(否则 `root + "/" + "/tmp/x"` 指向不存在的路径 ⇒ 报「不可读」而非真因)
        if (!rel.empty() && rel.front() == '/')
            return rel;
        return root + "/" + rel;
    };

    // 声明源:缺失 / 畸形 ⇒ **FAIL**(配置错误),不是 SKIP
    const CollectivePlaneDeclaration decl = load_collective_plane_declaration(at(paths.declaration));
    if (decl.source_error) {
        r.verdict = ContractVerdict::FAIL;
        r.errors.push_back(decl.source_error_detail);
        r.log = "[FAIL] cep collective plane contract: 声明源配置错误 —— " +
                decl.source_error_detail + '\n';
        return r;
    }

    const auto add = [&](ContractRule rule, ContractVerdict v, std::string detail) {
        ContractVerdictLine line;
        line.rule = rule;
        line.verdict = v;
        line.detail = std::move(detail);
        r.lines.push_back(line);
    };

    // ⚠️ 每条判据都拆成「先算 verdict,再 move detail」两步 ——
    //    `add(rule, evaluate(d), std::move(d))` 的**函数实参求值顺序未指定**,
    //    std::move(d) 可能先于 evaluate 执行 ⇒ detail 被移空(实测 CP-02/CP-06 detail 为空)。

    // CP-01 零调用边 —— 扫**两个** collective 侧头文件(行为面 + 判据面);
    //   只扫一个 ⇒ 判据面自己 include 禁用侧的头不会被抓到(per critic)
    {
        std::string d;
        const ContractVerdict v = evaluate_zero_call_edge(
            {at(paths.collective_header), at(paths.collective_contract_header)}, d);
        add(ContractRule::ZeroCallEdge, v, std::move(d));
    }
    // CP-02 canonical 10 流零 diff
    {
        std::string d;
        const ContractVerdict v =
            evaluate_canonical_flows(at(paths.canonical_flows_adr), at(paths.collective_header), d);
        add(ContractRule::CanonicalFlows, v, std::move(d));
    }
    // CP-03 collective VC 预留
    {
        std::string d;
        const VcBindingSnapshot snap =
            load_vc_binding_snapshot(at(paths.protocol_instances), at(paths.fabric));
        if (snap.source_error) {
            add(ContractRule::VcReservation, ContractVerdict::FAIL, snap.source_error_detail);
        } else {
            ContractVerdict v = evaluate_vc_reservation(decl, snap, d);
            // ⚠️ **V6-c 折进 CP-03 行**(⛔ 不新增第 7 条规则;`kContractRuleCount == 6` 是硬断言)
            //    ⇒ 子判据的 detail 以 `[CP-03-VC-PRECONDITION]` 开头 ⇒ fixture 按**精确相等**归因
            std::string pre;
            const ContractVerdict pv = evaluate_vc_precondition(decl, pre);
            if (pv == ContractVerdict::FAIL) {
                v = ContractVerdict::FAIL;
                d += " | " + pre;
            } else if (pv == ContractVerdict::SKIP && v == ContractVerdict::PASS) {
                d += " | " + pre;
            }
            // ⚠️ **V6-d 共享模式证书**折进 **CP-03** 行(⛔ 不新增第 7 条规则)
            //   ⇒ 子判据的 detail 以**精确前缀**表达 ⇒ fixture 按**精确相等**归因
            std::string cert;
            const ContractVerdict cv = evaluate_shared_mode_certificate(decl, snap, untested, cert);
            if (cv == ContractVerdict::FAIL) {
                v = ContractVerdict::FAIL;
                d += " | " + cert;
            } else if (cv != ContractVerdict::SKIP) {
                d += " | " + cert;
            }
            add(ContractRule::VcReservation, v, std::move(d));
        }
    }
    // CP-04 区域互斥(与行为面同源)
    {
        std::string d;
        const ContractVerdict v = evaluate_region_exclusion(decl, d);
        add(ContractRule::RegionExclusion, v, std::move(d));
    }
    // CP-05 完成域判别
    {
        std::string d;
        std::vector<std::string> cp05_paths{at(paths.coherence_side)};
        for (const auto& extra : paths.coherence_side_extra)
            cp05_paths.push_back(at(extra));
        const ContractVerdict v = evaluate_completion_domain(cp05_paths, d);
        add(ContractRule::CompletionDomain, v, std::move(d));
    }
    // CP-06 抓取点可测性登记(须在其它判据跑完后核对 ⇒ 放最后)
    {
        std::ifstream in(at(paths.catchpoint_adr));
        if (!in) {
            std::string d = "抓取点登记权威源不可读: " + paths.catchpoint_adr;
            add(ContractRule::CatchpointCoverage, ContractVerdict::FAIL, std::move(d));
        } else {
            std::ostringstream ss;
            ss << in.rdbuf();
            const CatchpointCoverage cov = parse_catchpoint_coverage(ss.str());
            std::string d;
            const ContractVerdict v = evaluate_catchpoint_coverage(cov, r, d);
            add(ContractRule::CatchpointCoverage, v, std::move(d));
        }
    }

    std::size_t n_fail = 0;
    for (const auto& l : r.lines)
        if (l.verdict == ContractVerdict::FAIL)
            ++n_fail;
    r.verdict = (n_fail == 0) ? ContractVerdict::PASS : ContractVerdict::FAIL;

    std::ostringstream os;
    os << '[' << contract_verdict_name(r.verdict) << "] cep collective plane contract: "
       << r.lines.size() << " rule(s), " << n_fail << " failed\n";
    for (const auto& l : r.lines) {
        os << "[verdict] rule=" << contract_rule_id(l.rule) << ' '
           << contract_verdict_name(l.verdict) << " (" << l.detail << ")\n";
    }
    for (const auto& e : r.errors)
        os << "[error] " << e << '\n';
    r.log = os.str();
    return r;
}

}  // namespace tlm::cep

#endif  // INCLUDE_TLM_CEP_COLLECTIVE_PLANE_CONTRACT_HH_
