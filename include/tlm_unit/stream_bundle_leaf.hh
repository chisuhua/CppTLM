// include/tlm_unit/stream_bundle_leaf.hh
// L1：协议无关的 Bundle 叶子基类（ADR-X.26 D26-1）。
// ⛔ 本头不得出现协议族专属标识符、不得 include 任何 mem_mapped_* 头（AC-2 可机判）。
// 命名空间：全局 `tlm_unit`（与全局 `TlmUnit` / `ChStreamModuleBase` 同域；⛔ 不放 cpptlm:: 下，
//   否则会遮蔽 doc21 §3.1 规定的全局 `tlm_unit::mem_mapped` 常量命名空间）。
// 作者 CppTLM Team / 日期 2026-12-29
#ifndef TLM_UNIT_STREAM_BUNDLE_LEAF_HH
#define TLM_UNIT_STREAM_BUNDLE_LEAF_HH

#include "core/chstream_module.hh"

#include <stdexcept>
#include <string>

namespace tlm_unit {

class StreamBundleLeafBase : public ChStreamModuleBase {
public:
    StreamBundleLeafBase(const std::string& name, EventQueue* eq)
        : ChStreamModuleBase(name, eq) {}

    /// 叶子**不 mirror** 任何 ChStream 端口 ⇒ 外部 adapter 注入一律拒绝。
    /// nullptr 接受（装配期 Step 7a 对未注册 adapter 的类型走既有 DPRINTF+continue 语义）。
    void set_stream_adapter(cpptlm::StreamAdapterBase* adapter) override {
        if (adapter != nullptr) {
            throw std::runtime_error(
                "StreamBundleLeafBase: stream adapter injection rejected; "
                "the leaf owns no mirrored ChStream ports");
        }
    }

protected:
    /// 通用复位编排：清叶持有的流槽/暂存 → 复位 backend → （基类语义为空）。
    void do_reset(const ResetConfig& config) override {
        (void)config;
        reset_leaf_state();
        reset_backend();
    }

    /// 子类钩子：清理本叶持有的流槽/暂存（RAM 等持久内容不在此清）。
    virtual void reset_leaf_state() {}

    /// 子类钩子：复位 backend（清 FSM/暂存，保 RAM 内容）。
    virtual void reset_backend() {}
};

}  // namespace tlm_unit

#endif  // TLM_UNIT_STREAM_BUNDLE_LEAF_HH
