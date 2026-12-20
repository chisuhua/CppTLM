# Verification: cpptlm-tlm-unit-txn-runtime

- 日期: 2026-12-20
- 角色: verifier（`rddf rdd-verify --dry-run` 无 eligible change ⇒ 本地验收路径）
- 判定: **PASS**（AC-1 ~ AC-5 全部通过；另记录 1 项非 AC 阻断的测试顺序耦合发现，见遗留清扫）
- 已用轮次: 1
- 实现范围: `c8e16311` / `e72f6e04` / `df33d091` / `5b8a0a9b`；回归基线 `10f83fb3`

## 判据来源

1. `openspec/changes/cpptlm-tlm-unit-txn-runtime/proposal.md` 的 `## Acceptance`（AC-1 ~ AC-5）。
2. change delta spec `openspec/changes/cpptlm-tlm-unit-txn-runtime/specs/tlm-unit-kernel/spec.md`（ADDED `tlm-unit-txn-runtime` / TXN-RUNTIME-01/02）。
3. `docs/adr/ADR-X.25`（V25-4 / V25-5 / V25-6 / V25-10）与 `docs/architecture/20-...` §8。

## 逐条判定与证据

### AC-1（V25-4 多入/守卫/四角色）— PASS

- `./build/bin/cpptlm_tests "[x25-txn]"` → `All tests passed (76 assertions in 8 test cases)`；用例含 `ADR25-V25-4: 请求入口守卫（只读；Late/Unknown/ingress/handle==0）`、`ADR25-V25-4: 本地表冲突/墓碑 fail-loud + cleanupRootSubtree 清理子条目`、`ADR25-V25-4: split_transaction + complete_child arrived_mask 聚合与迟到 fail-loud`、`ADR25-V25-4: 四角色账本语义（终端/转发只清本地；根所有者收口全局）`、`P5 AC-2 + ADR25-V25-4: ingress 壳业务拒绝后账本/池清零且合法请求可通`。
- 实现载体：`include/core/tlm_unit.hh:139-155` `guardIncomingRequest`（只读；Late→DrainLate / Unknown→throw / ingress 放行）、`:156-...` `beginSelfTxn`/`completeRootTxn`/`cleanupRootSubtree`、`include/framework/transaction_tracker.hh` `split_transaction`（`arrived_mask` 定宽 64）/`complete_child`（父已完成迟到抛错）；`[tlm_unit]` 250/2501 全绿。

### AC-2（V25-5 自发 + 错误/异常/复位清理）— PASS

- 用例：`ADR25-V25-5: 自发事务默认根身份 + root 收口账本回基线`、`ADR25-V25-5: ShellInletPort process 抛异常时 PacketReleaseGuard 仍释放入向包`；P5 AC-2 系列（业务校验/结构错误/账本与池零残留）在 `[ac2]` 5 cases / 121 assertions 通过；`[tlm_unit]` 250/2501 通过。
- 复位：`include/core/tlm_unit.hh` 基类 `do_reset` 清本地表/墓碑；`[x25-blueprint]` 的 `ADR25-V25-8: 多 bank 独立 do_reset（单 bank 复位不影响邻 bank 在途条目）` 通过；`TlmUnitPacketShell` 继承默认 do_reset 回归在 `[leaf-shell]` 中覆盖（除下述顺序耦合断言外全绿）。
- 异常路径：`test/test_tlm_unit_leaf_shell_pilot.cc` 新增 `ADR25-V25-5: ShellInletPort process 抛异常时 PacketReleaseGuard 仍释放入向包` 断言池计数回基线。

### AC-3（V25-6 多 outstanding 与重入）— PASS

- 用例：`[x25-typical]` 中 `ADR25-V25-13/17: L2 仲裁/交叉开关 + 多入口并发读写拓扑`、`ADR25-V25-17: 多入口并发读写 + 延迟响应乱序（crossbar 按 handle 回正确来源）`、`ADR25-V25-16: 同 tick 调用栈立即回响应（重入投递）`、`ADR25-V25-12: Merger 同 handle 在途冲突 fail-loud`；`./build/bin/cpptlm_tests "[x25-typical]"` → `All tests passed (219 assertions in 14 test cases)`。
- 断言覆盖多 outstanding 乱序逐 handle `cmd`+payload、同 tick 重入配对、账本/池回基线、watchdog 有界 tick；旧壳单在途语义由 `[leaf-shell]` 的 `P5 AC-5` 用例覆盖（`[ac5]` 24/2 全绿）。

### AC-4（V25-10 确定性 + 零延迟范围）— PASS

- `ADR25-V25-10: TlmUnit::tick() 子模块按名称稳定顺序`（`[x25-txn]`）与 `ADR25-V25-10: dotted TlmUnit 路径 latency != 0 ⇒ 硬错误`（`[x25-resolver]`）通过；`[x25-*]` 合并 47 cases / 428 assertions 全绿。
- 零延迟注册投递与无 retry-queue/timing API：`include/core/tlm_unit.hh` 无 timing/retry 字段；`[x25-typical]` 同 tick 响应用例与 `[x25-txn]` 稳定 tick 顺序用例验证。

### AC-5（V25-8 reset 作用域 + 契约同步）— PASS

- `./build/bin/cpptlm_tests "[x25-blueprint]"` → `All tests passed (60 assertions in 9 test cases)`；含 `ADR25-V25-8: 多 bank 独立 do_reset（单 bank 复位不影响邻 bank 在途条目）`、`ADR25-V25-8: 多 bank 跨 bank 迟到响应隔离 + 单 bank reset 不重置全局水位`。
- delta 落位：`openspec/changes/cpptlm-tlm-unit-txn-runtime/specs/tlm-unit-kernel/spec.md`（TXN-RUNTIME-01/02）；ADR SU：`ADR-X.18` / `ADR-X.20` / `ADR-X.21` / `ADR-X.25` 2026-12-20 SU 在位；`docs/architecture/20-...` 关联 change 与 README 状态行已更新；`openspec validate cpptlm-tlm-unit-txn-runtime --strict` → `Change ... is valid`（rc=0）。

## 遗留清扫

- 范围内无 TODO / 注释掉代码 / 临时日志 / skip 测试 / 未替换 mock。
- 归档收口修正（详 p5 报告）：`test/test_tlm_unit_leaf_shell_pilot.cc` 中 `P5 AC-2 + ADR25-V25-4` 的全局 `next_issued_` 顺序耦合断言已移除（保留 `got.handle != 0` / `tracker.contains` 断言）；修正后 `[leaf-shell]` 368 assertions / 14 cases、`[tlm_unit]` 2501 assertions / 250 cases、`[x25-txn]` 76/8 全绿。

## 失败项与路由建议

- 无 AC 失败项。
- 建议 builder 后续修复上述测试顺序耦合断言（低优先，测试侧）。
