# Session Handoff: d7 unfreeze — `pcie_endpoint_ip.hh` 解冻（2026-12-15 会话收口）

> **用法**：作为新会话第一条消息，或说「按 `.rddf/handoffs/2026-12-15-d7-unfreeze-pcie-endpoint-ip.md` 继续」。
> **基线**：`main` @ `101e6fe0`（2026-12-15）—— 本轮主线完成后的最新 commit；历史背景见被取代的 [`2026-12-14-module-group-and-gates.md`](./2026-12-14-module-group-and-gates.md) + 其附录。
> **状态**：`CURRENT`（2026-12-15）· **Supersedes**：`2026-12-14-module-group-and-gates.md`（其 P1-1 / P1-3 / P1-2-ppr18 均已收口）· **Entry point**：**yes**（索引 `.rddf/handoffs/README.md`）
> **性质**：跨会话上下文（⛔ 不是 ADR、不是验收报告）· 判据真源 = `.rddf/improvements/cpptlm-tlm-unit-d7-unfreeze-pcie-endpoint-ip.md`

**自检 4 条**（改本文件时对照）：① 命令在「仓根 + 已有 `build/`」下单跑或标明前置 ② 每条任务有 **角色 + 首条命令 + 完成判据** ③ 决策带可推翻/前置条件 ④ 数字带来源或现场取。

## 0. 运行前置

| 前置 | 检查 | 不满足时 |
|---|---|---|
| **cwd = 仓根** `/workspace/project/CppTLM` | `pwd` | 配置 `extends` / gate 脚本均仓根相对 ⇒ 非仓根会假红 |
| **`build/` 已配置** | `ls build/CMakeCache.txt build/bin/cpptlm_tests` | 无 `build/` ⇒ 先 `./build.sh`（全量较慢） |
| **`openspec` CLI** | `openspec --version` | 立项 / 校验依赖 |
| **ArchForge** | `ls -d "${ARCHFORGE_DIR:-/workspace/main/ArchForge}"` | 跨机需显式 `ARCHFORGE_DIR=`（默认 `/workspace/main/ArchForge`）；否则闸 SKIP 仍 rc=0 |

## 0.5 当前态快照

- `main` @ `101e6fe0`；**ahead origin/main ~24，未 push（push 前问用户）**。
- `openspec list` = **No active changes**；工作区仅 `.rddf/state/{role.json,role-claims.json}` 运行时 M（勿 checkout/stash）。
- `.rddf/state/.planner-handoff.json` 已刷新：`awaiting_builder = ["cpptlm-tlm-unit-d7-unfreeze-pcie-endpoint-ip"]`；`proposals_ready` 只余 d7。
- 当前 role.json = `general`（本 handoff 由 general 落盘）；新会话先看角色，按用户口令切 **builder**。

## 1. 已完成（⛔ 不重做）

1. **`cep-ssp-l3-judgeability` 已归档**（2026-12-15）：
   - 验收 `.rddf/reviews/cep-ssp-l3-judgeability-verify.md`：26 pass / 1 partial / 0 fail（AC-24 归档期第二次 `--update` 已由 Entry #583 闭合）。
   - 归档目录 `openspec/changes/archive/2026-12-15-cep-ssp-l3-judgeability/`（已 force-add）。
   - 7 件冻结面两次 `--update`：实施期 4 件（`bce430d9`）+ 归档期 3 件（`5dca78f5`）；归档基线 64→65；KPI 1/3→0/3；Entry #583。
   - 验证：ctest 全量 248/248（归档前）；归档后 245/246 + `cep_doc_ref_check` 豁免后单独复跑 Passed（等价 246/246）；`cep_e2e_reconcile_check` 正/变异 rc=0；`cep_freeze_check` rc=0。
2. **d7 AC-6 前置①②已落盘**：
   - ① `docs/adr/ADR-X.22-tlm-unit-assembly-surface-contract.md` 2026-12-15 SU：V22-20 冻结路径集 **5→4**（移除 `include/tlm/pcie/pcie_endpoint_ip.hh`；保留 4 头 = `include/abi/cpptlm_emulator.h` / `include/tlm/gpu/pcie_endpoint_tlm.h` / `include/bundles/pcie_bundles_tlm.hh` / `include/tlm/gpu/pcie_display_device.hh`）；同日联动 `ADR-X.24` 2026-12-15 SU（V24-7 同口径）。oracle 首轮 REJECT → 窄复审 APPROVE → critic APPROVE_WITH_CONDITIONS（0 BLOCKER）。审稿记录 `.rddf/reviews/ADR-X.22.md` §十三 + `ADR-X.24.md`；commit `6eb21833`。
   - ② `.rddf/improvements/cpptlm-tlm-unit-json-assembly.md` AC-12「真实 5 路径」→「真实 4 路径」；d7 improvement 同步校正：`:29/:93/:117`「无/无需 spec delta」→ **有 spec delta**；AC-6 扩为**三份前置**；锚点 `:163→:165`；commit `f6f50df4`。
3. **`cpptlm-tlm-unit-ppr18-two-bucket-cycle-report` 已实施并验收**（rdd-quick 轻量路径，无 openspec change）：实现 `684feea6`；报告 `.rddf/reviews/cpptlm-tlm-unit-ppr18-two-bucket-cycle-report-verify.md` AC-1~AC-7 全绿；状态行已回填，已移出 awaiting_builder。

## 2. 关键约束（d7，实施期不得改口径）

- **放开面 = 只放开 `include/tlm/pcie/pcie_endpoint_ip.hh`**；其余 4 头仍冻结（见上 4 路径）。**⛔ 不改 `simulate_instantiate` 签名**（`void(const json&)`）。
- **AC-6 第三前置尚未落盘**：`openspec/specs/tlm-unit-assembly-surface/spec.md:169` 的 `tlm-unit-frozen-surface` 正文仍写 5 路径 SHALL。
  - d7 P0 **必须手写** `openspec/changes/<d7>/specs/tlm-unit-assembly-surface/spec.md` 的 `## MODIFIED` delta：5→4 路径；保留 `:171` 签名句与 `:172` 假绿禁令不动。
  - ⚠️ d7 improvement **无 `**delta**` 声明行** ⇒ `generate_full_proposal.py` 不会自动产出该 delta ⇒ 手写（先例：l3 三 delta 手写）。
  - **delta 落盘前 ⛔ 不得改 `include/tlm/pcie/pcie_endpoint_ip.hh`**。
- **bogus path 根因**（improvement `:29` 表）：seam 3 条 + IC5 manifest 2 条（`pcie_bundles_tlm.hh` → `include/bundles/`；`pcie_endpoint_ip.hh` 项**删除**）；seam 的 `pcie_endpoint_ip.hh` 路径正确（`include/tlm/pcie/`），仅从 frozen 向量移除。
- A-13 `test/test_tlm_unit_kernel.cc` 的 `must_not_change` 同批移除 `pcie_endpoint_ip.hh`（仍留 5 条；`must_change` 3 条正控保留）。
- 替代判据优先既有 Catch2 case；新脚本须 ctest 注册 + 被 target 引用 + 自证；快照用 TLP 字节流/字段宽度清单（⛔ 头文件文本 hash）。
- 注释同步：`include/core/sim_module.hh:105`、`test/test_nested_failure_propagation.cc:15`；并按 ADR-X.22 SU / critic 交办补 `src/tlm/pcie/pcie_endpoint_ip.cc:187/:620`（`docs/implementation/module-param-baseline.md:119` 等指针登记）。

## 3. 下一步主线：d7 立项 → 实施

### 3.1 角色 / 首条命令
- 用户口令切 **builder**：
  ```bash
  ~/.config/opencode/scripts/role-switch.sh builder --by user --session "$OPENCODE_SESSION_ID" --state-root /workspace/project/CppTLM
  ```
- P0 立项（仓根）：
  ```bash
  bash ~/.agents/skills/rdd-workflow/skills/rdd-builder/scripts/phase0_approval.sh cpptlm-tlm-unit-d7-unfreeze-pcie-endpoint-ip --auto-approve
  ```
  ⚠️ P0 生成后检查/手写 `specs/tlm-unit-assembly-surface/spec.md`（`## MODIFIED Requirements`，标题 `tlm-unit-frozen-surface`，场景保留）；`openspec validate cpptlm-tlm-unit-d7-unfreeze-pcie-endpoint-ip --strict` 必须 valid。
- P1：`.rddf/plans/<d7>.md`（TDD 5 步）+ `tasks.md`；P1.5 执行模式。

### 3.2 P2 实施（AC-1~AC-8 要点）
- AC-1 ⭐ 假绿根治：守卫路径存在 + `git ls-files` 跟踪 + baseline≠HEAD 自证；`touch` 降级手工。
- AC-2：seam frozen 向量不再含 `pcie_endpoint_ip.hh`（仍 3 项：`pcie_endpoint_tlm.h` / `pcie_display_device.hh` / `pcie_bundles_tlm.hh`）；IC5 manifest 只剩 3 PCIe 头 + ABI（删 `pcie_endpoint_ip.hh` 项）；`cpptlm_emulator.h` 仍独立 case 守。
- AC-3：`must_not_change` 移 `pcie_endpoint_ip.hh`（仍 5 条）；`must_change` 3 条；`[tlm_unit][guard]` failures=0。
- AC-4：替代判据（TLP/字段宽度快照、23 ABI、`[pcie]`/`[e2e]`、`PcieEndpointIP` 成员/override 声明面）。
- AC-5：可观测声明面/字段布局变动可被捕获（纯注释/私有函数不要求）。
- AC-6：三份前置已列为 ①②③（③ d7 delta 落地后勾）；`grep` 可查。
- AC-7：`[cep][module-factory-seam]` / `[cep][null-engine]` / `[tlm_unit][guard]` failures=0；其余冻结头零 diff。
- AC-8：design.md 记录解冻理由 + 替代判据 + A-13 移除 + 既往 IC5 结论复核；登记「守卫比契约更严（`[[deprecated]]` 例外）」；注释同步含 `pcie_endpoint_ip.cc:187/:620`。

### 3.3 验证 / 收口
- `./build/bin/cpptlm_tests "[cep][module-factory-seam]"`、`"[cep][null-engine]"`、`"[tlm_unit][guard]"`、`"[pcie]"`、`"[e2e]"` 全绿；`ctest` 全量（注意 worktree 环境坑见旧附录 D）。
- verifier 验收报告 `.rddf/reviews/cpptlm-tlm-unit-d7-unfreeze-pcie-endpoint-ip-verify.md` → P3 archive；若新增 archive 目录须同步 `archive_verify_baseline.txt` + force-add；**d7 预期不触 CEP 冻结面**（无需 `cep_freeze_check --update`，除非真触）。
- 归档后回填 `ADR-X.20` V-10 子项 B / 相关状态（若 d7 使其闭合）。

## 4. 关键文件

- `.rddf/improvements/cpptlm-tlm-unit-d7-unfreeze-pcie-endpoint-ip.md`（已批准 · AC-1~AC-8 · AC-6 三前置）
- `.rddf/state/.planner-handoff.json`（已刷新：awaiting_builder = d7）
- `openspec/specs/tlm-unit-assembly-surface/spec.md:169`（`tlm-unit-frozen-surface` 待 d7 delta 改 4 路径）
- `docs/adr/ADR-X.22-tlm-unit-assembly-surface-contract.md`（2026-12-15 SU 文末）
- `docs/adr/ADR-X.24-module-group-assembly-scope.md`（2026-12-15 SU 文末）
- `docs/adr/ADR-DGPU-08-abi-freeze-policy.md` §2.4（`:110-117`；`:35/:289` 正确 bundles 路径；`:116` 笔误）
- `openspec/specs/cep-core-contracts/spec.md:165`（4 个 frozen headers）
- 相关测试：`test/test_cep_module_factory_seam.cc` · `test/test_cep_engine_and_numbering_contract.cc` · `test/test_tlm_unit_kernel.cc` · `test/test_nested_failure_propagation.cc` · `src/core/module_factory.cc` · `include/core/sim_module.hh` · `src/tlm/pcie/pcie_endpoint_ip.cc`

## 5. 待办 / 残留（不阻塞 d7）

- `ADR-DGPU-15:23`、`src/tlm/pcie/pcie_endpoint_ip.cc:187/:620`、`docs/implementation/module-param-baseline.md:119` 的「属 IC5 冻结头」失效复述：按 ADR-X.22 SU 交办登记指针待同步（d7 注释批次可一并处理）。
- `openspec/changes/archive/2026-12-10-cpptlm-tlm-unit-json-assembly/proposal.md:81` 历史「真实 5 路径」：历史记录不改（按新 SU 读）。
- `obj-cep-platform.md` Entry #579 ⑤ 的「5 路径零 diff」历史散文：按 ADR-X.22 2026-12-15 SU precedence 读，append-only 不改。
- `main` ahead ~24 未 push：push 前确认用户。
