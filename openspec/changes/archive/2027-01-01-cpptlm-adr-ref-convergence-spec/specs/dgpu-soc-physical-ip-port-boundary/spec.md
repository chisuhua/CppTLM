## MODIFIED Requirements

### Requirement: dgpu-soc-json-topology-direct-connect

`configs/dgpu_soc_minimal_v1.json` 顶层 `soc.connections[]` **SHALL**从 1 条扩展到 4-5 条,真正反映完整 wire 拓扑,符合 `dgpu_board_v1.json:80-94` 模式。

**超集关系** (per [cpptlm-dgpu-soc-control-hub/proposal.md §6](../proposal.md)): 本 change 提议 4-5 条 connection, **SHALL 被 superset by** `cpptlm-dgpu-soc-control-hub` 提议 13 条 connection (1 条 → 4-5 条 → 13 条 superset 关系)。

**目标 JSON 拓扑** (per `design.md` §4.2):

```json
"connections": [
  { "src": "sdma.2",       "dst": "soc_noc.0",   "latency": 1 },   // SDMA → NoC
  { "src": "soc_noc.1",    "dst": "vram_ctrl.0", "latency": 1 },   // NoC → VRAM
  { "src": "fabric.0",     "dst": "soc_noc.2",   "latency": 1 },   // fabric → NoC
  { "src": "gmmu.0",       "dst": "soc_noc.3",   "latency": 1 },   // GMMU → NoC (GMMU dedicated client)
  { "src": "soc_noc.4",    "dst": "pcie_memory.0", "latency": 1 }  // NoC → PCIeMemory (backward compat)
]
```

#### Scenario: JSON 拓扑扩展

- **WHEN** `ModuleFactory::instantiateAll()` 加载 `dgpu_soc_minimal_v1.json`
- **THEN** 5 条 `connections[]` 全部解析成功
- **AND** 每条 connection 触发 `ChStreamAdapterFactory::createAdapter()` 自动选 adapter
- **AND** 5 个 StreamAdapter 注入到对应模块 (per `set_stream_adapter()` override)
- **AND** 与 `dgpu_board_shell.cc::bind_memory_backings()` 装配结果**一致**(cross-validation)

#### Scenario: programmatic bridge 退役

- **WHEN** `DGpuBoard::bind_memory_backings()` 完成本 change 装配
- **THEN** 取消 4 个 `soc_noc->set_*_target()` 调用
- **AND** 取消 `fabric->set_vram_target()` + `vram_ctrl->set_fabric_source()` 调用
- **AND** 保留 `pcie_mem->set_vram_controller()` (PcieMemoryDevice 仍作 PCIe 外观层)
- **AND** 保留 `gmmu_->set_vram_target()` (programmatic fallback, Gap I 兜底)
- **AND** `bind_memory_backings()` 从 ~30 行简化到 ~5 行

#### Scenario: 0 回归锁

- **WHEN** 实施期所有 module 端口切型 + adapter 注入 + ChStream 化完成
- **THEN** 0 回归 (per Phase 0+1 实测基线):
  - `[pcie]` 430/36672 0 失败
  - `[gmmu]` 25/5273 0 失败
  - `[noc]` 64/304 0 失败
  - `[sdma]` 68/12945 0 失败
  - `[minimal_dgpu_soc]` 24→28/170→190 (新增 4 E2E 直连 cases) 0 失败
  - `[dgpu_soc_timing]` 37/12024 0 失败 (timing-mode 不动)
  - `[driver_visible]` 4/40 0 失败
  - `[pcie-memory]` 17/48 0 失败
- **AND** 新增 22 cases (6 adapter + 5 端口 + 4 E2E + 7 misc) 全过
- **AND** frozen headers 0 diff + 23 ABI 0 变更 (23 ABI 现行依据 `ADR-088` §D5；frozen headers 现行依据 `ADR-X.22` V22-20 / `ADR-X.24` V24-7)
- **AND** `docs_sync_check.sh --strict` exit 0

---
