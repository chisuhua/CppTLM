// include/core/tlm_module.hh
#ifndef TLM_MODULE_HH
#define TLM_MODULE_HH

#include "core/sim_object.hh"
#include "core/packet_pool.hh"
#include "ext/txn_block_ext.hh"
#include "framework/transaction_tracker.hh"
#include <map>
#include <atomic>

/**
 * @brief Base class for TLM Modules
 * Defines transaction lifecycle hooks and fragment reassembly
 */
class TLMModule : public SimObject {
protected:
    std::map<uint64_t, FragmentBuffer> fragment_buffers_;
    bool enable_fragment_reassembly_ = false;

public:
    TLMModule(const std::string& name, EventQueue* eq)
        : SimObject(name, eq) {}
    
    virtual ~TLMModule() = default;

    /** @brief Enable/Disable fragment reassembly buffering */
    void enableFragmentReassembly(bool e) { enable_fragment_reassembly_ = e; }

    // =========================================================================
    // Transaction Lifecycle Hooks
    // =========================================================================
    
    /** Called when this module initiates a transaction (Source) */
    virtual TransactionInfo onTransactionStart(Packet* pkt) { 
        (void)pkt;
        TransactionInfo info; 
        return info; 
    }

    /** Called when a transaction hops through this module (Intermediate) */
    virtual TransactionInfo onTransactionHop(Packet* pkt) { 
        (void)pkt;
        TransactionInfo info;
        info.action = TransactionAction::PASSTHROUGH;
        return info; 
    }

    /** Called when a transaction terminates at this module (Destination) */
    virtual TransactionInfo onTransactionEnd(Packet* pkt) { 
        (void)pkt;
        TransactionInfo info;
        info.action = TransactionAction::TERMINATE;
        return info; 
    }

    /** Create sub-transaction (e.g. Cache Miss -> Memory) */
    virtual uint64_t createSubTransaction(Packet* parent, Packet* child) {
        // ADR-X.20（已决）：子事务 id **不走** ADR-X.7 B 空间的局部计数器
        // （`g_sub_tid{20000}`），必须经全局单调 handle（唯一真源）；
        // 两个 id 空间「并存登记，不静默合并」——此处只写 handle 面。
        uint64_t child_handle = TransactionTracker::instance().allocate_handle();
        if (child && parent && child->payload) {
            tlm_unit::TxnBlock block = tlm_unit::get_txn_block(*child->payload);
            block.handle = child_handle;
            block.parent = parent->get_transaction_id();
            if (block.sibling_total == 0) block.sibling_total = 1;
            TransactionTracker::instance().upsert(block);
            tlm_unit::replace_txn_block(*child->payload, block);
            // 父子关联：双方均已在账本 ⇒ 可安全 link
            TransactionTracker::instance().link_transactions(parent->get_transaction_id(), child_handle);
        }
        return child_handle;
    }

    // =========================================================================
    // Fragment Reassembly
    // =========================================================================

    /**
     * Handle incoming packet. 
     * If fragmented and enabled, buffers it. Returns true if ready to process (complete).
     */
    virtual bool processWithFragmentation(Packet* pkt) {
        if (!pkt || !enable_fragment_reassembly_ || !pkt->is_fragmented()) {
            return true; // Pass through immediately
        }
        if (!pkt->payload) return true;

        const tlm_unit::TxnBlock block = tlm_unit::get_txn_block(*pkt->payload);
        const uint64_t group = (block.parent != 0) ? block.parent : block.handle;
        auto& buf = fragment_buffers_[group];
        buf.parent_id = group;
        buf.fragment_total = block.sibling_total;
        buf.first_arrival_time = buf.first_arrival_time ? buf.first_arrival_time : getCurrentCycle();

        if (!buf.has_fragment(block.sibling_index)) {
            buf.fragments[block.sibling_index] = pkt;
        }

        if (buf.is_complete()) {
            onFragmentGroupComplete(buf);
            return false; // Group handled, don't process single packet further
        }
        
        return false; // Still waiting
    }

    virtual void onFragmentGroupComplete(FragmentBuffer& buf) {
        // Default: Release all. Derived classes should reassemble or forward.
        for (auto& [id, p] : buf.fragments) {
            // Logic for reassembly/fwd goes here
        }
    }

    // =========================================================================
    // Reset / Cleanup
    // =========================================================================
    void do_reset(const ResetConfig& config) override {
        // 1. Release all pending fragments
        for (auto& [id, buf] : fragment_buffers_) {
            for (auto& [fid, pkt] : buf.fragments) {
                if (pkt) PacketPool::get().release(pkt);
            }
        }
        fragment_buffers_.clear();

        // 2. Call Base
        SimObject::do_reset(config);
    }
};

#endif // TLM_MODULE_HH
