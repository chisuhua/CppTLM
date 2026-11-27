# design: cep-topology-synthesis —— 引擎壳 + 声明式事件映射 + 生成模板与生成器

> **输入**：proposal.md（AC-1~AC-9）· `.rddf/reviews/cep-ssp-pipeline-rulings.md` **v2**（`SYN-D2`）· objective §4.2
> **性质**：实施设计（how）。⛔ 不复述 AC；⛔ 不改任何 ADR 结论。
> **v2（2026-11-27）**：经 metis 1 轮 —— 修正 8 处（详见 §D-0 处置表）。
> **范围**：本 change **零冻结面**；archive 时新增 main spec 才触发五步链。

---

## D-0 metis 1 轮处置（**落盘载体**）

| # | metis finding（**architect/builder 已逐条实测复核**）| 处置 |
|:--:|---|---|
| 1 | ⚠️ **AC-6 与上游裁决 §① #9 / V-D1-5 直接冲突**（裁决要求「生成物落顶层 + 登记 C6」，本设计却写「不污染 `configs/`」）| ✅ 已改：AC-6 = **落顶层 `configs/cep_<name>.json` + 登记 `CPPTLM_CEP_VALIDATION_CONFIGS`**；D-6 同步 |
| 2 | ⭐ **`cur_state_` 单状态是错的** —— MESIF 是**按地址**（`state_of(addr)` / `lines_`，`mesif_protocol_engine.hh:372,556`）| ✅ D-1.2：改 `std::map<std::uint64_t, std::string>` + **初始态 = `states[0]`**（显式定义）|
| 3 | ⭐ **`REGISTER_MODULE` 是事实错误** —— 应为 `REGISTER_CHSTREAM_BIDIRECTIONAL_NAMED`；且**模板类不能注册** ⇒ 需**非模板 N=2 外壳**（照 `CohIfNullProtocolEngine`）| ✅ D-1.3 已改；affected_areas 补 `include/chstream_register.hh` |
| 4 | ⭐ **新增 `*_protocol_engine.hh` 撞硬白名单**（`cep_engine_capabilities_check.sh` 期望**恰 6 个**，逐字「出现新引擎即红」）| ✅ D-6：白名单 **6 → 7** + 注释同步；AC-8 点名 |
| 5 | ⭐ **`configs/cep/templates` 排除表 = 假前提**（`config_type_registration_check.sh` 只 `collect(data.get("modules"))` 顶层，模板的 modules 在 `skeleton.modules`）| ✅ 删除该任务；**真正的闸**是 C6（生成物落顶层时）⇒ 见 #1 |
| 6 | **`fillable` 自证/空转** | ✅ AC-4 改为**双向相等** + 「删一条 ⇒ 该字段生成必失败」反向判据 |
| 7 | ⭐ **`_provenance` 内嵌产物 ⇒ 若记路径则破坏幂等** | ✅ 改**旁挂** `<out>.provenance.json` + 路径规范化/摘要 |
| 8 | ⭐ **`configs/cep/templates/` 与 SYN-1 裁决冲突**（`configs/cep/` 只认 `std/`+`user/`）| ✅ 落点改 **`configs/cep_templates/`** |
| 9 | **`*` + 优先级 = 准 DSL**（撞 `ADR-CEP-24` 决策 1.3）| ✅ D-2：**取消 `*` 与优先级**，判别键改**载荷域全组合** ⇒ 无默认分支的**全函数查表** |
| 10 | **`snoop_resp` 的 `hit`/`dirty`/`*` 覆盖不封闭且漏第三维 `line_state`** | ✅ `snoop_resp` 键 = `hit(2) × dirty(2) × line_state(5)` = **20** |
| 11 | **`[SSPENG-0N]` 无发生点**（仿真里不能「退出进程」）| ✅ 增 `check_event_map()` + `check_ssp_document()` 注入后调用 ⇒ `ready()==false` + 固定码 |
| 12 | **AC-2 三项不可机判**（10 条纯虚由编译器保证 / 「激活」是基类行为 / 注释不可判）| ✅ AC-2 改三层可判（`static_assert` / 非激活流计数器+状态不变 / 激活流各一条状态变化）|
| 13 | **`fillable` 路径与真实 params 名不一致**（`perm_projection`/`event_map` 在工程里不存在）| ✅ D-3 改真实键名（见该节）|
| 14 | **`--instance` 可选 ↔ provenance ↔ `[GEN-03]` 互相拆台** | ✅ D-4 钉死三态语义（省略 ⇒ 实例来自 `protocol_instances.json`；给 ⇒ provenance 记 `instance`）|
| 15 | **`event_map` 与 SSP 事件自带 `flow` 无交叉校验** | ✅ 新增 **`[SSPENG-05]`** |
| 16 | **D-2 示例的 `clean`/`forward` 映射写错**（MESIF 里二者都映射 `SnpShared`）+ 示例实例 id `acme_4` 不存在 | ✅ 示例改真实映射 + 真实实例 `mesif` |
| 17 | **`Perm` 含 `NONE`，且 MESIF 对 `perm==NONE` 产出非空事件** ⇒ 「`none` 通常无事件」是错的 | ✅ 键表含 `none` 且必须可映射 |
| 18 | **`bridge_id` 从哪来**（真实装配要它，IAG-07 判唯一）| ✅ D-3/D-4：**按槽序自增**，provenance 记 `template` |
| 19 | **`--check` 遇文件不存在未定义**；空 flow / `fillable: {}` 未定义 | ✅ 各给固定码 `[GEN-06]` / `[SSPENG-01]` / `[GEN-05]` |
| 20 | **tasks 顺序**（T2b 的负控依赖 T2a 的引擎）| ✅ 重排：**T2b（map 形态 + `check_event_map`）→ T2a（引擎）** |
| 21 | **AC-8 漏点名两条实测红** | ✅ 点名 `cep_engine_capabilities_check` / `cep_hop_timing_capabilities_check` |
| 22 | **AC-9 无载体** | ✅ 字面扫描（照 `cep_ssp_check.sh` 措辞禁令同型）|
| 23 | ⭐ **引擎不解析 JSON 是既有纪律**（builder 自查 · `tilelink_protocol_engine.hh:37` 逐字）| ✅ D-1.2 改**注入式** `set_ssp_tables(doc, event_map)`；⛔ 引擎不读文件 |
| 24 | **用户「生成插件」的真指标 = 加协议不用改 C++** —— 本 change 未兑现（新增 SSP 仍须改冻结件 + `architect_approval`）| ✅ proposal §Impact 边界 2 已**显式写明**：通道 = SYN-1，本 change 只用已登记 SSP |
| 25 | **「模板」会被读成规模参数化** | ✅ proposal §Impact 边界 3 + Out of Scope 6 已**显式否定** |

---

## D-1 引擎壳

### D-1.1 为什么是「壳 + 表」

| 事实 | 结论 |
|---|---|
| 10 条纯虚（6 条响应流）| 必须全部实现（类型系统保证）|
| `AnchorInfo` 无判别列 · `Perm(4)×SnoopType(3)` 装不下 14 锚 | `anchor → 回调` **不可推导** |
| MESIF `E-3`（只记账）· `E-4`（一回调 ⇒ 两事件）| 值须支持**空**与**序列** |

⇒ 形态 = **1 个引擎类型 + 1 张映射表**（⛔ 不生成 `.hh`）。

### D-1.2 结构与状态

```cpp
// 非模板 N=2 外壳（照 CohIfNullProtocolEngine 先例；⛔ 模板类不能注册）
class SspDrivenProtocolEngine : public ProtocolEngineBase<2> {
  // 注入式（⛔ 引擎不读文件 —— 既有纪律，tilelink_protocol_engine.hh:37）
  bool set_ssp_tables(const nlohmann::json& ssp_doc, const nlohmann::json& event_map);
  bool ready() const;
  // 状态：**按地址**（MESIF 实证：state_of(addr) / lines_）
  std::map<std::uint64_t, std::string> state_;   // 缺省 ⇒ SSP 的 states[0]
  std::string ssp_id_;
  std::uint64_t violations_ = 0;
  std::array<std::uint64_t, 5> nonactive_calls_{};  // 5 条非激活流的**独立计数器**（AC-2 ②）
};
```

**`dispatch(flow, 判别键元组)` 语义（核心）**：

1. 在 `event_map_[ssp_id][flow]` 里按**载荷全组合**查键（D-2）⇒ 得 `事件名` / `[事件名…]` / `[]`
2. `[]` ⇒ 本次**不产生事件**（对应 `E-3`）
3. 键缺失 ⇒ **`ready()==false` + `[SSPENG-01]`**（⛔ 运行期猜；⚠️ 因仿真不能退出进程，校验在 `set_ssp_tables` 期一次到位）
4. 对序列逐事件：调 `ssp_interpreter::interpret_ssp(doc, ssp_id, state_[addr], {ev})` ⇒ `target_state` + `perm`
5. **洞命中**：`violations_++` 且状态**保持不变**，序列**继续**（对齐 `ADR-CEP-24` 决策 6.1：⛔ 不跳过 ⛔ 不 panic）
6. 每步 `perm` 投影即对外权限（4 值锁）

⚠️ **不复制状态机**：`ssp_interpreter` 是状态语义的**唯一实现**（⛔ 禁双实现）。

### D-1.3 注册与「5 条非激活流」

- 注册：`REGISTER_CHSTREAM_BIDIRECTIONAL_NAMED("SspDrivenProtocolEngine", tlm::cep::SspDrivenProtocolEngine, bundles::CohIfBundle, 2)`，注册点 = `include/chstream_register.hh`（与既有 6 引擎并列）。
- 激活面：**基类** `tick()` 按 `flow_id` 分派到 5 条跨边界流（`request`/`completion`/`snoop`/`snoop_resp`/`writeback`）—— ⚠️ **这是基类行为，不是本引擎的"属性"** ⇒ AC-2 改为「非激活流计数器 + 状态不变」与「激活流各一条状态变化」两层判据。
- 其余 5 条（`forward_data` / `back_invalidate` / `address_resolve` / `barrier` / `snoop_completion_ack`）：**记账计数 + 不改状态** + 注释说明为何（不跨 Stub↔PE 边界）。

---

## D-2 `event_map` 的声明形态（**纯数据 · 全函数查表**）

```json
{
  "schema": "cep-ssp-event-maps/v1",
  "maps": {
    "mesif_ssp": {
      "request":    { "read": "Rd", "unique": "RdUnique", "writeback": "Wr", "none": [] },
      "completion": { "read": [], "unique": ["RdUnique"], "writeback": ["RdUnique", "Wr"], "none": [] },
      "snoop":      { "invalidate": "SnpUnique", "clean": "SnpShared", "forward": "SnpShared" },
      "snoop_resp": { "hit0|dirty0|I": [], "hit1|dirty1|M": "EvictDirty" },
      "writeback":  { "dirty0": [], "dirty1": "EvictDirty" }
    }
  }
}
```

**判别键 = 该 flow 载荷域的全组合（无 `*` / 无优先级 / 无默认分支）**：

| flow | 载荷维度 | 键集（全组合）|
|---|---|---|
| `request` | `perm` ∈ {none, read, unique, writeback} | **4** |
| `completion` | `perm`（同上）| **4** |
| `snoop` | `snoop_type` ∈ {invalidate, clean, forward} | **3** |
| `snoop_resp` | `hit`(2) × `dirty`(2) × `line_state`(5: NONE/I/S/E/M) | **20** |
| `writeback` | `dirty`(2) | **2** |

**规则**：

1. **键集 == 载荷域**（由 `check_event_map()` 逐 flow 比对）⇒ 无需默认分支 ⇒ **不是 DSL**（撞 `ADR-CEP-24` 决策 1.3 的唯一自清路径）。
2. 值 ∈ {`"事件名"`, `["事件名"…]`, `[]`}；⛔ 不允许 `<flow>` 全空（至少一个键产生非空事件 ⇒ 否则 `[SSPENG-01]`）。
3. **私有事件**（SSP 里 `anchor` 为空）**必须**被显式引用 ⇒ 否则 `[SSPENG-02]`。
4. `Cap`/`Grow`/`Prune`/`Report`（`flow == nullptr` 的本地权限转移）⛔ **不要求**出现（由 perm 投影承担）。
5. 引用了 SSP 中**不存在**的事件 ⇒ `[SSPENG-03]`；未登记的 `ssp_id` ⇒ `[SSPENG-04]`。
6. ⭐ **`[SSPENG-05]`**：事件在 SSP 里**自带 `flow`** 且与 `event_map` 所在 flow **不符** ⇒ 红（防「把 `flow=snoop` 的事件写进 `request`」）。
7. **诞生即不冻结**（同 `perm_upgrades.json` · `ADR-CEP-12` SU 2026-11-26 裁决①）。
8. ⚠️ **示例已按 MESIF 真实映射修正**（`clean`/`forward` → `SnpShared`；`perm=none` 可映射且 MESIF 会产出非空事件）—— 照抄错表示例会直接产生错行为。

---

## D-3 生成模板（`configs/cep_templates/*.template.json`）

```json
{
  "name": "minimal_ssp_soc",
  "skeleton": { "modules": [ … ], "connections": [ … ] },
  "protocol_slots": [ { "bridge": "cohif_noc", "instance": "mesif", "modules": ["ep0", "ep1"] } ],
  "fillable": {
    "protocol_slots[*].bridge_id": "template",
    "protocol_slots[*].instance": "instance",
    "modules[*].params.ssp_id": "ssp",
    "modules[*].params.event_map_ref": "ssp"
  }
}
```

| 块 | 语义 |
|---|---|
| `skeleton` | 拓扑骨架（modules + connections；⛔ 不含协议绑定）—— ⚠️ **是常量骨架，不是规模参数化**（见 proposal Impact 边界 3）|
| `protocol_slots` | 协议绑定槽；`bridge_id` **按槽序自增**（真源 = 本模板，provenance 记 `template`）|
| `fillable` | ⭐ **允许生成器填的字段白名单**（路径模式 → 来源 ∈ {`ssp`, `instance`, `template`}），键集 **必须 == 生成器的写操作集合** |

**越权拒绝**：模板要填 `fillable` 之外的字段 ⇒ `[GEN-04]`；`fillable` 为空对象 ⇒ `[GEN-05]`（有 `protocol_slots` 却什么都不许填 = 自相矛盾）。
**反向判据**：从 `fillable` 删一条 ⇒ 该字段的生成**必失败**（⇒ `fillable` ⛔ 不是自证字段）。
⚠️ **路径名必须真实**：`ssp_id` / `event_map_ref` 是引擎真实 `params` 名（⛔ 不用 `perm_projection` / `event_map` 这类工程里不存在的键）。
⚠️ **落点**：`configs/cep_templates/`（⛔ 不落 `configs/cep/` —— SYN-1 裁决规则 1/8：该目录只认 `std/`+`user/`）。

---

## D-4 生成器（`tools/ssp_gen_topology.py`）

```
ssp_gen_topology.py --ssp-file <p> --template <t> [--instance <p>] --out <p> [--check]
```

| 行为 | 判据 |
|---|---|
| **幂等** | 同输入两次 ⇒ 输出**字节相同** |
| **`--check`** | **只读内存比对、零写盘**；输出文件不存在 ⇒ `[GEN-06]` |
| **越权拒绝** | 填 `fillable` 之外 ⇒ `[GEN-04]` |
| **fail-closed** | `[GEN-01]` 缺块（`skeleton`/`protocol_slots`/`fillable`）· `[GEN-02]` `ssp_id` 不在 `--ssp-file` · `[GEN-03]` 实例不在声明源 · `[GEN-05]` 非法来源 / 空 `fillable` |
| **原子写** | `os.replace(tmp, out)` |
| **provenance** | 旁挂 `<out>.provenance.json`（⛔ 不内嵌 ⇒ 保幂等）；键集 == 写操作集合；路径键**规范化或摘要**（⛔ 记 CWD 绝对路径）|

**`--instance` 三态语义（钉死）**：
- **省略** ⇒ 实例 id 直接取自**生成物**（与 `[IAG-02]` 同真源 = `protocol_instances.json` 的 id 集合），provenance 记 `template`；
- **给出** ⇒ 必须能在该声明源里找到（否则 `[GEN-03]`），provenance 记 `instance`；
- ⇒ `[GEN-03]` 在**两种情形**下都能触发（⛔ 不得空真）。

**红因签名固定** `[GEN-01..06]`（⛔ 不依赖「rc≠0」当唯一信号）。

---

## D-5 负控（判别力见证）

1. **换 SSP ⇒ SSP 来源字段必变**（⛔ 幂等不能证明）
2. **缺块 / 未声明 SSP / 未声明实例 ⇒ 非零退出 + 固定码**
3. **越权字段 ⇒ `[GEN-04]`**
4. **从 `fillable` 删一条 ⇒ 该字段生成失败**
5. **幂等**（两次字节相同）
6. **`--check` 零写盘**（比对前后目录 mtime/文件集不变）

---

## D-6 冻结面、闸与计数

| 面 | 影响 |
|---|---|
| M1 冻结集 | **零影响**（新件 born-unfrozen；`tools/ssp_gen_topology.py` 不在 3 个枚举件内）|
| ⚠️ `cep_engine_capabilities_check.sh` | **会红**（「恰 6 个引擎头」）⇒ 白名单 **6 → 7** + 注释同步（逐字纪律：「出现新引擎即红」）|
| ⚠️ `cep_hop_timing_capabilities_check.sh` | 对每个 `*_protocol_engine.hh` 扫 hop/latency token ⇒ 新头**零此类 token** |
| ⚠️ `cep_iag_gate_reconcile_check.sh` 的 **C6** | 生成物落 `configs/cep_<name>.json` 顶层 ⇒ **登记 `CPPTLM_CEP_VALIDATION_CONFIGS`**（`CMakeLists.txt`）|
| `test_cep_*.cc` +1 | 若命名 `test_cep_*` ⇒ 登记册「CEP 测试」行同步 |
| main spec | **archive 时**新增 ⇒ `openspec/specs/cep-*/spec.md` glob ⇒ 一次五步链 |

---

## D-7 表述纪律（⛔ 随产物传播）

⛔ 「生成了插件代码」·「可替代 6 个手写引擎」·「协议语义已验证」·「时序已建」·「本仓是拓扑设计真源」·「**本 change 闭合了仿真回环**」。
✅ 可说：「引擎由 SSP 表驱动」「生成物通过装配闸」「`event_map` 是纯数据查表（不是 DSL）」。

---

## D-8 与既有件的关系

| 件 | 关系 |
|---|---|
| `ssp_loader.hh`（E1~E16） | 引擎在 `set_ssp_tables` 内**调用** `check_ssp_document()`（⛔ 不重复实现校验）|
| `ssp_interpreter.hh` | 引擎**调用**它推进状态（状态语义唯一实现）|
| `instance_assembly_gate.hh` | ⛔ 不改；生成物须过 `[IAG-01]~[IAG-10]` |
| 6 个手写引擎 | ⛔ 不改；新引擎是**新增类型** |
| `CohIfBundle` | ⛔ 不改（`BUNDLE_FIELD_WIDTH` 锁定）|
