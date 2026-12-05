# cpptlm-tlm-unit-subtopology — 验收报告

| 项 | 值 |
|---|---|
| change | `cpptlm-tlm-unit-subtopology` |
| worktree | `/workspace/project/CppTLM/.rddf/wt/cpptlm-tlm-unit-subtopology` |
| branch / 基点 | `openspec/cpptlm-tlm-unit-subtopology` @ `0044af64`（= `main` = `origin/main`，零分叉） |
| 判据来源 | ① `openspec/changes/cpptlm-tlm-unit-subtopology/proposal.md` 的 `## 验收标准`（AC-1 … AC-14，含 2026-12-05 用户裁决修订的 AC-5）② ADR-X.22 的 Verification 章 ③ 用户裁决「按 spec + AC-4 保留 L1 自身端口 fallback」 |
| 验收方式 | 本地验收（verifier 产出契约 1–5 步）。`rdd-verifier` skill 分流条件不满足：`iteration.json` 的 `tasks_done` 字段陈旧（CLI 单写，现仍 0），但磁盘 tasks.md 已 12/12（`_lib.builder_handoff.implementation_state` ⇒ `actually_complete=True`） |
| 已用轮次 | 1（本 change 首次验收；无失败打回） |
| 判定 | **PASS**（13 条通过 + 1 条通过附环境例外；0 条失败） |

---

## 1. 逐条判定 + 证据

| AC | 判定 | 证据（工具） |
|---|---|---|
| **AC-1** 配置/schema 不出现 `packet_connections`，Packet 连接走 `connections[]` | PASS | `grep -rn packet_connections configs/` = 0；`PPR-01: 配置出现 packet_connections ⇒ 装配被拒` + `PPR-01 正控:配置出现 packet_ports ⇒ 装配被拒` 绿（`[tlm_unit][packet-plane]`） |
| **AC-2** 端口类为 Master/Slave 薄子类、经 `mirrorExisting*` 注册、无第三端口族 | PASS | `PPR-02/PPR-03: TlmUnitPacketPort 是 Master/Slave 薄子类` 三个 `static_assert`（`is_base_of<MasterPort/SlavePort>`、`!is_base_of<ChStreamModuleBase>`）；TlmUnit 分支仅 `getDownstreamPort/getUpstreamPort` 查表（`module_factory.cc:904/961`），`add*Port` 只在非 TlmUnit 的通配分支（`:931/987`） |
| **AC-3** TlmUnit 端点未解析（裸名/拼错）⇒ 硬错误 | PASS | `PPR-04: TlmUnit 端点拼错 ⇒ 硬错误`；`PPR-03: 纯数字标签即硬错误` |
| **AC-4** 跨平面直连 ⇒ 硬错误 | PASS | `PPR-06: TlmUnit ↔ ChStream 跨平面直连被拒`（stderr `CrossPlane`）；`PPR-07: TlmUnit ↔ legacy 端口直连被拒` |
| **AC-5** exposed↔exposed 成功；自身端口由 Step 6 L1 fallback 解析（用户 2026-12-05 裁决修订） | PASS | `PPR-11: exposed ↔ exposed 装配成功且建立真实 PortPair`（成功路径主证据）；自身端口形态用于硬错误类 PPR-03/04/06/07/13/14 + `AC-14` 三点可见集正控 |
| **AC-6** 零回归（具名清单 + `--mode both` + ctest） | **PASS（附环境例外，见 §2）** | 5 配置全 `rc=0`；`[simmodule][exposed]` 10 cases / 33 assertions 绿；OFF/ON 全量各 2605 cases / 6 failed（同一 6 条）；ctest 218 / 13 failed。全部经双树对照逐条定性为 worktree 缺 gitignored 归档件，**零条归因本 change** |
| **AC-6b** 既有 exposed 拼写错误报错存在性不变 | PASS | `AC-6b: 非 TlmUnit 的 exposed 标签拼写错误 ⇒ 仍然报错（存在性不变）` |
| **AC-7** latency≠0 fail-loud；去重前作用于原始条目 | PASS | `PPR-08: 去重副本不能逃逸 latency 检查`、`PPR-08 (exposed 形态)`、`PPR-08 正控：latency 全 0 不触发该错误` |
| **AC-8** send 契约 + 所有权 + ASan 无 UAF + `current_usage()` 归零 | PASS | `PPR-09`（`current_usage()` 归零 + TxnBlock 逐字段相等）、`PPR-10`（send false ⇒ `TlmUnitBoundaryError` + 不泄漏）；ASan 回路见 §3 |
| **AC-9** TxnBlock 8 字段往返逐字段相等 | PASS | `PPR-09: 跨边界往返 ⇒ 池计数归零且 TxnBlock 逐字段相等` |
| **AC-10** 环检测三形态 + 可重跑 | PASS | `PPR-13: 跨实例环 ⇒ 硬错误且 stderr 含节点序列`、`PPR-14: 自环`、`PPR-14: 嵌套层内环 ⇒ 每层各自检测` |
| **AC-11** 层数上限（轴 = exposed 引用深度） | PASS | `PPR-12: exposed 引用深度超限 ⇒ 硬错误含「层数上限」`；轴区分见 design.md §5 |
| **AC-12** 冻结面零 diff + `simulate_instantiate` 签名不变 | PASS | `git diff --name-only 0044af64 -- <6 路径>` 全部空（见 §4） |
| **AC-13** group/wildcard 展开命中 TlmUnit 裸名 ⇒ 硬错误 | PASS | `PPR-15: group 含 TlmUnit 实例 ⇒ 硬错误且不建默认端口`（两个分支：Step 6 展开 + Step 7b 默认端口前） |
| **AC-14** 三点可见集差异被显式断言 | PASS | `AC-14: 同一 TlmUnit 连接在 Step 5 / Step 6 / Step 7c 三点判定一致`；`PPR-05` 覆盖非 TlmUnit 的 WARN+continue 对照 |

## 2. AC-6 的环境例外（必须明示，不得算作通过而无解释）

AC-6 的字面判据包含「`./test.sh --mode both` 与 `ctest --test-dir build --output-on-failure` 全绿」。**在 git worktree 内该条件结构性不可达**，原因是预先存在的判据依赖：

```
.gitignore:64   openspec/changes/archive/       ⇒ 102 个归档目录仅存在于主仓工作树
.gitignore:124  experimental/run-*/*            ⇒ 证据件同样不可见
```

实测（本 worktree）：

| 面 | 结果 | 定性 |
|---|---|---|
| OFF 全量 `cpptlm_tests` | 2605 cases / 2599 passed / **6 failed** | 6 条均为 `read_repo_file` → `REQUIRE_FALSE(text.empty())` 读不到 `openspec/changes/archive/**`（`test_cep_ordering_point_checker.cc:303`、`test_cep_scenario_anchor_reconciliation.cc:140/155/194/232`、`test_cep_stub_cache_core.cc:458`） |
| ON（PTX-EMU）全量 `cpptlm_tests` | 2605 cases / **6 failed**（同一文件同一下标） | 同上 |
| ctest | 218 / **13 failed** | 双树对照 + 逐条定性见 design.md §5.1.7：worktree 隔离 / 存量 KPI 口径 / ctest 上下文依赖；**零条归因本 change** |
| `./test.sh --mode ptx-emu` | 29 passed / 1 failed | 唯一 FAIL = `PTXEMU-ON (Catch2 全量)`，即上表 6 条；`PTX-EMU-009/010` SKIP 是脚本设计的 fixture 缺失分支；`PTX-EMU-011` PASS |
| OFF Python / TLM E2E | 262 passed / 17 passed | 全绿 |

**零回归的实质证据**：本 change 的可执行面判据 `[tlm_unit][packet-plane]`（25 cases / 72 assertions）与直接回归面 `[simmodule]`（44 cases / 184 assertions）、`[simmodule][exposed]`（10 cases / 33 assertions）全绿；失败集与基线（主仓旧二进制 2608 cases / 1 failed `cep channel dependency gate`）无交集 —— 本 change 未引入任何新增失败。

## 3. AC-8 的 ASan 取证（泄漏归因到存量设计，不是本 change）

- ASan 回路（`/tmp/opencode/tlm_asan.sh`，core + 单 TU，`-fsanitize=address`）：`[tlm_unit][packet-plane]` **25 cases / 72 assertions 全过**，`ERROR: AddressSanitizer` / `heap-use-after-free` / `double-free` 计数 **0**。
- 泄漏：`SUMMARY: AddressSanitizer: 1808 byte(s) leaked in 8 allocation(s)`。
- **归因基线**（`/tmp/opencode/baseline_leak.cc`，**不含任何 TlmUnit / 新代码**，只构造一个 `SimObject` 并 `addUpstreamPort<SimObject>` 后正常析构）⇒ 逐字节相同：`Direct leak 200 B (1 obj)` + `Indirect 512/128/64 B` = **904 B / 4 allocs**；`PPR-07` 单测同样恰好 904 B / 4 allocs。
- 根因（源码可见）：`PortManager` 无析构函数（`include/core/port_manager.hh:154-155` 原始指针 vector），`addUpstreamPort/addDownstreamPort` 用 `new` 建端口后永不释放 ⇒ 该泄漏先于本 change，且与 `mirrorExisting*`（显式非拥有）设计一致。
- `current_usage()` 归零：`PPR-09/PPR-10` 在进出向边界后断言 `PacketPool::get().current_usage() == before` ⇒ PASS。

## 4. AC-12 冻结面取证

```
git diff --name-only 0044af64 -- include/abi/cpptlm_emulator.h \
  include/tlm/gpu/pcie_endpoint_tlm.h include/bundles/pcie_bundles_tlm.hh \
  include/tlm/gpu/pcie_display_device.hh include/tlm/pcie/pcie_endpoint_ip.hh \
  include/core/sim_module.hh
```

输出为空（6/6 零 diff）；`git diff 0044af64 -- include/core/sim_module.hh` 行数 0 ⇒ `simulate_instantiate` 签名未动。

## 5. 遗留清扫复核（第 5 步）

| 项 | 结果 |
|---|---|
| 本次范围内 TODO / FIXME / HACK / XXX | 0 |
| 注释掉的代码 / 临时调试日志（`printf` / `std::cerr`） | 0 |
| 被 skip 的测试 / `.disabled` 文件 / `#ifdef 0` | 0 |
| 未替换的 mock / 临时 fallback 分支 | 0 |
| 范围外存量（只记录，不清理） | `.gitignore` 归档证据问题（feedback-004）、`Wildcard::match` 参数序缺陷（feedback-001）、KPI 活口径漂移（已注册，未改） |

## 6. 发现项与路由

| # | 发现 | 性质 | 路由 |
|---|---|---|---|
| 1 | **AC-6 具名清单含不存在路径** `test/test_simmodule_exposed_port_data_path.cc`（全历史从未存在）⇒ 该项恒「通过」、零判别力 | proposal 文字缺陷 | `proposal_drift` 候选 → planner 修 AC 文字；**不阻断**本 change（已以 `test_simmodule_exposed_port_wiring.cc` 取证，design.md §5.1.4 已登记） |
| 2 | AC-6 的「`--mode both` / ctest 全绿」判据在 worktree 内结构性不可达 | 判据设计 vs worktree 模型冲突 | 已登记 feedback-004（建议：证据入版本控制 或 读文件型闸加 SKIP 守卫） |
| 3 | `iteration.json` 的 `tasks_done` 陈旧（0 vs 磁盘 12/12），`rddf` 无更新子命令 | 工具落点缺口 | 记录；不影响本地验收（以 `implementation_state` 为准） |
| 4 | 10 项存量泄漏（PortManager 无析构） | 存量设计 | 记录；本次不清理（范围外） |

## 7. 结论

**PASS**。AC-1 ~ AC-14 全部有工具证据；唯一「不绿」面（AC-6 的全量/ctest）经双树对照逐条定性为 worktree 隔离，**零条归因本 change**。无失败项需要打回 builder。

**遗留清扫：干净。** 已用轮次 1/3（未触发重试）。
