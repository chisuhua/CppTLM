# cpptlm-tlm-unit-subtopology — P2.5 架构自检记录（**非独立审稿**）

> ⚠️ **性质声明**：本文件**不是 critic 审稿结论**。critic 与 context-builder 两个 subagent
> 在本次会话中均返回 **Model unavailable**（`opencode/minimax-m4` /
> `commandcode/reflection/beam-contributor:free`），按纪律「一次失败即降级、**不换模型重试**」，
> 改跑内置自检清单。**critic 预算仍为 0/2 已用**，待审查者恢复后应补正式审稿。

| 项 | 值 |
|---|---|
| change | `cpptlm-tlm-unit-subtopology` |
| worktree | `/workspace/project/CppTLM/.rddf/wt/cpptlm-tlm-unit-subtopology` |
| branch | `openspec/cpptlm-tlm-unit-subtopology`（基点 `0044af64` = `main` = `origin/main`，**零分叉**） |
| 变更面 | 4 改（`module_factory.cc` / `module_factory_validate.cc` / `packet_pool.hh` / `AGENTS.md`）+ 4 新（端口头 / 判据测试 / change 工件 / plan）；**+445 / −40** |
| review_profile | `build, plan` |
| 自检日期 | 2026-12-05 |

---

## 1. 原拟交给 critic 的三问 → 自检结论

### Q1 — `classify_endpoint` 的三点可见集是否会把非 TlmUnit 误路由 / 把 TlmUnit 漏进既有路径？

**结论：未见误路由。** 取证：

| 调用点 | 位置 | 判据来源 | 结论 |
|---|---|---|---|
| Step 5（类型探测） | `module_factory.cc:694` | `classify_endpoint(..., report=false)` | ① `report=false` ⇒ **纯探测，不打印** ⇒ 既有 exposed 拼写错误的**报错存在性不变**（仍由 Step 7c 打印，AC-6b）；② `kind < 0 ⇒ endpoint_is_tlm_packet=false` ⇒ 非 TlmUnit 的 exposed 拼写错误**不参与 latency 判定** ⇒ 零行为差异 |
| Step 6（接线） | `module_factory.cc:851/868/898…` | `dynamic_cast<TlmUnit*>` 为唯一前置门 | 非 TlmUnit 走**原分支逐字不变**（`is_tlm_unit_spec` 直通仅在「模块部分确实是 TlmUnit 实例」时生效） |
| Step 7c（exposed 分流） | `module_factory.cc:1639/1645` | 默认 `report=true` | 既有 exposed 硬错误 ①~⑤ 的文本与时机**不变**；TlmUnit 分流**先于**硬错误 ④/⑤ |

### Q2 — 「非 TlmUnit 端点零回归」的三处共享面是否真的零影响？

| 共享面 | 风险 | 取证 | 判定 |
|---|---|---|---|
| Step 6 端点展开新增 `is_tlm_unit_spec` 直通 | 非 TlmUnit dotted spec 的解析面被改 | 直通条件 = `dynamic_cast<TlmUnit*>(module_instances[模块名])` 非空 ⇒ **仅 TlmUnit 实例命中** | 零影响 |
| `bool connection_failed` 声明位置从 Step 7b 前移到 Step 5 之前 | 若中间有 `if (connection_failed) return false`，前移会**提前中止**装配 | `grep -n connection_failed`：声明 1 处 + **写入 14 处** + **读取仅 1 处**（`return !connection_failed`，第 2001 行）⇒ **无任何提前 return** | 零影响 |
| `PacketPool` 新增 `~PacketPool()` | ① 静态析构顺序 ② 影响所有用包测试的退出行为 | 全仓唯一在析构里触碰池者 = `src/rtl/hybrid_cache_wrapper.cc` 的 `HybridCacheWrapperImpl::~…`，它由 `HybridCacheWrapper::impl_`（`unique_ptr`）**堆持有**且该 TU 仅 `BUILD_RTL=ON` 编译 ⇒ **非静态期** | 风险不成立；**但新增了一条约束** ⇒ 已写入 `packet_pool.hh` 析构注释（⛔ 静态期对象不得在析构中调 `PacketPool::get()`） |

### Q3 — 环检测与层数上限的口径是否自洽、是否与 ADR-X.22 D7 一致？

**结论：口径自洽，但发现本 change 一处登记遗漏（已补）。**

- 层数上限轴 = `internal_path` 的**点数**（exposed 引用深度），与 `SimModule::MAX_DEPTH=8`（内联 `modules` 嵌套轴）**不同轴** ⇒ 已在 `design.md §5` 明写。
- per-layer 检测（每层 factory 各跑一次，经 `instantiate_ok_` 向上传播）与 D7「跨层环**显式声明为范围外**」一致。
- ❗**遗漏项**：ADR-X.22 D7 要求实施 change 在「机判拒绝」/「文档级并登记」之间**显式选择**，本 change 原**未登记该选择** ⇒ **已在 `design.md §6` 补为「文档级禁令 + 登记」**，并写明三条理由（机判需「装配完成」时点 + 端口枚举与 peer 访问能力，二者都是新 core API；D7 已把跨层环划出范围；过渡纪律禁用「嵌套壳 + 跨层回边」）。

---

## 2. 自检产出的返工（2 处，均已落地）

| # | 返工 | 落点 |
|---|---|---|
| 1 | `PacketPool` 补记静态析构顺序约束（⛔ 静态期对象不得在析构中触碰池） | `include/core/ext/packet_pool.hh` 析构注释 |
| 2 | 补 ADR-X.22 D7 要求的「跨层环执行层级」显式选择 | `openspec/changes/cpptlm-tlm-unit-subtopology/design.md §6` |

## 3. 另行发现（已修，与自检同批）

- **`send()` 校验失败路径不消费原包** ⇒ 与调用方 `release()` 双重释放 ⇒ 池计数错乱 + 析构时 double-delete ⇒ **ASan UAF**。契约统一为「`send()` 一经调用即消费原包（成功 / 校验失败 / 发送失败三条路径一致）」。

## 4. 待补（阻塞项，非本文件可自消）

- ⛔ **critic 正式审稿未做**（模型不可用）。审查者恢复后需对本 change 的 build 面补 1 轮 critic
  （预算 0/2），重点复核 Q1~Q3 三问的**独立性**结论 —— 自检是自审自证，发现力低于独立审稿。
