# cpptlm-module-group-instance-registry-fix — 交接包（builder → verifier / architect / user）

> **本包是什么**：improvement `.rddf/improvements/cpptlm-module-group-instance-registry-fix.md` 的
> 「已知缺口与交办」**G-1 行**点名的载体文件（`AC-1 / AC-3 / AC-5 / AC-7` 的字面交接包）。
> **形态**：**引用式汇聚** —— 只给指针、结论与缺口；⛔ **不复制** `ADR-X.24` 的决策正文、⛔ **不复制**验收报告的逐条证据。
> **判据真源**（按权威序）
> 1. `docs/adr/ADR-X.24-module-group-assembly-scope.md`（D1/D2/D4/D5 + V24-1~V24-10 + §Status Update 2026-12-13/14）
> 2. `docs/adr/ADR-X.22-tlm-unit-assembly-surface-contract.md`（F-14 缺陷面 + §Status Update 2026-12-14「G-3 回填」）
> 3. `openspec/changes/archive/2026-12-13-cpptlm-module-group-instance-registry-fix/`（AC-1~AC-13 判据来源；⛔ 归档目录不入库）
> 4. `.rddf/reviews/cpptlm-module-group-instance-registry-fix-verify.md`（逐条工具证据 + 审稿应答）
> **⛔ 本包不做**：不勾 `ADR-X.24` 的判据文本、⛔ 不转 Accepted（`ADR-X.22` / `ADR-X.24` 均仍 **Proposed**）、⛔ 不改 main spec。

---

## 1. 交付索引（每项一行；细节见指向的载体）

| 交付 | 载体 | 状态 |
|---|---|---|
| 决策真源（D1 / D2 / D4 / D5） | `docs/adr/ADR-X.24-module-group-assembly-scope.md` | Proposed（oracle 3 轮 REJECT→REJECT→APPROVE · critic REJECT→复审 APPROVE · 0 BLOCKER） |
| 决策真源（D3 · 去 `delete` + `[[deprecated]]`） | 同上（D3 章）+ 归档件 `2026-12-13-cpptlm-module-group-unregister-delete-removal/` | 已实施并归档 |
| 实施（域隔离 / 批清理 / 域层去重诊断 / 显式化） | `include/utils/module_group.hh` · `include/core/module_factory.hh` · `src/core/module_factory.cc` · `include/core/sim_module.hh` | commit `e4930661` + `68b55401` |
| main spec delta（已合并） | `openspec/specs/module-group-wildcard/spec.md`（2 Requirement MODIFIED + Scenario「Independent assemblies are isolated」）· `openspec/specs/tlm-unit-assembly-surface/spec.md`（hook-failure 机制括注） | Requirement 标题均未变 |
| 判别用例 | `test/test_module_group_assembly_scope.cc`（tag `[assembly-scope]`） | 见 §3 |
| 已入库验收报告 | `.rddf/reviews/cpptlm-module-group-instance-registry-fix-verify.md` | 13/13 AC pass（⚠️ AC 文本为**弱化映射**，见 `ADR-X.24` `:12`） |
| 台账 | `.rddf/roadmap/objectives/obj-cep-platform.md` Entry #579 · `obj-tlm-unit-assembly.md` F-14 载体流水行 | 已登记 |

## 2. AC → 证据索引（⛔ 不复述证据内容）

| AC | 证据位置 | 结论 |
|---|---|---|
| AC-1 ~ AC-13 | 验收报告 `## 二、AC 逐条判定`（每条含工具命令 + 输出摘要） | 13 pass / 0 partial / 0 fail |
| AC-4（V24-3 面）的变异 | 验收报告 `## 二` AC-4 + 扩展判据 `V24-3c`（2 处变异必红） | 见 §3.1 本轮补测 |
| AC-7（零回归） | 验收报告 `## 三、零回归明细` | 9 个标签集合零回归 |
| AC-9（V24-8 面） | 验收报告 `## 二` AC-9（15 assertions）+ `## 四` | 见 §4 |
| AC-13（遗留清扫） | 验收报告 `## 六、遗留清扫结果` | 已扫 |
| critic 逐条应答 | 验收报告 `## 八`（`review_profile: plan, build`） | 3 BLOCKER 全闭 · 2 NIT 已处置 |

## 3. 判别用例现状（tag `[assembly-scope]`）

`test/test_module_group_assembly_scope.cc` —— **13 例 / 93 assertions**（命令：`./build/bin/cpptlm_tests "[assembly-scope]"`，**须从仓库根运行**：两个复合壳夹具用仓根相对路径的蓝图）。

| 用例 | 覆盖判据 |
|---|---|
| `V24-1` | 组表按装配域隔离（同名组互不覆盖） |
| `V24-2a` | 跨域隔离（wildcard 不含对方实例 / 不互报冲突） |
| `V24-2b` | 同域多 owner 同名 ⇒ `conflicts()` 诊断可见（⛔ 不升级硬错误） |
| `V24-3` | 失败早退（Step 2）无残留 + 二次装配无悬垂名 |
| `V24-3c` | 失败早退（组定义之后）⇒ 组定义同批撤销 |
| `V24-3d` | 复合壳 `ComputeCluster`（同一 `internal_factory` 二次 `instantiateAll`） |
| **`V24-3e`** | **失败点 = Step 4.5**（嵌套装配失败）⇒ **装配 2** 无幻影名 / 无重复名（V24-3 ① 的失败点步骤面） |
| **`V24-3f`** | 复合壳 **`TpcCluster`** ⇒ 无幻影名 / 无重复名 |
| **`V24-3g`** | 复合壳 **`CepMeshInterconnect`** ⇒ 无幻影名 / 无重复名 |
| `V24-4` | 提前销毁 A 不误摘 B 的同名实例与组 |
| `V24-8` | 域自建 / 独立 / 嵌套共享 / 早注入 / 装配后复位 |
| `V24-8b` | 多卡并存（两个 `DGpuSoc`）⇒ 各自独立域、互不可见 |
| **`V24-8c`** | **真实类 `PcieEndpointIP`** 经 `ModuleFactory` 装配 ⇒ `set_config` 内触发的 composite 装配与顶层**共用同一域**（替代 `ScopeProbe` 代理；V24-8 ⑤ 的早触发入口） |

### 3.1 决定性变异（逐个实跑；⛔ 记录的是实测，不是推断）

| 变异（`src/core/module_factory.cc`） | 期望必红 | 实测 |
|---|---|---|
| 禁 **D2 清理点 1**（`:208` `ctx_->eraseOwner(owner_id_)`） | 二次装配面 | **4 例红**：`V24-3` / `V24-3d` / `V24-3f` / `V24-3g`（85 assertions · 81 passed · 4 failed） |
| 禁 **D2 清理点 2**（`:224` `ctx->eraseGeneration(owner, gen)`） | 失败路径面 | **3 例红**：`V24-3` / `V24-3c` / `V24-3e`（78 assertions · 75 passed · 3 failed） |
| 禁 **创建后立即注入**（`:486` `getInternalFactory().set_assembly_context(ctx_)`） | 注入时序面 | **7 例红**（含 `V24-8c` / `V24-8` / `V24-8b`；67 assertions · 60 passed · 7 failed）⇒ 「漏注入即域分裂」有实测依据 |

- **边界事实（实测，非夹具缺陷）**：`V24-3e` 对**清理点 1** 的变异**不敏感** —— 失败代的名字由**清理点 2** 撤销，不依赖入口整批摘除。两条变异互补覆盖两个清理点 ⇒ 分开记录，⛔ 不用单一变异冒充全覆盖。
- 两处变异均**还原复绿**（`git diff --stat src/core/module_factory.cc` 为空 + `grep -c "MUT-"` = 0）。

## 4. `ADR-X.24` 判据的闭合边界（**以 ADR 正文为准**，本表只是索引）

| V24 | 现状 | 说明 |
|---|---|---|
| V24-1 / V24-2a / V24-4 | ◐ ② 论证级 | ADR §Status Update 已分级登记（非本轮工作） |
| V24-2b | ✅ 闭合（2026-12-14 夹具） | `B7 T3` 形状夹具（root 壳内两兄弟壳 + `group:dups` 引用） |
| V24-3 ② | ✅ 闭合 | 三种生产形态 `ComputeCluster` / `TpcCluster` / `CepMeshInterconnect` 各一例（`V24-3d` / `V24-3f` / `V24-3g`） |
| V24-3 ① | ✅ 闭合（本轮） | 失败点 = **Step 4.5** + 随后**装配 2**（`V24-3e`）；判据原文为「Step 4.5 / 7a / 9 **之一**」 |
| V24-5 | ◐ ASan 未实跑 | 由 D3 承接；ADR 已登记 |
| V24-8 ⑤ | ◐ **代理仅剩 1 处** | `set_config` 早触发面**已用真实类** `PcieEndpointIP`（`V24-8c`，含「禁创建后注入 ⇒ 必红」的变异证据）；仅 `DGpuBoard` 多卡并存仍用公开类 `DGpuSoc` 代理（`V24-8b`）—— 因其 `soc_` 私有且无 accessor，暴露它属公开 API 变更。⇒ **是否接受该代理 = architect/user 裁决项**（⛔ builder 不单方面改 `ADR-X.24` 的 V24-8 判据文本） |
| V24-9 / V24-10 | ✅ | 见验收报告 |

## 5. 未闭合项与承接人

| # | 项 | 承接 | 说明 |
|---|---|---|---|
| G-2 | change AC 相对 V24 判据的**弱化映射** | （已登记，不改字面） | `V24-2b→AC-3` 缺「同一 `ROOT`」；`V24-3→AC-4` 缺失败步骤与复合壳形态 ⇒ ⛔ **不得以 AC pass 反推 V24 闭合**（`ADR-X.24` `:12`） |
| G-4 | `ADR-X.22` / `ADR-X.24` **转 Accepted** | **user** | 剩余门槛见 `ADR-X.24` §Status Update 2026-12-14「⛔ 不转 Accepted 的剩余门槛」 |
| S1 | 二次装配失败路径两视图不自洽（D2 清理点 1 的**已知代价**，文本未被违背） | **user** | 两个口径：① 显式化边界（= 决策文本补充 ⇒ 须 critic arch 档复审）② 改机制（= D2 清理点 1 变更 ⇒ 另立 change）。详见 `ADR-X.24` §Status Update「G-5 收口」 |
| S4 / S8 | `addGroupMember` 跨 owner 误清（latent）· 组名覆盖无诊断面 | backlog | architect 已裁决**维持 backlog**、均不升为 D2/D4 修订 |
| — | `V24-8` ⑤ 的代理是否接受 | **architect / user** | 见 §4 该行 |

## 6. 复跑命令

```bash
# 判别用例（须从仓库根运行）
./build/bin/cpptlm_tests "[assembly-scope]"

# 构建（新增测试文件须先重 configure：test/ 用 file(GLOB) 无 CONFIGURE_DEPENDS）
cmake -S . -B build && cmake --build build -j2
```

## 7. ⛔ 本包明确不宣称的事

- ⛔ **不宣称 V24 判据全部闭合**（V24-1/2a/4 的 ② 为论证级、V24-5 的 ASan 未实跑、V24-8 ⑤ 为代理）。
- ⛔ **不宣称 R7 完全闭合** —— `ADR-X.22` 的 R7 仍为**部分闭合**（「跨壳错连」面未关闭且未证实）。
- ⛔ **不宣称装载即生产就绪** —— S1 的可达差异（失败路径下 `getAllInstances()` 与登记视图不同源）仍在，未裁决。
