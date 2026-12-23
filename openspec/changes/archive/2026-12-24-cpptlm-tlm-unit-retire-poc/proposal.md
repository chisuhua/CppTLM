# cpptlm-tlm-unit-retire-poc

**siblings**: []

## Why

1. **测试面仍基于 PoC 时代设计**：`include/poc/`（7 头）+ `src/poc/` + 独立 target `cpptlm_poc` + 2 个 PoC 测试文件（28 用例）是 2026-12-04/05 的 P1.5 PoC 脚手架，早于 `ADR-X.25`（2026-12-19，Accepted 2026-12-22）确立的标准 TlmUnit 通用设计（`include/core/tlm_unit.hh` 端口声明 helper / 本地事务表 / 多入 / 自发事务、`TlmUnitPacketShell`、`examples/tlm_unit_modules/` 典型模块、`test/test_tlm_unit_{kernel,packet_plane,typical_modules,leaf_shell_pilot}.cc`）。
2. **PoC 判据已被标准设计覆盖或取代**：PoC 的 22 条 P 组用例中，身份保留 / 边界 fail-loud / 通道分槽 / 回声选腿 / 单 outstanding / 所有权 / 池归零等已由标准测试覆盖；多入一出"结论红仍绿"的探索性判据（P-6.2a/b）已被 `ADR-X.25` D25-3 的「允许任意多入向」直接取代；看门狗/只读 backing 属 PoC fixture 私有变异项（v1 明确不做生产 watchdog）。少数仍有独立判别力的判据（`ShellOutstanding` 20 例组合 + 双槽同时在途选腿 / `REASSEMBLE` 透传 / send 失败释放槽 / ChStream 跳后 extension 不存活 + Bundle 身份往返 / 3 单元 8 字段不变 + 每笔单分配 / ADR-X.18 Accepted 状态门 / 身份三头钉基线零 diff）**仍在标准测试面缺失** → 先迁移到标准 TlmUnit 测试文件，再删 PoC。
3. **`include/core` 无 TlmUnit 缺口**：PoC 独有的可复用疑点逐项核对 —— `ShellOutstanding` / `TlmUnitPacketPort*` / `PacketReleaseGuard` / `ShellInletPort` / `TlmUnitPacketShell` / 端口声明 helper / 本地事务表均已在 `include/core/`；`ChStreamLink` / `ObservingTargetPort` / `PocTlmUnit` 看门狗 / `bind_pair_once` / `PocWire` / PoC 叶 均为 PoC fixture/历史接线形态（`ADR-X.25` D25-1「不需要通用壳」/ D25-6「v1 无 watchdog」/ 装配守卫已归 `ModuleFactory`）⇒ **无需从 `include/poc/` 向 `include/core/` 移植任何内容**。
4. **契约一致性**：`openspec/specs/tlm-unit-poc-verification/spec.md` 的 Requirement 明确要求 `include/poc/` + `src/poc/` + 独立 target 存在且「退役不得以删除文件实现」；`openspec/specs/tlm-unit-port-consolidation/spec.md` 的 Scenario 扫描 `include/poc/`。删除 PoC 必须同批退役 / 修改契约，不得静默删文件。

## What Changes

**In Scope**:

- **迁移判据（标准 TlmUnit 设计；无 PoC 依赖）**：
  - `test/test_tlm_unit_kernel.cc`（`[tlm_unit][codec]`）新增：
    1. `ShellOutstanding` 双槽分槽 + 回声驱动选腿 + 20 例事件×通道×状态穷举 + `REASSEMBLE`/`sibling_total=2` 原样透传 + 非法 completion fail-loud（迁移自 poc_s09 / poc_s17 的 core-level 判据）；
    2. `abort_request()` / `abort_response()` 释放已占通道槽（send 失败后下一笔可重新 begin；不影响另一槽）（迁移自 poc_s12 的槽语义）；
    3. ChStream 适配器跳后 payload extension 不存活（新包无 extension）+ Bundle 序列化往返 8 字段逐位相等 + 未 valid 时 send 返回 false 不抛（迁移自 poc_s10 / poc_s11）；
  - `test/test_tlm_unit_kernel.cc`（`[tlm_unit][guard]`）新增：
    4. ADR-X.18 `## Status` == Accepted 门（Status 段首行词表解析 + 负例：Accepted→Proposed 判 Proposed、历史 Status Update 不误判）（迁移自 poc_verification V17-13）；
    5. 身份三头（`include/core/txn_block.hh` / `include/bundles/cache_bundles_tlm.hh` / `include/ext/txn_block_ext.hh`）相对钉死基线零 diff（迁移自 poc_verification P-0.4/V17-12 的身份子集）；
  - `test/test_tlm_unit_typical_modules.cc` 新增（`[tlm_unit][typical-modules][x25-typical]`）：
    6. ProbeRequester → PassThrough → PlainPeer 3 单元链 8 字段逐字段不变（parent/sibling/completion/type_id/len/handle）；
    7. WriteThenReadUnit → PassThrough → MemoryUnit 端到端读写 + 每笔只分配一次句柄（`next_issued()` 增量 == 事务数）。
- **删除 PoC 实现与旧测试**：
  - `git rm include/poc/*.hh`（7 文件）· `src/poc/CMakeLists.txt` · `src/poc/poc_topology.cc`；
  - `git rm test/test_tlm_unit_poc_topology.cc` · `test/test_tlm_unit_poc_verification.cc`；
  - `src/CMakeLists.txt`：移除 `add_subdirectory(poc)`；
  - `test/CMakeLists.txt`：移除 `target_link_libraries(cpptlm_tests PRIVATE cpptlm_poc)` + 22 条 `tlm_unit_poc_sNN` ctest + `poc_ledger_reconcile` + 对应 `set_tests_properties` 块；保留 `tlm_unit_migration_ledger_check`（脚本独立）并改其 LABEL `family:poc` → `family:foundation`。
- **契约（openspec delta）**：
  - 退役 `tlm-unit-poc-verification` capability：`## REMOVED Requirements` 全部 8 条（`.openspec.yaml::retire_capabilities: true` ⇒ 归档删除 main spec 文件）；有效通用契约已在 `tlm-unit-kernel` / `tlm-unit-packet-plane` / `tlm-unit-port-consolidation` 另有承载。
  - 修改 `tlm-unit-port-consolidation`：去掉 `include/poc/` 引用（Requirement/Sceanrio 改写为「测试夹具亦不得自建第二套外部 Packet 端口实现」)+ main spec Purpose 最小去 PoC 化（direct edit，CHANGE 记录）。
- **文档/治理面同步**：
  - `AGENTS.md` WHERE TO LOOK：PoC 行换为标准 TlmUnit 典型模块/端到端测试入口；
  - `include/core/AGENTS.md`：`core ↔ poc 边界` 节更新（PoC 退役 + 标准设计真源指针）；`docs/ONBOARDING.md` §2.9 契约 spec 列表去掉已退役 spec；
  - `docs/architecture/17-tlm-unit-poc-verification.md` 头部状态改 ⛔ 已退役（保留历史正文）+ `docs/architecture/README.md` 状态行同步；`docs/architecture/15/16` 头部加一行退役指针（避免「文件存在」断言与实际相矛盾）；
  - `scripts/test/tlm_unit_migration_ledger_check.sh` 注释去除对已删测试文件的引用。

**Out of Scope**:

- ⛔ 不改任何生产代码逻辑 / 冻结面 4 头 / 23 ABI / `TxnBlock` 8 字段 / `tlm_unit_codec.hh` / `examples/tlm_unit_modules/` / `--list-types`；
- ⛔ 不改 `docs/adr/**`（ADR 不可变；历史证据指针保留，退役事实登记于本 change 与 arch doc 状态行）；
- ⛔ 不重写 doc17 全量正文 / 不删除 doc17（保留历史设计档案）；不改 `openspec/changes/archive/**` 与 `.rddf/**` 历史记录；
- ⛔ 不新增公共 API / 不重构 core / 不修 backlog（send-dedupe / i12 维持登记）；
- ⛔ 不删 `test/LEGACY-PATH-MIGRATION.md` 与 `tlm_unit_migration_ledger_check` 闸。

## Capabilities

- 标准 TlmUnit 测试面（`test_tlm_unit_kernel.cc` / `test_tlm_unit_typical_modules.cc`）承接原 PoC 判据中仍然有效的部分（通道分槽 / 回声选腿 / 20 组合 / REASSEMBLE 透传 / abort 释放槽 / ChStream 跳后 extension 不存活 / 3 单元身份不变 + 单分配 / ADR-X.18 Accepted 门 / 身份三头钉基线零 diff）。
- 删除 `include/poc/`、`src/poc/`、`cpptlm_poc` target 与 2 个 PoC 测试文件、28 条 ctest；源码/测试/CMake 中无 `poc` 残留引用。
- 退役 capability `tlm-unit-poc-verification`（8 条 requirement 全 REMOVED；`retire_capabilities: true`）；`tlm-unit-port-consolidation` 去除 `include/poc/` 绑定描述。
- 文档/治理指针（AGENTS / include/core/AGENTS / ONBOARDING / arch README / doc15-17 状态）与实况一致。

## Impact

- **删除面**：`include/poc/*.hh`（7）· `src/poc/{CMakeLists.txt,poc_topology.cc}` · `test/test_tlm_unit_poc_topology.cc` · `test/test_tlm_unit_poc_verification.cc` · `src/CMakeLists.txt`（1 行）· `test/CMakeLists.txt`（1 link 行 + PoC ctest 块） · `openspec/specs/tlm-unit-poc-verification/spec.md`（归档时由 `retire_capabilities` 删除）· `openspec/specs/tlm-unit-port-consolidation/spec.md`（delta 合并）。
- **新增面**：`test/test_tlm_unit_kernel.cc`（新增 5 个 TEST_CASE 级别的迁移判据）· `test/test_tlm_unit_typical_modules.cc`（新增 2 个 TEST_CASE）· 文档同步 7 处。
- **回归面**：`[tlm_unit]` 全量 + `[tlm_unit][typical-modules]` + `[tlm_unit][leaf-shell]` + ctest 相关条目；`--list-types` 65 不变；冻结面零 diff。
- **风险 / 回滚**：中低。删除前先迁移缺失判据；回滚 = revert 本 change 全部提交（PoC 文件在 git 历史完整保留）。

## Acceptance

- [ ] **AC-1（判据迁移 · 新增于标准测试面）**：
  - `test/test_tlm_unit_kernel.cc` 新增测试覆盖：① ShellOutstanding 双槽各一笔不抛 + 同槽第二笔 fail-loud + 双槽同时 awaiting 的回声驱动选腿 + 回声 0 双槽歧义 fail-loud + 回声不匹配 fail-loud + 20 例（E1~E5 × {REQ,RSP} × {idle,awaiting}）穷举；② `REASSEMBLE`/`sibling_total=2` 经 `complete_request` 逐字段原样透传 + 非法 completion(5) 经 `encode_external_request` fail-loud；③ `abort_request()`/`abort_response()` 释放其槽且可重新 `begin`，另一槽不受影响；④ ChStream 适配器 `send` 后新包 `get_txn_block` 全 0（extension 不存活）+ Bundle 序列化往返 `to_block` 8 字段逐位相等 + `!valid` 时 `send` 返回 false 不抛；⑤ ADR-X.18 `## Status` 首行状态词 == `Accepted` + 两负例；⑥ 身份三头相对钉死基线 `0044af64…` 零 diff（可解析、基线与 HEAD 不同、路径存在且已跟踪）。
  - `test/test_tlm_unit_typical_modules.cc` 新增测试覆盖：⑦ ProbeRequester → PassThrough → PlainPeer 3 单元链 8 字段逐字段不变（含非零 parent/sibling_index=sibling_total=2/completion=REASSEMBLE/type_id/len）；⑧ WriteThenReadUnit → PassThrough → MemoryUnit 端到端 `done() && ok()` + `tracker.next_issued()` 增量 == 2（每笔事务只分配一次 handle）。
  - `./build/bin/cpptlm_tests "[tlm_unit][codec]"`、`"[tlm_unit][guard]"`、`"[tlm_unit][typical-modules]"` 全绿，且 `[tlm_unit]` 全量绿。
- [ ] **AC-2（PoC 目录/目标/测试清理彻底）**：
  - `include/poc/`、`src/poc/` 目录不存在；`git grep` 在 `include/ src/ test/ configs/ examples/ CMakeLists.txt` 中无 `include/poc`/`src/poc`/`cpptlm_poc`/`test_tlm_unit_poc`/`poc_ledger`/`poc_sNN` 引用（docs/arch 历史与 `.rddf/` 除外，允许历史记录）；
  - `test/CMakeLists.txt` 无 `cpptlm_poc` 链接、无 `tlm_unit_poc_sNN` / `poc_ledger_reconcile` 注册；`tlm_unit_migration_ledger_check` 保留且标签非 `family:poc`；
  - `src/CMakeLists.txt` 无 `add_subdirectory(poc)`；CMake 重新配置 + 构建 `cpptlm_tests` 成功；`./build/bin/cpptlm_sim --list-types --json` 类型数仍 65。
- [ ] **AC-3（契约与文档同步）**：
  - change delta 含 `specs/tlm-unit-poc-verification/spec.md`（8 条 Requirement 全 `REMOVED`）+ `specs/tlm-unit-port-consolidation/spec.md`（`MODIFIED` requirement 去掉 `include/poc/`）；`.openspec.yaml::retire_capabilities: true`；`openspec validate cpptlm-tlm-unit-retire-poc --strict` 通过；
  - 归档后 `openspec/specs/tlm-unit-poc-verification/` 不存在；`tlm-unit-port-consolidation/spec.md` 无 `include/poc` 字样；`openspec validate --specs --strict` 在 TlmUnit 范围内全部 valid；
  - `AGENTS.md` / `include/core/AGENTS.md` / `docs/ONBOARDING.md` / `docs/architecture/README.md` / `docs/architecture/17-...` 状态行与实况一致（无失效的 `include/poc` / 已退役 spec 列表引用）；`scripts/test/docs_sync_check.sh --strict` rc=0；`python3 scripts/test/agents_md_lint.py --all --strict` rc=0；
  - 遗留清扫：本次改动面内无 TODO / 注释掉代码 / 临时日志 / skip 测试 / 临时 fallback；改动文件 clang-format 检查通过。
