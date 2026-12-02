// include/rtl/fragment_mapper.hh
// FragmentMapper: TLM Packet ↔ RTL Beat 映射层（保留轻量级 POD）
// 功能描述：薄映射函数，以 `TxnBlock`（唯一投影）为真值源
//           ⚠️ RTL 侧拍字段（tid/parent_id/fragment_id/fragment_total）**不改名**
//              —— 拍字段改名 + CppHDL AST 同步属独立 change（ADR-X.20 D9）
// 作者 CppTLM Team
// 日期 2026-06-06（2026-12-02 改向 TxnBlock）
#ifndef RTL_FRAGMENT_MAPPER_HH
#define RTL_FRAGMENT_MAPPER_HH

#include "core/packet.hh"
#include "ext/txn_block_ext.hh"
#include <cstdint>
#include <cstring>

namespace cpptlm {
namespace rtl {

// RTL-side beat 表示（轻量级 POD，无 CppHDL 依赖）
// 注：v4 重构后 Bundle 自带 fragment 字段，beat 仅作为 FragmentMapper
//     的中间数据结构，用于在 TLM 端提取后由 Wrapper 写入 CppHDL Bundle
struct CacheReqBeatRTL {
    uint64_t tid;
    uint64_t parent_id;
    uint8_t  fragment_id;
    uint8_t  fragment_total;
    uint64_t addr;
    uint64_t data;
    uint8_t  strb;
    bool first;
    bool last;

    CacheReqBeatRTL()
        : tid(0), parent_id(0), fragment_id(0), fragment_total(1)
        , addr(0), data(0), strb(0xFF)
        , first(true), last(true) {}
};

struct CacheRespBeatRTL {
    uint64_t tid;
    uint64_t parent_id;
    uint8_t  fragment_id;
    uint8_t  fragment_total;
    uint64_t data;
    bool     hit;
    uint8_t  error_code;
    bool     first;
    bool     last;

    CacheRespBeatRTL()
        : tid(0), parent_id(0), fragment_id(0), fragment_total(1)
        , data(0), hit(false), error_code(0)
        , first(true), last(true) {}
};

class FragmentMapper {
public:
    static CacheReqBeatRTL serialize_req(Packet* pkt) {
        CacheReqBeatRTL beat;
        if (!pkt || !pkt->payload) return beat;

        const tlm_unit::TxnBlock block = tlm_unit::get_txn_block(*pkt->payload);
        beat.tid            = block.handle;
        beat.parent_id      = block.parent;
        beat.fragment_id    = block.sibling_index;
        beat.fragment_total = (block.sibling_total == 0) ? 1 : block.sibling_total;
        beat.first          = (block.sibling_index == 0);
        beat.last           = (block.sibling_index + 1 >= beat.fragment_total);

        beat.addr = pkt->payload->get_address();
        if (pkt->payload->get_data_length() >= sizeof(uint64_t)) {
            std::memcpy(&beat.data, pkt->payload->get_data_ptr(), sizeof(uint64_t));
        } else if (pkt->payload->get_data_length() > 0) {
            std::memcpy(&beat.data, pkt->payload->get_data_ptr(),
                        pkt->payload->get_data_length());
        }
        beat.strb = 0xFF;

        return beat;
    }

    static CacheReqBeatRTL serialize_beat_at(Packet* pkt, uint8_t beat_index) {
        CacheReqBeatRTL beat = serialize_req(pkt);
        beat.fragment_id = beat_index;
        beat.first = (beat_index == 0);
        beat.last  = (beat_index + 1 >= beat.fragment_total);
        return beat;
    }

    static void write_resp(Packet* resp_pkt, const CacheRespBeatRTL& beat) {
        if (!resp_pkt || !resp_pkt->payload) return;

        tlm_unit::TxnBlock block{};
        block.handle        = beat.tid;
        block.parent        = beat.parent_id;
        block.sibling_index = beat.fragment_id;
        block.sibling_total = (beat.fragment_total == 0) ? 1 : beat.fragment_total;
        // ⚠️ `resp_pkt->set_transaction_id(beat.tid)` 已退役（ADR-X.20 D9）——
        //    身份统一走 `replace_txn_block()`。
        tlm_unit::replace_txn_block(*resp_pkt->payload, block);

        if (resp_pkt->payload->get_data_length() >= sizeof(uint64_t)) {
            std::memcpy(resp_pkt->payload->get_data_ptr(), &beat.data, sizeof(uint64_t));
        }
    }

    static uint8_t beats_remaining(const CacheReqBeatRTL& beat) {
        if (beat.fragment_total == 0) return 0;
        if (beat.fragment_id >= beat.fragment_total) return 0;
        return static_cast<uint8_t>(beat.fragment_total - beat.fragment_id - 1);
    }

    static uint64_t group_key(const CacheReqBeatRTL& beat) {
        return beat.parent_id != 0 ? beat.parent_id : beat.tid;
    }

    static bool is_single_beat(const CacheReqBeatRTL& beat) {
        return beat.fragment_total <= 1;
    }
};

} // namespace rtl
} // namespace cpptlm

#endif // RTL_FRAGMENT_MAPPER_HH
