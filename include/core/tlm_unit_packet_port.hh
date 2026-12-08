// include/core/tlm_unit_packet_port.hh
// TlmUnitPacketPort —— TlmUnit 外部 Packet 平面的薄端口子类（ADR-X.21 D2）
//
// 设计意图:
//   - 外部只暴露 Packet 端口；⛔ 不继承 ChStreamModuleBase、⛔ 不走 StreamAdapter
//   - 边界 fail-loud：空包 / 非事务类型 / 缺 payload / strict 缺 TxnBlock / payload_type 未注册 / send 失败
//     ⇒ TlmUnitBoundaryError；顺序固定为 **事务类型 → payload → TxnBlock 身份 → payload_type**
//   - 与既有 MasterPort / SlavePort 语义一致（静态平移，不新增第三端口族）
//
// 作者: CppTLM Team
// 日期: 2026-12-04
#ifndef CORE_TLM_UNIT_PACKET_PORT_HH
#define CORE_TLM_UNIT_PACKET_PORT_HH

#include "core/event_queue.hh"
#include "core/master_port.hh"
#include "core/packet_pool.hh"
#include "core/payload_type_registry.hh"
#include "core/slave_port.hh"
#include "core/tlm_unit_error.hh"
#include "ext/txn_block_ext.hh"
#include "packet.hh"

#include <optional>
#include <queue>
#include <string>
#include <utility>

namespace cpptlm {

/// Packet 方向（仅装配期结构标注 —— ⛔ 不用于推导/覆盖 `Packet::type`，见 ADR-X.18 D1 豁免）
enum class PacketDirection { Request, Response };

namespace detail {

/// 边界校验的唯一实现点（四个调用点共用：`send` / `recvResp` / `recvReq` / target `send`）
///
/// ⛔ **顺序即契约，不可调换**（`ADR-X.18` V-18 + PPR-03）:
///   1. 空包 → 2. **事务类型** → 3. payload 存在性 → 4. `TxnBlock` 身份（handle != 0）→ 5. `payload_type` 已注册
/// - 序 2 必须先：非事务类型包（`PKT_CREDIT_RETURN` / `PKT_STREAM_DATA`）⛔ 不得被「缺失 payload」类消息截胡
/// - 序 4 必须先于序 5：既有「缺失 TxnBlock」诊断（PPR-03）不得被 payload_type 截胡
///
/// @param what 调用点名（"send" / "recvResp" / "recvReq"）—— **仅**用于 `nullptr` 消息，保持既有措辞
inline void validate_outbound_packet(const Packet* pkt, const char* what, bool is_response,
                                     const std::string& unit_name) {
    if (!pkt) {
        throw TlmUnitBoundaryError(unit_name, std::string(what) + "(nullptr)");
    }
    if (!is_transaction_type(pkt->type)) {
        throw TlmUnitBoundaryError(
            unit_name, std::string("非事务类型包（type=") + type_name(pkt->type) + "）");
    }
    if (!pkt->payload) {
        throw TlmUnitBoundaryError(unit_name,
                                   is_response ? "响应缺失 payload" : "请求缺失 payload");
    }
    const tlm_unit::TxnBlock tb = tlm_unit::get_txn_block(*pkt->payload);
    if (tb.handle == 0) {
        throw TlmUnitBoundaryError(
            unit_name, is_response ? "strict 模式响应缺失 TxnBlock（handle == 0）"
                                   : "strict 模式请求缺失 TxnBlock（handle == 0）");
    }
    if (!payload_type_registry::instance().contains_id(tb.type_id)) {
        throw TlmUnitBoundaryError(
            unit_name, "payload_type 未注册（type_id=" +
                           std::to_string(static_cast<unsigned>(tb.type_id)) + "）");
    }
}

}  // namespace detail


/// 出向 Packet 端口（TlmUnit 侧发起请求 / 回响应）
class TlmUnitPacketPortInitiator : public MasterPort {
public:
    /// 唯一公开构造：方向**必填**（ADR-X.22 D7 方向维度；AC-6 编译期护栏）
    TlmUnitPacketPortInitiator(std::string name, EventQueue* eq, SimObject* owner,
                               std::string unit_name, PacketDirection dir)
        : MasterPort(std::move(name)), eq_(eq), owner_(owner),
          unit_name_(std::move(unit_name)), direction_(dir) {}

    /// ⛔ 无方向参数的构造被删除 ⇒ 漏标方向 = 编译错误（AC-6）
    TlmUnitPacketPortInitiator(std::string, EventQueue*, SimObject*, std::string) = delete;

    /// 方向属性（正常路径恒有值；空值仅作 AC-7 的防御性判据入口）
    std::optional<PacketDirection> direction() const { return direction_; }
    /// 出向请求 —— **消费** `pkt`（所有权语义见 spec `tlm-unit-packet-ownership`）
    ///
    /// ⚠️ **消费契约（调用方须知）**：`send()` 一经调用即**消费**传入的 `pkt`
    /// —— 成功、校验失败、发送失败**三条路径一律**由本端口释放原包
    /// ⇒ 调用方 `send()` 返回（或抛出）后**不得**再访问 / 释放 `pkt`。
    ///
    /// ① 一律以 `clone_for_split()` **副本**发出（原包不被对端触碰）
    /// ② 成功 ⇒ 副本所有权转移给对端；失败 ⇒ 副本由**发送方释放**
    bool send(Packet* pkt) override {
        if (!pkt) throw TlmUnitBoundaryError(unit_name_, "send(nullptr)");   // 无对象可消费
        try {
            detail::validate_outbound_packet(pkt, "send", /*is_response=*/false, unit_name_);
        } catch (...) {
            PacketPool::get().release(pkt);   // 消费契约：校验失败同样消费原包
            throw;
        }
        Packet* copy = pkt->clone_for_split();
        PacketPool::get().release(pkt);       // 原包消费完毕（发送方释放）
        bool ok = false;
        try {
            ok = MasterPort::send(copy);
        } catch (...) {
            PacketPool::get().release(copy);
            throw;
        }
        if (!ok) {
            PacketPool::get().release(copy);
            throw TlmUnitBoundaryError(unit_name_, "send 失败（事务不得在链路上静默消失）");
        }
        return true;
    }

    bool recvResp(Packet* pkt) override {
        // 入向与出向同口径：五序校验（⛔ 不另立入向序列；契约见 detail::validate_outbound_packet）
        detail::validate_outbound_packet(pkt, "recvResp", /*is_response=*/true, unit_name_);
        inbound_.push(pkt);
        return true;
    }

    void tick() override {}

    uint64_t getCurrentCycle() const override { return eq_ ? eq_->getCurrentCycle() : 0; }

    SimObject* getOwner() override { return owner_; }

    /// 是否有待消费的入向响应（消费方负责 release）
    bool hasResponse() const { return !inbound_.empty(); }

    /// 取出最早一条入向响应（所有权移交调用方）
    Packet* drainResponse() {
        if (inbound_.empty()) return nullptr;
        Packet* pkt = inbound_.front();
        inbound_.pop();
        return pkt;
    }

protected:
    /// 仅供测试构造「方向缺失」形态（AC-7 fixture）—— 生产代码不得使用
    struct MissingDirectionTag {};
    TlmUnitPacketPortInitiator(std::string name, EventQueue* eq, SimObject* owner,
                               std::string unit_name, MissingDirectionTag)
        : MasterPort(std::move(name)), eq_(eq), owner_(owner),
          unit_name_(std::move(unit_name)), direction_(std::nullopt) {}

private:
    EventQueue* eq_;
    SimObject* owner_;
    std::string unit_name_;
    std::optional<PacketDirection> direction_;
    std::queue<Packet*> inbound_;
};

/// 入向 Packet 端口（TlmUnit 侧接收请求 / 发回响应）
class TlmUnitPacketPortTarget : public SlavePort {
public:
    TlmUnitPacketPortTarget(std::string name, EventQueue* eq, SimObject* owner,
                            std::string unit_name)
        : SlavePort(std::move(name)), eq_(eq), owner_(owner), unit_name_(std::move(unit_name)) {}

    bool recvReq(Packet* pkt) override {
        // 入向与出向同口径：五序校验（⛔ 不另立入向序列；契约见 detail::validate_outbound_packet）
        detail::validate_outbound_packet(pkt, "recvReq", /*is_response=*/false, unit_name_);
        inbound_.push(pkt);
        return true;
    }

    /// 响应出向 —— 与 initiator 同口径：**消费** `pkt`、一律副本、失败释放 + fail-loud
    /// （消费契约见 `TlmUnitPacketPortInitiator::send`）
    bool send(Packet* pkt) override {
        if (!pkt) throw TlmUnitBoundaryError(unit_name_, "send(nullptr)");
        try {
            detail::validate_outbound_packet(pkt, "send", /*is_response=*/true, unit_name_);
        } catch (...) {
            PacketPool::get().release(pkt);   // 消费契约：校验失败同样消费原包
            throw;
        }
        Packet* copy = pkt->clone_for_split();
        PacketPool::get().release(pkt);       // 原包消费完毕（发送方释放）
        bool ok = false;
        try {
            ok = SimplePort::send(copy);
        } catch (...) {
            PacketPool::get().release(copy);
            throw;
        }
        if (!ok) {
            PacketPool::get().release(copy);
            throw TlmUnitBoundaryError(unit_name_, "send 失败（事务不得在链路上静默消失）");
        }
        return true;
    }

    void tick() override {}

    uint64_t getCurrentCycle() const override { return eq_ ? eq_->getCurrentCycle() : 0; }

    SimObject* getOwner() override { return owner_; }

    bool hasRequest() const { return !inbound_.empty(); }

    /// 取出最早一条入向请求（所有权移交调用方）
    Packet* drainRequest() {
        if (inbound_.empty()) return nullptr;
        Packet* pkt = inbound_.front();
        inbound_.pop();
        return pkt;
    }

private:
    EventQueue* eq_;
    SimObject* owner_;
    std::string unit_name_;
    std::queue<Packet*> inbound_;
};

}  // namespace cpptlm

#endif  // CORE_TLM_UNIT_PACKET_PORT_HH
