# cpptlm-tlm-unit-instance-port-count

**ac_sharing**: full
**source_improvement**: cpptlm-tlm-unit-instance-port-count
**siblings**: []

## Why

doc16 **V16-7**（实例级端口数收缩）未闭合：类型注册时只有编译期 `MAX_N`；`MultiPortStreamAdapter` / `BidirectionalPortAdapter` 的 `tick` / 绑定 / `process_request_input` 按 `N` 循环；`ModuleFactory` Step 7 直接创建全部 N 组端口；`CrossbarTLM` / `ArbiterTLM` 还 `reject_unsupported_param("port_count")`；`ChStreamModuleBase` 无 `active_port_count()`。无法在实例上用 `params.port_count = K` 只启用前 K 组端口。

## What Changes

**In Scope**：

- 基类/适配器 additive API：`ChStreamModuleBase::active_port_count()`（默认 `num_ports()`）/ `set_active_port_count(k)`；`StreamAdapterBase` active 计数钩子；`MultiPortStreamAdapter` / `BidirectionalPortAdapter` 以 `active_port_count_` 限制 tick/绑定/请求处理；运行期未激活端口投递 fail-loud；`num_ports()` 保持类型级 MAX_N。
- `ModuleFactory` Step 7：读取 `params.port_count`（仅当键存在），校验 `1 <= K <= MAX_N` 否则 fail-loud；支持类型只创建/镜像前 K 组端口（端口后缀按类型级 MAX>1 决定，即使 K=1 仍 `[0]`）；`K<MAX_N` 装配期 WARN；缺省 = MAX_N（现状等价）。
- 首期支持 5 类型：`CrossbarTLM` / `CoherentXBarTLM`（MAX4）· `ArbiterTLM2`（MAX2）· `ArbiterTLM4`（MAX4）· `RouterTLM`（MAX5）——tick/驱动/credit 循环改用 `active_port_count()`；移除其对 `port_count` 的显式拒绝并消费声明。
- 测试 + 契约：port_count 正/负例、缺省等价、K=1 命名、不支持类型硬错误、运行期越界 fail-loud、K<MAX WARN；main spec `tlm-unit-assembly-surface` ADDED `tlm-unit-instance-port-count` delta。
- 实施后交接 architect 回填 doc16 V16-7。

**Out of Scope**：

- ⛔ 不改 `TlmUnit` 外部 Packet 端口（`port_count` 只作用于壳内 ChStream 叶子端口组）。
- ⛔ 不做 D5 类型级蓝图注册表 / V16-6 · D3-β · P5/P6。
- ⛔ 不改 DualPortStreamAdapter；不静默忽略不支持类型的 `port_count`。
- ⛔ 不改既有 `num_ports()` 类型级语义；除 `port_count` 外不新增 JSON 键。

## Capabilities

- 实例 `params.port_count = K` 生效：仅前 K 组 ChStream 端口被创建/绑定；缺省等价现状。
- 越界/非法/不支持类型/双端口写 `port_count` ⇒ 装配期 fail-loud；未激活端口运行期投递 ⇒ fail-loud；声明内子集仅装配期 WARN。
- 首期 5 类型叶子循环尊重 `active_port_count()`；V16-7 可复跑取证。

## Impact

**受影响面**：`include/core/chstream_module.hh` · `include/framework/stream_adapter.hh` · `include/framework/multi_port_stream_adapter.hh` · `include/framework/bidirectional_port_adapter.hh` · `include/framework/chstream_adapter_factory.hh` · `src/core/module_factory.cc` · `include/tlm/crossbar_tlm.hh` · `include/tlm/coherent_xbar_tlm.hh` · `include/tlm/arbiter_tlm.hh` · `include/tlm/router_tlm.hh` · 测试 + ctest · `openspec/specs/tlm-unit-assembly-surface/spec.md`（delta）。

**风险**：共享基类/适配器改动面广，缺省必须逐行为等价（既有套件守门）；`num_ports()` 与 `active_port_count()` 混用风险。**回滚**：单 change 可 revert（additive + 默认等价 + 首期类型循环改造）。

## Acceptance

- [ ] **AC-1（API/机制）**：`active_port_count()`/`set_active_port_count` + adapter active 计数 + ModuleFactory Step 7 只创建前 K 组端口；首期 5 类型循环使用 `active_port_count()`；`num_ports()` 仍为 MAX_N。
- [ ] **AC-2（边界与 fail-loud）**：`port_count` 为 0/负/非整数/`> MAX_N` ⇒ 装配硬错误（消息含实例/type/边界）；不支持类型（DualPort / 未接入多端口 / 单端口）写 `port_count` ⇒ 硬错误；引用未激活索引 ⇒ 硬错误；adapter 运行期越界投递 ⇒ fail-loud；`K<MAX_N` 装配期 WARN 可观测。
- [ ] **AC-3（行为保持）**：无 `port_count` 时现状等价；K=1 保留多端口 `[0]` 命名；K<MAX 只创建前 K 组；既有 `[chstream]`/`[crossbar]`/`[router]`/`[cep]` 等回归全绿。
- [ ] **AC-4（契约/同步/交接）**：`openspec validate cpptlm-tlm-unit-instance-port-count --strict` valid；delta 含 `tlm-unit-instance-port-count`（ADDED）；实施后交接 architect 回填 doc16 V16-7；docs/agents 闸通过；验收报告落 `.rddf/reviews/cpptlm-tlm-unit-instance-port-count-verify.md`。
