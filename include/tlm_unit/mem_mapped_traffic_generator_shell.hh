// include/tlm_unit/mem_mapped_traffic_generator_shell.hh
// 生成器壳（M5）：外部 1 个 canonical Initiator `req_out`；内部持 master L3 叶
// 契约：ADR-X.29 D29-2 / D29-5 / D29-6 · doc22 §3.4 / §4 / §7 · design.md §6
// 作者 CppTLM Team / 日期 2026-12-31
#ifndef TLM_UNIT_MEM_MAPPED_TRAFFIC_GENERATOR_SHELL_HH
#define TLM_UNIT_MEM_MAPPED_TRAFFIC_GENERATOR_SHELL_HH

#include "core/tlm_unit.hh"
#include "core/tlm_unit_packet_port.hh"
#include "tlm_unit/mem_mapped_master_gen_leaf.hh"

#include <array>
#include <cstddef>
#include <cstdint>
#include <deque>
#include <memory>
#include <string>
#include <unordered_map>
#include <vector>

namespace tlm_unit::mem_mapped {

/// 生成器壳：`TxnBlock` 身份/账本 / `id` 租约池 / 上界 / 错误计数 / 复位角色 2。
class MemMappedTrafficGeneratorShell : public TlmUnit {
public:
    explicit MemMappedTrafficGeneratorShell(const std::string& n, EventQueue* eq);
    ~MemMappedTrafficGeneratorShell() override = default;

    std::string get_module_type() const override { return "MemMappedTrafficGeneratorShell"; }

    void on_config_loaded() override;
    void tick() override;
    void do_reset(const ResetConfig& config) override;

    /// 外部请求出口（canonical Initiator，标签 `req_out`）
    cpptlm::TlmUnitPacketPortInitiator* reqOut() { return req_out_.get(); }

    /// payload 类型 id（两端壳同名注册 ⇒ 同一 id；⛔ 硬编码数值）
    static std::uint8_t payload_type_id();

    /// 事务层结果观测记录（响应终结时写入；`handle` 为全局 handle）
    struct ResponseRecord {
        std::uint64_t handle = 0;
        std::uint8_t id = 0;
        std::uint8_t resp = 0;
        bool corrupt = false;
        bool last = false;
        bool is_write = false;
        std::uint32_t data = 0;
    };

    /// 出向请求观测记录（请求 `fire` 时写入；`handle` 为全局 handle）
    struct RequestRecord {
        std::uint64_t handle = 0;
        std::uint8_t id = 0;
        std::uint8_t opcode = 0;
        std::uint8_t size = 0;
        std::uint8_t beat_len = 0;
        std::uint8_t burst = 0;
        std::uint8_t wstrb = 0;
        std::uint32_t addr = 0;
        std::uint32_t data = 0;
        bool is_write = false;
    };

    // ---- 观测（计数） ----
    std::uint64_t issuedRequests() const { return issued_requests_; }
    std::uint64_t okResponses() const { return ok_responses_; }
    std::uint64_t errorResponses() const { return error_responses_; }
    std::uint64_t permitsIssued() const { return permits_granted_; }
    std::uint64_t elapsedCycles() const { return elapsed_cycles_; }
    std::uint64_t maxCycles() const { return max_cycles_; }
    std::size_t activeLeases() const;
    bool isDone() const;
    const std::vector<ResponseRecord>& responseLog() const { return response_log_; }
    const std::vector<RequestRecord>& requestLog() const { return request_log_; }

    /// 强制以指定 `id` 下发许可（⛔ 生产自动分配路径不经此入口；负例用）：
    /// `id` 已租未释放 ⇒ fail-loud；否则同内部许可下发路径（计 permits / 计时起点）。
    void issuePermitWithId(std::uint8_t id);

    /// 回执通道 `completed(id)`：id 无 active 租约 / 尚未绑定 handle / 本地非 active ⇒ fail-loud
    void onCompletedReceipt(std::uint8_t id);

    /// 观测：内部 master 叶（只读 / 非 const）
    const MemMappedMasterGenLeaf* masterLeaf() const { return master_leaf_.get(); }
    MemMappedMasterGenLeaf* masterLeaf() { return master_leaf_.get(); }

private:
    /// 合法响应暂存项（待注入 master 叶响应侧 In 槽）
    struct PendingResponse {
        std::uint64_t handle = 0;
        std::uint8_t id = 0;
        std::uint8_t resp = 0;
        bool corrupt = false;
        bool last = false;
        bool is_write = false;
        std::uint32_t data = 0;
    };

    void drainResponses();
    void handleInboundResponse(Packet* pkt);

    void driveLeafEnvPhase1();
    void maybeIssuePermit();
    void settleLeafLastBeat();
    void sendRequestFromBeat(bool is_write);
    void completeFrontResponse(bool is_read_beat);

    std::uint8_t allocateLeaseId();
    void releaseLease(std::uint8_t id, std::uint64_t handle);
    void clearLocalAfterError(std::uint64_t handle);
    void clearLocalShellState();
    bool anyLeaseActive() const;

    std::unique_ptr<cpptlm::TlmUnitPacketPortInitiator> req_out_;
    std::unique_ptr<MemMappedMasterGenLeaf> master_leaf_;

    // 参数面（壳自有键；其余转发给 master 叶）
    std::uint64_t max_outstanding_ = 1;
    std::uint64_t num_requests_ = 0;
    std::uint64_t max_cycles_ = 10000;

    // 计数与计时
    std::uint64_t issued_requests_ = 0;
    std::uint64_t ok_responses_ = 0;
    std::uint64_t error_responses_ = 0;
    std::uint64_t permits_granted_ = 0;
    std::uint64_t elapsed_cycles_ = 0;
    bool timing_started_ = false;

    // id 租约池（16 槽；首刀只激活 1 槽）
    std::array<bool, 16> id_leased_{};
    std::array<std::uint64_t, 16> id_to_handle_{};
    std::unordered_map<std::uint64_t, std::uint8_t> handle_to_id_;
    std::unordered_map<std::uint64_t, bool> handle_is_write_;
    std::uint8_t id_cursor_ = 0;

    // 响应暂存 FIFO 与事务层结果观测记录
    std::deque<PendingResponse> pending_responses_;
    std::vector<ResponseRecord> response_log_;
    std::vector<RequestRecord> request_log_;
};

/// 注册入口（`std::once_flag`，幂等）
void ensure_mem_mapped_traffic_generator_shell_registered();

}  // namespace tlm_unit::mem_mapped

#endif  // TLM_UNIT_MEM_MAPPED_TRAFFIC_GENERATOR_SHELL_HH
