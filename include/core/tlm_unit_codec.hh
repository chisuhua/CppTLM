// include/core/tlm_unit_codec.hh
// TlmUnit 边界 codec —— 两条跳、四种 fail-loud（ADR-X.20 D2/D3，A-2~A-5/A-19/A-20/A-26/A-30）
//
// 设计意图:
//   - 外部跳（Packet）: `TxnBlockExt` extension（该跳不重建 Packet）
//   - 壳内跳（ChStream）: `Cache*Bundle` 的 8 个身份字段（边界重建 Packet ⇒ extension 必丢）
//   - **入站即拷贝成 TxnBlock/记录** ⇒ 禁止跨 PacketPool::release 保存 Packet*/extension
//   - 三态水位（D3）：在账本 / 合法迟到 / 未知（孤儿）
//   - 壳内单 outstanding（Phase 1~4）：期望 handle 独立已知 ⇒ 回声判据可证伪
//   - 壳**强制覆写**响应身份字段（叶子漏写无害；叶子写错 ⇒ fail-loud）
//
// ⚠️ A-4 与 A-19 的分工（消歧，见 design.md §3）:
//    A-4 的哨兵判据作用于**请求方向**（壳 → 叶子，encode_shell_request 拒绝 handle==0）；
//    A-19 的覆写机制作用于**响应方向**（叶子漏写身份 ⇒ 壳覆写后通过）。
//
// 作者: CppTLM Team
// 日期: 2026-12-02
#ifndef CORE_TLM_UNIT_CODEC_HH
#define CORE_TLM_UNIT_CODEC_HH

#include "bundles/cache_bundles_tlm.hh"
#include "core/packet.hh"
#include "core/tlm_unit_error.hh"
#include "core/txn_block.hh"
#include "ext/txn_block_ext.hh"
#include "framework/transaction_tracker.hh"
#include <cstdint>
#include <optional>
#include <string>

namespace tlm_unit {

/// 入站模式（D2）：strict = TlmUnit↔TlmUnit；ingress = 系统入口 / 未改造 legacy 叶子
enum class InboundMode { strict, ingress };

/// `ingress` 白名单条目数（design.md §8：**只减不增**；Phase 1 = 0 个生产入口）
inline constexpr int kIngressWhitelistEntries = 0;

/// 响应 handle 的三态（D3 单调水位 `next_issued_`）
enum class HandleState { InLedger, Late, Unknown };

inline HandleState classify_handle(const TransactionTracker& tracker, uint64_t handle) {
    if (tracker.contains(handle)) return HandleState::InLedger;
    if (handle < tracker.next_issued()) return HandleState::Late;
    return HandleState::Unknown;
}

/// 发送结果检查（A-26：`OutputStreamAdapter::send()` 返回 false ⇒ fail-loud）
inline void check_send_result(bool ok, const std::string& unit_name) {
    if (!ok) {
        throw TlmUnitBoundaryError(unit_name, "send 失败（事务不得在链路上静默消失）");
    }
}

/**
 * @brief 外部入站请求解码（strict / ingress）
 *
 * - `handle == 0`（未携带）: strict ⇒ fail-loud；ingress ⇒ 自动分配 + 登记
 * - 其余字段按 A-21 校验；通过后 `upsert()` 登记（推进水位）
 */
inline TxnBlock decode_external_request(Packet* pkt, InboundMode mode,
                                        const std::string& unit_name,
                                        TransactionTracker& tracker) {
    if (!pkt || !pkt->payload) {
        throw TlmUnitBoundaryError(unit_name, "请求缺失 payload");
    }
    TxnBlock block = get_txn_block(*pkt->payload);
    if (block.handle == kInvalidHandle) {
        if (mode == InboundMode::strict) {
            throw TlmUnitBoundaryError(unit_name, "strict 模式请求缺失 TxnBlock（handle == 0）");
        }
        block = TxnBlock{};
        block.handle = tracker.allocate_handle();
        block.sibling_total = 1;   // ingress 默认单笔（flags 保持 0，见 design.md §8）
        replace_txn_block(*pkt->payload, block);
    }
    validate_block(block, unit_name);
    tracker.upsert(block);
    return block;
}

/**
 * @brief 外部入站响应解码（A-3 / A-20）
 *
 * - 缺 `TxnBlock` 或 `handle == 0` ⇒ fail-loud（V-3a）
 * - `handle >= next_issued_` 且不在账本 ⇒ 孤儿 ⇒ fail-loud（V-3d）
 * - `handle < next_issued_` 且不在账本 ⇒ 合法迟到（已完成/过期）⇒ **不** fail-loud
 */
inline TxnBlock decode_external_response(Packet* pkt, const std::string& unit_name,
                                         TransactionTracker& tracker) {
    if (!pkt || !pkt->payload) {
        throw TlmUnitBoundaryError(unit_name, "响应缺失 payload");
    }
    const TxnBlock block = get_txn_block(*pkt->payload);
    if (block.handle == kInvalidHandle) {
        throw TlmUnitBoundaryError(unit_name, "响应缺失 TxnBlock（handle == 0）");
    }
    validate_block(block, unit_name);
    if (classify_handle(tracker, block.handle) == HandleState::Unknown) {
        throw TlmUnitBoundaryError(
            unit_name, "未知 handle（孤儿）: " + std::to_string(block.handle));
    }
    return block;
}

/**
 * @brief 壳内出向：身份写入请求 Bundle（A-4：请求方向拒绝哨兵 handle）
 */
inline void encode_shell_request(const TxnBlock& block, bundles::CacheReqBundle& bundle,
                                 const std::string& unit_name) {
    if (block.handle == kInvalidHandle) {
        throw TlmUnitBoundaryError(unit_name, "壳内请求 txn_handle == 0（未设置）");
    }
    validate_block(block, unit_name);
    from_block(block, bundle);
}

/**
 * @brief 壳内入向：叶子响应 → 壳（A-19 回声 + 强制覆写；A-30 单 outstanding）
 *
 * 前提: 壳内跳**单 outstanding** ⇒ 期望 handle 独立已知 ⇒ 判据可证伪。
 * 叶子**漏写**（全 0）⇒ 用 outstanding 覆写后通过；
 * 叶子写了**不同的非 0** handle（或不同 `sibling_index`）⇒ fail-loud。
 */
class ShellOutstanding {
public:
    /// 发出请求前登记（已有在途 ⇒ A-30 fail-loud）
    void begin(const TxnBlock& block, const std::string& unit_name) {
        if (slot_.has_value()) {
            throw TlmUnitBoundaryError(
                unit_name, "单 outstanding 违例：壳已有在途事务（Phase 1~4 禁止多笔）");
        }
        slot_ = block;
    }

    bool empty() const { return !slot_.has_value(); }
    const TxnBlock* peek() const { return slot_.has_value() ? &slot_.value() : nullptr; }

    /// 叶子响应落地：回声校验后**用 outstanding 覆写**响应 Bundle 身份字段
    TxnBlock complete_from_leaf(const std::string& unit_name,
                                bundles::CacheRespBundle& response) {
        if (!slot_.has_value()) {
            throw TlmUnitBoundaryError(unit_name, "收到叶子响应但壳无在途请求");
        }
        const TxnBlock got = to_block(response);
        if (got.handle != kInvalidHandle) {   // 叶子漏写（0）⇒ 视为未设置，由壳覆写
            if (got.handle != slot_->handle) {
                throw TlmUnitBoundaryError(
                    unit_name,
                    "回声不匹配: expected=" + std::to_string(slot_->handle) +
                        " actual=" + std::to_string(got.handle));
            }
            if (got.sibling_index != slot_->sibling_index) {
                throw TlmUnitBoundaryError(
                    unit_name,
                    "sibling_index 不匹配: expected=" +
                        std::to_string(slot_->sibling_index) +
                        " actual=" + std::to_string(got.sibling_index));
            }
        }
        const TxnBlock out = slot_.value();
        slot_.reset();
        from_block(out, response);   // ★ 壳强制覆写（叶子漏写无害）
        return out;
    }

    void reset() { slot_.reset(); }

private:
    std::optional<TxnBlock> slot_;
};

/// 外部出向：把身份写回响应 Packet（handle 不变 ⇒ I2）
inline void encode_external_response(Packet& pkt, const TxnBlock& block) {
    if (!pkt.payload) return;
    replace_txn_block(*pkt.payload, block);
}

}  // namespace tlm_unit

#endif  // CORE_TLM_UNIT_CODEC_HH
