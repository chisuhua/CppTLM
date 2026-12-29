// include/tlm_unit/mem_mapped_backend.hh
// 非模板 Backend 接口 + 工厂声明（ADR-X.26 D26-3）。⛔ 不含任何 CppHDL 类型。
// 命名空间：全局 `tlm_unit::mem_mapped`（与 L2 / L3 同域）。
// 作者 CppTLM Team / 日期 2026-12-29
#ifndef TLM_UNIT_MEM_MAPPED_BACKEND_HH
#define TLM_UNIT_MEM_MAPPED_BACKEND_HH

#include "tlm_unit/mem_mapped_leaf.hh"

#include <memory>
#include <string>

namespace tlm_unit::mem_mapped {

class MemMappedBackend {
public:
    virtual ~MemMappedBackend() = default;
    virtual const char* kind() const = 0;                   // "behavioral" | "cpphdl"
    virtual void reset() = 0;                               // 清 FSM/暂存；保 RAM 内容
    virtual void step(MemMappedSlaveLeafBase& leaf) = 0;    // 推进 1 拍（写 last_beat + L2 叶子字段）
};

/// 运行期查询（OFF 构建下 "cpphdl" 返回 false）。
bool has_backend(const char* kind);

/// 工厂；未知 kind 返回 nullptr。
std::unique_ptr<MemMappedBackend> create_mem_mapped_backend(const std::string& kind);

}  // namespace tlm_unit::mem_mapped

#endif  // TLM_UNIT_MEM_MAPPED_BACKEND_HH
