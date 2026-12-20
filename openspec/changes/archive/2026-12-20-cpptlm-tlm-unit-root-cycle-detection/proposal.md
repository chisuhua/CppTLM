# cpptlm-tlm-unit-root-cycle-detection

**ac_sharing**: full
**source_improvement**: cpptlm-tlm-unit-root-cycle-detection
**siblings**: [cpptlm-tlm-unit-general-resolver, cpptlm-tlm-unit-txn-runtime, cpptlm-tlm-unit-blueprint-base, cpptlm-tlm-unit-typical-modules, cpptlm-tlm-unit-e2e-scenarios]

## Why

现状环检测 per-layer、按 Initiator 单 `PacketDirection` 单桶、跨层环范围外，`on_assembled()` 逻辑转发无 pair 边。ADR-X.25 D25-4 要求根级全树环检测（端口粒度节点 + `AssemblyContext` 汇总 + 逻辑边登记）；否则层次化/双向/逻辑转发场景漏检或误拒。

## What Changes

**In Scope**:

- 端口粒度判环图：顶点 `(unit_path, port_label)`；canonical pair 双向双边、legacy 单边入两桶；PPR-18 两桶分别判环；witness 完整跨层路径。
- `AssemblyContext` 汇总边（`PortPair` + 已登记逻辑边，排除仅 ChStream pair）按 `(owner, generation)` 写入 + factory `instantiateAll` 入口按代清理；仅未注入自建根 factory 提交前统一判环（不以 `host_==nullptr` 猜根）。
- 基类逻辑边登记 helper（`in_port→out_port`，Response 反向）；未登记属违约；合法转发链/独立多通道不误拒、真自环/跨层环捕获。
- per-layer 提前失败（同端口粒度/两桶，命中即止）；`detect_cycle` 公开纯函数形态保持。
- **接口契约沿用 #1**（split §4.1/§4.2）：模式声明查询来自端口 API；`(unit_path, port_label)` 顶点键来自唯一递归解析器结果结构，**不得另算第二套路径语义**。
- **迁移义务**：同批改写受口径变更影响的既有断言（`PPR-14`、`test/test_tlm_unit_directional_cycle.cc` DC-AC7/DC-AC12 等），覆盖不得减少；盘点其余受消息格式影响的断言（PPR-13/17/18 等）。**`PPR-12` 由 #1（general-resolver）主责改写，本 change 不认领。**

**Out of Scope**:

- ⛔ 递归解析器/端口声明/别名/父子边界（→ `cpptlm-tlm-unit-general-resolver`）。
- ⛔ 事务运行时/蓝图基座/典型模块示例（后续 change）。
- ⛔ 不改冻结面/23 ABI/`TxnBlock` 8 字段/`tlm_unit_codec.hh`；不引入非零 latency/背压。

## Capabilities

- 跨层环/真自环/逻辑边闭环硬错误；合法转发链无假环。
- 二次装配无残留边假阳性；纯函数 `detect_cycle` 保持。

## Impact

- **实现**：`src/core/module_factory.cc`、`include/core/module_factory.hh`、`include/utils/module_group.hh`（`AssemblyContext` 边存储/清理）、`include/core/tlm_unit.hh`（逻辑边 helper）；`test/test_tlm_unit_packet_plane.cc` 与 `test/test_tlm_unit_directional_cycle.cc` 按新模型同步改写。
- **契约同步**：`tlm-unit-packet-plane` requirement 级 MODIFIED + 场景 PPR-14/16/17/18（Requirement/Scenario 名逐项列明；PPR-12 归 #1）；`ADR-X.22` SU + `ADR-X.21`（D7 相关）SU + doc15/16/19/20/README 状态指针。
- **零回归面**：按 split §3 共享门禁（`[tlm_unit]` 新模型口径全绿含覆盖下限 + `--list-types --json` 快照 diff 为空 + 4 冻结头/23 ABI/`tlm_unit_codec.hh` 文件级零 diff + 回基线快照）。
- **风险/回滚**：单 change 可 revert；边归属/清理正确性为关键风险；与 #1 串行合并。

## Acceptance

- [ ] **AC-1（V25-7 判环图）**：端口粒度顶点 `(unit_path, port_label)`（来自 #1 解析器结果）；canonical 双向双边 / legacy 单边入两桶；两桶分别判环（PPR-18，各至多一 witness）；witness 完整跨层路径；**witness 选择确定性**（同输入同结果）；**非法/缺失模式不得静默丢边**（衔接 #1 硬错误）；**仅 ChStream pair 排除出图**（不产生假环）+ hook pair（`collectExternalPairs` 采纳）纳入图。
- [ ] **AC-2（V25-7 环正负例）**：跨层环、已登记逻辑边跨层环、真自环硬错误；合法跨层双向 pair 与含 C++ 逻辑转发的多跳无环链正控通过（端口粒度：转发链不误拒、独立多通道不假环）；层内环提前失败不重复报。
- [ ] **AC-3（AssemblyContext 汇总/代际，具体夹具）**：边按 `(owner, generation)` 写入共享 `assembly_context()` + factory `instantiateAll` 入口按代整批撤销；**具体夹具**：同一 `AssemblyContext` 域内注入根 factory vs 未注入自建根 factory 的根判定由 `assembly_context()` 归属决定（`host_!=nullptr` 但自建根场景不误判）且对照可观察结果（已注入不触发/未注入触发统一判环）；二次装配（同 factory 两次 `instantiateAll` 不同拓扑）无残留边假阳性；`instantiateAll`/`on_assembled` 中途抛异常后当次边不留存。
- [ ] **AC-4（逻辑边 helper/detect_cycle/零回归）**：基类逻辑边 helper 签名/调用时机/重复登记行为/Response 桶反向派生可机判；已登记逻辑边跨层闭合成环硬错误；未登记逻辑转发属契约违约（文档最小字段 + 测试约束/人工审查项显式标注）；`ModuleFactory::detect_cycle` 公开形态（static/const/同输入同输出/不改入参边表）编译期断言 + 运行期同输入两次结果一致；非 TlmUnit 旧路径零回归；覆盖不得减少快照比对。
- [ ] **AC-5（契约同步，builder P0/P1 后验）**：main spec requirement 级 MODIFIED + 场景更新（列名）；`ADR-X.22`/`ADR-X.21` SU + doc15/16/19/20/README 指针；builder 补齐后 `openspec validate cpptlm-tlm-unit-root-cycle-detection --strict` 通过。
