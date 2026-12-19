// include/core/tlm_unit.hh
// TlmUnit —— 事务边界单元（ADR-X.20 D1）
//
// 设计意图:
//   - 容器与节点**统一**：既是容器（递归子 TlmUnit / ChStream 叶子），也是节点
//   - tick() **非 final** ⇒ TlmUnit 自身子类保留逃生门
//     （PcieEndpointIP 仍派生 SimModule，其 INV-3 定序不受影响）
//   - 叶子 = SimModule 壳：内部组合一个 ChStreamModuleBase 叶子（Bundle 只到壳内），
//     或纯 SimObject 的 Packet 叶子
//   - 外部只暴露 Packet 端口；Bundle 不出 TlmUnit
//   - 边界解码在单元入口处直接调用（不依赖 EventQueue::run() 包裹，见 design.md §5）
//
// ── B-6 禁令（可 grep；ADR-X.22 V22-22 / change cpptlm-tlm-unit-json-assembly）──
//
// ⛔ **TlmUnit 派生类不得在自身装配路径中二次调用 `instantiateAll`**（自建装配）。
//    基类 `SimModule::simulate_instantiate` 已负责装配 inline `modules`（子命名空间）；
//    派生类若**同时**使用基类 inline `modules` 又自建装配并二次 `instantiateAll`
//    ⇒ 同一批实例被装配两次 ⇒ 端口 / pair 重复绑定 ⇒ 半装配。
//    ✅ **合法**：只用基类 inline `modules`（本契约路径）；或只用自建装配
//    （⛔ 此时**不得**在 JSON 条目里声明 inline `modules`）。
//    ⛔ 禁的是「**两者同时用**」，⛔ **不得一刀切**拒绝 inline `modules`
//    （合法用法普遍存在 —— 既有 7 处 module entry 用内嵌 `connections` / `modules`）。
//
// 作者: CppTLM Team
// 日期: 2026-12-02
#ifndef CORE_TLM_UNIT_HH
#define CORE_TLM_UNIT_HH

#include "core/sim_module.hh"
#include "core/tlm_unit_codec.hh"
#include <memory>
#include <string>
#include <vector>

/// 事务边界单元（外部 Packet 端口 + 内部 Bundle 实现）
class TlmUnit : public SimModule {
public:
    explicit TlmUnit(const std::string& n, EventQueue* eq) : SimModule(n, eq) {}

    /// 递归子模块后调用 on_tick()。
    /// ⚠️ **非 final** —— 供 TlmUnit 自身子类覆写（逃生门）。
    void tick() override {
        for (const auto& kv : internal_factory->getAllInstances()) {
            if (kv.second) kv.second->tick();
        }
        on_tick();
    }

    /// 装配路径（同名单元不失效；A-18③）
    std::string unitName() const {
        std::string path = getName();
        for (SimObject* p = get_parent(); p != nullptr; p = p->get_parent()) {
            path = p->getName() + "." + path;
        }
        return path;
    }

    /// on_tick() 调用计数（测试探针；A-2/A-18）
    int onTickCalls() const { return on_tick_calls_; }

    /// ADR-X.25 D25-4：C++ 逻辑转发边登记（in_port→out_port；Request 桶，Response 反向自动派生）
    /// 模块在 on_assembled()/构造期调用；根级全树环检测纳入该边（不登记属契约违约）。
    struct LogicEdge {
        SimplePort* in_port = nullptr;
        SimplePort* out_port = nullptr;
    };
    void registerLogicEdge(SimplePort* in_port, SimplePort* out_port) {
        logic_edges_.push_back({in_port, out_port});
    }
    const std::vector<LogicEdge>& logicEdges() const { return logic_edges_; }
    void clearLogicEdges() { logic_edges_.clear(); }

    /// 装配后钩子（ADR-X.22 D2）：本层 factory 装配完成后每层各调一次。
    /// 基类默认无操作；子类负责本层接线（幂等由子类保证）。
    /// ⛔ 不复用 init() / incorporate_parent 承担本职责。
    virtual void on_assembled() {}

    /// 交出钩子自建的 pair（ADR-X.22 V22-19「钩子所建 pair 已入图」）
    ///
    /// 动机：壳在 `on_assembled()` 里建的 `PortPair` 若不进 factory 的 `port_pairs_`
    /// ⇒ 装配期环检测图看不见 ⇒ 壳内接线形成的环漏检。
    /// ⇒ 由**调用钩子的 factory** 在钩子之后统一收集并采纳 ⇒ 图与所有权同时归位。
    ///
    /// ⚠️ 所有权随移交转移（`out` 拿到后，壳**不得**再持有）。
    /// ⚠️ 基类默认无（不建 pair）；派生类覆写以移交。
    virtual void collectExternalPairs(std::vector<std::unique_ptr<PortPair>>& /*out*/) {}

    /// PoC 外部边界探针（测试替身覆写；生产装配走 JSON `instantiateAll`，本 change 未接线）
    virtual int sendRequest(Packet* pkt) { (void)pkt; return 0; }
    virtual const Packet* lastResponse() const { return nullptr; }
    virtual uint64_t lastIssuedHandle() const { return 0; }
    virtual tlm_unit::InboundMode inboundMode() const { return tlm_unit::InboundMode::strict; }

#ifdef CPPTLM_TESTING
    /// 组合一个 ChStream 叶子（Bundle 只到壳内）—— **仅测试构建**
    void attachChStreamLeaf(std::unique_ptr<SimObject> leaf);
#endif

protected:
    /// 单元自身行为钩子（基类只计数；子类可覆写）
    virtual void on_tick() { ++on_tick_calls_; }

private:
    int on_tick_calls_ = 0;
    std::vector<LogicEdge> logic_edges_;
};

#ifdef CPPTLM_TESTING
inline void TlmUnit::attachChStreamLeaf(std::unique_ptr<SimObject> leaf) {
    if (leaf) {
        std::string leaf_name = leaf->getName();
        internal_factory->addInstanceForTesting(leaf_name, std::move(leaf));
    }
}
#endif

#endif  // CORE_TLM_UNIT_HH
