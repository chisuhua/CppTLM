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
// 作者: CppTLM Team
// 日期: 2026-12-02
#ifndef CORE_TLM_UNIT_HH
#define CORE_TLM_UNIT_HH

#include "core/sim_module.hh"
#include "core/tlm_unit_codec.hh"
#include <memory>
#include <string>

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

    /// 装配后钩子（ADR-X.22 D2）：本层 factory 装配完成后每层各调一次。
    /// 基类默认无操作；子类负责本层接线（幂等由子类保证）。
    /// ⛔ 不复用 init() / incorporate_parent 承担本职责。
    virtual void on_assembled() {}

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
