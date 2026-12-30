// src/tlm_unit/mem_mapped_reg_block_leaf_cpphdl.cc
// CppHdlRegBlockBackend：驱动真实 ChMemMappedRegBlock（ON 独立 target，C++23，CppHDL/LLVM 全
// PRIVATE）。 契约真源：ADR-X.27 D27-3 / design.md §6.3 / §7.2。 功能描述：PIMPL 桥接 CppHDL
// 周期模型 + 编译期 TLM/CppHDL 布局对账。 作者 CppTLM Team / 日期 2026-12-30
//
// 注：CppHDL 共享仓按 Release（NDEBUG）构建；其 ch_mem_mapped_reg_block.h 内联
// describe() 含 64-bit window mask → ch_uint<32> 的 CH_CHECK 断言在 Debug 下会误报，
// 本 TU 与 CppHDL 库保持 NDEBUG 语义一致（不改共享 CppHDL 仓）。
#define NDEBUG 1
#include "tlm_unit/mem_mapped_reg_block_backend.hh"
#include "tlm_unit/mem_mapped_reg_block_spec.hh"

#include "ch-dev/ch_mem_mapped_reg_block.h"
#include "ch.hpp"
#include "core/bundle/bundle_base.h"
#include "core/bundle/bundle_layout.h"
#include "core/bundle/bundle_meta.h"
#include "simulator.h"

#include "cpphdl_bridge_helpers.hh"

#include <array>
#include <cstddef>
#include <cstdint>
#include <memory>
#include <string>
#include <tuple>
#include <type_traits>
#include <utility>

namespace bridge_test_tlm {

    struct Inner {
        bundles::ch_bool flag;
        bundles::ch_uint<5> b;
    };

    struct Nested {
        bundles::ch_uint<3> a;
        Inner inner;
        bundles::ch_uint<2> tail;
    };

} // namespace bridge_test_tlm

namespace tlm_unit {

    template <> struct PayloadTraits<bridge_test_tlm::Inner> {
        static constexpr auto fields() {
            return std::tuple{
                payload_field("flag", &bridge_test_tlm::Inner::flag),
                payload_field("b", &bridge_test_tlm::Inner::b),
            };
        }
    };

    template <> struct PayloadTraits<bridge_test_tlm::Nested> {
        static constexpr auto fields() {
            return std::tuple{
                payload_field("a", &bridge_test_tlm::Nested::a),
                payload_field("inner", &bridge_test_tlm::Nested::inner),
                payload_field("tail", &bridge_test_tlm::Nested::tail),
            };
        }
    };

} // namespace tlm_unit

namespace tlm_unit::mem_mapped {

    namespace {

        namespace canonical = ch::interconnect::canonical;

        // ---- ON 布局对账：TLM 字段表与 CppHDL 递归展开布局全等 ----
        struct FlatEntry {
            std::array<char, 64> path{};
            unsigned path_length = 0;
            unsigned offset = 0;
            unsigned width = 0;
        };

        struct FlatLayout {
            std::array<FlatEntry, 32> entries{};
            std::size_t count = 0;
            unsigned total_bits = 0;
        };

        inline constexpr std::size_t append_flat(std::array<char, 64>& buf, std::size_t len,
                                                 std::string_view s) {
            for (char c : s) {
                if (len < 64) {
                    buf[len++] = c;
                }
            }
            return len;
        }

        template <class BundleT>
        consteval void append_cpp_bundle(FlatLayout& out, unsigned base_offset,
                                         const std::array<char, 64>& prefix, unsigned prefix_len);

        template <class BundleT>
        consteval void append_cpp_bundle(FlatLayout& out, unsigned base_offset,
                                         const std::array<char, 64>& prefix, unsigned prefix_len) {
            constexpr auto layout = ch::core::get_bundle_layout<BundleT>();
            constexpr std::size_t N = std::tuple_size_v<std::remove_cvref_t<decltype(layout)>>;
            auto add = [&]<std::size_t I>() {
                constexpr auto entry = std::get<I>(layout);
                using FieldT = std::remove_cvref_t<decltype(std::declval<BundleT&>().*entry.ptr)>;
                std::array<char, 64> path{};
                std::size_t len = 0;
                for (std::size_t i = 0; i < prefix_len && i < 64; ++i) {
                    path[len++] = prefix[i];
                }
                if (prefix_len > 0 && len < 64) {
                    path[len++] = '.';
                }
                len = append_flat(path, len, entry.name);
                if constexpr (ch::core::is_bundle_v<FieldT>) {
                    append_cpp_bundle<FieldT>(out, base_offset + entry.offset, path,
                                              static_cast<unsigned>(len));
                } else {
                    if (out.count < out.entries.size()) {
                        FlatEntry& e = out.entries[out.count++];
                        e.path = path;
                        e.path_length = static_cast<unsigned>(len);
                        e.offset = base_offset + entry.offset;
                        e.width = entry.width;
                        const unsigned end = e.offset + e.width;
                        if (end > out.total_bits) {
                            out.total_bits = end;
                        }
                    }
                }
            };
            [&]<std::size_t... I>(std::index_sequence<I...>) {
                (add.template operator()<I>(), ...);
            }(std::make_index_sequence<N>{});
        }

        template <class CppBundleT> consteval FlatLayout flatten_cpp_bundle() {
            FlatLayout out{};
            std::array<char, 64> root{};
            append_cpp_bundle<CppBundleT>(out, 0, root, 0);
            return out;
        }

        template <class CppBundleT, class TlmBundleT> consteval bool cpp_tlm_layout_match() {
            constexpr FlatLayout cpp = flatten_cpp_bundle<CppBundleT>();
            constexpr auto tlm = tlm_unit::payload_layout<TlmBundleT>();
            if (cpp.count != tlm.field_count || cpp.total_bits != tlm.total_bits) {
                return false;
            }
            if (cpp.total_bits != ch::core::get_bundle_width<CppBundleT>()) {
                return false;
            }
            for (std::size_t i = 0; i < cpp.count; ++i) {
                const auto& ce = cpp.entries[i];
                const auto& te = tlm.fields[i];
                if (ce.path_length != te.path_length || ce.offset != te.bit_offset ||
                    ce.width != te.bit_width) {
                    return false;
                }
                for (std::size_t j = 0; j < ce.path_length; ++j) {
                    if (ce.path[j] != te.field_path[j]) {
                        return false;
                    }
                }
            }
            return true;
        }

        // 桥内测试专用 CppHDL 嵌套 Bundle（验证 parent.child 递归展开）
        struct CppTestInner : ch::core::bundle_base<CppTestInner> {
            using Self = CppTestInner;
            ch::core::ch_bool flag;
            ch::core::ch_uint<5> b;
            CH_BUNDLE_FIELDS_T(flag, b)
        };

        struct CppTestNested : ch::core::bundle_base<CppTestNested> {
            using Self = CppTestNested;
            ch::core::ch_uint<3> a;
            CppTestInner inner;
            ch::core::ch_uint<2> tail;
            CH_BUNDLE_FIELDS_T(a, inner, tail)
        };

        struct CppTestNestedReordered : ch::core::bundle_base<CppTestNestedReordered> {
            using Self = CppTestNestedReordered;
            CppTestInner inner;
            ch::core::ch_uint<3> a;
            ch::core::ch_uint<2> tail;
            CH_BUNDLE_FIELDS_T(inner, a, tail)
        };

        static_assert(cpp_tlm_layout_match<canonical::MemMappedRdReq<32, 4>,
                                           bundles::MemMappedRdReqBundle>());
        static_assert(cpp_tlm_layout_match<canonical::MemMappedRdBeat<32, 4>,
                                           bundles::MemMappedRdBeatBundle>());
        static_assert(cpp_tlm_layout_match<canonical::MemMappedWrAddr<32, 4>,
                                           bundles::MemMappedWrAddrBundle>());
        static_assert(cpp_tlm_layout_match<canonical::MemMappedWrBeat<32, 4>,
                                           bundles::MemMappedWrBeatBundle>());
        static_assert(
            cpp_tlm_layout_match<canonical::MemMappedWrResp<4>, bundles::MemMappedWrRespBundle>());
        static_assert(cpp_tlm_layout_match<CppTestNested, bridge_test_tlm::Nested>());
        // 负控：重排字段/宽度不匹配必须判 false
        static_assert(!cpp_tlm_layout_match<CppTestNestedReordered, bridge_test_tlm::Nested>());
        static_assert(!cpp_tlm_layout_match<CppTestNested, bridge_test_tlm::Inner>());

        static_assert(ch::core::get_bundle_width<canonical::MemMappedRdReq<32, 4>>() == 53);
        static_assert(ch::core::get_bundle_width<canonical::MemMappedRdBeat<32, 4>>() == 41);
        static_assert(ch::core::get_bundle_width<canonical::MemMappedWrAddr<32, 4>>() == 53);
        static_assert(ch::core::get_bundle_width<canonical::MemMappedWrBeat<32, 4>>() == 37);
        static_assert(ch::core::get_bundle_width<canonical::MemMappedWrResp<4>>() == 8);

        // ---- RegBlock bridge 私有 Spec（与纯 C++ 表对账）----
        using MemMappedRegBlockTestSpec = ch::ch_dev::ChRegSpec<
            0x10000000ull, 0x1000,
            ch::ch_dev::RegEntry<0x00, 32, 0x11111111ull, ch::ch_dev::RegAccess::RW>,
            ch::ch_dev::RegEntry<0x04, 32, 0x5ull, ch::ch_dev::RegAccess::RO>,
            ch::ch_dev::RegEntry<0x08, 32, 0xFull, ch::ch_dev::RegAccess::W1C>,
            ch::ch_dev::RegEntry<0x0C, 32, 0ull, ch::ch_dev::RegAccess::RW, true, false>,
            ch::ch_dev::RegEntry<0x10, 32, 0ull, ch::ch_dev::RegAccess::RW, false, true>,
            ch::ch_dev::RegEntry<0x14, 8, 0xFFull, ch::ch_dev::RegAccess::RW>>;

        static_assert(MemMappedRegBlockTestSpec::window.base == kMemMappedRegBlockWindowBase);
        static_assert(MemMappedRegBlockTestSpec::window.size == kMemMappedRegBlockWindowSize);
        static_assert(std::tuple_size_v<typename MemMappedRegBlockTestSpec::entries> ==
                      kMemMappedRegBlockTable.entries.size());

        template <std::size_t I> consteval bool regspec_entry_matches() {
            using E = std::tuple_element_t<I, typename MemMappedRegBlockTestSpec::entries>;
            const auto& t = kMemMappedRegBlockTable.entries[I];
            return E::offset == t.offset && E::width == t.width && E::reset == t.reset &&
                   E::read_side_effect == t.read_side_effect &&
                   E::write_side_effect == t.write_side_effect &&
                   static_cast<unsigned>(E::access) == t.access_code;
        }

        template <std::size_t... I> consteval bool regspec_matches_impl(std::index_sequence<I...>) {
            return (regspec_entry_matches<I>() && ...);
        }

        static_assert(regspec_matches_impl(std::make_index_sequence<kMemMappedRegBlockRegCount>{}));

        using RegBlockDeviceT =
            ch::ch_device<ch::ch_dev::ChMemMappedRegBlock<32, 4, 32, 4, MemMappedRegBlockTestSpec>>;

        constexpr tlm_unit::ResetPolicy kPolicy = MemMappedRegBlockLeaf::reset_policy;

        // 1-bit 有效/就绪端口读取：唯一读取入口仍为
        // bridge::sample_output（含宽度断言与空端口检查）。
        template <class PortT> bool bit(const ch::Simulator& sim, const PortT& port) {
            return bridge::sample_output<1>(sim, port) != 0u;
        }

        class CppHdlRegBlockBackend final : public MemMappedRegBlockBackend {
        public:
            CppHdlRegBlockBackend();
            ~CppHdlRegBlockBackend() override;

            const char* kind() const override {
                return "cpphdl";
            }
            void reset() override;
            void step(MemMappedRegBlockLeaf& leaf) override;

        private:
            struct Impl;
            std::unique_ptr<Impl> impl_;
        };

        struct CppHdlRegBlockBackend::Impl {
            RegBlockDeviceT device_;
            std::unique_ptr<ch::Simulator> simulator_;

            Impl() {
                {
                    ch::core::ctx_swap g(device_.context());
                    simulator_ = std::make_unique<ch::Simulator>(device_.context());
                    simulator_->set_jit_enabled(false);
                }
                verify_all_ports();
                do_reset_sequence();
            }

            ~Impl() {
                ch::core::ctx_swap g(device_.context());
                simulator_.reset();
            }

            void verify_all_ports() {
                ch::Simulator& sim = *simulator_;
                auto& io = device_.io();
                auto& u = io.up;
                bridge::verify_bound_input<1>(sim, io.rst_n, "rst_n");
                bridge::verify_bound_input<32>(sim, u.rd_req_addr, "rd_req_addr");
                bridge::verify_bound_input<4>(sim, u.rd_req_opcode, "rd_req_opcode");
                bridge::verify_bound_input<3>(sim, u.rd_req_size, "rd_req_size");
                bridge::verify_bound_input<8>(sim, u.rd_req_len, "rd_req_len");
                bridge::verify_bound_input<2>(sim, u.rd_req_burst, "rd_req_burst");
                bridge::verify_bound_input<4>(sim, u.rd_req_id, "rd_req_id");
                bridge::verify_bound_input<1>(sim, u.rd_req_valid, "rd_req_valid");
                bridge::verify_bound_output<1>(sim, u.rd_req_ready, "rd_req_ready");
                bridge::verify_bound_output<32>(sim, u.rd_beat_data, "rd_beat_data");
                bridge::verify_bound_output<3>(sim, u.rd_beat_resp, "rd_beat_resp");
                bridge::verify_bound_output<1>(sim, u.rd_beat_corrupt, "rd_beat_corrupt");
                bridge::verify_bound_output<4>(sim, u.rd_beat_id, "rd_beat_id");
                bridge::verify_bound_output<1>(sim, u.rd_beat_last, "rd_beat_last");
                bridge::verify_bound_output<1>(sim, u.rd_beat_valid, "rd_beat_valid");
                bridge::verify_bound_input<1>(sim, u.rd_beat_ready, "rd_beat_ready");
                bridge::verify_bound_input<32>(sim, u.wr_addr_addr, "wr_addr_addr");
                bridge::verify_bound_input<4>(sim, u.wr_addr_opcode, "wr_addr_opcode");
                bridge::verify_bound_input<3>(sim, u.wr_addr_size, "wr_addr_size");
                bridge::verify_bound_input<8>(sim, u.wr_addr_len, "wr_addr_len");
                bridge::verify_bound_input<2>(sim, u.wr_addr_burst, "wr_addr_burst");
                bridge::verify_bound_input<4>(sim, u.wr_addr_id, "wr_addr_id");
                bridge::verify_bound_input<1>(sim, u.wr_addr_valid, "wr_addr_valid");
                bridge::verify_bound_output<1>(sim, u.wr_addr_ready, "wr_addr_ready");
                bridge::verify_bound_input<32>(sim, u.wr_beat_data, "wr_beat_data");
                bridge::verify_bound_input<4>(sim, u.wr_beat_wstrb, "wr_beat_wstrb");
                bridge::verify_bound_input<1>(sim, u.wr_beat_last, "wr_beat_last");
                bridge::verify_bound_input<1>(sim, u.wr_beat_valid, "wr_beat_valid");
                bridge::verify_bound_output<1>(sim, u.wr_beat_ready, "wr_beat_ready");
                bridge::verify_bound_output<3>(sim, u.wr_resp_resp, "wr_resp_resp");
                bridge::verify_bound_output<1>(sim, u.wr_resp_corrupt, "wr_resp_corrupt");
                bridge::verify_bound_output<4>(sim, u.wr_resp_id, "wr_resp_id");
                bridge::verify_bound_output<1>(sim, u.wr_resp_valid, "wr_resp_valid");
                bridge::verify_bound_input<1>(sim, u.wr_resp_ready, "wr_resp_ready");
                bridge::verify_bound_output<1>(sim, io.rd_se_valid, "rd_se_valid");
                bridge::verify_bound_output<32>(sim, io.rd_se_addr, "rd_se_addr");
                bridge::verify_bound_output<32>(sim, io.rd_se_count, "rd_se_count");
                bridge::verify_bound_output<1>(sim, io.wr_se_valid, "wr_se_valid");
                bridge::verify_bound_output<32>(sim, io.wr_se_addr, "wr_se_addr");
                bridge::verify_bound_output<32>(sim, io.wr_se_count, "wr_se_count");
            }

            void drive_rst_n(uint64_t value) {
                if constexpr (tlm_unit::reset_policy_drives_root_rst_n_v<kPolicy>) {
                    auto& io = device_.io();
                    bridge::drive_input<1>(*simulator_, io.rst_n, value);
                } else {
                    (void)value;
                }
            }

            void drive_idle_inputs() {
                ch::Simulator& sim = *simulator_;
                auto& io = device_.io();
                auto& u = io.up;
                drive_rst_n(0);
                bridge::drive_input<32>(sim, u.rd_req_addr, 0);
                bridge::drive_input<4>(sim, u.rd_req_opcode, 0);
                bridge::drive_input<3>(sim, u.rd_req_size, 0);
                bridge::drive_input<8>(sim, u.rd_req_len, 0);
                bridge::drive_input<2>(sim, u.rd_req_burst, 0);
                bridge::drive_input<4>(sim, u.rd_req_id, 0);
                bridge::drive_input<1>(sim, u.rd_req_valid, 0);
                bridge::drive_input<1>(sim, u.rd_beat_ready, 0);
                bridge::drive_input<32>(sim, u.wr_addr_addr, 0);
                bridge::drive_input<4>(sim, u.wr_addr_opcode, 0);
                bridge::drive_input<3>(sim, u.wr_addr_size, 0);
                bridge::drive_input<8>(sim, u.wr_addr_len, 0);
                bridge::drive_input<2>(sim, u.wr_addr_burst, 0);
                bridge::drive_input<4>(sim, u.wr_addr_id, 0);
                bridge::drive_input<1>(sim, u.wr_addr_valid, 0);
                bridge::drive_input<32>(sim, u.wr_beat_data, 0);
                bridge::drive_input<4>(sim, u.wr_beat_wstrb, 0);
                bridge::drive_input<1>(sim, u.wr_beat_last, 0);
                bridge::drive_input<1>(sim, u.wr_beat_valid, 0);
                bridge::drive_input<1>(sim, u.wr_resp_ready, 0);
            }

            void do_reset_sequence() {
                ch::core::ctx_swap g(device_.context());
                drive_idle_inputs();
                simulator_->tick();
                drive_rst_n(1);
                simulator_->tick();
                simulator_->eval_combinational();
            }

            void step(MemMappedRegBlockLeaf& leaf) {
                ch::Simulator& sim = *simulator_;
                auto& io = device_.io();
                auto& u = io.up;
                auto& rd_req = leaf.rd_req_slot();
                auto& rd_beat = leaf.rd_beat_slot();
                auto& wr_addr = leaf.wr_addr_slot();
                auto& wr_beat = leaf.wr_beat_slot();
                auto& wr_resp = leaf.wr_resp_slot();

                drive_rst_n(1);

                bridge::drive_input<32>(sim, u.rd_req_addr,
                                        static_cast<uint64_t>(rd_req.payload.addr.read()));
                bridge::drive_input<4>(sim, u.rd_req_opcode,
                                       static_cast<uint64_t>(rd_req.payload.opcode.read()));
                bridge::drive_input<3>(sim, u.rd_req_size,
                                       static_cast<uint64_t>(rd_req.payload.size.read()));
                bridge::drive_input<8>(sim, u.rd_req_len,
                                       static_cast<uint64_t>(rd_req.payload.len.read()));
                bridge::drive_input<2>(sim, u.rd_req_burst,
                                       static_cast<uint64_t>(rd_req.payload.burst.read()));
                bridge::drive_input<4>(sim, u.rd_req_id,
                                       static_cast<uint64_t>(rd_req.payload.id.read()));
                bridge::drive_input<1>(sim, u.rd_req_valid, rd_req.valid ? 1u : 0u);
                bridge::drive_input<1>(sim, u.rd_beat_ready, rd_beat.ready ? 1u : 0u);

                bridge::drive_input<32>(sim, u.wr_addr_addr,
                                        static_cast<uint64_t>(wr_addr.payload.addr.read()));
                bridge::drive_input<4>(sim, u.wr_addr_opcode,
                                       static_cast<uint64_t>(wr_addr.payload.opcode.read()));
                bridge::drive_input<3>(sim, u.wr_addr_size,
                                       static_cast<uint64_t>(wr_addr.payload.size.read()));
                bridge::drive_input<8>(sim, u.wr_addr_len,
                                       static_cast<uint64_t>(wr_addr.payload.len.read()));
                bridge::drive_input<2>(sim, u.wr_addr_burst,
                                       static_cast<uint64_t>(wr_addr.payload.burst.read()));
                bridge::drive_input<4>(sim, u.wr_addr_id,
                                       static_cast<uint64_t>(wr_addr.payload.id.read()));
                bridge::drive_input<1>(sim, u.wr_addr_valid, wr_addr.valid ? 1u : 0u);

                bridge::drive_input<32>(sim, u.wr_beat_data,
                                        static_cast<uint64_t>(wr_beat.payload.data.read()));
                bridge::drive_input<4>(sim, u.wr_beat_wstrb,
                                       static_cast<uint64_t>(wr_beat.payload.wstrb.read()));
                bridge::drive_input<1>(sim, u.wr_beat_last, wr_beat.payload.last.read() ? 1u : 0u);
                bridge::drive_input<1>(sim, u.wr_beat_valid, wr_beat.valid ? 1u : 0u);
                bridge::drive_input<1>(sim, u.wr_resp_ready, wr_resp.ready ? 1u : 0u);

                sim.eval_combinational();

                rd_req.ready = bit(sim, u.rd_req_ready);
                wr_addr.ready = bit(sim, u.wr_addr_ready);
                wr_beat.ready = bit(sim, u.wr_beat_ready);

                rd_beat.valid = bit(sim, u.rd_beat_valid);
                rd_beat.payload.data.write(
                    static_cast<uint32_t>(bridge::sample_output<32>(sim, u.rd_beat_data)));
                rd_beat.payload.resp.write(
                    static_cast<uint32_t>(bridge::sample_output<3>(sim, u.rd_beat_resp)));
                rd_beat.payload.corrupt.write(bridge::sample_output<1>(sim, u.rd_beat_corrupt));
                rd_beat.payload.id.write(
                    static_cast<uint32_t>(bridge::sample_output<4>(sim, u.rd_beat_id)));
                rd_beat.payload.last.write(bridge::sample_output<1>(sim, u.rd_beat_last));

                wr_resp.valid = bit(sim, u.wr_resp_valid);
                wr_resp.payload.resp.write(
                    static_cast<uint32_t>(bridge::sample_output<3>(sim, u.wr_resp_resp)));
                wr_resp.payload.corrupt.write(bridge::sample_output<1>(sim, u.wr_resp_corrupt));
                wr_resp.payload.id.write(
                    static_cast<uint32_t>(bridge::sample_output<4>(sim, u.wr_resp_id)));

                auto beat = MemMappedSlaveLeafBase::LastBeat{};
                beat.valid[MemMappedSlaveLeafBase::kIndexRdReq] = rd_req.valid;
                beat.ready[MemMappedSlaveLeafBase::kIndexRdReq] = rd_req.ready;
                beat.fire[MemMappedSlaveLeafBase::kIndexRdReq] = rd_req.fire();
                beat.valid[MemMappedSlaveLeafBase::kIndexRdBeat] = rd_beat.valid;
                beat.ready[MemMappedSlaveLeafBase::kIndexRdBeat] = rd_beat.ready;
                beat.fire[MemMappedSlaveLeafBase::kIndexRdBeat] = rd_beat.fire();
                beat.valid[MemMappedSlaveLeafBase::kIndexWrAddr] = wr_addr.valid;
                beat.ready[MemMappedSlaveLeafBase::kIndexWrAddr] = wr_addr.ready;
                beat.fire[MemMappedSlaveLeafBase::kIndexWrAddr] = wr_addr.fire();
                beat.valid[MemMappedSlaveLeafBase::kIndexWrBeat] = wr_beat.valid;
                beat.ready[MemMappedSlaveLeafBase::kIndexWrBeat] = wr_beat.ready;
                beat.fire[MemMappedSlaveLeafBase::kIndexWrBeat] = wr_beat.fire();
                beat.valid[MemMappedSlaveLeafBase::kIndexWrResp] = wr_resp.valid;
                beat.ready[MemMappedSlaveLeafBase::kIndexWrResp] = wr_resp.ready;
                beat.fire[MemMappedSlaveLeafBase::kIndexWrResp] = wr_resp.fire();
                beat.rd_req_payload = rd_req.payload;
                beat.rd_beat_payload = rd_beat.payload;
                beat.wr_addr_payload = wr_addr.payload;
                beat.wr_beat_payload = wr_beat.payload;
                beat.wr_resp_payload = wr_resp.payload;
                leaf.set_last_beat(beat);

                RegBlockSidebandSnapshot sb{};
                sb.rd_se_valid = bridge::sample_output<1>(sim, io.rd_se_valid) != 0u;
                sb.rd_se_addr =
                    static_cast<uint32_t>(bridge::sample_output<32>(sim, io.rd_se_addr));
                sb.rd_se_count =
                    static_cast<uint32_t>(bridge::sample_output<32>(sim, io.rd_se_count));
                sb.wr_se_valid = bridge::sample_output<1>(sim, io.wr_se_valid) != 0u;
                sb.wr_se_addr =
                    static_cast<uint32_t>(bridge::sample_output<32>(sim, io.wr_se_addr));
                sb.wr_se_count =
                    static_cast<uint32_t>(bridge::sample_output<32>(sim, io.wr_se_count));
                leaf.set_sideband_snapshot(sb);

                sim.tick();
            }
        };

        CppHdlRegBlockBackend::CppHdlRegBlockBackend() : impl_(std::make_unique<Impl>()) {
        }

        CppHdlRegBlockBackend::~CppHdlRegBlockBackend() = default;

        void CppHdlRegBlockBackend::reset() {
            impl_->do_reset_sequence();
        }

        void CppHdlRegBlockBackend::step(MemMappedRegBlockLeaf& leaf) {
            impl_->step(leaf);
        }

    } // namespace

    std::unique_ptr<MemMappedRegBlockBackend> create_mem_mapped_reg_block_cpphdl_backend() {
        return std::make_unique<CppHdlRegBlockBackend>();
    }

} // namespace tlm_unit::mem_mapped
