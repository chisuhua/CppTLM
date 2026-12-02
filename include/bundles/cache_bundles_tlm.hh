// include/bundles/cache_bundles_tlm.hh
// Cache Bundle 定义（轻量级，不依赖 CppHDL AST）
// 功能描述：定义 Cache 请求/响应 Bundle，身份字段与 `TxnBlock` 逐项一致
//           （ADR-X.20 D9 / V-15 映射表）。该文件为 TLM 侧 Bundle，被
//           StreamAdapter 与 PIMPL Wrapper 共同使用。
//           ⚠️ 事务级分片字段已归事务层（D9）⇒ 本文件不再有
//           parent_id / fragment_id / fragment_total；拍语义 first/last 保留。
// 作者 CppTLM Team / 日期 2026-04-12
// 更新：2026-12-02 身份字段改版（txn_handle/parent_handle/sibling_*/completion/
//                type_id/payload_len/flags）—— change cpptlm-tlm-unit-kernel
#ifndef BUNDLES_CACHE_BUNDLES_TLM_HH
#define BUNDLES_CACHE_BUNDLES_TLM_HH

#include "bundles/cpphdl_types.hh"
#include <cstdint>
#include <string>

namespace bundles {

/**
 * @brief Cache 请求 Bundle（轻量级 TLM 侧）
 *
 * 身份字段（与 `tlm_unit::TxnBlock` 逐项对应，见 ADR-X.20 §4.2 映射表）：
 *   - txn_handle    : 全局事务句柄（0 = 未设置）
 *   - parent_handle : 直接父句柄（0 = 根事务）
 *   - sibling_index : 同父下的序号（0-based）
 *   - sibling_total : 同父下的总数（0 非法）
 *   - completion    : 父侧动作（NONE/REASSEMBLE/AGGREGATE）
 *   - type_id       : 载荷类型
 *   - payload_len   : payload->data 有效字节数（传输语义；≠ size）
 *   - flags         : 预留位（Phase 1 恒 0）
 *
 * 业务字段：
 *   - address  : 请求地址（64-bit）
 *   - size     : 请求大小（字节，协议语义；≠ payload_len）
 *   - is_write : 写标志（true=write, false=read）
 *   - data     : 写数据首 8 字节
 */
struct CacheReqBundle : public bundle_base {
    ch_uint<64> txn_handle;
    ch_uint<64> parent_handle;    // 0 = 根事务
    ch_uint<8>  sibling_index;    // 同父序号（0-based）
    ch_uint<8>  sibling_total;    // 同父总数（1 = 不分片）
    ch_uint<8>  completion;       // 父侧动作分类
    ch_uint<8>  type_id;          // 载荷类型
    ch_uint<16> payload_len;      // payload->data 有效字节
    ch_uint<8>  flags;            // 预留位
    ch_uint<64> address;
    ch_uint<8>  size;
    ch_bool     is_write;
    ch_uint<64> data;

    CacheReqBundle() = default;
    CacheReqBundle(uint64_t handle, uint64_t addr, uint8_t sz, bool wr, uint64_t d)
        : txn_handle(handle), parent_handle(0), sibling_index(0), sibling_total(1)
        , completion(0), type_id(0), payload_len(0), flags(0)
        , address(addr), size(sz), is_write(wr), data(d) {}

    // 构造带兄弟/聚合元数据的版本（多片请求场景）
    CacheReqBundle(uint64_t handle, uint64_t parent, uint8_t sib_index, uint8_t sib_total,
                   uint64_t addr, uint8_t sz, bool wr, uint64_t d)
        : txn_handle(handle), parent_handle(parent), sibling_index(sib_index)
        , sibling_total(sib_total), completion(0), type_id(0), payload_len(0), flags(0)
        , address(addr), size(sz), is_write(wr), data(d) {}

    // 谓词（事务语义；拍语义请用 sibling_index/sibling_total）
    bool is_first_sibling() const { return sibling_index.read() == 0; }
    bool is_last_sibling() const { return sibling_index.read() + 1 >= sibling_total.read(); }
    bool is_root() const { return parent_handle.read() == 0; }
};

/**
 * @brief Cache 响应 Bundle（轻量级 TLM 侧）
 *
 * 身份字段与请求侧同构（叶子的响应必须回声身份；壳在打包前用 outstanding 覆写）。
 * 业务字段：data / is_hit / error_code；first / last 是**拍语义**（D9 保留）。
 */
struct CacheRespBundle : public bundle_base {
    ch_uint<64> txn_handle;
    ch_uint<64> parent_handle;
    ch_uint<8>  sibling_index;
    ch_uint<8>  sibling_total;
    ch_uint<8>  completion;
    ch_uint<8>  type_id;
    ch_uint<16> payload_len;
    ch_uint<8>  flags;
    ch_uint<64> data;
    ch_bool     is_hit;
    ch_uint<8>  error_code;
    ch_bool     first;            // 拍语义：首拍
    ch_bool     last;             // 拍语义：末拍

    CacheRespBundle() = default;
    CacheRespBundle(uint64_t handle, uint64_t d, bool hit, uint8_t err = 0)
        : txn_handle(handle), parent_handle(0), sibling_index(0), sibling_total(1)
        , completion(0), type_id(0), payload_len(0), flags(0)
        , data(d), is_hit(hit), error_code(err), first(true), last(true) {}
};

} // namespace bundles

#endif // BUNDLES_CACHE_BUNDLES_TLM_HH
