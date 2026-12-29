// test/test_stream_bundle_mem_mapped.cc
// Stream Bundle 叶子层首刀（ADR-X.26 / doc21）——全部用例标签 [stream_bundle][mem_mapped]
// 作者 CppTLM Team / 日期 2026-12-29
#include <catch2/catch_all.hpp>

#include <array>
#include <cstdint>
#include <memory>
#include <random>
#include <stdexcept>
#include <string>
#include <type_traits>
#include <vector>

#include "bundles/cache_bundles_tlm.hh"
#include "bundles/mem_mapped_bundles_tlm.hh"
#include "core/module_factory.hh"
#include "core/param_errors.hh"
#include "framework/chstream_adapter_factory.hh"
#include "framework/stream_adapter.hh"
#include "tlm_unit/mem_mapped_backend.hh"
#include "tlm_unit/mem_mapped_ram_leaf.hh"
#include "tlm_unit/stream_bundle_leaf.hh"
#include "utils/var_resolver.hh"

#include <nlohmann/json.hpp>

using json = nlohmann::json;
using tlm_unit::mem_mapped::MemMappedRamLeaf;
using tlm_unit::mem_mapped::MemMappedSlaveLeafBase;

namespace {

    // ---------------------------------------------------------------- 夹具

    /// 直连夹具：持 5 条流的环境侧信号；step() 顺序严格按 doc21 §4/§8。
    class MemMappedFixture {
    public:
        explicit MemMappedFixture(EventQueue& eq) {
            (void)eq;
        } // 默认**未 attach**
        ~MemMappedFixture() {
            delete leaf_;
        }

        void attach(MemMappedRamLeaf* leaf) {
            delete leaf_;
            leaf_ = leaf;
        }

        MemMappedRamLeaf& leaf() {
            return *leaf_;
        }

        /// OUT 流的环境侧 ready（默认常备；背压用例置 false）。
        void set_out_ready(bool ready) {
            out_ready_ = ready;
        }

        void step() {
            if (!leaf_) {
                throw std::logic_error("MemMappedFixture: not attached");
            }
            // 环境写 OUT ready（OUT 的 ready 归环境）
            leaf_->rd_beat_slot().ready = out_ready_;
            leaf_->wr_resp_slot().ready = out_ready_;
            leaf_->tick();
            const auto& beat = leaf_->last_beat();
            // 清已 fire 的 IN valid（未 fire 的保持 ⇒ 上游保持 valid+payload）
            if (beat.fire[MemMappedSlaveLeafBase::kIndexRdReq]) {
                leaf_->rd_req_slot().valid = false;
            }
            if (beat.fire[MemMappedSlaveLeafBase::kIndexWrAddr]) {
                leaf_->wr_addr_slot().valid = false;
            }
            if (beat.fire[MemMappedSlaveLeafBase::kIndexWrBeat]) {
                leaf_->wr_beat_slot().valid = false;
            }
        }

        void drive_rd_req(uint32_t addr, uint32_t opcode, uint32_t size, uint32_t len,
                          uint32_t burst, uint32_t id) {
            auto& slot = leaf_->rd_req_slot();
            slot.payload.addr.write(addr);
            slot.payload.opcode.write(opcode);
            slot.payload.size.write(size);
            slot.payload.len.write(len);
            slot.payload.burst.write(burst);
            slot.payload.id.write(id);
            slot.valid = true;
        }

        void drive_wr_addr(uint32_t addr, uint32_t opcode, uint32_t size, uint32_t len,
                           uint32_t burst, uint32_t id) {
            auto& slot = leaf_->wr_addr_slot();
            slot.payload.addr.write(addr);
            slot.payload.opcode.write(opcode);
            slot.payload.size.write(size);
            slot.payload.len.write(len);
            slot.payload.burst.write(burst);
            slot.payload.id.write(id);
            slot.valid = true;
        }

        void drive_wr_beat(uint32_t data, uint32_t wstrb, bool last) {
            auto& slot = leaf_->wr_beat_slot();
            slot.payload.data.write(data);
            slot.payload.wstrb.write(wstrb);
            slot.payload.last.write(last ? 1u : 0u);
            slot.valid = true;
        }

    private:
        MemMappedRamLeaf* leaf_ = nullptr;
        bool out_ready_ = true;
    };

    /// 建一个已 attach 的夹具（栈上叶子 + RAII 夹具持有）。
    class AttachedFixture {
    public:
        explicit AttachedFixture(EventQueue& eq)
            : fx_(eq), leaf_(new MemMappedRamLeaf("ram", &eq)) {
            fx_.attach(leaf_);
        }
        MemMappedFixture& fx() {
            return fx_;
        }
        MemMappedRamLeaf& leaf() {
            return *leaf_;
        }

    private:
        MemMappedFixture fx_;
        MemMappedRamLeaf* leaf_;
    };

    constexpr uint32_t kOpGet = 0;
    constexpr uint32_t kOpPutFull = 1;
    constexpr uint32_t kOpPutPartial = 2;
    constexpr uint32_t kBurstIncr = 0;
    constexpr uint32_t kSize4B = 2;

} // namespace

// ---------------------------------------------------------------- Task 1：Bundle 契约

TEST_CASE("V26-2: MemMapped Bundle 字段/宽度/布局/两请求 struct 不同型",
          "[stream_bundle][mem_mapped][ac2]") {
    using namespace bundles;
    static_assert(std::is_trivially_copyable_v<MemMappedRdReqBundle>);
    static_assert(std::is_standard_layout_v<MemMappedRdReqBundle>);
    static_assert(std::is_trivially_copyable_v<MemMappedRdBeatBundle>);
    static_assert(std::is_standard_layout_v<MemMappedRdBeatBundle>);
    static_assert(std::is_trivially_copyable_v<MemMappedWrBeatBundle>);
    static_assert(std::is_standard_layout_v<MemMappedWrBeatBundle>);
    static_assert(std::is_trivially_copyable_v<MemMappedWrRespBundle>);
    static_assert(std::is_standard_layout_v<MemMappedWrRespBundle>);
    static_assert(!std::is_same_v<MemMappedRdReqBundle, MemMappedWrAddrBundle>);
    static_assert(std::is_same_v<decltype(MemMappedRdReqBundle::addr), ch_uint<32>>);
    static_assert(std::is_same_v<decltype(MemMappedRdReqBundle::opcode), ch_uint<4>>);
    static_assert(std::is_same_v<decltype(MemMappedRdReqBundle::size), ch_uint<3>>);
    static_assert(std::is_same_v<decltype(MemMappedRdReqBundle::len), ch_uint<8>>);
    static_assert(std::is_same_v<decltype(MemMappedRdReqBundle::burst), ch_uint<2>>);
    static_assert(std::is_same_v<decltype(MemMappedRdReqBundle::id), ch_uint<4>>);
    static_assert(std::is_same_v<decltype(MemMappedRdBeatBundle::data), ch_uint<32>>);
    static_assert(std::is_same_v<decltype(MemMappedRdBeatBundle::resp), ch_uint<3>>);
    static_assert(std::is_same_v<decltype(MemMappedRdBeatBundle::corrupt), ch_bool>);
    static_assert(std::is_same_v<decltype(MemMappedRdBeatBundle::last), ch_bool>);
    static_assert(std::is_same_v<decltype(MemMappedWrBeatBundle::wstrb), ch_uint<4>>);
    static_assert(std::is_same_v<decltype(MemMappedWrRespBundle::id), ch_uint<4>>);
    static_assert(ch_uint<32>::width == 32u);
    static_assert(ch_uint<4>::width == 4u);
    REQUIRE(tlm_unit::mem_mapped::kAddrWidth == 32u);
    REQUIRE(tlm_unit::mem_mapped::kIdWidth == 4u);
    REQUIRE(tlm_unit::mem_mapped::kDataWidth == 32u);
    REQUIRE(tlm_unit::mem_mapped::kStrbWidth == 4u);
    REQUIRE(tlm_unit::mem_mapped::kWindowBase == 0u);
    REQUIRE(tlm_unit::mem_mapped::kWindowSize == 1024u);
    REQUIRE(tlm_unit::mem_mapped::kWords == 256u);
}

// ---------------------------------------------------------------- Task 3：L1 守卫 + 复位编排

namespace {
    class ProbeLeaf final : public tlm_unit::StreamBundleLeafBase {
    public:
        using tlm_unit::StreamBundleLeafBase::StreamBundleLeafBase;
        void tick() override {
        }
        bool leaf_state_cleared = false;
        bool backend_reset_called = false;

    protected:
        void reset_leaf_state() override {
            leaf_state_cleared = true;
        }
        void reset_backend() override {
            backend_reset_called = true;
        }
    };
} // namespace

TEST_CASE("V26-3: L1 adapter 守卫（nullptr 接受 / 非空抛）+ 复位编排",
          "[stream_bundle][mem_mapped][ac3]") {
    EventQueue eq;
    ProbeLeaf leaf("leaf", &eq);

    SECTION("nullptr 不抛") {
        REQUIRE_NOTHROW(leaf.set_stream_adapter(nullptr));
    }
    SECTION("非空 adapter 抛 std::runtime_error") {
        struct DummyAdapter : cpptlm::StreamAdapterBase {
            void tick() override {
            }
            void bind_ports(MasterPort*, SlavePort*, MasterPort* = nullptr,
                            SlavePort* = nullptr) override {
            }
            void process_request_input(Packet*) override {
            }
            Packet* process_response_output() override {
                return nullptr;
            }
        } adapter;
        REQUIRE_THROWS_AS(leaf.set_stream_adapter(&adapter), std::runtime_error);
    }
    SECTION("num_ports/active_port_count 保持基类默认 1") {
        REQUIRE(leaf.num_ports() == 1u);
        REQUIRE(leaf.active_port_count() == 1u);
    }
    SECTION("reset() 编排：先清叶状态，再复位 backend") {
        leaf.reset();
        REQUIRE(leaf.leaf_state_cleared);
        REQUIRE(leaf.backend_reset_called);
    }
}

// ---------------------------------------------------------------- Task 4：L2 5 流契约 +
// 访问器类型错配

TEST_CASE("V26-3: L2 5 流契约 + 访问器类型错配不可调用 + 快照定型",
          "[stream_bundle][mem_mapped][ac3]") {
    using namespace tlm_unit::mem_mapped;
    using L2 = MemMappedSlaveLeafBase;

    static_assert(L2::kStreamSpecs[0].name == std::string_view("rd_req"));
    static_assert(L2::kStreamSpecs[1].name == std::string_view("rd_beat"));
    static_assert(L2::kStreamSpecs[2].name == std::string_view("wr_addr"));
    static_assert(L2::kStreamSpecs[3].name == std::string_view("wr_beat"));
    static_assert(L2::kStreamSpecs[4].name == std::string_view("wr_resp"));
    static_assert(L2::kStreamSpecs[0].direction == LeafDirection::In);
    static_assert(L2::kStreamSpecs[1].direction == LeafDirection::Out);
    static_assert(L2::kStreamSpecs[2].direction == LeafDirection::In);
    static_assert(L2::kStreamSpecs[3].direction == LeafDirection::In);
    static_assert(L2::kStreamSpecs[4].direction == LeafDirection::Out);
    static_assert(L2::kStreamSpecs[0].payload_kind == StreamPayloadKind::RdReq);
    static_assert(L2::kStreamSpecs[4].payload_kind == StreamPayloadKind::WrResp);

    using RdReqAcc = bundles::MemMappedRdReqBundle& (L2::*)();
    using WrAddrAcc = bundles::MemMappedWrAddrBundle& (L2::*)();
    static_assert(std::is_same_v<decltype(&L2::rd_req_payload), RdReqAcc>);
    static_assert(std::is_same_v<decltype(&L2::wr_addr_payload), WrAddrAcc>);
    static_assert(!std::is_convertible_v<RdReqAcc, WrAddrAcc>,
                  "RdReq accessor must not be usable where WrAddr accessor is expected");

    static_assert(std::extent_v<decltype(MemMappedSlaveLeafBase::LastBeat::fire)> == 5);
    static_assert(MemMappedSlaveLeafBase::kIndexRdReq == 0u);
    static_assert(MemMappedSlaveLeafBase::kIndexRdBeat == 1u);
    static_assert(MemMappedSlaveLeafBase::kIndexWrAddr == 2u);
    static_assert(MemMappedSlaveLeafBase::kIndexWrBeat == 3u);
    static_assert(MemMappedSlaveLeafBase::kIndexWrResp == 4u);

    EventQueue eq;
    MemMappedSlaveLeafBase leaf("l2", &eq);
    REQUIRE(leaf.last_beat().fire[0] == false);
    REQUIRE(leaf.num_ports() == 1u);
    REQUIRE_FALSE(ChStreamAdapterFactory::get().knows("MemMappedRamLeaf"));
}

// ---------------------------------------------------------------- Task 5：Backend 接口 + 工厂

TEST_CASE("V26-3/AC-4: Backend 接口形状 + 工厂存在性", "[stream_bundle][mem_mapped][ac3][ac4]") {
    using namespace tlm_unit::mem_mapped;
    static_assert(std::has_virtual_destructor_v<MemMappedBackend>);
    static_assert(std::is_abstract_v<MemMappedBackend>);
    static_assert(std::is_same_v<decltype(&MemMappedBackend::kind),
                                 const char* (MemMappedBackend::*)() const>);
    static_assert(std::is_same_v<decltype(&MemMappedBackend::reset), void (MemMappedBackend::*)()>);
    static_assert(std::is_same_v<decltype(&MemMappedBackend::step),
                                 void (MemMappedBackend::*)(MemMappedSlaveLeafBase&)>);
    REQUIRE(has_backend("behavioral"));
#if defined(CPPTLM_WITH_MEM_MAPPED_CPPHDL_BRIDGE)
    REQUIRE(has_backend("cpphdl")); // ON 构建：cpphdl 已编入
#else
    REQUIRE_FALSE(has_backend("cpphdl")); // OFF 构建：cpphdl 未编入
#endif
    REQUIRE_FALSE(has_backend(nullptr));
    REQUIRE(create_mem_mapped_backend("behavioral") != nullptr);
    REQUIRE(create_mem_mapped_backend("nope") == nullptr);
}

// ---------------------------------------------------------------- Task 6：L3 默认 backend

TEST_CASE("V26-4/AC-7: L3 构造期默认 behavioral backend + 模块类型",
          "[stream_bundle][mem_mapped][ac4][ac7]") {
    EventQueue eq;
    MemMappedRamLeaf leaf("ram", &eq);
    REQUIRE(leaf.get_module_type() == "MemMappedRamLeaf");
    REQUIRE(leaf.num_ports() == 1u);
    REQUIRE(leaf.active_port_count() == 1u);
    REQUIRE_NOTHROW(leaf.tick());
    REQUIRE_NOTHROW(leaf.reset());
}

// ---------------------------------------------------------------- Task 7：状态方程

TEST_CASE("V26-6a: 状态方程——Idle ready / 读优先 / 非 Idle 两请求 ready=0",
          "[stream_bundle][mem_mapped][ac6a]") {
    EventQueue eq;
    AttachedFixture af(eq);
    auto& fx = af.fx();
    auto& leaf = af.leaf();

    SECTION("Idle 拍：rd_req_ready=1、wr_addr_ready=!rd_req_valid、wr_beat_ready=0") {
        fx.step();
        REQUIRE(leaf.rd_req_slot().ready == true);
        REQUIRE(leaf.wr_addr_slot().ready == true);
        REQUIRE(leaf.wr_beat_slot().ready == false);
        REQUIRE(leaf.rd_beat_slot().valid == false);
        REQUIRE(leaf.wr_resp_slot().valid == false);
    }
    SECTION("同拍 rd_req.valid + wr_addr.valid ⇒ 读优先（wr_addr_ready=0）") {
        fx.drive_rd_req(0x0, kOpGet, kSize4B, 0, kBurstIncr, 0x3);
        fx.step();
        REQUIRE(leaf.rd_req_slot().ready == true);
        REQUIRE(leaf.wr_addr_slot().ready == false);
    }
    SECTION("rd_req 非法时仍读优先（wr_addr_ready=0）") {
        fx.drive_rd_req(0x0, kOpGet, kSize4B, 5 /*len!=0 非法*/, kBurstIncr, 0x3);
        fx.step();
        REQUIRE(leaf.wr_addr_slot().ready == false);
    }
}

// ---------------------------------------------------------------- Task 8：合法读

TEST_CASE("V26-7: 合法读——拍号 + id 回显 + 窗口/对齐边界", "[stream_bundle][mem_mapped][ac6b]") {
    EventQueue eq;
    AttachedFixture af(eq);
    auto& fx = af.fx();
    auto& leaf = af.leaf();

    SECTION("addr=0x0 合法：拍 k 接受 → 拍 k+1 响应 → 拍 k+2 回 Idle") {
        fx.drive_rd_req(0x0, kOpGet, kSize4B, 0, kBurstIncr, 0x7);
        fx.step();
        REQUIRE(leaf.last_beat().fire[MemMappedSlaveLeafBase::kIndexRdReq] == true);
        REQUIRE(leaf.rd_beat_slot().valid == false);

        fx.step();
        REQUIRE(leaf.rd_beat_slot().valid == true);
        REQUIRE(leaf.last_beat().fire[MemMappedSlaveLeafBase::kIndexRdBeat] == true);
        REQUIRE(leaf.rd_beat_slot().payload.resp.read() == 0u); // Okay
        REQUIRE(leaf.rd_beat_slot().payload.last.read() == 1u);
        REQUIRE(leaf.rd_beat_slot().payload.id.read() == 0x7u);

        fx.step();
        REQUIRE(leaf.rd_beat_slot().valid == false);
    }
    SECTION("addr=0x3FC（窗口内末端）合法") {
        fx.drive_rd_req(0x3FC, kOpGet, kSize4B, 0, kBurstIncr, 0x1);
        fx.step();
        fx.step();
        REQUIRE(leaf.rd_beat_slot().valid == true);
        REQUIRE(leaf.rd_beat_slot().payload.resp.read() == 0u);
    }
    SECTION("addr=0x400（窗口外）非法 ⇒ SlaveErr") {
        fx.drive_rd_req(0x400, kOpGet, kSize4B, 0, kBurstIncr, 0x1);
        fx.step();
        fx.step();
        REQUIRE(leaf.rd_beat_slot().valid == true);
        REQUIRE(leaf.rd_beat_slot().payload.resp.read() == 2u); // SlaveErr
    }
    SECTION("addr=0x2（非对齐）非法 ⇒ SlaveErr") {
        fx.drive_rd_req(0x2, kOpGet, kSize4B, 0, kBurstIncr, 0x1);
        fx.step();
        fx.step();
        REQUIRE(leaf.rd_beat_slot().valid == true);
        REQUIRE(leaf.rd_beat_slot().payload.resp.read() == 2u);
    }
}

// ---------------------------------------------------------------- Task 9：非法读 + 截断

TEST_CASE("V26-8: 任意非法读——len+1 拍 SlaveErr", "[stream_bundle][mem_mapped][ac6c]") {
    EventQueue eq;
    AttachedFixture af(eq);
    auto& fx = af.fx();
    auto& leaf = af.leaf();

    SECTION("size!=2 非法且 len=0 ⇒ 恰好 1 拍 SlaveErr，末拍 last=1") {
        fx.drive_rd_req(0x0, kOpGet, 3 /*size!=2 非法*/, 0, kBurstIncr, 0x2);
        fx.step(); // 拍 k：接受非法读
        REQUIRE(leaf.last_beat().fire[MemMappedSlaveLeafBase::kIndexRdReq] == true);

        fx.step(); // 拍 k+1：第 1 拍（也是末拍）错误响应
        REQUIRE(leaf.rd_beat_slot().valid == true);
        REQUIRE(leaf.rd_beat_slot().payload.resp.read() == 2u);
        REQUIRE(leaf.rd_beat_slot().payload.data.read() == 0u);
        REQUIRE(leaf.rd_beat_slot().payload.corrupt.read() == 0u);
        REQUIRE(leaf.rd_beat_slot().payload.last.read() == 1u);
        REQUIRE(leaf.rd_beat_slot().payload.id.read() == 0x2u);

        fx.step(); // 拍 k+2：回 Idle
        REQUIRE(leaf.rd_beat_slot().valid == false);
    }
    SECTION("len=2 非法 ⇒ 恰好 3 拍 SlaveErr，仅末拍 last=1") {
        fx.drive_rd_req(0x0, kOpGet, 3 /*非法*/, 2, kBurstIncr, 0x2);
        fx.step();
        fx.step();
        REQUIRE(leaf.rd_beat_slot().valid == true);
        REQUIRE(leaf.rd_beat_slot().payload.last.read() == 0u); // 第 1 拍非末拍
        fx.step();
        REQUIRE(leaf.rd_beat_slot().valid == true);
        REQUIRE(leaf.rd_beat_slot().payload.last.read() == 0u); // 第 2 拍非末拍
        fx.step();
        REQUIRE(leaf.rd_beat_slot().valid == true);
        REQUIRE(leaf.rd_beat_slot().payload.last.read() == 1u); // 第 3 拍末拍
        fx.step();
        REQUIRE(leaf.rd_beat_slot().valid == false);
    }
}

TEST_CASE("V26-10: 位宽截断手推期望表", "[stream_bundle][mem_mapped][ac6e]") {
    bundles::MemMappedRdReqBundle b;
    b.addr.write(0x100000000ULL); // 2^32 → 0
    b.opcode.write(0x10);         // → Get
    b.size.write(0xA);            // → 2
    b.len.write(0x101);           // → 1
    b.burst.write(4);             // → Incr
    b.id.write(0x1F);             // → 0xF
    const auto t = tlm_unit::mem_mapped::detail::truncate(b);
    REQUIRE(t.addr == 0u);
    REQUIRE(t.opcode == static_cast<uint32_t>(tlm_unit::mem_mapped::Opcode::Get));
    REQUIRE(t.size == 2u);
    REQUIRE(t.len == 1u);
    REQUIRE(t.burst == static_cast<uint32_t>(tlm_unit::mem_mapped::Burst::Incr));
    REQUIRE(t.id == 0xFu);
}

// ---------------------------------------------------------------- Task 10：合法写

TEST_CASE("V26-7/AC-6d: 合法写——wstrb 逐字节 + 提交 + 读回 golden",
          "[stream_bundle][mem_mapped][ac6b][ac6d]") {
    EventQueue eq;
    AttachedFixture af(eq);
    auto& fx = af.fx();
    auto& leaf = af.leaf();

    // 第一次写：0xAABBCCDD，wstrb=0xF
    fx.drive_wr_addr(0x0, kOpPutFull, kSize4B, 0, kBurstIncr, 0x1);
    fx.drive_wr_beat(0xAABBCCDDu, 0xFu, true);
    fx.step(); // 拍 k：收 wr_addr（Idle 拍 wr_beat_ready=0）
    REQUIRE(leaf.last_beat().fire[MemMappedSlaveLeafBase::kIndexWrAddr] == true);
    REQUIRE(leaf.last_beat().fire[MemMappedSlaveLeafBase::kIndexWrBeat] == false);

    fx.step(); // 拍 k+1：收 wr_beat（last=1）⇒ 提交
    REQUIRE(leaf.last_beat().fire[MemMappedSlaveLeafBase::kIndexWrBeat] == true);

    fx.step(); // 拍 k+2：wr_resp valid=1
    REQUIRE(leaf.wr_resp_slot().valid == true);
    REQUIRE(leaf.wr_resp_slot().payload.resp.read() == 0u); // Okay
    REQUIRE(leaf.wr_resp_slot().payload.id.read() == 0x1u);

    fx.step(); // 拍 k+3：回 Idle
    REQUIRE(leaf.wr_resp_slot().valid == false);

    // 第二次写：0x11223344，wstrb=0x5 ⇒ 只覆盖字节 0 与 2
    fx.drive_wr_addr(0x0, kOpPutPartial, kSize4B, 0, kBurstIncr, 0x1);
    fx.drive_wr_beat(0x11223344u, 0x5u, true);
    fx.step();
    fx.step();
    fx.step();
    REQUIRE(leaf.wr_resp_slot().valid == true);
    fx.step();

    // 读回：0xAA22CC44
    fx.drive_rd_req(0x0, kOpGet, kSize4B, 0, kBurstIncr, 0x9);
    fx.step();
    fx.step();
    REQUIRE(leaf.rd_beat_slot().valid == true);
    REQUIRE(leaf.rd_beat_slot().payload.data.read() == 0xAA22CC44u);
    REQUIRE(leaf.rd_beat_slot().payload.id.read() == 0x9u);
}

// ---------------------------------------------------------------- Task 11：非法写 / bad last

TEST_CASE("V26-9: 非法写/bad last——排空只由 last 决定 + RAM 零改动",
          "[stream_bundle][mem_mapped][ac6d]") {
    EventQueue eq;
    AttachedFixture af(eq);
    auto& fx = af.fx();
    auto& leaf = af.leaf();

    fx.drive_wr_addr(0x0, kOpPutFull, 3 /*size!=2 非法*/, 0, kBurstIncr, 0x4);
    fx.step();
    REQUIRE(leaf.last_beat().fire[MemMappedSlaveLeafBase::kIndexWrAddr] == true);

    fx.step(); // 排空中：wr_beat_ready=1、wr_resp_valid=0
    REQUIRE(leaf.wr_beat_slot().ready == true);
    REQUIRE(leaf.wr_resp_slot().valid == false);

    fx.drive_wr_beat(0xDEADBEEFu, 0xFu, true); // last=1 ⇒ 立即结束排空
    fx.step();
    REQUIRE(leaf.last_beat().fire[MemMappedSlaveLeafBase::kIndexWrBeat] == true);

    fx.step(); // WrErrResp
    REQUIRE(leaf.wr_resp_slot().valid == true);
    REQUIRE(leaf.wr_resp_slot().payload.resp.read() == 2u); // SlaveErr
    REQUIRE(leaf.wr_resp_slot().payload.id.read() == 0x4u);

    fx.step();
    REQUIRE(leaf.wr_resp_slot().valid == false);

    // 排空全程未写 RAM：整字回读为 0
    fx.drive_rd_req(0x0, kOpGet, kSize4B, 0, kBurstIncr, 0x1);
    fx.step();
    fx.step();
    REQUIRE(leaf.rd_beat_slot().valid == true);
    REQUIRE(leaf.rd_beat_slot().payload.data.read() == 0u);
}

TEST_CASE("V26-9: 合法 wr_addr 首拍 last=0 ⇒ 不提交并转排空", "[stream_bundle][mem_mapped][ac6d]") {
    EventQueue eq;
    AttachedFixture af(eq);
    auto& fx = af.fx();
    auto& leaf = af.leaf();

    fx.drive_wr_addr(0x0, kOpPutFull, kSize4B, 0, kBurstIncr, 0x1);
    fx.drive_wr_beat(0x12345678u, 0xFu, false /*last=0*/);
    fx.step(); // 收 wr_addr
    fx.step(); // 收 wr_beat（last=0）⇒ 不提交，转排空
    REQUIRE(leaf.wr_resp_slot().valid == false);

    fx.drive_wr_beat(0u, 0u, true); // 排空结束
    fx.step();
    fx.step();
    REQUIRE(leaf.wr_resp_slot().valid == true);
    REQUIRE(leaf.wr_resp_slot().payload.resp.read() == 2u); // SlaveErr

    fx.step();
    fx.step();
    fx.drive_rd_req(0x0, kOpGet, kSize4B, 0, kBurstIncr, 0x1);
    fx.step();
    fx.step();
    REQUIRE(leaf.rd_beat_slot().valid == true);
    REQUIRE(leaf.rd_beat_slot().payload.data.read() == 0u); // 未提交
}

// ---------------------------------------------------------------- Task 12：params.backend 契约

TEST_CASE("V26-4: params.backend fail-loud + 生命周期", "[stream_bundle][mem_mapped][ac4]") {
    using namespace tlm_unit::mem_mapped;
    EventQueue eq;
    MemMappedRamLeaf leaf("ram", &eq);

    SECTION("非 object params（含 null/数组/标量）⇒ ParamValidationError") {
        for (const json& bad : {json(nullptr), json::array({1}), json(42), json("x"), json(true)}) {
            REQUIRE_THROWS_AS(leaf.set_config(bad), cpptlm::ParamValidationError);
        }
    }
    SECTION("backend 值类型非法 ⇒ 抛") {
        for (const json& bad :
             {json(nullptr), json(42), json(true), json::array({}), json(json::object())}) {
            REQUIRE_THROWS_AS(leaf.set_config(json{{"backend", bad}}),
                              cpptlm::ParamValidationError);
        }
    }
    SECTION("backend 枚举外 ⇒ 抛") {
        REQUIRE_THROWS_AS(leaf.set_config(json{{"backend", "fpga"}}), cpptlm::ParamValidationError);
    }
    SECTION("9 个保留键逐个 ⇒ 抛") {
        for (const char* key : {"window_base", "window_size", "words", "addr_width", "id_width",
                                "data_width", "strb_width", "type", "mem_type"}) {
            REQUIRE_THROWS_AS(leaf.set_config(json{{key, 1}}), cpptlm::ParamValidationError);
        }
    }
    SECTION("未知键 ⇒ 抛") {
        REQUIRE_THROWS_AS(leaf.set_config(json{{"backend", "behavioral"}, {"nope", 1}}),
                          cpptlm::ParamValidationError);
    }
    SECTION("cpphdl 选择按构建配置：OFF ⇒ 抛；ON ⇒ 成功") {
        if (has_backend("cpphdl")) {
            REQUIRE_NOTHROW(leaf.set_config(json{{"backend", "cpphdl"}}));
        } else {
            REQUIRE_THROWS_AS(leaf.set_config(json{{"backend", "cpphdl"}}),
                              cpptlm::ParamValidationError);
        }
    }
    SECTION("合法配置 ⇒ 成功") {
        REQUIRE_NOTHROW(leaf.set_config(json{{"backend", "behavioral"}}));
        REQUIRE_NOTHROW(leaf.set_config(json::object()));
    }
    SECTION("幂等：两次同 kind 配置不抛") {
        REQUIRE_NOTHROW(leaf.set_config(json{{"backend", "behavioral"}}));
        REQUIRE_NOTHROW(leaf.set_config(json{{"backend", "behavioral"}}));
    }
    SECTION("tick 后异 kind ⇒ 抛（旧状态可继续跑）") {
        REQUIRE_NOTHROW(leaf.set_config(json{{"backend", "behavioral"}}));
        leaf.tick();
        REQUIRE_THROWS_AS(leaf.set_config(json{{"backend", "cpphdl"}}),
                          cpptlm::ParamValidationError);
        REQUIRE_NOTHROW(leaf.tick());
    }
    SECTION("错误 reason 必须含键名") {
        try {
            leaf.set_config(json{{"backend", "fpga"}});
            FAIL("expected ParamValidationError");
        } catch (const cpptlm::ParamValidationError& e) {
            REQUIRE(std::string(e.what()).find("backend") != std::string::npos);
        }
    }
}

// ---------------------------------------------------------------- Task 13：夹具完备化

TEST_CASE("V26-5: 单写者信号槽 + 背压稳定 + 未 attach 抛", "[stream_bundle][mem_mapped][ac5]") {
    EventQueue eq;

    SECTION("未 attach 调 step() ⇒ std::logic_error") {
        MemMappedFixture detached(eq);
        REQUIRE_THROWS_AS(detached.step(), std::logic_error);
    }
    SECTION("OUT valid 被背压时多拍稳定、恢复后恰好交付一次") {
        AttachedFixture af(eq);
        auto& fx = af.fx();
        auto& leaf = af.leaf();
        fx.drive_rd_req(0x0, kOpGet, kSize4B, 0, kBurstIncr, 0x1);
        fx.step();               // 接受读
        fx.set_out_ready(false); // 背压
        fx.step();
        const auto b1 = leaf.last_beat();
        REQUIRE(b1.valid[MemMappedSlaveLeafBase::kIndexRdBeat] == true);
        REQUIRE(b1.fire[MemMappedSlaveLeafBase::kIndexRdBeat] == false);
        fx.step();
        const auto b2 = leaf.last_beat();
        REQUIRE(b2.valid[MemMappedSlaveLeafBase::kIndexRdBeat] == true);
        REQUIRE(b2.fire[MemMappedSlaveLeafBase::kIndexRdBeat] == false);
        REQUIRE(b2.rd_beat_payload.data.read() == b1.rd_beat_payload.data.read());
        REQUIRE(b2.rd_beat_payload.id.read() == b1.rd_beat_payload.id.read());
        fx.set_out_ready(true); // 恢复
        fx.step();
        REQUIRE(leaf.last_beat().fire[MemMappedSlaveLeafBase::kIndexRdBeat] ==
                true); // 恰好交付一次
    }
    SECTION("Idle 拍叶子不自行拉高 OUT valid") {
        AttachedFixture af(eq);
        auto& fx = af.fx();
        auto& leaf = af.leaf();
        fx.step();
        REQUIRE(leaf.rd_beat_slot().valid == false);
        REQUIRE(leaf.wr_resp_slot().valid == false);
    }
}

// ---------------------------------------------------------------- Task 14：cpphdl 后端存在性

TEST_CASE("V26-13: cpphdl 后端按构建配置存在性", "[stream_bundle][mem_mapped][ac9a]") {
    using namespace tlm_unit::mem_mapped;
#if defined(CPPTLM_WITH_MEM_MAPPED_CPPHDL_BRIDGE)
    REQUIRE(has_backend("cpphdl"));
#else
    REQUIRE_FALSE(has_backend("cpphdl"));
    REQUIRE(has_backend("behavioral"));
#endif
}

// ---------------------------------------------------------------- Task 15：双 backend 差分

#if defined(CPPTLM_WITH_MEM_MAPPED_CPPHDL_BRIDGE)
namespace {

    using tlm_unit::mem_mapped::MemMappedRamLeaf;
    using tlm_unit::mem_mapped::MemMappedSlaveLeafBase;

    struct DiffStats {
        unsigned beats = 0;
        unsigned legal_rd = 0;
        unsigned legal_wr = 0;
        unsigned bad_rd_len0 = 0;
        unsigned bad_rd_lenN = 0;
        unsigned bad_addr_drain = 0;
        unsigned bad_last_drain = 0;
        unsigned backpressure = 0;
        unsigned rd_priority = 0;
        unsigned trunc_req = 0;
        unsigned nonidle_reset = 0;
        unsigned hold_checks = 0;
        bool have_prev_a = false;
        bool have_prev_b = false;
        MemMappedSlaveLeafBase::LastBeat prev_a{};
        MemMappedSlaveLeafBase::LastBeat prev_b{};
    };

    /// 比较单一流的 payload 逐字段相等（仅在 valid 拍使用）。
    bool flow_payload_equal(const MemMappedSlaveLeafBase::LastBeat& p,
                            const MemMappedSlaveLeafBase::LastBeat& c, unsigned i) {
        using L2 = MemMappedSlaveLeafBase;
        switch (i) {
        case L2::kIndexRdReq:
            return p.rd_req_payload.addr.read() == c.rd_req_payload.addr.read() &&
                   p.rd_req_payload.opcode.read() == c.rd_req_payload.opcode.read() &&
                   p.rd_req_payload.size.read() == c.rd_req_payload.size.read() &&
                   p.rd_req_payload.len.read() == c.rd_req_payload.len.read() &&
                   p.rd_req_payload.burst.read() == c.rd_req_payload.burst.read() &&
                   p.rd_req_payload.id.read() == c.rd_req_payload.id.read();
        case L2::kIndexRdBeat:
            return p.rd_beat_payload.data.read() == c.rd_beat_payload.data.read() &&
                   p.rd_beat_payload.resp.read() == c.rd_beat_payload.resp.read() &&
                   p.rd_beat_payload.corrupt.read() == c.rd_beat_payload.corrupt.read() &&
                   p.rd_beat_payload.id.read() == c.rd_beat_payload.id.read() &&
                   p.rd_beat_payload.last.read() == c.rd_beat_payload.last.read();
        case L2::kIndexWrAddr:
            return p.wr_addr_payload.addr.read() == c.wr_addr_payload.addr.read() &&
                   p.wr_addr_payload.opcode.read() == c.wr_addr_payload.opcode.read() &&
                   p.wr_addr_payload.size.read() == c.wr_addr_payload.size.read() &&
                   p.wr_addr_payload.len.read() == c.wr_addr_payload.len.read() &&
                   p.wr_addr_payload.burst.read() == c.wr_addr_payload.burst.read() &&
                   p.wr_addr_payload.id.read() == c.wr_addr_payload.id.read();
        case L2::kIndexWrBeat:
            return p.wr_beat_payload.data.read() == c.wr_beat_payload.data.read() &&
                   p.wr_beat_payload.wstrb.read() == c.wr_beat_payload.wstrb.read() &&
                   p.wr_beat_payload.last.read() == c.wr_beat_payload.last.read();
        case L2::kIndexWrResp:
            return p.wr_resp_payload.resp.read() == c.wr_resp_payload.resp.read() &&
                   p.wr_resp_payload.corrupt.read() == c.wr_resp_payload.corrupt.read() &&
                   p.wr_resp_payload.id.read() == c.wr_resp_payload.id.read();
        default:
            return false;
        }
    }

    /// 背压保持断言：上一拍 valid && !ready 的流本拍必须 valid 保持且 payload 逐字段不变。
    void assert_hold_stable(const MemMappedSlaveLeafBase::LastBeat& prev,
                            const MemMappedSlaveLeafBase::LastBeat& cur, const char* who,
                            unsigned beat_no, DiffStats& st) {
        using L2 = MemMappedSlaveLeafBase;
        for (unsigned i = 0; i < L2::kFlowCount; ++i) {
            if (!(prev.valid[i] && !prev.ready[i])) {
                continue;
            }
            ++st.hold_checks;
            if (!cur.valid[i] || !flow_payload_equal(prev, cur, i)) {
                FAIL(std::string(who) + " beat " + std::to_string(beat_no) + ": flow " +
                     std::to_string(i) + " valid&&!ready hold violated (valid " +
                     std::to_string(prev.valid[i]) + "->" + std::to_string(cur.valid[i]) + ")");
            }
        }
    }

    /// 逐拍比对 5 流 valid/ready/fire + valid 拍的 OUT payload。
    bool compare_beats(const MemMappedSlaveLeafBase::LastBeat& a,
                       const MemMappedSlaveLeafBase::LastBeat& b, std::string* why) {
        using L2 = MemMappedSlaveLeafBase;
        for (unsigned i = 0; i < L2::kFlowCount; ++i) {
            if (a.valid[i] != b.valid[i] || a.ready[i] != b.ready[i] || a.fire[i] != b.fire[i]) {
                if (why) {
                    *why = "flow " + std::to_string(i) +
                           " valid/ready/fire mismatch a=" + std::to_string(a.valid[i]) + "/" +
                           std::to_string(a.ready[i]) + "/" + std::to_string(a.fire[i]) +
                           " b=" + std::to_string(b.valid[i]) + "/" + std::to_string(b.ready[i]) +
                           "/" + std::to_string(b.fire[i]);
                }
                return false;
            }
        }
        if (a.valid[L2::kIndexRdBeat]) {
            if (a.rd_beat_payload.data.read() != b.rd_beat_payload.data.read() ||
                a.rd_beat_payload.resp.read() != b.rd_beat_payload.resp.read() ||
                a.rd_beat_payload.corrupt.read() != b.rd_beat_payload.corrupt.read() ||
                a.rd_beat_payload.id.read() != b.rd_beat_payload.id.read() ||
                a.rd_beat_payload.last.read() != b.rd_beat_payload.last.read()) {
                if (why) {
                    *why = "rd_beat payload mismatch: data " +
                           std::to_string(a.rd_beat_payload.data.read()) + "/" +
                           std::to_string(b.rd_beat_payload.data.read()) + " resp " +
                           std::to_string(a.rd_beat_payload.resp.read()) + "/" +
                           std::to_string(b.rd_beat_payload.resp.read()) + " id " +
                           std::to_string(a.rd_beat_payload.id.read()) + "/" +
                           std::to_string(b.rd_beat_payload.id.read()) + " last " +
                           std::to_string(a.rd_beat_payload.last.read()) + "/" +
                           std::to_string(b.rd_beat_payload.last.read()) + " corrupt " +
                           std::to_string(a.rd_beat_payload.corrupt.read()) + "/" +
                           std::to_string(b.rd_beat_payload.corrupt.read());
                }
                return false;
            }
        }
        if (a.valid[L2::kIndexWrResp]) {
            if (a.wr_resp_payload.resp.read() != b.wr_resp_payload.resp.read() ||
                a.wr_resp_payload.corrupt.read() != b.wr_resp_payload.corrupt.read() ||
                a.wr_resp_payload.id.read() != b.wr_resp_payload.id.read()) {
                if (why) {
                    *why = "wr_resp payload mismatch";
                }
                return false;
            }
        }
        return true;
    }

    void pair_step(MemMappedRamLeaf& a, MemMappedRamLeaf& b, bool out_ready, DiffStats& st) {
        using L2 = MemMappedSlaveLeafBase;
        a.rd_beat_slot().ready = out_ready;
        a.wr_resp_slot().ready = out_ready;
        b.rd_beat_slot().ready = out_ready;
        b.wr_resp_slot().ready = out_ready;
        a.tick();
        b.tick();

        if (st.have_prev_a) {
            assert_hold_stable(st.prev_a, a.last_beat(), "behavioral", st.beats, st);
        }
        if (st.have_prev_b) {
            assert_hold_stable(st.prev_b, b.last_beat(), "cpphdl", st.beats, st);
        }

        std::string why;
        if (!compare_beats(a.last_beat(), b.last_beat(), &why)) {
            const auto& rp = a.rd_req_slot().payload;
            const auto& wa = a.wr_addr_slot().payload;
            const auto& wb = a.wr_beat_slot().payload;
            FAIL("beat " + std::to_string(st.beats) + ": " + why + " | rd_req v=" +
                 std::to_string(a.rd_req_slot().valid) + " a=" + std::to_string(rp.addr.read()) +
                 " op=" + std::to_string(rp.opcode.read()) +
                 " sz=" + std::to_string(rp.size.read()) + " len=" + std::to_string(rp.len.read()) +
                 " bu=" + std::to_string(rp.burst.read()) + " id=" + std::to_string(rp.id.read()) +
                 " | wr_addr v=" + std::to_string(a.wr_addr_slot().valid) + " a=" +
                 std::to_string(wa.addr.read()) + " op=" + std::to_string(wa.opcode.read()) +
                 " | wr_beat v=" + std::to_string(a.wr_beat_slot().valid) +
                 " last=" + std::to_string(wb.last.read()));
        }

        const auto& beat = a.last_beat();
        ++st.beats;

        // 覆盖计数（按拍）
        const auto rd_t = tlm_unit::mem_mapped::detail::truncate(a.rd_req_slot().payload);
        const auto wr_t = tlm_unit::mem_mapped::detail::truncate(a.wr_addr_slot().payload);
        if (beat.fire[L2::kIndexRdReq]) {
            if (tlm_unit::mem_mapped::detail::rd_legal(rd_t)) {
                ++st.legal_rd;
            } else if (rd_t.len == 0u) {
                ++st.bad_rd_len0;
            } else {
                ++st.bad_rd_lenN;
            }
        }
        if (beat.fire[L2::kIndexWrAddr]) {
            if (tlm_unit::mem_mapped::detail::wr_legal(wr_t)) {
                ++st.legal_wr;
            } else {
                ++st.bad_addr_drain;
            }
        }
        if (beat.fire[L2::kIndexWrBeat] && a.wr_beat_slot().payload.last.read() == 0u) {
            ++st.bad_last_drain;
        }
        if ((beat.valid[L2::kIndexRdBeat] && !beat.ready[L2::kIndexRdBeat]) ||
            (beat.valid[L2::kIndexWrResp] && !beat.ready[L2::kIndexWrResp])) {
            ++st.backpressure;
        }
        if (a.rd_req_slot().valid && a.wr_addr_slot().valid && beat.fire[L2::kIndexRdReq]) {
            ++st.rd_priority;
        }

        // 清已 fire 的 IN valid（两个月叶各按自己的 fire）
        for (MemMappedRamLeaf* l : {&a, &b}) {
            const auto& lb = l->last_beat();
            if (lb.fire[L2::kIndexRdReq]) {
                l->rd_req_slot().valid = false;
            }
            if (lb.fire[L2::kIndexWrAddr]) {
                l->wr_addr_slot().valid = false;
            }
            if (lb.fire[L2::kIndexWrBeat]) {
                l->wr_beat_slot().valid = false;
            }
        }
        st.prev_a = a.last_beat();
        st.prev_b = b.last_beat();
        st.have_prev_a = true;
        st.have_prev_b = true;
    }

    void pair_drive_rd_req(MemMappedRamLeaf& a, MemMappedRamLeaf& b, uint32_t addr, uint32_t opcode,
                           uint32_t size, uint32_t len, uint32_t burst, uint32_t id) {
        for (MemMappedRamLeaf* l : {&a, &b}) {
            auto& s = l->rd_req_slot();
            s.payload.addr.write(addr);
            s.payload.opcode.write(opcode);
            s.payload.size.write(size);
            s.payload.len.write(len);
            s.payload.burst.write(burst);
            s.payload.id.write(id);
            s.valid = true;
        }
    }

    void pair_drive_wr_addr(MemMappedRamLeaf& a, MemMappedRamLeaf& b, uint32_t addr,
                            uint32_t opcode, uint32_t size, uint32_t len, uint32_t burst,
                            uint32_t id) {
        for (MemMappedRamLeaf* l : {&a, &b}) {
            auto& s = l->wr_addr_slot();
            s.payload.addr.write(addr);
            s.payload.opcode.write(opcode);
            s.payload.size.write(size);
            s.payload.len.write(len);
            s.payload.burst.write(burst);
            s.payload.id.write(id);
            s.valid = true;
        }
    }

    void pair_drive_wr_beat(MemMappedRamLeaf& a, MemMappedRamLeaf& b, uint32_t data, uint32_t wstrb,
                            bool last) {
        for (MemMappedRamLeaf* l : {&a, &b}) {
            auto& s = l->wr_beat_slot();
            s.payload.data.write(data);
            s.payload.wstrb.write(wstrb);
            s.payload.last.write(last ? 1u : 0u);
            s.valid = true;
        }
    }

    bool slots_clean(MemMappedRamLeaf& l) {
        return !l.rd_req_slot().valid && !l.rd_beat_slot().valid && !l.wr_addr_slot().valid &&
               !l.wr_beat_slot().valid && !l.wr_resp_slot().valid;
    }

    /// 排空到双方 Idle 且全槽 valid=0（若在排空态则补一个 last=1 写拍结束）。
    void pair_drain(MemMappedRamLeaf& a, MemMappedRamLeaf& b, DiffStats& st) {
        using L2 = MemMappedSlaveLeafBase;
        for (unsigned i = 0; i < 10000; ++i) {
            // Idle 且 wr_beat 不 ready：环境撤回遗留的 wr_beat valid（无事务可接收）
            // ⚠ 这是排空边界的受控撤回（非上游保持路径）⇒ 清空跨拍保持基线，避免下一拍误判。
            if (a.rd_req_slot().ready && !a.wr_beat_slot().ready && a.wr_beat_slot().valid &&
                b.wr_beat_slot().valid) {
                a.wr_beat_slot().valid = false;
                b.wr_beat_slot().valid = false;
                st.have_prev_a = false;
                st.have_prev_b = false;
            }
            // 排空态（wr_beat_ready=1 且当前无 wr_beat valid）⇒ 补 last=1 结束
            if (a.wr_beat_slot().ready && !a.wr_beat_slot().valid && b.wr_beat_slot().ready &&
                !b.wr_beat_slot().valid) {
                pair_drive_wr_beat(a, b, 0u, 0u, true);
            }
            pair_step(a, b, true, st);
            const auto& bt = a.last_beat();
            // 该拍拍前快照 = Idle 且无输入：两请求 ready=1、wr_beat_ready=0、无任何 valid
            const bool idle_beat = bt.ready[L2::kIndexRdReq] && bt.ready[L2::kIndexWrAddr] &&
                                   !bt.ready[L2::kIndexWrBeat] && !bt.valid[L2::kIndexRdReq] &&
                                   !bt.valid[L2::kIndexWrAddr] && !bt.valid[L2::kIndexWrBeat] &&
                                   !bt.valid[L2::kIndexRdBeat] && !bt.valid[L2::kIndexWrResp] &&
                                   !bt.fire[L2::kIndexRdReq] && !bt.fire[L2::kIndexWrAddr] &&
                                   !bt.fire[L2::kIndexWrBeat] && !bt.fire[L2::kIndexRdBeat] &&
                                   !bt.fire[L2::kIndexWrResp];
            if (idle_beat && slots_clean(a) && slots_clean(b) && a.rd_req_slot().ready &&
                b.rd_req_slot().ready) {
                return;
            }
        }
        FAIL("pair_drain: did not reach Idle within 10000 beats | a rq.v=" +
             std::to_string(a.rd_req_slot().valid) +
             " wr.v=" + std::to_string(a.wr_addr_slot().valid) +
             " wb.v=" + std::to_string(a.wr_beat_slot().valid) +
             " wb.ready=" + std::to_string(a.wr_beat_slot().ready) +
             " rb.v=" + std::to_string(a.rd_beat_slot().valid) +
             " rs.v=" + std::to_string(a.wr_resp_slot().valid) +
             " rq.ready=" + std::to_string(a.rd_req_slot().ready) +
             " | b rq.ready=" + std::to_string(b.rd_req_slot().ready) +
             " rb.valid=" + std::to_string(b.rd_beat_slot().valid));
    }

    uint32_t blackbox_read_word(MemMappedRamLeaf& leaf, uint32_t addr, uint32_t id) {
        using L2 = MemMappedSlaveLeafBase;
        leaf.rd_beat_slot().ready = true;
        leaf.wr_resp_slot().ready = true;
        auto& s = leaf.rd_req_slot();
        s.payload.addr.write(addr);
        s.payload.opcode.write(kOpGet);
        s.payload.size.write(kSize4B);
        s.payload.len.write(0u);
        s.payload.burst.write(kBurstIncr);
        s.payload.id.write(id);
        s.valid = true;
        leaf.tick(); // 接受读
        if (!leaf.last_beat().fire[L2::kIndexRdReq]) {
            FAIL("blackbox_read_word: rd_req not accepted at addr " + std::to_string(addr));
        }
        s.valid = false;
        leaf.tick(); // 响应拍
        if (!leaf.last_beat().valid[L2::kIndexRdBeat] ||
            leaf.last_beat().rd_beat_payload.resp.read() != 0u) {
            FAIL("blackbox_read_word: expected Okay rd_beat at addr " + std::to_string(addr));
        }
        const uint32_t data = static_cast<uint32_t>(leaf.last_beat().rd_beat_payload.data.read());
        leaf.tick(); // 消费响应回 Idle
        return data;
    }

} // namespace
#endif

TEST_CASE("V26-12: 双 backend 逐拍差分 + 黑盒 RAM 等价 + 覆盖计数 + 负控",
          "[stream_bundle][mem_mapped][ac8]") {
    using namespace tlm_unit::mem_mapped;
#if !defined(CPPTLM_WITH_MEM_MAPPED_CPPHDL_BRIDGE)
    SUCCEED("OFF 构建：cpphdl 未编入，差分用例走 OFF 分支（behavioral 全绿由其余用例覆盖）");
#else
    WHEN("ON 构建：behavioral vs cpphdl 逐拍差分 + 排空后黑盒扫读") {
        EventQueue eq;
        MemMappedRamLeaf behavioral("beh", &eq);
        MemMappedRamLeaf cpphdl_leaf("cp", &eq);
        REQUIRE_NOTHROW(behavioral.set_config(json{{"backend", "behavioral"}}));
        REQUIRE_NOTHROW(cpphdl_leaf.set_config(json{{"backend", "cpphdl"}}));

        DiffStats st;

        // ---- 对拍器负控（不依赖后端）----
        {
            auto b = behavioral.last_beat();
            b.valid[MemMappedSlaveLeafBase::kIndexRdBeat] =
                !b.valid[MemMappedSlaveLeafBase::kIndexRdBeat];
            REQUIRE_FALSE(compare_beats(behavioral.last_beat(), b, nullptr));
            auto c = behavioral.last_beat();
            c.fire[MemMappedSlaveLeafBase::kIndexRdReq] =
                !c.fire[MemMappedSlaveLeafBase::kIndexRdReq];
            REQUIRE_FALSE(compare_beats(behavioral.last_beat(), c, nullptr));
            auto d = behavioral.last_beat();
            d.valid[MemMappedSlaveLeafBase::kIndexRdBeat] = true;
            d.ready[MemMappedSlaveLeafBase::kIndexRdBeat] = true;
            d.rd_beat_payload.data.write(0xDEADBEEFu);
            auto e = d;
            e.rd_beat_payload.data.write(0x12345678u);
            REQUIRE_FALSE(compare_beats(d, e, nullptr));
        }

        // ---- 段末黑盒扫读：排空到 Idle 后合法 rd_req 扫读全部 256 字逐字比对 ----
        auto sweep_blackbox = [&](const char* tag) {
            pair_drain(behavioral, cpphdl_leaf, st);
            for (uint32_t i = 0; i < kWords; ++i) {
                const uint32_t addr = i * 4u;
                const uint32_t a = blackbox_read_word(behavioral, addr, i & 0xFu);
                const uint32_t b = blackbox_read_word(cpphdl_leaf, addr, i & 0xFu);
                if (a != b) {
                    FAIL(std::string(tag) + ": blackbox sweep mismatch at word " +
                         std::to_string(i));
                }
            }
            // 直接驱动叶子叶口的 blackbox 读不经过 pair_step，清空跨拍保持基线
            st.have_prev_a = false;
            st.have_prev_b = false;
        };

        // ---- 固定种子 {1,2,3} 的随机激励（每阻力每拍 PRNG 消耗次数固定）----
        for (uint32_t seed : {1u, 2u, 3u}) {
            std::mt19937_64 rng(seed);
            for (unsigned cycle = 0; cycle < 2000; ++cycle) {
                // 无论分支一律消耗固定次数（每实例等价）
                const uint32_t r_ready = static_cast<uint32_t>(rng());
                const uint32_t r_rd = static_cast<uint32_t>(rng());
                const uint32_t r_wr = static_cast<uint32_t>(rng());
                const uint32_t r_wb = static_cast<uint32_t>(rng());
                const uint32_t r_kind_rd = static_cast<uint32_t>(rng());
                const uint32_t r_kind_wr = static_cast<uint32_t>(rng());
                const uint32_t r_addr = static_cast<uint32_t>(rng());
                const uint32_t r_data = static_cast<uint32_t>(rng());
                const uint32_t r_id = static_cast<uint32_t>(rng());
                const uint32_t r_len = static_cast<uint32_t>(rng());
                const uint32_t r_strb = static_cast<uint32_t>(rng());

                const bool out_ready = (r_ready % 5u) != 0u;

                if (!behavioral.rd_req_slot().valid && !cpphdl_leaf.rd_req_slot().valid &&
                    (r_rd % 3u) == 0u) {
                    const uint32_t addr = (r_addr & 0xFFu) << 2; // 0..1020 对齐
                    const uint32_t id = r_id & 0xFu;
                    switch (r_kind_rd % 11u) {
                    case 0:
                    case 1:
                    case 2:
                    case 3: // 合法读
                        pair_drive_rd_req(behavioral, cpphdl_leaf, addr, kOpGet, kSize4B, 0u,
                                          kBurstIncr, id);
                        break;
                    case 4: // 窗口外
                        pair_drive_rd_req(behavioral, cpphdl_leaf, 0x400u + addr, kOpGet, kSize4B,
                                          0u, kBurstIncr, id);
                        break;
                    case 5: // 非对齐
                        pair_drive_rd_req(behavioral, cpphdl_leaf, addr + 2u, kOpGet, kSize4B, 0u,
                                          kBurstIncr, id);
                        break;
                    case 6: // 写 opcode 冒充读
                        pair_drive_rd_req(behavioral, cpphdl_leaf, addr, kOpPutFull, kSize4B, 0u,
                                          kBurstIncr, id);
                        break;
                    case 7: // 坏 size
                        pair_drive_rd_req(behavioral, cpphdl_leaf, addr, kOpGet, 3u, 0u, kBurstIncr,
                                          id);
                        break;
                    case 8: // 坏 burst
                        pair_drive_rd_req(behavioral, cpphdl_leaf, addr, kOpGet, kSize4B, 0u,
                                          1u /*Fixed*/, id);
                        break;
                    case 9: // 非法且 len>0
                        pair_drive_rd_req(behavioral, cpphdl_leaf, addr, kOpGet, 3u,
                                          (r_len % 3u) + 1u, kBurstIncr, id);
                        break;
                    default: { // 位宽截断请求（高位置位 ⇒ 截断后为合法读）
                        for (MemMappedRamLeaf* l : {&behavioral, &cpphdl_leaf}) {
                            auto& s = l->rd_req_slot();
                            s.payload.addr.write(0x100000000ULL + addr); // → addr
                            s.payload.opcode.write(0x10u);               // → Get
                            s.payload.size.write(0xAu);                  // → 2
                            s.payload.len.write(0x100u);                 // → 0
                            s.payload.burst.write(4u);                   // → Incr
                            s.payload.id.write(0x1Fu);                   // → 0xF
                            s.valid = true;
                        }
                        ++st.trunc_req;
                        break;
                    }
                    }
                }

                if (!behavioral.wr_addr_slot().valid && !cpphdl_leaf.wr_addr_slot().valid &&
                    (r_wr % 4u) == 0u) {
                    const uint32_t addr = (r_addr & 0xFFu) << 2;
                    const uint32_t id = r_id & 0xFu;
                    const uint32_t op = (r_kind_wr & 1u) ? kOpPutFull : kOpPutPartial;
                    switch ((r_kind_wr >> 1) % 8u) {
                    case 0:
                    case 1:
                    case 2:
                    case 3: // 合法写地址
                        pair_drive_wr_addr(behavioral, cpphdl_leaf, addr, op, kSize4B, 0u,
                                           kBurstIncr, id);
                        break;
                    case 4: // 窗口外
                        pair_drive_wr_addr(behavioral, cpphdl_leaf, 0x400u + addr, op, kSize4B, 0u,
                                           kBurstIncr, id);
                        break;
                    case 5: // 非对齐
                        pair_drive_wr_addr(behavioral, cpphdl_leaf, addr + 1u, op, kSize4B, 0u,
                                           kBurstIncr, id);
                        break;
                    case 6: // Get 冒充写
                        pair_drive_wr_addr(behavioral, cpphdl_leaf, addr, kOpGet, kSize4B, 0u,
                                           kBurstIncr, id);
                        break;
                    default: // 坏 size
                        pair_drive_wr_addr(behavioral, cpphdl_leaf, addr, op, kSize4B + 1u, 0u,
                                           kBurstIncr, id);
                        break;
                    }
                }

                if (!behavioral.wr_beat_slot().valid && !cpphdl_leaf.wr_beat_slot().valid &&
                    (r_wb % 2u) == 0u) {
                    const bool last = (r_len % 4u) != 0u; // 偶发 last=0（bad last / 排空）
                    pair_drive_wr_beat(behavioral, cpphdl_leaf, r_data, r_strb & 0xFu, last);
                }

                pair_step(behavioral, cpphdl_leaf, out_ready, st);
            }

            // 每 seed 一段：先排空并做 256 字黑盒回读，再验非 Idle 复位，复位后再回读一次
            sweep_blackbox("post-random-segment");
            pair_drive_rd_req(behavioral, cpphdl_leaf, 0u, kOpGet, kSize4B, 0u, kBurstIncr, 0x3u);
            pair_step(behavioral, cpphdl_leaf, true, st);
            REQUIRE(behavioral.last_beat().fire[MemMappedSlaveLeafBase::kIndexRdReq]);
            behavioral.reset();
            cpphdl_leaf.reset();
            st.have_prev_a = false;
            st.have_prev_b = false;
            using L2 = MemMappedSlaveLeafBase;
            REQUIRE(behavioral.last_beat().valid[L2::kIndexRdBeat] == false);
            for (unsigned i = 0; i < L2::kFlowCount; ++i) {
                REQUIRE(behavioral.last_beat().fire[i] == false);
            }
            ++st.nonidle_reset;
            sweep_blackbox("post-reset");
        }

        // ---- 确定性段：非法写 / bad last / 部分 wstrb 之后各回读 256 字 ----
        {
            // 非法写（窗口外）排空 → SlaveErr
            pair_drive_wr_addr(behavioral, cpphdl_leaf, 0x400u, kOpPutFull, kSize4B, 0u, kBurstIncr,
                               0x5u);
            pair_drive_wr_beat(behavioral, cpphdl_leaf, 0xDEADBEEFu, 0xFu, true);
            pair_step(behavioral, cpphdl_leaf, true, st);
            pair_step(behavioral, cpphdl_leaf, true, st);
            pair_step(behavioral, cpphdl_leaf, true, st);
            sweep_blackbox("post-illegal-write");
        }
        {
            // 合法 wr_addr 首拍 last=0 ⇒ 不提交并转 WrErrDrain → SlaveErr
            pair_drive_wr_addr(behavioral, cpphdl_leaf, 0x3FCu, kOpPutFull, kSize4B, 0u, kBurstIncr,
                               0x6u);
            pair_drive_wr_beat(behavioral, cpphdl_leaf, 0xFFFFFFFFu, 0xFu, false);
            pair_step(behavioral, cpphdl_leaf, true, st);
            pair_step(behavioral, cpphdl_leaf, true, st);
            pair_drive_wr_beat(behavioral, cpphdl_leaf, 0u, 0u, true);
            pair_step(behavioral, cpphdl_leaf, true, st);
            pair_step(behavioral, cpphdl_leaf, true, st);
            sweep_blackbox("post-bad-last");
        }
        {
            // 部分 wstrb 合法写后回读
            pair_drive_wr_addr(behavioral, cpphdl_leaf, 0x40u, kOpPutPartial, kSize4B, 0u,
                               kBurstIncr, 0x7u);
            pair_drive_wr_beat(behavioral, cpphdl_leaf, 0x11223344u, 0x5u, true);
            pair_step(behavioral, cpphdl_leaf, true, st);
            pair_step(behavioral, cpphdl_leaf, true, st);
            pair_step(behavioral, cpphdl_leaf, true, st);
            sweep_blackbox("post-partial-wstrb");
        }

        // ---- 覆盖计数：每类 >= 2 ----
        REQUIRE(st.beats > 0u);
        REQUIRE(st.legal_rd >= 2u);
        REQUIRE(st.legal_wr >= 2u);
        REQUIRE(st.bad_rd_len0 >= 2u);
        REQUIRE(st.bad_rd_lenN >= 2u);
        REQUIRE(st.bad_addr_drain >= 2u);
        REQUIRE(st.bad_last_drain >= 2u);
        REQUIRE(st.backpressure >= 2u);
        REQUIRE(st.rd_priority >= 2u);
        REQUIRE(st.trunc_req >= 2u);
        REQUIRE(st.nonidle_reset >= 2u);
        REQUIRE(st.hold_checks >= 2u);
    }
#endif
}

// ---------------------------------------------------------------- Task 16：JSON 装配 +
// --list-types

namespace {
    /// 测试 TU 内的注册守卫（RAII）：退出作用域即注销，不污染全局注册表。
    struct ObjectTypeGuard {
        ObjectTypeGuard() {
            ModuleFactory::registerObject<tlm_unit::mem_mapped::MemMappedRamLeaf>(
                "MemMappedRamLeaf");
        }
        ~ObjectTypeGuard() {
            ModuleFactory::unregisterObject("MemMappedRamLeaf");
        }
    };
} // namespace

TEST_CASE("V26-3/AC-9a: 测试 TU 内 JSON 装配（无端口、无 PortManager）",
          "[stream_bundle][mem_mapped][ac3]") {
    using tlm_unit::mem_mapped::MemMappedRamLeaf;
    ObjectTypeGuard guard;

    EventQueue eq; // 栈顺序：EventQueue → ModuleFactory
    ModuleFactory mf(&eq);
    nlohmann::json cfg = nlohmann::json::object();
    cfg["modules"] =
        nlohmann::json::array({nlohmann::json{{"name", "ram"}, {"type", "MemMappedRamLeaf"}}});
    cfg["connections"] = nlohmann::json::array();

    REQUIRE(mf.instantiateAll(cfg));
    auto* leaf = mf.getInstance<MemMappedRamLeaf>("ram");
    REQUIRE(leaf != nullptr);
    REQUIRE(leaf->hasPortManager() == false); // 未注册 adapter ⇒ 不建端口
    REQUIRE(leaf->num_ports() == 1u);
    REQUIRE_NOTHROW(leaf->set_stream_adapter(nullptr));
}

namespace {

    using tlm_unit::mem_mapped::MemMappedRamLeaf;
    using tlm_unit::mem_mapped::MemMappedSlaveLeafBase;

    uint32_t leaf_read_word(MemMappedRamLeaf& leaf, uint32_t addr, uint32_t id = 0u) {
        using L2 = MemMappedSlaveLeafBase;
        leaf.rd_beat_slot().ready = true;
        leaf.wr_resp_slot().ready = true;
        auto& s = leaf.rd_req_slot();
        s.payload.addr.write(addr);
        s.payload.opcode.write(kOpGet);
        s.payload.size.write(kSize4B);
        s.payload.len.write(0u);
        s.payload.burst.write(kBurstIncr);
        s.payload.id.write(id);
        s.valid = true;
        leaf.tick();
        if (!leaf.last_beat().fire[L2::kIndexRdReq]) {
            throw std::logic_error("leaf_read_word: rd_req not accepted");
        }
        s.valid = false;
        leaf.tick();
        if (!leaf.last_beat().valid[L2::kIndexRdBeat]) {
            throw std::logic_error("leaf_read_word: no rd_beat");
        }
        const uint32_t data = static_cast<uint32_t>(leaf.last_beat().rd_beat_payload.data.read());
        leaf.tick();
        return data;
    }

    void leaf_write_word(MemMappedRamLeaf& leaf, uint32_t addr, uint32_t data,
                         uint32_t wstrb = 0xFu) {
        using L2 = MemMappedSlaveLeafBase;
        leaf.rd_beat_slot().ready = true;
        leaf.wr_resp_slot().ready = true;
        auto& wa = leaf.wr_addr_slot();
        wa.payload.addr.write(addr);
        wa.payload.opcode.write(kOpPutFull);
        wa.payload.size.write(kSize4B);
        wa.payload.len.write(0u);
        wa.payload.burst.write(kBurstIncr);
        wa.payload.id.write(0u);
        wa.valid = true;
        auto& wb = leaf.wr_beat_slot();
        wb.payload.data.write(data);
        wb.payload.wstrb.write(wstrb);
        wb.payload.last.write(1u);
        wb.valid = true;
        leaf.tick();
        if (!leaf.last_beat().fire[L2::kIndexWrAddr]) {
            throw std::logic_error("leaf_write_word: wr_addr not accepted");
        }
        wa.valid = false;
        leaf.tick();
        if (!leaf.last_beat().fire[L2::kIndexWrBeat]) {
            throw std::logic_error("leaf_write_word: wr_beat not accepted");
        }
        wb.valid = false;
        leaf.tick();
        if (!leaf.last_beat().valid[L2::kIndexWrResp]) {
            throw std::logic_error("leaf_write_word: no wr_resp");
        }
        leaf.tick();
    }

} // namespace

TEST_CASE("V26-4/AC-4: JSON 装配三路径 + 非零 RAM 幂等/复位/切 kind",
          "[stream_bundle][mem_mapped][ac4]") {
    using namespace tlm_unit::mem_mapped;
    ObjectTypeGuard guard;

    auto make_cfg = [](const nlohmann::json& module) {
        nlohmann::json cfg = nlohmann::json::object();
        cfg["modules"] = nlohmann::json::array({module});
        cfg["connections"] = nlohmann::json::array();
        return cfg;
    };
    auto mod_leaf = [](const nlohmann::json& extra = nlohmann::json::object()) {
        nlohmann::json m = nlohmann::json{{"name", "ram"}, {"type", "MemMappedRamLeaf"}};
        for (auto& [k, v] : extra.items()) {
            m[k] = v;
        }
        return m;
    };

    SECTION("JSON 无 params / params:{} / params behavioral 三路径成功") {
        for (const auto& module :
             {mod_leaf(), mod_leaf(nlohmann::json{{"params", nlohmann::json::object()}}),
              mod_leaf(nlohmann::json{{"params", nlohmann::json{{"backend", "behavioral"}}}})}) {
            EventQueue eq;
            ModuleFactory mf(&eq);
            INFO("module = " << module.dump());
            REQUIRE(mf.instantiateAll(make_cfg(module)));
            auto* leaf = mf.getInstance<MemMappedRamLeaf>("ram");
            REQUIRE(leaf != nullptr);
            REQUIRE_FALSE(leaf->hasPortManager());
            REQUIRE(leaf_read_word(*leaf, 0u) == 0u);
            // 已业务拍：同 kind 幂等（当前 kind 必为 behavioral；异 kind 应抛）
            REQUIRE_NOTHROW(leaf->set_config(nlohmann::json{{"backend", "behavioral"}}));
            if (has_backend("cpphdl")) {
                REQUIRE_THROWS_AS(leaf->set_config(nlohmann::json{{"backend", "cpphdl"}}),
                                  cpptlm::ParamValidationError);
            }
        }
    }
    SECTION("params 非 object（null/数组/标量）⇒ 装配失败且无实例") {
        for (const auto& bad : {nlohmann::json(nullptr), nlohmann::json::array({1}),
                                nlohmann::json(42), nlohmann::json(true)}) {
            EventQueue eq;
            ModuleFactory mf(&eq);
            nlohmann::json module =
                nlohmann::json{{"name", "ram"}, {"type", "MemMappedRamLeaf"}, {"params", bad}};
            REQUIRE_FALSE(mf.instantiateAll(make_cfg(module)));
            REQUIRE(mf.getInstance("ram") == nullptr);
        }
    }
    SECTION("JSON 选 cpphdl：OFF ⇒ 装配失败且无实例；ON ⇒ 成功") {
        EventQueue eq;
        ModuleFactory mf(&eq);
        const nlohmann::json module =
            nlohmann::json{{"name", "ram"},
                           {"type", "MemMappedRamLeaf"},
                           {"params", nlohmann::json{{"backend", "cpphdl"}}}};
        if (has_backend("cpphdl")) {
            REQUIRE(mf.instantiateAll(make_cfg(module)));
            auto* leaf = mf.getInstance<MemMappedRamLeaf>("ram");
            REQUIRE(leaf != nullptr);
            REQUIRE(leaf_read_word(*leaf, 0u) == 0u);
        } else {
            REQUIRE_FALSE(mf.instantiateAll(make_cfg(module)));
            REQUIRE(mf.getInstance("ram") == nullptr);
        }
    }
    SECTION("非零 RAM：同 kind 幂等保 RAM；do_reset 后异 kind 仍抛、同 kind 幂等") {
        EventQueue eq;
        ModuleFactory mf(&eq);
        REQUIRE(mf.instantiateAll(make_cfg(
            mod_leaf(nlohmann::json{{"params", nlohmann::json{{"backend", "behavioral"}}}}))));
        auto* leaf = mf.getInstance<MemMappedRamLeaf>("ram");
        REQUIRE(leaf != nullptr);
        leaf_write_word(*leaf, 8u, 0xAABBCCDDu);
        REQUIRE(leaf_read_word(*leaf, 8u) == 0xAABBCCDDu);
        REQUIRE_NOTHROW(leaf->set_config(nlohmann::json{{"backend", "behavioral"}}));
        REQUIRE_NOTHROW(leaf->set_config(nlohmann::json{{"backend", "behavioral"}}));
        REQUIRE(leaf_read_word(*leaf, 8u) == 0xAABBCCDDu); // RAM 保留
        if (has_backend("cpphdl")) {
            REQUIRE_THROWS_AS(leaf->set_config(nlohmann::json{{"backend", "cpphdl"}}),
                              cpptlm::ParamValidationError);
            REQUIRE(leaf_read_word(*leaf, 8u) == 0xAABBCCDDu); // 旧实例可继续跑
        }
        leaf->reset();
        REQUIRE(leaf_read_word(*leaf, 8u) == 0xAABBCCDDu); // 复位保 RAM
        REQUIRE_NOTHROW(leaf->set_config(nlohmann::json{{"backend", "behavioral"}}));
        if (has_backend("cpphdl")) {
            REQUIRE_THROWS_AS(leaf->set_config(nlohmann::json{{"backend", "cpphdl"}}),
                              cpptlm::ParamValidationError);
        }
    }
    SECTION("构造后未 tick 允许切 kind（ON）且 RAM 为零") {
        EventQueue eq;
        MemMappedRamLeaf leaf("ram", &eq);
        if (has_backend("cpphdl")) {
            REQUIRE_NOTHROW(leaf.set_config(nlohmann::json{{"backend", "cpphdl"}}));
            REQUIRE(leaf_read_word(leaf, 0u) == 0u); // 新 backend 的 RAM 为零
        } else {
            REQUIRE_THROWS_AS(leaf.set_config(nlohmann::json{{"backend", "cpphdl"}}),
                              cpptlm::ParamValidationError);
        }
    }
}

// ---------------------------------------------------------------- AC-5 / AC-6a 补强

TEST_CASE("V26-5/AC-6a: ready 状态方程 + 上游保持 + OUT 背压互斥",
          "[stream_bundle][mem_mapped][ac5][ac6a]") {
    using L2 = MemMappedSlaveLeafBase;
    EventQueue eq;

    SECTION("非 Idle 拍两请求 ready=0（Rd 响应被背压卡住期间）") {
        AttachedFixture af(eq);
        auto& fx = af.fx();
        auto& leaf = af.leaf();
        fx.drive_rd_req(0x0, kOpGet, kSize4B, 0, kBurstIncr, 0x1);
        fx.step(); // 接受读
        fx.set_out_ready(false);
        for (int i = 0; i < 3; ++i) {
            fx.step();
            REQUIRE(leaf.last_beat().ready[L2::kIndexRdReq] == false);
            REQUIRE(leaf.last_beat().ready[L2::kIndexWrAddr] == false);
            REQUIRE(leaf.last_beat().ready[L2::kIndexWrBeat] == false);
            REQUIRE(leaf.last_beat().valid[L2::kIndexRdBeat] == true);
        }
        fx.set_out_ready(true);
        fx.step();
        REQUIRE(leaf.last_beat().fire[L2::kIndexRdBeat] == true);
    }
    SECTION("Idle 同拍 wr_addr + wr_beat：wr_beat_ready=0、下一拍才被接受") {
        AttachedFixture af(eq);
        auto& fx = af.fx();
        auto& leaf = af.leaf();
        fx.drive_wr_addr(0x0, kOpPutFull, kSize4B, 0, kBurstIncr, 0x2);
        fx.drive_wr_beat(0xDEADBEEFu, 0xFu, true);
        fx.step(); // Idle 拍：仅收 wr_addr
        REQUIRE(leaf.last_beat().fire[L2::kIndexWrAddr] == true);
        REQUIRE(leaf.last_beat().ready[L2::kIndexWrBeat] == false);
        REQUIRE(leaf.last_beat().fire[L2::kIndexWrBeat] == false);
        REQUIRE(leaf.wr_beat_slot().valid == true); // 上游保持
        fx.step();                                  // WrBeat 拍：wr_beat 被接受
        REQUIRE(leaf.last_beat().fire[L2::kIndexWrBeat] == true);
    }
    SECTION("上游 IN ready=0 期间保持 valid+payload，恢复后恰好被接受一次") {
        AttachedFixture af(eq);
        auto& fx = af.fx();
        auto& leaf = af.leaf();
        fx.drive_rd_req(0x0, kOpGet, kSize4B, 0, kBurstIncr, 0x1);
        fx.drive_wr_addr(0x20, kOpPutFull, kSize4B, 0, kBurstIncr, 0x5);
        fx.step(); // 读优先：wr_addr ready=0，valid+payload 保持
        REQUIRE(leaf.last_beat().ready[L2::kIndexWrAddr] == false);
        REQUIRE(leaf.wr_addr_slot().valid == true);
        REQUIRE(leaf.wr_addr_slot().payload.addr.read() == 0x20u);
        REQUIRE(leaf.wr_addr_slot().payload.id.read() == 0x5u);
        fx.step(); // Rd 响应拍：仍 ready=0
        REQUIRE(leaf.last_beat().ready[L2::kIndexWrAddr] == false);
        REQUIRE(leaf.wr_addr_slot().valid == true);
        REQUIRE(leaf.wr_addr_slot().payload.addr.read() == 0x20u);
        fx.step(); // 回 Idle：wr_addr 被接受一次
        REQUIRE(leaf.last_beat().fire[L2::kIndexWrAddr] == true);
        fx.step(); // WrBeat 拍：不得重复接受
        REQUIRE(leaf.last_beat().fire[L2::kIndexWrAddr] == false);
    }
    SECTION("wr_resp 背压多拍稳定、恢复后只交付一次") {
        AttachedFixture af(eq);
        auto& fx = af.fx();
        auto& leaf = af.leaf();
        fx.drive_wr_addr(0x0, kOpPutFull, kSize4B, 0, kBurstIncr, 0x6);
        fx.drive_wr_beat(0x55AA55AAu, 0xFu, true);
        fx.step(); // 收 wr_addr
        fx.step(); // 收 wr_beat（提交）
        fx.set_out_ready(false);
        fx.step(); // WrResp 拍，背压
        const auto b1 = leaf.last_beat();
        REQUIRE(b1.valid[L2::kIndexWrResp] == true);
        REQUIRE(b1.fire[L2::kIndexWrResp] == false);
        REQUIRE(b1.wr_resp_payload.resp.read() == 0u);
        REQUIRE(b1.wr_resp_payload.id.read() == 0x6u);
        fx.step(); // 再压一拍：有效载荷稳定
        const auto b2 = leaf.last_beat();
        REQUIRE(b2.valid[L2::kIndexWrResp] == true);
        REQUIRE(b2.fire[L2::kIndexWrResp] == false);
        REQUIRE(b2.wr_resp_payload.resp.read() == b1.wr_resp_payload.resp.read());
        REQUIRE(b2.wr_resp_payload.id.read() == b1.wr_resp_payload.id.read());
        fx.set_out_ready(true);
        fx.step(); // 恰好交付一次
        REQUIRE(leaf.last_beat().fire[L2::kIndexWrResp] == true);
        fx.step(); // 回 Idle：valid=0
        REQUIRE(leaf.last_beat().valid[L2::kIndexWrResp] == false);
    }
    SECTION("任意拍 !(rd_beat.valid && wr_resp.valid)") {
        AttachedFixture af(eq);
        auto& fx = af.fx();
        auto& leaf = af.leaf();
        fx.drive_rd_req(0x0, kOpGet, kSize4B, 0, kBurstIncr, 0x1);
        fx.step();
        REQUIRE_FALSE((leaf.rd_beat_slot().valid && leaf.wr_resp_slot().valid));
        fx.set_out_ready(false);
        fx.step();
        REQUIRE_FALSE((leaf.rd_beat_slot().valid && leaf.wr_resp_slot().valid));
        fx.set_out_ready(true);
        fx.step();
        REQUIRE_FALSE((leaf.rd_beat_slot().valid && leaf.wr_resp_slot().valid));
        fx.step();
        REQUIRE_FALSE((leaf.rd_beat_slot().valid && leaf.wr_resp_slot().valid));
    }
}

// ---------------------------------------------------------------- AC-6b/6c/6d 补强

TEST_CASE("V26-7/AC-6b: 非法字段覆盖 + PutFull 部分 wstrb + wstrb=0",
          "[stream_bundle][mem_mapped][ac6b]") {
    EventQueue eq;

    SECTION("addr 0xFFFFFFFC / 坏 burst / 读用 PutFull / 读用 PutPartial / 写用 Get") {
        {
            AttachedFixture af(eq);
            af.fx().drive_rd_req(0xFFFFFFFCu, kOpGet, kSize4B, 0, kBurstIncr, 0x1);
            af.fx().step();
            af.fx().step();
            REQUIRE(af.leaf().rd_beat_slot().valid == true);
            REQUIRE(af.leaf().rd_beat_slot().payload.resp.read() == 2u); // SlaveErr
        }
        for (uint32_t burst : {1u, 2u}) {
            AttachedFixture af(eq);
            af.fx().drive_rd_req(0x0, kOpGet, kSize4B, 0, burst, 0x1);
            af.fx().step();
            af.fx().step();
            REQUIRE(af.leaf().rd_beat_slot().payload.resp.read() == 2u);
        }
        for (uint32_t op : {kOpPutFull, kOpPutPartial}) {
            AttachedFixture af(eq);
            af.fx().drive_rd_req(0x0, op, kSize4B, 0, kBurstIncr, 0x1);
            af.fx().step();
            af.fx().step();
            REQUIRE(af.leaf().rd_beat_slot().payload.resp.read() == 2u);
        }
        {
            AttachedFixture af(eq);
            af.fx().drive_wr_addr(0x0, kOpGet, kSize4B, 0, kBurstIncr, 0x4);
            af.fx().step(); // 收非法 wr_addr ⇒ WrErrDrain
            af.fx().drive_wr_beat(0x0, 0u, true);
            af.fx().step(); // 排空结束
            af.fx().step(); // WrErrResp
            REQUIRE(af.leaf().wr_resp_slot().valid == true);
            REQUIRE(af.leaf().wr_resp_slot().payload.resp.read() == 2u);
        }
    }
    SECTION("PutFull 配部分 wstrb 只写选中字节；wstrb=0 不改数据仍 Okay") {
        AttachedFixture af(eq);
        auto& fx = af.fx();
        auto& leaf = af.leaf();
        // 写 0xAABBCCDD（全字节）
        fx.drive_wr_addr(0x0, kOpPutFull, kSize4B, 0, kBurstIncr, 0x1);
        fx.drive_wr_beat(0xAABBCCDDu, 0xFu, true);
        fx.step();
        fx.step();
        fx.step(); // wr_resp
        REQUIRE(leaf.wr_resp_slot().payload.resp.read() == 0u);
        fx.step();
        // PutFull + wstrb=0x3 ⇒ 仅写字节 0/1
        fx.drive_wr_addr(0x0, kOpPutFull, kSize4B, 0, kBurstIncr, 0x1);
        fx.drive_wr_beat(0x11223344u, 0x3u, true);
        fx.step();
        fx.step();
        fx.step();
        REQUIRE(leaf.wr_resp_slot().payload.resp.read() == 0u);
        fx.step();
        // wstrb=0 ⇒ Okay 且不改数据
        fx.drive_wr_addr(0x0, kOpPutFull, kSize4B, 0, kBurstIncr, 0x1);
        fx.drive_wr_beat(0xFFFFFFFFu, 0x0u, true);
        fx.step();
        fx.step();
        fx.step();
        REQUIRE(leaf.wr_resp_slot().payload.resp.read() == 0u);
        fx.step();
        // 读回 0xAABB3344
        fx.drive_rd_req(0x0, kOpGet, kSize4B, 0, kBurstIncr, 0x9);
        fx.step();
        fx.step();
        REQUIRE(leaf.rd_beat_slot().valid == true);
        REQUIRE(leaf.rd_beat_slot().payload.data.read() == 0xAABB3344u);
    }
}

TEST_CASE("V26-8/AC-6c: 非法读各成因 len+1 拍 + len=255 背压不前进",
          "[stream_bundle][mem_mapped][ac6c]") {
    EventQueue eq;

    SECTION("窗口/对齐/opcode/size/len/burst 各成因 ⇒ SlaveErr + id 回显 + corrupt=0") {
        struct BadRd {
            uint32_t addr, op, size, len, burst;
        };
        const std::vector<BadRd> bads = {
            {0x400u, kOpGet, kSize4B, 0, kBurstIncr},  // 窗口外
            {0x2u, kOpGet, kSize4B, 0, kBurstIncr},    // 非对齐
            {0x0, kOpPutFull, kSize4B, 0, kBurstIncr}, // 坏 opcode
            {0x0, kOpGet, 3u, 0, kBurstIncr},          // 坏 size
            {0x0, kOpGet, kSize4B, 1u, kBurstIncr},    // 坏 len（2 拍）
            {0x0, kOpGet, kSize4B, 0, 1u},             // 坏 burst Fixed
            {0x0, kOpGet, kSize4B, 0, 2u},             // 坏 burst Wrap
        };
        for (const auto& b : bads) {
            AttachedFixture af(eq);
            auto& fx = af.fx();
            auto& leaf = af.leaf();
            fx.drive_rd_req(b.addr, b.op, b.size, b.len, b.burst, 0x2);
            fx.step(); // 接受
            const uint32_t beats = (b.len & 0xFFu) + 1u;
            for (uint32_t i = 0; i < beats; ++i) {
                fx.step();
                REQUIRE(leaf.rd_beat_slot().valid == true);
                REQUIRE(leaf.rd_beat_slot().payload.resp.read() == 2u);
                REQUIRE(leaf.rd_beat_slot().payload.data.read() == 0u);
                REQUIRE(leaf.rd_beat_slot().payload.corrupt.read() == 0u);
                REQUIRE(leaf.rd_beat_slot().payload.id.read() == 0x2u);
                REQUIRE(leaf.rd_beat_slot().payload.last.read() == (i + 1 == beats ? 1u : 0u));
            }
            fx.step();
            REQUIRE(leaf.rd_beat_slot().valid == false);
        }
    }
    SECTION("len=255 非法读恰好 256 拍，仅第 256 拍 last=1") {
        AttachedFixture af(eq);
        auto& fx = af.fx();
        auto& leaf = af.leaf();
        fx.drive_rd_req(0x0, kOpGet, 3u, 255u, kBurstIncr, 0x1);
        fx.step(); // 接受
        unsigned beats = 0, lasts = 0;
        for (int i = 0; i < 260; ++i) {
            fx.step();
            if (leaf.last_beat().valid[MemMappedSlaveLeafBase::kIndexRdBeat]) {
                ++beats;
                if (leaf.last_beat().rd_beat_payload.last.read() != 0u) {
                    ++lasts;
                }
            }
        }
        REQUIRE(beats == 256u);
        REQUIRE(lasts == 1u);
    }
    SECTION("len=255 穿插 rd_beat.ready=0 背压：总拍>256 且仅 1 个 last=1；卡住拍不前进") {
        AttachedFixture af(eq);
        auto& fx = af.fx();
        auto& leaf = af.leaf();
        fx.drive_rd_req(0x0, kOpGet, 3u, 255u, kBurstIncr, 0x1);
        fx.step(); // 接受
        unsigned fired = 0, lasts = 0, cycles = 0;
        for (unsigned i = 0; i < 2000; ++i) {
            fx.set_out_ready((i % 3u) != 1u); // 每 3 拍背压 1 拍
            fx.step();
            ++cycles;
            if (leaf.last_beat().valid[MemMappedSlaveLeafBase::kIndexRdBeat] &&
                leaf.last_beat().fire[MemMappedSlaveLeafBase::kIndexRdBeat]) {
                ++fired;
                if (leaf.last_beat().rd_beat_payload.last.read() != 0u) {
                    ++lasts;
                    break;
                }
            }
        }
        REQUIRE(fired == 256u);
        REQUIRE(lasts == 1u);
        REQUIRE(cycles > 256u);
        fx.set_out_ready(true);
        fx.step();
        REQUIRE(leaf.rd_beat_slot().valid == false);
    }
    SECTION("rd_beat.ready=0 时拍数不前进、恢复后不重拍") {
        AttachedFixture af(eq);
        auto& fx = af.fx();
        auto& leaf = af.leaf();
        fx.drive_rd_req(0x0, kOpGet, 3u, 2u, kBurstIncr, 0x1); // 3 拍
        fx.step();                                             // 接受
        fx.set_out_ready(false);
        fx.step();
        const auto held1 = leaf.last_beat().rd_beat_payload;
        REQUIRE(leaf.last_beat().valid[MemMappedSlaveLeafBase::kIndexRdBeat] == true);
        REQUIRE(leaf.last_beat().fire[MemMappedSlaveLeafBase::kIndexRdBeat] == false);
        fx.step();
        REQUIRE(held1.data.read() == leaf.last_beat().rd_beat_payload.data.read());
        REQUIRE(held1.last.read() == leaf.last_beat().rd_beat_payload.last.read());
        REQUIRE(leaf.last_beat().fire[MemMappedSlaveLeafBase::kIndexRdBeat] == false);
        fx.set_out_ready(true);
        unsigned fired = 0, lasts = 0;
        for (int i = 0; i < 10; ++i) {
            fx.step();
            if (leaf.last_beat().valid[MemMappedSlaveLeafBase::kIndexRdBeat] &&
                leaf.last_beat().fire[MemMappedSlaveLeafBase::kIndexRdBeat]) {
                ++fired;
                if (leaf.last_beat().rd_beat_payload.last.read() != 0u) {
                    ++lasts;
                }
            }
            if (fired == 3u && lasts == 1u) {
                break;
            }
        }
        REQUIRE(fired == 3u); // 不丢不重
        REQUIRE(lasts == 1u);
    }
}

TEST_CASE("V26-9/AC-6d: 非法写各成因 + 排空只由 last 决定 + 全窗零改动",
          "[stream_bundle][mem_mapped][ac6d]") {
    EventQueue eq;

    SECTION("窗口/对齐/opcode/size/len/burst 各成因 ⇒ WrErrDrain → SlaveErr") {
        struct BadWr {
            uint32_t addr, op, size, len, burst;
        };
        const std::vector<BadWr> bads = {
            {0x400u, kOpPutFull, kSize4B, 0, kBurstIncr},
            {0x1u, kOpPutFull, kSize4B, 0, kBurstIncr},
            {0x0, kOpGet, kSize4B, 0, kBurstIncr},
            {0x0, kOpPutFull, 3u, 0, kBurstIncr},
            {0x0, kOpPutFull, kSize4B, 1u, kBurstIncr},
            {0x0, kOpPutFull, kSize4B, 0, 1u},
            {0x0, kOpPutFull, kSize4B, 0, 2u},
        };
        for (const auto& b : bads) {
            AttachedFixture af(eq);
            auto& fx = af.fx();
            auto& leaf = af.leaf();
            fx.drive_wr_addr(b.addr, b.op, b.size, b.len, b.burst, 0x4);
            fx.drive_wr_beat(0xDEADBEEFu, 0xFu, true);
            fx.step(); // 接受 wr_addr（wr_beat 同拍 ready=0 不得被收）
            REQUIRE(leaf.last_beat().fire[MemMappedSlaveLeafBase::kIndexWrAddr] == true);
            REQUIRE(leaf.last_beat().fire[MemMappedSlaveLeafBase::kIndexWrBeat] == false);
            REQUIRE(leaf.wr_beat_slot().valid == true);
            fx.step(); // WrErrDrain：收 wr_beat(last=1)
            REQUIRE(leaf.last_beat().fire[MemMappedSlaveLeafBase::kIndexWrBeat] == true);
            fx.step(); // WrErrResp
            REQUIRE(leaf.wr_resp_slot().valid == true);
            REQUIRE(leaf.wr_resp_slot().payload.resp.read() == 2u);
            REQUIRE(leaf.wr_resp_slot().payload.id.read() == 0x4u);
            fx.step(); // Idle
            REQUIRE(leaf.wr_resp_slot().valid == false);
        }
    }
    SECTION("排空严格由 wr_beat.last 决定（len=3 也只发 1~2 拍 last=1 即结束）") {
        AttachedFixture af(eq);
        auto& fx = af.fx();
        auto& leaf = af.leaf();
        fx.drive_wr_addr(0x0, kOpPutFull, kSize4B, 3u /*非法 len*/, kBurstIncr, 0x1);
        fx.step(); // 接受非法 wr_addr ⇒ WrErrDrain
        fx.drive_wr_beat(0x11111111u, 0xFu, false);
        fx.step(); // 排空第 1 拍 last=0
        REQUIRE(leaf.last_beat().fire[MemMappedSlaveLeafBase::kIndexWrBeat] == true);
        REQUIRE(leaf.wr_resp_slot().valid == false);
        fx.step(); // 排空中：wr_beat_ready=1、wr_resp_valid=0
        REQUIRE(leaf.last_beat().ready[MemMappedSlaveLeafBase::kIndexWrBeat] == true);
        REQUIRE(leaf.last_beat().valid[MemMappedSlaveLeafBase::kIndexWrResp] == false);
        fx.drive_wr_beat(0x22222222u, 0xFu, true);
        fx.step(); // 第 2 拍 last=1 ⇒ 立即结束排空
        REQUIRE(leaf.last_beat().fire[MemMappedSlaveLeafBase::kIndexWrBeat] == true);
        fx.step(); // WrErrResp
        REQUIRE(leaf.wr_resp_slot().valid == true);
        REQUIRE(leaf.wr_resp_slot().payload.resp.read() == 2u);
        REQUIRE(leaf.wr_resp_slot().payload.id.read() == 0x1u);
    }
    SECTION("非法写/bad last 结束后全窗 256 字回读零改动") {
        AttachedFixture af(eq);
        auto& fx = af.fx();
        auto& leaf = af.leaf();
        // 非法写（窗口外）排空
        fx.drive_wr_addr(0x400u, kOpPutFull, kSize4B, 0, kBurstIncr, 0x1);
        fx.step();
        fx.drive_wr_beat(0xFFFFFFFFu, 0xFu, true);
        fx.step();
        fx.step();
        REQUIRE(leaf.wr_resp_slot().payload.resp.read() == 2u);
        fx.step();
        // 合法 wr_addr 首拍 last=0 ⇒ WrErrDrain → SlaveErr
        fx.drive_wr_addr(0x0, kOpPutFull, kSize4B, 0, kBurstIncr, 0x2);
        fx.drive_wr_beat(0xFFFFFFFFu, 0xFu, false);
        fx.step(); // 收 wr_addr
        fx.step(); // 收 wr_beat(last=0) ⇒ 不提交转排空
        REQUIRE(leaf.wr_resp_slot().valid == false);
        fx.drive_wr_beat(0x0, 0x0, true);
        fx.step(); // 排空结束
        fx.step(); // WrErrResp
        REQUIRE(leaf.wr_resp_slot().valid == true);
        REQUIRE(leaf.wr_resp_slot().payload.resp.read() == 2u);
        fx.step(); // Idle
        // 全窗 256 字回读必须全为 0
        for (uint32_t i = 0; i < tlm_unit::mem_mapped::kWords; ++i) {
            fx.drive_rd_req(i * 4u, kOpGet, kSize4B, 0, kBurstIncr, i & 0xFu);
            fx.step();
            fx.step();
            REQUIRE(leaf.rd_beat_slot().valid == true);
            REQUIRE(leaf.rd_beat_slot().payload.data.read() == 0u);
            fx.step();
        }
    }
}

// ---------------------------------------------------------------- AC-7 补强

TEST_CASE("V26-11/AC-7: 复位清快照/中途复位无旧响应/RAM 跨复位保留",
          "[stream_bundle][mem_mapped][ac7]") {
    using L2 = MemMappedSlaveLeafBase;
    EventQueue eq;

    SECTION("reset 后 last_beat 清零快照") {
        AttachedFixture af(eq);
        auto& leaf = af.leaf();
        af.fx().drive_rd_req(0x0, kOpGet, kSize4B, 0, kBurstIncr, 0x1);
        af.fx().step();
        REQUIRE(leaf.last_beat().fire[L2::kIndexRdReq] == true);
        leaf.reset();
        const auto b = leaf.last_beat();
        for (unsigned i = 0; i < L2::kFlowCount; ++i) {
            REQUIRE(b.valid[i] == false);
            REQUIRE(b.ready[i] == false);
            REQUIRE(b.fire[i] == false);
        }
        REQUIRE(b.rd_beat_payload.data.read() == 0u);
        REQUIRE(b.wr_resp_payload.id.read() == 0u);
    }
    SECTION("Rd 中途（rd_beat 被背压）复位：不再产生旧响应") {
        AttachedFixture af(eq);
        auto& fx = af.fx();
        auto& leaf = af.leaf();
        fx.drive_rd_req(0x0, kOpGet, kSize4B, 0, kBurstIncr, 0x1);
        fx.step(); // 接受
        fx.set_out_ready(false);
        fx.step(); // rd_beat valid=1 被卡住
        REQUIRE(leaf.rd_beat_slot().valid == true);
        leaf.reset();
        fx.set_out_ready(true);
        fx.step();
        REQUIRE(leaf.last_beat().ready[L2::kIndexRdReq] == true);
        REQUIRE(leaf.last_beat().valid[L2::kIndexRdBeat] == false);
        REQUIRE(leaf.last_beat().valid[L2::kIndexWrResp] == false);
    }
    SECTION("WrErrDrain 中途复位：清槽且不产生应答；RAM 跨复位保留") {
        AttachedFixture af(eq);
        auto& fx = af.fx();
        auto& leaf = af.leaf();
        // 写一个字建立非零 RAM
        leaf_write_word(leaf, 0x10u, 0xCAFEBABEu);
        REQUIRE(leaf_read_word(leaf, 0x10u) == 0xCAFEBABEu);
        // 进入 WrErrDrain 后复位
        fx.drive_wr_addr(0x400u, kOpPutFull, kSize4B, 0, kBurstIncr, 0x1);
        fx.step();                                   // 接受非法 wr_addr
        REQUIRE(leaf.wr_beat_slot().ready == false); // 拍前 ready 是 Idle 的
        leaf.reset();
        fx.set_out_ready(true);
        fx.step();
        REQUIRE(leaf.last_beat().ready[L2::kIndexRdReq] == true);
        REQUIRE(leaf.last_beat().ready[L2::kIndexWrBeat] == false);
        REQUIRE(leaf.last_beat().valid[L2::kIndexWrResp] == false);
        REQUIRE(leaf_read_word(leaf, 0x10u) == 0xCAFEBABEu); // RAM 保留
        // do_reset 幂等
        leaf.reset();
        leaf.reset();
        REQUIRE(leaf_read_word(leaf, 0x10u) == 0xCAFEBABEu);
    }
    SECTION("RdErr 中间拍与末拍前复位：清错误流且不再产生旧 SlaveErr 拍") {
        // 中间拍（len=3 ⇒ 4 个错误拍）：第 1 拍被背压卡住后复位
        {
            AttachedFixture af(eq);
            auto& fx = af.fx();
            auto& leaf = af.leaf();
            fx.drive_rd_req(0x0, kOpGet, 3u /*非法 size*/, 3u, kBurstIncr, 0x1);
            fx.step();
            REQUIRE(leaf.last_beat().fire[L2::kIndexRdReq] == true);
            fx.set_out_ready(false);
            fx.step(); // RdErr 第 1 拍 valid && !ready
            REQUIRE(leaf.rd_beat_slot().valid == true);
            REQUIRE(leaf.rd_beat_slot().payload.resp.read() == 2u);
            REQUIRE(leaf.last_beat().rd_beat_payload.last.read() == 0u);
            leaf.reset();
            fx.set_out_ready(true);
            for (int i = 0; i < 10; ++i) {
                fx.step();
                REQUIRE(leaf.last_beat().valid[L2::kIndexRdBeat] == false);
                REQUIRE(leaf.last_beat().valid[L2::kIndexWrResp] == false);
                for (unsigned f = 0; f < L2::kFlowCount; ++f) {
                    REQUIRE(leaf.last_beat().fire[f] == false);
                }
            }
        }
        // 末拍前（len=1 ⇒ 2 个错误拍）：第 1 拍 fire 后、生成 last=1 末拍前复位
        {
            AttachedFixture af(eq);
            auto& fx = af.fx();
            auto& leaf = af.leaf();
            fx.drive_rd_req(0x0, kOpGet, 3u /*非法 size*/, 1u, kBurstIncr, 0x2);
            fx.step();
            REQUIRE(leaf.last_beat().fire[L2::kIndexRdReq] == true);
            fx.step(); // RdErr 第 1 拍（last=0）fire
            REQUIRE(leaf.last_beat().valid[L2::kIndexRdBeat] == true);
            REQUIRE(leaf.last_beat().fire[L2::kIndexRdBeat] == true);
            REQUIRE(leaf.last_beat().rd_beat_payload.last.read() == 0u);
            leaf.reset();
            for (int i = 0; i < 10; ++i) {
                fx.step();
                REQUIRE(leaf.last_beat().valid[L2::kIndexRdBeat] == false);
                REQUIRE(leaf.last_beat().fire[L2::kIndexRdBeat] == false);
            }
        }
    }
    SECTION("WrBeat 等 beat 中途复位：清待收 beat 且不写 RAM") {
        AttachedFixture af(eq);
        auto& fx = af.fx();
        auto& leaf = af.leaf();
        leaf_write_word(leaf, 0x20u, 0x11223344u);
        REQUIRE(leaf_read_word(leaf, 0x20u) == 0x11223344u);
        fx.drive_wr_addr(0x20u, kOpPutFull, kSize4B, 0u, kBurstIncr, 0x3);
        fx.step(); // 接受 wr_addr ⇒ 进入 WrBeat
        REQUIRE(leaf.last_beat().fire[L2::kIndexWrAddr] == true);
        fx.step(); // WrBeat 等 beat（无 wr_beat valid）
        REQUIRE(leaf.last_beat().ready[L2::kIndexWrBeat] == true);
        REQUIRE(leaf.last_beat().fire[L2::kIndexWrBeat] == false);
        leaf.reset();
        for (int i = 0; i < 10; ++i) {
            fx.step();
            REQUIRE(leaf.last_beat().valid[L2::kIndexWrResp] == false);
            REQUIRE(leaf.last_beat().ready[L2::kIndexWrBeat] == false);
            for (unsigned f = 0; f < L2::kFlowCount; ++f) {
                REQUIRE(leaf.last_beat().fire[f] == false);
            }
        }
        REQUIRE(leaf_read_word(leaf, 0x20u) == 0x11223344u); // 未提交
    }
    SECTION("WrErrDrain 未到最后与最后一拍前复位：清槽且不产生错误应答") {
        // 未到最后（已收 last=0 拍，仍在排空）
        {
            AttachedFixture af(eq);
            auto& fx = af.fx();
            auto& leaf = af.leaf();
            fx.drive_wr_addr(0x400u, kOpPutFull, kSize4B, 3u /*非法 len*/, kBurstIncr, 0x4);
            fx.step();
            REQUIRE(leaf.last_beat().fire[L2::kIndexWrAddr] == true);
            fx.drive_wr_beat(0x11111111u, 0xFu, false);
            fx.step(); // 排空第 1 拍 last=0（仍在 WrErrDrain）
            REQUIRE(leaf.last_beat().fire[L2::kIndexWrBeat] == true);
            REQUIRE(leaf.last_beat().valid[L2::kIndexWrResp] == false);
            leaf.reset();
            for (int i = 0; i < 10; ++i) {
                fx.step();
                REQUIRE(leaf.last_beat().valid[L2::kIndexWrResp] == false);
                REQUIRE(leaf.last_beat().valid[L2::kIndexRdBeat] == false);
            }
        }
        // 最后一拍前（last=1 已驱动但未送拍即复位）
        {
            AttachedFixture af(eq);
            auto& fx = af.fx();
            auto& leaf = af.leaf();
            fx.drive_wr_addr(0x400u, kOpPutFull, kSize4B, 3u, kBurstIncr, 0x4);
            fx.step();
            fx.drive_wr_beat(0x11111111u, 0xFu, false);
            fx.step(); // last=0 拍 fire，仍在排空
            REQUIRE(leaf.last_beat().fire[L2::kIndexWrBeat] == true);
            fx.drive_wr_beat(0x22222222u, 0xFu, true);
            REQUIRE(leaf.wr_beat_slot().valid == true);
            leaf.reset();
            REQUIRE(leaf.wr_beat_slot().valid == false); // 清 in.valid
            for (int i = 0; i < 10; ++i) {
                fx.step();
                REQUIRE(leaf.last_beat().valid[L2::kIndexWrResp] == false);
                for (unsigned f = 0; f < L2::kFlowCount; ++f) {
                    REQUIRE(leaf.last_beat().fire[f] == false);
                }
            }
        }
    }
    SECTION("WrResp 中途复位：清响应槽且已提交 RAM 保留") {
        AttachedFixture af(eq);
        auto& fx = af.fx();
        auto& leaf = af.leaf();
        fx.drive_wr_addr(0x0u, kOpPutFull, kSize4B, 0u, kBurstIncr, 0x7);
        fx.drive_wr_beat(0xABCD1234u, 0xFu, true);
        fx.step(); // 接受 wr_addr
        fx.step(); // 接受 wr_beat(last=1) ⇒ 提交并转 WrResp
        fx.set_out_ready(false);
        fx.step(); // WrResp valid && !ready
        REQUIRE(leaf.wr_resp_slot().valid == true);
        REQUIRE(leaf.wr_resp_slot().payload.resp.read() == 0u);
        leaf.reset();
        fx.set_out_ready(true);
        for (int i = 0; i < 10; ++i) {
            fx.step();
            REQUIRE(leaf.last_beat().valid[L2::kIndexWrResp] == false);
            for (unsigned f = 0; f < L2::kFlowCount; ++f) {
                REQUIRE(leaf.last_beat().fire[f] == false);
            }
        }
        REQUIRE(leaf_read_word(leaf, 0x0u) == 0xABCD1234u); // 已提交内容保留
    }
    SECTION("WrErrResp 中途复位：清错误响应槽") {
        AttachedFixture af(eq);
        auto& fx = af.fx();
        auto& leaf = af.leaf();
        fx.drive_wr_addr(0x400u, kOpPutFull, kSize4B, 0u, kBurstIncr, 0x8);
        fx.drive_wr_beat(0xDEADBEEFu, 0xFu, true);
        fx.step(); // 接受非法 wr_addr ⇒ WrErrDrain
        fx.step(); // 接受 wr_beat(last=1) ⇒ WrErrResp
        fx.set_out_ready(false);
        fx.step(); // WrErrResp valid && !ready
        REQUIRE(leaf.wr_resp_slot().valid == true);
        REQUIRE(leaf.wr_resp_slot().payload.resp.read() == 2u);
        leaf.reset();
        fx.set_out_ready(true);
        for (int i = 0; i < 10; ++i) {
            fx.step();
            REQUIRE(leaf.last_beat().valid[L2::kIndexWrResp] == false);
            for (unsigned f = 0; f < L2::kFlowCount; ++f) {
                REQUIRE(leaf.last_beat().fire[f] == false);
            }
        }
        REQUIRE(leaf_read_word(leaf, 0x0u) == 0u); // 非法写零改动
    }
    SECTION("valid && !ready 保持期间复位：清 in.valid/OUT 暂存与叶子输出，空跑 10 拍无旧响应；RAM "
            "保留") {
        AttachedFixture af(eq);
        auto& fx = af.fx();
        auto& leaf = af.leaf();
        leaf_write_word(leaf, 0x10u, 0xCAFEBABEu);
        REQUIRE(leaf_read_word(leaf, 0x10u) == 0xCAFEBABEu);
        fx.drive_rd_req(0x0u, kOpGet, kSize4B, 0u, kBurstIncr, 0x9);
        fx.step(); // 接受读
        fx.set_out_ready(false);
        fx.step(); // rd_beat valid && !ready
        fx.drive_wr_addr(0x20u, kOpPutFull, kSize4B, 0u, kBurstIncr, 0xA); // 挂在非 ready 槽
        REQUIRE(leaf.rd_beat_slot().valid == true);
        REQUIRE(leaf.last_beat().valid[L2::kIndexRdBeat] == true);
        REQUIRE(leaf.last_beat().ready[L2::kIndexRdBeat] == false);
        REQUIRE(leaf.wr_addr_slot().valid == true);
        leaf.reset();
        fx.set_out_ready(true);
        // 清 in.valid / OUT 暂存 / 叶子输出 / 旧 payload
        REQUIRE(leaf.rd_req_slot().valid == false);
        REQUIRE(leaf.rd_beat_slot().valid == false);
        REQUIRE(leaf.wr_addr_slot().valid == false);
        REQUIRE(leaf.wr_beat_slot().valid == false);
        REQUIRE(leaf.wr_resp_slot().valid == false);
        REQUIRE(leaf.rd_req_slot().payload.addr.read() == 0u);
        REQUIRE(leaf.rd_beat_slot().payload.data.read() == 0u);
        REQUIRE(leaf.wr_addr_slot().payload.addr.read() == 0u);
        REQUIRE(leaf.wr_beat_slot().payload.data.read() == 0u);
        REQUIRE(leaf.wr_resp_slot().payload.id.read() == 0u);
        const auto cleared = leaf.last_beat();
        for (unsigned f = 0; f < L2::kFlowCount; ++f) {
            REQUIRE(cleared.valid[f] == false);
            REQUIRE(cleared.ready[f] == false);
            REQUIRE(cleared.fire[f] == false);
        }
        REQUIRE(cleared.rd_beat_payload.data.read() == 0u);
        REQUIRE(cleared.wr_resp_payload.id.read() == 0u);
        // 空跑 10 拍：无旧响应/幽灵 beat/残留 payload
        for (int i = 0; i < 10; ++i) {
            fx.step();
            const auto& b = leaf.last_beat();
            REQUIRE(b.valid[L2::kIndexRdBeat] == false);
            REQUIRE(b.valid[L2::kIndexWrResp] == false);
            REQUIRE(b.fire[L2::kIndexRdBeat] == false);
            REQUIRE(b.fire[L2::kIndexWrResp] == false);
            REQUIRE(b.ready[L2::kIndexRdReq] == true);
            REQUIRE(b.ready[L2::kIndexWrAddr] == true);
            REQUIRE(b.ready[L2::kIndexWrBeat] == false);
            REQUIRE(b.rd_beat_payload.data.read() == 0u);
            REQUIRE(b.rd_beat_payload.id.read() == 0u);
            REQUIRE(b.wr_resp_payload.id.read() == 0u);
        }
        REQUIRE(leaf_read_word(leaf, 0x10u) == 0xCAFEBABEu); // RAM 保留
    }
}

#if defined(CPPTLM_WITH_MEM_MAPPED_CPPHDL_BRIDGE)
TEST_CASE("V26-11/AC-7: cpphdl 双实例 ctx_swap 非 LIFO 析构 + 状态隔离",
          "[stream_bundle][mem_mapped][ac7]") {
    using namespace tlm_unit::mem_mapped;
    // 负控说明（变异）：移除 CppHdlBackend::Impl::~Impl() 中的 ch::core::ctx_swap 后，
    // 析构 a 会把线程局部 ctx_curr_ 写回备份值（非存活 b 的 context），随后
    // leaf_read_word(*b) 的 CppHdlBackend::step 在悬垂/错误 context 下运行 ⇒ 本用例应失败
    // （崩溃或断言）；保留 ctx_swap 时下述非 LIFO 序列通过 ⇒ 用例对保护具判别力。
    EventQueue eq;
    auto a = std::make_unique<MemMappedRamLeaf>("a", &eq);
    auto b = std::make_unique<MemMappedRamLeaf>("b", &eq);
    REQUIRE_NOTHROW(a->set_config(nlohmann::json{{"backend", "cpphdl"}}));
    REQUIRE_NOTHROW(b->set_config(nlohmann::json{{"backend", "cpphdl"}}));
    leaf_write_word(*a, 0x8u, 0x12345678u);
    REQUIRE(leaf_read_word(*a, 0x8u) == 0x12345678u);
    REQUIRE(leaf_read_word(*b, 0x8u) == 0u);
    a->reset();
    b->reset();
    REQUIRE(leaf_read_word(*a, 0x8u) == 0x12345678u);
    REQUIRE(leaf_read_word(*b, 0x8u) == 0u);
    a.reset(); // 非 LIFO：先销毁 a，b 仍存活
    REQUIRE(leaf_read_word(*b, 0x8u) == 0u);
    b.reset();
    SUCCEED("non-LIFO destroy ok");
}
#endif

// ---------------------------------------------------------------- AC-1：VarResolver 空 object
// 保持类型

TEST_CASE("AC-1/AC-4: VarResolver 保持 object/array/null 类型（空 object 不塌缩）",
          "[stream_bundle][mem_mapped][ac1][ac4]") {
    const nlohmann::json cfg =
        nlohmann::json{{"a", nlohmann::json::object()},
                       {"b", nullptr},
                       {"c", nlohmann::json::array()},
                       {"d", nlohmann::json{{"e", nlohmann::json::object()}}}};
    cpptlm::VarResolver resolver(cfg);
    const auto out = resolver.resolveAll(cfg);
    REQUIRE(out["a"].is_object());
    REQUIRE(out["a"].empty());
    REQUIRE(out["b"].is_null());
    REQUIRE(out["c"].is_array());
    REQUIRE(out["d"].is_object());
    REQUIRE(out["d"]["e"].is_object());
    REQUIRE(out["d"]["e"].empty());
}
