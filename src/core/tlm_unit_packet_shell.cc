// src/core/tlm_unit_packet_shell.cc
// TlmUnitPacketShell 实现（生产 TlmUnit 壳 · ADR-X.22 D6 / V22-17 · AC-14 可用物）
//
// 作者: CppTLM Team
// 日期: 2026-12-10
#include "core/tlm_unit_packet_shell.hh"

#include "core/chstream_module.hh"
#include "core/packet_pool.hh"
#include "core/payload_type_registry.hh"
#include "core/tlm_unit_packet_guard.hh"

#include <stdexcept>

namespace {

/// payload 类型名（进程内唯一；注册表按名幂等 ⇒ 同名同 id）
constexpr const char* kPayloadTypeName = "tlm_unit.packet_shell.payload";

}  // namespace

uint8_t TlmUnitPacketShell::payload_type_id() {
    // 同名 ⇒ 同 id（幂等）；进程内首次跨边界发送**之前**必须已注册
    return payload_type_registry::instance().register_type(kPayloadTypeName);
}

TlmUnitPacketShell::TlmUnitPacketShell(const std::string& n, EventQueue* eq) : TlmUnit(n, eq) {
    // payload 类型先注册（边界校验 `contains_id` 会拒收未注册的 type_id）
    payload_type_id();

    // ── 外部 Packet 平面（构造期**类型级**注册 ⇒ 端口存在性不依赖 JSON 是否写 params）──
    req_in_ = std::make_unique<cpptlm::TlmUnitPacketPortTarget>(n + ".req_in", eq, this, n);
    rsp_out_ = std::make_unique<cpptlm::TlmUnitPacketPortInitiator>(
        n + ".rsp_out", eq, this, n, cpptlm::PacketDirection::Response);
    getPortManager().mirrorExistingUpstreamPort("req_in", req_in_.get());
    getPortManager().mirrorExistingDownstreamPort("rsp_out", rsp_out_.get());

    // ── 壳内 ChStream 平面（Bundle 只到壳内 —— ADR-X.21 D3b）──
    req_out_port_ = std::make_unique<cpptlm::ChStreamInitiatorPort>(n + ".req_out", eq);
    resp_in_port_ = std::make_unique<tlm_unit::ShellInletPort<bundles::CacheRespBundle>>(
        n + ".resp_in", eq, &resp_in_ad_);
}

void TlmUnitPacketShell::on_assembled() {
    if (wired_) {
        return;   // 幂等守卫（AC-3：重复调用不得重复建 pair）
    }
    wired_ = true;

    // 找唯一的 ChStream leaf（leaf 另注册 `ChStreamAdapterFactory` ⇒ 其端口已 mirror
    // 进自己的 PortManager ⇒ 这里按标签取即可）。
    // ⚠️ **必须恰好 1 个候选**：0 个 = 壳无链路（ADR F-10/R9 的危害面）且会静默成功；
    //    ≥2 个 = `getAllInstances()` 是 unordered_map ⇒ 选中谁不确定（不可复现）。
    //    两者都属配置错误 ⇒ 硬错误（钩子失败通道捕获 ⇒ instantiateAll false + stderr）。
    struct Candidate {
        std::string name;
        SimplePort* req_in;
        SimplePort* resp_out;
    };
    std::vector<Candidate> candidates;
    for (const auto& [name, obj] : internal_factory->getAllInstances()) {
        if (!obj || !obj->hasPortManager()) {
            continue;
        }
        if (dynamic_cast<ChStreamModuleBase*>(obj.get()) == nullptr) {
            continue;   // ⛔ 非 ChStream 模块不接壳内平面
        }
        auto& pm = obj->getPortManager();
        auto* leaf_req_in = pm.getUpstreamPort("req_in");
        auto* leaf_resp_out = pm.getDownstreamPort("resp_out");
        if (!leaf_req_in || !leaf_resp_out) {
            continue;
        }
        candidates.push_back(Candidate{name, leaf_req_in, leaf_resp_out});
    }
    if (candidates.size() != 1) {
        std::string names;
        for (const auto& c : candidates) {
            if (!names.empty()) names += ", ";
            names += c.name;
        }
        // ⛔ 成因提示（排障免回查 JSON）：0 个 = 壳内无 ChStream leaf / leaf 非 ChStream /
        //    端口标签不叫 req_in·resp_out；≥2 个 = 壳内有多于一个候选（`unordered_map`
        //    迭代序不确定 ⇒ 取首个不可复现）。
        const std::string hint = candidates.empty()
                                     ? "（未找到 ChStream leaf：确认壳内 leaf 是 ChStreamModuleBase、"
                                       "已注册 ChStreamAdapterFactory，且端口标签为 req_in/resp_out）"
                                     : "（请只保留 1 个 ChStream leaf）";
        throw std::runtime_error(
            get_module_type() + " '" + getName() + "' 需要恰好 1 个 ChStream leaf"
            "（req_in/resp_out 标签齐备），实际 " + std::to_string(candidates.size()) + " 个" +
            (names.empty() ? std::string() : "（候选: " + names + "）") + hint);
    }
    pairs_.push_back(std::make_unique<PortPair>(req_out_port_.get(), candidates[0].req_in,
                                                BindSource::kShellHook));
    pairs_.push_back(std::make_unique<PortPair>(candidates[0].resp_out, resp_in_port_.get(),
                                                BindSource::kShellHook));
}

void TlmUnitPacketShell::collectExternalPairs(std::vector<std::unique_ptr<PortPair>>& out) {
    for (auto& p : pairs_) {
        out.push_back(std::move(p));
    }
    pairs_.clear();
}

bool TlmUnitPacketShell::submitExternalRequest(Packet* pkt) {
    if (!pkt) {
        return false;
    }
    // 所有权转入端口的入向队列（`recvReq` ⇒ 入队）⇒ 壳在 `tick()` 中取走并释放
    return req_in_->recvReq(pkt);
}

void TlmUnitPacketShell::tick() {
    // ── ① 外部请求 → 壳内 leaf 请求 ──
    if (req_in_->hasRequest()) {
        Packet* pkt = req_in_->drainRequest();
        if (pkt) {
            // ⚠️ `drainRequest` 把所有权交给了壳 ⇒ 壳负责释放。RAII 守卫覆盖**正常返回**
            //    与**异常展开**两条路径（decode / encode 可能抛 `TlmUnitBoundaryError`）。
            tlm_unit::PacketReleaseGuard guard(pkt);
            const tlm_unit::TxnBlock block = tlm_unit::decode_external_request(
                pkt, tlm_unit::InboundMode::strict, unitName(), TransactionTracker::instance());
            // 壳↔叶 配对通道：请求腿 arm（回声驱动选腿 · ADR-X.18 D4）
            outstanding_.begin(block, unitName());

            bundles::CacheReqBundle bundle{};
            tlm_unit::encode_shell_request(block, bundle, unitName());
            req_out_ad_.write(bundle);
            const bool sent = req_out_ad_.send(req_out_port_.get(), PKT_REQ);

            if (!sent) {
                outstanding_.abort_request();
                throw TlmUnitBoundaryError(unitName(),
                                                      "壳内请求发送失败（leaf 未接线？）");
            }
            ++issued_requests_;
        }
    }

    // ── ② 递归内层（leaf 处理请求并回交响应）──
    TlmUnit::tick();

    // ── ③ leaf 响应 → 外部响应（壳**强制覆写**身份 ⇒ 叶子漏写无害）──
    if (resp_in_ad_.valid()) {
        bundles::CacheRespBundle& bundle = resp_in_ad_.data();
        const tlm_unit::TxnBlock block = outstanding_.complete_from_leaf(unitName(), bundle);
        resp_in_ad_.consume();

        Packet* rsp = PacketPool::get().acquire();
        tlm_unit::encode_external_response(*rsp, block);
        // ⚠️ `TlmUnitPacketPortInitiator::send` **恒消费**原包 ⇒ 此处 ⛔ 不得再 release
        rsp_out_->send(rsp);
    }
}
