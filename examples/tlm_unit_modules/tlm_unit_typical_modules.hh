// examples/tlm_unit_modules/tlm_unit_typical_modules.hh
// ADR-X.25 V25-11~V25-15：典型逻辑模块参考实现（header-only，编进测试目标；
// 不注册进生产 cpptlm_sim 注册表 ⇒ --list-types 增量为 0）
//
// 模块（L0→L3）：
//   PassThroughUnit        L0 无状态透传（canonical pair；in→out 逻辑边）
//   TransformUnit          L0 字段变换（address += 0x10）
//   MemoryUnit             L0/L2 有状态内存接收（写存/读回，响应经同一 Target 端口回程）
//   SplitterUnit           L1 1→2 分流（按 address bit0 路由）
//   MergerUnit             L1 2→1 汇合（按 handle 回正确来源 Target）
//   CrossbarUnit           L2 2×2 仲裁/交叉开关（固定优先 + handle 回正确来源）
//   SpontaneousCounterUnit L2 自发事务发生模块（tick 驱动，可配置 count）
//   WriteThenReadUnit      L1 端到端读写事务发生模块（先写后读校验读回数据）
//
// 作者: CppTLM Team
// 日期: 2026-12-19
#ifndef EXAMPLES_TLM_UNIT_MODULES_TLM_UNIT_TYPICAL_MODULES_HH
#define EXAMPLES_TLM_UNIT_MODULES_TLM_UNIT_TYPICAL_MODULES_HH

#include "core/packet.hh"
#include "core/packet_pool.hh"
#include "core/tlm_unit.hh"
#include "core/tlm_unit_packet_port.hh"
#include "ext/txn_block_ext.hh"

#include <array>
#include <cstdint>
#include <cstring>
#include <memory>
#include <string>
#include <unordered_map>
#include <vector>

namespace tlm_unit_examples {

using cpptlm::PacketDirection;
using cpptlm::TlmUnitPacketPortInitiator;
using cpptlm::TlmUnitPacketPortTarget;

inline Packet* make_response_packet(const tlm_unit::TxnBlock& req_block, CmdType cmd,
                                    const uint8_t* data, uint16_t len) {
    Packet* rsp = PacketPool::get().acquire();
    rsp->type = PKT_RESP;
    rsp->cmd = cmd;
    rsp->payload->set_data_length(len);
    if (data && len > 0) std::memcpy(rsp->payload->get_data_ptr(), data, len);
    tlm_unit::TxnBlock b = req_block;
    b.flags = 0;
    tlm_unit::replace_txn_block(*rsp->payload, b);
    return rsp;
}

/// 参考模块 reset 仅支持整树（hierarchical=true）复位（C1 D6；负例可机判）
inline void require_tree_reset(const ResetConfig& config, const std::string& unit_name) {
    if (!config.hierarchical) {
        throw TlmUnitBoundaryError(unit_name, "参考模块仅支持整树复位（hierarchical=true）");
    }
}

/// 构造一个 canonical 双向连接的新模块基类：1 Target pkt_in + 1 Initiator pkt_out
class SinglePortForwardUnit : public TlmUnit {
public:
    SinglePortForwardUnit(const std::string& n, EventQueue* eq) : TlmUnit(n, eq) {
        in_ = std::make_unique<TlmUnitPacketPortTarget>(n + ".pkt_in", eq, this, n);
        out_ = std::make_unique<TlmUnitPacketPortInitiator>(
            n + ".pkt_out", eq, this, n, TlmUnitPacketPortInitiator::CanonicalTag{});
        getPortManager().mirrorExistingUpstreamPort("pkt_in", in_.get());
        getPortManager().mirrorExistingDownstreamPort("pkt_out", out_.get());
        registerLogicEdge(in_.get(), out_.get());
    }
    void tick() override {
        TlmUnit::tick();
        // 请求：in -> out
        while (in_->hasRequest()) {
            Packet* req = in_->drainRequest();
            if (req) transform_request(req);
            if (req) out_->send(req);   // 消费原包
        }
        // 响应：out -> in（同一 Target 端口回程）
        while (out_->hasResponse()) {
            Packet* rsp = out_->drainResponse();
            if (rsp) in_->send(rsp);
        }
    }
    TlmUnitPacketPortTarget* inPort() { return in_.get(); }
    TlmUnitPacketPortInitiator* outPort() { return out_.get(); }

    void do_reset(const ResetConfig& config) override {
        require_tree_reset(config, unitName());
        TlmUnit::do_reset(config);
    }

protected:
    virtual void transform_request(Packet* req) { (void)req; }

private:
    std::unique_ptr<TlmUnitPacketPortTarget> in_;
    std::unique_ptr<TlmUnitPacketPortInitiator> out_;
};

class PassThroughUnit : public SinglePortForwardUnit {
public:
    using SinglePortForwardUnit::SinglePortForwardUnit;
    std::string get_module_type() const override { return "PassThroughUnit"; }
};

class TransformUnit : public SinglePortForwardUnit {
public:
    using SinglePortForwardUnit::SinglePortForwardUnit;
    std::string get_module_type() const override { return "TransformUnit"; }

protected:
    void transform_request(Packet* req) override {
        req->payload->set_address(req->payload->get_address() + 0x10);
    }
};

/// 有状态内存接收模块（1 Target；写存字节 / 读回；响应经同一 Target 端口回发起方）
class MemoryUnit : public TlmUnit {
public:
    explicit MemoryUnit(const std::string& n, EventQueue* eq) : TlmUnit(n, eq) {
        in_ = std::make_unique<TlmUnitPacketPortTarget>(n + ".pkt_in", eq, this, n);
        getPortManager().mirrorExistingUpstreamPort("pkt_in", in_.get());
    }
    std::string get_module_type() const override { return "MemoryUnit"; }
    TlmUnitPacketPortTarget* inPort() { return in_.get(); }
    /// 响应延迟拍数（0 = 同 tick 立即回；>0 用于乱序响应测试）
    void set_response_delay(int ticks) { delay_ticks_ = ticks; }

    void tick() override {
        TlmUnit::tick();
        // 延迟响应队列（按拍倒计时）
        for (auto it = pending_.begin(); it != pending_.end();) {
            if (--it->remaining <= 0) {
                in_->send(it->rsp);
                it = pending_.erase(it);
            } else {
                ++it;
            }
        }
        while (in_->hasRequest()) {
            Packet* req = in_->drainRequest();
            if (!req) continue;
            const tlm_unit::TxnBlock block = tlm_unit::get_txn_block(*req->payload);
            const uint64_t addr = req->payload->get_address();
            const uint16_t len = block.len == 0 ? 8 : (block.len > 8 ? 8 : block.len);
            std::array<uint8_t, 8> data{};
            if (req->cmd == CMD_WRITE) {
                std::memcpy(data.data(), req->payload->get_data_ptr(), len);
                mem_[addr] = data;
            } else {
                auto it = mem_.find(addr);
                if (it != mem_.end()) data = it->second;
            }
            Packet* rsp = make_response_packet(block, req->cmd, data.data(), len);
            PacketPool::get().release(req);
            if (delay_ticks_ > 0) {
                pending_.push_back({delay_ticks_, rsp});
            } else {
                in_->send(rsp);   // Target::send -> pair -> Initiator::recvResp
            }
        }
    }

    void do_reset(const ResetConfig& config) override {
        require_tree_reset(config, unitName());
        for (auto& p : pending_) {
            if (p.rsp) PacketPool::get().release(p.rsp);
        }
        pending_.clear();
        mem_.clear();
        TlmUnit::do_reset(config);
    }

private:
    struct PendingResponse {
        int remaining = 0;
        Packet* rsp = nullptr;
    };
    std::unique_ptr<TlmUnitPacketPortTarget> in_;
    std::unordered_map<uint64_t, std::array<uint8_t, 8>> mem_;
    std::vector<PendingResponse> pending_;
    int delay_ticks_ = 0;
};

/// L1 分流：1 Target -> 2 Initiator（按 address bit0）
class SplitterUnit : public TlmUnit {
public:
    explicit SplitterUnit(const std::string& n, EventQueue* eq) : TlmUnit(n, eq) {
        in_ = std::make_unique<TlmUnitPacketPortTarget>(n + ".pkt_in", eq, this, n);
        out0_ = std::make_unique<TlmUnitPacketPortInitiator>(
            n + ".pkt_out[0]", eq, this, n, TlmUnitPacketPortInitiator::CanonicalTag{});
        out1_ = std::make_unique<TlmUnitPacketPortInitiator>(
            n + ".pkt_out[1]", eq, this, n, TlmUnitPacketPortInitiator::CanonicalTag{});
        getPortManager().mirrorExistingUpstreamPort("pkt_in", in_.get());
        getPortManager().mirrorExistingDownstreamPort("pkt_out[0]", out0_.get());
        getPortManager().mirrorExistingDownstreamPort("pkt_out[1]", out1_.get());
        registerLogicEdge(in_.get(), out0_.get());
        registerLogicEdge(in_.get(), out1_.get());
    }
    std::string get_module_type() const override { return "SplitterUnit"; }

    void tick() override {
        TlmUnit::tick();
        while (in_->hasRequest()) {
            Packet* req = in_->drainRequest();
            if (!req) continue;
            const bool hi = (req->payload->get_address() & 1u) != 0;
            (hi ? out1_ : out0_)->send(req);
        }
        while (out0_->hasResponse()) {
            Packet* rsp = out0_->drainResponse();
            if (rsp) in_->send(rsp);
        }
        while (out1_->hasResponse()) {
            Packet* rsp = out1_->drainResponse();
            if (rsp) in_->send(rsp);
        }
    }

    void do_reset(const ResetConfig& config) override {
        require_tree_reset(config, unitName());
        TlmUnit::do_reset(config);
    }

private:
    std::unique_ptr<TlmUnitPacketPortTarget> in_;
    std::unique_ptr<TlmUnitPacketPortInitiator> out0_, out1_;
};

/// L1 汇合：2 Target -> 1 Initiator（按 handle 回正确来源 Target）
class MergerUnit : public TlmUnit {
public:
    explicit MergerUnit(const std::string& n, EventQueue* eq) : TlmUnit(n, eq) {
        in0_ = std::make_unique<TlmUnitPacketPortTarget>(n + ".pkt_in[0]", eq, this, n);
        in1_ = std::make_unique<TlmUnitPacketPortTarget>(n + ".pkt_in[1]", eq, this, n);
        out_ = std::make_unique<TlmUnitPacketPortInitiator>(
            n + ".pkt_out", eq, this, n, TlmUnitPacketPortInitiator::CanonicalTag{});
        getPortManager().mirrorExistingUpstreamPort("pkt_in[0]", in0_.get());
        getPortManager().mirrorExistingUpstreamPort("pkt_in[1]", in1_.get());
        getPortManager().mirrorExistingDownstreamPort("pkt_out", out_.get());
        registerLogicEdge(in0_.get(), out_.get());
        registerLogicEdge(in1_.get(), out_.get());
    }
    std::string get_module_type() const override { return "MergerUnit"; }
    TlmUnitPacketPortTarget* inPort0() { return in0_.get(); }
    TlmUnitPacketPortTarget* inPort1() { return in1_.get(); }

    void tick() override {
        TlmUnit::tick();
        drain_in(in0_, 0);
        drain_in(in1_, 1);
        while (out_->hasResponse()) {
            Packet* rsp = out_->drainResponse();
            if (!rsp) continue;
            const uint64_t h = tlm_unit::get_txn_block(*rsp->payload).handle;
            auto it = route_.find(h);
            if (it == route_.end()) {
                PacketPool::get().release(rsp);
                throw TlmUnitBoundaryError(unitName(),
                                           "Merger 响应 handle 无来源记录: " + std::to_string(h));
            }
            const int src = it->second;
            route_.erase(it);
            (src == 0 ? in0_ : in1_)->send(rsp);
        }
    }

    void do_reset(const ResetConfig& config) override {
        require_tree_reset(config, unitName());
        route_.clear();
        TlmUnit::do_reset(config);
    }

private:
    void drain_in(std::unique_ptr<TlmUnitPacketPortTarget>& p, int idx) {
        while (p->hasRequest()) {
            Packet* req = p->drainRequest();
            if (!req) continue;
            const uint64_t h = tlm_unit::get_txn_block(*req->payload).handle;
            if (route_.count(h) != 0) {
                PacketPool::get().release(req);
                throw TlmUnitBoundaryError(unitName(),
                                           "Merger 同 handle 在途冲突: " + std::to_string(h));
            }
            route_[h] = idx;
            out_->send(req);
        }
    }
    std::unique_ptr<TlmUnitPacketPortTarget> in0_, in1_;
    std::unique_ptr<TlmUnitPacketPortInitiator> out_;
    std::unordered_map<uint64_t, int> route_;
};

/// L2 仲裁/交叉开关：2 Target ↔ 2 Initiator（固定优先，按 address bit0 路由）
class CrossbarUnit : public TlmUnit {
public:
    explicit CrossbarUnit(const std::string& n, EventQueue* eq) : TlmUnit(n, eq) {
        in0_ = std::make_unique<TlmUnitPacketPortTarget>(n + ".pkt_in[0]", eq, this, n);
        in1_ = std::make_unique<TlmUnitPacketPortTarget>(n + ".pkt_in[1]", eq, this, n);
        out0_ = std::make_unique<TlmUnitPacketPortInitiator>(
            n + ".pkt_out[0]", eq, this, n, TlmUnitPacketPortInitiator::CanonicalTag{});
        out1_ = std::make_unique<TlmUnitPacketPortInitiator>(
            n + ".pkt_out[1]", eq, this, n, TlmUnitPacketPortInitiator::CanonicalTag{});
        auto& pm = getPortManager();
        pm.mirrorExistingUpstreamPort("pkt_in[0]", in0_.get());
        pm.mirrorExistingUpstreamPort("pkt_in[1]", in1_.get());
        pm.mirrorExistingDownstreamPort("pkt_out[0]", out0_.get());
        pm.mirrorExistingDownstreamPort("pkt_out[1]", out1_.get());
        registerLogicEdge(in0_.get(), out0_.get());
        registerLogicEdge(in0_.get(), out1_.get());
        registerLogicEdge(in1_.get(), out0_.get());
        registerLogicEdge(in1_.get(), out1_.get());
    }
    std::string get_module_type() const override { return "CrossbarUnit"; }

    void tick() override {
        TlmUnit::tick();
        drain_in(in0_, 0);
        drain_in(in1_, 1);   // 固定优先：先 in0 后 in1
        drain_out(out0_);
        drain_out(out1_);
    }

    void do_reset(const ResetConfig& config) override {
        require_tree_reset(config, unitName());
        route_.clear();
        TlmUnit::do_reset(config);
    }

private:
    void drain_in(std::unique_ptr<TlmUnitPacketPortTarget>& p, int idx) {
        while (p->hasRequest()) {
            Packet* req = p->drainRequest();
            if (!req) continue;
            const uint64_t h = tlm_unit::get_txn_block(*req->payload).handle;
            if (route_.count(h) != 0) {
                PacketPool::get().release(req);
                throw TlmUnitBoundaryError(unitName(),
                                           "Crossbar 同 handle 在途冲突: " + std::to_string(h));
            }
            route_[h] = idx;
            const bool hi = (req->payload->get_address() & 1u) != 0;
            (hi ? out1_ : out0_)->send(req);
        }
    }
    void drain_out(std::unique_ptr<TlmUnitPacketPortInitiator>& o) {
        while (o->hasResponse()) {
            Packet* rsp = o->drainResponse();
            if (!rsp) continue;
            const uint64_t h = tlm_unit::get_txn_block(*rsp->payload).handle;
            auto it = route_.find(h);
            if (it == route_.end()) {
                PacketPool::get().release(rsp);
                throw TlmUnitBoundaryError(unitName(),
                                           "Crossbar 响应 handle 无来源记录: " + std::to_string(h));
            }
            const int src = it->second;
            route_.erase(it);
            (src == 0 ? in0_ : in1_)->send(rsp);
        }
    }
    std::unique_ptr<TlmUnitPacketPortTarget> in0_, in1_;
    std::unique_ptr<TlmUnitPacketPortInitiator> out0_, out1_;
    std::unordered_map<uint64_t, int> route_;
};

/// L2 有状态服务：tick 驱动自发事务（周期生成读请求）并消费响应
class SpontaneousCounterUnit : public TlmUnit {
public:
    SpontaneousCounterUnit(const std::string& n, EventQueue* eq) : TlmUnit(n, eq) {
        out_ = std::make_unique<TlmUnitPacketPortInitiator>(
            n + ".pkt_out", eq, this, n, TlmUnitPacketPortInitiator::CanonicalTag{});
        getPortManager().mirrorExistingDownstreamPort("pkt_out", out_.get());
    }
    std::string get_module_type() const override { return "SpontaneousCounterUnit"; }
    void set_limit(int n) { limit_ = n; }
    int completed() const { return completed_; }

    void tick() override {
        TlmUnit::tick();
        while (out_->hasResponse()) {
            Packet* rsp = out_->drainResponse();
            if (!rsp) continue;
            const uint64_t h = tlm_unit::get_txn_block(*rsp->payload).handle;
            PacketPool::get().release(rsp);
            if (hasActiveLocalTxn(h)) {
                completeRootTxn(h);
                ++completed_;
            }
        }
        if (issued_ < limit_) {
            const uint64_t h = beginSelfTxn(/*type_id=*/1, /*len=*/8, out_.get(), issued_);
            Packet* req = PacketPool::get().acquire();
            req->type = PKT_REQ;
            req->cmd = CMD_READ;
            req->payload->set_data_length(8);
            req->payload->set_address(static_cast<uint64_t>(issued_) * 8);
            auto* e = findLocalTxn(h);
            tlm_unit::replace_txn_block(*req->payload, e->saved_block);
            ++issued_;
            out_->send(req);
        }
    }

    void do_reset(const ResetConfig& config) override {
        require_tree_reset(config, unitName());
        issued_ = 0;
        completed_ = 0;
        cleanupRootLocalTxns();
        TlmUnit::do_reset(config);
    }

private:
    std::unique_ptr<TlmUnitPacketPortInitiator> out_;
    int limit_ = 3;   // 默认 3 笔自发读事务（测试可 set_limit 调整）
    int issued_ = 0;
    int completed_ = 0;
};

/// L1 端到端读写事务发生模块：先写后读，校验读回数据
class WriteThenReadUnit : public TlmUnit {
public:
    WriteThenReadUnit(const std::string& n, EventQueue* eq)
        : WriteThenReadUnit(n, eq, 0x40, 0xAB) {}
    WriteThenReadUnit(const std::string& n, EventQueue* eq, uint64_t addr, uint8_t value)
        : TlmUnit(n, eq), addr_(addr), value_(value) {
        out_ = std::make_unique<TlmUnitPacketPortInitiator>(
            n + ".pkt_out", eq, this, n, TlmUnitPacketPortInitiator::CanonicalTag{});
        getPortManager().mirrorExistingDownstreamPort("pkt_out", out_.get());
    }
    std::string get_module_type() const override { return "WriteThenReadUnit"; }
    bool done() const { return stage_ == Stage::Done; }
    bool ok() const { return ok_; }
    TlmUnitPacketPortInitiator* outPort() { return out_.get(); }
    /// 测试用：在首次 tick 之前覆盖目标地址/写入值
    void set_target(uint64_t addr, uint8_t value) {
        addr_ = addr;
        value_ = value;
    }

    void do_reset(const ResetConfig& config) override {
        require_tree_reset(config, unitName());
        stage_ = Stage::SendWrite;
        ok_ = false;
        cleanupRootLocalTxns();
        TlmUnit::do_reset(config);
    }

    void tick() override {
        TlmUnit::tick();
        if (stage_ == Stage::WaitWriteResp && out_->hasResponse()) {
            Packet* rsp = out_->drainResponse();
            if (!rsp) return;
            const uint64_t h = tlm_unit::get_txn_block(*rsp->payload).handle;
            PacketPool::get().release(rsp);
            const auto* e = findLocalTxn(h);
            if (e != nullptr && e->active && e->completion_ctx == kWrCtxWrite) {
                completeRootTxn(h);
                stage_ = Stage::SendRead;
            }
        }
        if (stage_ == Stage::WaitReadResp && out_->hasResponse()) {
            Packet* rsp = out_->drainResponse();
            if (!rsp) return;
            const uint64_t h = tlm_unit::get_txn_block(*rsp->payload).handle;
            const uint8_t got = rsp->payload->get_data_ptr()[0];
            PacketPool::get().release(rsp);
            const auto* e = findLocalTxn(h);
            if (e != nullptr && e->active && e->completion_ctx == kWrCtxRead) {
                completeRootTxn(h);
                ok_ = (got == value_);
                stage_ = Stage::Done;
            }
        }
        if (stage_ == Stage::SendWrite) send_req(CMD_WRITE);
        if (stage_ == Stage::SendRead) send_req(CMD_READ);
    }

private:
    enum class Stage { SendWrite, WaitWriteResp, SendRead, WaitReadResp, Done };
    static constexpr uint64_t kWrCtxWrite = 1;
    static constexpr uint64_t kWrCtxRead = 2;
    void send_req(CmdType cmd) {
        const uint64_t h = beginSelfTxn(1, 8, out_.get(),
                                        cmd == CMD_WRITE ? kWrCtxWrite : kWrCtxRead);
        Packet* req = PacketPool::get().acquire();
        req->type = PKT_REQ;
        req->cmd = cmd;
        req->payload->set_data_length(8);
        req->payload->set_address(addr_);
        std::array<uint8_t, 8> data{};
        if (cmd == CMD_WRITE) data.fill(value_);
        std::memcpy(req->payload->get_data_ptr(), data.data(), 8);
        auto* e = findLocalTxn(h);
        tlm_unit::replace_txn_block(*req->payload, e->saved_block);
        out_->send(req);
        stage_ = (cmd == CMD_WRITE) ? Stage::WaitWriteResp : Stage::WaitReadResp;
    }
    std::unique_ptr<TlmUnitPacketPortInitiator> out_;
    uint64_t addr_;
    uint8_t value_;
    Stage stage_ = Stage::SendWrite;
    bool ok_ = false;
};

}  // namespace tlm_unit_examples

#endif  // EXAMPLES_TLM_UNIT_MODULES_TLM_UNIT_TYPICAL_MODULES_HH
