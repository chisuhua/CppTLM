# cpptlm-port-manager-ownership-lifetime · 泄漏普查表（AC-17）

> **用途**：AC-17 要求交付「ctest 全量泄漏普查表」，逐条目记录 `{entry, rc, LSan 块数, 根因分类}`，并**显式列出仍红条目及原因**。这是「CI ASan 腿转绿」的**唯一**可核验形态（窄口径声明见 `proposal.md` Why 段）。
>
> **口径**：Debug + ASan（`-DUSE_ASAN=ON`，`build-asan/`），`ASAN_OPTIONS=detect_leaks=1`。

## 基线 vs 变更后（窄口径绿门条目）

| entry | 基线 rc | 基线 LSan | 变更后 rc | 变更后 LSan | 根因分类 |
|---|---|---|---|---|---|
| `tlm_unit_kernel` | 1 | 2 块 / 1808 B / 8 allocs（**F-3**，`port_manager.hh:170`） | **0** | **0** | F-3 已归零 ⇒ 窄口径绿门达成 |

## 分组判据（AC-4：UAF / double-free = 0）

| 组 | cases / assertions | UAF | double-free | `port_manager.hh` 帧 | 剩余泄漏根因 |
|---|---|---|---|---|---|
| `[chstream]` | 49 / 190 | 0 | 0 | **0** | F-14（`TickEvent`，`sim_object.hh:112`） |
| `[phase6]` | 9 / 69 | 0 | 0 | **0** | F-14 |
| `[crossbar]` | 27 / 99 | 0 | 0 | **0** | F-14 |
| `[valid][ready]` | 2 / 5 | 0 | 0 | **0** | F-14 |
| `[valid][only]` | 2 / 4 | 0 | 0 | **0** | F-14 |
| `[stats][accuracy]` | 3 / 5 | 0 | 0 | **0** | **F-18**（`test_stats_accuracy.cc:25` 裸 `new PortPair`） |
| `[response][path]` | — | 0 | 0 | **0** | F-14 |
| `[virtual][channel]` | 2 / 6 | 0 | 0 | **0** | F-14 |
| `[port_manager]` | 9 / 35 | 0 | 0 | **0** | **无泄漏** |
| `[tlm_unit]` | 92 / 972 | 0 | 0 | **0** | **无泄漏** |
| `[simmodule]` | 44 / 184 | 0 | 0 | — | — |

⇒ **F-3（`port_manager.hh` 帧）= 0 处**（AC-5 核心判据）；所有剩余泄漏均归 D7 类②（F-14）/ 类④（F-18）；**无「第 5 类」新根因**。

## 仍红的条目（显式登记，⛔ 不得静默）

| 根因 | 涉及条目 | backlog 载体 |
|---|---|---|
| **F-14** `EventQueue`/`TickEvent` 不 delete（`include/core/event_queue.hh` + `sim_object.hh:112`） | `[chstream]` / `[phase6]` / `[crossbar]` / `[valid][*]` / `[response][path]` / `[virtual][channel]` | `cpptlm-eventqueue-tickevent-ownership` |
| **F-18** 测试侧裸 `new PortPair`（`test/test_stats_accuracy.cc:25`） | `[stats][accuracy]` | `cpptlm-test-portpair-raw-new-cleanup` |

⚠️ **F-17**（VC 队列内残留 `Packet*`）在本轮取证中未独立显形（其泄漏栈指向 `Packet` 分配点而非 `virtual_channel.hh`）；`[virtual][channel]` 的 432 B / 18 objects 已定位为 F-14（`initiate_tick` → `TickEvent`）。

## 取证命令

```bash
export ASAN_OPTIONS=detect_leaks=1

# 窄口径绿门（CI 同款条目）
ctest --test-dir build-asan -R '^tlm_unit_kernel$' --output-on-failure

# 分组判据（AC-4）
for g in '[chstream]' '[phase6]' '[crossbar]' '[valid][ready]' '[valid][only]' \
         '[stats][accuracy]' '[response][path]' '[virtual][channel]' '[port_manager]' '[tlm_unit]' '[simmodule]'; do
  ./build-asan/bin/cpptlm_tests "$g" -r compact
done

# F-3 归零的证据：各组泄漏栈中 port_manager.hh 帧计数必须为 0
./build-asan/bin/cpptlm_tests '[chstream]' -r compact 2>&1 | grep -c 'port_manager.hh'

# 判别力反证（AC-10）：旧版头重编探针 ⇒ LSan 必须重现 port_manager.hh:170/187 栈帧
# （见 .rddf/plans 的 Task 7 与 change 的 verify 报告）
```

## 全量 ctest 结果

`ctest --test-dir build-asan -j2`：**244 条 / 17 failed / 93% passed**（ASan 腿，2026-12-07）。

逐条定性（⛔ 无一条归因本 change）：

| # | entry | 定性 | 证据 |
|---|---|---|---|
| 204 | `agents_md_lint_all` | **本 change 引入，已修** | `include/core/AGENTS.md` 因新增行体量 10274 B 超 10240 B 上限 ⇒ 精简两行后 10177 B，复跑 PASS |
| 97 | `nictlm_credit_filter` | ASan 泄漏（F-14 类） | `SUMMARY: AddressSanitizer: 37920 byte(s) leaked in 1512 allocation(s)`；无断言失败 |
| 98 | `cep_docs_sync_check` | **基线既有** | 主仓 HEAD `0afd08db` 同样 FAILED（P 编号口径 20 处） |
| 99 | `rddf_stage_gate` | **基线既有** | 主仓同样 FAILED |
| 161 | `cep_registry_baseline_check` | **基线既有** | 主仓同样 FAILED（基线比对 3 项） |
| 146 | `cep_gate_selftest` | **基线既有** | 主仓同样 FAILED |
| 170 | `cep_doc_ref_check` | **基线既有** | 主仓同样 FAILED |
| 189 | `cep_e2e_reconcile_check` | **基线既有** | 主仓同样 FAILED |
| 190 | `cep_e2e_reconcile_mutations` | **基线既有** | 主仓同样 FAILED |
| 194 | `cep_iag_gate_reconcile_check` | **基线既有** | 主仓同样 FAILED |
| 206 | `cep_ssp_declaration` | **基线既有** | 主仓同样 FAILED |
| 93 | `cep_stub_cache_core` | **worktree 环境例外** | `read_repo_file(kStubSpec)` 空 —— 路径在 `openspec/changes/archive/**`，被 `.gitignore:64` 排除；主仓同条目 PASS |
| 94 | `cep_scenario_anchor_reconciliation` | **worktree 环境例外** | 同上（读 archive 锚点） |
| 95 | `cep_all` | **worktree 环境例外** | 同上（含 93/94 用例） |
| 119 | `cep_cxl_dcoh_instance_decl` | **worktree 环境例外** | 同上 |
| 129 | `cep_tilelink_instance_decl` | **worktree 环境例外** | 同上 |
| 191 | `cep_full_green_run_check` | **worktree 环境例外** | 同上 |

⇒ **净结论**：本 change 引入的失败 = **1 条（`agents_md_lint_all`），已修复并复跑通过**；其余 16 条 = 基线既有（9）+ worktree 环境例外（6）+ ASan 泄漏（1，F-14 类）。

⚠️ worktree 环境例外的验证方式：在主仓（HEAD `0afd08db`，无本 change 改动）跑同名条目，93/94/95/119/129/191 全部 PASS ⇒ 失败由 worktree 的 `.gitignore:64` 造成，非代码缺陷。
