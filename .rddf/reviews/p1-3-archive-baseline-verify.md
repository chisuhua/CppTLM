# 验收报告 — P1-3 归档基线（`archive_verify_baseline` 47→64 + force-add 11）· 2026-12-15

> **不是 change**：P1-3 是 `.rddf/handoffs/2026-12-14-module-group-and-gates.md` §3 的待办项，无 openspec change、无 improvement AC 面
> **判据来源**：① handoff P1-3「完成判据：干净 worktree（`git worktree add /tmp/opencode/fresh HEAD`）上 `archive_verify_check` + `cep_registry_baseline_check` **双 rc=0**」② user 2026-12-15 裁决「① force-add 11 + 基线 → 64」（裁决全文见 `.rddf/improvement-approved.md`「裁决记录」）
> **实现 commit**：`0c544414`（builder：force-add + 基线文件）+ `f0c41e2a`（planner：§0.1 计数 87→98 / 42→43）
> **验收人**：`verifier` · **日期**：2026-12-15 · **已用轮次**：1 / 3

## 一、结论

**✅ 完成判据满足**（独立复验，非采信 builder 自证）。

## 二、逐条判定 + 证据

| 判据 | 命令（cwd = 干净 worktree） | 实测 |
|---|---|---|
| 干净 worktree 上 `archive_verify_check` rc=0 | `bash scripts/test/archive_verify_check.sh` | **rc=0** ·「扫面 **64** 份 · 基线 **64** · git 跟踪 **64**」· 三检 + provenance 一致性全绿 · **无「扫面 > 基线」告警**（这正是 P1-3 要消的那条） |
| 干净 worktree 上 `cep_registry_baseline_check` rc=0 | `python3 scripts/test/cep_registry_baseline_check.py` | **rc=0** ·「基线比对通过：5 项文档取值 == 实测」（含 `已入库归档=98` / `CEP 归档=43`） |
| force-add 真的让 CI 可校验（而非本地可见 / CI 不可见） | `git ls-files openspec/changes/archive \| … \| wc -l` vs `ls -d openspec/changes/archive/*/ \| wc -l` | 干净 checkout 上 **跟踪 98 == 磁盘 98**（主仓为 199，仅差异来自从未入库的旧目录）⇒ 11 个新目录已随 checkout 落地，闸能读到 |
| 基线口径修正正确 | 读 `scripts/test/archive_verify_baseline.txt` + 闸逻辑 `:165` | 文件值 **64**；告警条件是 `checked > baseline` ⇒ 若按 handoff 字面取 53，干净 checkout 上 `64 > 53` **仍告警** ⇒ 取 64 是唯一消警值 |

## 三、边界

- **不允许的取值已排除**：基线 = 199（主仓全量磁盘数）在干净 checkout 上会 `checked 64 < baseline 199` ⇒ fail-closed 判红。当前 64 = CI 可见数，两侧相等。
- **未覆盖面**：`§0.1`「CEP 归档 change 缺独立验收报告」与「`openspec validate --specs --strict`」等行不属本闸覆盖范围（闸输出已显式点名），本次亦未变更其取值口径（仅同步了闸实测引用串）。

## 四、已用轮次

1 / 3。本报告不触发重试。
