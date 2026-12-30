// include/tlm_unit/interface_channel.hh
// 业务接口视图：Dir 为方向/单写者唯一真源，Role 仅编译期 tag；flip_view 只互补通道方向。
// 契约真源：docs/adr/ADR-X.27-business-interface-bundle-and-cpphdl-bridge.md D27-1(b)。
// 命名空间：全局 tlm_unit。无任何 CppHDL 类型依赖。
// 作者 CppTLM Team / 日期 2026-12-30
#ifndef TLM_UNIT_INTERFACE_CHANNEL_HH
#define TLM_UNIT_INTERFACE_CHANNEL_HH

#include <cstddef>
#include <string_view>
#include <tuple>
#include <type_traits>

namespace tlm_unit {

enum class Dir { In, Out };
enum class Role { Initiator, Target, Master = Initiator, Slave = Target };

template <class PayloadT, Dir D>
struct ChannelDesc {
    using payload_type = PayloadT;
    static constexpr Dir dir = D;
};

template <class... Channels>
struct InterfaceView {
    using channels = std::tuple<Channels...>;
    static constexpr std::size_t channel_count = sizeof...(Channels);
};

template <class Ch>
struct FlipChannel;

template <class PayloadT, Dir D>
struct FlipChannel<ChannelDesc<PayloadT, D>> {
    using type = ChannelDesc<PayloadT, (D == Dir::In ? Dir::Out : Dir::In)>;
};

template <class Ch>
using flip_channel_t = typename FlipChannel<Ch>::type;

template <class View>
struct FlipView;

template <class... Channels>
struct FlipView<InterfaceView<Channels...>> {
    using type = InterfaceView<flip_channel_t<Channels>...>;
    static_assert(std::is_same_v<InterfaceView<flip_channel_t<flip_channel_t<Channels>>...>,
                                 InterfaceView<Channels...>>,
                  "tlm_unit::interface_channel: flip_view must be an involution");
};

template <class View>
using flip_view_t = typename FlipView<View>::type;

template <class View>
constexpr flip_view_t<View> flip_view(View) noexcept {
    return {};
}

template <Role R, class View>
struct RoleView {
    using view = View;
    static constexpr Role role = R;
};

struct SidebandSpec {
    std::string_view name;
    Dir dir;
    unsigned bit_width;
};

enum class ResetPolicy { RootRstNActiveLow, NoRootReset };

template <ResetPolicy P>
struct ResetPolicyTraits;

template <>
struct ResetPolicyTraits<ResetPolicy::RootRstNActiveLow> {
    static constexpr bool drives_root_rst_n = true;
    static constexpr bool active_low = true;
};

template <>
struct ResetPolicyTraits<ResetPolicy::NoRootReset> {
    static constexpr bool drives_root_rst_n = false;
    static constexpr bool active_low = false;
};

template <ResetPolicy P>
inline constexpr bool reset_policy_drives_root_rst_n_v =
    ResetPolicyTraits<P>::drives_root_rst_n;

template <class DeviceLike>
using DeviceResetPolicy = ResetPolicyTraits<DeviceLike::reset_policy>;

}  // namespace tlm_unit

#endif  // TLM_UNIT_INTERFACE_CHANNEL_HH
