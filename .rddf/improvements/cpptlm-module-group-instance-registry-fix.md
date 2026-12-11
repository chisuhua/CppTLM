---
name: cpptlm-module-group-instance-registry-fix
priority: P1
phase: phase-1
category: core-impl
type: bugfix
主题: 通用基础架构 (事务/错误/复位/拓扑/metrics) v1.2 治理完成
依赖: [ADR-X.22, ADR-X.23, cpptlm-tlm-unit-b7-ambiguity-implementation]
来源: ADR-X.22 2026-12-11 候选集口径裁定 SU（裁决八第 ④ 项 · 具名载体立项登记）+ ③ `cpptlm-tlm-unit-v22-residual-governance` AC-4（条件式范围已解除）+ ADR-X.22:325（2026-12-10 SU「F-14 全量修复另立载体」）
生成时间: 2026-12-11
状态: "✅ 已批准（2026-12-11 user 批准「批准」· planner 起草 · F-14 全量修复载体 · ⚠️ 立项时点依赖 A 的实现面落地（剪枝缺口的实现由 cpptlm-tlm-unit-b7-ambiguity-implementation 承接）· 立项须走 rdd-builder P0）"
roadmap_ref:
  project_id: 通用基础架构 (事务/错误/复位/拓扑/metrics) v1.2 治理完成
---

# cpptlm-module-group-instance-registry-fix

**主题**: 通用基础架构 (事务/错误/复位/拓扑/metrics) v1.2 治理完成

## 架构依据

- **`ADR-X.22` F-14**（`docs/adr/ADR-X.22-tlm-unit-assembly-surface-contract.md:35`）：「`ModuleGroup` 全局 instance 登记表：每层都 `registerInstance(name, obj)`（`[name]=obj` **覆盖**）；`unregisterInstance` 会 **`delete`**」⇒ **B-7 决策自身以 F-14 为根因**（`:144`）。
- **`ADR-X.22:325`**（2026-12-10 SU 操作口径③）：「本条只关闭 R7，⛔ 不关闭 F-14 的**跨装配残留 / 失败清理误摘 / 组表覆盖风险**（**F-14 全量修复另立载体**）」⇒ 本载体 = 那个「另立载体」。
- **本载体此前无活载体 ⇒ SF-1 失效态**：`cpptlm-module-group-instance-registry-fix` 只在 `cpptlm-tlm-unit-b7-ambiguity-candidate-set`（①）与 `cpptlm-tlm-unit-v22-residual-governance`（③）的 improvement 草稿中被**提及**，既无草稿也无 `.rddf/improvement-suggestions.md` 登记行 ⇒ 按 SF-1 体例「义务无活载体 ⇒ 静默失效」，该义务处于**失效态** ⇒ 本载体把它接回来。
- ⚠️ **指针更正**：`ADR-X.23` 的 F-14 是 `EventQueue` / `TickEvent` 泄漏（**另一条**），与本载体**无关** ⇒ main spec `:196` 的「归 `ADR-X.23` F-14」是**误引**，正确载体 = **`ADR-X.22` F-14 = 本载体**。

## 范围

- **In Scope**（F-14 的四类缺口，每类独立取证 + 独立判据）：
  1. **组表按名覆盖**：`ModuleGroup` 的**进程级** instance 表每层都 `registerInstance(name, obj)` ⇒ `[name]=obj` **覆盖** ⇒ 同名实例跨子树/跨装配**静默覆盖** ⇒ `group:` 解析走该表 ⇒ 可解析到**另一棵子树**的同名实例。
  2. **跨装配残留**：失败路径上 `instances = std::move(object_instances)` **从未执行**（`src/core/module_factory.cc:2330` 在早退点之后）⇒ `~ModuleFactory` 的逐名清名循环遍历**空表** ⇒ 失败 factory 的析构**不清任何名** ⇒ 上一装配的实例名**残留**在进程级表里 ⇒ 影响下一次装配的 `group:` 解析。
  3. **失败清理误摘**：`ModuleGroup::eraseInstance` **只摘表不 delete**；而 `unregisterInstance` 会 **`delete`** ⇒ 两条清理路径语义不一致 ⇒ 失败路径的「撤销注册」可能**误摘**他人注册的同名条目（或 delete 掉非己方对象）。
  4. **剪枝缺口**（`collect()` 遇同名即 `continue`）—— ⚠️ **其实现由 `cpptlm-tlm-unit-b7-ambiguity-implementation`（A）承接** ⇒ 本载体只承接其**登记面与残余闭合**（⛔ 不重复实现，⛔ 不重复写判别用例）。
- **Out Scope**：⛔ 不改 `ADR-X.22` / `ADR-X.23` 正文与判据文本（architect）· ⛔ 不做 AC-2 waiver（③）· ⛔ 不改 `group:` 的**歧义命中**语义（K1+T1 归 A）· ⛔ 不修 `EventQueue` / `TickEvent` 泄漏（`ADR-X.23` F-14，另立 backlog）· ⛔ 不处理同层重名 / 共享所有权 / 包含环（**独立**配置与所有权校验缺口，`validateConfig` 不查名字唯一性 ⇒ 另立缺口登记）· ⛔ 不引入任何「visited 去重」来合法化非法拓扑 · ⛔ 不改 requirement 标题 · ⛔ 不转 Accepted。

## Why

**F-14 是 B-7 决策的根因，而它的修复面一直挂在「另立载体」这句话上，从未有人接。**

- `ADR-X.22:144` 明确：B-7 之所以要「用点拦截」而非「依赖全局表」，根因就是 F-14 的**按名覆盖**。⇒ 只在**用点**加守卫（F-14 的下游）是治标。
- 三类残留（跨装配残留 / 失败清理误摘 / 组表覆盖）都会让「用点拦截」的判定依据本身**不可靠**：歧义集是 per-factory 收集的，而 `group:` 解析走的是**进程级**表 ⇒ 两者的作用域不一致 ⇒ 上层守卫再严，底层表仍可能把名字解析到**别的装配**的实例。
- 本载体是 `ADR-X.22` Accepted 门槛清单里的**具名载体**（`:359` ⑥）⇒ 没有它，「F-14 残余有 owner」这句话不成立 ⇒ SF-1 失效态持续。

## What Changes

1. **四类缺口的现状取证**（每类：现状行为 + 实证命令 + 判别用例设计）⇒ 交接包落 `.rddf/reviews/cpptlm-module-group-instance-registry-fix-handoff.md`。
2. **组表按名覆盖**的修复方案比选（作用域化分表 / owner 校验 / 结构化 key）⇒ 决策以 **ADR 形式**落（⛔ 实现归 builder）。
3. **跨装配残留 + 失败清理误摘**的清理路径统一（`eraseInstance` vs `unregisterInstance` 的 delete 语义、失败路径的逐名撤销、析构清名的空表盲区）。
4. **剪枝缺口的登记面闭合**：A 的实现落地后，本载体把「剪枝缺口」从残余清单移入已闭合，并保留**残余声明**（R7 部分闭合）。
5. **登记行 + 分工表**（A / ① / ③ / 本载体四方的职责不重复）。

## Acceptance

- [ ] **AC-1（四类缺口的现状取证 · 逐类可复算）**：交接包给出 F-14 四类缺口各自的**实证命令 + 输出摘要**（组表按名覆盖的覆盖证据 · 失败路径的残留名证据 · 两条清理路径的 delete 语义差异证据 · 剪枝缺口的 T1/T3 证据引用 A）⇒ 每类至少 1 条工具证据。
- [ ] **AC-2（修复方案的备选与取舍）**：组表按名覆盖的修复给出 **≥3 个备选**（含「作用域化分表」「owner 校验」「结构化 key」）+ 各自的**代价**与**失败模式** + 择一理由 ⇒ 决策落 **ADR**（⛔ 不得只在交接包里口头择一）。
- [ ] **AC-3（清理路径统一的判别用例设计）**：给出「失败装配后 `group:` 不得解析到上一装配残留名」的判别用例设计（复用 A 的 harness 思路：失败 factory + 新 factory + 存活期取样）⇒ ⛔ 不得用「事后断言恒真」的口径（已被 `~ModuleFactory` 析构清名的行为证伪）。
- [ ] **AC-4（剪枝缺口 · 不重复实现 + 残余闭合声明）**：交接包写明「剪枝缺口的**实现**由 `cpptlm-tlm-unit-b7-ambiguity-implementation`（A）承接；本载体只承接登记面与残余闭合」⇒ A 的 AC 与本载体 AC **不重复描述同一件事**；A 落地后本载体把该条从残余清单移入已闭合，并保留**残余声明**（R7 仍部分闭合）。
- [ ] **AC-5（决策的不可逆性声明）**：交接包写明「`ModuleGroup` 表结构若变更 ⇒ 跨仓契约面（`include/utils/module_group.hh` 的公开 API）变化 ⇒ 须走 ADR + 冻结面评审」⇒ ⛔ 不得在实现里静默改表结构。
- [ ] **AC-6（登记行 + 四方分工表 · 不重复写）**：本份在 `.rddf/improvement-suggestions.md` 有登记行；分工表写明「A = 候选集实现面 + delta + 判别用例 · ① = 契约语义决策包（AC-1 已由 architect SU 闭合）· ③ = 治理面（AC-2 waiver + 本载体登记）· **本载体 = F-14 组表覆盖 / 跨装配残留 / 失败清理误摘 + 残余闭合**」⇒ 各处**不重复写**同一职责。
- [ ] **AC-7（R7 残余的显式登记 · ⛔ 不得写「R7 完全闭合」）**：交接包保留「R7 仍为**部分闭合**；『跨壳错连』面未关闭且**未证实**」的限定；witness 四选一结论（由 A 的 AC-9 产出）如实引用；⛔ 不得因本载体修复了组表覆盖就把 R7 写成已闭合。

## Capabilities

- **新获得**：
  - **F-14 四类残余有 owner**：跨装配残留 / 失败清理误摘 / 组表覆盖三条从「写在 ADR 里没人接」变为**有载体、有判据、有取证**。
  - **`group:` 解析的作用域可判**：全局表与 per-factory 歧义集的作用域不一致这一**结构性事实**被显式登记 ⇒ 后续任何「`group:` 解析到别的装配」的 bug 都有可查的归属。
  - **SF-1 失效态解除**：ADR `:359` ⑥ 的「具名载体」从**空指针**变为**真实载体**。

## Impact

- **受影响面**：`include/utils/module_group.hh`（公开 API ⇒ 跨仓契约面）· `src/core/module_factory.cc`（注册 / 撤销 / 析构清名路径）· `test/`（判别用例）· `docs/adr/`（新增 ADR ⇒ architect）· `.rddf/reviews/`（交接包）· `.rddf/improvement-suggestions.md`（登记行）。
- **建议执行序**：A（去剪枝实现 + delta）→ **本载体**（F-14 修复 + 残余闭合）→ architect 回填 V22-21 → ③ 的 AC-1（AC-2 waiver，需 user 书面授权）。
- **角色闸 fallback**：若 `.rddf/improvement-suggestions.md` 的写入被 role-gate 拒绝 ⇒ planner 产出**登记行文本**交 builder 落盘 + 留证（⛔ 不静默跳过）。
- **边界**：⛔ 本载体**不提交** ADR 正文（决策由 architect 落）· ⛔ 不含 AC-2 waiver（③）· ⛔ 不含剪枝缺口的实现（A）。
- **回滚**：表结构变更的归档 delta **不可单元 revert** ⇒ 回滚路径 = 另立修正 change；纯代码侧改动可 revert。
- **风险**：

| # | 风险 | 缓解 |
|:--:|---|---|
| R1 | `ModuleGroup` 是**公开 API**（跨仓契约面）⇒ 表结构变更影响面外溢 | AC-5 的不可逆性声明 + ADR 决策路径（⛔ 不在实现里静默改） |
| R2 | 清理路径统一可能**误删**仍被引用的对象（`unregisterInstance` 会 `delete`） | AC-1 的 delete 语义差异取证 + AC-3 的判别用例设计（存活期取样口径） |
| R3 | 修复组表覆盖后，`group:` 解析行为变化 ⇒ 既有配置受影响 | 复用 A 的 T13 差集口径（命令 + 逐项留档）作回归门 |
| R4 | 本载体与 A 的职责重叠 ⇒ 两处各写一半、互相漂移 | AC-4 + AC-6 的分工表（⛔ 不重复描述同一件事） |
| R5 | 修了组表覆盖就宣称「R7 完全闭合」⇒ 结论失准 | AC-7 的显式限定（⛔ 保留「部分闭合 / 未证实」） |
