# ADR-X.30 审稿记录（流量发生器与 CppHDL 域的边界）

> **审稿对象**：`docs/adr/ADR-X.30-traffic-generator-cpphdl-domain-boundary.md`（配套 `ADR-X.29` 与 `docs/architecture/22-tlm-unit-traffic-generator-design.md`）
> **审稿链**：oracle（对抗式，先行）→ critic（arch 档）
> **轮次**：**第 1 批（v0.1~v0.3）** oracle 1 轮 · critic 1 轮 · 未触发复审（critic 0 BLOCKER）；**第 2 批（v0.4~v0.5）** oracle 1 轮 BLOCK（与 `ADR-X.29` 共用 finding 集合）→ v0.5 闭合 → critic 1 轮 REJECT（1 BLOCKER 在 `ADR-X.29`）→ 闭合 → 复审 1 轮 APPROVE（见 §3bis）
> **作者**：architect（build agent · architect mode）
> **本文档的角色**：与 `.rddf/reviews/ADR-X.29.md` 同批评审的**同批兄弟篇**；oracle/critic 的 finding 集合与闭合过程见该篇 §2~§2bis / §3~§3bis，此处只记**与本文直接相关**的部分与本文专属的裁决。
> ⚠️ **过期表述注记（保留第 1 批历史原文）**：第 1 批记录中的 `local_peer` / `external_packet` 链路模式互斥与 `U11` 已分别被第 2 批取代（跨壳直接入库；`U11` 并入 `U9`），见 `.rddf/reviews/ADR-X.29.md` 顶部注记。

## 1. 意图检查点记录（本文相关部分）

| 项 | 内容 |
|---|---|
| 意图 | 裁「流量发生器与 CppHDL 域的边界」：① `backend` 一词落到可执行分层；② `MemMappedDriver` 的身份与合理角色；③ 跨模型一致性义务的**粒度**（用户 2026-12-31 裁决） |
| 歧义 | 「Behavioral/(CppHDL MemMappedDriver) backend」把**不同层**的两样东西并列成同层级选项 ⇒ 由选项表 A~J + 场景矩阵 S6~S8 逐项枚举解决，不需回问用户 |
| 用户追加裁决 | **behavioral 模型与 cpphdl 模型之间不需要 cycle 对齐，只需要在 packet 事务层一致**（2026-12-31）⇒ 落 D30-4 |
| metis | ✅ 先行 1 轮（单独），输出为材料无判定行；其「用户表述被实质改义未标为需确认」的 finding 已采纳 ⇒ 写入 `ADR-X.30` Metadata「用户裁决」条 |
| 审查域 | **其他审查**（非治理面） |

## 2. oracle 第 1 轮（本文相关部分）

**判定**：`BLOCK`

| 组 | 与本文相关的要点 | 处置 |
|---|---|---|
| **B1** | ① `backend` 三重混置 ⇒ 须选定唯一 backend/对端拓扑；② **「既有桥方向相反、TLM 叶扮演主端去驱从设备」与代码相反** —— 实测 `src/tlm_unit/mem_mapped_ram_leaf_cpphdl.cc:225-285` 读 L2 的请求侧 `valid`+`payload` 与响应侧 `ready` 驱 CppHDL `ch_in`，`:297-311` 从 `ch_out` 回写请求侧 `ready` 与响应侧 `valid`+`payload` ⇒ **与 master→从设备所需逐字段相同**，差别仅在 C++ 接口参数类型（`step(MemMappedSlaveLeafBase&)` 锁）与冻结文件零 diff；③ B1/B2「等价」越界（RAM vs RegBlock 窗口/语义不等价）；④ 用户表述被实质改义未标为确认点 | ✅ **全部闭合**：①改为「`backend` = **对端叶的模型实现档**（既有 `params.backend`）；生成器侧**无 backend**」；②**作废**「方向相反 ⇒ 须新桥」的表述（v0.1 事实性误读），改为「**不需要新写 CppHDL 桥**」并写入实测依据；③加「仅对**同设备型号、同实例参数**成立」；④写入 Metadata「用户确认点 / 用户裁决」条 |
| **B3** | 外部端口职责与两条对端路径无互斥契约；跨壳 S4/S5 标「已裁」是空壳 | ✅ 交叉闭合（记在 `ADR-X.29` D29-1 与 doc22 §4.3/§12）：链路模式互斥（`local_peer` 首刀唯一 / `external_packet` 非本 change） |
| **B5** | 「同 DUT 双驱动 fail-loud」**无可用检测机制**：BFM 不在 TLM 拓扑内、`params` 白名单跨域看不见、`set_input_value` 不增 `num_srcs()` 也不入 `ch-verif` 私有 `binding_registry` ⇒ D30-3 当时是**空话**；且与私有设备模型冲突（既有桥自持 `device_` ⇒ 双驱动物理上不可能发生） | ✅ 改为 **构造期私有所有权**结构性满足（`Impl` PIMPL 自持 `device_`/`simulator_` + 端口从自有 `device_.io()` 绑定 + ⛔ 不提供外部注入共享 DUT 的公开 API）；「外部注入 + 跨域运行期互斥检测」登记为**跨仓独立议题**，本 ADR 不承诺；S7/S8 改标「非目标」 |
| **B6** | D30-4 的 C++23 探针**必然判死壳公共头**（`tlm_unit.hh:29` → `module_factory.hh:23` → `<print>`）⇒ 与 D29-2 壳落公共头冲突 | ✅ 探针**按类别分**：L2/L3/接口类非壳公共头走 `ADR-X.27` D27-4 两条独立探针；`TlmUnit` 派生壳类头**显式豁免** `module_factory.hh` / `print` 两项（继承链决定必然命中），**仍须**过 `-fsyntax-only` 自包含 + 「依赖闭包不含任何 CppHDL 路径」 |
| — | 选项 C 的「不可能」论证过强（真正劣势是 BFM 自带激励队列会取代 master 叶的流量发生职责，而非「BFM 不得调 `sim.tick()` ⇒ 不可能」） | ✅ 改为**真实技术劣势**表述（自带激励队列 / `valid` 保持纪律被队列解耦 / 严格顺序 `id` 回显校验无法表达乱序流），并把 B3 的合法角色改述为「CppHDL 域内独立激励源 / 域内对拍参照」（**正交**于本生成器） |

## 2bis. oracle 第 2 轮（v0.4）—— 本文相关部分

**判定**：`BLOCK`（与 `ADR-X.29` 共用 B1~B6 + M1~M7 + L1~L5；完整闭合见 `.rddf/reviews/ADR-X.29.md` §2bis）

| 项 | 要点（压缩） | 处置（v0.5） | 落点 |
|---|---|---|---|
| D30-4 cycle 机理误用 | v0.4 写「同拍 `DELIVERY(0)` 先于 `TICK(1)`」作交付延迟依据 —— 但 `SimplePort::send` **同步直调**对端 `recv`、**不产生 `DELIVERY` 事件** | ✅ 改为「同步入队（不产生 `DELIVERY` 事件）；接收方在**下一个尚未执行的 `tick()`** drain ⇒ 按 `TickEvent.stable_id` 字典序 ⇒ 0 或 1 拍（`ADR-X.20` D5 R2 + `ADR-X.25` D25-3 确定性条）」 | D30-4 · doc22 §6/§10.2 |
| 激励序列单源缺硬约束 | v0.4 只说「单源」，未约束 PRNG 步进时机与比对窗口 | ✅ 补两条硬约束：① PRNG **只在许可消费时步进一次**；② 比对窗口 = `num_requests` 笔全完成、窗口内 ⛔ 不得触发 `max_cycles` 中止 | D30-4 / V30-3 · doc22 §10.2 |
| 对端副作用观测落点缺失 | 「副作用」未指明观测面 | ✅ 以对端**回读序列**为准；RegBlock SE sideband 属**壳内观测量** ⇒ 首刀跨壳判据**不含** SE | D30-4 / V30-3 · doc22 §10.2 |
| `response_status` 判据方向 | 未写死方向（本仓 `TLM_OK_RESPONSE = 0`，与 SystemC 方向相反） | ✅ 写入 D30-4：⛔ 不用「>0 为 OK」判据 | D30-4 / V30-3 · doc22 §10.2 |
| 与既有判据的载体差异 | V26-12 / V27-5 的载体未区分 | ✅ 补「V26-12 / V27-5 载体为**叶级夹具**；本条载体为**跨壳端到端对拍**」 | D30-4 / V30-3 |

## 3. critic 第 1 轮（本文相关部分）

**判定**：`APPROVE_WITH_CONDITIONS` · `mergeable: yes` · `scope_exceeded: false`

| 项 | 要点 | 处置 |
|---|---|---|
| 关键闭合核验 | critic 独立对码确认：「不新写 CppHDL 桥」的实测基础属实（`mem_mapped_ram_leaf_cpphdl.cc:219-311` 双向字段 + `:335` `set_last_beat`；`:219` `step(MemMappedSlaveLeafBase&)` 签名锁；`ADR-X.28` D28-6 零 diff 清单确含 `src/tlm_unit/mem_mapped_ram_leaf*.cc`）；**D30-4 落裁决无后门**（义务 / 非义务 / 适用范围三段清楚，「不放宽 V26-12/V27-5」与「⛔ 不得把逐拍波形比对作为跨模型判据」的边界写明，激励序列单源使「同一条事务序列」前提成立）；**D6 scoped 调整已声明**（三处登记 + 与 D26-6「壳形态不预裁」相容 ⇒ 不构成 BLOCKER-1） | ✅ 无需处置（critic 判为**闭合属实**） |
| 选项复核 | 选项 B（纯 Packet 壳）否决理由①（v1 Packet 面无背压，核实 `ADR-X.25:74`）✅；选项 F（改既有桥方向）否决 ✅（前提为假 + 真实不可改理由 = 接口参数类型锁定 + 冻结零 diff）；选项 C/D（`MemMappedDriver` 作 backend / 移植）依据为**跨仓行级断言** ⇒ critic 建议实施期 spot check | ✅ 已在本轮**先行取证**（`ch_verif_mem_mapped.h:292-300` 入队 + ticket、`:742-750` 引脚驱动后置 + `if (!slot.req_accepted)`、`:807-815` 严格顺序 `req_accepted` + `id` 回显校验）⇒ D30-1 选项 C 的否决理由成立 |
| SF-3（跨篇） | `ADR-X.22` D6 落点条款被 scoped 调整，需向 `ADR-X.22` append Tier 2 SU 双向登记 | ⏸ 按 critic 给出的第二个选项（实施 change 内）落地，已登记为 `ADR-X.29` Metadata 白名单条目 + `.rddf/reviews/ADR-X.29.md` §5 的 B-1 |
| N-1（跨篇） | `docs/architecture/README.md` 登记行的未裁决清单描述不准 | ✅ 已改（A/B 两组 + 开放项与已闭合项逐项列出） |

## 3bis. critic 第 2 批（v0.5，本文相关部分）—— 第 1 轮 REJECT → 闭合 → 复审 APPROVE

与 `ADR-X.29` 同批：第 1 轮 `REJECT`（1 BLOCKER 在 `ADR-X.29` D29-3/D29-5 的跨壳请求路径；本文无 BLOCKER）→ 闭合 → 复审 `APPROVE`（0 BLOCKER / 0 SHOULD_FIX；2 NITS 已闭合）。完整处置表见 `.rddf/reviews/ADR-X.29.md` §3bis。

| 项 | 要点 | 处置 |
|---|---|---|
| SF-1（本文） | Metadata「审稿轮次」多轮流水写进 ADR 正文 | ✅ 删「审稿轮次」行，收敛为「审稿记录」指针（`ADR-X.30:15`） |
| NIT-2（本文跨篇） | 跨壳下「对端永不 ready」措辞属同壳词汇 | ✅ 已在 `ADR-X.29` D29-6 / doc22 §6 标同壳中间态 + 跨壳等价症状 = 响应永不 `fire`（S9b） |
| 核验 | 复审逐断点实读核对：本轮新增 diff 未引入新 BLOCKER，未回归既有已签批契约面 | ✅ 复审 `APPROVE` |

## 4. 机械闸取证（收口时实跑，全绿）

```
python3 scripts/docs/gen_adr_index.py --write / --check ⇒ ✓ 67 份 ADR，rc=0，幂等
bash scripts/test/docs_adr_index_check.sh             ⇒ ✓ 逐系列计数(4/67) · 逐份状态(67) · 生成器 --check
bash scripts/test/docs_index_consistency_check.sh      ⇒ ✓ 覆盖 / 链接可达 / 状态符号(23 份)
bash scripts/test/docs_sync_check.sh --strict         ⇒ ✓ 路径引用 + AGENTS.md 守门
python3 scripts/test/agents_md_lint.py --all --strict ⇒ ✓
python3 scripts/test/adr_pointer_resolution_check.py  ⇒ ✓ 全部 ADR 指针已解析
bash scripts/test/docs_adr_revision_check.sh          ⇒ ✓ 27 份 ADR-X* · 0 违规
```

## 5. 结论

- `ADR-X.30` 的 `Status` 由起草中转 **Proposed**（决策已作出、待实施 / 待立项）。
- **用户 2026-12-31 裁决的落点**：D30-4（义务 / 非义务 / 适用范围 / 与既有判据关系 / 推论）+ doc22 §10.2 + `docs/architecture/README.md` 登记行摘要。
- **跨模型一致性的下界表述**：义务 = 同一条事务序列 ⇒ 同一条事务层可观测结果序列；非义务 = cycle 对齐；适用范围 = 同设备型号同实例参数；⛔ 不放宽 `ADR-X.26` V26-12 / `ADR-X.27` V27-5 的拍级差分判据。
- **第 2 批（v0.5）**：oracle 1 轮 BLOCK → 逐条闭合；critic 第 1 轮 REJECT（1 BLOCKER 在 `ADR-X.29`）→ 闭合 → 复审 1 轮 **APPROVE**；遗留见 `.rddf/reviews/ADR-X.29.md` §5（与本文共用同一张 backlog 表）。
