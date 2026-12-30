// src/tlm_unit/mem_mapped_reg_block_leaf.cc
// RegBlock behavioral backend（7 态 FSM + 两段式 comb/advance_edge）+ L3 + 条件工厂表。
// 契约真源：ADR-X.27 D27-3 / design.md §6.2。
// 命名空间：tlm_unit::mem_mapped（与 L2 / Backend 同域）。
// 作者 CppTLM Team / 日期 2026-12-30
#include "tlm_unit/mem_mapped_reg_block_backend.hh"

#include "core/param_errors.hh"
#include "core/sim_object.hh"

#include <array>
#include <cstdint>
#include <memory>
#include <string>
#include <string_view>

namespace tlm_unit::mem_mapped {

    namespace {

        constexpr uint32_t kBase = static_cast<uint32_t>(kMemMappedRegBlockWindowBase);
        constexpr unsigned kWinSize = kMemMappedRegBlockWindowSize;
        constexpr uint32_t kWinMask = static_cast<uint32_t>(kWinSize - 1u);
        constexpr unsigned kSizeCode = 2; // log2(DW/8 = 4)

        constexpr bool in_window(uint32_t addr) {
            return (addr & ~kWinMask) == (kBase & ~kWinMask);
        }

        constexpr bool aligned4(uint32_t addr) {
            return (addr & 0x3u) == 0u;
        }

        constexpr uint64_t width_mask(unsigned width) {
            return detail::reg_block_mask(width);
        }

        enum class State { Idle, Rd, RdErr, WrBeat, WrResp, WrErrDrain, WrErrResp };

        class BehavioralBackend final : public MemMappedRegBlockBackend {
        public:
            BehavioralBackend() {
                reset();
            }

            const char* kind() const override {
                return "behavioral";
            }

            void reset() override {
                state_ = State::Idle;
                rd_id_ = 0;
                rd_data_ = 0;
                rd_err_rem_ = 0;
                wr_addr_ = 0;
                wr_id_ = 0;
                rd_se_valid_ = false;
                rd_se_addr_ = 0;
                rd_se_count_ = 0;
                wr_se_valid_ = false;
                wr_se_addr_ = 0;
                wr_se_count_ = 0;
                for (std::size_t i = 0; i < regs_.size(); ++i) {
                    const auto& e = kMemMappedRegBlockTable.entries[i];
                    regs_[i] = static_cast<uint32_t>(e.reset & width_mask(e.width));
                }
            }

            void step(MemMappedRegBlockLeaf& leaf) override {
                FlowSlot<bundles::MemMappedRdReqBundle>& rd_req = leaf.rd_req_slot();
                FlowSlot<bundles::MemMappedRdBeatBundle>& rd_beat = leaf.rd_beat_slot();
                FlowSlot<bundles::MemMappedWrAddrBundle>& wr_addr = leaf.wr_addr_slot();
                FlowSlot<bundles::MemMappedWrBeatBundle>& wr_beat = leaf.wr_beat_slot();
                FlowSlot<bundles::MemMappedWrRespBundle>& wr_resp = leaf.wr_resp_slot();

                const detail::Trunc rd = detail::truncate(rd_req.payload);
                const detail::Trunc wa = detail::truncate(wr_addr.payload);
                const uint32_t wdata =
                    static_cast<uint32_t>(wr_beat.payload.data.read() & 0xFFFFFFFFULL);
                const uint32_t wstrb = static_cast<uint32_t>(wr_beat.payload.wstrb.read() & 0xFULL);
                const bool wlast = wr_beat.payload.last.read();
                const bool rd_beat_ready = rd_beat.ready;
                const bool wr_resp_ready = wr_resp.ready;

                const bool st_idle = (state_ == State::Idle);
                const bool st_rd = (state_ == State::Rd);
                const bool st_rd_err = (state_ == State::RdErr);
                const bool st_wr_beat = (state_ == State::WrBeat);
                const bool st_wr_resp = (state_ == State::WrResp);
                const bool st_wr_err_drain = (state_ == State::WrErrDrain);
                const bool st_wr_err_resp = (state_ == State::WrErrResp);

                // ---- 读请求译码 ----
                const bool rd_base_ok = in_window(rd.addr) && aligned4(rd.addr);
                const uint32_t rd_offset = rd.addr - kBase;
                bool rd_hit = false;
                bool rd_se_match = false;
                uint32_t rd_mux = 0;
                for (std::size_t i = 0; i < regs_.size(); ++i) {
                    const auto& e = kMemMappedRegBlockTable.entries[i];
                    if (rd_base_ok && rd_offset == e.offset) {
                        rd_hit = true;
                        rd_mux = regs_[i] & static_cast<uint32_t>(width_mask(e.width));
                        if (e.read_side_effect) {
                            rd_se_match = true;
                        }
                    }
                }
                const bool rd_legal = rd_base_ok && rd_hit &&
                                      rd.opcode == static_cast<uint32_t>(Opcode::Get) &&
                                      rd.size == kSizeCode && rd.len == 0u &&
                                      rd.burst == static_cast<uint32_t>(Burst::Incr);

                // ---- 写地址译码（当前 addr）----
                const bool wr_base_ok = in_window(wa.addr) && aligned4(wa.addr);
                const uint32_t wr_offset = wa.addr - kBase;
                bool wr_hit_cur = false;
                for (const auto& e : kMemMappedRegBlockTable.entries) {
                    if (wr_base_ok && wr_offset == e.offset) {
                        wr_hit_cur = true;
                        break;
                    }
                }
                const bool wr_op_ok = wa.opcode == static_cast<uint32_t>(Opcode::PutFull) ||
                                      wa.opcode == static_cast<uint32_t>(Opcode::PutPartial);
                const bool wr_legal = wr_base_ok && wr_hit_cur && wr_op_ok &&
                                      wa.size == kSizeCode && wa.len == 0u &&
                                      wa.burst == static_cast<uint32_t>(Burst::Incr);

                // ---- 锁存地址译码（提交拍用）----
                const uint32_t wr_lat_offset = wr_addr_ - kBase;
                bool wr_hit_latched = false;
                bool wr_se_latched = false;
                for (const auto& e : kMemMappedRegBlockTable.entries) {
                    if (wr_lat_offset == e.offset) {
                        wr_hit_latched = true;
                        if (e.write_side_effect) {
                            wr_se_latched = true;
                        }
                        break;
                    }
                }

                // ---- 请求接受（单 outstanding · 读优先）----
                const bool rd_req_ready = st_idle;
                const bool wr_addr_ready = st_idle && !rd_req.valid;
                const bool rd_fire = st_idle && rd_req.valid;
                const bool wr_addr_fire = st_idle && !rd_req.valid && wr_addr.valid;

                // ---- 读应答输出 ----
                const bool rd_err_last = (rd_err_rem_ == 0u);
                const bool rd_beat_valid = st_rd || st_rd_err;
                const uint32_t rd_out_data = st_rd ? rd_data_ : 0u;
                const uint32_t rd_out_resp = st_rd ? static_cast<uint32_t>(Resp::Okay)
                                                   : static_cast<uint32_t>(Resp::SlaveErr);
                const bool rd_out_last = st_rd ? true : rd_err_last;
                const bool rd_beat_fire = rd_beat_valid && rd_beat_ready;

                // ---- 写数据拍 ----
                const bool wr_beat_ready = st_wr_beat || st_wr_err_drain;
                const bool wr_beat_fire = wr_beat_ready && wr_beat.valid;
                const bool wr_commit = wr_beat_fire && st_wr_beat && wlast;
                const bool wr_bad_last = wr_beat_fire && st_wr_beat && !wlast;
                const bool wr_err_drain_done = wr_beat_fire && st_wr_err_drain && wlast;

                // ---- 写应答输出 ----
                const bool wr_resp_valid = st_wr_resp || st_wr_err_resp;
                const uint32_t wr_out_resp = st_wr_resp ? static_cast<uint32_t>(Resp::Okay)
                                                        : static_cast<uint32_t>(Resp::SlaveErr);
                const bool wr_resp_fire = wr_resp_valid && wr_resp_ready;

                // ---- 副作用观测（寄存输出，晚 1 拍）----
                const bool rd_se_fire = rd_fire && rd_legal && rd_se_match;
                const bool wr_se_fire = wr_commit && wr_hit_latched && wr_se_latched && wstrb != 0u;

                // ---- 写回 L2 输出槽 / ready ----
                rd_req.ready = rd_req_ready;
                wr_addr.ready = wr_addr_ready;
                wr_beat.ready = wr_beat_ready;

                rd_beat.valid = rd_beat_valid;
                rd_beat.payload.data.write(rd_out_data);
                rd_beat.payload.resp.write(rd_out_resp);
                rd_beat.payload.corrupt.write(0u);
                rd_beat.payload.id.write(rd_id_);
                rd_beat.payload.last.write(rd_out_last ? 1u : 0u);

                wr_resp.valid = wr_resp_valid;
                wr_resp.payload.resp.write(wr_out_resp);
                wr_resp.payload.corrupt.write(0u);
                wr_resp.payload.id.write(wr_id_);

                // ---- 拍前快照（拍 k）----
                auto beat = MemMappedSlaveLeafBase::LastBeat{};
                beat.valid[MemMappedSlaveLeafBase::kIndexRdReq] = rd_req.valid;
                beat.ready[MemMappedSlaveLeafBase::kIndexRdReq] = rd_req.ready;
                beat.fire[MemMappedSlaveLeafBase::kIndexRdReq] = rd_req.fire();
                beat.valid[MemMappedSlaveLeafBase::kIndexRdBeat] = rd_beat.valid;
                beat.ready[MemMappedSlaveLeafBase::kIndexRdBeat] = rd_beat.ready;
                beat.fire[MemMappedSlaveLeafBase::kIndexRdBeat] = rd_beat.fire();
                beat.valid[MemMappedSlaveLeafBase::kIndexWrAddr] = wr_addr.valid;
                beat.ready[MemMappedSlaveLeafBase::kIndexWrAddr] = wr_addr.ready;
                beat.fire[MemMappedSlaveLeafBase::kIndexWrAddr] = wr_addr.fire();
                beat.valid[MemMappedSlaveLeafBase::kIndexWrBeat] = wr_beat.valid;
                beat.ready[MemMappedSlaveLeafBase::kIndexWrBeat] = wr_beat.ready;
                beat.fire[MemMappedSlaveLeafBase::kIndexWrBeat] = wr_beat.fire();
                beat.valid[MemMappedSlaveLeafBase::kIndexWrResp] = wr_resp.valid;
                beat.ready[MemMappedSlaveLeafBase::kIndexWrResp] = wr_resp.ready;
                beat.fire[MemMappedSlaveLeafBase::kIndexWrResp] = wr_resp.fire();
                beat.rd_req_payload = rd_req.payload;
                beat.rd_beat_payload = rd_beat.payload;
                beat.wr_addr_payload = wr_addr.payload;
                beat.wr_beat_payload = wr_beat.payload;
                beat.wr_resp_payload = wr_resp.payload;
                leaf.set_last_beat(beat);

                RegBlockSidebandSnapshot snap{};
                snap.rd_se_valid = rd_se_valid_;
                snap.rd_se_addr = rd_se_addr_;
                snap.rd_se_count = rd_se_count_;
                snap.wr_se_valid = wr_se_valid_;
                snap.wr_se_addr = wr_se_addr_;
                snap.wr_se_count = wr_se_count_;
                leaf.set_sideband_snapshot(snap);

                // ===================== advance_edge（沿更新）=====================

                // 寄存器写更新（提交拍）
                if (wr_commit) {
                    for (std::size_t i = 0; i < regs_.size(); ++i) {
                        const auto& e = kMemMappedRegBlockTable.entries[i];
                        if (wr_lat_offset != e.offset) {
                            continue;
                        }
                        const uint32_t mask = static_cast<uint32_t>(width_mask(e.width));
                        const uint32_t cur = regs_[i];
                        uint32_t next = cur;
                        if (e.access_code == static_cast<unsigned>(RegBlockAccess::RW)) {
                            uint32_t merged = cur;
                            for (unsigned b = 0; b < 4; ++b) {
                                if ((wstrb & (1u << b)) != 0u) {
                                    const uint32_t lane_mask = 0xFFu << (b * 8u);
                                    merged = (merged & ~lane_mask) | (wdata & lane_mask);
                                }
                            }
                            next = merged & mask;
                        } else if (e.access_code == static_cast<unsigned>(RegBlockAccess::W1C)) {
                            uint32_t wmask = 0;
                            for (unsigned b = 0; b < 4; ++b) {
                                if ((wstrb & (1u << b)) != 0u) {
                                    wmask |= 0xFFu << (b * 8u);
                                }
                            }
                            const uint32_t clear = wdata & wmask & mask;
                            next = cur & ~clear;
                        } else { // RO
                            next = cur;
                        }
                        regs_[i] = next;
                    }
                }

                // 锁存更新
                if (rd_fire) {
                    rd_id_ = rd.id;
                    if (rd_legal) {
                        rd_data_ = rd_mux;
                    }
                    rd_err_rem_ = rd.len;
                } else if (st_rd_err && rd_beat_fire && !rd_err_last) {
                    rd_err_rem_ = rd_err_rem_ - 1u;
                }
                if (wr_addr_fire) {
                    wr_addr_ = wa.addr;
                    wr_id_ = wa.id;
                }

                // SE 观测更新（脉冲 + addr 保持 + count 累计）
                rd_se_valid_ = rd_se_fire;
                if (rd_se_fire) {
                    rd_se_addr_ = rd.addr;
                    ++rd_se_count_;
                }
                wr_se_valid_ = wr_se_fire;
                if (wr_se_fire) {
                    wr_se_addr_ = wr_addr_;
                    ++wr_se_count_;
                }

                // 状态推进
                State next = state_;
                if (rd_fire && rd_legal) {
                    next = State::Rd;
                }
                if (rd_fire && !rd_legal) {
                    next = State::RdErr;
                }
                if (st_rd && rd_beat_fire) {
                    next = State::Idle;
                }
                if (st_rd_err && rd_beat_fire && rd_err_last) {
                    next = State::Idle;
                }
                if (wr_addr_fire && wr_legal) {
                    next = State::WrBeat;
                }
                if (wr_addr_fire && !wr_legal) {
                    next = State::WrErrDrain;
                }
                if (wr_commit) {
                    next = State::WrResp;
                }
                if (wr_bad_last) {
                    next = State::WrErrDrain;
                }
                if (wr_err_drain_done) {
                    next = State::WrErrResp;
                }
                if (st_wr_resp && wr_resp_fire) {
                    next = State::Idle;
                }
                if (st_wr_err_resp && wr_resp_fire) {
                    next = State::Idle;
                }
                state_ = next;
            }

        private:
            State state_ = State::Idle;
            std::array<uint32_t, kMemMappedRegBlockRegCount> regs_{};
            uint32_t rd_id_ = 0;
            uint32_t rd_data_ = 0;
            uint32_t rd_err_rem_ = 0;
            uint32_t wr_addr_ = 0;
            uint32_t wr_id_ = 0;
            bool rd_se_valid_ = false;
            uint32_t rd_se_addr_ = 0;
            uint32_t rd_se_count_ = 0;
            bool wr_se_valid_ = false;
            uint32_t wr_se_addr_ = 0;
            uint32_t wr_se_count_ = 0;
        };

    } // namespace

    // ===================== MemMappedRegBlockLeaf =====================

    MemMappedRegBlockLeaf::MemMappedRegBlockLeaf(const std::string& name, EventQueue* eq)
        : MemMappedSlaveLeafBase(name, eq),
          backend_(create_mem_mapped_reg_block_backend("behavioral")) {
    }

    MemMappedRegBlockLeaf::~MemMappedRegBlockLeaf() = default;

    void MemMappedRegBlockLeaf::tick() {
        if (backend_) {
            backend_->step(*this);
        }
        ++business_ticks_;
    }

    void MemMappedRegBlockLeaf::reset_leaf_state() {
        MemMappedSlaveLeafBase::reset_leaf_state();
        sideband_snapshot_ = RegBlockSidebandSnapshot{};
    }

    void MemMappedRegBlockLeaf::reset_backend() {
        if (backend_) {
            backend_->reset();
        }
    }

    void MemMappedRegBlockLeaf::on_config_loaded() {
        // ① 非 object 拒绝
        if (!get_config().is_object()) {
            throw cpptlm::ParamValidationError(get_module_type(), "backend",
                                               "backend: params must be a JSON object");
        }
        // ② 读入（类型不符由 load_param 抛）
        std::string kind = "behavioral";
        load_param<std::string>("backend", kind, std::string("behavioral"));
        // ③ 枚举白名单
        if (kind != "behavioral" && kind != "cpphdl") {
            throw cpptlm::ParamValidationError(
                get_module_type(), "backend", "backend: value must be one of {behavioral, cpphdl}");
        }
        // ④ 9 个保留键显式拒绝（键存在即抛）
        static const char* const kReserved[] = {"window_base", "window_size", "words",
                                                "addr_width",  "id_width",    "data_width",
                                                "strb_width",  "type",        "mem_type"};
        for (const char* key : kReserved) {
            if (get_config().contains(key)) {
                throw cpptlm::ParamValidationError(
                    get_module_type(), key,
                    std::string(key) + ": reserved key is not accepted by this leaf");
            }
        }
        // ⑤ 未知键白名单（仅 backend）
        for (const auto& item : get_config().items()) {
            if (item.key() != "backend") {
                throw cpptlm::ParamValidationError(get_module_type(), item.key(),
                                                   item.key() + ": unknown parameter key");
            }
        }
        // ⑥ 工厂存在性
        if (!has_mem_mapped_reg_block_backend(kind.c_str())) {
            throw cpptlm::ParamValidationError(
                get_module_type(), "backend",
                "backend: no such backend is compiled into this build");
        }
        const char* current = backend_ ? backend_->kind() : "behavioral";
        // ⑦ 同 kind 直接返回（不重建、保状态，即使已 tick）
        if (kind == current) {
            return;
        }
        // ⑧ 异 kind 且已有业务拍 ⇒ 抛（原状态不变，旧实例可继续跑）
        if (business_ticks_ > 0) {
            throw cpptlm::ParamValidationError(
                get_module_type(), "backend",
                "backend: cannot switch backend after the leaf has started ticking");
        }
        // ⑨ 异 kind 且未 tick：先构造临时对象成功再替换（强异常安全）
        auto fresh = create_mem_mapped_reg_block_backend(kind);
        if (!fresh) {
            throw cpptlm::ParamValidationError(get_module_type(), "backend",
                                               "backend: factory returned no backend");
        }
        backend_ = std::move(fresh);
    }

    // ===================== 工厂 =====================

#if defined(CPPTLM_WITH_MEM_MAPPED_CPPHDL_BRIDGE)
    std::unique_ptr<MemMappedRegBlockBackend> create_mem_mapped_reg_block_cpphdl_backend();
#endif

    bool has_mem_mapped_reg_block_backend(const char* kind) {
        if (kind == nullptr) {
            return false;
        }
        const std::string_view k(kind);
        if (k == "behavioral") {
            return true;
        }
#if defined(CPPTLM_WITH_MEM_MAPPED_CPPHDL_BRIDGE)
        if (k == "cpphdl") {
            return true;
        }
#endif
        return false;
    }

    std::unique_ptr<MemMappedRegBlockBackend>
    create_mem_mapped_reg_block_backend(const std::string& kind) {
        if (kind == "behavioral") {
            return std::make_unique<BehavioralBackend>();
        }
#if defined(CPPTLM_WITH_MEM_MAPPED_CPPHDL_BRIDGE)
        if (kind == "cpphdl") {
            return create_mem_mapped_reg_block_cpphdl_backend();
        }
#endif
        return nullptr;
    }

} // namespace tlm_unit::mem_mapped
