---
name: cpptlm-tlm-unit-port-helper
priority: P1
phase: phase-1
category: core-impl
type: feature
主题: 通用基础架构 (事务/错误/复位/拓扑/metrics) v1.2 治理完成
依赖:
  - ADR-X.25
  - cpptlm-tlm-unit-hardening
  - cpptlm-tlm-unit-reset
来源: "TlmUnit hardening 提案（`.rddf/improvements/cpptlm-tlm-unit-hardening.md`）C2 / I4（用户提出端口创建+mirror 合并建议）；审查链 metis 1 轮 + oracle 2 轮 + critic 2 轮 APPROVE；user 2026-12-21 裁决 D1~D8 按推荐"
生成时间: 2026-12-21
状态: "✅ **已完成并归档**（2026-12-21 归档 · AC-1~AC-2 PASS · 验收 `.rddf/reviews/cpptlm-tlm-unit-port-helper-verify.md`） · 原记录：✅ **已批准**（2026-12-21 user 裁决 D1~D8 按推荐；审查链 APPROVE；拆分规格 `.rddf/roadmap/tlm-unit-hardening-change-split.md`）"
roadmap_ref:
  project_id: 通用基础架构 (事务/错误/复位/拓扑/metrics) v1.2 治理完成
  phase: phase-1
---

# cpptlm-tlm-unit-port-helper

**主题**: 通用基础架构 (事务/错误/复位/拓扑/metrics) v1.2 治理完成

## 架构依据

- 契约真源：`docs/architecture/20-tlm-unit-design-container-infrastructure.md` §3.1/§3.2（端口角色/模式/标签；「端口声明 API 可由框架提供便捷 helper（不改变上述语义）」）；`docs/adr/ADR-X.25-tlm-unit-general-infrastructure.md` D25-2。
- 母提案：`.rddf/improvements/cpptlm-tlm-unit-hardening.md`（I4 · AC-4 · D1~D8）；拆分规格：`.rddf/roadmap/tlm-unit-hardening-change-split.md`。
- 上游：`cpptlm-tlm-unit-hardening`（审查 APPROVE）；依赖 C1 `cpptlm-tlm-unit-reset`（`clearPending`/端口排空约定；共享 `tlm_unit.hh`/端口头/壳/示例 ⇒ 串行）。

## 范围

**In Scope**（I4）：

- `TlmUnit` 新增 3 个 helper（**返回 `std::unique_ptr`**，一行创建 + mirror）：
  - `std::unique_ptr<cpptlm::TlmUnitPacketPortTarget> declarePacketTargetPort(const std::string& label);`
  - `std::unique_ptr<cpptlm::TlmUnitPacketPortInitiator> declarePacketInitiatorPort(const std::string& label);`（canonical 双向，推荐默认）
  - `std::unique_ptr<cpptlm::TlmUnitPacketPortInitiator> declarePacketInitiatorPort(const std::string& label, cpptlm::PacketDirection dir);`（legacy 单向）
- 内部：`make_unique`（port name = `getName() + "." + label`，`unit_name` 参数 = `unitName()`）→ `mirrorExisting{Upstream,Downstream}Port(label, raw)` → 返回 `unique_ptr`。**异常安全**：mirror 抛错时 `unique_ptr` 释放端口、map 未写入（无残留）；显式拒空标签（`mirrorExisting*Port` 对空标签静默跳过）。**仅构造期调用**（`on_assembled()` 内调用在装配失败重跑会撞重复标签）。
- 重载无二义：1 参 = canonical；2 参 = 显式 `PacketDirection` legacy（不设 `(label, CanonicalTag{})` 默认参数重载）。
- 迁移：`src/core/tlm_unit_packet_shell.cc:86-90`（`rsp_out_` 为 Response legacy 用 2 参）、`examples/tlm_unit_modules/tlm_unit_typical_modules.hh`（8 模块，全部 `CanonicalTag{}` 用 1 参）、两份 guide（`docs/guide/TLM_UNIT_DEVELOPER_GUIDE.md` / `TLM_UNIT_EXAMPLES.md`）最小骨架代码；测试夹具可逐步迁移（原构造保持可用，不强制）。
- 成员类型仍 `std::unique_ptr<...>` 不变（无 `.get()`/`drain_in(std::unique_ptr<...>&)` 签名改动；`poc::`/负例夹具零改动）。
- 不自动 `registerLogicEdge`；`add*Port` 禁令不受影响（命名 `declare*`）。

**Out of Scope**：

- ⛔ 不改 `TlmUnitPacketPortInitiator/Target` 构造语义（含 4 参 `= delete`、`CanonicalTag`、`PacketDirection`、protected `MissingDirectionTag`/`BothModesTag` 夹具路径）。
- ⛔ 不把 mirror 塞进端口构造函数（负例夹具/标签反解/错误时机）。
- ⛔ 不改 `PortManager` mirror 语义（标签校验/重复标签硬错误文案不变）；不改冻结面/23 ABI/`TxnBlock`/codec 身份语义；不新增生产注册类型（`--list-types` 65）。
- ⛔ 不处理 C1 的 reset 语义（已由前置 change 落地）；不处理 C3/C4 的 I5~I11。

## Why

每个 Packet 端口现在固定两句（`std::make_unique<...>` + `getPortManager().mirrorExisting{Upstream,Downstream}Port`），参考模块（8 个）、`TlmUnitPacketShell`、测试夹具约 15+ 处重复；且「声明与注册」两步都易漏/易错标签。合并为一行 `declarePacket*Port` helper 可直接减样板且不改变既有语义（`doc20 §3.2` 明文允许 helper）。

**不把 mirror 塞进端口构造函数**：破坏 `MissingDirectionTag`/`BothModesTag`/未 mirror 负例夹具；端口构造不含 `PortManager*`；`n + ".label"` 反解标签脆；错误时机迁移。

## What Changes

见上「范围」In Scope（`declarePacket{Target,Initiator}Port` + 壳/示例/guide 迁移 + 单测）。

## Capabilities

- 一行完成 Packet 端口创建 + mirror：`in_ = declarePacketTargetPort("pkt_in");` / `out_ = declarePacketInitiatorPort("pkt_out");`；成员类型/既有构造/负例夹具不变。
- 异常安全（mirror 失败无残留）；空标签显式抛；canonical/legacy 两模式显式区分。

## Impact

- **实现面**：`include/core/tlm_unit.hh`（3 个 helper；include `core/tlm_unit_packet_port.hh`，无循环依赖）· `src/core/tlm_unit_packet_shell.cc:86-90` · `examples/tlm_unit_modules/tlm_unit_typical_modules.hh`（8 模块）· `docs/guide/TLM_UNIT_{DEVELOPER_GUIDE,EXAMPLES}.md`（骨架示例）· 新单测（可放 `test/test_tlm_unit_json_assembly.cc` 或新 `test_tlm_unit_port_helper.cc`）。
- **回归面**：见拆分规格 §3（`[tlm_unit]` 250/2501 基线 + 横向门禁 + ASan/LSan ≤ 基线 + 冻结面零 diff + `--list-types` 65 + `config_type_registration_check.sh`）。
- **风险/回滚**：低；单 change 可 revert（旧构造仍可用）。

## Acceptance

- [ ] **AC-1（I4 helper，沿用 hardening AC-4）**：三重载可用、无二义、返回 `unique_ptr`；`in_ = declarePacketTargetPort("pkt_in")` 一行用法；空标签在 `declare*` 调用期抛；重复/含点标签在 `declare*` 调用期按原文案硬错误；**抛错后 PortManager map 无残留**；helper 创建的端口可被 JSON 连接；纯数字标签错误保持在 JSON 连接解析期（既有行为）；壳/示例/guide 已迁移且旧构造仍可用（`MissingDirectionTag`/`BothModesTag`/`poc::`/未迁移夹具零改动编译通过）；`--list-types --json count==65` 且 `bash scripts/test/config_type_registration_check.sh` 通过。
- [ ] **AC-2（共享门禁，沿用 hardening AC-9）**：`[tlm_unit]`（既有 250 cases / 2501 assertions 基线全绿，新增用例单独计数，失败 0）、`[pcie]`、`[cep]`、`[dgpu_soc_timing]`、`[simmodule],[chstream],[phase6]` 全绿；Debug+ASan：`ASAN_OPTIONS=detect_leaks=1 ./build-asan/bin/cpptlm_tests "~[vram_ctrl]"` 无 `ERROR: AddressSanitizer`、`port_manager.hh` 帧 0，LSan **≤** `.rddf/reviews/cpptlm-tlm-unit-general-infrastructure-v25-mapping.md` §4 基线（`261066 byte(s) leaked in 1667 allocation(s)`）；冻结面零 diff 清单：`include/abi/cpptlm_emulator.h` · `include/tlm/gpu/pcie_endpoint_tlm.h` · `include/bundles/pcie_bundles_tlm.hh` · `include/tlm/gpu/pcie_display_device.hh`（`git diff --exit-code`），`TxnBlock` 8 字段不变，`tlm_unit_codec.hh` 身份字段/语义不变；`./build/bin/cpptlm_sim --list-types --json` count==65。

## 审查记录

母提案审查链：metis 1 轮 + oracle 2 轮（最终闭合）+ critic 2 轮 APPROVE（mergeable: yes / scope_exceeded: false）；D1~D8 user 2026-12-21 按推荐裁决。详见 `.rddf/improvements/cpptlm-tlm-unit-hardening.md` §metis 结论 / §oracle 审查 / §critic 审查。
