---
name: cep-ssp-config-surface
priority: P1
phase: phase-10
category: core-impl
type: feature
主题: Coherence Exploration Platform(CEP)— 协议中立一致性互联仿真平台
依赖: ADR-CEP-24, ADR-CEP-12, ADR-CEP-06, ADR-CEP-00, cep-topology-synthesis
来源: objective `obj-cep-ssp-driven-pipeline` §4.3（SYN-1）· architect 裁决 `SYN-D1`（v2）· `.rddf/reviews/cep-ssp-pipeline-rulings.md` §①
生成时间: 2026-11-28
状态: "✅ **已归档**（2026-11-28 · change `cep-ssp-config-surface` → `openspec/changes/archive/2026-11-28-cep-ssp-config-surface/` · 台账 Entry #566（立项）→ #567（归档 + 五步链闭合 + 验收 AC 23/23）· 验收 `.rddf/reviews/cep-ssp-config-surface-verify.md` · 实施单元 = objective `obj-cep-ssp-driven-pipeline` 的 **SYN-1**（`cep.ssps` 四形态 + 目录化冻结边界 + 消费者零残留迁移）· 状态行 2026-11-30 回填）"
roadmap_ref:
  project_id: Coherence Exploration Platform(CEP)— 协议中立一致性互联仿真平台
  phase: phase-10
---

# cep-ssp-config-surface

**主题**: Coherence Exploration Platform(CEP)— 协议中立一致性互联仿真平台
**优先级**: P1 | **来源**: objective `obj-cep-ssp-driven-pipeline` §4.3 + architect 裁决 `SYN-D1`（v2）
**阶段**: phase-10 | **分类**: core-impl | **类型**: feature

## 架构依据

| 依据 | 内容 |
|---|---|
| architect 裁决 `SYN-D1`（v2 · `.rddf/reviews/cep-ssp-pipeline-rulings.md` §①）| `cep.ssps` **四形态**（文件 / **目录** / 内联 / 缺省）+ **9 条解析规则** + **冻结边界** + **C6 正确方向** —— 本 change 的**权威设计输入**（⛔ 本 change 不重裁其取舍）|
| 同上 · 事实 2 | `cep.ssps` **当前 0 形态**：只有硬编码 `kDefaultSspsPath`（`include/tlm/cep/instance_assembly_loader.hh:38`，唯一读取点 `:139`）⇒ 本 change 是**新建**面，不是改造 |
| 同上 · 事实 3 | `include/tlm/cep/ssps.json` **在 M1 冻结集**；其唯一守护是 V-24-2 对 2 个内置 SSP 的逐格对账 ⇒ **第三个及以后的 SSP 零对照面** |
| 同上 · 事实 5 | `test/cep_adr_parser.hh` 的 `parse_registered_ssp_ids()` = **纯文本扫描**（限定 `"ssps"` 数组段、假设单文档）⇒ 目录形态下**必然失效** ⇒ 必须改调 loader API |
| 同上 · 事实 6 | `scripts/test/config_type_registration_check.sh` 用 `os.walk("configs")` 递归扫全 `configs/`（只排除 `param_rules`）、解析失败即红 ⇒ 用户写坏 `configs/cep/user/*.json` 会**红全仓 CI**（与 `param_rules` 排除先例并列）|
| `ADR-CEP-24` 决策 4 路径 A | `RefKind` 第 4 档 `UserDefined` + 协议级 `source`（值域恰 `user_defined`，**条目级**字段，`ssp_loader.hh:116-120` 的 E15 兜底）⇒ 本 change 的 `user/` 面承接它 |
| `ADR-CEP-12` 裁决① | `include/tlm/cep/protocol_instances.json` 是 ArchForge 的**逐字段派生副本**（`cep_decl_alignment_check.sh` 强制相等）⇒ ⛔ `ssps` 声明面**不进**该派生面（本 change **不动** ArchForge 派生链）|
| `ADR-CEP-00` 决策 1 | 权威分层：本仓**不是**拓扑设计真源 ⇒ 本 change 只提供**定位与登记面**，⛔ 不接管 ArchForge 的协议定义职责 |
| `ADR-CEP-24` SU 第五则 · V-24-14/15/17 | 逐字要求 `FROZEN_GLOBS` 含 `include/tlm/cep/ssps.json` 两条枚举 + manifest 含该键 + 「该目录下**共 5** 条」⇒ 旧件移出后这三条**永久不可满足** ⇒ 须 **append-only `## Status Update` 重锚**（用户 2026-11-28 裁决：视作**指针迁移**，走 builder 追加 SU，不重裁决策）|
| metis（2026-11-28 · 1 轮）| 23 条 gap ⇒ **8 条 P0**（不可判项）+ **5 条 P1**（治理面重量）+ 5 条 P2 ⇒ **逐条处置见文末「metis 结论」段** |

## 范围

**In Scope（5 项任务 + 4 项追加）**

| # | 改动 | 说明 |
|:--:|---|---|
| **T1a** | `cep.ssps` **四形态** + **10 条规则** + 三态语义 | 形态 = 文件 / **目录** / 内联（**对象**）/ 缺省（`configs/cep/`）；⛔ 内联**数组** ⇒ 红（`SSPCFG-03`，与 E1/E2 同源）；**10 条** = 裁决 9 条 + **第 10 条冻结逃逸封堵**（含 `.`/`..` 段 ⇒ 红）|
| **T1b** | ⭐ **冻结边界（本 change 第一条 AC）** | `configs/cep/std/*.json` 逐件进 `FROZEN_GLOBS` + **「该 glob 匹配数 > 0」断言**（显式白名单，⛔ 不做「所有 glob 非空」）· `user/*.json` **不在** glob · `configs/cep/` **根级 `.json` = 0** · 同名按 **`id`** · 旧 `include/tlm/cep/ssps.json` **移出**（C-1b 声明行）· ⛔ 不留双真源 |
| **T1c** | ⭐ **消费者迁移（改为零残留判据）** | ⛔ 不用「N 处全部迁移」作 AC（计数口径不可判）⇒ 改**零残留 grep 判据**：代码域（`include/ src/ test/ scripts/ tools/ configs/ examples/`）内 `include/tlm/cep/ssps.json` 字面量**命中数 == 0**（豁免清单逐条列出且仅含冻结 ADR/spec 引用）|
| **T1d** | 新闸 `scripts/test/cep_ssp_layout_check.sh` | 10 条规则 × **红因签名断言**（⛔ 不断言 rc≠0）+ 冻结逃逸 + 空 glob + 零残留 + 载体登记（ctest + `scripts/README.md` 闸表 + `docs/ONBOARDING.md §5.5` + `configs/AGENTS.md` 子目录表 + 根 `AGENTS.md` STRUCTURE）|
| **T1e** | **C6 方向（v1 写反）** | 生成的示例拓扑**落顶层** `configs/cep_*.json` 并登记 `cep_iag_gate_reconcile_check.sh` 的 C6 清单（⛔ 不得为躲 C6 塞进子目录 = 逃出 IAG 校验）|
| **+1** | **冻结文本同步**（metis P1-9）| 4 份冻结 spec（`cep-core-contracts:340` · `cep-ssp-declaration:21,60,65,71`（`:65` 是 **SHALL 成对存在** ⇒ 删文件即违约）· `cep-ssp-runtime:27` · `cep-topology-synthesis:15`）+ `ADR-CEP-24` 的 **V-24-14/15/17**（append-only `## Status Update` 重锚）⇒ 冻结闸只查 hash，**查不出路径已失效** |
| **+2** | **schema 成对重述**（metis P1-10）| 口径改「**一个 schema 覆盖一族声明件**」：`include/tlm/cep/AGENTS.md` 铁律 3 + `:39` 声明源清单 + `cep_ssp_check.sh:87`（D-1）三处同步 |
| **+3** | **SYN-2 生成物再生成**（metis P1-11）| `configs/cep_ssp_soc_minimal.json` + `.provenance.json` 用新路径重生成（`tools/ssp_gen_topology.py` 把 `ssp_file` 写进 provenance ⇒ `test_cep_ssp_gen_topology.sh` 的 **G13** 必红）|
| **+4** | **用户面不被既有闸误伤**（metis P1-12）| `configs/cep/user/` 排除出 `config_type_registration_check.sh` 的扫描域（同 `param_rules` 先例）⇒ 畸形 user 文件只红本 change 的布局闸，不红全仓 CI |

**Out of Scope**

- ⛔ **协议语义**（状态机 / perm 投影的正确性）⇒ 属 `ssp_interpreter` 的既有职责，本 change 只管**定位与登记**
- ⛔ **时序 / hop / 消息级延迟**（属 S2 · `ADR-CEP-25` 未起草）
- ⛔ **瞬态态生成 / 插件代码生成**（属 S3 · `ADR-CEP-26` 未起草）
- ⛔ **端到端仿真回环**（一条命令 + 4 件套 + `protocol_path_msgs` + user-defined 实例 ⇒ 属 **SYN-3**）
- ⛔ **ArchForge 侧协议定义 / 派生副本链**（`protocol_instances.json` 的逐字段对齐链**不动**）
- ⛔ **`cep.ssps` 之外的配置面**（`protocol_instances` / `collective_planes` 形态不动）
- ⛔ **规模上限**（SSP 条数 / 文档字节数上限**不设** ⇒ 须写明「不设上限」，`states ≤ 64` 已有 E16 兜底）

## Why

**用户承诺（metis §1 指出原 plan 用「治理语言」盖住了它）**：把「把我的协议塞进去」的成本，从

> 改**冻结文件**（`include/tlm/cep/ssps.json` 在 M1 冻结集）+ 改**编译期常量**（`kDefaultSspsPath`）+ 改 **N 处硬编码路径**

降到

> **放一个 json，零代码改动**（`configs/cep/user/<my>.json` ⇒ loader 零改动即可被消费）。

⇒ 这是 ArchForge 侧协议作者与本仓维护者**唯一能感知的收益**，而原 plan **没有任何一条 AC 断言它** —— 本 change 的 Acceptance 因此含一条**面向用户成本**的判据（见「零代码改动」条）。

**为什么现在做**：`cep.ssps` 是 **0 形态** ⇒ 用户**没有任何合法入口**放自己的 SSP；而 SYN-2 已交付「SSP → 拓扑 + 引擎」的链路前半段（`cep-topology-synthesis`，已归档）⇒ 若不先补**配置面**，SYN-2 的生成器只能喂**已登记**的 SSP，用户侧仍是死路。

**为什么这条边界清晰**：本 change 只交付**定位与登记面**（where + what），⛔ 不交付**语义**（what does it mean）⇒ 与 `ssp_interpreter` / `ADR-CEP-24` 决策 2.3（校验深度 = 形态 + 引用闭环，⛔ 不承诺语义）同侧。

## What Changes

1. **新增 `include/tlm/cep/ssp_config_surface.hh`**（header-only，per `include/tlm/cep/AGENTS.md` 铁律 1）：`cep.ssps` 字段解析（四形态）+ **10 条规则** + 合并（返回**合并后文档** + 每件的来源 provenance）+ 固定红因码族 **`SSPCFG-01..12`**（⛔ 不复用已占满的 `E1~E16`；前缀化先例 = `ssp_event_map_loader.hh` 的 `SSPENG-01..05`）。
   - **为什么不塞进 `instance_assembly_loader.hh`**：那是「实例装配」头，混入 SSP 配置面会职责膨胀，且 19 处消费者只需要「合并后文档」；
   - **为什么不塞进 `ssp_loader.hh`**：那是**纯语义** loader，塞进 realpath / symlink 判定会把文件系统依赖带进语义层。
2. **改 `include/tlm/cep/instance_assembly_loader.hh`**：`cep.ssps` 从硬编码常量改为**四形态解析**（调用上条 API）；**缺省形态**目录不可读 ⇒ 沿用 `ssps_unavailable`（**不阻断**，对齐 `protocol_instances` 缺省口径）；**显式形态**失败 ⇒ 走 `source_error`（⛔ 不得走 `ssps_unavailable` ⇒ 否则 `[IAG-09]` 会以「ssp not declared」**红因失真**）。
3. **新建 `configs/cep/std/*.json`**（初始 2 件：`mesif_ssp` / `tilelink_cap_ssp`，从旧 `include/tlm/cep/ssps.json` 拆出）+ **删除** `include/tlm/cep/ssps.json`（⛔ 不留双真源）+ **新建** `configs/cep/user/`（**允许为空** ⇒ 需 `.gitkeep` 类辅助文件 ⇒ 该后缀列入规则 8 的**显式白名单**）。
4. **迁移 19 处消费者**（口径：**零残留 grep 判据**，⛔ 不固化计数）：`include/tlm/cep/` 5 处（`ssp_interpreter.hh` / `ssp_loader.hh` / `instance_assembly_gate.hh` / `instance_assembly_loader.hh` / `AGENTS.md`）· `test/` 9 处（含 ⭐ `test/cep_adr_parser.hh` 的 `parse_registered_ssp_ids()` **必须改调 loader API**，⛔ 不得继续文本扫描）· `scripts/` 3 处（`cep_ssp_check.sh` 的 `DATA=` + D-2/D-3/A-9 · `cep_freeze_check.sh` 枚举行 · `scripts/README.md` 表行）· 其余为生成物与注释行（见零残留豁免清单）。
5. **新闸 `scripts/test/cep_ssp_layout_check.sh`**（10 条规则 × **红因签名断言** + 决定性变异 ≥2）+ **改 `cep_freeze_check.sh`**：新增 `configs/cep/std/*.json` glob + **「该 glob 匹配数 > 0」断言**（显式白名单）+ C-1b 移出声明行。
6. **改 `config_type_registration_check.sh`**：排除 `configs/cep/user/`（同 `param_rules` 先例）。
7. **改 `cep_ssp_check.sh`**：D-1 成对判据重述为「**一个 schema 覆盖一族声明件**」+ `DATA=` 改目录面 + D-2/D-3/A-9 迁到目录形态。
8. **再生成 SYN-2 产物**：`configs/cep_ssp_soc_minimal.json` + `.provenance.json`（新路径）⇒ `test_cep_ssp_gen_topology.sh` G13 绿。
9. **冻结文本同步**：4 份冻结 spec 的路径引用 + `ADR-CEP-24` 的 **V-24-14/15/17**（**append-only `## Status Update`**，⛔ 决策正文不动）+ `include/tlm/cep/AGENTS.md` 铁律 3 / 声明源清单。
10. **载体登记**：新闸注册 ctest（`test/CMakeLists.txt`）+ `scripts/README.md` 闸表 + `docs/ONBOARDING.md §5.5` 脚本表 + `configs/AGENTS.md` 子目录表 + 根 `AGENTS.md` STRUCTURE（体量 ≤ 64 KiB）+ `docs/REPO-MAP.md` 逐文件清单（⛔ 过程日志不进 AGENTS.md）。

## Acceptance

- [ ] **`cep.ssps` 四形态各有正例**：文件 / **目录** / 内联（**对象**）/ 缺省（`configs/cep/`）—— 内联**数组** ⇒ 红（`SSPCFG-03`，与 E1/E2 同源）
- [ ] **10 条规则各有 ≥1 条「按红因签名断言」的反例 fixture**（⛔ **不断言 rc≠0**；仓内纪律见 `cep_ssp_check.sh:20`）：逃逸 / symlink / 非 `std`+`user` 子目录 / 根级 `.json` / 空目录 / 跨文件 `id` 重复 / `std` 带 `source: user_defined` / `user` 缺 `source` / 0 个 SSP / **含 `.`/`..` 段的路径**
- [ ] **第 10 条（冻结逃逸封堵）**：`std/../std/a.json` realpath 在内但**字面不匹配 glob** ⇒ 按签名红 ⇒ 该件**不可能**逃出冻结展开集
- [ ] **冻结入集**：`configs/cep/std/*.json` **逐件**在 manifest `artifacts` 内；**「该 glob 匹配数 > 0」断言**生效（清空 `std/` ⇒ 必红，签名固定）；`user/*.json` **全部不在** manifest
- [ ] **`configs/cep/` 根级 `.json` 计数 == 0**（按签名红）
- [ ] **旧件彻底退场**（三条并列）：① `include/tlm/cep/ssps.json` **文件不存在**；② manifest 的 `artifacts` **无该键**；③ loader **不存在第二默认路径常量**（`kDefaultSspsPath` 之外无 fallback）
- [ ] **零残留判据**：代码域（`include/ src/ test/ scripts/ tools/ configs/ examples/`）内 `include/tlm/cep/ssps.json` 字面量**命中数 == 0**（豁免清单逐条列出且**仅含**冻结 ADR/spec 引用）
- [ ] **迁移不比现状退化**：`configs/cep/std/` 的冻结件数 **≥** 旧 `include/tlm/cep/ssps.json` 承载的 SSP 条数，且**逐件**在 manifest
- [ ] **三态语义**（逐条 fixture）：显式给目录但**目录不存在** ⇒ 红 · 显式给目录且**解析出 0 个 SSP** ⇒ 红 · **缺省形态**且默认目录不可读 ⇒ **不阻断**（`ssps_unavailable`，对齐 `protocol_instances` 缺省口径）
- [ ] **`user/` 缺失 = 合法**（0 个用户协议）；**`std/` 缺失或为空 = 红** ⇒ fresh clone **不得**全红
- [ ] **`cep.ssps` 类型非法**（数字 / 布尔 / null）⇒ `source_error`（同 `protocol_instances` 先例）
- [ ] **跨文件 `id` 重复** ⇒ 按签名红（新码族 `SSPCFG-09`，⛔ **不复用** `E2` —— `E2` 语义是「同文档内重复」）
- [ ] **红因不失真**：**显式形态**加载失败 ⇒ `source_error`（⛔ 不得走 `ssps_unavailable` ⇒ 避免 `[IAG-09]` 以「ssp not declared」归因）
- [ ] **用户面不被既有闸误伤**：`configs/cep/user/` **排除**出 `config_type_registration_check.sh` 扫描域 ⇒ 放一个畸形 user json ⇒ 类型注册闸 **rc 仍为 0**，只红本 change 的布局闸
- [ ] **规则 8 边界枚举**：`STD/` / `User/` / 大小写扩展名 / `std` 为**文件** / `std/sub/` 子目录 / 非 `.json` 文件 / `.gitkeep` 类辅助文件 ⇒ 各自**明确取值**（红 or 忽略），辅助文件走**显式白名单**
- [ ] **仓外根可用**（用户 2026-11-28 裁决）：显式给**仓外绝对路径目录** ⇒ **允许**；containment 只在该**给定根之内**生效；该根仍受 10 条规则与 `std`/`user` 布局约束；仓外文件**不在**冻结集（同 `user/`）
- [ ] **SYN-2 生成物再生成**：`configs/cep_ssp_soc_minimal.json` + `.provenance.json` 用新路径重生成 ⇒ `test_cep_ssp_gen_topology.sh` 的 **G13** 绿
- [ ] **冻结文本同步**：4 份冻结 spec 的路径引用已更新 + `ADR-CEP-24` 追加 **append-only `## Status Update`** 重锚 V-24-14/15/17（⛔ 决策正文不动）
- [ ] **schema 成对重述**：`include/tlm/cep/AGENTS.md` 铁律 3 + `:39` 声明源清单 + `cep_ssp_check.sh` D-1 ⇒ 口径 = 「**一个 schema 覆盖一族声明件**」
- [ ] **五步链**（冻结面变更）：台账 Entry（含 `- 冻结面移出 \`include/tlm/cep/ssps.json\`:<理由>` 声明行）→ 产物 commit → `--update --authorized-by "Entry #N"` → 清单**单独** commit → 无参复验 **rc=0**
- [ ] **载体登记**：`scripts/test/cep_ssp_layout_check.sh` 注册 ctest + `scripts/README.md` 闸表 + `docs/ONBOARDING.md §5.5` + `configs/AGENTS.md` 子目录表 + 根 `AGENTS.md` STRUCTURE + `docs/REPO-MAP.md`（若新增 `configs/cep/AGENTS.md` ⇒ 同步根 AGENTS.md 的 **19 份子目录清单**，`agents_md_lint.py --all` 对账）
- [ ] **零回归**（完整闸清单）：`[cep]` 全绿 + `ctest` 全绿 + `scripts/test/cep_*.sh` 全绿（含 `cep_ssp_check.sh` 的 D-2/D-3/A-9）+ `cep_freeze_check.sh` 无参 rc=0 + `cep_iag_gate_reconcile_check.sh` C1~C7 + `config_type_registration_check.sh` rc=0 + `test_cep_ssp_gen_topology.sh` G1~G14 + `openspec validate --strict` valid
- [ ] **表述纪律**：本 change 的产出物**零禁词**（⛔ 不出现「即插即用」「支持任意协议」「协议语义已验证」「时序已建」「本仓是拓扑设计真源」「生成了插件代码」）⇒ 可机判（只扫产物文件 · 排除禁令语境行）

## Capabilities

- **`cep.ssps` 四形态定位**：用户协议进 `configs/cep/user/<my>.json` ⇒ **零代码改动**即被 loader / 解释器 / 装配闸消费
- **10 条解析规则 + 固定红因码**（`SSPCFG-01..12`）：每条规则**按签名**判红（⛔ 不断言 rc≠0）⇒ 违规**可归因**
- **冻结面按目录表达**：内置 SSP 进 `std/`（**需授权**：入冻结集）· 用户协议进 `user/`（**免授权**：不在 glob）⇒ 二者的边界由**目录**直接表达，不是由约定表达
- **迁移后不退化**：`std/` 逐件入 manifest ⇒ 第三个及以后的 SSP 仍有「变更需授权」的守护（现状由 `ssps.json` 单件承担）
- **零残留可机判**：消费者迁移完整性的判据是**字面量命中数 == 0**，不是「N 处都改了」

## Impact

| 面 | 影响 |
|---|---|
| **新增文件** | `include/tlm/cep/ssp_config_surface.hh`（header-only · 诞生即**不冻结** ⇒ 冻结 glob 是显式文件路径，非 `include/tlm/cep/**`）· `configs/cep/std/*.json`（2 件）· `configs/cep/user/`（可空）· `scripts/test/cep_ssp_layout_check.sh` |
| **删除文件** | `include/tlm/cep/ssps.json`（⛔ 不留双真源 ⇒ 物理删除，不保留兼容别名）|
| **冻结面变动** | **移出 1**（`include/tlm/cep/ssps.json`）· **新增 2+**（`configs/cep/std/*.json`，逐件）· `artifact_count` 102 → 103+ · `globs` 26 → 27+ ⇒ **五步链**（Entry → 产物 → `--update --authorized-by` → 清单单独 commit → 无参复验）|
| **既有实现** | 6 个手写协议引擎 · `CohIfBundle` · `ssp_interpreter` · `ssp_loader` 的**既有判据**（E1~E16 · V-24-2 · `[IAG-09]/[IAG-10]`）**零行为变更** |
| **消费者面** | 19 处（按「含 `ssps.json` 字面量」实测口径；⛔ **不固化计数** —— 实施时以 grep 复算为准）|
| ⚠️ **红因失真风险** | 显式形态失败若走 `ssps_unavailable` ⇒ `[IAG-09]` 以「ssp not declared」归因 ⇒ 已列为 Acceptance 一条 |
| ⚠️ **用户首次放置即红** | 用户把文件放进 `std/` ⇒ 冻结漂移闸立即红（**期望行为**）⇒ 须写进用户可见文档（「内置进 `std/` 需授权，用户协议进 `user/` 免授权」）|
| ⚠️ **TOCTOU** | 装配路径臂与离线 CLI 臂**各扫一次** ⇒ 两次扫描之间目录被改 ⇒ 两臂结论可能不一致（现状读单文件时同样存在，目录形态放大窗口）⇒ 声明「**不保证扫描期间一致**」，⛔ 本 change 不引缓存 |
| **表述纪律** | ✅ 可说「SSP 声明面**可配置**（四形态 + 10 条规则 + 目录化冻结边界）」；⛔ 不得说「协议语义已验证 / 时序已建 / 支持任意协议 / 即插即用 / 本仓是拓扑设计真源 / 生成了插件代码」；⛔ 不得把本 change 读成「已闭合仿真回环」（= SYN-3）|

## metis 结论

> **metis 1 轮**（2026-11-28 · planner 固定审查者）· 输入 = objective §4.3 + 裁决 `SYN-D1`（v2）+ 本仓实测事实。
> ⚠️ metis 输出是**材料**不是判据；下表的「处置」= **本 change 的实际落地位置**（验收口径见 `## Acceptance`）。

| # | metis 分类 | 处置 | 落点 |
|:--:|---|---|---|
| 1 | P0 · 9 条规则无红因码（最像 slop 的一处）| ✅ 采纳 | 新码族 `SSPCFG-01..12` + Acceptance「按签名红」条 |
| 2 | P0 · 「四形态」含不可能为正的「内联数组」| ✅ 采纳（改为红）| Acceptance 第 1 条 + `SSPCFG-03` |
| 3 | P0 · 每文件形状未定义 | ✅ 采纳（**完整文档** per file ⇒ 零 schema 变更）| What Changes 3 + 架构依据（metis 的理由更硬：冻结 schema `required:[schema,ssps]` + `ssp_event_map_loader` 只吃同形）|
| 4 | P0 · 规则 7 判定单元（文件 vs 条目）| ✅ 采纳（**条目级**）| 架构依据（`source` 是条目字段，E15 兜底）|
| 5 | P0 · 「空目录 ⇒ 红」适用范围混了两种语义 | ✅ 采纳（三态裁定）| Acceptance 三态条 |
| 6 | P0 · `user/` 缺失是否合法 | ✅ 采纳（合法 · `std/` 缺失或空 = 红）| Acceptance「fresh clone 不得全红」条 |
| 7 | P0 · 规则 2+5 组合洞（冻结逃逸）| ✅ 采纳 ⇒ 补**第 10 条** | Acceptance 第 3 条 |
| 8 | P0 · 消费者迁移不可判（计数）| ✅ 采纳（改零残留判据）| Acceptance 零残留条 |
| 9 | P0 · 空 glob 断言作用域未限定 | ✅ 采纳（显式白名单）| Acceptance 冻结入集条 + What Changes 5 |
| 10 | P0 · 规则 2 两侧都 realpath 才不假红 | ✅ 采纳（写入实现约束）| 范围（技术约束段）|
| 11 | P1 · 冻结文本同步缺失（5 文件 + ADR 三条永久不可满足）| ✅ 采纳（独立 AC + 任务）| What Changes 9 + Acceptance 冻结文本同步条 |
| 12 | P1 · schema 成对在多文件形态下需重述 | ✅ 采纳 | What Changes 7 + 9 |
| 13 | P1 · SYN-2 生成物再生成（G13）| ✅ 采纳 | What Changes 8 + Acceptance 条 |
| 14 | P1 · `user/` 不污染既有闸 | ✅ 采纳 | What Changes 6 + Acceptance 条 |
| 15 | P1 · 迁移不比现状退化的**比较**判据 | ✅ 采纳 | Acceptance 退化条 |
| 16 | P2 · 新闸载体登记 | ✅ 采纳 | Acceptance 载体登记条 |
| 17 | P2 · 规则 8 边界枚举 + 辅助文件白名单 | ✅ 采纳 | Acceptance 规则 8 条 + What Changes 3 |
| 18 | P2 · 规模与并发口径 | ✅ 部分采纳（**不设规模上限**并写明 · TOCTOU 声明「不保证扫描期间一致」· ⛔ 不引缓存）| 范围 Out of Scope + Impact TOCTOU 行 |
| 19 | P2 · 表述红线 | ✅ 采纳 | Acceptance 表述纪律条 + Impact 表述纪律行 |
| 20 | P2 · objective 数字回填（16 处 ⇒ 零残留口径）| ✅ 采纳（回填 objective §4.3）| 本 change 落盘后回填 |
| 21 | §1 · 隐藏意图（零代码改动未被任何 AC 断言）| ✅ 采纳（写成 Why 核心 + Acceptance「零代码改动」判据）| Why + Capabilities |
| 22 | §1 · 仓外绝对路径从未被裁 | ✅ 已由用户裁决（2026-11-28）：**允许显式仓外根**，containment 只在给定根内 | Acceptance 仓外根条 |
| 23 | §1 · 「user/ 不在 glob」只答了一半（user 内容不得让既有闸红）| ✅ 采纳（同 #14）| What Changes 6 |
