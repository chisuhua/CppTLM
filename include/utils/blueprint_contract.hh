// include/utils/blueprint_contract.hh
// 可复用子拓扑蓝图的统一契约校验（doc16 §3.3 / V16-4）
//
// 契约：蓝图 JSON SHALL 含非空数组 `modules`，且 SHALL NOT 含顶层 `outputs` / `inputs`
//       （端口暴露归宿主，避免端口两个真源）。违例抛出 std::runtime_error，消息含蓝图路径。
//
// 作者: CppTLM Team / 日期: 2026-12-16
#ifndef CPPTLM_UTILS_BLUEPRINT_CONTRACT_HH
#define CPPTLM_UTILS_BLUEPRINT_CONTRACT_HH

#include "utils/json_includer.hh"

#include <nlohmann/json.hpp>

#include <optional>
#include <stdexcept>
#include <string>
#include <utility>

namespace cpptlm::blueprint {

    // §1 蓝图契约校验 / §2 路径解析

    /// 校验蓝图契约；`path` 为蓝图路径，必须原样出现在错误消息中。
    inline void validate_blueprint(const nlohmann::json& bp, const std::string& path) {
        if (!bp.is_object() || !bp.contains("modules") || !bp["modules"].is_array()) {
            throw std::runtime_error("blueprint contract violation: missing 'modules' array: " +
                                     path);
        }
        if (bp["modules"].empty()) {
            throw std::runtime_error("blueprint contract violation: empty 'modules' array: " +
                                     path);
        }
        if (bp.contains("outputs")) {
            throw std::runtime_error(
                "blueprint contract violation: 'outputs' not allowed in blueprint: " + path);
        }
        if (bp.contains("inputs")) {
            throw std::runtime_error(
                "blueprint contract violation: 'inputs' not allowed in blueprint: " + path);
        }
    }

    /// 统一蓝图加载入口：`JsonIncluder::loadAndInclude`（含 `include` 展开）+ 契约校验。
    inline nlohmann::json load_blueprint(const std::string& path) {
        nlohmann::json bp = JsonIncluder::loadAndInclude(path);
        validate_blueprint(bp, path);
        return bp;
    }

    // §2 路径解析：解析优先级为 显式非空 > registered_default；显式空抑制默认。
    inline std::optional<std::string> resolve_blueprint_path(
        bool explicit_present, const std::string& explicit_value,
        const std::optional<std::string>& registered_default) {
        if (explicit_present) {
            if (explicit_value.empty()) {
                return std::nullopt; // 显式空串：抑制默认
            }
            return explicit_value;
        }
        if (registered_default.has_value() && !registered_default->empty()) {
            return registered_default;
        }
        return std::nullopt;
    }

    /// 把蓝图 `modules` 复制为 `count` 份容器实例条目（名称 `<prefix><i>`；每份 `connections` 为空数组）。
    /// 仅负责复制/命名；`count` 钳位与 `entry_params` 语义由调用方负责。
    inline nlohmann::json copy_blueprint_instances(const nlohmann::json& bp,
                                                   const std::string& prefix,
                                                   int count,
                                                   const std::string& entry_type,
                                                   const nlohmann::json& entry_params) {
        if (!bp.is_object() || !bp.contains("modules") || !bp["modules"].is_array() ||
            bp["modules"].empty()) {
            throw std::runtime_error("blueprint contract violation: missing/empty 'modules' array");
        }
        nlohmann::json out = nlohmann::json::array();
        for (int i = 0; i < count; ++i) {
            nlohmann::json entry;
            entry["name"] = prefix + std::to_string(i);
            entry["type"] = entry_type;
            entry["params"] = entry_params;
            entry["modules"] = bp.at("modules");
            entry["connections"] = nlohmann::json::array();
            out.push_back(std::move(entry));
        }
        return out;
    }

} // namespace cpptlm::blueprint

#endif // CPPTLM_UTILS_BLUEPRINT_CONTRACT_HH
