# scripts/CMakeLists.txt — Python 拓扑验证集成 (重构后)
#
# 5 子目录布局 (2026-06-08):
# - scripts/build/      build.sh, format.sh
# - scripts/test/       test.sh, run_all_tests.sh, ci_e2e_test.sh
# - scripts/pipeline/   run_full_pipeline.sh
# - scripts/topology/   topology_*.py, analyzer.py, path_tracer.py, credit_flow.py
# - scripts/stats/      stats_*.py, layout_manager.py, derive_expr.py
# - scripts/docs/       gen_adr_index.py（文档索引机械生成器）
#
# 本文件调度 topology/ 下的 topology_validator.py 作为 cmake target。

find_package(Python3 QUIET)

if(Python3_EXECUTABLE)
    message(STATUS "Python3 found: ${Python3_EXECUTABLE}")

    set(TOPOLOGY_VALIDATOR "${CMAKE_SOURCE_DIR}/scripts/topology/topology_validator.py")

    # Helper function to add a single validation
    function(add_topology_validation name config)
        add_custom_target(${name}
            COMMAND ${Python3_EXECUTABLE} ${TOPOLOGY_VALIDATOR}
                ${config}
            WORKING_DIRECTORY ${CMAKE_SOURCE_DIR}
            COMMENT "Validating ${config}..."
        )
    endfunction()

    # ── 拓扑校验 config 清单(**单一真源**)────────────────────────────────
    # 格式 = `<target 名>|<config 路径>`;**个体 target 与组合 target 均由此派生**
    # ⇒ 二者不可能漂移。
    # ⚠️ 2026-11-12(per 台账 Entry #358):此前个体 target 与组合 target **各手抄**了一份
    #    config 清单,组合那份的首条引用 `${CMAKE_BINARY_DIR}/configs/dgpu_board_v1_mvp.json`
    #    —— 该文件已被 T-bs-5 物理删除(根 CMakeLists.txt:93-94 注释)⇒ target 首条命令即
    #    FileNotFoundError ⇒ 其后 4 条校验 + CEP 装配闸 CLI 挂点**全部从未执行**。
    #    ⛔ 两处均不再手抄清单 ⇒ 该类漂移在结构上不可能再发生。
    set(CPPTLM_TOPOLOGY_VALIDATION_PAIRS
        "validate_mesh_2x2|${CMAKE_SOURCE_DIR}/configs/mesh_2x2_tlm.json"
        "validate_mesh_4x4|${CMAKE_SOURCE_DIR}/configs/mesh_4x4_tlm.json"
        "validate_ring_8|${CMAKE_SOURCE_DIR}/configs/ring_8_tlm.json"
        "validate_hierarchical|${CMAKE_SOURCE_DIR}/configs/hierarchical_2x2_tlm.json"
    )

    # Create individual validation targets + 派生组合 target 用的 config 清单
    set(CPPTLM_TOPOLOGY_VALIDATION_CONFIGS "")
    foreach(_pair IN LISTS CPPTLM_TOPOLOGY_VALIDATION_PAIRS)
        string(REPLACE "|" ";" _pair_parts "${_pair}")
        list(GET _pair_parts 0 _tgt_name)
        list(GET _pair_parts 1 _tgt_config)
        add_topology_validation(${_tgt_name} ${_tgt_config})
        list(APPEND CPPTLM_TOPOLOGY_VALIDATION_CONFIGS ${_tgt_config})
    endforeach()

    # CEP 装配期判据的离线挂点(队列 #4,per ADR-CEP-09 抓取点 1)。
    # 目标定义在 examples/CMakeLists.txt(先于本文件 add_subdirectory)——
    # 若不存在则跳过,避免配置期硬失败;存在时与 module_factory 闸**共享同一组判据函数**。
    set(CEP_GATE_COMMAND "")
    set(CEP_GATE_DEPENDS "")
    if(TARGET cep_channel_dependency_gate)
        set(CEP_GATE_COMMAND COMMAND $<TARGET_FILE:cep_channel_dependency_gate>)
        set(CEP_GATE_DEPENDS cep_channel_dependency_gate)
    endif()

    # ── CEP 实例级装配闸(IAG 族)的**离线挂点**(2026-11-12,per 台账 Entry #379)──
    # 装配路径臂(`src/core/module_factory.cc` Step 0.26)与本 CLI 共用**同一份**判据实现
    # ⇒ 两处结论必然一致(禁双实现)。
    # ⚠️ **单列第二段**:上面的通用段每条 config 都跑 `${TOPOLOGY_VALIDATOR}`(通用拓扑校验);
    #    CEP config 能否过该 validator **未实测** ⇒ ⛔ 不与通用段混跑(否则整条 target 可能红)。
    #    本段每条 config **只**跑 IAG CLI。
    # ⚠️ **清单派生**:本段从 `CPPTLM_CEP_VALIDATION_CONFIGS` 派生 ⇒ 两处不可能漂移
    #    (per Entry #358 的结构性修复思路)。
    # ⚠️ change `cep-topology-synthesis` SYN-2 · Entry #564：`cep_ssp_soc_minimal.json` 是
    #    `tools/ssp_gen_topology.py` 的**生成物** ⇒ 与手写 config 受同一 IAG 闸校验。
    #    ⚠️ 本 set() 块内 ⛔ 不得出现括号 —— C6 的解析是**非贪婪到第一个 ')'**。
    #    ⚠️ change `cep-ssp-e2e-demo` · Entry #568：`cep_ssp_e2e.json` 同样是生成物
    #    （模板 + user SSP + 独立实例源）⇒ 与手写 config 同受 IAG 闸校验。
    set(CPPTLM_CEP_VALIDATION_CONFIGS
        "${CMAKE_SOURCE_DIR}/configs/cep_chi_rnf_e2e_a.json"
        "${CMAKE_SOURCE_DIR}/configs/cep_chi_rnf_e2e_b.json"
        "${CMAKE_SOURCE_DIR}/configs/cep_chi_rnf_pe_minimal.json"
        "${CMAKE_SOURCE_DIR}/configs/cep_cohif_pe_minimal.json"
        "${CMAKE_SOURCE_DIR}/configs/cep_mesh_e2e.json"
        "${CMAKE_SOURCE_DIR}/configs/cep_ssp_soc_minimal.json"
        "${CMAKE_SOURCE_DIR}/configs/cep_ssp_e2e.json"
        "${CMAKE_SOURCE_DIR}/configs/cep_mesif_pe_minimal.json"
        "${CMAKE_SOURCE_DIR}/configs/cep_moesi_gpu_pe_minimal.json"
        "${CMAKE_SOURCE_DIR}/configs/cep_tilelink_pe_minimal.json"
        "${CMAKE_SOURCE_DIR}/configs/cep_ualink_engine_pe_minimal.json"
        "${CMAKE_SOURCE_DIR}/configs/cep_ualink_pe_minimal.json"
        # 2026-12-14 · G-F 收口：磁盘上的第 13 份 —— 此前**未登记**⇒ C6 对账红。
        # 它是拓扑合成器的产物（旁挂 `<name>.provenance.json`），但 C6 的排除规则**只排除
        # provenance 旁挂件本身** ⇒ 真 config 必须登记；已实测 IAG 单跑 PASS（mounted=mesh_cap）。
        "${CMAKE_SOURCE_DIR}/configs/cep_ssp_l3_minimal.json"
    )

    set(CPPTLM_CEP_VALIDATION_COMMANDS "")
    if(TARGET cep_instance_assembly_gate)
        foreach(_cep_cfg IN LISTS CPPTLM_CEP_VALIDATION_CONFIGS)
            list(APPEND CPPTLM_CEP_VALIDATION_COMMANDS
                COMMAND $<TARGET_FILE:cep_instance_assembly_gate> ${_cep_cfg})
        endforeach()
    else()
        message(WARNING "[cep] cep_instance_assembly_gate 目标不存在 ⇒ validate_topology 的 IAG 段为空")
    endif()

    # Create a combined validation target
    # ⛔ config 清单**从 CPPTLM_TOPOLOGY_VALIDATION_CONFIGS 派生**,不再手抄 ——
    #    手抄副本曾引用已删除文件 ⇒ 整条 target 跑不完 ⇒ 闸挂点从未执行。
    set(CPPTLM_TOPOLOGY_VALIDATION_COMMANDS "")
    foreach(_cfg IN LISTS CPPTLM_TOPOLOGY_VALIDATION_CONFIGS)
        list(APPEND CPPTLM_TOPOLOGY_VALIDATION_COMMANDS
            COMMAND ${Python3_EXECUTABLE} ${TOPOLOGY_VALIDATOR} ${_cfg})
    endforeach()

    add_custom_target(validate_topology
        ${CPPTLM_TOPOLOGY_VALIDATION_COMMANDS}
        ${CPPTLM_CEP_VALIDATION_COMMANDS}
        ${CEP_GATE_COMMAND}
        WORKING_DIRECTORY ${CMAKE_SOURCE_DIR}
        COMMENT "Validating all topology configurations..."
        DEPENDS cpptlm_core ${CEP_GATE_DEPENDS}
    )

else()
    message(WARNING "Python3 not found - topology validation will not be available")
    message(STATUS "To enable validation, install Python 3 and ensure it is in PATH")
endif()
