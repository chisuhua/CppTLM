# Design: cpptlm-tlm-unit-doc-guide-agents-sync

## 1. 目的、依据与边界

收敛 TlmUnit 审计残余 B6~B10 + D2：`docs/guide/TLM_UNIT_DEVELOPER_GUIDE.md` 过期说明（do_reset / cleanupRoot* helper）、`TLM_UNIT_EXAMPLES.md` / `docs/guide/README.md` 用例计数、`include/core/AGENTS.md` / `src/core/AGENTS.md` 域说明、`docs/ONBOARDING.md` 补 TlmUnit 入口、`tlm_unit_packet_shell.hh:68-69` 注释指针，以及 3 个 TlmUnit 测试文件 format 债。

- 需求真源：`.rddf/improvements/cpptlm-tlm-unit-doc-guide-agents-sync.md`（5 段 + AC-1~AC-6；metis 1 轮已回填）。
- 跟踪：`objective-tlm-unit-audit-closeout`（`.rddf/roadmap/objectives/obj-tlm-unit-audit-closeout.md` §5 row 3）。
- 先例：C4 `cpptlm-tlm-unit-spec-doc-hygiene` I10（TlmUnit format 债独立 format-only commit；判据只看 TlmUnit 范围）。
- 语义定位：**文档 / 注释 / 格式**，无 capability 语义变更（`.openspec.yaml::skip_specs: true`）。

**变更面**：

| 类型 | 路径 | 说明 |
|---|---|---|
| change 载体 | `openspec/changes/cpptlm-tlm-unit-doc-guide-agents-sync/{proposal.md,design.md,tasks.md,.openspec.yaml}` | P0/P1 生成/撰写 |
| 文档 | `docs/guide/TLM_UNIT_DEVELOPER_GUIDE.md`（B6 + B6附） | `:258` do_reset 描述 · §3.1 两行 helper · §3.2 交叉引用 · §1.2 `:92` unitName fallback 语义 |
| 文档 | `docs/guide/TLM_UNIT_EXAMPLES.md`（B7） · `docs/guide/README.md`（B7） | 用例计数（带取数命令与日期）· RESET-04 族说明 |
| 文档 | `include/core/AGENTS.md`（B8） · `src/core/AGENTS.md`（B8） | 域说明文件数/行数带命令口径 · 关键文件表不穷举 · Step 编号/规模描述 |
| 文档 | `docs/ONBOARDING.md`（B9） | 头部快照声明 · §2 领域数 8→9 · 新增 `### 2.9 TlmUnit 事务单元（2026-12 起主线）` |
| 注释 | `include/core/tlm_unit_packet_shell.hh:68-69`（B10） | `payload_type` 校验指针 `tlm_unit_packet_port.hh` → `tlm_unit_codec.hh` |
| 格式 | `test/test_tlm_unit_{consistency,port_helper,poc_verification}.cc`（D2） | 独立 format-only commit（`clang-format -style=file -i` 逐文件） |

**Out of Scope（⛔ 不碰）**：`docs/adr/**`、`docs/architecture/**`、`docs/designs/**`（architect 写集）· `openspec/specs/**` · 生产代码逻辑（`tlm_unit_packet_shell.hh` 仅注释）· 整仓其它非 TlmUnit format 债 · 刷新 ONBOARDING 其余章节 / 不重跑 `/understand-onboard` · `scripts/test/*` 闸脚本 · 冻结面 4 头 / 23 ABI / `TxnBlock` 8 字段 / codec 身份语义 / `--list-types` 65 · CL-2 文件面。

---

## 2. B6 + B6附：`docs/guide/TLM_UNIT_DEVELOPER_GUIDE.md`

### 2.1 `do_reset` 行（`:258`）

现状：「基类 `TlmUnit::do_reset` 只做 `clearLocalTxns()`。」→ 与实现不符（`include/core/tlm_unit.hh:257-272`：先 `PortManager::forEachMirroredPort` 排空镜像 Packet 端口入向队列，再 `clearLocalTxns()`）。

改为：「基类 `TlmUnit::do_reset` 经 `PortManager::forEachMirroredPort` 排空镜像 Packet 端口入向队列，再 `clearLocalTxns()`。」（保留「覆写时必须保全排空契约…」劝告句）。

### 2.2 §3.1 表格新增两行（+ §3.2 交叉引用）

| helper | 作用 |
|---|---|
| `cleanupRootSubtree(root_handle)` | 枚举 `get_children` 清理全局子树（子条目 + 根） |
| `cleanupRootLocalTxns()` | 清理本地表 active 条目对应的全局子树 + 清本地表；**仅根所有者（角色 2）调用**（`tlm_unit.hh:209`） |

§3.2 末尾加一句：两者关系 = 按 handle vs 全表；参考模块用例见 `examples/tlm_unit_modules/tlm_unit_typical_modules.hh:411,445`。

### 2.3 B6 附（CL-2 口径同步一行）— §1.2 `:92`

canonical 双向行（直接构造形式）补一句：「`unitName` 参数仅在 `owner == nullptr` 时作 fallback；`owner` 非空时端口层错误名动态取 owner 的装配路径（`getStableId()`）」。

---

## 3. B7：用例计数（`TTLM_UNIT_EXAMPLES.md` / `docs/guide/README.md`）

实施时以实跑为准：`grep -c '^TEST_CASE' test/test_tlm_unit_typical_modules.cc` = **20**（9 端到端场景 `S1~S9` + 5 模块级逐字段判别用例（§4）+ 6 个 `RESET-04*` 族用例）。

- `TLM_UNIT_EXAMPLES.md:7`「14 个用例」→「20 个用例（9 端到端场景 + 5 模块级逐字段判别用例 + 6 个 `RESET-04` 族用例；取数 `grep -c '^TEST_CASE' test/test_tlm_unit_typical_modules.cc` @2026-12-23）」；
- `TLM_UNIT_EXAMPLES.md:187` 文件索引行同步（9 端到端 + 5 判别 + 6 RESET 族 / 共 20）；
- §4 末尾（或 §7 文件索引）补一行 `RESET-04*` 族归属说明（解除「无章节可挂」矛盾）；
- `docs/guide/README.md:20` 的 `TLM_UNIT_EXAMPLES.md` 描述同步为同一口径（保留「5 个逐字段判别用例」并补总用例数/RESET 族）。

---

## 4. B8：子目录 AGENTS 域说明

- `include/core/AGENTS.md:3`：`（23 文件）` → 事实口径：顶层 `*.hh` 41 个（**不含 `ext/`**），取数 `ls include/core/*.hh | wc -l` @2026-12-23；并注明「下表为关键文件（非穷举）」。
- `src/core/AGENTS.md`：
  - 头部「3 文件，745 行」→ `12 个 .cc / wc -l src/core/*.cc = 4663 行`（带取数命令 @2026-12-23）；
  - 文件表**不逐个穷举精确行数**（子目录 AGENTS 模板「分组列关键文件，⛔ 不逐个罗列全部文件」+ ≤10 KiB 守门）⇒ 关键 `.cc` 分组（现状表只列 3 个；补其余归组一行作用）+ 指路命令 `ls src/core/*.cc`；`module_factory.cc` 行数改量级（`~3.1k`）或带日期快照；
  - 流程段 `Step 1~8` / `:42` `~528 行` → 最小修：「步骤编号/规模以 `src/core/module_factory.cc` 文件头为准（含 Step 0.x/4.5/4.6/7c/7d）」/ 量级。
- 须过 `python3 scripts/test/agents_md_lint.py --all --strict`，`src/core/AGENTS.md` ≤ 10 KiB。

---

## 5. B9：`docs/ONBOARDING.md` 补 TlmUnit 入口

- **头部快照声明**（元数据区 `:3` 附近）加一行：
  `> ⚠️ 快照说明（2026-12-23 手工增补）：本文件为 2026-06-04 知识图谱快照，权威口径以根 AGENTS.md 为准；TlmUnit 入口见 §2.9。`
- **§2 开头**「按职能归并为 8 大领域」→「9 大领域」。
- **§2 末尾（§2.8 之后、`## 3.` 之前）新增 `### 2.9 TlmUnit 事务单元（2026-12 起主线）`**，列真实路径（⛔ 不用 `{}`/通配）：
  - 指南：`docs/guide/TLM_UNIT_DEVELOPER_GUIDE.md` · `docs/guide/TLM_UNIT_EXAMPLES.md`
  - 架构：`docs/architecture/15-tlm-unit-architecture.md` · `16-tlm-unit-subtopology-system-design.md` · `17-tlm-unit-poc-verification.md` · `19-tlm-unit-leaf-shell-pilot-design.md` · `20-tlm-unit-design-container-infrastructure.md`
  - ADR：`docs/adr/ADR-X.20-tlm-unit-transaction-kernel.md` · `ADR-X.21-tlm-unit-packet-plane-contract.md` · `ADR-X.25-tlm-unit-general-infrastructure.md`
  - 实现头：`include/core/tlm_unit.hh` · `tlm_unit_codec.hh` · `tlm_unit_error.hh` · `tlm_unit_packet_guard.hh` · `tlm_unit_packet_port.hh` · `tlm_unit_packet_shell.hh` · `tlm_unit_shell_port.hh`
  - specs：`openspec/specs/tlm-unit-kernel/spec.md` · `tlm-unit-packet-plane/spec.md` · `tlm-unit-assembly-surface/spec.md` · `tlm-unit-poc-verification/spec.md` · `tlm-unit-port-consolidation/spec.md`
  - 段内注明「手工增补；刷新 `/understand-onboard` 时需保留」。
- ⛔ 不重跑 `/understand-onboard` / 不刷新 ONBOARDING 其余章节。

---

## 6. B10：`include/core/tlm_unit_packet_shell.hh:68-69` 注释指针

「见 `tlm_unit_packet_port.hh`」→「见 `tlm_unit_codec.hh`（`require_registered_payload_type`）」。仅注释行（`#include` 保留不动；token 比对证明代码零变）。

---

## 7. D2：3 个 TlmUnit 测试文件 format-only commit

- 逐文件 `clang-format -style=file -i test/test_tlm_unit_consistency.cc test/test_tlm_unit_port_helper.cc test/test_tlm_unit_poc_verification.cc`（⛔ 禁跑无参 `./scripts/build/format.sh`）；
- 独立 format-only commit：`git show --name-only --format= <commit>` 恰 3 文件；token 比对（去注释/字符串/空白）证明仅格式变化；format 后重新编译并复跑 `[tlm_unit]` / `[poc_ledger]`；
- 判据：`./scripts/build/format.sh --check 2>&1 | grep '✗' | grep tlm_unit` 输出为空（⛔ 不按 pipeline rc 判定）；实施时若红文件多于 3（CL-2 未引入新红）⇒ 扩入同一 commit 或停并回 planner。

---

## 8. 风险与回滚

- 风险：低（文档 + 注释 + 格式）。`ONBOARDING.md` 为自动生成文档，已留头部快照声明 + 段内手工增补标注。
- 回滚：文档/注释逐文件回退；format commit 可独立回退。
