# 本仓 commit-gate 声明：分层口径与排除理由

> **本文件是 `.rddf/commit-gate.json` 的配套说明面**（改进 `cpptlm-commit-gate-declaration` 的 AC-4
> 「文档化『分层/排除』理由 ⛔ 不伪装绿门禁」）。
> ⚠ 声明文件**没有** `notes` / `version` / `project_type` 字段 ——
> 治理仓 `lib/commit-gate.ts` 的 `CommitGateDeclaration` 只有
> `verify_commands` / `timeout_ms?` / `known_failures?` / `inspection?` ⇒
> **留痕只能落在文档侧**（本文件）。

## ① 当前声明

```json
{
  "verify_commands": [
    ["bash", "scripts/test/weak_assertion_gate_check.sh"],
    ["bash", "scripts/test/docs_sync_check.sh", "--strict"]
  ],
  "timeout_ms": 300000
}
```

两条均为**秒级**闸（实测：`weak_assertion_gate_check.sh` ≈ 1 s · `docs_sync_check.sh --strict` ≈ 10 s）。

## ② 分层策略（commit 前 = 快子集；归档前 / CI = 全量）

| 层 | 触发时机 | 内容 | 理由 |
|---|---|---|---|
| **L1 · commit 门禁** | 每次 `git commit`（工具层自动） | 上面 2 条秒级闸 | commit 门禁在**每次提交**上跑 ⇒ 单条耗时必须 < 30 s，否则违反「不拖慢迭代」；全量 Catch2（2851 case）远超该预算 |
| **L2 · 归档前 / CI** | change 归档门 + CI | 全量 `ctest` + Python 全量 + PTX-EMU 回归 | 这是「无新增失败」的**判定面**（改进 `cpptlm-worktree-archive-sync` 的 AC-8 口径） |

⇒ **本仓的 commit 门禁是 L1，不是全量验证面**。⛔ 不得把「commit 通过」表述为「全量回归通过」。

## ③ 为什么 `ctest` / `python3 -m pytest` **不**进 L1

1. **成本**：全量 Catch2 回归单次数分钟（`ctest --test-dir build`）⇒ 每次提交都跑 ⇒ 迭代速度不可接受。
2. **既存红闸**：本仓存在 **6 条既存 CEP 基线红闸**（Catch2 用例 id 99/100/110/149/167/197，
   登记于 backlog `obj-cpptlm-health-remediation` §11）。
   ⛔ **把含已知红的命令写进门禁 = 门禁恒红 ⇒ 开发者学会无脑绕过 ⇒ 门禁失效**
   （这正是治理仓 ADR D3「未声明 ⇒ 放行」想避免的反模式）。
   ⛔ **不得把已知红闸伪装成绿门禁**（例如用 `-E` 排除它们却不登记）。
3. **治理仓已有的正解**：`known_failures` + `inspection`（治理仓 ADR-commit-verification-gate **D10**）
   提供了「登记已知失败 ⇒ 命中即放行」的机器机制。
   ⚠ **但该机制当前不可用于本仓**：`inspection.carrier` 必须是一个**仓内 git-tracked**、
   且**能复现该已知失败**的载体脚本 —— 本仓尚无此载体 ⇒ 强行声明会触发 D10② 的
   「known_failures 字段整体失效 ⇒ 退回 D2① 硬门」⇒ **声明反而更严**。
   ⇒ 正确路径 = **先清红**（或先写载体），再考虑把 `ctest` 纳入 L1。**本仓当前不做**。

## ④ `build` 并发参数的 argv 表达（裁决）

`cmake --build build -j"$($HOME/.config/opencode/scripts/build-budget.sh)"` **含 shell 展开**
⇒ ⛔ 不可直接写进 `verify_commands`（该字段要求**显式 argv 数组**）。

**裁决**：若将来把构建纳入门禁，用**仓内包装脚本**（如 `scripts/build/gate_build.sh`），
argv 写成 `["bash", "scripts/build/gate_build.sh"]` ⇒ 显式 argv ✓ + 并发度随预算变化 ✓。
⛔ **不用固定 `-j2`** —— 固定值会在多会话并发时压垮机器（治理仓 `ADR-build-concurrency-budget`）。

## ⑤ 变更本声明的流程

1. 改 `.rddf/commit-gate.json`；
2. **实测每条命令 rc=0**（在 clean build 基线下）；
3. 若涉及 `ctest` / `pytest` ⇒ 先确认 §③ 的三条（成本 / 红闸 / carrier）；
4. **同步本文件**（分层表 + 排除理由）；
5. `git add .rddf/commit-gate.json`（**必须 git-tracked** —— 否则 worktree 内无门禁，治理仓 ADR D3）。

## ⑥ AC-5 红 / 绿证据（2026-12-28 实测）

门禁的拒绝行为是**工具层**（`plugins/commit-gate.ts`）的 ⇒ 取证在 **scratch 仓**进行（真仓零污染）：

| 侧 | 声明 | 结果 |
|---|---|---|
| **红**（不满足前置） | `[["bash","-c","exit 1"]]` | `commit-gate: 验证命令失败 ⇒ 拒绝提交：$ bash -c exit 1` ⇒ **拒绝** ✅ |
| **绿**（满足前置） | `[["bash","-c","exit 0"]]` | commit 成功（`[master (root-commit) 3ff3f9f]`）⇒ **放行** ✅ |

⚠ 取证仓为一次性 scratch（`git init` + 声明 + 一个探针文件）⇒ **不涉及本仓任何工件**。

## ⑦ 引用

- 治理仓 `lib/commit-gate.ts`（`CommitGateDeclaration` schema · D3 三判据 · D10 baseline）——
  本仓**无正文**（跨仓）⇒ 细目须经治理仓核实。
- 本仓 backlog `cpptlm-commit-gate-declaration`（本文件的产出面）·
  本仓 backlog `obj-cpptlm-health-remediation` §11（6 条既存红闸的登记处）。
- 机制侧的通用缺口已转出 rdd-workflow improvement `add-commit-gate-cmake-ctest-candidate`
  （生成器覆盖 CMake/ctest 形态 + 输出字段与 schema 钉死）。
