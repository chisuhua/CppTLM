# P0 基线快照 · cpptlm-tlm-unit-stream-bundle-leaf-generalization

> 产物：AC-6 / AC-8 的改动面冻结与构建/回归基线。builder 以本快照为参照核对「零 diff」与「新增失败 = 0」。
> 生成时间（UTC）：2026-12-30T05:10:00+00:00（P0 立项时；proposal 生成于 2026-12-30）
> ⛔ **取证纪律**：基线时仍为 *untracked* 的文件对 `git diff --name-only <base>` 恒不可见 ⇒ 本快照对不可由 git 追踪的内容附 sha256 清单；`doc21` 等既有文件在 P0 时已有 architect/planner 前置改动，修改后须以本快照为基线核对「仅允许部位」。

## 1. 基线提交

- HEAD = `5d57db57dcbe2d4a622c122a7447678f833992a8`（`5d57db57`）
- 提交标题 = `style(tlm_unit): clang-format 新增 Stream Bundle 三个源文件`
- 分支 = `main`
- 说明：P0 时工作树包含 architect/planner 前置文档变更（见 §2/§3），这些是**允许的基线态**，不是本 change 越权改动。

## 2. 工作树基线（`git status --porcelain`）

```
 M .rddf/improvement-approved.md
 M .rddf/improvement-suggestions.md
 M .rddf/state/.planner-handoff.json
 M .rddf/state/ledger.jsonl
 M .rddf/state/role-claims.json
 M .rddf/state/role.json
 M docs/adr/ADR-X.26-stream-bundle-leaf-layer.md
 M docs/adr/README.md
 M docs/architecture/21-stream-bundle-leaf-design.md
?? .rddf/improvements/cpptlm-tlm-unit-stream-bundle-leaf-generalization.md
?? .rddf/reviews/ADR-X.27.md
?? docs/adr/ADR-X.27-business-interface-bundle-and-cpphdl-bridge.md
?? openspec/changes/cpptlm-tlm-unit-stream-bundle-leaf-generalization/
```

- P0 时未跟踪清单（除 change 目录外）：
  - `.rddf/improvements/cpptlm-tlm-unit-stream-bundle-leaf-generalization.md`
  - `.rddf/reviews/ADR-X.27.md`
  - `docs/adr/ADR-X.27-business-interface-bundle-and-cpphdl-bridge.md`
  - `openspec/changes/cpptlm-tlm-unit-stream-bundle-leaf-generalization/`（change 产物，随 P1/P2 增长；按路径豁免）

## 3. 关键文件内容哈希（P0 基线态）

### 3.1 冻结面（本 change 必须零 diff）

| 路径 | sha256 |
|---|---|
| `include/tlm_unit/stream_bundle_leaf.hh` | `343582357542328770f230b43beb685a701eb136e0b56d458b865a4c9f0a0b69` |
| `include/tlm_unit/mem_mapped_backend.hh` | `56d211190f659be7634a952878f660a8ef176b0ac5e8e42597a9e2c0bcd30173` |
| `include/tlm_unit/mem_mapped_leaf.hh` | `4cfcff14b698703e9ca172bbb3d0cca24ca9748a8a7de133b0da688036d65039` |
| `include/tlm_unit/mem_mapped_ram_leaf.hh` | `e78e285a14a8eaedefa1933b9712015ec6b8c801691c5ec47b20b9d8409f5db8` |
| `include/bundles/mem_mapped_bundles_tlm.hh` | `5b9e07ecd37ce5c987206b0657cc03d3f6c2ef2be0c16d249cc2d63130d4ce06` |
| `src/tlm_unit/mem_mapped_ram_leaf.cc` | `54f9dc9d06b0a0fdbfa9a7844122ba614ae99709b48e563f0b0627830277cc2c` |
| `test/test_stream_bundle_mem_mapped.cc` | `781991ed9cb064d1316637d4ef7ec3718b28d9a28bee66faa06afebd2998ea68` |
| `include/abi/cpptlm_emulator.h` | `ad0745b208ee98914d177ebd5d0e041690951477bd3666f3ff2bdd7cb936c8ba` |
| `include/bundles/pcie_bundles_tlm.hh` | `2255f710697ec75fddbaf6eb1b31d35bc7e812c5ee25563acb087e1d9b3a35a2` |
| `include/tlm_legacy/gpu/pcie_endpoint_tlm.h` | `9cb91b33e8d7b62d7875553bb7d3baaf5c944d93072366dc5f5b76d66e1edf38` |
| `include/tlm_legacy/gpu/pcie_display_device.hh` | `4131abc7cd1ea7f5b0967f1034416d7cae78f1f42dbcb9aa2134c101e17eb833` |
| `include/bundles/cpphdl_types.hh` | `25ebe6fc7a69b533e36fe9ba98dc963fbe01cb3d4e1573f3a7c03750048a87aa` |
| `include/bundles/bundle_serialization.hh` | `e8f990bcaf8d9ce1ad30babbd964a40903f059c2f35f0593fd2c2c17367ac07a` |
| `include/modules_cluster.hh` | `43577fef7250845462bac9389a1f6127f58a22740f7d585c1dda251e2458b6fd` |
| `include/chstream_register.hh` | `09e186fa4ce1796f58401d03f2825674beb9f0a9e15febca07f6cbe88e12f7d2` |
| `include/utils/var_resolver.hh` | `3ed9c212c6b9900c863ee3a758ead715ce075842f60e03e0cf7f4b7a69584c01` |
| `src/rtl/CMakeLists.txt` | `20b1b1b8043a8f1545f4569e9acd605c33334f3e547632342e5c4f7372df2f13` |
| `test/rtl/CMakeLists.txt` | `f1a10e43225438f35ce2596883aadd12c3a5c8b0e1ad8c722e7e5782ab2fe8d5` |

### 3.2 受控修改/前置产物（P0 基线态）

| 路径 | 基线态 | sha256 |
|---|---|---|
| `src/tlm_unit/mem_mapped_ram_leaf_cpphdl.cc` | 允许仅匿名 namespace 追加 D2 断言块；基线 hash 在此 | `c5bc3d7df2542aaa8dd91e87242ab1450cf87bc3e218a7d27c8f308df880dc32` |
| `docs/adr/ADR-X.26-stream-bundle-leaf-layer.md` | 已由 architect 追加 2026-12-30 SU（本 change 只须保持正文/V26 区段不变；不得再改） | `e098bed5f2f66fab5e3730efed1a260667faff4ce200abac63010aa7c80bbd93` |
| `docs/architecture/21-stream-bundle-leaf-design.md` | 已含 2026-12-30 §9.1 承接指针；本 change 仅允许 §2 `CXX_STANDARD 17` 行、§3.1、指针段 | `cdc78b724c962dbe66f1d16be6d586af086675a953e7ba5634cfe7c7acc15ff1` |
| `docs/adr/README.md` | 已含 X.27 Proposed；本 change 不改 | `783bd6e960071d8bb0f849e689c95c95b3e0fa7494468c989572064e23add31b` |
| `docs/adr/ADR-X.27-business-interface-bundle-and-cpphdl-bridge.md` | untracked（architect 已产出） | `1aeb2f7d78082d238240776b983ec2526115356edd08a752e9376bdc49e78a2c` |
| `.rddf/reviews/ADR-X.27.md` | untracked（architect 审稿记录） | `b6dbc11585a19c8cc34bbd1e2607485bd701661689b270b8a895ba8286bd58ad` |
| `.rddf/improvements/cpptlm-tlm-unit-stream-bundle-leaf-generalization.md` | untracked（planner 已批准） | `32cf5a4efb3852df936f167b2abb55fd8de0f14cebe55e0d65da734dbb82fcec` |

## 4. 构建/测试基线

- 配置：OFF（`build/`，默认 `CPPTLM_WITH_MEM_MAPPED_CPPHDL_BRIDGE=OFF`）；上次完整 OFF ctest 结果见 `build/Testing/Temporary/LastTestsFailed.log`（2026-12-29，6 项既有失败）：
  - `cep_docs_sync_check`
  - `rddf_stage_gate`
  - `cep_spec_strict_check`
  - `cep_gate_selftest`
  - `cep_registry_baseline_check`
  - `cep_full_green_run_check`
- P0 复跑 `nice -n 10 ctest --test-dir build --output-on-failure -j"$($HOME/.config/opencode/scripts/build-budget.sh)"` 在 `cep_mesif_adapter_reverse_verify`（单测 462s）等长测处耗时超出会话窗口，采样到 124/247 后终止；上述 6 项为同一基线代码态的完整运行失败集（`cep_spec_strict_check` 在本次采样中再次命中同因；`cep_docs_sync_check` 等其余 5 项由既有日志记录）。P2/final 验收须以本基线集判「新增失败 = 0」，不得把上述既有失败归因于本 change。
- C++17 探针基线：原 5 个 MemMapped 公共头通过 `-std=c++17 -fsyntax-only -Iinclude -Iinclude/core -Iexternal/json`；本 change 不改这 5 头及原 C++17 探针义务。
- `openspec validate cpptlm-tlm-unit-stream-bundle-leaf-generalization --strict`（P0 后）：`valid`（`skip_specs: true`，零 delta；显式声明见 `.openspec.yaml`）。

## 5. CppHDL 跨仓基线（只读，不在本 change 修改）

- `/workspace/main/CppHDL` HEAD = `9beef1a23dee7029e049284d2cb6839239e7753b`（`9beef1a2`）
- 相对锚点 `af302f192a70f7c053e3c5d8d21591abec952246`：`af302f19` 为 HEAD 祖先；`include/ch-dev`、`include/interconnect/canonical`、`include/core`、`include/bv`、`include/simulator.h`、`src/` 的 diff stat 均为空。
- 工作树 `git status --porcelain`（P0 采样）：
  - `?? .rddf/reviews/ch-riscv-soc-arch-conflict-options-2026-12-23.md`
  - `git diff HEAD` sha256 = `e3b0c44298fc1c149afbf4c8996fb92427ae41e4649b934ca495991b7852b855`（空）
- `build/libcpphdl.a`：sha256 `e17781378815b8edf16e7a4199dc33400cd94399686e3b381e20b38438aaca33`，mtime `2026-12-28 19:33:53 +0800`
- 只读兼容核对结论：当前 HEAD 相对 `af302f19` 的 22 个提交未触及 `include/core/**`、`include/bv/**`、`include/simulator.h`、`include/ch-dev/**`、`include/interconnect/canonical/**`、`src/**`（`git diff --stat` 为空）；`libcpphdl.a` 虽 mtime 早于 HEAD，但上述 ABI/桥接相关源码无差异。若 P1/ON 构建出现链接/行为差异，交跨仓属主/用户裁决，**不修改共享 CppHDL 仓**。
- 锚点说明：后续 ON 构建/验收使用本节记录的 snapshot；若跨仓 HEAD 漂移，须重新记录并说明差异。

## 6. 可复算 recipe

```bash
cd /workspace/main/CppTLM
git rev-parse HEAD
git status --porcelain
sha256sum include/tlm_unit/stream_bundle_leaf.hh \
          include/tlm_unit/mem_mapped_backend.hh \
          include/tlm_unit/mem_mapped_leaf.hh \
          include/tlm_unit/mem_mapped_ram_leaf.hh \
          include/bundles/mem_mapped_bundles_tlm.hh \
          src/tlm_unit/mem_mapped_ram_leaf.cc \
          src/tlm_unit/mem_mapped_ram_leaf_cpphdl.cc \
          test/test_stream_bundle_mem_mapped.cc \
          docs/architecture/21-stream-bundle-leaf-design.md
cat build/Testing/Temporary/LastTestsFailed.log
cd /workspace/main/CppHDL
git rev-parse HEAD
git status --porcelain
git diff HEAD | sha256sum
sha256sum build/libcpphdl.a
```
