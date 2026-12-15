---
name: cpptlm-tlm-unit-d7-unfreeze-pcie-endpoint-ip
priority: P2
phase: phase-1
category: core-impl
type: refactor
主题: 通用基础架构 (事务/错误/复位/拓扑/metrics) v1.2 治理完成
依赖:
  - ADR-X.20
  - ADR-X.22
来源: "`ADR-X.20` 2026-12-09 `## Status Update`（`criterion=V-10` 子项 B = PENDING，`owner=` 指向本载体）+ `ADR-X.20` D7（冻结范围）"
生成时间: 2026-12-09
状态: "✅ **已批准**（2026-12-09 planner 起草 · metis 1 轮已回填 · 2026-12-15 user 批准 ⇒ planner 落三处 · 待立项（builder P0）· ⚠️ 硬前置 = 三份文档 amendment（AC-6：ADR-X.22 SU + json-assembly AC-12 + main spec MODIFIED delta），⛔ 与 C 无强制序）"
roadmap_ref:
  project_id: 通用基础架构 (事务/错误/复位/拓扑/metrics) v1.2 治理完成
  phase: phase-1
---

# cpptlm-tlm-unit-d7-unfreeze-pcie-endpoint-ip

**主题**: 通用基础架构 (事务/错误/复位/拓扑/metrics) v1.2 治理完成

## 架构依据

`ADR-X.20` D7：**只放开 `include/tlm/pcie/pcie_endpoint_ip.hh`**；`cpptlm_emulator.h`（23 ABI）+ `pcie_endpoint_tlm.h` + `pcie_display_device.hh` + `pcie_bundles_tlm.hh` **保持冻结**。

`V-10` 子项 A（`cpptlm_emulator.h` 零 diff）= **PASS**；子项 B（放开 `pcie_endpoint_ip.hh`）= **PENDING**。放开前置 = **D7①**：先修守卫向量里的 **bogus 路径**（否则「放开」无判别力 —— 恒绿）。

**契约真源（纠正）**：`openspec/specs/cep-core-contracts/spec.md:165` 的「4 个 frozen headers」= `ADR-DGPU-08` §2.4 的 4 头（`pcie_endpoint_tlm.h` / `pcie_display_device.hh` / `pcie_bundles_tlm.hh` / `cpptlm_emulator.h`），**不含** `pcie_endpoint_ip.hh` ⇒ 从 IC5 manifest 删除该项是**对齐契约**，不是收窄；⚠️ **须 spec delta**（2026-12-15 更正）：`openspec/specs/tlm-unit-assembly-surface/spec.md:169` 的 `tlm-unit-frozen-surface` 正文仍写 5 路径 SHALL ⇒ 须以 `## MODIFIED` delta 改 4 路径（见 AC-6③）。

**实测的 bogus 路径**：

| 载体 | bogus 路径 | 真实位置 / 处置 |
|---|---|---|
| `test/test_cep_module_factory_seam.cc`（frozen 向量，3 条） | `include/tlm/pcie/pcie_endpoint_tlm.h` | `include/tlm/gpu/pcie_endpoint_tlm.h` |
| 同上 | `include/tlm/pcie/pcie_bundles_tlm.hh` | `include/bundles/pcie_bundles_tlm.hh` |
| 同上 | `include/tlm/pcie/pcie_display_device.hh` | `include/tlm/gpu/pcie_display_device.hh` |
| `test/test_cep_engine_and_numbering_contract.cc`（IC5 manifest） | `include/tlm/pcie/pcie_bundles_tlm.hh` | `include/bundles/pcie_bundles_tlm.hh` |
| 同上 | `include/tlm/gpu/pcie_endpoint_ip.hh` | **删除该项**（不在 4 头契约内） |

（seam 的 `pcie_endpoint_ip.hh` 路径 `include/tlm/pcie/pcie_endpoint_ip.hh` 已正确，不改。）

**A-13 冲突**：`test/test_tlm_unit_kernel.cc` 的 `must_not_change`（基线 `3735f9f`）把 `pcie_endpoint_ip.hh` 锁为不可改 ⇒ 放开必须**同批**移除该项（⛔ 不删 A-13 断言、保留正控）。

## 范围

- **In Scope**：
  1. **修 bogus 路径**：seam 3 条改为真实位置；IC5 manifest 的 `pcie_bundles_tlm.hh` 改为 `include/bundles/`、`pcie_endpoint_ip.hh` 项**删除**（对齐 4 头契约）。
  2. **移除 frozen 项**：seam frozen 向量移除 `pcie_endpoint_ip.hh`；IC5 仅留 3 个 PCIe 头 + ABI（`cpptlm_emulator.h` 由**独立 case** 守，不在 frozen 向量内）。
  3. **补替代判据**：① TLP 字节流 / Bundle 字段宽度清单快照（⛔ **不是**头文件文本 hash —— 那等于重新冻结）；② 23 ABI test；③ `[pcie]`/`[e2e]` 全量；④ `PcieEndpointIP` **声明面**（成员函数签名 + `override` 列表）与基线一致。**优先在既有 Catch2 载体加 case**；仅当快照对象是 e2e 运行产物才引入脚本，且脚本必须 **ctest 注册 + 被 target/CI 引用 + 自证改基线必红**（先例：`AGENTS.md` 台账 Entry #358 的死 target）。
  4. **A-13 同批解冻**：`must_not_change` 移除 `pcie_endpoint_ip.hh`；**2026-12-15 修订**：同日覆盖补全（P4 R3 / F-14）解冻 `include/core/event_queue.hh`（替代判据 = `V6-R3` 用例）⇒ 实留 4 条（4 个冻结头）；`must_change` 正控仍在。
  5. **provenance + 失效注释同步**：`include/core/sim_module.hh:105` 与 `test/test_nested_failure_propagation.cc:15` 用「`pcie_endpoint_ip.hh` 属 IC5 4 头」论证「签名不能改」—— 解冻后这是**假理由**，同批更新（或登记为注释面同步项）。
- **Out Scope**（⛔ 不得混入）：
  - ⛔ 不放开 `pcie_display_device.hh` / `pcie_bundles_tlm.hh`（独立治理：需先给 `ADR-DGPU-08` 追加 SU 收窄 §2.4）。
  - ⛔ **不改 `simulate_instantiate` 签名**（`void(const json&)`），即使冻结已解除 —— 签名变更另案（解冻后「顺手改 bool」的诱因显著上升）。
  - ⛔ 不改 ADR 正文（V22-20 路径集更新 = architect 追加 SU）。
  - ⛔ 不删 A-13 断言（只移除 `pcie_endpoint_ip.hh` 一项；另 `event_queue.hh` 为 2026-12-15 覆盖补全 F-14 解冻，替代判据 `V6-R3`）。
  - ⛔ 不顺手修其余 IC5 假绿（另案）。

## Why

**症状**：守卫向量里 5 条路径指向不存在的位置 ⇒ `file_modified()` 恒 false ⇒ 假绿；同时 `pcie_endpoint_ip.hh` 仍被锁 ⇒ V-10 子项 B 永远 PENDING ⇒ `ADR-X.20` 转不了 Accepted。

**既往结论需复核**：历史上以「IC5 冻结面零 diff」作证据的结论，部分建立在假绿路径上 ⇒ 解冻时须复核并记录（清单落 design.md）。

## What Changes

1. 两个测试文件 bogus 路径改正（4 条）+ IC5 `pcie_endpoint_ip.hh` 项删除（1 条）。
2. seam frozen 向量移除 `pcie_endpoint_ip.hh`。
3. 替代判据接入（TLP/字段宽度快照 + 23 ABI + `[pcie]`/`[e2e]` + 声明面清单）。
4. A-13 `must_not_change` 移除 `pcie_endpoint_ip.hh`（保留正控）。
5. provenance + 失效注释同步。

## Acceptance

- [ ] **AC-1（⭐ 假绿根治，三条可机判）**：① 每个守卫/manifest 路径在 Catch2 内 `std::filesystem::exists(repo_root()/p)` 断言存在；② 每条 `git ls-files --error-unmatch <p>` 成功（防「存在但未跟踪」）；③ 复用既有自证用例（`test_cep_module_factory_seam.cc` 的「防默认绿自证」）+ 新增 `baseline != HEAD` 断言（防 `CEP_BASELINE_COMMIT=HEAD` 全绿）。`touch 后必红` 降级为 design.md 手工取证，**不进 AC**。
- [ ] **AC-2（⭐ 放开面精确 + IC5 对齐）**：seam frozen 向量**不再含** `pcie_endpoint_ip.hh`，仍含 `pcie_endpoint_tlm.h` / `pcie_display_device.hh` / `pcie_bundles_tlm.hh` 三项；IC5 manifest 只剩 3 个 PCIe 头 + ABI（`pcie_endpoint_ip.hh` 项**已删除**）；`cpptlm_emulator.h` 仍由独立 case 守（不在 frozen 向量内）。
- [ ] **AC-3（⭐ A-13 同批）**：`must_not_change` **不再含** `pcie_endpoint_ip.hh` 与 `event_queue.hh`（后者为 2026-12-15 覆盖补全 P4 R3 / F-14 解冻，替代判据 `V6-R3` 用例），仍含 **4** 条（4 个冻结头）；`must_change` 仍含 **3** 条（正控未丢）；`[tlm_unit][guard]` failures=0。
- [ ] **AC-4（⭐ 替代判据，可执行）**：① TLP 字节流 / Bundle 字段宽度快照（若脚本：ctest 注册 + 被 target 引用 + 自证改基线必红）；② 23 ABI test 绿；③ `[pcie]` 与 `[e2e]` 全量 failures=0；④ `PcieEndpointIP` 声明面（成员函数 + `override` 集合）与基线一致。
- [ ] **AC-5（负控，限定变更类别）**：对**可观测声明面或字段布局**的改动（如改公有方法签名 / 改 Bundle 字段宽度）⇒ 替代判据能捕获；⚠️ **纯注释 / 私有辅助函数改动不要求被捕获**（不写入 AC）。
- [ ] **AC-6（前置 = 四份文档 amendment，可 grep）**：① `ADR-X.22` 的 V22-20 路径集 `5 → 4`（architect 追加 `## Status Update`，2026-12-15 已落盘）；② `json-assembly` improvement 的 AC-12「真实 5 路径」→「4 路径」（planner 改，2026-12-15 已落盘）；③ main spec `openspec/specs/tlm-unit-assembly-surface/spec.md:169` 的 `tlm-unit-frozen-surface` 5 路径 SHALL 以 delta `## MODIFIED` 改 4 路径（`include/tlm/pcie/pcie_endpoint_ip.hh` 移出；`:171` 签名句与 `:172` 假绿禁令不动）；④ main spec `openspec/specs/tlm-unit-poc-verification/spec.md:242` 的零 diff 路径集 `8 → 7` 以 delta `## MODIFIED` 改（`include/framework/transaction_tracker.hh` 移出，替代判据 = V-4/V-5/V-8/V-19 用例；路径真实位置修正）—— delta 随 d7 change 立项/实施同批落盘，delta 落盘前 ⛔ 不得改 `pcie_endpoint_ip.hh`。四者须在 C **实施该载体之前**落盘；⛔ **D-7 与 C 无强制序**（不再要求「C 先归档」）。
- [ ] **AC-7（零回归）**：`[cep][module-factory-seam]` / `[cep][null-engine]` / `[tlm_unit][guard]` failures=0；其余冻结头未动。
- [ ] **AC-8（provenance + 不对称登记 + 注释同步）**：design.md 记录「为何解冻 + 替代判据 + A-13 移除 + 既往 IC5 结论复核」；登记「修好后守卫比契约更严」（`ADR-DGPU-08 §2.4` 允许对两头的 `[[deprecated]]` 追加，而守卫断言零 diff ⇒ 未来合法改动假红）；`sim_module.hh:105` / `test_nested_failure_propagation.cc:15` 的失效注释已同步。

## Capabilities

**新获得**：V-10 子项 B 可执行；假绿守卫消除（路径真实 + 已跟踪 + 自证有牙）；`pcie_endpoint_ip.hh` 合法解冻并带替代判据（含声明面）。

**明确不获得**：不放开其余冻结头；不改 `simulate_instantiate` 签名；不改 ADR 正文；不修其余 IC5 假绿。

## Impact

**受影响面**：`test/test_cep_module_factory_seam.cc` · `test/test_cep_engine_and_numbering_contract.cc` · `test/test_tlm_unit_poc_verification.cc`（P-0.4 路径集 8→7） · `test/test_tlm_unit_kernel.cc`（A-13 清单）· 替代判据载体（优先既有 Catch2 case；必要时 `scripts/test/` 脚本 + ctest）· `include/core/sim_module.hh` / `test/test_nested_failure_propagation.cc`（注释同步）。**有 spec delta**（IC5 删项 = 对齐 `cep-core-contracts:165`；main spec `:169` 的 5 路径 SHALL 须改 4 路径，见 AC-6③；`tlm-unit-poc-verification` 的零 diff 路径集 8→7 见 AC-6④）。

**回滚**：测试 + 注释 + 可选脚本 ⇒ 可独立 revert；revert 后恢复假绿 + `pcie_endpoint_ip.hh` 冻结。

**风险**：

| # | 风险 | 缓解 |
|:--:|---|---|
| R1 | 只删 frozen 项不修 bogus ⇒ 仍假绿 | AC-1（存在 + 已跟踪 + baseline≠HEAD + 自证） |
| R2 | 撞 A-13 | AC-3（同批移除 + 保留正控） |
| R3 | 放开后无替代判据 ⇒ 净减防护 | AC-4/AC-5（含声明面） |
| R4 | `CEP_BASELINE_COMMIT=HEAD` ⇒ 全绿 | AC-1③（baseline != HEAD） |
| R5 | 新脚本不进 ctest ⇒ 死脚本 | AC-4①（注册 + 引用 + 自证） |
| R6 | `pcie_endpoint_ip.hh` 被 ~30 测试 include ⇒ 单次全量验证成本高 | Impact/风险登记；CI 全量 clone（浅克隆 `run_git` fail-loud） |
| R7 | 解冻后「顺手改 `simulate_instantiate`」 | Out Scope 明令 + 注释同步 |

## metis 结论

> metis 1 轮（2026-12-09）· 覆盖：`cpptlm-tlm-unit-d7-unfreeze-pcie-endpoint-ip`（与 PPR-18 同轮，逐份处置）。

| # | Finding | 处置 |
|:--:|---|---|
| N1 | 真实动机 = V-10 子项 B 永远 PENDING ⇒ `ADR-X.20` 转不了 Accepted；且既往以 IC5 为证据的结论部分失效 | **采纳**：Why 补「既往结论需复核」 |
| N2 | 解冻后可能「顺手改 `simulate_instantiate` 为 bool」 | **采纳**：Out Scope 明令禁止 + 注释同步（AC-8） |
| N3 | **In Scope 1 与 2 互斥**：IC5 的 `pcie_endpoint_ip.hh` 若「改为真实位置」= 冻结要放开的文件 | **采纳（P0）**：改为**删除该项**（对齐 `cep-core-contracts:165` 的 4 头，不含该文件）；⚠️ 2026-12-15 更正：main spec `tlm-unit-frozen-surface:169` 的 5 路径 SHALL 仍需 `## MODIFIED` delta 改 4 路径（见 AC-6③）⇒ 非「删 Impact 的 spec delta」，而是改为「有 spec delta」 |
| N4 | AC-6 依赖对象错：V22-20 是 ADR 正文判据，不是 C 的产物；「C 先归档」会让 C 先把过严契约固化 | **采纳（P0）**：AC-6 改为「三份文档 amendment（ADR-X.22 SU 5→4 + json-assembly AC-12 5→4 + main spec `tlm-unit-frozen-surface` MODIFIED delta），C 实施前落盘，D-7 与 C 无强制序」（2026-12-15 补第三项） |
| N5 | 「wire-format 快照」未定义（头文件 hash vs TLP 字节流） | **采纳**：钉死 TLP 字节流 / 字段宽度清单（⛔ 头文件 hash） |
| N6 | AC-1「touch 后必红」不可 CI 执行 | **采纳**：拆为「存在 / 已跟踪 / baseline≠HEAD + 自证」；touch 降 design 手工 |
| N7 | AC-5「人为改动能捕获」未限类别 | **采纳**：限定可观测声明面/字段布局；注释/私有函数不要求 |
| N8 | 新脚本不进 ctest = 死脚本（Entry #358 先例） | **采纳**：AC-4①（ctest 注册 + 引用 + 自证）；优先既有 Catch2 载体 |
| N9 | 替代判据漏「声明面」 | **采纳**：AC-4④（成员函数 + override 集合） |
| N10 | AC-3 挡不住「整段删除」 | **采纳**：AC-3 加「must_not_change 仍 5 条 / must_change 仍 3 条」 |
| N11 | `cpptlm_emulator.h` 不在 frozen 向量（独立 case 守） | **采纳**：AC-2 事实纠正 |
| N12 | 失效注释（`sim_module.hh:105` / `test_nested_failure_propagation.cc:15`） | **采纳**：AC-8 注释同步 |
| N13 | 修好后守卫比契约更严（`[[deprecated]]` 例外） | **采纳**：AC-8 登记不对称 |
| N14 | 浅克隆 / ~30 测试 include 的成本 | **采纳**：风险表 R6 |
