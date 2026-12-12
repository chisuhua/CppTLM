# 交接提示词 —— 新一轮会话用（`cpptlm-tlm-unit-b7-ambiguity-implementation`）

> **用法**：把本文件内容作为新会话的**第一条用户消息**（或直接说「按 `.rddf/handoffs/cpptlm-tlm-unit-b7-ambiguity-implementation.md` 接续」）。
> **生成时间**：2026-12-12 · **基线**：`origin/main` → `74f4594e`（合并了 worktree 分支的实现批次）

---

## 一句话任务

以 **builder** 角色接续 change `cpptlm-tlm-unit-b7-ambiguity-implementation`（候选集 **K1+T1** 落地载体）：补齐剩余用例与取证，完成 **T13 零回归差集** 与 **witness 四选一**，然后走 **P2.5 → P3 归档**（delta 合入 main spec + worktree 分支收口 + 交接给 architect 回填 `V22-21`）。

---

## 一、上下文（⛔ 不要重跑已完成的取证）

### 目标与决策来源
- `ADR-X.22`（`docs/adr/ADR-X.22-tlm-unit-assembly-surface-contract.md`）的 **V22-21** 判据（「同一装配内跨层同名实例 ⇒ `group:` 跨壳错连 ⇒ 硬错误」）因**契约语义未定** + **实现缺口**而不可勾选 ⇒ ADR 停在 **23/24**。
- architect 已于 **2026-12-11** 落「候选集口径裁定 SU」（**K1** = 单一符号命名空间 · **T1** = 同名不阻断子树遍历），并于 **2026-12-12** 追加「验收矩阵口径修正 SU」（T3 改**正控** + T12 期望表 + **判别力归属表**）⇒ **本 change 的判据矩阵以这两条 SU 为准**（详见 ADR 的「裁决一~八」）。
- 主 spec `:181` / `:195` / `:196` + `host_` 句删除 + F-14 指针 + dotted 实例名部分命中 ⇒ 已写成 delta（`openspec/changes/cpptlm-tlm-unit-b7-ambiguity-implementation/specs/tlm-unit-assembly-surface/spec.md`），`openspec validate --strict` = **valid**（正文 452 字符 < 500）。

### 已完成的实现（**勿重复实现**）
`src/core/module_factory.cc` 两处：
1. `collect()`（`:828-848`）：同名实例**不再剪掉其子树**（不同来源 ⇒ 登记歧义 + 仍递归；同来源 ⇒ 不登记 + 仍递归）。
2. Step 6 `group:` 命中判定（`:1073` / `:1096`，src + dst 两侧）：按 **实例名部分** 比较（`parsePortSpec(n).first`）⇒ dotted 成员不再漏判。
- ⛔ **不引入 visited**（按名会合并同名不同对象；全局按指针会漏来源路径）· ⛔ 不改 `ModuleGroup` 全局解析机制 · ⛔ 不改 `exclude` 判定顺序。

### 已落地的用例（`test/test_tlm_unit_json_assembly.cc`，tag `[b7-ambiguity]`）
| 用例 | 性质 | 断言要点 |
|---|---|---|
| **T1** | 判别载体 | 两**不同顶层**壳各含同名模块 `m`、其内各有同名 leaf `dup` ⇒ 专属硬错误 + `dup`（修复前红：stderr 是「跨平面连接被拒」这一**别的**硬错误 ⇒ 假绿被排除） |
| **T2** | 判别载体 | **三层**嵌套（同名模块 → 同名模块 → leaf）+ **对象链结构断言**（逐侧确认外层 `m` 是 SimModule → 内部另有**同名** `m` → 最内部有 `dup`，且 `m_inner != m_outer`）⇒ 结构断言**已通过** |
| **T3** | **正控** | 同一 root 下同名兄弟模块 + `group:` 引用 `m` 自身 ⇒ **`r.ok == true`** + stderr 无 B-7 专属消息（dst 用 `RouterTLM` 数字索引 ⇒ 不触发 PPR-15） |
| **T4** | 契约守卫 | 与 **T3** 成对（**仅来源关系不同**）：不同 root 的同名模块 ⇒ 必触发专属硬错误 |
| **T5** | 契约守卫 | 顶层模块 `x` + 壳内 leaf `x`（module ↔ 非模块对象同名）⇒ 专属硬错误 |
| **T6** | 正控 | 歧义集扩大**本身**不报错（无 `group:` 引用 / `group:` 成员为无关唯一名） |
| **T9** | 判别载体 | dotted `group:` 成员 `dup.pkt_out` ⇒ 按实例名部分命中 |
| **T15** | 正控 | 顶层模块名被 `group:` 引用 ⇒ 不误判（退化读法防护） |

### 已实测的变异（**期望表以 architect 2026-12-12 SU 为准**）
| 变异 | 期望 | 状态 |
|---|---|---|
| ① 全量恢复 `collect()` 的同名 `continue` | **T1 / T2 / T9 红**，T3 绿 | ⏳ **需在 T2/T3/T4 加固后复跑** |
| ② **仅对同来源**保留 `continue` | **仅 T2 红**（T1/T3/T9 绿） | ✅ **已实测**（2026-12-12） |
| ③ 判定点回退为完整字符串比较（`collect` 保持不剪枝） | **仅 T9 红** | ⏳ **需复跑** |

### 已知坑（⛔ 别再踩）
1. **探针推理无效的教训**：`owner_of` 是「名字 → **单一来源**」map ⇒ **第二个同名实例本就不产生新键** ⇒ 「探针未见 `m2`」**不能**推出「第二层不存在」。判层数必须用**实际对象链断言**。
2. **T3 的 dst 端不得命中 TlmUnit** ⇒ 否则 `:1170-1175` / `:1231-1235` 的 **PPR-15** 先硬错误 ⇒ `r.ok == true` 永不可满足 ⇒ **改 dst 端点**，⛔ 不得删 `r.ok` 断言（architect SU「6.1」纪律）。
3. **行为断言的拓扑必然装配失败** ⇒ 失败路径上 `instances` 未填充 ⇒ 取不到对象链 ⇒ **结构断言须用「不含 `group:` 连接」的形态**（装配成功）。
4. **构建成本**：worktree 内 `build/` 已完整 ⇒ 增量构建 ≈ 2-3 min（链接 1 GB 级 binary）；⚠️ **不要与其它构建并行**（并行会超时 30 min+）；首次全量 ≈ 40 min。
5. **临时探针纪律**：诊断用 `fprintf(stderr, ...)`（Catch2 会捕获 ⇒ 用 `-s` 或 INFO 打印才看得到）；**验证后立即删**（`grep -rn "B7-PROBE"` 必须 0 命中）。
6. **Catch2 filter**：`"B7 T3"` 精确名匹配不到 ⇒ 用 `"B7 T3*"` 或 tag。

---

## 二、剩余任务（按建议执行序，逐项落盘 + 勾 `tasks.md`）

### ① 复跑变体 ① / ③（4 次构建：2 变体 × (应用 + 恢复)）
- 变体①：在 `collect()` 的「同名仍递归」处改回 `continue` ⇒ 期望 **T1/T2/T9 红 + T3 绿**。
- 变体③：把两处 `const std::string instance_part = parsePortSpec(n).first;` 改为 `= n;` ⇒ 期望 **仅 T9 红**。
- 每次变异后：跑 `[b7-ambiguity]` 记录**具体 case 名** ⇒ 立即恢复 ⇒ `git diff --stat -- src/ include/` 必须为空（实现两处的正常 diff 除外）⇒ `grep -rn "MUTATION"` 0 命中。

### ② 补 T7 / T8 / T10 / T11（T14 是流程项，见 ④）
| 用例 | 夹具要点 | 期望 |
|---|---|---|
| **T7** | T1 拓扑 + 连接内 `exclude:["dup"]` | 仍硬错误（判定在 `exclude` 过滤**前**）⇒ 钉住 main spec `:181` 与 SU「裁决二」 |
| **T8** | T1 拓扑 + `group:` 成员为 wildcard（`"d*"`）；另测字面成员 | 硬错误（wildcard 展开名同样检查）· ⚠️ 须**隔离进程级注册表状态**（`ModuleGroup` 是进程级静态） |
| **T10** | perspective：同一组物理重名，**内层**（壳的 inline `connections`）与**外层**各按自己直属 root 判定 | 结论**可不同**（内层不歧义 / 外层歧义）⇒ 防止把 per-factory 误读为全局唯一性 |
| **T11** | 同一拓扑，模块声明**顺序反转** / 重跑两次 | 错误名集合一致（排除遍历顺序依赖；`module_instances` 是 `unordered_map` ⇒ 顺序不定） |

### ③ T7 的**归位**（⚠️ 分两半）
- builder 可做：把 `exclude` 用例的标题 / tag 由 `V22-10` 改到 **B-7 / V22-21 面**（建议新 tag `[b7-ambiguity]`）⇒ ⇒ **这会改变 `[v22-10]` 的用例计数**（3 → 2）。
- ⛔ **builder 不可做**：**同批更正**已入库证据报告 `.rddf/reviews/cpptlm-tlm-unit-v22-evidence-backfill-verify.md` 与 `-handoff.md` 的用例计数与过滤口径（**architect 写集**）⇒ **写成交办条目**（`.rddf/reviews/<change>-handoff.md` 或 `design.md` §5），并在最终报告里点名。
- ⚠️ V22-10 的回填证据**不依赖**该用例（回填行只引用两平面用例的 case 名级证据）⇒ 改 tag 不使 V22-10 失效。

### ④ T14（流程项，不新增用例）
每个新用例 **单跑** + **随套件跑** 结论一致 ⇒ 记录命令与结果到 `design.md`（排除 `ModuleGroup` 全局状态造成的顺序依赖）。

### ⑤ T13 零回归差集（AC-6）
- 覆盖：`grep -l '"group:' configs/*.json examples/**/*.json` 的**全部命中**（planner 实测 **7** 份）+ `[json-assembly]` + module-group 测试 + SimModule / GPU 层次测试 + **运行时生成拓扑**（如 `configs/dgpu_board_v1.json` 的集群）。
- 口径 = **前后 pass 集合的逐项差集**（⛔ 非仅比计数；键 = spec/用例名 + 结果）⇒ 差集**必须为空**。
- ⚠️ `configs/library_gpu_demo.json`（**无** `group:` 且连接为空）**不得**充当「group 零新增报错」的核心证据（可作崩溃 / 性能回归）。
- ⚠️ 「修复前」的 pass 集合需在**基线树**取（`git worktree add --detach /tmp/opencode/base-wt 74f4594e^` 或用 `git stash` 之外的方式）⇒ **⛔ 不得** checkout/stash 当前工作树。

### ⑥ witness 限期调查（AC-9）
构造「**去掉 `group:` 命中守卫 ⇒ 产生错误绑定**」的最小拓扑 ⇒ 结果如实记为**四选一**：「错误绑定 / no-op / PPR-15 / 其他」⇒ 落 `design.md` + 交接包（⛔ 不得为凑结论改写四选一；⛔ 不得写成「已证跨壳错连」）。
- 提示：`ModuleGroup::resolve()` 返回**字符串**、不取实例指针 ⇒ 裸名在**本 factory** 的局部表里查不到 ⇒ 可能落到 no-op / PPR-15 ⇒ 这正是该调查要确认的。

### ⑦ P2.5 → P3 归档
- P2.5 是 **HARD pause** ⇒ 选项需**用户裁决**（建议 4 = archive）。
- P3 前置：verifier 验收（`rdd-verifier` skill，`rdd rdd-verify`）⇒ verdict cache ⇒ 归档门命中 ⇒ 归档（delta 合入 main spec，`skip_specs: false` ⇒ **会合并** delta）。
- 归档后核对（AC-1）：`grep -n "候选集" openspec/specs/tlm-unit-assembly-surface/spec.md` 逐处确认 `:181`/`:195`/`:196` 三句仍蕴含「装配树内全集」· `grep -n "ADR-X.23.*F-14" …` ⇒ **0 命中** · `:160` 的 B-3 面 `host_` 句**仍在** · `:181` 的 `host_` 句**已删**。
- ⛔ **不勾 V22-21、不转 Accepted**（architect 回填；`ADR-X.22` 仍 23/24、仍 Proposed）。

### ⑧ 收口（AC-11 + 遗留清扫）
- 登记行 + **四方分工**：① 契约语义（`cpptlm-tlm-unit-b7-ambiguity-candidate-set`）· **A = 实现面 + delta + 判别用例（本 change）** · ③ 治理面（`cpptlm-tlm-unit-v22-residual-governance`）· B = F-14 残余（`cpptlm-module-group-instance-registry-fix`）⇒ ⛔ 不重复写。
- 遗留清扫：`grep -rn "TODO\|FIXME\|MUTATION\|B7-PROBE\|TEMP-PROBE" src/ test/` ⇒ 0 命中 · `git diff --stat -- src/ include/` 只含实现两处 · `openspec validate cpptlm-tlm-unit-b7-ambiguity-implementation --strict` = valid。

---

## 三、纪律（⛔ 逐条守）

1. **`git commit` 单独成段**（`git add` 与 `git commit` 分两次调用；用 shell 工具的 `workdir` 参数换目录，⛔ 命令串里不写 `cd`）⇒ 门禁会拒含 `cd` 的多段串。
2. **`git push` 等用户确认**（⛔ 不自行 push）。
3. **角色边界**：builder 写集 = `**`；⛔ 不改 `docs/adr/**`（V22-21 回填属 architect）· ⛔ 不改 `openspec/specs/**`（delta 由 P3 合并）· ⛔ 不改 `.rddf/reviews/**`（architect 写集 ⇒ 交办条目而非直接改）· ⛔ 不改 `.rddf/improvements/**`（planner 写集）。
4. **变异纪律**：每次变异后立即恢复 + 双重复核（`git diff --stat` + `grep MUTATION`）。
5. **不静默留尾**：任何未完成项都要写进 `design.md` §5 与 `tasks.md`（⛔ 不得打勾未做的事）。
6. **证据要求**：每条判据至少 1 条**工具证据**（命令 + 输出摘要）⇒ ⛔ 不接受「读码认为」。

---

## 四、完成判据（全部满足才算本轮完成）

- [ ] 变体 ① / ③ 复跑并**绑定具体 case 名**留档（与 architect 2026-12-12 SU 的期望表**逐条吻合**）
- [ ] T7 / T8 / T10 / T11 落地且绿（专属消息 / 正控断言到位）
- [ ] T7 归位（tag 改 B-7 面）+ **architect 交办条目**已写（证据报告计数口径更正）
- [ ] T14 单跑 + 套件一致（记录留档）
- [ ] **T13 前后 pass 集合逐项差集 = 空**（命令 + 逐项结果留档）
- [ ] **witness 四选一**结论落 `design.md` + 交接包
- [ ] `openspec validate <change> --strict` = valid · 遗留清扫 0 命中 · `tasks.md` 逐项如实勾选
- [ ] P2.5（用户裁决）→ P3 归档（verdict cache + 归档门）→ 归档后 AC-1 四项核对
- [ ] 交接给 architect：V22-21 回填证据 + T7 计数口径更正请求（**不代勾**）

## 五、关键路径速查

```bash
# worktree（已有完整 build ⇒ 增量 2-3 min）
cd /workspace/project/CppTLM/.rddf/wt/cpptlm-tlm-unit-b7-ambiguity-implementation
cmake --build build -j2
./build/bin/cpptlm_tests "[b7-ambiguity]"      # 8 例
./build/bin/cpptlm_tests "[json-assembly]"     # 全量回归
./build/bin/cpptlm_tests --list-tests "[json-assembly]" | grep "matching test cases"

# 判据与期望表（唯一真源）
docs/adr/ADR-X.22-tlm-unit-assembly-surface-contract.md   # 2026-12-11 + 2026-12-12 两条 SU
openspec/changes/cpptlm-tlm-unit-b7-ambiguity-implementation/design.md   # §2 证据 / §5 未闭合
openspec/changes/cpptlm-tlm-unit-b7-ambiguity-implementation/tasks.md
```
