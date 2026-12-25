/**
 * @file module_factory.cc
 * @brief ModuleFactory 核心实现 - 双注册表、实例化、拓扑连接、StreamAdapter 注入
 *
 * 本文件实现 ModuleFactory 类的核心流程，负责：
 * - **双注册表管理**：getObjectRegistry() / getModuleRegistry() 分离对象与模块注册
 * - **JSON 拓扑实例化**：instantiateAll() 从配置创建所有模块实例
 * - **端口连接解析**：resolveConnections() 处理 "module.port_index" 语法
 * - **StreamAdapter 注入**：Step 7 为 ChStreamModuleBase 模块注入适配器
 *
 * ## 核心流程（8 步）
 * 1. registerAllObjects()    → 从 REGISTRY 注入所有 SimObject
 * 2. registerAllModules()    → 从 REGISTRY 注入所有 SimModule
 * 3. loadPlugins()           → dlopen 动态加载 .so 插件
 * 4. instantiateAll()        → 从 JSON 配置实例化所有模块
 * 5. resolveConnections()    → 根据 connections 数组连接端口
 * 6. loadGroupTopology()     → 处理 module_groups 层级拓扑
 * 7. injectStreamAdapters()  → 为 ChStreamModuleBase 创建并注入 StreamAdapter
 * 8. startAllTicks()         → 启动所有模块 tick() 循环
 *
 * ## 关键 API
 * - `instantiateAll(config)` — 主入口，执行完整实例化流程
 * - `parsePortSpec(name)` — 解析 "xbar.0" → ("xbar", 0)
 * - `injectStreamAdapters()` — Step 7，创建 ChStreamAdapterFactory 适配器
 * - `stream_adapters_` — vector<unique_ptr<StreamAdapterBase>> 适配器生命周期管理
 *
 * ## 使用注意事项
 * - **显式源文件**：CMakeLists.txt 使用 set(CORE_SOURCES ...) 显式列举，禁用 GLOB
 * - **端口索引语法**：JSON 连接支持 "dst": "xbar.0" 表示模块 xbar 的第 0 端口
 * - **StreamAdapter 生命周期**：由 ModuleFactory::stream_adapters_ 管理，模块析构前自动清理
 * - **插件加载**：loadPlugins() 使用 dlopen/dlsym，需确保 .so 符合 REGISTER_OBJECT 约定
 *
 * @author CppTLM Team
 * @date 2024-05
 * @see module_factory.hh
 * @see core/connection_resolver.hh
 * @see framework/stream_adapter.hh
 */

#include "module_factory.hh"
#include <algorithm>
#include <cctype>
#include <cstdio>
#include <cstring>
#include <format>
#include <fstream>
#include <functional>
#include <iostream>
#include <set>
#include <string>
#include <unordered_map>
#include <unordered_set>
#include <vector>
#include "bundles/cache_bundles_tlm.hh"
#include "bundles/noc_bundles_tlm.hh"
#include "core/chstream_module.hh"
#include "core/chstream_port.hh"
#include "core/coherence_domain.hh"
#include "core/connection_resolver.hh"
#include "core/load_policy.hh"
#include "core/param_admission.hh"
#include "core/param_errors.hh"
#include "core/param_parser.hh"
#include "core/plugin_load_exception.hh"
#include "core/plugin_loader.hh"
#include "core/port_compatibility.hh"
#include "core/port_types.hh"
#include "core/tlm_unit.hh"
#include "core/tlm_unit_packet_port.hh"
#include "core/topology_parser.hh"
#include "framework/chstream_adapter_factory.hh"
#include "framework/protocol_bridge.hh"
#include "framework/stream_adapter.hh"
#include "metrics/stats_manager.hh"
#include "sim_module.hh"
#include "tlm_legacy/cep/bridge_module_membership.hh"
#include "tlm_legacy/cep/channel_dependency_graph.hh"
#include "tlm_legacy/cep/instance_assembly_gate.hh"
#include "tlm_legacy/cep/instance_assembly_loader.hh"
#include "tlm_legacy/cep/ordering_point_checker.hh"
#include "tlm_legacy/cep/protocol_family.hh"
// change `cep-ssp-l3-wiring`（SYN-4 S1）: SSP 生产接线需要引擎类型 + 声明面路径判定。
#include "tlm_legacy/cep/ssp_driven_protocol_engine.hh"
#include "tlm_legacy/cep/ssp_loader.hh"
#include "tlm_legacy/router_tlm.hh"
#include "utils/config_utils.hh"
#include "utils/json_includer.hh"
#include "utils/module_group.hh"
#include "utils/regex_matcher.hh"
#include "utils/var_resolver.hh"
#include "utils/wildcard.hh"

using json = nlohmann::json;

namespace {
    // 装配期「模块路径栈」（ADR-X.25 V25-7：嵌套 inline connections 引用祖先/根 ⇒ 硬错误）
    thread_local std::vector<std::string> g_assembly_module_path;
    struct AssemblyPathGuard {
        explicit AssemblyPathGuard(const std::string& name) {
            g_assembly_module_path.push_back(name);
        }
        ~AssemblyPathGuard() {
            g_assembly_module_path.pop_back();
        }
        AssemblyPathGuard(const AssemblyPathGuard&) = delete;
        AssemblyPathGuard& operator=(const AssemblyPathGuard&) = delete;
    };
} // namespace

json processExtends(const json& config, int depth = 0);
bool validate_nic_pe_connection(const std::string& src_type, unsigned src_port,
                                const std::string& dst_type, unsigned dst_port);
bool check_port_compatibility(const std::string& src_name, const std::string& dst_name,
                              unsigned src_idx, unsigned dst_idx,
                              const std::map<std::string, cpptlm::ModulePortSpec>& port_specs);
std::map<std::string, cpptlm::ModulePortSpec> get_default_port_specs();

// P3.x ASan: clear StatsManager paths, then erase own entries from
// ModuleGroup global registry (so cascade destruction does not see
// stale pointers), then delete own SimObject* instances in a
// second-pass vector to avoid iterator invalidation when SimModule's
// internal_factory sub-factory re-enters ModuleGroup::clearAll() on
// its own destruction. Each factory owns its own SimObjects; the
// global ModuleGroup is just a name->pointer lookup, not an
// ownership structure.
ModuleFactory::~ModuleFactory() {
    for (auto& [name, obj_ptr] : instances) {
        if (!obj_ptr)
            continue;
        if (auto* ch_mod = dynamic_cast<ChStreamModuleBase*>(obj_ptr.get())) {
            if (auto* sg = ch_mod->get_stats_group()) {
                std::vector<std::string> paths;
                for (const auto& kv : tlm_stats::StatsManager::instance().groups()) {
                    if (kv.second == sg)
                        paths.push_back(kv.first);
                }
                for (const auto& p : paths) {
                    tlm_stats::StatsManager::instance().unregister_group(p);
                }
            }
        }
    }
    // RAII: instances.clear() 触发 unique_ptr 析构 → SimObject 自动 delete,
    // 不再需要 to_release + 手动 delete 循环。
    // D2 清理点 3（ADR-X.24）：先按 owner **整批摘表**（⛔ 不解引用），再 delete 对象。
    // ⛔ 不再 `clearAllGroups()` 全域清 —— 嵌套工厂析构只清**自己的**组定义。
    if (ctx_) {
        ctx_->eraseOwner(owner_id_);
    }
    instances.clear();
}

// ADR-X.25 D25-4：端口粒度顶点键辅助（路径 + 端口标签）
static std::string tlm_sim_object_path(const SimObject* o) {
    if (!o)
        return "?";
    std::string path = o->getName();
    for (const SimObject* p = o->get_parent(); p != nullptr; p = p->get_parent()) {
        path = p->getName() + "." + path;
    }
    return path;
}
static std::string tlm_port_label(SimplePort* p) {
    if (auto* mp = dynamic_cast<MasterPort*>(p))
        return mp->getName();
    if (auto* sp = dynamic_cast<SlavePort*>(p))
        return sp->getName();
    return "?";
}
static std::string tlm_port_label_of(SimplePort* p) {
    std::string n = tlm_port_label(p);
    SimObject* o = p ? p->getOwner() : nullptr;
    if (o) {
        const std::string& on = o->getName();
        if (n.size() > on.size() + 1 && n.compare(0, on.size(), on) == 0 && n[on.size()] == '.') {
            return n.substr(on.size() + 1);
        }
    }
    return n;
}

std::pair<std::string, std::string> parsePortSpec(const std::string& full_name) {
    size_t dot_pos = full_name.find('.');
    if (dot_pos == std::string::npos) {
        return {full_name, ""};
    }
    return {full_name.substr(0, dot_pos), full_name.substr(dot_pos + 1)};
}

// Phase 3.2: Resolve port alias (T3.2-07)
// Handles deprecated port names like NORTH/EAST/SOUTH/WEST/LOCAL
static std::string resolve_port_alias(const std::string& port_spec) {
    auto it = cpptlm::PortSpec::deprecated_names().find(port_spec);
    if (it != cpptlm::PortSpec::deprecated_names().end()) {
        DPRINTF(CONN, "[WARN] Deprecated port name '%s' resolved to index %u\n", port_spec.c_str(),
                it->second);
        return std::to_string(it->second);
    }
    return port_spec;
}

std::optional<std::vector<int>> ModuleFactory::detect_cycle(const std::vector<CycleEdge>& edges) {
    std::unordered_map<int, std::vector<int>> graph;
    std::vector<int> nodes;
    for (const auto& e : edges) {
        graph[e.from].push_back(e.to);
        nodes.push_back(e.from);
        nodes.push_back(e.to);
    }
    std::sort(nodes.begin(), nodes.end());
    nodes.erase(std::unique(nodes.begin(), nodes.end()), nodes.end());

    std::unordered_map<int, int> color; // 0=未访问 1=在栈 2=已完成
    std::vector<int> stack;
    std::optional<std::vector<int>> result;

    std::function<bool(int)> dfs = [&](int u) -> bool {
        color[u] = 1;
        stack.push_back(u);
        auto it = graph.find(u);
        if (it != graph.end()) {
            for (int v : it->second) {
                if (color[v] == 1) {
                    auto pos = std::find(stack.begin(), stack.end(), v);
                    std::vector<int> cycle(pos, stack.end());
                    cycle.push_back(v);
                    result = cycle;
                    return true;
                }
                if (color[v] == 0 && dfs(v))
                    return true;
            }
        }
        stack.pop_back();
        color[u] = 2;
        return false;
    };

    for (int n : nodes) {
        if (color[n] == 0 && dfs(n))
            break;
    }
    return result;
}

bool ModuleFactory::instantiateAll(const json& config) {
    // ── 装配域准备（per `ADR-X.24` D1/D2）──
    // D1：未被注入 ⇒ **自建域并缓存**（成为根）；⛔ 不用 `host_` 作判据
    //     （`DGpuSoc` 由 `make_unique` 构造、`host_ != nullptr` 但无外层工厂可注入）。
    if (!ctx_) {
        ctx_ = std::make_shared<AssemblyContext>();
        owns_context_ = true;
    }
    if (owns_context_)
        ctx_->clearEdges(); // 根新装配：清上一轮全树边（ADR-X.25 D25-4）
    // 上一轮装配期产物不得残留：失败/二次装配后 port_pairs_ 会引用已析构模块端口
    // ⇒ Step 7d 跨平面守卫 / 环检测遍历即悬空（ADR-X.25 #2：「二次装配无残留边」）
    port_pairs_.clear();
    // D2 清理点 1：本 owner 的**旧代**登记 + 旧组**整批**摘除 —— 改为
    // **原子「快照 + 摘除」**（`ADR-X.24` §Status Update 2026-12-14「S1 收口」SU · 子方案 (B)）：
    // 失败早退时按快照恢复**上一代**（`gen_old`）⇒ 失败重装配对旧代**登记视图**是原子 no-op。
    // ⚠️ 快照作为 `AssemblyScope` 的**构造实参**传入 —— 实参求值先于构造体
    //    ⇒ 「快照早于任何本代登记」由语言保证（⛔ 不要拆成两条独立语句）。
    const AssemblyContext::Generation gen = ++assembly_generation_;

    // RAII：① 装配期静态 `ModuleGroup::*` 转发到本域（D1 唯一 ambient，范围受限）；
    //       ② 失败早退按 `(owner, gen)` **整批**撤销（D2 清理点 2，修复 F-11 单名残留）；
    //       ③ 失败早退再按快照恢复**上一代**（`gen_old` · S1 收口）。
    struct AssemblyScope {
        AssemblyContext* ctx;
        AssemblyContext::OwnerId owner;
        AssemblyContext::Generation gen;
        ModuleGroup::Scope prev;
        AssemblyContext::OwnerSnapshot snapshot;
        bool committed = false;
        AssemblyScope(AssemblyContext* c, AssemblyContext::OwnerId o, AssemblyContext::Generation g,
                      AssemblyContext::OwnerSnapshot&& s)
            : ctx(c), owner(o), gen(g), prev(ModuleGroup::swapScope({c, o, g})),
              snapshot(std::move(s)) {
        }
        // ⚠️ `noexcept`：本析构可能在异常栈展开中执行 ⇒ 恢复失败不得逃出（否则 std::terminate）。
        ~AssemblyScope() noexcept {
            // ① ambient 最前复位：即便后续降级，也不得让装配期 scope 泄漏到下一次装配。
            ModuleGroup::swapScope(prev);
            // ② 已提交 ⇒ 快照只丢弃（⛔ 绝不 deref：旧批对象已随 `:2375` 的 move-assign 析构）。
            if (committed)
                return;
            // ③ 本代整批撤销（现状不变）。
            ctx->eraseGeneration(owner, gen);
            // ④ 恢复上一代（快照内的 `gen_old`）；失败 ⇒ 降级为今日 S1 形态并告警。
            try {
                ctx->restoreOwner(owner, std::move(snapshot));
            } catch (...) {
                std::fprintf(stderr,
                             "[ModuleFactory] WARN: 旧代登记恢复失败（保持失败代撤销后的状态）\n");
            }
        }
    } scope_guard(ctx_.get(), owner_id_, gen, ctx_->detachOwner(owner_id_));

    json extended_config = processExtends(config);
    if (extended_config.is_object() && extended_config.empty()) {
        DPRINTF(MODULE, "[CONFIG ERROR] extends processing failed\n");
        return false;
    }
    json final_config = JsonIncluder::loadAndInclude(extended_config);

    // ========================
    // 1. 解析变量引用 ${path}
    // ========================
    cpptlm::VarResolver var_resolver(final_config);
    final_config = var_resolver.resolveAll(final_config);

    // ========================
    // 0. JSON Schema 验证（CFG-08）
    // ========================
    if (!validateConfig(final_config)) {
        DPRINTF(MODULE, "[CONFIG ERROR] Schema validation failed, aborting instantiation\n");
        return false;
    }

    // ========================
    // 0.25 CEP 装配期判据(ADR-CEP-09 Decision A + ADR-CEP-08 决策 3/4)
    // ========================
    // 只在 config 带 `cep` 段时触发;无该段 = 本仓绝大多数拓扑不涉及 CEP ⇒ 不打印噪声。
    // 两个挂点(此处 + `validate_topology` 跑的 CLI)调用**同一组**判据函数 —— 禁双实现。
    // 契约:不通过 = 配置 fail(`INV-CEP-09-IC1`),不得以运行时检查替代。
    if (final_config.is_object() && final_config.contains("cep")) {
        const tlm::cep::GateReport channel_gate = tlm::cep::run_channel_gate(final_config);
        const tlm::cep::OrderingReport ordering_gate = tlm::cep::run_ordering_gate(final_config);

        std::fputs(channel_gate.to_log().c_str(), stdout);
        std::fputs(ordering_gate.to_log().c_str(), stdout);
        std::fflush(stdout);

        if (channel_gate.verdict == tlm::cep::GateVerdict::FAIL ||
            ordering_gate.verdict == tlm::cep::GateVerdict::FAIL) {
            DPRINTF(MODULE, "[CEP GATE] assembly criteria failed, aborting instantiation\n");
            return false;
        }
    }

    // ========================
    // 0.26 CEP 实例级装配闸(IAG 族 · **执行臂**)
    // ========================
    // ⚠️ **2026-11-12 新增**(per 台账 Entry #379 的 D-2 / architect 方案
    //    `.rddf/reviews/cep-cli-iag-gate-alignment.md`):IAG 族(`[IAG-01]`~`[IAG-08]`)
    //    此前**只被测试侧调用** ⇒ 「只测不拦」⇒ 装配路径**不拦**。
    //    本处补上**执行臂** ⇒ 与离线 CLI(`examples/cep_instance_assembly_gate.cc`)
    //    **共用同一份判据实现**(`tlm::cep::run_instance_assembly_gate`)+
    //    **同一份加载规则**(`tlm::cep::load_instance_assembly_inputs`)⇒ 禁双实现。
    //
    // ⚠️ **位置修正(实施期实测订正 architect 决策 D-A1)**:architect 原判「IAG-06 需读
    //    *topology 模块表* ⇒ 必须等 hierarchy 解析 ⇒ 挂 Step 0.75」——
    //    **实测不成立**:`module_declared()` 读的是 **config 的 `modules` 段**(静态声明),
    //    ⛔ **不需要**已创建的对象 ⇒ IAG 族**纯 config 依赖**
    //    ⇒ 挂 **Step 0.26**(紧跟 Step 0.25)比 Step 0.75 **更早**且同样「零副作用」。
    //    ⇒ 决策**目的**(早失败 + 零副作用)**不变**,仅位置提前 ⇒ 见 design.md §D-6。
    //
    // ⚠️ **失败语义**:FAIL ⇒ 装配失败(`return false`)⇒ 此时**模块尚未创建**(Step 1 未到)
    //    ⇒ **零副作用**(⛔ 不新增回滚机制,与既有 `bridge_failed` 早退路径同性质)。
    // ⚠️ IAG 执行臂的 `iag_inputs` 是下面 `if` 块的**局部变量** ⇒ 到 Step 7.5
    //    （桥绑定步）已失效 ⇒ 把合并后的 SSP 声明面提升到**函数作用域**，
    //    供生产接线注入使用（⛔ 零二次读盘、⛔ 零双实现）。
    json cep_ssps_doc;
    if (final_config.is_object() && final_config.contains("cep")) {
        const tlm::cep::InstanceAssemblyInputs iag_inputs =
            tlm::cep::load_instance_assembly_inputs(final_config);
        // 供 Step 7.5 的 SSP 生产接线（L3 · per change `cep-ssp-l3-wiring`）。
        cep_ssps_doc = iag_inputs.ssps_doc;
        if (iag_inputs.skip) {
            // 外部条件(缺省声明源在当前工作目录不可读)⇒ SKIP,不阻断装配。
            DPRINTF(MODULE, "[CEP IAG] SKIP — %s\n", iag_inputs.skip_reason.c_str());
        } else if (iag_inputs.source_error) {
            // 显式声明源写错 ⇒ 判红(作者写错 ≠ 外部条件)。
            std::fprintf(stderr, "[ModuleFactory] %s\n", iag_inputs.source_error_detail.c_str());
            std::fprintf(stderr, "[ModuleFactory] CEP 实例级装配闸失败(声明源配置错误)\n");
            return false;
        } else {
            const tlm::cep::InstanceAssemblyReport iag_report =
                tlm::cep::run_instance_assembly_gate(final_config, iag_inputs.instances_doc,
                                                     iag_inputs.planes_doc, {},
                                                     &iag_inputs.ssps_doc);
            // ⚠️ **errors 走 stdout**(与 Step 0.25 的 gate log 同一通道)⇒
            //    归因 tag(`[IAG-0x]`)可被测试按**签名**精确捕获(⛔ 不断言 rc≠0)。
            std::fputs(iag_report.log.c_str(), stdout);
            for (const auto& e : iag_report.errors) {
                std::printf("[ModuleFactory] %s\n", e.c_str());
            }
            std::fflush(stdout);
            if (iag_report.verdict == tlm::cep::InstanceAssemblyVerdict::FAIL) {
                std::fprintf(stderr, "[ModuleFactory] CEP 实例级装配闸失败(IAG 族)\n");
                return false;
            }
        }
    }

    // ========================
    // 0.5 Hierarchy 树解析 (TGMS v4.0 Phase 4.1)
    // ========================
    if (final_config.contains("hierarchy")) {
        DPRINTF(MODULE, "[HIERARCHY] Parsing hierarchy tree...\n");
        try {
            auto hierarchy_root = cpptlm::parse_hierarchy_tree_with_validation(
                final_config["hierarchy"], final_config.contains("coherence_domains")
                                               ? final_config["coherence_domains"]
                                               : json::array());
            (void)hierarchy_root;
            DPRINTF(MODULE, "[HIERARCHY] Hierarchy tree parsed successfully\n");
        } catch (const cpptlm::TopologyParseException& e) {
            DPRINTF(MODULE, "[HIERARCHY ERROR] %s\n", e.what());
            return false;
        }
    } else {
        DPRINTF(MODULE, "[HIERARCHY] No hierarchy section found in config\n");
    }

    // ========================
    // 1.5 解析 port_specs (Phase 3.2: T3.2-04)
    // ========================
    std::map<std::string, cpptlm::ModulePortSpec> port_specs;
    for (const auto& mod : final_config["modules"]) {
        if (!mod.contains("name") || !mod.contains("type"))
            continue;
        std::string name = mod["name"];
        if (mod.contains("port_spec")) {
            try {
                auto spec = mod["port_spec"].get<cpptlm::ModulePortSpec>();
                port_specs[name] = spec;
            } catch (const std::exception& e) {
                DPRINTF(MODULE, "[WARN] Failed to parse port_spec for module '%s': %s\n",
                        name.c_str(), e.what());
            }
        }
    }

    auto default_specs = get_default_port_specs();
    for (const auto& mod : final_config["modules"]) {
        if (!mod.contains("name") || !mod.contains("type"))
            continue;
        std::string name = mod["name"];
        std::string type = mod["type"];
        if (port_specs.find(name) == port_specs.end()) {
            if (default_specs.find(type) != default_specs.end()) {
                port_specs[name] = default_specs[type];
                DPRINTF(MODULE, "[PORT INFO] Using default port spec for module '%s' (type: %s)\n",
                        name.c_str(), type.c_str());
            }
        }
    }

    // 使用 PluginLoader 加载所有插件
    PluginLoader loader;
    if (final_config.contains("plugin")) {
        for (auto& plugin_path : final_config["plugin"]) {
            if (!PluginLoader{}.loadPlugin(plugin_path.get<std::string>(),
                                           LoadPolicy::CRITICAL_ONLY, true)) {
                DPRINTF(MODULE, "[ERROR] Failed to load plugin: %s\n",
                        plugin_path.get<std::string>().c_str());
            }
        }
    }

    // ========================
    // 0.3 未注册类型预扫描（change cpptlm-config-type-registration-align T2）
    // ========================
    // 位置约束（⛔ 不得移动）：
    //   · **在插件加载之后**（:329-338）—— 动态注册的类型此刻已进表 ⇒ 不误伤插件路径;
    //   · **在实例创建之前** —— 失败时**零实例残留**（不产生半构造对象、不污染 ModuleGroup
    //     的静态表裸指针）⇒ AC-02「零残留」与 AC-03「可重入」由**位置**保证，而非事后清理。
    //
    // 为什么必须 fail 而不能只告警：实例创建循环对未注册类型只打 `DPRINTF` 然后**继续**
    //   （见 `:387` 的 else 分支）⇒ 装配"成功"但该模块被**静默丢弃** ⇒ 拓扑缺模块 ⇒
    //   仿真结果静默失真。而 `DPRINTF` 仅 Debug 构建生效（`include/core/sim_core.hh:8-16`
    //   + `CMakeLists.txt:70-72`）⇒ Release / CI 默认构建下连日志都没有。这正是
    //   `ADR-X.17`「读取即声明」在**类型面**的缺口。
    //
    // ⛔ 不提供 `--strict` 开关：嵌套路径此前会丢弃本函数的返回值
    //   ⇒ 开关救不了;而给了开关就留下「非严格模式即可」的叙事出口（同 `kCompositeOnly` 的
    //   做法：直接 return false，无开关）。
    // ✅ **嵌套传播已由 `cpptlm-module-param-migrate-batch2` 的 T0.2 落地**
    //   （`SimModule::simulate_instantiate` 现经 `instantiate_succeeded()` 上报失败，
    //    由 Step 4.5 向上传播）⇒ 嵌套层的同一检查由内层
    //   `internal_factory->instantiateAll()` 的同一次预扫描覆盖（每层工厂各扫自己那层）。
    // ⚠️ 零类型名硬编码 —— 判据只查运行时注册表（⛔ 不引入第二份类型白名单）。
    if (final_config.contains("modules") && final_config["modules"].is_array()) {
        auto& obj_registry = ModuleFactory::getObjectRegistry();
        auto& mod_registry = ModuleFactory::getModuleRegistry();
        std::vector<std::string> unregistered;
        for (const auto& mod : final_config["modules"]) {
            if (!mod.is_object() || !mod.contains("type"))
                continue;
            const std::string type = mod["type"].get<std::string>();
            if (obj_registry.count(type) != 0 || mod_registry.count(type) != 0)
                continue;
            const std::string inst =
                mod.contains("name") ? mod["name"].get<std::string>() : std::string("<unnamed>");
            unregistered.push_back("  type=\"" + type + "\"  instance=\"" + inst + "\"");
        }
        if (!unregistered.empty()) {
            // ⚠️ 走 `stderr`（⛔ 不走 DPRINTF —— Release 下无输出等于没报）
            std::cerr << "[ModuleFactory] ERROR: " << unregistered.size()
                      << " module(s) reference a type that is NOT in the runtime registry"
                      << " (source: "
                      << (config_source_.empty() ? std::string("<unspecified>") : config_source_)
                      << "):\n";
            for (const auto& u : unregistered)
                std::cerr << u << "\n";
            std::cerr << "[ModuleFactory] Refusing to instantiate: an unregistered type would be "
                         "SILENTLY DROPPED, producing a topology with missing modules.\n";
            // 一次报**全部**违规（⛔ 不逐个 return —— 那会变成「修一个再跑一次」的长循环）
            return false;
        }
    }

    // ========================
    // 2. 创建所有模块实例
    // ========================
    // RAII: unique_ptr 持有所有权, 防 Step 4.5 异常路径 (line 379-382 return false)
    // 跳过 line 830 transfer 时 local map 析构 → SimObject 孤儿泄漏。
    // 与 member `instances` 类型一致, line 830 `instances = object_instances`
    // 走 move-assign 即可。
    std::unordered_map<std::string, std::unique_ptr<SimObject>> object_instances;
    std::unordered_map<std::string, SimModule*> module_instances;

    for (auto& mod : final_config["modules"]) {
        if (!mod.contains("name") || !mod.contains("type"))
            continue;
        std::string name = mod["name"];
        std::string type = mod["type"];

        // 尝试在 SimModule 注册表中查找
        auto& module_registry = ModuleFactory::getModuleRegistry();
        auto module_it = module_registry.find(type);
        if (module_it != module_registry.end()) {
            // D.1 (Change D): strict_types 检查 — 若该 type 标 kCompositeOnly
            // (per Oracle bg_c60653e0 §4 PcieAxiBridgeIP precedent), JSON 顶层
            // 实例化视为配置错误, fail-fast (return false + DPRINTF ERROR)。
            // 防止 composite-only 类被误用为顶层模块, 进入半构造状态。
            auto& scope_registry = ModuleFactory::getModuleScopeRegistry();
            auto scope_it = scope_registry.find(type);
            if (scope_it != scope_registry.end() &&
                scope_it->second == ModuleFactory::ModuleInstScope::kCompositeOnly) {
                DPRINTF(MODULE,
                        "[STRICT_TYPES] Type '%s' is composite-only; "
                        "JSON 顶层实例化禁止 (kCompositeOnly, per Oracle bg_c60653e0 §4)\n",
                        type.c_str());
                return false;
            }
            // 这是一个 SimModule。RAII: unique_ptr 持有所有权, module_instances
            // 保存 raw 视图 (非所有权, 用于 Step 4.5/incorporate_parent 迭代)。
            auto new_module = std::unique_ptr<SimModule>(module_it->second(name, event_queue));
            module_instances[name] = new_module.get();
            // D1 注入点（唯一）：创建后**立即**注入当前域 —— 必须早于
            // Step 2 的 `set_config`（`PcieEndpointIP` 早触发 composite 装配）
            // 与 Step 4.5 的 `simulate_instantiate`（嵌套装配）。
            new_module->getInternalFactory().set_assembly_context(ctx_);
            object_instances[name] = std::move(new_module);
        } else {
            // 在 SimObject 注册表中查找
            auto& object_registry = ModuleFactory::getObjectRegistry();
            auto object_it = object_registry.find(type);
            if (object_it != object_registry.end()) {
                object_instances[name] =
                    std::unique_ptr<SimObject>(object_it->second(name, event_queue));
            } else {
                // ⚠️ **防御性**（change cpptlm-config-type-registration-align T6.6 残留清点）：
                //    Step 0.3 的预扫描已保证「顶层未注册类型」到不了这里 ⇒ 本行**不可达**。
                //    但**不得**退回原来的 `DPRINTF(...)` + 静默继续 —— `DPRINTF` 仅 Debug
                //    生效（`include/core/sim_core.hh:8-16`）⇒ Release 下等于没报，
                //    正是本 change 要消灭的「静默丢模块」形态。
                //    ⇒ 万一将来预扫描被绕过（新增入口 / 提前 return
                //    的改动），此处必须**响亮地失败**。
                std::cerr << "[ModuleFactory] ERROR: unregistered type \"" << type
                          << "\" (instance \"" << name << "\") reached instance creation"
                          << " — Step 0.3 pre-scan should have rejected it. Refusing.\n";
                return false;
            }
        }

        // 处理 layout
        if (mod.contains("layout")) {
            auto& l = mod["layout"];
            double x = l.value("x", -1);
            double y = l.value("y", -1);
            if (x >= 0 && y >= 0) {
                auto it = object_instances.find(name);
                if (it != object_instances.end() && it->second) {
                    // unique_ptr::operator-> 返回 raw pointer, setLayout 直接调用
                    it->second->setLayout(x, y);
                }
            }
        }

        const json* cfg_src = mod.contains("params") ? &mod["params"] : nullptr;
        // legacy 扁平回退：整个 module entry 当 cfg ⇒ 未知键检查必须豁免（含 name/type 等条目字段）
        bool flat_param_scope = false;
        if (!cfg_src && type == "RouterTLM" && mod.contains("node_x")) {
            cfg_src = &mod;
            flat_param_scope = true;
        }
        if (!cfg_src && type == "NICTLM" && mod.contains("node_id")) {
            cfg_src = &mod;
            flat_param_scope = true;
        }
        // D4 / V16-7：不支持实例级 port_count 的类型写了该键 ⇒ 装配期硬错误
        // （在 set_config 之前拦截，避免已准入类型的 unknown-key 检查先吞掉诊断）
        if (cfg_src && cfg_src->is_object() && cfg_src->contains("port_count") &&
            !ChStreamAdapterFactory::get().supportsInstancePortCount(type)) {
            std::fprintf(stderr,
                         "[ModuleFactory] module '%s' (type '%s'): params.port_count is not "
                         "supported for this type\n",
                         name.c_str(), type.c_str());
            return false;
        }
        {
            auto it = object_instances.find(name);
            if (it != object_instances.end() && it->second) {
                // 已准入类型**即使没有 params 键**也必须加载一次 ——
                // 否则 load_param 声明的默认值永不落成员、必填检查也永不触发
                // (per ADR-X.17 D-2 / change design D-2 的收窄版：未准入且无 params
                // 的实例维持现状跳过)
                static const json kEmptyParams = json::object();
                if (!cfg_src && cpptlm::is_param_admitted(it->second->get_module_type())) {
                    cfg_src = &kEmptyParams;
                }
                if (!cfg_src) {
                    // 无参数可加载 ⇒ 跳过（未准入类型零变化）
                } else {
                    // ⚠️ `set_config` 内部会调 `on_config_loaded()`；该虚函数**可抛异常**
                    // 表达「参数非法」(`on_config_loaded` 返回 void ⇒ 无其它失败通道)。
                    // 与 Step 4.5 的 `simulate_instantiate` 同款语义：异常 ⇒ 装配失败。
                    // (per change `cpptlm-router-buffer-size-param` 的 design D-7)
                    try {
                        it->second->set_param_scope_flat(flat_param_scope);
                        it->second->set_config(*cfg_src);
                        DPRINTF(MODULE, "[CONFIG] Set params for module: %s\n", name.c_str());
                    } catch (const std::exception& e) {
                        DPRINTF(MODULE, "[CONFIG ERROR] on_config_loaded failed for '%s': %s\n",
                                name.c_str(), e.what());
                        return false;
                    }
                }
            }
        }

        // 注册实例到 ModuleGroup（供通配符展开使用）——使用 find 避免 operator[]
        // 在类型未注册时隐式插入 nullptr 条目。.get() 转 raw pointer 给 registerInstance。
        auto reg_it = object_instances.find(name);
        if (reg_it != object_instances.end() && reg_it->second) {
            ModuleGroup::registerInstance(name, reg_it->second.get());
        }
    }

    // ========================
    // 3. 解析 groups
    // ========================
    if (final_config.contains("groups")) {
        for (auto& [group_name, members] : final_config["groups"].items()) {
            std::vector<std::string> member_list;
            for (auto& m : members) {
                member_list.push_back(m.get<std::string>());
            }
            ModuleGroup::define(group_name, member_list);
        }
    }

    // ========================
    // 4. 实例化 SimModule 内部配置
    // ========================
    for (auto& mod : final_config["modules"]) {
        if (mod.contains("config")) {
            // 防御性类型检查: config 字段必须是 string (file path)。
            // 如果是 object/array, 用户大概率是把参数 dict 错放在 config 字段
            // (canonical 字段名是 params, 见 openspec/changes/field-name-unification)。
            if (!mod["config"].is_string()) {
                DPRINTF(MODULE,
                        "[CONFIG WARN] module '%s' has 'config' field that is %s; "
                        "expected string (file path). Did you mean 'params' for "
                        "module configuration? Use 'params' field instead.\n",
                        mod["name"].get<std::string>().c_str(), mod["config"].type_name());
                continue;
            }
            std::string name = mod["name"];
            auto* sim_mod = module_instances[name];
            if (sim_mod) {
                std::string config_file = mod["config"];
                std::ifstream f(config_file);
                if (f.is_open()) {
                    json internal_cfg = json::parse(f);
                    sim_mod->instantiate(internal_cfg);
                    if (!sim_mod->instantiate_succeeded()) {
                        // ⚠️ 嵌套装配失败 ⇒ 向上传播（change C2 T0.2）
                        std::fprintf(
                            stderr,
                            "[ModuleFactory] ERROR: nested assembly failed for module '%s'\n",
                            name.c_str());
                        return false;
                    }
                } else {
                    DPRINTF(MODULE, "[ERROR] Cannot open config: %s\n", config_file.c_str());
                }
            }
        }
    }

    // ========================
    // 4.5. 触发顶层 SimModule 的 simulate_instantiate（处理 inline `modules` 嵌套）
    // ========================
    // Per design.md Decision 1: 顶层 instantiateAll 构造完顶层 SimObject 后,
    // 对每个顶层 SimModule 派生类调 simulate_instantiate(top_cfg),
    // 触发内部子模块 instantiateAll + 递归激活嵌套的孙子 SimModule.
    // 内部递归由 SimModule::simulate_instantiate 自管理(1 次 RTTI / 子模块).
    for (auto& mod : final_config["modules"]) {
        if (!mod.contains("name") || !mod.contains("type"))
            continue;
        std::string name = mod["name"];
        auto sim_it = module_instances.find(name);
        if (sim_it == module_instances.end())
            continue;
        SimModule* sim = sim_it->second;
        if (!sim)
            continue;
        AssemblyPathGuard path_guard(name);
        try {
            sim->simulate_instantiate(mod);
            if (!sim->instantiate_succeeded()) {
                // ⚠️ 嵌套装配失败 ⇒ 向上传播（change C2 T0.2 / design D-4）
                //    此前 `simulate_instantiate` 丢弃 `instantiateAll` 的返回值
                //    ⇒ 嵌套实例的必填声明即使执行了，失败也不会让外层返回 false。
                std::fprintf(stderr,
                             "[ModuleFactory] ERROR: nested assembly failed for module '%s'\n",
                             name.c_str());
                return false;
            }
        } catch (const std::exception& e) {
            DPRINTF(MODULE, "[ERROR] simulate_instantiate failed for '%s': %s\n", name.c_str(),
                    e.what());
            std::fprintf(stderr,
                         "[ModuleFactory] ERROR: simulate_instantiate failed for '%s': %s\n",
                         name.c_str(), e.what());
            return false;
        }
    }

    // ========================
    // 4.6. 建立 parent 链（ADR-X.22 D5 / V22-15）
    // ========================
    // 宿主 SimModule 经本 factory（= 其 internal_factory）把本层子实例挂上。
    // ⚠️ 顶层 factory 无宿主（host_ == nullptr）⇒ 不建父链。
    // ⚠️ add_child 非拥有 + 幂等（重复装配不重复 push）；tick 走 internal_factory，
    //    故只有 reset(hierarchical) 会经 children_ 递归（V22-23 取证）。
    // ⚠️ 遍历 `object_instances`（**全量**：SimModule + 普通 SimObject），而非仅
    //    `module_instances` —— leaf 可以是 plain SimObject（如 `MemoryTLM` 走
    //    `REGISTER_CHSTREAM` ⇒ `registerObject`，只进 `object_instances`）。
    //    `SimObject::reset(hierarchical)` 只走 `children_` ⇒ 漏挂会让层次 reset 跳过
    //    plain-object leaf（ADR-X.22 D5 / V22-15「递归覆盖 leaf」不成立）。
    //    `add_child` 幂等 ⇒ 与 `module_instances` 的重叠不会重复 push。
    // ⚠️ 嵌套层的 internal_factory 在 Step 4.5 递归即时各自跑本段 ⇒ 整条链逐层建立。
    if (host_ != nullptr) {
        for (auto& kv : object_instances) {
            if (kv.second) {
                host_->add_child(kv.second.get());
            }
        }
    }

    // 端口标签是否为**纯数字**（Step 7b 的 ChStream 端口索引语法）
    //    ⇒ TlmUnit 端点的纯数字标签一律硬错误（PPR-03），⛔ 不解释为端口索引。
    auto is_all_digits = [](const std::string& label) -> bool {
        return !label.empty() && std::all_of(label.begin(), label.end(),
                                             [](unsigned char c) { return std::isdigit(c) != 0; });
    };

    // ── TlmUnit 端点分类（唯一实现；Step 5/6/7c 共用，⛔ 禁双实现）──
    //
    // 返回值：
    //   -1 = 硬错误 ①（端点未解析）
    //    0 = 非 exposed 端点（既有 ChStream 语义）
    //    1 = exposed 端点（X.15）
    //    2 = TlmUnit **自身**端口（L1 · ADR-X.22 D3）
    //
    // ⚠️ ADR-X.22 D4 的判定顺序**仅对 TlmUnit 端点生效**：
    //    ① 类型判定 → ② 自身 PortManager 标签 → ③ exposed 路径 → ④ 硬错误 ①。
    //    非 TlmUnit 端点走既有分支 ⇒ **零变化**（X.21 D3 零回归）。
    //    ⚠️ `report=false` ⇒ **纯类型探测**（Step 5 用）：⛔ 不打印任何报错
    //    ⇒ 既有 exposed 拼写错误的**报错存在性不变**（仍由 Step 7c 打印，AC-6b）。
    auto classify_endpoint = [&](const std::string& full, SimModule*& container,
                                 std::string& internal_path, std::string& peer_module,
                                 std::string& peer_port, bool report = true) -> int {
        auto [mod_name, port_name] = parsePortSpec(full);
        peer_module = mod_name;
        peer_port = port_name;
        container = nullptr;
        internal_path.clear();

        if (port_name.empty())
            return 0;
        auto it = module_instances.find(mod_name);
        if (it == module_instances.end() || !it->second)
            return 0;

        // ① 类型判定（TlmUnit 端点）
        if (dynamic_cast<TlmUnit*>(it->second) != nullptr) {
            // 附加守卫（PPR-03）：纯数字标签 ⇒ 硬错误（⛔ 不解释为 Step 7b 端口索引）
            if (is_all_digits(port_name))
                return -1;
            // ② 自身 PortManager 标签（L1：业务单元声明并注册的 Packet 端口）
            //    ⚠️ 端口级类型判定（AC-8）：L1 端点必须是 TlmUnitPacketPort*，裸端口 ⇒ 硬错误。
            //    落在**端点分类阶段**（⛔ 不能只在环检测的图构造处判 —— 另一端非 TlmUnit
            //    时不进图）。
            auto& tlm_pm = it->second->getPortManager();
            if (auto* dp = tlm_pm.getDownstreamPort(port_name)) {
                if (!dynamic_cast<cpptlm::TlmUnitPacketPortInitiator*>(dp)) {
                    if (report) {
                        std::fprintf(stderr,
                                     "[ModuleFactory] TlmUnit 端点 '%s' 解析为裸 MasterPort"
                                     "（须为 TlmUnitPacketPortInitiator）\n",
                                     full.c_str());
                    }
                    return -1;
                }
                return 2;
            }
            if (auto* up = tlm_pm.getUpstreamPort(port_name)) {
                if (!dynamic_cast<cpptlm::TlmUnitPacketPortTarget*>(up)) {
                    if (report) {
                        std::fprintf(stderr,
                                     "[ModuleFactory] TlmUnit 端点 '%s' 解析为裸 SlavePort"
                                     "（须为 TlmUnitPacketPortTarget）\n",
                                     full.c_str());
                    }
                    return -1;
                }
                return 2;
            }
            // ③ exposed 路径（TlmUnit 内部暴露的子端口）
            const std::string tlm_ip = it->second->findInternalPath(port_name);
            if (!tlm_ip.empty()) {
                container = it->second;
                internal_path = tlm_ip;
                return 1;
            }
            // ④ 硬错误①：TlmUnit 端点未解析 ⇒ 绝不落 wildcard 默认端口 / 四后缀路径
            //    ⚠️ 本处**不打印**：TlmUnit 端点的报错唯一归属 = Step 6 的 `fail_hard`
            //    （含完整连接上下文）⇒ 避免 Step 5/6/7c 三处重复输出。
            return -1;
        }

        // ── 非 TlmUnit 端点：既有语义零变化 ──
        const std::string ip = it->second->findInternalPath(port_name);
        if (!ip.empty()) {
            container = it->second;
            internal_path = ip;
            return 1;
        }
        // ⚠️ 该 SimModule **声明过** exposed 端口 ⇒ 本连接引用的标签未声明 ⇒ 拼写错误
        if (!it->second->getOutputConfigs().empty() || !it->second->getInputConfigs().empty()) {
            if (report) {
                std::fprintf(stderr,
                             "[ModuleFactory] SimModule '%s' 声明过暴露端口，但连接引用了未声明的"
                             "暴露标签 '%s'（连接 %s）\n",
                             mod_name.c_str(), port_name.c_str(), full.c_str());
            }
            return -1;
        }
        // 未声明 exposed ⇒ 自身 PortManager 上的普通端口（既有语义，零影响）
        return 0;
    };

    // ── 端口类型判定（唯一实现；Step 7c 分流 / 7d 平面守卫 / 环检测共用）──
    auto is_tlm_pkt_port = [](SimplePort* p) {
        return p != nullptr && (dynamic_cast<cpptlm::TlmUnitPacketPortInitiator*>(p) != nullptr ||
                                dynamic_cast<cpptlm::TlmUnitPacketPortTarget*>(p) != nullptr);
    };

    // ── 唯一递归端点解析器（ADR-X.25 D25-4；TlmUnit Packet 平面）──
    //    作用域：仅当路径首段解析为本层 TlmUnit 实例时启用；非 TlmUnit 端点走既有
    //    分支（`WARN+continue`/数字索引零回归）。
    //    路径：`a.b.c.label`，逐段经 SimModule::getInternalInstance 下钻，末段为端口
    //    标签；`outputs`/`inputs` 别名经 `findInternalPath` 递归解析（深度上限）。
    struct DeepTlmResolved {
        bool applicable = false; // 首段是本层 TlmUnit ⇒ 归 TlmUnit 平面处理
        bool ok = false;
        bool used_alias =
            false; // 经 outputs/inputs 别名解析（Step 6 留给 Step 7c 以保 layer_source）
        std::string error;
        cpptlm::TlmUnitPacketPortInitiator* initiator = nullptr;
        cpptlm::TlmUnitPacketPortTarget* target = nullptr;
        SimObject* owner = nullptr;
        std::string label;
    };
    static constexpr int kMaxTlmResolveDepth = 32;

    auto tlm_split_dots = [](const std::string& s) {
        std::vector<std::string> out;
        size_t start = 0;
        while (true) {
            size_t pos = s.find('.', start);
            if (pos == std::string::npos) {
                out.push_back(s.substr(start));
                break;
            }
            out.push_back(s.substr(start, pos - start));
            start = pos + 1;
        }
        return out;
    };
    auto tlm_lookup_child = [&](SimObject* parent, const std::string& name) -> SimObject* {
        if (name.empty())
            return nullptr;
        if (parent == nullptr) {
            auto it = object_instances.find(name);
            return it != object_instances.end() ? it->second.get() : nullptr;
        }
        auto* sm = dynamic_cast<SimModule*>(parent);
        if (!sm)
            return nullptr;
        return sm->getInternalInstance(name);
    };
    struct TlmResolveCtx {
        SimplePort* port = nullptr;
        SimObject* owner = nullptr;
    };
    std::function<TlmResolveCtx(SimObject*, const std::string&, int, std::string&, bool&)>
        tlm_resolve_rel;
    tlm_resolve_rel = [&](SimObject* base, const std::string& rel, int depth, std::string& err,
                          bool& used_alias) -> TlmResolveCtx {
        TlmResolveCtx out;
        if (depth > kMaxTlmResolveDepth) {
            err = "TlmUnit 端点解析超过深度上限（别名循环？）: " + rel;
            return out;
        }
        auto segs = tlm_split_dots(rel);
        if (segs.empty() || segs.back().empty() || segs.front().empty()) {
            err = "TlmUnit 端点未解析（端口标签缺失/空段）: " + rel;
            return out;
        }
        SimObject* cur = base;
        for (size_t i = 0; i + 1 < segs.size(); ++i) {
            cur = tlm_lookup_child(cur, segs[i]);
            if (!cur) {
                err = "TlmUnit 端点未解析（嵌套实例不存在）: " + rel;
                return out;
            }
        }
        const std::string& label = segs.back();
        auto* sm = dynamic_cast<SimModule*>(cur);
        if (!sm) {
            err = "TlmUnit 端点未解析（owner 非容器）: " + rel;
            return out;
        }
        const bool cur_is_tlm = dynamic_cast<TlmUnit*>(cur) != nullptr;
        if (cur_is_tlm && is_all_digits(label)) {
            err = "TlmUnit 端口标签不得为纯数字（⛔ 不作 ChStream 端口索引）: " + rel;
            return out;
        }
        SimplePort* found = nullptr;
        if (auto* dp = sm->getPortManager().getDownstreamPort(label))
            found = dp;
        else if (auto* up = sm->getPortManager().getUpstreamPort(label))
            found = up;
        if (found) {
            out.port = found;
            out.owner = cur;
            return out;
        }
        // outputs/inputs 别名（角色无关递归；最终须落到端口）
        std::string internal = sm->findInternalPath(label);
        if (!internal.empty()) {
            used_alias = true;
            return tlm_resolve_rel(cur, internal, depth + 1, err, used_alias);
        }
        err = cur_is_tlm ? ("TlmUnit 端点未解析（端口标签不存在）: " + rel)
                         : ("TlmUnit 端点别名目标未解析: " + rel);
        return out;
    };
    auto deep_resolve_tlm = [&](const std::string& full) -> DeepTlmResolved {
        DeepTlmResolved out;
        auto segs = tlm_split_dots(full);
        if (segs.size() < 2)
            return out;
        SimObject* first = tlm_lookup_child(nullptr, segs[0]);
        if (!first || dynamic_cast<TlmUnit*>(first) == nullptr)
            return out;
        out.applicable = true;
        const std::string rel = full.substr(segs[0].size() + 1);
        std::string err;
        bool used_alias = false;
        TlmResolveCtx rc = tlm_resolve_rel(first, rel, 0, err, used_alias);
        out.used_alias = used_alias;
        if (!rc.port) {
            out.error = err.empty() ? ("TlmUnit 端点未解析: " + full) : (err + " (" + full + ")");
            return out;
        }
        out.owner = rc.owner;
        out.label = segs.back();
        if (auto* ini = dynamic_cast<cpptlm::TlmUnitPacketPortInitiator*>(rc.port)) {
            out.initiator = ini;
            out.ok = true;
        } else if (auto* tgt = dynamic_cast<cpptlm::TlmUnitPacketPortTarget*>(rc.port)) {
            out.target = tgt;
            out.ok = true;
        } else {
            out.error = "TlmUnit 端点解析为非 TlmUnitPacketPort（Bundle 不越壳 / 裸端口）: " + full;
        }
        return out;
    };

    // 装配期失败标志（Step 5 的 TlmUnit 检查即可能置位 ⇒ 声明前移）
    bool connection_failed = false;

    // ── 装配期硬错误唯一通道（ADR-X.21：connection_failed + stderr + 返回 false）──
    auto fail_hard = [&connection_failed](const std::string& msg) {
        std::fprintf(stderr, "[ModuleFactory] %s\n", msg.c_str());
        connection_failed = true;
    };

    // ── 暴露内部端口解析（**角色无关**：outputs/inputs 均同时尝试上下游）──
    //    ⚠️ ⛔ 不得 outputs 只查 downstream、inputs 只查 upstream ——
    //    `ExposeShellUnit` 的 `outputs`→`leaf2.pkt_in`（Target/upstream）会误红。
    auto resolve_exposed_any_role = [](SimModule* container,
                                       const std::string& internal_path) -> SimplePort* {
        if (!container)
            return nullptr;
        if (auto* mp = container->getInternalOutputPort(internal_path)) {
            return static_cast<SimplePort*>(mp);
        }
        if (auto* sp = container->getInternalInputPort(internal_path)) {
            return static_cast<SimplePort*>(sp);
        }
        return nullptr;
    };

    // ── 声明期「Bundle 不越壳」守卫（Step 4.5 后、Step 5/6 前）──
    //    TlmUnit 条目的 outputs/inputs 解析为 ChStream 端口或 nullptr（未引用也拒）⇒ 硬错误。
    //    ⚠️ 每层 factory 各查本层 module_instances ⇒ 嵌套逐层覆盖。
    for (const auto& kv : module_instances) {
        auto* unit = dynamic_cast<TlmUnit*>(kv.second);
        if (!unit)
            continue;
        auto check_exposed = [&](const std::vector<ExposedPortConfig>& cfgs, const char* dir) {
            for (const auto& cfg : cfgs) {
                // 递归解析（ADR-X.25 D25-4）：允许多层别名指向孙层 TlmUnit Packet 端口
                std::string err;
                bool used_alias = false;
                TlmResolveCtx rc = tlm_resolve_rel(unit, cfg.internal_path, 0, err, used_alias);
                SimplePort* port = rc.port;
                if (!port || !is_tlm_pkt_port(port)) {
                    const std::string why = err.empty() ? "" : ("（" + err + "）");
                    fail_hard(std::string("TlmUnit '") + unit->unitName() + "' 的 " + dir +
                              " 不得暴露内部 ChStream 端口（Bundle 不越壳）: internal='" +
                              cfg.internal_path + "' external='" + cfg.external_label + "'" + why);
                }
            }
        };
        check_exposed(unit->getOutputConfigs(), "outputs");
        check_exposed(unit->getInputConfigs(), "inputs");
    }
    if (connection_failed) {
        return false;
    }

    // V-7：同一 ModuleFactory 装配树内 event_queue 不一致 ⇒ 装配期 fail-loud。
    // （DGpuBoard 每卡独立 EQ 由各自 factory 持有 ⇒ 不受影响。）
    for (const auto& kv : object_instances) {
        if (kv.second && kv.second->getEventQueue() != event_queue) {
            fail_hard("模块 '" + kv.first +
                      "' 的 event_queue 与本装配树不一致（ADR-X.20 V-7 fail-loud）");
            return false;
        }
    }

    // ── 本层绑定来源（ADR-X.22 D3b：绑定来源 MUST 可判定）──
    //    内层 factory（`host_ != nullptr`）⇒ 其 Step 6/7b/7c 建的都是**内层 L3** 绑定；
    //    顶层 factory ⇒ Step 6/7b 是顶层装配接线、Step 7c 是 exposed（L2 + 外层）。
    //    ⛔ 用途**仅限诊断与 D3b 判定**（不改变任何既有连接语义）。
    auto layer_source = [&](bool exposed_path) {
        return host_ != nullptr
                   ? BindSource::kInnerAssembly
                   : (exposed_path ? BindSource::kOuterExposed : BindSource::kTopLevelAssembly);
    };

    /// 端口既有绑定的可读描述（来源 + 对端）—— D3b 的「来源可判定」证据
    auto describe_bind = [](SimplePort* p) -> std::string {
        if (!p || !p->isBound())
            return "未绑定";
        std::string s = "已绑定(source=";
        s += bind_source_name(p->bindSource());
        s += ", peer=";
        SimplePort* peer = p->boundPeer();
        if (peer && peer->getOwner()) {
            s += peer->getOwner()->getName();
        } else {
            s += "?";
        }
        s += ")";
        return s;
    };

    // ========================
    // 5.5. B-7 跨层同名 ⇒ **歧义登记**（ADR-X.22 V22-21）
    // ========================
    // ⚠️ 判据用「本装配内按层收集」，⛔ **不用** `ModuleGroup` 的全局实例表：
    //    `ModuleGroup::clearAllGroups()` 只清**组表**、不清实例表（清实例表的
    //    `clearAll()` 因 cascade destruction double-free 被弃用）⇒ 该表**跨进程累积**
    //    且**按名覆盖**（后注册者胜）⇒ ① 全局计数会假红（前一装配的残留）；
    //    ② 残留指针已悬垂 ⇒ 查其父指针是 UB。
    // ⇒ 改为在本装配内：每棵子树**递归收集**后代名字，与本层名字 + 其它子树比对。
    //
    // ⚠️ **本块只登记歧义，不报错**（判定点在 `group:` 解析处，见 Step 6）：
    //    ADR 的危害链是「同名 ⇒ **`group:` 连接跨壳错连**」⇒ 危害发生在**歧义名被
    //    `group:` 命中**时；而「树上任何重名即硬错误」会打断本仓既有的**兄弟子树重名**
    //    惯例（GPU 层级里 `cu0` / `compute0` 在每个兄弟集群下各有一份 —— 实测打断
    //    73 个既有用例）⇒ 按 V22-21 的「既有配置零新增报错」收敛为**点用点判定**。
    std::unordered_set<std::string> ambiguous_names;
    {
        // 名字 → 所属来源（"<本层>" = 本层实例；否则 = 所属子树根名）
        std::unordered_map<std::string, std::string> owner_of;
        for (const auto& [n, obj] : object_instances) {
            if (obj) {
                owner_of.emplace(n, std::string("<本层>"));
            }
        }
        std::function<void(const SimModule*, const std::string&)> collect =
            [&](const SimModule* m, const std::string& root) {
                if (!m)
                    return;
                for (const auto& [n, obj] : m->getInternalFactory().getAllInstances()) {
                    if (!obj)
                        continue;
                    auto it = owner_of.find(n);
                    if (it != owner_of.end()) {
                        // 同名出现在**不同**来源 ⇒ 歧义（登记，不在此处报错）
                        if (it->second != root) {
                            ambiguous_names.insert(n);
                        }
                        // ⚠️ **同名不阻断子树遍历**（ADR-X.22 2026-12-11 候选集 SU「裁决一」T1）：
                        //    同名模块的子树内、只在一侧出现的实例名**也必须**进入候选集
                        //    ⇒ 否则「装配树内全部实例名」的契约是假契约（main spec :195
                        //    强于实现）。 实测依据：剪枝是**逐层**发生的 ⇒
                        //    被剪的是「第二个遇到的同名模块」 ⇒
                        //    它的**整个子树内容丢失**（该子树内的名字连 owner_of 都进不去）。 ⛔
                        //    不引入 visited：按名 visited 会合并同名不同对象并重造本缺口；
                        //       全局按指针 visited 会漏掉第二条来源路径 ⇒ 隐藏跨来源歧义。
                        if (auto* sub2 = dynamic_cast<const SimModule*>(obj.get())) {
                            collect(sub2, root);
                        }
                        continue;
                    }
                    owner_of.emplace(n, root);
                    if (auto* sub = dynamic_cast<const SimModule*>(obj.get())) {
                        collect(sub, root);
                    }
                }
            };
        for (const auto& [n, mod] : module_instances) {
            collect(mod, n);
        }
    }

    // ── 端点是否属于 TlmUnit Packet 平面（Step 5 只做类型探测；失败语义按调用点门控）──
    auto endpoint_is_tlm_packet = [&](const std::string& full) -> bool {
        // TlmUnit 根路径（含任意深度/别名）：统一交唯一递归解析器判定
        DeepTlmResolved deep = deep_resolve_tlm(full);
        if (deep.applicable)
            return deep.ok;
        SimModule* container = nullptr;
        std::string internal_path, peer_module, peer_port;
        // ⚠️ `report=false` ⇒ 纯类型探测（⛔ 不打印 ⇒ 既有报错存在性不变，AC-6b）
        const int kind =
            classify_endpoint(full, container, internal_path, peer_module, peer_port, false);
        // 硬错误端点（未解析）⇒ **不**走 Packet 平面的 latency 判定
        //    （该连接已由 Step 6 / Step 7c 报硬错误；此处再叠加 latency 报错属噪声）。
        if (kind < 0)
            return false;
        auto as_tlm = [&](const std::string& name) -> bool {
            auto it = module_instances.find(name);
            if (it == module_instances.end() || !it->second)
                return false;
            return dynamic_cast<TlmUnit*>(it->second) != nullptr;
        };
        if (kind == 0) {
            auto [m, p] = parsePortSpec(full);
            return as_tlm(m);
        }
        // kind == 2 ⇒ TlmUnit **自身**端口（L1）⇒ 必属 Packet 平面
        if (kind == 2)
            return true;
        // exposed（kind == 1）：解析内部端口 ⇒ owner 是 TlmUnit 或端口本身是 Packet 端口
        //    ⚠️ exposed 的 owner 可能是**嵌套**实例（不在本层 module_instances）⇒
        //    须经 container 解析（与 Step 7c 同一路径）。
        if (kind == 1 && container) {
            auto [owner, port] = parsePortSpec(internal_path);
            SimObject* obj = container->getInternalInstance(owner);
            if (obj && dynamic_cast<TlmUnit*>(obj) != nullptr)
                return true;
            auto* mp = container->getInternalOutputPort(internal_path);
            auto* sp = container->getInternalInputPort(internal_path);
            return dynamic_cast<cpptlm::TlmUnitPacketPortInitiator*>(mp) != nullptr ||
                   dynamic_cast<cpptlm::TlmUnitPacketPortTarget*>(sp) != nullptr;
        }
        return false;
    };

    // ── spec 的模块部分是否指向 TlmUnit 实例（L1 判定的唯一入口）──
    //    ⚠️ dotted spec（`unit.pkt_out`）在 Step 6 的**通配展开**里会被吞掉
    //    （既有 `Wildcard::match("*", spec)` 参数序问题 ⇒ 恒真 ⇒ 只有裸名能命中实例名）
    //    ⇒ TlmUnit 端点必须**直通**，否则壳自身端口永远解析不到。
    //    作用域限定：仅当模块部分**确实是 TlmUnit 实例**时直通 ⇒ 非 TlmUnit 零回归。
    auto is_tlm_unit_spec = [&](const std::string& spec) -> bool {
        auto [m, p] = parsePortSpec(spec);
        if (p.empty())
            return false;
        auto it = module_instances.find(m);
        return it != module_instances.end() && it->second &&
               dynamic_cast<TlmUnit*>(it->second) != nullptr;
    };


    // ========================
    // ── D3 唯一性守卫（ADR-X.22 D3）：exposed external label 跨顶层唯一 + 不与自身端口同名 ──
    //    ⚠️ 仅检查**本层** module_instances（嵌套层由内层 factory 各自检查）。
    {
        std::unordered_map<std::string, const SimModule*> seen_label;
        for (auto& [name, mod] : module_instances) {
            if (!mod)
                continue;
            std::unordered_set<std::string> local;
            auto check_label = [&](const std::string& lab) -> bool {
                if (lab.empty())
                    return true;
                if (!local.insert(lab).second) {
                    fail_hard("exposed external label 在同一模块内重复: " + name + "." + lab);
                    return false;
                }
                if (mod->getPortManager().getDownstreamPort(lab) ||
                    mod->getPortManager().getUpstreamPort(lab)) {
                    fail_hard("exposed label 与自身端口标签同名: " + name + "." + lab);
                    return false;
                }
                auto it2 = seen_label.find(lab);
                if (it2 != seen_label.end() && it2->second != mod) {
                    fail_hard("exposed external label 跨顶层重复: " + lab + " (" +
                              it2->second->getName() + " / " + name + ")");
                    return false;
                }
                seen_label[lab] = mod;
                return true;
            };
            for (const auto& c : mod->getOutputConfigs())
                if (!check_label(c.external_label))
                    return false;
            for (const auto& c : mod->getInputConfigs())
                if (!check_label(c.external_label))
                    return false;
        }
    }

    // 5. 使用 ConnectionResolver 处理 connections
    // ========================

    // DEF-02: 在 ConnectionResolver 之前去重 connections
    json deduplicated_connections = json::array();
    std::set<std::string> seen_connections;
    std::map<std::string, int> connection_latencies;
    for (const auto& conn : final_config["connections"]) {
        if (!conn.contains("src") || !conn.contains("dst"))
            continue;
        std::string conn_key =
            conn["src"].get<std::string>() + "->" + conn["dst"].get<std::string>();

        // TlmUnit packet connection：latency 必须为 0（检查原始条目 ⇒ 去重副本不能逃逸）
        if (endpoint_is_tlm_packet(conn["src"].get<std::string>()) ||
            endpoint_is_tlm_packet(conn["dst"].get<std::string>())) {
            if (conn.value("latency", 0) != 0) {
                fail_hard("TlmUnit packet connection 的 latency 必须为 0: " + conn_key);
                continue;
            }
        }

        if (seen_connections.count(conn_key)) {
            int existing_latency = connection_latencies[conn_key];
            int this_latency = conn.value("latency", 0);
            if (this_latency != existing_latency) {
                DPRINTF(CONN,
                        "[WARN] Duplicate connection %s has conflicting latency (first=%d, "
                        "this=%d) - using first\n",
                        conn_key.c_str(), existing_latency, this_latency);
            } else {
                DPRINTF(CONN, "[CONN] Skipped duplicate connection at resolver stage: %s\n",
                        conn_key.c_str());
            }
            continue;
        }
        seen_connections.insert(conn_key);
        connection_latencies[conn_key] = conn.value("latency", 0);
        deduplicated_connections.push_back(conn);
    }

    ConnectionResolver resolver;

    // 简化的端口创建函数
    auto createPortFunc = [&object_instances](const std::string& owner, const std::string& port,
                                              size_t buffer_size, bool is_upstream) -> bool {
        auto it = object_instances.find(owner);
        if (it != object_instances.end() && it->second && it->second->hasPortManager()) {
            auto& pm = it->second->getPortManager();
            SimObject* raw_obj = it->second.get();
            if (is_upstream) {
                pm.addUpstreamPort(raw_obj, {buffer_size}, {}, port);
            } else {
                pm.addDownstreamPort(raw_obj, {buffer_size}, {}, port);
            }
            return true;
        }
        return false;
    };

    auto port_creations =
        resolver.resolveConnections(deduplicated_connections, module_instances, createPortFunc);

    // 创建端口
    for (const auto& info : port_creations) {
        auto it = object_instances.find(info.owner_name);
        if (it != object_instances.end() && it->second && it->second->hasPortManager()) {
            auto& pm = it->second->getPortManager();
            SimObject* raw_obj = it->second.get();

            if (info.is_upstream) {
                auto* port =
                    pm.addUpstreamPort(raw_obj, info.buffer_sizes, info.priorities, info.port_name);
                if (port)
                    port->setDelay(info.latency);
            } else {
                auto* port = pm.addDownstreamPort(raw_obj, info.buffer_sizes, info.priorities,
                                                  info.port_name);
                if (port)
                    port->setDelay(info.latency);
            }
        }
    }

    // ========================
    // 6. 建立连接
    // ========================
    std::unordered_map<std::string, size_t> src_indices;
    std::unordered_map<std::string, size_t> dst_indices;
    std::set<std::pair<std::string, std::string>> processed_connections;

    for (auto& conn : deduplicated_connections) {
        if (!conn.contains("src") || !conn.contains("dst"))
            continue;

        std::string src_spec = conn["src"];
        std::string dst_spec = conn["dst"];
        int latency = conn.value("latency", 0);
        json exclude_list = conn.value("exclude", json::array());

        // ── D3(b)：父 inline `connections` 引用父自身 ⇒ 硬错误（ADR-X.22 D3）──
        //    ⚠️ 判定点 = **原始端点串**（展开**之前**）：Step 6 的端点展开恒走通配分支
        //    （`Wildcard::match(pattern, str)` 首参是**模式** ⇒ `match("*", spec)` 恒真；
        //    非 `regex:` 前缀 ⇒ 按字面匹配**实例名**）⇒ dotted 端点（`shell.pkt_out`）
        //    **永不进入** `src_names` ⇒ 在展开**之后**判定**永不触发**
        //    （实测：判据红且消息未出现 ⇒ 定位到此处）。
        //    ⚠️ 仅**内层** factory 判定（`host_ != nullptr`）：内层处理的是**父的
        //    inline `connections`**（父的子命名空间）；顶层 `connections` 引用顶层模块合法。
        //    ⛔ 仅判**字面**端点（`group:` / `regex:` 前缀除外）+「本层无同名实例」
        //    ⇒ 子模块与父同名时**不误伤**（零误伤面）。
        if (host_ != nullptr) {
            auto is_literal = [](const std::string& s) {
                return !ModuleGroup::isGroupReference(s) && !RegexMatcher::isRegexPattern(s);
            };
            auto names_host = [&](const std::string& s) {
                auto [m, p] = parsePortSpec(s);
                return m == host_->getName() &&
                       module_instances.find(m) == module_instances.end() &&
                       object_instances.find(m) == object_instances.end();
            };
            // ADR-X.25 planner 收窄（split §4.3）：嵌套 inline connections 引用祖先/根 ⇒ 硬错误
            auto names_ancestor = [&](const std::string& s) {
                auto [m, p] = parsePortSpec(s);
                if (m.empty() || m == host_->getName())
                    return false;
                if (module_instances.find(m) != module_instances.end() ||
                    object_instances.find(m) != object_instances.end())
                    return false;
                for (const auto& a : g_assembly_module_path) {
                    if (a == m)
                        return true;
                }
                for (SimObject* a = host_->get_parent(); a != nullptr; a = a->get_parent()) {
                    if (a->getName() == m)
                        return true;
                }
                return false;
            };
            if (is_literal(src_spec) && names_host(src_spec)) {
                fail_hard("父 inline connections 不得引用父自身: " + src_spec);
                continue;
            }
            if (is_literal(dst_spec) && names_host(dst_spec)) {
                fail_hard("父 inline connections 不得引用父自身: " + dst_spec);
                continue;
            }
            if (is_literal(src_spec) && names_ancestor(src_spec)) {
                fail_hard("父 inline connections 不得引用祖先/根: " + src_spec);
                continue;
            }
            if (is_literal(dst_spec) && names_ancestor(dst_spec)) {
                fail_hard("父 inline connections 不得引用祖先/根: " + dst_spec);
                continue;
            }
        }

        std::vector<std::string> src_names, dst_names;

        // 处理通配符和组连接
        if (ModuleGroup::isGroupReference(src_spec)) {
            src_names = ModuleGroup::resolve(src_spec);
            // ── B-7 判定点（ADR-X.22 V22-21）：`group:` 命中**歧义名** ⇒ 跨壳错连 ⇒ 硬错误 ──
            //    ⚠️ `group:` 走 `ModuleGroup` 的**当前装配域**实例表（同名跨 owner 共存，
            //    合并视图按 owner 升序去重）⇒ 命中歧义名会连到**另一棵子树**的同名实例
            //    ⇒ 必须在**用点**拦截。（数据源自 `ADR-X.24` D1 起为装配域，⛔ 非进程级全局表）
            for (const auto& n : src_names) {
                // ⚠️ 按**实例名部分**比较（ADR-X.22 2026-12-11 候选集 SU「裁决二」判定点）：
                //    resolve 结果可能是 dotted（`dup.pkt_out`）⇒ 取实例名部分，否则漏判。
                const std::string instance_part = parsePortSpec(n).first;
                if (ambiguous_names.count(instance_part)) {
                    fail_hard("group: 引用命中跨层同名实例 '" + instance_part +
                              "' ⇒ 跨壳错连（拒绝）");
                }
            }
        } else if (RegexMatcher::isRegexPattern(src_spec) || Wildcard::match("*", src_spec)) {
            for (auto& [name, obj] : object_instances) {
                if (RegexMatcher::match(src_spec, name)) {
                    src_names.push_back(name);
                }
            }
            // TlmUnit 端点（L1）直通：dotted spec 指向壳**自身**的 Packet 端口
            if (is_tlm_unit_spec(src_spec) &&
                std::find(src_names.begin(), src_names.end(), src_spec) == src_names.end()) {
                src_names.push_back(src_spec);
            }
        } else {
            src_names.push_back(src_spec);
        }

        if (ModuleGroup::isGroupReference(dst_spec)) {
            dst_names = ModuleGroup::resolve(dst_spec);
            // ── B-7 判定点（dst 侧）：同 src 侧 ──
            for (const auto& n : dst_names) {
                // ⚠️ 同 src 侧：按**实例名部分**比较（dotted 成员）
                const std::string instance_part = parsePortSpec(n).first;
                if (ambiguous_names.count(instance_part)) {
                    fail_hard("group: 引用命中跨层同名实例 '" + instance_part +
                              "' ⇒ 跨壳错连（拒绝）");
                }
            }
        } else if (RegexMatcher::isRegexPattern(dst_spec) || Wildcard::match("*", dst_spec)) {
            for (auto& [name, obj] : object_instances) {
                if (RegexMatcher::match(dst_spec, name)) {
                    dst_names.push_back(name);
                }
            }
            // TlmUnit 端点（L1）直通：dotted spec 指向壳**自身**的 Packet 端口
            if (is_tlm_unit_spec(dst_spec) &&
                std::find(dst_names.begin(), dst_names.end(), dst_spec) == dst_names.end()) {
                dst_names.push_back(dst_spec);
            }
        } else {
            dst_names.push_back(dst_spec);
        }

        src_names = filterExcluded(src_names, exclude_list);
        dst_names = filterExcluded(dst_names, exclude_list);

        for (const std::string& src_full : src_names) {
            auto [src_module_name, src_port_name] = parsePortSpec(src_full);

            MasterPort* src_port = nullptr;
            bool src_hard_fail = false;
            const DeepTlmResolved src_deep = deep_resolve_tlm(src_full);
            if (src_deep.applicable) {
                if (!src_deep.ok) {
                    fail_hard(src_deep.error);
                    src_hard_fail = true;
                } else if (!src_deep.initiator) {
                    fail_hard("TlmUnit 角色错配（src 须为 Initiator）: " + src_full);
                    src_hard_fail = true;
                } else {
                    src_port = src_deep.initiator;
                }
            } else if (auto mod_it = module_instances.find(src_module_name);
                       mod_it != module_instances.end() && !src_port_name.empty()) {
                std::string internal_path = mod_it->second->findInternalPath(src_port_name);
                if (!internal_path.empty()) {
                    auto [internal_owner, internal_port] = parsePortSpec(internal_path);
                    auto obj_it = object_instances.find(internal_owner);
                    if (obj_it != object_instances.end() && obj_it->second &&
                        obj_it->second->hasPortManager()) {
                        src_port = dynamic_cast<MasterPort*>(
                            obj_it->second->getPortManager().getDownstreamPort(internal_port));
                    }
                } else if (auto* tlm = dynamic_cast<TlmUnit*>(mod_it->second)) {
                    // ── L1（TlmUnit 自身 Packet 端口；ADR-X.22 D3 · F-2 fallback）──
                    //    业务单元在**构造期**用 mirrorExisting*Port 注册的端口。
                    if (is_all_digits(src_port_name)) {
                        // PPR-03：纯数字标签 ⇒ 硬错误（⛔ 不解释为 Step 7b 端口索引）
                        fail_hard("TlmUnit 端口标签不得为纯数字（⛔ 不作 ChStream 端口索引）: " +
                                  src_full);
                        src_hard_fail = true;
                    } else {
                        src_port = tlm->getPortManager().getDownstreamPort(src_port_name);
                        if (!src_port) {
                            // 硬错误：TlmUnit 端点未解析 ⇒ ⛔ 不落 wildcard 默认端口
                            fail_hard("TlmUnit 端点未解析（端口标签不存在）: " + src_full);
                            src_hard_fail = true;
                        } else if (!dynamic_cast<cpptlm::TlmUnitPacketPortInitiator*>(src_port)) {
                            // 端口级类型判定（AC-8）：L1 出向端点必须是 TlmUnitPacketPort*。
                            // 落在**端点解析/分类阶段**（⛔ 不能只在环检测图构造处判 ——
                            // 另一端非 TlmUnit 时不进图 ⇒ 会漏报）。
                            fail_hard("TlmUnit 端点 '" + src_full +
                                      "' 解析为裸 MasterPort（须为 TlmUnitPacketPortInitiator）");
                            src_hard_fail = true;
                        }
                    }
                }
            } else if (!src_port_name.empty()) {
                if (auto obj_it = object_instances.find(src_module_name);
                    obj_it != object_instances.end() && obj_it->second) {
                    src_port = dynamic_cast<MasterPort*>(
                        obj_it->second->getPortManager().getDownstreamPort(src_port_name));
                    if (!src_port && dynamic_cast<TlmUnit*>(obj_it->second.get())) {
                        fail_hard("TlmUnit 端点未解析（端口标签不存在）: " + src_full);
                        src_hard_fail = true;
                    }
                }
            } else if (auto obj_it = object_instances.find(src_module_name);
                       obj_it != object_instances.end() && obj_it->second) {
                // PPR-15：通配 / group 展开命中 TlmUnit ⇒ 硬错误，⛔ 不建默认端口
                if (dynamic_cast<TlmUnit*>(obj_it->second.get())) {
                    fail_hard("通配/group 展开命中 TlmUnit 实例（未指定端口标签）: " +
                              src_module_name);
                    src_hard_fail = true;
                } else {
                    // Wildcard/group expansion: create default downstream port
                    src_port = obj_it->second->getPortManager().addDownstreamPort(
                        obj_it->second.get(), {4}, {}, src_module_name);
                }
            }
            if (src_hard_fail)
                continue;

            for (const std::string& dst_full : dst_names) {
                auto [dst_module_name, dst_port_name] = parsePortSpec(dst_full);

                SlavePort* dst_port = nullptr;
                bool dst_hard_fail = false;
                const DeepTlmResolved dst_deep = deep_resolve_tlm(dst_full);
                if (dst_deep.applicable) {
                    if (!dst_deep.ok) {
                        fail_hard(dst_deep.error);
                        dst_hard_fail = true;
                    } else if (!dst_deep.target) {
                        fail_hard("TlmUnit 角色错配（dst 须为 Target）: " + dst_full);
                        dst_hard_fail = true;
                    } else {
                        dst_port = dst_deep.target;
                    }
                } else if (auto mod_it = module_instances.find(dst_module_name);
                           mod_it != module_instances.end() && !dst_port_name.empty()) {
                    std::string internal_path = mod_it->second->findInternalPath(dst_port_name);
                    if (!internal_path.empty()) {
                        auto [internal_owner, internal_port] = parsePortSpec(internal_path);
                        auto obj_it = object_instances.find(internal_owner);
                        if (obj_it != object_instances.end() && obj_it->second &&
                            obj_it->second->hasPortManager()) {
                            dst_port = dynamic_cast<SlavePort*>(
                                obj_it->second->getPortManager().getUpstreamPort(internal_port));
                        }
                    } else if (auto* tlm = dynamic_cast<TlmUnit*>(mod_it->second)) {
                        // ── L1（TlmUnit 自身 Packet 端口；ADR-X.22 D3 · F-2 fallback）──
                        if (is_all_digits(dst_port_name)) {
                            // PPR-03：纯数字标签 ⇒ 硬错误（⛔ 不解释为 Step 7b 端口索引）
                            fail_hard(
                                "TlmUnit 端口标签不得为纯数字（⛔ 不作 ChStream 端口索引）: " +
                                dst_full);
                            dst_hard_fail = true;
                        } else {
                            dst_port = tlm->getPortManager().getUpstreamPort(dst_port_name);
                            if (!dst_port) {
                                fail_hard("TlmUnit 端点未解析（端口标签不存在）: " + dst_full);
                                dst_hard_fail = true;
                            } else if (!dynamic_cast<cpptlm::TlmUnitPacketPortTarget*>(dst_port)) {
                                // 端口级类型判定（AC-8）：L1 入向端点必须是 TlmUnitPacketPort*。
                                fail_hard("TlmUnit 端点 '" + dst_full +
                                          "' 解析为裸 SlavePort（须为 TlmUnitPacketPortTarget）");
                                dst_hard_fail = true;
                            }
                        }
                    }
                } else if (!dst_port_name.empty()) {
                    if (auto obj_it = object_instances.find(dst_module_name);
                        obj_it != object_instances.end() && obj_it->second) {
                        dst_port = dynamic_cast<SlavePort*>(
                            obj_it->second->getPortManager().getUpstreamPort(dst_port_name));
                        if (!dst_port && dynamic_cast<TlmUnit*>(obj_it->second.get())) {
                            fail_hard("TlmUnit 端点未解析（端口标签不存在）: " + dst_full);
                            dst_hard_fail = true;
                        }
                    }
                } else if (auto obj_it = object_instances.find(dst_module_name);
                           obj_it != object_instances.end() && obj_it->second) {
                    // PPR-15：通配 / group 展开命中 TlmUnit ⇒ 硬错误，⛔ 不建默认端口
                    if (dynamic_cast<TlmUnit*>(obj_it->second.get())) {
                        fail_hard("通配/group 展开命中 TlmUnit 实例（未指定端口标签）: " +
                                  dst_module_name);
                        dst_hard_fail = true;
                    } else {
                        // Wildcard/group expansion: create default upstream port
                        dst_port = obj_it->second->getPortManager().addUpstreamPort(
                            obj_it->second.get(), {4}, {}, dst_module_name);
                    }
                }
                if (dst_hard_fail)
                    continue;

                if (src_port && dst_port) {
                    auto conn_key = std::make_pair(src_full, dst_full);
                    if (processed_connections.count(conn_key)) {
                        DPRINTF(CONN, "[CONN] Skipped duplicate connection %s -> %s\n",
                                src_full.c_str(), dst_full.c_str());
                    } else {
                        // ── B-9：两端 isBound() 守卫（ADR-X.15 决策 2b；⛔ 不得降级为 warning）──
                        const bool src_bound = src_port->isBound();
                        const bool dst_bound = dst_port->isBound();
                        if (src_bound || dst_bound) {
                            // ⛔ 两端侧别都进消息（AC-5：stderr 须同时含 `src` 与 `dst` 字面）
                            // ⚠️ 消息**带绑定来源**（ADR-X.22 D3b：⛔ 不得只用 isBound() 单布尔
                            //    ⇒
                            //    「壳自接（shell-hook）」与「外层双写（outer-exposed）」必须可区分）。
                            fail_hard(std::string("端口已被绑定，拒绝静默覆盖既有 PortPair（src ") +
                                      (src_bound ? describe_bind(src_port) : "未绑定") + " / dst " +
                                      (dst_bound ? describe_bind(dst_port) : "未绑定") +
                                      "）: " + src_full + " -> " + dst_full);
                            continue; // 不建 pair / 不 setDelay / 不 insert processed
                        }
                        processed_connections.insert(conn_key);
                        port_pairs_.push_back(std::make_unique<PortPair>(
                            src_port, dst_port,
                            layer_source(src_deep.used_alias || dst_deep.used_alias)));
                        src_port->setDelay(latency);
                        DPRINTF(CONN, "[CONN] Connected %s -> %s (latency=%d)\n", src_full.c_str(),
                                dst_full.c_str(), latency);
                    }
                } else if (!src_port) {
                    DPRINTF(CONN, "[WARN] Source port not found: %s\n", src_full.c_str());
                } else if (!dst_port) {
                    DPRINTF(CONN, "[WARN] Destination port not found: %s\n", dst_full.c_str());
                }
            }
        }
    }

    // ========================
    // 7. 为 ChStream 模块注入 StreamAdapter（多端口感知）
    // ========================
    // 7a. 为每个 ChStream 模块创建适配器和端口
    using ChStreamInitiatorPtr = cpptlm::ChStreamInitiatorPort*;
    using ChStreamTargetPtr = cpptlm::ChStreamTargetPort*;
    std::unordered_map<std::string, cpptlm::StreamAdapterBase*> ch_adapters;
    std::unordered_set<std::string> instance_port_count_modules;
    std::unordered_map<std::string, std::vector<ChStreamInitiatorPtr>> ch_req_out;
    std::unordered_map<std::string, std::vector<ChStreamTargetPtr>> ch_resp_in;
    std::unordered_map<std::string, std::vector<ChStreamTargetPtr>> ch_req_in;
    std::unordered_map<std::string, std::vector<ChStreamInitiatorPtr>> ch_resp_out;

    auto& factory = ChStreamAdapterFactory::get();
    std::unordered_map<std::string, std::string> module_types;
    for (auto& mod : final_config["modules"]) {
        if (mod.contains("name") && mod.contains("type"))
            module_types[mod["name"]] = mod["type"];
    }

    for (auto& [name, obj_ptr] : object_instances) {
        if (!obj_ptr)
            continue;
        auto* ch_mod = dynamic_cast<ChStreamModuleBase*>(obj_ptr.get());
        if (!ch_mod)
            continue;

        const std::string& type = module_types[name];
        bool is_multi = factory.isMultiPort(type);
        bool is_dual = factory.isDualPort(type);
        const unsigned max_ports = is_multi || is_dual ? factory.getPortCount(type) : 1;
        unsigned n_ports = max_ports;

        if (!factory.knows(type)) {
            // B-3（ADR-X.22 V22-18）：leaf 类型未注册 `ChStreamAdapterFactory` ⇒ **硬错误**。
            // ⚠️ **作用域收窄**（per ADR F-10 / R9 的真实危害面 =「**壳无链路**」）：
            //    仅当本 factory 的宿主是 **TlmUnit 壳**时硬错误 —— 即「TlmUnit 内的 leaf」。
            //    ⛔ 顶层 ChStream 模块缺 adapter 不在此危害面内（例如只参与协议桥、
            //    不走 ChStream 数据面的模块）⇒ 维持既有 `DPRINTF + continue`（零回归）。
            if (host_ != nullptr && dynamic_cast<TlmUnit*>(host_) != nullptr) {
                // 失败路径的登记撤销由 `AssemblyScope` 析构按 `(owner, gen)` **整批**完成
                // （`ADR-X.24` D2 清理点 2）—— ⛔ 不再单名点摘（F-11 的根因）。
                fail_hard("TlmUnit leaf 模块 '" + name + "'（type '" + type +
                          "'）未注册 ChStreamAdapterFactory（leaf adapter 缺失 ⇒ 硬错误）");
                return false;
            }
            DPRINTF(MODULE, "[ERROR] No adapter factory for ChStream type: %s (%s)\n", type.c_str(),
                    name.c_str());
            continue;
        }

        // ── D4 / V16-7 实例级 port_count：读取 + 校验 + 只建前 K 组 ──
        bool has_instance_port_count = false;
        const auto& mod_cfg = ch_mod->get_config();
        if (mod_cfg.is_object() && mod_cfg.contains("port_count")) {
            has_instance_port_count = true;
            if (!factory.supportsInstancePortCount(type)) {
                fail_hard("module '" + name + "' (type '" + type +
                          "'): params.port_count is not supported for this type");
                return false;
            }
            const auto& pc = mod_cfg["port_count"];
            long long requested = -1;
            bool bad_type = false;
            if (pc.is_number_unsigned()) {
                const auto u = pc.get<unsigned long long>();
                if (u > max_ports) {
                    fail_hard("module '" + name + "' (type '" + type +
                              "'): params.port_count=" + std::to_string(u) + " out of range [1, " +
                              std::to_string(max_ports) + "]");
                    return false;
                }
                requested = static_cast<long long>(u);
            } else if (pc.is_number_integer()) {
                requested = pc.get<long long>();
            } else {
                bad_type = true;
            }
            if (bad_type || requested < 1 || requested > static_cast<long long>(max_ports)) {
                fail_hard("module '" + name + "' (type '" + type +
                          "'): invalid params.port_count (must be integer in [1, " +
                          std::to_string(max_ports) + "])");
                return false;
            }
            n_ports = static_cast<unsigned>(requested);
            if (n_ports < max_ports) {
                std::fprintf(stderr,
                             "[ModuleFactory] [WARN] module '%s' (type '%s'): params.port_count=%u "
                             "< MAX_N=%u (only first %u port groups active)\n",
                             name.c_str(), type.c_str(), n_ports, max_ports, n_ports);
            }
        }

        auto adapter = factory.create(type, obj_ptr.get());
        if (!adapter) {
            // B-3：同款硬错误（作用域同上）。
            if (host_ != nullptr && dynamic_cast<TlmUnit*>(host_) != nullptr) {
                // 失败撤销由 `AssemblyScope` 整批完成（ADR-X.24 D2 清理点 2）。
                fail_hard("TlmUnit leaf 模块 '" + name + "'（type '" + type +
                          "'）的 StreamAdapter 创建失败（leaf adapter 缺失 ⇒ 硬错误）");
                return false;
            }
            DPRINTF(MODULE, "[ERROR] Failed to create adapter for %s (type: %s)\n", name.c_str(),
                    type.c_str());
            continue;
        }

        if (has_instance_port_count) {
            adapter->set_active_port_count(n_ports);
            ch_mod->set_active_port_count(n_ports);
            instance_port_count_modules.insert(name);
        }

        // 创建 N 组端口（n_ports = 实例级 active；命名后缀按类型级 MAX_N 决定）
        auto& req_out_vec = ch_req_out[name];
        auto& resp_in_vec = ch_resp_in[name];
        auto& req_in_vec = ch_req_in[name];
        auto& resp_out_vec = ch_resp_out[name];
        req_out_vec.resize(n_ports);
        resp_in_vec.resize(n_ports);
        req_in_vec.resize(n_ports);
        resp_out_vec.resize(n_ports);

        for (unsigned i = 0; i < n_ports; i++) {
            std::string suffix = std::format("[{}]", i);

            req_out_vec[i] = new cpptlm::ChStreamInitiatorPort(
                name + ".req_out" + (max_ports > 1 ? suffix : ""), event_queue);
            resp_in_vec[i] = new cpptlm::ChStreamTargetPort(
                name + ".resp_in" + (max_ports > 1 ? suffix : ""), adapter, event_queue, i);
            req_in_vec[i] = new cpptlm::ChStreamTargetPort(
                name + ".req_in" + (max_ports > 1 ? suffix : ""), adapter, event_queue, i);
            resp_out_vec[i] = new cpptlm::ChStreamInitiatorPort(
                name + ".resp_out" + (max_ports > 1 ? suffix : ""), event_queue);

            ch_initiator_ports_.emplace_back(req_out_vec[i]);
            ch_target_ports_.emplace_back(resp_in_vec[i]);
            ch_target_ports_.emplace_back(req_in_vec[i]);
            ch_initiator_ports_.emplace_back(resp_out_vec[i]);

            // P0 D.1 fix: 让 SimModule::getInternalOutputPort 能查到 ChStream 端口
            // ch_mod 已是 dynamic_cast<ChStreamModuleBase*> 结果, 这里 cast 回 SimObject*
            // 因 ChStreamModuleBase : public SimObject
            if (auto* ch_obj = dynamic_cast<SimObject*>(ch_mod); ch_obj) {
                // 注意: 单端口模块的 port_manager 尚未创建, 直接调用 getPortManager()
                // 触发 lazy-create; 多端口模块首次 mirror 后已存在, 后续调用复用同一实例.
                auto& pm = ch_obj->getPortManager();
                std::string mirror_suffix = (max_ports > 1)
                                                ? (std::string("[") + std::to_string(i) + "]")
                                                : std::string("");
                pm.mirrorExistingDownstreamPort("req_out" + mirror_suffix, req_out_vec[i]);
                pm.mirrorExistingUpstreamPort("resp_in" + mirror_suffix, resp_in_vec[i]);
                pm.mirrorExistingUpstreamPort("req_in" + mirror_suffix, req_in_vec[i]);
                pm.mirrorExistingDownstreamPort("resp_out" + mirror_suffix, resp_out_vec[i]);
            }
        }

        // 注入 StreamAdapter（区分单端口 / 多端口 / 双端口）
        if (is_dual) {
            // 双端口非对称：组 0 = PE 侧，组 1 = Network 侧
            auto* dual = static_cast<cpptlm::DualPortStreamAdapter<
                ChStreamModuleBase, bundles::CacheReqBundle, bundles::CacheRespBundle,
                bundles::NoCFlitBundle, bundles::NoCFlitBundle>*>(adapter);
            if (dual) {
                dual->bind_pe_ports(req_out_vec[0], resp_in_vec[0], resp_out_vec[0], req_in_vec[0]);
                dual->bind_net_ports(req_out_vec[1], resp_in_vec[1], resp_out_vec[1],
                                     req_in_vec[1]);
            }
            ch_mod->set_stream_adapter(adapter);
            DPRINTF(MODULE, "[ChStream] Created DualPort adapter for %s (type: %s, PE+Net)\n",
                    name.c_str(), type.c_str());
        } else if (is_multi) {
            for (unsigned i = 0; i < n_ports; i++) {
                adapter->bind_port_pair(i, req_out_vec[i], resp_in_vec[i], resp_out_vec[i],
                                        req_in_vec[i]);
            }
            ch_mod->set_stream_adapter(adapter);
            DPRINTF(MODULE, "[ChStream] Created multi-port adapter for %s (%u ports, type: %s)\n",
                    name.c_str(), n_ports, type.c_str());
        } else {
            adapter->bind_ports(req_out_vec[0], resp_in_vec[0], resp_out_vec[0], req_in_vec[0]);
            ch_mod->set_stream_adapter(adapter);
            DPRINTF(MODULE, "[ChStream] Created SinglePort adapter for %s (type: %s)\n",
                    name.c_str(), type.c_str());
        }

        ch_adapters[name] = adapter;
        stream_adapters_.emplace_back(adapter);
    }

    // ========================
    // 7.5 协议桥装配(per `cpptlm-cep-cohif-carrier` Phase 3 / 判据 CC-05)
    // ========================
    //
    // 配置形态(挂在**既有** `cep` 段下 —— **零新增** JSON 顶层段):
    //   "cep": {
    //     "protocol_instances": "include/tlm_legacy/cep/protocol_instances.json",
    //     "bridges": [
    //       { "name": "moesi_gpu_cohif", "protocol_instance": "moesi_gpu",
    //         "bridge_id": 1, "modules": ["pe0", "pe1"] }
    //     ]
    //   }
    //
    // 校验(任一不过 ⇒ 装配失败):
    //   ① 配置引用的桥名**未注册**        ⇒ 红(CC-05 ② 的反面:引用了不存在的桥)
    //   ② `protocol_id_` 与实例声明的 `family` 编号**不符** ⇒ 红(CC-05 ④)
    //   ③ 两个被消费的桥 `bridge_id_` **重复**   ⇒ 红(CC-05 ④)
    //   ④ 桥元数据自检不过(`protocol_id_`/`bridge_id_` 为 0) ⇒ 红(CC-05 ④)
    //   ⑤ 目标模块不存在 / 不支持桥挂载        ⇒ 红
    //   ⑥ **结构性关口**(循环**之前**执行,先于 ① ~ ⑤):同一模块属**多个** bridge
    //      entry ⇒ 模块的 `bridge_` 单槽会被**后挂的桥静默覆盖** ⇒ 红(`[BSS-01]`)
    //      ⇒ 判据实现在 `tlm_legacy/cep/bridge_module_membership.hh`(**唯一实现**,
    //      与装配闸共用 ⇒ 禁双实现,per 本文件 `:173` 的纪律)
    //
    // ⚠️ **共享语义**(per CC-03 ③):一个 bridge 条目的 `modules` 可列**多个**模块
    //    ⇒ **同一个桥实例**被挂到多个 PE ⇒ 满足「同一 `ProtocolBridgeEr*` 可被
    //    多个具体桥实例共享」。`bridge_id_` 唯一性针对的是**桥条目**(桥实例)而非
    //    挂载点 ⇒ 两者不冲突。
    //
    // ⚠️ **「死桥」不判红**(per CC-05 反向 fixture 的形态说明):多拓扑共用同一
    //    进程级注册表时,某个拓扑不引用全部桥是**正常**的 ⇒ 强制失败会误伤。
    //    ⇒ 以**清单**(`unconsumed_bridges()`)暴露,由判据测试断言其非空。
    bool bridge_failed = false;
    {
        consumed_bridges_.clear();
        const bool has_bridge_section = final_config.is_object() && final_config.contains("cep") &&
                                        final_config["cep"].is_object() &&
                                        final_config["cep"].contains("bridges");
        if (has_bridge_section) {
            const auto& bsec = final_config["cep"]["bridges"];
            if (!bsec.is_array()) {
                std::fprintf(stderr, "[ModuleFactory] `cep.bridges` 必须是数组(实际为 %s)\n",
                             std::string(bsec.type_name()).c_str());
                bridge_failed = true;
            } else {
                // ── ⑥ 结构性关口:**循环之前**执行(先于 ① ~ ⑤)──────────────
                // 同一模块属**多个** bridge entry ⇒ 模块的 `bridge_` 单槽会被
                // **后挂的桥静默覆盖** ⇒ 装配失败(`[BSS-01]` 归因)。
                //
                // ⚠️ **失败原子性(限桥层)**:本关口在挂载循环**之前** ⇒ 循环不进入
                //    ⇒ **零桥挂载**(不产生被覆盖的 `bridge_` 单槽)。
                //    ⛔ 但**不等于「零副作用」** —— 本 `return false` 发生在对象已创建
                //    之后(`object_instances` 局部量在函数末尾才 move / 模块已注册 /
                //    Step 7 已注入 adapter)⇒ **不新增回滚机制**
                //    (与既有 `bridge_failed` 早退路径同性质)。
                //
                // ⚠️ **诊断信息**:本关口**短路** ⇒ 同一 config 若同时违反 ① ~ ⑤,
                //    **只报** `[BSS-01]` 一类原因 ⇒ 优先级 = 结构性关口先于逐条桥校验。
                //
                // ⚠️ **与装配闸的口径一致**:判据在 `tlm_legacy/cep/bridge_module_membership.hh`
                //    (**唯一实现**,禁复制)⇒ 无 entry 内去重 ⇒ 跨 entry 重叠与
                //    单 entry 内重复**都**命中。
                {
                    const auto conflicts = tlm::cep::find_bridge_module_conflicts(bsec);
                    if (!conflicts.empty()) {
                        for (const auto& [mod_name, n] : conflicts) {
                            std::fprintf(
                                stderr, "[ModuleFactory] %s\n",
                                tlm::cep::bridge_module_conflict_message(mod_name, n).c_str());
                        }
                        std::fprintf(stderr,
                                     "[ModuleFactory] 协议桥装配失败(同一模块属多个 bridge entry"
                                     " ⇒ `bridge_` 单槽会被静默覆盖)\n");
                        return false;
                    }
                }

                // 协议实例声明 —— 与 Step 0.25 的 gate **同一份**解析(不重复实现)
                const tlm::cep::ChannelDeclaration decl =
                    tlm::cep::parse_channel_declaration_from_config(final_config);

                auto& registry = get_bridges();
                std::vector<std::pair<std::uint16_t, std::string>> used_bridge_ids;
                // SSP 生产接线（L3 · per change `cep-ssp-l3-wiring`）的收集面：
                //   · `cep_user_ssp_ids` = 本 config 内 user-defined 桥声明的 ssp_id 集合
                //   · `injected_ssp_engines` = 已完成注入的引擎（收尾 post-pass 用）
                std::set<std::string> cep_user_ssp_ids;
                std::set<tlm::cep::SspDrivenProtocolEngine*> injected_ssp_engines;

                for (const auto& b : bsec) {
                    if (!b.is_object()) {
                        std::fprintf(stderr, "[ModuleFactory] `cep.bridges` 元素必须是对象\n");
                        bridge_failed = true;
                        continue;
                    }
                    const std::string bname = b.contains("name") && b["name"].is_string()
                                                  ? b["name"].get<std::string>()
                                                  : std::string();
                    if (bname.empty()) {
                        std::fprintf(stderr,
                                     "[ModuleFactory] `cep.bridges` 条目缺少非空的 `name`\n");
                        bridge_failed = true;
                        continue;
                    }
                    std::uint8_t expected_protocol_id = 0; // 0 = 未声明 protocol_instance
                    const auto it = registry.find(bname);
                    if (it == registry.end()) {
                        std::fprintf(stderr, "[ModuleFactory] 桥 `%s` 未注册(引用了不存在的桥)\n",
                                     bname.c_str());
                        bridge_failed = true;
                        continue;
                    }
                    cpptlm::ProtocolBridgeEr* raw = it->second ? it->second() : nullptr;
                    if (!raw) {
                        std::fprintf(stderr, "[ModuleFactory] 桥 `%s` 的 factory 返回空指针\n",
                                     bname.c_str());
                        bridge_failed = true;
                        continue;
                    }
                    std::unique_ptr<cpptlm::ProtocolBridgeEr> bridge(raw);

                    // ── `bridge_id`:JSON 显式给,否则自动分配未占用的最小正整数 ──
                    if (b.contains("bridge_id")) {
                        if (!b["bridge_id"].is_number_integer()) {
                            std::fprintf(stderr,
                                         "[ModuleFactory] 桥 `%s` 的 `bridge_id` 不是整数\n",
                                         bname.c_str());
                            bridge_failed = true;
                            continue;
                        }
                        const long long v = b["bridge_id"].get<long long>();
                        if (v <= 0 || v > 0xFFFF) {
                            std::fprintf(
                                stderr,
                                "[ModuleFactory] 桥 `%s` 的 `bridge_id` 越界(须 1..65535)\n",
                                bname.c_str());
                            bridge_failed = true;
                            continue;
                        }
                        bridge->set_bridge_id(static_cast<std::uint16_t>(v));
                    } else {
                        std::uint16_t cand = 1;
                        while (std::any_of(used_bridge_ids.begin(), used_bridge_ids.end(),
                                           [cand](const std::pair<std::uint16_t, std::string>& e) {
                                               return e.first == cand;
                                           }))
                            ++cand;
                        bridge->set_bridge_id(cand);
                    }

                    // ── `protocol_id` ← 实例声明的 `family` 编号(per CC-05 ④)──
                    // ⚠️ `bridge_ssp_id` 非空 ⇔ 本桥绑定的是 **user-defined SSP 实例**
                    //    （`protocol_version` 形态 `user:<ssp-id>`）⇒ 驱动 Step 7.5 的
                    //    SSP 生产接线（per change `cep-ssp-l3-wiring` · ADR-CEP-24 SU#9）。
                    std::string bridge_ssp_id;
                    if (b.contains("protocol_instance")) {
                        const std::string pid = b["protocol_instance"].is_string()
                                                    ? b["protocol_instance"].get<std::string>()
                                                    : std::string();
                        const tlm::cep::DeclaredInstance* inst = nullptr;
                        for (const auto& di : decl.instances) {
                            if (di.id == pid) {
                                inst = &di;
                                break;
                            }
                        }
                        if (!inst) {
                            std::fprintf(stderr,
                                         "[ModuleFactory] 桥 `%s` 引用的协议实例 `%s` 不存在\n",
                                         bname.c_str(), pid.c_str());
                            bridge_failed = true;
                            continue;
                        }
                        tlm::cep::ProtocolFamily fam{};
                        if (!tlm::cep::protocol_family_from_name(inst->family, fam)) {
                            std::fprintf(stderr,
                                         "[ModuleFactory] 桥 `%s` 的实例 `%s` 的 `family` "
                                         "非法或未声明: `%s`\n",
                                         bname.c_str(), pid.c_str(), inst->family.c_str());
                            bridge_failed = true;
                            continue;
                        }
                        expected_protocol_id = tlm::cep::protocol_family_id(fam);
                        // ⛔ 复用**唯一实现** `ssp::user_protocol_version_target`
                        //    （`include/tlm_legacy/cep/ssp_loader.hh`）—— `test_cep_schema.cc`
                        //    有「生产层至多一处 `user:` 判定」判据 ⇒ 禁复制前缀判定。
                        bridge_ssp_id =
                            tlm::cep::ssp::user_protocol_version_target(inst->protocol_version);
                        if (!bridge_ssp_id.empty())
                            cep_user_ssp_ids.insert(bridge_ssp_id);
                        // 桥自带了 `protocol_id_` 且与族编号不符 ⇒ 判据函数会报红;
                        // 未自带 ⇒ 由装配期按族编号填入(避免人肉填错)。
                        if (bridge->protocol_id() == 0)
                            bridge->set_protocol_id(expected_protocol_id);
                    }

                    // ── 元数据自检(per CC-05 ④)—— 调**同一份**判据函数 ──
                    std::string why;
                    if (!validate_bridge_metadata(bridge.get(), expected_protocol_id, &why)) {
                        std::fprintf(stderr, "[ModuleFactory] 桥 `%s` 元数据不合规:%s\n",
                                     bname.c_str(), why.c_str());
                        bridge_failed = true;
                        continue;
                    }

                    // ── `bridge_id_` 唯一(同一 ModuleFactory 内不重复,per CC-05 ④)──
                    if (!check_bridge_id_collision(used_bridge_ids, bridge->bridge_id(), bname,
                                                   &why)) {
                        std::fprintf(stderr, "[ModuleFactory] %s\n", why.c_str());
                        bridge_failed = true;
                        continue;
                    }
                    used_bridge_ids.emplace_back(bridge->bridge_id(), bname);

                    // ── 注入到目标模块(可多个 ⇒ CC-03 ③ 的共享)──
                    if (!b.contains("modules") || !b["modules"].is_array() ||
                        b["modules"].empty()) {
                        std::fprintf(stderr, "[ModuleFactory] 桥 `%s` 缺少非空的 `modules`\n",
                                     bname.c_str());
                        bridge_failed = true;
                        continue;
                    }
                    bool injected = false;
                    for (const auto& m : b["modules"]) {
                        if (!m.is_string()) {
                            std::fprintf(stderr,
                                         "[ModuleFactory] 桥 `%s` 的 `modules` 元素不是字符串\n",
                                         bname.c_str());
                            bridge_failed = true;
                            break;
                        }
                        const std::string mname = m.get<std::string>();
                        // ⚠️ 用**局部** `object_instances` —— member `instances` 在本函数
                        //    末尾才 `= std::move(object_instances)`(Step 7.5 之前为空)。
                        const auto mit = object_instances.find(mname);
                        if (mit == object_instances.end()) {
                            std::fprintf(stderr, "[ModuleFactory] 桥 `%s` 的目标模块 `%s` 不存在\n",
                                         bname.c_str(), mname.c_str());
                            bridge_failed = true;
                            break;
                        }
                        auto* ch_mod = dynamic_cast<ChStreamModuleBase*>(mit->second.get());
                        if (!ch_mod) {
                            std::fprintf(
                                stderr,
                                "[ModuleFactory] 桥 `%s` 的目标模块 `%s` 不是 ChStream 模块\n",
                                bname.c_str(), mname.c_str());
                            bridge_failed = true;
                            break;
                        }
                        if (!ch_mod->attach_protocol_bridge(bridge.get())) {
                            std::fprintf(stderr,
                                         "[ModuleFactory] 桥 `%s` 的目标模块 `%s` 不支持桥挂载\n",
                                         bname.c_str(), mname.c_str());
                            bridge_failed = true;
                            break;
                        }
                        // ── SSP 生产接线（L3 · per `ADR-CEP-24` SU#9）──────────────
                        //   ⛔ 触发条件 = **桥实例的 `protocol_version` 形态**
                        //      （⛔ 不是「`params.ssp_id` 非空」—— 否则 repo-derived
                        //      SSP（`mesif_ssp` 等）会被注入，并因映射件里没有它的条目
                        //      而 `SSPENG-01` 由绿转红）。
                        //   ⛔ 引擎不读文件 ⇒ 读取与注入都是装配方的职责。
                        if (auto* ssp_eng =
                                dynamic_cast<tlm::cep::SspDrivenProtocolEngine*>(ch_mod)) {
                            if (bridge_ssp_id.empty()) {
                                // 非 user-defined 桥 ⇒ 本 change 作用域外
                                // ⇒ 不注入（由收尾 post-pass 统一记 `out_of_scope`）。
                            } else if (ssp_eng->ssp_id() != bridge_ssp_id) {
                                std::fprintf(stderr,
                                             "[ModuleFactory] [SSP-L3] ssp_id mismatch: "
                                             "engine=%s bridge=%s (module=%s)\n",
                                             ssp_eng->ssp_id().c_str(), bridge_ssp_id.c_str(),
                                             mname.c_str());
                                bridge_failed = true;
                                break;
                            } else {
                                json ev_doc;
                                std::string ev_err;
                                if (!tlm::cep::detail::read_json_file(ssp_eng->event_map_ref(),
                                                                      ev_doc, ev_err)) {
                                    std::fprintf(stderr,
                                                 "[ModuleFactory] [SSP-L3] event_map 不可读: %s "
                                                 "(module=%s)\n",
                                                 ev_err.c_str(), mname.c_str());
                                    bridge_failed = true;
                                    break;
                                }
                                std::string inj_err;
                                if (!ssp_eng->set_ssp_tables(cep_ssps_doc, ev_doc, bridge_ssp_id,
                                                             &inj_err)) {
                                    std::fprintf(stderr,
                                                 "[ModuleFactory] [SSP-L3] 注入失败: %s (%s) "
                                                 "(module=%s)\n",
                                                 ssp_eng->error_code().c_str(), inj_err.c_str(),
                                                 mname.c_str());
                                    bridge_failed = true;
                                    break;
                                }
                                injected_ssp_engines.insert(ssp_eng);
                            }
                        }
                        injected = true;
                    }
                    if (!injected)
                        continue;

                    consumed_bridges_.insert(bname);
                    protocol_bridges_.push_back(std::move(bridge));
                    DPRINTF(MODULE, "[Bridge] Mounted bridge %s (bridge_id=%u protocol_id=%u)\n",
                            bname.c_str(),
                            static_cast<unsigned>(protocol_bridges_.back()->bridge_id()),
                            static_cast<unsigned>(protocol_bridges_.back()->protocol_id()));
                }

                // ── SSP 出口归类（V-24-18 ①/④ · 收尾 post-pass）─────────────────
                //   出口的**作用域判定**只能在这里做：引擎不知道桥实例的
                //   `protocol_version` 形态 ⇒ 「未注入（接线错误）」与「不在作用域」
                //   必须由持有实例声明的装配方区分（per `design.md` D-2.5/D-2.6）。
                for (const auto& [iname, iobj] : object_instances) {
                    auto* eng = dynamic_cast<tlm::cep::SspDrivenProtocolEngine*>(iobj.get());
                    if (eng == nullptr)
                        continue;
                    if (injected_ssp_engines.count(eng) != 0)
                        continue;
                    if (cep_user_ssp_ids.count(eng->ssp_id()) != 0) {
                        // ① 声明了 user-defined SSP 却**未**被注入 ⇒ 接线错误 ⇒ 判红
                        eng->mark_not_injected();
                        std::fprintf(stderr,
                                     "[ModuleFactory] [SSP-L3] 引擎 `%s` 声明了 user-defined SSP "
                                     "`%s` 但未被任何 user-defined 桥注入\n",
                                     iname.c_str(), eng->ssp_id().c_str());
                        bridge_failed = true;
                    } else {
                        // ④ 不在 L3 作用域（非 user-defined）⇒ ⛔ 不判红 · ⛔ 但不静默
                        eng->mark_out_of_scope();
                    }
                }
            }
        }
    }
    if (bridge_failed) {
        std::fprintf(stderr, "[ModuleFactory] 协议桥装配失败(见上方诊断)\n");
        return false;
    }

    // ========================
    // 8. 自动注册 StatGroup 到 StatsManager（Phase 0 修复）
    // ========================
    for (auto& [name, obj_ptr] : object_instances) {
        if (!obj_ptr)
            continue;
        auto* ch_mod = dynamic_cast<ChStreamModuleBase*>(obj_ptr.get());
        if (!ch_mod)
            continue;

        auto* stat_group = ch_mod->get_stats_group();
        if (stat_group) {
            std::string stats_path = ch_mod->get_stats_path();
            tlm_stats::StatsManager::instance().register_group(stat_group, stats_path);
            DPRINTF(MODULE, "[Stats] Registered %s -> %s\n", name.c_str(), stats_path.c_str());
        }
    }

    // 7b. 创建 PortPairs（支持端口索引语法：xbar.0 → xbar.req_in[0]）
    // DEF-02: 使用同一个 processed_connections 集合去重（Step 6 已填充）
    for (auto& conn : final_config["connections"]) {
        if (!conn.contains("src") || !conn.contains("dst"))
            continue;
        std::string src_full = conn["src"];
        std::string dst_full = conn["dst"];

        auto conn_key = std::make_pair(src_full, dst_full);
        if (processed_connections.count(conn_key)) {
            DPRINTF(CONN, "[ChStream] Skipped duplicate connection %s -> %s\n", src_full.c_str(),
                    dst_full.c_str());
            continue;
        }

        int latency = conn.value("latency", 0);
        auto [src_name, src_spec_raw] = parsePortSpec(src_full);
        auto [dst_name, dst_spec_raw] = parsePortSpec(dst_full);

        std::string src_spec = resolve_port_alias(src_spec_raw);
        std::string dst_spec = resolve_port_alias(dst_spec_raw);

        unsigned src_idx = 0, dst_idx = 0;
        if (!src_spec.empty() && std::isdigit(src_spec[0])) {
            bool all_digits = std::all_of(src_spec.begin(), src_spec.end(), ::isdigit);
            if (all_digits) {
                src_idx = std::stoul(src_spec);
            } else {
                DPRINTF(CONN,
                        "[WARN] Invalid port index '%s' (expected digits only), defaulting to 0\n",
                        src_spec.c_str());
            }
        }
        if (!dst_spec.empty() && std::isdigit(dst_spec[0])) {
            bool all_digits = std::all_of(dst_spec.begin(), dst_spec.end(), ::isdigit);
            if (all_digits) {
                dst_idx = std::stoul(dst_spec);
            } else {
                DPRINTF(CONN,
                        "[WARN] Invalid port index '%s' (expected digits only), defaulting to 0\n",
                        dst_spec.c_str());
            }
        }

        if (!validate_nic_pe_connection(module_types[src_name], src_idx, module_types[dst_name],
                                        dst_idx)) {
            connection_failed = true;
            continue;
        }

        // 单端口模块忽略端口索引
        if (ch_adapters.count(src_name) && !factory.isMultiPort(module_types[src_name]))
            src_idx = 0;
        if (ch_adapters.count(dst_name) && !factory.isMultiPort(module_types[dst_name]))
            dst_idx = 0;

        bool src_ch = (ch_adapters.count(src_name) > 0 && ch_req_out.count(src_name) &&
                       ch_req_out[src_name].size() > src_idx);
        bool dst_ch = (ch_adapters.count(dst_name) > 0 && ch_req_in.count(dst_name) &&
                       ch_req_in[dst_name].size() > dst_idx);

        // D4 / V16-7：配置了实例级 port_count 的模块，连接引用未激活端口索引
        // （idx >= K）⇒ 装配期硬错误；未配置 port_count 的模块维持既有端口解析语义。
        {
            const bool src_idx_oob = instance_port_count_modules.count(src_name) &&
                                     ch_adapters.count(src_name) && ch_req_out.count(src_name) &&
                                     ch_req_out[src_name].size() <= src_idx;
            const bool dst_idx_oob = instance_port_count_modules.count(dst_name) &&
                                     ch_adapters.count(dst_name) && ch_req_in.count(dst_name) &&
                                     ch_req_in[dst_name].size() <= dst_idx;
            if (src_idx_oob) {
                const std::size_t active = ch_req_out[src_name].size();
                fail_hard("连接引用未激活的端口索引: " + src_full + " -> " + dst_full + "（模块 '" +
                          src_name + "' req_out 仅 " + std::to_string(active) +
                          " 个激活端口，索引 " + std::to_string(src_idx) + " 越界）");
                continue;
            }
            if (dst_idx_oob) {
                const std::size_t active = ch_req_in[dst_name].size();
                fail_hard("连接引用未激活的端口索引: " + src_full + " -> " + dst_full + "（模块 '" +
                          dst_name + "' req_in 仅 " + std::to_string(active) +
                          " 个激活端口，索引 " + std::to_string(dst_idx) + " 越界）");
                continue;
            }
        }

        if (!src_ch || !dst_ch)
            continue;

        // Phase 3.2: L1/L2/L3 port compatibility check
        if (!check_port_compatibility(src_name, dst_name, src_idx, dst_idx, port_specs)) {
            connection_failed = true;
            continue;
        }

        // ── Step 7b 同型双绑守卫（ADR-X.22:296 / objective row 7 独立同型缺口）──
        // Step 6 已加两端 isBound 守卫（B-9）；Step 7b 建 pair 两处（请求腿 + 响应腿）
        // 此前无守卫 ⇒ 同一 ChStream 端口被二次 connection 引用时静默覆盖 PortPair。
        // 消息带绑定来源（ADR-X.22 D3b：⛔ 不得只用 isBound() 单布尔承载）。
        ChStreamInitiatorPtr src_req_port = ch_req_out[src_name][src_idx];
        ChStreamTargetPtr dst_req_port = ch_req_in[dst_name][dst_idx];
        ChStreamInitiatorPtr dst_resp_port = nullptr;
        ChStreamTargetPtr src_resp_port = nullptr;
        const bool has_resp_leg =
            ch_resp_out.count(dst_name) && ch_resp_out[dst_name].size() > dst_idx &&
            ch_resp_in.count(src_name) && ch_resp_in[src_name].size() > src_idx;
        if (has_resp_leg) {
            dst_resp_port = ch_resp_out[dst_name][dst_idx];
            src_resp_port = ch_resp_in[src_name][src_idx];
        }
        const bool src_req_bound = src_req_port->isBound();
        const bool dst_req_bound = dst_req_port->isBound();
        const bool resp_bound =
            has_resp_leg && (dst_resp_port->isBound() || src_resp_port->isBound());
        if (src_req_bound || dst_req_bound || resp_bound) {
            fail_hard(std::string("ChStream 端口已被绑定，拒绝静默覆盖既有 PortPair（src ") +
                      (src_req_bound ? describe_bind(src_req_port) : "未绑定") + " / dst " +
                      (dst_req_bound ? describe_bind(dst_req_port) : "未绑定") +
                      (resp_bound ? " / resp 已绑定" : "") + "）: " + src_full + " -> " + dst_full);
            continue;
        }

        processed_connections.insert(conn_key);

        // 请求路径: src → dst
        port_pairs_.push_back(
            std::make_unique<PortPair>(src_req_port, dst_req_port, layer_source(false)));
        src_req_port->setDelay(latency);
        DPRINTF(CONN, "[ChStream] Connected %s.req_out[%u] -> %s.req_in[%u] (latency=%d)\n",
                src_name.c_str(), src_idx, dst_name.c_str(), dst_idx, latency);

        // 响应路径: dst → src
        // P0-5b fix: count(name) 是键存在性(0/1),不是 vector 长度。
        // 旧代码 `count(dst_name) > dst_idx` 在 dst_idx >= 1 时永远 false,
        // 导致 xbar.resp_out[1/2/3] 永远没绑到 cpu1/2/3.resp_in,响应被丢弃。
        if (has_resp_leg) {
            port_pairs_.push_back(
                std::make_unique<PortPair>(dst_resp_port, src_resp_port, layer_source(false)));
            dst_resp_port->setDelay(latency);
            DPRINTF(CONN, "[ChStream] Connected %s.resp_out[%u] -> %s.resp_in[%u] (latency=%d)\n",
                    dst_name.c_str(), dst_idx, src_name.c_str(), src_idx, latency);
        }
    }

    // ========================
    // 7c. 创建 PortPairs（SimModule 暴露端口 ↔ 顶层 ChStream 端点）
    // ========================
    // per `docs/adr/ADR-X.15-simmodule-exposed-port-data-path.md`（Proposed）。
    //
    // ⚠️ **隔离**：本阶段只处理「至少一端是 SimModule 暴露标签」的 connection；
    //    两端都非 exposed ⇒ 直接 continue ⇒ 纯 ChStream 路径**零变化**（ADR 决策 4）。
    // ⚠️ **方向按内部端口后缀推导**（ADR 决策 2），⛔ 不得用暴露标签字面推断 ——
    //    承载请求的 exposed **output**（如 CpuCluster 的 `cpu0.req_out`）字面会判反。
    // ⚠️ **失败一律硬错误**（ADR 决策 6），⛔ 不得沿用 Step 7b 的静默 continue 惯例。
    // ⚠️ **未声明 exposed 的 SimModule 走既有「自身普通端口」语义**（如
    //    `pcie_ep.axi_slave_in`）⇒ 本阶段对其**零影响**（ADR 决策 6 ① 的可达性限定）。
    {
        // 内部端口后缀 → 对端角色
        enum class ExposedSuffix { ReqIn, RespIn, ReqOut, RespOut, Unknown };
        auto suffix_of = [](const std::string& port_name) -> ExposedSuffix {
            auto starts_with = [](const std::string& s, const char* p) {
                const size_t n = std::strlen(p);
                if (s.rfind(p, 0) != 0)
                    return false;
                // 后缀后必须是 '['（多端口镜像）或字符串结束
                return s.size() == n || s[n] == '[';
            };
            if (starts_with(port_name, "req_in"))
                return ExposedSuffix::ReqIn;
            if (starts_with(port_name, "resp_in"))
                return ExposedSuffix::RespIn;
            if (starts_with(port_name, "req_out"))
                return ExposedSuffix::ReqOut;
            if (starts_with(port_name, "resp_out"))
                return ExposedSuffix::RespOut;
            return ExposedSuffix::Unknown;
        };


        for (auto& conn : final_config["connections"]) {
            if (!conn.contains("src") || !conn.contains("dst"))
                continue;

            const std::string src_full = conn["src"];
            const std::string dst_full = conn["dst"];
            const auto conn_key = std::make_pair(src_full, dst_full);
            if (processed_connections.count(conn_key))
                continue;

            SimModule* src_container = nullptr;
            SimModule* dst_container = nullptr;
            std::string src_internal, dst_internal;
            std::string src_peer_mod, src_peer_port;
            std::string dst_peer_mod, dst_peer_port;

            const int src_kind = classify_endpoint(src_full, src_container, src_internal,
                                                   src_peer_mod, src_peer_port);
            if (src_kind < 0) {
                connection_failed = true;
                continue;
            }
            const int dst_kind = classify_endpoint(dst_full, dst_container, dst_internal,
                                                   dst_peer_mod, dst_peer_port);
            if (dst_kind < 0) {
                connection_failed = true;
                continue;
            }

            // 两端都非 exposed ⇒ 不属本阶段（纯 ChStream 路径，零变化）
            if (src_kind == 0 && dst_kind == 0)
                continue;

            // ── D7b：TlmUnit Packet 接线分流（SHALL 先于硬错误 ④/⑤ · PPR-11）──
            //
            // 触发条件：任一端解析为 TlmUnit Packet 端口
            //   · kind 2 = TlmUnit **自身**端口（L1 · ADR-X.22 D3）
            //   · kind 1 = exposed 路径，解析后命中 TlmUnitPacketPort
            // 命中 ⇒ 走 Packet 接线（不落四后缀 / 顶层对端规则）。
            {
                // ── 层数上限（单层）──
                //    口径：**exposed 引用深度** = internal_path 的点号数（「<child>.<port>」= 1）。
                //    ⚠️ 仅对「exposed 的 owner 是 TlmUnit」的端点生效 ⇒ 非 TlmUnit 的
                //    多层 exposed 保持既有语义（硬错误②）⇒ 零回归。
                auto depth_of = [](const std::string& p) {
                    size_t d = 0;
                    for (char c : p) {
                        if (c == '.')
                            ++d;
                    }
                    return d;
                };
                auto exposed_owner_is_tlm = [&](int kind, SimModule* container,
                                                const std::string& internal_path) -> bool {
                    if (kind != 1 || !container)
                        return false;
                    auto [owner, port] = parsePortSpec(internal_path);
                    SimObject* obj = container->getInternalInstance(owner);
                    return obj != nullptr && dynamic_cast<TlmUnit*>(obj) != nullptr;
                };
                if ((src_kind == 1 && exposed_owner_is_tlm(src_kind, src_container, src_internal) &&
                     depth_of(src_internal) > 1) ||
                    (dst_kind == 1 && exposed_owner_is_tlm(dst_kind, dst_container, dst_internal) &&
                     depth_of(dst_internal) > 1)) {
                    fail_hard("TlmUnit exposed 引用超过层数上限（单层）: " + src_full + " -> " +
                              dst_full);
                    continue;
                }

                // ── 连接期兜底（Step 7c）：「Bundle 不越壳」──
                //    owner 为 TlmUnit 且解析端口非 TlmUnitPacketPort* ⇒ 硬错误。
                //    ⚠️ 置于通用 ChStream exposed 分支之前（现 is_tlm_pkt_port 只认 Packet
                //    端口，ChStream 两端均 false ⇒ 否则会漏进通用 exposed ChStream 路径）。
                //    ⚠️ 消息固定含 label + 内部路径，⛔ 不得是 isBound 文案。
                auto check_exposed_owner_ch = [&](int kind, SimModule* container,
                                                  const std::string& internal_path,
                                                  const std::string& exposed_full) -> bool {
                    if (kind != 1 || !container ||
                        !exposed_owner_is_tlm(kind, container, internal_path)) {
                        return true;
                    }
                    SimplePort* port = resolve_exposed_any_role(container, internal_path);
                    if (port && !is_tlm_pkt_port(port)) {
                        fail_hard("TlmUnit 暴露点不得越壳为 ChStream（Bundle 不越壳）: " +
                                  exposed_full + " -> " + internal_path);
                        return false;
                    }
                    return true;
                };
                if (!check_exposed_owner_ch(src_kind, src_container, src_internal, src_full)) {
                    continue;
                }
                if (!check_exposed_owner_ch(dst_kind, dst_container, dst_internal, dst_full)) {
                    continue;
                }

                // 端点 → 实际端口（TlmUnit Packet 接线用）
                auto tlm_pkt_port =
                    [&](int kind, SimModule* container, const std::string& internal_path,
                        const std::string& peer_module, const std::string& peer_port,
                        bool want_master) -> SimplePort* {
                    if (kind == 2) {
                        auto mit = module_instances.find(peer_module);
                        if (mit == module_instances.end() || !mit->second)
                            return nullptr;
                        if (dynamic_cast<TlmUnit*>(mit->second) == nullptr)
                            return nullptr;
                        auto& pm = mit->second->getPortManager();
                        return want_master
                                   ? static_cast<SimplePort*>(pm.getDownstreamPort(peer_port))
                                   : static_cast<SimplePort*>(pm.getUpstreamPort(peer_port));
                    }
                    if (kind == 1 && container) {
                        return want_master ? static_cast<SimplePort*>(
                                                 container->getInternalOutputPort(internal_path))
                                           : static_cast<SimplePort*>(
                                                 container->getInternalInputPort(internal_path));
                    }
                    return nullptr;
                };
                SimplePort* src_pkt = tlm_pkt_port(src_kind, src_container, src_internal,
                                                   src_peer_mod, src_peer_port, true);
                SimplePort* dst_pkt = tlm_pkt_port(dst_kind, dst_container, dst_internal,
                                                   dst_peer_mod, dst_peer_port, false);
                const bool src_is_tlm_pkt = is_tlm_pkt_port(src_pkt);
                const bool dst_is_tlm_pkt = is_tlm_pkt_port(dst_pkt);

                if (src_is_tlm_pkt || dst_is_tlm_pkt) {
                    // 跨平面直连 ⇒ 硬错误（PPR-06 / PPR-07）
                    if (!src_is_tlm_pkt || !dst_is_tlm_pkt) {
                        fail_hard("跨平面连接被拒（TlmUnit Packet 端口 ↔ 非 TlmUnit 端口）: " +
                                  src_full + " -> " + dst_full);
                        continue;
                    }
                    // isBound 守卫（防 PortPair 静默覆盖既有绑定）
                    // ⚠️ 消息带**绑定来源**（ADR-X.22 D3b：⛔ 不得只用 isBound() 单布尔
                    //    ⇒ 「壳自接（shell-hook）」与「外层双写（outer-exposed）」必须可区分）。
                    if (src_pkt->isBound() || dst_pkt->isBound()) {
                        fail_hard("TlmUnit Packet 端口已被绑定，拒绝静默覆盖既有 PortPair: " +
                                  src_full + " -> " + dst_full + "（src " + describe_bind(src_pkt) +
                                  " / dst " + describe_bind(dst_pkt) + "）");
                        continue;
                    }
                    processed_connections.insert(conn_key);
                    port_pairs_.push_back(
                        std::make_unique<PortPair>(src_pkt, dst_pkt, layer_source(true)));
                    // TlmUnit packet connection 的 latency 恒为 0（Step 5 已 fail-loud 拦截）
                    src_pkt->setDelay(0);
                    DPRINTF(CONN, "[TlmUnit] Connected %s <-> %s\n", src_full.c_str(),
                            dst_full.c_str());
                    continue;
                }
            }

            // 硬错误 ⑤：两端都是 exposed —— 本阶段仅支持「一端 exposed + 一端顶层 ChStream」
            if (src_kind == 1 && dst_kind == 1) {
                std::fprintf(stderr,
                             "[ModuleFactory] 连接两端都是暴露端口，本阶段仅支持「一端 exposed + "
                             "一端顶层 ChStream 端点」: %s -> %s\n",
                             src_full.c_str(), dst_full.c_str());
                connection_failed = true;
                continue;
            }

            const bool src_is_exposed = (src_kind == 1);
            const std::string& internal_path = src_is_exposed ? src_internal : dst_internal;
            const std::string& peer_module = src_is_exposed ? dst_peer_mod : src_peer_mod;
            const std::string& peer_port = src_is_exposed ? dst_peer_port : src_peer_port;
            const std::string& exposed_full = src_is_exposed ? src_full : dst_full;

            // ── 内部端口后缀（ADR 决策 2）────────────────────────────────
            // ⚠️ 取**最后**一段（嵌套路径 `inner.r0.req_out[4]` 的末段才是端口名），
            //    否则嵌套暴露会被误判成「后缀非四类」而非「内部端口不可解析」。
            auto [internal_owner, internal_port_name] = parsePortSpec(internal_path);
            const size_t last_dot = internal_path.rfind('.');
            const std::string suffix_part = (last_dot == std::string::npos)
                                                ? internal_path
                                                : internal_path.substr(last_dot + 1);
            const ExposedSuffix suffix = suffix_of(suffix_part);

            // 硬错误 ④：后缀不属于四类（Step 7c 仅服务 ChStream mirror 端口）
            if (suffix == ExposedSuffix::Unknown) {
                std::fprintf(stderr,
                             "[ModuleFactory] 暴露端口 '%s' 的内部端口 '%s' 不属于 "
                             "req_in/resp_in/req_out/resp_out 四类，无法确定接线方向\n",
                             exposed_full.c_str(), suffix_part.c_str());
                connection_failed = true;
                continue;
            }

            // ── 对端：必须是顶层 ChStream 模块 + 数字索引 ────────────────
            if (ch_adapters.count(peer_module) == 0) {
                std::fprintf(stderr,
                             "[ModuleFactory] 暴露端口连接的对端 '%s' 不是顶层 ChStream 模块，"
                             "无法接线（连接 %s -> %s）\n",
                             peer_module.c_str(), src_full.c_str(), dst_full.c_str());
                connection_failed = true;
                continue;
            }
            const bool peer_is_index =
                !peer_port.empty() &&
                std::all_of(peer_port.begin(), peer_port.end(),
                            [](unsigned char c) { return std::isdigit(c) != 0; });
            if (!peer_is_index) {
                std::fprintf(stderr,
                             "[ModuleFactory] 暴露端口连接的对端端口 '%s.%s' 不是数字索引"
                             "（连接 %s -> %s）\n",
                             peer_module.c_str(), peer_port.c_str(), src_full.c_str(),
                             dst_full.c_str());
                connection_failed = true;
                continue;
            }
            const size_t peer_idx = static_cast<size_t>(std::stoul(peer_port));

            // ── 取两侧端口（Master/Slave 角色由后缀决定）──────────────
            SimplePort* internal_port = nullptr;
            SimplePort* peer_stream_port = nullptr;
            const std::vector<ChStreamInitiatorPtr>* initiator_map = nullptr;
            const std::vector<ChStreamTargetPtr>* target_map = nullptr;

            switch (suffix) {
            case ExposedSuffix::ReqIn:
                internal_port = src_is_exposed ? src_container->getInternalInputPort(internal_path)
                                               : dst_container->getInternalInputPort(internal_path);
                initiator_map = &ch_req_out[peer_module];
                break;
            case ExposedSuffix::RespIn:
                internal_port = src_is_exposed ? src_container->getInternalInputPort(internal_path)
                                               : dst_container->getInternalInputPort(internal_path);
                initiator_map = &ch_resp_out[peer_module];
                break;
            case ExposedSuffix::ReqOut:
                internal_port = src_is_exposed
                                    ? src_container->getInternalOutputPort(internal_path)
                                    : dst_container->getInternalOutputPort(internal_path);
                target_map = &ch_req_in[peer_module];
                break;
            case ExposedSuffix::RespOut:
                internal_port = src_is_exposed
                                    ? src_container->getInternalOutputPort(internal_path)
                                    : dst_container->getInternalOutputPort(internal_path);
                target_map = &ch_resp_in[peer_module];
                break;
            default:
                break;
            }

            // 硬错误 ②：内部端口不可解析（含嵌套容器路径）
            if (!internal_port) {
                std::fprintf(stderr,
                             "[ModuleFactory] 暴露端口 '%s' 的内部端口 '%s' 不可解析"
                             "（嵌套容器暴露当前不支持）\n",
                             exposed_full.c_str(), internal_path.c_str());
                connection_failed = true;
                continue;
            }

            // 硬错误 ③：对端索引越界
            if (initiator_map) {
                if (peer_idx >= initiator_map->size()) {
                    std::fprintf(stderr,
                                 "[ModuleFactory] 暴露端口连接的对端索引 %zu 越界（模块 %s）\n",
                                 peer_idx, peer_module.c_str());
                    connection_failed = true;
                    continue;
                }
                peer_stream_port = (*initiator_map)[peer_idx];
            } else {
                if (peer_idx >= target_map->size()) {
                    std::fprintf(stderr,
                                 "[ModuleFactory] 暴露端口连接的对端索引 %zu 越界（模块 %s）\n",
                                 peer_idx, peer_module.c_str());
                    connection_failed = true;
                    continue;
                }
                peer_stream_port = (*target_map)[peer_idx];
            }
            if (!peer_stream_port) {
                std::fprintf(stderr,
                             "[ModuleFactory] 暴露端口连接的对端端口为空（模块 %s 索引 %zu）\n",
                             peer_module.c_str(), peer_idx);
                connection_failed = true;
                continue;
            }

            // ── isBound 守卫（ADR 决策 2b）：防 PortPair 静默覆盖 ─────────
            // ⚠️ 消息带**绑定来源**（ADR-X.22 D3b：⛔ 不得只用 isBound() 单布尔
            //    ⇒ 「壳自接（shell-hook）」与「外层双写（outer-exposed）」必须可区分）。
            if (internal_port->isBound() || peer_stream_port->isBound()) {
                std::fprintf(stderr,
                             "[ModuleFactory] 暴露端口连接 '%s -> %s' 的端口已被绑定，"
                             "拒绝静默覆盖既有 PortPair（internal %s / peer %s）\n",
                             src_full.c_str(), dst_full.c_str(),
                             describe_bind(internal_port).c_str(),
                             describe_bind(peer_stream_port).c_str());
                connection_failed = true;
                continue;
            }

            // ── 建 pair（Master=initiator 在前，与 Step 7b 同序）────────
            // PortPair 对称（simple_port.hh:41-50），但延迟按 initiator 侧设置（ADR 决策 8）
            SimplePort* master = nullptr;
            SimplePort* slave = nullptr;
            if (suffix == ExposedSuffix::ReqIn || suffix == ExposedSuffix::RespIn) {
                master = peer_stream_port; // 对端 initiator
                slave = internal_port;     // 内部 target
            } else {
                master = internal_port;   // 内部 initiator
                slave = peer_stream_port; // 对端 target
            }

            processed_connections.insert(conn_key);
            port_pairs_.push_back(std::make_unique<PortPair>(master, slave, layer_source(true)));
            const int latency = conn.value("latency", 0);
            master->setDelay(latency);
            DPRINTF(CONN, "[Exposed] Connected %s <-> %s (latency=%d)\n", src_full.c_str(),
                    dst_full.c_str(), latency);
        }
    }

    // ========================
    // 7d. TlmUnit 平面守卫 + 装配期环检测（ADR-X.22 D3b / X.21 SU 2026-12-04）
    // ========================
    //
    // ⚠️ **跨平面守卫的评估点在 Step 7a mirror 之后**（spec PPR-06）：mirror 端口
    //    彼时才存在 ⇒ 守卫必须晚于 Step 7a（此处晚于 7a 与 7c，覆盖全部 pair）。
    //
    // ⚠️ **环检测按层执行**（X.21 SU）：本函数只覆盖**本层** factory 的出向图；
    //    嵌套壳的内层 factory 各自跑一次（⛔ 不假定外层已覆盖）。
    {
        // ── 跨平面守卫：任一端是 TlmUnitPacketPort ⇒ 另一端也必须是 ──
        for (auto& pp : port_pairs_) {
            if (!pp)
                continue;
            const bool a = is_tlm_pkt_port(pp->side_a);
            const bool b = is_tlm_pkt_port(pp->side_b);
            if (a != b) {
                fail_hard("跨平面连接被拒（TlmUnit Packet 端口 ↔ 非 TlmUnit 端口）");
                break;
            }
        }
    }

    // ========================
    // 9. P1: 触发 SimModule::incorporate_parent late-binding
    //    对每个顶层 SimModule 调用一次, parent 传 nullptr
    //    ApuSoC 等会重写 incorporate_parent 完成跨域 wiring
    //    (Step 7 已注入 StreamAdapter + D.1 mirror, peer cache req_out 此时可查)
    // ========================
    for (auto& [name, mod] : module_instances) {
        if (!mod)
            continue;
        mod->incorporate_parent(nullptr);
    }

    // ── 装配后钩子 on_assembled()（ADR-X.22 D2；限 TlmUnit，每层各一次）──
    //    ⚠️ 只覆盖**本层** factory 的 module_instances；嵌套壳的内层 factory
    //       在自身 instantiateAll 内各自调用（⛔ 不假定外层已覆盖）。
    //    失败通道：吞并异常 ⇒ return false + stderr + 撤销本层 registerInstance。
    for (auto& [name, mod] : module_instances) {
        if (!mod)
            continue;
        auto* unit = dynamic_cast<TlmUnit*>(mod);
        if (!unit)
            continue;
        try {
            // ── 作用域化 bind guard（ADR-X.22 D3b「反向冲突」）──
            //    外层 exposed 路径（Step 7c）可能已把某端口绑走；壳钩子随后重绑
            //    ⇒ `PortPair` 无条件 bind ⇒ **静默覆盖** ⇒ 本 guard 期间抛错。
            //    ⚠️ 作用域化（仅钩子执行期间）⇒ 装配器其它路径逐字节等价于现状。
            SimplePort::s_bind_guard = true;
            unit->on_assembled();
            SimplePort::s_bind_guard = false;

            // ── 采纳钩子自建的 pair（ADR-X.22 V22-19「钩子所建 pair 已入图」）──
            //    壳的 `on_assembled()` 自建的 `PortPair` 若不进本 factory 的
            //    `port_pairs_` ⇒ 本 factory 的环检测图看不见 ⇒ 壳内接线成环漏检。
            //    ⚠️ 由**调用钩子的 factory** 收集（而非壳自己找 factory）⇒
            //    顶层壳的 pair 也能进入**顶层** factory 的图（其 Step 9 在钩子之后）。
            {
                std::vector<std::unique_ptr<PortPair>> hook_pairs;
                unit->collectExternalPairs(hook_pairs);
                for (auto& p : hook_pairs) {
                    adoptExternalPair(std::move(p));
                }
            }
        } catch (const std::exception& e) {
            SimplePort::s_bind_guard = false; // 异常路径也须复位（⛔ 不得泄漏到后续装配）
            // 失败撤销由 `AssemblyScope` 按 (owner, gen) 整批完成（ADR-X.24 D2 清理点 2）
            // —— ⛔ 不再单名点摘（F-11）。
            fail_hard("TlmUnit on_assembled 失败: " + name + " : " + e.what());
            return false;
        }
    }

    // ── 装配期环检测（端口粒度节点 + AssemblyContext + 逻辑边；ADR-X.25 D25-4）──
    //    判环图顶点 = (owner_path, port_label)；两个方向子图分别判环（PPR-18）。
    //    本层 edges 写入共享 AssemblyContext（(owner, generation) 归属）；根 factory
    //    （自建域）在所有层完成后做全树汇总判环（跨层环）。
    {
        std::vector<CycleEdge> req_edges, resp_edges;
        std::unordered_map<std::string, int> node_id;
        std::vector<std::string> id_node;
        auto id_of = [&](const std::string& k) {
            auto it = node_id.find(k);
            if (it != node_id.end())
                return it->second;
            int id = static_cast<int>(id_node.size());
            node_id[k] = id;
            id_node.push_back(k);
            return id;
        };
        auto key_of = [&](SimObject* owner, const std::string& label) {
            return tlm_sim_object_path(owner) + "." + label;
        };
        auto emit_edge = [&](SimObject* fo, const std::string& fl, SimObject* to,
                             const std::string& tl, bool is_request) {
            if (!fo || !to)
                return;
            auto& bucket = is_request ? req_edges : resp_edges;
            bucket.push_back({id_of(key_of(fo, fl)), id_of(key_of(to, tl))});
            ctx_->addEdge(owner_id_, gen, AssemblyContext::StoredEdge{fo, fl, to, tl, is_request});
        };

        for (auto& pp : port_pairs_) {
            if (!pp)
                continue;
            auto* fp = static_cast<SimplePort*>(pp->side_a);
            auto* tp = static_cast<SimplePort*>(pp->side_b);
            if (!fp || !tp)
                continue;
            SimObject* fo = fp->getOwner();
            SimObject* to = tp->getOwner();
            if (!fo || !to)
                continue;
            auto* initiator = dynamic_cast<cpptlm::TlmUnitPacketPortInitiator*>(pp->side_a);
            if (!initiator)
                continue; // 非 TlmUnit Packet 起端不入图

            if (initiator->mode() == cpptlm::PortDeclMode::Unset) {
                fail_hard("TlmUnit Packet 端口缺方向属性（装配期硬错误）");
                return false;
            }
            if (initiator->mode() == cpptlm::PortDeclMode::Both) {
                fail_hard("TlmUnit Packet 端口连接模式声明冲突（双标）");
                return false;
            }
            const std::string fl = tlm_port_label_of(fp);
            const std::string tl = tlm_port_label_of(tp);
            if (initiator->mode() == cpptlm::PortDeclMode::Canonical) {
                emit_edge(fo, fl, to, tl, true);
                emit_edge(to, tl, fo, fl, false);
            } else {
                if (!initiator->direction().has_value()) {
                    fail_hard("TlmUnit Packet 端口缺方向属性（装配期硬错误）");
                    return false;
                }
                const bool is_req = (*initiator->direction() == cpptlm::PacketDirection::Request);
                emit_edge(fo, fl, to, tl, is_req);
            }
        }

        // C++ 逻辑转发边（基类 helper 登记；in→out Request 桶，out→in Response 桶）
        for (auto& [name, obj_ptr] : object_instances) {
            auto* unit = dynamic_cast<TlmUnit*>(obj_ptr.get());
            if (!unit)
                continue;
            for (const auto& le : unit->logicEdges()) {
                if (!le.in_port || !le.out_port)
                    continue;
                SimObject* a = le.in_port->getOwner();
                SimObject* b = le.out_port->getOwner();
                if (!a || !b)
                    continue;
                const std::string al = tlm_port_label_of(le.in_port);
                const std::string bl = tlm_port_label_of(le.out_port);
                emit_edge(a, al, b, bl, true);
                emit_edge(b, bl, a, al, false);
            }
            unit->clearLogicEdges();
        }

        // 层内提前失败（同端口粒度 + 两桶；命中即止不重复报）
        bool cycle_found = false;
        for (auto* bucket : {&req_edges, &resp_edges}) {
            auto cycle = detect_cycle(*bucket);
            if (!cycle)
                continue;
            std::string path;
            for (size_t i = 0; i < cycle->size(); ++i) {
                if (i)
                    path += " -> ";
                path += id_node[(*cycle)[i]];
            }
            const char* dir = (bucket == &req_edges) ? "Request" : "Response";
            fail_hard(std::string("TlmUnit 装配期检测到环（") + dir + "）: " + path);
            cycle_found = true;
        }
        if (cycle_found)
            return false;

        // 根 factory（自建装配域）：全树汇总判环（跨层环由根级收口）
        if (owns_context_) {
            std::vector<CycleEdge> r_req, r_resp;
            std::unordered_map<std::string, int> r_id;
            std::vector<std::string> r_names;
            auto rid = [&](const std::string& k) {
                auto it = r_id.find(k);
                if (it != r_id.end())
                    return it->second;
                int id = static_cast<int>(r_names.size());
                r_id[k] = id;
                r_names.push_back(k);
                return id;
            };
            for (const auto& e : ctx_->allEdges()) {
                if (!e.from_owner || !e.to_owner)
                    continue;
                const std::string kf = key_of(e.from_owner, e.from_port);
                const std::string kt = key_of(e.to_owner, e.to_port);
                (e.request ? r_req : r_resp).push_back({rid(kf), rid(kt)});
            }
            bool cross_found = false;
            for (auto* bucket : {&r_req, &r_resp}) {
                auto cycle = detect_cycle(*bucket);
                if (!cycle)
                    continue;
                std::string path;
                for (size_t i = 0; i < cycle->size(); ++i) {
                    if (i)
                        path += " -> ";
                    path += r_names[(*cycle)[i]];
                }
                const char* dir = (bucket == &r_req) ? "Request" : "Response";
                fail_hard(std::string("TlmUnit 装配期检测到环（跨层 ") + dir + "）: " + path);
                cross_found = true;
            }
            if (cross_found)
                return false;
        }
    }

    // 保存所有实例。unique_ptr 非可拷贝, 必须 std::move 触发 move-assign
    // (instances 与 object_instances 类型一致, move 后 object_instances 为空,
    //  栈展开自动析构空 map 无副作用)。
    instances = std::move(object_instances);
    // 对象已转移到成员 `instances`（存活）⇒ 本代登记**不再撤销**（commit）。
    scope_guard.committed = true;
    return !connection_failed;
}

// ── post-assembly 显式读取器（ADR-X.24 D5）──────────────────────────────
// ⛔ 装配返回后静态 `ModuleGroup::*` 已无域可路由（`tls_scope_` 复位）⇒
//    存活期读**必须**经本工厂的 `ctx_`，不得依赖全局静态表。
std::vector<std::string> ModuleFactory::groupMembers(const std::string& group_name) const {
    return ctx_ ? ctx_->groupMembers(group_name) : std::vector<std::string>{};
}

std::vector<std::string> ModuleFactory::groupNames() const {
    return ctx_ ? ctx_->groupNames() : std::vector<std::string>{};
}

std::vector<std::string> ModuleFactory::registeredInstanceNames() const {
    return ctx_ ? ctx_->registeredInstanceNames() : std::vector<std::string>{};
}

std::vector<std::string> ModuleFactory::resolveGroup(const std::string& group_ref) const {
    // 与 `ModuleGroup::resolve` 的输出**集合**等价（字面成员不去重）；
    // ⚠️ **顺序**不同：wildcard 展开序由旧实现的 `unordered_map` 遍历序改为
    //    `(owner, generation, name)` 升序（确定性）。
    if (!ModuleGroup::isGroupReference(group_ref) || !ctx_)
        return {};
    const std::string name = ModuleGroup::extractGroupName(group_ref);
    auto members = ctx_->groupMembers(name);
    if (members.empty())
        return {};
    auto instance_names = ctx_->registeredInstanceNames();

    std::vector<std::string> resolved;
    for (const auto& pattern : members) {
        if (pattern.find('*') != std::string::npos || pattern.find('?') != std::string::npos) {
            for (const auto& inst_name : instance_names) {
                if (Wildcard::match(pattern, inst_name)) {
                    resolved.push_back(inst_name);
                }
            }
        } else {
            resolved.push_back(pattern);
        }
    }
    return resolved;
}

bool ModuleFactory::validate_bridge_metadata(const cpptlm::ProtocolBridgeEr* bridge,
                                             std::uint8_t expected_protocol_id, std::string* why) {
    if (!bridge) {
        if (why)
            *why = "桥指针为空";
        return false;
    }
    std::string local;
    if (!bridge->metadata_ok(&local)) {
        if (why)
            *why = local;
        return false;
    }
    if (expected_protocol_id != 0 && bridge->protocol_id() != expected_protocol_id) {
        if (why) {
            *why = "protocol_id_(" + std::to_string(static_cast<unsigned>(bridge->protocol_id())) +
                   ")与协议族编号(" + std::to_string(static_cast<unsigned>(expected_protocol_id)) +
                   ")不符";
        }
        return false;
    }
    return true;
}

bool ModuleFactory::check_bridge_id_collision(
    const std::vector<std::pair<std::uint16_t, std::string>>& assigned, std::uint16_t candidate_id,
    const std::string& candidate_name, std::string* why) {
    for (const auto& e : assigned) {
        if (e.first == candidate_id) {
            if (why) {
                *why = "bridge_id " + std::to_string(static_cast<unsigned>(candidate_id)) +
                       " 重复(桥 `" + candidate_name + "` 与 `" + e.second + "`)";
            }
            return false;
        }
    }
    return true;
}

std::vector<std::string> ModuleFactory::unconsumed_bridges() const {
    std::vector<std::string> dead;
    for (const auto& entry : get_bridges()) {
        if (!consumed_bridges_.count(entry.first))
            dead.push_back(entry.first);
    }
    std::sort(dead.begin(), dead.end());
    return dead;
}

/// 采纳壳钩子自建的 pair（ADR-X.22 V22-19「钩子所建 pair 已入图」）
/// ⇒ 进入 `port_pairs_` ⇒ 装配期环检测图可见（所有权随之转移给本 factory）
void ModuleFactory::adoptExternalPair(std::unique_ptr<PortPair> p) {
    if (!p) {
        return;
    }
    port_pairs_.push_back(std::move(p));
}

void ModuleFactory::startAllTicks() {
    for (auto& [name, obj_ptr] : instances) {
        // unique_ptr::operator-> 返回 raw pointer, 直接调 initiate_tick
        obj_ptr->initiate_tick();
        DPRINTF(MODULE, "[MODULE] Started tick for %s\n", name.c_str());
    }
}
