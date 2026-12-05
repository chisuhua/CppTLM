# ADR-X.22 审稿报告

- **产物**: `docs/adr/ADR-X.22-tlm-unit-assembly-surface-contract.md`
- **档位**: `arch`（oracle 审查域 = 其他审查）
- **审查者**: oracle（2 轮）→ critic（2 轮）
- **结论**: oracle 第 1 轮 REJECT → 第 2 轮 11/11 闭合但新引入 1 BLOCKER → 已修；critic 第 1 轮 REJECT（1 BLOCKER）→ 第 2 轮 **PASS / mergeable: yes / scope_exceeded: false**
- **预算**: oracle 1 + 1 复审（ADR 级）；critic 2（上限 2，已用尽）

> 本文件为**过程日志**（审稿轮次与 finding），⛔ 不进 ADR 正文（per `docs/adr/README.md` §7.1/§7.2 与仓级文档卫生纪律）。

---

## 一、oracle 第 1 轮（REJECT）

| # | Finding | 严重度 | 处置 |
|:--:|---|---|---|
| R1 | D5 归属不可实施：`ModuleFactory` 无宿主指针 ⇒「内层 factory 建 parent 链」无落点 | BLOCKER | 改「宿主经 `internal_factory`」+ 新增 `ModuleFactory::set_host()`；⛔ 不挂 `simulate_instantiate` |
| R2 | D1 依赖条件调用：无 `params` 且非 param-admitted ⇒ `set_config` 跳过 | BLOCKER | 注册时机改**构造期**；端口集依赖配置 ⇒ 必须 param-admitted |
| R3 | V22-7 现状不可满足；失败路径留 `ModuleGroup` 悬垂 | BLOCKER | 拆为 (i) 本 change 撤销 `registerInstance` + (ii) 全量归 B-4 |
| R4 | D4 三事混写：现状**无类型判定**（是引入非改序）；与 X.21 D2 不同轴；作用域未定 | BLOCKER | 订正事实、作用域仅 TlmUnit 端点、理据与 X.21 D2 解耦、登记行为翻转 |
| R5 | D2×D3 缺衔接：`isBound()` 无法区分绑定来源 | BLOCKER | 新增 D3b（绑定来源可判定 + 互斥） |
| R6 | D7 停在「(A) 的义务 + (B) 的实现能力」中间态 | BLOCKER | 显式选 (B) + 归属 + 过渡纪律 |
| R7 | `ModuleGroup` 跨层同名覆盖未登记；V22-18 引错冻结头组 | BLOCKER | 新增 B-7 + V22-20 改两组真实路径 |
| R8 | 钩子声明位置未定（`SimModule` vs `TlmUnit` 差一个量级） | BLOCKER | 声明在 `TlmUnit` + Step 9 `dynamic_cast` |
| R9 | 新生产类型名若含 `poc` 会打红现绿断言 | BLOCKER | D6 命名约束 + V22-17 |
| R10 | 前置依赖漏「X.21 D2 change 实施」 | BLOCKER | Metadata / D6 / Verification 三处一致标注前瞻 |
| R11 | 用户裁决「移除 `attach_*`」无承载 | BLOCKER | 新增 D8（退役时点 + 并存期） |

## 二、oracle 第 2 轮（只验闭合）= REJECT

- **R1~R11：全部闭合**（逐条独立核对代码与文件）。
- **新引入 BLOCKER（类别③ 自相矛盾）**：回滚路径仍写「唯一有行为变化的是 D4」，与 D5（parent 链影响既有 JSON 装配的 `unitName()` / 层次 `reset()`）矛盾；且 D5 无零回归判据。
- **处置**：回滚拆 U1~U4（含 U3 = `set_host` + parent 链）；新增 V22-23（既有装配 reset/tick 一致性 + 变异「去 `set_host` ⇒ 必红」）；V22-18/V22-21 补「既有配置零新增报错」。
- **NITS 已修**：选项 E 的 override 行号（`pcie_endpoint_ip.cc:161` / `apu_soc.cc:51`）；V22-20 改**真实路径**并订正签名锁源归因（`include/core/sim_module.hh:104-107`，非 X.20 D4）；标注现有 IC5 载体 2 条路径磁盘不存在 ⇒ 恒真假绿、⛔ 不得引用。

## 三、critic 第 1 轮（REJECT，mergeable: no）

| # | Finding | 严重度 | 处置 |
|:--:|---|---|---|
| C1 | D3b「⛔ 禁止直指孙层 leaf」与 `ADR-X.21:81` D7「宿主**允许**再暴露孙层」冲突，且未走登记通道（讹 ①+③） | BLOCKER | 采 critic 方案②：撤总禁令，只裁「同一端口 ⛔ 不得既内接又外露」，层数归 X.21 D2；行为面入 U4 + V22-14 |
| SF-1 | D7 正文要求「配置层禁令 + 文档登记」，V22-19 写「或」⇒ 执行层级未定死；出向图模型未定义（代码边？） | SHOULD_FIX | 过渡纪律改显式**文档级禁令**（实施 change 须显式选择机判/文档级）+ 新增「图模型口径」条 |
| SF-2 | 未触发 `ADR-X.18` E-1（用户自写 JSON ⇒ 深度守卫 SHALL 独立立项重议） | SHOULD_FIX | D7 归属行并置登记 E-1 |
| SF-3 | D3 L1 fallback 未声明作用域（可能翻转 F-2 对非 TlmUnit 的行为） | SHOULD_FIX | L1 行限定「仅端点类型判定为 TlmUnit 时启用」+ V22-12 负例 |
| SF-4 | V22-11 未带「既有配置零新增报错」 | SHOULD_FIX | 已补（同批取证） |
| NIT-1 | F-20 无判据引用 | NIT | 删行 |
| NIT-2 | 选项表缺 H 行（疑删列残留） | NIT | 合并行改为 `G/H` 标签 |
| NIT-3 | parent 链后 `reset()` 可能双遍历（`children_` 与 `internal_factory`） | NIT | V22-15 加「不双复位（两路径幂等）」 |

## 四、critic 第 2 轮（只验闭合）= PASS

- **BLOCKER 闭合**：全文 grep「禁止直指孙层」零命中；`ADR-X.21:81` 原文未动；X.22 两处「孙层」均为「归 X.21 D2 / 不受本 ADR 禁止」；新裁定属 X.21 D7 未覆盖的组合面增量，不构成收窄 ⇒ 方案② 成立。
- **新引入 BLOCKER**：无（四类判据逐条过）。
- **判定**: `PASS` · `mergeable: yes` · `scope_exceeded: false`。

## 五、取证面与遗留

- critic 未实跑 `./test.sh`（只读审查），R4 的「既有 exposed 配置大概率仍绿」属**静态判定** ⇒ 实施 change 必须以 `configs/dgpu_board_v1.json`、`cep_ssp_e2e`、`test_simmodule_exposed_port_wiring.cc` 全量回归收口。
- 审查者报告其 `shell` 权限被拒一次（无法跑 `git diff`）；本侧已补证：`git status --porcelain docs/adr/ADR-X.21*` = `M `（staged），`git diff --cached` 内容为 2026-12-04 的 `## Status Update`（7 行），**本轮零改动**。
- **实施前必补测**：V22-1/2/3/12 在 X.21 D2 change 落地前不可执行（前瞻判据）。
