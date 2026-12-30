// src/tlm_unit/mem_mapped_reg_block_spec_cpphdl.hh
// RegBlock 寄存器描述的唯一人工维护真源（CppHDL ch::ch_dev::ChRegSpec）。
// 仅 ON 桥与生成器包含；不进 include/。
// 契约：docs/adr/ADR-X.28-regblock-spec-single-source-generated-table.md D28-1。
#ifndef TLM_UNIT_MEM_MAPPED_REG_BLOCK_SPEC_CPPHDL_HH
#define TLM_UNIT_MEM_MAPPED_REG_BLOCK_SPEC_CPPHDL_HH

#include "ch-dev/ch_dev_common.h"

namespace tlm_unit::mem_mapped {

using MemMappedRegBlockTestSpec = ch::ch_dev::ChRegSpec<
    0x10000000ull, 0x1000,
    ch::ch_dev::RegEntry<0x00, 32, 0x11111111ull, ch::ch_dev::RegAccess::RW>,
    ch::ch_dev::RegEntry<0x04, 32, 0x5ull, ch::ch_dev::RegAccess::RO>,
    ch::ch_dev::RegEntry<0x08, 32, 0xFull, ch::ch_dev::RegAccess::W1C>,
    ch::ch_dev::RegEntry<0x0C, 32, 0ull, ch::ch_dev::RegAccess::RW, true, false>,
    ch::ch_dev::RegEntry<0x10, 32, 0ull, ch::ch_dev::RegAccess::RW, false, true>,
    ch::ch_dev::RegEntry<0x14, 8, 0xFFull, ch::ch_dev::RegAccess::RW>>;

}  // namespace tlm_unit::mem_mapped

#endif  // TLM_UNIT_MEM_MAPPED_REG_BLOCK_SPEC_CPPHDL_HH
