# Verification: cpptlm-tlm-unit-spec-doc-hygiene

- 日期: 2026-12-22
- 角色: verifier（`role.json` session 分区 = verifier；`rddf rdd-verify --dry-run` eligible（1 change）→ 按 `rdd-verifier` skill LLM Verification Protocol 执行，verdict cache `.rddf/state/verifier/.ac-verdict-cpptlm-tlm-unit-spec-doc-hygiene.json`（schema v3，含 `ac_fingerprint`）已写，`--validate-cache-for-archive` → `{"complete": true, "problems": [], "schema_version": 3}`）
- 判定: **PASS**（AC-1 ~ AC-4 全部通过）
- 已用轮次: 1
- 实现提交: `64c17bd1`（branch `openspec/cpptlm-tlm-unit-spec-doc-hygiene`，基线 `2095cdd4`；分支提交 `b4dce5e2`(I9) · `a1414cfa`(I10) · `f8e37484`(I11) · `64c17bd1`(tasks)）

## 判据来源

1. `openspec/changes/cpptlm-tlm-unit-spec-doc-hygiene/proposal.md` 的 `## Acceptance`（AC-1 ~ AC-4）。
2. `.rddf/improvements/cpptlm-tlm-unit-spec-doc-hygiene.md`（I8~I11 范围）与母提案 `.rddf/improvements/cpptlm-tlm-unit-hardening.md`（I8~I11 / AC-6~AC-9 / D2）。
3. 拆分规格 `.rddf/roadmap/tlm-unit-hardening-change-split.md` §3 共享门禁 / §4 裁决 / §5 独立提交纪律。
4. delta spec `openspec/changes/cpptlm-tlm-unit-spec-doc-hygiene/specs/tlm-unit-packet-plane/spec.md`。

## 逐条判定与证据

### AC-1（I8 spec 收敛）— PASS

- **change delta 校验**：`openspec validate cpptlm-tlm-unit-spec-doc-hygiene --strict` → `Change 'cpptlm-tlm-unit-spec-doc-hygiene' is valid`（delta 校验含 MODIFIED 不得漏 scenario 检查）。
- **合并后主 spec 校验（模拟归档合并，未改仓库）**：将 `/tmp/opencode/c4_merge_sim/openspec` 副本按 openspec 合并语义把 delta 两条 `## MODIFIED Requirements`（`tlm-unit-packet-port` / `tlm-unit-assembly-cycle-detection`）替换进主 spec 后：
  - `openspec validate tlm-unit-packet-plane --type spec --strict --json` → `valid: true, issues: []`（rc=0）。
  - 合并后主 spec 14 requirements / 30 scenarios，最大 requirement 正文 500 字符（无 >500；两条改动块正文分别 389 / 182 字符）。
  - `openspec validate --specs --strict --json` 与修改前基线（`/tmp/opencode/c4_specs_before.json`，57 fails）差集：before 57 → after 56；**removed = [`tlm-unit-packet-plane`]；added = []**；`tlm-unit-packet-plane` 不在 after fails。
- **SHALL 逐条不删减**：脚本按句/分句归一化比对主 spec 原块与 delta 块：
  - `tlm-unit-packet-port`：old SHALL 子句 12 条，missing=0（整句拆句匹配时未匹配的分句全部仍存在）；
  - `tlm-unit-assembly-cycle-detection`：old SHALL 子句 17 条，missing=0。
- **delta 内容**：`openspec/changes/cpptlm-tlm-unit-spec-doc-hygiene/specs/tlm-unit-packet-plane/spec.md:1-70` — 保留原 scenarios（PPR-02/03/19 与 PPR-13/14/16/17/18）+ 新增 `PPR-20 —— 方向子图 / 节点 / 边 / 按代撤销细部判据` 承载被移出细则。

### AC-2（I9 + D8 文档/规格同步）— PASS

- **ADR-X.25**：`docs/adr/ADR-X.25-tlm-unit-general-infrastructure.md:5` `## Status` 首行行末词为 `Accepted`（同行保留审稿报告指针 `.rddf/reviews/ADR-X.25.md`）；文末追加 `## Status Update`（2026-12-22 · Proposed → Accepted，user 2026-12-21 D2 裁决，无决策变更；D25-1~D25-7 / V25-1~V25-18 正文未改）。
- **审稿指针**：`.rddf/reviews/ADR-X.25.md` 存在（17587 B，oracle/critic 相关命中 19 行）。
- **索引重生成**：`python3 scripts/docs/gen_adr_index.py --check` → rc=0；`docs/adr/README.md:113` 行显示 `✅ Accepted`。
- **doc15/doc16 状态行**：
  - `docs/architecture/15-tlm-unit-architecture.md:5` → `P5 已实施并归档（2026-12-20）/ P6 规划中`；`:351` P5 行状态列 `✅ 已实施并归档（2026-12-20）`。
  - `docs/architecture/16-tlm-unit-subtopology-system-design.md:5` 与 `:236` 已将 `P5` 移出未完成声明并标注已归档（余 `D3-β` / `D6` 清退 / `P6`）；只改状态词，设计正文未动。
- **C1 行为同步复核**：
  - `include/core/AGENTS.md:60`：`do_reset` 按角色收口账本后调 `TlmUnit::do_reset`（与 C1 行为一致）；
  - `docs/architecture/19-tlm-unit-leaf-shell-pilot-design.md` O-7 已标记（C1 修复，指向 doc20 §4.4 / LEAF-SHELL-09）；
  - `openspec/specs/tlm-unit-assembly-surface/spec.md:348-354` LEAF-SHELL-08 契约文本在位（允许 `ShellOutstanding::reset()` 清理 `last_completed_cmd_`）。
- **独立提交**：`b4dce5e2` 恰改 5 个文档文件（ADR-X.25、`docs/adr/README.md`、doc15、doc16、`docs/architecture/README.md`）。

### AC-3（I10 + I11 卫生）— PASS

- **独立 format commit**：`a1414cfa` 的 `git show --name-only --format=` 恰为 13 行（去重排序后仍 13），与清单一致：
  `src/core/module_factory.cc` · `src/core/tlm_unit_packet_shell.cc` · `test/isolated/tlm_unit_payload_type_probe.cc` · `test/test_tlm_unit_{blueprint_contract,blueprint_registry,directional_cycle,json_assembly,kernel,leaf_shell_pilot,packet_plane,poc_topology,poc_verification,typical_modules}.cc`。
- **format-only 验证**：对忽略 include 排序后仍有差异的 7 个文件，用脚本去除注释/字符串/空白后比对 `HEAD~3` 与现文件 → 7/7 OK（代码 token 完全一致；差异仅 include 排序、空白、注释换行）。
- **格式债差集**：`scripts/build/format.sh --check` 的 NEED 文件集合 —— 基线 `2095cdd4`（main）46 个 → worktree 33 个；removed = 13（即本 change 格式化的 13 文件）、added = 0。C1/C2 触碰的 `.hh` 文件不在 `format.sh` 扫描扩展名集（`.hh` 不产生文件级告警），无新增告警文件。
- **validation 索引单真源**：`docs/validation/2026-12-20-tlm-unit-v25-verification.md`（22 行）仅含标题/日期/角色、索引表（链接 `.rddf/reviews/cpptlm-tlm-unit-general-infrastructure-v25-mapping.md` 与 `docs/architecture/20-…` §8）与结论口径声明（明示不复述判据/证据全文、以真源为准）。
- **README 同步**：`docs/validation/README.md` 新增「TlmUnit 验证」条目指向该文件；`docs/README.md:72` validation 份数 `18` → `19`（实测 `docs/validation/` = 13 个专题 md + README + `raw/` 5 个 JSON = 19）。
- **AGENTS guide 指针**：`include/core/AGENTS.md:4` 含 `docs/guide/TLM_UNIT_DEVELOPER_GUIDE.md` 与 `TLM_UNIT_EXAMPLES.md` 两份指针；`wc -c` = 10228 B ≤ 10240 B。
- **文档三闸**（verifier 在 worktree 复跑）：
  - `bash scripts/test/docs_index_consistency_check.sh` → ✅ 子目录索引一致性闸通过（rc=0）；
  - `bash scripts/test/docs_sync_check.sh --strict` → ✅ AGENTS.md 结构 / 体量 / 行长全部合规（rc=0）；
  - `bash scripts/test/markdown_link_check.sh` → ✅ 所有 markdown 链接有效（rc=0；worktree 缺被 `.gitignore` 排除的历史 archive 目录，临时软链主仓 `openspec/changes/archive/*` 后运行，验后已删除软链）。

### AC-4（共享门禁）— PASS

- **回归（verifier 在 worktree 复跑）**：
  - `[tlm_unit]` → `All tests passed (2742 assertions in 272 test cases)`（250/2501 基线 + C1 13/134 + C2 3/72 + C3 6/35 = 272/2742，失败 0）；
  - `[pcie]` → 453 cases / 36777 assertions；`[dgpu_soc_timing]` → 37/12024；`[simmodule],[chstream],[phase6]` → 102/443；全绿；
  - `[cep]` → 666 cases / 14414 assertions（worktree 缺被 `.gitignore` 排除的历史 archive 目录时出现环境缺件失败；临时软链主仓 archive 后全绿=基线，验后已清除软链，工作树零改动）。
- **Debug+ASan（verifier 复跑）**：`ASAN_OPTIONS=detect_leaks=1 build-asan/bin/cpptlm_tests "~[vram_ctrl]" -r compact` → `All tests passed (889134 assertions in 2858 test cases)`；`ERROR: AddressSanitizer` 0 条；`port_manager.hh` 帧 0 条；`SUMMARY: AddressSanitizer: 261066 byte(s) leaked in 1667 allocation(s)` = v25-mapping §4 基线（rc=1 仅基线泄漏汇总）。
- **冻结面**：`git diff --exit-code` 对 4 冻结头 + `include/core/txn_block.hh` 相对 `2095cdd4` 与 `2e4aced9` 均 rc=0（零 diff）。
- **codec 身份语义**：`git diff 4209171a..64c17bd1 -- include/core/tlm_unit_codec.hh` 仅见：新增 `single_outstanding_message(bool)` 文案单源 helper（文本与既有逐字一致）、两处 throw 改用 helper、`ShellOutstanding::reset()` 增 `last_completed_cmd_ = CMD_INVALID`（LEAF-SHELL-08 明许）；身份字段/语义零变化。
- **类型表**：`./build/bin/cpptlm_sim --list-types --json` → `count= 65`；`bash scripts/test/config_type_registration_check.sh` → ✅ 通过。

## 遗留清扫（verifier 复核）

- 分支范围 `2095cdd4..64c17bd1`：文档/规格面新增行扫描 `TODO|FIXME|XXX|HACK|static FILE` → 0 命中；无 skip / 注释掉的测试 / 未替换 mock / 临时 fallback；任务 `tasks.md` 5/5 勾选；worktree `git status --short` 干净（软链已清理）。
- **观察项（非本 change 缺陷，不判 fail）**：`[tlm_unit] --order rand --rng-seed 2128102492` 复现 1 例顺序依赖失败 `test/test_tlm_unit_poc_topology.cc:889`（`after - before == 1 for: 0 == 1`，`TransactionTracker::next_issued()` 在 `PocTopology::tick(12)` 前后差 0）。在 **main 基线二进制（2095cdd4）同 seed 复现**，且 C4 对该文件的差异经 ignore-whitespace/comments/includes 比对为代码等价 ⇒ **C4 前既有 order-dependent flake**，不属 C4 范围（默认顺序 `[tlm_unit]` 全绿；建议单独 backlog）。

## 失败项与路由建议

- 无失败项。verdict cache 通过 `--validate-cache-for-archive` 完整性校验（`complete: true`，`schema_version: 3`）。

## 已用轮次

1 / 3（`RDDF_VERIFIER_MAX_LOOPS=3`）
