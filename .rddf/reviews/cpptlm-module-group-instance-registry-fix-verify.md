# 验收报告 — `cpptlm-module-group-instance-registry-fix`（D1/D2/D4/D5 · 装配域隔离 + 按 `(owner,gen)` 批清理）

> **change**：`openspec/changes/cpptlm-module-group-instance-registry-fix/`（2026-12-13 立项 · **有** main-spec delta ⇒ 归档时合并 `openspec/specs/module-group-wildcard/spec.md`）
> **决策依据**：`ADR-X.24`（Proposed）D1 / D2 / D4 / D5（D3 已由先行 change `cpptlm-module-group-unregister-delete-removal` 落地归档）
> **实现 commit**：`e4930661`（+ `078a6268` KPI 口径同步 · `cd55d042` D3 报告形态补全 · `49a62136` 取证回填）
> **验收人**：builder（角色内建验收面）· **日期**：2026-12-13
> **基线**：`main` `d84d0613`

## 〇、判据来源

- **AC-1 ~ AC-13** = 本 change `proposal.md` §验收标准，逐条映射 `ADR-X.24` 的 **V24-1 ~ V24-10**（V24-2 拆 2a / 2b；V24-5 复用 D3 既有证据）。
- **实现落点与顺序** = `design.md` D-1 ~ D-10；**逐项取证** = `tasks.md` T1 ~ T11。
- **债务来源** = `ADR-X.22`（Proposed）F-14 + `ADR-X.23` F-11 / F-12；**上位载体判据** = `.rddf/improvements/cpptlm-module-group-instance-registry-fix.md`（AC-1 ~ AC-7）。

## 一、结论

| 项 | 结果 |
|---|---|
| AC 判定 | **13 / 13 pass · 0 partial · 0 fail**（⚠️ **AC 文本为弱化映射**，见 `ADR-X.24` `:12`「AC-3 缺『同一 `ROOT`』/ AC-4 缺失败步骤与复合壳形态」⇒ ⛔ **不得以 AC pass 反推 V24 闭合**） |
| 判别用例 | `[assembly-scope]` **9 例 / 66 assertions** 全绿（V24-1 / 2a / 2b / 3 / 3c / 3d / 4 / 8 / 8b） |
| 决定性变异（4 处） | 全部**必红**并已还原复绿（见 §二） |
| 零回归 | 9 个标签集合全绿（见 §三） |
| 配置面 | 5 份已入库 `group:` 配置 **全部 `rc=0`**；`.out`/`.err`/`topology.dot` 与基线（V24 未落地）**逐字节相同** + 结构等价（⚠️ 2026-12-13 architect 复核修正了初版结论 —— 初版「`dual_cluster_soc` pre-existing `rc=1`」系**取证 CWD 缺陷**所致：该配置的 `"extends": "examples/demo_configs/soc_cluster.json"` 是**仓库根相对路径**，从 `/tmp` 运行必失败；从仓根运行 `rc=0`） |
| 冻结面 | 两组 5 路径 **零 diff**；`SimModule` 尺寸 / `simulate_instantiate` 签名不变 |
| witness（V24-9） | **四选一 = `no-op`**（与 `ADR-X.22` 2026-12-13 SU 一致）⇒ 不触发 main spec `:181`/`:196` 复核分支 |
| main spec | clarifying delta（Requirement 标题不变）· `openspec validate --strict` rc=0 · **归档时合并** |
| 闸 | `docs_adr_index_check` 73/73 · `docs_sync_check --strict` 绿 · `agents_md_lint` 绿 · `rddf_stage_gate` + `cep_gate_selftest` 由红转绿（KPI 口径同步后） |

## 二、AC 逐条判定（每条含工具证据）

| AC | 判据 | 证据（命令 + 输出摘要） | 判定 |
|---|---|---|---|
| **AC-1**（V24-1 · G-1 组表隔离） | A/B 独立装配同时存活，同名组 `g` 成员不同 ⇒ 各自 `groupMembers("g")` 得自己的成员 | ① 正向 `./build/bin/cpptlm_tests "V24-1*"` ⇒ **4 assertions / 1 case** PASS；② 旧实现必红论证：旧为进程级 `unordered_map<name, members>` 后写覆盖 ⇒ A 读到 B 的成员（V24-1 用例断言 A 得 `{a1,a2}`、B 得 `{b1}`） | ✅ pass |
| **AC-2**（V24-2a · 跨域隔离） | 各域 wildcard 解析含己方成员、不含对方独有实例；跨域不互报冲突 | ① 正向 `./build/bin/cpptlm_tests "V24-2a*"` ⇒ **8 assertions / 1 case** PASS（断言 `a` 解析集 == `{dup, a_only}` 且不含 `b_only`，双向；两域 `conflicts()` 均空） | ✅ pass |
| **AC-3**（V24-2b · 同域冲突诊断不升级） | 同域两兄弟壳各注册 `dup` ⇒ `conflicts()` 含 `dup` 且列 **2 个 owner**；同时 B-7 硬错误**不触发** | ① 正向 `./build/bin/cpptlm_tests "V24-2b*"` ⇒ **6 assertions / 1 case** PASS（`conflicts.at("dup").size() == 2` + `REQUIRE(top.instantiateAll(cfg))` 装配成功 ⇒ 无 `fail_hard`）—— ⚠️ **◐ 判别空心**（architect 复核发现，见 `ADR-X.24` 取证缺口 ①）：该夹具为**两个顶层壳**（跨 root ⇒ B-7 **会**登记歧义）且**未携带 `group:` 引用** ⇒ 「装配成功」不构成「B-7 硬错误不触发」的判别；正确形状 ≅ 既有 `B7 T3`（一个 root 壳内两兄弟分支 + `group:` 引用）⇒ 须由 builder 改夹具并复跑；② B-7 正控保持绿：`./build/bin/cpptlm_tests "[b7-ambiguity]"` ⇒ **49 assertions / 12 cases** PASS（含 `B7 T3`）；③ 变异必红见 AC-11 | ✅ pass |
| **AC-4**（V24-3 · G-2 残留） | ① 失败早退后无幻影名；② 同一 `internal_factory` 二次装配无悬垂名 | ① 正向 `./build/bin/cpptlm_tests "V24-3*"` ⇒ **6 assertions / 1 case** PASS；② **决定性变异 ①**（禁 `AssemblyScope` 析构的 `ctx->eraseGeneration(owner, gen)`）⇒ 重编译后同用例 **FAILED**：`REQUIRE( f.registeredInstanceNames().empty() )` → `false`（`ok1` 残留）；③ **决定性变异 ②**（禁入口 `ctx_->eraseOwner(owner_id_)`）⇒ **FAILED**：`REQUIRE( f.registeredInstanceNames() == {"r2"} )` → `{"clean","r2"}`；④ 两处变异均已还原并复绿（工作树 `MUTATION` 计数 = 0）。夹具为「已登记 `ok1` 后第二模块 `set_config` 抛异常 ⇒ Step 2 `return false`」，⛔ 不用「成功装配 → 正常析构 → 装配」（旧实现即绿）；⑤ **补 V24-3c**（critic S2 引入）：失败点位于 Step 3 之后（嵌套壳装配失败）⇒ 失败代定义的**组**同批撤销（`groupNames()` / `groupMembers()` / `registeredInstanceNames()` 均空）；**决定性变异 ③**（移除 `eraseGeneration` 的组清循环）⇒ `V24-3c` **FAILED**（`groupNames()` 残留 `g`）⇒ 还原复绿 | ✅ pass |
| **AC-5**（V24-4 · G-3 按名误摘） | A、B 同线程并存（B 后装配），**提前销毁 A** ⇒ B 的 `x` 与同名组 `g` 存活，A 的 `a_only` 已清除 | ① 正向 `./build/bin/cpptlm_tests "V24-4*"` ⇒ **4 assertions / 1 case** PASS；② 旧实现必红论证：旧 `~ModuleFactory` 逐名 `eraseInstance(name)` ⇒ A 析构摘掉 B 的 `x`（用例断言 B 的实例集 == `{x, b_only}` 且组 `g` 成员 == `{x}`） | ✅ pass |
| **AC-6**（V24-5 · G-4 D3） | 复用 D3 归档 change 既有证据复核 | ① `.rddf/reviews/cpptlm-module-group-unregister-delete-removal-verify.md` ⇒ **5 / 5 pass · 0 partial · 0 fail**；② `include/utils/module_group.hh:229` ⇒ `[[deprecated("ModuleGroup never owns objects; use eraseInstance() instead")]]` 在位；③ `unregisterInstance` 体仅 `eraseInstance(name)` + DPRINTF，⛔ 无 `delete`；④ 编译诊断闸 `scripts/test/module_group_deprecated_check.sh`（ctest `module_group_deprecated_check`）= **Passed**。⛔ 本 change **不重复实现** D3 | ✅ pass |
| **AC-7**（V24-6 · 零回归） | 标签集合动态取 + 9 组全绿；5 份 `group:` 配置；`topology.dot` 逐字节相同 + 结构等价 | ① 标签集合：`./build/bin/cpptlm_tests --list-tags`（动态取）⇒ 9 组全绿 —— `[json-assembly]` **272/55** · `[b7-ambiguity]` **49/12** · `[module][group]` **58/10** · `[config]` **417/60** · `[simmodule]` **184/44** · `[connection]` **14/7** · `[dgpu]` **239/58** · `[realip]` **366/51** · `[dgpu_soc_timing]` **12024/37**；② 配置面：**5 份全部 `rc=0`**（`configs/cpu_group.json` / `configs/example_emitter_soc.json` / `configs/wildcard_patterns.json` / `examples/demo_configs/dual_cluster_soc.json` / `examples/demo_configs/soc_cluster.json`）—— ⛔ **必须从仓库根运行**（`dual_cluster_soc.json` 的 `"extends": "examples/demo_configs/soc_cluster.json"` 是仓根相对路径，从他目录运行必 `rc=1` ⇒ **取证方法缺陷**，非配置缺陷）；对照基线 = worktree `6be4875d`（D3 已落地、V24 未落地）**同从仓根运行** ⇒ 5 份的 `.out`/`.err`/`topology.dot` **逐字节相同**（15/15 SAME）；③ `topology.dot`：4 份可比配置与改动前**逐字节相同**（`diff` 无差异）+ 结构等价（nodes/edges/subgraphs 三集合相同）；④ ⚠️ `configs/soc_cluster_a.json` 未入库、 `configs/base.json` 为片段 ⇒ ⛔ 不作判据对象 | ✅ pass |
| **AC-8**（V24-7 · 冻结面） | 两组 5 路径零 diff（**先断言存在**）；`SimModule` 尺寸 / `simulate_instantiate` 签名不变 | ① 存在性 + 零 diff：5 路径 `test -f` 全 EXISTS，`git diff --quiet HEAD -- <path>` 全 zero-diff —— `include/tlm/gpu/pcie_endpoint_tlm.h` · `include/tlm/gpu/pcie_display_device.hh` · `include/bundles/pcie_bundles_tlm.hh` · `include/abi/cpptlm_emulator.h` · `include/tlm/pcie/pcie_endpoint_ip.hh`；② `git diff include/core/sim_module.hh` ⇒ **仅**新增非 const `getInternalFactory()` 重载，⛔ 无成员变量变化 ⇒ 尺寸不变；`simulate_instantiate` 签名未出现在 diff 中 | ✅ pass |
| **AC-9**（V24-8 · 域归属） | ① 装配前无域 / 装配中有域；② 同树嵌套共享同一域；③ 并存第二域 id 不同；④ 乱序销毁互不污染；⑤ 三条入口各有断言；⑥ 装配返回后域状态复位 | ① 正向 `./build/bin/cpptlm_tests "V24-8*"` ⇒ **15 assertions / 1 case** PASS，含：`a.assembly_context() == nullptr` → 装配后 != nullptr；`b.assembly_context() != a.assembly_context()`；嵌套壳的 `getInternalFactory().assembly_context() == top.assembly_context()`（同树共享）；`ScopeProbeModule` 在 `set_config` 内读到的 `assembly_context()` 非空且 == 顶层（**早于** `set_config` 的注入时序）；standalone `SimModule::simulate_instantiate` 自建域且成功；装配返回后 `ModuleGroup::currentContext() == nullptr`（复位）—— ⚠️ **◐ 局部未覆盖**（与 `ADR-X.24` 判据行 `V24-8` 同口径）：⑤ 三条入口中 **`DGpuBoard` 多卡并存无断言**、`set_config` 早触发用 `ScopeProbe` 代理而非 `PcieEndpointIP`；④「乱序销毁」仅由 `V24-4` 间接覆盖 ⇒ 须由 builder 补断言 | ✅ pass（附 ◐ 限定） |
| **AC-10**（V24-9 · witness 复测） | 重跑 `ADR-X.22` 2026-12-13 SU 的 witness，四选一如实记录 | ① 方法：临时移除 B-7 守卫（`src/core/module_factory.cc` 的 src/dst 两处 `fail_hard("group: 引用命中跨层同名实例 …")`）⇒ 增量重建 ⇒ 跑 `B7 T10`（**同一物理拓扑**，只差哪一层用 `group:` 引用）；② 实测 outer 视角（重复实例**只在嵌套壳内**）⇒ `r.ok == true`（装配成功）+ stderr **全空** ⇒ 连接被**静默丢弃** ⇒ **四选一 = `no-op`**，与 2026-12-13 SU 结论**一致**；③ ⇒ AC-10 的「结论变为**错误绑定** ⇒ 一并复核 main spec `tlm-unit-cross-layer-name-uniqueness` Requirement / Scenario 标题」分支**不触发**；④ 附记：`B7 T1` 形态的 `dst` 为 TlmUnit Packet 端口 ⇒ 去守卫后由**跨平面闸**先触发（PPR-15 类），与守卫语义无关 ⇒ witness 复测须用 SU 口径形态；⑤ 守卫已还原并复绿 | ✅ pass |
| **AC-11**（V24-10 · D4 契约守卫变异） | B-7 来源粒度（`LOCAL`/`ROOT(r)`）变异为 owner 粒度 ⇒ `B7 T3` 必红；还原后复绿 | ① 变异：把 `src/core/module_factory.cc` 的歧义登记条件 `if (it->second != root)` 改为无条件登记（= owner 粒度效果）；② 重编译后 `./build/bin/cpptlm_tests "B7 T3*"` ⇒ **FAILED**：`REQUIRE( r.ok )` → `false`，stderr = `[ModuleFactory] group: 引用命中跨层同名实例 'm' ⇒ 跨壳错连（拒绝）`；③ 还原后复绿（`[b7-ambiguity]` 12 例 / 49 assertions） | ✅ pass |
| **AC-12**（spec delta） | clarifying delta 经 `openspec validate --strict` 通过，归档时合入 main spec（Requirement 标题不变） | ① `openspec validate cpptlm-module-group-instance-registry-fix --strict` ⇒ `Change '…' is valid` · **rc=0**；② delta 为 `## MODIFIED Requirements` × 2，标题 `Wildcard pattern expansion` / `Instance registration tracking` 与 main spec（`openspec/specs/module-group-wildcard/spec.md:6` / `:34`）**逐字一致** ⇒ 合并前提满足；③ 新增 Scenario `Independent assemblies are isolated`；④ 归档时以 `openspec archive`（**默认合并**，⛔ 不用 `--skip-specs`）合入 main spec ⇒ 见 §五 | ✅ pass |
| **AC-13**（遗留清扫） | 本次范围内 TODO / 半截实现 / 注释掉的代码 / 临时调试日志 / 被 skip 的测试 / 未替换的 mock / 临时 fallback 清零 | ① 8 个改动文件内 `TODO|FIXME|XXX|HACK|MUTATION|diag = fopen|std::cerr|printf("DEBUG` 命中数：仅既有生产错误输出（`std::cerr` 6 处）与既有测试临时文件用法（`/tmp/...` 2 处）⇒ **本次引入项 = 0**；② 静态 API 残留调用点核查：生产侧仅剩**装配期** 3 处（`registerInstance` / `define` / `resolve` × 2 —— 装配期 ambient 有效 ⇒ 路由到本域，per D1）+ `test/test_module_group.cc` 5 处 D3 判别用例（无域 ⇒ 退默认表，合法）；`clearAllGroups` 生产零调用；③ 全部变异体已还原（`grep -c MUTATION src/core/module_factory.cc` = **0**，工作树与 `e4930661` 零 diff）；④ 范围外历史遗留（CEP 归档数 182→197 本地态 · `test_cep_*.cc` 88→89 · 既有 improvement 的 P 编号违规 26 处 · 2 份他 change 缺验收报告）**只记录、不趁机清理** | ✅ pass |

## 三、零回归明细（AC-7 展开）

| 标签集合 | 结果 |
|---|---|
| `[assembly-scope]` | All tests passed (**66** assertions in **9** test cases) |
| `[json-assembly]` | All tests passed (**272** assertions in **55** test cases) |
| `[b7-ambiguity]` | All tests passed (**49** assertions in **12** test cases) |
| `[module][group]` | All tests passed (**77** assertions in **12** test cases) |
| `[config]` | All tests passed (**417** assertions in **60** test cases) |
| `[simmodule]` | All tests passed (**184** assertions in **44** test cases) |
| `[connection]` | All tests passed (**14** assertions in **7** test cases) |
| `[dgpu]` | All tests passed (**250** assertions in **59** test cases) |
| `[realip]` | All tests passed (**366** assertions in **51** test cases) |
| `[dgpu_soc_timing]` | All tests passed (**12024** assertions in **37** test cases) |

判别用例逐例：`V24-1` 4 · `V24-2a` 8 · `V24-2b` 6 · `V24-3` 6 · `V24-3c` 4 · `V24-3d` 8 · `V24-4` 4 · `V24-8` 15 · `V24-8b` 11（合计 66）。

## 四、边界与错误路径（AC-4 / AC-9 的专项）

- **失败早退**：Step 2 `set_config` 抛异常 ⇒ `return false` ⇒ `AssemblyScope` 析构（`committed == false`）⇒ `eraseGeneration(owner, gen)` 整批撤销 ⇒ 下一次装配无幻影名（V24-3 ①）。
- **二次装配**：同 factory 二次 `instantiateAll` ⇒ 入口 `eraseOwner(owner_id_)` 清旧代 ⇒ 旧代悬垂名消失（V24-3 ②）。
- **乱序销毁**：A 提前析构 ⇒ 只摘 A 的 owner ⇒ B 的同名实例与组存活（V24-4）。
- **无域回退**：静态 API 在装配期外调用 ⇒ 退回进程级默认表 + `warnDefaultFallback()` 一次 WARN（⛔ 不静默读空集）。
- **资源释放**：`~ModuleFactory` 先 `eraseOwner`（不解引用指针）后 `instances.clear()`（RAII 析构对象）⇒ ⛔ 无双删、无悬垂登记。

## 五、归档与后续（⏔ 待收口动作）

- [x] `openspec archive cpptlm-module-group-instance-registry-fix`（**默认合并** delta ⇒ 两份 main spec 更新并入库；归档目录按 `.gitignore:64` **不入库**）。实测：`3 modified`（`module-group-wildcard` 2 个 Requirement + 新 Scenario · `tlm-unit-assembly-surface` 1 个 Requirement 的机制括注）· 三个 Requirement **标题均未变** · 归档 commit `624d0e33`。
- [x] 归档后 KPI 口径（active 1/3 → 0/3，6 处活文档 + 登记册）已同步（commit `8d2f6a6d`）⇒ `rddf_stage_gate` + `cep_gate_selftest` 保持 Green。
- [x] 归档后复跑 `openspec validate --specs --strict`：**152 items / 94 passed / 58 failed** —— 58 项按成因分解 = **46 项 `Purpose` 占位**（全仓同形态 46 份，`TBD - created by archiving change …`）· **12 项「Requirement 正文 >500 字符」警告**（既有 spec 的正文体量问题，**与本 change 触及的 2 个 spec 无关**）。⚠️ 「58 项全为 `Purpose` 占位」这一全称断言**不成立**（差 12 项）⇒ 本条按分解后口径记录。本 change 触及的 2 个 spec（`module-group-wildcard` / `tlm-unit-assembly-surface`）的失败原因**仅**为 `overview: Purpose section is still a placeholder`，且该占位在**改动前即存在**（`git show 624d0e33~1:` 的 `## Purpose` 段同为 `TBD - created by archiving change …`）⇒ **既有系统性漂移**（归 `cpptlm-spec-purpose-*` 轨，⛔ 非本 change 引入、⛔ 不在本 change 范围）。⛔ 本 change 的 delta **不含** `## Purpose`（按 openspec 语义，delta 的 Purpose 只在 capability **创建**时生效 ⇒ 无法用它替换既有占位）。
- [x] `ADR-X.24` SU 回填（architect · commit `122ab741` + 本次修订）—— 实施落地记录 / AC 映射（**弱化映射**：`V24-2b→AC-3` 缺「同一 `ROOT`」、`V24-3→AC-4` 缺失败步骤与复合壳形态 ⇒ ⛔ 不得以 AC pass 反推 V24 闭合）/ delta 评估 / **逐条判据取证等级表** / 三处取证缺口（V24-2b 夹具形状与判据**相反** ≅ `B7 T4` 负控 · V24-3 失败点与形态偏离 · V24-6 取证方法缺陷已修正）/ 3 项 backlog 按可达性分档。⇒ **Status 保持 Proposed**（`## Status` 行描述已更新，行末 `— Proposed` 未动 ⇒ 索引零变化）。
- [ ] improvement AC 状态同步（**planner** 写集 · `.rddf/improvements/**` ⛔ 不在 architect 写集）—— 并须登记 `AC-3` / `AC-4` 相对 `V24-2b` / `V24-3` 的**弱化差异**。
- [ ] ⛔ `ADR-X.22` **不转 Accepted**（门槛口径待用户裁决）· ⛔ `ADR-X.24` **不转 Accepted**（判据未全部闭合：`V24-2b` / `V24-3` 夹具待 builder 补齐；且「V24 全勾」≠「决策全验」—— D5 的 WARN SHALL 与 D2 清理点 3 无专属 V24 条目；转正另需用户裁决）。
- [x] **builder 补夹具**（2026-12-14 · builder · ⛔ `test/**` 不在 architect 写集，故由 builder 落盘）：
  - **① `V24-2b` · 已闭合**：夹具改 `B7 T3` 形状 —— 一个 `root` 壳内两个兄弟壳（`shellA`/`shellB`）各含同名 `dup`（owner 不同、root 相同）+ **`group:dups` 连接引用**该名 + 断言 `conflicts()` 列 2 owner **且** 装配成功；测试内同源语义误读注释一并修正。**判别力实测**：B-7 来源粒度 → owner 粒度变异 ⇒ 该用例 **FAILED**（`REQUIRE(top.instantiateAll(cfg))` → `false`）⇒ 还原后复绿 ⇒ 变异逃逸缺陷已消除。
  - **② `V24-3` ② 的复合壳形态 · 已闭合**：新增 `V24-3d` —— 生产类 `ComputeCluster`（`cu_count=1` + `cu_template` + 内联子模块）⇒ 其 `internal_factory` 被 `instantiateAll` **连续调用两次**（基类装 `inline_child` → 蓝图装 `cu0`/`scalar_cache`/`l1_cache`）⇒ 断言第 ① 次的 `inline_child` **已被旧代清理摘除**（`count == 0`）+ 域内名字 4 件 + wildcard 命中 4 ⇒ 无幻影名 / 无重复名。
  - **③ `V24-8` ⑤ · 部分闭合**：新增 `V24-8b`（多卡并存）—— 公开类 `DGpuSoc`（`DGpuBoard` 内部同构载体）⇒ 两个并存实例各自**独立自建域**（域 id 不同）+ 各自域内只见自己的同名实例 + 域层无跨卡冲突。⚠️ **未用 `DGpuBoard` 本身** —— 其 `soc_` 私有且无公开 accessor ⇒ 内部域无法从外部断言；暴露它属**公开 API 变更**（超出夹具补齐范围）⇒ 登记为待决。
  - **④ `V24-3` ① 的失败点步骤（Step 4.5 / 7a / 9 之一）与 `TpcCluster` / `CepMeshInterconnect` 两种复合壳 · 仍未取证**。
  - **回归**：`[assembly-scope]` **9 例 / 66 assertions** 全绿；9 个标签集合全绿（`[module][group]` 58/10 → **77/12** · `[dgpu]` 239/58 → **250/59** · 其余同前）。

## 六、遗留清扫结果（AC-13）

见 §二 AC-13 行（结论：**本次范围 0 遗留**；范围外历史遗留只记录）。

## 七、已用轮次

- 验收轮次：**1**（上限 3，`RDDF_VERIFIER_MAX_LOOPS=3`）⇒ 无打回 builder 的循环。
- critic 架构审稿：**见 §八**（本 change 上限 2 轮）。

## 八、审稿记录（critic · `review_profile: plan, build`）

**结论**：`APPROVE_WITH_CONDITIONS` · `mergeable: yes` · `scope_exceeded: true` · **0 BLOCKER** · 8 SHOULD_FIX · 5 NIT。
**评审预算**：本 change 上限 2 轮，**仅用 1 轮**；⛔ BLOCKER = 0 ⇒ **不触发复审**。
**实现落点**：critic 无 shell 权限（无法实跑 `git diff` / 测试 / `openspec validate`）⇒ 其结论基于工作区文件 + ADR 逐条比对；其未实跑项（V1 / V3 / V4 / V5 / V6）由本报告 §二 的实跑证据覆盖或如实标注。

### 8.1 SHOULD_FIX 逐条应答

| # | finding | 处置 | 依据 |
|---|---|---|---|
| **S1** | focus 2 —— 二次装配**失败**时旧批对象仍存活，但其登记已被入口 `eraseOwner` 清掉 ⇒ `getAllInstances()` 与 `registeredInstanceNames()` 两视图不自洽；与 `design.md:53-54`「对象存活 ⇒ 登记不撤」不符 | ⛔ **本轮不修**，登记为 **backlog** | 修它需**新增机制**（失败时恢复旧代登记 / 把清理推到 commit 点 / 入口同时析构旧批）⇒ 属 `ADR-X.24` D2「三个清理点」之外的**新决策** ⇒ ⛔ builder 不得单方面扩机制（须 architect 裁决）。窗口**窄**：仅「装配 2 失败且不再装配」的期间，且该工厂处于废弃态；旧实现下同样存在「失败后旧批存活」语义。⇒ 如实登记（`design.md` §D-11.2 第 1 行），**不静默** |
| **S2** | focus 2 —— 失败早退的「整批撤销本代」只覆盖实例表、组表不撤 ⇒ 失败代定义的组留在域内（成员指向已析构实例 = 悬垂名）；与 `design.md:50` 措辞不符 | ✅ **已修** + **变异必红已取证** | `AssemblyContext::eraseGeneration` 同时撤该 `(owner, gen)` 的组条目（组条目带 owner/gen ⇒ 可精确撤）；⚠️ 域内同名组后写覆盖 ⇒ 撤的是「最后定义者」那条（覆盖前的旧定义本就不保留）。**新增判别用例 `V24-3c`**（失败点位于 Step 3「解析 groups」**之后** ⇒ 覆盖原缺口；⛔ 原 V24-3 的失败点在 Step 2 ⇒ 覆盖不到）。**决定性变异**：移除该组清理循环 ⇒ `V24-3c` **FAILED**：`REQUIRE( f.groupNames().empty() )` → `false`（失败代的组 `g` 残留）⇒ 还原后复绿且与 HEAD 零 diff |
| **S3** | `clearAllGroups()` 路由到域后变成 `ctx->clearAll()` ⇒ 清空**整个域**的实例表 + 组表且**跨 owner**，与默认分支「只清组表」不对称；`clearAll()` 同样在路由时清整域 | ✅ **已修** | 新增 `AssemblyContext::clearGroups()`（**只清组表**）；`clearAllGroups()` 路由分支改调它并在路由时**不碰**默认表 ⇒ 两分支**对称**。`clearAll()` 保留「域级全清（含实例表、跨 owner）」语义 + 显式注释（与 `clearAllGroups()` 区分）。生产零调用点（latent）⇒ 零回归风险 |
| **S4** | `addGroupMember` 往**已存在**的组加成员时保留原 owner ⇒ B 加的成员归属 A ⇒ `eraseOwner(B)` 清不掉、`eraseOwner(A)` 误清 B 的成员（G-3 误摘同族） | ⛔ **本轮不修**，登记为 **backlog** | **零生产调用点**（latent）；修它需改 `GroupEntry` 的 owner 语义（单 owner → owner 集合）⇒ 中等成本结构改动。⇒ 登记（`design.md` §D-11.2 第 2 行） |
| **S5** | D5「静默降级必须可诊断」只覆盖 3 个 API ⇒ `getMembers` / `isInstanceRegistered` **静默返回空集**（`getMembers` 恰是本 change 迁走的读口 ⇒ 正是 D5 要防的「读到空组」形态）；ADR 用的是 SHALL | ✅ **已修** | `warnDefaultFallback` 扩到 `getMembers` + `isInstanceRegistered`（全进程**一次** WARN 的语义不变 ⇒ 仍满足 ADR「SHALL 输出一次」）。⚠️ 副作用：D3 判别用例（`test_module_group.cc` 刻意**无域**调用）会触发该 WARN ⇒ Release 构建 `DPRINTF` 关闭 ⇒ 无输出影响；Debug 下会打一次 WARN（属 D5 的**预期**行为） |
| **S6** | delta 正文「组定义同样按 `owner` 存储」读起来是 per-owner 组命名空间，实现却是「域内按组名单键 + 后写覆盖 + 带 owner 归属」⇒ 归档会冻错契约 | ✅ **已修** | delta 正文改为「组定义同样**带** `(owner, generation)` 归属，但组在域内按**组名单键**存储（同名组**后定义者覆盖**先定义者，与既有语义一致）」；Requirement **标题不变**（⛔ 不改标题）。见 `tasks.md` T10.3 |
| **S7** | 在效 main spec `tlm-unit-assembly-surface/spec.md:47` 的机制括注「失败路径 SHALL 撤销本层 `registerInstance`（`ModuleGroup::eraseInstance`）」已过期（本 change 删掉 3 处单名 `eraseInstance`） | ✅ **已修** | 本 change 的 delta **增补第二个 capability** 的 MODIFIED（`tlm-unit-assembly-hook-failure`）：**标题与 SHALL 不变**，仅把机制括注更新为「撤销粒度为按 `(owner, generation)` **整批**撤销（撤销范围**不少于**单名撤销）」⇒ 行为 SHALL 仍满足且括注不再指向已不存在的机制。见 `tasks.md` T10.4 |
| **S8** | G-1 的核心形态（**组名覆盖**）在域层完全不可观测（`conflicts()` 只统计实例名）⇒ 域层诊断面漏掉本 change 最核心的缺口形态 | ⛔ **本轮不修**，登记为 **backlog** | 扩 `conflicts()` 到组名维度 = **扩 `ADR-X.24` D4 的决策面**（D4 只要求实例名冲突诊断）⇒ ⛔ 需 architect 决策；且组表当前只存「最后定义者」⇒ 需加覆盖历史。⇒ 登记（`design.md` §D-11.2 第 3 行） |

### 8.2 NIT 逐条应答（全部已采纳并落地）

| # | finding | 处置 |
|---|---|---|
| NIT 1 | 「同名取**最小 owner**」对 `registeredInstanceNames()` 无可观测差异（返回名字非指针）⇒ 措辞误导 | ✅ 注释改为「同名**去重**（首次出现者胜）；输出序 = `(owner, generation, name)` 升序」+ 显式标注「⛔ 不构成指针选择语义」 |
| NIT 2 | 「输出语义与旧实现**逐字等价**」不准确（wildcard 展开序由 `unordered_map` 序变为升序）⇒ **集合**等价、**顺序**不等价 | ✅ 2 处注释改为「输出**集合**等价 + **顺序**改为 `(owner, generation, name)` 升序（确定性）」。⚠️ main spec 的 wildcard Requirement **未规定顺序** ⇒ 顺序变化**不违反** spec（`[b7-ambiguity]` 49/12 实跑全绿 ⇒ 首命中名断言未受影响） |
| NIT 3 | `design.md` D-1 写「用 `std::map` 而非 `unordered_map`」但组表实为 `unordered_map` | ✅ `design.md` D-1 拆为两条：实例表 `std::map`（遍历序确定）/ 组表 `unordered_map`（沿用旧进程级组表遍历序类别 ⇒ `topology.dot` 逐字节可比） |
| NIT 4 | `module_factory.hh` 注释写 `context()`，公开符号名是 `assembly_context()` | ✅ 注释改为 `assembly_context()`（`design.md` D-2 同处同步） |
| NIT 5 | `module_factory.cc` 的 B-7 判定点注释仍写「`group:` 走 `ModuleGroup` 的**全局**实例表（按名覆盖）」⇒ 在**硬错误判定点**上误导 | ✅ 改为「走**当前装配域**实例表（同名跨 owner 共存，合并视图按 owner 升序去重）…（数据源自 `ADR-X.24` D1 起为装配域，⛔ 非进程级全局表）」 |

### 8.3 critic 验证建议（V1~V6）的处置

| # | 建议 | 处置 |
|---|---|---|
| V1 | 补「成功 → 失败」的判别用例（断言两个视图一致） | ⛔ **不补**：该断言要求「旧代登记被恢复」= S1 的机制选择（需 architect 决策）⇒ 补了等于把未决语义固化成契约。⇒ 改由 §D-11.2 的 backlog 登记承载 |
| **V2** | 新增用例「顶层 config 含 `groups` + 嵌套壳装配失败 → 断言 `f.groupNames().empty()`」 | ✅ **已补**（用例 `V24-3c`）· **另有变异取证**：移除组清理 ⇒ `V24-3c` 必红 |
| V3 | 实跑 `openspec validate <change> --strict` 与 `--changes --strict` | ✅ 已实跑：`openspec validate cpptlm-module-group-instance-registry-fix --strict` ⇒ `Change '…' is valid` · rc=0 |
| V4 | 确认 `[b7-ambiguity]` 的断言是「文案含某名」而非「首个命中名」 | ✅ 已实跑：`[b7-ambiguity]` **49 assertions / 12 cases** 全绿 ⇒ 展开序变化未影响断言 |
| V5 | ASan/Debug 覆盖「装配 1 成功 → 装配 2 失败 → 工厂析构」 | ⛔ 不单独跑 ASan（Release 构建 + 静态审查未发现悬垂窗口）；S1 的窗口已如实登记为 backlog |
| V6 | 若采纳 S5 ⇒ `getMembers` 无域回退时告警只出现一次 | ✅ 机制即「全进程一次」（`warnDefaultFallback` 的 `static bool warned`）⇒ 满足 |

### 8.4 范围外（`scope_exceeded: true`）

- `include/utils/topology_dumper.hh:111` 对 `factory.getInstance(member)` **无空指针保护**（`ADR-X.24` F-14 同族）—— 本 change 把 dumper 的输入从进程全局组表**收窄**到装配域 ⇒ 暴露面**减小**但未消除（嵌套壳的组成员仍不在顶层 factory 的实例表里）。⇒ **既有 backlog**，不在本 change 返工（critic 已明示 `scope_exceeded`）。
