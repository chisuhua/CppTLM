// include/poc/poc_topology.hh
// PoC 拓扑 —— 3 单元手工接线器（真实 PortPair / MasterPort / SlavePort / StreamAdapter）
//
// 功能描述：把发起端 / 透传端 / 接收端接成一条**有向无环**的链
//           （请求向下、响应向上 —— `ADR-X.18` B-1 的无环纪律）
// 作者：CppTLM Team
// 日期：2026-12-04
//
// ⚠️ **无环纪律**（`ADR-X.18` B-1 / V-14 过渡纪律）：Packet 平面自 **M1** 起为
//    **注册投递**（`recvReq` ⇒ **入队**；单元在 `tick()` 开头 drain）——
//    ⛔ 不再是「同步直调」⇒ 成环**不**再是无界递归，而是**队列增长 / livelock**
//    （`ADR-X.18` F-11 / B-1 / R2 的**后果描述**已随之更新，见其 `## Status Update`）。
//    本拓扑的出向图 = {A→M, M→C, C→M, M→A} ⇒ 请求方向 {A→M→C}、响应方向 {C→M→A}
//    ⇒ **有向无环**（请求与响应各自单向，不构成回路）。
//    ⚠️ 环检测**义务**不变：`ADR-X.21` D4「投递同步 / 处理延后」口径保持
//    （投递仍在同一 `send` 调用内完成；延后的是**处理**）。
#ifndef POC_POC_TOPOLOGY_HH
#define POC_POC_TOPOLOGY_HH

#include "core/event_queue.hh"
#include "core/simple_port.hh"
#include "poc/poc_units.hh"
#include <memory>
#include <stdexcept>
#include <string>
#include <vector>

namespace poc {

/**
 * @brief 端口二次绑定守卫（`P-4.5` · **PoC 本地接线守卫**）
 *
 * ⚠️ `PortPair` 构造**无条件** bind ⇒ 二次连接会**静默覆盖**既有 PortPair
 *    （`ADR-X.15` 决策 2b + `include/core/simple_port.hh:46-49`）。
 *    核心 `isBound()` 守卫只在 Step 7c ⇒ PoC 手工接线**绕过**它 ⇒ 本守卫自带的。
 *
 * ⚠️ **与 gem5 的有意分歧**：gem5 `Port::bind` **允许**覆盖并静默解绑旧对端
 *    （`src/sim/port.test.cc:107-127` 的 `OverwriteConnection` 正是断言这个行为）
 *    ⇒ 我们把二次绑定判为**错误** ⇒ ⛔ 实施者不得拿 gem5 当「可以覆盖」的依据。
 *
 * ⚠️ **所有权（2026-12-06 ASan 修）**：`PortPair` 是**连接登记对象**（2 个指针），
 *    **不拥有**端口 ⇒ 必须在端口之后销毁 ⇒ 由调用方通过 `owner` 持有
 *    （照抄框架侧惯例：`module_factory.hh:47` 的
 *    `std::vector<std::unique_ptr<PortPair>> port_pairs_`）。
 *    ⛔ 此前用 `new PortPair(...)` 且**从不 delete** ⇒ 每条绑定泄漏 16 字节
 *    （ASan 实测：整个 `[tlm_unit][poc]` 标签组 336 处 / 5376 字节）。
 *    ⇒ `owner` **必填**（⛔ 无默认值）⇒ 编译期保证每条绑定都有归属。
 */
inline PortPair* bind_pair_once(SimplePort* a, SimplePort* b, const std::string& what,
                                std::vector<std::unique_ptr<PortPair>>* owner) {
    if (!owner) {
        throw std::runtime_error("bind_pair_once 缺少 PortPair 归属（owner 必填）：" + what);
    }
    if (a->isBound() || b->isBound()) {
        throw std::runtime_error("端口二次绑定（PoC 本地守卫）：" + what);
    }
    auto pp = std::make_unique<PortPair>(a, b);
    PortPair* raw = pp.get();
    owner->push_back(std::move(pp));
    return raw;
}

/**
 * @brief 3 单元拓扑（手工接线）
 *
 * - 形态 A：发起(A) → 透传(M) → 接收(C)，三者均为**壳包 ChStream 叶子**
 * - 形态 B：把透传端换成 `PocPacketUnit`（**不含** ChStream 叶子）
 * - 形态 C：裸壳父子层级（冒烟层）
 */
class PocTopology {
public:
    explicit PocTopology(EventQueue* eq) : eq_(eq) {}

    /// 形态 A：3 单元链（实现见 `src/poc/poc_topology.cc`）
    ///
    /// @param bind_mid_link=false ⇒ **故意不绑** `M.req_out ⇄ C.req_in`
    ///        （`P-4.4` 链路断开 / `P-3.5` send 失败释放槽的反向构造）
    void build_form_a(bool bind_mid_link = true);
    /// 补上 `M.req_out ⇄ C.req_in`（`P-3.5`：send 失败后修复链路再跑第二笔）
    void repair_mid_link();
    /// 仅 A ⇄ C 的**隔离对**（无 M；`P-3.5` / `P-3.6` / `P-4.4` 的 send 失败构造）
    ///
    /// @param bind=true ⇒ 正常绑定；false ⇒ **两条都不绑**（A 的出向 send 必失败）
    void build_isolated_pair(bool bind = true);
    /// 补上隔离对的两条链路（`P-3.5`：失败后修复再跑第二笔）
    void repair_isolated_pair();
    /// 形态 B：透传端换成 `PocPacketUnit`（**不含** ChStream 叶子）
    void build_form_b();
    /// 多入一出汇聚（P-6.2）：透传端带 **2 个外部入向端口**共享同一下游
    void build_multi_inbound();
    /// 形态 C：裸壳父子层级（1 父 + 3 子）
    void build_form_c();
    /// 推进 n 拍（顺序：发起 → 透传 → 接收；⛔ 不断言精确周期数）
    void tick(int n);

    PocTrafficGenUnit* traffic_gen() { return traffic_gen_.get(); }
    /// 第二个发起源（仅多入一出汇聚场景）
    PocTrafficGenUnit* traffic_gen2() { return traffic_gen2_.get(); }
    PocPassthroughUnit* passthrough() { return passthrough_.get(); }
    PocPacketUnit* packet_unit() { return packet_unit_.get(); }
    PocMemoryUnit* memory() { return memory_.get(); }
    PocBareUnit* bare_parent() { return bare_parent_.get(); }
    const std::vector<std::unique_ptr<PocBareUnit>>& bare_units() const { return bare_; }

private:
    EventQueue* eq_ = nullptr;
    // ⚠️ **成员声明顺序 ⇒ 析构顺序相反**：`pairs_` **最先声明** ⇒ **最后析构**
    //    ⇒ `PortPair`（连接登记对象）**晚于**它所绑定的端口销毁 ⇒ 端口的
    //    `pair` 裸指针在其存活期内始终有效（框架侧同惯例：
    //    `module_factory.hh:47` 的 `port_pairs_` 亦先于实例表声明）。
    std::vector<std::unique_ptr<PortPair>> pairs_;
    // ⚠️ `bare_` 先于 `bare_parent_` 声明 ⇒ 父壳先析构、子壳后析构（父的 children_ 不会悬垂）。
    std::vector<std::unique_ptr<PocBareUnit>> bare_;
    std::unique_ptr<PocBareUnit> bare_parent_;
    std::unique_ptr<PocTrafficGenUnit> traffic_gen_;
    std::unique_ptr<PocTrafficGenUnit> traffic_gen2_;
    std::unique_ptr<PocPassthroughUnit> passthrough_;
    std::unique_ptr<PocPacketUnit> packet_unit_;
    std::unique_ptr<PocMemoryUnit> memory_;
};

}  // namespace poc

#endif  // POC_POC_TOPOLOGY_HH
