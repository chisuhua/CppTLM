# ADR-X.22 · V22 判据逐条证据审计

> **角色**：architect（判据回填前的证据盘点，只读+取证；不改实现 / 不改 main spec / 不改 improvement）
> **日期**：2026-12-10
> **目的**：`ADR-X.22` 转 Accepted 的前置 = 「json-assembly 归档 ∧ V22 判据全勾」。归档 change 的验收报告 §1 的 AC 编号与 proposal/improvement **不一致**（其 AC-6/7 被重排）⇒ 回填**不能照搬验收报告 AC 号**，须按 **V22 主题**逐条对证据。本审计给出每条 V22 的**证据来源与状态**，为诚实回填与 `Accepted` 判定铺路（⛔ 不伪造勾选）。
>
> **证据等级**：✅ 直接测试（有对应 `TEST_CASE`）/ ◐ 读码证据（结构性，无专测）/ ◑ 间接覆盖（由其他判据机制等价覆盖，需确认）/ ⏳ 待 main spec MODIFIED / ⊘ 缺口（需补测试或补实现）。

---

## 1. 结论摘要

| 状态 | 数量 | 判据 |
|---|---|---|
| ✅ 直接测试（可勾，含补充确认项） | 14 | V22-2 · 3 · 4 · 5 · 6 · 9 · 11 · 12 · 13 · 15 · 16 · 17 · 20 · 22 |
| ✅ 已回填（前置 change） | 2 | V22-19（per-layer）· V22-19b（方向） |
| ⏳ 待 main spec MODIFIED（测试已绿） | 2 | V22-18 · 21（正文全称 SHALL 未改 ⇒ 待 `:181`/`:160` MODIFIED 后勾） |
| ◐ 读码证据（无专测，可接受） | 2 | V22-1（部分）· 8 |
| ◑ 间接 / 回归覆盖 | 2 | V22-10（由 V22-14 bind-source 正/反向冲突等价）· 23（既有配置回归；变异 ◐） |
| ⊘ 需补测试 / 确认 | 2 | V22-7（重跑用例）· V22-14 正向（正向冲突专测） |
| **合计** | **24** | V22-1~23（23）+ V22-19b（1） |

> 互斥计数：14 + 2 + 2 + 2 + 2 + 2 = 24。

> ⚠️ **非「归档 change 验收造假」**：14/14 AC 是针对**重排后的 AC 列表**判的；本审计按其**主题**映射到 23 条 V22 后，暴露 3 条「无直接测试证据 / 证据形式较弱」。这是「AC 粒度（14）≠ 判据粒度（23）」的正常差，但回填须按判据粒度落证。

---

## 2. 逐条表

| V22 | 主题 | 证据来源 | 状态 |
|---|---|---|---|
| **V22-1** | D1 端口类型级声明 + `mirrorExisting*`；⛔ 无 JSON 端口键；⛔ 无 `add{Up,Down}streamPort` | `TlmUnitPacketShell` 构造期 `mirrorExisting*`（读码）；`param_admission` 白名单；`[port-decl]` | ◐ **限定说明**：`add{Up,Down}streamPort` 仍在 **Step 6 通用路径**（`module_factory.cc:985/987/1006`），⛔ 不属 TlmUnit D1 面 ⇒ V22-1 的 ⛔ 限定于「TlmUnit 端口声明面」 |
| **V22-2** | D1 有/无 `params` 注册结果相同（变异） | `AC-1: 有 params / 无 params 的端口注册结果相同` `[port-decl]` | ✅ |
| **V22-3** | D1 标签非空非纯数字；纯数字硬错误 | `AC-2: 纯数字端口标签 ⇒ 硬错误` `[port-decl]` | ✅ |
| **V22-4** | D2 `on_assembled()` 每层扮演一次（非 TlmUnit 不调） | `AC-3: on_assembled 对顶层 TlmUnit 恰好一次…` + `嵌套壳每层各一次` `[hook]` | ✅ |
| **V22-5** | D2 幂等（变异去守卫必红） | `AC-3: on_assembled 幂等（守卫内首次执行只 1 次）` `[hook]` | ✅ |
| **V22-6** | D2 钩子失败 ⇒ false + stderr（变异去 catch 必红） | `AC-4: 钩子失败 ⇒ instantiateAll false + stderr 含壳名（不崩）` `[hook]` | ✅ |
| **V22-7** | D2/B-4 失败撤销本层 `registerInstance`（`eraseInstance`）；**重跑合法配置仍成功** | 实现：`ModuleGroup::eraseInstance` 存在；测试：**无「失败后重跑成功」专测** | ⊘ **需补测试**（或读码标注） |
| **V22-8** | D2 JSON 接线不依赖 `init()` | 读码：Step 6/7c（`module_factory.cc:980-1360`）**段内无 `init()` 调用** | ◐ 读码成立（无专测，可接受） |
| **V22-9** | D3 L1~L4 分工；父 inline 引用父自身硬错误 | `D3(b): 父 inline connections 引用父自身 ⇒ 硬错误` `[layering]`（分工结构性读码） | ✅（分工 ◐） |
| **V22-10** | D3 同一 link 同时走 L3 与 L2+外层 ⇒ 硬错误（变异去校验必红） | **无专属 same-link 用例/专门守卫**；等价机制 = V22-14 bind-source 正/反向冲突（同一端口被壳钩子与外层双重绑定） | ◑ **等价覆盖，需确认** |
| **V22-11** | D3 exposed label 全局唯一 + 同模块内不同名；违例硬错误 | `D3: exposed label 与自身端口同名 ⇒ 硬错误` + `跨顶层重复 ⇒ 硬错误` `[layering]` | ✅ |
| **V22-12** | D4 判定顺序 类型→自身→exposed 仅 TlmUnit（变异；负例） | `AC-6: D4 判定顺序 —— TlmUnit 自身端口优先于 exposed` `[classification]` | ✅（负例「非 TlmUnit 零变化」需确认是否在同用例内） |
| **V22-13** | D4 行为翻转清单；5 份 exposed 配置回归 | 既有配置 10/10 rc=0（验收报告 §2，含 5 exposed 配置）；翻转清单在 design.md 登记 | ✅（清单 ◐） |
| **V22-14** | D3b 壳绑定集 ∩ exposed 可达集 = ∅；来源可判定；**正向/反向均硬错误**；负例 | `D3(a): 反向冲突（外层 exposed 先绑 → 壳钩子重绑）⇒ 硬错误 + 来源可判定` + `无外层接线时壳钩子内接成功（零误伤）` `[bind-source]` | ✅ 反向+负例；**⊘ 正向冲突无专属用例**（需补或确认） |
| **V22-15** | D5 `unitName()` 父链；`reset()` 递归不双复位；`add_child` 幂等 | `D5: parent 链 + unitName + reset 不双复位 + 壳 tick 驱动 leaf` + `层次 reset 覆盖 plain SimObject leaf` + `D5: add_child 幂等` `[parent]` | ✅ |
| **V22-16** | D5 壳 `tick()` 驱动内层 leaf | `D5: … + 壳 tick 驱动 leaf` `[parent]` | ✅ |
| **V22-17** | D6 PoC 零注册；新类型名无 `poc` 子串；`--list-types` **双二进制**分别取证 | `AC-14: 生产壳示例可装配 + 类型已注册` + `getRegisteredTypes()` 断言 `[ac14]`；`cpptlm_sim --list-types` 取证 | ✅（双二进制 `cpptlm_tests` 侧用进程内断言） |
| **V22-18** | B-3 leaf adapter 缺失 ⇒ 硬错误（变异）+ 既有配置零新增报错 | `B-3: TlmUnit 壳内 leaf 缺 adapter ⇒ 硬错误` + `顶层 ChStream 缺 adapter ⇒ 非硬错误` `[adapter]` | ⏳ **待 main spec `:160`/`:181` MODIFIED**（见 ADR 2026-12-10 SU） |
| **V22-19** | D7 per-layer 环检测 | 前置 `cpptlm-tlm-unit-subtopology` AC-10 | ✅ 已 [x] |
| **V22-19b** | D7 方向子图 | 前置 `cpptlm-tlm-unit-directional-cycle-detection` 15/15 AC | ✅ 已 [x] |
| **V22-20** | 冻结面**真实 5 路径**零 diff + `simulate_instantiate` 签名不变 | `AC-12` `static_assert`；`git diff` 5 路径 0 行（本审计复跑确认 0） | ✅ |
| **V22-21** | B-7 跨层同名 ⇒ 硬错误（`group:` 命中）+ 既有配置零新增报错 | `B-7: group: 命中跨层同名实例 ⇒ 硬错误` + `歧义名未被 group: 引用 ⇒ 不报错` `[naming]` | ⏳ **待 main spec `:181` MODIFIED**（见 ADR 2026-12-10 SU） |
| **V22-22** | B-6 子类 inline modules + 自建装配 被拒 / 禁令可 grep | `B-6: 『自建装配 + 基类 inline modules』禁令可 grep` `[b6]` | ✅ |
| **V22-23** | D5 既有 JSON 装配 parent 链前后 reset/tick 一致（变异去 `set_host` 必红） | `[parent]` 用例 + 10/10 既有配置回归；**变异去 `set_host` 无专测**（手工验证） | ◑ 行为有回归；变异 ◐ |

---

## 3. 需分角色动作（回填 / Accepted 的前置）

### 3.1 交接 builder（补测试，严格化 V22 证据）
- **V22-7**：补一个用例「钩子失败 ⇒ `instantiateAll` false ⇒ 撤销本层 `registerInstance` ⇒ **重跑合法配置仍成功**」。
- **V22-14 正向**：补「正向冲突（壳钩子先绑 → 外层 7c 再引用同一端口）⇒ 硬错误」用例（当前仅有反向 + 负例）。
- **V22-10**（若要求专属证据）：补「同一 link 同时出现于 L3 与 L2+外层 ⇒ 硬错误」用例；否则由 V22-14 正向/反向等价覆盖（**需 architect 确认等价性**）。
- **V22-23 变异**：补「去 `set_host` ⇒ parent 链断言必红」的变异确认（或保留手工验证记录）。

### 3.2 交接 planner / contract owner（main spec 正文 MODIFIED）
见 §4。

---

## 4. planner 交接：main spec MODIFIED 精确文案

> ⚠️ `openspec/specs/**` 不在 architect 写集 ⇒ 须由 planner/contract owner 新建 change 承载 delta spec `MODIFIED`，并**在 `.rddf/improvement-suggestions.md` 登记**（同 `ADR-X.22` 2026-12-07 SU 的 SF-1 体例；实测 suggestions 现无该登记行）。下列为**待采纳的精确文案**。

### 4.1 `tlm-unit-cross-layer-name-uniqueness`（`spec.md:179-186`）

**现状正文**（`:181`，全称 SHALL，与实现矛盾）：
> 同一装配内跨层同名实例 SHALL 为硬错误（`group:` 连接 SHALL NOT 跨壳错连）。

**MODIFIED 后正文**：
> 跨层同名实例**本身 SHALL NOT** 触发硬错误。当任一 `group:` 连接的 src/dst 解析结果命中**本次装配**收集的歧义名（同名实例出现于不同来源：本层 / 不同直属子树根）时，装配 SHALL 硬错误（`group:` 连接 SHALL NOT 跨壳错连）。未被 `group:` 引用的兄弟子树同名 SHALL NOT 仅因同名而报错（既有配置零新增报错）。⚠️ 本 requirement **不再断言实例名全局唯一**（标题沿用历史名）。

**保留/补充场景**：
- 现有场景「跨壳同名实例硬错误」（`group:` 命中）保留。
- **新增**场景「歧义名未被 `group:` 引用 ⇒ 不报错」（兄弟子树重名惯例·零回归）。

### 4.2 `tlm-unit-leaf-adapter-registration`（`spec.md:158-165`）

**现状正文**（`:160`）：
> `TlmUnit` leaf 类型未注册 `ChStreamAdapterFactory` 时，装配 SHALL 硬错误…

**MODIFIED 后正文**（把「leaf」写实为直接装配的本层）：
> 由 `TlmUnit` 实例的 `internal_factory` **直接装配的本层** `ChStreamModuleBase` 实例，其类型未注册 `ChStreamAdapterFactory` 时，装配 SHALL 硬错误（⛔ Release 下静默且仍返回 true）。⛔ SHALL NOT 递归要求整棵子树 adapter 完整；宿主为非 `TlmUnit` 的 factory（含嵌套非 `TlmUnit` 容器）维持既有行为（深层缺 adapter 由 `tlm-unit-assembly-production-types` 的「恰好一个 leaf」守卫兜底为硬错误）。

### 4.3 improvement AC-11 措辞同步（`.rddf/improvements/cpptlm-tlm-unit-json-assembly.md:113`）

> 建议**追加说明**（注日期 + 依据），⛔ 不原地改写归档历史：
> AC-11（2026-12-10 口径澄清）：leaf adapter 缺失 ⇒ 硬错误，作用是「**TlmUnit 壳内直接装配的本层 leaf**」（非递归子树）；跨层同名 ⇒ 硬错误，判定为「**`group:` 连接命中歧义名**」（点用点，非全局唯一）；两者均要求既有配置零新增报错。依据 = `ADR-X.22` 2026-12-10 SU + main spec MODIFIED。

---

## 5. 回填建议（顺序）

1. **先** main spec MODIFIED（§4.1/4.2）+ AC-11 同步（§4.3）—— planner/contract owner。
2. **并** builder 补 §3.1 的 V22-7 / V22-14 正向（严格化）。
3. **后** architect 按本审计逐条回填 V22-1~23（V22-18/21 于步骤 1 闭合后勾；V22-7/14 于步骤 2 后勾）。
4. **末** architect 判定 `ADR-X.22` → Accepted（门槛 = 全勾 + 三方一致）。

> ⚠️ **闭合前**：V22-18/21 的 checkbox ⛔ 不得勾（见 ADR 2026-12-10 SU「勾选状态」条）；归档门（main spec ↔ ADR ↔ 实现三方一致）不成立。

---

## 6. 复核命令（可复现）

```bash
./build/bin/cpptlm_tests "[json-assembly]" -r compact            # 26 cases 全绿
./build/bin/cpptlm_tests "[json-assembly][adapter]"              # V22-18 正/负例
./build/bin/cpptlm_tests "[json-assembly][naming]"               # V22-21 命中/未命中
./build/bin/cpptlm_tests "[json-assembly][layering]"             # V22-9/11
./build/bin/cpptlm_tests "[json-assembly][bind-source]"          # V22-14（仅反向+负例）
./build/bin/cpptlm_tests "[json-assembly][parent]"               # V22-15/16/23
grep -n "跨层同名\|TlmUnit. leaf 类型未注册" openspec/specs/tlm-unit-assembly-surface/spec.md   # :181 / :160（待 MODIFIED）
git diff --stat -- include/abi/cpptlm_emulator.h include/tlm/gpu/pcie_endpoint_tlm.h include/bundles/pcie_bundles_tlm.hh include/tlm/gpu/pcie_display_device.hh include/tlm/pcie/pcie_endpoint_ip.hh   # 5 路径 0 diff（V22-20）
```
