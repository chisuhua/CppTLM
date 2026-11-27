# verify: `cep-topology-synthesis` —— SYN-2 实施验收（AC 9/9）

> **验收对象**：change `cep-topology-synthesis`（objective `obj-cep-ssp-driven-pipeline` §4.2 · 台账 Entry #564 授权）
> **验收时间**：2026-11-27 · **执行角色**：verifier（`rdd-verifier` skill **分流条件②不满足** ⇒ **本地验收**，理由见 §0）
> **实施 commit 区间**：`15aa504c`（P1 骨架）→ `89d8af93`（T2b）→ `3367eb19`（T2a）→ `3ad6686e`（T2c/T2d/T2e）→ `9a80b63c`（T2f）
> **⚠️ 本报告只出证据与判决**，⛔ 不修改实现代码（角色边界）。

---

## §0 分流判定（为什么走本地验收而非 `rdd-verifier` skill）

| 条件 | 结果 |
|---|---|
| ① `openspec/changes/<name>/` 存在 + `proposal.md` 有 `## 验收标准` | ✅（9 条 AC）|
| ② rdd-builder P3 archive gate 触发（`iteration.json` 的 `status ∈ {in_worktree, completed}` + `tasks_done == tasks_total > 0`）| ❌ **`iteration.json` 无该 change 条目** ⇒ `rddf rdd-verify --dry-run` 明确报：`task-complete change(s) whose disk status is neither in_worktree nor completed: cep-topology-synthesis` |
| ③ `skill` 可加载 `rdd-verifier` | ✅ |

⇒ 条件②不满足 ⇒ **本地验收**。任务完成度以**权威源** `tasks.md` 判定：**39/39（0 未勾）**。

⚠️ **投影缺口（须在 archive 前补）**：`iteration.json` 无该 change 条目 ⇒ **P3 归档门会阻塞**（与批② `cep-ssp-batch2` 同型教训）。⛔ 本报告不代写（`iteration.json` 由 `rddf` CLI 单写）；须由 builder 在 archive 前用 `skills._lib.iteration.store` 补登记。

---

## §1 判据来源（优先级 1 → 4）

1. **用户本次明确指令**：objective §4.2 的 SYN-2 范围（引擎 + 模板 + 生成器；⛔ 不闭合仿真回环）；
   architect 裁决 `.rddf/reviews/cep-ssp-pipeline-rulings.md` **v2**（`SYN-D2`）。
2. **`openspec/changes/cep-topology-synthesis/proposal.md` 的 `## 验收标准`**：**AC-1 ~ AC-9**（9 条）。
3. 本 change 的 6 个 commit 承诺的行为。
4. `ADR-CEP-18` 决策 4（SSP → 插件）· `ADR-CEP-24` 决策 1.3（无 DSL）· `ADR-CEP-12` 裁决①（派生副本）· `ADR-CEP-00` 决策 1（权威分层）。

---

## §2 逐条判定（**9/9 PASS** · 每条 ≥1 条工具证据）

| AC | 判定 | 证据（命令 + 输出摘要）|
|:--:|---|---|
| **AC-1** 引擎数据驱动（改一格 ⇒ 行为变；同输入两次同结果）| **PASS** | `./build/bin/cpptlm_tests "[cep][ssp][engine]"` ⇒ **32 assertions / 8 cases**；其中用例 `AC-1 两份只差一格 ⇒ 目标态不同；同文档两次 ⇒ 相同`（`test/test_cep_ssp_driven_engine.cc`）：文档 A ⇒ `S1`、文档 B ⇒ `S2`（**只差一格**），同文档两次相等；⚠️ 用**内存内**声明，⛔ 未改冻结的 `ssps.json` |
| **AC-2** 10 条纯虚 · 三层可判 | **PASS** | ① `static_assert(!std::is_abstract_v<...>)` 在 `test_cep_ssp_driven_engine.cc:149`（编译期）；② 用例 `AC-2 ② 五条非激活流只计数、任何地址状态不变`：5 个计数器各 `==1` 且 `state_of(0xE)` 保持 `S1`；③ 用例 `AC-2 ③ 五条激活流各自驱动状态变化`：`request→S1` / `completion→S2` / `snoop→S3` / `snoop_resp→S4` / `writeback→S5` |
| **AC-3** 映射纯数据（键集 == 载荷域 · 无通配符）+ 校验入口 | **PASS** | `[cep][ssp][event-map]` ⇒ **30 assertions / 11 cases**；用例断言 `payload_keys` 为 **4/4/3/20/2**（`snoop_resp` = `hit`2×`dirty`2×`line_state`5 = 20，含键形 `hit1\|dirty0\|S`）；5 个固定码均有独立用例（`SSPENG-01` ×8 / `02` ×2 / `03` ×2 / `04` ×2 / `05` ×2 处引用）；`check_event_map()` 为唯一校验入口，引擎在 `set_ssp_tables()` 注入后调用，失败 ⇒ `ready()==false` |
| **AC-4** `fillable` 双向行为判据 | **PASS** | `bash test/test_cep_ssp_gen_topology.sh`：**G9a** 删一条 `fillable` ⇒ `[GEN-05]` 生成失败；**G9b** 空对象 ⇒ `[GEN-05]`；**G9c** 来源非法 ⇒ `[GEN-05]`；**G11** provenance 的 `writes` 键集 == `fillable` 键集 |
| **AC-5** 幂等（必要不充分）+ 两条反向 + `--check` 零写 | **PASS** | 同上：**G2** 两次字节相同；**G4** 换 SSP ⇒ `params.ssp_id` 必变（判别力）；**G5~G7** 缺块/未声明 SSP/未声明实例 ⇒ `[GEN-01/02/03]` 且 rc≠0；**G3** `--check` 通过且**目录指纹不变**（零写盘）；**G10a/b** 缺文件 / 内容不一致 ⇒ `[GEN-06]` |
| **AC-6** 生成物落顶层 + 登记 C6 + 过 IAG + 过类型注册闸 | **PASS** | `configs/cep_ssp_soc_minimal.json` 在**顶层**（1023 B）；`grep -c cep_ssp_soc_minimal scripts/CMakeLists.txt` = **2**（`CPPTLM_CEP_VALIDATION_CONFIGS` 登记）；`cep_iag_gate_reconcile_check.sh` ⇒ **14 项全绿**（含 C6）；`./build/bin/examples/cep_instance_assembly_gate configs/cep_ssp_soc_minimal.json` ⇒ **PASS**（`mounted=mesif` · 0 error）；`config_type_registration_check.sh` ⇒ **rc=0** |
| **AC-7** provenance 可判 | **PASS** | 旁挂 `configs/cep_ssp_soc_minimal.json.provenance.json`（`schema = cep-ssp-topology-provenance/v1`）；`writes` = 4 键（与 `fillable` 相等）；**含 `/workspace` 绝对路径 = False**（路径规范化生效）|
| **AC-8** 零回归 + **点名 4 条** | **PASS** | `[cep]` ⇒ **624 cases / 14086 assertions**；`ctest -j4` ⇒ **213/213**；`scripts/test/cep_*.sh` ⇒ **58/58**；点名：`cep_engine_capabilities_check`（白名单 6→7）· `cep_hop_timing_capabilities_check`（新头零 token）· `cep_freeze_check`（无参 rc=0）· `cep_iag_gate_reconcile_check`（C6）—— **全 rc=0** |
| **AC-9** 表述纪律字面扫描 | **PASS** | **G14**（`test/test_cep_ssp_gen_topology.sh`）：只扫**产物文件**（引擎头 / 映射 / 模板 / 生成器 / 生成物 + provenance），排除**禁令语境行**（`⛔`/`不得`/`SHALL NOT`）⇒ **零禁词**；判别力自检：喂 3 条禁令样本 ⇒ 命中 3（正则非恒真）|

---

## §3 边界与错误路径（第 4 步）

| 类 | 证据 |
|---|---|
| **5 个映射红因**（`SSPENG-01..05`）| 各有独立用例（含 `SSPENG-05` 的 `flow` 不符）|
| **6 个生成器红因**（`GEN-01..06`）| G5~G10 逐条断言**签名命中**（⛔ 非只看 rc≠0）|
| **洞命中** | 用例：状态保持 `S0` + `violations()==1`（⛔ 不 panic ⛔ 不跳过）|
| **fail-closed 注入期** | 非法 SSP ⇒ `error_code()=="E6"`；非法映射 ⇒ `"SSPENG-01"`；未登记 `ssp_id` ⇒ `"SSPENG-04"`（**注入期**判定，⛔ 不留到运行期）|
| **资源释放** | 生成器写盘 = 临时文件 + `os.replace`（`try/finally` 清理残留）；测试引擎以 `unique_ptr` 持有（SimObject 不可拷贝）|
| **空白/极端输入** | 空 `maps`（出厂态）合法；`fillable` 空对象 ⇒ 红；模板缺块 ⇒ 红 |

---

## §4 遗留清扫复核（第 5 步）

| 检查项 | 结果 |
|---|---|
| TODO / FIXME / HACK（本 change 的 6 个代码/测试件）| **0** |
| `.disabled` 文件 | **0** |
| 被 skip 的测试（`[!mayfail]` / `SKIP()`）| **0** |
| 临时调试输出（`printf` / `DEBUG` / `console.log`）| **0**（`test_cep_ssp_gen_topology.sh` 的唯一命中是 `mktemp` 的 `XXXXXX` 模板 ⇒ **假阳**）|
| tasks 未勾项 | **0**（39/39）|
| 冻结面 | `artifact_count = 101` **不变** · `globs = 26` · 无参 `rc=0` ⇒ **零冻结面**（4 个新件经显式核对**均不在册**）|

---

## §5 ⚠️ 两条必须随引用传播的**边界**（⛔ 不得读成「已完整可用」）

1. **引擎的可用性只用「合成声明」证明**：出厂的 `include/tlm/cep/ssp_event_maps.json` 是**空表**（`maps: {}`）⇒ `set_ssp_tables(shipped_doc, shipped_map, "mesif_ssp")` **必然**返回 `ready()==false`（`[SSPENG-01]`：`event_map` 未登记该 `ssp_id`）⇒ **出厂状态下驱动不了任何 SSP**。
   **实测证据**（临时探针 `/tmp/opencode/probe_shipped_map.cc`，只读仓；`g++ -std=c++17 -I include -I include/core -I external/json`）：
   `set_ssp_tables(shipped_ssps, shipped_event_maps, "mesif_ssp")` ⇒
   `ok=0 · ready=0 · error_code=SSPENG-01 · detail=event_map 未登记该 ssp_id: mesif_ssp`（exit=3）。
   ⇒ 与 `design.md` 一致（真值须来自手写引擎 dispatch 的**逐条转写**，属 **SYN-3**）；但 ⛔ **不得**把本 change 读成「引擎开箱可用」。
2. **「5 条非激活流」的判据是「计数器 + 状态不变」** —— 它们在本 change 是**空实现**（⛔ 不跨 Stub↔PE 边界）⇒ 该判据**不等于**「这 5 条流的语义已实现」。⛔ 不得把 AC-2 读成「10 流语义完整」。

**另有两项已登记的后续项**（不属本 change，⛔ 不得当作缺口）：
- **新增 SSP 的通道** = SYN-1（`configs/cep/user/`）—— 本 change 只用已登记 SSP；
- **端到端仿真回环** = SYN-3（一条命令 + 4 件套 + `protocol_path_msgs` + user-defined 实例）。

---

## §6 失败项与路由

**无失败项。** 唯一须在 **archive 前**处置的是 §0 的**投影缺口**（`iteration.json` 无条目 ⇒ P3 归档门阻塞）⇒ 路由：**builder**（用 `skills._lib.iteration.store` 补登记，同 `cep-ssp-batch2` 先例），⛔ 不在本报告内代做。

---

## §7 已用轮次

- 本 change 的 verifier 轮次：**1**（首轮 9/9 PASS，无重试）
- 分流：`rdd-verifier` skill **未启用**（条件②不满足）⇒ 本地验收，**不计 skill 的 3 轮额度**

---

## §8 结论

**AC 9/9 PASS** ⇒ `route = archive-ready`（**前置**：补 `iteration.json` 登记）。
⚠️ 归档时新 main spec `openspec/specs/cep-topology-synthesis/spec.md` 将命中 `openspec/specs/cep-*/spec.md` glob ⇒ **archive 阶段一次五步链**（须先落台账 Entry）。

**⛔ 表述纪律（交付后仍适用）**：✅ 可说「SSP 驱动的协议引擎 + 模板/生成器**链路已就位**（生成物过装配闸 + 幂等 + 越权拒绝 + 字段级 provenance）」；
⛔ 不得说「引擎开箱可用」（映射表出厂为空）·「可替代 6 个手写引擎」（表达力边界）·「协议语义已验证 / 时序已建」·「闭合了仿真回环」·「本仓是拓扑设计真源」·「生成了插件代码」。
