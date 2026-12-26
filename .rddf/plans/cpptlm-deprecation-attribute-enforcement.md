# cpptlm-deprecation-attribute-enforcement: 实施计划

> **配套**: [`openspec/changes/cpptlm-deprecation-attribute-enforcement/`](../openspec/changes/cpptlm-deprecation-attribute-enforcement/)
> **单一真相源**: `openspec/changes/cpptlm-deprecation-attribute-enforcement/tasks.md`（plan 仅为执行入口）
> **生成时间**: 2026-12-26 · **生成方式**: rdd-builder P1（TDD 5 步结构）
> **关联 objective**: `objective-cpptlm-health-remediation` §5 · W1-C2
> **波次**: W1 · **优先级**: P0

## Goal（目标）

让 3 处 `[[deprecated]]` 属性在语言层真正生效（属性移到 `class` 之后），逐点处置生效后暴露的使用点警告（`src/` 裁决、`test/` 局部抑制、`include/` 注册点处置），并新增常驻闸防止「属性写在 class/struct 之前」的写法回归；零 ABI 改动、零方法签名改动、零编译错误、ctest 无回归。

完成定义（DoD）：proposal AC-1 ~ AC-9 逐条勾选（命令取数）+ `./build.sh` 0 error + ctest 失败集合 ⊆ 基线 7 条。

## 关键约束

| 约束 | 来源 |
|---|---|
| ⛔ 不改 `include/abi/cpptlm_emulator.h`（ABI 冻结面） | AC-3 |
| ⛔ 不改 3 个类的方法签名/实现（仅属性位置） | AC-4 |
| ⛔ 不引入全局 `-Wno-deprecated-declarations`（局部 `#pragma` 可，须带理由） | AC-8 |
| ⛔ 不改任何 ADR 决策（若需改「类是否应废弃」判定 ⇒ 停手转 architect `design_drift`） | proposal Impact |
| ⛔ 不删除 `PcieEndpointTLM` / 不整体迁移 27 处调用点 | proposal Out-Scope |

---

### Task 1: 3 处 `[[deprecated]]` 属性位置修正 + 失败基线

**Files:**
- Modify: `include/tlm_legacy/gpu/pcie_endpoint_tlm.h:57`
- Modify: `include/core/coherence_domain.hh:30`、`:55`

- [x] **Step 1**: 取失败基线：全量构建日志 `grep -c 'attribute ignored in declaration'` = **129**（3 处声明 × 重复 TU；⚠️ 原计划写「130」⇒ 实测 129，按实测修正）。
- [x] **Step 2**: 改 3 行为 `class [[deprecated(...)]] X`，仅动属性位置（每文件 1 行）。
- [x] **Step 3**: 增量构建 → `attribute ignored in declaration` == **0**；`-Wdeprecated-declarations` **> 0**（处置前 396 条覆盖 3 符号）。
- [x] **Step 4**: `git diff` 逐行确认：**方法签名/实现改动行 = 0** · `coherence_domain.cc` 零 diff · 属性位置修正 = **3 行**；⚠️ 「diff 行 ≤ 6」量化口径在 AC-6 处置义务下不可满足 ⇒ 已在 proposal AC-4 登记口径修正。
- [x] **Step 5**: defer commit。

### Task 2: 生效后警告的逐点裁决与处置（src/ 使用点）

**Files:**
- Modify: 视裁决而定（`src/core/module_factory_validate.cc` 等 `src/` 使用点）
- Modify: `include/chstream_register.hh`（若注册点产生警告）

- [x] **Step 1**: 解析全量构建日志里的 `-Wdeprecated-declarations`：按 文件 / 符号归类 ⇒ **396 条**（本次 3 符号）+ **9 条既有**。
- [x] **Step 2**: 逐条裁决 + 处置（裁决记录落验收报告）。⚠️ **In-Scope 2 (a)「撤销 deprecated 标记」未采纳** —— 撤销即改「该类是否应废弃」的 ADR 判定 ⇒ 撞 proposal Impact 红线 ⇒ 改走「保留标记 + 使用点局部抑制 + 逐点裁决记录」（proposal Capabilities 明列为本 change 产出）。
- [x] **Step 3**: 复跑构建（124 TU 全覆盖）⇒ 本次 3 符号弃用诊断 **0** 条；既有 9 条逐条登记（AC-6）。
- [x] **Step 4**: defer commit。

### Task 3: `test/` 使用点局部抑制（带理由注释）

**Files:**
- Modify: 产生 `-Wdeprecated-declarations` 的 `test/*.cc`（`#pragma GCC diagnostic push/ignored/pop`，逐文件，注明理由）

- [x] **Step 1**: 从构建日志列出需抑制的 test 文件清单 ⇒ **12 个**。
- [x] **Step 2**: 逐文件加**文件级** `#pragma GCC diagnostic push/ignored/pop` + 理由注释（⛔ 不动 CMake 全局标志；⛔ 不改测试语义）；另**移除** `test/test_param_effect_landing.cc` 上一个会话误加的 pragma（其 3 条警告全属既有 `GmmuTLM` ⇒ 本 change 不涉及 ⇒ 不掩盖）。
- [x] **Step 3**: 复跑构建 → 本次 3 符号警告 **0**；`grep -rn 'Wno-deprecated-declarations' CMakeLists.txt cmake/ test/` ⇒ **空**（AC-8）。
- [x] **Step 4**: defer commit。

### Task 4: 常驻闸「`[[deprecated]]` 不得写在 class/struct 之前」

**Files:**
- Create: `scripts/test/deprecated_attribute_position_check.sh`（或 `.py`）+ ctest 注册（`test/CMakeLists.txt`）

- [x] **Step 1**: 写失败用例/负例（属性在 class 之前 → 闸判红）。
- [x] **Step 2**: 实现闸（扫描面 + 排除项 + 正则同计划）⇒ 当前仓 **0 命中**绿。
- [x] **Step 3**: 注册 ctest 条目（`deprecated_attribute_position_check` + `_selftest`），实跑 **Passed**；负向自测 ✅（旧写法判红）。
- [x] **Step 4**: defer commit。

### Task 5: 收口验证（AC-3 / AC-7 / AC-9）

**Files:** （验证为主；若触发修整按 AC 处置）

- [x] **Step 1**: 构建 rc=0（AC-7）；`git diff --name-only | grep 'include/abi/'` ⇒ **空**（AC-3）。
- [x] **Step 2**: ctest 失败集合 ⊆ 基线 **7 条**（AC-9）；新增闸 **Passed**（AC-5）；Catch2 全量失败 **0 条新增**（基线 888824 assertions 全绿）。
- [x] **Step 3**: `grep -rn 'Wno-deprecated-declarations' CMakeLists.txt cmake/ test/` ⇒ **空**（AC-8）。
- [x] **Step 4**: proposal AC-1 ~ AC-9 逐条勾选（附取数输出）。
- [x] **Step 5**: defer commit（合成单一 commit）。
