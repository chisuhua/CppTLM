---
name: cpptlm-tlm-unit-instance-port-count
priority: P1
phase: phase-1
category: core-impl
type: feature
主题: 通用基础架构 (事务/错误/复位/拓扑/metrics) v1.2 治理完成
依赖:
  - doc16 §3.4
  - cpptlm-tlm-unit-blueprint-contract-gate
来源: "doc16 §3.4（D4 实例级端口数 / V16-7）+ `.rddf/reviews/d4-instance-port-count-design-2026-12-17.md`（architect 设计交办）"
生成时间: 2026-12-17
状态: "✅ **已实施并归档**（2026-12-17 · change 归档为 `openspec/changes/archive/2026-12-17-cpptlm-tlm-unit-instance-port-count/`；验收报告 `.rddf/reviews/cpptlm-tlm-unit-instance-port-count-verify.md` 4/4 AC PASS；doc16 V16-7 已回填，commit `f178a576`）"
roadmap_ref:
  project_id: 通用基础架构 (事务/错误/复位/拓扑/metrics) v1.2 治理完成
  phase: phase-1
---

# cpptlm-tlm-unit-instance-port-count

**主题**: 通用基础架构 (事务/错误/复位/拓扑/metrics) v1.2 治理完成

## Why

doc16 **V16-7**（实例级端口数收缩）仍未闭合：现行 `ChStreamAdapterFactory` 只有类型级 `MAX_N`（`include/framework/chstream_adapter_factory.hh` 的 `port_count_`），`MultiPortStreamAdapter` / `BidirectionalPortAdapter` 的 `tick` / `bind_ports_array` / `process_request_input` 均按编译期 `N` 循环；`ModuleFactory` Step 7 直接按 `getPortCount(type)` 创建全部端口；`CrossbarTLM` / `ArbiterTLM` 还显式 `reject_unsupported_param("port_count")`；`ChStreamModuleBase` 无 `active_port_count()` 概念。配置无法让实例只用前 K 组端口。

## What Changes

- **基类/适配器 API（additive）**：`ChStreamModuleBase` 增 `active_port_count()`（默认 `num_ports()`）与 `set_active_port_count(k)`；`StreamAdapterBase` 增 active 计数钩子；`MultiPortStreamAdapter` / `BidirectionalPortAdapter` 增 `active_port_count_`（默认 N），tick/绑定/请求处理只作用于活跃端口；未激活端口的运行期投递 fail-loud；`num_ports()` 语义保持类型级 MAX_N。
- **ModuleFactory Step 7**：从模块 `params.port_count` 读取实例级 K；`1 <= K <= MAX_N` 校验（否则 `fail_hard`，含实例/type/边界）；支持类型只创建/镜像前 K 组端口（命名后缀按类型级 MAX>1 决定，K=1 仍 `[0]`）；`K < MAX_N` 装配期 WARN；缺省 = MAX_N（现状等价）。
- **首期支持类型（5）**：`CrossbarTLM` / `CoherentXBarTLM`（MAX4）· `ArbiterTLM2`（MAX2）· `ArbiterTLM4`（MAX4）· `RouterTLM`（MAX5）——其 tick/驱动/credit 循环改用 `active_port_count()`；移除已支持类型的 `reject_unsupported_param("port_count")` 并消费声明；其余多端口类型本期显式拒绝 `port_count`（硬错误，不静默）。
- **测试**：`port_count` 收缩正例 / 越界与非法值负例 / 缺省等价 / K=1 命名 / 不支持类型（DualPort、未接入多端口、单端口）硬错误 / 运行期越界 fail-loud / K<MAX WARN；回归既有 ChStream/Crossbar/Router/CEP 套件。
- **契约**：main spec `tlm-unit-assembly-surface` ADDED `tlm-unit-instance-port-count`（delta）；实施后交接 architect 回填 doc16 V16-7。

**Out of Scope**：

- ⛔ 不改 `TlmUnit` 外部 Packet 端口（`port_count` 只作用壳内 ChStream 叶子端口组）。
- ⛔ 不做 D5 类型级蓝图注册表 / V16-6；不做 D3-β / P5 / P6。
- ⛔ 不改 DualPortStreamAdapter 语义；不静默忽略不支持类型的 `port_count`。
- ⛔ 不修改既有 `num_ports()` 类型级语义；不引入 JSON 新键以外的配置变更。

## Capabilities

- 实例 `params.port_count = K` 生效：只创建/绑定前 K 组 ChStream 端口，K 缺省等现状。
- 越界/非法/不支持类型 ⇒ 装配期 fail-loud；运行期未激活端口投递 ⇒ fail-loud；声明内子集仅装配期 WARN。
- 首期 5 类型叶子的 tick/驱动循环尊重 `active_port_count()`；`V16-7` 取得可复跑证据。

## Impact

- **实现**：`include/core/chstream_module.hh` · `include/framework/stream_adapter.hh` · `include/framework/multi_port_stream_adapter.hh` · `include/framework/bidirectional_port_adapter.hh` · `include/framework/chstream_adapter_factory.hh` · `src/core/module_factory.cc` · `include/tlm/crossbar_tlm.hh` · `include/tlm/coherent_xbar_tlm.hh` · `include/tlm/arbiter_tlm.hh` · `include/tlm/router_tlm.hh`。
- **测试/契约**：新增/扩展 port_count 用例 + ctest 注册；`openspec/specs/tlm-unit-assembly-surface/spec.md` ADDED requirement delta。
- **风险**：共享基类/适配器改动面广（所有 ChStream 类型）；未给 `port_count` 必须逐行为等价（既有套件全绿守门）；`num_ports()` vs `active_port_count()` 混用可能引入循环错误。
- **回滚**：单 change 可 revert（additive API + 默认等价 + 首期 5 类型循环改造）。

## Acceptance

- [ ] **AC-1（API/机制）**：`active_port_count()`/`set_active_port_count` + adapter active 计数 + ModuleFactory Step 7 只创建前 K 组端口；首期 5 类型循环使用 `active_port_count()`；`num_ports()` 仍为 MAX_N。
- [ ] **AC-2（边界与 fail-loud）**：`port_count` 为 0/负/非整数/`> MAX_N` ⇒ 装配硬错误（消息含实例/type/边界）；不支持类型（DualPort / 未接入多端口 / 单端口）写 `port_count` ⇒ 硬错误；引用未激活索引 ⇒ 硬错误；adapter 运行期越界投递 ⇒ fail-loud；`K<MAX_N` 装配期 WARN 可观测。
- [ ] **AC-3（行为保持）**：无 `port_count` 时与现状等价；K=1 保留多端口 `[0]` 命名；K<MAX 只创建前 K 组；既有 `[chstream]`/`[crossbar]`/`[router]`/`[cep]` 等回归全绿。
- [ ] **AC-4（契约/同步/交接）**：`openspec validate cpptlm-tlm-unit-instance-port-count --strict` valid；delta 含 `tlm-unit-instance-port-count`（ADDED）；实施后交接 architect 回填 doc16 V16-7；docs/agents 闸通过；验收报告落 `.rddf/reviews/cpptlm-tlm-unit-instance-port-count-verify.md`。
