# Session Handoff: TlmUnit core-consolidation — M1+M2+M3 实现

> **本文件即下一轮会话的开场提示词**（可直接粘贴给 build agent）。
> 生成：2026-12-05 ｜ 上一会话总结见本文 §1。

## 0 · 贴给下个会话的开场白（可直接复制）

```
以 builder 角色继续 CppTLM 的 TlmUnit 重构。读 .rddf/handoffs/2026-12-05-tlm-unit-core-consolidation-M1-M3.md。
本批任务 = change `cpptlm-tlm-unit-core-consolidation` 的 M1+M2+M3（必须同一批、同一 commit），按 design.md §6 的端口映射表实施；
每步编译 + `[tlm_unit][poc]` 保绿。开工前先 `git status` 确认基线（应领先 origin 0）。
```

## 1 · 上一会话交付（已完成并 push，main 与 origin 同步）

| 提交 | 内容 |
|---|---|
| `1095710a` | PoC 实现入库（A1 双释放修复 + `include/poc/` + `src/poc/` + 22 `poc_sNN` 用例 + 6 对账用例 + codec D2/D3/D3b + 文档同步）|
| `be5051db` | 归档 `cpptlm-tlm-unit-poc` + delta spec 合并（`tlm-unit-kernel` MODIFIED、`tlm-unit-poc-verification` 8 ADDED）+ 验收/一致性报告入库 |
| `d01a13ee` | 立项 `cpptlm-tlm-unit-core-consolidation`（M1~M6）|
| `e32bfe4a` | 细化 M1 启动发现（写进 design.md §6）|

- 测试实质全绿：全量 2633（唯一脏树闸已随提交修复）；`[tlm_unit][poc]` 22/175、`[tlm_unit]` 92/968。
- 活跃 change 仅 `cpptlm-tlm-unit-core-consolidation`（0/28）。

## 2 · 本批任务：M1 + M2 + M3（同一 commit，理由见 §3）

来源：`openspec/changes/cpptlm-tlm-unit-core-consolidation/tasks.md` 的 T1.*/T2.*/T3.*，判据 AC-1/AC-2/AC-3。

- **M1 外部 Packet 端口唯一化**：PoC 删除 `poc::PacketInPort`/`poc::PacketOutPort`，外部 5 端口改用 `cpptlm::TlmUnitPacketPortTarget`（入向，`on_tick` 内 `hasRequest/drainRequest`、`hasResponse/drainResponse` 收）+ `TlmUnitPacketPortInitiator`（出向 `send`）。
- **M2 `PacketReleaseGuard` 下沉**：新建 `include/core/tlm_unit_packet_guard.hh`，`tlm_unit::PacketReleaseGuard`（原 `poc::PacketReleaseGuard` 迁入，不可拷贝）。
- **M3 `ShellInletPort<BundleT>` 下沉**：新建 `include/core/tlm_unit_shell_port.hh`，`tlm_unit::ShellInletPort<BundleT>`（= 现 `poc::ShellInPort`：`adapter->process(pkt)` 后释放）；PoC 壳↔叶的 `ShellInPort` 改用它/继承。

## 3 · 为什么 M1+M2+M3 必须同批（design.md §6 结论）

删除 `class PacketInPort`/`PacketOutPort` 会让 **壳↔叶 4 端口**（ChStream 平面）同时失去类型 ⇒ 壳↔叶链断。因此必须一次性：
`poc_ports.hh` 删两端口类；外部 5 端口换 core；壳↔叶 4 端口换 M3 下沉件。

### 端口映射表（精确，照此改）
| 现端口 | 现类型 | 平面 | 改成 |
|---|---|---|---|
| `ext_req_in_` / `ext_req_in2_` / `ext_resp_in_` | `PacketInPort`（回调） | 外部 Packet | `TlmUnitPacketPortTarget`（`on_tick` drain → `on_external_request_packet` / `on_external_response_packet`）|
| `ext_req_out_` / `ext_resp_out_` | `PacketOutPort` | 外部 Packet | `TlmUnitPacketPortInitiator`（`send`）|
| `shell_req_out_port_` / `shell_resp_out_port_` | `PacketOutPort` | 壳↔叶 ChStream（`PortPair(shell_out, leaf_req_in_=ObservingTargetPort)`，`poc_unit.hh:114-115`） | M3 域（壳→叶出向）|
| `shell_req_in_port_` / `shell_resp_in_port_` | `ShellInPort<BundleT>` | 壳↔叶 ChStream | M3 `tlm_unit::ShellInletPort<BundleT>` |

## 4 · 关键陷阱（务必处理，否则复活 double-free）

⚠️ **A1 的镜像陷阱**：core `TlmUnitPacketPort*.send()` **恒消费原包**（`clone_for_split()` 副本发出、原包 `PacketPool::release`，失败也释放，且**永不返回 false**——失败抛 `TlmUnitBoundaryError`）。⇒ 现 `send_external_request/response` 里
```cpp
ok = port->send(pkt);
if (!ok) { PacketPool::get().release(pkt); throw ...; }
```
换 core 端口后，这个 `!ok` 释放分支成为**死代码**，且若保留 + 端口已消费 = **又变成双释放**。⇒ **迁移时必须删掉 `if (!ok) PacketPool::release(pkt)`，只保留 `port->send(pkt); ++num_sent_; note_progress();`**（send 抛则自然传播）。

⚠️ **入向校验双写**：core `Target::recvReq` 已做「payload 存在 + strict 缺 handle 抛」；`decode_external_request` 也做。M1 阶段可暂留两层（M4 再收敛为单入口），但**不得**因此改变行为语义（strict 抛点一致）。

⚠️ **`on_tick` drain 顺序**：drain 后再跑既有 leaf/idle/watchdog 逻辑；注意 `outstanding_.empty()` 判据与 drain 的先后（继续 22 用例保绿，尤其 `poc_s15` 的 ≤12 拍闭环、`poc_s19` 多入向）。

## 5 · 冻结面与判据门（不许破）

- **冻结面零 diff**：4 冻结头（`cpptlm_emulator.h` / `pcie_endpoint_tlm.h` / `pcie_display_device.hh` / `pcie_bundles_tlm.hh`）+ `TxnBlock` 字段集 + Bundle 结构体（`poc_ledger` 的 P-0.4 用例守）。
- **测试门（每步必跑）**：`./build.sh` → `./build/bin/cpptlm_tests "[tlm_unit][poc]"`（22/175）+ `"[tlm_unit][packet-plane]"` + `"[tlm_unit]"`（92/968）全绿；收口跑全量。
- **AC-1 机判**：`grep -rn "class PacketInPort\|class PacketOutPort" include/poc/` == **0**；PoC 单元外部端口是 `TlmUnitPacketPort*`。
- **AC-3 机判**：`grep -rn "catch" -A2 include/poc/*.hh | grep -c release` == **0**（A1 镜像陷阱）。
- **零注册**：PoC 类不进 `ModuleFactory`；`--list-types` 行数与改动前快照一致（现取，⛔ 不固化）。

## 6 · 入口文件（按改动顺序）

1. `include/poc/poc_ports.hh` — 删 `PacketInPort`/`PacketOutPort`（保留 `ShellInPort`→改 M3 下沉件继承、`ObservingTargetPort` 留 poc）。
2. 新建 `include/core/tlm_unit_packet_guard.hh`（M2）、`include/core/tlm_unit_shell_port.hh`（M3）。
3. `include/poc/poc_unit.hh` — `ChStreamLink`（`:88-164`）的壳↔叶端口换 M3 件；`PocTlmUnit` 的 `ext_*` 成员/访问器（`:185-221, 462-466`）换 core 端口；`send_external_*`（`:337-381`）删 A1 死代码；`on_tick`（`:384-404`）加 drain；`on_external_*_packet`（`:436-459`）保留 guard。
4. `src/poc/poc_topology.cc` — `bind_pair_once(...)` 的端口实参类型随之调整（core 端口仍是 MasterPort/SlavePort，`PortPair` 可用）。
5. `openspec/changes/cpptlm-tlm-unit-core-consolidation/tasks.md` — 勾 T1.*/T2.*/T3.*。

## 7 · 命令

```bash
git status -sb                                    # 基线：应 main...origin/main（0 领先）
./build.sh                                        # 增量构建
./build/bin/cpptlm_tests "[tlm_unit][poc]" -r compact
./build/bin/cpptlm_tests "[tlm_unit][packet-plane]" -r compact
./build/bin/cpptlm_tests "[tlm_unit]" -r compact
grep -rn "class PacketInPort\|class PacketOutPort" include/poc/    # AC-1 应 0
grep -rn "catch" -A2 include/poc/*.hh | grep -c release            # AC-3 应 0
```

## 8 · 提交纪律与角色

- `git commit` **必须单独成段**：`git add` 与 `git commit` 分两次调用；commit 后看结果另起一次调用；⛔ 不用 `&&`/`|`/`bash -c` 合段。
- `.rddf/commit-gate.json` **未声明** ⇒ 提交不自动跑验证（自己保证 §5 测试门绿再提交）。
- `git push` **需用户确认**（上一会话已 push；本批完成后问用户）。
- 角色：`role.json` `auto_switch_window = null`（默认用户驱动）；开工确认 `current_role = builder`。

## 9 · 已知环境限制（影响评审，不影响本批代码）

- **ASan** 已按用户裁决交 CI（本机 4 核全量 Debug+ASan >45min）；`T8.6` 不在本批。P-3.1/3.2/3.4 的确定性断言留 CI。
- **critic / verifier 子代理**：上一会话 `Model unavailable: opencode/minimax-m4` 不可用 ⇒ 降级为 builder 会话内取证。本批（M1~M3）收尾时若仍需架构面 reviewer，先试 critic；仍不可用则用内置自检 + 记录降级。
- 架构缺口 **F2**（`payload_type` 注册校验零实现 / 边界校验三层深度）**归 M4/M5**，本批不碰。

## 10 · 本批完成后的下一步（不在本批）

- 收口 M1~M3（编译 + 测试门 + 任务勾选 + 提交）。
- 之后 M4（边界校验单入口 + ingress 恢复）/ M5（`payload_type` 强制，= F2）/ M6（小债），可各独立 commit。
- 全部完成后走 critic + verifier + 归档（参考 poc 的收口流水）。
