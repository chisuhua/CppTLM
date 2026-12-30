// src/tlm_unit/cpphdl_bridge_helpers.hh
// ON 桥私有 header-only 帮助层：fail-closed 输入驱动/输出采样/归属自检/复位策略。
// 契约真源：ADR-X.27 D27-3 / design.md §5。
// ⛔ 不进 include/ 公共头；仅 ON 桥 target 编译（CppHDL 类型全在此私有边界内）。
// 作者 CppTLM Team / 日期 2026-12-30
#ifndef TLM_UNIT_CPPHDL_BRIDGE_HELPERS_HH
#define TLM_UNIT_CPPHDL_BRIDGE_HELPERS_HH

#include "ch.hpp"
#include "simulator.h"

#include "tlm_unit/interface_channel.hh"

#include <cstdint>
#include <stdexcept>
#include <string>
#include <type_traits>

namespace tlm_unit::bridge {

    constexpr uint64_t mask_to_width(uint64_t value, unsigned bits) noexcept {
        if (bits == 0) {
            return 0;
        }
        if (bits >= 64) {
            return value;
        }
        return value & ((uint64_t{1} << bits) - 1u);
    }

    namespace detail {

        template <class T>
        constexpr uint64_t masked_for_port(uint64_t value) noexcept {
            if constexpr (std::is_same_v<T, ch::core::ch_bool>) {
                return value != 0 ? 1ull : 0ull;
            } else {
                return mask_to_width(value, ch::core::ch_width_v<T>);
            }
        }

        template <class T>
        struct always_false : std::false_type {};

        template <unsigned ExpectedBits, class T>
        constexpr void check_port_width_asserts() {
            static_assert(ch::core::ch_width_v<T> <= 64 && ExpectedBits <= 64,
                          "cpphdl_bridge: port width exceeds 64 bits");
            static_assert(ch::core::ch_width_v<T> == ExpectedBits,
                          "cpphdl_bridge: port width mismatch");
        }

        template <unsigned ExpectedBits, class PortT>
        inline void verify_node(const ch::Simulator& sim, const PortT& port,
                                const char* label) {
            const std::string where =
                label != nullptr ? label : "<unnamed>";
            const auto* node = port.impl();
            if (node == nullptr || node->size() != ExpectedBits) {
                throw std::runtime_error(
                    "cpphdl_bridge: port is not registered in simulator data_map: " + where);
            }
            const auto& dm = sim.data_map();
            const auto it = dm.find(node->id());
            if (it == dm.end() || it->second.bitwidth() != ExpectedBits) {
                throw std::runtime_error(
                    "cpphdl_bridge: port is not registered in simulator data_map: " + where);
            }
        }

    }  // namespace detail

    template <unsigned ExpectedBits, class T>
    inline void drive_input(ch::Simulator& sim, const ch::core::ch_in<T>& port,
                            uint64_t value) {
        detail::check_port_width_asserts<ExpectedBits, T>();
        const uint64_t masked = detail::masked_for_port<T>(value);
        sim.set_input_value(port, masked);
    }

    template <unsigned ExpectedBits, class T>
    inline void drive_input(ch::Simulator& sim, const ch::core::ch_out<T>& port,
                            uint64_t value) {
        static_assert(detail::always_false<T>::value,
                      "cpphdl_bridge: output port passed to input helper");
        (void)sim;
        (void)port;
        (void)value;
    }

    template <unsigned ExpectedBits, class T>
    inline uint64_t sample_output(const ch::Simulator& sim, const ch::core::ch_out<T>& port) {
        detail::check_port_width_asserts<ExpectedBits, T>();
        const auto* node = port.impl();
        if (node == nullptr) {
            throw std::runtime_error("cpphdl_bridge: port is null");
        }
        return static_cast<uint64_t>(sim.get_port_value(port));
    }

    template <unsigned ExpectedBits, class T>
    inline void verify_bound_input(const ch::Simulator& sim, const ch::core::ch_in<T>& port,
                                   const char* label) {
        detail::check_port_width_asserts<ExpectedBits, T>();
        detail::verify_node<ExpectedBits, ch::core::ch_in<T>>(sim, port, label);
    }

    template <unsigned ExpectedBits, class T>
    inline void verify_bound_output(const ch::Simulator& sim, const ch::core::ch_out<T>& port,
                                    const char* label) {
        detail::check_port_width_asserts<ExpectedBits, T>();
        detail::verify_node<ExpectedBits, ch::core::ch_out<T>>(sim, port, label);
    }

}  // namespace tlm_unit::bridge

#endif  // TLM_UNIT_CPPHDL_BRIDGE_HELPERS_HH
