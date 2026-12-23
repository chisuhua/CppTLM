# Design: cpptlm-tlm-unit-retire-poc

## 1. 目的与判断

把 TlmUnit 测试面从 **PoC 时代脚手架**（`include/poc/` + `src/poc/` + `cpptlm_poc` target + 2 个 PoC 测试文件）迁到**标准 TlmUnit 设计**（`include/core/` 契约 + `examples/tlm_unit_modules/` 典型模块 + 既有标准测试文件），随后删除 PoC 目录并退役其专属 capability。

- 决策真源：`ADR-X.25`（Accepted 2026-12-22；D25-1「TlmUnit 是通用逻辑/IP 模块基类，不需要通用壳」· D25-3 多入/自发事务运行时 · D25-6 零延迟、生产 watchdog 延期）· `ADR-X.18`（Accepted；转发/方向）· `ADR-X.20`/`ADR-X.21`/`ADR-X.22`。
- 触发：2026-12-23 用户复核「`include/poc/` 能否清理」→ 评估结论「生产零依赖，但为活契约判据载体」→ 用户指示「若 `include/core/` 的 TlmUnit 缺失则从 poc 移植，否则迁移测试面」。
- 本 change 明确**不**从 `include/poc/` 向 `include/core/` 移植任何内容（依据见 §2）。

## 2. `include/core` 缺口核对（结论：无缺口，不需移植）

| PoC 侧部件 | 标准设计中的对应物 | 处理 |
|---|---|---|
| 外部 Packet 端口（`TlmUnitPacketPortInitiator/Target`） | 同（`include/core/tlm_unit_packet_port.hh`，PoC 早已只是复用） | 留 core |
| 壳内 ChStream 入向端口 `poc::ShellInPort` | `tlm_unit::ShellInletPort`（`core/tlm_unit_shell_port.hh`）；PoC 只是别名 | 留 core |
| `ChStreamOutPort` / `ChStreamLink` / 4 端口手工接线 | 标准设计：`TlmUnitPacketShell`（生产壳）+ `declarePacketTargetPort/declarePacketInitiatorPort` + `ModuleFactory` JSON 装配（`ADR-X.25` D25-1） | 不移植（PoC 接线形态被取代） |
| `PocTlmUnit` 看门狗（`kWatchdogTicks`） | v1 明确无生产 watchdog；测试用有界循环（`ADR-X.25` D25-6 / doc20 有界 watchdog） | 不移植；drop |
| `bind_pair_once` 本地二次绑定守卫 | `SimplePort::isBound()` + `ModuleFactory` Step 6/7b/7c 装配守卫（`[step7b]` 等 ctest） | 不移植；drop |
| `ObservingTargetPort` / `ShellOutletPort` | 测试观测 / PoC 专用 override（标准设计走 `TlmUnitPacketShell` + `ShellInletPort`；`ChStreamInitiatorPort` 生产可用） | 不移植；drop |
| `PocWire` 业务载荷 / 3 个 PoC 叶（traffic gen / forward / memory） | 标准设计：payload 字节区 + `examples/tlm_unit_modules/`（`WriteThenReadUnit` / `PassThroughUnit` / `MemoryUnit` 等）+ 生产壳 `TlmUnitPacketShell` + `CacheTLM` 试点 | 不移植；对应判据改用标准模块 |
| `PocTlmUnit` drain / tick / 生命周期 helpers | 标准 `TlmUnit` 基类能力 + 子类 tick 模式（typical modules） | 不移植 |

`ShellOutstanding` / `PacketReleaseGuard` / codec / 本地事务表 / 端口声明 helper 早已在 `include/core/`（PoC 时代已下沉，`openspec/specs/tlm-unit-port-consolidation` 记录）。

## 3. PoC 测试判据处置映射（22 + 6 用例）

| PoC 用例 | 判据 | 处置 | 标准面承接 |
|---|---|---|---|
| poc_s01 / s03 / s16 / s18 / s22 | 形态 C 递归 / 无 backing 哨兵 / 看门狗 + 只读 backing / 变异判别 / TickEvent 观察 | **drop**（fixture 私有或已被标准测试覆盖） | kernel A-18②/A-5、kernel V6-R3、typical modules |
| poc_s02 / s04 / s06 / s15 / s20 | 读写闭环 / 3 单元身份 / 形态 B / 在途+回程 / 池归零+值拷贝 | **covered / 补强**（新增迁移用例 ⑥⑦⑧补 8 字段与单分配；其余既有覆盖） | typical V25-11/16 等、packet_plane PPR-09、kernel A-10/A-11 |
| poc_s05 | 叶子私有 handle 被壳覆写 | covered | kernel A-19①、leaf_shell AC-1 |
| poc_s07 / s19 | 多入一出「歧义 → 结论红仍绿」 | **superseded**（`ADR-X.25` D25-3 允许任意多入向；标准有 Merger/Crossbar/多入口测试） | typical V25-12/13/17 |
| poc_s08 | codec 出向路径 / 方向 / cmd / credit 包 / clone | covered | kernel A-3/A-21/M4-T4.3、packet_plane、leaf_shell AC-1 |
| poc_s09 | ShellOutstanding 分槽 + 回声选腿 + 20 例组合 | **migrated** → kernel 新增 ① | `test/test_tlm_unit_kernel.cc` 新用例 |
| poc_s10 | ChStream 跳后 extension 必丢 + 序列化往返 | **migrated** → kernel 新增 ④ | `test/test_tlm_unit_kernel.cc` 新用例 |
| poc_s11 | serialize 失败 vs 空转 false send | **migrated** → kernel 新增 ④（空转 false）+ 既有 A-26（serialize 失败） | kernel A-26 |
| poc_s12 | 断链 fail-loud + 释放槽 + 修复后下一笔成功 | **migrated** → kernel 新增 ③（`abort_request/abort_response` 释放槽重 begin）+ 既有 PPR-10/NESTED-PORT-01 断链 fail-loud | kernel 新用例 + packet_plane |
| poc_s13 | 二次 PortPair 绑定（PoC 本地守卫） | **drop**（PoC 本地守卫随目录移除；装配守卫归 factory，另有 `[step7b]` 等测试） | json_assembly isBound / step7b |
| poc_s14 | 边界 fail-loud 4 条路径 | covered | kernel A-3/A-20/A-21/M4-T4.3 |
| poc_s17 | 单链路只分配一次 + REASSEMBLE 透传 + 非法 completion | **migrated** → kernel 新增 ②（REASSEMBLE/非法 completion）+ typical 新增 ⑧（每笔分配一次） | kernel + typical 新用例 |
| poc_s21 | 回声不匹配 fail-loud + 方向分派 flush | 回声 covered（kernel A-19②③）；双链方向分派 flush 属 PoC 4 端口叶形态（标准壳只有 1 个 leaf ChStream 对） | kernel A-19 |
| poc_verification 1 (AC-POC-08/V17-9), 2 (V17-10), 3 (V17-12 7 路径) , 4 (V17-1/V17-2/V17-18), 5 (V17-13), 6 (V17-11) | PoC 账本/清单/命中数/独立 target 守卫 / 冻结 `7 项`零 diff / ADR Accepted 门 / 零删文件+legacy 对账 | 账本类 **drop**（随 PoC 退役）；V17-13 → kernel 新增 ⑤；V17-12 身份 3 头子集 → kernel 新增 ⑥；零删文件要求 **spec REMOVED**（本 change 本身需删 2 个 PoC 测试）；legacy 对账脚本保留 | kernel 新用例 ⑤⑥ + `tlm_unit_migration_ledger_check` ctest |

**契约零丢失论证**：PoC spec 中仍属通用契约的条款已在 `tlm-unit-kernel`（TUK-04/05/方向/出向响应/ShellOutstanding 分槽回声）与 `tlm-unit-port-consolidation`（所有权）承载；`extension 不存活` 由 `ADR-X.20` D2/F-3/F-4 明确记录并由迁移后 kernel 用例断言；PoC 专属（judgement-set 账本、liveness/selfproof、form-coverage、isolation-and-retirement、verification-ledger）随 PoC 形态取消。

## 4. 变更面

| 类型 | 路径 | 说明 |
|---|---|---|
| 删除 | `include/poc/poc_{unit,units,ports,topology,forward_leaf,memory_leaf,traffic_gen_leaf}.hh` | PoC 头 7 文件 |
| 删除 | `src/poc/CMakeLists.txt` · `src/poc/poc_topology.cc` | 独立 target `cpptlm_poc` |
| 删除 | `test/test_tlm_unit_poc_topology.cc` · `test/test_tlm_unit_poc_verification.cc` | 28 用例 |
| 构建 | `src/CMakeLists.txt` | 删 `add_subdirectory(poc)` |
| 构建 | `test/CMakeLists.txt` | 删 `cpptlm_tests → cpptlm_poc` 链接 + PoC ctest 块（22 sNN + `poc_ledger_reconcile` + `set_tests_properties`）；`tlm_unit_migration_ledger_check` 保留，labels 改 `family:foundation` |
| 测试 | `test/test_tlm_unit_kernel.cc` | 新增 5 个 TEST_CASE（codec ×3 + guard ×2） |
| 测试 | `test/test_tlm_unit_typical_modules.cc` | 新增 2 个 TEST_CASE（3 单元 8 字段不变 + 单分配） |
| 契约 | `openspec/changes/.../specs/tlm-unit-poc-verification/spec.md` | 8 Requirement 全 `REMOVED`（`retire_capabilities: true`）；归档前按 openspec retire accounting 移除主 spec `judgement-set` 场景内的 4 行红绿分离表（openspec 合并无法归账的游离表）|
| 契约 | `openspec/changes/.../specs/tlm-unit-port-consolidation/spec.md` | `MODIFIED` requirement 去 `include/poc/` + Scenario 改为扫描 `include/` 与 `test/`；main spec Purpose 两处去 PoC 化（direct edit，delta 无法表达 Purpose） |
| 文档 | `AGENTS.md` · `include/core/AGENTS.md` · `docs/ONBOARDING.md` · `docs/architecture/{README,15,16,17}` | WHERE TO LOOK 行替换 · core↔poc 节 · 契约 spec 列表去已退役项 · 状态行标注 PoC 退役 |
| 脚本 | `scripts/test/tlm_unit_migration_ledger_check.sh` | 注释去除对已删测试文件引用（行为不变） |

## 5. 实施要点

- 迁移用例只用标准 API：`ShellOutstanding` / `encode_external_request` / `OutputStreamAdapter` / `TxnBlock` / `ProbeRequesterUnit`+`PassThroughUnit`+`PlainPeerUnit` / `WriteThenReadUnit`+`MemoryUnit`。不引入新增生产代码。
- ChStream 跳后 extension 不存活：用 `OutputStreamAdapter<CacheReqBundle>::send` 发到测试本地 `MasterPort` 子类（持有并检查新包），断言 `get_txn_block(*pkt->payload)` 8 字段全 0；同时断言 `from_block` 原 block 经 `serialize_bundle`/`deserialize_bundle` 往返后 `to_block` 8 字段相等（肯定面）。
- 身份三头零 diff 沿用钉死基线 `0044af64330fd8208a4b3e4dfeb01b5f527714db`（原 P-0.4 基线；核实三头自该基线未变）；kernel 既有 A-12 覆盖 4 冻结头（更早基线）。
- ADR-X.18 状态门解析：复刻原 V17-13 语义（`## Status` 精确标题行后首个非空行；封闭词表取最后命中词），带「Accepted→Proposed 变 Proposed」「追加 Status Update 仍 Accepted」负例。
- `retire_capabilities: true`：`openspec archive` 在 8 条 Requirement 全 REMOVED 时删除 main spec 文件（openspec 1.14.3 支持的显式退役路径）；`tlm-unit-port-consolidation` 只 `MODIFIED` 不删。

## 6. 风险 / 回滚

- 差额：删除 PoC 用例 28 条，新增 7 条标准面用例（其中密集断言覆盖原 20 组合 / 4 路径 / 8 字段等）；其余由既有标准用例覆盖。
- 历史指针：`docs/adr/ADR-X.{18,20,22,23}` 与 `.rddf/**` 仍引用已删 PoC 测试文件 —— ADR 与历史记录不可改（`AGENTS.md` DOC HYGIENE）；退役事实由本 change 与 arch doc 状态行承载。
- 回滚：`git revert` 本 change 提交即可（PoC 文件在 git 历史完整）。
