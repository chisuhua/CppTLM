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

#include "core/module_factory.hh"
#include "core/param_errors.hh"
#include "core/sim_module.hh"
#include "core/tlm_unit_codec.hh"
#include "core/tlm_unit_packet_port.hh"
#include "utils/blueprint_contract.hh"
#include <algorithm>
#include <functional>
#include <memory>
#include <set>
#include <string>
#include <unordered_map>
#include <utility>
#include <vector>

/// 事务边界单元（外部 Packet 端口 + 内部 Bundle 实现）
class TlmUnit : public SimModule {
public:
    explicit TlmUnit(const std::string& n, EventQueue* eq) : SimModule(n, eq) {}

    /// 递归子模块后调用 on_tick()（ADR-X.25 D25-3：按完整实例路径字典序稳定顺序）。
    /// ⚠️ **非 final** —— 供 TlmUnit 自身子类覆写（逃生门）。
    void tick() override {
        std::vector<std::pair<std::string, SimObject*>> ordered;
        for (const auto& kv : internal_factory->getAllInstances()) {
            if (kv.second) ordered.emplace_back(kv.first, kv.second.get());
        }
        std::sort(ordered.begin(), ordered.end(),
                  [](const auto& a, const auto& b) { return a.first < b.first; });
        for (const auto& kv : ordered) {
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

    // ── ADR-X.25 D25-3：本地事务运行时表（投递/完成上下文；⛔ 非第二身份真源）──
    struct LocalTxn {
        tlm_unit::TxnBlock saved_block{};
        CmdType saved_cmd = CMD_INVALID;
        SimplePort* reply_route = nullptr;
        uint64_t completion_ctx = 0;   // 自发事务内部完成上下文 token
        bool active = true;            // false = completed 墓碑（至 reset）
    };
    LocalTxn* findLocalTxn(uint64_t handle) {
        auto it = local_txns_.find(handle);
        return it == local_txns_.end() ? nullptr : &it->second;
    }
    const LocalTxn* findLocalTxn(uint64_t handle) const {
        auto it = local_txns_.find(handle);
        return it == local_txns_.end() ? nullptr : &it->second;
    }
    bool hasActiveLocalTxn(uint64_t handle) const {
        auto* e = findLocalTxn(handle);
        return e != nullptr && e->active;
    }
    bool isLocalCompleted(uint64_t handle) const {
        auto* e = findLocalTxn(handle);
        return e != nullptr && !e->active;
    }
    /// 登记本地 active 条目；同 handle 已有 active ⇒ fail-loud；同 handle completed ⇒ 重复 fail-loud
    void beginLocalTxn(const tlm_unit::TxnBlock& block, CmdType cmd,
                       SimplePort* reply_route = nullptr, uint64_t completion_ctx = 0) {
        if (block.handle == tlm_unit::kInvalidHandle)
            throw TlmUnitBoundaryError(unitName(), "本地事务表：handle == 0 非法");
        auto it = local_txns_.find(block.handle);
        if (it != local_txns_.end()) {
            if (it->second.active)
                throw TlmUnitBoundaryError(
                    unitName(), "同一 handle 在途冲突: " + std::to_string(block.handle));
            throw TlmUnitBoundaryError(
                unitName(), "重复响应/重复登记（completed 墓碑）: " + std::to_string(block.handle));
        }
        LocalTxn e;
        e.saved_block = block;
        e.saved_cmd = cmd;
        e.reply_route = reply_route;
        e.completion_ctx = completion_ctx;
        e.active = true;
        local_txns_.emplace(block.handle, e);
    }
    void markLocalCompleted(uint64_t handle) {
        auto* e = findLocalTxn(handle);
        if (e) e->active = false;   // 留 completed 墓碑直到 reset
    }
    void eraseLocalTxn(uint64_t handle) { local_txns_.erase(handle); }
    void clearLocalTxns() { local_txns_.clear(); }
    std::size_t localTxnCount() const { return local_txns_.size(); }

    // ── ADR-X.25 D25-3：请求入口守卫（仅角色 3/4；只读；角色 1 ingress 白名单放行）──
    enum class RequestGuard { Accept, DrainLate };
    RequestGuard guardIncomingRequest(const tlm_unit::TxnBlock& block,
                                      tlm_unit::InboundMode mode) const {
        if (block.handle == tlm_unit::kInvalidHandle) {
            if (mode == tlm_unit::InboundMode::ingress) return RequestGuard::Accept;
            throw TlmUnitBoundaryError(unitName(), "strict 模式请求缺失 TxnBlock（handle == 0）");
        }
        if (mode == tlm_unit::InboundMode::ingress) return RequestGuard::Accept;
        const auto st =
            tlm_unit::classify_handle(TransactionTracker::instance(), block.handle);
        if (st == tlm_unit::HandleState::Late) return RequestGuard::DrainLate;
        if (st == tlm_unit::HandleState::Unknown)
            throw TlmUnitBoundaryError(
                unitName(), "未知 handle（孤儿请求）: " + std::to_string(block.handle));
        return RequestGuard::Accept;
    }

    // ── ADR-X.25 D25-3：单元自发事务（默认根身份；root owner 负责收口）──
    uint64_t beginSelfTxn(uint16_t type_id, uint16_t len, SimplePort* reply_route = nullptr,
                          uint64_t completion_ctx = 0) {
        // 容量校验先于 static_cast<uint8_t>；注册校验先于 allocate_handle ⇒ 失败零副作用。
        tlm_unit::validate_type_id(type_id, unitName());
        tlm_unit::TxnBlock block{};
        block.type_id = static_cast<uint8_t>(type_id);
        tlm_unit::require_registered_payload_type(block, unitName());

        auto& tracker = TransactionTracker::instance();
        block.handle = tracker.allocate_handle();
        block.parent = 0;
        block.sibling_index = 0;
        block.sibling_total = 1;
        block.completion = static_cast<uint8_t>(tlm_unit::Completion::NONE);
        block.len = len;
        block.flags = 0;
        tlm_unit::validate_block(block, unitName());
        tracker.upsert(block);
        try {
            beginLocalTxn(block, CMD_INVALID, reply_route, completion_ctx);
        } catch (...) {
            tracker.remove(block.handle);
            throw;
        }
        return block.handle;
    }
    /// 根所有者收口：complete_transaction + remove + completed 墓碑
    void completeRootTxn(uint64_t handle) {
        auto& tracker = TransactionTracker::instance();
        tracker.complete_transaction(handle);
        tracker.remove(handle);
        markLocalCompleted(handle);
    }
    /// 复位/错误收口：递归清理本单元派发/持有的在途子树（get_children 子树枚举；深度上限 64）
    void cleanupRootSubtree(uint64_t root_handle) {
        auto& tracker = TransactionTracker::instance();
        static constexpr int kMaxCleanupDepth = 64;
        std::function<void(uint64_t, int)> visit = [&](uint64_t h, int depth) {
            if (depth >= kMaxCleanupDepth) {
                tracker.remove(h);
                return;
            }
            const auto kids = tracker.get_children(h);
            for (uint64_t k : kids) visit(k, depth + 1);
            tracker.remove(h);
        };
        visit(root_handle, 0);
    }

    /// 复位/错误收口（仅根所有者角色 2）：清理本地表 active 条目对应的全局子树，再清本地表
    void cleanupRootLocalTxns() {
        std::vector<uint64_t> active;
        active.reserve(local_txns_.size());
        for (const auto& kv : local_txns_) {
            if (kv.second.active) active.push_back(kv.first);
        }
        for (uint64_t h : active) cleanupRootSubtree(h);
        clearLocalTxns();
    }

    // ── ADR-X.25 D25-2：Packet 端口声明 helper（一行创建 + mirror；返回 unique_ptr）──
    // 仅构造期调用（on_assembled() 内调用在装配失败重跑会撞重复标签）。
    // 不自动 registerLogicEdge；标签校验/重复与含点硬错误沿用 PortManager 原文案。
    std::unique_ptr<cpptlm::TlmUnitPacketPortTarget>
    declarePacketTargetPort(const std::string& label) {
        if (label.empty()) {
            throw TlmUnitBoundaryError(unitName(), "Packet 端口标签不得为空");
        }
        auto port = std::make_unique<cpptlm::TlmUnitPacketPortTarget>(
            getName() + "." + label, getEventQueue(), this, unitName());
        getPortManager().mirrorExistingUpstreamPort(label, port.get());
        return port;
    }

    std::unique_ptr<cpptlm::TlmUnitPacketPortInitiator>
    declarePacketInitiatorPort(const std::string& label) {
        if (label.empty()) {
            throw TlmUnitBoundaryError(unitName(), "Packet 端口标签不得为空");
        }
        auto port = std::make_unique<cpptlm::TlmUnitPacketPortInitiator>(
            getName() + "." + label, getEventQueue(), this, unitName(),
            cpptlm::TlmUnitPacketPortInitiator::CanonicalTag{});
        getPortManager().mirrorExistingDownstreamPort(label, port.get());
        return port;
    }

    std::unique_ptr<cpptlm::TlmUnitPacketPortInitiator>
    declarePacketInitiatorPort(const std::string& label, cpptlm::PacketDirection dir) {
        if (label.empty()) {
            throw TlmUnitBoundaryError(unitName(), "Packet 端口标签不得为空");
        }
        auto port = std::make_unique<cpptlm::TlmUnitPacketPortInitiator>(
            getName() + "." + label, getEventQueue(), this, unitName(), dir);
        getPortManager().mirrorExistingDownstreamPort(label, port.get());
        return port;
    }

    void do_reset(const ResetConfig& config) override {
        (void)config;
        // 经 PortManager 镜像遍历统一排空 TlmUnit Packet 端口入向队列（零所有权迁移；
        // 覆盖既有/未来子类含 poc / 未用 helper 的夹具）。
        if (hasPortManager()) {
            getPortManager().forEachMirroredPort([this](SimplePort* port) {
                if (!port) return;
                if (auto* ini = dynamic_cast<cpptlm::TlmUnitPacketPortInitiator*>(port)) {
                    ini->clearPending();
                } else if (auto* tgt = dynamic_cast<cpptlm::TlmUnitPacketPortTarget*>(port)) {
                    tgt->clearPending();
                }
            });
        }
        clearLocalTxns();   // 复位排空本地表/墓碑（ADR-X.25 D25-3）
    }

    // ── ADR-X.25 D25-5：通用 TlmUnit 蓝图基座（单次 instantiateAll 前决定 inline vs 蓝图）──
    void simulate_instantiate(const json& cfg) override {
        if (already_instantiated()) return;

        bool explicit_present = false;
        std::string explicit_value;
        if (cfg.contains("params") && cfg["params"].is_object() &&
            cfg["params"].contains("template")) {
            const auto& tv = cfg["params"]["template"];
            if (!tv.is_string()) {
                throw cpptlm::ParamValidationError(
                    get_module_type(), "template",
                    "TlmUnit params.template 必须为字符串");
            }
            explicit_present = true;
            explicit_value = tv.get<std::string>();
        }
        auto resolved = cpptlm::blueprint::resolve_blueprint_path(
            explicit_present, explicit_value, ModuleFactory::getBlueprint(get_module_type()));
        const bool has_inline = cfg.contains("modules") && cfg["modules"].is_array() &&
                                !cfg["modules"].empty();
        const bool has_bp = resolved.has_value() && !resolved->empty();
        if (has_inline && has_bp) {
            throw std::runtime_error(
                "TlmUnit 蓝图冲突：inline modules 与生效蓝图（params.template/默认蓝图）同时出现"
                "（type=" + get_module_type() + "）");
        }
        if (!has_bp) {
            SimModule::simulate_instantiate(cfg);
            return;
        }
        // 加载蓝图（契约校验：非空 modules、禁 outputs/inputs、JsonIncluder）并保留内部 connections
        json bp = cpptlm::blueprint::load_blueprint(*resolved);
        // 蓝图内部实例名唯一 + 内部 connections 引用未声明模块 ⇒ 硬错误（ADR-X.25 V25-8 契约）
        {
            std::set<std::string> names;
            for (const auto& m : bp.at("modules")) {
                if (!m.is_object() || !m.contains("name") || !m["name"].is_string()) {
                    throw std::runtime_error(
                        "blueprint contract violation: module entry missing name: " + *resolved);
                }
                const std::string nm = m["name"].get<std::string>();
                if (!names.insert(nm).second) {
                    throw std::runtime_error(
                        "blueprint contract violation: duplicate internal instance name '" + nm +
                        "': " + *resolved);
                }
            }
            if (bp.contains("connections") && bp["connections"].is_array()) {
                for (const auto& c : bp["connections"]) {
                    if (!c.is_object()) continue;
                    for (const char* key : {"src", "dst"}) {
                        if (!c.contains(key) || !c[key].is_string()) continue;
                        const std::string spec = c[key].get<std::string>();
                        if (spec.rfind("group:", 0) == 0 || spec.rfind("regex:", 0) == 0) continue;
                        if (spec.find('*') != std::string::npos ||
                            spec.find('?') != std::string::npos) {
                            continue;
                        }
                        const auto dot = spec.find('.');
                        const std::string mod =
                            (dot == std::string::npos) ? spec : spec.substr(0, dot);
                        if (mod.empty()) continue;
                        if (names.count(mod) == 0) {
                            throw std::runtime_error(
                                "blueprint contract violation: internal connection references "
                                "undeclared module '" + mod + "': " + *resolved);
                        }
                    }
                }
            }
        }
        json merged = cfg;
        merged["modules"] = bp.at("modules");
        merged["connections"] =
            (bp.contains("connections") && bp["connections"].is_array()) ? bp["connections"]
                                                                         : json::array();
        SimModule::simulate_instantiate(merged);
    }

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
    std::unordered_map<uint64_t, LocalTxn> local_txns_;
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
