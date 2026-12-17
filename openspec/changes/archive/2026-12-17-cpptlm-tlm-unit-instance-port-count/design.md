# Design: cpptlm-tlm-unit-instance-port-count

## 1. 决策来源

- `docs/architecture/16-tlm-unit-subtopology-system-design.md` §3.4（D4 实例级端口数 / V16-7）。
- `.rddf/reviews/d4-instance-port-count-design-2026-12-17.md`（architect 设计交办）。
- `ADR-X.17` D-1/D-2（参数读取即声明 / 显式拒绝无消费面键）。
- 前置：D1 蓝图契约闸 + D3-α 容器蓝图化已归档。

## 2. 基类 / 适配器 API（additive）

- `ChStreamModuleBase`：
  - `virtual unsigned active_port_count() const`：`active_port_count_ == 0 ? num_ports() : active_port_count_`；
  - `void set_active_port_count(unsigned k)`；`num_ports()` 仍为类型级 MAX_N。
- `StreamAdapterBase`：`virtual void set_active_port_count(unsigned)`（默认 no-op）/ `virtual unsigned active_port_count() const`（默认 0）。
- `MultiPortStreamAdapter<...,N>` / `BidirectionalPortAdapter<...,N>`：
  - `active_port_count_` 默认 `N`；`set_active_port_count(k)` 校验 `1 <= k <= N`（否则抛 `std::runtime_error`）；
  - `tick()` / `bind_ports_array()` / `send_credit_impl()` 循环只覆盖 active 端口；
  - `bind_port_pair()` 对 `port_idx >= active` 打 stderr WARN 并忽略（装配期兜底告警）；
  - `process_request_input(pkt, port_idx)` 的越界语义：未启用收缩（`active == N`）时保留既有 `port_idx >= N ⇒ no-op`；一旦收缩（`active < N`）时任何 `port_idx >= active` 抛 `std::runtime_error`；
  - `process_request_input(pkt, port_idx >= active)` 抛 `std::runtime_error`（运行期未激活端口 fail-loud）。

## 3. ModuleFactory Step 7

- 读取 `ch_mod->get_config()` 的 `port_count`（仅当键存在）：
  - 不支持类型（`!ChStreamAdapterFactory::supportsInstancePortCount(type)`）：在 Step 2 `set_config` 前拦截并打印硬错误（避免已准入模块的 unknown-key 检查先吞掉诊断）；`supportsInstancePortCount` 首期白名单 = `CrossbarTLM` / `CoherentXBarTLM` / `ArbiterTLM2` / `ArbiterTLM4` / `RouterTLM`。
  - 支持类型：`port_count` 须为整数且 `1 <= K <= MAX_N`；越界/非整数 ⇒ `fail_hard`（消息含实例名/type/边界）。
  - `K < MAX_N` ⇒ stderr 装配期 WARN；缺省 ⇒ `K = MAX_N`。
- 只创建/镜像前 K 组端口；端口命名后缀按 **类型级 `MAX_N > 1`** 决定（K=1 仍 `[0]`）；`ch_mod->set_active_port_count(K)` + `adapter->set_active_port_count(K)` 在绑定之前。
- 配置了 `port_count` 的模块，连接引用未激活索引 ⇒ Step 7b 硬错误（`fail_hard` 消息含 `src_full -> dst_full`、模块名、激活端口数与越界索引）；未配置 `port_count` 的模块维持既有端口解析语义（避免既有合法配置回归）。

## 4. 首期支持类型循环

- `CrossbarTLM` / `CoherentXBarTLM`：`tick()` 输入/响应与 fallback adapter 循环改为 `active_port_count()`；移除 `CrossbarTLM::on_config_loaded` 对 `port_count` 的拒绝（保留 `ports` 拒绝）。
- `ArbiterTLM<N>`：`tick()` 输入/适配器循环与 `last_served_` 取模改为 `active_port_count()`；保留 `n_ports`/`ports` 拒绝。
- `RouterTLM`：六阶段流水线中端口循环（buffer write / route / VC alloc / switch alloc / switch traversal / credit safety）改为 `active_port_count()`；`on_config_loaded()` 用 `ignore_param("port_count")` 仅登记消费（类型/范围校验仍在 Step 7 统一给出含边界诊断，避免先于统一校验抛错）。

## 5. 测试与契约

- 新增 `test/test_instance_port_count.cc`（标签 `[port_count]`）+ ctest `instance_port_count`：
  - 收缩正例（Crossbar K=2 / K=1 命名 `[0]` / 缺省=4）、首期类型（Router K=3 / ArbiterTLM2 K=1 / CoherentXBar K=2）；
  - 非法值（0/负/非整数/超 MAX_N）fail-loud 含实例/type；
  - 不支持类型（单端口 CacheTLM / DualPort NICTLM）fail-loud；
  - 连接引用未激活索引 fail-loud；
  - 运行期 adapter 未激活端口投递 fail-loud（Multi/Bidi）+ `set_active_port_count` 越界抛。
- main spec delta：`tlm-unit-assembly-surface` ADDED `tlm-unit-instance-port-count`（BLUEPRINT/端口收缩场景）。
- 零回归：既有 `[chstream]` / `[crossbar]` / `[router]` / `[cep]` / `[tlm_unit]` 套件；默认无 `port_count` 逐行为等价。
