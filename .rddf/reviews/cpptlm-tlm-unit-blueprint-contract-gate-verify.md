# Verification: cpptlm-tlm-unit-blueprint-contract-gate

- 日期: 2026-12-16
- 角色: verifier（source: user）
- 判定: **PASS**（AC-1 ~ AC-4 全部通过）
- 已用轮次: 1
- 验证路径: 本地验收（`rddf rdd-verify --dry-run` = `No eligible changes to verify`；proposal 的验收段标题为 `## Acceptance` 而非 `## Acceptance Criteria` / `## 验收标准` ⇒ 未触发 `rdd-verifier` skill）。tasks.md 5/5 已完成。

## 判据来源

1. `openspec/changes/cpptlm-tlm-unit-blueprint-contract-gate/proposal.md` 的 `## Acceptance`（AC-1 ~ AC-4）。
2. `docs/architecture/16-tlm-unit-subtopology-system-design.md` §3.3 / §3.8 / V16-4。
3. main spec delta `openspec/changes/cpptlm-tlm-unit-blueprint-contract-gate/specs/tlm-unit-assembly-surface/spec.md`（`tlm-unit-blueprint-contract`，BLUEPRINT-01 ~ 03）。
4. 本次变更声明：design.md §2-§5、tasks.md T1-T5。

## 逐条判定与证据

### AC-1（V16-4 运行时契约）— PASS

- 共享校验存在且拒 5 类违例（缺 `modules` / 非数组 / 空数组 / 含 `outputs` / 含 `inputs`），违例抛 `std::runtime_error` 且消息含路径：
  - `read include/utils/blueprint_contract.hh:19-36`（`validate_blueprint` 分支逐项抛错并拼接 `path`）。
- 三个加载入口均接入：
  - `grep -n validate_blueprint` → `src/tlm/cluster/compute_cluster.cc:57`、`include/tlm/cep/cep_mesh_interconnect.hh:95`、`src/tlm/cluster/apu_soc.cc:69`（cpu_topology）、`:74`（gpu_topology）。
- 负例 + 正控成对存在且可复跑：
  - `./build/bin/cpptlm_tests "[tlm_unit][blueprint]" -s` → `All tests passed (49 assertions in 4 test cases)`，rc=0。
  - 覆盖：三入口 × 5 类违例（断言 `err.find(path) != npos`）+ 三入口合法蓝图正控。

### AC-2（蓝图契约闸）— PASS

- 脚本存在：`scripts/test/tlm_unit_blueprint_contract_check.sh`（可执行）。
- ctest 注册：`test/CMakeLists.txt:359-363`（`blueprint_contract_check`，`WORKING_DIRECTORY ${CMAKE_SOURCE_DIR}`）。
- 扫描域 = `configs/templates/*.json` + `configs/interconnect/*.json`（5 份），判据含非空 `modules` / 无 `outputs` / 无 `inputs` / 递归模块 `type` ∈ `cpptlm_sim --list-types --json` 运行时注册表，并含 5 类违例 + 合法 fixture 反向自测。
- 运行证据：`(cd build && ctest -R '^blueprint_contract_check$' --output-on-failure)` → `1/1 Passed`，rc=0。

### AC-3（零回归）— PASS

- `cmake --build build -j2` → `ninja: no work to do`，rc=0（产物最新）。
- `./build/bin/cpptlm_tests "[tlm_unit]" -r compact` → `All tests passed (1538 assertions in 174 test cases)`，rc=0。
- `./build/bin/cpptlm_tests "[simmodule][gpu]" -r compact` → `All tests passed (21 assertions in 8 test cases)`，rc=0。
- `./build/bin/cpptlm_tests "[cep][e2e][mesh]" -r compact` → `All tests passed (113 assertions in 10 test cases)`，rc=0。
- `./build/bin/cpptlm_tests "[e2e][config][new-configs]" -r compact` → `All tests passed (104 assertions in 12 test cases)`，rc=0。
- 既有合法蓝图装配行为未变（`[simmodule][gpu]` / `[cep][e2e][mesh]` / `[e2e][config][new-configs]` 全绿；`git diff` 仅替换校验与新增校验，无装配语义改动）。

### AC-4（契约/同步/交接）— PASS

- `openspec validate cpptlm-tlm-unit-blueprint-contract-gate --strict` → `is valid`，rc=0。
- delta 含 `### Requirement: tlm-unit-blueprint-contract`（位于 `## ADDED Requirements` 下），`grep -c` 命中 1。
- `bash scripts/test/docs_sync_check.sh --strict` → rc=0。
- `python3 scripts/test/agents_md_lint.py --all --strict` → rc=0。
- doc16 V16-4 已由 architect 回填：`docs/architecture/16-tlm-unit-subtopology-system-design.md:247` 为 `- [x] **V16-4**`，`:258` 登记「V16-4 已勾 · 现行未勾 2 条：V16-6 · V16-7」。
- 验收报告落点：本文件。

## 失败项与路由建议

- 无失败项；无需路由回 build / planner / architect。
- 观察项（不阻断，非本 change 范围）：`rddf rdd-verify --dry-run` 未把本 change 识别为 eligible（proposal 验收段标题为 `## Acceptance`，且 iteration 队列未登记该 change）；本次按本地验收契约完成。若需纳入 rdd-verifier skill 自动状态机，需另案对齐 proposal 标题 / 队列登记。

## 遗留清扫结果

- 本次改动范围内无 `TODO` / `FIXME` / 临时调试日志 / 被 skip 测试 / 未替换 mock（`grep` 命中仅为 shell 脚本中的 `printf` 正常用法）。
- 测试临时蓝图 RAII 清理：运行后 `/tmp/cpptlm_blueprint_*` 计数 = 0。
- `design.md` / `tasks.md` 已补齐，tasks.md 5/5 已勾。
- 工作树状态：实现文件 + 测试 + 脚本 + 文档 + state 记账（未提交 commit，交用户决定）。
