# cpptlm-compiler-warning-gate 验收报告

## 判据来源
- objective：`obj-cpptlm-health-remediation` DoD-2 (C3 部分)
- proposal：`openspec/changes/cpptlm-compiler-warning-gate/proposal.md` AC-1~AC-10
- 基线：`/tmp/opencode/c3_build_baseline.log`（4106 warning，CCACHE_DISABLE=1 全量）

## 判定
- [x] AC-1 warning 总数 <=500：125（`grep -c 'warning:'` 于 CCACHE_DISABLE=1 clean build）
- [x] AC-2 unused-parameter+unused-value <=100：0
- [x] AC-3 编译 0 error：rc=0（`[100%] Built target cpptlm_tests`）
- [x] AC-4 注册表语义等价：`--list-types --json` 集合相等（65==65，before/after diff 为空）
- [x] AC-5 剩余 125 条逐条有结论：见下表
- [x] AC-6 CI 含 -Werror：`.github/workflows/ci.yml` configure/build 均显式 `-Werror=unused-parameter -Werror=unused-value`；CMakeLists 同步强制
- [x] AC-7 无新增全局警告抑制：`grep -rn 'Wno-' CMakeLists.txt cmake/ test/CMakeLists.txt` 为空
- [ ] AC-8 四腿全绿：Release(-Werror) ✅；Debug/Debug+ASan/PTX-EMU 未在本机实测（PTX-EMU external/PTX-EMU 为空 ⇒ 依赖缺失 deferral）
- [x] AC-9 include/abi 零 diff：`git diff --name-only | grep 'include/abi/'` 为空
- [x] AC-10 ctest 无回归：失败 9 条 = worktree 基线同集（cep_stub_cache_core / cep_scenario_anchor_reconciliation / cep_all / cep_docs_sync_check / rddf_stage_gate / cep_spec_strict_check / cep_gate_selftest / cep_registry_baseline_check / cep_full_green_run_check）

## AC-5 剩余 warning 逐条结论（125）
### deprecated-declarations（82，既有债，不在 C2/C3 scope；C2 已处置 3 个类级符号）
- src/tlm/gpu/dgpu_board_shell.cc:26/32 (6)：framebuffer_storage_ 已废弃但承重路径仍在用 → 既有，待后续迁移 change。
- test/test_gmmu_tlm.cc (27) / test/test_gmmu_tlm_timing.cc (25) / test/test_gmmu_iova_match.cc (6) / test/test_param_effect_landing.cc (3) / test/test_sdma_engine_timing.cc (3)：GmmuTLM::set_* 废弃 API，测试按既有契约调用 → 既有；迁移到 CrBundle 需独立 change。
- test/test_pcie_endpoint_ip_basic.cc (2) / test/test_pcie_endpoint_ip_simmodule_refactor.cc (8)：PcieLinkPhyMuxTLM attach/detach 已废弃 → 既有测试覆盖旧路径。
- test/test_pcie_tlp_wire_bundle_basic.cc (2)：PcieTlpWireBundle to/from_descriptor 已废弃 → 既有。

### unused-result（11，既有）
- test/test_json_includer.cc (10) + test/test_config_inheritance.cc (1)：test helper 对 write/system 返回值不敏感；config_inheritance 已用 `(void)_wr` 抑制但 GCC 仍报（warn_unused_result 属性）→ 已记录；后续可改为断言。

### unused-but-set-variable（8）
- src/tlm/gpu/sm/vector_alu.cc:34 `lane`：既有；需看语义再处置。
- test/test_cache_tlm_comprehensive.cc:34 `resp` / test/test_cep_authority_migration.cc:140 `ambiguous`：测试中构造但未断言的中间值 → 既有。
- test/test_sdma_engine_timing.cc (5) `desc`：同上。

### address（5）
- include/tlm_legacy/cep/broadcast_null_tracker.hh:68：编译期 constexpr 地址比较，GCC 误报风格；行为无害。

### unused-variable（4）
- test/test_phase7_transaction_lifecycle.cc:369/371/432：既有测试占位变量。
- src/tlm/pcie/pcie_tlp_codec.cc:338 `raw_type_byte`：既有。

### type-limits（4）
- test/test_cep_mesif_adapter.cc:150 (2) / test/test_phase4_error_context.cc:172 (2)：无符号比较恒真，既有测试写法。

### unused-function（3）
- test/test_cache_tlm_comprehensive.cc (2) / test/test_gmmu_tlm_timing.cc (1)：既有 helper。

### array-bounds=（3）
- include/framework/bidirectional_port_adapter.hh:213：模板实例化下 GCC 保守告警；需针对性看实参。

### dangling-reference（2）
- test/test_cep_hierarchical_directory.cc:65 / test/test_cep_ssp_runtime.cc:172：既有测试写法。

### sign-compare（2）
- test/test_chstream_port.cc:41 / test/test_stats_core.cc:568：既有。

### other（1）
- test/test_pcie_endpoint_ip_simmodule_refactor.cc:322：dynamic_cast 永远失败的既有断言写法。

## D1 决议（证据闭环）
pcie_endpoint_tlm.h 在基线中无 unused-param 告警；冻结文案“零修改（仅可加 [[deprecated]] 属性）”保持不破。

## 遗留
- AC-8 四腿仅实测 Release；PTX-EMU submodule 缺失（环境依赖）登记 deferral。
- 46 条 deprecated-declarations 属 C2 范围外（GmmuTLM 成员/API、PcieLinkPhyMuxTLM、framebuffer_storage_）→ 建议后续 C2b/独立 change。
