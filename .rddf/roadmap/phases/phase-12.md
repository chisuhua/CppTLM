---
id: phase-12
kind: phase
status: active
phase_refs: []
主题: 工程健康度与技术债治理 (Health / Debt Remediation)
---

## phase-12: 工程健康度与技术债治理

> **定位**：跨切面（跨 phase-1 ~ phase-10）的**工程质量治理**工作线 —— 不新增功能，只把已存在的
> 「同步面失真 / 机器层无强制 / 测试回归失守 / 结构债集中点」逐项收口。
> **不改变**：任何已签批 ADR 的决策内容 · 任何冻结面成员 · 任何既有 spec 的 Requirement 语义
> （CEP spec 的拆分只改**载体形态**，不改判据口径）。
> **真源**：本 phase 的 9 条 change 的 improvement 载体（`.rddf/improvements/cpptlm-*.md`）
> + 目标文档 `.rddf/roadmap/objectives/obj-cpptlm-health-remediation.md`。
> **诊断来源**：2026-12-25 全量健康检查（构建 546/546 · ctest 230/237 · pytest 262/262）。

### 驱动诊断（2026-12-25 实测）

| 维度 | 实测 | 判定 |
|---|---|---|
| 编译 | 546/546 目标 · 0 error · **4235 warning** | ⚠️ `-Wall -Wextra -Wpedantic` 已开但**未接 `-Werror`** ⇒ 警告无门禁 |
| ctest | **230/237 通过（97%）** · 7 失败 | ⚠️ 5 项属同步面/基线漂移 · 1 项环境依赖（gem5）· 1 项流程缺口 |
| pytest（CI 跑的那套） | 262 passed | ✅ |
| pytest（`cpptlm/tests/`） | 64 passed / **2 failed** | ⚠️ **该套件不在任何 CI/脚本内** ⇒ 失败从未被发现 |
| TODO / FIXME / XXX / HACK（`include/`+`src/`） | **0** | ✅ |
| 注释掉的死代码块（≥3 行连续） | **0** | ✅ |
| 条件编译密度 | `src/` 仅 2 处 · `include/` 实质分叉 11 处 | ✅ |
| `-Wattributes` 忽略 | **3 处** `[[deprecated]]` 被 GCC 静默忽略 | 🔴 冻结面在**语言层零强制** |
| 注释掉 / 弱化的回归测试 | 4 个注释 TEST_CASE + 1 个 `REQUIRE(true)` 占位 + 9 个 SUCCEED-only 空壳 + 6 个环境型 SKIP | 🔴 回归保护失守 |
| 零测试覆盖的 `src/*.cc` | 3 个（`plugin_loader.cc` / `dynamic_loader.cc` / `hybrid_cache_wrapper.cc`） | ⚠️ |
| 最大函数 | `ModuleFactory::instantiateAll` **2706 行**（占所在文件 89%，为第 2 名的 6.9 倍） | ⚠️ 结构债集中点 |
| 零引用头文件 | 2 个（`dgpu_bundles_tlm.hh` / `pcie_acs_extended_cap.hh`） | ⚠️ |
| 未注册模块 | 1 个（`PcieAxiBridgeIP`，src=1 / test=0 ⇒ 不可实例化） | ⚠️ |
| `rddf doctor` | 14 CRITICAL / 22 WARNING | ⚠️ 11/14 为 objective 载体格式漂移 |
| `.rddf/commit-gate.json` | **未声明** | 🔴 本仓所有 commit 从未跑过验证命令 |

### 3 个波次（顺序即执行序）

| 波 | 主题 | 目标 | change |
|---|---|---|---|
| **W1** | 同步面回归 + 机器层强制 | 让闸恢复牙齿 · 让冻结面在语言层生效 | `cpptlm-doc-ref-and-gate-repair` · `cpptlm-deprecation-attribute-enforcement` |
| **W2** | 质量闸 + 测试债 + 覆盖率 | 警告入门禁 · 回归保护归位 · 补零覆盖 | `cpptlm-compiler-warning-gate` · `cpptlm-test-regression-restoration` · `cpptlm-src-coverage-gap` · `cpptlm-cep-spec-requirement-split` |
| **W3** | 基线治理 + 死代码 + 结构重构 | 基线数字归真 · 死代码裁决 · 拆最大函数 | `cpptlm-baseline-and-governance-sync` · `cpptlm-deadcode-and-naming-clarity` · `cpptlm-module-factory-decomposition` |

### 已知边界（本 phase 明确不做）

- ⛔ **不改任何已签批 ADR 正文**（`docs/adr/**` 归 architect）—— 本 phase 只在必要处**引用**它们。
- ⛔ **不改冻结面成员**（`include/abi/cpptlm_emulator.h` · `include/tlm_legacy/gpu/pcie_endpoint_tlm.h` 的 ABI 语义）。
  ⚠️ 例外：`[[deprecated]]` **属性的位置修正**不改变 ABI 语义（属性此前被编译器忽略 ⇒ 修正是**恢复**声明意图，
  非新增语义变更）—— 该项由 `cpptlm-deprecation-attribute-enforcement` 承载并单独裁决。
- ⛔ **不重构 `ModuleFactory::instantiateAll` 以外的超大函数**（`collective_plane_contract.hh` 的 392/365 行函数等）
  ⇒ 登记为 backlog（见 objective §11）。
- ⛔ **不引入 gem5 checkout 进 CI**（`cep_parity_trace_e2e` 的环境依赖项不通过引入依赖解决）。
