// test/test_dgpu_board_no_legacy_flags.cc
// A.6 (cpptlm-driver-visible-minimal-soc 2026-10-08): DGpuBoard public API guard
//
// 双标签 [realip][pin-contract] per handoff §9.2 #10 防 vacuous pass.
//
// Author: CppTLM Team / Date: 2026-10-08

#include "tlm_legacy/gpu/dgpu_board_shell.hh"

#include <catch_amalgamated.hpp>

TEST_CASE("DGpuBoard public API marker (C.3.0 rewrite, ACTIVE pending C.3.1)",
          "[realip][pin-contract]") {
    tlm::gpu::DGpuBoard board("test_board");

    // 构造后默认状态（行为断言）
    REQUIRE(board.device_id() == 0);
    REQUIRE(board.simulation_mode() == tlm::gpu::DGpuBoard::SimulationMode::Functional);
    REQUIRE(board.current_cycle() == 0);
}

TEST_CASE("DGpuBoard no legacy setters called (C.3.0 compile-safe placeholder)",
          "[realip][pin-contract]") {
    tlm::gpu::DGpuBoard board("test_board_2");

    // 未注入 controller / 未 init ⇒ 三个 accessor 均 nullptr
    REQUIRE(board.controller_ip() == nullptr);
    REQUIRE(board.pcie_ep() == nullptr);
    REQUIRE(board.sdma_engine() == nullptr);
}