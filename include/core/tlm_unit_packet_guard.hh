// include/core/tlm_unit_packet_guard.hh
// PacketReleaseGuard —— 入向 Packet 的 RAII 释放守卫（ADR-X.21 D5）
//
// 设计意图:
//   - **入向原包由接收方拥有并释放**（`ADR-X.21` D5）：接收方在解码/处理全程
//     由本守卫兜底，正常返回与异常展开**两条路径都释放**，⛔ 调用方不得再释放
//   - 所有权在**入队成功时**转移 ⇒ 端口校验抛（未入队）时包仍属发送方
//   - 不可拷贝 ⇒ 杜绝「守卫自身被复制 ⇒ 双释放」
//
// 作者: CppTLM Team
// 日期: 2026-12-06
#ifndef CORE_TLM_UNIT_PACKET_GUARD_HH
#define CORE_TLM_UNIT_PACKET_GUARD_HH

#include "core/packet_pool.hh"
#include "packet.hh"

namespace tlm_unit {

/// 入向 Packet 的 RAII 释放（`ADR-X.21` D5：入向原包由接收方释放）
struct PacketReleaseGuard {
    Packet* p = nullptr;
    explicit PacketReleaseGuard(Packet* pkt) : p(pkt) {}
    ~PacketReleaseGuard() {
        if (p) PacketPool::get().release(p);
    }
    PacketReleaseGuard(const PacketReleaseGuard&) = delete;
    PacketReleaseGuard& operator=(const PacketReleaseGuard&) = delete;
};

}  // namespace tlm_unit

#endif  // CORE_TLM_UNIT_PACKET_GUARD_HH
