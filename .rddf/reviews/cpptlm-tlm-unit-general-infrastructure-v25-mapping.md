# ADR-X.25 V25-1~V25-18 逐条映射与变异证据

- **日期**: 2026-12-20
- **角色**: builder（实施期产物；判定结论归 verifier）
- **契约真源**: `docs/adr/ADR-X.25-tlm-unit-general-infrastructure.md` · `docs/architecture/20-tlm-unit-design-container-infrastructure.md` §8
- **拆分规格**: `.rddf/roadmap/tlm-unit-general-infrastructure-change-split.md`
- **本次门禁取证（2026-12-20）**:
  - `./build/bin/cpptlm_tests "[x25-resolver],[x25-root-cycle],[x25-blueprint],[x25-typical],[x25-txn]"` → `All tests passed (289 assertions in 41 test cases)`
  - `./build/bin/cpptlm_tests "[includer]"` → `All tests passed (9 assertions in 4 test cases)`（含循环 include / 深度上限负例）
  - `./build/bin/cpptlm_tests "[tlm_unit]"` → `All tests passed (2362 assertions in 244 test cases)`
  - `./build/bin/cpptlm_tests "[pcie]"` → `All tests passed (36777 assertions in 453 test cases)`
  - `./build/bin/cpptlm_tests "[cep]"` → `All tests passed (14414 assertions in 666 test cases)`（注意：`test_cep_tilelink_adapter.cc` 的 I-7a AC-8 校验 `docs/adr` 工作区与 HEAD 一致；ADR SU 未提交时该用例红，提交后复跑绿）
  - `./build/bin/cpptlm_tests "[dgpu_soc_timing]"` → `All tests passed (12024 assertions in 37 test cases)`
  - `./build/bin/cpptlm_tests "[simmodule],[chstream],[phase6]"` → `All tests passed (443 assertions in 102 test cases)`
  - `./build/bin/cpptlm_sim --list-types --json` → `count = 65`（无新增生产类型）
  - 冻结面：`git diff --exit-code -- include/abi/cpptlm_emulator.h include/tlm/gpu/pcie_endpoint_tlm.h include/bundles/pcie_bundles_tlm.hh include/tlm/gpu/pcie_display_device.hh include/core/tlm_unit_codec.hh` → rc=0

## 1. 逐条映射表（V25 → change AC → 测试载体）

| V25 | change / AC | 测试用例（`test/`） | 正向载体 | 负例 / 变异证据 |
|---|---|---|---|---|
| V25-1 | `typical-modules` AC-1 | `ADR25-V25-11/16: L0 透传/变换 + 端到端最小读写链` | 内部 ChStream/Bundle 往返 + 逐字段断言 | 直通/变换字段逐项断言（删映射/改字段必红）；Bundle 不越壳由 `packet-plane` 守卫覆盖 |
| V25-2 | `general-resolver` AC-1 | `ADR25-V25-2: canonical 显式声明双向 pair 可装配`、`未声明模式 / 双标声明装配硬错误`、`角色写反（src 为 Target / dst 为 Initiator）专属报错`、`ADR25-V25-9: 非 TlmUnit 旧路径零回归正控（数字索引 / 显式 exposed 别名 / wildcard）` | canonical 双向 pair 装配成功；非 TlmUnit 数字索引 `peer.1` / exposed 别名 / wildcard 默认端口正控 | 未声明模式硬错误、双标硬错误、角色写反专属报错；纯数字 TlmUnit 标签硬错误（`AC-2: 纯数字端口标签`、`PPR-03`） |
| V25-3 | `general-resolver` AC-2 | `ADR25-V25-3: canonical pair 同 pair 反向响应回程（运行期）`、`ADR25-V25-7: 任意深度嵌套 TlmUnit 路径 + 递归别名解析`、`P5 AC-6: 试点配置可装配 + E2E 经 JSON connections[] 完成往返` | canonical 同 pair 反向响应；纯 JSON 连接 `TlmUnitPacketShell` 真实业务往返（逐字段） | 未声明模式/双标/角色写反/悬空端点/别名循环/超深度（`第 2396 行：别名循环/未解析别名 ⇒ 硬错误`）、`latency != 0`（`ADR25-V25-10: dotted TlmUnit 路径 latency != 0 ⇒ 硬错误`） |
| V25-4 | `txn-runtime` AC-1 | `ADR25-V25-4: 请求入口守卫（只读；Late/Unknown/ingress/handle==0）`、`ADR25-V25-4: 本地表冲突/墓碑 fail-loud + cleanupRootSubtree 清理子条目`、`ADR25-V25-4: split_transaction + complete_child arrived_mask 聚合与迟到 fail-loud`、`ADR25-V25-4: 四角色账本语义（终端/转发只清本地；根所有者收口全局）`、`ADR25-V25-12: Merger 同 handle 在途冲突 fail-loud`、`P5 AC-2 + ADR25-V25-4: ingress 壳业务拒绝后账本/池清零且合法请求可通` | 多入回程/守卫 Accept/Late/ingress 自动分配；`arrived_mask` 乱序聚合；四角色本地/全局收口语义 | Late/Unknown/handle==0/strict 负例；同 handle active 冲突与 completed 墓碑 fail-loud；`complete_child` 迟到（父已完成）抛错；`cleanupRootSubtree` 后 `ledger_size()` 回基线 |
| V25-5 | `txn-runtime` AC-2 | `ADR25-V25-5: 自发事务默认根身份 + root 收口账本回基线`、`ADR25-V25-8: 多 bank 独立 do_reset（单 bank 复位不影响邻 bank 在途条目）`、`P5 AC-2` 系列（业务校验/结构错误/账本与池零残留） | 自发事务身份字段逐项断言、完成上下文、`do_reset` 清本地表 | 业务校验四类负例（cmd/len/capacity/顺序）、结构错误优先级、`PacketReleaseGuard` 池回基线；异常中途抛出清理由 RAII 守卫 + 池断言覆盖（无独立注入点 ⇒ 人工审查项） |
| V25-6 | `txn-runtime` AC-3 | `ADR25-V25-17: 多入口并发读写 + 延迟响应乱序（crossbar 按 handle 回正确来源）`、`ADR25-V25-16: 同 tick 调用栈立即回响应（重入投递）` | 多 outstanding 乱序逐 handle `cmd`+payload；同 tick 重入 | Merger 冲突 fail-loud；有界 tick watchdog 断言；旧壳单在途语义回归（P5 AC-5） |
| V25-7 | `general-resolver` AC-2/AC-3 + `root-cycle-detection` AC-1~AC-4 | `ADR25-V25-7: 跨层环（根级全树检测）⇒ 硬错误`、`已登记逻辑转发边跨层闭合成环 ⇒ 硬错误；合法多跳转发链通过`、`多层递归别名解析到孙层端口（实际接线）`、`嵌套 inline connections 引用祖先/根 ⇒ 硬错误`、`嵌套实例不存在 ⇒ 硬错误；重复 mirror 标签 ⇒ 硬错误`、`ADR25-V25-7: 仅 ChStream pair 不入 TlmUnit 环图`、`二次装配后 AssemblyContext 边属主快照无残留` | 合法跨层双向 pair / 多跳转发链 / 多层别名接线 | 跨层环/逻辑边环/别名循环/祖先引用/重复 mirror/超深度硬错误；ChStream 双向互连不误报；二次装配边计数快照 `edges.size() == 2` |
| V25-8 | `blueprint-base` AC-1~AC-4 + `txn-runtime` AC-5 | `ADR25-V25-8: TlmUnit 蓝图基座（params.template）+ 多 bank 独立实例`、`蓝图冲突（inline modules + 生效蓝图）硬错误；空串抑制合法`、`类型级默认蓝图 + 非法 template 类型`、`蓝图内部 connections 生效 + 契约违例硬错误`、`蓝图单次装配实例计数 + 非法输入 + 失败原子性`、`蓝图非法输入（内部重名/未声明模块引用/循环 include）⇒ 硬错误`、`多 bank 独立 do_reset`、`多 bank 跨 bank 迟到响应隔离 + 单 bank reset 不重置全局水位`、`ADR25-V25-18: 层次化多 bank（蓝图 bank + 同类 inline bank + 递归别名 + 独立 do_reset）` | 蓝图加载/内部 connections/单次装配实例计数 == 2；多 bank 独立 reset 与水水位 | 冲突/非法 template/契约违例（outputs/空 modules/modules 非数组）/内部重名/未声明模块引用/循环 include 硬错误；失败后同 factory 可重新成功装配（原子性）；跨 bank 迟到响应 `DrainLate` 且邻 bank 条目不受影响 |
| V25-9 | `e2e-scenarios` AC-4 | 横向门禁（见文首取证）；另 `旧 TlmUnitPacketShell 示例配置可加载运行`（`P5 AC-6`、`M4-AC3`） | `[tlm_unit]` / `[pcie]` / `[cep]` / `[dgpu_soc_timing]` / `[simmodule]` / `[chstream]` / `[phase6]` 全绿；`--list-types` 65 不变 | 冻结面/23 ABI/`tlm_unit_codec.hh` 零 diff：见 commit 范围与 `git diff --exit-code` 检查（实施期未改这些文件）；Debug+ASan 未在本轮执行（见 §4 遗留） |
| V25-10 | `txn-runtime` AC-4 + `e2e-scenarios` AC-5 | `ADR25-V25-10: TlmUnit::tick() 子模块按名称稳定顺序`、`ADR25-V25-10: dotted TlmUnit 路径 latency != 0 ⇒ 硬错误` | 注册顺序 `b,a` 与声明顺序反转后 tick 顺序恒为 `a,b,host` | dotted/递归 latency != 0 硬错误；无 retry-queue/timing API/JSON 键（本批未引入） |
| V25-11 | `typical-modules` AC-1 | `ADR25-V25-11/16: L0 透传/变换 + 端到端最小读写链` | PassThrough / Transform 逐字段往返 | 字段逐项断言（删字段/改字段必红）；无内部 ChStream 正控 |
| V25-12 | `typical-modules` AC-2 | `ADR25-V25-12: L1 分流/汇合模块`、`ADR25-V25-12: Merger 同 handle 在途冲突 fail-loud` | 多路响应无串扰、回正确来源 | 同 handle 冲突 fail-loud |
| V25-13 | `typical-modules` AC-3 | `ADR25-V25-13/17: L2 仲裁/交叉开关 + 多入口并发读写拓扑` | 路由 + 仲裁、多 outstanding 乱序逐 handle `cmd`+payload | 乱序不错配断言 + 有界 tick watchdog |
| V25-14 | `typical-modules` AC-4 | `ADR25-V25-14: L2 有状态服务（tick 驱动自发事务 + 响应收口）` | tick 状态机 + 自发事务 + 完成收口 | 账本回基线；寄存器类无自发正控（同文件覆盖） |
| V25-15 | `typical-modules` AC-5 | `ADR25-V25-15/18: L3 层次化多 bank（含嵌套 pass-through+memory）端到端`、`ADR25-V25-18: 层次化多 bank（蓝图 bank + 同类 inline bank + 递归别名 + 独立 do_reset）` | 2~3 层、蓝图 + 同类多实例、递归别名 | 环/别名负例硬错误；独立 `do_reset` |
| V25-16 | `e2e-scenarios` AC-1 | `ADR25-V25-11/16`、`ADR25-V25-16: 同 tick 调用栈立即回响应（重入投递）` | 写后读回逐字段（address/data/cmd/is_write） | 字段逐项断言 + 重入/乱序配对 |
| V25-17 | `e2e-scenarios` AC-2 | `ADR25-V25-13/17`、`ADR25-V25-17: 多入口并发读写 + 延迟响应乱序` | 多入口并发、自发与入向并存、handle 配对回正确来源 | 同 handle 冲突 fail-loud；账本/池回基线；watchdog |
| V25-18 | `e2e-scenarios` AC-3 | `ADR25-V25-15/18`、`ADR25-V25-18` | 层次化多 bank 端到端、跨层读写、独立 reset | Bundle 不越壳（守卫负例）、跨层环/别名负例、每 bank 独立 `do_reset` |

## 2. 变异证据口径（split §4.6）

- **逐字段断言（可机判）**：V25-1/11/16/17 的 `address`/`data`/`cmd`/`is_write`、handle 配对、账本/池计数均逐项 `REQUIRE` ⇒ 任一映射被删或恒真化，对应用例必红（测试断言即变异判据，无需注入代码）。
- **明文负例即变异判据**：参数错误/未声明模式/双标/角色写反/别名循环/跨层环/冲突等均以「同一夹具只翻转单一变量 ⇒ 必红」形态构造。
- **未注入最小变异的项（显式标为人工审查项）**：
  - `典型模块` 的 Transform 字段变换 / Memory 读写存储 —— 实现侧映射在 `examples/tlm_unit_modules/tlm_unit_typical_modules.hh`，未做「临时注入错误映射 → 跑测试 → 还原」的代码级变异；逐字段断言存在。
  - 壳 `PacketReleaseGuard` 异常中途抛出清理 —— 仅以 RAII 机制 + 正常/业务拒绝路径池计数断言覆盖，未构造注入点。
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
| `split_transaction` + `complete_child` 乱序聚合 / 迟到 fail-loud | `ADR25-V25-4: split_transaction + complete_child arrived_mask 聚合与迟到 fail-loud` | `[x25-txn]` |
| 四角色账本语义（终端/转发只清本地；根所有者收口） | `ADR25-V25-4: 四角色账本语义（终端/转发只清本地；根所有者收口全局）` | `[x25-txn]` |

对应实现修复（随本次测试一并落地）：
- `include/utils/json_includer.hh`：include 循环检测 + 深度上限（32）⇒ 循环 include 硬错误。
- `include/core/tlm_unit.hh`：蓝图内部实例名唯一 + 内部 `connections` 引用未声明模块 ⇒ 硬错误（仅蓝图路径，不动非 TlmUnit 旧路径）。

## 4. 遗留（未在本轮完成）

- **Debug+ASan**（过滤 `~[vram_ctrl]`）未在本轮重跑（V25-9 要求项），需在验收前补跑。
- **缺陷修复重跑**：`include/utils/json_includer.hh` 与 `include/core/tlm_unit.hh` 为头文件改动，需重新全量 `[tlm_unit]` 回归（见收口验证提交）。
- **ADR-X.25 Status** 仍为 `Proposed`（转 `Accepted` 需 user 显式裁决，per 既有 ADR 先例）。
