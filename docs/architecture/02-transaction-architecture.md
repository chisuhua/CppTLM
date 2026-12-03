# CppTLM 交易处理架构 v2.1

> **版本**: v2.1  
> **日期**: 2026-04-09  
> **状态**: ✅ 已批准  
> **关联**: 架构 v2.0, ADR-X.6/X.7/X.8

---

## 1. 架构愿景

**核心目标**: 在混合仿真系统中，提供灵活的事务追踪机制，支持粗粒度（整交易）和细粒度（分片）两种追踪模式，同时保持 TLM/RTL 模块的职责分离。

**设计原则**:
1. **模块层简化**: TLM 模块可选择性处理交易，RTL 模块只透传
2. **框架层增强**: TransactionTracker 统一追踪，粗/细粒度可配置
3. **Extension 机制**: 复用现有 TLM Extension，向后兼容
4. **分片支持**: 通过 `parent_id + fragment_id` 标识分片归属

---

## 2. 架构分层

```
┌─────────────────────────────────────────────────────────────┐
│  应用层：用户业务模块                                         │
│  ┌─────────────────┐  ┌─────────────────┐                   │
│  │  ChStreamModule │  │  RTLModule      │                   │
│  │  Base (TLM 模块)│  │  (简单透传)     │                   │
│  └─────────────────┘  └─────────────────┘                   │
├─────────────────────────────────────────────────────────────┤
│  框架层：统一追踪                                            │
│  ┌─────────────────────────────────────────────────────┐   │
│  │  TransactionTracker (单例)                           │   │
│  │  - 粗粒度追踪 (父交易)                               │   │
│  │  - 细粒度追踪 (分片)                                 │   │
│  │  - trace_log 导出                                    │   │
│  └─────────────────────────────────────────────────────┘   │
├─────────────────────────────────────────────────────────────┤
│  Extension 层：交易上下文                                    │
│  ┌─────────────────────────────────────────────────────┐   │
│  │  TransactionContextExt                               │   │
│  │  - transaction_id, parent_id                         │   │
│  │  - fragment_id, fragment_total                       │   │
│  │  - trace_log                                         │   │
│  └─────────────────────────────────────────────────────┘   │
├─────────────────────────────────────────────────────────────┤
│  Packet 层：现有机制                                         │
│  ┌─────────────────────────────────────────────────────┐   │
│  │  Packet + stream_id + original_req                   │   │
│  │  - 与 Extension 同步                                  │   │
│  └─────────────────────────────────────────────────────┘   │
└─────────────────────────────────────────────────────────────┘
```

---

## 3. 核心数据结构

### 3.1 TransactionContextExt

```cpp
// include/ext/transaction_context_ext.hh
#ifndef TRANSACTION_CONTEXT_EXT_HH
#define TRANSACTION_CONTEXT_EXT_HH

#include "tlm.h"
#include <vector>
#include <string>

// 追踪日志条目
struct TraceEntry {
    std::string module;
    uint64_t timestamp;
    uint64_t latency;
    std::string event;  // "hopped", "blocked", "hit", "miss", "completed"
};

// 交易上下文扩展
struct TransactionContextExt : public tlm::tlm_extension<TransactionContextExt> {
    // ========== 核心标识字段 ==========
    uint64_t transaction_id;      // 当前交易 ID（分片使用 sub_id）
    uint64_t parent_id;           // 父交易 ID（0 表示根交易）
    uint8_t  fragment_id;         // 分片序号（0~N-1）
    uint8_t  fragment_total;      // 总分片数（1 表示不分片）
    
    // ========== 调试字段（可选） ==========
    uint64_t create_timestamp;    // 创建时间戳
    std::string source_module;    // 源模块名称
    std::string type;             // "READ" / "WRITE" / "ATOMIC"
    uint8_t  priority;            // QoS 优先级（0-7）
    
    // ========== 追踪日志 ==========
    std::vector<TraceEntry> trace_log;
    
    // ========== TLM Extension 必需方法 ==========
    tlm_extension* clone() const override {
        return new TransactionContextExt(*this);
    }
    
    void copy_from(tlm_extension const& e) override {
        auto& ext = static_cast<const TransactionContextExt&>(e);
        transaction_id = ext.transaction_id;
        parent_id = ext.parent_id;
        fragment_id = ext.fragment_id;
        fragment_total = ext.fragment_total;
        create_timestamp = ext.create_timestamp;
        source_module = ext.source_module;
        type = ext.type;
        priority = ext.priority;
        trace_log = ext.trace_log;
    }
    
    // ========== 辅助方法 ==========
    void add_trace(const std::string& module, uint64_t timestamp, uint64_t latency, const std::string& event) {
        trace_log.push_back({module, timestamp, latency, event});
    }
    
    bool is_root() const { return parent_id == 0 && fragment_total == 1; }
    bool is_fragmented() const { return fragment_total > 1; }
    bool is_first_fragment() const { return fragment_id == 0; }
    bool is_last_fragment() const { return fragment_id == fragment_total - 1; }
    
    // 分组键（用于分片重组）
    uint64_t get_group_key() const {
        return parent_id != 0 ? parent_id : transaction_id;
    }
};

// ========== 便捷函数 ==========
inline TransactionContextExt* get_transaction_context(tlm_generic_payload* p) {
    TransactionContextExt* ext = nullptr;
    p->get_extension(ext);
    return ext;
}

inline void set_transaction_context(tlm_generic_payload* p, const TransactionContextExt& src) {
    TransactionContextExt* ext = new TransactionContextExt(src);
    p->set_extension(ext);
}

#endif // TRANSACTION_CONTEXT_EXT_HH
```

---

### 3.2 Packet 扩展

```cpp
// include/core/packet.hh (修订版片段)
class Packet {
    friend class PacketPool;
public:
    tlm::tlm_generic_payload* payload;
    uint64_t stream_id = 0;      // 与 transaction_id 同步
    uint64_t seq_num = 0;
    // ... 其他字段
    
    // ========== 便捷方法（整合 Extension） ==========
    uint64_t get_transaction_id() const {
        if (payload) {
            TransactionContextExt* ext = get_transaction_context(payload);
            if (ext) return ext->transaction_id;
        }
        return stream_id;  // 回退
    }
    
    void set_transaction_id(uint64_t tid) {
        stream_id = tid;  // 同步更新
        if (payload) {
            TransactionContextExt* ext = get_transaction_context(payload);
            if (ext) ext->transaction_id = tid;
        }
    }
    
    void add_trace(const std::string& module, uint64_t timestamp, uint64_t latency, const std::string& event) {
        if (payload) {
            TransactionContextExt* ext = get_transaction_context(payload);
            if (ext) ext->add_trace(module, timestamp, latency, event);
        }
    }
};
```

---

## 4. 模块层设计

### 4.1 模块类型分类

| 类型 | 行为 | 示例 | 当前载体 |
|------|------|------|---------|
| **透传型** | 透传交易，不修改 ID | CrossbarTLM | ChStream 端口透传 Bundle |
| **转换型** | 创建子交易，关联父交易 | （Legacy V2 `CacheV2`；**当前无生产实例**） | 框架层契约 `create_sub_transaction()`（`include/core/packet.hh`）—— **当前无生产宿主**（ChStream 路径走 Bundle，无 `Packet`），仅作契约 + 测试锚点 |
| **终止型** | 终止交易，发送响应 | MemoryTLM | ChStream 端口构建响应 |

### 4.2 TLM 模块基类与子事务

> **2026-12-01 更新**：Legacy V2 的 `TLMModule` 基类已移除（见 `ADR-X.19`）。当前 TLM 模块统一派生 `ChStreamModuleBase : SimObject`；其唯一的框架层交易能力 —— 子事务 TID 分配 —— 以自由函数形式保留在 `include/core/packet.hh`。

```cpp
// include/core/packet.hh
// C++17 inline 变量：跨 TU 唯一实例，起始 20000 避开用户 TID 空间
inline std::atomic<uint64_t> g_sub_tid{20000};

/// 创建子事务并登记父子关联；返回的子 TID 全局唯一
inline uint64_t create_sub_transaction(Packet* parent_pkt, Packet* child_pkt) {
    uint64_t tid = g_sub_tid.fetch_add(1);                  // 先取号，再判空
    if (!parent_pkt || !child_pkt) return tid;
    child_pkt->set_transaction_id(tid);                     // 级联写 ext 与 stream_id
    if (auto* ext = get_transaction_context(child_pkt->payload)) {
        ext->parent_id = parent_pkt->get_transaction_id();   // 命中只改 parent_id
    } else {
        create_transaction_context(child_pkt->payload, tid,
                                   parent_pkt->get_transaction_id(), 0, 1);
    }
    return tid;
}
```

`TransactionInfo` / `TransactionAction`（`include/core/sim_object.hh`）保留为交易动作分类的契约类型（`TransactionInfo` 当前无使用者，登记为已知孤儿 API）。

---

### 4.3 RTL 模块基类

```cpp
// include/core/rtl_module.hh
#ifndef RTL_MODULE_HH
#define RTL_MODULE_HH

#include "sim_object.hh"
#include "ch.hpp"
#include "chlib/stream.h"

// RTL 模块基类（简单透传）
template<typename ComponentT, typename ReqBundle, typename RespBundle>
class RTLModule : public SimObject {
protected:
    std::unique_ptr<ch::ch_device<ComponentT>> device_;
    SimplePort* req_port;
    SimplePort* resp_port;
    
public:
    RTLModule(const std::string& name) : SimObject(name) {
        device_ = std::make_unique<ch::ch_device<ComponentT>>();
        req_port = new SimplePort();
        resp_port = new SimplePort();
    }
    
    void tick() override {
        // Port → ch_stream → Component → ch_stream → Port
        // 透传 transaction_id 和 Extension
        // ... 实现见 ADR-X.8
    }
};

#endif // RTL_MODULE_HH
```

---

## 5. 框架层设计

### 5.1 TransactionTracker

```cpp
// include/framework/transaction_tracker.hh
#ifndef TRANSACTION_TRACKER_HH
#define TRANSACTION_TRACKER_HH

#include "../ext/transaction_context_ext.hh"
#include <map>
#include <vector>

struct TransactionRecord {
    uint64_t transaction_id;
    uint64_t parent_id;
    uint8_t fragment_id;
    uint8_t fragment_total;
    std::string source_module;
    std::string type;
    uint64_t create_timestamp;
    uint64_t complete_timestamp;
    std::vector<std::pair<std::string, uint64_t>> hop_log;
    bool is_complete = false;
};

class TransactionTracker {
private:
    std::map<uint64_t, TransactionRecord> transactions_;
    std::map<uint64_t, std::vector<uint64_t>> parent_child_map_;
    uint64_t global_timestamp_ = 0;
    bool enable_coarse_grained_ = true;
    bool enable_fine_grained_ = true;
    
    TransactionTracker() = default;
    
public:
    static TransactionTracker& instance() {
        static TransactionTracker tracker;
        return tracker;
    }
    
    void initialize(const std::string& export_path = "");
    uint64_t create_transaction(tlm_generic_payload* payload, const std::string& source, const std::string& type);
    void record_hop(uint64_t tid, const std::string& module, uint64_t latency, const std::string& event);
    void complete_transaction(uint64_t tid);
    void link_transactions(uint64_t parent_id, uint64_t child_id);
    void set_fragment_info(uint64_t tid, uint8_t fragment_id, uint8_t fragment_total);
    
    const TransactionRecord* get_transaction(uint64_t tid) const;
    std::vector<uint64_t> get_children(uint64_t parent_id) const;
    std::vector<uint64_t> get_active_transactions() const;
    
    void advance_time(uint64_t delta);
    uint64_t get_current_time() const;
    
    void enable_coarse_grained(bool enable);
    void enable_fine_grained(bool enable);
};

#endif // TRANSACTION_TRACKER_HH
```

---

## 6. 完整示例代码

### 6.1 场景 1：简单读请求（无分片）

```cpp
// 1. CPU 创建交易
Packet* req = PacketPool::get().acquire();
req->payload = new tlm_generic_payload();
req->type = PKT_REQ;
req->cmd = CMD_READ;
req->payload->set_address(0x1000);

// 设置交易 ID
uint64_t tid = TransactionTracker::instance().create_transaction(
    req->payload, "cpu_0", "READ");
req->set_transaction_id(tid);

// 发送请求
cpu_port->sendReq(req);

// 2. Crossbar 透传（ChStream 端口原样转发 Bundle，不修改 tid）
// 框架层记录：record_hop(tid, "crossbar", 1, "hopped")

// 3. Memory 终止
// MemoryTLM 构建响应时透传 tid
// 框架层记录：complete_transaction(tid)
```

---

### 6.2 场景 2：Cache Miss 创建子交易

> ⚠️ **当前无生产宿主**：现行 `CacheTLM : ChStreamModuleBase` 走 Bundle 路径（链路里没有 `Packet`）。以下示例演示**框架层契约** `create_sub_transaction()` 的用法，调用方目前只有测试锚点（Fix1/Fix3）。

```cpp
// 1. CPU 发送请求
Packet* parent_req = PacketPool::get().acquire();
uint64_t parent_tid = TransactionTracker::instance().create_transaction(
    parent_req->payload, "cpu_0", "READ");
parent_req->set_transaction_id(parent_tid);

// 2. Cache Miss，创建子交易
Packet* child_req = PacketPool::get().acquire();
child_req->payload = parent_req->payload;

// 自由函数：分配全局唯一子 TID + 登记 parent_id 关联
uint64_t child_tid = create_sub_transaction(parent_req, child_req);

// 3. 框架层链接父子交易
TransactionTracker::instance().link_transactions(parent_tid, child_tid);

// 4. 子交易完成后，Cache 发送响应给 CPU
Packet* resp = PacketPool::get().acquire();
resp->set_transaction_id(parent_tid);  // 响应使用父交易 ID
```

---

### 6.3 场景 3：多拍分片交易

```cpp
// 1. CPU 创建 4 个分片
const int NUM_FRAGMENTS = 4;
for (int i = 0; i < NUM_FRAGMENTS; i++) {
    Packet* frag = PacketPool::get().acquire();
    frag->payload = new tlm_generic_payload();
    frag->type = PKT_REQ;
    
    uint64_t fragment_tid = TransactionTracker::instance().create_transaction(
        frag->payload, "cpu_0", "WRITE");
    
    // 设置分片信息
    if (TransactionContextExt* ext = get_transaction_context(frag->payload)) {
        ext->parent_id = 100;  // 父交易 ID
        ext->fragment_id = i;
        ext->fragment_total = NUM_FRAGMENTS;
    }
    
    frag->set_transaction_id(fragment_tid);
    cpu_port->sendReq(frag);
}

// 2. Crossbar 透传（每个分片独立记录）
// 框架层：record_hop(fragment_tid, "crossbar", 1, "fragment_hopped")
// 同时记录父交易：record_hop(100, "crossbar", 1, "parent_fragment_hopped")

// 3. 分片标识（parent_id / fragment_id / fragment_total）：
//    （Packet 路径）由 TransactionContextExt 携带；（ChStream 生产路径）由 Bundle 字段承载；
//    FragmentMapper 只做 Packet↔Beat 转写；TLM 侧无事务分片重组
// 4. 框架层追踪（TransactionTracker）目前仅有骨架、未接入生产链路
```

> **分片元数据的真实通路（2026-12-01 补充 · 与 `TLMModule` 无关）**
>
> TLM 侧**没有事务分片（`parent_id` / `fragment_id` 语义）重组器**。生产链路分三层：
> 1. **标识字段由 Bundle 承载**（跨 ChStream 链路）：`CacheReqBundle` / `CacheRespBundle` 的 `parent_id` / `fragment_id` / `fragment_total`（`include/bundles/cache_bundles_tlm.hh:40-42, 87-89`），响应侧另有显式 `first` / `last`。⚠️ **字段就位但无「>1 值」产出方**：四参分片构造器（`:54-57`）全仓零调用；`HybridCacheWrapper` 的写入是**转发回读值**，生产路径恒 `fragment_total=1`。
> 2. **`FragmentMapper` 只做格式转写**（`Packet` + `TransactionContextExt` ↔ RTL Beat），**不含聚合状态**：`include/rtl/fragment_mapper.hh` 的 `serialize_req()` / `serialize_beat_at()` / `write_resp()` 全部 `static`、类内零数据成员。
> 3. **唯一调用方 = `HybridCacheWrapper`**（`src/rtl/hybrid_cache_wrapper.cc:60-94, 124-133`），走**单拍**路径（`serialize_beat_at(pending_tx_, 0)`）；⚠️ 仅 `BUILD_RTL=ON` 编译（**默认 OFF**，`CMakeLists.txt`），且当前无 config 装配。
>
> ⚠️ **另一层语义不要混淆**：NoC flit 级 packet 重组在 `NICTLM::reassemble`（`src/tlm/nic_tlm.cc:151-205`，默认构建的 mesh 拓扑在用），以 flit 聚合，**不读** `fragment_*` 字段。
>
> ⚠️ **框架层追踪目前是骨架**：`TransactionTracker`（`include/framework/transaction_tracker.hh`）在 `src/` **零调用**（仅测试/示例），`record_hop()` 不读 `enable_fine_grained_`，`ADR-X.8` §6 的 `fragment_hop_log` 草图未实现。
>
> ⇒ **标识与透传语义有效；事务分片的多拍聚合在本仓无统一实现**。权威字段仍在 `TransactionContextExt`（`include/ext/transaction_context_ext.hh:22-26, 54-58`）。

---

### 6.4 场景 4：RTL 模块透传

```cpp
// RTL 模块不处理交易上下文，只透传 ch_stream 数据

// 1. 请求路径：Port → ch_stream → Component
void tick() override {
    Packet* req_pkt;
    if (req_port->recv(req_pkt)) {
        // 解码为 Bundle
        ReqBundle bundle = decode_req(req_pkt);
        
        // 驱动 Component
        io().req_in.payload = bundle;
        io().req_in.valid = true;
    }
    
    device_->tick();
    
    // 2. 响应路径：Component → ch_stream → Port
    if (io().resp_out.valid) {
        RespBundle resp_bundle = io().resp_out.payload;
        
        Packet* resp_pkt = encode_resp(resp_bundle);
        
        // ✅ 透传 transaction_id
        resp_pkt->set_transaction_id(req_pkt->get_transaction_id());
        
        // ✅ 透传 Extension
        if (TransactionContextExt* req_ext = get_transaction_context(req_pkt->payload)) {
            TransactionContextExt* resp_ext = new TransactionContextExt(*req_ext);
            resp_pkt->payload->set_extension(resp_ext);
        }
        
        resp_port->send(resp_pkt);
    }
}
```

---

## 7. 配置与使用

### 7.1 启用交易追踪

```cpp
// main.cpp
int sc_main() {
    // 初始化 TransactionTracker
    TransactionTracker::instance().initialize("trace_log.csv");
    
    // 配置追踪粒度
    TransactionTracker::instance().enable_coarse_grained(true);  // 父交易追踪
    TransactionTracker::instance().enable_fine_grained(true);    // 分片追踪
    
    // 创建模块
    auto* cpu = new CPUSim("cpu", eq);
    auto* crossbar = new CrossbarTLMV2("crossbar", eq);
    auto* cache = new CacheV2("cache", eq);
    auto* memory = new MemoryTLMV2("memory", eq);
    
    // 运行仿真
    eq.run(100000);
    
    return 0;
}
```

### 7.2 导出格式

```csv
# trace_log.csv
transaction_id,parent_id,source_module,type,create_time,complete_time,hop_log
100,0,cpu_0,READ,0,150,"crossbar:1,memory:100"
201,200,cpu_0,WRITE,10,200,"crossbar:1,cache:50,memory:100"
202,200,cpu_0,WRITE,10,200,"crossbar:1,cache:50,memory:100"
```

---

## 8. 架构优势

| 特性 | 传统方案 | 本方案 |
|------|---------|--------|
| **模块复杂度** | 所有模块处理交易 | TLM 智能，RTL 简单 |
| **分片支持** | 无/手动 | `parent_id` / `fragment_id` **标识**（Bundle 字段承载、`FragmentMapper` 转写）+ 框架层追踪**骨架**（`src/` 未接线）；TLM 侧**无事务分片重组实现**，`NICTLM` 的 flit 重组属另一层语义 |
| **追踪粒度** | 固定 | 粗/细可配置 |
| **向后兼容** | - | ✅ 复用现有 Packet/Extension |
| **性能开销** | 高 | 低（可选启用） |

---

## 9. 相关文档

| 文档 | 位置 |
|------|------|
| 架构 v2.0 | `../archive/architecture/01-hybrid-architecture-v2-archived-2026-10.md` (v2.0, 2026-10-19 归档, supersede by v2.1.10) |
| ADR-X.6 整合方案 | `../adr/ADR-X.6-transaction-integration.md` |
| ADR-X.7 交易处理 | `../adr/ADR-X.7-transaction-handling.md` |
| ADR-X.8 分片处理 | `../adr/ADR-X.8-fragment-handling.md` |
| 示例代码 | `../architecture/examples/` |

---

## 10. 演进方向：TlmUnit 事务层内核（Phase 1 契约层已实施 / 生产未接线）

> ✅ **Phase 1 契约层已实施 / 生产未接线**（change `cpptlm-tlm-unit-kernel`，2026-12-02）：`TlmUnit` 基类 + 唯一线上投影 `TxnBlock`（`include/core/txn_block.hh`）+ 唯一真源 `TransactionTracker`（`include/framework/transaction_tracker.hh`）+ 边界 codec（`include/core/tlm_unit_codec.hh`）已落地；**尚未注册 ModuleFactory、尚无生产装配**，codec/账本主要由测试覆盖。`TransactionContextExt`/`TransactionInfo` 的**身份职责已退役**，`Cache*Bundle` 身份字段按 `TxnBlock` 映射表改版。P2~P6（聚合/`TxnBoundary`/时间层/试点迁移/容器迁移）仍为规划。决策源 = `docs/adr/ADR-X.20-tlm-unit-transaction-kernel.md`（**Accepted**，2026-12-02 修订版）；详细架构 = `15-tlm-unit-architecture.md`。

当前实现有两个边界事实会限制交易语义：

- **ChStream 边界双向丢事务元数据**：出向 `OutputStreamAdapter::send` 新建 Packet、只序列化 Bundle，不携带 `TransactionContextExt`（`include/framework/stream_adapter.hh:136-162`）；入向 `ChStreamTargetPort::recvReq` 处理完立即回收 Packet（`include/core/chstream_port.hh:67-73`）。
- **时间层无确定性基础**：`EventQueue` 只按 `fire_time` 排序且不回收 `Event`（`include/core/event_queue.hh:37-57`）；`DGpuBoard` 与 `main.cpp` 各持一个 `EventQueue`。

此外，当前实现曾存在**多套并行的事务身份载体**（`TransactionContextExt` / `TransactionInfo` / `TransactionTracker` / 6 族 Bundle 字段 / `Packet::stream_id`），且**同一组 4 个字段被复制到 3 个结构** ⇒ `TlmUnit` 已将其**收敛为「唯一真源 + 唯一线上投影」**（全局 `TransactionTracker` + POD `TxnBlock`，Phase 1 契约层），详见 `15-tlm-unit-architecture.md` §4。

> ⚠️ 初版草案中的两个分立身份/载荷 extension **已退役**（D2/D4 合并为唯一 `TxnBlock`，从未落盘）。

规划中的 `TlmUnit` 以「**Packet 外部边界 + Bundle 内部实现 + 全局事务账本 + 分层时序**」解决上述限制（详见 `15-tlm-unit-architecture.md`）。

---

**版本**: v1.1（§10 演进方向 2026-12-02 追加）  
**创建日期**: 2026-04-09  
**状态**: 📋 待确认（§10 的 **Phase 1 契约层已实施 / 生产未接线**；P2~P6 为规划中）
