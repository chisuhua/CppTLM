// include/poc/poc_ports.hh
// PoC 端口 —— 外部 Packet 平面 + 壳侧 ChStream 平面
//
// 功能描述：PoC **手工接线**用的端口类（裁决 1：真实 PortPair / MasterPort /
//           SlavePort / StreamAdapter，但**不**经 ModuleFactory 装配）
// 作者：CppTLM Team
// 日期：2026-12-04
#ifndef POC_POC_PORTS_HH
#define POC_POC_PORTS_HH

#include "core/chstream_port.hh"
#include "core/event_queue.hh"
#include "core/master_port.hh"
#include "core/packet_pool.hh"
#include "core/slave_port.hh"
#include "core/tlm_unit_shell_port.hh"
#include "core/txn_block.hh"
#include "framework/stream_adapter.hh"
#include <functional>
#include <string>
#include <utility>

namespace poc {

/**
 * @brief 外部 Packet 平面 · **入向**端口
 *
 * 把收到的 Packet 交给单元处理（**所有权移交单元**）⇒ 单元按
 * `ADR-X.21` D5 在解码后**释放入向 Packet**。
 */
class PacketInPort : public SlavePort {
public:
    using Handler = std::function<void(Packet*)>;

    PacketInPort(const std::string& n, EventQueue* eq, Handler h)
        : SlavePort(n), eq_(eq), handler_(std::move(h)) {}

    bool recvReq(Packet* pkt) override {
        if (handler_) handler_(pkt);
        return true;
    }
    void tick() override {}
    uint64_t getCurrentCycle() const override { return eq_ ? eq_->getCurrentCycle() : 0; }
    SimObject* getOwner() override { return nullptr; }

private:
    EventQueue* eq_;
    Handler handler_;
};

/**
 * @brief 外部 Packet 平面 · **出向**端口
 *
 * ⚠️ 本 PoC 的出向端口**只发不收**；若被反向投递（不应发生）则释放并接受
 *    （避免静默泄漏；⛔ 不得在此处与发送方形成二次释放）。
 */
class PacketOutPort : public MasterPort {
public:
    PacketOutPort(const std::string& n, EventQueue* eq) : MasterPort(n), eq_(eq) {}

    bool recvResp(Packet* pkt) override {
        if (pkt) PacketPool::get().release(pkt);
        return true;
    }
    void tick() override {}
    uint64_t getCurrentCycle() const override { return eq_ ? eq_->getCurrentCycle() : 0; }
    SimObject* getOwner() override { return nullptr; }

private:
    EventQueue* eq_;
};

/**
 * @brief 壳侧 ChStream · **入向**端口（收叶子送来的 Bundle）
 *
 * ⛔ **core 下沉件的别名**（M3）：实现真源在 `include/core/tlm_unit_shell_port.hh`
 *    的 `tlm_unit::ShellInletPort<BundleT>`；此处**只保留别名**，⛔ 不删、不继承
 *    造第二类 —— 目的：让 `ADR-X.22:72` 的 `ShellInPort<BundleT>` 引用继续解析。
 */
template <typename BundleT>
using ShellInPort = tlm_unit::ShellInletPort<BundleT>;

/**
 * @brief 壳侧 ChStream · **出向**端口（发往叶子）
 *
 * 底座取生产 `cpptlm::ChStreamInitiatorPort`（与叶侧 `ChStreamTargetPort` 对称）
 * —— ⛔ **不用** core 的 `TlmUnitPacketPortInitiator`（ChStream 包无 `TxnBlockExt`
 * ⇒ `validate_outbound` 必抛）。
 *
 * ⚠️ 两处覆写的理由：
 *   - `recvResp`：**生产基类把包入队**，而本端口的响应方向由「叶→壳」独立端口承担
 *     ⇒ 此处**永不**被调用；真被调用（误接线）则**释放 + 计数**，避免静默泄漏
 *   - `getCurrentCycle`：生产基类**无 null 守卫**（`eq_->getCurrentCycle()`）⇒ 补守卫
 */
class ShellOutletPort : public cpptlm::ChStreamInitiatorPort {
public:
    explicit ShellOutletPort(const std::string& n, EventQueue* eq)
        : cpptlm::ChStreamInitiatorPort(n, eq), eq_(eq) {}

    bool recvResp(Packet* pkt) override {
        ++reverse_delivered_count_;
        if (pkt) PacketPool::get().release(pkt);
        return true;
    }

    uint64_t getCurrentCycle() const override { return eq_ ? eq_->getCurrentCycle() : 0; }

    /// 反向投递次数（正常链路恒为 0 —— 误接线取证）
    uint64_t reverse_delivered_count() const { return reverse_delivered_count_; }

private:
    EventQueue* eq_;
    uint64_t reverse_delivered_count_ = 0;
};

/**
 * @brief 叶侧 ChStream **入向**端口 —— 带**跳后身份观测**
 *
 * 与生产 `ChStreamTargetPort` 行为完全一致（`process` 后**内部释放**入向包），
 * 额外在 `process` **之前**记录该包 payload 上的 `TxnBlock` ⇒ 取证
 * 「ChStream 边界重建 Packet ⇒ extension 必丢」（`P-2.2` / `V17-5`）。
 *
 * ⚠️ 观测点必须在 **release 之前**（`ChStreamTargetPort::recvReq` 内部已
 *    `PacketPool::release(pkt)`，之后读 `pkt->payload` 是野指针 ⇒ UAF）。
 */
class ObservingTargetPort : public cpptlm::ChStreamTargetPort {
public:
    ObservingTargetPort(const std::string& n, cpptlm::StreamAdapterBase* adapter,
                        EventQueue* eq, unsigned port_idx)
        : cpptlm::ChStreamTargetPort(n, adapter, eq, port_idx) {}

    bool recvReq(Packet* pkt) override {
        ++observed_count_;
        if (pkt && pkt->payload) {
            last_block_ = tlm_unit::get_txn_block(*pkt->payload);
        }
        return cpptlm::ChStreamTargetPort::recvReq(pkt);   // 内部 release
    }

    uint64_t observed_count() const { return observed_count_; }
    const tlm_unit::TxnBlock& last_block() const { return last_block_; }

private:
    uint64_t observed_count_ = 0;
    tlm_unit::TxnBlock last_block_{};
};

}  // namespace poc

#endif  // POC_POC_PORTS_HH
