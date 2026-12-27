// test/test_phase6_regression.cc
// Phase 6: 回归测试套件
// 确保 Phase 0-5 功能正常工作

#include <cstring>
#include "bundles/cache_bundles_tlm.hh"
#include "core/error_category.hh"
#include "core/packet.hh"
#include "core/packet_pool.hh"
#include "core/sim_object.hh"
#include "ext/error_context_ext.hh"
#include "ext/transaction_context_ext.hh"
#include "framework/debug_tracker.hh"
#include "framework/transaction_tracker.hh"
#include "tlm_legacy/cache_tlm.hh"
#include "tlm_legacy/crossbar_tlm.hh"
#include "tlm_legacy/memory_tlm.hh"
#include "tlm_legacy/tlm_stub.hh"
#include <catch2/catch_all.hpp>
#include <nlohmann/json.hpp>

using json = nlohmann::json;
using tlm_generic_payload = tlm::tlm_generic_payload;

// ========== SimObject 回归测试 ==========

TEST_CASE("REGRESSION: SimObject 层次化复位", "[regression][phase2]") {
    class TestModule : public SimObject {
    public:
        int reset_count = 0;
        TestModule(const std::string& n, EventQueue* eq) : SimObject(n, eq) {
        }
        void tick() override {
        }
        void do_reset(const ResetConfig& config) override {
            reset_count++;
            (void)config;
        }
    };

    EventQueue eq;
    auto* parent = new TestModule("parent", &eq);
    auto* child = new TestModule("child", &eq);

    parent->add_child(child);
    parent->reset(ResetConfig(true));

    REQUIRE(parent->reset_count == 1);
    REQUIRE(child->reset_count == 1);

    //     delete parent;
    //     delete child;
}

// ========== Packet 回归测试 ==========

TEST_CASE("REGRESSION: Packet transaction_id", "[regression][phase3]") {
    // ⚠️ 当前契约：`Packet` 构造为 private（仅 `PacketPool` 为友元）⇒
    //    Packet 只能经对象池取得（ADR-X.20 之后的统一入口）。
    Packet* pkt = PacketPool::get().acquire();
    tlm::tlm_generic_payload* payload = pkt->payload;

    // 默认值
    REQUIRE(pkt->get_transaction_id() == 0);

    // 设置交易 ID（ADR-X.20 A-22③④：不再同步 stream_id / 不再自动创建
    // TransactionContextExt —— 身份只落 TxnBlockExt）
    pkt->set_transaction_id(100);
    REQUIRE(pkt->get_transaction_id() == 100);
    REQUIRE(pkt->stream_id == 0);

    // 不再自动创建 TransactionContextExt（身份只落 TxnBlockExt）
    TransactionContextExt* ext = nullptr;
    payload->get_extension(ext);
    REQUIRE(ext == nullptr);

    PacketPool::get().release(pkt);
}

TEST_CASE("REGRESSION: Packet 分片支持", "[regression][phase3]") {
    // ⚠️ 当前契约：Packet 只能经对象池取得（构造函数 private）。
    Packet* pkt = PacketPool::get().acquire();

    pkt->set_transaction_id(7);
    pkt->set_fragment_info(1, 4);
    REQUIRE(pkt->is_fragmented() == true);
    REQUIRE(pkt->get_group_key() == 7); // parent==0 ⇒ 自身 handle

    PacketPool::get().release(pkt);
}

// ========== TransactionContextExt 回归测试 ==========

TEST_CASE("REGRESSION: TransactionContextExt clone", "[regression][phase3]") {
    TransactionContextExt original;
    original.create_timestamp = 100;
    original.source_module = "test";
    original.add_trace("module1", 10, 1, "hopped");

    auto* cloned = dynamic_cast<TransactionContextExt*>(original.clone());
    REQUIRE(cloned != nullptr);
    REQUIRE(cloned->create_timestamp == 100);
    REQUIRE(cloned->source_module == "test");
    REQUIRE(cloned->trace_log.size() == 1);

    // 验证深拷贝
    cloned->source_module = "modified";
    REQUIRE(original.source_module == "test");

    delete cloned;
}

// ========== TransactionTracker 回归测试 ==========

TEST_CASE("REGRESSION: TransactionTracker 完整流程", "[regression][phase3]") {
    auto& tracker = TransactionTracker::instance();
    tracker.initialize();

    // 创建交易（身份唯一来源 = TxnBlock，不再以 payload 为锚）
    uint64_t tid = tracker.create_transaction("cpu", "READ");
    REQUIRE(tid > 0);

    // 记录 hop
    tracker.record_hop(tid, "crossbar", 1, "hopped");
    REQUIRE(tracker.record(tid).has_value());
    REQUIRE(tracker.record(tid)->hop_log.size() == 1);

    // 完成交易
    tracker.complete_transaction(tid);
    REQUIRE(tracker.record(tid)->is_complete == true);

    tracker.remove(tid);
}

// ========== ErrorContextExt 回归测试 ==========

TEST_CASE("REGRESSION: ErrorContextExt 创建", "[regression][phase4]") {
    auto* ext = create_error_context(
        nullptr,
        ErrorCode::COHERENCE_STATE_VIOLATION,
        "Test error",
        "cache"
    );
    REQUIRE(ext == nullptr);  // nullptr payload

    tlm::tlm_generic_payload payload;
    ext = create_error_context(
        &payload,
        ErrorCode::COHERENCE_STATE_VIOLATION,
        "Test error",
        "cache"
    );

    REQUIRE(ext != nullptr);
    REQUIRE(ext->error_code == ErrorCode::COHERENCE_STATE_VIOLATION);
    REQUIRE(ext->error_category == ErrorCategory::COHERENCE);

    // ⚠️ 所有权：`create_error_context` 已把 ext 挂到 payload（`set_extension`）⇒
    //    由 payload 析构回收。此处**不得** `delete ext`（否则二次释放 ⇒ SIGSEGV）。
}

TEST_CASE("REGRESSION: ErrorContextExt 堆栈追踪", "[regression][phase4]") {
    ErrorContextExt ext;
    ext.add_stack_frame("module_a", "func1", "line 10");
    ext.add_stack_frame("module_b", "func2", "line 20");

    REQUIRE(ext.stack_trace.size() == 2);
    REQUIRE(ext.stack_trace[0].module == "module_a");
    REQUIRE(ext.stack_trace[1].function == "func2");
}

// ========== DebugTracker 回归测试 ==========

TEST_CASE("REGRESSION: DebugTracker 错误记录", "[regression][phase4]") {
    auto& tracker = DebugTracker::instance();
    tracker.reset_for_testing();
    tracker.initialize(true, true, false);

    tlm::tlm_generic_payload payload;
    uint64_t error_id =
        tracker.record_error(&payload, ErrorCode::COHERENCE_DEADLOCK, "Deadlock detected", "cache");

    REQUIRE(error_id > 0);
    REQUIRE(tracker.error_count() >= 1);

    const auto* record = tracker.get_error(error_id);
    REQUIRE(record != nullptr);
    REQUIRE(record->is_fatal == true);
}

TEST_CASE("REGRESSION: DebugTracker 状态历史", "[regression][phase4]") {
    auto& tracker = DebugTracker::instance();
    tracker.reset_for_testing();
    tracker.initialize(true, true, false);

    tracker.record_state_transition(0x1000, CoherenceState::INVALID, CoherenceState::SHARED, "read",
                                    1);
    tracker.record_state_transition(0x1000, CoherenceState::SHARED, CoherenceState::EXCLUSIVE,
                                    "upgrade", 2);

    auto history = tracker.get_state_history(0x1000);
    REQUIRE(history.size() >= 2);
}

// ========== ErrorCode 回归测试 ==========

TEST_CASE("REGRESSION: ErrorCode 类别提取", "[regression][phase2]") {
    REQUIRE(get_error_category(ErrorCode::SUCCESS) == ErrorCategory::SUCCESS);
    REQUIRE(get_error_category(ErrorCode::TRANSPORT_INVALID_ADDRESS) == ErrorCategory::TRANSPORT);
    REQUIRE(get_error_category(ErrorCode::COHERENCE_DEADLOCK) == ErrorCategory::COHERENCE);
}

TEST_CASE("REGRESSION: 错误检测函数", "[regression][phase2]") {
    // 严重错误
    REQUIRE(is_fatal_error(ErrorCode::COHERENCE_DEADLOCK) == true);
    REQUIRE(is_fatal_error(ErrorCode::RESOURCE_BUFFER_FULL) == false);

    // 可恢复错误
    REQUIRE(is_recoverable_error(ErrorCode::RESOURCE_BUFFER_FULL) == true);
    REQUIRE(is_recoverable_error(ErrorCode::COHERENCE_DEADLOCK) == false);

    // 成功
    REQUIRE(is_success(ErrorCode::SUCCESS) == true);
}

// ========== 集成回归测试 ==========

TEST_CASE("REGRESSION: 交易 + 错误集成", "[regression][integration]") {
    auto& txn_tracker = TransactionTracker::instance();
    auto& err_tracker = DebugTracker::instance();

    err_tracker.reset_for_testing();
    err_tracker.initialize(true, true, false);

    // 创建交易（当前契约：create_transaction(source, type)，不再以 payload 为锚）
    uint64_t tid = txn_tracker.create_transaction("cpu", "READ");

    // 设置 Packet（⚠️ 当前契约：Packet 只能经对象池取得 —— 构造函数 private）
    Packet* pkt = PacketPool::get().acquire();
    pkt->set_transaction_id(tid);

    // 模拟错误
    pkt->set_error_code(ErrorCode::TRANSPORT_TIMEOUT);
    err_tracker.record_error(pkt->payload, ErrorCode::TRANSPORT_TIMEOUT, "Timeout", "router");

    // 完成交易
    txn_tracker.complete_transaction(tid);

    // 验证
    auto txn_record = txn_tracker.record(tid);
    REQUIRE(txn_record.has_value());
    REQUIRE(txn_record->is_complete == true);

    REQUIRE(err_tracker.error_count() >= 1);

    PacketPool::get().release(pkt);
}

// ========== TLM Modules 回归测试 ==========

TEST_CASE("REGRESSION: CrossbarTLM 透传 (4 端口 multi-port)", "[regression][phase5]") {
    EventQueue eq;
    CrossbarTLM crossbar("xbar", &eq);

    REQUIRE(crossbar.get_module_type() == "CrossbarTLM");
    REQUIRE(crossbar.num_ports() == 4);
    REQUIRE(crossbar.is_initialized() == false);

    crossbar.init();
    REQUIRE(crossbar.is_initialized() == true);

    // 4 端口路由: (addr >> 12) & 0x3 → port idx
    // 0x0000 → port 0
    bundles::CacheReqBundle req;
    req.txn_handle.write(1);
    req.address.write(0x0000);
    crossbar.req_in[0].consume();
    std::memcpy(&crossbar.req_in[0].data(), &req, sizeof(req));
    crossbar.req_in[0].set_valid(true);
    crossbar.tick();

    REQUIRE(crossbar.resp_out[0].valid());
    auto resp = crossbar.resp_out[0].data();
    REQUIRE(resp.txn_handle.read() == 1);
}

TEST_CASE("REGRESSION: MemoryTLM 终止", "[regression][phase5]") {
    EventQueue eq;
    MemoryTLM memory("mem", &eq);

    REQUIRE(memory.get_module_type() == "MemoryTLM");

    // 注: MemoryV2 与 MemoryTLM 在 error path 上存在行为差异。
    //   - MemoryV2 行为: 地址越界时设置 TRANSPORT_INVALID_ADDRESS 错误码,
    //     释放 TransactionContextExt, 增加 errors 计数。
    //   - MemoryTLM 行为: 无错误路径处理, 任何有效请求均返回 0xDEADBEEF 响应。
    // 此差异为有意的架构调整 — TLM 模块专注于周期精确性能建模,
    // 错误注入测试应在模块层测试 (test_p3_2_tlm_integration.cc 等) 中覆盖。

    bundles::CacheReqBundle req;
    req.txn_handle.write(42);
    req.address.write(0x1000);
    req.is_write.write(0);
    memory.req_in().consume();
    std::memcpy(&memory.req_in().data(), &req, sizeof(req));
    memory.req_in().set_valid(true);
    memory.tick();

    REQUIRE(memory.resp_out().valid());
    auto resp = memory.resp_out().data();
    REQUIRE(resp.txn_handle.read() == 42);
}

TEST_CASE("REGRESSION: TLM Modules 层次化复位", "[regression][phase5]") {
    EventQueue eq;
    CacheTLM cache("cache", &eq);
    MemoryTLM memory("memory", &eq);

    cache.add_child(&memory);

    ResetConfig config;
    config.hierarchical = true;
    cache.reset(config);

    // 复位成功（不崩溃即通过）
    REQUIRE(cache.is_reset_pending() == false);
    REQUIRE(memory.is_reset_pending() == false);

    bundles::CacheReqBundle write_req;
    write_req.txn_handle.write(1);
    write_req.address.write(0x1000);
    write_req.is_write.write(1);
    write_req.data.write(0xABCD);
    cache.req_in().consume();
    std::memcpy(&cache.req_in().data(), &write_req, sizeof(write_req));
    cache.req_in().set_valid(true);
    cache.tick();

    cache.reset(config);

    bundles::CacheReqBundle read_req;
    read_req.txn_handle.write(2);
    read_req.address.write(0x1000);
    read_req.is_write.write(0);
    cache.req_in().consume();
    std::memcpy(&cache.req_in().data(), &read_req, sizeof(read_req));
    cache.req_in().set_valid(true);
    cache.tick();

    REQUIRE(cache.resp_out().valid());
    auto resp = cache.resp_out().data();
    REQUIRE(resp.is_hit.read() == false);
}
