// test/test_p3_2_tlm_integration.cc
// P3.2 Wave 4: TLM Module Integration Tests
//
// 迁移说明 (T4.4):
//   - T12.3: CrossbarV2 → CrossbarTLM (Path A, 完全迁移)
//   - T12.4: CacheV2    → CacheTLM    (Path A, 完全迁移, 通过 StatGroup 验证 misses)
//   - T12.5/T12.6:     已随 Legacy 基类清理删除（零断言空壳；ADR-X.19 A2）
//   - T12.7:           TransactionAction 枚举测试，与具体模块无关，保留

#include <cstring>
#include "bundles/bundle_serialization.hh"
#include "bundles/cache_bundles_tlm.hh"
#include "core/event_queue.hh"
#include "core/packet_pool.hh"
#include "core/sim_object.hh"
#include "metrics/stats.hh"
#include "tlm_legacy/cache_tlm.hh"
#include "tlm_legacy/crossbar_tlm.hh"
#include <catch2/catch_all.hpp>

using tlm::tlm_generic_payload;

// =========================================================================
// Tests
// =========================================================================

TEST_CASE("P3.2-T12.3: CrossbarTLM Setup", "[P3.2][TLM][basic]") {
    GIVEN("A new TLM module") {
        EventQueue eq;
        CrossbarTLM xbar("xbar", &eq);

        THEN("It should initialize correctly") {
            REQUIRE(xbar.get_module_type() == "CrossbarTLM");
            REQUIRE(xbar.get_children().empty());
            REQUIRE(xbar.num_ports() == 4);
        }
    }
}

TEST_CASE("P3.2-T12.4: CacheTLM Miss Lifecycle", "[P3.2][TLM][sub]") {
    GIVEN("A CacheTLM with empty cache") {
        EventQueue eq;
        CacheTLM cache("l1", &eq);

        WHEN("A read request for an uncached address arrives") {
            // 注入 bundle 请求 (TLM 模式)
            bundles::CacheReqBundle req(100, 0xDEAD, 8, /*is_write=*/false, /*data=*/0);
            cache.req_in().consume();
            std::memcpy(&cache.req_in().data(), &req, sizeof(req));
            cache.req_in().set_valid(true);

            // Process
            cache.tick();

            THEN("The cache should report a miss on the response and stat") {
                REQUIRE(cache.resp_out().valid());
                auto resp = cache.resp_out().data();
                REQUIRE(resp.txn_handle.read() == 100);
                REQUIRE(resp.is_hit.read() == false);
                REQUIRE(resp.error_code.read() == 0);

                // 验证 misses 统计递增 (替代 v2 的 cache.misses 公开字段)
                auto* stat = static_cast<tlm_stats::Scalar*>(cache.stats().findStat("misses"));
                REQUIRE(stat != nullptr);
                REQUIRE(stat->value() > 0);
            }
        }
    }
}

TEST_CASE("P3.2-T12.7: TransactionAction Enum", "[P3.2][TLM][enum]") {
    THEN("Transaction Actions are defined") {
        REQUIRE(static_cast<int>(TransactionAction::PASSTHROUGH) == 0);
        REQUIRE(static_cast<int>(TransactionAction::TRANSFORM) == 1);
        REQUIRE(static_cast<int>(TransactionAction::TERMINATE) == 2);
        REQUIRE(static_cast<int>(TransactionAction::BLOCK) == 3);
    }
}
