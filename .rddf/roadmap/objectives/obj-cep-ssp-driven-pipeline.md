# Objective: SSP 驱动的合成流水线（SSP × 拓扑模板 → 拓扑 JSON + 协议引擎 → 端到端仿真）

> **性质**：**planner 产出**（目标叙事 + 实施路径面）。回答「按什么次序、闭什么缺口、谁来做、门禁是什么」。
> **⛔ 不是真源**：协议语义以 `docs/adr/ADR-CEP-*.md` 为准；实测状态以 §4.0 与 §6 的**当场重跑**为准；量产面一律**命令实测**（⚠️ 本文**不复算**任何计数）。
> **状态更新（2026-11-29 · 三个 change 全部归档）**：SYN-2（Entry #565）· SYN-1（#566/#567）· SYN-3（#568/#569）**均已归档** ⇒ §6 的**必达-1~8 全部达成**（逐条证据见 §6「当前」列 + 三份验收报告）⇒ 本 objective 的 DoD **已满足**。⛔ 但**档位不变**：交付物只到「**档 0（拓扑级 E2E 装置）**」—— ⛔ 不得读成「协议语义已验证 / 时序已建 / 支持任意协议 / 闭合了仿真回环」。
> **状态更新（2026-11-27 · 新建 · metis 1 轮已处置）**：本 objective 是**第三个跨 sprint 复杂目标**（触发依据见 §1.1）⇒ 与前两个 **并列**，⛔ 不取代、不合并：`obj-cep-platform`（⏸ 暂存归档 · 终态 DoD 仍挂起）· `obj-cep-custom-protocol`（S1 已交付，S2/S3 未立项）。
> **编号空间（⛔ 必读）**：本 objective 的一切单元 id 以 **`SYN-`** 为前缀（`SYN-1..` 队列 / `SYN-T..` 子任务 / `SYN-Q..` 研究问题 / `SYN-D..` 待裁）。⚠️ **禁止**使用裸 `Q-n` / `I-n` / `P-n` / `W-n`（已被 `obj-cep-platform-remaining` 占用）与 `CP-*`（已被 `obj-cep-custom-protocol` 占用）—— 复用即制造「同一 id 指两件事」的寻址歧义。
> **关联 ADR（架构锚点）**：`ADR-CEP-24`（SSP 声明面 · 决策 2 / 2.2 / 6.2）· `ADR-CEP-18` 决策 4（§8 F5：SSP → **插件**生成）· `ADR-CEP-12`（实例声明面 · 「协议**是什么**」vs「怎么投影」分层）· `ADR-CEP-07` 决策 3（插件注册）· `ADR-CEP-00` 决策 1（代码归口 / 设计权威分层）· `ADR-CEP-20` 决策 6（证据**档位**）
> **关联台账**：`obj-cep-platform.md` §11（**CEP 全域台账**）—— 本 objective 的立项 / 授权 Entry 一律追加到该文件 §11，⛔ 本文件**不另立台账**（见 §11）。

---

## §0 Goal

> **一句话**：把「**协议声明（SSP）**」变成「**可跑的 SoC**」—— 以 `SSP × 拓扑模板` 为输入，**确定性地**合成出（a）具体拓扑 JSON、（b）与之匹配的协议引擎，然后**端到端跑一次仿真**，并留下**能被另一个仓整套抄走**的示例。

### 0.1 存在理由（一句话）

仓内**已经有**一张能跑的 CEP E2E 拓扑（`configs/cep_mesh_e2e.json`：`TrafficGenTLM` → `StubCacheEndpointTLM` → `CohIfNICTLM` → `CepMeshInterconnect`(2×2) → `CohIfResponderTLM`），判据在 `test/test_cep_mesh_e2e.cc`（`nic_b_recv > 0`）。
⇒ 但它是**手写的**，且**协议引擎与 SSP 之间没有任何绑定**：换一个 SSP，这张网**不会变**。本 objective 就是让「**改 SSP 一格 → 重生成 → 仿真行为随之变化**」这条单向数据流**成立且可复现**。

### 0.2 DoD（**分层** —— 必达 / 条件达成）

| 层 | 判据（可机器判） | 载体 |
|---|---|---|
| **必达-1（引擎）** | **SSP 驱动引擎**：同一 SSP + 同事件序列 ⇒ 同结果；**改 SSP 一格 ⇒ 行为随之变化**（判别力）；引擎**注册一次**、以 `params` 选 SSP | 单测正/反 |
| **必达-2（生成）** | `SSP × 模板 → 拓扑 JSON`：**幂等**（同输入两次字节相同，⛔ **必要不充分**）+ **两条反向**：① 换 SSP ⇒ 指定字段**必变** ② 模板缺必填槽 / 引用不存在的 SSP 或实例 ⇒ **非零退出 + 固定红因签名**（fail-closed） | 生成器 `--check` + 负控 fixture |
| **必达-3（越权拒绝）** | **`fillable` 白名单是行为判据**：模板要求生成器填一个**白名单外**字段 ⇒ **红**（⛔ 不是自证字段） | 负控 fixture |
| **必达-4（生成物可用）** | 生成的拓扑 JSON 通过 `[IAG-01]~[IAG-10]` 且通过 `config_type_registration_check` | ctest（生成物落**确定名**目录，⛔ 不污染 `configs/`） |
| **必达-5（落点与冻结边界）** | `configs/cep/std/*.json`（⛔ **不得**用 `**`）**逐件**在 M1 冻结集 · `user/` **不在**该 glob · **`configs/cep/` 根零 `.json`** · 同名按 **`id`**（⛔ 不按文件名） | 新闸 `cep_ssp_layout_check.sh`（**10 条规则 × 红因签名断言** + **零残留 grep** + **空 glob 断言** + ≥2 决定性变异）|
| **必达-6（E2E 一条命令）** | 一条命令跑完「生成 → **仿真器** → 4 件套 → 断言」：**协议路径收发计数 > 0** · **洞命中 = 0** · `verification_mode` / `verification_scope` **档位声明**齐备 | 包装脚本 + 产物断言 |
| **必达-7（用户自定义路径）** | E2E 必须产出**一个 `family: user-defined` + `protocol_version: user:<id>` 的实例**，并通过 `[IAG-09]`/`[IAG-10]` | E2E 产物 + 闸 PASS |
| **必达-8（可抄走）** | 示例 = 模板 + 生成物 + **3 条命令** + 期望输出摘要；从零重跑成功（⛔ 无手工步骤） | `scripts/test/cep_ssp_e2e_check.sh` |

⚠️ **DoD 分层纪律**：必达-1~8 **全部**达成前不得标记完成；⛔ 不得以「必达-2 幂等绿」代替必达-6（**假生成器也幂等**）；⛔ 不得以「Catch2 用例产 4 件套」代替必达-6（**产出者必须是仿真器**，见 §4.3 的 T-1）。

### 0.3 表述纪律（⛔ 随引用传播）

- ✅ 可说：「**SSP 驱动的端到端示例已跑通**」「声明 → 拓扑 JSON → 引擎 → 仿真的链路已闭合」；
- ⛔ 不得说：「**协议语义已验证**」（零时序 · 属 `ADR-CEP-25`/S2）·「**时序 / hop 已建**」·「**支持任意协议**」（体裁限制）·「本仓产物是 **ArchForge 的拓扑设计真源**」；
- ⛔ **不得说「由 SSP 生成了插件代码」** —— 本 objective 的实际形态是「**一个通用引擎 + SSP 数据驱动**」（见 §4.2 的 `SYN-D2`）；用户原话「生成插件」在本文件里**显式重定义**为这条路线，验收时不得据此索要生成出来的 `.hh`。

### 0.4 metis 1 轮处置（**落盘载体** · 2026-11-27）

> metis 提出 13 条（6 节）。**全部处置**如下；标「已改」者已在本次重写中落进正文。

| # | metis 的 finding | 处置 |
|:--:|---|---|
| 1 | 真实验收直觉 = **「抄得走」**，不是字节幂等；且治理类判据（三形态/落点）与交付类判据同权重会误判完成门槛 | ✅ 已改：新增 **必达-8「可抄走」**；必达-5（治理）与必达-6/7/8（交付）**分层列示** |
| 2 | 用户要看的是「**改 SSP 一格 → 重生成 → 行为变**」这条单向链；只有必达-5 摸到它 | ✅ 已改：拆成 **必达-1（引擎判别力）+ 必达-2 反向 ①（换 SSP 必变）** 两条独立判据 |
| 3 | 用户默认「**已有一张能跑的 CEP 网**」，我的文档像在从零造 ⇒ 必被追问「跟我那张什么关系」 | ✅ 已改：新增 §0.1 存在理由 + §1.2 断点 ⑥（点名 `configs/cep_mesh_e2e.json` 与 `nic_b_recv > 0`）|
| 4 | 用户第一件事是「**把我的协议塞进去**」；而仓内 **0 个 user-defined 实例** ⇒ 必撞「只有夹具级证据」的墙 | ✅ 已改：新增 **必达-7**（E2E 必须产 user-defined 实例） |
| 5 | 漏掉「理所应当」：示例应能被 `cpptlm_sim <config>` 直接跑；而今天 4 件套产出者是 **Catch2** | ✅ 已改：§4.3 的 **T-1** 直面该结构性缺口（仿真器须能产 metrics/档位，或显式降级并改名） |
| 6 | **「拓扑模板」有三种互不兼容读法**；且 §3「复用 `topology_generator.py` 骨架」是**错的**（其产物无 `cep` 段、`BusSim`/`Arbiter` 未注册） | ✅ 已改：§3 删除该句并**写明不可直接用**（实测 `BusSim` 注册数 = 0）；模板概念在 §4.2 正名为**「生成模板」**（⛔ 与 `configs/templates/` 的**模块蓝图**、`extends` 的**配置继承**区分）|
| 7 | **「生成插件」与「零代码生成」名实不符** ⇒ 验收时会争「我的插件在哪」 | ✅ 已改：§0.3 新增该禁令 + §4.2 `SYN-D2` 显式重定义 |
| 8 | **最小骨架清单连不通**：缺 `TrafficGenTLM` 与 `StubCacheEndpointTLM` ⇒ 零流量 ⇒ 必达-6 永远红 | ✅ 已改：§4.3 骨架**按已验证可连通的 6 模块**重写 |
| 9 | **「与 `protocol_instances` 同构」与「`std/`+`user/` 双目录」自相矛盾**（字符串只能指一个文件）| ✅ 已改：§4.1 引入**索引文件**（`configs/cep/ssps.index.json`）承载路径列表 ⇒ 三形态不变 + 双目录可行；「跨文件 `id` 唯一性」写成 AC |
| 10 | **「来源可归因」借错名字**（审计 D-4 是 schema 缺 `family` 字段，不是工具层 provenance）| ✅ 已改：§4.2 改称「**字段级 provenance**」，并注明**不**解决 D-4 |
| 11 | **`fillable` / `--explain` / 「来源可归因」三件套无消费者** ⇒ slop | ✅ 已改：`fillable` 升级为 **必达-3 的越权拒绝行为**；`--explain` **删除**（§9 的 SYN-Q2 一并删） |
| 12 | **「幂等（字节相同）」是空转判据**（原样复制模板也幂等）| ✅ 已改：必达-2 明确「**必要不充分**」+ 两条反向 |
| 13 | **「模板 schema」无校验器** ⇒ 纸面 schema | ✅ 已改：降级为「模板 **结构与负控样例**」+ 由生成器的**红因签名**承担判别（⛔ 不主张 JSON-Schema 校验器） |
| 14 | **必达-2（原必达-2）不可验**：`std` 在冻结集**必须改** `cep_freeze_check.sh` 的 `FROZEN_GLOBS` + `--update --authorized-by`（**先落 Entry**）| ✅ 已改：§4.1 把它列为**前置与任务**，并点名 `cep_freeze_check.sh` + manifest |
| 15 | **模板落 `configs/cep/templates/` 会被 `config_type_registration_check.sh` 扫到**（`os.walk("configs")`，只排除 `param_rules`）⇒ 与必达-4 直接冲突 | ✅ 已改：§4.2 明确两条路（放 `configs/` 外 / **把该目录加入该闸的排除表**，同 `param_rules` 先例）⇒ 取**加入排除表**并列为 SYN-2 任务 |
| 16 | **必达-6 假绿三分**：① 4 件套产出者是 Catch2 ② 计数无 CLI 出口 ③ 档位登记挂 `cep_e2e_runs.jsonl` / `run_tiers.json` / `07 号 SU`（冻结链）| ✅ 已改：§4.3 逐条点名（T-1 / T-2 / T-3），并把三条登记义务写进 SYN-3 的 AC |
| 17 | **流量从哪来**是致命缺口（有现成解）| ✅ 已改：§4.3 强制「必须有发起者」 |
| 18 | **同名即红的可判形态**：按 `id` 不按文件名 · 递归收集且拒子目录 · 根目录零 `.json` · `std` glob 逐字 `configs/cep/std/*.json` | ✅ 已改：必达-5 逐字钉死 4 条 |
| 19 | **`ssps.json` 迁出打断 ≥15 处硬编码消费者**（含 `scripts/test/cep_ssp_check.sh` · `cep_freeze_check.sh` · `test/cep_adr_parser.hh` 的**文本级**解析）⇒ 最可能的项目级失败点 | ✅ 已改：§4.1 `SYN-T1` 逐类列出迁移任务（T1a/T1b/T1c） |
| 20 | **顺序**：SYN-2 不依赖 SYN-1；迁移高风险宜后置；`std/user` 最终形态应由生成器实测反向决定 | ✅ 已改：队列改为 **SYN-2 → SYN-1 → SYN-3**（§4.0）|
| 21 | 空输入：`cep.ssps: []` 该红（与「显式给空 ⇒ 红」同口径）| ✅ 已改：必达-5 相邻 AC 明写 |
| 22 | 生成器写盘非原子 | ✅ 已改：§4.2 任务含 `os.replace` |
| 23 | §11 需说明「已归档 objective 的 §11 仍是 append 目标」 | ✅ 已改：§11 末段 |

> **2026-11-27 · 三份范围前置裁决已出（v2 · 经 oracle 1 轮 `REJECT` 后重写）**：`.rddf/reviews/cep-ssp-pipeline-rulings.md`（裁决）+ `.rddf/reviews/cep-ssp-pipeline-oracle.md`（审稿记录）。⚠️ **v2 取代 v1**：v1 有 3 处事实硬错（引擎纯虚面 = **10** 条不是 4 · `AnchorInfo` **无判别列** · flit 计数 **≠** `total_transactions`）+ 2 处自相矛盾，oracle 判 `REJECT` ⇒ v2 已逐条闭合。**9 条处置**见下表的 §4.2/§4.3/§4.4 与 §2/§8 回填。

---

## §1 Background

### 1.1 用户指令（触发依据 · 逐字）

> 「SSP × 已给定的拓扑（或拓扑模板）→ 具体的拓扑 JSON（bridge 绑定 + 协议相关参数填充 + 生成插件）→ 端到端仿真」
> 「先不要考虑 ArchForge 越权的问题，我们要在本仓实现**完整的端到端示例，包括拓扑骨架示例**，这样 ArchForge 就有稳固的示例为参考」
> 「我同意你的理解」（= 拓扑 JSON 仍是仿真输入 · SSP 是上游语义真源 · 缺的是「SSP → 绑定/参数/引擎」这一层）

⇒ **范围由用户直接给定**；本 objective 只负责拆成可执行队列 + 可机器判 DoD。

### 1.2 现状六断点（实测 · 逐条锚点）

| # | 断点 | 锚点 |
|:--:|---|---|
| 1 | 仿真**唯一**输入 = 拓扑 JSON（CLI 位置参数 `config_path`） | `src/main.cpp` |
| 2 | 拓扑生成器只做**物理结构**（`mesh/ring/bus/hierarchical/crossbar` ← `rows/cols/num_nodes`）⇒ **不知道协议**；且其 `Bus` 映射到 **`BusSim`（未注册）** ⇒ 产物**不可直接用于** `configs/` | `scripts/topology/topology_generator.py`（实测 `BusSim` 在注册表出现 **0** 次）· `docs/architecture/10-topology-generation-management-system.md` |
| 3 | 协议绑定**手写**（`cep.protocol_instances` = **路径** · `cep.bridges[].protocol_instance` = **实例 id**） | `configs/cep_ualink_pe_minimal.json` |
| 4 | SSP 只被**校验/解释**消费（`[IAG-09]/[IAG-10]` + 档 0 解释器）⇒ **不产出**任何可运行物 | `instance_assembly_loader.hh` · `ssp_interpreter.hh` |
| 5 | **`cep.ssps` 不可配置**（硬编码 `kDefaultSspsPath`），而同一 loader 的 `cep.protocol_instances` 支持「路径 / 内联 / 缺省」**三形态** | `instance_assembly_loader.hh` |
| 6 | ⭐ **已有一张能跑的 CEP E2E 拓扑，但手写且不含协议引擎 ↔ SSP 绑定**：`TrafficGenTLM` → `StubCacheEndpointTLM` → `CohIfNICTLM` → `CepMeshInterconnect`(2×2) → `CohIfResponderTLM`，判据 `nic_b_recv > 0` | `configs/cep_mesh_e2e.json` · `test/test_cep_mesh_e2e.cc` |
| 7 | **4 件套的产出者是 Catch2 用例，不是仿真器**：`cep_experiment_run.sh` 调 `$BIN "[cep][ssp][emit]"`；`src/main.cpp` 只产 `topology.dot` 与 `output/stats_stream.jsonl`，**不产 `metrics.json`** | `scripts/test/cep_experiment_run.sh` · `src/main.cpp` |

⇒ 1~7 合起来 = 「**协议声明到不了仿真**」。

### 1.3 权威分层纪律（本 objective **不改**它）

`ADR-CEP-00` 决策 1 逐字：**归 ArchForge 真源 2** = 协议语义建模 + 协议取舍类 ADR + **topology 探索研究**；**归 CppTLM 真源 1** = 框架级能力。
⇒ 本 objective 在 CppTLM 侧做「**给定骨架**的绑定 / 填充 / 引擎 / 仿真」，产出**可运行的参考示例**供 ArchForge 参考。⚠️ **两条纪律**：① ⛔ 不主张本仓是拓扑**设计**权威；② ⛔ 不得据此改 `ADR-CEP-00` 决策 1（那属 architect 决策）。

### 1.4 为什么现在做

1. SSP 侧前置已具备：声明面 + loader（E1~E16）+ 解释器（掩码两形态）+ 档 0 实验 4 件套 + `[IAG-10]`（批①/② 已归档）。
2. 协议与仿真的**最后一公里缺环**已被审计确证（`.rddf/reviews/cep-ssp-taxonomy-test-audit.md`：E2E **1/6 族** · **0 个 user-defined 实例**）。
3. S2/S3 **均未到立项条件**（S2 需 `ADR-CEP-25`；S3 需 MSD 缺件）⇒ 本 objective 是**当前唯一可推进**的实质线。

---

## §2 范围

### In Scope

- **协议引擎**：SSP 声明驱动的可注册引擎（通用引擎 + `params` 选 SSP）。
- **生成模板 + 生成器**：模板（骨架 + 协议槽 + 可填空位）+ `SSP × 模板 → 拓扑 JSON`（幂等 + 反向判别 + **越权拒绝** + fail-closed 红因签名）。
- **SSP 落点与可配置定位**：`configs/cep/{std,user}/` + 索引文件 + `cep.ssps` 三形态 + 冻结边界 + 同名（按 `id`）唯一性。
- **端到端仿真**：生成 → **仿真器** → 4 件套 → 断言（计数 > 0 · 洞命中 0 · 档位声明）+ **一个 user-defined 实例**。
- **示例固化**：可**整套抄走**的模板 + 生成物 + 3 条命令 + 期望输出。

### ⛔ Out of Scope（逐条）

1. **瞬态态 / 在飞事务**生成（= `obj-cep-custom-protocol` 的 **S3** / `ADR-CEP-26` · 前置 = MSD 缺件）。
2. **协议语义层 hop / 时序**（= **S2** / `ADR-CEP-25`）⇒ 本 objective 的 E2E **零时序**。
3. **多状态机 / 证书式体裁**（审计 D-5）。
4. **拓扑结构的设计与探索**（ArchForge 真源 2）。
5. **组合接缝（C10）** 与 `combination_capabilities` 的生成（C10 仍 SKIP）。
6. **`ArchForge` 侧任何改动**。
7. **`fillable` / provenance 的 JSON-Schema 校验器**（降级为生成器红因签名承担，见 §0.4 #13）。
8. ⭐ **出站响应策略（6 条响应流）的声明化表达** —— `SYN-D2` 裁定其为「**协议中立固定策略**」，而**完整 6 个手写引擎的响应 glue**（含 MESIF `E-3`/`E-4` 那类上下文相关转移）**不可由声明面表达** ⇒ 登记为**表达力边界**，⛔ 本 objective 不主张能替代手写引擎，⛔ 不得为表达它而引入 DSL（撞 `ADR-CEP-24` 决策 1.3）。
9. **私有事件判别位的扩展**（`CohIfBundle` 无事件名字段、`BUNDLE_FIELD_WIDTH` 编译期锁死、`Perm`4×`SnoopType`3 判别空间不足）⇒ 属载体现状，⛔ 本 objective 不改 bundle。

---

## §3 架构依据（引用 · 不复述 · 并**否定**一条复用设想）

| 主题 | 依据 |
|---|---|
| SSP 声明面 | `ADR-CEP-24` 决策 2（独立面 · 数据驱动）· 2.2（机器可序列化 / **可逐格 diff** / 来源可归因）· 6.2（双真源收敛） |
| 引擎与插件 | `ADR-CEP-18` 决策 4（**SSP → 插件**；⛔ 不是 Murϕ FSM）· `ADR-CEP-07` 决策 3（`REGISTER_MODULE`） |
| 实例声明面 | `ADR-CEP-12`（13 必含 + 1 可选；「协议**是什么**」与「怎么投影」分层） |
| 权威分层 | `ADR-CEP-00` 决策 1 |
| 证据档位 | `ADR-CEP-20` 决策 6（⛔ 档 0 不得冒充满档 · ⛔ 跨档聚合） |
| **骨架底稿** | ⭐ **`configs/cep_mesh_e2e.json`（6 模块 · 已验证 `nic_b_recv > 0`）+ `configs/interconnect/cep_mesh_2x2.json`** —— 本 objective 的拓扑以它为底稿 |
| ⛔ **不可复用** | `scripts/topology/topology_generator.py`：其产物**无 `cep` 段**、`Bus` 映射 **`BusSim` 未注册**、`Arbiter` 亦非 `ArbiterTLM*` ⇒ **不可直接作为 `configs/` 输入**。⇒ 只**借鉴其 mesh 参数化思路**（`rows/cols` → 模块与连接） |

---

## §4 Phases & Changes

### 4.0 排队总表（**权威** · 3 个 change · 串行 · 顺序按 metis 建议重排）

| # | change 名（提案） | 主题 | 占用 openspec slot | 前置 | 状态 |
|:--:|---|---|:--:|---|---|
| **SYN-2** | `cep-topology-synthesis` | **引擎 + 模板 + 生成器**（`--ssp-file <path>` 直收路径，**不**依赖 SYN-1） | ✅ 占 1 | 无 ⇒ **可立即立项** | ✅ **已归档**（2026-11-27 · Entry #565）|
| **SYN-1** | `cep-ssp-config-surface` | `cep.ssps` **四形态**（文件 / **目录** / 内联 / 缺省）+ `configs/cep/{std,user}/` + 冻结边界 + **消费者零残留迁移**（⛔ 不用计数口径）| ✅ 占 1 | SYN-2（已归档 ✅）| ✅ **已归档**（2026-11-28 · Entry #566 立项 → #567 归档 + 验收 AC 23/23）|
| **SYN-3** | `cep-ssp-e2e-demo` | E2E：生成 → **仿真器** → 4 件套 + 断言 + **user-defined 实例** + 3 条命令复现 | ✅ 占 1 | SYN-1 + SYN-2 | ✅ **已归档**（2026-11-29 · Entry #568 立项 → #569 归档 + 验收 AC 23/23）|

> **为何 SYN-2 在前**（metis 建议 · 采纳）：① SYN-2 无依赖（生成器可直收 `--ssp-file`）；② SYN-1 是**迁移既有判据**的高风险动作 ⇒ 放在生成器验证之后，若真触发 Kill，已交付的生成器不至于白费；③ `std/`+`user/` 的最终形态（单文件 / 索引 / 路径数组）应由**生成器实测需求反向决定**，⛔ 不先拍定再让生成器迁就。
> ⚠️ **删除 / 重排**本表任一行 ⇒ 必须按 `obj-cep-platform §4.7` 的状态更新协议执行，并在 §11 追加 Entry。

### 4.1 依赖图

```
SYN-2（引擎 + 模板 + 生成器）
   ├──→ SYN-1（落点/冻结/消费者迁移）──┐
   └──────────────────────────────────┴──→ SYN-3（E2E + 示例）
```

### 4.2 SYN-2 · `cep-topology-synthesis`（核心 · 先做）

> ⚠️ **本节的 v2 回填（`SYN-D2`）**：引擎纯虚面 = **10 条**（不是 4 条）；跨 Stub↔PE 边界的流只有 **5 条**；`anchor → 回调` **不可唯一推导**（`AnchorInfo` 无判别列）；`Cap/Grow/Prune/Report` **不需要** `event_map`（本地权限转移由 perm 投影承担）；`event_map` 落**独立声明源**，⛔ 不落实例声明（`ADR-CEP-12` 派生副本 + 逐字段严格）。

**先裁（`SYN-D2` · 已裁 · v2）**：**取 (a) 通用引擎壳**（⛔ 不取代码生成），**三段分工**：

| 段 | 是否声明驱动 |
|---|---|
| **状态迁移面** | ✅ SSP 数据驱动（`ssp_interpreter` 已证）|
| **入站事件映射**（回调 → SSP 事件）| ⚠️ **声明驱动但必须显式**（`event_map`，允许**序列**/空）—— 不可推导 |
| **出站响应策略**（6 条响应流）| ❌ **协议中立固定策略**（不属于协议语义）|

**任务**：
| id | 内容 |
|---|---|
| `SYN-T2a` | **通用引擎** `SspDrivenProtocolEngine`：实现**全部 10 条**纯虚；E2E **只激活 5 条**跨边界流（其余 5 条记账/空实现 + 注释说明）；`REGISTER_MODULE` **一次**；`params.ssp_id` / `params.ssp_doc_path` / `params.event_map_path` |
| `SYN-T2b` | **生成模板**（正名 · ⛔ 与 `configs/templates/` 的**模块蓝图**、`extends` 的**配置继承**区分）：`skeleton`（modules）/ `protocol_slots`（bridge 槽）/ `fillable`（**允许由 SSP 填充**的字段白名单）+ **≥1 个示例** |
| `SYN-T2c` | **模板落点**：`configs/cep/templates/*.template.json` ⇒ **必须**把 `configs/cep/templates` 加入 `config_type_registration_check.sh` 的**排除表**（同 `configs/param_rules` 先例）|
| `SYN-T2d` | **生成器** `tools/ssp_gen_topology.py`：`--ssp-file --template --out`；**幂等**；**越权拒绝**（白名单外字段 ⇒ 红）；**fail-closed**（引用不存在的 SSP/实例 ⇒ 非零退出 + 固定红因签名）；写盘 **`os.replace`**（原子）；**字段级 provenance**（来源 = `ssp`/`instance`/`template`；⚠️ 此 provenance **不**解决审计 D-4）|
| `SYN-T2e` | ⭐ **`event_map` 声明源**：新增 `include/tlm/cep/ssp_event_maps.json` + 同名 schema（`ssp_id` 为键）· **诞生即不冻结**（同 `perm_upgrades.json` 先例）· 内容允许**事件名 / 事件名数组 / 空数组**（对应 E-3/E-4 两种既有形态）· **私有事件缺映射 ⇒ 红**（固定签名）|
| `SYN-T2f` | **负控 4 条**：① 换 SSP ⇒ 指定字段必变 ② 模板缺必填槽 ⇒ 红 ③ 越权字段 ⇒ 红 ④ 幂等 |

**AC**：必达-1 / 必达-2 / 必达-3 / 必达-4（生成物过闸）+ **V-D2-1~5**（见裁决记录 §4）。

> ✅ **SYN-2 已归档（2026-11-27 · Entry #565）** —— 交付与**两处对计划的任务级偏离**（均已落归档件，⛔ 不改上表原文）：
>
> | 计划条目 | 实际实现 | 偏离理由 |
> |---|---|---|
> | `SYN-T2a` 的 `params.ssp_doc_path` / `params.event_map_path` | 引擎**注入式** `set_ssp_tables(doc, event_map, ssp_id)`；模板只填 `params.ssp_id` + `params.event_map_ref` | 「引擎不解析 JSON」是既有纪律（`tilelink_protocol_engine.hh:37`）⇒ design.md D-1.2 |
> | `SYN-T2c` 模板落 `configs/cep/templates/` 并**加排除表** | 落 `configs/cep_templates/`（**无需**排除表） | `configs/cep/` 按 SYN-1 裁决规则 1/8 只认 `std/`+`user/` ⇒ 避开该目录；实测 `config_type_registration_check` 扫到模板且 **rc=0**（`SspDrivenProtocolEngine` 已注册）⇒ 排除表不需要 |
>
> **证据**：`.rddf/reviews/cep-topology-synthesis-verify.md`（AC 9/9）· `openspec/specs/cep-topology-synthesis/spec.md`（5 Requirements）· 6 个 commit `15aa504c`→`288baa6c`。
>
> ⚠️ **两条必须随引用传播的边界**：① 出厂 `ssp_event_maps.json` 是**空表** ⇒ 引擎实测 `ready()==false`（`SSPENG-01`）⇒ ⛔ 不得说「引擎开箱可用」（真映射的逐条转写属 SYN-3）；② AC-2 的「5 条非激活流」判据 = 计数器 + 状态不变（**空实现**）⇒ ⛔ 不得读成「10 流语义完整」。

### 4.3 SYN-1 · `cep-ssp-config-surface`（定位形态 + 冻结边界 + 迁移）

> ⚠️ **本节的 v2 回填（`SYN-D1`）**：`cep.ssps` 当前是 **0 形态**（只有硬编码常量）⇒ 本 change 是**新建**（含**第四形态**）。**取「目录形态」，⛔ 不取索引文件**（索引与「根目录零 `.json`」自相矛盾，且多一层间接 + 需漂移闸）。

**裁定：`cep.ssps` 四形态** = 字符串（**文件**）· 字符串（**目录** ⇒ 扫 `<dir>/std/*.json` + `<dir>/user/*.json` 合并）· 内联（对象/数组）· 缺省（`configs/cep/`）。

**9 条解析规则（缺一条即留洞 · 逐条须有反例）**：
1. 只认 `std/`、`user/` 两个子目录，**不递归**；
2. ⛔ 逃逸：`realpath` 必须仍在给定目录内（防 `..`）；
3. ⛔ **symlink**（冻结按路径匹配、内容却指向外部）；
4. 相对路径**相对 CWD**（与 `kDefaultSspsPath` 现状一致 ⇒ ⛔ 不改既有跨工作目录行为）；
5. 判等前**路径规范化**；
6. **空目录 / 0 个 SSP ⇒ 红**（对齐 `protocol_instances` 的「显式给了却 0 ⇒ 红」）；
7. ⭐ `std/` 文件 ⛔ 不得带 `source: user_defined`；`user/` 文件**必须**带（与 `[IAG-10]` 同源）；
8. 出现其它子目录 / 根级 `.json` ⇒ **红**（⛔ 不静默忽略）；
9. loader 返回**合并后文档**（所有消费者吃整份 doc）。

**任务**：
| id | 内容 |
|---|---|
| `SYN-T1a` | `cep.ssps` **四形态**实现 + 9 条规则 + 「显式给空 ⇒ 红」（含 `[]`）|
| `SYN-T1b` | ⭐ **冻结边界（本 change 的**第一条 AC**）**：`configs/cep/std/*.json` 入 `FROZEN_GLOBS` **+ 新增「glob 匹配数 > 0」断言**（否则空匹配**静默冻结 0 件** ⇒ 迁移后比现状**退化**）· `user/` 不在 glob · `configs/cep/` 根级 `.json` = 0 · 同名按 **`id`** · 旧 `include/tlm/cep/ssps.json` **移出**（C-1b 声明行）· ⛔ 双真源。**前置**：先落 §11 Entry 再 `--update --authorized-by` |
| `SYN-T1c` | ⭐ **消费者迁移**（最可能的项目级失败点）—— ⛔ **不用计数口径**（「N 处都改了」不可判）⇒ 改**零残留 grep 判据**：代码域（`include/ src/ test/ scripts/ tools/ configs/ examples/`）内 `include/tlm/cep/ssps.json` 字面量**命中数 == 0**（豁免清单逐条列出且仅含冻结 ADR/spec 引用；现值 ~19 处，**实施时以 grep 复算**，⛔ 不固化）：① 测试 8 处 ② 闸 3 处（`cep_ssp_check.sh` 的 `DATA=` + D-2/D-3/A-9 · `cep_freeze_check.sh` 枚举行 · `scripts/README.md` 表行）③ 头/文档 5 处（`ssp_interpreter.hh` / `ssp_loader.hh` / `instance_assembly_gate.hh` / `instance_assembly_loader.hh` / `include/tlm/cep/AGENTS.md`）④ ⭐ `test/cep_adr_parser.hh` 的**纯文本扫描** `parse_registered_ssp_ids()` **必须改调 loader API**（文本扫描在目录形态下**必然失效**）⑤ `test/CMakeLists.txt` |
| `SYN-T1d` | 新闸 `scripts/test/cep_ssp_layout_check.sh`（4 判据 + ≥2 决定性变异）；铁律 2 的第四类允许面**路径**改写 · 根 `AGENTS.md` STRUCTURE · `configs/AGENTS.md` 子目录表 |
| `SYN-T1e` | ⚠️ **C6 方向**（v1 写反）：生成的示例拓扑**应落顶层 `configs/cep_*.json` 并登记 `cep_iag_gate_reconcile_check.sh` 的 C6 清单**（⛔ 不得为躲 C6 塞进子目录 = 逃出 IAG 校验）|

**AC**：必达-5 + 既有 SSP 判据（E1~E16 · V-24-2 · `[IAG-09]/[IAG-10]`）零回归 + **V-D1-1~6**。

> ✅ **SYN-1 已归档（2026-11-28 · Entry #566 立项 → #567 归档 + 验收）** —— 交付「`cep.ssps` **四形态** + **10 条布局规则**（红因码 `SSPCFG-01..12`）+ **目录化冻结边界**（`configs/cep/std/` 逐件受 M1 保护 + **「该 glob 匹配数 > 0」断言**；`configs/cep/user/` 免授权）+ **消费者零残留迁移**」。
> 验收 **AC 23/23 PASS**（`.rddf/reviews/cep-ssp-config-surface-verify.md`）· 五步链差集恰 9 项（新增 3 / 移出 1[已声明移出] / hash 变更 5）⇒ 冻结件 **102 → 104**。
>
> ⚠️ **四条边界（⛔ 不得读成「已完整可用」）**：① 「仓外根」≠「任意位置放行」（根内逃逸仍红）；② 「`std/` = 需授权」**只在** `configs/cep/std/` 成立（字面 glob）；③ **零语义**（不交付状态机 / perm 投影）· 不闭合仿真回环（= **SYN-3**）· 零时序（属 S2）；④ 缺省形态仍 **CWD 相对** ⇒ 非仓根下 `[IAG-09]` **不判**（与迁移前同构）。

> 🟡 **SYN-1 已立项（2026-11-28 · Entry #566）** —— 立项产物 = `.rddf/improvements/cep-ssp-config-surface.md`（**7 段** gate 合规 + **「metis 结论」段 23 条逐条处置**）· 索引 + handoff（`proposals_ready` / `awaiting_builder` +1 · `recommended_route=complex`）⇒ ⛔ **proposal.md 由 `rdd-builder` P0 生成**（planner 不手写）。
>
> **用户裁决（3 项）**：① **允许显式仓外根**（containment 只在**给定根之内**生效 · 仓外文件不在冻结集）；② `ADR-CEP-24` V-24-14/15/17 走 **append-only `## Status Update` 重锚**（⛔ 决策正文不动 ⇒ **不需切 architect**）；③ 5 段设计批准。
>
> **metis 1 轮带来的 4 处对原计划的修正**（⛔ 均已折进 improvement 的 `## Acceptance`）：① **9 条 → 10 条规则**（补**第 10 条冻结逃逸封堵**：含 `.`/`..` 段的路径 ⇒ 红）；② **每文件形状 = 完整声明文档**（⛔ 不是单条 SSP）⇒ **零 schema 变更**；③ **红因码族 `SSPCFG-01..12`**（⛔ 不复用已占满的 `E1~E16`）⇒ 规则「全红」**可按签名断言**（⛔ 不断言 rc≠0）；④ **迁移完整性的判据 = 零残留 grep**（⛔ 不是「N 处都改了」）。
>
> ⚠️ **本节（§4.3）原文保留不改** —— 上表的「9 条规则」「16 处」等旧口径以 **improvement 草稿 + Entry #566** 为准（⛔ 过程日志不进本文件正文）。

### 4.4 SYN-3 · `cep-ssp-e2e-demo`（交付示例 · 诚实化「仿真」）

**⚠️ 键义分离（`SYN-D3` v2 · ⛔ 不得用 flit 计数冒充 `total_transactions`）**

| 键 | 取值 | 理由 |
|---|---|---|
| `total_cycles` | **实测** | = 仿真 tick 数（`--cycles` 回显）⇒ 可写；⚠️ `verification_scope` 须注记「tick 数，**非**模型测得延迟」|
| `total_transactions` | **`not-collected`** | 键义 = 「**完成事务总数**」（`ADR-CEP-06:57`）；flit 计数 ≠ 事务 ⇒ ⛔ 冒充即撞 `ADR-CEP-20` 决策 6 |
| `transactions_per_cycle` | **`not-collected`** | 派生自上一项；零时序下无定义 |
| 5 延迟分位 + 3 stalls + 2 violations | **`not-collected`** | 无采集链路 |
| ⭐ **`protocol_path_msgs`（新增附加键）** | **实测 > 0** | 承载必达-6 的「收发计数」（⛔ 不是 `total_transactions`）|

⇒ `_measured = ["total_cycles", "protocol_path_msgs"]` · `_not_collected` per-metric 注原因 · `verification_scope` **逐项点名**实测面。
⇒ ⚠️ **4 件套分工**：`main.cpp` 只产 `simulation_config.json` + `metrics.json`；`trace.h5` 由既有 `emit_trace`、`report.html` 由 `tools/render_report.py` ⇒ 全由 wrapper `scripts/cep/ssp_e2e_run.sh` 串起（⛔ 不让 C++ 承担 HDF5）。

**⚠️ 三个结构性缺口（须先解决，否则必达-6 按字面不成立）**：
| id | 缺口 | 处置 |
|---|---|---|
| `SYN-T3.1` | **4 件套产出者是 Catch2**（`cep_experiment_run.sh` → `$BIN "[cep][ssp][emit]"`），`src/main.cpp` **不产 `metrics.json`** | **二选一**：**(a)** 扩 `src/main.cpp`（`--experiment-dir` ⇒ 产 `simulation_config.json` + `metrics.json` + 档位声明）⇒ **推荐**（这才叫「仿真」）；**(b)** 保留 Catch2 装置并**改名**为「实验装置」、⛔ 不再用「仿真」一词 |
| `SYN-T3.2` | **收发计数无 CLI 出口**（今天只在 C++ 测试里读 `flits_received`） | `main.cpp` 已有 `--stream-stats`（→ `output/stats_stream.jsonl`）⇒ 用其计数或新增汇总 |
| `SYN-T3.3` | **档位登记三处硬链**：`test/cep_e2e_runs.jsonl` 一条 + `test/cep_e2e_run_tiers.json` 的 `evidence_scope` + 若宣称「拓扑级全绿」则 `docs/architecture/07-*.md` 需**新 SU**（**冻结面** ⇒ 五步链）| 列入 AC；⛔ 只在「run 登记」档位内宣称 |

**范围**：
1. **最小骨架**（按**已验证可连通**的 6 模块）：`TrafficGenTLM`（**必须有发起者**）+ `StubCacheEndpointTLM` + `CohIfNICTLM ×2` + `CepMeshInterconnect`（`configs/interconnect/cep_mesh_2x2.json`）+ `CohIfResponderTLM`。
2. **一条命令**：`scripts/cep/ssp_e2e_run.sh`（生成 → 仿真 → 4 件套装配 → 断言）。
3. **断言**：4 件套齐备 · 协议路径**收发计数 > 0** · **洞命中 = 0** · 档位声明齐备 · **user-defined 实例经 `[IAG-09]/[IAG-10]`**。
4. **3 条命令 + 期望输出摘要**（⛔ 无手工步骤）+ **生成物落确定名目录**（⛔ 临时路径不进复现路径）。

**AC**：必达-6 / 必达-7 / 必达-8。

> 🟡 **SYN-3 已立项（2026-11-29）** —— 立项产物 = `.rddf/improvements/cep-ssp-e2e-demo.md`（**7 段** gate 合规 + **「metis 结论」段 15 条逐条处置**）· 索引 + handoff（`proposals_ready` / `awaiting_builder` · `recommended_route=complex`）⇒ ⛔ **proposal.md 由 `rdd-builder` P0 生成**（planner 不手写）。
>
> **用户裁决（3 项）**：① 走 **planner 立项 → builder P0** 的增强层链；② 4 件套产出者 = **扩 `src/main.cpp`**（`--experiment-dir`），⛔ 不取「Catch2 装置改名」降级；③ SSP 走**生成期驱动 + 生成期洞检**，骨架保持 6 模块，⛔ 不在运行期接 `set_ssp_tables`。
>
> **user-defined SSP 取 A 形态**：**3 态能力协议**（`none` / `read_cap` / `write_cap` × `Cap` / `Grow` / `Prune`，9 格全定义，`source: user_defined`）。⚠️ 不取 4 态：4 态 + 读写驱逐 ≈ MSI/MESIF 的改名件 ⇒ `source: user_defined` 变**伪声明**；且真实 4 态协议必有合法洞 ⇒ 「洞命中 = 0」从**全域性质**退化为**某条 trace 上成立**。
>
> **三条实测事实（立项前勘察，非估计）**：① 生成器写给**每个**骨架模块 `params.ssp_id` ⇒ 6 模块里 4 个是已准入类型 ⇒ `ParamValidationError` ⇒ `cpptlm_sim` **rc=1**（剥掉后 rc=0 / 300 cycles 正常）⇒ 本 change 的硬前置 T3.0；② `set_ssp_tables()` 全仓**无生产调用**（SSP 运行期零消费者）；③ `experimental/preregistration.json` 的 **H9 已存在且 13 项全 out_of_scope** ⇒ **实现期**冻结面零变动；⚠️ 但**归档期**会 +1（新 main spec 命中 glob `openspec/specs/cep-*/spec.md`）⇒ **归档时必跑一次五步链**。

> ✅ **SYN-3 已归档（2026-11-29 · Entry #568 立项 → #569 归档 + 验收）** —— 交付「**SSP 驱动的生成 + 拓扑级 E2E 一条命令**」：`bash scripts/cep/ssp_e2e_run.sh --run` 单命令跑完「生成可重放校验 → 声明面**全域**洞检 → **仿真器**（`src/main.cpp --experiment-dir`）→ 4 件套 → 断言」，并留 `--verify-committed`（**零写盘**只判入库产物）与 `--reproduce`（scratch 重跑 + **字节相同**）两条复查命令。
> 验收 **AC 23/23 PASS**（`.rddf/reviews/cep-ssp-e2e-demo-verify.md`）· `[cep]` **648 cases / 14236 assertions** · `ctest` **217/217** · `scripts/test/cep_*.sh` **60/60** · 五步链差集恰 **1 项（新增 1 / 移出 0 / hash 变更 0）** ⇒ 冻结件 **104 → 105**（台账与清单**分两次 commit**，`--update` 在产物 commit 之后重跑 ⇒ provenance 绑定实际 commit）。
>
> **四条必须随引用传播的边界（⛔ 不得读成「协议语义已验证」）**：① **档 0** —— 只证「拓扑级通路活性（tick 数 + 协议路径**双向**消息计数）+ 声明面完整」；⛔ 不证语义 / 时序 / 兼容性；② `protocol_path_msgs` 单位 = **消息**（闭环 ≈ 2 × 完成事务数）⇒ ⛔ 不得与 `total_transactions` 互换；③ SSP 只在**生成期**起作用 ⇒ **运行期零消费者**（`verification_scope` 逐字携带该限定语）；④ 本 demo 的模板 `ssp_capable_modules: []`（骨架 6 模块**无一**吃 `ssp_id`）⇒ 本产物的 `provenance.applied=false` · `targets=[]` 是**设计决策**（写面能力由生成闸 G1/G15 的 fixture 证明，⛔ 不得读成「写面没生效 = 有 bug」）。
>
> ⚠️ **本节（§4.4）原文保留不改** —— 上表的「扩 `src/main.cpp`」等原口径以 **归档件 + Entry #569** 为准（⛔ 过程日志不进本文件正文）。

---


### 4.5 下一跳（SYN-4 候选）· **SSP 运行期消费（L3）** —— 用户已裁 **作用域 = (b)**，**实施未启动**

**① 前置事实（实测，非估计）**：`SspDrivenProtocolEngine` 是**可实例化但零生产接线**的通道 ——
`set_ssp_tables()` 的**生产调用方 = 0**；`include/tlm/cep/ssp_event_maps.json` 的 `maps: {}` ⇒ 实测
`ready() == false`；装配侧 `instance_assembly_{loader,gate}.hh` **不读**锚表；**无模块类型**声明
`params.ssp_id` / `params.event_map_ref`（`core/param_loader.hh` 对未声明键 fail-closed）。

**② 架构边界的裁定（`ADR-CEP-24` SU 第八则 · 台账 Entry #571）**：

| 落点 | 判据 | 现状 |
|---|---|---|
| **L1** 生成期静态洞检 | `ssp_interpreter` 全格洞检 | ✅ 已实现 |
| **L2** 机制可运行 | 注入后 `ready()==true` 且 dispatch 发生 | ✅ 已实现且被测试覆盖 |
| **L3** **生产接线** | `set_ssp_tables()` **生产调用方 ≠ 0** 且仿真中经数据面驱动 | ⚠️ **无** |

⇒ **L3 ⟹ L2，但 L2 ⇏ L3** ⇒ 子项 1.2 的「可执行」由 **L1 + L2** 即已满足
⇒ ⛔ **不得**以「ADR 已要求可执行」推进 L3（此路已封闭）。

**③ 用户裁决（2026-11-30）** —— **F6 的 L3 作用域 = (b) 扩到 user-defined 生产路径**。

> 裁决内容：把 `SYN-D2` 的受限形态（状态迁移面 SSP 驱动 / 入站映射须显式 `event_map` / 出站协议中立固定策略）
> **真的接上生产** —— 引擎由注入的 `ssp_doc + event_map` 驱动，`event_map` 从锚表读、经装配方注入。
> ⛔ **不**扩到既有 6 协议（选项 (c)）；⛔ 不删手写面（选项 (e)）。
> ⚠️ 该裁决是**作用域**裁决 ⇒ 它**不**解除 `ADR-CEP-24` SU 第八则 ③ 的 **F6 ②**（护栏问题清单）与 **F7**（6.2 判据空洞）。

**④ 该裁决**触发**的三件事（均**未**完成 ⇒ 实施**不得**启动）**

| # | 事项 | 归属 | 状态 |
|---|---|---|---|
| 1 | **F6 ② 的三条护栏问题** → 须落为**准入条件**（无静默路径 / 违例码族 + 归口 / `可判性 × 档位` 正交）| **architect**（须一次 ADR-CEP-24 后续 SU + oracle→critic）| ✅ **已落**（`ADR-CEP-24` SU#9 · 台账 Entry **#575** · 产物 commit 见该 Entry） |
| 2 | 「实验判定面须给出『不可判』取值」的 **owner SU**（`ADR-CEP-06`，由 `ADR-CEP-24:101` 推导）| **architect**（对 `ADR-CEP-06` 追加 SU + 五步链）| ✅ **已落**（`ADR-CEP-06` SU#13 · 台账 Entry **#573** · 产物 commit `86fe8e31`） |
| 3 | `event_map` 的**逐条转写**（MESIF `E-3`/`E-4` 类 glue 不可推导）；以及「**哪个模块类型**接受 `ssp_id` / `event_map_ref`」的形态选择 | **planner 立项后由 builder 实施**（⛔ 不得在架构裁决前自创）| 🟡 **已立项**（2026-11-30 · 台账 Entry **#576**）—— 形态由用户裁决为 **`SspDrivenProtocolEngine` 自身**（与既有 6 引擎同型 · 零新模块类型）· 立项产物 = `.rddf/improvements/cep-ssp-l3-wiring.md`（7 段 + metis 1 轮 16 条处置）⇒ **拆 S1 / S2**（metis 建议）：**S1** = 机制侧最小闭环（准入 + param 声明 + 装配方注入 + 出口计数 + 载体 + 一条命令 · **零冻结面**）· **S2** = `cep-ssp-l3-judgeability`（产物层 `judgeability` 三载体 + 冻结面五步链 + spec 增量 · **待 S1 归档后立项**）|

**⑤ 边界（⛔ 不得越读）**

① 本裁决**只定作用域**，⛔ 不等于「L3 已获准实施」；② ⛔ 不改 `ADR-CEP-24` 决策 6.2（F7 仍挂）；③ ⛔ **档位不变**
（L3 落地也**不自动**升档：档 2 的证据仍需「不变量观测面」，另裁）；④ ⛔ 不宣称「引擎开箱可用」；⑤ 实施启动的
**硬门** = ④ 的 1 / 2 两项架构裁决**均落地**。

**关联**：`ADR-CEP-24` SU 第八则（`.rddf/reviews/cep-ssp-runtime-consumption-ruling.md`）· 台账 Entry **#571**（SU 八则）
/ **#572**（本裁决）· `SYN-D2`（`.rddf/reviews/cep-ssp-pipeline-rulings.md`）· §4.4（SYN-3 已归档 · 档 0）。

---
## §5 KPI 预算与治理

| 面 | 值 | 说明 |
|---|---|---|
| OpenSpec Proposed 并发 | 本 objective 内 **≤ 1**（SYN-2 → SYN-1 → SYN-3 串行）· 全仓 **≤ 3** | ⚠️ 全仓现值**以 `openspec list --json` 实测为准**（⛔ 本文件不写数字） |
| 本 objective 的 change 数 | **3**（SYN-2 / SYN-1 / SYN-3） | 见 §4.0 |
| 冻结面 | 以 `scripts/test/cep_freeze_check.sh` 清单为准（⛔ 不写成员数） | 走五步链（`docs/guide/cep-usage.md` §12.6）· **SYN-1 / SYN-3 各可能触发一次** |
| 新增 invariant | **0**（如需新增 ⇒ 先走 ADR） | — |
| 台账 | `obj-cep-platform.md` §11（append-only） | 立项 / 授权 / 复盘一律落该处 |

---

## §6 验收（分层 · 逐行强制）

| # | 判据 | 当前 |
|:--:|---|---|
| 必达-1 | 引擎由 SSP 驱动（同输入同结果 · **改一格行为变**） | ✅ AC-1（`.rddf/reviews/cep-topology-synthesis-verify.md` §2）|
| 必达-2 | 生成**幂等**（必要不充分）+ **两条反向**（换 SSP 必变 · 缺槽/不存在引用 ⇒ 非零退出 + 红因签名） | ✅ AC-5（`G2`/`G4`/`G5~G7`）|
| 必达-3 | **越权拒绝**：白名单外字段 ⇒ 红 | ✅ AC-4（`[GEN-04]` 模板预填生成器字段）+ `fillable` 双向相等（`G9a/b/c`）|
| 必达-4 | 生成物过 `[IAG-01]~[IAG-10]` + `config_type_registration_check` | ✅ AC-6（装配闸 PASS · 类型注册闸 rc=0 · C6 14 项全绿）|
| 必达-5 | `std/*.json` 逐件在集 · `user/` 不在 · 根零 `.json` · 同名按 `id` | ✅ **已达成**（AC 4/5/6/8/12/14/18/20 · 验收报告 §2 · Entry #567）|
| 必达-6 | 一条命令：**仿真器**产 4 件套 + **`protocol_path_msgs` > 0**（⛔ 不用 flit 计数冒充 `total_transactions`）+ 洞命中 0 + 档位声明 | ✅ **已达成**（AC-7/8/9/10/15/16/17 · 验收报告 §2 · Entry #569）|
| 必达-7 | E2E 产 **user-defined 实例**并经 `[IAG-09]/[IAG-10]` | ✅ **已达成**（AC-12/13 · 装配输出 `[IAG] PASS — mounted=mesh_cap` · Entry #569）|
| 必达-8 | 模板 + 生成物 + **3 条命令** + 期望输出；从零可复现 | ✅ **已达成**（AC-21 · `docs/guide/cep-ssp-e2e-demo.md` 3 条命令 + `--reproduce` 字节相同 · Entry #569）|
| 强制-1 | ⛔ 不宣称「协议语义已验证 / 时序已建 / 支持任意协议 / ArchForge 真源 / 生成了插件代码」 | ✅ 条款在（§0.3） |
| 强制-2 | 数值一律命令实测（⛔ 本文件与引用处不固化计数） | ✅ 条款在（§5） |
| 强制-3 | 每个 change 的 `proposal.md` 必须有 `## 验收标准` 段（否则 verifier 按 `proposal_drift` 处理） | ✅ 条款在 |
| 强制-4 | ⛔ 不得以「Catch2 用例产 4 件套」当必达-6 的证据（产出者必须是**仿真器**或显式降级改名） | ✅ 条款在（§4.4 T3.1） |

---

## §7 Reviewers

| 角色 | 时机 | 范围 |
|---|---|---|
| **metis** | 本 objective（已 1 轮 · §0.4）· 每个 change 的 proposal 新建（1 轮） | gap / 歧义 / slop / 缺失 AC |
| **architect** | ✅ **已裁（v2 · 2026-11-27）**：`SYN-D1`（**目录形态** + 9 规则 + 冻结/空 glob 断言）· `SYN-D2`（**通用引擎壳 + `event_map` 独立声明源** + 协议中立出站策略 · **表达力边界已登记**）· `SYN-D3`（**扩 `main.cpp`** + 键义分离 `protocol_path_msgs`）。⏸ **待裁 `SYN-D2b`**：某条跨边界流的载荷若**无法判别**其 SSP 事件 ⇒ 收窄 E2E 事件集（⛔ 不得引入条件分支 = DSL）| 架构取舍（⛔ 不属 planner）|
| **oracle** | 上述三个裁决各 1 轮 | 会怎么坏 |
| **verifier** | 每个 change 完成时 | AC 逐条 + 边界 + 遗留清扫 |

---

## §8 Risks & Kill Criteria

| # | 风险 | 触发信号（可观测） | 处置 |
|:--:|---|---|---|
| **R1** | 「生成」退化为**模板填空** | 必达-2 幂等绿但**必达-1「改一格行为变」红** | ⛔ 不得宣称链路闭合 ⇒ 回 SYN-2 |
| **R2** | **E2E 空跑**（拓扑跑得起来但协议路径零流量） | 必达-6 收发计数 = 0 | 判红；必须有发起者（§4.4 的 6 模块） |
| **R3** | 冻结面迁移**把保护搬丢**（Entry #561 的真实教训） | 必达-5 的 4 条任一不成立 | 判红；逐项对账 |
| **R4** | 越权表述（示例当架构真源 / 声称生成了插件代码） | 文档或 commit 出现该表述 | 逐处回退（§0.3） |
| **R5** | 生成物**不可审**（代码生成 diff 噪声） | 无字段级 provenance / 无法逐格 diff | 优先 (a) 参数化引擎 ⇒ 零生成物 |
| **R6** | ⭐ **必达-6 假绿**：Catch2 产 4 件套 + mesh 测试有 `nic_b_recv > 0`，两件各看都绿，但中间**没有 SSP、没有一条命令** | 必达-6 的证据来自 `[cep][ssp][emit]` 而非**仿真器** | 判红；按 `SYN-T3.1` 二选一 |
| **R7** | ⭐ **迁移打断 ≥15 处消费者** ⇒ 大面积红被误判成 Kill | SYN-1 一动就多闸红 | 按 `SYN-T1c` 逐类迁移 + **先落 Entry 再 `--update`**；⛔ 不得据此触发 K2 |

| **R8** | ⭐ **表达力边界的表述冒进**：把「通用引擎（限 E2E 骨架）」说成「可替代 6 个手写引擎」或「生成了插件代码」 | 文档/commit 出现该表述；或 `event_map` 被要求表达**响应策略** | 逐处回退（§0.3 + §2 ⛔ 8）；⛔ 不得为表达响应策略引入 DSL |

**Kill / Pivot**：
- **K1** (a) 参数化引擎不可行 **且** (b) 代码生成不满足可审 ⇒ **Pivot**：SYN-3 降级为「**解释器驱动**的示例」（不生成引擎），状态写 `pivoted(<收窄范围>)`。
- **K2** SYN-1 迁移导致既有 SSP 判据**无法等价保持**（E1~E16 / V-24-2 / `[IAG-09]`/`[IAG-10]`）⇒ **停 SYN-1 后续**并修迁移（⛔ 带病前进）；⚠️ **先排除 R7 的误判**（R7 是「按计划迁移中的红」，不是「判据不可等价」）。
- **K3** 与 `ADR-CEP-00` 决策 1 的分层**实质冲突**（需改权威归属）⇒ 停下交 architect（⛔ 本 objective 不改分层）。
- ⛔ **任何 Kill 触发时状态写 `terminated(<原因>)` / `pivoted(<范围>)`，⛔ 不得写「完成」**。

---

## §9 研究问题清单（**防交付工具无洞见**）

| # | 问题 | 落点 |
|:--:|---|---|
| **SYN-Q1** | 「SSP × 模板 → 拓扑」的**可判定边界**：哪些字段**能**从 SSP 推 / 哪些**必须**模板给 / 哪些**必须**实例声明给？ | ⇒ 由 **必达-3 的越权拒绝行为**回答（⛔ 不做成自证白名单） |
| **SYN-Q3** | 「协议**是什么**」（SSP / 实例声明）与「协议**怎么投影到 stub cache**」（`perm_upgrades` / `sharer_tracker`）的**填充边界** | ⇒ §4.2 `SYN-T2d` 的 provenance 三类来源 |
| **SYN-Q4** | E2E 的**证据档位**到底是档 0 还是更高，以及**跨档聚合禁止**如何机判 | ⇒ 必达-6 的档位声明 + 报告 |

> ⚠️ 原 **SYN-Q2（`--explain` 输出）已删除**（metis：无消费者 ⇒ slop）。

---

## §10 Next Sprint

**起点 = `SYN-D1` / `SYN-D2` / `SYN-D3` 三个 architect 裁决**（都是**范围前置**、**不依赖 MSD**）⇒ 裁决回填 §4.2/§4.3/§4.4 后，planner 落 §11 Entry + 建 **SYN-2** 的 change 目录（SYN-2 无依赖，可立即开工）。

---

## §11 台账（**指针** · ⛔ 不复述）

| 项 | 落点 |
|---|---|
| 本 objective 立项 | `obj-cep-platform.md` §11（**Entry id 以该文件实测为准**） |
| change 立项 / 授权 / 五步链 | 同上（append-only） |
| 缺口事实（审计） | `.rddf/reviews/cep-ssp-taxonomy-test-audit.md`（D-1~D-7 · G-1~G-11） |
| 决策 4 落点 | `.rddf/reviews/cep-refkind-userdefined-ruling.md` |
| 冻结面 membership 判据 | `.rddf/reviews/cep-instance-plane-freeze-membership-ruling.md` |
| 编号空间 | 本文件头部（`SYN-` **本 objective 独占**） |

> **§11 = CEP 全域台账**：本 objective 的一切 Entry **一律追加到 `obj-cep-platform.md` §11**，⛔ 本文件不另立台账。
> ⚠️ 该 objective 文件已 `⏸ 暂存归档`，但 **§11 仍是 append-only 的授权记录真源**（与 `rddf` 的归档语义**不冲突** —— 归档封的是它的 §4.0 排队面与 §6 DoD，不是 §11 台账）⇒ 后续 reviewer ⛔ 不得据此质疑台账落点。
