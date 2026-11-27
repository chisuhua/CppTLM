# tasks: cep-topology-synthesis

> **TDD 5 步纪律**：每项 = ① 先写**失败**的测试（红因签名固定）→ ② 最小实现 → ③ 绿 → ④ 重构（⛔ 不加未测逻辑）→ ⑤ 提交。
> ⛔ **不得**先写实现再补测试；⛔ 不得以「rc≠0」代替**红因签名命中**。
> **顺序**：`T2b`（map 形态 + 校验入口）**先于** `T2a`（引擎）—— 引擎的负控依赖 `[SSPENG-0N]` 的定义（metis #20）。

## T2b · 事件映射 `include/tlm/cep/ssp_event_maps.json` + `.schema.json`（**先做**）

- [x] ① 写失败测试：`event_map` 三形态（名 / 数组 / `[]`）；`[]` ⇒ **不产生事件**
- [x] ② schema：`maps.<ssp_id>.<flow>.<判别键>` 值 ∈ {string, array of string, empty array}
- [x] ③ **键集 == 载荷域全组合**：`request` 4 · `completion` 4 · `snoop` 3 · `snoop_resp` **20**（`hit(2)×dirty(2)×line_state(5)`）· `writeback` 2 ⇒ 缺一 ⇒ `[SSPENG-01]`
- [x] ④ `check_event_map()` 入口（注入后调用 · 失败 ⇒ `ready()==false`）+ 五个固定码：`[SSPENG-01..05]`
- [x] ⑤ `[SSPENG-05]`：事件自带 `flow` 与所在 flow 不符 ⇒ 红
- [x] ⑥ 负控：`[SSPENG-02]` 私有事件未映射 · `[SSPENG-03]` 引用不存在事件 · `[SSPENG-04]` 未登记 `ssp_id`
- [x] ⑦ 正控：`Cap`/`Grow`/`Prune`/`Report` **不要求**映射（⛔ 不红）
- [x] ⑧ ⛔ `<flow>` 全空 ⇒ `[SSPENG-01]`（防「合法沉默」与「忘配」不可区分）
- [x] ⑨ 头部声明 **诞生即不冻结**
- [x] ⑩ 示例按 **MESIF 真实映射**写（`clean`/`forward` → `SnpShared`；`perm=none` 可映射）

## T2a · 通用引擎壳 `include/tlm/cep/ssp_driven_protocol_engine.hh`

- [x] ① `static_assert(!std::is_abstract_v<SspDrivenProtocolEngine>)`（10 条纯虚全实现 ⇒ 类型系统保证）
- [x] ② **非模板 N=2 外壳**（照 `CohIfNullProtocolEngine`）· **注入式** `set_ssp_tables(doc, event_map)`（⛔ 引擎不读文件）
- [x] ③ **按地址**状态 `std::map<uint64_t, std::string>` · 初始态 = `states[0]`
- [x] ④ 5 条**非激活流**：独立计数器 + **状态不变**断言（AC-2 ②）
- [x] ⑤ 5 条**激活流**：各一条「按 `event_map` 变化」断言（AC-2 ③）
- [x] ⑥ **判别力**：两份**只差一格**的内存内 SSP ⇒ 目标态 A ≠ B（⛔ 不改冻结 `ssps.json`）
- [x] ⑦ 洞命中：违例 +1 · 状态不变 · 序列继续（⛔ 跳过 ⛔ panic）
- [x] ⑧ 注册：`REGISTER_CHSTREAM_BIDIRECTIONAL_NAMED(...)` 加入 `include/chstream_register.hh`
- [x] ⑨ ⚠️ `scripts/test/cep_engine_capabilities_check.sh` 白名单 **6 → 7** + 注释同步
- [x] ⑩ ⚠️ 新头**零** hop/latency token（`cep_hop_timing_capabilities_check.sh` 会扫）

## T2c · 生成模板 `configs/cep_templates/`

- [x] ① 三块结构 + 缺任一 ⇒ `[GEN-01]`
- [x] ② **≥1 个示例模板**（`minimal_ssp_soc.template.json`，实例用**真实** id `mesif`）
- [x] ③ `fillable` 路径用**真实** params 名（`ssp_id` / `event_map_ref`）
- [x] ④ `bridge_id` **按槽序自增**（provenance 记 `template`）
- [x] ⑤ 落点断言：⛔ 不在 `configs/cep/` 下（SYN-1 规则 1/8）

## T2d · 生成器 `tools/ssp_gen_topology.py`

- [x] ① 负控：`[GEN-01]` 缺块 · `[GEN-02]` SSP 未声明 · `[GEN-03]` 实例未声明（**两种 `--instance` 情形都要能触发**）· `[GEN-04]` 越权 · `[GEN-05]` 非法来源/空 `fillable` · `[GEN-06]` `--check` 文件不存在
- [x] ② `fillable` **双向相等**：键集 == 写操作集合；**删一条 ⇒ 该字段生成失败**
- [x] ③ **幂等**（两次字节相同）· ④ **换 SSP ⇒ 字段必变**
- [x] ⑤ `--check` **只读内存比对、零写盘**（前后文件集不变）
- [x] ⑥ 原子写 `os.replace`
- [x] ⑦ provenance **旁挂** `<out>.provenance.json`（键集 == 写操作集合；路径规范化/摘要）

## T2e · 生成物可用性

- [x] ① 生成物落 **`configs/cep_<name>.json` 顶层** + **登记 `CPPTLM_CEP_VALIDATION_CONFIGS`**（C6）
- [x] ② 通过装配闸 `[IAG-01]~[IAG-10]`（`run_instance_assembly_gate` PASS）

## T2f · 收口

- [x] ① `openspec validate cep-topology-synthesis --strict` rc=0
- [x] ② 全量回归：`[cep]` · `ctest` · `scripts/test/cep_*.sh` · `cep_freeze_check` 无参
- [x] ③ **点名复验 4 条**：`cep_engine_capabilities_check.sh`（6→7）· `cep_hop_timing_capabilities_check.sh`（新头零 token）· `cep_freeze_check.sh`（新 JSON **不**入冻结集）· `cep_iag_gate_reconcile_check.sh` 的 C6（生成物已登记）
- [x] ④ 计数面同步（`test_cep_*.cc` +1 ⇒ 登记册「CEP 测试」行）
- [x] ⑤ 遗留清扫：0 TODO / 0 临时日志 / 0 被 skip 的测试 / 0 未替换 mock
- [x] ⑥ 表述纪律**字面扫描**（照 `cep_ssp_check.sh` A-12b 同型：**只扫产物文件** = 引擎头 / `ssp_event_maps.json` / 模板 / 生成器 / 生成物；⛔ **不扫** change 文档 —— 它们**引用禁令原文**）：⛔「生成了插件代码」/「可替代 6 个手写引擎」/「协议语义已验证」/「本仓是拓扑设计真源」/「本 change 闭合了仿真回环」
