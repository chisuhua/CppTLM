// include/utils/blueprint_contract.hh
// 可复用子拓扑蓝图的统一契约校验（doc16 §3.3 / V16-4）
//
// 契约：蓝图 JSON SHALL 含非空数组 `modules`，且 SHALL NOT 含顶层 `outputs` / `inputs`
//       （端口暴露归宿主，避免端口两个真源）。违例抛出 std::runtime_error，消息含蓝图路径。
//
// 作者: CppTLM Team / 日期: 2026-12-16
#ifndef CPPTLM_UTILS_BLUEPRINT_CONTRACT_HH
#define CPPTLM_UTILS_BLUEPRINT_CONTRACT_HH

#include <nlohmann/json.hpp>

#include <stdexcept>
#include <string>

namespace cpptlm::blueprint {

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

} // namespace cpptlm::blueprint

#endif // CPPTLM_UTILS_BLUEPRINT_CONTRACT_HH
