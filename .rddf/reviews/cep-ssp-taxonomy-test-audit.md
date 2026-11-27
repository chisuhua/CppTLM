# SSP 审计报告：**协议种类类型完整性** · **单元测试完备性** · **典型协议端到端覆盖**

> **审计日**：2026-11-27 · **角色**：architect（只读审计 · 复现程序在 `/tmp/opencode`，**未改仓**）
> **触发**：用户要求「审查 ssp 定义的协议种类类型是否完整、是否都有完备的单元测试、是否有对各种典型协议的端到端测试」
> **对象**：`include/tlm/cep/ssp*.hh` · `include/tlm/cep/ssps.json` · `include/tlm/cep/ssp.schema.json` · `test/test_cep_ssp*.cc` · `scripts/test/cep_ssp*.sh` · `scripts/test/cep_experiment_run.sh --ssp`

---

## 结论速览

| 审计项 | 结论 |
|---|---|
| **协议种类类型是否完整** | ❌ **不完整**。声明面的体裁只覆盖「**单状态机 + 事件式转移表**」一类：6 族协议里 **3 族形状不可表达**（DCoH 三视图 / SHARP 聚合 / UALink INC 证书式）；**现状实际只覆盖 2/6 族**（`ssps.json` 只有 MESIF + TileLink）；协议级还缺 3 个字段/语义（见 ①）|
| **单元测试是否完备** | ⚠️ **形态覆盖尚可、判别力有 4 处缺口**。已覆盖 loader E1~E14 + 掩码两形态 + 解释器 + 洞命中 + C1~C10 + 档 0 emit；但**掩码位宽 ≥ 9 态 / 私有事件正例 / 多目标 perm 口径 / `states` 上界** 四处**零覆盖** —— 其中第一处**掩盖了一个真缺陷**（见 ③ D-1）|
| **典型协议端到端** | ❌ **仅 1/6 族有 E2E**。`cep_experiment_run.sh --ssp` **只跑 `mesif_ssp`**（内置协议）⇒ 掩码协议 `tilelink_cap_ssp` **无 E2E**；其余 4 族**无 SSP 声明 ⇒ 零覆盖**；⭐ **「用户自定义协议」这条路径在 E2E 层零覆盖**（无任何 user-defined 实例跑过 4 件套）|

---

## ① 协议种类类型完整性

### ①.1 体裁层：6 族协议 vs 声明面可表达性

| 协议族 | 形态（实测）| 声明面可表达？| 证据 |
|---|---|:--:|---|
| MESIF | 5 态 × 6 事件（单目标 + `0xFF` 洞）| ✅ | `mesif_state_spec.hh`（`kStateCount=5` / `kEventCount=6`）；`ssps.json` 的 `mesif_ssp` |
| TileLink | 3 态 × 4 事件（**掩码格** `Transition{kind,target_mask,…}`）| ✅（**批② 扩格后**）| `tilelink_state_spec.hh:131-139`；`ssps.json` 的 `tilelink_cap_ssp` |
| CXL-2.0 | 4 态 × **17** 事件（14 local + 3 remote）= 68 格 | ⚠️ 结构可表达但**无声明**；且 17 事件中约 **8-9 个无干净核心锚** ⇒ 每个私有事件须 `architect_approval` | `cxl_state_spec.hh:113-118`；CP-Q-1a §5 |
| CXL-DCoH | **3 个独立状态集**（DevCache 4 / DcohView 3 / HomeDir 3）| ❌ **形状不可表达**（声明面是**单** `states` + **单** `transition` 矩阵）| `cxl_dcoh_state_spec.hh:81-83` |
| NVLink-SHARP | **多个状态集**（Epoch 2 / VcReservation 1 / …）| ❌ 同上 | `nvlink_sharp_state_spec.hh:260,371` |
| UALink INC | **证书 / 义务式**（`kIncOpCount=4` / `kObligationCount=11` / `kPendingCount=7` / `kCertificateCount=4`）| ❌ 非转移表体裁 | `ualink_inc_state_spec.hh:110,177,306,589` |

⇒ 与既有登记一致：CP-Q-1a §5 已记「结构上只覆盖 3/6（事件式转移表类）」且「**格级**干净覆盖只有 2/6（MESIF + CXL），TileLink 需掩码格扩展」⇒ 批②补了掩码 ⇒ **体裁 3/6、格级 3/6**。
⇒ ⚠️ **现状比该上限更低**：`ssps.json` 实际只有 **2 个** SSP（MESIF + TileLink）⇒ **CXL-2.0 的 SSP 声明根本没建** ⇒ **实际覆盖 2/6**。

### ①.2 协议级字段层：3 个缺口

| # | 缺口 | 后果 | 证据 |
|:--:|---|---|---|
| **G-1** | 声明面**无「协议族 / 类型」标记**（SSP 条目只有 `id`）| 声明面**不能自证**「我只配 `family = user-defined`」⇒ 「协议 ↔ 实例」的绑定只靠 `protocol_version = user:<id>` 单向查表（`[IAG-09]`）⇒ **反向**（声明面声明的族 vs 实例声明的族）无交叉校验 | `ssp.schema.json` 的 `ssp` 必含 9 键（无族字段）· `instance_assembly_gate.hh:228-240` |
| **G-2** | 声明面**无 `basis.ref` / `basis.note`**（批① D-3 显式收窄）| 用户协议的**来源无处登记** ⇒ 决策 4 的「显式声明用户自定义」在声明面**无载体**（⇒ 本次裁决 `.rddf/reviews/cep-refkind-userdefined-ruling.md` ③/A3 处理）| 批① design D-3 · `ADR-CEP-24:119` |
| **G-3** | 声明面**无 `states` 数上界** | 掩码位宽语义**无界**（loader 仅在 `ns < 64` 时校验 ⇒ `ns ≥ 64` 静默放行）⇒ 与运行期实现脱节（见 ③ D-1）| `ssp_loader.hh:181-186` |

### ①.3 契约面命名 vs 语义（**G-4**）

`target_mask` 的字面语义 = 「目标状态**集合**的位掩码」（`ssp.schema.json` 的 description）⇒ 但运行期取「**声明顺序首个命中位**」且「⛔ **不承诺集合语义**」（`ssp_interpreter.hh:64-65`）⇒ **声明面承诺集合、运行期给单值** ⇒ 同一字段在两层的语义**不一致** ⇒ 契约面命名撒谎（⛔ 非 bug，是契约面的措辞债）。

---

## ② 单元测试完备性

### ②.1 已有覆盖（6 个载体）

| 载体 | 覆盖内容 |
|---|---|
| `test/test_cep_ssp_declaration.cc` | loader 正控 · **V-24-2 killer**（MESIF 与 `kTable` 逐格双向）· V-24-2 反向（改一格必不等）· 14 锚封闭 + flow 映射的诚实边界 · loader fail-closed **E1..E12 抽样正向** |
| `test/test_cep_ssp_runtime.cc` | 掩码形态合法 · **E14** 五条非法形态 · **V-24-2 两形态逐位相等** + 反向改一位必红 · 解释器状态迁移 + perm 投影 · 洞命中 ⇒ 违例计数 + 不可判 |
| `test/test_cep_ssp_contract.cc` | C1 / C2 / C3 / C9 = PASS · C4~C8 / C10 = **SKIP**（Stub / 组合器侧）|
| `test/test_cep_ssp_experiment_emit.cc` | 档 0 emit + 4 件套输入（`CEP_EXP_DIR` 设定时）|
| `scripts/test/cep_ssp_check.sh` | A-2 / A-4~A-6 / A-9 / A-11 / A-12 · D-1（成对存在）/ D-2 / D-3 |
| `scripts/test/cep_ssp_runtime_check.sh` | A-1（4 件套齐备）/ A-2（档位声明）/ A-3（禁冒充满档）/ **A-4 反向洞命中 fixture** / A-5（H9 绑定）/ A-6（C1~C10 可 grep）|

### ②.2 四处**判别力缺口**（零覆盖 ⇒ 掩盖缺陷）

| # | 缺口 | 判别力后果 | 证据 |
|:--:|---|---|---|
| **G-5** | **掩码位宽 ≥ 9 态零覆盖** | 唯一的掩码协议是 **3 态**（`tilelink_cap_ssp`）⇒ 位宽 3 ⇒ **8 位边界从未被测** ⇒ 直接掩盖了 ③ **D-1** | `ssps.json` 的 `tilelink_cap_ssp`（3 态）· `test_cep_ssp_runtime.cc` 掩码用例 |
| **G-6** | **私有事件（用户路径）只有红例、无正例** | loader 侧只测了「缺 `architect_approval` ⇒ E7 红」；**没有**一条「合法私有事件（`anchor` 空 + `flow` ∈ 10 流 + `architect_approval` 非空）能加载」的正例 ⇒ 用户路径**未证明可用** | `test_cep_ssp_declaration.cc` 的 E 码抽样 · `ssp_loader.hh:138-145` |
| **G-7** | **掩码多目标的 `perm` 投影口径未固定** | 掩码命中首个位 ⇒ `perm` 取该态的投影 ⇒ **换声明顺序即换 perm** ⇒ 无测试固定该口径 ⇒ 语义随数据漂移 | `ssp_interpreter.hh:134-144`（掩码分支定位目标）+ `:166-172`（**公共路径上的 perm 投影对掩码命中同样发生** ⇒ 真问题是「首中位随声明顺序漂移」，不是「掩码不投影 perm」）|
| **G-8** | **`states` 数上界零校验** | loader 仅 `ns < 64` 时校验位宽 ⇒ `ns ≥ 64` **静默放行** ⇒ 掩码语义在 ns > 64 时**无定义**（且与实现脱节）| `ssp_loader.hh:181-186` |

### ②.3 三个**新登记**缺口（oracle 2026-11-27 补）

| # | 缺口 | 后果 | 证据 |
|:--:|---|---|---|
| **G-9** | ⭐ **掩码位序 ↔ `states` 声明顺序强耦合**，而**单目标格按名寻址 = 序无关** ⇒ 两种形态的**重排敏感性不同** | 无手写孪生的**用户 SSP** 重排 `states` ⇒ **全部掩码格静默重映射**（语义漂移）⇒ **零闸可检**（V-24-2 只守护 2 个内置 SSP 的对照）⇒ 与 §8 **F3**（迁移）同源 | `ssp_interpreter.hh:137-144`（按位遍历）vs `:131-132`（按名）· `cep_freeze_check.sh:69-70`（V-24-2 的覆盖面自证）|
| **G-10** | `basis_kind`（**证据强度**轴 · 4 值）与 `RefKind`（**来源类型**轴 · 3(+1) 值）的**正交关系未文档化** | 两轴混读的风险（把「primary」当来源类型）⇒ 需在 spec 文本点明 | `ssp.schema.json` 的 `basis_kind_row`（`primary`/`structural`/`analogical`/`derived`）vs `source_registry.hh:28-32` |
| **G-11** | 解释器「**入参须已过 loader**」这一**前置条件未声明** | 解释器接受**任意 JSON**（emit 测试直接调用、**不经 loader**）⇒ 未经校验的声明可直达解释器 ⇒ 需在头注释显式声明该前置 | `ssp_interpreter.hh`（无此前置声明）· `test_cep_ssp_experiment_emit.cc`（直接构造 doc 调用）|

### ②.4 一处**诚实性缺口**

`architect_approval` 只校验**非空字符串**（`ssp_loader.hh:143-145`）⇒ 「architect **批准**」不可机器核（指针可指向不存在的批准记录）⇒ CP-Q-1a 裁定的「私有事件须 **architect 批准**」目前是**自陈**。⚠️ 这与决策 4 同型（自陈 vs 机器核）⇒ 建议在同一批登记为**已知限制**（⛔ 不建议现在加机器核：批准记录载体尚不存在）。

---

## ③ 端到端覆盖

| 协议 | SSP 声明 | 单元测试 | **E2E（4 件套）** |
|---|:--:|:--:|:--:|
| MESIF | ✅ `mesif_ssp` | ✅（V-24-2 逐格 + 反向）| ✅ **唯一有 E2E 的** |
| TileLink | ✅ `tilelink_cap_ssp`（掩码）| ✅（两形态逐位 + 反向）| ❌ **无 E2E** |
| CXL-2.0 | ❌ 无声明 | ❌ | ❌ |
| CXL-DCoH | ❌ 无声明（且形状不可表达）| ❌ | ❌ |
| NVLink-SHARP | ❌ 无声明（且形状不可表达）| ❌ | ❌ |
| UALink INC | ❌ 无声明（且体裁不同）| ❌ | ❌ |

⇒ **E2E 覆盖 = 1/6 族**（MESIF）。依据：`cep_experiment_run.sh --ssp` 的 SSP 段跑的是 `CEP_EXP_ID="ssp" "$BIN" "[cep][ssp][emit]"` ⇒ 该测试**内部硬编码** `mesif_ssp`（`test_cep_ssp_experiment_emit.cc:80,92,109,126`）⇒ **掩码协议没有 E2E 路径**。
⇒ ⭐ **「用户自定义协议」在 E2E 层零覆盖**：现有 4 件套产出的是**内置**协议 id；**没有任何 user-defined 实例**跑过 4 件套 ⇒ 「用户协议可产出 4 件套」这一 AC-2 的**证据只在内置协议上取得** ⇒ ⛔ **表述纪律**：AC-2 PASS **不等于**「用户自定义协议的 4 件套已端到端跑通」。
⇒ ⚠️ **更硬的一条（实测）**：`include/tlm/cep/protocol_instances.json` 的 **8 个实例**里 `family` 分布 = `{industrial: 7, academic: 1}` ⇒ **user-defined 实例 = 0**；`protocol_version` 全为版本锁形态（`mesif-1.0` / `cxl-2.0` / `tilelink-c-1.7.1` …）⇒ **无任何 `user:<ssp-id>` 形态** ⇒ ⛔ **批② 的 `[IAG-09]` 第 ⑦ 维（SSP 绑定）在真实数据上从未触发过**，只在单测 fixture 里出现过 ⇒ 「用户协议可装配」同样只有**夹具级**证据。

---

## ④ 本次审计发现的**缺陷清单**（须登记 · 按优先级）

### 🔴 D-1（P0 · **真缺陷 · 已复现**）：解释器掩码 **8 位截断**，与声明面/loader 的 64 位能力脱节

- **根因**：`ssp_interpreter.hh:135` 用 `std::uint8_t` 接收 `target_mask` ⇒ 只保留低 8 位；`:138` 的 `const std::uint8_t bit = static_cast<std::uint8_t>(1u << k);` ⇒ `k ≥ 8` 时 `bit = 0` ⇒ 即便 mask 保留全位也**永远命中不到 `states[8..]`**。
- **对照**：loader 用 `unsigned long long` 且位宽上限 = `states 数`（`ssp_loader.hh:171-186`）⇒ **允许到 64 位**；`ssp.schema.json` 的 description 也写「位宽上限 = states 数」⇒ **声明面承诺 > 8 位、运行期只支持 8 位**。
- **复现**（诊断程序 `/tmp/opencode/mask_width_probe.cc`，读仓编译，**未改仓**）：

```
[3 态 / mask=0b100       ] loader ok=1 | 解释 target='S2'  violation=0 judgeable=1
[9 态 / mask=0b1_00000000] loader ok=1 | 解释 target=''    violation=1 judgeable=0   ← 合法声明被误判为「洞命中」
```

- **后果**：states ≥ 9 的协议，其**合法**掩码格在运行期被当作**洞命中** ⇒ 违例计数 + 实验判「不可判」⇒ 表现为「语义问题」，实为**位宽截断**。
- **修法**（builder 域 · oracle 补 3 点）：
  ① 解释器掩码改 `std::uint64_t` + `1ULL << k`，`SspInterpretation::masks` 同步改宽（`res.masks` **全仓零消费者** ⇒ 改宽零连带；`test_cep_ssp_experiment_emit.cc:130` 写进产物的 `ssp_target_mask` 随之变宽 ⇒ 档 0 证据层同步可信）；
  ② ⭐ **防御性钳位**（oracle 指出原修法的漏洞）：`interpret_ssp` **不经 loader** ⇒ 须在循环内钳位 `k < min(states.size(), 64)` ⇒ 否则 `states.size() > 64` 时 `1ULL << k`（k ≥ 64）= **UB**；
  ③ loader 侧显式「**拒 `ns > 64`**」⇒ 现行 `if (ns < 64)` 守卫**碰巧**覆盖 `ns == 64`（64 位掩码无需上限）但**放行 `ns > 64`** ⇒ 声明面仍可声明**无定义**的掩码；
  ④ ⭐ `test_cep_source_registry.cc:157-167` 的 `kind_name` **同批补 `UserDefined` case**（现 `switch` 无 `default` ⇒ 返回 `""` ⇒ fail-closed 成立但**报错信息误导**）；
  ⑤ **并补 `states ≥ 9` 的边界单测（G-5）** ⇒ 判别力见证：修前红、修后绿。
- ⚠️ 附带：`states` 数上界（G-8）= 上面的 ③；G-11（解释器前置条件声明）**并入本批**。

### 🟡 D-2（P1 · 契约面措辞）：`target_mask` 命名承诺集合、运行期给单值（①.3 G-4）

### 🟡 D-3（P1 · 诚实性）：`architect_approval` 只校验非空 ⇒ 「architect 批准」不可机器核（②.3）

### 🟢 D-4（P2 · 形状）：声明面无协议族标记（G-1）⇒ 声明↔实例无交叉校验

### 🟢 D-5（P2 · 形状）：多状态机 / 证书式体裁不可表达（①.1）⇒ 与 §8 **F3**（6 份手写 spec 迁移）同源 ⇒ 应在 F3 裁决里一并处理，⛔ 不在本批

### 🟢 D-6（P1 · 测试）：G-5 ~ G-8 四处判别力缺口 ⇒ 与 D-1 同批补

### 🟡 D-7（P1 · **口径不一致**）：ADR 决策 2.3 承诺 loader 保「**引用闭环**（含 `Basis.ref` id）」，但 SSP loader **无 `ref` 字段、无任何 ref 校验** ⇒ 该承诺在 **SSP 面无载体**

- 事实：`ADR-CEP-24:101`（决策 2.3）逐字把 loader 的校验深度写成「形态 + **引用闭环**（状态 / 事件 / **`Basis.ref` id** / perm 值 / flow 引用均在允许集内）」；而 `ssp.schema.json:71` 的 `additionalProperties: false` + 批① D-3 ⇒ **SSP 面连 `ref` 字段都不存在** ⇒ `ssp_loader.hh` 的 E1~E14 **无一校验 ref**。
- ⇒ 与 D-3（批① design 的口径收窄）**方向一致**（都认为 ref 不进 SSP 面），但**与 ADR 正文 2.3 的字面承诺不一致** ⇒ 须在决策 4 的 ADR SU（A7）里**一并对齐该句**（⛔ 不改正文 ⇒ 以 SU 声明「SSP 面的『引用闭环』= 状态 / 事件 / perm / flow 四项，⛔ 不含 `Basis.ref`」）。
- ⇒ 与本次裁决的关系：**同一处 SU** 可同时承接「决策 4 落点 + V-24-7 重锚 + 决策 2.3 的 SSP 面口径澄清」⇒ A7 的 SU 规模为 3 项。

---

## ⑤ 建议的**批次切分**（⛔ 不在本次实施）

| 批 | 内容 | 理由 |
|---|---|---|
| **B1（建议先做）** | **D-1 修复（含 oracle 补的 ①~⑤ 五点：改宽 + **防御性钳位** + loader 拒 `ns > 64` + `kind_name` 补 case + G-5 边界单测）+ G-8 + G-11** | 唯一**真缺陷**（合法声明被误判）· 零冻结面 · 纯代码 + 测试 ⇒ 可独立闭环 |
| **B2** | **决策 4 路径 A**（`.rddf/reviews/cep-refkind-userdefined-ruling.md`）| 一次五步链（schema 1 + spec 2 + ADR 1 ⇒ **hash 变更 4** · `artifact_count` 102 不变）· 含 CP-W-1 三项 · 含 **B2 前置**：4 份实例面数据件的 membership **独立裁决先落地**（消除 A5 的或然依赖，见 `.rddf/reviews/cep-instance-plane-freeze-membership-ruling.md`）· 含**具名任务**「实例面 `family` × 声明面 `source` 一致性 ⇒ 装配闸（扩 `[IAG-09]` 或新 `[IAG-10]`）」+「ADR SU 追加 D-7 的决策 2.3 口径澄清」|
| **B3** | **G-6 私有事件正例 + G-7 多目标 perm 口径固定 + D-2 措辞 + D-3 已知限制登记** | 测试与措辞，无新能力 |
| **B4** | **E2E 扩面**：掩码协议 E2E（`tilelink_cap_ssp`）+ **一个 user-defined 实例**的 4 件套（⇒ 兑现 AC-2 在用户路径上的证据）| 价值高但需装配面配合（`family = user-defined` + `protocol_version = user:<id>` 的实例声明）|
| **B5** | D-4 / D-5（协议族标记 / 多体裁）+ **G-9**（掩码位序耦合）⇒ 与 §8 **F3** 合并 | 体裁级，量大 |

**关联**：`ADR-CEP-24`（决策 2 / 2.3 / 4 / 6.1 / 6.2 · V-24-2 / V-24-7）· **oracle 审稿记录 = `.rddf/reviews/cep-ssp-taxonomy-test-audit-oracle.md`**（2026-11-27 · 判定 `APPROVE` · 4 处执行前必改 + 3 个新缺口已全部处置）· `.rddf/reviews/cep-CP-Q-1a-adjudication.md`（事件词表 + 私有事件事实）· `.rddf/reviews/cep-CP-Q-1b-adjudication.md`（键子集 / family / protocol_version）· `.rddf/reviews/cep-ssp-batch2-verify.md`（批② 验收 · AC-2 的证据边界）· `.rddf/reviews/cep-refkind-userdefined-ruling.md`（决策 4 落点）· 台账 Entry #560 / #561
