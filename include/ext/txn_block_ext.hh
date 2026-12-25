// include/ext/txn_block_ext.hh
// TxnBlockExt —— 唯一的事务身份 payload extension（ADR-X.20 D2）
//
// 设计意图:
//   - POD `TxnBlock` 不能直接继承 `tlm_extension<T>`（继承即带虚函数 ⇒ 非 POD）
//     ⇒ 拆成「POD 数据 + 薄包装」两层
//   - 本类是仓内**唯一**的事务身份 extension（旧的事务身份 extension 已退役）
//   - 该载体只用于**外部 TlmUnit↔TlmUnit Packet 跳**（不经 ChStream adapter）；
//     壳内 ChStream 跳改用 Bundle 扁平字段（ChStream 边界重建 Packet ⇒ extension 必丢）
//
// 作者: CppTLM Team
// 日期: 2026-12-02
#ifndef EXT_TXN_BLOCK_EXT_HH
#define EXT_TXN_BLOCK_EXT_HH

#include "core/txn_block.hh"
#include "tlm_legacy/tlm_stub.hh"
#include <cstdint>

/// 事务身份的 payload extension 薄包装（`TxnBlock` 是它的载荷）
class TxnBlockExt : public tlm::tlm_extension<TxnBlockExt> {
public:
    tlm_unit::TxnBlock block{};

    tlm_extension_base* clone() const override { return new TxnBlockExt(*this); }

    void copy_from(const tlm_extension_base& ext) override {
        block = static_cast<const TxnBlockExt&>(ext).block;
    }

    void reset() { block = tlm_unit::TxnBlock{}; }
};

namespace tlm_unit {

/// 读取事务身份（**不存在 ⇒ 全 0 块**，即「未携带」哨兵）
inline TxnBlock get_txn_block(const tlm::tlm_generic_payload& p) {
    const TxnBlockExt* ext = p.get_extension<TxnBlockExt>();
    return ext ? ext->block : TxnBlock{};
}

/**
 * @brief 挂载/替换事务身份 —— 负责 delete 旧指针（TLM 2.0 语义，B-13）
 *
 * ⚠️ 禁止调用点零散手写 `set_extension(new TxnBlockExt{...})`：旧指针泄漏。
 */
inline void replace_txn_block(tlm::tlm_generic_payload& p, const TxnBlock& b) {
    auto* ext = new TxnBlockExt();
    ext->block = b;
    delete p.set_extension(ext);  // 旧指针（可能为 nullptr）由本函数回收
}

}  // namespace tlm_unit

#endif  // EXT_TXN_BLOCK_EXT_HH
