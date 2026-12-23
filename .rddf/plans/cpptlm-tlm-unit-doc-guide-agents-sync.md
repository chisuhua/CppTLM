# cpptlm-tlm-unit-doc-guide-agents-sync Implementation Plan

> **For agentic workers:** Implement this plan task-by-task。Steps use checkbox (`- [ ]`) syntax for tracking.

**Goal:** 收敛 TlmUnit 审计残余 B6~B10 + D2（docs/guide + AGENTS + ONBOARDING + 注释指针 + 3 个 TlmUnit format 红文件）。

**Architecture:** 纯文档/注释/格式改动，无生产逻辑/API 变更；计数带取数命令与日期；ONBOARDING 手工增补 + 头部快照声明；format 走独立 commit（逐文件 `clang-format`）。

**Tech Stack:** Markdown · clang-format · agents_md_lint.py · OpenSpec（`skip_specs: true`）

---

## File Structure

| File | Responsibility |
|---|---|
| `docs/guide/TLM_UNIT_DEVELOPER_GUIDE.md` | B6（do_reset 行 / §3.1 两行 helper / §3.2 交叉引用）+ B6附（§1.2 unitName fallback 语义） |
| `docs/guide/TLM_UNIT_EXAMPLES.md` · `docs/guide/README.md` | B7 用例计数（带命令/日期）+ RESET-04 族说明 |
| `include/core/AGENTS.md` · `src/core/AGENTS.md` | B8 域说明文件数/行数带命令口径、关键文件表不穷举、Step 编号/规模描述 |
| `docs/ONBOARDING.md` | B9 头部快照声明 + §2 领域数 8→9 + `### 2.9 TlmUnit 事务单元（2026-12 起主线）` |
| `include/core/tlm_unit_packet_shell.hh` | B10 注释指针 `tlm_unit_packet_port.hh` → `tlm_unit_codec.hh` |
| `test/test_tlm_unit_{consistency,port_helper,poc_verification}.cc` | D2 独立 format-only commit |

---

### Task 1: B6 + B6附 —— `TLM_UNIT_DEVELOPER_GUIDE.md` 过期说明修正 (AC-1)

**Files:**
- Modify: `docs/guide/TLM_UNIT_DEVELOPER_GUIDE.md`

- [ ] **Step 1: 改 `:258` do_reset 行**（不再称「只做 `clearLocalTxns()`」；写明经 `PortManager::forEachMirroredPort` 排空镜像 Packet 端口入向队列 + 再 `clearLocalTxns()`）
- [ ] **Step 2: §3.1 表格新增两行** `cleanupRootSubtree(root_handle)` 与 `cleanupRootLocalTxns()`（后者写明「仅根所有者（角色 2）」）；§3.2 加交叉引用（按 handle vs 全表 + 参考模块用例）
- [ ] **Step 3: §1.2 `:92` 补一行**：`unitName` 参数仅 `owner == nullptr` fallback；`owner` 非空时错误名取 owner 装配路径（`getStableId()`）

### Task 2: B7 —— 用例计数同步（带取数命令/日期）+ RESET 族 (AC-2)

**Files:**
- Modify: `docs/guide/TLM_UNIT_EXAMPLES.md`
- Modify: `docs/guide/README.md`

- [ ] **Step 1: 实跑取数**：`grep -c '^TEST_CASE' test/test_tlm_unit_typical_modules.cc` 与逐类计数（9 端到端 / 5 模块级判别 / 6 RESET-04 族）
- [ ] **Step 2: 改 `TLM_UNIT_EXAMPLES.md:7`（14 → 实际总数 + 拆分 + 取数命令/日期）与 `:187` 文件索引行；§4/§7 补 `RESET-04*` 族归属说明**
- [ ] **Step 3: 同步 `docs/guide/README.md:20` 描述，并确认 `grep -rn '14 个用例' docs/guide/` 为空**

### Task 3: B8 —— 子目录 AGENTS 域说明事实化 (AC-3)

**Files:**
- Modify: `include/core/AGENTS.md`
- Modify: `src/core/AGENTS.md`

- [ ] **Step 1: 实跑取数**：`ls include/core/*.hh | wc -l`（顶层不含 `ext/`）· `ls src/core/*.cc | wc -l` · `wc -l src/core/*.cc`
- [ ] **Step 2: 改 `include/core/AGENTS.md:3`**（域说明计数带命令/日期；表注明关键文件非穷举）
- [ ] **Step 3: 改 `src/core/AGENTS.md`**（头部件数/行数带命令/日期；文件表分组不穷举；`Step 1~8` / `~528 行` 改为以 `module_factory.cc` 文件头为准 / 量级）
- [ ] **Step 4: 跑 `python3 scripts/test/agents_md_lint.py --all --strict`，确认 `wc -c src/core/AGENTS.md` ≤ 10 KiB**

### Task 4: B9 + B10 —— ONBOARDING 入口段 + shell 注释指针 (AC-4)

**Files:**
- Modify: `docs/ONBOARDING.md`
- Modify: `include/core/tlm_unit_packet_shell.hh`（仅注释）

- [ ] **Step 1: ONBOARDING 头部加快照声明行；§2 开头 8→9 大领域；§2.8 后新增 `### 2.9 TlmUnit 事务单元（2026-12 起主线）`（5 类入口逐文件真实路径，⛔ 无 `{}`/通配；注明手工增补）**
- [ ] **Step 2: `tlm_unit_packet_shell.hh:68-69` 注释指针改为 `tlm_unit_codec.hh`（`#include` 保留）；token 比对证明代码零变**

### Task 5: D2 —— 3 个 TlmUnit 测试文件 format-only commit (AC-5)

**Files:**
- Modify: `test/test_tlm_unit_consistency.cc`
- Modify: `test/test_tlm_unit_port_helper.cc`
- Modify: `test/test_tlm_unit_poc_verification.cc`

- [ ] **Step 1: 逐文件 `clang-format -style=file -i`（⛔ 不跑无参 `format.sh`）**
- [ ] **Step 2: 独立 commit（恰 3 文件）+ token 比对证明仅格式变化；重新编译并复跑 `[tlm_unit]` / `[poc_ledger]`**
- [ ] **Step 3: 判据 `./scripts/build/format.sh --check 2>&1 | grep '✗' | grep tlm_unit` 输出为空**

### Task 6: 共享门禁 + diff 白名单 + 收口卫生 (AC-5 / AC-6)

**Files:**
- Verify: 共享门禁（objective §4 约束 6）

- [ ] **Step 1: 跑共享门禁真源（objective §4 约束 6）并把命令与输出摘要记入 design/verify 报告**
- [ ] **Step 2: diff 白名单核对**（仅 change 载体 + 7 文档/注释 + 3 format 文件；禁改面零 diff；`scripts/test/*` 未改）
- [ ] **Step 3: 遗留清扫**（无 TODO / 注释掉代码 / 临时日志 / skip 测试 / 未替换 mock）
