// src/core/packet_clone.cc
// Packet::clone_for_split() —— deep copy（ADR-X.20 A-11）
//
// 为什么单独成 .cc:
//   `PacketPool::get()` 需要 packet_pool.hh 的完整定义，而 packet_pool.hh
//   反过来包含 packet.hh（单向依赖）⇒ 不能在本头文件内 inline 定义。
//
// 作者: CppTLM Team
// 日期: 2026-12-02
#include "core/ext/packet_pool.hh"
#include "core/packet.hh"

Packet* Packet::clone_for_split() const {
    Packet* copy = PacketPool::get().acquire(); // ref_count 从 0 重新开始
    copy->cmd = cmd;
    copy->type = type;
    copy->stream_id = stream_id;
    copy->seq_num = seq_num;
    copy->src_cycle = src_cycle;
    copy->dst_cycle = dst_cycle;
    copy->hop_count = hop_count;
    copy->priority = priority;
    copy->flow_id = flow_id;
    copy->vc_id = vc_id;
    copy->original_req = original_req; // 引用关系，不深拷贝
    copy->dependents = dependents;     // 引用关系，不深拷贝
    copy->route_path = route_path;     // 值语义拷贝

    // payload 深拷贝：deep_copy_from 已含 data buffer + 全部 extension 的
    // clone/copy_from（见 include/tlm_legacy/tlm_stub.hh:187-213）。
    // ⚠️ `acquire()` 已为 copy 分配了 payload（复用 ⇒ 不 new，避免泄漏）。
    if (payload) {
        if (copy->payload) {
            copy->payload->deep_copy_from(*payload);
        } else {
            copy->payload = new tlm::tlm_generic_payload();
            copy->payload->deep_copy_from(*payload);
        }
    }
    return copy;
}
