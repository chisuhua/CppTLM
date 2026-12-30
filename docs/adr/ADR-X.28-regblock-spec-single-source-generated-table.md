# ADR-X.28: RegBlock 寄存器描述单一真源（ChRegSpec）与纯 C++ 表生成（B-1）

## Status

2026-12-30 · v0.4（oracle 2 轮 [第 1 轮 REJECT 7 组阻断 → v0.2 闭合复审 APPROVE]；critic arch 档 1 轮 APPROVE_WITH_CONDITIONS，0 BLOCKER；2026-12-30 change 归档并验收通过，见 `## Status Update`）— Accepted

> ⚠️ **状态行书写约束**（机械闸 `scripts/docs/gen_adr_index.py`）：状态源 = `## Status` 之后首个非空行；判定取行内词表命中的**最后一个** ⇒ 状态词必须放在行尾，后续说明不得再出现其他状态词。

## Metadata

- **Author**: architect（build agent · architect mode）
- **Date**: 2026-12-30
- **Parent**: `docs/architecture/21-stream-bundle-leaf-design.md` · `ADR-X.26` · `ADR-X.27`（部分取代，见下「取代关系」）
- **取代关系（部分取代 `ADR-X.27`）**：**Scope** = `ADR-X.27` D27-3 中「纯 C++ 表与桥 `.cc` 内 `ChRegSpec` 别名双表手工分置」的形态条款 + D27-5 / V27-5 中对应的别名落点与文件位置限制（`ChRegSpec` 别名移至桥私有头 + 生成表）；**Remaining-Active** = D27-1 / D27-2 / D27-4、D27-3 的其余桥接与寄存器数值语义（本 change 内不变：window base/size 与 6 项寄存器取值不变）与测试契约、V27 其余判据仍有效。按 `ADR-GOV-01` **Tier 2** 流程对 `ADR-X.27` 追加 `## Status Update` + 紧随 `## Metadata` 的四字段 `Superseded-By` 横幅（`Scope` / `Remaining-Active` / `Evidence`）+ `## 修订记录`（末条须为 Tier 2）+ `docs/adr/README.md` §6.1 登记行（与本文同批次双审）；不改 `ADR-X.27` 既有正文与 `## Status` 词表外取值。
- **关联 change**: `openspec/changes/archive/2026-12-30-cpptlm-tlm-unit-regblock-spec-single-source/`（2026-12-30 归档；归档 commit `5e4a4900`（单亲提交）；归档目录按 `.gitignore` 不入库、下列路径为本机归档位置，跨环境锚点为归档 commit `5e4a4900`；实现 commit `ebbb4392` 仅本机 reflog 可达（分支已随归档清理））
- **AC 映射**: `V28-1~V28-8` ↔ change `AC-1~AC-8`（**编号**按序 1:1 对应；AC 文本为 V28 的实施细化；V28-7 的 `ADR-X.27` 横幅/SU/修订记录与 `docs/adr/README.md` §6.1 前置项已在 commit `a9b3af8a` 落地，本 change 按 P0 基线减法验收；AC-5 附注见验收报告）；验收主证据 = 已入库 `.rddf/reviews/cpptlm-tlm-unit-regblock-spec-single-source-verify.md`（含 `ac_fingerprint`），本机 gitignored verdict cache `.rddf/state/verifier/.ac-verdict-cpptlm-tlm-unit-regblock-spec-single-source.json`（`verification_state = passed`，`failed_acs = []`）为辅助
- **审稿记录**: `.rddf/reviews/ADR-X.28.md`（oracle → critic 审稿记录，含意图检查点）
- **范围外**: 不改 `ChMemMappedRegBlock` 的寄存器语义（RO/RW/W1C/SE/reset/window）与 D27-3 的 6 项数值；不改 `ADR-X.27` 正文与其余 V27 判据（仅 Tier 2 append SU/横幅/修订记录）；不改 CppHDL 仓；不改 MemMapped RAM 叶子的 D2 镜像口径（另议）；不把 CppHDL 头引入 `include/` 公共头；不改变 OFF 默认构建零 CppHDL 依赖；不推广到 RAM/其他组件；不改根 `CMakeLists.txt` 既有 OFF/ON 开关语义。

---

## Context（背景与问题）

`ADR-X.27` D27-3 为 `ChMemMappedRegBlock` 采用了「双表分置 + `consteval`/`static_assert` 对账」：纯 C++ 表 `kMemMappedRegBlockTable` 放在 `include/tlm_unit/mem_mapped_reg_block_spec.hh`（behavioral / 参考模型 / 测试共享、无 CppHDL），CppHDL `MemMappedRegBlockTestSpec = ch::ch_dev::ChRegSpec<...>` 放在桥私有 `.cc`（ON 真实组件实例化），两者逐字段对账。

该形态已在 `cpptlm-tlm-unit-stream-bundle-leaf-generalization`（2026-12-30 归档）落地并通过 OFF/ON 测试。用户指出寄存器描述应直接采用 CppHDL `ch::ch_dev::ChRegSpec`，并拍板 **B-1**：以 `ChRegSpec` 为单一真源，在构建期生成纯 C++ 表、生成物提交入库；OFF 构建只消费生成文件（零 CppHDL）；ON/CI 增加生成新鲜度检查（fail-closed）。

现状要点（实施约束的事实基础）：

- 双表在 ON 编译期已有逐字段 `static_assert`（桥 `.cc`），**语义不一致会被拦截**；双表的真实代价是两处手工编写与同步的编辑摩擦。
- `ChRegSpec` 头（`ch_dev_common.h`）经 `ch.hpp` 拉入 CppHDL AST/core 整套头 ⇒ OFF 构建期生成会直接破坏 OFF 零 CppHDL 契约。
- 当前 GitHub Actions CI 为 **OFF-only**（`ci.yml` 不开 `CPPTLM_WITH_MEM_MAPPED_CPPHDL_BRIDGE`，无 CppHDL checkout）；ON 桥构建仅在本地/具备 CppHDL 的环境手工执行。
- `CPPHDL_ROOT` 是机器相关路径（默认 `external/CppHDL`）；生成物内容不得含机器路径或时间戳，否则跨 checkout 字节比对必假红。
- `tests/test_stream_bundle_reg_block.cc` 的 golden 与 behavioral 参考模型共享该纯 C++ 表；生成后两者同源，必须靠未改动的 golden + `static_assert` 打破「同源同错」循环。

问题：在不引入 CppHDL 公共头依赖、不破坏 OFF 零 CppHDL 构建的前提下，消除第二份手工维护的寄存器清单，且让新鲜度检查真正被自动执行、生成器不能被硬编码假实现蒙混、不产生跨机器假红。

---

## Decision

**D28-1 · 单一真源（B-1）**

- 寄存器描述的**唯一人工维护真源**为 CppHDL `ChRegSpec`（含 `RegEntry` 序列与 window base/size），落在**私有 CppHDL 依赖头** `src/tlm_unit/mem_mapped_reg_block_spec_cpphdl.hh`（文件名由 change design 锁定；不进 `include/`）。该头带 include guard（或 `#pragma once`）、使用命名空间 `tlm_unit::mem_mapped`（与桥消费处一致），只定义 CppHDL `MemMappedRegBlockTestSpec` 别名及所需 CppHDL include；不定义 TLM 运行时行为。
- 该头是 `src/` 下**第二个**私有 `.hh` 豁免（首个是 `src/tlm_unit/cpphdl_bridge_helpers.hh`）；豁免理由 = 隔离 `ChRegSpec` CppHDL 类型于 `include/` 之外，仅桥与 ON 生成器包含。根 `AGENTS.md` 的 `src/` 说明（「首例 `.hh` 豁免」）同步改为列举两处豁免；`include/AGENTS.md` 表注（如需）标注生成头由 `ChRegSpec` 生成。
- 桥 `.cc` 直接 include 该单一真源头并实例化 `ch::ch_device<ch::ch_dev::ChMemMappedRegBlock<..., MemMappedRegBlockTestSpec>>`；桥 `.cc` 内不再手写第二份条目清单。
- 「唯一人工维护真源」指实现/参考模型共享表的来源；测试中的期望值（golden）是独立验收 oracle，不是第二份维护表：本 change golden 零改动；未来有意变更寄存器集合时须随变更提案显式更新 golden。

**D28-2 · 生成的纯 C++ 表（提交入库）**

- 生成器从 D28-1 单一真源产出 `include/tlm_unit/mem_mapped_reg_block_spec.hh`（纯 C++，无 CppHDL 类型/include）。生成文件固定部分**完整保留现有全部声明**：include guard、`namespace tlm_unit::mem_mapped`、`RegBlockAccess`（`RO=0/RW=1/W1C=2`）、`RegBlockSpecEntry`、`kMemMappedRegBlockWindowBase`（`uint64_t`）/`kMemMappedRegBlockWindowSize`（`unsigned`）、`kMemMappedRegBlockRegCount`（由 `std::tuple_size_v<typename Spec::entries>` 派生）、`MemMappedRegBlockTable`（`std::array` 长度用该常量）、`kMemMappedRegBlockTable`，以及 `detail::{reg_block_mask, reg_block_table_valid}` 与其 `static_assert`。
- 文件头须带 `// GENERATED ... DO NOT EDIT` 标记，真源路径写**固定仓库相对路径**（如 `src/tlm_unit/mem_mapped_reg_block_spec_cpphdl.hh`）与固定逻辑命令名；**禁止**写入 `${CPPHDL_ROOT}` 绝对路径、构建/临时目录路径、时间戳、`__FILE__`/`__DATE__`。头注释不得自称「真源」，改为「由 CppHDL `ChRegSpec` 生成、非真源；契约 ADR-X.28」。
- 生成文件**提交入库**；OFF 默认构建**不运行**生成器、不依赖 CppHDL 头/库，只编译消费已提交的生成文件（保持 V27-1/V27-8 的零 CppHDL OFF 口径）。

**D28-3 · 生成器实现形态（锁死）**

- 生成器为**独立 `add_executable`**（源文件 `src/tlm_unit/mem_mapped_reg_block_spec_gen.cc`，仅放在 `if(CPPTLM_WITH_MEM_MAPPED_CPPHDL_BRIDGE)` 内；不进任何既有库源列表，不污染 `cpptlm_stream_bundle_leaf` / 桥静态库 / Catch2 `main`）。
- 生成器必须做 **C++ 模板反射**：通过 `Spec::window`、`std::tuple_size_v<typename Spec::entries>`、`std::tuple_element_t<I, ...>` 取常量值；⛔ 禁止用文本/正则解析头文件。`main()` 只格式化编译期常量，不构造任何 CppHDL 运行时对象（`context`/`Component`/`Simulator`），**不链接** `libcpphdl.a` / LLVM / 桥静态库。
- 生成器复用桥 target 的**编译设置**（CppHDL/JSON include 目录、`CH_LOG_VERBOSE=0`、`NDEBUG`、条件 `CH_JIT_ENABLED=1`、`-Wno-unused-parameter -Wno-unused-value -Wno-deprecated-copy`）：把这些仅编译设置抽成 INTERFACE target（或共享 CMake 变量）供桥库与生成器共用；生成器 `target_link_libraries` 不链接 `cpptlm_mem_mapped_cpphdl_bridge`。
- 渲染核心写成 `template <class Spec>` 函数，使测试可喂入变异 Spec（真源变异反向测试）。
- 前置条件如实为「完整 ON CMake 配置前提」（根 `CMakeLists.txt` 的 CppHDL 存在性检查 + `src/CMakeLists.txt` 的 `LLVM_DIR`/编译器解析），不表述为「只要 CppHDL 头存在」。
- 单一二进制两种模式：`--write <path>`（显式刷新提交文件，由开发者在 ON 环境执行并人工审查后随 PR 提交）与 `--check <path>`（只读：输出到构建目录下本次独有的临时文件，与目标做**字节级** `cmp`；**绝不写源码树**）。

**D28-4 · 新鲜度检查（fail-closed，自动入口）**

- 在 `if(CPPTLM_WITH_MEM_MAPPED_CPPHDL_BRIDGE)` 内注册明确的自动入口：`add_test(NAME regblock_spec_freshness COMMAND <gen_exe> --check <提交文件>)`（`BUILD_TESTS=ON` 时 ON `ctest` 执行）；若另挂只读 check 的 `add_custom_target(... ALL)`，须显式 `add_dependencies(check_target <gen_exe>)` 且只读 check 绝不写源码树。
- 外层脚本/CMake 必须**先检查生成器退出码再比对**（`execute_process` 的 `RESULT_VARIABLE` 须为 0；shell 用 `set -euo pipefail`）；生成器失败、候选文件缺失或非 0 ⇒ 检查失败。
- 比对口径**唯一 = 字节级**（不允许「规范化空白后」比对）。
- CI 边界如实写：**当前 GitHub Actions CI 为 OFF-only、无 CppHDL checkout，不执行本 freshness check；Skipped 不计为通过**。fail-closed 适用范围 = 本地 ON 构建/测试入口 + 未来具备 CppHDL 的 CI 环境。

**D28-5 · 防漂移三层分工与兼容**

- 三层防线各司其职：
  1. **freshness check** 抓「提交物与当前真源生成结果不逐字节相等」（陈旧 / 漏重新生成 / 非生成器格式的手改，含仅空白/注释的改动）；
  2. **ON 编译期 `static_assert`**（桥 TU，**全部保留**，不得删除、不得以「等价机械校验」替代）抓「生成器字段映射/渲染错误」：`Spec::window.base/.size`、`std::tuple_size_v<entries> == kMemMappedRegBlockTable.entries.size()`、每项 `offset/width/reset/read_side_effect/write_side_effect` 与 `static_cast<unsigned>(E::access)`；另加枚举值锁 `RegBlockAccess::{RO,RW,W1C}` 数值 == `ch::ch_dev::RegAccess::{RO,RW,W1C}`，以及 `ch::interconnect::window_fits(Spec::window, 32)` 断言（behavioral 把 base 转 `uint32_t`）；
  3. **未改动的 golden 测试**（`test/test_stream_bundle_reg_block.cc` 对 base 零 diff）抓「初版数值偏离 X.27 契约」，打破参考模型与 CppHDL 同源循环。
- `include/tlm_unit/mem_mapped_reg_block_spec.hh` 的公共符号/命名空间/字段语义保持兼容；behavioral 与测试不改消费方式；`src/tlm_unit/mem_mapped_reg_block_leaf.cc` 与 `test/test_stream_bundle_reg_block.cc` 对 base 零 diff（初版生成值与 X.27 手写表完全一致）。

**D28-6 · 范围、回退与文件白名单**

- 本 ADR 只覆盖 MemMapped RegBlock spec；不推广到 RAM/其他组件（除非后续 ADR）。
- 回退方式：用 `git revert` 回退 B-1 相关提交，并在 `ADR-X.27` 追加 `## Status Update` 记录回退；不按「恢复 X.27 手写 6 项表」字面操作（避免吞掉之后合法的寄存器变更）。
- 三张文件清单（change 验收按 `git diff --name-only <base>` + `git ls-files --others --exclude-standard` 对账）：
  - **零 diff**：`src/tlm_unit/mem_mapped_reg_block_leaf.cc`、`test/test_stream_bundle_reg_block.cc`、`include/tlm_unit/mem_mapped_reg_block_leaf.hh`、`include/tlm_unit/mem_mapped_reg_block_backend.hh`、`src/tlm_unit/mem_mapped_ram_leaf*.cc`、`include/bundles/**`、冻结 ABI 头与 `include/{core,framework,tlm_legacy}/**`；
  - **允许修改**：`include/tlm_unit/mem_mapped_reg_block_spec.hh`（仅生成器产出）、`src/tlm_unit/mem_mapped_reg_block_leaf_cpphdl.cc`（仅换 include/别名引用与保留/补强对账断言块；端口驱动与布局断言零 diff）、`src/CMakeLists.txt`（共享编译设置 INTERFACE target + 生成器 target + ctest 注册）、`test/CMakeLists.txt` / 根 `CMakeLists.txt`（仅在注册需要时）、`AGENTS.md`（`src/` 私有 `.hh` 豁免文案）、`include/AGENTS.md`（表注）、`docs/adr/README.md`、`docs/adr/ADR-X.27-*.md`（仅 Tier 2 SU / 横幅 / 修订记录）、`docs/architecture/21-stream-bundle-leaf-design.md`（仅 follow-up 真源指针段）；
  - **允许新增**：`src/tlm_unit/mem_mapped_reg_block_spec_cpphdl.hh`、`src/tlm_unit/mem_mapped_reg_block_spec_gen.cc`（文件名由 change design 锁定，须落中央目录类型）、change/审稿产物。

---

## Consequences / 代价

- **正面**：寄存器条目只改一处（`ChRegSpec` 真源）；消除第二份手工清单的编辑摩擦；OFF 零 CppHDL 不变；生成物入库可审阅 diff；freshness check 防陈旧；`static_assert` + 未改 golden 防生成器自欺。
- **负面**：引入生成器（独立可执行 + `--write`/`--check`）与「生成物入库」纪律；刷新需开发者在完整 ON 环境显式执行并提交；ON 配置需解析 `LLVM_DIR`/编译器（既有 ON 前提）；私有 `.hh` 数量增至两处。
- **风险与边界**：
  - 生成输出格式漂移 ⇒ 缓解：固定格式 + `template <class Spec>` 渲染核心 + 字节级比对 + 生成头禁止机器相关路径/时间戳；
  - 开发者手改生成文件 ⇒ 缓解：`GENERATED` 标记 + 字节级 freshness check + 保留的 `static_assert`；
  - 硬编码假生成器 ⇒ 缓解：真源变异反向测试（改 `reset` / 翻转 `write_side_effect` / 增删 `RegEntry` 后生成输出须变、旧提交文件必红）；
  - 无 CppHDL 环境无法刷新生成物 ⇒ B-1 规定此时不刷新、仅消费提交件；刷新由开发者在 ON 环境显式执行并随 PR 提交（⛔ CI 只读拦截，不负责回写源码）；
  - **CI 边界**：当前 GitHub Actions CI 为 OFF-only、无 CppHDL checkout ⇒ 不执行本 freshness check，Skipped 不计为通过；
  - 跨仓基线：`change baseline-snapshot.md` 记录生成所用 CppHDL `HEAD` 与 `include/ch-dev/ch_dev_common.h` 的 sha256；⛔ 不把 CppHDL HEAD SHA 写进生成文件内容（否则 CppHDL 无关 commit 会导致假红）；不同 checkout 的 CppHDL 版本产生不同生成值 ⇒ freshness 红灯交人工核对。

---

## Alternatives

| 方案 | 结论 | 原因 |
|---|---|---|
| 维持 X.27 双表 + `static_assert` | 否决（本 ADR 部分取代其形态条款） | ON 编译期已有逐字段 `static_assert`，语义不一致并不静默；真实代价是两处手工编写与同步的编辑摩擦 + 仍需手写 C++ 表；用户明确要求单一真源（B-1） |
| B-1 生成物入库 + OFF 不生成 + ON 显式 `--write`/`--check` + ctest 自动 check | **采用** | 满足「单一真源」且不破坏 OFF 零 CppHDL；check 被自动入口执行且不写源码树 |
| B-2 每次构建都生成（OFF 也生成） | 否决 | `ChRegSpec` 头经 `ch.hpp` 拉入 CppHDL AST 头 ⇒ OFF 生成必破坏零 CppHDL 契约；构建期覆写提交头还会与并行编译竞争、弄脏 `git status` |
| A 公共头直接 include `ChRegSpec` | 否决 | 破坏公共头 C++23 无 CppHDL 依赖闭包、OFF 构建与测试 TU 隔离 |
| ON 构建自动 `--write` 覆写源码树提交头 | 否决 | 构建过程改写 git 跟踪文件 ⇒ 与并行编译读头竞争、污染工作树、掩盖未审查改动 |
| ON 生成到 build 目录并用 include 路径优先级遮蔽源码头 | 否决 | `kMemMappedRegBlockTable` 等是 `inline constexpr` 命名空间变量；部分 TU 拿到源码头、部分拿到 build 头且内容不同 ⇒ ODR 违反与跨 TU 行为分裂 |
| 反向真源：自定义纯 C++ 描述 DSL 同时生成 `ChRegSpec` 与 C++ 表 | 否决 | 违背用户拍板的 B-1（直接以 `ChRegSpec` 为真源），且引入新 DSL 超范围 |
| Python/正则解析私有头文本代替编译 C++ TU | 否决 | `RegEntry` 默认参数省略与 C++ 字面量分隔符使文本解析脆弱；应使用编译器类型信息（模板反射） |

---

## Verification

- [x] **V28-1（单一真源头与桥引用）**：`src/tlm_unit/mem_mapped_reg_block_spec_cpphdl.hh` 存在，含 include guard/`#pragma once` 与 `tlm_unit::mem_mapped` 命名空间，只含 CppHDL RegSpec 别名与必要 include、无 TLM 运行时行为；桥 `.cc` 直接 include 该头、不再手写第二份寄存器条目清单；`src/tlm_unit/mem_mapped_reg_block_leaf_cpphdl.cc` 的端口驱动与布局断言块相对 base 零 diff。
- [x] **V28-2（生成物形态与初版数值兼容）**：`include/tlm_unit/mem_mapped_reg_block_spec.hh` 为生成物、带 `GENERATED ... DO NOT EDIT` 标记、真源为固定仓库相对路径、不含 `${CPPHDL_ROOT}`/临时路径/时间戳/`__FILE__`/`__DATE__`；完整保留 `RegBlockAccess`/`RegBlockSpecEntry`/window 常量/`kMemMappedRegBlockRegCount`/`MemMappedRegBlockTable`/`kMemMappedRegBlockTable`/`detail::{reg_block_mask, reg_block_table_valid}` 及其 `static_assert` 且头注释不称「真源」；`src/tlm_unit/mem_mapped_reg_block_leaf.cc` 与 `test/test_stream_bundle_reg_block.cc` 对 base 零 diff；既有 `[stream_bundle][reg_block]` golden 显式通过（`./build/bin/cpptlm_stream_bundle_reg_block_tests "[stream_bundle][reg_block]"` 或 `ctest --test-dir <off_build> -R stream_bundle_reg_block --output-on-failure`）。
- [x] **V28-3（OFF 零 CppHDL 硬证据）**：干净 OFF 目录以 `-DCPPTLM_WITH_MEM_MAPPED_CPPHDL_BRIDGE=OFF -DCPPHDL_ROOT=/tmp/opencode/nonexistent-cpphdl` 配置并构建成功；OFF 构建系统中不存在生成器 target/命令（`build.ninja` 无生成器引用）；对生成后的 `mem_mapped_reg_block_spec.hh` 重跑 V27-1 两条独立 C++23 探针（`-fsyntax-only` 自包含 + 独立 `-M` 依赖闭包无 CppHDL 路径/`module_factory.hh`）；OFF `[stream_bundle][reg_block]` 全绿。
- [x] **V28-4（生成器形态与真源变异反向测试，零工作树写入）**：生成器为独立可执行、仅复用 ON 编译设置、不链接 `libcpphdl.a`/LLVM/桥静态库；`main()` 不构造 CppHDL 运行时对象、不做文本解析；`--write` 可刷新且输出与提交文件逐字节一致；`--check` 对提交文件通过。在构建目录私有临时子目录做三类变异（均不写源码树）：① 篡改候选 `.hh`（含仅插入空白/注释的变异）⇒ `--check` 非 0；② 临时副本真源改 `reset`、翻转 `write_side_effect`、增删一个 `RegEntry` ⇒ 生成输出对应字段/条数变化，旧提交文件对变异真源 `--check` 必红、用新输出转绿（杀硬编码生成器）；③ 候选文件缺失或生成器返回非 0 ⇒ 检查失败。
- [x] **V28-5（自动入口 fail-closed 与 CI 边界如实）**：ON 配置下 `regblock_spec_freshness` ctest 用例存在并被 `ctest` 实际执行；不手动调用任何命令，陈旧提交文件使该 ON 自动入口检查必红；若挂 `ALL` 自定义 target 则显式依赖生成器可执行 target；文档/报告写明当前 GitHub Actions CI OFF-only、不执行本检查、Skipped 不计为通过。
- [x] **V28-6（ON 对账断言保留与加固）**：桥 TU 保留全部既有 `static_assert`（window base/size、`tuple_size_v<entries> == entries.size()`、逐项 `offset/width/reset/read_side_effect/write_side_effect`、`static_cast<unsigned>(E::access)`），无「或等价机械校验」替代；补 `RegBlockAccess` 枚举值锁与 `ch::interconnect::window_fits(Spec::window, 32)` 断言；ON 构建与 ON 测试通过。
- [x] **V28-7（文件白名单与文档闸）**：`git diff --name-only <base>` + `git ls-files --others --exclude-standard` 对账 D28-6 三张清单（零 diff 文件确为零 diff；仅白名单内文件被改/新增）；`ADR-X.27` 仅 append Tier 2 `## Status Update` / 四字段 `Superseded-By` 横幅 / `## 修订记录`（末条 Tier 2）且既有正文与 `## Status` 未动；`docs/adr/README.md` §6.1 有取代链登记行；依次通过 `python3 scripts/docs/gen_adr_index.py --write` + `--check`、`bash scripts/test/docs_adr_index_check.sh`、`bash scripts/test/docs_index_consistency_check.sh`、`bash scripts/test/docs_sync_check.sh --strict`、`python3 scripts/test/agents_md_lint.py --all --strict`、`python3 scripts/test/adr_pointer_resolution_check.py`、`bash scripts/test/docs_adr_revision_check.sh`；无新增 `TODO`/`FIXME`、无新增 `.disabled`。
- [x] **V28-8（跨仓基线证据）**：change `baseline-snapshot.md` 记录生成所用 CppHDL `HEAD` 与 `include/ch-dev/ch_dev_common.h` 的 sha256；生成文件内容不含 CppHDL HEAD SHA。

---

## Status Update

### 2026-12-30 · change 归档与 V28-1~V28-8 核销

**归档**：change `cpptlm-tlm-unit-regblock-spec-single-source` 已归档至 `openspec/changes/archive/2026-12-30-cpptlm-tlm-unit-regblock-spec-single-source/`（实现分支原 tip `ebbb4392`（分支已随归档清理，该 commit 仅本机 reflog 可达）；归档 commit `5e4a4900`（单亲提交，非 merge）；归档目录按 `.gitignore` 不入库、仅本机可解析）。

**验收**：已入库 `.rddf/reviews/cpptlm-tlm-unit-regblock-spec-single-source-verify.md`（含 `ac_fingerprint`）/ 本机 gitignored verdict cache `.rddf/state/verifier/.ac-verdict-cpptlm-tlm-unit-regblock-spec-single-source.json`：`verification_state = passed`、`failed_acs = []`（AC-1~AC-8 ↔ V28-1~V28-8 全部 pass；1 轮无回环；AC-5 附注见验收报告）。V28-1~V28-8 逐条核销为 `[x]`。

**状态变更**：由 Proposed 转 Accepted（决策已由归档 change 实施并验收）。

## 修订记录

- **2026-12-30 · Tier 2 · 收口（Metadata 回填 + V28-1~V28-8 核销 + Status 转 Accepted）**：**旧→新**：① `## Metadata` 关联 change：`backlog: cpptlm-tlm-unit-regblock-spec-single-source`（待 planner 立项）→ 归档路径 `openspec/changes/archive/2026-12-30-cpptlm-tlm-unit-regblock-spec-single-source/` + 归档 `5e4a4900`（单亲，跨环境锚点）/ 实现 `ebbb4392`（仅本机 reflog 可达）（并注明归档目录不入库）；AC 映射：`待 planner 立项后回填` → `V28-1~V28-8` ↔ change `AC-1~AC-8`（编号对应）+ 已入库验收报告指针；② `## Status` 行 `Proposed` → `Accepted` 并追加归档说明；③ `## Verification` 的 V28-1~V28-8 行首 `[ ]` → `[x]`（判据文本逐字未改）；④ append `## Status Update`（「2026-12-30 · change 归档与 V28-1~V28-8 核销」）与本节；⑤ `docs/adr/README.md` 生成区间由 `python3 scripts/docs/gen_adr_index.py --write` 机械重生成。**语义比较基线声明**：相对 base commit `29c52789`，仅改 Status 行、Metadata 的关联 change / AC 映射两行、V28-1~V28-8 行首勾选框，并新增 append-only `## Status Update` 与 `## 修订记录`、重生成 README 生成区间；D28-1~D28-6 决策正文、Context、Consequences、Alternatives、Verification 判据文本（去行首勾选框后逐字一致）、`ADR-X.27` 与既有审稿记录零 diff；新 SU 仅记录归档 / 验收 / 状态事实，不新增或取代任何 SHALL 或判据义务 ⇒ 按 `ADR-GOV-01` D0「有效语义 = 正文 + 全部有效 SU」，有效语义无扩缩。基准依据 = 本文 `## Status Update`「2026-12-30 · change 归档与 V28-1~V28-8 核销」（SU 日期 + 小节）+ 归档 commit `5e4a4900`（跨环境可达；实现 commit `ebbb4392` 仅本机 reflog 可达）+ 已入库验收报告 `.rddf/reviews/cpptlm-tlm-unit-regblock-spec-single-source-verify.md`；审查报告 = `.rddf/reviews/ADR-X.28-closeout-review.md`（收口审 oracle → critic，含 consumer 证据）。
