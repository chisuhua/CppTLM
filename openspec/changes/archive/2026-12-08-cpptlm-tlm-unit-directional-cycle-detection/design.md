# cpptlm-tlm-unit-directional-cycle-detection · Design

> 决策真源 = `docs/adr/ADR-X.22-tlm-unit-assembly-surface-contract.md` 的 2026-12-07 `## Status Update`（D7 方向维度）+ `ADR-X.18` / `ADR-X.21` 同日 SU。本文只记录**实现选择**与**显式登记的范围外行为**。

## 1. 方向属性的承载（D7）

**位置**：`TlmUnitPacketPortInitiator` 的构造参数（`PacketDirection { Request, Response }`）。

**为什么是 C++ 类型级而非 JSON**：`ADR-X.21` D7 已定「端口声明 = 类型级 C++；JSON 只负责暴露与连接」⇒ 方向归 C++ 面 ⇒ ⛔ 不新增 JSON 键、⛔ 不改 `connections[]` 形状。

**为什么必须显式声明**：合法双向对与真·请求 2-环在装配期可观测的三个维度（端口 C++ 类型 / 端口身份 / pair 拓扑）上同构 ⇒ 「按角色对、按 pair 结构、按端点标签形态推导」三条路结构性不可行；方向在装配期不可知（由运行时 `PKT_REQ`/`PKT_RESP` 承载）⇒ 只能来自声明。

**编译期护栏（AC-6）**：无方向参数的构造被 `= delete` ⇒ 漏标 = 编译错误。`static_assert` 在测试文件里双向确认（`is_constructible` 真 / 假）。

**运行期兜底（AC-7）**：`direction()` 返回 `std::optional<PacketDirection>`。正常路径恒有值；环检测遇空值 ⇒ `fail_hard`（防御性，非正常路径）。

## 2. 按方向子图分别判环（AC-1 / AC-2）

**边方向来源**：`side_a` 端口的 `direction()`（5 个建 pair 点一律把 src/master/initiator 放 `side_a`）。

**两个子图**：`req_edges`（Request）与 `resp_edges`（Response），各自调 `detect_cycle`。⛔ 不合并 —— 合并会把合法双向对 `A.req_out→M.req_in` + `M.resp_out→A.resp_in` 合成 `A→M→A` 的 2-环。

**纯函数（AC-5）**：`ModuleFactory::detect_cycle(const std::vector<CycleEdge>&)` 为 `public static`，入参 `const`、不改、同输入同输出；节点按 id 升序遍历 ⇒ 环路径确定性。

**判据矩阵（AC-12）**：空图 / 自环 / 单边 / 2-环 / 3-环 / 链 / 两子图各一环。

## 3. 端口级类型判定（AC-8 / AC-9）

**落点 = 端点解析阶段**（AC-8 的决定性要求：⛔ 不能只在环检测的图构造处判）。两处覆盖：

| 解析路径 | 落点 | 说明 |
|---|---|---|
| **L1 直连**（`connections[]` 的 `<unit>.<port>`） | `src/core/module_factory.cc` Step 6 的 L1 分支（src / dst 各一处） | 该路径**不经** `classify_endpoint`，直接 `getPortManager().get(Down/Up)streamPort(label)` ⇒ 必须在此判 `dynamic_cast<TlmUnitPacketPortInitiator/Target*>` |
| **exposed 路径** | `classify_endpoint` 的 kind 2 分支 | L1 自身标签经 Step 5/7c 解析时同样判端口级类型 |

解析到裸 `MasterPort` / `SlavePort` ⇒ stderr 报「须为 `TlmUnitPacketPortInitiator` / `TlmUnitPacketPortTarget`」+ 失败。

**为什么另一处不够**：AC-8 的 fixture 把裸端口连到**非 TlmUnit** 模块 ⇒ 该 pair **不进环检测图**（图只收含 Packet 端口的 pair）⇒ 环检测处若判则漏报。只有端点解析阶段能捕获。

**`is_tlm_pkt_port` 的去留（AC-9）**：环检测路径已不再使用它；它仍服务跨平面守卫（Step 7d）与 Step 7c 分流，保留。

## 4. 口径固化：「健全但不精确」（AC-13）

运行时被应答单元截断的环（`A→B→C→D→A`，A 为应答方）在装配期**仍被拒** —— 因为装配期只看到 `PortPair` 拓扑，无法知道运行时哪条响应腿会被截断。这是**显式期望**，不是缺陷：宁可误拒（fail-loud）也不放行潜在 livelock。

⛔ 不得按「精确判环」审本 change。

## 5. 显式登记的三条盲区（AC-14）

| # | 盲区 | 后果 | 处置 |
|---|---|---|---|
| ① | 同层**代码级**转发成环（`on_assembled()` 内转发不建 `PortPair`） | **不检出** | 已接受范围外（`ADR-X.22` D7 同款声明） |
| ② | `getOwner() == nullptr` 的 pair 被静默丢弃 | 其方向属性从不被校验 | 环检测里 `if (!from \|\| !to) continue;` —— 显式登记，非静默 |
| ③ | 同一端口被两个 pair 绑定（Step 6 通用路径无 `isBound()` 守卫，`ADR-X.23` F-19 / `ADR-X.22` B-9） | 该端口的**单个**方向属性被多条边共享 ⇒ 无法表达「不同 pair 承载不同方向」；被覆盖的第一条 pair 是**单向半孤儿**（`src` 侧被改路、`dst1.send()` 仍落 src）⇒ 其方向语义**不可信** | **处置未定义**，⛔ 不得静默按某一条处理；等 B-9 / D3b 落地后重评 |

⚠️ **L1 直连也走 Step 6**（`test/test_tlm_unit_packet_plane.cc` 明写「Step 6 解析」）⇒ `src/core/module_factory.cc` 的 Packet 分支守卫对 L1 **不可达**，⛔ 不能作为「本 change 覆盖」的依据。

## 6. 负向机检（AC-15）

方向属性的取值点**不得**依赖 `getName()` 后缀（`req_*` / `resp_*` 四后缀）或 `dynamic_cast<MasterPort*>` 角色：

```bash
# 方向取值处（环检测块）不得出现后缀判定
grep -nE 'req_|resp_' src/core/module_factory.cc | grep -v '//' | grep -v 'req_in\|resp_in\|req_out\|resp_out'
```

（`req_in` / `resp_in` / `req_out` / `resp_out` 是端口标签字面量，非方向推导 —— 排除。）

## 7. 迁移面（方向参数必填的代价）

| 文件 | 构造点 | 方向 |
|---|---|---|
| `include/poc/poc_unit.hh:192` | `req_out` | `Request` |
| `include/poc/poc_unit.hh:194` | `resp_out` | `Response` |
| `test/test_tlm_unit_packet_plane.cc`（4 处） | `pkt_out` | `Request`（既有判据的单向用法） |
| `test/test_tlm_unit_directional_cycle.cc` | `BidiProbe` 的 `req_out` / `resp_out` | `Request` / `Response` |
