// include/core/tlm_unit_packet_port.hh
// TlmUnitPacketPort —— TlmUnit 外部 Packet 平面的薄端口子类（ADR-X.21 D2）
//
// 设计意图:
//   - 外部只暴露 Packet 端口；⛔ 不继承 ChStreamModuleBase、⛔ 不走 StreamAdapter
//   - 端口层只负责投递 + 所有权（M4 T4.1：不做 payload/TxnBlock/方向/payload_type 校验）
//   - 边界校验唯一入口 = codec `decode_external_request` / `decode_external_response`
//   - 与既有 MasterPort / SlavePort 语义一致（静态平移，不新增第三端口族）
//
// 错误取名（`TlmUnitBoundaryError` 的单元名，契约：装配路径 —— `tlm_unit_error.hh`）:
//   - 错误路径动态取 `owner_->getStableId()`（根→叶 `.` 连接；与 `TlmUnit::unitName()`
//     当前同口径），**不缓存**解析结果（re-parent 后会过期）；
//   - `owner_ == nullptr` ⇒ 以构造期传入的 `unit_name_` 作 fallback；
//   - `owner_` 只在 `send()` 错误分支解引用（`clearPending()` / `do_reset()` / 析构不解析），
//     且成功路径不解析、不分配。
//
// 作者: CppTLM Team
// 日期: 2026-12-04
#ifndef CORE_TLM_UNIT_PACKET_PORT_HH
#define CORE_TLM_UNIT_PACKET_PORT_HH

#include "core/event_queue.hh"
#include "core/master_port.hh"
#include "core/packet_pool.hh"
#include "core/sim_object.hh"
#include "core/slave_port.hh"
#include "core/tlm_unit_codec.hh"
#include "core/tlm_unit_error.hh"
#include "ext/txn_block_ext.hh"
#include "packet.hh"

#include <cstddef>
#include <optional>
#include <queue>
#include <string>
#include <utility>

namespace cpptlm {

/// Packet 方向（仅装配期结构标注 —— ⛔ 不用于推导/覆盖 `Packet::type`，见 ADR-X.18 D1 豁免）
enum class PacketDirection { Request, Response };

/// Initiator 连接模式显式声明（ADR-X.25 D25-2；仅挂 Initiator 单端）
///   Unset      = 未声明（装配期硬错误，不得缺省升级为 canonical）
///   Legacy     = 显式 legacy 单向声明（5 参构造传 PacketDirection）
///   Canonical  = 显式 canonical 双向声明（CanonicalTag 构造；不使用 PacketDirection）
///   Both       = 双标（仅测试夹具可构造 ⇒ 装配期硬错误）
enum class PortDeclMode { Unset, Legacy, Canonical, Both };



/// 出向 Packet 端口（TlmUnit 侧发起请求 / 回响应）
class TlmUnitPacketPortInitiator : public MasterPort {
public:
    /// 唯一公开方向构造：方向**必填** = 显式 legacy 单向声明（ADR-X.22 D7 / ADR-X.25 D25-2）
    TlmUnitPacketPortInitiator(std::string name, EventQueue* eq, SimObject* owner,
                               std::string unit_name, PacketDirection dir)
        : MasterPort(std::move(name)), eq_(eq), owner_(owner),
          unit_name_(std::move(unit_name)), direction_(dir), mode_(PortDeclMode::Legacy) {}

    /// 显式 canonical 双向声明通道（ADR-X.25 D25-2；不使用 PacketDirection 属性）
    struct CanonicalTag {};
    TlmUnitPacketPortInitiator(std::string name, EventQueue* eq, SimObject* owner,
                               std::string unit_name, CanonicalTag)
        : MasterPort(std::move(name)), eq_(eq), owner_(owner),
          unit_name_(std::move(unit_name)), direction_(std::nullopt),
          mode_(PortDeclMode::Canonical) {}

    /// ⛔ 无方向参数的构造被删除 ⇒ 漏标方向/模式 = 编译错误（AC-6 编译期护栏；不得恢复）
    TlmUnitPacketPortInitiator(std::string, EventQueue*, SimObject*, std::string) = delete;

    /// 析构排空入向队列（doc20 §4.4「及各端口析构」；ADR-X.25 F-10）
    ~TlmUnitPacketPortInitiator() override { clearPending(); }

    /// 释放入向队列内全部 Packet 并清空队列（复位/析构用）；返回释放条数；幂等。
    std::size_t clearPending() {
        std::size_t n = 0;
        while (!inbound_.empty()) {
            Packet* p = inbound_.front();
            inbound_.pop();
            if (p) {
                PacketPool::get().release(p);
                ++n;
            }
        }
        return n;
    }

    /// 方向属性（legacy 声明时有值；canonical/未声明为空）
    std::optional<PacketDirection> direction() const { return direction_; }
    /// 显式连接模式查询（供装配/环检测消费）
    PortDeclMode mode() const { return mode_; }
    /// 出向请求 —— **消费** `pkt`（所有权语义见 spec `tlm-unit-packet-ownership`）
    ///
    /// ⚠️ **消费契约（调用方须知）**：`send()` 一经调用即**消费**传入的 `pkt`
    /// —— 成功、校验失败、发送失败**三条路径一律**由本端口释放原包
    /// ⇒ 调用方 `send()` 返回（或抛出）后**不得**再访问 / 释放 `pkt`。
    ///
    /// ① 一律以 `clone_for_split()` **副本**发出（原包不被对端触碰）
    /// ② 成功 ⇒ 副本所有权转移给对端；失败 ⇒ 副本由**发送方释放**
    bool send(Packet* pkt) override {
        if (!pkt) throw TlmUnitBoundaryError(errorUnitName(), "send(nullptr)");   // 无对象可消费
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
            tlm_unit::check_send_result(false, errorUnitName());   // V-20 生产调用点（失败 fail-loud）
        }
        return true;
    }

    bool recvResp(Packet* pkt) override {
        // 端口只投递 + 所有权（M4 T4.1）：校验在接收方 codec 解码入口
        if (!pkt) return false;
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
    /// 仅供测试构造「方向/模式缺失」形态（AC-7 fixture）—— 生产代码不得使用
    struct MissingDirectionTag {};
    TlmUnitPacketPortInitiator(std::string name, EventQueue* eq, SimObject* owner,
                               std::string unit_name, MissingDirectionTag)
        : MasterPort(std::move(name)), eq_(eq), owner_(owner),
          unit_name_(std::move(unit_name)), direction_(std::nullopt),
          mode_(PortDeclMode::Unset) {}

    /// 仅供测试构造「双标」形态（ADR-X.25 D25-2 负例 fixture）—— 生产代码不得使用
    struct BothModesTag {};
    TlmUnitPacketPortInitiator(std::string name, EventQueue* eq, SimObject* owner,
                               std::string unit_name, BothModesTag)
        : MasterPort(std::move(name)), eq_(eq), owner_(owner),
          unit_name_(std::move(unit_name)), direction_(PacketDirection::Request),
          mode_(PortDeclMode::Both) {}

private:
    /// 错误取名（仅 `send()` 错误分支调用）：owner 非空 ⇒ owner 装配路径；否则 `unit_name_` fallback
    std::string errorUnitName() const {
        return owner_ != nullptr ? owner_->getStableId() : unit_name_;
    }

    EventQueue* eq_;
    SimObject* owner_;
    std::string unit_name_;
    std::optional<PacketDirection> direction_;
    PortDeclMode mode_ = PortDeclMode::Unset;
    std::queue<Packet*> inbound_;
};

/// 入向 Packet 端口（TlmUnit 侧接收请求 / 发回响应）
class TlmUnitPacketPortTarget : public SlavePort {
public:
    TlmUnitPacketPortTarget(std::string name, EventQueue* eq, SimObject* owner,
                            std::string unit_name)
        : SlavePort(std::move(name)), eq_(eq), owner_(owner), unit_name_(std::move(unit_name)) {}

    /// 析构排空入向队列（doc20 §4.4「及各端口析构」；ADR-X.25 F-10）
    ~TlmUnitPacketPortTarget() override { clearPending(); }

    /// 释放入向队列内全部 Packet 并清空队列（复位/析构用）；返回释放条数；幂等。
    std::size_t clearPending() {
        std::size_t n = 0;
        while (!inbound_.empty()) {
            Packet* p = inbound_.front();
            inbound_.pop();
            if (p) {
                PacketPool::get().release(p);
                ++n;
            }
        }
        return n;
    }

    bool recvReq(Packet* pkt) override {
        // 端口只投递 + 所有权（M4 T4.1）：校验在接收方 codec 解码入口
        if (!pkt) return false;
        inbound_.push(pkt);
        return true;
    }

    /// 响应出向 —— 与 initiator 同口径：**消费** `pkt`、一律副本、失败释放 + fail-loud
    /// （消费契约见 `TlmUnitPacketPortInitiator::send`）
    bool send(Packet* pkt) override {
        if (!pkt) throw TlmUnitBoundaryError(errorUnitName(), "send(nullptr)");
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
            tlm_unit::check_send_result(false, errorUnitName());   // V-20 生产调用点（失败 fail-loud）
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
    /// 错误取名（仅 `send()` 错误分支调用）：owner 非空 ⇒ owner 装配路径；否则 `unit_name_` fallback
    std::string errorUnitName() const {
        return owner_ != nullptr ? owner_->getStableId() : unit_name_;
    }

    EventQueue* eq_;
    SimObject* owner_;
    std::string unit_name_;
    std::queue<Packet*> inbound_;
};

}  // namespace cpptlm

#endif  // CORE_TLM_UNIT_PACKET_PORT_HH
