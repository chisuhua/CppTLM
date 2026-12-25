// test/test_extension_prototype.cc
// 扩展原型验证测试（2026-12-02 改版：TransactionContextExt 身份职责退役）
//
// ⚠️ ADR-X.20 D2 / V-14：事务身份已收敛到唯一投影 `TxnBlock`（`ext/txn_block_ext.hh`）。
//    `TransactionContextExt` 只保留**观测/属性**字段（source/type/priority/trace_log），
//    本文件同时验证唯一 extension `TxnBlockExt` 的基本语义。

#include <cstring>
#include "ext/transaction_context_ext.hh"
#include "ext/txn_block_ext.hh"
#include "tlm_legacy/tlm_stub.hh"
#include <catch2/catch_all.hpp>

TEST_CASE("TransactionContextExt 基础构造（观测字段）", "[extension][prototype]") {
    SECTION("默认构造") {
        TransactionContextExt ext;
        REQUIRE(ext.create_timestamp == 0);
        REQUIRE(ext.source_module.empty());
        REQUIRE(ext.type.empty());
        REQUIRE(ext.priority == 0);
        REQUIRE(ext.trace_log.empty());
    }

    SECTION("字段赋值") {
        TransactionContextExt ext;
        ext.create_timestamp = 11;
        ext.source_module = "cpu_0";
        ext.type = "READ";
        ext.priority = 3;

        REQUIRE(ext.create_timestamp == 11);
        REQUIRE(ext.source_module == "cpu_0");
        REQUIRE(ext.type == "READ");
        REQUIRE(ext.priority == 3);
    }
}

TEST_CASE("TransactionContextExt clone 方法", "[extension][prototype]") {
    GIVEN("一个已设置的扩展对象") {
        TransactionContextExt original;
        original.create_timestamp = 100;
        original.source_module = "test_module";
        original.type = "WRITE";
        original.priority = 5;
        original.add_trace("module1", 10, 2, "hopped");
        original.add_trace("module2", 20, 3, "blocked");

        WHEN("调用 clone()") {
            auto* cloned_ptr = original.clone();

            THEN("返回非空指针且字段匹配") {
                REQUIRE(cloned_ptr != nullptr);
                auto* cloned = dynamic_cast<TransactionContextExt*>(cloned_ptr);
                REQUIRE(cloned != nullptr);
                REQUIRE(cloned->create_timestamp == 100);
                REQUIRE(cloned->source_module == "test_module");
                REQUIRE(cloned->type == "WRITE");
                REQUIRE(cloned->priority == 5);
                REQUIRE(cloned->trace_log.size() == 2);

                AND_THEN("trace_log 深拷贝") {
                    cloned->trace_log[0].module = "modified";
                    REQUIRE(original.trace_log[0].module == "module1");
                    REQUIRE(cloned->trace_log[0].module == "modified");
                }
                delete cloned_ptr;
            }
        }
    }
}

TEST_CASE("TransactionContextExt copy_from 方法", "[extension][prototype]") {
    GIVEN("两个扩展对象，一个有数据，一个为空") {
        TransactionContextExt source;
        source.create_timestamp = 200;
        source.source_module = "cache";
        source.type = "READ";
        source.priority = 7;
        source.add_trace("router", 5, 1, "hopped");

        TransactionContextExt dest;

        WHEN("调用 copy_from") {
            dest.copy_from(source);

            THEN("所有字段被复制") {
                REQUIRE(dest.create_timestamp == 200);
                REQUIRE(dest.source_module == "cache");
                REQUIRE(dest.type == "READ");
                REQUIRE(dest.priority == 7);
                REQUIRE(dest.trace_log.size() == 1);
            }
        }
    }
}

TEST_CASE("TransactionContextExt reset 方法", "[extension][prototype]") {
    GIVEN("一个已设置的扩展对象") {
        TransactionContextExt ext;
        ext.create_timestamp = 100;
        ext.source_module = "test";
        ext.type = "WRITE";
        ext.priority = 3;
        ext.add_trace("m1", 10, 1, "event1");

        WHEN("调用 reset()") {
            ext.reset();

            THEN("所有字段重置为默认值") {
                REQUIRE(ext.create_timestamp == 0);
                REQUIRE(ext.source_module.empty());
                REQUIRE(ext.type.empty());
                REQUIRE(ext.priority == 0);
                REQUIRE(ext.trace_log.empty());
            }
        }
    }
}

TEST_CASE("便捷函数测试", "[extension][prototype]") {
    GIVEN("一个 tlm_generic_payload 对象") {
        tlm::tlm_generic_payload payload;

        SECTION("get_transaction_context - 未设置时") {
            TransactionContextExt* ext = get_transaction_context(&payload);
            REQUIRE(ext == nullptr);
        }

        SECTION("set_transaction_context") {
            TransactionContextExt source;
            source.create_timestamp = 300;
            source.source_module = "memory";

            set_transaction_context(&payload, source);

            TransactionContextExt* retrieved = get_transaction_context(&payload);
            REQUIRE(retrieved != nullptr);
            REQUIRE(retrieved->create_timestamp == 300);
            REQUIRE(retrieved->source_module == "memory");
        }

        SECTION("重复 set_transaction_context 不泄漏旧指针") {
            TransactionContextExt first;
            first.source_module = "first";
            set_transaction_context(&payload, first);

            TransactionContextExt second;
            second.source_module = "second";
            set_transaction_context(&payload, second);

            REQUIRE(get_transaction_context(&payload)->source_module == "second");
        }
    }
}

TEST_CASE("TxnBlockExt 是唯一事务身份 extension", "[extension][tlm][txn_block]") {
    tlm::tlm_generic_payload payload;

    SECTION("未设置 ⇒ 全 0 哨兵") {
        const tlm_unit::TxnBlock block = tlm_unit::get_txn_block(payload);
        REQUIRE(block.handle == 0);
        REQUIRE(block.parent == 0);
        REQUIRE(block.sibling_total == 0);
    }

    SECTION("replace 后逐字段可读；重复 replace 不泄漏旧指针") {
        tlm_unit::TxnBlock first{};
        first.handle = 100;
        first.sibling_total = 1;
        tlm_unit::replace_txn_block(payload, first);
        REQUIRE(tlm_unit::get_txn_block(payload).handle == 100);

        tlm_unit::TxnBlock second{};
        second.handle = 200;
        second.sibling_total = 1;
        tlm_unit::replace_txn_block(payload, second);
        REQUIRE(tlm_unit::get_txn_block(payload).handle == 200);
        REQUIRE(payload.get_extension<TxnBlockExt>() != nullptr);
    }

    SECTION("不同 payload 独立管理") {
        tlm::tlm_generic_payload payload1;
        tlm::tlm_generic_payload payload2;

        tlm_unit::TxnBlock b1{};
        b1.handle = 100;
        b1.sibling_total = 1;
        tlm_unit::replace_txn_block(payload1, b1);

        tlm_unit::TxnBlock b2{};
        b2.handle = 200;
        b2.parent = 100;
        b2.sibling_total = 4;
        tlm_unit::replace_txn_block(payload2, b2);

        REQUIRE(tlm_unit::get_txn_block(payload1).handle == 100);
        REQUIRE(tlm_unit::get_txn_block(payload1).parent == 0);
        REQUIRE(tlm_unit::get_txn_block(payload2).handle == 200);
        REQUIRE(tlm_unit::get_txn_block(payload2).parent == 100);
        REQUIRE(tlm_unit::get_txn_block(payload2).sibling_total == 4);
    }
}
