---
name: cpptlm-module-factory-decomposition
priority: P2
phase: phase-12
category: core-impl
type: refactor
状态: "✅ **已批准**（2026-12-26 · user 会话指令「切 planner 起草 objective → 起提案 → 立项」· metis gap 分析已内联完成（6 检查面落盘于本文件六段）· 待 rdd-builder P0 生成 openspec proposal）"
主题: 工程健康度与技术债治理 (Health / Debt Remediation)
依赖: ADR-X.22
来源: 2026-12-25 全量健康检查（`ModuleFactory::instantiateAll` 2706 行 = 全仓最长函数的 6.9 倍）
生成时间: 2026-12-26
---

# cpptlm-module-factory-decomposition: 拆分 `ModuleFactory::instantiateAll` 的 2706 行单体函数

**主题**: 工程健康度与技术债治理 (Health / Debt Remediation)


## 架构依据

### 6.1 实测规模

`src/core/module_factory.cc` 共 **3055 行**，其中：

| 符号 | 位置 | 行数 | 占文件 |
|---|---|---:|---:|
| `ModuleFactory::instantiateAll` | `src/core/module_factory.cc:246` | **2706** | **88.6%** |
| `ModuleFactory::detect_cycle` | `src/core/module_factory.cc:202` | 44 | 1.4% |
| 其它（匿名命名空间辅助 + `validateConfig` 转发等） | — | ~305 | 10% |

⇒ `instantiateAll` 是**全仓最长函数**，且是**第 2 名函数（`parse_canonical_flow_names`，392 行）的 6.9 倍**。

### 6.2 它已经有清晰的内部结构（Step 标记）

该函数**不是一团乱麻** —— 它有 **19 个显式的 `// ===== Step N =====` 分步标记**
（实测行号，按出现顺序）：

| Step | 行 | 职责 | 风险 |
|---|---:|---|---|
| `0` | :307 | JSON Schema 验证（CFG-08） | 低 |
| `0.25` | :321 | CEP 装配期判据（ADR-CEP-09 A + ADR-CEP-08 决策 3/4） | 中 |
| `0.26` | :342 | CEP 实例级装配闸（IAG 族 `[IAG-01]`~`[IAG-08]`） | 中 |
| `0.3` | :463 | 未注册类型预扫描（**位置约束**：必须在插件加载之后） | **高**（注释明写「⛔ 不得移动」） |
| `0.5` | :397 | Hierarchy 树解析（TGMS v4.0 Phase 4.1） | 中 |
| `1` | :417 | 解析变量引用 `${path}` | 低 |
| `1.5` | :515 | 解析 `port_specs` | 低 |
| `2` | :654 | 创建所有模块实例（RAII 持有所有权） | **高**（`transfer` 语义） |
| `3` | :745 | 解析 groups | 低 |
| `4` | :1100 | 实例化 SimModule 内部配置 | 中 |
| `4.5` | :1220 | 触发 `simulate_instantiate` | 中 |
| `4.6` | :1343 | 建立 parent 链（ADR-X.22 D5 / V22-15） | **高** |
| `5.5` | :1665 | B-7 跨层同名歧义登记（ADR-X.22 V22-21）+ D3 唯一性守卫 | **高** |
| `6` | :1855 | 建立连接 | 中 |
| `7a`/`7b` | :2201 前后 | （ChStream 端点准备） | 中 |
| `7c` | :2363 | 创建 PortPairs（SimModule 暴露端口 ↔ 顶层 ChStream 端点） | **高** |
| `7d` | :2718 | TlmUnit 平面守卫 + 装配期环检测（ADR-X.22 D3b / X.21 SU 2026-12-04） | **高** |
| `8` | :~2900 | 自动注册 StatGroup 到 StatsManager | 低 |

⇒ **拆分不需要发明边界** —— 边界**已经写在代码里**了 ⇒ 本 change 是「**把已有的注释边界变成函数边界**」。

### 6.3 为什么这值得做（不只是「行数难看」）

- **可测性**：`instantiateAll` 目前**只能整体测**（给一个 JSON，断言成功/失败）⇒ 单个 Step 的失败路径无法定向测。
- **审查性**：2706 行的 diff 在评审时**必然被放弃细看** ⇒ 违反本仓「oracle→critic 双审」的判据基础。
- **已知重复**：Step 内有 **5 处重复的 `conn.value("latency", 0)`**
  （`:1283` / `:1356` / `:2234` / `:2711` + `src/core/connection_resolver.cc:42`）⇒ 单体函数内的复制粘贴。
- **已知耦合**：Step 0.3 的注释明写「**⛔ 不得移动**」（必须在插件加载之后）· Step 2 的 RAII `transfer` 语义
  （注释明写「防 Step 4.5 异常路径 (line 379-382 return false) → SimObject 孤儿泄漏」）
  ⇒ 这些是**拆分时最容易踩的坑**，也正是「单体函数」最危险的成因。

### 6.4 边界约束（既有真源）

- `include/core/AGENTS.md`：「`module_factory.hh` — 双注册表, instantiateAll, StreamAdapter 注入」
  +「`module_factory.hh` 中 `stream_adapters_` / `ch_initiator_ports_` / `ch_target_ports_` 成员由 **Step 7** 注入阶段使用」
  ⇒ **Step 7 的成员归属**是既有约定，拆分须保持。
- `include/core/AGENTS.md` §注意事项：「**Step 7c**（`cpptlm-simmodule-exposed-port-wiring` / ADR-X.15）：
  `src/core/module_factory.cc` 新增**隔离连接阶段**……失败一律硬错误」
  ⇒ Step 7c 是**独立的一步**，天然是独立的函数。
- `ADR-X.22 D3` / `D3b` / `D5` / `V22-15` / `V22-21` 的判据载体**在 Step 4.6 / 5.5 / 7d** ⇒ 拆出来的函数**必须保持判据语义**。

## 范围

- **In-Scope**：
  1. 把 `instantiateAll` 按**既有的 19 个 Step 标记**切成**私有成员函数**（或匿名命名空间内的自由函数 + 一个
     显式的装配上下文结构体）。
  2. 引入一个**装配上下文结构体**（承载跨 Step 共享的局部状态：`object_instances` · `module_instances` ·
     `port_specs` · `ch_adapters` · `ch_req_out` · `ch_initiator_ports_` · `ch_target_ports_` ·
     `stream_adapters_` · `ambiguous_names` · `seen_connections` · `connection_latencies` 等）
     ⇒ **避免把 15+ 个局部变量变成 15+ 个函数参数**。
  3. **5 处重复的 `conn.value("latency", 0)`** 收敛为一个**具名 helper**（如 `connection_latency(conn)`），
     与 `connection_resolver.cc:42` 共用 ⇒ **单一真源**。
  4. 拆分后 **`instantiateAll` ≤ 800 行**（本仓客观标尺）。
- **Out-Scope**：
  - ⛔ **不改任何 Step 的判据语义**（ADR-CEP-09 / ADR-CEP-08 / ADR-X.22 / ADR-X.15 / CFG-08 逐条不变）。
  - ⛔ **不改 Step 的执行顺序**（尤其 Step 0.3 的「插件加载之后」约束与 Step 2 的 RAII `transfer` 时机）。
  - ⛔ **不改 `include/module_factory.hh` 的公开签名**（`instantiateAll` 的签名不变；
    ⛔ 私有成员函数是**新增**，不改既有公开面）。
  - ⛔ **不重构 `DGpuBoard` 的 4 条同形 MMIO 路径**（不同文件面；但 ⛔ 同属 backlog，见 objective §11）。
  - ⛔ **不改 `src/core/module_factory_validate.cc` 的 `validateConfig`**（独立文件，独立 change 候选）。
  - ⛔ **不改 `include/abi/`**。

## Why

**不做的代价**：① `instantiateAll` 是**装配面的唯一入口** ⇒ 所有拓扑配置的正确性都压在一个 2706 行的函数上；
② 它**不可定向测试** ⇒ Step 0.26（IAG 闸）/ 5.5（D3 唯一性守卫）/ 7d（环检测）任一逻辑改动，
只能靠**整个拓扑跑一遍**来验证 ⇒ 评审成本极高；③ 新人（或 agent）改它时**必须先读 2706 行**才能定位
⇒ 实际产出是「不敢改」；④ 5 处重复的 latency 提取是单体函数内的**复制粘贴**（`cpptlm-compiler-warning-gate`
实测到的 `conn.value("latency", 0)` 重复点）。

**为什么「按已有 Step 标记切」而不是「重新设计装配流程」**：Step 边界**已经是代码事实**，
且每个 Step 的注释都写明了它的**契约与位置约束** ⇒ 拆分是**纯结构变更**（可判为「零行为变更」）；
⇒ 而重新设计装配流程会改判据语义 ⇒ 越权 + 高风险 ⇒ 否决。

**为什么引入「装配上下文结构体」而不是「15 个函数参数」**：参数爆炸会让每个 Step 函数的签名
比函数体还长 ⇒ 反而更难读。⇒ 一个**显式的上下文结构体**把「跨 Step 共享状态」集中在**一处可见的地方**，
且让 Step 函数变成**无参或近无参**（⇒ 极易测）。

**为什么把 latency 提取收敛成 helper**：它是 5 处复制的**同一语义** ⇒ 单一真源 ⇒ 改一次即改全部。

**为什么放在 W3（最后）**：① 它改 `src/core/module_factory.cc`，与 C3（警告门禁）**同文件面** ⇒ 必须 C3 先；
② 它是**纯重构** ⇒ 价值在于「后续可维护」，而**前面的 change 都在消真实缺陷** ⇒ 优先级靠后。

**为什么 `instantiateAll` 的目标行数是 800 而不是更小**：拆成 19 个 Step 函数后，主函数只剩
「按序调用 19 个 Step」+ 少量共享控制流 ⇒ 天然落在 100~300 行。⇒ **800 是宽松上界**，
⇒ AC-1 用它做判据是为了留余量（⛔ 不得把目标定成「刚好 800」）。

## What Changes

| # | 变更 | 位置 | 约束 |
|:--:|---|---|---|
| 1 | 引入装配上下文结构体 | `src/core/module_factory.cc`（匿名命名空间） | 承载全部跨 Step 共享状态；**不引入新的公开头**（⛔ 不加 `include/` 里的新公开 API） |
| 2 | 19 个 Step 各切成**一个私有成员函数** | `src/core/module_factory.cc` | 函数名**体现 Step 号**（如 `step2_create_instances`）⇒ 便于对照 diff |
| 3 | `instantiateAll` 退化为「按序调用 + 共享控制流」 | `src/core/module_factory.cc:246` | ≤ 800 行；**Step 顺序逐条不变** |
| 4 | latency 提取收敛为具名 helper | `src/core/module_factory.cc`（5 处）+ `src/core/connection_resolver.cc:42` | **6 处共用一个 helper**；⛔ 不得改语义（默认 0） |
| 5 | 头文件**新增私有成员声明** | `include/core/module_factory.hh` | 只**新增**私有成员；⛔ **公开签名零变更** |
| 6 | 关键 Step 的**定向测试** | `test/test_module_factory_*.cc`（新增/扩展） | 至少覆盖：Step 0.3（未注册类型预扫描）· Step 5.5（D3 唯一性守卫）· Step 7d（环检测）的失败路径 |

**第 2 项的执行顺序要求**（⚠️ 风险控制）：**先搬后改** —— 每个 Step 单独搬一次、每次搬完即编译+测试通过
⇒ ⛔ **不得一次性搬 19 个**（那是不可评审的大 diff）。

**第 5 项的边界**：私有成员函数需要访问 `ModuleFactory` 的私有成员 ⇒ 声明放头文件的 private 区
⇒ 这**改变了头文件** ⇒ 但**公开面零变化** ⇒ ABI 影响：无（本仓是静态库 + 显式导出 ABI 由
`include/abi/cpptlm_emulator.h` 管）⇒ ⛔ 仍须 AC-6 复核。

## 关键场景

- **S1 行数与 Step 拆分**：GIVEN `ModuleFactory::instantiateAll` 现为 2706 行，WHEN 按 19 个既有 Step 标记拆成私有成员函数 + 装配上下文结构体，THEN `awk` 统计主函数 ≤ 800 行，且函数名含 Step 号的函数数 = 19（每个 Step 标记可映射到一个函数）。
- **S2 Step 顺序与位置约束不变**：GIVEN 拆分前后的两份源码，WHEN 抽取 Step 编号调用序列比对，THEN 逐条相等；Step 0.3（插件加载之后）与 Step 2 的 RAII `transfer` 时机不被移动。
- **S3 行为零变更对账**：GIVEN 拆分前后全量与拓扑配置，WHEN 跑 ctest 与逐拓扑实例化，THEN 通过集 / 失败集完全相等、`cpptlm_tests` case 数 / assertion 数完全相等、全部 `configs/*.json` 的实例化结果（成功/失败 + 实例名集合）逐条相等。
- **S4 latency helper 与公开面零变更**：GIVEN 6 处重复的 `conn.value("latency", 0)`，WHEN 收敛为具名 helper，THEN `module_factory.cc` 中该写法 0 命中、`connection_resolver.cc:42` 共用同一 helper，且 `git diff -- include/core/module_factory.hh` 仅新增私有成员（公开签名零变更）。
- **S5 定向测试与分步可评审**：GIVEN 拆分后的关键 Step，WHEN 补测试并查 git 历史，THEN ≥3 个 TEST_CASE 覆盖 Step 0.3 / 5.5 / 7d 失败路径且 ctest Passed、构建零错误零新增 warning、`include/abi/` 与冻结面零 diff、每条 commit 改动行数 ≤400 且粒度 ≤1 Step。

## Acceptance

- [ ] **AC-1**：`instantiateAll` ≤ **800 行** —— 取数：`awk '/bool ModuleFactory::instantiateAll/,/^}/' src/core/module_factory.cc | wc -l` ≤ 800。
- [ ] **AC-2**：**19 个 Step 全部有独立函数** —— 取数：函数名含 Step 号的私有成员函数数量 **= 19**
      （或 ≥19，且每个既有 Step 标记都能映射到一个函数）。
- [ ] **AC-3**：**Step 顺序逐条不变** —— 取数：拆分后的调用序列与拆分前的 Step 标记顺序**逐条相等**
      （由验收脚本从两个版本分别抽取 Step 编号序列做比对，⛔ 差集非空 ⇒ 判失败）。
- [ ] **AC-4**：**行为零变更** —— 取数：
      ① 全量 ctest 的**通过条目集合与失败条目集合**与拆分前**完全相等**（不只是「无新增失败」）；
      ② `cpptlm_tests` 的**总 case 数 / assertion 数**与拆分前**完全相等**；
      ③ 全部 `configs/*.json` 拓扑的**实例化结果**（成功/失败 + 实例名集合）逐条相等。
- [ ] **AC-5**：**latency 提取单一真源** —— 取数：`grep -rc 'conn.value("latency", 0)' src/core/module_factory.cc` == **0**
      （改为 helper 调用）；且 `src/core/connection_resolver.cc:42` 也走同一 helper。
- [ ] **AC-6**：**公开面零变更** —— 取数：`git diff -- include/core/module_factory.hh` 的改动**只有新增私有成员**
      （⛔ 公开方法签名 / 公开成员变量 / 继承关系零变更 —— 由 diff 逐行确认）。
- [ ] **AC-7**：**定向测试已补** —— 取数：新增/扩展的测试文件里存在 **≥3 个**针对
      Step 0.3 / 5.5 / 7d 失败路径的 TEST_CASE，且 `ctest -R` 对应条目为 **Passed**。
- [ ] **AC-8**：**编译零错误且零新增警告** —— 取数：全量构建 rc=0，且
      `grep -c 'warning:'` ≤ 拆分前的条数（⛔ 不得新增 warning 类）。
- [ ] **AC-9**：**ABI 零 diff** —— 取数：`git diff --name-only | grep 'include/abi/'` 输出为空。
- [ ] **AC-10**：**冻结面零 diff** —— 取数：`git diff --name-only | grep 'pcie_endpoint_tlm.h\|cpptlm_emulator.h'` 输出为空。
- [ ] **AC-11**：**每步可评审** —— 取数：git 历史中本 change 的提交**粒度 ≤ 1 个 Step**
      （⛔ 不得出现「一次搬 19 个 Step」的巨型提交 —— 取数：`git log --stat` 的每条 commit 改动行数 ≤ 400）。

## Capabilities

- **新增**：
  - **装配面的可定向测试能力** —— 单个 Step 的失败路径首次可独立验证。
  - **装配上下文的显式结构** —— 跨 Step 共享状态从「15+ 个局部变量」变为「一处可见的状态载体」。
- **恢复**：
  - **装配逻辑的可评审性** —— Step 级 diff 可被逐段审（此前 2706 行的 diff 实质被放弃细看）。
  - **latency 语义的单一真源** —— 6 处复制的提取逻辑归一。
- **不新增**：任何运行时能力（**纯结构重构**，判据语义零变更）。

## Impact

- **正面**：
  - `instantiateAll` 2706 → ≤800 行，19 个 Step 各自成为**可命名、可定位、可定向测**的单元。
  - 装配面（所有拓扑配置的入口）的**变更风险显著下降** ⇒ 后续 dGPU / CEP 的装配改动更安全。
  - 5 处（+1 处跨文件）重复的 latency 提取归一。
- **负面 / 风险**：
  - **这是本仓工程量最大、回归风险最高的 change** ⇒ ⚠️ 三条硬约束：
    ① **先搬后改、一次一个 Step**（AC-11 把「每步可评审」变成机判）；
    ② **行为零变更**（AC-4 用「通过集 + 失败集 + case 数 + assertion 数 + 全部拓扑实例化结果」五重比对，
    比「无新增失败」强得多）；
    ③ **Step 位置约束不得动**（Step 0.3 的「插件加载之后」· Step 2 的 RAII `transfer` 时机 —— 这两条是
    注释里明写的「⛔ 不得移动」，拆分时最容易踩）。
  - **装配上下文结构体**会引入一个新的「胖状态」载体 ⇒ 若字段设计不当，后续 Step 会继续往里加字段
    ⇒ AC-2 要求每个 Step 有独立函数 ⇒ **状态与行为分离**，防止退化成新的单体。
  - **工期**：19 个 Step ⇒ 19+ 次「搬 + 编译 + 测试」的循环 ⇒ **不适合在赶工窗口做** ⇒ 排在 W3 末位。
- **影响面**：`src/core/module_factory.cc`（结构重排）· `include/core/module_factory.hh`（**只新增私有成员**）·
  `src/core/connection_resolver.cc`（1 处 helper 共用）· `test/`（定向测试）。
  **零公开 API 变更** · **零 ABI 变更** · **零判据语义变更**。
