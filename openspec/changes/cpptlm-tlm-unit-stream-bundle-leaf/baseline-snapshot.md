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

---

## 修订附录（2026-12-29 · AC-1 白名单扩项，用户选 A）

> 原 P0 快照（§1~§5）保持不变；本附录只追加扩项记录，不覆盖任何原 sha256。

- **白名单 +1 既有文件**：`include/utils/var_resolver.hh`（仅 `VarResolver::resolveAll` object 分支初始化为 `nlohmann::json::object()` 的 1 行）。理由：AC-4 要求 JSON `params:{}` 成功且 `params:null` 抛，而既有空 object 塌缩使两条路径在 `on_config_loaded` 不可区分（根因 `include/utils/var_resolver.hh:22` + `src/core/module_factory.cc:311`）。依据：2026-12-29 oracle + metis 咨询与用户裁决「选 A」。
- **受控治理同步 diff**（相对 P0 基线 `f42270a4` 的预期 diff，非越权）：
  - `docs/adr/ADR-X.26-stream-bundle-leaf-layer.md`：仅追加 `## Status Update` 段，V26-1~V26-15 原文行不动（V26-15 区段 sha256 仍可复现）。
  - `.rddf/improvements/cpptlm-tlm-unit-stream-bundle-leaf.md` 与 `openspec/changes/cpptlm-tlm-unit-stream-bundle-leaf/proposal.md`：仅同步 AC-1 白名单。
  - `openspec/changes/cpptlm-tlm-unit-stream-bundle-leaf/design.md` §11 与 `baseline-snapshot.md`：同步白名单与追加本附录。
  - 测试断言并入既有白名单文件 `test/test_stream_bundle_mem_mapped.cc`（不改 `test/test_var_resolver.cc`）。
- **内容哈希（修订后）**：
  | 路径 | 修订后 sha256 |
  |---|---|
  | `docs/adr/ADR-X.26-stream-bundle-leaf-layer.md` | `f40f414a3d8e6e0f20fb91326c56fefff8a278e0abd208b0a5001807f97a9e76` |
  | `docs/architecture/21-stream-bundle-leaf-design.md` | `759bea45fe0109767289c4bb0d7c48b41a16b7e42dbf8f0b1052a5bcc3b7054c`（未变） |
  | `docs/adr/README.md` | `ac5954c89053536d535c1f2df263ab88db19728115792405317f5477bfdd82ff`（未变） |
  | `docs/architecture/README.md` | `00fe7ac7b0589450f53111a9bd7f863ba1c4857876c9c54332f16d410179029e`（未变） |
- **回归口径**：`include/utils/var_resolver.hh` 为 header-only，由 `module_factory.cc` 编入 `cpptlm_core`；修复后需默认 OFF 全量 `ctest`（AC-9a）与 ON 差分回归复核。
