// include/experiment/experiment_sink.hh
// **实验产物 sink 的通用面** —— 让仿真器（`src/main.cpp`）能产实验两件，
// 而**不必**知道任何领域类型（CEP / PCIe / GPU）。
//
// 存在理由（change `cep-ssp-e2e-demo` · design §D-2）:
//   `main.cpp` 是**协议无关**的通用入口（今天只依赖 `metrics/streaming_reporter.hh`）。
//   若为某一个 demo 把 `tlm_legacy/cep**` 拉进来，后续每个实验都要改通用入口 ⇒ 域知识焊进入口。
//   ⇒ 入口只认 `ExperimentSink`；域侧在自己的注册点（如 `chstream_register.hh` 的 include 链）
//     自注册一个 sink ⇒ 入口零领域耦合。
//
// 契约:
//   · `register_experiment_sink(name, fn)` 幂等（同名覆盖）；
//   · `run_all_sinks(ctx, metrics, sim_config)` 按注册顺序调用；
//   · `write_experiment_dir(dir, metrics, sim_config)` 原子写两件 + **确定性序列化**
//     （无时间戳 / 无绝对路径 ⇒ 同输入字节相同，`--reproduce` 才有判别力）。
//
// 作者: CppTLM Team / 日期: 2026-11-29
#ifndef CPPT_LM_EXPERIMENT_EXPERIMENT_SINK_HH
#define CPPT_LM_EXPERIMENT_EXPERIMENT_SINK_HH

#include <cstdint>
#include <filesystem>
#include <system_error>
#include <fstream>
#include <memory>
#include <string>
#include <string_view>
#include <unordered_map>
#include <utility>
#include <vector>

#include <nlohmann/json.hpp>

#include "core/sim_object.hh"

/// 一次仿真结束后交给各 sink 的上下文（只读）。
struct ExperimentContext {
    std::uint64_t total_cycles = 0;  ///< **实际推进**的周期数（⛔ 不是 `--cycles` 入参的复制）
    std::string config_path;         ///< 本次运行用的拓扑配置路径（相对化后）
    /// 本次 run 的仿真模式（从 config 的 `simulation_mode` 派生；缺省 `functional`）
    /// ⚠️ 由 sink **原样引用**：⛔ sink 不得硬编码自己「认为」的模式（那会对别的 run 说谎）
    std::string simulation_mode = "functional";
    const std::unordered_map<std::string, std::unique_ptr<SimObject>>* instances = nullptr;
    /// 本次 run 的**拓扑配置 JSON**（入口原样传；sink 用它判「本装置是否适用」）
    /// ⚠️ 入口 ⛔ 不得替 sink 解释其领域字段 —— 只传指针。
    const nlohmann::json* config = nullptr;
};

using ExperimentSinkFn = void (*)(const ExperimentContext&, nlohmann::json&, nlohmann::json&);

inline std::vector<std::pair<std::string, ExperimentSinkFn>>& experiment_sink_registry() {
    static std::vector<std::pair<std::string, ExperimentSinkFn>> reg;
    return reg;
}

/// 注册一个 sink（幂等：同名覆盖）。
inline void register_experiment_sink(std::string_view name, ExperimentSinkFn fn) {
    auto& reg = experiment_sink_registry();
    for (auto& [n, f] : reg) {
        if (n == name) {
            f = fn;
            return;
        }
    }
    reg.emplace_back(std::string(name), fn);
}

inline void run_all_sinks(const ExperimentContext& ctx, nlohmann::json& metrics,
                          nlohmann::json& sim_config) {
    for (auto& [name, fn] : experiment_sink_registry()) {
        (void)name;
        fn(ctx, metrics, sim_config);
    }
}

/// 原子写 `metrics.json` + `simulation_config.json`（确定性序列化 ⇒ 字节稳定）。
/// @return 成功 `true`；任一步失败 ⇒ `false` 且 `err_out` 给出**可读原因**。
/// ⚠️ ⛔ 不得让失败抛到 `main()` 之外（只读目录下会以 `std::terminate` 收场）。
inline bool write_experiment_dir(const std::string& dir, const nlohmann::json& metrics,
                                 const nlohmann::json& sim_config, std::string* err_out = nullptr) {
    std::error_code ec;
    std::filesystem::create_directories(dir, ec);
    if (ec) {
        if (err_out != nullptr) *err_out = "无法创建目录 " + dir + ": " + ec.message();
        return false;
    }
    const std::pair<std::string, const nlohmann::json*> files[] = {
        {"metrics.json", &metrics}, {"simulation_config.json", &sim_config}};
    for (const auto& [name, doc] : files) {
        const auto target = std::filesystem::path(dir) / name;
        const auto tmp_path = target.string() + ".tmp";
        {
            std::ofstream os(tmp_path);
            if (!os) {
                if (err_out != nullptr) *err_out = "无法写入 " + tmp_path;
                return false;
            }
            os << doc->dump(2) << "\n";
            if (!os) {
                if (err_out != nullptr) *err_out = "写入失败 " + tmp_path;
                return false;
            }
        }
        std::filesystem::rename(tmp_path, target, ec);  // 原子替换（⛔ 不留半套）
        if (ec) {
            if (err_out != nullptr) *err_out = "无法替换 " + target.string() + ": " + ec.message();
            std::filesystem::remove(tmp_path);
            return false;
        }
    }
    return true;
}

#endif  // CPPT_LM_EXPERIMENT_EXPERIMENT_SINK_HH
