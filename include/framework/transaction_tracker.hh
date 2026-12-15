// include/framework/transaction_tracker.hh
// TransactionTracker —— 事务身份的唯一真源（ADR-X.20 D2/D3）
//
// 设计意图:
//   - 账本键 = **全局 handle**（非局部 tid ⇒ 无命名空间、无翻译、无「跨壳改写」）
//   - 持有 parent↔children / 到达位图 / deadline / 取消 → 事务层内部使用
//   - **不再持有裸 payload 指针**（A-25：跨 PacketPool::release 必 UAF）
//   - **内部 std::mutex**（B-20：`DGpuBoard::sim_loop` 在 std::thread 上跑 ⇒
//     「仿真单线程」假设不成立，与 PacketPool 同范式）
//   - API **不外泄 map 内指针**（`with_record` 回调 / `record` 值拷贝）
//   - 三态水位（D3/A-20）：`handle < next_issued_` 且不在账本 ⇒ 已完成/过期（合法迟到）；
//     `handle >= next_issued_` 且不在账本 ⇒ 未知 ⇒ 孤儿
//
// ⚠️ `with_record` 的回调**不得**回调 tracker（会自死锁 —— 已持锁）。
//
// 作者: CppTLM Team
// 日期: 2026-12-02
#ifndef FRAMEWORK_TRANSACTION_TRACKER_HH
#define FRAMEWORK_TRANSACTION_TRACKER_HH

#include <algorithm>
#include <atomic>
#include <cstdint>
#include <map>
#include <mutex>
#include <optional>
#include <stdexcept>
#include <string>
#include <utility>
#include <vector>
#include "core/txn_block.hh"

/// 账本条目（唯一真源的记录形态；身份收在 `TxnBlock`，不再有独立 id 字段）
struct TxnRecord {
    tlm_unit::TxnBlock id{};
    std::string source_module;
    std::string type; // "READ" / "WRITE" / "ATOMIC"
    uint64_t create_timestamp = 0;
    uint64_t complete_timestamp = 0;
    std::vector<std::pair<std::string, uint64_t>> hop_log; // (module, latency)
    bool is_complete = false;

    // 父子关系 / 聚合预留（Phase 2 才消费语义）
    std::vector<uint64_t> child_transactions;
    uint64_t arrived_mask = 0; ///< 定宽 64 位（sibling_total > 64 ⇒ fail-loud）
    uint64_t deadline = 0;
    bool cancelled = false;
    bool error = false;            ///< 错误完成（V-4：任一 child error ⇒ 父立即完成并带错）
    std::string error_message;
};

/// 兼容旧名的类型别名（旧 `TransactionRecord` 的字段已收进 `TxnRecord::id`）
using TransactionRecord = TxnRecord;

/**
 * @brief 事务追踪器（进程级单例；**只允许主 DSO 分配 handle**）
 */
class TransactionTracker {
public:
    /// 上界：计数器须 < 2^62（避开 CEP `kEvictTxnBase`，F-23）
    static constexpr uint64_t kMaxHandle = tlm_unit::kMaxHandle;

    static TransactionTracker& instance() {
        static TransactionTracker tracker;
        return tracker;
    }

    TransactionTracker(const TransactionTracker&) = delete;
    TransactionTracker& operator=(const TransactionTracker&) = delete;

    // ==================== 身份分配 / 账本 ====================

    /**
     * @brief 分配全局 handle（**只发号**，不登记；从 1 起、严格单调、不复用）
     * @throws std::runtime_error 非定义 DSO 调用，或句柄空间耗尽
     */
    uint64_t allocate_handle() {
        std::lock_guard<std::mutex> lock(mu_);
        return allocate_handle_locked();
    }

    /**
     * @brief 登记一个事务块（**不改** `handle`；推进单调水位）
     * @throws std::runtime_error `handle == 0`
     */
    void upsert(const tlm_unit::TxnBlock& block) {
        if (block.handle == tlm_unit::kInvalidHandle) {
            throw std::runtime_error("TransactionTracker::upsert: handle == 0（未设置）");
        }
        std::lock_guard<std::mutex> lock(mu_);
        auto it = transactions_.find(block.handle);
        if (it == transactions_.end()) {
            TxnRecord record;
            record.id = block;
            record.create_timestamp = global_timestamp_;
            transactions_.emplace(block.handle, std::move(record));
        } else {
            // 首次登记后的重复 upsert 只允许刷新拓扑字段，不改 handle
            tlm_unit::TxnBlock& stored = it->second.id;
            stored.parent = block.parent;
            stored.sibling_index = block.sibling_index;
            stored.sibling_total = block.sibling_total;
            stored.completion = block.completion;
            stored.type_id = block.type_id;
            stored.len = block.len;
            stored.flags = block.flags;
        }
        if (next_issued_ <= block.handle)
            next_issued_ = block.handle + 1;
        initialized_ = true;
    }

    /// 账本是否含该 handle
    bool contains(uint64_t handle) const {
        std::lock_guard<std::mutex> lock(mu_);
        return transactions_.find(handle) != transactions_.end();
    }

    /// 只读访问（**锁内**调用回调；回调不得回调 tracker）
    template <typename Fn> bool with_record(uint64_t handle, Fn&& fn) const {
        std::lock_guard<std::mutex> lock(mu_);
        auto it = transactions_.find(handle);
        if (it == transactions_.end())
            return false;
        fn(static_cast<const TxnRecord&>(it->second));
        return true;
    }

    /// 值拷贝访问（不外泄 map 内指针）
    std::optional<TxnRecord> record(uint64_t handle) const {
        std::lock_guard<std::mutex> lock(mu_);
        auto it = transactions_.find(handle);
        if (it == transactions_.end())
            return std::nullopt;
        return it->second;
    }

    /// 完成即真删（D3 生命周期；删除后 `handle < next_issued_` ⇒ 合法迟到）
    void remove(uint64_t handle) {
        std::lock_guard<std::mutex> lock(mu_);
        auto it = transactions_.find(handle);
        if (it == transactions_.end())
            return;
        const uint64_t parent = it->second.id.parent;
        transactions_.erase(it);
        parent_child_map_.erase(handle);
        if (parent != 0) {
            auto pit = transactions_.find(parent);
            if (pit != transactions_.end()) {
                auto& kids = pit->second.child_transactions;
                kids.erase(std::remove(kids.begin(), kids.end(), handle), kids.end());
            }
        }
    }

    /// 单调水位：已发出（或已登记）的最大 handle + 1
    uint64_t next_issued() const {
        std::lock_guard<std::mutex> lock(mu_);
        return next_issued_;
    }

    // ==================== 兼容旧 API（键改 handle） ====================

    /// 分配 + 登记 + 记录来源/类型（取代旧 `create_transaction(payload, ...)`）
    uint64_t create_transaction(const std::string& source, const std::string& type) {
        const uint64_t handle = allocate_handle();
        tlm_unit::TxnBlock block{};
        block.handle = handle;
        block.sibling_total = 1;
        upsert(block);
        {
            std::lock_guard<std::mutex> lock(mu_);
            auto it = transactions_.find(handle);
            if (it != transactions_.end()) {
                it->second.source_module = source;
                it->second.type = type;
                it->second.create_timestamp = global_timestamp_;
            }
        }
        return handle;
    }

    /// 记录一跳（`event` 保留兼容签名，Phase 1 不消费）
    void record_hop(uint64_t handle, const std::string& module, uint64_t latency,
                    const std::string& event) {
        (void)event;
        std::lock_guard<std::mutex> lock(mu_);
        auto it = transactions_.find(handle);
        if (it == transactions_.end())
            return;
        it->second.hop_log.emplace_back(module, latency);
    }

    /// 标记完成（条目仍保留；完成即删由 `remove()` 显式执行）
    void complete_transaction(uint64_t handle) {
        std::lock_guard<std::mutex> lock(mu_);
        auto it = transactions_.find(handle);
        if (it == transactions_.end())
            return;
        it->second.is_complete = true;
        it->second.complete_timestamp = global_timestamp_;
        if (it->second.id.parent != 0)
            check_parent_completion_locked(it->second.id.parent);
    }

    /// 父子关联（只有父/创建者可调用 —— I5 单点写入）
    void link_transactions(uint64_t parent_handle, uint64_t child_handle) {
        std::lock_guard<std::mutex> lock(mu_);
        auto pit = transactions_.find(parent_handle);
        auto cit = transactions_.find(child_handle);
        if (pit == transactions_.end() || cit == transactions_.end())
            return;
        cit->second.id.parent = parent_handle;
        pit->second.child_transactions.push_back(child_handle);
        parent_child_map_[parent_handle].push_back(child_handle);
    }

    /// 拆分（V-4 / V-5）：为 parent 创建 n 个兄弟子事务（乱序完成聚合 / 嵌套拆分）
    ///
    /// - n 必须 1..64（`arrived_mask` 定宽）；`completion` 仅允许 REASSEMBLE(1)/AGGREGATE(2)
    ///   （NONE + n > 1 非法：重数未定义）
    /// - 子事务 handle 经唯一分配器（单写者）+ 直接登记账本
    /// @return 子 handle 列表（按 sibling_index 升序）
    std::vector<uint64_t> split_transaction(uint64_t parent_handle, uint8_t n,
                                            uint8_t completion = 2) {
        if (n == 0 || n > tlm_unit::kMaxSiblingTotal) {
            throw std::runtime_error(
                "TransactionTracker::split_transaction: n 必须在 1..64（arrived_mask 定宽）");
        }
        const uint8_t none = static_cast<uint8_t>(tlm_unit::Completion::NONE);
        const uint8_t reassemble = static_cast<uint8_t>(tlm_unit::Completion::REASSEMBLE);
        const uint8_t aggregate = static_cast<uint8_t>(tlm_unit::Completion::AGGREGATE);
        if (completion != reassemble && completion != aggregate) {
            if (!(completion == none && n == 1)) {
                throw std::runtime_error(
                    "TransactionTracker::split_transaction: 非法 completion 组合");
            }
        }
        std::lock_guard<std::mutex> lock(mu_);
        auto pit = transactions_.find(parent_handle);
        if (pit == transactions_.end()) {
            throw std::runtime_error(
                "TransactionTracker::split_transaction: parent 不在账本内");
        }
        if (pit->second.is_complete) {
            throw std::runtime_error(
                "TransactionTracker::split_transaction: parent 已完成，拒绝拆分");
        }
        std::vector<uint64_t> kids;
        kids.reserve(n);
        for (uint8_t i = 0; i < n; ++i) {
            const uint64_t ch = allocate_handle_locked();
            tlm_unit::TxnBlock b{};
            b.handle = ch;
            b.parent = parent_handle;
            b.sibling_index = i;
            b.sibling_total = n;
            b.completion = completion;
            tlm_unit::validate_block(b, "split_transaction");
            TxnRecord rec;
            rec.id = b;
            rec.create_timestamp = global_timestamp_;
            transactions_.emplace(ch, std::move(rec));
            pit->second.child_transactions.push_back(ch);
            parent_child_map_[parent_handle].push_back(ch);
            kids.push_back(ch);
        }
        return kids;
    }

    /// 子事务完成（V-4：乱序到达按 sibling_index 置位 arrived_mask；全部到达 ⇒ 父完成恰好一次）
    ///
    /// - `error=true`：父立即完成并带错，其余未完成 child 被 `cancelled`
    /// - 迟到响应（父已完成后再 complete_child）⇒ fail-loud
    /// - `sibling_total > 64` / 同父子块 sibling_total 不一致 ⇒ fail-loud
    /// @return 父事务此刻是否已完成
    bool complete_child(uint64_t child_handle, bool error = false,
                        const std::string& message = "") {
        std::lock_guard<std::mutex> lock(mu_);
        auto cit = transactions_.find(child_handle);
        if (cit == transactions_.end()) {
            throw std::runtime_error(
                "TransactionTracker::complete_child: child 不在账本内");
        }
        TxnRecord& child = cit->second;
        if (child.is_complete) {
            return false; // 幂等：重复完成不重算
        }
        child.is_complete = true;
        child.complete_timestamp = global_timestamp_;
        child.error = error;
        child.error_message = message;
        if (child.id.parent == 0) {
            return true;
        }
        return propagate_completed_child_locked(child_handle, error, message);
    }

    /// 仿真收尾扫描：账本非空 ⇒ fail-loud（V-4 超时分支）
    void assert_no_outstanding() const {
        std::lock_guard<std::mutex> lock(mu_);
        if (!transactions_.empty()) {
            throw std::runtime_error(
                "TransactionTracker: 仿真收尾仍有未完成事务（超时 fail-loud），条目数=" +
                std::to_string(transactions_.size()));
        }
    }

    /// 账本当前条目数（V-19：10k 后有界 / 条目真删的观测面）
    std::size_t ledger_size() const {
        std::lock_guard<std::mutex> lock(mu_);
        return transactions_.size();
    }

    /// 设置兄弟编号（原 `set_fragment_info`；语义 = 同父序号/总数）
    void set_fragment_info(uint64_t handle, uint8_t sibling_index, uint8_t sibling_total) {
        std::lock_guard<std::mutex> lock(mu_);
        auto it = transactions_.find(handle);
        if (it == transactions_.end())
            return;
        it->second.id.sibling_index = sibling_index;
        it->second.id.sibling_total = sibling_total;
    }

    std::vector<uint64_t> get_children(uint64_t parent_handle) const {
        std::lock_guard<std::mutex> lock(mu_);
        auto it = parent_child_map_.find(parent_handle);
        if (it == parent_child_map_.end())
            return {};
        return it->second;
    }

    std::vector<uint64_t> get_active_transactions() const {
        std::lock_guard<std::mutex> lock(mu_);
        std::vector<uint64_t> active;
        for (const auto& kv : transactions_) {
            if (!kv.second.is_complete)
                active.push_back(kv.first);
        }
        return active;
    }

    void advance_time(uint64_t delta) {
        std::lock_guard<std::mutex> lock(mu_);
        global_timestamp_ += delta;
    }

    uint64_t get_current_time() const {
        std::lock_guard<std::mutex> lock(mu_);
        return global_timestamp_;
    }

    void enable_coarse_grained(bool enable) {
        enable_coarse_grained_ = enable;
    }
    void enable_fine_grained(bool enable) {
        enable_fine_grained_ = enable;
    }

    bool is_initialized() const {
        std::lock_guard<std::mutex> lock(mu_);
        return initialized_;
    }

    size_t active_count() const {
        return get_active_transactions().size();
    }

    size_t completed_count() const {
        std::lock_guard<std::mutex> lock(mu_);
        size_t count = 0;
        for (const auto& kv : transactions_) {
            if (kv.second.is_complete)
                ++count;
        }
        return count;
    }

    /// 旧入口（`export_path` 现状空实现；观测能力退役登记 backlog）
    void initialize(const std::string& export_path = "") {
        std::lock_guard<std::mutex> lock(mu_);
        (void)export_path;
        initialized_ = true;
    }

    // ==================== 测试钩子（A-24 / A-31） ====================

    /**
     * @brief 测试重置：**账本非空 ⇒ fail-loud**（A-24③ 方案 a）
     *
     * ⚠️ 计数器**不**回退（同一 epoch 内绝不復用 handle）；调用方须先完成/删除条目。
     */
    void reset_for_testing_or_fail() {
        std::lock_guard<std::mutex> lock(mu_);
        if (!transactions_.empty()) {
            throw std::runtime_error(
                "TransactionTracker::reset_for_testing_or_fail: 账本非空 ⇒ 拒绝重置"
                "（同一 epoch 内 handle 不复用）");
        }
        parent_child_map_.clear();
        global_timestamp_ = 0;
        initialized_ = false;
    }

    /// 把 next_handle_ 置到指定值（可制造状态：上界触顶用例）
    /// ⚠️ 不改 `next_issued_`（水位只随真实分配推进）
    void set_next_handle_for_testing(uint64_t value) {
        std::lock_guard<std::mutex> lock(mu_);
        next_handle_ = value;
    }

#ifdef CPPTLM_TESTING
    /// 强制清空账本（**仅测试**；`reset_for_testing_or_fail` 仍按 A-24③(a) fail-loud）
    void clear_for_testing() {
        std::lock_guard<std::mutex> lock(mu_);
        transactions_.clear();
        parent_child_map_.clear();
    }
#endif

    /// 伪造「非定义 DSO」身份（nullptr ⇒ 恢复本 DSO）
    void set_owner_tag_for_testing(const void* tag) {
        owner_tag_slot().store(tag ? tag : &owner_tag_slot(), std::memory_order_relaxed);
    }

private:
    TransactionTracker() = default;

    /// 已完成子块向父传播到达（V-4/V-5）：乱序/嵌套拆分统一递归传播
    /// 前置：child 已标记 complete；调用方已持锁。
    bool propagate_completed_child_locked(uint64_t child_handle, bool error,
                                          const std::string& message) {
        auto cit = transactions_.find(child_handle);
        if (cit == transactions_.end()) {
            return false;
        }
        const TxnRecord& child = cit->second;
        const uint64_t parent = child.id.parent;
        if (parent == 0) {
            return true;
        }
        auto pit = transactions_.find(parent);
        if (pit == transactions_.end()) {
            return false;
        }
        TxnRecord& p = pit->second;
        if (p.is_complete) {
            throw std::runtime_error(
                "TransactionTracker::complete_child: 父已完成，迟到响应不得写入已完成的父");
        }
        const uint8_t total = child.id.sibling_total;
        const uint8_t idx = child.id.sibling_index;
        if (total > tlm_unit::kMaxSiblingTotal) {
            throw std::runtime_error(
                "TransactionTracker::complete_child: sibling_total > 64（arrived_mask 定宽）");
        }
        if (idx >= total) {
            throw std::runtime_error(
                "TransactionTracker::complete_child: sibling_index >= sibling_total");
        }
        for (uint64_t kh : p.child_transactions) {
            auto kit = transactions_.find(kh);
            if (kit != transactions_.end() && kit->second.id.sibling_total != 0 &&
                kit->second.id.sibling_total != total) {
                throw std::runtime_error(
                    "TransactionTracker::complete_child: 同父子块 sibling_total 不一致");
            }
        }
        const uint64_t bit = 1ULL << idx;
        if ((p.arrived_mask & bit) != 0) {
            throw std::runtime_error(
                "TransactionTracker::complete_child: 同一 child 重复到达");
        }
        p.arrived_mask |= bit;
        if (error) {
            p.error = true;
            p.error_message = message;
            p.is_complete = true;
            p.complete_timestamp = global_timestamp_;
            for (uint64_t kh : p.child_transactions) {
                auto kit = transactions_.find(kh);
                if (kit != transactions_.end() && !kit->second.is_complete) {
                    kit->second.cancelled = true;
                }
            }
            if (p.id.parent != 0) {
                propagate_completed_child_locked(parent, true, message);
            }
            return true;
        }
        const uint64_t expected_mask = (total == 64) ? ~0ULL : ((1ULL << total) - 1ULL);
        if ((p.arrived_mask & expected_mask) == expected_mask) {
            p.is_complete = true;
            p.complete_timestamp = global_timestamp_;
            if (p.id.parent != 0) {
                propagate_completed_child_locked(parent, false, "");
            }
            return true;
        }
        return false;
    }

    /// 已持锁的 handle 分配（单写者 / 上界 / 推进水位）
    uint64_t allocate_handle_locked() {
        if (!is_owner_dso_locked()) {
            throw std::runtime_error(
                "TransactionTracker: 跨 DSO 分配 handle 是禁止项（单写者，ADR-X.20 D2）");
        }
        if (next_handle_ >= kMaxHandle) {
            throw std::runtime_error("TransactionTracker: handle 空间耗尽（上界 2^62-1，不回绕）");
        }
        const uint64_t handle = next_handle_++;
        if (next_issued_ < next_handle_)
            next_issued_ = next_handle_;
        return handle;
    }

    /// 每 DSO 一份的 owner 槽（缺省以自身地址为本 DSO 身份）
    static std::atomic<const void*>& owner_tag_slot() {
        static std::atomic<const void*> slot{nullptr};
        const void* self = static_cast<const void*>(&slot);
        const void* expected = nullptr;
        slot.compare_exchange_strong(expected, self, std::memory_order_relaxed);
        return slot;
    }

    static bool is_owner_dso() {
        return owner_tag_slot().load(std::memory_order_relaxed) ==
               static_cast<const void*>(&owner_tag_slot());
    }

    bool is_owner_dso_locked() const {
        return is_owner_dso();
    }

    void check_parent_completion_locked(uint64_t parent_handle) {
        auto pit = transactions_.find(parent_handle);
        if (pit == transactions_.end())
            return;
        bool all_complete = true;
        for (uint64_t child : pit->second.child_transactions) {
            auto cit = transactions_.find(child);
            if (cit != transactions_.end() && !cit->second.is_complete) {
                all_complete = false;
                break;
            }
        }
        if (all_complete) {
            pit->second.is_complete = true;
            pit->second.complete_timestamp = global_timestamp_;
        }
    }

    mutable std::mutex mu_;
    std::map<uint64_t, TxnRecord> transactions_;
    std::map<uint64_t, std::vector<uint64_t>> parent_child_map_;
    uint64_t global_timestamp_ = 0;
    uint64_t next_handle_ = 1; ///< 0 = invalid；上界 < 2^62
    uint64_t next_issued_ = 1; ///< 单调水位（A-20 三态判别）

    bool enable_coarse_grained_ = true;
    bool enable_fine_grained_ = true;
    bool initialized_ = false;
};

#endif // FRAMEWORK_TRANSACTION_TRACKER_HH
