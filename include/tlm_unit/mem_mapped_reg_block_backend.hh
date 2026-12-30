// include/tlm_unit/mem_mapped_reg_block_backend.hh
// 非模板 RegBlock Backend 接口 + 独立工厂声明（ADR-X.27 D27-3）。
// ⛔ 不含任何 CppHDL 类型；不触碰冻结的 mem_mapped_ram_leaf.cc 工厂。
// 作者 CppTLM Team / 日期 2026-12-30
#ifndef TLM_UNIT_MEM_MAPPED_REG_BLOCK_BACKEND_HH
#define TLM_UNIT_MEM_MAPPED_REG_BLOCK_BACKEND_HH

#include "tlm_unit/mem_mapped_reg_block_leaf.hh"

#include <memory>
#include <string>

namespace tlm_unit::mem_mapped {

class MemMappedRegBlockBackend {
public:
    virtual ~MemMappedRegBlockBackend() = default;
    virtual const char* kind() const = 0;  // "behavioral" | "cpphdl"
    virtual void reset() = 0;              // 清 FSM/暂存/SE，恢复寄存器 reset
    virtual void step(MemMappedRegBlockLeaf& leaf) = 0;
};

bool has_mem_mapped_reg_block_backend(const char* kind);
std::unique_ptr<MemMappedRegBlockBackend>
create_mem_mapped_reg_block_backend(const std::string& kind);

}  // namespace tlm_unit::mem_mapped

#endif  // TLM_UNIT_MEM_MAPPED_REG_BLOCK_BACKEND_HH
