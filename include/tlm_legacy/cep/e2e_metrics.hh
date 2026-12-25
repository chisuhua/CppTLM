// include/tlm_legacy/cep/e2e_metrics.hh
// **CEP 侧的实验 metric collector** —— 通过通用 `ExperimentSink` 注册到仿真器入口。
//
// 口径（change `cep-ssp-e2e-demo` · design §D-3 · objective `obj-cep-ssp-driven-pipeline` §4.4）:
//   · 档 0：13 必纳 metric **全不采**（`not-collected` + per-metric 原因，⛔ 禁裸 0）；
//   · `_measured` **恰**两项 = `total_cycles`（实际 tick 数）+ `protocol_path_msgs`（消息级）；
//   · `protocol_path_msgs` = Σ**应答侧消费的请求** + Σ**发起侧收到的完成**
//       ⛔ 不用 `CohIfNICTLM::flits_received()`（flit 级）· ⛔ 不与「完成事务总数」互换；
//   · 双向分值落 `observation_keys.protocol_path_msgs_by_direction` ⇒ 可**分别**断言 > 0
//       （防 `emit_completions: false` 时加总仍绿的假绿）；
//   · `hypothesis_id = H9` + `preregistration_deviation`（H9 的 out_of_scope 含 `total_cycles`，
//       本 run 却实测它 ⇒ 显式登记偏离，⛔ 不得据此宣称 H9 的预注册结论）。
//
// ⚠️ 零时序（`simulation_mode: functional`）：⛔ 不承载 hop / 消息级延迟（属 S2 `ADR-CEP-25`）。
// ⚠️ 运行期 SSP 消费 **条件化**：无 participating SSP 引擎 ⇒ `verification_scope` 明示
//    「运行期无 SSP 消费」；有 participating 引擎 ⇒ 明示「SSP 在运行期被消费（档 0）」。
//
// 作者: CppTLM Team / 日期: 2026-11-29
#ifndef CPPT_LM_CEP_E2E_METRICS_HH
#define CPPT_LM_CEP_E2E_METRICS_HH

#include <cstdint>
#include <fstream>
#include <set>
#include <string>
#include <vector>

#include <nlohmann/json.hpp>

#include "experiment/experiment_sink.hh"
#include "tlm_legacy/cep/ssp_driven_protocol_engine.hh"
#include "tlm_legacy/cep/ssp_loader.hh"  // user_protocol_version_target（唯一实现）

// ⚠️ **为什么不 include `instance_assembly_loader.hh`**：它的 `tlm::cep::detail::read_json_file`
//   与 `adapter_contracts_loader.hh` 的同名 helper 在**同一命名空间**里重定义（两者都是
//   header-only）⇒ 任何同时 include 两者的 TU 都编译失败（`test/test_cep_moesi_gpu_engine.cc`
//   即为一例）。本文件只需要「读实例声明源的 3 形态」这一小步，故在下面内联实现，
//   规则与 loader 逐条对齐（字符串路径 / 内联对象 / 内联数组）；⛔ 不复制装配判定。
#include "tlm_legacy/cep/cohif_responder.hh"
#include "tlm_legacy/cep/stub_cache_endpoint.hh"

namespace cpptlm::cep {

/// 13 必纳 metric（`experimental/metrics.schema.json` 的 `required` 集）
inline const char* const* required_metrics_13() {
    static const char* const kKeys[13] = {
        "total_cycles",          "total_transactions",   "transactions_per_cycle",
        "avg_latency_cycles",    "p50_latency_cycles",   "p95_latency_cycles",
        "p99_latency_cycles",    "max_latency_cycles",   "coherence_stalls",
        "collective_stalls",     "directory_misses",     "deadlock_violations",
        "memory_violations",
    };
    return kKeys;
}

/// 档 0 的 scope 文本（⛔ 必须逐字携带限定语；有/无 participating 引擎时条件化）
inline std::string e2e_verification_scope(std::uint64_t ticks, bool has_engine,
                                          bool zero_dispatch = false) {
    const std::string head = "SSP 驱动的生成 + 拓扑级 E2E（档 0）· " + std::to_string(ticks) +
                             " ticks（tick 数，⛔ 非模型测得延迟）· 零时序 · ";
    const std::string tail = "· ⛔ 不承诺语义（活性 / 无死锁 / 一致性 / 兼容性）";
    if (!has_engine) {
        // ⚠️ 无 participating 引擎：逐字保持旧文本（零字节漂移）
        return head + "SSP 仅生成期生效（**运行期无 SSP 消费**）· " +
               "⛔ 不承诺语义（活性 / 无死锁 / 一致性 / 兼容性）";
    }
    std::string s = head + "SSP 在运行期被消费（档 0）";
    if (zero_dispatch) s += " · 样本未触达（participating SSP 引擎零 dispatch）";
    return s + " " + tail;
}

namespace detail {

/// 读 `cep.protocol_instances` 的**三形态**（与 `instance_assembly_loader.hh` 逐条对齐）：
/// 字符串 ⇒ 显式声明源路径；对象/数组 ⇒ 内联；缺失/不可读 ⇒ 空文档（⇒ 谓词不成立）。
inline nlohmann::json read_instances_doc(const nlohmann::json& cep) {
    nlohmann::json out = nlohmann::json::object();
    if (!cep.contains("protocol_instances")) return out;
    const auto& pi = cep.at("protocol_instances");
    if (pi.is_object() || pi.is_array()) return pi;  // 内联
    if (!pi.is_string()) return out;
    std::ifstream in(pi.get<std::string>());
    if (!in) return out;
    try {
        in >> out;
    } catch (const std::exception&) {
        return nlohmann::json::object();
    }
    return out;
}

}  // namespace detail

/// CEP sink：按**类型**聚合协议路径消息计数（⛔ 不按模块名猜）。
///
/// ⚠️ **适用性谓词**（change `cep-ssp-e2e-demo` · critic BLOCKER-1）：
///   本 sink 的档位 / 预登记绑定 / 实测键**只对「本装置」成立**（驱动端 `StubCacheEndpointTLM`
///   + 应答端 `CohIfResponderTLM` 同时在场的拓扑）。若拓扑里没有这对端点（如
///   `configs/cep_chi_rnf_e2e_a.json`），**无条件**写 `hypothesis_id: H9` / 档 0 scope
///   ⇒ 那是对该 run 的**假陈述**，且 `render_report.py` 只查存在性 ⇒ 假陈述一路绿。
///   ⇒ 不满足谓词时**只**写一个 `cep_e2e_device: "absent"` 标记，其余键一概不写。
inline void contribute_e2e_metrics(const ExperimentContext& ctx, nlohmann::json& metrics,
                                   nlohmann::json& sim_config) {
    std::uint64_t requests_consumed = 0;
    std::uint64_t completions_in = 0;
    bool has_driver = false;   ///< StubCacheEndpointTLM（驱动端）
    bool has_responder = false; ///< CohIfResponderTLM（应答端）
    if (ctx.instances != nullptr) {
        for (const auto& entry : *ctx.instances) {
            SimObject* obj = entry.second.get();
            if (obj == nullptr) continue;
            if (auto* resp = dynamic_cast<::tlm::cep::CohIfResponderTLM*>(obj)) {
                has_responder = true;
                requests_consumed += resp->counters().requests_consumed;
            }
            if (auto* stub = dynamic_cast<::tlm::cep::StubCacheEndpointTLM*>(obj)) {
                has_driver = true;
                completions_in += stub->counters().net_completions_in;
            }
        }
    }
    // ③ 本次 run 是否**绑定 user-defined 协议实例**（= 「SSP 驱动的 E2E」的定义）。
    //    ⚠️ 仅「两端在场」不够：仓内 `configs/cep_chi_rnf_e2e_a.json` 也同时含
    //    `StubCacheEndpointTLM` + `CohIfResponderTLM` ⇒ 只判两端会把**普通 E2E run**
    //    也贴上「SSP 档 0」标签（critic BLOCKER-1 的原始场景）。
    bool user_defined_bound = false;
    std::set<std::string> user_ssp_ids;  ///< 桥声明的 user:<id> 集合（participating 判据用）
    if (ctx.config != nullptr && ctx.config->is_object() && ctx.config->contains("cep")) {
        const auto& cep = ctx.config->at("cep");
        if (cep.is_object() && cep.contains("bridges") && cep.at("bridges").is_array()) {
            const nlohmann::json instances_doc = detail::read_instances_doc(cep);
            for (const auto& b : cep.at("bridges")) {
                if (!b.is_object() || !b.contains("protocol_instance")) continue;
                if (!b.at("protocol_instance").is_string()) continue;
                const std::string pid = b.at("protocol_instance").get<std::string>();
                const auto arr = instances_doc.value("instances", nlohmann::json::array());
                for (const auto& decl : arr) {
                    if (!decl.is_object() || decl.value("id", std::string{}) != pid) continue;
                    const std::string fam = decl.value("family", std::string{});
                    const std::string ver = decl.value("protocol_version", std::string{});
                    // ⚠️ 复用**唯一实现**（`ssp_loader.hh::user_protocol_version_target`）：
                    //    ⛔ 不在此复制 `"user:"` 前缀判定（`test_cep_schema.cc` 的
                    //    「生产层至多一处 user: 判定」判据会把它判红 ⇒ 单一真源纪律）。
                    if (fam == "user-defined") {
                        const std::string sid =
                            ::tlm::cep::ssp::user_protocol_version_target(ver);
                        if (!sid.empty()) {
                            user_defined_bound = true;
                            user_ssp_ids.insert(sid);
                        }
                    }
                }
            }
        }
    }

    if (!(has_driver && has_responder && user_defined_bound)) {
        // ⛔ 不写 13 必纳 / `_measured` / 档位 / `hypothesis_id` / 偏离声明
        //    —— 那些都是「本装置（SSP 驱动的 E2E）」的属性，对别的拓扑写它们就是假陈述。
        metrics["cep_e2e_device"] = "absent";
        metrics["_note"] =
            "本次 run 不满足「SSP 驱动的 E2E」谓词（需 StubCacheEndpointTLM + CohIfResponderTLM 在场"
            " 且 `cep.bridges[*].protocol_instance` 指向 user-defined 实例）"
            "⇒ 本 sink 不产任何档位声明 / 预登记绑定 / 实测键";
        sim_config["cep_e2e_device"] = "absent";
        return;
    }

    // ④ participating SSP 引擎（per D-2）：`ready()==true` ∧ `ssp_id ∈ 桥声明的 user:<id>`
    //    ⛔ 不是 sink 谓词；`out_of_scope` / 未注入引擎不进参与集。
    std::vector<const ::tlm::cep::SspDrivenProtocolEngine*> participating;
    std::uint64_t exit_not_injected = 0;
    std::uint64_t exit_flow_undeclared = 0;
    std::uint64_t exit_empty_sequence = 0;
    std::uint64_t exit_out_of_scope = 0;
    if (ctx.instances != nullptr) {
        for (const auto& entry : *ctx.instances) {
            auto* eng =
                dynamic_cast<::tlm::cep::SspDrivenProtocolEngine*>(entry.second.get());
            if (eng == nullptr) continue;
            // 诊断字段覆盖 run 内全部 SSP 引擎（逐类可分）
            exit_not_injected += eng->not_injected();
            exit_flow_undeclared += eng->flow_undeclared();
            exit_empty_sequence += eng->empty_sequence();
            exit_out_of_scope += eng->out_of_scope();
            if (eng->ready() && user_ssp_ids.count(eng->ssp_id()) != 0)
                participating.push_back(eng);
        }
    }
    std::uint64_t ssp_violations = 0;
    std::uint64_t participating_flow_undeclared = 0;
    bool ssp_judgeable = true;
    bool zero_dispatch = true;
    std::set<std::string> participating_ids;
    for (const auto* eng : participating) {
        ssp_violations += eng->violations();
        participating_flow_undeclared += eng->flow_undeclared();
        ssp_judgeable = ssp_judgeable && eng->judgeable();
        participating_ids.insert(eng->ssp_id());
        for (const auto c : eng->active_calls()) {
            if (c > 0) zero_dispatch = false;
        }
    }
    const bool has_participating = !participating.empty();

    // 13 必纳里 **12 项**未采集 + 逐项原因；`total_cycles` 是**实测项**（tick 数）
    // ⇒ ⛔ 不得进 `_not_collected`（三支判据：实测 / 未采集 / 漏声明 —— 一项只能属一支）。
    nlohmann::json reasons = nlohmann::json::object();
    const char* const* keys = required_metrics_13();
    for (int i = 0; i < 13; ++i) {
        if (std::string(keys[i]) == "total_cycles") continue;
        metrics[keys[i]] = "not-collected";
        reasons[keys[i]] =
            "档 0 只覆盖「拓扑级通路活性（tick 数 + 协议路径消息计数）」"
            "⇒ 本装置无该 metric 的采集链路（⛔ 禁写裸 0 冒充实测）";
    }
    metrics["total_cycles"] = ctx.total_cycles;
    metrics["protocol_path_msgs"] = requests_consumed + completions_in;
    metrics["_measured"] = nlohmann::json::array({"total_cycles", "protocol_path_msgs"});
    metrics["_not_collected"] = reasons;
    metrics["observation_keys"]["protocol_path_msgs_by_direction"] = {
        {"requests_consumed", requests_consumed}, {"net_completions_in", completions_in}};
    metrics["verification_mode"] = "sampled";
    metrics["verification_scope"] =
        e2e_verification_scope(ctx.total_cycles, has_participating, zero_dispatch);

    // ⑤ SSP 判定面四键（仅 participating 非空时写；集空 ⇒ 逐字保持不变）
    if (has_participating) {
        metrics["ssp_violations"] = ssp_violations;
        metrics["ssp_judgeable"] = ssp_judgeable;
        const bool undecidable =
            ssp_violations > 0 || participating_flow_undeclared > 0;
        metrics["judgeability"] = undecidable ? "undecidable" : "judged";
        if (participating_ids.size() == 1) metrics["ssp_id"] = *participating_ids.begin();
        metrics["ssp_exit_classes"] = {
            {"not_injected", exit_not_injected},
            {"flow_undeclared", exit_flow_undeclared},
            {"empty_sequence", exit_empty_sequence},
            {"out_of_scope", exit_out_of_scope}};
    }

    metrics["cep_e2e_device"] = "present";
    sim_config["cep_e2e_device"] = "present";
    // ⚠️ 模式**从 run 派生**（`ExperimentContext::simulation_mode`），⛔ 不硬编码
    sim_config["simulation_mode"] = ctx.simulation_mode.empty() ? "functional" : ctx.simulation_mode;
    sim_config["verification_mode"] = "sampled";
    sim_config["verification_scope"] = metrics["verification_scope"];
    sim_config["hypothesis_id"] = "H9";  // SSP 档 0 实验的预登记行（13 项全 out_of_scope）
    sim_config["preregistration_deviation"] = {
        {"key", "total_cycles"},
        {"reason",
         "H9 的 out_of_scope 含该键，而本 run **实测**它 ⇒ ⛔ 不得据此宣称 H9 的预注册结论"}};
    if (!ctx.config_path.empty()) sim_config["topology_config"] = ctx.config_path;
}

namespace detail {
/// 自注册（main.cpp include `chstream_register.hh` ⇒ 同 TU 静态初始化，顺序安全）
inline const bool kCepE2ESinkRegistered =
    (register_experiment_sink("cep_e2e", &contribute_e2e_metrics), true);
}  // namespace detail

}  // namespace cpptlm::cep

#endif  // CPPT_LM_CEP_E2E_METRICS_HH
