---
id: objective-tlm-unit-assembly
status: completed
created: 2026-12-07
last_revised: 2026-12-22
review_by: 2027-03-07
owner: rdd-planner
priority: P0
manual_deps: []
theme: TlmUnit 装配面硬化 + 外部 Packet 平面落地（CI ASan 窄口径绿门）
kind: objective
phase_refs:
  - phase-1
---

# objective-tlm-unit-assembly: TlmUnit 装配面硬化实施路径

> **写入权**: rdd-planner（唯一写入方；per ADR-0028 / ADR-0054 D5）。⚠️ 唯一例外见 §12「双写者先例」。
> **schema**: `_lib/schemas/objective_schema.json` v1（六段骨架 `## 1./2./3./9./10./11.`）；本文件另用 `## 4./5./12.` 承载实施路径 / 状态表 / 更新协议，**不在 schema 必需集内**。
> **定位**: **实施路径与状态跟踪真源** —— 跟踪 TlmUnit 族从「契约层」到「装配面落地」的 change 序列、状态与架构 / 计划变更。
> **不替代**: 决策真源 = `docs/adr/ADR-X.{18,19,20,21,22,23}`；技术真源 = `docs/architecture/{15,16,17}-tlm-unit-*.md`；提案真源 = `.rddf/improvements/*.md`；ADR 索引 = `docs/adr/ADR-X-SUMMARY.md`。
> **计数纪律**: 用例数 / 断言数 / 判据勾选数一律以**下列取数命令**为准；本文件出现的数字是**快照**（附日期），⛔ 不作为常量引用。

---

## 1. 驱动诊断（Why now）

1. **索引与真源失真（部分修复）**：`ADR-X-SUMMARY` + `ADR-X.18/21/22` 已由 architect 修订（commit `02f37a3a`，oracle 2 轮 + critic 2 轮 PASS）。**未修残留（2 处，归 architect）**：
   - `docs/architecture/16-tlm-unit-subtopology-system-design.md:198` 仍写「doc17 的 **PoC 尚未实施** —— `src/poc/`、`include/poc/`、`test/test_tlm_unit_poc_*` 均不存在」；
   - 同文件 `:225` 仍写「**本文全部为设计目标**；D2~D6 落地前任何「已实施」措辞均不成立」。
   - 与实况矛盾：`include/poc/` + `src/poc/` + `test/test_tlm_unit_poc_{topology,verification}.cc` **均存在**，`docs/architecture/17-tlm-unit-poc-verification.md:5` 已写「✅ 已实施（2026-12-05）」；doc16 `:5` 的状态行已由 architect 在本次修订中改宽，但 `:198/:225` 未同步 ⇒ **doc16 内部自相矛盾**。
   - **归属**：`docs/architecture/**` 属 architect 写集 ⇒ 本 objective 只登记，⛔ 不由 planner 改。
2. **CI 的 `Debug+ASan` 腿曾为红**，失败条目 = ctest `tlm_unit_kernel`（=`[tlm_unit]` 标签，`test/CMakeLists.txt:1161`），实测 1808 B / 8 处，**全部属 F-3（`PortManager` 自建端口）作用域** ⇒ **已由 C1 归零**（2026-12-07 归档：`[tlm_unit]` 在 ASan 下 92 cases / 972 assertions 全绿、零 LSan 输出）。
   - ⚠️ **用户 2026-12-07 裁决为窄口径**（见 `cpptlm-port-manager-ownership-lifetime.md:60/:101` + metis N3）：CI 绿门 = `tlm_unit_kernel` 条目转绿 + **全量泄漏普查表**（AC-17），⛔ **不承诺全量 0 泄漏**；F-14 / F-17 / F-18 等其余泄漏按 D7 分域登记（普查表见归档 change 的 `leak-audit.md`）。
3. **main spec ↔ 实现漂移**：`openspec/specs/tlm-unit-packet-plane/spec.md:24` 的 `tlm-unit-packet-port` 要求「边界 `send`/`recv` SHALL 校验 `TxnBlock` 与 `payload_type`」，实现为零（`include/core/tlm_unit_packet_port.hh` 无 payload_type API）⇒ 下游按 spec 规划会基于错误前提。**闭环载体 = core-consolidation 移出的 M4 + M5**（见 §5.2）。
4. **解阻但未立项**：`json-assembly` 的前置（subtopology 归档 + `TlmUnitPacketPort` 已在 `include/core/`）已满足、正文 `🔴 阻塞声明` 已改为「前置已满足」；但缺立项载体与串行约束登记 ⇒ 并行实施会撞 `classify_endpoint` / Step 6。
5. **`openspec/changes/` 当前 0 active**（4 个 change 全部归档）⇒ 无在跑 change，正是立项窗口。

---

## 2. 目标愿景 + 完成判据

让 TlmUnit 从「P1 契约层已实施」推进到「外部 Packet 平面 + 装配面落地 + CI 窄口径绿门可持续」，消除「架构文档说未实施 / 实测已归档」的失真，并为 CEP / dGPU 上层装配提供稳定的 TlmUnit 底座。

**DoD（`- [ ]` 复选框；每条给判定者 / 判定证据 / 时点）**：

- [x] **DoD-1a（C1 级 · 判定者 = C1 的 verifier）**：C1 归档 ∧ ctest 条目 `tlm_unit_kernel` 在 Debug+ASan 下转绿 ∧ AC-17 全量泄漏普查表交付（逐条目 `{entry, rc, LSan 块数, 根因分类}`，**显式列出仍红条目**）。
      证据 = 普查表 + `ctest --test-dir <asan-build> -R '^tlm_unit_kernel$'`。⛔ 不得拿整条 ASan 腿判红（窄口径）。
      ✅ **2026-12-07 达成**：C1 归档（`openspec/changes/archive/2026-12-07-cpptlm-port-manager-ownership-lifetime`）；`[tlm_unit]` ASan 92 cases / 972 assertions 全绿、零 LSan；普查表 = 归档 change 的 `leak-audit.md`（244 ctest 条逐条定性，F-3 根因条目数 0）。
- [x] **DoD-1b（objective 级 · 判定者 = planner，时点 = DoD-6 完成后）**：`ctest --test-dir <asan-build>` 的**全部已注册条目** ASan 错误 = 0（泄漏按 AC-17 普查表分域：F-3 类归零，D7 类②③④ 逐条登记并显式接受）。
      ⚠️ 本条依赖 F-14 / F-17 / F-18 的处置 ⇒ **允许在 DoD-6 完成前保持未满足**，且不受 C1 的 verifier 判定。
      ✅ **2026-12-22 达成（planner 判定）**：F-14/F-17/F-18/F-20 已于 2026-12-16 闭合（`f943915f` + V6 change，见 §5 rows 7-11）；2026-12-20 Debug+ASan 全量（`~[vram_ctrl]` 已知测试侧排除项，同 doc20 V25-9 口径）→ `All tests passed`（2836 cases / 888894 assertions 级；后续 C2/C3 复跑 2858 cases 级），`ERROR: AddressSanitizer` = 0，`port_manager.hh` 帧 = 0；LSan `261066 byte(s)` 为既有基线（`.rddf/reviews/cpptlm-tlm-unit-general-infrastructure-v25-mapping.md` §0/§4）。
- [x] **DoD-2（判定者 = C2 的 verifier）**：C2 归档 ⇒ 方向子图判定机制落地 ∧ V22-19b + `tlm-unit-packet-plane` 的 delta spec MODIFIED 合并进 main specs。✅ 达成（2026-12-08 归档，15/15 AC PASS；main spec 的 `tlm-unit-assembly-cycle-detection` requirement 经 `## MODIFIED` 合并，新增 PPR-16/17/18，PPR-13 的 WHEN 收窄为「同一方向子图内」；ADR 侧 V22-19b 载体已补 + 已回填，commit `db590915`）。
- [x] **DoD-3（判定者 = planner）**：B-9 归档 **或** B-9 被 D3b（binder tag）覆盖而关闭 —— ⛔ 二者不等价，只有「D3b 先落地」才关闭 B-9（见 §4 约束 4）。关闭动作 = §11 追加 `scope-change` 行。✅ 达成：B-9 已归档（`2026-12-09-cpptlm-step6-portpair-double-bind-guard`，11/11 AC PASS；见 §11 该行）。
- [x] **DoD-4（判定者 = json-assembly 的 verifier）**：json-assembly 归档 ⇒ ADR-X.22 的 D1（`param_admission` 部分）/D2/D3b/D4/D5/D6/B-3/B-7 落地。✅ 达成（2026-12-10 归档，14/14 AC PASS；D1 = 类型级端口声明 + `param_admission` 白名单含生产壳 · D2 = `on_assembled()` 装配后钩子（每层一次 + 幂等 + 失败通道）· D3b = binder tag 来源可判定 + 反向冲突守卫 · D4 = 端点四层判定顺序 · D5 = parent 链 + 层次 reset 覆盖 leaf · D6 = 生产壳 `TlmUnitPacketShell` · B-3 = TlmUnit leaf adapter 硬错误 · B-7 = `group:` 跨壳错连硬错误；main spec `tlm-unit-assembly-surface` 12 requirement 并入）。⚠️ **残留**：`ADR-X.22` V22-21/V22-18 的**字面口径**与实现收敛不一致（见 §11 本次行）⇒ 须 architect 追加 Status Update 澄清。
- [x] **DoD-5（外部条件 · owner = architect · 判定者 = architect）**：X.18 的 5 条 pending（V-1/V-2/V-3/V-4/V-12）+ X.21 的 V-3f 回填 ∧ **M5（`payload_type` 校验）落地** ∧ architect 判定转 Accepted。✅ 达成（2026-12-18）：X.18 判据 **20/20 已勾**（V-1/V-2/V-3 2026-12-09 回填 · V-4/V-12 2026-12-15 回填）· X.21 V-3f 已回填（2026-12-15）· M5 已归档（2026-12-08）⇒ **architect 判定转 Accepted（2026-12-18，commit `ab5d6061`）**；残余限制按 X.21 先例在 `ADR-X.18` 2026-12-18 SU 明示（V-9 嵌套壳 handle 子句无直接证据、B-5 多入向、D7/E-2 自发事务、E-4 非事务类型包、D4 单通道单在途），⛔ 不宣称 V-9 该子句已取证。
      触发 = C2 归档后由 planner 在 §11 追加 `adr-amendment` 行并发起 review 请求。若 architect 判定不转 ⇒ 本条转 §11 `deferral-rationale`，**不阻塞**其余 DoD 收口。
- [x] **DoD-6（判定者 = planner · 时点 = DoD-1b 前）**：遗留债务（F-14 / F-17 / F-18 / F-20 / Step 7b 同型缺口 / M6 小债）**全部归档或显式接受**。✅ 达成（2026-12-18）：F-14 / F-17 / F-18 / F-20 已由 2026-12-16 覆盖补全（`f943915f`）+ V6 时间层 change 修复（证据见 §5 rows 8-11）；Step 7b 已由 `f943915f` 闭合（row 7）；**M6 小债 4 项未修** ⇒ 按 user 2026-12-18 裁决在 §11 追加 `deferral-rationale` 显式接受。
      「显式接受」= §11 追加 `deferral-rationale` 行，最小字段 `{项, 接受理由, 被否掉的替代方案, 接受人（user / architect）, 到期复核点}` ⇒ 缺任一字段不算接受。

> **G4（收口）**：DoD-1a / 2 / 3 / 4 / 5 / 6 全部满足，且 DoD-1b 满足或被 `deferral-rationale` 显式接受 ⇒ 本 objective 转 `completed`。

---

## 3. 架构依据

### 3.1 ADR 决策状态（2026-12-22 核实）

| ADR | 状态 | 实施进度 | 进度取数 |
|---|---|---|---|
| `ADR-X.18` | ✅ Accepted（2026-12-18） | V 判据 20/20 已勾；2026-12-18 转 Accepted（残余限制见其 SU） | `grep -c '^- \[x\]' docs/adr/ADR-X.18-*.md` |
| `ADR-X.19` | ✅ Accepted | A2 实施并归档（`2026-12-16-cpptlm-tlm-module-legacy-cleanup`，15 AC PASS） | `docs-archived/adr/ADR-X.19-tlm-module-legacy-removal.md` |
| `ADR-X.20` | ✅ Accepted | P1~P5 已实施（kernel 归档 + 后续 json-assembly/subtopology/p5 + 通用基础设施 6 change 归档）；P6（容器迁移 / Legacy 生产清零）规划中 | — |
| `ADR-X.21` | ✅ Accepted | 11/11 判据已勾；D2 `payload_type` 由 M5+M4 落地；V-3f / PPR-18 闭环；2026-12-16 user Accept | `grep -c '^- \[x\]' docs/adr/ADR-X.21-*.md` |
| `ADR-X.22` | ✅ Accepted | D7 per-layer 归 subtopology；方向维度归 C2；json-assembly / V22 判据全勾；2026-12-14 user Accept | `grep -c '^- \[x\]' docs/adr/ADR-X.22-*.md` |
| `ADR-X.23` | ✅ Accepted | **C1 已归档（2026-12-07，18/18 AC PASS）**；V23-1~V23-9 **9/9 全勾**（architect 回填，commit `38f907f0`） | `grep -c '^- \[x\]' docs/adr/ADR-X.23-*.md` |
| `ADR-X.24` | ✅ Accepted | F-14 全量修复载体已归档（D1/D2/D4/D5 + D3）；2026-12-14 user Accept；V24-8⑤ 板级边界仍有残留登记 | `grep -c '^- \[x\]' docs/adr/ADR-X.24-*.md` |
| `ADR-X.25` | ✅ Accepted（2026-12-22） | 6 change + p5 已归档；V25-1~V25-18 已实施并回填（doc20 §8 / 本 ADR Verification `[x]`） | `grep -c '^- \[x\]' docs/adr/ADR-X.25-*.md` |

**状态取数命令**（§3.1 的「状态」列唯一真源）：

```bash
grep -E 'ADR-X\.(18|19|20|21|22|23)-' docs/adr/README.md | sed -E 's/.*\| ([^|]*状态[^|]*) \|.*/\1/'
# 或直接：python3 scripts/docs/gen_adr_index.py --check   （rc=0 表示索引与 ADR 同源）
```

### 3.2 技术真源指针

- 目标形态：`docs/architecture/15-tlm-unit-architecture.md`
- 子拓扑设计（🟡 部分实施，v0.3；⚠️ `:198/:225` 有未同步残留，见 §1.1）：`docs/architecture/16-tlm-unit-subtopology-system-design.md`
- PoC 验证方案（✅ 已实施 2026-12-05）：`docs/architecture/17-tlm-unit-poc-verification.md`
- 实施笔记：`docs/pcie/driver-visible-minimal-soc.md`（D-AXI 侧，同类装配纪律）

---

## 4. 实施路径（串行 / 并行约束）

```
C1  cpptlm-port-manager-ownership-lifetime        （P0 · CI 窄口径绿门）
 │
 ├─> C2  cpptlm-tlm-unit-directional-cycle-detection
 │        （P1 · 方向子图判定 + V22-19b + spec MODIFIED）
 │
 ├─> B-9 step6-portpair-double-bind-guard
 │        （P1 · Step 6 两端 isBound 守卫；与 C1 文件面不交，可并行）
 │
 ├─> json-assembly（P1 · ADR-X.22 D1 部分/D2/D3b/D4/D5/D6/B-3/B-7）
 │
 ├─> P1 ── M5 payload_type 边界校验（DoD-5 依赖 · 已起草 2026-12-08）
       │
       └─> P2 ── M4 边界校验单一入口 + ingress 收敛（后置；M5 先落地，M4 只搬运不重写）
 │
 ├─> legacy-cleanup（P1 · ADR-X.19）
 │
 └─> M6 小债 / Step 7b 同型 / F-14 / F-17 / F-18 / F-20（P2）
```

> ⚠️ 图中的 **P1 / P2 是串行层**（依赖层级），**不是** §5 表的「优先级」列，也不是 `ADR-X.23` 的 P0/P1 **判据强度** —— 三者语义不同，⛔ 不要互推。

**硬约束（不得违反）**：

1. **C2 与 json-assembly 串行**：同改 `src/core/module_factory.cc` 的 `classify_endpoint` 插点（C2 加方向判定，json-assembly 复用其扩展）⇒ 并行 = rebase 冲突 + 判定口径分裂。顺序 = **C2 先**。
2. **B-9 与 json-assembly 串行**：同改 Step 6 通用路径（`src/core/module_factory.cc:993-1004`）。
3. **B-9 先行 ⇒ 不关闭 D3b**：B-9 只是 Step 6 两端 `isBound()` 守卫（`ADR-X.22:295`），**不具备 D3b 要求的「绑定来源可判定」**（`ADR-X.22:92-94` 明禁「用 `isBound()` 单布尔承载禁令①」）⇒ json-assembly 的 binder tag 仍**必须**实施。
4. **去重单向**：D3b（binder tag + 二次绑定断言）**先**落地 ⇒ B-9 视为被覆盖而关闭；反向不成立。
5. **C2 的 AC-14 盲区③退役是条件式**：B-9 或 D3b 落地 ⇒ 退役。⚠️ **载体** = §11 追加 `adr-amendment` 行 + 在 B-9 / json-assembly 的 `design.md` 写修正说明（⛔ 不改已归档的 C2 文本 —— 归档语义不可改）。
6. **依赖方向**：`json-assembly` 依赖 C2（C2 的方向机制是其 D7 环检测的前置）；C2 自身**不依赖** json-assembly（其 AC-3 走 `TlmUnitProbe` 工厂路径）⇒ **C2 先、json-assembly 后**。
7. **legacy-cleanup 与 C1 共享文档面**：两侧都要改 `include/core/AGENTS.md`（C1 受影响面 + legacy 的注册宏说明）与 `docs/adr/ADR-X-SUMMARY.md`（各自更新 SUMMARY 摘要行，不新增 SU 段）⇒ 无论谁先，**文档改动必须后到者 rebase**。

**热点文件面占用表**（约束 1/2 的可验证形态；状态随 change 推进更新）：

| 热点 | 位置 | 当前/预期占用者 |
|---|---|---|
| `classify_endpoint` | `src/core/module_factory.cc`（方向判定插点） | C2（先）→ json-assembly（后，复用） |
| Step 6 通用路径 | `src/core/module_factory.cc:993-1004`（`PortPair` 双绑定） | B-9 或 json-assembly 的 D3b（二选一，**同在 → 串行**） |
| Step 7b ChStream | `src/core/module_factory.cc:1545-1549`（单端口 `idx=0`）/ `:1568-1569`（请求）/ `:1580-1581`（响应） | 无 change（P2 同型缺口） |
| `PortManager` 端口所有权 | `include/core/port_manager.hh:154-155/:170/:185` | ✅ C1 已归档（2026-12-07）⇒ **已释放** |
| `payload_type` 校验 | `include/core/tlm_unit_packet_port.hh` + `include/core/payload_type_registry.hh` | M5（§5 行 6）|
| `include/core/AGENTS.md` | 注册宏 / 端口说明 | C1 ↔ legacy-cleanup（约束 7） |

---

## 5. 状态跟踪

> **状态词**（本表专用，与各 improvement 的 `状态:` 字段一一对应）：
> `⏳ 待立项`（无 improvement 文件，仅具名 backlog）/ `🟢 可立项`（前置满足 + 设计已起草，可直接进 rdd-builder P0）/ `🟡 待批准`（设计已起草 + 经 metis，待用户批准）/ `🟢 已起草`（improvement 已落盘，未经用户批）/ `🟢 已立项`（`openspec/changes/<name>/` 已建立 + proposal 已生成，实施未开始）/ `🔵 实施中` / `✅ 已归档` / `⛔ 阻塞` / `❌ 取消`。
> **每次状态变更必须同时更新**：本表 + 对应 improvement 的 `状态:` 字段 + §11 台账追加一行。

| # | change / 工件 | 优先级 | 状态 | 前置 | 判据来源 | AC 载体 | 证据指针 |
|---|---|---|---|---|---|---|---|
| 1 | `cpptlm-port-manager-ownership-lifetime`（C1） | **P0** | ✅ 已归档（2026-12-07） | — | `ADR-X.23` V23-1~V23-9 | 有（18 条 AC，AC-17 = 泄漏普查表） | `openspec/changes/archive/2026-12-07-cpptlm-port-manager-ownership-lifetime`（`leak-audit.md` / `design.md`）· 验收 `.rddf/reviews/cpptlm-port-manager-ownership-lifetime-verify.md` |
| 2 | `cpptlm-tlm-unit-directional-cycle-detection`（C2） | P1 | ✅ 已归档（2026-12-08） | — （与 C1 文件面不交，可独立 revert） | `ADR-X.22` SU（V22-19/V22-19b） | 有（15 条 AC，**15/15 PASS**） | `openspec/changes/archive/2026-12-08-cpptlm-tlm-unit-directional-cycle-detection`（验收报告 `.rddf/reviews/cpptlm-tlm-unit-directional-cycle-detection-verify.md`） |
| 3 | `cpptlm-step6-portpair-double-bind-guard`（B-9） | P1 | ✅ 已归档（2026-12-09） | 改写 `configs/wildcard_patterns.json` 的 `shared_l1 → group:mems`（1 src → 2 dst，**保留 `group:` 形态**；全量诊断实测仅此一处 Step 6 双绑）+ 同步 `test/test_load_new_configs.cc` 断言 + 正负控（⚠️ 不可用 `shared_l1.0` —— Step 6 早于 Step 7a mirror ⇒ silent drop）；⛔ **不处置** `configs/example_emitter_soc.json`（实测走 Step 7b 不触发 Step 6，见 improvement AC-11） | `ADR-X.22:295`（Step 6 两端 `isBound()` 守卫） | 有（11 条 AC，2026-12-08 metis 1 轮；AC-11 于 2026-12-09 全量诊断后改为取证确认 · AC-2 同期降级为防御性） | `openspec/changes/archive/2026-12-09-cpptlm-step6-portpair-double-bind-guard/`（实现 `3f43b3dd` · 验收 `.rddf/reviews/cpptlm-step6-portpair-double-bind-guard-verify.md` **11/11 PASS** · delta 合并进 `openspec/specs/port-type-system/spec.md`） |
| 3b | `cpptlm-tlm-unit-contract-alignment`（TlmUnit 契约/判据对齐） | P1 | ✅ 已归档（2026-12-09） | — （纯契约/文档面） | `ADR-X.20` V-3b/V-14/V-24 · `ADR-X.21` D2（固定校验序）· `ADR-X.15` 决策 2b · 真源 15 §7/§8 · 真源 16 · 真源 17 §6 P 判据集 | 有（**9 条 AC**，critic 2 轮全闭合） | `openspec/changes/archive/2026-12-09-cpptlm-tlm-unit-contract-alignment/`（实现 `19bb6409` · 验收 `.rddf/reviews/cpptlm-tlm-unit-contract-alignment-verify.md` **9/9 PASS** · 3 份 delta 合并进 `tlm-unit-{packet-plane,poc-verification,port-consolidation}`） |
| 3c | ADR 判据回填 + 真源失真修订（**architect 侧**，非 change） | P1 | ✅ 已交付（2026-12-09） | ✅ B-10 已交付（`cpptlm-tlm-unit-contract-alignment` 归档） | `ADR-X.20`（29 条）/ `ADR-X.15`（8 条）/ `ADR-X.18`（5 条）+ 真源 15 §7 P1.5 行（失真）+ 真源 16（5 条）+ 真源 17（16 条） | **无**（文档修订，非 change） | **输入 = `.rddf/reviews/tlm-unit-decision-alignment-audit.md`**（63 条 6 列对照表 + 回填清单三分类：34 条可勾 / 11 条须标「未实施 + Phase」/ 7 条须裁定 / 8 条代码确实缺失；5 源双向差集全空） |
| 4 | `cpptlm-tlm-unit-json-assembly` | P1 | ✅ 已归档（2026-12-10） | C2（串行，同改 `classify_endpoint`）+ B-9（串行，同改 Step 6）或 B-9 被 D3b 覆盖 | `ADR-X.22` V22-1~V22-23 | 有（**14 条 AC**，对 23 条判据；⛔ AC 数 ≠ 判据数） | `openspec/changes/archive/2026-12-10-cpptlm-tlm-unit-json-assembly/`（实现 `69358b8c` 链 · 验收 `.rddf/reviews/cpptlm-tlm-unit-json-assembly-verify.md` **14/14 PASS** · delta 合并进 `openspec/specs/tlm-unit-assembly-surface/spec.md`（12 requirement）· critic 2 轮：第 1 轮 1 BLOCKER（层次 reset 未覆盖 plain SimObject leaf）已闭合，第 2 轮 APPROVE_WITH_CONDITIONS） |
| 5 | `cpptlm-tlm-module-legacy-cleanup` | P1 | ✅ 已归档（2026-12-16 · A2 收窄 · 15 AC PASS） | — （⚠️ 与 C1 共享 `include/core/AGENTS.md` + `ADR-X-SUMMARY.md`，约束 7） | `ADR-X.19` 2026-12-16 A2 SU（D1/D3/D4/D5 + V-1/V-2/V-6/V-7/V-8/V-9/V-5'）+ `ADR-X.7` SU | 有（15 条 AC） | `openspec/changes/archive/2026-12-16-cpptlm-tlm-module-legacy-cleanup/` · `.rddf/improvements/cpptlm-tlm-module-legacy-cleanup.md` · `.rddf/reviews/cpptlm-tlm-module-legacy-cleanup-verify.md` |
| 6 | **M5** `cpptlm-tlm-unit-payload-type-validation`（`payload_type` 边界校验） | P1 | ✅ 已归档（2026-12-08） | — | `ADR-X.21` D2 的 `payload_type` 条款（⛔ 非 D2 整体）+ main spec `tlm-unit-packet-plane:24`（**今天就违反**）+ `tlm-unit-kernel/spec.md:124`（判据语义 = 已注册集合） | 有（**14 条 AC**，metis 1 轮 16 条建议已处置）· ✅ `type_id` 语义裁定 = 方案 D（不引入哨兵）· ✅ 空注册表行为 = R（拒绝 + 明确消息，user 2026-12-08） | `openspec/changes/archive/2026-12-08-cpptlm-tlm-unit-payload-type-validation/` · `.rddf/improvements/cpptlm-tlm-unit-payload-type-validation.md` |
| 6b | **M4** 边界校验单一入口 + ingress 恢复 | P2 | ✅ 已归档（2026-12-16 · 5 AC PASS） | M5 先落地（否则 M5 需重做校验落点） | `ADR-X.21` D2 面 + `core-consolidation` `tasks.md:51-58`（T4.1~T4.4） | 有（5 条 AC） | `openspec/changes/archive/2026-12-16-cpptlm-tlm-unit-m4-boundary-single-entry` · `.rddf/reviews/cpptlm-tlm-unit-m4-boundary-single-entry-verify.md` |
| 7 | Step 7b ChStream 二次绑定 | P2 | ✅ 已实施（2026-12-15 · 覆盖补全 commit `f943915f`；`[step7b]` 2 例） | — | `ADR-X.22:296`（同型缺口，⛔ 不并入 B-9；B-9 只覆盖 Step 6 通用路径） | **无** | `src/core/module_factory.cc:1545-1549` / `:1568-1569` / `:1580-1581`（现存行号，⚠️ 会漂移）；**文本锚** = `ch_req_out[src_name][src_idx]` / `ch_resp_out[dst_name][dst_idx]` 两处 `make_unique<PortPair>` 建前无 `isBound()` 守卫、单端口 `idx=0`；⚠️ **关闭条件**：`cpptlm-tlm-unit-json-assembly` D3b（binder tag）先落地并覆盖 Step 6/7b 绑定语义 ⇒ B-9 + row 7 一并关闭 —— **2026-12-10 更新：关闭条件**前半已满足**（D3b binder tag + 来源可判定已落地，且 Step 7b 建 pair 处已带 `layer_source(false)` 来源标记），但 **Step 7b 仍无 `isBound()` 双绑守卫**（实测 `src/core/module_factory.cc` Step 7b 建 pair 两处：请求腿 + 响应腿，均只打来源不查已绑）⇒ **本行仍未关闭**，需独立 change 补守卫 —— **2026-12-16 planner 同步：已由 `f943915f` 闭合**（Step 7b 两腿建 pair 前加 `isBound()` 守卫 + 带来源消息；`test/test_load_new_configs.cc` 增 `[step7b]` 2 例 dst/src 侧全绿） |
| 8 | F-14 `cpptlm-eventqueue-tickevent-ownership` | P2 | ✅ 已闭合（2026-12-16 · 覆盖补全 `f943915f` + V6 时间层 change；`EventQueue::run` / 析构释放） | — | `ADR-X.23` D7 类②（原 backlog） | 有（`test/test_tlm_unit_kernel.cc` V6-R3 / V6-R3b） | `include/core/event_queue.hh`（R3 / F-14）；`.rddf/reviews/tlm-unit-test-coverage-audit.md` §2 |
| 9 | F-17 `cpptlm-vc-buffer-packet-ownership` | P2 | ✅ 已闭合（2026-12-16 · 覆盖补全 `f943915f`；`virtual_channel.hh` 析构释放残留 `Packet*`） | — | `ADR-X.23` D7 类③ | 有（`[virtual][channel]` 3 例） | `include/core/virtual_channel.hh` · `test/test_virtual_channel.cc` · `.rddf/reviews/tlm-unit-test-coverage-audit.md` §2 |
| 10 | F-18 `cpptlm-test-portpair-raw-new-cleanup` | P2 | ✅ 已闭合（2026-12-16 · 覆盖补全 `f943915f`；`test/test_stats_accuracy.cc` 改 `make_unique`；ctest `stats_accuracy`） | — | `ADR-X.23` D7 类④ | 有（`[stats][accuracy]` 3 例） | `test/test_stats_accuracy.cc` · `.rddf/reviews/tlm-unit-test-coverage-audit.md` §2 |
| 11 | F-20 `cpptlm-vram-test-backing-injection` | P2 | ✅ 已闭合（2026-12-16 · 覆盖补全 `f943915f`；`test/test_vram_controller_tlm.cc` backing 边界修正为 `0x10000+8`；ctest `vram_controller_tlm` 5 例） | — | `ADR-X.23` D7 类⑤ | 有（`[vram_ctrl]` 5 例） | `test/test_vram_controller_tlm.cc` · `.rddf/reviews/tlm-unit-test-coverage-audit.md` §2 |
| 12 | `cpptlm-tlm-unit-assembly-v22-closeout` | P1 | ✅ **已归档**（2026-12-10 · 7/7 task · verifier 6 pass + AC-2 partial ⇒ `verification_state=passed` · critic 轮 1 `APPROVE_WITH_CONDITIONS` / 0 BLOCKER） | json-assembly 已归档 | `ADR-X.22` 2026-12-10 SU + `.rddf/reviews/ADR-X.22-V22-evidence-audit.md`（main spec 正文 MODIFIED ×2 + V22-7/V22-14 正向 补测 + AC-11 澄清块） | 有（**7 条 AC**，含 AC-7 交接包） | `.rddf/improvements/cpptlm-tlm-unit-assembly-v22-closeout.md` |
| 13 | `cpptlm-tlm-unit-blueprint-contract-gate`（D1 · V16-4） | P1 | ✅ 已归档（2026-12-16 · 4/4 AC PASS · V16-4 已勾） | — | doc16 §3.3/§3.8 · `V16-4` · main spec `tlm-unit-assembly-surface` ADDED `tlm-unit-blueprint-contract` | 有（**4 条 AC**） | `openspec/changes/archive/2026-12-16-cpptlm-tlm-unit-blueprint-contract-gate/`（实现 `b8687670`）· `.rddf/reviews/cpptlm-tlm-unit-blueprint-contract-gate-verify.md` **4/4 PASS** |
| 14 | `cpptlm-tlm-unit-blueprint-base-container-migration`（D3-α 其余切片） | P1 | ✅ 已归档（2026-12-16 · 4/4 AC PASS） | 13 已归档 | doc16 §5 D3-α 裁决 · `.rddf/reviews/d3-alpha-container-blueprintization-design-2026-12-16.md` | 有（**4 条 AC**） | `openspec/changes/archive/2026-12-16-cpptlm-tlm-unit-blueprint-base-container-migration/`（实现 `86c1fd5f`）· `.rddf/reviews/cpptlm-tlm-unit-blueprint-base-container-migration-verify.md` **4/4 PASS** |
| 15 | `cpptlm-tlm-unit-instance-port-count`（D4 · V16-7） | P1 | ✅ 已归档（2026-12-17 · 4/4 AC PASS · V16-7 已勾） | — | doc16 §3.4 / V16-7 · `.rddf/reviews/d4-instance-port-count-design-2026-12-17.md` | 有（**4 条 AC**） | `openspec/changes/archive/2026-12-17-cpptlm-tlm-unit-instance-port-count/`（实现 `2cf6a781`）· `.rddf/reviews/cpptlm-tlm-unit-instance-port-count-verify.md` **4/4 PASS** |
| 16 | `cpptlm-tlm-unit-d5-blueprint-registry`（D5 · V16-6） | P1 | ✅ 已归档（2026-12-18 · 7/7 AC PASS · doc16 V16-6 已回填（V16 8/8）） | — | doc16 §3.6 / §7 V16-6 · `docs/architecture/18-tlm-unit-blueprint-registry-design.md`（v0.4 已实施） | 有（**7 条 AC**） | `openspec/changes/archive/2026-12-18-cpptlm-tlm-unit-d5-blueprint-registry/`（实现 `17fc0f71`）· `.rddf/reviews/cpptlm-tlm-unit-d5-blueprint-registry-verify.md` **7/7 PASS** |
| 17 | `cpptlm-tlm-unit-d5-blueprint-registry-test-gaps`（D5 测试缺口补齐） | P1 | ✅ 已归档（2026-12-18 · 4/4 AC PASS） | 16 已归档 | D5 测试覆盖审计（3 处中级别 AC 边界缺口） | 有（**4 条 AC**） | `openspec/changes/archive/2026-12-18-cpptlm-tlm-unit-d5-blueprint-registry-test-gaps/` · `.rddf/reviews/cpptlm-tlm-unit-d5-blueprint-registry-test-gaps-verify.md` **4/4 PASS** |
| 18 | `cpptlm-tlm-unit-p5-leaf-shell-pilot`（P5 叶子壳化试点 · D6 首切片） | P1 | ✅ 已归档（2026-12-20 · 8/8 AC PASS · 验收 `.rddf/reviews/cpptlm-tlm-unit-p5-leaf-shell-pilot-verify.md`） | — | doc15 §7 P5 / doc16 §5 D6 · `docs/architecture/19-tlm-unit-leaf-shell-pilot-design.md`（v0.2.1 已审：oracle + critic APPROVE） | 有（**8 条 AC** = V-P5-1~8） | `.rddf/improvements/cpptlm-tlm-unit-p5-leaf-shell-pilot.md` · `openspec/changes/cpptlm-tlm-unit-p5-leaf-shell-pilot/proposal.md` |
| 19 | `cpptlm-tlm-unit-reset`（hardening C1 · reset 完整性） | P1 | ✅ 已归档（2026-12-21 · AC-1~AC-5 PASS · 归档 `2026-12-21-cpptlm-tlm-unit-reset`） | —（6 change + p5 已归档） | hardening I1~I3 · AC-1~AC-3 | 有（AC-1~AC-3 + 共享 AC-9） | `.rddf/improvements/cpptlm-tlm-unit-reset.md` · `.rddf/improvements/cpptlm-tlm-unit-hardening.md` · `.rddf/roadmap/tlm-unit-hardening-change-split.md` |
| 20 | `cpptlm-tlm-unit-port-helper`（hardening C2 · 端口声明 helper） | P1 | ✅ 已归档（2026-12-21 · AC-1~AC-2 PASS · 归档 `2026-12-21-cpptlm-tlm-unit-port-helper`） | 19 已归档（共享 `tlm_unit.hh`/端口头/壳/示例 ⇒ 串行） | hardening I4 · AC-4 | 有（AC-1 + 共享 AC-9） | `.rddf/improvements/cpptlm-tlm-unit-port-helper.md` · split §1 |
| 21 | `cpptlm-tlm-unit-consistency`（hardening C3 · 一致性） | P1 | ✅ 已归档（2026-12-22 · AC-1~AC-2 PASS · 归档 `2026-12-22-cpptlm-tlm-unit-consistency`） | 19 已归档（用 `cleanupRootLocalTxns`）· 与 20 串行（共享 examples/guide） | hardening I5~I7 · AC-5 | 有（AC-1 + 共享 AC-9） | `.rddf/improvements/cpptlm-tlm-unit-consistency.md` · split §1 |
| 22 | `cpptlm-tlm-unit-spec-doc-hygiene`（hardening C4 · 规格/文档/卫生） | P1 | ✅ 已归档（2026-12-22 · AC-1~AC-4 PASS · 归档 `2026-12-22-cpptlm-tlm-unit-spec-doc-hygiene`） | 19~21 已归档（文档/格式同步覆盖前三） | hardening I8~I11 · AC-6~AC-8 | 有（AC-1~AC-3 + 共享 AC-9） | `.rddf/improvements/cpptlm-tlm-unit-spec-doc-hygiene.md` · split §1 |
| — | `cpptlm-tlm-unit-kernel` | — | ✅ 已归档（2026-12-03） | — | ADR-X.20 · A-1~A-31 31/31 PASS | — | `openspec/changes/archive/2026-12-03-cpptlm-tlm-unit-kernel` |
| — | `cpptlm-tlm-unit-poc` | — | ✅ 已归档（2026-12-05） | — | doc17 §6 · P0/P0b/P1/P2/P4/P5/P6 + AC-POC + V17-1/2/12/18 PASS；**P3 = 部分**（P-3.1/3.2/3.4 的 ASan 断言交 CI，verify 报告明示「不判 pass」） | — | `openspec/changes/archive/2026-12-05-cpptlm-tlm-unit-poc` |
| — | `cpptlm-tlm-unit-subtopology` | — | ✅ 已归档（2026-12-05） | — | ADR-X.21 · AC-1~AC-14 PASS（AC-6 附 worktree 环境例外） | — | `openspec/changes/archive/2026-12-05-cpptlm-tlm-unit-subtopology` |
| — | `cpptlm-tlm-unit-core-consolidation` | — | ✅ 已归档（2026-12-06） | — | M1~M3 落地；M4~M6 移出 | — | `openspec/changes/archive/2026-12-06-cpptlm-tlm-unit-core-consolidation` |

### 5.1 ADR 转 Accepted 门槛（architect 评估，不由本 objective 决定）

| ADR | 门槛 | owner |
|---|---|---|
| `ADR-X.18` | ✅ 已达成（2026-12-18：V-1/V-2/V-3/V-4/V-12 已回填；V-9 嵌套壳 handle 子句作为残余限制在 SU 明示、未宣称已取证 ⇒ **Accepted**） | architect |
| `ADR-X.21` | ✅ 已达成（V-3f 混合形态 + M5/M4 `payload_type` 落地 + PPR-18 闭环；2026-12-16 user Accept → **Accepted**） | architect + M5 change |
| `ADR-X.22` | json-assembly 归档 ∧ V22 判据全勾（**C2 归档 ✅ · V22-19 ✅ · V22-19b ✅**；剩 V22-1~V22-18 / V22-20~V22-23） | architect |
| `ADR-X.23` | C1 归档 ∧ V23-1~V23-9 全勾 | architect |

### 5.2 已登记但未纳入的义务（core-consolidation 移出项）

> 来源：`openspec/changes/archive/2026-12-06-cpptlm-tlm-unit-core-consolidation/proposal.md:7` + `tasks.md:51-63`。⛔ 这些不是「本 objective 范围外」，而是**范围外但 DoD 依赖** —— 缺它们 DoD-5 不可达。

| 项 | 位置 | 说明 |
|---|---|---|
| **M4** 边界校验单一入口 + ingress | `src/core/module_factory.cc` / main spec `tlm-unit-packet-plane:24` | 移出为独立 change（需 `tlm-unit-packet-plane ## MODIFIED` + `ADR-X.21` SU）· ⚠️ **DoD-5 依赖**。含 T4.3 codec 类型优先修正 + `ADR-X.18` D2 顺序句 SU（处置 `:55-56` ↔ V-18 矛盾） |
| **M5** `payload_type` 注册强制 | `include/core/tlm_unit_packet_port.hh` / main spec `:24` | 移出为独立 change · ⚠️ **DoD-5 依赖**。当前实现为零 ⇒ main spec 今天就违反。**2026-12-08 已起草** `cpptlm-tlm-unit-payload-type-validation`（§5 行 6）· ⚠️ 真决策点 = `type_id = 0` 哨兵语义（三方案待用户拍板） |
| **M6** 小债（tick 复用 / narrow 异常 / response fail-loud / 测试探针隔离） | 三处散点 | 移出为独立 change；未登记载体 · 归 DoD-6 的「显式接受」 |

### 5.3 已知缺口 / backlog（无 change 承接，需单独立项）

| 项 | 位置 | 说明 |
|---|---|---|
| doc16 `:198` / `:225` 未同步（PoC 已实施） | `docs/architecture/16-*.md` | 归 architect（真源层）；本 objective 只登记 |
| 跨层环检测 | `ADR-X.22` D7 | 显式范围外 |
| `on_assembled()` 内代码级转发 | `ADR-X.22` D7 | 范围外；后续 change |

---

## 9. 目标依赖与 Decision Gate

### 9.1 前置 objective 依赖

无前置 objective。`manual_deps: []`。本 objective 属 `phase-1`（通用基础架构治理），与 `objective-cep-platform`（phase-10）无硬依赖，但 C1 的端口所有权修复对 CEP 装配面同源受益。

### 9.2 Go / No-Go Decision Gate

| Gate | 触发点 | 判据 | No-Go 处置 |
|---|---|---|---|
| **G1 · C1 立项** | C1 进入 rdd-builder P0 | 18 条 AC 与 `ADR-X.23` V23-1~V23-9 逐条对应；scope 含「成功路径泄漏」机制面；窄口径声明（`:60`）未被改写为全量 0 泄漏 | ① 退回 planner 收窄 scope；② 或由 user 裁决「接受 ASan 红不修」⇒ §11 追加 `deferral-rationale`，DoD-1a/1b 同批转 deferral，objective 不阻塞其余 DoD |
| **G2 · C2 立项** | C2 进入 rdd-builder P0 | 15 条 AC + V22-19b 覆盖；`classify_endpoint` 未被 C1 之外的 change 占用（§4 热点表） | 待占用解除后重评（C2 与 C1 文件面不交，⛔ 不把「C1 先」写成硬门） |
| **G3 · json-assembly 立项** | C2 归档后 | `classify_endpoint` 未被 C2 之外的 change 占用；D3b 的 binder tag 方案未被 B-9 替代 | 串行等待或降级范围 |
| **G4 · 本 objective 收口** | §2 的 G4 条件 | DoD 逐条有归档 change 或 `deferral-rationale` 记录，且每条带判定证据 | 转 `deferred` 并登记 `deferral-rationale` |

---

## 10. next_sprint_candidates

**本 sprint 推荐主动作（唯一）**：

- **C1 立项** —— 理由：唯一能改变 CI 失败条目（`tlm_unit_kernel`）的动作；且其交付物（归属模型 + 普查表）是 DoD-1a 的唯一路径。

**候选（⛔ 不与主动作并进；每个立项前须在 §11 追加 `go-decision` 行，说明它分走的是哪份注意力预算）**：

- **C2 起草**（proposal 可先写，实施须在 C1 归档后；文件面不交）
- **B-9 起草**（⚠️ 需先改写 `configs/wildcard_patterns.json` + 同批更新既有测试断言，不是零前置）
- **M5 立项**（DoD-5 的**必要条件之一**；需 delta spec MODIFIED 载体 ⇒ 必须由 builder 角色的 change 承载；✅ `type_id` 语义 = 方案 D；✅ 空注册表行为 = R（拒绝 + 明确消息，user 2026-12-08）⇒ **无待拍板项，可直接进 rdd-builder P0**）
- **legacy-cleanup 立项**（⚠️ 与 C1 共享 `include/core/AGENTS.md` + `ADR-X-SUMMARY.md` ⇒ 谁先谁后都需后到者 rebase，见约束 7）
- **json-assembly 立项**（须待 C2 归档）

---

## 11. 跟踪台账（append-only）

> `kind` 取值：`deferral-rationale` / `go-decision` / `sprint-review` / `scope-change` / `adr-amendment`。只追加，不改写旧行。

| Sprint | kind | 内容 | Decision/调整 | 原因 |
|--------|------|------|---------------|------|
| sprint-2026-12 | sprint-review | `cpptlm-tlm-unit-kernel` 归档；ADR-X.20 转 Accepted | — | P1 契约层落地 |
| sprint-2026-12 | sprint-review | `cpptlm-tlm-unit-poc` 归档（P3 = 部分，P-3.1/3.2/3.4 交 CI） | — | doc17 判据落地，X.18 回填有证据源 |
| sprint-2026-12 | sprint-review | `cpptlm-tlm-unit-subtopology` 归档（AC-1~AC-14 PASS） | — | ADR-X.21 D1~D8 + D7b 落地；json-assembly 解阻 |
| sprint-2026-12 | sprint-review | `cpptlm-tlm-unit-core-consolidation` 归档（M1~M3） | — | 外部 Packet 端口唯一化；M4~M6 移出（登记于 §5.2） |
| sprint-2026-12 | adr-amendment | ADR-X.21 判据回填 10/11；ADR-X.18 回填至 15/20；SUMMARY/doc16 状态行/X.22 同步 | — | 消除架构文档与归档实况的失真（commit `02f37a3a`） |
| sprint-2026-12 | go-decision | 推进顺序定为 C1 → C2/B-9 → json-assembly → M4/M5 → legacy | 采纳串行约束（§4 约束 1/2） | `classify_endpoint` / Step 6 同文件冲突 |
| sprint-2026-12 | go-decision | B-9 先行不关闭 D3b；去重单向（D3b 先行才关闭 B-9） | 否决「B-9 覆盖 D3b」 | `ADR-X.22:92-94` 明禁 `isBound()` 单布尔 |
| sprint-2026-12 | sprint-review | 本 objective 创建 | — | 需要跟踪实施 / 架构 / 计划变更的真源 |
| sprint-2026-12 | scope-change | DoD-1 拆为 1a（C1 窄口径）/ 1b（objective 级全量）；新增 §5.2（M4/M5/M6）；§5 新增行 6（M4+M5）；DoD-5 加 owner=architect + 触发；补 §4 约束 7 + 热点占用表 | 按 metis 建议修改 | 原 DoD-1「CI 腿转绿」与用户 2026-12-07 窄口径裁决矛盾；DoD-5 原本无载体 / 无 owner |
| sprint-2026-12 | deferral-rationale | doc16 `:198` / `:225` 的「PoC 未实施」残留 | 本次不改 | `docs/architecture/**` 属 architect 写集 ⇒ 交 architect 下一轮修 |
| sprint-2026-12 | sprint-review | `cpptlm-port-manager-ownership-lifetime`（C1）归档；DoD-1a 达成 | — | 属主化使 F-3 泄漏归零（`[tlm_unit]` ASan 零 LSan）；18/18 AC PASS，route=archive-ready |
| sprint-2026-12 | adr-amendment | doc16 `:198` / `:225` 已由 architect 修复（commit `0afd08db`）⇒ 上一条 deferral 关闭 | 关闭 deferral | oracle 2 轮（首审 REJECT 指出「P-0~P-6 PASS」事实错误 → 复审闭合） |
| sprint-2026-12 | sprint-review | `cpptlm-tlm-unit-directional-cycle-detection`（C2）归档；**DoD-2 达成** | — | 方向子图判定落地（15/15 AC PASS）+ main spec 的 `tlm-unit-assembly-cycle-detection` 经 `## MODIFIED` 合并（PPR-16/17/18 新增，PPR-13 的 WHEN 收窄为「同一方向子图内」）|
| sprint-2026-12 | sprint-review | B-9 improvement 起草完成（5 段 + 11 AC + metis 1 轮回填） | — | Step 6 双绑守卫；两个实施前置已登记（`configs/wildcard_patterns.json` 去 1→N + `configs/example_emitter_soc.json` 第二双绑现场）|
| sprint-2026-12 | adr-amendment | ADR-X.22 补 **V22-19b 可勾载体** + 回填 V22-19 / V22-19b | — | C2 的方向维度实现原在 ADR 判据面**无载体**（同 X.18/X.21 的「change 已归档但判据未回填」型失真）⇒ 载体补全 + 回填（commit `db590915`，oracle 3 轮闭合；判据内容零变更，Verification 条目 +1）|
| sprint-2026-12 | sprint-review | M5 improvement 起草完成（`cpptlm-tlm-unit-payload-type-validation` · 5 段 + **14 条 AC** · metis 1 轮 16 条建议已处置并落盘「## metis 结论」段） | `type_id` 语义裁定 = 方案 D（不引入哨兵）· 待拍板：空注册表行为 | 承接 core-consolidation 移出的 M5（`proposal.md:7` 裁定 M4/M5/M6 各为独立 change ⇒ **不合并 M4**）；⚠️ 真决策点 = `type_id = 0` 哨兵语义（方案 A/B/C 待用户拍板）|
| sprint-2026-12 | go-decision | **用户裁定 M5 的空注册表 / 未注册行为 = R**（拒绝 + 明确消息；registry 为空时同样拒绝） | 采纳 R（否决 P「放行」与 W「仅非空时校验」） | 生产 `cpptlm_sim` 零注册 ⇒ 「放行」会让 main spec `:24` 的 SHALL 实质不被满足；「按 registry 是否为空漂移」不可预测 |
| sprint-2026-12 | sprint-review | **M5 已立项**（rdd-builder P0 case 1 approve · 2026-12-08）⇒ `openspec/changes/cpptlm-tlm-unit-payload-type-validation/`（proposal.md 5 段 + 15 AC + delta spec `tlm-unit-packet-plane` MODIFIED（PPR-19 新增 / PPR-02·PPR-03 守恒）；`openspec validate --strict` = valid | — | 用户批准 P0 + 生成器预检修 3 处契约问题（scope 段歧义 / delta 载体缺失 / 多语义要求致场景重复）|
| sprint-2026-12 | sprint-review | **B-9 已归档**（`cpptlm-step6-portpair-double-bind-guard` · 2026-12-09）⇒ `openspec/changes/archive/2026-12-09-cpptlm-step6-portpair-double-bind-guard/`（实现 commit `3f43b3dd`；delta 合并进 `openspec/specs/port-type-system/spec.md`） | — | Step 6 两端 `isBound()` 硬校验落地 + `configs/wildcard_patterns.json` 去 1→N（**保留 `group:` 形态**）；**11/11 AC PASS**（verdict cache `verification_state=passed`，1/3 轮）；critic 2 轮（预算 2/2）—— 第 1 轮 2 BLOCKER 被**全量诊断证伪**（带标签端口走 Step 7b ⇒ Step 6 零触发）⇒ 破坏面 5 配置 → **1 配置**、AC-11 改为实测取证确认、取消 `configs/invalid/` 方案；第 2 轮 1 BLOCKER（`tasks.md:7` 未同步）已修；⛔ Step 7b ChStream 二次绑定仍独立登记于本表 row 7；⚠️ 归档件 proposal 为**实施时快照**（role-gate 不允许 planner 回改 `openspec/changes/archive/**` 层工件）⇒ 其 AC-2 措辞略早于 improvement 的边界限定语，**当前口径以 improvement 为准** |
| sprint-2026-12 | sprint-review | **TlmUnit 决策↔代码对齐审计**（2026-12-09）⇒ 起草 `cpptlm-tlm-unit-contract-alignment`（3b，**9 AC**，metis 1 轮 11 条建议已处置）+ 登记 architect 侧回填项（3c） | — | 审计口径 = ADR-X.20 判据**逐条代码定位** + **4 份 tlm-unit main spec 的 24 条 Requirement 三方核对** + **POC 判据集合对账**（实测：`P-6.2` 只出现在 `test_tlm_unit_poc_topology.cc:7` 的**注释**里 ⇒ 「46」是 grep 伪值；**spec 的「45」是对的，错的是测试侧标签集** —— `P-5.2` 有行为载体却无标签、`P-6.2a/b` 未收录 ⇒ AC-2 改为「判据集（doc17 §6）与标签集**逐条相等**」而非写死数字）；失真实证：ADR-X.20 / X.15 / X.18 与真源 16 / 17 的判据**零回填**、**ADR-X.20 正文自称 `V-1~V-26` 而实为更多行（ADR 自身失真）**、真源 15 §7 P1.5 行「change 待归档」实况已归档（2026-12-05）、**POR-01 括号仍写「三项」且「不含身份」与第 4 序自相矛盾（M5 引入）**；⛔ **P2/P3/P4 阶段能力不实现**（V-4/V-5/V-8/V-19 聚合与生命周期 · V-11 分片 · **V-6/V-7 时间层：EventQueue 无 `stable_id`/`intra_id` 排序键且 `run()` 不释放 Event ⇒ 真源 15 §8 的 R2/R3 当前不成立**）—— 各自独立 change + 架构决策，**本 change 仅证据登记**；PPR-18 的「修实现 or 收窄规范」裁决交 architect |
| sprint-2026-12 | scope-change | **B-10 P1 定稿 + critic 第 1 轮 REJECT 处置**（3 BLOCKER + 6 SHOULD_FIX + 2 NITS 全部闭合） | — | ①断言真源三处矛盾 ⇒ 拆成**两条非恒真判据**且锚统一到真源 doc17 §6（**不属本 change 写集** ⇒ 非恒真；⛔ 弃用「双向逐条相等」—— `P-6.2a/b` 拆分是红绿分离的硬要求 ⇒ 相等恒不成立 ⇒ 会冻一条假 SHALL）②名抽取实测 doc17 §6 = 45 / 测试侧 = **44**，差集 `{P-5.2, P-5.9, P-6.2}` vs `{P-6.2a, P-6.2b}` ⇒ **须补 3 个标签**（原计划只补 1 个 ⇒ 集合仍不等）③`tlm-unit-packet-port` **纳入 delta**（4 → 5 序含空包）⇒ 成为**唯一枚举处**，port-consolidation 侧只留引用（原两份 spec 步数分歧）④AC-8 越界判据改 `git diff --name-only` 全量 vs 白名单前缀差集 ⑤AC-6 补 **V-16** 条款号 ⑥AC-3 取证断言改「resp 环实例名不出现在 stderr」（环路径 `A -> B -> A` ⇒ 次数计数会误判） | ⚠️ **上游 improvement 的 AC-1/2/3/6/8 措辞尚未同步**（proposal 已按 critic 修正）⇒ 属 planner 工件（`.rddf/improvements/**`），待 planner 回合补齐；**执行真源 = proposal + design + plan** |
| sprint-2026-12 | sprint-review | **B-10 已归档**（`cpptlm-tlm-unit-contract-alignment` · 2026-12-09）⇒ `openspec/changes/archive/2026-12-09-cpptlm-tlm-unit-contract-alignment/`（实现 `19bb6409`） | — | TlmUnit 决策↔代码↔契约三方真实度对齐：3 份 main spec delta 合并（`tlm-unit-packet-port` 固定序 4 → **5 序含空包**且为唯一枚举处 · port-consolidation 只留引用 · POC 判据集改集合定义 + 删区间记法）；POC 两条**非恒真**判据（锚 = 真源 doc17 §6）+ 补 3 个标签（`P-5.2`/`P-5.9`/`P-6.2` 父编号 ⇒ 名抽取 44 → 47）；PPR-18 装配层取证（resp 环实例名不出现在 stderr ⇒「分别报出」当前未满足）+ 五要素裁决请求；**judgement 输入 = `.rddf/reviews/tlm-unit-decision-alignment-audit.md`**（63 条 6 列对照表 + 回填清单：34 可勾 / 11 须标未实施 / 7 须裁定 / 8 代码确实缺失；5 源双向差集全空） | **9/9 AC PASS**（critic 2 轮全闭合，预算 2/2 用尽）；⚠️ **上游 improvement 的 AC 措辞未同步**（planner 工件）⇒ 执行真源 = proposal + design + plan；⛔ P2/P3/P4 能力不实现（**V-6/V-7 时间层：EventQueue 无 `stable_id`/`intra_id` 排序键且 `run()` 不释放 Event ⇒ 真源 15 §8 的 R2/R3 当前不成立**） |
| sprint-2026-12 | sprint-review | A 阶段（判据回填 + 8 项口径裁定）交付 ⇒ objective row 3c 改 ✅ 已交付 | — | architect 两批 commit `e16c9d75` + `161e2c9e` |
| sprint-2026-12 | sprint-review | M5 `cpptlm-tlm-unit-payload-type-validation` 归档（2026-12-08）⇒ row 6 状态由「已立项」修正为「已归档」 | — | 状态滞后修正（交接 §3 项） |
| sprint-2026-12 | go-decision | 登记 3 个 ADR SU `owner=` 派生载体（PPR-18 两桶报出 / D-7 解冻 `pcie_endpoint_ip.hh` / V-14 追加 legacy-cleanup）；row 4 AC 数修正为「14 条 AC（对 23 条判据）」 | 采纳交接 §3（6 件产物） | A 收口的跨角色收尾；C 立项前解阻 |
| sprint-2026-12 | go-decision | 起草 `cpptlm-tlm-unit-assembly-v22-closeout`（row 12 · P1 · 🟢 已起草 · metis 1 轮 20 条已回填）= `ADR-X.22 → Accepted` 的跨角色收口载体：main spec 正文 `## MODIFIED` ×2（跨层同名点用点 / leaf-adapter 本层）+ V22-7/V22-14 正向 补测 + AC-11 澄清块 + suggestions 登记；一并产出 `.rddf/reviews/ADR-X.22-V22-evidence-audit.md`（V22 24 条互斥证据分类） | 采纳 architect SU + 审计（V22-18/21 待 main spec / V22-7·14 正向无专测） | ⚠️ 立项前 spike 2 项（`instantiateAll` 重入 / V22-14 ≥2 层拓扑）；⛔ 不改实现 / 不改 ADR（回填与 Accepted 由 architect 归档后做） |
| sprint-2026-12 | go-decision | **user 批准** `cpptlm-tlm-unit-assembly-v22-closeout` improvement（2026-12-10）⇒ 状态 `🟢 已起草` → `✅ 已批准` / row 12 → `🟢 可立项` | 用户批准 design | 可进 `rdd-builder` P0（⚠️ 先完成 §立项前 spike 2 项：`instantiateAll` 重入 / V22-14 ≥2 层拓扑可达性） |
| sprint-2026-12 | sprint-review | **`cpptlm-tlm-unit-assembly-v22-closeout` 归档**（2026-12-10）⇒ `openspec/changes/archive/2026-12-10-cpptlm-tlm-unit-assembly-v22-closeout/`（实现链 `bcbe13a4` → 归档合并 `7d35b8b8`）· delta 合并进 `openspec/specs/tlm-unit-assembly-surface/spec.md`（`~ 2 modified` / `+0 ~2 -0 →0`，其余 12 个 requirement 逐字未动）· verifier verdict cache **6 pass + AC-2 partial** ⇒ `verification_state=passed`（AC-2 为 post-archive 判据）· 既有配置 10/10 rc=0 + `[json-assembly]` 39 例 failures=0 + `src/`+`include/` 零 diff + 冻结面 5 路径零 diff | — | ⚠️ **归档时引入一处 main spec 假契约**（`:181`+`:195`/`:196` 蕴含「装配树内同名实例 SHALL 被登记为歧义」强于实现：`collect()` 遇同名模块 `continue` ⇒ 子树剪枝）⇒ 交办 3 份新 improvement（见 §11 同批 go-decision 行）。⚠️ architect 于 2026-12-11 回填 V22 判据 **21/24 已勾**（V22-2 / V22-10 / V22-21 不勾）⇒ **ADR-X.22 仍为 Proposed** |
| sprint-2026-12 | sprint-review | **候选集口径裁定 SU 落定**（2026-12-11 · architect）⇒ 裁定 **K1（单一符号命名空间）+ T1（同名不阻断子树遍历）**（K 轴 × T 轴两维）· K2 明文作废（其唯一依据「与实现同真」= 循环论证）· harm 收窄为「禁止 `group:` 引用多来源实例名（目标标识不确定）」⇒ **R7 仍部分闭合 / 跨壳错连未被证实** · `host_ == nullptr` 句删除（第三处假契约）· 排除项五类 · 验收矩阵 T1~T16 · **取消自动回落**（实测红 ⇒ 停止实现 + architect 追加新 SU，回退形态 = K1+T0） | 采纳 K1+T1；否决「以实测结果自动改写裁定」（绕过 `:348` 落序守卫） | oracle 轮 1 REJECT（12 条建议全吸收）+ critic 轮 1 APPROVE_WITH_CONDITIONS（10 SHOULD_FIX + 5 NITS 全处置） |
| sprint-2026-12 | sprint-review | **② `cpptlm-tlm-unit-v22-evidence-backfill` 归档**（2026-12-11 · 验收 10/10 PASS · 4 决定性变异 + 1 无效变异 M2 独立复核）⇒ **ADR-X.22 V22-2 / V22-10 回填** ⇒ **21/24 → 23/24**（仅剩 V22-21）；**新起草 2 份 improvement**：`cpptlm-tlm-unit-b7-ambiguity-implementation`（A · 去剪枝实现 + main-spec delta 四条语义 + T1~T15 判别用例 + T12 两变体）与 `cpptlm-module-group-instance-registry-fix`（B · F-14 组表覆盖 / 跨装配残留 / 失败清理误摘 + 残余闭合）；**① / ② / ③ 文本对齐 SU**（① AC-1 已闭合 + AC-4 触发条件被覆盖 + AC-3/5/6/7 转交 A；② 末尾追加行号更正块 `:1250-1262` → `:2170-2174`；③ 条件式范围**解除**） | — | ADR-X.22:325（F-14 全量修复另立载体）· :359 ⑥ 具名载体门槛 · SF-1 体例（义务无活载体 ⇒ 静默失效） |
| sprint-2026-12 | sprint-review | **user 批准 A / B 两份 improvement**（2026-12-11）⇒ `cpptlm-tlm-unit-b7-ambiguity-implementation`（A · 去剪枝实现 + main-spec delta 四条语义 + T1~T15 判别用例 + T12 两变体）与 `cpptlm-module-group-instance-registry-fix`（B · F-14 组表覆盖 / 跨装配残留 / 失败清理误摘 + 残余闭合）**均 ✅ 已批准** ⇒ awaiting_builder = [A]（B 依赖 A 的实现面落地）；**user 授权 planner 代签 AC-2 waiver**（2026-12-11 授权 / 2026-12-12 代签落盘）⇒ waiver 记 `.rddf/improvement-approved.md`（四字段可 grep + 三条判据实测：旧全称句 main spec 内 0 命中 / 归档时 change 级 strict rc=0 / 归档前后规范化 issue 集合 118 vs 118 **逐项相等** + 与 `.ac-verdict-…-closeout.json` 的 **AC-2 = partial** 对账）⇒ ③ 的 AC-1/3/4/6/8 闭合 | 批准 A/B；授权代签（代签已如实标注授权来源，⛔ 非 user 亲笔） | ADR-X.22 Accepted 剩余门槛：V22-21（归 A）· AC-2 waiver（✅ 形式放行，⛔ 治理债 58 failed spec 仍独立存在）· 具名载体（B 已批准，⛔ 实现未开工） |
| sprint-2026-12 | sprint-review | **C `cpptlm-tlm-unit-json-assembly` 归档**（2026-12-10）⇒ `openspec/changes/archive/2026-12-10-cpptlm-tlm-unit-json-assembly/`（实现链 `75838878`→`69358b8c`）· delta 合并进 `openspec/specs/tlm-unit-assembly-surface/spec.md`（12 requirement）· **14/14 AC PASS**（verdict cache `verification_state=passed`，`codebase_commit=bb43e375`）· critic **2 轮（预算 2/2 用尽）**：第 1 轮 REJECT（1 BLOCKER = 层次 reset 未覆盖 plain `SimObject` leaf ⇒ 假契约会被冻进主 spec）→ 返工（Step 4.6 改挂全量 `object_instances` + 新增 plain-leaf 判据，变异验证必红）；第 2 轮 APPROVE_WITH_CONDITIONS（mergeable: yes，无 BLOCKER） | — | D1/D2/D3b/D4/D5/D6/B-3/B-7 落地 ⇒ **DoD-4 达成**。⚠️ 三处**口径收敛**（实现 ≠ ADR 字面，均由实测失败数所迫，已写入 design.md + 验收报告 §9）：① **B-3 作用域** = 「宿主是 TlmUnit 壳的 leaf」（字面「所有 ChStream 模块」会打断 `CC-05 ②`）；② **B-7 作用域** = 「`group:` 命中歧义名才硬错误」（字面「任何跨层同名」会打断 73 个既有用例 —— GPU 层级兄弟子树重名 `cu0`/`compute0` 是本仓惯例）⇒ **须 architect 追加 `ADR-X.22` Status Update 澄清 V22-21 / V22-18，并同步 improvement AC-11**，否则 main spec 与不可变 ADR 正面冲突；③ **D3(b) 判定点**必须在原始端点串（Step 6 端点展开恒走通配分支 ⇒ dotted 端点永不进 `src_names`）。⚠️ 评审期间发现**预存在缺陷**（与本 change 无关，归因实验：本 change 修复版 `[msix]` 2/60 挂死 vs HEAD 2/60）：`DGpuBoard::destroy` 的 `coalesce_stop_` 丢唤醒 ⇒ `coalesce_timer_` 线程永不被唤醒 ⇒ `join()` 永久阻塞（`src/tlm/gpu/dgpu_board_shell.cc`，已随本 commit 修复并单独成 commit `75838878` ⇒ **建议另立 change 追认**）。⚠️ 随附发现（⛔ 本 change 未改）：Step 6 端点展开的 `else { src_names.push_back(src_spec); }` 是死代码（修正会全局改变连接解析语义 ⇒ 超范围） |
| sprint-2026-12 | sprint-review | **F-14 全量修复载体落地 + 归档**（2026-12-13/14）⇒ `cpptlm-module-group-instance-registry-fix`（**D1/D2/D4/D5** · 装配域隔离 + 按 `(owner, generation)` 批清理 + 域层去重/诊断 + post-assembly 显式化）+ `cpptlm-module-group-unregister-delete-removal`（**D3** · `unregisterInstance` 去 `delete` + `[[deprecated]]`）**均已归档** ⇒ 决策真源 `ADR-X.24`（Proposed · 0 BLOCKER）· main spec delta 合并（`module-group-wildcard` 2 Requirement + `tlm-unit-assembly-surface` 机制括注 · **标题均未变**）· 判别用例 9 例 / 66 assertions + **4 处决定性变异必红** · 冻结面 5 路径零 diff · 5 份 `group:` 配置 `rc=0` 且 `topology.dot` 与基线逐字节同 · **witness 四选一 = `no-op`**（⇒ R7 **仍部分闭合**）· 台账 Entry **#579** · KPI **0/3 → 1/3 → 0/3** | `ADR-X.24` D1~D5 + B-7 来源粒度不变（域层冲突只诊断不升级） | **未闭合**：G-1 交接包载体错配（builder/verifier）· G-4 转 Accepted（**user**）· `V24-3` ① + `V24-8` ⑤ `DGpuBoard`（builder）· S1/S4/S8 backlog（architect 裁决维持 backlog · S1 待 user） |
| sprint-2026-12 | go-decision | 用户确认 ADR-X.19 legacy 清退方案 **A2**（只删 `TLMModule` + `FragmentBuffer`；不抽 `create_sub_transaction`、不保留 `g_sub_tid{20000}`；子事务身份统一走 `ADR-X.20` 全局 `handle`）⇒ `ADR-X.19`/`ADR-X.7` 2026-12-16 SU 落盘（oracle→critic 闭合）· improvement 按 A2 重写（15 AC）· change `cpptlm-tlm-module-legacy-cleanup` 立项（P0） | 采纳 A2（否决照旧 D2 保留第二分配器 / 保留自由函数） | 用户裁决 2026-12-16；oracle 首审 REJECT→窄复审 APPROVE；critic 首审 1 BLOCKER→复审 APPROVE_WITH_CONDITIONS（0 BLOCKER） |
| sprint-2026-12 | sprint-review | **`cpptlm-tlm-module-legacy-cleanup` 归档**（2026-12-16 · `openspec/changes/archive/2026-12-16-cpptlm-tlm-module-legacy-cleanup/`）⇒ 删 `include/core/tlm_module.hh` + `FragmentBuffer`；测试迁到 `TransactionTracker`（`A-6④` 全树无 `g_sub_tid` + 唯一分配器；`A-31③` 迁 `split_transaction`；Fix1/Fix2/Fix3 真断言保留）；`docs/ONBOARDING` / `include/core/AGENTS.md` / 5 ADR SU + SUMMARY 摘要行同步；验收 15/15 PASS（1/3 轮，报告 `.rddf/reviews/cpptlm-tlm-module-legacy-cleanup-verify.md`）；`ADR-X.20` V-14 仓级② 闭环 SU 已追加 | 采纳 A2；`g_sub_tid` B 空间退役（ADR-X.7 SU） | `[tlm_unit]` 166/1436 · Fix/T12 定向绿 · `[pcie]` 453/36777 · `[e2e]` 159/7548 · 全量 ctest 254/255 + 文档措辞修复后 `#99` 单独绿 · KPI 2/3→1/3 |
| sprint-2026-12 | sprint-review | **状态同步**：row 7 Step 7b 已实施（覆盖补全 commit `f943915f`；Step 7b 两腿 `isBound()` 守卫 + `[step7b]` 2 例）⇒ 关闭；§5.1 `ADR-X.21` 门槛行 → ✅ 已达成（2026-12-16 user Accept → Accepted）；登记 D3-β 前置的「多入向 / 单元自发事务后续 ADR」backlog | — | 见 `.rddf/reviews/tlm-unit-coverage-actions-2026-12-16.md`；follow-up 登记进 `.rddf/improvement-suggestions.md` |
| sprint-2026-12 | sprint-review | **D1 `cpptlm-tlm-unit-blueprint-contract-gate` 归档**（2026-12-16 · `openspec/changes/archive/2026-12-16-cpptlm-tlm-unit-blueprint-contract-gate/`）⇒ 共享 `validate_blueprint` 接入 `ComputeCluster`/`CepMeshInterconnect`/`ApuSoC` + 契约闸 ctest；`doc16` V16-4 已勾；spec delta 合并进 `openspec/specs/tlm-unit-assembly-surface/spec.md`（ADDED `tlm-unit-blueprint-contract`） | — | 实现 `b8687670` · 验收 `.rddf/reviews/cpptlm-tlm-unit-blueprint-contract-gate-verify.md` 4/4 AC PASS · row 13 |
| sprint-2026-12 | sprint-review | **D3-α 其余切片 `cpptlm-tlm-unit-blueprint-base-container-migration` 归档**（2026-12-16）⇒ 蓝图基座 helper（`load_blueprint` + `copy_blueprint_instances`）+ `ComputeCluster`/`CepMeshInterconnect`/`ApuSoC` 三入口迁移（行为保持、对外 ChStream 平面不变） | — | 实现 `86c1fd5f` · 验收 `.rddf/reviews/cpptlm-tlm-unit-blueprint-base-container-migration-verify.md` 4/4 AC PASS · row 14 · 现行 doc16 V16 未勾仅剩 V16-6/V16-7 |
| sprint-2026-12 | sprint-review | **D4 `cpptlm-tlm-unit-instance-port-count` 归档**（2026-12-17）⇒ 首期 5 类多端口 ChStream 实例级 `port_count` 收缩；`doc16` V16-7 已勾；`[port_count]` 6 cases / 89 assertions 绿 | — | 实现 `2cf6a781` · 验收 `.rddf/reviews/cpptlm-tlm-unit-instance-port-count-verify.md` 4/4 AC PASS · row 15 · 现行 doc16 V16 未勾仅剩 V16-6（D5） |
| sprint-2026-12 | go-decision | **D5 `cpptlm-tlm-unit-d5-blueprint-registry` 立项**（proposal 已起草；improvement 7 AC ↔ doc18 V16-6a~f；metis 1 轮） | — | doc16 §3.6 / V16-6 为现行唯一未勾 V16 判据；架构设计 doc18 v0.3（critic APPROVE_WITH_CONDITIONS · 0 BLOCKER）· row 16 |
| sprint-2026-12 | sprint-review | **D5 `cpptlm-tlm-unit-d5-blueprint-registry` 归档**（2026-12-18 · `openspec/changes/archive/2026-12-18-cpptlm-tlm-unit-d5-blueprint-registry/`）⇒ `ModuleFactory` 类型级蓝图注册表 + `CepMeshInterconnect` 解析接入 + 真实容器多实例隔离取证；verifier **7/7 AC PASS**；doc16 **V16-6 回填待 architect**（现行 V16 最后 1 条未勾）；测试覆盖审计另发现 3 处中级别 AC 边界缺口 ⇒ 另立 `cpptlm-tlm-unit-d5-blueprint-registry-test-gaps`（row 17） | — | 实现 `17fc0f71` · 验收 `.rddf/reviews/cpptlm-tlm-unit-d5-blueprint-registry-verify.md` **7/7 PASS** · row 16 |
| sprint-2026-12 | go-decision | **D5 测试缺口补齐 `cpptlm-tlm-unit-d5-blueprint-registry-test-gaps` 立项**（proposal/design/tasks/`.openspec.yaml` 已落盘；improvement **4 AC**（只需测试增量：ApuSoC 显式 topology 正控 / 非法 `template` null+object / `BlueprintGuard` 非空旧值恢复）；metis 1 轮） | — | D5 测试覆盖审计 3 处中级别 AC 边界缺口；`skip_specs: true`（契约已在 main spec `tlm-unit-blueprint-registry`）· row 17 |
| sprint-2026-12 | go-decision | **user 批准 `cpptlm-tlm-unit-d5-blueprint-registry-test-gaps`**（2026-12-18 · 4 AC · 仅测试增量 · metis 1 轮）⇒ planner 落三处（`.rddf/improvement-approved.md` + improvement `状态:` 行 + `.planner-handoff.json::proposals_ready`），入 `awaiting_builder` | — | D5 已归档（row 16）；row 17 · 待 builder P0 实施 |
| sprint-2026-12 | sprint-review | **P0 收尾（architect）**：doc16 V16-6 回填（V16 8/8）+ doc18 状态同步为已实施/已归档 + `ADR-X.18` 转 **Accepted**（判据 20/20 已勾；残余限制在 2026-12-18 SU 明示：V-9 嵌套壳 handle 子句无直接证据 / B-5 多入向 / D7-E2 自发事务 / E-4 非事务类型包 / D4 单通道单在途）+ SUMMARY/ADR 索引/真源 15/16/17/README 同步 | — | commit `ab5d6061`；oracle APPROVE（3 SHOULD_FIX + 5 NIT 已处置，见 `.rddf/reviews/ADR-X.18.md` §九）；零决策/零判据集合/零代码变更 |
| sprint-2026-12 | deferral-rationale | **M6 小债 4 项显式接受**（未修）：① `TlmUnit::tick` 未复用 `SimModule::tick`（行为等价但未走基类路径）② `narrow8/16` 抛 `std::runtime_error` 而非 `TlmUnitBoundaryError`（异常类型与全链不一致）③ `encode_external_response` 缺 payload 时静默 return（与 request 版 fail-loud 不一致）④ 4 个测试探针 virtual 未收敛到 `#ifdef CPPTLM_TESTING`（已部分收敛：`onTickCalls`/`attachChStreamLeaf` 已有守卫；其余 4 个仍暴露） | 接受理由：4 项均为非阻断小债、当前无生产影响、无回归证据；到期复核点：`2027-03-07`（= objective `review_by`）。被否掉的替代方案：本次立即开 change 修复（超 P0 收尾范围，会引入不必要实现风险）。接受人：user（2026-12-18 口头裁决）。 | DoD-6 关闭依据；F-14/F-17/F-18/F-20/Step 7b 已闭合（`f943915f` / V6 change，见 rows 7-11） |
| sprint-2026-12 | go-decision | **P5 叶子壳化试点 `cpptlm-tlm-unit-p5-leaf-shell-pilot` 立项 + user 批准**（设计 `docs/architecture/19-tlm-unit-leaf-shell-pilot-design.md` v0.2.1，oracle + critic APPROVE；improvement **8 AC** = V-P5-1~8，metis 1 轮 P0×8 已回填；2026-12-18 user 批准 ⇒ planner 落三处（`.rddf/improvement-approved.md` + improvement `状态:` 行 + `.planner-handoff.json::proposals_ready`）+ proposal 已起草；design/tasks/`.openspec.yaml`/spec delta 待 builder P0/P1，待 builder 实施） | — | doc15 §7 P5 / doc16 §5 D6 · row 18 |
| sprint-2026-12 | go-decision | **TlmUnit hardening 提案审查闭环 + user 裁决 D1~D8 按推荐 + planner 拆 4 change**（`cpptlm-tlm-unit-{reset,port-helper,consistency,spec-doc-hygiene}`；来源母提案 `.rddf/improvements/cpptlm-tlm-unit-hardening.md`（I1~I11 / AC-1~AC-9 / D1~D8；metis 1 轮 + oracle 2 轮（闭合复审）+ critic 2 轮 APPROVE · mergeable: yes）+ 拆分规格 `.rddf/roadmap/tlm-unit-hardening-change-split.md`） | D1~D8 全部采纳推荐（D1 visitor 排空 / D2 ADR-X.25 转 Accepted / D3 MemoryUnit fail-loud / D4 壳按角色收口账本 / D5 aborted_handle_+Late 丢弃 / D6 参考模块 reset=初始态+整树限定 / D7 type_id>255 fail-loud / D8 覆写 shell do_reset 并同步 AGENTS.md+LEAF-SHELL-08+doc19） | 4 份 improvement 已批准（落三处：`.rddf/improvement-approved.md` + improvement `状态:` + `.planner-handoff.json::proposals_ready`）；串行 C1→C2→C3→C4（同时刻 active ≤1）；待 builder P0 逐 change 生成 proposal；rows 19~22 |
| sprint-2026-12 | sprint-review | **P5 `cpptlm-tlm-unit-p5-leaf-shell-pilot` 归档**（2026-12-20 · 8/8 AC PASS）⇒ row 18 → ✅ 已归档；doc19 V-P5-1~8 已由 architect 回填 | — | 验收 `.rddf/reviews/cpptlm-tlm-unit-p5-leaf-shell-pilot-verify.md` |
| sprint-2026-12 | sprint-review | **C1 `cpptlm-tlm-unit-reset` 归档**（2026-12-21 · AC-1~AC-5 PASS）⇒ row 19 → ✅ 已归档 | — | 验收 `.rddf/reviews/cpptlm-tlm-unit-reset-verify.md` |
| sprint-2026-12 | sprint-review | **C2 `cpptlm-tlm-unit-port-helper` 归档**（2026-12-21 · AC-1~AC-2 PASS）⇒ row 20 → ✅ 已归档 | — | 验收 `.rddf/reviews/cpptlm-tlm-unit-port-helper-verify.md` |
| sprint-2026-12 | sprint-review | **C3 `cpptlm-tlm-unit-consistency` 归档**（2026-12-22 · AC-1~AC-2 PASS）⇒ row 21 → ✅ 已归档 | — | 验收 `.rddf/reviews/cpptlm-tlm-unit-consistency-verify.md` |
| sprint-2026-12 | sprint-review | **C4 `cpptlm-tlm-unit-spec-doc-hygiene` 归档**（2026-12-22 · AC-1~AC-4 PASS）⇒ row 22 → ✅ 已归档 | — | 验收 `.rddf/reviews/cpptlm-tlm-unit-spec-doc-hygiene-verify.md` |
| sprint-2026-12 | sprint-review | **architect 批次 1 文档/判据回填落地**（2026-12-22 commit `81b1c5af`）：ADR-X-SUMMARY v9（补 X.24/X.25、纠正 X.18~X.23 状态）+ doc02/15/16/17/19/20/README + ADR-X.25 Verification `[x]` + doc19 V-P5 `[x]`；未清项（spec/doc/guide/AGENTS/状态）转新 objective 跟踪 | — | 审计发现批次 2/3 留待 `obj-tlm-unit-audit-closeout` |
| sprint-2026-12 | sprint-review | **本 objective 收口**（2026-12-22 · planner）：DoD-1b 达成（Debug+ASan 全量 0 ASan 错误 / LSan = 基线；`~[vram_ctrl]` 已知测试侧排除项）⇒ DoD-1a/1b/2/3/4/5/6 全满足（G4）⇒ `status: completed` | — | 后续立项移交 `obj-tlm-unit-audit-closeout` |

---

## 12. 状态更新协议

**谁写**：`rdd-planner`（唯一写入方）。其他角色发现状态不一致 ⇒ 报告并交 planner，⛔ 不手改本文件。

**双写者先例说明**：`improvement-suggestions.md:47` 记载过「builder 补登」的先例（当时 planner 写集不含该文件）。**本文件不适用** —— `.rddf/roadmap/**` 恒在 planner 写集内 ⇒ 无该例外。

**何时写**（任一触发）：

1. 一个 change 的 `openspec/changes/<name>/` 从 active 变为 archived（或反之）
2. 一个 ADR 的 `## Status` 变化（Proposed → Accepted / Rejected）
3. 一个 improvement 的 `状态:` 字段变化
4. 推进顺序 / 依赖约束变化
5. **某条判据的勾选数变化**（如 X.18 15/20 → 16/20）
6. **出现新的「已登记未纳入」义务**（如 M4/M5/M6 类移出、新 F-xx backlog）
7. **verdict 报告出现确认缺陷**（如 `core-consolidation-verify` 的 A-1/A-2 类）
8. **某行被另一行覆盖而关闭**（B-9 被 D3b 覆盖的情形 ⇒ 记 `scope-change`）

**写什么**（四步，缺一不可）：

1. §5 状态跟踪表 / §5.2 / §5.3 的对应行
2. §11 台账追加一行（⛔ 不改旧行）
3. 对应 `.rddf/improvements/<name>.md` 的 `状态:` 字段
4. 若涉 ADR ⇒ 提示 architect 追加该 ADR 的 `## Status Update`（planner 不写 ADR）

**一致性校验**（每次写后跑；四条各自能判，⛔ 无一条是「恒真」）：

```bash
# 1) 已立项集合 ↔ 目录（只比「🟢 已立项 / 🔵 实施中」，不比「待立项」）
ls openspec/changes/ | grep -v archive
#    期望 = §5 中状态 ∈ {🟢 已立项, 🔵 实施中} 的条目名（当前应为空）

# 2) 已归档集合 ↔ 表（按名字逐条核，⛔ 不用 grep -i tlm —— C1 名不含 tlm）
for n in cpptlm-tlm-unit-kernel cpptlm-tlm-unit-poc cpptlm-tlm-unit-subtopology cpptlm-tlm-unit-core-consolidation; do
  ls -d openspec/changes/archive/*-"$n" >/dev/null 2>&1 || echo "MISSING $n"
done

# 3) 证据指针存在性（防「假精确」；只取反引号内路径，让 ls 展开 glob）
grep -oE '`[^`]*(\.rddf|openspec|docs)/[^`]*`' .rddf/roadmap/objectives/obj-tlm-unit-assembly.md \
  | tr -d '`' | sed 's/[:#].*$//' | sort -u | while read p; do
  ls -d $p >/dev/null 2>&1 || echo "DANGLING $p"
done

# 4) §3.1 ADR 状态 ↔ ADR 实况
python3 scripts/docs/gen_adr_index.py --check && grep -E 'ADR-X\.(18|19|20|21|22|23)-' docs/adr/README.md | grep -cE '🟢 Proposed|✅ Accepted'
```

**到期动作**（`review_by` = 2027-03-07 前）：§11 追加 `sprint-review` 行 + 重跑上述 4 条校验 + 输出「§5 ↔ 磁盘 ↔ 证据指针」差异清单；差异非空 ⇒ 逐条修正后再追加一行记录（⛔ 不得静默改）。
