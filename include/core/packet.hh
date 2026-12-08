// packet.hh
// CppTLM v2.0 - Packet 类（事务身份 = TxnBlock；错误码 = ErrorContextExt）
#ifndef PACKET_HH
#define PACKET_HH

// tlm types provided by ext/transaction_context_ext.hh and ext/error_context_ext.hh below
#include "core/error_category.hh"
#include "ext/transaction_context_ext.hh"
#include "ext/txn_block_ext.hh"
#include "ext/error_context_ext.hh"
#include "framework/transaction_tracker.hh"
#include <cstdint>
#include <atomic>
#include <unordered_map>

class PacketPool;

enum CmdType {
    CMD_INVALID = 0,
    CMD_READ    = 1,
    CMD_WRITE   = 2
};

enum PacketType {
    PKT_REQ,
    PKT_RESP,
    PKT_STREAM_DATA,
    PKT_CREDIT_RETURN
};

/// `PacketType` 的可读名（错误消息用；⚠️ 不得用裸枚举值）
///
/// ⚠️ 定义在本文件（而非 `core/tlm_unit_codec.hh`）—— TlmUnit 边界校验也要用，
///    而端口头只依赖 `packet.hh`（codec 会带入 bundles/ + framework/，见 ADR-X.21 D2）
inline const char* type_name(PacketType t) {
    switch (t) {
        case PKT_REQ:           return "PKT_REQ";
        case PKT_RESP:          return "PKT_RESP";
        case PKT_STREAM_DATA:   return "PKT_STREAM_DATA";
        case PKT_CREDIT_RETURN: return "PKT_CREDIT_RETURN";
    }
    return "PKT_UNKNOWN";
}

/// 事务类型只有 `PKT_REQ` / `PKT_RESP` 两种（ADR-X.18 D2 末段 + E-4）
inline bool is_transaction_type(PacketType t) { return t == PKT_REQ || t == PKT_RESP; }

/**
 * @brief Packet - TLM 交易承载类
 * 
 * 扩展功能 (v2.0):
 * - transaction_id: 事务句柄（唯一投影 TxnBlock.handle，见 ADR-X.20）
 * - error_code: 错误码（与 ErrorContextExt 同步）
 */
class Packet {
    friend class PacketPool;
public:
    tlm::tlm_generic_payload* payload;
    
    // ========== 流控相关 ==========
    uint64_t stream_id = 0;
    uint64_t seq_num = 0;
    CmdType cmd;
    PacketType type;

    // ========== 时间统计 ==========
    uint64_t src_cycle;
    uint64_t dst_cycle;

    // ========== 依赖关系 ==========
    Packet* original_req = nullptr;
    std::vector<Packet*> dependents;

    // ========== 路由信息 ==========
    std::vector<std::string> route_path;
    int hop_count = 0;
    uint8_t priority = 0;
    uint64_t flow_id = 0;
    int vc_id = 0;

    // ========== 基本判断方法 ==========
    bool isRequest() const { return type == PKT_REQ; }
    bool isResponse() const { return type == PKT_RESP; }
    bool isStream() const { return type == PKT_STREAM_DATA; }
    bool isCredit() const { return type == PKT_CREDIT_RETURN; }

    uint64_t getDelayCycles() const {
        return (dst_cycle >= src_cycle) ? (dst_cycle - src_cycle) : 0;
    }

    uint64_t getEnd2EndCycles() const {
        return original_req ? (dst_cycle - original_req->src_cycle) : getDelayCycles();
    }

    // ========== Transaction ID 方法（改指向唯一投影 TxnBlock，ADR-X.20 D2） ==========

    /**
     * @brief 获取事务句柄（**只读** `TxnBlockExt`；无 extension ⇒ 0）
     *
     * ⚠️ 已取消对 `stream_id` 的静默回退（ADR-X.20 A-22③）——
     *    `stream_id` 只保留链路序号语义。
     */
    uint64_t get_transaction_id() const {
        if (!payload) return 0;
        return tlm_unit::get_txn_block(*payload).handle;
    }

    /**
     * @brief 设置事务句柄（写唯一投影；不再同步 `stream_id`）
     *
     * ⚠️ 不再自动创建 `TransactionContextExt`（ADR-X.20 A-22④）；
     *    身份只落在 `TxnBlockExt`。
     */
    void set_transaction_id(uint64_t tid) {
        if (!payload) return;
        tlm_unit::TxnBlock block = tlm_unit::get_txn_block(*payload);
        block.handle = tid;
        if (block.sibling_total == 0) block.sibling_total = 1;
        tlm_unit::replace_txn_block(*payload, block);
    }

    /**
     * @brief 获取父事务句柄（0 表示根事务）
     */
    uint64_t get_parent_id() const {
        if (!payload) return 0;
        return tlm_unit::get_txn_block(*payload).parent;
    }

    /**
     * @brief 设置兄弟编号（原 `fragment_id` / `fragment_total` 的事务级语义）
     * @param sibling_index 同父下的序号（0-based）
     * @param sibling_total 同父下的总数
     */
    void set_fragment_info(uint8_t sibling_index, uint8_t sibling_total) {
        if (!payload) return;
        tlm_unit::TxnBlock block = tlm_unit::get_txn_block(*payload);
        block.sibling_index = sibling_index;
        block.sibling_total = sibling_total;
        tlm_unit::replace_txn_block(*payload, block);
    }

    /**
     * @brief 检查是否为多片事务
     */
    bool is_fragmented() const {
        if (!payload) return false;
        return tlm_unit::get_txn_block(*payload).sibling_total > 1;
    }

    /**
     * @brief 获取分组键（用于分片重组；根事务 ⇒ 自身句柄）
     *
     * ⚠️ 已取消对 `stream_id` 的静默回退（ADR-X.20 A-22③）。
     */
    uint64_t get_group_key() const {
        if (!payload) return 0;
        const tlm_unit::TxnBlock block = tlm_unit::get_txn_block(*payload);
        return block.parent != 0 ? block.parent : block.handle;
    }

    /**
     * @brief 添加追踪日志（改指向账本 `hop_log`，ADR-X.20 §4.6 第 5 行）
     */
    void add_trace(const std::string& module, uint64_t timestamp, uint64_t latency,
                   const std::string& event) {
        (void)timestamp;
        const uint64_t tid = get_transaction_id();
        if (tid != 0) {
            TransactionTracker::instance().record_hop(tid, module, latency, event);
        }
    }

    // ========== Error Code 方法（v2.0 新增） ==========
    
    /**
     * @brief 获取错误码
     * @return 错误码
     */
    ErrorCode get_error_code() const {
        if (payload) {
            ErrorContextExt* ext = nullptr;
            payload->get_extension(ext);
            if (ext) return ext->error_code;
        }
        return ErrorCode::SUCCESS;
    }
    
    /**
     * @brief 设置错误码
     * @param code 错误码
     */
    void set_error_code(ErrorCode code) {
        if (!payload) return;
        
        ErrorContextExt* ext = nullptr;
        payload->get_extension(ext);
        
        if (!ext) {
            // 自动创建 ErrorContextExt
            ext = create_error_context(payload, code, "", "");
        } else {
            ext->error_code = code;
            ext->error_category = get_error_category(code);
        }
    }
    
    /**
     * @brief 检查是否有错误
     * @return true 如果有错误
     */
    bool has_error() const {
        return get_error_code() != ErrorCode::SUCCESS;
    }

    // ========== Payload 扩容（D-AXI v1.5 B17, N1 框架修复）==========

    /**
     * @brief 扩容 payload 数据缓冲区（供 D3+ VramController 大 Bundle 使用）
     *
     * AxiMemBundle (~4136B) > PacketPool kMinPayloadBytes (256B)，StreamAdapter
     * 序列化时 `serialize_bundle` 检查 `len < sizeof(BundleT)` 会失败。
     * 本方法扩容 payload 的 data buffer，配合 PacketPool::acquire_with_min_size()
     * 使用（后者已存在）。
     *
     * v1.8 H1 注: minimal_v1 统一 PcieTlpBundle wire-format（sizeof ≈ 30B << 256B），
     * 本方法保留作为 D3+ VramController 演进 seam。
     */
    void payload_resize(uint64_t min_bytes) {
        // ⚠️ **必须先于写数据调用**（ADR-X.20 D4 顺序约束）:
        //    set_data_length 是 delete[] + new + memset ⇒ 增长后**旧数据被清空**。
        //    正确用法: payload_resize(n) → 再写数据。
        //    ⚠️ 本方法**不保留**旧数据（行为未变，见 ADR-X.20 A-9）。
        if (!payload) return;
        if (payload->get_data_length() < min_bytes) {
            payload->set_data_length(static_cast<unsigned>(min_bytes));
        }
    }

    /// deep copy（拆分/分片场景的新增拷贝入口）
    ///
    /// ⚠️ 既有手抄点（`src/tlm/coherent_xbar_tlm.cc:50-65`）**不在本 change 内**
    ///    ⇒ 本方法**不是**全仓唯一拷贝路径（迁移另议）。
    ///
    /// 语义: payload **深拷贝**（`deep_copy_from` 含 data buffer + 全部 extension）
    ///       + 全部标量字段复制;
    ///       `original_req` / `dependents` **不复制**（引用关系，跨副本共享）。
    ///
    /// ⚠️ `Packet` 的拷贝构造被 `std::atomic<uint32_t> ref_count` 隐式删除
    ///    （见 `src/tlm/coherent_xbar_tlm.cc:46-47` 注释）⇒ 逐字段赋值。
    /// ⚠️ 定义在 `src/core/packet_clone.cc`（不是 header）——
    ///    `PacketPool::get()` 需要 packet_pool.hh 的完整定义，而 packet_pool.hh
    ///    反过来包含 packet.hh（单向依赖）⇒ 本处不能 inline。
    Packet* clone_for_split() const;

private:
    // 引用计数 (P0.2: 改为原子类型以支持多线程)
    std::atomic<uint32_t> ref_count{0};

    // reset 方法 - 重置Packet状态以复用
    void reset() {
        if (payload && !isCredit()) {
            payload->reset();
        }
        stream_id = 0;
        seq_num = 0;
        cmd = CMD_INVALID;
        type = PKT_REQ;
        src_cycle = 0;
        dst_cycle = 0;
        original_req = nullptr;
        dependents.clear();
        route_path.clear();
        hop_count = 0;
        priority = 0;
        flow_id = 0;
        vc_id = 0;
        ref_count = 0;
    }

    // Payload 销毁 - 仅在 Packet 真正销毁时调用

    // 私有构造函数
    Packet(tlm::tlm_generic_payload* p, uint64_t cycle, PacketType t)
        : payload(p), type(t), src_cycle(cycle), ref_count(0) {}


    friend class PacketPool;
};

#endif // PACKET_HH
