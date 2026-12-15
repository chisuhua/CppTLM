// include/core/txn_boundary.hh
// TxnBoundary —— 事务层机械拆分/重组子类型（ADR-X.20 D8 / 真源 15 §4.5，V-11）
//
// 契约:
//   - 是 `TlmUnit` 的子类型（不新增基类）
//   - 机械拆分（按调用方给出的字节长度切分 sibling_*）；机械重组（按 sibling_index 拼回）
//   - 禁域状态：不含 hit / miss / 协议名等语义（语义拆分归叶子内部）
//
// 作者: CppTLM Team
// 日期: 2026-12-15
#ifndef CORE_TXN_BOUNDARY_HH
#define CORE_TXN_BOUNDARY_HH

#include "core/tlm_unit.hh"
#include "core/txn_block.hh"

#include <algorithm>
#include <cstdint>
#include <stdexcept>
#include <utility>
#include <vector>

namespace tlm_unit {

class TxnBoundary : public TlmUnit {
public:
    explicit TxnBoundary(const std::string& n, EventQueue* eq) : TlmUnit(n, eq) {}

    std::string get_module_type() const override { return "TxnBoundary"; }

    /// 机械拆分：为 parent 生成 n 个带 sibling_* 的子块（不解释载荷语义）
    std::vector<TxnBlock> split(const TxnBlock& parent, const std::vector<uint16_t>& piece_lengths,
                                uint8_t completion = static_cast<uint8_t>(Completion::REASSEMBLE))
        const {
        if (parent.handle == kInvalidHandle) {
            throw std::runtime_error("TxnBoundary::split: parent handle == 0");
        }
        if (piece_lengths.empty() || piece_lengths.size() > kMaxSiblingTotal) {
            throw std::runtime_error("TxnBoundary::split: piece count 必须在 1..64");
        }
        const uint8_t none = static_cast<uint8_t>(Completion::NONE);
        if (completion == none && piece_lengths.size() > 1) {
            throw std::runtime_error("TxnBoundary::split: completion=NONE 且多片非法");
        }
        std::vector<TxnBlock> pieces;
        pieces.reserve(piece_lengths.size());
        for (std::size_t i = 0; i < piece_lengths.size(); ++i) {
            TxnBlock b = parent;
            // I1：子块持独立全局 handle（单写者分配器）；parent 指向父 handle
            b.handle = TransactionTracker::instance().allocate_handle();
            b.parent = parent.handle;
            b.sibling_index = static_cast<uint8_t>(i);
            b.sibling_total = static_cast<uint8_t>(piece_lengths.size());
            b.completion = completion;
            b.len = piece_lengths[i];
            validate_block(b, unitName());
            pieces.push_back(b);
        }
        return pieces;
    }

    /// 机械重组：按 sibling_index 拼回；expected_total 必须与 pieces 数量一致且索引覆盖 0..n-1
    std::vector<uint8_t> reassemble(
        const std::vector<std::pair<uint8_t, std::vector<uint8_t>>>& pieces_in,
        uint8_t expected_total) const {
        if (expected_total == 0 || pieces_in.size() != expected_total) {
            throw std::runtime_error("TxnBoundary::reassemble: piece count 与 expected_total 不等");
        }
        std::vector<std::pair<uint8_t, std::vector<uint8_t>>> pieces = pieces_in;
        std::sort(pieces.begin(), pieces.end(),
                  [](const auto& a, const auto& b) { return a.first < b.first; });
        for (std::size_t i = 0; i < pieces.size(); ++i) {
            if (pieces[i].first != i) {
                throw std::runtime_error(
                    "TxnBoundary::reassemble: sibling_index 不连续或重复");
            }
        }
        std::vector<uint8_t> out;
        for (const auto& [idx, data] : pieces) {
            (void)idx;
            out.insert(out.end(), data.begin(), data.end());
        }
        return out;
    }
};

}  // namespace tlm_unit

#endif  // CORE_TXN_BOUNDARY_HH
