# Verification: cpptlm-tlm-unit-e2e-scenarios

- 日期: 2026-12-20
- 角色: verifier（`rddf rdd-verify --dry-run` 无 eligible change ⇒ 本地验收路径）
- 判定: **PASS**（AC-1 ~ AC-5 全部通过）
- 已用轮次: 1
- 实现范围: `1d803a4c` + 6-change 收口提交（`e72f6e04` / `df33d091` / `5b8a0a9b`）；回归基线 `10f83fb3`

## 判据来源

1. `openspec/changes/cpptlm-tlm-unit-e2e-scenarios/proposal.md` 的 `## Acceptance`（AC-1 ~ AC-5）。
2. change delta spec `openspec/changes/cpptlm-tlm-unit-e2e-scenarios/specs/tlm-unit-packet-plane/spec.md`（ADDED `tlm-unit-e2e-scenarios` / E2E-SCENARIOS-01/02）。
3. `docs/adr/ADR-X.25`（V25-9/V25-10/V25-16~18）与 `.rddf/reviews/cpptlm-tlm-unit-general-infrastructure-v25-mapping.md`。

## 逐条判定与证据

### AC-1（V25-16 最小读写链）— PASS

- `./build/bin/cpptlm_tests "[x25-typical]"` → `All tests passed (219 assertions in 14 test cases)`。
- 用例：`ADR25-V25-11/16: L0 透传/变换 + 端到端最小读写链（发生→透传→内存接收）`、`ADR25-V25-16: 同 tick 调用栈立即回响应（重入投递）`、`ADR25-V25-11: PassThrough 透传 / Transform address += 0x10 逐字段`、`ADR25-V25-11: MemoryUnit 写存/读回逐字节 + 未写地址返回零`；逐字段断言 + handle 配对 + 池/账本快照回基线；变异 M1~M6 见映射文档 §2。

### AC-2（V25-17 多入口并发读写拓扑）— PASS

- 用例：`ADR25-V25-17: 多入口并发读写 + 延迟响应乱序（crossbar 按 handle 回正确来源）`、`ADR25-V25-13/17: L2 仲裁/交叉开关 + 多入口并发读写拓扑`、`ADR25-V25-13: Crossbar 按 address 路由 + 按 handle 回正确上游`；并发两入口 + 延迟乱序（mem0 delay=3 / mem1 delay=0）逐 handle 数据配对、互不串扰、账本/池回基线、有界 tick watchdog；`[x25-txn]` 中 `P5 AC-2 + ADR25-V25-4` 的冲突/清理语义在 `[x25-txn]` 8 cases / 76 assertions 全绿（该组合用例在 `[leaf-shell]` 过滤下的顺序耦合断言见 p5 报告遗留，不属本 AC 条款）。
- `ADR25-V25-14: L2 有状态服务（tick 驱动自发事务 + 响应收口）` 覆盖自发与入向并存。

### AC-3（V25-18 层次化多 bank 端到端）— PASS

- 用例：`ADR25-V25-15/18: L3 层次化多 bank（含嵌套 pass-through+memory）端到端`、`ADR25-V25-18: 层次化多 bank（蓝图 bank + 同类 inline bank + 递归别名 + 独立 do_reset）`；蓝图/多实例均覆盖、递归别名、独立 reset；Bundle 不越壳由 `[leaf-shell]` AC-3/4 与 `[x25-resolver]` 守卫负例覆盖；跨层环/别名负例硬错误（`[x25-root-cycle]` / `[x25-resolver]`）。

### AC-4（V25-9 全量回归/ASan/冻结面）— PASS

- 横向门禁（本 verifier 复跑）：`[tlm_unit]` 250 cases / 2501 assertions、`[pcie]` 453/36777、`[cep]` 666/14414、`[dgpu_soc_timing]` 37/12024、`[simmodule],[chstream],[phase6]` 102/443 全绿。
- Debug+ASan（`build-asan` = Debug + `-DUSE_ASAN=ON`）：`ASAN_OPTIONS=detect_leaks=1 ./build-asan/bin/cpptlm_tests "~[vram_ctrl]"` → `All tests passed (888894 assertions in 2836 test cases)`；`ERROR: AddressSanitizer` = 0；`port_manager.hh` 帧 = 0；LSan 汇总 `261066 byte(s) leaked in 1667 allocation(s)` 属既有基线（`PacketPool::acquire` / 旧测试 `replace_txn_block` 等，非本批 change 引入；见映射文档 §4）。
- 类型表 / 冻结面：`./build/bin/cpptlm_sim --list-types --json` → `count = 65`；`git diff --stat 10f83fb3..HEAD -- include/abi/cpptlm_emulator.h include/tlm/gpu/pcie_endpoint_tlm.h include/bundles/pcie_bundles_tlm.hh include/tlm/gpu/pcie_display_device.hh include/core/tlm_unit_codec.hh` 为空；`TxnBlock` 8 字段未变（`include/core/txn_block.hh` 无 diff）。
- 旧壳示例：`./build/bin/cpptlm_sim configs/tlm_unit_packet_shell.json --cycles 1` → rc=0、`[INFO] Simulation finished.`；试点配置 `configs/tlm_unit_leaf_shell_pilot.json --cycles 1` → rc=0。

### AC-5（V25-10 + 路由纪律）— PASS

- `ADR25-V25-10: TlmUnit::tick() 子模块按名称稳定顺序` 与 `ADR25-V25-10: dotted TlmUnit 路径 latency != 0 ⇒ 硬错误` 通过（`[x25-txn]` 8/76、`[x25-resolver]` 11/49）；`include/core/tlm_unit.hh` 无 retry-queue/timing API；有界 tick watchdog 在典型模块/端到端用例中断言。
- 路由纪律：e2e change 自身 `1d803a4c` 仅新增 `examples/tlm_unit_modules/` 与 `test/test_tlm_unit_typical_modules.cc`；批内后续收口修复（`e72f6e04` / `df33d091` / `5b8a0a9b`）均伴随 `[tlm_unit]` 与横向门禁回归，未改冻结面/23 ABI/codec。

## 遗留清扫

- 范围内无 TODO / 注释掉代码 / 临时日志 / skip 测试 / 未替换 mock。
- 既有基线备注：LSan 261066 B / 1667 allocs 为既有泄漏（映射文档 §4 已登记）；非本 change 引入。
- 归档收口修正（同 p5 报告遗留）：`[leaf-shell]` 下组合用例 `P5 AC-2 + ADR25-V25-4` 的全局水位顺序耦合断言已移除，修正后 `[leaf-shell]` 368/14、`[tlm_unit]` 2501/250 全绿。

## 失败项与路由建议

- 无 AC 失败项。
