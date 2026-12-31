# 已批准 improvement 台账（planner 写集）

> **写入方**：planner（唯一）· **体例**：append-only（追加，不改写旧条目）。
> **用途**：登记「已批准」状态 + **post-hoc waiver 记录**（AC-2 waiver 的正式载体）。

## AC-2 waiver 记录（`ADR-X.22` 收口 · `cpptlm-tlm-unit-assembly-surface`）

| 字段 | 值 |
|---|---|
| **授权人** | `user`（2026-12-11 会话内明确「授权 planner 代签」） |
| **日期** | 2026-12-11（**授权日**；实测与落盘日 = 2026-12-12） |
| **授权形式** | **user 授权 planner 代签**（会话内明示；⛔ 非 user 亲笔签署文本，故本记录**如实标注为代签**并保留授权来源可追溯） |
| **授权来源** | 2026-12-11 会话：user 指令「授权 planner 代签」（同会话 user 指令「push / 批准 / 授权 planner 代签」）（对应 `cpptlm-tlm-unit-v22-residual-governance` 的 AC-1「授权人 = user，或 planner 经 user 授权代签 ⇒ 须记授权来源」） |
| **waiver 对象** | `ADR-X.22` 收口载体 `cpptlm-tlm-unit-assembly-v22-closeout` 的 improvement AC-2 —— 其字面要求「`openspec validate --specs --strict` = valid」在**仓库既有状态**下**不可满足**（58 个 failed spec 的 WARNING 全部跨 spec 既有，非本 change 引入）⇒ 以本记录代签该一条 |
| **三条判据口径** | ① **旧全称句 0 命中**（口径：**main spec 内**；⛔ 归档 delta / proposal 保留旧句属 openspec 标准做法，不纳入该判据）· ② **change 级 strict validation 有效**（口径：**归档时**对 `cpptlm-tlm-unit-assembly-v22-closeout` 执行；⚠️ 归档件已不在 active 集 ⇒ 当前不可复现 ⇒ 引用归档时记录 + 当前 `--changes --strict` 无对象）· ③ **归档前后规范化 issue 集合逐项相等**（⛔ 非仅比计数；规范化键 = `spec` / `level` / `path` / `message`，⛔ 不含 `line` —— 行号随正文改写位移，issue 本身不变） |

### 三条判据的实测结果（代签前的取证，非事后追认）

| 判据 | 命令 / 口径 | 实测结果 | 结论 |
|---|---|---|---|
| ① 旧全称句 0 命中 | `grep -c '同一装配内跨层同名实例 SHALL 为硬错误' openspec/specs/tlm-unit-assembly-surface/spec.md` | **0**（当前 main spec）；基线 `git show bcbe13a4:…` 处 **1** ⇒ 确证基线为**归档前树** | ✅ |
| ② change 级 strict 有效 | 归档时 `openspec validate cpptlm-tlm-unit-assembly-v22-closeout --strict` | **rc=0（valid）**，记录见 `.rddf/reviews/cpptlm-tlm-unit-assembly-v22-closeout-handoff.md:111`；当前 `openspec validate --changes --strict` ⇒ *No items found to validate*（rc=0，**无 active change** ⇒ 无新增 change 级失败面） | ✅（附复现限制说明） |
| ③ 逐项 issue 集合相等 | 基线树 `git worktree add --detach <tmp> bcbe13a4` ⇒ `openspec validate --specs --strict --json`；当前树同命令 ⇒ 规范化 + 排序 + `diff` | **全仓**：基线 **118** 条 / 当前 **118** 条 ⇒ **逐项相等 = True**；**本 spec**：基线 **1** 条 / 当前 **1** 条 ⇒ **逐项相等 = True** | ✅ |

### 本 spec 的规范化 issue 集合（基线 ≡ 当前，内嵌快照）

```json
[
 {
  "level": "WARNING",
  "message": "Purpose section is still a placeholder rather than a Purpose anyone wrote (the sentence `openspec archive` writes for a new capability, or a `TBD`/`TODO` marker left in its place). Replace it with what this capability is for, editing the main spec directly: a `## Purpose` in a delta is read only when the capability is created, so it cannot replace this one.",
  "path": "overview",
  "spec": "tlm-unit-assembly-surface"
 }
]
```

### 基线快照的可复算 recipe（第三方可独立复算）

```bash
# 1) 重建归档前树（基线 = 归档提交 7d35b8b8 的父提交）
git worktree add --detach /tmp/base-wt bcbe13a4
# 2) 两侧各取 issue 集合（注意 rc=1 是既有状态，非失败）
( cd /tmp/base-wt && openspec validate --specs --strict --json > base.json )   # rc=1
openspec validate --specs --strict --json > cur.json                          # rc=1
# 3) 规范化（键 = spec/level/path/message，⛔ 不含 line）后排序 ⇒ 逐项 diff
#    本 spec：1 vs 1 相等；全仓：118 vs 118 相等
# 4) 清理
git worktree remove /tmp/base-wt
```

### 与已判 passed 的 verdict 对账（AC-3）

| 项 | 值 |
|---|---|
| 对账对象 | `.rddf/state/verifier/.ac-verdict-cpptlm-tlm-unit-assembly-v22-closeout.json` |
| 该 verdict 的状态 | `verification_state: passed` · `failed_acs: []` · `codebase_commit: 693a7147` |
| 关键细节 | 其中 **AC-2 的 `status = "partial"`**（理由：AC-2 是 **post-archive** 判据 ⇒ 归档前 main spec 尚未被替换 ⇒ 字面未满足；其可判定形式已由 scratch 副本的真实归档预演取证） |
| 对账结论 | **本 waiver 覆盖的正是该条 `partial`** ⇒ 它把「partial 的字面形式」桥接为「可复算的三条判据形式」（旧全称句 0 命中 / change 级 strict 有效 / 逐项 issue 集合相等）⇒ **不改动**该 verdict 的 `passed` 结论，也不豁免任何 error 级 issue |

### 授权范围与边界

- **本 waiver 仅覆盖** AC-2 的**字面形式**（`--specs --strict` 全仓 valid）一条；⛔ **不**覆盖任何判据的实质内容、⛔ **不**豁免 `--changes --strict`、⛔ **不**豁免任何 error 级 issue。
- ⚠️ **既有治理债不因本 waiver 消失**：58 个 failed spec 的 WARNING（46 Purpose 占位 + 其余 Requirement 过长等）仍为**独立治理债**（归 `cpptlm-spec-purpose-*` 轨）⇒ 本 waiver 是**归档门的形式放行**，⛔ 不是「仓已 clean」。
- ⛔ **不构成** `ADR-X.22` 转 `Accepted` 的授权：其剩余门槛（V22-21 闭合 + 具名载体实现 + 本 waiver 之外的用户裁决）原样保留。
- ⛔ **不得**由 architect 单方面追认（`cpptlm-tlm-unit-v22-residual-governance` AC-1 明文）⇒ 本记录的授权来源链（user 会话授权 → planner 代签）可追溯。

### 后续承接

- ③ 的 AC-3（本 spec 自身 strict-valid）**仍未闭合**（本 spec 唯一 issue = Purpose 占位 WARNING ⇒ `--specs --strict` 下本 spec 仍 rc=1）⇒ 归 `cpptlm-spec-purpose-*` 轨，⛔ 不在本 waiver 覆盖范围。
- 交接包（`.rddf/reviews/<change>-handoff.md`）属 builder/verifier 写面（⛔ planner 不可写）⇒ 上表的取证结论由 planner 落在此文件 + ③ 的 improvement 内，**交接包补写**归 builder（登记于 `cpptlm-tlm-unit-v22-residual-governance` 的交办项）。

## 已批准提案

> 表体例固定为 **4 列**（提案链接 / 优先级 / 批准时间 / 备注），且须置于 `## 已批准提案` 段内 —— `_lib/parse_approved.py` 按该标题 + 该列序识别（⛔ 改列序或改表头会让 `rddf status` 静默读不到）。

| 提案 | 优先级 | 批准时间 | 备注 |
|---|---|---|---|
| [cpptlm-src-coverage-gap](improvements/cpptlm-src-coverage-gap.md) | P1 | 2026-12-26 | phase-12 · objective-cpptlm-health-remediation · W2 · user 会话指令批准 |
| [cpptlm-baseline-and-governance-sync](improvements/cpptlm-baseline-and-governance-sync.md) | P2 | 2026-12-26 | phase-12 · objective-cpptlm-health-remediation · W3 · user 会话指令批准 |
| [cpptlm-deadcode-and-naming-clarity](improvements/cpptlm-deadcode-and-naming-clarity.md) | P2 | 2026-12-26 | phase-12 · objective-cpptlm-health-remediation · W3 · user 会话指令批准 |
| [cpptlm-module-factory-decomposition](improvements/cpptlm-module-factory-decomposition.md) | P2 | 2026-12-26 | phase-12 · objective-cpptlm-health-remediation · W3 · user 会话指令批准 |

### 批准详情（2026-12-15 · `module-group-and-gates` 会话）

> **授权人**：`user` · **批准形式**：会话内明确裁决（「两份都批准」）· ⛔ 非代签
> **落点三处**（缺一不算批准）：本节 + 各 improvement 的 `状态:` 行 + `.rddf/state/.planner-handoff.json::proposals_ready`

#### `cpptlm-tlm-unit-ppr18-two-bucket-cycle-report`（P1 · bugfix）

| 字段 | 值 |
|---|---|
| **架构依据** | `ADR-X.22` PPR-18 判据原文（2026-12-09 SU 方向裁定 = **按规范改实现**，⛔ 非收窄规范） |
| **起草 / 审查** | 2026-12-09 planner 起草 · metis 1 轮（N1–N11 全处置，见其 `## metis 结论`） |
| **AC** | 7 条（AC-1 = 决定性计数 + 两桶都报；AC-5④ = 失败后实例表未提交；AC-7 = DC-B9 重新武装） |
| **范围边界** | Out Scope 明令：不改 `detect_cycle` 签名/语义、不枚举同向全部环、不改 `fail_hard` 语义、不改规范 · **无 spec delta** |
| **影响面（实测）** | `src/core/module_factory.cc:2374-2384`（两桶循环，首环即 `return false`）· `test/test_tlm_unit_directional_cycle.cc:279`（`DC-B9` tripwire） |
| **前置** | 无（零依赖，可立即立项） |
| **批准日期** | 2026-12-15 |

#### `cpptlm-tlm-unit-d7-unfreeze-pcie-endpoint-ip`（P2 · refactor）

| 字段 | 值 |
|---|---|
| **架构依据** | `ADR-X.20` D7（冻结范围）+ 2026-12-09 SU（`V-10` 子项 B = PENDING，`owner` 指向本载体） |
| **起草 / 审查** | 2026-12-09 planner 起草 · metis 1 轮（N1–N14 全处置，其中 N3 / N4 为 P0 级修正） |
| **AC** | 8 条（AC-1 = 假绿根治三条可机判；AC-3 = A-13 同批解冻且正控未丢；AC-4 = 替代判据含声明面） |
| **范围边界** | 只放开 `include/tlm/pcie/pcie_endpoint_ip.hh`；⛔ 不放开 `pcie_display_device.hh` / `pcie_bundles_tlm.hh`；⛔ 不改 `simulate_instantiate` 签名 · **无 spec delta**（IC5 删项 = 对齐 `cep-core-contracts:163`） |
| **影响面（实测）** | `test_cep_module_factory_seam.cc:133-136`（3 条 bogus）· `test_cep_engine_and_numbering_contract.cc:230-231`（2 条）· `test_tlm_unit_kernel.cc:816`（A-13） |
| **⚠️ 硬前置（AC-6）** | 两份文档 amendment 须在**本载体实施之前**落盘：① `ADR-X.22` 的 V22-20 路径集 `5 → 4`（architect 追加 `## Status Update`）② `json-assembly` improvement 的 AC-12「真实 5 路径」→「4 路径」（planner 改）。⛔ 与 C（json-assembly）无强制序 |
| **批准日期** | 2026-12-15（批准 ≠ 前置已就绪；立项前须核对 AC-6） |

#### `cep-ssp-l3-judgeability`（P1 · feature · P1-1 的关键路径）

| 字段 | 值 |
|---|---|
| **架构依据** | `ADR-CEP-06` SU#13（判定面）· `ADR-CEP-24` SU#9（V-24-19 ③ 产出侧）· objective `obj-cep-ssp-driven-pipeline` §4.5（SYN-4 的 **S2**；S1 `cep-ssp-l3-wiring` 已归档） |
| **起草 / 审查** | 2026-12-01 planner 起草 · metis 1 轮已处置（含「两条五步链」结论） |
| **AC** | 27 条（含 `cep_e2e_reconcile_check` 的 T5.6 / AC-17 正解） |
| **spec delta** | **有**：`cep-ssp-runtime` added · `cep-core-contracts` modified · `cep-ssp-e2e-demo` modified（落点 = `openspec/changes/cep-ssp-l3-judgeability/specs/**`） |
| **⚠️ 实施约束** | 7 件冻结面（`experimental/metrics.schema.json` + `tools/{render_report,run_sweep,ab_compare}.py` + 3 个 `openspec/specs/cep-*`）⇒ 若 T5.3/T5.4 触面，须 `cep_freeze_check.sh --update --authorized-by "Entry #N"` **两次、各自 commit**；⛔ 不能只做 T5.6（依赖 T5.1–T5.4）；`ssp_l3_run.sh --run` 撞 `SSPL3-04` 覆盖保护 ⇒ 先 `--out /tmp/...` 再替换 |
| **批准日期** | 2026-12-15（user：「批准（推荐）」· 理由 = G-E 的唯一正解入口） |

### 批准详情（2026-12-18 · planner 会话）

> **授权人**：`user` · **批准形式**：会话内明确答复（「批准，请进入下一步」）· ⛔ 非代签
> **落点三处**（缺一不算批准）：本节 + 各 improvement 的 `状态:` 行 + `.rddf/state/.planner-handoff.json::proposals_ready`

#### `cpptlm-tlm-unit-d5-blueprint-registry-test-gaps`（P1 · feature · D5 测试缺口补齐）

| 字段 | 值 |
|---|---|
| **架构依据** | doc16 §3.6 / §7 **V16-6**（前置 D5 `cpptlm-tlm-unit-d5-blueprint-registry` 已归档 2026-12-18 · 7/7 AC PASS）· main spec `tlm-unit-blueprint-registry` BLUEPRINT-REGISTRY-02/06 |
| **起草 / 审查** | 2026-12-18 planner 起草 · metis 1 轮已处置（P0×4 采纳入 AC-1~AC-4；design/tasks 落点转交 builder P0/P1，见 improvement `## metis 结论`） |
| **AC** | 4 条（AC-1 ApuSoC 显式 topology 正控 · AC-2 非法 `template` null/object · AC-3 `BlueprintGuard` 非空旧值恢复 · AC-4 测试与交付卫生） |
| **范围边界** | 仅 `test/test_tlm_unit_blueprint_registry.cc` 测试增量；⛔ 不改 `include/**` / `src/**` / main spec（`skip_specs: true`）/ 已归档 D5 产物 |
| **前置** | D5 已归档（2026-12-18）；无其它前置 |
| **批准日期** | 2026-12-18 |

### 批准详情（2026-12-18 · planner 会话 · P5 叶子壳化试点）

> **授权人**：`user` · **批准形式**：会话内 question 明确答复（「批准立项」）· ⛔ 非代签
> **落点三处**（缺一不算批准）：本节 + improvement 的 `状态:` 行 + `.rddf/state/.planner-handoff.json::proposals_ready`

#### `cpptlm-tlm-unit-p5-leaf-shell-pilot`（P1 · feature · P5 叶子壳化试点 / D6 首切片）

| 字段 | 值 |
|---|---|
| **架构依据** | doc15 §7 P5 + doc16 §3.1 / §5 D6 · `docs/architecture/19-tlm-unit-leaf-shell-pilot-design.md`（v0.2.1 Draft，已审：oracle 复审 APPROVE + critic arch APPROVE，0 BLOCKER）· `.rddf/reviews/19-tlm-unit-leaf-shell-pilot-design.md` |
| **起草 / 审查** | 2026-12-18 planner 起草 · metis 1 轮已处置（P0×8 全部采纳入 AC-1~AC-8；P1×4 / P2×3 逐条处置，见 improvement `## metis 结论`） |
| **AC** | 8 条（AC-1 真实 `CacheTLM` 往返 + spy 逐字段变异 / AC-2 payload 边界 fail-loud + 账本零残留 / AC-3 Bundle 不越壳声明期 / AC-4 连接期 Step 7c 兜底独立变异 / AC-5 单在途边界 / AC-6 装配形态与示例配置 / AC-7 零回归 + 约束可机判 / AC-8 契约与文档同步） |
| **范围边界** | 壳侧 payload 映射 + `Packet::cmd` 还原（helper 全在壳侧，`tlm_unit_codec.hh` 方案 A 零 diff）· 装配期 Bundle 不越壳守卫两落点 · `configs/tlm_unit_packet_shell.json` 删 `outputs`（不换叶）+ 新增 `configs/tlm_unit_leaf_shell_pilot.json` · spec delta 落 `tlm-unit-leaf-shell` + `ADR-X.22` SU；⛔ 不含 P6 / D3-β / NICTLM / 多入向 / 自发事务 / 新 extension / 改叶业务行为 / 改 guard API |
| **前置** | D2 Packet 边界硬化已落地；`ADR-X.18/20/21/22` Accepted；无未闭前置 |
| **批准日期** | 2026-12-18 |

### 批准详情（2026-12-28 · Stream Bundle 叶子层首刀）

> **授权人**：`user` · **批准形式**：用户指令「切planner 立 OpenSpec change」（2026-12-28）· ⛔ 非代签
> **落点三处**（缺一不算批准）：本节 + improvement `状态:` 行 + `.rddf/state/.planner-handoff.json::proposals_ready`

#### `cpptlm-tlm-unit-stream-bundle-leaf`（P1 · feature · CppHDL MemMapped 5 流首刀）

| 字段 | 值 |
|---|---|
| **架构依据** | `docs/adr/ADR-X.26-stream-bundle-leaf-layer.md`（Proposed · oracle → critic 双审 · 0 BLOCKER）· `docs/architecture/21-stream-bundle-leaf-design.md`（v0.2）· `ADR-X.17/20/21/22/23/25` · CppHDL@af302f192a70f7c053e3c5d8d21591abec952246 |
| **起草 / 审查** | 2026-12-28 planner 起草 · metis 1 轮已回填（P0×6 + P1×8 全采纳，见 improvement `## metis 结论`） |
| **AC** | 14 条（AC-1/2/3/4/5、AC-6a~6e、AC-7、AC-8、AC-9a/9b；映射 ADR-X.26 V26-1~V26-14） |
| **范围边界** | 首刀 = 5 个 TLM MemMapped Bundle + L1/L2/L3 叶子（`StreamBundleLeafBase`/`MemMappedSlaveLeafBase`/`MemMappedRamLeaf`）+ `MemMappedBackend` 组合（behavioral/cpphdl）+ CppHdlBackend PIMPL + 独立 CMake 开关/双 target/独立测试可执行文件 + 直连夹具/逐拍差分/黑盒 RAM；无 spec delta；⛔ 不含 MemMapped `TlmUnit` 壳、JSON `connections[]` 流接线、stream-set adapter、多 outstanding、exposed 流端口、`direct_we`/`wr_obs_*` 公开 API、宽度参数化、8 参考模块提升、生产 `ModuleFactory`/`param_admission` 准入、`tlm_legacy`/`core`/`framework` 既有文件改动 |
| **前置** | ADR-X.26 双审完成（Proposed）；CppHDL @af302f19 工作树干净且 `build/libcpphdl.a` 存在（AC-9a 复核）；无未闭前置 |
| **落点** | 待 builder P0 生成 `openspec/changes/cpptlm-tlm-unit-stream-bundle-leaf/proposal.md`（增强层路径下 planner 不手写 proposal；change 目录先建） |
| **批准日期** | 2026-12-28 |

## 裁决记录（非 improvement 批准）

### 归档基线（`scripts/test/archive_verify_baseline.txt` · 2026-12-15 user 裁决）

| 字段 | 值 |
|---|---|
| **裁决** | **① force-add 11 个未跟踪归档目录 + 基线 `47 → 64`** |
| **口径修正（handoff 原文）** | handoff P1-3 写「force-add 11 并 47→**53**」，与脚本求值条件 `checked > baseline`（`archive_verify_check.sh:165`）冲突：force-add 后 tracked 变 64，基线仍 53 ⇒ 告警不消 ⇒ 按 user 裁决取 **64** |
| **实测（2026-12-15 · 仓根）** | 磁盘归档 199 / git 跟踪 87；按封存边界 `2026-11-12` 过滤后 **磁盘 64 / 跟踪 53 / 基线 47** ⇒ 11 个未跟踪（`2026-11-30-cep-ssp-l3-wiring` … `2026-12-14-cpptlm-module-group-assembly-failure-rollback`） |
| **执行方** | **builder**（`scripts/test/**` 与 git index 均不在 planner 写集） |
| **完成判据** | 干净 worktree（`git worktree add /tmp/opencode/fresh HEAD`）上 `archive_verify_check` + `cep_registry_baseline_check` **双 rc=0**，且 `archive_verify_check` 输出**无**「扫面 > 基线」告警 |
| **⛔ handoff 原「禁止基线升到 64」条已失效** | 其前提是「11 个目录未入库 ⇒ CI 看不到 64」；本裁决以 force-add 消除该前提 ⇒ 基线 64 才是 CI 可见数。⛔ 仍禁止基线取 **199**（全量磁盘数）或任何 CI 不可见值 |

## 2026-12-19 · TlmUnit 通用基础设施拆 6 change（user 条件授权 · metis→critic APPROVE）

> **授权人**：`user` · **批准形式**：用户指令「切planner 拆 change, 并用metis->critic审查通过后实施」——审查通过即批准实施 · ⛔ 非代签
> **落点三处**：本节 + 各 improvement `状态:` 行 + `.rddf/state/.planner-handoff.json::proposals_ready`

| Improvement | 优先级 | 来源 | 审查 |
|---|---|---|---|
| cpptlm-tlm-unit-general-resolver | P1 | ADR-X.25 D25-2/D25-4（V25-2/V25-3/V25-7） | metis 1 轮 + critic 2 轮 APPROVE |
| cpptlm-tlm-unit-root-cycle-detection | P1 | ADR-X.25 D25-4（V25-7） | 同上 |
| cpptlm-tlm-unit-txn-runtime | P1 | ADR-X.25 D25-3/D25-6（V25-4/5/6/10） | 同上 |
| cpptlm-tlm-unit-blueprint-base | P1 | ADR-X.25 D25-5（V25-8） | 同上 |
| cpptlm-tlm-unit-typical-modules | P1 | ADR-X.25 V25-1/V25-11~15 | 同上 |
| cpptlm-tlm-unit-e2e-scenarios | P1 | ADR-X.25 V25-16~18/V25-9~10 | 同上 |

- 拆分规格：`.rddf/roadmap/tlm-unit-general-infrastructure-change-split.md`
- 前置：`cpptlm-tlm-unit-p5-leaf-shell-pilot` 先实施并归档（共享文件串行清单见 split §1）

## 2026-12-21 · TlmUnit hardening 拆 4 change（user 裁决 D1~D8 按推荐 · metis→oracle→critic APPROVE）

> **授权人**：`user` · **批准形式**：用户指令「D1~D8 按你推荐裁决，切planner推进实施」—— D1~D8 全部采纳推荐；⛔ 非代签
> **落点三处**：本节 + 各 improvement `状态:` 行 + `.rddf/state/.planner-handoff.json::proposals_ready`
> **来源母提案**：`.rddf/improvements/cpptlm-tlm-unit-hardening.md`（I1~I11 / AC-1~AC-9 / D1~D8；审查链 metis 1 轮 + oracle 2 轮（最终闭合）+ critic 2 轮 APPROVE · mergeable: yes）
> **拆分规格**：`.rddf/roadmap/tlm-unit-hardening-change-split.md`

| Improvement | 优先级 | 来源 | 审查 |
|---|---|---|---|
| cpptlm-tlm-unit-reset | P1 | hardening C1 / I1~I3（reset 完整性） | metis 1 轮 + oracle 2 轮 + critic 2 轮 APPROVE |
| cpptlm-tlm-unit-port-helper | P1 | hardening C2 / I4（端口声明 helper） | 同上 |
| cpptlm-tlm-unit-consistency | P1 | hardening C3 / I5~I7（一致性） | 同上 |
| cpptlm-tlm-unit-spec-doc-hygiene | P1 | hardening C4 / I8~I11（规格/文档/卫生） | 同上 |

- 执行顺序：C1 → C2 → C3 → C4（串行；共享 `tlm_unit.hh`/端口头/examples/guide；同时刻 active ≤1，满足 ≤3 KPI）。
- 待 builder P0 逐 change 生成 `openspec/changes/<name>/proposal.md`（增强层路径下 planner 不手写 proposal）。

## 2026-12-22 · TlmUnit 审计收口 CL-1（user 批准 · metis 1 轮已回填；2026-12-23 已归档）

> **授权人**：`user` · **批准形式**：用户指令「批准」（2026-12-22）—— 批准 CL-1 improvement 进入 rdd-builder P0；⛔ 非代签
> **落点三处**：本节 + improvement `状态:` 行 + `.rddf/state/.planner-handoff.json::proposals_ready`（归档后已清理）
> **来源**：2026-12-22 TlmUnit 全量审计残余 A1~A4；objective `.rddf/roadmap/objectives/obj-tlm-unit-audit-closeout.md` §5 row 1

| Improvement | 优先级 | 来源 | 审查 |
|---|---|---|---|
| cpptlm-tlm-unit-spec-and-test-alignment | P1 · ✅ 已归档（2026-12-23） | 审计 A1~A4（spec strict 收敛 + Purpose 过期引用 + V17-13 假通过测试） | metis 1 轮已回填（`## metis 结论`：P0×6 全采纳） |

- 执行顺序：本 objective CL-1 → CL-2 → CL-3 串行（同时刻 active ≤1）。
- CL-1 已归档（`2026-12-23-cpptlm-tlm-unit-spec-and-test-alignment`；AC-1~AC-6 PASS；`.rddf/reviews/cpptlm-tlm-unit-spec-and-test-alignment-verify.md`）。
- D4（doc17 V17-17 / V17-21）尚未裁决，⛔ 不阻塞 CL-1。

## 2026-12-23 · TlmUnit 审计收口 CL-2 / CL-3（user 批准 · metis 1 轮已回填）

> **授权人**：`user` · **批准形式**：用户指令「批准」（2026-12-23）—— 批准 CL-2 / CL-3 improvement 进入 rdd-builder P0；⛔ 非代签
> **落点三处**：本节 + improvement `状态:` 行 + `.rddf/state/.planner-handoff.json::proposals_ready`
> **来源**：2026-12-22 TlmUnit 全量审计残余 D1 / B6~B10 + D2；objective `.rddf/roadmap/objectives/obj-tlm-unit-audit-closeout.md` §5 row 2 / row 3

| Improvement | 优先级 | 来源 | 审查 |
|---|---|---|---|
| cpptlm-tlm-unit-nested-port-error-path | P1 · ✅ 已归档（2026-12-23） | 审计 D1（嵌套 TlmUnit 端口层错误名取装配路径） | metis 1 轮已回填（`## metis 结论`：P0×4 + P1×4 全采纳） |
| cpptlm-tlm-unit-doc-guide-agents-sync | P2 · ✅ 已归档（2026-12-23） | 审计 B6~B10 + D2（docs/guide + AGENTS + ONBOARDING + format） | metis 1 轮已回填（`## metis 结论`：P0×5 + P1×6 全采纳） |

- 执行顺序：CL-2 先行 → CL-3 串行（同时刻 active ≤1，满足 ≤3 KPI）。
- CL-2 已归档（`2026-12-23-cpptlm-tlm-unit-nested-port-error-path`；AC-1~AC-5 PASS；`.rddf/reviews/cpptlm-tlm-unit-nested-port-error-path-verify.md`）。
- CL-3 已归档（`2026-12-23-cpptlm-tlm-unit-doc-guide-agents-sync`；AC-1~AC-6 PASS；`.rddf/reviews/cpptlm-tlm-unit-doc-guide-agents-sync-verify.md`）。
- D4（doc17 V17-17 / V17-21）= `deferral-rationale`（user 2026-12-23 裁决；objective §11 落盘），⛔ 不阻塞 CL-2/CL-3。

## 2026-12-30 · Stream Bundle 叶子层通用化（user 批准方案 A · metis 1 轮已回填）

> **授权人**：`user` · **批准形式**：用户指令「批准方案 A, 但是要记录后续可能的通用 variadic 槽模板 / pack_words， 多接口聚合 / proto 族接入的可能性，或留后续继续调研提案」（2026-12-30）—— 批准进入 rdd-builder P0；⛔ 非代签
> **落点三处**：本节 + improvement `状态:` 行 + `.rddf/state/.planner-handoff.json::proposals_ready`

### `cpptlm-tlm-unit-stream-bundle-leaf-generalization`（P2 · feature · 业务接口 Bundle + CppHDL 桥接 + RegBlock 第二真实组件）

| 字段 | 值 |
|---|---|
| **架构依据** | `docs/adr/ADR-X.27-business-interface-bundle-and-cpphdl-bridge.md`（Proposed · oracle → critic 双审 APPROVE · 0 BLOCKER · `.rddf/reviews/ADR-X.27.md`）· `ADR-X.26` D26-8(d) 移交与 D26-7 scoped 更新 · `ADR-X.25` D25-1/D25-6 · `ADR-X.20` D2/D9 · `ADR-X.21` D3b · `docs/architecture/21-stream-bundle-leaf-design.md` §9.1 `EXT-AC-1~6` |
| **起草 / 审查** | 2026-12-30 planner 起草 · 用户批准方案 A · metis 1 轮已回填（`## metis 结论`；P0/P1/P2 逐项处置，含后续候选登记） |
| **AC** | 8 条（AC-1~AC-8；映射 ADR-X.27 V27-1~V27-8 与 `EXT-AC-1~6`） |
| **范围边界** | 方案 A 首里程碑：业务接口 Bundle 三层契约（POD payload + 编译期 `Dir`/`Role` 视图 + wire 位布局）+ 桥帮助层 + 真实 `ChMemMappedRegBlock` E2E + `MemMappedRegBlockBackend` + D2 canonical 对齐 + C2 C++23 探针；无 spec delta；⛔ 不含通用 variadic 槽模板 / `pack_words` / >64-bit multi-word / 多接口聚合 / proto 族（已登记 backlog 候选，builder 不得实现）/ 运行期端口描述符 / JSON `connections[]` / `TlmUnit` 壳 / 生产 `param_admission` / 改动冻结首刀与 5 个既有 struct 布局 |
| **后续候选** | 通用 variadic 槽模板、`pack_words`/`>64-bit`、多接口聚合、proto 族、跨进程 ABI/`layout_id` 均登记在 improvement「后续调研 / 提案候选」并附重开触发；不占本 change scope |
| **前置** | ADR-X.27 双审完成（Proposed）；`ADR-X.26` SU / doc21 §9.1 指针已由 architect 前置；CppHDL 锚点 `7360bdd77601e1aa3b87b20aa7711ee8e4faa54b`（实施前按 AC-8 固化 baseline-snapshot） |
| **落点** | 已归档：`openspec/changes/archive/2026-12-30-cpptlm-tlm-unit-stream-bundle-leaf-generalization/`（归档 commit `d66816a4`） |
| **批准日期** | 2026-12-30 |

## 2026-12-30 · RegBlock 寄存器描述单一真源（user 批准进入 · metis 1 轮已回填）

> **授权人**：`user` · **批准形式**：用户指令「切builder批准进入」（2026-12-30）—— 批准进入 rdd-builder P0；⛔ 非代签
> **落点三处**：本节 + improvement `状态:` 行 + `.rddf/state/.planner-handoff.json::proposals_ready/awaiting_builder`

### `cpptlm-tlm-unit-regblock-spec-single-source`（P2 · feature · RegBlock spec 单一真源 + 生成纯 C++ 表）

| 字段 | 值 |
|---|---|
| **架构依据** | `docs/adr/ADR-X.28-regblock-spec-single-source-generated-table.md`（v0.3 · Proposed · oracle 2 轮 → critic arch 档 APPROVE_WITH_CONDITIONS · 0 BLOCKER · `.rddf/reviews/ADR-X.28.md`）；`ADR-X.27` D27-3 其余条款保持有效 |
| **起草 / 审查** | 2026-12-30 planner 起草 · metis 1 轮已回填（`## metis 结论`；15 项全采纳，含 `add_test` 注册位置修正 / 基线减法 / 生成器变异 seam / 链接面机判） · user 批准进入 P0 |
| **AC** | 8 条（AC-1~AC-8；映射 ADR-X.28 V28-1~V28-8 并做可执行化增补） |
| **范围边界** | 仅 MemMapped RegBlock spec 载体形态：私有真源头 `ChRegSpec` + 生成器（`--write`/`--check`）+ 提交生成头 + ON `add_test(regblock_spec_freshness)` + 保留/加固 `static_assert`；不改寄存器语义与 6 项数值、不改 CppHDL 仓、不改 RAM 叶子、不把 CppHDL 头引入 `include/`、不改 ADR 正文、不新增 `scripts/test/*.sh` |
| **前置** | architect 已前置完成：ADR-X.28 落盘与审稿、ADR-X.27 Tier 2 部分取代补丁、README 索引 + §6.1；当前工作树含这些未提交产物（P0 基线减法须 sha256 固化） |
| **落点** | 已归档：`openspec/changes/archive/2026-12-30-cpptlm-tlm-unit-regblock-spec-single-source/`（归档 commit `5e4a4900`；验收报告 `.rddf/reviews/cpptlm-tlm-unit-regblock-spec-single-source-verify.md`；ADR-X.28 已转 `Accepted`） |
| **批准日期** | 2026-12-30 |

## 2026-12-31 · TlmUnit 流量发生器（user 批准 · metis 1 轮已回填）

> **授权人**：`user` · **批准形式**：用户指令「批准，按你建议的顺序走 1 -> 2 -> 3」（2026-12-31）—— 批准进入 rdd-builder P0；⛔ 非代签
> **落点三处**：本节 + improvement `状态:` 行 + `.rddf/state/.planner-handoff.json::proposals_ready/awaiting_builder`

### `cpptlm-tlm-unit-traffic-generator`（P2 · feature · 跨壳双层流量发生器）

| 字段 | 值 |
|---|---|
| **架构依据** | `docs/adr/ADR-X.29-tlm-unit-traffic-generator-form.md`（v0.5 · Proposed · oracle 第 2 批 BLOCK→闭合 · critic REJECT→闭合→复审 APPROVE · `.rddf/reviews/ADR-X.29.md`）；`docs/adr/ADR-X.30-traffic-generator-cpphdl-domain-boundary.md`（v0.5 · Proposed · 同批复审 APPROVE）；`docs/architecture/22-tlm-unit-traffic-generator-design.md`（v0.5，305 行）；`ADR-X.20` D2/D4 + 2026-12-31 SU；`ADR-X.22`；`ADR-X.25`；`ADR-X.26`；`ADR-X.27`；`ADR-X.28` |
| **起草 / 审查** | 2026-12-31 planner 起草 · metis 1 轮已回填（`## metis 结论`；P0×8 + P1×5 + P2×7 共 20 条逐条处置，19 条闭合、1 条交 architect）· user 批准进入 P0 |
| **AC** | 24 条（AC-1~AC-24）+ `## V→AC 映射` 表（V29-1~V29-8 / V30-1~V30-6 逐项）；含 `**delta**: modified tlm-unit-kernel` 语义要求（`tuk-01` / `tuk-09`） |
| **范围边界** | 首刀 = M1~M5 纵切（跨壳目标形态：生成器壳 ⇄ Packet ⇄ 对端壳 ⇄ DUT 叶）；同壳中间态仅为验证手段 / 测试夹具；⛔ 不含 M6 / 多拍（U2 首刀单拍 `beat_len==0`）/ 背压注入（U12 首刀无）/ `max_outstanding>1` / 新 CppHDL 桥 / 修改冻结面（`TxnBlock` / `payload_type_registry` / `packet.hh` / `tlm_unit_codec.hh` / 既有从侧叶与桥）|
| **前置** | architect 已前置完成：ADR-X.29/ADR-X.30 v0.5 落盘与双批审稿、doc22 v0.5、doc15 §5.1/§5.2 澄清、`ADR-X.20` 2026-12-31 SU、`ADR-X.22` 留实施 change 纯 SU append 义务、`ADR-X.27`/`ADR-X.28` 既有生效；当前工作树含这些未提交产物（P0 基线减法须 sha256 固化） |
| **后续 backlog（具名）** | `cpptlm-tlm-unit-typed-slot-json-connection`（U9）· `cpptlm-tlm-unit-multi-interface-aggregation`（U10）· `cpptlm-tlm-unit-arbitrary-cpphdl-dut-master-bridge`（U13）· `cpptlm-tlm-unit-traffic-generator-multibeat`（U2）· 既有 `cpptlm-tlm-unit-nonzero-latency-backpressure-research`（U14） |
| **architect 遗留（交 architect 文档收口，planner 写集不含 `docs/adr/**` / `docs/architecture/**`）** | ① `ADR-X.29` / `ADR-X.30` Metadata「**AC 映射**：待 planner 立项后回填」→ 按本 improvement 的 `## V→AC 映射` 表回填（按 ADR 规则走 `## Status Update` 或 Metadata 行）；② `docs/architecture/22-tlm-unit-traffic-generator-design.md` §11 `U9`「待登记」与 §13「improvement 尚未起草」已失真 → 最小状态更新（本 change 不修该文件） |
| **落点** | 待 builder P0 生成 `openspec/changes/cpptlm-tlm-unit-traffic-generator/proposal.md`（增强层路径下 planner 不手写 proposal） |
| **批准日期** | 2026-12-31 |

## 已实施

> 表体例固定为 **4 列**（提案链接 / 优先级 / 完成日期 / 状态）—— `_lib/state.sh` 的 `register_implemented_proposal` / `mark_approved_completed` / `sweep_implemented_proposals` 按 `## 已实施` 标题 + 首个 `|---` 表块插入与盘点。

| 提案 | 优先级 | 完成日期 | 状态 |
|---|---|---|---|
| [cpptlm-tlm-unit-v6-event-determinism](improvements/cpptlm-tlm-unit-v6-event-determinism.md) | P2 | 2026-12-16 | 已实施 |
| [cpptlm-tlm-unit-v22-residual-governance](improvements/cpptlm-tlm-unit-v22-residual-governance.md) | P1 | 2026-12-18 | 已实施 |
| [cpptlm-tlm-unit-v22-evidence-backfill](improvements/cpptlm-tlm-unit-v22-evidence-backfill.md) | P1 | 2026-12-11 | 已实施 |
| [cpptlm-tlm-unit-typical-modules](improvements/cpptlm-tlm-unit-typical-modules.md) | P1 | 2026-12-19 | 已实施 |
| [cpptlm-tlm-unit-txn-runtime](improvements/cpptlm-tlm-unit-txn-runtime.md) | P1 | 2026-12-19 | 已实施 |
| [cpptlm-tlm-unit-subtopology](improvements/cpptlm-tlm-unit-subtopology.md) | P0 | 2026-12-05 | 已实施 |
| [cpptlm-tlm-unit-spec-doc-hygiene](improvements/cpptlm-tlm-unit-spec-doc-hygiene.md) | P1 | 2026-12-21 | 已实施 |
| [cpptlm-tlm-unit-spec-and-test-alignment](improvements/cpptlm-tlm-unit-spec-and-test-alignment.md) | P1 | 2026-12-22 | 已实施 |
| [cpptlm-tlm-unit-root-cycle-detection](improvements/cpptlm-tlm-unit-root-cycle-detection.md) | P1 | 2026-12-19 | 已实施 |
| [cpptlm-tlm-unit-reset](improvements/cpptlm-tlm-unit-reset.md) | P1 | 2026-12-21 | 已实施 |
| [cpptlm-tlm-unit-port-helper](improvements/cpptlm-tlm-unit-port-helper.md) | P1 | 2026-12-21 | 已实施 |
| [cpptlm-tlm-unit-poc](improvements/cpptlm-tlm-unit-poc.md) | P1 | 2026-12-05 | 已实施 |
| [cpptlm-tlm-unit-payload-type-validation](improvements/cpptlm-tlm-unit-payload-type-validation.md) | P1 | 2026-12-08 | 已实施 |
| [cpptlm-tlm-unit-nested-port-error-path](improvements/cpptlm-tlm-unit-nested-port-error-path.md) | P1 | 2026-12-23 | 已实施 |
| [cpptlm-tlm-unit-m4-boundary-single-entry](improvements/cpptlm-tlm-unit-m4-boundary-single-entry.md) | P2 | 2026-12-16 | 已实施 |
| [cpptlm-tlm-unit-kernel](improvements/cpptlm-tlm-unit-kernel.md) | P1 | 2026-12-03 | 已实施 |
| [cpptlm-tlm-unit-json-assembly](improvements/cpptlm-tlm-unit-json-assembly.md) | P1 | 2026-12-04 | 已实施 |
| [cpptlm-tlm-unit-instance-port-count](improvements/cpptlm-tlm-unit-instance-port-count.md) | P1 | 2026-12-17 | 已实施 |
| [cpptlm-tlm-unit-hardening](improvements/cpptlm-tlm-unit-hardening.md) | P1 | 2026-12-21 | 已实施 |
| [cpptlm-tlm-unit-general-resolver](improvements/cpptlm-tlm-unit-general-resolver.md) | P1 | 2026-12-19 | 已实施 |
| [cpptlm-tlm-unit-e2e-scenarios](improvements/cpptlm-tlm-unit-e2e-scenarios.md) | P1 | 2026-12-19 | 已实施 |
| [cpptlm-tlm-unit-doc-guide-agents-sync](improvements/cpptlm-tlm-unit-doc-guide-agents-sync.md) | P2 | 2026-12-23 | 已实施 |
| [cpptlm-tlm-unit-directional-cycle-detection](improvements/cpptlm-tlm-unit-directional-cycle-detection.md) | P1 | 2026-12-07 | 已实施 |
| [cpptlm-tlm-unit-d5-blueprint-registry](improvements/cpptlm-tlm-unit-d5-blueprint-registry.md) | P1 | 2026-12-18 | 已实施 |
| [cpptlm-tlm-unit-core-consolidation](improvements/cpptlm-tlm-unit-core-consolidation.md) | P0 | 2026-12-06 | 已实施 |
| [cpptlm-tlm-unit-contract-alignment](improvements/cpptlm-tlm-unit-contract-alignment.md) | P1 | 2026-12-09 | 已实施 |
| [cpptlm-tlm-unit-consistency](improvements/cpptlm-tlm-unit-consistency.md) | P1 | 2026-12-21 | 已实施 |
| [cpptlm-tlm-unit-blueprint-contract-gate](improvements/cpptlm-tlm-unit-blueprint-contract-gate.md) | P1 | 2026-12-16 | 已实施 |
| [cpptlm-tlm-unit-blueprint-base](improvements/cpptlm-tlm-unit-blueprint-base.md) | P1 | 2026-12-19 | 已实施 |
| [cpptlm-tlm-unit-blueprint-base-container-migration](improvements/cpptlm-tlm-unit-blueprint-base-container-migration.md) | P1 | 2026-12-16 | 已实施 |
| [cpptlm-tlm-unit-b7-ambiguity-implementation](improvements/cpptlm-tlm-unit-b7-ambiguity-implementation.md) | P1 | 2026-12-13 | 已实施 |
| [cpptlm-tlm-unit-b7-ambiguity-candidate-set](improvements/cpptlm-tlm-unit-b7-ambiguity-candidate-set.md) | P1 | 2026-12-18 | 已实施 |
| [cpptlm-tlm-unit-assembly-v22-closeout](improvements/cpptlm-tlm-unit-assembly-v22-closeout.md) | P1 | 2026-12-10 | 已实施 |
| [cpptlm-tlm-module-legacy-cleanup](improvements/cpptlm-tlm-module-legacy-cleanup.md) | P1 | 2026-12-16 | 已实施 |
| [cpptlm-step6-portpair-double-bind-guard](improvements/cpptlm-step6-portpair-double-bind-guard.md) | P1 | 2026-12-09 | 已实施 |
| [cpptlm-spec-scenario-level-fix](improvements/cpptlm-spec-scenario-level-fix.md) | P0 | 2026-11-15 | 已实施 |
| [cpptlm-spec-purpose-batch3](improvements/cpptlm-spec-purpose-batch3.md) | P1 | 2026-11-16 | 已实施 |
| [cpptlm-spec-purpose-batch1](improvements/cpptlm-spec-purpose-batch1.md) | P1 | 2026-11-15 | 已实施 |
| [cpptlm-router-local-port-credit-exhaustion](improvements/cpptlm-router-local-port-credit-exhaustion.md) | P1 | 2026-11-17 | 已实施 |
| [cpptlm-router-credit-flit-leak-to-consumer](improvements/cpptlm-router-credit-flit-leak-to-consumer.md) | P1 | 2026-11-16 | 已实施 |
| [cpptlm-router-buffer-size-param](improvements/cpptlm-router-buffer-size-param.md) | P1 | 2026-11-17 | 已实施 |
| [cpptlm-port-manager-ownership-lifetime](improvements/cpptlm-port-manager-ownership-lifetime.md) | P0 | 2026-12-07 | 已实施 |
| [cpptlm-nictlm-credit-flit-filter](improvements/cpptlm-nictlm-credit-flit-filter.md) | P1 | 2026-11-18 | 已实施 |
| [cpptlm-module-param-read-declares](improvements/cpptlm-module-param-read-declares.md) | P1 | 2026-11-17 | 已实施 |
| [cpptlm-module-group-instance-registry-fix](improvements/cpptlm-module-group-instance-registry-fix.md) | P1 | 2026-12-14 | 已实施 |
| [cpptlm-module-group-assembly-failure-rollback](improvements/cpptlm-module-group-assembly-failure-rollback.md) | P1 | 2026-12-14 | 已实施 |
| [cpptlm-gate-drift-reconcile](improvements/cpptlm-gate-drift-reconcile.md) | P1 | 2026-12-14 | 已实施 |
| [cpptlm-docs-index-mechanical-generation](improvements/cpptlm-docs-index-mechanical-generation.md) | P2 | 2026-11-19 | 已实施 |
| [cpptlm-docs-index-generalization](improvements/cpptlm-docs-index-generalization.md) | P2 | 2026-11-19 | 已实施 |
| [cpptlm-config-type-registration-align](improvements/cpptlm-config-type-registration-align.md) | P1 | 2026-11-18 | 已实施 |
| [cpptlm-cep-volume-number-guard](improvements/cpptlm-cep-volume-number-guard.md) | P2 | 2026-11-12 | 已实施 |
| [cpptlm-cep-umbrella](improvements/cpptlm-cep-umbrella.md) | P1 | 2026-10-23 | 已实施 |
| [cpptlm-cep-ualink-inc](improvements/cpptlm-cep-ualink-inc.md) | P1 | 2026-11-04 | 已实施 |
| [cpptlm-cep-ualink-coherence-engine](improvements/cpptlm-cep-ualink-coherence-engine.md) | P2 | 2026-11-07 | 已实施 |
| [cpptlm-cep-transport-vc-consistency](improvements/cpptlm-cep-transport-vc-consistency.md) | P1 | 2026-11-12 | 已实施 |
| [cpptlm-cep-tools-test-isolation](improvements/cpptlm-cep-tools-test-isolation.md) | P2 | 2026-11-06 | 已实施 |
| [cpptlm-cep-tilelink-tree-manager](improvements/cpptlm-cep-tilelink-tree-manager.md) | P2 | 2026-11-02 | 已实施 |
| [cpptlm-cep-stub-cache-core](improvements/cpptlm-cep-stub-cache-core.md) | P1 | 2026-12-30 | 已实施 |
| [cpptlm-cep-stub-cache-chstream-surface](improvements/cpptlm-cep-stub-cache-chstream-surface.md) | P0 | 2026-11-09 | 已实施 |
| [cpptlm-cep-spec-strict-compliance](improvements/cpptlm-cep-spec-strict-compliance.md) | P1 | 2026-11-15 | 已实施 |
| [cpptlm-cep-nvlink-sharp](improvements/cpptlm-cep-nvlink-sharp.md) | P1 | 2026-11-03 | 已实施 |
| [cpptlm-cep-moesi-gpu-adapter](improvements/cpptlm-cep-moesi-gpu-adapter.md) | P1 | 2026-10-27 | 已实施 |
| [cpptlm-cep-mesif-state-spec](improvements/cpptlm-cep-mesif-state-spec.md) | P1 | 2026-10-29 | 已实施 |
| [cpptlm-cep-mesif-adapter](improvements/cpptlm-cep-mesif-adapter.md) | P1 | 2026-10-30 | 已实施 |
| [cpptlm-cep-mesh-e2e-carrier](improvements/cpptlm-cep-mesh-e2e-carrier.md) | P0 | 2026-11-16 | 已实施 |
| [cpptlm-cep-invariant-gate-teeth](improvements/cpptlm-cep-invariant-gate-teeth.md) | P1 | 2026-11-12 | 已实施 |
| [cpptlm-cep-iag-gate-execution-arm](improvements/cpptlm-cep-iag-gate-execution-arm.md) | P1 | 2026-11-12 | 已实施 |
| [cpptlm-cep-gate-strength-tooling](improvements/cpptlm-cep-gate-strength-tooling.md) | P1 | 2026-11-12 | 已实施 |
| [cpptlm-cep-gate-robustness](improvements/cpptlm-cep-gate-robustness.md) | P2 | 2026-11-15 | 已实施 |
| [cpptlm-cep-full-green-run-evidence](improvements/cpptlm-cep-full-green-run-evidence.md) | P1 | 2026-11-13 | 已实施 |
| [cpptlm-cep-flow-support-assertions](improvements/cpptlm-cep-flow-support-assertions.md) | P1 | 2026-11-15 | 已实施 |
| [cpptlm-cep-dual-port-inbound-dispatch](improvements/cpptlm-cep-dual-port-inbound-dispatch.md) | P0 | 2026-11-09 | 已实施 |
| [cpptlm-cep-dod-reading-consistency](improvements/cpptlm-cep-dod-reading-consistency.md) | P1 | 2026-11-12 | 已实施 |
| [cpptlm-cep-directory-ordering-plane](improvements/cpptlm-cep-directory-ordering-plane.md) | P1 | 2026-10-25 | 已实施 |
| [cpptlm-cep-dcoh-nvlink-refkind-migration](improvements/cpptlm-cep-dcoh-nvlink-refkind-migration.md) | P1 | 2026-11-07 | 已实施 |
| [cpptlm-cep-cxl-nonsymmetric](improvements/cpptlm-cep-cxl-nonsymmetric.md) | P2 | 2026-11-01 | 已实施 |
| [cpptlm-cep-cxl-dcoh-symmetric](improvements/cpptlm-cep-cxl-dcoh-symmetric.md) | P1 | 2026-11-02 | 已实施 |
| [cpptlm-cep-collective-plane-base](improvements/cpptlm-cep-collective-plane-base.md) | P1 | 2026-10-26 | 已实施 |
| [cpptlm-cep-cohif-carrier](improvements/cpptlm-cep-cohif-carrier.md) | P1 | 2026-10-27 | 已实施 |
| [cpptlm-cep-chi-rnf-subset](improvements/cpptlm-cep-chi-rnf-subset.md) | P1 | 2026-10-28 | 已实施 |
| [cpptlm-cep-canonical-flow-parser-scope](improvements/cpptlm-cep-canonical-flow-parser-scope.md) | P1 | 2026-11-02 | 已实施 |
| [cpptlm-cep-bidirectional-multiport-inbound](improvements/cpptlm-cep-bidirectional-multiport-inbound.md) | P0 | 2026-11-09 | 已实施 |
| [cpptlm-cep-basis-source-kind-and-cell-free](improvements/cpptlm-cep-basis-source-kind-and-cell-free.md) | P1 | 2026-11-06 | 已实施 |
| [cpptlm-cep-b3b2-d4-trigger-probe](improvements/cpptlm-cep-b3b2-d4-trigger-probe.md) | P2 | 2026-11-07 | 已实施 |
| [cpptlm-cep-b3b2-archive-form](improvements/cpptlm-cep-b3b2-archive-form.md) | P1 | 2026-11-12 | 已实施 |
| [cpptlm-cep-adr-verification-carriers](improvements/cpptlm-cep-adr-verification-carriers.md) | P1 | 2026-11-15 | 已实施 |
| [cep-tilelink-tree-manager-view-of](improvements/cep-tilelink-tree-manager-view-of.md) | P2 | 2026-11-21 | 已实施 |
| [cep-tilelink-home-side-state-driver](improvements/cep-tilelink-home-side-state-driver.md) | P2 | 2026-11-21 | 已实施 |
| [cep-tier2-verification-closure](improvements/cep-tier2-verification-closure.md) | P1 | 2026-11-14 | 已实施 |
| [cep-stage-gate-p5-hardening](improvements/cep-stage-gate-p5-hardening.md) | P1 | 2026-11-26 | 已实施 |
| [cep-ssp-l3-wiring](improvements/cep-ssp-l3-wiring.md) | P1 | 2026-11-30 | 已实施 |
| [cep-ssp-e2e-demo](improvements/cep-ssp-e2e-demo.md) | P1 | 2026-11-30 | 已实施 |
| [cep-ssp-declaration](improvements/cep-ssp-declaration.md) | P1 | 2026-11-26 | 已实施 |
| [cep-ssp-cp-q1b-landing](improvements/cep-ssp-cp-q1b-landing.md) | P1 | 2026-11-30 | 已实施 |
| [cep-ssp-config-surface](improvements/cep-ssp-config-surface.md) | P1 | 2026-11-30 | 已实施 |
| [cep-ssp-batch2](improvements/cep-ssp-batch2.md) | P1 | 2026-11-30 | 已实施 |
| [cep-spec-stale-refs-r14-r15-r20](improvements/cep-spec-stale-refs-r14-r15-r20.md) | P2 | 2026-11-21 | 已实施 |
| [cep-responder-bitmap-expansion](improvements/cep-responder-bitmap-expansion.md) | P2 | 2026-11-14 | 已实施 |
| [cep-registry-stale-cleanup](improvements/cep-registry-stale-cleanup.md) | P1 | 2026-11-26 | 已实施 |
| [cep-protocol-engine-capability-declaration](improvements/cep-protocol-engine-capability-declaration.md) | P1 | 2026-11-23 | 已实施 |
| [cep-openspec-version-pinning](improvements/cep-openspec-version-pinning.md) | P3 | 2026-11-21 | 已实施 |
| [cep-memory-model-operational-trace](improvements/cep-memory-model-operational-trace.md) | P2 | 2026-11-21 | 已实施 |
| [cep-litmus-falsifier-naming-disambiguation](improvements/cep-litmus-falsifier-naming-disambiguation.md) | P2 | 2026-11-23 | 已实施 |
| [cep-invariant-modeling-batch2](improvements/cep-invariant-modeling-batch2.md) | P2 | 2026-11-26 | 已实施 |
| [cep-invariant-modeling-batch1](improvements/cep-invariant-modeling-batch1.md) | P1 | 2026-11-21 | 已实施 |
| [cep-hop-timing-capability-declaration](improvements/cep-hop-timing-capability-declaration.md) | P2 | 2026-11-26 | 已实施 |
| [cep-freeze-lexicon-pointers](improvements/cep-freeze-lexicon-pointers.md) | P1 | 2026-11-26 | 已实施 |
| [cep-fence-consistency-effect-derivation](improvements/cep-fence-consistency-effect-derivation.md) | P1 | 2026-11-26 | 已实施 |
| [cep-evidence-tier2-minimal-slice](improvements/cep-evidence-tier2-minimal-slice.md) | P1 | 2026-11-14 | 已实施 |
| [cep-evidence-tier-declaration](improvements/cep-evidence-tier-declaration.md) | P1 | 2026-11-13 | 已实施 |
| [cep-doc-hygiene-kpi-and-impl-state](improvements/cep-doc-hygiene-kpi-and-impl-state.md) | P2 | 2026-11-26 | 已实施 |
| [cep-d1-archive-verify-backfill](improvements/cep-d1-archive-verify-backfill.md) | P0 | 2026-11-21 | 已实施 |
| [cep-b4-evidence-device](improvements/cep-b4-evidence-device.md) | P1 | 2026-11-06 | 已实施 |
| [cep-archforge-ci-failclosed](improvements/cep-archforge-ci-failclosed.md) | P2 | 2026-11-21 | 已实施 |
| [cpptlm-cep-spec-requirement-split](improvements/cpptlm-cep-spec-requirement-split.md) | P1 | 2026-12-30 | 已实施 |
| [cpptlm-tlm-unit-regblock-spec-single-source](improvements/cpptlm-tlm-unit-regblock-spec-single-source.md) | P2 | 2026-12-30 | 已实施 |
| [cpptlm-tlm-unit-stream-bundle-leaf-generalization](improvements/cpptlm-tlm-unit-stream-bundle-leaf-generalization.md) | P2 | 2026-12-30 | 已实施 |
| [cep-ssp-l3-judgeability](improvements/cep-ssp-l3-judgeability.md) | P1 | 2026-12-15 | 已实施 |
| [cpptlm-compiler-warning-gate](improvements/cpptlm-compiler-warning-gate.md) | P1 | 2026-12-26 | 已实施 |
| [cpptlm-deprecation-attribute-enforcement](improvements/cpptlm-deprecation-attribute-enforcement.md) | P0 | 2026-12-26 | 已实施 |
| [cpptlm-doc-ref-and-gate-repair](improvements/cpptlm-doc-ref-and-gate-repair.md) | P0 | 2026-12-26 | 已实施 |
| [cpptlm-test-regression-restoration](improvements/cpptlm-test-regression-restoration.md) | P1 | 2026-12-26 | 已实施 |
| [cpptlm-tlm-unit-d5-blueprint-registry-test-gaps](improvements/cpptlm-tlm-unit-d5-blueprint-registry-test-gaps.md) | P1 | 2026-12-18 | 已实施 |
| [cpptlm-tlm-unit-d7-unfreeze-pcie-endpoint-ip](improvements/cpptlm-tlm-unit-d7-unfreeze-pcie-endpoint-ip.md) | P2 | 2026-12-15 | 已实施 |
| [cpptlm-tlm-unit-p5-leaf-shell-pilot](improvements/cpptlm-tlm-unit-p5-leaf-shell-pilot.md) | P1 | 2026-12-18 | 已实施 |
| [cpptlm-tlm-unit-ppr18-two-bucket-cycle-report](improvements/cpptlm-tlm-unit-ppr18-two-bucket-cycle-report.md) | P1 | 2026-12-15 | 已实施 |
| [cpptlm-tlm-unit-stream-bundle-leaf](improvements/cpptlm-tlm-unit-stream-bundle-leaf.md) | P1 | 2026-12-28 | 已实施 |
