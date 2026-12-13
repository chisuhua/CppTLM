# 验收报告 — `cpptlm-module-group-unregister-delete-removal`（D3 · `ModuleGroup::unregisterInstance` 去 `delete`）

> **change**：`openspec/changes/cpptlm-module-group-unregister-delete-removal/`（2026-12-13 立项 · `skip_specs: true` ⇒ **无 main-spec delta**）
> **决策依据**：`ADR-X.24`（Proposed）D3 · `ADR-X.23`（Accepted）F-12「已接受债务」
> **验收人**：builder（角色内建验收面）· **日期**：2026-12-13
> **基线**：`main` `d84d0613` + 本 change 的实现改动（未提交时的工作树）

## 〇、判据来源

- **AC-1 ~ AC-5 的载体** = 归档 change `cpptlm-module-group-unregister-delete-removal` 的 `design.md` §2「判据设计（两把尺子）」（运行时析构探针 + 编译期弃用标注闸）与 §3 边界表 B1 / B2 / B4；`tasks.md` T5.1 落本报告。归档件路径 = `openspec/changes/archive/2026-12-13-cpptlm-module-group-unregister-delete-removal/`（⛔ 归档目录不入库，per `.gitignore:64`）⇒ **权威副本 = 本仓 git 历史**（实现 commit `6be4875d` · 归档 commit `cedcf3a3`）。
- **决策真源** = `ADR-X.24`（Proposed）D3「`unregisterInstance` 去 `delete` + `[[deprecated]]`」；债务来源 = `ADR-X.23`（Accepted）F-12。
- **载体级上位判据** = `.rddf/improvements/cpptlm-module-group-instance-registry-fix.md`（AC-1 ~ AC-7）—— 其中 R2「delete 语义差异取证」由本 change 承接，其余 AC 由同族的 `cpptlm-module-group-instance-registry-fix` change 承接。
- **本次补记**（2026-12-13，builder 形态补全）：`scripts/test/archive_verify_check.sh` 闸要求每份归档验收报告含「判据来源」段 ⇒ 本段为**据实回填判据出处**；⛔ **不改动**下方任何判定结论、证据、遗留结论与 AC 计数。

## 一、结论

| 项 | 结果 |
|---|---|
| AC 判定 | **5 / 5 pass · 0 partial · 0 fail** |
| 决定性变异 | **旧实现必红**（恢复 `delete it->second` ⇒ `destroyed == 1` ⇒ 用例 FAILED） |
| 编译诊断闸 | ctest `module_group_deprecated_check` = **Passed**（严格模式编译失败 / 普通模式仅告警） |
| 零回归 | `[b7-ambiguity]` **12 例 / 49 assertions** · `[json-assembly]` **55 例 / 272 assertions** · `[module][group]` **3 例 / 11 assertions** |
| 冻结面 | 两组 5 路径 **零 diff** |
| main spec | **零变更**（本 change 不改任何 Requirement） |

## 二、AC 逐条判定

| AC | 判据 | 证据（命令 + 输出） | 判定 |
|---|---|---|---|
| **AC-1** | `unregisterInstance` **不再 `delete`** 对象 | ① 正向：`./build/bin/cpptlm_tests "ModuleGroupTest UnregisterDoesNotDelete"` ⇒ **All tests passed (4 assertions in 1 test case)**；断言语义 = 摘表生效（`isInstanceRegistered` 假）+ **析构计数 `0 == 0`** + 对象仍可用（`probe->tick()` / `obj_name()`）<br>② **决定性变异**：临时恢复 `delete it->second;`（`include/utils/module_group.hh`）⇒ 重建后同一用例 **FAILED**：`REQUIRE( ModuleGroupProbeObject::destroyed == 0 )` → `with expansion: 1 == 0` ⇒ **旧实现必红**（已还原，变异体不入库）<br>③ 实现落点：`include/utils/module_group.hh` 的 `unregisterInstance` 仅 `erase` | ✅ pass |
| **AC-2** | 符号**保留** + `[[deprecated]]` 标注 | ① 编译诊断闸：`scripts/test/module_group_deprecated_check.sh`（ctest `module_group_deprecated_check`）= **Passed**：`-Werror=deprecated-declarations` 编译调用点 ⇒ **失败**且失败原因含 `deprecated`；不加该 flag ⇒ **成功**且输出含 `deprecated` 告警<br>② 符号保留：`ModuleGroup::unregisterInstance` 仍在（公开头 ⇒ 删除即破坏性变更）；`grep -rn "unregisterInstance" src/ include/ test/` ⇒ 仅定义处 + 测试用例（**零生产调用点**） | ✅ pass |
| **AC-3** | 所有权契约在头文件写明 | `include/utils/module_group.hh` 的 `unregisterInstance` 注释：「`ModuleGroup` **从不**拥有 `SimObject` —— 所有权唯一属 `ModuleFactory` 的 `unique_ptr`」+ 指向 `ADR-X.24` D3 / `ADR-X.23` F-12 + 「符号保留仅为兼容」 | ✅ pass |
| **AC-4** | 零回归 + 改动面收窄 + 冻结面零 diff | ① `[module][group]` = **11 assertions / 3 test cases** 全绿 · `[b7-ambiguity]` = **49 / 12** 全绿 · `[json-assembly]` = **272 / 55** 全绿<br>② 改动面：`git diff --name-only` = `include/utils/module_group.hh` + `test/test_module_group.cc` + `test/CMakeLists.txt`（+ 新增脚本与 change 工件）⇒ 未触任何实现路径<br>③ 冻结面：`git diff --name-only -- include/tlm/gpu/pcie_endpoint_tlm.h include/tlm/gpu/pcie_display_device.hh include/bundles/pcie_bundles_tlm.hh include/abi/cpptlm_emulator.h include/tlm/pcie/pcie_endpoint_ip.hh` ⇒ **空**（两组 5 路径零 diff） | ✅ pass |
| **AC-5** | ⛔ 无 main-spec delta（理由记录） | `openspec validate cpptlm-module-group-unregister-delete-removal --strict` ⇒ **valid**（`skip_specs: true`）<br>理由：`openspec/specs/module-group-wildcard/spec.md` 的 Requirements（wildcard 展开 / 实例注册追踪）**不约束** `unregisterInstance` 的所有权语义 ⇒ 无 Requirement 变更 ⇒ 无 delta<br>⚠️ 该 `skip_specs` **不是** AGENTS.md 意义上的「⏸ 暂存归档」（能力已实施，仅契约面无变更）—— 已在 `.openspec.yaml` 与 proposal 中明写 | ✅ pass |

## 三、遗留清扫（本 change 范围）

| 项 | 结论 |
|---|---|
| TODO / FIXME / 半截实现 | 本次改动内 **0**（`grep -n "TODO\|FIXME" include/utils/module_group.hh test/test_module_group.cc scripts/test/module_group_deprecated_check.sh` ⇒ 0 命中） |
| 临时调试日志 | 探针的 `MUTATION` 注释已随变异体还原**一并消失**（`grep -c MUTATION include/utils/module_group.hh` ⇒ 0） |
| 临时文件 | 变异体备份在 `/tmp/opencode/module_group.hh.d3`（仓外）；脚本临时 TU 在 `/tmp/opencode/module_group_deprecated_check.*` 且 `trap` 退出即删 |
| 被 skip 的测试 / 未替换的 mock | 无 |
| `.disabled` 测试 | 无新建（AGENTS.md 反模式） |
| 编译告警 | 本次新增代码**零**新增告警（弃用告警仅在**故意**调用弃用函数的判别用例内，且已文件内局部抑制） |

## 四、交办

| # | 事项 | 承接方 | 落点 |
|---|---|---|---|
| 1 | `ADR-X.24` SU 追加「D3 已落地」（decision 侧记录，⛔ builder 不改 ADR 正文） | architect | `docs/adr/ADR-X.24-…md` |
| 2 | improvement `cpptlm-module-group-instance-registry-fix` 的 AC 状态同步（AC-4「不重复实现」需引用本 change 作为既有事实） | planner | `.rddf/improvements/` |
| 3 | 域重构 change 立项与实施（D1/D2/D4/D5 + V24 判据 + witness 四选一重跑） | planner / builder | `openspec/changes/` |
| 4 | b7 机读 verdict cache 的 `partial_acs` 追记 | **verifier**（写集 `.rddf/state/verifier/**`） | `.rddf/state/verifier/` |
| 5 | G1~G3 常驻 grep 闸落测（① AC-7 交办） | builder | `scripts/test/` |

## 五、复现入口

```bash
cmake --build build -j2
./build/bin/cpptlm_tests "ModuleGroupTest UnregisterDoesNotDelete"   # 新判别用例
./build/bin/cpptlm_tests "[module][group]"                            # 所属标签
ctest --test-dir build -R module_group_deprecated_check --output-on-failure
./build/bin/cpptlm_tests "[b7-ambiguity]"                             # 零回归
./build/bin/cpptlm_tests "[json-assembly]"                            # 零回归
bash scripts/test/module_group_deprecated_check.sh                     # 编译诊断闸（独立跑）
```
