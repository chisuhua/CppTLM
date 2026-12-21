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

/// 小端序读写（试点宽度 1..8 字节；显式移位避免主机字节序假设）
uint64_t read_le_bytes(const uint8_t* p, uint16_t n) {
    uint64_t v = 0;
    for (uint16_t i = 0; i < n; ++i) {
        v |= static_cast<uint64_t>(p[i]) << (8u * i);
    }
    return v;
}

void write_le_bytes(uint8_t* p, uint16_t n, uint64_t v) {
    for (uint16_t i = 0; i < n; ++i) {
        p[i] = static_cast<uint8_t>((v >> (8u * i)) & 0xFFu);
    }
}

/// 壳侧业务校验（顺序固定：cmd → 1≤L≤8 → L≤capacity）
///
/// 仅在结构守卫成立后调用（见 tick()）；失败 ⇒ TlmUnitBoundaryError，
/// 不调 decode ⇒ 不 upsert、不推进水位、不 arm REQ 槽。
void validate_shell_business(const Packet& pkt, const tlm_unit::TxnBlock& block,
                             const std::string& unit_name) {
    const CmdType cmd = pkt.cmd;
    if (cmd != CMD_READ && cmd != CMD_WRITE) {
        throw TlmUnitBoundaryError(unit_name, "请求解码：cmd 非法（仅支持 CMD_READ/CMD_WRITE）");
    }
    const uint16_t len = block.len;
    if (len == 0 || len > 8) {
        throw TlmUnitBoundaryError(unit_name, "请求解码：len 越界（要求 1 <= len <= 8）");
    }
    if (len > pkt.payload->get_data_length()) {
        throw TlmUnitBoundaryError(unit_name, "请求解码：len 超过 payload capacity");
    }
}

/// 请求业务字段映射（Packet payload → CacheReqBundle；身份 8 字段由 codec 填）
void fill_cache_req_bundle(const Packet& pkt, const tlm_unit::TxnBlock& block,
                           bundles::CacheReqBundle& bundle) {
    bundle.address.write(pkt.payload->get_address());
    bundle.size.write(block.len);   // 试点口径 size == len
    bundle.is_write.write(pkt.cmd == CMD_WRITE);
    bundle.data.write(read_le_bytes(pkt.payload->get_data_ptr(), block.len));
}

/// 响应业务字段映射（CacheRespBundle → Packet payload）
///
/// 先 set_data_length(L) 再写低 L 字节（L=4 时只写低 4 字节，不越界）。
void fill_cache_resp_packet(Packet& rsp, const bundles::CacheRespBundle& bundle, uint16_t len) {
    rsp.payload->set_data_length(len);
    write_le_bytes(rsp.payload->get_data_ptr(), len, bundle.data.read());
    rsp.payload->set_response_status(bundle.error_code.read() == 0
                                         ? tlm::TLM_OK_RESPONSE
                                         : tlm::TLM_GENERIC_ERROR_RESPONSE);
}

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

void TlmUnitPacketShell::do_reset(const ResetConfig& config) {
    // 记录被中止 handle（供复位后迟到 leaf 响应丢弃判据；含 role 4 上游仍持旧 handle 在账本）
    if (const tlm_unit::TxnBlock* inflight = outstanding_.peek()) {
        aborted_handle_ = inflight->handle;
        if (self_allocated_) {
            cleanupRootSubtree(inflight->handle);   // role 1 根所有者收口
        }
        // self_allocated_ == false（role 4，strict / 上游持 handle）：不动全局账本
    }
    outstanding_.reset();
    self_allocated_ = false;
    req_out_ad_.reset();
    resp_in_ad_.reset();
    if (req_in_) req_in_->clearPending();
    if (rsp_out_) rsp_out_->clearPending();
    TlmUnit::do_reset(config);
}

void TlmUnitPacketShell::tick() {
    // ── ① 外部请求 → 壳内 leaf 请求 ──
    if (req_in_->hasRequest()) {
        Packet* pkt = req_in_->drainRequest();
        if (pkt) {
            // ⚠️ `drainRequest` 把所有权交给了壳 ⇒ 壳负责释放。RAII 守卫覆盖**正常返回**
            //    与**异常展开**两条路径（decode / encode 可能抛 `TlmUnitBoundaryError`）。
            tlm_unit::PacketReleaseGuard guard(pkt);

            // ── 结构守卫（只读、无副作用）★ 不成立 ⇒ 直接落入既有 decode 抛专属错误 ──
            //    ⛔ 不在结构不成立时提前解引用 payload / 用 cmd·len 抢报（§3.3 方案 A）。
            bool structured = false;
            tlm_unit::TxnBlock raw{};
            if (is_transaction_type(pkt->type) && pkt->isRequest() && pkt->payload != nullptr) {
                raw = tlm_unit::get_txn_block(*pkt->payload);
                const bool handle_ok =
                    raw.handle != tlm_unit::kInvalidHandle ||
                    inboundMode() == tlm_unit::InboundMode::ingress;
                if (handle_ok && payload_type_registry::instance().contains_id(raw.type_id)) {
                    structured = true;
                }
            }
            if (!structured) {
                // 既有 decode 按既有优先级抛：空包 / 非事务类型 / 缺 payload / 方向违例 /
                // strict 缺 TxnBlock / payload_type 未注册（⛔ 不 upsert、不推进水位）。
                (void)tlm_unit::decode_external_request(
                    pkt, inboundMode(), unitName(), TransactionTracker::instance());
                // 结构守卫不成立而 decode 返回 ⇒ 不应发生（两者谓词应一致）；fail-loud
                throw TlmUnitBoundaryError(unitName(), "请求解码：结构守卫与 decode 结果不一致");
            }

            // ── 单在途预检（decode 之前 ⇒ 第二笔在途被拒时 tracker 零幽灵项）──
            if (outstanding_.request_awaiting()) {
                throw TlmUnitBoundaryError(
                    unitName(),
                    "单 outstanding 违例：同一配对通道（REQ）上多笔在途（ADR-X.18 D5）");
            }

            // 该请求的 handle 是否壳自建（role 1 根所有者：仅 ingress 且入向 handle==0）
            const bool self_allocated =
                (inboundMode() == tlm_unit::InboundMode::ingress &&
                 raw.handle == tlm_unit::kInvalidHandle);

            // ── 壳侧业务校验（cmd → 1≤L≤8 → L≤capacity；失败不调 decode）──
            validate_shell_business(*pkt, raw, unitName());

            const tlm_unit::TxnBlock block = tlm_unit::decode_external_request(
                pkt, inboundMode(), unitName(), TransactionTracker::instance());

            bundles::CacheReqBundle bundle{};
            tlm_unit::encode_shell_request(block, bundle, unitName());
            fill_cache_req_bundle(*pkt, block, bundle);
            // 壳↔叶 配对通道：请求腿 arm（3 参记 cmd · 回声驱动选腿 · ADR-X.18 D4）
            outstanding_.begin(block, pkt->cmd, unitName());
            req_out_ad_.write(bundle);
            const bool sent = req_out_ad_.send(req_out_port_.get(), PKT_REQ);

            if (!sent) {
                outstanding_.abort_request();
                self_allocated_ = false;
                throw TlmUnitBoundaryError(unitName(),
                                                      "壳内请求发送失败（leaf 未接线？）");
            }
            self_allocated_ = self_allocated;
            ++issued_requests_;
        }
    }

    // ── ② 递归内层（leaf 处理请求并回交响应）──
    TlmUnit::tick();

    // ── ③ leaf 响应 → 外部响应（壳**强制覆写**身份 ⇒ 叶子漏写无害）──
    if (resp_in_ad_.valid()) {
        // 复位后迟到 leaf 响应：丢弃，不触碰 ShellOutstanding（即使新请求在途；
        // 含 role 4 × hier=false × 上游仍持 H_old 在账本 InLedger 象限）。
        const tlm_unit::TxnBlock got = tlm_unit::to_block(resp_in_ad_.data());
        if (got.handle != tlm_unit::kInvalidHandle &&
            (got.handle == aborted_handle_ ||
             tlm_unit::classify_handle(TransactionTracker::instance(), got.handle) ==
                 tlm_unit::HandleState::Late)) {
            resp_in_ad_.consume();
            return;
        }
        bundles::CacheRespBundle& bundle = resp_in_ad_.data();
        const tlm_unit::TxnBlock block = outstanding_.complete_from_leaf(unitName(), bundle);
        // ⚠️ 必须**立即**取（complete_from_leaf 刚写入；2 参 encode 会丢 cmd · P-0.5）
        const CmdType cmd = outstanding_.last_completed_cmd();
        const uint16_t len = block.len;
        resp_in_ad_.consume();

        Packet* rsp = PacketPool::get().acquire();
        tlm_unit::PacketReleaseGuard rsp_guard(rsp);
        fill_cache_resp_packet(*rsp, bundle, len);
        tlm_unit::encode_external_response(*rsp, block, cmd);
        // ⚠️ `TlmUnitPacketPortInitiator::send` **恒消费**原包 ⇒ 发送前置空守卫指针
        //    （保留 RAII 覆盖映射/编码异常路径；⛔ 不得双释放）。
        rsp_guard.p = nullptr;
        rsp_out_->send(rsp);
        self_allocated_ = false;
    }
}
