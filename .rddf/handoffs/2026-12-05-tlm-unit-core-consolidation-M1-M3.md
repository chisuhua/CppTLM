# Session Handoff: TlmUnit core-consolidation — M2→M3→M1（修订 v2，经 metis+oracle+critic）

> ## ✅ **本批已交付（2026-12-06）—— 本文件不再是「下一轮执行计划」，而是实施记录**
>
> - **change 已归档**：`cpptlm-tlm-unit-core-consolidation` ⇒ `openspec/changes/archive/2026-12-06-cpptlm-tlm-unit-core-consolidation/`；delta 已合并为新 main spec `openspec/specs/tlm-unit-port-consolidation/spec.md`（`openspec list` ⇒ **0 active**）。
> - **实施 commit**：`447b03e5`（M2）· `5981c97a`（M3）· `3f2c2ed8`（M1）· `b00b90fd`（收口 T7.1~T7.5 + 双 ADR SU）· `387074de`（验收报告）· `437e9d42`（critic 第4轮处置）· `b6c331d0`（归档）。
> - **审查**：critic **第 4 轮**（归档前增量复审，用户批准预算）= **APPROVE_WITH_CONDITIONS · mergeable:yes · 0 BLOCKER**；verifier = **PASS · 0 失败** ⇒ `.rddf/reviews/cpptlm-tlm-unit-core-consolidation-verify.md`。
> - **实测**：全量 **2633 cases / 886859 assertions rc=0**；`[tlm_unit][poc]` 22/179 · `[tlm_unit]` 92/972 · `[poc_ledger]` 6/118 · `[tlm_unit][packet-plane]` 25/72 · `[simmodule]` 44/184 全绿；5 份具名配置 rc=0；`--list-types` 逐行一致。
> - **拍数实测**：形态 A 单笔 `sent_at=2` → `recv_at=4`（组合投递基线 `recv_at=3` ⇒ **+1 拍**；在途窗口 1→2 拍）；看门狗阈值 6 **保持不变** ⇒ `poc_s16` 预算 `tick(8)`→`tick(9)`。
> - **不在本批**（后续独立 change）：M4（边界单入口 / `ingress` / codec **类型优先**修 + `ADR-X.18` D2 顺序句 SU）· M5（`payload_type` 强制）· M6（小债）。
> - **遗留 advisory**（见验收报告 §五）：F-1 = 工厂装配期环检测**不区分方向** ⇒ 双向单元对会被判 2-环（归属 D2/D7 json-assembly change）；F-2 = `ADR-X.21` 2026-12-04 SU 要求的「PoC 人工确认无环」已在验收报告补记。
> - ⚠️ **下文 §0 的「开场白」与 §5/§6 的实施指引已过期** —— 保留仅为追溯；**以本状态块为准**。

> **本文件原为下一轮会话的开场提示词（v2）**。v1 经 metis + oracle + critic 三审，**均 REJECT**（对象=计划可执行性/契约一致性；M1~M3 代码方向不被否）⇒ 本 v2 据三审修订。三审报告要点见 §2。
> 生成：2026-12-05 ｜ 上会话交付见 §1。

## 0 · 贴给下个会话的开场白（可直接复制）

```
以 builder 角色继续 CppTLM 的 TlmUnit 重构。读 .rddf/handoffs/2026-12-05-tlm-unit-core-consolidation-M1-M3.md（v2，已过 metis+oracle+critic 三审）。
本批 = change cpptlm-tlm-unit-core-consolidation 的 M2→M3→M1（此顺序，M1 最后、不独立 revert），每步编译 + 测试门保绿。
开工第一件事：git status -sb 确认基线 + 实测基线拍数（§5）。修 v1 的事实错误（§6）不得照抄 v1。
```

## 1 · 上会话交付与当前基线

- 已 push：`1095710a`（poc 实现+归档前）、`be5051db`（归档 poc + delta spec 合并）、`d01a13ee`（立项本 change）、`e32bfe4a`（M1 启动发现）、`ae89737f`（修 poc 归档引入的 `[poc_ledger]` 回归 + 补 `test/LEGACY-PATH-MIGRATION.md` + `tlm_unit_migration_ledger_check.sh`）、`83b8a3d0`（提交 ADR-X.18 + 修陈旧关联）。
- **开工前 `git status -sb`**：应为 `main...origin/main [ahead 0]`；⚠️ **不要再照抄 v1 的「ahead 0/同步」当作恒真**——先看实际输出。
- 测试现状（**现取**，⛔ 不固化进判据）：`[tlm_unit][poc]` 22/175、`[poc_ledger]` 6/118、`[tlm_unit][packet-plane]` 25/72、`[tlm_unit]` 92/968、全量 2633，rc 全 0。
- 活跃 change：`cpptlm-tlm-unit-core-consolidation`（0/28）。

## 2 · 三审结论摘要（务必理解，否则会重犯 v1 的错）

- **metis（gap）**：`TlmUnitPacketPortTarget` **没有** `hasResponse/drainResponse`（只在 Initiator）；壳→叶出向端口替代类型未定；基线/计数写死失真；缺时序预算/看门狗/teardown/测试写集判据；`unit_name` 构造期冻结 vs 动态装配路径；AC-3 的 grep 判据可平凡满足。
- **oracle（架构，REJECT）**：裁定 6 项（详见 §5/§7/§9）：Target 单队列 + `drainRequest` + 对称 handle + **类型优先**；壳→叶出向用 `poc::ShellOutletPort : cpptlm::ChStreamInitiatorPort`（⛔ core Initiator）；**3 commit M2→M3→M1**；同步→队列改「后果」非「义务」须双 ADR SU；M1 端口须 `owner=this`（否则环检测 `getOwner()!=nullptr` 静默漏检）；drain 放 `tick()` 首 + 重设看门狗/预算。
- **critic（一致性，REJECT / mergeable:no）**：**BLOCKER-1** change delta 只有 ADDED、缺 `tlm-unit-packet-plane ## MODIFIED`（归档会冻两条相反义务）；**BLOCKER-2** POR-04 当前不可达 + `ADR-X.18:55-56`（payload-first 顺序）↔ V-18 自相矛盾；**BLOCKER-3** 壳→叶 2 个 MasterPort 无替代类型 ⇒「必须同批」是伪必要性、M1 末棒编不过。SHOULD_FIX：M4「端口只投递」违反 main spec `tlm-unit-packet-plane:24`（recv/send MUST validate）⇒ M4 须升格独立 change。

## 3 · 本批任务：M2 → M3 → M1（此顺序，不是大爆炸）

> ⚠️ **不是同一 commit**（撤销 v1 的「必须同批/同一 commit」）。M2、M3 行为中性、各自可独立编译/revert；**M1 依赖 M3 提供的 `ShellOutletPort`**，故 M1 排最后、且 **M1 不能单独 revert**（revert M3 会让 M1 编不过）。

### 3.1 M2 — `PacketReleaseGuard` 下沉（纯加法，独立 commit）
- 新建 `include/core/tlm_unit_packet_guard.hh`：`tlm_unit::PacketReleaseGuard`（原 `poc::PacketReleaseGuard` 迁入，不可拷贝）。
- PoC 改引 `tlm_unit::PacketReleaseGuard`；`poc` 内不保留同义类。
- 门：`[tlm_unit][poc]` 22/175 保绿；`grep -rn "catch" -A2 include/poc/*.hh | grep -c release` == 0。

### 3.2 M3 — 壳↔叶端口下沉（独立 commit）
- 新建 `include/core/tlm_unit_shell_port.hh`：`tlm_unit::ShellInletPort<BundleT>`（入向 SlavePort；`adapter->process(pkt)` 后释放）。
  - ⚠️ **adapter 用模板参数（duck-typed `process(pkt)`）或 `template<class A> ... A&`，不要 `#include framework/stream_adapter.hh`** ⇒ 避免新增 core→framework 依赖边（否则须在 `include/core/AGENTS.md` 登记第三条例外）。
- **壳→叶出向新件**：新建 `poc::ShellOutletPort : cpptlm::ChStreamInitiatorPort`（约 6 行）。⛔ **不用 core `TlmUnitPacketPortInitiator`**：`OutputStreamAdapter::send` 造的包无 `TxnBlockExt` ⇒ `validate_outbound`（handle!=0）**每发必抛**，且与 `OutputStreamAdapter` 的 `!sent` 释放形成双释放面。`ShellOutletPort` 须覆写 `recvResp` 为「释放 + 计数」（`ChStreamInitiatorPort::recvResp` 是入队，PoC 不 drain ⇒ 静默泄漏），并给 `getCurrentCycle()` 加 null 守卫（`chstream_port.hh:34-36` 直接解引用）。
- **PoC `ShellInPort` 改为 `using` 别名**（`template<class B> using ShellInPort = tlm_unit::ShellInletPort<B>;`），⛔ **不删、不继承造第二类**：别名让 `ADR-X.22:72` 的 `ShellInPort<BundleT>` 引用继续解析（**X.22 无需 SU**）。⚠️ **但 M1 仍不独立 revert**（依赖 M3 的 `ShellOutletPort`；见 `design.md §6` 回滚表——M1 单 revert 编不过）。
- 门：`[tlm_unit][poc]` 保绿；`ObservingTargetPort` 留在 poc（测试观测专用）。

### 3.3 M1 — 外部 Packet 端口唯一化（最后，独立 commit，不独立 revert）
- 删 `include/poc/poc_ports.hh` 的 `PacketInPort`/`PacketOutPort`；外部 5 端口改 core：
  - `ext_req_in_` / `ext_req_in2_` / `ext_resp_in_` → `cpptlm::TlmUnitPacketPortTarget`（**统一用 `hasRequest()/drainRequest()`**——Target 只有这两个；⛔ 无 `hasResponse/drainResponse`）。`on_tick` 里按到达序 drain，**按 `pkt->type` 分派**到 `on_external_request_packet` / `on_external_response_packet`（Target 队列与包类型无关，方向由 codec `require_direction` 判）。
  - `ext_req_out_` / `ext_resp_out_` → `cpptlm::TlmUnitPacketPortInitiator`（`send`）。
  - **构造 core 端口必须传 `owner = this`**（`PocTlmUnit*`），否则 `module_factory.cc` 环检测的 `getOwner()!=nullptr` 分支会 `continue` ⇒ 未来 JSON 装配静默漏检环。`unit_name`：core 端口构造期冻结 ⇒ **要么传入当前 `unitName()`（顶层够用），要么登记「嵌套单元错误消息丢父链」的偏差**（裁决④的父 inline modules 会踩到；见 §11）。
- `send_external_*`：**删 A1 的 `if (!ok) release(pkt)`**（core `send` 恒消费原包、永不返 false），但**保留端口名**（`poc_s12:574-575` 要求消息含 `poc.a`+`req_out`）：
  ```cpp
  try { port->send(pkt); }
  catch (const TlmUnitBoundaryError& e) {
      throw TlmUnitBoundaryError(unitName(), std::string(e.what()) + " 端口=" + port->getName());
  }
  ++num_sent_; note_progress();
  ```
  （catch 内**无 release** ⇒ AC-3 grep 仍 0；端口名保住。）
- **析构 drain**：`~PocTlmUnit`（先于 `delete` 端口）`while (hasRequest()) PacketPool::get().release(drainRequest());`（Initiator 侧 `while (hasResponse()) release(drainResponse());`）⇒ 对齐 `ADR-X.21` V-7 池归零。
- 门：AC-1/AC-2/AC-3 + 测试改写（§8）。

## 4 · 端口映射表（修正版，照此改）

| 现端口 | 现类型 | 平面 | 改成 |
|---|---|---|---|
| `ext_req_in_` / `ext_req_in2_` / `ext_resp_in_` | `PacketInPort`（回调） | 外部 Packet | `TlmUnitPacketPortTarget`（`on_tick` 内 `hasRequest/drainRequest`，**按 type 分派**）|
| `ext_req_out_` / `ext_resp_out_` | `PacketOutPort` | 外部 Packet | `TlmUnitPacketPortInitiator`（`send`）|
| `shell_req_out_port_` / `shell_resp_out_port_` | `PacketOutPort`（Master） | 壳→叶 ChStream | `poc::ShellOutletPort : cpptlm::ChStreamInitiatorPort` |
| `shell_req_in_port_` / `shell_resp_in_port_` | `ShellInPort<BundleT>` | 壳↔叶 ChStream | `using ShellInPort = tlm_unit::ShellInletPort<B>`（别名）|

## 5 · 时序模型 + drain 位置（用户要求分析过；动手前先实测）

**模型现状 = 组合 + 打一拍 混合**：
- 外部 Packet（`SimplePort::send→recv`，`simple_port.hh:57-63`）= **组合**（0 拍）；壳↔叶入向 `ChStreamTargetPort.recvReq→adapter.process`（`chstream_port.hh:56-64`）= 组合；壳↔叶出向 `ChStreamInitiatorPort.recvResp→queue_`（`:25-29`）= **打一拍**；`on_tick` 每 tick 一次。

**M1 把外部 Packet 由组合改注册**（core Target 入队、单元 drain）后果：
- 正向（请求 A→M→C）：拓扑序 `A→M→C`（`poc_topology.cc:99-108`）+ drain 在**单元 tick 开头** ⇒ 同迭代（不增拍）。
- 反向（响应 C→M→A）：C 入 M 队列但 M 本迭代已过 ⇒ **响应 +2 拍**。
- ⇒ 单笔闭环 ≈ +2 迭代。

**裁定**：drain 放 **`PocTlmUnit::tick()` 开头（先于 children/leaf/on_tick）**、**drain-all**、端口序 `[req_in, req_in2, resp_in]`。
- ⚠️ **动手前必须实测基线**：在 `poc_s15`/`poc_s02` 加临时诊断日志（`/tmp/opencode/`，用后清，per 根 AGENTS DEBUGGING DISCIPLINE）测现状闭环拍数；M2/M3 后复测；据此重设 `kWatchdogTicks`（`poc_unit.hh:181`）与受影响 `tick(N)`（`poc_s02/s04/s06/s10/s12/s16/s18/s20/s21` 的 8/12）。
- ⛔ 备选「保持组合 = core Target.recvReq 内同步调 handler」会复活 A1 的同步重入双释放根因 ⇒ 否决。

## 6 · 事实修正与陷阱（v1 错误，不得照抄）

1. **Target 无 `hasResponse/drainResponse`**（`tlm_unit_packet_port.hh:165-173` 只有 Request；Response 在 Initiator `:85-93`）⇒ 统一 `drainRequest`，按 type 分派。
2. **壳→叶出向 ⛔ core Initiator**（ChStream 包无 TxnBlockExt ⇒ `validate_outbound` 必抛）。
3. **A1 镜像陷阱**：core `send` 恒消费原包 ⇒ 删 `!ok` 释放；但**保留端口名**（§3.3）。
4. **POR-04 当前不可达 + ADR-X.18:55-56↔V-18 矛盾**：codec `decode_external_*` payload-first（`tlm_unit_codec.hh:119-122,149-151`）⇒ 不带 payload 的 credit 包报「缺失 payload」（V-18 禁止），`require_direction` 到不了。**修法 = 类型优先**（`is_transaction_type` 先于 payload 检查）；`ADR-X.18` D2 顺序句须 architect SU 更正。**归属边界（M4/M5/独立小修），不在 M1**；M1 若加端口校验也必须类型优先。
5. **`unit_name` 冻结 vs 动态 `unitName()`**：嵌套丢父链（§11 决策）。
6. **队列残留**：core 端口无 dtor drain ⇒ 须显式 teardown（§3.3）。

## 7 · 契约面（critic BLOCKER 的处置，写进 tasks 收口项）

- ~~**BLOCKER-1（delta）**：change delta 必须加 `tlm-unit-packet-plane ## MODIFIED`…~~ **〔历史处置，已被 §7:96/:100 取代〕**：本 change 收敛为 M1~M3，delta **只留 ownership、不再加 MODIFIED**（M1~M3 不碰校验 locus）。
- ~~**BLOCKER-2（POR-04）**：delta 的 POR-04 已改为可达形式…~~ **〔历史处置，已被取代〕**：POR-04 / `ADR-X.18:55-56↔V-18` 已归 **M4 独立 change**（本批 delta 无 POR-04）。
- **M4/M5/M6 移出本 change（2026-12-05 已定）**：oracle+critic 共识 + 用户目标「把 poc 移入 core」= M1~M3 ⇒ **M4（边界单入口/ingress）、M5（payload_type）、M6（小债）作为后续独立 change**。M4 须带 `tlm-unit-packet-plane ## MODIFIED` + `ADR-X.21` SU（否则违反 main spec:24）；M5 属边界；M6 债务独立。**本 change delta 只含 `tlm-unit-port-ownership-single-source`（M1~M3 已实现能力）**。
- **同步→队列 = 改「后果」非「义务」**：环检测义务（per-layer PPR-13/14）已由 `module_factory.cc:1940-1995` 落地，不变；被改的是 `ADR-X.18` F-11/B-1/R2 的**后果描述**（栈溢出→队列增长/livelock）。须在 M1 收口追加 **`ADR-X.18` + `ADR-X.21` 双 `## Status Update`**（分述 per-layer 已机判 / cross-layer 仍属 X.22 D7 范围外、且生产壳无 watchdog 会 silent）；D4「同步投递」口径不变（改的是 recvReq 内部入队，投递仍在同一 send 调用）；E-1 仍有效（显式声明）。**写进 tasks，否则 SU 永不发生**。
- **X.22 无需 SU**（别名让 `ShellInPort<BundleT>` 引用解析）。
- **delta 补两句**：① 入向所有权在**入队成功时**转移（recvReq 抛 ⇒ 调用方仍拥有）；② Target 入向队列与包类型无关（方向由 codec 判）。
- **delta 只含 M1~M3（ownership）**：本 change 的 delta = `tlm-unit-port-ownership-single-source`（M1~M3 已实现）⇒ `openspec archive` 合并安全（不冻未实现契约）。M4/M5/M6 独立 change 各自的 delta（含 `tlm-unit-packet-plane ## MODIFIED`）由它们自己管理、在各自归档时合并。

## 8 · 判据迁移 + 测试写集（v1 漏；不加会盲改）

- `poc_s14:647`（P-4.1 缺身份请求，直调 `recvReq` 期望抛）与 `:665`（P-1.10 孤儿响应期望抛）：M1 后 Target 对 `!isRequest()` 跳过 handle 校验（`:126`）⇒ 后者**不抛**、前者抛但**泄漏 raw**（core 抛前不 release）。⇒ 改写为「入队 + tick drain 语义」或显式接管所有权；**P-1.10 的「收包点当场抛」形式在任何队列模型下不成立** ⇒ 迁移到 drain 点断言 + 登记 main spec 判据集说明。
- `poc_s11:539` `poc::PacketOutPort port("probe.out", nullptr)` → 换型（`ShellOutletPort` 或保留测试专用探针）。
- `poc_s12:574-575` 错误消息须含 `poc.a`+`req_out`（§3.3 保留端口名）。
- **测试写集**：`test/test_tlm_unit_poc_topology.cc` 允许改测试语义，但**用例数与红绿结论不得变**（T1.3 的 grep 与「22 用例保绿」写清此界）。
- **计数去固化**：所有门写「rc=0 + 用例数现取」，⛔ 不写 22/174/175/289（本仓「不固化计数」纪律）。

## 9 · 已落的契约修订（本 v2 同批提交）

见 `openspec/changes/cpptlm-tlm-unit-core-consolidation/`：
- `design.md §6`：已修 Target API / ShellOutletPort / 3-commit 顺序 / 回滚表 / drain 位置 / owner=this；**POR-04 类型优先已归 M4 独立 change**（§9:113 的旧表述已被取代 —— 本 change delta 无 POR-04）。
- `tasks.md`：已重排 **M2→M3→M1** + 补判据迁移/预算重设/teardown/测试写集/双 SU/delta 收敛（**仅 1 条 ownership ADDED**）。
- `specs/tlm-unit-port-consolidation/spec.md`：POR-01 两路径（recv 校验抛 ⇒ 发送方释放 / drain 处理抛 ⇒ guard 释放）；POR-02 限定「外部 Packet 平面」（壳↔叶 ChStream 端口豁免）。**本 change 无 `tlm-unit-packet-plane ## MODIFIED`**（M1~M3 不碰校验 locus）。

## 10 · 命令

```bash
git status -sb
./build.sh
./build/bin/cpptlm_tests "[tlm_unit][poc]" -r compact
./build/bin/cpptlm_tests "[poc_ledger]" -r compact
./build/bin/cpptlm_tests "[tlm_unit][packet-plane]" -r compact
./build/bin/cpptlm_tests "[tlm_unit]" -r compact
grep -rn "class PacketInPort\|class PacketOutPort" include/poc/        # AC-1 应 0
grep -rn "catch" -A2 include/poc/*.hh | grep -c release               # AC-3 应 0
grep -n "shell_req_out_port_\|shell_resp_out_port_" include/poc/poc_unit.hh  # 应为具体 Master 类型（ShellOutletPort）
```

## 11 · 待用户/architect 裁决（开工前需明确，否则按推荐默认）

1. **M4/M5/M6 = 后续独立 change（已定，见 §7）**——不再待裁决。本 change 只 M1~M3。
2. **（→ M4 独立 change / architect）POR-04 / ADR-X.18:55-56↔V-18**：推荐「codec 类型优先 + X.18 SU 更正 D2 顺序句」；备选「收窄 POR-04 到事务类型包」。**不属本批 M1~M3 门**（本 change delta 无 POR-04）；动 ADR 严格属 architect，随 M4 change 一并处置。
3. **嵌套 unit_name**：接受「core 端口构造期冻结 ⇒ 嵌套错误消息丢父链」的偏差并登记，还是让 core 端口持有 `TlmUnit*`/`std::function<InboundMode()/unitName()>` 动态取（core API 变更）。
4. **drain 位置**：推荐 `tick()` 首（保预算）；备选 `on_tick` 内（保 v1 措辞但 +1 拍/跳）。
5. **回调模型（选项 B）作为「判据零改动」备选**：是否需正式记录否决理由（oracle 已否决，理由=同步重入是 A1 根因）。
6. **审查降级**：连续 poc + M1~M3 无独立 critic/verifier 角色（模型曾不可用，现恢复）——是否在 M1~M3 收口强制跑一次独立 verifier。

## 12 · 提交纪律与角色
- `git commit` 单独成段（`git add` 与 `commit` 分两次调用，⛔ 不用 `&&`/`|`/`bash -c` 合段）；`.rddf/commit-gate.json` 未声明 ⇒ 自己保证测试门绿再提交。`git push` 需用户确认。
- 角色：`role.json` 在 **`.rddf/state/role.json`**（非 `.rddf/role.json`）；开工确认 `current_role=builder`。

## 13 · 环境限制
- ASan 按用户裁决交 CI（本机 4 核全量 ASan >45min）；M1~M3 收口以「非 ASan 池计数 + 全量不崩」覆盖，确定性 UAF/double-free 留 CI `-R tlm_unit_poc`。
- 架构缺口 F2（payload_type 零实现/边界三层深度）归 M4/M5。

## 14 · 后续（不在本批）
M4（边界单入口 + ingress，**独立 change**）→ M5（payload_type 强制 = F2）→ M6（小债）→ critic + verifier + 归档。
