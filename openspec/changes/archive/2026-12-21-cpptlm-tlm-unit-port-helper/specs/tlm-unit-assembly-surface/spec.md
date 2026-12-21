## ADDED Requirements

### Requirement: tlm-unit-port-helper

`TlmUnit` SHALL 提供 Packet 端口声明 helper（返回 `std::unique_ptr`，一行完成创建 + mirror）：`declarePacketTargetPort(label)`、`declarePacketInitiatorPort(label)`（canonical 双向）与 `declarePacketInitiatorPort(label, cpptlm::PacketDirection)`（legacy 单向）。标签校验/模式语义 SHALL 与既有构造一致；空标签 SHALL 在调用期抛错；mirror 抛错后 SHALL 无 map 残留。

#### Scenario: PORT-HELPER-01 —— 三重载创建与模式无二义

- **WHEN** 模块在构造期调用 `in_ = declarePacketTargetPort("pkt_in")`、`out_ = declarePacketInitiatorPort("pkt_out")`（1 参 canonical）、`rsp_ = declarePacketInitiatorPort("rsp_out", cpptlm::PacketDirection::Response)`（2 参 legacy）
- **THEN** 返回的 `std::unique_ptr` 指向对应端口类且端口已被 mirror 到 `PortManager`（`pkt_in` 入向 map / `pkt_out`、`rsp_out` 出向 map）；1 参创建端口 SHALL 为 `PortDeclMode::Canonical` 且 `direction()==std::nullopt`，2 参创建端口 SHALL 为 `PortDeclMode::Legacy` 且 `direction()==传入方向`；端口 name SHALL 为 `getName() + "." + label`；helper 创建的端口 SHALL 可被 JSON `connections[]` 连接（canonical 与 legacy 两模式分别入图）；helper SHALL NOT 自动 `registerLogicEdge`

#### Scenario: PORT-HELPER-02 —— 标签校验、异常安全与错误时机

- **WHEN** `declarePacket{Target,Initiator}Port` 以空标签、重复标签或含 `.` 标签被调用；或声明纯数字标签后经 JSON `connections[]` 引用；或 mirror 抛错后检查 `PortManager` map
- **THEN** 空标签 SHALL 在 `declare*` 调用期抛 `TlmUnitBoundaryError`；重复标签 SHALL 在 `declare*` 调用期按 `PortManager` 原文案（`duplicate mirror downstream port label: <label>` / `duplicate mirror upstream port label: <label>`）抛 `std::runtime_error`；含 `.` 标签 SHALL 按原文案（`port label must not contain '.': <label>`）抛 `std::runtime_error`；抛错后 `PortManager` map SHALL 无残留（失败标签查不到、既有标签仍指向原端口、失败调用创建的端口对象已被释放）；纯数字标签 SHALL 在 `declare*` 调用期不抛、错误保持在 JSON 连接解析期（`纯数字` 硬错误）

#### Scenario: PORT-HELPER-03 —— 壳/示例/guide 迁移与旧构造兼容

- **WHEN** 迁移 `TlmUnitPacketShell`（`req_in`/`rsp_out`）、8 个参考模块（canonical 用 1 参）与两份 guide 骨架示例后，编译运行 `[tlm_unit]` 及既有夹具（`MissingDirectionTag`/`BothModesTag`/`poc::`/未迁移构造）
- **THEN** 壳 `rsp_out_` SHALL 保持 Response legacy 模式（2 参）、`req_in_` 为 Target 镜像，参考模块端口 SHALL 全部为 canonical（1 参）且标签/逻辑边登记不变；旧 4/5 参构造 SHALL 保持可用且负例夹具零改动编译通过；`--list-types --json` count SHALL 保持 65 且 `config_type_registration_check.sh` 通过；冻结面零 diff、`TxnBlock` 8 字段与 `tlm_unit_codec.hh` 身份语义不变
