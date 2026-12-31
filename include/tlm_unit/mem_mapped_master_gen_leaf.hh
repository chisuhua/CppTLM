// include/tlm_unit/mem_mapped_master_gen_leaf.hh
// L3：MemMapped 族 master 侧生成叶（FSM + 激励序列 + PRNG 单源；无 backend）
// 契约：ADR-X.29 D29-4 / D29-6 · doc22 §5 · design.md §4
// 作者 CppTLM Team / 日期 2026-12-31
#ifndef TLM_UNIT_MEM_MAPPED_MASTER_GEN_LEAF_HH
#define TLM_UNIT_MEM_MAPPED_MASTER_GEN_LEAF_HH

#include "tlm_unit/mem_mapped_master_leaf.hh"

#include <cstdint>
#include <string>

namespace tlm_unit::mem_mapped {

/// 壳 → master 叶的许可通道（许可到达 ⇒ 允许发射下一笔；携带租约 `id`）。
struct MasterPermit {
    bool valid = false;
    std::uint8_t id = 0;
};

/// master 侧 L3：五态串行 FSM + 激励序列单源（SplitMix64 PRNG）+ U8 参数面。
/// **无 backend**（模型档属对端 DUT 叶 ⇒ 切档不改变请求序列）。
class MemMappedMasterGenLeaf : public MemMappedMasterLeafBase {
public:
    enum class State : std::uint8_t { Idle, WaitReqFire, WaitWrData, WaitRdResp, WaitWrResp };
    enum class OpMode : std::uint8_t { Read, Write, Mixed };

    explicit MemMappedMasterGenLeaf(const std::string& name, EventQueue* eq);

    std::string get_module_type() const override { return "MemMappedMasterGenLeaf"; }

    /// 一步 = comb() → 快照 → settle_from_fire()。
    void tick() override;

    /// 只算本叶驱动的槽字段（Out 槽 valid+payload；In 槽 ready），不改 FSM 状态。
    void comb();

    /// 依当前槽快照（`last_beat()`）推进 FSM / 收口。
    void settle_from_fire();

    /// 参数面（U8 键 + inject_illegal + design 锁定 `dut_model`）。
    void on_config_loaded() override;

    // ---- 许可通道 ----
    void set_permit(const MasterPermit& p) { permit_ = p; }
    void clear_permit() { permit_ = MasterPermit{}; }
    bool has_pending_permit() const { return permit_.valid; }
    State state() const { return state_; }

    // ---- 观测 ----
    OpMode opMode() const { return op_mode_; }
    std::uint64_t addrBase() const { return addr_base_; }
    std::uint32_t addrSpan() const { return addr_span_; }
    std::uint64_t rngState() const { return rng_state_; }
    const std::string& dutModel() const { return dut_model_; }

protected:
    void reset_leaf_state() override;

private:
    /// 由当前槽构造 LastBeat 快照并写入 last_beat（拍 k 不可变）。
    void snapshot();

    /// SplitMix64：只由 `comb()` 在许可消费时调用一次。
    std::uint64_t next_rand();

    State state_ = State::Idle;
    MasterPermit permit_{};
    bool launched_ = false;
    bool req_is_write_ = false;
    std::uint8_t req_id_ = 0;
    std::uint32_t req_addr_ = 0;
    std::uint32_t write_data_ = 0;

    // U8 参数面（默认值见 design.md §4.3）
    std::string dut_model_ = "ram";
    std::uint64_t addr_base_ = 0;
    std::uint32_t addr_span_ = 1024;
    OpMode op_mode_ = OpMode::Mixed;
    std::uint64_t rng_seed_ = 1;
    std::uint64_t rng_state_ = 1;
    bool inject_illegal_ = false;
    std::uint64_t permit_index_ = 0;
};

}  // namespace tlm_unit::mem_mapped

#endif  // TLM_UNIT_MEM_MAPPED_MASTER_GEN_LEAF_HH
