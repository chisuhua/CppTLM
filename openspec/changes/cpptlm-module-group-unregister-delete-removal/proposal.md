# cpptlm-module-group-unregister-delete-removal

**ac_sharing**: full
**source_improvement**: cpptlm-module-group-instance-registry-fix
**siblings**: []

## Why

`ModuleGroup::unregisterInstance` 会 **`delete` 它登记的 `SimObject*`**，而 `SimObject` 的所有权唯一属 `ModuleFactory` 的 `unique_ptr` —— 两者同时成立时，任何调用方都会触发**双重释放**。

- **事实**：`include/utils/module_group.hh` 的 `unregisterInstance` 实现为「`delete it->second` + 摘表」，而同文件的 `eraseInstance` 明确「只摘表不 delete（调用方拥有对象）」⇒ **同一张表上并存两种相反的所有权语义**。
- **该函数当前零生产调用点**（`grep -rn "unregisterInstance" src/ include/ test/` ⇒ 仅定义处）⇒ 修正**零回归**。
- **既有记录**：`ADR-X.23` F-12 已把它登记为 latent 面，并在「已接受债务」中明写「本 ADR 不修」⇒ 本 change 正是该债务的收敛动作。
- **决策依据**：`ADR-X.24`（Proposed）D3：「`unregisterInstance` 去 `delete` + `[[deprecated]]`，且**拆出为独立小 change 先行**」——理由是它**零调用点、不依赖域模型**，可独立于域重构先行落地。

## What Changes

**In Scope**:

- **语义修正**：`unregisterInstance` 改为**只摘表、不 delete**（与 `eraseInstance` 对齐），符号**保留**（兼容旧调用方）。
- **弃用标注**：加 `[[deprecated("ModuleGroup never owns objects; use eraseInstance() instead")]]` ⇒ 新代码走 `eraseInstance`。
- **所有权契约写明**：头文件注释明确「`ModuleGroup` **从不**拥有 `SimObject`；所有权唯一属 `ModuleFactory` 的 `unique_ptr`」。
- **判别用例**（`test/test_module_group.cc`）：析构探针 ⇒ 调 `unregisterInstance` 后对象**仍存活**（旧实现会析构 ⇒ 必红）。
- **编译诊断判据**（`scripts/test/module_group_deprecated_check.sh` + ctest 注册）：以 `-Werror=deprecated-declarations` 编译调用点 ⇒ **必须编译失败**（证明弃用标注真实生效）；不加该 flag 时**仅告警不失败**。
- **Out of Scope**：`ModuleGroup` 的域模型 / 组表 / 实例表结构（属 `ADR-X.24` D1/D2/D4 ⇒ 具名载体 `cpptlm-module-group-instance-registry-fix`）· `eraseInstance` 的调用点与语义 · `registerInstance` 的覆盖语义 · `ADR-X.23` 正文（已签批，⛔ 不改）。

**Out of Scope**:

- (no items specified)

## Capabilities

- **新获得**：**无新增能力**（`module-group-wildcard` spec 的 Requirements 不变）。
- **收敛的债务**：`ADR-X.23` F-12 的 latent 双重释放面（零调用点 ⇒ 修正零回归）。
- **行为变更（公开 API 语义）**：`unregisterInstance` 不再析构对象 ⇒ 未来若有人调用，**对象寿命由调用方负责**（与 `eraseInstance` 一致）。

## Impact

- **受影响文件**：`include/utils/module_group.hh`（语义 + 标注 + 注释）· `test/test_module_group.cc`（新增判别用例）· `scripts/test/module_group_deprecated_check.sh`（新增编译诊断闸）· `test/CMakeLists.txt`（ctest 注册）。
- **冻结面**：⛔ 不涉及任何 23-ABI 冻结头（`ADR-DGPU-08` §2.4 / `INV-CEP-07-IC5`）⇒ 冻结面零 diff。
- **main spec**：⛔ **无 delta** —— `openspec/specs/module-group-wildcard/spec.md` 的 Requirements（wildcard 展开 / 实例注册追踪）**不约束** `unregisterInstance` 的所有权语义（该语义此前只存在于头文件注释与 ADR 记录）⇒ 本 change 不改契约，仅收敛实现与注释。
- **兼容性**：符号保留 ⇒ 旧调用方**仍可编译**（仅多一条弃用告警）；若旧调用方依赖「被 delete」的副作用 ⇒ 语义变更（当前仓内**零**此类调用点）。
