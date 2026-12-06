# 审稿报告：ADR-X.23（端口所有权与生命周期契约）

> **审查者一律只读**：本报告由 `architect` 从 oracle / critic 的输出**誊写**，内容不改写判定。
> **被试产物**：`docs/adr/ADR-X.23-tlm-unit-port-ownership-lifecycle.md`（新建）+ 三份 `## Status Update`（`ADR-X.22` / `ADR-X.18` / `ADR-X.21`）
> **审稿日期**：2026-12-07 · **评审预算**：oracle 2 轮（1 审 + 1 复审）+ critic 1 轮 ⇒ 未超 `build.md` 的 architect 预算（oracle 1 + critic 1 + BLOCKER 复审 1）
> **结论**：**Proposed**（0 BLOCKER；oracle 复审 APPROVE；critic APPROVE_WITH_CONDITIONS · mergeable **yes** · scope_exceeded **true**）

---

## 〇、意图检查点处置（必记）

| 项 | 处置 |
|---|---|
| 意图是否已定 | **已定**（用户已给固定裁决：①外部 Packet 端口由业务模块创建 ②装配后钩子 ③leaf↔leaf 经壳中转 ④嵌套连接 = 父 entry inline ⑤保留手动 `PocTopology`；且交接材料 `.rddf/reviews/cpptlm-tlm-unit-assembly-hardening-findings.md` 已给 2 个**可判定问题** + 各 3 选项 + 推荐默认） |
| 是否存在 ≥2 种合理解读 | **否**（问题与范围边界均已写死：Q1 = 环检测方向语义 + 方向来源；Q2 = `add*Port` 自建端口归属；边界 = 不重裁 X.21/X.22 正文、不含跨层环、不含 hop_count 守卫、Q2 只针对非 TlmUnit legacy 路径） |
| 是否调 `metis` 先行 | **否**（意图已定且无歧义枚举需求 ⇒ 按 `build.md`「oracle 调用前的意图检查点」表首行：直接调 oracle） |
| 意图是否由用户口径确认 | 是（用户本轮口令 = 「切换到 architect」，工作对象与顺序由既存裁决固定） |

---

## 一、oracle 一审（2026-12-07）

**判定行（原文）**：`判定: REJECT`

> 驳回对象是**计划**，不是方向：Q2 ① 采纳（补 3 项）；Q1 ① 的形状采纳，但其「方向来源二选一」菜单**必须重做**（含一个已裁决 ❌ 的选项、且漏掉最优的第三项）。

**三项翻转条件（全部满足即 APPROVE）**：

1. **方向来源菜单重做**：删「命名约定升格」（已被 `ADR-X.18` 选项 C 否决，理由②与 `ADR-X.21` D7b 硬冲突）；把**端口级 C++ 方向属性**列为首选、JSON 字段列备选（若选 JSON：先核实 `ADR-X.21` F-10 的 6 个消费者 + 把 `direction` 纳入 Step 5 去重冲突的 `fail_hard`）；显式选定 (i) 装配期只读 / (ii) 运行时断言。
2. **补 spec MODIFIED**：改写 `tlm-unit-assembly-cycle-detection` requirement + **PPR-13**（WHEN 从「`A → B → A`」改为「**同方向** `A → B → A`」）+ 新增「合法双向单元对 ⇒ 装配成功」正例；并决定 `is_tlm_pkt_port` vs `classify_endpoint` 漂移是修还是登记。
3. **AC-3 改为可执行**：抽 `public static` 纯函数（边表 → `optional<string>`），用合成边表测正/反例；**AC-1 从「0 泄漏」扩为「0 泄漏 且 0 UAF」**。

**闭合证据**：见 `ADR-X.23` / `ADR-X.22` 的 `## Status Update`（2026-12-07 各条）。要点：① 采用端口级 C++ 属性 + 显式 (i) 装配期只读 + 残余风险登记；② spec MODIFIED 写入 SU 并指定载体；③ 判据抽 `public static` + V23-4 覆盖 UAF。

**oracle 自述的权限限制（如实登记）**：其 `sed` 与复合命令被只读白名单拒绝 ⇒ 未能独立复核 ASan 实测数字与各闸 rc；代码侧机制已逐条读证。另其两项待核（`module_factory.cc:1898` 的 pair 方向、`test/` 内 `PortManager` 按值使用、`docs-archived` 是否进编译、`connections[]` 既有字段）已由 architect 补证并写入事实表。

---

## 二、oracle 复审（2026-12-07）

**判定行（原文）**：`判定: APPROVE`

| 项 | 结论 |
|---|---|
| 翻转条件 1（方向来源菜单重做） | **闭合** |
| 翻转条件 2（spec MODIFIED + 正例 + 漂移处置） | **部分闭合** ⇒ SF-1（载体指派错误） |
| 翻转条件 3（AC 可执行 + 0 UAF） | **闭合（覆盖面须扩）** ⇒ SF-3 |

**6 SHOULD_FIX + 4 NIT 及处置（逐条）**：

| # | finding | 处置 |
|:--:|---|---|
| SF-1 | **载体指派错误 ⇒ 义务无活载体**：`json-assembly` 的范围纪律**显式排除** Packet 平面本体与 per-layer 环检测（`.rddf/improvement-suggestions.md:109` + 草稿 Out of Scope），而前置 `subtopology` **已归档** | **已修**：载体改为**新建** `cpptlm-tlm-unit-assembly-cycle-direction`；`json-assembly` 降为前置依赖 |
| SF-2 | **方向属性归属面 + 边分类规则未决**（与「对齐 `classify_endpoint`」耦合 ⇒ 裸端口边进图但无方向） | **已修**：定死 4 条（落点 / 语义 / 边分类 / 缺失即 fail-loud）+ 裸端口硬错误 |
| SF-3 | **V23-4 覆盖面不足**（归属改动命中全部 `add*Port` 消费面，4 组标签经验覆盖 ≠ 全局不变量） | **已修**：主判据改分组 + 全量基线差分辅判据；新增 V23-9（`~Foo()` 内解引用的机检） |
| SF-4 | **D7 分域清单不完整**（漏 VC 残留 `Packet*`、测试侧裸 `new PortPair`；F-14 backlog 未具名） | **已修**：D7 扩为 4 类泄漏 + 1 类 ASan 错误；F-14 具名 `cpptlm-eventqueue-tickevent-ownership` |
| SF-5 | **`ADR-X.18` SU 自相矛盾**（「重议条件已触发」vs「尚未开放」） | **已修**：更正为「条件**尚未**触发 ⇒ 提前（保守）重议 ⇒ 维持否决；条件真正触发时须再确认一次」 |
| SF-6 | **方向属性措辞与端口物理双向性冲突** | **已修**：改为「在其唯一 pair 上**发起**的是请求还是响应；物理 pair 仍双向可流」 |
| NIT-1 | 「X 系列 24 份」与实测不符 | **不成立**（驳回）：`ls docs/adr/ADR-X*.md` = **24**（含 `ADR-X-SUMMARY.md`）；oracle 用的 `ADR-X.*.md` glob = 23 漏计 SUMMARY ⇒ 索引正确 |
| NIT-2 | D4 应点名 `getInternal{Input,Output}Port()` 的寿命收缩 | **已修**：写入 D4 + V23-8（不变量由 4 条扩 5 条） |
| NIT-3 | 既存债务：Step 6 建 pair 无 `isBound()` 守卫 ⇒ 孤儿 pair 仍被环检测读 | **已登记**：F-19「已知既存债务」（登记不修，归 `ADR-X.22` B-* 族） |
| NIT-4 | 审稿报告不存在 + `backlog:` 无 improvement 草稿 | **部分闭合**：报告即本文件；草稿属 planner ⇒ 交接项（`backlog:` 占位已满足 ADR 契约「已登记」要件） |

**oracle 排除的替代方案**（记录以免重复提案）：改 getter 签名（实测破坏面远大于 0：`topology_dumper` 3 处 + `mock_modules.hh` 4 处 + 12 个测试文件）；把 `EventQueue`/`TickEvent` 纳入本 ADR（根因/修法无耦合 + 改动面扩到全框架事件面）；方向落 JSON 字段；按端口名后缀 / 角色 / pair 结构推导方向（oracle **独立复核**确认「结构性不可推导」成立）；`port_pairs_.clear()` 前移（**暂不作为判据**：前置条件未证实 —— `StreamAdapterBase` 派生类析构是否解引用端口/pair 未证实）。

---

## 三、critic 1 轮（2026-12-07）

**判定行（原文）**：`# 审查结论：APPROVE_WITH_CONDITIONS` · `mergeable: yes` · `scope_exceeded: true` · **BLOCKERS: 未发现**

**已逐条核查并排除的 BLOCKER 候选**：D1/D2/D5/D6 与既有注释/ADR 的冲突；D4 寿命收缩的 mirror 豁免（`CoherentXbarTLM::peer_cache_req_outs_` 缓存的是 mirror 端口 ⇒ 不受冲击）；D4 teardown 不变量（`~ModuleFactory` 函数体先 `instances.clear()`、`PortPair` 无析构、`SimplePort` 虚析构）；`ADR-X.18` E-1 未把未决写成已决；回滚路径存在且可独立 revert；未绕已签批 ADR 的取代流程。

**7 SHOULD_FIX + 2 NIT 及处置（逐条）**：

| # | finding | 处置 |
|:--:|---|---|
| **SF-1（最高优先级）** | `ADR-X.18:230` / `ADR-X.21:185` 的方向属性措辞**未随 SF-6 修正传播** ⇒ 三份 ADR 对**同一决策**给出相反陈述 | **已修**：两处统一为正口径（与 `ADR-X.22` 一致） |
| SF-2 | `ADR-X.22` 方向属性 4 条**第 1 条与第 2/4 条二义**（Target 是否携带方向参数未定） | **已修**：第 1 条收窄为「仅 `TlmUnitPacketPortInitiator`；`Target` 不携带方向参数」 |
| SF-3 | **「裸端口 ⇒ 硬错误」的机制与落点不自洽**：`classify_endpoint` 对已注册裸端口返回 `2` **不抛错**；`is_tlm_pkt_port` 亦不拒 ⇒ 单靠任一**不产生**该硬错误；且落点写在「环检测的边两端」会漏「TlmUnit + 裸端口连非 TlmUnit 模块」 | **已修**（architect 读码核实 `module_factory.cc:614-677` 后改写）：写明**现状真实状态**（模块级已含类型判定 `:630`；② 分支 `:635` 不做端口级判定）+ **必须新增**端口级类型判定 + **落点 = 端点分类阶段**（Step 5/6，⛔ 非图构造）+ 「复用 `classify_endpoint`」只指**模块级归属** |
| SF-4 | `ADR-X.22` F-3/D4 的「`classify_endpoint` 现状**完全无类型判定**」已过期（**属既有正文**） | **`scope_exceeded: true` ⇒ 不进返工队列**：⛔ 不改既有正文（记 backlog）；实质已由 SF-3 的新条文消解 |
| SF-5 | V23-6 取证面未界定 ⇒ 可达性风险（与 R5 同构） | **已修**：明确「与 V23-1 同一过滤集」+「第 5 类」= 实施后**新增**的未登记根因 |
| SF-6 | V23-9 机检覆盖被高估（grep 无法界定函数体；间接解引用路径漏） | **已修**：改「可**脚本化**」（花括号边界）+ 显式登记「间接解引用不在覆盖内，由 V23-4 兜底」 |
| SF-7 | **载体链未落状态机真源**：`.arch-handoff.json` 仍为 2026-12-04 旧快照 | **不在 architect 写集**（`.rddf/state/**` 由 `rdd-arch` stage-exit 写）⇒ 已在交接材料补**机读清单**段 + 登记交接项 |
| NIT-1 | D7 标题「穷举 4 类」与表格 5 行不一致 | **已修**：标题改「4 类泄漏 + 1 类 ASan 错误」 |
| NIT-2 | `ADR-X.23` 状态行仍「critic 待审」 | **已修**：更新为 critic 结论并推进 `Proposed` |

**采纳 critic 的验证建议**：V23-4 主判据改**分组跑**（每组 ASan 错误 = 0，不受类⑤ abort 干扰），全量基线差分降**辅判据**并加前置「须先确认类⑤ 稳定命中同一处」。

⚠️ **critic 自述**：其「验证建议」章节**均属推断、未验证**（`ctest` / ASan 二进制不可执行）；「已看的契约面」清单不代表没有遗漏。

---

## 四、评审预算与轮次

| 审查者 | 轮次 | 用途 | 是否超预算 |
|---|:--:|---|:--:|
| oracle | 1 | 首审（REJECT ⇒ 3 项翻转条件） | 否（architect 预算 = 1 轮首审） |
| oracle | 2 | **复审，只验 3 项翻转是否闭合** | 否（REJECT 视为 BLOCKER 等价 ⇒ 允许 1 次复审） |
| critic | 1 | `arch` 档首审 | 否（预算 1 轮） |

⇒ **无第 3 轮**：critic 未报 BLOCKER ⇒ 不触发返工与复审（`build.md`：只有 BLOCKER 触发返工）。

---

## 五、遗留（`scope_exceeded` / 交接 / backlog）

| 项 | 归属 |
|---|---|
| `ADR-X.22` F-3/D4 的「`classify_endpoint` 无类型判定」事实过期（既有正文） | `backlog`（不改正文；实质已由 SU 的 SF-3 条文消解） |
| `.rddf/state/.arch-handoff.json` 仍为 2026-12-04 旧快照（`adr_count:71`） | `rdd-arch` stage-exit 刷新，或 planner 以 ADR SU + 交接材料的机读清单为入口 |
| 两个 change 的 improvement 草稿与 `.rddf/improvement-suggestions.md` 登记 | **planner**（不在 architect 写集） |
| F-12（`unregisterInstance` 会 `delete`，无生产调用点）· F-19（Step 6 无 `isBound()` ⇒ 孤儿 pair） | 既存债务（登记，不修） |
| F-17（VC 残留 `Packet*`）· F-18（测试侧裸 `new PortPair`）· F-20（测试侧 `heap-buffer-overflow`） | 独立修（F-14 已具名 `cpptlm-eventqueue-tickevent-ownership`；F-17/F-20 待 planner 具名） |

---

## 六、验证建议（critic 提供，**均属推断、未验证**；由 change 实施期取证）

1. **V23-1**：`ASAN_OPTIONS=detect_leaks=1 ./build-asan/bin/cpptlm_tests "[tlm_unit]"` 应从现状 rc=1 / 1808 B / 8 处 → rc=0；`"[simmodule]"` 应使 F-3 的 19 块归零、仅余 ②③④。
2. **V23-4**：先确认基线（类⑤ F-20）稳定命中同一处 ⇒ 再断言无 `heap-use-after-free` / `double-free`。
3. **V23-5**：5 份具名配置装配 rc=0；`include/utils/topology_dumper.hh` 零 diff。
4. **「裸端口硬错误」目标场景**：构造 `TlmUnit` 派生类 + 在 `PortManager` 注册裸 `MasterPort` ⇒ 断言装配期硬错误（当前 `classify_endpoint` 返回 2 不抛错 ⇒ 须由 C2 新增端口级判定）。
5. **方向措辞一致性**：`grep '只承载请求或只承载响应'` 在**契约陈述**处应为 0 命中；⚠️ 该串仍会在**变更记录**中命中 3 处（`ADR-X.22:280` / `ADR-X.23:176,182` 的「原写…」「不再写…」「原仍写…」引用）⇒ 属**有意保留**的处置记录，⛔ 不得据 grep 计数判失败。

---

## 七、architect 侧的实质性修正（审查者未要求但影响判据可达性）

- **V23-4/V23-6 的可达成性**：全量 ASan 实测抓到 **1 个既存 `heap-buffer-overflow`**（`test_vram_controller_tlm.cc:167` → `MemoryTLM::tick()` 的 `memcpy` 读未注入 backing ⇒ **测试侧缺陷**）；全量命中错误即 abort ⇒ LSan 不产出 ⇒ 「全量同时 0 错误且 0 泄漏」**不可达成** ⇒ 判据改「ASan 错误 ⊆ 基线 + 不含 UAF/double-free」（V23-4）与「泄漏在过滤集上取」（V23-1/V23-6）。已核实 **ctest 未注册任何 vram 测试** ⇒ 该 overflow **不进 CI** ⇒ CI 的 ASan 腿**只**因泄漏红。
