// include/tlm_unit/mem_mapped_reg_block_spec.hh
// GENERATED FILE — DO NOT EDIT.
// 由 CppHDL RegSpec 真源生成（本文件非真源；契约 docs/adr/ADR-X.28-regblock-spec-single-source-generated-table.md）。
// 真源路径: src/tlm_unit/mem_mapped_reg_block_spec_cpphdl.hh
// 生成命令: cpptlm_mem_mapped_reg_block_spec_gen --write include/tlm_unit/mem_mapped_reg_block_spec.hh
// 命名空间: tlm_unit::mem_mapped（与 L2/L3/Backend 同域）。
#ifndef TLM_UNIT_MEM_MAPPED_REG_BLOCK_SPEC_HH
#define TLM_UNIT_MEM_MAPPED_REG_BLOCK_SPEC_HH

#include <array>
#include <cstddef>
#include <cstdint>

namespace tlm_unit::mem_mapped {

enum class RegBlockAccess : unsigned { RO = 0, RW = 1, W1C = 2 };

struct RegBlockSpecEntry {
    uint32_t offset;
    unsigned width;
    uint64_t reset;
    unsigned access_code;  // 0=RO / 1=RW / 2=W1C
    bool read_side_effect;
    bool write_side_effect;
};

inline constexpr uint64_t kMemMappedRegBlockWindowBase = 0x10000000ull;
inline constexpr unsigned kMemMappedRegBlockWindowSize = 0x1000;
inline constexpr std::size_t kMemMappedRegBlockRegCount = 6;

struct MemMappedRegBlockTable {
    uint64_t window_base;
    unsigned window_size;
    std::array<RegBlockSpecEntry, kMemMappedRegBlockRegCount> entries;
};

inline constexpr MemMappedRegBlockTable kMemMappedRegBlockTable = {
    kMemMappedRegBlockWindowBase,
    kMemMappedRegBlockWindowSize,
    {{
        {0x00, 32, 0x11111111ull, 1, false, false},
        {0x04, 32, 0x5ull, 0, false, false},
        {0x08, 32, 0xFull, 2, false, false},
        {0x0C, 32, 0x0ull, 1, true, false},
        {0x10, 32, 0x0ull, 1, false, true},
        {0x14, 8, 0xFFull, 1, false, false},
    }},
};

namespace detail {

constexpr uint64_t reg_block_mask(unsigned width) {
    if (width >= 64) {
        return ~uint64_t{0};
    }
    if (width == 0) {
        return 0;
    }
    return (uint64_t{1} << width) - 1;
}

constexpr bool reg_block_table_valid(const MemMappedRegBlockTable& t) {
    if (t.window_size == 0 || (t.window_size & (t.window_size - 1)) != 0) {
        return false;
    }
    if ((t.window_base & (static_cast<uint64_t>(t.window_size) - 1)) != 0) {
        return false;
    }
    for (std::size_t i = 0; i < t.entries.size(); ++i) {
        const auto& e = t.entries[i];
        if (e.offset % 4 != 0 || e.width == 0 || e.width > 32) {
            return false;
        }
        if (e.access_code > 2) {
            return false;
        }
        const uint64_t si = e.offset;
        const uint64_t ei = si + (e.width + 7) / 8;
        for (std::size_t j = i + 1; j < t.entries.size(); ++j) {
            const auto& o = t.entries[j];
            const uint64_t sj = o.offset;
            const uint64_t ej = sj + (o.width + 7) / 8;
            if (si < ej && sj < ei) {
                return false;
            }
        }
    }
    return true;
}

static_assert(reg_block_table_valid(kMemMappedRegBlockTable),
              "tlm_unit::mem_mapped: kMemMappedRegBlockTable violates RegSpec constraints");

}  // namespace detail

}  // namespace tlm_unit::mem_mapped

#endif  // TLM_UNIT_MEM_MAPPED_REG_BLOCK_SPEC_HH
