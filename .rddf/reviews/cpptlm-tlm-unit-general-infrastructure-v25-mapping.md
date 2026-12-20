# ADR-X.25 V25-1~V25-18 逐条映射与变异证据

- **日期**: 2026-12-20
- **角色**: builder（实施期产物；判定结论归 verifier）
- **契约真源**: `docs/adr/ADR-X.25-tlm-unit-general-infrastructure.md` · `docs/architecture/20-tlm-unit-design-container-infrastructure.md` §8
- **拆分规格**: `.rddf/roadmap/tlm-unit-general-infrastructure-change-split.md`
- **本次门禁取证（2026-12-20）**:
  - `./build/bin/cpptlm_tests "[x25-resolver],[x25-root-cycle],[x25-blueprint],[x25-typical],[x25-txn]"` → `All tests passed (428 assertions in 47 test cases)`
  - `./build/bin/cpptlm_tests "[includer]"` → `All tests passed (10 assertions in 5 test cases)`（含循环 include / 深度上限 / json 重载负例）
  - `./build/bin/cpptlm_tests "[x25-typical]"` → `All tests passed (219 assertions in 14 test cases)`（新增逐字段/路由判别 5 用例后）
  - `./build/bin/cpptlm_tests "[tlm_unit]"` → `All tests passed (2501 assertions in 250 test cases)`
  - `./build/bin/cpptlm_tests "[pcie]"` → `All tests passed (36777 assertions in 453 test cases)`
  - `./build/bin/cpptlm_tests "[cep]"` → `All tests passed (14414 assertions in 666 test cases)`（注意：`test_cep_tilelink_adapter.cc` 的 I-7a AC-8 校验 `docs/adr` 工作区与 HEAD 一致；ADR SU 未提交时该用例红，提交后复跑绿）
  - `./build/bin/cpptlm_tests "[dgpu_soc_timing]"` → `All tests passed (12024 assertions in 37 test cases)`
  - `./build/bin/cpptlm_tests "[simmodule],[chstream],[phase6]"` → `All tests passed (443 assertions in 102 test cases)`
  - `./build/bin/cpptlm_sim --list-types --json` → `count = 65`（无新增生产类型）
  - Debug+ASan（`build-asan` = Debug + `-DUSE_ASAN=ON`）：`ASAN_OPTIONS=detect_leaks=1 ./build-asan/bin/cpptlm_tests "~[vram_ctrl]"` → `All tests passed (888894 assertions in 2836 test cases)`；`ERROR: AddressSanitizer` = 0；`port_manager.hh` 帧 = 0；LSan 汇总 `261066 byte(s) leaked in 1667 allocation(s)`（既有基线泄漏，非本 change 引入，见 §4）
  - 冻结面：`git diff --exit-code -- include/abi/cpptlm_emulator.h include/tlm/gpu/pcie_endpoint_tlm.h include/bundles/pcie_bundles_tlm.hh include/tlm/gpu/pcie_display_device.hh include/core/tlm_unit_codec.hh` → rc=0

## 1. 逐条映射表（V25 → change AC → 测试载体）

| V25 | change / AC | 测试用例（`test/`） | 正向载体 | 负例 / 变异证据 |
|---|---|---|---|---|
| V25-1 | `typical-modules` AC-1 | `ADR25-V25-11/16: L0 透传/变换 + 端到端最小读写链` | 内部 ChStream/Bundle 往返 + 逐字段断言 | 直通/变换字段逐项断言（删映射/改字段必红）；Bundle 不越壳由 `packet-plane` 守卫覆盖 |
| V25-2 | `general-resolver` AC-1 | `ADR25-V25-2: canonical 显式声明双向 pair 可装配`、`未声明模式 / 双标声明装配硬错误`、`角色写反（src 为 Target / dst 为 Initiator）专属报错`、`ADR25-V25-9: 非 TlmUnit 旧路径零回归正控（数字索引 / 显式 exposed 别名 / wildcard）` | canonical 双向 pair 装配成功；非 TlmUnit 数字索引 `peer.1` / exposed 别名 / wildcard 默认端口正控 | 未声明模式硬错误、双标硬错误、角色写反专属报错；纯数字 TlmUnit 标签硬错误（`AC-2: 纯数字端口标签`、`PPR-03`） |
| V25-3 | `general-resolver` AC-2 | `ADR25-V25-3: canonical pair 同 pair 反向响应回程（运行期）`、`ADR25-V25-7: 任意深度嵌套 TlmUnit 路径 + 递归别名解析`、`P5 AC-6: 试点配置可装配 + E2E 经 JSON connections[] 完成往返` | canonical 同 pair 反向响应；纯 JSON 连接 `TlmUnitPacketShell` 真实业务往返（逐字段） | 未声明模式/双标/角色写反/悬空端点/别名循环/超深度（`第 2396 行：别名循环/未解析别名 ⇒ 硬错误`）、`latency != 0`（`ADR25-V25-10: dotted TlmUnit 路径 latency != 0 ⇒ 硬错误`） |
| V25-4 | `txn-runtime` AC-1 | `ADR25-V25-4: 请求入口守卫（只读；Late/Unknown/ingress/handle==0）`、`ADR25-V25-4: 本地表冲突/墓碑 fail-loud + cleanupRootSubtree 清理子条目`、`ADR25-V25-4: split_transaction + complete_child arrived_mask 聚合与迟到 fail-loud`、`ADR25-V25-4: 四角色账本语义（终端/转发只清本地；根所有者收口全局）`、`ADR25-V25-12: Merger 同 handle 在途冲突 fail-loud`、`P5 AC-2 + ADR25-V25-4: ingress 壳业务拒绝后账本/池清零且合法请求可通` | 多入回程/守卫 Accept/Late/ingress 自动分配；`arrived_mask` 乱序聚合；四角色本地/全局收口语义 | Late/Unknown/handle==0/strict 负例；同 handle active 冲突与 completed 墓碑 fail-loud；`complete_child` 迟到（父已完成）抛错；`cleanupRootSubtree` 后 `ledger_size()` 回基线 |
| V25-5 | `txn-runtime` AC-2 | `ADR25-V25-5: 自发事务默认根身份 + root 收口账本回基线`、`ADR25-V25-8: 多 bank 独立 do_reset（单 bank 复位不影响邻 bank 在途条目）`、`P5 AC-2` 系列（业务校验/结构错误/账本与池零残留）、`ADR25-V25-5: ShellInletPort process 抛异常时 PacketReleaseGuard 仍释放入向包` | 自发事务身份字段逐项断言、完成上下文、`do_reset` 清本地表 | 业务校验四类负例（cmd/len/capacity/顺序）、结构错误优先级、`PacketReleaseGuard` 池回基线 + 异常展开路径实测池回基线 |
| V25-6 | `txn-runtime` AC-3 | `ADR25-V25-17: 多入口并发读写 + 延迟响应乱序（crossbar 按 handle 回正确来源）`、`ADR25-V25-16: 同 tick 调用栈立即回响应（重入投递）` | 多 outstanding 乱序逐 handle `cmd`+payload；同 tick 重入 | Merger 冲突 fail-loud；有界 tick watchdog 断言；旧壳单在途语义回归（P5 AC-5） |
| V25-7 | `general-resolver` AC-2/AC-3 + `root-cycle-detection` AC-1~AC-4 | `ADR25-V25-7: 跨层环（根级全树检测）⇒ 硬错误`、`已登记逻辑转发边跨层闭合成环 ⇒ 硬错误；合法多跳转发链通过`、`多层递归别名解析到孙层端口（实际接线）`、`嵌套 inline connections 引用祖先/根 ⇒ 硬错误`、`嵌套实例不存在 ⇒ 硬错误；重复 mirror 标签 ⇒ 硬错误`、`ADR25-V25-7: 仅 ChStream pair 不入 TlmUnit 环图`、`二次装配后 AssemblyContext 边属主快照无残留` | 合法跨层双向 pair / 多跳转发链 / 多层别名接线 | 跨层环/逻辑边环/别名循环/祖先引用/重复 mirror/超深度硬错误；ChStream 双向互连不误报；二次装配边计数快照 `edges.size() == 2` |
| V25-8 | `blueprint-base` AC-1~AC-4 + `txn-runtime` AC-5 | `ADR25-V25-8: TlmUnit 蓝图基座（params.template）+ 多 bank 独立实例`、`蓝图冲突（inline modules + 生效蓝图）硬错误；空串抑制合法`、`类型级默认蓝图 + 非法 template 类型`、`蓝图内部 connections 生效 + 契约违例硬错误`、`蓝图单次装配实例计数 + 非法输入 + 失败原子性`、`蓝图非法输入（内部重名/未声明模块引用/循环 include）⇒ 硬错误`、`多 bank 独立 do_reset`、`多 bank 跨 bank 迟到响应隔离 + 单 bank reset 不重置全局水位`、`ADR25-V25-18: 层次化多 bank（蓝图 bank + 同类 inline bank + 递归别名 + 独立 do_reset）` | 蓝图加载/内部 connections/单次装配实例计数 == 2；多 bank 独立 reset 与水水位 | 冲突/非法 template/契约违例（outputs/空 modules/modules 非数组）/内部重名/未声明模块引用/循环 include 硬错误；失败后同 factory 可重新成功装配（原子性）；跨 bank 迟到响应 `DrainLate` 且邻 bank 条目不受影响 |
| V25-9 | `e2e-scenarios` AC-4 | 横向门禁（见文首取证）；另 `旧 TlmUnitPacketShell 示例配置可加载运行`（`P5 AC-6`、`M4-AC3`） | `[tlm_unit]` / `[pcie]` / `[cep]` / `[dgpu_soc_timing]` / `[simmodule]` / `[chstream]` / `[phase6]` 全绿；`--list-types` 65 不变；Debug+ASan `~[vram_ctrl]` 2836 cases 全绿 | 冻结面/23 ABI/`tlm_unit_codec.hh` 零 diff：见 commit 范围与 `git diff --exit-code` 检查（实施期未改这些文件）；ASan 错误 0 / `port_manager.hh` 泄漏帧 0；LSan 剩余 261066 B 为既有基线（见 §4） |
| V25-10 | `txn-runtime` AC-4 + `e2e-scenarios` AC-5 | `ADR25-V25-10: TlmUnit::tick() 子模块按名称稳定顺序`、`ADR25-V25-10: dotted TlmUnit 路径 latency != 0 ⇒ 硬错误` | 注册顺序 `b,a` 与声明顺序反转后 tick 顺序恒为 `a,b,host` | dotted/递归 latency != 0 硬错误；无 retry-queue/timing API/JSON 键（本批未引入） |
| V25-11 | `typical-modules` AC-1 | `ADR25-V25-11/16: L0 透传/变换 + 端到端最小读写链`、`ADR25-V25-11: PassThrough 透传 / Transform address += 0x10 逐字段`、`ADR25-V25-11: MemoryUnit 写存/读回逐字节 + 未写地址返回零` | PassThrough / Transform / MemoryUnit 逐字段往返（正反程） | 字段逐项断言 + 代码级变异 M1/M2/M3 必红（见 §2）；无内部 ChStream 正控 |
| V25-12 | `typical-modules` AC-2 | `ADR25-V25-12: L1 分流/汇合模块`、`ADR25-V25-12: Splitter 按 address bit0 分流 + 多路响应无串扰`、`ADR25-V25-12: Merger 按 handle 回正确来源 + 汇合回程无串扰`、`ADR25-V25-12: Merger 同 handle 在途冲突 fail-loud` | 按位分流、多路响应无串扰、回正确来源 | 同 handle 冲突 fail-loud；代码级变异 M4/M5 必红（见 §2） |
| V25-13 | `typical-modules` AC-3 | `ADR25-V25-13/17: L2 仲裁/交叉开关 + 多入口并发读写拓扑`、`ADR25-V25-13: Crossbar 按 address 路由 + 按 handle 回正确上游` | 交叉路由 + 仲裁、多 outstanding 乱序逐 handle `cmd`+payload | 乱序不错配断言 + 有界 tick watchdog；代码级变异 M6 必红（见 §2） |
| V25-14 | `typical-modules` AC-4 | `ADR25-V25-14: L2 有状态服务（tick 驱动自发事务 + 响应收口）` | tick 状态机 + 自发事务 + 完成收口 | 账本回基线；寄存器类无自发正控（同文件覆盖） |
| V25-15 | `typical-modules` AC-5 | `ADR25-V25-15/18: L3 层次化多 bank（含嵌套 pass-through+memory）端到端`、`ADR25-V25-18: 层次化多 bank（蓝图 bank + 同类 inline bank + 递归别名 + 独立 do_reset）` | 2~3 层、蓝图 + 同类多实例、递归别名 | 环/别名负例硬错误；独立 `do_reset` |
| V25-16 | `e2e-scenarios` AC-1 | `ADR25-V25-11/16`、`ADR25-V25-16: 同 tick 调用栈立即回响应（重入投递）` | 写后读回逐字段（address/data/cmd/is_write） | 字段逐项断言 + 重入/乱序配对 |
| V25-17 | `e2e-scenarios` AC-2 | `ADR25-V25-13/17`、`ADR25-V25-17: 多入口并发读写 + 延迟响应乱序` | 多入口并发、自发与入向并存、handle 配对回正确来源 | 同 handle 冲突 fail-loud；账本/池回基线；watchdog |
| V25-18 | `e2e-scenarios` AC-3 | `ADR25-V25-15/18`、`ADR25-V25-18` | 层次化多 bank 端到端、跨层读写、独立 reset | Bundle 不越壳（守卫负例）、跨层环/别名负例、每 bank 独立 `do_reset` |

## 2. 变异证据口径（split §4.6）

- **逐字段断言（可机判）**：V25-1/11/16/17 的 `address`/`data`/`cmd`/`is_write`、handle 配对、账本/池计数均逐项 `REQUIRE` ⇒ 任一映射被删或恒真化，对应用例必红（测试断言即变异判据，无需注入代码）。
- **明文负例即变异判据**：参数错误/未声明模式/双标/角色写反/别名循环/跨层环/冲突等均以「同一夹具只翻转单一变量 ⇒ 必红」形态构造。
- **代码级最小变异注入（2026-12-20，已执行；每次注入 → 重编译 `cpptlm_tests` → 跑 `[x25-typical]` → 记录失败 → `git checkout` 还原并复跑全绿）**：

| # | 注入变异（`examples/tlm_unit_modules/tlm_unit_typical_modules.hh`） | 预期判别 | 实测失败 |
|---|---|---|---|
| M1 | `TransformUnit::transform_request` 的 `address += 0x10` → `+ 0x11` | V25-11 变换逐字段 | `test_tlm_unit_typical_modules.cc:531`: `81 == 80`（13 passed / 1 failed） |
| M2 | `SinglePortForwardUnit::transform_request` 默认（PassThrough）改为 `address += 1` | V25-11 直通逐字段不变 | `:531`: `65 == 64`（1 failed） |
| M3 | `MemoryUnit` 写存 `mem_[addr] = data` → `mem_[addr + 8] = data` | V25-11 写存/读回逐字节 | `:600`: `memcmp(...) == 0` 失败（8 failed） |
| M4 | `SplitterUnit` 分流 `(hi ? out1_ : out0_)` → `(hi ? out0_ : out1_)` | V25-12 按 address bit0 分流 | `:660`: `65 == 64`（2 failed） |
| M5 | `MergerUnit` 回程来源 `(src == 0 ? in0_ : in1_)` → `(src == 0 ? in1_ : in0_)` | V25-12 按 handle 回正确来源 | `:764`: `9202 == 9201`（2 failed） |
| M6 | `CrossbarUnit` 路由 `(hi ? out1_ : out0_)` → `(hi ? out0_ : out1_)` | V25-13 按 address 路由 | `:832`: `9301 == 9302`（1 failed） |

- **未注入最小变异的项（显式标为人工审查项）**：
  - 未登记逻辑转发边（契约违约）—— 文档约束 + 转正测，未做静态守卫测试。

## 3. 本次新增收口测试（2026-12-20）

| 缺口 | 新增用例 | 标签 |
|---|---|---|
| 非 TlmUnit 旧路径零回归正控（数字索引 / 显式 exposed 别名 / wildcard） | `ADR25-V25-9: 非 TlmUnit 旧路径零回归正控…` | `[x25-resolver]` |
| ChStream-only pair 不入环图（显式负例：双向互连不误报） | `ADR25-V25-7: 仅 ChStream pair 不入 TlmUnit 环图…` | `[x25-root-cycle]` |
| 二次装配边属主快照（`AssemblyContext` `allEdges` 计数） | `ADR25-V25-7: 二次装配后 AssemblyContext 边属主快照无残留…` | `[x25-root-cycle]` |
| 跨 bank 迟到响应隔离 + 单 bank reset 不重置全局水位 | `ADR25-V25-8: 多 bank 跨 bank 迟到响应隔离…` | `[x25-blueprint]` |
| 蓝图单次装配计数 + 非法输入 + 失败原子性 | `ADR25-V25-8: 蓝图单次装配实例计数 + 非法输入 + 失败原子性` | `[x25-blueprint]` |
| 蓝图内部重名 / 未声明模块引用 / 循环 include 硬错误 | `ADR25-V25-8: 蓝图非法输入（内部重名/未声明模块引用/循环 include）⇒ 硬错误` | `[x25-blueprint]` |
| ingress 壳业务拒绝后账本/池清零 + 后续合法请求可通 | `P5 AC-2 + ADR25-V25-4: ingress 壳业务拒绝后账本/池清零且合法请求可通` | `[tlm-unit][leaf-shell][x25-txn]` |
| 蓝图模块条目缺 `name` ⇒ 契约违例 | `ADR25-V25-8: 蓝图模块条目缺 name ⇒ 契约违例硬错误` | `[x25-blueprint]` |
| `JsonIncluder` 循环 include / 深度上限（32） | `JsonIncluderTest CyclicIncludeRejected` / `IncludeDepthLimitRejected` | `[json][includer]` |
| `JsonIncluder` 对象重载循环 include | `JsonIncluderTest JsonObjectOverloadCycleRejected` | `[json][includer]` |
| `split_transaction` + `complete_child` 乱序聚合 / 迟到 fail-loud | `ADR25-V25-4: split_transaction + complete_child arrived_mask 聚合与迟到 fail-loud` | `[x25-txn]` |
| 四角色账本语义（终端/转发只清本地；根所有者收口） | `ADR25-V25-4: 四角色账本语义（终端/转发只清本地；根所有者收口全局）` | `[x25-txn]` |
| PassThrough 逐字段透传 / Transform 逐字段 `address += 0x10`（正反程） | `ADR25-V25-11: PassThrough 透传 / Transform address += 0x10 逐字段` | `[x25-typical]` |
| MemoryUnit 写存/读回逐字节 + 未写地址返回零 | `ADR25-V25-11: MemoryUnit 写存/读回逐字节 + 未写地址返回零` | `[x25-typical]` |
| Splitter 按 address bit0 分流 + 多路响应无串扰 | `ADR25-V25-12: Splitter 按 address bit0 分流 + 多路响应无串扰` | `[x25-typical]` |
| Merger 按 handle 回正确来源 + 汇合回程无串扰 | `ADR25-V25-12: Merger 按 handle 回正确来源 + 汇合回程无串扰` | `[x25-typical]` |
| Crossbar 按 address 路由 + 按 handle 回正确上游 | `ADR25-V25-13: Crossbar 按 address 路由 + 按 handle 回正确上游` | `[x25-typical]` |
| `ShellInletPort` `process` 抛异常时 `PacketReleaseGuard` 仍释放入向包 | `ADR25-V25-5: ShellInletPort process 抛异常时 PacketReleaseGuard 仍释放入向包` | `[tlm-unit][leaf-shell][x25-txn]` |

对应实现修复（随本次测试一并落地）：
- `include/utils/json_includer.hh`：include 循环检测 + 深度上限（32）⇒ 循环 include 硬错误。
- `include/core/tlm_unit.hh`：蓝图内部实例名唯一 + 内部 `connections` 引用未声明模块 ⇒ 硬错误（仅蓝图路径，不动非 TlmUnit 旧路径）。

## 4. 遗留 / 备注（2026-12-20 更新）

- **Debug+ASan 已执行并收口**：`build-asan`（Debug + `-DUSE_ASAN=ON`）`ASAN_OPTIONS=detect_leaks=1 ./build-asan/bin/cpptlm_tests "~[vram_ctrl]"` → `All tests passed (888894 assertions in 2836 test cases)`；`ERROR: AddressSanitizer` = 0；`port_manager.hh` 帧 = 0（F-3 零）；LSan 汇总 `261066 byte(s) leaked in 1667 allocation(s)` 属既有基线（`PacketPool::acquire` / 旧测试 `replace_txn_block` 等，非本 change 引入；口径对齐 V23-4）。
- **ASan 腿前置修正（既有测试侧缺陷，非本 change 引入）**：3 处 CEP 测试用 `const char* == "AC-xx"` 比较字面量指针（`test_cep_cxl_dcoh_instance_decl.cc:240` / `test_cep_tilelink_instance_decl.cc:162` / `test_cep_adapter_schema_contracts.cc:332`），在 ASan 的 `-fno-merge-constants` 下指针不同 ⇒ 误红；已改为 `std::string("AC-xx")`（表达式值不变，仅恢复可复现性）。
- **ADR-X.25 Status** 仍为 `Proposed`（转 `Accepted` 需 user 显式裁决，per 既有 ADR 先例）。
- **验收 / 归档**：p5 与 6 个新 change 仍待 verifier 判定与归档（本轮为 builder 收口证据；`iteration.json` 未登记这 6 个 change，且 p5 为 `proposed / tasks_done=None`，需按 rdd-workflow 流程对齐后再走 rdd-verifier）。
