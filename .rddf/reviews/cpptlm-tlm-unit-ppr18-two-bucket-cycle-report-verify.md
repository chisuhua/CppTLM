# 验收报告 — `cpptlm-tlm-unit-ppr18-two-bucket-cycle-report`（PPR-18 两桶分别报出 · 2026-12-15）

> **change**：无 openspec change（`rdd-quick` 轻量路径 —— 1 源文件块 + 1 测试文件，**无 spec delta**，improvement 显式声明）
> **判据来源**（判据真源）：`.rddf/improvements/cpptlm-tlm-unit-ppr18-two-bucket-cycle-report.md` 的 **AC-1 ~ AC-7**（2026-12-15 user 批准）· 上游 = `ADR-X.22` 2026-12-09 `## Status Update`（`criterion=PPR-18`，方向裁定 = **按规范改实现**）
> **实现 commit**：`684feea6` · **计划**：`.rddf/plans/cpptlm-tlm-unit-ppr18-two-bucket-cycle-report.md`
> **验收人**：`verifier` · **日期**：2026-12-15 · **已用轮次**：1 / 3

## 一、结论

| 项 | 结果 |
|---|---|
| AC 判定 | **AC-1 ~ AC-7 全部 ✅**（0 fail / 0 partial） |
| 判别用例 | `[directional-cycle]` **16 例 / 65 assertions** 全绿（`[b9]` 子集 7 例；新增 `DC-B9b` / `c` / `d`） |
| 决定性变异 | **2 处**独立复现（M1 / M3），逐条「破坏 ⇒ 必红 ⇒ 还原 ⇒ 复绿」，**红因均正确** |
| 零回归 | `[tlm_unit]` 154/1213 · `[assembly-scope]` 20/128 · `[module],[group]` 32/176 · `[json-assembly]` 55/272 · `[pcie]` 453/36777 —— 与 2026-12-14 handoff 快照**逐项相等** |
| 闸 | `cep_freeze_check` rc=0（105 产物 hash 一致）· `rddf_stage_gate` rc=0（0 项跳过）· `docs_adr_index_check` rc=0（73/73）· `docs_sync_check --strict` rc=0 |

## 二、AC 逐条判定（每条含工具证据）

| AC | 判据 | 取证 | 实测 | 判定 |
|---|---|---|---|---|
| **AC-1**（⭐ 决定性） | 双不相交环形态 ⇒ `检测到环` **恰 2** 次；每条路径首尾同节点；req 环与 resp 环**都在**（`->` 分段匹配） | `./build/bin/cpptlm_tests "[b9]"`（`DC-B9`） | 绿。断言面：`count_occurrences("检测到环") == 2` · `paths.size() == 2` · 每路径 `front() == back()` · `path_uses_nodes(p,"RqA","RqB")` ∧ `("RsC","RsD")` 两个 has_* 均为真。辅助函数 `cycle_paths()` 按 `" -> "` 分段取节点名做**等值**比较（⛔ 子串）—— 读码确认 `test_tlm_unit_directional_cycle.cc:373-404` | ✅ |
| **AC-2**（方向标识） | 双环时 `（Request）` / `（Response）` 各 1；**附带**断言 Request 先于 Response | `DC-B9` | 绿。`count_occurrences("（Request）") == 1` · `("（Response）") == 1` · `find("（Request）") < find("（Response）")` | ✅ |
| **AC-3**（单桶正向） | 仅 req ⇒ 只报 `（Request）`；仅 resp ⇒ 只报 `（Response）` | `DC-B9c` / `DC-B9d` | 绿。`DC-B9c`：`检测到环 == 1` · `（Request） == 1` · `（Response） == 0`；`DC-B9d` 对称 | ✅ |
| **AC-4**（同桶多环 ⇒ 至多一个 witness） | 同桶双环（`RqA↔RqB` + `RqC↔RqD`，均 Request）⇒ `检测到环（Request）` **恰 1** | `DC-B9b` | 绿。`count_occurrences("检测到环（Request）") == 1` · `（Response） == 0` | ✅ |
| **AC-5**（失败契约 + 实例表语义） | ① 无双写前缀 ② 前缀行数 2 / 1 ③ `connection_failed` 置位 + 返回 false ④ 实例表**未提交** | `DC-B9` / `DC-B9c` / `DC-B9d` + 变异 **M3** | 绿。`[ModuleFactory] [ModuleFactory] == 0` · `[ModuleFactory] == 2`（单环 == 1）· `REQUIRE_FALSE(r.ok)` · `instance_count == 0`；M3 反证 `instance_count` 变 `4/2/2` 必红 | ✅ |
| **AC-6**（零回归） | `[tlm_unit]` 全组 failures=0；既有单环用例仍绿 | `[tlm_unit]` / `[assembly-scope]` / `[module],[group]` / `[json-assembly]` / `[pcie]` | 全绿且计数与 handoff 快照**逐项相等**（见 §一） | ✅ |
| **AC-7**（tripwire 重新武装，可 grep） | `DC-B9` 断言 `RsC/RsD` **必须出现** + `检测到环` 恰 2 + 两标识各 1；注释含 `PPR-18` + `2026-12-09` + `SU` 溯源；不再含「现状锁定 / tripwire」**作为当前状态** | `grep` + 读码 | `grep -n "现状锁定"` **0 命中** · `PPR-18` / `2026-12-09` / `SU` 三要素在 `:342-348` 与 `:379` · `tripwire` 仅出现于「原 tripwire 已消费」一句（improvement 的 What Changes 3 **明文要求**的措辞，非「作为当前状态」）· `RsC/RsD` 由 `has_resp` 的**必须为真**断言覆盖（非「不得出现」） | ✅ |

## 三、决定性变异（verifier 独立复现 · 逐个实跑并还原复绿）

| 变异 | 形态 | 实测 | 结论 |
|---|---|---|---|
| **M1** | 还原为「首环即 `fail_hard` + `return false`」（= 变更前实现） | **4 例红 / 7 例**（`assertions 20: 16 passed, 4 failed`）：`DC-B9` 的 `检测到环 == 2` 变 `1 == 2`；`DC-B9`/`DC-B9b`/`DC-B9c`/`DC-B9d` 的方向标识断言 `0 == 1` | AC-1/AC-2/AC-3/AC-4 的断言面**有牙**；旧实现只报 1 条且无方向标识 |
| **M3** | 去掉提交点前的 `if (cycle_found) return false;`（改交末尾 `return !connection_failed`） | **4 例红 / 7 例**（`assertions 39: 35 passed, 4 failed`）：`DC-B9`/`-b`/`-c`/`-d` 的 `instance_count == 0` 变 `4/4/2/2 == 0` | AC-5④ **有牙** —— 钉住「失败装配不得提交实例表」（improvement 风险 R3） |

- 还原后 `git status --porcelain src/ test/` **空**、`git diff --stat -- src/ test/` **0 行** ⇒ 源码与 HEAD 逐字节一致；`[directional-cycle]` 复绿（16 例 / 65 assertions）。

## 四、实现要点（与 `plan.md` 一致）

- 环检测块：`bool cycle_found` + 两桶固定顺序（Request → Response）各取**至多一个** witness（`detect_cycle` 语义不变）+ 方向标识 `（Request）` / `（Response）` + **循环后** `if (cycle_found) return false;`（⛔ 不落到末尾 `return !connection_failed`，否则 `instances = std::move(...)` 会提交失败装配）。
- `detect_cycle` **签名/语义零变更**（`include/core/module_factory.hh:110` 未动）；`fail_hard` 语义未动（仍「打印 + 置标志」）；无 spec delta。

## 五、遗留清扫

- 改动面（`git diff 0c544414..HEAD -- src test scripts`）：**0** 条 `TODO` / `FIXME` / `#if 0` / 调试输出 / `.disabled`；无 `[.]`（skip）用例。
- 计划文件在位：`.rddf/plans/cpptlm-tlm-unit-ppr18-two-bucket-cycle-report.md`（TDD 5 步 + AC↔证据表）。
- **已知边界（非缺陷，improvement 已登记）**：① 同一方向多环只报一个（`detect_cycle` 只返回首环，AC-4 已锁为契约）② 共享节点的 req/resp 双环也会各报一条（未单独立例）③ 不假设环长（断言只要求 `size() >= 3`）。
- ⚠️ **工具面噪声（pre-existing）**：`scripts/build/format.sh --check` 对 `src/core/module_factory.cc` 与 `test/test_tlm_unit_directional_cycle.cc` 报「需要格式化」—— 实测 **HEAD 版本同样报**（把 HEAD 版本落到仓内再 `clang-format` 比对得 288 行差异），全仓共 33 个同类文件 ⇒ clang-format（22.1.6）与提交时版本漂移，**非本 change 引入**。本报告**不据此判红**，也不要求本 change reformat（会引入无关大 diff）。
- **范围外**：`P1-3`（归档基线 47→64 + force-add 11）不是本 change 的一部分；其双闸证据已在干净 worktree（`/tmp/opencode/fresh` @ `f0c41e2a`）上取得：`archive_verify_check` 64/64/64 rc=0 · `cep_registry_baseline_check` 98/43 rc=0。

## 六、已用轮次

1 / 3（`RDDF_VERIFIER_MAX_LOOPS` 口径）。本报告不触发重试。
