// include/tlm/cep/e2e_metrics.hh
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
// ⚠️ 运行期 **无 SSP 消费者**：SSP 只在生成期起作用 ⇒ `verification_scope` 必须写明。
//
// 作者: CppTLM Team / 日期: 2026-11-29
#ifndef CPPT_LM_CEP_E2E_METRICS_HH
#define CPPT_LM_CEP_E2E_METRICS_HH

#include <cstdint>
#include <string>

#include <nlohmann/json.hpp>

#include "experiment/experiment_sink.hh"
#include "tlm/cep/cohif_responder.hh"
#include "tlm/cep/stub_cache_endpoint.hh"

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

/// 档 0 的 scope 文本（⛔ 必须逐字携带限定语）
inline std::string e2e_verification_scope(std::uint64_t ticks) {
    return "SSP 驱动的生成 + 拓扑级 E2E（档 0）· " + std::to_string(ticks) +
           " ticks（tick 数，⛔ 非模型测得延迟）· 零时序 · "
           "SSP 仅生成期生效（**运行期无 SSP 消费**）· "
           "⛔ 不承诺语义（活性 / 无死锁 / 一致性 / 兼容性）";
}

/// CEP sink：按**类型**聚合协议路径消息计数（⛔ 不按模块名猜）。
inline void contribute_e2e_metrics(const ExperimentContext& ctx, nlohmann::json& metrics,
                                   nlohmann::json& sim_config) {
    std::uint64_t requests_consumed = 0;
    std::uint64_t completions_in = 0;
    if (ctx.instances != nullptr) {
        for (const auto& entry : *ctx.instances) {
            SimObject* obj = entry.second.get();
            if (obj == nullptr) continue;
            if (auto* resp = dynamic_cast<::tlm::cep::CohIfResponderTLM*>(obj)) {
                requests_consumed += resp->counters().requests_consumed;
            }
            if (auto* stub = dynamic_cast<::tlm::cep::StubCacheEndpointTLM*>(obj)) {
                completions_in += stub->counters().net_completions_in;
            }
        }
    }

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
    metrics["verification_scope"] = e2e_verification_scope(ctx.total_cycles);

    sim_config["simulation_mode"] = "functional";  // ⛔ 不是 timing（零时序）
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
