# 交接包 — `cpptlm-tlm-unit-b7-ambiguity-candidate-set`（① 的 AC-9 / AC-5 / AC-7 交付面）

> **用途**：① 的交接包（AC-9 路径钉死）—— 承载 AC-5 的 `<500` 草案片段、AC-7 的落序建议与常驻闸判据、AC-3 的**最小事实产出**，并核对 change 预算。
> **日期**：2026-12-13 · **编写**：builder（`architect`/verifier 侧产物已分别落盘，本包只搬运与核对）
> **上游**：`.rddf/reviews/cpptlm-tlm-unit-b7-ambiguity-implementation-{verify,handoff}.md`（A 的验收与见证）、`ADR-X.22` 2026-12-11 SU / 2026-12-13 SU、`.rddf/improvement-suggestions.md`。

## 0. 一句话结论

① 的**决策面**已由 architect SU 闭合（K1+T1）、**实现面**已由 A 归档（12 例 `[b7-ambiguity]` + 三变异 + 回归差集 0）⇒ 本包补齐 ① 的**文本交付**：`<500` 草案片段、落序/常驻闸判据、最小事实产出。

## 1. 五份改进的登记与分工（五份摘要）

| 改进 | 定位 | 状态 | 本包关系 |
|---|---|---|---|
| `cpptlm-tlm-unit-b7-ambiguity-candidate-set`（①） | 契约语义决策包（候选集口径 + 排除项 + 三方映射） | 🔁 部分闭合（AC-5/AC-7/AC-9 由本包补齐） | **本包主体** |
| `cpptlm-tlm-unit-v22-evidence-backfill`（②） | 纯取证（V22-10 / V22-2 / V22-23） | ✅ 已归档（2026-12-11） | 计数口径已由 architect 更正（`[v22-10]` 2 例） |
| `cpptlm-tlm-unit-v22-residual-governance`（③） | 治理面（AC-2 waiver + 具名载体登记 + 交接包） | 🟡 待审查（AC-2/AC-7/AC-9 待其自身交接包） | 分工表由 ③ 的 AC-4 落定 |
| `cpptlm-tlm-unit-b7-ambiguity-implementation`（A） | 实现面（K1+T1 + delta + 判别用例） | ✅ 已归档（2026-12-13） | 本包的证据来源 |
| `cpptlm-module-group-instance-registry-fix`（B） | F-14 残余修复（组表覆盖 / 残留 / 误摘 / `delete`） | ✅ 已批准 · **ADR-X.24 = Proposed（决策已定稿，待立项）** | 与 ① 的分工 = 契约面 vs 实现/残余面 |

## 2. AC-3 的最小事实产出（唯一硬结论）

**变异实测（三变体，逐条绑定用例名；详见 A 的验收报告 §2）**：

| 变体 | 实现改动 | 被打断的用例 | stderr 首行（判定依据） |
|---|---|---|---|
| ① 全量恢复同名 `continue` | `collect()` 同名分支回到剪枝 | **T1 / T2 / T9 红**（T3 绿） | `[ModuleFactory] group: 引用命中跨层同名实例 '<name>' ⇒ 跨壳错连（拒绝）` |
| ② 仅对同来源保留 `continue` | 只跳过同 `ROOT` 的重名 | **仅 T2 红** | 同上 |
| ③ 判定点回退为完整字符串比较 | `parsePortSpec(n).first` → `n` | **仅 T9 红** | 同上（dotted 成员漏判） |

> ⚠️ 文案取自 `src/core/module_factory.cc:1087`（`fail_hard` 打印 `[ModuleFactory] <msg>`，`:770-772`）；**变体复跑的完整 stderr 未单独留档**（Release 下 `DPRINTF` 不编译，A 的取证以断言 + pass 集合为准）⇒ 本包只记**判定依据文案**，⛔ 不伪造原始输出。

**零回归（T13）**：同一工作树仅回退实现（`git show 9ffebe61^:src/core/module_factory.cc`）⇒ **前 255 例 / 后 259 例全绿**、**回归差集 = 0**、新增集 = 4 例（T1/T2/T9/T11）；配置面 = **5 份已入库可运行 `group:` 配置输出逐字节相同**（`soc_cluster_a.json` 未入库、需生成器；`base.json` 为模板片段、pre-existing `rc=139`）。

## 3. AC-5 的 `:181` 改写草案片段（⛔ 非 openspec delta · 352 字符 < 500）

> **口径**：草案仅供对照，**当前 main spec 的正文已由 A 的 delta 落地**（commit `83ee516a`，896 字符）。本片段演示「<500 字符」的压缩形态；是否替换现有正文属变更决策，**本包不主张替换**。

```
跨层同名实例本身 SHALL NOT 触发硬错误。候选集 = 本次装配子树（当前 factory 本层 + 其后代 internal factory）内任一工厂条目的**实例名**（不区分动态类型）；来源 = `LOCAL(F)` 或 `ROOT(r)`（r 的后代，不含 r 自身）；同名实例**不阻断**其子树遍历。当任一 `group:` 连接（dotted 成员按**实例名部分**、wildcard 展开名同样检查）的解析结果命中**≥2 个不同来源**的同名实例时，装配 SHALL 硬错误；该判定 SHALL 在 `exclude` 过滤**前**进行。未被 `group:` 引用的同名 SHALL NOT 报错。本条不建立实例名全局唯一性，亦不保证跨 factory / 跨装配的解析。
```

**长度**：352 字符（约束 = < 500）· **语义务必保留**：候选集范围 / 来源定义 / 同名不阻断遍历 / `group:` 命中 + dotted + wildcard / `exclude` 前判定 / 未引用不报错 / 不建立全局唯一性。

## 4. AC-7 的落序建议与常驻 grep 闸

**落序（建议序，同一 change 或同一归档窗口）**：

1. `## Purpose` 占位归零（独立先行合入 —— 使本 spec 自身 `--specs --strict` 可达 rc=0 的前提）；
2. `:181` 正文变更（本 change 已由 A 的 delta 落地并归档，**本项对 ① 而言已完成**）；
3. 合入后再**复测一次**（`## Purpose` 先合会改变正文长度与 issue 集合 ⇒ 既有复核结论须重取）。

**常驻 grep 闸（判据 + 落点，⛔ 不依赖一次性人工核对）**：

| # | 判据（rc=1 即红） | 建议落点 |
|---|---|---|
| G1 | `:181` 必须能 grep 到对应 SU 日期：`grep -c "2026-12-13" openspec/specs/tlm-unit-assembly-surface/spec.md` ≥ 1 **且** `grep -c "ADR-X.22" …spec.md` ≥ 1 | `scripts/test/` 新增 `spec_su_anchor_check.sh`（或并入既有 `docs_adr_index_check.sh`） |
| G2 | `grep -n "ADR-X.23.*F-14" openspec/specs/tlm-unit-assembly-surface/spec.md` ⇒ **0 命中** | 同上 |
| G3 | `grep -c "同一装配内跨层同名实例 SHALL 为硬错误" …spec.md` ⇒ **0**（旧全称句） | 同上 |

## 5. change 数量预算（KPI：Proposed ≤ 3）

- 当前 active change = **0**（`ls openspec/changes/ | grep -v archive` 为空）。
- 立项 B（`cpptlm-module-group-instance-registry-fix`）后 = 1；D3 若独立立项 = 2；≤ 3 ✅。
- ① 自身**不立项**（决策包，delta 已由 A 承担）⇒ 不占 slot。

## 6. 交办（本包确认的开放项）

| # | 事项 | 承接方 | 落点 |
|---|---|---|---|
| 1 | AC-5 的 `<500` 口径（草案片段 vs 最终正文）**仍待裁定** | ✅ **已钉死（2026-12-18 · 见 §7）** | ① 的 AC-5 |
| 2 | AC-7 的 G1~G3 常驻闸**尚未落测** | ✅ **已落测（2026-12-18 builder · 见 §7）** | `scripts/test/spec_su_anchor_check.sh` + ctest `spec_su_anchor_check` |
| 3 | ③ 的交接包（AC-2 / AC-7 / AC-9） | builder | `.rddf/reviews/cpptlm-tlm-unit-v22-residual-governance-handoff.md` |
| 4 | B 的立项（ADR-X.24 = Proposed，决策已定稿） | planner / builder（P0） | `openspec/changes/` |

## 7. 2026-12-18 收口（§6 #1 / #2 · builder）

- **#1 AC-5 `<500` 口径已钉死**：以 improvement `cpptlm-tlm-unit-b7-ambiguity-candidate-set` AC-5 注记为真源 —— 约束对象 = **交接包草案片段**（§3，352 字符 < 500）⇒ 不构成与基线矛盾。补充实测：main spec `:181` 现 **482 字符**（`len()` 字符数；896 为字节数）⇒ 两种读法均 < 500。
- **#2 G1~G3 常驻闸已落测**：
  - 新增 `scripts/test/spec_su_anchor_check.sh`（G1/G2/G3；spec 缺失 ⇒ exit 2，判据红 ⇒ exit 1，全绿 ⇒ exit 0），并在 `test/CMakeLists.txt` 注册 `add_test(NAME spec_su_anchor_check ...)`。
  - G1 锚点已补：spec `:181` 末尾追加 `（口径见 ADR-X.22 2026-12-13 SU）`（与 Purpose 修复同批 change `cpptlm-tlm-unit-assembly-surface-purpose-fix`）。
  - 实测：`bash scripts/test/spec_su_anchor_check.sh` ⇒ G1/G2/G3 3/3 通过（`2026-12-13 ×1 · ADR-X.22 ×3` · `ADR-X.23.*F-14` 0 命中 · 旧全称句 0 命中）· `ctest --test-dir build -R spec_su_anchor_check` ⇒ Passed。
