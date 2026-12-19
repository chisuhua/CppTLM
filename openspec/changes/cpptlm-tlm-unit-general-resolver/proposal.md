# cpptlm-tlm-unit-general-resolver

**ac_sharing**: full
**source_improvement**: cpptlm-tlm-unit-general-resolver
**siblings**: [cpptlm-tlm-unit-root-cycle-detection, cpptlm-tlm-unit-txn-runtime, cpptlm-tlm-unit-blueprint-base, cpptlm-tlm-unit-typical-modules, cpptlm-tlm-unit-e2e-scenarios]

## Why

> **前置**：既有 active change `cpptlm-tlm-unit-p5-leaf-shell-pilot` 必须先实施并归档（V25-3 的 shell「真实业务往返」依赖 p5 的 payload 映射与 `Packet::cmd`；共享文件串行清单见 split §1）。

`TlmUnit` 要成为通用逻辑/IP 模块基类（C++ 声明任意 Packet 端口、JSON 配任意深度层次拓扑）。现状缺口：仅单层 exposed；`parsePortSpec` 三份拷贝首点切分；`parent.child.label` 跨层不可表达；连接模式未显式；非 TlmUnit dotted 路径静默吞；父子边界未定义。ADR-X.25 v0.5（D25-2/D25-4）已定契约。本 change 是 TlmUnit 通用基础设施第一块（其余 change 的前置）。

## What Changes

**In Scope**:

- 合并三份 `parsePortSpec` 为唯一递归端点解析器（Step 5 latency / Step 6 / Step 7c / 声明期守卫 / 环检测共用）。
- TlmUnit Packet 端点任意深度 `instance_path.port_label` 解析（作用域相对；v1 无 `/` 根锚点）；角色校验；TlmUnit 解析失败硬错误。
- 端口标签规则（非空/非纯数字/实例内唯一/不含 `.`——仅 TlmUnit Packet 端点）；重复 mirror 硬错误；显式连接模式声明（canonical / legacy，仅 Initiator 单端；未声明/双标硬错误；保留 AC-6 4 参 `= delete`）。
- `outputs`/`inputs` 角色无关递归别名（兄弟/自身端口同名冲突、别名循环、解析上限硬错误）；错误消息最小字段集（完整路径+端口标签+handle+状态+本地在途摘要）。
- 父子边界：⛔ `on_assembled()` `PortPair` 桥接；递归别名或父独立内部端口 ↔ 子端口 `PortPair` + 父对外↔内部 C++ 转发（逻辑边 helper 见后续 change）；`collectExternalPairs()` 仅未外露内部 pair；父 inline connections 引用父自身 v1 不支持。
- 共用解析器严格化仅作用 TlmUnit Packet 端点；非 TlmUnit 既有端点（`module.<数字索引>`、`WARN+continue`/wildcard、exposed latency）零回归。

**接口/迁移钉死（见 `.rddf/roadmap/tlm-unit-general-infrastructure-change-split.md` §4）**:
- 现有 5 参构造 `PacketDirection` = 显式 legacy 声明；canonical 用显式正向标记/工厂通道（不使用 `PacketDirection`，不恢复无方向 4 参构造）；模式可经端口 API 查询供 #2 消费；「未声明/双标」经合法测试夹具路径构造；既有无方向 4 参不可构造 `static_assert`（`test/test_tlm_unit_directional_cycle.cc`）保持。
- 解析器单一头/单一函数，返回 `{unit_path, port_label, role, kind}`；五入口逐一列出并共用（Step 5 latency / Step 6 / Step 7c / 声明期守卫 / 环检测）；解析深度上限为固定常数（N 通过 / N+1 硬错误）。
- 父 inline `connections` 引用父自身端口 = **主动硬错误**（端点不可解析专用消息）+ 测试。
- **本 change 不落逻辑边 helper 实现**（仅为 #2 保留接口契约，不写占位/空实现）。
- **既有测试/配置/`TlmUnitPacketShell` legacy 声明迁移在本 change 同批完成**（未声明模式/重复 mirror/非法标签收紧导致翻红的用例同步迁移，覆盖不得减少）。

**Out of Scope**:

- ⛔ 根级全树环检测图/逻辑边 helper 实现（→ `cpptlm-tlm-unit-root-cycle-detection`）。
- ⛔ 事务运行时/账本/复位排空（→ `cpptlm-tlm-unit-txn-runtime`）。
- ⛔ 蓝图基座/多 bank（→ `cpptlm-tlm-unit-blueprint-base`）。
- ⛔ 典型模块与端到端示例（→ `cpptlm-tlm-unit-typical-modules`、`cpptlm-tlm-unit-e2e-scenarios`）。
- ⛔ 不改冻结面/23 ABI/`TxnBlock` 8 字段/`tlm_unit_codec.hh` 身份语义；不改内部 ChStream/Bundle tick 语义；不引入非零 latency/背压。

## Capabilities

- 任意深度层次化 TlmUnit JSON 拓扑解析/连接/别名（含跨层相对路径与全路径示例）。
- 显式连接模式与端口标签守卫可机判；TlmUnit 与非 TlmUnit 两平面边界零回归。
- 父子边界 v1 明确语义（无 `PortPair` 桥接冲突路径）。

## Impact

- **实现**：`src/core/module_factory.cc`（解析器/端口守卫/别名/父子边界）；`src/core/connection_resolver.cc`（零回归学证）；`include/core/tlm_unit_packet_port.hh`（模式声明通道）；可能 `include/core/tlm_unit.hh` / `include/core/sim_module.hh`。**共享门禁/冻结面/迁移清单见 split 文档 §3/§4（`tlm_unit_codec.hh` 文件级零 diff；`--list-types --json` 快照 diff 为空）。**
- **契约同步**：`tlm-unit-packet-plane`/`tlm-unit-assembly-surface` delta（builder P0/P1 落；列明 Requirement/Scenario 名）；`ADR-X.21`/`ADR-X.22`/`ADR-X.24` SU；`docs/architecture/20-...`/`docs/architecture/README.md` 状态指针。
- **零回归面**：按 split 文档 §3（含 `[tlm_unit]` 新模型口径全绿、既有断言覆盖不低于改动前快照、`--list-types --json` 快照 diff 为空、4 冻结头 + 23 ABI + `tlm_unit_codec.hh` 文件级零 diff）；本 change 独立结束时 `[tlm_unit]` 必须全绿。
- **风险/回滚**：解析器改动面大；单 change 可 revert；TlmUnit 平面收紧 + 非 TlmUnit 零回归双门禁。

## Acceptance

- [ ] **AC-1（V25-2 端口/模式）**：TlmUnit 端口声明/标签/角色/连接模式；**模式接口契约按 split §4.1**（5 参=显式 legacy；canonical 显式正向标记且不恢复 4 参不变式；模式可查询；未声明/双标经合法夹具构造必红；既有无方向 4 参不可构造 `static_assert` 保留）；非法标签（`.`/纯数字/重复 mirror）硬错误且消息含最小字段集；`xbar.0` 等非 TlmUnit 数字索引零回归；`TxnBlock` 8 字段往返不变；所有权/池零泄漏；**legacy 声明迁移清单同批完成**（`TlmUnitPacketShell`、既有测试/配置，覆盖不得减少）。
- [ ] **AC-2（V25-7 解析器/别名 + V25-3 同级拓扑）**：解析器单一头/函数返回 `{unit_path, port_label, role, kind}`（split §4.2），五入口共用且同非法路径错误一致，深度上限常数 N/N+1 正负例；2~3 层作用域相对+全路径示例（v1 无 `/` 根锚点；嵌套引用祖先/根 ⇒ 硬错误）；同级拓扑 V25-3 全部：canonical 同 pair 反向回程正控、纯 JSON 连接 `TlmUnitPacketShell` 真实业务往返、重复绑定硬错误、悬空端口=JSON 端点不可解析（空 `connections` 既有示例保留）、latency=0 正控 + !=0（含 dotted/递归）负控；TlmUnit 负例（缺失/含点/角色错配/别名循环/上限/别名与自身端口同名/兄弟冲突/别名递归指向 ChStream/Bundle）硬错误含完整路径+最小字段集；非 TlmUnit `WARN+continue`/wildcard/latency 零回归；Bundle 越壳拒。
- [ ] **AC-3（V25-7 父子边界）**：`on_assembled()` `PortPair` 桥接被拒（`SimplePort` 单 pair 冲突）；结构容器别名直达子端口正控；父独立内部端口 ↔ 子端口 `PortPair` 双向投递正控；`collectExternalPairs()` 仅未外露内部 pair；**父 inline `connections` 引用父自身端口 = 主动硬错误（专用消息）+ 测试**；**本 change 不含逻辑边 helper 实现**（仅契约留待 #2）。
- [ ] **AC-4（零回归/冻结面）**：按 split §3 全项（`[tlm_unit]` 新模型口径全绿 + 既有断言覆盖不低于快照 + 指定回归全绿 + `--list-types --json` 快照 diff 为空 + 4 冻结头 + 23 ABI + `tlm_unit_codec.hh` 文件级零 diff + `TxnBlock` 8 字段不变）；本 change 独立结束时 `[tlm_unit]` 全绿。
- [ ] **AC-5（契约同步，builder P0/P1 后验）**：main spec delta 落位（Requirement/Scenario 名逐项列明；PPR-12 由本 change 主责改写）+ `ADR-X.21`/`ADR-X.22`/`ADR-X.24`/`ADR-X.25` SU 清单 + doc20/README 状态指针 +「嵌套 inline 引用祖先/根 ⇒ 硬错误」的 design rationale 登记（ADR 未载明的新规则）；builder 补齐 delta 后 `openspec validate cpptlm-tlm-unit-general-resolver --strict` 通过。
