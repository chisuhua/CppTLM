// src/tlm_unit/mem_mapped_traffic_generator_shell.cc
// 生成器壳实现：每拍 5 步（doc22 §3.4）+ id 租约池 + handle 四分支 + 上界 + 复位角色 2
// 契约：ADR-X.29 D29-2 / D29-5 / D29-6 · doc22 §3.4 / §4 / §7 · design.md §6
// 作者 CppTLM Team / 日期 2026-12-31
#include "tlm_unit/mem_mapped_traffic_generator_shell.hh"

#include "core/module_factory.hh"
#include "core/param_errors.hh"
#include "core/payload_type_registry.hh"
#include "core/tlm_unit_codec.hh"
#include "core/tlm_unit_error.hh"
#include "core/tlm_unit_packet_guard.hh"
#include "ext/mem_mapped_protocol_exts.hh"
#include "framework/transaction_tracker.hh"

#include <cstdint>
#include <cstring>
#include <limits>
#include <mutex>
#include <string>

namespace tlm_unit::mem_mapped {

namespace {
/// payload 类型名（两端壳同名注册 ⇒ 同一 type_id；⛔ 硬编码数值）
constexpr const char* kPayloadTypeName = "tlm_unit.mem_mapped.traffic_payload";

/// 单拍写数据字节数（size = 2 ⇒ 4 字节）
constexpr std::uint16_t kPayloadLenBytes = 4;
}  // namespace

std::uint8_t MemMappedTrafficGeneratorShell::payload_type_id() {
    return payload_type_registry::instance().register_type(kPayloadTypeName);
}

MemMappedTrafficGeneratorShell::MemMappedTrafficGeneratorShell(const std::string& n, EventQueue* eq)
    : TlmUnit(n, eq) {
    (void)payload_type_id();  // 进程内首次跨边界发送前注册

    req_out_ = declarePacketInitiatorPort("req_out");

    master_leaf_ = std::make_unique<MemMappedMasterGenLeaf>(n + ".master_leaf", eq);
    add_child(master_leaf_.get());  // 一次；SimObject::reset 递归
}

std::size_t MemMappedTrafficGeneratorShell::activeLeases() const {
    std::size_t n = 0;
    for (bool leased : id_leased_) {
        if (leased) ++n;
    }
    return n;
}

bool MemMappedTrafficGeneratorShell::isDone() const {
    if (num_requests_ == 0) return false;
    return (ok_responses_ + error_responses_) >= num_requests_;
}

void MemMappedTrafficGeneratorShell::on_config_loaded() {
    if (!get_config().is_object()) {
        throw cpptlm::ParamValidationError(get_module_type(), "params",
                                           "params must be a JSON object");
    }

    // ---- 壳自有键 ----
    max_outstanding_ = 1;
    load_param("max_outstanding", max_outstanding_, std::uint64_t(1), std::uint64_t(1),
               std::uint64_t(1));
    num_requests_ = 0;
    load_param("num_requests", num_requests_, std::uint64_t(0));
    max_cycles_ = 10000;
    load_param("max_cycles", max_cycles_, std::uint64_t(1),
               std::numeric_limits<std::uint64_t>::max(), std::uint64_t(10000));

    // ---- 转发给 master 叶的键（按 keys 归属拆包；⛔ 透传全量 params） ----
    json master_params = json::object();

    std::string dut_model = "ram";
    load_param("dut_model", dut_model, std::string("ram"));
    master_params["dut_model"] = dut_model;

    std::string op_mode = "mixed";
    load_param("op_mode", op_mode, std::string("mixed"));
    master_params["op_mode"] = op_mode;

    std::uint64_t rng_seed = 1;
    load_param("rng_seed", rng_seed, std::uint64_t(1));
    master_params["rng_seed"] = rng_seed;

    bool inject_illegal = false;
    load_param("inject_illegal", inject_illegal, false);
    master_params["inject_illegal"] = inject_illegal;

    {
        std::uint64_t addr_base = 0;
        if (load_param_opt<std::uint64_t>("addr_base", addr_base)) {
            master_params["addr_base"] = addr_base;
        }
    }
    {
        std::uint32_t addr_span = 0;
        if (load_param_opt<std::uint32_t>("addr_span", addr_span)) {
            master_params["addr_span"] = addr_span;
        }
    }

    // 未知键白名单（含 `window_*` 禁用键 ⇒ ParamValidationError）
    static const char* const kAllowed[] = {"max_outstanding", "num_requests", "max_cycles",
                                           "dut_model",       "addr_base",    "addr_span",
                                           "op_mode",         "rng_seed",     "inject_illegal"};
    for (const auto& item : get_config().items()) {
        bool known = false;
        for (const char* k : kAllowed) {
            if (item.key() == k) {
                known = true;
                break;
            }
        }
        if (!known) {
            throw cpptlm::ParamValidationError(get_module_type(), item.key(),
                                               item.key() + ": unknown parameter key");
        }
    }

    master_leaf_->set_config(master_params);
}

void MemMappedTrafficGeneratorShell::issuePermitWithId(std::uint8_t id) {
    if (id >= 16) {
        throw TlmUnitBoundaryError(unitName(), "id 越界（合法 0..15）: " + std::to_string(id));
    }
    if (id_leased_[id]) {
        throw TlmUnitBoundaryError(unitName(),
                                   "id 租约冲突（已租出未释放）: " + std::to_string(id));
    }
    id_leased_[id] = true;
    id_to_handle_[id] = 0;  // 尚未绑定 handle（请求 fire 拍绑定）
    master_leaf_->set_permit(MasterPermit{true, id});
    ++permits_granted_;
    if (!timing_started_) {
        timing_started_ = true;
    }
}

std::uint8_t MemMappedTrafficGeneratorShell::allocateLeaseId() {
    // ⛔ id = handle & 0xF：避开下一 handle 的低 4 位
    //   （正常单调分配下 next_issued 即下一 handle；请求 fire 拍仍二次校验）
    const std::uint8_t avoid =
        static_cast<std::uint8_t>(TransactionTracker::instance().next_issued() & 0xFULL);
    for (int i = 0; i < 16; ++i) {
        const std::uint8_t cand = static_cast<std::uint8_t>((id_cursor_ + i) % 16);
        if (!id_leased_[cand] && cand != avoid) {
            id_cursor_ = static_cast<std::uint8_t>((cand + 1) % 16);
            return cand;
        }
    }
    throw TlmUnitBoundaryError(unitName(), "id 租约池耗尽（16 槽全占用）");
}

bool MemMappedTrafficGeneratorShell::anyLeaseActive() const {
    for (bool leased : id_leased_) {
        if (leased) return true;
    }
    return false;
}

void MemMappedTrafficGeneratorShell::releaseLease(std::uint8_t id, std::uint64_t handle) {
    if (id < 16) {
        if (id_to_handle_[id] == handle) {
            id_to_handle_[id] = 0;
        }
        id_leased_[id] = false;
    }
    handle_to_id_.erase(handle);
    handle_is_write_.erase(handle);
}

void MemMappedTrafficGeneratorShell::clearLocalShellState() {
    id_leased_.fill(false);
    id_to_handle_.fill(0);
    handle_to_id_.clear();
    handle_is_write_.clear();
    id_cursor_ = 0;
    pending_responses_.clear();
    response_log_.clear();
    request_log_.clear();
    issued_requests_ = 0;
    ok_responses_ = 0;
    error_responses_ = 0;
    permits_granted_ = 0;
    elapsed_cycles_ = 0;
    timing_started_ = false;
}

void MemMappedTrafficGeneratorShell::handleInboundResponse(Packet* pkt) {
    const tlm_unit::TxnBlock block =
        tlm_unit::decode_external_response(pkt, unitName(), TransactionTracker::instance());
    const std::uint64_t h = block.handle;

    // ① 本地 completed 墓碑先判（重复响应）⇒ fail-loud
    if (isLocalCompleted(h)) {
        throw TlmUnitBoundaryError(unitName(),
                                   "重复响应（本地 completed 墓碑）: " + std::to_string(h));
    }

    // ② 三态分流
    const tlm_unit::HandleState st =
        tlm_unit::classify_handle(TransactionTracker::instance(), h);
    if (st == tlm_unit::HandleState::Late) {
        return;  // 排空释放；⛔ 全程不动 id 租约池（防 ABA）
    }
    if (st == tlm_unit::HandleState::Unknown) {
        // decode_external_response 已拦；防御性
        throw TlmUnitBoundaryError(unitName(), "未知 handle（孤儿响应）: " + std::to_string(h));
    }

    // ③ InLedger 且 active
    if (!hasActiveLocalTxn(h)) {
        throw TlmUnitBoundaryError(
            unitName(), "响应 handle 在账本但本地无 active 条目: " + std::to_string(h));
    }
    const auto* ext = pkt->payload->get_extension<MemMappedRespExt>();
    if (!ext) {
        throw TlmUnitBoundaryError(unitName(), "响应缺失业务 extension（MemMappedRespExt）");
    }
    auto id_it = handle_to_id_.find(h);
    if (id_it == handle_to_id_.end()) {
        throw TlmUnitBoundaryError(unitName(), "响应 handle 无 id 映射: " + std::to_string(h));
    }
    auto dir_it = handle_is_write_.find(h);
    if (dir_it == handle_is_write_.end()) {
        clearLocalAfterError(h);
        throw TlmUnitBoundaryError(unitName(), "响应 handle 无方向记录: " + std::to_string(h));
    }

    // 错误路径收口（ADR-X.25 D25-3）：清该根子树 + 本地条目 + 租约，再 fail-loud
    auto fail_error_path = [&](const std::string& what) {
        clearLocalAfterError(h);
        throw TlmUnitBoundaryError(unitName(), what);
    };

    if (ext->id != id_it->second) {
        fail_error_path("响应 ext.id 与 handle→id 不一致: ext.id=" +
                        std::to_string(static_cast<unsigned>(ext->id)) +
                        " expected=" + std::to_string(static_cast<unsigned>(id_it->second)));
    }

    const bool is_write = dir_it->second;
    const CmdType expect_cmd = is_write ? CMD_WRITE : CMD_READ;
    if (pkt->cmd != expect_cmd) {
        fail_error_path("响应 cmd 与请求方向不一致: handle=" + std::to_string(h));
    }

    // ④ last / 拍数一致性（壳侧校验）：单拍首刀要求 last == 1
    if (!ext->last) {
        fail_error_path("last 一致性违例（单拍响应 last != 1）: handle=" + std::to_string(h));
    }

    // ⑤ 合法 ⇒ 入暂存 FIFO
    PendingResponse pr;
    pr.handle = h;
    pr.id = ext->id;
    pr.resp = ext->resp;
    pr.corrupt = ext->corrupt;
    pr.last = ext->last;
    pr.is_write = is_write;
    pr.data = 0;
    if (!is_write) {
        if (pkt->payload->get_data_length() < 4u || pkt->payload->get_data_ptr() == nullptr) {
            fail_error_path("读响应 payload data 缺失（len < 4）: handle=" + std::to_string(h));
        }
        std::memcpy(&pr.data, pkt->payload->get_data_ptr(), 4);
    }
    pending_responses_.push_back(pr);
}

void MemMappedTrafficGeneratorShell::clearLocalAfterError(std::uint64_t handle) {
    // 错误路径收口（ADR-X.25 D25-3）：清该根子树 + 本地条目 + 对应租约
    cleanupRootSubtree(handle);
    eraseLocalTxn(handle);
    auto it = handle_to_id_.find(handle);
    if (it != handle_to_id_.end()) {
        releaseLease(it->second, handle);
    } else {
        handle_is_write_.erase(handle);
    }
}

void MemMappedTrafficGeneratorShell::drainResponses() {
    while (req_out_ && req_out_->hasResponse()) {
        Packet* pkt = req_out_->drainResponse();
        if (!pkt) continue;
        tlm_unit::PacketReleaseGuard guard(pkt);  // 正常返回与异常展开两路径释放
        handleInboundResponse(pkt);
    }
}

void MemMappedTrafficGeneratorShell::driveLeafEnvPhase1() {
    // 响应侧 In 槽：valid + payload（全量重写：先清 valid）
    master_leaf_->rd_beat_slot().valid = false;
    master_leaf_->wr_resp_slot().valid = false;
    if (!pending_responses_.empty()) {
        const PendingResponse& pr = pending_responses_.front();
        if (pr.is_write) {
            auto& p = master_leaf_->wr_resp_slot().payload;
            p.resp.write(pr.resp);
            p.corrupt.write(pr.corrupt);
            p.id.write(pr.id);
            master_leaf_->wr_resp_slot().valid = true;
        } else {
            auto& p = master_leaf_->rd_beat_slot().payload;
            p.data.write(pr.data);
            p.resp.write(pr.resp);
            p.corrupt.write(pr.corrupt);
            p.id.write(pr.id);
            p.last.write(pr.last);
            master_leaf_->rd_beat_slot().valid = true;
        }
    }

    // 请求侧 Out 槽 3 个 ready ← 1（跨壳无背压；请求侧 ready 判定者 = 生成器壳）
    master_leaf_->rd_req_slot().ready = true;
    master_leaf_->wr_addr_slot().ready = true;
    master_leaf_->wr_beat_slot().ready = true;

    maybeIssuePermit();
}

void MemMappedTrafficGeneratorShell::maybeIssuePermit() {
    if (master_leaf_->has_pending_permit()) return;
    if (master_leaf_->state() != MemMappedMasterGenLeaf::State::Idle) return;
    if (anyLeaseActive()) return;
    if (num_requests_ != 0 && permits_granted_ >= num_requests_) return;
    issuePermitWithId(allocateLeaseId());
}

void MemMappedTrafficGeneratorShell::settleLeafLastBeat() {
    const auto& lb = master_leaf_->last_beat();

    // 先请求 fire（建映射）→ 后响应 fire（解映射）
    if (lb.fire[MemMappedMasterLeafBase::kIndexRdReq]) {
        sendRequestFromBeat(false);
    } else if (lb.fire[MemMappedMasterLeafBase::kIndexWrAddr]) {
        sendRequestFromBeat(true);
    }

    const bool rd_beat_fire = lb.fire[MemMappedMasterLeafBase::kIndexRdBeat];
    const bool wr_resp_fire = lb.fire[MemMappedMasterLeafBase::kIndexWrResp];
    if (rd_beat_fire || wr_resp_fire) {
        completeFrontResponse(rd_beat_fire);
    }
}

void MemMappedTrafficGeneratorShell::sendRequestFromBeat(bool is_write) {
    const auto& lb = master_leaf_->last_beat();

    std::uint32_t addr = 0;
    std::uint32_t opcode = 0;
    std::uint32_t size = 0;
    std::uint32_t beat_len = 0;
    std::uint32_t burst = 0;
    std::uint32_t id = 0;
    std::uint32_t wstrb = 0;
    std::uint32_t data = 0;

    if (is_write) {
        const auto& a = lb.wr_addr_payload;
        const auto& b = lb.wr_beat_payload;
        addr = static_cast<std::uint32_t>(a.addr.read());
        opcode = static_cast<std::uint32_t>(a.opcode.read());
        size = static_cast<std::uint32_t>(a.size.read());
        beat_len = static_cast<std::uint32_t>(a.len.read());
        burst = static_cast<std::uint32_t>(a.burst.read());
        id = static_cast<std::uint32_t>(a.id.read());
        wstrb = static_cast<std::uint32_t>(b.wstrb.read());
        data = static_cast<std::uint32_t>(b.data.read());
    } else {
        const auto& a = lb.rd_req_payload;
        addr = static_cast<std::uint32_t>(a.addr.read());
        opcode = static_cast<std::uint32_t>(a.opcode.read());
        size = static_cast<std::uint32_t>(a.size.read());
        beat_len = static_cast<std::uint32_t>(a.len.read());
        burst = static_cast<std::uint32_t>(a.burst.read());
        id = static_cast<std::uint32_t>(a.id.read());
    }

    const std::uint8_t id8 = static_cast<std::uint8_t>(id & 0xF);
    if (!id_leased_[id8]) {
        throw TlmUnitBoundaryError(unitName(),
                                   "请求 fire 携带未租用 id: " + std::to_string(id8));
    }
    if (beat_len != 0) {
        throw TlmUnitBoundaryError(unitName(), "生成侧 beat_len 恒 0（防御性断言）");
    }

    // beginSelfTxn：内部已 beginLocalTxn（⛔ 不重复登记）
    const std::uint64_t handle =
        beginSelfTxn(static_cast<std::uint16_t>(payload_type_id()), kPayloadLenBytes, nullptr, 0);

    // ⛔ id = handle & 0xF（分配器已避开；若仍相等 ⇒ fail-loud + 清理）
    if (id8 == static_cast<std::uint8_t>(handle & 0xFULL)) {
        cleanupRootSubtree(handle);
        eraseLocalTxn(handle);
        id_leased_[id8] = false;
        id_to_handle_[id8] = 0;
        throw TlmUnitBoundaryError(
            unitName(), "id 不得等于 handle & 0xF: id=" + std::to_string(id8) +
                            " handle=" + std::to_string(handle));
    }

    // 绑定映射（请求 fire 拍）
    if (id_to_handle_[id8] != 0 || handle_to_id_.find(handle) != handle_to_id_.end()) {
        cleanupRootSubtree(handle);
        eraseLocalTxn(handle);
        id_leased_[id8] = false;
        throw TlmUnitBoundaryError(unitName(), "id/handle 映射重复绑定: id=" + std::to_string(id8));
    }
    id_to_handle_[id8] = handle;
    handle_to_id_[handle] = id8;
    handle_is_write_[handle] = is_write;

    const LocalTxn* lt = findLocalTxn(handle);
    if (!lt) {
        throw TlmUnitBoundaryError(unitName(), "beginSelfTxn 后本地条目缺失");
    }

    Packet* pkt = PacketPool::get().acquire();
    tlm_unit::PacketReleaseGuard guard(pkt);
    pkt->cmd = is_write ? CMD_WRITE : CMD_READ;
    pkt->payload->set_address(addr);
    pkt->payload->set_data_length(kPayloadLenBytes);
    if (is_write) {
        std::memcpy(pkt->payload->get_data_ptr(), &data, kPayloadLenBytes);
    }

    auto* ext = new MemMappedReqExt();
    ext->opcode = static_cast<std::uint8_t>(opcode & 0xFu);
    ext->size = static_cast<std::uint8_t>(size & 0x7u);
    ext->beat_len = static_cast<std::uint8_t>(beat_len & 0xFFu);
    ext->burst = static_cast<std::uint8_t>(burst & 0x3u);
    ext->id = id8;
    ext->wstrb = is_write ? static_cast<std::uint8_t>(wstrb & 0xFu) : 0u;
    delete pkt->payload->set_extension(ext);  // set_extension 返回旧指针 ⇒ 回收

    tlm_unit::encode_external_request(*pkt, lt->saved_block, unitName());

    RequestRecord rec;
    rec.handle = handle;
    rec.id = id8;
    rec.opcode = ext->opcode;
    rec.size = ext->size;
    rec.beat_len = ext->beat_len;
    rec.burst = ext->burst;
    rec.wstrb = ext->wstrb;
    rec.addr = addr;
    rec.data = data;
    rec.is_write = is_write;
    request_log_.push_back(rec);

    guard.p = nullptr;  // send 消费原包（clone + release）
    req_out_->send(pkt);
    ++issued_requests_;
}

void MemMappedTrafficGeneratorShell::completeFrontResponse(bool is_read_beat) {
    if (pending_responses_.empty()) {
        throw TlmUnitBoundaryError(unitName(), "响应槽 fire 但无暂存响应");
    }
    const PendingResponse pr = pending_responses_.front();
    if (pr.is_write == is_read_beat) {
        throw TlmUnitBoundaryError(unitName(), "响应槽 fire 与暂存响应类型不一致");
    }
    pending_responses_.pop_front();

    if (!hasActiveLocalTxn(pr.handle)) {
        throw TlmUnitBoundaryError(unitName(),
                                   "响应 fire 时本地事务非 active: " + std::to_string(pr.handle));
    }

    const bool ok = (pr.resp == 0u /*Okay*/ || pr.resp == 1u /*ExOkay*/) && !pr.corrupt;
    if (ok) {
        ++ok_responses_;
    } else {
        ++error_responses_;
    }

    ResponseRecord rec;
    rec.handle = pr.handle;
    rec.id = pr.id;
    rec.resp = pr.resp;
    rec.corrupt = pr.corrupt;
    rec.last = pr.last;
    rec.is_write = pr.is_write;
    rec.data = pr.data;
    response_log_.push_back(rec);

    // 收口：completeRootTxn + 释放 id（先建映射后解映射）
    onCompletedReceipt(pr.id);
}

void MemMappedTrafficGeneratorShell::onCompletedReceipt(std::uint8_t id) {
    if (id >= 16 || !id_leased_[id]) {
        throw TlmUnitBoundaryError(
            unitName(), "completed 回执无对应 active 租约: " + std::to_string(id));
    }
    const std::uint64_t h = id_to_handle_[id];
    if (h == 0 || handle_to_id_.find(h) == handle_to_id_.end()) {
        throw TlmUnitBoundaryError(
            unitName(), "completed 回执的 id 尚未绑定 handle: " + std::to_string(id));
    }
    if (!hasActiveLocalTxn(h)) {
        throw TlmUnitBoundaryError(
            unitName(), "completed 回执重复（本地事务非 active）: " + std::to_string(id));
    }
    completeRootTxn(h);
    releaseLease(id, h);
}

void MemMappedTrafficGeneratorShell::tick() {
    // ① 入向响应：drain + 解码 + handle 四分支
    drainResponses();

    // ② 相①（壳 = master 叶环境侧）：响应 In 槽 ← 暂存 FIFO；请求 Out 槽 3 ready ← 1；permit
    driveLeafEnvPhase1();

    // ③ master 叶 tick（comb → 拍前快照 → 沿更新）
    master_leaf_->tick();

    // ④ 读 last_beat 结算：先请求 fire（建映射）→ 后响应 fire（解映射）
    settleLeafLastBeat();

    // ⑤ 上界（max_cycles）：自首个 permit 拍起算，触达 ⇒ 清理 + fail-loud
    if (timing_started_ && !isDone()) {
        ++elapsed_cycles_;
        if (elapsed_cycles_ >= max_cycles_) {
            master_leaf_->clear_permit();
            cleanupRootLocalTxns();
            if (req_out_) {
                req_out_->clearPending();
            }
            clearLocalShellState();
            throw TlmUnitBoundaryError(
                unitName(),
                "max_cycles 触达上限（未完成即中止）: " + std::to_string(max_cycles_));
        }
    }
}

void MemMappedTrafficGeneratorShell::do_reset(const ResetConfig& config) {
    // ① 停新发射许可
    if (master_leaf_) {
        master_leaf_->clear_permit();
    }
    // ② cleanupRootLocalTxns()（必须先于 TlmUnit::do_reset —— 后者末尾清空本地表）
    cleanupRootLocalTxns();
    // ③ 清壳 id 表 / 响应暂存 / 计数与许可状态（⛔ 不重置全局 handle 水位）
    clearLocalShellState();
    // ④ 基类收口（排空镜像端口入向队列 + 清本地表）
    TlmUnit::do_reset(config);
    // ⛔ 不重复 reset 子叶：SimObject::reset 已递归 children_
}

namespace {
struct MemMappedTrafficGeneratorShellRegistrar {
    MemMappedTrafficGeneratorShellRegistrar() {
        ensure_mem_mapped_traffic_generator_shell_registered();
    }
};
const MemMappedTrafficGeneratorShellRegistrar kRegistrar{};
}  // namespace

void ensure_mem_mapped_traffic_generator_shell_registered() {
    static std::once_flag flag;
    std::call_once(flag, []() {
        ::ModuleFactory::registerModule<MemMappedTrafficGeneratorShell>(
            "MemMappedTrafficGeneratorShell");
    });
}

}  // namespace tlm_unit::mem_mapped
