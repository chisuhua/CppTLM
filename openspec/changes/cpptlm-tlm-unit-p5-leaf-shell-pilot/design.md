# Design: cpptlm-tlm-unit-p5-leaf-shell-pilot

## 1. 目的、依据与边界

实现 P5 叶子壳化试点（D6 首切片）：`CacheTLM` 经生产壳 `TlmUnitPacketShell` 完成真实业务往返，并把「Bundle 不越壳」从文档规则升级为装配期硬错误。

- 设计真源：`docs/architecture/19-tlm-unit-leaf-shell-pilot-design.md`（v0.2.1，oracle 复审 APPROVE + critic arch APPROVE）。
- 需求真源：`.rddf/improvements/cpptlm-tlm-unit-p5-leaf-shell-pilot.md`（AC-1~AC-8 = V-P5-1~V-P5-8；metis P0×8 已纳入口径）。
- 既有边界：`ADR-X.18`（B-5 / D7 / D4 / `Packet::cmd` 保全）· `ADR-X.20` V-25（同一配对通道单在途）· `ADR-X.21` D3b · `ADR-X.22`（assembly surface；本变更追加 SU）· `ADR-X.23`。

**变更面（只这些）**：

| 类型 | 路径 |
|---|---|
| 实现 | `include/core/tlm_unit_packet_shell.hh`（仅私有 helper/注释，必要的最小改动）· `src/core/tlm_unit_packet_shell.cc`（请求/响应映射 + 校验 + `cmd` 还原）· `src/core/module_factory.cc`（Bundle 不越壳守卫两落点） |
| 配置 | `configs/tlm_unit_packet_shell.json`（删 `outputs` + 改 description，**不换叶**）· 新增 `configs/tlm_unit_leaf_shell_pilot.json` |
| 测试 | 新增 `test/test_tlm_unit_leaf_shell_pilot.cc`（`[tlm_unit][leaf-shell]`）· `test/test_tlm_unit_json_assembly.cc` 既有夹具补 `cmd`（`make_external_request` 与 M4-AC3 请求） |
| 契约/文档 | change 内 spec delta（P1 已落 `specs/tlm-unit-assembly-surface/spec.md`）· `include/core/AGENTS.md` 能力边界 · `ADR-X.22` 追加 `## Status Update` · `docs/architecture/19-...` 头 `关联 change`/状态行 · `docs/architecture/README.md` 19 行状态 |

**硬约束（Out of Scope，⛔ 不碰）**：

- `include/core/tlm_unit_codec.hh` **零 diff**（方案 A：helper 只在壳侧，不改通用 codec）。
- 不改 4 个冻结头（以 `ADR-X.22` `tlm-unit-frozen-surface` 清单为准）/ `include/abi/cpptlm_emulator.h` / 23 ABI / 4 个 `TlmUnitPacketPort` 等既有公开类型语义；不新增类型、不改 `payload_type_id()`。
- 不改 `CacheTLM` / `MemoryTLM` / `ChStreamModuleBase` 业务行为；不改 `ShellOutstanding`；不改 `include/core/tlm_unit_packet_guard.hh` API（不加 `dismiss()`）。
- 不加 `params`（`TlmUnitPacketShell` 保持零参数准入）；不改 `param_admission.hh`；试点配置不写 `CacheTLM` `params`。
- 不加生产测试钩子 / `CPPTLM_TESTING` 分支 / 静态开关；不补 `do_reset`；不修 C++ 直取 `getInternalInstance()` 绕过（O-7b）或异构 `type_id` 布局检查（O-7c）。
- 不删旧直连路径；不做 P6 / D3-β / NICTLM / 多入向 / 自发事务 / 新 extension；`is_hit`/`first`/`last` 显式不映射；`ErrorContextExt` 不在本试点。
- `configs/**` 只允许上述两处变更；不改 `configs/` 其它文件。

## 2. 壳侧 payload 映射（`TlmUnitPacketShell` · AC-1 / AC-2 / AC-5）

### 2.1 落点

映射 helper 全部放在 `src/core/tlm_unit_packet_shell.cc` 的匿名命名空间（仅壳侧使用，不进 `tlm_unit_codec.hh`）：

- `validate_shell_request_business(const Packet& pkt, const tlm_unit::TxnBlock& block, const std::string& unit_name)`：壳侧业务校验（`cmd` 白名单 → `1 ≤ len ≤ 8` → `len ≤ payload->get_data_length()`），失败抛 `TlmUnitBoundaryError(unit_name, ...)`。
- `fill_cache_req_bundle(const Packet& pkt, const tlm_unit::TxnBlock& block, bundles::CacheReqBundle& bundle)`：业务字段映射（身份字段由既有 `encode_shell_request` / `from_block` 写）。
- `fill_cache_resp_packet(Packet& rsp, const bundles::CacheRespBundle& bundle, uint16_t len, const std::string& unit_name)`：响应业务字段写回 + 身份覆写（`encode_external_response(rsp, block, cmd)` 在调用方完成，`cmd` 来自 `outstanding_.last_completed_cmd()`）。

**单一真源**：`Packet::cmd` 是读写唯一来源（⛔ 不读 `payload->cmd`）；`TransactionTracker` / `TxnBlock` 管身份；`Packet::type` 管方向。`L := TxnBlock.len`；`payload->get_data_length()` 仅容量（`PacketPool::acquire()` 默认 ≥256B，不得当业务长度）。

### 2.2 请求路径固定顺序（`TlmUnitPacketShell::tick()` 第①段）

1. `pkt = req_in_->drainRequest()`，若非空立 `tlm_unit::PacketReleaseGuard guard(pkt)`（异常安全；正常/异常路径都由 guard 释放入向原包）。
2. **结构守卫（只读、无副作用）**：
   ```
   pkt != nullptr
   && tlm_unit::is_transaction_type(pkt->type)
   && pkt->isRequest()
   && pkt->payload != nullptr
   && raw = get_txn_block(*pkt->payload):
        (raw.handle != kInvalidHandle || inboundMode() == ingress)
        && payload_type_registry::instance().contains_id(raw.type_id)
   ```
   - 任一不满足 ⇒ **不调壳侧业务校验**，直接进入既有 `decode_external_request(pkt, inboundMode(), unitName(), TransactionTracker::instance())`，由其按既有优先级抛出专属错误（空包→非事务类型→缺 payload→方向→strict 缺 TxnBlock→未注册 `payload_type`→`validate_block`）。
   - ⛔ 不在结构守卫前解引用 `pkt->payload`；⛔ 不用 `cmd`/`len`/`capacity` 抢报既有错误。
3. **单在途预检（前移到 decode 前）**：`if (outstanding_.request_awaiting()) throw TlmUnitBoundaryError(unitName(), "单 outstanding 违例：同一配对通道（REQ）上多笔在途（ADR-X.18 D5）");`（消息保留「单 outstanding」字样，接既有 `ShellOutstanding::begin` 文案）。第二笔在途被拒时尚未 `decode` ⇒ 无 `upsert` / 无 ingress 水位推进 / REQ 槽不动 / guard 释放包。
4. **壳侧业务校验（仅结构守卫成立时执行）**，顺序固定：
   - `Packet::cmd` 必须 ∈ {`CMD_READ`, `CMD_WRITE`}（白名单；`CMD_INVALID` 与任意非枚举值均拒绝）⇒ 失败消息含固定子串 `cmd` + `unitName()`；
   - `L := block.len` 满足 `1 ≤ L ≤ 8` ⇒ 失败消息含固定子串 `len` + `unitName()`；
   - `L ≤ pkt->payload->get_data_length()`（容量）⇒ 失败消息含固定子串 `capacity` + `unitName()`。
   - 失败直接抛 `TlmUnitBoundaryError`（**不调 decode**）⇒ 无 `upsert` / `next_issued_` 不推进（`TransactionTracker::next_issued()` 前后相等）/ REQ 槽不 arm / guard 释放包。
5. `const tlm_unit::TxnBlock block = tlm_unit::decode_external_request(pkt, inboundMode(), unitName(), TransactionTracker::instance());`（唯一 `upsert` 点；ingress 的 `allocate_handle()` 在此推进水位）。
6. `bundles::CacheReqBundle bundle{}; tlm_unit::encode_shell_request(block, bundle, unitName()); fill_cache_req_bundle(*pkt, block, bundle);`
7. `outstanding_.begin(block, pkt->cmd, unitName());`（3 参记 `cmd`；必须成功后才写 adapter）。
8. `req_out_ad_.write(bundle); const bool sent = req_out_ad_.send(req_out_port_.get(), PKT_REQ);`；若 `!sent` ⇒ `outstanding_.abort_request(); throw TlmUnitBoundaryError(unitName(), "壳内请求发送失败（leaf 未接线？）");`；成功 `++issued_requests_`。

> 第 3 步前移是对设计 §3.3 顺序的实现细化（使「在途拒绝零账本残留」可判）。若实现中发现与既有语义冲突（例如回声违例后槽保持占用导致的既有测试期望），停下按 `plan_drift` 交回，不悄悄改口径。

### 2.3 字段映射表

请求（Packet → `CacheReqBundle`）：

| 源 | 目标 | 规则 |
|---|---|---|
| `payload->get_address()` | `address` | 64-bit 原值 |
| `Packet::cmd` | `is_write` | `CMD_WRITE` → `true`，`CMD_READ` → `false` |
| `block.len` (`L`) | `size` | 试点口径 `size == len`（`≤8`，宽化安全） |
| `payload->get_data_ptr()` 前 `L` 字节 | `data` | 小端序；`L<8` 时高字节**零填**（先读 `L` 字节到 `uint64_t`，其余为 0） |
| `TxnBlock` 8 字段 | 8 身份字段 | 既有 `encode_shell_request`/`from_block`（`payload_len == block.len`） |

响应（`CacheRespBundle` → Packet）：

| 源 | 目标 | 规则 |
|---|---|---|
| `bundle.data` 低 `L` 字节 | 响应 payload data buffer | 先 `payload->set_data_length(L)` 再写 `L` 字节小端（`L=4` 只写低 4 字节、bundle 高 4 字节丢弃；`L=8` 全 8 字节）；`payload->get_data_length() == block.len == L` |
| `bundle.error_code` | `payload->set_response_status(...)` | `==0` → `TLM_OK_RESPONSE`；`!=0` → `TLM_GENERIC_ERROR_RESPONSE` |
| `bundle` 身份回声 | `block = outstanding_.complete_from_leaf(unitName(), bundle)` | 既有回声校验 + 强制覆写身份 |
| `block` + `PKT_RESP` + `cmd` | 响应 `Packet` | `complete_from_leaf` 返回后**立即**取 `outstanding_.last_completed_cmd()`，调 3 参 `encode_external_response(*rsp, block, cmd)`（⛔ 2 参丢 `cmd`） |

`is_hit` / `first` / `last` **不映射**（声明边界，不建 extension）；`ErrorContextExt` 不读不写。

### 2.4 响应路径与 RAII（第③段）

```
if (resp_in_ad_.valid()) {
    const bundles::CacheRespBundle& bundle = resp_in_ad_.data();  // 先取值/副本（consume 前）
    const uint16_t L = /* 当前在途请求的 len：取 outstanding_.peek_request() 的 len，
                          或 complete_from_leaf 返回 block.len（两者应一致） */;
    const tlm_unit::TxnBlock block = outstanding_.complete_from_leaf(unitName(), bundle);
    const tlm_unit::CmdType cmd = outstanding_.last_completed_cmd();
    resp_in_ad_.consume();

    Packet* rsp = PacketPool::get().acquire();
    tlm_unit::PacketReleaseGuard rsp_guard(rsp);
    fill_cache_resp_packet(*rsp, bundle, block.len, unitName());
    tlm_unit::encode_external_response(*rsp, block, cmd);
    rsp_guard.p = nullptr;          // send 恒消费（成功/失败/抛）⇒ 移交所有权
    rsp_out_->send(rsp);
}
```

- 响应包在 `acquire()` 后立即由局部 `PacketReleaseGuard` 托管；异常路径（映射/编码抛）自动释放。
- `rsp_out_->send(rsp)` 经 `TlmUnitPacketPortInitiator::send` **恒消费**（原包 release + 副本发往对端；失败/抛亦消费原包）⇒ 调用前必须 `rsp_guard.p = nullptr` 防双释放。
- 不改 `include/core/tlm_unit_packet_guard.hh` 的公共 API（无 `dismiss()`）。

`bytes` 写入 helper：小端 `uint64_t` ↔ `uint8_t buf[L]`；不依赖宿主机端序（显式移位）。

## 3. 装配期「Bundle 不越壳」守卫（`src/core/module_factory.cc` · AC-3 / AC-4）

### 3.1 声明期（承重落点）

- **位置**：`ModuleFactory::instantiateAll` 的本层 Step 4.5（`simulate_instantiate`）之后、Step 5/6 之前；在本层 `fail_hard` / `is_tlm_pkt_port` 已定义之后（`src/core/module_factory.cc` 当前约 `:653`–`:1008` 区段，具体锚文以源码为准）。每层 `instantiateAll` 各自执行（内层 factory 在 Step 4.5 递归时已各自跑过本段）。
- **对象**：遍历本层 `module_instances` 中 `dynamic_cast<TlmUnit*>(mod) != nullptr` 的实例（非 TlmUnit 容器不检查）。
- **内容**：对每个 TlmUnit 的 `getOutputConfigs()` 与 `getInputConfigs()` 每条 `ExposedPortConfig`：
  1. **角色无关解析**（不按 outputs→downstream / inputs→upstream 单向）：
     - `auto* mp = mod->getInternalOutputPort(cfg.internal_path);`
     - `auto* sp = mod->getInternalInputPort(cfg.internal_path);`
     - `SimplePort* port = mp ? static_cast<SimplePort*>(mp) : static_cast<SimplePort*>(sp);`
     - 上述两函数对 TlmUnit 自身 `internal_factory` 子实例解析；任一非空即命中（若两者皆空 ⇒ 解析为 `nullptr`）。
  2. **判定**：`port == nullptr` 或 `!is_tlm_pkt_port(port)`（非 `TlmUnitPacketPortInitiator` / `TlmUnitPacketPortTarget`）⇒ `fail_hard(...)`。**`connections` 为空也检查**（未引用声明同样拒）。
  3. 错误消息（AC-3 固定 needle）：`"TlmUnit '" + name + "' 的 outputs/inputs 不得暴露内部 ChStream 端口（Bundle 不越壳）: internal='" + cfg.internal_path + "' external='" + cfg.external_label + "'"`（含 `TlmUnit`、`ChStream`、内部路径、单元名）。方向词用实际 `outputs` / `inputs`。
  4. **正控不误伤**：`ExposeShellUnit` 的 `outputs`→`leaf2.pkt_in`（`TlmUnitPacketPortTarget`，经 `getInternalInputPort` 解析）⇒ `is_tlm_pkt_port == true` ⇒ 放行；`PktShellUnit`/`v22_14` 同理。
- 声明期失败后按既有 `fail_hard` 语义：stderr 输出 + `instantiateAll` 返回 `false`（可不立即 return，但保持与既有守卫一致的失败聚合；在后续连接处保持失败标志）。若提前 `return false`，须与现有 `fail_hard` 风格一致（现有代码多处 `fail_hard; return false;`）。实现可选在检查完后 `if (connection_failed) return false;`。

### 3.2 连接期 Step 7c 兜底（独立判据）

- **位置**：本层 Step 7c 连接处理循环内，在 `exposed_owner_is_tlm` 定义之后、通用 exposed ChStream 分流（硬错误 ⑤/后缀解析）之前，对 `src_kind` / `dst_kind` 任一 `kind == 1 && exposed_owner_is_tlm(...)` 的端点检查：
  - 解析该 exposed 内部端口（角色无关：`container->getInternalOutputPort(internal_path)` / `getInternalInputPort(internal_path)`，非空者）。
  - 若解析出端口且 `!is_tlm_pkt_port(port)` ⇒ `fail_hard("TlmUnit 暴露点不得越壳为 ChStream（Bundle 不越壳）: " + exposed_full + " -> " + internal_path)`（消息含 exposed 标签/全名与内部路径；**不得**含 `端口已被绑定` / `isBound` 语义；不引入 `addOutputConfig`/测试钩子/Step 7c pure predicate 导出）。
  - 保持既有：`exposed_owner_is_tlm` 只认 owner 是 TlmUnit 实例（**不判 container 类型**）；非 TlmUnit 容器 exposed ChStream 走原有通用分支，零变化。
- 说明：声明期已覆盖所有合法 JSON；Step 7c 是独立兜底（可在声明期之后注入暴露或在非 TlmUnit 外层容器打破声明期检查的场景下触发）。AC-4 的固定测试载体为：**非 TlmUnit 外层容器** `outputs` 指向子 `TlmUnit` 自身 `PortManager` 上 mirror 的 ChStream 端口 + 一条 `connections[]` 引用该 exposed 标签（对端顶层 ChStream 模块 + 数字索引）；声明期只扫 TlmUnit 条目 ⇒ 不短路，直到 Step 7c 才被判红。

### 3.3 与既有路径的兼容

- 既有 `is_tlm_pkt_port` 语义不变（Step 7c 分流 / 7d 平面守卫 / 环检测共用）；新增声明期守卫仅在 TlmUnit 条目内部 exposed 解析出现非 Packet 端口时拒绝。
- 既有 `ExposedProbe`（非 TlmUnit 非法 `internal:"x"`）错误文案/存在性不变（声明期只扫 TlmUnit；Step 7c 对非 TlmUnit 不触发新守卫）。
- `configs/tlm_unit_packet_shell.json` 的旧 `outputs: mem.req_out` 行必须删除（否则新声明期守卫拒绝该配置）。

## 4. 配置与测试夹具（AC-6 / AC-7）

### 4.1 配置

- `configs/tlm_unit_packet_shell.json`：删除 `outputs` 数组（`:15-17` 区段）；`description` 去掉「单层 re-exposed」，改为「生产壳 + ChStream leaf（Packet 外部平面）」；**保留 `MemoryTLM` 叶及 `capacity_gb` 不动**（AC-14 / M4-AC3 复用该夹具；不换叶以避免候选数/延迟假设变化）。
- 新增 `configs/tlm_unit_leaf_shell_pilot.json`：
  ```json
  {
    "version": "1.0",
    "description": "TlmUnitPacketShell 叶子壳化试点：生产壳 + 单 CacheTLM 叶（无 outputs；connections 空）",
    "modules": [
      { "name": "shell", "type": "TlmUnitPacketShell",
        "modules": [ { "name": "cache", "type": "CacheTLM" } ] }
    ],
    "connections": []
  }
  ```
  （无 `params`、无 `outputs`、无 `connections`、不写测试对端类型；须可被 `cpptlm_sim` 生产加载。）

### 4.2 测试文件与夹具

新建 `test/test_tlm_unit_leaf_shell_pilot.cc`（标签 `[tlm_unit][leaf-shell]`；`test/CMakeLists.txt` 的 `file(GLOB "test_*.cc")` 自动收录，无需改 CMake；若需要独立 ctest 条目再按既有写法追加）：

- **夹具**（均仅测试内注册；`ChStreamModuleBase` 派生；通过 `ModuleFactory::registerObject<Fixture>(...)` + `ChStreamAdapterFactory::get().registerAdapter<Fixture, CacheReqBundle, CacheRespBundle>(...)` 注册；端口标签 `req_in` / `resp_out`；尽量 RAII/幂等清理，不在生产 `--list-types` 出现）：
  - spy 叶：收到请求后记录 `address` / `size` / `is_write` / `data` / 身份字段，按请求回写响应（可配置响应 data），用于 AC-1 逐字段映射断言与逐字段变异判红。
  - 延迟响应叶：首拍消费请求但不立刻写响应，下一拍（或 `tick` 计数到 2）才写响应 ⇒ 用于 AC-5 跨拍在途场景（`data`/命中可配置）。
  - 报错叶：返回 `error_code = 1`（可通过参数/静态开关设定，但不用生产 `params` 污染；用夹具字段）⇒ 覆盖 `TLM_GENERIC_ERROR_RESPONSE` 分支。
  - Step 7c 载体夹具：一个 `TlmUnit` 派生夹具，在构造期把自己的 ChStream 端口（如 `ChStreamInitiatorPort`）经 `getPortManager().mirrorExistingDownstreamPort("req_out", port)` 暴露；另一个**非 TlmUnit 的 `SimModule` 外层容器**（类似 `ProbeChContainer`）以 `outputs` 暴露 `sub.req_out`，并由顶层 `connections[]` 引用该 exposed 标签（对端为顶层 ChStream 模块 + 数字索引，例如 `RouterTLM` 的端口索引，按 Step 7c 规则）。用于 AC-4 独立判红（声明期不扫非 TlmUnit 外层 ⇒ 直到 Step 7c 才拒）。
- 既有夹具更新（`test/test_tlm_unit_json_assembly.cc`）：
  - `make_external_request`（约 `:883-892`）设置 `pkt->cmd = tlm_unit::CMD_WRITE;`（该函数只服务 AC-14 请求）；
  - M4-AC3 手动构造请求（约 `:1769-1774`）设置 `req->cmd = tlm_unit::CMD_WRITE;`（或按用例语义 `CMD_READ`，但要合法且响应断言相应）。
  - 读该配置的用例：AC-14 装配+类型（约 `:895`）、AC-14 Packet 往返（约 `:963`）、M4-AC3（约 `:1743` 起）；内联候选数用例（`:920` / `:939`）不需改。
- 重要构造提示：
  - `cap=4, L=6`：`PacketPool::get().acquire()` 后 `pkt->payload->set_data_length(4)`（**禁用** `acquire_with_min_size(4)`，它夹到 ≥256B；**不要**用 `make_external_request` 的 `set_data_length(8)`）；`block.len = 6`（先过 `1≤L≤8` 再撞容量检查）。
  - 默认 256B 正控：`PacketPool::get().acquire()` 后**不**调 `set_data_length`（cap=256），`block.len = 8` 与 `block.len = 4` 都能通过。
  - 未注册 `payload_type` 负例放隔离进程（`test/isolated/tlm_unit_payload_type_probe.cc` 或新增隔离可执行 + `test/CMakeLists.txt` 隔离测试条目），避免主二进制 A-7 填满 0..255 的顺序依赖；断言既有专属消息（含 `payload_type` 相关既有文案），不得被 `cmd`/`len`/`capacity` 抢报。
  - 既有 `decode_external_request` 的 ingress 未注册 `payload_type` 分支先 `allocate_handle()` 再报错（`include/core/tlm_unit_codec.hh:139`）⇒ 其测试不纳入「`next_issued_` 不推进」断言（既有行为，本 change 不修）。
  - 池基线用 `PacketPool::get().current_usage()`，排空所有响应包后再断言回到测试开始前记录的基线（不硬编码 0）。
  - 所有测试用例确保 `submitExternalRequest` 返回 true 后 `shell.tick()` 循环/精确拍数；响应由 `peer_rsp_in.drainResponse()` 取走并显式 `PacketPool::get().release(rsp)`。
  - 逐字段变异自证：spy 叶的断言覆盖 `address`/`size`/`is_write`/`data` 各自的非零/有区别期望值（例如多地址写不同值 + 交叉读回 + `size` 用 `len=4` 区分于 8 + `is_write` 读/写各一笔）；测试注释列明「删 address / 删 size / is_write 恒 true / 删 data」各自会令哪条断言红。
  - E2E（AC-6）：读 `configs/tlm_unit_leaf_shell_pilot.json`，在内存中向 `cfg["modules"]` 追加一个已注册的 `TlmUnit` 对端（需 `pkt_out` + `pkt_in`；`PktPeerUnit` 只有 `pkt_in` ⇒ 用 `PktLeafUnit` 或新夹具），在 `connections` 加 `peer.pkt_out -> shell.req_in` / `shell.rsp_out -> peer.pkt_in`，再 `instantiateAll`；不能把测试夹具类型写进磁盘配置（Step 0.3 未注册类型预扫描会拒）。
  - 单在途（AC-5）：用延迟响应叶，在 REQ awaiting 时投第二笔 ⇒ 捕获 `TlmUnitBoundaryError` 且 `what()` 含「单 outstanding」；断言第一笔仍能收到响应（`peer_rsp_in.hasResponse()` 为 true）、第二笔包释放后池基线回归、`TransactionTracker::instance()` 的 `next_issued()` 在第二条被拒前后不变。同拍 `CacheTLM` 双向测试断言一次 `shell.tick()` 后响应已到（`ticks == 1` 显式 `REQUIRE`）。
  - 报错叶（AC-2 响应）：断言响应 `payload->get_response_status() == TLM_GENERIC_ERROR_RESPONSE`；正常 `CacheTLM` 断言 `TLM_OK_RESPONSE`。
  - 冻结/卫生（AC-7）：回归命令见 tasks；`git diff --exit-code` 校验冻结头清单 + `cpptlm_emulator.h` + `tlm_unit_codec.hh`；`cpptlm_sim --list-types` 基线取自改动前（或生产 `include/`/`src/` 无新增注册宏）；`configs/**` 只有两处变更。

## 5. 契约与文档同步（AC-8）

- spec delta（P1 已落 change 目录）：`openspec/changes/cpptlm-tlm-unit-p5-leaf-shell-pilot/specs/tlm-unit-assembly-surface/spec.md`，`## ADDED Requirements`，requirement 名固定 **`tlm-unit-leaf-shell`**，scenarios 覆盖 AC-1~AC-8 的可判语义（外部仅 Packet；payload 映射表 + `L := len` + `1≤L≤8` + 试点 `size == len`；`Packet::cmd` 白名单与还原；`type_id` 仅查注册不辨布局；Bundle 不越壳两落点与角色无关解析；fail-loud 纪要）。
- `include/core/AGENTS.md`：写明 `TlmUnitPacketShell` 能力边界「Cache 族 · 单入向 · 单出口 · 非通用壳」及 pilot 约束。
- `docs/architecture/19-tlm-unit-leaf-shell-pilot-design.md` 头部：`关联 change: cpptlm-tlm-unit-p5-leaf-shell-pilot` + 状态更新（Draft → 已立项/实施）；`docs/architecture/README.md` 19 行状态同步。⚠️ 正文不改。
- `docs/adr/ADR-X.22*.md`：**只追加** `## Status Update` 段（不修改既有决策正文），记录 TlmUnit exposed 收窄为仅 `TlmUnitPacketPort*`（含未引用声明）+ 两落点；`size == len` 试点口径；`type_id` 仅查注册不辨布局；引用本 change / 设计与审稿记录。
- 验收：`openspec validate cpptlm-tlm-unit-p5-leaf-shell-pilot --strict` valid；文档闸（`scripts/build/format.sh --check` / `scripts/test/docs_sync_check.sh --strict` / `agents_md_lint.py` 等既有守卫）通过。

## 6. 验证命令与零回归面

- 新增用例：`./build/bin/cpptlm_tests "[tlm_unit][leaf-shell]" -r compact`
- 既有夹具相关：`./build/bin/cpptlm_tests "[tlm_unit][json-assembly]" -r compact`（含 AC-14 / M4-AC3）
- 零回归：`./build/bin/cpptlm_tests "[tlm_unit]" -r compact` · `[pcie]` · `[cep]` · `[dgpu_soc_timing]` · `[simmodule]` · `[chstream]`/`[phase6]`（或等价既有直连回归）· `test_tlm_unit_packet_plane.cc` 对应标签；`./build/bin/cpptlm_sim --list-types`（含 `--json`）无新增类型（基线改动前取）。
- 冻结面：`git diff --exit-code` 对 4 冻结头（以 `ADR-X.22` `tlm-unit-frozen-surface` 清单为准）+ `include/abi/cpptlm_emulator.h` + `include/core/tlm_unit_codec.hh`；`configs/**` diff 仅 `configs/tlm_unit_packet_shell.json` + `configs/tlm_unit_leaf_shell_pilot.json`。
- 生产加载：`./build/bin/cpptlm_sim configs/tlm_unit_leaf_shell_pilot.json --cycles 1`（rc=0；参数名以 CLI 实际为准，若 `--cycles` 不同则用 `--help` 确认）。
- 文档：`bash scripts/test/docs_sync_check.sh --strict`、`python3 scripts/test/agents_md_lint.py`、`openspec validate cpptlm-tlm-unit-p5-leaf-shell-pilot --strict`。

## 7. 已知边界（不在本 change 修，已登记 O-7 / 审稿记录）

- `TlmUnitPacketShell` 无 `do_reset`（在途 `outstanding_` 不随层次 reset 清空）——O-7a。
- C++ 直取 `getInternalInstance()` 可绕过 JSON exposed 守卫——O-7b。
- 异构已注册 `type_id`（如 32B `PocWire` 以 `len=8` 送入）按 `len` 语义解码不检布局——O-7c。
- `CacheTLM` 恒 `error_code=0`、忽略 `size`（测试不得称由其覆盖 `size`/错误分支）。
- `.rddf/reviews/19-...:58` 的 `acquire_with_min_size(4)` 建议有误（会夹到 ≥256B）；本 change 以 `set_data_length(4)` 为准；设计 §3.3「decode 前分支无副作用」对 ingress 未注册 `payload_type` 的过度断言同此——planner 已在 improvement AC-2 覆盖，architect 后续可追加勘误（本 change 不改已审设计正文）。
