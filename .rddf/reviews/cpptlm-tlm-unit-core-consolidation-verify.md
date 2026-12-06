# 验收报告 — `cpptlm-tlm-unit-core-consolidation`（M1~M3 面）

- **产物**：OpenSpec change（`openspec/changes/cpptlm-tlm-unit-core-consolidation/`）的实施验收
- **档位（review_profile）**：`build`（`src/**`/`include/**`/`tests/**` 面）
- **判据来源**：① `proposal.md` 的 `## Acceptance`（AC-1~AC-8）② `specs/tlm-unit-port-consolidation/spec.md` 的 delta 场景（POR-01/POR-02）③ 本次三个 commit 承诺的行为 ④ `ADR-X.18` / `ADR-X.21` 的 2026-12-06 `## Status Update`
- **关联 ADR**：`ADR-X.18`（Proposed）· `ADR-X.21`（Proposed）—— 二者的 2026-12-06 SU 由本 change 落地
- **日期**：2026-12-06
- **审查者**：verifier（**角色内建**，非 subagent）—— 逐 AC 取证，每条 ≥1 条工具证据
- **已用轮次**：verifier **1/3**（`RDDF_VERIFIER_MAX_LOOPS=3`；首轮通过 ⇒ 无需回 builder）
- **实施 commit**：`447b03e5`（M2）· `5981c97a`（M3）· `3f2c2ed8`（M1）· `b00b90fd`（收口 T7.1~T7.5）

---

## 一 · 判定行

```
判定: PASS
```

- **0 失败项**；AC-1/AC-2/AC-3/AC-7/AC-8 全部满足，delta 的 POR-01/POR-02 均有实证。
- AC-4/AC-5/AC-6 **不属本 change**（M4/M5/M6 已移出为后续独立 change）⇒ 不在本报告判定范围。
- ⚠️ **1 项 advisory finding**（不阻断）：工厂装配期环检测**不区分方向** ⇒ 双向单元对会被判成 2-环 ⇒ 详见 §五；归属 `ADR-X.21` D2 change / `ADR-X.22` D7，**不属本 change**。

---

## 二 · 逐条判定 + 工具证据

### AC-1（端口唯一）—— ✅ PASS

| 判据 | 证据（命令 + 输出） |
|---|---|
| `grep -rn "class PacketInPort\|class PacketOutPort" include/poc/` == 0 | `grep -rn "class PacketInPort\|class PacketOutPort" include/poc/ \| wc -l` ⇒ **0** |
| PoC 单元引用 `TlmUnitPacketPort*` | `grep -c "TlmUnitPacketPortTarget\|TlmUnitPacketPortInitiator" include/poc/poc_unit.hh` ⇒ **23** 处 |
| 端口实现真源唯一 | `grep -rn "class TlmUnitPacketPort" include/core/tlm_unit_packet_port.hh` ⇒ 仅 `tlm_unit_packet_port.hh:29`（Initiator）/ `:117`（Target） |

### AC-2（PoC 全绿 + `poc_s03` 池计数回归保留）—— ✅ PASS

| 判据 | 证据 |
|---|---|
| `[tlm_unit][poc]` 全绿 rc=0 | `./build/bin/cpptlm_tests "[tlm_unit][poc]" -r compact` ⇒ `All tests passed (179 assertions in 22 test cases)`（179 = 176 + T7.2 的 3 条 teardown 断言） |
| `poc_s03` 池计数断言**保留** | `test/test_tlm_unit_poc_topology.cc` 的 `poc_s03` 内 `REQUIRE(PacketPool::get().current_usage() == usage_before)` 仍在 ⇒ 并**新增** teardown 相对水位断言 |

### AC-3（所有权单一）—— ✅ PASS

| 判据 | 证据 |
|---|---|
| `grep -rn "catch" -A2 include/poc/*.hh \| grep -c release` == 0 | ⇒ **0** |
| 释放守卫**唯一定义**在 core | `grep -rn "struct PacketReleaseGuard" include/` ⇒ 仅 `include/core/tlm_unit_packet_guard.hh:21`（`poc::PacketReleaseGuard` 已删） |
| core `send` 三路径一致 | `include/core/tlm_unit_packet_port.hh` 的 `send` 三分支（校验失败→消费原包并抛 / 成功→副本发出 / 投递失败→释放副本并抛）⇒ `grep -c "消费契约"` = 4；main spec 的 `PPR-03`/`PPR-10` 用例绿（`[tlm_unit][packet-plane]` 25/72 rc=0） |

### delta POR-01（异常路径不二次释放 · 两路径）—— ✅ PASS

| 路径 | 契约 | 实证 |
|---|---|---|
| ① `recvReq` 校验抛 ⇒ **未入队** ⇒ 所有权仍属**发送方** | core `TlmUnitPacketPortTarget::recvReq` 的校验在 `inbound_.push(pkt)` **之前**（`tlm_unit_packet_port.hh:125` 校验 / `:129` 入队） | `poc_s14` 的 **P-4.1** 已迁移为「抛 ⇒ 测试显式 `release`」⇒ 用例绿（`[tlm_unit][poc]` rc=0） |
| ② drain 处理抛 ⇒ **已入队** ⇒ 所有权已转移接收方 ⇒ guard 释放 | `on_external_request_packet` / `on_external_response_packet` 均以 `tlm_unit::PacketReleaseGuard guard(pkt)` 开头（`poc_unit.hh` 2 处） | `poc_s03` 的异常路径池计数断言 + `poc_s07`/`poc_s19` 的 teardown 归零断言 ⇒ 全绿（池计数恒平衡） |

补充实证：`drain_external_inbound()` 的 catch 内 `discard_pending_inbound()`（3 处引用）⇒ 异常抛出前释放**全部**未消费入向包。

### delta POR-02（只有 core 的外部 Packet 端口实现）—— ✅ PASS

| 判据 | 证据 |
|---|---|
| 外部 Packet 平面端口 = `TlmUnitPacketPort*` 实例 | `poc_unit.hh:184-187` 的 4 个构造 + `enable_second_req_in()` 的第 5 个 ⇒ 全为 core 类型 |
| 壳↔叶 ChStream 平面**豁免**且用 ChStream 族 | `poc_ports.hh` 保留 `ShellInletPort`（core 下沉件的**别名**）+ `ShellOutletPort : cpptlm::ChStreamInitiatorPort` + `ObservingTargetPort` ⇒ 均为 ChStream 平面 |

### AC-7（零回归）—— ✅ PASS

| 判据 | 证据 |
|---|---|
| 标签组全绿 | `[tlm_unit][poc]` 22/179 · `[poc_ledger]` 6/118 · `[tlm_unit][packet-plane]` 25/72 · `[tlm_unit]` 92/972 · `[simmodule]` 44/184 —— 均 rc=0 |
| 全量回归 | `./build/bin/cpptlm_tests -r compact` ⇒ **2633 cases / 886859 assertions，rc=0**（首次全量跑有 1 条红，系 `test_cep_tilelink_adapter.cc:760` 的「工作区 == HEAD」冻结面守卫命中**本报告提交前**未提交的 ADR SU 改动 ⇒ 提交 `b00b90fd` 后复跑 `[cep]` 14345/659 绿） |
| 5 份具名配置 rc=0 | `cache_chstream_test`(100) / `cpu_tlm_test`(200) / `crossbar_test`(100) / `mesh_2x2_tlm`(200) / `apu_soc_v1`(100) ⇒ 全部 rc=0 |
| `--list-types` 与改动前快照逐行一致 | `diff list-types.before list-types.after` ⇒ **无差异**（64 行；poc 类不进注册表 ⇒ 预期） |

### AC-8（文档）—— ✅ PASS

| 判据 | 证据 |
|---|---|
| `include/core/AGENTS.md` 登记 2 个新 core 头 | `grep -c "tlm_unit_packet_guard.hh\|tlm_unit_shell_port.hh" include/core/AGENTS.md` ⇒ 5（含「core ↔ poc 边界」表的 2 行引用） |
| 补「端口所有权 + core/poc 边界」 | `grep -c "core ↔ poc 边界" include/core/AGENTS.md` ⇒ 1（4 行唯一真源映射表） |
| 登记第三条 core→framework 名义依赖边 | `include/core/AGENTS.md`「core→framework/bundles 例外边」段 ⇒ 已登记（前向声明级 + 实例化约束） |
| 文档闸 | `bash scripts/test/docs_sync_check.sh --strict` ⇒ ✅ 合规；`python3 scripts/docs/gen_adr_index.py --check` ⇒ ✅ 已同步(rc=0) |

---

## 三 · 时序与预算（外部平面 组合 ⇒ 注册）

- **实测**（独立探针，链接 `libcpptlm_poc.a`，**未改仓库测试文件**）：形态 A 单笔闭环
  - 组合投递基线：`sent_at=2` → `recv_at=3`（在途窗口 1 拍）
  - 注册投递（M1 后）：`sent_at=2` → `recv_at=4`（在途窗口 2 拍）⇒ **+1 拍**，与 handoff §5 的预判**一致**（反向 C→M→A 跨拍；正向 A→M→C 同拍）
- **看门狗**：阈值 `kWatchdogTicks = 6` **保持不变**（沉默窗口长度未变，仅参考点后移 1 拍）⇒ `poc_s16` ① 预算 `tick(8)` → `tick(9)`（已改 + 注释说明）。
- **判据迁移 3 处**（`poc_s14` P-4.1 / P-4.1-所有权、`poc_s14` P-1.10、`poc_s11` 探针端口）—— 语义等价、位置可变，已在 `tasks.md` T1.5 登记。

---

## 四 · 遗留清扫（本次范围）

| 项 | 结果 |
|---|---|
| TODO / FIXME / HACK / XXX | **0**（`include/core/tlm_unit_packet_guard.hh`、`include/core/tlm_unit_shell_port.hh`、`include/poc/`、`test/test_tlm_unit_poc_topology.cc`） |
| 调试残留（`static FILE* diag` / `fopen` / `printf`） | **0** |
| 注释掉的代码块（`#if 0`） | **0** |
| 被 skip 的测试（`[!...]` / `#if 0` 包裹的 TEST_CASE） | **0** |
| 新增 `.disabled` 测试 | **0** |
| 未替换 mock / 临时 fallback 分支 | **0** |
| 临时探针文件 | 全在 `/tmp/opencode/tlm-unit-core-consolidation/`（**未入库**） |

⇒ **本次范围内无遗留尾巴**；范围外的历史遗留未趁机清理。

---

## 五 · advisory finding（不阻断本 change）

**F-1 · 工厂装配期环检测不区分请求/响应方向 ⇒ 双向单元对会被判成 2-环**

- **事实**：`src/core/module_factory.cc` 的装配期三色 DFS 以「端口 `getOwner()`」为节点、以「含 `TlmUnitPacketPort*` 一侧且两端 owner 非空的 `PortPair`」为边，**不区分方向**。⇒ 任何「A 请求给 M + M 响应回 A」的对都会构成 `A→M→A` 的 2-环 ⇒ 被 `fail_hard` 拒绝。
- **与本 change 的关系**：**无直接影响** —— PoC **不经 `ModuleFactory`**（手工 `PortPair`，类不进注册表）⇒ PoC 拓扑不在该检测覆盖内；M1 传 `owner=this` 只是**具备**被纳入的前置条件，⛔ 不得据此声称覆盖已扩展。
- **归属**：`ADR-X.21` 2026-12-04 SU 登记的「D2 change 必含项」与 `ADR-X.22` D7 装配面 ⇒ **后续 json-assembly change 的设计输入**，本 change 不改。

**F-2 · PoC 拓扑「人工确认无环」的诚实表述（`ADR-X.21` 2026-12-04 SU 要求的审稿报告记录）**

- 逐拓扑实读接线（`src/poc/poc_topology.cc`）：
  | 拓扑 | 有向边（owner 粒度） |
  |---|---|
  | `build_form_a` | A→M（M→C）· C→M（M→A） |
  | `build_form_b` | A→M（M→C）· C→M（M→A） |
  | `build_isolated_pair` | A→C · C→A |
  | `build_multi_inbound` | `build_form_a` + A2→M |
  | 形态 C（裸壳父子） | 无外部 Packet 边 |
- ⚠️ **诚实结论**：在**无方向**的有向图上，每个拓扑都**含 2-环**（A→M→A 等）；「不成环」的准确表述是 —— **按方向标注分解后，每个方向的子图是简单路径**（请求 {A→M→C}、响应 {C→M→A}）⇒ 单笔事务**不会无界递归**：响应包被 codec 的方向校验（`require_direction`）拒绝当作请求处理；且 M1 的注册投递**额外**消除了栈递归面（每跳为「入队 + 下一拍 drain」）。
- ⇒ 本报告即 `ADR-X.21` 2026-12-04 SU 要求的「**人工确认无环**并记入审稿报告」的落点。

---

## 六 · 失败项与路由建议

- **失败项：无**（0 失败 ⇒ 无需回 builder，verifier 轮次 1/3 收口）。
- **路由建议（不阻断）**：F-1 建议在 `ADR-X.21` D2 / `ADR-X.22` D7 的 json-assembly change 立项时，把「环检测须**按方向标注**分解请求/响应子图，或显式声明只查**单向**边」列为设计输入；本 change 不处理。

---

## 七 · 未在本 change 判定范围的事项

| 事项 | 归属 |
|---|---|
| M4（边界校验单一入口 / `ingress` 恢复 / codec **类型优先**修 + `ADR-X.18` D2 顺序句 SU） | 后续独立 change（需 `tlm-unit-packet-plane ## MODIFIED` delta + `ADR-X.21` SU） |
| M5（`payload_type` 注册校验） | 后续独立 change |
| M6（tick 复用 / narrow 异常 / response fail-loud / 测试探针隔离） | 后续独立 change |
| 嵌套 `unit_name` 构造期冻结 ⇒ 边界错误消息丢父链 | 已登记偏差（handoff §11#3）；本批按「冻结」实现 |

---

## 八 · ASan 背书（2026-12-06，归档后补做）

**动机**：M1~M3 改动风险最高的是**所有权**（四条释放路径：入队成功才转移 / drain 处理抛 / drain catch 清残留 / 析构清残留）。ASan 是唯一能证伪 UAF/泄漏的手段（本仓 A1 的 double-free 即由 ASan 暴露）。

**方法**：`cmake -S . -B build-asan -DCMAKE_BUILD_TYPE=Debug -DUSE_ASAN=ON`（flag = `-fsanitize=address -fno-omit-frame-pointer`，`CMakeLists.txt:78-85` 全局生效）；`ASAN_OPTIONS=detect_leaks=1`（LeakSanitizer 默认开）。

### 结果

| 标签组 | 结果 |
|---|---|
| `[tlm_unit][poc]` | **rc=0 / 179 assertions / 0 ASan 错误 / 0 泄漏** ✅ |
| `[poc_ledger]` | rc=0 / 118 assertions / 0 错误 / 0 泄漏 ✅ |
| `[tlm_unit][packet-plane]` | rc=1 —— **8 处分配泄漏，全部来自「故意失败的装配」路径**（见 F-3）；**0 处**涉及 `poc::` / `TlmUnitPacketPort*` / `drain_target` |
| `[tlm_unit]` | 同上（含 packet-plane） |

⇒ **M1~M3 的四条所有权释放路径在 ASan 下 0 错误、0 泄漏**（`[tlm_unit][poc]` 全绿 + 泄漏栈中 `poc::`/core 端口/drain/guard **0 命中**）。

### ASan 抓到的 2 个**既存**缺陷（均已修，非 M1~M3 引入）

| # | 缺陷 | 证据 | 修法 |
|---|---|---|---|
| **A-1** | `PocTrafficGenUnit::on_external_response` **heap-use-after-free**：`const PocReqSpec& spec = it_spec->second;` 后紧接 `inflight_.erase(it_spec)` 释放 map 节点 ⇒ 随后的 `spec.addr/spec.value` 读已释放内存 | ASan 栈：`drain_target → dispatch_external → on_external_response_packet → on_external_response @ poc_units.hh:135` | 读值前**值拷贝**（`PocReqSpec` 24 字节） |
| **A-2** | **`PortPair` 对象泄漏**：`new PortPair(...)` 后从不 delete ⇒ 每条绑定泄漏 16 字节。实测 `[tlm_unit][poc]` 共 **336 处 / 5376 字节**（= 16 字节 × 336，与 336 条绑定精确吻合） | ASan 栈：`ChStreamLink` 构造的 4 条 + `bind_pair_once` 的各条 | 照框架侧惯例（`module_factory.hh:47` 的 `std::vector<std::unique_ptr<PortPair>>`）改为**调用方持有**；`bind_pair_once` 的 `owner` 改**必填**（编译期保证）；`PocTopology`/`ChStreamLink` 各持一组，且**声明顺序**保证 `PortPair` 晚于端口析构 |

**归属证明（A-1/A-2 均为既存）**：`poc_units.hh` 最后一次修改是 `1095710a`（PoC 实现，**早于** M1~M3），`9ed74e6b..HEAD` 对本文件**0 改动**；`PortPair` 创建逻辑亦未被 M1~M3 触及；两者均与「组合投递 → 注册投递」的时序变更**无关**（A-1 的 erase+读在同一 handler 内；A-2 是构造期的所有权问题）。

### 新发现（不属本 change，未修）

- **F-3 · `PortManager` 的端口所有权缺口（core）**：`port_manager.hh:154-155` 用 `std::vector<SlavePort*>` / `std::vector<MasterPort*>` 存裸指针，`addUpstreamPort`/`addDownstreamPort`（`:170`/`:185`）用裸 `new` 创建，**`PortManager` 无析构释放** ⇒ 经 exposed-port wiring 分配的端口**永不释放**（成功路径同样泄漏，非仅失败路径）。实测：`[tlm_unit][packet-plane]` 中 `run_factory`（`test_tlm_unit_packet_plane.cc:139`，**故意失败**的装配）残留 8 处分配 / 1808 字节。
  - **归属**：core 端口所有权 ⇒ `ADR-X.15` / `ADR-X.21` 面 ⇒ **需独立 change**（不在 ① 范围；改它属 core 写集 + 影响 `instantiateAll` 语义）。
  - ⚠️ **对 CI ASan 腿的含义**：该缺口使 `[tlm_unit][packet-plane]` 在 ASan 下**恒红** ⇒ **CI 的 `Debug+ASan` 腿当前无法作为绿门**（这是「补 CI」的真实缺口，**不是**「缺 ASan 腿」—— 腿一直在，`ci.yml:21-27`）。

