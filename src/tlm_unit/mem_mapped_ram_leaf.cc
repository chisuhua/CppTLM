// src/tlm_unit/mem_mapped_ram_leaf.cc
// BehavioralBackend（7 态 FSM + 两段式 comb/advance_edge）+ L3 + 编译期条件工厂表。
// 契约真源：docs/adr/ADR-X.26-stream-bundle-leaf-layer.md +
// docs/architecture/21-stream-bundle-leaf-design.md 命名空间：全局 `tlm_unit::mem_mapped`（与 L2 /
// Backend 头同域）。 作者 CppTLM Team / 日期 2026-12-29
#include "tlm_unit/mem_mapped_ram_leaf.hh"

#include "core/param_errors.hh"
#include "core/sim_object.hh"

#include <cstdint>
#include <string>
#include <string_view>

namespace tlm_unit::mem_mapped {

    // ===================== BehavioralBackend =====================

    class BehavioralBackend final : public MemMappedBackend {
    public:
        const char* kind() const override {
            return "behavioral";
        }

        void reset() override {
            state_ = State::Idle;
            rd_id_ = 0;
            rd_addr_ = 0;
            rd_err_rem_ = 0;
            wr_id_ = 0;
            wr_addr_ = 0;
            // ⛔ RAM 保留：复位与同 kind set_config 均不清 RAM 内容（doc21 §6）。
        }

        void step(MemMappedSlaveLeafBase& leaf) override {
            // ===== comb：只由拍前状态算输出 / 合法性 / fire（不改状态） =====
            const bool idle = (state_ == State::Idle);
            const bool rd_req_valid = leaf.rd_req_slot().valid;

            leaf.rd_req_slot().ready = idle;
            leaf.wr_addr_slot().ready = idle && !rd_req_valid; // 读优先：rd_req 非法时也优先读
            leaf.wr_beat_slot().ready = (state_ == State::WrBeat) || (state_ == State::WrErrDrain);

            const bool rd_beat_valid = (state_ == State::Rd) || (state_ == State::RdErr);
            const bool wr_resp_valid = (state_ == State::WrResp) || (state_ == State::WrErrResp);
            leaf.rd_beat_slot().valid = rd_beat_valid;
            leaf.wr_resp_slot().valid = wr_resp_valid;

            // 读输出 payload
            if (state_ == State::Rd) {
                auto& p = leaf.rd_beat_slot().payload;
                p.data.write(ram_[rd_addr_ >> 2]);
                p.resp.write(static_cast<uint32_t>(tlm_unit::mem_mapped::Resp::Okay));
                p.corrupt.write(false);
                p.id.write(rd_id_);
                p.last.write(true);
            } else if (state_ == State::RdErr) {
                auto& p = leaf.rd_beat_slot().payload;
                p.data.write(0u);
                p.resp.write(static_cast<uint32_t>(tlm_unit::mem_mapped::Resp::SlaveErr));
                p.corrupt.write(false);
                p.id.write(rd_id_);
                // rd_err_rem_ 含本拍 ⇒ 本拍是末拍当 rem<=1
                p.last.write(rd_err_rem_ <= 1u);
            }

            // 写响应 payload
            if (state_ == State::WrResp || state_ == State::WrErrResp) {
                auto& p = leaf.wr_resp_slot().payload;
                p.resp.write(static_cast<uint32_t>(state_ == State::WrResp
                                                       ? tlm_unit::mem_mapped::Resp::Okay
                                                       : tlm_unit::mem_mapped::Resp::SlaveErr));
                p.corrupt.write(false);
                p.id.write(wr_id_);
            }

            // ===== 拍前快照（拍 k，不可变） =====
            auto beat = MemMappedSlaveLeafBase::LastBeat{};
            beat.valid[MemMappedSlaveLeafBase::kIndexRdReq] = leaf.rd_req_slot().valid;
            beat.ready[MemMappedSlaveLeafBase::kIndexRdReq] = leaf.rd_req_slot().ready;
            beat.fire[MemMappedSlaveLeafBase::kIndexRdReq] = leaf.rd_req_slot().fire();
            beat.valid[MemMappedSlaveLeafBase::kIndexRdBeat] = leaf.rd_beat_slot().valid;
            beat.ready[MemMappedSlaveLeafBase::kIndexRdBeat] = leaf.rd_beat_slot().ready;
            beat.fire[MemMappedSlaveLeafBase::kIndexRdBeat] = leaf.rd_beat_slot().fire();
            beat.valid[MemMappedSlaveLeafBase::kIndexWrAddr] = leaf.wr_addr_slot().valid;
            beat.ready[MemMappedSlaveLeafBase::kIndexWrAddr] = leaf.wr_addr_slot().ready;
            beat.fire[MemMappedSlaveLeafBase::kIndexWrAddr] = leaf.wr_addr_slot().fire();
            beat.valid[MemMappedSlaveLeafBase::kIndexWrBeat] = leaf.wr_beat_slot().valid;
            beat.ready[MemMappedSlaveLeafBase::kIndexWrBeat] = leaf.wr_beat_slot().ready;
            beat.fire[MemMappedSlaveLeafBase::kIndexWrBeat] = leaf.wr_beat_slot().fire();
            beat.valid[MemMappedSlaveLeafBase::kIndexWrResp] = leaf.wr_resp_slot().valid;
            beat.ready[MemMappedSlaveLeafBase::kIndexWrResp] = leaf.wr_resp_slot().ready;
            beat.fire[MemMappedSlaveLeafBase::kIndexWrResp] = leaf.wr_resp_slot().fire();
            beat.rd_req_payload = leaf.rd_req_slot().payload;
            beat.rd_beat_payload = leaf.rd_beat_slot().payload;
            beat.wr_addr_payload = leaf.wr_addr_slot().payload;
            beat.wr_beat_payload = leaf.wr_beat_slot().payload;
            beat.wr_resp_payload = leaf.wr_resp_slot().payload;
            leaf.set_last_beat(beat);

            // ===== advance_edge：沿更新（状态 / 锁存 / RAM 提交） =====
            const detail::Trunc rd_req = detail::truncate(leaf.rd_req_slot().payload);
            const detail::Trunc wr_addr = detail::truncate(leaf.wr_addr_slot().payload);
            const bool rd_req_fire = leaf.rd_req_slot().fire();
            const bool wr_addr_fire = leaf.wr_addr_slot().fire();
            const bool wr_beat_fire = leaf.wr_beat_slot().fire();
            const bool rd_beat_fire = leaf.rd_beat_slot().fire();
            const bool wr_resp_fire = leaf.wr_resp_slot().fire();
            const bool wr_beat_last = leaf.wr_beat_slot().payload.last.read() != 0;

            if (state_ == State::Idle) {
                if (rd_req_fire) {
                    if (detail::rd_legal(rd_req)) {
                        state_ = State::Rd;
                        rd_id_ = rd_req.id;
                        rd_addr_ = rd_req.addr;
                    } else {
                        state_ = State::RdErr;
                        rd_id_ = rd_req.id;
                        rd_err_rem_ = rd_req.len + 1u; // len+1 拍（len=0 ⇒ 1 拍）
                    }
                } else if (wr_addr_fire) {
                    if (detail::wr_legal(wr_addr)) {
                        state_ = State::WrBeat;
                        wr_id_ = wr_addr.id;
                        wr_addr_ = wr_addr.addr;
                    } else {
                        state_ = State::WrErrDrain;
                        wr_id_ = wr_addr.id;
                    }
                }
            } else if (state_ == State::Rd) {
                if (rd_beat_fire) {
                    state_ = State::Idle;
                }
            } else if (state_ == State::RdErr) {
                if (rd_beat_fire) {
                    if (rd_err_rem_ > 0u) {
                        --rd_err_rem_;
                    }
                    if (rd_err_rem_ == 0u) {
                        state_ = State::Idle;
                    }
                }
            } else if (state_ == State::WrBeat) {
                if (wr_beat_fire) {
                    if (wr_beat_last) {
                        commit_wr_beat(leaf);
                        state_ = State::WrResp;
                    } else {
                        // 首拍 last=0 ⇒ 不提交，转排空（全程不写 RAM）
                        state_ = State::WrErrDrain;
                    }
                }
            } else if (state_ == State::WrErrDrain) {
                // 只按 wr_beat.last 结束（与 len 无关）；全程不写 RAM
                if (wr_beat_fire && wr_beat_last) {
                    state_ = State::WrErrResp;
                }
            } else if (state_ == State::WrResp || state_ == State::WrErrResp) {
                if (wr_resp_fire) {
                    state_ = State::Idle;
                }
            }
        }

    private:
        enum class State { Idle, Rd, RdErr, WrBeat, WrResp, WrErrDrain, WrErrResp };

        /// 按 wstrb 逐 lane 提交一个写拍（bit i 使能第 i 字节）。
        void commit_wr_beat(MemMappedSlaveLeafBase& leaf) {
            uint32_t word = ram_[wr_addr_ >> 2];
            const uint32_t data =
                static_cast<uint32_t>(leaf.wr_beat_slot().payload.data.read() & 0xFFFFFFFFULL);
            const uint32_t strb =
                static_cast<uint32_t>(leaf.wr_beat_slot().payload.wstrb.read() & 0xFULL);
            for (uint32_t lane = 0; lane < 4u; ++lane) {
                if (strb & (1u << lane)) {
                    const uint32_t mask = 0xFFu << (lane * 8u);
                    word = (word & ~mask) | (data & mask);
                }
            }
            ram_[wr_addr_ >> 2] = word;
        }

        State state_ = State::Idle;
        uint32_t ram_[tlm_unit::mem_mapped::kWords] = {}; // 4 字节 bank × 256 字（小端）
        uint32_t rd_id_ = 0;
        uint32_t rd_addr_ = 0;
        uint32_t rd_err_rem_ = 0;
        uint32_t wr_id_ = 0;
        uint32_t wr_addr_ = 0;
    };

    // ===================== L3 =====================

    MemMappedRamLeaf::MemMappedRamLeaf(const std::string& name, EventQueue* eq)
        : MemMappedSlaveLeafBase(name, eq), backend_(create_mem_mapped_backend("behavioral")) {
        // 构造期默认 behavioral 就位（无 params 也可用；AC-4 三路径之一）
    }

    void MemMappedRamLeaf::tick() {
        if (backend_) {
            backend_->step(*this);
        }
        ++business_ticks_;
    }

    void MemMappedRamLeaf::reset_backend() {
        if (backend_) {
            backend_->reset();
        }
    }

    void MemMappedRamLeaf::on_config_loaded() {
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
        if (!has_backend(kind.c_str())) {
            throw cpptlm::ParamValidationError(
                get_module_type(), "backend",
                "backend: no such backend is compiled into this build");
        }
        const char* current = backend_ ? backend_->kind() : "behavioral";
        // ⑦ 同 kind 直接返回（不重建、保 RAM，即使已 tick）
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
        auto fresh = create_mem_mapped_backend(kind);
        if (!fresh) {
            throw cpptlm::ParamValidationError(get_module_type(), "backend",
                                               "backend: factory returned no backend");
        }
        backend_ = std::move(fresh);
    }

    // ===================== 工厂 =====================

#if defined(CPPTLM_WITH_MEM_MAPPED_CPPHDL_BRIDGE)
    // 外部链接函数：拉入桥接 .o（⛔ 禁止静态初始化自注册，STATIC 归档可能死剥离）
    std::unique_ptr<MemMappedBackend> create_mem_mapped_cpphdl_backend();
#endif

    bool has_backend(const char* kind) {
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

    std::unique_ptr<MemMappedBackend> create_mem_mapped_backend(const std::string& kind) {
        if (kind == "behavioral") {
            return std::make_unique<BehavioralBackend>();
        }
#if defined(CPPTLM_WITH_MEM_MAPPED_CPPHDL_BRIDGE)
        if (kind == "cpphdl") {
            return create_mem_mapped_cpphdl_backend();
        }
#endif
        return nullptr;
    }

} // namespace tlm_unit::mem_mapped
