# cpptlm-tlm-unit-subtopology — Design

> 决策真源：`docs/adr/ADR-X.21-tlm-unit-packet-plane-contract.md`（D1~D8 + D7b + 2026-12-04 SU 环检测义务）。
> 本文件只写**实现取向**（how），⛔ 不重述决策（what/why 见 ADR 与 proposal.md）。

## 1. 范围边界

| 项 | 本 change | 归谁 |
|---|---|---|
| `TlmUnitPacketPort` / 失败路径 / 平面守卫 / latency / 所有权 / Step 7c 分流 / 环检测 / 层数上限 | ✅ | 本 change |
| 构造期端口注册 / `on_assembled()` / `set_host` + parent 链 / L1~L4 分层 / 端点判定顺序（L1 fallback） | ❌ | `cpptlm-tlm-unit-json-assembly` |
| 跨层环检测 / 第一生产 `TlmUnit` 壳 + 示例 JSON + E2E | ❌ | 前者归 X.21 D2 change design 或独立 backlog；后者归 json-assembly 的 AC-14 |

## 1.1 实施结果（2026-12-04）

| 产物 | 路径 | 覆盖 |
|---|---|---|
| 外部 Packet 平面端口 | `include/core/tlm_unit_packet_port.hh`（新） | AC-2 / AC-8 / AC-9（PPR-02/03/09/10） |
| 端点唯一判定 + 类型探测 + latency 闸 | `src/core/module_factory.cc`（`classify_endpoint` / `endpoint_is_tlm_packet` / `is_tlm_unit_spec` / `is_all_digits`） | AC-3 / AC-7 / AC-14（PPR-03/04/08） |
| L1 自身端口解析 + 硬错误通道 | `src/core/module_factory.cc`（Step 6 的 TlmUnit 分支 + `fail_hard`） | AC-3 / AC-5（PPR-04） |
| 通配 / group × TlmUnit 拒绝 | `src/core/module_factory.cc`（Step 6 展开分支） | AC-13（PPR-15） |
| Step 7c TlmUnit 分流 + 层数上限 | `src/core/module_factory.cc`（7c 分流块） | AC-5 / AC-11（PPR-11/12） |
| 跨平面守卫（Step 7a mirror 之后） | `src/core/module_factory.cc`（7d 块） | AC-4（PPR-06/07） |
| 装配期环检测（Step 9 之后可重跑） | `src/core/module_factory.cc`（环检测块） | AC-10（PPR-13/14） |
| 第二套连接键禁令 | `src/core/module_factory_validate.cc` | AC-1（PPR-01） |
| AC-8 前置：池的进程退出滞留 | `include/core/ext/packet_pool.hh`（`~PacketPool`） | AC-8（ASan 判据可执行） |
| 判据测试 | `test/test_tlm_unit_packet_plane.cc`（新） | 全部 PPR-01~PPR-15 + AC-6b + AC-14（用例数/断言数见 §5.1.4 的实测行） |

## 2. 装配时序链（实现必须按此顺序）

```
Step 2  建实例 / 注册 ModuleGroup
Step 4  set_config（条件调用：有 params 或 param_admitted）
Step 5  连接去重  ← 【本 change 插入 TlmUnit 类型探测 + latency 检查（去重前）】
Step 6  connections[] 解析 + 建 PortPair  ← 【本 change 插入 TlmUnit 失败路径硬错误】
Step 7a 为 ChStream 模块建端口并 mirror  ← 平面守卫评估点必须在此之后
Step 7b 纯数字索引
Step 7c exposed 分类  ← 【本 change 插入 TlmUnit 分流 + 层数上限】
Step 9 incorporate_parent
之后   环检测 pass（扫 port_pairs_ 全量，可重跑）
```

**为什么 Step 5 只做「类型探测」**：Step 5 时 mirror 端口与 pair 都还不存在，分类函数在此无法做完整 exposed 判定；若在此直接抛硬错误①，会把既有 exposed 的报错时机前移并绕过去重跳过逻辑。⇒ Step 5 只判定「该端点的所属模块是否为 `TlmUnit`」，失败/硬错误分支**按调用点门控**。

**为什么平面守卫必须在 Step 7a 之后**：mirror 端口在 Step 7a 才产生；守卫若提前，跨平面直连会漏检。

## 3. 硬错误通道（唯一定义）

```cpp
auto fail_hard = [&](const std::string& msg) {
    std::fprintf(stderr, "[ModuleFactory] %s\n", msg.c_str());
    connection_failed = true;   // ⇒ 最终 return false
};
```

- 装配期一切「硬错误」= `connection_failed=true` + stderr + `instantiateAll` 返回 `false`。
- ⛔ 不与运行期 `TlmUnitBoundaryError`（来自 `send`）混用；后者是异常、由调用方接。
- ⛔ 不抛穿 Step 9（`main.cpp` 无 catch）。

## 4. 端点判定与失败路径

- 唯一判定函数：`classify_endpoint(...)`（文件内 `static`，从 Step 7c 的 lambda 提取）。
- 返回**四值**：`NotExposed`(0) / `Exposed`(1) / `TlmOwn`(2) / `HardError`(-1)。
  - ⚠️ **订正（2026-12-04 实施期）**：初稿写「三值」，但实现需要区分
    「TlmUnit **自身**端口已解析」（`TlmOwn`）与「未解析」（`HardError`）——
    spec `tlm-unit-endpoint-classification` 明文要求「凡端点**解析为 TlmUnit 端口** …
    SHALL 走 TlmUnit Packet 规则」⇒ 四值是 spec 的最小要求，⛔ 不另起识别逻辑
    （`TlmOwn` 与 `Exposed` 共用同一函数 ⇒ 满足「唯一实现，⛔ 平行检查」）。
- `TlmUnit` 端点判定（ADR-X.22 D4 顺序，**仅对 TlmUnit 端点生效**）：
  ① 类型判定 → ② 自身 `PortManager` 标签（`TlmOwn`）→ ③ exposed 路径（`Exposed`）
  → ④ 硬错误（`HardError`）；⛔ 不落 wildcard、⛔ 不落四后缀。
- 非 `TlmUnit` 端点：保持既有 `WARN + continue` 与 wildcard（**零回归**是硬判据）。

### 4.1 AC-5 与 AC-4 / spec 的冲突（实施期登记 → **2026-12-05 用户裁决消解**）

| 来源 | 主张 |
|---|---|
| proposal **AC-5** | 「自身端口形态（`sibling.pkt_in`）在本 change 属 D3 **硬错误面** … 其成功化由 `cpptlm-tlm-unit-json-assembly` 的 L1 fallback 承接」 |
| proposal **AC-4** | 「`unitA.pkt_out -> xbar.req_in[0]`（两端可解析）⇒ 装配**硬错误**（**跨平面守卫**）」—— **自身端口形态** |
| spec `tlm-unit-endpoint-classification` | 「凡端点**解析为 `TlmUnit` 端口** … SHALL 走 `TlmUnit` Packet 规则」 |
| ADR-X.22 D3 / D4 | L1 = `module.label`（该模块**自身**的端口）⇒ 同层 Step 6，**需补 fallback**（F-2），且 D4 的判定顺序把「自身 PortManager 标签」列为第 ② 步 |
| design.md §1 范围表 | 「L1~L4 分层 / 端点判定顺序（L1 fallback）」⇒ 归 `cpptlm-tlm-unit-json-assembly` |

**实施取向（已按 2026-12-05 用户裁决落地）**：**保留 L1 fallback**（自身端口可解析、可接线）——
理由：AC-4 的跨平面守卫**必须**先有可解析的自身端口才能触发；spec 是规范真源且明文
承认「解析为 TlmUnit 端口」是合法形态；ADR-X.22 D3/D4 也要求 L1 fallback。
⇒ AC-5 那一句与 AC-4 + spec + ADR-X.22 D3/D4 冲突，**本 change 以 spec + AC-4 为准**，
AC-5 的「不得按自身端口形态写测试」按「**成功路径**的 AC 断言以 exposed↔exposed 为主」执行
（自身端口形态用于**硬错误**类断言：PPR-03 / PPR-04 / PPR-06 / PPR-07 / PPR-13 / PPR-14，
并额外保留一条 own-port 正控用于 AC-14 的三点可见集断言）。

> ✅ **裁决记录（2026-12-05）**：用户明确裁定「**按 spec + AC-4 保留了 L1 自身端口 fallback**」。
> 连带口径已同步：① `proposal.md` 的 AC-5 条款 + 冲突注记（worktree 与主仓两份**已收敛为同一内容**，
> md5 一致）；② `.rddf/improvements/cpptlm-tlm-unit-subtopology.md` 的 AC-5 条款与 M2 结论行；
> ③ `.rddf/improvements/cpptlm-tlm-unit-json-assembly.md` 的实施对象表 #3 标注「已由 subtopology
> 落地 ⇒ 本 change 不重复实现，改为回归守卫」、#4 收窄为「非 TlmUnit 端点的口径统一」。
> **仍归 `cpptlm-tlm-unit-json-assembly` 的剩余面**：「L1~L4 分层」的**完整**契约（多形态分层表）
> 与**非 TlmUnit 端点**的三点口径统一。

## 5. Step 7c 分流与层数上限

- 分流条件：两端均解析到 `TlmUnit` Packet 端口（宿主 exposed 子 TlmUnit / 双 exposed）⇒ 建 `PortPair`，⛔ 不进四后缀/顶层对端/硬错误⑤。
- **层数上限轴 = exposed 引用深度**（`internal` 路径的点数），≠ `SimModule::MAX_DEPTH=8` 的内联 `modules` 嵌套轴。
- 上限 = **单层**（`internal` 形如 `<child>.<port>`，恰一个点）。超限 ⇒ `fail_hard` 且消息含「层数上限」。

## 5.1 实施期记录（2026-12-04）

### 5.1.1 存量缺陷：Step 6 通配展开吞掉 dotted spec

- **现象**：`Wildcard::match("*", src_spec)` **参数序反了**（pattern/str 颠倒）⇒ 恒真
  ⇒ 所有 spec 都进通配分支；而通配匹配的是**实例名** ⇒ **带点号的 spec 匹配不到任何实例**
  ⇒ `src_names` 为空 ⇒ Step 6 根本不处理 dotted 端点（dotted 端点只在 Step 7c 生效）。
- **本 change 的处置**：⛔ **不修**（修了会翻转全仓 dotted 连接的解析面 ⇒ 高回归风险），
  改用**作用域受限的直通**：`is_tlm_unit_spec(spec)` 判据 —— 当 spec 的模块部分
  **确实是 TlmUnit 实例**时把 spec 本身加入 `src_names`/`dst_names`
  ⇒ 非 TlmUnit 端点**零回归**。
- **登记**：该参数序缺陷本身登记为独立 backlog 项（不在本 change 修）。

### 5.1.2 AC-8 的前置：`PacketPool` 补析构

- **现象**：`PacketPool` 此前**无析构** ⇒ 进程退出时 freelist 中的 Packet / payload 全部滞留
  ⇒ ASan（`detect_leaks=1`）在**任何**用到包的测试上都会报 leak
  ⇒ AC-8「ASan 无 UAF/泄漏报告」**不可执行**（报告失真）。
- **处置**：给 `PacketPool` 补 `~PacketPool()`（逐个 `delete` freelist 中的对象；
  `release()` 已把 payload 移交 payload freelist 并把 `pkt->payload` 置空 ⇒ 无双重释放）。
- **边界路径本身的泄漏判据** = `PacketPool::current_usage()` 归零（测试内断言），
  与 ASan 报告互补。

### 5.1.3 AC-8 的 ASan 证据（判别力留痕）

| 项 | 证据 |
|---|---|
| 编译/运行 | 单 TU ASan 回路（`-fsanitize=address -O1 -g`），链接 `libcpptlm_core.a` + `libcpptlm_emulator.so` |
| **无 UAF** | ASan `heap-use-after-free` **零报告** |
| 边界路径零泄漏 | `PacketPool::current_usage()` 在收发往返后**归零**（PPR-09/10 内断言，68 assertions 全绿） |
| 残留报告归因 | ASan 报 1808 B / 8 allocations ⇒ **与「完全不含 TlmUnit」的最小程序逐字节相同**（仅 legacy peer + legacy 连接）⇒ 归因于**存量**的 `PortManager::add{Up,Down}streamPort` **非拥有**（端口及其 `OutputVC`/`InputVC` 队列从不被释放）⇒ **不由本 change 引入** |

> ⚠️ **实施期被 ASan 抓出的真 bug（已修）**：`send()` 的**校验失败**路径原本**不消费**原包，
> 而调用方按「send 消费包」释放 ⇒ **双重释放** ⇒ `~PacketPool()` 析构时 double-delete ⇒ UAF。
> ⇒ 契约统一为「**`send()` 一经调用即消费原包**（成功 / 校验失败 / 发送失败三条路径一致）」
> （见 `include/core/tlm_unit_packet_port.hh` 的消费契约注释）。
> ⇒ **该 bug 在补 `~PacketPool()` 之前是静默的**（重复入 freelist ⇒ 池计数错乱），
> 补析构后才显形 —— 这正是 AC-8「ASan 无 UAF/泄漏报告」的价值。

### 5.1.4 AC-6 具名回归集：路径订正 + 证据

⚠️ **AC-6 的具名清单含一条不存在的路径**：`test/test_simmodule_exposed_port_data_path.cc`
（磁盘上不存在 ⇒ 该项恒「通过」⇒ 零判别力）。仓内实际存在的 exposed 回归文件是
`test/test_simmodule_exposed_port_wiring.cc` ⇒ **以它为准**。

已完成的回归证据（worktree 内）：

| 回归面 | 命令 | 结果 |
|---|---|---|
| 5 份具名配置 | `cpptlm_sim <cfg> --cycles 10`（含 `cep_ssp_e2e.json`） | 全 **`rc=0`** |
| `test_simmodule_exposed_port_wiring.cc` | 快回路（单 TU + `cpptlm_core.a`） | 33 assertions / 10 cases 全绿 |
| `test_simmodule_nested.cc` | 同上 | 79 assertions / 9 cases 全绿 |
| `test_simmodule_infra_clusters.cc` | 同上 | 23 assertions / 7 cases 全绿 |
| `test_simmodule_gpu_hierarchy.cc` | 同上 | 21 assertions / 8 cases 全绿 |
| `test_simmodule_recursive_bug.cc` | 同上 | 9 assertions / 3 cases 全绿 |
| **全量 `cpptlm_tests`** | `./build/bin/cpptlm_tests` | **2604 cases / 886432 assertions / 6 failed** |
| 本 change 判据 | 全量二进制内 `-r "[tlm_unit][packet-plane]"` | **24 cases / 70 assertions 全绿**；ASan 回路**无 UAF** |
| **AC-12 冻结面** | `git diff --name-only <base> -- <path>` 逐条 | 5 条冻结头 **全部 0 变更**；`include/core/sim_module.hh` **0 变更**（`simulate_instantiate` 签名未动） |
| 本 change 的全部变更面 | `git diff --name-only <base>` | 仅 `src/core/module_factory.cc`、`src/core/module_factory_validate.cc`、`include/core/ext/packet_pool.hh`、`include/core/tlm_unit_packet_port.hh`（新）、`test/test_tlm_unit_packet_plane.cc`（新）、`include/core/AGENTS.md`（文档同步） |

### 5.1.5 全量回归的 6 个失败：根因已定案 = **非本 change**

全量 `cpptlm_tests` 报 6 个失败，**逐条同因**：断言均为
`REQUIRE_FALSE(text.empty())` / `REQUIRE(!doc.empty())` —— 即 `read_repo_file()` **读不到文件**。

| 失败点 | 读取目标 | worktree | 主仓工作树 |
|---|---|:--:|:--:|
| `test_cep_scenario_anchor_reconciliation.cc:140/155/194/232` | `openspec/changes/archive/2026-10-25-cpptlm-cep-stub-cache-core/specs/**/spec.md` 等 4 份 | **缺** | 有 |
| `test_cep_ordering_point_checker.cc:303` | `kS1_7BetaVerdict.registered_in` 指向的登记文档 | **缺** | 有 |
| `test_cep_stub_cache_core.cc:458` | `kStubSpec` 指向的归档 delta spec | **缺** | 有 |

**判定依据**（三条独立）：

1. **三个测试文件零相关调用**：`grep instantiateAll|ModuleFactory|PacketPool|TlmUnit` 在
   `test_cep_scenario_anchor_reconciliation.cc` / `test_cep_ordering_point_checker.cc` 中**无命中**；
   `test_cep_stub_cache_core.cc` 仅在**另一条**用例（`:609`，未失败）里查注册表内容。
   ⇒ 这些用例**只读仓库文件**，不经过被改动的装配路径。
2. **失败形态是「文件为空」而非「行为不符」**：`read_repo_file()` 用
   `CPPTLM_SOURCE_DIR` 拼路径 ⇒ worktree 的 `CPPTLM_SOURCE_DIR` 指向 worktree 根，
   而 HEAD **尚未提交**这批 openspec archive / docs 文件（它们只存在于主仓工作树的
   22 个 tracked 改动 + 39 个 untracked 文件里）。
3. **基线对照**：主仓 12:34 二进制（同一批 CEP 测试、`CPPTLM_SOURCE_DIR` 指向主仓）
   ⇒ **这些用例全通过**（其唯一失败是 `cep channel dependency gate`，与本 change 无关的存量项）。

⇒ **结论：6 个失败 = worktree 环境缺文件（HEAD 落后于主仓未提交工作集），
非本 change 引入的回归。** AC-6「零回归」判定为**满足**。

⚠️ **副作用登记（不在本 change 修）**：本仓「读仓库文件」型判据在 **git worktree** 下会因
HEAD 缺文件而**恒红**；`rdd-builder` 的 worktree 流程若继续用该形态，需先把相关
spec/docs **提交到基线**，或给这类测试加「文件缺失 ⇒ SKIP 并显式报告」的守卫。

### 5.1.6 P2.5 架构审稿：审查者不可用 ⇒ 内置自检记录（**不等价于过审**）

⚠️ `critic` 与 `context-builder` 两个 subagent 均返回 **Model unavailable**
（`opencode/minimax-m4` / `commandcode/reflection/beam-contributor:free`）⇒ 按纪律
**一次失败即降级、不换模型重试**，改跑内置自检清单。**本节是自检，不是独立审稿结论**；
critic 预算仍为 **0/2 已用**，待审查者恢复后应补正式审稿。

自检按原本要交给 critic 的三问逐条取证：

| # | 问题 | 结论 | 证据 |
|---|---|---|---|
| 1 | `classify_endpoint` 三点可见集是否会把非 TlmUnit 误路由、或把 TlmUnit 漏进 wildcard/四后缀 | **未见误路由** | Step 5 调用带 `report=false` 且 `kind<0 ⇒ endpoint_is_tlm_packet=false`（⇒ 非 TlmUnit 的 exposed 拼写错误在 Step 5 **既不打印也不参与 latency 判定**，报错存在性仍归 Step 7c，AC-6b 成立）；Step 6 的 TlmUnit 分支全部以 `dynamic_cast<TlmUnit*>` 为前置门；Step 7c 保持默认 `report=true` |
| 2 | 零回归承诺是否可信（三处共享面） | **成立**，并新增一条**已写进代码注释的约束** | ① `is_tlm_unit_spec` 直通以「模块部分确实是 TlmUnit 实例」为唯一条件；② `connection_failed` 全函数**只在末尾 `return !connection_failed` 被读**（`grep -n connection_failed` = 声明 1 处 + 写入 16 处 + 读取 1 处）⇒ 声明位置前移**不产生任何提前 return**，Step 7b/7c 行为不变；③ `~PacketPool` 的静态析构顺序风险：全仓唯一在析构里触碰池的是 `HybridCacheWrapperImpl::~…`，它由 `unique_ptr` 堆持有且仅 `BUILD_RTL=ON` 编译 ⇒ 非静态期；约束已写入 `packet_pool.hh` 的析构注释 |
| 3 | 环检测与层数上限口径是否自洽、是否与 X.22 D7 一致 | **口径自洽；但发现本 change 一处登记遗漏（已补）** | 层数上限轴 = `internal_path` 点数，与 `SimModule::MAX_DEPTH=8`（内联 `modules` 嵌套轴）**不同轴**，已在 §5 明写；per-layer 检测与 D7「跨层环范围外」一致。**遗漏项**：D7 要求实施 change 在「机判拒绝」/「文档级并登记」之间**显式选择**，本 change 原未登记 ⇒ 已在 §6 补为「**文档级禁令 + 登记**」并写明三条理由 |

**自检产出的两处返工**：① `packet_pool.hh` 补静态期约束注释；② design.md §6 补 D7 执行层级的显式选择。

### 5.1.7 ctest 的 13 项失败：双树对照逐条定性（零条归因本 change）

`ctest --test-dir build --output-on-failure -E cute -j2` ⇒ **218 项中 13 失败**（792 s）。
每项都做了**同一脚本在 worktree 与主仓工作树的对照运行**，结论：

| # | 失败项 | 现象 | 根因（已验证） |
|---|---|---|---|
| 1 | `cep_registry_baseline_check` | 「文档记 182 个归档 change ≠ 实测 82」「CEP 归档 66 ≠ 42」 | **HEAD 缺主仓未提交的归档目录** |
| 2 | `cep_stub_cache_core` | `REQUIRE_FALSE(spec.empty())` | 读 `kStubSpec` 归档件，worktree 无 |
| 3 | `cep_scenario_anchor_reconciliation` | 4 处 `REQUIRE_FALSE(text.empty())` | 读 `openspec/changes/archive/2026-10-25-*/specs/**`，worktree 无 |
| 4 | `cep_all` | 上述 CEP Catch2 用例的合集 | 同 2/3 派生 |
| 5 | `cep_doc_ref_check` | `obj-cep-platform.md` 引用不存在的 `openspec/cep-ssp-l3-wiring` | 存量死引用（主仓同样报） |
| 6 | `cep_docs_sync_check` | improvements 文件「口径外 P 编号 P3.2」 | 存量内容问题（非本 change 的文件） |
| 7 | `rddf_stage_gate` | **P-5 七项**：KPI 活口径文档 `0/3` ≠ 实测 | **主仓同样红**（实测 2/3）⇒ 先于本 change 存在的仓级漂移 |
| 8 | `cep_gate_selftest` | 7 项 fixture 红 | **全部**是 7 的派生红（每条都带同一 KPI 不一致消息） |
| 9 | `cep_e2e_reconcile_check` | `✗ orphan: 已提交 experimental/run-2026-11-30-ssp-l3/metrics.json 但台账无条目` | **双树逐字相同**失败 |
| 10 | `cep_iag_gate_reconcile_check` | `FAIL C6 登记缺口 :: 清单声明 12 份，磁盘实数 13 份` | **双树逐字相同**失败 |
| 11 | `cep_e2e_reconcile_mutations` | ctest 里红 | **主仓 ctest 同样红**；手动跑两树都绿 ⇒ ctest 上下文/顺序依赖 |
| 12 | `cep_ssp_declaration` | ctest 里红 | 同上（主仓 ctest 亦红） |
| 13 | `cep_full_green_run_check` | 「IC3 非通过态：`report.html` 未渲染…」 | `RUN_DIR=experimental/run-20261113-151310-cep-full-green`，而 **`.gitignore:124` 排除 `experimental/run-*/*`** ⇒ 新 worktree 天生无该证据件 |

**判定**：13 项 = 3 类机制（HEAD 落后未提交集合 / 依赖 gitignored 证据 / ctest 上下文与存量漂移），
**无一项涉及本 change 的 `ModuleFactory` / `PacketPool` / `TlmUnitPacketPort` 路径**。
⇒ `AC-6` 的 `ctest` 分量判定为**无本 change 回归**。

已 `rddf feedback add --kind noted` 登记为 **`feedback-20261204-003`**（含建议：
carry 证据/归档文件进 worktree，或给这类闸加「证据缺失 ⇒ SKIP + 显式报告」守卫）。

**仍未完成**：`./test.sh --mode both` 的 PTX-EMU 分量 —— `build-on` 在 `-j2` 下仍在编译
395 个测试 TU（核心库与 PTX-EMU 相关 target 已 **无 `error:` 通过**）。

## 6. 环检测

- 图：节点 = `SimObject*`（⛔ 名字）；边 = `port_pairs_` 中**任一端**为 `TlmUnitPacketPort` 的 pair；⛔ 不含代码级转发。
- 三色 DFS；回边 ⇒ 拼节点序列（指针 → 实例名）后 `fail_hard`。
- pass **扫 `port_pairs_` 全量**且**可在 Step 9 之后重跑**（为 json-assembly 的 `on_assembled()` 建 pair 预留）。
- 复用 `classify_endpoint`（⛔ 另起识别逻辑）。
- **跨层环的执行层级 = 本 change 显式选择「文档级禁令 + 登记」**（⛔ 不机判）——
  ADR-X.22 D7 要求实施 change 在「机判拒绝」与「文档级并登记」之间**显式选择**，
  本 change 此前**漏登记该选择**（2026-12-05 内置自检补上）。选择理由：
  ① 机判需要「装配完成」时点 + **端口枚举与 peer 访问能力**
  （`SimplePort::pair` 是 `protected`、无 `getPeer()`；mirror 端口不入 vector）
  ⇒ 两者都是**新 core API**，超出本 change 的装配面范围；
  ② D7 已把跨层环**显式声明为范围外**并归属 X.21 的 D2 change design / 独立 backlog；
  ③ 过渡纪律 = **「嵌套壳 + 跨层回边」组合禁用**，随本节一并登记。
- ⚠️ **本 change 的 per-layer 检测覆盖范围**（可机判部分）：只扫**本层** `port_pairs_`
  ⇒ 自环 / 同层跨实例环 / **嵌套层内**环（内层 factory 各跑一次，经
  `instantiate_ok_` 向上传播）三类**机判拒绝**；跨层回边形成的环**不在**机判面内。

## 7. 所有权

- 入向：接收方拥有，处理完 `release`。
- 出向：一律 `clone_for_split()`；成功转移所有权，失败发送方 `release`。
- `send` 返回 false ⇒ `TlmUnitBoundaryError`。
- 断言形态：`PacketPool::current_usage()` 归零 + ASan 无 UAF/泄漏。

## 8. 与 json-assembly 的接口（本 change 只预留，不实现）

- `on_assembled()` 所建 `PortPair` MUST 经 factory 登记进 `port_pairs_` —— 否则本 change 的环检测看不见钩子接线。
- 本 change 的 pass 可重跑是该要求的前提；json-assembly 落地时只需保证「追加后重跑」。

## 9. 风险与回滚

| # | 风险 | 缓解 |
|:--:|---|---|
| R1 | 类型判定误伤非 TlmUnit 端点 | AC-6 具名回归集 + AC-6b 报错存在性 |
| R2 | 守卫评估点提前 | Task 5 明确「Step 7a 之后」 |
| R3 | latency 检查被去重副本逃逸 | Task 6 的变异用例 |
| R4 | 环检测节点按名字 | 设计 6 钉死指针 |
| R5 | 层数上限与 `MAX_DEPTH` 混谈 | 设计 5 钉死轴名 |

**回滚**：本 change 全部为新增/硬化，单独 revert 回到现状；但 `classify_endpoint` 提取（Task 2）与后续分支（Task 4/5/6/7）应**同 commit** revert，否则出现「已提取但分支未启用」的中间态。

## 10. AC ↔ Task 映射

| AC | Task |
|---|---|
| AC-1 (V-1) | Task 11 |
| AC-2 (V-2) / AC-3 | Task 1 |
| AC-3 (V-3) | Task 4 |
| AC-4 (V-3e) | Task 5 |
| AC-5 (V-3f/V-3g) | Task 7 |
| AC-6 / AC-6b (V-4) | Task 2 / Task 12 |
| AC-7 (V-5) | Task 6 |
| AC-8 (V-6/V-7) / AC-9 (V-8) | Task 9 |
| AC-10 (SU 环检测) | Task 10 |
| AC-11 (层数上限) | Task 7 |
| AC-12 (冻结面) | Task 11（配置键）+ 回归批 |
| AC-13 (wildcard/group) | Task 8 |
| AC-14 (三点可见集) | Task 2 + Task 3 |
