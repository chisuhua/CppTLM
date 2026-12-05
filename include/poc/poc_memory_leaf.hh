// include/poc/poc_memory_leaf.hh
// PoC 接收侧 ChStream 叶子 —— 带真 backing 的读写应答
//
// 功能描述：读请求 ⇒ 回填 backing 读值；写请求 ⇒ 落 backing；响应**继承请求身份**
// 作者：CppTLM Team
// 日期：2026-12-04
//
// ⚠️ **身份继承**：照 `MemoryTLM:249` 的 `from_block(to_block(req), resp)`
//    ⇒ 响应 Bundle 携带请求的 8 个身份字段（壳的回声校验据此通过）。
// ⚠️ **必须注入真 backing**（`P-1.2`）：无 backing 时写 `0xDEADBEEF`
//    ⇒ 「读数据正确」判据**失去判别力**。
#ifndef POC_POC_MEMORY_LEAF_HH
#define POC_POC_MEMORY_LEAF_HH

#include "bundles/cache_bundles_tlm.hh"
#include "core/chstream_module.hh"
#include "core/txn_block.hh"
#include "framework/stream_adapter.hh"
#include <cstdint>
#include <cstring>
#include <string>

namespace poc {

/// 接收侧叶子：读写 + 身份继承
class PocMemoryLeaf : public ChStreamModuleBase {
public:
    PocMemoryLeaf(const std::string& n, EventQueue* eq) : ChStreamModuleBase(n, eq) {}

    /// 注入真 backing（⛔ 缺省 nullptr ⇒ 读回 `0xDEADBEEF`，判据无判别力）
    void set_backing_view(uint8_t* ptr, uint64_t size_bytes) noexcept {
        backing_ = ptr;
        backing_size_ = size_bytes;
    }

    // ── 变异 fixture（⛔ 缺省全关）──
    /// 写不落盘（P-1.3 / P-1.9 反向：写后读回对拍必红）
    void set_read_only(bool v) { read_only_ = v; }
    /// 响应身份覆写为给定 handle（P-1.10 / P-4.2 反向：回一个本端未发出的 handle）
    void set_override_response_handle(uint64_t h) { override_response_handle_ = h; }

    // ── 生产 `StreamAdapter` 要求的 **4 个 accessor** ──
    // ⚠️ `StreamAdapter::tick()` **无条件** flush `req_out()` 与 `resp_out()`
    //    ⇒ 叶子必须暴露全部 4 个；未使用的方向**永不 write** ⇒ `valid()` 恒 false
    //    ⇒ 生产适配器会跳过它（⛔ 不得写脏数据到未使用的方向）。
    cpptlm::InputStreamAdapter<bundles::CacheReqBundle>& req_in() { return req_in_; }
    cpptlm::OutputStreamAdapter<bundles::CacheReqBundle>& req_out() { return req_out_; }
    cpptlm::InputStreamAdapter<bundles::CacheRespBundle>& resp_in() { return resp_in_; }
    cpptlm::OutputStreamAdapter<bundles::CacheRespBundle>& resp_out() { return resp_out_; }

    void set_stream_adapter(cpptlm::StreamAdapterBase* adapter) override { adapter_ = adapter; }

    void tick() override {
        if (req_in_.valid()) {
            const bundles::CacheReqBundle& req = req_in_.data();
            bundles::CacheRespBundle resp{};
            // ⭐ 身份继承（8 字段逐位）—— 壳的回声校验据此通过
            tlm_unit::from_block(tlm_unit::to_block(req), resp);
            if (override_response_handle_ != 0) {
                resp.txn_handle.write(override_response_handle_);   // 变异：回声必不匹配
            }

            const bool is_write = req.is_write.read() != 0;
            const uint64_t addr = req.address.read();
            const uint64_t sz = req.size.read();
            const uint64_t cap = backing_size_;

            if (backing_ == nullptr || addr + sz > cap) {
                resp.error_code.write(1);        // OUT_OF_RANGE
                resp.is_hit.write(0);
                resp.data.write(0xDEADBEEF);
            } else if (is_write) {
                const uint64_t val = req.data.read();
                if (!read_only_) {
                    std::memcpy(backing_ + addr, &val, (sz < 8 ? sz : 8));
                }
                resp.error_code.write(0);
                resp.is_hit.write(1);
                resp.data.write(0);
                ++writes_;
            } else {
                uint64_t val = 0;
                std::memcpy(&val, backing_ + addr, (sz < 8 ? sz : 8));
                resp.error_code.write(0);
                resp.is_hit.write(1);
                resp.data.write(val);
                ++reads_;
            }
            resp_out_.write(resp);
            req_in_.consume();
        }
        if (adapter_) adapter_->tick();
    }

    uint64_t reads() const { return reads_; }
    uint64_t writes() const { return writes_; }

private:
    cpptlm::InputStreamAdapter<bundles::CacheReqBundle> req_in_;
    cpptlm::OutputStreamAdapter<bundles::CacheRespBundle> resp_out_;
cpptlm::OutputStreamAdapter<bundles::CacheReqBundle> req_out_;
cpptlm::InputStreamAdapter<bundles::CacheRespBundle> resp_in_;
    cpptlm::StreamAdapterBase* adapter_ = nullptr;
    uint8_t* backing_ = nullptr;
    uint64_t backing_size_ = 0;
    bool read_only_ = false;
    uint64_t override_response_handle_ = 0;
    uint64_t reads_ = 0;
    uint64_t writes_ = 0;
};

}  // namespace poc

#endif  // POC_POC_MEMORY_LEAF_HH
