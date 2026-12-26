// scripts/test/deprecated_attribute_effect_probe.cc
//
// **探针源文件**（change `cpptlm-deprecation-attribute-enforcement`）
//
// ── 用途 ──────────────────────────────────────────────────────────────────
//   证明 3 个「已废弃」类的 `[[deprecated]]` 属性在**编译器层真的生效**
//   （而不是被 GCC 静默忽略 ⇒ 声明意图为零强制）。
//
//   ⚠️ 本文件**故意**不加任何 `#pragma GCC diagnostic` 抑制、也**故意**产生弃用警告
//      —— 它只由 `scripts/test/deprecated_attribute_effect_check.sh` 以
//      `-fsyntax-only` 编译（**不进任何构建目标**；`test/` 的 CMake GLOB 只扫
//      `test/test_*.cc`，`scripts/` 不在编译面）⇒ 不污染全量构建日志。
//
//   ⚠️ 与 `scripts/test/deprecated_attribute_position_check.sh`（位置闸）**互补**：
//      · 位置闸：查**源码文本**形态（`[[deprecated]]` 不得写在 `class`/`struct` 之前）；
//      · 本探针：查**编译器实际行为**（属性是否被采纳、是否产生弃用诊断）。
//      两者都绿 ⇒ 「写法形态正确」+「编译器真的执行」同时成立。
//
// 被探针的 3 个符号（per AGENTS.md KEY INVARIANTS + ADR-CEP-07A IC1）：
//   · `tlm::gpu::PcieEndpointTLM` —— 已废弃（use PcieEndpointIP instead）
//   · `CoherenceDomain`            —— 已退役（per ADR-CEP-07A IC1）
//   · `DomainRegistry`             —— 已退役（per ADR-CEP-07A IC1）

#include "core/coherence_domain.hh"
#include "tlm_legacy/gpu/pcie_endpoint_tlm.h"

// 三个弃用符号各作为**参数类型**出现一次 ⇒ 属性生效时编译器必须各报一条
// `-Wdeprecated-declarations`；属性被忽略（写法错位）时则**一条都不会有**。
void deprecated_attribute_effect_probe(CoherenceDomain* domain,
                                        DomainRegistry* registry,
                                        tlm::gpu::PcieEndpointTLM* endpoint) {
    (void)domain;
    (void)registry;
    (void)endpoint;
}
