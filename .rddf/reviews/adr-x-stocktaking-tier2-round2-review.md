# ADR-X 存量重整 — Tier 2 第二批（ADR-X.18 / X.20 / X.22 / X.23 / X.24 / X.25）双审记录

- 对象：`ADR-X.18-tlm-unit-forward-direction-contract.md` · `ADR-X.20-tlm-unit-transaction-kernel.md` · `ADR-X.22-tlm-unit-assembly-surface-contract.md` · `ADR-X.23-tlm-unit-port-ownership-lifecycle.md` · `ADR-X.24-module-group-assembly-scope.md` · `ADR-X.25-tlm-unit-general-infrastructure.md`（Tier 2 · SU 决策口径回写 / Decision+Verification 段活路径与锚点 · ADR-GOV-01 D2/D3(b)/D5/V-GOV-2/V-GOV-4）
- 日期：2026-12-25
- 依据：`docs/adr/ADR-GOV-01-adr-factual-revision-policy.md` D0 / D2 / D3(b) / D5 / D7 · 各 ADR 既有 `## Status Update`（X.18 2026-12-18/2026-12-20/2026-12-24；X.20 2026-12-04/2026-12-20；X.22 2026-12-15；X.24 2026-12-15）· `docs/adr/README.md` §6.1
- 登记表：`.rddf/reviews/adr-x-stocktaking-path-registry.tsv`（90 行：活指针 51 已消解〔Tier 1a 42 + Tier 2 9〕/ 历史引文 28 / 豁免 9 / 改名记录 2；活指针旧路径 **0**）

## 改动（diff · 6 files · +38/-24）

| ADR | 回写 / 勘误 | 依据 |
|---|---|---|
| `X.18` | D7 / B-5 / E-2 / E-3 / V-12 回写多入向/自发事务/外部跳 N outstanding 口径；**保留“本文侧仍为残余限制”**（未放宽/未删 SHALL） | 2026-12-20 SU ①/②/④ + 2026-12-24 SU（残余限制现行状态不变）+ 2026-12-18 SU 残余 #2/#3 |
| `X.20` | D7 冻结范围 3 处路径 `tlm/`→`tlm_legacy/` + D7「两条通道」条加 d7 前时间定语/现状；V-25 判据形式按 **2026-12-04 SU**（同一配对通道）+ 2026-12-20 SU ③（Packet 链路 N outstanding） | ADR-GOV-01 D2（冻结清单禁区 ⇒ Tier 2）+ 2026-12-04 SU + 2026-12-20 SU ③ |
| `X.22` | V22-20 “两组 5 路径”→ **有效 4 头**（`pcie_endpoint_ip.hh` 移出）；机器锁/IC5 假绿加**时间定语**（2026-12-15 SU 裁定时 / 2026-12-11 回填时点）并补 d7 AC-2/AC-3 后现状（历史事实保留） | 2026-12-15 SU 裁定 + precedence |
| `X.23` | F-20 路径前缀修正 `:319`（行号未变）+ **如实补记锚点口径**（`:319` = `!= nullptr` 分支内读形式 memcpy；实测入口 `test_vram_controller_tlm.cc:167`；精确溢出点未复核，⛔ 不作当前可复现证据；不臆造分支方向） | ADR-GOV-01 D2/V-GOV-4 + `.rddf/reviews/ADR-X.23.md` V23-4 可达成性条 |
| `X.24` | 选项对比 `:99-100` 冻结面判定 + V24-7 同步回写为有效 4 头；保留“5 路径取证为超集”历史事实 | 2026-12-15 SU（裁定 + 保留 + 边界） |
| `X.25` | V25-9 4 冻结头清单 2 处旧路径 → `include/tlm_legacy/gpu/`（成员集合不变） | 路径登记表 + ADR-GOV-01 D2（Verification/冻结清单） |

- 既有 `## Status Update` 原文**零改动**（SU 永久 append-only）。⛔ 不改决策实质/判据集合/`[x]` 状态/SHALL 义务集合；⛔ 不做 Tier 3 归档。

## oracle（审查域: 其他审查 · 3 轮）

### 第 1 轮 —— `判定: REJECT`（4 项 finding）
1. **高影响** `X.23` F-20 新锚点与源码相反 + 修订记录自相矛盾（把 `!= nullptr` 分支内读形式 memcpy 写成 `== nullptr` 分支）。
2. **中高** `X.22`/`X.20` 把 SU 时点机器状态写成当前状态（frozen/must_not_change/IC5 假绿已被 d7 解除/修正）。
3. **中高** consolidation 未闭合：`X.18` D7 仍写“不裁自发事务/不放开外部跳多笔并发”；`X.24` `:99-100` 仍写“两组 5 路径”。
4. **归因** `X.20` V-25 的 SU 日期误写 2026-12-11（实际为 **2026-12-04**）。
**另裁定（维持）**：D3(b) consolidation 与 2026-12-15 SU “不重写”边界条款**不冲突**（ADR-GOV-01 后签发）。

### 处置（逐条）
1. X.23 改为如实口径（`:319` 行号未变 + 读形式 memcpy + `!= nullptr` 分支内 + 实测入口测试侧 + 精确溢出点未复核/不臆造分支方向）；修订记录同步。
2. X.22/X.20 全部加时间定语（“2026-12-15（d7 实施前 / SU 裁定时）/ 2026-12-11 回填时点”）+ 补 d7 AC-2/AC-3 后现状；历史事实保留。
3. X.18 D7 末句补 N outstanding（2026-12-20 SU ④）；X.24 `:99-100` 回写为有效 4 头；X.18/X.24 修订记录覆盖范围补齐（D7/SU④、`:99-100`+V24-7）。
4. X.20 正文+等价性+依据统一改为 2026-12-04 SU。

### 第 2 轮 —— `判定: REJECT`（Finding 3 部分未闭合：3a/3b/3c）
3a X.18 D7 末句未回写 SU ④ / 3b X.18 修订记录未覆盖 D7+SU④ / 3c X.24 修订记录未覆盖 `:99-100`。→ 已全部处置（D7 末句补 N outstanding；两份修订记录补覆盖范围与三段等价）。

### 第 3 轮（复审·仅验 Finding 3）—— `判定: APPROVE`
3a/3b/3c **全部闭合**（D7 含 Packet 链路 N outstanding + 壳内 ChStream 单 outstanding + D4 不变；X.18 修订记录覆盖 D7 且补 SU ①/②/④；X.24 修订记录覆盖 `:99-100`+V24-7）。

## critic（profile: arch）—— `APPROVE_WITH_CONDITIONS` · 0 BLOCKER · `mergeable: yes` · `scope_exceeded: false`
- 逐项核对：X.18 ↔ 2026-12-20 SU ①/②/④ + X.25 D25-3/D25-7 + 2026-12-18/2026-12-24 SU 一致，未删 SHALL；X.20 V-25 ↔ 2026-12-04 SU + 2026-12-20 SU ③ 一致（日期已纠正）；X.22 ↔ 2026-12-15 SU（4 头/移出/假绿历史事实/precedence）一致；X.24 ↔ 2026-12-15 SU 一致；X.23 F-20 如实（`:319` 读形式 memcpy、`!= nullptr` 分支内、实测入口测试侧、未臆造）；X.25 仅路径前缀、成员集合不变。X.20/X.22 时点陈述与源码实测一致（frozen 3 头 / A-13 4 头 / IC5 载体 3 头）。
- SHOULD_FIX（已处置）：X.20 修订记录 ① 漏列 D7 行 130 的时间定语 + d7 AC-2 现状补记 —— **已补入记录**（commit 前修正）。NIT：X.18 D7 “由 … SU ④ 扩展”措辞略越权（语义无误）—— 记录，不改判据文本。

## 机械检查 / consumer
- `docs_adr_revision_check.sh` 24 份 0 违规；`--self-test` 15/15；`gen_adr_index --check` rc=0；`docs_adr_index_check` 63 份绿；`docs_sync --strict` 绿；`agents_md_lint --all --strict` 绿。
- Catch2：`[tlm_unit]` 260/2704 ✅ · `[json-assembly]` 87/474 ✅ · `[assembly-scope]` 21/142 ✅ · `[x18-v12]` 1/68 ✅；`cep_freeze_check.sh` 105 产物 hash 一致 ✅。
- 活引用旧路径：0（登记表 51/51 已消解）。

## 状态
oracle R1 REJECT（4）→ R2 REJECT（Finding 3 部分）→ R3 APPROVE；critic APPROVE_WITH_CONDITIONS（SHOULD_FIX 已处置）⇒ **本批 6 份 ADR Tier 2 回写通过**。
