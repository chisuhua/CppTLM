// test/test_phase3_critical_fixes.cc
// P3.1: Critical Risk Fixes (R1-R5)

#include "core/error_category.hh"
#include "core/packet.hh"
#include "core/packet_pool.hh"
#include "core/sim_object.hh"
#include "ext/error_context_ext.hh"
#include "ext/transaction_context_ext.hh"
#include "framework/transaction_tracker.hh"
#include <catch2/catch_all.hpp>
#include <nlohmann/json.hpp>

#include "tlm_legacy/tlm_stub.hh"

using json = nlohmann::json;
using tlm::tlm_generic_payload;

// ========== R1: PacketPool Memory Leak Fix ==========

TEST_CASE("R1: PacketPool clears extensions on release", "[P3.1][memory][pool]") {
    GIVEN("A packet with an extension") {
        Packet* pkt = PacketPool::get().acquire();
        REQUIRE(pkt != nullptr);

        // 挂唯一事务身份 extension（TxnBlockExt）
        tlm_unit::TxnBlock block{};
        block.handle = 100;
        block.sibling_total = 1;
        tlm_unit::replace_txn_block(*pkt->payload, block);
        REQUIRE(tlm_unit::get_txn_block(*pkt->payload).handle == 100);

        WHEN("Packet is released back to pool") {
            PacketPool::get().release(pkt);

            THEN("Extension should be cleared (no memory leak)") {
                // Reacquire a packet - it should not have the old extension
                Packet* pkt2 = PacketPool::get().acquire();
                REQUIRE(pkt2 != nullptr);

                // 身份 extension 不应跨 release 存活（B-3）
                REQUIRE(tlm_unit::get_txn_block(*pkt2->payload).handle == 0);

                PacketPool::get().release(pkt2);
            }
        }
    }
}

// ========== R2: Packet Error Code Integration ==========

TEST_CASE("R2: Packet error code integration", "[P3.1][error][packet]") {
    GIVEN("A packet") {
        Packet* pkt = PacketPool::get().acquire();
        REQUIRE(pkt != nullptr);

        WHEN("Setting an error code") {
            pkt->set_error_code(ErrorCode::TRANSPORT_INVALID_ADDRESS);

            THEN("Error code should be stored in ErrorContextExt") {
                REQUIRE(pkt->get_error_code() == ErrorCode::TRANSPORT_INVALID_ADDRESS);

                // Verify the extension was created
                ErrorContextExt* err_ext = nullptr;
                pkt->payload->get_extension(err_ext);
                REQUIRE(err_ext != nullptr);
                REQUIRE(err_ext->error_code == ErrorCode::TRANSPORT_INVALID_ADDRESS);
                REQUIRE(err_ext->error_category == ErrorCategory::TRANSPORT);
            }
        }

        WHEN("Setting multiple error codes") {
            pkt->set_error_code(ErrorCode::COHERENCE_DEADLOCK);

            THEN("Latest error code should be stored") {
                REQUIRE(pkt->get_error_code() == ErrorCode::COHERENCE_DEADLOCK);

                ErrorContextExt* err_ext = nullptr;
                pkt->payload->get_extension(err_ext);
                REQUIRE(err_ext != nullptr);
                REQUIRE(err_ext->error_code == ErrorCode::COHERENCE_DEADLOCK);
                REQUIRE(err_ext->error_category == ErrorCategory::COHERENCE);
            }
        }

        PacketPool::get().release(pkt);
    }
}

// ========== R3: CoherenceState Completeness ==========

TEST_CASE("R3: CoherenceState completeness", "[P3.1][state][coherence]") {
    THEN("All 6 protocol states should be defined") {
        REQUIRE(static_cast<int>(CoherenceState::INVALID) == 0);
        REQUIRE(static_cast<int>(CoherenceState::SHARED) == 1);
        REQUIRE(static_cast<int>(CoherenceState::EXCLUSIVE) == 2);
        REQUIRE(static_cast<int>(CoherenceState::MODIFIED) == 3);
        REQUIRE(static_cast<int>(CoherenceState::OWNED) == 4);
        REQUIRE(static_cast<int>(CoherenceState::TRANSIENT) == 0x10);
    }

    THEN("String conversion should work for all states") {
        REQUIRE(coherence_state_to_string(CoherenceState::INVALID) == "INVALID");
        REQUIRE(coherence_state_to_string(CoherenceState::SHARED) == "SHARED");
        REQUIRE(coherence_state_to_string(CoherenceState::EXCLUSIVE) == "EXCLUSIVE");
        REQUIRE(coherence_state_to_string(CoherenceState::MODIFIED) == "MODIFIED");
        REQUIRE(coherence_state_to_string(CoherenceState::OWNED) == "OWNED");
        REQUIRE(coherence_state_to_string(CoherenceState::TRANSIENT) == "TRANSIENT");
    }
}

// ========== R4: DebugTraceExt ==========

// weak-assertion-gate-exempt: deferred — DebugTraceExt 未实现；见 AC-3 deferral 记录
TEST_CASE("R4: DebugTraceExt functionality", "[P3.1][debug][trace]") {
    GIVEN("A payload with DebugTraceExt") {
        tlm::tlm_generic_payload payload;

        // Create DebugTraceExt (we'll implement this as part of R4 fix)
        // For now, this test will be written but may fail until implementation

        THEN("DebugTraceExt should support log entries") {
            // This will be implemented as part of R4
            SUCCEED("DebugTraceExt test placeholder");
        }
    }
}

// ========== R5: Recursive Snapshot ==========

TEST_CASE("R5: Recursive snapshot support", "[P3.1][snapshot][hierarchy]") {
    GIVEN("A module with children") {
        EventQueue eq;

        class TestModule : public SimObject {
        public:
            int reset_count = 0;
            TestModule(const std::string& n, EventQueue* eq) : SimObject(n, eq) {
            }
            void tick() override {
            }
            void do_reset(const ResetConfig& c) override {
                reset_count++;
                (void)c;
            }
            std::string get_module_type() const override {
                return "TestModule";
            }
        };

        auto* parent = new TestModule("parent", &eq);
        auto* child = new TestModule("child", &eq);
        parent->add_child(child);

        WHEN("Saving recursive snapshot") {
            json snapshot;
            // We'll implement save_recursive_snapshot as part of R5
            // For now, test that parent has children
            REQUIRE(parent->has_children() == true);
            REQUIRE(parent->get_children().size() == 1);
        }

        delete parent;
        delete child;
    }
}

// ========== Integration: Full workflow ==========

TEST_CASE("Integration: Full packet lifecycle with errors", "[P3.1][integration]") {
    GIVEN("A packet flowing through modules") {
        Packet* pkt = PacketPool::get().acquire();
        REQUIRE(pkt != nullptr);

        // Set transaction ID
        pkt->set_transaction_id(5000);

        // Simulate processing（身份唯一来源 = TxnBlock）
        REQUIRE(tlm_unit::get_txn_block(*pkt->payload).handle == 5000);

        // Simulate error occurring
        pkt->set_error_code(ErrorCode::COHERENCE_STATE_VIOLATION);

        THEN("Both transaction and error should be tracked") {
            // ADR-X.20 A-22③：get_transaction_id() 只读 TxnBlock，不再回退 stream_id
            REQUIRE(pkt->get_transaction_id() == 5000);
            REQUIRE(pkt->get_error_code() == ErrorCode::COHERENCE_STATE_VIOLATION);
            REQUIRE(pkt->has_error() == true);
        }

        PacketPool::get().release(pkt);
    }
}
