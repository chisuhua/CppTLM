# 交接包 — ADR-X.22 V22 判据回填（cpptlm-tlm-unit-assembly-v22-closeout）

> **用途**：architect 拿到本文件即可**逐条回填** `docs/adr/ADR-X.22-tlm-unit-assembly-surface-contract.md` 的 V22 判据 checkbox，并据「剩余门槛」判定 `ADR-X.22 → Accepted`。
> **来源 change**：`cpptlm-tlm-unit-assembly-v22-closeout`（P0 立项 → P1 plan → P2 实施 → P2.5 review → P3 archive）。
> **上游依据**：`ADR-X.22` 2026-12-10 `## Status Update`（V22-18 / V22-21 作用域澄清）+ `.rddf/reviews/ADR-X.22-V22-evidence-audit.md`（V22 逐条证据审计）。
> **⛔ 本 change 未改任何实现**（`src/core/module_factory.cc` 零 diff）⇒ 本包全部证据为「既有实现的测试取证」。

---

## 0. 一页速览（architect 视角）

| 判据 | 主题 | 本次状态 | 证据等级 | 阻塞点 |
|---|---|---|---|---|
| **V22-7** | 钩子失败 ⇒ 撤销本层 `registerInstance`；重跑合法配置仍成功 | ✅ **已补专测**（本次新增） | ✅ 测试（+ 变异判红） | — |
| **V22-10** | 同一 link 同时走 L3 与 L2+外层 ⇒ 硬错误 | ◑ **等价覆盖**（由 V22-14 正/反向机制） | ⏳ **待 architect 确认等价性** | ⛔ **归档前置** |
| **V22-14** | 壳绑定集 ∩ exposed 可达集 = ∅；来源可判定；正向/反向均硬错误 | ✅ **正向已补专测**（本次新增）⇒ 双向闭合 | ✅ 测试（+ 变异判红） | — |
| **V22-18** | B-3 leaf adapter 缺失 ⇒ 硬错误 + 既有配置零新增报错 | ⏳ **待 main spec `:160` MODIFIED** | ⏳ 归档后 | main spec 正文 |
| **V22-21** | B-7 跨层同名 ⇒ 硬错误（`group:` 命中）+ 既有配置零新增报错 | ⏳ **待 main spec `:181` MODIFIED** | ⏳ 归档后 | main spec 正文 |

⇒ **回填顺序建议**：V22-7 / V22-14 **可即刻勾**（证据齐备）⇒ V22-18 / V22-21 **待本 change 归档**（main spec 正文被 MODIFIED 后）⇒ V22-10 **待等价性裁定**（归档前置）⇒ 全勾后判 `Accepted`。

---

## 1. 逐条交接

### 1.1 V22-7 —— 失败路径撤销本层 `registerInstance`

| 项 | 内容 |
|---|---|
| **判据原文** | 「失败路径**撤销本层 `registerInstance`**（`eraseInstance`）；重跑合法配置仍成功。⚠️ 全量悬垂修复归 B-4，⛔ 不作本 change 判据。」 |
| **实现落点** | `src/core/module_factory.cc:2271` —— Step 9 钩子 `catch` 块内 `ModuleGroup::eraseInstance(name);` |
| **证据命令** | `./build/bin/cpptlm_tests "[v22-7]"`（用例：`V22-7: 钩子失败 ⇒ 撤销本层 registerInstance（存活期）⇒ 新 factory 重跑成功`） |
| **证据等级** | ✅ **测试**（新 harness 变体 `run_factory_live` ⇒ 在 **factory 存活期内**取 `ModuleGroup` 注册表快照） |
| **spec 路径** | `openspec/specs/tlm-unit-assembly-surface/spec.md` —— **无需 MODIFIED**（V22-7 是行为契约，行为未变；本次只补证据） |
| **mutation 记录** | **M1**：删 `module_factory.cc:2271` 的 `ModuleGroup::eraseInstance(name);` ⇒ `[v22-7]` **判红**（存活期快照仍含 `boom_unit`）⇒ 用例**有判别力**（非恒真）。变异已**全部恢复**（`git diff src/` 为空）。 |
| **⚠️ 诚实标注** | 「重跑成功」只证明**失败后无残留污染**（新 factory + 同一配置 ⇒ 装配成功、钩子被调 1 次）；它**不直接**证明被测的 `eraseInstance` 生效 ⇒ 撤销的**直接**证据 = **存活期断言**（M1 判红）。<br>⚠️ **2026-12-10 critic S5 更正（已复核）**：`instances = std::move(object_instances)` 在 `src/core/module_factory.cc:2330`（**晚于**钩子失败的 return false `:2273`）⇒ 失败路径 `instances` **从未被填充** ⇒ `~ModuleFactory` 的逐名清名循环**遍历空表** ⇒ 失败 factory 的析构**不清任何名** ⇒ 「析构清名 ⇒ 事后断言恒真（假绿）」的前提**不成立**（事后断言同样有判别力）。⇒ 本用例取**存活期**快照（更早、更直接、不依赖析构行为），但**不得**再据「事后恒真」论证。 |

### 1.2 V22-10 —— 同一 link 同时走 L3 与 L2+外层 ⇒ 硬错误

| 项 | 内容 |
|---|---|
| **判据原文** | 「D3 同一 link 同时走 L3 与 L2+外层 ⇒ 硬错误（变异去校验必红）」 |
| **等价机制** | 同一端口被**双重绑定** ⇒ 被既有守卫拦下。⚠️ **兜住机制按平面不同**（critic S2，已复核）：<br>· **TlmUnit Packet 平面**（本次 `[bind-source]` 用例覆盖）= 本次两道防线 —— 正向走 `module_factory.cc:2019-2023` 的 `isBound()` 守卫；反向走 `include/core/simple_port.hh:101` 的作用域化 bind guard（`PortPair` ctor 抛错）。<br>· **通用（非 Packet）平面** = Step 6 的 **B-9 两端 `isBound()` 守卫**（`src/core/module_factory.cc:1250-1262`）⇒ ⛔ **未被 `[bind-source]` 用例覆盖**（本次 change 零实现边界，不补该平面的专测）。<br>⇒ `processed_connections` 是 **per-factory 局部集**（`:1023`）⇒ 内层 L3 的 key 与外层 L2+外层的 key 不同、**不会被去重** ⇒ 真正兜住双写的是「端口被二次绑定」这一**后果**，而非去重。 |
| **证据命令** | `./build/bin/cpptlm_tests "[bind-source]"`（3 例：既有反向 + 既有负例 + **本次新增正向**）；变异 M2 / M3（见 1.3） |
| **证据等级** | ⏳ **待 architect 确认等价性**（审计 §3.1 原文：「◑ 等价覆盖，需确认」）⇒ **归档前置** |
| **spec 路径** | 无需 MODIFIED（V22-10 是 D3 的行为面，正文由 V22-14 / V22-21 的 requirement 承载） |
| **mutation 记录** | M2（删 `:2021`）⇒ **仅正向红**；M3（关 scoped bind guard）⇒ **仅反向红** ⇒ 两方向由**两道独立机制**兜住（见 1.3） |
| **architect 须裁定** | ① V22-10 是否**接受**由 V22-14 双向等价覆盖（建议接受，并注明「同一端口二次绑定 ⇒ 两道机制之一必拦」）；② 若不接受 ⇒ 须**另立** same-link 专测（⛔ 不在本 builder change 范围内）；③ ⚠️ 裁定须写明**覆盖哪个平面** —— TlmUnit Packet 平面**已测**，通用平面**未被本次用例覆盖**（S2）⇒ 勾选时⛔ 不得把通用平面一并勾掉 |

### 1.3 V22-14 —— 壳绑定集 ∩ exposed 可达集 = ∅；来源可判定；正向/反向均硬错误

| 项 | 内容 |
|---|---|
| **判据原文** | 「壳 `on_assembled()` 绑定集 ∩ exposed 可达集 = ∅；绑定来源可区分（binder tag 或「已内接不得外露」判定）；⛔ 单靠 `isBound()`；孙层再暴露**不受本 ADR 禁止**（归 X.21 D2）；既有配置零新增报错（同批取证）。」 |
| **实现落点** | 正向 = `src/core/module_factory.cc:2019-2023`（**Step 7c** 的 D7b TlmUnit Packet 分支内的 `isBound()` 守卫）；反向 = `include/core/simple_port.hh:101`（`PortPair` ctor 的作用域化 bind guard，开关在 `module_factory.cc:2252`） |
| **证据命令** | `./build/bin/cpptlm_tests "[bind-source]"` ⇒ **3 例全绿**（既有反向 `source=outer-exposed` + 既有负例「零误伤」+ **本次新增正向 `source=shell-hook`**） |
| **证据等级** | ✅ **测试**（正向首次有专属用例 ⇒ 审计 §3.1 的「⊘ 正向冲突无专属用例」缺口闭合） |
| **spec 路径** | `openspec/specs/tlm-unit-assembly-surface/spec.md` —— **无需 MODIFIED**（V22-14 已是 D3b 行为面；本次只补证据） |
| **mutation 记录** | **M2**：删 `:2021` 的 `isBound()` 守卫 ⇒ **仅正向红**；**M3**：关掉 `module_factory.cc:2252` 的 `s_bind_guard = true` ⇒ **仅反向红** ⇒ **两道防线互补，且各自都是承重的**（任一失效只暴露一个方向）。两次变异均已恢复。 |
| **⚠️ 与 improvement AC-4 的偏差** | improvement AC-4 写「删 `:2021` ⇒ **正/反两用例同时红**」⇒ **实测不成立**（M2/M3）。其意图「⛔ 不写成『正向守卫』独立存在」**成立且已满足**：正向由**既有通用守卫**捕获，本 change **未新增任何守卫**。详见 `design.md` §1.3 / §3 B4。 |

### 1.4 V22-18 —— B-3 leaf adapter 缺失 ⇒ 硬错误 + 既有配置零新增报错

| 项 | 内容 |
|---|---|
| **判据原文** | 「leaf 类型未注册 `ChStreamAdapterFactory` ⇒ 装配期硬错误；**变异**：还原 Step 7a `DPRINTF+continue` ⇒ 必红；既有配置零新增报错（同批取证）。」 |
| **2026-12-10 SU 操作语义** | 「leaf」SHALL 读作「由 `TlmUnit` 实例的 `internal_factory` **直接装配的本层** `ChStreamModuleBase` 实例」（`host_ != nullptr && dynamic_cast<TlmUnit*>(host_) != nullptr`）；`host_ == nullptr` 或宿主为非 `TlmUnit` 的 factory 维持既有 `DPRINTF + continue`。 |
| **证据命令** | `./build/bin/cpptlm_tests "[json-assembly][adapter]"` ⇒ 正例（壳内 leaf 缺 adapter ⇒ 硬错误）+ 负例（顶层 ChStream 缺 adapter ⇒ 非硬错误） |
| **证据等级** | ⏳ **待 main spec `:160` MODIFIED**（行为侧已由正/负例覆盖；**契约文本**尚未收敛 ⇒ 按 ADR 2026-12-10 SU「勾选状态」条，⛔ 不得勾） |
| **spec 路径** | `openspec/specs/tlm-unit-assembly-surface/spec.md` —— `### Requirement: tlm-unit-leaf-adapter-registration`（现 `:158-166`）⇒ 本 change 的 delta spec `## MODIFIED` **整段替换**（归档时合并） |
| **mutation 记录** | 既有（B-3 判据自带「还原 `DPRINTF+continue` ⇒ 必红」；本 change 未做该变异 —— ⛔ 未改实现 ⇒ 该变异属既有 json-assembly change 的取证范围） |
| **归档后核对** | `grep -n "TlmUnit. leaf 类型未注册" openspec/specs/tlm-unit-assembly-surface/spec.md` ⇒ 应命中**新正文**（「由 `TlmUnit` 实例的 `internal_factory` **直接装配的本层**」） |

### 1.5 V22-21 —— B-7 跨层同名 ⇒ 硬错误（`group:` 命中）+ 既有配置零新增报错

| 项 | 内容 |
|---|---|
| **判据原文** | 「同一装配内跨层同名实例 ⇒ 硬错误（`group:` 连接不得跨壳错连）；既有配置零新增报错（同批取证）。」 |
| **2026-12-10 SU 操作语义** | 硬错误判定 = **点用点**：`group:` 连接的 src/dst 解析结果命中**本次装配**收集的歧义名 ⇒ 硬错误；判定在 `exclude` 过滤**前**；未被 `group:` 引用的兄弟子树同名**不报错**（既有配置零新增报错）。 |
| **证据命令** | `./build/bin/cpptlm_tests "[json-assembly][naming]"` ⇒ 命中例（`group:` 命中跨层同名 ⇒ 硬错误）+ 未命中例（兄弟子树重名惯例 ⇒ 不报错） |
| **证据等级** | ⏳ **待 main spec `:181` MODIFIED**（同 1.4 ⇒ ⛔ 不得勾） |
| **spec 路径** | `openspec/specs/tlm-unit-assembly-surface/spec.md` —— `### Requirement: tlm-unit-cross-layer-name-uniqueness`（现 `:179-186`）⇒ 本 change 的 delta spec `## MODIFIED` **整段替换**（归档时合并） |
| **mutation 记录** | 既有（B-7 判据自带；本 change 未改实现 ⇒ 未做该变异） |
| **归档后核对** | `grep -n "同一装配内跨层同名实例 SHALL 为硬错误" openspec/specs/tlm-unit-assembly-surface/spec.md` ⇒ **应无命中**（旧全称句已被替换） |
| **⚠️ 覆盖边界（critic S3，已复核；2026-12-10 architect 裁定）** | 歧义判定按**直属子树根**（`collect` 递归沿用同一 root ⇒ 「同一子树根」= **同一个顶层模块的整棵子树**）⇒ **同一子树根下的同名兄弟不算歧义** ⇒ 该形态的 `group:` 跨壳错连**未被本条关闭**。<br>⇒ **归属 = `ADR-X.22` F-14**（「`ModuleGroup` 全局 instance 登记表按名覆盖」）的**组表覆盖风险**面 —— 与 `ADR-X.22` 2026-12-10 SU 操作口径③「**本条只关闭 R7**，⛔ 不关闭 F-14 的跨装配残留 / 失败清理误摘 / **组表覆盖风险**（F-14 全量修复另立载体）」**一致** ⇒ **无需新 SU、无需新 ADR 级载体**；残留在 F-14 全量修复载体中承接（⛔ 本 change 不修）。<br>⇒ ⚠️ **回填口径**：V22-21 按 SU 澄清后的操作语义判**满足** ⇒ **勾选**；⛔ **不得**写「R7 完全闭合」（同一子树根下的同名兄弟形态未关闭）。<br>⚠️ **指针修正（architect 2026-12-10 复核发现）**：本 change 的 main spec scenario 与本交接包初稿曾把该残留误引为「`ADR-X.23` F-14」⇒ **`ADR-X.23` 的 F-14 是 `EventQueue`/`TickEvent` 泄漏（无关）** ⇒ 正确载体是 **`ADR-X.22` 的 F-14**（B-7 决策自身即以 F-14 为根因）。本交接包已更正；**main spec 正文的指针仍在 `openspec/specs/**`（不在 architect 写集）⇒ 待 builder/planner 走 delta 修正**。 |<br>另：「歧义名集合 = 全部实例名（**含模块实例名**）」已按 critic S1 改写为与实现同真（实现 `owner_of` 起自同时持有模块实例的 `object_instances`）⇒ **模块名 ↔ 叶名**同名**会**被登记为歧义（与本 change 改写前的括注相反）。 |
| **⚠️ 无判别力载体（critic S4）** | 正文「`group:` 命中判定 SHALL 在 `exclude` 过滤**前**进行」是规范性 SHALL，但**无专测载体**（现有 `[naming]` 用例**均不带 `exclude`**）⇒ 实现漂移不会被任何用例抓到。<br>⇒ **本 change 的处置**：⛔ AC-1 ① **明令**该短语必须留在契约正文（不得降级）＋ AC-5 **钉死**用例计数（28 / 39）⇒ 补测试会改动已批准 AC ⇒ **未补**（登记为已知缺口，交 architect / planner 裁决）。<br>⇒ 两个可选修法（**需 planner 改 AC 后**才可做）：(a) 补一条「`group:` 命中歧义名 + 该名在 `exclude` 列表」的用例（钉住顺序）；(b) 把该句从契约正文移入 `design.md`（ADR SU `:324` 已把「若需改为 `exclude` 后，须另立判据」记在 SU 里，本就不要求进契约）。 |

---

## 2. 零回归与计数（AC-5 实测值）

| 项 | 实测 | 判据 |
|---|---|---|
| `[json-assembly]` 标签例数 | **39**（37 + 2） | ≥ 28 ✅ |
| `test/test_tlm_unit_json_assembly.cc` 的 `TEST_CASE` 数 | **28**（26 + 2） | = 28 ✅ |
| `[json-assembly]` 失败数 | **failures=0**（204 assertions） | = 0 ✅ |
| 既有配置 10/10 | **rc=0**（`dgpu_board_v1` / `dgpu_soc_minimal_v1` / `dgpu_soc_timing_v1` / `example_emitter_nested` / `example_simmodule_nested_2level` / `example_simmodule_nested_3level_static` / `templates/cpu_cluster_2level` / `apu_soc_v1` / `apu_soc_full` / `example_emitter_soc`） | 10/10 ✅ |
| binary 新于源 | `stat` ✅（`build/bin/cpptlm_sim` > `src/core/module_factory.cc`） | ✅ |
| 实现 diff | `src/core/module_factory.cc` **零 diff**（两次变异均已恢复） | ✅ |

⚠️ **AC-5 基线更正**：improvement AC-5 写「`[json-assembly]` = 28（26 + 2）」⇒ 实测**全局**标签例数改前已是 **37**（「26」是 `test_tlm_unit_json_assembly.cc` **本文件**的例数，另有 CEP 系列 5 文件 11 例）⇒ 本包按**双口径**给出（文件内 28 / 全局 39）。详见 `design.md` §3 B3。

### 2.1 AC-2（post-archive 判据）的口径 —— ⚠️ 仓库既有状态，不可作「全绿」判

improvement AC-2 写「`openspec validate --specs --strict` = valid」⇒ **实测仓库既有状态下不可能为 valid**（与本 change 无关）：

| 项 | 基线（改动前，主仓 `main` 状态） |
|---|---|
| `openspec validate --specs --strict` | **rc=1**，`Totals: 94 passed, 58 failed (152 items)` ⇒ 58 项失败为**跨 spec 的既有**状态（本 change 的 main spec 字节未变） |
| `openspec validate tlm-unit-assembly-surface --type spec --strict` | **rc=1**，唯一 issue = ⚠️ **Purpose 段是占位句**（前次 `openspec archive` 建能力时写入的占位文本；⚠️ MODIFIED **不会**改写 Purpose ⇒ 归档后依旧存在） |
| `openspec validate cpptlm-tlm-unit-assembly-v22-closeout --strict` | **rc=0**（valid）✅ |

⇒ **AC-2 的可判定形式**（建议 architect 按此回填，⛔ 不用全仓 `--specs` 作判据）：
1. main spec `:158-166` / `:179-186` **已被** AC-1 的正文替换（`grep` 旧全称句 = 0 命中）；
2. `openspec validate cpptlm-tlm-unit-assembly-v22-closeout --strict` = valid（**改动前后均** valid）；
3. `openspec validate tlm-unit-assembly-surface --type spec --strict` 的 issue 集合**与归档前基线一致**（**未新增** issue；归档前后对照命令见 §3）—— 基线快照已存：`.rddf/reviews/` 交付说明中附基线口径。

### 2.2 归档合并**预演**结果（scratch 副本，非真实仓；✅ 已跑）

在 `/tmp/opencode/merge-sim`（仅含 `openspec/specs/tlm-unit-assembly-surface/spec.md` + 本 change 的 `openspec/changes/<change>/` 副本）执行 `openspec archive <change> --yes`：

| 项 | 结果 |
|---|---|
| 合并动作 | `~ 2 modified`；`Totals: + 0, ~ 2, - 0, → 0` ⇒ **恰好 2 个 requirement 被整段替换**，无新增/删除 requirement ⇒ 其余 10 个 requirement **逐字未动** ✓ |
| 场景保留 | `缺失 leaf adapter 硬错误` / `跨壳同名实例硬错误` 均在合并结果中；新增场景 `歧义名未被 group: 引用 ⇒ 不报错` + `歧义名集合口径（同名 + 不同来源）` ✓ |
| 旧口径残留 | `grep -c "对象/叶"` = **0**；`grep -c "同一装配内跨层同名实例 SHALL 为硬错误"` = **0** ✓ |
| 合并后 issue 集合 | 与基线**一致**（唯一 issue = 既有 Purpose 占位 warning）✓ |

⚠️ **预演抓到的 2 个真问题（已在 delta 修正）**：
① **正文与括注自相矛盾** —— 正文句仍写「同名**对象/叶**实例名」而括注已按 critic S1 改为「全部实例名（含模块实例名）」⇒ 归档会把**自相矛盾的正文**冻进 main spec ⇒ 已把正文同步为「同名**实例名**」。
② **合并后新增 warning** —— `openspec validate` 对「Requirement text is very long (>500 characters)」告警 ⇒ 与基线 issue 集合**不一致** ⇒ 已把 3 条括注**下沉为 scenario**（`歧义名集合口径（同名 + 不同来源）`）⇒ 正文只保留 AC-1 要求的 5 个规范短语 ⇒ 合并后 issue 集合回到基线。

⇒ **architect 须知**：main spec 的「同名实例」口径最终由 **scenario** `歧义名集合口径（同名 + 不同来源）` 承载（正文段落限长 ≤ 500 字符 ⇒ 括注不入正文）。


---

## 3. 复现命令（architect 可直接执行）

```bash
# ── V22-7 / V22-14 专测 ──
./build/bin/cpptlm_tests "[v22-7]"                       # V22-7（存活期撤销断言）
./build/bin/cpptlm_tests "[bind-source]"                 # V22-14（正向 + 反向 + 零误伤负例）

# ── V22-18 / V22-21 既有正/负例 ──
./build/bin/cpptlm_tests "[json-assembly][adapter]"      # V22-18
./build/bin/cpptlm_tests "[json-assembly][naming]"       # V22-21

# ── 全量与计数 ──
./build/bin/cpptlm_tests "[json-assembly]" -r compact     # 39 cases，failures=0
./build/bin/cpptlm_tests --list-tests "[json-assembly]" | grep "matching test cases"   # 39
grep -c "^TEST_CASE" test/test_tlm_unit_json_assembly.cc                            # 28

# ── 归档后（main spec 正文收敛核对）──
openspec validate cpptlm-tlm-unit-assembly-v22-closeout --strict          # valid（改动前后均 valid）
grep -n "同一装配内跨层同名实例 SHALL 为硬错误" openspec/specs/tlm-unit-assembly-surface/spec.md   # 应无命中
grep -n "直接装配的本层" openspec/specs/tlm-unit-assembly-surface/spec.md                          # 应命中（leaf-adapter 新正文）
# ⚠️ 全仓 --specs 基线（既有 58 failed，非本 change 引入；归档前后应**一致**，不得新增）：
openspec validate --specs --strict | tail -2                               # 归档前后应同为 "94 passed, 58 failed"
openspec validate tlm-unit-assembly-surface --type spec --strict           # 归档前后 issue 集合应一致（唯一 issue = 既有 Purpose 占位句）
```

---

## 4. 本包未覆盖 / 明确留白

| 项 | 状态 | 说明 |
|---|---|---|
| V22-10 独立用例 | ⛔ **不做** | 由 V22-14 双向等价覆盖；**等价性待 architect 裁定**（归档前置）。若 architect 否决 ⇒ 须另立 change（不在本 change 范围）。 |
| F-14 全量修复 | ⛔ **不做** | 同名残留（同一子树根下的同名兄弟形态）不在 V22-21 的关闭范围 ⇒ 归 **`ADR-X.22` F-14**（`ModuleGroup` 全局 instance 表按名覆盖）的组表覆盖风险面，F-14 全量修复另立载体（⚠️ 原写「`ADR-X.23` F-14」为误引 —— X.23 的 F-14 是 `EventQueue`/`TickEvent` 泄漏；已由 architect 2026-12-10 更正）。 |
| `ADR-X.22` 正文 / 判据 checkbox / Status | ⛔ **不动** | 回填与 `Accepted` 判定由 architect 在本 change 归档后做（builder 不单方面改 ADR）。 |
| 既有 json-assembly change 的归档历史 | ⛔ **不动** | AC-11 澄清块以**文件末尾独立块**追加（不改写历史原文）。 |
