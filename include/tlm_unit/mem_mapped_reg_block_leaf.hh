// include/tlm_unit/mem_mapped_reg_block_leaf.hh
// L3：MemMapped RegBlock 叶子（复用冻结 L2；新增 root sideband 观测面与 ResetPolicy）。
// 契约真源：docs/adr/ADR-X.27-business-interface-bundle-and-cpphdl-bridge.md D27-1~D27-3。
// 命名空间：tlm_unit（PayloadTraits 特化） / tlm_unit::mem_mapped（接口与叶子）。
// 作者 CppTLM Team / 日期 2026-12-30
#ifndef TLM_UNIT_MEM_MAPPED_REG_BLOCK_LEAF_HH
#define TLM_UNIT_MEM_MAPPED_REG_BLOCK_LEAF_HH

#include "tlm_unit/interface_bundle.hh"
#include "tlm_unit/interface_channel.hh"
#include "tlm_unit/mem_mapped_leaf.hh"
#include "tlm_unit/mem_mapped_reg_block_spec.hh"

#include <array>
#include <memory>
#include <string>

namespace tlm_unit {

// ---- 5 个既有 MemMapped Bundle 的显式字段表（不改冻结 bundle 头）----
template <>
struct PayloadTraits<bundles::MemMappedRdReqBundle> {
    static constexpr auto fields() {
        return std::tuple{
            payload_field("addr", &bundles::MemMappedRdReqBundle::addr),
            payload_field("opcode", &bundles::MemMappedRdReqBundle::opcode),
            payload_field("size", &bundles::MemMappedRdReqBundle::size),
            payload_field("len", &bundles::MemMappedRdReqBundle::len),
            payload_field("burst", &bundles::MemMappedRdReqBundle::burst),
            payload_field("id", &bundles::MemMappedRdReqBundle::id),
        };
    }
};

template <>
struct PayloadTraits<bundles::MemMappedRdBeatBundle> {
    static constexpr auto fields() {
        return std::tuple{
            payload_field("data", &bundles::MemMappedRdBeatBundle::data),
            payload_field("resp", &bundles::MemMappedRdBeatBundle::resp),
            payload_field("corrupt", &bundles::MemMappedRdBeatBundle::corrupt),
            payload_field("id", &bundles::MemMappedRdBeatBundle::id),
            payload_field("last", &bundles::MemMappedRdBeatBundle::last),
        };
    }
};

template <>
struct PayloadTraits<bundles::MemMappedWrAddrBundle> {
    static constexpr auto fields() {
        return std::tuple{
            payload_field("addr", &bundles::MemMappedWrAddrBundle::addr),
            payload_field("opcode", &bundles::MemMappedWrAddrBundle::opcode),
            payload_field("size", &bundles::MemMappedWrAddrBundle::size),
            payload_field("len", &bundles::MemMappedWrAddrBundle::len),
            payload_field("burst", &bundles::MemMappedWrAddrBundle::burst),
            payload_field("id", &bundles::MemMappedWrAddrBundle::id),
        };
    }
};

template <>
struct PayloadTraits<bundles::MemMappedWrBeatBundle> {
    static constexpr auto fields() {
        return std::tuple{
            payload_field("data", &bundles::MemMappedWrBeatBundle::data),
            payload_field("wstrb", &bundles::MemMappedWrBeatBundle::wstrb),
            payload_field("last", &bundles::MemMappedWrBeatBundle::last),
        };
    }
};

template <>
struct PayloadTraits<bundles::MemMappedWrRespBundle> {
    static constexpr auto fields() {
        return std::tuple{
            payload_field("resp", &bundles::MemMappedWrRespBundle::resp),
            payload_field("corrupt", &bundles::MemMappedWrRespBundle::corrupt),
            payload_field("id", &bundles::MemMappedWrRespBundle::id),
        };
    }
};

}  // namespace tlm_unit

namespace tlm_unit::mem_mapped {

using MemMappedRegBlockInterface = tlm_unit::InterfaceView<
    tlm_unit::ChannelDesc<bundles::MemMappedRdReqBundle, tlm_unit::Dir::In>,
    tlm_unit::ChannelDesc<bundles::MemMappedRdBeatBundle, tlm_unit::Dir::Out>,
    tlm_unit::ChannelDesc<bundles::MemMappedWrAddrBundle, tlm_unit::Dir::In>,
    tlm_unit::ChannelDesc<bundles::MemMappedWrBeatBundle, tlm_unit::Dir::In>,
    tlm_unit::ChannelDesc<bundles::MemMappedWrRespBundle, tlm_unit::Dir::Out>>;

inline constexpr std::array<tlm_unit::SidebandSpec, 6> kMemMappedRegBlockSidebandSpecs = {{
    {"rd_se_valid", tlm_unit::Dir::In, 1},
    {"rd_se_addr", tlm_unit::Dir::In, 32},
    {"rd_se_count", tlm_unit::Dir::In, 32},
    {"wr_se_valid", tlm_unit::Dir::In, 1},
    {"wr_se_addr", tlm_unit::Dir::In, 32},
    {"wr_se_count", tlm_unit::Dir::In, 32},
}};

struct RegBlockSidebandSnapshot {
    bool rd_se_valid = false;
    uint32_t rd_se_addr = 0;
    uint32_t rd_se_count = 0;
    bool wr_se_valid = false;
    uint32_t wr_se_addr = 0;
    uint32_t wr_se_count = 0;
};

class MemMappedRegBlockBackend;

class MemMappedRegBlockLeaf : public MemMappedSlaveLeafBase {
public:
    explicit MemMappedRegBlockLeaf(const std::string& name, EventQueue* eq);
    ~MemMappedRegBlockLeaf() override;

    std::string get_module_type() const override {
        return "MemMappedRegBlockLeaf";
    }

    static constexpr tlm_unit::ResetPolicy reset_policy =
        tlm_unit::ResetPolicy::RootRstNActiveLow;

    void tick() override;
    void on_config_loaded() override;

    const RegBlockSidebandSnapshot& sideband_snapshot() const {
        return sideband_snapshot_;
    }
    void set_sideband_snapshot(const RegBlockSidebandSnapshot& s) {
        sideband_snapshot_ = s;
    }

protected:
    void reset_leaf_state() override;
    void reset_backend() override;

private:
    std::unique_ptr<MemMappedRegBlockBackend> backend_;
    RegBlockSidebandSnapshot sideband_snapshot_{};
    unsigned business_ticks_ = 0;
};

}  // namespace tlm_unit::mem_mapped

#endif  // TLM_UNIT_MEM_MAPPED_REG_BLOCK_LEAF_HH
