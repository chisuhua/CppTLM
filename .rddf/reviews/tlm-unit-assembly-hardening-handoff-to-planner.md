# 交接：装配面硬化（F-3 端口所有权 / F-1 环检测方向性）→ planner

> **来源**：`ADR-X.23`（新建 · Q2）+ `ADR-X.22`/`ADR-X.18`/`ADR-X.21` 的 2026-12-07 `## Status Update`（Q1）
> **上游材料**：`.rddf/reviews/cpptlm-tlm-unit-assembly-hardening-findings.md`（F-3/F-1 交接材料 · builder 侧取证）
> **状态**：架构面已定稿（oracle 2 轮：REJECT → APPROVE；critic 1 轮见 `ADR-X.23` 审稿报告）⇒ **等 planner 立项**
> ⚠️ **本文不含实施**：change 的起草与实施属 planner / builder 职责（architect ⛔ 创建 openspec change）

---

## 一、两个 change（**载体必须按此，不得合并**）

| # | change 名 | 承载 | 状态 |
|:--:|---|---|---|
| **C1** | `cpptlm-port-manager-ownership-lifetime` | `ADR-X.23`（Q2 · 端口所有权与生命周期） | **已起草**（`.rddf/improvements/cpptlm-port-manager-ownership-lifetime.md`，2026-12-07；旧名 `cpptlm-legacy-port-ownership-hardening` 已废，user 拍板改名） |
| **C2** | `cpptlm-tlm-unit-directional-cycle-detection` | `ADR-X.22` SU（Q1 · 环检测方向语义） | **已起草**（`.rddf/improvements/cpptlm-tlm-unit-directional-cycle-detection.md`，2026-12-07；旧名 `cpptlm-tlm-unit-assembly-cycle-direction` 已废，见 `ADR-X.22` SU 最终裁定）（⚠️ **不得**落 `cpptlm-tlm-unit-json-assembly`，见 §三） |

### ⛔ 不得落 `json-assembly`（已核实的范围纪律）

- `.rddf/improvement-suggestions.md:109`（user 拍板 2026-12-04）：「`subtopology` ⛔ 不含 JSON 装配面；**`json-assembly` ⛔ 不含 Packet 平面本体与跨层环检测**」。
- `.rddf/improvements/cpptlm-tlm-unit-json-assembly.md` 的 Out of Scope：「`TlmUnitPacketPort` / 平面守卫 / 所有权 / latency / **per-layer 环检测** ⇒ `cpptlm-tlm-unit-subtopology`（前置）」。
- 前置 `cpptlm-tlm-unit-subtopology` **已归档**（`openspec/changes/` 现仅 `archive/`）⇒ Q1 义务**当前无任何活载体** ⇒ 必须新建 C2。
- `cpptlm-tlm-unit-json-assembly` 在 C2 之后仍为**前置依赖**（其 V22-19 / AC-12 只验证「钩子所建 pair 已入图」）。

---

## 二、C1（`ADR-X.23` 实施）—— 判据与边界

**决策要点**（详见 `docs/adr/ADR-X.23-tlm-unit-port-ownership-lifecycle.md`）：

- `PortManager` **自持自建端口**（`add{Up,Down}streamPort` 创建者）；`mirrorExisting*` 端口**仍不入**属主（外部拥有，语义零变更）。
- 归属实现 = **双 vector**：`vector<unique_ptr<SlavePort|MasterPort>>`（属主）+ 既有 `vector<T*>`（**只读视图**）⇒ **对外 getter 签名一字不改** ⇒ `topology_dumper`（`include/utils/topology_dumper.hh:58,165,208`）与 6 个 `add*Port` 调用点（`src/core/module_factory.cc:790/792/811/815/931/987`）**零 diff**；`docs-archived/` 41 份 `.cc/.hh` 用 `getDownstreamPorts()[i]` 但 **CMake 不引用** ⇒ 不进编译 ⇒ **编译破坏面 0**。
- ⚠️ 属主元素类型**必须**是**基类**（`add*Port` 是模板方法 ⇒ `UpstreamPort<Owner>` 实例在类作用域不可用）；`SimplePort` 有虚析构 ⇒ 类型擦除删除安全。
- `PortManager` 显式 `= delete` 拷贝与移动（全仓无按值/拷贝使用 ⇒ 安全）。
- `port_manager.hh:196-200` 的「非拥有型注册表」注释**必须改写**为「仅就 mirror 面成立」+ **5 条不变量**入文件（V23-8）。

**AC 映射（1:1，planner 立项后回填编号）**：V23-1 ~ V23-9。**须原样承接的三条要点**：

- **V23-4**：**全量 ctest（Debug + ASan，`detect_leaks=1`）0 UAF** —— ASan **错误**报告（`heap-use-after-free` / `heap-buffer-overflow` / double-free 等）中**不得**有条目；⚠️ **LSan 泄漏报告允许存在**，但须**仅含已登记根因** ⇒ **不**以「整体 0 泄漏」作判。
- **V23-6**：F-3 作用域泄漏归零后，剩余泄漏**逐条归入** D7 的 4 类（① F-3 端口对象+容器结构 / ② F-14 `EventQueue`·`TickEvent` / ③ F-17 VC 队列残留 `Packet*` / ④ F-18 测试侧裸 `new PortPair`）⇒ **不得出现第 5 类**。
- **V23-9**（机检面）：全仓**无**任何 `~Foo()` 体内出现 `getPortManager()` 或端口指针解引用 ⇒ 覆盖 ASan 抓不到的路径。

**实施顺序建议**：**C1 先于 C2** —— C1 是 **CI 绿门的前置**（CI 的 Debug+ASan 腿今天为红，红因 = 泄漏；见 §五 取证），且改动面局限在 `include/core/port_manager.hh` 一个文件。

**须同步的文档**：`include/core/AGENTS.md`（登记 `ADR-X.23` + `port_manager.hh` 的新契约面）。

---

## 三、C2（`ADR-X.22` SU 实施）—— 判据与边界

**决策要点**（详见 `ADR-X.22` 的 2026-12-07 SU）：

- 环检测 SHALL **按方向子图分别进行**；「方向」SHALL 为**显式声明**。
- 方向属性 **4 条定死**：① 落点**仅** `TlmUnitPacketPortInitiator`/`Target`；② 语义 = 「**initiator/master 侧**端口在其唯一 `PortPair` 上**发起**的是请求还是响应」（物理 pair 仍双向可流 ⇒ 属性**只**决定该 pair 的边进哪个子图）；③ 边分类 = 取 `side_a`（initiator/master）侧属性，每 pair **只**进**一个**子图（前提「一端口一 pair」由 `src/core/module_factory.cc:1728-1733` 的 `isBound()` 守卫保证）；④ 缺失 ⇒ **fail-loud**（硬错误）。
- **裸端口 TlmUnit 端点 ⇒ 装配期硬错误** ⇒ 机制上排除「有边无方向」。
- 义务口径 = **健全但不精确**（残余误拒：「运行时被应答单元截断的环」仍被拒 ⇒ **显式接受**，⛔ 不得按「精确判环」审）。
- 判据 SHALL 抽为 **`public static` 纯函数**（边表 → `optional<string>` 环路径）⇒ 用**合成边表**测正/反例（先例 `include/core/module_factory.hh:344-351`）⇒ 不依赖「生产 `TlmUnit` 经工厂装配」这一当前不存在的前置。

**spec 面（binding，SU 不够）** —— C2 的 delta spec（`specs/tlm-unit-packet-plane/spec.md`）**必须含**：

1. `tlm-unit-assembly-cycle-detection` requirement **## MODIFIED**：
   - WHEN 收窄为「**同方向** `A → B → A`」；
   - 新增正例场景「**合法双向单元对 ⇒ 装配成功**」；
   - requirement 正文加「边两端必为 `TlmUnitPacketPort*`（方向属性载体）⇒ 否则装配期**硬错误**」；
   - 判定 SHALL 复用 `classify_endpoint` **确定平面归属**（⚠️ 现状实现用 `is_tlm_pkt_port`，`src/core/module_factory.cc:673-677` ⇒ **既存 spec↔实现漂移**，本 C2 决策 = **修**）。
2. 修完即与 main spec 一致 ⇒ 归档时合并进 `openspec/specs/tlm-unit-packet-plane/spec.md`；⛔ 不得只改实现而留下契约与实现互相矛盾。

**判据**：V22-19（原文不改）+ **V22-19b**（① 合法双向对 ⇒ 成功；② 同方向 `A→B→A` ⇒ 硬错误 + stderr 含环路径；③ 复用 `classify_endpoint`；④ 判据逻辑在 `public static` 纯函数且可由合成边表断言）。

---

## 四、planner 须做的登记动作（**不在 architect 写集**）

| # | 动作 | 落点 |
|:--:|---|---|
| 1 | 登记两个 change 名 + 优先级 | `.rddf/improvement-suggestions.md` |
| 2 | ~~起草 C1 的 improvement 草稿（5 段：Why / What Changes / Acceptance / Capabilities / Impact）~~ ✅ 已完成（2026-12-07） | `.rddf/improvements/cpptlm-port-manager-ownership-lifetime.md` |
| 3 | ~~起草 C2 的 improvement 草稿（同 5 段）~~ ✅ 已完成（2026-12-07） | `.rddf/improvements/cpptlm-tlm-unit-directional-cycle-detection.md` |
| 4 | 两份草稿的「## metis 结论」段落盘（metis 1 轮；planner 固定审查者） | 同上 |
| 5 | 立项后把 AC 编号回填两份 ADR 的 Metadata（V23-1~V23-9 / V22-19b） | `docs/adr/ADR-X.23-*.md` · `docs/adr/ADR-X.22-*.md` |

⚠️ **架构面已闭合**（oracle 2 轮 APPROVE + critic 1 轮）⇒ **planner 无需再就「方向来源 / 所有权模型」重开决策**，只做立项与草稿。

### 机读清单（供 planner / 脚本解析；⚠️ 状态机真源 `.rddf/state/.arch-handoff.json` 仍是 2026-12-04 旧快照 —— 该文件由 `rdd-arch` stage-exit 写，**不在 architect 写集**）

| field | C1 | C2 |
|---|---|---|
| `change` | `cpptlm-port-manager-ownership-lifetime` | `cpptlm-tlm-unit-directional-cycle-detection` |
| `adr` | `docs/adr/ADR-X.23-tlm-unit-port-ownership-lifecycle.md` | `docs/adr/ADR-X.22-tlm-unit-assembly-surface-contract.md`（2026-12-07 SU） |
| `priority` | **P0**（CI ASan 腿红因） | P1（C1 之后） |
| `criteria` | `V23-1` … `V23-9` | `V22-19` + `V22-19b` |
| `spec_delta` | 无 | `tlm-unit-packet-plane` **## MODIFIED**（PPR-13 WHEN 收窄 + 合法双向对正例 + 边两端必为 `TlmUnitPacketPort*` + `classify_endpoint` 模块级归属） |
| `files`（预计） | `include/core/port_manager.hh` + 新测试 + `include/core/AGENTS.md` | `src/core/module_factory.cc`（方向判定 + 公开 static 环检测 + 端口级类型判定）+ `include/core/tlm_unit_packet_port.hh`（方向属性）+ 测试 |
| `blocked_by` | — | C1（无硬依赖，但 CI 绿门以 C1 为先） |

---

## 五、现状取证（builder 侧，供 AC 对账）

| 项 | 数据 |
|---|---|
| `[tlm_unit]`（CI 同款过滤，**无** `ASAN_OPTIONS`） | **rc=1**（LSan 泄漏红）· 1808 B / 8 处 |
| `[tlm_unit][poc]` | rc=0 · 0 泄漏 |
| `[simmodule]` | rc=23 · **62560 B / 1260 处 / 23 块**（19 块 = `add*Port`；4 块 = `EventQueue` 不 delete `TickEvent`） |
| CI | `.github/workflows/ci.yml:21` matrix `use-asan:[OFF,ON]`（**未**设 `ASAN_OPTIONS`）+ `test/CMakeLists.txt:1161` 已注册 `tlm_unit_kernel` = `cpptlm_tests "[tlm_unit]"` ⇒ **该腿今天为红**（红因 = 泄漏） |
| ⚠️ 全量 ASan 另发现 **1 个 `heap-buffer-overflow`**（**既存 · 测试侧** · 与端口所有权无关）：`test_vram_controller_tlm.cc:167` ← `VramControllerTLM::tick()` ← `MemoryTLM::tick()` 的 `std::memcpy(&val, backing_view_ + addr, …)` 读**未注入**的 backing（`include/tlm/memory_tlm.hh:319`）⇒ **ctest 未注册任何 vram 测试**（`grep -n vram test/CMakeLists.txt` 为空）⇒ **不进 CI** ⇒ 不影响「CI ASan 腿绿」。⚠️ 它**进 V23-4 的基线集合**（判据 = 不新增 ASan 错误），且**不**进泄漏判据（全量命中错误即 abort、LSan 不产出 ⇒ 泄漏判据须在过滤集上取） |
| 已登记的既存债务（**不在**两 change 范围） | F-12（`unregisterInstance` 会 `delete`，但**无任何生产调用点** ⇒ latent）· F-19（Step 6 通用路径建 pair 无 `isBound()` 守卫 ⇒ 孤儿 pair 仍被环检测读；属主只释放一次 ⇒ 无 double-free）· F-17（VC 队列残留 `Packet*`）· F-18（测试侧裸 `new PortPair`） |

---

## 六、⛔ 边界（实施期不得越界）

- ⛔ 不改 `ADR-X.21` D1~D8 / `ADR-X.22` D1~D8 **正文**（Q1 只经 `## Status Update` 追加）；⛔ 不改 `ADR-X.18` 选项 C / E-1 **正文**。
- ⛔ 不改 `PortManager` 的公开 getter 签名（`get{Up,Down}streamPorts()` / `get{Up,Down}streamPort(id)`）。
- ⛔ 不把 `EventQueue`/`TickEvent`（F-14）纳入 C1（根因/修法无耦合 + 会把 `event_queue.hh` 拉进改动面）。
- ⛔ 不修 `ModuleGroup::unregisterInstance`（F-12，latent）；⛔ 不修 F-19（归 `ADR-X.22` B-* 族）。
- ⛔ 不在 C2 里新增 JSON 连接字段（方向已定为端口级 C++ 属性 ⇒ `ADR-X.21` D1「⛔ 无第二套连接键」不变）。
