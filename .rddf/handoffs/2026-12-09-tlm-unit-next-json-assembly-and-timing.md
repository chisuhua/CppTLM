# Session Handoff: TlmUnit 下一程 —— 载体登记 → json-assembly（C，主线）→ 时间层（B，architect 设计）

> **本文件 = 下一会话的开场提示词**（可原样贴）。生成：2026-12-09，**经 metis 审查；critic 因模型不可用未执行、改用内置自检替代**（结论见 §2，务必先读）。
> 覆盖三件事：① A 阶段（判据回填 + 口径裁定）已收口，需 planner 补登记 3 个后续载体；② **C = `cpptlm-tlm-unit-json-assembly`**（主线，大 change，前置已解锁）；③ **B = V-6/V-7 时间层**（architect 出实现设计 + golden 观测口径）。

## 状态块（先读，防照抄过期）

- **A 阶段（architect 侧）已收口**：判据回填 + 8 项口径裁定已落盘并 commit。
  - `e16c9d75` 批 1：35 条判据已勾 + 三类未勾登记 + 计数失真登记 + 真源 15 §7 纠错。
  - `161e2c9e` 批 2：8 项五元组 SU（V-3b 零回声分情形 / V-14 双层判定 / V-10 拆分 / X.15 V-4/V-5/V-6 历史 PASS）+ ADR-X.22 PPR-18 方向裁定（①改实现）+ doc17 §6 收录 P-6.2a/b。
  - ⚠️ **`161e2c9e` 的复审 critic 因模型不可用未执行** ⇒ 已用内置自检清单替代（BLOCKER 1/2 闭合 + SHOULD_FIX 全修已复核，`[poc_ledger]` fails=0、5 源未勾差集全空 13/1/2/3/4、文档闸绿）。**这不是「已过 critic」的证据**，仅记录降级事实。
- **两个 commit 未 push**（`main...origin/main [ahead 2]`）⇒ 需用户确认后再 push。
- **`openspec list` = No active changes**（0 active）。
- **A 收口后即转下一步**：objective §5 row 3c（architect 侧回填）现为 🟢 可执行 ⇒ **planner 应把其「状态列」改 ✅ 已交付 + 补 §11 台账**（见 §3）。

## 0 · 贴给下个会话的开场白（可直接复制）

```
推进 CppTLM TlmUnit 后续。第一件事：读 .rddf/handoffs/2026-12-09-tlm-unit-next-json-assembly-and-timing.md（本文件，含 metis→critic 结论 §2）。
开工硬前置（本 agent 不自改，需用户先做）：
  - 用户把 .rddf/state/role.json 的 current_role 切到 planner（现值 = builder）。
  - git log --oneline -3 自证含 e16c9d75 + 161e2c9e（否则 §状态块 的 SU/裁定不在树里，C 会悬空）。
  - 先跑 §7 的 build + 基线 5 tag，任一 tag failures>0 即停下报告（⛔ 不得照抄本文件旧数字当基线）。
第 1 步（planner）：登记 3 个后续载体，产物集合见 §3（⛔ 不改 ADR 正文 / 不勾 checkbox / 不写 SU）。
第 2 步（builder）：C = cpptlm-tlm-unit-json-assembly，走 rdd-builder P0→P1→P2→verifier→archive（§4）。
第 3 步（architect）：B = V-6/V-7 时间层，先出实现设计 + golden 观测口径，再交 builder（§5）。
切记：git push 需用户确认；git commit 单独成段（git add 与 commit 分两次调用，⛔ 不合段）；计数用「failures==0」判定，⛔ 不写死数字。
```

## 1 · 上会话交付 + 当前基线

- 交付：`e16c9d75` + `161e2c9e`（均未 push）。
- **基线判据 = 「5 条 tag 命令 failures==0」**，⛔ 不写死断言数：
  - `[tlm_unit]` / `[tlm_unit][poc]` / `[poc_ledger]` / `[simmodule][exposed]` / `[tlm_unit][packet-plane]` 全部 `failures: 0`。
  - ⚠️ **断言数/用例数与任何文档记载不同不构成失败**（已知 `[poc_ledger]` 审计 §10 记 168/6、本会话现取 170/6，因 doc17 §6 收录 a/b 而 +2）⇒ **仅 failures>0 判回归**。
- 活跃 change：0（`openspec list` 空）。⚠️ M5 `cpptlm-tlm-unit-payload-type-validation` **已归档 2026-12-08**（`openspec/changes/archive/2026-12-08-…`），但 objective §5 row 6 仍误标「🟢 已立项」⇒ planner 同批修正（见 §3）。
- 相关真源：`docs/adr/ADR-X.20/X.21/X.22/X.23`、`docs/architecture/15/16/17-tlm-unit-*`、交付审计 `.rddf/reviews/tlm-unit-decision-alignment-audit.md`（63 条判据对照表 + §8 backlog + §9 机检 + §10 取证基线）。

## 2 · metis → critic 审查结论（务必先读）

### 2.1 metis（gap / 歧义 / slop / 缺失验收标准 / 边界）

元审查结论（20 条，本条 handoff 已逐条落实，摘其承重要点）：
- **「登记 ≠ 立项」必须拆清**：3 个载体的「登记」产物集合未定义 ⇒ 本版 §3 已枚举为 6 件可判定产物，并写明 ⛔ planner 不改 ADR 正文。
- **A-13 钉死锁是 B/P2 的隐形地雷**：`test/test_tlm_unit_kernel.cc:811-826` 用基线 `3735f9f` 把 `include/core/event_queue.hh` 与 `include/tlm/pcie/pcie_endpoint_ip.hh` 锁为 must-not-change。**B 动 event_queue.hh、P2 动 pcie_endpoint_ip.hh 都会撞它** ⇒ 本版新增 §4.0，要求同批改清单、记 provenance、⛔ 不得以删断言收场。
- **C 与 P2 顺序 + AC-12 修改人未指派**：AC-12（V22-20）的 5 路径**含 `pcie_endpoint_ip.hh`**，与 P2 解冻冲突 ⇒ 本版钉死 **C 先于 P2**；P2 落地时须更新所有引用该路径的载体（test 侧 builder 改，ADR 侧 architect 追加 SU，归档后 main spec 走 delta）。
- **计数写死自相矛盾**：本文件旧稿写死 170/6、审计 §10 写 168/6 ⇒ 本版 §1 改为「failures==0」可判规则。
- **AC 条数与判据数混用**：AC=14 条、判据=V22-1~V22-23（23 条），⛔ 不等价 ⇒ 本版 §4.2 首行声明，并要求 planner 修 objective row 4。
- **B 不是新决策**：`ADR-X.20` D5 已裁决比较器键 `(fire_time, phase_rank, stable_id, intra_id, seq)` + 同 key 双事件 fail-loud ⇒ B = **实现既有决策 + 定义 golden 观测口径**，不是「决策变更」。
- **B 与 F-14 的合并是架构裁定**：跨 `ADR-X.23` D7② 与 `ADR-X.20` P4 两个判据面 ⇒ 裁定权上收 **architect**，planner 只登记结果。

### 2.2 critic（架构 / 契约一致性）—— ⚠️ 未执行（模型不可用），已用内置自检替代

`commandcode/minimax/minimax-m4` 连续两次 `Model unavailable`（batch-2 复审 + 本 handoff）⇒ 按「审查调用失败不重试」走降级。**内置自检结论**（arch 档判据 + 3 focus）：
- **focus 1（PPR-18 / V-14 / V-10 忠实性）**：✓ §3.2 三条均忠实转述 oracle 已裁方向 —— P1 未引入「首环够用」（那是 ② 的理由）；V-14 保持双层、V-10 保持拆分（未说成已闭环）。
- **focus 2（A-13 / C 先于 P2 / AC-12 5 路径）**：✓ 已核验 A-13 实锁 **6 路径**（含 `event_queue.hh` + `pcie_endpoint_ip.hh`，基线 `3735f9f`）、AC-12 的 5 路径权威源 = `ADR-X.22:236`（**含** `pcie_endpoint_ip.hh`）⇒ C 与 P2 冲突、C 先于 P2 成立。
- **focus 3（不诱导越界）**：⚠️ 自检抓到**一处**自身越界（§4.4 原文让 builder「移除 V22-20 路径」—— V22-20 属 ADR 不可变正文）⇒ **已修**为「builder 改 test（A-13 + cep seam）+ architect 追加 SU + 归档后走 delta」。
- ⛔ **本节不是「已过 critic」**，只是「metis 已跑 + 内置自检取代不可用的 critic」；下一会话若要强契约审，可在 critic 模型恢复后补一轮。

## 3 · planner：登记 3 个后续载体（A 收口的跨角色收尾，开工第一件事）

> 三者都是 architect 在 SU 里写死的 `owner=`，但**载体尚未立项** ⇒ 由 planner 登记（architect 不创建 change）。
> ⛔ **planner 本轮不改 ADR 正文、不勾判据 checkbox、不写 `## Status Update`** —— `owner=` 指向的判据面属 architect 不可变面，planner 只产出「登记产物」。
> planner 写集（机读）：`.rddf/roadmap` + `.rddf/roadmap.md` + `.rddf/improvements` + `.rddf/improvement-suggestions.md` + `.rddf/improvement-approved.md` + `.rddf/state/.planner-*` + `openspec/changes/*/proposal.md`。

### 3.1 「登记」= 下列 6 件可判定产物（缺一即未完成）

1. `.rddf/improvements/cpptlm-tlm-unit-ppr18-two-bucket-cycle-report.md`（**5 段** improvement 草稿）。
2. `.rddf/improvements/cpptlm-tlm-unit-d7-unfreeze-pcie-endpoint-ip.md`（**5 段** improvement 草稿）。
3. `.rddf/improvements/cpptlm-tlm-module-legacy-cleanup.md` **追加** V-14 关闭条件段（⛔ 不新建重复议题）。
4. `.rddf/improvement-suggestions.md` 追加 3 行（含指向 ①②③ 的链接）。
5. objective §5 表（`obj-tlm-unit-assembly.md §5`）：row **3c 状态列**改 ✅ 已交付（前置列不动）、row **6（M5）** 改 ✅ 已归档（2026-12-08）、row **4** 的「23 条 AC」改「14 条 AC（对 23 条判据）」；**§11 追加台账 1 行**。
6. `.rddf/state/.planner-handoff.json` 重算（`proposals_ready` / `awaiting_builder`；现值仍指 2026-12-08 的 json-assembly，但 `openspec/changes/` 里无该目录）；`openspec list` 仍为 0（⛔ 本轮不建 change 目录）。

### 3.2 三个载体的内容要点（improvement 草稿正文用）

| # | 载体 | 来源（owner 原文） | 内容要点 |
|---|---|---|---|
| P1 | **PPR-18 实现 change**（两桶环报出） | `ADR-X.22` SU 2026-12-09 `criterion=PPR-18` 的 `owner=` | 改 `src/core/module_factory.cc` 的 `for (auto* bucket : {&req_edges, &resp_edges})`（文本锚，当前约 `:2065`）：**固定 Request、Response 顺序各取至多一个 witness，两桶都检查后统一返回**。报出串 = `TlmUnit 装配期检测到环（Request）: RqA -> RqB -> RqA`，⛔ **勿带 `[ModuleFactory]` 前缀**（`fail_hard` 文本锚 `std::fprintf(stderr, "[ModuleFactory] %s\n"`，当前 `:749`，**已自加**）。**同批改写** `test/test_tlm_unit_directional_cycle.cc` 的 `DC-B9`（文本锚 `REQUIRE(r.stderr_text.find("RsC") == std::string::npos)`，当前 `:303-304`）现状锁定断言。⛔ 不改规范（判据原文即目标）。 |
| P2 | **D-7 解冻实施 change**（`pcie_endpoint_ip.hh` 移出 frozen） | `ADR-X.20` SU `criterion=V-10` 的 `owner=` | 顺序：① 同批做 D7① —— 把 IC5 假绿载体里 **3 条 bogus 路径**（`test/test_cep_engine_and_numbering_contract.cc` 中 `include/tlm/pcie/pcie_bundles_tlm.hh` / `include/tlm/gpu/pcie_endpoint_ip.hh` 之类磁盘不存在的路径）改成真实位置；② 再从 frozen 向量移除 `pcie_endpoint_ip.hh`（`test/test_cep_module_factory_seam.cc` 的 `TEST_CASE("[cep][module-factory-seam] 4 个 frozen headers 零 diff"`，当前 `:131-142`）；③ 补**替代判据**（`ADR-X.20` D7② 已给：wire-format 快照 + 23 ABI test + `[pcie]`/`[e2e]` 全量）；④ 记 provenance。**须同步更新 A-13（§4.0）与 V22-20/AC-12 的 5 路径清单**。`cpptlm_emulator.h` 零 diff（子项 A）已 PASS 不动。 |
| P3 | **V-14 仓级关闭条件** | `ADR-X.20` SU `criterion=V-14` 的 `owner=cpptlm-tlm-module-legacy-cleanup（既有载体）` | **挂到既有** `cpptlm-tlm-module-legacy-cleanup`（⛔ 不新建）；关闭条件 = `ADR-X.19` V-8 删除 legacy `FragmentBuffer{parent_id,fragment_total}` + `TLMModule::fragment_buffers_`。关闭后 V-14 仓级双层判定②才闭环。 |

## 4 · C（主线）：`cpptlm-tlm-unit-json-assembly`

### 4.0 必做守卫修正（同时覆盖 C / P2 / B —— 先读，否则必红）

> **`test/test_tlm_unit_kernel.cc:811-826`（`A-13`）用钉死基线 `3735f9f` 把下面 6 条锁为 `must_not_change`**：`include/core/event_queue.hh`、`include/tlm/pcie/pcie_endpoint_ip.hh`、`include/abi/cpptlm_emulator.h`、`include/tlm/gpu/pcie_endpoint_tlm.h`、`include/tlm/gpu/pcie_display_device.hh`、`include/bundles/pcie_bundles_tlm.hh`。
> ⇒ **B 动 `event_queue.hh`、P2 动 `pcie_endpoint_ip.hh` 都会让 A-13 必红**。合法改动的**唯一收场**：同批把该路径从 `must_not_change` 移除（或按 `baseline_commit` 语义调整），并在对应 `## Status Update`/provenance 记明「为何解冻」。
> ⛔ **不得以「删除 A-13 断言」收场**（那会把范围纪律整条废掉）。
> 判据：`[tlm_unit][guard]` 仍绿，且 A-13 的 `must_not_change` 中已**不含**本次合法解冻/修改的路径。
>
> **C 本身不动这 6 条**（C 是在装配面加钩子，⛔ 不改冻结头）⇒ C 开工时应能直接通过 A-13。若 C 撞到 A-13，说明改动越界，先停下查。

### 4.1 前置与放行（已满足）

- **前置门 AC-13**：`cpptlm-tlm-unit-subtopology` 已归档（2026-12-05）⇒ `TlmUnitPacketPort`（`include/core/tlm_unit_packet_port.hh`）+ `classify_endpoint` 扩展可复用。
- 串行前置：C2（directional-cycle）✅ 归档 2026-12-08 · B-9（step6 double-bind）✅ 归档 2026-12-09。
- **`openspec list` = 0 active** ⇒ 立项不受 Proposed ≤3 KPI 阻塞。
- ⚠️ **M5 已落地**（2026-12-08 归档）：`tlm_unit_packet_port.hh` 的 `payload_type_registry::instance().contains_id(...)`（文本锚，当前 `:63`）会**拒掉未注册 `payload_type` 的包** ⇒ AC-14 的生产壳**必须注册 `payload_type`**，否则 packet 往返被边界校验拒。

### 4.2 交付面（**AC = 14 条**；判据源 = `ADR-X.22` V22-1~V22-23，**23 条**）

> ⚠️ **AC 数（14）≠ 判据数（23）**，⛔ 不等价。AC 全文见 `.rddf/improvements/cpptlm-tlm-unit-json-assembly.md:103-116`。
> **硬约束**：P0 生成的 `proposal.md` **必须逐条抄上述 14 条 AC 全文（含每条『变异⇒必红』子句）**，⛔ 不得只抄分组速览 —— 下文速览**仅作索引**，其「变异⇒必红」与「既有配置零新增报错」等「牙」是验红判据，丢了下游无法判红。

速览（仅索引，真源见 improvement）：
- **AC-1~AC-2**：类型级端口声明 + `mirrorExisting*` + 构造期注册（有/无 `params` 双拓扑等价）；标签非空非纯数字。
- **AC-3~AC-4**：`on_assembled()` 顶层恰好一次（嵌套不双调、非 `TlmUnit` `SimModule` 不调）；钩子失败 ⇒ `instantiateAll` 返回 false + stderr 含壳名/组件名 + 不崩 + 撤销本层 `registerInstance`。
- **AC-5**：JSON 接线不依赖 `init()`。
- **AC-6~AC-7**：L1~L4 分工；父 inline 引用父自身/同链双写 ⇒ 硬错误；判定顺序「类型→自身→exposed」，**仅 TlmUnit 端点**硬错误（非 TlmUnit 仍 WARN）。
- **AC-8（双向）**：壳绑定集 ∩ exposed 可达集 = ∅；绑定来源可区分；正向、反向均硬错误；**唯一方案 = binder tag + 二次绑定断言**。⚠️ **断言只在 factory 驱动的 bind 生效（binder tag 标注）**；`PortPair` 直连 / test fixture / `DGpuBoard` destroy→init 重装 / `test/test_cep_bridge_reattach_guard.cc` 的重连**不在断言范围**，各留 1 条回归。
- **AC-9~AC-10**：`unitName()` 含父链；`reset()` 递归不双复位；重复装配不重复 `add_child`；壳 `tick()` 驱动 leaf；PoC 零注册保持 + 新类型名不含 `poc` + `--list-types` **双二进制**（`build/` + `build-on/`）取证。
- **AC-11~AC-12**：leaf adapter 缺失/跨层同名 ⇒ 硬错误；per-layer 环检测由前置提供、本 change 验「钩子所建 pair 已入图」；**跨层环禁令有可执行形态**（机判拒绝 或 可 grep 文档禁令，写死其一）；两组冻结头真实 5 路径零 diff（清单见 §4.4）+ `simulate_instantiate` 签名不变；B-6 纪律可 grep。
- **AC-13（前置门）**：见 §4.1。
- **AC-14（可用物 · 全要素壳）**：≥1 个**生产** `TlmUnit` 派生类（packet 端口 + inline modules + 单层 re-exposed + `on_assembled()`）+ 示例 JSON + packet 往返 1 笔（`TxnBlock` 8 字段相等）+ **注册 `payload_type`**（否则被 M5 边界校验拒，见 §4.1）+ `--list-types` 含该类型。⛔ 不得以测试 fixture 冒充生产壳（metis N1）。

### 4.3 风险与回滚

- **回滚单元**：按 `ADR-X.22` 的 **U1~U4** 拆分（`design.md §6` 回滚表）；⛔ 大爆炸单 commit。
- **风险 R1~R6**（AC 缓解已绑定）：R1 判定顺序误伤既有 exposed（AC-7）· R2 端口注册落条件调用（AC-1 双拓扑）· R3 钩子非幂等（AC-3）· R4 钩子异常穿出（AC-4）· R5 绑定冲突误判合法拓扑（AC-8，已加白名单）· R6 跨层同名错连（AC-11）。
- **行为变化面**：触及 `module_factory.cc` Step 4.5/6/9 + 7c 与 `sim_module.hh` / `tlm_unit.hh` / `simple_port.hh` ⇒ 对既有 CEP/dGPU 装配线有行为变化，**必须按 AC-7/AC-9/AC-11 做「既有配置零新增报错」取证**（具名配置清单与前置 change 的 AC-6 同源，⛔ 各写一份）。
- **D3b 顺带闭合 objective §5 row 7**（Step 7b ChStream 二次绑定，`ADR-X.22:296` 同型缺口）。

### 4.4 不变量（动手前确认）

- **AC-12 的真实 5 路径**（源自 `ADR-X.22:236` V22-20，⛔ 不再各处各写一份）：`include/abi/cpptlm_emulator.h` · `include/tlm/gpu/pcie_endpoint_tlm.h` · `include/bundles/pcie_bundles_tlm.hh` · `include/tlm/gpu/pcie_display_device.hh` · `include/tlm/pcie/pcie_endpoint_ip.hh`。⚠️ **含 `pcie_endpoint_ip.hh`** ⇒ 与 P2 冲突 ⇒ **C 必须先于 P2**。P2 落地时须更新**所有引用该路径的载体**（⛔ 不是 builder 一处改完）：① A-13 的 `must_not_change`（builder 改 test）② cep seam frozen 向量（builder 改 test）③ `ADR-X.22` 的 **V22-20 路径集**（**architect 追加 `## Status Update`**，⛔ builder 不改 ADR 正文）④ 若 C 已归档 ⇒ 其 main spec 的对应路径集走 **delta**。⛔ 不得让 builder 伸手改 ADR。
- `classify_endpoint` **串行**：C2 已改过，本 change 再改须先 `git log` 确认当前形态、避免 rebase 冲突。
- 判据计数不写死；P0 生成的 proposal 里 AC 号沿用本文件 14 条映射。

## 5 · B（后置）：V-6/V-7 时间层（architect 先出实现设计）

> 本项 = 实现 `ADR-X.20` **D5 已裁决的 R2**（⛔ **不是**新决策变更）+ **定义 golden 观测口径**。属 architect 面 ⇒ **先 architect 出设计 + oracle→critic，再交 builder**。

- **V-6**：Event 不泄漏（`run()` 后计数归零）；同配置两次运行事件序列 hash 相同；**打乱 JSON `modules` 顺序结果不变**（由 `(stable_id, intra_id)` 保证；同一完整 key 两事件 ⇒ fail-loud）。
- **V-7**：**同一 `ModuleFactory` 装配树内** `event_queue` 不一致 ⇒ fail-loud；`DGpuBoard` 每卡独立 EQ 仍允许（`src/tlm/gpu/dgpu_board_shell.cc:26`）。
- **代码缺口载体**：`include/core/event_queue.hh` 的比较器 `static bool event_compare`（文本锚，当前 `:37-39`）只比 `fire_time`；`run(uint64_t num_cycles)`（文本锚，当前 `:49-57`）**不 delete** Event（实测 delete 计数 0）；`Event` 无 `phase_rank/stable_id/intra_id`。

**设计必须交付的最低集（⛔ 不许留空）**：
1. **新增可判观测口**：`EventQueue::pending() const` / `live_count() const`（当前**无任何计数 API**，`run` 后无法判「归零」）—— golden 必须可观测。
2. **显式裁定** `phase_rank` / `DELIVERY<TICK` 是否本 change 落地（当前全仓无 DELIVERY 事件，唯一调度点 = `include/core/sim_object.hh:112`）；若不落地，写明 V-6 只由 `stable_id/intra_id` 承担。
3. **R4（`delay=0` 推到下一拍）与 R5（匿名 `LambdaEvent` 调度期 fail-loud，当前全仓零使用）**：本 change **实施 或 显式 defer**，二选一写死。
4. **golden 观测口径**：两次运行 hash + 打乱 `modules` 顺序的**固定置换种子**（⛔ 不靠手动换两次）→ 判据可复现。
5. **A-13 收口**：动 `event_queue.hh` 必撞 A-13（§4.0）⇒ 设计须含「同批把 `event_queue.hh` 从 `must_not_change` 移除 + 记 provenance」。

**B 与 F-14 的合并裁定权上收 architect**：`F-14 cpptlm-eventqueue-tickevent-ownership`（`ADR-X.23` D7 类②，⏳ 待立项）与 V-6/V-7（`ADR-X.20` P4）**必然重叠**（都改 `Event`/`EventQueue`/所有权）⇒ 由 **architect** 在 B 开工前裁定是否合并，**判据 = 是否共享同一 golden 观测口径**；planner 只登记裁定结果。

## 6 · re-baseline（开工第一动作；防照抄过期）

若开工时 `git log` / `git status` / `openspec list` 与本文件 §状态块 不符：
1. **以磁盘与 HEAD 为准重取**（⛔ 不沿用本文件数字）。
2. 若新增 commit 触及 `module_factory.cc` / `event_queue.hh` / `classify_endpoint` ⇒ 先重跑 §7 基线并记录差异，再决定 C 是否需 rebase。
3. 差异写进**开工首条报告**，⛔ 不得静默沿用。
4. **若建 worktree**（rdd-builder P2）：base **必须是本地 `main`**（须含 `e16c9d75`+`161e2c9e`），⛔ 不用 `origin/main`（否则 SU/裁定不在树里）；开工先 `git log --oneline -3` 自证。

## 7 · 命令

```bash
git status -sb                                   # 应 ahead 2（e16c9d75 + 161e2c9e）
git log --oneline -3
openspec list                                    # 0 active
./build.sh                                       # 开工先构建（不假定已有产物）
./build/bin/cpptlm_tests "[tlm_unit]" -r compact
./build/bin/cpptlm_tests "[tlm_unit][poc]" -r compact
./build/bin/cpptlm_tests "[poc_ledger]" -r compact
./build/bin/cpptlm_tests "[simmodule][exposed]" -r compact
./build/bin/cpptlm_tests "[tlm_unit][packet-plane]" -r compact
# C 回归面（改装配 Step 4.5/6/9 + 7c 后必跑）：
./build/bin/cpptlm_tests "[cep]" -r compact
./build/bin/cpptlm_tests "[pcie]" -r compact
./build/bin/cpptlm_tests "[minimal_dgpu_soc]" -r compact
ctest --test-dir build --output-on-failure -j4
bash scripts/test/config_type_registration_check.sh    # C 改注册面后必跑
bash scripts/test/docs_sync_check.sh --strict
python3 scripts/test/agents_md_lint.py
bash scripts/test/cep_adr_structural_check.sh
openspec validate --strict                             # C 的 delta 建好后
```
> ⚠️ AC-10 的 `--list-types` 双二进制取证需 `build/` **与** `build-on/` 两份产物；`build-on/` 不存在时该 AC 无法判 ⇒ 先按构建脚本生成或显式登记该 AC 的取证前置。

## 8 · 待裁决（开工前明确，否则按推荐默认）

1. **A 的两个 commit 是否本轮 push** —— 需用户确认（推荐：确认后 push，再进 C；C 的 commit 另起）。push 失败/被拒 ⇒ 报告，不自行 force。
2. **B 是否与 F-14 合并** —— 推荐 architect 裁定（§5）。
3. **B 的 `phase_rank`/`DELIVERY`/R4/R5 是否本 change 落地** —— 推荐 architect 在设计里写死（§5），不留空。

## 9 · 提交纪律与角色

- `git commit` **单独成段**：`git add` 与 `git commit` **分两次调用**，⛔ 不用 `&&` / `|` / `bash -c` 合段；换目录用 shell 的 `workdir`，命令里不留 `cd`。
- `.rddf/commit-gate.json` **未声明** ⇒ 无门禁命令，**自己保证测试门绿再提交**（模型层仍可被 `commit-gate` 插件拦，遇拦按其提示补项）。
- `git push` **需用户确认**。
- 角色：`role.json` 在 **`.rddf/state/role.json`**（非 `.rddf/role.json`）；现值 = `builder`（`updated_by: user`）⇒ **需用户手动切到 `planner` 起手**（本 agent 不自改）。
- 写集：planner = `.rddf/roadmap` + `.rddf/roadmap.md` + `.rddf/improvements` + `.rddf/improvement-suggestions.md` + `.rddf/improvement-approved.md` + `.rddf/state/.planner-*` + `openspec/changes/*/proposal.md`；builder = `**`；architect = 架构文档 + `.rddf/reviews`。
- 审查者不可用 ⇒ 主会话走内置自检清单 + 响应首行注 `⚠️ 未启用 <reviewer> 审查`；⛔ 不把「不可用」当「通过」。

## 10 · backlog（已登记，未排期，⛔ 本轮不顺手清理）

1. main spec `openspec/specs/tlm-unit-poc-verification/spec.md:4,7` 的「**45 条**」固定表述（doc17 §6 现为 47）⇒ 属 openspec 契约面，须走 delta。
2. 真源 17 §6 收敛为「**P-ID 索引 + 指针**」（V17-19 的真正关闭条件；当前 47 条仍是双真源）。
3. `ADR-X.20` 正文**计数失真**（自称 `V-1~V-26`，实为 29 行）—— 登记待裁定，改正文措辞须走 ADR 修订。
4. `ADR-X.20` 正文 **R10/V-3c 与 V-3b 字面同批矛盾**（真源 3 不可变 ⇒ 只能登记；审计 §8 第 8 行）⇒ 彻底收口走未来 ADR 修订流程。
5. `ADR-X.19` legacy 清退 10 条判据（与 P3 载体同源）。
6. `cep_doc_ref_check` 的**预先存在**问题：`obj-cep-platform.md` 引用不存在的 `openspec/cep-ssp-l3-wiring`（非本轮引入）。
7. **IC5 冻结面载体路径假绿**：其中 **D7① 的 3 条 bogus 路径属 P2 必做**（见 §3.2 P2）；其余假绿另案（⛔ 不并入 P2）。
