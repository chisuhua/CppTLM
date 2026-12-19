# TlmUnit 通用基础设施 — change 拆分规格（planner · 2026-12-19）

> **真源**：`docs/adr/ADR-X.25-tlm-unit-general-infrastructure.md`（v0.5）· `docs/architecture/20-tlm-unit-design-container-infrastructure.md`（v0.5，§8 判据细则唯一规范源）。
> **本文件**：拆分顺序/依赖/V25 归属矩阵/共享门禁/裁决与迁移清单（各 improvement/proposal 引用本文件，不重复长文）。
> **阶段说明**：planner 阶段产出 = improvement（5 段）+ `proposal.md`；`design.md` / `tasks.md` / `.openspec.yaml` / `specs/` delta 由 **builder P0/P1** 补齐（`openspec validate --strict` 在 builder 补齐后执行，不作为 planner 阶段门禁）。

## 1. 六个 change（线性实施顺序；共享 `tlm_unit.hh`/`module_factory.cc` ⇒ 必须串行）

**前置（必读）**：既有 active change **`cpptlm-tlm-unit-p5-leaf-shell-pilot`**（approved · execution pending，`.rddf/state/builder/cpptlm-tlm-unit-p5-leaf-shell-pilot.json`）**必须先实施并归档**，再启动本批 #1。理由：① V25-3「纯 JSON 连接 `TlmUnitPacketShell` 真实业务往返」依赖 p5 的 payload↔`CacheReqBundle`/`CacheRespBundle` 业务字段映射与 `Packet::cmd` 还原（p5 未落地时该判据会 vacuous 假绿）；② p5 与 #1/#3 共享 `src/core/module_factory.cc`（守卫两落点 vs 解析器）、`include/core/AGENTS.md`（壳能力边界 vs `do_reset` 表述）、`ADR-X.22` SU、`tlm-unit-assembly-surface` delta ⇒ 纳入串行合并清单。若用户选择把 p5 吸收进 #1，须先显式裁决并在 p5 的 SU 标注被取代（不默认吸收）。

**串行共享文件清单（含前置 p5）**：`include/core/tlm_unit.hh`、`include/core/tlm_unit_packet_port.hh`、`src/core/module_factory.cc`、`include/core/AGENTS.md`、`ADR-X.22` SU、`tlm-unit-assembly-surface` main spec delta。

| 序 | change | 范围 | 依赖 | 主责 V25 |
|---|---|---|---|---|
| 1 | `cpptlm-tlm-unit-general-resolver` | D25-2 端口/模式 + D25-4 唯一递归解析器/别名/父子边界/校验范围 | **p5 已归档** | V25-2, V25-3, V25-7（解析器/别名/父子边界部分） |
| 2 | `cpptlm-tlm-unit-root-cycle-detection` | D25-4 根级全树环检测（端口粒度 + `AssemblyContext` + 逻辑边 helper） | 1 | V25-7（环检测部分） |
| 3 | `cpptlm-tlm-unit-txn-runtime` | D25-3 事务运行时（本地表/多入回程/入口守卫/四角色账本/自发/多 outstanding/确定性）+ D25-6 | 1 | V25-4, V25-5, V25-6, V25-10 |
| 4 | `cpptlm-tlm-unit-blueprint-base` | D25-5 通用蓝图基座 + 多 bank | 1, 2, 3 | V25-8 |
| 5 | `cpptlm-tlm-unit-typical-modules` | V25-1 + V25-11~15 典型逻辑模块（L0~L3） | 1,2,3,4 | V25-1, V25-11, V25-12, V25-13, V25-14, V25-15 |
| 6 | `cpptlm-tlm-unit-e2e-scenarios` | V25-16~18 端到端协同示例 + V25-9/V25-10 横向门禁收口 | 1~5 | V25-16, V25-17, V25-18, V25-9, V25-10（门禁） |

- **6 个 change 的 `siblings` 互相对称列出其余 5 个名字**。
- 共享文件（`include/core/tlm_unit.hh`、`include/core/tlm_unit_packet_port.hh`、`src/core/module_factory.cc`）按上表**串行合并**，不并行。

## 2. V25 → change 唯一归属矩阵（每条有且仅有一个主责 change）

| V25 | 主责 change | 说明 |
|---|---|---|
| V25-1 | typical-modules | 自定义 TlmUnit 子类 + 内部 ChStream/Bundle 往返 |
| V25-2 | general-resolver | 端口声明/标签/角色/显式模式/AC-6 护栏 |
| V25-3 | general-resolver | 同级 TlmUnit JSON 拓扑（canonical 同 pair 反向回程正控、纯 JSON 连接 P5 shell 业务往返、重复绑定硬错误、悬空端口 = JSON 端点不可解析、空 `connections` 既有示例保留、latency=0 正控 + !=0 负控） |
| V25-4 | txn-runtime | 多入回程/冲突预检/入口守卫/四角色账本 |
| V25-5 | txn-runtime | 自发事务/错误异常复位清理/重复 vs 迟到 |
| V25-6 | txn-runtime | 多 outstanding 乱序 + 同 tick 重入 |
| V25-7 | general-resolver（解析器/别名/父子边界）+ root-cycle-detection（环检测） | 环检测部分仅在 #2 主责，解析器/别名/父子边界在 #1 主责 |
| V25-8 | blueprint-base（蓝图/冲突/多 bank）+ txn-runtime（reset 作用域，见其 AC-5） | 主责 = blueprint-base；reset 作用域片段由 #3 承接（与 V25-7 同款分担注记） |
| V25-9 | e2e-scenarios（横向门禁收口） | 各 change 的局部门禁见 §3；最终全量零回归在 #6 收口 |
| V25-10 | txn-runtime（确定性 tick + latency 范围）+ e2e-scenarios（门禁收口） | 时延/背压范围在 #1/#3 实现；最终门禁在 #6 |
| V25-11 | typical-modules | L0 透传/变换 |
| V25-12 | typical-modules | L1 分流/汇合 |
| V25-13 | typical-modules | L2 仲裁/交叉开关 |
| V25-14 | typical-modules | L2 有状态服务 + 自发 |
| V25-15 | typical-modules | L3 层次化多 bank（模块形态） |
| V25-16 | e2e-scenarios | 最小读写链 |
| V25-17 | e2e-scenarios | 多入口并发读写拓扑 |
| V25-18 | e2e-scenarios | 层次化多 bank 端到端系统 |

## 3. 共享门禁定义（各 change 引用，不重复改写）

- **冻结面（可执行检查）**：4 冻结头 `include/abi/cpptlm_emulator.h`、`include/tlm/gpu/pcie_endpoint_tlm.h`、`include/bundles/pcie_bundles_tlm.hh`、`include/tlm/gpu/pcie_display_device.hh` + `include/core/tlm_unit_codec.hh` **文件级零 diff**（`git diff --exit-code -- <paths>`）；23 ABI 零变（随 `cpptlm_emulator.h` 零 diff）；`TxnBlock` 8 字段不变（结构静态断言/头文件检查）。
- **身份 codec 零 diff**：`include/core/tlm_unit_codec.hh` **整文件零 diff**；`txn-runtime` 的只读预检辅助放基类/新头（不放 codec）。
- **`--list-types` 快照 diff**：改动前 `cpptlm_sim --list-types --json > before.json`、改动后 `> after.json`，diff 必须为空（或与 change 声明的白名单一致；典型模块参考实现按 §5 不注册进生产注册表 ⇒ 白名单为空）。
- **零回归面**：`[tlm_unit]` 全量（新模型口径）+ `[blueprint_registry]` + `[m4]` + `[legacy-path]` + `[pcie]`/`[cep]`/`[dgpu_soc_timing]`/`[simmodule]`/`[chstream]`/`[phase6]`；Debug+ASan（过滤 `~[vram_ctrl]` 已知测试侧问题）0 UAF / 0 F-3 端口泄漏。**每个 change 结束时自身范围内 `[tlm_unit]` 必须全绿（不得依赖下一 change 才能绿）**。
- **「回基线」口径**：以**测试前快照**比较（`TransactionTracker::ledger_size()` / `PacketPool::current_usage()` / `next_issued` 等），不假定全局为 0；测试间隔离并复原。
- **既有断言迁移**：因 D25-2/D25-4 口径变更必然翻红的既有断言允许在对应 change 内同步改写（`test/test_tlm_unit_packet_plane.cc` PPR-12；`test/test_tlm_unit_directional_cycle.cc` DC 用例文案/边表形态；legacy 模式声明迁移到显式正向声明），**覆盖不得减少**（以改动前测试用例数/断言数为下限快照比对）。
- **契约同步**：对应 change 的 main spec delta（Requirement 级 MODIFIED + 场景）由 builder P0/P1 落；相关 ADR `## Status Update` 清单见各 change；`docs/architecture/20-...`/`docs/architecture/README.md` 状态指针由 architect 回填；`ADR-X.25` Metadata「关联 change」回填与 §8 判据勾选由 architect/verifier 在实施 change 归档时完成。
- **失败诊断最小字段**：错误消息含 `完整实例路径 + 端口标签 + handle（若适用）+ 状态 + 本地在途表摘要`；专属错误（角色错配 / 重复 mirror / 别名冲突 / 环 witness）在实施 tasks 钉死匹配子串。
- **异常/失败原子性**：装配期抛异常/`instantiateAll` 中途失败不得残留半个实例/pair/边（按代清理）。

## 4. 裁决（planner 阶段定，供 builder 实施；引用 ADR-X.25 不得二次改写契约）

1. **canonical / legacy 声明接口**（#1 钉死）：现有 5 参构造传 `PacketDirection` = **显式 legacy 声明**；canonical 用**显式正向标记/工厂/构造通道**（不使用 `PacketDirection` 属性，且**不得**恢复无方向 4 参构造）；模式声明信息可由端口 API 查询（供 #2 建图消费）；「未声明/双标」经合法测试夹具路径（如既有 protected `MissingDirectionTag` 构造路径）构造；既有编译期护栏 `test/test_tlm_unit_directional_cycle.cc` 的无方向 4 参不可构造 `static_assert` 保持。
2. **解析器 API 与结果结构**（#1 钉死）：单一头/单一函数（`#1` tasks 给出准确签名），返回含 `{unit_path, port_label, role, kind}`；五入口逐一列出并共用：Step 5 latency、Step 6、Step 7c、声明期守卫、环检测；解析深度上限为固定常数（实现声明具体值，测试恰好 N 通过 / N+1 硬错误）；「同输入跨入口错误一致」以同一非法路径在五入口比较错误类型/消息。
3. **父 inline `connections` 引用父自身端口**：选「**主动硬错误**（端点不可解析专用消息）+ 测试」，非纯文档声明；`collectExternalPairs()` 仅未外露内部 pair。
4. **`TlmUnitPacketShell::do_reset` 冲突**：以 ADR-X.25（较新、已审查）为准 —— `TlmUnit` 基类提供默认 `do_reset` 排空 helper，`TlmUnitPacketShell` 继承基类默认（不单独自写），`txn-runtime` 同批更新 `include/core/AGENTS.md` 的旧「不补 do_reset」表述。
5. **典型模块参考实现落点**：`examples/tlm_unit_modules/`（header-only，编进测试目标，**不注册进生产 `cpptlm_sim` 注册表** ⇒ `--list-types` 增量白名单为空）。若实施改落 `include/tlm/` 并注册，须在 tasks 列出具体类型名白名单并更新快照。
6. **「变异判红」机制**：对每个要求逐字段断言的判据，测试本身按字段逐项断言（可机判）；变异验证（删映射/`is_write` 恒真 等）按标准流程：在实现处注入最小变异 → 对应用例必红 → 还原，记入实施/验收证据；无法自动化的项目明确标「人工审查项」而非混入通过判据。
7. **既有壳/测试/配置迁移清单**（#1 起逐 change 落实）：legacy 模式显式声明（5 参方向 = 显式 legacy，未声明模式按硬错误并同步迁移既有用 4 参/无声明语义的用例）；重复 mirror 标签；含点/纯数字 TlmUnit 标签；`TlmUnitPacketShell` 等既有示例的迁移须在本 change 内完成并保零回归。

## 5. 与任务层的衔接（proposal 阶段边界 + KPI 口径）

- 本轮 critic 审查对象为 **proposal 级可实施性**（范围/AC/依赖/契约同步/边界）；`design.md`/`tasks.md`/`.openspec.yaml`/`specs/` delta 由 builder P0/P1 产出后再由 `openspec validate --strict` 验证。
- 各 proposal 的「契约同步」AC 明确为「builder 补齐 delta 后，`openspec validate` 通过 + 列明 Requirement/Scenario 名 + ADR SU 清单」。
- **OpenSpec Proposed 存量 ≤3（AGENTS.md DOC HYGIENE）口径**：本批 6 份 `openspec/changes/<name>/` 为 planner 草案骨架（仅 `proposal.md`，未进入 builder 实施）；p5 为既有 active。**执行纪律：`p5` 先行实施并归档；此后本批 change 逐个进入 builder P0 → 实施 → 归档，再启动下一个（同时刻实际实施/active ≤ 1，满足 ≤3 上限）；本批骨架不新增其它 Proposed，也不在 p5 归档前启动 #1**。若需并行激活，须先经用户裁决并遵守 ≤3。
- **PPR-12 编辑权属**：`tlm-unit-packet-plane` 的 PPR-12（层/解析深度上限）由 **#1** 主责改写；PPR-14 / DC-AC7 / DC-AC12（环检测口径/边表/文案）由 **#2** 主责改写；#1 不认领 #2 的环检测断言改写、#2 不认领 PPR-12。
- **前置基线**：p5 归档后、#1 开工前跑一次基线（`./test.sh --quick` + `./build/bin/cpptlm_tests "[tlm_unit]"`），作为 §3「覆盖不得减少」快照起点。
- **ADR 未载明的新规则**：`general-resolver` AC-2 的「嵌套 inline `connections` 引用祖先/根 ⇒ 硬错误」（v1 收窄）属 planner 在 ADR D25-4 之上的明确化 ⇒ 实施 change 须在 `design.md` 落 rationale，并在 doc20/ADR-X.25 的 SU 同步清单登记。
