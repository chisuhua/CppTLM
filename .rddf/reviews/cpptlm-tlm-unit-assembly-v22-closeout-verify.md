# 验收报告 — `cpptlm-tlm-unit-assembly-v22-closeout`（回溯补建 · 2026-12-14）

> **change**：`openspec/changes/archive/2026-12-10-cpptlm-tlm-unit-assembly-v22-closeout/`（2026-12-10 归档 · delta 已合并进 `openspec/specs/tlm-unit-assembly-surface/spec.md`）
> **形态**：**回溯补建**（`archive_verify_check.sh` 报「归档 change 缺独立验收报告」⇒ 本报告按归档件与当前仓态重新取证，⛔ 不重写历史结论）
> **验收人**：builder（角色内建验收面）· **日期**：2026-12-14 · **已用轮次**：1

## 〇、判据来源

- **AC-1 ~ AC-7** = `openspec/changes/archive/2026-12-10-cpptlm-tlm-unit-assembly-v22-closeout/proposal.md` 的 `## Acceptance` 段（逐条原文标题见下表）。
- 决策依据 = `ADR-X.22`（D3b / V22-7 / V22-14 / V22-15）；审批与交接 = 同目录 `design.md` + `.rddf/reviews/cpptlm-tlm-unit-assembly-v22-closeout-handoff.md`。

## 一、结论

| 项 | 结果 |
|---|---|
| AC 判定 | **7 / 7 ✅**（**回溯取证**：以归档件 + 当前仓态的可复算命令为准） |
| 实现链 | 实现 `bcbe13a4` → 归档合并 `7d35b8b8`（见台账 `obj-tlm-unit-assembly.md` 的 sprint-review 行） |
| 冻结面 | 本 change 零冻结面变更（`ADR-DGPU-08` §2.4 的 4 头 + `INV-CEP-07-IC5` 的 `pcie_endpoint_ip.hh`） |

## 二、逐条判定（每条含工具证据）

| AC | 判据（原文要点） | 取证命令 | 实测 | 判定 |
|---|---|---|---|---|
| **AC-1** | pre-archive delta spec（决定性） | `ls openspec/changes/archive/2026-12-10-cpptlm-tlm-unit-assembly-v22-closeout/specs/*/` | 1 份 `spec.md`（`tlm-unit-assembly-surface`） | ✅ |
| **AC-2** | post-archive：main spec 合并 | `grep -n '钩子失败' openspec/specs/tlm-unit-assembly-surface/spec.md` | `:45`「钩子失败 SHALL 由装配后阶段 `try/catch` 捕获 ⇒ `instantiateAll` 返回 false + stderr 含壳实例名与组…」+ `:51`「Scenario: 钩子失败转装配失败并撤销注册」 | ✅ |
| **AC-3** | V22-7 · 存活期 registry 撤销 | `grep -n '\[v22-7\]' test/test_tlm_unit_json_assembly.cc` + `./build/bin/cpptlm_tests "[json-assembly]"` | `:444` 用例存在；同标签 **55 例 / 272 assertions 全绿** | ✅ |
| **AC-4** | V22-14 正向 · ≥2 层 · `source=shell-hook` | `grep -n 'V22-14' test/test_tlm_unit_json_assembly.cc` | `:739-740`「V22-14: 正向冲突（壳钩子先绑 → 外层再引用同一端口）⇒ 硬错误 + source=shell-hook」`[bind-source]` | ✅ |
| **AC-5** | 零回归 + 计数下限（`≥28`） | `./build/bin/cpptlm_tests "[json-assembly]"` | **55 例**（≥28 下限满足；增量来自后续 change 的同标签用例）· 0 失败 | ✅ |
| **AC-6** | `## 事后澄清` 块 | `grep -n '## 事后澄清' .rddf/improvements/cpptlm-tlm-unit-json-assembly.md` | `:153`「## 事后澄清（2026-12-10，post-archive amendment）」 | ✅ |
| **AC-7** | 交接包（DoD） | `ls .rddf/reviews/cpptlm-tlm-unit-assembly-v22-closeout-handoff.md` | 存在（含 V22-7 / 10 / 14 / 18 / 21 → 证据命令映射） | ✅ |

## 三、遗留清扫

- 本报告为**回溯补建**：⛔ 未新增 `.disabled`、⛔ 未留 `TODO`、⛔ 无被 skip 的用例。
- ⚠️ **诚实边界**：AC-1 / AC-2 是**归档动作本身**的判据，回溯期只能证明「结果态成立」（delta 在归档件内 + 已合并进 main spec），**不能**重放归档当刻的中间态。
- 未闭合：无。

## 四、已用轮次

1 / 3（`RDDF_VERIFIER_MAX_LOOPS` 口径）。本报告不触发重试。
