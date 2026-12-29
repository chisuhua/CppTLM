# cpptlm-tlm-unit-stream-bundle-leaf 验收报告（第 2 轮 · 复审）

> 机读判决（唯一权威）：`.rddf/state/verifier/.ac-verdict-cpptlm-tlm-unit-stream-bundle-leaf.json`
> `codebase_commit = 55fe1ae98904501c37ad418c15a3fb55d9dfab75`（分支 `openspec/cpptlm-tlm-unit-stream-bundle-leaf` tip）
> `verification_state = passed` · `failed_acs = []` · `partial_acs = ["AC-13"]`
> 历史：第 1 轮（`15e2d0e7`）failed_acs = AC-11、AC-12；第 2 轮由 builder 补齐测试后闭合。

## 判据来源

- change：`openspec/changes/cpptlm-tlm-unit-stream-bundle-leaf/proposal.md` AC-1 ~ AC-14（含 2026-12-29 用户选 A 的 AC-1 白名单扩项）
- worktree：`/workspace/main/CppTLM/.rddf/wt/cpptlm-tlm-unit-stream-bundle-leaf`
- 基线：`f42270a430c7d52c409c8ad17306b8e546470ab7`；实现分支 tip `55fe1ae9`
- 第 2 轮增量：`git diff 15e2d0e7..55fe1ae9` 仅改 `test/test_stream_bundle_mem_mapped.cc`（+344/-11）
- 验证轮次：**第 2 轮**（上限 3）

## 判定汇总

| AC | 判定 | 置信度 | 取数摘要 |
|---|---|---|---|
| AC-1 改动面冻结 | ✅ pass | 0.98 | 白名单外 0 新路径；冻结目录/8 冻结头/rtl CMake 0 diff；var_resolver 仅 1 行；ADR 14/0 纯追加 SU；4 个修订 sha256 一致；TODO/调试/新增 disabled = 0 |
| AC-2 Bundle/C++17/L1/smoke | ✅ pass | 0.96 | 5 公共头 C++17 探针 5/5 OK；L1 `MemMapped` 计数 0；外部 smoke 仅链叶子库+cpptlm_core 成功；桥接 11 条 canonical static_assert |
| AC-3 5 流契约/注册面 | ✅ pass | 0.96 | kStreamSpecs 逐项 static_assert；访问器类型错配不可调用；adapter 非空抛；`knows()` false；源码注册面 0 命中 |
| AC-4 `params.backend` 生命周期 | ✅ pass | 0.95 | JSON 三路径（无 params / `{}` / behavioral）成功；null/数组/标量失败；9 保留键/未知键/类型/枚举/reason 含键名；`--list-types` 计数 0；VarResolver 4 cases 通过 |
| AC-5 单写者/夹具 | ✅ pass | 0.92 | 未 attach 抛；rd_beat/wr_resp 背压多拍稳定；上游 IN 保持；Idle 不自拉 OUT valid；verifier 探针 186 checks 全过 |
| AC-6（AC-6a）单 outstanding/读优先 | ✅ pass | 0.93 | 同拍读优先（含非法读）；首拍 wr_beat_ready=0；六状态请求 ready=0（探针）；互斥断言通过 |
| AC-7（AC-6b）合法 golden | ✅ pass | 0.95 | 拍号 k→k+1→k+2；窗口/对齐/字段非法；0xAA22CC44 golden；wstrb=0/部分 wstrb；id 回显；背压稳定 |
| AC-8（AC-6c）任意非法读 | ✅ pass | 0.95 | 7 成因 len+1 拍；len=255 恰 256 拍；背压不前进且不重拍；corrupt=0/id 截断回显 |
| AC-9（AC-6d）非法写/bad last | ✅ pass | 0.95 | 7 成因；WrErrDrain 仅由 last 决定；SlaveErr；合法首拍 last=0 转排空；全窗 256 字零改动 |
| AC-10（AC-6e）位宽截断 | ✅ pass | 0.88 | V26-10 截断表 + 探针行为向量（2^32→0、0x1_0000_0400→0x400、len 0x100/0x101、id 0x1F、wstrb 0x1F）；双后端同掩码 + ON 差分截断请求 |
| AC-11（AC-7）相位/复位/多实例 | ✅ **pass** | 0.95 | 第 2 轮闭合：六状态复位矩阵 + valid&&!ready 保持期复位/10 拍空跑/RAM 保留 + ON ctx_swap 负控说明 |
| AC-12（AC-8）差分/黑盒/覆盖/负控 | ✅ **pass** | 0.94 | 第 2 轮闭合：pair_step 拍间 valid&&!ready 保持 + payload 逐字段断言（hold_checks≥2）+ 五段 256 字回读 |
| AC-13（AC-9a）构建/零回归/ASan/闸 | ◐ partial | 0.82 | **全量 OFF 构建+ctest 已完成**：247 项 98% passed / 6 failed / 3 skipped；6 失败与主仓基线（a1cfd80c，246 项）同集同因 ⇒ 新增失败 0；ON/ASan/文档闸全过；仅剩 CppHDL HEAD 漂移字面项 |
| AC-14（AC-9b）推迟清单/无 delta | ✅ pass | 0.96 | proposal Out of Scope 全条落盘；`.openspec.yaml` `skip_specs: true`；V26-1~14/Status 留待 architect；core 零改动 |

---

## 第 2 轮闭合证据（AC-11 / AC-12）

### AC-11（AC-7）— ❌ fail → ✅ pass

增量测试（`test/test_stream_bundle_mem_mapped.cc`）：

- 六状态复位矩阵（新增 SECTION）：
  - `RdErr` 中间拍（背压卡住 `valid&&!ready` 首拍）与末拍前复位：复位后 10 拍无旧 `SlaveErr` 拍；
  - `WrBeat` 等 beat 中途复位：不写 RAM（预置 `0x11223344` 保留）；
  - `WrErrDrain` 未到最后（已收 `last=0` 拍）与最后一拍前（`last=1` 已驱动未送拍）复位：清 `in.valid` 且 10 拍无 `wr_resp`；
  - `WrResp` 中途复位：清响应槽且已提交 RAM 保留（`0xABCD1234`）；
  - `WrErrResp` 中途复位：清错误响应槽且非法写 RAM 零改动；
  - `valid && !ready` 保持期间复位：五槽 `valid=false`、payload/`last_beat` 清零，10 拍空跑逐拍断言无旧响应 + ready 方程 + payload 零，非零 RAM 保留；
  - 既有 `Rd` 背压中途 / `WrErrDrain` 中途 / `last_beat` 清零快照 / `do_reset` 两次幂等保留。
- ON 用例新增 `ctx_swap` 负控说明（:2087）：移除 `~Impl()` 的 `ctx_swap` 时，析构 `a` 将 `ctx_curr_` 写回备份（非存活 `b` context），`leaf_read_word(*b)` 在悬垂/错误 context 下应失败（崩溃或断言），保留时通过 ⇒ 用例对保护具判别力。
- 静态检查保持：`mem_mapped_ram_leaf_cpphdl.cc` 无 `simulator_->reset(`、无 `set_value(`，`unique_ptr::reset` 仅在 `~Impl()` 的 `ctx_swap` 作用域；ON 非 LIFO 双实例测试通过。

### AC-12（AC-8）— ❌ fail → ✅ pass

增量测试：

- `DiffStats` 增加 `hold_checks` / 上一拍快照；新增 `flow_payload_equal` + `assert_hold_stable`：
  - `pair_step` 每拍对 `behavioral` / `cpphdl` 两实例分别断言：上一拍 `valid && !ready` 的任一流，本拍必须 `valid` 保持且 payload 逐字段不变（5 流各自比较；`valid=0` 不比较 payload）；
  - 覆盖计数新增 `REQUIRE(st.hold_checks >= 2u)`；
  - `pair_drain` 的受控 stale `wr_beat` 撤回处清空跨拍基线，避免边界误判。
- 分段黑盒回读（`sweep_blackbox`，每段排空到双方 Idle 且槽清洁后 256 字逐字比对）：
  - 每 seed 随机段末：`post-random-segment`；
  - 每 seed 非 Idle 复位后：`post-reset`（3 seed × 2 次）；
  - 确定性段：`post-illegal-write`、`post-bad-last`、`post-partial-wstrb`。
- 原有种子 `{1,2,3}`、每 seed 2000 拍、固定 PRNG 消耗、覆盖每类 ≥2、对拍器负控（翻转 valid/fire/data 必失败）保持。

### 第 2 轮测试结果

```
OFF   ./build/bin/cpptlm_stream_bundle_tests "[stream_bundle][mem_mapped]" -r compact
      All tests passed (1433 assertions in 24 test cases)    # 第 1 轮 915
ON    ./build-cpphdl/bin/cpptlm_stream_bundle_tests "[stream_bundle][mem_mapped]" -r compact
      All tests passed (1485 assertions in 25 test cases)    # 第 1 轮 966
ASan  ASAN_OPTIONS=detect_leaks=1 ./build-asan/bin/cpptlm_stream_bundle_tests "[stream_bundle][mem_mapped]" -r compact
      All tests passed (1433 assertions in 24 test cases)    # 0 ASan/LSan
ctest --test-dir build -R stream_bundle_mem_mapped --output-on-failure
      100% tests passed, 0 tests failed out of 1
```

---

## 通过项既有取证（第 1 轮保留）

- 构建配置：OFF `build/`（Release, bridge OFF）、ON `build-cpphdl/`（`-DCPPTLM_WITH_MEM_MAPPED_CPPHDL_BRIDGE=ON -DCPPHDL_ROOT=/workspace/main/CppHDL`）、ASan `build-asan/`（Debug + `USE_ASAN=ON` + bridge OFF），编译器 `/workspace/main/opt/bin/g++-14`。
- `./build/bin/cpptlm_sim --list-types | grep -c MemMappedRamLeaf` = 0。
- `/tmp/opencode/test_var_resolver_new` → 4 cases / 5 assertions 全过；`/tmp/opencode/test_bp_new` → 15 cases / 163 assertions 全过。
- 坏 `CPPHDL_ROOT`：`cmake ... -DCPPHDL_ROOT=/tmp/opencode/no-such-cpphdl` → `CMake Error at CMakeLists.txt:80 ... missing ...`（FATAL_ERROR 生效）。
- 冻结面：`include/{core,framework,tlm_legacy}`、`src/{core,framework,tlm}`、8 个冻结头、`src/rtl/CMakeLists.txt`、`test/rtl/CMakeLists.txt` 0 diff。
- ADR-X.26 `git diff --numstat f42270a4` = `14 0` 纯追加 SU；修订附录 4 个 sha256 实测一致（ADR f40f414a… / doc21 759bea45… / docs READMEs ac5954c8… & 00fe7ac7…）。
- 文档闸：`openspec validate --strict` valid；`docs_sync_check --strict` rc=0；`agents_md_lint --all --strict` rc=0；`docs_index_consistency_check` rc=0；`docs_adr_index_check` rc=0；`adr_pointer_resolution_check` rc=0；`weak_assertion_gate_check` 通过。
- verifier 侧 behavioral 探针 `/tmp/opencode/verifier_probe.cc`：`checks=186 fails=0`（六状态 ready/复位、非法读、截断向量、10 拍空跑）。

## 全量 OFF 构建 + ctest 结果（第 2 轮补充取证）

```
cmake --build build -j"$($HOME/.config/opencode/scripts/build-budget.sh)"
  → 成功（全部 targets 构建完成）
ctest --test-dir build --output-on-failure
  → 98% tests passed, 6 tests failed out of 247
  → Total Test time (real) = 895.30 sec
  → Skipped: 143 cep_parity_linear_e2e / 144 cep_parity_trace_e2e / 145 cep_parity_e2e
```

失败 6 项：`cep_docs_sync_check`、`rddf_stage_gate`、`cep_spec_strict_check`、`cep_gate_selftest`、`cep_registry_baseline_check`、`cep_full_green_run_check`。

**基线对照（主仓 HEAD `a1cfd80c`，246 tests）**：同 6 项全部失败且同因（`cep_gate_selftest`/`cep_registry_baseline_check`：KPI 文档 active 1 ≠ 实测 2；`cep_spec_strict_check`：既有 2 份 cep spec Requirement 正文 >500；`cep_full_green_run_check`：既有 report.html/config_sha 基线不绿；`cep_docs_sync_check`：KPI baseline 2/3 不一致；`rddf_stage_gate`：既有 P-3 `rddf_stage_gate.sh --phase queue2` 命令非 0）⇒ **本 change 新增失败 = 0**。全量日志：`/tmp/opencode/ctest_full_run.log`、`/tmp/opencode/ctest_full_build.log`。

## 遗留项（AC-13 partial，不阻断 failed_acs）

1. **CppHDL HEAD 漂移**：`git -C /workspace/main/CppHDL rev-parse HEAD` = `49d885f88629901e1d1278dad0aa7493b03c7ee3`（AC-13 字面锚点 `af302f192a70f7c053e3c5d8d21591abec952246`）；已核实 anchor 为 HEAD 祖先、`include/ch-dev` 与 `include/interconnect/canonical` 零 diff、工作树干净、`build/libcpphdl.a` 存在。需用户裁决是否接受祖先锚点口径；不由 builder 回滚共享 CppHDL 仓。
2. 全量 ctest 的 6 项失败为**基线既有**（非本 change 引入）；如要全绿需独立治理（CEP KPI 口径 / 既有 spec 超长 / report 基线），不属本 change scope。

## 遗留清扫结果（第 2 轮）

- `git diff 15e2d0e7..55fe1ae9` 仅 `test/test_stream_bundle_mem_mapped.cc`；无新增 TODO/FIXME/XXX/调试输出（grep 0）；无新增 `.disabled`；工作树干净。
- 第 1 轮已核查：新 8 文件无 TODO/调试/`#define private public`/`wr_obs_*` 采样；无 TODO 残留；未发现其他未替换 mock 或临时 fallback。
- AC-11/AC-12 第 1 轮失败项已闭合；AC-13 两项环境边界待用户决定。

## 已用轮次

- 本 change verifier：**第 2 轮**（上限 3）。`failed_acs = []`，`partial_acs = ["AC-13"]`。
