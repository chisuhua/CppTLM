// include/module_factory.hh
#ifndef MODULE_FACTORY_HH
#define MODULE_FACTORY_HH

#include "sim_object.hh"
//#include "sim_module.hh" // 包含 SimModule
#include "utils/config_utils.hh"
#include "utils/json_includer.hh"
#include "utils/wildcard.hh"
#include "utils/regex_matcher.hh"
#include "utils/module_group.hh"
#include "utils/dynamic_loader.hh"
#include "core/chstream_port.hh"
#include "framework/protocol_bridge.hh"
#include "metrics/stats.hh"

#include <atomic>
#include <cstdint>
#include <unordered_map>
#include <unordered_set>
#include <nlohmann/json.hpp>
#include <functional>
#include <print>
#include <vector>
#include <memory>
#include <optional>
#include <fstream>
#include <stdexcept>

using json = nlohmann::json;

class EventQueue;
class SimModule;
class PortPair;
namespace cpptlm { class StreamAdapterBase; }

// 分离创建函数类型
using CreateSimObjectFunc = std::function<SimObject*(const std::string&, EventQueue*)>;
using CreateSimModuleFunc = std::function<SimModule*(const std::string&, EventQueue*)>;

class ModuleFactory {
private:
    EventQueue* event_queue;
    // RAII ownership: 防止 instantiateAll 异常路径 (Step 4.5 catch → return false)
    // 跳过 line 830 `instances = object_instances` 时 local map 析构 → SimObject 孤儿泄漏。
    // unique_ptr 自动 delete, exception unwind 时栈展开保证 destructor 调用。
    std::unordered_map<std::string, std::unique_ptr<SimObject>> instances;
    std::vector<std::unique_ptr<cpptlm::StreamAdapterBase>> stream_adapters_;
    std::vector<std::unique_ptr<cpptlm::ChStreamInitiatorPort>> ch_initiator_ports_;
    std::vector<std::unique_ptr<cpptlm::ChStreamTargetPort>> ch_target_ports_;
    std::vector<std::unique_ptr<PortPair>> port_pairs_;
    // 协议桥实例所有权(装配期创建 ⇒ ModuleFactory 负责 delete)
    std::vector<std::unique_ptr<cpptlm::ProtocolBridgeEr>> protocol_bridges_;
    // 装配期已消费的桥名(per CC-05 ②「注册与消费成对」的证据)
    std::unordered_set<std::string> consumed_bridges_;
    // 配置来源路径（**仅诊断用**）—— 未注册类型 fail-fast 的报错要指出「来源文件」。
    // 空表示调用方未声明（报错里退化为 "(source: <unspecified>)"）。
    std::string config_source_;

    // 宿主（拥有本 factory 的 SimModule；F-13 落点 / ADR-X.22 D5）。
    // 顶层 factory 无宿主 ⇒ nullptr（不建 parent 链）。
    SimObject* host_ = nullptr;

    // ── 装配域（per `ADR-X.24` D1/D2 · change `cpptlm-module-group-instance-registry-fix`）──
    // 域由创建者持有 `shared_ptr`、子工厂共享；根先建、子可后析构。
    // ⛔ `assembly_context()` 恒返回缓存值（不沿 `host_` 链重算）⇒ Step 4.6 挂链后域不翻转。
    std::shared_ptr<AssemblyContext> ctx_;
    // ADR-X.25 D25-4：本工厂是否**自建装配域**（根 factory ⇒ 负责根级全树环检测）
    bool owns_context_ = false;
    // 工厂稳定序号（构造时分配，单调递增）—— 域内登记的 owner 维度。
    AssemblyContext::OwnerId owner_id_;
    // 每次 `instantiateAll` 自增 —— 域内登记的 generation 维度（批清理的粒度）。
    std::uint32_t assembly_generation_ = 0;

    static AssemblyContext::OwnerId nextOwnerId() {
        static std::atomic<AssemblyContext::OwnerId> next{0};
        return ++next;
    }

    // 性能指标管理
    bool _metrics_enabled = false;
    std::unique_ptr<tlm_stats::StatGroup> _stats_root;

    // debug-config flag (inline since C++17: single definition across TUs,
    // avoids ODR violation when cpptlm_core is linked into both cpptlm_tests
    // and libcpptlm_emulator.so)
    inline static bool _debug_config = false;

    // JSON Schema 验证器（CFG-08）
    static bool validateConfig(const json& config);

    // 分离两个注册表
    static std::unordered_map<std::string, CreateSimObjectFunc>& getObjectRegistry() {
        static std::unordered_map<std::string, CreateSimObjectFunc> registry;
        return registry;
    }

    static std::unordered_map<std::string, CreateSimModuleFunc>& getModuleRegistry() {
        static std::unordered_map<std::string, CreateSimModuleFunc> registry;
        return registry;
    }

    // D5 类型级蓝图默认路径注册表（键 = JSON type 短名；每链接镜像进程级）。
    static std::unordered_map<std::string, std::string>& getBlueprintRegistry() {
        static std::unordered_map<std::string, std::string> registry;
        return registry;
    }

public:
    // ── 环检测纯判据（ADR-X.22 D7 方向维度；change cpptlm-tlm-unit-directional-cycle-detection）──
    /// 环检测的边（节点用整型 id 以便纯函数化；调用方负责 id ↔ 实例映射）
    struct CycleEdge {
        int from;
        int to;
        bool operator==(const CycleEdge& o) const { return from == o.from && to == o.to; }
    };

    /// 纯函数：返回环路径（节点 id 序列，首尾同节点）或 nullopt。⛔ 不修改入参。
    /// 判定 O(V+E)，节点按 id 升序遍历 ⇒ 环路径确定性（判据可断言稳定序列）。
    static std::optional<std::vector<int>> detect_cycle(const std::vector<CycleEdge>& edges);

    // D.1 (Change D): 实例化作用域 — kTopLevel 默认 (JSON 顶层可实例化);
    // kCompositeOnly 标记仅作为复合组件成员 (JSON 顶层实例化视为配置错误)。
    // 动机: PcieAxiBridgeIP 等类仅作为 EP-internal composite 成员使用 (per
    // Oracle bg_c60653e0 §4), JSON 顶层实例化会进入半构造状态。
    // PcieAxiBridgeIP 当前已不 REGISTER (跳过即可), 但 ModuleInstScope 机制
    // 为未来 composite 类型 + strict_types 模式提供基础设施 (ODR-safe)。
    enum class ModuleInstScope : uint8_t {
        kTopLevel = 0,       // 默认 — JSON 顶层可实例化
        kCompositeOnly = 1,  // 仅作为复合组件成员 (e.g. EP-internal bridge)
    };
    static std::unordered_map<std::string, ModuleInstScope>& getModuleScopeRegistry() {
        static std::unordered_map<std::string, ModuleInstScope> registry;
        return registry;
    }
    static void registerModuleScope(const std::string& type, ModuleInstScope scope) {
        getModuleScopeRegistry()[type] = scope;  // 覆盖 (允许后注册者重定义)
    }

    explicit ModuleFactory(EventQueue* eq) : event_queue(eq), owner_id_(nextOwnerId()) {}
    ~ModuleFactory();

    /// 宿主：拥有本 factory 的 SimModule（ADR-X.22 D5 / F-13 落点）。
    /// `instantiateAll` 在 Step 4.5 之后把本层 module_instances 挂到宿主（`add_child`）。
    /// ⛔ 不靠 ModuleGroup 全局表反查宿主（F-14 可被同名覆盖）。
    void set_host(SimObject* host) { host_ = host; }
    SimObject* get_host() const { return host_; }

    // ── 装配域（ADR-X.24 D1/D2/D5）──
    /// 注入域：父工厂在**创建子模块对象之后、触发其装配之前**调用（唯一注入点）。
    /// 未被注入的工厂在首次 `instantiateAll` 时**自建域并缓存**（成为根）。
    void set_assembly_context(std::shared_ptr<AssemblyContext> ctx) { ctx_ = std::move(ctx); }
    const std::shared_ptr<AssemblyContext>& assembly_context() const { return ctx_; }

    /// post-assembly 显式读取器（ADR-X.24 D5：⛔ 不再依赖静态 `ModuleGroup::*`
    /// 在装配返回后仍能读到本域 —— 静态 API 只在本工厂装配**期间**被路由）。
    std::vector<std::string> resolveGroup(const std::string& group_ref) const;
    std::vector<std::string> groupMembers(const std::string& group_name) const;
    std::vector<std::string> groupNames() const;
    std::vector<std::string> registeredInstanceNames() const;

    // 用于注册普通的 SimObject 类型
    // early-return on duplicate: cpptlm_core linked into both cpptlm_tests and
    // libcpptlm_emulator.so causes REGISTER_OBJECT to fire twice for the same type;
    // second call would overwrite first lambda (identical content) — skip it.
    template<typename T>
    static void registerObject(const std::string& name) {
        auto& registry = getObjectRegistry();
        if (registry.find(name) != registry.end()) {
            return;
        }
        registry[name] = [](const std::string& n, EventQueue* eq) -> SimObject* {
            return new T(n, eq);
        };
    }

    // 用于注册 SimModule 的子类
    template<typename T>
    static void registerModule(const std::string& name) {
        static_assert(std::is_base_of_v<SimModule, T>, "T must derive from SimModule");
        auto& registry = getModuleRegistry();
        if (registry.find(name) != registry.end()) {
            return;
        }
        registry[name] = [](const std::string& n, EventQueue* eq) -> SimModule* {
            return new T(n, eq);
        };
    }

    // 保留 unregister/clear/getRegisteredTypes
    static bool unregisterObject(const std::string& name) {
        auto& registry = getObjectRegistry();
        auto it = registry.find(name);
        if (it != registry.end()) {
            registry.erase(it);
            DPRINTF(MODULE, "[ModuleFactory] Unregistered object type: %s\n", name.c_str());
            return true;
        }
        DPRINTF(MODULE, "[ModuleFactory] Attempted to unregister unknown object type: %s\n", name.c_str());
        return false;
    }

    static bool unregisterModule(const std::string& name) {
        auto& registry = getModuleRegistry();
        auto it = registry.find(name);
        if (it != registry.end()) {
            registry.erase(it);
            DPRINTF(MODULE, "[ModuleFactory] Unregistered module type: %s\n", name.c_str());
            return true;
        }
        DPRINTF(MODULE, "[ModuleFactory] Attempted to unregister unknown module type: %s\n", name.c_str());
        return false;
    }

    // ── D5 类型级蓝图默认路径注册表 ──────────────────────────────────────
    // 键 = JSON type 短名；同 (type,path) 幂等；同 type 异 path 先检后插 fail-loud；
    // 空 type/path 抛 std::invalid_argument；注册期不检查文件存在性。
    static void registerBlueprint(const std::string& type, const std::string& path) {
        if (type.empty() || path.empty()) {
            throw std::invalid_argument(
                "ModuleFactory::registerBlueprint: type and path must be non-empty");
        }
        auto& registry = getBlueprintRegistry();
        auto it = registry.find(type);
        if (it != registry.end()) {
            if (it->second == path) {
                return; // 同 (type, path) 幂等
            }
            throw std::runtime_error(
                "ModuleFactory::registerBlueprint: conflicting path for type '" + type +
                "': existing='" + it->second + "' new='" + path + "'");
        }
        registry[type] = path;
    }

    static std::optional<std::string> getBlueprint(const std::string& type) {
        if (type.empty()) {
            return std::nullopt;
        }
        const auto& registry = getBlueprintRegistry();
        auto it = registry.find(type);
        if (it == registry.end()) {
            return std::nullopt;
        }
        return it->second;
    }

    static bool unregisterBlueprint(const std::string& type) {
        if (type.empty()) {
            return false;
        }
        auto& registry = getBlueprintRegistry();
        auto it = registry.find(type);
        if (it == registry.end()) {
            return false;
        }
        registry.erase(it);
        return true;
    }

    static void clearAllObjects() {
        getObjectRegistry().clear();
        DPRINTF(MODULE, "[ModuleFactory] Cleared all registered object types.\n", 0);
    }

    static void clearAllModules() {
        getModuleRegistry().clear();
        DPRINTF(MODULE, "[ModuleFactory] Cleared all registered module types.\n", 0);
    }

    static void clearAllTypes() {
        clearAllObjects();
        clearAllModules();
    }

    static void set_debug_config(bool enable) {
        _debug_config = enable;
    }

    static bool debug_config() {
        return _debug_config;
    }

    static std::vector<std::string> getRegisteredObjectTypes() {
        std::vector<std::string> names;
        for (const auto& kv : getObjectRegistry()) {
            names.push_back(kv.first);
        }
        return names;
    }

    static std::vector<std::string> getRegisteredModuleTypes() {
        std::vector<std::string> names;
        for (const auto& kv : getModuleRegistry()) {
            names.push_back(kv.first);
        }
        return names;
    }

    static std::vector<std::string> getRegisteredTypes() {
        auto obj_names = getRegisteredObjectTypes();
        auto mod_names = getRegisteredModuleTypes();
        obj_names.insert(obj_names.end(), mod_names.begin(), mod_names.end());
        return obj_names;
    }

    bool instantiateAll(const json& config);
    void startAllTicks();

    /// 声明配置来源（路径）—— 仅供 `instantiateAll` 的未注册类型报错使用。
    /// ⚠️ 不影响任何装配行为（⛔ 不得据此做分支）。
    void set_config_source(const std::string& path) { config_source_ = path; }

    /// 采纳**壳钩子自建**的 pair（ADR-X.22 V22-19「钩子所建 pair 已入图」）
    ///
    /// 动机：壳在 `on_assembled()` 里自建的 `PortPair` 若**不**进入本 factory 的
    /// `port_pairs_` ⇒ 装配期环检测图**看不见**它 ⇒ 壳内接线形成的环漏检。
    /// ⇒ 壳把自建 pair 交给宿主 factory ⇒ 图与所有权同时归位。
    ///
    /// ⚠️ 所有权随之转移给本 factory（`port_pairs_`）⇒ 壳**不得**再持有同一 pair。
    /// ⚠️ 生命周期：factory 是壳的成员 ⇒ pair 随壳销毁；端口由壳持有 ⇒
    ///    `PortPair` 不析构端口（仅 2 指针）⇒ 无双删。
    void adoptExternalPair(std::unique_ptr<PortPair> p);

    SimObject* getInstance(const std::string& name) const {
        auto it = instances.find(name);
        return it != instances.end() ? it->second.get() : nullptr;
    }

    // 模板化版本：支持类型安全的 downcast
    template<typename T>
    T* getInstance(const std::string& name) const {
        auto it = instances.find(name);
        if (it != instances.end()) {
            return dynamic_cast<T*>(it->second.get());
        }
        return nullptr;
    }

    // RAII 所有权: 返回 unique_ptr map。空检查 (.empty()/.size()) 与 value type 无关,
    // 现有调用者无需改动; 迭代访问 value 的调用者需 `.get()` 转 raw (4 文件已更新)。
    const std::unordered_map<std::string, std::unique_ptr<SimObject>>& getAllInstances() const {
        return instances;
    }

    static void listRegisteredTypes() {
        std::println("[ModuleFactory] Registered SimObjects:");
        for (const auto& name : getRegisteredObjectTypes()) {
            std::println("  - {}", name);
        }
        std::println("[ModuleFactory] Registered SimModules:");
        for (const auto& name : getRegisteredModuleTypes()) {
            std::println("  - {}", name);
        }
    }

    // ========================================================================
    // 性能指标管理
    // ========================================================================

    /**
     * @brief 启用性能指标收集
     * @param enabled true 启用，false 禁用
     * 
     * 必须在 instantiateAll() 之前调用，以便在模块实例化时传递 stats parent
     */
    void enable_metrics(bool enabled = true) {
        _metrics_enabled = enabled;
        if (enabled && !_stats_root) {
            _stats_root = std::make_unique<tlm_stats::StatGroup>("system");
        }
    }

    /**
     * @brief 获取统计根组
     * @return StatGroup* 根组指针，如果 metrics 未启用返回 nullptr
     */
    tlm_stats::StatGroup* stats_root() {
        return _stats_root.get();
    }

    /**
     * @brief 导出所有指标到文件（gem5 风格）
     * @param path 输出文件路径
     */
    void dump_metrics(const std::string& path) {
        if (!_stats_root) return;
        std::ofstream ofs(path);
        if (!ofs.is_open()) {
            DPRINTF(MODULE, "[ModuleFactory] Failed to open metrics file: %s\n", path.c_str());
            return;
        }
        ofs << "---------- Begin Simulation Statistics ----------\n";
        _stats_root->dump(ofs);
        ofs << "---------- End Simulation Statistics ----------\n";
        ofs.close();
    }

    /**
     * @brief 重置所有指标
     */
    void reset_metrics() {
        if (_stats_root) {
            _stats_root->reset();
        }
    }

    /**
     * @brief 是否启用指标收集
     */
    bool metrics_enabled() const { return _metrics_enabled; }

    static bool validate_domain_boundary(
        const std::string& src_module,
        const std::string& dst_module,
        const std::string& src_domain,
        const std::string& bridge_name = "");

    // ══════════════════════════════════════════════════════════════════
    //  协议桥注册表(per `cpptlm-cep-cohif-carrier` Phase 3 / 判据 CC-05)
    // ══════════════════════════════════════════════════════════════════
    //
    // ⚠️ **死钩子 → 活钩子**(per CC-05 ①):改动前 `register_protocol_bridge(name)`
    //    只把名字塞进一个 `unordered_set`,而 `get_bridges()` 位于 `private:` 段
    //    ⇒ **全仓无人读** ⇒ write-only 死钩子。
    //    改动后:注册表存 **name → factory**,且 **public 可读** ⇒ 可被断言。
    //
    // ⚠️ **签名形态**(per `06 号 §9.3` + design `D-γ`):`(name, factory_lambda)`。
    //    **不**引入独立 factory 抽象类(per `06 号 §11.2` P3 子项的显式偏离)。
    //
    // ⚠️ **旧单参签名已移除**:全仓零调用点 ⇒ 无兼容负担;且保留「只给名字、不给
    //    工厂」的形态会制造「注册了却造不出桥」—— 正是 CC-05 反向 fixture
    //    「只注册不消费 ⇒ 必红」要抓的形态 ⇒ 不保留。
    using ProtocolBridgeFactory = std::function<cpptlm::ProtocolBridgeEr*()>;

    static void register_protocol_bridge(const std::string& bridge_name,
                                         ProtocolBridgeFactory factory) {
        auto& registry = get_bridges();
        if (registry.find(bridge_name) != registry.end()) {
            return;  // early-return on duplicate(与 registerObject 一致的 ODR-safe 模式)
        }
        registry.emplace(bridge_name, std::move(factory));
    }

    /// 已注册的协议桥(**public 可读** ⇒ 不再是 write-only 死钩子,per CC-05 ①)
    static std::unordered_map<std::string, ProtocolBridgeFactory>& get_bridges() {
        static std::unordered_map<std::string, ProtocolBridgeFactory> bridges;
        return bridges;
    }

    /// 本次装配**已消费**的桥名(per CC-05 ②「注册与消费成对」)
    const std::unordered_set<std::string>& consumed_bridges() const { return consumed_bridges_; }

    /// **死桥**清单:注册了但本次装配**未**消费 ⇒ 「注册与消费不成对」
    ///
    /// ⚠️ **不**让装配失败 —— 多拓扑共用同一进程级注册表时,某个拓扑不引用
    ///    全部桥是**正常**的 ⇒ 强制失败会误伤。
    ///    ⇒ 以**清单**形式暴露,由判据测试断言其非空(per CC-05 反向 fixture
    ///    「只注册不消费 ⇒ 必红」)。生产侧记 warning 日志。
    std::vector<std::string> unconsumed_bridges() const;

    // ══════════════════════════════════════════════════════════════════
    //  协议桥装配期判据(**可独立单测** —— Step 7.5 与判据测试调用**同一份**)
    // ══════════════════════════════════════════════════════════════════
    //
    // ⚠️ **为什么抽成 public 静态函数**:反向 fixture 必须能在**不**跑完整
    //    `instantiateAll` 的前提下断言「元数据不合规 ⇒ 红」⇒ 判据逻辑
    //    **不可**只存在于装配流程的局部变量里。
    //
    /// per-bridge 元数据判据(per CC-05 ④):
    ///   · `protocol_id_` 非零
    ///   · `bridge_id_` 非零
    ///   · `protocol_id_` 与 `expected_protocol_id` 一致
    ///     (`expected_protocol_id == 0` ⇒ 该桥未声明 `protocol_instance` ⇒ 跳过此项)
    static bool validate_bridge_metadata(const cpptlm::ProtocolBridgeEr* bridge,
                                         std::uint8_t expected_protocol_id, std::string* why);

    /// `bridge_id_` 唯一性判据(per CC-05 ④「同一 ModuleFactory 内不重复」)
    ///
    /// @param assigned 已分配出去的 (bridge_id, 桥名) 对
    /// @param candidate_id 待分配者的 `bridge_id_`
    static bool check_bridge_id_collision(
        const std::vector<std::pair<std::uint16_t, std::string>>& assigned,
        std::uint16_t candidate_id, const std::string& candidate_name, std::string* why);

#ifdef CPPTLM_TESTING
public:
    // P1 测试辅助: 直接向 instances 添加 (绕过 instantiateAll 的 8 步流程)
    // 接受 unique_ptr 转移动所有权, 与 RAII 设计一致。
    void addInstanceForTesting(const std::string& name, std::unique_ptr<SimObject> obj) {
        instances[name] = std::move(obj);
    }
    // P1 测试辅助: 按名**只读**取实例 —— 端到端断言需要拿到装配出来的模块
    // (如 Phase 5 的「一次 CohIf 事务穿过 adapter 抵达对端」)。
    SimObject* getInstanceForTesting(const std::string& name) const {
        auto it = instances.find(name);
        return (it == instances.end()) ? nullptr : it->second.get();
    }
#endif
};

// 旧的 parsePortSpec 函数，保留向后兼容性
std::pair<std::string, std::string> parsePortSpec(const std::string& full_name);

#endif // MODULE_FACTORY_HH
