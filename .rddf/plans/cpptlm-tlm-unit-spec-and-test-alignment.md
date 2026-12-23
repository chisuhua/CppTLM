# cpptlm-tlm-unit-spec-and-test-alignment Implementation Plan

**Goal:** 收敛 TlmUnit 审计残余 A1~A4 —— `tlm-unit-port-consolidation` main spec strict 通过（A1）、两份 main spec Purpose 过期引用更正（A2/A3）、`V17-13` 测试改为真实 `## Status` 段状态词断言（A4）。

**Architecture:** A1 走 OpenSpec delta spec（`specs/tlm-unit-port-consolidation/spec.md`，`## MODIFIED Requirements`，保留 requirement ID 与 POR-01/POR-02 标题；`openspec archive` 合并）；A2/A3 直接最小改 main spec Purpose 行（Purpose 不属 requirement，delta 无法表达；先例 `assembly-surface-purpose-fix`）；A4 在 `test/test_tlm_unit_poc_verification.cc` 匿名命名空间内新增局部解析 helper（同 `gen_adr_index.py` §7.1/§7.2 语义）+ 负例 fixture。

**Tech Stack:** OpenSpec 1.14.3 delta/project · Catch2 v3 · C++17 · CMake（test GLOB）

---

## File Structure

| File | Responsibility |
|---|---|
| `openspec/changes/cpptlm-tlm-unit-spec-and-test-alignment/specs/tlm-unit-port-consolidation/spec.md` | A1 delta：`## MODIFIED Requirements`（`tlm-unit-port-ownership-single-source` 正文瘦身 + 细则移入 `POR-01`/`POR-02` AND） |
| `openspec/changes/cpptlm-tlm-unit-spec-and-test-alignment/design.md` | 设计 + SHALL 语义保全映射表（missing=0） |
| `openspec/specs/tlm-unit-port-consolidation/spec.md` | A2：Purpose `:6-7`（`Proposed` → `Accepted`；M4/M5 归档口径 + M6 deferral） |
| `openspec/specs/tlm-unit-poc-verification/spec.md` | A3：Purpose `:6`（`ADR-X.18` `Proposed` → `Accepted`） |
| `test/test_tlm_unit_poc_verification.cc` | A4：`V17-13` 局部解析 helper + 真断言 + 强制负例 fixture + 标题/注释更新 |
| `test/test_tlm_unit_kernel.cc` | A5（scope 扩项）：A-16 断言与相邻注释同步 doc02 §10 当前文案 |

---

### Task 1: A1 delta spec + 模拟合并 strict 验证（AC-1 / AC-6）

**Files:**
- Create: `openspec/changes/cpptlm-tlm-unit-spec-and-test-alignment/specs/tlm-unit-port-consolidation/spec.md`
- Modify: `openspec/changes/cpptlm-tlm-unit-spec-and-test-alignment/design.md`（SHALL 映射表已落）

- [x] **Step 1: 写 delta**（`## MODIFIED Requirements` · 保留 `POR-01`/`POR-02` 场景名；requirement 正文瘦身；细则移入 scenarios 的 `AND ... SHALL ...`）
- [x] **Step 2: 验证 delta**：`openspec validate cpptlm-tlm-unit-spec-and-test-alignment --strict` → `Change ... is valid`
- [x] **Step 3: 模拟归档合并**（scratch 副本 `/tmp/opencode/sim2` 跑 `openspec archive ... --yes`）：`~ 1 modified`；5 份 TlmUnit main spec `--type spec --strict --json` 全部 `valid=true, issues=[]`
- [x] **Step 4: SHALL 保全自检**：design §2.2 映射表 9 条全部有落点（missing=0）；ID 与 `POR-01`/`POR-02` 标题未改写

---

### Task 2: A2/A3 Purpose 过期引用更正 + 正负断言（AC-2 / AC-3）

**Files:**
- Modify: `openspec/specs/tlm-unit-port-consolidation/spec.md:6-7`
- Modify: `openspec/specs/tlm-unit-poc-verification/spec.md:6`

- [x] **Step 1: 负向基线确认**：两份 spec Purpose 段 `Proposed` 计数 > 0（改前）
- [x] **Step 2: A2 直改** `:6-7`（`Accepted`；M4/M5 归档 change+日期；M6 deferral 口径）
- [x] **Step 3: A3 直改** `:6`（`Accepted`）
- [x] **Step 4: 验证（负向+正向）**：两份 spec 全文件 `grep -c 'Proposed'` = 0；Purpose 正向命中 `ADR-X.21`/`ADR-X.18` + `Accepted` + M4 `2026-12-16`/M5 `2026-12-08` + M6 `deferral`/`2026-12-18`；A3 diff 仅该行

---

### Task 3: A4 `V17-13` 真断言 + 强制负例（AC-4，TDD）

**Files:**
- Modify: `test/test_tlm_unit_poc_verification.cc`（`V17-13` 块 + 文件匿名命名空间新增 2 个静态 helper）

- [x] **Step 1: 写失败测试（红）**：把 `V17-13` 改成调用新 helper `adr_status_line_section` / `adr_status_word_section`（尚未实现 ⇒ 编译失败/红）；断言 `== "Accepted"` + 负例 fixture ①（Status 行末 `Accepted`→`Proposed` ⇒ `=="Proposed"`）② 追加历史 `## Status Update`（含 `Proposed -> Accepted`）⇒ 仍 `=="Accepted"` ③ 缺段/无词 ⇒ 空串
- [x] **Step 2: 实现 helper（绿）**：匿名命名空间内加 `adr_status_line_section`（精确 `## Status` 标题行 → 段内首个非空行；遇下一 `## ` 止）与 `adr_status_word_section`（VOCAB 封闭词表最后命中词，同 `gen_adr_index.py`）
- [x] **Step 3: 标题/注释**：`TEST_CASE("V17-13: ADR-X.18 状态为 Accepted（gate 已解除）", "[poc_ledger]")`；注释写明状态合法变更时须同步本判据 + `doc17:537` 历史判据文本指针；`TEST_CASE("V17-13` 行不含 `Proposed`
- [x] **Step 4: 复跑**：`./build/bin/cpptlm_tests "[poc_ledger]" -r compact` 全绿（需先增量构建 `cpptlm_tests`）

---

### Task 4: 共享门禁 + 收口卫生（AC-5 / AC-6）

**Files:**
- Verify: 全仓测试 / ASan / 文档三闸 / diff 白名单

- [ ] **Step 1: 构建 + 定向测试**：`nice -n 10 cmake --build build -j"$($HOME/.config/opencode/scripts/build-budget.sh)"`；`./build/bin/cpptlm_tests "[poc_ledger]" -r compact` + `"[tlm_unit]" -r compact` 全绿
- [ ] **Step 2: 横向门禁**：`[pcie]` / `[cep]` / `[dgpu_soc_timing]` / `[simmodule],[chstream],[phase6]` 全绿；Debug+ASan `~[vram_ctrl]` 0 ASan / `port_manager.hh` 帧 0 / LSan ≤ 基线
- [ ] **Step 3: 冻结面 + 类型 + 文档闸**：4 冻结头零 diff；`--list-types --json` count==65；三文档闸全过
- [ ] **Step 4: 收口**：`openspec validate` change + 5 spec strict；归档后复验；diff 白名单核对；遗留清扫（无 TODO/临时日志/skip）
- [ ] **Step 5: 提交 + 归档 + verifier**（按 rdd-builder P2.5 → P3 流程）


### Task 5: A-16 既有回归修复 · scope 扩项（AC-5 / AC-6，2026-12-23 user 裁决）

**Files:**
- Modify: `test/test_tlm_unit_kernel.cc`（仅 A-16 断言与相邻注释）
- Modify: `openspec/changes/cpptlm-tlm-unit-spec-and-test-alignment/{proposal.md,design.md,tasks.md}`（scope 扩项记录 + 白名单）

- [x] **Step 1: 同步 A-16 断言文案**：`Phase 1 契约层已实施` → `P1 契约层已实施`（batch1 `81b1c5af` 已改 doc02 §10；⛔ 不改 docs/architecture）
- [x] **Step 2: 重新构建并复跑**：`nice -n 10 cmake --build build --target cpptlm_tests -j"$($HOME/.config/opencode/scripts/build-budget.sh)"`；`./build/bin/cpptlm_tests "[tlm_unit]" -r compact` 全绿
