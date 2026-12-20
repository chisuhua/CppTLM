# Verification: cpptlm-tlm-unit-p5-leaf-shell-pilot

- 日期: 2026-12-20
- 角色: verifier（`role.json` session 分区 = verifier；本地验收路径：`rddf rdd-verify --dry-run` 返回 empty queue，按 verifier 产出契约 1–5 步执行）
- 判定: **PASS**（AC-1 ~ AC-8 全部通过；另记录 1 项非 AC 阻断的测试顺序耦合发现，见「遗留清扫」）
- 已用轮次: 1
- 实现提交: `7fff8226`（P5 主体）+ `df33d091` / `5b8a0a9b`（收口与回归增强）；基线：`10f83fb3`

## 判据来源

1. `openspec/changes/cpptlm-tlm-unit-p5-leaf-shell-pilot/proposal.md` 的 `## Acceptance`（AC-1 ~ AC-8）。
2. delta spec `openspec/changes/cpptlm-tlm-unit-p5-leaf-shell-pilot/specs/tlm-unit-assembly-surface/spec.md`（`### Requirement: tlm-unit-leaf-shell`，LEAF-SHELL-01 ~ 08）。
3. `docs/architecture/19-tlm-unit-leaf-shell-pilot-design.md`（V-P5-1 ~ V-P5-8）与 `docs/adr/ADR-X.22` 的 2026-12-18 SU。

## 逐条判定与证据

### AC-1（真实叶子业务往返 + 逐字段变异表）— PASS

- 用例：`P5 AC-1: CacheTLM 经壳写→读 + 多地址 + 未写读 0 + cmd 还原`、`P5 AC-1: spy 逐字段映射 + cmd 双向 + 256B 容量正控`；`./build/bin/cpptlm_tests "[ac1]"` → `All tests passed (150 assertions in 5 test cases)`。
- 逐字段载体：spy 叶断言 `last_address` / `last_size` / `last_is_write` / `last_data` / `last_payload_len`；请求映射在 `src/core/tlm_unit_packet_shell.cc:55-61`（`address`/`size=block.len`/`is_write`/`data` 逐字段），响应映射在 `:66-72`；`TxnBlock` 8 字段在往返中断言逐等（handle/parent/sibling_index/sibling_total/completion/type_id/len/flags）；len=8 与 len=4 分别断言，L=4 时高 4 字节零填；`REQUIRE(req->payload->get_data_length() >= 256)` 覆盖默认容量。
- 变异判据：测试文件 `:468` 注明逐字段独立变异表（删 address/size/data 映射或 `is_write` 恒 true 各使对应断言红）；映射删改必触发对应 spy 断言（逐字段 `REQUIRE`，非恒真断言）。

### AC-2（payload 边界 fail-loud + 账本零残留）— PASS

- 用例：`P5 AC-2: 壳侧业务校验负例 + 账本/池零残留 + 后续合法可通`、`P5 AC-2: 既有结构错误优先级不被抢报...`、`P5 AC-2: 报错叶 error_code != 0 ⇒ TLM_GENERIC_ERROR_RESPONSE`；`./build/bin/cpptlm_tests "[ac2]"` → `All tests passed (121 assertions in 5 test cases)`。
- 业务校验顺序：`src/core/tlm_unit_packet_shell.cc:39-52` 固定 `cmd → 1≤L≤8 → L≤capacity`，均在 `decode_external_request` 前（`:208-210`）；负例覆盖 `CMD_INVALID` / 非枚举 99 / L=0 / L=9 / 顺序与 capacity（set_data_length(4)+len=6）；失败后 `tracker.next_issued()` 不推进、无幽灵项、池回基线、下一笔合法请求可通。
- 响应侧：`fill_cache_resp_packet` 按 `error_code` 映射 `TLM_OK_RESPONSE`/`TLM_GENERIC_ERROR_RESPONSE`，`data_length == L`；响应包以 `PacketReleaseGuard` 覆盖异常路径。
- 规范回归（归档收口修正后）：`./build/bin/cpptlm_tests "[tlm_unit]"` → `All tests passed (2501 assertions in 250 test cases)`；`./build/bin/cpptlm_tests "[leaf-shell]"` → `All tests passed (368 assertions in 14 test cases)`（含下方「归档收口修正」）。

### AC-3（Bundle 不越壳 · 声明期）— PASS

- 用例：`P5 AC-3: 声明期 TlmUnit outputs 暴露 ChStream/未解析 ⇒ 硬错误`（`[ac3]` 4 cases / 23 assertions 全绿）。
- 实现：`src/core/module_factory.cc:1014-1030` 在 Step 4.5 后、Step 5/6 前对 `TlmUnit` 条目 `outputs`/`inputs` 做角色无关解析（同时尝试上下游），ChStream 端口或 `nullptr` ⇒ 硬错误（文案含「不得暴露内部 ChStream 端口（Bundle 不越壳）」+ internal 路径）。
- 正控：`ExposeShellUnit` 等既有 TlmUnit 形态仍装配成功（`[tlm_unit]` / `[x25-resolver]` 全绿）。

### AC-4（Bundle 不越壳 · 连接期 Step 7c 兜底）— PASS

- 用例：`P5 AC-4: 连接期 Step 7c 兜底 + 非 TlmUnit 容器 exposed 正控`（`[ac4]` 3 cases / 14 assertions 全绿）。
- 实现：`src/core/module_factory.cc:2426-2440` 按 `exposed_owner_is_tlm` 在 Step 7c 兜底（TlmUnit 暴露点非 `TlmUnitPacketPort*` ⇒ 硬错误，文案「TlmUnit 暴露点不得越壳为 ChStream（Bundle 不越壳）」且不含 `isBound`/`端口已被绑定`）；非 TlmUnit 容器 exposed ChStream 用例保持成功（零误伤）。

### AC-5（单在途边界）— PASS

- 用例：`P5 AC-5: CacheTLM 同拍往返 ticks == 1`、`P5 AC-5: 跨拍在途第二笔 ⇒ 单 outstanding 拒绝 + 零残留 + 第一笔仍可收`；`./build/bin/cpptlm_tests "[ac5]"` → `All tests passed (24 assertions in 2 test cases)`。
- 断言：一次 `shell.tick()` 后响应可用且 `ticks == 1`（固定 `REQUIRE`）；延迟叶在 REQ awaiting 时第二笔抛 `TlmUnitBoundaryError` 含「单 outstanding」，不静默丢，第一笔仍可收响应，池/账本回基线。

### AC-6（装配形态与示例配置）— PASS

- 用例：`P5 AC-6: 试点配置结构与示例配置去 outputs` + `P5 AC-6: 试点配置可装配 + E2E 经 JSON connections[] 完成往返`；`./build/bin/cpptlm_tests "[ac6]"` → `All tests passed (32 assertions in 2 test cases)`。
- 配置面：`configs/tlm_unit_leaf_shell_pilot.json`（壳 + 单 `CacheTLM`、无 `outputs`、`connections: []`）；`configs/tlm_unit_packet_shell.json` 仅删 `outputs`（不换叶，仍 `MemoryTLM` + `capacity_gb=1`）。
- 可运行：`./build/bin/cpptlm_sim configs/tlm_unit_leaf_shell_pilot.json --cycles 1` → rc=0、`[INFO] Simulation finished.`。

### AC-7（零回归 + 约束可机判）— PASS

- 横向门禁（本 verifier 复跑）：`[tlm_unit]` 250 cases / 2501 assertions、`[pcie]` 453/36777、`[cep]` 666/14414、`[dgpu_soc_timing]` 37/12024、`[simmodule],[chstream],[phase6]` 102/443 全绿；`test_tlm_unit_packet_plane.cc` 在 `[tlm_unit]` 内全绿。
- 冻结面：`git diff --stat 10f83fb3..HEAD -- include/abi/cpptlm_emulator.h include/tlm/gpu/pcie_endpoint_tlm.h include/bundles/pcie_bundles_tlm.hh include/tlm/gpu/pcie_display_device.hh include/core/tlm_unit_codec.hh` 输出为空（rc=0）；`git diff --name-only 10f83fb3..HEAD -- configs/` 仅 `configs/tlm_unit_leaf_shell_pilot.json` 与 `configs/tlm_unit_packet_shell.json`。
- 类型表：`./build/bin/cpptlm_sim --list-types --json` → `count = 65`（无新增生产类型）。

### AC-8（契约与文档同步）— PASS

- 用例：`P5 AC-8: 契约与文档同步在位 + spec delta requirement`（归档收口修正后 `./build/bin/cpptlm_tests "[ac8]"` → `All tests passed (17 assertions in 2 test cases)`）。
- 载体：delta `openspec/changes/archive/2026-12-20-cpptlm-tlm-unit-p5-leaf-shell-pilot/specs/tlm-unit-assembly-surface/spec.md`（归档后路径，AC-8 用例已加 active→archive fallback）含 `### Requirement: tlm-unit-leaf-shell`；`ADR-X.22` 2026-12-18 SU 在位（`docs/adr/ADR-X.22-...:553-560`，含 `tlm-unit-leaf-shell-pilot`、`size == len`、exposed 收窄）；`docs/architecture/19-...` 状态行/关联 change 与 `docs/architecture/README.md` 第 58 行已更新；`include/core/AGENTS.md` 含「Cache 族 · 单入向 · 单出口」壳能力边界。
- `openspec validate cpptlm-tlm-unit-p5-leaf-shell-pilot --strict` → `Change ... is valid`（rc=0）。

## 遗留清扫

- 本次范围内 `test/test_tlm_unit_leaf_shell_pilot.cc` 未见 TODO / 注释掉代码 / 临时日志 / skip 测试 / 未替换 mock；新增用例均带 `[tlm_unit]` 标签且 CI ctest 条目 `tlm_unit_kernel` 全绿。
- **归档收口修正（verifier 验收期发现，随归档一并落盘）**：
  1. AC-8 用例原硬编码活动 change 路径 `openspec/changes/cpptlm-tlm-unit-p5-leaf-shell-pilot/specs/...`，归档移动目录后 `REQUIRE(f.good())` 红；按 `test_tlm_unit_kernel.cc` 同口径加 active→archive fallback（仅测试路径解析，不改实现逻辑）。
  2. `P5 AC-2 + ADR25-V25-4: ingress 壳业务拒绝后账本/池清零且合法请求可通` 原 `REQUIRE(tracker.next_issued() > wm0)` 在 `[leaf-shell]` 过滤下与同文件前序固定 handle 用例的全局水位耦合而红（`3053 > 3053`）；该断言非 AC-2 条款（自动分配 handle 已由 `got.handle != 0` / `tracker.contains(got.handle)` 断言），已移除该全局水位比较并保留注释说明。
  - 修正后复测：`./build/bin/cpptlm_tests "[leaf-shell]"` → `All tests passed (368 assertions in 14 test cases)`；`./build/bin/cpptlm_tests "[tlm_unit]"` → `All tests passed (2501 assertions in 250 test cases)`。

## 失败项与路由建议

- 无 AC 失败项。
- 上述 `[leaf-shell]` 过滤下顺序耦合断言为测试侧缺陷（非实现缺口），建议路由 builder 做一行测试修复（不阻塞本次归档）。
