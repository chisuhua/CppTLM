# 架构面审稿报告 — cpptlm-tlm-unit-assembly-v22-closeout

> **review_profile**：`plan, build`（产物跨两档 —— `openspec/changes/*` 契约面 + `test/**`）。
> **审查者**：`critic` subagent（读码 + 只读核对；其 shell 被拒 ⇒ 其代码结论标「推断，未验证」，**已由 builder 逐条复核**）。
> **结论**：`APPROVE_WITH_CONDITIONS` · `mergeable: yes` · `scope_exceeded: false` · **BLOCKER = 0**。
> **轮次**：本 change 第 **1** / 2 轮（预算 2）⇒ 若需复审，仍有 1 轮。

---

## 1. 审稿输入

| 项 | 内容 |
|---|---|
| `changes_summary` | 7 个文件：delta spec（新增 27 行）、测试（+130 行）、design.md（新增）、交接包（新增）、AC-11 澄清块（+22 行）、suggestions 登记（1 行）、plan（新增） |
| `intent` | 闭合 `ADR-X.22 → Accepted` 的两类跨角色前置（main spec 正文 MODIFIED × 2 + V22-7/V22-14 正向补测），**零实现改动** |
| `focus` | ① 契约收窄是否引入「假契约」；② 新测试的判别力 / 恒真风险；③ 与既有 ADR / main spec 的一致性（`## MODIFIED` 整段替换是否丢场景） |

## 2. critic 的核对结论（已由 builder 复核）

| 契约面 | 结论 |
|---|---|
| delta `## MODIFIED` × 2 的格式与整段替换 | 与仓库惯例一致（对照 `2026-12-08-cpptlm-tlm-unit-directional-cycle-detection` 的 MODIFIED 体例）；**未丢场景**（`缺失 leaf adapter 硬错误` / `跨壳同名实例硬错误` 均保留原 WHEN/THEN + 变异子句） |
| main spec 被替换段 `:158-166` / `:179-186` | 场景 1:1 承接，无退化 ✓ |
| 与 `ADR-X.22` 2026-12-10 SU（V22-18 / V22-21） | delta 的正向界定 + `host_ == nullptr` 维持既有 + V22-21 四项操作口径（点用点 / 本装配歧义名 / `exclude` 前 / 未引用不报错）逐条一致 ✓ |
| 两条新用例的判别力 | **均非恒真**；`"TlmUnit Packet 端口已被绑定"` 在全文件**只出现于** `src/core/module_factory.cc:2020`（grep 唯一命中）⇒ 唯一钉住 `:2019` 的 `isBound()` 守卫，**不会**被 `:2012`「跨平面连接被拒」短路 ✓ |

## 3. SHOULD_FIX 处置（6 条 —— 全部已处置）

| # | critic 摘要 | builder 复核结论 | 处置 |
|:--:|---|---|---|
| **S1**（最高） | delta 的「同名实例集合 = 对象/叶实例名（模块实例名仅作 root、不作候选）」**与实现相反** | ✅ **证实**：`owner_of` 起自 `object_instances`（`src/core/module_factory.cc:816-847`），而该 map **同时持有 SimModule 实例**（`:458-459`）⇒ **模块实例名也是候选**；`collect` 亦把后代模块实例名按子树根登记 ⇒ 「模块名 ↔ 叶名」同名**会**被登记为歧义 | **已修**：delta 括注改为与实现同真（候选集 = 全部实例名含模块实例名；歧义 = 不同来源）；design.md 边界 ① 同步。**未改实现**（越权） |
| **S2**（高） | V22-10「等价覆盖」的论证只覆盖 TlmUnit Packet 平面；通用平面由 Step 6 的 **B-9 两端 `isBound()` 守卫**（`:1250-1262`）兜住，**未被 `[bind-source]` 覆盖** | ✅ **证实**（`processed_connections` 是 per-factory 局部集 `:1023` ⇒ 内层 L3 与外层 L2+外层的 key 不同、不会被去重 ⇒ 真正兜住的是「端口被二次绑定」这一后果） | **已修**：交接包 §1.2 按平面分写，并要求 architect 裁定「覆盖哪个平面」⇒ ⛔ 不得把未测平面一并勾掉 |
| **S3**（高） | 同一子树根下的同名兄弟**不算**歧义 ⇒ ADR B-7 / R7 危害链未完全闭合 | ✅ **证实**（`:833` 的 `if (it->second != root)`） | **已修**：交接包 §1.5 + design.md 边界 ① 显式登记 ⇒ architect 回填 V22-21 时按「**R7 部分闭合**」写，⛔ 不得写「完全闭合」 |
| **S4**（中） | 「`group:` 命中判定 SHALL 在 `exclude` 过滤前」是**无判别力载体**的规范性 SHALL | ✅ **证实**（现有 `[naming]` 用例均不带 `exclude`；`exclude` 仅在 `:1032` 被读取） | **登记为已知缺口**（交接包 §1.5）：⛔ AC-1 ① **明令**该短语必须留在正文 + AC-5 **钉死**用例计数（28 / 39）⇒ 补测试会改动已批准 AC ⇒ **本 change 不补**，交 architect / planner 裁决（两修法已列） |
| **S5**（中） | 「析构清名 ⇒ 事后断言恒真」的理由与实现不符 | ✅ **证实**：`instances = std::move(object_instances)` 在 `:2330`（**晚于**钩子失败的 return false `:2273`）⇒ 失败路径 `instances` 为空 ⇒ 析构**不清名** ⇒ 事后断言**同样有判别力** | **已修**：design.md §1.1 + 偏差 **B6**、测试注释、plan Step 4、交接包 §1.1 全部更正；**用例仍取存活期**（更早、更直接、不依赖析构行为），但不再据「事后恒真」论证。**测试结论不变**（M1 判红） |
| **S6**（中） | 同一 change 的 delta spec 存在**两份不一致副本**，主仓副本仍带 AC-1 ② 禁句 | ✅ **证实**（P0/P1 在主仓建的未跟踪副本 vs worktree 分支副本） | **已修**：主仓陈旧副本（`openspec/changes/<change>/` + `.rddf/plans/<change>.md`）已删除；权威副本在 worktree（禁句计数 = 0）⇒ 归档合并源唯一 |

## 4. NITS 处置

| # | 内容 | 处置 |
|:--:|---|---|
| N1 | `src/core/module_factory.cc:1331-1337` 的第二条 B-3 硬错误分支（adapter 创建失败）未被契约正文提及 | **已登记**（design.md 边界 ⑧）：该分支**实际不可达**（`ChStreamAdapterFactory::create` 仅对未注册类型返回 nullptr，`include/framework/chstream_adapter_factory.hh:50-53`）⇒ 无需进契约 |
| N2 | 两条新用例与错误文案耦合 | 记录（与本文件既有风格一致）；文案改动 ⇒ 用例红，属可接受的显式耦合 |
| N3 | delta 保留历史 requirement 名但正文不再断言全局唯一 | **接受**（已在 delta `:16` 用 ⚠️ 标注；改名会波及既有引用） |

## 5. critic 明确排除的做法（builder 同样排除）

| 备选 | 排除理由 |
|---|---|
| 为「候选集」去改实现 | 越权（本 change 零实现边界）⇒ 只能改契约文本去对齐实现 |
| 要求本 change 补 V22-10 独立用例 | 超出 change 声明范围（proposal Out Scope 明列）⇒ 正确处置是「把等价性论证按平面分写」 |
| 把 V22-7 存活期 harness 退回事后断言 | 存活期取样是**更强**的取样点且已实测判红 ⇒ 不构成返工理由 |
| 把「同一子树根同名兄弟不算歧义」判为 BLOCKER | delta 正文与实现**一致**（口径写实）⇒ 属危害链未闭合的登记问题，不是契约分叉 |

## 6. 复审触发条件（预算尚余 1 轮）

以下任一发生才需复审（只验闭合，不重审全文）：
① 主 spec 合并后 `openspec validate --specs --strict` 的 issue 集合与基线**不一致**（新增 issue）；
② architect 对 V22-10 的等价性裁定否决（⇒ 需另立 same-link 专测）；
③ 归档门的 verdict cache 判红（⇒ 回 builder 修实现/测试）。
