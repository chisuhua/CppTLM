# cpptlm-tlm-unit-json-assembly · Implementation Plan

> **For agentic workers:** 按 TDD 5 步执行；每 Task 的 5 步 = 失败测试 → 验证失败 → 最小实现 → 验证通过 → 延后 commit。
> 决策真源 = `ADR-X.22`（D1~D8 / V22-1~23）；契约 = `openspec/changes/cpptlm-tlm-unit-json-assembly/specs/tlm-unit-assembly-surface/spec.md`（11 requirement）。
> 回滚单元 U1~U4 见 `design.md §3`；⛔ 不得大爆炸单 commit。

**Goal:** 落地 TlmUnit 壳的 JSON 装配面契约（类型级端口 / `on_assembled()` / 连接分层 / 端点判定顺序 / 绑定来源可判定 / parent 链 / 生产壳），使 `ADR-X.22` 的 V22 判据可执行。

**Tech Stack:** C++23 · Catch2 v3 · 构建 `build/`（+ `build-on/` 供 AC-10 双二进制取证）

---

### Task 1: D1 端口声明（AC-1 / AC-2）

> ⚠️ **读码结论（2026-12-09）**：纯数字标签硬错误**已实现**（PPR-03 —— `classify_endpoint` 的
> TlmUnit 分支 `if (is_all_digits(port_name)) return -1;`）⇒ 只需判据测试；
> `param_admission` 白名单机制**已存在**（`include/core/param_admission.hh`：
> `param_admission_table()` 白名单 + `is_param_admitted()` 判定 + `register_param_admitted()`
> —— 后者自述「**生产代码不应调用**；仅测试夹具与迁移期新类型使用」）。

**Files:** `include/core/tlm_unit.hh`（构造期注册契约注释）、`test/test_tlm_unit_json_assembly.cc`（判据）

- [x] Step 1 失败测试：同一 TlmUnit 派生类在「有 `params`（已准入）」与「无 `params`（未准入）」两份拓扑下端口注册结果相同（夹具用 `register_param_admitted` 临时准入）；纯数字标签 ⇒ 硬错误（变异：还原「解释为 ChStream 端口索引」⇒ 必红）。
- [x] Step 2 验证失败（判据不存在 ⇒ 先见红）。
- [x] Step 3 最小实现：构造期注册契约注释落 `include/core/tlm_unit.hh`；生产类型的白名单条目在 Task 11 随生产壳一并落 `param_admission_table()`（⛔ 生产代码不调 `register_param_admitted`）。
- [x] Step 4 通过。
- [x] Step 5 延后 commit（按 U1/U2/U3/U4 分组）。

### Task 2: U2 `on_assembled()` per-level + 幂等（AC-3）

**Files:** `include/core/tlm_unit.hh`（`virtual void on_assembled()`）、`src/core/module_factory.cc`（Step 9 per-layer 调用）、测试

- [x] Step 1 失败测试：嵌套壳 + 计数器 ⇒ 每层顶层 TlmUnit 恰好一次；非 TlmUnit 不调用；调 2 次 pair/isBound/计数不变（变异：去幂等守卫 ⇒ 必红）。
- [x] Step 2 验证失败。
- [x] Step 3 实现 `on_assembled()` + Step 9 过滤 `dynamic_cast<TlmUnit*>` 每层各一次 + 幂等守卫。
- [x] Step 4 通过。
- [x] Step 5 延后 commit（U2）。

### Task 3: U2 钩子失败通道（AC-4）

**Files:** `src/core/module_factory.cc`（Step 9 `try/catch`）、`ModuleGroup::eraseInstance` 调用、测试

- [x] Step 1 失败测试：`on_assembled()` 抛异常 ⇒ `instantiateAll` false + stderr 含壳名/组件名 + 不崩 + 撤销 `registerInstance` + 重跑合法配置仍成功（变异：去 catch ⇒ 必红）；JSON 接线不依赖 `init()`。
- [x] Step 2 验证失败。
- [x] Step 3 实现 catch→false + stderr + `eraseInstance`。
- [x] Step 4 通过。
- [x] Step 5 延后 commit（U2）。

### Task 4: U1 D4 端点判定顺序 + D3 L1 fallback（AC-6 / AC-7）

> ⚠️ **读码结论（2026-12-09）**：D4 判定顺序（①类型 → ②自身 PortManager 标签 → ③exposed 路径 → ④硬错误）
> 与 Step 6 的 L1 fallback **已由 C2 / B-9 实现**（`module_factory.cc` 的 `classify_endpoint` +
> Step 6 L1 分支）⇒ 本 Task **只补测试 + 行为翻转登记**，⛔ 不重复实现。

**Files:** `test/test_tlm_unit_json_assembly.cc`（新增判据）；`src/core/module_factory.cc`（仅在测试暴露缺口时改）

- [x] Step 1 失败测试：顺序 = 类型→自身→exposed 且仅 TlmUnit（变异：恢复旧顺序 ⇒ 必红）；非 TlmUnit 端点引用自身标签仍 WARN 静默丢弃（Step 6 fallback 不启用）；「声明过 exposed + 连接引用自己的 PortManager 标签」的行为翻转逐条登记 + 全量回归既有 exposed 配置。
- [x] Step 2 验证失败（当前无该判据 ⇒ 先见测试红）。
- [x] Step 3 实现（若测试暴露缺口才改 `classify_endpoint`；否则仅补登记文档）。
- [x] Step 4 通过。
- [x] Step 5 延后 commit（U1）。

### Task 5: U1 D3 连接分层守卫（AC-6）

> ⚠️ **读码结论（2026-12-09）**：D3(c) exposed label 唯一性**已实现**（commit `ca2cde29`）；
> D3(a)「同 link L3 + L2/外层双写」的**正向**已被 Step 7c 既有 `isBound()` 守卫覆盖
> （`module_factory.cc:2011`，硬错误）⇒ 本 Task 只剩 **D3(b) 父 inline 引用父自身** 需新增实现
> （依赖 U3 的 `set_host` ⇒ 必须排在 Task 6 之后），并把 D3(a) 的**消息**升级为带来源。

**Files:** `src/core/module_factory.cc`（内层 factory 的父自身引用守卫 + Step 7c 消息带来源）、测试

- [x] Step 1 失败测试：父 inline `connections` 的端点模块名 == 宿主名 ⇒ 硬错误（变异：去校验 ⇒ 静默丢弃 ⇒ 必红）；同 link L3 + L2/外层双写 ⇒ 硬错误且**消息含绑定来源**（区分「壳自接」vs「外层双写」）。
- [x] Step 2 验证失败。
- [x] Step 3 实现 D3(b) 守卫（内层 factory，`host_ != nullptr` 时判定，**判定点 = 原始端点串**；见 design §2.3b.1 的端点展开语义陷阱）。⏳ D3(a) 的**消息增强**（带绑定来源）依赖 Task 9 的 binder tag ⇒ 拆到 Task 9 一并落地。
- [x] Step 4 通过（D3(b) 已绿；D3(a) 消息随 Task 9 验收）。
- [x] Step 5 延后 commit（U1 —— D3(b) 已单独提交；D3(a) 消息随 Task 9 的 U4c 提交）。

### Task 6: U3 `set_host` + parent 链（AC-9）

**Files:** `include/core/module_factory.hh` / `src/core/module_factory.cc`（`set_host` + Step 4.6 建链）、`include/core/sim_module.hh`（构造后设置）、`include/core/sim_object.hh`（`add_child` 幂等）、测试

- [x] Step 1 失败测试：`unitName()` 含父链全路径；`reset()` 递归覆盖 leaf 不双复位（`children_` 与 `internal_factory` 两路径幂等）；重复装配不重复 `add_child`；壳 tick 驱动 leaf；既有 JSON 装配 parent 链前后行为一致（变异：去 `set_host` ⇒ 必红）。
- [x] Step 2 验证失败。
- [x] Step 3 实现 `set_host` + `add_child` 幂等 + Step 4.6 建链。
- [x] Step 4 通过（待 V22-23 既有配置零回归取证）。
- [x] Step 5 延后 commit（U3，须先过 V22-23）。

### Task 7: U4a B-3 TlmUnit 壳内 leaf adapter 硬错误（AC-11）

> ⚠️ **作用域收敛（实测）**：首版对**所有** ChStream 模块硬错误 ⇒ 打断既有 CEP 用例
> `CC-05 ②`（其夹具 `TestProtocolEngine` 是**顶层** ChStream 模块且无 adapter）
> ⇒ `[cep]` 由 6 个已知环境例外涨到 7 个失败。
> ⇒ 按 ADR **F-10 / R9 的真实危害面**（「**壳无链路**」）收窄 = **宿主是 TlmUnit 壳的 factory**
> ⇒ 即「TlmUnit 壳内的 leaf」；顶层 ChStream 模块缺 adapter 维持既有 `DPRINTF+continue`。

**Files:** `src/core/module_factory.cc`（Step 7a 两处 `DPRINTF+continue` → 条件硬错误）、测试

- [x] Step 1 失败测试：**TlmUnit 壳内** leaf 未注册 `ChStreamAdapterFactory` ⇒ 硬错误（变异：还原 `DPRINTF+continue` ⇒ 必红）；**负例**：同类型置**顶层** ⇒ 非硬错误（作用域收窄·零回归）；既有配置零新增报错。
- [x] Step 2 验证失败。
- [x] Step 3 实现（条件：`host_ != nullptr && dynamic_cast<TlmUnit*>(host_) != nullptr` ⇒ `fail_hard` + `return false`；否则维持既有行为）。
- [x] Step 4 通过（待全量回归对账：失败数须回到 6 个已知环境例外）。
- [x] Step 5 延后 commit（U4a）。

### Task 8: U4b B-7 跨层同名 ⇒ `group:` 跨壳错连硬错误（AC-11）

> ⚠️ **作用域收敛（实测）**：首版「树上任何重名即硬错误」⇒ **打断 73 个既有用例**
> （GPU 集群层级里每个兄弟集群下各有一份 `cu0` / `compute0` ⇒ 重名是本仓既有惯例）。
> ⇒ 收敛为 **点用点判定**：Step 5.5 只**登记歧义名**（按层收集后代名，不用全局注册表），
> Step 6 的 **`group:` 解析处**命中歧义名才硬错误（ADR 危害链 = 「同名 ⇒ `group:` 跨壳错连」）。

**Files:** `src/core/module_factory.cc`（Step 5.5 歧义登记 + Step 6 `group:` 用点拦截）、测试

- [x] Step 1 失败测试：两个壳内同名 leaf + `group:` 引用该名 ⇒ 硬错误（变异：去用点拦截 ⇒ 跨壳错连 ⇒ 必红）；**负例**：歧义名**未被** `group:` 引用 ⇒ 不报错（兄弟子树重名惯例·零回归）；既有配置零新增报错。
- [x] Step 2 验证失败。
- [x] Step 3 实现（`ambiguous_names` 登记 + `group:` 解析处 `fail_hard`）。
- [x] Step 4 通过（待全量回归对账：失败数须回到 6 个已知环境例外）。
- [x] Step 5 延后 commit（U4b）。

### Task 9: U4c D3b binder tag + 绑定来源判定（AC-8）

> ⚠️ **读码结论（2026-12-09）**：D3b 的**正向**（壳钩子先绑 → 外层 7c 再引用）**已被 Step 7c 既有
> `isBound()` 守卫覆盖**（`module_factory.cc:2011`）⇒ 缺的不是「再判一次」，而是
> ① **来源不可判定**（⛔ `isBound()` 单布尔不区分「壳自接」vs「外层双写」）与
> ② **反向缺口**（顶层壳钩子在 Step 9 ⇒ 晚于本层 7c ⇒ 钩子重绑是**静默覆盖**，无守卫）。
> 机制前提见 `design.md §2.1.1`（对象同一性 + 时序）与 §2.1.2（作用域化 bind guard）。

**Files:** `include/core/simple_port.hh`（binder source tag + `boundPeer()` + 作用域化 guard 开关）、`src/core/module_factory.cc`（打标 + 消息带来源 + 钩子期 guard）、测试

- [x] Step 1 失败测试：**反向**——外层 7c 先绑 → 壳钩子随后重绑 ⇒ 硬错误（变异：去 guard ⇒ 静默覆盖 ⇒ 必红）；**正向**——壳钩子先绑 → 外层 7c 引用 ⇒ 硬错误**且消息含绑定来源**（可区分「壳自接」/「外层双写」；变异：消息不带来源 ⇒ 必红）；同一 link 双写 vs 同一端口异 peer 的消息可区分；孙层再暴露不受禁止；既有配置零新增报错。
- [x] Step 2 验证失败。
- [x] Step 3 实现：`SimplePort` 加 `BindSource` 枚举 + `bind_source_` + `boundPeer()`；`PortPair` ctor 加**带默认值**第三参（既有 12 处构造点零改动）；各建 pair 点按层打标；钩子调用前后开/关作用域化 guard（guard 开启时 `PortPair` ctor 遇已绑定端 ⇒ 抛 `std::runtime_error` ⇒ 被 Step 9 catch ⇒ `instantiateAll` 返回 false + stderr 含壳名/组件名）；Step 6 / Step 7c 既有守卫**消息增强**（硬错误语义与判定范围不变 ⇒ 零回归）。
- [x] Step 4 通过。
- [x] Step 5 延后 commit（U4c）。⚠️ 顺带闭合 objective row 7（Step 7b 同型缺口）—— 关闭动作走 planner/architect。

### Task 10: B-6 inline modules 互斥 + V22-20 冻结面（AC-12）

> ⚠️ **读码结论（2026-12-09）**：`simulate_instantiate` 基类签名 = `virtual void simulate_instantiate(const json&)`
> （`include/core/sim_module.hh:115`），**≥9 个派生类 override**（`pcie_endpoint_ip.hh:110`（属 IC5 冻结头）
> + `apu_soc` / `cache_cluster` / `compute_cluster` / `gpc_cluster` / `gpu_cluster` / `gpu_noc_cluster` /
> `gpu_internal_fabric` / `cep_mesh_interconnect`）⇒ 改基类签名为 `bool` ⇒ **全部 override 失配 ⇒ 编译必红**
> （V22-20 的「变异 ⇒ 编译必红」是**结构性**的，不靠人工保证）。
> ⚠️ IC5 旧载体（`test_cep_engine_and_numbering_contract.cc:229-231`）里的 2 条路径磁盘不存在 ⇒ 恒真假绿 ⇒ **⛔ 不得引用为证据**。

**Files:** `include/core/tlm_unit.hh`（B-6 可 grep 文档禁令）、`test/test_tlm_unit_json_assembly.cc`（冻结面取证）

- [x] Step 1 失败测试：① B-6 —— inline `modules` + 自建装配二次 `instantiateAll` ⇒ 被拒**或**文档禁令可 grep（判据 = `grep` 命中固定标记串）；② V22-20 —— **真实 5 路径**（`include/abi/cpptlm_emulator.h` / `include/tlm/gpu/pcie_endpoint_tlm.h` / `include/bundles/pcie_bundles_tlm.hh` / `include/tlm/gpu/pcie_display_device.hh` / `include/tlm/pcie/pcie_endpoint_ip.hh`）零 diff；③ 签名不变 —— `static_assert(std::is_same_v<decltype(&SimModule::simulate_instantiate), void (SimModule::*)(const json&)>)`（编译期判据，变异改 `bool` ⇒ 编译红）；④ 冻结头 6 路径（含 `include/core/event_queue.hh`）零 diff（A-13）。
- [x] Step 2 验证失败。
- [x] Step 3 实现/写禁令（B-6 禁令落 `include/core/tlm_unit.hh` 类文档 + 固定可 grep 标记）。
- [x] Step 4 通过。
- [x] Step 5 延后 commit（U4）。

### Task 11: AC-14 生产壳 + payload_type + 示例 JSON + 双二进制（AC-14 / AC-10）

**Files:** 新生产 `TlmUnit` 派生类（`include/tlm/...` 或 `include/core/` 家族）、`configs/` 示例 JSON、`include/core/payload_type_registry.hh` 注册、测试

- [x] Step 1 失败测试：生产壳（packet 端口 + inline modules + 单层 re-exposed + `on_assembled()`）+ 示例 JSON 装配成功；packet 往返 1 笔 `TxnBlock` 8 字段相等；**注册 `payload_type`**（否则边界校验拒）；`--list-types`（`build/` + `build-on/`）含该类型；新类型名不含 `poc`；PoC 零注册仍绿。
- [x] Step 2 验证失败。
- [x] Step 3 实现。
- [x] Step 4 通过。
- [x] Step 5 延后 commit。

### Task 12: 零回归取证（AC-7 / AC-9 / AC-11 / AC-13）

**Files:** 无新增；跑既有配置与 tag

- [x] Step 1 列出取证命令：`[tlm_unit]` / `[simmodule][exposed]` / `[cep]` / `[pcie]` / `[minimal_dgpu_soc]` + `cep_mesh_e2e` / `cep_ssp_e2e` / `dgpu_board_v1` / `example_simmodule_nested_2level` / `..._3level_static` + `test_simmodule_exposed_port_wiring.cc`。
- [x] Step 2 跑基线（re-baseline 已记录 failures=0）。
- [x] Step 3 无实现。
- [x] Step 4 全绿 + 既有配置零新增报错。
- [x] Step 5 延后 commit。

---

## Self-Review

**AC 覆盖：** AC-1/2←Task1 · AC-3←Task2 · AC-4←Task3 · AC-5←design/测试（不依赖 init）· AC-6←Task4/5 · AC-7←Task12 · AC-8←Task9 · AC-9←Task6 · AC-10←Task11 · AC-11←Task7/8 · AC-12←Task10 · AC-13←前置已满足（Task12 验证）· AC-14←Task11。

**U1~U4 映射：** U1=Task4+5（同 commit）· U2=Task2+3 · U3=Task6 · U4=Task7+8+9。

**占位符扫描：** 无 `placeholder` / `SUCCEED` 占位；所有测试须落地为真实断言。

**类型一致性：** binder tag（Task9）与 `SimplePort` 字段一致；`set_host`（Task6）与 `ModuleFactory` 声明一致。
