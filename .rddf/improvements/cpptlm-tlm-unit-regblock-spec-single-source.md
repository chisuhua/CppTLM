---
name: cpptlm-tlm-unit-regblock-spec-single-source
priority: P2
phase: phase-1
category: core-impl
type: feature
状态: "✅ **已完成并归档**（2026-12-30 归档） · 原记录：✅ 已批准（2026-12-30 user 指令「切builder批准进入」· metis 1 轮已回填 · 待 rdd-builder P0 生成 proposal）"
主题: 通用基础架构 (事务/错误/复位/拓扑/metrics) v1.2 治理完成
依赖: [ADR-X.28, ADR-X.27, docs/architecture/21-stream-bundle-leaf-design.md]
来源: "ADR-X.28（Proposed · oracle 2 轮 REJECT→APPROVE + critic arch 档 APPROVE_WITH_CONDITIONS · 0 BLOCKER · `.rddf/reviews/ADR-X.28.md`）· 用户 2026-12-30 拍板 B-1"
生成时间: 2026-12-30
roadmap_ref:
  project_id: 通用基础架构 (事务/错误/复位/拓扑/metrics) v1.2 治理完成
  phase: phase-1
---

# cpptlm-tlm-unit-regblock-spec-single-source

**主题**: 通用基础架构 (事务/错误/复位/拓扑/metrics) v1.2 治理完成

## 架构依据

- **决策真源**：`docs/adr/ADR-X.28-regblock-spec-single-source-generated-table.md`（v0.3 · Proposed · 2026-12-30 · oracle 2 轮 [REJECT 7 组阻断 → 闭合 APPROVE] → critic `review_profile: arch` 1 轮 `APPROVE_WITH_CONDITIONS`，0 BLOCKER · 审稿记录 `.rddf/reviews/ADR-X.28.md`）。本提案落实 D28-1~D28-6 与 V28-1~V28-8；实施验收以 ADR-X.28 原文为准，本文件的 AC 为可执行化增补，冲突时以 ADR-X.28 为准。
- **用户已拍板**：**B-1** —— RegBlock 寄存器描述唯一人工真源改为 CppHDL `ch::ch_dev::ChRegSpec`（私有依赖头），构建期从它生成纯 C++ 表并提交入库；OFF 默认构建只消费提交件（零 CppHDL）；ON 提供 `--write`/`--check` 双模式生成器与新鲜度检查（fail-closed）。
- **与 ADR-X.27 的关系**：ADR-X.28 **部分取代** `ADR-X.27` D27-3 的「纯 C++ 表与桥 `.cc` 内 `ChRegSpec` 别名双表手工分置」形态条款 + D27-5 / V27-5 的别名落点与文件位置限制。ADR-X.27 的四字段 `Superseded-By` 横幅 + `## Status Update` + `## 修订记录` + `docs/adr/README.md` §6.1 登记已由 **architect 前置完成**（工作树未提交，见「实现约束 / 交办 · P0 基线减法」），不属本 change 改动面。**Remaining-Active**（本 change 内不变）：D27-1/2/4、D27-3 的其余桥接契约与 6 项寄存器数值（window base/size 与 6 项取值不变）、D27-5 其余白名单/兼容条款、V27-1~4/6~8。
- **前置基线**：`cpptlm-tlm-unit-stream-bundle-leaf-generalization`（2026-12-30 归档）已落地手写纯 C++ 表 `include/tlm_unit/mem_mapped_reg_block_spec.hh` + 桥 `.cc` 内 `ChRegSpec` 别名与逐字段 `static_assert` 对账；本 change 替换其**表格来源形态**，行为语义与数值零变更（`src/tlm_unit/mem_mapped_reg_block_leaf.cc` 与 `test/test_stream_bundle_reg_block.cc` 对 base 零 diff）。
- **治理依据**：`ADR-GOV-01`（ADR-X.27 Tier 2 部分取代手续已由 architect 同批次完成）；用户 2026-12-30 批准 B-1 并于 2026-12-30 指令切 planner 立项本 improvement。
- **无 spec delta（显式声明）**：本提案不声明 `**delta**`，契约以 ADR-X.28（+ ADR-X.27 Remaining-Active）为准；P0 按 opt-in 跳过 delta。
- **归属**：pure 单 change 改进，沿用 phase-1（`通用基础架构 ...` 主题），不新立 objective。

## 范围

**In Scope（按 ADR-X.28 D28-1~D28-6 与 V28-1~V28-8；以下为可执行化口径）**：

1. **单一真源私有头（D28-1）**：新增 `src/tlm_unit/mem_mapped_reg_block_spec_cpphdl.hh`（`#pragma once` 或 include guard；`tlm_unit::mem_mapped` 命名空间；只定义 CppHDL `MemMappedRegBlockTestSpec` 别名与必要 CppHDL include，无 TLM 运行时行为；不进 `include/`）。桥 `.cc` 改为 include 该头，不再手写第二份寄存器条目清单。
2. **生成的纯 C++ 表（D28-2）**：`include/tlm_unit/mem_mapped_reg_block_spec.hh` 改为由生成器产出、提交入库。生成文件固定部分完整保留现有全部声明：include guard、`namespace tlm_unit::mem_mapped`、`RegBlockAccess`（RO=0/RW=1/W1C=2）、`RegBlockSpecEntry`、`kMemMappedRegBlockWindowBase`（`uint64_t`）/`kMemMappedRegBlockWindowSize`（`unsigned`）、`kMemMappedRegBlockRegCount`（生成期由 `std::tuple_size_v<typename Spec::entries>` 计算后**输出常量字面量**：`inline constexpr std::size_t kMemMappedRegBlockRegCount = <literal>;`）、`MemMappedRegBlockTable`（`std::array` 长度用该常量）、`kMemMappedRegBlockTable`、`detail::{reg_block_mask, reg_block_table_valid}` 与其 `static_assert`。文件头带 `// GENERATED ... DO NOT EDIT` 标记 + 固定真源相对路径（`src/tlm_unit/mem_mapped_reg_block_spec_cpphdl.hh`）+ 固定逻辑命令名；禁 `${CPPHDL_ROOT}`/绝对路径/临时路径/时间戳/`__FILE__`/`__DATE__`/`__TIME__`；头注释改为「由 CppHDL `ChRegSpec` 生成、非真源；契约 ADR-X.28」。格式约定（design 固化并机判）：UTF-8、不可变 LF 行尾与末行换行、无行尾空格、locale 无关数字格式化（十进制/或固定 `0x` 十六进制风格）、固定 include 清单与 guard 名。
3. **生成器实现形态（D28-3）**：新增 `src/tlm_unit/mem_mapped_reg_block_spec_gen.cc`（独立 `add_executable`，仅 `if(CPPTLM_WITH_MEM_MAPPED_CPPHDL_BRIDGE)` 内，不进任何既有库源列表，默认不进 `ALL` 或显式 `EXCLUDE_FROM_ALL` 由 design 锁定）。模板反射取值（`Spec::window`、`std::tuple_size_v<typename Spec::entries>`、`std::tuple_element_t<I, ...>`），禁止文本/正则解析头文件；`main()` 只格式化编译期常量、不构造 CppHDL 运行时对象；不链接 `libcpphdl.a` / LLVM / 桥静态库。渲染核心 `template <class Spec>` 函数以使测试可喂变异 Spec。复用桥 target 的仅编译设置（CppHDL/JSON include 目录、`CH_LOG_VERBOSE=0`、`NDEBUG`、条件 `CH_JIT_ENABLED=1`、`-Wno-unused-parameter -Wno-unused-value -Wno-deprecated-copy`）抽成**仅编译设置的 INTERFACE target**（无链接传递项），生成器 `target_link_libraries` 不链 `cpptlm_mem_mapped_cpphdl_bridge`。若 `CH_JIT_ENABLED=1` 导致生成器 TU 链接张力，**只允许**调整生成器 target 自身的私有编译定义（例如不传该宏），不得改桥 target 的编译定义/链接项，不得给生成器加 LLVM/桥库链接（实际处理记录在 change `design.md`）。前置条件 = 完整 ON CMake 配置前提。单一二进制两模式：`--write <path>`（显式刷新提交文件，开发者 ON 环境执行并 review 提交；**原子替换**：先写同目录临时文件再 rename，失败不截断原文件）/ `--check <path>`（只读：输出到构建目录专属子目录下本次独有临时文件 [生成器经编译期宏获知 `${CMAKE_BINARY_DIR}` 专属子目录，或 CTest `ENVIRONMENT` 注入；文件名含 PID/唯一段；结束清理]，与目标做**字节级** `cmp`，绝不写 `include/`/`src/`；生成器失败 ⇒ 非 0，与「陈旧」区分报告）。
4. **新鲜度检查自动入口（D28-4）**：**只注册 `add_test`（不挂 `ALL` 自定义 target）**，且注册位置在 `test/CMakeLists.txt`（根 `CMakeLists.txt` 已 `enable_testing()` 且仅 `BUILD_TESTS=ON` 进入该目录；`src/CMakeLists.txt` 此时尚未 enable_testing）→ `add_test(NAME regblock_spec_freshness COMMAND <gen_exe> --check <源码树绝对路径的提交文件>)`，受 `if(CPPTLM_WITH_MEM_MAPPED_CPPHDL_BRIDGE)` 门控。外层先检查生成器退出码再比对（`RESULT_VARIABLE == 0`）；生成器失败/候选缺失/非 0 ⇒ 检查失败。`BUILD_TESTS=OFF` 下 ON configure 不报错、不注册该 test。CI 边界：当前 GitHub Actions CI 为 OFF-only、无 CppHDL checkout，不执行本检查、Skipped 不计为通过。
5. **防漂移三层分工与兼容（D28-5）**：① freshness check 抓「提交物与当前真源生成结果不逐字节相等」（含仅空白/注释手改）；② 桥 TU 保留**全部**既有 `static_assert`（`window.base/.size`、`tuple_size_v<entries> == entries.size()`、逐项 `offset/width/reset/read_side_effect/write_side_effect`、`static_cast<unsigned>(E::access)`；不得以「等价机械校验」替代），并补 `RegBlockAccess::{RO,RW,W1C}` 枚举值锁与 `ch::interconnect::window_fits(Spec::window, 32)` 断言（**P0 先核对当前 CppHDL 头中这两个 API/枚举确实存在且值匹配**，不符则在 design 记录处置）；③ 未改动的 golden 测试（`test/test_stream_bundle_reg_block.cc` 零 diff）打破参考模型与 CppHDL 同源循环。公共符号/命名空间/字段语义兼容；`src/tlm_unit/mem_mapped_reg_block_leaf.cc` 与测试对 base 零 diff。
6. **文件白名单 + 构建/文档接线（D28-6）**：见 What Changes / Impact 的三张清单与「P0 基线减法」。

**Out of Scope**：

- 不改 `ChMemMappedRegBlock` 寄存器语义（RO/RW/W1C/SE/reset/window）与 6 项寄存器数值 / window base/size（`0x10000000`/`0x1000`/6 项取值不变）；
- 不改 `ADR-X.27` / `ADR-X.28` 正文与其余 V27 判据；ADR-X.27 的 Tier 2 部分取代补丁与 `docs/adr/README.md` §6.1 登记已由 architect 前置完成，本 change 不改（仅列 P0 基线减法清单）；ADR-X.28 收口（Metadata 回填/Status 转 Accepted/索引重生成）由 architect 在 change 归档后处理；
- 不改 CppHDL 仓；不改 MemMapped RAM 叶子的 D2 镜像口径；不把 CppHDL 头引入 `include/` 公共头；不改变 OFF 默认构建零 CppHDL 依赖；不改根 `CMakeLists.txt` 既有 OFF/ON 开关语义；
- 不推广到 RAM/其他组件；不在 CI 引入 CppHDL checkout 或 CI 自动回写源码；不新增 `scripts/test/*.sh` 与 tracked 测试/探针文件（编译负例/真源变异/临时探针全部运行时生成到构建目录私有子目录，由 change `design.md` 固化复跑命令）；
- 不新增 `include/` 公共头；不新增 `.disabled` 测试；不手写 OpenSpec proposal（归 rdd-builder P0）。

## 关键场景

- **S1 单一真源与桥引用**：GIVEN 私有真源头与桥 `.cc`，WHEN grep/编译检查，THEN 桥 `.cc` include 私有头并实例化 `ch::ch_device<ch::ch_dev::ChMemMappedRegBlock<32,4,32,4, MemMappedRegBlockTestSpec>>`；桥 `.cc` 不含 `RegEntry<`/`ChRegSpec<`；私有头恰含 1 个 `ChRegSpec<` 别名与 6 个 `RegEntry<`；生成头不含 CppHDL 符号；`mem_mapped_reg_block_leaf_cpphdl.cc` 仅白名单 hunk（include 区、`MemMappedRegBlockTestSpec` 别名引用、断言块）改动，`CppHdlRegBlockBackend` 成员函数体与端口驱动区零 diff。
- **S2 生成物形态与初版兼容**：GIVEN 生成器输出与提交文件，WHEN 机判比对，THEN 头注释含 `GENERATED ... DO NOT EDIT` + 固定仓库相对路径真源 + 固定命令名，且不含 `${CPPHDL_ROOT}`/绝对路径/`/tmp`/`build/`/时间戳/`__FILE__`/`__DATE__`/`__TIME__`/旧「真源」措辞；公共符号清单齐全；`mem_mapped_reg_block_leaf.cc` 与 `test_stream_bundle_reg_block.cc` 对 base 零 diff 且既有 golden 显式通过。
- **S3 OFF 零 CppHDL 硬证据**：GIVEN 全新干净 OFF 目录 `-DCPPTLM_WITH_MEM_MAPPED_CPPHDL_BRIDGE=OFF -DCPPHDL_ROOT=/tmp/opencode/nonexistent-cpphdl`，WHEN 配置+构建并检查构建系统与 `ctest -N`，THEN 构建成功、构建文件无生成器 target/命令、OFF `ctest -N` 不含 `regblock_spec_freshness`、V27-1 两条独立 C++23 探针（`-fsyntax-only` + `-M` 无 CppHDL 依赖）通过、OFF `[stream_bundle][reg_block]` 全绿。
- **S4 生成器真源变异与自动入口**：GIVEN ON 环境与构建目录私有临时子目录，WHEN 三类变异（篡改候选 `.hh` 含仅空白/注释；临时副本真源改 `reset`/翻转 `write_side_effect`/增删 `RegEntry`；候选缺失或生成器非 0）与 CLI 负例，THEN `--check` 非 0 且区分生成失败/陈旧；变异真源的新输出字段/条数变化且旧提交文件对变异真源 `--check` 必红、用新输出转绿；`--write <临时路径>` 输出与提交文件逐字节一致；全程 `git status --porcelain` 与 `include/`、`src/` 文件 sha256 前后零变化。
- **S5 ON 对账断言与文档闸**：GIVEN ON 构建与全套文档闸，WHEN 编译/运行，THEN 桥 TU 保留全部 `static_assert` + 枚举值锁 + `window_fits` 断言且 ON 构建通过；`ctest -R regblock_spec_freshness` 列出并 `-V` 实际执行且成功；相对 P0 基线的增量 `git diff` + `git ls-files --others` 对账白名单；全套文档闸/ADR 修订闸通过；无新增 `TODO`/`FIXME`/`.disabled`。

## Why

1. **双表手工维护的编辑摩擦**：ADR-X.27 D27-3 的纯 C++ 表与桥 `.cc` 内 `ChRegSpec` 别名是两份手工编写的清单（ON 期虽有逐字段 `static_assert` 拦住语义漂移，但每次改寄存器都要改两处并同步，漏改即编译失败返工）。用户拍板 B-1：以 `ChRegSpec` 为唯一人工真源。
2. **OFF 零 CppHDL 不可破坏**：`ChRegSpec` 头经 `ch.hpp` 拉入 CppHDL AST/core 整套头；若每次构建生成（B-2）或公共头直接 include（方案 A），OFF 默认构建会直接引入 CppHDL 依赖，破坏 V27-1/V27-8 既有契约。生成物提交入库 + OFF 只消费提交件是唯一同时满足单一真源与 OFF 零 CppHDL 的形态。
3. **不做的代价**：继续双表手工维护；寄存器集合/属性调整需要两处改并容易漏；下一轮对 RegBlock spec 的变更（或未来推广）仍无生成/新鲜度机制可复用。

## What Changes

- **允许新增（白名单）**：
  - `src/tlm_unit/mem_mapped_reg_block_spec_cpphdl.hh`（私有真源头，仅 ON 桥与生成器 include）
  - `src/tlm_unit/mem_mapped_reg_block_spec_gen.cc`（生成器可执行源；文件名由 change `design.md` 锁定，须落 `src/tlm_unit/` 类型）
  - 允许产物：`openspec/changes/cpptlm-tlm-unit-regblock-spec-single-source/**`（含 `proposal.md`/`design.md`/`tasks.md`/`baseline-snapshot.md`/`.openspec.yaml`）、`.rddf/plans/cpptlm-tlm-unit-regblock-spec-single-source.md`、`.rddf/reviews/cpptlm-tlm-unit-regblock-spec-single-source-verify.md`（与 `.rddf/state/**` 记账）、`.rddf/improvements/cpptlm-tlm-unit-regblock-spec-single-source.md`（本文件）
- **允许修改（白名单，仅指定部位）**：
  - `include/tlm_unit/mem_mapped_reg_block_spec.hh`（仅由生成器产出）
  - `src/tlm_unit/mem_mapped_reg_block_leaf_cpphdl.cc`（仅 include 区、`MemMappedRegBlockTestSpec` 别名引用、`static_assert` 对账断言块；`CppHdlRegBlockBackend` 成员函数体与端口驱动/布局断言零 diff）
  - `src/CMakeLists.txt`（仅：共享编译设置 INTERFACE target + 生成器 target；**不**在此注册 `add_test`）
  - `test/CMakeLists.txt`（**必改**：ON + `BUILD_TESTS` 下 `add_test(NAME regblock_spec_freshness ...)`）
  - `AGENTS.md`（仅 `src/` 私有 `.hh` 豁免文案从「首例」改为列举两处）
  - `include/AGENTS.md`（仅表注：生成头由 `ChRegSpec` 生成）
  - `docs/architecture/21-stream-bundle-leaf-design.md`（仅 follow-up 真源指针段）
- **零 diff（冻结）**：`src/tlm_unit/mem_mapped_reg_block_leaf.cc`、`test/test_stream_bundle_reg_block.cc`、`include/tlm_unit/mem_mapped_reg_block_leaf.hh`、`include/tlm_unit/mem_mapped_reg_block_backend.hh`、`src/tlm_unit/mem_mapped_ram_leaf*.cc`、`include/bundles/**`、冻结 ABI 头与 `include/{core,framework,tlm_legacy}/**`。
- **architect 前置产物（不属本 change 改动面；P0 基线减法见「实现约束 / 交办」）**：`docs/adr/ADR-X.27-*.md`（Tier 2 补丁）、`docs/adr/ADR-X.28-*.md`（新增）、`docs/adr/README.md`（索引 + §6.1）、`.rddf/reviews/ADR-X.28.md`。
- **不改**：`ADR-X.27` / `ADR-X.28` 正文、CppHDL 仓、`docs/architecture/21-stream-bundle-leaf-design.md` 其余部分。

## Capabilities

- RegBlock 寄存器描述单一人工真源（CppHDL `ChRegSpec`，位于桥私有头），桥 `.cc` 与生成器共用同一真源，不再有第二份手工清单。
- 生成器（独立可执行，模板反射取值）单二进制双模式：`--write` 显式刷新提交文件（原子替换）、`--check` 只读字节级比对（构建目录专属临时文件、绝不写源码树）；渲染核心 `template <class Spec>` 可被测试喂变异 Spec。
- ON 自动新鲜度检查入口（`add_test(regblock_spec_freshness)` 注册于 `test/CMakeLists.txt`；不挂 `ALL` target），fail-closed，CI OFF-only 边界如实。
- 防漂移三层防线：freshness（字节级）/ ON 编译期 `static_assert` 全保留 + 枚举值锁 + `window_fits` / 未改动 golden。
- OFF 零 CppHDL 硬证据（无 CppHDL 路径配置构建 + 构建文件无生成器 + `ctest -N` 无 freshness 用例 + V27-1 双探针）。

## 技术约束

- **MUST**：生成器走 C++ 模板反射（`Spec::window` / `tuple_size_v` / `tuple_element_t`），禁文本/正则解析；生成器不链接 `libcpphdl.a`/LLVM/桥静态库、不进既有库源列表；`--check` 绝不写源码树且输出到构建目录专属子目录下本次独有临时文件（结束清理）；比对唯一口径 = 字节级；外层先检生成器退出码再比对；`--write` 原子替换且失败不截断原文件；生成头真源写固定仓库相对路径、禁机器路径/时间戳/`__FILE__`/`__DATE__`/`__TIME__`；生成头完整保留现有全部公共符号与 `detail` 函数/`static_assert`；`kMemMappedRegBlockRegCount` 由生成期 `tuple_size_v` 算出的字面量输出；桥 TU 保留全部既有 `static_assert` 并补枚举值锁与 `window_fits(Spec::window, 32)`；`src/CMakeLists.txt` 共享仅编译设置 INTERFACE target（无链接传递项）；`add_test` 注册在 `test/CMakeLists.txt`；输出格式 UTF-8 / LF / 末行换行 / 无行尾空格 / locale 无关。
- **MUST NOT**：不得写「规范化空白后」比对；不得把生成器 `main()` 加进任何既有库源列表；不得让生成器 `target_link_libraries` 链 `cpptlm_mem_mapped_cpphdl_bridge`/`libcpphdl.a`/LLVM；不得改桥 target 的编译定义/链接项来解链接张力；不得删既有 `static_assert` 或用「等价机械校验」替代；不得改 CppHDL 仓或引入 CppHDL 头进 `include/`、测试 TU、生成头；不得改 `mem_mapped_reg_block_leaf.cc` 与 `test_stream_bundle_reg_block.cc`（初版数值须与 X.27 完全一致）；不得在 OFF 构建运行生成器/注册 freshness test；不得新增 `scripts/test/*.sh` 或 tracked 临时探针；不得在验证时对 tracked 生成头执行 `--write`（只允许 `--write <构建目录临时路径>` 再字节比对）；不得新增 `.disabled` 测试与 `TODO`/`FIXME`。
- **SHOULD**：先在 build 目录私有临时子目录验证真源变异反向测试（零工作树写入；机制 = 临时目录复制生成器 `.cc` + 变异私有头同目录后用共享 ON 编译设置编临时 exe，或 design 固化的等价 seam，不新增 tracked 文件）；先跑 OFF 零 CppHDL 与探针再 ON 构建/ctest；`openspec/changes/<name>/baseline-snapshot.md` 按 AC-8 字段落盘。

## Acceptance

> 每条 AC 须提供「命令 + 输出摘要 + exit code」；负例给出「陈旧/变异必红」证据；verifier 报告落 `.rddf/reviews/cpptlm-tlm-unit-regblock-spec-single-source-verify.md`。

- [ ] **AC-1（V28-1 单一真源头与桥引用）**：`src/tlm_unit/mem_mapped_reg_block_spec_cpphdl.hh` 存在，含 include guard/`#pragma once` 与 `tlm_unit::mem_mapped` 命名空间，只含 CppHDL RegSpec 别名与必要 include、无 TLM 运行时行为；机械判据：桥 `.cc` include 该头并实例化 `ch::ch_device<ch::ch_dev::ChMemMappedRegBlock<32,4,32,4, MemMappedRegBlockTestSpec>>`，桥 `.cc` 不含 `RegEntry<`/`ChRegSpec<`；私有头恰含 1 个 `ChRegSpec<` 别名与 6 个 `RegEntry<`；生成头与 `include/` 公共头不含 CppHDL 符号（grep 无 `ch::`/`ChRegSpec`/`RegEntry`）；`src/tlm_unit/mem_mapped_reg_block_leaf_cpphdl.cc` 相对 base 的 diff 仅限 include 区、`MemMappedRegBlockTestSpec` 别名引用与对账断言块，`CppHdlRegBlockBackend` 成员函数体与端口驱动/布局断言零 diff（符号锚点 hunk 核对）。
- [ ] **AC-2（V28-2 生成物形态与初版数值兼容）**：`include/tlm_unit/mem_mapped_reg_block_spec.hh` 为生成物：必含 `GENERATED ... DO NOT EDIT` 标记、固定真源相对路径 `src/tlm_unit/mem_mapped_reg_block_spec_cpphdl.hh` 与固定逻辑命令名；禁含 `${CPPHDL_ROOT}`、绝对路径、`/tmp`、`build/`、时间戳、`__FILE__`/`__DATE__`/`__TIME__`、旧「真源」措辞（正则机判）；完整保留 `RegBlockAccess`/`RegBlockSpecEntry`/`kMemMappedRegBlockWindowBase`(uint64_t)/`kMemMappedRegBlockWindowSize`(unsigned)/`kMemMappedRegBlockRegCount`（字面量常量，值与 `tuple_size_v` 一致）/`MemMappedRegBlockTable`/`kMemMappedRegBlockTable`/`detail::{reg_block_mask, reg_block_table_valid}` 及其 `static_assert`；UTF-8/LF/末行换行/无行尾空格；`src/tlm_unit/mem_mapped_reg_block_leaf.cc` 与 `test/test_stream_bundle_reg_block.cc` 对 base 零 diff；既有 `[stream_bundle][reg_block]` golden 显式通过（`./build/bin/cpptlm_stream_bundle_reg_block_tests "[stream_bundle][reg_block]"` 或 `ctest --test-dir <off_build> -R stream_bundle_reg_block --output-on-failure`）。
- [ ] **AC-3（V28-3 OFF 零 CppHDL 硬证据）**：全新干净 OFF 目录（不沿用 ON 缓存）以 `-DCPPTLM_WITH_MEM_MAPPED_CPPHDL_BRIDGE=OFF -DCPPHDL_ROOT=/tmp/opencode/nonexistent-cpphdl` 配置并构建成功；构建系统无生成器 target/命令（`build.ninja` 或等价构建文件）；OFF `ctest -N` 不含 `regblock_spec_freshness`；对生成后的 `mem_mapped_reg_block_spec.hh` 重跑 V27-1 两条独立 C++23 探针（`-fsyntax-only` 自包含 + 独立 `-M` 依赖闭包不含 CppHDL 路径/`module_factory.hh`）；OFF `[stream_bundle][reg_block]` 全绿。
- [ ] **AC-4（V28-4 生成器形态与真源变异反向测试，零工作树写入）**：生成器为独立可执行、仅复用 ON 编译设置 INTERFACE target、不链接 `libcpphdl.a`/LLVM/桥静态库（机判目标链接行/`readelf -d`/`ldd`/`nm -u` 无 `libcpphdl.a`、LLVM 库、`cpptlm_mem_mapped_cpphdl_bridge`；INTERFACE target 无链接传递项）；`main()` 不构造 CppHDL 运行时对象、不做文本解析；`--write <构建目录临时路径>` 输出与提交文件逐字节一致（⛔ 不对 tracked 生成头 `--write`）；`--check` 对提交文件通过；三类变异（构建目录私有临时子目录，不写源码树；机制按「实现约束 / SHOULD」在 design 固化）：① 篡改候选 `.hh`（含仅插入空白/注释）⇒ `--check` 非 0；② 临时副本真源改 `reset`、翻转 `write_side_effect`、增删一个 `RegEntry` ⇒ 生成输出对应字段/条数变化，旧提交文件对变异真源 `--check` 必红、用新输出转绿；③ 候选文件缺失或生成器返回非 0 ⇒ 检查失败并区分「生成失败」与「陈旧」；CLI 负例：缺 `<path>`、未知参数、同时两模式、路径为目录/空文件/不存在、`--write` 父目录不存在均非 0 且不创建/不破坏文件；`--check` 并发调用临时文件名唯一；全程前后 `git status --porcelain` 与 `include/`、`src/` 文件 sha256 零变化（贴前后摘要）。
- [ ] **AC-5（V28-5 自动入口 fail-closed 与 CI 边界如实）**：`add_test(NAME regblock_spec_freshness ...)` 仅注册于 `test/CMakeLists.txt`（ON + `BUILD_TESTS` 门控；不挂 `ALL` target）；ON `ctest -N -R regblock_spec_freshness` 列出该用例、ON `ctest -R regblock_spec_freshness -V` 实际执行并成功；ON + `-DBUILD_TESTS=OFF` configure 不报错且不注册该 test；OFF `ctest -N` 不含该用例；陈旧提交文件负例（在不永久污染工作树的前提下——临时编辑后恢复并验证 `git diff` 干净——或 design 固化的等价可控覆盖路径）使该 ON 自动入口检查必红（非 0，非 warn）；报告/文档写明当前 GitHub Actions CI OFF-only、不执行本检查、Skipped 不计为通过。
- [ ] **AC-6（V28-6 ON 对账断言保留与加固）**：桥 TU 保留全部既有 `static_assert`（window base/size、`tuple_size_v<entries> == entries.size()`、逐项 `offset/width/reset/read_side_effect/write_side_effect`、`static_cast<unsigned>(E::access)`），无「或等价机械校验」替代；补 `RegBlockAccess` 枚举值锁（RO/RW/W1C == `ch::ch_dev::RegAccess::{RO,RW,W1C}`）与 `ch::interconnect::window_fits(Spec::window, 32)` 断言（P0 已核实 API 存在且值匹配，记录于 design/基线）；ON 构建与 ON `[stream_bundle][reg_block]` 测试通过（至少 Release；若加 ASan 组合在 design 写死并复跑）；与 `CH_JIT_ENABLED` 链接张力的实际处理已记录。
- [ ] **AC-7（V28-7 文件白名单与文档闸）**：相对 **P0 `baseline-snapshot.md` 基线**的增量（`git diff --name-only <base>` 减去基线已记录的前置脏文件/未跟踪产物 + `git ls-files --others --exclude-standard` 减去基线清单）对账 D28-6 三张清单（零 diff 文件确为零 diff；仅白名单内文件被改/新增；允许产物清单见 What Changes）；`ADR-X.27` / `ADR-X.28` 无本 change 新增改动；依次通过 `python3 scripts/docs/gen_adr_index.py --write` + `--check`、`bash scripts/test/docs_adr_index_check.sh`、`bash scripts/test/docs_index_consistency_check.sh`、`bash scripts/test/docs_sync_check.sh --strict`、`python3 scripts/test/agents_md_lint.py --all --strict`、`python3 scripts/test/adr_pointer_resolution_check.py`、`bash scripts/test/docs_adr_revision_check.sh`；无新增 `TODO`/`FIXME`、无新增 `.disabled`。
- [ ] **AC-8（V28-8 跨仓基线证据）**：`openspec/changes/cpptlm-tlm-unit-regblock-spec-single-source/baseline-snapshot.md` 存在并含：`git rev-parse HEAD`（作为 `<base>`）、`git status --porcelain`、P0 既有脏/未跟踪文件清单 + sha256（覆盖 architect 前置产物 `M docs/adr/ADR-X.27-*.md`、`M docs/adr/README.md`、`?? docs/adr/ADR-X.28-*.md`、`?? .rddf/reviews/ADR-X.28.md`、`.rddf/state/*` 等）、CppHDL `HEAD` 与 `include/ch-dev/ch_dev_common.h` sha256、`build/libcpphdl.a` sha256/mtime（ON 可用时）、P0 OFF ctest 既有失败用例集；生成文件内容不含 CppHDL HEAD SHA；`openspec validate cpptlm-tlm-unit-regblock-spec-single-source --strict` 通过。

## 实现约束 / 交办

- **符号/名称锁定**：change `design.md` 必须锁定生成器 target 名（如 `cpptlm_mem_mapped_reg_block_spec_gen`）、共享编译设置 INTERFACE target 名、`--write`/`--check` 命令、`--check` 临时目录机制与 `add_test(regblock_spec_freshness)` 复跑命令、变异测试 seam，并与 AC-1~AC-8 对齐；本文件只给约束，不给具体 target 名称。
- **P0 基线减法（metis 发现）**：当前工作树已有 architect 前置产物（`M docs/adr/ADR-X.27-*.md`、`M docs/adr/README.md`、`?? docs/adr/ADR-X.28-*.md`、`?? .rddf/reviews/ADR-X.28.md`）与 `.rddf/state/*` 脏文件；P0 必须在 `baseline-snapshot.md` 以 sha256 固化这些前置产物清单（或由用户/architect 先提交），AC-7 白名单对账按「相对 P0 基线的增量」计，避免假红。
- **ADR-X.28 收口归属**：change 归档后由 architect 回填 ADR-X.28 Metadata（关联 change 路径、AC 映射）、勾选 V28-1~V28-8、按词表把 Status 从 Proposed 转 Accepted、运行 `python3 scripts/docs/gen_adr_index.py --write`；builder 不改 ADR-X.28 正文/Metadata。
- **不手写 OpenSpec proposal**：planner 只落 improvement 与 handoff；`openspec/changes/cpptlm-tlm-unit-regblock-spec-single-source/` 的 proposal/design/tasks 由 `rdd-builder` P0/P1 生成。
- **边界提醒**：`--write` 会覆盖手改的生成物 —— 流程约束「生成物不可手改，改真源后 `--write` 再提交」；生成器与 ON 新鲜度检查失败须是硬失败（非 0），不得降级为 warn。
- **风险点（来自 critic NIT）**：D28-3「复用桥编译设置（含条件 `CH_JIT_ENABLED=1`）」与「不链接 `libcpphdl.a`/LLVM」在实现期可能存在链接张力；实施期先验证生成器 TU 可链接，若冲突只调生成器 target 私有编译定义并在 change `design.md` 记录（不得改桥 target/引入链接依赖）。

## Impact

- **新增文件**：`src/tlm_unit/mem_mapped_reg_block_spec_cpphdl.hh`、`src/tlm_unit/mem_mapped_reg_block_spec_gen.cc`。
- **允许的既有改动**：`include/tlm_unit/mem_mapped_reg_block_spec.hh`（生成器产出）、`src/tlm_unit/mem_mapped_reg_block_leaf_cpphdl.cc`（include/别名 + 断言块）、`src/CMakeLists.txt`（INTERFACE target + 生成器 target）、`test/CMakeLists.txt`（`add_test(regblock_spec_freshness)`，必改）、`AGENTS.md`（私有 `.hh` 豁免文案）、`include/AGENTS.md`（表注）、`docs/architecture/21-stream-bundle-leaf-design.md`（follow-up 指针段）。
- **冻结零 diff**：`src/tlm_unit/mem_mapped_reg_block_leaf.cc`、`test/test_stream_bundle_reg_block.cc`、`include/tlm_unit/mem_mapped_reg_block_leaf.hh`、`include/tlm_unit/mem_mapped_reg_block_backend.hh`、`src/tlm_unit/mem_mapped_ram_leaf*.cc`、`include/bundles/**`、冻结 ABI 头、`include/{core,framework,tlm_legacy}/**`。
- **构建影响**：OFF 默认构建不运行生成器、不引入 CppHDL/LLVM、不注册 freshness test；ON 新增生成器目标（仅编译设置复用，不链库）与 `test/CMakeLists.txt` 的 `regblock_spec_freshness` ctest 用例；`CPPTLM_WITH_MEM_MAPPED_CPPHDL_BRIDGE` 开关语义不变。
- **风险 / 回滚**：风险集中在生成器硬编码假实现、生成头含机器路径/时间戳造成跨 checkout 假红、生成物被手改、ON 编译设置复用误带链接项、与 `CH_JIT_ENABLED` 的链接张力、工作树前置脏文件干扰白名单对账；分别由 AC-4/AC-2/AC-5/AC-7/AC-6 与 P0 基线减法覆盖。回滚 = `git revert` 回退 B-1 相关提交并在 `ADR-X.27` 追加 `## Status Update` 记录回退（ADR-X.28 D28-6）。

## 审查记录

- **起草**：2026-12-30 planner（依据 ADR-X.28 v0.3 + 用户 B-1 拍板）。
- **metis 审查**：1 轮（2026-12-30；见下「## metis 结论」）。
- **用户批准**：2026-12-30，user 指令「切builder批准进入」批准进入 rdd-builder P0。

## metis 结论

> 审查者：metis（只读）· 1 轮 · 2026-12-30 · 输入 = 本 improvement 初稿 + ADR-X.28 v0.3 + `.rddf/reviews/ADR-X.28.md` + 前序先例。metis 输出为材料（无判定行），以下为 planner 逐条处置。

| metis 发现（优先级） | 处置 | 落盘位置 |
|---|---|---|
| P0 · `add_test` 注册位置有硬伤（`src/CMakeLists.txt` 早于 `enable_testing()`；无 `BUILD_TESTS` 门控） | **采纳**：`add_test(regblock_spec_freshness)` 改到 `test/CMakeLists.txt`（根已 `enable_testing()`、仅 `BUILD_TESTS=ON` 进入；ON 门控），`test/CMakeLists.txt` 由「仅在注册需要时」变**必改**；AC-5 加 ON `ctest -N`/`-V`、OFF `ctest -N` 不含、ON+`BUILD_TESTS=OFF` configure 不报错 | 范围 #4；What Changes；AC-5 |
| P0 · `--check` 临时文件目录来源未定义（可能写源码树） | **采纳**：锁定「构建目录专属子目录 + 本次独有临时文件 + 结束清理 + 绝不写 `include/`/`src/`」（编译期宏注入 `${CMAKE_BINARY_DIR}` 专属子目录或 CTest `ENVIRONMENT`）；AC-4 加前后 `git status --porcelain` + `include/`/`src/` sha256 零变化证据 | 范围 #3；技术约束；AC-4 |
| P0 · 真源变异测试如何编译未定义 | **采纳**：在 design 固化 seam（构建目录私有临时子目录复制生成器 `.cc` + 变异私有头同目录 → 共享 ON 编译设置编临时 exe，或等价）；不新增 tracked 文件；AC-4 要求贴三类变异命令 + 期望 exit code + 输出摘要 | 技术约束 SHOULD；AC-4 |
| P0 · AC-7 白名单口径与 D28-6 不一致 + 工作树前置脏文件污染对账 | **采纳**：新增「P0 基线减法」交办条（P0 `baseline-snapshot.md` 以 sha256 固化 architect 前置产物或先提交）；AC-7 改为「相对 P0 基线的增量」对账；允许产物清单补 `openspec/changes/<name>/**`、`.rddf/plans/<name>.md`、`.rddf/reviews/<name>-verify.md`、`.rddf/improvements/<name>.md`；What Changes 明确 ADR-X.27/28/README 前置不属本 change | 架构依据；What Changes；AC-7；实现约束 / 交办 |
| P0 · `kMemMappedRegBlockRegCount`「由 `tuple_size_v` 派生」在纯 C++ 生成文件里歧义 | **采纳**：生成期用 `tuple_size_v` 计算后输出常量字面量 `inline constexpr std::size_t kMemMappedRegBlockRegCount = <literal>;`；保留桥内 `tuple_size_v == entries.size()` 断言 | 范围 #2；AC-2；技术约束 |
| P0 · AC-1/AC-2 主观句改机械判据（grep 正负、零 diff hunk 边界、生成头格式/禁词） | **采纳**：AC-1 给 grep 正负判据与符号锚点 hunk 范围（`CppHdlRegBlockBackend` 成员函数体与端口驱动/布局断言零 diff）；AC-2 给必含/禁含正则与格式条款（UTF-8/LF/末换行/无行尾空格/locale 无关） | AC-1；AC-2；S1；S2；技术约束 |
| P0 · AC-4 缺数据面证据：链接面、零工作树写入、CLI 负例 | **采纳**：AC-4 增链接面机判（`readelf -d`/`ldd`/`nm -u`/链接行无 `libcpphdl.a`/LLVM/桥库；INTERFACE target 无链接传递项）、前后 sha256/git status 零变化、CLI 负例（缺参/未知参数/双模式/目录/空文件/不存在/`--write` 父目录不存在）、`--write` 只写临时路径（不对 tracked 生成头 `--write`）、临时文件唯一性 | AC-4；技术约束；S4 |
| P0 · AC-5 条件句「若挂 ALL target」不可判 + 缺负例复跑流程 | **采纳**：裁决**不挂 `ALL` target**（只注册 `add_test`）⇒ AC-5 无条件可判；补陈旧负例的可复跑流程（临时编辑后恢复并验证 `git diff` 干净，或 design 固化的等价可控覆盖路径） | 范围 #4；AC-5；Capabilities |
| P0 · AC-6 缺 CppHDL API 前置核对 | **采纳**：P0 先核对 `ch::interconnect::window_fits` 与 `ch::ch_dev::RegAccess::{RO,RW,W1C}` 存在且值匹配并记录，不符在 design 记录处置 | 范围 #5；AC-6 |
| P0 · AC-8 缺 `baseline-snapshot.md` 路径与必填字段机判 | **采纳**：路径固定 `openspec/changes/cpptlm-tlm-unit-regblock-spec-single-source/baseline-snapshot.md`；逐字段列出（HEAD/status/前置产物 sha256/CppHDL HEAD/`ch_dev_common.h` sha256/`libcpphdl.a` sha256+mtime/P0 OFF ctest 既有失败集） | AC-8；实现约束 / 交办 |
| P1 · 收紧可选面（INTERFACE target 唯一形态、`include/AGENTS.md`「如需」等） | **采纳**：共享编译设置只做 INTERFACE target；`add_test` 只挂 ctest；`include/AGENTS.md` 仅表注与 `docs/architecture/21-...md` 指针段按需保留为最小改动 | 范围 #3/#4；What Changes |
| P1 · CLI 负例与并发/清理边界 | **采纳**：见 AC-4 增补（缺参/未知参数/目录/空文件/不存在/不可写父目录、并发唯一名、结束清理、失败路径不残留半成品） | AC-4；技术约束 |
| P1 · `CH_JIT_ENABLED` 风险处置边界 | **采纳**：只允许调生成器 target 自身私有编译定义（如不传该宏），不得改桥 target 的编译定义/链接项，不得加 LLVM/桥库链接；实际处理记录 design | 范围 #3；技术约束 MUST NOT；AC-6 |
| P1 · ON 测试矩阵（Release / ASan） | **采纳**：AC-6 至少 Release；若加 ASan 组合在 design 写死并复跑 | AC-6 |
| P1 · 测试 TU/公共头不 include 私有头 | **采纳**：AC-1/AC-3 grep 判据覆盖（`include/` 公共头与生成头无 CppHDL 符号；测试 TU 不 include 私有头） | AC-1；AC-3 |
| P2 · 修正头部状态与 metis 章节不一致 | **采纳**：头部状态与 `## metis 结论` 回填后一致标为「metis 1 轮已回填」 | YAML frontmatter；本表 |

> 备注：metis 未能只读核实 `window_fits`/`RegAccess`（权限拒绝），已转为 AC-6 的 P0 前置核对项。
