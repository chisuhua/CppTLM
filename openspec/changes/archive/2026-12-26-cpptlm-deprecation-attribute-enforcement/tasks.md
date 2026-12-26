## Tasks

> **配套**: `.rddf/plans/cpptlm-deprecation-attribute-enforcement.md`（TDD 5 步实施计划）· `proposal.md`（判据真源，9 条 AC）
> **objective**: `objective-cpptlm-health-remediation` §5 · **波次**: W1 · **优先级**: P0
> **纪律**: 每条 task 的完成以 **AC 的取数命令实测输出**为准，⛔ 不得以「已改」自证。

### T-1 · 3 处 `[[deprecated]]` 属性位置修正 + 失败基线

- [x] **T-1.1** 取失败基线（全量构建日志）：`grep -c 'attribute ignored in declaration' /tmp/opencode/c2_build_baseline.log` ⇒ **129**（> 0 ✅；⚠️ plan 原文写「130」⇒ 按实测修正为 129）
- [x] **T-1.2** 改 `include/tlm_legacy/gpu/pcie_endpoint_tlm.h:57`：`[[deprecated(...)]] class PcieEndpointTLM` ⇒ `class [[deprecated(...)]] PcieEndpointTLM`
- [x] **T-1.3** 改 `include/core/coherence_domain.hh:30` / `:55`：同理（CoherenceDomain / DomainRegistry）
- [x] **T-1.4** 增量构建（**124 个受影响 TU 全覆盖** —— touch 3 头 + 2 源文件强制重编）⇒ `grep -c 'attribute ignored in declaration' /tmp/opencode/c2_build_final.log` == **0** ✅（AC-1）
- [x] **T-1.5** ⚠️ **取数口径修正（2026-12-26）**：AC-2 改由**编译器行为闸**取证 ⇒ `bash scripts/test/deprecated_attribute_effect_check.sh` rc=0（3 个符号各产生 1 条 `-Wdeprecated-declarations` 诊断 + **0 处** `attribute ignored in declaration`）；处置**前**的中间日志作辅助留证（`/tmp/opencode/c2_build_after.log`：396 条覆盖 3 符号）—— **不可复现**，不作主判据
- [x] **T-1.6** `git diff` 逐行确认：**方法签名/实现改动行 = 0**；`src/core/coherence_domain.cc` **整体零 diff**；属性位置修正 = **3 行**（每类 1 行）；局部抑制包裹行**另计**（AC-4，见 proposal AC-4 的口径修正说明）

### T-2 · 生效后警告的逐点裁决与处置（src/ 使用点）

- [x] **T-2.1** 解析构建日志，按 文件 / 符号归类全部 `-Wdeprecated-declarations`：**396 条**（本次 3 符号）+ **9 条既有**（`DGpuBoard::framebuffer_storage_` ×6 · `GmmuTLM::set_*` ×3）
- [x] **T-2.2** 对 `src/` 每个使用点逐条裁决（仍在承重 / 迁移未完成）+ 处置：裁决表见 `.rddf/reviews/cpptlm-deprecation-attribute-enforcement-verify.md`；处置 = **局部抑制 + 理由注释**。
      ⚠️ **In-Scope 2 (a)「撤销 deprecated 标记」未采纳** —— 撤销即改「该类是否应废弃」的 ADR 判定（ADR-DGPU-08 §2.3 / ADR-CEP-07A IC1）⇒ 撞 proposal Impact 的 `design_drift` 红线 ⇒ 改走「保留标记 + 局部抑制 + 逐点裁决记录」（proposal Capabilities 明列为本 change 产出）
- [x] **T-2.3** 裁决记录落验收报告（每条 `src/` 警告对应一条裁决）（AC-6）
- [x] **T-2.4** `include/chstream_register.hh` 注册点处置：⚠️ **`_Pragma` 在宏体内 GCC 直接报错**（`'#pragma' is not allowed here`）+ 诊断 pragma 按**展开点**判定 ⇒ 抽出 2 个 `inline` helper + 文件作用域 `#pragma`（注册**顺序完全保持**：object 注册在原位、adapter 注册在原位）

### T-3 · `test/` 使用点局部抑制（带理由注释）

- [x] **T-3.1** 从构建日志列出需抑制的 test 文件清单 ⇒ **12 个**：`test_coherence_domain` · `test_domain_boundary` · `test_pcie_axi_adapter_basic` · `test_pcie_bypass_data_path` · `test_pcie_endpoint_bar_routing` · `test_pcie_endpoint_config_space` · `test_pcie_endpoint_doorbell_queue` · `test_pcie_endpoint_from_config` · `test_pcie_endpoint_msix` · `test_pcie_endpoint_msix_state` · `test_pcie_endpoint_tick_e2e` · `test_pcie_endpoint_with_ll`
- [x] **T-3.2** 逐文件加**文件级** `#pragma GCC diagnostic push/ignored/pop` + 理由注释（⛔ 不动 CMake 全局标志；⛔ 不改测试语义）；另**移除** `test/test_param_effect_landing.cc` 上一个会话误加的 pragma（其 3 条警告**全属既有** `GmmuTLM` 成员级 deprecated ⇒ 本 change 不涉及 ⇒ 不掩盖、保持基线可见）
- [x] **T-3.3** 复跑构建（124 TU）⇒ 本次 3 符号弃用诊断 **0** 条（既有 9 条保留）；`grep -rn 'Wno-deprecated-declarations' CMakeLists.txt cmake/ test/` ⇒ **空** ✅（AC-8）
- [x] **T-3.4** defer commit

### T-4 · 常驻闸（形态 + 行为双闸）

- [x] **T-4.1** `scripts/test/deprecated_attribute_position_check.sh`（扫描 `include/` `src/` `test/` `examples/`，排除 `external/` `build*/`；剥离注释与字符串字面量）
- [x] **T-4.2** 负向自测：旧写法（属性在 class 之前）⇒ 闸判红；当前仓 ⇒ 0 命中绿（`--self-test` 2/2 ✅）
- [x] **T-4.3** `test/CMakeLists.txt` 注册 ctest 条目 `deprecated_attribute_position_check` + `_selftest` ⇒ 实跑 **Passed** ✅（AC-5）
- [x] **T-4.4** **行为闸**（AC-2 的可复现取证面）：`scripts/test/deprecated_attribute_effect_check.sh` + `scripts/test/deprecated_attribute_effect_probe.cc`（`-fsyntax-only`、**不进任何构建目标**）⇒ 断言 3 个符号**各自**产生弃用诊断 + 0 处 `attribute ignored`；**负向判别力实测**：造「属性位置错位」副本 ⇒ **3 条 `attribute ignored` + 0 条弃用诊断** ⇒ 闸判红 ✅；ctest 条目 `deprecated_attribute_effect_check` 实跑 **Passed** ✅

### T-5 · 收口验证（AC-3 / AC-7 / AC-9）

- [x] **T-5.1** 构建 rc=0、**124 个受影响 TU 全覆盖**（AC-7；⚠️ 「全量 435 TU」未重跑 —— 成本约 4h @ j=1；改动前的全量基线构建 rc=0 + 本次覆盖全部受影响 TU ⇒ 合取为「全量可编译」；如需严格全量取证可后台补跑）；`git diff --name-only | grep 'include/abi/'` ⇒ **空** ✅（AC-3）
- [x] **T-5.2** ctest 失败集合对照（AC-9）：**基线 7 条**（主仓 `ctest` 实测）⊆ 变更后集合（99 `cep_docs_sync_check` · 100 `rddf_stage_gate` · 110 `cep_spec_strict_check` · 149 `cep_gate_selftest` · 167 `cep_registry_baseline_check` · 197 `cep_full_green_run_check` · 143 `cep_parity_trace_e2e` 在 worktree 为 Skipped）；**新增失败 = 0** ✅；worktree 另有 3 条（94/95/96）**属 worktree 环境特有**（`openspec/changes/archive/` 被 gitignore，worktree 缺 102 个未 force-add 的归档目录：worktree 126 vs 主仓 228；失败点为读归档 spec 为空，且未改这两个测试文件）⇒ 与本 change 无关
- [x] **T-5.3** `grep -rn 'Wno-deprecated-declarations' CMakeLists.txt cmake/ test/` ⇒ **空** ✅（AC-8）
- [x] **T-5.4** proposal AC-1 ~ AC-9 逐条勾选（附取数输出）
- [x] **T-5.5** defer commit（合成单一 commit）
