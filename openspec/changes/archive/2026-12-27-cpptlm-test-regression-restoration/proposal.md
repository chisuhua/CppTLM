# cpptlm-test-regression-restoration

**ac_sharing**: full
**source_improvement**: cpptlm-test-regression-restoration
**siblings**: []

## Why

**不做的代价**：① 「407 个测试文件 / 0 known flaky / 零债务」这套说法会被**注释掉的测试**证伪
⇒ 团队按「测试都在」的假设做决策 ⇒ 契约改动不会变红；② 6 处环境 SKIP 让 CI 的绿**不包含** IOMMU /
dma_translate 的真实板级路径 ⇒ 绿灯覆盖面被高估；③ `cpptlm/tests/` 的 2 个失败是**已经发生但无人知道**的失败
⇒ 「0 known flaky」的声明本身就有未登记的例外。

**为什么「注释掉的测试」比「没有测试」更危险**：没有测试 ⇒ 大家都知道没测；
注释掉的测试 ⇒ 文件里有 ⇒ 读代码的人以为**测过了** ⇒ 反而**降低**警惕。

**为什么 4.5 必须二选一而不是「先修 import 再决定」**：留着不跑 = 假绿；只修 import = 让一个
**已 deprecated 的模块**继续占用维护面 ⇒ 正确的处置是先按「它还要不要存在」裁决，再决定修不修 import。
⇒ 本 change 把两件事做成**互斥分支**，交由用户裁决（AC-6）。

**为什么桩替代面要补真实对照**：本仓的 `test/mock_modules.hh` 是**合理**的框架级手段
（`test_connection_resolution.cc` · `test_config_inheritance.cc` 用它做连接解析/配置继承是恰当的），
但 `test_response_path.cc`（响应链）与 `test_stats_accuracy.cc`（统计口径）**声称验证的是真实路径**，
实际只验了端口 plumbing ⇒ **测试名承诺 > 断言实际** ⇒ 这是最隐蔽的一类债。

**为什么不做覆盖率工程**：本仓**已有** 407 文件 / 100K 行测试 ⇒ 覆盖率百分比不是问题；
**问题是「有测试但不执行 / 执行但不断言 / 断言但太宽」** ⇒ 针对性修这 3 类比追数字更有价值。
…

> 完整 Why 见 `.rddf/improvements/cpptlm-test-regression-restoration.md`

## What Changes

**In Scope**:

- **In-Scope**：
  1. **4 个被注释的 `TEST_CASE`**：先核对**当前 API 契约**（不是照抄注释里的旧签名），
     再**恢复执行**；若 API 已变 ⇒ 按新契约**重写**（登记为 scope-change）。
  2. `test/test_packet_pool.cc:167` 的 `REQUIRE(true)` 占位 → **真实断言**（`PortStats` E2E delay 累积）。
  3. **9 个 SUCCEED-only 空壳**：≥7 个补**行为断言**（状态 / 计数 / 输出值）；余下 ≤2 个经用户裁决
     改为**显式登记的 deferral**。
  4. **6 处环境型 SKIP** 分离：改为「**前置检查 + 独立标签**」⇒ CI 能区分「环境不可用」与「功能失败」。
  5. **`cpptlm/tests/` 处置**：**二选一** —— (a) 纳入 `test.sh` 的 pytest 调用 + 修 `topologies.py` 的 import；
     (b) **整目录退役**（`cpptlm.config` 已 deprecated）⇒ ⛔ 不允许「留着但不跑」。
  6. `test/mock_modules.hh` 的**桩替代面**：为 `test/test_response_path.cc` · `test/test_stats_accuracy.cc`
     补 1 条**真实模块**（CacheTLM / RouterTLM / MemoryTLM）端到端对照用例。
- **Out-Scope**：
  - ⛔ **不新建 `.disabled` 测试**（AGENTS.md 明令：「新增 `.disabled` 测试」是反模式；
    `docs-archived/disabled-tests/` 是**归档区**，不是新债的容身处）。
  - ⛔ **不删除被注释的测试而不替代**（要么恢复、要么按新契约重写、要么显式 deferral —— 三选一，不许消失）。
  - ⛔ **不改任何 ADR / spec 的判据**（只改测试的执行与断言形态）。
  - ⛔ **不追求覆盖率数字**（本 change 只针对**已识别的具体缺口**；覆盖率百分比是独立工程量）。

**Out of Scope**:

- (no items specified)

## Capabilities

- **新增**：
- **「测试名承诺 vs 断言实际」的对账判据** —— 一条常驻闸，断言本仓无「只 `SUCCEED` / 只 `REQUIRE(true)`」
- **「环境不可用」与「功能失败」的 CI 分离机制**。
- **恢复**：4 项 TlmUnit 族回归保护 · 1 项 `PortStats` E2E delay 保护 · 真实响应链与统计口径的对照保护。
- **裁决**：`cpptlm/tests/` 孤儿套件的存废。

## Impact

- **正面**：
  - 「0 known flaky / 零债务」的说法重新**成立且可机判**。
  - 4 项 TlmUnit 契约（`ADR-X.18` / `X.21` / `X.22` 族）恢复回归保护 ⇒ 后续 TlmUnit 改动有网。
  - 6 处 IOMMU / dma_translate 路径的覆盖从「假的」变成「真的或显式未覆盖」。
- **负面 / 风险**：
  - **恢复被注释的测试可能立刻变红** —— ⛔ 若变红，说明实现与注释里描述的契约已不一致 ⇒
    **这是发现真债的时刻**，须按「当前 API 契约」判定是**实现漂移**（改实现）还是**契约演进**（改测试 + 登记 scope-change），
    ⛔ **不得为了让测试变绿而改断言**。
  - `cpptlm/tests/` 若选「退役」，会**移除**部分测试覆盖（该模块已 deprecated 3 年 ⇒ 覆盖价值低，但需显式登记）。
  - 桩 vs 真实对照用例**依赖真实模块** ⇒ 测试时长增加（需在 CI 预算内）。
- **影响面**：`test/`（7 个文件 + 目录级处置）· `scripts/test/test_off.sh` · 1 处 `cpptlm/config/` 处置。
  **零生产代码改动**（除非 AC 判定为实现漂移 ⇒ 那是**发现驱动的改动**，须单独说明）。

## Acceptance

- [ ] **AC-1**：**4 个注释回归全部可执行** —— 取数：`test/test_phase6_regression.cc` 中
      `REGRESSION: Packet transaction_id` / `Packet 分片支持` / `ErrorContextExt 创建` / `交易 + 错误集成`
      4 个 `TEST_CASE` 在**未被注释**状态下出现在 Catch2 的测试列表中
      （`./build/bin/cpptlm_tests --list-tests | grep -c 'REGRESSION:'` ≥ 4），
      且这 4 个用例**各自至少 1 条 `REQUIRE`**。
- [ ] **AC-2**：`test/test_packet_pool.cc` 内**无 `REQUIRE(true)`** —— 取数：
      `grep -n 'REQUIRE(true)' test/test_packet_pool.cc` 输出为空；且 `MasterPortStats_EndToEndDelay`
      的断言是**具体数值**断言。
- [ ] **AC-3**：**9 个空壳中 ≥7 个有行为断言** —— 取数：逐个 grep 该文件内是否含
      `REQUIRE` / `CHECK` / `STATIC_REQUIRE`；剩余 ≤2 个在验收报告里有**用户裁决的 deferral 记录**
      （含 {项, 理由, 被否掉的替代方案, 接受人, 到期复核点}）。
- [ ] **AC-4**：**无弱断言回潮** —— 取数：全量 `test/test_*.cc` 中 `REQUIRE(true)` / `CHECK(true)` 命中数 = **0**
      （基线 ≥1）；且「非负 / 非空」类断言的**新增**数为 0。
- [ ] **AC-5**：**6 处环境 SKIP 已分离** —— 取数：CI 输出中该 6 个用例出现在**独立标签**下；
      「环境不可用」与「功能失败」在 CI 报告中**可区分**（⛔ 不得都记为 Skipped）。
- [ ] **AC-6**：**`cpptlm/tests/` 已裁决并落地** —— 取数：二选一的**可机判证据**：
      (a) `scripts/test/test_off.sh` 的 pytest 调用含 `cpptlm/tests/` 且 `pytest cpptlm/tests/ -q` **全绿**；
      或 (b) `cpptlm/tests/` 目录**不存在**且 `cpptlm/config/topologies.py` 的 import **已移除**
      （随模块退役）；⛔ 「留着但不跑」判失败。
- [ ] **AC-7**：**桩 vs 真实对照已补** —— 取数：`test/test_response_path.cc` 与 `test/test_stats_accuracy.cc`
      各有 ≥1 条**不使用 `mock_modules.hh`** 的用例（grep 该文件内 mock 引用与新用例并存）。
- [ ] **AC-8**：**ctest 无回归** —— 取数：全量 ctest 的失败条目集合 ⊆ 修复前的 7 条（⛔ 不得新增失败）。
- [ ] **AC-9**：**零 `.disabled` 新增** —— 取数：`git status --short | grep '\.disabled'` 输出为空；
      `docs-archived/disabled-tests/` 的文件数不增。
- [ ] **AC-10**：**零 ADR / spec 判据变更** —— 取数：`git diff --name-only | grep -E 'docs/adr/.*\.md$|openspec/specs/.*\.md$'`
      输出为空。

