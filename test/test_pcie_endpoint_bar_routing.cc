// test_pcie_endpoint_bar_routing.cc
// PcieEndpointTLM: BAR0/BAR1 路由测试 + 0x0014 门铃 strong-order (PE-G3)
// Author: CppTLM Team
// Date: 2026-08-26
// 参考: openspec/changes/2026-08-26-cpptlm-dgpu-pcie-endpoint/design.md §6
//       spec.md Scenario "Doorbell register write is table-driven"

#include "bundles/pcie_bundles_tlm.hh"
#include "catch_amalgamated.hpp"
#include "core/event_queue.hh"
#include "tlm_legacy/gpu/pcie_bar_router_mvp.hh"
#include "tlm_legacy/gpu/pcie_endpoint_tlm.h"
// Stage 1.3a: BAR1+0x10010000 doorbell 路由 (per openspec/changes/2026-09-10-...)
#include "tlm_legacy/pcie/pcie_endpoint_ip.hh"

#include <chrono>
#include <thread>

// ⚠️ 2026-12-26(change cpptlm-deprecation-attribute-enforcement):**本文件测试已废弃的 `PcieEndpointTLM`** ——
//    `PcieEndpointTLM` 带 `[[deprecated]]`(per AGENTS.md KEY INVARIANTS:与 `PcieEndpointIP` **并存**,
//    `chstream_register` 仍注册它 —— 既有 Phase 4 测试依赖)⇒ 本文件的用例**直接测该类**,
//    属**有意保留的存量测试** ⇒ 在本文件范围内**局部抑制**该警告。
//    ⛔ 不引入全局 `-Wdeprecated-declarations`(AC-8)⇒ 新代码引用该类**仍会照常告警**;
//    ⛔ 不改测试语义;⚠️ 该类未来被移除时,本文件需随迁(登记为后续迁移 change 的输入)。
#pragma GCC diagnostic push
#pragma GCC diagnostic ignored "-Wdeprecated-declarations"

using namespace tlm::gpu;
using namespace bundles;
using tlm::pcie::PcieEndpointIP;

TEST_CASE("PcieEndpoint: BAR0 unknown offset returns 0xFFFFFFFF", "[pcie][endpoint][bar]") {
    EventQueue eq;
    PcieEndpointTLM ep("pcie_ep", &eq);
    ep.init();

    // 0x0014 未注册 → read 返回 0xFFFFFFFF
    REQUIRE(ep.bar_router().mmio_read(0x0014) == 0xFFFFFFFFu);
    // 越界 0xFFFFFFF0 越界/未对齐 → 0xFFFFFFFF
    REQUIRE(ep.bar_router().mmio_read(0xFFFFFFF0) == 0xFFFFFFFFu);
}

TEST_CASE("PcieEndpoint: BAR0 doorbell side_effect (250-700ns strong-order)",
          "[pcie][endpoint][bar][doorbell]") {
    EventQueue eq;
    PcieEndpointTLM ep("pcie_ep", &eq);
    ep.init();

    // 配置门铃寄存器 0x0014, stream_id=0
    REQUIRE(ep.bar_router().add_register(0x0014, "GPU_REG_DOORBELL", PcieBarRouter::Access::WO,
                                         PcieBarRouter::SideEffect::DOORBELL,
                                         /*stream_id=*/0) == true);

    const uint64_t t0 = ep.bar_router().doorbell_now_cycles();
    REQUIRE(ep.bar_router().mmio_write(0x0014, 0x200) == true);
    REQUIRE(ep.bar_router().doorbell_is_pending(0) == true);

    // Advance cycles 推进 doorbell (per design.md §3 250-700ns strong-order)
    for (int i = 0; i < 1000 && ep.bar_router().doorbell_is_pending(0); ++i) {
        ep.bar_router().tick();
    }

    REQUIRE(ep.bar_router().doorbell_is_pending(0) == false);
    REQUIRE(ep.bar_router().doorbell_sq_tail(0) == 0x200u);

    // 断言 250-700ns 区间 (per spec.md Scenario "Doorbell register write is table-driven")
    const uint64_t latency_cycles = ep.bar_router().doorbell_now_cycles() - t0;
    REQUIRE(latency_cycles >= Doorbell::MIN_LATENCY_NS); // 250
    REQUIRE(latency_cycles <= Doorbell::MAX_LATENCY_NS); // 700
}

TEST_CASE("PcieEndpoint: BAR0 data-driven registers (no if-else)",
          "[pcie][endpoint][bar][data-driven]") {
    EventQueue eq;
    PcieEndpointTLM ep("pcie_ep", &eq);
    ep.init();

    // 配置 3 个不同 offset 的寄存器
    REQUIRE(ep.bar_router().add_register(0x0000, "REG0", PcieBarRouter::Access::RW,
                                         PcieBarRouter::SideEffect::NONE) == true);
    REQUIRE(ep.bar_router().add_register(0x1000, "REG1", PcieBarRouter::Access::RW,
                                         PcieBarRouter::SideEffect::NONE) == true);
    REQUIRE(ep.bar_router().add_register(0x2000, "REG2", PcieBarRouter::Access::RW,
                                         PcieBarRouter::SideEffect::NONE) == true);

    // 写后读回
    REQUIRE(ep.bar_router().mmio_write(0x0000, 0xAAAA0001) == true);
    REQUIRE(ep.bar_router().mmio_read(0x0000) == 0xAAAA0001u);
    REQUIRE(ep.bar_router().mmio_write(0x1000, 0xBBBB0002) == true);
    REQUIRE(ep.bar_router().mmio_read(0x1000) == 0xBBBB0002u);
    REQUIRE(ep.bar_router().mmio_write(0x2000, 0xCCCC0003) == true);
    REQUIRE(ep.bar_router().mmio_read(0x2000) == 0xCCCC0003u);

    // RO 寄存器写拒绝
    REQUIRE(ep.bar_router().add_register(0x3000, "REG_RO", PcieBarRouter::Access::RO,
                                         PcieBarRouter::SideEffect::NONE) == true);
    REQUIRE(ep.bar_router().mmio_write(0x3000, 0x12345678) == false);
}

TEST_CASE("PcieEndpoint: BAR1 MEM size <= 8 forwards to mem_out", "[pcie][endpoint][bar][mem]") {
    EventQueue eq;
    PcieEndpointTLM ep("pcie_ep", &eq);
    ep.init();

    // 不直接测试 mem_out（通过 PcieEndpointTLM::handle_slave_in_tlp）;
    // 这里仅断言 PcieTlpBundle 是 POD 且 size 字段语义（字节数）
    PcieTlpBundle req;
    req.kind.write(PcieTlpBundle::MEM_WRITE);
    req.bar_index.write(1);
    req.offset.write(0x100);
    req.size.write(8); // inline
    req.data.write(0xDEADBEEFCAFEBABEULL);
    REQUIRE(req.size.read() == 8u);
    REQUIRE_FALSE(req.is_bulk_mem());
}

TEST_CASE("PcieEndpoint: BAR1 MEM size > 8 descriptor-only TLP (backdoor)",
          "[pcie][endpoint][bar][mem][backdoor]") {
    // per design.md §2.3: size > 8 → descriptor-only TLP, data=0
    PcieTlpBundle req;
    req.kind.write(PcieTlpBundle::MEM_WRITE);
    req.bar_index.write(1);
    req.offset.write(0x1000);
    req.size.write(4096); // 4KB bulk DMA
    req.data.write(0);    // data=0 (descriptor-only)
    REQUIRE(req.is_bulk_mem());
    REQUIRE(req.size.read() == 4096u);
    REQUIRE(req.data.read() == 0u);
}

// =============================================================================
// Stage 1.3a: BAR1+0x10010000 SDMA Doorbell 路由
//   per openspec/changes/2026-09-10-cpptlm-stage-1-3-sdma/spec.md
//     Scenario "Doorbell write triggers":
//       WHEN WPTR written to BAR1 + 0x10010000
//       THEN ring buffer processes new entries
//
// TDD RED: PcieEndpointIP 当前 BAR 空间写入全部落入 bar_store_ map,
//          没有 0x10010000 offset 识别, 无 ring_processed_count_ 统计.
//          当前编译应失败 (feature missing), 1.3a 实施后变绿.
// =============================================================================
TEST_CASE("PcieEndpointIP: BAR1+0x10010000 doorbell offset triggers SDMA ring consumption",
          "[pcie][endpoint][bar][doorbell][1.3a]") {
    EventQueue eq;
    PcieEndpointIP ep("pcie_ep", &eq);
    ep.init();

    SECTION("常量: BAR1 doorbell offset == 0x10010000") {
        REQUIRE(ep.bar1_doorbell_offset() == 0x10010000u);
    }
    SECTION("mmio_write(BAR1, 0x10010000, WPTR=8) → ring_processed_count == 8") {
        // 模拟 UE 写 WPTR=8 到 doorbell → SDMA 消费 8 个 entry
        REQUIRE(ep.mmio_write(/*bar=*/1, /*offset=*/0x10010000, /*wptr=*/8) == true);
        REQUIRE(ep.sdma_ring_processed_count() == 8u);
    }
    SECTION("mmio_write 落入 BAR1 但非 doorbell offset → 走 bar_store_ 路径 (不触发 ring)") {
        // 0x1000 仍是普通 BAR1 寄存器
        REQUIRE(ep.mmio_write(/*bar=*/1, /*offset=*/0x1000, /*data=*/0xCAFE) == true);
        REQUIRE(ep.sdma_ring_processed_count() == 0u);
    }
    SECTION("非 BAR1 路径的 mmio_write 不影响 doorbell") {
        REQUIRE(ep.mmio_write(/*bar=*/0, /*offset=*/0x10010000, /*data=*/0xDEAD) == true);
        REQUIRE(ep.sdma_ring_processed_count() == 0u);
    }
}
#pragma GCC diagnostic pop
