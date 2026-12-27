# ADR-CEP-00A: Coherence Exploration Platform 真源章节映射表

> **状态**: 🟡 起草中(v0.6)
> **日期**: 2026-10-20(v0.5 修订)
> **作者**: CppTLM build agent(architect mode)
> **作用域**: **CEP 系列 ADR 引用的真源文档章节映射单一真源**,解 oracle B2-2/B2-3 锚点集群问题
> **关联真源**:
> - 真源 1:`docs/architecture/06-inter-module-network.md` v0.4
> - 真源 1:`docs/architecture/06-bis-coherence-as-network-extension.md` v0.3
> - 真源 1:`docs/architecture/01-hybrid-architecture-v2.1.md` v2.1.10
> - 真源 3:同系列 ADR 互引见本 ADR 文末「## N. 关联 ADR / 后续」节

---

## 1. 背景

### 1.1 问题

CEP 系列 ADR(CEP-00 ~ CEP-05)在 v0.1/v0.2 起草过程中,**对真源文档章节引用存在系统性失锚**:

| 引用错误 | 实证 | 影响 |
|---------|------|------|
| "06-bis §7.8 P2-P5" | §7.8 实为"v0.3 总 KPI 调整"(per `06-bis:653`);P2@`06-bis:621` / P3@`:634` / P3.5@`:638` / P4@`:645` / P5@`:649` | 5 份 ADR 共 9 处 supersede 范围失锚 |
| "06-bis §11.5 P3-P6" | §11.5 实为"相关测试"(per `06-bis:794`);且 06-bis 无 P6 | 2 处头部残留 |
| "ADR-I01" | 不存在 | 4 处引用落空 |
| "ADR-G04" | 不存在 | 1 处引用落空 |
| "06 §15.4 P3 Stub Cache 5 接口" | §15.4 P3 实为 SnoopFilter(per `06:1213-1222`)| 2 处引用失锚 |

**根因**:起草者依赖回忆而非 grep 实证;AGENTS.md "真源原则"要求"引用必须真实" — 这是 ADR 起草的硬约束。

### 1.2 修复方法

**长期**(`scripts/test/docs_sync_check.sh` 增加 ADR 锚点 lint) + **短期**(本 ADR):

1. **本 ADR 作为"真源章节映射"单一真源** — 所有 CEP 系列 ADR 引用真源文档章节时,必须先查本表确认章节存在
2. **每条映射含 3 字段**:真源文档路径 / 章节号 / 章节标题(从真实文件 grep 提取)
3. **章节不存在 = 标 `(伪引, 本 ADR 不收录)`** — 起草时禁止引用

---

## 2. 决策

### 决策 1:本 ADR 作为 CEP 系列 ADR 真源引用的"单一真源"

任何 CEP 系列 ADR(v0.3 及以后)的"关联真源"或"参考章节"引用,必须先查本 ADR 确认章节存在。若章节不存在,引用视为**伪引**,本 ADR 不收录,起草者必须重新选择锚点或声明"首次定义"。

### 决策 2:不变量 CEP-00A-IC1(机器可查)

```text
CEN-00A-IC1: CEP 系列 ADR 引用的所有真源文档章节号,必须在 ADR-CEP-00A §3 表中存在;
否则视为伪引,机器可查(grep 引用章节号 + grep 本表章节号 = 必须命中)。
```

**实施机制**:可作为 `scripts/test/docs_sync_check.sh` 后续 lint。

### 决策 3:章节标题从真源文件 grep 提取,不允许凭记忆

**未来 ADR 起草流程**:

1. 起草 ADR 时,所有真源章节引用先用 `grep -n "^## \|^### "` 提取章节号 + 标题
2. 复制 3 字段到本表(路径 / 章节号 / 标题)
3. ADR 正文从本表 cross-ref 章节,不允许直接写章节号

---

## 3. 真源章节映射表

### 3.1 `docs/architecture/06-inter-module-network.md` v0.4

| 章节号 | 章节标题 | 行号 | 用途 |
|--------|---------|------|------|
| §1.1 | **用户使用场景(源自 4 轮讨论锁定)**(per oracle B3-3 实证 — 非"通信框架层")| 行 75 | **不用于真源 1 canonical 6 层**(错引自此)|
| §2.1 | 6 层结构(L1-L6)对齐 | 行 110-151 | 真源 1 canonical 6 层模型 — **与 CEP 6 层架构正交共存** |
| §4.1 | seam 在 L5 Bundle ↔ L4 StreamAdapter 之间 | 行 328+ | seam 锚点 |
| §4.4 | ProtocolBridge<InB, OutB, Ordered> | 行 365-414 | 真源 3 沿用(协议桥模板) |
| §4.7 | **不存在**(06 §4 仅至 §4.5,行 417)| — | **per oracle B3-5 实证,simulation_mode 真源在 §5.1 + 01-hybrid §4.7** |
| §5.1 | 单一 JSON 维度: `simulation_mode` | 行 436 | **simulation_mode 真源之一**(per B3-5)|
| §5.2 | 不引入 network.mode 字段 | 行 451 | 真源 1 拒绝 network.mode 的依据 |
| §15.1 | Coherence 演进总览 | 行 1170-1179 | ArchForge coherence 文档清单引用 — **无 10 条流清单**(per B1)|
| §15.4 | **Coherence 演进推进路径(P2.0-P5,**无 P6**)** | 行 1213-1222 | **per oracle B3-7 实证 — 与 06-bis §7 编号一致,无 P6** |
| §15.4 P2.0 | CoherenceProtocol C++ 实现 | 行 ~1215 | 阶段定义 |
| §15.4 P2.1 | CoherenceBridge C++ 实施 | 行 ~1217 | 阶段定义 |
| §15.4 P3 | SnoopFilter + MesiGpuProtocol | 行 ~1219 | **非 Stub Cache**|
| §15.4 P3.5 | JSON 端口路径打通 | 行 ~1220 | 阶段定义 |
| §15.4 P4 | CHI 完整协议支持 | 行 ~1221 | 阶段定义 |
| §15.4 P5 | IOMMU 集成 | 行 ~1222 | 阶段定义 |
| §11.4 | 主 roadmap 表 P3/P3.5/P4/P5/P6 | 行 951+ | **与 §15.4 编号不一致(P6 不在 §15.4)**,以 §15.4 为准(per NUMBER-MAP §2 Decision 3) |

### 3.2 `docs/architecture/06-bis-coherence-as-network-extension.md` v0.3(行号实证 per oracle B3-2 修订)

| 章节号 | 章节标题 | 行号 | 用途 |
|--------|---------|------|------|
| §1.1 | 跨仓分工(ArchForge 设计 + CppTLM 实施)| 行 66-76 | 跨仓治理依据 |
| §2.1 | 跨仓分工契约 | — | ArchForge = 设计真源,CppTLM = 实施责任 |
| §2.2 | 与 ArchForge 的同步契约 | 行 130 | 跨仓同步依据(per S6 补充)|
| §2.3 | **命名空间一致性**(非 D-5)| 行 138-150 | **06-bis 不存在 D-5 Sharer Tracker 接口**(per B5)|
| §3.4 | 选 C: programmatic bridge + 与 active Draft 豁免条款 | 行 202+ | supersede 候选 — 06-bis §3.4 无 Fabric Collective 候选(per N10)|
| §5 | coherence_bundles(SnoopProbe/SnoopRespBundle/CoherenceMsg)| 行 378-540 | 真源 3 沿用;**无 non-cacheable 概念**(per B10)|
| §5.2 | `struct SnoopProbe: public bundle_base` | `06-bis:411` | 真源 3 沿用 |
| §5.3 | SnoopRespBundle 字段定义 | `06-bis:456` | 真源 3 沿用 |
| §5.4 | CoherenceMsg Bundle | `06-bis:475` | 真源 3 沿用 |
| §5.5 | 命名空间 + 命名 + 类型 一致性 | `06-bis:493` | 命名空间一致性 |
| **§7.3** | **P2.0 + P2.1 合并节**(per oracle B3-2 实证:实为 P2 拆分 P2.0/P2.1) | 行 620-630 | 阶段范围定义 |
| **§7.4** | **P3** — SnoopFilter + MesiGpu + translate_snoop | 行 ~634 | 阶段范围定义 |
| **§7.5** | **P3.5** — JSON 端口路径打通 + Python 工厂 | 行 ~638 | 阶段范围定义 |
| **§7.6** | **P4** — CHI 完整协议 | 行 ~645 | 阶段范围定义 |
| **§7.7** | **P5** — IOMMU + 跨 vendor | 行 ~649 | 阶段范围定义 |
| **§7.8** | **v0.3 总 KPI 调整 — 串行激活,并发 ≤ 1** | 行 ~653 | **KPI 串行约束**,非阶段范围(per B2-2) |
| §11.5 | **相关测试**(非 P3-P6 演进路线)| `06-bis:794` | **06-bis 不存在 P3-P6 章节**(per B2-3) |
| §12.1 | v0.3 修订明细 | `06-bis:845` | 修订历史(per N8)|

### 3.3 `docs/architecture/01-hybrid-architecture-v2.1.md` v2.1.10

| 章节号 | 章节标题 | 行号 | 用途 |
|--------|---------|------|------|
| §1.1 | **通信框架层 vs 具体总线层(v2.1.10 新增)** | 行 46 | canonical 6 层(L1-L6)— **per oracle B3-3 实证 — 真源在此,非 06 §1.1** |
| §4.7 | **实现模式枚举(未来扩展, v2.1.10 修订)** | 行 532 | **simulation_mode 真源之一**(per B3-5)|
| §4.5 | Transaction/Debug 架构 | 行 512 | (per S6 补)|

### 3.4 `include/bundles/noc_bundles_tlm.hh`(代码真源,per oracle B2-4/B3-4 实证修订)

| 字段/常量 | 行号 | 用途 |
|----------|------|------|
| `vc_id` 字段(0-3) | `noc_bundles_tlm.hh:38` | **通道隔离正解字段**|
| `flit_type` 字段 | `:39` | "0=HEAD, 1=BODY, 2=TAIL, 3=HEAD_TAIL"(**非 flit_category,per B3-4 实证**)|
| `flit_index` 字段 | `:40` | 分组索引 |
| `flit_category` 注释 | `:45` | "0=REQUEST, 1=RESPONSE" 注释过时,漏 CREDIT |
| `CATEGORY_REQUEST = 0` | `:60-62` | 实证|
| `CATEGORY_RESPONSE = 1` | `:60-62` | 实证 |
| `CATEGORY_CREDIT = 2` | `:60-62` | 实证 |

### 3.5 `include/tlm/cache_tlm.hh:35`(A13 待审)

| 字段 | 用途 |
|------|------|
| 现有 CacheTLM API 入口 | 待 A13 议题(CEP-15)决议 |

### 3.6 `include/bundles/coherence_bundles_tlm.hh`(**文件不存在**,per metis G3)

| 字段 | 用途 |
|------|------|
| `bundles::coherence_bundles_tlm.hh` 路径 | **不存在**;仅 `include/bundles/` 下 17 个其他 bundle 文件 |
| 引用建议 | 改为"待创建"或"per ADR-CEP-03 §5 沿用 + 待 P3 创建" |

### 3.7 `docs/adr/ADR-X.1-transaction-id.md`(真源 3 沿用,per S4)

| 字段 | 用途 |
|------|------|
| `Packet::stream_id` + `TransactionContextExt` | 已有 transaction_id 双层同步方案 |
| 命名空间 | `txn_id`(snake_case per AGENTS.md);`TransactionContextExt` 沿用 |

### 3.8 `scripts/test/docs_sync_check.sh`

| 字段 | 用途 |
|------|------|
| `VIRTUAL_PATHS` 数组 | 跨仓 ArchForge 路径前缀 |
| 拟加 lint | ADR 锚点 lint(per oracle next_steps,本 ADR §4 实施)|

### 3.9 `docs/architecture/07-coherence-exploration-platform.md`(2026-10-20 创建,per `ADR-CEP-00 §5.2` 候选 α)

| 章节号 | 章节标题 | 用途 |
|--------|---------|------|
| §1 | 文档定位与真源关系 | CEP 与 06 L1-L6 / 06-bis 的关系(正交 vs supersede)|
| §2 | 6 层 CEP 架构 | CEP 6 层 + Fabric Collective 旁路平面 |
| §3 | canonical 10 条 Coherence Interface 流 | 流清单 + 完成纪律 + CEN-Ib1~10 |
| §4 | 67 编号位 / 66 条守门 invariant 总表 | 单一真源表(15 组;`INV-CEP-04-IC4` **唯一跳空**)|
| §5 | Bundle 与协议适配 | **2 来源族 / 16 adapter 实例**映射(工业 8 + Ruby 8;§5.1.4 候选语义落地后 20)|
| §6 | 仿真语义与集成 seam | simulation_mode + ModuleFactory 真实注册 |
| §7 | 实验输出协议 | 4 件套 + 13 必纳 metric |
| §8 | 演进路线与阶段边界 | Stage 0~3 + 阶段划分 + supersede 映射 |

---

## 4. 伪引清单(起草时禁止引用,per oracle v0.3 B3-6 + B3-7 修订)

> **本表曾登记 14 条伪引**(`ADR-I01` / `ADR-G04` / `06 §15.1` / `06-bis §2.3` / `06-bis §11.5` /
> `06 §15.4 P3` / `06 §4.7` / `06-bis §7.8` / `ADR-CEP-11` / `ADR-CEP-09` 等)——
> **截至 2026-10-20 已全部修复**(逐条修订位置见 git 历史与台账 `obj-cep-platform §11`)。
> 现行规则:**引用真源章节前必须先查本表 §3;章节不存在 = 伪引,禁止引用。**
## 5. 实施与维护

### 5.1 ADR 锚点 lint

`scripts/test/docs_sync_check.sh` 增加 ADR 锚点 lint:

```bash
# 伪代码
for adr in docs/adr/ADR-CEP-*.md; do
  # 提取 ADR 引用的真源文档章节号
  refs=$(grep -oE "(06|06-bis|01-hybrid|ADR-X\.[0-9]+|ADR-DGPU-[0-9]+) §[0-9.]+" "$adr")
  for ref in $refs; do
    doc=$(echo "$ref" | cut -d' ' -f1)
    section=$(echo "$ref" | cut -d' ' -f2)
    # 检查章节是否在本表存在
    if ! grep -q "$section" docs/adr/ADR-CEP-00A-real-source-anchor-map.md; then
      echo "BLOCKER: $adr 引用 $ref 在 ADR-CEP-00A 中无映射"
    fi
  done
done
```

### 5.2 维护原则

- **本表更新触发**:真源文档(06/06-bis/01-hybrid/NB bundles)有章节变动时
- **本表新增触发**:CEP 系列 ADR 新增引用新章节时(起草时同步)
- **本表删除触发**:真源章节删除且无引用时

---

## 6. 关联 ADR

- 基础:`ADR-CEP-00-platform-charter-and-governance.md`(归口)
- 配套:`ADR-CEP-NUMBER-MAP.md`(编号预分配)
- 配套:全部 CEP-01 ~ CEP-07 + 后续 CEP-08 ~ CEP-16(均引用本表)

---

## 7. 决策汇总

| 决策项 | 决策 | 状态 |
|--------|------|------|
| 真源章节映射 | 本 ADR 作为 CEP 系列 ADR 引用的单一真源 | ✅ 已拍板 |
| 不变量 | CEP-00A-IC1(机器可查)| ✅ 已拍板 |
| 起草流程 | 真源章节号先用 grep 提取,再写本表,再 cross-ref | ✅ 已拍板 |
| 实施机制 | `scripts/test/docs_sync_check.sh` 增加 ADR 锚点 lint | ✅ 已拍板 |
| 伪引清单 | 10 条已识别,起草时禁止引用 | ✅ 已拍板 |

---

## 8. v0.1 修订记录(本 ADR 初版)

> **变更史**:见 `.rddf/roadmap/objectives/obj-cep-platform.md` §11 台账(授权记录单一真源)。

## Status Update 2026-11-11(per 台账 Entry #338)—— **跨仓锚点治理不变量**(两类处置 + 编辑禁令)

> **性质**:末尾追加 SU(append-only)。⛔ **既有正文与既有 Status Update 段逐字未变**;⛔ **新增 invariant 数 = 0**。本 ADR 是**锚点表的 owner** ⇒ 锚点**治理规则**由本 SU 承载(⛔ 不落 `07 号` 正文,避免治理规则与被治理对象同处一文件)。

### ① 两类锚点的**处置口径**(不可混用)

| 锚点类型 | 处置 | 理由 |
|---|---|---|
| **散文引用**(如对齐清单里的 `ADR-CEP-02:55`) | 改为**节号引用**(如 `ADR-CEP-02 §X(CEN-Ib11)`) | 无机器校验,纯给人看 ⇒ 行号漂移**无感知** |
| **机器锚点块**(`cep_archforge_alignment_check.sh` 的 `(file, line, symbol)` **三元校验**) | **保留行号不动** | 设计意图 = fail-loud tripwire(故意让漂移立刻炸);且「正文不改 + SU 只追加末尾」不变量下**追加永不移动既有行号** |

### ② 治理不变量(**强制**)

> **凡在 ADR 既有行之前插入内容的编辑 = 立即破坏跨仓对齐锚点 = 禁止。**

⇒ ADR 的编辑**只允许**两种形态:
1. **「正文就地澄清」** —— **零行数变化**(只改既有行的文字);
2. **「末尾追加 Status Update 段」** —— 追加在文末。

### ③ 机器校验的**现状**(诚实边界)

| 项 | 现状 |
|---|---|
| 机器锚点块的**存在性 + 行号越界 + 符号仍在该行** | ✅ 已机器化(`cep_archforge_alignment_check.sh`,逐条 fail-loud) |
| **散文引用的节号化** | ⛔ **无机器校验** ⇒ 属人工纪律(⛔ 不得宣称已机器化) |
| 「零行数变化」形态的**检测** | ⚠️ **部分**:对齐清单的 `line` + `symbol` 组合能发现「行内容变了」,但**不能**发现「行数变了而符号仍在别处」 ⇒ **追加式是唯一稳妥形态** |

**关联**:台账 **Entry #338**(授权)· **#332**(A1 终态 DoD Go 口径裁决)· **#319**(五步链先例)· `scripts/test/cep_archforge_alignment_check.sh`(机器锚点块的三元校验实现)· `docs/implementation/2026-10-21-cep-archforge-interface-alignment.md`(机器锚点块的载体)· `07 号` §8.5(同一不变量在**治理真源 1** 的镜像面)

## Status Update 2026-12-27 —— §3.7 真源指针解析(`ADR-X.1` 已归档 · 机制已被 `ADR-X.20` 取代)

> **性质**: 纯**指针解析登记**(append-only · per `AGENTS.md`「ADR 不可变 + Status Update」先例 + 本 ADR §5.1「追加式是唯一稳妥形态」)。⛔ **§1 ~ §5 正文一律不改**(含 §3 表格行与本 ADR 的机器锚点块)· ⛔ 不新增 anchor · ⛔ 不新增 invariant 编号 · ⛔ 本段**不新增**任何 SHALL/判据。
> **旧指针(逐字)**: §3.7 标题 —— 「`docs/adr/ADR-X.1-transaction-id.md`(真源 3 沿用,per S4)」
> **归档位置**: `docs-archived/adr/ADR-X.1-transaction-id.md` —— 2026-12-25 用户显式裁决按 `ADR-GOV-01` D4(Tier 3)移入;登记见 `docs/adr/README.md` §6.3 与 `docs-archived/adr/README.md`
> **现行真源**: 事务身份的**唯一真源 + 唯一线上投影** = `ADR-X.20`(唯一真源 `TransactionTracker` + 唯一线上投影 `TxnBlock`);「`txn_id` 命名空间沿用」的**历史记录**保留于 `ADR-X.6` §2
> **语义现状**: §3.7 表格描述的「`Packet::stream_id` + `TransactionContextExt` **双层同步**方案」已被 `ADR-X.20` D2/D4 **部分取代** —— `stream_id` 的**静默回退**已取消、`TransactionContextExt` 的**身份职责**已退役(`include/core/packet.hh:100-120`)⇒ §3.7 的**机制描述**已过时;⛔ 不得再据该机制推断现行身份契约；身份真源见 `ADR-X.20`（`TxnBlock.handle` / `txn_handle`）
> **对 §4 伪引清单的关系**: 按本 ADR §4 自订规则「章节不存在 = 伪引,禁止引用」,§3.7 的文件指针自 2026-12-25 起落在**伪引**侧 ⇒ 本段给出解析(旧指针 → 归档位置 → 现行真源),⛔ 但**不改写 §3.7 表格本身**(机器锚定 + 冻结面纪律)
> **规则依据**: `ADR-GOV-02` D1(b)+ D5(冻结面指针解析只走文末 SU)+ D2(I 类载体)
