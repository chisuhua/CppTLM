// include/tlm_unit/mem_mapped_master_leaf.hh
// L2：MemMapped 族 master 侧叶子基类 —— 5 条单写者直通信号槽 + LastBeat 拍前快照
// （与既有从侧 `MemMappedSlaveLeafBase` 同构、方向相反；ADR-X.29 D29-4）。
// ⚠️ 非模板、固定 5 流、固定编译期常量；不抽公共 master/slave 基类（ADR-X.26 D26-1 / D26-8）。
// 命名空间：全局 `tlm_unit::mem_mapped`（与从侧 L2 / Bundle 同域）。
// 作者 CppTLM Team / 日期 2026-12-31
#ifndef TLM_UNIT_MEM_MAPPED_MASTER_LEAF_HH
#define TLM_UNIT_MEM_MAPPED_MASTER_LEAF_HH

#include "tlm_unit/mem_mapped_leaf.hh"

#include <cstddef>

namespace tlm_unit::mem_mapped {

/// master 侧 L2：5 条直通信号槽 + 拍前不可变快照。
/// 方向与从侧相反：rd_req/wr_addr/wr_beat = Out；rd_beat/wr_resp = In。
class MemMappedMasterLeafBase : public tlm_unit::StreamBundleLeafBase {
public:
    using tlm_unit::StreamBundleLeafBase::StreamBundleLeafBase;

    /// L2 无 backend：空拍（不动槽、不推进 FSM）。L3 覆写。
    void tick() override {}

    static constexpr std::size_t kFlowCount = 5;
    static constexpr unsigned kIndexRdReq = 0;
    static constexpr unsigned kIndexRdBeat = 1;
    static constexpr unsigned kIndexWrAddr = 2;
    static constexpr unsigned kIndexWrBeat = 3;
    static constexpr unsigned kIndexWrResp = 4;

    static constexpr StreamSpec kStreamSpecs[kFlowCount] = {
        {"rd_req",  LeafDirection::Out, StreamPayloadKind::RdReq},
        {"rd_beat", LeafDirection::In,  StreamPayloadKind::RdBeat},
        {"wr_addr", LeafDirection::Out, StreamPayloadKind::WrAddr},
        {"wr_beat", LeafDirection::Out, StreamPayloadKind::WrBeat},
        {"wr_resp", LeafDirection::In,  StreamPayloadKind::WrResp},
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

    // ---- 流槽（环境侧 / 夹具的读写面） ----
    FlowSlot<bundles::MemMappedRdReqBundle>&  rd_req_slot()  { return rd_req_; }
    FlowSlot<bundles::MemMappedRdBeatBundle>& rd_beat_slot() { return rd_beat_; }
    FlowSlot<bundles::MemMappedWrAddrBundle>& wr_addr_slot() { return wr_addr_; }
    FlowSlot<bundles::MemMappedWrBeatBundle>& wr_beat_slot() { return wr_beat_; }
    FlowSlot<bundles::MemMappedWrRespBundle>& wr_resp_slot() { return wr_resp_; }

    bundles::MemMappedRdReqBundle&  rd_req_payload()  { return rd_req_.payload; }
    bundles::MemMappedRdBeatBundle& rd_beat_payload() { return rd_beat_.payload; }
    bundles::MemMappedWrAddrBundle& wr_addr_payload() { return wr_addr_.payload; }
    bundles::MemMappedWrBeatBundle& wr_beat_payload() { return wr_beat_.payload; }
    bundles::MemMappedWrRespBundle& wr_resp_payload() { return wr_resp_.payload; }

    const LastBeat& last_beat() const { return last_beat_; }
    void set_last_beat(const LastBeat& beat) { last_beat_ = beat; }

protected:
    /// 清流槽 + 清零快照。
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

}  // namespace tlm_unit::mem_mapped

#endif  // TLM_UNIT_MEM_MAPPED_MASTER_LEAF_HH
