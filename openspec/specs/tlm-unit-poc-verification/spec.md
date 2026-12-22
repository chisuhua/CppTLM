# tlm-unit-poc-verification Specification

## Purpose
把「TlmUnit 事务边界在**多单元拓扑**上成立」固化成**可执行且可证伪**的回归契约：45 条判据逐条有唯一判据、每条配变异与反向断言、全部注册 ctest，并以**红绿分离**保证「判定结论为红」不阻塞归档。

**上游决策**：`docs/adr/ADR-X.18-tlm-unit-forward-direction-contract.md`（Accepted · D1~D8）。
**判据来源**：`docs/architecture/17-tlm-unit-poc-verification.md` §6（45 条 P 判据，AC 编号 = P 编号）。
**实施形态**：`openspec/changes/cpptlm-tlm-unit-poc/{design.md,tasks.md}`。

> **边界**：不裁定协议正确性 / 性能 / 时序精度 / conformance · 不做装配面语义（`ADR-X.21` D2）· 不删任何既有测试文件。
> **落点**：`include/poc/` + `src/poc/` + **独立 CMake target `cpptlm_poc`**（⛔ 不并入 `cpptlm_core`）。

---

## Requirements

### Requirement: tlm-unit-poc-judgement-set

PoC SHALL 将**判据集**实现为**可执行回归契约**：每条 SHALL 有唯一判据、SHALL 标注**强度档**、SHALL 标注**红绿归属**、SHALL 至少含 **1 条反向断言**。
**判据集** = 真源 `docs/architecture/17-tlm-unit-poc-verification.md` §6 的 **P 编号集合**（⛔ **不得**用「`P-0.1`~`P-6.3`」**区间记法**表达 —— 区间不是集合定义）。
**测试侧 P 标签集** = 从 `TEST_CASE(` / `SECTION(` 的**首个字符串字面量**内抽取的 P 编号（抽取范围 = `test/test_tlm_unit_poc_topology.cc` + `test/test_tlm_unit_poc_verification.cc`；⛔ **注释不计入**；⛔ 与 `poc_sNN` **用例数**是不同分母，不得混用）。

#### Scenario: 判据集合完整且逐条可回溯

- **WHEN** 读取真源 doc17 §6 的 P 编号集合，与测试侧 `TEST_CASE` / `SECTION` 名抽取出的 P 编号集合
- **THEN** doc17 §6 的**每个** P 编号 SHALL 在测试侧标签集中**出现 ≥1 次**（⇒ 漏标签 SHALL 判**失败**；锚 = doc17 §6，**不属本规范的写集** ⇒ 非恒真）
- **AND** 测试侧标签集 SHALL **不超出**「doc17 §6 的 P 编号集合 ∪ **已登记拆分项**」之并集（当前已登记拆分项 = `P-6.2a` / `P-6.2b`，由 `P-6.2` 拆分而来）⇒ 编号漂移（出现未登记的新 P 编号）SHALL 判**失败**
- **AND** 每条 SHALL 给出**具体数值或具体状态**（⛔ 不接受「字段相等」式弱断言）
- **AND** ⭐ 条目与 P1/P2 组 SHALL 给出「**改哪一行 ⇒ 哪条红**」的**变异**
- **AND** 反向断言 SHALL 标注**有效期**（条件变化后会恒红 ⇒ 须重设）
- **AND** 对账用例 SHALL 维护「**Scenario ⇒ 证据**」显式映射表；映射缺失或指向不存在的用例 SHALL 判**失败**（防陈旧行）

#### Scenario: 红绿分离 —— 判定结论为红不阻塞归档

| 情形 | ctest 用例 | 语义 |
|------|:---:|------|
| **判据实现退化**（恒真 / 漏检 / 反向断言不红） | 🔴 **红** | **缺陷** → 必须修判据 |
| **判定结论为红**（实测发现某契约确实不成立） | 🟢 **仍绿** | **交付物** → 结论须被登记 |

- **WHEN** 某判据的**判定结论**为红（如实测发现某契约确实不成立）
- **THEN** 对应用例 SHALL **仍为绿**，且该结论 SHALL 被**登记为交付物**
- **AND** 仅当「判据实现退化」时用例 SHALL 变红
- **AND** 若把「结论为红」与「用例失败」焊死 → 一个**正确工作**的 PoC 会不可归档 → KPI slot 无法释放 → **级联阻塞**
- **AND** 每条用例 SHALL 在注释中标注它属于哪一面
- **AND** 「结论为红」与「判据退化」**SHALL 拆成两条独立用例** —— 一个 Catch2 `TEST_CASE` 只有一个退出码 ⇒ 两义不可同体（⚠️ 例：`P-6.2a` 恒绿 + `P-6.2b` 必红）
- **AND** 结论 SHALL 登记到**固定路径**的结论文件，格式 `[x][VERDICT] <case> = <PASS|FAIL> UNTIL=<token>`；对账用例 SHALL 读该文件并断言「结论**已被登记**」

### Requirement: tlm-unit-poc-real-chstream-transport

事务身份 SHALL 经**真实** ChStream 搬运往返：真实 `OutputStreamAdapter::send` → `PacketPool::acquire` → `serialize_bundle` → 对端 `deserialize_bundle`；⛔ 测试中 SHALL **无** `leaf_->process(bundle)` 式直连。

#### Scenario: 8 字段经真实搬运往返完整

- **WHEN** 一笔事务跨 ChStream 跳往返
- **THEN** `TxnBlock` **8 字段**（`handle`/`parent`/`sibling_index`/`sibling_total`/`completion`/`type_id`/`len`/`flags`）SHALL 完整
- **AND** `handle` SHALL 跨 **3 单元 + 2 次 Packet 跳 + 4 次 Bundle 转换** **逐位不变**（I2）
- **AND** 8 字段 SHALL 在 **A / M / C 三个观测点逐字段相等**
- **AND** 中间单元 SHALL **不改写** `parent`（前向 ≠ 分裂 ⇒ `parent` 恒 0）

#### Scenario: 「extension 不存活」被显式证实（否定面）

- **WHEN** 跨 ChStream 跳后读取 payload 的事务身份
- **THEN** `get_txn_block(payload)` SHALL 返回**全 0** ⇒ 证实「ChStream 边界重建 Packet ⇒ extension 必丢」
- **AND** 本条 SHALL **只判否定面**（肯定面由「8 字段逐字段相等」承载，SHALL 不重复主张）
- **AND** 反向验证：在 `OutputStreamAdapter::send()` 的 `port->send(pkt)` **之前**补 `replace_txn_block(*pkt->payload, <原 block>)` ⇒ extension **竟然存活** ⇒ 本 Scenario SHALL **变红**
- **AND** 若该变异**不红** ⇒ 本判据**恒真、无判别力** ⇒ SHALL 判 PoC 缺陷

#### Scenario: 观测点 SHALL 在 release 之前，且不得跨拍缓存包指针

- **WHEN** 判定「跨 ChStream 跳后 extension 不存活」
- **THEN** 观测点 SHALL 为对端 `process_request_input` **内部**、**release 之前**（`ChStreamTargetPort::recvReq` 内部已 `PacketPool::release(pkt)`）
- **AND** ⛔ SHALL **不得**在 release 之后读 `pkt->payload`（野指针），⛔ **不得**把 `Packet*` 缓存跨拍（UAF）
- **AND** 「extension 必丢」的机制 SHALL 表述为「**新包无 extension**」（`OutputStreamAdapter::send` 用 `PacketPool::acquire()` **新建包**）⇒ **结构性事实**，不依赖 `reset()` 的清空语义

#### Scenario: 转发单元 SHALL 用方向选择性的适配器

- **WHEN** 一个单元跨**两条** ChStream 链路（上游对 + 下游对）收发
- **THEN** 每个方向 SHALL **每拍只 flush 一次**（⛔ 核心适配器的无条件 flush + 出向口回落会把响应发到**错误的下游口**）
- **AND** 入向包 SHALL 按方向正确路由（响应 ⇒ `resp_in()`、请求 ⇒ `req_in()`）
- **AND** 该能力 SHALL 由 **PoC 本地**的方向选择性适配器提供 ⇒ ⛔ **不改核心适配器**（会波及全部 ChStream 模块）

#### Scenario: 发送失败 SHALL fail-loud 且不卡死

- **WHEN** `send` 返 false（序列化失败 / 端口不可投递）
- **THEN** 边界 SHALL 抛 `TlmUnitBoundaryError`（⛔ 不得静默丢弃、⛔ 不重试）
- **AND** 已占的 outstanding 通道槽 SHALL **回 `idle`** ⇒ 后续事务**可继续**（否则永久 fail-loud = 卡死）
- **AND** 槽释放 SHALL **先于**「允许下一笔」（顺序错了 = 丢包或双发）
- **AND** `PacketPool::current_usage()` SHALL 归零（⚠️ 口径：只判「**无本 change 引入的**新增占用」）

### Requirement: tlm-unit-poc-direction-contract

方向 SHALL 由**既有 `Packet::type`** 承载（⛔ 不给 `TxnBlock` 加字段）；入向边界 SHALL **双向**校验方向；出向响应 SHALL 打标 `PKT_RESP` 且**保留 `Packet::cmd`**。

#### Scenario: 方向违例与非事务类型包 ⇒ fail-loud 且根因正确

- **WHEN** `type == PKT_REQ` 的 Packet 进入响应解码
- **THEN** SHALL 抛 `TlmUnitBoundaryError`，消息 SHALL 含**单元装配路径**与**实际 type 名**
- **AND** `type == PKT_CREDIT_RETURN` / `PKT_STREAM_DATA` 的包到达边界 SHALL 抛且消息含「**非事务类型包**」
- **AND** ⛔ 该消息 SHALL **不得**是「缺失 payload」类**误导性**措辞（credit 包本就有意不带 payload ⇒ 先查 payload 会误诊根因）
- **AND** 校验顺序 SHALL 为 **payload 存在性 → 方向类别 → 身份**（先拒方向再判身份 ⇒ 方向错的包**不推进水位**）
- **AND** **同一批**落地「入向方向校验」与「出向响应打标」—— 只上其一 ⇒ 合法响应继承 `PKT_REQ` ⇒ **合法响应全被误拒**

#### Scenario: 读写语义的来源 SHALL 可追溯

- **WHEN** 出向响应 SHALL 携带 `Packet::cmd`
- **THEN** 壳 SHALL 在**入向请求**时记住其 `cmd`（随事务身份进 outstanding），出向时**还原**
- **AND** 理由 SHALL 记录：响应方向的消息载体**无**读写标志字段 ⇒ 响应方向**无法**从载体取到读写语义
- **AND** `cmd` 与 `type` SHALL **各表达各自的东西**（读事务 `cmd == CMD_READ ∧ type == PKT_REQ`；其响应 `cmd == CMD_READ ∧ type == PKT_RESP`）

#### Scenario: 未显式打标的包 SHALL 被方向校验拦下

- **WHEN** 从包池取出的包**未经显式打标**（其默认方向 = 请求）
- **THEN** 该包送进**响应**解码 SHALL **必抛**（⛔ 不是静默通过）
- **AND** 理由 SHALL 记录：包池**复用**包 + 复位时方向默认置为「请求」⇒ 「未打标包默认长得像请求」这条事实**必须有回归门**

#### Scenario: 出向响应 SHALL 打标 `PKT_RESP` 且保留 `cmd`

- **WHEN** 响应经出向路径离开单元
- **THEN** `Packet::type` SHALL 为 `PKT_RESP`（出向打标是**幂等规范化**，⛔ 不得加前置校验）
- **AND** `Packet::cmd` SHALL **保留**（读事务 `CMD_READ` / 写事务 `CMD_WRITE`）⇒ **读写信息不被方向覆盖**
- **AND** `clone_for_split()` 复制 `type` 后，上述结论 SHALL **仍成立**

### Requirement: tlm-unit-poc-channel-slot-state-machine

壳内 outstanding SHALL 按**配对通道**分槽（REQ / RSP，各态 ∈ {`idle`, `awaiting(H)`}）；同一配对通道上 SHALL 至多一笔在途；腿选择 SHALL 为**回声驱动**。

#### Scenario: 同通道第二笔 ⇒ fail-loud；两通道各一笔 ⇒ 不抛

- **WHEN** 同一配对通道上出现第二笔在途
- **THEN** SHALL fail-loud（否则「期望 handle 独立已知」的前提失效 ⇒ 回声判据退化为恒真）
- **AND** **两通道各一笔**时 SHALL **不**抛（证明分槽生效）
- **AND** 若「两通道各一笔」也抛 ⇒ 分槽**未生效**；若不抛**且**下一条也不红 ⇒ 回声判据**恒真** ⇒ 裁决作废

#### Scenario: 腿选择 SHALL 为回声驱动（⛔ 不得按到达顺序猜测）

- **WHEN** 两条通道同时 `awaiting`（合法交错）
- **THEN** 回交 `CacheReqBundle` SHALL **恒解 REQ** 通道（`RSP` 不承载请求 ⇒ 无歧义）
- **AND** 回交 `CacheRespBundle` SHALL 解**回声 handle 匹配**的那条通道（handle 全局唯一 ⇒ 至多一条）；**都不匹配 ⇒ fail-loud**
- **AND** 回声为 **0**（叶子漏写）时，**恰有一条** `awaiting` SHALL 按回声覆写语义解它；**两条同时 `awaiting` ⇒ SHALL fail-loud（歧义）**
- **AND** ⛔ SHALL **禁止**任何按时间序 / 最近 arm / 到达顺序的**猜测式**选择（合法交错下会假阳性抛）

#### Scenario: 空通道到达与时序倒置 SHALL 独立可红

- **WHEN** 叶在**无人等待**的通道上回交
- **THEN** SHALL fail-loud（空通道到达）
- **AND** 响应**早于**转发到达（时序倒置）SHALL fail-loud
- **AND** ⛔ 判「配对正确」SHALL **不得只靠 handle 比对**（两通道期望的是**同一个** handle ⇒ handle 相等**不能**区分误投）

#### Scenario: 通道槽 SHALL 是两个独立槽，且每槽带状态

- **WHEN** 检视壳内 outstanding 的结构
- **THEN** SHALL 暴露**两个独立槽**（请求通道 / 响应通道），每槽态 ∈ {空闲, 在途(期望句柄)}
- **AND** 同一壳 SHALL 可**同时**持有「请求通道在途(H1) ∧ 响应通道在途(H2)」
- **AND** 单槽实现 SHALL 被本条判红（⇒ 通道分槽是**结构性前提**，不是实现细节）

#### Scenario: 事件×状态组合 SHALL 无「无处置」组合

- **WHEN** 以**穷举驱动测试**覆盖「事件 × 通道状态 × 消息腿」的全组合
- **THEN** 全组合 SHALL **恰好 20 例**（5 事件 × 2 态 × 2 腿），⛔ 不得存在「无处置」组合
- **AND** 「外部响应发出」事件在该展开下 SHALL 按 **no-op** 断言（它是回交流程的出向半，不独立改状态）⇒ ⛔ 不得据此判表不完备
- **AND** 本条 SHALL **不是**人工表审

#### Scenario: 8 步快乐路径 SHALL 逐事件验证通道轨迹

- **WHEN** 按事件×迁移表**逐事件**验证「发起 → 透传 → 接收 → 透传 → 发起」的通道状态轨迹
- **THEN** 每一步的通道状态 SHALL 与表一致，且**终态全为空闲**
- **AND** 端点（发起方）的收/发 SHALL 按**外部平面配对**判定（靠事务身份查账本）⇒ ⛔ 不得套用壳↔叶的腿选择规则

#### Scenario: 回声比对 SHALL 全数保留

- **WHEN** 壳收到叶子回交的响应
- **THEN** 回声 `handle` SHALL ∈ {0, 期望值}（0 = 叶子漏写 ⇒ 由壳覆写）且 `sibling_index` SHALL 一致
- **AND** 回声为**不同的非 0 值** ⇒ SHALL fail-loud
- **AND** 「通道 + 状态」SHALL 是**增量而非替代**（⛔ 删回声比对即让 `awaiting(H)` 收到 `H′` 静默通过）

### Requirement: tlm-unit-poc-liveness-and-selfproof

事务 SHALL 在 **≤N 拍**内完成（⛔ 不断言精确周期数），且终止原因 SHALL 为「**被测对象自证完成**」；发起端 SHALL 具备**活性看门狗**与**写后读回对拍**。

#### Scenario: 活性看门狗 SHALL 当场报错

- **WHEN** 连续 N 拍未发出请求 / 未收到响应
- **THEN** 发起端 SHALL **当场** fail-loud（⛔ 不得等测试收尾才发现没收到）
- **AND** 反向验证：人为让中间单元**不转发** ⇒ SHALL 在 **N 拍内**由看门狗报错（⛔ 不得表现为「测试跑完、断言才发现空」）
- **AND** 有效期 SHALL 标注：仅在**一笔事务、单 outstanding** 内成立；引入聚合后「无进展」的定义会变 ⇒ 须重设

#### Scenario: 终止原因 SHALL 区分「自证完成」与「被掐断」

- **WHEN** 事务跑完
- **THEN** 用例 SHALL 断言终止原因属于「**自证完成**」（发起端自行收齐并停止）
- **AND** 「拍数耗尽被强制停」SHALL 被**判红**（否则「≤N 拍完成」对两种情形都为绿 = 恒真风险）
- **AND** 反向验证：把发起端收齐条件改坏 ⇒ 事务永不到达 ⇒ SHALL 表现为「被强制停」并被本条判红

#### Scenario: 写后读回 SHALL 用参考表对拍

- **WHEN** 写事务完成后再读同一地址
- **THEN** 发起端 SHALL 维护 `referenceData[addr]` 并**逐字节比对**（⛔ 不用「等于某个预设值」的弱断言）
- **AND** 比对 SHALL 同时验住「写入路径」与「读出路径」**两个方向**
- **AND** 反向验证：backing 设为只读 ⇒ 读回旧值 ⇒ SHALL 判红

### Requirement: tlm-unit-poc-form-coverage

PoC 集合 SHALL 覆盖真源 15 §3.2 的 **A / B / C 三形态**（拓扑级，各 ≥1 例）。

#### Scenario: 形态 B 拓扑例 SHALL 复用同一组边界判据

- **WHEN** 用**不含 ChStream 叶子**、自身实现 Packet 端口的 `TlmUnit` 子类替换透传端
- **THEN** 边界语义 SHALL 与形态 A **同样成立**（复用「8 字段逐字段相等」「方向违例」「fail-loud」全组）
- **AND** 理由 SHALL 记录：上游最小透传锚是**无 Bundle 层**的形态（gem5 `SimpleMemobj`）⇒ 缺此例则「形态 A 独有」的结论无法与上游比对

#### Scenario: 形态 C 冒烟例 SHALL 先于拓扑例存在

- **WHEN** 3 个空 `TlmUnit`（无叶子无业务）被 tick 驱动 N 拍
- **THEN** SHALL 不崩、不泄漏、`on_tick()` 计数 SHALL **正确**（每拍各 +1）
- **AND** 该例 SHALL **与形态 C 装配例共用同一实现**（⛔ 不得重复实现两遍）

#### Scenario: 多入一出汇聚属探索性取证（结论红仍绿）

- **WHEN** 一个壳带 **2 个外部入向端口**共享同一下游
- **THEN** 用例 SHALL 观测 ① 通道分槽是否仍成立 ② 回程能否正确分流 ③ 按 `handle` 反查入向端口是否产生歧义
- **AND** 本条**结论为红** SHALL **仍为绿**（当前契约只承诺单入向 ⇒ 结论红是交付物）
- **AND** **仅**当判据本身退化（恒真 / 漏检）SHALL 判红

### Requirement: tlm-unit-poc-isolation-and-retirement

PoC SHALL 位于**独立 target**、**零注册**、**零冻结面改动**、**零既有测试删除**；退役 SHALL 走**分层 + 打标 + 入库清单 + 对账闸**。

#### Scenario: 独立 target 与零注册

- **WHEN** 检查 PoC 的构建与注册面
- **THEN** `include/poc/` + `src/poc/` SHALL 属**独立 STATIC target `cpptlm_poc`**
- **AND** `cpptlm_core` 与 `cpptlm_emulator` SHALL **零 PoC 符号**（`nm` 双向取证）
- **AND** PoC 类 SHALL **不进 `ModuleFactory`** ⇒ `--list-types` 输出与基线**逐行一致**
- **AND** 拓扑 SHALL 用**真实** `PortPair`/`MasterPort`/`SlavePort`/`StreamAdapter` 手工接线（⛔ 无 `leaf_->process()` 式直连）
- **AND** 4 个冻结头、`TxnBlock` 字段集、Bundle 结构体 SHALL **零 diff**

#### Scenario: 零 diff 守卫 SHALL 钉死基线且覆盖完整路径集

- **WHEN** 检查本 change 的改动面
- **THEN** 基线 SHALL **钉死**为常量 commit（照仓内既有「钉死基线」范式；环境变量**仅作调试覆盖**）
- **AND** ⛔ 基线**不得**用「与主干分支的合并基点」作缺省（change 合入主干后**必假红**），⛔ **不得**用「与当前 HEAD 的差异」（提交后恒绿 = 没有守门）
- **AND** 零 diff 路径集 SHALL **恰好 7 项**：4 个冻结头 + 事务身份投影头 + Bundle 族头 + 唯一身份 extension 头（2026-12-15：`include/framework/transaction_tracker.hh` 因 V-4/V-5 新增拆分/聚合 API 移出冻结集，替代判据 = V-4/V-5/V-8/V-19 用例；4 个冻结头路径 SHALL 为真实位置 `include/abi/cpptlm_emulator.h` / `include/tlm/gpu/pcie_endpoint_tlm.h` / `include/tlm/gpu/pcie_display_device.hh` / `include/bundles/pcie_bundles_tlm.hh`）
- **AND** PoC 源 SHALL **不进**生产库的核心源清单（判据 = 该清单里无 PoC 路径命中 —— 比符号表取证更直接，能覆盖「加了源但符号未被引用」的形态）

#### Scenario: 可丢弃性 SHALL 成立

- **WHEN** 删除 `include/poc/` + `src/poc/` + 2 个 PoC 测试文件 + 回退 2 处 CMake 改动
- **THEN** `cpptlm_core` 与 `cpptlm_emulator` 的符号表、`--list-types` 输出、4 个冻结头 SHALL **全部零变化**

#### Scenario: 零删除 + 分层对账

- **WHEN** 统计既有测试文件与 ctest 条目
- **THEN** 被删除的既有测试文件 SHALL 为 **0**
- **AND** ctest 条目 SHALL 获得 `family:*` LABEL（族 / 频率 / 强度 / 构建宿主 四维）
- **AND** `[legacy-path]` 用例数 SHALL == `test/LEGACY-PATH-MIGRATION.md` 行数（对账闸注册进 ctest）
- **AND** 退役 SHALL 走**分层 + 打标 + 入库清单 + 对账闸**（⛔ **不得**以删除文件实现退役）

#### Scenario: 二次绑定 SHALL fail-loud（与上游的有意分歧）

- **WHEN** 同一端口被**二次** `PortPair` 绑定
- **THEN** SHALL **当场** fail-loud（错误含单元名 + 端口名）
- **AND** 实施说明 SHALL 写明**与 gem5 的有意分歧**：gem5 允许覆盖并静默解绑旧对端 ⇒ ⛔ 不得拿 gem5 当「可以覆盖」的依据
- **AND** 本 PoC SHALL 只在**本地接线层**加守卫（⛔ 不改核心 `PortPair`；核心语义归装配面独立 change）

### Requirement: tlm-unit-poc-verification-ledger

对账 SHALL 维护「**Scenario ⇒ 证据**」显式映射、`ctest` 命中数、防陈旧行、强度档与终止原因断言。

#### Scenario: ctest 命中数 SHALL 恰好等于声明数

- **WHEN** 执行 `ctest -R tlm_unit_poc`
- **THEN** 命中用例数 SHALL **恰好等于**声明数
- **AND** 对账用例 SHALL **不**使用该前缀命名（⛔ 否则命中数对不上 —— CEP 先例的自伤教训）

#### Scenario: 变异 fixture SHALL 常驻可执行

- **WHEN** 检视每条带变异的判据
- **THEN** 每条 SHALL 有 **≥1 条可执行**的变异 fixture（编译期开关或参数化注入）
- **AND** ⛔ SHALL **不得**依赖「人工改一行代码再跑」
- **AND** 实施清单 SHALL 逐条登记每条 fixture 的**启用方式**
- **AND** **变异未接线 = 判据退化 ⇒ SHALL 判红**

#### Scenario: 既有契约 SHALL 零回归

- **WHEN** 本 change 改动了既有边界函数的行为
- **THEN** 既有事务层标签的用例 SHALL **退出码 == 0**（⛔ **不固化计数**）
- **AND** 理由 SHALL 记录：**零 diff ≠ 零回归** —— 出向响应现在会**打标方向**，而既有测试里存在**手工打标** ⇒ 可能出现双打标或类型断言冲突 ⇒ 必须有一条**独立**的零回归判据

#### Scenario: 外部证据复核纪律

- **WHEN** 判据引用**外部** `file:line`
- **THEN** 实施形态文档 SHALL 写入：「**复核不到 ⇒ 该判据视为未取证、不得据以放行**」
- **AND** 每条判据 SHALL 标注**强度档**（`smoke` / `exact` / `fail-loud`）
- **AND** 每条判据 SHALL 含**终止原因断言** ⇒ 「跑完不崩」SHALL **不得**冒充「事务闭环」
