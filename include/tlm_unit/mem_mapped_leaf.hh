// include/tlm_unit/mem_mapped_leaf.hh
// L2：MemMapped 族叶子基类——5 条单写者直通信号槽 + kStreamSpecs + LastBeat 拍前快照
// （ADR-X.26 D26-1 / D26-2 / D26-4）。
// ⚠️ 非模板、固定 5 流、固定编译期常量：新增协议族 = 新增一套 L2/L3/Backend（ADR-X.26 D26-8(d)）。
// 命名空间：全局 `tlm_unit::mem_mapped`（与 doc21 §3.1 的 canonical 常量同域）。
// 作者 CppTLM Team / 日期 2026-12-29
#ifndef TLM_UNIT_MEM_MAPPED_LEAF_HH
#define TLM_UNIT_MEM_MAPPED_LEAF_HH

#include "bundles/mem_mapped_bundles_tlm.hh"
#include "tlm_unit/stream_bundle_leaf.hh"

#include <cstddef>
#include <string_view>

namespace tlm_unit::mem_mapped {

enum class LeafDirection { In, Out };

/// 流槽 payload 的类型 tag：constexpr 同构表里放不下 C++ 类型 ⇒ 用 tag + static_assert 绑定。
enum class StreamPayloadKind : unsigned { RdReq = 0, RdBeat = 1, WrAddr = 2, WrBeat = 3, WrResp = 4 };

struct StreamSpec {
    std::string_view name;
    LeafDirection direction;
    StreamPayloadKind payload_kind;
};

/// 单写者直通信号槽（零额外弹性级：不是内部缓冲队列）。
template <class PayloadT>
struct FlowSlot {
    PayloadT payload{};
    bool valid = false;
    bool ready = false;
    bool fire() const { return valid && ready; }
};

class MemMappedSlaveLeafBase : public tlm_unit::StreamBundleLeafBase {
public:
    using tlm_unit::StreamBundleLeafBase::StreamBundleLeafBase;

    /// L2 无 backend：空拍（不动槽、不推进 FSM）。L3（MemMappedRamLeaf）覆写为完整 5 步。
    void tick() override {}

    static constexpr std::size_t kFlowCount = 5;
    static constexpr unsigned kIndexRdReq = 0;
    static constexpr unsigned kIndexRdBeat = 1;
    static constexpr unsigned kIndexWrAddr = 2;
    static constexpr unsigned kIndexWrBeat = 3;
    static constexpr unsigned kIndexWrResp = 4;

    static constexpr StreamSpec kStreamSpecs[kFlowCount] = {
        {"rd_req",  LeafDirection::In,  StreamPayloadKind::RdReq},
        {"rd_beat", LeafDirection::Out, StreamPayloadKind::RdBeat},
        {"wr_addr", LeafDirection::In,  StreamPayloadKind::WrAddr},
        {"wr_beat", LeafDirection::In,  StreamPayloadKind::WrBeat},
        {"wr_resp", LeafDirection::Out, StreamPayloadKind::WrResp},
    };

    /// 拍前不可变快照（每流 valid/ready + fire[5] + 各流 payload）。
    struct LastBeat {
        bool valid[kFlowCount]{};
        bool ready[kFlowCount]{};
        bool fire[kFlowCount]{};
        bundles::MemMappedRdReqBundle  rd_req_payload{};
        bundles::MemMappedRdBeatBundle rd_beat_payload{};
        bundles::MemMappedWrAddrBundle wr_addr_payload{};
        bundles::MemMappedWrBeatBundle wr_beat_payload{};
        bundles::MemMappedWrRespBundle wr_resp_payload{};
    };

    // ---- 流槽（Backend 与夹具的读写面） ----
    FlowSlot<bundles::MemMappedRdReqBundle>&  rd_req_slot()  { return rd_req_; }
    FlowSlot<bundles::MemMappedRdBeatBundle>& rd_beat_slot() { return rd_beat_; }
    FlowSlot<bundles::MemMappedWrAddrBundle>& wr_addr_slot() { return wr_addr_; }
    FlowSlot<bundles::MemMappedWrBeatBundle>& wr_beat_slot() { return wr_beat_; }
    FlowSlot<bundles::MemMappedWrRespBundle>& wr_resp_slot() { return wr_resp_; }

    // ---- 类型化 payload 访问器（成员函数指针类型精确绑定，AC-3） ----
    bundles::MemMappedRdReqBundle&  rd_req_payload()  { return rd_req_.payload; }
    bundles::MemMappedRdBeatBundle& rd_beat_payload() { return rd_beat_.payload; }
    bundles::MemMappedWrAddrBundle& wr_addr_payload() { return wr_addr_.payload; }
    bundles::MemMappedWrBeatBundle& wr_beat_payload() { return wr_beat_.payload; }
    bundles::MemMappedWrRespBundle& wr_resp_payload() { return wr_resp_.payload; }

    const LastBeat& last_beat() const { return last_beat_; }
    void set_last_beat(const LastBeat& beat) { last_beat_ = beat; }

protected:
    /// 清流槽 + 清零快照（RAM 等持久内容不在此清）。
    void reset_leaf_state() override {
        rd_req_ = FlowSlot<bundles::MemMappedRdReqBundle>{};
        rd_beat_ = FlowSlot<bundles::MemMappedRdBeatBundle>{};
        wr_addr_ = FlowSlot<bundles::MemMappedWrAddrBundle>{};
        wr_beat_ = FlowSlot<bundles::MemMappedWrBeatBundle>{};
        wr_resp_ = FlowSlot<bundles::MemMappedWrRespBundle>{};
        last_beat_ = LastBeat{};
    }

private:
    FlowSlot<bundles::MemMappedRdReqBundle>  rd_req_;
    FlowSlot<bundles::MemMappedRdBeatBundle> rd_beat_;
    FlowSlot<bundles::MemMappedWrAddrBundle> wr_addr_;
    FlowSlot<bundles::MemMappedWrBeatBundle> wr_beat_;
    FlowSlot<bundles::MemMappedWrRespBundle> wr_resp_;
    LastBeat last_beat_{};
};

namespace detail {

/// 截断后的请求字段（先显式截断再判合法性，doc21 §6）。
struct Trunc {
    uint32_t addr;
    uint32_t id;
    uint32_t len;
    uint32_t size;
    uint32_t opcode;
    uint32_t burst;
};

inline Trunc truncate(const bundles::MemMappedRdReqBundle& in) {
    Trunc t{};
    t.addr   = static_cast<uint32_t>(in.addr.read() & 0xFFFFFFFFULL);
    t.id     = static_cast<uint32_t>(in.id.read() & 0xFULL);
    t.len    = static_cast<uint32_t>(in.len.read() & 0xFFULL);
    t.size   = static_cast<uint32_t>(in.size.read() & 0x7ULL);
    t.opcode = static_cast<uint32_t>(in.opcode.read() & 0xFULL);
    t.burst  = static_cast<uint32_t>(in.burst.read() & 0x3ULL);
    return t;
}

inline Trunc truncate(const bundles::MemMappedWrAddrBundle& in) {
    Trunc t{};
    t.addr   = static_cast<uint32_t>(in.addr.read() & 0xFFFFFFFFULL);
    t.id     = static_cast<uint32_t>(in.id.read() & 0xFULL);
    t.len    = static_cast<uint32_t>(in.len.read() & 0xFFULL);
    t.size   = static_cast<uint32_t>(in.size.read() & 0x7ULL);
    t.opcode = static_cast<uint32_t>(in.opcode.read() & 0xFULL);
    t.burst  = static_cast<uint32_t>(in.burst.read() & 0x3ULL);
    return t;
}

inline bool in_window(uint32_t addr) {
    constexpr uint32_t mask = tlm_unit::mem_mapped::kWindowSize - 1u;
    constexpr uint32_t base = tlm_unit::mem_mapped::kWindowBase & mask;
    return ((addr & ~mask) == base);
}

inline bool aligned4(uint32_t addr) { return (addr & 0x3u) == 0u; }

inline bool rd_legal(const Trunc& t) {
    return in_window(t.addr) && aligned4(t.addr) &&
           t.opcode == static_cast<uint32_t>(tlm_unit::mem_mapped::Opcode::Get) &&
           t.size == 2u && t.len == 0u &&
           t.burst == static_cast<uint32_t>(tlm_unit::mem_mapped::Burst::Incr);
}

inline bool wr_legal(const Trunc& t) {
    return in_window(t.addr) && aligned4(t.addr) &&
           (t.opcode == static_cast<uint32_t>(tlm_unit::mem_mapped::Opcode::PutFull) ||
            t.opcode == static_cast<uint32_t>(tlm_unit::mem_mapped::Opcode::PutPartial)) &&
           t.size == 2u && t.len == 0u &&
           t.burst == static_cast<uint32_t>(tlm_unit::mem_mapped::Burst::Incr);
}

}  // namespace detail

}  // namespace tlm_unit::mem_mapped

#endif  // TLM_UNIT_MEM_MAPPED_LEAF_HH
