# configs/ — JSON 拓扑配置

**域**: 仿真拓扑配置文件（46 文件 + 3 模板）
**作用**: 定义模块实例、连接关系、延迟参数、分组层级

## 核心 Schema

```json
{
  "modules": [
    { "name": "cache0", "type": "CacheTLM", "params": {...} },
    { "name": "xbar", "type": "CrossbarTLM", "params": {...} }
  ],
  "connections": [
    { "src": "cache0.req_out", "dst": "xbar.0", "latency": 1 }
  ],
  "groups": {
    "cluster0": ["cache0", "cache1"]
  }
}
```

> **模块字段语义边界** (2026-06-17 · change `field-name-unification` **已归档**):
> - `params`: optional object, **模块参数 dict** (主路径, 通过 `ModuleFactory::validateConfig` 校验, 注入到 `SimObject::set_config()`)
> - `config`: optional string, **外部配置文件路径** (SimModule 路径专用, 例如 `CpuCluster` 加载独立 JSON). **不要**把参数 dict 错放在此字段, C++ 端会**静默忽略** (LINT005 报错).
> - 详见 `cpptlm/AGENTS.md` "推荐用法" 段.

> **注意**: `module_groups` (数组形式, 老 schema) 已废弃 (2026-06-17, 见
> change `unified-config-emitter`（**已归档**）)。请用 `groups` (dict 形式)。
> C++ 端不识别 `module_groups` 字段 (`src/core/module_factory.cc:297-305` 只读
> `groups` 字典)。新生成的 JSON 不再包含 `module_groups`。

## 文件分类

| 文件 | 拓扑类型 | 规模 |
|------|----------|------|
| `mesh_2x2_tlm.json` | 2×2 mesh | 4 节点 |
| `mesh_4x4.json` | 4×4 mesh | 16 节点 |
| `hierarchical_2x2_tlm.json` | 分层 2×2 | 分组结构 |
| `ring_8_tlm.json` | 8 节点 ring | 环状 |
| `crossbar_test.json` | 单 crossbar | 测试用 |
| `cache_chstream_test.json` | Cache→Xbar→Memory | ChStream 测试 |
| `apu_soc_v1.json` | APU 顶层 (CPU + GPU + `xbar`=**CoherentXBarTLM**) | ApuSoC 端到端 v1 |

## 端口索引语法

- `"module.port_index"` — 模块名 + 端口号（`.0` 表示第 0 端口）
- `"xbar.0"` → CrossbarTLM 的第 0 个端口
- CrossbarTLM 支持多端口（`xbar.0` ~ `xbar.3`）

## 连接类型

- **直连**: `"src": "cache.req_out", "dst": "xbar.0"`
- **组内连接**: `groups` 字典定义命名模块组, 连接 src 用 `group:<name>` 前缀展开
- **正则展开**: 连接 src 用 `regex:<pattern>` 前缀按正则匹配模块名
- **延迟注入**: `"latency": N` 在 StreamAdapter 层面注入周期延迟

## 约定

- **JSON 验证**: ModuleFactory::validateConfig() 检查必需字段
- **拓扑文件命名**: `<type>_<scale>.json`（如 `mesh_4x4.json`）
- **配置继承**: `base.json` 定义公共参数

## 注意事项

- 修改拓扑后重新运行 `./build/bin/cpptlm_tests "[phase6]"` 验证
- `configs/example_hier2/`、`example_hierarchy/`、`example_layout/` 已在 2026-06-15 归档至 `docs-archived/dead-configs-2026-q2/`（legacy 模块类型 CPUSim/CPUCluster/MemCluster/CacheSim/Router/Arbiter 在 v2.1 起无注册, v2.2 已彻底移除）；现代示例见 `configs/{mesh_4x4_tlm,hierarchical_2x2_tlm,ring_8_tlm}.json`
- `configs/include_chain_demo.json` 已在 2026-06-17 归档至 `docs-archived/dead-configs-2026-q2/include_chain_demo.json`（C++ 端不识别 `$include` 数组内联语法, 仅 `"include": "path"` 字符串被支持）
- `coherence_domains` 字段当前为 **stub**（C++ 解析但不消费, 详见 `docs/adr/ADR-X.14-coherence-domains-stub.md`）。声明此字段不影响运行行为, 仅作为未来实现的占位符。

## JSON 蓝图模板 (configs/templates/, P2 新增)

⭐ `configs/cep/` 是 **SSP 声明面**（目录形态 · 见 `configs/cep/AGENTS.md`）：`configs/cep/std/` = 内置声明（**逐件**入 M1 冻结集）· `configs/cep/user/` = 用户自写（免授权）⇒ **一个 schema 覆盖一族声明件**（⛔ 不要求「一数据件 ↔ 一同名 schema」）。

⭐ `configs/cep_event_maps/user/` 是 **user-defined SSP 的事件映射（免授权区）**：`<ssp-id>.events.json`（schema `cep-ssp-event-maps/v1`）· 由 `params.event_map_ref` 按路径消费 · ⛔ **不被** `configs/cep/` 的 SSP 声明面解析器扫描（它只扫 `cep.ssps` 指向的根）⇒ 可安全放非声明件。

`configs/templates/` 目录存放可被 `cu_template` 引用的**蓝图 (blueprint)**：定义单一 CU/TPC/GPC 的标准子模块结构 + 内部连接，主配置通过 `cu_count` 字段控制蓝图复制数，避免在主 JSON 中重复 N 份相同子结构。

**当前模板** (3 份):

| 蓝图 | 描述 |
|------|------|
| `compute_unit_v1.json` | 单 Compute Unit 蓝图：1 个 CPUTLM 发起器 + 1 个 L1 cache + 1 个 memory port |
| `cpu_cluster_2level.json` | CpuCluster 2 层嵌套蓝图（outer + 2 inner CPUTLM） |
| `gpu_2gpc_2tpc_2cu.json` | 完整 4 级 GPU 蓝图（2 GPC × 2 TPC × 2 CU），用于 P2 GPU 端测试 |

**引用机制**:

```json
{
  "modules": [
    {
      "name": "tpc0",
      "type": "TpcCluster",
      "cu_template": "compute_unit_v1.json",
      "cu_count": 4,
      "params": { "tpc_id": 0 }
    }
  ]
}
```

- `cu_template` (string): 蓝图 JSON 路径（相对 `configs/` 解析）
- `cu_count` (int): 蓝图复制份数（≥ 1）

**Cross-layer 端口引用**: D.4 修复（P1 完成）后，`TpcCluster` 内部 `tpc0.cu0.req_out` 这类跨层路径可在 `outputs[].internal` 中使用，`findInternalPath` 会递归下钻到子 SimModule 拼接路径。

**测试覆盖**:
- C++ Catch2: `test/test_simmodule_gpu_hierarchy.cc`（P2 GPU 端 4 类 SimModule 集成）
- Python pytest: `test/python/test_apu_soc_emitter.py::test_apu_soc_template_load` + `test_gpu_2gpc_2tpc_2cu_simulate`（P5 端到端验证蓝图 + simulate 闭环）

## SimModule 嵌套 JSON (v2.2 新增)

`SimModule` 派生类（如 `CpuCluster`）支持 JSON 内联 `modules` 数组实现多层嵌套实例化，**不限深度但有运行时保护**：

```json
{
  "modules": [
    {
      "name": "cluster0",
      "type": "CpuCluster",
      "params": { "num_cpus": 4, "cluster_id": "outer" },
      "modules": [
        { "name": "cpu0", "type": "CPUTLM", "params": { "pattern": "SEQUENTIAL" } },
        { "name": "cache", "type": "CacheTLM", "params": { "size": "32KB" } },
        { "name": "mem", "type": "MemoryTLM", "params": { "capacity_gb": 4 } }
      ],
      "connections": [
        { "src": "cpu0", "dst": "cache", "latency": 1 },
        { "src": "cache", "dst": "mem", "latency": 10 }
      ],
      "outputs": [
        { "internal": "cpu0.req_out", "external": "cpu0_to_bus" }
      ],
      "inputs": [
        { "internal": "cpu0.resp_in", "external": "bus_to_cpu0" }
      ]
    }
  ]
}
```

**关键字段**:

| 字段 | 用途 | 适用范围 |
|------|------|----------|
| 内联 `modules` | 子模块声明数组 | `SimModule` 类型（如 `CpuCluster`） |
| 内联 `connections` | 子模块间连接（含 `latency`） | `SimModule` 内部 |
| `outputs` | 暴露内部子模块端口到外部命名空间 | `SimModule` 类型 |
| `inputs` | 暴露外部端口到内部子模块 | `SimModule` 类型 |
| `params.num_cpus` | CPU 数量（CpuCluster 专用） | `CpuCluster` |
| `params.cluster_id` | 集群 ID（debug 用） | `CpuCluster` |

> **跨层引用**: `outputs[]` 与 `inputs[]` 的 `internal` 字段支持跨层引用（如
> `"mid.cpu0_to_bus"`）。外部代码调用 `findInternalPath(external_label)` 时，
> 若当前 SimModule 未直接暴露该端口，会递归下钻到子 SimModule 查找并拼接路径前缀
> (P1 修复 D.4, 见 `test/test_simmodule_recursive_bug.cc`)。

**限深保护**: `SimModule::MAX_DEPTH = 8`（`include/core/sim_module.hh`），超出抛 `std::runtime_error`。`thread_local` 计数器保证多线程仿真独立。

**活跃示例**:
- `configs/example_simmodule_nested_2level.json` — 顶层 CpuCluster + 4 CPUTLM + CacheTLM + MemoryTLM
- `configs/example_simmodule_nested_3level_static.json` — 3 层 CpuCluster 嵌套（outer → mid → inner）

**生成器**: `examples/generate_nested_soc.py` 用 `cpptlm/topo/` + `cpptlm/library/` API 程序化生成嵌套 JSON。

**测试覆盖**:
- C++ Catch2: `test/test_simmodule_nested.cc`（7 用例 `[simmodule]` 标签）
- Python pytest: `test/python/test_simmodule_emitter.py`（6 用例）