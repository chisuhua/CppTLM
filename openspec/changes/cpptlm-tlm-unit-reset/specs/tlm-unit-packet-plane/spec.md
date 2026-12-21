## ADDED Requirements

### Requirement: tlm-unit-packet-reset

`TlmUnitPacketPort{Initiator,Target}::clearPending()` SHALL 释放入向队列内全部 Packet 并返回释放条数（空队列返 0、重复调用幂等）；端口析构 SHALL 调用 `clearPending()`。`TlmUnit::do_reset` SHALL 经 `PortManager::forEachMirroredPort` 对镜像的 TlmUnit Packet 端口统一 `clearPending()` 后再 `clearLocalTxns()`；`cleanupRootSubtree` SHALL 递归清理（带深度上限）；`cleanupRootLocalTxns()` SHALL 清理活跃本地条目并回基线。

#### Scenario: RESET-01 —— clearPending 释放队列（幂等/析构/池基线）

- **WHEN** `TlmUnitPacketPortInitiator/Target` 的入向队列为空，或投递 N 条 Packet 后调用 `clearPending()`，或端口对象析构（投递后直接析构）
- **THEN** 空队列 `clearPending()` SHALL 返回 0；投递 N 条后 SHALL 返回 N 且队列清空、全部 Packet 释放到 `PacketPool`（`current_usage()` 回 delta 基线）；再次调用 SHALL 返回 0（幂等）；端口析构 SHALL 调用 `clearPending()`（投递后析构 ⇒ 池回基线，无泄漏）

#### Scenario: RESET-02 —— TlmUnit::do_reset 经 PortManager 只读遍历统一排空镜像端口

- **WHEN** 任意 `TlmUnit` 子类（经 `mirrorExisting*Port` 注册的 TlmUnit Packet 端口，含未使用 helper 的既有子类与 `poc::`）执行 `do_reset`，或 `PortManager::forEachMirroredPort` 被调用，或 `cleanupRootSubtree` 清理 ≥3 层拆分树，或 `cleanupRootLocalTxns` 清理活跃本地条目
- **THEN** `do_reset` SHALL 通过 `PortManager::forEachMirroredPort` 遍历镜像端口，对 `TlmUnitPacketPortInitiator`/`TlmUnitPacketPortTarget` 调 `clearPending()` 后再 `clearLocalTxns()`（零迁移要求：未用 helper 的既有子类端口队列同样被排空）；`forEachMirroredPort` SHALL 为只读非拥有遍历（不修改/不删除 PortManager map，违不变量 #6 的释放清单禁令不成立）；`cleanupRootSubtree` SHALL 递归清理全部层级（深度上限 64）且无幽灵项；`cleanupRootLocalTxns()` SHALL 清理活跃本地条目对应全局子树并回账本基线
