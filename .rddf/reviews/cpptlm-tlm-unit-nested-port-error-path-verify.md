# Verification: cpptlm-tlm-unit-nested-port-error-path

- 日期: 2026-12-23
- 执行者: rdd-verifier 协议（rdd-builder P3 archive gate 触发；`rddf rdd-verify --dry-run` → eligible 1 change）
- 判定: **PASS**（逻辑 AC-1 ~ AC-5 全部通过；context 拆出的 AC-1 ~ AC-21 共 21 条全部 pass）
- 已用轮次: 1 / 3
- 实现提交: `b4633de0`（branch `openspec/cpptlm-tlm-unit-nested-port-error-path`，基线 `32c8ef2d`；`a929345d`(实现+测试+注释) · `b4633de0`(tasks/plan 勾选 + ASan/门禁证据入 design)）
- Verdict cache: `/workspace/project/CppTLM/.rddf/state/verifier/.ac-verdict-cpptlm-tlm-unit-nested-port-error-path.json`（schema v3，含 `ac_fingerprint`）

## 判据来源

1. `openspec/changes/cpptlm-tlm-unit-nested-port-error-path/proposal.md` 的 `## Acceptance`（AC-1 ~ AC-5）。
2. `.rddf/improvements/cpptlm-tlm-unit-nested-port-error-path.md`（5 段 + AC-1~AC-5；metis 1 轮已回填）。
3. `obj-tlm-unit-audit-closeout.md` §4 约束 6（共享门禁）。
4. `openspec/changes/cpptlm-tlm-unit-nested-port-error-path/design.md`（方案 / 测试设计 / 红→绿证据 / diff 白名单）。

## 逐条判定与证据（context AC-1 ~ AC-21）

### AC-1 ~ AC-9（对应 proposal AC-1：D1 修复 · 4 处取名点取装配路径 + 仅失败分支解析）— PASS

- **AC-1**（组标题）：proposal `## Acceptance` 含 AC-1 段（Read `proposal.md:69`）；子项 AC-2~AC-9 逐条验证。
- **AC-2**（全部 4 处取名点经 `owner_ ? getStableId() : unit_name_`；头注释优先级）：
  - Grep `errorUnitName` `include/core/tlm_unit_packet_port.hh` → 6 命中：4 处调用（`:102` / `:114` / `:208` / `:220`）+ 2 处私有定义（`:162` / `:243`）；两处定义体均为 `return owner_ != nullptr ? owner_->getStableId() : unit_name_;`；
  - Read 头注释 `:10-16`：写明 owner 非空以 owner 路径为准 / `unit_name_` 仅 nullptr fallback / 不缓存 / owner 只在 `send()` 错误分支解引用 / 成功路径不解析不分配。
- **AC-3**（成功路径零解析）：Read `:104-117` 与 `:210-223` — `check_send_result(false, errorUnitName())` 位于 `if (!ok) { ... }` 块内；`ok == true` 分支直接 `return true`（无 `getStableId()` 调用 / 无临时 `std::string`）。
- **AC-4**（嵌套 `box.inner` send(nullptr) 精确断言）：Read `test/test_tlm_unit_packet_plane.cc:897-924` — 夹具前提 `:903`（add_child 前 `inner.unitName()=="inner"`）/ `:905`（后 `"box.inner"`）；`e1/e2` 断言 `unitName()=="box.inner"` 且 `what()=="[TlmUnit:box.inner] send(nullptr)"`。
- **AC-5**（发送失败路径）：Read `:927-940` — `e3/e4` 断言 `unitName()=="box.inner"` 且 `what()=="[TlmUnit:box.inner] send 失败（事务不得在链路上静默消失）"`。
- **AC-6**（覆盖矩阵 4 处）：Read `:918`（Initiator nullptr）、`:922`（Target nullptr）、`:930`（Initiator send 失败）、`:936`（Target send 失败）——4 处均有断言（实测 29 assertions）。
- **AC-7**（fallback 正控）：Read `:985-995` — `owner==nullptr` + `unit_name="u"`（Initiator + Target）断言 `what()=="[TlmUnit:u] send(nullptr)"` 与 `unitName()=="u"`。
- **AC-8**（PacketPool 基线）：Read `:927/933/940` — 发送失败负例前后 `PacketPool::get().current_usage()==pool_base`。
- **AC-9**（正向配套 + 既有 A-5/A-18③）：Read `:942-947`（顶层 `solo` 错误名 == `solo`）；实跑 `[tlm_unit]` 274 cases 全绿（含既有 `A-5/A-18③`）。

### AC-10 ~ AC-12（对应 proposal AC-2：同名嵌套可区分 + 偏差注释同步）— PASS

- **AC-10**（组标题）：proposal 含 AC-2 段。
- **AC-11**（同名嵌套 + 深度 ≥2）：Read `test/test_tlm_unit_packet_plane.cc:950-983` — `p1.dup`/`p2.dup` 断言不相等且消息含各自路径；深度 `r.a.b` 断言存在；实跑 `[nested-port-error]` 绿。
- **AC-12**（`poc_unit.hh:187-188` 注释 + 代码零变）：Grep `丢父链`/`不丢父链`/`fallback` `include/poc/poc_unit.hh` → `:187` 写「端口层错误名也经 owner 动态取装配路径 ⇒ 嵌套单元**不丢父链**」、`:188` 写「`unit_name` 参数仅为 `owner == nullptr` 时的 fallback」；token 比对（去注释/字符串/空白）对 `git show HEAD~1:include/poc/poc_unit.hh` 与工作树输出 `TOKEN_IDENTICAL`。

### AC-13 ~ AC-16（对应 proposal AC-3：负例可证伪，非假绿）— PASS

- **AC-13**（组标题）：proposal 含 AC-3 段。
- **AC-14**（红→绿两段证据，须在 verify 报告）：见下方「红→绿证据」段（含修复前失败断言原文 + 命令、修复后通过输出 + 命令）。
- **AC-15**（`[tlm_unit]` 全绿）：实跑 `./build/bin/cpptlm_tests "[tlm_unit]" -r compact` → `All tests passed (2771 assertions in 274 test cases)`（rc=0）；测试标签 `[tlm_unit][packet-plane][nested-port-error]`。
- **AC-16**（G1 探针留档）：见下方「G1 探针」段。

### AC-17（对应 proposal AC-4：共享门禁）— PASS

见下方「共享门禁实跑」段。

### AC-18 ~ AC-21（对应 proposal AC-5：diff 白名单 + 公共 API 零变更 + 收口卫生）— PASS

- **AC-18**（组标题）：proposal 含 AC-5 段。
- **AC-19**（diff 白名单）：`git diff --name-status 32c8ef2d..b4633de0` → 仅 6 文件 = change 载体 3（design/tasks + tasks 由 P0 commit 之外，proposal/.openspec.yaml 在 `32c8ef2d`）+ `.rddf/plans/<name>.md` + `include/core/tlm_unit_packet_port.hh` + `include/poc/poc_unit.hh` + `test/test_tlm_unit_packet_plane.cc`；`openspec/specs/**`、`docs/**`、`include/core/tlm_unit.hh`、`tlm_unit_error.hh`、codec、冻结面/ABI/TxnBlock 零改动。
- **AC-20**（公共 API 零变更）：`git diff include/core/tlm_unit_packet_port.hh` — `public:`/`protected:` 段**声明行**零新增零删（仅 `send()` 函数体、`private:` 段（新增私有 `errorUnitName()`）与注释、`#include "core/sim_object.hh"` 可变）；`test/test_tlm_unit_directional_cycle.cc` 中 `static_assert` 未受影响（该文件未改，`[tlm_unit]` 全绿编译通过）。
- **AC-21**（遗留清扫）：`git diff 32c8ef2d..b4633de0 | grep -E '^\+.*(TODO|FIXME|XXX|printf|std::cout)'` → 仅 plan 勾选行命中「无 TODO」文案（非代码）；无注释掉代码 / 临时日志 / skip 测试 / 未替换 mock。

## 红 → 绿证据（AC-14）

**① 修复前（红）** — 命令 `./build/bin/cpptlm_tests "[nested-port-error]" -r compact`（2026-12-23，worktree，修复前代码）：

```
Filters: [nested-port-error]
RNG seed: 3404741675
test/test_tlm_unit_packet_plane.cc:913: failed: e1.unitName() == "box.inner" for: "inner" == "box.inner"
test/test_tlm_unit_packet_plane.cc:972: failed: ea.unitName() == "p1.dup" for: "dup" == "p1.dup"
test cases: 2 | 2 failed
assertions: 6 | 4 passed | 2 failed
(rc=2)
```

**② 修复后（绿）** — 同命令（2026-12-23，worktree，修复后）：

```
Filters: [nested-port-error]
All tests passed (29 assertions in 2 test cases)
(rc=0)
```

## G1 探针（AC-16）

- 2026-12-23 本地探针结论（登记于 `obj-tlm-unit-audit-closeout.md` §10 / 本 improvement「架构依据」）：嵌套 `box.inner` 的端口层错误报 `[TlmUnit:inner] ...` / `error.unitName()=inner`，而 `inner.unitName()` 动态返回 `box.inner`。
- 本次以**修复前红用例**复现同一证据（等价可复跑）：`./build/bin/cpptlm_tests "[nested-port-error]" -r compact` → `failed: e1.unitName() == "box.inner" for: "inner" == "box.inner"`（见上段 ①）。
- 修复后同命令绿（见上段 ②）。

## 共享门禁实跑（AC-17；真源 = objective §4 约束 6）

- `[tlm_unit]`（含 `[poc_ledger]`）→ `All tests passed (2771 assertions in 274 test cases)`；
- `[pcie]` → `36777 assertions in 453 test cases` 全绿；
- `[cep]` → `14414 assertions in 666 test cases` 全绿（worktree 先补 gitignored `openspec/changes/archive/` 副本；缺该目录的失败为环境既有、非本次引入）；
- `[dgpu_soc_timing]` → `12024 assertions in 37 test cases` 全绿；
- `[simmodule],[chstream],[phase6]` → `443 assertions in 102 test cases` 全绿；
- **Debug+ASan**（主仓 `build-asan` 临时同步本次 3 文件 → 增量构建 → 运行 → 已恢复主仓文件）：
  `ASAN_OPTIONS=detect_leaks=1 ./build-asan/bin/cpptlm_tests "~[vram_ctrl]" -r compact` →
  `All tests passed (889069 assertions in 2851 test cases)`；`ERROR: AddressSanitizer` = 0；`port_manager.hh` 帧 = 0；`SUMMARY: AddressSanitizer: 261066 byte(s) leaked in 1667 allocation(s)` = 既有基线（rc=1 仅基线 LSan 汇总）；
- 冻结面 4 头 + 23 ABI + `TxnBlock` 8 字段 + `tlm_unit_codec.hh` 身份语义零 diff；
- `./build/bin/cpptlm_sim --list-types --json` → `count=65`；
- 文档三闸：`docs_index_consistency_check.sh` rc=0 · `docs_sync_check.sh --strict` rc=0 · `markdown_link_check.sh --strict` rc=0；
- format：`./scripts/build/format.sh --check 2>&1 | grep '✗' | grep tlm_unit` → 仅剩 CL-3 既有的 3 红（`test_tlm_unit_consistency.cc` / `test_tlm_unit_port_helper.cc` / `test_tlm_unit_poc_verification.cc`）；本次新增代码已格式化，无新红。

## 失败项与路由建议

无（全部 pass）。

## 遗留清扫结果

- 新增/修改代码：无 TODO / 注释掉代码 / 临时日志 / skip 测试 / 未替换 mock。

## 已用轮次

1 / 3
