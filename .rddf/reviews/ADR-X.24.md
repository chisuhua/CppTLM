# 审稿报告 — `ADR-X.24: ModuleGroup 装配域隔离与按 owner 归属（F-14 全量修复决策）`

> **对象**：`docs/adr/ADR-X.24-module-group-assembly-scope.md`（181 行 · 新 ADR）
> **性质**：F-14 家族（组表按名覆盖 / 跨装配残留 / 按名误摘 / `unregisterInstance` 的 `delete`）的**修复决策**。⛔ 不含实施；⛔ 不取代 `ADR-X.22`。
> **审查链**：oracle（对抗式 · 2 次调用）→ critic（arch 档 · 2 轮：REJECT → 复审 APPROVE）。审查者只读，本报告由 architect 誊写。
> **日期**：2026-12-13 · **关联**：improvement `cpptlm-module-group-instance-registry-fix`（7 AC · user 已批准）· `ADR-X.22` 2026-12-11 SU「裁决八」第 ④ 项。

## 一、结论

| 项 | 结果 |
|---|---|
| oracle 第 1 轮 | **REJECT**（7 条：D1 生命周期 / D2 粒度 / V24 假绿 / 备选②事实错误 / F-11·F-12 未定位） |
| oracle 第 2 轮（复审，只验闭合） | **REJECT**（O1/O2/O4/O5/O6 未闭：`parent_` 链在装配期不存在、`context()` 翻转、ambient 与「零改动」矛盾、V24-2 互斥断言、V24-7 假路径、备选②理由自相矛盾） |
| oracle 预算 | **已用尽**（1 轮 + 1 次复审）⇒ 按 §审查配对 转 critic |
| critic 第 1 轮（arch 档） | **REJECT** · mergeable **no** · scope_exceeded **false** → 3 BLOCKER（B1 契约冲突 / B2 文档自相矛盾 / B3 预断未决）+ 5 SHOULD_FIX + 3 NIT |
| critic 第 2 轮（复审，只验 BLOCKER 闭合） | **APPROVE** · mergeable **yes** · scope_exceeded **false** · B1/B2/B3 全部闭合 · 0 SHOULD_FIX · 2 NIT（已处置） |
| 落盘后自检 | 索引闸 73/73 · `docs_sync_check.sh --strict` rc=0 · ADR 181 行（≤250）· 无 >1000 字符行 |

## 二、oracle 第 1 轮 · finding 与处置

| # | finding（要点） | 处置（落在哪） |
|---|---|---|
| O1 | D1 的「`instantiateAll` 局部 `ScopeGuard`」与工厂生命周期错配；post-assembly 静态读落默认域；乱序销毁转发到错误域 | D1 弃 ambient 栈 → 改为「创建时注入 / 未注入自建 + 缓存」 |
| O2 | 顶层判据不成立（`DGpuBoard` / `PcieEndpointIP::set_config` 早触发 / standalone） | 同上；`DGpuSoc`（`make_unique`）显式覆盖 |
| O3 | 嵌套析构 `clearAllGroups()` 抹全表；失败只摘单名；二次 `instantiateAll` 覆盖不摘名 | D2 `(owner, generation)` + 三清理点；F-12 立项 |
| O4 | D2「同名多 owner 交 B-7 裁决」不成立（owner 粒度 ≠ `ROOT(r)`） | D4 重写（先升级、后被 B1 再收窄） |
| O5 | V24 多条恒真/假绿 | V24 全量重写（每条要求旧实现必红/变异必红） |
| O6 | 备选②的否决理由是事实错误；③论证夸大；④应拆分 | 选项表重写（② 等价备选 / ③ 扩展即同构 / ④ 拆 D3） |
| O7 | F-11/F-12 根因未定位 | 新增 F-11、F-12；V24-3 换真实残留源 |

## 三、oracle 第 2 轮（复审）· 未闭合点与处置

| 未闭合点 | 处置 |
|---|---|
| `parent_` 链在 Step 4.5（`:616`）时尚未建立（Step 4.6 `:650-655` 才挂）⇒ 「沿 `host_` 链定根」在装配期恒把每个嵌套壳当根 | **D1 改写**：绑定时机 = **创建后立即注入**（早于 Step 2 `:527` 与 Step 4.5 `:616`）；`host_` 链**不作判据** |
| `context()` 若按链重算 ⇒ Step 4.6 后域翻转、清理命中另一域 | **D1 缓存**：`shared_ptr<AssemblyContext> ctx_`，`context()` 恒返回缓存值 |
| 「无 ambient」与「静态 API 签名不变 + 调用点 0 改动」矛盾 | **D1 末条 + D5**：`thread_local current_` 仅作**装配期静态转发**（范围可 grep）；存储与清理只认 `ctx_` |
| `host_ == nullptr` 的顶层工厂共享默认表 ⇒ 与 V24-8 ③ 冲突 | **D1**：「未注入 ⇒ 首次 `instantiateAll` 自建域并缓存」，不以 `host_ == nullptr` 判 |
| V24-2 同夹具含互斥断言（跨域隔离 vs 同期冲突） | **拆为 V24-2a（跨域）/ V24-2b（同期冲突）** |
| V24-7 仍引用不存在的 `include/tlm/gpu/pcie_bundles_tlm.hh` | 换为 `include/bundles/pcie_bundles_tlm.hh`，并注明 `ADR-DGPU-08:116` 笔误（`:289` 正确） |
| 备选②的选①理由 (b) 与自述矛盾 | 删除 (b)，仅保留布局理由 (a) |

## 四、critic 第 1 轮（arch 档 · REJECT）· finding 与处置

| # | finding | 处置 | 闭合证据 |
|---|---|---|---|
| **B1** | D4 把「同名多 owner」升级为 Step 6 硬错误 ⇒ 与 main spec `:181`/`:196`、`ADR-X.22:493` 冲突；`B7 T3` 必转红；复用未证「跨壳错连」文案 | D4 **收窄**：域层去重 + `conflicts()` **诊断**，硬错误仍归 B-7 来源粒度；升级须另立 change（改 spec + 取代 D4 + 换文案）；V24-2b 断言「诊断有、硬错误无」；V24-10 改为「来源粒度 → owner 粒度」变异守 `B7 T3` 必红 | D4 `:73-76` · V24-2b `:146` · V24-10 `:154` |
| **B2** | D1 弃 `host_` 链但 D5/选项① 仍写 `host_` 链；「未注入且 `host_ == nullptr`」漏 `DGpuSoc` | 统一为单一规则「**未注入即自建并缓存**」；D5/选项①/正面① 的 `host_` 链表述删除 | D1 `:57` · D5 `:79` · 选项① `:93` · 正面① `:111` |
| **B3** | V24-9 预断「应出现错误绑定」并把 `no-op` 判为夹具无效 ⇒ 违反四选一如实记录 | 恢复四选一（`no-op` 合法、⛔ 不判夹具无效）；附加变体同按四选一；补「若变红 ⇒ 复核 `:181`/`:196`」 | V24-9 `:153` |
| S1 | 缺 ambient 残留成本 | 负面第 4 项 | `:121` |
| S2 | post-assembly 读点清单漏 `:236`；静默降级不可诊断 | 命令取全量（3 处 + 1 处 + dumper 3 处）+ 「静默降级 SHALL WARN/断言」 | `:81-84` |
| S3 | `module-group-wildcard` spec 未登记为受影响面 | 冻结面判定 + 关联 + delta 评估义务 | `:103`、`:163` |
| S4 | `configs/soc_cluster_a.json` 未入库 ⇒ 干净 checkout 不可复现 | V24-6 改「5 份已入库 + 生成器」（`examples/demo_e2e_hierarchical_soc.py`）；`ADR-X.22:509` 同批补注 | `:150`、`ADR-X.22:509` |
| S5 | 回滚第 2 项（改 `context()` 即回旧行为）不成立 | 改为「revert 是唯一路径」 | `:136` |
| N1 | `ADR-X.22:359` 就地改写需记录 | SU 附记（机械闸修复依据 `gen_adr_index.py:76`/`:112`） | `:174` |
| N2 | 「生产调用点 0 改动」措辞 | 改「调用点签名不变；生产文件 `topology_dumper.hh` 有 diff」 | `:80`、`:112` |
| N3 | `module_group.hh` 与 wildcard spec 的关系未写明 | 白名单说明补「实现面」关系 | `:102-103` |

## 五、critic 第 2 轮（复审 · APPROVE）· 残余 NIT

| # | NIT | 处置 |
|---|---|---|
| N1' | D4 用裸行号 `:181`/`:196`，与 V24-9「锚点用 Requirement/Scenario 标题」口径不一 | D4 引文补上 **Requirement / Scenario 标题**（行号保留作定位） |
| N2' | 选项① 标题残留「根宿主域」类表述 | 已改为「装配域（显式注入 + 未注入自建 + 缓存）」；全文 `grep 根宿主` = 0 |
| （复审验证建议）「注入点分散两处」vs R1「注入点唯一」口径不一 | 负面对应句改为「注入点 = 创建后（唯一）；未注入自建是兜底」，R1 同步 |

## 六、机械闸与落盘后自检（architect 自跑）

- `bash scripts/test/docs_adr_index_check.sh` ⇒ **73/73 一致** · 生成器 `--check` 幂等（`ADR-X.24` = 🟡 起草中 → 转 Proposed 后需重跑）
- `bash scripts/test/docs_sync_check.sh --strict` ⇒ **rc=0**
- `wc -l docs/adr/ADR-X.24-…md` ⇒ **181**（正文 ≤250）
- `awk 'length($0)>1000'` ⇒ 无命中
- 残留核验：`grep -n "host_"` ⇒ 仅 D1 的显式否定 + SU 历史；`grep -n "跨壳"` ⇒ 仅「⛔ 禁止复用」+ SU 历史

## 七、残留与交办（本报告确认的开放项）

| # | 事项 | 承接方 | 落点 |
|---|---|---|---|
| 1 | **D3 拆为先行小 change**（`unregisterInstance` 去 `delete` + `[[deprecated]]` + 探针测试） | planner 立项 / builder | 新 change |
| 2 | **域重构 change 立项**（本 ADR 的 V24 判据 → change AC） | planner / builder（P0） | `openspec/changes/<name>/` |
| 3 | 立项时必测夹具：`TpcCluster`/`ComputeCluster`/`CepMeshInterconnect` 二次 `instantiateAll` 残留 · `DGpuBoard` 无顶层工厂入口 · `TopologyDumper::dumpToDot` post-assembly 读组 | builder | change 的 design/tasks |
| 4 | `openspec/specs/module-group-wildcard/spec.md` 是否需 clarifying delta（「currently registered」= 当前域内） | planner | change 评估 |
| 5 | 实施后 **witness 四选一重跑**（四选一如实记录；`no-op` 合法） | builder / verifier | `ADR-X.22` SU 复测义务 |
| 6 | `ADR-X.24` 转 **Accepted** 的前置 = 具名载体实现 + 判据闭合 + user 裁决 | user / architect | 本 ADR `## Status Update` |

## 八、自检清单（architect 产出形态契约）

- [x] 四要素：元数据（Status/Date/Author/Parent/关联/AC 映射/审稿报告）/ 选项对比表（5 行，含结论 + 理由）/ 独立「后果 / 代价」章（正 / 负 / 风险 / 回滚）/ Verification（V24-1~V24-10 前瞻判据）
- [x] 正文 ≤250 行（181）· 一文档一决策（F-14 全量修复；D3 已拆出）
- [x] 双审完成（oracle 2 次 + critic 2 轮）· BLOCKER 全部闭合（复审仅验闭合）
- [x] Status 由「起草中」转 **Proposed**（⛔ 不转 Accepted：未实施）
- [x] 关联 change 未立项 ⇒ `backlog: cpptlm-module-group-instance-registry-fix` 占位，立项后回填
- [x] 审稿报告落盘（本文件）· ADR 元数据写有指针

---

## 2026-12-14 · 第 3 轮（G-4 状态翻转 + S1 的 D2 机制修订 · `review_profile: arch`）

> **本轮范围**：`git diff -- docs/adr/` 的 3 文件（`ADR-X.22` / `ADR-X.24` 的 `## Status` 与 SU 追加 + `docs/adr/README.md` 重生成）。
> **前置审查**：oracle（`审查域: 其他审查`）对子方案 (B) 给出 **APPROVE**，并列出 10 条 SHALL 约束 + 7 条 `V24-11` 子判据建议；其否决 (A)/(C) 的理由已被本 SU 采纳。
> **预算**：本 ADR 的 critic 轮次 = 第 3 轮（第 2 轮为 2026-12-13 的实施回填复审）；本轮**无 BLOCKER** ⇒ 不触发复审。

### critic 结论

| 项 | 结果 |
|---|---|
| 结论 | **APPROVE_WITH_CONDITIONS** · `mergeable: yes` · `scope_exceeded: false` |
| BLOCKER | **0**（已核 D1/D2/D4/D5 + 两篇 SU + `module_group.hh` + `module_factory.cc:198-242`/`:2355-2394` + 全部 `[assembly-scope]` 夹具 + 两份蓝图） |
| SHOULD_FIX | 5（见下表，**全部已完成**） |
| NITS | 3（**全部已采纳**） |

### SHOULD_FIX / NIT 逐条处置

| # | finding | 处置 | 落地 |
|---|---|---|---|
| S1 | (A) 的否决理由与证据不符（`:225` 记录的是**禁** `:208` 的变异；「推迟到 commit 点」在夹具取样点仍绿）；且「不改清理点 1 时机」这一**承重不变量无判据钉住** | ✅ 订正理由为「装配期可见性窗口 + 组覆盖丢失」，并**新增 `V24-11` ⑧**（gen2 装配期 `group:*` 展开不得命中 gen1 名字） | `ADR-X.24` 被否方案表 (A) 行 + `V24-11` ⑧ |
| S2 | `V24-11` ⑥ 三处变异与 ①② 不可判对应；「恢复键用当前 `gen`」不可观测 ⇒ ⑥ 不可满足 | ✅ ⑥ 改为**按可观测性分级**：⑴⑵ 由 ①② 覆盖；⑶ 改由实现侧 debug 断言（`GroupEntry.generation == gen_old`）覆盖并标 defense-in-depth | `V24-11` ⑥ 重写 |
| S3 | 白名单扩展后 `V24-7` 条目文本/勾选注会过期，SU 未登记复跑义务 | ✅ 约束 8 追加「载体落地后须复跑 `V24-7` 并在回填注追加白名单已扩展（⛔ 不改正文）」 | 约束 8 |
| S4 | 两篇的「已知残留」未穷举自身登记的未闭合项 | ✅ `ADR-X.24` 补「`V24-1~10` 未覆盖的两条义务」（D5 的 WARN / D2 清理点 3 的组定义范围）；`ADR-X.22` 补三条判据缺口（`exclude` 顺序无载体 / `V22-2` 顺序依赖 / `V22-23` 变异无专测）+ 候选集交付面 AC-2/AC-5/AC-9 | 两篇 SU |
| S5 | 约束 7 未点名 ctx 级 API ⇒ 实现可能用静态 `ModuleGroup::registerInstance` 静默落错域 | ✅ 约束 7 明确「**ctx 级** `AssemblyContext::registerInstance/defineGroup`，⛔ 不得用静态 `ModuleGroup::*`」 | 约束 7 |
| N1 | `V22-1~V22-24` 区间标签错误（本 ADR 无 `V22-24`） | ✅ 改为「`V22-1`~`V22-23` + `V22-19b`（共 24 条）」 | `ADR-X.22` SU 生效依据 ① |
| N2 | 「原子 no-op」未限定 | ✅ 限定为「对**登记视图**而言」（⛔ 不含 Step 6 端口绑定副作用） | `ADR-X.24` 决策行 |
| N3 | 快照语义未写明 as-of-now | ✅ 约束 7 补「快照 = 入口时刻 as-of-now 视图（⛔ 不含已被他人覆盖掉的本 owner 组定义）」 | 约束 7 |

### focus 口径答复（critic 原文要点）

1. **Accepted 与旧行是否自相矛盾**：不构成 BLOCKER —— 两篇均有显式 supersede 条款 + 残留继续有效 + 「不得据 Accepted 反推全部验证通过」；遗留问题是**残留清单不完整**（已由 S4 补齐）。
2. **SU 是否越界改判据面**：**新增 ≠ 修改** —— V24-1~V24-10 既有文本未动，V24-11 以「新增判据」明示追加、白名单扩展在约束 8 显式授权 ⇒ 不越权；两点已补（S2/S3）。
3. **(B) 是否站得住 / 不承诺是否构成缺口**：方向站得住，但论证链有一处断裂（已由 S1 修复）；「他人组名被覆盖后不可恢复」**不构成决策缺口**（该丢失是组表按名覆盖的既有语义，(B) 未加重，且不属 S1 的两视图不自洽面）。

### 本轮未实跑项（如实登记）

- critic 与 oracle 的会话内 `shell` 均被拒 ⇒ 「(A) 变体下 `V24-3d/f/g` 仍绿」「`[pcie]` 计数」等均为**读码推断**，未实跑。
- `V24-11` ①~⑧ 属**前瞻判据**：由承接载体 `cpptlm-module-group-assembly-failure-rollback` 落地时实跑（含变异必红）。

---

## 2026-12-15 · V24-7 冻结路径集 5→4 SU 审稿记录（link to ADR-X.22 §十三）
- 同日追加 `ADR-X.24` SU：supersede `:99-100` / `V24-7` `:151` 的 5 路径字面为 4 路径（移除 `include/tlm/pcie/pcie_endpoint_ip.hh`；属 d7 放开面）；保留 `V24-7` `[x]` 与 5 路径零 diff 实测为历史事实（超集 ⇒ 子集仍成立）；不推翻/不重新取证；`simulate_instantiate` 签名、`SimModule` 尺寸、`module_group.hh` 白名单不变。
- 审查链：oracle 同轮审查（含在 ADR-X.22 2026-12-15 SU 的 oracle→critic 审查中；窄复审 APPROVE）→ critic APPROVE_WITH_CONDITIONS（0 BLOCKER · mergeable yes）。完整 finding 处置见 `.rddf/reviews/ADR-X.22.md` §十三。
