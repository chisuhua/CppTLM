# TlmUnit 覆盖盘点遗留裁决与交办（2026-12-16 · architect）

> 性质：architect 裁决 / 治理回填记录（非 ADR / 非验收报告）
> 基线：`main @ 7c362158` · 盘点源：`.rddf/reviews/tlm-unit-test-coverage-audit.md`
> 审查：D3 裁决与 V24-8⑤ 口径经 oracle 咨询复核（判定 **APPROVE**，后台 session `ses_d8264b83effeSlMFDJOJR8cOnw`）；建议全部采纳并已落盘（见 §三）。

## 一、已完成的裁决与落盘

### 1. D3 范围裁决（doc16 §5，option ②）

**裁决**：采用 `docs/architecture/16-tlm-unit-subtopology-system-design.md` §5 的**处置②**，D3 显式拆分为 **D3-α / D3-β**：
- **D3-α（先行，可立项）**：蓝图基座统一（蓝图 schema / 校验 / 复制，V16-4 为其前置）+ 容器类迁移至蓝图基座；**不切换对外平面**（仍 ChStream）。不依赖 X.18 后续 ADR。D4 可并行，D5 依赖 D3-α。
- **D3-β（延期，不在当前 D3）**：外部平面转换（容器对外转 `TlmUnit` Packet 边界、多入向转发、单元自发事务边界语义）。前置 = 该子树 P5 叶子壳化完成 + X.18 后续 ADR（B-5 多入向 / D7 自发事务）+ 父链子树同批迁移或过渡态豁免登记。

**5 条过渡态豁免边界（已写入 doc16 §5）**：① 平面边界（豁免目标态，D3b 仍绝对禁止跨平面混接）；② 类型绊线边界（D3-β 前不得注册 L1 裸 ChStream 端口 / 不得新增直接属主为 TlmUnit 的多层 exposed / CepMeshInterconnect 带 latency 的 ChStream 边留在非 TlmUnit 路径）；③ 能力宣称边界（D3-α 完成 ≠ P6 ≠ 外部 Packet 契约）；④ 语义排除边界（多入向 / 自发事务仍不支持，不得引 P-6.2a/b 为已支持）；⑤ 时效与回滚边界（豁免按容器白名单 + 退出条件；回滚单位按父链子树）。

落盘：`docs/architecture/16-tlm-unit-subtopology-system-design.md` §5（裁决块）+ §6（两处「仅属 D3-β / 适用 D3-β」限定）。

### 2. ADR-X.24 V24-8⑤ 取证口径裁决

**裁决**：
1. **不新增公开 API**（不为测试暴露私有 `DGpuBoard::soc_` 或新增 `assembly_context()` accessor）。已有零 API 直测路径：`DGpuBoard::pcie_ep()` / `soc_noc_module()` + `SimModule::getInternalFactory().assembly_context()`（子工厂在 `src/core/module_factory.cc:501` 被注入 `soc_` 的 `ctx_`）。
2. **`DGpuSoc` 代理仅按 ◐ 机制级证据接受**（覆盖「`DGpuSoc` 未注入 ⇒ 自建根域」；与 `DGpuBoard::load_soc_config` 内 `make_unique<DGpuSoc>` 路径逐行同构），**⛔ 不得写成「DGpuBoard 多卡并存已完全取证」**。
3. **V24-8⑤ 仍未完全闭合**；未覆盖板级面：每卡独立 `eq_`、`board_cfg["modules"][0]` 解包与失败传播、`destroy()` 后重载、板级乱序销毁、ABI 多卡入口、未来外层工厂装配回归。
4. **闭环条件（交 builder，零 API 变更）**：在 `test/test_module_group_assembly_scope.cc` 补 `DGpuBoard` 直测 —— 两个 `DGpuBoard` 仅调 `load_soc_config`（不起 `init()` / 线程），断言两板 `pcie_ep()->getInternalFactory().assembly_context()` 非空且互异、同板 `pcie_ep()` 与另一可查 `SimModule` 子模块 `assembly_context()` 相等。

落盘：`docs/adr/ADR-X.24-module-group-assembly-scope.md` 2026-12-16 SU（追加；不改 Verification 文本 / Status）。

## 二、已完成 / 已终止的治理回填

| 项 | 动作 | 结果 |
|---|---|---|
| ADR-X.20 V-9 | 勾选 + 追加 2026-12-16 SU | `[x]`；记录 `[cep]` 666/14410、`[pcie]` 453/36777、`[dgpu_soc_timing]` 37/12024、`[e2e]` 159/7548、`--list-types` 65 行**条数对齐**（非逐字节 golden diff）、`[poc_ledger]` 6/205 |
| ADR-X.21 PPR-18 / Accepted 前置评估 | 追加 2026-12-16 SU | PPR-18 实现 `684feea6` + DC-B9/B9b/c/d 闭环；Verification 11/11 已勾；D2 `payload_type`（M5+M4）、V-3f、V-7/C1 均闭合；**前置已满足，但 Status 保持 Proposed，待 user 显式 Accept 裁决**；6 条既有残余限制逐条承接（Accepted ≠ 限制解除） |
| ADR-X.22 PPR-18 待办 | 追加 2026-12-16 SU | supersede 2026-12-11 SU 的「PPR-18 当前未满足」条；不改 D1~D8 / V22 / 既有残留 |
| doc17 V17-14 | 勾选 + 复核注 | 正文描述性措辞已归零；字面剩余仅判据自身 :537 与 2026-12-09 历史回填 :544（历史不改写，以新条 supersede） |
| doc17 V17-4 / V17-17 / V17-21 | 保持 `[ ]` | 最小闭环条件已登记（见 §四 builder / 后续文档清理） |
| `docs/adr/ADR-X-SUMMARY.md` X.21 行 | 同步事实 | 移除「D2 未强制 / V-3f 待补」过期描述；状态仍 Proposal、标注待 user Accept |

## 三、oracle 复核处置

Oracle 判定 **APPROVE**，并给出必须落实的前置修正，全部已采纳：
1. **D3 裁决**：批准选项②，但必须拆 D3-α/D3-β 并写 5 条豁免边界（已写入 doc16 §5）。
2. **V24-8⑤**：否决「代理直接记完全闭合」与「新增公开 API」；接受 ◐ 机制级证据 + 零 API 直测为闭环条件（已写入 ADR-X.24 SU）。
3. **ADR-X.21**：转 Accepted 前置实质满足，但按 X.22/X.24 先例需 **user 显式 Accept**；残余限制必须在 SU 中显式承接，不得写成限制全消（已遵循；Status 未动）。
4. **V-9 措辞**：不要写成逐字节 golden diff；已改为「条数对齐 + `[poc_ledger]`/`X18-V12` 零 PoC 注册」。
5. **V17-14 / V17-4 / V17-17 / V17-21**：V17-14 可勾（带历史字面说明）；其余三项保持未勾，最小闭环条件按 oracle 建议登记。
6. Oracle 提示：`V17-17` 的外部 gem5 克隆本环境权限拒绝，无法实测复核（保持未勾是严谨的）。

## 四、交办（architect 写集外，必由对应角色执行）

| 承接方 | 项 | 具体动作 / 判据 |
|---|---|---|
| **user** | ADR-X.21 转 Accepted | 显式 Accept 裁决；随后 architect 改 Status 行末词 + `gen_adr_index.py --write` + 索引/真源引用同步 |
| **planner** | objective row 7 状态陈旧 | `.rddf/roadmap/objectives/obj-tlm-unit-assembly.md` row 7 仍写「Step 7b 待立项」；实际 `f943915f` 已实现 `isBound()` 守卫且 `[step7b]` 2 例已覆盖 ⇒ 需 planner 同步状态（唯一写入方） |
| **planner** | 多入向 / 自发事务后续 ADR 登记 | D3-β 前置的 X.18 后续 ADR 需在 `.rddf/improvement-suggestions.md` / 后续 objective 登记（oracle 建议） |
| **builder** | V24-8⑤ 零 API 直测 | `test/test_module_group_assembly_scope.cc` 新增两个 `DGpuBoard`（仅 `load_soc_config`）的 `assembly_context()` 断言：非空、互异、同板一致 |
| **builder** | V17-4 | 在 ChStream 跳 `serialize_bundle` / `deserialize_bundle` 路径补直接探针，或对非 `handle` 字段（`completion` / `sibling_index`）做变异必红 |
| **builder** | P-6.2a 测试/注释一致性 | `test/test_tlm_unit_poc_topology.cc:241-289` 注释自称「恒绿」但断言要求子串「同一配对通道」（与 doc17 §6 登记一致）⇒ 二选一对齐（真正结论型 或 更改断言+doc17 注） |
| **builder** | V24-5 ASan 验证 | Debug+ASan 跑 `unregisterInstance` 相关用例（当前仅有析构探针与编译诊断替代） |
| **后续文档清理** | V17-17 / V17-21 | 按 §二 的闭环条件分项处理（V17-17 外部行号复核须在可访问环境；V17-21 统一强度档词表 + LABEL/对账） |

## 五、执行回执（builder · 2026-12-16）

- **V24-8⑤ 零 API 直测**：`test/test_module_group_assembly_scope.cc` 新增 `V24-8d`（两个 `DGpuBoard` 仅 `load_soc_config`，经 `pcie_ep()` + `getInternalFactory().assembly_context()` 断言两板 ctx 非空且互异；板内 `pcie_ep` + `helper` 共享同一 ctx）；未改任何公开 API。
- **V17-4**：`test/test_tlm_unit_poc_topology.cc` 的 `poc_s10` 增补 A/M/C 三点逐字段相等 + 经真实 `bundles::serialize_bundle` / `deserialize_bundle`（`CacheReqBundle`）往返后的 8 字段相等断言（不新增 `poc_sNN` 用例，不破坏 `[poc_ledger]` 对账）。
- **P-6.2a**：`test/test_tlm_unit_poc_topology.cc` 的标题/注释与当前行为对齐（当前仅检出歧义分支为绿，不再自称恒绿）；断言保留（结论含「同一配对通道」+ 机器可读 verdict）。
- **V24-5 ASan 验证**：`build-asan` 产物为 2026-12-06（早于 D3 实现，409 个对象均旧）⇒ 未全量重建；改用独立 ASan 探针（`g++-14 -std=c++23 -O1 -g -fsanitize=address -I include -I include/core -I include/core/ext -I external/json /tmp/opencode/v24_5_asan_probe.cc`）实跑：`unregisterInstance` 不 delete，调用方 delete 后析构计数 = 1，ASan/LSan 无报告（rc=0）。
- **实测**：`[assembly-scope]` 21 cases / 142 assertions · `[poc_s10]` 1 / 19 · `[poc_ledger]` 6 / 205 · `[tlm_unit]` 170 / 1489 · `[module][group]` 24 / 153 · `[step7b]` 2 / 9 全绿。
- **交接**：V17-4 判据 checkbox 仍 `[ ]`（architect 在 doc17 复核后勾选）；V24-8⑤ 仍未完全闭合（板级 EQ / destroy→reload / 乱序销毁 / ABI 多卡 / 外层工厂装配回归边界见 §一.2）。
