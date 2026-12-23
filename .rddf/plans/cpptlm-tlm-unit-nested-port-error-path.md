# cpptlm-tlm-unit-nested-port-error-path Implementation Plan

> **For agentic workers:** Implement this plan task-by-task。Steps use checkbox (`- [ ]`) syntax for tracking.

**Goal:** 嵌套 `TlmUnit` 的端口层错误（`send(nullptr)` / 发送失败）的单元名取装配路径（`owner_->getStableId()`），`owner_ == nullptr` 时 fallback `unit_name_`；补覆盖矩阵测试与偏差注释同步。

**Architecture:** 两端口类各加一个私有 `errorUnitName()` helper（`owner_ ? owner_->getStableId() : unit_name_`）；4 处错误取名点改用之，成功路径不解析；`poc_unit.hh:187-188` 仅改注释。不新增公共 API / 不改 codec / 不改冻结面。

**Tech Stack:** C++17 · Catch2 v3 · CMake（test GLOB）· OpenSpec（`skip_specs: true`）

---

## File Structure

| File | Responsibility |
|---|---|
| `include/core/tlm_unit_packet_port.hh` | 两端口类私有 `errorUnitName()` + 4 处错误取名点 + 头注释（优先级/不缓存/仅错误分支） |
| `include/poc/poc_unit.hh` | 仅 `:187-188` 偏差注释同步（代码零变） |
| `test/test_tlm_unit_packet_plane.cc` | 新增 `[nested-port-error]` 用例（2 个 TEST_CASE：覆盖矩阵 + 同名/fallback/深度） |

---

### Task 1: 嵌套端口错误负例测试（TDD · 先红）(AC-3 / AC-1 / AC-2)

**Files:**
- Test: `test/test_tlm_unit_packet_plane.cc`

- [ ] **Step 1: 写夹具 `NestedPortProbeUnit` + 两个 TEST_CASE（`NESTED-PORT-01` / `NESTED-PORT-02`），标签 `[tlm_unit][packet-plane][nested-port-error]`**
- [ ] **Step 2: 构建并实跑（修复前 · 必红）**：`./build/bin/cpptlm_tests "[nested-port-error]" -r compact` — 记录失败断言原文（期望 `[TlmUnit:box.inner] send(nullptr)` 实得 `[TlmUnit:inner] send(nullptr)`）
- [ ] **Step 3: 记录红证据到 `design.md §4`（或本 plan 的记录段）**

### Task 2: D1 修复 —— 端口层错误名取装配路径 (AC-1 / AC-5)

**Files:**
- Modify: `include/core/tlm_unit_packet_port.hh`

- [ ] **Step 1: 两端口类各加私有 `std::string errorUnitName() const { return owner_ != nullptr ? owner_->getStableId() : unit_name_; }`**
- [ ] **Step 2: 4 处错误取名点改用 `errorUnitName()`；发送失败改 `if (!ok) tlm_unit::check_send_result(false, errorUnitName());`（成功路径零解析）**
- [ ] **Step 3: 头注释写清优先级 / `unit_name_` 仅 fallback / 不缓存 / 仅 `send()` 错误分支解析 / 与 `unitName()` 同口径**
- [ ] **Step 4: 构建并实跑**：`./build/bin/cpptlm_tests "[nested-port-error]" -r compact` 全绿；`./build/bin/cpptlm_tests "[tlm_unit]" -r compact` 全绿；记录输出

### Task 3: 偏差注释同步 + 无第二处核对 + format 自查 (AC-2 / AC-5)

**Files:**
- Modify: `include/poc/poc_unit.hh`（仅 :187-188 注释）

- [ ] **Step 1: 改 `poc_unit.hh:187-188` 注释（端口层错误已不丢父链；`unit_name` 仅 owner==nullptr fallback）；token 比对证明代码零变**
- [ ] **Step 2: 「无第二处」grep 核对（design §2.3 命令）并记入 design**
- [ ] **Step 3: `./scripts/build/format.sh --check 2>&1 | grep '✗' | grep tlm_unit`（新增代码不得引入新红；应仍只 3 个既有红文件）**

### Task 4: 共享门禁 + diff 白名单 + 收口卫生 (AC-4 / AC-5)

**Files:**
- Verify: 共享门禁（objective §4 约束 6）

- [ ] **Step 1: 跑门禁真源（objective §4 约束 6）：`[tlm_unit]`（含 `[poc_ledger]`）/ `[pcie]` / `[cep]` / `[dgpu_soc_timing]` / `[simmodule],[chstream],[phase6]`；Debug+ASan；冻结面 4 头 + 23 ABI + `TxnBlock` 8 字段 + codec 身份语义零 diff；`--list-types --json` count==65；文档三闸（含 `markdown_link_check.sh --strict`）**
- [ ] **Step 2: diff 白名单核对**（仅 change 载体 + `include/core/tlm_unit_packet_port.hh` + `include/poc/poc_unit.hh` 注释 + `test/test_tlm_unit_packet_plane.cc`；`public:`/`protected:` 声明行零增删）
- [ ] **Step 3: 遗留清扫**（无 TODO / 注释掉代码 / 临时日志 / skip 测试 / 未替换 mock）
