// include/ext/transaction_context_ext.hh
// Transaction Context Extension for CppTLM v2.0
//
// ⚠️ 2026-12-02（ADR-X.20 D2 / V-14）：**事务身份职责退役** ——
//    原 `transaction_id` / `parent_id` / `fragment_id` / `fragment_total`
//    四字段已移除，身份由唯一投影 `TxnBlock` 承担（`ext/txn_block_ext.hh`）。
//    本 extension 只保留**观测/属性**字段（source/type/priority/trace_log），
//    且**不跨事务边界**（trace_log 归账本 hop_log）。
#ifndef TRANSACTION_CONTEXT_EXT_HH
#define TRANSACTION_CONTEXT_EXT_HH

#include "tlm_legacy/tlm_stub.hh"
#include <vector>
#include <string>
#include <cstdint>

struct TraceEntry {
    std::string module;
    uint64_t timestamp;
    uint64_t latency;
    std::string event;

    TraceEntry() : timestamp(0), latency(0) {}
    TraceEntry(const std::string& m, uint64_t ts, uint64_t lat, const std::string& e)
        : module(m), timestamp(ts), latency(lat), event(e) {}
};

struct TransactionContextExt : public tlm::tlm_extension<TransactionContextExt> {
    uint64_t create_timestamp = 0;
    std::string source_module;
    std::string type;
    uint8_t  priority = 0;
    std::vector<TraceEntry> trace_log;

    tlm_extension* clone() const override {
        return new TransactionContextExt(*this);
    }

    void copy_from(const tlm_extension_base& ext) override {
        const auto& other = static_cast<const TransactionContextExt&>(ext);
        create_timestamp = other.create_timestamp;
        source_module = other.source_module;
        type = other.type;
        priority = other.priority;
        trace_log = other.trace_log;
    }

    void add_trace(const std::string& module, uint64_t timestamp, uint64_t latency,
                   const std::string& event) {
        trace_log.emplace_back(module, timestamp, latency, event);
    }

    void reset() {
        create_timestamp = 0;
        source_module.clear();
        type.clear();
        priority = 0;
        trace_log.clear();
    }
};

inline TransactionContextExt* get_transaction_context(tlm::tlm_generic_payload* p) {
    if (!p) return nullptr;
    TransactionContextExt* ext = nullptr;
    p->get_extension(ext);
    return ext;
}

inline const TransactionContextExt* get_transaction_context(const tlm::tlm_generic_payload* p) {
    if (!p) return nullptr;
    const TransactionContextExt* ext = nullptr;
    p->get_extension(ext);
    return ext;
}

inline void set_transaction_context(tlm::tlm_generic_payload* p,
                                    const TransactionContextExt& src) {
    if (!p) return;
    delete p->set_extension(new TransactionContextExt(src));
}

#endif
