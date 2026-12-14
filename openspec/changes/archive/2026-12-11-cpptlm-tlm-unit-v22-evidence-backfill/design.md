# cpptlm-tlm-unit-v22-evidence-backfill — 设计（取证记录）

> 判据真源 = `docs/adr/ADR-X.22-tlm-unit-assembly-surface-contract.md` 的 V22-2 / V22-10 / V22-23。
> ⛔ 零实现改动：本 change 只加**测试**（`test/test_tlm_unit_json_assembly.cc`）+ 交接工件。
> 基线：`origin/main` → `5bacf2d9`。

## 1. V22-10（D3 禁令①）—— 两平面 same-link 双写

禁令①：同一条 link ⛔ 不得既出现在 L3（父 module entry 的 inline `connections`），又出现在 L2（`parent.exposed_label`）+ 外层 `connections`。

### 1.1 拓扑

| 平面 | 拓扑 | 承重守卫 | stderr 特征 |
|---|---|---|---|
| Packet | `outer`(PktShellUnit) 含 `mid`(PktLeafUnit) + `peer2`(PktPeerUnit)；L3 inline `mid.pkt_out ↔ peer2.pkt_in`；`outer` 暴露 `mid.pkt_out` = `MO`；外层 `outer.MO → peer.pkt_in` | `src/core/module_factory.cc:2019-2023`（Step 7c D7b `isBound`） | `TlmUnit Packet 端口已被绑定，拒绝静默覆盖既有 PortPair` + `source=inner-assembly` + `outer.MO -> peer.pkt_in` |
| 通用 ChStream | `outer`(ProbeChContainer, SimModule) 含 `box`(RouterTLM) + `peer2`(RouterTLM)；L3 inline `box.req_out[0] ↔ peer2.req_in[0]`；`outer` 暴露 `box.req_out[0]` = `BO`；外层 `outer.BO → peer.1` | `src/core/module_factory.cc:2170-2174`（Step 7c 暴露端口路径 `isBound`） | `暴露端口连接 'outer.BO -> peer.1' 的端口已被绑定，拒绝静默覆盖既有 PortPair` + `internal 已绑定(source=inner-assembly, peer=?)` |

**两条拓扑铁律（实测）**：

1. exposed 内部路径深度必须 = 1（`mid.pkt_out` / `box.req_out[0]`）⇒ 深度 > 1 会先撞 TlmUnit 单层上限硬错误（`:1969`）⇒ 那不是目标守卫。
2. 通用平面的外层对端**必须用数字索引**（`peer.1` = 其 `req_in`）；写成 `peer.req_in[0]` 会被「不是数字索引」提前拒绝（`:2087`）。

### 1.2 决定性变异（各平面**分别**执行）

| 变异 | 改动 | 结果 | 绑定 case 名 |
|---|---|---|---|
| M1 | `:2019` 的 `if (src_pkt->isBound() \|\| dst_pkt->isBound())` → `false && …` | **仅 Packet 平面用例红**；通用平面用例仍绿 | `V22-10: 同一 link 同时走 L3 与 L2+外层 ⇒ 硬错误（Packet 平面）` |
| M2 | `:1253` 的 B-9 守卫（`src_bound \|\| dst_bound`）→ `false && …` | **全绿**（3 例 10 assertions passed）⇒ B-9 **不承重**本场景 | —— |
| M2b | `:2170` 的 `internal_port->isBound() \|\| peer_stream_port->isBound()` → `false && …` | **仅通用平面用例红**（`r.ok` 变 true、stderr 为空 ⇒ 静默覆盖成功） | `V22-10: 同一 link 同时走 L3 与 L2+外层 ⇒ 硬错误（通用 ChStream 平面）` |

**M1 的补充观察**：关掉 `:2019` 后装配仍失败，但走的是**另一道防线**（`:2252` 的 `s_bind_guard`，消息为「`TlmUnit on_assembled 失败: outer : PortPair 创建时端口已被绑定（既有绑定 source=outer-exposed）`」）⇒ 本用例的断言（要求 `:2019` 的**具体文案**）正确地把红线绑在**第一道**守卫上。

**M2 的结论（对既有认知的更正）**：通用平面在**暴露端口路径建立绑定之后**才轮到 B-9，因此 L3+exposed 双写由 `:2170` 拦截，B-9（`:1250-1262`）对它不承重。改进提案 AC-1 ② 的「通用平面 `:1250-1262`」是**行号错误**，实际承重守卫 = `:2170-2174`（AC 文本的实质要求「对各自**实际**承重守卫的变异判红」仍满足）。

### 1.3 判据 AC-1 的 `processed_connections` 旁路

`:1246-1248` 对重复 `(src,dst)` 做 `DPRINTF` 后**跳过**（不 Error）。若拓扑恰好命中该旁路，`r.ok` 会为 true 而用例只断言 `!ok` 就会**假绿**。因此本用例强制断言**具体守卫文案** + `src_full -> dst_full` ⇒ 旁路命中时文案不可能出现 ⇒ 必须红。

## 2. V22-2（D1）—— 未准入夹具

### 2.1 夹具

`UnadmittedLeafUnit`（TlmUnit 派生，构造期 `mirrorExisting*` 注册 Packet 端口），**只**由用例内的 `ensure_v22_2_registered()`（仅 `registerModule`，⛔ 不调 `register_param_admitted`）登记 ⇒ 进程级准入表里**没有**该类型。

反恒真自证：用例首行 `REQUIRE_FALSE(cpptlm::is_param_admitted("UnadmittedLeafUnit"))`（准入表是 function-local static，可被同文件其它用例污染）⇒ 实测通过。

### 2.2 实测结果

| 拓扑 | 结果 |
|---|---|
| 未准入 + 有 `params` | `ok` + `pkt_out` 存在（`set_config` 被调用，但端口本就由构造期注册） |
| 未准入 + 无 `params` | `ok` + `pkt_out` 存在（`src/core/module_factory.cc:512-517`：未准入且无 `params` ⇒ **跳过** `set_config`） |
| 两者比较 | 相等 |

### 2.3 决定性变异 M3

把 `mirrorExisting*` 两行从构造函数**移入** `set_config` 覆写：

- 未准入 + 无 `params` ⇒ `set_config` **不被调用** ⇒ 端口缺失 ⇒ `"ok/0/no-pkt_out"` ⇒ **红**
- 未准入 + 有 `params` ⇒ `set_config` 被调用 ⇒ 端口存在 ⇒ `"ok/0/pkt_out"` ⇒ **绿**

实测失败断言：`REQUIRE( v22_2_port_probe(true) == v22_2_port_probe(false) )` → `"ok/0/pkt_out" == "ok/0/no-pkt_out"` ⇒ 差异**确由准入态驱动**（绑定的 case：`V22-2: 未准入夹具在无 params 拓扑下端口仍存在（变异：注册移入 set_config ⇒ 必红）`）。

### 2.4 AC-3（顺序依赖）

既有 `AC-1: 有 params / 无 params 的端口注册结果相同` 用例在用例体内临时准入 `ParamLeafUnit`，但**未**调 `ensure_registered()` ⇒ `[port-decl]` **单跑**时类型未注册 ⇒ 装配失败。修法 = 用例开头补 `ensure_registered();`。

## 3. V22-23（D5）—— parent 链变异载体

### 3.1 变异点与可观测断言

变异 = 移掉 `include/core/sim_module.hh:81` 的 `internal_factory->set_host(this);` ⇒ 内层 factory `host_ == nullptr` ⇒ `src/core/module_factory.cc:650-653` 不再 `host_->add_child(...)`。

可观测断言（3 条，绑定的 case：`V22-23: 变异去掉 set_host ⇒ 父链 / unitName / 层次 reset 必红`）：

1. `leaf->get_parent() == shell`
2. `leaf->unitName() == "shell.leaf"`
3. `shell->reset(ResetConfig(hier=true))` ⇒ `leaf->reset_count == 1`

（V22-23 的**行为回归**面 —— 既有配置 `configs/dgpu_board_v1.json` / `example_simmodule_nested_2level.json` / `..._3level_static.json` + `apu_soc`/cluster 系 —— 由 AC-7 ④ 的 10/10 `rc=0` 覆盖；本用例只补**决定性变异载体**。）

## 4. AC-5 —— `exclude` 顺序载体

实现顺序：`ambiguous_names` 判定（`:1073` / `:1096`）**早于** `filterExcluded`（`:1115-1116`）⇒ 歧义名即使写进连接的 `exclude` 列表，`group:` 命中时**仍硬错误**。

用例：两壳各含同名 leaf `dup` + 顶层 `groups: {"g": ["dup"]}` + 连接 `group:g → peer.pkt_in` 带 `exclude: ["dup"]` ⇒ 断言 `r.ok == false` 且 stderr 含 `命中跨层同名实例`。

⚠️ **待 architect 裁定**：该语义是**期望**（配置作者的 `exclude` 挡不住歧义硬错误 —— 因为歧义是结构性错误，不应被局部过滤"修好"）还是**缺陷**（`exclude` 应当先于歧义判定）。本 change 只提供判别力载体，不改语义。

## 5. 遗留与边界

- ⛔ 未改任何实现（`git diff -- src/ include/` 在每次变异后均已恢复为空）。
- ⛔ 未改 main spec / ADR / 判据文本：V22-10 / V22-2 / V22-23 的**回填**由 architect 完成（交接包 `.rddf/reviews/cpptlm-tlm-unit-v22-evidence-backfill-handoff.md`）。
- ⛔ 未做 V22-21（候选集）：归 `cpptlm-tlm-unit-b7-ambiguity-candidate-set`。

## 变更历史

| 版本 | 改动 | 来源 |
|---|---|---|
| v1.0 | 初稿：两平面拓扑 + 守卫定位 + 变异 M1/M2/M2b/M3/M4 + 反恒真自证 + `exclude` 载体 + 待裁定项 | `rdd-builder` P2 |
