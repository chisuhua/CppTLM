# ADR-X.30: 流量发生器与 CppHDL 域的边界（对端模型档 / 角色划分 / 事务层一致性）

## Status

2026-12-31 · v0.5 · Proposed

## Metadata

- **Author**: architect（build agent · architect mode）
- **Date**: 2026-12-31
- **Parent**: `docs/architecture/15-tlm-unit-architecture.md` · `docs/architecture/21-stream-bundle-leaf-design.md` · `docs/adr/ADR-X.26-stream-bundle-leaf-layer.md` · `docs/adr/ADR-X.27-business-interface-bundle-and-cpphdl-bridge.md` · `docs/adr/ADR-X.28-regblock-spec-single-source-generated-table.md` · `docs/adr/ADR-X.29-tlm-unit-traffic-generator-form.md`
- **关联 change**: `backlog: cpptlm-tlm-unit-traffic-generator`（尚未立项；立项后回填 openspec 路径与 AC 映射）
- **AC 映射**: 待 planner 立项后回填（本 ADR 的 `V30-1`~`V30-6` 为**决策前瞻判据**；feature 级 AC 落 improvement 草稿）
- **详细契约**: `docs/architecture/22-tlm-unit-traffic-generator-design.md`
- **审稿记录**: `.rddf/reviews/ADR-X.30.md`（oracle → critic；轮次与逐组 finding 处置见该文件）
- **范围外（本 ADR 文档批次）**：不改任何源文件 / 配置 / 测试 / openspec 工件；不改 CppHDL 仓（`/workspace/main/CppHDL`）任何文件；不改 `ADR-X.26`~`ADR-X.28` 既有正文；不承诺 CppHDL 侧新增 master 面端口束；不承诺 `ch-verif` BFM 的任何改动
- **序号说明**: `ADR-X.29` 已占（流量发生器形态），本文取 `X.30`
- **一文档一决策**: 本文只裁「流量发生器与 CppHDL 域的边界」（对端模型档 / `MemMappedDriver` 身份 / 角色互斥 / 跨模型一致性义务）；流量发生器形态见 `ADR-X.29`
- **用户裁决（2026-12-31）**：**behavioral 模型与 cpphdl 模型之间不需要 cycle 对齐，只需在 packet 事务层一致** —— 落 D30-4；另「禁止其他 extension 承载交易事务是对的，但不得禁止其他 extension 承载业务内容」—— 落 `ADR-X.29` D29-7 与 `docs/architecture/15-tlm-unit-architecture.md` §5.1/§5.2（承载范围澄清）

## Context（背景与问题）

### 事实基础（读码实测，2026-12-31）

**CppHDL 侧三样不同的东西**（易被混为一谈）：

| 物 | 位置 | 角色 | 在 TLM 拓扑内 |
|---|---|---|---|
| canonical `MemMapped` 端口束 | `interconnect/canonical/**` | **协议契约**（字段宽度 / 编码 / 端口面名） | ❌ 契约 |
| `MemMappedDriver` / `MemMappedResponder` | `include/ch-verif/ch_verif_mem_mapped.h:6-14` | **测试侧 BFM**：`MemMappedDriver` 绑 `MemMappedMasterPorts` 面 ⇒ **总线主端**（驱 20 个 `ch_in` / 消费 13 个 `ch_out`）；`MemMappedResponder` 绑 `MemMappedSlavePorts` ⇒ **总线从端**；二者**在 CppHDL 仿真域内直驱 DUT 信号** | ❌ |
| `ChMemMappedRamSlave` | `include/ch-dev/ch_mem_mapped_ram_slave.h` | **可综合从设备**（DUT），顶层 `__io` 叶子平铺 `ch_in`/`ch_out` | ✅ 桥接对端 |

- **BFM 运行契约**：一拍微步 = ①`drive_phase` → ②`eval_combinational`（仅调度器）→ ③`sample_phase` → ④`tick`（仅调度器）→ ⑤`update_phase`；⛔ BFM 方法不得调 `sim.tick()`（`ch_verif_mem_mapped.h:14-21`）。`submit_read/submit_write` 只把请求塞进内部队列即返回 ticket（`:292-323`），引脚 `valid` 在其后的 `drive_phase` 才拉（`:742-779`），且对每通道头部事务做严格顺序 `req_accepted` + `id` 回显校验（`:807-888`）。
- **既有桥的槽字段映射与 master→从设备一致**（**更正 v0.1 的「方向相反」误读**）：`src/tlm_unit/mem_mapped_ram_leaf_cpphdl.cc:219-285` 读 L2 请求侧 `valid`+`payload` 与响应侧 `ready` → 驱 CppHDL `ch_in`；`:297-311` 回写请求侧 `ready` 与响应侧 `valid`+`payload` ← `ch_out` ⇒ **逐项同 master→从设备所需**；差别仅在 C++ 接口参数类型（锁 `step(MemMappedSlaveLeafBase&)`，`include/tlm_unit/mem_mapped_backend.hh:20`）与既有文件冻结面（`ADR-X.28` D28-6 零 diff 清单含 `src/tlm_unit/mem_mapped_ram_leaf*.cc`）⇒ **不需要新写 CppHDL 桥**。
- **既有从侧叶已有模型档机制**：`src/tlm_unit/mem_mapped_ram_leaf.cc:197-255` 与 `ADR-X.26` D26-3 / `ADR-X.27` D27-3：`params.backend` ∈ {`behavioral`,`cpphdl`}，OFF 下 `set_config({"backend":"cpphdl"})` 抛 `ParamValidationError` 且工厂返回 `nullptr`。
- **方向真源禁令**：`ADR-X.27` D27-1(b) ⛔ 不得按 CppHDL `MemMappedMasterPorts`/`SlavePorts` 类名推断方向；D27-3 接缝契约 = 顶层 `__io` 平铺 `ch_in`/`ch_out`，adapter 按业务接口 Bundle 契约驱动顶层扁平叶子（`set_input_value` / `get_port_value`），桥帮助件 fail-closed（形参锁 `const ch::core::ch_in<T>&`、`static_assert(ch_width_v<T> == ExpectedBits && ExpectedBits <= 64)`、初始化自检、⛔ 禁调 `Simulator::reset()`/`set_value`/`set_bundle_value`/`get_bundle_value`/`serialize`/`deserialize`）；≤64-bit 边界（D27-3 ④）。
- **Packet 平面有 cycle 结构、但无 credit / 背压**：投递 = `SimplePort::send()` **同步直调**对端 `recv()`（`include/core/simple_port.hh:115-121`）⇒ 入队发生在发送方 `tick()` 栈内、**不产生 `DELIVERY` 事件**；消费在接收方**下一个尚未执行的 `tick()`** ⇒ 同拍内按 `TickEvent.stable_id`（= `getStableId()`）字典序决定 ⇒ **0 拍或 1 拍**（`ADR-X.20` D5 R2 + `ADR-X.25` D25-3 确定性条）⇒ 固定配置确定可复现。但 `recvReq`/`recvResp` 只 `inbound_.push(pkt)`（**无界队列**，无容量/拒绝/等待）⇒ `ADR-X.25` D25-6 + F-11 明文 v1 不提供背压/retry/timing 契约；credit 机制**不在 Packet 平面**（`CreditStream` 36 行 0 引用 stub；真实实现 = NoC `RouterTLM` + `BidirectionalPortAdapter`、PCIe `FcTokenBucket`）⇒ 跨壳背压 = 已登记 backlog `cpptlm-tlm-unit-nonzero-latency-backpressure-research`（P3 暂缓）。
- **OFF 零 CppHDL 口径**：`ADR-X.28` D28-2 / D28-4；当前 CI **OFF-only**（`ci.yml` 不开 `CPPTLM_WITH_MEM_MAPPED_CPPHDL_BRIDGE`、无 CppHDL checkout）⇒ **Skipped 不计为通过**。
- **可执行性边界**：`external/` 下**无 `CppHDL`**；根 `CMakeLists.txt:71` 的 `CPPHDL_ROOT` 默认值本机不存在，实际工作树在仓外 `/workspace/main/CppHDL` ⇒ **ON 构建须显式指定 `CPPHDL_ROOT`**，且属**跨仓**依赖。
- **载荷面**：`Packet::payload` = `tlm::tlm_generic_payload*`；核心字段 `cmd` / `addr` / `data` / `len` / `response_status`（**5 值**：`OK/INCOMPLETE/GENERIC_ERROR/ADDRESS_ERROR/COMMAND_ERROR`，`include/tlm_legacy/tlm_stub.hh:51-57`）⇒ **无协议专属命名字段**；extension 挂在 `tlm_generic_payload` 上，`deep_copy_from` 克隆全部 extension，`clone_for_split` 深拷贝 extension ⇒ **业务 extension 可跨壳保真**（承载分工见 `ADR-X.29` D29-7）。

### 问题

用户 2026-12-31 的表述「Behavioral/(CppHDL MemMappedDriver) backend」把**不同层**的两样东西并列成同层级选项；同日追加裁决：**跨模型判据只需 packet 事务层一致，不需要 cycle 对齐**。本文裁：① `backend` 一词的分层；② `MemMappedDriver` 的身份与合理角色；③ 跨模型一致性义务的**粒度**与**适用范围**。

---

## Decision

**D30-1 · 术语澄清：`backend` = 对端叶的模型实现档；生成器侧无 backend**

- **层 1（模型实现档，属对端叶）**：`behavioral` = 纯 C++ 参考模型；`cpphdl` = CppHDL 周期模型 ⇒ **既有机制**（`params.backend`），归属**对端叶**；⛔ **生成器（master 叶）不持任何 backend**（见 `ADR-X.29` D29-4）。
- **层 2（CppHDL 域的激励源）**：`MemMappedDriver` / `MemMappedResponder` 是 **CppHDL 仿真域内**的 BFM：**不进 TLM 拓扑**、**不经 TLM 流槽**、BFM 方法 ⛔ 不得调 `sim.tick()`、**不可综合**。
- **裁决**：`MemMappedDriver` **不得**作为 TLM 叶子的 backend、⛔ 不得移植进 `include/`（移植破坏冻结面与 `ch-verif` 依赖白名单）。**真实技术劣势**：它**自带激励队列**（`submit_read/submit_write` 入队即返回 ticket）⇒ 放进生成器会让 BFM **取代 master 叶的流量发生职责**（请求不再由 master 叶 FSM 产生）、TLM 槽的 `valid` 保持纪律被队列解耦、且其严格顺序 `req_accepted` + `id` 回显校验（`:807-888`）无法透明表达任意乱序引脚流。
- **B3 的合法角色（登记，本期不采用）**：CppHDL 域内的**独立激励源 / 域内对拍参照** —— 与本生成器**正交**（它扮演主端，恰是生成器在 CppHDL 域内的对应物）⇒ 本议题**非目标**；若要跨域对拍，须先定义共享事务轨迹与同型号双实例（或先后两轮独立运行）的运行契约，另立议题。
- **业务 extension 不改变本分级**：协议字段跨壳由**业务 extension** 承载（`ADR-X.29` D29-7）⇒ **模型档与承载方式是两个正交维度**（前者=对端实现，后者=跨壳承载）。

**D30-2 · CppHDL 参与方式 = 复用对端叶既有 `params.backend="cpphdl"`；不新写 CppHDL 桥**

- **首刀形态**：对端叶取既有从侧 L3（`MemMappedRamLeaf` / `MemMappedRegBlockLeaf`），其 `params.backend` 选 `behavioral` 或 `cpphdl` ⇒ **CppHDL 参与面 = 既有 `CppHdlBackend` + 既有 ON 桥 target**，**零新 CppHDL 桥代码**。
- **理由（更正 v0.1）**：既有桥的**槽字段映射与 master→从设备所需逐项一致**（见 Context 实测）⇒ 差异只在 C++ 接口参数类型与冻结面 ⇒ **不存在「方向相反」**；v0.1 的「须新桥」是误读，本文作废该表述。
- **未裁**：以 **任意** CppHDL DUT（而非既有从设备型号）为对端 ⇒ 需新写 master 侧桥（与既有 ON 桥相位骨架同构、槽字段映射相同、接口参数类型不同）⇒ **非首刀**，需独立提案 + 跨仓基线（记录 CppHDL `HEAD` 与 `libcpphdl.a` sha256，`ADR-X.28` D28-8 先例）。
- **若未来新写 master 侧桥**，须沿用 `ADR-X.27` D27-3 的接缝帮助件不变量（形参锁 `const ch::core::ch_in<T>&`、`static_assert(ch_width_v<T> == ExpectedBits && ExpectedBits <= 64)`、初始化自检、⛔ 禁调 `Simulator::reset()`/`set_value`/`set_bundle_value`/`get_bundle_value`/`serialize`/`deserialize`）；**方向真源 = 通道描述符的 `Dir`**，⛔ 不得按 CppHDL 端口面类名推断；≤64-bit 边界不变。

**D30-3 · 角色互斥 = 构造期私有所有权（结构性满足，非运行期探测）**

- 既有 `CppHdlBackend` 在内部 `Impl` PIMPL 中**自持** `device_` 与 `simulator_`（`src/tlm_unit/mem_mapped_ram_leaf_cpphdl.cc:151-162`），且 `ADR-X.27` D27-3 规定端口在 adapter 构造时从**自有 `device_.io()`** 绑定 ⇒ **不存在**「外部 BFM 与 TLM 桥驱同一 DUT 实例」的可达路径 ⇒ 互斥由**封装边界**结构性满足，⛔ **不需要**运行期探测机制。
- ⛔ **不提供**「外部注入共享 DUT / 外部 `Face&`」的公开 API（若提供，`ch-verif` 私有 `binding_registry` 与 `num_srcs()` 抓不到 `set_input_value` 写入 ⇒ 静默后写覆盖）。
- **未来议题（本期非目标）**：「外部注入共享 DUT + 跨域互斥检测」⇒ 须 CppHDL 侧提供共享 ownership / claim 机制 ⇒ **跨仓独立提案**，本 ADR 不承诺。

**D30-4 · 跨模型一致性义务 = packet 事务层一致；⛔ 不要求 cycle 对齐（用户 2026-12-31 裁决）**

- **义务**：同一条**事务序列**（同一激励源产出）⇒ **behavioral 模型与 cpphdl 模型**产生**同一条事务层可观测结果序列** —— 每笔事务的**响应 payload / `resp` / `corrupt` / `id` 回显 / 对端副作用 / 完成与否**一致。**这是跨模型比较的最低要求（下界）**。
  - **判据方向**：`response_status` 比对本仓 stub 取值，`TLM_OK_RESPONSE = 0`（`include/tlm_legacy/tlm_stub.hh:51-57`）⇒ ⛔ **不得**用「>0 为 OK」判据（与 SystemC 参考实现方向相反）。
  - **「对端副作用」观测落点**：以对端**回读序列**为准（写后读回 / 寄存器回读）；`RegBlock` 的 SE sideband 属**壳内观测量** ⇒ 首刀**跨壳**判据**不含** SE。
- **非义务**：**cycle 对齐**。⚠️ **前提事实（更正 v0.3 的过强表述 + v0.4 的机制误用）**：跨壳**有** cycle 结构 —— `SimplePort::send()` **同步入队**、**不产生 `DELIVERY` 事件**；接收方在**下一个尚未执行的 `tick()`** drain ⇒ 同拍内按 `TickEvent.stable_id`（= `getStableId()`）字典序决定 ⇒ **跨壳交付延迟 = 0 或 1 拍**（`ADR-X.20` D5 R2 + `ADR-X.25` D25-3 确定性条；固定配置确定可复现）⇒ **behavioral 与 cpphdl 对端的完成拍号本就可能不同**（cpphdl DUT 内部延迟多拍）⇒ **正因如此，跨模型判据不能按 cycle 对齐**：逐 cycle 的时序、延迟、stall 相位、任意 cycle 时刻的在途笔数**允许不同**；⛔ **不得**据 cycle 差异判失败；⛔ **不得**把逐拍波形比对作为跨模型一致性判据。
- **适用范围**：仅对**同设备型号、同实例参数**的对偶成立（如 RAM 的 behavioral 实现 vs RAM 的 cpphdl 实现）⇒ ⛔ 不得跨型号比较（RAM 与 RegBlock 的窗口与寄存器语义不等价：`ADR-X.27` D27-3）。
- **与既有判据的关系（不冲突、且不放宽）**：`ADR-X.26` V26-12、`ADR-X.27` V27-5 的**拍级**差分判据**继续有效**；本条是**更弱的下界**，⛔ **不放宽**任何已签发判据。⚠️ **载体不同**：V26-12 / V27-5 的载体为**叶级夹具**；本条的载体为**跨壳端到端对拍**。
- **推论（边界）**：**cycle 级可观测性跨模型不可比** —— 延迟分布、stall 计数、队列深度随时间的曲线在两模型间**不具可比性**；⛔ 不得据此做性能结论。
- **生成器自身判据同粒度（用户裁决的直接推论）**：生成器的**跨模型对拍判据**亦必须是**事务层**（响应序列 / 事务结果 / 错误码 / 副作用逐笔相同）⇒ ⛔ **不得**逐拍比对 behavioral 与 cpphdl 对端（否则必假红）⇒ 与 `ADR-X.29` D29-8 的 M5 判据一致。
- **激励序列单源（两条硬约束）**：生成模式 / 地址序列 / PRNG **只在 master 叶一处**（`ADR-X.29` D29-4）⇒ 切换对端模型档**不改变**请求序列 ⇒ 「同一条事务序列」这一前提成立。**硬约束**：① **PRNG 只在许可消费时步进一次**（不得在未许可拍 / 重试拍 / 重读拍重复步进）；② **比对窗口 = `num_requests` 笔全完成**，窗口内 ⛔ **不得**触发 `max_cycles` 中止（触发即两模型不可比 ⇒ 判无效，不判一致/不一致）。

**D30-5 · OFF/ON 与依赖口径（不因本文放宽）+ 探针分类**

- **OFF 默认构建**：零 CppHDL 依赖；`cpphdl` 档在 OFF 下**不可用**（既有机制：`set_config` 抛 `ParamValidationError`、工厂返回 `nullptr`）—— 本文**不新增**该语义。
- **公共头探针（按类别分）**：
  - **L2 / L3 / 业务 extension / 接口类非壳公共头**：按 `ADR-X.27` D27-4 执行**两条独立命令** —— ① `-std=c++23 -fsyntax-only` 自包含；② `-std=c++23 -M` 依赖闭包**不含** `CPPHDL_ROOT` / `/CppHDL/` 路径、**不含** `core/module_factory.hh`、**不含**路径段末尾为 `print` 的头。
  - **`TlmUnit` 派生壳类头**：**显式豁免** `core/module_factory.hh` 与 `print` 两项（继承链决定必然命中：`include/core/tlm_unit.hh:29` → `core/module_factory.hh:23` → `<print>`）；**仍须**过 `-fsyntax-only` 自包含与「依赖闭包**不含任何 CppHDL 路径**」检查。
- **CI 边界**：当前 CI **OFF-only、无 CppHDL checkout** ⇒ ON 检查 **Skipped 不计为通过**。
- **跨仓事实**：CppHDL 工作树**不入本仓** ⇒ ON 构建须显式 `CPPHDL_ROOT` ⇒ 任何要求「本仓可自证 ON」的判据**不成立**。

---

## 选项对比表

| 方案 | 结论 | 理由 |
|---|---|---|
| **A. 对端模型档 = 既有 `params.backend`；生成器侧无 backend** | ✅ **采用** | 既有机制、既有验收（V26-12 / V27-5）、**零新 CppHDL 桥**；生成器与对端模型解耦；与用户表述的「behavioral / cpphdl」层吻合 |
| **B. 另写 master 侧 CppHDL 桥** | ⏸ **非首刀（推迟）** | 槽字段映射与既有桥同构，但需重写一份 ON 相位骨架 ⇒ 跨仓漂移面大；与 A 重复。仅当「测任意 CppHDL DUT」成为真实需求时另立提案 |
| **C. `MemMappedDriver` 作 TLM 叶子的 backend** | ❌ **否决** | 自带激励队列 ⇒ 取代 master 叶的流量发生职责；TLM 槽 `valid` 保持纪律被队列解耦；严格顺序 `id` 回显校验无法表达乱序流；且不进 TLM 拓扑、不经 TLM 流槽 |
| D. 把 `MemMappedDriver` 移植进 TLM（自建 BFM 等价物） | ❌ 否决 | 重造 CppHDL 已有能力；两套微步 / 队列语义必漂移；破坏冻结面与 `ch-verif` 依赖白名单 |
| E. 用 CppHDL `MemMappedDriver` 作**唯一**激励源 | ⏸ **非目标（放弃本议题目标）** | 与用户明确要的「TlmUnit 流量发生器」目标相悖；且失去 TLM 侧 JSON 装配 / 账本 / 观测面 |
| F. 复用既有 `CppHdlBackend` 但改其方向 | ❌ 否决 | **前提为假**（槽字段映射与 master→从设备一致，不存在「方向」可改）；真实不可改理由 = 接口参数类型锁定 + 冻结文件零 diff |
| G. 按 CppHDL 端口面类名决定方向 | ❌ 否决 | 违反 `ADR-X.27` D27-1(b) 明令；方向真源是通道描述符的 `Dir` |
| H. 允许同一 DUT 同时被 TLM 桥与 BFM 驱动（靠时序错开） | ❌ 否决 | 无全局仲裁的时序错开导致竞态与不可复现；替代方案 = D30-3 的构造期私有所有权（结构性杜绝），⛔ 不靠运行期探测 |
| I. 激励序列在 master 叶与对端叶各实现一份 | ❌ 否决 | 切模型档时请求序列会变 ⇒ D30-4 的「同一条事务序列」前提不成立 ⇒ 跨模型比较失真 |
| J. 跨模型一致性判据 = 逐 cycle / 逐拍波形比对 | ⏸ **非义务（明确不作义务）** | 用户 2026-12-31 裁决：不需要 cycle 对齐；且跨壳**有** cycle 结构但两模型延迟/stall 相位本就不同 ⇒ 逐拍比对会假红。⛔ 但**不**因此放宽既有 V26-12 / V27-5 的拍级差分判据 |

---

## 后果 / 代价

- **正面**：用户表述的「behavioral / cpphdl」落到**既有机制**上 ⇒ CppHDL 参与面从「新写桥」缩小为「复用既有 `params.backend`」；跨模型一致性有了**明确下界**（事务层一致）与**明确非义务**（cycle 对齐）；`MemMappedDriver` 的身份与合理角色一次澄清；角色互斥由封装边界结构性保证。
- **负面**：跨模型比较**只能到事务层** ⇒ 无法用跨域对拍得出延迟 / stall 类结论；「测任意 CppHDL DUT」推迟到独立提案；本 ADR 的 CppHDL 参与面**不含任何新桥代码**。
- **风险与边界**：事务层一致 ⇔ 同设备型号同实例参数 ⇒ 跨型号比较**无效**；cycle 级可观测性跨模型不可比 ⇒ ⛔ 不得据两模型的延迟曲线做性能结论；既有更严的拍级差分判据（V26-12 / V27-5）**继续有效** ⇒ 本文的「下界」不削弱既有验收；跨壳无 credit / 背压 ⇒ 跨壳流量**不可测背压**（M6 依赖 backlog）；构造期私有所有权 ⇒ 「外部注入共享 DUT」在 API 层不可达 ⇒ 若未来提出该需求，须先立跨仓 ownership/claim 议题。

---

## Verification（可勾选验收判据，前瞻）

> 本节是**决策前瞻判据**（可机判），非实测记录；feature 级 AC 落 improvement 草稿。

- [ ] **V30-1（术语分层可机判）**：本文含 CppHDL 侧三物对照表（canonical 端口束 / ch-verif BFM / 可综合从设备）；Decision 明示 `backend` = **对端叶的模型实现档**、生成器侧**无 backend**、`MemMappedDriver` ⛔ 不得作 TLM 叶子 backend 且给出真实技术劣势（自带激励队列 / `valid` 保持纪律被解耦 / 顺序 `id` 回显校验）；明示**模型档与承载方式正交**。
- [ ] **V30-2（无新桥 + 事实更正）**：Decision 明示首刀「CppHDL 参与 = 复用对端叶既有 `params.backend="cpphdl"`」、**不需要新写 CppHDL 桥**，给出既有桥槽字段映射的实测依据；明示「方向相反」是 v0.1 误读并作废；「测任意 CppHDL DUT」登记为非首刀。
- [ ] **V30-3（事务层一致 / 无 cycle 对齐 / cycle 前提事实）**：Decision 明示**义务** = 同事务序列 ⇒ 同事务层可观测结果（响应 payload / `resp` / `corrupt` / `id` 回显 / 副作用）一致；明示**判据方向**（本仓 `TLM_OK_RESPONSE = 0`，⛔ 不用「>0 为 OK」）；明示**对端副作用观测落点**（回读序列；SE sideband 属壳内观测量、首刀跨壳判据不含 SE）；明示**非义务** = cycle 对齐，且**同时**载明「跨壳**有** cycle 结构（`SimplePort::send` 同步入队、不产生 `DELIVERY` 事件；接收方在下一个尚未执行的 `tick()` drain ⇒ 按 `TickEvent.stable_id` 字典序 ⇒ 0 或 1 拍交付延迟；`ADR-X.20` D5 R2 + `ADR-X.25` D25-3）」这一前提事实 ⇒ 两者不矛盾（正因为有 cycle 且两模型延迟不同，才必须排除 cycle 对齐）；明示适用范围 = 同设备型号同实例参数；明示**不放宽** `ADR-X.26` V26-12 / `ADR-X.27` V27-5，且**载体不同**（V26-12 / V27-5 = 叶级夹具；本条 = 跨壳端到端对拍）；明示**生成器自身判据同为事务层**（⛔ 不逐拍比对）；明示激励序列单源 + **两条硬约束**（PRNG 只在许可消费时步进一次；比对窗口 = `num_requests` 笔全完成、窗口内不得触发 `max_cycles` 中止）使「同一条事务序列」成立。
- [ ] **V30-4（角色互斥 = 构造期私有所有权）**：Decision 明示互斥由封装边界结构性满足（自有 `device_`/`simulator_`、端口从自有 `device_.io()` 绑定、⛔ 不提供外部注入共享 DUT 的公开 API）；明示「外部注入 + 跨域运行期互斥检测」属跨仓独立议题、本期非目标。
- [ ] **V30-5（OFF/ON 与探针分类）**：Decision 明示 OFF 下 `cpphdl` 档不可用（既有口径，本文不新增）；探针**按类别分**（非壳公共头走 D27-4 两条独立探针含 `module_factory.hh`/`print` 排除；壳类头**显式豁免**该两项但**仍须**过 `-fsyntax-only` + 「无任何 CppHDL 路径」检查）；明示 CI OFF-only、Skipped 不计为通过、CppHDL 不入本仓 ⇒ 「本仓自证 ON」不成立。
- [ ] **V30-6（文档形态与闸）**：本文标题集合为 {`## Status`,`## Metadata`,`## Context（背景与问题）`,`## Decision`,`## 选项对比表`,`## 后果 / 代价`,`## Verification（可勾选验收判据，前瞻）`,`## Status Update`,`## 修订记录`}；全文行数 ≤ 250；场景矩阵**只**在 `docs/architecture/22-tlm-unit-traffic-generator-design.md`；`Status` 行状态词位于行尾且命中 `docs/adr/README.md` §7.2 封闭词表；`gen_adr_index.py --write` + `docs_adr_index_check.sh` + `docs_index_consistency_check.sh` + `docs_sync_check.sh --strict` + `agents_md_lint.py --all --strict` + `adr_pointer_resolution_check.py` + `docs_adr_revision_check.sh` 全绿；新增 diff 行不含未完成标记与临时调试残留；无新增 `.disabled` 文件。

---

## Status Update

- **2026-12-31 · v0.5 收口（起草中 → Proposed）**：第 2 批 oracle BLOCK（与 `ADR-X.29` 共用 finding 集合）→ v0.5 逐条闭合；critic 第 2 批第 1 轮 REJECT（1 BLOCKER 在 `ADR-X.29` D29-3/D29-5）→ 闭合 → 复审 **APPROVE**（0 BLOCKER / 0 SHOULD_FIX；2 NITS 已闭环）。决策已作出、待实施 / 待立项；关联 change 仍 `backlog: cpptlm-tlm-unit-traffic-generator`；审稿明细见 `.rddf/reviews/ADR-X.30.md`。

## 修订记录

- **2026-12-31 · 起草期修订（v0.4 → v0.5）**：D30-4 精确化（cycle 机理改正：`SimplePort::send` 同步入队不产生 `DELIVERY` 事件 + 接收方在下一个尚未执行的 `tick()` drain 按 `TickEvent.stable_id` 字典序 ⇒ 0/1 拍；`ADR-X.20` D5 R2 + `ADR-X.25` D25-3）；补激励序列单源两条硬约束（PRNG 只在许可消费时步进一次；比对窗口 = `num_requests` 全完成、窗口内不得触发 `max_cycles` 中止）+ 对端副作用观测落点（回读序列；首刀跨壳判据不含 SE）+ `response_status` 判据方向（本仓 `TLM_OK_RESPONSE = 0`）+ 载体差异（V26-12/V27-5 = 叶级夹具，本条 = 跨壳端到端对拍）；Metadata 删「审稿轮次」流水行。
