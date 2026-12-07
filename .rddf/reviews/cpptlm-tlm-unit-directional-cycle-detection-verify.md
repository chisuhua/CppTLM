# 验收报告 — cpptlm-tlm-unit-directional-cycle-detection

- **实现分支**: `openspec/cpptlm-tlm-unit-directional-cycle-detection`
- **codebase_commit**: `11678950abd755b33d73f71b176abbb52a63f043`
- **判定**: **15/15 AC PASS** · verification_state = `passed` · route = `archive-ready`
- **已用轮次**: 1 / 3（`RDDF_VERIFIER_MAX_LOOPS=3`）
- **verdict cache**: `.rddf/state/verifier/.ac-verdict-cpptlm-tlm-unit-directional-cycle-detection.json`

## 判据来源

`openspec/changes/cpptlm-tlm-unit-directional-cycle-detection/proposal.md` 的 `## Acceptance`（15 条 AC，源自 improvement 5-段）。

## 逐条判定 + 证据

| AC | 判定 | 证据（工具 / 命令 / 结果） |
|---|---|---|
| AC-1 ⭐ | PASS | `[directional-cycle]` 12 cases/35 assertions 全绿；`DC-AC1-assembly` 两条：Request 子图成环与 Response 子图成环都被拒 ⇒ 两方向子图都检查；`Read` 环检测块 = `req_edges`/`resp_edges` 两桶分别 `detect_cycle`，⛔ 不合并 |
| AC-2 ⭐ | PASS | `DC-AC2-assembly`：同一接线仅第二条 initiator 方向不同 ⇒ Response 合法 `ok`、Request 成环 ⇒ 结果翻转 |
| AC-3 ⭐ | PASS | `DC-AC3`：工厂路径 `instantiateAll` 返回 true 且 stderr 无「环」 |
| AC-4 ⭐ | PASS | `DC-AC4`：两对同标 Request ⇒ `instantiateAll` 返回 false 且 stderr 含环路径 |
| AC-5 | PASS | `Read include/core/module_factory.hh`：`public static detect_cycle(const std::vector<CycleEdge>&)`；`DC-AC5` 断言同输入同输出 + 入参未改 |
| AC-6 ⭐ | PASS | `Read tlm_unit_packet_port.hh`：带方向构造 + 无方向构造 `= delete`；测试 `static_assert is_constructible` 真/假双向 |
| AC-7 | PASS | `DC-AC7`：`NoDirPort`（protected `MissingDirectionTag`）方向为空 ⇒ 装配期硬错误 stderr 含「缺方向属性」 |
| AC-8 ⭐ | PASS | `DC-AC8`：`BarePortProbe.bare → PlainHost.in`（另一端**非** TlmUnit）⇒ 失败且 stderr 含「裸 MasterPort」；`Read` Step 6 L1 分支 = `getPortManager().get(Down/Up)streamPort` 后 `dynamic_cast<TlmUnitPacketPortInitiator/Target>` 判定（端点解析阶段，另一端不进图仍被捕获） |
| AC-9 | PASS | `grep -c is_tlm_pkt_port` 于环检测块 = 0；其仍仅服务 Step 7c 分流 / Step 7d 跨平面守卫 |
| AC-10 | PASS | 基线（HEAD `38f907f0`）`[tlm_unit]` 92 cases/972 assertions/rc=0、stderr 0B；新版 104 cases/1007 assertions/rc=0、stderr 0B ⇒ `diff` 为空（逐字相同）；5 份具名配置（`cache_chstream_test`/`cpu_tlm_test`/`crossbar_test`/`mesh_2x2_tlm`/`apu_soc_v1`）全部 rc=0 |
| AC-11 | PASS | `Read` spec：`## MODIFIED` + `tlm-unit-assembly-cycle-detection` + PPR-13 WHEN 收窄「同一方向子图内」+ PPR-16 正例 + PPR-17 端口级 + PPR-18 双子图 + 边两端必为 `TlmUnitPacketPort*` + 复用 `classify_endpoint` + 新增能力；`openspec validate --strict` = `is valid` rc=0 |
| AC-12 | PASS | `DC-AC12`：空图 / 单点 / 自环 / 2-环 / 3-环 / 链 / 多连通分量 / 同一节点跨两子图（各无环、合并有环）全覆盖 |
| AC-13 | PASS | `DC-AC13`：`A→B→C→D→A`（D→A 运行时实为响应、声明为 Request）⇒ 装配期仍拒且 stderr 含环路径 |
| AC-14 | PASS | `Read <change>/design.md §5`：三条盲区显式登记（①代码级转发不检出 ②`getOwner()==nullptr` 丢弃 ③同端口两 pair 方向共享/半孤儿不可信、处置未定义） |
| AC-15 | PASS | 环检测块 grep 无 `"req_/resp_"` 后缀、无 `dynamic_cast<MasterPort/SlavePort>` 角色推导；方向唯一来源 = `initiator->direction()` |

## 零回归（扩展）

- `[poc]` 22 cases / 179 assertions 全绿（`include/poc/poc_unit.hh` 两端口加方向）。
- `[simmodule]` 44 cases / 184 assertions 全绿。
- **全量** `cpptlm_tests`：2654 cases / 6 failed。**6 条全部为既有 worktree 环境例外**，与本次改动无关：均读取 `openspec/changes/archive/**`（被 `.gitignore:64` 排除、worktree 内不存在；主仓存在）——
  `test_cep_ordering_point_checker.cc:303`、`test_cep_scenario_anchor_reconciliation.cc:140/155/194/232`、`test_cep_stub_cache_core.cc:458`。
  取证：worktree 内该 archive 路径 `MISS`，主仓 `OK`。

## 遗留清扫

- 本次改动文件内无 `placeholder` / `TODO` / `FIXME` / `static FILE* diag` 残留（grep 为空）。
- 新增测试 12 个 TEST_CASE，无 `SUCCEED()` 占位。
- 无被 skip 的测试、无未替换 mock。

## 失败项与路由

无。route = `archive-ready`，可进入 P3 归档。
