# Verification: cpptlm-tlm-unit-doc-guide-agents-sync

- 日期: 2026-12-23
- 执行者: rdd-verifier 协议（rdd-builder P3 archive gate 触发；`rddf rdd-verify --dry-run` → eligible 1 change）
- 判定: **PASS**（逻辑 AC-1 ~ AC-6 全部通过；context 拆出的 AC-1 ~ AC-22 共 22 条全部 pass）
- 已用轮次: 1 / 3
- 实现提交: `09bf3835`（branch `openspec/cpptlm-tlm-unit-doc-guide-agents-sync`，基线 `dbd18253`；`6600611a`(docs B6~B10) · `1e3381ad`(format-only D2) · `09bf3835`(tasks/plan 勾选 + 证据入 design)）
- Verdict cache: `/workspace/project/CppTLM/.rddf/state/verifier/.ac-verdict-cpptlm-tlm-unit-doc-guide-agents-sync.json`（schema v3，含 `ac_fingerprint`）

## 判据来源

1. `openspec/changes/cpptlm-tlm-unit-doc-guide-agents-sync/proposal.md` 的 `## Acceptance`（AC-1 ~ AC-6）。
2. `.rddf/improvements/cpptlm-tlm-unit-doc-guide-agents-sync.md`（5 段 + AC-1~AC-6；metis 1 轮已回填）。
3. `obj-tlm-unit-audit-closeout.md` §4 约束 6（共享门禁）。
4. `openspec/changes/cpptlm-tlm-unit-doc-guide-agents-sync/design.md`（§2~§9 实施记录 / 证据）。

## 逐条判定与证据（context AC-1 ~ AC-22）

### AC-1 ~ AC-4（proposal AC-1：B6 + B6附）— PASS

- **AC-1**（组标题）：proposal `## Acceptance` 含 AC-1 段。
- **AC-2**（`:258` do_reset 行）：Grep `forEachMirroredPort` `docs/guide/TLM_UNIT_DEVELOPER_GUIDE.md` → `:261` 含「经 `PortManager::forEachMirroredPort` 排空镜像 Packet 端口入向队列，再 `clearLocalTxns()`」；「只做 `clearLocalTxns()`」grep = 0。
- **AC-3**（§3.1 两行 + 角色 2 前置 + §3.2 交叉引用）：Grep `cleanupRoot*` → `:137` `cleanupRootSubtree(root_handle)`、`:138` `cleanupRootLocalTxns()`（含「**仅根所有者（角色 2）调用**」）、`:171` §3.2 交叉引用（按 handle vs 全表 + 参考模块用例指针）。
- **AC-4**（§1.2 fallback 语义）：Grep `unitName` → `:95` 「`unitName` 参数仅在 `owner == nullptr` 时作 fallback；`owner` 非空时端口层错误名动态取 owner 的装配路径（`owner->getStableId()`）」。

### AC-5 ~ AC-8（proposal AC-2：B7 计数）— PASS

- **AC-5**（组标题）：proposal 含 AC-2 段。
- **AC-6**（无过期 14）：`grep -rn '14 个用例' docs/guide/` → 0 命中。
- **AC-7**（计数与实跑一致）：`grep -c '^TEST_CASE' test/test_tlm_unit_typical_modules.cc` = 20；`grep -c '^TEST_CASE("RESET-04'` = 6；文档写「20 个用例 = 9 端到端场景 + 5 模块级逐字段判别用例 + 6 个 `RESET-04` 族用例（取数命令 @2026-12-23）」（`TLM_UNIT_EXAMPLES.md:7` · `:189` · `docs/guide/README.md:20`）。
- **AC-8**（RESET-04 族归属）：`TLM_UNIT_EXAMPLES.md:152` 新增 RESET-04 族说明段。

### AC-9 ~ AC-12（proposal AC-3：B8）— PASS

- **AC-9**（组标题）：proposal 含 AC-3 段。
- **AC-10**（include/core/AGENTS.md）：`ls include/core/*.hh | wc -l` = 41；文件 `:3` 写「顶层 `*.hh` 41 个，不含 `ext/`；`ls include/core/*.hh | wc -l` @2026-12-23」；`## 关键文件（非穷举）`。
- **AC-11**（src/core/AGENTS.md）：`ls src/core/*.cc | wc -l` = 12；`cat src/core/*.cc | wc -l` = 4663；文件头部同口径（`@2026-12-23`）；文件表为关键文件分组量级（12 个 `.cc` 全部覆盖，无逐文件精确行数）；`grep -n '528\|745' src/core/AGENTS.md` = none；流程段注明「步骤编号/规模以 `module_factory.cc` 文件头为准（含 Step 0.x / 4.5 / 4.6 / 7c / 7d 等子步）」。
- **AC-12**（lint + ≤10 KiB）：`python3 scripts/test/agents_md_lint.py --all --strict` rc=0；`wc -c src/core/AGENTS.md` = 2824 ≤ 10240；`wc -c include/core/AGENTS.md` = 10221 ≤ 10240（为守体量门压缩了文末 1 句既有冗余总结，规则保留）。

### AC-13 ~ AC-15（proposal AC-4：B9 + B10）— PASS

- **AC-13**（组标题）：proposal 含 AC-4 段。
- **AC-14**（ONBOARDING）：`grep -c TlmUnit docs/ONBOARDING.md` = 4；`:96` `### 2.9 TlmUnit 事务单元（2026-12 起主线）`；`:33` 「9 大领域」；头部（`:5`）快照声明行；§2.9 内 5 类入口均为逐文件真实路径（无 `{}`/通配）；`docs_sync_check.sh --strict` / `markdown_link_check.sh --strict` rc=0。
- **AC-15**（B10）：`include/core/tlm_unit_packet_shell.hh:69` 注释指针改 `tlm_unit_codec.hh` 的 `require_registered_payload_type`；token 比对（去注释/空白）对 HEAD 输出 `TOKEN_IDENTICAL`（代码零变；`#include` 保留）。

### AC-16 ~ AC-19（proposal AC-5：D2 + 共享门禁）— PASS

- **AC-16**（组标题）：proposal 含 AC-5 段。
- **AC-17**（format-only commit）：`git show --name-only --format= 1e3381ad` 恰为 `test/test_tlm_unit_consistency.cc` · `test/test_tlm_unit_poc_verification.cc` · `test/test_tlm_unit_port_helper.cc`；token 比对：consistency/poc_verification `TOKEN_IDENTICAL`；port_helper 非 include token 全等 + include 集合全等（仅 clang-format 的 include 排序变化）。
- **AC-18**（format 判据）：`./scripts/build/format.sh --check 2>&1 | grep '✗' | grep tlm_unit` 输出为空。
- **AC-19**（共享门禁，真源 = objective §4 约束 6）：
  - worktree Release（format 后重新编译）：`[tlm_unit]` → `All tests passed (2771 assertions in 274 test cases)`；`[poc_ledger]` → `227 / 6`；`[pcie]` → `36777 / 453`；`[cep]` → `14414 / 666`（先补 worktree 缺的 gitignored archive 副本）；`[dgpu_soc_timing]` → `12024 / 37`；`[simmodule],[chstream],[phase6]` → `443 / 102`（全 rc=0）；
  - **Debug+ASan**（主仓 `build-asan` 临时同步 3 个 format 文件 → 增量构建 → 运行 → 已恢复主仓文件）：`ASAN_OPTIONS=detect_leaks=1 ./build-asan/bin/cpptlm_tests "~[vram_ctrl]" -r compact` → `All tests passed (889069 assertions in 2851 test cases)`；`ERROR: AddressSanitizer` = 0；`port_manager.hh` 帧 = 0；`SUMMARY: AddressSanitizer: 261066 byte(s) leaked in 1667 allocation(s)` = 既有基线（rc=1 仅基线 LSan 汇总）；
  - 冻结面 4 头 + 23 ABI + `TxnBlock` 8 字段 + `tlm_unit_codec.hh` 身份语义零 diff；
  - `./build/bin/cpptlm_sim --list-types --json` → `count=65`；
  - 文档三闸：`docs_index_consistency_check.sh` rc=0 · `docs_sync_check.sh --strict` rc=0 · `markdown_link_check.sh --strict` rc=0；`agents_md_lint.py --all --strict` rc=0。

### AC-20 ~ AC-22（proposal AC-6：diff 白名单 + 收口卫生）— PASS

- **AC-20**（组标题）：proposal 含 AC-6 段。
- **AC-21**（diff 白名单）：`git diff --name-status dbd18253..09bf3835` = 7 文档/注释（`docs/ONBOARDING.md` · `docs/guide/{README,TLM_UNIT_DEVELOPER_GUIDE,TLM_UNIT_EXAMPLES}.md` · `include/core/AGENTS.md` · `src/core/AGENTS.md` · `include/core/tlm_unit_packet_shell.hh`）+ 3 format 文件 + change 载体（design/tasks + `.rddf/plans/<name>.md`）；禁改面（`docs/adr/**`、`docs/architecture/**`、`docs/designs/**`、`openspec/specs/**`、`include/core/tlm_unit*.hh` 代码行、`src/core/*.cc`、`scripts/test/*`）零 diff。
- **AC-22**（遗留清扫）：diff 新增行无 TODO / 注释掉代码 / 临时日志 / skip 测试 / 未替换 mock。

## 失败项与路由建议

无（全部 pass）。

## 遗留清扫结果

- 新增/修改行：无 TODO / 注释掉代码 / 临时日志 / skip 测试 / 未替换 mock。

## 已用轮次

1 / 3
