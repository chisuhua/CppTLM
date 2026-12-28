# ADR-X.26 · 选项 G「L2 流槽模板化」正式评估

> **性质**：⛔ 不是新的审稿记录（主记录 = `.rddf/reviews/ADR-X.26.md`）。本文件是 **选项 G 的评估底稿 + 决策前置包**，结论经 oracle → critic 审查后，其**规范性部分**落 `docs/adr/ADR-X.26-stream-bundle-leaf-layer.md`（选项表 + D26-8 + Consequences + Verification）与 `docs/architecture/21-stream-bundle-leaf-design.md`。
>
> ⚠️ **处置状态（2026-12-29 · oracle 判定 `REJECT`）**：本底稿的 **甲档倾向、G2-a+G2-d 并列、§1.2 成功定义、GAC-1/GAC-3/GAC-5、§4 AC 影响面矩阵**均**未被采纳**。**有效决策 = `ADR-X.26` 的选项 J + D26-8**（首刀维持非模板；已裁边界与未裁决项移交 follow-up improvement `cpptlm-tlm-unit-stream-bundle-leaf-generalization`）。本文件 §3/§4/§5/§6/§8 **仅作未采纳方案的过程材料保留**，**不得**被引用为决策依据；follow-up 的判据候选取自 `docs/architecture/21-stream-bundle-leaf-design.md` §9.1 的 `EXT-AC-1~6`（**非**本文件的 GAC-1~10）。
> **本轮已修正的自身错误（oracle 指出，均属实）**：① §1.1 形态③ 承诺的「第二族接口骨架」**未交付**（§5 只有散文判据）→ 改指 doc21 §9.1；② §1.2 把「Backend 接口不复制」设为 G 必要条件 ⇒ **与 G2-d 冲突且因果错误**（非模板 `OtherLeaf` + 非模板 `OtherBackend::step(OtherLeaf&)` 本就可用）→ 已改判据；③ G1-a 的通道描述**漏 `Dir`**（方向决定单写者归属，`V26-5` 依赖）→ 已补；④ §3 G-5 把 `LastBeat` 拍快照与 payload 内 `last` 字段耦合 ⇒ **伪耦合**（不含 `last` 的流同样产生拍前快照）→ 已解耦；⑤ 选项字母 **G 已被 `HybridCacheWrapper` 时序选项占用**（ADR 选项表 A~I）→ 本评估的「选项 G」实为**选项 J**；⑥ §4 AC 矩阵**伪引文**：「5 公共头 / L1 grep」在 improvement AC-2 而非 ADR V26-2；「33 叶子逐字段比对」在 V26-12/AC-8 **均不存在**（两处原本就只对 MemMapped 5 流快照做差分 ⇒ MemMapped 行为不变则**一行不改**）；AC-3「恰 5 限定在特化」是**自我制造**的需求（V26-3 本就只查 `MemMappedSlaveLeafBase`）→ 已降级；⑦ GAC-4 的 `decltype(accessor_i)` **不是合法 C++**；GAC-5 的 `sizeof(...)==N` 应为 `std::extent_v`/`std::tuple_size_v`，且其引用的「fire[5] ↔ 5 流名」既有断言**不存在**；⑧ GAC-3 用裸 `std::is_invocable_v` 判 0 参访问器**判不出返回类型错配** → 正确形态 `std::invoke_result_t` + `std::is_same_v`；⑨ 三套编号互相撞车（§1.1 的 ①②③④ / §6 的 甲丙乙 / §9 的「选①/②/③」）且「乙」一词两义 → 已统一为「**甲/丙+/乙**」三档并废除 ①②③④ 形态编号；⑩ §9 禁写清单漏 6 条真坑（选项字母重号 / 把 follow-up 能力写成首刀 `V26-*` 代码 AC / 对 untracked 文件用裸 `git diff` 证零改动 / `LastBeat` 与 `payload.last` 耦合 / 裸 `is_invocable` / 单 `PayloadT` 冒充异构泛化验证）→ 已补。
> **触发**：用户 2026-12-29 裁决走「乙」= 正式评估「L2 流槽模板化」作为 ADR-X.26 新选项，并**批准多轮 metis + oracle + critic**（既有评审预算已用尽，本轮为用户显式批准的增量预算）。
> **审查链**：metis（gap 分析 1 轮，单独先行）→ oracle（1 轮，**REJECT**）→ critic（增量，待跑）
> **锚点**：`ADR-X.26`（Proposed）· `doc21`（v0.2）· `CppHDL@af302f192a70f7c053e3c5d8d21591abec952246` · 事实基线 = `.rddf/reviews/ADR-X.26-component-library-coverage.md`（已核验，本文件不重证）

---

## 1. 评估目标与成功定义

### 1.1 产出物形态（metis 隐藏意图 #2/#3/#4 的混合，**由 architect 裁定**）

用户说「正式评估 L2 流槽模板化」，可对应四种产出：

| 形态 | 内容 | 本次是否采纳 |
|---|---|---|
| ② 决策记录 | G 及其子问题的选型对比表写进 ADR | ✅ **本次产出**（§3/§4/§6/§7） |
| ③ 可机判扩展缝规格 | 第二族最小样例的接口骨架 + 可编译探针条款 + 验收判据草案 | ⚠ **原承诺的「接口骨架」未交付**（§5 只有散文判据，无任何 C++ 骨架）→ 实际产出改落 `doc21` §9.1 的 `EXT-AC-1~6`（**非**本文件 GAC-1~10），**不占用** `V26-*` 编号、不映射为首刀实现 AC |
| ④ 选项表补漏勘误 | 区分「B = backend 模板化」与「G = L2 流槽模板化」 | ✅ **本次产出**（ADR 选项表新行） |
| ① 首刀即通用 | 直接改 D26-1 与 14 条 AC 的实现形态 | ❌ **本次不产出**（成本对比见 §6，由用户裁决） |

### 1.2 G 的成功定义（**前置裁决**，metis 歧义 #2）

> **G 成立 ⟺ 新增一个协议族时，「流槽 + 握手 + fire + 快照」这套机制被复用。**
> **G 不成立 ⟺ 只把 L2 改名成模板，而叶子映射 / 协议 FSM / 多接口聚合 / Backend 行为仍全部按族复制 ⇒ 缝是假的。**
>
> ⚠ **修正（oracle，2026-12-29）**：原表述「**且不需要复制 Backend 接口形状**」**已删除**——① 「Backend 接口不复制」**不是** G 的必要条件（按族非模板接口约 7 行/族，已在 `D26-8(c)` 显式接受为代价）；② 原推导「Backend 复用性 ⟺ L2 访问器可复用性，**不可分开裁剪**」是**伪因果**——非模板 `OtherLeaf` 配非模板 `OtherBackend::step(OtherLeaf&)` 本就可用强类型访问器，**无需任何模板共享**。

**判定依据**：`MemMappedBackend::step(MemMappedSlaveLeafBase& leaf)`（doc21 §5）把 Backend 焊在 L2 上。Backend 的职责是「按状态方程写 5 条流的 `ready`/`valid`/`payload` + 写 `last_beat`」—— 这要求它拿到**每条流的强类型 payload 访问**。⇒ **Backend 的可复用性 ⟺ L2 的类型化访问器可复用性**。两者是同一个问题，不可分开裁剪。

---

## 2. 事实基线（引用已核验结论，不重证）

来自 `.rddf/reviews/ADR-X.26-component-library-coverage.md`：

| # | 事实 | 对 G 的含义 |
|---|---|---|
| F-1 | 93 类组件中仅 1 类被首刀完全覆盖（`ChMemMappedRamSlave`）；`ChMemMappedRegBlock` 可复用 E2/E3/E4 ≈90% | 缺口真实存在 |
| F-2 | 缺口分三类：多接口（4 类）· 协议族异构（18 类）· 纯异构原语（69 类） | G 只需覆盖前两类 |
| F-3 | 通用 Stream 接口（`include/ch-cpu/core/stream_ports.h:19-34`）= 每通道 **3 叶子**（payload=`ch_uint<W>` **单标量** + valid + ready），**无 `last`**，不拆 per-field；仅存在于 `ch-cpu` 内部 | G 的目标形态之一 |
| F-4 | `examples/ch-riscv-soc-common/` 零 `ch_stream`：全 canonical MemMapped flat + 字段级 `<<=` ⇒ **首刀选型与 CppHDL 真实 SoC 装配模式一致** | 首刀方向正确，G 不动摇首刀 |
| F-5 | 桥接机制 `set_input_value` + `get_port_value` 对 **canonical MM 族 100% 成立**（零 bundle 端口、零 >64 位字面量叶子） | 机制不是 G 的瓶颈 |
| F-6 | 通用 Stream 族**机制断裂**：`StreamInPorts<P>` 无 ≤64 封顶，实际 payload `IdEx≈230`/`ExMem≈160`/`MemWb≈130` bit ⇒ `set_port_value` 高位静默截断 | **G 无法解决**（非模板化可解）⇒ G 的适用边界必须写明 |
| F-7 | ADR 选项 B 评的是 `LeafBase<BackendT>`（**backend** 模板化），否决理由「双注册类型两份准入」**只针对同类型内双 backend 切换**；对新增族不触发 ⇒ **选项表从未评估 L2 流槽模板化** | G 是真缺口，非重复评估 |
| F-8 | `ChStreamAdapterFactory` 4 种形态**全**是 req/resp 对，无「单 payload + valid + ready」无向通道 | 通用 Stream 通道同样装不进现有 adapter |
| F-9 | CppTLM 侧**不存在**通用 payload/valid/ready 通道抽象（28 个 Bundle 全是 typed req/resp） | CppTLM 侧需新增「通道 payload」语义 |

---

## 3. G-1 ~ G-8 逐条裁决表

> 每项列「分叉点 / 方案 / 对既有约束的破坏面 / **裁决前置**」。**裁决依赖顺序：G-2 → G-3 → G-1/G-4/G-5 → G-6/G-7 → G-8**（metis 要求：G-2 不裁决则其余全部悬空）。

### G-2（**前置**）Backend 的扩展形态

| 方案 | 内容 | 破坏面 |
|---|---|---|
| **G2-a** | L2 与 Backend **同步**模板化/参数化（Backend 接口随之泛化） | Backend 行为（FSM）仍按族 ⇒ 只省接口形状，不省协议语义 |
| **G2-b** | L2 模板化、Backend **按族独立**（各自 `step(OwnLeaf&)`） | **缝是假的**（metis slop 风险 #1）：新增族仍复制 Backend 接口 |
| **G2-c** | Backend 收窄为**类型擦除视图** | 与 ADR 选项 C（类型擦除，已否决）同族冲突 ⇒ 需重开 C |
| **G2-d** | 不扩展 Backend，**显式声明**「缝 = 流槽原语复用，Backend 按族复制」并给出每族复制面积估算 | 诚实但把「缝」的期望降到最低 |

**architect 草案倾向**：**G2-a + G2-d 并列**（接口形状复用 + 行为按族复制 + 面积估算公开）。**不倾向 G2-b**（假缝）。

### G-3（**真正的分界线**）模板化的对象是什么

| 方案 | 内容 | 破坏面 |
|---|---|---|
| **G3-a** | 只模板化**「Bundle 级流槽 + 握手 + fire + 快照」原语**（与叶子映射无关） | ✅ 可跨族（canonical MM 5 流 / 通用 Stream N 通道 都只是「若干 typed 槽」） |
| **G3-b** | 同时模板化**「通道 → 扁平叶子映射」** | ❌ **不可行**：canonical MM = 33 叶子（payload 拆 per-field）+ 带 `last`；通用 Stream = 3 叶子/通道 + 单标量 payload + 无 `last`。**一个模板无法同时承载** |

**architect 草案倾向**：**G3-a**（原语层泛化，叶子映射层按族特化）。
**推论**：「扩展缝」的诚实定义 = **只缝「流槽/握手/fire/快照」这层管道，不缝「叶子映射」与「协议 FSM」**。这直接决定 §6 的成本表。

### G-1 通道类型列表 vs 单 PayloadT

| 方案 | 内容 | 对 AC-3 的破坏面 |
|---|---|---|
| **G1-a** | **逐通道类型列表**（variadic `template<class... ChannelSpec>` 或 tuple），每通道独立 **payload 类型** + **`Dir`（方向：决定单写者归属，`V26-5` 依赖）**；⚠ **「有无 `last`」不是通道 trait**（见 G-5 修正） | ✅ 保住 AC-3「成员函数指针类型错配不可调用」——但需给出新形态的等价 `static_assert`（**精确返回类型相等** `std::invoke_result_t` + `std::is_same_v`；⛔ 裸 `std::is_invocable_v` 对 0 参访问器判不出返回类型错配） |
| **G1-b** | **单 `PayloadT`** 模板参数 | ❌ **不满足事实**：MemMapped 5 流有 5 个不同 payload（且 `RdReq`/`WrAddr` 刻意是不同 struct，ADR 有 `static_assert(!is_same_v<...>)`）⇒ 名义泛化，实际只能承载同构单流 |
| **G1-c** | 类型擦除 | ❌ 已否决（选项 C） |

**architect 草案倾向**：**G1-a**；**G1-b 直接标注「不满足 G-1 事实」**（metis 禁写项：不把单 PayloadT 当可行候选）。

### G-4 `kStreamSpecs` 在模板化后的形态

- `static constexpr StreamSpec kStreamSpecs[5]` 是**同构**数组；C++ **类型信息无法存入 constexpr 表** ⇒ 现设计的「bundle traits」必然是**类型 tag / 索引**。
- G1-a 下：spec 表仍可保持同构 constexpr 数组（元素含 tag），**但**「spec 表 ↔ 实际访问器类型」的编译期绑定需由**另一个类型级断言**承担（不能靠表本身）。

**architect 草案倾向**：保留 `constexpr` 同构表形态 + **新增**「对第 i 个 spec 取 `decltype(accessor_i)` 断言其 payload 类型 == spec 的 tag」作为绑定判据（GAC-4）。

### G-5 `LastBeat` 快照形态

- MemMapped：每流 `{valid,ready,payload}` + `fire[5]`。
- ⚠ **修正（oracle，2026-12-29）**：`LastBeat` / `last_beat` 是「**拍 k 的快照**」，结构恒为 `{valid, ready, payload}`；**`last` 只是部分 payload 的内部字段**（`MemMappedRdBeatBundle.last` / `MemMappedWrBeatBundle.last`）。**不含 `last` 字段的流同样产生拍前快照、同样进入 `last_beat`** ⇒ 「有无 `last`」**不是**通道 trait，**不得**用它决定快照形态。**原「`has_last` trait 决定 `LastBeat`」是伪耦合，已废止。**
- ⇒ 快照在 N 通道下的定型方式须显式定义（与 `last` 字段无关）。

**architect 草案倾向（已随 oracle REJECT 撤回）**：快照按 per-channel-shaped 定型；`fire[N]` 长度用 `std::extent_v`/`std::tuple_size_v` 锁（**非** `sizeof`）；MemMapped 特化下 `fire[5]` 与 5 流名一一对应的断言**逐字保留**——⚠ 经 oracle 核实：该断言在 ADR V26-3 与 doc21 §4.2 中**原本就不存在**，无「逐字保留」对象。

### G-6 C++17 + AC-2 作用域

- 根 `CMakeLists.txt:45` 是 C++23；首刀叶子 target **主动降级 C++17**（doc21 §2）以满足 AC-2 的独立 `-std=c++17 -fsyntax-only` 探针。
- 变参模板 / `if constexpr` / `tuple` / `variant` 在 C++17 均可用，但**模板实例化错误**在头文件探针下才暴露（传递 include、ODR、重复实例化）⇒ AC-2 的既有痛点会被模板化**放大**。
- AC-2 现含「L1 头不 include `mem_mapped_*` 且 `grep -c MemMapped` = 0」的通用性可机判项。模板化后：若通用原语层放 L1，grep 仍成立 ✅；若 L2 引入模板参数默认值含 MemMapped ⇒ grep 需限定范围。

**architect 草案倾向**：通用原语层落 **L1**（`stream_bundle_leaf.hh`），L2 保持 MemMapped 特化且不含通用默认值 ⇒ **AC-2 的 grep 范围不变**。

### G-7 首刀 14 条 AC 影响面（矩阵见 §4）

### G-8 三选一（成本表见 §6）

---

## 4. 首刀 14 条 AC 影响面矩阵（GAC-7 的实体）

| 首刀 AC | 映射 | 若 G 采纳（甲档）的影响 |
|---|---|---|
| AC-1（V26-1 改动面冻结） | V26-1 | **不变**（通用原语层落 L1 `stream_bundle_leaf.hh` + 第二族用例落**同一** `test/test_stream_bundle_mem_mapped.cc` ⇒ **零新增文件**） |
| AC-2（Bundle 契约 + C++17 探针 + L1 通用性） | V26-2 | **需改写**：探针范围 +1（通用原语层模板头）；「5 个公共头」→ 仍 5（不新增文件）；**L1 grep 规则不变** |
| AC-3（5 流契约可机判：spec 恰 5 元组 + 成员函数指针 `static_assert` + `num_ports()==1`） | V26-3 | **需改写**：泛化后「恰 5」限定在 MemMapped 特化；成员函数指针断言的**等价形式**需另立（GAC-3） |
| AC-4（`params.backend` fail-loud + 生命周期） | V26-4 | **不变**（参数契约属族层，不进通用原语层） |
| AC-5（单写者信号槽与夹具） | V26-5 | **不变**（机制正是被复用的部分） |
| AC-6a~6e（合法/非法/截断 golden） | V26-6~10 | **不变**（MemMapped 语义不变） |
| AC-7（相位/复位/多实例） | V26-11 | **不变** |
| AC-8（逐拍差分 + 黑盒 RAM 扫读 + 覆盖 + 负控） | V26-12 | **需改写**：「33 叶子逐字段比对」限定在 MemMapped 特化；第二族用例只跑「一次 fire + 背压稳定」 |
| AC-9a（构建/零回归/ASan/文档闸） | V26-13 | **需改写**：新增 target 链接依赖（若第二族需独立 TU）；ASan 覆盖范围说明 |
| AC-9b（推迟清单落盘） | V26-14 | **需改写**：推迟清单须写明「G 的哪些部分被推迟到 follow-up」 |
| **新增 V26-15** | — | **第二族最小样例的编译期 + 运行期证明**（GAC-1）—— 1 通道、单标量 payload、非 grep、非 `SUCCEED()` 空转 |

**判定**：14 条中 **9 条不变**、**4 条需改写**（AC-2/3/8/9a/9b 中 AC-9a+9b 合并计 1 → 实为 **5 条需改写**）、**1 条新增**。⇒ G 的首刀影响面**可控但非零**，且改写集中在「把 MemMapped 专属断言限定在特化内」这一类机械动作。

---

## 5. 可机判判据草案（GAC-1 ~ GAC-10）

| ID | 判据 | 判别力（为何不是口号） |
|---|---|---|
| **GAC-1** | **第二族最小样例**：定义一个**非 MemMapped** 的最小族（**1 通道**、单标量 payload `ch_uint<W>`、`valid/ready` 语义、**不**依赖 CppHDL 头），用**同一套原语层**实例化；① 过 AC-2 的 `-std=c++17 -fsyntax-only` 独立探针 ② 运行期夹具跑通**一次真实 fire**（非 `SUCCEED()` 空转） | 若原语层只是名义模板、实际仍要求 MemMapped 常量 ⇒ 必红 |
| **GAC-2** | **Backend 扩展性**：新增第二个 Backend（最小 mock，非 CppHdl），证明新增族**不必复制** `MemMappedBackend` 的完整接口签名；若结论是「Backend 按族独立」⇒ 必须**显式**写明并给出每族复制面积估算 | 防「只缝 L2、Backend 照抄」的假缝 |
| **GAC-3** | **AC-3 的模板化等价物**：新形态的**编译期**类型错配拒绝判据（如 `static_assert(!std::is_invocable_v<...>)` 或对访问器取 `decltype` 断言），且 MemMapped 特化下原有 5 名/5 元组/`num_ports()==1` 断言**不动** | 防 AC-3 退化为运行期检查 |
| **GAC-4** | **`kStreamSpecs` 类型承载**：明确模板化后形态（constexpr 同构表 / 类型级列表 / 并存），并静态断言「spec 表第 i 项 ↔ 访问器 i 的 payload 类型」一一对应 | 防 spec 表与类型脱钩 |
| **GAC-5** | **快照定型**：`static_assert(sizeof(last_beat().fire) == N)`（或 `tuple_size` 断言）；MemMapped 特化下「`fire[5]` ↔ 5 流名一一对应」断言逐字保留 | 防快照语义被抹平 |
| **GAC-6** | **边界实例化矩阵（编译期）**：0 通道 / 1 通道 / N=5 三种实例化的编译期行为显式断言（0 通道**显式拒绝**；1 通道可用；5 通道 == MemMapped 特化） | 防未定义边界 |
| **GAC-7** | **AC 影响面清单**：§4 矩阵落成文档表格，每条标「不变 / 限定在特化 / 需改写 / 实质失效」+ 对应测试载体变化；**不允许留「待定」** | 防影响面含混 |
| **GAC-8** | **AC-2 作用域迁移**：明确 L1/L2 头在 G 后的 grep 范围与探针命令（若 L2 保留 MemMapped 默认实参 ⇒ 给出 grep 规则更新方式） | 防通用性可机判项被悄悄削弱 |
| **GAC-9** | **选项表补漏**：ADR-X.26 选项表新增一行明确区分「B = backend 模板化」与「G = L2 流槽模板化」 ⇒ 可 grep 校验 | 防后人重复「该选项未被评估」的发现 |
| **GAC-10** | **推迟档的非免费证据**：若结论为推迟，必须落一份**可被 follow-up 直接引用**的决策前置包（含 G-1~G-8 裁决 + 未裁决项清单 + GAC-1~GAC-10 作为 follow-up 的 AC 候选），并以「follow-up 提案引用本决策 ID 即可、不必重开选型争论」为可机判目标 | 防「推迟 = 成本消失」的错觉 |

---

## 6. G-8 三档成本对比（含「推迟 ≠ 免费」）

| 档 | 内容 | 首刀改动面 | 既有文本改动 | 新 Verification | follow-up 是否需重开选型争论 |
|---|---|---|---|---|---|
| **甲 · 首刀内证明缝** | L2 拆为「通用原语层（落 L1）+ MemMapped 族特化层」；在**同一测试文件内**加第二族最小样例（GAC-1） | 0 新增文件；L1/L2 结构重排；测试文件 +1 用例族；AC-2/3/8/9a/9b 改写 | ADR D26-1 微调（L1/L2 职责）+ 选项表新行 + D26-8；doc21 §4.2/§8/§10 | **+V26-15** | **否**（缝已被证明且边界已写死） |
| **丙 · 落决策前置包，首刀零改动** | 首刀代码**完全不动**；ADR 落「选项 G 已评估 + 结论 + 缝边界 + 未裁决项清单 + GAC 候选」 | **零** | ADR 选项表新行 + D26-8（规格）+ Consequences | 0（可加 1 条「选项表补漏」文档判据） | **部分**：边界已裁决（省掉 G-1~G-8 争论），但**缝的证明**仍需 follow-up 做（GAC-1 落为 follow-up 的 AC） |
| **乙 · 纯推迟** | 只在选项表记一行「已评估，未采纳，详见独立 ADR」 | **零** | 选项表新行 | 0 | **是**（follow-up 从零重走 G-1~G-8）⇒ metis Q9：**推迟 ≠ 免费，成本被推后且推后时约束更多**（下一族可能是 10 流 DCache / AXI4，而非 1 通道标量） |

**architect 草案倾向**：**甲**。
理由：(a) 首刀**尚未开工**（`openspec/changes/cpptlm-tlm-unit-stream-bundle-leaf/` 为空、ADR 未入 git）⇒ 此刻证明的边际成本最低；(b) 推迟不消除成本，只把它推到约束更多的时刻；(c) 甲的证明载体**零新增文件** ⇒ 不冲击 V26-1 白名单。

**甲 的已知反论（必须由 oracle 正面攻击）**：
1. **YAGNI**：第二个族尚不存在；1 通道标量样例**未必**代表真实的下一族（可能是 10 流 DCache / 5 通道 AXI4 / M+S fabric）⇒ 证明的代表性有限，甚至可能证明了一个**不存在的抽象**。
2. **首刀范围与风险上升**：首刀本旨是「交付可用的 MemMapped 桥接 + 差分验证」；加「缝证明」会稀释主线。
3. **YAGNI 的对偶风险**：现在就把 L2 拆两层，可能在 follow-up 真实需求出现时**又拆一次**（第一次拆的抽象边界猜错）。
4. **G3-b 的不可行性已定**：若第二族实际是 canonical MM 派生（DCache/Fabric，33 叶子 × 多接口），G3-a 的原语层仍可复用，但「叶子映射」层要重做 ⇒ 甲 证明的**只有原语层**，恰好是 follow-up **不一定**需要的那部分吗？（反向风险：证明了最通用但最不痛的部分。）

---

## 7. 必须显式回答的问题清单（Q1 ~ Q10）

| # | 问题 | 状态 |
|:--:|---|---|
| Q1 | G 的成功定义是「L2 复用」还是「L2+Backend 复用」？ | **§1.2 已定**（后者） |
| Q2 | 若「只做 L2 模板化、Backend 不动」，是否接受「新增族仍复制 Backend」作为代价？若不接受，Backend 的扩展形态是什么？ | §3 G-2（待 oracle 攻击） |
| Q3 | L2 模板化的对象是「Bundle 级流槽原语」还是「通道→扁平叶子映射」？后者是否根本不可被单一模板承载？ | §3 G-3（**倾向 G3-a，受 G-2 约束**；oracle 判定甲档 REJECT ⇒ **未裁决**） |
| Q4 | AC-3 的编译期类型错配拒绝是否可协商？类型列表方案下的等价形式是什么？ | §3 G-1 + GAC-3（待裁决） |
| Q5 | `kStreamSpecs` 是否必须保留 `constexpr` 同构表形态？ | §3 G-4 + GAC-4（待裁决） |
| Q6 | `LastBeat` 快照是公共契约还是族内私有？若公共，N 通道定型由谁负责？ | §3 G-5 + GAC-5（待裁决） |
| Q7 | AC-2 的「无 MemMapped 标识符 grep」在 G 后覆盖 L1 还是 L1+L2？探针范围是否扩大？ | §3 G-6 + GAC-8（**倾向：L1，范围不变**） |
| Q8 | G 若采纳，是否允许放宽「不做宽度参数化」的首刀范围？ | **不需放宽**：第二族样例 payload 宽度固定（≤64）；F-6 的 >64 断裂**不由 G 解决**，须写进缝的边界（GAC-2/§9） |
| Q9 | 选推迟档时，follow-up 是否仍需重走同一选型争论？ | §6（**已定：仍需，但边界已裁决 ⇒ 争论范围缩小**） |
| Q10 | 选①/②/③ 后，ADR 的 D26-1「非模板」文本、V26-1 允许文件清单、V26-3 断言各需怎么改？ | §4 + §6（**甲档**：D26-1 微调；V26-1 **不变**；V26-3 限定在特化） |

---

## 8. 缝的适用边界（必须写进 ADR Consequences，防误用）

**G 能覆盖**：
- canonical MemMapped 族内多接口（DCache/ICache/Fabric/RegBlock）—— 前提：叶子映射层按族特化，Backend 行为按族。
- 单接口协议族异构（AXI4-Lite 等）—— 前提：每族一份 Bundle + 一份 FSM + 一份叶子映射。

**G 不能覆盖（须显式登记为已知限制）**：
1. **payload >64 位**（F-6）：`set_port_value` 静默截断 ⇒ 通用 Stream 族（`IdEx≈230` bit 等）**不在 G 的解决范围**；需独立的 multi-word 桥接路径。
2. **多接口聚合**（DCache up+down、Fabric M+S）：G3-a 的原语层只解决「单组通道」，多组通道的聚合模型**另需**。
3. **纯异构原语**（CPU/NoC/chlib）：无 stream 通道语义，**不适用**叶子层。
4. **协议 FSM 语义**：G 不省每族的行为实现成本。

---

## 9. 禁写内容（防 AI slop，metis 明确列出）

- ⛔ 把「G-2 留待后续」当结论（它是前置裁决，留白 = 放弃评估）。
- ⛔ 把「单 PayloadT」当可行候选（不满足 G-1 事实）。
- ⛔ 宏图式「扩展架构愿景」；本次只评一个具体模板机制。
- ⛔ 「扩展缝已存在 / 高度可复用」之类无判据结论（除 grep 外必须挂 GAC）。
- ⛔ 把 `kStreamSpecs` 运行时化 / 类型擦除化写成「更灵活」（与选项 C 否决依据冲突）。
- ⛔ 替用户写「选①/②/③」的判定行（由用户裁决；本文件的 architect 倾向只是草案）。
- ⛔ 把「首刀代码改动」与「决策」混成同一步（先摆成本表，再由用户拍板）。

---

## 10. 审查轨迹

| 轮 | 审查者 | 结论 | 落点 |
|:--:|---|---|---|
| 1 | metis（只读，单独先行） | 6 节材料：隐藏意图 4 形态 / 歧义 6 项 / AI slop 风险 5 项 / 缺失 AC 10 项（GAC-1~10）/ 边界 10 项 / 建议修改 3 组 | **已吸收** ⇒ §1.1、§3、§4、§5、§6、§7、§8、§9 |
| 2 | oracle（审查域：其他审查） | ❌ **REJECT**（针对「底稿现稿 + 甲档草案结论」整体；**非**小修补）。根因：G-2 未裁先决下游、§1.2 与甲实际形态自相冲突、GAC-3/4/5 技术错误、§4 AC 矩阵伪引文、选项字母 G 重号。**最小可行替代 = 丙+**（首刀代码 / D26-1~7 / V26-1~14 / Non-Goals **零改动**；ADR 加**选项 J** + D26-8(a)~(d) + Consequences 一条代价 + **V26-15 纯文档判据（已勾）**；doc21 加 §9.1 非规范区 + `EXT-AC-1~6`；backlog 对账）。另发现 **V26-1 对 untracked 文件的 `git diff` 假绿**（ADR-X.26/doc21 未入 git ⇒ `git diff` 恒空）⇒ 改用 sha256 区段快照 | **已按丙+ 落盘**；底稿自身按 oracle 点名逐条修正并加 supersede 说明（见文首「本轮已修正的自身错误」10 条）。⚠ 落盘自检又抓到 1 处：V26-15 原写「恰有 1 行 `\| **J.`」而选项表实际行首为 `\| J.`（**字母无粗体**）⇒ 已改为 `\| J.` |
| 3 | critic（`review_profile: arch`，**增量**） | ✅ **APPROVE_WITH_CONDITIONS**（`mergeable: yes` · `scope_exceeded: false` · **0 BLOCKER**）。8 个 focus 点：选项字母 ✅ · `D26-8` 冲突面 ✅ · 一篇 ADR 多决策点 ✅（边界情况，与 `D26-6` 同性质）· `V26-15` 防偷运 ✅ · doc21 §9.1 非规范性 ✅ · `D26-8(b)` 技术事实 ✅（CppHDL 3 项实证抽查）· 悬空指针 ✅ · 过程日志 ✅（ADR 干净，doc21 命中 1 处 NITS）。**Finding-1（SHOULD_FIX）**：§三 零改动核验的 sed 区间在 `### D26-7` 标题行即闭合 + `head -n -1` 删之 ⇒ **D26-7 正文不在证据内**（原文「D26-1~D26-7 逐字一致」当时未被证明）→ **已闭合**：反向重建修订前基线（以 T0 全文件 sha256 自校验，逐字节吻合）+ 正确锚点重算区段哈希，`D26-1..D26-7`=`7963eaa1…` / `V26-1..V26-14`=`4c632de8…` 均已证明逐字一致。**NITS-1/2 已闭合**（doc21 §9.1 去评审轨迹；ADR→v0.4、doc21→v0.3）。**结论：可放行 builder P0，无需用户裁决** | 全部落盘；复核命令口径写入 `.rddf/reviews/ADR-X.26.md` §三 |

> ⚠ 本轮为**用户 2026-12-29 显式批准的增量评审预算**（既有 oracle/critic 额度已用尽）。critic BLOCKER 允许 1 次闭合复审。
