# TlmUnit 测试用例覆盖盘点（2026-12-16 重盘）

> 性质：只读盘点（非 ADR / 非验收报告）· 基线：`main @ 7c362158`（代码提交 `428849bd`；上一版基线 `main @ 544c7d30`）
> 真源：`docs/architecture/{15,16,17}-tlm-unit-*.md` · `docs/adr/ADR-X.{18,19,20,21,22,23,24}` · `openspec/specs/tlm-unit-*`
> 口径：用例资产从**当前源码**实跑/实测；架构文档状态以对应文档当前正文为准。本轮实测命令均见 §0。

## 0. 本轮实测总览（2026-12-16）

| 命令 | 结果 |
|---|---|
| `./build/bin/cpptlm_tests "[tlm_unit]" -r compact` | **All tests passed (1481 assertions in 170 test cases)** |
| `./build/bin/cpptlm_tests "[poc_ledger]" -r compact` | **All tests passed (205 assertions in 6 test cases)** |
| `./build/bin/cpptlm_tests "[step7b]" -r compact` | **All tests passed (9 assertions in 2 test cases)** |
| `./build/bin/cpptlm_tests "[assembly-scope]" -r compact` | **All tests passed (128 assertions in 20 test cases)** |
| `./build/bin/cpptlm_tests "[module][group]" -r compact` | **All tests passed (139 assertions in 23 test cases)** |
| `./build/bin/cpptlm_tests "[virtual][channel]" -r compact` | **All tests passed (8 assertions in 3 test cases)** |
| `./build/bin/cpptlm_tests "[stats][accuracy]" -r compact` | **All tests passed (5 assertions in 3 test cases)** |
| `./build/bin/cpptlm_tests "[vram_ctrl]" -r compact` | **All tests passed (22 assertions in 5 test cases)** |
| `./build/bin/cpptlm_tests "[port_manager]" -r compact` | **All tests passed (35 assertions in 9 test cases)** |
| `./build/bin/cpptlm_tests "[new-configs]" -r compact` | **All tests passed (104 assertions in 12 test cases)** |
| `./build/bin/cpptlm_tests "[tlm_unit][json-assembly]" -r compact` | **All tests passed (177 assertions in 45 test cases)**（其中 `[b7-ambiguity]` 12 例 / 49 assertions） |
| `./build/bin/cpptlm_tests "[tlm_unit][packet-plane]" -r compact` | **All tests passed (87 assertions in 27 test cases)** |
| `./build/bin/cpptlm_tests "[tlm_unit][directional-cycle]" -r compact` | **All tests passed (65 assertions in 16 test cases)** |
| `./build/bin/cpptlm_tests "[tlm_unit][poc]" -r compact` | **All tests passed (182 assertions in 22 test cases)** |
| `./build/bin/cpptlm_tests "[tlm_unit][guard]" -r compact` | **All tests passed (221 assertions in 19 test cases)** |
| `./build/bin/cpptlm_tests "[cep][module-factory-seam]" -r compact` | **All tests passed (359 assertions in 12 test cases)** |
| `./build/bin/cpptlm_tests "[cep][null-engine]" -r compact` | **All tests passed (1261 assertions in 8 test cases)** |
| `./build/bin/cpptlm_tests "[pcie]" -r compact` | **All tests passed (36777 assertions in 453 test cases)** |
| `./build/bin/cpptlm_tests "[e2e]" -r compact` | **All tests passed (7548 assertions in 159 test cases)** |
| `./build/bin/cpptlm_tests "[dgpu_soc_timing]" -r compact` | **All tests passed (12024 assertions in 37 test cases)** |
| `./build/bin/cpptlm_tests "[cep]" -r compact` | **All tests passed (14410 assertions in 666 test cases)** |
| `bash scripts/test/tlm_unit_tsan_check.sh` | **PASS：8 线程 × 400 轮，0 条 ThreadSanitizer 报告**（`allocated=6400 failures=0`） |
| `ctest --test-dir build -N` | 共 255 项；本轮定向跑 TlmUnit 相关 33 项（22×`tlm_unit_poc_s*` + `tlm_unit_kernel` + `module_group_assembly_scope` + `module_group` + `step7b_portpair_double_bind_guard` + `virtual_channel` + `stats_accuracy` + `vram_controller_tlm` + `tlm_unit_payload_type_probe` + `poc_ledger_reconcile` + `tlm_unit_migration_ledger_check` + `module_group_deprecated_check`）= **33/33 Passed** |
| `./build/bin/cpptlm_tests` probe `/ `cpptlm_tlm_unit_payload_type_probe` | **Passed**（独立 main，非 Catch2 用例） |
| `./build/bin/cpptlm_sim --list-types \| wc -l` | **65** 行（与既有基线一致） |

> 说明：本轮未重跑全量 255 项 ctest（上一版记录 255/255）；已全量复跑与 TlmUnit 相关的核心标签与 33 项 ctest，且 `[cep]`/`[pcie]`/`[e2e]`/`[dgpu_soc_timing]` 全绿。

## 0.1 自上一版（544c7d30）以来关闭/新增的覆盖

| 变更（归档 change / 提交） | 覆盖补全 |
|---|---|
| `cpptlm-tlm-unit-d7-unfreeze-pcie-endpoint-ip`（归档 `f8acc706`） | 冻结面 5→4（移出 `pcie_endpoint_ip.hh`）；守卫路径真实存在/已跟踪 + `baseline != HEAD`；新增 `D7-AC1` / `D7-AC4①` / `D7-AC4④`（`test_tlm_unit_kernel.cc`） |
| `cpptlm-tlm-module-legacy-cleanup` A2（归档 `7c525c90` / 实现 `f76e1852`） | 删除 `include/core/tlm_module.hh` 与 `FragmentBuffer`；ADR-X.19 Accepted；ADR-X.20 **V-14 仓级② 闭环**（A-6④/A-31③ 迁至 `TransactionTracker` 全局 handle） |
| `cpptlm-tlm-unit-v6-event-determinism`（归档 `c65e5908` / 实现 `5441833a`） | 时间层 R2 排序键 `(fire_time, phase_rank, stable_id, intra_id, seq)`、重复 key / 匿名竞争 fail-loud、`~EventQueue()` 清理；新增 `V6-R2` / `V6-R3b` / `V6-AC`（同配置 + JSON `modules` 乱序 hash 相等）；ADR-X.20 **V-6 勾选** |
| `cpptlm-tlm-unit-m4-boundary-single-entry`（归档 `012ed96c` / 实现 `428849bd`） | 端口只投递 + codec 校验固定序（空包→事务类型→payload→方向→身份→payload_type→`validate_block`）+ `inboundMode()` 生产消费点；新增 `M4-T4.3/T4.4`、`M4-AC3`、`PPR-02/03` 端口只投递用例，重写 `isolated/tlm_unit_payload_type_probe.cc` 校验矩阵；**V-20 生产调用点补齐**；main spec 增 `PPR-19` |
| PPR-18 修复（`684feea6`，2026-12-15） | `module_factory.cc` 两方向子图各自报出环路径（两桶都检查后统一失败）；`DC-B9` 断言满足（另有 `DC-B9b/c/d`；16 个 directional-cycle 用例） |

## 1. 测试文件清单（当前）

| 文件 | 用例数 | 标签 | 覆盖 |
|---|---:|---|---|
| `test/test_tlm_unit_kernel.cc` | 60 | `[tlm_unit]`（子标签 `codec/packet/tracker/registry/guard/bundle` 等） | P1 契约 A-1~A-31；拆分/聚合 V-4/V-5/V-8/V-19；TxnBoundary V-11；同树 EQ V-7；D7-AC1/D7-AC4①④；V6-R2/R3/R3b/V6-AC；M4 T4.3/T4.4；X18-V12 |
| `test/test_tlm_unit_packet_plane.cc` | 27 | `[tlm_unit][packet-plane]`（含 `[m4]`/`[v3f]`） | PPR-01~15、PPR-08（latency 去重/正控）、PPR-14 嵌套层内环、`V-3f` 混合形态、AC-6b/AC-14、M4 T4.1 端口只投递（PPR-02/03）、M5-AC1 |
| `test/test_tlm_unit_json_assembly.cc` | 45 | `[tlm_unit][json-assembly]`（含 `[b7-ambiguity]` 12） | D1~D6 / B-3 / B-7（T1~T11、T15 共 12）/ V22-* / AC-14 生产壳；M4-AC3 生产壳 ingress 自动分配 handle |
| `test/test_tlm_unit_directional_cycle.cc` | 16 | `[tlm_unit][directional-cycle]` | AC1~AC13 / PPR-16~18；DC-B9/B9b/B9c/B9d（两桶分别报出 / 同桶只报一个 witness） |
| `test/test_tlm_unit_poc_topology.cc` | 22 | `[tlm_unit][poc][poc_s01..s22]` | doc17 P0~P6（形态 A/B/C、读写闭环、真实 ChStream 跳、所有权、fail-loud、看门狗、多入一出探针） |
| `test/test_tlm_unit_poc_verification.cc` | 6 | `[poc_ledger]` | V17 对账 / P-0.4 冻结路径 7 项（存在 + tracked + baseline≠HEAD）/ 零注册 / 零删除 |
| `test/test_tlm_unit_registry_tu.cc` | 0 | — | A-8 第二 TU 静态注册（无独立用例，编译期链接断言） |
| `test/isolated/tlm_unit_payload_type_probe.cc` | 独立 main | ctest `tlm_unit_payload_type_probe` | M5 + M4 codec 边界校验矩阵：未注册 payload_type、固定顺序（类型优先/payload、身份先于 payload_type、方向先于身份）、ingress 字段保留、send(nullptr)/send 失败不泄漏 |
| `test/test_port_manager_ownership.cc` | 9 | `[port_manager]` | C1 所有权 / 视图同长同序 / mirror 非拥有 / 泄漏与 teardown（PM-AC2..AC16） |
| `test/test_module_group_assembly_scope.cc` | 20 | `[module][group][assembly-scope]` | ADR-X.24 D1~D5/V24-*：域隔离、失败恢复、`V24-3c..g`、`V24-8b/8c`、`V24-11-*`（失败回滚/装配期可见性） |
| `test/test_module_group.cc` | 3 | `[module][group]` | ModuleGroup 基础语义 + unregister 不 delete |
| `test/test_virtual_channel.cc` | 3 | `[virtual][channel]` | VC 语义 + F-17 析构释放残留 `Packet*` |
| `test/test_stats_accuracy.cc` | 3 | `[stats][accuracy]` | F-18 `make_unique` 修复 + 统计精度 |
| `test/test_vram_controller_tlm.cc` | 5 | `[vram_ctrl]` | F-20 backing 越界修复（64KB+8）+ timing 模式语义 |
| `test/test_load_new_configs.cc` | 12 | `[e2e][config][new-configs]`（含 `[step7b]` 2 例） | 7 份新配置加载 / B-9 + Step 7b src/dst 双绑守卫 + 正控 |

## 2. 架构内容覆盖对照（当前）

| 架构内容 | 状态 | 证据（用例/命令） |
|---|---|---|
| doc15 §3.1 TlmUnit/tick/on_tick/嵌套深度 | ✅ 覆盖 | A-1 / A-18①② / P-5.2 / P-5.9 |
| doc15 §3.2 两种叶子 + 形态 B/C | ✅ 覆盖 | A-2 / P-6.1 / P-1.0 / P-6.3 |
| doc15 §3.3 可复用子拓扑单位 | ❌ 未实施 | 属 doc16 D3/D5（蓝图基座/类型级注册表），无实现无测试 |
| doc15 §4.1 TransactionTracker（身份/水位/三态/单写者/mutex/DSO） | ✅ 覆盖 | A-20/A-24/A-25/A-27/A-28/A-31；TSAN 0 报告 |
| doc15 §4.2 TxnBlock 8 字段 / 唯一投影 / Cache* 映射 | ✅ 覆盖 | A-6/A-21/A-23/A-29、P-1.5、AC-14 往返 |
| doc15 §4.3 关联不变式 I1~I5 / codec 七步 / 转发 / 方向 | ✅ 覆盖 | A-3/A-4/A-19/A-30、P-0.x、P-4.3、P-5.4/5.4b、X.18 V-4、V-12；M4 校验固定序（probe + M4-T4.3/T4.4） |
| doc15 §4.4 拆分/聚合（V-4/V-5/V-8/V-19） | ✅ 覆盖 | `TransactionTracker::split_transaction` / `complete_child` / `assert_no_outstanding` / `ledger_size`；用例 V-4/V-5/V-8/V-19（乱序聚合、错误/超时 fail-loud、嵌套传播、10k 有界） |
| doc15 §4.5 分片/TxnBoundary（V-11） | ✅ 覆盖 | `include/core/txn_boundary.hh` 机械拆分/重组 + 禁域状态守卫；用例 V-11 |
| doc15 §4.6 逐项处置表（V-14 唯一真源） | ✅ 覆盖（本轮闭环） | A-6②③④ / A-22 / A-29 / A-31③；`TLMModule` / `FragmentBuffer` 已删（A2）；ADR-X.19 Accepted、X.20 V-14 勾选 |
| doc15 §5 载荷层（extension/clone/长度/payload_type/边界） | ✅ 覆盖 | A-9/10/11、P-2.2、PPR-09/10、M5 系列 + 独立 probe；M4 T4.3 类型优先 + T4.4 ingress 正反例；PPR-19（未注册 payload_type） |
| doc15 §6 时间层 R0~R4（V-6/V-7） | ✅ 主体覆盖（R4 backlog） | R2：V6-R2（排序键/插入序无关/相位/重复 key/匿名竞争）；R3：V6-R3 / V6-R3b（run 释放 + 析构清理）；同树 EQ：V-7；同配置 hash/JSON 乱序：V6-AC。R4（`delay=0` delivery 推下一拍）无生产调度点，登记 backlog |
| doc16 D1 蓝图 schema / 闸（V16-4/6/7） | 🟡 部分 | V16-4：仅查 `modules` 键存在（1/3）；V16-6：多实例仅证可建；V16-7 `port_count` 未实施（D4） |
| doc16 D2 Packet 平面硬化 | ✅ 覆盖 | PPR-01~15、PPR-19、M5、P-3.x、P-4.x、V-3f、M4 端口只投递 + codec 单一入口 |
| doc16 D3~D6 容器迁移/实例端口数/类型蓝图注册表/叶子壳化+Legacy 清退 | ❌ 未实施 | D3~D6 仍为设计目标；仅 `configs/tlm_unit_packet_shell.json` 示例壳 |
| doc17 PoC P0~P6 | ✅ 覆盖（P-3 ASan 交 CI） | `poc_s01~s22` 22 例 + `[poc_ledger]` 6 例；P-3.1/3.2/3.4 按 2026-12-05 裁决交 CI |
| doc17 Verification V17-* | 🟡 部分（17 勾 / 4 未勾） | 未勾：V17-4（真 serialize 子句部分实现）、V17-14（文档措辞）、V17-17（`file:line` 复核纪律）、V17-21（强度档标注） |
| ADR-X.18 转发/方向 D2/D3/D3b/D4 | ✅ 覆盖 | P-0.x / P-4.3 / P-5.4 / P-5.4b、V-4/V-12；M4 SU 同步 D2 顺序句 |
| ADR-X.19 Legacy 清退（TLMModule/FragmentBuffer） | ✅ 本轮闭环 | A2 实施：`include/core/tlm_module.hh` 不存在 + 仓内无 `FragmentBuffer`/`g_sub_tid`；A-6④/A-31③ 迁至全局 handle；ADR-X.19 Accepted |
| ADR-X.20 V-1~V-26 | ✅ 除 V-9 checkbox 未回填 | A-1~A-31 系列覆盖；V-6/V-14/V-20 本轮已勾；V-22 TSAN；V-7 同树 EQ；V-10 d7；**V-9 仍 `[ ]`**（本轮运行级：`[cep]`/`[pcie]`/`[dgpu_soc_timing]`/`[e2e]` 全绿 + `--list-types` 65 行） |
| ADR-X.21 外部 Packet 平面契约 | ✅ 判据覆盖 | `[packet-plane]` 27 例 + V-3f/V-3g；PPR-18 修复 `DC-B9/B9b/c/d`（ADR 状态仍 Proposed） |
| ADR-X.22 装配面 D1~D6/B-3/B-7/V22-* | ✅ 覆盖 | `json-assembly` 45 例（含 B7 12）+ `M4-AC3`；V22-10/21/2 于 2026-12-14 收口 |
| ADR-X.23 端口所有权/生命周期 | ✅ 覆盖 | `[port_manager]` 9 例（35 assertions）+ `port_manager_teardown_check` |
| ADR-X.24 装配域隔离/失败回滚 | ✅ 覆盖（含残留登记） | `[assembly-scope]` 20 例 + `[module][group]` 3 例；含 `V24-11-*` 失败回滚与装配期可见性；残留见 §3 |
| Step 7b ChStream 二次绑定守卫 | ✅ 覆盖 | `[step7b]` 2 例（src/dst）+ `[new-configs]` B-9 正负控；`module_factory.cc` isBound 守卫 |
| F-14 EventQueue/TickEvent 泄漏（R3） | ✅ 修复 | `EventQueue::run` / `~EventQueue` 释放；`V6-R3` / `V6-R3b` |
| F-17 VC 队列残留 `Packet*` | ✅ 修复 | `virtual_channel.hh` 析构释放；`[virtual][channel]` 3 例 |
| F-18 测试侧裸 new PortPair | ✅ 修复 | `test_stats_accuracy.cc` 改 `make_unique`；ctest `stats_accuracy` |
| F-20 vram 测试 heap-buffer-overflow | ✅ 修复 | `test_vram_controller_tlm.cc` backing 边界修正；ctest `vram_controller_tlm` 5 例 |
| 多入向汇聚 / 单元自发事务 / 跨层环检测 / on_assembled 代码级转发 | ⚪ 显式范围外 | ADR-X.18 B-5 / ADR-X.22 D7；P-6.2a/b 探针与登记；不得判为已支持 |
| P5/P6 生产拓扑迁移 | ❌ 未实施 | 仅示例壳配置；无 dGPU/CEP 生产配置迁移 |

## 3. 遗留（当前未闭合 / 需裁决）

1. **doc16 D3~D6 未实施**：蓝图基座/契约闸（V16-4 部分）、实例级端口数（V16-7）、类型级蓝图注册表（V16-6 部分）、叶子壳化/容器迁移。需按 doc16 §5 独立 change 立项；doc15 §3.3「可复用子拓扑单位」同此。
2. **P5/P6 生产迁移未实施**：业务叶子壳化 / 容器迁移 / 蓝图化仅示例拓扑；无生产配置迁移与旧路径下线。
3. **ADR-X.20 V-9 checkbox 仍为 `[ ]`**：运行级回归本轮实跑全绿（`[cep]` 666/14410、`[pcie]` 453/36777、`[dgpu_soc_timing]` 37/12024、`[e2e]` 159/7548、`--list-types` 65 行），但 ADR 判据尚未回填勾选（治理回填项）。
4. **时间层 R4**：`tick()` 内 `delay=0` delivery 推下一拍当前无生产调度点（V6 change 明确列为 backlog）；相位循环 `DELIVER→TICK→COMMIT` 仍为长期备选。
5. **doc15 §8 开放项**：`Packet::stream_id` 语义真空（当前无生产写入者）；开放项「相位循环」等。
6. **doc17 V17 未勾 4 条 + 行内义务**：V17-4 / V17-14 / V17-17 / V17-21；V17-19（§6 收敛为指针）登记待裁定。另 `P-6.2a` 探针注释自称「恒绿」与代码子串断言不一致（doc17 §6 已登记为既有缺陷）。
7. **ADR-X.24 残留（SU 已登记）**：V24-8⑤ 的 `DGpuBoard` 多卡并存仍用 `DGpuSoc` 公开类代理；V24-1/V24-2a/V24-4 的「旧实现必红」仅论证级；V24-5 ASan 未实跑；D5「无工厂可路由 WARN」与 D2 清理点 3「只清本 owner 组定义」无判据覆盖（已接受未验证）。
8. **PPR-18 治理回填缺口**：实现与 `DC-B9` 已满足两桶分别报出，但 `ADR-X.21` 状态仍 `Proposed`、`ADR-X.22` 2026-12-11 SU 仍记 PPR-18 pending（未见后续 SU 回填）；属文档/治理状态同步，不改变测试覆盖事实。

## 4. 本轮关键文件（测试侧）

- 本轮新增/修改用例：`test/test_tlm_unit_kernel.cc`（V6-R2/R3/R3b/V6-AC、M4-T4.3/T4.4、V-4/V-5/V-8/V-19/V-11/V-7/D7-AC*）、`test/test_tlm_unit_packet_plane.cc`（PPR-02/03 M4 端口只投递）、`test/test_tlm_unit_json_assembly.cc`（M4-AC3）、`test/isolated/tlm_unit_payload_type_probe.cc`（M4 codec 矩阵）。
- 相关实现/文档：`include/core/event_queue.hh`（R2 排序键/重复 key/析构）、`include/core/tlm_unit_codec.hh`（固定序/校验单一入口）、`include/core/tlm_unit_packet_port.hh`（只投递 + V-20）、`include/core/txn_boundary.hh`、`include/framework/transaction_tracker.hh`、`src/core/module_factory.cc`（PPR-18 两桶、Step7b、V-7 同树 EQ）、`include/core/tlm_unit_packet_shell.cc`（inboundMode）、`include/poc/poc_unit.hh`；已删 `include/core/tlm_module.hh`、`FragmentBuffer`。
- 归档 change（2026-12-16）：`cpptlm-tlm-unit-m4-boundary-single-entry` / `cpptlm-tlm-unit-v6-event-determinism` / `cpptlm-tlm-unit-d7-unfreeze-pcie-endpoint-ip` / `cpptlm-tlm-module-legacy-cleanup`。
