# Verification: cpptlm-tlm-unit-root-cycle-detection

- 日期: 2026-12-20
- 角色: verifier（`rddf rdd-verify --dry-run` 无 eligible change ⇒ 本地验收路径）
- 判定: **PASS**（AC-1 ~ AC-5 全部通过）
- 已用轮次: 1
- 实现范围: `c6e1be4e` / `e72f6e04` / `df33d091` / `5b8a0a9b`；回归基线 `10f83fb3`

## 判据来源

1. `openspec/changes/cpptlm-tlm-unit-root-cycle-detection/proposal.md` 的 `## Acceptance`（AC-1 ~ AC-5）。
2. change delta spec `openspec/changes/cpptlm-tlm-unit-root-cycle-detection/specs/tlm-unit-packet-plane/spec.md`（ADDED `tlm-unit-root-cycle-detection` + MODIFIED `tlm-unit-assembly-cycle-detection` / PPR-13/14/16/17/18）。
3. `docs/adr/ADR-X.25`（V25-7）与 `docs/adr/ADR-X.24` 2026-12-20 SU。

## 逐条判定与证据

### AC-1（V25-7 判环图）— PASS

- `./build/bin/cpptlm_tests "[x25-root-cycle]"` → `All tests passed (24 assertions in 5 test cases)`；用例：`ADR25-V25-7: 跨层环（根级全树检测）⇒ 硬错误`、`已登记逻辑转发边跨层闭合成环 ⇒ 硬错误；合法多跳转发链通过`、`同一 factory 失败后重装配无残留边假阳性`、`仅 ChStream pair 不入 TlmUnit 环图（ChStream 双向互连不误报）`、`二次装配后 AssemblyContext 边属主快照无残留（按代归属）`。
- 端口粒度顶点与两桶判环：delta `tlm-unit-assembly-cycle-detection` 明确 `(unit_path, port_label)` + canonical 双边/legacy 单边 + 两桶各至多一 witness；`[directional-cycle]` 16 cases / 65 assertions 全绿（`DC-AC1`、`DC-B9` 两方向子图、`DC-AC5` 纯函数同输入同输出）。
- 仅 ChStream pair 排除与 hook pair 纳入：`[x25-root-cycle]` 的 ChStream 用例 + `test_tlm_unit_json_assembly.cc:788` `AC-12`（`collectExternalPairs` 采纳）绿。

### AC-2（V25-7 环正负例）— PASS

- 跨层环 / 逻辑边跨层环 / 真自环 / 合法双向 pair / 合法多跳转发链：`[x25-root-cycle]` 5 用例全绿；`[x25-resolver]` 合法路径/别名与负例 11 用例全绿；`[tlm_unit]` 250 cases / 2501 assertions 全绿（覆盖 `ADR25-V25-7: 嵌套 inline connections 引用祖先/根 ⇒ 硬错误` 等）。

### AC-3（AssemblyContext 汇总/代际）— PASS

- 具体夹具：`ADR25-V25-7: 同一 factory 失败后重装配无残留边假阳性`、`ADR25-V25-7: 二次装配后 AssemblyContext 边属主快照无残留（按代归属）`（断言 `edges.size()` 等快照）通过；实现 `include/core/tlm_unit.hh` 的 `AssemblyContext` 代际登记与 `src/core/module_factory.cc` 入口/失败按代撤销；根判定按 `assembly_context()` 注入归属（`ADR-X.24` 2026-12-20 SU 已对齐）。

### AC-4（逻辑边 helper / detect_cycle / 零回归）— PASS

- `include/core/tlm_unit.hh:80` `registerLogicEdge(SimplePort* in_port, SimplePort* out_port)`；`ADR25-V25-7: 已登记逻辑转发边跨层闭合成环 ⇒ 硬错误；合法多跳转发链通过` 通过。
- `ModuleFactory::detect_cycle` 公开形态：`include/core/module_factory.hh:120` `static std::optional<std::vector<int>> detect_cycle(const std::vector<CycleEdge>& edges)`；`test/test_tlm_unit_directional_cycle.cc:275 DC-AC5`（同输入两次一致且 `const` 入参不改）与 `:288 DC-AC12` 覆盖矩阵通过（`[directional-cycle]` 65/16 全绿）。
- 未登记逻辑转发边属契约违约：映射文档 `.rddf/reviews/cpptlm-tlm-unit-general-infrastructure-v25-mapping.md` §2 显式登记为「人工审查项」，正向测试覆盖已登记路径；非 TlmUnit 旧路径零回归由 `[tlm_unit]` 250/2501 与 `[pcie]`/`[cep]` 等门禁验证。

### AC-5（契约同步）— PASS

- delta 落位：`openspec/changes/cpptlm-tlm-unit-root-cycle-detection/specs/tlm-unit-packet-plane/spec.md` 含 ADDED `tlm-unit-root-cycle-detection`（ROOT-CYCLE-01/02）与 MODIFIED `tlm-unit-assembly-cycle-detection`（PPR-13/14/16/17/18）。
- ADR SU：`ADR-X.21` / `ADR-X.22` / `ADR-X.24` / `ADR-X.25` 的 2026-12-20 SU 均在位；`docs/architecture/20-...` 关联 change/AC 映射与 `docs/architecture/README.md` 第 59 行已更新。
- `openspec validate cpptlm-tlm-unit-root-cycle-detection --strict` → `Change ... is valid`（rc=0）。

## 遗留清扫

- 范围内无 TODO / 注释掉代码 / 临时日志 / skip 测试 / 未替换 mock。
- 人工审查项（已登记于映射文档 §2）：未登记 C++ 逻辑转发边属文档约束，无静态守卫；本轮未新增注入点。

## 失败项与路由建议

- 无 AC 失败项。
