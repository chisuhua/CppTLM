// src/tlm_unit/mem_mapped_target_shell.cc
// 对端壳实现：每拍 7 步（doc22 §3.4）+ 单服务槽准入闸 + last 校验（壳侧）+ 复位角色 4
// 契约：ADR-X.29 D29-2 / D29-5 · doc22 §3.4 / §7 · design.md §7
// 作者 CppTLM Team / 日期 2026-12-31
#include "tlm_unit/mem_mapped_target_shell.hh"

#include "core/module_factory.hh"
#include "core/param_errors.hh"
#include "core/payload_type_registry.hh"
#include "core/tlm_unit_codec.hh"
#include "core/tlm_unit_error.hh"
#include "core/tlm_unit_packet_guard.hh"
#include "ext/mem_mapped_protocol_exts.hh"
#include "framework/transaction_tracker.hh"
#include "tlm_unit/mem_mapped_ram_leaf.hh"
#include "tlm_unit/mem_mapped_reg_block_leaf.hh"

#include <cstdint>
#include <cstring>
#include <mutex>
#include <string>

namespace tlm_unit::mem_mapped {

namespace {
/// payload 类型名（与生成器壳同名 ⇒ 同一 type_id；⛔ 硬编码数值）
constexpr const char* kPayloadTypeName = "tlm_unit.mem_mapped.traffic_payload";
constexpr unsigned kPayloadLenBytes = 4;
}  // namespace

std::uint8_t MemMappedTargetShell::payload_type_id() {
    return payload_type_registry::instance().register_type(kPayloadTypeName);
}

MemMappedTargetShell::MemMappedTargetShell(const std::string& n, EventQueue* eq)
    : TlmUnit(n, eq) {
    (void)payload_type_id();  // 进程内首次跨边界发送前注册
    req_in_ = declarePacketTargetPort("req_in");
}

MemMappedTargetShell::~MemMappedTargetShell() {
    releaseQueuedRequests();
}

void MemMappedTargetShell::releaseQueuedRequests() {
    while (!req_fifo_.empty()) {
        Packet* p = req_fifo_.front();
        req_fifo_.pop_front();
        if (p) PacketPool::get().release(p);
    }
}

void MemMappedTargetShell::on_config_loaded() {
    if (!get_config().is_object()) {
        throw cpptlm::ParamValidationError(get_module_type(), "params",
                                           "params must be a JSON object");
    }
    std::string model = "ram";
    load_param("dut_model", model, std::string("ram"));
    if (model != "ram" && model != "reg_block") {
        throw cpptlm::ParamValidationError(get_module_type(), "dut_model",
                                           "dut_model: value must be one of {ram, reg_block}");
    }
    std::string backend = "behavioral";
    load_param("backend", backend, std::string("behavioral"));

    // 未知键白名单（仅 dut_model / backend）
    for (const auto& item : get_config().items()) {
        if (item.key() != "dut_model" && item.key() != "backend") {
            throw cpptlm::ParamValidationError(get_module_type(), item.key(),
                                               item.key() + ": unknown parameter key");
        }
    }

    if (!dut_leaf_) {
        if (model == "ram") {
            dut_leaf_ =
                std::make_unique<MemMappedRamLeaf>(getName() + ".dut_leaf", getEventQueue());
        } else {
            dut_leaf_ =
                std::make_unique<MemMappedRegBlockLeaf>(getName() + ".dut_leaf", getEventQueue());
        }
        add_child(dut_leaf_.get());  // 一次；SimObject::reset 递归
        dut_model_ = model;
    } else if (model != dut_model_) {
        throw cpptlm::ParamValidationError(
            get_module_type(), "dut_model",
            "dut_model: cannot be changed after the DUT leaf has been created");
    }

    // 转发给成员叶（⛔ 透传全量 params；页的 window_* 属禁用键）
    dut_leaf_->set_config(json{{"backend", backend}});
}

void MemMappedTargetShell::drainPortRequests() {
    if (!req_in_) return;
    while (req_in_->hasRequest()) {
        Packet* p = req_in_->drainRequest();
        if (p) req_fifo_.push_back(p);
    }
}

void MemMappedTargetShell::startService(Packet* pkt, const tlm_unit::TxnBlock& block) {
    if (!pkt->payload) {
        throw TlmUnitBoundaryError(unitName(), "请求缺失 payload");
    }
    if (pkt->cmd != CMD_READ && pkt->cmd != CMD_WRITE) {
        throw TlmUnitBoundaryError(unitName(), "请求 cmd 非法（须为 CMD_READ / CMD_WRITE）");
    }
    const auto* ext = pkt->payload->get_extension<MemMappedReqExt>();
    if (!ext) {
        throw TlmUnitBoundaryError(unitName(), "请求缺失业务 extension（MemMappedReqExt）");
    }
    if (ext->beat_len != 0) {
        throw TlmUnitBoundaryError(
            unitName(), "首刀仅支持单拍请求（beat_len 必须为 0）: " +
                            std::to_string(static_cast<unsigned>(ext->beat_len)));
    }

    // 本地表登记（cmd 来源 = pkt->cmd；⛔ 不改全局 tracker）
    beginLocalTxn(block, pkt->cmd);

    service_handle_ = block.handle;
    service_block_ = block;
    service_cmd_ = pkt->cmd;
    service_is_write_ = (pkt->cmd == CMD_WRITE);
    req_addr_ = static_cast<std::uint32_t>(pkt->payload->get_address());
    req_opcode_ = ext->opcode;
    req_size_ = ext->size;
    req_beat_len_ = ext->beat_len;
    req_burst_ = ext->burst;
    req_id_ = ext->id;
    req_wstrb_ = ext->wstrb;
    req_wdata_ = 0;
    if (service_is_write_) {
        if (pkt->payload->get_data_length() >= kPayloadLenBytes &&
            pkt->payload->get_data_ptr() != nullptr) {
            std::memcpy(&req_wdata_, pkt->payload->get_data_ptr(), kPayloadLenBytes);
        } else {
            throw TlmUnitBoundaryError(unitName(), "写请求 payload data 缺失（len < 4）");
        }
    }

    serving_ = true;
    stage_ = service_is_write_ ? Stage::DriveWrAddr : Stage::DriveRdReq;
}

void MemMappedTargetShell::driveLeafEnvPhase1() {
    if (!dut_leaf_) return;

    // 请求侧 In 槽全量重写（valid + payload）
    dut_leaf_->rd_req_slot().valid = false;
    dut_leaf_->wr_addr_slot().valid = false;
    dut_leaf_->wr_beat_slot().valid = false;
    switch (stage_) {
        case Stage::DriveRdReq: {
            auto& p = dut_leaf_->rd_req_slot().payload;
            p.addr.write(req_addr_);
            p.opcode.write(req_opcode_);
            p.size.write(req_size_);
            p.len.write(req_beat_len_);
            p.burst.write(req_burst_);
            p.id.write(req_id_);
            dut_leaf_->rd_req_slot().valid = true;
            break;
        }
        case Stage::DriveWrAddr: {
            auto& p = dut_leaf_->wr_addr_slot().payload;
            p.addr.write(req_addr_);
            p.opcode.write(req_opcode_);
            p.size.write(req_size_);
            p.len.write(req_beat_len_);
            p.burst.write(req_burst_);
            p.id.write(req_id_);
            dut_leaf_->wr_addr_slot().valid = true;
            break;
        }
        case Stage::DriveWrBeat: {
            auto& p = dut_leaf_->wr_beat_slot().payload;
            p.data.write(req_wdata_);
            p.wstrb.write(req_wstrb_);
            p.last.write(true);  // 显式置 1（默认构造 ch_bool=false ⇒ 写 100% 卡死）
            dut_leaf_->wr_beat_slot().valid = true;
            break;
        }
        case Stage::WaitResp:
        case Stage::None:
            break;
    }

    // 响应侧 Out 槽 ready ← 1（壳 = DUT 叶环境侧）
    dut_leaf_->rd_beat_slot().ready = true;
    dut_leaf_->wr_resp_slot().ready = true;
}

void MemMappedTargetShell::sendResponseFromBeat(bool is_read) {
    const auto& lb = dut_leaf_->last_beat();
    std::uint32_t resp = 0;
    std::uint32_t id = 0;
    std::uint32_t data = 0;
    bool corrupt = false;
    bool last = true;

    if (is_read) {
        const auto& p = lb.rd_beat_payload;
        data = static_cast<std::uint32_t>(p.data.read());
        resp = static_cast<std::uint32_t>(p.resp.read());
        corrupt = p.corrupt.read();
        id = static_cast<std::uint32_t>(p.id.read());
        last = p.last.read();
    } else {
        const auto& p = lb.wr_resp_payload;
        resp = static_cast<std::uint32_t>(p.resp.read());
        corrupt = p.corrupt.read();
        id = static_cast<std::uint32_t>(p.id.read());
        last = true;  // 写响应终结（首刀单拍）
    }

    Packet* rsp = PacketPool::get().acquire();
    tlm_unit::PacketReleaseGuard guard(rsp);
    rsp->payload->set_address(req_addr_);
    rsp->payload->set_data_length(kPayloadLenBytes);
    if (is_read) {
        std::memcpy(rsp->payload->get_data_ptr(), &data, kPayloadLenBytes);
    }

    auto* ext = new MemMappedRespExt();
    ext->resp = static_cast<std::uint8_t>(resp & 0x7u);
    ext->corrupt = corrupt;
    ext->id = static_cast<std::uint8_t>(id & 0xFu);
    ext->last = last;
    delete rsp->payload->set_extension(ext);  // set_extension 返回旧指针 ⇒ 回收

    // 出向响应：PKT_RESP 打标 + 还原 cmd（3 参形式）
    tlm_unit::encode_external_response(*rsp, service_block_, service_cmd_);

    // response_status 二值映射（写死；TLM_OK_RESPONSE = 0，⛔ 不用「>0 为 OK」）
    const bool ok = (ext->resp == 0u /*Okay*/ || ext->resp == 1u /*ExOkay*/) && !ext->corrupt;
    rsp->payload->set_response_status(ok ? tlm::TLM_OK_RESPONSE
                                         : tlm::TLM_GENERIC_ERROR_RESPONSE);

    guard.p = nullptr;  // send 消费原包（clone + release）
    req_in_->send(rsp);  // 同 PortPair 反向回程（对端 initiator 的 recvResp）

    // 本地表 completed（仅本地；⛔ 不动全局 tracker）
    markLocalCompleted(service_handle_);
    ++served_requests_;
    serving_ = false;
    stage_ = Stage::None;
    service_handle_ = 0;
    service_block_ = {};
    service_cmd_ = CMD_INVALID;
    service_is_write_ = false;
}

void MemMappedTargetShell::settleLeafOutput() {
    if (!dut_leaf_) return;
    const auto& lb = dut_leaf_->last_beat();
    switch (stage_) {
        case Stage::DriveRdReq:
            if (lb.fire[MemMappedSlaveLeafBase::kIndexRdReq]) {
                stage_ = Stage::WaitResp;
            }
            break;
        case Stage::DriveWrAddr:
            if (lb.fire[MemMappedSlaveLeafBase::kIndexWrAddr]) {
                stage_ = Stage::DriveWrBeat;
            }
            break;
        case Stage::DriveWrBeat:
            if (lb.fire[MemMappedSlaveLeafBase::kIndexWrBeat]) {
                stage_ = Stage::WaitResp;
            }
            break;
        case Stage::WaitResp:
            if (lb.fire[MemMappedSlaveLeafBase::kIndexRdBeat]) {
                sendResponseFromBeat(true);
            } else if (lb.fire[MemMappedSlaveLeafBase::kIndexWrResp]) {
                sendResponseFromBeat(false);
            }
            break;
        case Stage::None:
            break;
    }
}

void MemMappedTargetShell::tick() {
    // ① 请求 FIFO：drain 端口入向 → 壳自有 FIFO
    drainPortRequests();

    // 单服务槽准入闸：仅 1 笔在服务；其余留队
    while (!serving_ && !req_fifo_.empty()) {
        Packet* pkt = req_fifo_.front();
        req_fifo_.pop_front();
        tlm_unit::PacketReleaseGuard guard(pkt);
        // ② guardIncomingRequest（角色 4 入口守卫：Late ⇒ 排空释放；Unknown ⇒ fail-loud）
        tlm_unit::TxnBlock raw{};
        if (pkt->payload) {
            raw = tlm_unit::get_txn_block(*pkt->payload);
        }
        if (guardIncomingRequest(raw, inboundMode()) == TlmUnit::RequestGuard::DrainLate) {
            continue;  // 排空释放（guard 析构释放）
        }
        // ③ decode_external_request（InLedger 正常；upsert 在此发生）
        const tlm_unit::TxnBlock block = tlm_unit::decode_external_request(
            pkt, inboundMode(), unitName(), TransactionTracker::instance());
        startService(pkt, block);
    }

    // ④ 相①：写 DUT 叶槽（全量重写 5 组 valid/ready）
    driveLeafEnvPhase1();

    // ⑤ DUT 叶 tick
    if (dut_leaf_) {
        dut_leaf_->tick();
    }

    // ⑥ 读 last_beat 结算 → ⑦ 组响应 → req_in->send(rsp)
    settleLeafOutput();
}

void MemMappedTargetShell::clearLocalServiceState() {
    serving_ = false;
    stage_ = Stage::None;
    service_handle_ = 0;
    service_block_ = {};
    service_cmd_ = CMD_INVALID;
    service_is_write_ = false;
    req_addr_ = 0;
    req_opcode_ = 0;
    req_size_ = 0;
    req_beat_len_ = 0;
    req_burst_ = 0;
    req_id_ = 0;
    req_wstrb_ = 0;
    req_wdata_ = 0;
}

void MemMappedTargetShell::do_reset(const ResetConfig& config) {
    // 角色 4：⛔ 禁 cleanupRootLocalTxns / cleanupRootSubtree / completeRootTxn
    // 只清本地服务槽 / 请求 FIFO / 本地表
    releaseQueuedRequests();
    clearLocalServiceState();
    // 基类：排空镜像端口入向队列（req_in）+ clearLocalTxns
    TlmUnit::do_reset(config);
}

namespace {
struct MemMappedTargetShellRegistrar {
    MemMappedTargetShellRegistrar() {
        ensure_mem_mapped_target_shell_registered();
    }
};
const MemMappedTargetShellRegistrar kRegistrar{};
}  // namespace

void ensure_mem_mapped_target_shell_registered() {
    static std::once_flag flag;
    std::call_once(flag, []() {
        ::ModuleFactory::registerModule<MemMappedTargetShell>("MemMappedTargetShell");
    });
}

}  // namespace tlm_unit::mem_mapped
