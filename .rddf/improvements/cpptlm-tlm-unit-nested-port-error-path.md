---
name: cpptlm-tlm-unit-nested-port-error-path
priority: P1
phase: phase-1
category: governance
type: chore
主题: 通用基础架构 (事务/错误/复位/拓扑/metrics) v1.2 治理完成
依赖:
- ADR-X.20
- ADR-X.21
- objective-tlm-unit-audit-closeout
来源: 2026-12-22 TlmUnit 全量审计残余 D1；objective `.rddf/roadmap/objectives/obj-tlm-unit-audit-closeout.md`
  §1 / §5 row 2（CL-2）
生成时间: 2026-12-23
状态: "✅ **已完成并归档**（2026-12-23 归档） · 原记录：✅ **已批准**（2026-12-23 user 批准；metis 1 轮已回填；待 builder P0 生成 proposal）"
roadmap_ref:
  project_id: 通用基础架构 (事务/错误/复位/拓扑/metrics) v1.2 治理完成
  phase: phase-1
---

# cpptlm-tlm-unit-nested-port-error-path

**主题**: 通用基础架构 (事务/错误/复位/拓扑/metrics) v1.2 治理完成

## 架构依据

- 决策真源：`docs/adr/ADR-X.20-tlm-unit-transaction-kernel.md`（Accepted；D2「边界 fail-loud」）· `docs/adr/ADR-X.21-tlm-unit-packet-plane-contract.md`（Accepted；D6 发送失败 fail-loud）。
- 契约依据（**不构成新契约语义**）：`include/core/tlm_unit_error.hh:18-22` 参数契约 `@param unit_name 违例单元名（装配路径）` + 统一消息模板 `"[TlmUnit:<name>] <what>"`；`openspec/specs/tlm-unit-kernel/spec.md:49-53`（`Requirement: tlm-unit-boundary-fail-loud`）声明同一模板与「`<name>` 取装配路径（同名单元不失效）」（该句主语是边界解码口 —— 端口层是同一模板同一参数契约的**既有实现偏差回归对齐**，本 change **不改契约语义**，非 `design_drift`）。
- 审计来源：2026-12-22 TlmUnit 全量审计残余 D1（`obj-tlm-unit-audit-closeout.md` §1 D1 / §5 row 2；§9.2 G1）。
- G1 探针证据（2026-12-23，`obj-tlm-unit-audit-closeout.md` §10 主推荐段登记）：嵌套 `box.inner` 的端口错误报 `[TlmUnit:inner] ...` / `error.unitName()=inner`，而 `TlmUnit::unitName()` 动态返回 `box.inner`；builder 须把探针命令/输出随 verify 报告留档（可复跑）。
- 先例：同名单元装配路径测试 `test/test_tlm_unit_kernel.cc:571-590`（`A-5/A-18③: 同名单元的错误取装配路径`）；消息模板测试 `:562-566`（`A-5`）；偏差登记出现处 `include/poc/poc_unit.hh:187-188`（`unit_name` 构造期冻结 ⇒ 丢父链，见 handoff §11#3）。

## 范围

**In Scope**（D1）：

- **D1（端口层错误名取装配路径）**：`include/core/tlm_unit_packet_port.hh` 的 `TlmUnitPacketPortInitiator` / `TlmUnitPacketPortTarget` 目前在构造期缓存字符串 `unit_name_`（由 `TlmUnit::declarePacketTargetPort` / `declarePacketInitiatorPort` 传 `unitName()`，或由直接构造方传名）。装配期端口构造**早于** `ModuleFactory` Step 4.6 `add_child` 建立父链（`src/core/module_factory.cc:745-764`）⇒ 嵌套单元的 `unit_name_` 快照只含**局部名**，端口层错误消息 `[TlmUnit:<name>] ...` 与 `error.unitName()` 违反 `tlm_unit_error.hh:19` 的参数契约。
  **已定方案**：
  - 两个端口类各自提供**私有**名称解析 helper（⛔ 不新增公共 API；⛔ 不引入共享基类/新 header/std::function）：错误路径 `owner_ != nullptr ? owner_->getStableId() : unit_name_`（`SimObject::getStableId()`，`include/core/sim_object.hh:247-256`，既有 const 成员，非新增 API）；
  - **优先级语义写入头注释**：`owner_ != nullptr` ⇒ 以 `owner_->getStableId()` 为准（`unit_name_` 被忽略）；`unit_name_` **仅** `owner_ == nullptr` 时 fallback；`owner_` 须传端口所属装配对象（生产/夹具点均传 `this`）。**不缓存解析结果**（不得引入成员缓存 —— re-parent 后会过期），只在抛错时刻临时取值；`owner_` 不得被 `clearPending()` / `do_reset()` / 析构路径解引用（只有 `send()` 错误分支解析）；
  - 端口层**全部**错误路径（`tlm_unit_packet_port.hh:94/107/195/208`：两端口类 × `send(nullptr)` + 发送失败）经该解析取名；`check_send_result` 签名不变；**只在失败分支解析**：`if (!ok)` 时才调用解析并传给 `check_send_result(false, <解析名>)`，成功路径（`ok == true`）**不得**调用 `getStableId()` / 构造临时 `std::string`；
  - ⛔ 不改 `TlmUnitBoundaryError` 构造/字段、不改 `tlm_unit_error.hh`、不改 codec 签名（`check_send_result` / `decode_*` / `encode_*` 身份语义零变更）；
  - ⛔ 不改 `TlmUnit::unitName()`（`tlm_unit.hh` 不在本 change 白名单；与 `getStableId()` 当前同口径「根→叶、`.` 连接」，本 change 不统一两处实现；在端口头注释写明同口径关系）；
  - ⛔ 不要求 `declarePacket*Port` 改传 `getStableId()`（那时父链未必已建）：其传参保持现状作 fallback；⛔ 不改 `unit_name_` 成员名/删成员/改构造签名；
  - **偏差登记同步**：`include/poc/poc_unit.hh:187-188` 的注释（「`unit_name` 构造期冻结 ⇒ 嵌套单元的边界错误消息丢父链」）在本修复后为假 ⇒ 仅改该注释（注明：`owner=this` + 动态装配路径解析，端口层错误已不丢父链；不改 ctor 参数）。历史 handoff / `.rddf/reviews/cpptlm-tlm-unit-core-consolidation-verify.md:150` 为历史记录，⛔ 不改写（在 design 记 follow-up 备注即可）。
  - **无第二处**：design 落 grep 核对证据（除 `tlm_unit_packet_port.hh:94/107/195/208` 外，`poc_unit.hh` / `tlm_unit.hh` / `tlm_unit_codec.hh` 调用点均动态取名）。
- **测试（嵌套端口错误负例）**：
  - 父模块下挂嵌套 `TlmUnit`（可手工 `parent.add_child(&inner)` 或 JSON `ModuleFactory` 装配；语义等价，须在 design 注明所选），**夹具前提断言**：构造后、`add_child` 前 `inner.unitName() == "inner"`（证明夹具处于「父链建立前」状态），`add_child` 后 `inner.unitName() == "box.inner"`；
  - 覆盖矩阵：`Initiator` 与 `Target` 两端口类 × `send(nullptr)` / 发送失败 两路径，**4 处错误取名点全有回归断言**：
    - `send(nullptr)`：精确断言 `std::string(err.what()) == "[TlmUnit:<装配路径>] send(nullptr)"` 且 `err.unitName() == <装配路径>`；
    - 发送失败（端口未绑定 ⇒ `check_send_result(false, ...)`）：`err.unitName() == <装配路径>` 且 `what()` 含 `send 失败（事务不得在链路上静默消失）`；
  - **同名嵌套单元仍可区分**：两个同名 `dup` 单元分别挂在 `p1` / `p2` 下，端口层错误 `error.unitName()` 分别为 `p1.dup` / `p2.dup` 且不相等；消息各自含对应装配路径（可附一条深度 ≥2 如 `r.a.b` 的断言，非阻塞）；
  - **fallback 精确断言**：`owner == nullptr` + `unit_name = "u"` ⇒ `send(nullptr)` 的 `err.unitName() == "u"` 且 `what() == "[TlmUnit:u] send(nullptr)"`（不崩溃）；
  - **`PacketPool` 基线**：发送失败负例前后 `PacketPool::get().current_usage()` 归位（消费契约，防泄漏/双释放）；
  - 正向配套：顶层（无父）单元错误名 == 本地名（与修复前一致）；既有 `A-5/A-18③`、`[tlm_unit]` 全绿。

**Out of Scope**：

- ⛔ 不改任何契约条文 / `openspec/specs/**`（见「架构依据」——契约参数已声明装配路径，本 change 是回归对齐；若实施中发现需改契约语义 ⇒ 停，按 `design_drift` 交 architect，见 objective §9.2 G1③）。
- ⛔ 不改 `docs/adr/**`、`docs/architecture/**`、`docs/designs/**`（architect 写集）；`docs/guide/TLM_UNIT_DEVELOPER_GUIDE.md:92` 的直接构造参数语义同步由 **CL-3** 承接（已在 CL-3 scope 列明）。
- ⛔ 不改生产代码中端口层之外的错误命名路径；不改 `include/core/tlm_unit.hh`（含 `unitName()`）；不改 `include/poc/poc_unit.hh` ctor（仅 :187-188 注释）；
- ⛔ 不新增公共 API / 不改冻结面 4 头 / 23 ABI / `TxnBlock` 8 字段 / `tlm_unit_codec.hh` 身份语义 / `--list-types` 65；
- ⛔ 不碰 CL-1 / CL-3 文件面（`openspec/specs/**`、`docs/**`、`test/test_tlm_unit_{consistency,port_helper,poc_verification}.cc` 的 format）；
- ⛔ 不顺手重构 `send()` 去重（D3 backlog 条目 `cpptlm-tlm-unit-send-dedupe` 已登记，另案）；不新建通用嵌套夹具框架（沿用既有临时 `TlmUnit` 子类最小写法）。

## Why

1. **契约与实现不一致（已实证）**：`tlm_unit_error.hh:18-19` 标注 `@param unit_name 违例单元名（装配路径）`，`tlm-unit-kernel` spec 声明同一模板与「`<name>` 取装配路径（同名单元不失效）」；但端口层缓存的是装配期（父链建立前）的 `unitName()` 快照 ⇒ 嵌套单元的端口层错误只报局部名（2026-12-23 本地探针：嵌套 `box.inner` 端口错误为 `[TlmUnit:inner] ...` / `error.unitName()=inner`，而 `inner.unitName()` 动态返回 `box.inner`）。
2. **可定位性**：同名嵌套单元（不同父下 `dup`）在端口错误消息中无法区分，违背「同名单元不失效」。
3. **当前无覆盖测试**：`test/test_tlm_unit_poc_verification.cc` / `test/test_tlm_unit_kernel.cc` 均无嵌套单元**端口层**错误路径用例（既有 `A-5/A-18③` 只覆盖顶层容器的 `unitName()` 与 codec 解码，不经过端口 `send` 错误路径）。
4. **已登记偏差会变成假陈述**：`include/poc/poc_unit.hh:187-188` 注释称「嵌套单元边界错误消息丢父链」——本修复使其失效，须同步（审计收口要求语料中不留已知为假的陈述）。

## What Changes

见上「范围」In Scope（D1）。

## Capabilities

- `TlmUnitPacketPortInitiator` / `TlmUnitPacketPortTarget`：端口层错误（`send(nullptr)` / 发送失败）的单元名 **SHALL** 取装配路径（`owner_->getStableId()`），`owner_ == nullptr` 时 fallback 既存 `unit_name_`；成功路径零额外开销（不解析、不分配）。
- 嵌套 `TlmUnit` 的端口错误消息形如 `[TlmUnit:<装配路径>] <what>`，且 `TlmUnitBoundaryError::unitName() == <装配路径>`；同名嵌套单元在错误中可区分。
- 新增嵌套端口错误负例测试（两端口类 × 两错误路径覆盖矩阵 + 同名区分 + fallback 正控 + PacketPool 基线）。
- `include/poc/poc_unit.hh:187-188` 注释与新行为一致（仅注释）。

## Impact

- **实现面（预计 2 头 + 1 测试文件）**：`include/core/tlm_unit_packet_port.hh`（私有解析 helper + 4 处错误取名点 + 头注释；⛔ 不改公共 API）· `include/poc/poc_unit.hh`（仅 :187-188 注释）· 新增嵌套负例测试于既有 `[tlm_unit]` 测试文件（建议 `test/test_tlm_unit_kernel.cc` 或与端口相关文件同族，由 builder 选定并记入 design）。
- **归档前 change 载体**：`openspec/changes/cpptlm-tlm-unit-nested-port-error-path/{proposal.md,design.md,tasks.md,.openspec.yaml}`（由 builder P0/P1 生成；planner 不手写 proposal）。
- **回归面**：共享门禁真源 = `obj-tlm-unit-audit-closeout.md` §4 约束 6（见 AC-4）。
- **风险 / 回滚**：低（错误消息取名来源一处，行为面仅限已声明契约；无数据/状态格式变更；回退单文件 diff 即可）。

## Acceptance

- [ ] **AC-1（D1 修复 · 端口层 4 处错误取名点取装配路径 + 仅失败分支解析）**：
  - `include/core/tlm_unit_packet_port.hh` 中**全部**端口层 `TlmUnitBoundaryError` 取名点（`send(nullptr)` 与 `check_send_result(...)`，两端口类共 4 处）均经 `owner_ != nullptr ? owner_->getStableId() : unit_name_` 解析；头注释写清优先级（`owner_` 非空以 owner 路径为准、`unit_name_` 仅 nullptr fallback、`owner_` 不解引用析构/`clearPending`/`do_reset` 路径、不缓存解析结果）；
  - **成功路径零解析**：`ok == true` 分支不调用 `getStableId()` / 不构造临时 `std::string`（代码审查 + diff 判据）；
  - 嵌套 `TlmUnit`（父模块下 `box.inner`，夹具在 `add_child` 前 `inner.unitName() == "inner"`，后 `== "box.inner"`）触发 `send(nullptr)` ⇒ `err.unitName() == "box.inner"` 且 `std::string(err.what()) == "[TlmUnit:box.inner] send(nullptr)"`；
  - 同嵌套单元发送失败路径（端口未绑定）⇒ `err.unitName() == "box.inner"` 且 `what()` 含 `send 失败（事务不得在链路上静默消失）`；
  - **覆盖矩阵**：`Initiator` 与 `Target` 两端口类 × 两错误路径，4 处均有断言；
  - **fallback 正控**：`owner == nullptr` + `unit_name = "u"` ⇒ `what() == "[TlmUnit:u] send(nullptr)"`、`unitName() == "u"`；
  - **PacketPool 基线**：发送失败负例前后 `PacketPool::get().current_usage()` 归位；
  - 正向配套：顶层无父单元错误名 == 本地名（与修复前一致）；既有 `A-5/A-18③` 全绿。
- [ ] **AC-2（同名嵌套单元仍可区分 + 偏差注释同步）**：
  - 两个同名嵌套 `dup` 单元分别挂在不同父（`p1` / `p2`）下，端口层错误 `error.unitName()` 分别为 `p1.dup` / `p2.dup` 且不相等；消息各自含对应装配路径（可附一条深度 ≥2 如 `r.a.b` 断言，非阻塞）；
  - `include/poc/poc_unit.hh:187-188` 注释不再称「嵌套单元边界错误消息丢父链」（grep 核对）；该文件 diff 仅注释行（⛔ 不改 ctor / 成员）—— 以 I10 先例 token 比对（去注释/字符串/空白）证明代码零变化。
- [ ] **AC-3（负例可证伪，非假绿）**：
  - 新增测试用例在修复前（局部名快照）**必红**；verify 报告须含两段：①「修复前命令 + 失败断言原文（如期望 `[TlmUnit:box.inner] send(nullptr)` 实得 `[TlmUnit:inner] send(nullptr)`）」②「修复后命令 + 通过输出」（⛔ 不接受「可用 git show 构造对照」式二选一措辞）；
  - 测试挂在 `[tlm_unit]` 标签下，实跑 `./build/bin/cpptlm_tests "[tlm_unit]" -r compact` 全绿；
  - G1 探针（2026-12-23）的命令/输出与本次红→绿记录一并留档于 verify 报告。
- [ ] **AC-4（共享门禁）**：门禁真源 = `obj-tlm-unit-audit-closeout.md` §4 约束 6（⛔ 本 improvement 不复制其细目/基线数值，避免双源漂移）；builder/verifier 实跑该条列出的全部门禁并把命令与输出摘要记入 verify 报告（改前基线可引 CL-1 verify 2026-12-23；任一门禁红须先区分既有红 vs 本次引入）。
- [ ] **AC-5（diff 白名单 + 公共 API 零变更 + 收口卫生）**：
  - **diff 白名单**：归档前 = `openspec/changes/cpptlm-tlm-unit-nested-port-error-path/**` + `include/core/tlm_unit_packet_port.hh` + `include/poc/poc_unit.hh`（仅注释）+ 选定测试文件；**禁止** `openspec/specs/**`、`docs/**`、`include/core/tlm_unit.hh`、`tlm_unit_error.hh`、codec 身份语义、其它冻结面/ABI/TxnBlock 文件；
  - **公共 API 零变更判据**：`tlm_unit_packet_port.hh` diff 中 `public:` / `protected:` 段声明行零新增零删（仅 `send()` 函数体 + `private:` 段 + 注释可变）；既有 `test/test_tlm_unit_directional_cycle.cc` 相关 `static_assert` 仍编译通过；
  - 遗留清扫：无 TODO / 注释掉代码 / 临时日志 / skip 测试 / 未替换 mock。

## 审查记录

- **metis 1 轮**（2026-12-23）：6 节输出已逐条处置并回填下方「## metis 结论」（P0/P1 全采纳；P2 按记录处置）。

## metis 结论

> 审查者：metis（只读）· 1 轮 · 2026-12-23 · 输入 = 本 improvement 初稿 + objective `obj-tlm-unit-audit-closeout.md` 及关联真源。metis 输出为**材料**（无判定行），以下为 planner 逐条处置。

| metis 发现（优先级） | 处置 | 落盘位置 |
|---|---|---|
| P0 · 只在失败分支解析 `getStableId()`（成功 `send` 也执行 `check_send_result` ⇒ 可能每笔分配） | **采纳**：`if (!ok)` 才解析并 `check_send_result(false, <解析名>)`；AC-1 加「成功路径零解析」判据 | 范围 D1；AC-1 |
| P0 · 覆盖矩阵与精确断言缺失（两端口类 × 两路径；夹具前提；PacketPool；fallback 精确串） | **采纳**：AC-1 写死 4 处覆盖矩阵 + `add_child` 前后 `unitName()` 前提断言 + `what()` 精确等值 + `PacketPool` 基线；AC-1 fallback 精确到 `"[TlmUnit:u] send(nullptr)"` | 范围「测试」；AC-1 |
| P0 · 失效偏差登记 `poc_unit.hh:187-188` 无处置 | **采纳**：纳入 CL-2 scope（仅改注释，不改 ctor）；历史 handoff/verify 报告不改写（design 记 follow-up 备注）；AC-2 加 grep + token 比对 | 范围 D1 偏差登记同步；AC-2；Out of Scope |
| P0 · AC-3 红→绿证据格式含糊（拒绝了 `git show` 二选一） | **采纳**：verify 报告必须含「修复前命令 + 失败断言原文」+「修复后命令 + 通过输出」两段；G1 探针记录同报告留档 | AC-3 |
| P1 · 契约依据边界（spec:50 主语是边界解码口，可被质疑） | **采纳**：架构依据写明依据组合 = `tlm_unit_error.hh:19` 参数契约 + 同一模板 + spec 同模板；明示非新契约语义、非 design_drift | 架构依据；Out of Scope |
| P1 · `owner_` 优先级 / 不缓存 / 悬垂边界未写死 | **采纳**：头注释与 In Scope 写明 owner 非空即以 `getStableId()` 为准、`unit_name_` 仅 nullptr fallback、不缓存成员、仅 `send()` 错误分支解引用 owner | 范围 D1；AC-1 |
| P1 · AC-4 重抄门禁清单（双源漂移） | **采纳**：AC-4 改为纯指针（objective §4 约束 6）+ 实跑记录入 verify 报告 | AC-4 |
| P1 · 公共 API 零变更缺可判定判据 | **采纳**：AC-5 加「`public:`/`protected:` 声明行零增删」+ 既有 `static_assert` 编译通过；注明 `getStableId()` 为既有 const 成员非新增 API | AC-5 |
| P2 · 双名字源（`unitName()` vs `getStableId()`）不统一需登记 | **采纳（记录不统一）**：不改 `tlm_unit.hh`；在端口头注释写明两者同口径（根→叶 `.` 连接）、本 change 不统一两处实现 | 范围 D1；Out of Scope |
| P2 · 可选加深度 ≥2（`r.a.b`）断言 | **采纳（非阻塞）**：AC-2 注明可附一条，不强制 | AC-2 |
| P2 · 回填 metis 结论逐条采纳/拒绝 | **已办**：本表 | 本段 |
| 隐藏意图 · objective DoD-3/G1 收口与 guide:92 口径同步 | **采纳**：G1 探针记录入 verify 报告（AC-3）；guide §1.2 参数语义同步明确交接 **CL-3**（CL-3 scope 已列一行） | AC-3；CL-3 scope |
| 歧义 · 「不新增测试框架/夹具」 | **采纳**：Out of Scope 明示沿用既有临时 `TlmUnit` 子类最小写法，不新建框架 | Out of Scope |
