# cpptlm-tlm-unit-b7-ambiguity-implementation — 交接包（builder → architect / verifier）

> **落点**：`openspec/changes/cpptlm-tlm-unit-b7-ambiguity-implementation/`（proposal / design / tasks / delta spec）
> **判据真源**：`docs/adr/ADR-X.22-tlm-unit-assembly-surface-contract.md` 的 **2026-12-11 候选集口径裁定 SU**（K1+T1 · 裁决一~八）+ **2026-12-12 验收矩阵口径修正 SU**（T3 改正控 · T12 同步 · 判别力归属表）
> **本包只交证据与交办事项**；⛔ **不勾 V22-21**、⛔ **不转 Accepted**（`ADR-X.22` 仍 23/24 · 仍 Proposed）

---

## 1. 本载体交付了什么

| 交付 | 位置 | 状态 |
|---|---|---|
| 实现两处（`collect()` 同名不剪枝 + `group:` 命中判定按实例名部分） | `src/core/module_factory.cc` | ✅ 已落地（commit `9ffebe61`） |
| 判别用例 T1~T11 / T15（tag `[b7-ambiguity]`，共 **12** 例） | `test/test_tlm_unit_json_assembly.cc` | ✅ 全绿（49 assertions） |
| `exclude` 用例**归位**（`V22-10` → B-7 / V22-21 面，tag `[b7-ambiguity]`） | 同上 | ✅ `[v22-10]` 计数 **3 → 2**（⚠️ 计数口径更正 = architect 交办，见 §5） |
| main-spec delta（4 条语义） | `openspec/changes/<change>/specs/tlm-unit-assembly-surface/spec.md` | ✅ `openspec validate --strict` = valid（正文 452 字符 < 500） |

## 2. AC 逐条证据索引（细节见 `design.md`）

| AC | 证据 | 结论 |
|---|---|---|
| AC-2（实现 K1+T1） | `design.md` §1 + §3（三次变体后 `git diff --stat -- src/ include/` 为空） | ✅ |
| AC-3（T1/T2/T3 专属消息 + 判别力） | `design.md` §2 + §4 | ✅（T3 改正控 = architect 2026-12-12 SU 落定） |
| AC-4（T4/T5/T9/T10） | `design.md` §2（T10 = 内层不歧义 / 外层歧义） | ✅ |
| AC-5（T12 决定性变异） | `design.md` §3（变体①/②/③ 全部**绑定 case 名**） | ✅ 与 2026-12-12 SU 期望表**逐条吻合** |
| AC-6（T13 零回归差集） | `design.md` §3.2 | ✅ 回归差集 = **0** |
| AC-7（`exclude` 用例归位） | `design.md` §5 第 7 项 | ◐ **本载体侧已归位**；⛔ **同批更正已入库证据报告的计数口径 = architect 写集**（交办 = 本包 §5 的 A2） |
| AC-8（T6/T8/T11/T14/T15） | `design.md` §2 + §3.3 | ✅ |
| AC-9（witness 四选一） | `design.md` §3.1 | ✅ 结论 = **`no-op`**（见 §3） |
| AC-10（落序守卫） | proposal 引用 architect SU commit + 实现与 delta 同批 | ✅ |
| AC-11（登记行 + 分工） | `design.md` §6.1 四方分工表 + §5 第 8 项 | ◐ 登记行在 planner 侧 |
| AC-1（delta 四语义逐句核对） | `design.md` §7 归档后核对清单 | ⏳ **待 P3 归档后**逐句核对 |

## 3. **counterfactual witness 限期调查（AC-9）—— 四选一结论**

> 构造：临时禁用 B-7 命中守卫（`if (false && ambiguous_names.count(instance_part))`）⇒ 观察「去掉守卫 ⇒ 产生错误绑定」到底发生什么。
> 探针为**临时用例**（`PROBE T12-4`），测完即删（`grep -rn "PROBE" src/ test/` ⇒ **0 命中**）；诊断输出落独立文件（Release 下 DPRINTF 不编译 ⇒ stderr 观测不到告警）。

| 探针 | 形态 | 实测 | 归类 |
|---|---|---|---|
| **W1** | **裸名**成员 + 重复实例**只在嵌套壳内**（ADR 危害链形态） | `ok=1` · stderr **完全为空** | **no-op** |
| **W2** | **dotted** 成员 + 重复实例**只在嵌套壳内** | `ok=1` · stderr **完全为空** | **no-op** |
| **W3** | **dotted** 成员 + 同名实例**同时存在于本层** | `ok=0` · `peer.pkt_in` **已被绑定** | **错误绑定**（绑定落在**本层**那个 ⇒ 按名静默择一） |
| **W4** | **裸名**成员 + 本层同名实例是 **TlmUnit** | `ok=0` · 「通配/group 展开命中 TlmUnit 实例」 | **PPR-15** |

### ⇒ 四选一结论：**`no-op`**（跨壳形态 = ADR 危害链的形态）

**理由**：`ModuleGroup::resolve()` 返回**字符串**、**不取实例指针** ⇒ 绑定目标由**当前 factory 的局部表**按名查找 ⇒ 只存在于**嵌套壳内**的名字**无法**被外层绑定 ⇒ 去掉守卫 ⇒ 连接被**静默丢弃**（W1 / W2：装配**成功**、stderr **完全为空**、连接不存在）⇒ **⛔ 不是**「跨壳错连」。

⚠️ **子形态如实记录**（不并入主结论）：本层同时存在同名实例时（W3）⇒ 绑定**确实发生**且落在本层那个 ⇒ 归「**错误绑定**」；本层同名实例是 TlmUnit 时（W4）⇒ 归「**PPR-15**」。

⛔ **不声称「已证跨壳错连」** ⇒ architect 回填 V22-21 时须**保留**「R7 部分闭合 / 跨壳错连未被证实」限定（proposal 风险 R8）。

## 4. 零回归差集（AC-6 · T13）

**口径**：同一棵工作树、**仅实现侧回退**（`git show 9ffebe61^:src/core/module_factory.cc`）⇒ 增量重建 ⇒ 采集前后 **pass 集合**（键 = case 名 + 结果）⇒ **逐项差集**（⛔ 非仅比计数）。

```bash
# 覆盖范围（命令取，非人工列举）
grep -rl '"group:' configs/ examples/            # ⇒ 6 份 JSON（+ 3 份 .py 生成器，其产物即其中 2 份）
./build/bin/cpptlm_tests "[json-assembly],[group],[config],[hierarchy],[wildcard],[simmodule],[gpu],[dgpu_soc_timing],[minimal_dgpu_soc]" \
    --reporter junit --out <file>.xml             # ⇒ 259 例
for c in configs/cpu_group.json configs/example_emitter_soc.json configs/wildcard_patterns.json \
         examples/demo_configs/dual_cluster_soc.json examples/demo_configs/soc_cluster.json; do
  ./build/bin/cpptlm_sim "$c" --cycles 50        # ⇒ rc=0，前后输出逐字节相同
done
```

| 集合 | 内容 | 判据 |
|---|---|---|
| **回归差集**（前 PASS \ 后 PASS） | **0 项** | ✅ 必须为空 |
| **新增集**（后 PASS \ 前 PASS） | **4 项** = `B7 T1` / `B7 T2` / `B7 T9` / `B7 T11` | 预期（依赖新实现的 4 例）；其余 8 例前后**皆绿** |
| 配置面 | 5 份可运行 `group:` 配置 rc=0 且输出**逐字节相同** | ✅ |

⚠️ `configs/base.json` 是 `$ref` **片段**（缺 `configs/common/modules.json`）⇒ **不可独立运行** ⇒ 由 `[config]` 继承测试覆盖。
⚠️ `configs/library_gpu_demo.json`（**无** `group:` 且连接为空）**未**充当「group 零新增报错」的核心证据。

## 5. ⛔ 交办 architect（本载体**不执行**）

| # | 事项 | 载体 / 位置 | 备注 |
|---|---|---|---|
| **A1** | **V22-21 回填**：本载体已交付「实现 + 判别用例 + 零回归差集 + witness 调查」⇒ 可回填 V22-21；⛔ **保留**「R7 部分闭合 / 跨壳错连未被证实」限定 | `docs/adr/ADR-X.22…` | ✅ **已闭合（2026-12-13 · architect）**：`:237` 已勾选 + 追加回填标注（判据正文一字未改）· 「R7 部分闭合」限定与读法声明已保留 · ⛔ `Status` 仍 Proposed |
| **A2** | **T7 计数口径更正**：该用例已由 `[v22-10]` 归位到 `[b7-ambiguity]` ⇒ `.rddf/reviews/cpptlm-tlm-unit-v22-evidence-backfill-{verify,handoff}.md` 中「`[v22-10]` 3 例」**须改为 2 例**（⛔ 不得留下「报告说 3 例、实际 2 例」的不一致） | 同上两份报告 | ✅ **已闭合（2026-12-13 · architect）**：两份报告各落「文首更正块 + 3 处内联标注」（原值保留于文首）⇒ `[v22-10]` = **2 例 / 8 assertions** · 联合过滤 = **4 例 / 19 assertions**；变异判定 M1/M2/M2b 结论不变 |
| **A3** | **witness 结论的架构处置**：`no-op` ⇒ 「跨壳错连」在当前解析机制下**不可达** ⇒ V22-21 措辞是否需相应收窄（**架构取舍**，⛔ builder 不得自行决定） | `docs/adr/ADR-X.22…` | ✅ **已闭合（2026-12-13 · architect）**：处置 = **收窄限定而不改判据文本** —— `:237` 追加「◐ R7 部分闭合 / 跨壳错连面未关闭且未证实」+ 读法声明；SU 证据④记 witness = `no-op`（跨壳形态连接被静默丢弃、stderr 全空）并与 2026-12-11 SU 裁决三（`:378`）对齐 |
| **A4** | 2026-12-12 SU「6.5 交办①」第 ③ 项（delta 的「只在一侧出现却被要求登记为跨来源歧义」场景）已随 delta 修正闭合 ⇒ 回填确认 | `docs/adr/ADR-X.22…` | ✅ **已闭合（2026-12-13 · architect 复核）**：delta 已改为「**同一子树根下的同名兄弟 SHALL NOT** 视为歧义」（`openspec/specs/tlm-unit-assembly-surface/spec.md:189` 场景「歧义名集合口径（同名 + 不同来源）」）· 载体 = 正控用例 `B7 T3`（`test/test_tlm_unit_json_assembly.cc:1381`，与 `B7 T4` 成对）；⛔ 本行不重复记入 ADR（SU 证据① 已含 T3/T6/T15 正控） |

## 6. 交办 planner

| # | 事项 | 载体 |
|---|---|---|
| **P1** | 「`group:` 配置 7 份 vs **6** 份」计数口径对齐（planner 记 7 含 `.py` 生成器；builder 按命令取 = 6 份 JSON） | `.rddf/improvement-suggestions.md` |
| **P2** | AC-11 四方分工表的登记行同步（本载体 = **实现面 + delta 面 + 判别用例**） | `.rddf/improvement-suggestions.md` |

## 7. 验证入口（可复跑）

```bash
cd .rddf/wt/cpptlm-tlm-unit-b7-ambiguity-implementation
cmake --build build -j2
./build/bin/cpptlm_tests "[b7-ambiguity]"     # 12 例 / 49 assertions
./build/bin/cpptlm_tests "[json-assembly]"    # 55 例 / 272 assertions
./build/bin/cpptlm_tests "[v22-10]"           # 2 例（T7 归位后的计数）
openspec validate cpptlm-tlm-unit-b7-ambiguity-implementation --strict
```

## 8. 归档后核对（AC-1 · P3 执行）

见 `design.md` §7（`:181`/`:195`/`:196` 三句逐处核对 · `ADR-X.23.*F-14` 0 命中 · `:160` 的 `host_` 句仍在 · `:181` 的 `host_` 句已删 · 遗留清扫 0 命中）。
