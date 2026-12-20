# Verification: cpptlm-tlm-unit-general-resolver

- 日期: 2026-12-20
- 角色: verifier（`rddf rdd-verify --dry-run` 无 eligible change ⇒ 本地验收路径）
- 判定: **PASS**（AC-1 ~ AC-5 全部通过）
- 已用轮次: 1
- 实现范围: `dc8fc3b0` / `e72f6e04` / `df33d091`（收口）· 回归基线 `10f83fb3`

## 判据来源

1. `openspec/changes/cpptlm-tlm-unit-general-resolver/proposal.md` 的 `## Acceptance`（AC-1 ~ AC-5）。
2. change delta spec `openspec/changes/cpptlm-tlm-unit-general-resolver/specs/tlm-unit-packet-plane/spec.md`（ADDED `tlm-unit-general-resolver` + MODIFIED `tlm-unit-exposed-packet-routing` / PPR-12）。
3. `docs/adr/ADR-X.25-tlm-unit-general-infrastructure.md`（V25-2 / V25-3 / V25-7）与 `docs/architecture/20-...` §8。

## 逐条判定与证据

### AC-1（V25-2 端口/模式）— PASS

- `./build/bin/cpptlm_tests "[x25-resolver]"` → `All tests passed (49 assertions in 11 test cases)`；含 `ADR25-V25-2: canonical 显式声明双向 pair 可装配`、`未声明模式 / 双标声明装配硬错误`、`角色写反（src 为 Target / dst 为 Initiator）专属报错`、`ADR25-V25-7: 嵌套实例不存在 ⇒ 硬错误；重复 mirror 标签 ⇒ 硬错误`。
- 模式契约：`include/core/tlm_unit_packet_port.hh:39` `enum class PortDeclMode { Unset, Legacy, Canonical, Both }`，缺失方向/模式构造带 `MissingDirectionTag`（`:119-124`）；方向 4 参构造函数被 deleted（编译期护栏）。
- 回归：`ADR25-V25-9: 非 TlmUnit 旧路径零回归正控（数字索引 / 显式 exposed 别名 / wildcard）` 绿；`./build/bin/cpptlm_tests "[tlm_unit]"` → 250 cases / 2501 assertions 全绿；`TxnBlock` 8 字段结构 `include/core/txn_block.hh:49-58` 未变（`git diff 10f83fb3..HEAD -- include/core/txn_block.hh` 为空）。

### AC-2（V25-7 解析器/别名 + V25-3 同级拓扑）— PASS

- 唯一递归解析器：`src/core/module_factory.cc:879` `kMaxTlmResolveDepth = 32`，`:909-969` `tlm_resolve_rel` 递归解析；`[x25-resolver]` 测试覆盖 `ADR25-V25-7: 任意深度嵌套 TlmUnit 路径 + 递归别名解析`、`多层递归别名解析到孙层端口（实际接线）`、`别名循环/未解析别名 ⇒ 硬错误（含完整路径）`、`ADR25-V25-3: canonical pair 同 pair 反向响应回程（运行期）`、`ADR25-V25-10: dotted TlmUnit 路径 latency != 0 ⇒ 硬错误`。
- delta MODIFIED `tlm-unit-exposed-packet-routing`（PPR-12）已写入深度上限 32/深度上限文案与非 TlmUnit 单层零回归；`[x25-resolver]` + `[tlm_unit]` 全绿。
- 纯 JSON 连接 P5 shell 业务往返由 `[leaf-shell]` 中 `P5 AC-6: 试点配置可装配 + E2E 经 JSON connections[] 完成往返` 覆盖（归档收口修正后 `[leaf-shell]` 368 assertions / 14 cases 全绿）。

### AC-3（V25-7 父子边界）— PASS

- 父 inline `connections` 引用父自身：`test/test_tlm_unit_json_assembly.cc:563` `D3(b): 父 inline connections 引用父自身 ⇒ 硬错误`、`:2331` `ADR25-V25-7: 嵌套 inline connections 引用祖先/根 ⇒ 硬错误`；实现 `src/core/module_factory.cc:1368/1372` fail_hard「父 inline connections 不得引用祖先/根」。
- `collectExternalPairs` 仅未外露内部 pair：`test_tlm_unit_json_assembly.cc:183/226` 夹具 override 及 `:788` `AC-12: 钩子所建 pair 已入图 ⇒ 壳内成环被检出`；`[tlm_unit]` 250/2501 全绿。
- 本 change 不含逻辑边 helper 实现（`registerLogicEdge` 由 #2 root-cycle 引入，见该报告）。

### AC-4（零回归/冻结面）— PASS

- 本 verifier 复跑：`[tlm_unit]` 250/2501、`[pcie]` 453/36777、`[cep]` 666/14414、`[dgpu_soc_timing]` 37/12024、`[simmodule],[chstream],[phase6]` 102/443 全绿。
- 冻结面：`git diff --stat 10f83fb3..HEAD -- include/abi/cpptlm_emulator.h include/tlm/gpu/pcie_endpoint_tlm.h include/bundles/pcie_bundles_tlm.hh include/tlm/gpu/pcie_display_device.hh include/core/tlm_unit_codec.hh` 输出为空（rc=0）；`./build/bin/cpptlm_sim --list-types --json` → `count = 65`。

### AC-5（契约同步）— PASS

- delta 落位：`openspec/changes/cpptlm-tlm-unit-general-resolver/specs/tlm-unit-packet-plane/spec.md` 含 `## ADDED Requirements`（RESOLVER-01/02）与 `## MODIFIED Requirements`（`tlm-unit-exposed-packet-routing` / PPR-11/PPR-12）。
- ADR SU：`docs/adr/ADR-X.21` 2026-12-20 SU（`D7 单层限制在 TlmUnit Packet 平面解除`）、`ADR-X.22` 2026-12-20 SU、`ADR-X.24` 2026-12-20 SU、`ADR-X.25` AC 映射表都在位；`docs/architecture/20-...` 顶部关联 change 行与 AC 映射行已回填；`docs/architecture/README.md` 第 59 行已更新 6 change 状态。
- `openspec validate cpptlm-tlm-unit-general-resolver --strict` → `Change ... is valid`（rc=0）。

## 遗留清扫

- 范围内未发现 TODO / 注释掉代码 / 临时日志 / skip 测试 / 未替换 mock。
- 归档收口修正见 `cpptlm-tlm-unit-p5-leaf-shell-pilot-verify.md` 遗留段（`[leaf-shell]` 顺序耦合断言已移除，修正后全绿）。

## 失败项与路由建议

- 无 AC 失败项。
