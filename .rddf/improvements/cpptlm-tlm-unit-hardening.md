---
name: cpptlm-tlm-unit-hardening
priority: P1
phase: phase-1
category: core-impl
type: feature
主题: 通用基础架构 (事务/错误/复位/拓扑/metrics) v1.2 治理完成
依赖:
  - ADR-X.25
  - cpptlm-tlm-unit-e2e-scenarios
来源: "TlmUnit 归档后代码级检查（builder · 2026-12-21）+ 用户提出端口声明 helper 合并建议"
生成时间: 2026-12-21
状态: "✅ **已完成**（4 change 全部归档：reset 2026-12-21 / port-helper 2026-12-21 / consistency 2026-12-22 / spec-doc-hygiene 2026-12-22；AC-1~AC-9 已回填） · 原记录：✅ **已批准并拆分**（2026-12-21 user 裁决 D1~D8 全部按推荐；审查链 metis 1 轮 + oracle 2 轮 + critic 2 轮（最终 APPROVE · mergeable: yes · scope_exceeded: false）；拆 4 change：`cpptlm-tlm-unit-{reset,port-helper,consistency,spec-doc-hygiene}` — 见 `.rddf/roadmap/tlm-unit-hardening-change-split.md`）"
roadmap_ref:
  project_id: 通用基础架构 (事务/错误/复位/拓扑/metrics) v1.2 治理完成
  phase: phase-1
---

# cpptlm-tlm-unit-hardening

**主题**: 通用基础架构 (事务/错误/复位/拓扑/metrics) v1.2 治理完成

## 架构依据

- **契约真源**：`docs/architecture/20-tlm-unit-design-container-infrastructure.md`（§3 端口契约 · §4 事务运行时 · §5 层次化与 JSON · §7 时延边界）· `docs/adr/ADR-X.25-tlm-unit-general-infrastructure.md`。
- **既有已归档批次**：`cpptlm-tlm-unit-general-resolver` / `root-cycle-detection` / `txn-runtime` / `blueprint-base` / `typical-modules` / `e2e-scenarios` + p5 `cpptlm-tlm-unit-p5-leaf-shell-pilot`（2026-12-20 归档，`[tlm_unit]` 250 cases / 2501 assertions）。
- **现状基线**：`TlmUnitPacketShell`（生产壳样板）· `TlmUnit` 基类（`include/core/tlm_unit.hh`）· 参考模块 `examples/tlm_unit_modules/tlm_unit_typical_modules.hh` · 主 spec `openspec/specs/tlm-unit-{assembly-surface,kernel,packet-plane}/spec.md`。
- **检查依据**：通读 TlmUnit 相关头/实现/参考模块/测试/规格（只读），发现 1 处可触发运行期缺陷（shell reset）、1 处 doc20 §4.4 契约落差、参考模块 reset 缺失、端口声明样板重复，以及规格/文档/格式债。
- **phase 标签口径**：本提案沿用既有 TlmUnit 系列 `phase: phase-1` 主题标签（`.rddf/roadmap.md` 中 phase-1 已 `completed`）——与既有 6 个已归档 TlmUnit change 同口径，非阶段复活。
- **事实核对（metis / oracle 轮补）**：
  - `SimplePort` 无 `clearPending()`（`include/core/simple_port.hh`）；端口类默认析构不释放 `inbound_` 队列（ADR-X.25 F-10 点名）。
  - `payload_type_registry` 进程级无 reset、id 按注册顺序递增、容量 256 一旦填满（`test/test_tlm_unit_kernel.cc:642-672` A-7）不可再注册；`inline` 静态可被推迟初始化 ⇒ 注册必须在 main 前非 inline 静态 registrar（`test/test_tlm_unit_packet_plane.cc:41-52`、`test/test_tlm_unit_kernel.cc:52-57`）。
  - `TlmUnit::beginSelfTxn` 当前先 `allocate_handle()` 再 `validate_block()`（`tlm_unit.hh:162-171`），失败会推进水位；`block.type_id = static_cast<uint8_t>(type_id)`（`:167`）对 `uint16_t` 入参 `>255` 静默截断（`validate_block` 内的 `validate_type_id` 对 `uint8_t` 是同义反复）。
  - `cleanupRootSubtree`（`tlm_unit.hh:183-191`）只覆盖根 + 子 + 孙三层，更深拆分树留幽灵项。
  - `TlmUnitPacketShell` 正常路径从不 `remove` 全局条目（`src/core/tlm_unit_packet_shell.cc:234-250`）；`tick()` decode 前可用 `inboundMode()==ingress && raw.handle==kInvalidHandle` 判定「壳自建 handle（角色 1 根所有者）」，否则为角色 4（全局条目归上游）。
  - 主 spec 硬冲突：`openspec/specs/tlm-unit-assembly-surface/spec.md:351,353`（LEAF-SHELL-08）要求 `tlm_unit_codec.hh` `git diff --exit-code` 零 diff、壳「不补 `do_reset`」、「`ShellOutstanding` 状态机 SHALL 零改动」；`include/core/AGENTS.md:60-61` 写「壳不单独写 `do_reset`」；`docs/architecture/19-tlm-unit-leaf-shell-pilot-design.md:158` 有同口径指针。
  - `port_manager.hh:166`「不得遍历 map 作为释放清单」仅禁止 delete / 所有权移交，不禁止非释放性 `clearPending()` 回调；`~PortManager` 不解引用 map 指针，`~PortPair` trivial。

## 范围

**In Scope**（按 change 拆分见 §建议拆分；I1~I11）：

- **C1（reset 完整性：I1 · I2 · I3）**：I2 端口 `clearPending()` + 析构排空 + `PortManager` 只读 visitor + `TlmUnit::do_reset` 统一排空 + `cleanupRootSubtree` 递归化 + `cleanupRootLocalTxns()` helper → I1 `TlmUnitPacketShell::do_reset`（按角色收口账本、清适配器、迟到 leaf 响应丢弃）→ I3 参考模块 `do_reset` + `WriteThenReadUnit` 状态机守卫。**C1 同步带 OpenSpec delta**：`tlm-unit-assembly-surface`（LEAF-SHELL-08 移除「不补 `do_reset` / codec 零 diff」绝对化表述）与 `tlm-unit-packet-plane`（`clearPending`/reset 排空语义 + D5 `aborted_handle_`/`Late` 迟到响应丢弃判据：`got.handle == aborted_handle_ || classify_handle==Late ⇒ 丢弃不抛`，及其与 ADR-X.25 D25-3「未知响应 fail-loud」的衔接边界）。
- **C2（端口声明 helper：I4）**：`declarePacket{Target,Initiator}Port` 返回 `unique_ptr`（合并 `make_unique` + `mirrorExisting*Port`），迁移壳/示例/guide + 单测（异常安全/空标签/模式迁移）。
- **C3（一致性 / 健壮性：I5 · I6 · I7）**：I5 `beginSelfTxn` 类型注册校验（前置、零副作用、`type_id` 宽值 fail-loud、静态 registrar 取 id）· I6 `MemoryUnit` fail-loud（含 `PacketReleaseGuard` 与 `pending_` 先摘后发）· I7 文案常量。
- **C4（规格 / 文档 / 卫生：I8 · I9 · I10 · I11）**：I8 `tlm-unit-packet-plane` spec 收敛 · I9 ADR / 架构文档状态同步 · I10 TlmUnit 相关格式债（独立提交）· I11 证据与索引沉淀。

**Out of Scope**：

- ⛔ 不把 mirror 塞进端口构造函数（保留「声明 + 注册」语义与负例夹具能力；`TlmUnitPacketPortInitiator` 构造不含 `PortManager*`，且 `MissingDirectionTag`/`BothModesTag`/未 mirror 负例夹具必须能脱离 mirror 构造）。
- ⛔ 不改契约行为：不新增 TlmUnit Packet latency/背压/retry；不动冻结面 4 头 / 23 ABI / `TxnBlock` 8 字段 / `include/core/tlm_unit_codec.hh` 身份字段语义（**允许**改 `ShellOutstanding::reset()` 与文案常量，并按 C1 delta 更新 LEAF-SHELL-08 绝对化表述）；不新增生产注册类型（`--list-types` 保持 65）。
- ⛔ 不改已签批 ADR 决策正文（只允许 `## Status Update` / 元数据指针）。
- ⛔ 不顺手清理无关格式债（只格式 TlmUnit 相关 13 文件）。
- ⛔ 不改 `add*Port` 语义（helper 命名用 `declare*`，与 doc20 §3.2 禁令区分）。
- ⛔ **I12 不进本提案**（tick 排序缓存无性能预算/判据、探针无 AC → 移入 backlog）。
- ⛔ 不抽 `TlmUnitPacketPort*::send` 共享函数（两处调用点收益低；可选微清理移 backlog）。
- ⛔ 不给参考模块补 `guardIncomingRequest`（raw-packet 夹具的 handle 不在账本会被 Unknown 拒；参考模块显式限定整树 `hier=true` 复位，见 D6）。

## Why

TlmUnit 通用基础设施 6 change + p5 已全部归档，主路径与判据健康，但收口后代码级检查发现以下具体问题：

### P1 — 缺陷与契约落差

1. **`TlmUnitPacketShell` reset 不完整（可触发卡死）**：壳未覆写 `do_reset`，只继承 `TlmUnit::do_reset`（`include/core/tlm_unit.hh:193-196`，仅 `clearLocalTxns()`）。`outstanding_`（`include/core/tlm_unit_packet_shell.hh:91`）复位不清 ⇒ 若复位时有在途请求，`src/core/tlm_unit_packet_shell.cc:201-205` 的 `if (outstanding_.request_awaiting())` 仍为真 ⇒ 之后任何外部请求永久抛「单 outstanding 违例」。`ShellOutstanding::reset()`（`include/core/tlm_unit_codec.hh:410-415`）目前无调用方，且不清 `last_completed_cmd_`。端口入向队列 `inbound_` 无清空接口（`include/core/tlm_unit_packet_port.hh:107-115,183-191`）且析构不释放。`decode_external_request` 已对在途请求 `upsert` 全局账本（`:141`），reset 只清 `outstanding_` 会留全局幽灵项；但壳在 `strict` 模式（或 ingress 带上游非零 handle）是**角色 4**，全局条目归上游发起方，**壳不得 remove**（`doc20 §4.2` 四角色互斥）。
2. **`TlmUnit::do_reset` 与 doc20 §4.4 契约落差**：doc20 §4.4 要求 `do_reset`（及各端口析构）排空所有端口入向队列、本地表与完成上下文；但基类拿不到子类的 `unique_ptr<TlmUnitPacketPort*>` 成员，`TlmUnit::do_reset` 只能 `clearLocalTxns()`；`inbound_` 是 `std::queue<Packet*>`（`tlm_unit_packet_port.hh:140,197`）无清空 API。
3. **参考模块缺 `do_reset`（状态残留）**：`examples/tlm_unit_modules/tlm_unit_typical_modules.hh` 中 `MemoryUnit`（`pending_` 延迟响应 `Packet*` 不释放且复位后仍会发出；`mem_` 不清，`:159-160`）· `MergerUnit` / `CrossbarUnit`（`route_` 不清，`:259` / `:326`）· `SpontaneousCounterUnit`（`issued_` / `completed_` 不清，`:369-371`）· `WriteThenReadUnit`（`stage_` / `ok_` 不清，`:439-440`），且 `SpontaneousCounterUnit`/`WriteThenReadUnit` 经 `beginSelfTxn` 的在途 handle 不复位不删全局账本（ledger 泄漏）。现有 S9 用例的 reset 在事务完成后才调用（`test/test_tlm_unit_typical_modules.cc:481-493`），覆盖不到在途复位。

### P2 — 一致性 / 健壮性 / 样板重复

4. **端口声明样板重复（用户提出）**：每个 Packet 端口现在固定两句（`make_unique` + `getPortManager().mirrorExisting{Upstream,Downstream}Port`），参考模块（8 个）、`TlmUnitPacketShell`、测试夹具里约 15+ 处重复。建议 `TlmUnit` 提供 `declarePacket*Port` helper 合并；**不**把 mirror 塞进端口构造函数（会破坏 `MissingDirectionTag`/`BothModesTag`/未 mirror 负例夹具：`test/test_tlm_unit_json_assembly.cc:1829,1849`、`test/test_tlm_unit_packet_plane.cc:66`；且从 `n + ".label"` 反解标签脆弱，错误时机迁移）。
5. **`beginSelfTxn` 未做 payload 类型注册检查且失败有副作用**：`require_registered_payload_type`（`include/core/tlm_unit_codec.hh:57-63`）只在 `decode_external_request/response` 调用（`:139`/`:171`）；`TlmUnit::beginSelfTxn`（`include/core/tlm_unit.hh:158-174`）只 `validate_block` 且 **先 `allocate_handle()` 再 `validate_block()`**（失败会推进 `next_issued_`）；`block.type_id = static_cast<uint8_t>(type_id)`（`:167`）对 `type_id > 255` 静默截断。
6. **`MemoryUnit` 参考实现静默降级（与 P-7 的 fail-loud 原则不符）**：`tlm_unit_typical_modules.hh:134-142` 非 `CMD_WRITE` 一律当读（`CMD_INVALID` 不报）；`block.len > 8` 静默截成 8；且 `:132-144` 抛错前无 `PacketReleaseGuard` 接管 `req`（负例泄包），`:121-128` `in_->send(it->rsp)` 抛错时 `pending_` 残留已释放指针（后续 reset double-free）。
7. **小项**：「单 outstanding 违例」文案在 `ShellOutstanding::begin`（`tlm_unit_codec.hh:279-281`，REQ）与 `tlm_unit_packet_shell.cc:203-205`（REQ）以及 `begin_response`（`:289-293`，RSP）重复；`ShellOutstanding::reset()` 不清 `last_completed_cmd_`。

### P3 — 规格 / 文档 / 格式债

8. **`tlm-unit-packet-plane` 主 spec strict 不过**：2 条 requirement 超 500 字符 —— `tlm-unit-packet-port`（`openspec/specs/tlm-unit-packet-plane/spec.md:22`，966 字符）与 `tlm-unit-assembly-cycle-detection`（`:116`，1082 字符）⇒ `openspec validate … --type spec --strict` 报 `valid=False`。
9. **主 spec / 文档与本次改动冲突**：`openspec/specs/tlm-unit-assembly-surface/spec.md:351,353`（LEAF-SHELL-08）要求 `tlm_unit_codec.hh` 零 diff、壳「不补 `do_reset`」、`ShellOutstanding` 状态机零改动；`include/core/AGENTS.md:60-61` 写「壳不单独写 `do_reset`」；`docs/architecture/19-tlm-unit-leaf-shell-pilot-design.md:158` 同口径。另有状态过期：`docs/adr/ADR-X.25-…` Status 仍 `Proposed`；`docs/architecture/15-tlm-unit-architecture.md:5` 仍「P5~P6 规划中」；`docs/architecture/16-tlm-unit-subtopology-system-design.md:5` 仍把 `P5/P6` 列为未完成（P5 已于 2026-12-20 归档）。
10. **格式债**：`./scripts/build/format.sh --check` 报 44 文件待格式化，其中 TlmUnit 相关 13 个（`src/core/module_factory.cc`、`src/core/tlm_unit_packet_shell.cc`、`test/isolated/tlm_unit_payload_type_probe.cc`、`test/test_tlm_unit_{blueprint_contract,blueprint_registry,directional_cycle,json_assembly,kernel,leaf_shell_pilot,packet_plane,poc_topology,poc_verification,typical_modules}.cc`）；整仓检查有 31 个既有债文件；且 `scripts/build/format.sh:27-33` 不支持传文件列表。
11. **证据与索引沉淀**：`.rddf/reviews/cpptlm-tlm-unit-general-infrastructure-v25-mapping.md` 结论层（V25 映射 + M1~M6 变异证据 + ASan 基线）只做**索引/口径声明**指向 `docs/validation/…`（避免双真源）；`include/core/AGENTS.md` 缺指向两份新 guide（`docs/guide/TLM_UNIT_DEVELOPER_GUIDE.md` / `TLM_UNIT_EXAMPLES.md`）的指针。

## What Changes

### I1 · `TlmUnitPacketShell` 补 `do_reset`（P1）

- 覆写 `TlmUnitPacketShell::do_reset(const ResetConfig&)`（**须显式覆盖并同步 `include/core/AGENTS.md:60-61` + `openspec/specs/tlm-unit-assembly-surface/spec.md:351,353`（LEAF-SHELL-08）delta + `docs/architecture/19-…:158` 指针，见 D8**）：
  1. **按角色收口账本（D4）**：`TlmUnitPacketShell` 增**壳私有成员** `bool self_allocated_ = false;`（与 `aborted_handle_` 同模式，**不改 `ShellOutstanding` 槽结构/不改 codec 结构**）：`tick()` 在 decode 前判 `(inboundMode() == InboundMode::ingress && raw.handle == kInvalidHandle)`，命中时置位；`abort_request`/`do_reset` 清。`do_reset` 时若 `outstanding_` 有在途 handle：**仅 `self_allocated_ == true`（角色 1 根所有者）** 调 `cleanupRootSubtree(handle)`；`self_allocated_ == false`（角色 4，全局条目归上游）**不得** `remove`/`cleanupRootSubtree`，只清本地槽与队列。reset 是中止：**不**调 `complete_transaction`、不建 completed 墓碑（doc20 §4.4 迟到响应按 `Late` 排空不抛；全局水位 `next_issued_` 不重置）。
  2. `outstanding_.reset()`（`ShellOutstanding::reset()` 同时清 `last_completed_cmd_`）。
  3. `req_out_ad_.reset(); resp_in_ad_.reset();`（清壳内适配器挂起状态 —— `ShellInletPort::recvReq` 交付后原包已释放，`resp_in_ad_` 仍可能 `valid=true`）。
  4. 无条件排空 `req_in_->clearPending()` 与 `rsp_out_->clearPending()`（两侧都清，不只 "必要时"）。
  5. 末尾调 `TlmUnit::do_reset(config)`。
- **复位后迟到 leaf 响应（D5）**：`TlmUnitPacketShell` 增私有成员 `uint64_t aborted_handle_ = 0;`：`do_reset` 在 `outstanding_.reset()` 前取 `outstanding_.peek_request()->handle`（若有）写入 `aborted_handle_`；`tick()` ③ 在调 `complete_from_leaf` **之前** 取 `got = to_block(resp_in_ad_.data())`：若 `got.handle != kInvalidHandle && (got.handle == aborted_handle_ || classify_handle(tracker, got.handle) == HandleState::Late)` ⇒ `resp_in_ad_.consume()` 丢弃、**不触碰 `ShellOutstanding`**（即使已有新请求在途、`hier=false` 旧响应晚到也不会触发「回声不匹配任何在途通道」抛错；覆盖 role 4 上游持 `H_old` 仍在账本 = `InLedger` 的象限）。`got.handle == 0` 仍走 `complete_from_leaf` 既有「回声为 0 ⇒ 单在途按 I3 覆写、双在途抛歧义」语义（`tlm_unit_codec.hh:199-202,356-369`）。
- 新增只读观测 API（供测试/运维）：`bool hasOutstandingRequest() const { return !outstanding_.empty(); }`（`outstanding_` 目前私有，AC-1 不能直接断言）。
- 新用例矩阵：`hier=true/false` × 槽空/新请求在途 × 壳自建 handle（ingress）/ 上游持 handle（strict）——断言：`hasOutstandingRequest()` 状态、新外部请求可完成往返、`PacketPool::get().current_usage()` 与 `TransactionTracker::instance().ledger_size()` 回 **delta 基线**（用例开始记 base）；**上游持 handle 时单独 reset 壳不删上游账本**（role 4）；壳自建 handle（role 1）reset 后账本回基线；复位后迟到 leaf 响应被丢弃不抛。

### I2 · 端口排空 + 基类登记 + 清理 helper（P1）

- 给两个端口类增 `std::size_t clearPending()`：逐个 `PacketPool::get().release(p)` 并清队列；空队列返 0、重复调用幂等。**并加析构函数** `~TlmUnitPacketPortInitiator()` / `~TlmUnitPacketPortTarget()` 调 `clearPending()`（对齐 doc20 §4.4「及各端口析构」与 ADR-X.25 F-10 点名的 `inbound_` 泄漏面）。
- **端口排空实现采用 `PortManager` 只读 visitor（D1 推荐）**：
  - `port_manager.hh` 增模板方法 `template <class Fn> void forEachMirroredPort(Fn&& fn) const`：遍历 `upstream_map` 与 `downstream_map` 回调 `SimplePort*`（**非拥有/只读遍历，不作释放清单**；该文件既有注释只禁 delete/所有权操作，非释放性 `clearPending()` 不违其义；在注释处补充说明）。
  - `TlmUnit::do_reset`：`if (hasPortManager())` 遍历 `forEachMirroredPort`，`dynamic_cast` 到 `TlmUnitPacketPortInitiator` / `TlmUnitPacketPortTarget` 后调 `clearPending()`；再 `clearLocalTxns()`。
  - 覆盖面：所有经 `mirrorExisting*Port` 注册的端口（既有/未来子类、含 `poc::PocTlmUnit`、无需 helper 迁移）⇒ **单一契约口径**，不引入「helper 端口 vs 未用 helper」两级规则（**不采用**基类 typed 容器接管所有权，见 oracle 已排除替代方案）。
  - 未 mirror 的私有端口不参与 JSON 装配、不属外部端点面；其析构由端口 dtor 兜底。
- **`cleanupRootSubtree` 递归化**（D1 同批）：改为递归清理（带显式深度上限，如 `kMaxCleanupDepth=64`），覆盖 ≥3 层拆分树；补多层测试。
- **新增 `cleanupRootLocalTxns()` helper（C1 内，供 I3 使用）**：遍历本地表 active 条目，逐个 `cleanupRootSubtree(handle)` 后 `clearLocalTxns()`；仅根所有者（角色 2）可调用。
- `port_manager.hh` 的 mirror 寿命注释澄清（「寿命覆盖 PortManager 使用期；析构不解引用 map 指针」；现有派生成员先于 `SimObject::port_manager` 析构的相对次序不变）。
- doc20 §4.4 措辞对齐：「`TlmUnit` Packet 端口入向队列由基类 `do_reset` 经 `PortManager` 镜像端口统一排空」。

### I3 · 参考模块补 `do_reset`（P1）

- 各模块覆写 `do_reset`（末尾调 `TlmUnit::do_reset(config)`）；reset 语义 = **初始态**（D6 推荐）：
  - `MemoryUnit`：释放 `pending_` 全部 `Packet*` 并清 `pending_`；`mem_` 清空。
  - `MergerUnit` / `CrossbarUnit`：清 `route_`。
  - `SpontaneousCounterUnit` / `WriteThenReadUnit`：复位计数与状态机；在途 `beginSelfTxn` 的 handle 属根所有者账本，reset 调 `cleanupRootLocalTxns()`（I2，C1 内）清活跃本地条目；`WriteThenReadUnit::tick()` 响应处理加守卫：**仅当 `hasActiveLocalTxn(h)` 且 `saved_cmd`/`completion_ctx` 与当前阶段匹配** 才推进 `stage_`（防 reset 后旧写响应错推阶段）。
  - 所有参考模块端口入向队列经 `TlmUnit::do_reset`（I2 visitor）统一排空。
  - **`config.hierarchical == false` ⇒ 抛 `TlmUnitBoundaryError`**（参考模块仅支持整树复位，负例可机判；`hier=true` 正常清本单元状态并调基类）。
- **迟到守卫范围（D6 推荐）**：参考模块显式**限定整树 `hier=true` 复位**（不补 `guardIncomingRequest`——raw-packet 夹具的 handle 不在账本，strict 下会被判 `Unknown` 拒）；`MergerUnit`/`CrossbarUnit` 在 reset 后收到迟到响应仍按既有「无来源记录」fail-loud（demo 限制写明）；`MemoryUnit` 的延迟响应在 reset 时释放丢弃。
- 新用例：带延迟响应的 `MemoryUnit` 在途 reset → `PacketPool` delta 归零、过期响应不投递、后续新事务可通；`SpontaneousCounterUnit` / `WriteThenReadUnit` 在途 reset → ledger delta 归零；二次 reset 幂等；`[x25-typical]` 原 14 用例全绿；`WriteThenReadUnit` 旧响应不误推阶段。

### I4 · 端口声明 helper（C2 · 返回 `unique_ptr`，一行创建 + mirror）

```cpp
// include/core/tlm_unit.hh
std::unique_ptr<cpptlm::TlmUnitPacketPortTarget>
declarePacketTargetPort(const std::string& label);

std::unique_ptr<cpptlm::TlmUnitPacketPortInitiator>
declarePacketInitiatorPort(const std::string& label);                  // canonical 双向（推荐默认）

std::unique_ptr<cpptlm::TlmUnitPacketPortInitiator>
declarePacketInitiatorPort(const std::string& label, cpptlm::PacketDirection dir);  // legacy 单向
```

- 用法一行：`in_ = declarePacketTargetPort("pkt_in");` / `out_ = declarePacketInitiatorPort("pkt_out");`（成员类型仍 `std::unique_ptr<...>` **不变** ⇒ 壳 `externalRequestIn/Out()` 与示例各 `inPort()/outPort()` 的 `.get()`、`MergerUnit::drain_in(std::unique_ptr<...>&)` / `CrossbarUnit::drain_in/drain_out(std::unique_ptr<...>&)` 签名**无需改动**；`poc::` 与负例夹具零改动）。
- **重载无二义**：1 参 = canonical；2 参 = 显式 `PacketDirection` legacy（不设 `(label, CanonicalTag{})` 默认参数重载——`PacketDirection` 枚举 class 的 `{}` 会与 `CanonicalTag` 二义）。
- 内部：`make_unique`（port name = `getName() + "." + label`，`unit_name` 参数 = **`unitName()`** —— 对齐 `TlmUnitBoundaryError` 参数契约「装配路径」，构造期 parent 未挂载与 `getName()` 等值）→ `mirrorExisting{Upstream,Downstream}Port(label, raw)` → 返回 `unique_ptr`。**异常安全**：mirror 抛错（重复标签/含点）时 `unique_ptr` 析构释放端口、map 未被写入 ⇒ 无残留；mirror 成功后调用方接管。**显式拒空标签**（`mirrorExisting*Port` 对空标签静默跳过，helper 须抛错）。
- **仅构造期调用**（`on_assembled()` 内调用在装配失败重跑时会撞重复标签）。
- **模式迁移对照表**（不许静默把 legacy 变 canonical）：
  | 现有写法 | helper 写法 |
  |---|---|
  | `TlmUnitPacketPortInitiator(..., CanonicalTag{})` | `declarePacketInitiatorPort(label)` |
  | `TlmUnitPacketPortInitiator(..., PacketDirection::Request/Response)`（壳 `rsp_out_`=Response、`test_packet_plane.cc:66`=Request） | `declarePacketInitiatorPort(label, PacketDirection::…)` |
  | `TlmUnitPacketPortTarget(...)` | `declarePacketTargetPort(label)` |
- 不自动 `registerLogicEdge`（逻辑边仍由模块显式登记）；`add*Port` 禁令不受影响（命名 `declare*`）；旧构造保持可用。
- 迁移范围：`src/core/tlm_unit_packet_shell.cc:86-90` · `examples/tlm_unit_modules/tlm_unit_typical_modules.hh`（8 模块）· 两份 guide 最小骨架代码；测试夹具可逐步迁移（不强制）。
- 新单测：helper 创建端口可被 JSON 连接；canonical/legacy 两模式分别入图；空标签在 `declare*` 调用期抛；重复标签/含点标签在 `declare*` 调用期按 `PortManager` 原文案硬错误；纯数字标签错误发生在 JSON 连接解析期（既有行为）；**抛错后 PortManager map 无残留**；未迁移夹具/`poc::` 编译+回归通过；`--list-types --json count==65` 且 `bash scripts/test/config_type_registration_check.sh` 通过。

### I5 · `beginSelfTxn` 对齐 payload 类型注册检查（C3）

- 调整 `TlmUnit::beginSelfTxn` 顺序并补校验：
  1. **先校验**：`type_id > kMaxTypeId` 在 `uint16_t` 入参上 fail-loud（`validate_block` 内的 `validate_type_id` 对 `uint8_t` 是同义反复，必须在 `static_cast<uint8_t>` 前判，`include/core/txn_block.hh:80-87`）；`require_registered_payload_type`（`tlm_unit_codec.hh:57-63`）在 **`tracker.allocate_handle()` 之前** 调用 ⇒ 失败时**不消耗 handle、不推进 `next_issued_`、不污染账本**；
  2. 再 `allocate_handle()` + `validate_block` + `upsert` + `beginLocalTxn`；若 `beginLocalTxn` 抛错（如 handle 碰撞）`try/catch` 回滚 `tracker.remove(handle)`。
- **注册 id 获取（钉死顺序，防 A-7 容量陷阱）**：`payload_type_registry` 进程级无 reset、`test/test_tlm_unit_kernel.cc:642-672`（A-7）会填满 256 容量 ⇒ 参考模块/测试**必须用匿名命名空间非 inline 静态 registrar 在 main 前注册**并取 id（沿用 `test/test_tlm_unit_packet_plane.cc:41-52` / `test/test_tlm_unit_kernel.cc:52-57` 模式；`inline const` 可被推迟初始化）；**不得硬编码 1/7**。全部替换点：`test/test_tlm_unit_json_assembly.cc:2099,2636-2637,2801-2802` · `test/test_tlm_unit_typical_modules.cc:486-487` · `examples/tlm_unit_modules/tlm_unit_typical_modules.hh:354,422`（`SpontaneousCounterUnit`/`WriteThenReadUnit`）· `docs/guide/TLM_UNIT_DEVELOPER_GUIDE.md:143`（示例代码同步）。
- **负例落点**：AC-5「未注册 `type_id` 调 `beginSelfTxn` fail-loud」在主二进制 `cpptlm_tests` 中不可确定性构造（A-7 跑完后 0..255 全注册）⇒ 移入独立进程探针 `test/isolated/tlm_unit_payload_type_probe.cc`（`test/CMakeLists.txt:52-66` 专为此设）；主二进制只测 `type_id > 255` fail-loud。
- 验收：未注册 `type_id` fail-loud 且 handle 水位/账本零变化（isolated probe）；`type_id > 255` fail-loud（主二进制）；`register_type(name)` 返回 id 改造后 `[x25-typical]` 与 `[tlm_unit]` 全绿；同进程先跑 `[registry]` 再跑 `[x25-typical]` 及 `--order rand` 抽查通过。
- 基类 `cleanupRootLocalTxns()` 已在 C1/I2 新增（I3 使用），**不在 I5**。

### I6 · `MemoryUnit` 参考实现 fail-loud 化（C3）

- **只保留 fail-loud 一种设计**（删「或注释说明」备选）：显式校验 `CMD_READ` / `CMD_WRITE`（否则抛 `TlmUnitBoundaryError`）；`block.len == 0 || block.len > 8` fail-loud；**入口先接管 `PacketReleaseGuard`**（异常路径也释放 `req`）；负例断言 `CMD_INVALID`、`len==0`、`len>8` 且 **`PacketPool` delta 回基线**。
- **`pending_` 先摘后发**：到期的延迟响应先从 `pending_` 取出再 `in_->send(rsp)`（send 抛错不会留已释放指针 ⇒ 后续 reset 不 double-free）。

### I7 · 小项清理（C3）

- 「单 outstanding 违例」文案抽常量并**按通道参数化**（REQ/RSP，保持既有消息文本不变，避免把 RSP 文案改错；常量放 `tlm_unit_codec.hh`）。
- `ShellOutstanding::reset()` 清 `last_completed_cmd_`（随 I1 一起）。
- `TlmUnitPacketPort*::send` 去重移出本提案（可选微清理，移 backlog）。

### I8 · `tlm-unit-packet-plane` 主 spec 收敛（C4）

- 把 `tlm-unit-packet-port`（`:22`，966 字符）与 `tlm-unit-assembly-cycle-detection`（`:116`，1082 字符）的细则/边界例移到 scenarios 或拆条；保留全部 SHALL 语义（逐条 SHALL 列表比对，不删减）。
- 验收（去脆弱化）：`openspec validate tlm-unit-packet-plane --type spec --strict --json` → `valid=true`；**failed-spec 集合差集恰为 `{tlm-unit-packet-plane}`**（不写死 57→56 计数）；**C1 delta 合并后主 spec 无新增 >500 字符 requirement**（`test/CMakeLists.txt:438-440` 指出 `validate <change>` 不查 MODIFIED 长度，须在合并后校验主 spec）。

### I9 · ADR / 架构文档状态同步（C4，需用户裁决）

- `docs/adr/ADR-X.25-…` Status 仍 `Proposed` → **需用户裁决（D2）**：转 `Accepted`（核对 `.rddf/reviews/ADR-X.25.md` 审稿记录指针齐全后，`scripts/docs/gen_adr_index.py` 重生成 README 状态行），或追加 `## Status Update` 记录实施/归档证据（不改决策正文）。
- `docs/architecture/15-…:5`、「`16-…:5`」状态行同步（只改状态词，不动设计正文；P5 已归档）。独立提交。

### I10 · 格式债（C4）

- 独立 format-only 提交：对 TlmUnit 相关 13 个文件用 `clang-format -style=file` 逐文件执行（`scripts/build/format.sh:27-33` 不支持传文件列表）；**判据**：在该独立 format commit 上用 `git show --name-only --format= <commit>` 恰为这 13 个文件；C1/C2 触碰的 `.hh` 文件不新增格式告警。不以整仓 `format.sh --check` 充当通过条件（31 个既有债不在本项范围）。

### I11 · 证据与索引沉淀（C4）

- `docs/validation/2026-12-20-tlm-unit-v25-verification.md` **只做索引 + 结论口径声明**（链接 `.rddf/reviews/cpptlm-tlm-unit-general-infrastructure-v25-mapping.md` 与 doc20 §8，不复制判据/证据全文 ⇒ 避免双真源；明确证据真源 = `.rddf/reviews/...`）。
- `include/core/AGENTS.md` 增加指向 `docs/guide/TLM_UNIT_DEVELOPER_GUIDE.md` 与 `TLM_UNIT_EXAMPLES.md` 的指针；同步登记 `docs/validation/README.md`、`docs/README.md` 计数。独立提交。

### I12 · 移出本提案（backlog）

- `TlmUnit::tick()` 子模块排序缓存（无性能预算/判据，引入缓存失效风险）· 端口队列深度/本地表 active 探针 → 记 backlog，不进本提案。

## 建议拆分（4 个 change）

| change | 内容 | 关键耦合/前置 |
|---|---|---|
| **C1** `cpptlm-tlm-unit-reset` | I1 · I2 · I3（含 C1 `cleanupRootLocalTxns()`；含 delta：`tlm-unit-assembly-surface` LEAF-SHELL-08 修订 + `tlm-unit-packet-plane` reset/排空语义） | 改 `tlm_unit.hh` / `port_manager.hh` / 端口头 / shell / 参考模块；需 `include/core/AGENTS.md:60-61` + doc19:158 同步（D8） |
| **C2** `cpptlm-tlm-unit-port-helper` | I4（返回 `unique_ptr` 的 helper + 壳/示例/guide 迁移 + 单测） | 依赖 C1 的 `clearPending`/端口排空约定；可独立 revert |
| **C3** `cpptlm-tlm-unit-consistency` | I5 · I6 · I7（含 isolated probe、静态 registrar、guide 示例修正） | I5 依赖 C1 的 `cleanupRootLocalTxns`（已入 C1，无倒置）；I6 依赖 I7 文案常量可同批 |
| **C4** `cpptlm-tlm-unit-spec-doc-hygiene` | I8 · I9 · I10 · I11（各自独立提交；I9 依赖 D2 用户裁决） | 文档/格式/治理，不混功能 commit |

（不使用 `rdd-quick`——C1~C3 涉及公共 API 与契约文档。）

## Capabilities

- 复位语义完整：基类经 `PortManager` 镜像遍历统一排空所有 TlmUnit Packet 端口队列（覆盖既有/未来子类），壳/参考模块/端口析构兜底，在途事务复位不卡死、不泄漏、不留过期响应；账本按角色收口（不误删上游条目）、包池回 delta 基线。
- 端口声明样板合并：`declarePacket*Port` 一行完成创建 + mirror 并返回 `unique_ptr`，成员类型不变，语义/校验/负例夹具能力不变。
- 一致性收口：`beginSelfTxn` 类型注册对称且失败零副作用、`MemoryUnit` fail-loud、文案单源。
- 规格/文档收口：`tlm-unit-packet-plane` spec strict valid；LEAF-SHELL-08 delta 与代码一致；ADR-X.25 与 doc15/doc16 状态同步；TlmUnit 相关格式清零；V25 证据索引入 `docs/validation/`（单真源）。

## Impact

- **受影响面**：`include/core/tlm_unit.hh` · `include/core/port_manager.hh`（只读 visitor + 注释）· `include/core/tlm_unit_packet_port.hh` · `include/core/tlm_unit_codec.hh`（`ShellOutstanding::reset()` + 文案常量）· `include/core/tlm_unit_packet_shell.hh` · `src/core/tlm_unit_packet_shell.cc` · `examples/tlm_unit_modules/tlm_unit_typical_modules.hh` · `test/isolated/tlm_unit_payload_type_probe.cc` · 相关测试与两份 guide · `include/core/AGENTS.md` · `openspec/specs/tlm-unit-{assembly-surface,packet-plane}/spec.md`（C1 delta 合并）· 文档状态行。
- **零回归面**：`[tlm_unit]` 既有 **250 cases / 2501 assertions** 基线全绿（新增用例另计）· `[pcie]` · `[cep]` · `[dgpu_soc_timing]` · `[simmodule],[chstream],[phase6]` 全绿；Debug+ASan（`~[vram_ctrl]`）不新增错误（LSan ≤ 基线）；`--list-types` 保持 65；冻结面 4 头 / 23 ABI / `TxnBlock` 8 字段零 diff；codec 身份字段语义不变（允许 `ShellOutstanding::reset()` 与文案常量改动）。
- **风险/回滚**：低；各 change 独立可 revert。C1 涉及契约 delta（LEAF-SHELL-08 修订）需评审确认；I9 的 ADR 状态转换需用户裁决（D2）；I5 的 payload 类型注册顺序/容量依赖由静态 registrar 规避（D7）。

## Acceptance

- [x] **AC-1（I1 shell reset，含矩阵）**：`hier=true/false` × 槽空/新请求在途 × 壳自建 handle（ingress）/ 上游持 handle（strict）四类组合覆盖：reset 后 `hasOutstandingRequest()==false`；新外部请求可完成往返；`PacketPool::get().current_usage()` 与 `TransactionTracker::instance().ledger_size()` 回 **delta 基线**；**上游持 handle 时单独 reset 壳不删上游账本**；壳自建 handle（role 1）reset 后账本回基线且不建 completed 墓碑/不重置 `next_issued_`；`req_out_ad_`/`resp_in_ad_` 已清；复位后迟到 leaf 响应（`got.handle != 0 && (got.handle == aborted_handle_ || classify_handle==Late)`）即使在新请求在途也被丢弃不抛；**含 role 4 × `hier=false` × 上游仍持 `H_old` 在账本（`InLedger`）象限**；`hier=false` 旧响应晚到不触发「回声不匹配」。
- [x] **AC-2（I2 端口排空 + `PortManager` visitor + 清理 helper）**：`TlmUnitPacketPort{Initiator,Target}::clearPending()` 释放队列内全部 Packet、返回释放数；空队列返 0、重复调用幂等；端口析构调用 `clearPending()`（投递后析构 → `PacketPool` 回基线）；`PortManager::forEachMirroredPort` 遍历 upstream/downstream map 回调（只读/不释放所有权）；`TlmUnit::do_reset` 对镜像的 TlmUnit Packet 端口统一 `clearPending()`（对既有/未用 helper 子类含 `poc::` 生效，零迁移）；`cleanupRootSubtree` 覆盖 ≥3 层拆分树（递归 + 深度上限，测试验证无幽灵项）；`cleanupRootLocalTxns()` 清活跃本地条目并回基线；`port_manager.hh` 注释澄清（不改行为）。
- [x] **AC-3（I3 参考模块 do_reset）**：`MemoryUnit` 在途延迟响应 reset 后不泄漏、不投递过期响应（`PacketPool` delta 归零）；`MergerUnit`/`CrossbarUnit` `route_` 清空；`SpontaneousCounterUnit`/`WriteThenReadUnit` 状态复位且**在途 handle 清理**（`ledger_size()` delta 归零）；`WriteThenReadUnit` 旧响应不误推阶段；二次 reset 幂等；**参考模块 `reset(ResetConfig(/*hier=*/false))` 抛 `TlmUnitBoundaryError`**（负例机判）且 `hier=true` 正常清本单元状态；`[x25-typical]` 原 14 用例全绿；参考模块 reset 限定整树 `hier=true` 已写入注释/guide。
- [x] **AC-4（I4 helper）**：三重载可用、无二义、返回 `unique_ptr`；`in_ = declarePacketTargetPort("pkt_in")` 一行用法；空标签在 `declare*` 调用期抛；重复/含点标签在 `declare*` 调用期按原文案硬错误；**抛错后 PortManager map 无残留**；helper 创建的端口可被 JSON 连接；纯数字标签错误保持在 JSON 连接解析期（既有行为）；壳/示例/guide 已迁移且旧构造仍可用（`MissingDirectionTag`/`BothModesTag`/`poc::`/未迁移夹具零改动编译通过）；`--list-types --json count==65` 且 `bash scripts/test/config_type_registration_check.sh` 通过。
- [x] **AC-5（I5+I6+I7）**：未注册 `type_id` 调 `beginSelfTxn` fail-loud（**isolated probe `test/isolated/tlm_unit_payload_type_probe.cc`**）且 `next_issued()` 与账本零变化；`type_id > 255` fail-loud（主二进制）；`beginLocalTxn` 抛错时回滚账本；参考模块与测试改用 main 前非 inline 静态 registrar 取的 id（无硬编码 1/7，含 guide 示例）；`[x25-typical]` 与 `[tlm_unit]` 全绿，同进程先 `[registry]` 后 `[x25-typical]` 及 `--order rand` 抽查通过；`MemoryUnit` 对 `CMD_INVALID`、`len==0`、`len>8` fail-loud 且负例 `PacketPool` delta 回基线；`pending_` 先摘后发；单 outstanding 常量 REQ/RSP 原文本不变。
- [x] **AC-6（I8 spec，去脆弱化）**：`openspec validate tlm-unit-packet-plane --type spec --strict --json` → `valid=true`；**failed-spec 集合差集恰为 `{tlm-unit-packet-plane}`**（无新增失败 spec）；改动前后 SHALL 条目逐条比对无删减；C1 delta 合并后主 spec 无新增 >500 字符 requirement。
- [x] **AC-7（I9 + D8 文档/规格同步）**：ADR-X.25 Status 已裁决并同步（Accepted → `scripts/docs/gen_adr_index.py`；或 `## Status Update`），审稿记录指针（`.rddf/reviews/ADR-X.25.md`）在位；`docs/architecture/15-…`/`16-…` 状态行与归档现状一致（独立提交）；`include/core/AGENTS.md:60-61`、`docs/architecture/19-…:158`、`openspec/specs/tlm-unit-assembly-surface/spec.md`（LEAF-SHELL-08 delta）与 C1 行为一致。
- [x] **AC-8（I10+I11 卫生）**：独立 format commit 上 `git show --name-only --format= <commit>` 恰为 TlmUnit 相关 13 个文件（`clang-format -style=file` 逐文件；不以整仓 `format.sh --check` 为判据）；C1/C2 触碰的 `.hh` 不新增格式告警；`docs/validation/2026-12-20-tlm-unit-v25-verification.md` 只做索引（单真源声明）；`docs/validation/README.md` 与 `docs/README.md` 计数同步；`include/core/AGENTS.md` 含两份 guide 指针；`bash scripts/test/docs_index_consistency_check.sh`、`bash scripts/test/docs_sync_check.sh --strict`、`bash scripts/test/markdown_link_check.sh` 全过。
- [x] **AC-9（横向零回归）**：`[tlm_unit]`（既有 250 cases / 2501 assertions 基线全绿，新增用例单独计数，失败 0）、`[pcie]`、`[cep]`、`[dgpu_soc_timing]`、`[simmodule],[chstream],[phase6]` 全绿；Debug+ASan：`ASAN_OPTIONS=detect_leaks=1 ./build-asan/bin/cpptlm_tests "~[vram_ctrl]"` 无 `ERROR: AddressSanitizer`、`port_manager.hh` 帧 0，LSan **≤** `.rddf/reviews/cpptlm-tlm-unit-general-infrastructure-v25-mapping.md` §4 基线（`261066 byte(s) leaked in 1667 allocation(s)`，不要求逐字节相等）；冻结面零 diff 清单：`include/abi/cpptlm_emulator.h` · `include/tlm/gpu/pcie_endpoint_tlm.h` · `include/bundles/pcie_bundles_tlm.hh` · `include/tlm/gpu/pcie_display_device.hh`（`git diff --exit-code`），`TxnBlock` 8 字段不变，`tlm_unit_codec.hh` 身份字段/语义不变（允许 `ShellOutstanding::reset()` 与文案常量改动）；`./build/bin/cpptlm_sim --list-types --json` count==65。

**状态跟踪**：C1 `reset`（2026-12-21 归档，AC-1~AC-5 PASS）· C2 `port-helper`（2026-12-21 归档，AC-1~AC-2 PASS）· C3 `consistency`（2026-12-22 归档，AC-1~AC-2 PASS）· C4 `spec-doc-hygiene`（2026-12-22 归档，AC-1~AC-4 PASS）。**AC-1~AC-9 已于 2026-12-22 由 planner 按各 change 验收报告回填勾选**；I12 未纳入本批（backlog，见 `.rddf/improvement-suggestions.md` 2026-12-22 节）。

## 用户裁决（2026-12-21 · D1~D8 全部按推荐）

> **授权人**：`user` · **批准形式**：用户指令「D1~D8 按你推荐裁决，切planner推进实施」—— D1~D8 全部采纳「推荐」列，并授权 planner 拆分/登记（⛔ 非代签）。**落点三处**：本节 + 各 change improvement `状态:` 行 + `.rddf/state/.planner-handoff.json::proposals_ready`；拆分规格见 `.rddf/roadmap/tlm-unit-hardening-change-split.md`。


| 编号 | 裁决项 | 推荐 |
|---|---|---|
| D1 | 端口排空实现：`PortManager::forEachMirroredPort` 只读 visitor（覆盖全子类、零所有权迁移、单一契约口径）/ 基类 typed `unique_ptr` 容器接管所有权（需两级契约 + 补异常次序） | **visitor**（oracle 推荐的替代方案；提案已按此改） |
| D2 | `ADR-X.25` Status：转 `Accepted` / 只加 `## Status Update` | 转 Accepted（核对 `.rddf/reviews/ADR-X.25.md` 审稿指针齐全后） |
| D3 | I6 参考模块是否升级 fail-loud（`MemoryUnit` cmd/len 严格校验 + 负例池基线） | 接受 |
| D4 | 壳 reset 账本收口：按角色（仅 `inboundMode()==ingress && raw.handle==0` 的壳自建 handle 由壳 `cleanupRootSubtree`；strict / 上游非零 handle 只清本地槽、不删全局账本） | 按角色（四角色互斥，契约 §4.2） |
| D5 | 壳 `hier=false` 迟到 leaf 响应（即使新请求在途）：按 `got.handle == aborted_handle_ \|\| classify_handle==Late` 丢弃不抛 / 按回声不匹配抛 | 按 `aborted_handle_` + `Late` 丢弃（覆盖 role 4 上游持 `H_old` 仍在账本例；置 `tick()` ③ `complete_from_leaf` 之前） |
| D6 | 参考模块 reset 语义 + 迟到守卫：reset = 初始态（`mem_` 清空、计数/状态复位、`WriteThenRead`/`SpontaneousCounter` 复位后会在后续 tick 重新发起）；**仅支持整树复位**（`do_reset` 收到 `config.hierarchical == false` ⇒ 抛 `TlmUnitBoundaryError`，可机判；不补 `guardIncomingRequest`，保留 raw-packet 夹具兼容）；`WriteThenReadUnit` 响应处理加 `saved_cmd`/`hasActiveLocalTxn` 阶段守卫；`MemoryUnit` reset 释放 pending_ | 采用该组合（若要支持单独 reset 的迟到排空需另立：先让夹具 handle 进账本） |
| D7 | `beginSelfTxn` 对 `type_id > 255`：fail-loud / 保持静默截断 | **fail-loud**（当前 `static_cast<uint8_t>` 静默截断） |
| D8 | 覆写 `TlmUnitPacketShell::do_reset` 会推翻三处既有文字：`include/core/AGENTS.md:60-61`（P5「壳不单独写 `do_reset`」）、`openspec/specs/tlm-unit-assembly-surface/spec.md:351,353`（LEAF-SHELL-08「不补 `do_reset` / codec 零 diff / `ShellOutstanding` 零改动」）、`docs/architecture/19-…:158` | 接受覆写并同步三处（含 C1 delta spec）；属契约修复，不是新偏离 |

## metis 结论

> **metis 1 轮（2026-12-21 · builder 起草后）**—— 已逐条处置：P0×7 全采纳；P1×5 全采纳（补 D3~D7、I2/I3/I4 细则、AC 命令化）；P2×5 采纳（削 I12、I11 单真源、I7 收敛、I6 单设计、文档/格式独立提交）。核心改动已回填 I1~I11 / AC / D 表。
>
> P0 摘录与落点：
> 1. AC-9 codec 条款自相矛盾 → 已改为「身份字段语义不变，允许 `ShellOutstanding::reset()` 与文案常量」（AC-9 / Out of Scope）。
> 2. AC-1 核心漏洞 → 已补只读观测 API、reset 账本处理（经 oracle 修正为按角色收口）、复位后迟到 leaf 响应丢弃路径、delta 基线断言（I1 / AC-1）。
> 3. I2 依赖/类型问题 → `SimplePort` 无 `clearPending`；经 oracle 建议改为 `PortManager` 只读 visitor（全文已改）；补端口析构 `clearPending`；`port_manager.hh` 寿命注释澄清（I2 / AC-2）。
> 4. I5 重写 → 校验前置于 `allocate_handle()`、`type_id>255` fail-loud、测试/参考模块改用 `register_type(name)` 返回 id（I5 / AC-5 / D7）。
> 5. 拆 change 与删 `rdd-quick` 备选 → 拆 C1/C2/C3（经 oracle 细化为 C1~C4；`rdd-quick` 不再作为备选）（§建议拆分）。
> 6. I9/AGENTS 冲突显式化 → `include/core/AGENTS.md:60-61` 列入 I1 同步项（AC-1 / D8）。
> 7. AC-8 格式判据修正 → 改为逐文件/限定路径 diff，不用整仓 `format.sh --check`（I10 / AC-8）。
>
> P1 摘录：D3~D8 新增裁决项；I2 兼容口径写实；I3 补端口队列排空 + 在途账本清理 + 二次 reset 幂等；I4 补异常安全次序/模式迁移对照/重载二义消除/`unit_name` 口径/未迁移夹具零改动；AC 补命令（`--list-types --json count==65`、`config_type_registration_check.sh`、冻结面文件清单、docs 三闸脚本全路径与参数、ASan 基线对照）。
>
> P2 摘录：I12 移出本提案进 backlog；I11 改为 docs/validation 仅索引不复制（单真源）；I7 收敛为文案常量 + `reset` 清 `last_completed_cmd_`（`send` 去重移 backlog）；I6 删「或注释」兜底只保留 fail-loud；I9/I10/I11 各自独立提交。

## oracle 审查

> **oracle 1 轮（2026-12-21）判定: REJECT**（方向与问题诊断成立，但存在 Blocker×2 + Major×4 需修订后复审）。本稿已按 oracle 建议逐条修订（见下），修订后已请 oracle 闭合复审。

- **Blocker 1（壳 reset 账本越权）**：原稿 I1 无条件 `tracker.remove(handle)` 与四角色互斥冲突；已改为 `self_allocated = (inboundMode()==ingress && raw.handle==0)` 按角色收口（role 1 才 `cleanupRootSubtree`，role 4 只清本地槽）；`cleanupRootSubtree` 递归化；补 `req_out_ad_`/`resp_in_ad_` reset；补 `hier=false` 旧响应晚到按 `Late` 丢弃（`complete_from_leaf` 前判）。
- **Blocker 2（I5 注册顺序/负例不可判）**：已钉死「main 前非 inline 静态 registrar 取 id」、全部硬编码 1/7 替换点、未注册 `type_id` 负例移入 `test/isolated/tlm_unit_payload_type_probe.cc`、`validate_type_id` 在 `uint16_t` 入参 `static_cast` 前判、`beginSelfTxn` 校验前置到 `allocate_handle` 前并加 `upsert→beginLocalTxn` 抛错回滚。
- **Major 1（I4 次序/迁移点/空标签）**：已改为 helper 返回 `unique_ptr`（先建端口 → mirror → 返回；异常不残留；空标签显式抛）；成员类型不变 ⇒ 无需改 `.get()` 与 `drain_in(unique_ptr&)` 签名；`unit_name` 用 `unitName()`；限定构造期调用。
- **Major 2（两级 reset 契约）**：已按 oracle 推荐改为 `PortManager::forEachMirroredPort` 只读 visitor，`TlmUnit::do_reset` 统一排空所有镜像 TlmUnit Packet 端口（覆盖既有/未来子类含 `poc`），无两级契约、无所有权迁移。
- **Major 3（参考模块 reset 新失败面）**：`MemoryUnit` 加 `PacketReleaseGuard` + `pending_` 先摘后发；`WriteThenReadUnit` 加阶段守卫；`MergerUnit`/`CrossbarUnit` 不补 guard、显式限定整树 `hier=true` 复位（D6）；AC-5 负例池基线。
- **Major 4（规格冲突/拆分倒置/AC 脆弱）**：补 `openspec/specs/tlm-unit-assembly-surface/spec.md:351,353`（LEAF-SHELL-08）delta 与 `docs/architecture/19-…:158` 同步（D8/AC-7）；`cleanupRootLocalTxns()` 移入 C1（I2），消除 C1→C2 倒置；AC-6 改为 failed-spec 集合差集 + 合并后 >500 检查；AC-8 改为独立 format commit 的 `git show --name-only` + `clang-format -style=file`；AC-9 LSan 改 `≤` 基线。
- **已排除替代方案确认**：mirror 塞进端口构造 / 纯文档收窄 / 基类统一清所有 active 本地条目 / 壳无条件 remove / payload registry 加 reset —— 维持否决；`PortManager` visitor 为本轮新采纳方案。
- **拆分调整**：C1 = I1~I3（reset 完整，含 delta/helper）· C2 = I4 · C3 = I5~I7 · C4 = I8~I11。

> **oracle 闭合复审（第 2 轮 · 2026-12-21）**：Blocker 2 + Major 1~4 均判**闭合**；仅 Blocker 1 残余（role 4 × `hier=false` 下 `H_old` 仍在账本 = `InLedger` 而非 `Late`，`classify_handle` 先查 `contains` 再判 `Late`）→ 按 oracle 方案 ① 增 `uint64_t aborted_handle_ = 0;`（`do_reset` 记被中止 handle；`tick()` ③ 丢弃条件 `got.handle == aborted_handle_ || classify_handle==Late`）并回填 I1 / D5 / AC-1（已修订）；另修正「C1/C2 delta」笔误。无未闭合 Blocker → 转 critic 审查。

## critic 审查

> **critic 1 轮（2026-12-21 · profile=plan）判定: REJECT**（`mergeable: no`，`scope_exceeded: false`）—— 1 BLOCKER + 2 SHOULD_FIX + 2 NITS。已逐条修订：
>
> - **BLOCKER（`self_allocated` 与 codec 白名单矛盾）**：已改为**壳私有成员** `bool self_allocated_ = false;`（与 `aborted_handle_` 同模式：`tick()` decode 前命中 `ingress && raw.handle==0` 时置位，`abort_request`/`do_reset` 清；不改 `ShellOutstanding` 槽结构/不改 codec 结构，白名单维持「仅 `ShellOutstanding::reset()` 与文案常量」）。
> - **SHOULD_FIX 1（C1 packet-plane delta 过粗）**：C1 delta 已显式列入 D5 丢弃判据（`got.handle == aborted_handle_ || classify_handle==Late ⇒ 丢弃不抛`）及其与 ADR-X.25 D25-3「未知响应 fail-loud」的衔接边界。
> - **SHOULD_FIX 2（D6 整树复位无机判行为）**：已落契约 —— 参考模块 `do_reset` 收到 `config.hierarchical == false` ⇒ 抛 `TlmUnitBoundaryError`（负例可机判，AC-3 已补）；`hier=true` 正常清本单元状态并调基类。
> - **NITS**：`got.handle==0` 措辞改为「回声为 0 ⇒ 单在途按 I3 覆写、双在途抛歧义（`tlm_unit_codec.hh:199-202,356-369`）」；`phase: phase-1` 沿用既有主题标签已加一行口径说明（非阶段复活）。
>
> **critic 第 2 轮闭合复审（2026-12-21 · profile 继承第 1 轮：plan）判定: APPROVE**（`mergeable: yes`，`scope_exceeded: false`）：
> - 上轮 BLOCKER **闭合**（`self_allocated_` 为壳私有成员、显式「不改 `ShellOutstanding` 槽结构/不改 codec 结构」；Out-of-Scope 与 AC-9 codec 白名单维持一致）。
> - 本轮 diff 未引入新 BLOCKER：SHOULD_FIX 1（C1 packet-plane delta 显式列入 D5 丢弃判据 + D25-3 衔接边界）闭合；SHOULD_FIX 2（`config.hierarchical == false` ⇒ 抛 `TlmUnitBoundaryError` 可机判，AC-3 负例断言）闭合；NITS 仅文档措辞。
>
> 评审链汇总：metis 1 轮（P0×7 / P1×5 / P2×5 全部处置）→ oracle 1 轮 REJECT（Blocker×2 + Major×4）→ oracle 闭合复审：Blocker 1 残余（role 4 × hier=false × `InLedger`）按 `aborted_handle_` 方案 ① 修订，Blocker 2 + Major 1~4 闭合 → critic 1 轮 REJECT（1 BLOCKER + 2 SHOULD_FIX + 2 NITS）→ critic 第 2 轮 APPROVE。
