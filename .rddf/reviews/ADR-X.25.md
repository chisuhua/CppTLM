# ADR-X.25 审稿报告

- **产物**: `docs/adr/ADR-X.25-tlm-unit-general-infrastructure.md` + `docs/architecture/20-tlm-unit-design-container-infrastructure.md`（v0.3）
- **档位**: `arch`（oracle 审查域 = 其他审查）
- **审查者**: oracle（第 1 轮 + 第 2 轮复审）→ critic（第 1 轮）
- **结论**: oracle 第 1 轮 **REJECT**（4 BLOCKER）→ 第 2 轮复审 **REJECT**（B3/B4 闭合；B1/B2 未闭合，并引入两处新矛盾）→ v0.3 定点修订 → critic 第 1 轮 **APPROVE_WITH_CONDITIONS**（`mergeable: yes` / `scope_exceeded: false` / 0 BLOCKER；2 SHOULD_FIX + 2 NIT）
- **预算**: oracle 1 + 1 复审（ADR 级，已用 2/2）；critic 1（ADR 级 1 轮，BLOCKER 允许 1 次复审 — 未触发，已用 1/2）；oracle 意图检查点 metis 0 轮（意图文本由用户 2026-12-19 澄清直接给出，无需 metis 猜意图）

> 本文件为**过程日志**（审稿轮次与 finding），⛔ 不进 ADR 正文（per `docs/adr/README.md` §7.1/§7.2 与仓级文档卫生纪律）。

---

## 一、oracle 第 1 轮（REJECT）

| # | Finding | 严重度 | 处置 |
|:--:|---|---|---|
| B1 | 连接模式未显式；canonical 双向 pair 与 `PacketDirection` 单桶入图矛盾 ⇒ 需显式连接模式 + 双向边 + 根级全树环检测 | BLOCKER | D25-2 / doc20 §3.1 增显式模式；D25-4 / §5.1、§5.3 增根级全树环检测（v0.2） |
| B2 | 事务运行时缺 `saved_cmd`/`reply_route`/`completion_ctx`/墓碑、缺账本归属与重复 vs 迟到协议 | BLOCKER | D25-3 / doc20 §4.1~4.4 增逐 handle 本地运行时表、账本归属、墓碑 vs `Late` 排空、`do_reset` 清理（v0.2） |
| B3 | `parsePortSpec` 三份拷贝 / 单层限制 / dotted 路径静默吞 / 别名与 latency 绕过 / 蓝图二次 `instantiateAll` 覆盖 ⇒ 唯一递归端点解析器 + 角色/latency/别名/蓝图单次装配规则 | BLOCKER | D25-4/D25-5 / doc20 §5.1、§5.2 增唯一递归解析器、递归别名、冲突硬错误（v0.2） |
| B4 | 与既有 ADR 的 supersede/扩展关系未显式登记（X.18 B-5/D7、X.22 D3/D7 等） | BLOCKER | D25-7 增既有决策关系表 + 实施后 SU / main spec delta 义务（v0.2） |

## 二、oracle 第 2 轮复审（只验闭合）= REJECT

- **B3 闭合**：唯一递归端点解析器覆盖 Step 5/6/7c/声明期守卫/环检测；跨容器 dotted 路径 fail-loud 不落 wildcard；递归别名 + 兄弟同名冲突/循环/上限硬错误；角色专属报错；dotted 路径同受 latency 检查；蓝图单次 `instantiateAll` + inline/生效蓝图冲突硬错误（dotted 路径口径与 SU 残余编号两处中等问题同步订正）。
- **B4 闭合**：D25-7 逐条对照 `ADR-X.18`（B-5/E-3、D7/E-2、2026-12-07 SU 方向属性）、`ADR-X.20`（V-25、`TxnBlock` 8 字段、split/complete_child）、`ADR-X.21`（D4/D7）、`ADR-X.22`（D3/D7、V22-19/19b）、`ADR-X.15`（D6②）、`ADR-X.23` 原文映射成立。
- **B1 未闭合（v0.2 新增条款自相矛盾）**：根级全树环检测同时规定「节点 = `SimObject*`」+「自身端口间 C++ 转发须登记逻辑边」⇒ 转发单元入/出端口同属主折叠为自环 `A→A`（`detect_cycle` 对 `u==v` 判环），误拒所有转发单元正例（V25-3/V25-4）；若逻辑边按端口建点又与其他边不连通。**契约缺统一可实现的节点模型**。
- **B2 未闭合（v0.2 新增条款角色冲突 + 清理缺环）**：① 「根所有者 = 外部入向边界接收方 / 自发发起单元」二义（下游终端应答方相对其自身边界也是「入向边界」）；② 下游按该字面 `remove` 会提前删 split 子条目 ⇒ 与强制走 `complete_child`（`arrived_mask` 聚合）冲突；③ `TransactionTracker::remove` 不级联子条目 ⇒ 复位/错误时子条目成幽灵、`ledger_size()` 回不了基线。
- **新引入 BLOCKER**：仅即上述 B1/B2 两处（均属 v0.2 新 diff 引入）；无其它。

## 三、v0.3 修订（闭合 B1/B2 + 中等澄清）

- **B1**：D25-4 / doc20 §5.1/§5.3 改为**端口粒度节点**（顶点唯一键 = `SimplePort*` 或稳定 `(unit_path, port_label)`，`unitName()` 仅 witness 展示）；canonical pair Request `src_port→dst_port` / Response `dst_port→src_port`；C++ 逻辑转发边同向桶 `in_port→out_port`（Response 反向）；层内 per-layer 检测保留为**提前失败**，跨层环由根级全树收口（不重复报）。
- **B2**：D25-3 / doc20 §4.2 改为**互斥四角色**（域入口边界接收方 / 自发发起单元 = 根所有者；中间转发方；下游终端应答方 = 非根所有者，⛔ 不得 `remove` 全局条目或子条目）+ 单笔/拆分/复位收口时序（根所有者清理其派发全部在途子条目）；§4.3/§4.4 同步复位清理义务；V25-4/5 判据措辞同步。
- **中等澄清**：跨容器嵌套 dotted 路径 vs 单段非 TlmUnit 叶子端点 `WARN+continue`（`ADR-X.21` D3 / `ADR-X.22` D4 / V22-12）边界写明；inline `modules` + `params.template=""` 显式空抑制属合法（沿用 `blueprint_contract.hh::resolve_blueprint_path`）；SU 残余编号订正（#2=B-5 多入、#3=D7/E-2 自发）；V25-7 补端口粒度无环转发链正控（不误拒/独立通道不假环）。

## 四、critic 第 1 轮（`arch` 档）= APPROVE_WITH_CONDITIONS

- **BLOCKER**：无。判定说明：① D25-7 与既有 ADR 无未登记冲突/越权改判（X.18 原文明文预留「后续 ADR」扩展通道，本 ADR 即合法载体；X.21 D7 与 D2 划界一致；X.22 修订走实施后 SU + 登记；X.15 D6② 只约束 ChStream 路径）；② 四角色账本协议与 `transaction_tracker.hh` 实际 API（`remove` 不级联、`split_transaction`、`complete_child` 迟到 fail-loud）可实施无矛盾；③ 端口粒度环检测 + per-layer 提前失败/根级收口闭环；④ 形态判据齐（144 行、选项表 6 行含被否理由、独立 Consequences 正/负、前瞻 V25-1~V25-10、无过程日志混入）。
- **`mergeable: yes` · `scope_exceeded: false`**。

| # | Finding | 严重度 | 处置 |
|:--:|---|---|---|
| SF-1 | D25-2 / doc20 §3.1「canonical = 无单方向声明」与「模式缺失 ⇒ 硬错误」字面互斥（若缺省即 canonical ⇒ 模式缺失态不存在、legacy 漏标被静默升级；V25-2 负例不可构造） | SHOULD_FIX | **已修**：两种模式各有显式正向声明通道；「未声明任何模式 ≠ canonical」；legacy 漏声明方向/模式 ⇒ 装配必红；V25-2 负例显式补入 |
| SF-2 | doc20 §4.5 末条 `stats.resp_count` 观测小缺口（backlog 性质）混入契约正文 | SHOULD_FIX | **已移出正文**：契约正文只留架构裁决；该观测缺口登记于本报告 §六，交实施 change tasks/backlog |
| NIT-1 | ADR 选项表 F 行理由含「（oracle BLOCKER-1）」审稿流水引用 | NIT | **已删**（只留技术理由） |
| NIT-2 | `docs/architecture/README.md` 登记版本仍 v0.1 | NIT | **已同步** v0.3 + 双审完成状态 |

## 五、取证面与遗留

- 审查者全程只读；未实跑 `./test.sh`（契约前瞻，V25-1~V25-10 由后续 change 的测试承载）。
- 文档检查：`scripts/test/docs_sync_check.sh --strict` rc=0；`scripts/docs/gen_adr_index.py --check` rc=0（本轮改 Status → Proposed 后重跑）。
- **登记（不写入契约正文）**：`TlmUnitPacketPortTarget::send` 直调 `SimplePort::send` 不累计 `SlavePort::stats.resp_count` —— 观测小缺口，归实施 change 顺带修正/断言。
- **实施前必补**：V25-1~V25-10 尚未有测试载体（前瞻判据）；D25-7 表列各 ADR 的 `## Status Update`、doc15/16/19 状态指针与 main spec delta（`tlm-unit-packet-plane` / `tlm-unit-assembly-surface`）须在实施 change 归档时同步。
- **立项**：关联 change 未立项（`backlog: cpptlm-tlm-unit-general-infrastructure`），由 planner 承接拆 change（建议序：递归解析器+守卫 → 根级环检测 → 事务运行时+reset 排空 → 基类蓝图/多 bank）。

## 六、2026-12-19 增补：典型逻辑模块设计验收阶梯（用户要求）

- **范围**：仅向 ADR-X.25 Verification 与 doc20 §8 增补 `V25-11`~`V25-15`（L0 透传/变换 → L1 分流/汇合 → L2 仲裁/交叉开关 + 有状态自发事务 → L3 层次化多 bank）及能力阶梯映射；随后按用户要求再增补 `V25-16`~`V25-18`（端到端协同示例：最小读写链「发生→透传→内存接收」、多入口并发读写拓扑、层次化多 bank 端到端系统）并同步能力阶梯；**不改 D25-1~7 决策内容**、不改既有判据文本。
- **审查说明**：ADR 级 oracle（2/2）与 critic（1/1）预算已用尽 ⇒ 未启动新一轮评审；已按 architect 内置自检清单核对（四要素齐、判据均可机判/带变异或负例、与 V25-1~10 无重复冲突、能力阶梯 L0~L3 映射闭合）。
- **校验**：`docs_sync_check.sh --strict` rc=0；`gen_adr_index.py --check` rc=0；`docs_adr_index_check.sh` 通过。

## 七、2026-12-19 用户指定 oracle + metis → critic 审查与 v0.4 修订

- **触发**：用户指令 `@oracle + @metis -> @critic 对新建的架构文档和决策文档进行审查`（对 v0.3 + V25-11~18 全量）。
- **metis**（session `ses_d73ac32dcffefsLnwTt13ThOVe`，材料、非判定）：P0 缺口 5 项（模式声明模型 / 纯数字标签规则适用范围 / 硬契约与清理 / 负例判据 / 判据斜杠「任选」弱化覆盖）+ P1/P2 若干（路径文法、别名细节、跨层边汇总、术语碰撞、确定性排序、零延迟 vs 模块延迟、典型模块落点、判据双份真源等）。
- **oracle**（session `ses_d73aa21b3ffeCuPM1bUxvY80BZ`，审查域 = 其他审查）：**判定: REJECT** —— 3 个 BLOCKER + 若干 SHOULD_FIX/NIT：
  - **BLOCKER-1**（D25-3 / doc20 §4.2、§4.4）：请求入口缺水位+角色守卫 ⇒ 根所有者复位/错误 `remove(H)` 后下游已排队请求被 `decode_external_request → upsert` 复活为永久幽灵账本。
  - **BLOCKER-2**（D25-4 / doc20 §5.1）：父自身端口 `on_assembled()` `PortPair` 桥接与 `SimplePort` 单绑定 + Step 6/7c 先绑 / Step 9 `s_bind_guard` 冲突，按字面实施必装配失败。
  - **BLOCKER-3**（D25-4 / D25-7）：根级全树环检测遗漏 Accepted 的 `ADR-X.24`（`AssemblyContext` 装配域）；「根 factory」判定与各层私有边表汇总无实现落点；spec delta 漏列 PPR-12/PPR-14。
  - metis P0 判定：**P0-3 部分升级为 BLOCKER-1**；P0-1 / P0-2 / P0-4 = SHOULD_FIX；P0-5 = 低优先级 SHOULD_FIX/NIT。
- **v0.4 处置（已落盘）**：
  - BLOCKER-1 → D25-3 / doc20 §4.1~4.4 增「请求入口守卫」（先本地 active 冲突预检 + `classify_handle`；`Late` 排空不建账，`Unknown`/`handle==0` fail-loud）；「错误」定义与清理范围；重复响应以根所有者本地墓碑为准；异常中途回滚；复位/错误子条目经 `get_children` 等子树枚举清理。
  - BLOCKER-2 → D25-4 / doc20 §5.1 重写父子边界：⛔ `on_assembled()` `PortPair` 桥接；只走递归别名或父独立端口 `tick()` C++ 转发 + 逻辑边登记；`collectExternalPairs()` 仅限未外露内部 pair；父 inline connections 引用父自身 v1 有意范围外；ADR 选项表增 G 行。
  - BLOCKER-3 → D25-4/D25-7 引入 `ADR-X.24`（Parent + 关系表行）：各层 factory 将端口粒度边写入共享 `AssemblyContext`，仅未注入自建根 factory 提交前统一判环（不得 `host_==nullptr` 猜根）；顶点键收敛为稳定 `(unit_path, port_label)`；spec delta 补 PPR-12/PPR-14。
  - P0-1 → 模式仅挂 Initiator 单端、canonical 声明不破坏 AC-6 4 参 `= delete`、「缺模式」负例合法构造路径写明。
  - P0-2 → 共用解析器校验明确仅作用 TlmUnit Packet 端点；非 TlmUnit 保留 `module.<数字索引>`（`xbar.0`）与既有 latency 口径。
  - P0-3 → P-6/§7 改「零延迟注册投递」（send 入队/tick drain，不等于同步当场回响应）；`handle==0` 禁令；同步重入/异常回滚。
  - P0-4 → V25-7 补「已登记逻辑边跨层成环 ⇒ 硬错误」；V25-3 定义悬空端口 = JSON 端点不可解析；V25-4/6/16 补同 tick 重入直回响应；V25-5/8 补异常/错误路径清理；V25-2 补 AC-6 护栏。
  - P0-5 → V25-15/18 要求蓝图与同类多实例均须覆盖（至少一组经蓝图）。
  - 其它 → §6 增基类最小 helper 面 + V25-11~18 交付形态（可编译参考实现 + `--list-types` 白名单）；§4.5/§2 确定性排序收敛单一规则；§4.4 墓碑/入向队列无界资源边界写入；别名命名空间/自身端口同名/解析上限常数/无根锚点写明；ADR 与 doc20 §8 声明 doc20 §8 为判据细则唯一规范源；「split 模式」统一改「legacy 分端口模式」。
- **状态**：v0.4 已落盘，`docs_sync_check --strict` / `gen_adr_index.py --check` / `docs_adr_index_check.sh` 通过；待 critic 复审（`arch` 档）。

## 八、critic 复审（v0.4）与 v0.5 修订

- **critic**（session `ses_d739610a6ffe9olYQm7g41Pxt7`，`arch` 档）：**REJECT / mergeable: no / scope_exceeded: false**。
  - oracle 3 BLOCKER 在 v0.4 **实质闭合**（请求入口守卫 / 父子边界 / 根级环检测+`AssemblyContext`）。
  - 新引入 **2 BLOCKER**：
    - **B1**：v0.4 对非 TlmUnit 跨容器 dotted 路径强制 fail-loud，与 Accepted 的 `ADR-X.21` D3 + 主 spec `tlm-unit-endpoint-classification`（`WARN+continue` 零回归）冲突，且 D25-7 未登记该修订。
    - **B2**：ADR 缺 `### 回滚路径` 段（TlmUnit 族 ADR-X.16~24 全有；改动面含公开契约/main spec delta）。
  - SHOULD_FIX 5 条：SF-1 守卫未绑定既有机制（`handle==0` 被判 `Late` 会吞掉 ingress 合法入口）；SF-2 父子替代路径②响应方向缺投递通道；SF-3 `AssemblyContext` 边集合缺 `(owner, generation)` 归属与清理；SF-4 delta 义务未点名 requirement 正文级 MODIFIED；SF-5 V25-9「既有全量全绿」在 D25-2/D25-4 口径下不可达。
  - NIT：`取消单层 exposed 限制` 未限定 TlmUnit 平面；ADR/doc20 判据重复；建议按 D25-N 拆 AC；Status 行历史（仅记录）。
- **v0.5 处置（已落盘）**：
  - **B1** → 选①：严格化**限定回 TlmUnit Packet 平面**，非 TlmUnit 既有端点（单段 `module.port` 与跨容器 dotted 路径）维持 `ADR-X.21` D3 / `tlm-unit-endpoint-classification` 的 `WARN+continue`/wildcard 零回归；D25-7 增列「X.21 D3 保持不变」行；V25-7 改非 TlmUnit 旧路径零回归正控（不再要求其硬错误）；doc20 §5.1 同步。
  - **B2** → ADR 新增 `### 回滚路径` 段（revert 单 change / delta 归档后另立修正 change / 冻结面与 `detect_cycle` 纯函数形态不受影响）。
  - SF-1 → 守卫限定角色 3/4 且只读；角色 1 绑定 `inboundMode()==ingress`（`handle==0` 自动分配登记）；角色 2 绑定 `allocate_handle`+`upsert`；保留方向诊断优先级。
  - SF-2 → 父子路径②明确：父独立内部端口 ↔ 子端口建 `PortPair`（承载双向投递并入环图）；父的对外端口↔内部端口 C++ 转发登记逻辑边（两套边分别入图不重复）。
  - SF-3 → 端口粒度边按 `(owner, generation)` 写入 `AssemblyContext`，factory `instantiateAll` 入口按代整批撤销（对齐 `ADR-X.24` D2 清理点 1）。
  - SF-4 → D25-7 delta 义务列 requirement 正文级 MODIFIED（节点粒度/逻辑边纳入/方向模式声明）+ PPR-12/14 等 + `detect_cycle` 公开纯函数形态不变 + 三处需同步改写的既有断言（`packet_plane` PPR-12、`directional_cycle` DC-AC7/DC-AC12）。
  - SF-5 → V25-9 改为「既有 `[tlm_unit]` 全量在**新模型口径下**全绿（允许同步改写上述三处必然翻红断言，覆盖不得减少）」。
  - NIT 处置：doc20「取消单层 exposed 限制」补「（仅 TlmUnit Packet 平面）」；ADR/doc20 判据重复保留（doc20 §8 已声明唯一规范源，NIT 记录）；按 D25-N 拆 AC 记入立项建议；Status 行保留（词表合规）。
- **状态**：v0.5 已落盘；待 critic 闭合复审（只验 B1/B2 闭合与新 diff 无新 BLOCKER）。

## 九、critic 闭合复审（v0.5）= APPROVE_WITH_CONDITIONS

- **结论**：`APPROVE_WITH_CONDITIONS` · `mergeable: yes` · `scope_exceeded: false` · **0 BLOCKER**。
- **B1 闭合**（选路径①：严格化限定回 TlmUnit Packet 平面；非 TlmUnit 旧端点维持 `ADR-X.21` D3 + 主 spec `tlm-unit-endpoint-classification` 的 `WARN+continue`/wildcard 零回归；D25-7 增列 D3 行；V25-7/doc20 §5.1 同步）。
- **B2 闭合**（ADR 新增 `### 回滚路径`）。
- **新 diff 无新 BLOCKER**（守卫只读/父内部端口 PortPair/`(owner, generation)` 归属/`detect_cycle` 纯函数形态/V25-4/7/9 同步均经核对）。
- **SHOULD_FIX（1，已修）**：ADR Consequences 负面第 1 条残留旧措辞「dotted 路径不能静默吞」与 v0.5 决策冲突 ⇒ 改为「非 TlmUnit 跨容器 dotted 路径维持既有 `WARN+continue`/wildcard 语义，不得改为严格化或绕过 latency 检查」。
- **NIT（已修）**：守卫「仍报方向诊断」补限定「`InLedger` 路径」（ADR D25-3 / doc20 §4.1）。
- **最终状态**：v0.5 · 用户指定审查链（metis → oracle → critic → 修订 → critic 闭合复审）闭环；`docs_sync_check --strict` / `gen_adr_index.py --check` / `docs_adr_index_check.sh` 通过；关联 change 待立项（planner）。
