# Verification: cpptlm-tlm-unit-d5-blueprint-registry

- 日期: 2026-12-18
- 判定: **PASS**（AC-1 ~ AC-7 全部通过）
- 已用轮次: 1
- 验证路径: `rdd-verifier` LLM Verification Protocol（`rddf rdd-verify --dry-run` 识别到 1 个 eligible change；按协议核对 `## Acceptance` 7 条 AC 并写入 verdict cache）
- 实现提交: `17fc0f71545e45ff87a16a75e6d49d423e06e07e`（分支 `openspec/cpptlm-tlm-unit-d5-blueprint-registry`）
- Verdict cache: `.rddf/state/verifier/.ac-verdict-cpptlm-tlm-unit-d5-blueprint-registry.json`（schema_version=2，verification_state=passed，failed_acs=[]）

## 判据来源

1. `openspec/changes/cpptlm-tlm-unit-d5-blueprint-registry/proposal.md` 的 `## Acceptance`（AC-1 ~ AC-7）。
2. `openspec/changes/cpptlm-tlm-unit-d5-blueprint-registry/specs/tlm-unit-assembly-surface/spec.md`（`tlm-unit-blueprint-registry` BLUEPRINT-REGISTRY-01 ~ 06）。
3. `docs/architecture/18-tlm-unit-blueprint-registry-design.md` v0.3（§4.2 V16-6a~f）与 `docs/architecture/16-tlm-unit-subtopology-system-design.md` §3.6 / §7 V16-6。
4. 本次变更 design.md、tasks.md、improvement。

## 逐条判定与证据

### AC-1（V16-6a 注册表 API 与冲突）— PASS

- 实现：`include/core/module_factory.hh`（`registerBlueprint` / `getBlueprint` / `unregisterBlueprint` 静态注册表；空串 `std::invalid_argument`；同 `(type,path)` 幂等；异 path 先检后插抛 `std::runtime_error` 且旧值保持；空串查询/注销语义）。
- 实现：`include/utils/blueprint_contract.hh`（`resolve_blueprint_path` 纯函数；`optional("")` 归一为无默认）。
- 测试：`test/test_tlm_unit_blueprint_registry.cc` 的 `D5 AC-1: resolve_blueprint_path precedence` 与 `D5 AC-1: blueprint registry API, conflict and cleanup`（`./build/bin/cpptlm_tests "[blueprint_registry]"` 通过：144 assertions / 12 test cases）。

### AC-2（V16-6b 生产消费与解析优先级）— PASS

- 实现：`include/tlm/cep/cep_mesh_interconnect.hh`——每次 `set_config` 重置显式标志与生效路径；`simulate_instantiate` 单次读取 registry 并按优先级解析后 `load_blueprint`；`template_path()` 返回生效路径。
- 测试：`D5 AC-2: CepMeshInterconnect registry default and explicit override`、`D5 AC-2: set_config reset, invalid template and missing default file`、`D5 AC-2: non-consumer containers reject template and ApuSoC registration is not consumed`（根 `ModuleFactory::instantiateAll` 覆盖省略 `params` / `params:{}` / 显式非空 / 显式空 / unregister 恢复；多次 `set_config`；非法 template `ParamValidationError`；默认路径不存在失败恢复；`ComputeCluster`/`ApuSoC` 拒绝 `template`；`ApuSoC` 注册不消费）。

### AC-3（V16-6c 状态隔离，真实容器 + 双向断言）— PASS

- 测试：`D5 AC-3: CepMeshInterconnect two instances from one type default are isolated`（两实例均不写 `template`、一次类型级默认注册；断言 `internal_factory` 地址、对象地址、`getStableId()` 不同；A/B 双向修改状态互不影响）。
- 测试：`D5 AC-3: ComputeCluster cu_count=2 copy semantics isolate inner objects`（`cu0`/`cu1` 内部 `scalar_cache` 地址与 stableId 不同）。
- 全部经生产 `load_blueprint` + `internal_factory->instantiateAll` 路径；夹具类型 `D5StatefulProbe` 在测试 TU 内注册并由 RAII `unregisterModule` 清理，不进入生产注册头。

### AC-4（V16-6d 端口对偶隔离 + 正控）— PASS

- 测试：`D5 AC-4: exposed ports on two instances bind to independent peers`——两实例 external label 互异；各自绑定独立对端 `peerA`/`peerB`；N=3 笔经内部叶端口注入；先断言 A 对端 `req_count == baseA + N`（正控），再断言 B 对端 `== baseB`；反向 B 同理且 A 保持；显式 exposed 连接；`PacketPool::current_usage()` 回到测试开始前基线。
- 测试：`D5 AC-4: duplicate exposed external label across top-level is hard error`——同 root 同名 external label 使根装配返回 false 且 stderr 含「exposed external label 跨顶层重复」。

### AC-5（V16-6e 零回归与既有行为保持）— PASS

- 测试：`D5 AC-5: R2 containers do not consume registry; existing behavior preserved` 逐条覆盖：`ComputeCluster` 无 `cu_template` silent no-op（即使注册 registry 默认）；临时注册 `ComputeCluster` 默认 + `cu_count=2` 不递归（子 `cu0` 无嵌套 `cu0`、内部实例恰 2）；`TpcCluster` 缺 `cu_template` 直接调用抛 `std::runtime_error` / 根装配返回 false；`GpcCluster`/`GpuCluster` 可观测透传；`ApuSoC` 无 topology 空装配；`CepMeshInterconnect` 无 template 且未注册不装配。
- 生产代码零 `registerBlueprint` 调用（`grep -rn "registerBlueprint" include/ src/` 仅命中 `ModuleFactory` 定义）。
- 回归：`./test.sh --mode off` → Catch2 `All tests passed (888085 assertions in 2776 test cases)`；OFF `Results: 21 passed, 0 failed`；定向 `[tlm_unit][blueprint]` 18 cases、`[simmodule][gpu]` 8 cases、`[cep][e2e][mesh]` 10 cases、`[e2e][config][new-configs]` 12 cases、`ctest -R blueprint_contract_check` 全绿。

### AC-6（V16-6f 卫生与可机判边界）— PASS

- 测试：`D5 AC-6: blueprint guard restores previous value` 与 `D5 AC-6: module type guard cleanup and clean baseline` 覆盖 RAII snapshot/restore、夹具 `unregisterModule` 后 `getRegisteredTypes()` 无残留、干净基线 `getBlueprint("CepMeshInterconnect") == nullopt`。
- 临时蓝图位于 `fs::temp_directory_path()`（不进 `configs/templates|interconnect`），测试路径使用 `CPPTLM_SOURCE_DIR` 绝对路径；测试类型名不含 `poc`。
- `./build/bin/cpptlm_sim --list-types --json` → count=65，无 D5/blueprint 测试类型；无新增生产注册类型；无新 `TlmUnit` 继承 / 外部 Packet 平面改动 / `BlueModule` 命名。
- 全量测试单跑/全量一致；无用例残留跨测试状态（全量 2776 cases 通过）。

### AC-7（契约/同步/交接）— PASS

- `openspec validate cpptlm-tlm-unit-d5-blueprint-registry --strict` → valid，rc=0。
- delta：`openspec/changes/cpptlm-tlm-unit-d5-blueprint-registry/specs/tlm-unit-assembly-surface/spec.md` `## ADDED Requirements` 下 `### Requirement: tlm-unit-blueprint-registry`，含 BLUEPRINT-REGISTRY-01 ~ 06 六场景（映射 V16-6a~f 及边界）。
- `bash scripts/test/docs_sync_check.sh --strict` rc=0；`python3 scripts/test/agents_md_lint.py --all --strict` rc=0。
- 验收报告本文件已落 `.rddf/reviews/cpptlm-tlm-unit-d5-blueprint-registry-verify.md`；能力宣称边界（V16-6 闭合=蓝图多实例隔离已证；生产类型级默认使用不在 V16-6 内 O-2/O-3）已在 proposal/improvement/审稿记录中写明。
- doc16 V16-6 与 §3.6 / §5 D5 / §7 回填属 architect 写集（交接，不在本次实现改动内）。

## 失败项与路由建议

- 无失败项；无需路由回 builder/planner。

## 遗留清扫结果（verifier 复核）

- `git diff` 与新增测试无 `TODO` / `FIXME` / 临时调试日志 / 注释掉的代码 / 被 skip 测试 / 未替换 mock。
- 新增 stderr/stdout 输出为协议要求的 fail-loud 诊断与测试捕获，不是临时调试打印。
- 无新建 `.disabled` 测试。
- 环境注记（非实现缺陷）：worktree 首次全量回归因 `.gitignore` 忽略的 `openspec/changes/archive/` 夹具未随 worktree 检出及 examples/spike 目标未构建而出现 9 个环境类失败；补齐忽略夹具并从主仓构建全部 examples/spike 后，全量 OFF 回归 0 失败（上述结果）。这些忽略夹具为本地环境准备，不在提交 diff 中。

## 交接

- builder：`tasks.md` T1-T4 已全勾；实现提交 `17fc0f71`（worktree 分支 `openspec/cpptlm-tlm-unit-d5-blueprint-registry`）待 P3 merge/archive。
- architect：归档后回填 doc16 V16-6（唯一剩余 V16 判据）并同步 §3.6 / §5 D5 / §7，写明能力宣称边界；同步 doc18 关联 change 指针与审稿记录版本/oracle v0.3 说明。
- planner：归档后更新 objective row 16、§11 台账、`.rddf/improvement-suggestions.md`、improvement 状态。
