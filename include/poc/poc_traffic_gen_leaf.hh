// include/poc/poc_traffic_gen_leaf.hh
// PoC 发起侧 ChStream 叶子 —— 自造**确定性**流量序列
//
// 功能描述：按装配期给定的**请求序列**逐拍产生请求并回交给壳；
//           **故意**写**模块私有小 handle** ⇒ 验证「壳强制覆写叶子身份」（P-2.4 / I3）
// 作者：CppTLM Team
// 日期：2026-12-04
//
// ⚠️ **不复用 `TrafficGenTLM`**（doc17 §8 末条）：
//   ① 10% 概率自触发的随机流量**不可复现**地影响「≤N 拍」判据；
//   ② 它用自有 `current_cycle_`（不读 EQ 周期）；
//   ③ 它的 `txn_handle` 是模块私有 id（遗留 #6），改动属 P5/P6 迁移面。
#ifndef POC_POC_TRAFFIC_GEN_LEAF_HH
#define POC_POC_TRAFFIC_GEN_LEAF_HH

#include "bundles/cache_bundles_tlm.hh"
#include "core/chstream_module.hh"
#include "framework/stream_adapter.hh"
#include <cstdint>
#include <string>
#include <vector>

namespace poc {

/// 一条待发请求（确定性；⛔ 无随机）
struct PocReqSpec {
    uint64_t addr = 0;
    uint64_t size = 8;
    bool is_write = false;
    uint64_t value = 0;
};

/// 发起侧叶子：逐拍产生一笔请求（⛔ 不含随机触发）
class PocTrafficGenLeaf : public ChStreamModuleBase {
public:
    PocTrafficGenLeaf(const std::string& n, EventQueue* eq) : ChStreamModuleBase(n, eq) {}

    /// 配置请求序列（由拓扑装配期调用 ⇒ 完全确定性）
    void configure(const std::vector<PocReqSpec>& specs) {
        specs_ = specs;
        produced_ = 0;
    }

    // ── 生产 `StreamAdapter` 要求的 **4 个 accessor** ──
    // ⚠️ `StreamAdapter::tick()` **无条件** flush `req_out()` 与 `resp_out()`
    //    ⇒ 叶子必须暴露全部 4 个；未使用的方向**永不 write** ⇒ `valid()` 恒 false
    //    ⇒ 生产适配器会跳过它（⛔ 不得写脏数据到未使用的方向）。
    cpptlm::InputStreamAdapter<bundles::CacheReqBundle>& req_in() { return req_in_; }
    cpptlm::OutputStreamAdapter<bundles::CacheReqBundle>& req_out() { return req_out_; }
    cpptlm::InputStreamAdapter<bundles::CacheRespBundle>& resp_in() { return resp_in_; }
    cpptlm::OutputStreamAdapter<bundles::CacheRespBundle>& resp_out() { return resp_out_; }

    void set_stream_adapter(cpptlm::StreamAdapterBase* adapter) override { adapter_ = adapter; }

    /// **按需**产出下一笔请求（由壳在**无在途**时驱动 ⇒ 避免同通道第二笔）
    ///
    /// ⚠️ ⛔ 不得在 `tick()` 里**无条件**产出 —— 那会在前一笔仍在途时
    ///    触发「同一配对通道上多笔在途」的 fail-loud（ADR-X.18 D4 / V-25）。
    void produce_next() {
        if (produced_ >= specs_.size()) return;
        {
            const PocReqSpec& spec = specs_[produced_++];
            bundles::CacheReqBundle req{};
            req.address.write(spec.addr);
            req.size.write(static_cast<uint8_t>(spec.size));
            req.is_write.write(spec.is_write ? 1 : 0);
            req.data.write(spec.value);
            // ⭐ **模块私有小 handle**（照 `TrafficGenTLM:408` 的 `issued_+1` 形态）
            //    ⇒ 出壳后必须 == **全局 handle**（壳强制覆写；P-2.4 / I3）。
            req.txn_handle.write(++private_handle_);
            req.parent_handle.write(0);
            req.sibling_index.write(0);
            req.sibling_total.write(1);
            req.completion.write(0);
            req.type_id.write(0);
            req.payload_len.write(0);
            req.flags.write(0);
            req_out_.write(req);
        }
    }

    void tick() override {
        if (adapter_) adapter_->tick();
    }

    /// 叶子写出的**私有** handle 序列（供判据核对：⛔ 不得 == 全局 handle）
    uint64_t private_handle() const { return private_handle_; }
    uint64_t produced() const { return produced_; }

private:
    cpptlm::OutputStreamAdapter<bundles::CacheReqBundle> req_out_;
cpptlm::InputStreamAdapter<bundles::CacheReqBundle> req_in_;
cpptlm::InputStreamAdapter<bundles::CacheRespBundle> resp_in_;
cpptlm::OutputStreamAdapter<bundles::CacheRespBundle> resp_out_;
    cpptlm::StreamAdapterBase* adapter_ = nullptr;
    std::vector<PocReqSpec> specs_;
    uint64_t produced_ = 0;
    uint64_t private_handle_ = 0;   ///< 模块私有小 handle（⛔ 不是全局事务句柄）
};

}  // namespace poc

#endif  // POC_POC_TRAFFIC_GEN_LEAF_HH
