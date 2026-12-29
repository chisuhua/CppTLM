# P0 基线快照 · cpptlm-tlm-unit-stream-bundle-leaf

> 产物：AC-1「改动面冻结」判据的**基线**。builder 以本快照为参照核对「零 diff」。
> 生成时间（UTC）：2026-12-29T01:00:21+00:00
> ⛔ **取证纪律**：基线时仍为 *untracked* 的文件对 `git diff --name-only <base>` **恒不可见** ⇒ 
>   不得仅用裸 `git diff` 证明其零改动；本快照附 **sha256 内容清单**作内容级兜底
>   （依据：本仓 oracle / critic 2026-12-29 增量评审对 V26-1 取证口径的同类缺陷发现）。

## 1. 基线提交

- HEAD = `f42270a430c7d52c409c8ad17306b8e546470ab7`（`f42270a4`）
- 提交标题 = `docs(adr): ADR-X.26 增补选项 J 与 D26-8 协议族扩展缝边界`
- 分支 = `main`

## 2. 工作树基线（`git status --porcelain`）

```
M .rddf/state/.planner-handoff.json
 M .rddf/state/ledger.jsonl
 M .rddf/state/role-claims.json
 M .rddf/state/role.json
 D CLAUDE.md
?? openspec/changes/cpptlm-tlm-unit-stream-bundle-leaf/
```

- 基线时**未跟踪**文件数 = **1**
- 未跟踪清单：
  - `openspec/changes/cpptlm-tlm-unit-stream-bundle-leaf/`

## 3. AC-1 豁免面逐条基线态 + sha256

| 路径 | 基线态 | sha256 |
|---|---|---|
| `CLAUDE.md` | 已删除（基线时即为删除态） | `—` |
| `.rddf/state/` | 目录：23 个文件（其中 7 个已入 git ⇒ `git diff` 对其生效） | `—（目录级豁免）` |
| `.rddf/reviews/` | 目录：260 个文件（其中 260 个已入 git ⇒ `git diff` 对其生效） | `—（目录级豁免）` |
| `.rddf/improvements/` | 目录：141 个文件（其中 138 个已入 git ⇒ `git diff` 对其生效） | `—（目录级豁免）` |
| `docs/adr/README.md` | 已入 git（`git diff` 生效） | `ac5954c89053536d535c1f2df263ab88db19728115792405317f5477bfdd82ff` |
| `docs/architecture/README.md` | 已入 git（`git diff` 生效） | `00fe7ac7b0589450f53111a9bd7f863ba1c4857876c9c54332f16d410179029e` |
| `docs/adr/ADR-X.26-stream-bundle-leaf-layer.md` | 已入 git（`git diff` 生效） | `f66e8c8816fdfee932dab8083714eac6c21151cbe1a152dbe6dcb07b6d5fefd4` |
| `docs/architecture/21-stream-bundle-leaf-design.md` | 已入 git（`git diff` 生效） | `759bea45fe0109767289c4bb0d7c48b41a16b7e42dbf8f0b1052a5bcc3b7054c` |
| `.rddf/roadmap/` | 目录：3 个文件（其中 3 个已入 git ⇒ `git diff` 对其生效） | `—（目录级豁免）` |
| `openspec/changes/cpptlm-tlm-unit-stream-bundle-leaf/` | 目录（builder 产出，随 P1 增长；按路径豁免，不参与零 diff 判定） | `—（目录级豁免）` |

## 4. 可复算 recipe

```bash
cd /workspace/main/CppTLM
git rev-parse HEAD                      # 期望 f42270a4
git status --porcelain                   # 与 §2 逐行一致
# 内容级复算（不依赖 git 追踪状态）
sha256sum docs/adr/ADR-X.26-stream-bundle-leaf-layer.md \
          docs/architecture/21-stream-bundle-leaf-design.md
```

## 5. 判定用法

- builder 侧「零 diff」判定：§1 的 HEAD 作 `<base>`，用 `git diff --name-only <base>` + `git status --porcelain` 核对
  **允许新增/修改白名单**（AC-1 精确文件清单）与**豁免面**；
- 对**豁免面**中曾为 untracked 的文件，额外用 §3 的 sha256 复算比对内容；
- ⚠ 不得用裸 `git diff` 对 untracked 文件证明「零改动」（恒绿假象）。
