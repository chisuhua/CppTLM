# cpptlm-tlm-unit-b7-ambiguity-implementation — 设计（实现记录）

> 判据真源 = `docs/adr/ADR-X.22-tlm-unit-assembly-surface-contract.md` 的 **2026-12-11 候选集口径裁定 SU**（K1+T1 · 裁决一~八 + 验收矩阵 T1~T16）**+ 2026-12-12 验收矩阵口径修正 SU**（T3 改正控 · T12 同步 · 判别力归属表）。
> ⚠️ 两条 SU 的关系：2026-12-12 条**取代** 2026-12-11 条的**验收矩阵相关单元格**（冲突处以 2026-12-12 条为准）⇒ proposal 的 AC-3 / AC-5 字面（仍写「T3 为判别载体」「T12 变体① ⇒ T1/T2/T3 全红」）**已被 SU 取代**，以本文件 §3 的实测表为准。
> ⛔ 零 `group:` 全局解析机制改动 · ⛔ 不引入 visited · ⛔ 不动 F-14 全量。

## 1. 实现改动（两处，均在 `src/core/module_factory.cc`）

| # | 位置 | 改动 | 判别用例 |
|---|---|---|---|
| ① | `collect()`（`:828-848`） | 同名实例**不再剪掉其子树**：不同来源 ⇒ 登记歧义 + **仍递归**；同来源 ⇒ 不登记 + **仍递归** ⇒ 同名模块的子树内容不再丢失 | **T1 / T2** |
| ② | Step 6 `group:` 命中判定（`:1073` / `:1096`，src 侧 + dst 侧） | 按 **实例名部分** 比较（`parsePortSpec(n).first`）⇒ dotted 成员（`dup.pkt_out`）不再漏判 | **T9** |

⚠️ **⛔ 不引入 visited**：按名 visited 会合并同名不同对象并重造剪枝缺口；全局按指针 visited 会漏掉第二条来源路径 ⇒ 隐藏跨来源歧义。合法装配是 `unique_ptr` 有限树 ⇒ 期望 `O(N)`、栈 `O(depth)`。

## 2. 判别力证据（红 → 绿）

| 用例 | 性质 | 修复前 | 修复后 | 变异 |
|---|---|---|---|---|
| **T1** 两壳各含同名模块 `m`，其内各有同名 leaf `dup` | 判别载体 | ❌ 红（stderr = 「跨平面连接被拒」⇒ **非**专属消息） | ✅ 绿（专属消息 + `dup`） | 变体① ⇒ 红 |
| **T2** 「三层嵌套」 | 判别载体（**同来源**嵌套） | ❌ 红 | ✅ 绿（含**实际对象链结构断言**） | 变体② ⇒ 红 · 变体① ⇒ 红 |
| **T3** 同一子树根下的同名兄弟模块（**正控**：`r.ok == true` + 无专属消息） | 正控 / 契约守卫 | ✅ 绿 | ✅ 绿 | 变体① ⇒ 绿（符合正控预期） |
| **T9** dotted `group:` 成员按实例名部分命中 | 判别载体 | ❌ 红 | ✅ 绿 | 变体① ⇒ 红 · 变体③ ⇒ 红 |
| **T4** 不同 root 的同名**模块**被 `group:` 命中（**与 T3 成对**：仅来源关系不同） | 契约守卫 | ✅ 绿 | ✅ 绿 | — |
| **T5** 顶层模块与壳内 leaf 同名（module ↔ 非模块对象） | 契约守卫 | ✅ 绿 | ✅ 绿 | — |
| **T6** 歧义集扩大**本身**不报错（无 `group:` / 无关唯一名） | 正控 | ✅ 绿 | ✅ 绿 | — |
| **T7** `group:` 命中歧义名且该名在 `exclude` 列表 ⇒ **仍**硬错误（判定在 `exclude` 过滤**前**） | 契约守卫（**由 `V22-10` 归位**，见 §5 交办） | ✅ 绿 | ✅ 绿 | — |
| **T8** `group:` 成员为 wildcard（`b7t8*`）⇒ 展开名同样检查（另测字面成员） | 行为取证 | ✅ 绿 | ✅ 绿 | — |
| **T10** perspective：同一组物理重名 ⇒ **内层不歧义 / 外层歧义** | 行为取证 | ✅ 绿 | ✅ 绿 | — |
| **T11** 声明顺序反转 / 同拓扑重跑 ⇒ 报出的**歧义名集合**一致（期望集合显式 = `{m, dup}`） | 行为取证（+ 兼承 T1 的剪枝缺口判别力） | ❌ 红 | ✅ 绿 | 变体① ⇒ 红（集合退化为 `{m}`） |
| **T15** 顶层模块名被 `group:` 引用 ⇒ 不误判（退化读法防护） | 正控 | ✅ 绿 | ✅ 绿 | — |

⚠️ 全部用例断言**专属错误消息 + 被命中名字**（⛔ 不断言 `ok == false` 即可）⇒ 排除「任何硬错误都算通过」的假绿（修复前 T1/T2/T9 的 stderr 是「跨平面连接被拒」这一**别的**硬错误 ⇒ 假绿被排除）。
⚠️ T8 / T10 / T11 的对端用 **RouterTLM + 数字端口**（同 T4 / T5 口径）⇒ 这三个用例的 stderr **只剩**被测语义 ⇒ 排除「别的硬错误掩盖被测语义」的读码歧义。

## 3. 决定性变异（T12 · 实测表 · **2026-12-12 SU 期望表逐条吻合**）

> 口径：在**提交 tip 的 worktree** 上应用变异 ⇒ 增量构建 ⇒ 跑 `[b7-ambiguity]` ⇒ **绑定具体 case 名**留档 ⇒ 立即恢复 ⇒ `git diff --stat -- src/ include/` 为空 + `grep -rn "MUTATION"` 0 命中。

| 变体 | 改动 | 实测（case 名级） | 与 2026-12-12 SU 期望表 |
|---|---|---|---|
| **① 全量恢复剪枝** | `collect()` 的「同名仍递归」改回 `continue` | **T1 红 · T2 红 · T9 红 · T11 红**；T3/T4/T5/T6/T7/T8/T10/T15 绿 | SU 表 ① 行 = T1🔴 T2🔴 T3🟢 T9🔴 ⇒ **逐条吻合** ✅（T11 额外红 = 期望集合显式化 ⇒ 兼承 T1 的剪枝缺口判别力，**非**偏差） |
| **② 半修版（仅对同来源保留剪枝）** | `if (it->second == root) continue;` + 不同来源仍递归 | **仅 T2 红**（T1/T3/T9 绿） | SU 表 ② 行 = T2🔴（其余绿）⇒ **吻合** ✅（2026-12-11 原写「仅 T3 红」已被 SU 推翻，以 SU 为准） |
| **③ 判定点回退**（collect 保持不剪枝） | `instance_part = n`（完整字符串比较，src + dst 两处） | **仅 T9 红**（T1/T2/T3/T4/T5/T6/T7/T8/T10/T11/T15 绿） | SU 表 ③ 行 = T9🔴（其余绿）⇒ **逐条吻合** ✅ |

⚠️ 三次变异后 `git diff --stat -- src/ include/` 均恢复为空 · `grep -rn "MUTATION-T12\|B7-PROBE"` **0 命中**。

### 3.1 counterfactual witness 限期调查（AC-9 · 四选一）

**构造**：临时禁用 B-7 命中守卫（`if (false && ambiguous_names.count(instance_part))`）⇒ 观察「去掉守卫 ⇒ 产生错误绑定」到底发生什么。探针为**临时用例**（`PROBE T12-4`，测完即删，`grep -rn "PROBE"` 0 命中）；诊断输出落独立文件（Release 下 DPRINTF 不编译 ⇒ stderr 观测不到告警）。

| 探针 | 形态 | 实测（ok / stderr / 绑定态） | 归类 |
|---|---|---|---|
| **W1** | **裸名**成员 + 重复实例**只在嵌套壳内**（ADR 危害链的形态） | `ok=1` · stderr **完全为空** | **no-op**（连接被**静默丢弃**；Release 下连 DPRINTF 告警都没有 ⇒ 装配成功但连接不存在） |
| **W2** | **dotted** 成员（`dup.pkt_out`）+ 重复实例**只在嵌套壳内** | `ok=1` · stderr **完全为空** | **no-op**（同上） |
| **W3** | **dotted** 成员 + 同名实例**同时存在于本层** | `ok=0` · `peer.pkt_in` **已被绑定**（`isBound()==true`）· stderr = 「跨平面连接被拒（Step 7c 重复处理 `group:` 引用所致）」 | **错误绑定**（绑定**确实发生**，但落在**本层**那个同名实例上 ⇒ 按名**静默择一**；嵌套副本未被连上） |
| **W4** | **裸名**成员 + 本层同名实例是 **TlmUnit** | `ok=0` · stderr = 「通配/group 展开命中 TlmUnit 实例（未指定端口标签）」 | **PPR-15**（本层 TlmUnit 实例 ⇒ 先硬错误 ⇒ 守卫在此形态下**冗余**） |

> **四选一结论（跨壳形态 = ADR 危害链的形态）：`no-op`。**
> **理由**：`ModuleGroup::resolve()` 返回**字符串**、**不取实例指针** ⇒ 绑定目标由**当前 factory 的局部表**（`module_instances` / `object_instances`）**按名**查找 ⇒ 只存在于**嵌套壳内**的名字**无法**被外层绑定 ⇒ 去掉守卫 ⇒ 连接被**静默丢弃**（W1 / W2）⇒ **⛔ 不是**「跨壳错连」。
> ⚠️ **子形态如实记录**：同名实例**同时存在于本层**时（W3）⇒ 绑定**确实发生**且落在本层那个 ⇒ 归「**错误绑定**」；本层同名实例是 TlmUnit 时（W4）⇒ 归「**PPR-15**」。
> ⛔ 本条**不**声称「已证跨壳错连」⇒ architect 回填 V22-21 时须保留「R7 部分闭合 / 跨壳错连未被证实」限定（proposal 风险 R8）。

### 3.2 T13 零回归差集（AC-6）

**口径** = 同一棵工作树、**仅实现侧回退**（`git show 9ffebe61^:src/core/module_factory.cc` = B-7 实现前的文件）⇒ 增量重建 ⇒ 采集 **前后 pass 集合**（键 = case 名 + 结果）⇒ **逐项差集**（⛔ 非仅比计数）。

**覆盖范围**（命令取，非人工列举）：

| 范围 | 命令 | 结果 |
|---|---|---|
| `group:` 配置全命中 | `grep -rl '"group:' configs/ examples/` | **6** 份 JSON（`configs/base.json` / `cpu_group.json` / `example_emitter_soc.json` / `wildcard_patterns.json` + `examples/demo_configs/{dual_cluster,soc_cluster}_soc.json`）⚠️ planner 记「7 份」含 `.py` 生成器（`examples/generate_hierarchical_configs.py` / `demo_hierarchical_configs.py` / `demo_e2e_hierarchical_soc.py`）⇒ 其产物即上述 2 份 JSON |
| 配置冒烟（前 / 后各跑一次） | `cpptlm_sim <config> --cycles 50` | **5** 份可独立运行者 rc=0 且输出**逐字节相同** ✅（`configs/base.json` 是 `$ref` **片段**（缺 `configs/common/modules.json`）⇒ **不可独立运行** ⇒ 由 `[config]` 继承测试覆盖） |
| 测试面 | `[json-assembly],[group],[config],[hierarchy],[wildcard],[simmodule],[gpu],[dgpu_soc_timing],[minimal_dgpu_soc]` | **259** 例（前 = 255 pass / 4 fail；后 = 259 pass / 0 fail） |

**差集结果**：

| 集合 | 内容 | 判据 |
|---|---|---|
| **回归差集**（前 PASS \ 后 PASS） | **0 项** | ✅ **必须为空** ⇒ 满足 |
| **新增集**（后 PASS \ 前 PASS） | **4 项** = `B7 T1` / `B7 T2` / `B7 T9` / `B7 T11` | 预期：正是依赖新实现的 4 例 ⇒ 其余 8 例（B-7 集内）在前后**皆绿** = 契约守卫 / 正控不回归 |

⚠️ `configs/library_gpu_demo.json`（**无** `group:` 且连接为空）**未**充当「group 零新增报错」的核心证据（仅可作崩溃 / 性能回归）——本轮**未**使用它作核心证据。

### 3.3 T14 单跑 + 套件跑（AC-8）

**发现并修复**：T2 的**结构断言块**直接调 `factory.instantiateAll`（不经 `run_factory`）⇒ 漏 `ensure_registered()` ⇒ **单跑红 / 套件绿**（夹具顺序依赖；同 V22-2 专测的既有缺陷体例）⇒ 已补该调用（commit `409c1dd9`）。

**修复后逐例**（`./build/bin/cpptlm_tests "B7 T<n>*"` 单跑 vs `[b7-ambiguity]` 套件跑）：

| 用例 | 单跑 | 套件跑 | 一致 |
|---|---|---|---|
| T1 / T2 / T3 / T4 / T5 / T6 / T7 / T8 / T10 / T11 / T15 | 0 failed | 0 failed | ✅ 全部一致 |

⚠️ 另扫了本文件 `[json-assembly]` 的**全部 80** 个 case 名单逐个单跑 ⇒ **0** 个单跑红 ⇒ 无其它夹具顺序依赖遗留。

## 4. ⚠️ 已发现的两处**夹具 / 判据口径**问题（须回报 architect）

### 4.1 ✅ 更正（2026-12-12）：**T2 有效** —— 上一版的「夹具无效」结论**错误**（已撤回）

**上一版结论（错误，已撤回）**：「T2 的『三层嵌套』实际只建出两层 ⇒ 夹具无效（与 T1 等价）」。
**撤回依据**（architect SU 修正 + builder 复核）：
- 探针输出「顶层 `owner_of` 无 `m2`」**不能**推出第二层不存在 —— `owner_of` 是「名字 → 单一来源」map，**第二个同名 `m` 本就不产生新键** ⇒ 无该键是**必然**现象，与层数无关。
- 上一版把「探针未见 `m2`」当成层数证据 ⇒ **推理无效**（同一类「未经推导就下结论」的风险）。
- **直接反证**：变体②（仅对同来源保留剪枝）下 **T1 绿 / T2 红** ⇒ 若 T2 ≡ T1 则不会出现该差分 ⇒ **T2 确实是三层且具备独立判别力**。
- **正向复核（2026-12-12）**：T2 已补**实际对象链结构断言**（逐侧确认「外层 `m` 是 SimModule → 其内部另有**同名** `m` → 最内部存在 `dup`」，且 `m_inner != m_outer`）⇒ **断言通过** ⇒ 三层确实建出。

⇒ **T2 保留**（承载「**同来源**嵌套同名模块 ⇒ 其子树内容丢失」这一缺口）⇒ V22-21 的**完整 T 轴**总账成立（不同 root = T1 / 同来源嵌套 = T2）。

### 4.2 SU 的 T3 原文假设与实现的**逐层剪枝**语义冲突 ⇒ T3 改为正控（✅ 已由 architect 2026-12-12 SU 落定）

- SU 的 T3 假设：「`y` **只**存在于旧实现会剪掉的那次同名模块的子树内 ⇒ 修复前不命中」。
- **实测**：剪枝是**逐层**发生的 ⇒ 被剪的是「**第二个遇到的**同名模块」⇒ 它的**整个子树内容丢失**（该子树内的名字连 `owner_of` 都进不去）⇒ 于是「任何另一来源也有该名」的构造**在修复前就已命中** ⇒ 原 T3 **无判别力**。
- ⇒ T3 改为**正控**（契约守卫，修复前后皆绿）：同一子树根下的同名兄弟 **SHALL NOT** 视为歧义（main spec `:196`）⇒ 断言 stderr **不含**专属消息 + `r.ok == true`。
- ⇒ 「同名模块的子树内容不丢」这一缺口的**判别力载体 = T1**（+ 修正后的 T2）。

## 5. 未闭合项（本回合状态）

| # | 项 | 状态 | 说明 |
|---|---|---|---|
| 1 | **T2 夹具修正 + 重测**（含变体② 重测） | ✅ **已闭合** | 见 §4.1 + §3 |
| 2 | T4 / T5 | ✅ **已落地** | T4 与 T3 = **仅来源关系不同**的成对夹具（T4 必触发专属硬错误 / T3 必装配成功）· 两者为**契约守卫** |
| 3 | T6 正控 / T15 退化读法 | ✅ **已落地** | T6 = 歧义集扩大本身不报错 · T15 = 顶层模块名被引用不误判 |
| 3a | **T7 exclude 前判定 / T8 wildcard / T10 perspective / T11 顺序无关 / T14 单跑+套件** | ✅ **已落地** | 见 §2 / §3.3 |
| 3b | **变体① / ③ 在 T2/T3 加固后复跑** | ✅ **已闭合** | 见 §3（绑定 case 名留档） |
| 4 | **T13 零回归差集** | ✅ **已闭合** | 见 §3.2（回归差集 = 0） |
| 5 | **witness 限期调查**（AC-9） | ✅ **已闭合** | 四选一 = **no-op**（跨壳形态）+ W3/W4 子形态如实记录 ⇒ 见 §3.1 |
| 6 | **AC-1 delta 四语义逐句核对** | ◐ | delta 已写且 `openspec validate --strict` = valid（正文 452 字符 < 500）；**归档后**的逐句核对待 P3（见 §7） |
| 7 | **T7 的证据口径更正** | ⛔ **交办 architect** | 本 change 已把该用例的标题 / tag 由 `V22-10` 改到 **B-7 / V22-21 面**（tag `[b7-ambiguity]`）⇒ `[v22-10]` 的用例计数 **3 → 2**；⚠️ **同批更正** `.rddf/reviews/cpptlm-tlm-unit-v22-evidence-backfill-{verify,handoff}.md` 中的用例计数与过滤口径属 **architect 写集** ⇒ **builder 不得自改** ⇒ 登记为交办条目（见 §6 交办清单） |
| 8 | **AC-11 登记行 + 四方分工** | ◐ | 登记行已存在（planner 侧）· 分工表待本 change 的 design / handoff 引用 |
| 9 | **P2.5 / P3 归档** | ⏳ | P2.5 = **HARD pause**（需 user 裁决）· P3 前置 = verifier 验收 + 归档门 |

## 6. 交办清单（**本 change 不执行，只登记**）

### 6.1 AC-11 四方分工（**各处不重复写同一职责**）

| 方 | 载体 / 范围 | 本 change 的关系 |
|---|---|---|
| ① **契约语义决策包** | `cpptlm-tlm-unit-b7-ambiguity-candidate-set` | AC-1 已由 architect 2026-12-11 SU 闭合；AC-3 / AC-5 / AC-7 **转交本载体**执行 |
| **本载体** | `cpptlm-tlm-unit-b7-ambiguity-implementation` | **实现面**（`collect()` + 判定点）+ **delta 面**（4 条语义）+ **判别用例**（T1~T11 / T15） |
| ③ **治理面** | `cpptlm-tlm-unit-v22-residual-governance` | AC-2 waiver（③）+ **具名载体登记**（`cpptlm-module-group-instance-registry-fix`）⇒ 本载体**不重复写** |
| B **F-14 残余** | `cpptlm-module-group-instance-registry-fix` | 组表覆盖 / 跨装配残留 / 失败清理误摘 ⇒ 本载体**不修 F-14 全量**（⛔ 不引入 visited） |

### 6.2 交办条目

| 承接方 | 事项 | 载体 / 位置 |
|---|---|---|
| **architect** | ① **V22-21 回填**：本 change 已交付「实现 + 判别用例 + 零回归差集」⇒ 回填 V22-21（⛔ **保留**「R7 部分闭合 / 跨壳错连未被证实」限定 —— 见 §3.1 的 witness 结论 `no-op`）· ② **T7 计数口径更正**：同批更正 `.rddf/reviews/cpptlm-tlm-unit-v22-evidence-backfill-{verify,handoff}.md` 中「`[v22-10]` 3 例」⇒ 现为 **2 例**（该用例已归位到 `[b7-ambiguity]`）· ③ `ADR-X.22` 的 2026-12-12 SU「6.5 交办①」第 ③ 项（delta 的「只在一侧出现却被要求登记为跨来源歧义」场景）已随 delta 修正闭合 ⇒ 回填确认 | `docs/adr/ADR-X.22…`（⛔ builder 不写） |
| **architect** | ④ **witness 结论的处置**：`no-op` ⇒ 「跨壳错连」在当前解析机制下**不可达** ⇒ V22-21 的措辞是否需要相应收窄（**架构取舍**，builder 不得自行决定） | `docs/adr/ADR-X.22…` |
| **planner** | ⑤ 「`group:` 配置 7 份 vs 6 份」计数口径（planner 实测 7 含 `.py` 生成器；builder 按命令取 = **6 份 JSON**）⇒ 登记口径对齐 | `.rddf/improvement-suggestions.md` |

## 7. 归档后核对清单（P3 执行 · AC-1）

- [ ] `grep -n "候选集" openspec/specs/tlm-unit-assembly-surface/spec.md` **逐处**确认 `:181` / `:195` / `:196` 三句仍蕴含「装配树内全集」
- [ ] `grep -n "ADR-X.23.*F-14" openspec/specs/tlm-unit-assembly-surface/spec.md` ⇒ **0 命中**
- [ ] `:160` 的 B-3 面 `host_` 句**仍在** · `:181` 的 `host_` 句**已删**
- [ ] `openspec validate cpptlm-tlm-unit-b7-ambiguity-implementation --strict` = valid
- [ ] 遗留清扫：`grep -rn "TODO\|FIXME\|MUTATION\|B7-PROBE\|TEMP-PROBE\|PROBE-T12" src/ test/` ⇒ **0 命中**
- [ ] ⛔ **不勾 V22-21、不转 Accepted**（属 architect）

## 8. 变更历史

| 版本 | 改动 | 来源 |
|---|---|---|
| v1.0 | 初稿：实现两处改动 + T1/T2/T3/T9 + T12 三变体 + §4 两处夹具/判据口径问题 | `rdd-builder` P2（2026-12-12） |
| v2.0 | T4/T5/T6/T15 落地 + T7 归位 + T8/T10/T11 落地 + T14（发现并修复 T2 的 `ensure_registered()` 缺失）+ 变体①/③ 复跑（绑定 case 名）+ T13 零回归差集（回归差集 = 0）+ witness 四选一（`no-op`）+ §6 交办清单 | `rdd-builder` P2 续（2026-12-12） |
| v2.1 | **验收期发现并修复**：verifier 取证发现 **AC-1 ③ 缺口** —— delta 的「歧义名集合口径」场景把 main spec `:196` 的 F-14 指针**整句丢弃**（既非正向替换、也非正确移除）⇒ 归档后契约面将**失去**残余风险载体指针 ⇒ 已**正向补入** `ADR-X.22` F-14 + 具名载体 `cpptlm-module-group-instance-registry-fix`（ADR「裁决八」planner delta 范围 ③ + T16 ① 的要求）⇒ requirement body 长度不变（452 < 500）+ `openspec validate --strict` 仍 = valid | `rdd-verifier` 反馈（2026-12-12） |
