# design — cpptlm-tlm-unit-port-helper（hardening C2）

> **来源**：`.rddf/improvements/cpptlm-tlm-unit-port-helper.md`（母提案 `.rddf/improvements/cpptlm-tlm-unit-hardening.md` I4；D1~D8 已由 user 2026-12-21 按推荐裁决）· 拆分规格 `.rddf/roadmap/tlm-unit-hardening-change-split.md`。
> **契约真源**：`docs/architecture/20-tlm-unit-design-container-infrastructure.md` §3.1/§3.2（端口角色/模式/标签；「端口声明 API 可由框架提供便捷 helper（不改变上述语义）」）· `docs/adr/ADR-X.25-tlm-unit-general-infrastructure.md` D25-2。

## 1. 目标与范围

把「Packet 端口创建 + mirror 注册」的两句样板合并为 `TlmUnit` 成员 helper（返回 `std::unique_ptr`）：

- `declarePacketTargetPort(const std::string& label)` → `TlmUnitPacketPortTarget`（入向，mirror upstream）。
- `declarePacketInitiatorPort(const std::string& label)` → `TlmUnitPacketPortInitiator`（canonical 双向，1 参）。
- `declarePacketInitiatorPort(const std::string& label, cpptlm::PacketDirection dir)` → `TlmUnitPacketPortInitiator`（legacy 单向，2 参）。

迁移：`TlmUnitPacketShell`（`rsp_out_` 为 Response legacy ⇒ 用 2 参）· `examples/tlm_unit_modules/tlm_unit_typical_modules.hh`（8 模块全部 canonical ⇒ 用 1 参）· 两份 guide 骨架示例。成员类型仍 `std::unique_ptr<...>` 不变；旧构造保持可用；测试夹具不强制迁移。Out of Scope 见 proposal.md（不改端口构造语义、不改 `PortManager` mirror 语义、不自动 `registerLogicEdge`、不触及冻结面/23 ABI/`TxnBlock`/`--list-types` 65）。

## 2. 设计决策（I4 / D1~D8 落地口径）

| 项 | 落地口径 |
|---|---|
| 返回值与所有权 | 三个 helper 均返回 `std::unique_ptr<...>`；调用方成员类型不变（`.get()`/引用签名零改动） |
| 重载无二义 | 1 参 = canonical；2 参 = 显式 `PacketDirection` legacy；不设 `(label, CanonicalTag{})` 默认参数重载（`PacketDirection` 枚举 class 的 `{}` 会与 `CanonicalTag` 二义） |
| 端口名与 unit_name | port name = `getName() + "." + label`；`unit_name` 参数 = `unitName()`（对齐 `TlmUnitBoundaryError` 的「装配路径」参数契约；构造期 parent 未挂载时与 `getName()` 等值） |
| 空标签 | helper 显式抛 `TlmUnitBoundaryError(unitName(), "Packet 端口标签不得为空")`（`mirrorExisting*Port` 对空标签静默跳过，helper 必须拒） |
| 重复/含点标签 | 不做二次校验：交给 `PortManager::mirrorExisting{Upstream,Downstream}Port` 按原文案抛 `std::runtime_error`（`duplicate mirror upstream/downstream port label: <label>` / `port label must not contain '.': <label>`） |
| 异常安全 | 先 `std::make_unique` 到局部 `unique_ptr` → 调 `mirrorExisting*Port`；mirror 在写入 map 前完成校验 ⇒ 抛错时 map 未写入、局部 `unique_ptr` 析构释放端口（无残留）；成功后返回由调用方接管 |
| 调用时机 | 仅构造期调用（`on_assembled()` 内调用在装配失败重跑时会撞重复标签）；文档注释标注，不做运行期强制 |
| 不自动登记逻辑边 | 逻辑边仍由模块显式 `registerLogicEdge`；`add*Port` 禁令不受影响（命名 `declare*`） |
| 迁移对照 | `Target` → 1 参 target；`Initiator(..., CanonicalTag{})` → 1 参 initiator；`Initiator(..., PacketDirection::Request/Response)` → 2 参 initiator（壳 `rsp_out_` = Response；不得静默 legacy→canonical） |
| 契约/文档同步 | change delta（`tlm-unit-assembly-surface` ADDED `tlm-unit-port-helper`：PORT-HELPER-01/02/03）；两份 guide（最小骨架 + 模式表/共同写法）同步为 helper 写法 |

## 3. 接口与实现细节

### 3.1 `TlmUnit` helper（`include/core/tlm_unit.hh`）

`tlm_unit.hh` 已 include `core/tlm_unit_packet_port.hh`（无循环依赖）。在 `TlmUnit` 公共段（`do_reset` 之前或附近）新增：

```cpp
    // ── ADR-X.25 D25-2：Packet 端口声明 helper（一行创建 + mirror；返回 unique_ptr）──
    // 仅构造期调用（on_assembled() 内调用在装配失败重跑会撞重复标签）。
    // 不自动 registerLogicEdge；标签校验/重复与含点硬错误沿用 PortManager 原文案。
    std::unique_ptr<cpptlm::TlmUnitPacketPortTarget>
    declarePacketTargetPort(const std::string& label) {
        if (label.empty()) {
            throw TlmUnitBoundaryError(unitName(), "Packet 端口标签不得为空");
        }
        auto port = std::make_unique<cpptlm::TlmUnitPacketPortTarget>(
            getName() + "." + label, getEventQueue(), this, unitName());
        getPortManager().mirrorExistingUpstreamPort(label, port.get());
        return port;
    }

    std::unique_ptr<cpptlm::TlmUnitPacketPortInitiator>
    declarePacketInitiatorPort(const std::string& label) {
        if (label.empty()) {
            throw TlmUnitBoundaryError(unitName(), "Packet 端口标签不得为空");
        }
        auto port = std::make_unique<cpptlm::TlmUnitPacketPortInitiator>(
            getName() + "." + label, getEventQueue(), this, unitName(),
            cpptlm::TlmUnitPacketPortInitiator::CanonicalTag{});
        getPortManager().mirrorExistingDownstreamPort(label, port.get());
        return port;
    }

    std::unique_ptr<cpptlm::TlmUnitPacketPortInitiator>
    declarePacketInitiatorPort(const std::string& label, cpptlm::PacketDirection dir) {
        if (label.empty()) {
            throw TlmUnitBoundaryError(unitName(), "Packet 端口标签不得为空");
        }
        auto port = std::make_unique<cpptlm::TlmUnitPacketPortInitiator>(
            getName() + "." + label, getEventQueue(), this, unitName(), dir);
        getPortManager().mirrorExistingDownstreamPort(label, port.get());
        return port;
    }
```

- `TlmUnitBoundaryError` 经 `tlm_unit_packet_port.hh` → `tlm_unit_error.hh` 可见；`getEventQueue()` 在 `SimObject`。
- mirror 抛错路径：`mirrorExisting*Port` 先做 `.` 与重复校验、再写 map ⇒ 抛错时 map 未变；局部 `unique_ptr` 析构 ⇒ 端口释放（析构 `clearPending()` 空队列无副作用）。

### 3.2 迁移清单

| 文件 | 现状 | 迁移后 |
|---|---|---|
| `src/core/tlm_unit_packet_shell.cc:86-90` | `req_in_` = `make_unique<Target>(n + ".req_in", eq, this, n)` + `mirrorExistingUpstreamPort("req_in", ...)`；`rsp_out_` = `make_unique<Initiator>(..., PacketDirection::Response)` + mirror | `req_in_ = declarePacketTargetPort("req_in");`；`rsp_out_ = declarePacketInitiatorPort("rsp_out", cpptlm::PacketDirection::Response);` |
| `examples/tlm_unit_modules/tlm_unit_typical_modules.hh` | `SinglePortForwardUnit`（2 端口）、`MemoryUnit`（1）、`SplitterUnit`（1+2）、`MergerUnit`（2+1）、`CrossbarUnit`（2+2，`auto& pm`）、`SpontaneousCounterUnit`（1）、`WriteThenReadUnit`（1）：`make_unique` + `mirrorExisting*` | 逐端口改用 helper（全部 canonical ⇒ 1 参 initiator；Target 1 参）；删除 `auto& pm`；`registerLogicEdge` 原样保留；成员类型与函数签名不变 |
| `docs/guide/TLM_UNIT_DEVELOPER_GUIDE.md` | §0 最小骨架用 `make_unique` + mirror；§1.1/§1.2 只描述构造方式 | 骨架改用 `in_ = declarePacketTargetPort("pkt_in");` / `out_ = declarePacketInitiatorPort("pkt_out");`；§1.1 补 helper 一句；§1.2 模式表补 helper 构造方式（1 参 canonical / 2 参 legacy） |
| `docs/guide/TLM_UNIT_EXAMPLES.md` | §2 共同写法第 1~2 条为 `make_unique` + mirror 两句 | 第 1 条改为 helper（canonical 1 参），第 2 条删除或改为「mirror 已由 helper 完成；`registerLogicEdge` 仍需显式」 |

### 3.3 新单测（`test/test_tlm_unit_port_helper.cc`，标签 `[tlm_unit][port-helper][x25-port-helper]`）

- 测试夹具：`HelperProbeUnit`（使用三重载：`pkt_in` target / `pkt_out` 1 参 / `rsp_out` 2 参 Response）、`NumericDeclUnit`（声明纯数字标签 `42` / `7`，用于验证 declare 期不抛、JSON 期硬错误）。
- **PORT-HELPER-01**：三重载返回非空 `unique_ptr`；`getPortManager().getUpstreamPort("pkt_in") == inPort()`、`getDownstreamPort("pkt_out")/("rsp_out")` 对应；`mode()/direction()` 断言（canonical：`Canonical` + `nullopt`；legacy：`Legacy` + `Response`）；`logicEdges().empty()`（不自动登记）；JSON `connections[]` 分别连接 `pkt_out`（canonical）与 `rsp_out`（legacy）成功（模块注册 `HelperProbeUnit`）。
- **PORT-HELPER-02**：
  - 空标签：对 target / 1 参 initiator / 2 参 initiator 均 `REQUIRE_THROWS_AS(..., TlmUnitBoundaryError)`；map 无对应空标签条目。
  - 重复标签：先声明成功，再同标签 ⇒ `std::runtime_error` 且 `what()` 含原文案（upstream / downstream 各自）；原端口指针仍在 map 中（未被替换），随后换新标签仍可声明成功。
  - 含点标签：`std::runtime_error` 且 `what()` 含 `port label must not contain '.': <label>`；`getUpstreamPort/getDownstreamPort("bad.label") == nullptr`；其它标签不受影响。
  - 纯数字：`REQUIRE_NOTHROW(NumericDeclUnit("num", &eq))`；JSON `connections[]` 引用 `num.42` ⇒ 装配失败且 stderr 含「纯数字」。
- **PORT-HELPER-03**：构造 `TlmUnitPacketShell` 断言 `req_in` 镜像到 upstream、`rsp_out` 为 Legacy + Response；构造 8 个参考模块（`PassThrough`/`Transform`/`Memory`/`Splitter`/`Merger`/`Crossbar`/`SpontaneousCounter`/`WriteThenRead`）断言各端口在 map 且 Initiator 为 Canonical（标签不变：`pkt_in`、`pkt_out`、`pkt_out[0/1]`、`pkt_in[0/1]`）。
- guide 迁移与旧构造兼容：由 verifier 以 `grep`（guide 无 `make_unique` 骨架残留）+ 全量 `[tlm_unit]`（未迁移夹具编译/回归）取证。

### 3.4 不变量

- 不改 `TlmUnitPacketPortInitiator/Target` 构造函数（含 `= delete` 4 参、`CanonicalTag`、`MissingDirectionTag`、`BothModesTag`）。
- 不改 `PortManager::mirrorExisting*Port` 语义/文案；不新增生产注册类型（`--list-types` 65）；冻结面零 diff；`TxnBlock` 8 字段与 `tlm_unit_codec.hh` 身份语义不变。
