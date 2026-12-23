# TlmUnit 模块开发指南

> **版本**: 1.0（2026-12-21）
> **定位**: 面向要写 `TlmUnit` 子类模块、或把模块接进 JSON 拓扑的开发者 —— 回答「怎么写、怎么接、踩什么坑」。**契约条文**以真源为准，本文只讲用法；冲突时以真源为准。
> **契约真源**: [`docs/architecture/20-tlm-unit-design-container-infrastructure.md`](../architecture/20-tlm-unit-design-container-infrastructure.md)（§3 端口契约 · §4 事务运行时 · §5 层次化与 JSON · §7 时延边界）· [`ADR-X.25`](../adr/ADR-X.25-tlm-unit-general-infrastructure.md)
> **示例指南**: [`TLM_UNIT_EXAMPLES.md`](./TLM_UNIT_EXAMPLES.md)（8 个参考模块 + 9 个端到端场景）
> **参考实现**: [`examples/tlm_unit_modules/tlm_unit_typical_modules.hh`](../../examples/tlm_unit_modules/tlm_unit_typical_modules.hh)

---

## 0. 最小骨架

一个 canonical 双向转发模块（L0，1 Target + 1 Initiator）：

```cpp
#include "core/tlm_unit.hh"
#include "core/tlm_unit_packet_port.hh"
#include "ext/txn_block_ext.hh"

class MyForwardUnit : public TlmUnit {
public:
    MyForwardUnit(const std::string& n, EventQueue* eq) : TlmUnit(n, eq) {
        in_  = declarePacketTargetPort("pkt_in");
        out_ = declarePacketInitiatorPort("pkt_out");   // canonical 双向（推荐默认）
        registerLogicEdge(in_.get(), out_.get());   // 逻辑转发边（环检测用）
    }
    std::string get_module_type() const override { return "MyForwardUnit"; }

    void tick() override {
        TlmUnit::tick();                        // 先递归内部子模块（完整路径字典序）+ on_tick()
        while (in_->hasRequest()) {
            Packet* req = in_->drainRequest();  // 所有权移交调用方
            if (req) out_->send(req);           // send 消费 req（内部以副本发出）
        }
        while (out_->hasResponse()) {
            Packet* rsp = out_->drainResponse();
            if (rsp) in_->send(rsp);            // 响应经同一 Target 端口回程
        }
    }

private:
    std::unique_ptr<cpptlm::TlmUnitPacketPortTarget> in_;
    std::unique_ptr<cpptlm::TlmUnitPacketPortInitiator> out_;
};
```

注册类型（JSON 的 `"type"` 对应注册名，应与 `get_module_type()` 一致）：

```cpp
// 测试 / 局部装配：
ModuleFactory::registerModule<MyForwardUnit>("MyForwardUnit");
// 生产：走集中注册（include/modules.hh 的 REGISTER_MODULE 宏，见 include/modules_cluster.hh）
```

对应的 JSON 拓扑：

```json
{
  "modules": [
    { "name": "req", "type": "WriteThenReadUnit" },
    { "name": "pt",  "type": "MyForwardUnit" },
    { "name": "mem", "type": "MemoryUnit" }
  ],
  "connections": [
    { "src": "req.pkt_out", "dst": "pt.pkt_in" },
    { "src": "pt.pkt_out",  "dst": "mem.pkt_in" }
  ]
}
```

---

## 1. 端口声明与模式

### 1.1 端口是 C++ 类型级声明

- 端口在**构造函数**里声明并 mirror 到 JSON 端点面（JSON 里**不写**端口声明键）：推荐用 `TlmUnit` 的 helper `declarePacketTargetPort(label)` / `declarePacketInitiatorPort(label)`（canonical）/ `declarePacketInitiatorPort(label, dir)`（legacy）一行完成创建 + mirror（返回 `unique_ptr`，由成员持有）。也可直接 `std::make_unique` + `getPortManager().mirrorExisting*Port`（两种写法语义相同）。⛔ 不要用 `add*Port` 新建端口。
- 两个薄端口类（`include/core/tlm_unit_packet_port.hh`）：

| 端口 | 类 | mirror 方法（`getPortManager()`） | JSON 角色 | 主要方法 |
|---|---|---|---|---|
| 入向（收请求 / 回响应） | `cpptlm::TlmUnitPacketPortTarget` | `mirrorExistingUpstreamPort(label, p)` | `dst` 端 | `hasRequest()` / `drainRequest()` / `send(rsp)` |
| 出向（发请求 / 收响应） | `cpptlm::TlmUnitPacketPortInitiator` | `mirrorExistingDownstreamPort(label, p)` | `src` 端 | `send(req)` / `hasResponse()` / `drainResponse()` |

- **标签规则**（仅 TlmUnit Packet 端口）：非空、非纯数字、实例内唯一、**不含 `.`**。带索引语义的标签（如 `pkt_out[0]`）由作者显式声明为独立端口，框架不自动发明端口数组语法。
- 同一实例重复 mirror 标签 / 标签含点 / 纯数字标签 ⇒ 硬错误（见 §6）。

### 1.2 连接模式（仅 Initiator 单端声明）

| 模式 | 构造方式 | 语义 / 适用 |
|---|---|---|
| **canonical 双向**（推荐） | `declarePacketInitiatorPort(label)`（或 `TlmUnitPacketPortInitiator(name, eq, this, unitName, CanonicalTag{})`） | 一条 `Initiator ↔ Target` pair 承载请求去 + 响应回；环检测入 Request + Response 两桶 |
| **legacy 单向** | `declarePacketInitiatorPort(label, cpptlm::PacketDirection::Request)`（或 `Response`；或对应 5 参构造） | 仅用于既有分端口形态（`req_in` 收 + `rsp_out` 发）；环检测只入单桶 |

- 直接构造的 `unitName` 参数仅在 `owner == nullptr` 时作 fallback；`owner` 非空时端口层错误名动态取 owner 的装配路径（`owner->getStableId()`）。
- 无模式参数的 4 参构造已 `= delete` ⇒ 漏写模式**编译期**就拦住；不要绕过。
- 未声明 / 双标 / 角色错配（JSON `src` 非 Initiator 或 `dst` 非 Target）⇒ 装配期硬错误，**不会**缺省升级为 canonical。
- `Packet::type` 才是运行时方向真源；`PacketDirection` 只是装配期结构标注。

### 1.3 双平面边界

TlmUnit 对外**只暴露 Packet 端口**；内部可自由组合 `ChStreamModuleBase` 叶子与 Bundle 逻辑。Bundle / ChStream 端口不得出现在 `outputs`/`inputs` 别名（声明期 + 连接期两处硬错误，见 §6）。

---

## 2. `tick()` 与端口收发

- `TlmUnit::tick()`（基类非 final）：先按**完整实例路径字典序**推进内部子模块，再调 `on_tick()`。
- 两种覆写方式：
  - 只做内部状态推进 → 覆写 `on_tick()`；
  - 要驱动自身的端口队列收发（参考模块的做法）→ 覆写 `tick()`，**第一行调 `TlmUnit::tick()`**。
- 零延迟 v1：`send` 同步入队、`tick` drain 处理；响应可以同 tick 立即回（重入）也可以后续 tick 回。不承诺 latency/背压/retry（契约 §7）。
- 跨单元零延迟传播可能因 tick 相位需要多拍 ⇒ 测试用**有界 tick watchdog**（见 §7）。

### 所有权契约（必读）

- **`send(pkt)` 一经调用即消费 `pkt`**：端口内部 `clone_for_split()` 一份副本发出，原包当场释放；成功/校验失败/发送失败（及抛异常）三条路径都释放原包 ⇒ 调用返回/抛出后**不得**再访问或释放 `pkt`。
- **`drainRequest()` / `drainResponse()` 所有权移交调用方**：取出后由调用方负责 `PacketPool::get().release(p)`，或直接交给 `send(...)` 消费。
- 入向处理可用 RAII 守卫 `tlm_unit::PacketReleaseGuard`（`include/core/tlm_unit_packet_guard.hh`，异常展开也释放）。
- 验证必断言池回基线：`PacketPool::get().current_usage() == base`。

---

## 3. 事务运行时 helper（§4）

`TxnBlock` 8 字段是唯一事务身份投影，`handle` 全局唯一；转发不得改写 `handle`；响应**按 handle 配对**（支持乱序 / 多 outstanding）。本地表只存投递/完成上下文，**不是**第二身份真源。

### 3.1 本地运行时表（`TlmUnit` 基类 helper）

| helper | 作用 |
|---|---|
| `beginLocalTxn(block, cmd, reply_route=nullptr, completion_ctx=0)` | 登记 active 条目；同 handle **active** ⇒ 抛「同一 handle 在途冲突」；同 handle **completed** ⇒ 抛「重复响应/重复登记（completed 墓碑）」 |
| `findLocalTxn(h)` | 取 `LocalTxn*`（含 `saved_block` / `saved_cmd` / `reply_route` / `completion_ctx` / `active`） |
| `hasActiveLocalTxn(h)` / `isLocalCompleted(h)` | 状态查询（完成判定 / 墓碑判定） |
| `markLocalCompleted(h)` | 置 `active=false`（留墓碑到 reset） |
| `eraseLocalTxn(h)` / `clearLocalTxns()` / `localTxnCount()` | 清理 / 计数 |
| `cleanupRootSubtree(root_handle)` | 枚举 `get_children` 清理该 handle 的全局子树（子条目 + 根） |
| `cleanupRootLocalTxns()` | 清理本地表 active 条目对应的全局子树 + 清本地表；**仅根所有者（角色 2）调用** |

### 3.2 自发事务（无外部入向请求，tick 驱动发起）

payload 类型须在**进程内首次使用前**注册（推荐 main 前非 inline 静态 registrar 取 id，⛔ 不要硬编码 `1`/`7`）：

```cpp
namespace {
struct MyPayloadTypeRegistrar {
    std::uint8_t id = payload_type_registry::instance().register_type("my.module.payload");
};
const MyPayloadTypeRegistrar g_my_payload_type;   // main 前注册（非 inline）
}  // namespace
```

```cpp
const uint64_t h = beginSelfTxn(/*type_id=*/g_my_payload_type.id, /*len=*/8, out_.get(),
                                /*completion_ctx=*/ctx);
Packet* req = PacketPool::get().acquire();
req->type = PKT_REQ;
req->cmd = CMD_READ;
req->payload->set_data_length(8);
req->payload->set_address(addr);
auto* e = findLocalTxn(h);
tlm_unit::replace_txn_block(*req->payload, e->saved_block);   // 用表里分配好的 TxnBlock
out_->send(req);
// 响应回来：
const uint64_t h2 = tlm_unit::get_txn_block(*rsp->payload).handle;
PacketPool::get().release(rsp);
if (hasActiveLocalTxn(h2)) completeRootTxn(h2);   // 根所有者收口：complete+remove+墓碑
```

- `beginSelfTxn` 默认给根身份：`parent=0`、`sibling_total=1`、`completion=NONE`，并 `TransactionTracker::upsert`；调用前先校验 `type_id ≤ 255` 且 payload 类型已注册（失败不消耗 handle / 不推进水位 / 不写账本）。
- 错误/复位清理在途子树：`cleanupRootSubtree(root_handle)`（按 handle：枚举 `get_children` 清理子条目 + 根）· `cleanupRootLocalTxns()`（按全表：清理本地表 active 条目对应全局子树 + 清本地表；仅根所有者（角色 2）调用）；参考模块用例见 `examples/tlm_unit_modules/tlm_unit_typical_modules.hh:411,445`。
- 自发与入向事务可并存，各按 handle 配对。

### 3.3 请求入口守卫与账本四角色

一个 TlmUnit 在处理**外部入向请求**时先判自己的角色：

| 角色 | 谁 | 对全局账本的责任 |
|---|---|---|
| 1 域入口接收方 | 事务自装配域之外进入的边界（host/driver 入口等） | **根所有者**（`upsert`/建根，完成/复位时 `complete_transaction` + `remove`） |
| 2 自发事务发起单元 | 调 `beginSelfTxn` 的单元 | **根所有者** |
| 3 中间转发方 | 收到下游请求转发的单元 | 非所有者：只维护本地路由；完成时不 `remove` 全局条目；只清本地 active |
| 4 下游终端应答方 | 应答上游已建 handle 的单元 | 非所有者：正常完成仅清本地条目 + 按 `reply_route` 回响应；⛔ 不 `remove` 全局条目或其子条目 |

**角色 3/4 在做 `decode_external_request` 之前**要先过只读守卫：

```cpp
const tlm_unit::TxnBlock block = tlm_unit::get_txn_block(*req->payload);
// ① 本地 active 冲突预检（先于 decode_external_request 的 upsert，避免覆写全局拓扑字段）
if (hasActiveLocalTxn(block.handle)) {
    PacketPool::get().release(req);
    throw TlmUnitBoundaryError(unitName(), "同一 handle 在途冲突: " + std::to_string(block.handle));
}
// ② 水位判定：Late 排空不投递 / Unknown 与 strict 下 handle==0 抛
if (guardIncomingRequest(block, inboundMode()) == RequestGuard::DrainLate) {
    PacketPool::get().release(req);
    continue;   // 复位后的迟到请求：排空、不转发、不重新建账
}
```

- `guardIncomingRequest(block, mode)`：`Accept` / `DrainLate`；`Unknown` 或 `strict` 下 `handle == 0` 抛 `TlmUnitBoundaryError`。
- `inboundMode()` 默认 `InboundMode::strict`；角色 1 边界入口可覆写返回 `InboundMode::ingress`（白名单：`handle == 0` 自动分配并登记，不被 `Late` 排空）。
- 重复响应判定以**根所有者本地墓碑**为准；复位后迟到响应按 `Late` 排空、不抛；未知孤儿仍 fail-loud。

### 3.4 边界 codec（完整业务模块用）

只验证/转发 Packet 队列的模块（如参考典型模块）可直接操作 `Packet`；带业务码的模块（真实 IP 边界）走 `include/core/tlm_unit_codec.hh` 的 `decode_external_request` / `decode_external_response` 等做方向/身份/长度校验。生产壳样板见 `include/core/tlm_unit_packet_shell.hh`（`TlmUnitPacketShell`，Cache 族单入向参考实现）。

---

## 4. JSON 装配（§5）

### 4.1 端点与作用域

- 端点语法：`instance_path.port_label`（如 `req.pkt_out`、`bank1.pt.pkt_in`、`bank1.IN1`）；实例名与端口标签**均不得含 `.`**。
- 作用域：顶层 `connections` 相对顶层根；某 TlmUnit 条目的 **inline `connections`** 相对该单元内部命名空间，**不能**回引祖先/根；父 inline `connections` 引用父自身在 v1 不支持。
- v1 无 `/` 根锚点语法。
- `src` 必须是 Initiator 端口、`dst` 必须是 Target 端口；TlmUnit Packet ↔ 非 TlmUnit 端口直连硬错误。

### 4.2 `outputs` / `inputs` 别名

```json
{
  "name": "bank1",
  "type": "BankHostUnit",
  "outputs": [ { "internal": "pt.pkt_in", "external": "IN1" } ],
  "modules": [
    { "name": "pt",  "type": "PassThroughUnit" },
    { "name": "mem", "type": "MemoryUnit" }
  ],
  "connections": [ { "src": "pt.pkt_out", "dst": "mem.pkt_in" } ]
}
```

- 别名**角色无关**：`outputs` 与 `inputs` 共享同一对外标签命名空间，值 `external` 对外、`internal` 指向内部路径；**递归**解析，最终必须落到 `TlmUnitPacketPort*`。
- 硬错误：兄弟同名别名冲突、别名与本单元自身端口同名、别名循环（超过解析深度上限 `kMaxTlmResolveDepth=32`）、目标是 ChStream/Bundle 端口。
- 对外连接用别名即可：`{ "src": "req1.pkt_out", "dst": "bank1.IN1" }`。

### 4.3 蓝图（`params.template` / 类型默认蓝图）

- 蓝图 = 一个 JSON 文件：`modules` 非空、**不含** `outputs`/`inputs`、可含内部 `connections`（会被保留）。
- 实例选择：`"params": { "template": "<蓝图文件路径>" }`；类型级默认蓝图用 `ModuleFactory::registerBlueprint("TypeName", path)`。
- 冲突规则：同一 TlmUnit 条目**同时**声明 inline `modules` 与生效蓝图 ⇒ 装配硬错误；`"params": { "template": "" }` 显式抑制默认蓝图并允许 inline `modules`。
- 蓝图内部实例名唯一；内部 `connections` 引用未声明模块 ⇒ 硬错误（`blueprint contract violation`）。

### 4.4 声明期 / 连接期校验与拼接顺序

- TlmUnit 条目的 `outputs`/`inputs` 解析到 ChStream 端口或空 ⇒ **声明期**硬错误（即使 `connections` 为空）。
- 装配流程按 `ModuleFactory::instantiateAll` 的 Step 0~9；TlmUnit 端点检查与环检测在各层 + 根级全树收口（`TlmUnit::tick()` 与装配均为确定性路径序）。
- **B-6 禁令**（`include/core/tlm_unit.hh` 文件头）：派生类不得**同时**使用基类 inline `modules` 又自建装配并二次 `instantiateAll`。二选一。

---

## 5. 装配钩子与复位

| 钩子 / API | 何时用 |
|---|---|
| `on_assembled()` | 每层 factory 装配完成后调一次（需要在装配期完成之后接线时用；幂等由子类保证）。⛔ 不得用它把「父对外端口 ↔ 子端口」用 `PortPair` 桥接（用别名，或父设独立内部端口 + `tick()` 转发并 `registerLogicEdge`） |
| `collectExternalPairs(out)` | 移交钩子自建的**内部** pair（如壳内 ChStream pair）；所有权转移，交出后不得再持有 |
| `registerLogicEdge(in_port, out_port)` | 任何通过 C++ 逻辑在自身端口间转发 Packet 的模块**必须**登记（不登记属契约违约且环检测漏边）；在构造期或 `on_assembled()` 调用 |
| `reset(ResetConfig)` / `do_reset(config)` | 基类 `TlmUnit::do_reset` 经 `PortManager::forEachMirroredPort` 排空镜像 Packet 端口入向队列，再 `clearLocalTxns()`。覆写时必须保全排空契约：端口入向队列、本地表、完成上下文都清掉，`PacketPool` 不泄漏。层次化复位 `ResetConfig(/*hier=*/true)` 会递归子模块 |

- 多 bank / 多实例：每实例有独立 `internal_factory` 与成员状态；**单 bank reset 只清该子树本地状态**，不动全局 `TransactionTracker` 水位，邻 bank 在途不受影响。

---

## 6. 错误速查表

### 装配期（`ModuleFactory::instantiateAll` 抛异常 / 硬错误）

| 报错文案片段 | 原因与修法 |
|---|---|
| `port label must not contain '.'` | 端口标签含点；实例名与标签都不能含 `.` |
| `duplicate mirror upstream port label` / `duplicate mirror downstream port label` | 同实例同标签重复 mirror；标签需实例内唯一 |
| `TlmUnit 端口标签不得为纯数字（⛔ 不作 ChStream 端口索引）` | 改了 `pkt_in[0]` 这类非纯数字标签 |
| `TlmUnit 端点未解析（端口标签不存在\|嵌套实例不存在\|owner 非容器\|端口标签缺失/空段）` | JSON 路径拼错 / 端口未 mirror / 别名指向不存在路径 |
| `TlmUnit 角色错配（src 须为 Initiator\|dst 须为 Target）` | 连接写反或同角色互连；`src` 接 Initiator、`dst` 接 Target |
| `TlmUnit packet connection 的 latency 必须为 0` | TlmUnit Packet 连接写了非零 `latency`（v1 仅零延迟） |
| `TlmUnit Packet 端口缺方向属性` / `TlmUnit Packet 端口连接模式声明冲突（双标）` | Initiator 未声明模式或同时声明两种模式；用 `CanonicalTag{}` 或 `PacketDirection` 之一 |
| `TlmUnit 端点解析超过深度上限（别名循环？）` | 别名循环或超 32 层递归 |
| `TlmUnit exposed 引用超过层数上限（单层）` | exposed 的 `internal` 路径一次跨超过一层（`<child>.<port>` 之外再多点号）；多层请用逐层链式别名（每层一段，见 §4.2） |
| `TlmUnit 暴露点不得越壳为 ChStream（Bundle 不越壳）` | `outputs`/`inputs` 指向 ChStream 端口（或空）；只允许指向 `TlmUnitPacketPort*` |
| `跨平面连接被拒（TlmUnit Packet 端口 ↔ 非 TlmUnit 端口）` | TlmUnit Packet 端口与非 TlmUnit 端口直连；中间需正常 TlmUnit 端口 |
| `TlmUnit 装配期检测到环（Request\|Response）` / `...（跨层 ...）` | 连接成环，或 C++ 逻辑转发边跨层闭合；检查 `registerLogicEdge` 与对端接线 |
| `TlmUnit 蓝图冲突：inline modules 与生效蓝图...同时出现` | 二选一；或设 `params.template: ""` 抑制默认蓝图 |
| `blueprint contract violation: ...` | 蓝图缺 `name` / 内部实例重名 / 内部 connections 引用未声明模块 |
| `父 inline connections 不得引用父自身` / `...不得引用祖先/根` | inline `connections` 只能引用本作用域及其子孙 |
| `exposed external label 在同一模块内重复` / `exposed label 与自身端口标签同名` / `exposed external label 跨顶层重复` | 别名命名空间冲突 |

### 运行期（`TlmUnitBoundaryError`，消息前缀 `[TlmUnit:<unitName>]`）

| 报错文案片段 | 原因与修法 |
|---|---|
| `同一 handle 在途冲突` | 本地表已有该 handle 的 active 项（重复投递/路由表错误）；先查 `hasActiveLocalTxn` |
| `重复响应/重复登记（completed 墓碑）` | 同一 handle 二次响应（本地已 completed）；不要重用 handle |
| `strict 模式请求缺失 TxnBlock（handle == 0）` | 严格模式收到缺 `TxnBlock` 或 `handle == 0` 的请求；入口需设置 handle，或边界入口覆写 `inboundMode()` 为 `ingress` |
| `未知 handle（孤儿请求）` / `未知 handle（孤儿）` | handle 不在账本且超水位；检查是否伪造/丢失登记 |
| `send 失败（事务不得在链路上静默消失）` | 对端未绑定或发送失败；查连接与装配 |
| `send(nullptr)` | 发送空指针 |
| `出向请求 txn_handle == 0（未设置）` | 壳内/出向请求未设 handle |
| `无在途请求` | 壳内没有在途请求却收到响应 |
| `Merger 同 handle 在途冲突` / `Merger 响应 handle 无来源记录`（参考模块） | 示例模块本地路由表冲突/查无来源，均 fail-loud |

---

## 7. 最小验证与调试

写一个新模块后，最少验证三件套：

1. **装配**：`factory.instantiateAll(cfg)` 返回 `true`；
2. **逐字段往返**：`type` / `cmd` / `address` / `data`（字节）/ `length` / `handle` 逐项断言正向与反向；
3. **回基线**：`PacketPool::get().current_usage() == base` 且 `TransactionTracker::instance().ledger_size() == base`。

```cpp
for (int i = 0; i < 600 && !(r->done()); ++i) {   // 有界 tick watchdog，不假设固定拍数
    r->tick();
    /* 其他模块 tick */
}
REQUIRE(r->done());
REQUIRE(r->ok());
```

- 负例：`REQUIRE_THROWS_AS(fn(), TlmUnitBoundaryError)`；异常后把端口队列排空再断言池回基线。
- 标签：`[tlm_unit]` + 你的功能标签（例：`[x25-typical]`）。
- `./build/bin/cpptlm_sim --list-types --json`：生产注册表会多出你注册的 `type`；测试夹具 / examples header-only 不注册进生产表。
- 调试可加 `DPRINTF(MODULE, ...)`（需 `-DDEBUG_PRINT`）；失败输出应含完整实例路径与本地在途表摘要。
- 既有测试：`./build/bin/cpptlm_tests "[tlm_unit]"` 全量回归；横向门禁标签见 `AGENTS.md` §COMMANDS。

---

## 8. 常见陷阱（Do / Don't）

1. **别用 `add*Port`** —— 端口必须由 C++ 类型声明（推荐 `declarePacket{Target,Initiator}Port` helper）+ mirror 注册。
2. **别漏模式声明** —— 4 参 Initiator 构造已 `= delete`；用 `CanonicalTag{}`（推荐）或显式 `PacketDirection::Request/Response`。
3. **`send()` 后别再碰包** —— 它消费原包（副本发出、原包当场释放）。
4. **别用单标量存「最近 cmd」** —— 多 outstanding 乱序会错配；按 handle 存本地表（`saved_cmd`/`saved_block`）。
5. **逻辑转发要 `registerLogicEdge`** —— 漏登记 → 契约违约 + 跨层环检测漏边。
6. **别用 `on_assembled()` 的 `PortPair` 桥接父对外端口 ↔ 子端口** —— 用递归别名，或父设独立内部端口 + `tick()` 转发 + 登记逻辑边。
7. **别在派生类既用 inline `modules` 又自建装配二次 `instantiateAll`** —— B-6 禁令。
8. **Bundle 不越壳** —— `outputs`/`inputs` 不得指向 ChStream 端口；即使 `connections` 为空也会声明期硬错误。
9. **TlmUnit Packet 连接 `latency` 只能是 0** —— v1 零延迟边界。
10. **`drain*()` 出来的包记得释放** —— 未转发到对端就 `PacketPool::get().release(p)`；用 `PacketReleaseGuard` 防异常泄漏。
11. **多 bank 不要共享状态** —— 每实例独立成员；单 bank `reset` 只清子树本地状态（不动全局水位）。
12. **覆写 `do_reset` 要保全排空契约** —— 清端口入向队列 + `clearLocalTxns()`（可调基类 helper）。

---

## 9. 关联文件

| 文件 | 内容 |
|---|---|
| [`include/core/tlm_unit.hh`](../../include/core/tlm_unit.hh) | `TlmUnit` 基类：本地表 helper / 自发事务 / 守卫 / 蓝图 / `do_reset` / `tick` / 逻辑边 |
| [`include/core/tlm_unit_packet_port.hh`](../../include/core/tlm_unit_packet_port.hh) | `TlmUnitPacketPortInitiator/Target`（端口、模式、所有权） |
| [`include/core/tlm_unit_packet_guard.hh`](../../include/core/tlm_unit_packet_guard.hh) | `tlm_unit::PacketReleaseGuard` |
| [`include/core/tlm_unit_codec.hh`](../../include/core/tlm_unit_codec.hh) | 边界 codec（方向/身份/长度校验） |
| [`include/core/tlm_unit_error.hh`](../../include/core/tlm_unit_error.hh) | `TlmUnitBoundaryError` |
| [`include/core/tlm_unit_packet_shell.hh`](../../include/core/tlm_unit_packet_shell.hh) | 生产壳样板 `TlmUnitPacketShell`（Cache 参考实现） |
| [`examples/tlm_unit_modules/tlm_unit_typical_modules.hh`](../../examples/tlm_unit_modules/tlm_unit_typical_modules.hh) | 8 个参考模块（最有用的最小样板集合） |
| [`docs/guide/TLM_UNIT_EXAMPLES.md`](./TLM_UNIT_EXAMPLES.md) | 典型模块与端到端示例指南 |
| [`docs/architecture/20-tlm-unit-design-container-infrastructure.md`](../architecture/20-tlm-unit-design-container-infrastructure.md) | 契约真源（§3~§8） |
| [`docs/adr/ADR-X.25-tlm-unit-general-infrastructure.md`](../adr/ADR-X.25-tlm-unit-general-infrastructure.md) | 决策记录（V25-1~V25-18） |
