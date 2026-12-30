// include/tlm_unit/interface_bundle.hh
// 业务接口 Bundle：POD payload 约定 + 显式编译期字段描述表 + 独立于 sizeof 的 wire 位布局。
// 契约真源：docs/adr/ADR-X.27-business-interface-bundle-and-cpphdl-bridge.md D27-1 / D27-5。
// 命名空间：全局 tlm_unit（与 StreamBundleLeafBase 同域）。无任何 CppHDL 类型依赖。
// 作者 CppTLM Team / 日期 2026-12-30
#ifndef TLM_UNIT_INTERFACE_BUNDLE_HH
#define TLM_UNIT_INTERFACE_BUNDLE_HH

#include "bundles/cpphdl_types.hh"

#include <array>
#include <cstddef>
#include <cstdint>
#include <span>
#include <string_view>
#include <tuple>
#include <type_traits>
#include <utility>

namespace tlm_unit {

inline constexpr std::size_t kMaxPayloadFields = 32;
inline constexpr std::size_t kMaxPayloadPathChars = 64;

template <class T>
struct is_payload_leaf : std::false_type {};
template <unsigned W>
struct is_payload_leaf<bundles::ch_uint<W>> : std::true_type {};
template <>
struct is_payload_leaf<bundles::ch_bool> : std::true_type {};

template <class T>
inline constexpr bool is_payload_leaf_v = is_payload_leaf<std::remove_cvref_t<T>>::value;

template <class T>
concept PayloadLeaf = is_payload_leaf_v<T>;

template <class Owner, class FieldT>
struct PayloadFieldDesc {
    std::string_view name;
    FieldT Owner::* member;
};

template <class Owner, class FieldT>
constexpr PayloadFieldDesc<Owner, FieldT> payload_field(std::string_view name,
                                                        FieldT Owner::* member) {
    return {name, member};
}

/// 每个业务 payload 必须显式特化；主模板无定义（不做反射兜底）。
template <class PayloadT>
struct PayloadTraits;

template <class PayloadT>
concept NestedPayload = requires {
    PayloadTraits<std::remove_cvref_t<PayloadT>>::fields();
};

template <class T>
concept PayloadFieldType = is_payload_leaf_v<T> || NestedPayload<T>;

template <class T>
struct PayloadLeafWidth;
template <unsigned W>
struct PayloadLeafWidth<bundles::ch_uint<W>> {
    static constexpr unsigned value = W;
};
template <>
struct PayloadLeafWidth<bundles::ch_bool> {
    static constexpr unsigned value = 1;
};

template <class T>
inline constexpr unsigned payload_leaf_width_v = PayloadLeafWidth<std::remove_cvref_t<T>>::value;

struct PayloadFieldLayout {
    std::array<char, kMaxPayloadPathChars> field_path{};
    unsigned path_length = 0;
    unsigned bit_offset = 0;
    unsigned bit_width = 0;
    bool is_bool = false;
};

struct PayloadLayout {
    std::array<PayloadFieldLayout, kMaxPayloadFields> fields{};
    std::size_t field_count = 0;
    unsigned total_bits = 0;
};

static_assert(std::is_trivially_copyable_v<PayloadFieldLayout> &&
              std::is_standard_layout_v<PayloadFieldLayout>,
              "tlm_unit::interface_bundle: PayloadFieldLayout must be POD");
static_assert(std::is_trivially_copyable_v<PayloadLayout> &&
              std::is_standard_layout_v<PayloadLayout>,
              "tlm_unit::interface_bundle: PayloadLayout must be POD");

struct PayloadLayoutGoldenEntry {
    std::string_view field_path;
    unsigned bit_offset;
    unsigned bit_width;
};

struct PayloadLayoutGolden {
    std::span<const PayloadLayoutGoldenEntry> fields;
    unsigned total_bits;
};

constexpr std::string_view payload_field_path(const PayloadFieldLayout& field) noexcept {
    const std::size_t n = field.path_length < kMaxPayloadPathChars
                              ? field.path_length
                              : kMaxPayloadPathChars - 1;
    return std::string_view(field.field_path.data(), n);
}

namespace detail {

template <class T>
inline constexpr bool always_false_v = false;

constexpr std::size_t append_component(std::array<char, kMaxPayloadPathChars>& buf,
                                       std::size_t len, std::string_view part) {
    for (char c : part) {
        if (len < kMaxPayloadPathChars) {
            buf[len++] = c;
        }
    }
    return len;
}

constexpr std::size_t append_dot(std::array<char, kMaxPayloadPathChars>& buf, std::size_t len) {
    if (len > 0 && len < kMaxPayloadPathChars) {
        buf[len++] = '.';
    }
    return len;
}

template <class Owner, class FieldT>
constexpr void layout_descriptor(PayloadLayout& out, unsigned& bit_offset,
                                 const std::array<char, kMaxPayloadPathChars>& prefix,
                                 std::size_t prefix_len, const PayloadFieldDesc<Owner, FieldT>& desc);

template <class FieldT>
constexpr void layout_named_field(PayloadLayout& out, unsigned& bit_offset,
                                  const std::array<char, kMaxPayloadPathChars>& prefix,
                                  std::size_t prefix_len, std::string_view name) {
    using Bare = std::remove_cvref_t<FieldT>;
    static_assert(PayloadFieldType<Bare>,
                  "tlm_unit::interface_bundle: unsupported payload field type");
    std::array<char, kMaxPayloadPathChars> path{};
    std::size_t len = 0;
    for (std::size_t i = 0; i < prefix_len && i < kMaxPayloadPathChars; ++i) {
        path[len++] = prefix[i];
    }
    if (prefix_len > 0) {
        len = append_dot(path, len);
    }
    len = append_component(path, len, name);

    if constexpr (PayloadLeaf<Bare>) {
        if (out.field_count < kMaxPayloadFields) {
            PayloadFieldLayout& f = out.fields[out.field_count++];
            for (std::size_t i = 0; i < len && i < kMaxPayloadPathChars; ++i) {
                f.field_path[i] = path[i];
            }
            f.field_path[len < kMaxPayloadPathChars ? len : kMaxPayloadPathChars - 1] = '\0';
            f.path_length = static_cast<unsigned>(len);
            f.bit_offset = bit_offset;
            f.bit_width = payload_leaf_width_v<Bare>;
            f.is_bool = std::is_same_v<Bare, bundles::ch_bool>;
            bit_offset += f.bit_width;
        }
    } else {
        auto child_fields = PayloadTraits<Bare>::fields();
        std::apply(
            [&](const auto&... desc) {
                (layout_descriptor(out, bit_offset, path, len, desc), ...);
            },
            child_fields);
    }
}

template <class Owner, class FieldT>
constexpr void layout_descriptor(PayloadLayout& out, unsigned& bit_offset,
                                 const std::array<char, kMaxPayloadPathChars>& prefix,
                                 std::size_t prefix_len, const PayloadFieldDesc<Owner, FieldT>& desc) {
    (void)desc.member;
    layout_named_field<FieldT>(out, bit_offset, prefix, prefix_len, desc.name);
}

template <class PayloadT>
constexpr PayloadLayout build_payload_layout() {
    using Bare = std::remove_cvref_t<PayloadT>;
    static_assert(NestedPayload<Bare>,
                  "tlm_unit::interface_bundle: missing PayloadTraits specialization");
    PayloadLayout out{};
    unsigned bit_offset = 0;
    std::array<char, kMaxPayloadPathChars> root{};
    auto fields = PayloadTraits<Bare>::fields();
    std::apply(
        [&](const auto&... desc) {
            (layout_descriptor(out, bit_offset, root, 0, desc), ...);
        },
        fields);
    out.total_bits = bit_offset;
    return out;
}

}  // namespace detail

template <class PayloadT>
constexpr PayloadLayout payload_layout() {
    constexpr PayloadLayout layout = detail::build_payload_layout<PayloadT>();
    static_assert(layout.field_count <= kMaxPayloadFields,
                  "tlm_unit::interface_bundle: too many payload fields");
    return layout;
}

template <class PayloadT>
constexpr unsigned payload_total_bits() {
    return payload_layout<PayloadT>().total_bits;
}

constexpr bool payload_layout_matches(const PayloadLayout& actual,
                                      const PayloadLayoutGolden& golden) noexcept {
    if (actual.total_bits != golden.total_bits) {
        return false;
    }
    if (actual.field_count != golden.fields.size()) {
        return false;
    }
    for (std::size_t i = 0; i < actual.field_count; ++i) {
        const PayloadFieldLayout& af = actual.fields[i];
        const PayloadLayoutGoldenEntry& gf = golden.fields[i];
        if (payload_field_path(af) != gf.field_path) {
            return false;
        }
        if (af.bit_offset != gf.bit_offset || af.bit_width != gf.bit_width) {
            return false;
        }
    }
    return true;
}

}  // namespace tlm_unit

#endif  // TLM_UNIT_INTERFACE_BUNDLE_HH
