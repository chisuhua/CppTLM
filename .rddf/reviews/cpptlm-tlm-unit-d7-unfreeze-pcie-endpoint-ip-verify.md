# verify · cpptlm-tlm-unit-d7-unfreeze-pcie-endpoint-ip

> **change**: `cpptlm-tlm-unit-d7-unfreeze-pcie-endpoint-ip`
> **判据来源**: `proposal.md` `## Acceptance`（AC-1 ~ AC-8；AC-3 / AC-6 已按 2026-12-15 修订口径）—— 优先级 1（用户本次未另给验收条件）
> **实现锚点**: `e368e502352c3e5ce95e004296db092e5d0d6c5a`（lightweight 实施直接落 main；验证前补建 `openspec/cpptlm-tlm-unit-d7-unfreeze-pcie-endpoint-ip` 锚点分支指向当前 HEAD，base 记 `5e885653`）
> **判定落盘**: `.rddf/state/verifier/.ac-verdict-cpptlm-tlm-unit-d7-unfreeze-pcie-endpoint-ip.json`（schema v2，`verification_state=passed`，`failed_acs=[]`）
> **已用轮次**: 1 / 3（`RDDF_VERIFIER_MAX_LOOPS=3`）

## 1. 判定汇总

**8 / 8 AC pass，0 fail**（`rddf rdd-verify` 实跑：`aggregate exit 0 (states: ['passed'])`，loop state `route=archive-ready`）。

| AC | 主题 | 判定 | 关键证据 |
|---|---|---|---|
| AC-1 | 假绿根治（exists + tracked + baseline≠HEAD） | pass | 3 文件 `require_exists_and_tracked` + `rev-parse HEAD` 断言；`[d7]` 3 cases / 31 assertions 绿 |
| AC-2 | 放开面精确 + IC5 对齐 | pass | seam frozen 恰 3 个真实 PCIe 头；IC5 manifest 仅 3 头 + ABI 独立 case；`[cep][module-factory-seam]` 12/359 + `[cep][null-engine]` 8/1261 绿 |
| AC-3 | A-13 同批（4 冻结头 + 3 正控） | pass | `must_not_change` 4 条 / `must_change` 3 条；`[tlm_unit][guard]` 16/196 绿 |
| AC-4 | 替代判据完备可执行 | pass | `D7-AC4④` 声明面 / `D7-AC4①` Bundle 宽度快照 + TLP golden 载体；`[pcie]` 453/36777 + `[e2e]` 159/7548 绿 |
| AC-5 | 负控（声明面 / 字段布局改动可捕获） | pass | 改 `tick()` 签名 ⇒ 列表不等；改 `trans_id` 宽度 ⇒ 快照不等；纯注释改动不触发 |
| AC-6 | 四份文档 amendment | pass | ADR-X.22 SU 4 路径（`:539-543`）；json-assembly AC-12 4 路径（`:114`）；两份 delta 存在；`openspec validate --strict` valid |
| AC-7 | 零回归 | pass | 三组测试全绿；4 冻结头相对基线 `3735f9f` 零 diff（`git diff --name-only` 输出为空） |
| AC-8 | provenance + 不对称登记 + 注释同步 | pass | design.md §2~§4；`sim_module.hh:108` / `test_nested_failure_propagation.cc:14` / `pcie_endpoint_ip.cc:187,620` / `module-param-baseline.md` B-22 已同步 |

## 2. 逐条取证（实测命令）

- **AC-1**：`grep -n "require_exists_and_tracked" test/test_cep_module_factory_seam.cc test/test_cep_engine_and_numbering_contract.cc test/test_tlm_unit_poc_verification.cc` → 3 文件辅助函数 + 调用点均含 `std::filesystem::exists` + `git ls-files --error-unmatch`；`grep -n "rev-parse HEAD" ...` → seam:249 / engine:234 / poc_verification:321 三处 baseline≠HEAD；`./build/bin/cpptlm_tests "[d7]" -r compact` → `All tests passed (31 assertions in 3 test cases)`；5 条守卫路径（4 头 + `include/tlm/pcie/pcie_endpoint_ip.hh`）均真实存在且已跟踪。
- **AC-2**：`test/test_cep_module_factory_seam.cc:146-150` frozen = `tlm/gpu/pcie_endpoint_tlm.h` / `bundles/pcie_bundles_tlm.hh` / `tlm/gpu/pcie_display_device.hh`（无 `pcie_endpoint_ip.hh`）；`test_cep_engine_and_numbering_contract.cc:241-245` manifest 仅 3 个 PCIe 头（无 `pcie_endpoint_ip.hh` 项）；`cpptlm_emulator.h` 由独立 case 守；`[cep][module-factory-seam]` → `All tests passed (359 assertions in 12 test cases)`；`[cep][null-engine]` → `All tests passed (1261 assertions in 8 test cases)`。
- **AC-3**：`test/test_tlm_unit_kernel.cc:818-840` `must_not_change` = 4 个冻结头（`cpptlm_emulator.h` / `pcie_endpoint_tlm.h` / `pcie_display_device.hh` / `pcie_bundles_tlm.hh`），`must_change` = 3 条；`[tlm_unit][guard]` → `All tests passed (196 assertions in 16 test cases)`。
- **AC-4**：`grep -n "D7-AC4" test/test_tlm_unit_kernel.cc` → `:1765` 声明面 / `:1799` Bundle 宽度快照；`[d7]` 绿；`[pcie]` → `All tests passed (36777 assertions in 453 test cases)`；`[e2e]` → `All tests passed (7548 assertions in 159 test cases)`；TLP golden fixture 由 `test/test_pcie_tlp_codec_wire_format.cc` 消费（`4kb_mwr_32bit.hex` / `64b_mrd_32bit.hex` / `64b_cpld.hex`）。
- **AC-5**：`test_tlm_unit_kernel.cc:1786-1796`（`void tick() const override;` 变异 ⇒ 声明面列表不等；注释前缀不改变签名列表）；`:1814-1819`（`trans_id` 32→64 变异 ⇒ 宽度快照不等）。
- **AC-6**：`ADR-X.22` `:539-543`（V22-20 有效真实路径 = 4 条，`pcie_endpoint_ip.hh` 移出）；`.rddf/improvements/cpptlm-tlm-unit-json-assembly.md:114`（AC-12 已改「真实 4 路径零 diff」）；`openspec/changes/cpptlm-tlm-unit-d7-unfreeze-pcie-endpoint-ip/specs/tlm-unit-assembly-surface/spec.md` 与 `.../tlm-unit-poc-verification/spec.md` 两份 `## MODIFIED` delta；`openspec validate cpptlm-tlm-unit-d7-unfreeze-pcie-endpoint-ip --strict` → `Change ... is valid`（rc=0）。
- **AC-7**：`git diff --name-only 3735f9fdb684d03a2c0720f8eb3f8f36aeed6b1f -- include/abi/cpptlm_emulator.h include/tlm/gpu/pcie_endpoint_tlm.h include/tlm/gpu/pcie_display_device.hh include/bundles/pcie_bundles_tlm.hh` → 输出为空。
- **AC-8**：`design.md` §2「既往 IC5 结论复核」/ §3「替代判据」/ §4「A-13 移除与守卫不对称登记」均在位；失效注释同步四处（`include/core/sim_module.hh:108`、`test/test_nested_failure_propagation.cc:14`、`src/tlm/pcie/pcie_endpoint_ip.cc:187,620`、`docs/implementation/module-param-baseline.md` B-22）。

## 3. 失败项与路由

无（`failed_acs = []`），未触发回环（1/3 轮）。

## 4. 遗留清扫（本次范围）

| 检查 | 结果 |
|---|---|
| TODO / FIXME / 半截实现 | 本次 d7 改动面 grep 0 命中 |
| 注释掉的代码 | 无 |
| 临时调试日志 | 无 |
| 被 skip 的测试 | 无 |
| 未替换的 mock | 无 |
| 临时 fallback 分支 | 无 |
| 空目录 | 无残留空 `specs/` 目录 |

## 5. 备注（非 AC 失败）

- **锚点补建**：d7 实施直接落 main（无 worktree）；验证前补建本地分支 `openspec/cpptlm-tlm-unit-d7-unfreeze-pcie-endpoint-ip`（tip = `e368e502`）并在 builder handoff 补记 `execution_mode_decision = {mode: lightweight, branch_base_sha: 5e885653}`，供归档门 freshness 校验；归档后由 P3 清理。
- d7 期间同日并入的覆盖补全（`f943915f`）与 legacy cleanup 归档提交（`7c525c90` 等）不在本 change AC 范围，不改变判定；其独立跟踪/回填见后续任务。
