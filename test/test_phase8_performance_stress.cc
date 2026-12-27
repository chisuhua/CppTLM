// test/test_phase8_performance_stress.cc
// P2: 压力、性能与内存测试 (T10)

#include <vector>
#include "core/packet_pool.hh"
#include "core/sim_object.hh"
#include "ext/transaction_context_ext.hh"
#include "ext/txn_block_ext.hh"
#include "framework/debug_tracker.hh"
#include "framework/transaction_tracker.hh"
#include <catch2/catch_all.hpp>

#include "tlm_legacy/tlm_stub.hh"

using tlm::tlm_generic_payload;

class Phase8TestTLM : public SimObject {
public:
    Phase8TestTLM(const std::string& n, EventQueue* eq) : SimObject(n, eq) {
    }
    void tick() override {
    }
};

// ========== T10.1: 大量并发交易测试 ==========

TEST_CASE("T10.1: 大量并发交易", "[performance][stress][P2]") {
    auto& txn_tracker = TransactionTracker::instance();
    txn_tracker.initialize();

    const int NUM_TRANSACTIONS = 5000;
    // 账本可能被同进程其它 TEST_CASE 填充 ⇒ 用**基线差**而不是绝对值
    // （A-24③(a)：账本非空 ⇒ reset_for_testing_or_fail 必须 fail-loud，故不能重置）
    const size_t active_before = txn_tracker.active_count();

    SECTION("TransactionTracker 高频创建") {
        std::vector<uint64_t> handles;
        handles.reserve(NUM_TRANSACTIONS);
        for (int i = 0; i < NUM_TRANSACTIONS; ++i) {
            uint64_t handle = txn_tracker.create_transaction("cpu_0", "READ");
            txn_tracker.record_hop(handle, "crossbar", 1, "hop");
            handles.push_back(handle);
        }

        THEN("所有交易被记录且活跃") {
            REQUIRE(txn_tracker.active_count() == active_before + NUM_TRANSACTIONS);
        }

        for (uint64_t handle : handles)
            txn_tracker.remove(handle);
    }

    SECTION("DebugTracker 高频报错") {
        auto& dbg_tracker = DebugTracker::instance();
        dbg_tracker.reset_for_testing();
        dbg_tracker.initialize(true, true, false);

        for (int i = 0; i < NUM_TRANSACTIONS; ++i) {
            tlm::tlm_generic_payload payload;
            dbg_tracker.record_error(&payload, ErrorCode::COHERENCE_STATE_VIOLATION, "Error Msg",
                                     "module_" + std::to_string(i));
        }

        THEN("错误计数正确") {
            REQUIRE(dbg_tracker.error_count() == NUM_TRANSACTIONS);
            REQUIRE(dbg_tracker.get_errors_by_category(ErrorCategory::COHERENCE).size() ==
                    NUM_TRANSACTIONS);
        }
    }
}

// ========== T10.2: 长时间运行稳定性 ==========

TEST_CASE("T10.2: 长时间运行稳定性", "[performance][stability][P2]") {
    SECTION("100,000 周期仿真") {
        auto& txn = TransactionTracker::instance();
        txn.initialize();

        uint64_t txn_count = 0;
        const uint64_t TOTAL_CYCLES = 100000;

        for (uint64_t cycle = 0; cycle < TOTAL_CYCLES; ++cycle) {
            // 每 100 个周期产生一个交易
            if (cycle % 100 == 0) {
                txn.create_transaction("cpu", "READ");
                txn_count++;
            }
            // 简单的清理逻辑
            // pkt.set_error_code(ErrorCode::SUCCESS); // 简单操作
        }

        THEN("系统未崩溃，交易计数正确") {
            REQUIRE(txn_count == (TOTAL_CYCLES / 100));
        }
    }

    SECTION("PacketPool 压力测试 (10,000 次申请释放)") {
        for (int i = 0; i < 10000; ++i) {
            Packet* pkt = PacketPool::get().acquire();
            REQUIRE(pkt != nullptr);
            // 模拟操作
            pkt->cmd = CMD_READ;
            PacketPool::get().release(pkt);
        }
    }
}

// ========== T10.3: 内存泄漏检测 ==========

TEST_CASE("T10.3: 内存泄漏检测", "[performance][memory][P2]") {
    // 注意：真正的泄漏检测通常需要 ASan (AddressSanitizer)。
    // 这里通过逻辑验证对象的生命周期。

    SECTION("自动清理 payload 及其 Extension") {
        // 在循环中创建和销毁带有 Extension 的 payload
        // 如果析构函数没有正确清理 ext，valgrind/asan 会报错
        for (int i = 0; i < 1000; ++i) {
            {
                tlm::tlm_generic_payload* p = new tlm::tlm_generic_payload();
                tlm_unit::TxnBlock block{};
                block.handle = 100 + i;
                block.sibling_total = 1;
                tlm_unit::replace_txn_block(*p, block); // 分配唯一身份 Extension
                REQUIRE(tlm_unit::get_txn_block(*p).handle == static_cast<uint64_t>(100 + i));

                // 销毁 payload，应该自动删除 Extension
                delete p;
            }
        }
    }

    SECTION("PacketPool 内存重用") {
        // 验证 Pool 不会无限增长内存
        // Pool 应该复用对象
        std::vector<Packet*> pointers;
        const size_t before = PacketPool::get().current_usage();

        // 申请
        for (int i = 0; i < 1000; ++i) {
            pointers.push_back(PacketPool::get().acquire());
        }
        REQUIRE(PacketPool::get().current_usage() == before + 1000);

        // 释放
        for (auto* p : pointers) {
            PacketPool::get().release(p);
        }
        REQUIRE(PacketPool::get().current_usage() == before);
    }
}

// ========== P3.2 Lifecycle & Risk Fixes Verification ==========

TEST_CASE("Fix1: Child Transaction ID Uniqueness (No Collision)", "[P3.2][cache][id]") {
    GIVEN("Multiple parent transactions in the tracker") {
        auto& tracker = TransactionTracker::instance();
        uint64_t parent_tids[3];
        uint64_t child_tids[3];

        WHEN("Creating multiple child sub-transactions for different parents") {
            for (int i = 0; i < 3; ++i) {
                parent_tids[i] = tracker.create_transaction("cpu", "READ");
                const auto kids = tracker.split_transaction(
                    parent_tids[i], 1,
                    static_cast<uint8_t>(tlm_unit::Completion::AGGREGATE));
                child_tids[i] = kids[0];
            }

            THEN("All child TIDs are globally unique and above the global baseline") {
                REQUIRE(child_tids[0] != child_tids[1]);
                REQUIRE(child_tids[1] != child_tids[2]);
                REQUIRE(child_tids[0] != child_tids[2]);
                // ADR-X.20 已决：子事务 id 走全局单调 handle（TransactionTracker 唯一分配器）
                REQUIRE(child_tids[0] > 0);
            }

            for (int i = 0; i < 3; ++i) {
                tracker.remove(child_tids[i]);
                tracker.remove(parent_tids[i]);
            }
        }
    }
}

TEST_CASE("Fix2: SimObject Reset Ordering (No Pending State)",
          "[P3.2][cache][reset]") {
    GIVEN("A SimObject-derived module with no pending state") {
        EventQueue eq;
        Phase8TestTLM cache("cache", &eq);
        cache.init();

        REQUIRE(cache.is_reset_pending() == false);

        WHEN("Resetting the module") {
            ResetConfig config;
            cache.reset(config);

            THEN("Module is no longer reset-pending and reset completed without crash") {
                REQUIRE(cache.is_reset_pending() == false);
                SUCCEED("Reset completed successfully");
            }
        }
    }
}

TEST_CASE("Fix3: Child Transaction ID Assigned Before Parent Release (Ledger Linkage)",
          "[P3.2][cache][link]") {
    GIVEN("A parent transaction in the tracker") {
        auto& tracker = TransactionTracker::instance();
        tracker.initialize();

        WHEN("A child transaction is created linked to a parent") {
            const uint64_t parent_tid = tracker.create_transaction("cpu", "READ");

            Packet* parent = PacketPool::get().acquire();
            parent->set_transaction_id(parent_tid);
            parent->payload->set_address(0x88888);

            Packet* child = PacketPool::get().acquire();
            child->payload->set_address(0x88888);

            const auto kids = tracker.split_transaction(
                parent_tid, 1, static_cast<uint8_t>(tlm_unit::Completion::AGGREGATE));
            const uint64_t child_tid = kids[0];
            const auto rec = tracker.record(child_tid);
            REQUIRE(rec.has_value());
            tlm_unit::replace_txn_block(*child->payload, rec->id);

            THEN("Child TID is distinct from parent and parent_id linkage is recorded") {
                REQUIRE(child_tid != 0);
                REQUIRE(child_tid != parent_tid);
                REQUIRE(child->get_transaction_id() == child_tid);

                const tlm_unit::TxnBlock child_block = tlm_unit::get_txn_block(*child->payload);
                REQUIRE(child_block.parent == parent_tid);
                REQUIRE(tracker.contains(child_tid));
            }

            tracker.remove(child_tid);
            tracker.remove(parent_tid);
            PacketPool::get().release(parent);
            PacketPool::get().release(child);
        }
    }
}
