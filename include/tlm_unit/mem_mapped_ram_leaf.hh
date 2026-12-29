// include/tlm_unit/mem_mapped_ram_leaf.hh
// L3：MemMapped RAM 叶（ADR-X.26 D26-1）。构造期默认 BehavioralBackend 就位。
// 命名空间：全局 `tlm_unit::mem_mapped`（与 L2 / Backend 同域）。
// 作者 CppTLM Team / 日期 2026-12-29
#ifndef TLM_UNIT_MEM_MAPPED_RAM_LEAF_HH
#define TLM_UNIT_MEM_MAPPED_RAM_LEAF_HH

#include "tlm_unit/mem_mapped_backend.hh"
#include "tlm_unit/mem_mapped_leaf.hh"

#include <memory>
#include <string>

namespace tlm_unit::mem_mapped {

class MemMappedRamLeaf : public MemMappedSlaveLeafBase {
public:
    explicit MemMappedRamLeaf(const std::string& name, EventQueue* eq);
    ~MemMappedRamLeaf() override = default;

    std::string get_module_type() const override { return "MemMappedRamLeaf"; }

    /// 推进 1 拍（= 1 个总线拍）；仅业务拍递增 business_ticks_。
    void tick() override;

    /// params.backend 契约（固定 9 步顺序，见 design.md §8）。
    void on_config_loaded() override;

protected:
    void reset_backend() override;

private:
    std::unique_ptr<MemMappedBackend> backend_;
    unsigned business_ticks_ = 0;   // 仅 tick() 递增；do_reset() 不清零
};

}  // namespace tlm_unit::mem_mapped

#endif  // TLM_UNIT_MEM_MAPPED_RAM_LEAF_HH
