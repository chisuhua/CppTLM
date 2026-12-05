// include/poc/poc_forward_leaf.hh
// PoC 透传侧 ChStream 叶子 —— 请求/响应**原样回交**
//
// 功能描述：把壳交给它的请求回交（供壳做 E2 回声校验 + 出向转发），
//           把壳交给它的响应回交（供壳做 E4 回声驱动选腿）
// 作者：CppTLM Team
// 日期：2026-12-04
//
// ⚠️ **转发者身份禁令**（`ADR-X.18` D6）：本叶子 ⛔ **不改写** `TxnBlock` 除 `handle`
//    外的 7 字段 ⇒ 请求/响应**逐字节原样**回交。
// ⚠️ 本叶子 ⛔ **不分配**任何 handle（转发时不得另分新 handle）。
#ifndef POC_POC_FORWARD_LEAF_HH
#define POC_POC_FORWARD_LEAF_HH

#include "bundles/cache_bundles_tlm.hh"
#include "core/chstream_module.hh"
#include "framework/stream_adapter.hh"
#include <cstdint>
#include <string>

namespace poc {

/// 透传侧叶子：四件套（req_in / req_out / resp_in / resp_out）
class PocForwardLeaf : public ChStreamModuleBase {
public:
    PocForwardLeaf(const std::string& n, EventQueue* eq) : ChStreamModuleBase(n, eq) {}

    // ── 生产 `StreamAdapter` 要求的 **4 个 accessor** ──
    // ⚠️ `StreamAdapter::tick()` **无条件** flush `req_out()` 与 `resp_out()`
    //    ⇒ 叶子必须暴露全部 4 个；未使用的方向**永不 write** ⇒ `valid()` 恒 false
    //    ⇒ 生产适配器会跳过它（⛔ 不得写脏数据到未使用的方向）。
    cpptlm::InputStreamAdapter<bundles::CacheReqBundle>& req_in() { return req_in_; }
    cpptlm::OutputStreamAdapter<bundles::CacheReqBundle>& req_out() { return req_out_; }
    cpptlm::InputStreamAdapter<bundles::CacheRespBundle>& resp_in() { return resp_in_; }
    cpptlm::OutputStreamAdapter<bundles::CacheRespBundle>& resp_out() { return resp_out_; }

    void set_stream_adapter(cpptlm::StreamAdapterBase* adapter) override { adapter_ = adapter; }

    /// 变异 fixture：关闭转发（P-5.7 / P-5.8 看门狗反向；P-6.2b）
    void set_forwarding_enabled(bool v) { forwarding_enabled_ = v; }

    void tick() override {
        // 请求：原样回交（D6：⛔ 不改身份字段）
        if (forwarding_enabled_ && req_in_.valid()) {
            req_out_.write(req_in_.data());
            req_in_.consume();
            ++forwarded_requests_;
        }
        // 响应：原样回交
        if (forwarding_enabled_ && resp_in_.valid()) {
            resp_out_.write(resp_in_.data());
            resp_in_.consume();
            ++forwarded_responses_;
        }
        if (adapter_) adapter_->tick();
    }

    uint64_t forwarded_requests() const { return forwarded_requests_; }
    uint64_t forwarded_responses() const { return forwarded_responses_; }

private:
    cpptlm::InputStreamAdapter<bundles::CacheReqBundle> req_in_;
    cpptlm::OutputStreamAdapter<bundles::CacheReqBundle> req_out_;
    cpptlm::InputStreamAdapter<bundles::CacheRespBundle> resp_in_;
    cpptlm::OutputStreamAdapter<bundles::CacheRespBundle> resp_out_;
    cpptlm::StreamAdapterBase* adapter_ = nullptr;
    bool forwarding_enabled_ = true;
    uint64_t forwarded_requests_ = 0;
    uint64_t forwarded_responses_ = 0;
};

}  // namespace poc

#endif  // POC_POC_FORWARD_LEAF_HH
