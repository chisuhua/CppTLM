# Design: 业务接口 Bundle 抽象与 CppHDL RegBlock 桥接契约

> **change**: `cpptlm-tlm-unit-stream-bundle-leaf-generalization`
> **决策真源**: `docs/adr/ADR-X.27-business-interface-bundle-and-cpphdl-bridge.md`（D27-1~D27-5 / V27-1~V27-8）
> **前置基线**: `baseline-snapshot.md`（P0 冻结面 sha256 / OFF ctest 既有失败集 / CppHDL 跨仓快照）
> **范围白名单**: ADR-X.27 D27-5（新增 9 文件 + 允许改动的既有文件/部位）

## 1. Context

ADR-X.26 首刀已交付 `StreamBundleLeafBase`（L1）+ `MemMappedSlaveLeafBase`（L2）+ `MemMappedRamLeaf`（L3）+ `MemMappedBackend` + CppHDL RAM 桥，但业务接口 Bundle 仍是与 canonical 耦合的扁平 POD，桥接 `.cc` 逐字段手写。ADR-X.27 已拍板：

- 业务 Bundle = POD payload + 显式编译期字段描述表 + `Dir` 真源 / `Role` 编译期视图 + 独立于 `sizeof` 的 wire 位布局；
- 不复用 CppHDL `bundle_base`/`serialize()` 作 TLM 接口；只以 `get_bundle_layout`/`get_bundle_width`/`__bundle_fields` 作编译期对账真源；
- CppHDL IP 驱动走「编译期 per-family adapter + 共享 fail-closed 桥帮助层」，新增第二真实组件 `ChMemMappedRegBlock`；
- 新公共头统一 C++23，`cpptlm_stream_bundle_leaf` 的 target 标准声明改为 `cxx_std_23`，原 5 个 MemMapped 公共头与 C++17 探针保留；
- D2 canonical 对齐并入本 change 首里程碑（仅 `mem_mapped_ram_leaf_cpphdl.cc` 匿名 namespace 追加断言 + doc21 §3.1 口径）。

本文件锁定实现符号、头归属、字段语义、三方实现关系与 AC 载体；与 `proposal.md` 冲突时以 `proposal.md` + ADR-X.27 为准。

## 2. Goals / Non-Goals

### Goals

1. 新增 5 个 C++23 公共头，提供可组合 payload 字段表、wire 位布局、方向/`Role` 视图、`ResetPolicy` 与 `sideband_snapshot()` 契约。
2. 新增 `MemMappedRegBlockLeaf`（复用冻结 L2）+ 非模板 `MemMappedRegBlockBackend` + 独立工厂；OFF 默认 behavioral，ON 真实 `ChMemMappedRegBlock` 端到端。
3. 共享桥帮助头 `src/tlm_unit/cpphdl_bridge_helpers.hh` 固化 fail-closed 输入驱动/输出采样/归属自检/复位策略/上下文生命周期。
4. D2：补齐 canonical 已建模编码值断言、未建模 opcode/burst 冲突自由断言、字段布局断言与 doc21 §3.1 分层真源口径。
5. 独立测试可执行文件 `cpptlm_stream_bundle_reg_block_tests`（`[stream_bundle][reg_block]`），覆盖 AC-1~AC-8。

### Non-Goals（严格不实现）

- 通用 variadic 槽模板（`StreamLeafBase<N, PayloadT>`）、跨接口组扁平通道下标空间、多接口聚合（`MemMappedFabric`/DCache/ICache `up+down`）；
- 通用 `pack_words/unpack_words`、`layout_id` 手工版本、>64-bit 多字 packed 桥接；
- proto 族（APB/AXI4-Lite）、`ch-cpu` 通用 Stream 族、跨进程 ABI/版本协商；
- 不改 `include/tlm_unit/{stream_bundle_leaf,mem_mapped_backend,mem_mapped_leaf,mem_mapped_ram_leaf}.hh`、`include/bundles/mem_mapped_bundles_tlm.hh`、`src/tlm_unit/mem_mapped_ram_leaf.cc`、`test/test_stream_bundle_mem_mapped.cc`；
- 不改 5 个既有 `MemMapped*Bundle` struct 字段布局 / `Opcode`/`Resp`/`Burst` 枚举成员集合；
- 不改 `ADR-X.26` 正文/V26 区段（既有 2026-12-30 `## Status Update` 原样保留）、已归档首刀 change、共享 CppHDL 仓；
- 不改 `include/bundles/AGENTS.md`、`docs/adr/README.md`。

> **`interface_channel.hh` 的 variadic 边界**：仅用于**纯编译期元数据视图**（`InterfaceView<ChannelDesc<PayloadT, Dir>...>`），不得定义槽存储、运行期通道容器或 `StreamLeafBase<N, PayloadT>`；因此 `EXT-AC-2` 的 `N=0`/`tuple_size_v`/`extent_v` variadic 子项不触发（`doc21:234/237` 前提为「若抽公共槽模板」）。

## 3. 文件清单与归属

### 3.1 新增文件（严格按 ADR-X.27 D27-5 白名单）

| 文件 | 归属 | 职责 |
|---|---|---|
| `include/tlm_unit/interface_bundle.hh` | 公共 C++23 头 | `PayloadTraits` 契约、字段描述符、递归位布局、golden 比较 |
| `include/tlm_unit/interface_channel.hh` | 公共 C++23 头 | `Dir`/`Role`/`ChannelDesc`/`InterfaceView`/`flip_view`、`SidebandSpec`、`ResetPolicy` traits |
| `include/tlm_unit/mem_mapped_reg_block_spec.hh` | 公共 C++23 头（纯 C++，无 CppHDL） | `RegBlockSpecEntry` / `MemMappedRegBlockTable` / `kMemMappedRegBlockTable` / window 常量 |
| `include/tlm_unit/mem_mapped_reg_block_leaf.hh` | 公共 C++23 头 | `MemMappedRegBlockLeaf`、`RegBlockSidebandSnapshot`、5 流 `InterfaceView`、5 个既有 Bundle 的 `PayloadTraits` 特化、sideband specs |
| `include/tlm_unit/mem_mapped_reg_block_backend.hh` | 公共 C++23 头 | 非模板 `MemMappedRegBlockBackend` 接口 + 查询/工厂声明 |
| `src/tlm_unit/cpphdl_bridge_helpers.hh` | **ON 桥私有**（header-only inline；`src/` 首例私有 `.hh`，根 `AGENTS.md` 记录豁免） | CppHDL 端口 fail-closed 驱动/采样/归属自检/复位策略/上下文 RAII |
| `src/tlm_unit/mem_mapped_reg_block_leaf.cc` | 非桥接叶子库源 | RegBlock behavioral backend + L3 `MemMappedRegBlockLeaf` 实现 + 条件工厂表 |
| `src/tlm_unit/mem_mapped_reg_block_leaf_cpphdl.cc` | ON 桥源（PIMPL） | 真实 `ChMemMappedRegBlock` 驱动 + `MemMappedRegBlockTestSpec` + ON 布局/TLM 对账 |
| `test/test_stream_bundle_reg_block.cc` | 测试 | `[stream_bundle][reg_block]` 全部用例 + 独立参考模型 |

> `MemMappedRegBlockTestSpec`（CppHDL `ChRegSpec` 别名）与 `ch::ch_device` 实例化**只在** `mem_mapped_reg_block_leaf_cpphdl.cc`；公共头不得出现任何 `ch::` 类型或 include CppHDL 路径。

### 3.2 允许修改的既有文件（仅指定部位）

- `src/tlm_unit/mem_mapped_ram_leaf_cpphdl.cc`：仅在匿名 namespace 追加 D2 断言块；其余行零 diff。
- `src/CMakeLists.txt`：`cpptlm_stream_bundle_leaf` 源列表加 `tlm_unit/mem_mapped_reg_block_leaf.cc`、`cxx_std_17`→`cxx_std_23` 及注释同步；ON 桥 target 源列表追加 `tlm_unit/mem_mapped_reg_block_leaf_cpphdl.cc`；桥 target 追加 `NDEBUG` 编译定义（对齐 CppHDL Release 构建语义，规避 CppHDL `ch-dev` 头内联 `describe()` 64-bit window mask → `ch_uint<32>` 在 Debug 下触发 `CH_CHECK` 的跨仓误报；不改共享 CppHDL 仓）。
- 根 `CMakeLists.txt`：ON 存在性检查追加 `${CPPHDL_ROOT}/include/ch-dev/ch_mem_mapped_reg_block.h`。
- `test/CMakeLists.txt`：`list(REMOVE_ITEM TEST_SOURCES ...)` 移出 `test_stream_bundle_reg_block.cc`；新增独立 target `cpptlm_stream_bundle_reg_block_tests` 与 `add_test(NAME stream_bundle_reg_block ...)`。
- `docs/architecture/21-stream-bundle-leaf-design.md`：仅 §2 `CXX_STANDARD 17` 行、§3.1 分层真源口径、追加 follow-up 指针段。
- 根 `AGENTS.md`：STRUCTURE `src/` 行补 `src/tlm_unit/cpphdl_bridge_helpers.hh` 首例私有 `.hh` 豁免说明；`include/AGENTS.md`：文件表仅新增 5 个公共头行。

## 4. 符号表锁定（TLM 侧公开面）

### 4.1 `interface_bundle.hh` — 命名空间 `tlm_unit`

```cpp
inline constexpr std::size_t kMaxPayloadFields = 32;
inline constexpr std::size_t kMaxPayloadPathChars = 64;

template <class T> struct is_payload_leaf : std::false_type {};
template <unsigned W> struct is_payload_leaf<bundles::ch_uint<W>> : std::true_type {};
template <> struct is_payload_leaf<bundles::ch_bool> : std::true_type {};

template <class T> concept PayloadLeaf = is_payload_leaf<std::remove_cvref_t<T>>::value;

template <class Owner, class FieldT>
struct PayloadFieldDesc {
    std::string_view name;
    FieldT Owner::* member;
};
template <class Owner, class FieldT>
constexpr PayloadFieldDesc<Owner, FieldT>
payload_field(std::string_view name, FieldT Owner::* member);

/// 每个业务 payload 必须显式特化；主模板无定义（无反射兜底）。
template <class PayloadT> struct PayloadTraits;

template <class PayloadT>
concept NestedPayload = requires {
    PayloadTraits<std::remove_cvref_t<PayloadT>>::fields();
};
template <class T>
concept PayloadFieldType = PayloadLeaf<T> || NestedPayload<T>;

struct PayloadFieldLayout {
    std::array<char, kMaxPayloadPathChars> field_path{}; // NUL 结尾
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

template <class PayloadT> constexpr PayloadLayout payload_layout();
template <class PayloadT> constexpr unsigned payload_total_bits();

struct PayloadLayoutGoldenEntry {
    std::string_view field_path;
    unsigned bit_offset;
    unsigned bit_width;
};
struct PayloadLayoutGolden {
    std::span<const PayloadLayoutGoldenEntry> fields;
    unsigned total_bits;
};
constexpr bool payload_layout_matches(const PayloadLayout& actual,
                                      const PayloadLayoutGolden& golden) noexcept;
std::string_view payload_field_path(const PayloadFieldLayout& field) noexcept;
```

**语义/约束（实现必须遵守）**

1. `PayloadTraits<T>::fields()` 返回 `std::tuple<PayloadFieldDesc<T, FieldT>...>`，**声明顺序即 LSB-first 位序**；`payload_layout<T>()` 递归展开：叶字段写 `path = prefix + name`（根无 prefix；嵌套 `parent.child`），偏移自 0 起累加宽度，`ch_uint<W>` 宽度 `W`、`ch_bool` 宽度 `1`；偏移/宽度**绝不来自 `sizeof`/`offsetof`**。
2. `payload_layout<T>()` 编译期强制：每个字段 `PayloadFieldType`（非允许类型编译失败，固定诊断 `"tlm_unit::interface_bundle: unsupported payload field type"`）；嵌套节点非空；叶数 `<= kMaxPayloadFields`；路径长度 `< kMaxPayloadPathChars`。
3. `PayloadFieldLayout` / `PayloadLayout` 以 `static_assert` 约束 `is_trivially_copyable_v && is_standard_layout_v`；不对带虚函数/继承叶类/视图类套此断言。
4. 完整 golden 元组 `(field_count, 逐叶 field_path/bit_offset/bit_width, total_bits)` 即布局身份；不提供 `layout_id`。`payload_layout_matches` 逐项精确比较全部字段（含字段名/路径），不提供忽略项。
5. 纯 TLM 侧允许 `ch_uint<W>` 的 `W>64`（宽度按 `W`、`read()` 仅低 64 位），但桥帮助件编译期拒绝 >64（见 §5）。

### 4.2 `interface_channel.hh` — 命名空间 `tlm_unit`

```cpp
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

template <class View> struct FlipView;
template <class... Channels>
struct FlipView<InterfaceView<Channels...>> {
    using type = InterfaceView<ChannelDesc<typename Channels::payload_type,
        (Channels::dir == Dir::In ? Dir::Out : Dir::In)>...>;
};
template <class View> using flip_view_t = typename FlipView<View>::type;
template <class View> constexpr flip_view_t<View> flip_view(View) noexcept;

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
template <ResetPolicy P> struct ResetPolicyTraits;
template <> struct ResetPolicyTraits<ResetPolicy::RootRstNActiveLow> {
    static constexpr bool drives_root_rst_n = true;
    static constexpr bool active_low = true;
};
template <> struct ResetPolicyTraits<ResetPolicy::NoRootReset> {
    static constexpr bool drives_root_rst_n = false;
    static constexpr bool active_low = false;
};
template <ResetPolicy P>
inline constexpr bool reset_policy_drives_root_rst_n_v =
    ResetPolicyTraits<P>::drives_root_rst_n;
template <class DeviceLike>
using DeviceResetPolicy = ResetPolicyTraits<DeviceLike::reset_policy>;
```

**语义**

- `Dir` 是方向/单写者归属唯一真源；`RoleView` **不改变**任何通道的 `Dir`，仅编译期 tag；不允许按 CppHDL `MasterPorts`/`SlavePorts` 类名推断方向。
- `flip_view` 仅对 `InterfaceView` 的通道 `Dir` 做 `In↔Out`；`FlipView` 内 `static_assert(std::is_same_v<flip_view_t<flip_view_t<InterfaceView<Cs...>>>, InterfaceView<Cs...>>)`（互补两次为恒等）。sideband 不在 `InterfaceView` 内，不被翻转，也不计入 `channel_count`/`fire`。
- `flip_view` 不触碰 payload 类型，故对应 payload 布局 golden 不变。
- `ResetPolicy` 为静态类型策略：`DeviceResetPolicy<T>` 的 `drives_root_rst_n` 决定桥是否驱动根 `rst_n`；`NoRootReset` 仅需 `static_assert` 级验证（本期无第二真实无根组件）。

### 4.3 `mem_mapped_reg_block_spec.hh` — 命名空间 `tlm_unit::mem_mapped`

```cpp
enum class RegBlockAccess : unsigned { RO = 0, RW = 1, W1C = 2 };

struct RegBlockSpecEntry {
    uint32_t offset;
    unsigned width;
    uint64_t reset;
    unsigned access_code;          // 0=RO / 1=RW / 2=W1C
    bool read_side_effect;
    bool write_side_effect;
};

struct MemMappedRegBlockTable {
    uint64_t window_base;
    unsigned window_size;
    std::array<RegBlockSpecEntry, 6> entries;
};

inline constexpr uint64_t kMemMappedRegBlockWindowBase = 0x10000000ull;
inline constexpr unsigned kMemMappedRegBlockWindowSize = 0x1000;
inline constexpr std::size_t kMemMappedRegBlockRegCount = 6;

inline constexpr MemMappedRegBlockTable kMemMappedRegBlockTable = {
    kMemMappedRegBlockWindowBase, kMemMappedRegBlockWindowSize, {{
        {0x00, 32, 0x11111111ull, 1, false, false},
        {0x04, 32, 0x5ull,        0, false, false},
        {0x08, 32, 0xFull,        2, false, false},
        {0x0C, 32, 0ull,          1, true,  false},
        {0x10, 32, 0ull,          1, false, true },
        {0x14, 8,  0xFFull,       1, false, false},
    }},
};
```

**约束**

- 纯 C++23，零 CppHDL 类型；`static_assert` 表项满足 `width ∈ [1,32]`、`offset % 4 == 0`、两两不重叠、窗口 `size` 为 2 的幂且 `base` 对齐 `size`。
- 桥私有 `.cc` 定义 `MemMappedRegBlockTestSpec = ch::ch_dev::ChRegSpec<0x10000000ull, 0x1000, ch::ch_dev::RegEntry<0x00,32,0x11111111ull, ch::ch_dev::RegAccess::RW>, ch::ch_dev::RegEntry<0x04,32,0x5ull, ch::ch_dev::RegAccess::RO>, ch::ch_dev::RegEntry<0x08,32,0xFll, ch::ch_dev::RegAccess::W1C>, ch::ch_dev::RegEntry<0x0C,32,0, ch::ch_dev::RegAccess::RW, true, false>, ch::ch_dev::RegEntry<0x10,32,0, ch::ch_dev::RegAccess::RW, false, true>, ch::ch_dev::RegEntry<0x14,8,0xFFull, ch::ch_dev::RegAccess::RW>>`，并用 `consteval`/`static_assert` 对账 window、`std::tuple_size_v<Spec::entries>`、逐项 `offset/width/reset/read_side_effect/write_side_effect` 与 `static_cast<unsigned>(E::access) == 表项.access_code`。

### 4.4 `mem_mapped_reg_block_leaf.hh` — 命名空间 `tlm_unit::mem_mapped`

```cpp
using MemMappedRegBlockInterface = tlm_unit::InterfaceView<
    tlm_unit::ChannelDesc<bundles::MemMappedRdReqBundle,  tlm_unit::Dir::In>,
    tlm_unit::ChannelDesc<bundles::MemMappedRdBeatBundle, tlm_unit::Dir::Out>,
    tlm_unit::ChannelDesc<bundles::MemMappedWrAddrBundle, tlm_unit::Dir::In>,
    tlm_unit::ChannelDesc<bundles::MemMappedWrBeatBundle, tlm_unit::Dir::In>,
    tlm_unit::ChannelDesc<bundles::MemMappedWrRespBundle, tlm_unit::Dir::Out>>;

inline constexpr std::array<tlm_unit::SidebandSpec, 6>
kMemMappedRegBlockSidebandSpecs = {{
    {"rd_se_valid", tlm_unit::Dir::In, 1},
    {"rd_se_addr",  tlm_unit::Dir::In, 32},
    {"rd_se_count", tlm_unit::Dir::In, 32},
    {"wr_se_valid", tlm_unit::Dir::In, 1},
    {"wr_se_addr",  tlm_unit::Dir::In, 32},
    {"wr_se_count", tlm_unit::Dir::In, 32},
}};

// 5 个既有 Bundle 的 PayloadTraits 特化（字段顺序即 canonical 声明顺序；
// 特化须定义在命名空间 tlm_unit 内——本头可在 mem_mapped 段外重开 namespace tlm_unit）
template <> struct PayloadTraits<bundles::MemMappedRdReqBundle> { /* fields() */ };
template <> struct PayloadTraits<bundles::MemMappedRdBeatBundle> { /* fields() */ };
template <> struct PayloadTraits<bundles::MemMappedWrAddrBundle> { /* fields() */ };
template <> struct PayloadTraits<bundles::MemMappedWrBeatBundle> { /* fields() */ };
template <> struct PayloadTraits<bundles::MemMappedWrRespBundle> { /* fields() */ };

struct RegBlockSidebandSnapshot {
    bool rd_se_valid = false;
    uint32_t rd_se_addr = 0;
    uint32_t rd_se_count = 0;
    bool wr_se_valid = false;
    uint32_t wr_se_addr = 0;
    uint32_t wr_se_count = 0;
};

class MemMappedRegBlockLeaf : public MemMappedSlaveLeafBase {
public:
    explicit MemMappedRegBlockLeaf(const std::string& name, EventQueue* eq);
    ~MemMappedRegBlockLeaf() override;

    std::string get_module_type() const override { return "MemMappedRegBlockLeaf"; }
    static constexpr tlm_unit::ResetPolicy reset_policy =
        tlm_unit::ResetPolicy::RootRstNActiveLow;

    void tick() override;              // backend_->step(*this) 恰好 1 次 + business_ticks_++
    void on_config_loaded() override;  // params.backend 固定 9 步

    const RegBlockSidebandSnapshot& sideband_snapshot() const { return sideband_snapshot_; }
    void set_sideband_snapshot(const RegBlockSidebandSnapshot& s) { sideband_snapshot_ = s; }

protected:
    void reset_leaf_state() override;  // 基类清槽/LastBeat + 本叶 sideband 清零
    void reset_backend() override;     // backend_->reset()

private:
    std::unique_ptr<MemMappedRegBlockBackend> backend_;
    RegBlockSidebandSnapshot sideband_snapshot_{};
    unsigned business_ticks_ = 0;
};
```

**要点**

- L3 复用冻结 `MemMappedSlaveLeafBase`（继承，其头零 diff）：5 流槽、`kStreamSpecs`、类型化访问器、`LastBeat` 全部沿用；`sideband_snapshot()` 与 `last_beat()` 同一拍前相位采样，`do_reset()` 时先清零（`reset_leaf_state`），直到下一业务拍 `step` 才更新。
- `MemMappedRegBlockInterface` 5 通道 `Dir`：`rd_req/wr_addr/wr_beat = In`、`rd_beat/wr_resp = Out`（相对 Leaf），与冻结 L2 `kStreamSpecs` 一致；sideband 每项显式固定 `Dir::In`（相对 Leaf：外部设备输出被叶观测）、不参与翻转与 `fire`。
- 5 个 `PayloadTraits` 仅在本头特化（不改冻结 `mem_mapped_bundles_tlm.hh`）；字段路径/偏移 golden 见 §7。

### 4.5 `mem_mapped_reg_block_backend.hh`

```cpp
namespace tlm_unit::mem_mapped {

class MemMappedRegBlockBackend {
public:
    virtual ~MemMappedRegBlockBackend() = default;
    virtual const char* kind() const = 0;                              // "behavioral" | "cpphdl"
    virtual void reset() = 0;                                          // 清 FSM/暂存/SE，恢复寄存器 reset
    virtual void step(MemMappedRegBlockLeaf& leaf) = 0;                // 推进 1 拍（写 LastBeat + sideband + L2 槽）
};

bool has_mem_mapped_reg_block_backend(const char* kind);
std::unique_ptr<MemMappedRegBlockBackend>
create_mem_mapped_reg_block_backend(const std::string& kind);

}  // namespace tlm_unit::mem_mapped
```

- 非模板（无 `BackendBase<LeafT>`）；**不触碰**冻结 `mem_mapped_ram_leaf.cc` 的 `has_backend`/`create_mem_mapped_backend`。
- 工厂实现位于 `mem_mapped_reg_block_leaf.cc`：`"behavioral"` 恒真；`"cpphdl"` 仅 `CPPTLM_WITH_MEM_MAPPED_CPPHDL_BRIDGE` 定义时真/可创建，桥 `.cc` 以外部链接 `std::unique_ptr<MemMappedRegBlockBackend> create_mem_mapped_reg_block_cpphdl_backend();` 提供（非静态自注册）；OFF 时 `has("cpphdl")==false`、`create("cpphdl")==nullptr`。
- `on_config_loaded()` 与首刀完全同形 9 步：① 非 object 拒绝；② `load_param<std::string>("backend", kind, "behavioral")`；③ 白名单 `{behavioral, cpphdl}`；④ 拒绝 9 个保留键（`window_base/window_size/words/addr_width/id_width/data_width/strb_width/type/mem_type`）；⑤ 仅允许 `backend` 键；⑥ `has_mem_mapped_reg_block_backend(kind)` 存在性；⑦ 同 kind 直接返回（不重建、保状态）；⑧ 异 kind 且 `business_ticks_>0` 抛；⑨ 异 kind 且未 tick 先构造临时对象成功再替换。所有错误抛 `cpptlm::ParamValidationError`，reason 含键名。

## 5. 桥帮助层 `src/tlm_unit/cpphdl_bridge_helpers.hh`

命名空间 `tlm_unit::bridge`；全部 `inline`/模板（header-only，避 ODR）；仅 ON 桥 target include；公共头不得 include 本头。

```cpp
template <unsigned ExpectedBits, class T>
inline void drive_input(ch::Simulator& sim, const ch::core::ch_in<T>& port, uint64_t value);

template <unsigned ExpectedBits, class T>
inline void drive_input(ch::Simulator& sim, const ch::core::ch_out<T>& port, uint64_t value);
// ↑ 重载体仅 static_assert(依赖 false, "cpphdl_bridge: output port passed to input helper");

template <unsigned ExpectedBits, class T>
inline uint64_t sample_output(const ch::Simulator& sim, const ch::core::ch_out<T>& port);

template <unsigned ExpectedBits, class T>
inline void verify_bound_input(const ch::Simulator& sim, const ch::core::ch_in<T>& port,
                               const char* label);
template <unsigned ExpectedBits, class T>
inline void verify_bound_output(const ch::Simulator& sim, const ch::core::ch_out<T>& port,
                                const char* label);

constexpr uint64_t mask_to_width(uint64_t value, unsigned bits) noexcept;
```

**实现必须满足（AC-4 / V27-4）**

1. `drive_input(ch_in)`：`static_assert(ch_width_v<T> <= 64 && ExpectedBits <= 64, "cpphdl_bridge: port width exceeds 64 bits")`；`static_assert(ch_width_v<T> == ExpectedBits, "cpphdl_bridge: port width mismatch")`；`ch_bool` 经 `value != 0 ? 1 : 0` 归一化；`ch_uint<W>` 显式掩码（`W < 64` → `value & ((1ULL<<W)-1)`；`W == 64` → 原值），随后只调 `sim.set_input_value(port, masked)`。可被调用前由 `mask_to_width` 独立单测。
2. `sample_output(ch_out)`：同宽度 static_assert；`port.impl()` 为空 ⇒ `throw std::runtime_error("cpphdl_bridge: port is null")`；返回 `static_cast<uint64_t>(sim.get_port_value(port))`。
3. `verify_bound_input/output`：执行 `port.impl() != nullptr && port.impl()->size() == ExpectedBits && sim.data_map().count(port.impl()->id()) == 1 && sim.data_map().at(port.impl()->id()).bitwidth() == ExpectedBits`；任一失败 `throw std::runtime_error("cpphdl_bridge: port is not registered in simulator data_map")`（不依赖日志/不静默返 0）。若为 `data_map()` 缺失正确处理：先 `count` 再 `at` 避免未定义行为。
4. 每个 adapter 在**构造期**把需用端口从自有 `device_.io()` 解析/绑定（`Ports` 引用/指针结构），每拍不再接受外部 `port&` 参数；构造末尾（及 simulator 建立后）对全部端口各调一次 `verify_bound_*`。
5. `derive_reset` / 复位策略由叶子 `reset_policy` 决定：`RootRstNActiveLow` 驱根 `rst_n` 0→1；`NoRootReset` 不驱 `rst_n`（仅 `static_assert` 级支持，本期无真实实例）。绕开 `DeviceResetPolicy` 的选择不允许。
6. 禁止在新增桥 `.cc`/帮助头中调用任何 `Simulator::reset()`、`set_value`、`set_bundle_value`/`get_bundle_value`、`serialize`/`deserialize`、`ch_cpu_pack`/`ch_cpu_unpack`（实现注释也不得出现这些词，因静态检查按全文正则扫描）；输入驱动唯一入口 `drive_input`，读取唯一入口 `sample_output`。
7. 上下文生命周期（沿用首刀模式）：`Impl` 成员顺序 `device_`（`ch::ch_device<...>`）在前、`std::unique_ptr<ch::Simulator> simulator_` 在后；构造 simulator 与析构 `simulator_.reset()` 均在 `ch::core::ctx_swap(device_.context())` 内完成；`~Impl` 先 `ctx_swap` 再 reset simulator。构造后 `simulator_->set_jit_enabled(false)`。

## 6. `MemMappedRegBlockLeaf` 语义与三方关系

### 6.1 参考模型（测试侧独立 oracle）

`test/test_stream_bundle_reg_block.cc` 内实现 `RegBlockRefModel`：仅读纯 C++ 表 `kMemMappedRegBlockTable`，维护 7 态 FSM（`Idle/Rd/RdErr/WrBeat/WrResp/WrErrDrain/WrErrResp`）+ 寄存器数组（构造初始化为表 `reset & mask(width)`，复位恢复）+ SE 观测寄存器；独立计算每拍 5 流输出与 sideband。**不复用生产 behavioral 代码**。

### 6.2 生产 `MemMappedRegBlockBackend`（behavioral，`mem_mapped_reg_block_leaf.cc`）

- `kind() == "behavioral"`；`reset()` 清 FSM/锁存/SE 观测、寄存器恢复 `reset & mask(width)`；`step(leaf)` 两段式：先由拍前内部状态 + 槽输入计算 5 流输出/`ready`/`valid`/payload 与 sideband 快照，写回 L2 槽 + `LastBeat`（`set_last_beat`）+ `sideband_snapshot`；再做沿更新（状态/寄存器/SE/锁存）。`last_beat` 与 `sideband_snapshot` 必须为**同一拍前**采样；`valid=0` 时 OUT payload 可为 0/旧值但差分仅比 `valid==1` payload，sideband `valid=0` 拍 `addr/count` 必须保持旧值可比。
- 语义（与 CppHDL 组件一致，逐项由 AC-5 用例覆盖）：
  - 合计单 outstanding、读优先：`rd_req_ready = Idle`；`wr_addr_ready = Idle && !rd_req_valid`；`wr_beat_ready = WrBeat || WrErrDrain`。
  - 输入先显式截断再判合法性：`addr & 0xFFFFFFFF`、`id & 0xF`、`len & 0xFF`、`size & 0x7`、`opcode & 0xF`、`burst & 0x3`、`wstrb & 0xF`；`addr` 绝对地址，`offset = addr - window_base`；4B 对齐；窗口 `(addr & ~(size-1)) == (base & mask)`。
  - 合法读：`in_window && aligned4 && hit && opcode==Get && size==2 && len==0 && burst==Incr` ⇒ 下一拍 `Rd` 输出 1 拍 `Okay, corrupt=0, data=寄存器值 & mask(width), id=截断id, last=1`；读 SE 在请求接受拍 `rd_fire & rd_legal & read_side_effect` 触发（寄存输出晚 1 拍）。
  - 非法读（任一项不合法，含 `len==0`）：接受后 `RdErr`，输出截断后 `len+1` 拍 `SlaveErr, data=0, corrupt=0, id=截断id`，仅末拍 `last=1`；每拍 `rd_beat_fire` 递减剩余拍数，`ready=0` 不前进。
  - 合法写（`in_window && aligned4 && hit && opcode∈{PutFull,PutPartial} && size==2 && len==0 && burst==Incr`）：接受后 `WrBeat`；`wr_beat_fire && last` 提交（`WrResp` 下一拍 `Okay, corrupt=0, id=截断id`）；`wr_beat_fire && !last` ⇒ 该拍不提交并转 `WrErrDrain`；`WrErrDrain` 只等 `last` 排空、全程不写寄存器/不触发 SE，结束后转 `WrErrResp` 输出 1 拍 `SlaveErr`；`wr_resp` 保持到 `wr_resp_fire` 回 `Idle`。
  - 非法写地址 ⇒ 直接 `WrErrDrain`（不提交、不写、无 SE），等 `last` 后 `WrErrResp`。
  - RO 写保持原值且回 `Okay`；RW 按 `wstrb` 字节道（bit i 使能字节 i）合并后 `& mask(width)`；W1C 仅清「`wstrb` 使能道且 data=1」的位（`& mask(width)`）；`wstrb==0` 写提交仍回 `Okay` 但不改值、不触发写 SE。
  - 写 SE 在 `wr_commit & hit & write_side_effect & wstrb!=0` 触发，`wr_se_addr` 为提交的锁存绝对地址；SE 为晚 1 拍寄存器脉冲（拍 k 观测到的 `*_se_valid` 对应拍 k-1 的事件），无事件拍 `addr/count` 保持旧值，`count` 累计递增（读/写各自计数）；复位清 SE 全部归 0 且寄存器按 `reset & mask(width)` 恢复。
  - `size` 恒按 `2` 判（`DW/8=4` 的 log2），写/读均要求 `size==2`；非 32-bit 寄存器（`(0x14,8,0xFF,RW)`）读写按 width mask。
- `tick()` 顺序由 L3：`backend_->step(*this)` 恰好一次 + `business_ticks_++`；`do_reset()` 继承 L1：`reset_leaf_state()`（基类清 5 槽/`LastBeat` + 本叶 `sideband_snapshot_={}`）→ `reset_backend()`（`backend_->reset()`）。

### 6.3 CppHDL 桥（`mem_mapped_reg_block_leaf_cpphdl.cc`，仅 ON）

- CppHDL 类型（桥 `.cc` 内，测试 TU 不 include CppHDL 头）：

```cpp
using MemMappedRegBlockTestSpec = ch::ch_dev::ChRegSpec<
    0x10000000ull, 0x1000,
    ch::ch_dev::RegEntry<0x00, 32, 0x11111111ull, ch::ch_dev::RegAccess::RW>,
    ch::ch_dev::RegEntry<0x04, 32, 0x5ull,         ch::ch_dev::RegAccess::RO>,
    ch::ch_dev::RegEntry<0x08, 32, 0xFull,         ch::ch_dev::RegAccess::W1C>,
    ch::ch_dev::RegEntry<0x0C, 32, 0ull,           ch::ch_dev::RegAccess::RW, true, false>,
    ch::ch_dev::RegEntry<0x10, 32, 0ull,           ch::ch_dev::RegAccess::RW, false, true>,
    ch::ch_dev::RegEntry<0x14, 8,  0xFFull,        ch::ch_dev::RegAccess::RW>>;
using RegBlockDeviceT = ch::ch_device<
    ch::ch_dev::ChMemMappedRegBlock<32, 4, 32, 4, MemMappedRegBlockTestSpec>>;
```

- `kMemMappedRegBlockTable` 与 `MemMappedRegBlockTestSpec` 以 `consteval`/`static_assert` 对账（window/base/size、entries 数、逐项 `offset/width/reset/read_side_effect/write_side_effect/access` 编码）。
- 驱动/采样端口全部来自 `device_.io()`：`io.rst_n`、`io.up.*` 20 个信号（5 流 valid/ready + payload 字段）、`io.rd_se_*`/`io.wr_se_*` 6 个 root sideband；构造期绑定并逐个 `verify_bound_*`；`reset_policy` 为 `RootRstNActiveLow` 时业务拍 `rst_n=1`。
- 每拍固定 6 步（与 doc21 §7 同构，`1 leaf tick = 1 总线拍 = 1 simulator tick`）：
  1. `drive_input` 驱 5 流 IN 槽 `valid` + 全部 payload、OUT 槽 `ready`、`rst_n`（policy）；
  2. `simulator_->eval_combinational()`；
  3. 用 `sample_output` 读回 5 流 OUT `valid`/payload 与全部 IN `ready` + 6 sideband，生成 `LastBeat`（`fire=valid&&ready`）与 `RegBlockSidebandSnapshot`，写回 L2 槽/`set_last_beat`/`set_sideband_snapshot` + 叶子拥有的 OUT `valid`/payload 与 IN `ready`；
  4. `simulator_->tick()` 恰好 1 次；
  5. 不清槽（环境字段由夹具维护）。
- 复位序列（`Impl::do_reset_sequence()`）：所有输入面拉空闲（IN valid/payload=0、OUT ready=0、`rst_n=0`）→ `sim.tick()` 恰好 1 次 → `rst_n=1` → `sim.tick()` 恰好 1 次 → `eval_combinational()`；复位序列**不写**叶子 `LastBeat`/`sideband_snapshot`（保持 L1 清零态直到下一业务拍）；构造末尾执行一次该序列。
- 构造后为 simulator 设 `set_jit_enabled(false)`；`Impl` 析构按 §5 第 7 条的 `ctx_swap` 保护。

### 6.4 三方关系与验收路径

| 构建 | oracle | 被测 | 比对 |
|---|---|---|---|
| OFF | `RegBlockRefModel`（纯 C++ 表） | behavioral backend | 逐拍：5 流 `{valid,ready}` + `valid==1` payload + 6 sideband + 复位/背压/SE 保持 |
| ON | `RegBlockRefModel` | behavioral 与 cpphdl backend | 分别对参考模型逐拍比对；另做 behavioral ↔ cpphdl 逐拍差分（含覆盖计数器与失败负控，拒绝空转 `SUCCEED`） |

- 测试 TU 只经 L3 叶公开接口（`set_config`/`tick`/`do_reset`/`last_beat`/`sideband_snapshot`/槽访问器）+ `has_mem_mapped_reg_block_backend("cpphdl")` 分支；不 include CppHDL 头、不调 `startAllTicks()`/`initiate_tick()`。
- 驱动夹具只手动 `tick()`；夹具在 `step()` 前后逐字段断言环境拥有字段（IN `valid`/payload、OUT `ready`）未被叶/Backend 改写；Backend 不修改环境字段、环境不改叶拥有的 `ready`/OUT valid/payload/sideband。
- 背压：`valid && !ready` 相邻拍 `valid` 保持 1 且 payload 逐字段不变，恢复 `ready=1` 恰好一次交付（≥2 拍）；复位 ≥3 种中间态（`Rd`/`WrBeat`/`WrResp`/`RdErr`/`WrErrDrain` 中至少 3 种）后 ≥10 拍无旧响应/幽灵 beat/残留 sideband。
- 覆盖计数表（每项 ≥2，单次语义项 ≥1 须在测试报告注明）：`rd_beat_backpressure`、`wr_resp_backpressure`、`ro_write_commit`、`w1c_partial_clear`、`wstrb0_write_no_se`、非法读各成因（`out_of_window`/`unaligned`/`no_hit`/`bad_opcode`/`bad_size`/`bad_len`/`bad_burst` 各 ≥1）、`bad_last_drain`、`reset_during_inflight`。对拍器负控：人工翻转一拍快照字段/错算参考模型必须报不一致。

## 7. 位布局 golden 与 ON 对账

### 7.1 TLM 手推 golden（AC-2 / AC-7）

- `PayloadTraits<bundles::MemMappedRdReqBundle>` 字段表（声明序）：

| field_path | bit_offset | bit_width |
|---|---:|---:|
| `addr` | 0 | 32 |
| `opcode` | 32 | 4 |
| `size` | 36 | 3 |
| `len` | 39 | 8 |
| `burst` | 47 | 2 |
| `id` | 49 | 4 |

`total_bits = 53`；`sizeof(bundles::MemMappedRdReqBundle) = 48`（8B 槽/padding）⇒ 测试断言 `total_bits < sizeof(payload) * 8`（53 < 384）。
- 其余 4 流同理由字段顺序手推（`RdBeat`: `data 0/32, resp 32/3, corrupt 35/1, id 36/4, last 40/1` total 41；`WrAddr`=53；`WrBeat`: `data 0/32, wstrb 32/4, last 36/1` total 37；`WrResp`: `resp 0/3, corrupt 3/1, id 4/4` total 8）。
- 嵌套非字节对齐样例（测试内定义 `NestedPayload` 并特化 `PayloadTraits`）：`ch_uint<3> a; struct { ch_bool flag; ch_uint<5> b; } inner; ch_uint<2> tail;` ⇒ golden：`a` 0/3、`inner.flag` 3/1、`inner.b` 4/5、`tail` 9/2，`total_bits = 11`；断言 `total_bits < sizeof(NestedPayload)*8`。
- 演进/负控（AC-7）：尾部追加字段的 `AppendedPayload` 断言原 4 项 `(path,offset,width)` 前缀不变且 `total_bits` 增大；将原 golden 喂给新布局 ⇒ `payload_layout_matches == false`；篡改偏移表/交换字段副本喂给 comparator ⇒ `false`；`NestedPayload` 字段重排 ⇒ golden 失配（或编译期字段顺序断言失败）。

### 7.2 ON 桥递归对账（桥 `.cc`，编译期）

- 桥 `.cc` 内定义 `consteval` 扁平化器：以 `ch::core::get_bundle_layout<CppBundleT>()` 递归展开（顶层每项若 `ch::core::is_bundle_v<FieldType>` 则递归其 `get_bundle_layout<FieldType>()`，前缀拼 `parent.child`、子偏移加父 `entry.offset`；叶字段 `width = ch_width_v`），生成与 TLM `PayloadLayout` 可逐项比较的数组；比较器检查叶数、逐叶 `field_path`、`bit_offset`、`bit_width`、`total_bits`/`get_bundle_width` 全等，并用 `static_assert` 调用。
- 对账类型：`ch::interconnect::canonical::MemMappedRdReq<32,4>`、`MemMappedRdBeat<32,4>`、`MemMappedWrAddr<32,4>`、`MemMappedWrBeat<32,4>`、`MemMappedWrResp<4>` 分别对 TLM 5 个 `PayloadTraits`；另在桥 `.cc` 内定义测试专用 CppHDL 嵌套 Bundle（含子 Bundle，字段对应 `NestedPayload` 的 11-bit 布局）验证递归 `parent.child` 展开；负控比较器（字段名互换/偏移篡改副本）在测试或编译期 static_assert 必报不匹配。
- `ch::core::get_bundle_width` 另加 5 流总宽 `static_assert`（53/41/53/37/8），不得以 `sizeof`/`offsetof` 推导。

## 8. D2 canonical 对齐（并入首里程碑）

- 落点：`src/tlm_unit/mem_mapped_ram_leaf_cpphdl.cc` **仅匿名 namespace** 追加 `static_assert`/`consteval` 断言块（diff 只允许新增块，不改既有断言/逻辑）。
- 断言内容：
  1. 10 个已建模编码值：`Opcode::Get/PutFull/PutPartial` + `Resp::Okay/ExOkay/SlaveErr/DecErr/Retry/Denied` + `Burst::Incr` 与 `canonical::kOpGet/kOpPutFull/kOpPutPartial/kRespOkay/kRespExOkay/kRespSlaveErr/kRespDecErr/kRespRetry/kRespDenied/kBurstIncr` 全等（补当前漏掉的 4 个 Resp）。
  2. 未建模 opcode/burst 冲突自由：`kOpHint/kOpArithmetic/kOpLogical` 两两互异且不等于 3 个已建模 opcode；`kBurstFixed/kBurstWrap/kBurstReserved` 两两互异且不等于 `kBurstIncr`；保留范围单列断言 `kOpReservedFirst > kOpLogical`、`kOpReservedLast < (1u << kOpcodeWidth)`、`kRespReservedFirst > kRespDenied`、`kRespReservedFirst < (1u << kRespWidth)`（`kOpReservedFirst/kOpReservedLast/kRespReservedFirst` 不建模为枚举成员）。
  3. 字段布局：5 个 canonical Bundle 的 `get_bundle_width` / `get_field_offset`（或 `get_bundle_layout` 逐项）全量断言（53/41/53/37/8 及字段偏移与 §7.1 一致），不使用 `sizeof`/`offsetof`。断言中不改 5 个既有 struct 布局、不新增 `Opcode`/`Resp`/`Burst` 枚举成员。
- `docs/architecture/21-stream-bundle-leaf-design.md` §3.1：将「固定常量（单一真源）」口径改为分层真源——协议宽度/编码真源在 CppHDL `interconnect/canonical/fields.h`，TLM 侧 `mem_mapped_bundles_tlm.hh` 是本地镜像（由桥 `.cc` 全量 `static_assert` 对账）；`kAddrWidth/kIdWidth/kDataWidth/kStrbWidth/kWindowBase/kWindowSize/kWords` 7 个实例参数是 D26-1 的本侧实例契约。仅在 §3.1 段落与 §2 的 `CXX_STANDARD 17` 行、文末追加 follow-up 指针段（指向 ADR-X.27 与本 change）改动。

## 9. 构建与测试接线

- `src/CMakeLists.txt`：`cpptlm_stream_bundle_leaf` 源列表加 `tlm_unit/mem_mapped_reg_block_leaf.cc`；`target_compile_features(... PUBLIC cxx_std_23)`；注释改「C++23，不进 cpptlm_core」；ON 桥 target `cpptlm_mem_mapped_cpphdl_bridge` 源列表追加 `tlm_unit/mem_mapped_reg_block_leaf_cpphdl.cc`（私有 include 已有 `include`，同目录 include `"cpphdl_bridge_helpers.hh"`）。
- 根 `CMakeLists.txt` ON 必需文件清单追加 `${CPPHDL_ROOT}/include/ch-dev/ch_mem_mapped_reg_block.h`。
- `test/CMakeLists.txt`：在 `add_executable(cpptlm_tests ...)` 前 `list(REMOVE_ITEM TEST_SOURCES "${CMAKE_CURRENT_SOURCE_DIR}/test_stream_bundle_reg_block.cc")`；新增：

```cmake
add_executable(cpptlm_stream_bundle_reg_block_tests
    test_stream_bundle_reg_block.cc
    catch_amalgamated.cpp
)
target_include_directories(cpptlm_stream_bundle_reg_block_tests PRIVATE ${CMAKE_CURRENT_SOURCE_DIR})
target_link_libraries(cpptlm_stream_bundle_reg_block_tests PRIVATE
    cpptlm_core
    cpptlm_stream_bundle_leaf
)
if(CPPTLM_WITH_MEM_MAPPED_CPPHDL_BRIDGE)
    target_link_libraries(cpptlm_stream_bundle_reg_block_tests PRIVATE
        cpptlm_mem_mapped_cpphdl_bridge)
endif()
add_test(NAME stream_bundle_reg_block
         COMMAND cpptlm_stream_bundle_reg_block_tests "[stream_bundle][reg_block]" -r compact)
```

- 现有 `cpptlm_stream_bundle_tests`、`test_stream_bundle_mem_mapped.cc` 原样保留；`--list-types` 外部二进制 `build/bin/cpptlm_sim` 不含 `MemMappedRegBlockLeaf`（该叶不注册 `REGISTER_CHSTREAM`/`chstream_register`；测试 TU 仅 `ModuleFactory::registerObject<MemMappedRegBlockLeaf>` 局部注册 + RAII `unregisterObject` + `connections: []` 装配断言 `!hasPortManager()`）。

## 10. 探针/静态检查/验收命令（固化复跑）

> 所有临时 TU/脚本**运行时生成在 `/tmp/opencode/regblock_probe/` 或 build 目录**，不新增 tracked 文件。命令默认 cwd = 仓库根，`CXX=${CMAKE_CXX_COMPILER:-c++}`。

```bash
# C1 新增 5 个公共头的 C++23 语法探针（独立第 1 条；不带 -M）
for h in tlm_unit/interface_bundle.hh tlm_unit/interface_channel.hh \
         tlm_unit/mem_mapped_reg_block_spec.hh \
         tlm_unit/mem_mapped_reg_block_leaf.hh \
         tlm_unit/mem_mapped_reg_block_backend.hh; do
  printf '#include "%s"\n' "$h" > /tmp/opencode/regblock_probe/cxx23.cc
  "$CXX" -std=c++23 -fsyntax-only -Iinclude -Iinclude/core -Iexternal/json \
      /tmp/opencode/regblock_probe/cxx23.cc || exit 1
done

# C2 依赖闭包探针（独立第 2 条；合并续行后匹配）
for h in <同上 5 头>; do
  printf '#include "%s"\n' "$h" > /tmp/opencode/regblock_probe/dep.cc
  "$CXX" -std=c++23 -M -Iinclude -Iinclude/core -Iexternal/json \
      /tmp/opencode/regblock_probe/dep.cc | sed ':a;N;$!ba;s/\\\n//g' \
      > /tmp/opencode/regblock_probe/dep.txt
  grep -Eq 'CPPHDL_ROOT|/CppHDL/|core/module_factory\.hh|(^|[[:space:]])[^[:space:]]*/print([[:space:]]|$)' \
      /tmp/opencode/regblock_probe/dep.txt && { echo "forbidden dep"; exit 1; }
done

# C3 原 5 个 MemMapped 公共头的 C++17 探针（保留）
for h in bundles/mem_mapped_bundles_tlm.hh tlm_unit/stream_bundle_leaf.hh \
         tlm_unit/mem_mapped_backend.hh tlm_unit/mem_mapped_leaf.hh \
         tlm_unit/mem_mapped_ram_leaf.hh; do
  printf '#include "%s"\n' "$h" > /tmp/opencode/regblock_probe/cxx17.cc
  "$CXX" -std=c++17 -fsyntax-only -Iinclude -Iinclude/core -Iexternal/json \
      /tmp/opencode/regblock_probe/cxx17.cc || exit 1
done

# C4 新公共头外部链接 smoke（临时非测试 TU，显式链 cpptlm_stream_bundle_leaf；不入库）
# 在 build 目录链接 build/lib/libcpptlm_stream_bundle_leaf.a + build/lib/libcpptlm_core.a
# （若用独立 BUILD_DIR 则以该目录 lib 为准），运行退出 0；任何 include/链接错误即失败
# （实际命令由 P2 在 build 目录固化并在验收报告记录）

# C5 编译负例（每个负例固定诊断子串 + 正向对照 TU；运行时生成）
#  - 字段期望宽 ≠ 端口 ch_width_v        ⇒ 诊断含 "cpphdl_bridge: port width mismatch"
#  - >64-bit 端口（ExpectedBits=65 或 ch_uint<65>）⇒ 含 "cpphdl_bridge: port width exceeds 64 bits"
#  - ch_out 传给 drive_input              ⇒ 含 "cpphdl_bridge: output port passed to input helper"
#  - 非允许 payload 字段类型（如 int）    ⇒ 含 "tlm_unit::interface_bundle: unsupported payload field type"（未特化 PayloadTraits）
# 编译命令复用 ON 桥 target 的 include/定义（CPPHDL_ROOT/include 等），在 build 下运行。

# C6 静态禁词检查（覆盖新桥 .cc 与 cpphdl_bridge_helpers.hh，全文扫描）
# 禁词（词边界/可选空白正则）：Simulator::reset、simulator_->reset、set_value、
# set_bundle_value、get_bundle_value、serialize、deserialize、ch_cpu_pack、ch_cpu_unpack
grep -En '\b(Simulator[[:space:]]*::[[:space:]]*reset|simulator_[[:space:]]*->[[:space:]]*reset|set_value|set_bundle_value|get_bundle_value|serialize|deserialize|ch_cpu_pack|ch_cpu_unpack)\b' \
  src/tlm_unit/mem_mapped_reg_block_leaf_cpphdl.cc src/tlm_unit/cpphdl_bridge_helpers.hh \
  && { echo "forbidden bridge token"; exit 1; } || true
# 自测正对照：对含 "simulator_->reset(" / "set_value (0)" 的临时字符串必命中（脚本运行时生成）

# C7 ON ctx_swap 哨兵探针（运行时生成 /tmp/opencode/regblock_probe/ctx_probe.cc，不新增 tracked 文件）
# 探针 TU 包含 core/context.h + tlm_unit/mem_mapped_reg_block_leaf.hh：
#  - 先构造独立非空 ch::core::context sentinel；外层 ctx_swap(&sentinel) 全程持有（ctx0=&sentinel）；
#  - 构造 ≥2 个 cpphdl 叶实例（set_config backend=cpphdl），断言 ctx_curr_==ctx0；
#  - 非 LIFO 析构 leaf1 后断言 ctx_curr_==ctx0；leaf2 继续 tick() 后仍 ==ctx0；析构 leaf2 后仍 ==ctx0；
#  - 外层 ctx_swap 退出后 ctx_curr_==nullptr；探针输出 "ctx_probe_OK" 退出 0。
# 编译：与桥 target 相同 include/定义（CH_LOG_VERBOSE=0、CH_JIT_ENABLED=1、NDEBUG 对齐 CppHDL Release），
#       链接 reg_block_leaf.o + 桥库 + cpptlm_stream_bundle_leaf + cpptlm_core + libcpphdl.a + LLVM-18。
```

## 11. 测试用例组织（`test/test_stream_bundle_reg_block.cc`）

全部用例标签 `[stream_bundle][reg_block]`，分节与 AC 对应：

| 节 / 标签 | 内容 | AC |
|---|---|---|
| `[layout]` | `payload_layout` golden（RdReq 53/48B、嵌套 11-bit、其余 4 流）、POD 断言、类型系统负例（编译探针）、尾追加前缀不变/重排负控 | AC-1/2/7 |
| `[channel]` | `Dir`/`Role`/`flip_view` 互补恒等、payload golden 不变、sideband 固定 `Dir` 不翻转不计 `fire`、`fire` 四行真值表、one-hot 下标对位、`std::is_same_v` 精确类型、环境字段不被改写 | AC-3 |
| `[leaf_api]` | `MemMappedRegBlockLeaf` `num_ports()==1 && active_port_count()==1`、adapter 注入 nullptr 接受/非空抛、`!knows`、`!hasPortManager`、`sideband_snapshot()` 清零/同拍采样/`valid=0` 保持、JSON 装配、`--list-types` 无新叶型 | AC-3/AC-1 |
| `[params]` | 非 object/非字符串/未知键/9 保留键/非法 kind/`cpphdl` OFF 抛/`create("cpphdl")==nullptr`/同 kind 幂等/异 kind tick 后抛/未 tick 替换强异常安全；`has("behavioral")`/未知 kind | AC-1/AC-5 |
| `[backend]` | OFF behavioral 对参考模型逐拍（合法读/写、非法读 7 成因、非法写 bad_last 排空、RO 写、RW 字节道、W1C 部分清位、`wstrb=0` 无 SE、SE 晚 1 拍与保持/count、复位恢复/SE 清零、背压 ≥2 拍、≥3 中间态复位 ≥10 拍、覆盖计数表、对拍器负控） | AC-5 |
| `[bridge]` | ON `has("cpphdl")==true`/`kind()=="cpphdl"`、cpphdl 对参考模型逐拍、behavioral↔cpphdl 差分、覆盖计数、`MemMappedRegBlockBackend` 非模板/精确 `step` 签名静态断言；ResetPolicy 类型 `static_assert`（Root/NoRoot）；`ctx_swap` 哨兵非 LIFO 双实例析构后 `ctx_curr_==ctx0` 由 §10 C7 的 ON 临时探针验证（测试 TU 不 include CppHDL 头）；编译负例/静态禁词/探针脚本命令在 build 目录复跑 | AC-4/AC-5 |
| `[d2]` | 通过 `scripts` 或直接编译断言检查（D2 断言块存在由 ON 编译验证；OFF 回归 `[stream_bundle][mem_mapped]` 由既有 target 跑） | AC-6 |

- 参考模型与覆盖计数器定义在测试匿名 namespace；每个定向/随机分段结束先排空到双方 `Idle` 且全 `valid=0`，再用合法读扫读全部 6 个寄存器（含写后/复位后/非法写后回读比对）。
- 夹具 `step()` 顺序：写环境拥有字段（维持未 `fire` 的 IN valid/payload、更新 OUT ready）→ `leaf.tick()` → 从 `leaf.last_beat()` 与 `leaf.sideband_snapshot()` 更新 scoreboard、清已 `fire` 输入 valid。
- OFF/ON 分支用 `has_mem_mapped_reg_block_backend("cpphdl")` 判定，ON-only 用例在 OFF 下明确跳过并记录（不得用空转 `SUCCEED` 冒充覆盖）。

## 12. AC 映射与验收取证

| AC | 设计落点 | 主取证 |
|---|---|---|
| AC-1 | §3 白名单、§4 符号、§5 禁令、§10 C1/C2/C3/C5 | 探针退出 0、编译负例诊断、params 用例、OFF 链接无 CppHDL、`--list-types` |
| AC-2 | §4.1、§7 | golden 断言 + `total_bits<sizeof*8` + ON `static_assert` 对账 + 负控 |
| AC-3 | §4.2/§4.4、§6.4、§11 | 方向/flip/fire 真值表/精确类型/sideband 清零与保持/环境字段夹具断言 |
| AC-4 | §5、§10 C5/C6、§11 `[bridge]` | 编译负例、静态禁词+正对照、ctx 哨兵、ResetPolicy static_assert、复位循环 |
| AC-5 | §4.3/§4.5、§6、§11 | OFF/ON 三方比对 + 覆盖计数 + 负控 + 真实 `ChMemMappedRegBlock` 实例 |
| AC-6 | §8、§3.2、§11 `[d2]` | D2 断言编译 + `git diff --name-only <base>`/untracked 白名单核对 + 既有 `[stream_bundle][mem_mapped]` 回归 |
| AC-7 | §4.1、§7 | 尾部追加前缀断言 + 篡改/重排负控 |
| AC-8 | §9、§10、正文复跑命令 | C++23 双探针 + C++17 探针 + OFF/ON 构建 + OFF ctest 新增失败 0 + ASan + 文档/Agent 闸 |

## 13. 风险与缓解

1. **布局 `/sizeof` 混淆/嵌套漏递归** ⇒ 手推 golden 含非字节对齐嵌套 + `total_bits < sizeof*8` + ON `get_bundle_layout` 递归对账 + 负控。
2. **`set_input_value` 截断/宽值 assert** ⇒ 帮助层显式掩码 + Debug/Release 脏高位用例（`ch_uint<4>` 写 `0x1F`/`0x10`）+ 编译负例。
3. **端口串接/未注册假绿** ⇒ 构造期绑定 `device_.io()` + `verify_bound_*` `data_map()` 归属/宽度检查，失败抛 `runtime_error`。
4. **SE 晚 1 拍/保持语义** ⇒ 参考模型与三方逐拍全 sideband 比对（含 `valid=0` 拍 addr/count 保持）+ 覆盖计数。
5. **首刀回归/白名单越界** ⇒ 冻结文件 hash / `git diff --name-only <base>` + untracked 清单核对；只允许 D27-5 部位。
6. **跨仓漂移/旧 `libcpphdl.a`** ⇒ 以 `baseline-snapshot.md` 的 CppHDL HEAD/diff/lib 哈希为基；仅只读核对，不改共享 CppHDL 仓；有实质差异交用户裁决。
7. **过度设计** ⇒ Non-Goals + 候选黑名单 + 不新增 variadic 槽/打包器/多接口聚合；`interface_channel.hh` variadic 仅元数据。
8. **测试源误入 `cpptlm_tests`** ⇒ `test/CMakeLists.txt` 在 `add_executable(cpptlm_tests ...)` 前 `list(REMOVE_ITEM ...)` + 独立 target 验证。

## 14. Open Questions

无。全部实现取舍已由 ADR-X.27 D27-1~D27-5 与 proposal Out of Scope 锁定；若实施期发现需改符号名或新增白名单外文件，按 ADR-GOV-01 Tier 1b 先受控修订 ADR-X.27，不在本 change 擅自扩围。
