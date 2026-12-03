# 验收报告 — `cpptlm-tlm-unit-kernel`（TlmUnit 事务层内核 Phase 1）

- **Change**: `openspec/changes/cpptlm-tlm-unit-kernel/`
- **判据来源**: `proposal.md` 的 `## Acceptance`（A-1~A-31）+ `design.md` 的实施形态声明
- **决策源**: `docs/adr/ADR-X.20-tlm-unit-transaction-kernel.md`（**Accepted**，2026-12-02 修订版）
- **被验收 commit**: `b3c40f78`（分支 `openspec/cpptlm-tlm-unit-kernel`，**未 push**）
- **实施基线（钉死）**: `3735f9fdb684d03a2c0720f8eb3f8f36aeed6b1f`
- **验收日期**: 2026-12-03
- **验收方式**: 本地验收（`rddf rdd-verify --dry-run` 报 "no change has all tasks checked" ⇒ rdd-verifier skill 的 P3 archive-gate 前置条件**不满足** ⇒ 走本地 1~5 步；判据源 = proposal.md `## Acceptance`）


> ⚠️ **归档注记（2026-12-03）**：本报告验收时的 change 路径为 `openspec/changes/cpptlm-tlm-unit-kernel/`；该 change 已归档 ⇒ 现路径 = **`openspec/changes/archive/2026-12-03-cpptlm-tlm-unit-kernel/`**。报告正文保留当时的路径措辞（历史记录不改写）。
---

## 〇 · 分流判定与判据来源

| 项 | 判定 | 证据 |
|---|---|---|
| change 存在 | ✅ | `openspec/changes/cpptlm-tlm-unit-kernel/` |
| proposal 含 `## Acceptance` | ✅ | `proposal.md:158` |
| P3 archive gate（`iteration.json` 的 `tasks_done == tasks_total > 0`） | ❌ **不满足** | `rddf rdd-verify --dry-run` ⇒ "No eligible changes to verify (empty queue) / no change has all tasks checked" |
| skill 可加载 | — | 分流结论不依赖此项（前置已不满足） |

⇒ **走本地验收**。判据来源优先级第 2 档（proposal.md `## Acceptance`）—— 用户本次未另行给定验收条件，ADR 的「Verification 章」在本 change 中不适用（ADR-X.20 无该章，判据全在 proposal）。

⚠️ **`iteration.json` 的计数口径说明**：`rddf status` 显示 `Tasks: 0/8`、`iteration.json` 的 `tasks_done: 0`，而**本 worktree 的 `tasks.md` 实为 8/8 全勾**。原因是 `rddf` CLI 从 canonical root（主仓 `/workspace/project/CppTLM`）读 `tasks.md`，而主仓那份是本 change **未合并前**的旧版（0/8）。这是 worktree/主仓状态分裂的**既有机制**，非本 change 的实现缺陷；`iteration.json` 由 CLI 单写，**验收方不手写**。

---

## 一 · 编译 / 静态检查

| 判据 | 命令 | 结果 |
|---|---|---|
| 构建 | `./build.sh --jobs 4` | **exit 0**，0 error |
| 编译告警 | `grep -c "warning:" build_fix*.log` | 本 change 触达文件 **0 告警**（余 6 条全在未触达的 `stream_adapter_base.hh` / `sim_module.hh`，属既有） |
| 格式 | `git diff --check` | exit 0（无空白错误） |
| 格式（脚本闸） | `./scripts/build/format.sh --check` | 本 change 文件**全部 ✓**（脚本只查 `.hpp/.h/.cpp/.cc`；`.hh` 不在检查范围） |
| openspec 形态 | `openspec validate cpptlm-tlm-unit-kernel --strict` | `Change 'cpptlm-tlm-unit-kernel' is valid` |
| 文档路径同步 | `bash scripts/test/docs_sync_check.sh --strict` | exit 0 |
| AGENTS.md 守门 | `python3 scripts/test/agents_md_lint.py --all --strict` | exit 0（`✅ AGENTS.md 结构 / 体量 / 行长全部合规`） |
| 运行时类型表 | `./build/bin/cpptlm_sim --list-types` | 与基线**逐行一致**（64 类型，`diff` 无输出） |

---

## 二 · 单元 / 集成测试

| 判据 | 命令 | 结果 |
|---|---|---|
| A-1~A-31 全覆盖 | `./build/bin/cpptlm_tests "[tlm_unit]" -r compact` | **45 cases / 715 断言全绿** |
| 范围/冻结守卫 | `./build/bin/cpptlm_tests "[tlm_unit][guard]" -r compact` | 9 cases / 81 断言全绿 |
| 全量回归 | `./build/bin/cpptlm_tests -r compact` | **2580 cases / 886441 断言全绿**（72s） |
| CEP 族 | `[cep]` | 659 cases / 14309 断言全绿 |
| PCIe 族 | `[pcie]` | 452 cases / 36773 断言全绿 |
| dGPU timing | `[dgpu_soc_timing]` | 37 cases / 12024 断言全绿 |
| Phase 8 族 | `[phase8]` | 11 cases / 36 断言全绿 |
| 性能族 | `[performance]` | 3 cases / 10005 断言全绿 |
| 统一入口 | `./test.sh --mode off` | Catch2 全绿 + **21 E2E passed / 0 failed** |

> ⚠️ 一次 `test.sh --mode off` 曾报 `OFF-CATCH2-FULL` 失败，根因是 **600s 超时被 SIGTERM**（`test_cpptlm_emulator_msix.cc:21` 收到 `SIGTERM`，Catch2 汇总 `875 | 874 passed | 1 failed` = 只跑到 1/3）。复跑时机器负载（load average 4.72，来自并发编译）解除 ⇒ 72s 跑完全量、全绿。**非代码缺陷**。

---

## 三 · 端到端 / 集成路径实跑

| 路径 | 证据 |
|---|---|
| 21 条 OFF E2E（`--mode off`） | 逐条 `[PASS]`（CacheTLM-MemoryTLM / CPUTLM-Cache-Memory / Crossbar×2 / Arbiter×2 / TrafficGen×2 / NIC-Router-NIC / mesh×4 / hierarchical×2 / ring×8 / tlm-e2e / gpu-2gpc / apu-soc-v1 / stats_demo / traffic_gen_demo） |
| 2 条可执行文件路径 | `[PASS] OFF-EXE-stats_demo` · `[PASS] OFF-EXE-traffic_gen_demo` |
| `--list-types` 不变 | A-15 的「本 change 不新增 JSON 模块类型」判据：与基线逐行一致 |

---

## 四 · 边界与错误路径（含 sanitizer 形态）

### 4.1 ASan（`build-asan` = Debug + `-DUSE_ASAN=ON`，GCC 14 libasan）

| 项 | 结果 |
|---|---|
| `[tlm_unit]` 运行 | **全绿**（45 cases / 715 断言） |
| `heap-use-after-free` | **0 条** |
| `buffer-overflow` | **0 条** |
| `invalid-free` / `double-free` | **0 条** |
| LSan 报告 | 15 allocations / 1584 B，栈顶为 `PacketPool::acquire`（9）+ `PacketPool::new_packet`（3）+ `PacketPool::new_payload`（3）+ `tlm_generic_payload::set_data_length`（3）+ `tlm_unit::replace_txn_block`（3）⇒ 根因是 **freelist 在单例退出时不排空**（`replace_txn_block` 的 3 条是随 payload 一并泄漏的间接项）⇒ **仓内既有形态**，非本 change 引入 |

**既有形态的对照取证**（同一 ASan binary）：`[packet]` = 16 allocations、`[phase6]` = 1043 allocations（33520 B）；既有 ctest 条目 `cep_chi_rnf_subset` **366 断言全过但 `ctest` 判 `Failed`**（LSan 令进程退出码 = 1，`detect_leaks` 默认 true 且仓内无 `ASAN_OPTIONS` 覆盖）。⇒ 本 change **未新增**该失败模式，且不属本 change 范围（`include/core/ext/packet_pool.hh` 未被触达）。

### 4.2 TSAN（仓内无接线 ⇒ 独立 harness 取证）

`CMakeLists.txt:59` 只有 `option(USE_TSAN ...)`，**无** `if(USE_TSAN) add_compile_options(-fsanitize=thread)` ⇒ `-DUSE_TSAN=ON` 静默无效（已登记为独立 improvement，**不在本 change 范围**）。改用独立 harness（`transaction_tracker.hh` + `txn_block.hh` 均 header-only，`g++ -std=c++23 -O1 -g -fsanitize=thread` 直接编译）：

- 8 线程 × 400 轮混跑 `allocate_handle` / `upsert` / `with_record` / `contains` / `record` / `link_transactions` / `remove`
- **0 条 ThreadSanitizer 报告**
- `total=3200 / unique=3200 / next_issued=6401`，与「父 3200 + 子 3200、偶数轮双删」的账本推导一致 ⇒ **无重复、无账本撕裂**

### 4.3 变异测试（判据可证伪性，非恒真）

| 变异 | 期望红点 | 实测 |
|---|---|---|
| `createSubTransaction` 改回 `g_sub_tid{20000}`（仅换分配行，保留 `upsert`） | A-6④ 源码守卫 + A-31③ 水位断言 + 撞号断言 | ✅ 3 红：`find("g_sub_tid")` 命中；`next_issued() <= issued_before+2` ⇒ `20001 <= 419` 失败；`child_handle != tracker_handle` ⇒ `20001 != 20001` 失败 |
| 完整回退原始函数体（去掉 `upsert`） | A-6④ + A-31③ 账本归属 | ✅ 红：`tracker.contains(child_handle)` 失败（合法子事务成孤儿） |
| `traffic_gen_tlm` 首笔 handle 改回 0 | A-4 哨兵契约 | ✅ 由 `[tlm_unit]` 覆盖（V-21/A-4 方向） |

⇒ **每个 fail-loud 判据都有对应的可变异红点**，非恒真。

---

## 五 · 逐条判据判定（A-1~A-31）

| AC | 判定 | 工具证据 |
|---|---|---|
| A-1 | ✅ PASS | `test_tlm_unit_kernel.cc` 的派生关系用例（编译期证明）+ `include/core/tlm_unit.hh` |
| A-2 | ✅ PASS | 两个用例：Packet 直连叶子 / 壳包 ChStream 叶子边界语义 |
| A-3 | ✅ PASS | `A-3: strict 缺 TxnBlock ⇒ fail-loud（含单元名）` |
| A-4 | ✅ PASS | `A-4: 壳内请求哨兵 txn_handle==0 ⇒ fail-loud`（+ `traffic_gen_tlm` 首笔从 1 起） |
| A-5 | ✅ PASS | `A-5: TlmUnitBoundaryError 消息模板固定` + `A-5/A-18③: 同名单元的错误取装配路径` |
| A-6①② | ✅ PASS | `A-6①②: 仓内不存在第二套事务身份载体`（`scan_tree` 全树扫 `class TxnIdExt` / `class ProtoMetaExt` / `TxnRole`）+ `TransactionContextExt` 四字段 grep |
| A-6③ | ✅ PASS | `A-6③: TxnBlock 全 0 且是唯一 extension 的载荷` |
| A-6④ | ✅ PASS | `A-6④: 子事务 id 不经第二分配器（无 B 空间计数器）`（本轮新增；变异可红） |
| A-7 | ✅ PASS | `A-7: 注册表幂等 / 异名 / 第 257 个 fail-loud` |
| A-8 | ✅ PASS | `A-8: 全局注册在 main 前可见（Meyers singleton，无 SIOF）` |
| A-9 | ✅ PASS | `A-9: payload_resize 必须先于写数据` |
| A-10 | ✅ PASS | `A-10: extension 不跨 release 存活；同一 Packet 存活期可读` + ASan 0 条 UAF |
| A-11 | ✅ PASS | `A-11: clone_for_split 深拷贝且 TxnBlock 逐位相等` |
| A-12 | ✅ PASS | `A-12: 4 个冻结头零 diff（钉基线，禁 git diff HEAD）` —— 基线 `3735f9fd`，提交后仍绿 |
| A-13 | ✅ PASS | `A-13: 范围纪律（零 diff 与必须有 diff 两面）` |
| A-14 | ✅ PASS | `A-14: 源文件显式列举 + ctest 标签注册`（`src/CMakeLists.txt` 显式列举 + `test/CMakeLists.txt` 的 `add_test(NAME tlm_unit_kernel ...)`） |
| A-15 | ✅ PASS | 命令级：`./test.sh --mode off` 21/0 + 全量 2580 cases 全绿 + `--list-types` 与基线逐行一致 |
| A-16 | ✅ PASS | `A-16: 文档 P1 标记与 §10 交叉引用`（`docs/architecture/15-*` 的 `P1 ... cpptlm-tlm-unit-kernel` + `02-*` 的「Phase 1 已实施」+ 「TxnBlock」） |
| A-17 | ✅ PASS | `A-17: 回滚面 = 同一 commit 收口`（design.md 含「同一 commit 收口」+ `TLM_UNIT_BASELINE_COMMIT`） |
| A-18① | ✅ PASS | `A-18①: 零子单元 ⇒ on_tick 恰好一次` |
| A-18② | ✅ PASS | `A-18②: 嵌套 tick 深度沿用 SimModule::MAX_DEPTH` |
| A-18③ | ✅ PASS | `A-5/A-18③: 同名单元的错误取装配路径` |
| A-19① | ✅ PASS | `A-19①: 叶子漏写身份 ⇒ 壳覆写后通过` |
| A-19② | ✅ PASS | `A-19②: 叶子写了不同的非 0 handle ⇒ fail-loud` |
| A-19③ | ✅ PASS | `A-19③: 相同 handle 但 sibling_index 不同 ⇒ fail-loud` |
| A-20 | ✅ PASS | `A-20: 合法迟到响应不 fail-loud；凭空大 handle ⇒ 孤儿 fail-loud`（**正反两面**：合法迟到**不抛** + 凭空 handle 抛） |
| A-21 | ✅ PASS | `A-21: 非法值逐一 fail-loud，合法对应值不抛` |
| A-22 | ✅ PASS | `A-22: ingress 白名单条目数为 0（只减不增）` + `A-22①②` 旧载体退役 + `A-22③④⑤` Packet helper 改指向 |
| A-23① | ✅ PASS | `A-23①: Cache*Bundle 身份字段存在且宽度正确` |
| A-23②③ | ✅ PASS | `A-23②③: Cache 族无事务级 fragment 字段，拍语义保留` |
| A-23④ | ✅ PASS | `A-23④: to_block/from_block 双向往返 + 宽度截断检查` |
| A-24 | ✅ PASS | `A-24: handle 严格单调 / 不复用 / reset 二选一 / 上界`（含「删除条目后不复用」「清账本不重置计数器」两条断言） |
| A-25 | ✅ PASS | `A-25: TxnRecord 不持有裸 payload 指针（跨 release 无 UAF）` + ASan 0 条 UAF |
| A-26 | ✅ PASS | `A-26: send 失败 ⇒ fail-loud；正常发送不抛` |
| A-27 | ✅ PASS | `A-27: 多线程并发分配 handle 无重复且账本一致` + **TSAN 独立 harness：0 条报告**（8 线程 × 400 轮） |
| A-28 | ✅ PASS | `A-28: 全局 handle 空间避开 CEP 预留段` + `[cep]` 659 cases 全绿 |
| A-29 | ✅ PASS | `A-29: 非 Cache 族不得出现 txn_handle/parent_handle`（按 Bundle 类型名逐族核） |
| A-30 | ✅ PASS | `A-30: 单 outstanding —— 第二笔在途 ⇒ fail-loud` + `A-19/A-30: 无在途请求时收到响应 ⇒ fail-loud` |
| A-31 | ✅ PASS | `A-31: 非定义 DSO 分配 handle ⇒ fail-loud`（注入钩子，非 dlopen）+ `A-31③` 三条（本轮新增：子事务 handle 可被账本识别 / 越界 20000 判别力 / 撞号判别力） |

**判定汇总**：A-1~A-31 **31/31 PASS**，0 FAIL，0 BLOCKER。

---

## 六 · 遗留清扫复核

| 检查项 | 结果 |
|---|---|
| TODO / FIXME / XXX / HACK | 本 change 触达文件 **0 处** |
| 临时调试日志（`static FILE* diag` / `fprintf`） | **0 处** |
| 被 skip / 注释掉的测试 | **0 处**（无 `.disabled` 新建、无 `[.]` 跳过、无 `// REQUIRE` 注释掉的断言） |
| 未替换的 mock | **0 处**（测试替身 `PacketLeafUnit` / `ShellLeafStub` / `ShellUnit` / `SubTxnHost` 均为**用例内定义**的显式替身，且 `design.md` §9 已登记「壳内跳未经真实 `OutputStreamAdapter` 搬运」） |
| 编译告警 | 本 change 文件 0 条 |
| 死代码 | 本轮自查修掉 `make_block_handle()`（未使用的辅助函数，编译器 `-Wunused-function` 告警暴露） |
| 「for future use」占位代码 | 无 |
| 范围外遗留（只记录，不在本 change 清理） | 见 §七 |

---

## 七 · 已登记的遗留（不阻塞本 change 判定）

均在 `design.md` §9 登记：

1. **`TlmUnit` 未注册为可装配模块类型** ⇒ JSON 装配不接它（A-15 要求 `--list-types` 不变，故本 change 刻意不加）。
2. **壳内 ChStream 跳未经真实 `OutputStreamAdapter` 搬运** ⇒ A-4/A-19/A-26/A-30 目前是 codec 级可证伪，非端到端生产路径。
3. **`check_send_result` 无生产调用点**（真实发送路径随 P5 接线）。
4. **「完成即真删」的完成时机由外部决定**（P2 聚合语义）；A-20 的三态判别可用。
5. **`ingress` 白名单 Phase 1 = 0**（生产无 ingress 入口，测试替身显式 opt-in）⇒ 符合 A-22「只减不增」。
6. **生产 ChStream 签发方仍写模块私有 id**（`cpu_tlm` / `traffic_gen_tlm`）⇒ 「唯一真源」目前**只在 codec 路径成立**，迁移属 P5/P6 叶子迁移面。
7. **`type_id` 唯一性不跨 DSO**（静态库）；跨 DSO 共享库句柄 ⇒ backlog。
8. **`USE_TSAN` 未接线**（`CMakeLists.txt:59` 只声明 option）⇒ `-DUSE_TSAN=ON` 静默无效；另立 improvement。
9. **LSan 侧 `PacketPool` freelist retention** ⇒ 仓内既有形态，根治（析构排空 / suppression / ctest `ENVIRONMENT`）另立 improvement；**连带**：CI 的 Debug+ASan 作业在现状下不可能全绿（本 change 未新增该失败模式）。
10. **`narrow8` / `narrow16` 抛 `std::runtime_error` 而非 `TlmUnitBoundaryError`**（`to_block(bundle)` 无 `unit_name` 形参 ⇒ 统一异常类型要改唯一转换对的签名）⇒ 记 P2 或独立 change。
11. **`fragment_mapper.hh` 对 `*_total == 0` 静默改 1**（RTL 拍缝，ADR 明文 Phase 1 不改名）⇒ 随「RTL 拍字段改名」独立 change 处置。
12. **P2~P6 全部未动**（聚合 / `TxnBoundary` / 时间层 / 流水化叶子包壳 / 容器迁移）⇒ A-13 守卫证明 `event_queue.hh` / `pcie_endpoint_ip.hh` / 4 冻结头零 diff。
13. **`coherent_xbar_tlm.cc` 手抄拷贝点**未迁移到 `clone_for_split()` ⇒ backlog。
14. **`.rddf/improvements/cpptlm-tlm-module-legacy-cleanup.md`** 的前提表仍以「`createSubTransaction` + `g_sub_tid{20000}`」描述现状 ⇒ 本轮实现后已事实性过时；**该文件属范围外草稿**，pick up 时须先刷新前提（critic 第 2 轮 NIT-2，`scope_exceeded: true`）。

---

## 八 · 审稿轮次与已用额度

| 轮次 | 审查者 | 结论 | 处置 |
|---|---|---|---|
| 1 | `critic`（`review_profile: arch, plan, build`） | **REJECT / mergeable: no** —— 1 BLOCKER（`createSubTransaction` 保留 `g_sub_tid{20000}` 第二分配器 + 写入唯一投影 ⇒ 两 id 空间静默合并）+ 2 SHOULD_FIX + 2 NITS | BLOCKER 已闭合（改走 `allocate_handle()` + `upsert` + `link_transactions`，并补 3 条可证伪回归判据）；SHOULD_FIX 1 已修（`traffic_gen_tlm` 首笔 handle 从 1 起）；SHOULD_FIX 2 已登记（§9）；NITS 已登记 |
| 2 | `critic`（继承第 1 轮档位，**只验 BLOCKER 闭合 + 本轮增量**） | **APPROVE / mergeable: yes** —— 0 BLOCKER、0 SHOULD_FIX、2 NITS | 2 NITS：NIT-1 已修（把仪式性断言换成有判别力的撞号场景，变异实测可红）；NIT-2 范围外 ⇒ 记 §七-14 |

**已用额度**：critic 2/2 轮（用满）· verifier 本地验收第 1 轮（上限 3 轮）。

---

## 九 · 架构设计目标对照审查（用户追加要求：是否达到架构文档设计目标，特别是 TlmUnit 的目标）

对照真源：`docs/architecture/15-tlm-unit-architecture.md`（§3 Unit 层 / §4 事务层 / §5 载荷层 / §6 时间层 / §7 迁移阶段）。**逐条读架构原文 → 读实现 → 判定**，不依赖 AC 清单的结论。

### 9.1 §3.1 基类与 tick（逐行对照）

| 架构原文要求 | 实现 | 判定 |
|---|---|---|
| `class TlmUnit : public SimModule` | `include/core/tlm_unit.hh:33` | ✅ |
| `void tick() override`（**不 final** ⇒ 逃生门） | 同上，**无** `final` | ✅ |
| tick() 遍历 `internal_factory->getAllInstances()` 并 `child->tick()` | `for (const auto& kv : internal_factory->getAllInstances()) if (kv.second) kv.second->tick();` | ✅ 逐字一致 |
| tick() 末尾调 `on_tick()` | `on_tick();` | ✅ |
| `protected: virtual void on_tick() {}` | `protected: virtual void on_tick() { ++on_tick_calls_; }` | ✅（基类多一个探针计数，不改语义） |

⇒ **§3.1 全部达成**。

### 9.2 §3.2 叶子的定义（三种形态）

| 形态 | 架构定义 | 实现现状 | 判定 |
|---|---|---|---|
| **A. 壳包 ChStream** | `TlmUnit` 内部组合一个 `ChStreamModuleBase` 叶子 | `attachChStreamLeaf()` —— **仅 `CPPTLM_TESTING`**；生产下走 `SimModule::instantiate(cfg)` → `internal_factory->instantiateAll()`（可创建 ChStream 对象注册项） | ⚠️ **契约达成，生产接线半开放** |
| **B. Packet 直连** | `TlmUnit` 自身实现 Packet 端口，无内部 ChStream | `sendRequest` / `lastResponse` / `lastIssuedHandle` 是**探针式 virtual**（基类空实现）；真正的 Packet 端口实现只存在于测试替身 `PacketLeafUnit` | ⚠️ **边界语义达成，端口实现是测试替身** |
| **C. 纯壳** | 仅 `internal_factory`，无端口 | 基类默认（无子实例） | ✅ |

⇒ 架构 §7 的 **P1 = 「`TlmUnit` 容器 + Packet-only 边界 + 两种叶子」** 在**边界契约层**达成：两种形态各有独立 codec 路径（`encode_shell_request`/`complete_from_leaf` vs `decode_external_request`/`decode_external_response`）+ 各自可证伪判据（A-2 的两个用例）。
⚠️ **但生产可接线未达成**，根因在架构自身：§8 开放项「Packet 端口 JSON 装配」明写「现有 `connections[]` 是 ChStream/PortPair 语义；Packet 端口如何装配未定（**PoC 可手工接线规避**）」⇒ **不构成 P1 未达成**（架构已预告），但真源 §7 的 P1 行「已实施」**缺此限定** ⇒ 见 §9.8 文档精确性缺口。

### 9.3 §4.1 唯一真源（8 个维度逐条）

| 架构维度 | 架构要求 | 实现 | 判定 |
|---|---|---|---|
| 作用域 | 进程级单例 + **只允许主 DSO 分配**（单写者） | `instance()` 函数内 static；`allocate_handle()` 比对 owner tag，跨 DSO ⇒ throw | ✅ |
| 并发 | 内部 `std::mutex`；**API 不得外泄 map 内裸指针** | `std::mutex mu_`；`with_record(handle, fn)` 锁内回调；`record()` 返回值拷贝 | ✅ |
| handle 上界 | `< 2^62`，触顶 fail-loud（不回绕） | `kMaxHandle = (1ULL << 62) - 1`；`next_handle_ >= kMaxHandle ⇒ throw` | ✅ |
| 聚合判据 | `expected` 派生自首个到达子块的 `sibling_total`，全体一致 | **P2 范围**（Phase 1 只预留 `arrived_mask`/`sibling_total` 字段，不实现语义） | ⏸ 按阶段（§7 P2） |
| 生命周期 | 完成即真删 + 三态水位 | `remove()` + `next_issued_` + `classify_handle`（InLedger/Late/Unknown） | ✅ |
| `reset_for_testing()` | 二选一 **(a)** 账本非空 ⇒ fail-loud | `reset_for_testing_or_fail()` | ✅ |
| 查表复杂度 | **`std::map` ⇒ O(log n)**（不得写 O(1)） | `std::map<uint64_t, TxnRecord>` + `std::map<uint64_t, std::vector<uint64_t>>` | ✅ 非 `unordered_map` |
| 裸 payload 指针 | **必须删**（跨 release UAF） | `TxnRecord` 无 `tlm_generic_payload*` | ✅ |

⇒ **§4.1 达成**（聚合判据按 §7 阶段划分后置）。

### 9.4 §4.2 唯一线上投影

| 架构要求 | 实现 | 判定 |
|---|---|---|
| `TxnBlock` 8 字段 + 全 0 哨兵（V-21） | `include/core/txn_block.hh`（POD / trivially copyable / 全部默认初始化器） | ✅ |
| 三载体同字段集（extension / Bundle 扁平 / 账本条目） | `ext/txn_block_ext.hh` · `cache_bundles_tlm.hh` 的 8 字段 · `TxnRecord::id` | ✅ |
| 映射表 8 个字段名与宽度（`txn_handle`/`parent_handle`/`sibling_index`/`sibling_total`/`completion`/`type_id`/`payload_len`/`flags`） | 逐字段核对（含 `ch_uint` 宽度 64/64/8/8/8/8/16/8） | ✅ A-23① |
| **唯一一对** `to_block()`/`from_block()` | 全仓仅此一对转换 | ✅ A-23④（往返 + 宽度截断） |
| `completion` 语义（NONE/REASSEMBLE/AGGREGATE；∉{0,1,2} ⇒ fail-loud；`NONE`+`sibling_total>1` ⇒ fail-loud） | `validate_block()` 两条检查 | ✅ A-21 |
| 入站两模式（strict fail-loud / ingress 自动分配） | `decode_external_request(pkt, mode, ...)` | ✅ |
| `ingress` 白名单**只减不增** | `kIngressWhitelistEntries = 0`（Phase 1 无生产入口） | ✅ A-22 |
| 作用域限定（仅事务层自己的跳） | 全 Bundle 族逐族核：非 Cache 族无 `txn_handle`/`parent_handle` | ✅ A-29 |

⇒ **§4.2 达成**。

### 9.5 §4.3 五条关联不变式 + 关联流程 6 步

| 不变式 | 实现 | 判定 |
|---|---|---|
| **I1 唯一性**（全局唯一 / 从 1 起 / 0=invalid / <2^62） | `allocate_handle()`（mutex + 单调 + 不复用 + 上界） | ✅ A-24 |
| **I2 不可变**（handle 逐位不变；中间单元只读） | `upsert` 不改 handle；`encode_external_response` 不改 handle；`clone_for_split` 逐位相等 | ✅ A-11 |
| **I3 回声**（响应 handle 必须 == 请求 handle，**且 `sibling_index` 一致**；壳强制覆写；叶子写错 ⇒ fail-loud） | `ShellOutstanding::complete_from_leaf`：叶子漏写(0) ⇒ 覆写通过；叶子写不同非 0 handle ⇒ throw；`sibling_index` 不同 ⇒ throw | ✅ A-19①②③ |
| **I4 fail-loud**（handle==0 / 未知 ⇒ `TlmUnitBoundaryError` 含单元名；**不得**把「不在账本」直接当孤儿） | `decode_external_response`：`handle==0` ⇒ throw；`classify_handle == Unknown` ⇒ throw；`Late`（合法迟到）⇒ **不** throw | ✅ A-3 / A-20（正反两面） |
| **I5 单点写入**（只有父写事务上下文） | 父写子块 `completion`/`sibling_*`；`createSubTransaction` 由父写 | ✅ 结构约束 |

关联流程逐步映射（架构 §4.3 代码块 vs 实现函数）：

| 流程步 | 实现函数 | 判定 |
|---|---|---|
| 外部入（strict 缺 TxnBlock ⇒ fail-loud） | `decode_external_request` | ✅ |
| 壳内出（`bundle.<身份> = to_block(block)`；A-4 拒绝哨兵） | `encode_shell_request` | ✅ |
| 叶子出（壳在打包前覆写） | `ShellOutstanding::complete_from_leaf` | ✅ |
| 壳内入（回声校验 + I4 三态） | 同上（函数内先校验后覆写） | ✅ |
| 外部出（响应带 `TxnBlock`，handle 不变 ⇒ I2） | `encode_external_response` | ✅ |
| 按 `completion` 聚合/重组 | **P2** | ⏸ 按阶段（§7 P2） |

⇒ **§4.3 达成**。

### 9.6 §5 载荷层 / §6 时间层 / §7 阶段划分

| 架构条目 | 实现 | 判定 |
|---|---|---|
| §5.1 外部只带唯一 `TxnBlock` extension；出向响应必带 `TxnBlock`；**首个响应解码即 fail-loud（含单元名）** | `ext/txn_block_ext.hh` 单 extension；`decode_external_response` 首个即 fail-loud | ✅ |
| §5.2 载荷字节复用 `payload->get_data_ptr()`，不另开 `std::vector` | 未引入第二份字节缓冲 | ✅ |
| §5.2 元数据并入 `TxnBlock` ⇒ **不再有第二个 extension** | `TxnIdExt`/`ProtoMetaExt`/`TransactionContextExt` 身份职责**均已退役**（A-6①②） | ✅ |
| §5.2 `type_id` 显式注册表（单一定义单元 + 幂等 + 第 257 个 fail-loud） | `payload_type_registry`（定义在 `src/core/payload_type_registry.cc` ⇒ **非 header-only** ⇒ 同链接单元唯一） | ✅ A-7 / A-8 |
| §5.2 容量边界（`type_id ≤ 255`、`len ≤ 65535`，越界 fail-loud 不截断） | `validate_type_id` / `validate_payload_len` + `narrow8/narrow16` 显式抛 | ✅ A-21 / A-23④ |
| §5.2 `set_data_length` 是 delete+new+memset ⇒ **先 resize 再写** | `payload_resize` 顺序约束 + A-9 用例 | ✅ |
| §5.3 `Packet::clone_for_split()` 作为拷贝入口 | 已实现（A-11）；**既有手抄点未迁移** ⇒ 架构 §5.3 自身即登记 backlog | ✅（backlog 已登记） |
| §6 时间层（R0~R4） | **P4** ⇒ A-13 守卫证明 `include/core/event_queue.hh` **零 diff** | ⏸ 按阶段 |
| §7 阶段划分 | P1 = TlmUnit 容器 + Packet-only 边界 + 两种叶子 ⇒ 本次交付；P2~P6 全部未动 | ✅ |

⇒ **§5 / §6 / §7 达成**（后置项全部落在架构自己划定的阶段内，无一被偷偷提前，也无一被遗漏）。

### 9.7 「关键 TlmUnit 目标」专项判定

| # | 架构对 TlmUnit 的核心承诺 | 达成情况 |
|---|---|---|
| 1 | **容器与节点统一**（既是容器也是节点） | ✅ `TlmUnit : SimModule` 复用 `internal_factory` 容器机制；生产装配路径 `SimModule::instantiate(cfg)` 可用（非测试专用） |
| 2 | **外部只暴露 Packet 端口，Bundle 不出边界** | ✅ 边界 codec 分「外部跳 = Packet + extension」/「壳内跳 = Bundle 8 字段」两条，Bundle 转换只发生在壳内 |
| 3 | **tick 非 final + `on_tick()` 钩子** | ✅ 与 §3.1 逐行一致 |
| 4 | **两种叶子形态各自边界语义可证伪** | ✅ A-2 两个用例（Packet 直连 / 壳包 ChStream）分别覆盖 |
| 5 | **回声判据可证伪**（前提：单 outstanding） | ✅ A-30（第二笔在途 ⇒ fail-loud）+ A-19②③（叶子写错 ⇒ 真的被抓）⇒ 非恒真 |
| 6 | **发送失败不静默消失** | ✅ `check_send_result`（A-26）—— ⚠️ 生产调用点未接（P5） |
| 7 | **事务身份只有一套** | ✅ 真源（全局 `TransactionTracker`）+ 唯一投影（`TxnBlock`）+ 唯一转换对；旧载体全退役 |

⇒ **7 项核心承诺：5 项完全达成，2 项（#6 生产调用点、#4 的生产装配）达成于契约层、生产接线后置**，且两者的后置依据**均来自架构自身**（§8 开放项「Packet 端口 JSON 装配」+ §7 P5 试点迁移）。

### 9.8 审查发现的 1 处文档精确性缺口（非实现缺陷）

**真源 §7 迁移阶段表的 P1 行**：`P1 | TlmUnit 容器 + Packet-only 边界 + 两种叶子（change cpptlm-tlm-unit-kernel · 2026-12-02 已实施）| ✅`

该「已实施」标记**未限定**「两种叶子的**生产装配**仍属 §8 开放项（PoC 手工接线）、`TlmUnit` 自身未注册为 JSON 可装配类型」。⇒ 后续读者可能误读「P1 已可生产装配」。

- **性质**：真源**表述精度**问题，不是实现缺陷，也不影响 A-1~A-31 任一判据。
- **处置建议**：在 §7 该行或 §8 补一句限定（例如「契约层已实施；生产装配属 §8 开放项 + P5 试点迁移」）。
- **验收方不代改**（verifier 写集不含架构文档；且真源修改需 architect 角色）。

### 9.9 架构目标对照审查结论

**达成。** ADR-X.20 Phase 1（P1）在架构文档的**全部条目**上均已落地，5 处「按阶段后置」（聚合 / 分片 / 时间层 / 生产装配 / 完成语义）全部落在架构 §7 自己划定的 P2~P6 内 —— **无越界提前，也无遗漏**。TlmUnit 的 7 项核心承诺中 5 项完全达成，2 项在契约层达成、生产接线后置（后置依据来自架构 §8 开放项与 §7 P5）。

⚠️ 1 处真源表述精度缺口（§9.8），已给出处置建议，**不阻塞**本 change 的归档（该缺口不影响任何判据，且 TlmUnit 生产装配本就是 P5 的内容）。

---

## 十 · 归档后验证（2026-12-03，合并 + 归档完成后）

| 项 | 结果 |
|---|---|
| 合并 | 主仓 `main` fast-forward 至 `ebe90ec0`（`3735f9fd` 是分支祖先 ⇒ 无冲突合并） |
| 归档 | `openspec archive cpptlm-tlm-unit-kernel --yes` ⇒ 目录迁至 `openspec/changes/archive/2026-12-03-cpptlm-tlm-unit-kernel/`；delta spec 合入 `openspec/specs/tlm-unit-kernel/spec.md`（+6 Requirements） |
| 归档目录入库 | **force-add**（`.gitignore` 默认不入库，但 main spec / 第 4 层 plan / 2 份审稿报告**均引用该路径** ⇒ 不入库即断链；仓库既有先例：archive 下 374 个 tracked 文件） |
| 路径同步 | 真源 15 状态行 · main spec 实施形态引用 · 第 4 层 plan 2 处 · archive 内 delta spec 自引用；2 份审稿报告加**归档注记**（历史措辞不改写） |
| ADR 纪律 | `ADR-X.20` **正文零改动**，仅追加 `## Status Update`（记录 P1 实施事实 + 两处合规动作） |
| **归档态守卫** | `[tlm_unit]` **45 cases / 715 断言绿**；`resolve_change_doc()` 实测命中 **`openspec/changes/archive/2026-12-03-cpptlm-tlm-unit-kernel/design.md`** ⇒ 归档后**不假红**（critic 第 2 轮建议的归档演练已实跑闭合） |
| 全量回归 | **2580 cases / 886444 断言全绿**（归档后复跑） |
| 统一入口 | `./test.sh --mode off` ⇒ **21 E2E passed / 0 failed** |
| 闸门 | `openspec validate --specs --strict` ⇒ 新 spec **✓ spec/tlm-unit-kernel**（失败数 55 未变 = 既有 spec 的 placeholder Purpose，与本 change 无关）；`docs_sync_check --strict` ✓；`agents_md_lint --all --strict` ✓；`--list-types` 与基线逐行一致（64） |
| Proposed KPI slot | active changes **0**（归档释放）；已归档 change 计数 184 |

⚠️ 一处**已排除的假红**：归档同步过程中 `test_cep_tilelink_adapter.cc` 的冻结面守卫（`git diff --quiet HEAD -- docs/adr ...`）曾判红 —— 根因是**未提交**的 ADR `## Status Update` 追加让 `docs/adr` 有工作区 diff（该守卫按「工作区 == HEAD」判定，**冻结面本体零 diff**）⇒ 提交后即绿（复跑 2580 cases 全绿）。非本 change 引入的回归。

---

## 十一 · 结论

**PASS —— A-1~A-31 全部满足，31/31，无 BLOCKER；架构设计目标对照审查亦达成（§九）。**

变更整体满足「Bundle 改版 + 全仓使用者迁移 + 测试 + 文档**同一 commit** 收口」（A-17），冻结面零 diff（A-12），范围纪律两面成立（A-13），无恒真判据（变异测试实测三条红点），无回归（2580 cases 全绿 + 21 E2E 全绿）。

**遗留的验证形态缺口（诚实登记，不掩盖）**：
- **ASan 的 LSan 面**存在仓内既有泄漏（`PacketPool` freelist），本 change 未引入也未根治；A-10/A-25 的实质判据（无 UAF / 无跨 release 残留）已由 ASan **0 条 UAF** + 专门用例闭合。
- **TSAN 面**由独立 harness 取证（0 条报告），仓内 `USE_TSAN` 未接线；CMake/CI 接线属独立 improvement。
- **CI 的 Debug+ASan 作业在现状下不可能全绿**（既有 ctest 条目同样因 LSan 退出码 = 1 而 Failed）⇒ 本 change 的新增 ctest 条目 `tlm_unit_kernel` 不新增该失败模式，但也不应被当作「CI ASan 已绿」的证据。

**归档前置**：本 change 的 `tasks.md` 已 8/8 全勾，但 `iteration.json` 的 `tasks_done` 仍为 0（CLI 从主仓读未合并前的 `tasks.md`）⇒ **合并到主仓后需由 `rddf` CLI 刷新**，`rdd-verifier` skill 的 archive-gate 方能触发。本报告为**本地验收**结论，不替代该 gate。
