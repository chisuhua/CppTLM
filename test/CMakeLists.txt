# test/CMakeLists.txt
# 使用本地预编译的 Catch2（catch_amalgamated.cpp/.hpp）
# 避免 GitHub 网络下载问题
include_directories(${CMAKE_CURRENT_SOURCE_DIR})

file(GLOB TEST_SOURCES "test_*.cc")
# s2 W3 T-s2-1: test_doorbell_strong_order_mvp.cc 由上述 GLOB 自动收录
# test_cppHDL_smoke.cc 需要 CppHDL 头文件 (ch.hpp 等)，
# 仅当 BUILD_RTL=ON 时可编译。它已在 test/rtl/CMakeLists.txt 中
# 按 BUILD_RTL 条件注册（产生 cpptlm_rtl_tests），主测试 target
# 不链接 CppHDL include 路径，因此无条件包含会导致 build 失败。
if(NOT BUILD_RTL)
    list(REMOVE_ITEM TEST_SOURCES
        "${CMAKE_CURRENT_SOURCE_DIR}/test_cppHDL_smoke.cc")
endif()

# HSK-8 Phase 2 Step 5+: S1 的 12 个 test_ptx_emu_facade_* 和
# test_cuda_core_adapter_mvp_* 已物理删除 (依赖旧 PTX-EMU 内部头 c2038a93 接口,
# 与新 PTX-EMU fcdad151 IPtxEmuDevice 抽象不兼容). 后续 PR (Step 6+) 将基于
# IPtxEmuDevice 实际 API (init/sm_exe_once/attach_timing/get_warp_status 等 13 个方法)
# 重新设计测试, 重命名为 test_ptxemu_public_api_*.cc / test_cuda_core_adapter_*.cc.

# ==============================================================================
# Stream Bundle 叶子层：独立测试可执行文件
# ==============================================================================
# 主 cpptlm_tests 不链 cpptlm_core 之外的叶子库 ⇒ 本测试必须从 GLOB 结果中移出，
# 否则会被 file(GLOB "test_*.cc") 收进主二进制而链接失败。
# ⚠️ ADR-X.29 例外：`test_mem_mapped_protocol_exts.cc` 留在 cpptlm_tests 内承载
#    AC-22 的「双二进制取证」进程内注册表断言（cpptlm_tests 已链 cpptlm_stream_bundle_leaf，
#    口径同 `cpptlm-tlm-unit-json-assembly` design §双二进制）。
list(REMOVE_ITEM TEST_SOURCES
    "${CMAKE_CURRENT_SOURCE_DIR}/test_stream_bundle_mem_mapped.cc"
    "${CMAKE_CURRENT_SOURCE_DIR}/test_stream_bundle_reg_block.cc"
    # ADR-X.29: 流量发生器 master/shell 测试（需 cpptlm_stream_bundle_leaf 完整符号 ⇒ 独立 target）
    "${CMAKE_CURRENT_SOURCE_DIR}/test_mem_mapped_traffic_gen_master.cc"
    "${CMAKE_CURRENT_SOURCE_DIR}/test_mem_mapped_traffic_gen_shell.cc")

add_executable(cpptlm_stream_bundle_tests
    test_stream_bundle_mem_mapped.cc
    catch_amalgamated.cpp
)
target_include_directories(cpptlm_stream_bundle_tests PRIVATE ${CMAKE_CURRENT_SOURCE_DIR})
# 注意：本 target 继承根 CMakeLists 的 CMAKE_CXX_STANDARD 23（Task 16 需 include
# core/module_factory.hh，其含 C++23 <print>）。叶子**库**才是 C++17；
# 其 5 个公共头的 C++17 洁净性由 AC-2 的独立 -std=c++17 探针证明，不由本二进制证明。
target_link_libraries(cpptlm_stream_bundle_tests PRIVATE
    cpptlm_core
    cpptlm_stream_bundle_leaf
)
if(CPPTLM_WITH_MEM_MAPPED_CPPHDL_BRIDGE)
    target_link_libraries(cpptlm_stream_bundle_tests PRIVATE cpptlm_mem_mapped_cpphdl_bridge)
endif()
add_test(NAME stream_bundle_mem_mapped
         COMMAND cpptlm_stream_bundle_tests "[stream_bundle][mem_mapped]" -r compact)

# ADR-X.27: 业务接口 Bundle generalization / RegBlock 第二真实组件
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

# ADR-X.29 / ADR-X.30: TlmUnit 流量发生器（跨壳双层：生成器壳 ⇄ Packet ⇄ 对端壳 ⇄ DUT 叶）
add_executable(cpptlm_traffic_generator_tests
    test_mem_mapped_protocol_exts.cc
    catch_amalgamated.cpp
)
if(EXISTS "${CMAKE_CURRENT_SOURCE_DIR}/test_mem_mapped_traffic_gen_master.cc")
    target_sources(cpptlm_traffic_generator_tests PRIVATE test_mem_mapped_traffic_gen_master.cc)
endif()
if(EXISTS "${CMAKE_CURRENT_SOURCE_DIR}/test_mem_mapped_traffic_gen_shell.cc")
    target_sources(cpptlm_traffic_generator_tests PRIVATE test_mem_mapped_traffic_gen_shell.cc)
endif()
target_include_directories(cpptlm_traffic_generator_tests PRIVATE ${CMAKE_CURRENT_SOURCE_DIR})
target_compile_definitions(cpptlm_traffic_generator_tests PRIVATE
    CPPTLM_SOURCE_DIR="${CMAKE_SOURCE_DIR}"
    CPPTLM_CXX_COMPILER="${CMAKE_CXX_COMPILER}")
target_link_libraries(cpptlm_traffic_generator_tests PRIVATE
    cpptlm_core
    cpptlm_stream_bundle_leaf
)
if(CPPTLM_WITH_MEM_MAPPED_CPPHDL_BRIDGE)
    target_link_libraries(cpptlm_traffic_generator_tests PRIVATE
        cpptlm_mem_mapped_cpphdl_bridge)
endif()
add_test(NAME traffic_generator_ext
         COMMAND cpptlm_traffic_generator_tests "[traffic_gen][ext]" -r compact)
# AC-22 双二进制：cpptlm_tests 进程内注册表断言（`ensure_*_registered()` 经 leaf 库链接可达）
add_test(NAME traffic_generator_registry_in_cpptlm_tests
         COMMAND cpptlm_tests "[traffic_gen][ext]" -r compact)
if(EXISTS "${CMAKE_CURRENT_SOURCE_DIR}/test_mem_mapped_traffic_gen_master.cc")
    add_test(NAME traffic_generator_master
             COMMAND cpptlm_traffic_generator_tests "[traffic_gen][master]" -r compact)
endif()
if(EXISTS "${CMAKE_CURRENT_SOURCE_DIR}/test_mem_mapped_traffic_gen_shell.cc")
    add_test(NAME traffic_generator_shell
             COMMAND cpptlm_traffic_generator_tests "[traffic_gen][shell]" -r compact)
endif()

# ADR-X.29 D29-7 / AC-6 / AC-14：Packet 层业务无关机械闸（双向 fixture 自测 + 仓内现状）
add_test(NAME tlm_unit_packet_business_neutral_check
         COMMAND bash ${CMAKE_SOURCE_DIR}/scripts/test/tlm_unit_packet_business_neutral_check.sh)
add_test(NAME tlm_unit_packet_business_neutral_check_selftest
         COMMAND bash ${CMAKE_SOURCE_DIR}/scripts/test/tlm_unit_packet_business_neutral_check.sh
                 --selftest)
set_tests_properties(tlm_unit_packet_business_neutral_check
                     tlm_unit_packet_business_neutral_check_selftest
                     PROPERTIES WORKING_DIRECTORY ${CMAKE_SOURCE_DIR})

# ADR-X.28 D28-4: RegBlock spec 生成新鲜度检查（仅 ON；受 BUILD_TESTS 门控由根 CMake 保证）
if(CPPTLM_WITH_MEM_MAPPED_CPPHDL_BRIDGE)
    add_test(NAME regblock_spec_freshness
             COMMAND $<TARGET_FILE:cpptlm_mem_mapped_reg_block_spec_gen>
                     --check ${CMAKE_SOURCE_DIR}/include/tlm_unit/mem_mapped_reg_block_spec.hh)
endif()

# 将 Catch2 amalgamated 源直接加入编译（避免外部依赖）
add_executable(cpptlm_tests ${TEST_SOURCES} catch_amalgamated.cpp)

target_include_directories(cpptlm_tests PRIVATE ${CMAKE_CURRENT_SOURCE_DIR})

if(USE_SYSTEMC_STUB)
    target_compile_definitions(cpptlm_tests PRIVATE USE_SYSTEMC_STUB)
else()
    find_library(SYSTEMC_LIB systemc HINTS /usr/lib/x86_64-linux-gnu)
    target_link_libraries(cpptlm_tests PRIVATE ${SYSTEMC_LIB})
endif()

target_link_libraries(cpptlm_tests PRIVATE cpptlm_core)
# ADR-X.29 / AC-22：两壳落叶侧库；cpptlm_tests 经 ensure_*_registered() / 进程内注册表断言
# 取证「双二进制」（口径同 `cpptlm-tlm-unit-json-assembly` design §双二进制）。
target_link_libraries(cpptlm_tests PRIVATE cpptlm_stream_bundle_leaf)
if(CPPTLM_WITH_MEM_MAPPED_CPPHDL_BRIDGE)
    target_link_libraries(cpptlm_tests PRIVATE cpptlm_mem_mapped_cpphdl_bridge)
endif()
# T-W3-2 (T-ae-3): link cpptlm_emulator SHARED 库让 19 forward ABI 符号在
# 测试二进制中可解析 (test_cpptlm_emulator_abi.cc + test_cpptlm_emulator_registry.cc).
target_link_libraries(cpptlm_tests PRIVATE cpptlm_emulator)
if(CPPTLM_WITH_PTX_EMU)
    # HSK-8 Phase 2 Step 6: cpptlm_tests 同样需要 PTX-EMU shared libs
    # (libptxemu_device.so / libptxsim.so / libcudart.so 提供 PTX-EMU 内部符号).
    target_link_libraries(cpptlm_tests PRIVATE
        ptxemu_device ptxsim ptx_parser ptxir cudart)
    # HSK-8 Phase 2 P0-1 任务 1: 传递 CPPTLM_WITH_PTX_EMU 宏给测试源
    # (test_cuda_core_adapter_timing.cc 等 ON-only 测试用 #ifdef 保护).
    target_compile_definitions(cpptlm_tests PRIVATE CPPTLM_WITH_PTX_EMU=1)
endif()

# change `cpptlm-tlm-unit-payload-type-validation`: 负例**独立进程**探针
#   为什么不进 cpptlm_tests：A-7 用例把 payload_type_registry 填满 256 且不清理 ⇒
#   单进程内**不存在未注册 id** ⇒ 负例（未注册 ⇒ 拒绝）不可构造（AC-2/3/4/5/12/15）。
#   ⛔ 文件放在 test/isolated/（不匹配上面的 `test_*.cc` GLOB ⇒ 不进主二进制）。
#   ⛔ 只 link cpptlm_core（不 link 测试主二进制）⇒ 进程启动时注册表为空（AC-15 可达）。
add_executable(cpptlm_tlm_unit_payload_type_probe
    isolated/tlm_unit_payload_type_probe.cc)
target_link_libraries(cpptlm_tlm_unit_payload_type_probe PRIVATE cpptlm_core)
if(USE_SYSTEMC_STUB)
    target_compile_definitions(cpptlm_tlm_unit_payload_type_probe PRIVATE USE_SYSTEMC_STUB)
else()
    target_link_libraries(cpptlm_tlm_unit_payload_type_probe PRIVATE ${SYSTEMC_LIB})
endif()
add_test(NAME tlm_unit_payload_type_probe
         COMMAND cpptlm_tlm_unit_payload_type_probe)

include(CTest)
# 注意：不需要 include(Catch)，因为使用的是 catch_amalgamated.cpp

# sdma-engine T-sd-3: 注册 sdma_engine 系列测试到 ctest
# (per openspec/changes/2026-08-26-cpptlm-dgpu-sdma-engine/tasks.md §T-sd-3)
# 通过 ctest 标签 + Catch2 -t 标志过滤到对应测试
add_test(NAME sdma_engine COMMAND cpptlm_tests "[sdma]" -r compact)
# 队列 #8 `cpptlm-cep-chi-rnf-subset`:CHI RN-F subset 的实例面 + 真插件引擎判据(CR-01 ~ CR-14)
add_test(NAME cep_chi_rnf_subset COMMAND cpptlm_tests "[cep][chi-rnf]" -r compact)

# 队列 #9 `cpptlm-cep-mesif-adapter` 的 R-1 裁决落地:权威迁移 + 第 6 种 SharerTracker 实现
add_test(NAME cep_authority_migration COMMAND cpptlm_tests "[cep][authority-migration]" -r compact)

# 队列 #9 `cpptlm-cep-mesif-adapter` 的**规约层**判据(MESIF 状态机规约 + 5→4 perm 投影表)
add_test(NAME cep_mesif_state_spec COMMAND cpptlm_tests "[cep][mesif-state-spec]" -r compact)

# change `cep-protocol-engine-capability-declaration`：协议引擎承载能力声明面
#   J-1 在飞建模一致(编译期) / J-2 双向零 orphan / J-2b 声明自洽 / J-3 瞬态态策略(编译期)
add_test(NAME cep_engine_capabilities COMMAND cpptlm_tests "[cep][engine_capabilities]" -r compact)
# 同 change 的契约闸：实例集双向零 orphan + 引擎头文件集反向存在性 + probe TU 编译失败验证
add_test(NAME cep_engine_capabilities_check
         COMMAND bash ${CMAKE_SOURCE_DIR}/scripts/test/cep_engine_capabilities_check.sh)

# change `cep-hop-timing-capability-declaration`：协议语义层的 hop / 时序模型声明面
#   J-5 编译期否定断言(引擎零 hop / 时序 API) / J-1 双向零 orphan / J-2 自洽 / J-3 现状锁
add_test(NAME cep_hop_timing_capabilities
         COMMAND cpptlm_tests "[cep][hop_timing]" -r compact)
# 同 change 的契约闸：现状锁 + 引擎层反向存在性(去注释扫描) + 载体层事实存在性 + 3 条反向 fixture
add_test(NAME cep_hop_timing_capabilities_check
         COMMAND bash ${CMAKE_SOURCE_DIR}/scripts/test/cep_hop_timing_capabilities_check.sh)

# change `cep-fence-consistency-effect-derivation`：fence 一致性效果的派生声明面
#   编译期：逐行 effect == derive(行输入) + 独立 oracle(硬编码期望表) + 死分支合成行正控
#   运行期：输入副本漂移(⇄ protocol_instances.json) + 双向零 orphan + 诚实边界常量
add_test(NAME cep_fence_effects
         COMMAND cpptlm_tests "[cep][fence_effects]" -r compact)
# 同 change 的契约闸：独立 oracle + 输入副本漂移 + 域外必红 + JSON 缺键必红 + 2 条反向 fixture(拷贝根)
add_test(NAME cep_fence_effects_check
         COMMAND bash ${CMAKE_SOURCE_DIR}/scripts/test/cep_fence_effects_check.sh)

# docs/research/oswald：CEP × Gen 族 gap 分析的**论文侧溯源闸**
#   抽取件 sha256 + 21 条承重论断的行级锚点(行区间/关键字/区间 sha256) + 索引↔manifest 双向零 orphan
#   + 论文原文已物化时的 sha256 校验(未物化 ⇒ SKIP，⛔ 不当绿)
add_test(NAME cep_oswald_provenance_check
         COMMAND bash ${CMAKE_SOURCE_DIR}/scripts/test/cep_oswald_provenance_check.sh)

# board-soc-split T-bs-1: DGpuSoc 容器测试
# (per openspec/changes/2026-08-26-cpptlm-dgpu-board-soc-split/tasks.md §T-bs-1)
add_test(NAME test_dgpu_soc_from_config COMMAND cpptlm_tests "[dgpu][json]" -r compact)
add_test(NAME test_dgpu_board_shell_abi COMMAND cpptlm_tests "[dgpu][shell]" -r compact)

# T-W3-3 D15 (5425c45) 端到端回归: SOC 真正实例化后 wrapper 转发到 PcieEndpointTLM
add_test(NAME test_dgpu_board_d15_regression
         COMMAND cpptlm_tests "[dgpu][shell][d15][regression]" -r compact)

# T-W3-3 ABI: msix_* 转发测试 (D15 修复后 SOC 真正实例化 → 返 0)
# 注: lookup_register 已于 T-ABI-2 阶段从 ABI 表面删除
# (per openspec/changes/cpptlm-abi-slimming)
add_test(NAME test_cpptlm_emulator_msix COMMAND cpptlm_tests "[abi][msix][t-w3-3]" -r compact)

# cpptlm_emulator ABI tests: create_by_id(0) 读 cwd 相对 configs/dgpu_board_v1.json,
# ctest 默认 cwd=build/ 加载失败 → SOC 未实例化 → wrapper 返 -38 而非 0/-22.
# WORKING_DIRECTORY 设回仓库根,让 config 路径解析正确。
set_tests_properties(test_cpptlm_emulator_msix
                 PROPERTIES WORKING_DIRECTORY ${CMAKE_SOURCE_DIR})

# s3 W5-6: Pm4Decoder + CommandProcessor + TmuDispatchProcessor 测试
# (per openspec/changes/2026-08-21-cpptlm-v05-mvp-s3-command-pipeline/tasks.md §T-s3-1/2/3)
# 每个 add_test 用对应 Catch2 标签过滤;测试文件由 file(GLOB TEST_SOURCES ...) 自动收录
add_test(NAME test_pm4_decoder_mvp COMMAND cpptlm_tests "[pm4-decoder][mvp]" -r compact)
add_test(NAME test_command_processor_mvp COMMAND cpptlm_tests "[command-processor][mvp]" -r compact)
add_test(NAME test_tmu_dispatch_processor_tlm COMMAND cpptlm_tests "[tmu][mvp][glue]" -r compact)
add_test(NAME test_pm4_decoder_mvp_integration COMMAND cpptlm_tests "[pm4-decoder-integration]" -r compact)

# 2026-08-28 cpptlm-dgpu-pcie-slice-prerequisites (T-prereq-1..5 前置测试)
# (per openspec/changes/2026-08-28-cpptlm-dgpu-pcie-slice-prerequisites/tasks.md §T-prereq-6)
# NAMING CONVENTION: add_test NAME 严格匹配文件名前缀去 'test_' (per Metis naming review)
add_test(NAME pcie_slice_wire_format_snapshot COMMAND cpptlm_tests "[pcie][slice][wire-format]" -r compact)
add_test(NAME sdma_engine_translate_boundary COMMAND cpptlm_tests "[sdma][translate-boundary]" -r compact)
add_test(NAME pcie_endpoint_msix_state COMMAND cpptlm_tests "[pcie][endpoint][msix][state]" -r compact)
add_test(NAME pcie_endpoint_doorbell_queue COMMAND cpptlm_tests "[pcie][endpoint][doorbell][queue]" -r compact)
add_test(NAME sdma_engine_backdoor_isolation COMMAND cpptlm_tests "[sdma][backdoor][isolation]" -r compact)

# Edge case 防御性测试 (T-prereq-7 补充 2026-08-28)
# 涵盖 3 个 invariants: MsiXTable(0) 抛错, MsiXTable::init() 清零 PBA, Doorbell cycle_ns=0 fallback
add_test(NAME pcie_endpoint_msix_state_edge COMMAND cpptlm_tests "[pcie][endpoint][msix][state][edge]" -r compact)
add_test(NAME pcie_endpoint_doorbell_edge COMMAND cpptlm_tests "[pcie][endpoint][doorbell][edge]" -r compact)

# 2026-09-08 cpptlm-dgpu-pcie-link-layer-and-fc Phase 1 (T-P1-1..T-P1-7 测试注册)
# 7 个新测试: PcieDllpBundle / FcTokenBucket / LinkLayer DLLP / ErrorInjector / DownstreamRx / AckNak / Endpoint+LL
add_test(NAME pcie_dllp_bundle COMMAND cpptlm_tests "[pcie][dllp][bundle]" -r compact)
add_test(NAME pcie_link_layer_fc_token_bucket COMMAND cpptlm_tests "[pcie][fc][token]" -r compact)
add_test(NAME pcie_link_layer_dllp COMMAND cpptlm_tests "[pcie][ll][dllp]" -r compact)
add_test(NAME pcie_link_layer_error_injector COMMAND cpptlm_tests "[pcie][ll][error-inject]" -r compact)
add_test(NAME pcie_link_layer_downstream_rx COMMAND cpptlm_tests "[pcie][ll][downstream]" -r compact)
add_test(NAME pcie_link_layer_ack_nak COMMAND cpptlm_tests "[pcie][ll][ack-nak]" -r compact)
add_test(NAME pcie_endpoint_with_ll COMMAND cpptlm_tests "[pcie][endpoint][ll][compose]" -r compact)

# 2026-09-01 Oracle Phase 1 Critical Issue 修复回归测试
#   Issue #1: NAK 重传顺序(升序 wire order) / #2: 下行 rx buffer 泄漏 / #3: 上下行独立 FC
#   #4: seq 窗口卫生(outstanding<2048 + stale ACK guard)
add_test(NAME pcie_link_layer_nak_retransmit_order COMMAND cpptlm_tests "[pcie][ll][nak-order]" -r compact)
add_test(NAME pcie_link_layer_no_rx_buffer_leak COMMAND cpptlm_tests "[pcie][ll][no-rx-leak]" -r compact)
add_test(NAME pcie_link_layer_per_direction_fc COMMAND cpptlm_tests "[pcie][ll][per-dir-fc]" -r compact)
add_test(NAME pcie_link_layer_seq_window COMMAND cpptlm_tests "[pcie][ll][seq-window]" -r compact)

# T-W3-3: msix_* wrapper + ABI coverage + full ABI lifecycle
# 注: lookup_register wrapper 已于 T-ABI-2 阶段从 ABI 表面删除
# (per openspec/changes/cpptlm-abi-slimming)
add_test(NAME dgpu_board_msix_wrappers COMMAND cpptlm_tests "[dgpu][shell][msix][wrapper]" -r compact)
add_test(NAME dgpu_board_shell_full_abi COMMAND cpptlm_tests "[dgpu][shell][full_abi]" -r compact)

# 2026-09-29 cpptlm-dgpu-pcie-130b-encoding Phase 2 (T-P2-1/T-P2-2 测试注册)
# 2 个新测试: PcieEncodingLatencyModel 延迟单元 + Gen5 吞吐回归
add_test(NAME pcie_encoding_latency COMMAND cpptlm_tests "[pcie][encoding][latency]" -r compact)
add_test(NAME pcie_endpoint_throughput COMMAND cpptlm_tests "[pcie][ll][throughput]" -r compact)

# 2026-10-06 cpptlm-dgpu-pcie-phy-digital-ctrl Phase 3 (T-P3-1..T-P3-6 测试注册)
# 6 个新测试: LTSSM / Equalization / Hotplug / RateSwitch / BypassMux / RxNoDoubleCharge
add_test(NAME pcie_phy_digital_ltssm COMMAND cpptlm_tests "[pcie][phy][ltssm]" -r compact)
add_test(NAME pcie_phy_digital_equalization COMMAND cpptlm_tests "[pcie][phy][eq]" -r compact)
add_test(NAME pcie_phy_digital_hotplug COMMAND cpptlm_tests "[pcie][phy][hotplug]" -r compact)
add_test(NAME pcie_phy_digital_rate_switch COMMAND cpptlm_tests "[pcie][phy][rate-switch]" -r compact)
add_test(NAME pcie_bypass_mux COMMAND cpptlm_tests "[pcie][bypass][mux]" -r compact)
add_test(NAME pcie_link_layer_rx_no_double_charge COMMAND cpptlm_tests "[pcie][ll][rx-no-double]" -r compact)

# 2026-10-13 cpptlm-dgpu-pcie-sriov-vf-pool Phase 4 (T-P4-1..T-P4-7 测试注册)
# 8 个新测试: per-VF Config / per-VF MSI-X / ARI / VF Pool 路由 / FLR / Completion / EndpointIP
add_test(NAME pcie_sriov_per_vf_config COMMAND cpptlm_tests "[pcie][sriov][per-vf-config]" -r compact)
add_test(NAME pcie_sriov_per_vf_msix COMMAND cpptlm_tests "[pcie][sriov][per-vf-msix]" -r compact)
add_test(NAME pcie_sriov_ari_capability COMMAND cpptlm_tests "[pcie][sriov][ari]" -r compact)
add_test(NAME pcie_sriov_vf_pool_routing COMMAND cpptlm_tests "[pcie][sriov][vf-pool][routing]" -r compact)
add_test(NAME pcie_sriov_flr COMMAND cpptlm_tests "[pcie][sriov][vf-pool][flr]" -r compact)
add_test(NAME pcie_sriov_completion_tracking COMMAND cpptlm_tests "[pcie][sriov][completion][tracking]" -r compact)
add_test(NAME pcie_sriov_endpoint_ip_basic COMMAND cpptlm_tests "[pcie][sriov][endpoint-ip][basic]" -r compact)
add_test(NAME pcie_sriov_all COMMAND cpptlm_tests "[pcie][sriov]" -r compact)

# 2026-11-03 cpptlm-dgpu-axi-stream-adapter Phase 5 (T-P5-1..T-P5-6 测试注册)
# 5 个新测试: axi4_bundle / axi_adapter_basic / 64byte_burst / backpressure / ids
add_test(NAME axi4_bundle COMMAND cpptlm_tests "[axi][bundle]" -r compact)
add_test(NAME pcie_axi_adapter_basic COMMAND cpptlm_tests "[axi][adapter][basic]" -r compact)
add_test(NAME pcie_axi_adapter_64byte_burst COMMAND cpptlm_tests "[axi][pcie][adapter][burst]" -r compact)
add_test(NAME pcie_axi_adapter_backpressure COMMAND cpptlm_tests "[axi][adapter][backpressure]" -r compact)
add_test(NAME pcie_axi_adapter_ids COMMAND cpptlm_tests "[axi][adapter][ids]" -r compact)

# 2026-12-22 cpptlm-dgpu-axi4-mapper Phase 6 (T-P6-1..T-P6-4 测试注册)
# 4 个新测试: basic / outstanding / out_of_order / integration_with_pcie
add_test(NAME axi4_mapper_basic COMMAND cpptlm_tests "[axi][mapper][basic]" -r compact)
add_test(NAME axi4_mapper_outstanding COMMAND cpptlm_tests "[axi][mapper][outstanding]" -r compact)
add_test(NAME axi4_mapper_out_of_order COMMAND cpptlm_tests "[axi][mapper][ooo]" -r compact)
add_test(NAME axi4_mapper_integration_with_pcie COMMAND cpptlm_tests "[axi][mapper][integration]" -r compact)

# 2027-01-19 cpptlm-dgpu-pcie-host-bypass-and-rc Phase 7 (T-P7-1..T-P7-3 测试注册)
# 3 个新测试: host_bypass_basic / host_bypass_software_bringup / root_complex_enumeration
add_test(NAME test_host_bypass_basic COMMAND cpptlm_tests "[pcie][host-bypass][basic]" -r compact)
add_test(NAME test_host_bypass_software_bringup COMMAND cpptlm_tests "[pcie][host-bypass][software]" -r compact)
add_test(NAME test_pcie_root_complex_enumeration COMMAND cpptlm_tests "[pcie][root-complex][enum]" -r compact)

# 2027-02-09 cpptlm-dgpu-pcie-ip-integration Phase 8 (T-P8-3 全链路 E2E 测试)
# 解决 Phase 7 M1 (EP 真实消费 AXI 请求，HostBypass/RC ↔ PcieEndpointIP 真实闭环)
add_test(NAME test_pcie_endpoint_ip_full_e2e_config COMMAND cpptlm_tests "[pcie][axi][e2e][phase8][config]" -r compact)
add_test(NAME test_pcie_endpoint_ip_full_e2e_bar COMMAND cpptlm_tests "[pcie][axi][e2e][phase8][bar]" -r compact)
add_test(NAME test_pcie_endpoint_ip_full_e2e_rc COMMAND cpptlm_tests "[pcie][axi][e2e][phase8][rc]" -r compact)

# 2026-09-10 cpptlm-stage-1-3-sdma (Stage 1.3a: SDMA Ring Buffer + BAR1 Doorbell)
# (per openspec/changes/2026-09-10-cpptlm-stage-1-3-sdma/tasks.md §1)
# TDD RED 状态: 1.3a 实施前编译失败 (feature missing), 实施后变绿
add_test(NAME test_sdma_ring_buffer_capacity COMMAND cpptlm_tests "[sdma][ring][1.3a][capacity]" -r compact)
add_test(NAME test_sdma_ring_buffer_atomic COMMAND cpptlm_tests "[sdma][ring][1.3a][atomic]" -r compact)
add_test(NAME test_sdma_ring_buffer_doorbell COMMAND cpptlm_tests "[sdma][ring][1.3a][doorbell]" -r compact)
add_test(NAME test_sdma_packet_sg_chain COMMAND cpptlm_tests "[sdma][packet][sg][1.3a]" -r compact)
add_test(NAME test_pcie_endpoint_ip_bar1_doorbell COMMAND cpptlm_tests "[pcie][endpoint][bar][doorbell][1.3a]" -r compact)

# 2026-09-10 cpptlm-stage-1-3-sdma (Stage 1.3b: D2D NoC payload forwarding + host_out zero)
# (per openspec/changes/2026-09-10-cpptlm-stage-1-3-sdma/tasks.md §2)
# D2D NoC ≥ 100 GB/s payload forward + memctl bypass
add_test(NAME test_d2d_noc_path COMMAND cpptlm_tests "[sdma][d2d][1.3b]" -r compact)

# 2026-09-10 cpptlm-stage-1-3-sdma (Stage 1.3d: SDMA Fence + MSI-X vector 0 + CompletionRing)
# (per openspec/changes/2026-09-10-cpptlm-stage-1-3-sdma/tasks.md §4)
# Fence descriptor (opcode=0x04) → completion_ring → MSI-X vector 0 → intr_cb 200ms
add_test(NAME test_sdma_completion COMMAND cpptlm_tests "[sdma][fence][1.3d]" -r compact)

# 2026-09-10 cpptlm-stage-1-3-sdma (Stage 1.3a 接入: SdmaEngineTLM ring 路径 + 互斥规则 + doorbell 触发)
# (per openspec/changes/2026-09-10-cpptlm-stage-1-3-sdma/tasks.md §1, tasks.md §1.3a 改造)
# SdmaEngineTLM 内部 ring consume + desc_in 互斥 + BAR1 doorbell 触发 ring
add_test(NAME test_sdma_ring_engine_integration COMMAND cpptlm_tests "[sdma][ring_engine][1.3a_integration]" -r compact)

# 2026-09-10 cpptlm-stage-1-3-sdma (Stage 1.3c: PcieEndpointIP GART/IOMMU 模式开关)
# (per openspec/changes/2026-09-10-cpptlm-stage-1-3-sdma/tasks.md §3, pcie_endpoint_ip.cc GART/IOMMU 4 级翻译链)
# C++ 端暴露 mode 开关 + cb 转发; 真实 4 级 walk 在 UE 进程
add_test(NAME test_pcie_iommu_translation COMMAND cpptlm_tests "[pcie][iommu][1.3c]" -r compact)

# 2026-09-10 cpptlm-stage-1-3-sdma (Stage 1.3c: PM4 DISPATCH dma_req)
# (per openspec/changes/2026-09-10-cpptlm-stage-1-3-sdma/tasks.md §3, command_processor_mvp.cc DISPATCH dma_req PM4 0x4600-0x4900)
# Pm4Decoder LUT 0x46-0x49 → 4 新 SDMA types
add_test(NAME test_pm4_dispatch_dma_req COMMAND cpptlm_tests "[pm4][decoder][1.3c]" -r compact)

# 2026-09-10 cpptlm-stage-1-3-sdma (Stage 1.3d: 真实 MSI-X 链路)
# (per openspec/changes/2026-09-10-cpptlm-stage-1-3-sdma/tasks.md §4, cpptlm_emulator.cc MSI-X vector 路由)
# D 项 API 已在 test_sdma_completion + test_cpptlm_dma_translate_cb_real 验证
# 完整真实链路 (SdmaEngineTLM.fence → board → intr_cb) 留 UE 集成测试覆盖

# 2026-09-10 cpptlm-stage-1-3-sdma (Stage 1.3c: dma_translate_cb 真实化, 修复 #2)
# (per openspec/changes/2026-09-10-cpptlm-stage-1-3-sdma/tasks.md §3)
# 修复 #2: 移除 cpptlm_emulator.cc:449 (void)cb stub, 真实调用 cb 函数指针
add_test(NAME test_cpptlm_dma_translate_cb_real COMMAND cpptlm_tests "[abi][dma_translate][1.3c]" -r compact)

# 2026-09-13 ue-sdma-p0-unblock (Task 2: DGpuBoard BAR1 doorbell routing)
# (per docs/superpowers/specs/2026-09-13-ue-sdma-p0-unblock-design.md §3.2 目标 1)
# 验证: doorbell write → mmio_regs_ stored (修复 #5) + SOC pcie_ep doorbell_count_++
add_test(NAME test_dgpu_board_doorbell_routing_p0 COMMAND cpptlm_tests "[dgpu-board][doorbell][1.3a][integration]" -r compact)
# Task 4 (2026-09-13 ue-sdma-p0-unblock): DGpuBoard BAR1 doorbell → SdmaEngineTLM ring consume
add_test(NAME test_sdma_ring_engine_integration_p0 COMMAND cpptlm_tests "[sdma][ring][integration][1.3a]" -r compact)
# Task 7 (P0 unblock): SDMA Fence → DGpuBoard → trigger_irq_async(vector=0) 真实链路
add_test(NAME test_sdma_fence_irq_integration_p0 COMMAND cpptlm_tests "[sdma][fence][1.3a][integration]" -r compact)

# 2026-10-21 cpptlm-cep-umbrella (Stage 0) — CEP 契约层测试注册
# (per openspec/changes/cpptlm-cep-umbrella/tasks.md Phase 1/3/6/7)
# 5 个 test 文件由 file(GLOB TEST_SOURCES ...) 自动收录,此处只注册 ctest 标签
add_test(NAME cep_canonical_invariant COMMAND cpptlm_tests "[cep][canonical-invariant]" -r compact)
add_test(NAME cep_schema COMMAND cpptlm_tests "[cep][schema]" -r compact)
add_test(NAME cep_simulation_mode COMMAND cpptlm_tests "[cep][simulation-mode]" -r compact)
add_test(NAME cep_tools_contract COMMAND cpptlm_tests "[cep][tools]" -r compact)
add_test(NAME cep_dummy_signals COMMAND cpptlm_tests "[cep][dummy-signals]" -r compact)
add_test(NAME cep_module_factory_seam COMMAND cpptlm_tests "[cep][module-factory-seam]" -r compact)
add_test(NAME cep_contracts_crosscheck COMMAND cpptlm_tests "[cep][contract]" -r compact)
# 传输层 CATEGORY_* → VC 桶映射契约(Phase 0,per change `cpptlm-cep-stub-cache-core`
# 的 delta capability `cep-vc-mapping-contract`;M-4 行为侧决策的可执行回归)
# ⚠️ ctest NAME **不含** `cep_vc_mapping` 之外的额外前缀 —— `[cep]` 已被 `cep_all` 覆盖,
#    本用例是**独立**标签,便于单独核验 M-4 契约。
add_test(NAME cep_vc_mapping_contract
         COMMAND cpptlm_tests "[cep][vc-mapping-contract]" -r compact)
# Stub Cache Core 契约(Phase 1,per change `cpptlm-cep-stub-cache-core` 的
# delta capability `cep-stub-cache-core`;ADR-CEP-05 的 6 接口 / 5 态 / INV-SC1~6)
# WORKING_DIRECTORY 设仓根 —— 用例会读仓内文件(头文件 / spec / design)做静态核对
add_test(NAME cep_stub_cache_core
         COMMAND cpptlm_tests "[cep][stub-cache-core]" -r compact)
set_tests_properties(cep_stub_cache_core PROPERTIES WORKING_DIRECTORY ${CMAKE_SOURCE_DIR})
# delta capability 的「Scenario ↔ 锚点」对账(A-P1-7)
# —— 断言 Scenario 数 == 锚点数,且锚点点名的文件 / ctest 用例真实存在
add_test(NAME cep_scenario_anchor_reconciliation
         COMMAND cpptlm_tests "[cep][scenario-reconciliation]" -r compact)
set_tests_properties(cep_scenario_anchor_reconciliation
                     PROPERTIES WORKING_DIRECTORY ${CMAKE_SOURCE_DIR})
add_test(NAME cep_all COMMAND cpptlm_tests "[cep]" -r compact)
# 双向适配器**多端口入向分桶**(per change `cpptlm-cep-bidirectional-multiport-inbound`
# 的 AC-2/AC-3/AC-7/AC-8;台账 Entry #310 R-5/R-6 + Entry #317)
# ⚠️ 标签**不含** `[cep]` —— 本测试判的是**框架层 adapter** 行为,与 CEP 契约无关
#    ⇒ 必须独立注册,否则 `cep_all` 覆盖不到(即「只测不跑」)。
add_test(NAME framework_bidirectional_multiport_inbound
         COMMAND cpptlm_tests "[adapter][bidirectional][multiport]" -r compact)
# NICTLM 的 in-band credit flit 过滤(per change `cpptlm-nictlm-credit-flit-filter`
# 的 AC-01/AC-02/AC-04/AC-06;台账 Entry #468)
# ⚠️ 标签**不含** `[cep]` —— 本测试判的是**通用网卡模块**的 ingress 过滤行为,
#    与 CEP 契约无关 ⇒ 必须独立注册,否则 `cep_all` 覆盖不到(即「只测不跑」)。
add_test(NAME nictlm_credit_filter
         COMMAND cpptlm_tests "[nictlm][credit]" -r compact)
# CEP 契约同步 lint(ADR 存在性 / invariant 计数单一真源 / P 编号口径 / 4 件套)
add_test(NAME cep_docs_sync_check
         COMMAND bash ${CMAKE_SOURCE_DIR}/scripts/test/cep_docs_sync_check.sh --strict)

# 阶段顺序门禁(per 册子 obj-cep-platform-remaining.md §1.5.6 · critic 2026-11-18)
# —— 把「实施顺序」与「AC 可寻址」从**文风**变成**机关**:
#    P-1 依赖边锚点命中  P-2 下一阶段未提前开工  P-3 每个 AC 至少一条载体命中
#    P-4 判别 case 未被静默删除  P-5 KPI 活口径全同步  P-6 硬编码下限无残留
# ⚠️ 与 CEP 契约无关 ⇒ **独立注册**(否则 `cep_all` 覆盖不到 ⇒ 「只测不跑」)。
add_test(NAME rddf_stage_gate
         COMMAND bash ${CMAKE_SOURCE_DIR}/scripts/test/rddf_stage_gate.sh)

# 配置类型注册闸(per change cpptlm-config-type-registration-align T3.5 · ADR-X.17 类型面)
# —— 判据 = 「配置里的每个模块 type 都在**运行时注册表**里」。
#    违反后果是**静默丢模块**(装配成功但拓扑缺模块),不是报错 ⇒ 必须独立闸。
# ⚠️ 类型集合**构建相关**(HybridCacheWrapper 仅 BUILD_RTL 注册)⇒ 按构建运行,
#    ⛔ 禁静态白名单;闸自带**反向自测**(注入假 type ⇒ 必红)。
# ⚠️ 用构建产物 `$<TARGET_FILE:cpptlm_sim>` —— 保证闸读的是**本次构建**的注册表。
add_test(NAME config_type_registration_check
         COMMAND bash ${CMAKE_SOURCE_DIR}/scripts/test/config_type_registration_check.sh
                 --bin $<TARGET_FILE:cpptlm_sim>)

# 类型注册判据的 Catch2 case(AC-01/02/03/04)
# ⚠️ 与 CEP 契约无关 ⇒ 独立注册(否则 `cep_all` 覆盖不到)。
add_test(NAME config_type_registration
         COMMAND cpptlm_tests "[type-registry]" -r compact)
# AC-04 读 `configs/...` 相对路径 ⇒ 工作目录必须是仓根(ctest 默认 cwd=build/)
set_tests_properties(config_type_registration config_type_registration_check
                     PROPERTIES WORKING_DIRECTORY ${CMAKE_SOURCE_DIR})

# 蓝图契约闸（doc16 §3.8 / V16-4 · change cpptlm-tlm-unit-blueprint-contract-gate）
# —— 扫描 configs/templates/*.json + configs/interconnect/*.json：非空 modules /
#    无 outputs / 无 inputs / 模块 type ∈ 运行时注册表；含反向自测。
add_test(NAME blueprint_contract_check
         COMMAND bash ${CMAKE_SOURCE_DIR}/scripts/test/tlm_unit_blueprint_contract_check.sh
                 --bin $<TARGET_FILE:cpptlm_sim>)
set_tests_properties(blueprint_contract_check
                     PROPERTIES WORKING_DIRECTORY ${CMAKE_SOURCE_DIR})

# ADR **结构闸**(per oracle 2026-11-09 裁决 C-1 / 台账 Entry #307 §③ T1)
# —— 把「ADR 正文缺顶层 Verification 章」从暗变可见,并**锁住**例外登记:
#    ① 分区完整性(新 ADR 必须显式归类)② 未登记即红 ③ 豁免锚点存活(反后门)
#    ④ 登记表健康。附 **3 个决定性变异**(影子树 ⇒ 不动真实仓)证明闸有牙。
add_test(NAME cep_adr_structural_check
         COMMAND bash ${CMAKE_SOURCE_DIR}/scripts/test/cep_adr_structural_check.sh)
set_tests_properties(cep_adr_structural_check
                     PROPERTIES WORKING_DIRECTORY ${CMAKE_SOURCE_DIR})

# CEP **治理判据闸**(per change `cpptlm-cep-invariant-gate-teeth` / 台账 Entry #363)
# —— 把 `ADR-CEP-00` SU 2026-11-11 §⑤ 自认的两项「有登记、无牙齿」残留落为机器判据:
#    [R-d] 23 份 ADR 的 §2 决策块计数**逐份** == 快照(D-1 四步 + D-3.2 块 ID 全匹配)
#          + 显式红①(非 ### 级)②(编号非法)+ 围栏危险标记
#    [R-c] 双向对账:正向(磁盘集合 / 无同号拆出件)+ 反向(新 SU 的 `### ⑥` 重述块)
# 附 **决定性变异**(影子树 ⇒ 不动真实仓)证明闸有牙;每条变异按**固定签名**变红。
# ⚠️ 影子树机制已抽取为共享 helper `scripts/test/cep_test_shadow.sh`
#    ⇒ 与 `cep_adr_structural_check.sh` 共用**唯一一份**实现(per Entry #361 ③ D-8)。
add_test(NAME cep_decision_block_check
         COMMAND bash ${CMAKE_SOURCE_DIR}/scripts/test/cep_decision_block_check.sh)
set_tests_properties(cep_decision_block_check
                     PROPERTIES WORKING_DIRECTORY ${CMAKE_SOURCE_DIR})

# CohIf 载体契约的**反向验证**(per change `cpptlm-cep-cohif-carrier` task 1.5~1.7)
# —— 4 类毒化副本(第 6 个 flow_id / 混入网络层字段 / 字段宽度 +1 / 加虚函数)
#    分别必须让「静态扫描」报红 / 让「编译期锁」编译失败。
# ⚠️ 与 `cep_decl_reverse_verify.sh` 不同:本脚本**只写自己的临时目录**、
#    **不改**仓内任何文件 ⇒ 可安全并行进 ctest。
add_test(NAME cep_cohif_reverse_verify
         COMMAND bash ${CMAKE_SOURCE_DIR}/scripts/test/cep_cohif_reverse_verify.sh)

# `flow_support` 值层判据的**持久反向验证**(per change
# `cpptlm-cep-flow-support-assertions` task T3.1~T3.6)—— 2 类毒化副本
# (声明源副本漂移 1 格 / 期望表副本漂移 1 格)分别必须让判据报红,未毒化态必须绿。
#    ⚠️ 本脚本**只写自己的临时目录**(通过 env 覆盖把声明源 / 期望表指向**副本**)⇒
#    **不改**仓内任何文件 ⇒ 可安全并行进 ctest(对比 `cep_decl_reverse_verify.sh`
#    临时改写仓内 `fabric.json` ⇒ 刻意不注册 ctest)。
add_test(NAME cep_flow_support_reverse_verify
         COMMAND bash ${CMAKE_SOURCE_DIR}/scripts/test/cep_flow_support_reverse_verify.sh)
set_tests_properties(cep_flow_support_reverse_verify
                     PROPERTIES WORKING_DIRECTORY ${CMAKE_SOURCE_DIR})

# `ADR` Verification 判据载体的**持久反向验证**(per change
# `cpptlm-cep-adr-verification-carriers` task T3.1~T3.7)—— 2 类毒化:
#   · **宽度毒化**:影子树复制 `include/tlm_legacy/cep/sharer_tracker.hh` ⇒ 改
#     `kResponderMappedBits` 4→8 ⇒ 编译**最小探针 TU** ⇒ 探针**运行期退出码**即判决
#     (⛔ 编译失败 ⇒ exit 2 环境错误,不得冒充判据失败);
#   · **覆盖毒化**:影子树复制 `docs/adr` ⇒ 删 `ADR-CEP-20` 一个 `### 决策 N` 段
#     ⇒ 决策块闸(`--root` 影子树)必红 + 归因含文件名。
#    ⚠️ 本脚本**只写自己的 `mktemp -d`**(⛔ 不复用 wrapper 的固定影子路径)⇒
#    仓内文件零改动 ⇒ **可安全并行进 ctest**。
#    ⚠️ 探针**独立于** C++ 测试二进制 ⇒ 即便该用例被删,本 fixture 仍红(删除韧性)。
add_test(NAME cep_adr_verification_carriers_reverse_verify
         COMMAND bash ${CMAKE_SOURCE_DIR}/scripts/test/cep_adr_verification_carriers_reverse_verify.sh)
set_tests_properties(cep_adr_verification_carriers_reverse_verify
                     PROPERTIES WORKING_DIRECTORY ${CMAKE_SOURCE_DIR})

# `ADR-CEP-22` §Verification 的 **V-22-3 / V-22-5 / V-22-7 / V-22-10** 四条判据的
# **反向 fixture**(per 台账 Entry #547 · SU ⑥ 的 **L1**):
#   · **聚合毒化**(V-22-3):影子树改「**任一**候选成环即证伪」⇒ `co-two-candidates`
#     (co1 成环 + co2 可行)判定应从 `not_falsified` **翻成** `falsified` ⇒ 探针必红;
#   · **公理面毒化**(V-22-5):影子树让**域内** `rf` 也进公理面 ⇒ `:rf` 边出现 ⇒ 探针必红;
#   · **派生毒化**(V-22-7):影子树**关掉** `rfe` 派生 ⇒ 跨域环断 ⇒ 判定翻成 `not_falsified`
#     ⇒ 探针必红(⛔ 不可用「关掉 `fr`」作毒化 —— 该环**不依赖** `fr`,per V-22-7 明文);
#   · **登记毒化**(V-22-10):影子树把本 ADR 移出 `decision_adrs` ⇒ 结构闸必红(未登记即红)。
#    ⚠️ 本脚本**只写自己的 `mktemp -d`** ⇒ 仓内文件零改动 ⇒ **可安全并行进 ctest**。
#    ⚠️ 探针**独立于** C++ 测试二进制 ⇒ 即便用例被删,本 fixture 仍红(删除韧性)。
#    ⚠️ 探针**编译失败 ⇒ exit 2**(环境错误),⛔ 不得冒充判据失败。
add_test(NAME cep_compound_graph_reverse_verify
         COMMAND bash ${CMAKE_SOURCE_DIR}/scripts/test/cep_compound_graph_reverse_verify.sh)
set_tests_properties(cep_compound_graph_reverse_verify
                     PROPERTIES WORKING_DIRECTORY ${CMAKE_SOURCE_DIR})

# `cep-*` 契约面 `openspec validate --strict` 的**零容忍**守门闸(per change
# `cpptlm-cep-spec-strict-compliance`):`validate <change>` **不查 `MODIFIED` 块长度**
# (工具注释原文 `MODIFIED is left alone`)⇒ 超长只能在归档合并后成立,而此前**无闸覆盖**
# ⇒ 契约面腐化是静默的(实测已发生:两个 Requirement 由 89/348 涨到 604/811)。
# 判据:① `--specs --strict --json` 过滤 `cep-` ⇒ invalid == ∅(⛔ 无基线豁免)
#      ② 覆盖对账(items == specs 目录数 ∧ cep- 项 == cep-* 目录数)
#      ③ 环境缺失(openspec / python3)⇒ exit 2 ④ 打印工具版本(判据 owner 在仓外)
#      ⑤ 反向 fixture **两条毒化**(Purpose 占位 / Requirement >500),经共享影子树 helper。
add_test(NAME cep_spec_strict_check
         COMMAND bash ${CMAKE_SOURCE_DIR}/scripts/test/cep_spec_strict_check.sh)
set_tests_properties(cep_spec_strict_check
                     PROPERTIES WORKING_DIRECTORY ${CMAKE_SOURCE_DIR})

# `tlm-unit-assembly-surface` 契约正文与 SU 的常驻锚点闸（G1~G3，per change
# `cpptlm-tlm-unit-assembly-surface-purpose-fix` / handoff §4）：
#   G1 spec 可 grep 到 `2026-12-13` 与 `ADR-X.22`（SU 日期锚在册）
#   G2 旧死指针 `ADR-X.23.*F-14` 0 命中
#   G3 旧全称句「同一装配内跨层同名实例 SHALL 为硬错误」0 命中
#   退出码：0 全绿 / 1 判据失败 / 2 spec 缺失（取证不可用）
add_test(NAME spec_su_anchor_check
         COMMAND bash ${CMAKE_SOURCE_DIR}/scripts/test/spec_su_anchor_check.sh)
set_tests_properties(spec_su_anchor_check
                     PROPERTIES WORKING_DIRECTORY ${CMAKE_SOURCE_DIR})

# ProtocolEngine 端口面契约的**反向验证**(per change `cpptlm-cep-cohif-carrier`
# task 2.6 / 2.7)—— 2 类毒化副本(10 流覆盖矩阵缺 1 流 / 某流语义退化为 no-op)
#    分别必须让「覆盖完整性」「逐流行为」两条编译期锁报红。
add_test(NAME cep_protocol_engine_reverse_verify
         COMMAND bash ${CMAKE_SOURCE_DIR}/scripts/test/cep_protocol_engine_reverse_verify.sh)

# ProtocolBridge 特化桥契约的**反向验证**(per change `cpptlm-cep-cohif-carrier`
# task 3.8 / 3.9)—— 2 类毒化副本(perm → flit_category / address ↔ data 对调)
#    分别必须让「字段映射探针」「内容层 round-trip」判据报红;
#    且毒化是**运行期**语义 ⇒ 毒化副本必须**编得过**(否则判据「因错误的原因红」)。
add_test(NAME cep_protocol_bridge_reverse_verify
         COMMAND bash ${CMAKE_SOURCE_DIR}/scripts/test/cep_protocol_bridge_reverse_verify.sh)

# `REGISTER_CHSTREAM_BIDIRECTIONAL` 宏的**编译期锁**反向验证(per change
# `cpptlm-cep-cohif-carrier` task 4.3 / 4.4)—— N=1 必须让宏内的
# `static_assert(n > 1)` 报红(判据 CC-04 ③);N=2 必须编译成功(正控)。
# MESIF 规约判据的**反向验证** —— 8 类毒化副本(依据清空 / kind↔pending 错配 /
#    无锚点引用 / 共享态写突变 / 本地事件秩下降 / 转换表挖洞 / 偏离不真)
#    分别必须被抓到(编译期锁或运行期谓词报红)
add_test(NAME cep_mesif_state_spec_reverse_verify
         COMMAND bash ${CMAKE_SOURCE_DIR}/scripts/test/cep_mesif_state_spec_reverse_verify.sh)
# 队列 #9 Phase 4:实现层判据(MA-01 ~ MA-05 / MA-08 / HD-01 ~ HD-05)的反向验证。
# ⚠️ 与上者的口径差异:每条 fixture 声明**期望失败模式**(compile-lock / runtime-predicate)
#    且必须命中**指定的判据 id 或 static_assert 文案** ⇒ 「因正确原因红」有机器判定。
add_test(NAME cep_mesif_adapter_reverse_verify
         COMMAND bash ${CMAKE_SOURCE_DIR}/scripts/test/cep_mesif_adapter_reverse_verify.sh)

# 队列 #9 后续:跨仓追认请求清单的**生成器自检**(只比对不写)——
# 清单由机器可读载体生成 ⇒ 手改清单(或载体改了忘重生成)⇒ rc≠0。
add_test(NAME cep_mesif_ratification_request_check
         COMMAND bash ${CMAKE_SOURCE_DIR}/scripts/test/generate_mesif_ratification_request.sh --check)

# 队列 #10 `cpptlm-cep-cxl-nonsymmetric-state-spec`(第 0 个 change = 规约层)的判据:
#   ① 载体契约(4 态 / 4→4 投影 / 非对称结构断言 / 三态 68 格矩阵 / 反向 fixture);
#   ② CSS-06 —— 载体 ↔ 核对表 ↔ 锚点摘要 三方逐格一致 + 「不整段复制原文」。
add_test(NAME cep_cxl_state_spec COMMAND cpptlm_tests "[cep][cxl][state-spec]" -r compact)

# 队列 #11 `cpptlm-cep-tilelink-state-spec`(第 0 个 change = 规约层)的判据:
#   ① 载体契约(3 态 / 4 事件 / 12 格(5/5/2/0 分桶)/ 3→3 投影 / TileLink 形态非对称断言
#      / 逐格 basis + 偏离清单)+ 8 条反向 fixture;
#   ② TSS-07 —— 载体逐格 `ref` ↔ 锚点摘要 §2.3bis 的 `TLC-01`~`TLC-12` **逐格**一一对应
#      (ID 文法容忍 Markdown 粗体 + 接受 `R-T<n>` 前缀 ⇒ **不得**照抄 CXL 版的「全数字」文法)。
add_test(NAME cep_tilelink_state_spec COMMAND cpptlm_tests "[cep][tilelink][state-spec]" -r compact)

# 队列 #12 `cpptlm-cep-cxl-dcoh-symmetric-state-spec`(第 0 个 change = 规约层)的判据:
#   ① 3 套状态空间(基数 + 跨域同名是预期的 + 强类型互斥)
#   ② 通道词表(CXL.mem 6 + CXL.cache 每方向 3 + 方向表)
#   ③ ⭐ 对称判别式(`device_initiated_snoop_set == {BISnp}`)
#   ④ `perm` 只从缓存代理域投影(4→4)
#   ⑤ 窄义「对称」5 谓词合取(正控 + 逐谓词反控)
add_test(NAME cep_cxl_dcoh_state_spec COMMAND cpptlm_tests "[cep][cxl-dcoh][state-spec]" -r compact)

# 队列 #12 `cpptlm-cep-cxl-dcoh-symmetric`(第 1 个 change = 实现层)的 **adapter 判据**:
#   ① CDX-01 零自有表副本(零成员字面量 + 零表名)· 含扫描器**正控 + 反向 fixture**
#   ② CDX-02 逐项委托规约载体
#   ③ CDX-03 不暴露 `transition_*`(载体无转移表 ⇒ 暴露即等于自造转移表)
add_test(NAME cep_cxl_dcoh_adapter COMMAND cpptlm_tests "[cep][cxl-dcoh][adapter]" -r compact)

# 队列 #12 `cpptlm-cep-cxl-dcoh-symmetric`(第 1 个 change = 实现层)的 **tracker 行为判据**:
#   ① CDX-04 caps/behavior 6 字段**逐字段**数据级断言(非仅「常量存在」)
#   ② 每个行为断言**配正控**(对照实现 `FullMapDirectory` / `SparseSnoopFilter` / `TreeManager`)
#      ⇒ 「断言恒绿」= 判据可能没生效 ⇒ 铁律 ①
#   ③ CDX-05 `LOCAL_HINT` 双重语义登记可寻址(main spec)
add_test(NAME cep_cxl_dcoh_tracker COMMAND cpptlm_tests "[cep][cxl-dcoh][tracker]" -r compact)

# 队列 #12 `cpptlm-cep-cxl-dcoh-symmetric`(第 1 个 change = 实现层)的 **实例声明判据**:
#   ① CDX-06 13 键齐备(**机器驱动**:schema `required` 实读)+ `perm` 4 值 + ★`back_invalidate=true`
#      (配正控:`cxl_2_0` 同项 = `false` ⇒ 二者可判别)
#   ② CDX-07 不声明静默升级 + 派生量 `no_upgrade_instances` 恰含 2 个
#   ③ CDX-08 `AC-05` 走 **SKIP**(不得 FAIL / 不得 PASS)+ 既有族判定**回归锁** + 鉴别力
add_test(NAME cep_cxl_dcoh_instance_decl COMMAND cpptlm_tests "[cep][cxl-dcoh][instance-decl]" -r compact)

# 队列 #12 `cpptlm-cep-cxl-dcoh-symmetric-state-spec`(第 0 个 change = 规约层)的**反向验证**:
#   4 组毒化 fixture + 基线正控 ⇒ 手改载体任一处必红且**归因命中**判据 id。
#   ⚠️ 本组形态 = 「**毒化 ⇒ 判据必红**」(鉴别力)⇒ 与队列 #11 修**误报**的那一组
#   (「毒化 ⇒ 判据仍绿」= 回归防护)**形态相反** ⇒ 两组都须登记,避免混用。
add_test(NAME cep_cxl_dcoh_state_spec_reverse_verify
         COMMAND bash ${CMAKE_SOURCE_DIR}/scripts/test/cep_cxl_dcoh_state_spec_reverse_verify.sh)

# 队列 #13 `cpptlm-cep-nvlink-sharp-state-spec`(第 0 个 change = 规约层)的判据:
#   ① 载体**自足**(只 include 标准库 · 无词表型枚举 · 无区域表类型)
#   ② R1/R2 分类判据 + **R4 epoch 语义双向**(未 commit ⇒ 放行;本仓已错过一次的回归锁)
#   ③ R3 注册三步原子 · R4 注销回归 · R5 fail-stop
#   ④ ordering A/B/C/D 的**可判定**谓词 · VC 预留**单一状态** · 能力域**节点内**
#   ⑤ **逐格 `basis`**(12 格)+ 9 项 pending + **非 pending 格数下限**(Phase 2)
#   ⑥ **逐格 `ref` 可解析到锚点摘要**(含**防空转** —— `A-n` 在标题、`N-n`/`C-n` 在表格)
#   ⚠️ 本组 = 正控 + 编译期锁的运行期见证;**反向 fixture** 见下一个 add_test。
add_test(NAME cep_nvlink_sharp_state_spec
         COMMAND cpptlm_tests "[cep][nvlink-sharp][state-spec]" -r compact)

# 队列 #13 规约层判据的**反向验证**(异步鉴别力):
#   **9 组 / 10 条**毒化 fixture(每条必红 **且** 归因 id 命中)+ **基线正控**;
#   两类失败形态都支持:编译期红(`static_assert` 文案)/ 运行期红(`PROBE:FAIL <id>`)。
add_test(NAME cep_nvlink_sharp_state_spec_reverse_verify
         COMMAND bash ${CMAKE_SOURCE_DIR}/scripts/test/cep_nvlink_sharp_state_spec_reverse_verify.sh)

# 队列 #13 `cpptlm-cep-nvlink-sharp`(第 1 个 change = **实现层**)的判据:
#   ① `NvlinkAdapter` **零自有表副本** · 无 `transition_*` · 不暴露区域表类型;
#   ② `BroadcastNull` **行为实现**(caps 取自 traits · 全部出参 · 零状态容器);
#   ③ `nvlink_4` **13 键**齐备(schema `required` 实读)+ caps ↔ traits + `repo_owned`;
#   ④ **V3** barrier 分类 litmus 双向(归因 `CP-BARRIER-CLASS`);
#   ⑤ 「算子族**恰 6** 值」(源文本枚举项计数);
#   ⑥ **partial failure** 显式建模(归因 `CP-PARTIAL-FAIL`);
#   ⑦ 集体面绑定 + region(non-cacheable 降级)· ⑧ **V6-c** 前提约束 · ⑨ **CP-05** 清单扩展;
#   ⑩ **归因 id 元测试**(fixture id ⊆ design §7 id,双向)。
#   ⚠️ 本组 = 正控 + 运行期兜底;**反向 fixture** 见下一个 add_test。
add_test(NAME cep_nvlink_sharp
         COMMAND cpptlm_tests "[cep][nvlink-sharp]" -r compact)

# 队列 #13 **实现层**判据的**反向验证**(异步鉴别力):
#   **9 组**毒化 fixture(每条必红 **且** 归因 id **精确相等**命中)+ **基线正控**;
#   两类失败形态都支持:编译期红(`static_assert` 文案)/ 运行期红(`PROBE:FAIL <id>`)。
add_test(NAME cep_nvlink_sharp_reverse_verify
         COMMAND bash ${CMAKE_SOURCE_DIR}/scripts/test/cep_nvlink_sharp_reverse_verify.sh)

# 队列 #14 `cpptlm-cep-ualink-inc-state-spec`(第 0 个 change = **规约层**)的载体判据:
#   ① INC 四原语恰 4 + `AllReduce` = REDUCE+BROADCAST **复合**(⛔ 不是第 5 原语)+ 映射不越出;
#   ② **逐格 basis** 完整(每格有 `ref`)+ `self-derived` 不得指向公开来源;
#   ③ **9 项 pending**(id 与 ref 一一对应)+ 形状型谓词极性;
#   ④ **载体自足**:只 include 标准库 + **零**平台标识 + **零**区域表 + **零**转移判定
#      (⚠️ 含**鉴别力自测**:同一扫描器对毒化文本必须命中 ⇒ 证明扫描器有牙)。
#   ⚠️ 本组 = 编译期锁的**运行期见证**(铁律 ③);**反向 fixture** 见 Phase 2。
add_test(NAME cep_ualink_inc_state_spec
         COMMAND cpptlm_tests "[cep][ualink-inc]" -r compact)

# 队列 #14 `cpptlm-cep-ualink-inc-state-spec`(**规约层**)的**反向验证**:
#   ① **基线正控**(干净载体必编译 + 探针全绿);
#   ② **归因 id 双向覆盖自检**(fixture 期望集合 ⟺ 载体断言文案集合);
#   ③ **11 组**毒化 fixture(每条必红 + 归因 id **命中** `static assertion failed: <id>: `);
#   ④ **探针鉴别力自测**(运行期分支 ⇒ 探针必须红)。
#   ⚠️ 归因匹配**带尾冒号** —— 裸子串会让 `UIS-01` 被 `UIS-10` 误命中。
add_test(NAME cep_ualink_inc_state_spec_reverse_verify
         COMMAND bash ${CMAKE_SOURCE_DIR}/scripts/test/cep_ualink_inc_state_spec_reverse_verify.sh)

# 队列 #14 `cpptlm-cep-ualink-inc`(第 1 个 change = 实现层)的判据:
#   ① 归因 id 双向覆盖自检(fixture 期望集合 ⟺ 登记集合)
#   ② 基线正控(干净副本编译通过 + 探针全绿)
#   ③ **11 组 / 11 条**反向 fixture(毒化 ⇒ 探针红且归因**精确命中**)
add_test(NAME cep_ualink_inc_reverse_verify
         COMMAND bash ${CMAKE_SOURCE_DIR}/scripts/test/cep_ualink_inc_reverse_verify.sh)

# 队列 #11 `cpptlm-cep-tilelink-tree-manager`(第 1 个 change = 实现层)的判据:
#   ① 载体契约(adapter 零副本 + `TreeManager` 的 `ESCALATE_UP`/`CHAIN` 真实使用
#      + `snoop_join_core` 的 4 步语义);
#   ② 实例声明面(13 键 / `perm` 3 值 / `vc_binding` 逐类 / AC-05 SKIP / 派生量首次非空);
#   ③ **反向验证**(13 条毒化 fixture + 基线正控)⇒ 手改任一侧必红且归因命中。
add_test(NAME cep_tilelink_adapter COMMAND cpptlm_tests "[cep][tilelink][adapter]" -r compact)
add_test(NAME cep_tilelink_instance_decl COMMAND cpptlm_tests "[cep][tilelink][instance-decl]" -r compact)
add_test(NAME cep_tilelink_adapter_reverse_verify
         COMMAND bash ${CMAKE_SOURCE_DIR}/scripts/test/cep_tilelink_adapter_reverse_verify.sh)

# 队列 #11 `cpptlm-cep-tilelink-state-spec` 的**锚点核对表生成器自检**(只比对不写)——
# 12 格核对表 + 锚点统计块均由机器可读载体生成 ⇒ 手改任一侧(或载体改了忘重生成)⇒ rc≠0;
# 且生成器内置**逐格交叉核对**(每格 `ref` SHALL 一一对应锚点 §2.3bis 的真实条目号
# + 每行目标掩码 / 分桶 SHALL 与载体实算一致)⇒ 手改锚点同样 rc≠0。
# ⚠️ ID 文法**容忍 Markdown 粗体**且接受 `R-T<n>` 前缀(复用 `test/cep_anchor_ids.hh`)
#    ⇒ 合法 ID 集合**非空** ⇒ 逐格校验**不是**空转(per 二审 finding B-7)。
add_test(NAME cep_tilelink_anchor_checklist_check
         COMMAND bash ${CMAKE_SOURCE_DIR}/scripts/test/generate_tilelink_anchor_checklist.sh --check)

# R11 的 **V-2** 判据(队列 #10 之后的独立面):
#   `moesi_gpu` 的 `O→WRITEBACK` **补偿路径** —— 合并点强制查询 tracker +
#   verdict 由 `completeness` 决定(保守补偿 ≠ 等价恢复)+ 记录逐字镜像实际返回值。
add_test(NAME cep_moesi_gpu_compensation COMMAND cpptlm_tests "[cep][moesi-gpu][compensation]" -r compact)

# 队列 #10 `cpptlm-cep-cxl-nonsymmetric`(实现层)的**实例声明面**判据:
#   `cxl_2_0` 的 13 必填键 + `sharer_tracker` = 「不参与」+ 权威分区 + 静默升级登记。
add_test(NAME cep_cxl_instance_decl COMMAND cpptlm_tests "[cep][cxl][instance-decl]" -r compact)

# 队列 #10 `cpptlm-cep-cxl-nonsymmetric`(实现层)的 **adapter** 判据:
#   零自有表副本(68 格 pass-through + 静态扫描 + 扫描器鉴别力自测)+ 三态不被折叠。
add_test(NAME cep_cxl_cache_adapter COMMAND cpptlm_tests "[cep][cxl][adapter]" -r compact)

# 队列 #10 `cpptlm-cep-cxl-nonsymmetric`(实现层)的**行为实现**判据:
#   `SparseSnoopFilter` —— CONSERVATIVE 保守型 snoop filter(caps/hazard 逐字段对齐
#   `ADR-CEP-04 §2`/`§4`;「永不 ANSWER_HERE」+ 漏探必红 + contention STALL + 合法收缩)。
add_test(NAME cep_sparse_snoop_filter COMMAND cpptlm_tests "[cep][sparse-snoop-filter]" -r compact)

# 队列 #10 后续:68 格核对表 + 摘要统计块的**生成器自检**(只比对不写)——
# 两者均由机器可读载体生成 ⇒ 手改任一侧(或载体改了忘重生成)⇒ rc≠0;
# 且生成器内置**交叉核对**(每格 `ref` SHALL 解析到摘要 §8 真实条目号)⇒ 手改摘要同样 rc≠0。
add_test(NAME cep_cxl_anchor_checklist_check
         COMMAND bash ${CMAKE_SOURCE_DIR}/scripts/test/generate_cxl_anchor_checklist.sh --check)

# H7 对拍基准(辅助档)的**比较器自测** —— 不需要 gem5 ⇒ 可进 ctest;
# 判据逻辑坏掉(边界放行 / 静默 PASS / 缺归因)⇒ 必红。
add_test(NAME cep_parity_compare_selftest
         COMMAND python3 ${CMAKE_SOURCE_DIR}/scripts/cep/parity/selftest_parity_compare.py)

# H7 对拍基准的 **CppTLM 侧**执行器 —— 读**同一条** trace(CSV)→ 跑 TrafficGenTLM+CacheTLM
#   → 产出与 gem5 侧同格式的 JSON。未设 `PARITY_TRACE_CSV` ⇒ **跳过**(SKIP)。
add_test(NAME cep_parity_cpptlm_side
         COMMAND ${CMAKE_SOURCE_DIR}/build/bin/cpptlm_tests "[cep][parity]")
# ⚠️ Catch2 的 `SKIP` 返回码 = **4** ⇒ 登记为 ctest 的「跳过」返回码,
#    否则「没跑 trace 生成」的常规 CI 会把它当**失败**(实测:ctest 报 Failed)。
set_tests_properties(cep_parity_cpptlm_side PROPERTIES SKIP_RETURN_CODE 4)

# ⚠️ **主对拍档(固定命中率档)刻意不进 ctest 门禁** ——
#   `scripts/cep/parity/run_parity_main.sh` 的**结论本身就是 FAIL**
#   (P-2 在「统一 `h_0`」口径下不成立,per 台账 Entry #117)
#   ⇒ 它是**一次性实验**而非**回归门禁** ⇒ 把「预期红」写进 CI 会污染门禁语义。
#   ⇒ 人工复跑:`bash scripts/cep/parity/run_parity_main.sh`(详见 docs/validation/)。

# H7 对拍基准的**参数同源档端到端**(两侧**各自独立**按同一组参数生成序列
#   → 地址序列指纹(FNV-1a 64bit)交叉验证 → 比较)。
#   —— 这是**当前唯一可靠**的同源档:gem5 v24 的 protobuf 文件读取会提前 EOF
#      (per 台账 Entry #115);参数同源反而是**更强**的证据。
#   ⚠️ 需要 gem5 二进制(第三方基准,不入库);缺席时 exit 77 ⇒ ctest 跳过。
add_test(NAME cep_parity_linear_e2e
         COMMAND bash ${CMAKE_SOURCE_DIR}/scripts/cep/parity/run_parity_linear.sh)
set_tests_properties(cep_parity_linear_e2e PROPERTIES
                     SKIP_RETURN_CODE 77
                     TIMEOUT 1800)

# H7 对拍基准的**同源 trace 档端到端**(trace 生成 → gem5 回放 → CppTLM 回放 → 比较)
#   —— 两侧消费**同一条**访问流(per `14 号` §4.1)。
#   ⚠️ 需要 gem5 二进制(第三方基准,不入库);缺席时 exit 77 ⇒ ctest 跳过。
add_test(NAME cep_parity_trace_e2e
         COMMAND bash ${CMAKE_SOURCE_DIR}/scripts/cep/parity/run_parity_trace.sh)
set_tests_properties(cep_parity_trace_e2e PROPERTIES
                     SKIP_RETURN_CODE 77
                     TIMEOUT 1800)

# H7 对拍基准的**端到端实测**(gem5 探针 → 比较器)——
# ⚠️ 需要 gem5 二进制(第三方基准,**不入库**;构建入口 = scripts/cep/parity/build_gem5.sh)。
#    gem5 缺席时**跳过**(SKIP_RETURN_CODE 77)⇒ 不阻塞常规 CI,
#    但在「装了 gem5」的机器上会真跑并对判据。
add_test(NAME cep_parity_e2e
         COMMAND bash ${CMAKE_SOURCE_DIR}/scripts/cep/parity/run_parity.sh)
set_tests_properties(cep_parity_e2e PROPERTIES
                     SKIP_RETURN_CODE 77
                     TIMEOUT 1800)

add_test(NAME cep_chstream_bidirectional_macro_reverse_verify
         COMMAND bash ${CMAKE_SOURCE_DIR}/scripts/test/cep_chstream_bidirectional_macro_reverse_verify.sh)

# 队列 #7 `cpptlm-cep-cohif-carrier` 的 3 个判据收口用例(per Phase 6 task 6.1)
# —— 显式登记(除 `cep_all` 的 `[cep]` 通配外)⇒ 反向 fixture 的**登记位置**可查。
# ⚠️ `cep_cohif_carrier` 内含**编译期**反向 fixture(在 ctest 内调编译器断言
#    「编译确实失败」且失败原因命中预期断言)⇒ 耗时高于普通 Catch2 用例。
add_test(NAME cep_cohif_carrier
         COMMAND cpptlm_tests "[cep][cohif-carrier]" -r compact)
add_test(NAME cep_protocol_bridge_contracts
         COMMAND cpptlm_tests "[cep][protocol-bridge]" -r compact)
add_test(NAME cep_json_assembly
         COMMAND cpptlm_tests "[cep][json-assembly]" -r compact)

# CEP ↔ ArchForge 接口对齐清单的漂移检测(跨仓引用完整性)
# —— ArchForge 仓不在本环境时该检查**优雅跳过**(不视为失败)
# 状态一致性闸的**回归 fixture 集**(10+ 场景,变异 → 期望 rc)
add_test(NAME cep_gate_selftest
         COMMAND bash ${CMAKE_SOURCE_DIR}/scripts/test/cep_gate_selftest.sh)
# `test.sh` 参数解析回归锁(2026-10-24:`--build` 恒报「与 --test-only 互斥」→ PTX-EMU CI 挂)
add_test(NAME test_sh_arg_parsing
         COMMAND bash ${CMAKE_SOURCE_DIR}/scripts/test/test_sh_arg_parsing.sh)
# PoC Spike 的 delta spec ↔ 实现对账(每条 Scenario 都有可执行断言;per tasks.md T5.9)
# ⚠️ ctest NAME 刻意**不含** `cep_poc_spike` 前缀 —— 否则 `ctest -R cep_poc_spike`
#    会命中 4 个,违反 spec 明文「恰好命中 3 个用例」(critic B3)。Catch2 tag 仍含
#    `[cep][poc-spike][verification]`(标签不参与 `ctest -R` 匹配)。
add_test(NAME cep_spike_delta_verification
         COMMAND cpptlm_tests "[cep][poc-spike][verification]" -r compact)
set_tests_properties(cep_spike_delta_verification PROPERTIES
                     WORKING_DIRECTORY ${CMAKE_SOURCE_DIR}
                     DEPENDS "cep_poc_spike_s1;cep_poc_spike_s2;cep_poc_spike_s3")
add_test(NAME cep_archforge_alignment_check
         COMMAND bash ${CMAKE_SOURCE_DIR}/scripts/test/cep_archforge_alignment_check.sh)
# ⚠️ SKIP_REGULAR_EXPRESSION:ArchForge 仓不在本环境时脚本打印 `[SKIP]` 并 exit 0
#    ⇒ 必须让 ctest 把它显示为 **Skipped** 而不是 **Passed** —— 否则 CI 上一个恒跳过的
#    跨仓闸看起来像「验过了」(与上面的 cep_decl_alignment_check 同型,2026-10-22 复审 S2)。
#    ⚠️ **不可**设 SKIP_RETURN_CODE 0 —— 那会把**正常通过**也标成 Skipped。
set_tests_properties(cep_archforge_alignment_check
                     PROPERTIES WORKING_DIRECTORY ${CMAKE_SOURCE_DIR}
                                SKIP_REGULAR_EXPRESSION "\\[SKIP\\]")

# `validate_topology` target 的对账闸(per 台账 Entry #358)。
# ⚠️ 该 target 此前首条命令引用**已被物理删除**的 config ⇒ 整条 target 跑不完 ⇒
#    其后 4 条拓扑校验 + CEP 装配闸 CLI 挂点**全部从未执行**(静默 20 天)。
#    ⛔ ctest 侧的 `cep_channel_dependency_gate` 用例**独立注册** ⇒ 即使挂点消失
#    它仍绿 ⇒ 本闸是把该失效**变可见**的唯一手段。
add_test(NAME cep_validate_topology_reconcile_check
         COMMAND bash ${CMAKE_SOURCE_DIR}/scripts/test/cep_validate_topology_reconcile_check.sh)
set_tests_properties(cep_validate_topology_reconcile_check
                     PROPERTIES WORKING_DIRECTORY ${CMAKE_SOURCE_DIR})

# `ModuleGroup::unregisterInstance` 的 `[[deprecated]]` **编译诊断闸**
# (per `ADR-X.24` D3 · change `cpptlm-module-group-unregister-delete-removal`):
#   ① 以 `-Werror=deprecated-declarations` 编译调用点 ⇒ 必须失败(证明标注真实生效);
#   ② 不加该 flag ⇒ 必须成功且仅告警(证明失败原因不是语法错误)。
# ⛔ 运行时语义(对象不被 delete)由 Catch2 用例 `test/test_module_group.cc` 承担;
#    本闸只证「弃用标注」这一编译期属性 —— 两者互不替代。
add_test(NAME module_group_deprecated_check
         COMMAND bash ${CMAKE_SOURCE_DIR}/scripts/test/module_group_deprecated_check.sh)
set_tests_properties(module_group_deprecated_check
                     PROPERTIES WORKING_DIRECTORY ${CMAKE_SOURCE_DIR})

# ArchForge 协议实例声明 ↔ 本仓 schema/fabric 的**对齐检查**(放行判据 C-4 的机器化)
# —— ArchForge 仓不在本环境时该检查**优雅跳过**(不视为失败;但输出标 [SKIP],
#    与「跑过」可区分 —— 判据 C-4 的机器化不应被一个跳过态当作已验证)
# ⚠️ SKIP_REGULAR_EXPRESSION:让 ctest 把「跳过」显示为 **Skipped** 而不是 **Passed** ——
#    否则 CI 上一个恒跳过的闸门看起来像「验过了」(2026-10-22 代码复审 S2)。
#    ⚠️ **不可**设 SKIP_RETURN_CODE 0 —— 那等于「退出码 0 即跳过」,会把**正常通过**也标成 Skipped。
#    脚本的 SKIP 路径打印 `[SKIP]` 并 exit 0;RUN 路径打印 `[RUN]` 并按结果 exit 0/1。
add_test(NAME cep_decl_alignment_check
         COMMAND bash ${CMAKE_SOURCE_DIR}/scripts/test/cep_decl_alignment_check.sh)
set_tests_properties(cep_decl_alignment_check
                     PROPERTIES WORKING_DIRECTORY ${CMAKE_SOURCE_DIR}
                                SKIP_REGULAR_EXPRESSION "\\[SKIP\\]")

# 声明对齐的**反向验证**(上者的「防自证」对手:40 条毒化副本)
# ⚠️ **2026-11-12 补注册**(per 台账 Entry #343 = verifier 报告 F-1):本脚本此前**在
#    `scripts/README.md` 守门表内且状态列写「✅ 生效」,却**从未** `add_test` ⇒
#    **CI 从不执行它** ⇒ 「登记了,但没有牙齿」的同缺陷类(与 C1 同类,只是不在 C1 的 5 子项内)。
#    2026-11-12 起**真进 CI**(实测 3 连跑 rc=0 · ~5.7s · 不写仓内文件 ⇒ 可安全并行)。
add_test(NAME cep_decl_reverse_verify
         COMMAND bash ${CMAKE_SOURCE_DIR}/scripts/test/cep_decl_reverse_verify.sh)
# ⚠️ **RUN_SERIAL 理由**(既存潜在竞态,per change `cpptlm-cep-flow-support-assertions` 实测):
#    ⚠️ **2026-11-24 订正**(per 台账 Entry #543 ⑨):本脚本**已改为拷贝根形态**
#    ⇒ **不再改写**仓内 `include/tlm_legacy/cep/protocol_instances.json` ⇒ 下面的「中间态」风险
#    **已消除**;**RUN_SERIAL 保留**作为纵深防御(零成本,且防将来形态回退)。
#    (其文件头原写「刻意不注册 ctest」,但它**实际已注册**)⇒ 在 `ctest -j4` 下与任何
#    **读**该文件的测试并行时,读者会读到**中间态** ⇒ **假红**。实测受害者(2 个):
#      · `cep_docs_sync_check`(内部调用 `cep_decl_alignment_check` ⇒ `⑥ 派生副本逐字段`)
#        ⇒ `moesi_gpu.protocol_version 与 ArchForge 不符`
#      · `cep_cohif_carrier`(经 IAG 装配闸间接读)⇒ `[IAG-02] instance not declared: moesi_gpu`
#    ⇒ 修法选 **`RUN_SERIAL`** 而非 `RESOURCE_LOCK`:后者要求**枚举全部读者**(脆弱,新增读者
#    即失守);前者让**改写者独占运行** ⇒ 读者天然安全,且**未来新增读者无需同步**。
set_tests_properties(cep_decl_reverse_verify
                     PROPERTIES WORKING_DIRECTORY ${CMAKE_SOURCE_DIR}
                                RUN_SERIAL TRUE)

# 预登记 out-of-scope 集合的**真源 ↔ 机器投影 drift 检测**
# (per ADR-CEP-06 SU#2 ② 门禁②:objective §9.1 ② 表 ↔ experimental/preregistration.json
#  逐假设集合相等 —— 两侧互为锁,单改一侧即红)
# ⚠️ 本闸**无 SKIP 路径**:两侧都在本仓内 ⇒ 缺失 = 本仓缺陷(不是外部条件)⇒ 退出 2 而非跳过。
add_test(NAME cep_prereg_drift_check
         COMMAND bash ${CMAKE_SOURCE_DIR}/scripts/test/cep_prereg_drift_check.sh)
set_tests_properties(cep_prereg_drift_check
                     PROPERTIES WORKING_DIRECTORY ${CMAKE_SOURCE_DIR})

# IC3 报告层**三态**的机器 fixture(per ADR-CEP-06 SU#3 §②A / §⑤)
# —— 合成 4 个 run 覆盖 ✓通过 / ⚪不适用 / ❌违例 / **连带洞**(dv 未采集 ∧ mv 有实测违例)
# ⚠️ **为什么必须有**:当前 4 个真实 run(h2/h3/h4/h6)**无一**落在「✓通过」态
#   ⇒ 若无合成 fixture,「通过」分支是**未被验证的死代码**。
add_test(NAME cep_ic3_report_states_check
         COMMAND bash ${CMAKE_SOURCE_DIR}/scripts/test/cep_ic3_report_states_check.sh)
set_tests_properties(cep_ic3_report_states_check
                     PROPERTIES WORKING_DIRECTORY ${CMAKE_SOURCE_DIR})

# spec ↔ 实现一致性闸(change `cep-ssp-l3-judgeability` · AC-21)
add_test(NAME cep_spec_tools_consistency_check
         COMMAND bash ${CMAKE_SOURCE_DIR}/scripts/test/cep_spec_tools_consistency_check.sh)
set_tests_properties(cep_spec_tools_consistency_check
                     PROPERTIES WORKING_DIRECTORY ${CMAKE_SOURCE_DIR})

add_test(NAME cep_spec_tools_consistency_check_mutations
         COMMAND bash ${CMAKE_SOURCE_DIR}/scripts/test/cep_spec_tools_consistency_check.sh --mutations)
set_tests_properties(cep_spec_tools_consistency_check_mutations
                     PROPERTIES WORKING_DIRECTORY ${CMAKE_SOURCE_DIR})

# H3 v2「一致性 × 完成域」复合装置的两道文件层闸(per ADR-CEP-06 SU#4 §② 约束 5/6)
#  · 观测键:实例级/地址级键集须落 metrics.json **且** trace.h5,覆盖率 = 1.0
#    (退化装置「两段拼接」⇒ 交集为空 ⇒ 判红)
#  · 耦合探针:阻塞开/关两份独立 metrics.json 的内存违例计数 Δ 须与**预测锚**一致
#    (锚须先于 run 产出;⛔ 无锚不产出)
add_test(NAME cep_b4_observation_keys_check
         COMMAND bash ${CMAKE_SOURCE_DIR}/scripts/test/cep_b4_observation_keys_check.sh)
set_tests_properties(cep_b4_observation_keys_check
                     PROPERTIES WORKING_DIRECTORY ${CMAKE_SOURCE_DIR})

add_test(NAME cep_b4_coupling_probe
         COMMAND bash ${CMAKE_SOURCE_DIR}/scripts/test/cep_b4_coupling_probe.sh)
set_tests_properties(cep_b4_coupling_probe
                     PROPERTIES WORKING_DIRECTORY ${CMAKE_SOURCE_DIR})

# `INV-CEP-06-IC1` 的 4 件套完整性闸自检(缺一件 = 实验 fail)
#  · 只跑 fixture,不产实验 ⇒ 可在 CI 常驻;正向(齐备⇒通过)/ 反向(缺任一⇒失败)双向
add_test(NAME cep_experiment_run_selftest
         COMMAND bash ${CMAKE_SOURCE_DIR}/scripts/test/cep_experiment_run.sh --selftest)
set_tests_properties(cep_experiment_run_selftest
                     PROPERTIES WORKING_DIRECTORY ${CMAKE_SOURCE_DIR})

# B2「66 条 invariant 逐条有牙载体」的映射表闸(per 台账 Entry #232 / #233)
#  · 校验五项: ⏭ id ⊆ 66 / deferral 三字段非空 / 有牙载体 ∪ 授权⏭ == 66 且交为空 /
#    ledger_entry 解析到真实台账 Entry 且正文含该 id / 每个载体标记邻域有断言宏(反「恒真占位」)
#  · --for-achievement 模式:⏭-pending 必须为 0,否则拒绝 B2 达成宣称
add_test(NAME cep_invariant_map_check
         COMMAND python3 ${CMAKE_SOURCE_DIR}/scripts/test/cep_invariant_map_check.py --check)
set_tests_properties(cep_invariant_map_check
                     PROPERTIES WORKING_DIRECTORY ${CMAKE_SOURCE_DIR})

# `INV-CEP-09-IC2` 的**存在性反断言**载体(per Q-4 裁决 §2.4 + 台账 Entry #512)
#  —— 断言「本仓不存在该 invariant 所指的仲裁实现」为真值;一旦出现 ⇒ 红 ⇒ 强制重评
#  ⚠️ 这**不算达成**:该 invariant 的语义仍未达成,本闸只把「不可判」从隐式变可机检。
#  ⚠️ 本注释**刻意回避** `scripts/test/cep_invariant_ic2_absent_check.sh` 的 grep 模式词
#     —— 该闸扫 `test/`(含本文件),写了模式词就会自指误红。
add_test(NAME cep_invariant_ic2_absent_check
         COMMAND bash ${CMAKE_SOURCE_DIR}/scripts/test/cep_invariant_ic2_absent_check.sh)
set_tests_properties(cep_invariant_ic2_absent_check
                     PROPERTIES WORKING_DIRECTORY ${CMAKE_SOURCE_DIR})

# 13 键仓内 golden 的**双向比对**闸(per Q-5 裁决 §2.5 · 台账 Entry #512)
#  —— golden(`test/cep_instance_golden.json`)是 `protocol_instances.json` 的**派生副本**
#     ⇒ 单改一侧即红;⛔ 不得把 golden 当独立真源。
add_test(NAME cep_instance_golden_check
         COMMAND python3 ${CMAKE_SOURCE_DIR}/scripts/test/cep_instance_golden_check.py)
set_tests_properties(cep_instance_golden_check
                     PROPERTIES WORKING_DIRECTORY ${CMAKE_SOURCE_DIR})

# 登记册 §0.1「活基线」的文档取值 == 实测 比对闸(per 登记册 §6.4 W2-a · 承载 G-2)
#  —— 为什么独立而不并入 rddf_stage_gate.sh:
#     §0.1 是**手写表**,每次归档/新增 spec/新增闸都会 stale(G-2 已复发 5 次);
#     本闸把「表里的数」与「当场重算的数」互为锁 ⇒ 单改任一侧即红。
#     ⛔ 不查 HEAD sha / 实测日期(每次 commit 即漂移 ⇒ 会把闸变成噪声源)。
add_test(NAME cep_registry_baseline_check
         COMMAND python3 ${CMAKE_SOURCE_DIR}/scripts/test/cep_registry_baseline_check.py)
set_tests_properties(cep_registry_baseline_check
                     PROPERTIES WORKING_DIRECTORY ${CMAKE_SOURCE_DIR})

# 归档件**运行时依赖闸**(per backlog `cpptlm-worktree-archive-sync`)
#  —— `openspec/changes/archive/` 被 .gitignore 排除 ⇒ git worktree / 干净 clone 里缺失
#     ⇒ 仓内**运行时**读归档件的测试必假红(实测 2026-12-27 C3 3 条 + C4 6 条)。
#     ⚠ `cep_doc_ref_check.sh` 早已把该目录**整目录豁免**(未 force-add 的路径在干净 clone 中不可判)
#     ⇒ 「运行时依赖面」此前**无闸覆盖** ⇒ 本闸补这一面。
# 判据面 3 条:① 运行时字面量路径依赖 ② 按名扫描依赖 ③ ⏸ 暂存归档契约。
add_test(NAME archive_runtime_dep_check
         COMMAND python3 ${CMAKE_SOURCE_DIR}/scripts/test/archive_runtime_dep_check.py)
set_tests_properties(archive_runtime_dep_check
                     PROPERTIES WORKING_DIRECTORY ${CMAKE_SOURCE_DIR})

# 闸的**决定性变异自测**(fixture 仓 · 零工作树污染)—— 证明 3 个判据面均有牙。
add_test(NAME archive_runtime_dep_check_selftest
         COMMAND python3 ${CMAKE_SOURCE_DIR}/scripts/test/archive_runtime_dep_check.py --selftest)
set_tests_properties(archive_runtime_dep_check_selftest
                     PROPERTIES WORKING_DIRECTORY ${CMAKE_SOURCE_DIR})

# ADR 指针解析闸(per `docs/adr/ADR-GOV-02-adr-reference-validity-policy.md` **D6**)
#  —— 扫描现役载体(D2 的 II 类 + I 类 ADR 显式路径行)中的 `docs/adr/<file>.md` 路径
#     ⇒ 须满足二选一:① 文件存在 ② 在 `docs-archived/adr/README.md` 归档清单有登记行。
#  —— ⛔ 不覆盖 III 类历史快照(快照内旧路径是事实,不是漂移);⛔ 本轮不做「按名引用未签发提案」判定(二期)。
#  —— grandfather 基线只减不增 + 排除台账可审计(理由必填)+ 6 项决定性变异自测。
#  ⚠ 与 `cep_doc_ref_check.sh` 并存而非替代:后者管**节号引用可达性**,本闸管**ADR 指针解析**。
add_test(NAME adr_pointer_resolution_check
         COMMAND python3 ${CMAKE_SOURCE_DIR}/scripts/test/adr_pointer_resolution_check.py)
set_tests_properties(adr_pointer_resolution_check
                     PROPERTIES WORKING_DIRECTORY ${CMAKE_SOURCE_DIR})

add_test(NAME adr_pointer_resolution_check_selftest
         COMMAND python3 ${CMAKE_SOURCE_DIR}/scripts/test/adr_pointer_resolution_check.py --selftest)
set_tests_properties(adr_pointer_resolution_check_selftest
                     PROPERTIES WORKING_DIRECTORY ${CMAKE_SOURCE_DIR})

# 登记册「旧口径残留串」的反向判据闸(per 登记册 §6.4 W2-b · 承载 G-10)
#  —— §6.3.2 的 40 条反向判据此前只写在文档里、靠人跑;三处传播缺口(D-b/D-c/D-d)
#     全是「上游已改、下游漏改」⇒ 判据必须进闸。MARK 词表固定在闸内(per §6.6 P-12)。
#  ⚠️ 刻意独立于 rddf_stage_gate.sh:后者已有自调用递归前科且缠 P-2a/P-3/P-5 三类职责。
add_test(NAME cep_registry_stale_refs_check
         COMMAND bash ${CMAKE_SOURCE_DIR}/scripts/test/cep_registry_stale_refs_check.sh)
set_tests_properties(cep_registry_stale_refs_check
                     PROPERTIES WORKING_DIRECTORY ${CMAKE_SOURCE_DIR})

# invariant 批 1 的**台账锚可解析**闸(per 单元 AC-4 · 台账 Entry #512)
#  —— 为什么要独立:映射表闸的判据 ④ 只校验**仍在 deferrals 里**的条目;本批 3 条已移出
#     deferrals(判据 ③「载体 ∩ ⏕ = ∅」)⇒ ④ 对它们不再生效 ⇒ 没有本闸,"台账已记录" 就只是自述。
add_test(NAME cep_invariant_batch1_ledger_check
         COMMAND python3 ${CMAKE_SOURCE_DIR}/scripts/test/cep_invariant_batch1_ledger_check.py)
set_tests_properties(cep_invariant_batch1_ledger_check
                     PROPERTIES WORKING_DIRECTORY ${CMAKE_SOURCE_DIR})

# invariant 批 2 的**台账锚可解析**闸(per 单元 AC-1④ · 台账 Entry #514)
#  —— 为什么要独立:映射表闸的判据 ④ 只校验**仍在 deferrals 里**的条目;本批 2 条已移出
#     deferrals(判据 ③「载体 ∩ ⏭ = ∅」)⇒ ④ 对它们不再生效 ⇒ 没有本闸,"台账已记录" 就只是自述
add_test(NAME cep_invariant_batch2_ledger_check
         COMMAND python3 ${CMAKE_SOURCE_DIR}/scripts/test/cep_invariant_batch2_ledger_check.py)
set_tests_properties(cep_invariant_batch2_ledger_check
                     PROPERTIES WORKING_DIRECTORY ${CMAKE_SOURCE_DIR})

# 复合一致性公理的**复合图证伪工装**闸(per change `cpptlm-cep-litmus-falsification-harness`
#  · 登记册队列 2 的 I-6a · `ADR-CEP-13` 决策 5 ②「实验只能证伪」)
#  —— 两条臂:① 正控(判定诚实:不可证伪 + 具体原因 + 覆盖边界 + 无「已证明」表述)
#     ② 反向 fixture(含跨域环的语料 ⇒ 必须翻转成 falsified ⇒ 工装有牙)
add_test(NAME cep_compound_graph_falsification_check
         COMMAND bash ${CMAKE_SOURCE_DIR}/scripts/test/cep_compound_graph_falsification_check.sh)
set_tests_properties(cep_compound_graph_falsification_check
                     PROPERTIES WORKING_DIRECTORY ${CMAKE_SOURCE_DIR}
                                ENVIRONMENT "BUILD_DIR=${CMAKE_BINARY_DIR}")

# 「litmus」命名与能力错配的**禁用表述闸**(per change
# `cep-litmus-falsifier-naming-disambiguation` 阶段 1)
#  —— 扫描 3 文件(头文件 + 测试 + 冻结 spec[只读]);凡指涉「内存模型 litmus」的行
#     必须**同段**带否定标记(⛔ 否定词表不含「区别」)⇒ 否则红(红因码 `litmus-scope-claim`)
#  —— 闸**自身有牙**:三路反 fixture(①肯定句红 ②否定句绿 ③「区别是」红)
#     + probe TU(常量改 true ⇒ 编译失败且命中「litmus-scope」签名)
add_test(NAME cep_litmus_naming_check
         COMMAND bash ${CMAKE_SOURCE_DIR}/scripts/test/cep_litmus_naming_check.sh)
set_tests_properties(cep_litmus_naming_check
                     PROPERTIES WORKING_DIRECTORY ${CMAKE_SOURCE_DIR}
                                ENVIRONMENT "BUILD_DIR=${CMAKE_BINARY_DIR}")

# openspec CLI 的**版本锁定**闸(per 登记册队列 2 的 I-8)
#  —— 单一真源 = 仓根 `.openspec-cli-version`;CI 从该文件读 ⇒ 仓内**无第二份版本号**
#  —— 判据三方一致:锁值 == CI 安装版本 == 本机 `openspec --version`
add_test(NAME openspec_version_check
         COMMAND bash ${CMAKE_SOURCE_DIR}/scripts/test/openspec_version_check.sh)
set_tests_properties(openspec_version_check
                     PROPERTIES WORKING_DIRECTORY ${CMAKE_SOURCE_DIR})

# 归档验收报告的**存在性 + 形态**闸(per 登记册队列 2 的 I-10)
#  —— 统一覆盖 `openspec/changes/archive/` 中日期 >= 2026-11-12 的目录(乙层);
#     甲层(< 2026-11-12)是**一次性历史封存**,⛔ 不按名字逐项豁免
#  —— fail-closed:① 畸形目录名 ② 扫面不可见(基线 = scripts/test/archive_verify_baseline.txt)
add_test(NAME archive_verify_check
         COMMAND bash ${CMAKE_SOURCE_DIR}/scripts/test/archive_verify_check.sh)
set_tests_properties(archive_verify_check
                     PROPERTIES WORKING_DIRECTORY ${CMAKE_SOURCE_DIR})

# M1 产物冻结校验(per obj-cep-platform §9.2 M1「产物冻结先于解读」)
# —— 独立于 lint,便于单独定位"冻结产物被改动"
add_test(NAME cep_freeze_check
         COMMAND bash ${CMAKE_SOURCE_DIR}/scripts/test/cep_freeze_check.sh)
set_tests_properties(cep_freeze_check PROPERTIES WORKING_DIRECTORY ${CMAKE_SOURCE_DIR})

# 对外文档「节号引用」校验(2026-10-22)
# —— 补 `docs_sync_check.sh`(管路径) 与 `cep_archforge_alignment_check.sh`(管锚点行号) 的缺口:
#    这两者都**不校验节号**。起因 = `ADR-CEP-05 §10` 笔误(判据 2 实际在 §7)扩散 24 处、
#    跨 3 个 commit 无人发现,且出现在**发给 ArchForge 的对外文档**里。
# —— 注册表外置:scripts/test/cep_doc_ref_registry.tsv（新增节号引用须在此登记）
add_test(NAME cep_doc_ref_check
         COMMAND bash ${CMAKE_SOURCE_DIR}/scripts/test/cep_doc_ref_check.sh --strict)
set_tests_properties(cep_doc_ref_check PROPERTIES WORKING_DIRECTORY ${CMAKE_SOURCE_DIR})

# ⚠️ WORKING_DIRECTORY:ctest 默认在 build/test 下运行 —— git pathspec 与相对
#    路径会解析到 build/test/... → 冻结面守门空转(2026-10-21 代码复审 B1)。
#    与 test_cpptlm_emulator_msix(:73-75)的既有做法一致。
set_tests_properties(cep_canonical_invariant cep_schema cep_simulation_mode
                     cep_tools_contract cep_dummy_signals cep_module_factory_seam
                     cep_contracts_crosscheck cep_all
                     PROPERTIES WORKING_DIRECTORY ${CMAKE_SOURCE_DIR})

# tools 语法检查 —— 独立于 Catch2,CI 可单独跑
add_test(NAME cep_tools_syntax
         COMMAND python3 -m py_compile
                 ${CMAKE_SOURCE_DIR}/tools/render_report.py
                 ${CMAKE_SOURCE_DIR}/tools/run_sweep.py
                 ${CMAKE_SOURCE_DIR}/tools/ab_compare.py)
set_tests_properties(cep_tools_syntax PROPERTIES WORKING_DIRECTORY ${CMAKE_SOURCE_DIR})

# tools --help 冒烟(每个 tool 独立一条,便于定位)
foreach(_cep_tool render_report run_sweep ab_compare)
    add_test(NAME cep_tool_help_${_cep_tool}
             COMMAND python3 ${CMAKE_SOURCE_DIR}/tools/${_cep_tool}.py --help)
    set_tests_properties(cep_tool_help_${_cep_tool}
                         PROPERTIES WORKING_DIRECTORY ${CMAKE_SOURCE_DIR})
endforeach()

if(ENABLE_COVERAGE)
    target_compile_options(cpptlm_tests PRIVATE --coverage)
    target_link_options(cpptlm_tests PRIVATE --coverage)
endif()

set(CMAKE_RUNTIME_OUTPUT_DIRECTORY ${CMAKE_BINARY_DIR}/bin)

# 传入项目根目录路径，使测试可执行文件能找到 configs/
target_compile_definitions(cpptlm_tests PRIVATE CPPTLM_SOURCE_DIR="${CMAKE_SOURCE_DIR}")
# PoC Spike 二进制目录(供 delta spec ↔ 实现的对账测试调用 spike,per tasks.md T5.9)
target_compile_definitions(cpptlm_tests PRIVATE CEP_SPIKE_BIN_DIR="${CMAKE_BINARY_DIR}/bin/examples")

# P1 测试辅助: 启用 CPPTLM_TESTING 守卫的方法 (addInternalInstance / addOutputConfig / setName / addInstanceForTesting)
target_compile_definitions(cpptlm_tests PRIVATE CPPTLM_TESTING)

# C.5 (Change C): try_compile negative-compile probe — 验证 legacy public API 已删
# probe 引用 set_display_routing_enabled 等 (C.3.1 已删) → 编译失败 = WILL_FAIL PASS
add_executable(try_compile_legacy_flags_removed EXCLUDE_FROM_ALL
    ${CMAKE_CURRENT_SOURCE_DIR}/../scripts/test/try_compile_legacy_flags_removed.cc)
target_include_directories(try_compile_legacy_flags_removed PRIVATE ${CMAKE_SOURCE_DIR}/include)
add_test(NAME try_compile_legacy_flags_removed
         COMMAND ${CMAKE_COMMAND} --build ${CMAKE_BINARY_DIR} --target try_compile_legacy_flags_removed)
set_tests_properties(try_compile_legacy_flags_removed PROPERTIES WILL_FAIL TRUE)

# C.6 (Change C): grep gate — 验证 legacy PUBLIC API 已删 (setter/accessor/attach_profile/PciePath)
# 内部 routing_enabled_*_ 成员保留 (anti-hijack barrier, per C.3.1 修订), 不在此 gate 范围.
add_test(NAME grep_no_legacy_public_api_in_board_header
         COMMAND sh -c "! grep -E 'set_display_routing_enabled|set_memory_routing_enabled|set_storage_routing_enabled|set_gmmu_routing_enabled|display_routing_enabled\\\\(\\\\)|memory_routing_enabled\\\\(\\\\)|storage_routing_enabled\\\\(\\\\)|gmmu_routing_enabled\\\\(\\\\)|attach_profile|pcie_path\\\\(\\\\)|PciePath' ${CMAKE_SOURCE_DIR}/include/tlm_legacy/gpu/dgpu_board_shell.hh")

# change `cpptlm-cep-basis-source-kind-and-cell-free`(2026-11-06,台账 Entry #252)的判据:
#   ① 4 载体逐格 `ref` 可解析 + `basis ↔ ref_kind` **按载体**映射一致;
#   ② `sources.json` ↔ `kSources[]` 逐条一致;
#   ③ `CellKind::Free` 四态互斥 + 当前 0 格 + adapter 显式分支;
#   ④ 决定性变异三态(clean / dropped / downgraded)签名钉死 + 真源 sha256 未变。
add_test(NAME cep_source_registry
         COMMAND cpptlm_tests "[cep][source-registry]" -r compact)
add_test(NAME cep_source_effect_check
         COMMAND bash ${CMAKE_SOURCE_DIR}/scripts/test/cep_source_effect_check.sh)

# change `cpptlm-cep-dcoh-nvlink-refkind-migration`(2026-11-07,台账 Entry #266)的判据:
#   ① `cxl_dcoh` / `nvlink_sharp` 接入 `RefKind` 后的逐格一致性(含「PublicDirect 指向 Derived/AdrContract ⇒ 红」负控);
#   ② **零追溯降级**(许可表 / 来源枚举 / basis 取值未被改动);
#   ③ B3b-2 的 **deferral 机器可查登记**校验(4 族齐全 + 字段齐备 + 台账凭据可解析)
#      ⚠️ 该闸**不**改 B3b-2 计数(仍 0/4)—— 登记 ≠ 达成(per `07 号` SU · 六 / Entry #264)。
add_test(NAME cep_refkind_coverage
         COMMAND cpptlm_tests "[cep][refkind][coverage]" -r compact)
add_test(NAME cep_b3b2_deferral_check
         COMMAND bash ${CMAKE_SOURCE_DIR}/scripts/test/cep_b3b2_deferral_check.sh)

# `obj-cep-custom-protocol` §6 **强制-3 / 强制-4**(台账 Entry #561)的判据:
#   ① S2 / S3 两条状态登记齐备 + `status` 值域合法 + `reason` 非空 + `ledger_entry` 可解析;
#   ② 与 objective §6 强制-3/4 两行**交叉一致**(行首匹配);
#   ③ **4 条决定性变异**(删 S3 / status 越界 / ledger_entry 指向不存在 Entry / not_achieved 无 reason)
#      ⇒ 闸有牙;**基线变异(M0 未变异)必须报绿** ⇒ 无误伤。
#   ⚠️ 该闸**不改** S2/S3 的达成状态 —— 登记 ≠ 达成(per objective §6 强制-3/4 与 §0.2 禁令):
#      S1 绿 ⛔ **不等于** objective 可结项。
add_test(NAME cep_custom_protocol_deferral_check
         COMMAND bash ${CMAKE_SOURCE_DIR}/scripts/test/cep_custom_protocol_deferral_check.sh)

# change `cpptlm-cep-ualink-coherence-engine`(2026-11-07,台账 Entry #269)的判据:
#   ① UALink **记账级专用承载**引擎的三分法观测面(记账 2 / 拒绝 7 / pending 1)+ 4 条机器可判不变量;
#   ② completion 记账**不依赖有序性**(中途探针 + 端态 + **决定性变异** ⇒ 判据有牙);
#   ③ 装配闭环(`ualink_4` **required** plane 绑定 + 负控)+ **零发射**;
#   ④ **B3b-2 仍 0/4** 的断言显式存在(本 change **不改**计数,per `07 号` SU · 四 D-1)。
add_test(NAME cep_ualink_engine
         COMMAND cpptlm_tests "[cep][ualink][engine]" -r compact)

# change `cpptlm-cep-refkind-carrier-whitelist-contract`(2026-11-07,台账 Entry #272)的判据:
#   载体自足性的**唯一白名单**已登记进契约面,且**唯一 + 三处一致**(契约面 + UIS-10 探针 + CP-05 探针)。
#   ⚠️ doc-only:0 源码 / 0 探针实现 / 0 声明 / 0 计数改动。
add_test(NAME cep_refkind_whitelist_contract
         COMMAND cpptlm_tests "[cep][refkind][whitelist]" -r compact)

# `B3b-2` 受限族的 **D-4 触发探测清单**闸(2026-11-07,per 台账 Entry #274 §④ E1 + Entry #277):
#   ① 探测清单的结构 / 覆盖谓词(4 族 × 2 路径 = 8 槽位)/ 合规边界 / 防漂移
#   ② **5 个决定性变异**按固定签名变红(证明判据有牙,非恒真)
#   ⚠️ 本闸只校验**协议清单**;⛔ 不保证执行者未在其他渠道接触规范正文(incident 登记 + 季度人工审计)
#   ⛔ **不改**任何 DoD 计数(B3b-2 仍 0/4)
add_test(NAME cep_b3b2_d4_probe_check
         COMMAND bash ${CMAKE_SOURCE_DIR}/scripts/test/cep_b3b2_d4_probe_check.sh)

# ── 2026-11-07(Entry #278):**注册债**清理 ──────────────────────────────
# ⚠️ 此前 3 个反向验证脚本**既未注册 ctest 也未登记进 `scripts/README.md`**
#    ⇒ 它们**从不被 CI 执行**(判据可能早已失效而无人知道)。
#    实测三者均跑绿(rc=0 / 12s·1s·4s)⇒ 是**注册债**而非判据漂移 ⇒ 本次注册。
add_test(NAME cep_cxl_dcoh_adapter_reverse_verify
         COMMAND bash ${CMAKE_SOURCE_DIR}/scripts/test/cep_cxl_dcoh_adapter_reverse_verify.sh)
add_test(NAME cep_freeze_reverse_verify
         COMMAND bash ${CMAKE_SOURCE_DIR}/scripts/test/cep_freeze_reverse_verify.sh)
# ⚠️ **RUN_SERIAL 理由**(与 `cep_decl_reverse_verify` 同类竞态,2026-11-19 补):
#    ⚠️ **2026-11-24 订正**(per 台账 Entry #543 ⑨):本脚本**已改为拷贝根形态**
#    ⇒ **不再改写**仓内 `include/tlm_legacy/cep/fabric.json` ⇒ 下面的「中间态」风险**已消除**;
#    **RUN_SERIAL 保留**作为纵深防御(零成本,且防将来形态回退)。
#    原描述:本脚本**临时改写**仓内 `include/tlm_legacy/cep/fabric.json` 再还原 ⇒ 在 `ctest -j4` 下与
#    **读**该文件的测试并行时,读者会读到**中间态** ⇒ 假红。
#    实测受害者 = `cep_freeze_check`(对 89 个冻结产物逐个 sha256,含 fabric.json)。
#    ⇒ 修法同兄弟 `cep_decl_reverse_verify`:`RUN_SERIAL` 让改写者独占运行 ⇒
#      读者天然安全,且**未来新增读者无需同步**(RESOURCE_LOCK 需枚举全部读者,脆弱)。
#    ⚠️ 该脚本文件头原写「刻意不注册进 ctest」,与事实相反(早已注册),已在脚本内订正。
set_tests_properties(cep_freeze_reverse_verify
                     PROPERTIES WORKING_DIRECTORY ${CMAKE_SOURCE_DIR}
                                RUN_SERIAL TRUE)
add_test(NAME cep_tilelink_engine_failclosed
         COMMAND bash ${CMAKE_SOURCE_DIR}/scripts/test/cep_tilelink_engine_failclosed.sh)

# 冻结面**授权闸的反向自测**(2026-11-19,per 台账 Entry #506「顺带发现」):
#   `--authorized-by` 的合法 id 集合曾由 `grep "^### "` 提取 ⇒ 台账 Entry **正文里的
#   `###` 级子标题**(如「授权明细」「验收」)也进入可选集合 ⇒ **可用子标题冒充授权记录**
#   (实测台账 681 个 `###` 标题中 177 个是这种伪造入口)。
#   ⇒ 闸已收紧为只认 `### Entry #<数字>`;本测试**证明收紧后仍有牙**
#     (真 entry 被接受 · 子标题被拒 · 真实台账 id 形态合规)。
add_test(NAME cep_freeze_auth_selftest
         COMMAND bash ${CMAKE_SOURCE_DIR}/scripts/test/cep_freeze_check.sh --self-test)
set_tests_properties(cep_freeze_auth_selftest PROPERTIES WORKING_DIRECTORY ${CMAKE_SOURCE_DIR})

# ── 2026-11-09(per 台账 Entry #303):**CEP E2E 双向闸**(台账 ↔ 仓内 run 产物)──
# retention **丙**(Entry #295):首批 run 只入库 `metrics.json` + `simulation_config.json`
# ⇒ 台账结论首次**可对账**(`metrics_sha256` ↔ 仓内文件);零 orphan + sha256 相等。
add_test(NAME cep_e2e_reconcile_check
         COMMAND bash ${CMAKE_SOURCE_DIR}/scripts/test/cep_e2e_reconcile_check.sh)

# ── 2026-11-13(change `cep-evidence-tier-declaration` / per `ADR-CEP-20` 决策 6(ii)):
#    **双向闸的 4 条决定性变异**(档位声明缺失 / 档位未登记 / 僵尸档位登记 / 必填键缺失)。
# ⚠️ 只在**影子副本**上做(`CEP_RECONCILE_JSONL` / `CEP_RECONCILE_TIERS`)⇒ 真实仓字节
#    指纹前后必须相等;每条变异须**按签名红**(⛔「rc≠0」不构成红因)。
add_test(NAME cep_e2e_reconcile_mutations
         COMMAND bash ${CMAKE_SOURCE_DIR}/scripts/test/cep_e2e_reconcile_check.sh --mutations)
set_tests_properties(cep_e2e_reconcile_mutations
                     PROPERTIES WORKING_DIRECTORY ${CMAKE_SOURCE_DIR})

# ── 2026-11-13(per 台账 Entry #396 / #397 / change cpptlm-cep-full-green-run-evidence):
#     **拓扑级「全绿 run」证据闸** ──
# 六条判据(C1 违例类实测 / C1' 样本活性见证 / C2 零违例 / C3 IC3 通过态 /
# C4 拓扑链身份锚 / C5 证据登记)+ **6 条决定性变异**(影子副本上**按签名红**)
# + 还原后基线绿 + **真实仓字节指纹前后相等**。
# ⚠️ C4 的锚点用**对账清单条目 + 指纹**,⛔ 不用「假设行」区分拓扑级/模型级
#   (两者共用 H3 行)⇒ 合成 fixture 与模型级实例**均自动落选**。
add_test(NAME cep_full_green_run_check
         COMMAND bash ${CMAKE_SOURCE_DIR}/scripts/test/cep_full_green_run_check.sh)
set_tests_properties(cep_full_green_run_check
                     PROPERTIES WORKING_DIRECTORY ${CMAKE_SOURCE_DIR})

# ── 2026-11-09(per 台账 Entry #305 / Entry #295 F-08 残余):**索引位置闸** ──
# 「索引永久置于文末」纪律(新增段落 SHALL 插在索引之前 ⇒ 既有 path:line 锚点零位移)
# 的**机器可判**载体:索引之后零个 `## ` + 索引计数自述与实际逐个相等。
add_test(NAME cep_index_position_check
         COMMAND bash ${CMAKE_SOURCE_DIR}/scripts/test/cep_index_position_check.sh)

# ── 2026-11-13(per 台账 Entry #373 / change cpptlm-cep-dod-reading-consistency):**DoD 读法闸** ──
# 「唯一权威声明处 + 其余载体只写指针」纪律的机器可判载体:4 条整行锚(整行全等 + 唯一承载
# 文件 + 行次数==1)+ 旧文零命中 + 作用域要素 + 绝对禁令不复活 + 5 条禁表述 + 指针目标存在,
# 并配 10 条决定性变异(M1~M10 · 只在影子树)。
add_test(NAME cep_dod_reading_check
         COMMAND bash ${CMAKE_SOURCE_DIR}/scripts/test/cep_dod_reading_check.sh)

# ── 2026-11-13(per 台账 Entry #379 / change cpptlm-cep-iag-gate-execution-arm):**IAG 执行臂对账闸** ──
# 「装配闸族(IAG)不再只测不拦」的对账载体:两臂(装配路径臂 + 离线 CLI 臂)存在且共用
# 同一份判据实现与加载器 + 判据本体零 diff + CLI 已注册 + validate_topology 的 IAG
# 第二段在命令面内 + CEP config 清单 == 磁盘实数;并配 2 条决定性变异。
add_test(NAME cep_iag_gate_reconcile_check
         COMMAND bash ${CMAKE_SOURCE_DIR}/scripts/test/cep_iag_gate_reconcile_check.sh)

# change `cep-ssp-config-surface`(SYN-1 · 台账 Entry #566):**SSP 声明面定位面**闸
#   —— 10 条布局规则 × **红因签名断言**（⛔ 不断言 rc≠0）+ 零残留 + 空 glob 断言有牙
#      + 用户面不污染既有闸 + ≥2 条决定性变异
add_test(NAME cep_ssp_layout_check
         COMMAND bash ${CMAKE_SOURCE_DIR}/scripts/test/cep_ssp_layout_check.sh)

# change `cep-topology-synthesis`(SYN-2 · 台账 Entry #564):**生成器**（模板 + 生成 + provenance）的 16 条判据
#   —— 含幂等 / 六类固定红因 / `--check` 零写盘 / 生成物过装配闸 / **入库示例未漂移**。
add_test(NAME cep_ssp_gen_topology
         COMMAND bash ${CMAKE_SOURCE_DIR}/test/test_cep_ssp_gen_topology.sh)

# change `cep-ssp-e2e-demo`(SYN-3 · 台账 Entry #568):**SSP 声明的全域静态洞检**
#   —— 正控(9 格全定义) + 反向 fixture(注入 null ⇒ 按签名 `SSPE2E-01`) + 两类参数/解析误用
add_test(NAME cep_ssp_hole_check
         COMMAND bash ${CMAKE_SOURCE_DIR}/test/test_cep_ssp_hole_check.sh)

# change `cep-ssp-e2e-demo`(SYN-3):**E2E 证据的零写盘复查**
#   —— 生成可重放且入库件未漂移 + 装配闸 PASS(⛔ SKIP 不算) + 4 类指标断言
add_test(NAME cep_ssp_e2e_verify
         COMMAND bash ${CMAKE_SOURCE_DIR}/scripts/cep/ssp_e2e_run.sh --verify-committed)
set_tests_properties(cep_ssp_e2e_verify PROPERTIES WORKING_DIRECTORY ${CMAKE_SOURCE_DIR})

# ── 2026-11-13(per 台账 Entry #384 / change cpptlm-cep-b3b2-archive-form):**归档形态对账闸** ──
# B3b-2 归档形态(MUST-FIX-3 六项)+ 回滚路径(MUST-FIX-4)的对账载体:形态定义齐备 +
# 闸的锚解析未降级 + 重定向表 + 07 号 维护态指针闭合 + 撤回标记成对;配 2 条决定性变异。
add_test(NAME cep_b3b2_archive_form_check
         COMMAND bash ${CMAKE_SOURCE_DIR}/scripts/test/cep_b3b2_archive_form_check.sh)

# ── 2026-11-19(change cpptlm-docs-index-mechanical-generation / 台账 Entry #503):**ADR 索引不腐化闸** ──
# 判据面 = `docs/adr/README.md` §7(抽取契约)。三合一:① 逐系列计数(磁盘 == 索引表行 ==
# 统计表 cell == 合计)② 逐份状态(索引格 == 同一抽取函数的结果)③ 生成器 `--check` rc=0。
# 配 4 条决定性变异(改 ADR 状态 / 加未登记 ADR / 删索引行 / 改合计 cell),跑在拷贝根。
# ⚠️ 同型失败先例:`07 号` 索引(台账 Entry #342:5 个 `## ` 未列入仍绿、行号 10/23 错)。
add_test(NAME docs_adr_index_check
         COMMAND bash ${CMAKE_SOURCE_DIR}/scripts/test/docs_adr_index_check.sh)
set_tests_properties(docs_adr_index_check PROPERTIES WORKING_DIRECTORY ${CMAKE_SOURCE_DIR})
add_test(NAME docs_adr_index_check_selftest
         COMMAND bash ${CMAKE_SOURCE_DIR}/scripts/test/docs_adr_index_check.sh --selftest)
set_tests_properties(docs_adr_index_check_selftest PROPERTIES WORKING_DIRECTORY ${CMAKE_SOURCE_DIR})
# ── 2026-12-25(ADR-GOV-01 · V-GOV-3):**ADR-X 分层修订结构闸** ─────────────────
# 5 类违例必红(missing-revision-record / su-mutated / decision-su-in-tier1 /
# banner-missing-scope / tier1a-normative-touch);范围首版仅 ADR-X*。
add_test(NAME docs_adr_revision_check
         COMMAND bash ${CMAKE_SOURCE_DIR}/scripts/test/docs_adr_revision_check.sh)
set_tests_properties(docs_adr_revision_check PROPERTIES WORKING_DIRECTORY ${CMAKE_SOURCE_DIR})
add_test(NAME docs_adr_revision_check_selftest
         COMMAND bash ${CMAKE_SOURCE_DIR}/scripts/test/docs_adr_revision_check.sh --self-test)
set_tests_properties(docs_adr_revision_check_selftest PROPERTIES WORKING_DIRECTORY ${CMAKE_SOURCE_DIR})
# ── 2026-12-26(change cpptlm-deprecation-attribute-enforcement):**`[[deprecated]]` 属性位置常驻闸** ──
# 判据：`include/` `src/` `test/` `examples/` 源码中不得出现 `[[deprecated...]]` 写在 `class`/`struct` 之前
# （GCC 语法要求属性跟在被修饰实体声明之后；旧写法会被静默忽略 ⇒ 声明意图失效）。
add_test(NAME deprecated_attribute_position_check
         COMMAND bash ${CMAKE_SOURCE_DIR}/scripts/test/deprecated_attribute_position_check.sh)
set_tests_properties(deprecated_attribute_position_check PROPERTIES WORKING_DIRECTORY ${CMAKE_SOURCE_DIR})
add_test(NAME deprecated_attribute_position_check_selftest
         COMMAND bash ${CMAKE_SOURCE_DIR}/scripts/test/deprecated_attribute_position_check.sh --self-test)
set_tests_properties(deprecated_attribute_position_check_selftest PROPERTIES WORKING_DIRECTORY ${CMAKE_SOURCE_DIR})
# ── 2026-12-26(change cpptlm-deprecation-attribute-enforcement):**「`[[deprecated]]` 属性**真生效**」闸** ──
# 判据（**编译器行为面**，与上面的**位置闸**（源码文本形态面）互补）：
#   编译 `scripts/test/deprecated_attribute_effect_probe.cc`（`-fsyntax-only`，**不进任何构建目标**），
#   断言 ① `PcieEndpointTLM` / `CoherenceDomain` / `DomainRegistry` 各自产生 `-Wdeprecated-declarations` 诊断
#        ② 输出中无 `attribute ignored in declaration`（⇒ 无属性被编译器静默丢弃）。
#   ⚠️ 该闸是 **AC-2**（「属性真生效」）在**使用点逐点处置**（AC-6）之后的**唯一可复现取证面** ——
#      处置后全量构建日志里 3 个符号的弃用诊断必然为 0（正是 AC-6 的目的）⇒ AC-2 不能再从构建日志取数。
add_test(NAME deprecated_attribute_effect_check
         COMMAND bash ${CMAKE_SOURCE_DIR}/scripts/test/deprecated_attribute_effect_check.sh)
set_tests_properties(deprecated_attribute_effect_check PROPERTIES WORKING_DIRECTORY ${CMAKE_SOURCE_DIR})

# ── 2026-11-19(change cpptlm-docs-index-generalization / 台账 Entry #504):**子目录索引一致性闸** ──
# 判据面 = `docs/README.md` §7(子目录索引登记契约)。三判据:① 覆盖(目录顶层 .md ⊆ README 登记,
# ⛔ 不递归)② docs/ 内部相对链接可达 ③ 状态**符号**一致(仅 docs/architecture;豁免表 1 项)。
# 配 5 条决定性变异(删登记 / 加未登记 .md / 改本体系号 / 断同目录链接 / **清空豁免表必红**),
# 全部跑在拷贝根 —— `07 号` 与 `cep/*` 在 M1 冻结面内,直接改真文件会让 cep_freeze_check 整组 rc=1。
add_test(NAME docs_index_consistency_check
         COMMAND bash ${CMAKE_SOURCE_DIR}/scripts/test/docs_index_consistency_check.sh)
set_tests_properties(docs_index_consistency_check PROPERTIES WORKING_DIRECTORY ${CMAKE_SOURCE_DIR})
add_test(NAME docs_index_consistency_check_selftest
         COMMAND bash ${CMAKE_SOURCE_DIR}/scripts/test/docs_index_consistency_check.sh --selftest)
set_tests_properties(docs_index_consistency_check_selftest PROPERTIES WORKING_DIRECTORY ${CMAKE_SOURCE_DIR})

# ── 2026-11-19(change cpptlm-subdir-agents-governance):**子目录 AGENTS.md 治理闸** ──
# `agents_md_lint.py --all`：15 份子目录 AGENTS.md 的 体量(≤10 KiB) / 单行(≤1000) /
# **未标注失效引用** / 根文件登记清单对账。配 6 条决定性变异(未登记文件 · 幽灵登记 ·
# 未标注失效路径 · **标注后放行** · 体量超限 · 单行超长),跑在拷贝根。
add_test(NAME agents_md_lint_all
         COMMAND python3 ${CMAKE_SOURCE_DIR}/scripts/test/agents_md_lint.py --all --strict)
set_tests_properties(agents_md_lint_all PROPERTIES WORKING_DIRECTORY ${CMAKE_SOURCE_DIR})
add_test(NAME agents_md_lint_selftest
         COMMAND python3 ${CMAKE_SOURCE_DIR}/scripts/test/agents_md_lint.py --selftest)
set_tests_properties(agents_md_lint_selftest PROPERTIES WORKING_DIRECTORY ${CMAKE_SOURCE_DIR})

# ── 2026-11-26(per 台账 Entry #553 / change cep-ssp-declaration):**SSP 声明面（批 1）** ──
# ★ V-24-2 killer：`configs/cep/std/` 的 MESIF SSP 与 `mesif_state_spec.hh` 的 `kTable` 逐格相等
#   （state/event 数 · transition 目标 · perm 投影 · 逐格 basis.kind/pending · 投影 basis）·
#   **双向** + 反向见证（JSON 改一格 ⇒ 不等）+ loader fail-closed 红因签名 E1..E12 抽样
#   + 14 核心锚封闭 / 逐字名 / flow 部分映射的诚实边界。
add_test(NAME cep_ssp_declaration COMMAND cpptlm_tests "[cep][ssp]" -r compact
         WORKING_DIRECTORY ${CMAKE_SOURCE_DIR})
add_test(NAME cep_ssp_check
         COMMAND bash ${CMAKE_SOURCE_DIR}/scripts/test/cep_ssp_check.sh)

# ── 2026-12-02(change cpptlm-tlm-unit-kernel):**TlmUnit 事务层内核 Phase 1（PoC）** ──
# 标签 [tlm_unit]：事务边界契约（TxnBlock / fail-loud）+ 注册表判别力
# + extension 生命周期 + clone_for_split + 冻结/范围守卫（钉基线，⛔ 非 git diff HEAD）。
add_test(NAME tlm_unit_kernel COMMAND cpptlm_tests "[tlm_unit]" -r compact)

# ── 2026-12-07(change cpptlm-port-manager-ownership-lifetime):**PortManager 所有权** ──
# 标签 [port_manager]：属主唯一 / 视图同长同序 / mirror 非拥有 / 泄漏与 teardown。
# 窄口径 CI 绿门见 change 的 proposal.md Why 段（⛔ 不承诺全量 0 泄漏）。
add_test(NAME port_manager_ownership COMMAND cpptlm_tests "[port_manager]" -r compact)
add_test(NAME port_manager_teardown_check
         COMMAND bash ${CMAKE_SOURCE_DIR}/scripts/test/port_manager_teardown_check.sh)

# ── ModuleGroup 装配域隔离 / 失败回滚（ADR-X.24 D1~D5 / V24-*）──
# 2026-12-15: 此前 [assembly-scope] 20 例与 [module][group] 用例已编译进 cpptlm_tests，
# 但**没有 ctest 注册条目** ⇒ CI 的 ctest 从不执行它们（只能手跑）。
# 补注册：assembly-scope 独立条目 + module_group 基础语义条目（二者有交集 [module][group]）。
add_test(NAME module_group_assembly_scope
         COMMAND cpptlm_tests "[assembly-scope]" -r compact)
add_test(NAME module_group
         COMMAND cpptlm_tests "[module][group]" -r compact)
set_tests_properties(module_group_assembly_scope module_group PROPERTIES
        WORKING_DIRECTORY ${CMAKE_SOURCE_DIR})

# ── Step 7b ChStream 二次绑定守卫（ADR-X.22:296 同型缺口 / objective §5 row 7）──
# 2026-12-15: 新增 [step7b] 负例（src 端 + dst 端）+ 正控；此条确保 CI 的 ctest 会执行。
add_test(NAME step7b_portpair_double_bind_guard
         COMMAND cpptlm_tests "[step7b]" -r compact)
set_tests_properties(step7b_portpair_double_bind_guard PROPERTIES
        WORKING_DIRECTORY ${CMAKE_SOURCE_DIR})

# ── F-17 / F-18 / F-20 覆盖补全：VC 队列析构归零 + test_stats_accuracy + vram_ctrl 纳入 ctest ──
add_test(NAME virtual_channel COMMAND cpptlm_tests "[virtual][channel]" -r compact)
add_test(NAME stats_accuracy COMMAND cpptlm_tests "[stats][accuracy]" -r compact)
add_test(NAME vram_controller_tlm COMMAND cpptlm_tests "[vram_ctrl]" -r compact)
set_tests_properties(virtual_channel stats_accuracy vram_controller_tlm PROPERTIES
        WORKING_DIRECTORY ${CMAKE_SOURCE_DIR})

# ── ADR-X.20 V-22 / A-27：TransactionTracker 多线程 TSAN 取证 ──
# 独立 harness 编译（-fsanitize=thread）8 线程 × 400 轮混跑，要求 0 条 TSAN 报告。
add_test(NAME tlm_unit_tsan_check
         COMMAND bash ${CMAKE_SOURCE_DIR}/scripts/test/tlm_unit_tsan_check.sh)
set_tests_properties(tlm_unit_tsan_check PROPERTIES
        WORKING_DIRECTORY ${CMAKE_SOURCE_DIR})

# 测试退役流水线对账闸：清单行数 == legacy 标签用例数
add_test(NAME tlm_unit_migration_ledger_check
         COMMAND bash ${CMAKE_SOURCE_DIR}/scripts/test/tlm_unit_migration_ledger_check.sh)
set_tests_properties(tlm_unit_migration_ledger_check PROPERTIES
        WORKING_DIRECTORY ${CMAKE_SOURCE_DIR}
        LABELS "family:foundation;build:off;strength:exact")

# ── D4 / V16-7：实例级端口数（params.port_count）──
add_test(NAME instance_port_count COMMAND cpptlm_tests "[port_count]" -r compact)
set_tests_properties(instance_port_count PROPERTIES
        WORKING_DIRECTORY ${CMAKE_SOURCE_DIR}
        LABELS "build:off;strength:exact")

# ── C4 cpptlm-test-regression-restoration：弱断言 / 空壳测试常驻闸 ──
add_test(NAME weak_assertion_gate_check
         COMMAND bash ${CMAKE_SOURCE_DIR}/scripts/test/weak_assertion_gate_check.sh)
set_tests_properties(weak_assertion_gate_check PROPERTIES WORKING_DIRECTORY ${CMAKE_SOURCE_DIR})
add_test(NAME weak_assertion_gate_check_selftest
         COMMAND bash ${CMAKE_SOURCE_DIR}/scripts/test/weak_assertion_gate_check.sh --self-test)
set_tests_properties(weak_assertion_gate_check_selftest PROPERTIES WORKING_DIRECTORY ${CMAKE_SOURCE_DIR})
