# CEP · SSP 驱动的生成 + 拓扑级 E2E（可抄走）

> **一句话**：`bash scripts/cep/ssp_e2e_run.sh --run` ⇒ 从 **SSP 声明 + 模板**生成拓扑 → 洞检 →
> **仿真器**跑 → 装配 **4 件套** → 断言；产物可复查（`--verify-committed`）可重放（`--reproduce`）。
>
> **change**：`cep-ssp-e2e-demo`（objective `obj-cep-ssp-driven-pipeline` §4.4 · 台账 Entry #568）
> **边界**：**档 0** —— 只证「拓扑级通路活性（tick 数 + 协议路径消息计数）+ 声明面完整」；
> ⛔ **不证**协议语义 / 时序 / 兼容性；SSP 在**运行期零消费者**（只在生成期起作用）。

## 0. 三条命令（从零可复现）

```bash
# ① 构建（worktree 内首次较慢）
./build.sh

# ② 跑一次 E2E（生成可重放校验 → 洞检 → 仿真 → 4 件套 → 断言）
bash scripts/cep/ssp_e2e_run.sh --run

# ③ 从零重放，断言产物**字节相同**
bash scripts/cep/ssp_e2e_run.sh --reproduce
```

**期望输出摘要**（②）：

```
  ✓ 生成可重放且入库件未漂移（configs/cep_ssp_e2e.json）
  ✓ 洞检：全域逐格无洞（states × events 全定义）
  ✓ E2E 断言通过: experimental/run-2026-11-29-ssp-e2e (含运行期两件)
✓ --run 完成: experimental/run-2026-11-29-ssp-e2e（4 件套 + 断言全绿）
```

（③ 输出 `✓ --reproduce 通过（两件产物字节相同）`；复查用 `--verify-committed` ⇒ `✓ --verify-committed 通过（零写盘）`）

**前置**：`h5py`（`trace.h5` 由脚本补，⛔ 不让 C++ 承担 HDF5）· `build/bin/cpptlm_sim` ·
**必须从仓根运行**（产物路径与声明源都按 CWD 解析）。缺任一项 ⇒ 脚本给出**可执行修复命令**后非零退出。

## 1. 涉及的文件

| 角色 | 路径 | 说明 |
|---|---|---|
| **用户协议声明** | `configs/cep/user/mesh_cap_ssp.json` | 3 态能力协议（`none`/`read_cap`/`write_cap` × `Cap`/`Grow`/`Prune`），**9 格全定义**，`source: user_defined` |
| **协议实例声明** | `configs/cep_instances/e2e.json` | `family: user-defined` + `protocol_version: user:mesh_cap_ssp` + `adapter: cohif_noc` |
| **生成模板** | `configs/cep_templates/ssp_e2e_mesh.template.json` | 6 模块骨架（`tg`/`w`/`home`/`nic_a`/`nic_b`/`fabric`）+ 1 个协议槽 |
| **生成物** | `configs/cep_ssp_e2e.json`(+`.provenance.json`) | ⛔ **不手改**；漂移由生成闸判红 |
| **入口脚本** | `scripts/cep/ssp_e2e_run.sh` | 三模式 + 前置检查 + 4 件套装配 |
| **断言集** | `scripts/test/cep_ssp_e2e_check.sh` | 4 件套 / 指标口径 / 档位 / 双向计数 |
| **洞检 CLI** | `build/bin/examples/cep_ssp_hole_check` | 全域逐格；红因 `SSPE2E-01..03` |

## 2. 换一份自己的协议（4 步 · **各自建文件**）

> ⚠️ **⛔ 不要改共享件**：`configs/cep_instances/e2e.json` 与 `configs/cep_templates/ssp_e2e_mesh.template.json`
> 是**入库证据链**的一环（`configs/cep_ssp_e2e.json` → 台账行的 `topology_config_sha256`）。照抄时**新建**自己的
> 三份文件、生成物也落到**自有路径**，否则 ctest `cep_ssp_e2e_verify` 与 append-only 台账会一起变红。

1. **声明**：`configs/cep/user/<my>.json`（`source: user_defined`；每个 event 挂 **14 核心锚**之一
   ⇒ 免 `architect_approval`；`basis_*` 四张表按维度填满）；
2. **实例**：`configs/cep_instances/<my>.json`（`family: user-defined` ·
   `protocol_version: user:<my-ssp-id>` · `adapter` 非空）；
3. **模板**：`configs/cep_templates/<my>.template.json`（骨架可复用 `ssp_e2e_mesh` 的 6 模块；
   `protocol_slots[*].instance` 指你第 2 步的实例；`ssp_capable_modules` 留空 —— 6 模块里没有吃
   `ssp_id` 的模块，写它们会触发 unknown-parameter）；
4. **生成 + 跑**（产物落**自有**路径）：

```bash
python3 tools/ssp_gen_topology.py \
  --template configs/cep_templates/<my>.template.json \
  --ssp-file configs/cep/user/<my>.json \
  --instance configs/cep_instances/<my>.json \
  --out configs/<my>_topo.json

build/bin/cpptlm_sim configs/<my>_topo.json --cycles 300 --experiment-dir /tmp/opencode/<my>-run
bash scripts/test/cep_ssp_e2e_check.sh /tmp/opencode/<my>-run --runtime
```

> ⚠️ **两个「实例」面不是同一面**：`include/tlm_legacy/cep/protocol_instances.json` 是 **ArchForge 的逐字段派生副本**
> （冻结 / 对齐闸保护，⛔ 别手改）；`configs/cep_instances/*.json` 是本仓的**独立声明源**（用户自定义实例落这里）。

## 3. 产物长什么样

`experimental/run-2026-11-29-ssp-e2e/` 内 4 件：

| 文件 | 产出者 | 入库 |
|---|---|---|
| `simulation_config.json` | **仿真器**（`cpptlm_sim --experiment-dir`） | ✅ |
| `metrics.json` | **仿真器** | ✅ |
| `trace.h5` | 脚本（`h5py` · `grain=run-summary`） | ⛔ `.gitignore` |
| `report.html` | `tools/render_report.py` | ⛔ `.gitignore` |

⚠️ 因此「入库的 4 件套」实际是 **2 件 + 运行期 2 件** ⇒ 引用时不得说「4 件套已入库」。

`metrics.json` 的关键面（实测）：

```json
{
  "total_cycles": 300,
  "protocol_path_msgs": 14,
  "observation_keys": { "protocol_path_msgs_by_direction": { "requests_consumed": 7, "net_completions_in": 7 } },
  "_measured": ["total_cycles", "protocol_path_msgs"],
  "total_transactions": "not-collected",
  "transactions_per_cycle": "not-collected"
}
```

## 4. ⛔ 表述纪律（引用本示例时必须一并带上）

- ✅ 可说：「**SSP 驱动的生成** + 拓扑级 E2E 一条命令」「协议路径**双向**计数 > 0」
  「声明面**全域**无洞」「4 件套齐备」
- ⛔ 不得说：「协议语义已验证」「时序已建」「支持任意协议」「即插即用」
  「本仓是拓扑设计真源」「生成了插件代码」「闭合了仿真回环」
- ⛔ `total_transactions` / `transactions_per_cycle` 是 **`not-collected`**（本装置无该采集链路）
  ⇒ ⛔ 不得用 `protocol_path_msgs`（**消息级**）冒充「完成事务总数」。
- ⛔ `verification_scope` 里的限定语必须随引用重复（无 participating SSP 引擎的 run 为
  「运行期无 SSP 消费」；有引擎的 L3 run 为「SSP 在运行期被消费（档 0）」）—— 否则读者会误以为
  「跑了就证明协议对」。

## 5. 相关

`openspec/changes/archive/2026-11-28-cep-ssp-config-surface/`（声明面四形态）·
`openspec/changes/archive/2026-11-27-cep-topology-synthesis/`（生成器）·
`docs/adr/ADR-CEP-24-user-defined-ssp-declaration.md`（决策 4 / 6 / 6.1）·
`docs/adr/ADR-CEP-20-topology-ic3-evidence-strength.md`（档位词真源）·
`docs/guide/cep-usage.md`（CEP 工具总览）

## 6. L3 生产接线（`cep-ssp-l3-wiring` · SYN-4 的 S1）

> 承接 §4 的边界：本指南 §0~§5 描述的 E2E 里 **SSP 只在生成期起作用**（运行期零消费者）。
> §6 起补上**运行期消费**的机制侧 —— ⛔ 但仍不改变「档 0」与「不承诺语义」。

**三条命令**（须在**仓根**运行）：

```bash
./build.sh                                              # ① 构建
bash scripts/cep/ssp_l3_run.sh --run                    # ② 生成 → 洞检 → 仿真器 → 4 件套 → 断言
bash scripts/cep/ssp_l3_run.sh --reproduce              # ③ scratch 重跑 + 字节比对
```

**期望输出摘要**（`--run`）：

```
  ✓ 生成可重放且入库件未漂移（拓扑 + provenance）
  ✓ 洞检：全域逐格无洞（states × events 全定义）
  ✓ 注入成立 + 四类出口逐类可分 + repo-derived 零回归
  ✓ 装配闸 PASS（mounted=mesh_cap）
  ✓ 4 件套 + 档位字段 + protocol_path_msgs > 0 + judgeability 四键一致
  ✓ render_report --check
✓ --run 完成: experimental/run-2026-11-30-ssp-l3（4 件套 + 断言全绿）

# scratch 真实负控（洞命中 / flow 未声明各一，⛔ 不入库、零写盘）
bash scripts/cep/ssp_l3_run.sh --negative-control
```

**接线怎么成立**：引擎 `params.ssp_id` / `params.event_map_ref` 由装配方在**桥绑定步**消费 ——
仅当**桥实例的 `protocol_version`** 形态为 `user:<ssp-id>` 时注入（⛔ 不是「`params.ssp_id` 非空」），
且引擎的 `ssp_id` 必须与该 `<ssp-id>` 一致 ⇒ 不一致 **fail-closed 装配期红**。
user 事件映射落 `configs/cep_event_maps/user/<ssp-id>.events.json`（免授权区）。

**四类出口**（引擎侧，两两不重合）：`not_injected`（接线错误 · 判红）/ `flow_undeclared`
（声明面事实 · 计不可判）/ `empty_sequence`（合法 no-op）/ `out_of_scope`（不在 L3 作用域 · 不红但可观测）。

**边界（⛔ 引用本节必须一并带上）**

- ⛔ **不宣称「L3 已达成」** —— per `ADR-CEP-24` SU#9 的三条准入条件，机器面已由
  S2 `cep-ssp-l3-judgeability` 上抛 `judgeability` 四键；V-24-20 ②③ 仍属文档层人工评审项。
- ⛔ **不升档**（仍档 0）· ⛔ 不证协议语义 / 时序 / 兼容性。
- ⛔ 本装置只覆盖 **user-defined** SSP（`F6 作用域 = (b)`）⇒ 既有 6 协议与 repo-derived SSP **零行为变更**。
