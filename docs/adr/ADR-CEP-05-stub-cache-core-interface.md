# ADR-CEP-05: Stub Cache Core 接口(RN 侧投影 + 折叠映射表)

> **状态**: ✅ **已签发**(v1.0,2026-11-09 —— 见 `## Verification` 章与其后的签发 Status Update)
> **日期**: 2026-10-19(初版)/ 2026-10-20(v0.5 修订) / **2026-11-09**(签发)
> **作者**: CppTLM build agent(architect mode)
> **关联真源**:
> - 真源 1:`06-inter-module-network.md` v0.4 §2.1 L1-L6 仿真层(正交,非 Stub Cache 真源)
> - 真源 1:`06-bis-coherence-as-network-extension.md` v0.3(锚点 per `ADR-CEP-00A §3.2` — **§11.5 是"相关测试",非 P3-P6 演进路线,全文 grep "barrier" 0 匹配,per oracle 评审 B2-3 实证修订**)
> - 真源 3:同系列 ADR 互引见本 ADR 文末「## N. 关联 ADR / 后续」节

---

## 1. 背景

### 1.1 关于"06 v0.4 §15.4 P3 Stub Cache 5 接口"伪引的修订

**经 oracle 评审实证**:`06-inter-module-network.md` v0.4 §15.4(行 1168-1222)P3 阶段范围是 "SnoopFilter directory-based + MesiGpuProtocol + MesiThreeLevelProtocol + translate_snoop 协议转换",**全文无 "Stub Cache" / "request_line"**;P3 阶段范围被 `ADR-CEP-04` 完整继承(per ADR-CEP-00 §3 supersede 范围映射表)。

**结论**:Stub Cache Core 接口集(`request` / `snoop` / `snoop_resp` / `writeback` / `completion` / `evict_line`)**由本 ADR 首次定义**(per oracle B4 修复方向 + oracle B2-10 修订:逐字对齐 `ADR-CEP-02 §2` canonical 10 流清单),作为 Stub Cache 仿真骨架的 canonical 契约。

### 1.2 三方案对比

| 维度 | (α) RN 侧投影 | (β) 独立接口 + 适配 | (γ) 全集直通 |
|---|---|---|---|
| 与阶段 1 ADR 一致性 | ✅ 完全吻合 | ✅ 兼容 | ❌ 违背 |
| 协议无关性 | ✅ 高 | ✅ 最高 | ❌ 无 |
| 词汇表数量 | 1.5(共享 + 少量内部) | 2(两份长期 drift) | 1(语义污染) |
| α 失效判据 | forward_data 不可分辨时失效 | — | — |

**否决 β**:5 接口与 CohIf RN 子集语义必然同构,独立命名只是换皮,换来永久性两份词汇对齐负担(放大 A13 风险)。独立演进价值只在接非 CohIf 协议层时兑现 — 假设性需求,YAGNI 不该现在付费。

**否决 γ**:forward_data 在 CHI 类协议里是"数据来自 peer cache 而非 HN"。若 stub 直接感知,stub 的 hit/miss 决策就开始依赖数据来源 — stub 不再是缓存模型,退化成半个协议引擎。**直接违背阶段 1 ADR "核心只感知 accept/retry/complete"**。

---

## 2. 决策

> **⚠️ v0.3 定位澄清(per 调研 F12)**:Stub Cache Core **不是缓存性能模型**,而是**客户端侧协议状态投影**(RN projection)。它只维护 **5** 个**稳定**权限状态(`NONE`/`I`/`S`/`E`/`M`)+ 有限的 outstanding 语义,用于驱动 Protocol Engine;**真实协议的瞬态状态全部住在 Protocol Engine 插件内**。
>
> **量级参照**:真实协议的非 stalling MSI cache controller 约 **18-20 状态 / 46-60 转换**(per ProtoGen ISCA 2018 实测);CEP Stub 的 **5** 个稳定态与之相差一个数量级 —— 这是**刻意的协议无关化简化**,不是建模缺陷。
>
> **对现有 6 条 `INV-SC*` 的影响:无** —— INV-SC1~INV-SC6 全部是**行为约束**(outstanding 上限 / evict 选择 / snoop 延迟 / 配对 / writeback 载荷 / hit 路径零流量),**没有一条假设 Stub 是真实缓存**。
>
> **INV-SC1 的刻意的保守性**(补充说明):"同一 addr 最多 1 个 outstanding request"比真实协议保守 —— 真实 non-stalling 协议中同一 block 可有多个并发事务,但 cache 侧并发度被限制为 "one outstanding transaction per block"(per ProtoGen 论文 §V-C)。CEP 取同一条保守线,是**有先例的选择**而非疏漏。


### 决策 1:(α) RN 侧投影(α')+ 命名复用 CohIf canonical 10 流清单

**Stub Cache Core 接口**(修订后,**逐字对齐 `ADR-CEP-02` §2 canonical 10 流清单**,per oracle B8 修订):

| 接口(修订) | 原命名 | 归属 | CohIf canonical 流对应 |
|------------|--------|------|---------------------------|
| `request(addr, perm)` | `request_line` | net-side | 流 1 `request` |
| `snoop(addr, type, txn_id)` | `snoop_query` | net-side | 流 3 `snoop` |
| `snoop_resp(addr, hit, state, dirty, data, txn_id)` | (合并 snoop 响应)| net-side | 流 4 `snoop_resp`(per oracle B2-10 修订:逐字对齐 canonical)|
| `writeback(addr, data, dirty)` | `writeback_data` | net-side | 流 5 `writeback` |
| `completion(txn_id, data, perm, error)` | `complete` | net-side | 流 2 `completion` |
| `evict_line(addr)`(内部策略触发)| `evict_line` | **core-side 原语**(非 CohIf 流投影)| 内部命令,net-side 表现为流 5 `writeback` + 流 2 `completion` |

**net-side 5 条 CohIf 投影 + core-side 1 条内部命令 = 6 接口总数**(修订:初版写 5 接口,实为 6,补 `snoop_resp` 显式列入 — per oracle B2-10 修订:逐字对齐 canonical 流名)。

**命名修订表**(避免 A13 风险):

| 原命名 | 修订 | 理由 |
|--------|------|------|
| `complete` | `completion` | 与 CohIf canonical 流名逐字一致(per ADR-CEP-02 §2 流 2)|
| `snoop_query` | `snoop` | query 后缀暗示独立响应接口;但响应是返回值,不是独立接口 |
| `request_line` | `request` | "line" 是实现细节,接口层不该泄漏 |
| `evict_line` | `evict_line`(保留)| 唯一 core-side 原语,非 CohIf 流投影 |

### 决策 2:三明治挂载形态(Stub 双端口)

```
Traffic Generator ──(cpu_side: read/write/evict)──> Stub Cache
                                                          │
                                    (net_side: request/snoop/`snoop_resp`/writeback/completion)
                                                          │
                                              ProtocolEngine ──> CohIf (canonical 10 流)
```

- **Stub 双端口不同语义**:
  - `cpu_side`:功能操作(读/写/驱逐),阻塞式
  - `net_side`:CohIf RN 投影 5 条
- **TG 只驱 cpu_side**,完全不知道 CohIf 存在
- **ProtocolEngine 只实现 net_side**,完全不知道 TG 存在
- **hit 路径零网络流量天然正确**

### 决策 3:折叠映射表(α 方案正确性的唯一审计点,per oracle B8 修订:逐字对齐 ADR-CEP-02 canonical 10 流)

**5 隐藏流 → stub 原语**(per `ADR-CEP-02` §2 canonical 10 流清单编号):

| CohIf canonical 流 | stub 表现 | 关键不变量 |
|-------------------|----------|-----------|
| 流 6 `forward_data` | 不可显式为接口,stub 收到流 2 `completion` 时数据可用即视为"forward 完成或 memory 完成" | **CEN-Ib6: forward_data → completion 不可分辨性** |
| 流 7 `back_invalidate` | 表现为普通 invalidate snoop(走流 3 `snoop` + 入参 invalidation)| stub 无协议特异行为 |
| 流 9 `barrier` | 对 stub 不可见 | barrier 穿插时 stub 的 MSHR 占用、snoop 响应、写回顺序均不变 |
| 流 8 `address_resolve` | 在 ProtocolEngine 内终结 | 不泄漏到 stub 任何接口 |
| 流 10 `snoop_completion_ack` | 由 ProtocolEngine 内部消化,与 stub `snoop_resp` 配对 | stub 不知道 snoop ack 单独流存在 |

**关键简化**:forward_data 不可分辨性是 α 方案最关键简化 — stub 收到的 completion 无论从 memory 还是 peer 转发,stub 状态迁移与数据落位逐位一致。**契约测试 1 必须钉死**。

### 决策 4:bypass 模式作为 testbench 配置选项

- **保留为 testbench 配置选项**(不作为运行态开关)
- TG 可绕过 stub 直驱 CohIf,用于 ProtocolEngine 独立测试
- bypass 模式下 stub 仍正常工作(用于双路径对比验证)

---

## 3. 10 条契约测试清单(per oracle A7 §5 + oracle S8 修订:优先级统一)

**优先级统一**:本节"必做前 2 条"+ 决策汇总"优先 1+8"**冲突**,按本节为准 — "必做前 2 条"为 v0.1 首版强调;**v0.2 统一为"必做前 2 条 + 高优先级次轮 8"**,总优先级 1→2→8→others。

按"折叠表"组织,每条不暴露的流一个折叠断言:

### 3.1 必做(高优先级,前 2 条,per oracle S8 修订统一)

1. **`forward_data` → `completion` 不可分辨性**(对应流 6 → 流 2)
   - 断言:stub 收到的 completion 无论从 memory 还是 peer 转发,stub 状态迁移与数据落位逐位一致
   - 这是 α 方案最关键的简化,**必须钉死**
2. **写回与 snoop 竞态**(对应流 5 `writeback` × 流 3 `snoop`)
   - 断言:evict 进行中收到同地址 snoop 的行为契约(经典 bug 点)
   - 涉及 MSHR 状态机 + snoop 响应路径的并发安全性

### 3.2 高优先级(次轮 8 条)

3. `back_invalidate` → `snoop(invalidate)`(对应流 7 → 流 3)
4. `barrier` 对 stub 不可见(对应流 9)
5. `address_resolve` 在 ProtocolEngine 内终结(对应流 8)
6. **配对性**:stub 收到的每个 completion 必对应其发出的未完成 request(`txn_id` 在 ProtocolEngine,但 stub 侧"无 unsolicited completion"是 stub 依赖的契约 — per oracle S8 修订:统一为 ProtocolEngine + `txn_id` snake_case)
7. **accept/retry/complete 三态**:retry 后 adapter 负责重发,stub 不重复感知;complete 前数据可用
8. **snoop 响应完备性**:hit-clean / hit-dirty / miss 三态 + dirty 数据返回路径
9. **evict 与未完成 request 互斥**:MSHR 有 outstanding 的 line 不可被驱逐策略选中
10. **completion 乱序容忍**:CohIf 不保证顺序时 stub 行为正确

---

## 4. Stub Cache Core 内部状态机(**本 ADR 首次定义**,范围取舍参考 `06 §15.4 P3` 的 stub 精神 — **非内容继承**,per oracle B2-9 修订:初版 §1.1 已修订但 §4 §4.2 残留"继承"措辞)

### 4.1 缓存行状态(协议无关)

```
NONE → I → S → E → M(per MESI)
```

**禁止**:暴露 CHI UC/SC/UD/SD 七态,UC/SC/UD/SD 是 CHI RN-F 细节,放在 ProtocolEngine 适配器层。

### 4.2 MSHR / 写回缓冲 / 替换策略(**本 ADR 首次定义**,per oracle B2-9 修订)

- **保留**:64B cache line + tag hit/miss + MSHR outstanding 限制 + 写回缓冲 + snoop 查询 + 固定查找/响应延迟
- **不实现**:完整 SRAM 阵列 + 多路组相联细节 + 复杂预取器 + 精确功耗模型 + 完整流水线时序

### 4.3 接口一致性不变量(per oracle S4 修订:统一 txn_id 命名)

| 不变量 | 描述 |
|--------|------|
| **INV-SC1** | 同一 addr 在 stub 内部任何时刻最多 1 个 outstanding request |
| **INV-SC2** | evict 不允许选取 outstanding line |
| **INV-SC3** | snoop 响应必须在固定延迟内返回(参数化)|
| **INV-SC4** | completion 与 request 严格配对(无 unsolicited completion);`txn_id` 沿用 `ADR-X.1-transaction-id.md` snake_case 命名 |
| **INV-SC5** | dirty writeback 必须带 data;clean writeback 不带 |
| **INV-SC6** | hit 路径不产生网络流量(cpu_side 直接返回)|

**INV-CEP-05-IC1**(新增,2026-10-20 落位):**Stub Cache Core 只暴露稳定状态**;协议的**瞬态状态**(per ProtoGen 的 transient states,如 ArchForge 09 MOESI/GPU 的 `T`)与**协议私有状态**(token 等)一律住在 **Protocol Engine 插件内部**,不泄漏到 Stub 的 4 值 `perm` 枚举。
- **来源**:`ADR-CEP-17 §2 Decision 4`;一手依据 ProtoGen ISCA 2018 p.1(真实 non-stalling MSI 约 18-20 状态 / 46-60 转换,per p.12)
- **落位说明**:此前仅在 `ADR-CEP-17 §3.1` 声明,未落 owner ADR。本条为**补落**,非新增。

---

## 5. Traffic Generator 接入

```systemverilog
interface StubCacheCpuSideIf;
  // TG 驱动接口
  task cpu_read(addr, size);
  task cpu_write(addr, data, size);
  task cpu_evict(addr);  // 内部命令,触发 stub eviction 策略
endinterface
```

**TG 配置**:
- 合成流量:随机读/写、snoop storm、混合读写比例
- 真实流量:从 workload trace replay
- 参数化:命中率、MSHR 容量、响应延迟

---

## 6. 折叠映射表的实施审计(per oracle N5 修订:统一 ProtocolEngine 术语)

**ProtocolEngine 实施检查清单**(per oracle N5:`adapter` / `ProtocolEngine` 统一为 `ProtocolEngine`):

1. ✅ forward_data 处理在 ProtocolEngine 内完成(adapter 内部 — **per N5 修订**统一称 "ProtocolEngine")
2. ✅ back_invalidate 映射为普通 invalidate snoop
3. ✅ barrier 在 ProtocolEngine 内消化,无 stub 可见信号
4. ✅ address_resolve 在 ProtocolEngine 内终结,无 stub 可见信号
5. ✅ 配对性 check:ProtocolEngine 维护 txn_id ↔ stub request 映射表
6. ✅ retry 重发逻辑在 ProtocolEngine 内,stub 不感知重复

**第二协议接入时退化点**:ProtocolEngine 实现不严 → 折叠表任一条破裂 → α 方案退化为 γ(违背"核心只感知 accept/retry/complete")。**折叠表是审计红线**。

---

## 7. α 失效判据

两条判据**方向相反**(1 = 协议 → stub 泄漏;2 = stub → 协议信息不足);缺任一,α 方案只是**单向**可证伪。
**当前状态:判据 1 不触发 · 判据 2 已触发**(见 **§13.1**)。

### α 失效判据 1(forward_data 不可分辨性)

**触发**:某协议要求 stub 区分数据来源(统计 sharing 行为 / cache-to-cache 优化决策)→ `forward_data` 不可分辨性(契约测试 1)破裂 → **重评估 (β) 独立接口方案**或标志位处置。

### α 失效判据 2(E 态静默升级,2026-10-20 新增,per oracle 全面架构审查 N7)

**触发**:组合协议需区分「**静默** E→M 升级」与「**显式**请求升级」→ 4 值 `perm` 表达力不足 → **重评估 (β) 独立接口方案**或 `perm` 增「可静默升级」标志位。
**依据**:`INV-CEP-05-IC1` + 调研 F5(一手:HieraGen §V-D)。**状态与落地**:见 **§13.1**。

---

## 8. 抓取点

**高 impact / 低 risk**:
- 命名复用 CohIf canonical 10 流清单(一轮改名消除 A13 风险,逐字对齐 `ADR-CEP-02` §2)

**高 impact / 中 risk**:
- 折叠映射表作为独立规范文档(放进 `ADR-CEP-02` Status Update 或新 ADR-I0x)— **这是 ProtocolEngine 正确性的唯一审计点**

**Medium**:
- 接口分组显式化(net-side 5 + core-side 1)
- 6 条 Stub Cache 不变量(§4.3)

**Low / optional**:
- TG ↔ stub ↔ CohIf 三明治挂载 + bypass 测试模式

---

## 9. 与 CppTLM 现有 CacheTLM 对齐(待 A13 决议 — per oracle S1 修订)

**当前状态**:A1 归口已在 `ADR-CEP-00` §5 拍板;但 A13 与现有 CacheTLM 对齐**仍待决议**(不依赖 A1)。

**当前默认**:沿用 06 §15.4 P3 stub 精神(per oracle B2-9 修订:06 §15.4 P3 实际是 SnoopFilter,**非 Stub Cache 雏形**);A13 拍板后展开。

**若 A13 拍板复用现有 CacheTLM**(`include/tlm/cache_tlm.hh:35`):
- 本 ADR §2 Decision 1 命名表(逐字对齐 ADR-CEP-02 canonical 10 流)需反向同步
- 6 接口命名可能需调整以兼容现有 API
- 需要 adapter 层兼容

**A13 议题**:留待第 3 回合议题 A13 展开(per AGENTS.md 真源原则,不阻塞本 ADR 签发)。

---

## 10. 关联 ADR / OpenSpec

- 关联:`06-inter-module-network.md` v0.4 §15.4 P3 范围(非 Stub Cache 真源,被 supersede by CEP,per oracle B4)
- 关联:`ADR-CEP-01-fabric-collective-plane.md`(旁路平面)
- 关联:`ADR-CEP-02-coherence-barrier-semantics-clarification.md`(canonical 10 流清单,本 ADR 折叠映射表逐字对齐)
- 关联:`ADR-CEP-00-platform-charter-and-governance.md`(归口,草案)
- 关联:`ADR-X.1-transaction-id.md`(txn_id 命名空间)
- 后续 OpenSpec(架构师不写,builder 阶段):
  - `cpptlm-cep-stub-cache-core-base`(P1 实施 change,1 KPI slot,doc-only + 测试)
  - `cpptlm-cep-stub-cache-core-impl`(P2 实施 change,1 KPI slot)

---

## 11. 决策汇总

| 决策项 | 决策 | 状态 |
|--------|------|------|
| Stub 接口策略 | α' = (α) RN 投影 + 命名复用 CohIf canonical 10 流 | ✅ 已拍板 |
| 命名修订 | request_line→request / snoop_query→snoop / complete→completion | ✅ 已拍板 |
| 接口总数 | 6(net-side 5 + core-side 1)| ✅ 修订(per B4)|
| 接口分组 | net-side 5 + core-side 1(evict_line 标注 core-side)| ✅ 已拍板 |
| 三明治挂载 | cpu_side / net_side 双端口 | ✅ 已拍板 |
| 折叠映射表 | 5 隐藏流 → stub 原语(独立规范文档),逐字对齐 ADR-CEP-02 canonical 10 流 | ✅ 已拍板 |
| 10 条契约测试 | §3 清单(必做前 2 条 + 高优先级次轮 8,per S8 修订)| ✅ 已拍板 |
| bypass 模式 | 保留为 testbench 配置选项 | ✅ 已拍板 |
| 6 条 Stub Cache 不变量 | §4.3 INV-SC1 ~ INV-SC6(txn_id 命名 per S4 统一)| ✅ 已拍板 |
| α 失效判据 | forward_data 不可分辨性(契约测试 1) | ✅ 已拍板 |
| 与 CacheTLM 对齐 | 待 A13 议题(暂默认新接口名) | 🟡 A13 未拍板 |
| ProtocolEngine 术语 | §6 全篇统一(per N5 修订)| ✅ 已拍板 |

---

## 12. v0.2 修订记录

> **变更史**:见 `.rddf/roadmap/objectives/obj-cep-platform.md` §11 台账(授权记录单一真源)。
## Verification(前瞻判据 · 可勾选 —— **不是**已跑完的实测日志)

> **口径**:本章是**签发前置**(per 台账 Entry #307 裁决 C-3.3)—— 签发前必须有**顶层** Verification 章(⛔ 不接受把判据埋在 `## Status Update` 段内)。每条给**载体** + **反向 fixture(毒化 ⇒ 必红 + 归因 id)**;归因 id **一律复用**既有体系(`INV-SC1~6` 属本 ADR · `CEN-Ib*` 属 `ADR-CEP-02` 的**跨 ADR 不变量集合**(per `ADR-CEP-02 §2` 的显式定义,跨 ADR 引用即设计用法)· `INV-CEP-05-IC1` 属本 ADR)⇒ ⛔ **禁**新造平行 id 体系。

| # | 判据 | 载体 | 反向 fixture(毒化 ⇒ 必红 + 归因 id) |
|---|---|---|---|
| **V-05-1** | **Stub 只暴露稳定状态**:协议的**瞬态**(`T` / `O` / `F`)与**协议私有状态**(token 等)一律住在 **Protocol Engine 插件内部**,**不泄漏**到 Stub 的 4 值 `perm` 枚举 | `include/tlm/cep/stub_cache_core.hh` · `test/test_cep_canonical_flow_contract.cc` | 归因 id **`INV-CEP-05-IC1`** · 毒化:Stub 侧出现瞬态取值 / 瞬态有 `perm` 投影 ⇒ 必红 |
| **V-05-2** | **折叠映射表**(§2 决策 3 —— α 方案正确性的**唯一审计点**)所锁的 **canonical 10 流形状**在两侧**一致**:ProtocolEngine 回调形状族(`CEN-Ib1` ~ `Ib7` · `Ib9` ~ `Ib11`)与 Stub 侧稳定态白名单(`INV-CEP-05-IC1`)同时成立 | `include/tlm/cep/stub_cache_core.hh` 的映射表 · `test/test_cep_canonical_flow_contract.cc`(`CEN-Ib*` 族)· `test/test_cep_stub_cache_core.cc` | 归因 id **`CEN-Ib1` ~ `CEN-Ib7` · `CEN-Ib9` ~ `CEN-Ib11`**(canonical 流形状族;⚠️ **`CEN-Ib8` 在既有 id 表内无载体**)+ **`INV-CEP-05-IC1`**(Stub 侧白名单)· 毒化:映射表任一格破坏形状契约 ⇒ **按对应 `CEN-Ib` 条**必红 · ⚠️ **「折叠映射表逐字对齐 canonical 10 流 ⇒ 零 diff」的字面审计本体尚无机器载体**(现有检查为**单向形态** + 5 隐藏流齐备)⇒ 该审计判据 **id 待建立**(登记于 `test/cep_adr_structural_deferrals.json` 的 `pending_invariant_ids`)⇒ **禁**在本章新造 id |
| **V-05-3** | **6 条接口不变量**(§4.3)逐条有牙载体:`INV-SC1` 同 addr 最多 1 个 outstanding · `INV-SC2` evict 不选取 outstanding line · `INV-SC3` snoop 响应在参数化固定延迟后返回 · `INV-SC4` completion 与 request 严格配对(无 unsolicited)· `INV-SC5` dirty writeback 带 data / clean 不带 · `INV-SC6` hit 路径不产生网络流量 | `include/tlm/cep/stub_cache_core.hh` · `test/test_cep_stub_cache_core.cc` | 归因 id **`INV-SC1` ~ `INV-SC6`** · 毒化:破坏任一条 ⇒ **按该条**必红 |
| **V-05-4** | **α 失效判据 1**(`forward_data` → `completion` 不可分辨性,§7):stub 收到的 completion **不携带来源判别位** ⇒ 无论来自 memory 还是 peer 转发,状态迁移与数据落位**逐位一致** | `test/test_cep_stub_cache_core.cc` · `test/test_cep_canonical_flow_contract.cc` | 归因 id **`CEN-Ib6`**(completion 无来源判别位 + 其反向 fixture)+ **`INV-SC4`**(配对性)+ **`INV-SC6`**(hit 路径零网络流量)· 毒化:**给 completion 加来源判别位** ⇒ 必红 |
| **V-05-5** | **α 失效判据 2**(E 态静默升级,§7)不得发生:Stub 的状态取值**穷举**于稳定态白名单 ⇒ **不存在**「未声明路径上的 E → M 静默升级通道」 | `include/tlm/cep/stub_cache_core.hh` · `test/test_cep_canonical_flow_contract.cc` | 归因 id **`INV-CEP-05-IC1`**(Stub 侧稳定态白名单的**穷举**断言;与 §7 判据 2 的自身依据一致)· 相邻证据:`INV-SC5`(writeback **载荷**语义 = dirty 带 data / clean 不带;⚠️ **其断言面不含 E→M 状态迁移策略**)· 毒化:允许 E → M 静默升级 ⇒ 必红 |
| **V-05-6** | **三明治挂载形态**(§2 决策 2)与 **bypass 模式**(§2 决策 4)作为**配置选项**存在,⛔ **不得**改变 §4 的状态机语义 | `configs/cep_chi_rnf_e2e_a.json` / `configs/cep_chi_rnf_e2e_b.json` · `test/test_cep_stub_cache_e2e.cc` | ⚠️ **该断言面在既有 id 体系内无对应条目** ⇒ 归因 id **待建立**(登记于 `test/cep_adr_structural_deferrals.json` 的 `pending_invariant_ids`)⇒ ⛔ 本章不新造;触发条件:建立 `INV-CEP-05-ICx` 时**必须**同时交付其反向 fixture |

**载体状态汇总**:V-05-1 ~ V-05-5 的载体**均已存在且逐条实证** ⇒ **可执行**;V-05-2 的**字面 diff 审计**与 V-05-6 的**配置面判据**的归因 id **待建立** ⇒ 在 id 建立前**不得**计入「有牙载体」。

**签发前置自检**:① 本章**位于正文**(首个 `## Status Update` 之前)✅ ② 每条判据均有**载体 + 归因 id + 反向 fixture**(待建 id 已**登记在机器可查的登记表** `test/cep_adr_structural_deferrals.json` 的 `pending_invariant_ids`,⛔ 不是纯承诺)✅ ③ 归因 id **全部复用**既有体系(⛔ 零新造)✅ ④ 载体**逐条实证存在** ✅

---

## 13. Status Update(2026-10-22,per 台账 Entry #12 → #18)

> **授权**:Entry #12(R-13 登记 `moesi_gpu` / `mesif`)→ #13(判据 (b) 成立)→ **#18(§7 正文刷新)**。
> **口径**:本节是 §7 的**当前状态与变更史** —— §7 判据**定义零改动**(定义句逐字保留),状态陈述已刷新为当前真相。

### 13.1 §7 α 失效判据 2 的「当前不触发」陈述 —— **限定 → 状态收敛(已触发)**

| 项 | 内容 |
|----|------|
| **原文**(§7 判据 2 末条) | 「§5.1.1 / §5.1.2 的 **14 个** adapter 实例均无「静默 E→M」需求…;该判据在 `ADR-CEP-08` 的组合检查落地后才可能被触发」 |
| **判据 2 状态** | ✅ **已触发**(2026-10-22)—— `moesi_gpu`(`state_transition[2][1] = 3`)有静默 `E→M`,判据 (b) 成立 → 4 值 `perm` 确无法表达。⚠️ **本行是判据 2 状态的唯一权威**,`ADR-CEP-11 §3` / `07 号 §5.1.1` 等处**只引用不复制**(per Q-3c 防双真源) |
| **(b) 的论证** | 析取(`s1` **或** `s2`):`E` 支**不成立**(snoop 响应 `ACK` 无数据),`M` 支**成立**(`DATA_AND_ACK` 携数据值)→ 单支为真即 (b) 成立 → (a) ∧ (b) 成立。**来源**:ArchForge 答复 §1.1 **Q-3a** |
| **判据 1 状态** | **不触发**(2026-10-22 复核,含 `moesi_gpu` / `mesif`;16 实例均不要求 stub 区分来源)。`moesi_gpu` 虽有数据两来源(peer `M` 态 / 内存)但**对协议引擎可见、stub 不需要** → 事实前提成立、需求不成立 |
| **结论层级** | **声明层裁定**(`moesi_gpu` 尚无实现)→ 同日 **PoC S2 实测确认**(角色 = 确认 + 回归门;Entry #16) |
| **`perm` 形态约束**(Q-3b) | 新字段**必须**表达「`UNIQUE` 可静默升 `WRITEBACK`」这一**具体**语义,**非**泛化布尔(`O→M` 走 `INVALIDATE` 是**显式**升级,触发条件不同) |
| **后续动作与排期** | 重评估 (β) / `perm` 判别位 → **Stage 1**(登记 `S1-7`);`protocol_version` **不升版**;`protocol_instance.schema.json` **本批不改**。**A6 已闭合** |

### 13.2 未变更项(明示)

> §4.3 的 6 条 `INV-SC1` ~ `INV-SC6` · §3 的 10 条契约测试清单 · 本 ADR 其余正文 —— **零改动**;
> §7 两条判据的**定义句** —— **逐字保留**(本批只刷新**状态陈述**与**结构表述**);
> `ADR-CEP-13` `INV-CEP-13-IC2` 的 (a)(b) 判据定义 · `protocol_instance.schema.json` 的 `perm` 4 值锁 —— **零改动**
> (应用口径注记记于 `ADR-CEP-13` 的 **Status Update**,不在本 ADR 复制)
>
> **变更史**:判据 2 原文逐字引用见上表「原文」行;本条 §7 刷新授权与理由见台账 **Entry #18** ——
> 本节为三次 adr-amendment(#12 / #13 / #18)的**收敛结果**,过程记录归台账,不在本 ADR 内累积。

---

## 14. Status Update(2026-10-25,per 台账 Entry #58)

> **授权**:Entry #58(队列 #3 建 change + M-4 行为侧决策落盘)。
> **口径**:本节是 **§10「关联 ADR / OpenSpec」的后续 OpenSpec 命名**的**当前状态** —— **§10 正文零改动**(per ADR 不可变 + Status Update 先例)。

### 14.1 §10 的 `-base` / `-impl` 二分 —— **已作废**

| 项 | 内容 |
|---|---|
| **原文**(§10 末段) | 「后续 OpenSpec(架构师不写,builder 阶段):`cpptlm-cep-stub-cache-core-base`(P1 实施 change,1 KPI slot,doc-only + 测试)· `cpptlm-cep-stub-cache-core-impl`(P2 实施 change,1 KPI slot)」 |
| **§10 正文** | **零改动**(逐字保留) |
| **§10 当前状态** | ⛔ **已作废** —— 两个后续 OpenSpec 名**永久失指**。**唯一**的后续 OpenSpec = **`cpptlm-cep-stub-cache-core`**(单 change,1 KPI slot) |
| **落地位置** | `openspec/changes/archive/2026-10-25-cpptlm-cep-stub-cache-core/`(✅ **已完成归档**,2026-10-25;tasks **36/36** 全勾;2 个 delta capability `cep-vc-mapping-contract` / `cep-stub-cache-core` **已合并**进 `openspec/specs/`) |
| **裁决日** | 2026-10-25(DRI 两问:① 命名 / KPI slot ② 范围切分) |

**作废理由(3 条)**:

1. **`obj-cep-platform §4.0` 排队表是实施路径的唯一权威视图** —— 该表自 2026-10-21 重排起只排**一个** `cpptlm-cep-stub-cache-core`(Stage 1 / 2027-Q2 / 8 周)。
2. **算术**:`ADR-CEP-00 §2 Decision 3` 是「**11 个 change,串行 11 季度**」的治理真源 —— 拆成 2 个 change 会破该算术(12 个 change)。
3. **M-4 前置不能与实现分离**:M-4(传输层 `CATEGORY_*` → VC 映射的行为侧决策)是 stub cache 的**准入前置** —— stub 是 CEP 第一个会产生「新断言固化现状语义」的实现型 change;拆开会让 M-4 在**没有真实消费者**的真空里被裁决。

**替代形态**:单一 change 的 **双 Phase** —— **Phase 0** = M-4 决策落盘 + 契约化(delta capability `cep-vc-mapping-contract`);**Phase 1** = stub cache core 实现(delta capability `cep-stub-cache-core`)。

**M-4 决策结论摘要**(详见该 change 的 design.md D2 ~ D9):

| # | 裁定 |
|---|---|
| 协议层 | credit **不独占** VC —— 该问题**已**被跨仓权威关闭(ArchForge `32 号 §6.0.1` 排除表),本仓**不重新裁决** |
| 传输层 | **保持索引对齐**,**不建**显式映射表(显式映射表归队列 #6) |
| 语义正名 | `VC_DAT` = **预留 DAT 桶**(当前**恒 0** —— 实测该桶在所有真实路径中无流量) |
| 冲突输入 | `vc_id` 与 `flit_category` 冲突时,计数归 `flit_category`、编码归 `vc_id`,传输层**不仲裁**(仲裁属 adapter 层) |
| 桶名 / accessor | **不改名、不弃用**(`VC_DAT` 已进入 `chip_select=(vc<<4)|src` 的跨模块 wire 编码契约) |
| 冻结面 | `include/tlm/cep/fabric.schema.json` 的 `vc_count.maximum=4` **不需要动** —— 冻结面改动仅本 ADR 的本 Status Update 段 |

### 14.2 未变更项(明示)

§2 决策 1 ~ 4(6 接口 / 双端口形态 / 折叠映射表 / bypass 模式)· §3 的 **10** 条契约测试清单 · §4.1 的 5 态状态机 · §4.3 的 **6** 条 `INV-SC1` ~ `INV-SC6` · `INV-CEP-05-IC1` —— **零改动**。

> **变更史**:§10 原文逐字引用见上表「原文」行;本条作废授权与理由见台账 **Entry #58** —— 过程记录归台账,不在本 ADR 内累积。

## 15. Status Update(2026-10-26,per 台账 Entry #71)—— §13.1 的「Stage 1 登记 `S1-7`」**落地载体确认**

> **性质**: 追加式修订(per AGENTS.md「ADR 不可变 + Status Update」先例)—— §1 ~ §14 正文一律不改,仅登记状态变化。
> **落地载体确认**:§13.1 登记的「重评估 (β)/`perm` 判别位 → **Stage 1**(登记 `S1-7`)」—— 其 **①②(`perm` 形态变更)** 的落地载体 = 队列 #6 `cpptlm-cep-moesi-gpu-adapter`;③(β) 重新评估已由队列 #4 消费(per Entry #64)。**载体与「唯一真实消费者」同 change**(per DRI 三问裁决②,Entry #71)—— 理由:`moesi_gpu` 是 `perm` 演进的**唯一**需求来源(§13.1 判据 2 已触发),若由不需要该演进的 `chi-rnf-subset` 承载 ⇒ schema 在**无消费者**的真空里演进 = `Entry #58` 已拒绝的形态。
> **「`protocol_instance.schema.json` 本批不改」的**本批**口径澄清**:§13.1 的「本批不改」指 2026-10-22 的 A6 批;**本 change 是新批次**,但**主动选择仍不改**(落**独立声明源** `perm_upgrades.json` + schema)⇒ **该文件与本 ADR 的 4 值锁口径零 diff** —— 此为**主动决策**,非遗漏。
> **未变更项(明示)**:§7 两条 α 失效判据的**定义句**(逐字保留)· §13.1 的**判据 2 状态值**(**已触发**,仍为唯一权威)· §4.3 的 6 条 `INV-SC1` ~ `INV-SC6` · §10 / §14 的既有裁决 —— **全部零改动**。
> **§14.1 引述的「11 个 change,串行 11 季度」**:该算术已由 **Entry #71** 扩至 **13**(见 `ADR-CEP-00 §2 Decision 3` 的 2026-10-26 增补);**§14.1 正文保留为历史快照不回改**(其作废理由的逻辑不因算术扩增而失效 —— 拆成 2 个 change 会破算术这一点仍成立)。
> **台账**:`.rddf/roadmap/objectives/obj-cep-platform.md §11` **Entry #71**
> **冻结面**:本文件属 M1 冻结面,本次追加已走授权闸(见 Entry #71)。

---

## Status Update(2026-11-09,per 台账 Entry #314)—— **签发**(v1.0)

> **授权**:台账 `.rddf/roadmap/objectives/obj-cep-platform.md` §11 **Entry #314**(`[adr-amendment]` + 冻结面五步授权链)。
> **本次签发 = oracle 裁决 C-3.2 的**两步**动作**:① **补顶层 `## Verification` 章**(签发前置,per C-3.3 —— 该章此前缺失 ⇒ 本 ADR 长期停在 🟡);② **原地更新 header 的 `> **状态**:` 元数据行**(唯一豁免行)+ 追加本段。⛔ **决策内容一字未动**。

### ① 签发前置(逐条达成)

| 前置 | 达成证据 |
|---|---|
| ① **顶层 Verification 章**存在且位于**正文**(首个 `## Status Update` 之前) | 本文件 `## Verification(前瞻判据 · 可勾选 —— **不是**已跑完的实测日志)` 章 · ADR 结构闸 `scripts/test/cep_adr_structural_check.sh` 判**合规** |
| ② 每条判据的**载体 + 归因 id 逐条实证** | 载体文件与断言位置已对 `test/cep_invariant_assertion_map.json` 逐条核对;**判据非空谈**:毒化实测 1 例(`PcieEndpointTLM` 的 `[[deprecated]]` 移除 ⇒ 载体 `test_cep_engine_and_numbering_contract.cc:233` 按**正确原因**变红;恢复后绿 —— per Entry #314 ③) |
| ③ **oracle → critic 双审** | oracle **PASS-WITH-NOTES**(4 must-fix 全处置)· critic **APPROVE_WITH_CONDITIONS**(0 BLOCKER · 1 SHOULD_FIX 已闭合)· 处置明细 = Entry #314 ② |
| ④ 台账授权 | **Entry #314** |
| ⑤ 冻结面五步授权链 | 产物 commit → `cep_freeze_check.sh --update --authorized-by "Entry #314"` → **清单单独 commit** → **无参复验** |

### ② 签发后的边界(逐字)

- ⛔ **决策内容未动**:既有正文(§1 ~ 末个编号节)与既有 `## Status Update` 段**逐字未变**;正文的**唯一**变更是**新增** `## Verification` 章(签发前置)。
- ⛔ **不宣称判据已达成**:Verification 章是**前瞻判据**(签发后随 ADR 冻结),**不是**实测日志;每条载体状态以该章「载体状态汇总」为准;`test/cep_adr_structural_deferrals.json` 的 `pending_invariant_ids` 所登记项**仍是缺口**。
- ⛔ `B3b-2` **维持 0/4**。
- 📌 **本 ADR 自此不可变**:此后任何修改**只**能以追加 `## Status Update` 段的形式进行,且走冻结面授权链。

**关联**:台账 **Entry #314**(授权 + 双审处置)· **#307**(4 项裁决:C-3.2 / C-3.3 / C-1)· **#313**(T3 登记表)· **#312**(T2 新 spec 入冻结集)· `test/cep_adr_structural_deferrals.json` · `scripts/test/cep_adr_structural_check.sh`

## Status Update 2026-12-27 —— 「`ADR-X.1` 命名沿用」2 处指针解析(文件已归档 · 机制已被 `ADR-X.20` 取代)

> **性质**: 纯**指针解析登记**(append-only · per `AGENTS.md`「ADR 不可变 + Status Update」先例)。⛔ **§1 ~ §末个编号节正文一律不改**(含 §3 契约表 `INV-SC4` 行与 §关联 行)· ⛔ 不新增 invariant 编号 · ⛔ 不 reopen 任何决策 · ⛔ 本段**不新增**任何 SHALL/判据。
> **旧指针(逐字,2 处)**: §4.3 接口一致性不变量（`INV-SC4` 行） —— 「**INV-SC4** | completion 与 request 严格配对(无 unsolicited completion);`txn_id` 沿用 `ADR-X.1-transaction-id.md` snake_case 命名」· §10 关联 —— 「`ADR-X.1-transaction-id.md`(txn_id 命名空间)」
> **归档位置**: `docs-archived/adr/ADR-X.1-transaction-id.md` —— 2026-12-25 用户显式裁决按 `ADR-GOV-01` D4(Tier 3)移入;登记见 `docs/adr/README.md` §6.3 与 `docs-archived/adr/README.md`
> **现行真源**: 事务身份的**唯一真源 + 唯一线上投影** = `ADR-X.20`(唯一真源 `TransactionTracker` + 唯一线上投影 `TxnBlock`);「`txn_id` 命名空间沿用」的**历史记录**保留于 `ADR-X.6` §2
> **语义现状**: 2 处引用的是**命名约定**(`txn_id` snake_case)⇒ ⛔ `INV-SC4` 的契约内容不受影响;但文件指针已失效,且 `ADR-X.1` 的**存储/传播机制**已被 `ADR-X.20` D2/D4 部分取代(`stream_id` 静默回退取消 + `TransactionContextExt` 身份职责退役,`include/core/packet.hh:100-120`)⇒ ⛔ 不得再据 `ADR-X.1` 的机制描述推断本 ADR 的身份契约；身份真源见 `ADR-X.20`（`TxnBlock.handle` / `txn_handle`）
> **规则依据**: `ADR-GOV-02` D1(b)+ D5(冻结面指针解析只走文末 SU)+ D2(I 类载体)
