// include/ext/mem_mapped_protocol_exts.hh
// MemMapped 协议字段的业务专属 tlm_extension（ADR-X.29 D29-7 / doc22 §10.3）
// - 只承载**业务协议内容**（opcode/size/beat_len/burst/id/wstrb/resp/corrupt/id/last）
// - ⛔ 不含 TxnBlock 8 字段（handle/parent/sibling_*/completion/type_id/len/flags）
// - ⛔ 不含 addr（走 payload->get_address()）· ⛔ 不含 data（走 payload->data）
// 作者 CppTLM Team / 日期 2026-12-31
#ifndef EXT_MEM_MAPPED_PROTOCOL_EXTS_HH
#define EXT_MEM_MAPPED_PROTOCOL_EXTS_HH

#include "tlm_legacy/tlm_stub.hh"

#include <cstdint>

namespace tlm_unit::mem_mapped {

/// MemMapped 请求侧业务 extension（MemMapped 族协议字段全集，读/写通用）。
class MemMappedReqExt : public tlm::tlm_extension<MemMappedReqExt> {
public:
    std::uint8_t opcode = 0;
    std::uint8_t size = 0;
    std::uint8_t beat_len = 0;  // 拍数 − 1（首刀恒 0）；⛔ 与 TxnBlock.len 同名异义
    std::uint8_t burst = 0;
    std::uint8_t id = 0;
    std::uint8_t wstrb = 0;

    tlm::tlm_extension_base* clone() const override { return new MemMappedReqExt(*this); }

    void copy_from(const tlm::tlm_extension_base& ext) override {
        *this = static_cast<const MemMappedReqExt&>(ext);
    }
};

/// MemMapped 响应侧业务 extension。
class MemMappedRespExt : public tlm::tlm_extension<MemMappedRespExt> {
public:
    std::uint8_t resp = 0;
    bool corrupt = false;
    std::uint8_t id = 0;
    bool last = false;

    tlm::tlm_extension_base* clone() const override { return new MemMappedRespExt(*this); }

    void copy_from(const tlm::tlm_extension_base& ext) override {
        *this = static_cast<const MemMappedRespExt&>(ext);
    }
};

}  // namespace tlm_unit::mem_mapped

#endif  // EXT_MEM_MAPPED_PROTOCOL_EXTS_HH
