# ADR-X.23: 端口所有权与生命周期契约（`PortManager` 自建端口归属 + 端口寿命边界）

## Status

2026-12-07 · oracle 2 轮（REJECT → APPROVE）· critic 1 轮（APPROVE_WITH_CONDITIONS · mergeable yes · 0 BLOCKER）· findings 逐条处置 · 审稿报告 `.rddf/reviews/ADR-X.23.md` · V23-1~V23-9 判据随 `cpptlm-port-manager-ownership-lifetime` 归档回填（2026-12-07）— Accepted

> ⚠️ **状态行书写约束**（机械闸 `scripts/docs/gen_adr_index.py`）：状态源 = `## Status` 之后首个非空行，判定取该行中词表命中的**最后一个** ⇒ 状态词必须放在行尾；后续说明不得再出现 `Accepted`/`Proposed`/`已签发`/`已实施`/`已确认`/`起草中`/`部分实施`/`提案`/`待确认` 等词。

## Metadata

- **Author**: architect（build agent · architect mode）
- **Parent**: 无（新增决策）。承接 `ADR-X.21`（D1 `connections[]` + D7「端口声明 = 类型级 C++」+ mirror 纪律）与 `ADR-X.22`（D1「`TlmUnit` 禁 `add*Port`」+ D7 图模型口径 + B-* 缺口表）。
- **关联 change**: `backlog: cpptlm-port-manager-ownership-lifetime`（planner 已于 2026-12-07 起草 improvement，`.rddf/improvements/cpptlm-port-manager-ownership-lifetime.md`；本文为其前置，⛔ 不含实施）。
- **AC 映射**: V23-1~V23-8 为前瞻判据；立项后回填 change AC 编号。
- **审稿报告**: `.rddf/reviews/ADR-X.23.md`（oracle → critic；审查者只读，由 architect 誊写）。
- **序号说明**: `ADR-X.15`~`ADR-X.22` 均已占；本 ADR 取 `X.23`（不重编号）。
- **范围外**: 环检测方向语义（F-1）**不**在本 ADR —— 落 `ADR-X.22` / `ADR-X.18` / `ADR-X.21` 的 `## Status Update`（另案）。

---

## Context（背景与问题）

### 事实基础（读码 + 实测，2026-12-07）

| # | 事实 | 位置 |
|---|---|---|
| F-1 | `PortManager::add{Up,Down}streamPort` 用**裸 `new`** 创建端口对象，并 push 进**裸指针** vector；全类**无析构函数** | `include/core/port_manager.hh:154-155,162-193` |
| F-2 | 既有设计声明：「`PortManager` 是**非拥有型注册表**（无析构函数, 已存在的事实）」；`mirrorExisting*` **确实不入** vector（只扩展查找能力，调用方保证被 mirror 指针生命周期 ≥ 此 `PortManager`） | `include/core/port_manager.hh:196-206` |
| F-3 | ⇒ **两种所有权模型共存于同一无析构的类**：自建端口（工厂方法，**无属主**）+ mirror 端口（外部拥有）⇒ 自建端口**永不释放** | 同上 |
| F-4 | ASan 实测（本地 `build-asan`，Debug + `-fsanitize=address`）：`[tlm_unit]`（CI 同款过滤）⇒ **rc=1（LSan 红）**，泄漏 **1808 B / 8 处 / 2 块**（根因 = `addUpstreamPort`）；`[simmodule]` ⇒ **rc=23**，泄漏 **62560 B / 1260 处 / 23 块**，其中 **19 块**根因 = `addDownstreamPort`(`:187`) / `addUpstreamPort`(`:170`)，**4 块**根因 = `initiate_tick`（F-14） | 本地实测 2026-12-07（`ASAN_OPTIONS=detect_leaks=1`） |
| F-5 | CI 的 ASan 腿**已存在**（matrix `use-asan:[OFF,ON]`）且**未**设 `ASAN_OPTIONS` ⇒ 默认 LSan 检出泄漏即非零退出；ctest 已注册 `tlm_unit_kernel` = `cpptlm_tests "[tlm_unit]"` ⇒ **该腿今天为红** | `.github/workflows/ci.yml:21,25-27,80,87-88`；`test/CMakeLists.txt:1161` |
| F-6 | `TlmUnit` 派生类**必须**用 `mirrorExisting*`（`ADR-X.21` D7 / `ADR-X.22` D1 ⛔ 禁 `add{Up,Down}streamPort`）⇒ **TlmUnit 装配面无本缺陷**（成员端口归单元） | `include/core/port_manager.hh:200-206`；`ADR-X.21` D7 |
| F-7 | `get{Up,Down}streamPorts()` 返回 `const std::vector<T*>&`（对内部存储的引用）；`topology_dumper` 3 处以 `for (auto* p : ...)` 遍历 ⇒ 改**元素类型**即公开签名变更 + 编译破坏 | `include/core/port_manager.hh:229-230`；`include/utils/topology_dumper.hh:58,165,208` |
| F-8 | `docs-archived/` 41 份 `.cc/.hh` 用 `getDownstreamPorts()[i]`，但 **CMake 不引用 `docs-archived`** ⇒ **不进编译** ⇒ 非编译破坏点 | `docs-archived/dead-code-headers-2026-04-14/*.hh`；根 `CMakeLists.txt` 无该路径 |
| F-9 | 全仓**无** `PortManager` 按值声明 / 拷贝 / 移动（`test/` 零命中；`sim_module.hh:185-195`、`topology_dumper.hh:57,207` 只取引用）⇒ 可显式 `= delete` | `include/core/sim_module.hh:185-195`；`include/utils/topology_dumper.hh:57,207` |
| F-10 | `PortManager` 是 `SimObject` 的 `std::unique_ptr` 成员（懒建）⇒ 「`PortManager` 持有」≡「模块持有」 | `include/core/sim_object.hh:76,244-247` |
| F-11 | 生命周期顺序：`SimModule::internal_factory` 是 `unique_ptr` 成员 ⇒ 嵌套工厂 / 实例 / 端口寿命 = 父模块寿命；`~ModuleFactory` **函数体**先 `instances.clear()`（删 `SimObject` ⇒ 其 `PortManager` 析构 ⇒ 端口释放），而 `port_pairs_` 是**成员**（后析构）⇒ 端口先死、`PortPair` 短暂持悬垂 `SimplePort*`；`PortPair` **无析构**（仅 2 裸指针）⇒ teardown 期**不解引用** | `include/core/sim_module.hh:53`；`src/core/module_factory.cc:110-140`；`include/core/simple_port.hh:46-55` |
| F-12 | `ModuleGroup::unregisterInstance`（会 `delete` 实例）**无任何生产调用点** ⇒ double-free 面为 **latent**（`ADR-X.22` B-4 同源） | `include/utils/module_group.hh:32-38`（仅定义）；全仓零调用 |
| F-13 | `add*Port` 同标签**静默覆盖**（`upstream_map[label] = port`）⇒ 被覆盖端口仍在 vector（标签不可达但对象存活）⇒ 加属主后**不产生**提前释放 | `include/core/port_manager.hh:173,190,205` |
| F-14 | `[simmodule]` 泄漏含**另一根因**：`SimObject::initiate_tick` ⇒ `event_queue->schedule(new TickEvent(this), 1)`，而 `EventQueue` **不 delete** `TickEvent` ⇒ 与本缺陷**不同根因**，须分域记账（PoC 已有 P-5.6 观察项） | `include/core/sim_object.hh:112`；`include/core/event_queue.hh`；`test/test_tlm_unit_poc_topology.cc:1055` |
| F-15 | 9 份仓库配置使用 `outputs`/`inputs`（exposed ⇒ Step 7c ⇒ `add*Port`）⇒ 本缺陷是**生产路径常态**，非边缘情形 | `configs/cep_mesh_e2e.json` 等（`grep -rl '"outputs"' configs/ examples/` = 9） |
| F-16 | `add{Up,Down}streamPort` 是**模板**方法（`Owner` 可变）⇒ 属主 vector 的元素类型**不能**是 `UpstreamPort<Owner>` / `DownstreamPort<Owner>` 实例 ⇒ 必须是**基类** `unique_ptr<SlavePort>` / `unique_ptr<MasterPort>`；`SimplePort` 有**虚析构** ⇒ 类型擦除删除安全 | `include/core/port_manager.hh:18,78`（`struct UpstreamPort : public SlavePort` / `DownstreamPort : public MasterPort`）；`include/core/simple_port.hh:40`（`virtual ~SimplePort() = default`）；`include/core/slave_port.hh:59`、`include/core/master_port.hh:69` |
| F-17 | 端口内部的 VC 缓冲是 `std::queue<Packet*>` ⇒ 端口析构只毁**队列结构**、**不释放**元素 ⇒ VC 内残留 `Packet*` 属**第三类根因**（与 F-3 无关） | `include/core/virtual_channel.hh:14,57` |
| F-18 | 测试侧存在**裸 `new PortPair`**（其余测试用 `make_unique`）⇒ 测试自身泄漏，非生产根因 | `test/test_stats_accuracy.cc:25` |
| F-19 | Step 6 通用路径建 pair **无** `isBound()` 守卫（仅 TlmUnit Packet 路径 `:1728-1733` 与 Step 7c 有）⇒ 同一端口可被**两个** pair 绑定、第二次 `bind()` 静默覆盖 ⇒ 第一个 pair 成「孤儿」但仍在 `port_pairs_`、仍被环检测读 ⇒ 属主只释放一次（**无** double-free） | `src/core/module_factory.cc:993-1004` vs `:1728-1733` |
| F-20 | **全量** Catch2（Debug+ASan）实测 **1 个 `heap-buffer-overflow`**：`std::memcpy(&val, backing_view_ + addr, ...)` 读**未注入**的 backing ⇒ 栈 = `test_vram_controller_tlm.cc:167` ← `VramControllerTLM::tick()` ← `MemoryTLM::tick()` ⇒ **测试侧缺陷**（未注入 backing 即 tick），与端口所有权**无关**；⚠️ **ctest 未注册任何 vram 测试**（`grep -n vram test/CMakeLists.txt` 为空 ⇒ 该 overflow **不进 CI**）⇒ **CI 的 ASan 腿只**因泄漏红 | `include/tlm_legacy/memory_tlm.hh:319`；`include/tlm_legacy/vram_controller_tlm.hh:205`；`test/test_vram_controller_tlm.cc:150,167` |

### 问题

`PortManager` 把「非拥有注册表」（mirror 面）与「拥有型工厂方法」（自建面）混在**同一个无析构函数的类**里（F-1/F-2/F-3）⇒ 自建端口永不释放 ⇒ 泄漏随每次装配累积（F-4/F-15）⇒ **CI 的 Debug+ASan 腿今天为红**（F-5）⇒ 「以 ASan 作绿门」这一既有目标被这一处**既存**缺陷卡住。

⚠️ 但**不能简单加析构 `delete`**：F-2/F-6 的既有设计声明与 `ADR-X.21` D7 的 mirror 纪律要求 mirror 端口**外部拥有** ⇒ 一次性 `delete` 全部端口会**误删外部拥有的端口**（直接 UAF）。⇒ 需要一个能**区分两类端口**的归属模型，且**不改变**对外 getter 签名（F-7/F-8 ⇒ 编译破坏面可做到 0）。

另有一条**反向约束**：一旦端口有了属主，端口寿命 = 模块寿命 ⇒ F-11 的 teardown 顺序让 `port_pairs_` 在成员析构前短暂持有悬垂指针 ⇒ 「泄漏」被**升级**为「潜在 UAF」⇒ 归属模型的验收判据**必须**同时覆盖 UAF，⛔ 不得只断言 0 泄漏。

---

## Decision（决策）

**D1 — `PortManager` 自持「自建端口」；`mirrorExisting*` 端口仍**不入**属主。**
`add{Up,Down}streamPort` 创建的端口由该 `PortManager` 持有并在其析构时释放；`mirrorExisting{Downstream,Upstream}Port` 注册的端口**仍由外部拥有**（调用方保证生命周期 ≥ 该 `PortManager`），**语义零变更**（F-2/F-5/F-6）。⇒ 两类端口的所有权**在类型上可区分**，不靠调用点记忆。

**D2 — 归属实现 = 双 vector；对外签名零变更。**
新增 `std::vector<std::unique_ptr<T>>` 作**属主**，既有 `std::vector<T*>` 保留为**只读视图**；`get{Up,Down}streamPorts()` / `get{Up,Down}streamPort(id)` 签名**一字不改**（F-7）。**不变量：视图与属主同长同序** ⇒ `id` 索引语义不变 ⇒ `topology_dumper`（3 处）与 6 个 `add*Port` 调用点**零 diff**（F-7/F-8）。
⚠️ **属主元素类型 = 基类**（F-16）：属主 vector 的元素类型**必须**是 `std::unique_ptr<SlavePort>` / `std::unique_ptr<MasterPort>`，⛔ **不是** `UpstreamPort<Owner>` / `DownstreamPort<Owner>` 的模板实例 ⇒ ① `add*Port` 是**模板**方法（`Owner` 可变），模板实例化类型在类作用域**不可用**；② 一个 `PortManager` 因此可同时持有**不同 `Owner`** 的端口；③ 删除走 `SimplePort` 的**虚析构**（F-16）⇒ 类型擦除安全。

**D3 — `PortManager` 显式 `= delete` 拷贝与移动。**
「属主唯一」从「无人拷贝」的**隐式事实**（F-9）升为**编译期事实**。

**D4 — 端口寿命边界 = 属主模块寿命；新增 teardown 不变量。**
`PortManager` 随 `SimObject` 析构 ⇒ 端口随之释放（F-10/F-11）。**新不变量**：模块析构后，⛔ 任何代码**不得解引用**指向其端口的 `PortPair` 或对端 `SimplePort*`（F-11 的 teardown 顺序允许「短暂悬垂」，但**禁止解引用**）。
⚠️ **新增的寿命收缩**：`SimModule::getInternal{Input,Output}Port()`（`include/core/sim_module.hh:182-196`）返回的指针，今天「随工厂长存」，改后寿命 = **内层模块寿命**（**仅**对 `add*Port` 创建的端口；mirror 的 ChStream 端口属工厂 `ch_*_ports_`，**不受影响**）⇒ 调用方**不得**缓存该指针越过内层模块寿命（V23-8）。

**D5 — mirror 面语义零变更。**
`mirrorExisting*` 的注册行为、查找行为、生命周期责任**全部不变**（F-2/F-6）；本 ADR **不**修也不恶化 `ADR-X.22` B-1（mirror 端口不入 vector ⇒ `topology_dumper` 看不见 TlmUnit Packet 连接）。

**D6 — 既有 `P0 D.1` 注释必须改写。**
加属主后「`PortManager` 是非拥有型注册表（无析构函数, 已存在的事实）」成为**假陈述**（而它正是后人判断 mirror 端口归属的依据）⇒ 改为「**非拥有型仅就 mirror 面成立**；自建端口由本类持有」。

**D7 — 验收口径按根因分域（4 类泄漏 + 1 类 ASan 错误）。**
本 ADR 的泄漏判据只覆盖 **F-3 作用域**（`add*Port` 创建的端口对象及其容器**结构**）；其余根因**独立记账**、⛔ 不得混记、⛔ 不得以「整体 0 泄漏」作判据（否则判据不可达成 ⇒ 长期红灯）：

| 类 | 根因 | 归属 |
|:--:|---|---|
| ① **F-3 作用域** | `add*Port` 创建的端口对象 + 其容器**结构** | **本 ADR**（判据 = 归零） |
| ② F-14 | `EventQueue` 不 delete `TickEvent`（`include/core/event_queue.hh` + `include/core/sim_object.hh:112`）⇒ **无界**泄漏（每 tick 一个） | 独立 backlog **`cpptlm-eventqueue-tickevent-ownership`**（具名） |
| ③ F-17 | VC 队列内残留 `Packet*`（`include/core/virtual_channel.hh:14,57`）⇒ 端口析构只毁结构不释放元素 | 独立 backlog（**具名待 planner 立项**） |
| ④ F-18 | 测试侧裸 `new PortPair`（`test/test_stats_accuracy.cc:25`） | 测试自身（独立修） |
| ⑤ F-20 | **ASan 错误类**（非泄漏）：测试侧 `heap-buffer-overflow`（**测试侧缺陷** · 实测入口 `test/test_vram_controller_tlm.cc:167` → `MemoryTLM::tick()` 的 memcpy 读；ADR 原锚点 `include/tlm/memory_tlm.hh:319` = **读形式** `std::memcpy(&val, backing_view_ + addr, ...)` → 现路径 `include/tlm_legacy/memory_tlm.hh:319`（**行号未变**）· ⚠ 该行位于 `backing_view_ != nullptr` 分支内 ⇒ 「未注入 backing 即 tick」**不经**该行 ⇒ **精确溢出点未复核**，⛔ 不得作当前可复现证据） | 测试自身（独立修）；**不进 CI**（ctest 未注册 vram 测试） |

⛔ **类②③ 不纳入本 ADR**：根因与修法无耦合（事件面与端口面不相交）；纳入会把 `event_queue.hh`（被 `sim_object.hh` / `sim_core.hh` 全量 include）拉进改动面 ⇒ 与 D8「局部可逆」冲突；且类② 的判据（**全量** 0 泄漏 + 事件语义不变）与本 ADR 的判据**不同层** ⇒ 塞进来会让 V23-1/V23-6 的可达性依赖它。
⚠️ **类⑤ 是 ASan「错误」而非「泄漏」** ⇒ 判据形态不同：全量 ASan 一旦命中错误即 abort，**LSan 不产出泄漏报告**（实测：全量跑时泄漏块 = 0，因 overflow 先命中）⇒ ⇒ **泄漏判据（V23-1/V23-6）必须在「不含类⑤ 的过滤集」上取**（分组过滤），而「0 UAF / 不新增 ASan 错误」用**全量**（V23-4）。这是判据的**可达成性约束**，⛔ 不得写成「全量同时 0 错误且 0 泄漏」。

**D8 — 范围与冻结。**
⛔ 不改 `ADR-X.21` D1~D8 / `ADR-X.22` D1~D8 正文；⛔ 不改 `get{Up,Down}streamPorts()` 签名；⛔ 不修 `ModuleGroup::unregisterInstance`（F-12，latent）；⛔ 不修 `EventQueue`（F-14，独立 backlog）；⛔ 不动 `ADR-X.22` B-1（D5）。

---

## 选项对比

| 选项 | 结论 | 理由 |
|---|---|---|
| **A. `PortManager` 自持自建端口（双 vector：属主 `unique_ptr` + 只读视图 `T*`）** | ✅ **采用** | 局部（只改 `port_manager.hh` 一个文件）；对外签名零变更 ⇒ 编译破坏面 **0**（F-7/F-8）；mirror 面语义零变更 ⇒ 不违 `ADR-X.21` D7；「属主唯一」可 `= delete` 固化为编译期事实（F-9） |
| **B. 由属主模块自持（`SimObject` 加 `owned_ports_`）** | ❌ 不采用 | 被 A **严格支配**：`PortManager` 本就是 `SimObject` 的 `unique_ptr` 成员（F-10）⇒ 归属语义等价；B 额外触及 `SimObject` 公共头 + 改 6 个 `add*Port` 调用点 + 移除 `PortManager` 的创建能力（API 破坏） |
| **C. 保留「非拥有型注册表」，改由 `ModuleFactory` 持有端口** | ❌ 不采用 | 属主从「模块」漂到「工厂」⇒ 端口寿命与模块寿命解耦 ⇒ 违背 F-11 的嵌套寿命结构；且工厂需维护与 `PortManager` 视图重复的端口列表（两处真源） |
| **D. 只加析构、`delete` 全部端口** | ❌ 不采用 | 会**误删外部拥有的 mirror 端口**（F-2/F-6）⇒ 违反 `ADR-X.21` D7 的 mirror 纪律 ⇒ 直接 UAF |
| **E. 接受为已接受债务 + ASan 抑制** | ❌ 不采用 | CI 的 ASan 腿**今天为红**（F-5）⇒ 抑制 = 抹掉唯一剩余信号；「以 ASan 作绿门」是本仓既有目标 ⇒ 债务化代价高于修法成本 |

---

## Consequences（后果 / 代价）

### 正面

- 自建端口随属主模块析构释放 ⇒ F-3 作用域泄漏归零 ⇒ CI 的 Debug+ASan 腿**可作绿门**（F-4/F-5）。
- 编译破坏面 **0**（F-7/F-8）⇒ 回归成本只来自行为面，不来自编译面。
- 归属模型由「隐式事实」升为「编译期事实」（D3）；两类端口的所有权**在类型上可区分**（D1）。
- teardown 不变量显式化（D4）⇒ 后续任何析构顺序改动都有判据可依。

### 负面 / 代价

- `PortManager` 多两个 vector ⇒ 每端口多一次间接 + 一份 `unique_ptr` 控制块（构造期一次性成本）。
- 「视图与属主同长同序」是**须维护的不变量**（D2）⇒ 由 `add*Port` 单点封装（机器不可绕过），但代码审查仍需留意是否绕过封装直接 push。
- `= delete` 拷贝/移动（D3）⇒ 若将来需要拷贝 `PortManager`，须显式设计复制语义（当前无需求，F-9）。
- **已接受债务**：D7 的类②③④（F-14 `EventQueue`/`TickEvent` · F-17 VC 残留 `Packet*` · F-18 测试侧裸 `new PortPair`）**不在本 ADR 范围** ⇒ 全量泄漏数**不会**因本 ADR 归零；判据必须按 F-3 作用域取（D7 / V23-6）。
- **已接受债务**：F-12（`unregisterInstance` 的 `delete`）为 latent 面，本 ADR 不修 ⇒ 若将来启用该路径，须先补 D4 不变量的机械校验（V23-9）。
- **已知既存债务（登记，不修）**：F-19 —— Step 6 通用路径建 pair **无** `isBound()` 守卫 ⇒ 同一端口可被**两个** pair 绑定、第二次 `bind()` 静默覆盖 ⇒ 第一个 pair 成「孤儿」但仍在 `port_pairs_`、仍被环检测读 ⇒ 属主只释放一次（**无** double-free）⇒ 归属改动**不新增**该风险，但**不修**它（修它属装配面纪律，归 `ADR-X.22` B-* 族）。

### 风险

| # | 风险 | 缓解 |
|---|---|---|
| R1 | 加属主把「泄漏」升级为「UAF」（端口先死、`port_pairs_` 后死） | D4 不变量 + V23-4（ASan 0 UAF）+ F-11 顺序核验 |
| R2 | 视图与属主失同步 ⇒ `id` 索引错位 | D2 不变量 + 单点封装（`add*Port` 唯一 push 点）+ V23-2 |
| R3 | 误删外部拥有的 mirror 端口 | D1/D5（mirror 不入属主）+ V23-3 |
| R4 | 端口析构时机变化 ⇒ 既有配置行为漂移 | V23-5（5 份具名配置 rc=0）+ 全量回归 |
| R5 | 判据写成「整体 0 泄漏」⇒ 被 F-14 卡住不可达成 ⇒ 长期红灯 | D7 分域 + V23-6 |

### 回滚路径

D1~D3 为**局部可逆**（改动集中在 `include/core/port_manager.hh` 一个文件）⇒ 单独 revert 即回到现状（回到泄漏态）；D4~D8 为注释、判据与范围声明，无运行时影响。⇒ **不与既有 ChStream 路径共享可回滚单元**，可独立 revert，无数据迁移。

---

## Verification（可勾选验收判据）

> **判据回填（2026-12-07 · architect）**：依据 `cpptlm-port-manager-ownership-lifetime` 归档验收（`.rddf/reviews/cpptlm-port-manager-ownership-lifetime-verify.md`，18/18 AC PASS，route=archive-ready）与 change 的 `leak-audit.md`。映射：**V23-1 ← AC-1/AC-11**（`[tlm_unit]` ASan 92 cases/972 assertions 全绿、零 LSan ⇒ 原 1808 B/8 处归零）· **V23-2 ← AC-2**（视图/属主逐位地址相等 + 跨 Owner 共存）· **V23-3 ← AC-3**（mirror 外部拥有，析构后仍可解引用）· **V23-4 ← AC-4**（8 组 UAF/double-free = 0；辅判据全量 `~[vram_ctrl]` 2637 cases UAF/double-free = 0；⛔ 按 ADR 自身口径「ASan 错误」= 内存错误，不含 LSan 泄漏）· **V23-5 ← AC-6**（5 配置 rc=0；`module_factory.cc`/`topology_dumper.hh` 零 diff）· **V23-6 ← AC-5**（`port_manager.hh` 帧全组 = 0；剩余泄漏归 F-14 `TickEvent` / F-18 测试侧 `PortPair`，无第 5 类）· **V23-7 ← AC-7** · **V23-8 ← AC-8** · **V23-9 ← AC-9**（`scanned=361 hits=0` + 反向 fixture 检出）。⚠️ 判别力反证见 AC-10：旧版头 3 处 Direct leak（`port_manager.hh:170/187`）vs 新版 0。⚠️ 残余（不属本 ADR 范围，已具名 backlog）：F-14 / F-17 / F-18 / F-20 泄漏仍存 ⇒ D7 明文「不承诺全量 0 泄漏」。

- [x] **V23-1**（D1/D2/D7）：`add*Port` 创建的**端口对象 + 其容器结构**在属主 `PortManager` 析构后**已释放**（ASan：F-3 作用域泄漏 = 0）。⚠️ **范围界定**：VC 队列内**残留的 `Packet*`**（F-17）属类③，**不**在本判据内（端口析构不释放队列元素是既有语义）。⚠️ **取法**：须在**不含 D7 类⑤**（F-20 的 overflow）的过滤集上取 —— 全量跑命中该错误即 abort、LSan 不产出泄漏报告；建议 `[tlm_unit]` + `[tlm_unit][packet-plane]` + `[simmodule]` 三组（当前分别为 1808 B/8 处 → 应为 0、同上、19 块 → 应为 0）。
- [x] **V23-2**（D2）：视图与属主**同长同序**（`getUpstreamPort(id)` / `getDownstreamPort(id)` 的 `id` 语义不变；断言两 vector 等长且逐位相等）；且属主元素类型为**基类** `SlavePort` / `MasterPort`（F-16）⇒ 同一 `PortManager` 可持有**不同 `Owner`** 的端口并正确析构。
- [x] **V23-3**（D1/D5）：`mirrorExisting*` 注册的端口**不被** `PortManager` 释放（外部拥有语义不变；其外部属主存活期间 ASan 不报泄漏）。
- [x] **V23-4**（D4/D7）：**主判据（分组，不受类⑤ 干扰）** —— 对 `add*Port` 消费面涉及的测试组**逐组**跑（Debug + ASan，`detect_leaks=1`），每组 **ASan 错误 = 0**（含 `heap-use-after-free` / `double-free`）；**辅判据（全量，排除 F-20 宿主用例）** —— 全量 `cpptlm_tests "~[vram_ctrl]"`（Debug + ASan，`detect_leaks=1`）⇒ **ASan 错误 = 0**；**CI 腿对齐判据（⛔ 非等价）** = 全量 `ctest`（Debug+ASan）⇒ ASan 错误 = 0 —— 该集**天然排除** F-20（vram 用例未注册，`grep -n vram test/CMakeLists.txt` 为空）；⚠️ ctest 注册集**不含**下方覆盖清单的任何消费组（无 `catch_discover_tests`，tag 过滤均为手写）⇒ ⛔ **不得以 ctest 绿替代辅判据**，辅判据一律以 `cpptlm_tests "~[vram_ctrl]"` 全量为准。⛔ 不得写成「全量 `cpptlm_tests` 的**首个**错误仍为 F-20」：该写法只覆盖运行序位于 F-20 **之前**的新错误，F-20 之后的被 abort 掩盖。⚠️ 若 F-20 已被独立修复（全量无 ASan 错误）⇒ 本判据通过，不得判红。⚠️ **不以「全量 0 泄漏」作判**（abort 后 LSan 不产出；泄漏判据见 V23-1/V23-6 的过滤集口径）。覆盖说明：归属改动命中**全部** `add*Port` 消费面（工厂 6 个调用点 `src/core/module_factory.cc:790/792/811/815/931/987` + 9 份 exposed 配置 + 相关测试组 `[chstream]` / `[phase6]` / `[crossbar]` / `[valid][ready]` / `[valid][only]` / `[stats][accuracy]` / `[response][path]` / `[virtual][channel]` / `test_connection_resolution` / `test_config_inheritance`）⇒ 4 组标签经验覆盖**不足**。
- [x] **V23-5**（D2/D8）：`get{Up,Down}streamPorts()` 签名**零变更**；`include/utils/topology_dumper.hh` **零 diff**；6 个 `add*Port` 调用点**零 diff**；5 份具名配置（`cache_chstream_test` / `cpu_tlm_test` / `crossbar_test` / `mesh_2x2_tlm` / `apu_soc_v1`）rc=0。
- [x] **V23-6**（D7）：**取证面与 V23-1 同一过滤集**（`[tlm_unit]` + `[tlm_unit][packet-plane]` + `[simmodule]`）；F-3 作用域泄漏归零后，**剩余泄漏逐条归入** D7 的泄漏类②③④（`EventQueue`/`TickEvent` · VC 残留 `Packet*` · 测试侧裸 `new PortPair`）⇒ 判据按**根因**分类；「**第 5 类**」的定义 = **本 change 实施后新增的**未登记泄漏根因 ⇒ 该条即「分域穷举」的可机判形式（特征帧：`event_queue.hh` / `virtual_channel.hh` / `test_stats_accuracy.cc`）。⚠️ 类⑤（F-20）是 **ASan 错误**而非泄漏，不入本判据（见 V23-4 的主判据）。⚠️ **既有**未登记根因（若在过滤集内出现）不算违例，但须**当场登记**进 D7 后重跑。
- [x] **V23-7**（D3）：`static_assert(!std::is_copy_constructible_v<PortManager> && !std::is_move_constructible_v<PortManager>)` 成立。
- [x] **V23-8**（D6/D4）：`port_manager.hh` 的「非拥有型注册表」注释已改写为「仅就 mirror 面成立」，且**六条**不变量（属主唯一 / 视图与属主同长同序 / **端口寿命 = 属主 `SimObject` 的 `port_manager` 成员寿命（晚于 `~SimModule` 体与 `~SimObject` 体，在 `SimObject` 成员析构阶段释放；嵌套模块端口随 `internal_factory` 先死）—— 本条**仅就 `add*Port` 创建的自建端口**；`mirrorExisting*` 端口仍由外部拥有，**不**随本 `PortManager` 释放（D1/D5）** / 模块析构后禁解引用其端口的 `PortPair` 与对端 `SimplePort*` / `getInternal{Input,Output}Port()` 返回指针的寿命 = 内层模块寿命，不得缓存越过 / **label map（`upstream_map` / `downstream_map`）是查找索引、**不参与所有权**，与两个视图 vector **无等长保证**（可相等亦可不等：标签为空不入 map、mirror 只入 map 不入 vector）⇒ ⛔ 不得以 map 基数与 vector 基数相等/不等作断言；⛔ 不得遍历 map 作为释放清单。可判定关系：对每个 label 非空的自建端口 `p`，若其后无同标签注册，则 `getXxxPort(p 的标签) == p`（初始化时用 `getXxxPort(id)` 取同一对象）；同标签重复时 map 保留**最后注册者**、被覆盖者仍存活于 vector（F-13 语义不变）。mirror 标签可能指向**不在 vector 中**的端口 ⇒ 不得对其做 id 反查。⚠️ 本条是 `PortManager` 类级事实，⛔ 不改变 `ADR-X.22` D1 对 `TlmUnit` 的 `add*Port` 禁令与 `ADR-X.21` D7 的 mirror 纪律**）写入该文件。
- [x] **V23-9**（D4 ⭐ 机检面）：**可脚本化**的静态判据 —— 全仓**无**任何 `~Foo()` 体内出现 `getPortManager()` 或端口指针解引用（`getUpstreamPort` / `getDownstreamPort` / `getUpstreamPorts` / `getDownstreamPorts` 的返回值被解引用）。⚠️ **实现口径**：需按**函数体花括号边界**匹配（`grep` 单行无法界定 `~Foo()` 体 ⇒ 用脚本/`clang-tidy` 级实现）；⚠️ **覆盖边界**：**经辅助函数间接解引用**的路径**不在**本判据内（R1 的残余盲区 ⇒ 由 V23-4 的运行期判据兜底）。

---

## 关联

- **承接**：`ADR-X.21`（D1 `connections[]`；D7「端口声明 = 类型级 C++」+ mirror 纪律 —— 本 ADR 的 D1/D5 不违反该纪律）、`ADR-X.22`（D1「`TlmUnit` ⛔ 禁 `add*Port`」+ D7 图模型口径 + B-* 缺口表；本 ADR **不改**其正文）。
- **相邻**：`ADR-X.15`（SimModule exposed 端口数据通路 —— Step 7c 的 `add*Port` 生产路径）。
- **不改**：`ADR-X.18`（方向契约）、`ADR-X.20`（事务内核）。
- **实施工件**：`.rddf/reviews/cpptlm-tlm-unit-assembly-hardening-findings.md`（F-3/F-1 交接材料 · F-3 段）。
- **真源**：`docs/architecture/01-hybrid-architecture-v2.1.md`、`docs/designs/dgpu-soc/architecture.md`。

## Status Update

- 2026-12-07 起草。oracle 一审 **REJECT**（驳**计划**不驳方向：Q2 ① 采纳，但须补 3 项 —— ① 编译破坏面 3 处（`topology_dumper` 的 `for (auto* p : ...)` + getter 返回内部存储引用）② 「泄漏」被升级为「潜在 UAF」⇒ AC 须扩为「0 泄漏 **且** 0 UAF」③ `PortManager` 须显式 `= delete` 拷贝/移动）⇒ 本稿按 3 项修订：采用**双 vector**（属主 + 只读视图）⇒ 编译破坏面归零（F-7/F-8）；D4 新增「模块析构后禁解引用」不变量；D3 显式 `= delete`；D7 按根因分域（F-14 `TickEvent` 独立记账）。
- 2026-12-07 · **oracle 复审 APPROVE**（0 BLOCKER · 6 SHOULD_FIX + 4 NIT）⇒ 逐条处置：
  - **SF-1（载体指派错误 ⇒ 义务无活载体）已修**：`.rddf/improvement-suggestions.md:109` + `cpptlm-tlm-unit-json-assembly` 草稿 Out of Scope **显式排除** Packet 平面本体与 per-layer 环检测，而前置 `cpptlm-tlm-unit-subtopology` **已归档** ⇒ 本 ADR 的义务**原载体（json-assembly）无效** ⇒ 已在 `ADR-X.22` 的 SU 把载体改为**新建** change `cpptlm-tlm-unit-assembly-cycle-direction`（json-assembly 降为**前置依赖**）。⚠️ `.rddf/improvement-suggestions.md` 与 improvement 草稿属 **planner** 写集（不在 architect 写集）⇒ 登记动作列为**交接项**。
  - **SF-2（方向属性归属面 + 边分类规则未决）已修**：`ADR-X.22` SU 定死 4 条 —— 落点（仅 `TlmUnitPacketPort*`）、语义（在**其唯一 pair** 上**发起**的是请求还是响应；物理 pair 仍双向可流）、边分类（pair 方向 = **`side_a`（initiator/master）侧**属性；每 pair 只进**一个**子图；前提「一端口一 pair」由 `module_factory.cc:1728-1733` 的 `isBound()` 守卫保证）、缺失行为（**fail-loud**；「两端不一致」态不存在）；并新增「**裸端口 TlmUnit 端点 ⇒ 装配期硬错误**」⇒ 机制上排除「有边无方向」。
  - **SF-3（V23-4 覆盖面不足）已修**：V23-4 扩为「**全量 ctest（Debug+ASan）0 UAF**；LSan 泄漏报告允许存在但须仅含已登记根因」+ 列出 `add*Port` 全部消费面；**新增 V23-9**（D4 的**可 grep 机检**：无 `~Foo()` 体内解引用端口/其 `PortManager`）以覆盖 ASan 抓不到的路径。
  - **SF-4（D7 分域清单不完整）已修**：D7 扩为**穷举 4 类**（F-3 作用域 / F-14 `TickEvent` / F-17 VC 残留 `Packet*` / F-18 测试侧裸 `new PortPair`）；F-14 具名 backlog **`cpptlm-eventqueue-tickevent-ownership`**；V23-1 补范围界定（端口对象 + 容器结构归零；VC 残留另记账）；V23-6 改为「剩余泄漏**逐条归入** 4 类 ⇒ 不得出现第 5 类」。
  - **SF-5（`ADR-X.18` SU 自相矛盾）已修**：「重议条件**已触发**」⇒ 更正为「条件**尚未**触发（json-assembly 未实施）⇒ 本次**提前**（保守）重议 ⇒ 结论：维持否决；条件真正触发时 SHALL 再确认一次」。
  - **SF-6（方向属性措辞与端口物理双向性冲突）已修**：见 SF-2 的「语义」条 —— 属性不再写「只承载请求或只承载响应」，改为「在其唯一 pair 上**发起**的是请求还是响应」+ 明写物理 pair 仍双向可流。
  - **NIT-1 不成立**：`ls docs/adr/ADR-X*.md | wc -l` = **24**（含 `ADR-X-SUMMARY.md`）；oracle 用的 `ADR-X.*.md` glob = 23 ⇒ **漏计 SUMMARY** ⇒ 索引与生成器的「X 系列 24 份 / 合计 72 份」**正确**（§7.4 口径亦含 SUMMARY）⇒ 不改。
  - **NIT-2 已修**：D4 新增「`getInternal{Input,Output}Port()` 返回指针的寿命收缩」；V23-8 的不变量清单由 4 条扩为 5 条。
  - **NIT-3 已登记**：F-19（Step 6 无 `isBound()` 守卫 ⇒ 孤儿 pair）写入「已知既存债务」（登记不修；归属 `ADR-X.22` B-* 族）。
  - **NIT-4 部分闭合**：审稿报告 `.rddf/reviews/ADR-X.23.md` 已落盘（见该文件）；improvement 草稿登记属 **planner** 职责 ⇒ 交接项（`ADR-X.23` 元数据的 `backlog:` 占位**已满足** ADR 契约的「已登记」要件）。
- 2026-12-07 · **critic 1 轮 APPROVE_WITH_CONDITIONS**（`mergeable: yes` · `scope_exceeded: true` · **0 BLOCKER**）⇒ 逐条处置：
  - **SF-1（方向属性措辞未传播 ⇒ 三份 ADR 对同一决策给出相反陈述）已修**：`ADR-X.18` / `ADR-X.21` 的 SU 原仍写「只承载请求或只承载响应」（单向语义，与物理事实冲突）⇒ 已统一改为**正口径**「**initiator/master 侧**端口在其唯一 `PortPair` 上**发起**的是请求还是响应；物理 pair **仍双向可流**，属性**只**决定该 pair 的边进哪个方向子图」⇒ 三份 ADR 一致。
  - **SF-2（X.22 方向属性 4 条第 1 条与第 2/4 条二义）已修**：第 1 条原写「仅定义在 `TlmUnitPacketPortInitiator` / `TlmUnitPacketPortTarget` 上」与第 2/4 条「target/slave 侧**不**携带方向属性」矛盾 ⇒ 已改为「**仅** `TlmUnitPacketPortInitiator`；⚠️ `Target` **不携带方向参数**」。
  - **SF-3（「裸端口 ⇒ 硬错误」的机制与落点不自洽）已修**（**实质技术问题**，已读码核实）：现状 = `classify_endpoint`（`src/core/module_factory.cc:614-670`）是**模块级**分类且**已含** ① 类型判定（`:630`），但 ② 分支（`:635`）**命中 TlmUnit 自身端口即 `return 2`、不做端口级判定** ⇒ 已注册的**裸** `MasterPort` 同样返回 2 而**不抛错**；`is_tlm_pkt_port`（`:673-677`）也不拒「模块是 TlmUnit 但端口非 `TlmUnitPacketPort*`」⇒ **两个既有机制都不产生该硬错误** ⇒ SU 已改写：必须**新增**端口级类型判定；**落点 = 端点分类阶段**（Step 5/6），⛔ **不是**环检测图构造（否则「TlmUnit + 裸端口连非 TlmUnit 模块」结构性漏检）；并写明 spec 的「复用 `classify_endpoint`」只指**模块级归属**，端口级判定是**新增能力**（⛔ 不得混称复用）。
  - **SF-4（F-3/D4 事实前提已过期）—— `scope_exceeded: true`，按纪律不进返工队列**：⛔ **不改** `ADR-X.22` D4/F-3 既有正文（改它 = 重开已闭环评审）⇒ 记 backlog；**但**该问题的实质（实施方会把「已有模块级类型判定」误读为「无类型判定」）已由 SF-3 的新条文**消解**（SU 明写 `classify_endpoint` 的**当前真实状态**：模块级有类型判定 / 端口级缺）。
  - **SF-5（V23-6 取证面未界定）已修**：V23-6 明确「取证面 = 与 V23-1 **同一过滤集**」；「第 5 类」定义为「**本 change 实施后新增的**未登记泄漏根因」（既有未登记根因出现时须当场登记后重跑，不算违例）。
  - **SF-6（V23-9 机检覆盖被高估）已修**：表述改为「**可脚本化**」（须按函数体花括号边界匹配，单行 `grep` 不足）+ 显式登记「**经辅助函数间接解引用**的路径**不在**覆盖内（由 V23-4 运行期判据兜底）」。
  - **SF-7（载体链未落状态机真源）—— 不在 architect 写集**：`.rddf/state/.arch-handoff.json` 由 `rdd-arch` stage-exit 写，`architect` 只能写 `.rddf/config/*` + `.rddf/reviews` ⇒ ⛔ 不手写状态文件；已在**交接材料**补「机读清单」段（change 名 / 优先级 / ADR 指针 / 判据），并明确「`.arch-handoff.json` 仍为 2026-12-04 旧快照 ⇒ planner 须以 ADR 的 SU + 交接材料为入口，或由 rdd-arch stage-exit 刷新」。
  - **NIT-1 已修**：D7 标题「穷举 4 类」→「**4 类泄漏 + 1 类 ASan 错误**」（与 5 行表格一致）。
  - **NIT-2 已修**：`## Status` 行更新为 critic 结论并推进为 `Proposed`（受 `gen_adr_index.py` 状态词行尾约束）。
  - **采纳 critic 的 V23-4 基线稳定性建议**：主判据改为**分组跑**（每组 ASan 错误 = 0，不受类⑤ abort 干扰），全量基线差分降为**辅判据**并加前置「须先确认类⑤ 稳定命中同一处」。⚠️ **critic 的验证建议属推断**（其自述「未验证」）⇒ 由 change 实施期取证。
- 2026-12-07 · **判据口径落地（planner 交接项 A1~A3；不改 D1~D8 决策取向）**：
  - **A1 · V23-4 辅判据**：由「ASan 错误**集合** ⊆ 基线集合」改为「**排除 F-20 宿主用例的全量 0 ASan 错误**」（`cpptlm_tests "~[vram_ctrl]"`；ctest 仅作 CI 腿对齐、**非等价** —— 其注册集不含本 ADR 枚举的消费组）。⛔ 不用「首个错误仍为 F-20」：该写法只覆盖运行序早于 F-20 的新错误，F-20 之后的被 abort 掩盖。
  - **A2 · V23-8 不变量 5 条 → 6 条**：新增「**label map 是查找索引、不参与所有权**，与视图 vector **无等长保证**（可相等亦可不等：标签为空不入 map、mirror 只入 map）；⛔ 不得以 map 基数与 vector 基数作断言、⛔ 不得遍历 map 作释放清单」+ 可判定关系（自建端口无同标签后继时 `getXxxPort(标签) == p`；同标签重复保留最后注册者、被覆盖者仍存活于 vector；mirror 标签不得 id 反查；类级事实不改 `ADR-X.22` D1 / `ADR-X.21` D7）。依据：`include/core/port_manager.hh:154-157`（两个 vector + 两个 map）与 `:172-174,189-191,201,205`（入 map 条件）。
  - **A3 · V23-8 第 3 条寿命表述精确化**：「端口寿命 = 属主模块寿命」→「属主 `SimObject` 的 `port_manager` 成员寿命（**晚于** `~SimModule` 体**与** `~SimObject` 体，在 `SimObject` 成员析构阶段释放；嵌套模块端口随 `internal_factory` 先死）—— **仅就 `add*Port` 创建的自建端口**；`mirrorExisting*` 端口仍由外部拥有（D1/D5）」。依据：`port_manager` 是 `SimObject` 成员（`include/core/sim_object.hh:76`）⇒ 按 C++ 析构序在 `~SimObject()` 体**之后**的成员析构阶段释放；**初稿「早于 `~SimObject` 体」与析构序相反，已更正**（C1 草稿同错，待 planner 同批修）。
- 2026-12-07 · **复审 BLOCK 闭合（ctest 非等价 + 覆盖清单标签校正）**：上轮新文本把「全量 `ctest`」写成 V23-4 辅判据的「**等价**判据」—— 实测 `test/CMakeLists.txt` **无** `catch_discover_tests`（`add_test` 全为手写 tag 过滤），且其注册集**不含** V23-4 覆盖清单的任何消费组 ⇒ 「等价」不成立、照它判绿即**假绿**。已改为「**CI 腿对齐判据（⛔ 非等价）**」。同时校正覆盖清单的 5 个错误标签：`[stats_accuracy]`→`[stats][accuracy]`、`[virtual_channel]`→`[virtual][channel]`、`[valid_ready]`→`[valid][ready]`、`[valid_only]`→`[valid][only]`、`[response_path]`→`[response][path]`（逐文件核实：`test_stats_accuracy.cc:5`、`test_virtual_channel.cc:6`、`test_valid_ready.cc:5`、`test_valid_only.cc:5`、`test_response_path.cc:5`；后三者各含 2 处 `add*Port` 调用）。
- 2026-12-07 · **上述 A1~A3 的 oracle 复审（第 3 次 oracle · 判定 REJECT → 已按最小修正闭合）**：三条 finding —— ① ③ 缺「自建」限定（与 D1/D5 的 mirror 外部拥有矛盾）② ⑥「基数不等于」为**假断言**（无 mirror 且标签非空互异时二者相等）+「同标签返回不同对象」不可判（对最后注册者返回同一对象；mirror 覆盖时无 id 可反查）③ V23-4 辅判据有「F-20 之后的新 UAF 被 abort 掩盖」缺口 —— 已分别以「**仅就自建端口**」「**查找索引 + 无等长保证 + 可判定等式**」「**排除 `[vram_ctrl]` 的全量 0 错误**」闭合；NIT（引用 `153-156` 漏 `157`、「清单」残词）已修。
- 2026-12-07 · **判据回填 + 转 Accepted**：V23-1~V23-9 随 `cpptlm-port-manager-ownership-lifetime` 归档（2026-12-07）全部回填为 `[x]`；证据 = `.rddf/reviews/cpptlm-port-manager-ownership-lifetime-verify.md`（18/18 AC PASS，route=archive-ready）与 change 的 `leak-audit.md`。核心实测：`[tlm_unit]` ASan 92 cases / 972 assertions 全绿、**零 LSan**（原 1808 B / 8 处归零）；8 个消费组 UAF/double-free = 0；`port_manager.hh` 帧**全组 = 0**（F-3 归零；剩余泄漏归 F-14 `TickEvent` / F-18 测试侧 `PortPair`，无第 5 类）；判别力反证 = 旧版头 3 处 Direct leak（`port_manager.hh:170/187`）vs 新版 0。Status 由 Proposed → **Accepted**。⚠️ 残余（不属本 ADR 范围，已具名 backlog）：F-14 / F-17 / F-18 / F-20 泄漏仍在 ⇒ D7 已明文「不承诺全量 0 泄漏」。

## 修订记录

- **2026-12-25 · Tier 1a · 事实勘误（路径）**：正文活引用 `include/tlm/` → `include/tlm_legacy/`（2 处 / 行 46）；base commit `d53690a9`；依据 Entry #586 + `.rddf/reviews/adr-x-stocktaking-path-registry.tsv`；**决策语义零变**（仅路径前缀替换，无决策增删改）。

- **2026-12-25 · Tier 2 · 事实勘误（路径 · Decision 段活引用）**：`## Decision` F-20 表行的活引用 `include/tlm/memory_tlm.hh:319` → `include/tlm_legacy/memory_tlm.hh:319`（**行号未变**：该行在现行树仍是同一处**读形式** memcpy `std::memcpy(&val, backing_view_ + addr, ...)`，位于 `backing_view_ != nullptr` 分支内）；同时**补记锚点口径**：该行**不是**「未注入 backing 即 tick」可达路径 ⇒ 本条的实测入口在**测试侧** `test/test_vram_controller_tlm.cc:167`（per `.rddf/reviews/ADR-X.23.md` V23-4 可达成性条）⇒ **精确溢出点未复核**，⛔ 不得作当前可复现证据（⛔ 本轮**不**臆造新的符号锚点分支）。⛔ `ADR-GOV-01` D2 禁区「Decision」⇒ 本条按 **Tier 2** 记（双审 + 跑对应 consumer），⛔ **不**按 Tier 1a 无审。依据 `ADR-GOV-01` D2 + D5 + Entry #586 + `.rddf/reviews/adr-x-stocktaking-path-registry.tsv`（X.23:89 活指针）+ oracle 复审 finding 1；base commit `d53690a9`；oracle + critic 双审（报告 `.rddf/reviews/adr-x-stocktaking-tier2-round2-review.md`）；**决策语义零变**（仅路径前缀替换 + 锚点口径补记，事实陈述与判据不变）。
