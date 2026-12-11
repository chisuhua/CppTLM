# cpptlm-tlm-unit-b7-ambiguity-implementation Implementation Plan

> **For agentic workers:** Implement task-by-task with the TDD 5-step structure (`Red → Green → Refactor → Verify → Record`). Each task has a checkbox list; tick as you go. 判据编号 = `openspec/changes/cpptlm-tlm-unit-b7-ambiguity-implementation/proposal.md` 的 `## Acceptance`（AC-1~AC-11）；验收矩阵 = `docs/adr/ADR-X.22-tlm-unit-assembly-surface-contract.md` 的 2026-12-11 SU「裁决六」的 **T1~T16**。

**Goal:** 落地 architect 2026-12-11 候选集口径裁定 SU 的 **K1（单一符号命名空间）+ T1（同名不阻断子树遍历）** ⇒ main spec 与实现**同批**一致，`ADR-X.22` 的 **V22-21** 具备被勾选的前提。

**Architecture:** 两处改动 —— ① `src/core/module_factory.cc` 的 `collect()`（同名不再剪枝）+ Step 6 的 `group:` 命中判定（按**实例名部分**比较）；② `openspec/specs/tlm-unit-assembly-surface/spec.md` 的 `tlm-unit-cross-layer-name-uniqueness`（delta 已手写，见「File Structure」）。**判别力载体** = T1~T15（全部断言**专属错误消息**，⛔ 不断言 `ok == false` 即可）+ T12 决定性变异两变体 + T13 前后 pass 集合**差集**。

**Tech Stack:** C++（仓内实编 C++23）· Catch2 v3.7.0 · nlohmann/json · CMake 显式源列举（`test/` 例外）

**范围边界（严格）:** ⛔ 不改 `ADR-X.22` 正文 / 判据文本 / Status（architect）· ⛔ 不改 `group:` 全局解析机制（`ModuleGroup::resolve`）· ⛔ 不改 `exclude` 判定顺序 · ⛔ 不修 F-14 全量（归 `cpptlm-module-group-instance-registry-fix`）· ⛔ 不引入任何 `visited`（按名 visited 会合并同名不同对象；全局按指针 visited 会漏来源路径）· ⛔ 不处理同层重名 / 共享所有权 / 包含环（**独立**校验缺口，另立登记）· ⛔ 不做 AC-2 waiver（③）· ⛔ 不把 `ADR-X.22` 转 Accepted · ⛔ 不改 requirement 标题 · ⛔ 不加实例名全局唯一性 SHALL。

**基线 commit:**
```bash
- 基线（base）: origin/main → 26c49eb9
```

**拓扑铁律（实测）:** ① exposed 内部路径深度必须 = 1（深度 > 1 先撞 TlmUnit 单层上限硬错误 ⇒ 不是目标守卫）；② 通用平面的外层对端**必须用数字索引**（`peer.1`；写 `peer.req_in[0]` 会被「不是数字索引」提前拒绝）；③ 顶层 factory 的 `host_` 默认 null ⇒ **顶层正例合法**（main spec `:181` 的 `host_` 句已由 delta 删除）。

---

## File Structure

| File | 动作 | Responsibility |
|---|---|---|
| `src/core/module_factory.cc` | 修改 | ① `collect()`：同名**不剪枝**（不同来源 ⇒ 登记歧义 + 仍递归；同来源 ⇒ 不登记 + 仍递归）② Step 6 `group:` 命中判定：按**实例名部分**比较 + **专属**错误消息 |
| `test/test_tlm_unit_json_assembly.cc` | 修改 | +T1~T15 判别用例（含专属消息断言）+ 2 夹具（嵌套同名模块 / dotted 成员） |
| `openspec/changes/cpptlm-tlm-unit-b7-ambiguity-implementation/specs/tlm-unit-assembly-surface/spec.md` | **已手写**（P0 后由 builder 写） | MODIFIED `tlm-unit-cross-layer-name-uniqueness` 的 K1+T1 精确化 + 4 条语义；形态门 = `openspec validate <change> --strict`（正文 452 字符 < 500） |
| `openspec/changes/cpptlm-tlm-unit-b7-ambiguity-implementation/design.md` | 新建 | 实现记录（改动点 + 变异记录 + 差集留档） |
| `.rddf/reviews/cpptlm-tlm-unit-b7-ambiguity-implementation-handoff.md` | 新建 | 交接包（AC-11 之外的证据汇总；⚠️ 本文件在 builder 写集内 ✅） |

---

### Task 1: 实现 —— `collect()` 同名不剪枝（AC-2）

**Files:**
- Modify: `src/core/module_factory.cc`（`:816-847` 的 `collect()`）

- [ ] **Step 1: 记录改动前的行为**（基线证据）

Run: `./build/bin/cpptlm_tests "[v22-10]"`（既有 5 例应仍绿 ⇒ 回归基线）

- [ ] **Step 2: 写失败测试**（先建夹具，见 Task 2 的 T1；本步只做实现的「预期失败」自证）

⚠️ 本 Task 的「红」由 Task 2 的 T1/T3 提供 ⇒ 本步改为**改实现后立即验证**：

```cpp
// src/core/module_factory.cc · collect()
// 改前：同名 ⇒ continue（其子树不参与收集）⇒ 子树内实例名不入候选集
// 改后：同名 ⇒ 登记歧义（不同来源）+ **仍递归其子树**
if (it != owner_of.end()) {
    if (it->second != root) ambiguous_names.insert(n);
    // ⚠️ ⛔ 不再 `continue`：同名**不阻断**子树遍历（K1 的 T1 语义）
    //    ⇒ 同名模块的子树内、只在一侧出现的名字也进入候选集（SU 的 T3 判别点）
    if (auto* sub = dynamic_cast<const SimModule*>(obj.get())) collect(sub, root);
    continue;
}
```

- [ ] **Step 3: 跑测试确认绿**（Task 2 的用例落地后）

Run: `./build/bin/cpptlm_tests "[v22-10]"` ⇒ 既有 5 例**仍绿**（本改动不得引入新报错）

- [ ] **Step 4: Refactor / Verify**

⚠️ **不得**引入 `visited`（按名 / 全局按指针均禁止 ⇒ 理由见「范围边界」）；合法装配是 `unique_ptr` 有限树 ⇒ 期望 `O(N)`、栈 `O(depth)`。

- [ ] **Step 5: Record** ⇒ 改动点与理由记入 `design.md`

---

### Task 2: `group:` 命中判定按**实例名部分** + 专属消息（AC-2 续）

**Files:**
- Modify: `src/core/module_factory.cc`（`:1073` / `:1096` 的 `ambiguous_names.count(n)`）

- [ ] **Step 1: 记录改动前**

⚠️ 现状：`ambiguous_names.count(n)` 用 **resolve 结果的完整字符串**比较 ⇒ dotted 成员 `dup.pkt_out` **不会**命中歧义名 `dup` ⇒ 漏判。

- [ ] **Step 2: 改实现**

```cpp
// 命中判定：按**实例名部分**比较（SU「裁决二」判定点）
// ⚠️ resolve 结果可能是 dotted（`dup.pkt_out`）⇒ 取实例名部分
const std::string instance_part = parsePortSpec(n).first;   // 裸名 => n；dotted => 实例名
if (ambiguous_names.count(instance_part)) {
    fail_hard("group: 引用命中跨层同名实例 '" + instance_part + "' ⇒ 跨壳错连（拒绝）");
}
```

⚠️ **先验证** `parsePortSpec("dup")` 的第一段是否 == `"dup"`（若是整串返回则仍成立；若是空串 ⇒ 需 fallback `n`）。

- [ ] **Step 3: 跑测试确认** ⇒ T9（dotted）用例绿

- [ ] **Step 4: Refactor / Verify** ⇒ 错误消息**专属**（含被命中名字）⇒ 排除「任何硬错误都算通过」的假绿

- [ ] **Step 5: Record**

---

### Task 3: T1 / T2 / T3 判别用例（AC-3）

**Files:**
- Modify: `test/test_tlm_unit_json_assembly.cc`

- [ ] **Step 1: 写失败测试**

| 用例 | 夹具 | 期望（修复后） | 判别力约束 |
|---|---|---|---|
| **T1** | 两壳各含同名**模块** `m`，其内各有同名 leaf `dup`；`groups:{dups:["dup"]}`；连接 `group:dups` | 硬错误 + stderr 含**专属消息** + `dup` | 专属消息断言排除 PPR-15 假绿；**修复前** `dup` 不入候选集（同名模块被剪枝） |
| **T2** | 同 T1 但**三层**嵌套（同名模块 → 同名模块 → leaf） | 同 T1 | 覆盖到 leaf；⛔ 不得与 T1 同义重复 |
| **T3** | 同一 root 下两个分支各含同名模块 `m`；`y` **只**存在于「旧实现会剪掉的那一次同名模块」的子树内；另一顶层含 `y`；`group` 命中 `y` | 硬错误（`y` 跨来源） | `y` 若已被第一个同名模块暴露 ⇒ 本例**无判别力** ⇒ 夹具须重设计 |

- [ ] **Step 2: 跑测试** ⇒ 修复前红（T1/T2）、修复后绿

- [ ] **Step 3: 变异检验**（Task 6 的 T12）

- [ ] **Step 4: Verify** ⇒ 每个新用例**单跑** + 随套件跑（Task 7 的 T14）

- [ ] **Step 5: Record**

---

### Task 4: T4 / T5 / T9 / T10（AC-4）

- [ ] **Step 1: 写失败测试**

| 用例 | 夹具 | 期望 |
|---|---|---|
| **T4** | 两壳各含同名**模块** `m`；`groups:{ms:["m"]}` | 硬错误（K1：模块名也是候选）+ 专属消息 |
| **T5** | 顶层模块 `x` + 某壳内 leaf `x`；`group:x` | 硬错误（module ↔ 非模块对象同名）+ 专属消息 |
| **T9** | dotted 成员 `dup.pkt_out` | 按**实例名部分**命中 ⇒ 硬错误（**新增语义** ⇒ 证明不是沿用旧的完整字符串比较） |
| **T10** | perspective：同一组物理重名，内层连接与外层连接各按**自己直属 root** 判定 | 两者结论**可不同**（内层不歧义 / 外层歧义） |

- [ ] **Step 2~5**: 跑测试 ⇒ 变异检验 ⇒ Verify（单跑 + 套件）⇒ Record

---

### Task 5: T6 / T7 / T8 / T11 / T14 / T15（AC-8）

- [ ] **Step 1: 写用例**

| 用例 | 夹具 | 期望 |
|---|---|---|
| **T6** | T1 拓扑但**无** `group:`；及「有 `group:` 但成员为无关唯一名」 | 成功（rc=0，无专属消息）—— **正控**：歧义集扩大**本身**不报错 |
| **T7** | T1 + 连接内 `exclude:["dup"]` | 仍硬错误（判定在 `exclude` 前） |
| **T8** | T1 + `group:` 成员为 wildcard（`"d*"`）；另测字面成员 | 硬错误（wildcard 展开名同样检查）· 须**隔离进程级注册表状态** |
| **T11** | 声明顺序反转 / 同一拓扑跑两次 | 错误名集合一致 |
| **T14** | 每个新用例**单跑** + **随套件跑** | 结论一致（排除 `ModuleGroup` 全局状态顺序依赖） |
| **T15** | 顶层模块名被 `group:` 引用 | 正确读法**不**误判（`ROOT(r)` 不含 `r` 自身 ⇒ 该名归 `LOCAL(F)`） |

- [ ] **Step 2~5**: 跑测试 ⇒ 变异检验 ⇒ Verify ⇒ Record

⚠️ **T7 的归位**：`exclude` 用例现标题 / tag 为 `V22-10`（`test/test_tlm_unit_json_assembly.cc:1183-1204`）⇒ **改到 B-7 / V22-21 面**（tag 建议 `[b7-ambiguity]`）⇒ ⛔ 但**同批更正已入库证据报告的计数口径**属 **architect 写集**（`.rddf/reviews/**`）⇒ **builder 改测试 + 交办 architect**（不得自行改他人写集）。

---

### Task 6: 决定性变异 T12 两变体（AC-5）

- [ ] **Step 1: 变体①（全量恢复剪枝）** ⇒ 把 `collect()` 的「同名仍递归」改回 `continue` ⇒ **T1 / T2 / T3 全红**

- [ ] **Step 2: 变体②（半修版：仅对同来源保留 `continue`）** ⇒ **仅 T3 红**（T1 的碰撞是**不同来源**、T2 的第三层是**同来源** ⇒ 二者本就不判该半修版）

⚠️ 变体②的期望为**推演**（未经实测）⇒ **以实测为准**；实测不同 ⇒ 按实测改写 A 的 AC-5 并回报 architect（⛔ 不得解释为「顺序无关」）。

- [ ] **Step 3: 恢复** ⇒ `git diff --stat -- src/ include/` 必须为空（每次变异后立即核对）

- [ ] **Step 4: 记录** ⇒ 变异记录 + 绑定 case 名入 `design.md` 与交接包

---

### Task 7: 零回归差集 T13（AC-6）

- [ ] **Step 1: 取修复后的 pass 集合**

```bash
./build/bin/cpptlm_tests "[json-assembly]" > /tmp/opencode/after_json_assembly.txt 2>&1
./build/bin/cpptlm_tests "[json-assembly]" --list-tests | grep "matching test cases"
# 另：module-group / SimModule / GPU 层次测试 + 全部含 group: 的配置
```

- [ ] **Step 2: 与修复前的 pass 集合做差集**（基线可在 `origin/main` 的 worktree 取，或用本次改动前的 binary 留档）⇒ 差集**必须为空**

⚠️ **完备性以命令取**：`grep -l '"group:' configs/*.json examples/**/*.json`（planner 实测 7 份）⇒ 全部纳入。
⚠️ `configs/library_gpu_demo.json`（无 `group:` 且连接为空）**不得**充当「group 零新增报错」的核心证据（可作崩溃 / 性能回归）。

- [ ] **Step 3: 留档** ⇒ 逐份命令与结果入 `design.md`

---

### Task 8: counterfactual witness 限期调查（AC-9）

- [ ] **Step 1: 构造**「去掉 `group:` 命中守卫 ⇒ 产生错误绑定」的最小拓扑（⛔ 不预设为必能构造）

- [ ] **Step 2: 如实记录四选一结论**：「错误绑定 / no-op / PPR-15 / 其他」⇒ 落 `design.md` + 交接包（⛔ 不得为凑结论改写四选一；⛔ 不得写成「已证跨壳错连」）

---

### Task 9: delta 核对 + 落序（AC-1 / AC-10）

- [ ] **Step 1: 逐句核对 delta 四条语义**

```bash
grep -n "候选集" openspec/specs/tlm-unit-assembly-surface/spec.md      # 归档前的 main spec
openspec validate cpptlm-tlm-unit-b7-ambiguity-implementation --strict  # change 级形态
```

- [ ] **Step 2: 归档后核对**（P3 之后）⇒ `grep -n "ADR-X.23.*F-14" openspec/specs/tlm-unit-assembly-surface/spec.md` ⇒ **0 命中**；`:160` 的 B-3 面 `host_` 句**仍在**；`:181`/`:195`/`:196` 三句仍蕴含「装配树内全集」

- [ ] **Step 3: 落序** ⇒ delta 归档**不先于** architect SU（`ADR-X.22:348`）—— ✅ 已满足（SU 在 2026-12-11 已落盘）

---

### Task 10: 收口（AC-11 + 遗留清扫）

- [ ] **Step 1: AC-11** 核对登记行 + 四方分工表（① 契约语义 / **A 实现面 + delta + 判别用例** / ③ 治理面 / B F-14 残余）⇒ 不重复写

- [ ] **Step 2: 遗留清扫** ⇒ 无 TODO / 半截实现 / 临时探针 / 被 skip 的测试 / 变异残留（`git diff --stat -- src/ include/` 为空 + `grep -rn "MUTATION\|TEMP-PROBE"` 0 命中）

- [ ] **Step 3: `openspec validate <change> --strict` = valid**

## 变更历史

| 版本 | 改动 | 来源 |
|---|---|---|
| v1.0 | 初稿：9 Task · TDD 5 步 · delta 手写说明 · T1~T16 映射 · 变异两变体 · 零回归差集口径 | `rdd-builder` P1 |
