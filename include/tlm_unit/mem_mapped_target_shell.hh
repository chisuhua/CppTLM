// include/tlm_unit/mem_mapped_target_shell.hh
// 对端壳（M4/M5）：外部仅 1 个 Target `req_in` + 同 pair 反向回程；壳内持 DUT 叶
// 契约：ADR-X.29 D29-2 / D29-5 · doc22 §3.4 / §7 · design.md §7
// 作者 CppTLM Team / 日期 2026-12-31
#ifndef TLM_UNIT_MEM_MAPPED_TARGET_SHELL_HH
#define TLM_UNIT_MEM_MAPPED_TARGET_SHELL_HH

#include "core/tlm_unit.hh"
#include "core/tlm_unit_packet_port.hh"
#include "tlm_unit/mem_mapped_leaf.hh"

#include <cstddef>
#include <cstdint>
#include <deque>
#include <memory>
#include <string>

namespace tlm_unit::mem_mapped {

/// 对端壳（客体）：外部 = 单 Target `req_in`（响应经同 pair 反向回程 `req_in->send(rsp)`）。
/// 复位角色 4（⛔ 不调 cleanupRootLocalTxns / cleanupRootSubtree / completeRootTxn）。
class MemMappedTargetShell : public TlmUnit {
public:
    explicit MemMappedTargetShell(const std::string& n, EventQueue* eq);
    ~MemMappedTargetShell() override;

    std::string get_module_type() const override { return "MemMappedTargetShell"; }

    void on_config_loaded() override;
    void tick() override;
    void do_reset(const ResetConfig& config) override;

    /// 外部请求入口（唯一外部端口；标签 `req_in`）
    cpptlm::TlmUnitPacketPortTarget* reqIn() { return req_in_.get(); }

    /// payload 类型 id（与生成器壳同名注册 ⇒ 同一 id；⛔ 硬编码数值）
    static std::uint8_t payload_type_id();

    // ---- 观测 ----
    const std::string& dutModel() const { return dut_model_; }
    std::size_t pendingRequestCount() const { return req_fifo_.size(); }
    bool isServing() const { return serving_; }
    std::uint64_t servedRequests() const { return served_requests_; }
    const MemMappedSlaveLeafBase* dutLeaf() const { return dut_leaf_.get(); }
    MemMappedSlaveLeafBase* dutLeaf() { return dut_leaf_.get(); }

private:
    enum class Stage : std::uint8_t { None, DriveRdReq, DriveWrAddr, DriveWrBeat, WaitResp };

    void drainPortRequests();
    void startService(Packet* pkt, const tlm_unit::TxnBlock& block);
    void driveLeafEnvPhase1();
    void settleLeafOutput();
    void sendResponseFromBeat(bool is_read);
    void releaseQueuedRequests();
    void clearLocalServiceState();

    std::unique_ptr<cpptlm::TlmUnitPacketPortTarget> req_in_;
    std::unique_ptr<MemMappedSlaveLeafBase> dut_leaf_;
    std::string dut_model_ = "ram";

    /// 壳自有请求 FIFO（`req_in->drainRequest()` 取出的 Packet* 所有权归壳）
    std::deque<Packet*> req_fifo_;

    // 单服务槽（仅 1 笔在服务；其余留队）
    bool serving_ = false;
    Stage stage_ = Stage::None;
    std::uint64_t service_handle_ = 0;
    tlm_unit::TxnBlock service_block_{};
    CmdType service_cmd_ = CMD_INVALID;
    bool service_is_write_ = false;
    std::uint32_t req_addr_ = 0;
    std::uint32_t req_opcode_ = 0;
    std::uint32_t req_size_ = 0;
    std::uint32_t req_beat_len_ = 0;
    std::uint32_t req_burst_ = 0;
    std::uint32_t req_id_ = 0;
    std::uint32_t req_wstrb_ = 0;
    std::uint32_t req_wdata_ = 0;

    std::uint64_t served_requests_ = 0;
};

/// 注册入口（`std::once_flag`，幂等）
void ensure_mem_mapped_target_shell_registered();

}  // namespace tlm_unit::mem_mapped

#endif  // TLM_UNIT_MEM_MAPPED_TARGET_SHELL_HH
