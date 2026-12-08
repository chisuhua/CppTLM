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
//   - ⚠️ 本注册表是**进程级单例**且**无运行期 reset**；边界校验只在运行期**读**它。
//     「未携带事务身份」由 `TxnBlock{}` 全 0（`handle == 0`）表达，`type_id` 无独立哨兵。
//
// 注册纪律（ADR-X.20 D4 + TlmUnit 边界契约）:
//   - payload 类型 SHALL 在**进程内首次跨边界发送之前**注册一次；注册由**生产者**负责
//     （接收方只读本表、不感知对端类型 ⇒「各模块注册自己会收到的类型」不成立）
//   - ⚠️ **跨 DSO 不支持**：静态库被多个 DSO 各链一份 ⇒ 每 DSO 一份实例 ⇒ 两端 id 不一致
//     ⇒ 成员判定会误拒（ADR-X.20 D4 已记录该限制）
//
// 作者: CppTLM Team
// 日期: 2026-12-02
#ifndef CORE_PAYLOAD_TYPE_REGISTRY_HH
#define CORE_PAYLOAD_TYPE_REGISTRY_HH

#include <array>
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

    /// 判定 id 是否**已被 `register_type` 分配**（membership）
    ///
    /// ⚠️ id 空间容量是 0..255（`kCapacity` 个），但「是合法 id」≠「已注册」
    /// —— 未注册的 id 一律 false（⛔ 无哨兵、⛔ 无「0 特判」）
    bool contains_id(uint8_t id) const {
        return static_cast<std::size_t>(id) < static_cast<std::size_t>(kCapacity) &&
               registered_[id];
    }

    /// 已注册条目数
    std::size_t size() const { return ids_.size(); }

    /// 合法 type_id 容量（0..255 共 256 个）
    static constexpr std::uint16_t kCapacity = 256;
    static constexpr std::uint8_t kMaxTypeId = 255;

private:
    payload_type_registry() = default;

    std::unordered_map<std::string, std::uint8_t> ids_;
    std::array<bool, kCapacity> registered_{};   ///< id → 已注册（membership；⛔ 不维护 id → name）
    std::uint16_t next_id_ = 0;  ///< uint16_t ⇒ 不会在 255→0 处回绕
};

#endif  // CORE_PAYLOAD_TYPE_REGISTRY_HH
