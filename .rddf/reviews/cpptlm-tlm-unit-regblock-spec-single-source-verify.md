# cpptlm-tlm-unit-regblock-spec-single-source — 验收报告

- **change**：`cpptlm-tlm-unit-regblock-spec-single-source`（2026-12-30 归档）
- **实现分支**：`openspec/cpptlm-tlm-unit-regblock-spec-single-source`（tip `ebbb4392a1ca94af4e41abf69cdd4b1e51d9b544`）
- **决策真源**：`docs/adr/ADR-X.28-regblock-spec-single-source-generated-table.md`（V28-1~V28-8）；`openspec/changes/archive/2026-12-30-cpptlm-tlm-unit-regblock-spec-single-source/proposal.md` AC-1~AC-8
- **verdict cache**：`.rddf/state/verifier/.ac-verdict-cpptlm-tlm-unit-regblock-spec-single-source.json`（`verification_state = passed`，`failed_acs = []`；`ac_fingerprint = d705ae3870d535d515e350fca6163e6198c2a17375782ade4ae12f5637087e11`）
- **已用轮次**：1（首次通过，无回环）

## 判据来源与顺序

1. `proposal.md` `## Acceptance`（AC-1~AC-8，逐条映射 ADR-X.28 V28-1~V28-8）
2. 编译 / 静态检查 → 2. 单测（OFF/ON）→ 3. 集成（ON 生成器 + ctest + 变异/负例）→ 4. 边界与错误路径（CLI 负例、陈旧/缺失/变异）→ 5. 遗留清扫（TODO/FIXME/.disabled）

## 逐条判定（全部 pass；证据摘要）

| AC | 判定 | 关键证据 |
|---|---|---|
| AC-1（V28-1 单一真源头与桥引用） | pass | 私有头存在（guard + `tlm_unit::mem_mapped` + 别名）；桥 `.cc` 不含 `RegEntry<`/`ChRegSpec<`（0），私有头恰 1 个 `ChRegSpec<` + 6 个 `RegEntry<`；生成头/公共头无 `ch::`/`ChRegSpec`/`RegEntry`（0）；桥 `.cc` diff 仅 include 行与断言块 |
| AC-2（V28-2 生成物形态与初版兼容） | pass | `GENERATED FILE — DO NOT EDIT` + 固定真源相对路径 + 固定命令名；禁词正则 0 命中；`kMemMappedRegBlockRegCount = 6` 字面量；LF/末换行/无行尾空格；`mem_mapped_reg_block_leaf.cc` 与 `test_stream_bundle_reg_block.cc` 零 diff；OFF/ON `[stream_bundle][reg_block]` 1025 assertions / 20 cases 通过 |
| AC-3（V28-3 OFF 零 CppHDL） | pass | `/tmp/opencode/off-regblock-check`（`CPPHDL_ROOT=/tmp/opencode/nonexistent-cpphdl`）配置+构建成功；`build.ninja` 无生成器/freshness（0）；OFF `ctest -N` 无 `regblock_spec_freshness`；`-fsyntax-only` rc=0；`-M` 无 CppHDL/`module_factory.hh`（0）；OFF `[stream_bundle][reg_block]` 全绿 |
| AC-4（V28-4 生成器与真源变异） | pass | 生成器链接语句无 `LINK_LIBRARIES`（仅 `-Wl,--gc-sections`）；`nm -uC` 无 `ch::`；`ldd`/`strings` 无 libcpphdl/LLVM；`--write <tmp>` 与提交头逐字节一致、`--check` rc=0；候选篡改（仅注释）rc=1；真源变异 3 类（reset 值 / 翻转 `write_side_effect` / 删除一条 `RegEntry` → count=5）均输出变化且旧候选 rc=1、新输出 rc=0；CLI 负例全非 0；无工作树写入 |
| AC-5（V28-5 自动入口 fail-closed） | pass（附注） | `add_test(regblock_spec_freshness ...)` 仅在 `test/CMakeLists.txt` ON 分支；ON `ctest -N` 列出、`-V` 执行 Passed；陈旧负例（插入空行）ctest rc=8；OFF 不注册；CI OFF-only / Skipped 不计通过 已写入 ADR/design。**附注**：`BUILD_TESTS=OFF` 需同时 `-DBUILD_EXAMPLES=OFF`（`examples/CMakeLists.txt:208` 预存无关缺陷），该组合下 configure rc=0 且不注册该 test |
| AC-6（V28-6 ON 对账断言） | pass | 既有 `static_assert` 全部保留（window/tuple_size_v/逐项字段/access_code）；新增 `RegBlockAccess` 枚举锁 3 条 + `ch::interconnect::window_fits(..., 32)`；ON 构建与 `ctest` 2/2 通过；`CH_JIT_ENABLED` 张力处置记录在 design §8 备注（宏移出 INTERFACE 仅 PRIVATE 挂桥；生成器 `-ffunction-sections -fdata-sections` + `-Wl,--gc-sections`） |
| AC-7（V28-7 白名单与文档闸） | pass | 相对 `725f2ecf` 增量减 `a9b3af8a` 前置产物后：7 tracked + 8 untracked 全在白名单；本 change commit 未改 ADR-X.27/X.28/README；6 条文档闸 + `docs_adr_revision_check` 全绿；新源无 TODO/FIXME、无 `.disabled` |
| AC-8（V28-8 基线证据） | pass | `baseline-snapshot.md`（归档件）含 HEAD `725f2ecf`、P0 status、前置产物 sha256、CppHDL HEAD `5c204ed1` + `ch_dev_common.h` sha256 `fe78a097…` + `libcpphdl.a` sha256 `e1778137…`/mtime、P0 OFF ctest 既有失败 9 项；生成头不含 CppHDL HEAD；`openspec validate --strict` 通过 |

## 失败项与路由

无。

## 遗留清扫

- `TODO`/`FIXME`：新源与新增 diff 行 0 处（proposal/design 文本中的词表描述不计）。
- 无新增 `.disabled`；无新增 `scripts/test/*.sh`；无 tracked 临时探针。
- 测试产物均在 `/tmp/opencode/` 与 worktree `build-on/`（未入库）；归档后 worktree/分支已清理。

## 归档后说明

- 归档 commit：`5e4a4900`（main，phase3_archive 自动 commit）；归档件位于 `openspec/changes/archive/2026-12-30-cpptlm-tlm-unit-regblock-spec-single-source/`。
- `ADR-X.28` 仍为 `Proposed`：按 ADR-X.28「ADR-X.28 收口归属」，Metadata 回填 / `V28-*` 勾选 / Status→Accepted / `gen_adr_index --write` 由 **architect** 在 change 归档后处理（builder 不改 ADR 正文/Metadata）。
