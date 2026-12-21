# Verification: cpptlm-tlm-unit-port-helper

- 日期: 2026-12-21
- 角色: verifier（`role.json` session 分区 = verifier；`rddf rdd-verify --dry-run` eligible（1 change）→ 按 `rdd-verifier` skill LLM Verification Protocol 执行，verdict cache `.rddf/state/verifier/.ac-verdict-cpptlm-tlm-unit-port-helper.json` 已写）
- 判定: **PASS**（AC-1 ~ AC-2 全部通过）
- 已用轮次: 1
- 实现提交: `32e2c80a`（branch `openspec/cpptlm-tlm-unit-port-helper`，基线 `7c7b7122`；实现提交 `0f156ac8` + `44cf9f08` + `32e2c80a`）

## 判据来源

1. `openspec/changes/cpptlm-tlm-unit-port-helper/proposal.md` 的 `## Acceptance`（AC-1 ~ AC-2）。
2. `.rddf/improvements/cpptlm-tlm-unit-port-helper.md`（I4 范围/迁移清单）与母提案 `.rddf/improvements/cpptlm-tlm-unit-hardening.md`（I4 / AC-4 / AC-9）。
3. delta spec `openspec/changes/cpptlm-tlm-unit-port-helper/specs/tlm-unit-assembly-surface/spec.md`（ADDED `tlm-unit-port-helper`：PORT-HELPER-01/02/03）。
4. `docs/architecture/20-tlm-unit-design-container-infrastructure.md` §3.1/§3.2 与 `docs/adr/ADR-X.25-tlm-unit-general-infrastructure.md`（D25-2）。

## 逐条判定与证据

### AC-1（I4 helper）— PASS

- 实现证据：`include/core/tlm_unit.hh:212-245` —— 三重载 `declarePacketTargetPort(label)` / `declarePacketInitiatorPort(label)`（canonical，`CanonicalTag{}`）/ `declarePacketInitiatorPort(label, PacketDirection)`（legacy）；空标签抛 `TlmUnitBoundaryError(unitName(), "Packet 端口标签不得为空")`；先 `std::make_unique` 到局部 `unique_ptr`（port name = `getName() + "." + label`，`unit_name` = `unitName()`, eq = `getEventQueue()`），再 `mirrorExisting{Upstream,Downstream}Port(label, port.get())` 后返回 `unique_ptr`（mirror 校验先于写 map ⇒ 抛错时 map 无残留、局部 `unique_ptr` 析构释放端口）；不自动 `registerLogicEdge`。
- 测试证据：`./build/bin/cpptlm_tests "[port-helper]" -r compact` → `All tests passed (72 assertions in 3 test cases)`：
  - `PORT-HELPER-01`：三重载返回非空 `unique_ptr`、`name` 为 `u.pkt_in/u.pkt_out/u.rsp_out`、map 对应相等；1 参 = `Canonical` + `direction()==nullopt`，2 参 = `Legacy` + `Response`；`logicEdges().empty()`；JSON `connections[]` 分别连接 canonical `pkt_out` 与 legacy `rsp_out` 装配成功。
  - `PORT-HELPER-02`：空标签三 overload 均 `TlmUnitBoundaryError` 且 map 无空键；重复标签抛 `std::runtime_error` 且消息含 `duplicate mirror upstream/downstream port label: <label>`，原指针保持；含点标签消息含 `port label must not contain '.': <label>` 且查不到；抛错后换新标签仍可声明；`NumericDeclUnit` 构造（declare 期）不抛、JSON 引用 `num.42` 装配失败且 stderr 含「纯数字」。
  - `PORT-HELPER-03`：`TlmUnitPacketShell` `req_in` 镜像 / `rsp_out` = Legacy + Response 且等于 `externalResponseOut()`；`PassThrough/Transform/Memory/Splitter/Merger/Crossbar/SpontaneousCounter/WriteThenRead` 端口在 map、Initiator 为 Canonical 且 `direction()` 为空、标签不变、逻辑边计数不变。
- 迁移证据：`src/core/tlm_unit_packet_shell.cc:86-87`（`req_in_ = declarePacketTargetPort("req_in")`；`rsp_out_ = declarePacketInitiatorPort("rsp_out", cpptlm::PacketDirection::Response)`）；`examples/tlm_unit_modules/tlm_unit_typical_modules.hh:64,65,119,186-188,226-228,286-289,352,406`（8 参考模块 helper，canonical 1 参）；`docs/guide/TLM_UNIT_DEVELOPER_GUIDE.md:18-27,77,92,318` 与 `docs/guide/TLM_UNIT_EXAMPLES.md:53-54` 骨架/共同写法已改 helper；grep 目标目录 `make_unique<cpptlm::TlmUnitPacketPort` 0 命中。
- 旧构造/夹具兼容证据：`git diff --name-only 7c7b7122..32e2c80a` 仅 8 文件（helper/壳/示例/guide/新单测/plan/tasks）；`test_tlm_unit_{json_assembly,directional_cycle,packet_plane,typical_modules,leaf_shell_pilot}.cc` 零改动，`MissingDirectionTag`/`BothModesTag`/`poc::` 夹具随全量编译与 `[tlm_unit]` 回归通过。
- 类型表/注册闸：`./build/bin/cpptlm_sim --list-types --json` → `count= 65`；`bash scripts/test/config_type_registration_check.sh` → `配置类型注册校验通过`（rc=0）。

### AC-2（共享门禁）— PASS

- 回归（本 verifier 在 worktree 复跑）：
  - `[tlm_unit]` → `All tests passed (2707 assertions in 266 test cases)`（C1 基线 263/2635 + 新增 3/72，失败 0）
  - `[pcie]` → 453 cases / 36777 assertions；`[dgpu_soc_timing]` → 37/12024；`[simmodule],[chstream],[phase6]` → 102/443；全绿
  - `[cep]` → 666/14414（注：worktree 检出不含被 `.gitignore` 的历史 `openspec/changes/archive/` 目录，直接跑出现 6 断言环境缺件失败；把主仓 archive 目录临时软链进 worktree 后全绿=基线，验证完已移除软链）
- Debug+ASan（本 verifier 复跑 `build-asan`）：`ASAN_OPTIONS=detect_leaks=1 ./build-asan/bin/cpptlm_tests "~[vram_ctrl]" -r compact` → `All tests passed (889098 assertions in 2852 test cases)`；`ERROR: AddressSanitizer` 0 条；`port_manager.hh` 帧 0 条；`SUMMARY: AddressSanitizer: 261066 byte(s) leaked in 1667 allocation(s)` = 基线（`.rddf/reviews/cpptlm-tlm-unit-general-infrastructure-v25-mapping.md` §4；rc=1 仅因基线泄漏汇总）。
- 冻结面：`git diff --exit-code 7c7b7122..32e2c80a -- include/abi/cpptlm_emulator.h include/tlm/gpu/pcie_endpoint_tlm.h include/bundles/pcie_bundles_tlm.hh include/tlm/gpu/pcie_display_device.hh` → rc=0（零 diff）；`git diff --exit-code 7c7b7122..32e2c80a -- include/core/txn_block.hh include/core/tlm_unit_codec.hh` → rc=0（`TxnBlock` 8 字段与 codec 身份字段/语义零 diff）。
- 类型表：`./build/bin/cpptlm_sim --list-types --json` → `count= 65`。

## 遗留清扫（verifier 复核）

- 范围 = `7c7b7122..32e2c80a` 的 8 个文件。新增行扫描 `TODO|FIXME|fprintf|printf|std::cerr|std::cout|static FILE|DISABLED|SKIP|HACK` → 0 命中（`XXX` 仅 `mkstemp` 文件名模板 `phXXXXXX`，非债务）；无 skip/注释掉的测试/未替换 mock/临时 fallback。
- `tasks.md` 3 个 task 全勾 `[x]`；plan 17 个 step 全勾 `[x]`。
- 文档闸：`openspec validate cpptlm-tlm-unit-port-helper --strict` valid；`docs_index_consistency_check.sh` ✅；`docs_sync_check.sh --strict` ✅；`markdown_link_check.sh` ✅（0 失效）。
- 说明（非缺陷）：worktree 内 `[cep]`/`markdown_link_check` 依赖主仓被 `.gitignore` 排除的历史 archive 目录，本 verifier 用临时软链完成取证后已清理，不留任何工作树改动。

## 失败项与路由建议

- 无失败项。`rddf rdd-verify` 运行状态见下；verdict cache 通过 `--validate-cache-for-archive` 完整性校验（`complete: true`）。

## 已用轮次

1 / 3（`RDDF_VERIFIER_MAX_LOOPS=3`）
