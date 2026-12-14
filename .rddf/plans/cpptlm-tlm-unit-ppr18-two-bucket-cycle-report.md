# cpptlm-tlm-unit-ppr18-two-bucket-cycle-report: 实施计划（TDD 5 步 · 轻量执行）

> **配套**: `.rddf/improvements/cpptlm-tlm-unit-ppr18-two-bucket-cycle-report.md`（✅ 2026-12-15 user 批准 · 7 条 AC）
> **决策真源**: `ADR-X.22` 2026-12-09 `## Status Update`（`criterion=PPR-18` · 方向裁定 = **按规范改实现**）
> **生成时间**: 2026-12-15 · **生成方式**: 角色内置流程（user 直接指定「先做 P1-3 与 ppr18」= dispatch 决策；无 openspec change、无 worktree）
> **Worktree**: 无（轻量执行 —— 1 个源文件块 + 1 个测试文件）
> **分支**: `main`
> **审查**: 验收按 7 条 AC 逐条取证（本文件 Step 5 的「证据」列）；verifier 报告另出

---

## Goal

`ModuleFactory::instantiateAll` 的装配期环检测当前「**首环命中即 `fail_hard` + `return false`**」（`src/core/module_factory.cc` 的两桶 `for`）⇒ **resp 桶永不被检** ⇒ `PPR-18`「两方向子图各含一环 ⇒ 分别报出两个环路径」未满足。

**DoD**：两桶都检查、各自报出、统一失败；每桶至多一个 witness；方向标识 `（Request）` / `（Response）`；失败装配**不提交**实例表。⛔ 不改 `detect_cycle` 签名/语义、⛔ 不枚举同向全部环、⛔ 不改 `fail_hard` 语义、⛔ 无 spec delta。

---

## 关键约束（实施时钉死）

| 约束 | 来源 | 实现落点 |
|---|---|---|
| **失败必须在提交点之前** | AC-5④ + 风险 R3 | 块内 `bool cycle_found` → 循环后 `if (cycle_found) return false;`（⛔ 不得交给末尾 `return !connection_failed` —— 那会让 `instances = std::move(object_instances)` 提交失败装配） |
| **每桶至多一个 witness** | AC-4 | 循环内每桶只调一次 `detect_cycle`（它只返回首环）⇒ 同桶双环只报 1 条 |
| **顺序固定 Request → Response** | AC-2（`ADR-X.22` SU `report_format`） | 两桶按固定顺序遍历；顺序断言**仅为附带断言**（⛔ 不写成独立硬契约） |
| **路径匹配用 `->` 分段** | AC-1（metis N10） | 测试侧 `cycle_paths()` 分段取节点名做**等值**比较（⛔ 子串：`RqA` 会命中 `RqA2`） |
| **⛔ 不改 `detect_cycle`** | Out Scope + 风险 R1 | 签名/语义零变更 |

---

## TDD 5 步

### Step 1 · 测试先行（改断言，先看红）

`test/test_tlm_unit_directional_cycle.cc`：

- `DC-B9` 由**现状锁定 tripwire** 改写为**重新武装哨兵**：`检测到环` 恰 **2** 次 / 每条路径首尾同节点 / req 环（`RqA`+`RqB`）与 resp 环（`RsC`+`RsD`）都在（分段等值匹配）/ 两方向标识各 1 / `Request` 先于 `Response` / 无 `[ModuleFactory] [ModuleFactory]` 双写 / `instance_count == 0`。
- 新增 `DC-B9b`（AC-4：同桶双环 `RqA↔RqB` + `RqC↔RqD` ⇒ `检测到环（Request）` 恰 1）。
- 新增 `DC-B9c` / `DC-B9d`（AC-3：仅 req / 仅 resp ⇒ 只出现对应方向标识；前缀行数 == 1；实例表未提交）。
- 辅助：`FactoryRun::instance_count`（`getAllInstances().size()`）+ `count_occurrences` / `stderr_lines` / `cycle_paths` / `path_uses_nodes`。

### Step 2 · 实现（最小改动）

`src/core/module_factory.cc` 环检测块：`bool cycle_found` + 每桶报出 `（Request）`/`（Response）` + 循环后 `if (cycle_found) return false;`。

### Step 3 · 回归

| 目标 | 快照（2026-12-14 handoff） | 实测（2026-12-15） |
|---|---|---|
| `[directional-cycle]` | 16 例 / 65 assertions（新增 2 例后） | **16 例 / 65 assertions 全绿** |
| `[tlm_unit]` 全组 | — | **154 例 / 1213 assertions 全绿** |
| `[assembly-scope]` | 20 / 128 | **20 / 128** |
| `[module],[group]` | 32 / 176 | **32 / 176** |
| `[json-assembly]` | 55 / 272 | **55 / 272** |
| `[pcie]` | 453 / 36777 | **453 / 36777** |
| `cep_freeze_check.sh` | 105 产物一致 | **rc=0（105 产物 hash 一致）** |
| `docs_adr_index_check.sh` | 73/73 | **rc=0** |
| `docs_sync_check.sh --strict` | 绿 | **rc=0** |
| `rddf_stage_gate.sh` | 绿 | **rc=0（0 项跳过）** |

### Step 4 · 决定性变异（两条，逐条「破坏 ⇒ 必红 ⇒ 还原 ⇒ 绿」）

| # | 变异 | 期望红因 | 实测 |
|---|---|---|---|
| **M1** | 还原为「首环即 `fail_hard` + `return false`」 | `DC-B9` 的 `检测到环 == 2` 变 `1 == 2`；`DC-B9b/c/d` 的方向标识断言 `0 == 1` | ✅ **4 例红**（红因正确：旧实现只 1 条且无方向标识） |
| **M3** | 去掉 `if (cycle_found) return false;`（改交末尾 `return !connection_failed`） | `DC-B9`/`DC-B9c`/`DC-B9d` 的 `instance_count == 0` 变 `4/2/2 == 0` | ✅ **4 例红**（红因正确：失败装配把实例表提交了） |

> M1 / M3 均已在 `build/` 上实跑；还原后 `[directional-cycle]` 复绿（65 assertions）。

### Step 5 · 收尾核对（AC ↔ 证据）

| AC | 证据 |
|---|---|
| AC-1 | `DC-B9`：`检测到环` 恰 2 + 每条路径首尾同名 + 两环分段命中（⛔ 子串） |
| AC-2 | `DC-B9`：两方向标识各 1 + `Request` 先于 `Response`（附带断言） |
| AC-3 | `DC-B9c` / `DC-B9d`：单桶只出现对应标识 |
| AC-4 | `DC-B9b`：同桶双环 ⇒ `检测到环（Request）` 恰 1 |
| AC-5 | `DC-B9`：无 `[ModuleFactory] [ModuleFactory]`、前缀行数 2/1、`ok == false`、`instance_count == 0`（M3 反证有牙） |
| AC-6 | `[tlm_unit]` 154 例 + `[pcie]` 453 例全绿（DC-AC1/AC4/AC13 在 `[directional-cycle]` 内仍绿） |
| AC-7 | `DC-B9` 注释含 `PPR-18` + `2026-12-09` + `SU` 溯源 + 「原 tripwire 已消费」；断言已改为「必须出现」 |

---

## 已知边界（不修，登记）

1. **同一方向多环只报一个**（`detect_cycle` 语义）—— AC-4 已把它锁成**契约**，不是缺陷。
2. **共享节点的 req/resp 双环**（非互不相交）也会各报一条（`node_id` 跨桶共享同一 id 表）—— 实现自然满足，未单独立例（improvement 的 Impact「边界」段已登记）。
3. **`scripts/build/format.sh --check` 在 clang-format 22 下对本文件报「需要格式化」** —— **pre-existing**（HEAD 版本同样 288 行差异；全仓 33 个同类文件）。本次按**既有文件风格**书写，⛔ 未做全仓 reformat（避免无关 diff）。
