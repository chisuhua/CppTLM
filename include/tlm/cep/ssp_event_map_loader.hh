// include/tlm/cep/ssp_event_map_loader.hh
// 「回调 → SSP 事件」**声明式映射**的校验器（change `cep-topology-synthesis` · SYN-T2b）
//
// 为什么需要它：引擎基类的 10 条纯虚回调**不带事件名**（只带 perm / snoop_type / dirty /
//   line_state），而 SSP 转移表以**事件名**为键；`AnchorInfo` 只有 {anchor, name, flow, remote}
//   ⇒ **无判别列** ⇒ `anchor → 回调` **不可推导**（判别空间 Perm(4)×SnoopType(3) 装不下 14 锚 + 私有事件）。
//   ⇒ 映射必须**显式声明**，本头是它的**唯一校验实现**（fail-closed）。
//
// ⛔ **不是 DSL**（per `ADR-CEP-24` 决策 1.3）：键集 = 该 flow 的**载荷域全组合**
//   ⇒ ⛔ 无通配符 / ⛔ 无优先级 / ⛔ 无默认分支 ⇒ 退化为**全函数查表**（纯数据）。
//
// 红因签名（固定）：
//   [SSPENG-01] 形态非法：schema 字面量错 / flow 非法 / 键集 ≠ 载荷域 / 某 flow 全空
//   [SSPENG-02] SSP 中的**私有事件**（anchor 为空）未被显式映射
//   [SSPENG-03] 映射引用了 SSP 中**不存在**的事件名
//   [SSPENG-04] `maps` 出现**未登记**的 `ssp_id`
//   [SSPENG-05] 事件自带 `flow` 与 `event_map` 所在 flow **不符**
//
// 载荷域（唯一口径 · 与 `CohIfBundle` / `ProtocolEngineBase` 的实参逐字段对齐）：
//   request      : perm         ∈ {none, read, unique, writeback}               → 4 键
//   completion   : perm         同上                                            → 4 键
//   snoop        : snoop_type   ∈ {invalidate, clean, forward}                  → 3 键
//   snoop_resp   : hit(2) × dirty(2) × line_state(5)                            → 20 键
//                  键形 = "hit<h>|dirty<d>|<LINE_STATE>"，如 "hit1|dirty0|S"
//                  LINE_STATE ∈ {NONE, I, S, E, M}（`stub_cache_core.hh` 的 `LineState` 5 值）
//   writeback    : dirty        ∈ {0, 1}                                        → 2 键，键形 "dirty0"/"dirty1"
//   ⚠️ 其余 5 条流（forward_data / back_invalidate / address_resolve / barrier /
//      snoop_completion_ack）**不经 Stub↔PE 边界** ⇒ 本校验器**不收**它们（出现 ⇒ [SSPENG-01]）。
//
// 值形态（三态）：
//   ① 事件名字符串            ② 事件名数组（**序列** · 对应 MESIF `E-4`）            ③ 空数组（**不产生事件** · 对应 `E-3`）
//
// 作者：CppTLM Team / 日期：2026-11-27
#ifndef CPPTLM_TLM_CEP_SSP_EVENT_MAP_LOADER_HH
#define CPPTLM_TLM_CEP_SSP_EVENT_MAP_LOADER_HH

#include <algorithm>
#include <array>
#include <cstddef>
#include <map>
#include <set>
#include <string>
#include <vector>

#include <nlohmann/json.hpp>

namespace tlm::cep::ssp {

    inline constexpr const char* kSspEventMapSchemaLiteral = "cep-ssp-event-maps/v1";

    /// 单条校验结果（`ok == false` ⇒ `code` 非空，**红因签名**）
    struct SspEventMapCheck {
        bool        ok;
        std::string code;   ///< 红因码（SSPENG-01..05）
        std::string detail; ///< 人读细节（含 ssp id / flow / 键）
    };

    namespace detail {

        inline SspEventMapCheck emap_fail(const char* code, std::string d) {
            return {false, code, std::move(d)};
        }

        /// 5 条跨 Stub↔PE 边界的流（`kCohIfFlowCount = 5`）
        inline constexpr const char* kEventMapFlows[5] = {
            "request", "completion", "snoop", "snoop_resp", "writeback"};

        inline bool is_event_map_flow(const std::string& f) {
            for (const char* x : kEventMapFlows)
                if (f == x) return true;
            return false;
        }

        /// 该 flow 的**载荷域全组合**键集（唯一口径 · 见文件头）
        inline std::set<std::string> payload_keys(const std::string& flow) {
            std::set<std::string> k;
            if (flow == "request" || flow == "completion") {
                k = {"none", "read", "unique", "writeback"};
            } else if (flow == "snoop") {
                k = {"invalidate", "clean", "forward"};
            } else if (flow == "writeback") {
                k = {"dirty0", "dirty1"};
            } else if (flow == "snoop_resp") {
                static const char* kLs[5] = {"NONE", "I", "S", "E", "M"};
                for (const char* h : {"0", "1"})
                    for (const char* d : {"0", "1"})
                        for (const char* ls : kLs)
                            k.insert(std::string("hit") + h + "|dirty" + d + "|" + ls);
            }
            return k;
        }

        /// SSP doc 里某 ssp 的：已登记事件名集合 + 事件自带 flow（若有）+ anchor 是否为空
        struct SspEventFacts {
            std::set<std::string> names;
            std::set<std::string> private_events;      ///< anchor 为空的事件（须显式映射）
            std::set<std::string> anchored_events;
            std::vector<std::pair<std::string, std::string>> flow_of;  ///< name → 自带 flow（可为空串）
        };

        inline bool event_map_facts(const nlohmann::json& ssp, SspEventFacts& out) {
            if (!ssp.is_object() || !ssp.contains("events") || !ssp["events"].is_array())
                return false;
            for (const auto& e : ssp["events"]) {
                if (!e.is_object()) return false;
                const std::string n = e.value("name", std::string{});
                if (n.empty()) return false;
                out.names.insert(n);
                const std::string anchor = e.value("anchor", std::string{});
                if (anchor.empty()) out.private_events.insert(n);
                else out.anchored_events.insert(n);
                out.flow_of.emplace_back(n, e.value("flow", std::string{}));
            }
            return true;
        }

        /// 值的合法形态：字符串 / 字符串数组（含空数组）
        inline bool value_ok(const nlohmann::json& v, std::vector<std::string>& names) {
            names.clear();
            if (v.is_string()) {
                if (v.get<std::string>().empty()) return false;
                names.push_back(v.get<std::string>());
                return true;
            }
            if (v.is_array()) {
                for (const auto& x : v) {
                    if (!x.is_string() || x.get<std::string>().empty()) return false;
                    names.push_back(x.get<std::string>());
                }
                return true;   // 空数组合法（= 不产生事件）
            }
            return false;
        }

    }  // namespace detail

    /// 校验整份 `event_map` 文档（fail-closed）。`ssp_doc` = SSP 声明面（`ssps.json` 解析结果）。
    inline SspEventMapCheck check_event_map(const nlohmann::json& ssp_doc,
                                            const nlohmann::json& event_map_doc) {
        // ── [SSPENG-01] 文档形态 ─────────────────────────────────────────
        if (!event_map_doc.is_object() || !event_map_doc.contains("schema") ||
            !event_map_doc["schema"].is_string() ||
            event_map_doc["schema"].get<std::string>() != kSspEventMapSchemaLiteral) {
            return detail::emap_fail("SSPENG-01", "event_map.schema 字面量须为 cep-ssp-event-maps/v1");
        }
        if (!event_map_doc.contains("maps") || !event_map_doc["maps"].is_object()) {
            return detail::emap_fail("SSPENG-01", "event_map.maps 须为对象");
        }
        if (!ssp_doc.is_object() || !ssp_doc.contains("ssps") || !ssp_doc["ssps"].is_array()) {
            return detail::emap_fail("SSPENG-01", "ssp_doc 缺 ssps 数组");
        }

        // ── 建立 ssp_id → 事件事实 ────────────────────────────────────────
        std::map<std::string, detail::SspEventFacts> facts;
        for (const auto& s : ssp_doc["ssps"]) {
            const std::string sid = s.value("id", std::string{});
            if (sid.empty()) continue;
            detail::SspEventFacts f;
            if (!detail::event_map_facts(s, f))
                return detail::emap_fail("SSPENG-01", "ssp '" + sid + "' 的 events 形态非法");
            facts.emplace(sid, std::move(f));
        }

        // ── 逐 ssp 校验 ────────────────────────────────────────────────
        for (auto it = event_map_doc["maps"].begin(); it != event_map_doc["maps"].end(); ++it) {
            const std::string sid = it.key();
            // [SSPENG-04] 未登记的 ssp_id
            auto fit = facts.find(sid);
            if (fit == facts.end())
                return detail::emap_fail("SSPENG-04", "event_map 出现未登记的 ssp_id: " + sid);
            const detail::SspEventFacts& f = fit->second;

            if (!it.value().is_object())
                return detail::emap_fail("SSPENG-01", sid + ": maps 条目须为对象");

            std::set<std::string> mapped;   // 被显式引用的事件名
            for (auto jt = it.value().begin(); jt != it.value().end(); ++jt) {
                const std::string flow = jt.key();
                // [SSPENG-01] flow 非法（只收 5 条跨边界流）
                if (!detail::is_event_map_flow(flow))
                    return detail::emap_fail("SSPENG-01",
                                             sid + ": 非法 flow '" + flow +
                                                 "'（只收 request/completion/snoop/snoop_resp/writeback）");
                if (!jt.value().is_object())
                    return detail::emap_fail("SSPENG-01", sid + "." + flow + " 须为对象");

                // [SSPENG-01] 键集 == 载荷域全组合
                const std::set<std::string> expect = detail::payload_keys(flow);
                std::set<std::string> got;
                for (auto kt = jt.value().begin(); kt != jt.value().end(); ++kt)
                    got.insert(kt.key());
                if (got != expect)
                    return detail::emap_fail("SSPENG-01",
                                             sid + "." + flow + " 键集 ≠ 载荷域（期望 " +
                                                 std::to_string(expect.size()) + " 键，实得 " +
                                                 std::to_string(got.size()) +
                                                 "）⇒ ⛔ 不允许通配符/默认分支");

                // 值形态 + 引用闭环 + flow 一致性 + 「某 flow 全空」判定
                bool flow_has_event = false;
                for (auto kt = jt.value().begin(); kt != jt.value().end(); ++kt) {
                    std::vector<std::string> names;
                    if (!detail::value_ok(kt.value(), names))
                        return detail::emap_fail("SSPENG-01",
                                                 sid + "." + flow + "." + kt.key() +
                                                     " 值须为 事件名 / 事件名数组 / 空数组");
                    for (const auto& n : names) {
                        // [SSPENG-03] 引用不存在的事件
                        if (f.names.count(n) == 0)
                            return detail::emap_fail("SSPENG-03",
                                                     sid + "." + flow + ": 引用了不存在的事件 '" + n + "'");
                        // [SSPENG-05] 事件自带 flow 与所在 flow 不符
                        for (const auto& [en, ef] : f.flow_of) {
                            if (en == n && !ef.empty() && ef != flow)
                                return detail::emap_fail("SSPENG-05",
                                                         sid + "." + flow + ": 事件 '" + n +
                                                             "' 自带 flow=" + ef + " 与所在 flow 不符");
                        }
                        mapped.insert(n);
                        flow_has_event = true;
                    }
                }
                if (!flow_has_event)
                    return detail::emap_fail("SSPENG-01",
                                             sid + "." + flow + " 全为空数组 ⇒ 与「忘配」不可区分");
            }

            // [SSPENG-02] 私有事件必须被显式映射
            for (const auto& p : f.private_events) {
                if (mapped.count(p) == 0)
                    return detail::emap_fail("SSPENG-02",
                                             sid + ": 私有事件（anchor 为空）未映射: '" + p + "'");
            }
        }

        return {true, std::string{}, std::string{}};
    }

}  // namespace tlm::cep::ssp

#endif  // CPPTLM_TLM_CEP_SSP_EVENT_MAP_LOADER_HH
