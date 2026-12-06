# 交接材料 — 「装配面硬化」change（builder 产出，供 architect 决策）

> **本文件不是 ADR，也不是 change 真源** —— 它是 builder 把两个**架构级缺陷**的证据、选项与取舍整理成**可判定**的材料，交 architect 裁决。
> 触发来源：2026-12-06 本地 ASan 验证（`cpptlm-tlm-unit-core-consolidation` 归档后补做）⇒ 抓出既存 UAF 与泄漏；其中 2 项遗留需 architect 决策。
> 状态：**待 architect**（2 个决策问题见 §四）｜ 日期：2026-12-06

---

## 一 · 背景与范围

**为什么现在做**：M1~M3 归档后补做 ASan 验证（用户裁决 ①），暴露了两类**装配面**的既存缺陷。二者**都落在同一个面**（`ModuleFactory` 装配 + 端口/连接所有权）⇒ 建议**合成一个 change**（一次设计、一次评审），而非拆两个。

| 项 | 缺陷 | 严重度 | 现状 |
|---|---|---|---|
| **F-3** | `PortManager` 自建端口**永不释放** | 高（**CI ASan 腿唯一红灯**） | 未修 |
| **F-1** | 装配期环检测**不区分方向** ⇒ 双向单元对被判 2-环 | 高（**JSON 装配落地即爆炸**） | 未修 |

**不在本 change**：M4（边界校验单入口 / `ingress` / codec 类型优先 + `ADR-X.18` D2 顺序句）、M5（`payload_type`）、M6（小债）—— 已登记为后续独立 change。

---

## 二 · F-3 · `PortManager` 端口所有权缺口（core）

### 2.1 事实证据（实读）

| 事实 | 位置 |
|---|---|
| `PortManager` 用**裸 `new`** 创建端口，存入**裸指针** vector | `include/core/port_manager.hh:154-155`（`std::vector<SlavePort*> upstream_ports` / `std::vector<MasterPort*> downstream_ports`）、`:170` / `:185`（`new UpstreamPort<Owner>` / `new DownstreamPort<Owner>`） |
| `PortManager` **无析构函数** ⇒ 不释放任何端口 | `port_manager.hh`（全类无 `~PortManager`） |
| `PortManager` 是 `SimObject` 的 `std::unique_ptr` 成员 ⇒ 生命周期 = 模块生命周期 | `include/core/sim_object.hh:76`（`std::unique_ptr<PortManager> port_manager`）、`:244-246`（懒建） |
| ⚠️ **既有设计声明**：「PortManager 是**非拥有型注册表**（无析构函数, 已存在的事实）」；`mirrorExisting*` 的端口是**外部拥有**的，调用方保证其生命周期 ≥ PortManager | `port_manager.hh:196-200`（`P0 D.1 fix` 注释） |
| 创建点：仅 `ModuleFactory` 的 exposed/Step 7c/7d 装配路径 | `src/core/module_factory.cc:790`、`:792`、`:811`、`:815`、`:931`、`:987` |
| 对照组：框架的 ChStream 端口**已有属主** | `module_factory.hh:45-46`（`ch_initiator_ports_` / `ch_target_ports_` 均为 `unique_ptr` vector） |
| **实测泄漏** | `[tlm_unit][packet-plane]`（ASan）⇒ **8 处分配 / 1808 字节**，栈 = `PortManager::addUpstreamPort @ port_manager.hh:170` ← `ModuleFactory::instantiateAll @ module_factory.cc:811` ← `test_tlm_unit_packet_plane.cc:139`（**故意失败**的装配） |

⇒ **F-3 精确作用域 = 仅 `PortManager::addUpstreamPort/addDownstreamPort` 创建的 `UpstreamPort<Owner>` / `DownstreamPort<Owner>` 两类端口**；`mirrorExisting*` 的端口**不在**其内。

### 2.2 为何不能「直接给 `PortManager` 加析构 delete」

`mirrorExisting*` 登记的端口是**外部拥有**（如 `TlmUnit` 自建的 `TlmUnitPacketPort*`、PoC 的壳端口）⇒ 析构时 `delete` 会**误删他人端口** ⇒ 与 `P0 D.1 fix` 的既有设计直接冲突 ⇒ **必须区分「自建」与「mirror」**（现状 `mirrorExisting*` **不**入 vector ⇒ 区分已在数据面上存在 ✓）。

### 2.3 三个修法选项

| 选项 | 做法 | 优点 | 代价 / 风险 |
|---|---|---|---|
| **①（推荐）** `PortManager` 自持**自建**端口 | `upstream_ports`/`downstream_ports` 改 `std::vector<std::unique_ptr<SlavePort/MasterPort>>`；`mirrorExisting*` 仍**不入** vector（现状不变）；对外 `getUpstreamPort` 等仍返裸指针 | 改动**局部**（2 个成员类型 + 2 处 `new`→`make_unique`）；不与 `P0 D.1` 冲突；语义零变化 | 需核 `PortManager` 是否被拷贝（若被拷贝 ⇒ `unique_ptr` 不可拷贝 ⇒ 需确认现状已不可拷贝或加 `= delete`） |
| ② 由**属主模块**自持 | `SimObject` 加 `owned_ports_`（`unique_ptr` vector），`PortManager` 只做非拥有登记 | 归属显式、贴近「谁创建谁负责」 | 触及 `SimObject`（**冻结面之外但更核心**）⇒ 影响面更大；`PortManager` 失去创建能力（API 破坏） |
| ③ 登记为**已接受债务** | 明确「`PortManager` 端口进程级不回收」⇒ 写进 ADR + ASan 抑制清单 | 零改动 | ⚠️ **CI ASan 腿无法绿**（或需抑制 ⇒ 削弱安全网）⇒ **与用户「补 CI」目标冲突** |

### 2.4 生命周期顺序核验（选项 ① 的安全性）

`ModuleFactory` 成员声明序（`module_factory.hh:43-47`）：`instances` → `stream_adapters_` → `ch_initiator_ports_` → `ch_target_ports_` → **`port_pairs_`** ⇒ **析构序相反** ⇒ `port_pairs_`（连接登记）**先**死 ⇒ 模块（含其 `PortManager` 端口）**后**死 ⇒ ✅ **端口的 `pair` 裸指针在其存活期内有效**（与本仓刚修的 PoC `PortPair` 归属同构，见 §五）。

---

## 三 · F-1 · 装配期环检测不区分方向

### 3.1 事实证据（实读）

| 事实 | 位置 |
|---|---|
| 装配期三色 DFS 建图：节点 = 端口 `getOwner()`；边 = `port_pairs_` 中「含 `TlmUnitPacketPort*` 一侧且**两端 owner 均非空**」的 `PortPair`，**每对只贡献一个方向**（`side_a→side_b`） | `src/core/module_factory.cc:1942-1952` |
| 回边 ⇒ `fail_hard("TlmUnit 装配期检测到环: " + path)` | `module_factory.cc:1975` |
| 全仓**唯一** `TlmUnit` 派生类是 `poc::PocTlmUnit`；core `TlmUnit` 基类**不创建**任何 `TlmUnitPacketPort*` ⇒ **当前无经工厂装配的 TlmUnit Packet 边可遍历** ⇒ 缺陷**未暴露** | `include/poc/poc_unit.hh:170`（唯一派生类）；`include/core/tlm_unit.hh`（基类无建端口代码）；`module_factory.cc:1691-1703`（工厂只从 `PortManager` 取**已注册**端口） |
| PoC 拓扑**不经工厂**（手工 `PortPair`，类不进注册表）⇒ **不在**该检测覆盖内 | `include/poc/poc_topology.hh`；`ADR-X.22`/`ADR-X.18` 2026-12-04 SU 的「人工确认无环」过渡纪律仍有效 |
| **PoC 拓扑在「无方向」有向图上确实含 2-环**：`A→M`（请求）+ `M→A`（响应）⇒ 一旦经工厂装配即被误拒 | `src/poc/poc_topology.cc:25-34`（`A.req_out ⇄ M.req_in` + `M.resp_out ⇄ A.resp_in`） |

⇒ 「不成环」的准确表述：**按方向标注分解后，每个方向的子图是简单路径**（请求 {A→M→C}、响应 {C→M→A}）；不成环靠 ① codec 的方向校验（`require_direction`，响应包不被当作请求处理）② M1 后的**注册投递**（每跳 = 入队 + 下一拍 drain ⇒ 无栈递归）。

### 3.2 为何「方向」在装配期难判定（**这是需要 architect 裁决的真正难点**）

- 方向语义由**运行时包类型**（`PKT_REQ`/`PKT_RESP`）承载，**装配期不可知**；
- 端口**角色**（Master/Slave）**不等于**方向语义：`A.req_out`（Master）与 `A.resp_in`（Slave）都是 Slave→Master 方向的接收侧；
- 端口**名字后缀**（`req_*`/`resp_*`）携带方向，但**命名不是契约**（`ADR-X.21` D3b 的四后缀仅是 exposed 端点的**解析**规则）。

⇒ ⇒ **不能简单「按 Master/Slave 分解」**（那会把 {A→M→C, C→M→A} 判成两个 2-环）。⚠️ 这也是 `ADR-X.18` **E-1**（不采纳运行时 `hop_count` 深度守卫）讨论过的同类难题（合法深拓扑与环在单一维度上不可区分）⇒ ⇒ **F-1 与 E-1 是同一个问题的两半** ⇒ **必须由 architect 统一裁决**。

### 3.3 三个修法选项

| 选项 | 做法 | 优点 | 代价 / 风险 |
|---|---|---|---|
| **①（推荐，待裁决）** 环检测**改为「同方向子图」判定** + 方向来源**显式化** | 装配期引入**显式方向标注**（如连接条目带 `direction: req|rsp`，或按端口**角色对**分类：`req_out`↔`req_in` 为请求方向、`resp_out`↔`resp_in` 为响应方向）⇒ 各方向子图**分别**判环 | 保留**装配期 fail-loud**（不依赖运行时） | 需**方向来源**成为契约（JSON schema 扩展或端口命名约定升格）⇒ 触及 `ADR-X.21` D3/D3b 与装配 schema |
| ② 收窄为「只查**单向**（请求方向）边」 | 检测只对「主端→从端且属请求语义」的边建图 | 改动小 | 同 ③ 的方向来源问题；且**放弃**响应方向成环检测 ⇒ 覆盖面变窄 |
| ③ 改为**运行时**检测（借方向标记 + 账本） | 装配期不判环；改由运行时「同一事务身份在同方向反复出现」判环 | 复用已有的方向标记与账本（`TransactionTracker`）⇒ 无需新的装配期方向契约 | ⛔ 与 `ADR-X.18` **E-1** 的否决理由**同源**（合法深拓扑与环在单维度不可区分）⇒ 需 architect 明确是否**推翻 E-1**（并记推翻理由） |

⇒ ⇒ **三个选项的共同前提 = 「方向从哪来」必须成为契约** ⇒ 这是**架构决策**，不应由 builder 代定。

---

## 四 · 需要 architect 裁决的 2 个问题（可判定）

> **Q1（端口所有权模型）**：`PortManager` 自建的 `UpstreamPort`/`DownstreamPort` 应由**谁**持有？
> - **Q1-a（推荐）**：由 `PortManager` 自己持有（`unique_ptr` vector，仅自建端口；`mirrorExisting*` 不入 vector ⇒ 不与 `P0 D.1` 冲突）⇒ 修法局部、语义零变化；
> - **Q1-b**：由属主模块持有（`SimObject` 加 `owned_ports_`）⇒ 归属显式但触及更核心的 `SimObject`；
> - **Q1-c**：接受「进程级不回收」为已接受债务 ⇒ ⚠️ CI ASan 腿无法绿（与用户「补 CI」目标冲突）。
>
> **Q2（环检测义务的语义与方向来源）**：`ADR-X.21` 2026-12-04 SU 登记的「装配期环检测 ⇒ 硬错误」义务，在**方向不可知**的现实下应当如何收窄/改写？
> - **Q2-a（推荐）**：义务保留为**装配期 fail-loud**，但检测**按方向子图分别进行**，且「方向来源」升格为**显式契约**（需裁定来源：JSON 连接条目扩展 vs 端口命名约定升格）；
> - **Q2-b**：义务收窄为「只查请求方向」；
> - **Q2-c**：改为**运行时**检测 ⇒ 须显式处理与 `ADR-X.18` E-1 的关系（是否推翻 E-1 + 记理由）。

⚠️ **Q1 与 Q2 都直接触及已签批/Proposed ADR 的决策面**（`ADR-X.15` 端口暴露 / `ADR-X.21` D2+D4 与 2026-12-04 SU / `ADR-X.18` E-1）⇒ **builder 不得代改** ⇒ 需 architect 出具 ADR（新决策）或 ADR `## Status Update`（义务收窄/改写）。

---

## 五 · 建议的 change 形态（供 architect/planner 参考，非最终）

- **change 名建议**：`cpptlm-tlm-unit-assembly-hardening`
- **范围**：F-3（端口所有权，core）+ F-1（环检测方向性，装配面）
- **delta 面**：预计需 `tlm-unit-packet-plane ## MODIFIED`（Q2 若采纳 a/b ⇒ 改写环检测义务句）+ 可能新增 `assembly-port-ownership` capability（Q1）
- **AC 草案**（示例，待 architect 裁决后定稿）：
  1. `PortManager` 自建端口在**模块析构时**被释放 ⇒ ASan 下 `[tlm_unit][packet-plane]` **0 泄漏**（当前 8 处 / 1808 字节）；
  2. `mirrorExisting*` 登记的**外部拥有**端口**不被** `PortManager` 释放（回归断言：mirror 一个栈/外部对象端口 ⇒ 析构后其生命周期不受影响）；
  3. 环检测在「双向单元对 + 合法请求/响应」拓扑下**不误判**（正例）**且**在「同方向真环」下**仍 fail-loud**（反例 ⇒ 判据不得退化为恒真）；
  4. 零回归：`[tlm_unit]` / `[simmodule]` 全绿；`--list-types` 逐行一致；**CI `Debug+ASan` 腿可绿**（即 `[tlm_unit][packet-plane]` 与 `[tlm_unit][poc]` 在 ASan 下 0 泄漏）。
- ⚠️ **AC-3 是本项的判别力要害**：环检测既不能误拒合法双向拓扑、也不能放过真环 ⇒ 两条断言必须成对。

---

## 六 · 下一步（分工）

| 角色 | 动作 |
|---|---|
| **architect** | 裁决 Q1 / Q2 ⇒ 出具 ADR（新决策）或 ADR `## Status Update`；产出「装配面硬化」的决策面文档（oracle → critic 双审） |
| **planner** | 据 architect 决策起草 improvement + change（`cpptlm-tlm-unit-assembly-hardening`）与 AC |
| **builder** | 实施（core 写集）+ 逐 AC 取证（verifier）+ 归档 |
| **CI** | 修完后 `Debug+ASan` 腿方可作绿门 ⇒ 「补 CI」目标达成 |

⚠️ **builder 侧的边界**：可继续做**只读取证**与**测试夹具准备**（如为 Q2 的正/反例构造装配夹具）；⛔ **不得**代改 `PortManager` 所有权模型或 ADR 的环检测义务句。
