// include/bundles/mem_mapped_bundles_tlm.hh
// MemMapped 5 流 TLM Bundle + canonical 宽度/编码常量（ADR-X.26 D26-2 / doc21 §3）
// 功能描述：canonical MemMapped profile 的 TLM 侧 typed payload 定义与编码常量
// 作者 CppTLM Team / 日期 2026-12-29
#ifndef BUNDLES_MEM_MAPPED_BUNDLES_TLM_HH
#define BUNDLES_MEM_MAPPED_BUNDLES_TLM_HH

#include "bundles/cpphdl_types.hh"

#include <type_traits>

namespace tlm_unit::mem_mapped {

// ---- canonical 宽度常量（单一真源；桥接 .cc 用 static_assert 对齐 CppHDL）----
inline constexpr unsigned kAddrWidth  = 32;
inline constexpr unsigned kIdWidth    = 4;
inline constexpr unsigned kDataWidth  = 32;
inline constexpr unsigned kStrbWidth  = 4;
inline constexpr unsigned kWindowBase = 0;
inline constexpr unsigned kWindowSize = 1024;
inline constexpr unsigned kWords      = 256;

inline constexpr unsigned kOpcodeWidth = 4;
inline constexpr unsigned kRespWidth   = 3;
inline constexpr unsigned kBurstWidth  = 2;
inline constexpr unsigned kSizeWidth   = 3;
inline constexpr unsigned kLenWidth    = 8;

// ---- 字段编码（doc21 §3.1）----
enum class Opcode : unsigned { Get = 0, PutFull = 1, PutPartial = 2 };
enum class Resp   : unsigned { Okay = 0, ExOkay = 1, SlaveErr = 2, DecErr = 3, Retry = 4, Denied = 5 };
enum class Burst  : unsigned { Incr = 0 };

}  // namespace tlm_unit::mem_mapped

namespace bundles {

struct MemMappedRdReqBundle : public bundle_base {
    ch_uint<32> addr;
    ch_uint<4>  opcode;
    ch_uint<3>  size;
    ch_uint<8>  len;
    ch_uint<2>  burst;
    ch_uint<4>  id;
};

struct MemMappedRdBeatBundle : public bundle_base {
    ch_uint<32> data;
    ch_uint<3>  resp;
    ch_bool     corrupt;
    ch_uint<4>  id;
    ch_bool     last;
};

// ⚠ 与 MemMappedRdReqBundle **刻意是两个不同类型**（字段同、语义异）
struct MemMappedWrAddrBundle : public bundle_base {
    ch_uint<32> addr;
    ch_uint<4>  opcode;
    ch_uint<3>  size;
    ch_uint<8>  len;
    ch_uint<2>  burst;
    ch_uint<4>  id;
};

struct MemMappedWrBeatBundle : public bundle_base {
    ch_uint<32> data;
    ch_uint<4>  wstrb;
    ch_bool     last;
};

struct MemMappedWrRespBundle : public bundle_base {
    ch_uint<3>  resp;
    ch_bool     corrupt;
    ch_uint<4>  id;
};

}  // namespace bundles

#endif  // BUNDLES_MEM_MAPPED_BUNDLES_TLM_HH
