# Tasks — cpptlm-tlm-unit-core-consolidation

> 纪律：**M2 → M3 → M1 各一个 commit**（M1 依赖 M3 的 outlet 类型，排最后、不独立 revert）；每步先跑该 stage 判据再前进。
> 基线**现取**（⛔ 不固化计数）：`[tlm_unit][poc]` / `[poc_ledger]` / `[tlm_unit][packet-plane]` / `[tlm_unit]` 均 rc=0。
> 三审（metis+oracle+critic）已据此重排：v1 的「同一 commit / Target 有 drainResponse / 壳出向用 core Initiator」均已修正，见 `design.md §6` 与 `.rddf/handoffs/2026-12-05-...M1-M3.md` v2。

## 0 · 开工前置

- [x] **T0.1** `git status -sb` 确认基线（`## main...origin/main`，ahead 0 —— 用户已 push）。
- [x] **T0.2** **实测基线拍数**（2026-12-06，独立探针程序链接 `libcpptlm_poc.a`，**未改仓库测试文件**）：
      **形态 A 单笔：`sent_at=2` → `recv_at=3`（在途窗口 = 1 拍），全链 3 拍**；看门狗阈值 6 拍（仅 outstanding 非空期间武装）⇒ M1 最多可加 ~5 拍外部平面延迟而不误触发看门狗。
      ⚠️ 链路事实：**A→M→C 每一跳都走「外部 Packet 平面」**（ChStream 只用于「单元↔自己叶子」）⇒ M1 改注册队列后**每一跳**都变入队+drain。拓扑 tick 序 = A→A2→M→C ⇒ 正向（A→M→C）同拍可递送、**反向（C→M→A）跨拍** ⇒ 预计 `recv_at` 3→4（+1 拍）、在途窗口 1→2 拍。**M1 落地后须用同一探针复测并据此重设 `kWatchdogTicks` / `tick(N)`。**
- [x] **T0.3** 落 `--list-types` 快照到 `/tmp/opencode/tlm-unit-core-consolidation/list-types.before`（64 行，编辑前取；⛔ 不固化进判据）。

## M2 · 所有权守卫下沉（独立 commit，行为中性）

- [x] **T2.1** 新建 `include/core/tlm_unit_packet_guard.hh`：`tlm_unit::PacketReleaseGuard`（原 `poc::PacketReleaseGuard` 迁入，不可拷贝）。
- [x] **T2.2** PoC 改引 `tlm_unit::PacketReleaseGuard`；`poc` 内不保留同义类（`grep -rn "struct PacketReleaseGuard" include/` ⇒ 唯一定义在 core）。
- [x] **T2.3** 判据：`[tlm_unit][poc]` 22/175 rc=0；`grep -rn "catch" -A2 include/poc/*.hh | grep -c release` == 0；旁证回归 `[poc_ledger]` 6/118、`[tlm_unit][packet-plane]` 25/72、`[tlm_unit]` 92/968、`[simmodule]` 44/184 全绿。

## M3 · 壳↔叶端口下沉（独立 commit，行为中性）

- [x] **T3.1** 新建 `include/core/tlm_unit_shell_port.hh`：`tlm_unit::ShellInletPort<BundleT>`（入向 `adapter->process(pkt)` 后释放）。**adapter 用模板参数/duck-typed，不 `#include framework/stream_adapter.hh`**（避免新增 core→framework 边）。
      → 实现：`template <typename BundleT, typename AdapterT = cpptlm::InputStreamAdapter<BundleT>>`；`cpptlm::InputStreamAdapter` 仅**前向声明**；释放走 `tlm_unit::PacketReleaseGuard`（M2 件）⇒ `process` 抛异常时原包亦被释放（原实现为泄漏）。
- [x] **T3.2** 新建 `poc::ShellOutletPort : cpptlm::ChStreamInitiatorPort`（壳→叶出向）：覆写 `recvResp` 为「释放+计数」（防生产基类入队后 PoC 不 drain 的静默泄漏）、`getCurrentCycle()` 加 null 守卫。⛔ 不用 core `TlmUnitPacketPortInitiator`。
- [x] **T3.3** PoC `ShellInPort` 改 **`using` 别名**（`template<class B> using ShellInPort = tlm_unit::ShellInletPort<B>;`），⛔ 不删、不继承造第二类（保 `ADR-X.22:72` 引用解析）。→ 引用仍解析（`docs/adr/ADR-X.22-...md:72` 的 `ShellInPort<BundleT>` 指名有效）。
- [x] **T3.4** 判据：`[tlm_unit][poc]` 22/175 rc=0；`ObservingTargetPort` 观测钩子留 poc（2 处引用）；**拍数复核 = 基线（sent_at=2 / recv_at=3 / 窗口 1 拍）⇒ 行为中性**；旁证回归 `[poc_ledger]` 6/118、`[tlm_unit][packet-plane]` 25/72、`[tlm_unit]` 92/968、`[simmodule]` 44/184 全绿。
- [x] **T3.5**（增补）`include/core/AGENTS.md`：文件表登记新头 + **登记第三条 core→framework 名义依赖边**（前向声明级，非 include 级）+ 记「实例化点须见 adapter 完整定义」的约束。

## M1 · 外部 Packet 端口唯一化（最后 commit，不独立 revert）

- [ ] **T1.1** 删 `include/poc/poc_ports.hh` 的 `PacketInPort`/`PacketOutPort`；外部 5 端口改 core：
  - `ext_req_in_`/`ext_req_in2_`/`ext_resp_in_` → `TlmUnitPacketPortTarget`，**统一 `hasRequest()/drainRequest()`**（Target 无 `hasResponse/drainResponse`），`on_tick` 内**按 `pkt->type` 分派**到 `on_external_{request,response}_packet`。
  - `ext_req_out_`/`ext_resp_out_` → `TlmUnitPacketPortInitiator`。
  - **构造传 `owner=this`**（环检测 `getOwner()!=nullptr` 需要）；`unit_name` 传 `unitName()`（嵌套偏差见 T7.4 决策）。
- [ ] **T1.2** `send_external_*`：删 A1 的 `if(!ok) release`（core send 恒消费原包），但 catch 重抛时**保留端口名**（`poc_s12:574-575` 要 `poc.a`+`req_out`）。
- [ ] **T1.3** `~PocTlmUnit`：drain 队列（`while(hasRequest()) release(drainRequest())`；Initiator 侧 `drainResponse`）⇒ 池归零（`ADR-X.21` V-7）。
- [ ] **T1.4** **drain 放 `tick()` 开头**（先于 children/leaf/on_tick）、drain-all、端口序 `[req_in,req_in2,resp_in]`（时序分析见 handoff §5）。
- [ ] **T1.5** **判据迁移**：`poc_s14:647`（P-4.1）/`:665`（P-1.10，队列下不抛）改「入队 + drain 语义」或显式接管所有权；`poc_s11:539` 探针端口换型。P-1.10 的「收包点当场抛」迁移到 drain 点，登记入 main spec 判据集说明。
- [ ] **T1.6** **预算重设**：据 T0.2 基线复测，重设 `kWatchdogTicks`（`poc_unit.hh:181`）与受影响 `tick(N)`（s02/s04/s06/s10/s12/s16/s18/s20/s21），确保正例不误触发看门狗。
- [ ] **T1.7** 判据：AC-1/AC-2/AC-3；`grep -rn "class PacketInPort\|class PacketOutPort" include/poc/` == 0；`grep -n "shell_req_out_port_\|shell_resp_out_port_" include/poc/poc_unit.hh` 为具体 Master 类型。

## M4 · 边界校验单一入口 + ingress 恢复（**升格独立 change**，不在本批）

> critic：M4 的「端口只投递」违反 main spec `tlm-unit-packet-plane:24`（recv/send MUST validate）⇒ M4 须带 `tlm-unit-packet-plane` MODIFIED delta + `ADR-X.21` SU，**另立 change**。本批只交付端口唯一化，不改校验 locus。
> 下列保留作 M4 change 的输入（不在本批勾）：
- [ ] T4.1 端口去 payload/`get_txn_block`/方向校验，仅投递+所有权。
- [ ] T4.2 入向解码统一 `decode_external_*` + `inboundMode()` 生产消费点（需 `TlmUnit*`/`std::function`）。
- [ ] T4.3 **codec 类型优先修正**（`is_transaction_type` 前移到 payload 检查前）+ `ADR-X.18` D2 顺序句 SU（处置 :55-56↔V-18 矛盾）。
- [ ] T4.4 ingress 正反例（POR-03）。

## M5 · payload_type 注册校验（不在本批）
- [ ] T5.x 同前（`payload_type_registry` 校验 + 正反例）。

## M6 · 小债清理（不在本批）
- [ ] T6.x 同前（tick 复用/narrow 异常/response fail-loud/测试探针隔离）。

## 收口（本批 M1~M3 收口项）

- [ ] **T7.1** 全量回归：`[tlm_unit]`/`[simmodule]`/`[tlm_unit][poc]`/`[poc_ledger]`/`[tlm_unit][packet-plane]` rc=0；5 份具名配置 rc=0；`--list-types` 与 T0.3 快照逐行一致（现取，⛔ 不固化）。
- [ ] **T7.2** `[tlm_unit][poc]` 收口后 `PacketPool::current_usage()` teardown 归零断言（扩 poc_s03/07/19 异常路径）。
- [ ] **T7.3** `include/core/AGENTS.md` 补端口所有权 + core/poc 边界 + 2 个新 core 头（若 T3.1 未用模板则登记 core→framework 第 3 条边）。
- [ ] **T7.4** **双 ADR SU**：`ADR-X.18`（F-11/B-1/R2 后果：栈溢出→队列增长；E-1 仍有效）+ `ADR-X.21`（D4「投递同步/处理延后」口径；环义务 per-layer 已机判 / cross-layer 属 X.22 D7 范围外、生产壳无 watchdog 会 silent）。分述，⛔ 不写「环检测义务已落地」式过度概括。X.22 无需 SU（别名）。
- [ ] **T7.5** 文档漂移：`poc_topology.hh:9-12` 注释（同步→入队）、`poc_unit.hh:77-78` 端口表、`include/core/AGENTS.md` 文件表。
- [ ] **T7.6** critic（架构面，≤2 轮）+ verifier（逐 AC 取证；若独立角色不可用则登记降级）⇒ `.rddf/reviews/cpptlm-tlm-unit-core-consolidation-verify.md`。
- [ ] **T7.7** 归档（`openspec archive cpptlm-tlm-unit-core-consolidation`）：本 change delta **只含 `tlm-unit-port-ownership-single-source`（M1~M3 已实现）** ⇒ 归档合并安全（⛔ 不含 M4/M5/M6 未实现义务——它们移出本 change）。
