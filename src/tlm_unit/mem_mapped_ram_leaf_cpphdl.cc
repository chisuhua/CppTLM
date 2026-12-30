// src/tlm_unit/mem_mapped_ram_leaf_cpphdl.cc
// CppHdlBackend：驱动 CppHDL ChMemMappedRamSlave（独立 target，C++23，CppHDL/LLVM 全 PRIVATE）。
// 契约真源：ADR-X.26 D26-3 / design.md §7（每拍固定 6 项动作 + 1+1 复位 + ctx_swap 生命周期）。
// 功能描述：PIMPL 桥接 CppHDL 周期模型，与 BehavioralBackend 同端口同拍前快照。
// 作者 CppTLM Team / 日期 2026-12-29
#include "tlm_unit/mem_mapped_backend.hh"

#include "ch-dev/ch_mem_mapped_ram_slave.h"
#include "ch.hpp"
#include "simulator.h"

#include <cstdint>
#include <memory>
#include <string>

namespace tlm_unit::mem_mapped {

    namespace {

        namespace canonical = ch::interconnect::canonical;

        // ---- canonical 字段宽度/编码对齐（design §7 桥接常量对齐）----
        static_assert(canonical::kOpcodeWidth == kOpcodeWidth);
        static_assert(canonical::kRespWidth == kRespWidth);
        static_assert(canonical::kBurstWidth == kBurstWidth);
        static_assert(canonical::kSizeWidth == kSizeWidth);
        static_assert(canonical::kLenWidth == kLenWidth);
        static_assert(canonical::kOpGet == static_cast<unsigned>(Opcode::Get));
        static_assert(canonical::kOpPutFull == static_cast<unsigned>(Opcode::PutFull));
        static_assert(canonical::kOpPutPartial == static_cast<unsigned>(Opcode::PutPartial));
        static_assert(canonical::kRespOkay == static_cast<unsigned>(Resp::Okay));
        static_assert(canonical::kRespSlaveErr == static_cast<unsigned>(Resp::SlaveErr));
        static_assert(canonical::kBurstIncr == static_cast<unsigned>(Burst::Incr));

        // ---- D2 canonical 对齐（ADR-X.27 D27-5 / design §8）----
        // 10 个已建模编码值（3 Opcode + 6 Resp + 1 Burst）
        static_assert(canonical::kRespExOkay == static_cast<unsigned>(Resp::ExOkay));
        static_assert(canonical::kRespDecErr == static_cast<unsigned>(Resp::DecErr));
        static_assert(canonical::kRespRetry == static_cast<unsigned>(Resp::Retry));
        static_assert(canonical::kRespDenied == static_cast<unsigned>(Resp::Denied));
        consteval bool ram_leaf_d2_unmodeled_codes_ok() {
            const bool modeled_op_ok = canonical::kOpHint != canonical::kOpGet &&
                                       canonical::kOpHint != canonical::kOpPutFull &&
                                       canonical::kOpHint != canonical::kOpPutPartial &&
                                       canonical::kOpArithmetic != canonical::kOpGet &&
                                       canonical::kOpArithmetic != canonical::kOpPutFull &&
                                       canonical::kOpArithmetic != canonical::kOpPutPartial &&
                                       canonical::kOpLogical != canonical::kOpGet &&
                                       canonical::kOpLogical != canonical::kOpPutFull &&
                                       canonical::kOpLogical != canonical::kOpPutPartial;
            const bool unmodeled_op_distinct = canonical::kOpHint != canonical::kOpArithmetic &&
                                               canonical::kOpHint != canonical::kOpLogical &&
                                               canonical::kOpArithmetic != canonical::kOpLogical;
            const bool modeled_burst_ok = canonical::kBurstFixed != canonical::kBurstIncr &&
                                          canonical::kBurstWrap != canonical::kBurstIncr &&
                                          canonical::kBurstReserved != canonical::kBurstIncr;
            const bool unmodeled_burst_distinct =
                canonical::kBurstFixed != canonical::kBurstWrap &&
                canonical::kBurstFixed != canonical::kBurstReserved &&
                canonical::kBurstWrap != canonical::kBurstReserved;
            const bool reserved_ranges_ok =
                canonical::kOpReservedFirst > canonical::kOpLogical &&
                canonical::kOpReservedLast < (uint64_t{1} << canonical::kOpcodeWidth) &&
                canonical::kRespReservedFirst > canonical::kRespDenied &&
                canonical::kRespReservedFirst < (uint64_t{1} << canonical::kRespWidth);
            return modeled_op_ok && unmodeled_op_distinct && modeled_burst_ok &&
                   unmodeled_burst_distinct && reserved_ranges_ok;
        }
        static_assert(ram_leaf_d2_unmodeled_codes_ok(),
                      "D2 canonical unmodeled opcode/burst collision");

        // 字段布局断言（不使用 sizeof/offsetof）
        constexpr auto d2_rd_req_layout =
            ch::core::get_bundle_layout<canonical::MemMappedRdReq<32, 4>>();
        constexpr auto d2_rd_beat_layout =
            ch::core::get_bundle_layout<canonical::MemMappedRdBeat<32, 4>>();
        constexpr auto d2_wr_addr_layout =
            ch::core::get_bundle_layout<canonical::MemMappedWrAddr<32, 4>>();
        constexpr auto d2_wr_beat_layout =
            ch::core::get_bundle_layout<canonical::MemMappedWrBeat<32, 4>>();
        constexpr auto d2_wr_resp_layout =
            ch::core::get_bundle_layout<canonical::MemMappedWrResp<4>>();
        static_assert(std::tuple_size_v<decltype(d2_rd_req_layout)> == 6);
        static_assert(std::tuple_size_v<decltype(d2_rd_beat_layout)> == 5);
        static_assert(std::tuple_size_v<decltype(d2_wr_addr_layout)> == 6);
        static_assert(std::tuple_size_v<decltype(d2_wr_beat_layout)> == 3);
        static_assert(std::tuple_size_v<decltype(d2_wr_resp_layout)> == 3);
        static_assert(std::get<0>(d2_rd_req_layout).offset == 0 &&
                      std::get<0>(d2_rd_req_layout).width == 32);
        static_assert(std::get<1>(d2_rd_req_layout).offset == 32 &&
                      std::get<1>(d2_rd_req_layout).width == 4);
        static_assert(std::get<2>(d2_rd_req_layout).offset == 36 &&
                      std::get<2>(d2_rd_req_layout).width == 3);
        static_assert(std::get<3>(d2_rd_req_layout).offset == 39 &&
                      std::get<3>(d2_rd_req_layout).width == 8);
        static_assert(std::get<4>(d2_rd_req_layout).offset == 47 &&
                      std::get<4>(d2_rd_req_layout).width == 2);
        static_assert(std::get<5>(d2_rd_req_layout).offset == 49 &&
                      std::get<5>(d2_rd_req_layout).width == 4);
        static_assert(std::get<0>(d2_rd_beat_layout).offset == 0 &&
                      std::get<0>(d2_rd_beat_layout).width == 32);
        static_assert(std::get<1>(d2_rd_beat_layout).offset == 32 &&
                      std::get<1>(d2_rd_beat_layout).width == 3);
        static_assert(std::get<2>(d2_rd_beat_layout).offset == 35 &&
                      std::get<2>(d2_rd_beat_layout).width == 1);
        static_assert(std::get<3>(d2_rd_beat_layout).offset == 36 &&
                      std::get<3>(d2_rd_beat_layout).width == 4);
        static_assert(std::get<4>(d2_rd_beat_layout).offset == 40 &&
                      std::get<4>(d2_rd_beat_layout).width == 1);
        static_assert(std::get<0>(d2_wr_addr_layout).offset == 0 &&
                      std::get<0>(d2_wr_addr_layout).width == 32);
        static_assert(std::get<5>(d2_wr_addr_layout).offset == 49 &&
                      std::get<5>(d2_wr_addr_layout).width == 4);
        static_assert(std::get<0>(d2_wr_beat_layout).offset == 0 &&
                      std::get<0>(d2_wr_beat_layout).width == 32);
        static_assert(std::get<1>(d2_wr_beat_layout).offset == 32 &&
                      std::get<1>(d2_wr_beat_layout).width == 4);
        static_assert(std::get<2>(d2_wr_beat_layout).offset == 36 &&
                      std::get<2>(d2_wr_beat_layout).width == 1);
        static_assert(std::get<0>(d2_wr_resp_layout).offset == 0 &&
                      std::get<0>(d2_wr_resp_layout).width == 3);
        static_assert(std::get<1>(d2_wr_resp_layout).offset == 3 &&
                      std::get<1>(d2_wr_resp_layout).width == 1);
        static_assert(std::get<2>(d2_wr_resp_layout).offset == 4 &&
                      std::get<2>(d2_wr_resp_layout).width == 4);
        static_assert(ch::core::get_bundle_width<canonical::MemMappedRdReq<32, 4>>() == 53);
        static_assert(ch::core::get_bundle_width<canonical::MemMappedRdBeat<32, 4>>() == 41);
        static_assert(ch::core::get_bundle_width<canonical::MemMappedWrAddr<32, 4>>() == 53);
        static_assert(ch::core::get_bundle_width<canonical::MemMappedWrBeat<32, 4>>() == 37);
        static_assert(ch::core::get_bundle_width<canonical::MemMappedWrResp<4>>() == 8);

        using RamT = ch::ch_device<ch::ch_dev::ChMemMappedRamSlave<
            kAddrWidth, kIdWidth, kDataWidth, kStrbWidth, kWords, kWindowBase, kWindowSize>>;

        class CppHdlBackend final : public MemMappedBackend {
        public:
            CppHdlBackend();
            ~CppHdlBackend() override;

            const char* kind() const override {
                return "cpphdl";
            }
            void reset() override;
            void step(MemMappedSlaveLeafBase& leaf) override;

        private:
            struct Impl;
            std::unique_ptr<Impl> impl_;
        };

        struct CppHdlBackend::Impl {
            // 成员顺序：device_ 在前、simulator_ 在后 ⇒ 逆序析构时 simulator 先于 device。
            RamT device_;
            std::unique_ptr<ch::Simulator> simulator_;

            Impl() {
                // 构造 simulator 必须在 device 的 context 内（保护线程局部 ctx_curr_）
                ch::core::ctx_swap g(device_.context());
                simulator_ = std::make_unique<ch::Simulator>(device_.context());
                simulator_->set_jit_enabled(false); // 后续拍走解释器（构造期已尝试一次 JIT）
                do_reset_sequence();
            }

            ~Impl() {
                // 析构 simulator 必须在 device 的 context 内（非 LIFO 多实例不留悬垂）
                ch::core::ctx_swap g(device_.context());
                simulator_.reset();
            }

            /// 固定拍数复位：输入面全拉空闲 → rst_n=0 恰好 1 tick → rst_n=1 恰好 1 tick →
            /// eval_combinational（复位期间不得因残留输入产生新响应）。
            void do_reset_sequence() {
                ch::core::ctx_swap g(device_.context());
                auto& io = device_.io();
                auto& u = io.up;
                simulator_->set_input_value(io.rst_n, 0);
                simulator_->set_input_value(io.direct_we, 0);
                simulator_->set_input_value(io.direct_addr, 0);
                simulator_->set_input_value(io.direct_data, 0);
                simulator_->set_input_value(u.rd_req_valid, 0);
                simulator_->set_input_value(u.wr_addr_valid, 0);
                simulator_->set_input_value(u.wr_beat_valid, 0);
                simulator_->set_input_value(u.rd_req_addr, 0);
                simulator_->set_input_value(u.rd_req_opcode, 0);
                simulator_->set_input_value(u.rd_req_size, 0);
                simulator_->set_input_value(u.rd_req_len, 0);
                simulator_->set_input_value(u.rd_req_burst, 0);
                simulator_->set_input_value(u.rd_req_id, 0);
                simulator_->set_input_value(u.wr_addr_addr, 0);
                simulator_->set_input_value(u.wr_addr_opcode, 0);
                simulator_->set_input_value(u.wr_addr_size, 0);
                simulator_->set_input_value(u.wr_addr_len, 0);
                simulator_->set_input_value(u.wr_addr_burst, 0);
                simulator_->set_input_value(u.wr_addr_id, 0);
                simulator_->set_input_value(u.wr_beat_data, 0);
                simulator_->set_input_value(u.wr_beat_wstrb, 0);
                simulator_->set_input_value(u.wr_beat_last, 0);
                simulator_->set_input_value(u.rd_beat_ready, 0);
                simulator_->set_input_value(u.wr_resp_ready, 0);
                simulator_->tick();
                simulator_->set_input_value(io.rst_n, 1);
                simulator_->tick();
                simulator_->eval_combinational();
            }

            static uint64_t pv(const ch::Simulator& sim, auto& port) {
                return static_cast<uint64_t>(sim.get_port_value(port));
            }
        };

        CppHdlBackend::CppHdlBackend() : impl_(std::make_unique<Impl>()) {
        }
        CppHdlBackend::~CppHdlBackend() = default;

        void CppHdlBackend::reset() {
            impl_->do_reset_sequence();
        }

        void CppHdlBackend::step(MemMappedSlaveLeafBase& leaf) {
            Impl& impl = *impl_;
            ch::Simulator& sim = *impl.simulator_;
            auto& io = impl.device_.io();
            auto& u = io.up;

            // ① 驱输入：L2 槽 → ch_in（rst_n=1；direct_*=0；OUT ready 取自 L2）
            const auto& rd_req = leaf.rd_req_slot();
            const auto& rd_beat = leaf.rd_beat_slot();
            const auto& wr_addr = leaf.wr_addr_slot();
            const auto& wr_beat = leaf.wr_beat_slot();
            const auto& wr_resp = leaf.wr_resp_slot();

            sim.set_input_value(io.rst_n, 1u);
            sim.set_input_value(io.direct_we, 0u);
            sim.set_input_value(io.direct_addr, 0u);
            sim.set_input_value(io.direct_data, 0u);

            // 桥接侧显式位宽截断（与 L2 detail::truncate 同口径：线宽截断后再驱动/判定）
            const uint64_t rd_addr_bits =
                static_cast<uint64_t>(rd_req.payload.addr.read()) & 0xFFFFFFFFULL;
            const uint64_t rd_opcode_bits =
                static_cast<uint64_t>(rd_req.payload.opcode.read()) & 0xFULL;
            const uint64_t rd_size_bits =
                static_cast<uint64_t>(rd_req.payload.size.read()) & 0x7ULL;
            const uint64_t rd_len_bits = static_cast<uint64_t>(rd_req.payload.len.read()) & 0xFFULL;
            const uint64_t rd_burst_bits =
                static_cast<uint64_t>(rd_req.payload.burst.read()) & 0x3ULL;
            const uint64_t rd_id_bits = static_cast<uint64_t>(rd_req.payload.id.read()) & 0xFULL;

            sim.set_input_value(u.rd_req_addr, rd_addr_bits);
            sim.set_input_value(u.rd_req_opcode, rd_opcode_bits);
            sim.set_input_value(u.rd_req_size, rd_size_bits);
            sim.set_input_value(u.rd_req_len, rd_len_bits);
            sim.set_input_value(u.rd_req_burst, rd_burst_bits);
            sim.set_input_value(u.rd_req_id, rd_id_bits);
            sim.set_input_value(u.rd_req_valid, rd_req.valid ? 1u : 0u);
            sim.set_input_value(u.rd_beat_ready, rd_beat.ready ? 1u : 0u);

            const uint64_t wr_addr_bits =
                static_cast<uint64_t>(wr_addr.payload.addr.read()) & 0xFFFFFFFFULL;
            const uint64_t wr_opcode_bits =
                static_cast<uint64_t>(wr_addr.payload.opcode.read()) & 0xFULL;
            const uint64_t wr_size_bits =
                static_cast<uint64_t>(wr_addr.payload.size.read()) & 0x7ULL;
            const uint64_t wr_len_bits =
                static_cast<uint64_t>(wr_addr.payload.len.read()) & 0xFFULL;
            const uint64_t wr_burst_bits =
                static_cast<uint64_t>(wr_addr.payload.burst.read()) & 0x3ULL;
            const uint64_t wr_id_bits = static_cast<uint64_t>(wr_addr.payload.id.read()) & 0xFULL;

            sim.set_input_value(u.wr_addr_addr, wr_addr_bits);
            sim.set_input_value(u.wr_addr_opcode, wr_opcode_bits);
            sim.set_input_value(u.wr_addr_size, wr_size_bits);
            sim.set_input_value(u.wr_addr_len, wr_len_bits);
            sim.set_input_value(u.wr_addr_burst, wr_burst_bits);
            sim.set_input_value(u.wr_addr_id, wr_id_bits);
            sim.set_input_value(u.wr_addr_valid, wr_addr.valid ? 1u : 0u);

            sim.set_input_value(u.wr_beat_data,
                                static_cast<uint64_t>(wr_beat.payload.data.read()) & 0xFFFFFFFFULL);
            sim.set_input_value(u.wr_beat_wstrb,
                                static_cast<uint64_t>(wr_beat.payload.wstrb.read()) & 0xFULL);
            sim.set_input_value(u.wr_beat_last, wr_beat.payload.last.read() ? 1u : 0u);
            sim.set_input_value(u.wr_beat_valid, wr_beat.valid ? 1u : 0u);

            sim.set_input_value(u.wr_resp_ready, wr_resp.ready ? 1u : 0u);

            // ② 组合求值
            sim.eval_combinational();

            // ③ 采样 5 流 + 写回 L2 叶子字段（ready / OUT valid / OUT payload）
            FlowSlot<bundles::MemMappedRdReqBundle>& rd_req_w = leaf.rd_req_slot();
            FlowSlot<bundles::MemMappedRdBeatBundle>& rd_beat_w = leaf.rd_beat_slot();
            FlowSlot<bundles::MemMappedWrAddrBundle>& wr_addr_w = leaf.wr_addr_slot();
            FlowSlot<bundles::MemMappedWrBeatBundle>& wr_beat_w = leaf.wr_beat_slot();
            FlowSlot<bundles::MemMappedWrRespBundle>& wr_resp_w = leaf.wr_resp_slot();

            rd_req_w.ready = Impl::pv(sim, u.rd_req_ready) != 0u;
            rd_beat_w.valid = Impl::pv(sim, u.rd_beat_valid) != 0u;
            rd_beat_w.payload.data.write(static_cast<uint32_t>(Impl::pv(sim, u.rd_beat_data)));
            rd_beat_w.payload.resp.write(static_cast<uint32_t>(Impl::pv(sim, u.rd_beat_resp)));
            rd_beat_w.payload.corrupt.write(Impl::pv(sim, u.rd_beat_corrupt) != 0u);
            rd_beat_w.payload.id.write(static_cast<uint32_t>(Impl::pv(sim, u.rd_beat_id)));
            rd_beat_w.payload.last.write(Impl::pv(sim, u.rd_beat_last) != 0u);

            wr_addr_w.ready = Impl::pv(sim, u.wr_addr_ready) != 0u;
            wr_beat_w.ready = Impl::pv(sim, u.wr_beat_ready) != 0u;

            wr_resp_w.valid = Impl::pv(sim, u.wr_resp_valid) != 0u;
            wr_resp_w.payload.resp.write(static_cast<uint32_t>(Impl::pv(sim, u.wr_resp_resp)));
            wr_resp_w.payload.corrupt.write(Impl::pv(sim, u.wr_resp_corrupt) != 0u);
            wr_resp_w.payload.id.write(static_cast<uint32_t>(Impl::pv(sim, u.wr_resp_id)));

            // 拍前不可变快照（拍 k）
            auto beat = MemMappedSlaveLeafBase::LastBeat{};
            beat.valid[MemMappedSlaveLeafBase::kIndexRdReq] = rd_req_w.valid;
            beat.ready[MemMappedSlaveLeafBase::kIndexRdReq] = rd_req_w.ready;
            beat.fire[MemMappedSlaveLeafBase::kIndexRdReq] = rd_req_w.fire();
            beat.valid[MemMappedSlaveLeafBase::kIndexRdBeat] = rd_beat_w.valid;
            beat.ready[MemMappedSlaveLeafBase::kIndexRdBeat] = rd_beat_w.ready;
            beat.fire[MemMappedSlaveLeafBase::kIndexRdBeat] = rd_beat_w.fire();
            beat.valid[MemMappedSlaveLeafBase::kIndexWrAddr] = wr_addr_w.valid;
            beat.ready[MemMappedSlaveLeafBase::kIndexWrAddr] = wr_addr_w.ready;
            beat.fire[MemMappedSlaveLeafBase::kIndexWrAddr] = wr_addr_w.fire();
            beat.valid[MemMappedSlaveLeafBase::kIndexWrBeat] = wr_beat_w.valid;
            beat.ready[MemMappedSlaveLeafBase::kIndexWrBeat] = wr_beat_w.ready;
            beat.fire[MemMappedSlaveLeafBase::kIndexWrBeat] = wr_beat_w.fire();
            beat.valid[MemMappedSlaveLeafBase::kIndexWrResp] = wr_resp_w.valid;
            beat.ready[MemMappedSlaveLeafBase::kIndexWrResp] = wr_resp_w.ready;
            beat.fire[MemMappedSlaveLeafBase::kIndexWrResp] = wr_resp_w.fire();
            beat.rd_req_payload = rd_req_w.payload;
            beat.rd_beat_payload = rd_beat_w.payload;
            beat.wr_addr_payload = wr_addr_w.payload;
            beat.wr_beat_payload = wr_beat_w.payload;
            beat.wr_resp_payload = wr_resp_w.payload;
            leaf.set_last_beat(beat);

            // ④ 时序推进恰好 1 次；⑤ 不清槽（环境字段由夹具维护）
            sim.tick();
        }

    } // namespace

    std::unique_ptr<MemMappedBackend> create_mem_mapped_cpphdl_backend() {
        return std::make_unique<CppHdlBackend>();
    }

} // namespace tlm_unit::mem_mapped
