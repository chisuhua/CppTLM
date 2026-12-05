# 审稿报告 — `docs/architecture/17-tlm-unit-poc-verification.md`

> ⚠️ **编号变更记录**：本报告写作时，转发与方向契约拟编号 **`ADR-X.22`**；2026-12-04 用户裁决「BlueModule 已遗弃，无需为其保留编号」⇒ 实际落盘为 **[`ADR-X.18-tlm-unit-forward-direction-contract.md`](../adr/ADR-X.18-tlm-unit-forward-direction-contract.md)**。下文正文中**指代未来 ADR 的**「X.22」已就地改为 X.18；描述当时审查语境的历史措辞保留原样。

- **产物**：真源 1 架构主题文档（设计目标，**非 ADR**）
- **档位（review_profile）**：`arch`（落点 `docs/architecture/` ∈ `arch-docs.json::arch_paths`）
- **决策源**：`ADR-X.20`（Accepted）· `ADR-X.21`（Proposed）
- **关联 change**：`backlog: cpptlm-tlm-unit-poc`（待 planner 立项；`ADR-X.18` 为其 P0 节前置）
- **日期**：2026-12-04
- **审查者**：`oracle`（1 轮）· 审查域 = **其他审查**（项目内架构，非治理面）
- **已用额度**：oracle 1/1（architect 每产物预算：oracle 1 + critic 1）

---

## 一 · 判定行

```
判定: APPROVE_WITH_CONDITIONS
```

- **0 BLOCKER**；结论体系（裁决 1 / 裁决 4 / §7.2 不删除 / P0~P5 判据集）**无需改动**。
- 条件 = **S1~S6 六项 SHOULD_FIX 入库前全部修复**（全部为本文**证据层**失实，非结论层）。
- ⇒ 按 build agent §评审预算规则：非 BLOCKER 不触发复审。**修后即入库，无需第 2 轮。**

---

## 二 · 审查者 finding 与逐条处置

> 纪律：**每条必答** —— 修掉（写明改了什么）或写明不修理由。不得只列不改。

| # | 级别 | finding | 我方独立复核 | 处置 |
|---|---|---|---|---|
| **S1** | SHOULD_FIX 顶格 | 裁决 1 引真源 15 §8「**PoC 可手工接线规避**」作授权，但该句**已不存在** | ✅ **确认失实**：`git show 0044af64 -- docs/architecture/15-*.md` diff 第 153 行为 `-` 删除行（2026-12-03「状态措辞收窄」提交）；`grep -rn '手工接线' docs/architecture/` 仅命中本文 | ✅ **已修**：改为「合规性 = **现状必然**（`ADR-X.21` F-11 + doc16 §1.3 G4），非新授权」，并在正文**显式登记**该句已于 `0044af64` 删除、本文不得再引为授权 |
| **S2** | SHOULD_FIX 顶格 | 「43 个契约闸」失实 | ✅ **确认失实**：43 = `grep -rn \| wc -l` 的**匹配行数**；`grep -lE 'ctest\|cpptlm_tests' scripts/test/cep_*.sh \| wc -l` = **23 个文件** | ✅ **已修**：§7.1 表格改为「60 个闸文件 / **23** 个引用 / 43 行（仅作行数）」，三值并列 + 每条附复现命令；§7.2 B2 改为「23 个闸变哑门」 |
| **S3** | SHOULD_FIX 顶格 | B4 机制描述与其证据矛盾：`rddf_stage_gate.sh:372` 只做 `[ -x ]` 可执行检查，删测试**不红** | ✅ **确认失实**：`:372-373` 分支确为可执行检查；真正运行 AC 命令的是 `:379` 通用 `bash -c "$target $anchor"` 分支 | ✅ **已修并加强**：① 失效路径改指 `:379`；② 补 **4 个真实例证**（`cpptlm-cep-flow-support-assertions.md:101`、`cep-tier2-verification-closure.md:171`、`cpptlm-cep-mesif-adapter.md:172`、`cpptlm-cep-cxl-nonsymmetric.md:188`）；③ ⭐ **实测补上原缺的判据**：`./build/bin/cpptlm_tests "[__nonexistent__]" -r compact` ⇒ **rc=2** + `No tests ran` ⇒ 删测试会**判红而非假绿**；④ 措辞由「四条硬阻塞」改为「**三条硬阻塞 + 一条已实测的连带失效面**」 |
| **S4** | SHOULD_FIX 顶格 | 裁决 4 论证含两处事实错误：✗「不同方向即不同跳」（同一壳↔叶跳）、✗「两次时序相异」（与 H-3「需同时持有」自相矛盾） | ✅ **确认**：H-3 与「时序相异」互斥 —— 若真时序相异则单槽够用，裁决 4 无存在必要 | ✅ **已修（并新增推导）**：① 两条错误论据在正文**显式标 ✗ 保留**（防后续修订再犯），正确论据改为「**每个配对通道各自单在途 ⇒ 该通道期望 handle 独立已知 ⇒ I3 回声可证伪**」；② ⭐ 我方追加一条审查者未推出的事实：因 I2 规定 handle 全程不变，**两通道期望的是同一个 H** ⇒ handle 相等**不能**区分跨通道误投 ⇒ 判别力必须转移到「**空通道到达**」+「**时序倒置**」两个新信号 ⇒ 新增判据 **P-5.4b**，并修正裁决 4 的成立条件为「**分槽 + 每通道状态机，仅分槽不够**」 |
| **S4③** | SHOULD_FIX | `V-25` 现行文本与新契约**字面冲突**未登记 | ✅ **确认**：`ADR-X.20:275` 写「壳同时持有多笔 outstanding ⇒ fail-loud」；双通道即同时持有两笔 | ✅ **已修**：§9 新增 **R1a/R1b** 两行，把「V-25 判据文本须随 X.22 修订为『同一配对通道上多笔 ⇒ fail-loud』」登记为 **X.22 的必含输入项**；⛔ 本文不代改 Accepted ADR |
| **S5** | SHOULD_FIX | 裁决 1 选项 C 否决理由③「无法支撑 §6 的 examples 拉起」是**悬空引用**（§6 无此需求）；且漏比「test/ 下独立 target」这一真实替代 | ✅ **确认** | ✅ **已修**：删该理由；补②「`test/CMakeLists.txt:6` 的 `file(GLOB "test_*.cc")` + `:24` 单一大 target ⇒ 独立 target 要共享同源须手工排除，**打破 test/ 专有的 GLOB 纪律**」——这才是真否决理由 |
| **S6** | SHOULD_FIX | ①「缩短回归时长」缺现状数据；②未承认残余维护成本 | ✅ **确认**：验收报告 :51 实测 Catch2 全量 **72 s** ⇒ 测试执行不是瓶颈 | ✅ **已修**：新增 **§7.4 两句实话** —— ① 列出真正可能贵的四项（双构建目录 / 205 个 ctest 进程启动 / 21 条 E2E / 编译），并明确「T1' 只覆盖 ctest 分层，**PoC 立项须先测耗时占比再定分层粒度**」；② 承认 63,272 行维护成本在 P5/P6 前持续存在，⛔ 不得用「已有对账闸」冒充「成本已降」 |
| **N1** | NIT | `src/tlm/crossbar_tlm.cc:106-133` 行号越界（该文件仅 56 行） | ✅ **确认**：`wc -l` = 56，且只有 `connect*Bus`；自应答逻辑在**头文件内联** | ✅ **已修**：R2 改引 `include/tlm/crossbar_tlm.hh:106-132`（`route_address` → `resp_out[i].write` 回**源**端口 → `req_in[i].consume`），并注明 .cc 仅 56 行 |
| **N2** | NIT | P-2.2 的变异是未来时（「若某次改版」），违反本文 §6 通用要求② | ✅ **确认** | ✅ **已修**：补**当下可执行变异**（在 `stream_adapter.hh:136-162` 的 `send()` 里 `port->send()` 前插 `replace_txn_block` ⇒ 本条 SHALL 红）；并把主张从「证明身份只能靠 Bundle」收窄为「**只判否定面**：extension 不存活；肯定面归 P-1.4/P-1.5」 |
| **N3** | NIT | P-1.2 反向断言缺有效期 | ⚠️ **部分采纳** | ◯ **不单独加行**：P-1.2 的判据本体已含「不注入 backing ⇒ 拿到 `0xDEADBEEF` ⇒ 红」，其有效期与 `memory_tlm.hh:292` 的哨兵行为**同命**；该依赖已在 §9 R2 与 P-1.9（`referenceData` 取代字面常量）中隐含覆盖。**理由**：为每条判据单列有效期会把 §6 变成清单堆叠；改为在 §6 通用要求④统一约束 + P-5.8 示例一处 |
| **N4** | NIT | P-5.4 名实错位（实测的是「单槽单在途」，不是「V-25 可证伪性」） | ✅ **确认** | ✅ **已修**：P-5.4 改名并绑定裁决 4（「这条实测裁决 4 有没有把 V-25 掏空」），并把「回声恒真」的检出责任**显式分派**给「P-5.4 不抛 **且** P-5.4b 也不红」的组合条件 |
| **N5** | NIT | 槽名 `inbound_response` 与 H-3「来自上游的请求」语义不一致；`ShellOutstanding` 层级归属未写 | ✅ **确认** | ✅ **已修**：槽名统一为 **`request_channel` / `response_channel`（配对通道）**，H-3 同步改写；并写明「两通道均在**同一条壳↔叶跳**上」（裁决 4 表格上方） |
| **N6** | NIT | §4 表「见 §7.3」应为「见 §8」 | ✅ **确认**（不复用 `TrafficGenTLM` 的理由在 §8 末条） | ✅ **已修** |
| **N7** | NIT | `abi/cpptlm_emulator.cc:192-194` 文件错误 | ✅ **确认**：`src/CMakeLists.txt:192` = `add_library(cpptlm_emulator SHARED abi/cpptlm_emulator.cc)` | ✅ **已修**：改引 `src/CMakeLists.txt:175`（core STATIC）+ `:192`（emulator SHARED） |
| **N8** | NIT | §2.2「我们的对应物」列含未实施类，需标「规划中」 | ✅ 确认，但**已在改写中消解**：§2.2 重写后**删除了该列**（改为「采纳度」），未实施类名只出现在 §4 拓扑表（该表标题即「拓扑形态」，属设计目标） | ✅ **无需额外改动** |
| **N9a** | NIT | P-1.7 变异「写死 `type_id=42`」在注册表恰好分配 42 时失效 | ✅ **确认**（恒真风险） | ✅ **已修**：变异改为「改注册表分配顺序 / 让 M 侧硬编码而非查表 ⇒ 三点不一致 ⇒ 红」 |
| **N9b** | NIT | P-1.8 要求的「响应保留 cmd」在现行 codec **不存在**，实质是新增行为 | ✅ **确认**：`encode_external_response`（`tlm_unit_codec.hh:174-177`）只 `replace_txn_block`、不动 cmd；且 `Packet::reset()`（`packet.hh:250`）置 `cmd = CMD_INVALID` | ✅ **已修**：新增前置判据 **P-0.5**（codec 须保留出向响应 cmd），并在 P-1.8 标注它不是既有行为；另补 **V17-16** |

---

## 三 · 审查者已排除的替代方案（我方复核同意）

| 被否方案 | 审查者理由 | 我方复核 |
|---|---|---|
| 「裁决 1 应走 `examples/` 路线」 | examples 单文件无法承载类复用，会逼出双份类定义（违反 doc16 §3.2 禁双实现）；且 CEP spike S1/S2/S3 **实际结局**已注册 ctest 成永久回归门（`examples/CMakeLists.txt:99-128`）⇒ 先例的真实结局恰是「永久锚」 | ✅ **同意，且这是比本文原论证更强的论据**。已采纳：裁决 2 的分歧表述以「先例实际结局」为准。（⚠️ 本条我方原稿未用到该论据 —— 属审查者补强，接受） |
| 「裁决 4 已掏空 V-25，应 BLOCK」 | V-25 作用域是壳↔叶跳；两槽若落外部跳则不在其管辖面（`ADR-X.20` D2 明文外部跳可 N 笔在途）；若落壳↔叶两通道则每通道单在途保住期望独立已知 ⇒ 两种解读 I3 均不恒真 | ✅ **同意不 BLOCK**，但采纳其 S4：论证措辞须更正 + V-25 文本修订须登记（→ 已做，见 S4/S4③） |
| 「P-2.2 恒真，应删」 | 它守的是「adapter 不拷 extension」这一**从未被测**的设计前提，反向断言有效；只缺当下变异 | ✅ **同意保留**，已补变异（N2） |
| 「B1~B4 全垮 ⇒ §7.2 重裁」 | B1/B3 独立成立；B2/B4 修数字与机制后仍成立 | ✅ **同意**，结论「不得删除」不变 |
| 「T1~T5 打发了用户真实诉求」 | 部分成立：「回归时长」对症但缺数据、「维护成本」是真实残余痛点 | ✅ **接受**，已补 §7.4 |

---

## 四 · 自指声明（必须记录）

本报告引用的**外部 gem5 证据**并非原样采信审查输入：首轮外部调研产出的以下引用**经本地 gem5 克隆逐条复核后判为不可用，已从本文剔除**：

| 被剔除引用 | 复核结果 |
|---|---|
| `src/base/date.cc:67-173` 的 `PacketTestObject` | `date.cc` 实为 **37 行**，`grep PacketTestObject` ⇒ **0 命中** |
| `src/dev/test/{packetgen,pacer}.{hh,cc}` | `src/dev/test/` **目录不存在**；`grep -rln "class PacketGen\|class Pacer" src` ⇒ **空** |
| `src/mem/simple_xbar.cc:492` 的 `ExampleBridge` | 未找到 |
| `packet.hh` 的 `deletePrimary()` / `deleteSecondary()` / `needResp()` | `packet.hh` 命中数 **0**；正确集合 = `needsResponse()`(`:240,:655`) / `makeResponse()`(`:1129`) / `deleteData()`(`:1423`) / `push/popSenderState`(`:573,:583`) |
| 「核心层零 gtest」+ `*_test.cc` 后缀 | **不准确**：全仓 **73 个 `.test.cc`**（后缀是 `.test.cc`），`src/sim/` 独占 9 个 ⇒ 已更正为「**有 gtest，但 0 个测事务往返**」（`grep -rl "sendTimingReq\|recvTimingResp" src --include="*.test.cc"` ⇒ 空） |
| `eventq.hh:1481-1484 changeNextTick` / `clocked_object` TickEvent 复用 / `util/update_binary_baseline.py` / `runlist.py` / `check_str_cnt` / `PARAM_BEGIN_DEPRECATED` / `tests/` 被 gitignore | 全部**复核不到**（`eventq.hh` 实 1207 行无该符号；`util/gem5art/` 无 `runlist`；`.gitignore` 无 `tests`）⇒ 已从本文删除 |

⇒ 由此固化为本文纪律：**§9 R0** + **V17-17** ——「外部 `file:line` 复核不到 ⇒ 该判据视为未取证，不得据以放行」。

---

## 五 · 收口状态

| 项 | 状态 |
|---|---|
| 结论层改动 | **无**（裁决 1~6 与 P0~P5 判据集维持） |
| 证据层改动 | S1~S6 + N1/N2/N4/N5/N6/N7/N9a/N9b 已修；N3 给出不单独加行的理由；N8 已由 §2.2 重写消解 |
| 是否需第 2 轮复审 | **否**（0 BLOCKER，按预算规则非 BLOCKER 不触发复审） |
| 文档性质 | 真源 1 **设计目标**，⛔ 未实施；V17-1~V17-17 **全未勾选** |
| 后续必需动作 | ① **`ADR-X.18` 起草**（含 R1b 的 V-25 文本修订）→ ② planner 立项 `cpptlm-tlm-unit-poc` → ③ builder 实施 P0 节 → ④ PoC 本体 |
| ⚠️ 不在本回合做 | `AGENTS.md` / `docs/README.md` 的指针登记：`AGENTS.md` **不在 architect 写集**（`arch-docs.json::arch_paths` = `docs/adr`、`docs/architecture`、`docs/designs`、`docs/guide/cep-usage.md`）⇒ 已登记为 §9 R6，需用户口令或 builder 角色补 |

---

## 六 · 第二轮复核（2026-12-04，用户指定第二克隆 `/workspace/main/gem5`）

**触发**：用户指出本地另有 `/workspace/main/gem5`，要求据此审查本文的测试/示例覆盖是否完整。

### 6.1 交叉复核结论：剔除项**在两个克隆中一致** ⇒ 非版本差异

| 项 | 克隆 A（`/tmp/opencode/gem5`，`9d36889`） | 克隆 B（`/workspace/main/gem5`，`f5c5a6e`） |
|---|---|---|
| `src/dev/test/` | 不存在 | **不存在** |
| `class PacketGen` / `class Pacer` | 0 命中 | **0 命中** |
| `src/base/date.cc` | 37 行，无 `PacketTestObject` | **37 行，无 `PacketTestObject`** |
| `ExampleBridge` | 未找到 | **未找到** |
| 测 `sendTimingReq`/`recvTimingResp` 的 gtest | 0 | **0** |
| N-1（verifier 指向 `ref/hello`） | 成立 | **成立** |
| `.test.cc` 总数 / `src/sim` 数 | 73 / 9 | **66 / 8** ⇒ 数字随 commit 漂移 ⇒ 本文改为**区间 + 「不固化，实测取数」** |
| `[[deprecated]] MasterPort` 行号 | `:355` | **`:332`** ⇒ 同上，本文改按符号引用 |

### 6.2 本文被查出并修正的 **2 处事实错误**（初稿残留）

| # | 错误 | 实测更正 |
|---|---|---|
| **X-1** | §2.2 把 `SimpleMemobj` 标为「与我们**形态 A** 同构」 | ⛔ **错**。`simple_memobj.cc` 内 `bundle`/`adapter` **0 处**、`PacketPtr` 10 处 ⇒ 它是**形态 B（Packet 直连）**。⇒ 已改写该行，并新增「**映射局限**」一行：**gem5 没有 Bundle/StreamAdapter 层 ⇒ 形态 A 在上游无对应物**，裁决 4 用于形态 A 属**无先例可依**，⛔ 不得拿 gem5 当背书 |
| **X-2** | §2.2 写 `CPUSidePort : SlavePort` / `MemSidePort : MasterPort` | ⛔ **错**。实为 `CPUSidePort : **ResponsePort**`（`simple_memobj.hh:54`）/ `MemSidePort : **RequestPort**`（`:136`）。⇒ 反而**加强**了 §2.5 与 R9 的命名结论（教程代码本身已完成 `[[deprecated]]` 迁移） |
| **X-3** | 裁决 1 选项 B 与分歧理由仍以「gem5 的 `src/dev/test/` 进生产库」作依据 | ⛔ 该路径不存在 ⇒ 改为 `src/learning_gem5/` + `src/cpu/testers/{memtest,traffic_gen}/`（均实测存在） |

### 6.3 新发现的 **6 处覆盖缺口**（初稿确实漏了，非误标）

| # | 上游证据 | 缺口 | 处置 |
|---|---|---|---|
| **G-a** | `part1_test.py:31-49` `verifiers=()`（空元组 = 只保证不崩）vs `MatchStdout` vs `MatchStdoutNoPerf` | 原 T1' 只有**频率**一维，缺**断言强度**维；且**完全没有冒烟层** | ⇒ 新增 **P0b/P-1.0** + **T1' 第③维 `strength:`** + **V17-21** |
| **G-b** | `ref/simple` = `Exiting @ tick 18446744073709551615 because simulate() limit reached`（被掐断）vs `ref/test` = `because Ruby Tester completed`（自证） | ⚠️ **原判据 P-5.1「≤N 拍完成」在两种情形下都为绿 ⇒ 恒真风险** | ⇒ 新增 **P-5.9 终止原因判据** + **V17-21** |
| **G-c** | `simple_memobj.hh:54/:136` = 2 个 CPUSidePort（inst/data）→ 1 个 MemSidePort | §4 的 1:1 链**没压到多入一出汇聚**；P-5.5 的 handle 反查在汇聚下才真正高危 | ⇒ 新增 **P-6.2** + **V17-20** |
| **G-d** | `src/sim/port.test.cc:107-127` `OverwriteConnection`（**允许**重绑并静默解绑旧对端）+ 4 条 `PortDeathTest.TakeOver*` | 原 P-4.4 只覆盖「未绑定」，**没覆盖「二次绑定」** —— 而 ADR-X.15 决策 2b 明文这是**静默劫持**风险 | ⇒ 新增 **P-4.5** + **V17-22**，并写明**与 gem5 有意分歧** |
| **G-e** | `simple_object.hh` 仅 15 行、无端口无行为；`run_simple.py` 拉起 | 真源 15 §3.2 的**形态 B/C 在拓扑级一例都没有**（P1 只在单点 A-2 测过）⇒ 上游的台阶是「裸对象 → 有端口 → 有状态」，我们只有最后一级 | ⇒ 新增 **P-6.1（形态 B 拓扑例）/ P-6.3（形态 C）/ V17-20**，并在 §4 加显式缺口声明 |
| **G-f** | `simple_cache.hh:247`「**evicts a random entry** to make room」 | ⚠️ **驱逐/writeback 是「无入向请求对应」的单元自发事务** ⇒ `parent` 取 0 还是被驱逐请求 handle？`completion` 谁写？与 I5 相关，`ADR-X.20` §4.2 **只界定了父写子块**，未界定自行发起 | ⇒ 本文**不裁决**，登记为 **§9 R10** = `ADR-X.18` 的**第二项输入**（第一项是 R1b 的 V-25 修订）；PoC 阶段 ⛔ 不引入驱逐型叶子 |

### 6.4 覆盖矩阵（复核后）

| 真源 15 §3.2 形态 | P1（单点） | 本文 PoC（拓扑级，复核前） | 复核后 |
|---|:---:|:---:|:---:|
| **A 壳包 ChStream** | ✅ A-2 | ✅ §4 三单元 | ✅ 维持 |
| **B Packet 直连** | ✅ A-2 | ⛔ **缺** | ✅ **P-6.1** |
| **C 纯壳/容器** | 基类默认 | ⛔ **缺** | ✅ **P-1.0 / P-6.3** |
| 多入一出汇聚 | — | ⛔ **缺** | ✅ **P-6.2** |
| 单元自发事务 | — | ⛔ **缺** | ⏸ **R10 → X.18**（PoC 不引入） |
| 拆分/聚合（`completion≠NONE`） | ⏸ P2 | ⏸ 明确不做（§8） | ⏸ 维持 |

### 6.5 判定变更

**维持 `APPROVE_WITH_CONDITIONS`，0 BLOCKER**（结论层未动）。本轮新增的 X-1/X-2/X-3 属**本文自身证据层**失实，G-a~G-f 属**覆盖缺口**，均已修复入 v0.2；`docs_sync_check --strict` rc=0。

⚠️ 但须诚实声明：本轮发现的 X-1（形态误标）**直接削弱了裁决 4 的上游背书**——裁决 4 的结论仍成立（其成立条件已在正文改为「分槽 + 每通道状态机」并列为待 PoC 实测的假设），但**不能再声称有 gem5 同构先例**。X.22 起草时须按此口径写，不得引用本文 §2.2 的旧表述。

---

## 七 · critic 轮（2026-12-04，第 2 轮 · 档位 `arch` 继承第 1 轮）

**判定**：`APPROVE_WITH_CONDITIONS` · `mergeable: yes` · `scope_exceeded: true` · **0 BLOCKER**

### 7.1 契约面核查（critic 逐条判定，均无抵触）

| 核查项 | 结论 |
|---|---|
| 裁决 4 vs `ADR-X.20` V-25（`:275`） | 字面冲突**确实存在**，但 §9 **R1b** 已显式登记且修订流程在走（`ADR-X.18` D5 + 其 V-11 收口 + 本文 §6 P0 节 gate）⇒ 属「已走修订流程」，**不命中 BLOCKER 第 1 类** |
| 裁决 1（手工接线）vs `ADR-X.21` D2/D7 | X.21 仍是 Proposed 且 F-11 自承「TlmUnit 未注册、无生产装配」⇒ **时序先后，非抵触** |
| 裁决 5（混合驱动）vs `ADR-X.21` D4 | D4 管 Packet 平面（与裁决 5 一致）；ChStream 侧 tick 驱动是既有实现事实、不在 D4 裁决域；PoC 不经 ModuleFactory ⇒ `setDelay` 不被调 ⇒ latency 语义为 0 ⇒ **无实际抵触** |
| §9 R4「有意划界」 | **充分**（防误读警告 + §8 不做清单 + V17-2 三重） |
| 伪决策检查 | 全文严格停在「设计目标（未实施）」；「已同构 ✓」指向 **P1 已实施**的既有物；R10 明写不裁决；头部决策源与两份 ADR 实际 Status 一致 |
| 抽查仓内证据 | 6 处全命中（E-2 / E-3 / H-3 / P-0.5 / **B-4 的 `rddf_stage_gate.sh:372` vs `:379` 两分支描述准确** / R6-R7 写集声明） |

### 7.2 finding 与处置

| # | 级别 | finding | 处置 |
|---|---|---|---|
| C-1 | SHOULD_FIX | §6 通用要求②③（每条给变异 / 每条正向配反向断言）与**实际写法不一致**：P-1.0、P-3.1~3.4、P-4.1~4.4、P-5.1~5.3、P-6.1~6.3 无变异列无反向断言 ⇒ 实施方无法区分「豁免」与「漏写」 | ✅ 采其「收窄口径」选项：改为「⭐ 条目 + P1/P2 组必须本文给变异；其余誊入 change 的 `design.md`/`tasks.md` 时补齐（挂 V17-19）」+ 声明「本文是判据**清单**非**实现**」+「实施期仍缺 ⇒ V17-19 对账判红」 |
| C-2 | SHOULD_FIX | 缺「PoC 拓扑人工无环确认」条目：`ADR-X.18` B-1 过渡纪律 + R2（同步投递 + 成环 ⇒ 栈溢出）直接适用 §4，但本文 §9/§10 无对应 | ✅ 已补 **§9 R11**（指针 X.18 B-1 / V-14；并记「本文不自建深度守卫」的理由归属） |
| C-3 | SHOULD_FIX（标 scope_exceeded） | `docs/adr/README.md` 索引行指向 **`ADR-X.22-…`** 而磁盘是 `ADR-X.18-…` ⇒ 悬空引用。critic 自注「按只读纪律未执行验证，依据推断」 | ⚠️ **部分采纳 + 补实证**：悬空**确实存在**（根因 = 我在重编号**之前**跑了 `gen_adr_index.py --write`）；已由我自己 `--write` 重跑修完（X.18 入表、`grep ADR-X.22` = 0、`--check` rc=0）。因该文件不在本轮 `diff_or_paths` ⇒ 按预算规则**不入返工队列**，仅记账 |
| N-1 | NIT | `docs/architecture/README.md:56` 写「v0.1」vs 本体 0.2；「P0~P5」vs 实际含 P6 | ✅ 已改（版本 + `P-0~P-6（45 条）` + 「已升格 ADR-X.18」） |
| N-2 | NIT | §7.3 标题「三维分层」而表内 4 维 | ✅ 已改「**四维**」 |
| N-3 | NIT | V17 编号乱序（15/16/17 在 9 前、19 落在 §12） | ◯ **不在本文重排**：V17 编号是跨文档引用锚（X.18 与 README 均按号引），就地重排会打断引用链 ⇒ 登记「立项誊写时随 V17-19 同批重排」 |
| N-4 | NIT（转达 X.18 轮） | `ADR-X.18` Metadata 的 AC 映射列了 **P-4.5**，但 X.18 无 V 覆盖它（P-4.5 依据 `ADR-X.15` 决策 2b，不属「转发与方向」） | ✅ 已修（X.18 侧删该映射并写明归属 X.21 族）；顺带修掉本文 §1.1 H-1 行对「`ADR-X.20` §4.3」的误归属（流程图在**真源 15**） |

### 7.3 critic 建议的验证项 —— 已全部实跑补证

| 项 | 结果 |
|---|---|
| `ls docs/adr/ADR-X.22-*` vs `ADR-X.18-*` | 0 vs 存在 ⇒ 悬空确认（把 critic 的「推断」升为实证） |
| Catch2 无匹配 tag | `cpptlm_tests "[__nonexistent_tag_xyz__]"` ⇒ **rc=2**（复跑确认，支撑 B-4） |
| B-4 的 4 个 improvement AC 行号 | 4/4 该行均含 `cpptlm_tests` ⇒ AC 以命令为判据成立 |

### 7.4 由 doc16 审查轮转来的新增登记（非 critic finding）

⚠️ **P-4.5 的实施归属缺口**：`isBound()` 守卫只在 **Step 7c**（`src/core/module_factory.cc:1598`），而 PoC 手工接线**绕过 Step 7c** ⇒ P-4.5 要么改核心 `PortPair`（`simple_port.hh:51-54` 构造即无条件 bind；改它须先全量回归确认仓内无既有静默二次绑定依赖），要么在 PoC 侧加本地守卫。**当前无任何文档认领** ⇒ 已在本文 §6 就地登记，要求 PoC change 立项时显式二选一。

### 7.5 双审合计

| 轮 | 结论 | BLOCKER |
|---|---|:---:|
| oracle（一审 + 外部证据二次复核，共 2 次调用） | APPROVE_WITH_CONDITIONS | 0 |
| critic | APPROVE_WITH_CONDITIONS | **0** |

⇒ **doc17 的 oracle→critic 双审要求已达成**；版本升 **0.3**；`mergeable: yes`。
⚠️ 诚实边界：critic 的 `mergeable: yes` 指**文档可入库**，⛔ 不授权 PoC 编码 —— 编码前置是 `ADR-X.18` 签发（本文 V17-13 自锁）。
