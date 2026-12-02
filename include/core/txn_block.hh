// include/core/txn_block.hh
// TxnBlock —— 事务身份的唯一线上投影（ADR-X.20 D2/D4，V-15/V-21）
//
// 设计意图:
//   - **唯一**事务身份载体（POD，trivially copyable）⇒ 三个薄载体共用同一字段集:
//       ① payload extension（外部 TlmUnit↔TlmUnit Packet 跳）
//       ② Bundle 扁平字段（壳内 TlmUnit → ChStream 叶子）
//       ③ 账本条目（TxnRecord::id）
//   - 同字段集 + **唯一转换对** `to_block()` / `from_block()`（模板化 ⇒ 本文件
//     **不依赖** bundles/ 与 tlm/，保持 core/ 层零反向依赖）
//   - **全 0** 即「未携带」哨兵（V-21：`handle == 0` 在边界视同缺失）
//
// 作者: CppTLM Team
// 日期: 2026-12-02
#ifndef CORE_TXN_BLOCK_HH
#define CORE_TXN_BLOCK_HH

#include "core/tlm_unit_error.hh"
#include <cstdint>
#include <stdexcept>
#include <string>
#include <type_traits>

namespace tlm_unit {

/// 父侧动作分类（取代初版 `role` 枚举；D2）
enum class Completion : uint8_t {
    NONE       = 0,  ///< 父只转发，不聚合不重组（根恒为 NONE）
    REASSEMBLE = 1,  ///< 本节点是父事务的一片 ⇒ 父拼字节
    AGGREGATE  = 2,  ///< 本节点是独立子事务 ⇒ 父聚合结果
};

/// 全局句柄不变量（D2/D3）
inline constexpr uint64_t kInvalidHandle = 0;                  ///< 0 = 未设置
inline constexpr uint64_t kMaxHandle     = (1ULL << 62) - 1;   ///< 计数器须 < 2^62（避开 CEP kEvictTxnBase）
/// 载荷元数据容量（D4 / V-13）
inline constexpr uint64_t kMaxTypeId     = 255;
inline constexpr uint64_t kMaxPayloadLen = 65535;
/// `arrived_mask` 定宽 `uint64_t`（D3）
inline constexpr uint8_t  kMaxSiblingTotal = 64;

/**
 * @brief 事务身份唯一投影（POD，**全 0** 即未携带）
 *
 * ⚠️ 字段默认值全 0（`sibling_total` 也是 0 ⇒ `TxnBlock{}` 是**哨兵**而非合法块，
 *    与 ADR V-21「TxnBlock{} 全 0」一致）；真实事务由 ingress/父单元显式置
 *    `sibling_total >= 1`，否则 `validate_block()` fail-loud。
 */
struct TxnBlock {
    uint64_t handle        = 0;  ///< 全局唯一事务句柄（0 = 未设置）
    uint64_t parent        = 0;  ///< 直接父句柄（0 = 根事务）
    uint8_t  sibling_index = 0;  ///< 同父下的序号（0-based）
    uint8_t  sibling_total = 0;  ///< 同父下的总数（0 非法）
    uint8_t  completion    = 0;  ///< Completion 枚举值
    uint8_t  type_id       = 0;  ///< 载荷类型（payload_type_registry 分配）
    uint16_t len           = 0;  ///< payload->data 有效字节数（传输语义）
    uint8_t  flags         = 0;  ///< 预留位（Phase 1 恒 0；非 0 ⇒ fail-loud）
};

static_assert(std::is_trivially_copyable<TxnBlock>::value, "TxnBlock 必须 trivially copyable");
static_assert(std::is_standard_layout<TxnBlock>::value, "TxnBlock 必须 standard layout");

/// 容量边界：type_id > 255 ⇒ fail-loud（D4 / A-21①）
inline void validate_type_id(uint64_t type_id, const std::string& unit_name) {
    if (type_id > kMaxTypeId) {
        throw TlmUnitBoundaryError(unit_name, "type_id > 255（容量越界）");
    }
}

/// 容量边界：len > 65535 ⇒ fail-loud（D4 / A-21②）
inline void validate_payload_len(uint64_t len, const std::string& unit_name) {
    if (len > kMaxPayloadLen) {
        throw TlmUnitBoundaryError(unit_name, "payload_len > 65535（容量越界）");
    }
}

/**
 * @brief 合法性校验（A-21 九条非法值；`handle == 0` 由调用方按「缺失」处理）
 *
 * ⚠️ 不含 `type_id` / `len` 的容量越界 —— 二者在本 POD 中是 `uint8_t` / `uint16_t`，
 *    物理上装不下越界值；越界检查发生在**入口转换**（`validate_type_id` /
 *    `validate_payload_len`，见 codec）。
 */
inline void validate_block(const TxnBlock& b, const std::string& unit_name) {
    // 容量边界（D4）：字段本身是窄类型，但入口转换/注册表可能给宽值 ⇒ 统一在此拒绝
    validate_type_id(b.type_id, unit_name);
    validate_payload_len(b.len, unit_name);

    const uint8_t none       = static_cast<uint8_t>(Completion::NONE);
    const uint8_t reassemble = static_cast<uint8_t>(Completion::REASSEMBLE);
    const uint8_t aggregate  = static_cast<uint8_t>(Completion::AGGREGATE);

    if (b.completion != none && b.completion != reassemble && b.completion != aggregate) {
        throw TlmUnitBoundaryError(unit_name, "completion 非法（合法值 0/1/2）");
    }
    if (b.sibling_total == 0) {
        throw TlmUnitBoundaryError(unit_name, "sibling_total == 0 非法");
    }
    if (b.sibling_total > kMaxSiblingTotal) {
        throw TlmUnitBoundaryError(unit_name, "sibling_total > 64 非法（arrived_mask 定宽）");
    }
    if (b.sibling_index >= b.sibling_total) {
        throw TlmUnitBoundaryError(unit_name, "sibling_index >= sibling_total 非法");
    }
    if (b.completion == none && b.sibling_total > 1) {
        throw TlmUnitBoundaryError(unit_name,
                                   "completion=NONE 且 sibling_total > 1 非法（重数未定义）");
    }
    if (b.completion == reassemble && b.sibling_total < 2) {
        throw TlmUnitBoundaryError(unit_name,
                                   "completion=REASSEMBLE 要求 sibling_total >= 2");
    }
    if (b.flags != 0) {
        throw TlmUnitBoundaryError(unit_name, "flags != 0（Phase 1 未定义）");
    }
}

namespace detail {

inline uint8_t narrow8(uint64_t v, const char* field) {
    if (v > 0xFFULL) {
        throw std::runtime_error(std::string("TxnBlock: Bundle 字段 ") + field + " 超出 8-bit");
    }
    return static_cast<uint8_t>(v);
}

inline uint16_t narrow16(uint64_t v, const char* field) {
    if (v > 0xFFFFULL) {
        throw std::runtime_error(std::string("TxnBlock: Bundle 字段 ") + field + " 超出 16-bit");
    }
    return static_cast<uint16_t>(v);
}

}  // namespace detail

/**
 * @brief Bundle → TxnBlock（**唯一转换对**之一；V-15）
 *
 * 模板化 ⇒ 任何带 8 个身份字段（`txn_handle`/`parent_handle`/`sibling_index`/
 * `sibling_total`/`completion`/`type_id`/`payload_len`/`flags`）的 Bundle 可用。
 * `ch_uint<W>` 的存储是 `uint64_t`（不裁剪）⇒ 这里显式做宽度检查，⛔ 不静默截断。
 */
template <typename BundleT>
inline TxnBlock to_block(const BundleT& b) {
    TxnBlock t{};
    t.handle        = b.txn_handle.read();
    t.parent        = b.parent_handle.read();
    t.sibling_index = detail::narrow8(b.sibling_index.read(), "sibling_index");
    t.sibling_total = detail::narrow8(b.sibling_total.read(), "sibling_total");
    t.completion    = detail::narrow8(b.completion.read(), "completion");
    t.type_id       = detail::narrow8(b.type_id.read(), "type_id");
    t.len           = detail::narrow16(b.payload_len.read(), "payload_len");
    t.flags         = detail::narrow8(b.flags.read(), "flags");
    return t;
}

/// TxnBlock → Bundle（唯一转换对的另一半）
template <typename BundleT>
inline void from_block(const TxnBlock& t, BundleT& b) {
    b.txn_handle.write(t.handle);
    b.parent_handle.write(t.parent);
    b.sibling_index.write(t.sibling_index);
    b.sibling_total.write(t.sibling_total);
    b.completion.write(t.completion);
    b.type_id.write(t.type_id);
    b.payload_len.write(t.len);
    b.flags.write(t.flags);
}

}  // namespace tlm_unit

#endif  // CORE_TXN_BLOCK_HH
