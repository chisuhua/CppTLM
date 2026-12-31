## MODIFIED Requirements

### Requirement: e1-zero-regression (v1.1 保留)

本 change SHALL 不引入任何现有测试套件回归 (per AC-E1-5.1).

#### Scenario: 12 套件全绿

- **GIVEN** 修复后 build
- **WHEN** 跑 12 套件
- **THEN** 全绿, 0 回归:
  - `[pcie]` 430/430 / 36672 assertions
  - `[pcie-memory]` 17/17 / 48 assertions
  - `[minimal_dgpu_soc]` 12/12 / 66 assertions
  - `[realip]` ≥32 / ≥254 assertions (本 change +3 cases)
  - `[dgpu_soc_timing]` 37/37 / 12024 assertions
  - `[driver_visible]` ≥6 / ≥29 assertions (本 change +4 cases)
  - `[d1]` 3/3 / 6 assertions
  - `[d2]` 4/4 / 6 assertions
  - `[d3]` 4/4 / 19 assertions
  - `[router]` 9/9 / 51 assertions
  - `[phase6]` 9/9 / 69 assertions
  - `[realip][pin-contract][noc]` 5/5 / 31 assertions

#### Scenario: 死锁 fuzz 回归锁 `[noc][deadlock-fuzz]` (per proposal §"已知架构局限")

- **GIVEN** 修复后 build
- **WHEN** 跑 `[noc][deadlock-fuzz]` 套件 (3 cases: T1 SDMA bulk DMA fuzz + T2 SDMA 多任务 tag 压测 + T3 nullptr target 不 crash)
- **THEN** 全绿, 100 种子全部通过, 0 flake:
  - T1: `SocInternalNoc::flits_dispatched_()` 单增, 100 轮执行完毕无超时, 计数 `≤ 注入总数`
  - T2: 2 SDMA tasks (tag 0/1) 并发, 各自独立完成, fence 顺序正确
  - T3: 4 target 全 nullptr 时 100 种子 fuzz 注入 4 dst_node, 0 crash

#### Scenario: 4 frozen headers 零 diff (per AC-E1-1.4 + AC-E1-1.5)

- **WHEN** `git diff cpptlm_emulator.h pcie_endpoint_tlm.h pcie_display_device.hh pcie_bundles_tlm.hh` 跑
- **THEN** 0 行 diff
- **NOTE**: 23 ABI 现行依据 `ADR-088` §D5; frozen headers 现行依据 `ADR-X.22` V22-20 / `ADR-X.24` V24-7, 强制锁

#### Scenario: DataNoC 删除项确认 (v1.1 新增, per AC-E1-1.6 + AC-E1-6.2 + AC-E1-6.3)

- **WHEN** `find include/bundles/dgpu_soc_noc_bundles_tlm.hh` 跑
- **THEN** 0 匹配 (per AC-E1-1.6 dual bundle 删除确认)
- **WHEN** `git grep emit_noc_request` 跑
- **THEN** 0 匹配 (per AC-E1-6.3 PCIe Controller 不输出 NoC bundle)
- **WHEN** `git diff dgpu_board_shell.cc` 该行区域 0x00-0x100 跑
- **THEN** 0 改动 (per AC-E1-6.2 PT_BASE 硬编码 if/else 保留)

#### Scenario: openspec validate

- **WHEN** `openspec validate cpptlm-dgpu-soc-internal-noc-e1 --strict`
- **THEN** 退出码 0, 输出 "Change is valid"

#### Scenario: docs_sync_check

- **WHEN** `./scripts/test/docs_sync_check.sh --strict`
- **THEN** 退出码 0, 输出 "所有路径引用都有效"
- **NOTE**: 新 E.1 design doc 路径在 AGENTS.md / architecture.md 引用

---
