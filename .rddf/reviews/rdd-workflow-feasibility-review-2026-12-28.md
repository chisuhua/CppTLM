# rdd-workflow 设施可达性审查：3 份待批准 improvement 的迁移判定

- **审查对象**：`.rddf/improvements/cpptlm-commit-gate-declaration.md`（P1）·
  `.rddf/improvements/cpptlm-worktree-archive-sync.md`（P1）·
  `.rddf/improvements/cpptlm-arch-doc-proposal-adr-convergence.md`（P2）
- **审查问题**：三条能否改由 **rdd-workflow 的流程设施**达成 ⇒ 实施落在 rdd-workflow 仓而非 CppTLM 仓
- **审查日期**：2026-12-28
- **执行角色**：`general`（本会话未登记角色分区 ⇒ 门控按 general 执行；纯只读审查 + 写本报告）
- **证据基准**：rdd-workflow 安装于 `~/.agents/skills/rdd-workflow`（v4.0.0）；治理仓 `~/.config/opencode`

---

## §0 结论速览

| # | improvement | 通用机制在 rdd-workflow 的现状 | 通用缺口（⇒ 应在 rdd-workflow 实施） | 项目专属残留（⇒ 必须留在 CppTLM） | 判定 |
|---|---|---|---|---|---|
| 1 | `cpptlm-commit-gate-declaration` | **已有且已落地**：`rddf commit-gate init`（生成器 + doctor 四面检测）+ 治理仓 `known_failures`/`inspection` 基线机制（ADR D10，2026-11-28 归档） | 生成器候选表**无 C++/CMake/ctest 条目**；`render_declaration` 只输出 `verify_commands`（无 `timeout_ms`/`notes`/分层说明） | 选哪些命令进 `verify_commands`；6 条既存红闸的登记 | **可迁移，但草案已过时** —— 声明**已存在且生效**（commit `b38c5691`），草案 AC 与真实 schema 不符 ⇒ 建议**改写**而非新立项 |
| 2 | `cpptlm-worktree-archive-sync` | **部分相关但不同**：`fix-worktree-archive-artifact-integrity`（2026-11-30 归档）只同步**当前 change** 的 artifacts；doctor `gitignore_check` 只认 `openspec/` 与 `openspec/changes/` 两种整段排除 | (a) worktree **上下文缺失**（被 gitignore 的子树）无任何检出；(b) `gitignore_check` 对 `openspec/changes/archive/` 这类**子路径排除**失明；(c) 无「worktree ↔ main 上下文 parity」检查 | 方案 A（入库）/ B（同步）的**取舍**；`.gitignore` 改动；CEP 契约测试读归档件的判据语义 | **可迁移** —— 通用件（上下文 carry + parity 检出）放 rdd-workflow；CppTLM 只保留取舍与 `.gitignore` 改动 |
| 3 | `cpptlm-arch-doc-proposal-adr-convergence` | **通用设施存在但对本仓 100% 失明**：ADR 引用正则硬编码 `\bADR-(\d{4})\b`（`arch_quality_gate.py:49`、`adr_index_generator.py:155-191`、`arch_audit_check.py:127`）⇒ CppTLM 64 份系列命名 ADR **零命中** | ADR **命名空间 / 引用解析**须配置化（`ADR-NNNN` 之外支持 `ADR-<SERIES>-<NN>`）；引用闸扫描面须可配；grandfather 基线（只减不增）机制 | 载体三态（D2）、层 0 冻结面（D2a）、D4 三分支、379 处逐条处置、Hub 核实、`ADR-GOV-02` 政策本体 | **可迁移** —— 通用件（命名空间配置化 + 指针解析闸 + 基线）放 rdd-workflow；CppTLM 只留政策与批量修正 |

**总体判定**：3 条**全部可以**改由 rdd-workflow 的流程设施达成「机制侧」目标。
但**迁移不是 1:1 平移**——3 条里最重的一条（#3）的**通用件其实已经存在，只是对本仓失明**，
所以「实施在 rdd-workflow」的实际含义是「**修 rdd-workflow 的通用件使其支持本仓形态**」，而不是「从零在 rdd-workflow 新建」。

---

## §1 审查方法

1. 读三份 improvement 全文 + 其依赖（`ADR-GOV-02` 摘要、`ADR-commit-verification-gate` D3/D10）。
2. 盘点 rdd-workflow 侧**已实现**的对应设施（源码级）：`_lib/commit_gate_declaration.py`、
   `_lib/cli/commit_gate_cmd.py`、`skills/rdd-doctor/scripts/checks/{commit_gate_check,gitignore_check,arch_audit_check}.py`、
   `_lib/arch_quality_gate.py`、`_lib/adr_index_generator.py`、`skills/rdd-builder/scripts/phase2_execute.sh`。
3. 对 CppTLM 仓做**只读实测**（不写盘）：声明文件、`.gitignore` 行号、ADR 文件名分布、
   推导器返回值、已声明闸命令的实际 rc。
4. 判定口径：**通用件 = 换一个仓同样需要**；**项目专属件 = 只因本仓形态/政策而需要**。

---

## §2 逐条审查

### 2.1 `cpptlm-commit-gate-declaration`

#### 现状事实（实测）

| 事实 | 证据 |
|---|---|
| **声明已存在且已 tracked** | `.rddf/commit-gate.json` 存在（`git ls-files --error-unmatch` 命中）；引入 commit = `b38c5691 chore(gate): 声明本仓 commit-gate（最小版：2 条秒级闸）` |
| **已声明命令实测全绿** | `bash scripts/test/weak_assertion_gate_check.sh` ⇒ ✅ 通过；`bash scripts/test/docs_sync_check.sh --strict` ⇒ ✅ 通过 |
| 声明内容 | `verify_commands` = 2 条 argv + `timeout_ms: 300000` |

⇒ **improvement 的核心诉求（「本仓没有 commit-gate 声明 ⇒ 每次提交无机器级『已验证』前提」）已经消解。**
草案 `Why` 段写的「本仓 `.rddf/commit-gate.json` 不存在 ⇒ 4 次提交均在无验证状态下完成」
描述的是**声明前**的状态，现已不成立。

#### 草案与真实契约不符（必须修正）

草案 AC-1 写「`version==1`、`project_type`、`notes`（可选）」。
真实契约（治理仓 `lib/commit-gate.ts:1169-1184`）是：

```ts
interface CommitGateDeclaration {
  verify_commands: string[][]
  timeout_ms?: number
  known_failures?: KnownFailure[]   // ADR D10① —— 命中 ⇒ 该命令失败视为「已知」
  inspection?: InspectionSpec        // ADR D10② —— 含 known_failures 时必须存在
}
```

⇒ **无 `version`、无 `project_type`、无 `notes` 字段**。AC-1 按字面**不可达**。
（`notes`/分层理由若要留痕，只能落在仓内文档而非声明文件。）

#### rdd-workflow 侧已有设施

| 设施 | 位置 | 状态 |
|---|---|---|
| 声明生成器 | `rddf commit-gate init [--dry-run] [--force]` | 归档 2026-11-27（`add-commit-gate-declaration-bootstrap`） |
| 空壳声明判据（枚举） | `_lib/commit_gate_declaration.py:23` `SHELL_COMMANDS` | 同源单点 |
| doctor 四面检测 | `skills/rdd-doctor/scripts/checks/commit_gate_check.py` | 归档 2026-12-01（`fix-commit-gate-existing-vacuous-declarations`） |
| **已知失败基线**（对应草案「6 条既存红闸」诉求） | 治理仓 `known_failures` + `inspection`（ADR D10） | 归档 2026-11-28（`add-commit-gate-baseline-known-failures`） |

#### 通用缺口（⇒ 建议在 rdd-workflow 立项）

**G1-a：生成器候选表没有 C++/CMake/ctest 条目。**
`_lib/commit_gate_declaration.py:34-40` 的 `CANDIDATES` 只有 `pyproject.toml→pytest`、
`go.mod→go`、`Cargo.toml→cargo`。实测推导：

```
derive_verify_commands('/workspace/main/CppTLM')  →  [['python3', '-m', 'pytest']]
detect_unresolved_entries(...)                   →  ['./test.sh']
```

而**裸 `python3 -m pytest` 在本仓不可用**：实测 `python3 -m pytest --collect-only -q` 在 **120 s 内未完成**
（本仓真实 pytest 入口是 `python3 -m pytest cpptlm_config/tests/ cpptlm/tests/ test/python/ -q`）。
⇒ 若走通用生成器，会得到一条**会把门禁拖死**的声明。**候选表应补 cmake/ctest 形态**
（`CMakeLists.txt` + `ctest --test-dir <dir>`），并让「显式 argv 不可静态判定」的处理方式
与 `SCRIPT_ENTRY_EVIDENCE` 一致（拒绝猜测）。

**G1-b：生成器输出形态过窄。**
`render_declaration`（`:212-214`）只输出 `{"verify_commands": [...]}`，
不输出 `timeout_ms`，也无「分层/排除理由」的留痕位。
草案 AC-4 要求的「文档化分层/排除理由 ⛔ 不伪装绿门禁」在通用侧没有载体。

**G1-c：doctor 侧的 carrier 提取不覆盖 pytest/go/cargo/npm/bats 仓。**
`add-commit-gate-baseline-doctor-carrier` 已 **被拒**（前置件在治理仓侧缺失）。
⇒ 本仓若要用 `known_failures`，`inspection.carrier` 必须**手写**（仓内 tracked 脚本），
通用侧不会替它生成。

#### 项目专属残留（⇒ 留在 CppTLM）

1. **选哪些命令进 `verify_commands`**（快速子集 / 全量 / 分层）——本仓决策。
2. **6 条既存 CEP 基线红闸（99/100/110/149/167/197）的登记**——需要本仓的失败清单与
   `inspection.carrier` 脚本（通用机制已就位，数据是本仓的）。

#### 判定与建议动作

- **不建议按现草案立项**（AC-1 不可达；核心诉求已消解）。
- 建议动作 A（推荐）：**把本条改写为 rdd-workflow 侧 improvement**（如
  `add-commit-gate-cmake-ctest-candidate`），范围 = G1-a + G1-b；
  CppTLM 侧只留一条「轻量登记」任务（把 `ctest` / `pytest` 分层写进现有声明 + 可选登记 `known_failures`）。
- 建议动作 B：若用户认为「快子集已够」，本条**直接关闭**（声明已生效），把 G1-a/G1-b 记入 rdd-workflow backlog。

---

### 2.2 `cpptlm-worktree-archive-sync`

#### 现状事实（实测）

| 事实 | 证据 |
|---|---|
| `openspec/changes/archive/` **被 gitignore** | `.gitignore:64` = `openspec/changes/archive/`（上方 55-63 行是解释性注释） |
| 归档目录**部分入库** | `git ls-files openspec/changes/archive` = **610** 个 tracked 文件；磁盘 `ls openspec/changes/archive` = **231** 个目录 |
| 仍有目录整体被 ignore | `git status --ignored --short openspec/changes/archive` 列出具名目录（如 `2026-05-26-audit-legacy-modules/`） |
| ⇒ worktree 必然缺件 | `git worktree add` 从 HEAD 建 ⇒ ignored 子树不进 worktree；契约测试读归档件 ⇒ 假红 |

⇒ **改进稿的根因诊断成立**，实证充分。

#### rdd-workflow 侧已有设施（相邻但不同）

| 设施 | 覆盖范围 | 缺口 |
|---|---|---|
| `fix-worktree-archive-artifact-integrity`（2026-11-30 归档） | **当前 change** 的 artifacts（`openspec/changes/<name>` + `.rddf/plans/<name>.md`）从 worktree 同步回主仓（sha256 基线 + fail-closed） | **不覆盖**「历史归档树」等**被 gitignore 的上下文** |
| `phase2_execute.sh::_carry_artifacts`（`:174-185`） | 只 carry 上述 2 条路径 | 同上 |
| doctor `gitignore_check.py`（`:22-24`） | 正则 `^\s*openspec/\s*$` 与 `^\s*openspec/changes/?\s*$` | **不匹配 `openspec/changes/archive/`**（子路径排除）⇒ 本仓形态**失明** |
| `_p2_prereq_check`（`phase2_execute.sh:196+`） | 报「主仓有未提交 tracked 改动」「HEAD 领先基线」 | 用 `--untracked-files=no` ⇒ **故意不看 untracked/ignored** ⇒ 查不到上下文缺失 |

⚠ **附带发现**：CppTLM **没有 `.rddf/project.yaml`** ⇒ `_load_openspec_tracked` 返回 `None`
⇒ doctor 的 gitignore 面走 `tracked in (None, "true") and has_entry` 分支，
而 `has_entry` 因正则不匹配 `openspec/changes/archive/` 而为 `False`
⇒ **本仓的 ignore 形态既没被 doctor 判为「合法（方案 b）」也没被判为「反向不一致」**，
处于**两个分支之间的盲区**。

#### 通用缺口（⇒ 建议在 rdd-workflow 立项）

**G2-a：worktree「上下文缺失」无检出。**
通用形态是：*某棵被 gitignore 的树被仓内判据（测试/闸）读取 ⇒ worktree 必然假红*。
这与「哪个仓」无关——任何「ignored 子树 + worktree + 读该子树的测试」组合都会命中。
可通用的机制有两件：
1. **carry**：worktree 建立时，按**声明式清单**把「ignored 但被仓内判据依赖」的子树带过去
   （清单落在项目配置里，不是硬编码路径）；
2. **parity 检出**：worktree 建立后，比对 main ↔ worktree 在该清单上的文件集，缺失即报。

**G2-b：`gitignore_check` 的排除形态识别不完备。**
只认整段排除（`openspec/` / `openspec/changes/`），不认**子路径排除**（`openspec/changes/archive/`）。
⇒ 通用件应扩展为「`openspec/` 下的**任意**排除前缀」都能识别，并按前缀给出对应提示
（反向不一致 / 合法形态 / **上下文依赖风险**）。

#### 项目专属残留（⇒ 留在 CppTLM）

1. **方案 A（纳入 git 跟踪）vs 方案 B（同步）取舍** —— 本仓决策。
   ⚠ 需注意 A 与 `.gitignore:55-63` 的既有约定**直接冲突**：那段注释明确要求
   「⏸ 暂存归档」必须 `git add -f` 入库（不入库则引用断链），
   而 A 的动作就是「把 `openspec/changes/archive/` 整体入库」⇒ **A 实为把例外升格为常态**，
   需先改这段注释与其契约（属 D2a 层 0 类的文档契约变更）。
2. **`.gitignore` 改动** 与 **`ctest` 排除清单的权威来源**。
3. CEP 契约测试「读归档件作为判据」的**判据语义**（改进稿已列为 out of scope，正确）。

#### 判定与建议动作

- **可迁移**。通用件 = G2-a（carry + parity 检出）+ G2-b（ignore 形态识别）；
  建议在 rdd-workflow 立项一条 worktree 上下文一致性 improvement。
- CppTLM 侧保留 = 方案取舍 + `.gitignore`/注释改动 + 回归验证。
- ⚠ **改进稿 AC-3 的落点需改**：现写「写入 builder/worktree 流程文档（或以 git 跟踪本身消除该前置）」，
  但**流程文档在 rdd-workflow 仓**，不在 CppTLM ⇒ 若选 B，文档落点应指向 rdd-workflow 的
  `skills/rdd-builder/`，而非本仓文档。

---

### 2.3 `cpptlm-arch-doc-proposal-adr-convergence`

#### 现状事实（实测）

| 事实 | 证据 |
|---|---|
| CppTLM 有 **64** 份 ADR，**0** 份 `ADR-NNNN` 形态 | `ls docs/adr | wc -l` = 64；`ls docs/adr | grep -cE '^ADR-[0-9]{4}-'` = **0**；全是 `ADR-CEP-*` / `ADR-DGPU-*` / `ADR-X*` |
| rdd-workflow 的 ADR 引用正则**硬编码 4 位数字** | `arch_quality_gate.py:49` `_ADR_REF_RE = re.compile(r"\bADR-(\d{4})\b")`；`adr_index_generator.py:188-191` 同形；`arch_audit_check.py:127` `re.match(r"ADR-(\d{4})-", ...)` |
| ⇒ **`arch_alignment` 闸对本仓假绿** | `_discover_existing_adr_ids`（`:95`）与 `_extract_adr_refs_in_file`（`:111`）同用该正则 ⇒ existing = ∅、referenced = ∅ ⇒ `ghosts = ∅` ⇒ **「绿」是因为盲，不是因为引用可解析** |
| ⇒ **`arch_audit_check` 摘要误导** | 64 份 ADR 全部 `continue` ⇒ `adr_numbers` 为空 ⇒ 报 **`latest: ADR-0000, superseded: 0`** |
| ⇒ **本仓被迫自建 ADR 索引生成器 + 闸** | `scripts/docs/gen_adr_index.py`（marker `<!-- BEGIN ADR INDEX (generated) -->`，§7 抽取契约：9 项封闭状态词表）+ `scripts/test/docs_adr_index_check.sh`（含 4 变异 selftest） |
| rdd-workflow 侧索引生成器 marker 不同 | `adr_index_generator.py:150-152` = `<!-- ADR_INDEX_START -->` / `<!-- ADR_INDEX_END -->` |

⚠ **这是本条最重要的事实**：CppTLM 之所以要自建一整套 ADR 索引生成器 + 闸，
**不是因为本仓政策特殊，而是因为 rdd-workflow 的通用件把 ADR 命名空间写死成了 `ADR-NNNN`**。
这是**教科书级的「通用件该泛化、却在本仓 fork 了一份」**。

#### rdd-workflow 侧已有设施（相邻但不够）

| 设施 | 现状 | 距本条需求的差距 |
|---|---|---|
| `_lib/adr_index_generator.py::check_readme`（`:155-191`） | 已有「README 里每个 `ADR-NNNN` 引用必须存在」的**指针解析原型** + 索引块漂移检查 + 散文计数检查 | (a) 命名空间写死 4 位；(b) 扫描面**只限 ADR README 本身**；(c) 无 grandfather 基线 |
| `_lib/arch_quality_gate.py::_check_arch_alignment`（`:639-666`） | 「roadmap.md + `docs/architecture/*.md` 里的 ADR 引用必须解析」 | 扫描面只有 2 处；命名空间写死；无 grandfather；且对本仓**假绿** |
| `adr-index-auto-sync` / `auto-sync-adr-index`（均已归档） | ADR 索引自动同步 | 同上命名空间限制 |

#### 通用缺口（⇒ 建议在 rdd-workflow 立项）

**G3-a：ADR 命名空间 / 引用解析须配置化。**
通用件应支持「编号形态」可配（如 `ADR-NNNN` / `ADR-<SERIES>-<NN>` / 混合），
落点建议是既有 `adr_pattern` 的同层配置（`.arch-handoff.json` 已有 `adr_pattern` 字段；
`adr_catalog.py::_resolve_adr_pattern_for_caller` 已有「按调用方解析 pattern」的先例）。
⚠ 一旦这条落地，CppTLM 的 `scripts/docs/gen_adr_index.py` + `scripts/test/docs_adr_index_check.sh`
**可整条退役**，改用通用生成器 ⇒ 这正是「实施在 rdd-workflow」的净收益。

**G3-b：指针解析闸的扫描面须可配 + 须支持 grandfather 基线（只减不增）。**
通用件形态：扫描面 = 声明式 globs + 排除类（历史快照 / 冻结面）；
输出 = 未解析引用清单；基线文件 = 「允许存在的既有命中」集合，只减不增。
⚠ rdd-workflow 侧**已有同形机制可复用**：`arch_quality_gate.py:460-497` 的
「pre-existing findings live in a committed per-file × per-signal」基线范式
（并明确禁止「把全部发现算作 pre-existing」的自欺做法）⇒ 新闸应沿用该范式，而非另造。

**G3-c：`arch_audit_check` 的 ADR 编号提取须与命名空间解耦。**
现状 `ADR-(\d{4})-` ⇒ 对本仓报 `latest: ADR-0000`。通用件修复后本仓摘要才有效。

#### 项目专属残留（⇒ 留在 CppTLM，**这是本条 90% 的工作量**）

1. **政策本体**：`ADR-GOV-02`（D2 载体三态 / D2a 层 0 / D3 不复活 / D4 三分支 / D5 / D6 / D7a）。
   ⚠ 这是 CppTLM 的**已签发 ADR**，**不可由 rdd-workflow 承担**。
2. **379 处活载体的逐条处置**（`docs/architecture/**` 109 · 现役 ADR 正文 84 · `openspec/specs/**` 39 ·
   代码注释 37 · improvement 27 · 台账 25 · `AGENTS.md`/`docs/pcie/**`/`docs/REPO-MAP.md` 24 ·
   脚本/测试 23 · 调研 1）—— **改指 / `needs_hub_verification` / `no_source` 三分支逐条判定**。
3. **冻结面授权链**：`docs/architecture/07`（D2a 层 0）、冻结头注释（零 diff 守卫覆盖）。
4. **Hub 侧核实**：`ADR-088 §D5` 的 23 个函数（`remote_backed`）——需有 Hub 读权限的会话。
5. **D7a OpenSpec 联动**：Requirement 标题改名走 `RENAMED` delta + `openspec validate --strict`。

#### 判定与建议动作

- **可迁移，但迁移比例最低**（通用件只解决「闸怎么写」，不解决「改哪 379 处」）。
- 建议动作：
  1. 在 rdd-workflow 立项 **G3-a + G3-b + G3-c** 一条 improvement（ADR 命名空间配置化 + 指针解析闸 + 基线）；
  2. CppTLM 侧保留本条，但**收窄范围**：从「处置 379 处」改为
     「① 落配置（命名空间 + 扫描面 + 排除类）② 退役自建生成器/闸 ③ 处置 379 处」；
  3. ⛔ 注意依赖顺序：G3 落地前，CppTLM 自建的 `gen_adr_index.py` **不能删**
     （`docs_adr_index_check.sh` 是现役闸，删了会失守）⇒ 退役动作必须**排在 G3 之后**。

---

## §3 跨条目的通用缺口汇总（⇒ 建议在 rdd-workflow 立项 3 条）

| 提案（建议名） | 内容 | 覆盖 |
|---|---|---|
| **R1** `add-commit-gate-cmake-ctest-candidate` | `CANDIDATES` 补 cmake/ctest 形态；`render_declaration` 支持 `timeout_ms` + 分层留痕位；doctor carrier 提取面补 pytest/go/cargo/npm/bats（**注**：`add-commit-gate-baseline-doctor-carrier` 已因「前置件在治理仓侧缺失」被拒 ⇒ R1 需与治理仓侧解耦，只做生成器侧） | 改进 1 |
| **R2** `add-worktree-context-parity-check` | 声明式「ignored 但被仓内判据依赖」的子树清单；worktree 建立时 carry + parity 检出（缺失即报，fail-closed 语义与既有 archive 同步一致）；`gitignore_check` 扩展到 `openspec/` 下**任意**排除前缀 | 改进 2 |
| **R3** `make-adr-namespace-and-pointer-gate-configurable` | ADR 编号形态配置化（`arch_handoff` 同层）；`arch_alignment` / `arch_audit_check` / `adr_index_generator` 三处共用同一解析器；指针解析闸扫描面可配 + grandfather 基线（沿用 `arch_quality_gate` 既有基线范式） | 改进 3 |

⚠ **R3 是三条里价值最高的**：它同时消除 CppTLM 的自建生成器 + 自建闸，
并修掉 rdd-workflow 侧两个**对系列命名仓假绿/误导**的既有缺陷。

---

## §4 CppTLM 侧保留的工作（改造后的建议范围）

| 改进 | 改造后的 CppTLM 侧范围 | 依赖 |
|---|---|---|
| 1 | 声明**已存在且生效** ⇒ 只做「可选加强」：把 `ctest` / `pytest` 分层写进 `verify_commands`；如需豁免 6 条红闸则手写 `inspection.carrier` + `known_failures` | R1（可选） |
| 2 | 方案 A/B 取舍 + `.gitignore:55-64` 注释与契约改动 + 回归验证（CEP 契约 3 条样本） | R2（若选 B） |
| 3 | ① 落配置（命名空间 / 扫描面 / 排除类 / 基线文件）② G3 落地后**退役** `scripts/docs/gen_adr_index.py` + `scripts/test/docs_adr_index_check.sh` ③ 379 处逐条处置 ④ Hub 核实 ⑤ D7a delta | R3（② 的前置） |

---

## §5 建议的立项路由

```
rdd-workflow 仓（机制侧）
  ├── R1 add-commit-gate-cmake-ctest-candidate              ← 改进 1 的通用件
  ├── R2 add-worktree-context-parity-check                  ← 改进 2 的通用件
  └── R3 make-adr-namespace-and-pointer-gate-configurable    ← 改进 3 的通用件（价值最高）

CppTLM 仓（应用侧）
  ├── 改进 1：降级为「可选加强」或直接关闭（声明已生效）
  ├── 改进 2：保留（取舍 + .gitignore 改动），通用件依赖 R2
  └── 改进 3：保留但收窄（配置 + 退役自建闸 + 379 处处置），退役动作依赖 R3
```

---

## §6 本审查的覆盖边界与未覆盖项（诚实声明）

1. **未实跑** `ctest` 全量回归与 worktree 创建/复现实验（改动面为 0，只读审查）；
   改进 2 的「102 个缺失目录」沿用改进稿的实测数字，本审查独立复核的是
   「tracked 610 文件 / 磁盘 231 目录 / 仍有名单目录被 ignore」这一**成因结构**。
2. **未评估** rdd-workflow 侧改动的**治理成本**（ADR 门槛、oracle→critic 双审、跨仓协议）——
   R1/R2/R3 落在 rdd-workflow 仓 ⇒ 走该仓自己的流程，本审查不代其评估。
3. **未验证** rdd-workflow 的 `adr_index_generator` 能否完整复刻 CppTLM `docs/adr/README.md`
   的**多系列分表 + §7 抽取契约（9 项封闭状态词表 + 取最后一个命中）**。
   ⇒ **R3 的工作量下界取决于此**：若通用件只能覆盖「单表 + 简单状态抽取」，
   则 CppTLM 的 `gen_adr_index.py` 不能整条退役，只能退化为「通用件提供指针解析、
   本仓保留索引生成」的两件套。**该点必须在 R3 立项前实测**（建议用 CppTLM 的 64 份 ADR 做样本回放）。
4. **未审查**改进稿自身的 AC 可机判性（除已指出的 AC-1 字段不符外）。
   改进 2 的 AC-2「对既有 `cep_freeze_check` / archive 相关闸无回归」与
   改进 3 的 AC-7/AC-8 均依赖**具体命令输出**，本审查未逐条跑。
5. **本报告不含任何 pass/fail 判定**（角色边界：`general` 只做只读审查，不代验收）。

---

## §7 裁决与落地记录（2026-12-28）

**用户裁决**：(a) 改进 1 改写成 rdd-workflow 的 R1；(b) R1 / R2 / R3 三条 rdd-workflow improvement 现在就立。

### §7.1 已落地（rdd-workflow 仓 · `/workspace/main/rdd-workflow`）

| # | 落点 | delta | 状态 |
|---|---|---|---|
| R1 | `.rddf/improvements/add-commit-gate-cmake-ctest-candidate.md` | `modified commit-gate-declaration-bootstrap`（4 requirement） | 📋 待批准 · 待 planner metis 审查 |
| R2 | `.rddf/improvements/add-worktree-context-parity-check.md` | `added worktree-context-parity`（4 requirement） | 📋 待批准 · 待 planner metis 审查 |
| R3 | `.rddf/improvements/make-adr-namespace-and-pointer-gate-configurable.md` | `added adr-pointer-resolution`（4 requirement） | 📋 待批准 · 待 planner metis 审查 |

- 三条均已注册进 `.rddf/improvement-suggestions.md`（提案池 · 状态「待审」）。
- 三条均通过 `skills/rdd-workflow-brainstorm/scripts/pre_create_brainstorm_check.sh`（7 段 + frontmatter + ≥3 checkbox + 主题匹配）。
- 三条的 `**语义要求**` 载体经 `_lib/delta_carrier.py` 解析：12 requirement / 0 problem。
- 三条均通过 `rddf doctor` 的 `improvement-frontmatter-consistency` / `improvement-delta-carrier` / `improvement-status` 面（doctor 输出无相关 finding）。
- 归口：`主题 = 多方对称与回归` · `阶段 = phase-4` · `roadmap_ref.project_id = 多方对称与回归`。
- ⚠ **未 commit**：该仓工作区有**另一会话**的暂存改动（`fix-rddf-session-phase-lifecycle-consistency` 的 4 项）⇒ 本次新增 4 个文件**保持未暂存/未跟踪**，不与他方混提。

### §7.2 已落地（CppTLM 仓 · 本仓）

| 文件 | 改动 |
|---|---|
| `.rddf/improvements/cpptlm-commit-gate-declaration.md` | 状态改为「🔀 已转出机制侧」+ 新增「转出说明」段 + **AC-1 按真实 schema 校正**（作废 `version==1`/`project_type`/`notes`）+ 新增「§残留」3 项 + AC-3 标注失效条件 + AC-5 取证注意 |
| `.rddf/improvements/cpptlm-worktree-archive-sync.md` | 新增「机制侧转出说明」段（含方案 A 与 `.gitignore:55-63` 既有约定的冲突提示 + AC-3 落点改指 rdd-workflow 仓） |
| `.rddf/improvements/cpptlm-arch-doc-proposal-adr-convergence.md` | 新增「机制侧转出说明」段（含成因一句话 + 本仓侧保留范围 4 项 + 「退役自建闸必须排在通用件落地之后」的顺序约束 + 政策本体留在本仓的声明） |
| `.rddf/improvement-suggestions.md` | 三行「来源」列各追加裁决指针 |

⛔ **未做**：本仓侧三项残留（声明粒度 / 6 条红闸登记 / build 并发 argv 形态）与改进 2、3 的**实际实施**均未启动 ——
它们需要用户先裁决取舍点（见 §2.1 §2.2 §2.3 的「待裁决」段）。

### §7.3 下一步（在 rdd-workflow 仓执行）

```bash
cd /workspace/main/rdd-workflow
rddf planner attach add-commit-gate-cmake-ctest-candidate --project-id "多方对称与回归" --phase phase-4
rddf planner attach add-worktree-context-parity-check   --project-id "多方对称与回归" --phase phase-4
rddf planner attach make-adr-namespace-and-pointer-gate-configurable --project-id "多方对称与回归" --phase phase-4
# 之后走 rdd-planner（该阶段负责 metis 1 轮 + 批准 + 落 openspec change proposal）
```

⚠ **metis 未在本轮执行**：rdd-workflow 的流程把 metis 固定在 **planner 阶段**（`rdd-planner`），
故三稿的「状态」写「待 planner metis 审查」而**不**预写 `## metis 结论` 段（预写会伪造「已审」载体）。
