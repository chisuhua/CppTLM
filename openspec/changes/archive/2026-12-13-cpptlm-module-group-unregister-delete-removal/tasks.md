# 任务 — `cpptlm-module-group-unregister-delete-removal`

## T1 · 实现（`include/utils/module_group.hh`）

- [x] T1.1 `unregisterInstance` 去掉 `delete`（只摘表，与 `eraseInstance` 对齐）
- [x] T1.2 加 `[[deprecated("ModuleGroup never owns objects; use eraseInstance() instead")]]`
- [x] T1.3 注释写明所有权契约（`ModuleGroup` 从不拥有 `SimObject`；所有权唯一属 `ModuleFactory` 的 `unique_ptr`）+ 指向 `ADR-X.24` D3 / `ADR-X.23` F-12

## T2 · 判别用例（`test/test_module_group.cc`）

- [x] T2.1 探针派生类（静态析构计数）
- [x] T2.2 判别用例：`unregisterInstance` 后对象**仍存活**（析构计数 0）+ 已摘表 + 指针可解引用（⛔ 旧实现必红）
- [x] T2.3 文件内局部抑制弃用告警（仅本文件）+ 原因注释

## T3 · 编译诊断闸（`scripts/test/module_group_deprecated_check.sh`）

- [x] T3.1 `-Werror=deprecated-declarations` 编译调用点 ⇒ **必须失败**
- [x] T3.2 不加该 flag ⇒ **必须成功**且输出含 `deprecated` 告警
- [x] T3.3 注册为 ctest（`test/CMakeLists.txt`）

## T4 · 验证

- [x] T4.1 构建（`cmake --build build -j2`）
- [x] T4.2 `[module][group]` 标签全绿
- [x] T4.3 编译诊断闸 rc=0（ctest 单跑）
- [x] T4.4 零回归差集：`[json-assembly]` / `[b7-ambiguity]` 全绿（`unregisterInstance` 不参与装配路径 ⇒ 预期零影响）
- [x] T4.5 冻结面零 diff（23-ABI 两组 5 路径）

## T5 · 收口

- [x] T5.1 验收报告落 `.rddf/reviews/cpptlm-module-group-unregister-delete-removal-verify.md`
- [x] T5.2 归档（`openspec archive`）⇒ delta 合入（本 change **无 main-spec delta** ⇒ 归档不产生 spec 变更）
- [x] T5.3 回填 `ADR-X.24` SU（D3 已落地）+ improvement 的 AC 状态
