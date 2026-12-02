// include/core/tlm_unit_error.hh
// TlmUnit 边界契约违例的专用异常（ADR-X.20 D2「首个响应 fail-loud」）
//
// 设计意图:
//   - 消息模板固定 "[TlmUnit:<name>] <what>" ⇒ 异常自带单元名 ⇒ 可定位
//   - 独立类型 ⇒ 调用方可按类型捕获（而非 catch std::runtime_error）
//
// 作者: CppTLM Team
// 日期: 2026-12-02
#ifndef TLM_UNIT_ERROR_HH
#define TLM_UNIT_ERROR_HH

#include <stdexcept>
#include <string>

/// TlmUnit 边界契约违例（缺事务身份 / 非法 completion / 容量越界 …）
class TlmUnitBoundaryError : public std::runtime_error {
public:
    /// @param unit_name 违例单元名（装配路径）
    /// @param what      违例描述
    explicit TlmUnitBoundaryError(const std::string& unit_name, const std::string& what)
        : std::runtime_error("[TlmUnit:" + unit_name + "] " + what),
          unit_name_(unit_name) {}

    const std::string& unitName() const { return unit_name_; }

private:
    std::string unit_name_;
};

#endif
