// test/test_phase3_transaction_context.cc
// Phase 3: 事务上下文测试（2026-12-02 改版：身份收敛到 TxnBlock）
//
// ⚠️ ADR-X.20 D2 / V-14：`TransactionContextExt` 身份职责退役，
//    身份唯一投影 = `TxnBlock`（`core/txn_block.hh` + `ext/txn_block_ext.hh`）。

#include <type_traits>
#include "core/packet.hh"
#include "core/txn_block.hh"
#include "ext/transaction_context_ext.hh"
#include "ext/txn_block_ext.hh"
#include "framework/transaction_tracker.hh"
#include "tlm_legacy/tlm_stub.hh"
#include <catch2/catch_all.hpp>

using tlm::tlm_generic_payload;
using tlm_unit::TxnBlock;

TEST_CASE("P3: TxnBlock 基础构造", "[transaction][ext]") {
    TxnBlock block;

    SECTION("默认值：全 0 哨兵") {
        REQUIRE(block.handle == 0);
        REQUIRE(block.parent == 0);
        REQUIRE(block.sibling_index == 0);
        REQUIRE(block.sibling_total == 0);
        REQUIRE(block.completion == 0);
        REQUIRE(block.type_id == 0);
        REQUIRE(block.len == 0);
        REQUIRE(block.flags == 0);
    }

    SECTION("字段赋值") {
        block.handle = 100;
        block.sibling_total = 1;
        REQUIRE(block.handle == 100);
        REQUIRE(block.sibling_total == 1);
    }
}

TEST_CASE("P3: TxnBlock 是 POD 且可整体拷贝", "[transaction][ext]") {
    static_assert(std::is_trivially_copyable<TxnBlock>::value, "TxnBlock 必须 POD");
    static_assert(std::is_standard_layout<TxnBlock>::value, "TxnBlock 必须 standard layout");

    TxnBlock original{};
    original.handle = 100;
    original.parent = 50;
    original.sibling_index = 1;
    original.sibling_total = 4;
    original.completion = 1;
    original.type_id = 7;
    original.len = 64;
    original.flags = 0;

    TxnBlock copy = original; // 值拷贝
    REQUIRE(copy.handle == 100);
    REQUIRE(copy.parent == 50);
    REQUIRE(copy.sibling_index == 1);
    REQUIRE(copy.sibling_total == 4);
    REQUIRE(copy.completion == 1);
    REQUIRE(copy.type_id == 7);
    REQUIRE(copy.len == 64);
}

TEST_CASE("TransactionContextExt 观测字段 copy_from", "[transaction][ext]") {
    TransactionContextExt source;
    source.create_timestamp = 200;
    source.source_module = "cache";
    source.type = "READ";

    TransactionContextExt dest;
    dest.copy_from(source);

    REQUIRE(dest.create_timestamp == 200);
    REQUIRE(dest.source_module == "cache");
    REQUIRE(dest.type == "READ");
}

TEST_CASE("TxnBlock 分片/根语义（由字段派生）", "[transaction][ext]") {
    SECTION("根事务") {
        TxnBlock block{};
        block.handle = 100;
        block.parent = 0;
        block.sibling_total = 1;
        REQUIRE(block.parent == 0);        // 根由 parent == 0 派生
        REQUIRE(block.sibling_total == 1); // 非分片
    }

    SECTION("分片交易 - 第一个") {
        TxnBlock block{};
        block.handle = 101;
        block.parent = 100;
        block.sibling_index = 0;
        block.sibling_total = 4;
        REQUIRE(block.sibling_total > 1);
        REQUIRE(block.sibling_index == 0);
        REQUIRE(block.sibling_index + 1 < block.sibling_total);
    }

    SECTION("分片交易 - 最后一个") {
        TxnBlock block{};
        block.handle = 104;
        block.parent = 100;
        block.sibling_index = 3;
        block.sibling_total = 4;
        REQUIRE(block.sibling_index + 1 >= block.sibling_total);
    }
}

TEST_CASE("P3: 便捷函数测试", "[transaction][ext]") {
    tlm_generic_payload payload;

    SECTION("get_txn_block - 未设置 ⇒ 全 0") {
        REQUIRE(tlm_unit::get_txn_block(payload).handle == 0);
    }

    SECTION("set_transaction_context（观测）") {
        TransactionContextExt src;
        src.create_timestamp = 300;
        src.source_module = "memory";

        set_transaction_context(&payload, src);

        auto* retrieved = get_transaction_context(&payload);
        REQUIRE(retrieved != nullptr);
        REQUIRE(retrieved->source_module == "memory");
    }

    SECTION("TxnBlockExt（身份）") {
        TxnBlock block{};
        block.handle = 400;
        block.sibling_total = 1;
        tlm_unit::replace_txn_block(payload, block);

        REQUIRE(tlm_unit::get_txn_block(payload).handle == 400);
        REQUIRE(tlm_unit::get_txn_block(payload).parent == 0);
    }

    SECTION("TxnBlockExt - 分片") {
        TxnBlock block{};
        block.handle = 501;
        block.parent = 500;
        block.sibling_index = 1;
        block.sibling_total = 4;
        tlm_unit::replace_txn_block(payload, block);

        const TxnBlock got = tlm_unit::get_txn_block(payload);
        REQUIRE(got.handle == 501);
        REQUIRE(got.parent == 500);
        REQUIRE(got.sibling_index == 1);
        REQUIRE(got.sibling_total == 4);
    }
}
