# D4 实例级端口数（V16-7）设计交办（2026-12-17 · architect）

> 性质：architect 设计交办（供 planner 草案 improvement/change 的输入；非 ADR）
> 依据：`docs/architecture/16-tlm-unit-subtopology-system-design.md` §3.4（D4 实例级端口数 / V16-7）
> 前置：D1 蓝图契约闸 + D3-α 容器蓝图化已归档；doc16 V16 未勾仅剩 V16-6（D5）· V16-7（D4）
> 范围：仅 `params.port_count` 的实例级端口收缩（类型级 MAX_N 内）；❌ 不涉及 TlmUnit 外部 Packet 端口 / D5 蓝图注册表 / D3-β / P5/P6

## 一、目标与现行缺口

- **契约目标**（doc16 §3.4）：类型注册时给 MAX_N；实例 `params.port_count = K ≤ MAX_N` 时只创建并绑定**前 K 组**端口；`K<1` 或 `K>MAX_N` ⇒ 装配期硬错误；未给 ⇒ 与现状等价。
- **现行缺口**：
  - `ChStreamAdapterFactory` 只有类型级 `port_count_[type] = N`（`include/framework/chstream_adapter_factory.hh`），无实例级 ACTIVE；
  - `MultiPortStreamAdapter<..., N>` / `BidirectionalPortAdapter<..., N>` 的 `tick()` / `bind_ports_array()` / `process_request_input()` 均按编译期 `N` 循环；
  - `src/core/module_factory.cc` Step 7 用 `factory.getPortCount(type)` 直接创建 `n_ports` 个端口（`:1378-1450`）；
  - `CrossbarTLM` / `ArbiterTLM` 的 `on_config_loaded()` 显式 `reject_unsupported_param("port_count", ...)`；`CrossbarTLM`/`CoherentXBarTLM`/`ArbiterTLM`/`RouterTLM` 的 tick/驱动循环均按 `NUM_PORTS`/`N_PORTS` 写死；
  - 闭环：`ChStreamModuleBase` 无 `active_port_count()` 概念。

## 二、设计决定（基座 API 与语义）

### 2.1 基类与适配器 API（additive，不改既有 `num_ports()` 语义）

- **`ChStreamModuleBase`**：
  - 新增 `virtual unsigned active_port_count() const { return num_ports(); }`。
  - 新增 `void set_active_port_count(unsigned k)`（基类保存 `active_port_count_`，默认 0 表示未设置；`active_port_count()` 在未设置时返回 `num_ports()`）。`k` 的合法性由 `ModuleFactory` 统一校验，不在各模块自行 clamp/silent ignore。
  - **保持 `num_ports()` = 类型级 MAX_N（现有语义不变）**；叶子驱动循环 SHALL 改用 `active_port_count()`（未配置时与 `num_ports()` 等价 ⇒ 零回归）。
- **`StreamAdapterBase`**：新增 `virtual void set_active_port_count(unsigned k)`（默认 no-op）与 `virtual unsigned active_port_count() const`（默认 0/或由子类 override）。
- **`MultiPortStreamAdapter<..., N>` / `BidirectionalPortAdapter<..., N>`**：
  - 构造后 `active_port_count_ = N`；`set_active_port_count(k)` 仅接受 `1 <= k <= N`（`k>N` 由上层先挡；adapter 自身防御性 fail-loud/assert）。
  - `tick()` / `process_request_input()` / 绑定/credit 循环只遍历 `[0, active_port_count_)`；`bind_ports_array` / `bind_port_pair` 对 `port_idx >= active_port_count_` 忽略并打装配期 WARN（不建活跃端口）；
  - `process_request_input(pkt, port_idx >= active_port_count_)` 或对未激活端口的运行期投递 ⇒ **fail-loud**（抛 `std::runtime_error`，消息含模块/端口索引/active/MAX；⛔ 不得静默丢包）——守住 doc16「运行期在未绑定端口上到达流量 = 缺陷 SHALL fail-loud」。
- **不使用 DualPortStreamAdapter**（doc16 明文不适用）：`DualPort`（以及未审计的类型）不获得实例级收缩。

### 2.2 端口命名与连接语义

- **后缀按类型级 MAX_N > 1 决定**（不是按 active K）：多端口类型即使 `K=1` 仍使用 `req_out[0]` / `resp_in[0]` / `req_in[0]` / `resp_out[0]` 命名（稳定标签；与现有 `name.idx`/Step 7b 引用口径一致）。单端口类型维持无后缀。
- 只创建/镜像前 K 组端口；引用 `idx >= K` 的连接 ⇒ 在端口解析阶段 fail-loud（按既有「端点找不到」硬错误路径，错误信息尽可能带 active/MAX 提示），⛔ 不得静默创建/绑定第 K+1 组。
- 未给 `params.port_count` ⇒ K = MAX_N，创建全部 N 组（与现状逐行为等价）。

### 2.3 配置入口与校验（`params.port_count`）

- **解析点**：`ModuleFactory` Step 7 在 `ChStreamAdapterFactory::knows(type)` 后、创建端口前，从模块 JSON entry 的 `params` 读取 `port_count`（仅当该键存在）。
- **校验（失败一律 `fail_hard`，消息含实例名/type/键/边界）**：
  1. 值必须为非负整数吗？—— **必须为整数且 `1 <= K <= MAX_N`**（`K=0`/负数/非整数/浮点/字符串 ⇒ 硬错误）；
  2. `K > MAX_N` ⇒ 硬错误（含 `MAX_N`）；
  3. 类型必须属于**支持实例级收缩的族**（`MultiPortStreamAdapter` 或 `BidirectionalPortAdapter` 注册）；`DualPortStreamAdapter` / 单端口 / 未审计类型写了 `port_count` ⇒ 硬错误（⛔ 静默忽略 ⇒ ADR-X.17 D-2）；
  4. `K < MAX_N` ⇒ 装配期 WARN（声明内子集可见性，不失败）；`K == MAX_N` 正常无告警。
- **参数准入/声明**：
  - 支持类型中目前 `CrossbarTLM`（继承到 `CoherentXBarTLM`）与 `ArbiterTLM` 在 `on_config_loaded()` 里显式 `reject_unsupported_param("port_count", ...)`；D4 需对**已支持类型**去掉该拒绝并声明 `port_count` 为已消费键（`param_ctx` / 自读）。
  - 不支持类型继续拒绝（保留现有 `reject_unsupported_param` 或由 Step 7 统一报错，二者不得互相打架；**单一错误来源**原则：能进 Step 7 的统一由 Step 7 校验/报错，模块自身不得再静默忽略）。

### 2.4 首期支持类型（审计范围，避免一次性改所有内核循环）

首期仅纳入**已审计同构 multi-port + 双向端口**且 tick/驱动循环可控的 5 个注册类型：
- `CrossbarTLM`（MAX 4）· `CoherentXBarTLM`（MAX 4）· `ArbiterTLM2`（MAX 2）· `ArbiterTLM4`（MAX 4）· `RouterTLM`（MAX 5）

落地要求：上述类型（及其 `num_ports()`/tick/路由/credit/请求处理循环）改用 `active_port_count()` 控制活跃端口；未激活端口槽位保持惰性。
**其余多端口类型**（`PcieEndpointTLM` / `PcieMemoryDevice` / `PcieLinkPhyMuxTLM` / `SdmaEngineTLM` 等）本期**不开启** `port_count`（配置写了 ⇒ 硬错误「该类型尚未支持实例级 port_count」），待各自审计后由 follow-up 接入；不改变其缺省行为（无 `port_count` 时完全现状）。
- 说明：这是范围收窄不是契约收窄 —— doc16 §3.4 的机制/判据不变；V16-7 以首期 5 类型的机制 + 越界/缺省用例取证；未接入类型显式 fail-loud 防止静默假承诺。

### 2.5 契约闸/测试建议

- **装配负例**：`port_count=0` / 负数 / 非整数 / `> MAX_N`（如 CrossbarTLM 4 → 5、RouterTLM 5 → 6）⇒ 装配失败，消息含实例名 + `port_count` + MAX。
- **收缩正例**：`CrossbarTLM` MAX4 + `port_count=2` ⇒ 仅 `req_out[0..1]`/`resp_in[0..1]`/`req_in[0..1]`/`resp_out[0..1]` 被创建/镜像；引用索引 `2` ⇒ 硬错误；`RouterTLM` MAX5 + `port_count=3` 同理；`port_count=1` 仍用 `[0]` 命名。
- **默认等价位**：无 `port_count` 时所有既有配置/测试全绿（`[chstream]`/`[crossbar]`/`[router]`/`[cep]` 现有回归）。
- **绑定/运行期守卫**：adapter 对 `port_idx >= active` 的 `process_request_input` ⇒ fail-loud；装配期 WARN 对 `K<MAX` 可观测（stderr）。
- **类型边界**：`DualPort`（如 `NICTLM`）或未接入多端口类型写 `port_count` ⇒ 硬错误；单端口类型写 ⇒ 硬错误（不静默）。
- 新增标签建议 `[port_count]` 或 `[instance_port_count]` 并注册 ctest；不改 `[tlm_unit]` 等现有标签计数。

## 三、过渡态边界复核（doc16 §5 五条）

1. 平面边界：只作用壳内 ChStream 叶子端口组；`TlmUnit` 外部 Packet 端口不受影响（doc16 §3.4 明文）。
2. 类型绊线边界：不改容器继承，不引入 `TlmUnit` 继承/L1 裸 ChStream 端口/多层 exposed。
3. 能力宣称：D4 完成 ≠ P6；V16-6 仍由 D5 负责。
4. 语义排除：不引入多入向/自发事务或 D3-β。
5. 回滚：additive（新 API + 新键处理 + 首期类型循环改造）；无 `port_count` 时行为与现状等价；单 change 可 revert。

## 四、验收建议（供 planner 草案）

- **AC-1（API/机制）**：`active_port_count()` 基类 API + adapter active 计数 + `ModuleFactory` Step 7 读取/校验/只建前 K 组；首期 5 类型 tick 循环尊重 `active_port_count()`。
- **AC-2（边界与 fail-loud）**：越界/非整数/不支持类型/双端口写 `port_count` ⇒ 装配硬错误；引用未激活索引 ⇒ 硬错误；adapter 运行期越界投递 ⇒ fail-loud；K<MAX 装配期 WARN 可观测。
- **AC-3（行为与命名）**：无 `port_count` 等同现状；K=1 保留多端口 `[0]` 命名；K<MAX 仅创建前 K 组；既有 `[chstream]`/`[crossbar]`/`[router]`/`[cep]` 等回归全绿。
- **AC-4（契约与同步）**：spec delta（在 `tlm-unit-assembly-surface` ADDED `tlm-unit-instance-port-count` 或等价 requirement，场景 = 收缩/越界/默认/不支持类型）+ 实施后交接 architect 回填 doc16 V16-7；docs/agents 闸通过；验收报告落 `.rddf/reviews/...-verify.md`。

## 五、开放问题（默认按上述决定，实施前若发现反例回报 architect）

1. `active_port_count()` 放在 `ChStreamModuleBase` 基类 vs 各模块自管：采用基类 API（统一观测/校验入口）。
2. 首期支持类型是否包含 Pcie 家族：**暂不包含**（审计面大、单独 follow-up）；不阻断 V16-7 机制取证。
3. `params.port_count` 的未知键/准入：支持类型需消费声明（移除现有 `reject_unsupported_param`）；不支持类型保留显式拒绝；单一错误来源优先 Step 7。
4. `port_count` 与 `port_count` 同名的既有 `port_types.hh` 字段无关（那是端口规格结构，不是模块 params）；不得混用语义。
