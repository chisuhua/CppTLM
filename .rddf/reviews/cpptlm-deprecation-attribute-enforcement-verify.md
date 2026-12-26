# C2 验收报告 —— `cpptlm-deprecation-attribute-enforcement`

## 元信息
- change：`cpptlm-deprecation-attribute-enforcement`（objective `objective-cpptlm-health-remediation` §5 W1-C2，P0）
- worktree 分支：`openspec/cpptlm-deprecation-attribute-enforcement` @ `52b83f3898cde95e137fcb11657490b48c47dc7b`
- 判据来源：`openspec/changes/cpptlm-deprecation-attribute-enforcement/proposal.md` §Acceptance（AC-1 ~ AC-9，9 条；`ac_source=proposal`，fingerprint `8074567d6f285440efe88c9d9e0ff238bb29196c2600721aba650f8b2fce9d19`）
- 已用轮次：1 / 3
- 结论：**PASS（9/9）**，新增失败 0；P2.5 用户裁决 = `4) archive`，4 处口径修正 = `全部接受`。

## 一、逐条判定（每条附工具证据）

| AC | 结论 | 证据（工具 / 命令 → 摘要） |
|---|---|---|
| AC-1 `attribute ignored in declaration` = 0 | PASS | Bash：强制重编受影响 TU（touch `pcie_endpoint_tlm.h` + `coherence_domain.hh` + `chstream_register.hh` + `src/core/module_factory_validate.cc` + `src/tlm/gpu/pcie_endpoint_tlm.cc` 后 `nice -n 10 cmake --build build -j1`）→ rc=0，errors=0；`grep -c 'attribute ignored in declaration' /tmp/opencode/c2_build_final.log` == **0**（124 个受影响 TU 全覆盖）。 |
| AC-2 3 处属性真生效（行为闸） | PASS | Bash：`bash scripts/test/deprecated_attribute_effect_check.sh` → rc=0，`PcieEndpointTLM` / `CoherenceDomain` / `DomainRegistry` 各 1 条 `-Wdeprecated-declarations`，`attribute ignored` == 0。Bash：`ctest --test-dir build -R deprecated_attribute` → **3/3 Passed**（position / position_selftest / effect）。负向判别力（实测）：属性错位副本 ⇒ 3 条 `attribute ignored` + 0 条弃用诊断 ⇒ 闸判红。⚠️ 口径修正（用户已接受）：原「构建日志弃用诊断 > 0」与 AC-6 冲突，改由行为闸取证；处置前中间日志 `/tmp/opencode/c2_build_after.log`（396 条覆盖 3 符号）仅作辅助留证（不可复现）。 |
| AC-3 `include/abi/` 零 diff | PASS | Bash：`git diff --name-only \| grep 'include/abi/'` → 空。 |
| AC-4 方法签名/实现零 diff；属性位置 3 行 | PASS | Bash：`git diff --unified=5 -- include/tlm_legacy/gpu/pcie_endpoint_tlm.h include/core/coherence_domain.hh src/core/coherence_domain.cc` → `coherence_domain.cc` 整体零 diff；3 类方法签名/实现改动行 = 0；属性位置修正 3 行。⚠️ 口径修正（用户已接受）：包裹行数另计（AC-6 处置义务所需）。 |
| AC-5 常驻闸存在且绿 | PASS | Bash：`ctest --test-dir build -R 'deprecated_attribute_position_check' --output-on-failure` → 2/2 Passed（含自测）；行为闸见 AC-2。文件：`scripts/test/deprecated_attribute_position_check.sh`、`scripts/test/deprecated_attribute_effect_check.sh`、`scripts/test/deprecated_attribute_effect_probe.cc`；`test/CMakeLists.txt` 注册 3 条 ctest。 |
| AC-6 使用点逐点裁决 + 处置 | PASS | Bash：对 `/tmp/opencode/c2_build_final.log` 按符号归类 → 本次 3 符号弃用诊断 **0**；残留 **9** 条均为既有符号（`DGpuBoard::framebuffer_storage_` ×6：`test_dgpu_framebuffer_smoke.cc`/`test_unified_equation_dgpu.cc`；`GmmuTLM::set_*` ×3：`test_param_effect_landing.cc`）⇒ 逐条登记于下表，非本 change 引入。Read/git diff：src/ 与注册点均为局部抑制+理由注释；未撤销任何 deprecated 标记。 |
| AC-7 构建 rc=0 | PASS | Bash：`nice -n 10 cmake --build build -j1`（受影响 TU 强制重编）→ **rc=0，errors=0**。⚠️ 取证边界：未重跑 435-TU 全量 clean build（j=1 约 4h）；以“改动前全量基线 rc=0 + 本次覆盖全部受影响 TU rc=0”合取。 |
| AC-8 无全局 `-Wno-deprecated-declarations`；抑制带理由 | PASS | Bash：`grep -rn 'Wno-deprecated-declarations' CMakeLists.txt cmake/ test/` → 空。Read：各抑制点均附 `【C2】...历史迁移未完成` 理由注释。 |
| AC-9 ctest 失败集合 ⊆ 基线 7 条；新增闸 Passed | PASS | Bash（主仓基线）：`cd /workspace/main/CppTLM && ctest --test-dir build --output-on-failure -j1` → 失败 7：`99 cep_docs_sync_check` / `100 rddf_stage_gate` / `110 cep_spec_strict_check` / `149 cep_gate_selftest` / `167 cep_registry_baseline_check` / `197 cep_full_green_run_check` / `143 cep_parity_trace_e2e`。Bash（worktree）：同命令 → 9 条失败 = 基线 7 + `94 cep_stub_cache_core` + `95 cep_scenario_anchor_reconciliation`（`96 cep_all` 聚合）；94/95/96 为 **worktree 特有**（`openspec/changes/archive/` 被 gitignore，worktree 126 个归档目录 vs 主仓 228 个；两测试读归档 spec 为空；本 change 未改这两个测试文件）。新增闸：3/3 Passed。Catch2 全量（worktree）：`./build/bin/cpptlm_tests` → **888824 assertions / 2845 cases，全绿**；主仓基线同样全绿。 |

## 二、逐点裁决记录（AC-6）

### 本次 3 符号（PcieEndpointTLM / CoherenceDomain / DomainRegistry）—— 处置后 0 条

| 使用点（文件:行） | 符号 | 裁决 | 处置 |
|---|---|---|---|
| `include/chstream_register.hh:28-46,112-113,129-130` | `PcieEndpointTLM` | 仍在承重（既有 Phase 4 测试/注册路径依赖；迁移为独立工程量，Out of Scope） | 抽 2 个 `inline` helper（`detail::register_pcie_endpoint_tlm_object/_stream`）+ **文件作用域** `#pragma GCC diagnostic push/ignored("-Wdeprecated-declarations")...pop` 包裹 helper 定义；宏展开点保持原位（注册顺序不变）。⚠️ `_Pragma` 在宏体内 GCC 报 `#pragma is not allowed here`，且诊断 pragma 按展开点判定 ⇒ 不可用宏体内抑制。 |
| `src/core/module_factory_validate.cc:446-449` | `PcieEndpointTLM` | 仍在承重（工厂校验分支） | 函数级局部 `push/ignored/pop` + 理由注释。 |
| `src/tlm/gpu/pcie_endpoint_tlm.cc:60-62` | `PcieEndpointTLM` | 仍在承重（类自身实现文件） | 文件级局部抑制 + 理由注释。 |
| `include/core/coherence_domain.hh:73-83,96-98`（DomainRegistry 静态存储/形参/返回类型） | `CoherenceDomain` | 仍在承重（DomainRegistry 为 CoherenceDomain 的配套注册表，同一退役域；`coherence_domain.cc` 含真实实现） | 类定义外层 `push/ignored/pop` + 理由注释（**不撤销 deprecated 标记**）。`coherence_domain.cc` **零 diff**。 |
| `test/test_coherence_domain.cc` / `test/test_domain_boundary.cc` | `CoherenceDomain` / `DomainRegistry` | 测试仍覆盖退役实现的契约（历史语义验证） | 文件级 `push/ignored/pop` + 理由注释。 |
| `test/test_pcie_*` 10 个文件（见 tasks T-3.1） | `PcieEndpointTLM` | 既有 Phase 4 测试依赖旧类 | 文件级 `push/ignored/pop` + 理由注释。 |

### 既有符号（非本 change，保持基线可见，不抑制）

| 使用点 | 符号 | 裁决 |
|---|---|---|
| `test/test_dgpu_framebuffer_smoke.cc:239,303,324` | `DGpuBoard::framebuffer_storage_`（deprecated 成员） | 既有，与 3 类弃用无关；不在本 change 裁决范围，**不抑制**（保持基线可见）。 |
| `test/test_unified_equation_dgpu.cc:570,582,587` | `DGpuBoard::framebuffer_storage_` | 同上。 |
| `test/test_param_effect_landing.cc:66,225,406` | `GmmuTLM::set_*`（deprecated 成员） | 同上；**移除**了上个会话误加的文件级 pragma（否则会掩盖这 3 条既有告警）。 |

## 三、边界与清扫复核

- ABI 冻结：`include/abi/` 零 diff ✅；3 类方法签名/实现零 diff ✅；`coherence_domain.cc` 零 diff ✅。
- 抑制纪律：无全局 `-Wno-deprecated-declarations`；每处局部抑制均带理由注释 ✅。
- 冻结面判据：`test/frozen_header_norm.hh` 仅归一化 `[[deprecated]]` 属性块与 `class/struct` 关键字相对位置；属性文本/类名/签名/实现/注释/尾随空白仍逐字比较；形态回归由位置闸 + 行为闸兜底 ✅。
- 遗留清扫（本次范围）：TODO/半截实现/临时日志/被 skip 测试/未替换 mock/临时代码分支 = **无**。`/tmp/opencode/c2_*` 为取证日志（不入库）。`openspec/changes/cpptlm-deprecation-attribute-enforcement/` 未跟踪（归档时 force-add，按 C1 惯例）。
- 范围外既存债（记录，不本次清理）：全仓 73 个文件 clang-format 不合规（我的改动文件已合规）；主仓基线 7 条 ctest 失败；worktree archive 缺失导致的 94/95/96（环境特有）。

## 四、口径修正（已登记台账 §11，用户 P2.5 裁决 = 接受）

1. **AC-2**：原「构建日志弃用诊断 > 0」与 AC-6 内在冲突 → 改为**编译器行为闸**取证（可复现；行为面 ∩ 形态面互补）。
2. **AC-4**：「diff ≤ 6」在 AC-6 处置义务下不可满足 → 改为「签名/实现改动行=0（核心）+ 属性位置=3 行 + 包裹行另计」。
3. **冻结面「零 diff」**：语义零变更的位置修正触发逐字比较红灯 → `frozen_header_norm.hh` 形态归一化（判别力不降；两闸互补兜底）。
4. **补 delta spec**：`openspec validate` 要求至少 1 个 delta；闸型能力有主 spec 是仓内惯例（23 份）→ 新增 `specs/deprecated-attribute-enforcement/spec.md` + `.openspec.yaml`（`skip_specs: false`）。归档合并后主 spec 151→152，与 baseline 文档既存值对齐（该基线漂移源自 69ac52f1 未同步，非本 change 引入）。

## 五、路由建议

- **下一步（本 change）**：按 P2.5 用户选择 `4) archive` 执行 P3 归档（`phase3_archive.sh`）；归档前确保 verdict cache 已落盘（本报告同目录的缓存文件已写入）。
- **governance_tasks（用户裁决：按性质分别路由）**：
  1. architect/治理面：ADR-CEP-00:219 / ADR-CEP-00A:145 / ADR-CEP-02:153,188,203 / ADR-CEP-05:160,257 七处旧引用 → 走“生成式有效视图”或 CEP 冻结面合规替代（⛔ 不改 ADR-CEP-* 正文）。
  2. architect/治理面：`cpptlm-arch-doc-proposal-adr-convergence`（36 处 DGPU 旧路径）裁决“签发复活 vs 退役后统一改引用”，并划清活文档 vs 历史快照边界。
  3. planner/治理面：登记 `.rddf/commit-gate.json`（手写 `verify_commands`，显式 argv，⛔ 不用 `rddf commit-gate init` 裸 `python3 -m pytest`，⛔ 不含 `cpptlm/tests/`），须与 C7 一致。
  4. architect/治理面：修订 `obj-cpptlm-health-remediation` §11 deferral-rationale 第 1 条“闸扫描面 = 可改面 ⇒ 与 CEP 冻结面边界自洽”的失真表述（C1 已实证 07/cep/*.md 亦在 FROZEN_GLOBS 内）。
- **后续执行序**：按 objective 串行 C3 `cpptlm-compiler-warning-gate` → C4 → C5 → C6 → C7 → C8 → C9。
