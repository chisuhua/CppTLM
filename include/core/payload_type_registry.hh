// include/core/payload_type_registry.hh
// payload_type_registry —— 载荷类型的显式注册表（ADR-X.20 D4）
//
// 设计意图:
//   - **显式注册**而非 typeid ⇒ typeid 跨 .so 不可靠
//   - 定义**不在 header** ⇒ 同一链接单元内唯一（cpptlm_core 是 STATIC 库）
//   - Meyers singleton（函数内 static）⇒ 静态初始化顺序安全（A-8）
//   - 命名避开 ModuleFactory 的**模块类型**注册表（`--list-types` 是后者，B-16）
//
// 容量语义（ADR D4 / V-13 / A-7）:
//   - 合法 type_id 区间 = [0, 255] 共 **256** 个
//   - 第 **257** 个注册 ⇒ 抛（fail-loud，不得静默回绕）
//   - **不设「未注册哨兵值」**（合法区间已含全部 0..255 ⇒ 哨兵会与之冲突）
//
// 作者: CppTLM Team
// 日期: 2026-12-02
#ifndef CORE_PAYLOAD_TYPE_REGISTRY_HH
#define CORE_PAYLOAD_TYPE_REGISTRY_HH

#include <cstdint>
#include <optional>
#include <string>
#include <unordered_map>

/// 载荷类型注册表 —— 单一定义单元（实现见 src/core/payload_type_registry.cc）
class payload_type_registry {
public:
    /// 单例（Meyers singleton ⇒ 静态初始化顺序安全）
    static payload_type_registry& instance();

    /// 注册一个类型名 ⇒ 返回稳定 id（同名 ⇒ 同 id，幂等）
    /// @throws std::runtime_error 容量耗尽（第 257 个注册）
    uint8_t register_type(const std::string& name);

    /// 查 id（未注册 ⇒ `std::nullopt`；不引入哨兵值）
    std::optional<uint8_t> lookup(const std::string& name) const;

    /// 已注册条目数
    std::size_t size() const { return ids_.size(); }

    /// 合法 type_id 容量（0..255 共 256 个）
    static constexpr std::uint16_t kCapacity = 256;
    static constexpr std::uint8_t kMaxTypeId = 255;

private:
    payload_type_registry() = default;

    std::unordered_map<std::string, std::uint8_t> ids_;
    std::uint16_t next_id_ = 0;  ///< uint16_t ⇒ 不会在 255→0 处回绕
};

#endif  // CORE_PAYLOAD_TYPE_REGISTRY_HH
