# cpptlm-tlm-unit-json-assembly · Implementation Plan

> **For agentic workers:** 按 TDD 5 步执行；每 Task 的 5 步 = 失败测试 → 验证失败 → 最小实现 → 验证通过 → 延后 commit。
> 决策真源 = `ADR-X.22`（D1~D8 / V22-1~23）；契约 = `openspec/changes/cpptlm-tlm-unit-json-assembly/specs/tlm-unit-assembly-surface/spec.md`（11 requirement）。
> 回滚单元 U1~U4 见 `design.md §3`；⛔ 不得大爆炸单 commit。

**Goal:** 落地 TlmUnit 壳的 JSON 装配面契约（类型级端口 / `on_assembled()` / 连接分层 / 端点判定顺序 / 绑定来源可判定 / parent 链 / 生产壳），使 `ADR-X.22` 的 V22 判据可执行。

**Tech Stack:** C++23 · Catch2 v3 · 构建 `build/`（+ `build-on/` 供 AC-10 双二进制取证）

---

### Task 1: D1 端口声明（AC-1 / AC-2）

**Files:** `include/core/tlm_unit.hh`（构造期注册契约注释）、`test/test_tlm_unit_json_assembly.cc`（新建）

- [ ] Step 1 写失败测试：同一派生类在「有 params」与「无 params」两份拓扑下端口注册结果相同；纯数字标签 ⇒ 硬错误。
- [ ] Step 2 验证失败（新测试不存在 / 未实现）。
- [ ] Step 3 最小实现：派生类构造期 `mirrorExisting*`；`param_admission` 白名单纳入；纯数字标签在端点解析硬错误（复用既有 PPR-03）。
- [ ] Step 4 通过。
- [ ] Step 5 延后 commit（按 U1/U2/U3/U4 分组）。

### Task 2: U2 `on_assembled()` per-level + 幂等（AC-3）

**Files:** `include/core/tlm_unit.hh`（`virtual void on_assembled()`）、`src/core/module_factory.cc`（Step 9 per-layer 调用）、测试

- [ ] Step 1 失败测试：嵌套壳 + 计数器 ⇒ 每层顶层 TlmUnit 恰好一次；非 TlmUnit 不调用；调 2 次 pair/isBound/计数不变（变异：去幂等守卫 ⇒ 必红）。
- [ ] Step 2 验证失败。
- [ ] Step 3 实现 `on_assembled()` + Step 9 过滤 `dynamic_cast<TlmUnit*>` 每层各一次 + 幂等守卫。
- [ ] Step 4 通过。
- [ ] Step 5 延后 commit（U2）。

### Task 3: U2 钩子失败通道（AC-4）

**Files:** `src/core/module_factory.cc`（Step 9 `try/catch`）、`ModuleGroup::eraseInstance` 调用、测试

- [ ] Step 1 失败测试：`on_assembled()` 抛异常 ⇒ `instantiateAll` false + stderr 含壳名/组件名 + 不崩 + 撤销 `registerInstance` + 重跑合法配置仍成功（变异：去 catch ⇒ 必红）；JSON 接线不依赖 `init()`。
- [ ] Step 2 验证失败。
- [ ] Step 3 实现 catch→false + stderr + `eraseInstance`。
- [ ] Step 4 通过。
- [ ] Step 5 延后 commit（U2）。

### Task 4: U1 D4 端点判定顺序 + D3 L1 fallback（AC-6 / AC-7）

**Files:** `src/core/module_factory.cc`（`classify_endpoint` 顺序 + Step 6 L1 fallback）、测试

- [ ] Step 1 失败测试：顺序 = 类型→自身→exposed 且仅 TlmUnit；非 TlmUnit 端点引用自身标签仍 WARN 静默丢弃；行为翻转清单逐条（变异：恢复旧顺序 ⇒ 必红）。
- [ ] Step 2 验证失败。
- [ ] Step 3 实现（U1 同 commit：D4 + L1 fallback，⛔ 不拆）。
- [ ] Step 4 通过。
- [ ] Step 5 延后 commit（U1）。

### Task 5: U1 D3 连接分层守卫（AC-6）

**Files:** `src/core/module_factory.cc`（L3/L2 双写、父自身引用、exposed label 唯一性）、测试

- [ ] Step 1 失败测试：同一 link L3 + L2/外层双写 ⇒ 硬错误（变异：去校验 ⇒ 必红）；父 inline 引用父自身 ⇒ 硬错误；exposed label 跨顶层唯一 / 同模块不与自身标签同名。
- [ ] Step 2 验证失败。
- [ ] Step 3 实现三条守卫。
- [ ] Step 4 通过。
- [ ] Step 5 延后 commit（U1）。

### Task 6: U3 `set_host` + parent 链（AC-9）

**Files:** `include/core/module_factory.hh` / `src/core/module_factory.cc`（`set_host`）、`include/core/sim_module.hh`（构造后设置）、`tlm_unit.hh`（`unitName()` 父链）、测试

- [ ] Step 1 失败测试：`unitName()` 含父链全路径；`TlmUnitBoundaryError` 含路径；`reset()` 递归覆盖 leaf 不双复位；重复装配不重复 `add_child`；壳 tick 驱动 leaf；既有 JSON 装配 parent 链前后行为一致（`dgpu_board_v1` / nested 2/3level / apu_soc，变异：去 `set_host` ⇒ 必红）。
- [ ] Step 2 验证失败。
- [ ] Step 3 实现 `set_host` + `add_child` 幂等 + tick/reset。
- [ ] Step 4 通过。
- [ ] Step 5 延后 commit（U3，须先过 V22-23）。

### Task 7: U4a B-3 leaf adapter 硬错误（AC-11）

**Files:** `src/core/module_factory.cc`（Step 7a leaf adapter 缺失 ⇒ 硬错误）、测试

- [ ] Step 1 失败测试：leaf 未注册 `ChStreamAdapterFactory` ⇒ 装配硬错误（变异：还原 DPRINTF+continue ⇒ 必红）；既有配置零新增报错。
- [ ] Step 2 验证失败。
- [ ] Step 3 实现。
- [ ] Step 4 通过。
- [ ] Step 5 延后 commit（U4a）。

### Task 8: U4b B-7 跨层同名（AC-11）

**Files:** `src/core/module_factory.cc`（同一装配内跨层同名 ⇒ 硬错误）、测试

- [ ] Step 1 失败测试：两个壳内同名 leaf + `group:` 命中 ⇒ 硬错误；既有配置零新增报错。
- [ ] Step 2 验证失败。
- [ ] Step 3 实现。
- [ ] Step 4 通过。
- [ ] Step 5 延后 commit（U4b）。

### Task 9: U4c D3b binder tag + 绑定来源判定（AC-8）

**Files:** `include/core/simple_port.hh`（binder tag 最小字段）、`src/core/module_factory.cc`（壳绑定集 ∩ exposed 可达集 = ∅；正/反向硬错误）、测试

- [ ] Step 1 失败测试：壳钩子先绑 → 外层 7c 引用 ⇒ 硬错误；外层 7c 先绑 → 钩子重绑 ⇒ 硬错误；⛔ 单靠 isBound()；孙层再暴露不受禁止；既有配置零新增报错。
- [ ] Step 2 验证失败。
- [ ] Step 3 实现 binder tag + 判定。
- [ ] Step 4 通过。
- [ ] Step 5 延后 commit（U4c）。⚠️ 顺带闭合 objective row 7（Step 7b 同型缺口）—— 关闭动作走 planner/architect。

### Task 10: B-6 inline modules 互斥 + V22-20 冻结面（AC-12）

**Files:** 文档禁令（可 grep）/ 检测；`test/test_tlm_unit_json_assembly.cc` 冻结面取证

- [ ] Step 1 失败测试：inline modules + 自建装配二次 `instantiateAll` ⇒ 被拒或文档禁令可 grep；真实 5 路径零 diff；`simulate_instantiate` 签名不变（变异：改 bool ⇒ 编译红）；⛔ 不用 IC5 假绿路径作证据。
- [ ] Step 2 验证失败。
- [ ] Step 3 实现/写禁令。
- [ ] Step 4 通过。
- [ ] Step 5 延后 commit（U4）。

### Task 11: AC-14 生产壳 + payload_type + 示例 JSON + 双二进制（AC-14 / AC-10）

**Files:** 新生产 `TlmUnit` 派生类（`include/tlm/...` 或 `include/core/` 家族）、`configs/` 示例 JSON、`include/core/payload_type_registry.hh` 注册、测试

- [ ] Step 1 失败测试：生产壳（packet 端口 + inline modules + 单层 re-exposed + `on_assembled()`）+ 示例 JSON 装配成功；packet 往返 1 笔 `TxnBlock` 8 字段相等；**注册 `payload_type`**（否则边界校验拒）；`--list-types`（`build/` + `build-on/`）含该类型；新类型名不含 `poc`；PoC 零注册仍绿。
- [ ] Step 2 验证失败。
- [ ] Step 3 实现。
- [ ] Step 4 通过。
- [ ] Step 5 延后 commit。

### Task 12: 零回归取证（AC-7 / AC-9 / AC-11 / AC-13）

**Files:** 无新增；跑既有配置与 tag

- [ ] Step 1 列出取证命令：`[tlm_unit]` / `[simmodule][exposed]` / `[cep]` / `[pcie]` / `[minimal_dgpu_soc]` + `cep_mesh_e2e` / `cep_ssp_e2e` / `dgpu_board_v1` / `example_simmodule_nested_2level` / `..._3level_static` + `test_simmodule_exposed_port_wiring.cc`。
- [ ] Step 2 跑基线（re-baseline 已记录 failures=0）。
- [ ] Step 3 无实现。
- [ ] Step 4 全绿 + 既有配置零新增报错。
- [ ] Step 5 延后 commit。

---

## Self-Review

**AC 覆盖：** AC-1/2←Task1 · AC-3←Task2 · AC-4←Task3 · AC-5←design/测试（不依赖 init）· AC-6←Task4/5 · AC-7←Task12 · AC-8←Task9 · AC-9←Task6 · AC-10←Task11 · AC-11←Task7/8 · AC-12←Task10 · AC-13←前置已满足（Task12 验证）· AC-14←Task11。

**U1~U4 映射：** U1=Task4+5（同 commit）· U2=Task2+3 · U3=Task6 · U4=Task7+8+9。

**占位符扫描：** 无 `placeholder` / `SUCCEED` 占位；所有测试须落地为真实断言。

**类型一致性：** binder tag（Task9）与 `SimplePort` 字段一致；`set_host`（Task6）与 `ModuleFactory` 声明一致。
