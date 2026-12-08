// src/core/payload_type_registry.cc
// payload_type_registry 实现（单一定义单元 ⇒ 同一链接单元内唯一）
//
// 作者: CppTLM Team
// 日期: 2026-12-02
#include "core/payload_type_registry.hh"
#include <stdexcept>

payload_type_registry& payload_type_registry::instance() {
    static payload_type_registry inst; // Meyers singleton ⇒ 初始化顺序安全
    return inst;
}

uint8_t payload_type_registry::register_type(const std::string& name) {
    auto it = ids_.find(name);
    if (it != ids_.end()) {
        return it->second; // 幂等：同名 ⇒ 同 id
    }
    if (next_id_ >= kCapacity) {
        throw std::runtime_error(
            "payload_type_registry: type_id 容量耗尽（合法区间 0..255 共 256 个）: " + name);
    }
    const std::uint8_t id = static_cast<std::uint8_t>(next_id_++);
    ids_.emplace(name, id);
    registered_[id] = true; // membership 与 name→id 同步（⛔ 不可只维护其一）
    return id;
}

std::optional<std::uint8_t> payload_type_registry::lookup(const std::string& name) const {
    auto it = ids_.find(name);
    if (it == ids_.end())
        return std::nullopt;
    return it->second;
}
