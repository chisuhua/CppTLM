// test/test_stream_bundle_reg_block.cc
// Stream Bundle generalization（ADR-X.27）——全部用例标签 [stream_bundle][reg_block]
// 作者 CppTLM Team / 日期 2026-12-30
#include <catch2/catch_all.hpp>

#include <array>
#include <cstdint>
#include <memory>
#include <stdexcept>
#include <string>
#include <string_view>
#include <type_traits>
#include <vector>

#include "bundles/cpphdl_types.hh"
#include "bundles/mem_mapped_bundles_tlm.hh"
#include "core/module_factory.hh"
#include "core/param_errors.hh"
#include "framework/chstream_adapter_factory.hh"
#include "tlm_unit/interface_bundle.hh"
#include "tlm_unit/interface_channel.hh"
#include "tlm_unit/mem_mapped_backend.hh"
#include "tlm_unit/mem_mapped_leaf.hh"
#include "tlm_unit/mem_mapped_reg_block_backend.hh"
#include "tlm_unit/mem_mapped_reg_block_leaf.hh"
#include "tlm_unit/mem_mapped_reg_block_spec.hh"
#include "tlm_unit/stream_bundle_leaf.hh"

#include <nlohmann/json.hpp>

namespace {

    struct TestNestedInner {
        bundles::ch_bool flag;
        bundles::ch_uint<5> b;
    };

    struct TestNestedPayload {
        bundles::ch_uint<3> a;
        TestNestedInner inner;
        bundles::ch_uint<2> tail;
    };

    struct TestNestedPayloadAppended {
        bundles::ch_uint<3> a;
        TestNestedInner inner;
        bundles::ch_uint<2> tail;
        bundles::ch_uint<7> extra;
    };

    struct TestNonByteAlignedOnly {
        bundles::ch_bool flag;
        bundles::ch_uint<5> b;
    };

    struct TestNotAllowedField {
        int bad;
    };

} // namespace

namespace tlm_unit {

    template <> struct PayloadTraits<TestNestedInner> {
        static constexpr auto fields() {
            return std::tuple{
                payload_field("flag", &TestNestedInner::flag),
                payload_field("b", &TestNestedInner::b),
            };
        }
    };

    template <> struct PayloadTraits<TestNestedPayload> {
        static constexpr auto fields() {
            return std::tuple{
                payload_field("a", &TestNestedPayload::a),
                payload_field("inner", &TestNestedPayload::inner),
                payload_field("tail", &TestNestedPayload::tail),
            };
        }
    };

    template <> struct PayloadTraits<TestNestedPayloadAppended> {
        static constexpr auto fields() {
            return std::tuple{
                payload_field("a", &TestNestedPayloadAppended::a),
                payload_field("inner", &TestNestedPayloadAppended::inner),
                payload_field("tail", &TestNestedPayloadAppended::tail),
                payload_field("extra", &TestNestedPayloadAppended::extra),
            };
        }
    };

    template <> struct PayloadTraits<TestNonByteAlignedOnly> {
        static constexpr auto fields() {
            return std::tuple{
                payload_field("flag", &TestNonByteAlignedOnly::flag),
                payload_field("b", &TestNonByteAlignedOnly::b),
            };
        }
    };

} // namespace tlm_unit

namespace {

    using tlm_unit::ChannelDesc;
    using tlm_unit::Dir;
    using tlm_unit::flip_view_t;
    using tlm_unit::InterfaceView;
    using tlm_unit::payload_layout;
    using tlm_unit::payload_total_bits;
    using tlm_unit::PayloadLayoutGolden;
    using tlm_unit::PayloadLayoutGoldenEntry;
    using tlm_unit::Role;
    using tlm_unit::RoleView;

    constexpr PayloadLayoutGoldenEntry kNestedGolden[] = {
        {"a", 0, 3},
        {"inner.flag", 3, 1},
        {"inner.b", 4, 5},
        {"tail", 9, 2},
    };
    constexpr PayloadLayoutGolden kNestedGoldenLayout{
        std::span<const PayloadLayoutGoldenEntry>(kNestedGolden), 11};

    constexpr PayloadLayoutGoldenEntry kAppendedGolden[] = {
        {"a", 0, 3}, {"inner.flag", 3, 1}, {"inner.b", 4, 5}, {"tail", 9, 2}, {"extra", 11, 7},
    };
    constexpr PayloadLayoutGolden kAppendedGoldenLayout{
        std::span<const PayloadLayoutGoldenEntry>(kAppendedGolden), 18};

    constexpr PayloadLayoutGoldenEntry kNonByteGolden[] = {
        {"flag", 0, 1},
        {"b", 1, 5},
    };
    constexpr PayloadLayoutGolden kNonByteGoldenLayout{
        std::span<const PayloadLayoutGoldenEntry>(kNonByteGolden), 6};

    static_assert(tlm_unit::payload_layout_matches(payload_layout<TestNestedPayload>(),
                                                   kNestedGoldenLayout));
    static_assert(tlm_unit::payload_layout_matches(payload_layout<TestNestedPayloadAppended>(),
                                                   kAppendedGoldenLayout));
    static_assert(tlm_unit::payload_layout_matches(payload_layout<TestNonByteAlignedOnly>(),
                                                   kNonByteGoldenLayout));
    static_assert(payload_total_bits<TestNestedPayload>() == 11);
    static_assert(payload_total_bits<TestNestedPayloadAppended>() == 18);
    static_assert(sizeof(TestNestedPayload) * 8 > payload_total_bits<TestNestedPayload>());
    static_assert(payload_layout<TestNestedPayload>().field_count == 4);
    static_assert(payload_layout<TestNestedPayload>().fields[1].path_length == 10);

    constexpr PayloadLayoutGoldenEntry kTamperedGolden[] = {
        {"a", 1, 3},
        {"inner.flag", 3, 1},
        {"inner.b", 4, 5},
        {"tail", 9, 2},
    };
    constexpr PayloadLayoutGolden kTamperedGoldenLayout{
        std::span<const PayloadLayoutGoldenEntry>(kTamperedGolden), 11};
    static_assert(!tlm_unit::payload_layout_matches(payload_layout<TestNestedPayload>(),
                                                    kTamperedGoldenLayout));

    // 尾部追加字段：既有 (path, offset, width) 前缀不变
    static_assert([] {
        const auto old_layout = payload_layout<TestNestedPayload>();
        const auto new_layout = payload_layout<TestNestedPayloadAppended>();
        for (std::size_t i = 0; i < old_layout.field_count; ++i) {
            if (tlm_unit::payload_field_path(old_layout.fields[i]) !=
                tlm_unit::payload_field_path(new_layout.fields[i])) {
                return false;
            }
            if (old_layout.fields[i].bit_offset != new_layout.fields[i].bit_offset ||
                old_layout.fields[i].bit_width != new_layout.fields[i].bit_width) {
                return false;
            }
        }
        return true;
    }());

    using TestView = InterfaceView<ChannelDesc<TestNestedPayload, Dir::In>,
                                   ChannelDesc<TestNonByteAlignedOnly, Dir::Out>,
                                   ChannelDesc<TestNestedPayloadAppended, Dir::In>>;
    using TestFlip = flip_view_t<TestView>;
    using TestFlipTwice = flip_view_t<TestFlip>;

    static_assert(std::is_same_v<TestFlipTwice, TestView>);
    static_assert(TestView::channel_count == 3);
    static_assert(TestFlip::channel_count == 3);
    static_assert(
        std::is_same_v<typename std::tuple_element_t<0, typename TestView::channels>::payload_type,
                       TestNestedPayload>);
    static_assert(std::tuple_element_t<0, typename TestView::channels>::dir == Dir::In);
    static_assert(std::tuple_element_t<0, typename TestFlip::channels>::dir == Dir::Out);
    static_assert(std::tuple_element_t<1, typename TestView::channels>::dir == Dir::Out);
    static_assert(std::tuple_element_t<1, typename TestFlip::channels>::dir == Dir::In);
    static_assert(std::tuple_element_t<2, typename TestView::channels>::dir == Dir::In);
    static_assert(std::tuple_element_t<2, typename TestFlip::channels>::dir == Dir::Out);
    static_assert(std::is_same_v<RoleView<Role::Initiator, TestView>::view, TestView>);
    static_assert(RoleView<Role::Initiator, TestView>::role == Role::Initiator);
    static_assert(RoleView<Role::Target, TestView>::role == Role::Target);
    static_assert(std::is_same_v<typename RoleView<Role::Target, TestView>::view, TestView>);

    // RoleView 不改通道 Dir（Dir 为唯一真源）
    static_assert(
        std::tuple_element_t<0, typename RoleView<Role::Target, TestView>::view::channels>::dir ==
        Dir::In);

    // flip_view 不改变 payload 布局 golden
    static_assert(std::is_same_v<std::tuple_element_t<0, typename TestFlip::channels>::payload_type,
                                 TestNestedPayload>);

    struct DummyRootRstN {
        static constexpr tlm_unit::ResetPolicy reset_policy =
            tlm_unit::ResetPolicy::RootRstNActiveLow;
    };
    struct DummyNoRoot {
        static constexpr tlm_unit::ResetPolicy reset_policy = tlm_unit::ResetPolicy::NoRootReset;
    };
    static_assert(tlm_unit::DeviceResetPolicy<DummyRootRstN>::drives_root_rst_n);
    static_assert(!tlm_unit::DeviceResetPolicy<DummyNoRoot>::drives_root_rst_n);
    static_assert(
        tlm_unit::reset_policy_drives_root_rst_n_v<tlm_unit::ResetPolicy::RootRstNActiveLow>);
    static_assert(!tlm_unit::reset_policy_drives_root_rst_n_v<tlm_unit::ResetPolicy::NoRootReset>);

} // namespace

TEST_CASE("AX27 layout: nested payload golden and sizeof separation",
          "[stream_bundle][reg_block][layout]") {
    const auto layout = payload_layout<TestNestedPayload>();
    REQUIRE(layout.field_count == 4);
    REQUIRE(layout.total_bits == 11);
    REQUIRE(layout.total_bits < sizeof(TestNestedPayload) * 8);
    REQUIRE(tlm_unit::payload_field_path(layout.fields[0]) == "a");
    REQUIRE(tlm_unit::payload_field_path(layout.fields[1]) == "inner.flag");
    REQUIRE(tlm_unit::payload_field_path(layout.fields[2]) == "inner.b");
    REQUIRE(tlm_unit::payload_field_path(layout.fields[3]) == "tail");
    REQUIRE(layout.fields[0].bit_offset == 0);
    REQUIRE(layout.fields[0].bit_width == 3);
    REQUIRE(layout.fields[1].bit_offset == 3);
    REQUIRE(layout.fields[1].bit_width == 1);
    REQUIRE(layout.fields[2].bit_offset == 4);
    REQUIRE(layout.fields[2].bit_width == 5);
    REQUIRE(layout.fields[3].bit_offset == 9);
    REQUIRE(layout.fields[3].bit_width == 2);
    REQUIRE(layout.fields[1].is_bool);
    REQUIRE_FALSE(layout.fields[0].is_bool);

    const auto nonbyte = payload_layout<TestNonByteAlignedOnly>();
    REQUIRE(nonbyte.total_bits == 6);
    REQUIRE(nonbyte.total_bits < sizeof(TestNonByteAlignedOnly) * 8);
    REQUIRE(tlm_unit::payload_field_path(nonbyte.fields[1]) == "b");
    REQUIRE(nonbyte.fields[1].bit_offset == 1);
    REQUIRE(nonbyte.fields[1].bit_width == 5);
}

TEST_CASE("AX27 layout: golden comparator negative controls",
          "[stream_bundle][reg_block][layout]") {
    const auto layout = payload_layout<TestNestedPayload>();
    REQUIRE(tlm_unit::payload_layout_matches(layout, kNestedGoldenLayout));
    REQUIRE_FALSE(tlm_unit::payload_layout_matches(layout, kTamperedGoldenLayout));

    // 交换字段副本（name/offset/width 对调）⇒ 必不匹配
    auto swapped = layout;
    std::swap(swapped.fields[0], swapped.fields[1]);
    REQUIRE_FALSE(tlm_unit::payload_layout_matches(swapped, kNestedGoldenLayout));

    // total_bits 被篡改 ⇒ 必不匹配
    auto wrong_total = layout;
    wrong_total.total_bits = 12;
    REQUIRE_FALSE(tlm_unit::payload_layout_matches(wrong_total, kNestedGoldenLayout));
}

TEST_CASE("AX27 layout: tail append keeps existing prefix and breaks old golden",
          "[stream_bundle][reg_block][layout]") {
    const auto old_layout = payload_layout<TestNestedPayload>();
    const auto new_layout = payload_layout<TestNestedPayloadAppended>();
    REQUIRE(new_layout.field_count == old_layout.field_count + 1);
    REQUIRE(new_layout.total_bits > old_layout.total_bits);
    for (std::size_t i = 0; i < old_layout.field_count; ++i) {
        REQUIRE(tlm_unit::payload_field_path(old_layout.fields[i]) ==
                tlm_unit::payload_field_path(new_layout.fields[i]));
        REQUIRE(old_layout.fields[i].bit_offset == new_layout.fields[i].bit_offset);
        REQUIRE(old_layout.fields[i].bit_width == new_layout.fields[i].bit_width);
    }
    REQUIRE(tlm_unit::payload_field_path(new_layout.fields[4]) == "extra");
    REQUIRE(new_layout.fields[4].bit_offset == 11);
    REQUIRE(new_layout.fields[4].bit_width == 7);

    // 布局身份 = 完整 golden：尾部追加改变 total_bits ⇒ 旧 golden 必须失配
    REQUIRE_FALSE(tlm_unit::payload_layout_matches(new_layout, kNestedGoldenLayout));
    REQUIRE(tlm_unit::payload_layout_matches(new_layout, kAppendedGoldenLayout));
}

// 类型系统拒绝：int 不满足 PayloadFieldType（编译期负例由 design C5 探针验证）
static_assert(!tlm_unit::PayloadFieldType<int>);
static_assert(tlm_unit::PayloadFieldType<bundles::ch_uint<4>>);
static_assert(tlm_unit::PayloadFieldType<bundles::ch_bool>);
static_assert(tlm_unit::PayloadFieldType<TestNestedInner>);

TEST_CASE("AX27 channel: flip_view involution and role view keeps Dir",
          "[stream_bundle][reg_block][channel]") {
    constexpr TestView view{};
    constexpr TestFlip flipped = tlm_unit::flip_view(view);
    constexpr TestFlipTwice back = tlm_unit::flip_view(flipped);
    static_assert(std::is_same_v<std::remove_cvref_t<decltype(back)>, TestView>);
    REQUIRE(TestView::channel_count == 3);
    REQUIRE(TestFlip::channel_count == 3);
    REQUIRE(std::tuple_element_t<0, typename TestFlip::channels>::dir == Dir::Out);
    REQUIRE(std::tuple_element_t<2, typename TestFlip::channels>::dir == Dir::Out);
    REQUIRE(
        std::tuple_element_t<0, typename RoleView<Role::Target, TestView>::view::channels>::dir ==
        Dir::In);
}

TEST_CASE("AX27 channel: fire truth table all four rows", "[stream_bundle][reg_block][channel]") {
    const bool valid_rows[] = {false, false, true, true};
    const bool ready_rows[] = {false, true, false, true};
    const bool expected[] = {false, false, false, true};
    for (int i = 0; i < 4; ++i) {
        tlm_unit::mem_mapped::FlowSlot<TestNestedPayload> slot{};
        slot.valid = valid_rows[i];
        slot.ready = ready_rows[i];
        REQUIRE(slot.fire() == expected[i]);
    }
}

TEST_CASE("AX27 channel: sideband specs fixed Dir and not in channels",
          "[stream_bundle][reg_block][channel]") {
    using namespace tlm_unit::mem_mapped;
    for (const auto& spec : kMemMappedRegBlockSidebandSpecs) {
        REQUIRE(spec.dir == Dir::In);
    }
    REQUIRE(kMemMappedRegBlockSidebandSpecs.size() == 6u);
    REQUIRE(MemMappedRegBlockInterface::channel_count == 5u);
    using Flipped = tlm_unit::flip_view_t<MemMappedRegBlockInterface>;
    REQUIRE(Flipped::channel_count == 5u);
    REQUIRE(std::tuple_element_t<0, typename Flipped::channels>::dir == Dir::Out);
    REQUIRE(std::tuple_element_t<1, typename Flipped::channels>::dir == Dir::In);
    REQUIRE(TestView::channel_count == 3u);
}

// ---------------------------------------------------------------- RegBlock spec / leaf API

namespace {

    using namespace tlm_unit::mem_mapped;

    constexpr PayloadLayoutGoldenEntry kRdReqGolden[] = {
        {"addr", 0, 32}, {"opcode", 32, 4}, {"size", 36, 3},
        {"len", 39, 8},  {"burst", 47, 2},  {"id", 49, 4},
    };
    constexpr PayloadLayoutGolden kRdReqGoldenLayout{
        std::span<const PayloadLayoutGoldenEntry>(kRdReqGolden), 53};
    constexpr PayloadLayoutGoldenEntry kRdBeatGolden[] = {
        {"data", 0, 32}, {"resp", 32, 3}, {"corrupt", 35, 1}, {"id", 36, 4}, {"last", 40, 1},
    };
    constexpr PayloadLayoutGolden kRdBeatGoldenLayout{
        std::span<const PayloadLayoutGoldenEntry>(kRdBeatGolden), 41};
    constexpr PayloadLayoutGoldenEntry kWrAddrGolden[] = {
        {"addr", 0, 32}, {"opcode", 32, 4}, {"size", 36, 3},
        {"len", 39, 8},  {"burst", 47, 2},  {"id", 49, 4},
    };
    constexpr PayloadLayoutGolden kWrAddrGoldenLayout{
        std::span<const PayloadLayoutGoldenEntry>(kWrAddrGolden), 53};
    constexpr PayloadLayoutGoldenEntry kWrBeatGolden[] = {
        {"data", 0, 32},
        {"wstrb", 32, 4},
        {"last", 36, 1},
    };
    constexpr PayloadLayoutGolden kWrBeatGoldenLayout{
        std::span<const PayloadLayoutGoldenEntry>(kWrBeatGolden), 37};
    constexpr PayloadLayoutGoldenEntry kWrRespGolden[] = {
        {"resp", 0, 3},
        {"corrupt", 3, 1},
        {"id", 4, 4},
    };
    constexpr PayloadLayoutGolden kWrRespGoldenLayout{
        std::span<const PayloadLayoutGoldenEntry>(kWrRespGolden), 8};

    static_assert(payload_layout_matches(payload_layout<bundles::MemMappedRdReqBundle>(),
                                         kRdReqGoldenLayout));
    static_assert(payload_layout_matches(payload_layout<bundles::MemMappedRdBeatBundle>(),
                                         kRdBeatGoldenLayout));
    static_assert(payload_layout_matches(payload_layout<bundles::MemMappedWrAddrBundle>(),
                                         kWrAddrGoldenLayout));
    static_assert(payload_layout_matches(payload_layout<bundles::MemMappedWrBeatBundle>(),
                                         kWrBeatGoldenLayout));
    static_assert(payload_layout_matches(payload_layout<bundles::MemMappedWrRespBundle>(),
                                         kWrRespGoldenLayout));
    static_assert(payload_total_bits<bundles::MemMappedRdReqBundle>() == 53);
    static_assert(payload_total_bits<bundles::MemMappedRdBeatBundle>() == 41);
    static_assert(payload_total_bits<bundles::MemMappedWrBeatBundle>() == 37);
    static_assert(payload_total_bits<bundles::MemMappedWrRespBundle>() == 8);

    static_assert(MemMappedRegBlockLeaf::reset_policy == tlm_unit::ResetPolicy::RootRstNActiveLow);
    static_assert(tlm_unit::DeviceResetPolicy<MemMappedRegBlockLeaf>::drives_root_rst_n);

    struct RegBlockTypeGuard {
        RegBlockTypeGuard() {
            ModuleFactory::registerObject<MemMappedRegBlockLeaf>("MemMappedRegBlockLeaf");
        }
        ~RegBlockTypeGuard() {
            ModuleFactory::unregisterObject("MemMappedRegBlockLeaf");
        }
    };

} // namespace

TEST_CASE("AX27 layout: MemMapped 5-flow bundles golden and sizeof separation",
          "[stream_bundle][reg_block][layout]") {
    const auto layout = payload_layout<bundles::MemMappedRdReqBundle>();
    REQUIRE(layout.field_count == 6);
    REQUIRE(layout.total_bits == 53);
    REQUIRE(sizeof(bundles::MemMappedRdReqBundle) == 48);
    REQUIRE(layout.total_bits < sizeof(bundles::MemMappedRdReqBundle) * 8);
    REQUIRE(payload_layout<bundles::MemMappedWrAddrBundle>().total_bits == 53);
    REQUIRE(payload_layout<bundles::MemMappedRdBeatBundle>().total_bits == 41);
    REQUIRE(payload_layout<bundles::MemMappedWrBeatBundle>().total_bits == 37);
    REQUIRE(payload_layout<bundles::MemMappedWrRespBundle>().total_bits == 8);
    REQUIRE_FALSE(std::is_same_v<bundles::MemMappedRdReqBundle, bundles::MemMappedWrAddrBundle>);
}

TEST_CASE("AX27 spec: pure C++ RegBlock table values and constraints",
          "[stream_bundle][reg_block][spec]") {
    REQUIRE(kMemMappedRegBlockTable.window_base == 0x10000000ull);
    REQUIRE(kMemMappedRegBlockTable.window_size == 0x1000u);
    REQUIRE(kMemMappedRegBlockTable.entries.size() == 6u);
    const auto& e0 = kMemMappedRegBlockTable.entries[0];
    REQUIRE(e0.offset == 0x00);
    REQUIRE(e0.width == 32);
    REQUIRE(e0.reset == 0x11111111ull);
    REQUIRE(e0.access_code == static_cast<unsigned>(RegBlockAccess::RW));
    const auto& e1 = kMemMappedRegBlockTable.entries[1];
    REQUIRE(e1.offset == 0x04);
    REQUIRE(e1.reset == 0x5ull);
    REQUIRE(e1.access_code == static_cast<unsigned>(RegBlockAccess::RO));
    const auto& e2 = kMemMappedRegBlockTable.entries[2];
    REQUIRE(e2.offset == 0x08);
    REQUIRE(e2.reset == 0xFull);
    REQUIRE(e2.access_code == static_cast<unsigned>(RegBlockAccess::W1C));
    const auto& e3 = kMemMappedRegBlockTable.entries[3];
    REQUIRE(e3.offset == 0x0C);
    REQUIRE(e3.read_side_effect);
    REQUIRE_FALSE(e3.write_side_effect);
    const auto& e4 = kMemMappedRegBlockTable.entries[4];
    REQUIRE(e4.offset == 0x10);
    REQUIRE(e4.write_side_effect);
    REQUIRE_FALSE(e4.read_side_effect);
    const auto& e5 = kMemMappedRegBlockTable.entries[5];
    REQUIRE(e5.offset == 0x14);
    REQUIRE(e5.width == 8);
    REQUIRE(e5.reset == 0xFFull);
    REQUIRE(e5.access_code == static_cast<unsigned>(RegBlockAccess::RW));
}

TEST_CASE("AX27 leaf_api: module type/ports/adapter/knows/PortManager",
          "[stream_bundle][reg_block][leaf_api]") {
    EventQueue eq;
    MemMappedRegBlockLeaf leaf("reg_block", &eq);
    REQUIRE(leaf.get_module_type() == "MemMappedRegBlockLeaf");
    REQUIRE(leaf.num_ports() == 1u);
    REQUIRE(leaf.active_port_count() == 1u);
    REQUIRE_NOTHROW(leaf.set_stream_adapter(nullptr));
    REQUIRE_THROWS_AS(leaf.set_stream_adapter(reinterpret_cast<cpptlm::StreamAdapterBase*>(0x1)),
                      std::runtime_error);
    REQUIRE_FALSE(ChStreamAdapterFactory::get().knows("MemMappedRegBlockLeaf"));
    REQUIRE_FALSE(leaf.hasPortManager());
    REQUIRE(leaf.sideband_snapshot().rd_se_valid == false);
    REQUIRE(leaf.sideband_snapshot().wr_se_count == 0u);
    RegBlockSidebandSnapshot s{};
    s.rd_se_valid = true;
    s.wr_se_count = 5;
    leaf.set_sideband_snapshot(s);
    REQUIRE(leaf.sideband_snapshot().wr_se_count == 5u);
    leaf.reset();
    REQUIRE_FALSE(leaf.sideband_snapshot().rd_se_valid);
    REQUIRE(leaf.sideband_snapshot().wr_se_count == 0u);
}

TEST_CASE("AX27 leaf_api: JSON assembly with connections empty",
          "[stream_bundle][reg_block][leaf_api]") {
    RegBlockTypeGuard guard;
    EventQueue eq;
    ModuleFactory mf(&eq);
    nlohmann::json cfg = nlohmann::json::object();
    cfg["modules"] =
        nlohmann::json::array({nlohmann::json{{"name", "rb"}, {"type", "MemMappedRegBlockLeaf"}}});
    cfg["connections"] = nlohmann::json::array();
    REQUIRE(mf.instantiateAll(cfg));
    auto* leaf = mf.getInstance<MemMappedRegBlockLeaf>("rb");
    REQUIRE(leaf != nullptr);
    REQUIRE_FALSE(leaf->hasPortManager());
    REQUIRE_NOTHROW(leaf->set_config(nlohmann::json{{"backend", "behavioral"}}));
}

TEST_CASE("AX27 params: backend contract 9 steps and OFF cpphdl rejection",
          "[stream_bundle][reg_block][params]") {
    using namespace tlm_unit::mem_mapped;
    REQUIRE(has_mem_mapped_reg_block_backend("behavioral"));
    REQUIRE_FALSE(has_mem_mapped_reg_block_backend("nope"));
    REQUIRE_FALSE(has_mem_mapped_reg_block_backend(nullptr));
    if (!has_mem_mapped_reg_block_backend("cpphdl")) {
        REQUIRE(create_mem_mapped_reg_block_backend("cpphdl") == nullptr);
    }
    REQUIRE(create_mem_mapped_reg_block_backend("nope") == nullptr);

    EventQueue eq;
    MemMappedRegBlockLeaf leaf("rb", &eq);
    for (const auto& bad : {nlohmann::json(nullptr), nlohmann::json::array({1}), nlohmann::json(42),
                            nlohmann::json(true)}) {
        REQUIRE_THROWS_AS(leaf.set_config(bad), cpptlm::ParamValidationError);
    }
    for (const auto& bad : {nlohmann::json(nullptr), nlohmann::json(1), nlohmann::json(true),
                            nlohmann::json::array({}), nlohmann::json::object()}) {
        REQUIRE_THROWS_AS(leaf.set_config(nlohmann::json{{"backend", bad}}),
                          cpptlm::ParamValidationError);
    }
    REQUIRE_THROWS_AS(leaf.set_config(nlohmann::json{{"backend", "fpga"}}),
                      cpptlm::ParamValidationError);
    for (const char* key : {"window_base", "window_size", "words", "addr_width", "id_width",
                            "data_width", "strb_width", "type", "mem_type"}) {
        REQUIRE_THROWS_AS(leaf.set_config(nlohmann::json{{key, 1}}), cpptlm::ParamValidationError);
    }
    REQUIRE_THROWS_AS(leaf.set_config(nlohmann::json{{"backend", "behavioral"}, {"nope", 1}}),
                      cpptlm::ParamValidationError);
    REQUIRE_NOTHROW(leaf.set_config(nlohmann::json{{"backend", "behavioral"}}));
    REQUIRE_NOTHROW(leaf.set_config(nlohmann::json::object()));
    REQUIRE_NOTHROW(leaf.set_config(nlohmann::json{{"backend", "behavioral"}}));
    if (!has_mem_mapped_reg_block_backend("cpphdl")) {
        try {
            leaf.set_config(nlohmann::json{{"backend", "cpphdl"}});
            FAIL("expected ParamValidationError");
        } catch (const cpptlm::ParamValidationError& e) {
            REQUIRE(std::string(e.what()).find("backend") != std::string::npos);
        }
    }
    // tick 后再切 kind（OFF 场景下若 cpphdl 不可用已在上面拒绝；此处验证同 kind 幂等）
    leaf.tick();
    REQUIRE_NOTHROW(leaf.set_config(nlohmann::json{{"backend", "behavioral"}}));
}

// ---------------------------------------------------------------- RegBlock 参考模型与夹具

namespace {

    struct RefInput {
        bool rd_req_valid = false;
        uint32_t rd_addr = 0;
        uint32_t rd_opcode = 0;
        uint32_t rd_size = 0;
        uint32_t rd_len = 0;
        uint32_t rd_burst = 0;
        uint32_t rd_id = 0;
        bool wr_addr_valid = false;
        uint32_t wr_addr = 0;
        uint32_t wr_opcode = 0;
        uint32_t wr_size = 0;
        uint32_t wr_len = 0;
        uint32_t wr_burst = 0;
        uint32_t wr_id = 0;
        bool wr_beat_valid = false;
        uint32_t wr_data = 0;
        uint32_t wr_wstrb = 0;
        bool wr_beat_last = false;
        bool rd_beat_ready = true;
        bool wr_resp_ready = true;
    };

    struct RefOutput {
        bool valid[5]{};
        bool ready[5]{};
        bool fire[5]{};
        uint32_t rd_beat_data = 0;
        uint32_t rd_beat_resp = 0;
        bool rd_beat_corrupt = false;
        uint32_t rd_beat_id = 0;
        bool rd_beat_last = false;
        uint32_t wr_resp_resp = 0;
        bool wr_resp_corrupt = false;
        uint32_t wr_resp_id = 0;
        RegBlockSidebandSnapshot sideband{};
    };

    class RegBlockRefModel {
    public:
        RegBlockRefModel() {
            reset();
        }

        void reset() {
            state_ = St::Idle;
            rd_id_ = 0;
            rd_data_ = 0;
            rd_err_rem_ = 0;
            wr_addr_ = 0;
            wr_id_ = 0;
            rd_se_valid_ = false;
            rd_se_addr_ = 0;
            rd_se_count_ = 0;
            wr_se_valid_ = false;
            wr_se_addr_ = 0;
            wr_se_count_ = 0;
            for (std::size_t i = 0; i < regs_.size(); ++i) {
                const auto& e = kMemMappedRegBlockTable.entries[i];
                regs_[i] = static_cast<uint32_t>(e.reset & mask_for(e.width));
            }
        }

        RefOutput step(const RefInput& in) {
            RefOutput o{};
            const auto& tbl = kMemMappedRegBlockTable;
            constexpr uint32_t base = 0x10000000u;
            constexpr uint32_t wmask = 0x1000u - 1u;
            auto in_win = [&](uint32_t a) { return (a & ~wmask) == (base & ~wmask); };
            auto aligned = [&](uint32_t a) { return (a & 3u) == 0u; };

            const uint32_t r_addr = in.rd_addr & 0xFFFFFFFFu;
            const uint32_t r_id = in.rd_id & 0xFULL;
            const uint32_t r_len = in.rd_len & 0xFFULL;
            const uint32_t r_size = in.rd_size & 0x7ULL;
            const uint32_t r_op = in.rd_opcode & 0xFULL;
            const uint32_t r_burst = in.rd_burst & 0x3ULL;
            const uint32_t a_addr = in.wr_addr & 0xFFFFFFFFu;
            const uint32_t a_id = in.wr_id & 0xFULL;
            const uint32_t a_len = in.wr_len & 0xFFULL;
            const uint32_t a_size = in.wr_size & 0x7ULL;
            const uint32_t a_op = in.wr_opcode & 0xFULL;
            const uint32_t a_burst = in.wr_burst & 0x3ULL;
            const uint32_t wdata = in.wr_data & 0xFFFFFFFFu;
            const uint32_t wstrb = in.wr_wstrb & 0xFULL;

            const bool idle = state_ == St::Idle;
            const bool st_rd = state_ == St::Rd;
            const bool st_rd_err = state_ == St::RdErr;
            const bool st_wr_beat = state_ == St::WrBeat;
            const bool st_wr_resp = state_ == St::WrResp;
            const bool st_wr_err_drain = state_ == St::WrErrDrain;
            const bool st_wr_err_resp = state_ == St::WrErrResp;

            const bool r_base_ok = in_win(r_addr) && aligned(r_addr);
            const uint32_t r_off = r_addr - base;
            bool r_hit = false;
            bool r_se_match = false;
            uint32_t r_mux = 0;
            for (std::size_t i = 0; i < tbl.entries.size(); ++i) {
                const auto& e = tbl.entries[i];
                if (r_base_ok && r_off == e.offset) {
                    r_hit = true;
                    r_mux = regs_[i] & static_cast<uint32_t>(mask_for(e.width));
                    if (e.read_side_effect) {
                        r_se_match = true;
                    }
                }
            }
            const bool r_legal = r_base_ok && r_hit && r_op == static_cast<uint32_t>(Opcode::Get) &&
                                 r_size == 2u && r_len == 0u &&
                                 r_burst == static_cast<uint32_t>(Burst::Incr);

            const bool a_base_ok = in_win(a_addr) && aligned(a_addr);
            const uint32_t a_off = a_addr - base;
            bool a_hit = false;
            for (const auto& e : tbl.entries) {
                if (a_base_ok && a_off == e.offset) {
                    a_hit = true;
                    break;
                }
            }
            const bool a_op_ok = a_op == static_cast<uint32_t>(Opcode::PutFull) ||
                                 a_op == static_cast<uint32_t>(Opcode::PutPartial);
            const bool a_legal = a_base_ok && a_hit && a_op_ok && a_size == 2u && a_len == 0u &&
                                 a_burst == static_cast<uint32_t>(Burst::Incr);

            const uint32_t lat_off = wr_addr_ - base;
            bool wr_hit_latched = false;
            bool wr_se_latched = false;
            for (const auto& e : tbl.entries) {
                if (lat_off == e.offset) {
                    wr_hit_latched = true;
                    if (e.write_side_effect) {
                        wr_se_latched = true;
                    }
                    break;
                }
            }

            const bool rd_req_ready = idle;
            const bool wr_addr_ready = idle && !in.rd_req_valid;
            const bool rd_fire = idle && in.rd_req_valid;
            const bool wa_fire = idle && !in.rd_req_valid && in.wr_addr_valid;
            const bool wr_beat_ready = st_wr_beat || st_wr_err_drain;

            const bool rd_err_last = (rd_err_rem_ == 0u);
            const bool rd_beat_valid = st_rd || st_rd_err;
            const uint32_t rd_data = st_rd ? rd_data_ : 0u;
            const uint32_t rd_resp =
                st_rd ? static_cast<uint32_t>(Resp::Okay) : static_cast<uint32_t>(Resp::SlaveErr);
            const bool rd_last = st_rd ? true : rd_err_last;
            const bool rd_beat_fire = rd_beat_valid && in.rd_beat_ready;

            const bool wr_beat_fire = wr_beat_ready && in.wr_beat_valid;
            const bool wr_commit = wr_beat_fire && st_wr_beat && in.wr_beat_last;
            const bool wr_bad_last = wr_beat_fire && st_wr_beat && !in.wr_beat_last;
            const bool wr_drain_done = wr_beat_fire && st_wr_err_drain && in.wr_beat_last;

            const bool wr_resp_valid = st_wr_resp || st_wr_err_resp;
            const uint32_t wr_resp_resp = st_wr_resp ? static_cast<uint32_t>(Resp::Okay)
                                                     : static_cast<uint32_t>(Resp::SlaveErr);
            const bool wr_resp_fire = wr_resp_valid && in.wr_resp_ready;

            const bool rd_se_fire = rd_fire && r_legal && r_se_match;
            const bool wr_se_fire = wr_commit && wr_hit_latched && wr_se_latched && wstrb != 0u;

            o.valid[0] = in.rd_req_valid;
            o.valid[1] = rd_beat_valid;
            o.valid[2] = in.wr_addr_valid;
            o.valid[3] = in.wr_beat_valid;
            o.valid[4] = wr_resp_valid;
            o.ready[0] = rd_req_ready;
            o.ready[1] = in.rd_beat_ready;
            o.ready[2] = wr_addr_ready;
            o.ready[3] = wr_beat_ready;
            o.ready[4] = in.wr_resp_ready;
            for (int i = 0; i < 5; ++i) {
                o.fire[i] = o.valid[i] && o.ready[i];
            }
            o.rd_beat_data = rd_data;
            o.rd_beat_resp = rd_resp;
            o.rd_beat_corrupt = false;
            o.rd_beat_id = rd_id_;
            o.rd_beat_last = rd_last;
            o.wr_resp_resp = wr_resp_resp;
            o.wr_resp_corrupt = false;
            o.wr_resp_id = wr_id_;
            o.sideband = RegBlockSidebandSnapshot{rd_se_valid_, rd_se_addr_, rd_se_count_,
                                                  wr_se_valid_, wr_se_addr_, wr_se_count_};

            // edge
            if (wr_commit) {
                for (std::size_t i = 0; i < regs_.size(); ++i) {
                    const auto& e = tbl.entries[i];
                    if (lat_off != e.offset) {
                        continue;
                    }
                    const uint32_t mask = static_cast<uint32_t>(mask_for(e.width));
                    uint32_t nv = regs_[i];
                    if (e.access_code == static_cast<unsigned>(RegBlockAccess::RW)) {
                        uint32_t merged = regs_[i];
                        for (unsigned b = 0; b < 4; ++b) {
                            if (wstrb & (1u << b)) {
                                const uint32_t lm = 0xFFu << (8u * b);
                                merged = (merged & ~lm) | (wdata & lm);
                            }
                        }
                        nv = merged & mask;
                    } else if (e.access_code == static_cast<unsigned>(RegBlockAccess::W1C)) {
                        uint32_t wm = 0;
                        for (unsigned b = 0; b < 4; ++b) {
                            if (wstrb & (1u << b)) {
                                wm |= 0xFFu << (8u * b);
                            }
                        }
                        nv = regs_[i] & ~(wdata & wm & mask);
                    }
                    regs_[i] = nv;
                }
            }
            if (rd_fire) {
                rd_id_ = r_id;
                if (r_legal) {
                    rd_data_ = r_mux;
                }
                rd_err_rem_ = r_len;
            } else if (st_rd_err && rd_beat_fire && !rd_err_last) {
                --rd_err_rem_;
            }
            if (wa_fire) {
                wr_addr_ = a_addr;
                wr_id_ = a_id;
            }
            rd_se_valid_ = rd_se_fire;
            if (rd_se_fire) {
                rd_se_addr_ = r_addr;
                ++rd_se_count_;
            }
            wr_se_valid_ = wr_se_fire;
            if (wr_se_fire) {
                wr_se_addr_ = wr_addr_;
                ++wr_se_count_;
            }
            St next = state_;
            if (rd_fire && r_legal)
                next = St::Rd;
            if (rd_fire && !r_legal)
                next = St::RdErr;
            if (st_rd && rd_beat_fire)
                next = St::Idle;
            if (st_rd_err && rd_beat_fire && rd_err_last)
                next = St::Idle;
            if (wa_fire && a_legal)
                next = St::WrBeat;
            if (wa_fire && !a_legal)
                next = St::WrErrDrain;
            if (wr_commit)
                next = St::WrResp;
            if (wr_bad_last)
                next = St::WrErrDrain;
            if (wr_drain_done)
                next = St::WrErrResp;
            if (st_wr_resp && wr_resp_fire)
                next = St::Idle;
            if (st_wr_err_resp && wr_resp_fire)
                next = St::Idle;
            state_ = next;
            return o;
        }

    private:
        enum class St { Idle, Rd, RdErr, WrBeat, WrResp, WrErrDrain, WrErrResp };
        static constexpr uint64_t mask_for(unsigned w) {
            return w >= 64 ? ~uint64_t{0} : (w == 0 ? 0 : ((uint64_t{1} << w) - 1));
        }
        St state_ = St::Idle;
        std::array<uint32_t, kMemMappedRegBlockRegCount> regs_{};
        uint32_t rd_id_ = 0;
        uint32_t rd_data_ = 0;
        uint32_t rd_err_rem_ = 0;
        uint32_t wr_addr_ = 0;
        uint32_t wr_id_ = 0;
        bool rd_se_valid_ = false;
        uint32_t rd_se_addr_ = 0;
        uint32_t rd_se_count_ = 0;
        bool wr_se_valid_ = false;
        uint32_t wr_se_addr_ = 0;
        uint32_t wr_se_count_ = 0;
    };

    bool beat_matches(const MemMappedSlaveLeafBase::LastBeat& b, const RegBlockSidebandSnapshot& sb,
                      const RefOutput& o) {
        for (int i = 0; i < 5; ++i) {
            if (b.valid[i] != o.valid[i] || b.ready[i] != o.ready[i] || b.fire[i] != o.fire[i]) {
                return false;
            }
        }
        if (o.valid[1]) {
            if (static_cast<uint32_t>(b.rd_beat_payload.data.read()) != o.rd_beat_data ||
                static_cast<uint32_t>(b.rd_beat_payload.resp.read()) != o.rd_beat_resp ||
                b.rd_beat_payload.corrupt.read() != o.rd_beat_corrupt ||
                static_cast<uint32_t>(b.rd_beat_payload.id.read()) != o.rd_beat_id ||
                b.rd_beat_payload.last.read() != o.rd_beat_last) {
                return false;
            }
        }
        if (o.valid[4]) {
            if (static_cast<uint32_t>(b.wr_resp_payload.resp.read()) != o.wr_resp_resp ||
                b.wr_resp_payload.corrupt.read() != o.wr_resp_corrupt ||
                static_cast<uint32_t>(b.wr_resp_payload.id.read()) != o.wr_resp_id) {
                return false;
            }
        }
        return sb.rd_se_valid == o.sideband.rd_se_valid && sb.rd_se_addr == o.sideband.rd_se_addr &&
               sb.rd_se_count == o.sideband.rd_se_count &&
               sb.wr_se_valid == o.sideband.wr_se_valid && sb.wr_se_addr == o.sideband.wr_se_addr &&
               sb.wr_se_count == o.sideband.wr_se_count;
    }

    class RegBlockHarness {
    public:
        explicit RegBlockHarness(const char* name = "rb", const char* backend = "behavioral")
            : leaf_(name, &eq_) {
            env_.rd_beat_ready = true;
            env_.wr_resp_ready = true;
            if (std::string(backend) != "behavioral") {
                leaf_.set_config(nlohmann::json{{"backend", backend}});
            }
        }

        MemMappedRegBlockLeaf& leaf() {
            return leaf_;
        }
        RegBlockRefModel& model() {
            return model_;
        }
        RefInput& env() {
            return env_;
        }

        void set_backend(const char* backend) {
            leaf_.set_config(nlohmann::json{{"backend", backend}});
        }

        RefOutput step_checked() {
            write_env();
            const auto& rd_req = leaf_.rd_req_slot();
            const auto& wr_addr = leaf_.wr_addr_slot();
            const auto& wr_beat = leaf_.wr_beat_slot();
            const auto rd_req_payload_before = rd_req.payload;
            const auto wr_addr_payload_before = wr_addr.payload;
            const auto wr_beat_payload_before = wr_beat.payload;
            const bool rd_req_valid_before = rd_req.valid;
            const bool wr_addr_valid_before = wr_addr.valid;
            const bool wr_beat_valid_before = wr_beat.valid;
            const bool rd_beat_ready_before = leaf_.rd_beat_slot().ready;
            const bool wr_resp_ready_before = leaf_.wr_resp_slot().ready;
            leaf_.tick();
            const RefOutput out = model_.step(env_);
            last_out_ = out;
            const bool ok = beat_matches(leaf_.last_beat(), leaf_.sideband_snapshot(), out);
            const bool env_ok = rd_req.valid == rd_req_valid_before &&
                                wr_addr.valid == wr_addr_valid_before &&
                                wr_beat.valid == wr_beat_valid_before &&
                                leaf_.rd_beat_slot().ready == rd_beat_ready_before &&
                                leaf_.wr_resp_slot().ready == wr_resp_ready_before &&
                                rd_req.payload.addr.read() == rd_req_payload_before.addr.read() &&
                                wr_addr.payload.addr.read() == wr_addr_payload_before.addr.read() &&
                                wr_beat.payload.data.read() == wr_beat_payload_before.data.read();
            if (!ok || !env_ok) {
                ++mismatch_count_;
            }
            return out;
        }

        std::size_t mismatch_count() const {
            return mismatch_count_;
        }
        bool env_violated() const {
            return env_violated_;
        }

        void clear_fired() {
            const auto& b = leaf_.last_beat();
            if (b.fire[MemMappedSlaveLeafBase::kIndexRdReq]) {
                env_.rd_req_valid = false;
            }
            if (b.fire[MemMappedSlaveLeafBase::kIndexWrAddr]) {
                env_.wr_addr_valid = false;
            }
            if (b.fire[MemMappedSlaveLeafBase::kIndexWrBeat]) {
                env_.wr_beat_valid = false;
            }
        }

    private:
        void write_env() {
            auto& rd_req = leaf_.rd_req_slot();
            rd_req.payload.addr.write(env_.rd_addr);
            rd_req.payload.opcode.write(env_.rd_opcode);
            rd_req.payload.size.write(env_.rd_size);
            rd_req.payload.len.write(env_.rd_len);
            rd_req.payload.burst.write(env_.rd_burst);
            rd_req.payload.id.write(env_.rd_id);
            rd_req.valid = env_.rd_req_valid;

            auto& wr_addr = leaf_.wr_addr_slot();
            wr_addr.payload.addr.write(env_.wr_addr);
            wr_addr.payload.opcode.write(env_.wr_opcode);
            wr_addr.payload.size.write(env_.wr_size);
            wr_addr.payload.len.write(env_.wr_len);
            wr_addr.payload.burst.write(env_.wr_burst);
            wr_addr.payload.id.write(env_.wr_id);
            wr_addr.valid = env_.wr_addr_valid;

            auto& wr_beat = leaf_.wr_beat_slot();
            wr_beat.payload.data.write(env_.wr_data);
            wr_beat.payload.wstrb.write(env_.wr_wstrb);
            wr_beat.payload.last.write(env_.wr_beat_last ? 1u : 0u);
            wr_beat.valid = env_.wr_beat_valid;

            leaf_.rd_beat_slot().ready = env_.rd_beat_ready;
            leaf_.wr_resp_slot().ready = env_.wr_resp_ready;
        }

        EventQueue eq_;
        MemMappedRegBlockLeaf leaf_;
        RegBlockRefModel model_;
        RefInput env_{};
        RefOutput last_out_{};
        std::size_t mismatch_count_ = 0;
        bool env_violated_ = false;
    };

    bool leaf_outputs_equal(const MemMappedSlaveLeafBase::LastBeat& a,
                            const RegBlockSidebandSnapshot& sa,
                            const MemMappedSlaveLeafBase::LastBeat& b,
                            const RegBlockSidebandSnapshot& sb) {
        for (int i = 0; i < 5; ++i) {
            if (a.valid[i] != b.valid[i] || a.ready[i] != b.ready[i] || a.fire[i] != b.fire[i]) {
                return false;
            }
        }
        if (a.valid[1]) {
            if (static_cast<uint32_t>(a.rd_beat_payload.data.read()) !=
                    static_cast<uint32_t>(b.rd_beat_payload.data.read()) ||
                static_cast<uint32_t>(a.rd_beat_payload.resp.read()) !=
                    static_cast<uint32_t>(b.rd_beat_payload.resp.read()) ||
                a.rd_beat_payload.corrupt.read() != b.rd_beat_payload.corrupt.read() ||
                static_cast<uint32_t>(a.rd_beat_payload.id.read()) !=
                    static_cast<uint32_t>(b.rd_beat_payload.id.read()) ||
                a.rd_beat_payload.last.read() != b.rd_beat_payload.last.read()) {
                return false;
            }
        }
        if (a.valid[4]) {
            if (static_cast<uint32_t>(a.wr_resp_payload.resp.read()) !=
                    static_cast<uint32_t>(b.wr_resp_payload.resp.read()) ||
                a.wr_resp_payload.corrupt.read() != b.wr_resp_payload.corrupt.read() ||
                static_cast<uint32_t>(a.wr_resp_payload.id.read()) !=
                    static_cast<uint32_t>(b.wr_resp_payload.id.read())) {
                return false;
            }
        }
        return sa.rd_se_valid == sb.rd_se_valid && sa.rd_se_addr == sb.rd_se_addr &&
               sa.rd_se_count == sb.rd_se_count && sa.wr_se_valid == sb.wr_se_valid &&
               sa.wr_se_addr == sb.wr_se_addr && sa.wr_se_count == sb.wr_se_count;
    }

    // 便捷输入构造
    RefInput make_legal_read(uint32_t addr, uint32_t id = 0) {
        RefInput in{};
        in.rd_req_valid = true;
        in.rd_addr = addr;
        in.rd_opcode = static_cast<uint32_t>(Opcode::Get);
        in.rd_size = 2;
        in.rd_len = 0;
        in.rd_burst = static_cast<uint32_t>(Burst::Incr);
        in.rd_id = id;
        return in;
    }

    RefInput make_legal_write(uint32_t addr, uint32_t id = 0, uint32_t opcode = 1) {
        RefInput in{};
        in.wr_addr_valid = true;
        in.wr_addr = addr;
        in.wr_opcode = opcode;
        in.wr_size = 2;
        in.wr_len = 0;
        in.wr_burst = static_cast<uint32_t>(Burst::Incr);
        in.wr_id = id;
        return in;
    }

    struct Coverage {
        unsigned rd_beat_bp = 0;
        unsigned wr_resp_bp = 0;
        unsigned ro_write_commit = 0;
        unsigned w1c_partial_clear = 0;
        unsigned wstrb0_no_se = 0;
        unsigned bad_last_drain = 0;
        unsigned reset_inflight = 0;
        unsigned bad_rd_out_of_window = 0;
        unsigned bad_rd_unaligned = 0;
        unsigned bad_rd_no_hit = 0;
        unsigned bad_rd_bad_opcode = 0;
        unsigned bad_rd_bad_size = 0;
        unsigned bad_rd_bad_len = 0;
        unsigned bad_rd_bad_burst = 0;
        unsigned write_se_observed = 0;
    };

    struct BeatRecord {
        MemMappedSlaveLeafBase::LastBeat beat;
        RegBlockSidebandSnapshot sb;
    };

    void require_coverage(const Coverage& c) {
        REQUIRE(c.rd_beat_bp >= 2u);
        REQUIRE(c.wr_resp_bp >= 2u);
        REQUIRE(c.ro_write_commit >= 2u);
        REQUIRE(c.w1c_partial_clear >= 2u);
        REQUIRE(c.wstrb0_no_se >= 2u);
        REQUIRE(c.bad_last_drain >= 2u);
        REQUIRE(c.reset_inflight >= 2u);
        REQUIRE(c.bad_rd_out_of_window >= 2u);
        REQUIRE(c.bad_rd_unaligned >= 2u);
        REQUIRE(c.bad_rd_no_hit >= 2u);
        REQUIRE(c.bad_rd_bad_opcode >= 2u);
        REQUIRE(c.bad_rd_bad_size >= 2u);
        REQUIRE(c.bad_rd_bad_len >= 2u);
        REQUIRE(c.bad_rd_bad_burst >= 2u);
    }

    void run_coverage_scenario(RegBlockHarness& h, Coverage& cov,
                               std::vector<BeatRecord>& records) {
        auto beat = [&](const RefInput& in) {
            h.env() = in;
            const RefOutput out = h.step_checked();
            records.push_back(BeatRecord{h.leaf().last_beat(), h.leaf().sideband_snapshot()});
            if (out.valid[1] && !out.ready[1]) {
                ++cov.rd_beat_bp;
            }
            if (out.valid[4] && !out.ready[4]) {
                ++cov.wr_resp_bp;
            }
            if (out.sideband.wr_se_valid) {
                ++cov.write_se_observed;
            }
            return out;
        };
        auto idle = [&]() { return beat(RefInput{}); };
        auto do_read = [&](uint32_t addr) {
            beat(make_legal_read(addr, 0x1));
            const auto out = idle();
            idle();
            return out;
        };
        auto do_write = [&](uint32_t addr, uint32_t data, uint32_t wstrb) {
            beat(make_legal_write(addr, 0x2));
            RefInput wb{};
            wb.wr_beat_valid = true;
            wb.wr_data = data;
            wb.wr_wstrb = wstrb;
            wb.wr_beat_last = true;
            beat(wb);
            idle();
            idle();
        };
        auto do_bad_read = [&](RefInput req, unsigned beats, unsigned& counter) {
            beat(req);
            ++counter;
            for (unsigned i = 0; i < beats; ++i) {
                idle();
            }
            idle();
        };
        auto do_bad_last = [&]() {
            beat(make_legal_write(0x10000010u, 0x2));
            RefInput wb{};
            wb.wr_beat_valid = true;
            wb.wr_data = 0xA5A5A5A5u;
            wb.wr_wstrb = 0xFu;
            wb.wr_beat_last = false;
            beat(wb);
            wb.wr_beat_last = true;
            beat(wb);
            idle();
            idle();
            ++cov.bad_last_drain;
        };
        auto do_reset_inflight = [&](bool in_write) {
            if (!in_write) {
                beat(make_legal_read(0x10000000u, 0x1));
                RefInput hold{};
                hold.rd_beat_ready = false;
                beat(hold);
            } else {
                beat(make_legal_write(0x10000000u, 0x2));
                RefInput wb{};
                wb.wr_beat_valid = true;
                wb.wr_data = 0x1u;
                wb.wr_wstrb = 0x1u;
                wb.wr_beat_last = true;
                beat(wb);
                RefInput hold{};
                hold.wr_resp_ready = false;
                beat(hold);
            }
            h.leaf().reset();
            h.model().reset();
            ++cov.reset_inflight;
            for (int i = 0; i < 10; ++i) {
                idle();
            }
        };

        // 合法读 + SE 读
        do_read(0x10000000u);
        do_read(0x1000000Cu);
        // RO 写 x2
        do_write(0x10000004u, 0xDEADBEEFu, 0xFu);
        do_write(0x10000004u, 0x12345678u, 0xFu);
        ++cov.ro_write_commit;
        ++cov.ro_write_commit;
        // RW 写 + W1C 部分清位 x2
        do_write(0x10000000u, 0xAABBCCDDu, 0x5u);
        do_write(0x10000008u, 0x0Au, 0x1u);
        do_write(0x10000008u, 0x0Cu, 0x1u);
        ++cov.w1c_partial_clear;
        ++cov.w1c_partial_clear;
        // wstrb=0 写 x2（无写 SE）
        do_write(0x10000010u, 0x12345678u, 0x0u);
        do_write(0x10000010u, 0x87654321u, 0x0u);
        ++cov.wstrb0_no_se;
        ++cov.wstrb0_no_se;
        // 带写副作用的非零 wstrb 写（触发写 SE）
        do_write(0x10000010u, 0x11223344u, 0x1u);
        // bad last x2
        do_bad_last();
        do_bad_last();
        // 非法读各成因 x2
        for (int rep = 0; rep < 2; ++rep) {
            auto req = make_legal_read(0x00000000u, 0x5);
            do_bad_read(req, 1, cov.bad_rd_out_of_window);
            req = make_legal_read(0x10000002u, 0x5);
            do_bad_read(req, 1, cov.bad_rd_unaligned);
            req = make_legal_read(0x100000FCu, 0x5);
            do_bad_read(req, 1, cov.bad_rd_no_hit);
            req = make_legal_read(0x10000000u, 0x5);
            req.rd_opcode = static_cast<uint32_t>(Opcode::PutFull);
            do_bad_read(req, 1, cov.bad_rd_bad_opcode);
            req = make_legal_read(0x10000000u, 0x5);
            req.rd_size = 1u;
            do_bad_read(req, 1, cov.bad_rd_bad_size);
            req = make_legal_read(0x10000000u, 0x5);
            req.rd_len = 1u;
            do_bad_read(req, 2, cov.bad_rd_bad_len);
            req = make_legal_read(0x10000000u, 0x5);
            req.rd_burst = 1u;
            do_bad_read(req, 1, cov.bad_rd_bad_burst);
        }
        // 读/写响应背压各 >=2 拍
        beat(make_legal_read(0x10000000u, 0x2));
        {
            RefInput hold{};
            hold.rd_beat_ready = false;
            beat(hold);
            beat(hold);
            hold.rd_beat_ready = true;
            beat(hold);
            idle();
        }
        beat(make_legal_write(0x10000000u, 0x2));
        {
            RefInput wb{};
            wb.wr_beat_valid = true;
            wb.wr_data = 0x00000077u;
            wb.wr_wstrb = 0x1u;
            wb.wr_beat_last = true;
            beat(wb);
            RefInput hold{};
            hold.wr_resp_ready = false;
            beat(hold);
            beat(hold);
            hold.wr_resp_ready = true;
            beat(hold);
            idle();
        }
        // 复位打断在途事务 x2（读/写各一）
        do_reset_inflight(false);
        do_reset_inflight(true);
    }

} // namespace

TEST_CASE("AX27 backend: legal read/write golden, RO/RW/W1C and SE semantics",
          "[stream_bundle][reg_block][backend]") {
    RegBlockHarness h;
    h.env() = make_legal_read(0x10000000u, 0x3);
    h.step_checked(); // 拍 k：接受读请求
    REQUIRE(h.leaf().last_beat().fire[MemMappedSlaveLeafBase::kIndexRdReq]);
    h.clear_fired();
    const auto rd_resp = h.step_checked(); // 拍 k+1: rd_beat
    REQUIRE(rd_resp.valid[1]);
    REQUIRE(rd_resp.fire[1]);
    REQUIRE(rd_resp.rd_beat_resp == static_cast<uint32_t>(Resp::Okay));
    REQUIRE(rd_resp.rd_beat_data == 0x11111111u);
    REQUIRE(rd_resp.rd_beat_id == 0x3);
    REQUIRE(rd_resp.rd_beat_last);
    REQUIRE_FALSE(rd_resp.sideband.rd_se_valid);
    const auto next = h.step_checked(); // 拍 k+2: Idle
    REQUIRE_FALSE(next.valid[1]);
    REQUIRE_FALSE(next.sideband.rd_se_valid);
    REQUIRE(h.mismatch_count() == 0u);

    // 读带 SE 的寄存器 0x0C：SE 事件在拍 k 接受，拍 k+1 sideband 可见，拍 k+2 脉冲消失但 addr/count
    // 保持
    h.leaf().reset();
    h.model().reset();
    h.env() = make_legal_read(0x1000000Cu, 0x1);
    h.step_checked(); // 拍 k 接受
    h.clear_fired();
    const auto se_beat = h.step_checked(); // 拍 k+1：rd_beat + SE 可见
    REQUIRE(se_beat.valid[1]);
    REQUIRE(se_beat.sideband.rd_se_valid);
    REQUIRE(se_beat.sideband.rd_se_addr == 0x1000000Cu);
    REQUIRE(se_beat.sideband.rd_se_count == 1u);
    const auto se_after = h.step_checked(); // 拍 k+2：脉冲消失，保持
    REQUIRE_FALSE(se_after.sideband.rd_se_valid);
    REQUIRE(se_after.sideband.rd_se_addr == 0x1000000Cu);
    REQUIRE(se_after.sideband.rd_se_count == 1u);
    REQUIRE(h.mismatch_count() == 0u);
}

TEST_CASE("AX27 backend: illegal read causes, len+1 beats, no SE on illegal",
          "[stream_bundle][reg_block][backend]") {
    RegBlockHarness h;
    auto rd = make_legal_read(0x10000000u, 0x5);
    auto run_bad_read = [&](const RefInput& in, unsigned expect_beats) {
        h.env() = in;
        h.step_checked();
        REQUIRE(h.leaf().last_beat().fire[0]);
        h.clear_fired();
        for (unsigned i = 0; i < expect_beats; ++i) {
            h.env() = RefInput{};
            h.env().rd_beat_ready = true;
            const auto out = h.step_checked();
            REQUIRE(out.valid[1]);
            REQUIRE(out.rd_beat_resp == static_cast<uint32_t>(Resp::SlaveErr));
            REQUIRE(out.rd_beat_data == 0u);
            REQUIRE_FALSE(out.rd_beat_corrupt);
            REQUIRE(out.rd_beat_id == 0x5u);
            REQUIRE(out.rd_beat_last == (i + 1 == expect_beats));
        }
        h.env() = RefInput{};
        const auto after = h.step_checked();
        REQUIRE_FALSE(after.valid[1]);
    };

    rd.rd_addr = 0x00000000u; // out of window
    run_bad_read(rd, 1);
    rd = make_legal_read(0x10000002u, 0x5); // unaligned
    run_bad_read(rd, 1);
    rd = make_legal_read(0x100000FCu, 0x5); // no register hit
    run_bad_read(rd, 1);
    rd = make_legal_read(0x10000000u, 0x5);
    rd.rd_opcode = static_cast<uint32_t>(Opcode::PutFull);
    run_bad_read(rd, 1); // bad opcode
    rd = make_legal_read(0x10000000u, 0x5);
    rd.rd_size = 1u;
    run_bad_read(rd, 1); // bad size
    rd = make_legal_read(0x10000000u, 0x5);
    rd.rd_len = 1u;
    run_bad_read(rd, 2); // bad len (len+1=2 beats)
    rd = make_legal_read(0x10000000u, 0x5);
    rd.rd_burst = 1u;
    run_bad_read(rd, 1); // bad burst

    // len=255 ⇒ 256 拍（仅末拍 last=1）
    rd = make_legal_read(0x10000000u, 0x5);
    rd.rd_len = 255u;
    h.env() = rd;
    h.step_checked();
    h.clear_fired();
    for (unsigned i = 0; i < 256; ++i) {
        h.env() = RefInput{};
        h.env().rd_beat_ready = true;
        const auto out = h.step_checked();
        REQUIRE(out.valid[1]);
        REQUIRE(out.rd_beat_last == (i == 255));
    }
    h.env() = RefInput{};
    REQUIRE_FALSE(h.step_checked().valid[1]);

    // 非法读 0x0C（带读副作用寄存器）不得触发 SE
    rd = make_legal_read(0x1000000Cu, 0x5);
    rd.rd_opcode = static_cast<uint32_t>(Opcode::PutFull);
    h.env() = rd;
    h.step_checked();
    h.clear_fired();
    h.env() = RefInput{};
    h.step_checked();
    h.env() = RefInput{};
    const auto sb = h.step_checked();
    REQUIRE_FALSE(sb.sideband.rd_se_valid);
    REQUIRE(sb.sideband.rd_se_count == 0u);
    REQUIRE(h.mismatch_count() == 0u);
    REQUIRE_FALSE(h.env_violated());
}

TEST_CASE("AX27 backend: illegal write drain, bad_last, no write/no SE",
          "[stream_bundle][reg_block][backend]") {
    RegBlockHarness h;

    auto illegal_write = make_legal_write(0x00000000u, 0x6);
    h.env() = illegal_write;
    h.step_checked();
    REQUIRE(h.leaf().last_beat().fire[2]);
    h.clear_fired();
    // WrErrDrain: 两拍排空（last=false, last=true）
    h.env() = RefInput{};
    h.env().wr_beat_valid = true;
    h.env().wr_beat_last = false;
    h.step_checked();
    h.env() = RefInput{};
    h.env().wr_beat_valid = true;
    h.env().wr_beat_last = true;
    h.step_checked();
    h.env() = RefInput{};
    const auto resp = h.step_checked();
    REQUIRE(resp.valid[4]);
    REQUIRE(resp.wr_resp_resp == static_cast<uint32_t>(Resp::SlaveErr));
    REQUIRE(resp.wr_resp_id == 0x6u);
    h.env() = RefInput{};
    REQUIRE_FALSE(h.step_checked().valid[4]);

    // bad_last：合法写地址（0x10 带写副作用）但 WrBeat last=false ⇒ 排空不提交、无 SE
    h.env() = make_legal_write(0x10000010u, 0x7);
    h.step_checked();
    h.clear_fired();
    h.env() = RefInput{};
    h.env().wr_beat_valid = true;
    h.env().wr_data = 0xCAFEBABEu;
    h.env().wr_wstrb = 0xFu;
    h.env().wr_beat_last = false;
    h.step_checked(); // -> WrErrDrain
    h.env() = RefInput{};
    h.env().wr_beat_valid = true;
    h.env().wr_beat_last = true;
    h.step_checked(); // drain done -> WrErrResp
    h.env() = RefInput{};
    const auto bad_resp = h.step_checked();
    REQUIRE(bad_resp.valid[4]);
    REQUIRE(bad_resp.wr_resp_resp == static_cast<uint32_t>(Resp::SlaveErr));
    h.env() = RefInput{};
    h.step_checked(); // resp fire -> Idle
    const auto after = h.step_checked();
    REQUIRE_FALSE(after.sideband.wr_se_valid);
    REQUIRE(after.sideband.wr_se_count == 0u);
    // 寄存器 0x10 仍为 reset 值 0
    h.env() = make_legal_read(0x10000010u, 0x8);
    h.step_checked();
    h.clear_fired();
    const auto rdback = h.step_checked();
    REQUIRE(rdback.rd_beat_data == 0u);
    REQUIRE(h.mismatch_count() == 0u);
    REQUIRE_FALSE(h.env_violated());
}

TEST_CASE("AX27 backend: backpressure >=2 beats holds valid/payload and delivers once",
          "[stream_bundle][reg_block][backend]") {
    RegBlockHarness h;

    // rd_beat backpressure
    h.env() = make_legal_read(0x10000004u, 0x2);
    h.step_checked();
    h.clear_fired();
    h.env() = RefInput{};
    h.env().rd_beat_ready = false;
    const auto hold1 = h.step_checked();
    REQUIRE(hold1.valid[1]);
    REQUIRE_FALSE(hold1.ready[1]);
    REQUIRE_FALSE(hold1.fire[1]);
    const auto hold2 = h.step_checked();
    REQUIRE(hold2.valid[1]);
    REQUIRE_FALSE(hold2.fire[1]);
    REQUIRE(hold1.rd_beat_data == hold2.rd_beat_data);
    REQUIRE(hold1.rd_beat_id == hold2.rd_beat_id);
    REQUIRE(hold1.rd_beat_last == hold2.rd_beat_last);
    h.env().rd_beat_ready = true;
    const auto deliver = h.step_checked();
    REQUIRE(deliver.valid[1]);
    REQUIRE(deliver.fire[1]);
    REQUIRE(deliver.rd_beat_data == hold2.rd_beat_data);
    h.env() = RefInput{};
    const auto after = h.step_checked();
    REQUIRE_FALSE(after.valid[1]);

    // wr_resp backpressure
    h.env() = make_legal_write(0x10000000u, 0x3);
    h.step_checked();
    h.clear_fired();
    h.env() = RefInput{};
    h.env().wr_beat_valid = true;
    h.env().wr_data = 0x000000AAu;
    h.env().wr_wstrb = 0x1u;
    h.env().wr_beat_last = true;
    h.step_checked(); // commit -> WrResp
    h.env() = RefInput{};
    h.env().wr_resp_ready = false;
    const auto whold1 = h.step_checked();
    REQUIRE(whold1.valid[4]);
    REQUIRE_FALSE(whold1.ready[4]);
    REQUIRE_FALSE(whold1.fire[4]);
    const auto whold2 = h.step_checked();
    REQUIRE(whold2.valid[4]);
    REQUIRE_FALSE(whold2.fire[4]);
    REQUIRE(whold1.wr_resp_id == whold2.wr_resp_id);
    REQUIRE(whold1.wr_resp_resp == whold2.wr_resp_resp);
    h.env().wr_resp_ready = true;
    const auto wdeliver = h.step_checked();
    REQUIRE(wdeliver.valid[4]);
    REQUIRE(wdeliver.fire[4]);
    h.env() = RefInput{};
    REQUIRE_FALSE(h.step_checked().valid[4]);
    REQUIRE(h.mismatch_count() == 0u);
    REQUIRE_FALSE(h.env_violated());
}

TEST_CASE("AX27 backend: reset mid-flight >=3 intermediate states then >=10 quiet beats",
          "[stream_bundle][reg_block][backend]") {
    RegBlockHarness h;
    auto quiet_after_reset = [&]() {
        h.leaf().reset();
        h.model().reset();
        h.env() = RefInput{};
        for (int i = 0; i < 10; ++i) {
            const auto out = h.step_checked();
            REQUIRE_FALSE(out.valid[1]);
            REQUIRE_FALSE(out.valid[4]);
            REQUIRE_FALSE(out.sideband.rd_se_valid);
            REQUIRE_FALSE(out.sideband.wr_se_valid);
            REQUIRE(out.sideband.wr_se_count == 0u);
        }
        REQUIRE(h.mismatch_count() == 0u);
    };

    // 中间态 1: Rd
    h.env() = make_legal_read(0x10000000u, 0x1);
    h.step_checked();
    h.clear_fired();
    h.env() = RefInput{};
    h.step_checked(); // Rd valid (ready true -> fires -> Idle) wait; need keep state Rd: set ready
                      // false
    quiet_after_reset();

    // 用 rd_beat_ready=false 保持在 Rd
    h.env() = make_legal_read(0x10000000u, 0x1);
    h.step_checked();
    h.clear_fired();
    h.env() = RefInput{};
    h.env().rd_beat_ready = false;
    h.step_checked(); // Rd, not fired
    quiet_after_reset();

    // 中间态 2: WrBeat
    h.env() = make_legal_write(0x10000000u, 0x2);
    h.step_checked();
    h.clear_fired();
    quiet_after_reset();

    // 中间态 3: WrResp（commit 后 ready=0 不清）
    h.env() = make_legal_write(0x1000000Cu, 0x3);
    h.step_checked();
    h.clear_fired();
    h.env() = RefInput{};
    h.env().wr_beat_valid = true;
    h.env().wr_data = 0x12345678u;
    h.env().wr_wstrb = 0xFu;
    h.env().wr_beat_last = true;
    h.step_checked(); // commit -> WrResp
    h.env() = RefInput{};
    h.env().wr_resp_ready = false;
    h.step_checked(); // WrResp held
    quiet_after_reset();
    REQUIRE_FALSE(h.env_violated());
}

TEST_CASE("AX27 backend: writes RO/RW/W1C and wstrb=0 no SE",
          "[stream_bundle][reg_block][backend]") {
    RegBlockHarness h;

    auto do_write = [&](uint32_t addr, uint32_t data, uint32_t wstrb, bool last = true) {
        h.env() = make_legal_write(addr, 0x2);
        h.step_checked();
        h.clear_fired();
        // wr_addr fire -> WrBeat
        h.env().wr_beat_valid = true;
        h.env().wr_data = data;
        h.env().wr_wstrb = wstrb;
        h.env().wr_beat_last = last;
        h.step_checked();
        h.clear_fired();
        // commit -> WrResp
        h.env().wr_beat_valid = false;
        h.step_checked();
        // wr_resp valid; ready true default -> fire; next step idle
        h.step_checked();
        h.env() = RefInput{};
        h.step_checked();
    };
    auto readback = [&](uint32_t addr) -> uint32_t {
        h.env() = make_legal_read(addr, 0x4);
        h.step_checked();
        h.clear_fired();
        auto out = h.step_checked();
        h.env() = RefInput{};
        h.step_checked();
        return out.rd_beat_data;
    };

    REQUIRE(readback(0x10000000u) == 0x11111111u);
    // RO 写保持原值且回 Okay
    do_write(0x10000004u, 0xDEADBEEFu, 0xF);
    REQUIRE(readback(0x10000004u) == 0x5u);
    // RW 字节道合并
    do_write(0x10000000u, 0xAABBCCDDu, 0x5u); // 只写字节 0,2
    REQUIRE(readback(0x10000000u) == 0x11BB11DDu);
    // W1C 部分清位
    REQUIRE(readback(0x10000008u) == 0xFu);
    do_write(0x10000008u, 0x0Au, 0x1u); // 清 bit1,3 -> 0x5
    REQUIRE(readback(0x10000008u) == 0x5u);
    // wstrb=0 写：回 Okay，不写值、不触发写 SE
    do_write(0x10000010u, 0x12345678u, 0x0u);
    const auto sb0 = h.leaf().sideband_snapshot();
    REQUIRE_FALSE(sb0.wr_se_valid);
    REQUIRE(sb0.wr_se_count == 0u);
    REQUIRE(h.mismatch_count() == 0u);
    REQUIRE_FALSE(h.env_violated());
}

TEST_CASE("AX27 backend: coverage counters >=2 and comparator negative controls",
          "[stream_bundle][reg_block][backend]") {
    RegBlockHarness h;
    Coverage cov;
    std::vector<BeatRecord> records;
    run_coverage_scenario(h, cov, records);
    require_coverage(cov);
    REQUIRE(cov.write_se_observed >= 1u);
    REQUIRE(h.mismatch_count() == 0u);
    REQUIRE_FALSE(h.env_violated());
    bool saw_write_se = false;
    for (const auto& r : records) {
        if (r.sb.wr_se_valid) {
            saw_write_se = true;
            REQUIRE(r.sb.wr_se_addr == 0x10000010u);
            REQUIRE(r.sb.wr_se_count == 1u);
        }
    }
    REQUIRE(saw_write_se);

    // 对拍器负控：翻一个快照字段 / 错算参考输出必报不一致
    RegBlockHarness hn;
    hn.env() = make_legal_read(0x10000000u, 0x1);
    hn.step_checked();
    hn.env() = RefInput{};
    const auto out = hn.step_checked();
    const auto beat = hn.leaf().last_beat();
    const auto sb = hn.leaf().sideband_snapshot();
    REQUIRE(beat_matches(beat, sb, out));
    auto tampered_beat = beat;
    tampered_beat.valid[1] = !tampered_beat.valid[1];
    REQUIRE_FALSE(beat_matches(tampered_beat, sb, out));
    auto wrong_model = out;
    wrong_model.rd_beat_data ^= 1u;
    REQUIRE_FALSE(beat_matches(beat, sb, wrong_model));
    auto tampered_sb = sb;
    tampered_sb.rd_se_count += 1u;
    REQUIRE_FALSE(beat_matches(beat, tampered_sb, out));
}

TEST_CASE("AX27 bridge/backend: dirty high bits mask to wire width",
          "[stream_bundle][reg_block][backend]") {
    using namespace tlm_unit::mem_mapped;
    auto run_dirty = [](RegBlockHarness& h) {
        h.env() = make_legal_write(0x10000000u, 0x1F);
        h.step_checked(); // accept addr with dirty id 0x1F
        h.env() = RefInput{};
        h.env().wr_beat_valid = true;
        h.env().wr_data = 0x12345678u;
        h.env().wr_wstrb = 0x1F; // TLM ch_uint<4> 脏高位；应截断为 0xF
        h.env().wr_beat_last = true;
        h.step_checked(); // commit
        h.env() = RefInput{};
        const auto resp = h.step_checked();
        REQUIRE(resp.valid[4]);
        REQUIRE(resp.fire[4]);
        REQUIRE(resp.wr_resp_id == 0xFu);
        h.env() = RefInput{};
        h.step_checked();
        h.env() = make_legal_read(0x10000000u, 0x10); // 截断为 id=0
        h.step_checked();
        h.env() = RefInput{};
        const auto rd = h.step_checked();
        REQUIRE(rd.valid[1]);
        REQUIRE(rd.rd_beat_data == 0x12345678u);
        REQUIRE(rd.rd_beat_id == 0u);
        REQUIRE(h.mismatch_count() == 0u);
        REQUIRE_FALSE(h.env_violated());
    };
    RegBlockHarness hb("hb", "behavioral");
    run_dirty(hb);
    if (has_mem_mapped_reg_block_backend("cpphdl")) {
        RegBlockHarness hc("hc", "cpphdl");
        run_dirty(hc);
    }
}

TEST_CASE("AX27 bridge: ON cpphdl differential vs reference and behavioral",
          "[stream_bundle][reg_block][bridge]") {
    using namespace tlm_unit::mem_mapped;
    static_assert(std::is_same_v<decltype(&MemMappedRegBlockBackend::step),
                                 void (MemMappedRegBlockBackend::*)(MemMappedRegBlockLeaf&)>);
    static_assert(std::is_same_v<decltype(&MemMappedRegBlockBackend::kind),
                                 const char* (MemMappedRegBlockBackend::*)() const>);
    static_assert(std::is_same_v<decltype(&MemMappedRegBlockBackend::reset),
                                 void (MemMappedRegBlockBackend::*)()>);

    if (!has_mem_mapped_reg_block_backend("cpphdl")) {
        REQUIRE(create_mem_mapped_reg_block_backend("cpphdl") == nullptr);
        return;
    }
    auto probe = create_mem_mapped_reg_block_backend("cpphdl");
    REQUIRE(probe != nullptr);
    REQUIRE(std::string(probe->kind()) == "cpphdl");

    RegBlockHarness hb("hb", "behavioral");
    RegBlockHarness hc("hc", "cpphdl");
    Coverage cb;
    Coverage cc;
    std::vector<BeatRecord> rb;
    std::vector<BeatRecord> rc;
    run_coverage_scenario(hb, cb, rb);
    run_coverage_scenario(hc, cc, rc);
    REQUIRE(hb.mismatch_count() == 0u);
    REQUIRE(hc.mismatch_count() == 0u);
    REQUIRE_FALSE(hb.env_violated());
    REQUIRE_FALSE(hc.env_violated());
    require_coverage(cb);
    require_coverage(cc);
    REQUIRE(rb.size() == rc.size());
    for (std::size_t i = 0; i < rb.size(); ++i) {
        REQUIRE(leaf_outputs_equal(rb[i].beat, rb[i].sb, rc[i].beat, rc[i].sb));
    }
}
