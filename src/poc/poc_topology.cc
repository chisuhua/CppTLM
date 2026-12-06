// src/poc/poc_topology.cc
// PoC 拓扑 —— 3 单元手工接线器的**实现**
//
// 功能描述：把发起端 / 透传端 / 接收端接成一条**有向无环**的链
//           （请求向下、响应向上 —— `ADR-X.18` B-1 的无环纪律）
// 作者：CppTLM Team
// 日期：2026-12-04
//
// ⚠️ 落点纪律（doc17 裁决 1）：本文件属**独立 target `cpptlm_poc`**；
//    ⛔ 绝不进 `cpptlm_core` 的 `CORE_SOURCES`（否则 PoC 符号会经 `cpptlm_core`
//    进入交付的 SHARED ABI 库 `cpptlm_emulator`）。
#include "poc/poc_topology.hh"

namespace poc {

void PocTopology::build_form_a(bool bind_mid_link) {
    traffic_gen_ = std::make_unique<PocTrafficGenUnit>("poc.a", eq_);
    passthrough_ = std::make_unique<PocPassthroughUnit>("poc.m", eq_);
    memory_ = std::make_unique<PocMemoryUnit>("poc.c", eq_);

    traffic_gen_->attach_traffic_gen_leaf();
    passthrough_->attach_forward_leaf();
    memory_->attach_memory_leaf();

    bind_pair_once(traffic_gen_->ext_req_out(), passthrough_->ext_req_in(),
                   "A.req_out ⇄ M.req_in", &pairs_);
    if (bind_mid_link) {
        bind_pair_once(passthrough_->ext_req_out(), memory_->ext_req_in(),
                       "M.req_out ⇄ C.req_in", &pairs_);
    }
    bind_pair_once(memory_->ext_resp_out(), passthrough_->ext_resp_in(),
                   "C.resp_out ⇄ M.resp_in", &pairs_);
    bind_pair_once(passthrough_->ext_resp_out(), traffic_gen_->ext_resp_in(),
                   "M.resp_out ⇄ A.resp_in", &pairs_);
}

void PocTopology::repair_mid_link() {
    bind_pair_once(passthrough_->ext_req_out(), memory_->ext_req_in(),
                   "M.req_out ⇄ C.req_in（修复）", &pairs_);
}

void PocTopology::build_isolated_pair(bool bind) {
    traffic_gen_ = std::make_unique<PocTrafficGenUnit>("poc.a", eq_);
    memory_ = std::make_unique<PocMemoryUnit>("poc.c", eq_);
    traffic_gen_->attach_traffic_gen_leaf();
    memory_->attach_memory_leaf();
    if (bind) {
        repair_isolated_pair();
    }
}

void PocTopology::repair_isolated_pair() {
    bind_pair_once(traffic_gen_->ext_req_out(), memory_->ext_req_in(),
                   "A.req_out ⇄ C.req_in（隔离对）", &pairs_);
    bind_pair_once(memory_->ext_resp_out(), traffic_gen_->ext_resp_in(),
                   "C.resp_out ⇄ A.resp_in（隔离对）", &pairs_);
}

void PocTopology::build_form_b() {
    traffic_gen_ = std::make_unique<PocTrafficGenUnit>("poc.a", eq_);
    packet_unit_ = std::make_unique<PocPacketUnit>("poc.m", eq_);
    memory_ = std::make_unique<PocMemoryUnit>("poc.c", eq_);

    traffic_gen_->attach_traffic_gen_leaf();
    memory_->attach_memory_leaf();

    bind_pair_once(traffic_gen_->ext_req_out(), packet_unit_->ext_req_in(),
                   "A.req_out ⇄ M.req_in", &pairs_);
    bind_pair_once(packet_unit_->ext_req_out(), memory_->ext_req_in(),
                   "M.req_out ⇄ C.req_in", &pairs_);
    bind_pair_once(memory_->ext_resp_out(), packet_unit_->ext_resp_in(),
                   "C.resp_out ⇄ M.resp_in", &pairs_);
    bind_pair_once(packet_unit_->ext_resp_out(), traffic_gen_->ext_resp_in(),
                   "M.resp_out ⇄ A.resp_in", &pairs_);
}

void PocTopology::build_multi_inbound() {
    build_form_a();
    // ⭐ **第二个入向源**（汇聚场景）：M 带 2 个外部入向端口共享同一下游。
    //    两个源的 handle **不同** ⇒ 回程端口的归属由 handle 反查 ⇒ **可能歧义**
    //    （这正是 P-6.2 要探的结论）。
    traffic_gen2_ = std::make_unique<PocTrafficGenUnit>("poc.a2", eq_);
    traffic_gen2_->attach_traffic_gen_leaf();
    passthrough_->enable_second_req_in();
    bind_pair_once(traffic_gen2_->ext_req_out(), passthrough_->ext_req_in2(),
                   "A2.req_out ⇄ M.req_in2（汇聚）", &pairs_);
}

void PocTopology::build_form_c() {
    for (int i = 0; i < 3; ++i) {
        bare_.push_back(std::make_unique<PocBareUnit>("poc.bare." + std::to_string(i), eq_));
    }
    bare_parent_ = std::make_unique<PocBareUnit>("poc.bare.parent", eq_);
    for (auto& child : bare_) {
        bare_parent_->add_child_unit(child.get());
    }
}

void PocTopology::tick(int n) {
    for (int i = 0; i < n; ++i) {
        if (traffic_gen_) traffic_gen_->tick();
        if (traffic_gen2_) traffic_gen2_->tick();
        if (passthrough_) passthrough_->tick();
        if (packet_unit_) packet_unit_->tick();
        if (memory_) memory_->tick();
        if (bare_parent_) bare_parent_->tick();
    }
}

}  // namespace poc
