# ADR-X.28 审稿记录

- **对象**：`docs/adr/ADR-X.28-regblock-spec-single-source-generated-table.md`（v0.3 · Proposed）；同批次补丁：`docs/adr/ADR-X.27-business-interface-bundle-and-cpphdl-bridge.md`（Tier 2 横幅/SU/修订记录）、`docs/adr/README.md`（生成区间 + §6.1 取代链 1 行）
- **作者**：architect（build agent · architect mode）
- **审稿日期**：2026-12-30
- **审查链**：oracle 2 轮（第 1 轮 `REJECT` 7 组阻断 → v0.2 修订 → 第 2 轮只验闭合 `APPROVE`）→ critic（`review_profile: arch`，1 轮 `APPROVE_WITH_CONDITIONS`，0 BLOCKER）
- **意图检查点**：用户已拍板 **B-1**（RegBlock 寄存器描述单一真源 = CppHDL `ch::ch_dev::ChRegSpec`，构建期生成纯 C++ 表提交入库，OFF 只消费零 CppHDL，ON/CI 新鲜度检查 fail-closed）；范围边界明确（只覆盖 MemMapped RegBlock spec；不改寄存器语义与 6 项数值、不改 CppHDL 仓、不改 RAM 叶子、不把 CppHDL 头引入 `include/`、不改 OFF 零 CppHDL 构建、不推广到其他组件）；无隐藏意图歧义，未单独运行 metis。
- **审查域**：其他审查（oracle 提示声明）。
- **审稿会话说明**：前序交接会话启动的 oracle 子会话无法续接（`not a child of the current session`），在本会话内以相同意图/范围重新发起 oracle 首审（非新一轮，不改变预算口径）。

## 一、oracle 审查（审查域：其他审查）

### 第 1 轮 — `判定: REJECT`（7 组阻断：B1–B7；B-1 方向本身成立）

| 编号 | 根因（摘要） | 处置 |
|---|---|---|
| B1 | CI/ON 自动执行链不成立：GitHub Actions CI 为 OFF-only、无 CppHDL checkout；D28-3 的「ON 构建/CI 至少一条路径执行」在 V28-4 下可被不被任何入口调用的 target 满足 ⇒ 闸存在但不自动执行；「CI fail-closed」把未具备能力写成已决 | **已闭合**：D28-4 在 ON 分支注册 `add_test(NAME regblock_spec_freshness ...)`（`BUILD_TESTS=ON` 时 ON `ctest` 执行；可选 `ALL` target 须显式 `add_dependencies` 且只读）；明确写出当前 GitHub Actions CI OFF-only、不执行本检查、Skipped 不计通过；V28-5 要求不手动调用检查命令时陈旧提交文件必红 |
| B2 | 手改与刷新流程自相矛盾：「字节级（或规范化空白后）」把未决选项留进 Decision（规范化比对会放行空白手改）；生成头写 `${CPPHDL_ROOT}`/临时路径/时间戳 ⇒ 跨 checkout 假红；只定义比对未定义刷新命令；Consequences 把刷新责任误写给 CI；V28-4 篡改若改真工作树违背零污染纪律 | **已闭合**：D28-4 唯一口径 = 字节级；D28-2 真源写固定仓库相对路径、禁绝对/临时路径/时间戳/`__FILE__`/`__DATE__`；D28-3 单一二进制 `--write <path>`（开发者 ON 环境显式刷新并 review 提交）/ `--check <path>`（只读、构建目录独有临时文件、绝不动源码树）；先检生成器退出码再比对；刷新责任改归开发者；V28-4 三类变异全部在构建目录私有临时子目录、零工作树写入 |
| B3 | 生成器实现形态未锁死：硬编码假生成器可过全部 V28；文本/正则解析 `ChRegSpec` 脆弱（`RegEntry` 默认参数省略 + 字面量）；`main()` 渲染核心未参数化无法喂变异 Spec | **已闭合**：D28-3 锁死 C++ 模板反射（`Spec::window`/`tuple_size_v`/`tuple_element_t`）、禁文本解析、`main()` 不构造运行时对象、渲染核心 `template <class Spec>`；V28-4 增真源变异反向测试（改 `reset` / 翻转 `write_side_effect` / 增删 `RegEntry` ⇒ 输出变化且旧提交文件 `--check` 必红、新输出转绿；候选缺失或生成器非 0 必红） |
| B4 | 编译/链接前提写错：「C++23 + CppHDL include」不足以编过 `ch.hpp`（需 7 个 include、`CH_LOG_VERBOSE=0`/`NDEBUG`/条件 `CH_JIT_ENABLED`、`-Wno-unused-parameter -Wno-unused-value -Wno-deprecated-copy`）；耦合桥 target 会传递链接 `libcpphdl.a`/LLVM；生成器 `.cc` 入错源列表污染静态库；未 `add_dependencies` 并行构建竞态；「只要 CppHDL 头可用」与 ON CMake 门冲突 | **已闭合**：D28-3 生成器为独立 `add_executable`（仅 ON 分支，不进既有库）；仅编译设置抽成 INTERFACE target（或共享变量）供桥与生成器共用，生成器不链接桥库/`libcpphdl.a`/LLVM；前置条件如实写为完整 ON CMake 配置前提；可选 `ALL` target 须显式依赖生成器可执行 target |
| B5 | ON 对账条文互斥（D28-4「必须保留」vs V28-5「或等价机械校验」）；生成头符号清单漏 `RegBlockAccess` / `kMemMappedRegBlockRegCount` / `detail::{reg_block_mask, reg_block_table_valid}`；头注释若沿用会自称「真源」；`tuple_size` 绑定依赖生成 count；私有头未定 guard/命名空间 | **已闭合**：D28-5 与 V28-6 统一为全部保留、不得以「等价机械校验」替代，并补枚举值锁与 `window_fits` 断言；D28-2/V28-2 完整列出现有全部符号与类型、count 由 `tuple_size_v` 派生、头注释改为「由 ChRegSpec 生成、非真源」；D28-1/V28-1 锁定私有头 guard 与 `tlm_unit::mem_mapped` 命名空间 |
| B6 | X.27 部分取代手续缺失（未写 Scope/Remaining-Active、未规划 SU/四字段横幅/README §6.1、禁用 Tier 1b 改 X.27）；`src/` 第二个私有 `.hh` 未豁免且根 `AGENTS.md`「首例」文案过期；无文件白名单；V28-6 文档闸命令不全且不可直接执行 | **已闭合**：Metadata 增「取代关系」（Scope / Remaining-Active / Tier 2 SU+横幅+修订记录末条 Tier 2+README §6.1 行，同批次双审；不动 X.27 既有正文与 Status 词表）；D28-1 写明私有 `.hh` 豁免理由并同步根 `AGENTS.md` `src/` 两处豁免文案与 `include/AGENTS.md` 表注；D28-6 补三张白名单（零 diff / 允许修改 / 允许新增）；V28-7 写全带路径的命令（先 `--write` 后 `--check` 及 `docs_adr_index_check.sh`/`docs_index_consistency_check.sh`/`adr_pointer_resolution_check.py` 等） |
| B7 | OFF 零依赖与「初版数值不变」机器判据太弱：本机有 CppHDL/LLVM 时 V28-3 照样绿；未重跑 V27-1 两条 C++23 探针；V28-2 无可测的兼容/零 diff 判据 | **已闭合**：V28-3 要求 `CPPHDL_ROOT=/tmp/opencode/nonexistent-cpphdl` 的干净 OFF 配置+构建成功、`build.ninja` 无生成器引用、重跑 V27-1 两条独立探针（`-fsyntax-only` + `-M` 无 CppHDL 依赖）；D28-5/V28-2 冻结 `mem_mapped_reg_block_leaf.cc` 与 `test_stream_bundle_reg_block.cc` 对 base 零 diff 并写明显式测试命令 |

### 第 2 轮（只核 B1–B7 闭合）— `判定: APPROVE`

B1–B7 全部闭合，无残留阻断点；v0.2 范围内的加固项（枚举值锁、`window_fits`、V28-8 跨仓基线记录且不写入生成文件内容）与闭合口径一致，无冲突。准予进入 critic。

## 二、critic 审查（`review_profile: arch`，第 1 轮）

**结论**：`APPROVE_WITH_CONDITIONS` · `mergeable: yes` · `scope_exceeded: false` · **0 BLOCKER**。

- **BLOCKER 四类排查均通过**：与既有 ADR / `ADR-GOV-01`（Tier 2 横幅结构/落点/禁写入 `## Status`）无冲突；X.28 Metadata「取代关系」与 X.27 横幅/SU/README §6.1 三方口径一致；Scope 精确限定 D27-3 双表形态条款 + D27-5/V27-5 别名落点，Remaining-Active 保留 D27-1/2/4、D27-3 其余契约与 6 项数值、V27-1~4/6~8；既有正文/Status/Decision/Verification 零改动。
- **架构边界自洽**：单一真源私有头（核实 `src/tlm_unit/` 下仅 `cpphdl_bridge_helpers.hh` 一处，D28-1「第二个」事实成立）→ 生成表入库 → OFF 只消费提交件（V28-3 硬证据）→ ON 自动 check；ODR 风险已被「否决 include-path 遮蔽方案」消除；CI OFF-only 边界如实（「Skipped 不计为通过」），无未决写成已决；回退与三张白名单可机判。
- **判据可判定性**：V28-1~V28-8 与 D28-1~D28-6 一一对应且带命令/预期/负例；「等价」「规范化」类开口词已消除；D28-2 符号清单与 `include/tlm_unit/mem_mapped_reg_block_spec.hh` 逐项核对无遗漏；D28-5 保留的 ON `static_assert` 集合与桥 `.cc` 现状吻合。
- **SHOULD_FIX（1 项，已修）**：X.27 `## 修订记录` Tier 2 条目缺 `ADR-GOV-01` D5 必填字段「base commit」→ 已补 `base commit \`725f2ecf\``。
- **NIT（已记录，不改判据）**：D28-3「复用桥编译设置（含条件 `CH_JIT_ENABLED=1`）」与「不链接 `libcpphdl.a`/LLVM」在实现期可能存在链接张力（若 CppHDL 头在 JIT 开时拉入 LLVM 符号）；V28-4 会验证到，实施期在 change `design.md` 记录实际处理（D28-3 的「条件」措辞已留余地，不构成矛盾）。

## 三、预算与结论

- **预算**：oracle 首审 1 + 闭合复审 1（BLOCKER 允许的 1 次复审）；critic 1 轮；未超预算（每 ADR oracle 1 轮 + critic 1 轮 + BLOCKER 复审 1 次口径）。
- **机械闸（落盘后复跑，全绿）**：`python3 scripts/docs/gen_adr_index.py --write` + `--check`、`bash scripts/test/docs_adr_index_check.sh`、`bash scripts/test/docs_index_consistency_check.sh`、`bash scripts/test/docs_sync_check.sh --strict`、`python3 scripts/test/agents_md_lint.py --all --strict`、`python3 scripts/test/adr_pointer_resolution_check.py`、`bash scripts/test/docs_adr_revision_check.sh`（25 份 ADR-X 通过，0 违规）。
- **结论**：oracle 2 轮 + critic 1 轮双审完成，0 BLOCKER；SHOULD_FIX 已处置；`ADR-X.28` 为 `Proposed`（未立项 change，Metadata 以 `backlog: cpptlm-tlm-unit-regblock-spec-single-source` 占位，立项后按 `ADR-GOV-01` Tier 1b 回填 AC 映射与 `## 修订记录`）。同批次 `ADR-X.27` Tier 2 部分取代补丁（横幅 + SU + 修订记录 + README §6.1 登记行）随本报告一并完成双审。
- **下一步**：交用户切 `planner` 立项 `cpptlm-tlm-unit-regblock-spec-single-source`（在 change `design.md`/`tasks.md` 固化生成器 target 名、`--write`/`--check` 命令、CMake 接线与 `<base>` 基线），实施验收按 V28-1~V28-8 执行（V28-3 探针、V28-4 真源变异、V28-5 ON ctest 陈旧必红）。
