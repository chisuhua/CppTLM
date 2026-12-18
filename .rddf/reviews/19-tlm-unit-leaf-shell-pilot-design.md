# 审稿记录 — `docs/architecture/19-tlm-unit-leaf-shell-pilot-design.md`（P5 叶子壳化试点）

- **产物**: 架构设计文档 `docs/architecture/19-tlm-unit-leaf-shell-pilot-design.md`（v0.2.1，Draft）
- **档位**: `arch`
- **日期**: 2026-12-18
- **审查者**: metis（gap 分析 · 1 轮）· oracle（v0.1 判定 **REJECT** → v0.2 修订 → 聚焦复审 **BLOCKER-1** → v0.2.1 **APPROVE**）· critic（arch 档 · 1 轮 · **APPROVE** · mergeable: yes · scope_exceeded: false）
- **状态**: 设计已审（Draft，待 planner 立项）

## 一、metis gap 分析处置（v0.1 前 · 1 轮）

| 发现 | 处置 |
|---|---|
| 「ChStream Bundle 接口经壳对外」与「对外仅 Packet」字面冲突；「旧直连路径下线」试点口径无定 | 写入 §1 缺口/§2 非目标/§3.5；doc15 §7 P5 措辞修订列入 V-P5-8（已随设计落盘） |
| `size ↔ len` 与 `payload_len ≠ size` 注释冲突；Packet 面无独立协议 size | §3.3 钉死 `L := TxnBlock.len`、试点口径 `size == len`（≤8）、O-3 + V-P5-8 ADR SU 登记 |
| 读写三载体（`Packet::cmd` / payload cmd / `is_write`）需仲裁；`CMD_INVALID` 兼容面 | §3.3 单一真源 `Packet::cmd`、`CMD_INVALID` fail-loud；R-1 既有 AC-14 / M4-AC3 同步更新 |
| `outputs` 泄漏守卫落点（声明期 + 连接期）与误伤面 | §3.4 两落点；V-P5-3/V-P5-4 负例 + 正控 |
| AC-14 全零夹具 ⇒ 删映射仍绿（假绿） | V-P5-1 多地址写/交叉读/未写读 0 + spy 叶夹具逐字段变异表（见 oracle 轮修订） |
| 账本污染（decode 已 upsert）与响应 `acquire()` 后 RAII | §3.3 前置校验方案 A；V-P5-2 账本零残留与双释放断言 |
| `TlmUnitPacketShell` 零参数准入 ⇒ 映射不可做 params | §2.2 非目标；§3.2 零参数准入保持 |
| `configs/tlm_unit_packet_shell.json` 被 AC-14 三例 + M4-AC3 复用；候选数用例 | §3.4 示例配置**不换叶**（仅删 `outputs`）+ 试点配置独立文件；V-P5-6 |
| 跨拍在途无法用同拍 `CacheTLM` 触发 | V-P5-5 用延迟响应测试叶；实测拍数写入测试 |

## 二、oracle 审查（2 轮）

### 2.1 第 1 轮（v0.1）：**REJECT**

| finding | 级别 | 处置（v0.2） |
|---|---|---|
| P0-1：V-P5-1「删任一映射必红」被 `CacheTLM` 实现证伪（不读 `size`、`error_code` 恒 0、单地址写→读杀不死 `address`/`is_write` 变异） | P0（假绿） | V-P5-1 改多地址写不同非零值 + 交叉读 + 未写读 0 + spy 叶夹具逐字段独立变异表（含 `is_write` 恒 true 变异）；纯 `CacheTLM` 验 `is_write` 须 hit/miss stats |
| P0-2：`len == 0` 未定义 + `acquire()` 默认 256B 容量缺正控；`L > capacity` 负例被 `L≤8` 短路 | P0 | §3.3 钉死 `1 ≤ L ≤ 8`（`L==0` fail-loud）+ 校验顺序 `cmd → L≤8 → L≤capacity`；V-P5-1 增默认 256B 容量正控（len=8/4）；V-P5-2 负例 `cap=4, L=6` |
| P1-1：守卫挂点时序、Step 6 旁路、双层变异互掩；`exposed_owner_is_tlm` 而非 container 类型；`nullptr` 未定义 | P1 | §3.4 声明期挂在**本层 Step 4.5 之后、Step 5/6 之前**（内层 7a 已 mirror，早于 Step 6 exposed 预绑定）；`nullptr` 也硬错误；端口角色不限（兼容 AC-6）；连接期按 `exposed_owner_is_tlm`；V-P5-4 独立变异载体 + 非 `TlmUnit` 外层负例 |
| P1-2：拒绝路径账本污染（`decode_external_request` 已 upsert / ingress 推进水位）+ 响应 `acquire()` 后 RAII 缺口 | P1 | §3.3 校验必须在 `tracker.upsert` 前（前置结构守卫方案 A）；§3.3 响应包 RAII + `send` 前 `guard.p = nullptr` 防双释放；V-P5-2 账本零残留断言 |
| P2：跨拍在途 `CacheTLM` 无法触发；示例 JSON 钉死 | P2 | V-P5-5 改延迟响应测试叶；§3.5 试点 JSON 生产可加载 + E2E 测试内注入对端走 `connections[]` |
| P2：`ADR-X.22` SU 缺登记 | P2 | V-P5-8 增列 `ADR-X.22` SU（exposed 收窄 + `size==len` 口径 + `type_id` 仅查注册） |
| 低/可选：无 `do_reset`、C++ 直取 `getInternalInstance()`、异构已注册 `type_id` | 低 | §5 O-7 登记为已知边界 |

### 2.2 聚焦复审（v0.2 → v0.2.1）：**BLOCKER-1 → APPROVE**

- **BLOCKER-1（已闭合）**：v0.2 §3.3「前置校验」缺结构守卫（空指针 UB、报错优先级倒挂）。修订为**方案 A**：前置业务校验仅在结构守卫成立时执行（`pkt != nullptr && is_transaction_type && isRequest && payload != nullptr`，只读 `get_txn_block` 的 `handle`/`type_id` 亦须过），否则直接落入 `decode_external_request` 按既有优先级抛错；⛔ 不提前解引用 payload、⛔ 不被 `cmd`/`L` 抢报；V-P5-2 增补四条「不得抢报」断言。
- **复审结论**：**APPROVE**，0 残余 BLOCKER。NIT（`validate_block` 是否参与前置谓词）已在 §3.3 第 1 步注明「在 `decode_external_request` 内执行、不纳入前置守卫谓词」。

## 三、critic arch 档审稿（1 轮 · v0.2.1）：**APPROVE**

`mergeable: yes` · `scope_exceeded: false` · BLOCKERS: 无 · SHOULD_FIX: 无（逐项核对：`ADR-X.20` V-25 / `ADR-X.18` B-5·D7·D4 / `ADR-X.21` D3b / `ADR-X.22` 收紧不推翻既有裁决；旁路壳危害前提读码属实；选项对比/后果/回滚齐备；`L`/`cmd` 单真源自洽）。

**NITs 处置**：

| NIT | 处置 |
|---|---|
| 版本行内嵌评审轮次叙事（属审稿报告，非决策文档） | 已改 §头部 `版本: 0.2.1（2026-12-18）`；轮次叙事只留本记录 |
| `docs/architecture/README.md` 19 行状态「v0.1 Draft（待审稿）」与文档不同步 | 已更新为「v0.2.1 Draft（设计已审：oracle + critic APPROVE；待 planner 立项）」 |
| §3.4「建立独立试点配置更稳妥」与 V-P5-6「示例配置删 outputs 后仍绿」两载体并存 | 已裁定并统一：示例配置**不换叶**、就地删 `outputs`（必须）；试点配置另建独立文件（§3.4 / §3.5 / V-P5-6 同步） |

**critic 验证建议（交 builder / verifier，本记录只登记）**：
- 确认 `CacheTLM` 的 mirror 标签恰为 `req_in`/`resp_out`（壳候选判定按标签取；最小 `run_factory` JSON 可证）。
- 旁路路径预修复复现（现配置补一条引用 `shell.req_out` 的连接 ⇒ 应见到通用 exposed ChStream 直连成功，证明守卫修的是真洞）。
- 改 `configs/tlm_unit_packet_shell.json` 后 `[tlm_unit][json-assembly]`（AC-14 三例 + M4-AC3）回归。
- `PacketPool::acquire_with_min_size(4)`（B17 参数化）可用于构造 V-P5-2 的 `cap=4, L=6`。
- 零回归集：`[tlm_unit]` + `--list-types` 双二进制取证。

## 四、审查结论与交办

- **判定**：设计 **APPROVE**（oracle + critic；0 BLOCKER），文档保持 Draft（待立项），可交 planner 以 `backlog: cpptlm-tlm-unit-p5-leaf-shell-pilot` 起草 improvement / 立项（§6 V-P5-1~V-P5-8 回填 change AC 编号）。
- **本设计不需新 ADR**：`ADR-X.22` 的 exposed 收窄 / `size == len` 试点口径 / `type_id` 仅查注册，由 V-P5-8 的 `ADR-X.22` SU + main spec delta 承载。
- **已随设计落盘的同步**：`docs/architecture/15-tlm-unit-architecture.md` §7 P5 行措辞 + §9 相关文档；`docs/architecture/16-tlm-unit-subtopology-system-design.md` §5 D6 行 + §8 相关文档；`docs/architecture/README.md` 19 号索引行。
