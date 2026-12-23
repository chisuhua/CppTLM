// include/core/tlm_unit_packet_shell.hh
// TlmUnitPacketShell —— 生产 TlmUnit 壳（ADR-X.22 D6 / V22-17 · change cpptlm-tlm-unit-json-assembly AC-14 可用物）
//
// 设计意图:
//   - TlmUnit 族的**生产样板**：外部 Packet 平面 + 壳内 ChStream 平面 + `on_assembled()` 内接
//     ⇒ 后续壳可照此实现（⛔ 不得以测试 fixture 冒充生产壳 —— AC-14 明令）
//   - ⛔ 平面不可混（ADR-X.21 D3b）：**外部只暴露 Packet**；Bundle 只在壳内流动
//   - 钩子自建的 `PortPair` 经 `collectExternalPairs()` 移交 ⇒ 进入装配期环检测图（V22-19）
//   - 端口**类型级声明**（构造期 mirrorExisting 注册）⇒ 端口存在性不依赖 JSON 是否写
//     `params`（ADR-X.22 D1 / AC-1）
//
// 方向约定（ADR-X.18 D1~D8）:
//   - 外部**请求**入口 = `TlmUnitPacketPortTarget`（`recvReq` ⇒ 入队；壳在 `tick()` 取走）
//   - 外部**响应**出口 = `TlmUnitPacketPortInitiator`（`direction=Response` ⇒ 环检测落 resp 子图）
//   - 壳内请求出口 = `ChStreamInitiatorPort` → leaf 的 `req_in`
//   - 壳内响应入口 = `ShellInletPort<CacheRespBundle>` ← leaf 的 `resp_out`
//
// 层次职责:
//   - 外部请求（Packet）→ 壳解码（`decode_external_request`）→ 编码成 Bundle
//     （`encode_shell_request`）→ 经壳内 ChStream 平面发给 leaf
//   - leaf 响应（Bundle）→ 壳回声校验 + **强制覆写身份**（`complete_from_leaf`）→ 编码成
//     Packet（`encode_external_response`）→ 经外部 Packet 平面发回
//
// 作者: CppTLM Team
// 日期: 2026-12-10
#ifndef CORE_TLM_UNIT_PACKET_SHELL_HH
#define CORE_TLM_UNIT_PACKET_SHELL_HH

#include "bundles/cache_bundles_tlm.hh"
#include "core/tlm_unit.hh"
#include "core/tlm_unit_codec.hh"
#include "core/tlm_unit_packet_port.hh"
#include "core/tlm_unit_shell_port.hh"
#include "framework/stream_adapter.hh"
#include "framework/transaction_tracker.hh"

#include <cstdint>
#include <memory>
#include <string>
#include <vector>

/// 生产 TlmUnit 壳（外部 Packet 平面 ↔ 壳内 ChStream 平面）
class TlmUnitPacketShell : public TlmUnit {
public:
    explicit TlmUnitPacketShell(const std::string& n, EventQueue* eq);
    ~TlmUnitPacketShell() override = default;

    /// 装配后内接：壳内 ChStream 平面 ↔ leaf 的 `req_in` / `resp_out`（ADR-X.22 D2）
    ///
    /// ⚠️ 幂等：重复调用不得重复建 pair（AC-3）⇒ `wired_` 守卫。
    void on_assembled() override;

    /// 移交钩子自建的 pair ⇒ 进入装配期环检测图（ADR-X.22 V22-19）
    void collectExternalPairs(std::vector<std::unique_ptr<PortPair>>& out) override;

    /// 运行期：外部请求 → leaf；leaf 响应 → 外部响应
    void tick() override;

    /// 复位：按角色收口账本、清本地槽/适配器/端口入向队列 + 基类 do_reset
    /// （ADR-X.25 D25-3；C1 hardening I1，见 doc20 §4.4 / 本 change LEAF-SHELL-09）
    void do_reset(const ResetConfig& config) override;

    std::string get_module_type() const override { return "TlmUnitPacketShell"; }

    /// 是否有在途外部请求（只读观测口；测试/运维用）
    bool hasOutstandingRequest() const { return !outstanding_.empty(); }

    /// payload 类型 id —— **进程内首次跨边界发送之前**必须已注册
    /// （`payload_type_registry`；未注册 ⇒ 边界校验拒收，见 `tlm_unit_codec.hh` 的 `require_registered_payload_type`）
    static uint8_t payload_type_id();

    /// 外部请求入口端口（供驱动接线 / 观测）
    cpptlm::TlmUnitPacketPortTarget* externalRequestIn() { return req_in_.get(); }

    /// 外部响应出口端口（供驱动接线 / 观测）
    cpptlm::TlmUnitPacketPortInitiator* externalResponseOut() { return rsp_out_.get(); }

    /// 提交一笔外部请求（所有权转入端口的入向队列 ⇒ 壳在 `tick()` 中取走并释放）
    bool submitExternalRequest(Packet* pkt);

    /// 已发出的外部请求数（观测）
    int issuedRequests() const { return issued_requests_; }

private:
    /// 外部 Packet 平面
    std::unique_ptr<cpptlm::TlmUnitPacketPortTarget> req_in_;
    std::unique_ptr<cpptlm::TlmUnitPacketPortInitiator> rsp_out_;

    /// 壳内 ChStream 平面（只到壳内 —— ADR-X.21 D3b）
    std::unique_ptr<cpptlm::ChStreamInitiatorPort> req_out_port_;
    std::unique_ptr<tlm_unit::ShellInletPort<bundles::CacheRespBundle>> resp_in_port_;

    /// Packet ↔ Bundle 适配器
    cpptlm::OutputStreamAdapter<bundles::CacheReqBundle> req_out_ad_;
    cpptlm::InputStreamAdapter<bundles::CacheRespBundle> resp_in_ad_;

    /// 壳↔叶 配对通道状态机（回声驱动选腿 + 强制覆写身份 · ADR-X.18 D4）
    tlm_unit::ShellOutstanding outstanding_;

    /// 钩子自建的 pair（⇒ 移交给 factory ⇒ 进入环检测图）
    std::vector<std::unique_ptr<PortPair>> pairs_;

    /// 当前在途 handle 是否壳自建（role 1 根所有者；仅 ingress 且入向 handle==0 时为 true）
    bool self_allocated_ = false;

    /// 最近一次 reset 中止的 handle（复位后迟到 leaf 响应丢弃判据）
    uint64_t aborted_handle_ = 0;

    int issued_requests_ = 0;
    bool wired_ = false;
};

#endif  // CORE_TLM_UNIT_PACKET_SHELL_HH
