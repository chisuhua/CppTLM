## MODIFIED Requirements

### Requirement: tlm-unit-poc-isolation-and-retirement

PoC SHALL 位于**独立 target**、**零注册**、**零冻结面改动**、**零既有测试删除**；退役 SHALL 走**分层 + 打标 + 入库清单 + 对账闸**。

#### Scenario: 独立 target 与零注册

- **WHEN** 检查 PoC 的构建与注册面
- **THEN** `include/poc/` + `src/poc/` SHALL 属**独立 STATIC target `cpptlm_poc`**
- **AND** `cpptlm_core` 与 `cpptlm_emulator` SHALL **零 PoC 符号**（`nm` 双向取证）
- **AND** PoC 类 SHALL **不进 `ModuleFactory`** ⇒ `--list-types` 输出与基线**逐行一致**
- **AND** 拓扑 SHALL 用**真实** `PortPair`/`MasterPort`/`SlavePort`/`StreamAdapter` 手工接线（⛔ 无 `leaf_->process()` 式直连）
- **AND** 4 个冻结头、`TxnBlock` 字段集、Bundle 结构体 SHALL **零 diff**

#### Scenario: 零 diff 守卫 SHALL 钉死基线且覆盖完整路径集

- **WHEN** 检查本 change 的改动面
- **THEN** 基线 SHALL **钉死**为常量 commit（照仓内既有「钉死基线」范式；环境变量**仅作调试覆盖**）
- **AND** ⛔ 基线**不得**用「与主干分支的合并基点」作缺省（change 合入主干后**必假红**），⛔ **不得**用「与当前 HEAD 的差异」（提交后恒绿 = 没有守门）
- **AND** 零 diff 路径集 SHALL **恰好 7 项**：4 个冻结头 + 事务身份投影头 + Bundle 族头 + 唯一身份 extension 头（2026-12-15：`include/framework/transaction_tracker.hh` 因 V-4/V-5 新增拆分/聚合 API 移出冻结集，替代判据 = V-4/V-5/V-8/V-19 用例；4 个冻结头路径 SHALL 为真实位置 `include/abi/cpptlm_emulator.h` / `include/tlm/gpu/pcie_endpoint_tlm.h` / `include/tlm/gpu/pcie_display_device.hh` / `include/bundles/pcie_bundles_tlm.hh`）
- **AND** PoC 源 SHALL **不进**生产库的核心源清单（判据 = 该清单里无 PoC 路径命中 —— 比符号表取证更直接，能覆盖「加了源但符号未被引用」的形态）

#### Scenario: 可丢弃性 SHALL 成立

- **WHEN** 删除 `include/poc/` + `src/poc/` + 2 个 PoC 测试文件 + 回退 2 处 CMake 改动
- **THEN** `cpptlm_core` 与 `cpptlm_emulator` 的符号表、`--list-types` 输出、4 个冻结头 SHALL **全部零变化**

#### Scenario: 零删除 + 分层对账

- **WHEN** 统计既有测试文件与 ctest 条目
- **THEN** 被删除的既有测试文件 SHALL 为 **0**
- **AND** ctest 条目 SHALL 获得 `family:*` LABEL（族 / 频率 / 强度 / 构建宿主 四维）
- **AND** `[legacy-path]` 用例数 SHALL == `test/LEGACY-PATH-MIGRATION.md` 行数（对账闸注册进 ctest）
- **AND** 退役 SHALL 走**分层 + 打标 + 入库清单 + 对账闸**（⛔ **不得**以删除文件实现退役）

#### Scenario: 二次绑定 SHALL fail-loud（与上游的有意分歧）

- **WHEN** 同一端口被**二次** `PortPair` 绑定
- **THEN** SHALL **当场** fail-loud（错误含单元名 + 端口名）
- **AND** 实施说明 SHALL 写明**与 gem5 的有意分歧**：gem5 允许覆盖并静默解绑旧对端 ⇒ ⛔ 不得拿 gem5 当「可以覆盖」的依据
- **AND** 本 PoC SHALL 只在**本地接线层**加守卫（⛔ 不改核心 `PortPair`；核心语义归装配面独立 change）
