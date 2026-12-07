---
name: cpptlm-port-manager-ownership-lifetime
priority: P0
phase: phase-1
category: core-impl
type: feature
主题: 通用基础架构 (事务/错误/复位/拓扑/metrics) v1.2 治理完成
依赖:
  - ADR-X.23
  - ADR-X.21
  - ADR-X.22
来源: 决策源 `docs/adr/ADR-X.23-tlm-unit-port-ownership-lifetime.md`（Proposed · oracle 2 轮（REJECT→APPROVE）+ critic 1 轮（APPROVE_WITH_CONDITIONS · mergeable yes · 0 BLOCKER）· 审稿报告 `.rddf/reviews/ADR-X.23.md`）
生成时间: 2026-12-07
状态: "✅ **已完成并归档**（2026-12-07 归档） · 原记录：🟡 待批准（2026-12-07 planner 起草 · metis 1 轮覆盖 2 份 · 设计待用户批准）"
roadmap_ref:
  project_id: 通用基础架构 (事务/错误/复位/拓扑/metrics) v1.2 治理完成
  phase: phase-1
---

# cpptlm-port-manager-ownership-lifetime

**主题**: 通用基础架构 (事务/错误/复位/拓扑/metrics) v1.2 治理完成

## 架构依据

`ADR-X.23`（Proposed）裁决「`PortManager` 自持自建端口 + 端口寿命边界契约」。其**架构依据**不是「有泄漏」，而是**两种所有权模型共存于同一个无析构的类**：

- `PortManager::add{Up,Down}streamPort`（`include/core/port_manager.hh:170,187`）用裸 `new` 创建端口对象、push 进裸指针 vector（`:154-155`），而全类**无析构函数** ⇒ **自建端口永不释放**。
- `mirrorExisting{Downstream,Upstream}Port`（`:200-206`）只写 `label→map`、**不 new 对象** ⇒ 被 mirror 端口**外部拥有**（调用方保证寿命 ≥ 该 `PortManager`）。
- ⇒ 两类端口的归属**在类型上不可区分**，后人只能靠「调用点记忆」判断 ⇒ 这是「加个析构就能解决」行不通的根因（加了析构会**误删外部拥有的 mirror 端口** ⇒ 直接 UAF）。

**两个契约面**（`ADR-X.23` D1~D8）：

1. **归属模型**：属主 = `PortManager`（`vector<unique_ptr<基类>>`）+ 只读视图（`vector<T*>`，对外 getter **一字不改**）⇒ 编译破坏面 0；`= delete` 拷贝/移动 ⇒ 「属主唯一」成为**编译期事实**。
2. **寿命边界**：端口寿命 = 属主 `SimObject` 的 `port_manager` 成员寿命（**晚于** `~SimModule` 体、**早于** `~SimObject` 体；嵌套模块端口随其 `internal_factory`（`include/core/sim_module.hh:53`）**先于**外层端口死亡）⇒ 新增 teardown 不变量「模块析构后禁解引用其端口的 `PortPair` / 对端 `SimplePort*`」。

**范围界定（`ADR-X.23` F-6）**：`TlmUnit` 派生类**必须**用 `mirrorExisting*`（`ADR-X.21` D7 / `ADR-X.22` D1 ⛔ 禁 `add*Port`）⇒ **TlmUnit 装配面无本缺陷**；本 change 只治理**非 TlmUnit legacy 路径**。

## 范围

- **In Scope**：`include/core/port_manager.hh` 的归属模型（D1~D3）+ 寿命边界与不变量（D4）+ 注释改写（D6）+ 验收口径分域（D7）+ 范围声明（D8）；配套测试（`test/`）；`include/core/AGENTS.md` 登记。
- **Out Scope**（已具名独立记账，⛔ 不得混入本 change）：
  - **F-14** `EventQueue` 不 delete `TickEvent`（`include/core/event_queue.hh` + `include/core/sim_object.hh:112`）⇒ 无界泄漏 ⇒ backlog `cpptlm-eventqueue-tickevent-ownership`；
  - **F-17** VC 队列内残留 `Packet*`（`include/core/virtual_channel.hh:14,57`）⇒ 端口析构只毁队列结构；
  - **F-18** 测试侧裸 `new PortPair`（`test/test_stats_accuracy.cc:25`）；
  - **F-20** 测试侧 `heap-buffer-overflow`（`test/test_vram_controller_tlm.cc:167` → `include/tlm/memory_tlm.hh:319` 读未注入 backing）⇒ **不进 CI**（ctest 未注册任何 vram 测试）；
  - **F-12** `ModuleGroup::unregisterInstance` 会 `delete`（全仓**零**生产调用点 ⇒ latent）；
  - **F-19** Step 6 通用路径建 pair 无 `isBound()` 守卫 ⇒ 孤儿 pair 仍被环检测读（属主只释放一次 ⇒ 无 double-free）⇒ 归 `ADR-X.22` B-* 族；
  - `ADR-X.22` B-1（mirror 端口不入 vector ⇒ dumper 看不见 TlmUnit Packet 连接）；
  - `PortManager` 公开 getter 签名变更（⛔ 保持零变更）。

## Why

**症状（可复现）**：本地 `build-asan`（Debug + ASan）实测 —— `[tlm_unit]`（= CI 同款过滤 `cpptlm_tests "[tlm_unit]"`，**无** `ASAN_OPTIONS`）⇒ **rc=1**、泄漏 **1808 B / 8 处 / 2 块**（两块**全部**来自 `addUpstreamPort`，`port_manager.hh:170`）；`[simmodule]` ⇒ rc=23、**62560 B / 1260 处 / 23 块**（19 块 = 端口、4 块 = `EventQueue`）。CI 的 Debug+ASan 腿（`.github/workflows/ci.yml:21` matrix `use-asan:[OFF,ON]`，**未**设 `ASAN_OPTIONS`）经 ctest 条目 `tlm_unit_kernel`（`test/CMakeLists.txt:1161`）**今天为红**。

**痛点（架构层）**：`add*Port` 是**当下活跃的生产路径**（6 个调用点 `src/core/module_factory.cc:790/792/811/815/931/987` + 9 份 exposed 配置）⇒ 归属模型不是「遗留清理」，而是**核心层至今没有所有权契约**。

**期望效果**：让 core 端口层拥有**唯一、可机检**的所有权模型 —— 泄漏归零是**副产品**；交付物是「归属模型 + 不变量 + 可脚本化机检」。

**显式取舍（架构正确性优先于 CI 绿门）**：本 change 的判据按 `ADR-X.23` D7 **分域**，⛔ **不承诺「全量 0 泄漏」**。**CI 绿门按窄口径声明**：ctest 条目 `tlm_unit_kernel` 在 Debug+ASan 下转绿（该组当前 1808 B/8 处**全部**属 F-3 作用域 ⇒ 属主化后归零）+ 交付**全量泄漏普查表**（逐条目 `{entry, rc, LSan 块数, 根因分类}`，显式列出仍红条目及原因）。⇒ verifier **不得**拿整条 ASan 腿判红。

## What Changes

1. **F-3 作用域封闭**：视图 vector **仅**由 `add{Up,Down}streamPort` 写入（两者为 `private`，`:154-155`）⇒ 属主集合与该集合**恒等**；⛔ 本 change **不新增**任何写 vector 的公开入口。
2. **归属实现 = 双 vector**：新增 `std::vector<std::unique_ptr<SlavePort>>` / `<MasterPort>` 作**属主**，既有 `vector<T*>` 保留为**只读视图**；⚠️ 属主元素类型**必须**是**基类**（`add*Port` 是模板方法 ⇒ `UpstreamPort<Owner>` 实例在类作用域不可用；`SimplePort` 有虚析构 ⇒ 类型擦除删除安全）；`get{Up,Down}streamPorts()` / `get{Up,Down}streamPort(id)` 签名**一字不改** ⇒ `include/utils/topology_dumper.hh` 与 6 个调用点**零 diff**。
3. **不变量（6 条，写入 `port_manager.hh`）**：① 属主唯一；② 视图与属主**同长同序**（只约束 vector）；③ 端口寿命 = 属主 `SimObject` 的 `port_manager` 成员寿命（**晚于** `~SimModule` 体**与** `~SimObject` 体，在 `SimObject` 成员析构阶段释放；嵌套模块端口随 `internal_factory`（`SimModule` 成员）先死）—— **仅就 `add*Port` 创建的自建端口**；`mirrorExisting*` 端口仍由外部拥有（D1/D5）；④ 模块析构后**禁**解引用其端口的 `PortPair` / 对端 `SimplePort*`；⑤ `getInternal{Input,Output}Port()` 返回指针的寿命 = 内层模块寿命 ⇒ **不得缓存越过**；⑥ **label map（`upstream_map` / `downstream_map`）是查找索引、不参与所有权**，与两个视图 vector **无等长保证**（可相等亦可不等：标签为空不入 map、mirror 只入 map 不入 vector）⇒ ⛔ 不得以 map 基数与 vector 基数相等/不等作断言；⛔ 不得遍历 map 作为释放清单。可判定关系：对每个 label 非空的自建端口 `p`，若其后无同标签注册，则 `getXxxPort(p 的标签) == p`（由注册方记录 label→port 对）；同标签重复时 map 保留**最后注册者**、被覆盖者仍存活于 vector（F-13 语义不变）；mirror 标签可能指向**不在 vector 中**的端口 ⇒ 不得对其做 id 反查。⚠️ 本条是 `PortManager` 类级事实，⛔ 不改变 `ADR-X.22` D1 对 `TlmUnit` 的 `add*Port` 禁令与 `ADR-X.21` D7 的 mirror 纪律。
4. **`= delete` 拷贝与移动** ⇒ 「属主唯一」从隐式事实升为编译期事实。
5. **注释改写（`ADR-X.23` D6）**：`port_manager.hh:196-200` 的「`PortManager` 是非拥有型注册表（无析构函数, 已存在的事实）」在加属主后成为**假陈述** ⇒ 改为「**非拥有型仅就 mirror 面成立**；自建端口由本类持有」。
6. **明确不治理「非拥有面的属主分散」**：被 mirror 的端口分别由 `ModuleFactory::ch_initiator_ports_`、单元子类、测试各自拥有 ⇒ 本 change **不**统一所有端口的属主。
7. **`port_manager.hh` 自包含**：显式 `#include <type_traits>`（现仅靠传递 include 拿到 `std::is_base_of_v`）。

## Acceptance

- [ ] **AC-1 = V23-1（作用域）**：`add*Port` 创建的**端口对象 + 其容器结构**在属主 `PortManager` 析构后**已释放**；⚠️ VC 队列内**残留的 `Packet*`**（F-17）**不**在本判据内（端口析构不释放队列元素是既有语义）；⚠️ 取证须在**不含 F-20** 的过滤集上（`[tlm_unit]` + `[tlm_unit][packet-plane]` + `[simmodule]`）—— 全量跑命中 F-20 即 abort、LSan 不产出。
- [ ] **AC-2 = V23-2（精确化，⭐）**：视图与属主**逐位地址相等**（`view[i] == owner[i].get()`）**且** `getUpstreamPort(id) == owner[id].get()`（同一指针，非同一逻辑项）⇒ 锁死 `id` 语义；且属主元素类型为**基类** ⇒ 同一 `PortManager` 可持有**不同 `Owner`** 的端口并正确析构。
- [ ] **AC-3 = V23-3（⭐ 决定性）**：mirror 端口由**外部 `unique_ptr`** 持有 ⇒ 析构 `PortManager` 后**外部属主仍可解引用**该端口（⛔ 不得 UAF / double-free）⇒ 区分「D1/D5 自持」与「选项 D 全删」两种实现。
- [ ] **AC-4 = V23-4（分组主判据 + 全量辅判据）**：对 `add*Port` 消费面测试组**逐组**跑（Debug + ASan，`detect_leaks=1`；实际标签 `[chstream]` / `[phase6]` / `[crossbar]` / `[valid][ready]` / `[valid][only]` / `[stats][accuracy]` / `[response][path]` / `[virtual][channel]`）⇒ 每组 **ASan 错误 = 0**（含 `heap-use-after-free` / `double-free`）；**辅判据**：全量 `cpptlm_tests "~[vram_ctrl]"` ⇒ **ASan 错误 = 0**（排除 F-20 宿主用例，避免 abort 掩盖）；⚠️ **ctest 非等价**（其注册集不含上述任何消费组，且无 `catch_discover_tests`）⇒ ⛔ 不得以 ctest 绿替代；⚠️ 若 F-20 已独立修复 ⇒ 全量无 ASan 错误即通过。
- [ ] **AC-5 = V23-6（分域穷举）**：**取证面与 AC-1 同一过滤集**；F-3 作用域归零后，**剩余泄漏逐条归入** D7 泄漏类②③④（`event_queue.hh` / `virtual_channel.hh` / `test_stats_accuracy.cc` 特征帧）⇒ 「第 5 类」= **本 change 实施后新增的**未登记泄漏根因；既有未登记根因出现时须**当场登记**后重跑（不算违例）。
- [ ] **AC-6 = V23-5（零回归）**：`get{Up,Down}streamPorts()` 签名**零变更**；`include/utils/topology_dumper.hh` **零 diff**；6 个 `add*Port` 调用点**零 diff**；5 份具名配置（`cache_chstream_test` / `cpu_tlm_test` / `crossbar_test` / `mesh_2x2_tlm` / `apu_soc_v1`）rc=0 **且 stderr 与基线逐字相同**。
- [ ] **AC-7 = V23-7（编译期）**：`static_assert(!std::is_copy_constructible_v<PortManager> && !std::is_move_constructible_v<PortManager>)` 成立。
- [ ] **AC-8 = V23-8（不变量落盘）**：`port_manager.hh` 的「非拥有型注册表」注释已改写为「仅就 mirror 面成立」，且 **6 条**不变量（见 What Changes §3）写入该文件。
- [ ] **AC-9 = V23-9（⭐ 决定性，机检面）**：**可脚本化**的静态判据 —— 全仓**无**任何 `~Foo()` 体内出现 `getPortManager()` 或端口指针解引用；脚本须按**函数体花括号边界**匹配（单行 grep 不足）且输出「扫描文件数 N>0」+「命中数=0」；**反向 fixture**：故意在某 `~Foo()` 内加 `getPortManager()` ⇒ 脚本必须报红。⚠️ **经辅助函数间接解引用的路径不在本判据内**（由 AC-4 运行期判据兜底）。
- [ ] **AC-10（⭐ 决定性，反向 fixture）**：把 `~PortManager` 的 delete 段去掉 ⇒ `[tlm_unit]` 组 LSan 报告必须**重新出现 ≥1 条**含 `port_manager.hh:170/187` 的栈帧 ⇒ 证明 AC-1 主判据有判别力（⛔ 不得平凡满足）。
- [ ] **AC-11（⭐ 决定性，局部 fixture）**：Catch2 用例内建 `PortManager pm; pm.addUpstreamPort(owner,{4});`（上游 + 下游**各一条**）⇒ 出作用域 ⇒ ASan **0 泄漏**（比全量快两个数量级 ⇒ 作主判据）。
- [ ] **AC-12（⭐ 决定性，跨 Owner）**：一个 `PortManager` 同时持有 `UpstreamPort<OwnerA>` + `UpstreamPort<OwnerB>`（模板实参不同）⇒ 析构 ⇒ 0 泄漏；若属主用具体模板类型 ⇒ **编译期即挂**。
- [ ] **AC-13（⭐ 决定性，teardown 顺序）**：跨模块 pair（A 的 `add*Port` 端口 ↔ B 的 `add*Port` 端口）⇒ 析构工厂 ⇒ ASan **0 UAF**（须与 AC-11 联立才有判别力：当前泄漏态下此条也绿）；**嵌套工厂（exposed 路径）**同测（外层 `port_pairs_` 可含内层模块端口 ⇒ 覆盖 `~ModuleFactory` 的 `instances.clear()`（`src/core/module_factory.cc:136`）先于成员析构造成的悬垂窗口 —— V23-9 查不到，因其不在 `~Foo()` 体内）。
- [ ] **AC-14（⭐ 决定性，防越界）**：同标签静默覆盖（F-13）语义**保持不变** —— `addUpstreamPort(o,…,"p")` 两次 ⇒ **两个对象都存活**（0 泄漏）+ `getUpstreamPort("p")` 返回**第二个** + `getUpstreamPort(0)` 返回**第一个** ⇒ ⛔ 禁止顺手「修」F-13（否则 vector 缩短 ⇒ `id` 漂移 ⇒ `port_pairs_` 悬垂）。
- [ ] **AC-15（防越界，高危）**：`~ModuleFactory` 的 `instances.clear()`（`src/core/module_factory.cc:136`）位置**零 diff**（仍须在函数体首段、早于成员析构）⇒ 否则 `ch_initiator_ports_` / `ch_target_ports_`（`include/core/module_factory.hh:45-46`，声明在 `instances` **之后** ⇒ 逆序先析构）会比模块先死 ⇒ **制造** `CoherentXbarTLM::peer_cache_req_outs_`（`include/tlm/coherent_xbar_tlm.hh:69`）的 UAF。
- [ ] **AC-16（盲区登记）**：同端口被两个 pair 绑定（F-19）⇒ ASan **0 UAF + 0 泄漏** ⇒ 证明属主化**未**把 F-19 变成 double-free（⛔ 本 change 不修 F-19）。
- [ ] **AC-17（交付工件 · CI 绿门的可核验形态）**：**ctest 全量泄漏普查表**（ASan 腿 · Debug）逐条目记录 `{entry, rc, LSan 块数, 根因分类}` ⇒ 变更后 **F-3 根因条目数 = 0**；其余条目根因分类与基线一致；**显式列出仍红的条目及原因**（F-14 / F-17 / F-18）。⚠️ 本表是「CI ASan 腿转绿」这句话的**唯一**可核验形态。
- [ ] **AC-18（自包含）**：`port_manager.hh` 显式 `#include <type_traits>` + 单文件 `-fsyntax-only` 编译测试通过。

## Capabilities

**新获得**：

- 端口**可释放**：`add*Port` 创建的端口随属主 `PortManager` 析构而释放（F-3 作用域泄漏归零）。
- 归属模型**可机检**：属主唯一成为编译期事实（`= delete`）；6 条不变量入文件；`~Foo()` 内解引用端口由脚本把守。
- teardown 顺序成为**显式不变量**（而非隐式依赖「泄漏所以不死」）。
- 两类端口的所有权**在类型上可区分**（自建 vs mirror），后人不再靠调用点记忆。
- CI 的 Debug+ASan 腿**可作绿门**（窄口径：`tlm_unit_kernel` 条目转绿 + 全量普查表交付）。

**明确不获得**（⛔ 不在本 change）：

- **不**统一所有端口的属主（mirror 面属主分散是既存事实）。
- **不**解决 VC 队列内残留 `Packet*`（F-17）/ `EventQueue`·`TickEvent`（F-14）/ 测试侧裸 `new PortPair`（F-18）/ 测试侧 `heap-buffer-overflow`（F-20）。
- **不**改 `PortManager` 公开 getter 签名；**不**修 `unregisterInstance`（F-12）；**不**修 F-19 孤儿 pair。
- **不**承诺「全量 ctest 0 泄漏」。

## Impact

**受影响面（实测口径）**：`include/core/port_manager.hh`（归属模型 + 不变量 + 注释改写）· 6 个 `add*Port` 调用点（**零 diff**）· `include/utils/topology_dumper.hh`（**零 diff**）· `test/`（新用例 + fixture）· `include/core/AGENTS.md`（登记）· 9 份 exposed 配置（回归面）。

**失败模式变化**：本 change 把「泄漏但存活」变成「已释放但可能悬垂」⇒ **新增**的失败模式是 **UAF 而非泄漏** ⇒ AC-4 / AC-9 是它的兜底；**回滚 = 回到泄漏态**（改动集中在 1 个文件 ⇒ 局部可逆，不与既有 ChStream 路径共享回滚单元）。

**跨角色待办（architect 面，本 change 不代办）**：

> ✅ **1~5 已于 2026-12-07 完成**（ADR-X.23 经 2 轮 oracle 闭合，含「ctest 非等价」与覆盖清单标签校正；ADR-X.22 SU 追加载体名裁定；交接材料改名）。

1. ~~`ADR-X.23` **V23-4 辅判据措辞**须修正~~ ✅ 已完成：改为「全量 `cpptlm_tests "~[vram_ctrl]"` ⇒ ASan 错误 = 0」+「ctest **非等价**」（`~[vram_ctrl]` 排除 F-20 宿主，避免 abort 掩盖；「首个错误仍为 F-20」写法已被否决 —— 它只覆盖 F-20 之前的新错误）。
2. ~~`ADR-X.23` **V23-8 不变量** 5 条 → 6 条~~ ✅ 已完成。
3. ~~`ADR-X.23` **V23-8 第 3 条**（端口寿命）精确化~~ ✅ 已完成（含「**仅就 `add*Port` 自建端口**」限定；`mirrorExisting*` 仍外部拥有）。
4. ~~`ADR-X.23` 元数据 **`关联 change` 指针**改名~~ ✅ 已完成 → `backlog: cpptlm-port-manager-ownership-lifetime`。
5. ~~交接材料 V23-4 措辞统一 + C1/C2 改名~~ ✅ 已完成（`.rddf/reviews/tlm-unit-assembly-hardening-handoff-to-planner.md`）。
6. **三个既存缺陷的 backlog 须具名**（deferral 登记要求「推迟必须紧跟登记目标」；当前**仅** F-14 已具名 `cpptlm-eventqueue-tickevent-ownership`）⇒ 建议名：F-17 `cpptlm-vc-buffer-packet-ownership`、F-18 `cpptlm-test-portpair-raw-new-cleanup`、F-20 `cpptlm-vram-test-backing-injection`（F-20 **不进 CI**：ctest 未注册任何 vram 测试）⇒ 由 planner 在 `improvement-suggestions.md` 登记（仅登记名字，暂不建文件）。

**风险**：

| # | 风险 | 缓解 |
|:--:|---|---|
| R1 | 属主化把「泄漏」升级为「UAF」 | AC-13（跨模块 + 嵌套工厂 teardown）+ AC-9（机检） |
| R2 | 视图与属主失同步 ⇒ `id` 索引错位 | AC-2（逐位地址相等）+ AC-14（禁止缩短 vector） |
| R3 | 误删外部拥有的 mirror 端口 ⇒ UAF | AC-3（外部属主仍可解引用） |
| R4 | 顺手修 F-13 / 改 `~ModuleFactory` ⇒ `id` 漂移 / `CoherentXbarTLM` UAF | AC-14 + AC-15（明文禁止） |
| R5 | 判据被写成不可达（「全量 0 泄漏」）⇒ 长期红灯 ⇒ 迫使加 ASan 抑制（`ADR-X.23` 选项 E 已否决） | 本 change 的 Why 段显式取舍 + AC-17（窄口径 + 普查表） |
| R6 | 端口析构时机变化 ⇒ 既有配置行为漂移 | AC-6（5 份具名配置 stderr 逐字相同） |

## metis 结论

> metis 1 轮（2026-12-07）· 覆盖清单：`cpptlm-port-manager-ownership-lifetime` + `cpptlm-tlm-unit-directional-cycle-detection`（同一轮，逐份处置）。本节只记**本文件**的处置。

| # | Finding | 处置 |
|:--:|---|---|
| N1 | **隐藏意图被误读为「消除泄漏」** ⇒ 实施者会做最小改动（加个析构），D4 不变量与 V23-9 机检退化为装饰 | **采纳**：Why 段明确「真实目标是**唯一、可机检**的所有权模型，泄漏是副产品」+ 架构依据点名「两种所有权模型共存于同一无析构的类」；AC-9/AC-10/AC-11/AC-12/AC-13 标 ⭐ 决定性 |
| N2 | **「端口寿命 = 属主模块寿命」过粗** ⇒ 落地必产生歧义（嵌套 vs 外层谁先死） | **采纳**（但**修改在 architect 面**）：本 change 的 What Changes §3 不变量 ③ 已按真实 C++ 析构序精确化；`ADR-X.23` V23-8 的同步修正登记为 Impact「跨角色待办」3 |
| N3 | **「CI 全绿」不可达成** ⇒ F-14/F-17/F-18 卡死 ⇒ 长期红灯 | **采纳**（user 裁决 2026-12-07：**窄声明**）：Why 段写显式取舍 + 范围段列 4 类 Out Scope + AC-17（普查表）作「CI 绿门」的可核验形态；⛔ 草稿不写「全量 0 泄漏」 |
| N4 | **F-3 作用域会被扩成第三类** | **采纳**：What Changes §1 明写「作用域由『vector 仅由 `add*Port` 写入』机械保证」+ ⛔ 不新增写 vector 的公开入口 |
| N5 | **「非拥有面的属主分散」会被要求统一** | **采纳**：What Changes §6 明写「本 change 不治理」；Capabilities「明确不获得」第 1 条 |
| N6 | **label map 是第三结构** ⇒ 实施者拿 map 长度去比 ⇒ 必假红 | **采纳**：不变量新增第 6 条（AC-2 只约束 vector）；`ADR-X.23` V23-8 同步修正登记为待办 2 |
| N7 | **AC「视图与属主同长同序」写成「长度相等」⇒ 无判别力** | **采纳**：AC-2 改为**逐位地址相等** + `getXxxPort(id)` 同址 |
| N8 | **只测「不泄漏」不测「不误删 mirror」** ⇒ 区分不了实现 | **采纳**：AC-3（⭐ 外部属主仍可解引用） |
| N9 | **只测「加了析构」不覆盖 teardown 顺序** ⇒ 当前泄漏态下也绿 | **采纳**：AC-13（⭐ 跨模块 + 嵌套工厂，须与 AC-11 联立） |
| N10 | **只测一个 Owner / 只测一个方向** | **采纳**：AC-12（跨 Owner）+ AC-11（上游 + 下游各一条） |
| N11 | **V23-9 写成 grep ⇒ 平凡满足** | **采纳**：AC-9 改为**可脚本化**（花括号边界 + 报告扫描文件数 + 反向 fixture）+ 显式登记「间接解引用不在覆盖内」 |
| N12 | **「ASan 错误 = 0」写成「输出里没有 error 字样」** ⇒ 「0 错误 + 1 泄漏」平凡满足 | **采纳**：AC-4 以**每组 ASan 错误 = 0**（含 UAF / double-free）+ AC-5 按根因分类双轴判定 |
| N13 | **禁止顺手改的条款缺失** | **采纳**：AC-14（禁修 F-13）+ AC-15（禁改 `~ModuleFactory` 的 `instances.clear()` 位置） |
| N14 | **`port_manager.hh` 靠传递 include 拿 `std::is_base_of_v`** ⇒ 加 `static_assert` 后暴露 include 缺口 | **采纳**：AC-18（显式 `#include <type_traits>` + `-fsyntax-only` 单文件编译） |
| N15 | **change 名 `legacy` 与 `ADR-X.19` 撞名且与事实相反** | **采纳**（user 裁决 2026-12-07：**改名**）：本文件名为 `cpptlm-port-manager-ownership-lifetime`；`ADR-X.23` 的 `关联 change` 指针同步修正登记为待办 4 |
| N16 | **交接材料与 ADR 终稿的 V23-4 措辞不等价** | **采纳**：AC-4 注明「口径以 `ADR-X.23` 终稿为准」；交接材料修正登记为待办 5 |
