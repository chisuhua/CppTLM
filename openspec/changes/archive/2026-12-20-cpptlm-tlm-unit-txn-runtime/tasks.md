## Tasks

- [x] ### Task 1: 核心实现与契约落地（AC-1 / AC-2 / AC-3 / AC-4 / AC-5）
  - `include/core/tlm_unit.hh`：本地运行时表（active 冲突 / completed 墓碑）、入口守卫（只读；Late/Unknown/ingress）、自发事务 helper、`cleanupRootSubtree`、`do_reset`、稳定 tick 排序
  - 四角色账本协议复用 `TransactionTracker`（`split_transaction` / `complete_child` / `remove` 不级联）；`TlmUnitPacketShell` 继承基类默认 `do_reset`
- [x] ### Task 2: 正负例测试与回归验证（AC-1 / AC-2 / AC-3 / AC-4 / AC-5）
  - `test/test_tlm_unit_json_assembly.cc` 的 `[x25-txn]`：V25-4 守卫/墓碑/`cleanupRootSubtree`、V25-5 自发事务、V25-10 tick 稳定顺序
  - `test/test_tlm_unit_typical_modules.cc`：多 outstanding 乱序 + 同 tick 重入 + Merger 冲突；`test/test_tlm_unit_leaf_shell_pilot.cc`：ingress 壳业务拒绝后账本/池清零 + 合法请求可通
  - 多 bank 独立 reset + 跨 bank 迟到响应隔离（`[x25-blueprint]`）
- [x] ### Task 3: 契约与状态同步（AC-5）
  - delta：`openspec/changes/cpptlm-tlm-unit-txn-runtime/specs/tlm-unit-kernel/spec.md`；ADR SU：`ADR-X.18` / `X.20` / `X.21` / `X.25`；doc20/README 状态指针
  - 验证：`openspec validate cpptlm-tlm-unit-txn-runtime --strict` 通过；`[x25-txn]` 全绿
