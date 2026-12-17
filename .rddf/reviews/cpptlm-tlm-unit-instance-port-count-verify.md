# Verification: cpptlm-tlm-unit-instance-port-count

- 日期: 2026-12-17
- 角色: verifier（source: user）
- 判定: **PASS**（AC-1 ~ AC-4 全部通过）
- 已用轮次: 1
- 验证路径: 本地验收（proposal 验收段标题为 `## Acceptance`，非 `## 验收标准` / `## Acceptance Criteria` ⇒ 未命中 `rdd-verifier` skill；`rddf rdd-verify --dry-run` 未给出 eligible change；`iteration.json` 中暂无本 change 条目）。tasks.md T1-T4 已完成，T5 在验收报告落盘后勾选。
- 实现提交: `2cf6a781`（feat(tlm-unit): D4 实例级 port_count 收缩（5 类多端口 ChStream））

## 判据来源

1. `openspec/changes/cpptlm-tlm-unit-instance-port-count/proposal.md` 的 `## Acceptance`（AC-1 ~ AC-4）。
2. `openspec/changes/cpptlm-tlm-unit-instance-port-count/specs/tlm-unit-assembly-surface/spec.md`（`tlm-unit-instance-port-count`，PORT-COUNT-01 ~ 04）。
3. `docs/architecture/16-tlm-unit-subtopology-system-design.md` §3.4 / V16-7。
4. 本次变更声明：design.md、tasks.md T1-T5。

## 逐条判定与证据

### AC-1（API/机制）— PASS

- `ChStreamModuleBase::active_port_count()` / `set_active_port_count()`：
  - `include/core/chstream_module.hh:66`（未设置回落 `num_ports()`）· `:71`（setter）· `:110`（`active_port_count_ = 0` 默认）。
- `StreamAdapterBase` active 钩子：
  - `include/core/stream_adapter_base.hh:39`（`set_active_port_count`）· `:42`（`active_port_count`）。
- `MultiPortStreamAdapter` / `BidirectionalPortAdapter` active 计数 + tick/绑定循环：
  - `include/framework/multi_port_stream_adapter.hh:28,34,43,55,79,100-116`。
  - `include/framework/bidirectional_port_adapter.hh:171,191,200,210,256,334,386-400`。
- `ModuleFactory` Step 7 读取/校验 `params.port_count`、只建前 K 组端口、命名后缀按类型级 `max_ports > 1` 决定：
  - `src/core/module_factory.cc:1413-1473`（校验 + WARN + `set_active_port_count`）、`:1478-1527`（`n_ports` 循环建端口 + 镜像）、`:1546-1564`（按 `n_ports` bind）。
- 首期 5 类型循环使用 `active_port_count()`：
  - `include/tlm/crossbar_tlm.hh:106`（`const unsigned active_ports = active_port_count();`）。
  - `include/tlm/arbiter_tlm.hh:122`。
  - `src/tlm/router_tlm.cc:58,116,186,211,257,294-296,343,574`。
  - `CoherentXBarTLM` 继承 `CrossbarTLM`（`include/tlm/coherent_xbar_tlm.hh:25`）。
- `num_ports()` 仍为类型级 MAX_N：
  - `include/tlm/crossbar_tlm.hh:164-166`（`NUM_PORTS`）· `include/tlm/arbiter_tlm.hh:93` · `include/tlm/router_tlm.hh:176`；测试断言 `test/test_instance_port_count.cc:106,152,165,188`。

### AC-2（边界与 fail-loud）— PASS

- 非法/越界值（0 / 负数 / 非整数 / `> MAX_N`）⇒ 装配硬错误，消息含实例名、type、`port_count`、合法边界：
  - 代码：`src/core/module_factory.cc:1421-1444`（`out of range [1, max_ports]` / `invalid params.port_count (must be integer in [1, max_ports])`）。
  - 测试：`test/test_instance_port_count.cc:195-218`（`expect_fail` 覆盖 `0` / `5` / `-1` / `1.5` / `"2"`；RouterTLM `6`），断言 `err.find("port_count") != npos`。
- 不支持类型（`CacheTLM` 单端口、`NICTLM` 双端口、`PcieMemoryDevice`）写 `port_count` ⇒ 硬错误：
  - 代码：`src/core/module_factory.cc:551-559`（Step 2 前置拦截）+ `:1417-1421`（Step 7 兜底）。
  - 测试：`test/test_instance_port_count.cc:221-246`。
- 连接引用未激活索引（`idx >= K`）⇒ Step 7b 装配期硬错误（消息含两端 `src_full -> dst_full` / 模块名 / 激活数 / 越界索引）：
  - 代码：`src/core/module_factory.cc:1974-1999`。
  - 测试：`test/test_instance_port_count.cc:249-259`。
- adapter 运行期越界投递 ⇒ fail-loud（`std::runtime_error`，不静默丢包）：
  - 代码：`multi_port_stream_adapter.hh:98-116`、`bidirectional_port_adapter.hh:384-400`。
  - 测试：`test/test_instance_port_count.cc:261-285`（`set_active_port_count` 越界与 `process_request_input(pkt, inactive)` 均 `REQUIRE_THROWS_AS(..., std::runtime_error)`）。
- `K < MAX_N` 装配期 WARN 可观测：
  - 代码：`src/core/module_factory.cc:1449-1456`（`[WARN] ... params.port_count=... < MAX_N=...`）。
  - 测试：`test/test_instance_port_count.cc:100-103`（capture_stderr 断言 `WARN` + `port_count=2`）；实跑输出见 `[port_count]` 的 5 条 WARN 行。

### AC-3（行为保持）— PASS

- 全量回归：`./build/bin/cpptlm_tests -r compact` → `All tests passed (887944 assertions in 2764 test cases)`，rc=0（含 `[chstream]` / `[crossbar]` / `[router]` / `[cep]` / `[tlm_unit]` 全部用例）。
- 定向复跑（本轮）：
  - `./build/bin/cpptlm_tests "[port_count]" -r compact` → `All tests passed (89 assertions in 6 test cases)`，rc=0。
  - 此前回归修复项复测全绿：`Bidirectional adapter:*` 112/6 · `[port_groups][nic]` 3/1 · `[param][alignment]` 59/1 · `[param][effect][port-count]` 10/1。
- 无 `port_count` 缺省等价：测试 `test/test_instance_port_count.cc:116-126`（`active_port_count() == 4` 且 `req_out[3]` 存在）。
- K=1 保留 `[0]` 命名：测试 `:129-138`（`req_out[0]` 存在、`req_out` 与 `req_out[1]` 为 null）。
- K<MAX 只创建前 K 组：测试 `:107-114`（`req_out[2]` / `resp_in[2]` / `req_in[2]` / `resp_out[2]` 为 null）。
- 既有 port_count 拒绝预期变更已同步：`test/test_param_effect_landing.cc`（CrossbarTLM.port_count 改由 D4 接管，`set_config` 不抛）经 `[param][effect][port-count]` 验证通过。

### AC-4（契约/同步/交接）— PASS

- `openspec validate cpptlm-tlm-unit-instance-port-count --strict` → `Change 'cpptlm-tlm-unit-instance-port-count' is valid`，rc=0。
- delta 含 `### Requirement: tlm-unit-instance-port-count`（位于 `## ADDED Requirements` 下），并含 PORT-COUNT-01 ~ 04 四个场景。
- `bash scripts/test/docs_sync_check.sh --strict` → `缺失路径数：0` / AGENTS.md 合规，rc=0。
- `python3 scripts/test/agents_md_lint.py --all --strict` → 合规，rc=0。
- 验收报告本文件已落 `.rddf/reviews/cpptlm-tlm-unit-instance-port-count-verify.md`。
- doc16 V16-7 回填：当前 `docs/architecture/16-tlm-unit-subtopology-system-design.md:250` 仍为 `- [ ] **V16-7**`（现有 `:242` / `:258` 回填段为更早批次）⇒ **交接 architect 回填**（architect 写集；本次验收不改架构文档）。

## 失败项与路由建议

- 无失败项。

## 遗留清扫结果（verifier 复核）

- 本次实现 diff 无 `TODO` / `FIXME` / 临时调试日志 / 注释掉的代码 / 被 skip 测试 / 未替换 mock。
- 新增 `std::fprintf(stderr, ...)` 均为设计要求可观测的装配期 WARN / 硬错误诊断（`src/core/module_factory.cc:553,1449` 等），非临时日志。
- 无新建 `.disabled` 测试；新增测试已注册 ctest `instance_port_count`（`test/CMakeLists.txt`）。

## 交接

- builder：`tasks.md` T5 可在报告落盘后勾选。
- 后续：归档 change + 合并 `tlm-unit-instance-port-count` delta 到 `openspec/specs/tlm-unit-assembly-surface/spec.md`；architect 回填 doc16 V16-7；`git push` 需用户确认（`a2627cea` / `2cf6a781` 未 push）。
