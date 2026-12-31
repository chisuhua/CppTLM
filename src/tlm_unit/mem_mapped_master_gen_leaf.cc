// src/tlm_unit/mem_mapped_master_gen_leaf.cc
// L3：MemMapped 族 master 侧生成叶实现（五态 FSM + SplitMix64 PRNG 单源 + U8 参数面）。
// 契约：ADR-X.29 D29-4 / D29-6 · doc22 §5 · design.md §4
// 作者 CppTLM Team / 日期 2026-12-31
#include "tlm_unit/mem_mapped_master_gen_leaf.hh"

#include "core/param_errors.hh"
#include "core/sim_object.hh"
#include "tlm_unit/mem_mapped_reg_block_spec.hh"

#include <cstdint>
#include <string>

namespace tlm_unit::mem_mapped {

MemMappedMasterGenLeaf::MemMappedMasterGenLeaf(const std::string& name, EventQueue* eq)
    : MemMappedMasterLeafBase(name, eq) {}

std::uint64_t MemMappedMasterGenLeaf::next_rand() {
    // SplitMix64（design.md §4.3 定式；跨编译器 stable；⛔ uniform_int_distribution）
    std::uint64_t z = (rng_state_ += 0x9E3779B97F4A7C15ULL);
    z = (z ^ (z >> 30)) * 0xBF58476D1CE4E5B9ULL;
    z = (z ^ (z >> 27)) * 0x94D049BB133111EBULL;
    return z ^ (z >> 31);
}

void MemMappedMasterGenLeaf::comb() {
    switch (state_) {
        case State::Idle: {
            // 本叶驱动的字段复位（防上一笔残留）
            rd_req_slot().valid = false;
            wr_addr_slot().valid = false;
            wr_beat_slot().valid = false;
            rd_beat_slot().ready = false;
            wr_resp_slot().ready = false;
            if (!permit_.valid) {
                return;
            }

            const std::uint64_t r = next_rand();
            const std::uint64_t idx = permit_index_++;
            bool is_write = false;
            if (op_mode_ == OpMode::Read) {
                is_write = false;
            } else if (op_mode_ == OpMode::Write) {
                is_write = true;
            } else {
                is_write = ((r & 1u) != 0u);
            }

            std::uint32_t addr = 0;
            if (dut_model_ == "reg_block") {
                static constexpr std::uint32_t kRwOffsets[3] = {0x00u, 0x0Cu, 0x10u};
                addr = static_cast<std::uint32_t>(addr_base_) + kRwOffsets[(r >> 1) % 3u];
            } else {
                const std::uint32_t words = addr_span_ / 4u;
                addr = static_cast<std::uint32_t>(addr_base_) +
                       4u * static_cast<std::uint32_t>((r >> 1) % words);
            }
            std::uint32_t size = 2u;
            std::uint32_t burst = 0u;
            std::uint32_t opcode = is_write ? 1u : 0u;  // PutFull / Get

            if (inject_illegal_) {
                // 闭合五类，按许可消费序 idx % 5 轮转（⛔ 不耗 PRNG）
                switch (idx % 5u) {
                    case 0u:
                        addr = (dut_model_ == "reg_block")
                                   ? static_cast<std::uint32_t>(kMemMappedRegBlockWindowBase +
                                                                kMemMappedRegBlockWindowSize)
                                   : static_cast<std::uint32_t>(kWindowBase + kWindowSize);
                        break;
                    case 1u:
                        addr += 2u;
                        break;
                    case 2u:
                        size = 1u;
                        break;
                    case 3u:
                        burst = 1u;
                        break;
                    default:
                        opcode = 0xFu;  // 保留 opcode
                        break;
                }
            }

            if (is_write) {
                auto& p = wr_addr_slot().payload;
                p.addr.write(addr);
                p.opcode.write(opcode);
                p.size.write(size);
                p.len.write(0u);
                p.burst.write(burst);
                p.id.write(permit_.id);
                wr_addr_slot().valid = true;
            } else {
                auto& p = rd_req_slot().payload;
                p.addr.write(addr);
                p.opcode.write(opcode);
                p.size.write(size);
                p.len.write(0u);
                p.burst.write(burst);
                p.id.write(permit_.id);
                rd_req_slot().valid = true;
            }
            req_is_write_ = is_write;
            req_id_ = permit_.id;
            req_addr_ = addr;
            write_data_ = static_cast<std::uint32_t>(r >> 32);
            // 预填 wr_beat payload（valid 仍为 false；WaitWrData 只拉高 valid）
            // ⇒ 请求 fire 拍（Idle）的 last_beat 已携带写数据（生成侧单源）
            {
                auto& wb = wr_beat_slot().payload;
                wb.data.write(write_data_);
                wb.wstrb.write(0xFu);
                wb.last.write(true);
            }
            launched_ = true;
            permit_ = MasterPermit{};  // 许可已消费（一步一许可）
            break;
        }
        case State::WaitReqFire:
            // 保持请求 valid+payload 不变（零弹性：valid && !ready 期间逐字段稳定）
            break;
        case State::WaitWrData: {
            wr_addr_slot().valid = false;
            auto& p = wr_beat_slot().payload;
            p.data.write(write_data_);
            p.wstrb.write(0xFu);
            p.last.write(true);  // 首刀单拍：last 显式置 1
            wr_beat_slot().valid = true;
            break;
        }
        case State::WaitRdResp:
            rd_req_slot().valid = false;
            rd_beat_slot().ready = true;
            break;
        case State::WaitWrResp:
            wr_beat_slot().valid = false;
            wr_resp_slot().ready = true;
            break;
    }
}

void MemMappedMasterGenLeaf::snapshot() {
    LastBeat beat{};
    beat.valid[kIndexRdReq] = rd_req_slot().valid;
    beat.ready[kIndexRdReq] = rd_req_slot().ready;
    beat.valid[kIndexRdBeat] = rd_beat_slot().valid;
    beat.ready[kIndexRdBeat] = rd_beat_slot().ready;
    beat.valid[kIndexWrAddr] = wr_addr_slot().valid;
    beat.ready[kIndexWrAddr] = wr_addr_slot().ready;
    beat.valid[kIndexWrBeat] = wr_beat_slot().valid;
    beat.ready[kIndexWrBeat] = wr_beat_slot().ready;
    beat.valid[kIndexWrResp] = wr_resp_slot().valid;
    beat.ready[kIndexWrResp] = wr_resp_slot().ready;
    for (unsigned i = 0; i < kFlowCount; ++i) {
        beat.fire[i] = beat.valid[i] && beat.ready[i];
    }
    beat.rd_req_payload = rd_req_slot().payload;
    beat.rd_beat_payload = rd_beat_slot().payload;
    beat.wr_addr_payload = wr_addr_slot().payload;
    beat.wr_beat_payload = wr_beat_slot().payload;
    beat.wr_resp_payload = wr_resp_slot().payload;
    set_last_beat(beat);
}

void MemMappedMasterGenLeaf::settle_from_fire() {
    snapshot();
    const LastBeat& b = last_beat();
    switch (state_) {
        case State::Idle:
            if (launched_) {
                launched_ = false;
                if (req_is_write_) {
                    state_ = b.fire[kIndexWrAddr] ? State::WaitWrData : State::WaitReqFire;
                } else {
                    state_ = b.fire[kIndexRdReq] ? State::WaitRdResp : State::WaitReqFire;
                }
            }
            break;
        case State::WaitReqFire:
            if (b.fire[kIndexRdReq]) {
                state_ = State::WaitRdResp;
            } else if (b.fire[kIndexWrAddr]) {
                state_ = State::WaitWrData;
            }
            break;
        case State::WaitWrData:
            if (b.fire[kIndexWrBeat]) {
                state_ = State::WaitWrResp;
            }
            break;
        case State::WaitRdResp:
            if (b.fire[kIndexRdBeat] && b.rd_beat_payload.last.read() != 0) {
                state_ = State::Idle;
            }
            break;
        case State::WaitWrResp:
            if (b.fire[kIndexWrResp]) {
                state_ = State::Idle;
            }
            break;
    }
}

void MemMappedMasterGenLeaf::tick() {
    comb();
    settle_from_fire();
}

void MemMappedMasterGenLeaf::reset_leaf_state() {
    MemMappedMasterLeafBase::reset_leaf_state();
    state_ = State::Idle;
    permit_ = MasterPermit{};
    launched_ = false;
    req_is_write_ = false;
    req_id_ = 0;
    req_addr_ = 0;
    write_data_ = 0;
    rng_state_ = rng_seed_;
    permit_index_ = 0;
}

void MemMappedMasterGenLeaf::on_config_loaded() {
    if (!get_config().is_object()) {
        throw cpptlm::ParamValidationError(get_module_type(), "params",
                                           "params must be a JSON object");
    }

    // dut_model（design 锁定补充键；默认 ram）
    load_param<std::string>("dut_model", dut_model_, std::string("ram"));
    if (dut_model_ != "ram" && dut_model_ != "reg_block") {
        throw cpptlm::ParamValidationError(get_module_type(), "dut_model",
                                           "dut_model: value must be one of {ram, reg_block}");
    }

    // addr_base（默认按 dut_model；4B 对齐）
    addr_base_ = (dut_model_ == "reg_block") ? 0x10000000ull : 0x0ull;
    (void)load_param_opt<std::uint64_t>("addr_base", addr_base_);
    if ((addr_base_ & 0x3ull) != 0ull) {
        throw cpptlm::ParamValidationError(get_module_type(), "addr_base",
                                           "addr_base: must be 4-byte aligned");
    }

    // addr_span（仅 RAM 型号；4 的倍数 ∈ [4, 1024]）
    if (dut_model_ == "reg_block") {
        if (get_config().contains("addr_span")) {
            throw cpptlm::ParamValidationError(
                get_module_type(), "addr_span",
                "addr_span: not accepted for the reg_block model");
        }
        addr_span_ = 1024u;
    } else {
        addr_span_ = 1024u;
        (void)load_param_opt<std::uint32_t>("addr_span", addr_span_);
        if (addr_span_ < 4u || addr_span_ > 1024u || (addr_span_ % 4u) != 0u) {
            throw cpptlm::ParamValidationError(
                get_module_type(), "addr_span",
                "addr_span: must be a multiple of 4 in [4, 1024]");
        }
    }

    // op_mode（闭合词表）
    std::string op = "mixed";
    load_param<std::string>("op_mode", op, std::string("mixed"));
    if (op == "read") {
        op_mode_ = OpMode::Read;
    } else if (op == "write") {
        op_mode_ = OpMode::Write;
    } else if (op == "mixed") {
        op_mode_ = OpMode::Mixed;
    } else {
        throw cpptlm::ParamValidationError(get_module_type(), "op_mode",
                                           "op_mode: value must be one of {read, write, mixed}");
    }

    // rng_seed（uint64 全域合法）
    rng_seed_ = 1u;
    (void)load_param_opt<std::uint64_t>("rng_seed", rng_seed_);

    // inject_illegal（bool 默认 false）
    inject_illegal_ = false;
    (void)load_param_opt<bool>("inject_illegal", inject_illegal_);

    // 未知键拒绝
    static const char* const kAllowed[] = {"dut_model", "addr_base", "addr_span",
                                           "op_mode",   "rng_seed", "inject_illegal"};
    for (const auto& item : get_config().items()) {
        bool known = false;
        for (const char* k : kAllowed) {
            if (item.key() == k) {
                known = true;
                break;
            }
        }
        if (!known) {
            throw cpptlm::ParamValidationError(get_module_type(), item.key(),
                                               item.key() + ": unknown parameter key");
        }
    }

    rng_state_ = rng_seed_;
}

}  // namespace tlm_unit::mem_mapped
