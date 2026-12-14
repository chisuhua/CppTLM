# tasks — cpptlm-module-group-assembly-failure-rollback

> TDD 顺序：先建判别用例（应红）→ 再实现 → 变异必红 → 回归。

- [x] **T1 · 夹具（先红）**：`test/test_module_group_assembly_scope.cc` 新增 `V24-11-1` / `-1b` / `-2` / `-3` / `-4` / `-5` / `-8`（含 `HookProbeUnit` 探针）。先在**未实现**状态下跑 ⇒ `V24-11-1` / `-2` / `-5` 应红（现状即 S1）。
- [x] **T2 · `AssemblyContext` 扩展**：`OwnerSnapshot` + `ownerInstances` / `ownerGroups` / `detachOwner` / `restoreOwner`（`include/utils/module_group.hh`）。
- [x] **T3 · 装配器接线**：`instantiateAll` 入口改用 `detachOwner` 作 `AssemblyScope` 构造实参；`~AssemblyScope() noexcept` 按 ①→④ 顺序 + 降级告警（`src/core/module_factory.cc:203-228`）。
- [x] **T4 · 正向全绿**：`./build/bin/cpptlm_tests "[assembly-scope]"` 全绿。
- [x] **T5 · 变异（AC-7）**：⑴ restore 挪到 `committed` 之后 ⑵ `detachOwner` 拆到本代首次登记之后 ⇒ 各须令 `V24-11-1`/`-2` 之一转红；还原复绿。
- [x] **T6 · debug 断言**：恢复代键 + 「指针 ∈ `instances`」（`design.md` §4）。
- [x] **T7 · 回归 + 冻结面**：`V24-3` 系列 + `[module],[group]` + `[pcie]` + `[json-assembly]` 全绿；`bash scripts/test/cep_freeze_check.sh` 通过；`V24-7` 复跑并在其回填注追加「白名单已按 2026-12-14 SU 扩展」。
- [ ] **T8 · 收口**：验收报告落 `.rddf/reviews/`（逐条 AC + 变异记录 + 遗留清扫）· `openspec validate cpptlm-module-group-assembly-failure-rollback` 通过 · 归档。
