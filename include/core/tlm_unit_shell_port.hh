// include/core/tlm_unit_shell_port.hh
// ShellInletPort —— 壳↔叶 ChStream 平面的**入向**端口（叶 → 壳）
//
// 设计意图:
//   - 与生产 `cpptlm::ChStreamTargetPort` **同口径**：`process` 之后**内部即 release**
//     ⇒ 调用方 ⛔ 不得二次 release（`P-3.3`）
//   - 释放走 `tlm_unit::PacketReleaseGuard`（所有权单一真源）⇒ `process` 抛异常
//     时原包**仍被释放**（不再泄漏）
//   - **不**继承 `ChStreamModuleBase`、**不**走 `StreamAdapter`（只是端口）
//
// ⚠️ **不新增 core→framework 依赖边**：`cpptlm::InputStreamAdapter` 在本文件只做
//    **前向声明**（真实定义在 `framework/stream_adapter.hh`）⇒ core 侧不引 framework。
//
// 作者: CppTLM Team
// 日期: 2026-12-06
#ifndef CORE_TLM_UNIT_SHELL_PORT_HH
#define CORE_TLM_UNIT_SHELL_PORT_HH

#include "core/event_queue.hh"
#include "core/packet_pool.hh"
#include "core/slave_port.hh"
#include "core/tlm_unit_packet_guard.hh"
#include "packet.hh"

#include <string>

namespace cpptlm {

/// 前向声明（避免 core → framework 依赖边；完整定义见 `framework/stream_adapter.hh`）
template <typename BundleT>
class InputStreamAdapter;

}  // namespace cpptlm

namespace tlm_unit {

/**
 * @brief 壳侧 ChStream · **入向**端口（收叶子送来的 Bundle）
 *
 * 职责：把入向 `Packet` 交给流适配器反序列化成 Bundle，随后**释放原包**
 * （所有权在**交付完成后**转移给本端口）。
 *
 * ⚠️ **实例化点须知**：`recvReq` 是虚函数 ⇒ 类实例化即实例化其体 ⇒ 实例化点须能
 *    见到 `AdapterT` 的**完整定义**（默认参数 `cpptlm::InputStreamAdapter<BundleT>`
 *    的完整定义在 `framework/stream_adapter.hh`）。调用方若自带 adapter 类型，
 *    显式给出第二模板参数即可（此时不依赖默认参数）。
 */
template <typename BundleT, typename AdapterT = cpptlm::InputStreamAdapter<BundleT>>
class ShellInletPort : public ::SlavePort {
public:
    ShellInletPort(const std::string& n, EventQueue* eq, AdapterT* in)
        : ::SlavePort(n), eq_(eq), in_(in) {}

    bool recvReq(Packet* pkt) override {
        tlm_unit::PacketReleaseGuard guard(pkt);   // 异常路径亦释放（不再泄漏）
        if (in_) in_->process(pkt);
        return true;
    }
    void tick() override {}
    uint64_t getCurrentCycle() const override { return eq_ ? eq_->getCurrentCycle() : 0; }
    SimObject* getOwner() override { return nullptr; }

private:
    EventQueue* eq_;
    AdapterT* in_;
};

}  // namespace tlm_unit

#endif  // CORE_TLM_UNIT_SHELL_PORT_HH
