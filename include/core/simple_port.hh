// include/simple_port.hh
#ifndef SIMPLE_PORT_HH
#define SIMPLE_PORT_HH

#include "packet.hh"
#include <stdexcept>
#include <string>

class PortPair;
class TopologyDumper;
class SimObject;

/// 绑定来源（ADR-X.22 D3b：绑定来源 MUST **可判定** —— ⛔ 不得用 `isBound()` 单布尔承载）
///
/// 设计意图：`isBound()` 只答「有没有被绑」，**不答「谁绑的」** ⇒ 无法区分
/// 「壳自接（`on_assembled()` 内接）」与「外层双写（exposed 路径再绑）」⇒ 正是 D3b
/// 要求补齐的判别力。
enum class BindSource {
    kNone = 0,          ///< 未绑定 / 来源未标注
    kInnerAssembly,     ///< 内层 L3（父 inline `connections`，child↔child）
    kOuterExposed,      ///< 外层 L2 + 外层 `connections`（exposed 路径）
    kShellHook,         ///< 壳 `on_assembled()` 内的绑定
    kTopLevelAssembly,  ///< 顶层装配路径（Step 6 / Step 7b 的接线）
    kManual,            ///< 手写 C++ 接线（cache_tlm / crossbar_tlm / poc）
};

/// 绑定来源的可读名（诊断消息用；⛔ 不参与任何判定逻辑）
inline const char* bind_source_name(BindSource s) {
    switch (s) {
        case BindSource::kNone: return "none";
        case BindSource::kInnerAssembly: return "inner-assembly";
        case BindSource::kOuterExposed: return "outer-exposed";
        case BindSource::kShellHook: return "shell-hook";
        case BindSource::kTopLevelAssembly: return "top-level-assembly";
        case BindSource::kManual: return "manual";
    }
    return "unknown";
}

// 基础端口类：支持 send/recv
class SimplePort {
protected:
    PortPair* pair = nullptr;
    int my_side;
    int delay_cycles = 0; // wires delay
    BindSource bind_source_ = BindSource::kNone;

public:
    /// 作用域化 bind guard 开关（**线程局部**）—— 由 `ModuleFactory` 仅在
    /// **壳钩子执行期间**开/关；开启期间 `PortPair` 撞已绑定端口 ⇒ 抛错。
    ///
    /// ⚠️ 为何需要：`PortPair` 构造**无条件** bind ⇒ 壳钩子若重绑一个已被外层
    /// exposed 绑定的端口 ⇒ **静默覆盖**（D3b 的「反向冲突」缺口）；
    /// 而作用域化 ⇒ 装配器其它路径**逐字节等价**于现状。
    static inline thread_local bool s_bind_guard = false;

    virtual void bind(PortPair* p, int side) {
        pair = p;
        my_side = side;
    }

    // 发送数据包
    virtual bool send(Packet* pkt);

    // 接收数据包（纯虚，由子类实现）
    virtual bool recv(Packet* pkt) = 0;
    virtual SimObject* getOwner() = 0;

    void setDelay(int d) { delay_cycles = d; }
    int getDelay() {return delay_cycles; }

    // ⚠️ 是否已被 PortPair 绑定 —— per ADR-X.15 决策 2b:
    // `PortPair` 构造**无条件** bind(simple_port.hh:46-49) ⇒ 对同一端口二次连接会
    // **静默覆盖**既有 PortPair(flit 被劫持且零报错)。建 pair 前 MUST 先校验本项。
    bool isBound() const { return pair != nullptr; }

    // ── 绑定来源可判定（ADR-X.22 D3b）──
    BindSource bindSource() const { return bind_source_; }
    void setBindSource(BindSource s) { bind_source_ = s; }

    /// 对端端口（未绑定 ⇒ nullptr）—— D3b 判定「同一 link 双写」vs「同一端口异 peer」用
    /// ⚠️ 定义在 `PortPair` 之后（此处 `PortPair` 尚不完整）
    SimplePort* boundPeer() const;

    virtual ~SimplePort() = default;

friend class TopologyDumper;
};

// 双向连接对
class PortPair {
public:
    SimplePort* side_a;
    SimplePort* side_b;

    PortPair(SimplePort* a, SimplePort* b, BindSource src = BindSource::kNone) : side_a(a), side_b(b) {
        // ⚠️ 作用域化 bind guard（ADR-X.22 D3b「反向冲突」）：
        //    仅在**壳钩子执行期间**生效 ⇒ 钩子撞已绑定端口 ⇒ 抛错（被 Step 9 的
        //    `try/catch` 吞并 ⇒ 装配失败 + stderr 含壳名/组件名）。
        //    开关关闭时本 ctor 行为与现状**逐字节等价**（既有 12 处构造点零影响）。
        if (SimplePort::s_bind_guard && ((a && a->isBound()) || (b && b->isBound()))) {
            // ⚠️ 消息带**既有绑定的来源**（ADR-X.22 D3b：来源 MUST 可判定 ⇒ ⛔ 不得只说「已绑定」）
            SimplePort* bound = (a && a->isBound()) ? a : b;
            throw std::runtime_error(
                std::string("PortPair 创建时端口已被绑定（既有绑定 source=") +
                bind_source_name(bound->bindSource()) + "）");
        }
        side_a->bind(this, 0);
        side_b->bind(this, 1);
        side_a->setBindSource(src);
        side_b->setBindSource(src);
    }
};

inline bool SimplePort::send(Packet* pkt) {
    if (pair) {
        SimplePort* other = (my_side == 0) ? pair->side_b : pair->side_a;
        return other->recv(pkt);
    }
    return false;
}

/// 对端端口（`PortPair` 完整定义之后）
inline SimplePort* SimplePort::boundPeer() const {
    if (!pair) return nullptr;
    return (my_side == 0) ? pair->side_b : pair->side_a;
}


#endif // SIMPLE_PORT_HH
