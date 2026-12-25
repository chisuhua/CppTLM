# ADR-X.24: `ModuleGroup` 装配域隔离与按 owner 归属（F-14 全量修复决策）

## Status

2026-12-13 · oracle 2 轮（均 REJECT · 预算用尽）· critic 2 轮（REJECT → 复审 APPROVE · mergeable yes · 0 BLOCKER）· 审稿报告 `.rddf/reviews/ADR-X.24.md` · 实施已落地（D3 与 D1/D2/D4/D5 均由已归档 change 承接）· V24 判据尚未全部闭合（`V24-2b` / `V24-3` 夹具已补；剩余 = `V24-8` ⑤ 的 `DGpuBoard` 多卡并存用代理 · `V24-5` ASan 未实跑 · `V24-1`/`V24-2a`/`V24-4` 的 ② 论证级，见 `## Status Update` 2026-12-13/14 条）· **2026-12-14 user 裁决 Accept** ⇒ 决策生效（已知残留登记、⛔ 不写成「已全部验证」；S1 的 D2 机制修订见同日「S1 收口」条）— Accepted

## Metadata

- **Author**: architect（build agent · architect mode）
- **Parent**: `ADR-X.22`（F-14 缺陷登记 · 2026-12-11 候选集 SU「裁决八」第 ④ 项点名具名载体）。**不**取代 `ADR-X.22`：V22-21「歧义引用」面已闭合，本文只承接 **F-14 家族残余**（组表覆盖 / 跨装配残留 / 误摘 / `delete` 语义）。
- **关联 change**: `cpptlm-module-group-unregister-delete-removal`（**D3** · archive 2026-12-13 · 实现 `6be4875d` / 归档 `cedcf3a3`）+ `cpptlm-module-group-instance-registry-fix`（**D1 / D2 / D4 / D5** · archive 2026-12-13 · 实现 `e4930661` + `68b55401` / 归档 `624d0e33`）—— 两者均**已归档**（⛔ 归档目录按 `.gitignore:64` 不入库 ⇒ 权威载体 = 本仓 git 历史 + 已入库验收报告 `.rddf/reviews/cpptlm-module-group-instance-registry-fix-verify.md`）。
- **AC 映射**: V24-1~V24-10 ↔ change AC 编号 —— `V24-1 → AC-1` · `V24-2a → AC-2` · `V24-2b → AC-3` · `V24-3 → AC-4`（+ 扩展判据 `V24-3c`）· `V24-4 → AC-5` · `V24-5 → AC-6`（**由 D3 承接**）· `V24-6 → AC-7` · `V24-7 → AC-8` · `V24-8 → AC-9` · `V24-9 → AC-10` · `V24-10 → AC-11`；另 `AC-12`（spec delta）· `AC-13`（遗留清扫）为 change 侧追加判据。⚠️ **映射为「弱化」映射，⛔ 不得以 AC pass 反推 V24 闭合**：`V24-2b → AC-3` 的 AC 文本**丢了「同一 `ROOT`」**限定、`V24-3 → AC-4` 的 AC 文本**丢了「Step 4.5 / 7a / 9 之一」与三种复合壳形态** ⇒ AC 侧 pass 推不出 V24 侧闭合。⚠️ **V24-2b / V24-3 / V24-6 的取证状态见 `## Status Update` 2026-12-13「实施落地 + V24 判据回填」条**（逐条分级表 + 三处取证缺口）⇒ **V24 判据尚未全部闭合 ⇒ Status 保持 Proposed**。
- **审稿报告**: `.rddf/reviews/ADR-X.24.md`（oracle → critic；审查者只读，architect 誊写）。
- **序号说明**: `ADR-X.1`~`ADR-X.23` 已占；本文取 **X.24**。
- **范围外**: `collect()` 同名不剪枝（已由 change `cpptlm-tlm-unit-b7-ambiguity-implementation` 实现并归档）；`group:` 命中歧义名的点用硬错误（`ADR-X.22` V22-21，已闭合）；实例名**全局唯一性**（`ADR-X.22:329` 明文不建立）。

---

## Context（背景与问题）

### 事实基础（读码，2026-12-13 · `main` `a12e9004`）

| # | 事实 | 位置 |
|---|---|---|
| F-1 | 实例表是**进程级静态单表** `unordered_map<string, SimObject*>`：无 factory / 装配维度 | `include/utils/module_group.hh:20-23` |
| F-2 | `registerInstance` 为 **`[name] = obj` 按名覆盖**（后注册者胜） | `:27-30` |
| F-3 | `unregisterInstance` **`delete` 对象**再摘表 —— 与 `ModuleFactory` 的 `unique_ptr` 所有权冲突；**零调用点** | `:32-39`（grep = 0） |
| F-4 | `eraseInstance` **只摘表不 delete**；**4 处调用**全在 `ModuleFactory` 析构 / 失败路径（另 4 处为注释/测试说明，非调用） | `:43-45`；`src/core/module_factory.cc:138,1337,1351,2288` |
| F-5 | 组表亦进程级单表；`define` 按名覆盖；`clearAllGroups()` **只清组表** | `:67-70`、`:50-52` |
| F-6 | `~ModuleFactory` 按名逐个 `eraseInstance` + `clearAllGroups()` ⇒ 摘除粒度是**名字** | `module_factory.cc:130-140` |
| F-7 | `resolve()` 的 wildcard 展开**遍历全表**；字面成员**直接返回字符串**（不取指针） | `:97-122`（展开 `:111-115`） |
| F-8 | **`ModuleFactory` 的生命周期 ≠ `instantiateAll` 的生命周期**：工厂先构造、后析构而装配只是其间一次调用 | `src/main.cpp:143-150`；`test/test_config_inheritance.cc:229-236`；`test/test_tlm_unit_json_assembly.cc:332-336` |
| F-9 | **post-assembly 静态读是既有用法**：装配返回后 `factory` 仍存活时读 `resolve` / `getRegisteredInstanceNames` / `getAllGroupNames` | `test/test_config_inheritance.cc:235,**236**,275`（3 处 `resolve`）；`test/test_tlm_unit_json_assembly.cc:335`（存活期取样）；`src/main.cpp:170` → `include/utils/topology_dumper.hh:46,95,150` |
| F-10 | **顶层入口不唯一**：`DGpuBoard::load_soc_config` 直接 `make_unique<DGpuSoc>` 并 `simulate_instantiate`（无外层 `ModuleFactory`）；`PcieEndpointIP::set_config` 在 Step 2 早触发 composite 装配；大量测试直接对 standalone `SimModule` 调 `simulate_instantiate` | `src/tlm/gpu/dgpu_board_shell.cc:50,72`；`src/tlm/pcie/pcie_endpoint_ip.cc:208,637`；`test/test_apu_soc_top.cc:86,123` |
| F-11 | 失败路径**按名单点**撤销（B-4 部分修复），且发生在 `instances = std::move(object_instances)`（`:2347`）**之前** ⇒ 本批其余名字仍留在全局表 | `:1337`、`:1351`、`:2288` |
| F-12 | **同一 `internal_factory` 二次 `instantiateAll`**：`:2347` 的 move-assign 直接析构第一批对象，**不摘第一批名字** ⇒ 悬垂名（G-2 的正常路径根因） | `:2347`；`src/tlm/cluster/tpc_cluster.cc:32,49`；`src/tlm/cluster/compute_cluster.cc:72`；`include/tlm_legacy/cep/cep_mesh_interconnect.hh:100` |
| F-13 | `SimModule::simulate_instantiate` 是 `void` 签名且被 9+ 类覆写 ⇒ **不得**以「往 `SimModule` 加数据成员」实现域（跨类侵入） | `include/core/sim_module.hh:115`；`ADR-X.22:110` |
| F-14 | `topology_dumper.hh:111` 对 `factory.getInstance(member)` 无空指针保护 ⇒ 读到**残留组名**会解引用空指针 | `include/utils/topology_dumper.hh:111` |

### 问题（F-14 家族的四类缺口）

| # | 缺口 | 危害链 | 现状 |
|---|---|---|---|
| G-1 | **组表按名覆盖**（F-5） | 同进程两份配置定义同名组 ⇒ 后装配者改写前者组成员 ⇒ 前者后续 `resolve` 得到错误成员 | B-7 只拦「歧义名被 `group:` 命中」，**不拦**静默改写的组定义 |
| G-2 | **跨装配残留**（F-1/F-6/F-11/F-12） | 残留实例名留在全局表 ⇒ 后续装配的 wildcard 展开到已销毁装配的名字；更常见的是**同一工厂二次装配**留下的悬垂名 | 无清理保证；`clearAllGroups` 明确不清实例表 |
| G-3 | **按名误摘**（F-6） | 两个 factory 注册同名 `x` ⇒ 先销毁者摘掉后者的 `x` | B-4 只做到「失败路径也撤销」，粒度仍是名字 |
| G-4 | **`delete` 语义冲突**（F-3） | 未来调用方走 `unregisterInstance` ⇒ 与 `unique_ptr` 双重释放 | 零调用点 ⇒ 未踩雷，但公开 API 保留着雷 |

**为什么不能只靠文档禁令 / 点用守卫**：G-2 发生在**正常路径**（F-12 的二次装配、F-11 的失败早退），禁令不可执行；B-7（`module_factory.cc:1086,1112`）只看「本次装配的 `ambiguous_names`（`LOCAL` vs `ROOT` 粒度）」，覆盖不到组定义覆盖、wildcard 残留、按名误摘。

---

## Decision（决策）

**D1 — 装配域 = 显式注入 + 工厂缓存的 `AssemblyContext`（⛔ 不用 ambient 栈猜测，⛔ 不依赖 `parent_` 链）。**
- **绑定时机**：父工厂在**创建子模块对象之后、触发其装配之前**把当前域注入子工厂的 `internal_factory`。该时点必须**早于** Step 2 的 `on_config_loaded`/`set_config`（`module_factory.cc:527`）与 Step 4.5 的 `simulate_instantiate`（`:616`）——因为 `parent_` 链直到 Step 4.6 才建立（`:650-655`），**滞后于** `:616` ⇒ `host_->get_parent()` 在装配期恒为 `nullptr`，**不可**作为域判定依据。
- **根的确定**：**未被注入的工厂**在首次 `instantiateAll` 时**自建域并缓存**（成为根）——⛔ 不以 `host_ == nullptr` 作判据（`DGpuBoard` 的 `DGpuSoc` 由 `make_unique` 构造，其 `internal_factory` 有 `host_` 但**无外层工厂可注入**，同属「未注入 ⇒ 自建」）。⇒ 两个并存的独立装配各自独立域；`DGpuBoard` / standalone `SimModule` / `PcieEndpointIP` 早触发三种入口统一覆盖（前两者走「未注入 ⇒ 自建」，EP 在 `create()` 返回后即被外层注入）。
- **缓存（消除域翻转）**：`ModuleFactory` 持有 `shared_ptr<AssemblyContext> ctx_`；`context()` **恒返回缓存值**，⛔ 不沿 `host_` 链重算 ⇒ Step 4.6 挂链后域**不翻转**，D2 的清理点与装配期写入点命中**同一域**。
- **生命周期**：域由创建者持有 `shared_ptr`、子工厂共享 ⇒ 根先建、子可后析构；乱序销毁只可能发生在彼此独立的根之间（各自独立域）。
- **静态 API 路由（唯一 ambient，范围受限）**：`instantiateAll` 期间以 RAII 维护 `thread_local ModuleFactory* current_`，**仅供无参静态 `ModuleGroup::*` 转发**；**存储与清理只认 `ctx_`**（⛔ 不按栈顶猜归属）。无工厂可路由时退回进程级默认表（legacy 独立脚本 / 纯静态调用）。

**D2 — 域内登记按 `(owner, generation)` 归属；清理按批。**
- `owner` = `ModuleFactory` 稳定序号（单调递增）；`generation` = 每次 `instantiateAll` 自增。
- 注册条目 `(owner, gen, name) → SimObject*`。**关键清理点**：
  1. `instantiateAll` **入口**：若本 owner 有旧代登记 ⇒ 先整批摘除（修复 F-12 的悬垂名根因）；
  2. 失败早退：按 `(owner, gen)` **整批**撤销（不是单名，修复 F-11）；
  3. `~ModuleFactory`：按 `(owner, *)` 整批摘除，**并只清本 owner 的组定义**（⛔ 不再 `clearAllGroups()` 全域清）。
- 组定义同样带 `(owner, gen)`：嵌套工厂析构只影响自己的组，消除「嵌套析构抹全表」。

**D3 — `unregisterInstance` 去 `delete` + `[[deprecated]]`，且**拆出为独立小 change 先行**。**
零调用点、不依赖域模型 ⇒ 先落地拆雷（`delete` → 仅摘表，符号保留并标注 `[[deprecated("ModuleGroup never owns objects; use eraseInstance")]]`）。

**D4 — 同名多 owner：域层只做确定性去重 + 诊断，⛔ 不新增硬错误面。**
- 域层 `resolve` 的合并视图**按 owner 序号去重**（稳定顺序，避免 `unordered_map` 遍历序漂移），并输出 `conflicts()`（名字 → 参与的 owner 集合）**仅供诊断**（`DPRINTF` / topology dump 标注）。
- **硬错误判据不变**：仍由 `ADR-X.22` V22-21 的 B-7 点用守卫按既有**来源粒度**（`LOCAL(F)` / `ROOT(r)`）承担。依据（在效契约）：main spec `:181`（Requirement `tlm-unit-cross-layer-name-uniqueness` 正文）「同一名字对应 ≥2 个**不同来源**」、`:196`（Scenario「歧义名集合口径（同名 + 不同来源）」）「**同一子树根下的同名兄弟 SHALL NOT** 视为歧义」、`ADR-X.22:493`「同一来源的重名即使被 `group:` 引用也不登记为歧义」⇒ **owner 粒度（每工厂）≠ 来源粒度**，域层冲突**不得**升级为硬错误（否则现绿正控 `B7 T3` 必转红）。
- 若将来确需把 owner 粒度升为硬错误 ⇒ **另立 change**：改 `tlm-unit-assembly-surface` main spec（MODIFIED delta，含 `:196` 的预期翻红）+ 取代本 D4 + 换新专属文案（⛔ 不复用「跨壳错连」，该危害链按 `ADR-X.22:378`/`:510` 仍是**未证**）。

**D5 — 兼容层与诚实计价（⛔ 不承诺「调用点改动为 0」）。**
- 静态 API 签名保留（`define`/`getMembers`/`resolve`/`registerInstance`/`eraseInstance`/`getAllGroupNames`/`getRegisteredInstanceNames`），内部转发到**装配期 `current_` 指向的域**（RAII 设定）；**无工厂可路由**时退回进程级默认表（旧行为，供独立脚本 / 纯静态调用）。⛔ 不按「未装配 / 非 `SimModule` 宿主」判退化 —— 该判据不成立（装配期 `parent_` 链尚未建立，见 §Status Update 的 oracle 反驳）。
- **调用点签名不变**（`resolve` 仅在 `module_factory.cc:1078,1107` 的装配期使用，域由 `ctx_` 缓存提供、经 `current_` 路由）；⚠️ **生产文件并非零 diff**：`include/utils/topology_dumper.hh` 必改（见下条）。
- **post-assembly 静态读必须显式化**，清单**以命令取**（⛔ 不靠人工枚举）：
  `grep -rn "ModuleGroup::resolve\|getRegisteredInstanceNames\|getAllGroupNames" include src test examples`
  —— 当前命中 = `test/test_config_inheritance.cc:235,236,275`（**3 处**）+ `test/test_tlm_unit_json_assembly.cc:335` + `src/main.cpp:170` → `include/utils/topology_dumper.hh:46,95,150`。`topology_dumper` 从入参取域；测试改用 `factory.groupMembers(...)` / `factory.registeredInstanceNames()` 访问器（**测试改动计入 change scope**）。
- **静默降级必须可诊断**：静态 API 在「无工厂可路由」而退回默认表时，SHALL 输出一次 WARN（或调试断言），⛔ 不得静默读空集（否则漏改点表现为「读到空组」而非报错）。
- 明示不承诺：① 无实例名全局唯一性（`ADR-X.22:329`）；② 跨域 `group:` 解析未定义；③ `resolve` 仍返回 `vector<string>`（不取指针）；④ 组可见性 = **同一装配域**（跨独立装配不可见）。

---

## 选项对比

| 选项 | 结论 | 理由 |
|---|---|---|
| **① 装配域（显式注入 + 未注入自建 + 缓存）+ `(owner, gen)` 分表**（采纳） | ✅ 采纳 | 同时闭合 G-1~G-4：域解决**覆盖 / 残留**，owner+gen 解决**误摘 / 二次装配残留**，D3 解 G-4；域由**创建时注入 / 未注入自建 + 缓存**确定 ⇒ 覆盖 `DGpuBoard` / standalone / 预装配三种入口，且 ambient 仅限装配期静态转发一条通路 |
| ② 结构化 key（`(domain, owner, name)` 复合键**单表**） | ⚪ **等价备选（存储布局），不否决** | 与 ① 是**布局取舍**而非语义差异：`value` 存裸名即可零泄漏，wildcard 直接匹配裸名 ⇒ 「key 泄漏 / 须切 key」的旧否决理由不成立。选 ① 的唯一布局理由：**无二级索引时按 owner 整批摘除**在嵌套表上是 O(本 owner)，复合键单表需全表扫描（数据量小，属可接受差异） |
| ③ 仅 owner 校验（全局单表 + owner 字段） | ❌ 否决 | 单表无法界定「哪次装配」⇒ G-1（组覆盖）与失败装配的 G-2（整批回收）原样保留；若扩展为「组与实例均带 domain+owner」则**与 ① 同构**（G-1 的组维度 + G-2 的装配维度都必须引入） |
| ④ 最小补丁（只修 `unregisterInstance`） | ⚪ **部分采纳（拆为 D3）** | 作为全量修复不成立（不触碰 G-1~G-3），但其 `delete` 拆雷**独立成立、零回归** ⇒ 拆成先行小 change |
| ⑤ 不改（依赖 B-7 点用守卫） | ❌ 否决 | B-7 只看本装配 `ambiguous_names`；G-1 的静默改写、G-2 的二次装配悬垂名、G-3 的按名误摘全部绕开该判定 |

**冻结面判定（有效 4 头 · 2026-12-15 SU 由「两组 5 路径」收窄）**：`ADR-DGPU-08` §2.4 的 **4 头** = `include/tlm_legacy/gpu/pcie_endpoint_tlm.h`、`include/tlm_legacy/gpu/pcie_display_device.hh`、`include/bundles/pcie_bundles_tlm.hh`、`include/abi/cpptlm_emulator.h`
（⚠️ `ADR-DGPU-08:116` 把第三项笔误写成 `include/tlm/gpu/...`；同文件 `:289` 才是正确路径，`ADR-X.22:236` 已登记该笔误导致的假绿）+ `INV-CEP-07-IC5` 组的 `include/tlm_legacy/pcie/pcie_endpoint_ip.hh`（`ADR-X.22:39` F-18 / `:236` V22-20：两组不同，⛔ 不得混称）—— ⚠ **2026-12-15 SU 裁定**：冻结面有效真实路径 SHALL 读作该 **4 头**；`include/tlm_legacy/pcie/pcie_endpoint_ip.hh` **移出**（属 `ADR-X.20` D7 放开面、非 IC5 真实冻结）⇒ 原「两组 5 路径」字面按 append-only 保留为**历史记录**（两组清单确曾不同）。
另锁 `SimModule::simulate_instantiate` 签名（`const json&` → `void`，F-13）与 `SimModule` 尺寸（⛔ 不为修域加数据成员）。
`module_group.hh` 不在冻结清单内，但其变更由本文评审：**允许**「域类型 + 按 owner/gen 存储 + 静态转发逻辑」，**禁止**改 `resolve` 返回类型。
⚠️ 它是 **`openspec/specs/module-group-wildcard/spec.md` 的实现面**（该 spec 的 Requirements 直接以 `ModuleGroup::resolve()` 与「all registered module instances」为契约对象）⇒ **受影响面**：域模型下「currently registered」须读作「当前域内（无工厂 = 默认表）」；该 spec 是否需 clarifying delta **由立项 change 评估**（⛔ 本文不预判其措辞不变）。

---

## Consequences（后果 / 代价）

### 正面

1. 四类缺口同时有结构性对策；域由**创建时注入 / 顶层自建 + 工厂缓存**确定 ⇒ 三种入口统一覆盖，且**不因 Step 4.6 的 `parent_` 挂链而翻转**（oracle 第 2 轮的两个结构性反驳均被消除）。
2. **调用点签名不变**（生产文件仍有 diff：`include/utils/topology_dumper.hh` 必改）；域随 `shared_ptr` 缓存命中，ambient 仅限「装配期静态转发」一条通路（范围可 grep）。
3. 二次 `instantiateAll` 的悬垂名（F-12）与失败早退的批量残留（F-11）有明确清理点。
4. `unregisterInstance` 的雷先行拆除（D3 独立 change，零回归）。

### 负面 / 代价

1. `ModuleFactory` 需维护 `owner` 序号、`generation` 与 `shared_ptr<AssemblyContext>`；注入点 = **创建后（唯一注入点）**；未注入者的自建是**兜底**而非第二个注入点 ⇒ 须由 V24-8 钉住「漏注入即域分裂」。
2. 组定义从「进程级」变「域内」⇒ **跨独立装配的组不可见**（语义收紧，需零回归取证；仓内 7 份 `group:` 配置均为**同文件定义 + 引用** ⇒ 预期无影响，但须实测）。
3. post-assembly 静态读（命令取全量：3 处 + 1 处 + dumper 3 处）需显式化，且**生产文件 `topology_dumper.hh` 必改** ⇒ change scope 变大，⛔ 不能宣称「零改动」。
4. **ambient 残留成本**：`thread_local current_` 让静态 `ModuleGroup::*` 的行为**依赖调用位置**；跨线程装配（A 线程装配 / B 线程销毁）与「漏复位」会串域 ⇒ 必须以 RAII 严格配对 + V24-8 ⑥ 断言复位，且该耦合无法静态消除（仅范围收窄）。

### 风险

| # | 风险 | 缓解 |
|---|---|---|
| R1 | 注入遗漏 ⇒ 子工厂自建域（域分裂） | 注入点唯一（`create()` 返回后立即注入；「未注入自建」只是兜底）；V24-8 ② 断言「同树嵌套共享同一域 id」，V24-3 的二次装配夹具覆盖「漏注入 ⇒ 清理错域」形态 |
| R2 | 组可见性收紧打断「父定义 / 子使用」的外部配置 | 仓内 7 份配置均同文件定义 ⇒ 零回归取证；外部用户形态登记为「行为变更」并在 D5 明示 |
| R3 | 默认表回退路径被新代码绕过 | V24-8 ⑥ 断言「装配期 `current_` 非空 / 装配后复位」；`current_` 的赋值点全在 `instantiateAll` 的 RAII 内（可 grep） |
| R4 | 域内按名去重掩盖真实冲突（诊断缺失 ⇒ 不可观测） | `conflicts()` 诊断存在性由 V24-2b 断言；**不得**把它升级为硬错误（D4），否则 `B7 T3` 翻红 ⇒ V24-10 以「改来源粒度」变异守住契约 |
| R5 | 复合键/嵌套表的遍历顺序影响输出（wildcard 扇出） | 去重与合并均按 owner 序号排序（确定性）；V24-6 的输出比对必须逐字节 |

### 回滚路径

- 兼容层 + 单 change 落地 ⇒ 回退 = revert 该 change（无持久化格式、无数据结构迁移）。
- 若域机制出问题：§回滚第 1 项（revert 该 change）是**唯一**回滚路径 —— ⛔ 不能靠「把 `context()` 改成恒返回默认域」回到旧行为：D2 的 `(owner, gen)` 存储与批清理一旦落地，按名覆盖与跨装配残留语义已变（D3 独立，不受影响）。

---

## Verification（可勾选验收判据）

> 每条要求 **① 正向断言 + ② 「旧实现必红」或「变异必红」**；⛔ 计数不写死（用命令取），⛔ 不以「代码看起来对」替代运行。

- [x] **V24-1（G-1 组表隔离）**：A、B 两个独立装配**同时存活**，各自定义同名组 `g`（成员不同）⇒ 在 A、B 各自上下文交叉查 `groupMembers("g")` 各得**自己的**成员。**旧实现必红**（全局表后写覆盖）。 （2026-12-13 回填 · 证据 `.rddf/reviews/cpptlm-module-group-instance-registry-fix-verify.md` §二 AC-1 · ◐ 限定：**旧实现必红仅纸面论证**（旧为进程级 `unordered_map` 后写覆盖 ⇒ A 读到 B 的成员），未实跑旧实现 ⇒ 论证级非实测级）
- [x] **V24-2a（G-1/G-2 跨域隔离）**：A、B 两个**独立域**同时存活，各注册 `dup` 与独有实例 `a_only` / `b_only`，组 `all: ["*"]` ⇒ A 的解析含 `{dup, a_only}` 且**不含** `b_only`（双向断言）；**跨域不互报冲突**（A、B 的 `conflicts()` 各只含己方 owner）。**旧实现必红**（全局表后写覆盖 ⇒ `a_only` 丢失 / 双方看见彼此）。 （2026-12-13 回填 · 证据 `.rddf/reviews/cpptlm-module-group-instance-registry-fix-verify.md` §二 AC-2 · ◐ 限定：**判据要求的「旧实现必红」未取证**（仅正向实跑））
- [x] **V24-2b（D4 同期冲突 · 诊断不升级）**：**同一域**下两个兄弟工厂 C、D 各注册 `dup`（同一 `ROOT` 下兄弟重名）⇒ 域层 `conflicts()` 含 `dup` 且列出 **2 个 owner**（诊断可见）；**同时断言** B-7 的硬错误**不触发**（`ambiguous_names` 不含该名 · `B7 T3` 保持绿）—— 即「诊断存在 ≠ 硬错误」。**变异必红**：把 Step 6 改成 owner 粒度 ⇒ 本夹具转红（契约冲突被显式暴露）。 （2026-12-14 回填 · 证据 `.rddf/reviews/cpptlm-module-group-instance-registry-fix-verify.md` §二 AC-3 · ✅ **满足**：夹具已改 `B7 T3` 形状（一个 root 壳内两个兄弟壳 + `group:` 引用该名 + `conflicts()` 2 owner + 装配成功）⇒ **owner 粒度变异 ⇒ 本用例 FAILED**（`REQUIRE(top.instantiateAll(cfg))` → false）⇒ 还原复绿 ⇒ 判别力已实证）
- [x] **V24-3（G-2 残留 · 真实源）**：① 装配 1 在失败路径早退（Step 4.5 / 7a / 9 之一）后启动装配 2；② 同一 `internal_factory` 二次 `instantiateAll`（`TpcCluster` / `ComputeCluster` / `CepMeshInterconnect` 形态）⇒ 两次都断言**无幻影名 / 无重复名**（wildcard 命中计数为预期值）。**旧实现必红**（F-11 / F-12）。⛔ 不用「成功装配 1 → 正常析构 → 装配 2」作夹具（旧实现即绿）。 （2026-12-13 回填 · 证据 `.rddf/reviews/cpptlm-module-group-instance-registry-fix-verify.md` §二 AC-4 + 扩展判据 `V24-3c`（2 处变异必红）· ◐ 限定：**夹具形态与判据偏离** —— 失败点在 Step 2（判据要求 Step 4.5 / 7a / 9 之一）、二次装配用裸 `ModuleFactory`（判据要求 `TpcCluster` / `ComputeCluster` / `CepMeshInterconnect` 形态）⇒ 待 builder 补夹具，见 `## Status Update` 取证缺口 ③）
- [x] **V24-4（G-3 误摘）**：A、B **同线程并存**（B 后装配）；**提前销毁 A** ⇒ B 的 `x` 与 B 的同名组 `g` **同时存活**，A 的 `a_only` 已清除。**旧实现必红**（按名误摘）。 （2026-12-13 回填 · 证据 `.rddf/reviews/cpptlm-module-group-instance-registry-fix-verify.md` §二 AC-5 · ◐ 限定：**旧实现必红仅纸面论证**（旧 `~ModuleFactory` 逐名 `eraseInstance` ⇒ A 析构摘掉 B 的 `x`），未实跑旧实现 ⇒ 论证级非实测级）
- [x] **V24-5（G-4 语义 · D3）**：`unregisterInstance` 不再 `delete`（析构探针计数不变）；符号保留且带 `[[deprecated]]`（以编译诊断断言，`-Werror=deprecated-declarations` 下单独 TU 验证）；Debug + ASan 无 double-free。 （2026-12-13 回填 · 证据 `.rddf/reviews/cpptlm-module-group-instance-registry-fix-verify.md` §二 AC-6 + `.rddf/reviews/cpptlm-module-group-unregister-delete-removal-verify.md`（5/5 pass · 决定性变异「恢复 `delete` ⇒ 必红」）· ⚠️ **ASan 专项未实跑** —— D3 侧以析构探针计数（`destroyed == 0`）与编译诊断闸替代）
- [x] **V24-6（零回归）**：标签集合用 `--list-tags` **动态取**，必须含 `[json-assembly]` `[b7-ambiguity]` `[group]` `[config]` `[simmodule]` `[connection]` `[dgpu]` `[realip]` `[dgpu_soc_timing]`；**已入库的 5 份可运行 `group:` 配置**（`configs/cpu_group.json` / `configs/example_emitter_soc.json` / `configs/wildcard_patterns.json` / `examples/demo_configs/dual_cluster_soc.json` / `examples/demo_configs/soc_cluster.json`）`rc=0`；⚠️ `configs/soc_cluster_a.json` **不在版本库**（`.gitignore:47` 的 `configs/soc_cluster_*.json`；由 `examples/demo_e2e_hierarchical_soc.py` 生成）⇒ 若要纳入须**先跑生成器**，⛔ 不得作为「干净 checkout 可直接复现」的判据对象，且「同树 revert 实现前后」的 stdout/stderr/`topology.dot` **逐字节相同**（`topology.dot` 另做结构等价断言）。`base.json` = 模板片段（pre-existing `rc=139`，Oct-08 基线同样）⇒ ⛔ 不作为判据对象。 （2026-12-13 回填 · 证据 `.rddf/reviews/cpptlm-module-group-instance-registry-fix-verify.md` §二 AC-7 + §三 · ✅ **满足**（9 标签集合全绿 + 5 份配置 `rc=0` + `topology.dot` 逐字节同 + 结构等价）· ⚠️ 取证初版曾误判 `dual_cluster_soc` 为「pre-existing `rc=1`」，成因是从仓根外的工作目录运行（`extends` 为仓根相对路径）⇒ 已以 worktree `6be4875d` 为基线、两侧均从仓根运行重取，15/15 逐字节相同）
- [x] **V24-7（冻结面 · 有效 4 头）**：`ADR-DGPU-08` §2.4 的 **4 头**（`include/abi/cpptlm_emulator.h` / `include/tlm_legacy/gpu/pcie_endpoint_tlm.h` / `include/bundles/pcie_bundles_tlm.hh` / `include/tlm_legacy/gpu/pcie_display_device.hh`）**零 diff**（**5 → 4** 收窄 · 依本 ADR 2026-12-15 SU 裁定：`include/tlm_legacy/pcie/pcie_endpoint_ip.hh` **移出**冻结面 —— 属 `ADR-X.20` D7 放开面、非 IC5 真实冻结；历史「5 路径零 diff」取证为**超集**，收窄为 4 路径后子集仍成立、不重新取证），且**先断言文件存在**（⛔ 不得引用不存在的 `include/tlm/pcie/pcie_bundles_tlm.hh` / `include/tlm/gpu/pcie_endpoint_ip.hh` —— `ADR-X.22:236`（V22-20 的 ⚠️ 段）已登记该假绿载体）；**真实路径**以 `include/bundles/pcie_bundles_tlm.hh` 为准（`ADR-DGPU-08:116` 的 `include/tlm/gpu/...` 为表格笔误，同文件 `:289` 正确）；`SimModule::simulate_instantiate` 签名与 `SimModule` 尺寸不变；`module_group.hh` 的 diff 白名单 = 「域类型 + 按 owner/gen 存储 + 静态转发 + D3」。 （2026-12-13 回填 · 证据 `.rddf/reviews/cpptlm-module-group-instance-registry-fix-verify.md` §二 AC-8 · ✅ **满足**（5 路径零 diff + 先断言存在 + `SimModule` 尺寸/签名不变）· ⚠️ 形态为**零 diff 实测**，非「变异」形态） · **2026-12-14 白名单扩展（按本 ADR 2026-12-14「S1 收口」SU 约束 8 执行）**：`module_group.hh` 的白名单扩为「域类型 + 按 owner/gen 存储 + 静态转发 + D3 **+ `OwnerSnapshot` / `detachOwner` / `restoreOwner` / `ownerInstances` / `ownerGroups`**」（仅快照-恢复路径与只读访问器；⛔ 不改 `resolve` 返回类型 / `defineGroup` 按名覆盖 / `GroupEntry` 单 owner / `clearAll`·`clearGroups`）⇒ **复跑结论：5 路径 + `sim_module.hh` 零 diff、`SimModule` 尺寸/签名不变、新增面全部落在扩展白名单内**（证据 `.rddf/reviews/cpptlm-module-group-assembly-failure-rollback-verify.md`）
- [x] **V24-8（域归属 · 三入口 + 并存/乱序）**：断言 ① 独立顶层装配前**无域** ⇒ 装配中**有域**；② 同树嵌套共享**同一域 id**；③ 并存第二个独立装配得到**不同域 id**；④ 乱序销毁各自域**互不污染**；⑤ `DGpuBoard` 多卡并存、`standalone SimModule::simulate_instantiate`、`PcieEndpointIP::set_config` 早触发三条入口各有断言；⑥ `instantiateAll` 返回后、工厂析构后域状态正确复位（不吞并后续独立装配）。 （2026-12-13 回填 · 证据 `.rddf/reviews/cpptlm-module-group-instance-registry-fix-verify.md` §二 AC-9（15 assertions）· ◐ 限定：**⑤ 三条入口未全覆盖** —— `DGpuBoard` 多卡并存**无断言**、`set_config` 早触发用 `ScopeProbe` 代理而非 `PcieEndpointIP`；④「乱序销毁」仅由 `V24-4` 间接覆盖 ⇒ 待 builder 补断言）
- [x] **V24-9（witness 复测 · 四选一如实记录）**：机制变更后**重跑** `ADR-X.22` 2026-12-13 SU 的 witness，并按 `ADR-X.22:380` 的**四选一如实记录**（错误绑定 / `no-op` / PPR-15 / 其他）—— ⛔ 不得为凑结论改写四选一；**`no-op` 是合法结果**，⛔ 不得因结论为 `no-op` 就判「夹具无效」。可**附加**「本层直属 `dup` + 嵌套壳内 `dup` + wildcard `group:`」变体以扩大判别面，但变体结果同样按四选一记录。若结论变为**错误绑定** ⇒ 按 `ADR-X.22:513` 义务**一并复核** main spec `:181`/`:196`。锚点用 main spec 的 **Requirement / Scenario 标题**（⛔ 不用裸行号，delta 合并后已漂移）。 （2026-12-13 回填 · 证据 `.rddf/reviews/cpptlm-module-group-instance-registry-fix-verify.md` §二 AC-10 + §八 · ✅ **满足**（四选一 = **`no-op`**，与 `ADR-X.22` 2026-12-13 SU 一致 ⇒ 未触发「复核 main spec `:181`/`:196`」分支））
- [x] **V24-10（D4 契约守卫 · 变异）**：把 B-7 的来源粒度（`LOCAL` / `ROOT(r)`）**变异**为 owner 粒度 ⇒ **`B7 T3`（同一子树根下兄弟同名 · 正控）必红**；还原后复绿。⇒ 守住「域层冲突不升级为硬错误」这条 D4 边界（⛔ 不得因域层去重把 T3 变绿或让变异逃逸）。 （2026-12-13 回填 · 证据 `.rddf/reviews/cpptlm-module-group-instance-registry-fix-verify.md` §二 AC-11 · ✅ **满足**（变异来源粒度 → owner 粒度 ⇒ `B7 T3` 必红 ⇒ 还原复绿））

---

## 关联

- `ADR-X.22`（F-14 登记 · V22-21 已闭合 · 2026-12-13 SU「后续复测义务」· `:236` F-18 两组冻结头）
- `ADR-DGPU-08` §2.4（4 头冻结清单）
- improvement `cpptlm-module-group-instance-registry-fix`（7 AC；本文为其 AC-2 的决策前置）
- `openspec/specs/module-group-wildcard/spec.md`（`resolve()` 通配展开 + 实例注册表契约 = 本文改动的**受影响面**）—— **delta 已评估并合入**（clarifying：2 个 Requirement MODIFIED + 新增 Scenario「Independent assemblies are isolated」；Requirement 标题未变）
- change `cpptlm-module-group-unregister-delete-removal`（**D3** · archive 2026-12-13）· change `cpptlm-module-group-instance-registry-fix`（**D1/D2/D4/D5** · archive 2026-12-13）—— 验收报告 `.rddf/reviews/cpptlm-module-group-instance-registry-fix-verify.md` + D3 报告 `.rddf/reviews/cpptlm-module-group-unregister-delete-removal-verify.md`
- change `cpptlm-tlm-unit-b7-ambiguity-implementation`（archive 2026-12-13；`collect()` 剪枝面已落地）
- 事实锚点：`include/utils/module_group.hh:20-23,27-30,32-39,43-45,50-52,67-70,97-122`；`src/core/module_factory.cc:130-140,538-543,549-556,1086,1112,1337,1351,2288,2347`；`include/core/sim_module.hh:115,142`；`src/tlm/cluster/tpc_cluster.cc:32,49`；`src/tlm/cluster/compute_cluster.cc:72`；`include/tlm_legacy/cep/cep_mesh_interconnect.hh:100`；`src/tlm/gpu/dgpu_board_shell.cc:50,72`；`src/tlm/pcie/pcie_endpoint_ip.cc:208,637`；`include/utils/topology_dumper.hh:46,95,111,150`

## Status Update

- **2026-12-13 · 建文 + oracle 2 轮（architect）**：
  - **第 1 轮 REJECT**：初稿 D1「栈式 ambient + `instantiateAll` 局部 `ScopeGuard`」被判定结构性错误（工厂生命周期 ≠ 装配调用；post-assembly 静态读落默认域；乱序销毁会把析构清理转发到栈顶错误域）；D2「同名多 owner 交 B-7 裁决」被指出 owner 粒度 ≠ `ROOT(r)` 粒度；V24 多条判据恒真/假绿；备选②的否决理由含事实错误。
  - **第 2 轮复审（只验闭合）仍 REJECT**：① `parent_` 链在 Step 4.5（`:616`）时尚不存在（Step 4.6 `:650-655` 才挂），故「沿 `host_` 链定根」在装配期恒把每个嵌套壳当根；② Step 4.6 后 `context()` 若重算会翻转域 ⇒ 清理点命中另一域；③ 「无 ambient」与「静态 API 签名不变 + 调用点 0 改动」自相矛盾；④ `host_ == nullptr` 的顶层工厂共享默认表 ⇒ 与 V24-8 ③ 冲突；⑤ V24-2 同夹具含互斥断言；⑥ V24-7 仍引用不存在的 `pcie_bundles_tlm.hh` 路径；⑦ 备选②的选①理由 (b) 与其自述矛盾。
  - **第 3 版（本稿）**：按复审的 4 点最小修订重写 D1（**创建时注入 / 顶层自建 + `shared_ptr` 缓存**，ambient 仅限装配期静态转发）、D5（回退判据改为「无工厂可路由」）、V24-2 拆为 **2a（跨域）/ 2b（同期冲突）**、V24-7 换**真实路径**并注明 `ADR-DGPU-08:116` 笔误、备选②只保留布局理由 (a)。
  - **oracle 预算已用尽**（1 轮 + 1 次复审）⇒ 下一审查者为 **critic（arch 档）**；本文中的事实与判据仍可能含未发现缺陷，⛔ 不得据此宣称已审通过。
- **2026-12-13 · 附：同批的 `ADR-X.22:359` 就地改写说明（机械闸修复，非判据变更）**：该行原以 `**Status**：` 开头 ⇒ 被 `scripts/docs/gen_adr_index.py:76` 的 inline 抽取命中，并按 `:112`「取最后一个词表命中」把行末「不转 Accepted」的 **Accepted** 当作状态 ⇒ 索引把仍为 Proposed 的 `ADR-X.22` 记成 `Accepted`。修法 = 去掉 `Status:` 前缀（改为 `**Status（2026-12-11 时点 · …）**`）+ 加 supersede 注，使抽取回落到 `## Status` 段 ⇒ `docs_adr_index_check.sh` 恢复 73/73 一致。⛔ 不改判据文本、⛔ 不转 Accepted（`ADR-X.22:516` 的 append-only 纪律针对**已签批**状态，本 ADR 仍 Proposed）。
- **2026-12-13 · critic 第 1 轮（arch 档 · REJECT · mergeable no · scope_exceeded false）· finding 处置**：
  - **B1（与在效契约冲突）**：D4 原把「同名多 owner」升级为 Step 6 硬错误 ⇒ 与 main spec `:181`/`:196` 与 `ADR-X.22:493` 冲突，且会令现绿正控 `B7 T3` 转红、复用未证的「跨壳错连」文案。**已修**：D4 收窄为「域层去重 + `conflicts()` 诊断」，**硬错误判据仍归 B-7 的来源粒度**；V24-2b 改断言「诊断可见 **且** 硬错误不触发」；V24-10 改为「把来源粒度变异为 owner 粒度 ⇒ `B7 T3` 必红」的契约守卫；若将来要升级 ⇒ 另立 change 改 main spec + 取代 D4 + 换新文案。
  - **B2（文档自相矛盾）**：D1 已弃 `host_` 链，但 D5 / 选项① 仍写「域由 `host_` 链解析 / 域锚在 `host_` 链」，且 D1 原「未注入**且 `host_ == nullptr`**」判据漏掉 `DGpuSoc`（`make_unique` 构造、`host_ != nullptr`）。**已修**：统一为单一可机判规则「**未注入即自建并缓存**」（`host_ == nullptr` 仅作描述）；D5 / 选项① / 正面① 的 `host_` 链表述全部删除。
  - **B3（把未决写成已决）**：V24-9 原预断「去掉守卫应出现错误绑定」并把 `no-op` 判为「夹具无效」⇒ 违反 `ADR-X.22:380` 四选一如实记录。**已修**：恢复四选一义务（`no-op` 合法），变体只作附加判别面，另补「若变红 ⇒ 复核 `:181`/`:196`」。
  - **S1**（ambient 成本）已补负面第 4 项 · **S2**（post-assembly 清单补 `:236` + 命令取全量 + 静默降级须可诊断）已补 D5 · **S3**（`module-group-wildcard` spec 为受影响面 + delta 评估）已补冻结面判定与关联 · **S4**（`soc_cluster_a.json` 未入库）已在 V24-6 改写为「5 份已入库 + 生成器」 · **S5**（回滚第 2 项不成立）已改写为「revert 是唯一路径」。
  - **N1**（`ADR-X.22:359` 就地改写需记录）已在下方附记 · **N2**（「生产调用点 0 改动」措辞）已改为「调用点签名不变；生产文件有 diff」 · **N3**（`module_group.hh` 与 wildcard spec 的关系）已补白名单说明。
- **2026-12-13 · 双审完成 ⇒ Status 转 Proposed（architect）**：critic 复审判定 B1/B2/B3 全部闭合 · mergeable yes · 0 SHOULD_FIX（NIT 2 条已处置）· 审稿报告 `.rddf/reviews/ADR-X.24.md`。**⛔ 不转 Accepted**：本文未实施，且「具名载体实现 + V24 判据闭合 + user 裁决」三项前置未满足。**立项后的回填义务**：AC 映射（V24-1~V24-10 → change AC 编号）、`openspec/specs/module-group-wildcard/spec.md` 的 delta 评估、D3 拆分先行。
- **2026-12-13 · 实施落地 + V24 判据回填（architect）**：⛔ 本条目不改判据正文的**字面要求**（仅追加回填注 + 行内 `◐` 限定）；**勾选口径** = ① 正向断言达可执行 **且** ② 已给出等级 ⇒ **10/11 已勾**，`V24-2b` 因 ① 在本夹具下不成立而留空（见取证缺口 ①）。只追加事实与回填义务的履行记录。
  - **实施载体（两个 change，均已归档）**：① **D3** = `cpptlm-module-group-unregister-delete-removal`（archive 2026-12-13 · 实现 commit `6be4875d` · 归档 commit `cedcf3a3`）⇒ 承接 **D3**；② **D1/D2/D4/D5** = `cpptlm-module-group-instance-registry-fix`（archive 2026-12-13 · 实现 commit `e4930661` + critic 修复 `68b55401` · 归档 commit `624d0e33`）⇒ 承接 **D1 / D2 / D4 / D5**。⛔ 归档目录按 `.gitignore:64` **不入库** ⇒ 权威载体 = 本仓 git 历史 + 已入库的验收报告。
  - **AC 映射（V24 → change AC）**：`V24-1 → AC-1` · `V24-2a → AC-2` · `V24-2b → AC-3` · `V24-3 → AC-4`（+ `AC-4` 的扩展判据 `V24-3c`）· `V24-4 → AC-5` · `V24-5 → AC-6`（**由 D3 承接**）· `V24-6 → AC-7` · `V24-7 → AC-8` · `V24-8 → AC-9` · `V24-9 → AC-10` · `V24-10 → AC-11`；另 `AC-12`（spec delta）· `AC-13`（遗留清扫）为 change 侧追加判据，**不对应单条 V24**。
  - **delta 评估（§Decision 的「由立项 change 评估」义务）**：已由 `cpptlm-module-group-instance-registry-fix` 承担并合入 main spec —— `openspec/specs/module-group-wildcard/spec.md`（**2 个 Requirement MODIFIED** + 新增 Scenario「Independent assemblies are isolated」）与 `openspec/specs/tlm-unit-assembly-surface/spec.md`（`tlm-unit-assembly-hook-failure` 的**机制括注**更新为「按 `(owner, generation)` 整批撤销（撤销范围不少于单名撤销）」）⇒ **Requirement 标题均未变**；`openspec validate <change> --strict` rc=0 · `openspec validate --specs --strict` 152 items / 94 passed / **58 failed** —— 58 项按成因分解为 **46 项 `Purpose` 占位**（`TBD - created by archiving change …`，全仓同形态 46 份 ⇒ pre-existing ⇒ 归 `cpptlm-spec-purpose-*` 轨）+ **12 项「Requirement 正文 >500 字符」警告**（既有 spec 的正文体量问题，与本 change 触及的 2 个 spec **无关**）⇒ **⛔ 「58 项全为 Purpose 占位」这一全称断言不成立**，本条按分解后口径记录；本 change 触及的 2 个 spec（`module-group-wildcard` / `tlm-unit-assembly-surface`）的失败原因**仅**为 `Purpose` 占位且改动前即存在。⚠️ 另注：`V24-1~10` **未覆盖** D5 的「无工厂可路由 SHALL 输出一次 WARN」与 D2 清理点 3 的「只清本 owner 的组定义」⇒ **「V24 全勾」≠「决策全验」**。
  - **判据取证等级（⛔ 逐条分级 · ⛔ 不得归并为「均已取证」）** —— 证据一律见 `.rddf/reviews/cpptlm-module-group-instance-registry-fix-verify.md` §二：

    | V24 | 等级 | 依据 |
    |---|---|---|
    | `V24-3` | **正向实跑 + 变异必红**，◐ **① 形态与判据偏离 ⇒ 未闭合**（失败点在 Step 2、二次装配用裸工厂；判据要求 Step 4.5/7a/9 之一 + 三种复合壳形态）⇒ 见缺口 ③ | verify §二 AC-4 + 扩展判据 `V24-3c`（2 处变异必红） |
    | `V24-3c` / `V24-10` | **正向实跑 + 变异必红**（决定性变异全红并还原复绿） | verify §二 AC-4 / AC-11 |
    | `V24-1` / `V24-4` | **正向实跑 + ◐ 旧实现必红仅纸面论证**（ADR `:142`「⛔ 不以『代码看起来对』替代运行」⇒ 论证级 ≠ 实测级） | verify §二 AC-1 / AC-5 |
    | `V24-2a` | **正向实跑 + ◐ 判据要求的「旧实现必红」未取证** | verify §二 AC-2 |
    | `V24-8` | **正向实跑 + ◐**（⑤ 三条入口中 `DGpuBoard` 多卡并存**无断言**、`set_config` 早触发用 `ScopeProbe` 代理而非 `PcieEndpointIP`；④「乱序销毁」仅由 `V24-4` 间接覆盖） | verify §二 AC-9 |
    | `V24-5` | **正向实跑 + 编译诊断闸**（`module_group_deprecated_check`）+ D3 侧决定性变异（⚠️ **ASan 专项未实跑** —— 以析构探针计数 + 编译诊断闸替代，见判据行 `V24-5`） | verify §二 AC-6 |
    | `V24-6` | **基线逐字节对照**（非「变异」形态）⇒ 见缺口 ②（已修正） | verify §二 AC-7 |
    | `V24-7` | **零 diff 实测**（非「变异」形态） | verify §二 AC-8 |
    | `V24-9` | **实跑 + 四选一如实记录**（= `no-op`） | verify §二 AC-10 |
    | `V24-2b` | **正向实跑 + 变异必红**（owner 粒度变异 ⇒ 该用例 FAILED ⇒ 还原复绿）⇒ 缺口 ① 已闭合（见 2026-12-14 builder 条） | verify §二 AC-3（已补 `B7 T3` 形状 + `group:` 引用） |

    ⇒ **本文的 V24 判据尚未全部闭合**（`V24-3` ① 形态偏离（缺口 ③ · 2026-12-14 已部分闭合）+ `V24-5` ASan 未实跑 + `V24-1`/`V24-4` 的 ② 论证级 + `V24-2a` 的 ② 未取证 + `V24-8` ⑤/④ 局部缺）—— ⚠️ `V24-2b` 已于 2026-12-14 闭合（缺口 ①）⇒ **Status 不转 Accepted**（保持 Proposed）。⛔ **「V24 全勾」≠「决策全验」**：`V24-1~10` **未覆盖** D5 的「无工厂可路由 SHALL 输出一次 WARN」与 D2 清理点 3 的「只清本 owner 的组定义」两条 ⇒ 转 Accepted 的门槛口径须另行明示。
  - **✅ 取证缺口 ①（V24-2b · 夹具形状与判据相反）· 已闭合（builder 补夹具）**：原缺口描述：ADR 的 V24-2b 要求「**同一 `ROOT` 下**兄弟重名」（⇒ B-7 的 `ROOT(r)` 粒度判定为**同来源** ⇒ `ambiguous_names` **不含**该名），而实施侧夹具（`test/test_module_group_assembly_scope.cc` 的 `V24-2b`）构造的是**两个顶层壳**各内联一个 `dup` ⇒ 按 `module_factory.cc` 的 `collect(mod, n)`（root = **本层 `module_instances` 的模块名**，`:882-884`）二者**跨 root** ⇒ B-7 **会**登记歧义。⚠️ 该形状**恰是既有负控 `B7 T4`**（「不同 root 的同名模块被 `group:` 命中 ⇒ 专属硬错误」，`test/test_tlm_unit_json_assembly.cc`）⇒ 夹具一旦补上判据要求的 `group:` 引用，**必然变红** ⇒ 本夹具不是「不构成判别」，而是**与判据期望值相反**。⇒ **须由 builder 改为 `B7 T3` 的形状**（一个 `root` 壳内两个兄弟分支各含同名实例 + `group:` 引用该名 + 断言 `conflicts()` 列 2 owner **且** 装配成功）并复跑；测试内注释 `test/test_module_group_assembly_scope.cc:134-137,159` 把「顶层两个兄弟壳」称作「同一子树根下兄弟同名」属**同源语义误读**，须一并修正（⛔ `test/**` 不在 architect 写集）。**✅ 已闭合**：见下方 2026-12-14 builder 补夹具条（改 `B7 T3` 形状 + 带 `group:` 引用 + owner 粒度变异必红实测）。
  - **⛔ 取证缺口 ②（V24-6 · 取证方法缺陷，已在 architect 复核中修正）**：初版验收报告记「`examples/demo_configs/dual_cluster_soc.json` 为 pre-existing `rc=1`」—— **该结论错误**，成因是取证时**从仓库根之外的工作目录运行**（该配置的 `"extends": "examples/demo_configs/soc_cluster.json"` 是**仓根相对路径**）⇒ 从仓根运行 `rc=0`。**修正后**：以 worktree `6be4875d`（D3 已落地、V24 未落地）为基线、**两侧均从各自仓根运行** ⇒ **5 份已入库 `group:` 配置全部 `rc=0`**，且 `.out` / `.err` / `topology.dot` **15/15 逐字节相同** ⇒ **V24-6 的判据字面要求（5 份 `rc=0` + 逐字节相同）现已满足**；验收报告已据实更正（该报告在 `.rddf/reviews/**`，属 architect 写集）。⚠️ 判据文本中的「⛔ 不得作为判据对象」两条（`soc_cluster_a.json` 未入库 · `base.json` 为片段）维持不变。
  - **✅ 取证缺口 ③（V24-3 · 夹具形态偏离）· 部分闭合（builder 补夹具）**：原缺口描述：判据要求失败点为「**Step 4.5 / 7a / 9 之一**」且二次装配为「同一 `internal_factory`（`TpcCluster` / `ComputeCluster` / `CepMeshInterconnect` 形态）」，而实施侧夹具的失败点在 **Step 2**（`set_config` 抛出）且二次装配用**裸 `ModuleFactory`** ⇒ 机制（RAII 整批回滚）虽同源，**形态不符** ⇒ 与缺口 ① 同类，但按**同一标准**亦须登记。⇒ 须由 builder 补「Step 4.5 失败 → 再装配」与三种复合壳形态；⛔ 若改以「机制等价」论证收窄，**须显式声明这是判据收窄（须 user 裁决）**，不得静默当作已闭合。**◐ 部分闭合**：见下方 2026-12-14 builder 补夹具条 —— ② 的**复合壳形态**已由 `V24-3d`（生产类 `ComputeCluster`）覆盖；**① 的失败点步骤**（Step 4.5 / 7a / 9 之一）与**后两种复合壳**（`TpcCluster` / `CepMeshInterconnect`）仍未逐一取证。
  - **剩余 backlog（不阻塞本文，但显式登记 · 按可达性分档）** —— critic（`plan, build` 档 · APPROVE_WITH_CONDITIONS · **0 BLOCKER**）另提 3 项 **SHOULD_FIX**，**均须 architect 层面决策**（⛔ 实施侧不得单方面扩本文的决策面）：

    | # | 内容 | 可达性 | 与 D2/D4 决策的关系 |
    |---|---|---|---|
    | **S1** | 二次装配**失败**时旧批对象仍存活，但其登记已被入口 `eraseOwner` 清掉 ⇒ `getAllInstances()` 与 `registeredInstanceNames()` 两视图不自洽 | **可达**（非 latent）：旧实现失败后旧批**仍在登记**（两视图一致）⇒ 新实现**新增**了「失败后两视图不一致」这一可达差异 ⇒ 属 **D2 清理点 1 的已知代价**（D2 文本只规定「入口先整批摘除」，实现照做 ⇒ **未违背 D2 文本**，但该代价**未被计价**） | 修它需**新增机制**（失败时恢复旧代登记 / 把清理推到 commit 点 / 入口同时析构旧批）⇒ 属 **D2 清理点 1 的决策变更** ⇒ 须 user 裁决 |
    | **S4** | `addGroupMember` 往已存在的组加成员时保留原 owner ⇒ 跨 owner 误清 | **latent**（**零生产调用点**） | 修它需改 `GroupEntry` 的 owner 语义（单 owner → owner 集合） |
    | **S8** | G-1 的核心形态「**组名覆盖**」在域层完全不可观测（`conflicts()` 只统计实例名） | 仅**诊断面**缺口（不改硬错误判据） | 扩到组名维度 = **扩 D4 的决策面** ⇒ 须 architect 决策 |

    ⇒ 三项**均登记为待决 backlog**，本文 D1/D2/D4/D5 的**决策内容不变**（⛔ 未决 ⇒ 不改写本文）。⚠️ **三者可达性等级不同**（S1 可达 / S4 latent / S8 仅诊断面），⛔ 不得平铺为同一优先级。
  - **⛔ 不转 Accepted 的剩余门槛**：① 「user 裁决」未发生（本文转 Accepted 需 user 显式裁决，per 本仓 ADR 签发惯例）② 取证缺口 ①/③（`V24-2b` / `V24-3` 夹具）+ `V24-8` ⑤ 断言待 builder 补齐并复跑。⇒ **Status 保持 Proposed**。⚠️ **本回填已改 `## Status` 行的描述性文字**（原「未实施（D3 与域重构待立项）」已 stale ⇒ 与本文 `:183-191` 的实施记录矛盾），**但行末 `— Proposed` 未动** ⇒ ADR 索引抽取（`scripts/docs/gen_adr_index.py`：`## Status` 段**首个非空行** + 该行**最后一个词表命中**）仍取到 `Proposed` ⇒ **索引零变化**（`docs_adr_index_check.sh` 73/73 一致保持）。
- **2026-12-14 · builder 补夹具（闭合缺口 ①/③ 的一部分 + `V24-8` ⑤）**：按本文 2026-12-13 SU 条登记的 builder 待办，`test/test_module_group_assembly_scope.cc` 补 3 个用例并复跑：
  - **缺口 ①（`V24-2b`）· 已闭合**：夹具改 `B7 T3` 形状 —— **一个 `root` 壳内两个兄弟壳**（`shellA` / `shellB`）各含同名 `dup`（⇒ **owner 不同、root 相同**）+ **`group:dups` 连接引用**该名 + 断言 `conflicts()` 列 **2 个 owner** **且** 装配成功；测试内的同源语义误读注释一并修正（不再把「顶层两个兄弟壳」称作「同一子树根下兄弟同名」）。**判别力实测**：B-7 来源粒度 → owner 粒度变异 ⇒ 该用例 **FAILED**（`REQUIRE(top.instantiateAll(cfg))` → `false`）⇒ 变异可逃逸的缺陷已消除 ⇒ 还原后复绿。
  - **缺口 ③（`V24-3` ② 的复合壳形态）· 已闭合**：新增 `V24-3d` —— 用**生产类 `ComputeCluster`**（`cu_count=1` + `cu_template` + **内联子模块**）⇒ 其 `internal_factory` 被 `instantiateAll` **连续调用两次**（① 基类装 `inline_child` ② 装蓝图 `cu0`→`scalar_cache`/`l1_cache`）⇒ 断言第 ① 次的 `inline_child` **已被旧代清理摘除**（`count == 0`）+ 域内名字集合 = 4 + wildcard 命中数 = 4 ⇒ **无幻影名 / 无重复名**。
  - **`V24-8` ⑤ · 部分闭合**：新增 `V24-8b`（多卡并存）—— 用**公开类 `DGpuSoc`**（`DGpuBoard` 内部同一条路径的载体，`make_unique<DGpuSoc>` ⇒ 「未注入 ⇒ 自建根」）⇒ 两个并存实例各自**独立自建域**（域 id 不同）、各自域内只见自己的同名实例、域层无跨卡冲突。⚠️ **未用 `DGpuBoard` 本身**：其 `soc_` 为**私有**且无公开 accessor ⇒ 内部域**无法从外部断言**；暴露它属**公开 API 变更**（超出夹具补齐范围）⇒ 登记为待决。
  - **回归**：`[assembly-scope]` **9 例 / 66 assertions** 全绿；9 个标签集合全绿（`[module][group]` 58/10 → **77/12** · `[dgpu]` 239/58 → **250/59** · 其余同前）。
  - **⛔ 仍未闭合**：① 「user 裁决」未发生；② `V24-3` ① 的**失败点步骤**（Step 4.5 / 7a / 9 之一）与三种复合壳形态中的**后两种**（`TpcCluster` / `CepMeshInterconnect`）未逐一取证（现有形态为 `ComputeCluster`）；③ `V24-8` ⑤ 的 `DGpuBoard` 本身（公开面受限）；④ `V24-1` / `V24-2a` / `V24-4` 的 ② 论证级、`V24-5` 的 ASan 未实跑。⇒ **Status 保持 Proposed**。
- **2026-12-14 · builder 补夹具（续）：`V24-3` ① 的失败点步骤 + 后两种复合壳形态闭合**（`test/test_module_group_assembly_scope.cc` · `[assembly-scope]` **12 例 / 89 assertions**）：
  - **`V24-3` ①（失败点 = Step 4.5）· 已闭合**：新增 `V24-3e` —— 顶层 `shell`（`ScopeProbe`）装配成功后其**内联子模块**失败 ⇒ 失败点是 **Step 4.5**（`src/core/module_factory.cc:652` 的 `return false`，嵌套装配向上传播），而非既有夹具的 Step 2；随后**同一工厂**启动**装配 2**，断言 `shell` 不重复、失败代 `bad` 不残留、wildcard 命中 = 2。判据原文为「Step 4.5 / 7a / 9 **之一**」⇒ 本形态满足。
  - **`V24-3` ②（后两种复合壳）· 已闭合**：`V24-3f` = **`TpcCluster`**（`cu_template` + `cu_per_tpc` + 内联子模块 ⇒ 其 `internal_factory` 连续两次 `instantiateAll`：内联子树 / `compute_grp`）；`V24-3g` = **`CepMeshInterconnect`**（内联子模块 + 蓝图 `configs/interconnect/cep_mesh_2x2.json` 的四 `RouterTLM`）⇒ 两者均断言第一代 `inline_child` 已摘除 + wildcard 命中 = 5。
  - **决定性变异（逐个实跑，两处互补）**：禁 **D2 清理点 1**（`:208` `eraseOwner`）⇒ `V24-3` / `V24-3d` / `V24-3f` / `V24-3g` **4 例必红**（85 assertions · 4 failed）；禁 **D2 清理点 2**（`:224` `eraseGeneration`）⇒ `V24-3` / `V24-3c` / `V24-3e` **3 例必红**（78 assertions · 3 failed）。两处均**还原复绿**（`git diff --stat src/core/module_factory.cc` 为空 · `grep -c "MUT-"` = 0）。**边界事实**：`V24-3e` 对清理点 1 的变异**不敏感**（失败代名字由清理点 2 撤销）⇒ 两处变异须**分开**记录，⛔ 不以单处变异冒充全覆盖。
  - **回归**：`[assembly-scope]` 12 例 / 89 assertions 全绿；`[module],[group]` 24 例 / 137 assertions 全绿。⛔ **实现零改动**（本条目只补夹具与交接包）。
  - **`V24-8` ⑤ 的 `set_config` 早触发面 · 已用真实类（同批追加）**：新增 `V24-8c` —— `PcieEndpointIP` 经 `ModuleFactory` 装配（`params.link_layer.enabled = true`）⇒ 其 `set_config` 内触发的 composite 装配与顶层**共用同一域**（`ep->getInternalFactory().assembly_context() == top.assembly_context()`）。**决定性变异**：禁用「创建后立即注入」（`src/core/module_factory.cc:486` 的 `set_assembly_context`）⇒ 该用例**必红**（内层工厂走 D1 的「未注入自建」兜底 ⇒ 独立域）⇒ 实测印证 `:118` 的「漏注入即域分裂」。⇒ **⑤ 的代理由 2 处减为 1 处**（仅 `DGpuBoard` 多卡并存仍用 `DGpuSoc` 代理）。
  - **回归（含 `V24-8c`）**：`[assembly-scope]` **13 例 / 93 assertions** 全绿；`[module],[group]` 24 例 / 137 assertions 全绿。
  - **⛔ 仍未闭合**：① 「user 裁决」未发生；② `V24-8` ⑤ 的 `DGpuBoard` 多卡并存仍用**公开类 `DGpuSoc`** 代理（`DGpuBoard::soc_` 私有且无 accessor ⇒ 暴露它属公开 API 变更）⇒ 是否接受该代理 = **architect / user 裁决**；③ `V24-1` / `V24-2a` / `V24-4` 的 ② 论证级、`V24-5` 的 ASan 未实跑。⇒ **Status 保持 Proposed**。
  - **交接包（G-1 载体）已建**：`.rddf/reviews/cpptlm-module-group-instance-registry-fix-handoff.md` —— **引用式汇聚**（只给指针与结论，⛔ 不复述决策正文与验收证据）。
- **2026-12-14 · G-5 收口：三项 critic backlog 的**架构面判定**（architect）** —— 对 critic（`plan, build` 档 · APPROVE_WITH_CONDITIONS · 0 BLOCKER）提的 3 项 SHOULD_FIX，本轮给出**架构面裁决**（⛔ 三项**均不升为 D2/D4 修订** ⇒ 本文 D1/D2/D4/D5 的**决策文本不变**）：

    | # | 架构面判定 | 闭合条件 / 后续载体形态 |
    |---|---|---|
    | **S1** | **D2 文本未被违背，但该代价未被计价** —— D2 清理点 1 只规定「`instantiateAll` **入口** ⇒ 若本 owner 有旧代登记则先整批摘除」，实现（`src/core/module_factory.cc:208` 的 `eraseOwner`）**照做**；代价是清理点 1（`:208`）早于对象存活期切换（`:2375` 的 `instances = std::move(object_instances)`）⇒ **失败路径**下旧批对象仍存活但其登记已清 ⇒ `getAllInstances()` 与 `registeredInstanceNames()` 两视图不一致（旧实现下二者**一致** ⇒ 这是本 change **新增**的可达差异，非既有缺陷）。**裁决**：这是「装配代际的**登记隔离**」与「对象存活期」两个窗口**不重叠**的**结构性代价**，⛔ 不是实现缺陷、⛔ 不改 D2 文本。**须 user 裁决**的选项留待后续：① 显式化边界（在 D2 补一句「清理点 1 ⛔ 不保证失败路径下 `getAllInstances()` 与登记视图同源」）= **决策文本补充** ⇒ 须 user 裁决 + critic（arch 档）复审；② 改机制（失败时恢复旧代登记 / 把清理推到 commit 点 / 入口同时析构旧批）= **D2 清理点 1 的机制变更** ⇒ 须另立 change。⇒ **当前按 ①/② 均未决登记**，本文不宣称该项已闭合 |
    | **S4** | **latent（零生产调用点）** —— `addGroupMember` 往已存在的组加成员时保留原 owner ⇒ 跨 owner 误清（`eraseOwner(B)` 清不掉、`eraseOwner(A)` 误清 B 的成员）。因**无生产调用点** ⇒ 无可达行为差异。**裁决**：⛔ 不改 `GroupEntry` 的 owner 语义（单 owner → owner 集合）—— 该改动会触及 D2「组定义带 `(owner, gen)`」的**存储语义**（D4 的去重/诊断面亦读它）⇒ 成本与风险高于当前收益。**闭合条件**：当 `addGroupMember` 出现**首个生产调用点**时，以「owner 集合 + `eraseOwner` 按集合成员判定」为**独立 change** 处理（不改本文） |
    | **S8** | **仅诊断面缺口（不改硬错误判据）** —— G-1 的核心形态「**组名覆盖**」在域层**完全不可观测**（`conflicts()` 只统计实例名）。**裁决**：⛔ **不扩 D4 的决策面**（D4 明文只要求「同名多 owner」的确定性去重 + `conflicts()` 诊断）⇒ 扩到组名维度需**取代 D4** 并改 main spec ⇒ 按 D4 自身的「若将来确需把 owner 粒度升为硬错误 ⇒ 另立 change」的同款体例处理。**闭合条件**：以**独立 change** 扩 `conflicts()` 到组名维度（需组表保留覆盖历史）⇒ **先出设计再动 D4** |

    ⇒ **G-5 的裁决结论**：三项**均维持 backlog**，**本文 D1/D2/D4/D5 的决策内容不变**（⛔ 未决 ⇒ 不改写本文）；S1 的两个可选口径（显式化边界 / 改机制）**须 user 裁决**，S4 / S8 以「触发条件 + 独立 change」收口。
- ⛔ 本文不含实施内容（实施记录见 `## Status Update` 2026-12-13「实施落地 + V24 判据回填」条），⛔ 不改 `ADR-X.22` 判据文本。

- **2026-12-14 · S1 收口：D2 清理点 1 的机制修订 = (B) 失败时恢复旧代登记**（user 裁决「S1 = ② 改机制」· architect 裁定子方案 · oracle **APPROVE** · 审稿见 `.rddf/reviews/` 的本条记录）：
  - **决策**：`instantiateAll` 入口**仍**整批摘除本 owner 的旧代登记 —— **不改清理点 1 的时机**（`F-12` 的修复依赖「第二次装配只看见自己」，见 `:218` 的 `V24-3d` 与 `:225` 的「禁 `:208` ⇒ 4 例必红」）；**新增**：失败早退时按快照**恢复上一代（`gen_old`）**的实例名与组定义 ⇒ 失败重装配对旧代**登记视图**而言是**原子 no-op**（⛔ 不含失败代在 Step 6 已建立的端口绑定等副作用）。
  - **被否方案（记录，⛔ 不再讨论）**：

    | 方案 | 否决理由 |
    |---|---|
    | **(A)** 清理推到 commit 点 | ⚠️ **理由已按 2026-12-14 critic 复审订正**（原写「`V24-3d/f/g` 必红」与证据不符：`:225` 记录的是**禁** `:208` 的变异，而「推迟到 commit 点」的变异在夹具取样点（`instantiateAll` 返回之后）**仍绿** —— 两种变异不同）。**真正的否决理由**：① **装配期可见性窗口** —— gen2 的 Step 3/6 期间 `registeredInstanceNames()` 的合并视图（`module_group.hh:109-120`）会含 gen1 名字 ⇒ `resolve("group:*")` 扇出到旧代名 ⇒ 幻影/重复命中（**该形态此前无判据钉住 ⇒ 本 SU 新增 `V24-11` ⑧**）；② **组定义永久丢失** —— `defineGroup` 按组名覆盖（`:146`）⇒ gen2 覆盖同名组后失败 ⇒ 旧代组不可恢复 |
    | **(C)** 入口析构旧批 | 空集陷阱（判据平凡满足）+ 推翻 `pcie_endpoint_ip.cc:168/624` 的 `!getAllInstances().empty()` 语义 + 与 `module_factory.hh:42-45`「失败路径不得提前释放 `unique_ptr`」冲突 |
    | 只摘实例名、不摘组定义 | `resolve` 对字面成员原样透传（`module_group.hh:366-369`）⇒ 由「读空组」变成「读悬垂名」，比现状更糟 |
    | 影子槽位 / 把登记做成 `instances` 投影 | 读口合并 = 装配期可见旧代（同 (A) 病）；单一投影在 Step 6 不成立（此时本代对象尚未提交） |

  - **实现约束（SHALL · 每条可审）**：
    1. **快照与摘除合成一个原子操作**：`[[nodiscard]] AssemblyContext::detachOwner(OwnerId) -> OwnerSnapshot`，其返回值作为 `AssemblyScope` 的构造实参（C++ 实参求值先于构造体 ⇒ 快照必然早于任何本代登记）；⛔ 不得写成 `:208` 之后的两条独立语句。
    2. **恢复顺序固定**：`ModuleGroup::swapScope(prev)` → `if (committed) return;`（快照只丢弃、绝不 deref）→ `ctx->eraseGeneration(owner, gen_cur)` → `ctx->restoreOwner(std::move(snapshot))`。⛔ 不得 restore 先于 erase（否则被本代覆盖的同名组键静默插入失败）。
    3. **恢复必须用快照内的 `(owner, gen_old)` 登记**；⛔ 不得使用当前 `gen`。
    4. **触发条件 = `committed == false`**；⛔ 不得绑定 `instantiateAll` 的返回值（`:2377-2378` 存在「返回 false 但已提交」）。
    5. **owner 封闭**：快照/恢复仅覆盖 `owner_id_`；⛔ 不含、不触碰子 owner（旧批子树的登记从未在入口被摘 ⇒ 不得「恢复」二遍）。
    6. **异常安全**：`~AssemblyScope() noexcept`；恢复路径的易失败步骤包 `try/catch(...)` ⇒ `stderr` WARN + 保持 `eraseGeneration` 之后的状态（= 今日 S1 形态，非新增危害）。⛔ 不得宣称「恢复零分配」。
    7. **恢复实现取值拷贝形态**：`ownerInstances(owner)` / `ownerGroups(owner)` 两个只读访问器 + **ctx 级** `AssemblyContext::registerInstance` / `AssemblyContext::defineGroup`；⛔ **不得**用静态 `ModuleGroup::registerInstance` / `ModuleGroup::define`（约束 2 已把 `swapScope(prev)` 放最前 ⇒ 静态转发此时指向父域 / legacy 默认表，恢复会**静默落错域**）。快照 = **入口时刻的 as-of-now 视图**（⛔ 不含「已被他人覆盖掉」的本 owner 组定义）；node_handle 形态若后续采用，须把 `insert(node).inserted == false` 视为**实现缺陷**（断言/日志）。
    8. **`V24-7` 白名单扩展（本 SU 授权，限此范围）**：`include/utils/module_group.hh` 允许新增 `OwnerSnapshot` / `detachOwner` / `restoreOwner` / `ownerInstances` / `ownerGroups`；⛔ 不改 `resolve` 返回类型 · ⛔ 不改 `defineGroup` 的按名覆盖语义 · ⛔ 不改 `GroupEntry` 单 owner 语义（S4）· ⛔ 不改 `clearAll` / `clearGroups` 语义。`src/core/module_factory.cc` 允许改 = `:203-228` 区段；`~ModuleFactory`（`:131-134`）**零 diff**。**载体落地后须复跑 `V24-7` 并在其回填注追加「白名单已按 2026-12-14 SU 扩展」**（⛔ 不改正文；`:151` 的 V24-7 条目文本与「✅ 满足」注将随后过期，须同批更新其勾选注）。
    9. **装配期可见性不变**（入口摘除语义保留）⇒ `F-12` 与 `V24-3` 系列的判别力不得退化。
    10. **每次恢复后断言**（debug）：恢复的每个 `SimObject*` 均可在 `instances` 的地址集合中查到（它必须是上一**已提交**批的成员）—— 该断言同时是「若有人把快照扩成整域则必红」的护栏（`object_instances` 声明于 `:452`、`AssemblyScope` 于 `:228` ⇒ 析构顺序为 `object_instances` 先）。

  - **明示不承诺（⛔ 不得据此反推已闭合）**：
    - **不保证恢复「被本代覆盖的**他人**组名」** —— `defineGroup` 是 `groups_[name] = …`（无覆盖历史）⇒ 若 `g` 原由子 owner 定义、被本 owner 的 gen2 覆盖后失败，则 `g` 消失。要完整恢复须给组表加覆盖历史 = 扩 D4/D8 ⇒ **超本 SU 范围**（记为已知边界）。
    - **不保证装配期（gen2 进行中）能看到旧代**（入口摘除语义保留）。
    - **同工厂重入 `instantiateAll` 不在本案**（现有调用图无此形态：嵌套走子工厂）。
    - **`V24-1~V24-10` 未覆盖的两条义务**（`:202` 已登记，本 SU 继续有效）：① **D5** 的「无工厂可路由 SHALL 输出一次 WARN」② **D2 清理点 3** 的「只清本 owner 的组定义」⇒ 二者**无判据覆盖**，登记为**已接受且未验证**（⛔ 不得视为已证）。

  - **新增判据 `V24-11`（本 SU 追加 · 形状同 `V24-3*` · 含变异必红）**：
    - ① gen1 成功 + gen2 **末段失败**（Step 9 钩子 / Step 4.5 各一形态）⇒ `registeredInstanceNames()` 与 `resolveGroup("group:*")` == **gen1 的取值**。
    - ② gen1 定义 `g`（members=A），gen2 把 `g` 改成 B 后在 **Step 3 之后**失败 ⇒ 失败后 `groupMembers("g") == A`（**本机制的价值所在**）。
    - ③ gen1 **无** `g`，gen2 定义 `g` 后失败 ⇒ 失败后 `g` **不存在**（证明清理点 2 未被 restore 破坏）。
    - ④ 失败后旧实例仍可被 `group:` 连上（重试成功 + 连接数正确）。
    - ⑤ 嵌套：失败前后**子 owner** 的登记条数不变、无重复条目（约束 10 的断言实跑）。
    - ⑥ **变异必红（按可观测性分级；⛔ 不再声称三处都能由行为判据覆盖）**：⑴ restore 挪到 `committed` 之后 ⇒ ①② 之一必红；⑵ `detachOwner` 拆到**本代首次登记之后** ⇒ ①② 之一必红；⑶ 「恢复键改成当前 `gen`」**不进入行为判据** —— 现有读口只暴露名字（`:109-120`）与成员（`:159-162`），`gen` 标签不可观测 ⇒ 改由实现侧 **debug 断言**覆盖（`GroupEntry.owner == owner_id_ && GroupEntry.generation == gen_old`），标注为 defense-in-depth。
    - ⑦ 回归：`[assembly-scope]` 全绿 + 「禁 detach」变异仍 **4 例必红**（`V24-3` 系列的判别力不得退化）。
    - ⑧ **装配期可见性（钉住「不改清理点 1 时机」这一承重不变量）**：gen1 的唯一实例名为 `old_only`；gen2 的 config 带一条 `group:*` 通配连接 ⇒ gen2 **装配期**展开**不得**命中 `old_only`（入口摘除语义保留）。⛔ 若实现改推 (A)（装配期可见旧代），本条必红 —— 该不变量此前**无判据**，`V24-3` 系列的取样点在返回之后 ⇒ 抓不到。
  - **⚠️ 与旧结论的关系（必读，防误读为自相矛盾）**：正文 `:202` 的「V24 判据尚未全部闭合 ⇒ Status 不转 Accepted」与 `:215` 的「⛔ 不转 Accepted 的剩余门槛」是 **2026-12-13/14 的阶段性判定**，两者均已被**本 SU（user 2026-12-14 裁决 Accept）supersede**。⛔ **判据闭合度本身未变**（仍以 `:191-195` 的分级表为准：`V24-8` ⑤ 为代理 · `V24-1`/`V24-2a`/`V24-4` 的 ② 为论证级 · `V24-5` 的 ASan 未实跑）；改变的是**状态判定依据** —— 由「判据全闭才转 Accepted」改为「user 显式裁决 + 残留登记」。⇒ 读者不得据本 ADR 的 `Accepted` 反推「V24 全部验证通过」。
  - **实施载体**：`cpptlm-module-group-assembly-failure-rollback`（improvement 已起草 · metis 1 轮已回填）⇒ 其 AC 须按本 SU 的 `V24-11` ①~⑦ 重写；⛔ 原「两视图相等」判据作废（作用域不同 + 可被 (C) 空集平凡满足）。

- **2026-12-15 · V24-7 冻结路径集修正（5 → 4 · 同 `ADR-X.22` 2026-12-15 SU · d7 AC-6 前置①）**：
  - **裁定（supersede `:99-100` / `V24-7` `:151` 的 5 路径字面）**：冻结面有效真实路径 SHALL 读作 `ADR-DGPU-08` §2.4 的 4 头（`include/abi/cpptlm_emulator.h` / `include/tlm/gpu/pcie_endpoint_tlm.h` / `include/bundles/pcie_bundles_tlm.hh` / `include/tlm/gpu/pcie_display_device.hh`）；`include/tlm/pcie/pcie_endpoint_ip.hh` 移出（属 `ADR-X.20` D7 放开面，非 IC5 真实冻结）。
  - **保留**：`V24-7` 的 `[x]` 与 2026-12-13/14 的「5 路径零 diff」实测保留为**历史事实**（当时 d7 尚未实施）；该取证是 5 路径**超集**零 diff ⇒ 收窄为 4 路径后子集仍成立（不丢失）；本条不推翻也不重新取证；`SimModule::simulate_instantiate` 签名 / `SimModule` 尺寸不变；`module_group.hh` 白名单不变。
  - **边界**：不改本 ADR 正文 / 其他 V24 条目 / Status / 其他 SU；不宣称 main spec 已对齐（见 `ADR-X.22` 2026-12-15 SU 的交办 1）。
  - **关联**：`ADR-X.22` 2026-12-15 SU；`cpptlm-tlm-unit-d7-unfreeze-pcie-endpoint-ip` AC-6①；`ADR-DGPU-08` §2.4 / `:35` / `:289`；`cep-core-contracts:165`。

- **2026-12-16 · V24-8⑤ `DGpuBoard` 多卡并存取证口径裁决（不新增公开 API；代理仅按 ◐ 机制级证据接受，V24-8⑤ 未完全闭合）**：
  - **事实**：`DGpuBoard::load_soc_config` 每卡 `make_unique<DGpuSoc>`（`src/tlm/gpu/dgpu_board_shell.cc:49-51,71-72`）→ `DGpuSoc::simulate_instantiate` → `SimModule::simulate_instantiate` → `if (!ctx_) ctx_ = std::make_shared<AssemblyContext>()`（`src/core/module_factory.cc:201-205`）。在「未注入 ⇒ 自建根域」判定点上，`DGpuSoc` 代理与 `DGpuBoard` 内部路径逐行同构。
  - **裁决 1（⛔ 不新增公开 API）**：不为测试暴露私有 `DGpuBoard::soc_` 或新增 `assembly_context()` accessor。已有零 API 直测路径：`DGpuBoard::pcie_ep()`（`include/tlm/gpu/dgpu_board_shell.hh:128-132`）/ `soc_noc_module()`（`:151`）为公开；`SimModule::getInternalFactory()`（`include/core/sim_module.hh:167-169`）与 `AssemblyContext` 查询为公开；子工厂在 `src/core/module_factory.cc:501` 被注入 `soc_` 的 `ctx_`。
  - **裁决 2（代理口径 = ◐ 机制级，⛔ 不得写成「DGpuBoard 多卡并存已完全取证」）**：`V24-8b`（`test/test_module_group_assembly_scope.cc:452-480`，两个 `DGpuSoc`）**仅**覆盖「独立 standalone `DGpuSoc` 未注入 ⇒ 各自自建根域、域互不可见」这一机制面。明确**未覆盖**的 `DGpuBoard` 板级面：每卡独立 `eq_`、`board_cfg["modules"][0]` 解包与失败传播、`destroy()` 析构后重载生成新域、板级乱序销毁（V24-8④ 板级形态）、ABI 多卡入口，以及未来 `DGpuBoard` 改为外层工厂装配的回归。⇒ **V24-8⑤ 尚未完全闭合**；本 ADR 的 D1~D5 决策与既有 V24 判据文字不变（仅追加本口径）。
  - **闭环条件（交 builder，零 API 变更）**：在 `test/test_module_group_assembly_scope.cc` 补 `DGpuBoard` 直测 —— 两个 `DGpuBoard` 仅调 `load_soc_config`（不起 `init()` / 线程），断言两板 `pcie_ep()->getInternalFactory().assembly_context()` 非空且互异；同板 `pcie_ep()` 与另一可查 `SimModule` 子模块的 `assembly_context()` 相等。本条不授权/不要求本 ADR 改 Verification 文本；直测落地后由 architect 在本段追加闭合记录。
  - **关联**：`ADR-X.24` 2026-12-14 SU（V24-8⑤ 登记「登记为待决」）；`.rddf/reviews/tlm-unit-coverage-actions-2026-12-16.md`（oracle 复核处置）。

- **2026-12-20 · `ADR-X.25` 实施同步（装配域复用不变；append-only · 不改决策文本）**：
  - **触发**：`ADR-X.25` 6 change 实施落地（根级全树环检测复用 `AssemblyContext`）。
  - **SU 条款**：① 端口粒度环检测边按 `(owner, generation)` 写入共享 `AssemblyContext`，`instantiateAll` 入口/失败时按代整批撤销（对齐本 ADR D2 清理点 1/2，不新造第二套域或根判定）；② 根 factory 判定由 `assembly_context()` 归属决定（⛔ 不以 `host_ == nullptr` 猜根）。
  - **不改**：本 ADR D1~D5 决策文本、V24 判据文本、Status（Accepted）。
  - **关联**：`ADR-X.25` · `cpptlm-tlm-unit-root-cycle-detection`。

## 修订记录

- **2026-12-25 · Tier 1a · 事实勘误（路径）**：正文活引用 `include/tlm/` → `include/tlm_legacy/`（5 处 / 行 36,99,100,166）；base commit `d53690a9`；依据 Entry #586 + `.rddf/reviews/adr-x-stocktaking-path-registry.tsv`；**决策语义零变**（仅路径前缀替换，无决策增删改）。

- **2026-12-25 · Tier 2 · SU 决策口径回写（冻结路径集 5 → 4 · consolidation）**：正文**选项对比中的冻结面判定 `:99-100` + `## Verification` V24-7** 的「两组 5 路径」回写为本 ADR 2026-12-15 SU 裁定的**有效 4 头**（`pcie_endpoint_ip.hh` 移出冻结面）。**等价性**：原正文语义 = 「`ADR-DGPU-08` §2.4 的 4 头 + `INV-CEP-07-IC5` 的 `pcie_endpoint_ip.hh` = 两组 5 路径零 diff」⇒ 当前有效语义 = 2026-12-15 SU 裁定「冻结面有效真实路径 SHALL 读作 `ADR-DGPU-08` §2.4 的 4 头；`pcie_endpoint_ip.hh` 移出（属 `ADR-X.20` D7 放开面、非 IC5 真实冻结）」+「历史 5 路径零 diff 取证为**超集** ⇒ 收窄为 4 路径后子集仍成立（不丢失）、不推翻也不重新取证」⇒ 回写后语义 = 与该 SU 一致；⛔ V24-7 `[x]` 保留、⛔ 2026-12-13/14「5 路径零 diff」取证形态保留（历史事实）、⛔ `SimModule::simulate_instantiate` 签名 / `SimModule` 尺寸不变要求不变、⛔ `module_group.hh` 白名单不变。依据 `ADR-GOV-01` D3(b) + D5 + 本 ADR 2026-12-15 SU（裁定 + 保留 + 边界）；base commit `d53690a9`；oracle + critic 双审（报告 `.rddf/reviews/adr-x-stocktaking-tier2-round2-review.md`）；**决策语义零变**（既有 SU 原文零改动）。
