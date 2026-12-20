# Verification: cpptlm-tlm-unit-typical-modules

- 日期: 2026-12-20
- 角色: verifier（`rddf rdd-verify --dry-run` 无 eligible change ⇒ 本地验收路径）
- 判定: **PASS**（AC-1 ~ AC-7 全部通过）
- 已用轮次: 1
- 实现范围: `1d803a4c` / `e72f6e04` / `df33d091` / `5b8a0a9b`；回归基线 `10f83fb3`

## 判据来源

1. `openspec/changes/cpptlm-tlm-unit-typical-modules/proposal.md` 的 `## Acceptance`（AC-1 ~ AC-7）。
2. change delta spec `openspec/changes/cpptlm-tlm-unit-typical-modules/specs/tlm-unit-packet-plane/spec.md`（ADDED `tlm-unit-typical-modules` / TYPICAL-MODULES-01/02）。
3. `docs/adr/ADR-X.25`（V25-1 / V25-11 ~ V25-15）与 `.rddf/reviews/cpptlm-tlm-unit-general-infrastructure-v25-mapping.md`。

## 逐条判定与证据

### AC-1（V25-1/V25-11 通用子类 + L0 透传/变换）— PASS

- `./build/bin/cpptlm_tests "[x25-typical]"` → `All tests passed (219 assertions in 14 test cases)`。
- 用例：`ADR25-V25-11/16: L0 透传/变换 + 端到端最小读写链（发生→透传→内存接收）`、`ADR25-V25-11: PassThrough 透传 / Transform address += 0x10 逐字段`（正反程 request/response 逐字段：address/cmd/data/len/handle）、`ADR25-V25-11: MemoryUnit 写存/读回逐字节 + 未写地址返回零`。
- 逐字段/变异证据：`5b8a0a9b` 新增 5 个判别用例；映射文档 §2 实测 M1（Transform +0x10→+0x11）、M2（PassThrough 篡改）、M3（Memory 键偏移）代码级注入必红后还原；无内部 ChStream 正控（PassThrough/Transform 仅用外部 Packet 端口）；池计数在用例末断言回基线；Bundle 不越壳由 `[leaf-shell]` AC-3/AC-4 与 `[x25-resolver]` 守卫覆盖。

### AC-2（V25-12 L1 分流/汇合）— PASS

- 用例：`ADR25-V25-12: L1 分流/汇合模块（requester→merger→splitter→memory）`、`ADR25-V25-12: Splitter 按 address bit0 分流 + 多路响应无串扰`、`ADR25-V25-12: Merger 按 handle 回正确来源 + 汇合回程无串扰`、`ADR25-V25-12: Merger 同 handle 在途冲突 fail-loud`。
- 断言：偶/奇地址分流到对应输出端口并核对 handle/address；两路响应逆序回程仍按 handle 配对且数据无串扰；同 handle 在途冲突抛 `TlmUnitBoundaryError` 且池回基线。映射文档 §2 记录 M4（Splitter 分流反转）/M5（Merger 回源反转）实测必红。

### AC-3（V25-13 L2 仲裁/交叉开关）— PASS

- 用例：`ADR25-V25-13/17: L2 仲裁/交叉开关 + 多入口并发读写拓扑`、`ADR25-V25-13: Crossbar 按 address 路由 + 按 handle 回正确上游`、`ADR25-V25-17: 多入口并发读写 + 延迟响应乱序（crossbar 按 handle 回正确来源）`。
- 断言：交叉路由（r0 奇数→p1、r1 偶数→p0）每端口仅收到预期请求；响应按 handle 回到正确上游且数据标记匹配；多 outstanding 乱序 + 账本/池回基线；映射文档 §2 M6（Crossbar 路由反转）实测必红。

### AC-4（V25-14 L2 有状态服务）— PASS

- 用例：`ADR25-V25-14: L2 有状态服务（tick 驱动自发事务 + 响应收口）`：`SpontaneousCounterUnit` 默认 3 笔自发读事务完成、`TransactionTracker::ledger_size()` 回基线；`[x25-typical]` 全绿；寄存器类无自发正控按既有 `MemoryUnit`/示例覆盖（prop 口径）。

### AC-5（V25-15 L3 层次化多 bank）— PASS

- 用例：`ADR25-V25-15/18: L3 层次化多 bank（含嵌套 pass-through+memory）端到端`、`ADR25-V25-18: 层次化多 bank（蓝图 bank + 同类 inline bank + 递归别名 + 独立 do_reset）`；覆盖 2~3 层嵌套、蓝图 + inline 多实例、递归别名、独立 `do_reset`；负例（跨层环/别名循环/祖先引用）在 `[x25-root-cycle]`/`[x25-resolver]` 全绿。

### AC-6（交付/变异）— PASS

- `examples/tlm_unit_modules/tlm_unit_typical_modules.hh` 由 `test/test_tlm_unit_typical_modules.cc:4` 引入并编入 `cpptlm_tests` 目标；`./build/bin/cpptlm_sim --list-types --json` → `count = 65`（参考模块 header-only，不注册生产注册表）；`git diff --name-only 10f83fb3..HEAD -- configs/` 无本次新增 config。
- 变异机制按 split §4.6：映射文档 §2 表 M1~M6 逐项记录注入/失败断言/还原；未注入项（未登记逻辑边）已显式标人工审查项。

### AC-7（零回归/冻结面）— PASS

- 横向门禁（本 verifier 复跑）：`[tlm_unit]` 250/2501、`[pcie]` 453/36777、`[cep]` 666/14414、`[dgpu_soc_timing]` 37/12024、`[simmodule],[chstream],[phase6]` 102/443 全绿。
- 冻结面：`git diff --stat 10f83fb3..HEAD -- include/abi/cpptlm_emulator.h include/tlm/gpu/pcie_endpoint_tlm.h include/bundles/pcie_bundles_tlm.hh include/tlm/gpu/pcie_display_device.hh include/core/tlm_unit_codec.hh` 为空；`TxnBlock` 8 字段未变；`--list-types` 65 与 `[tlm_unit]` 全绿。

## 遗留清扫

- 范围内无 TODO / 注释掉代码 / 临时日志 / skip 测试 / 未替换 mock。
- 未发现阻塞项。

## 失败项与路由建议

- 无失败项。
