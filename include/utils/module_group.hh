// include/utils/module_group.hh
#ifndef MODULE_GROUP_HH
#define MODULE_GROUP_HH

#include <algorithm>
#include <cstdint>
#include <cstdio>
#include <iterator>
#include <map>
#include <memory>
#include <print>
#include <set>
#include <string>
#include <unordered_map>
#include <unordered_set>
#include <utility>
#include <vector>
#include "core/sim_core.hh"
#include "core/sim_object.hh"
#include "utils/wildcard.hh"

// ── 装配域（per `ADR-X.24` D1/D2 · change `cpptlm-module-group-instance-registry-fix`）──
//
// 同一进程内可有多个**独立装配域**（各自顶层 `ModuleFactory` 的一次或多次装配）。
// 域内登记按 `(owner, generation)` 归属：
//   - `owner`      = 工厂稳定序号（构造时单调分配，跨进程唯一）；
//   - `generation` = 每次 `instantiateAll` 自增。
// ⇒ 清理按「整代」或「整 owner」**批量**摘除（替代旧的按名点摘），
//    且同名实例可跨 owner 共存（不再 `[name] = obj` 静默覆盖）。
// ⛔ 存储/清理**只认**本类型实例（工厂经 `ctx_` 持有），⛔ 不按任何环境栈顶猜归属。
class AssemblyContext {
public:
    using OwnerId = std::uint64_t;
    using Generation = std::uint32_t;

    // 实例登记表：owner → generation → name → SimObject*
    // 用 `std::map` 保证遍历序确定（D4 去重 / V24-6 逐字节比对的前提）。
    using InstanceTable =
        std::map<OwnerId, std::map<Generation, std::map<std::string, SimObject*>>>;

    // ADR-X.25 D25-4：装配期端口粒度边（(owner, generation) 归属；根级全树环检测用）
    struct StoredEdge {
        SimObject* from_owner = nullptr;
        std::string from_port;
        SimObject* to_owner = nullptr;
        std::string to_port;
        bool request = true;   // true = Request 桶；false = Response 桶
    };
    using EdgeTable =
        std::map<OwnerId, std::map<Generation, std::vector<StoredEdge>>>;

    struct GroupEntry {
        OwnerId owner = 0;
        Generation generation = 0;
        std::vector<std::string> members;
    };

    // ── 实例 ──
    void registerInstance(OwnerId owner, Generation gen, const std::string& name,
                          SimObject* obj) {
        instance_table_[owner][gen][name] = obj;
    }

    // ── 端口粒度边（ADR-X.25 D25-4）──
    void addEdge(OwnerId owner, Generation gen, const StoredEdge& e) {
        edge_table_[owner][gen].push_back(e);
    }
    std::vector<StoredEdge> allEdges() const {
        std::vector<StoredEdge> out;
        for (const auto& [o, gens] : edge_table_) {
            (void)o;
            for (const auto& [g, edges] : gens) {
                (void)g;
                out.insert(out.end(), edges.begin(), edges.end());
            }
        }
        return out;
    }
    void clearEdges() { edge_table_.clear(); }

    void eraseInstance(OwnerId owner, Generation gen, const std::string& name) {
        auto oit = instance_table_.find(owner);
        if (oit == instance_table_.end()) return;
        auto git = oit->second.find(gen);
        if (git == oit->second.end()) return;
        git->second.erase(name);
        if (git->second.empty()) oit->second.erase(git);
        if (oit->second.empty()) instance_table_.erase(oit);
    }

    // D2 清理点 2：失败早退按 `(owner, gen)` **整批**撤销（修复 F-11 的单名残留）。
    // ⚠️ **组定义也带 `(owner, gen)` ⇒ 本代定义的组必须同批撤销**：否则失败代遗留的组
    //    仍出现在 `groupNames()` 里，且其成员指向**已析构**的实例（悬垂名）。
    //    （critic S2 · 2026-12-13：原实现只清实例表 ⇒ `design.md` 的「整批撤销本代」措辞不成立）
    // ⚠️ 域内同名组**后写覆盖** ⇒ 撤销的是「最后定义者」那一条（覆盖前的旧定义本就不保留）。
    void eraseGeneration(OwnerId owner, Generation gen) {
        auto oit = instance_table_.find(owner);
        if (oit != instance_table_.end()) {
            oit->second.erase(gen);
            if (oit->second.empty()) instance_table_.erase(oit);
        }
        auto eit = edge_table_.find(owner);
        if (eit != edge_table_.end()) {
            eit->second.erase(gen);
            if (eit->second.empty()) edge_table_.erase(eit);
        }
        for (auto it = groups_.begin(); it != groups_.end();) {
            const bool mine = it->second.owner == owner && it->second.generation == gen;
            it = mine ? groups_.erase(it) : std::next(it);
        }
    }

    // D2 清理点 1 / 3：按 owner **整批**摘除实例 + **只清本 owner** 的组定义。
    // ⛔ 不再是 `clearAllGroups()` 的全域清（嵌套工厂析构不得抹掉兄弟/父的组）。
    void eraseOwner(OwnerId owner) {
        instance_table_.erase(owner);
        edge_table_.erase(owner);
        for (auto it = groups_.begin(); it != groups_.end();) {
            it = (it->second.owner == owner) ? groups_.erase(it) : std::next(it);
        }
    }

    void clearAll() {
        instance_table_.clear();
        edge_table_.clear();
        groups_.clear();
    }

    // ── 失败路径恢复（`ADR-X.24` §Status Update 2026-12-14「S1 收口」SU · 子方案 (B)）──
    //
    // 快照内容 = **入口时刻 as-of-now 视图**：本 owner 各代的实例条目 + 本 owner **拥有**的
    // 组定义（⛔ 不含「已被他人覆盖掉」的旧定义 —— 组表按名覆盖且无历史）。
    struct OwnerSnapshot {
        std::map<Generation, std::map<std::string, SimObject*>> instances;
        std::map<Generation, std::vector<StoredEdge>> edges;
        std::vector<std::pair<std::string, GroupEntry>> groups;

        bool empty() const { return instances.empty() && edges.empty() && groups.empty(); }
    };

    /// 只读访问器（值拷贝）—— 供快照与诊断复用。
    std::map<Generation, std::map<std::string, SimObject*>> ownerInstances(
        OwnerId owner) const {
        std::map<Generation, std::map<std::string, SimObject*>> out;
        auto it = instance_table_.find(owner);
        if (it != instance_table_.end()) out = it->second;
        return out;
    }

    std::map<Generation, std::vector<StoredEdge>> ownerEdges(OwnerId owner) const {
        std::map<Generation, std::vector<StoredEdge>> out;
        auto it = edge_table_.find(owner);
        if (it != edge_table_.end()) out = it->second;
        return out;
    }

    std::vector<std::pair<std::string, GroupEntry>> ownerGroups(OwnerId owner) const {
        std::vector<std::pair<std::string, GroupEntry>> out;
        for (const auto& kv : groups_) {
            if (kv.second.owner == owner) out.emplace_back(kv.first, kv.second);
        }
        return out;
    }

    /// **原子**「快照 + 摘除」：返回快照，语义等价于 `eraseOwner(owner)` 但保留可恢复副本。
    /// ⚠️ 调用方须把它作为 `AssemblyScope` 的**构造实参**（实参求值先于构造体 ⇒ 快照必然
    ///    早于任何本代登记）；⛔ 不要写成「先 `eraseOwner` 再另行快照」。
    [[nodiscard]] OwnerSnapshot detachOwner(OwnerId owner) {
        OwnerSnapshot snap;
        snap.instances = ownerInstances(owner);
        snap.edges = ownerEdges(owner);
        snap.groups = ownerGroups(owner);
        eraseOwner(owner);
        return snap;
    }

    /// 按快照内的 `(owner, gen_old)` 恢复实例与组定义。
    /// ⛔ **不得**改用「当前 `gen`」登记（否则下一次 `eraseGeneration` 会把它当本代清掉）。
    /// ⚠️ 组名冲突时按 `defineGroup` 的**按名覆盖**语义覆盖（与既有语义一致）。
    void restoreOwner(OwnerId owner, OwnerSnapshot&& snap) {
        for (auto& [gen, names] : snap.instances) {
            for (auto& [n, obj] : names) {
                instance_table_[owner][gen][n] = obj;
            }
        }
        for (auto& [gen, edges] : snap.edges) {
            edge_table_[owner][gen] = edges;
        }
        for (auto& [name, entry] : snap.groups) {
            groups_[name] = entry;
        }
    }

    // ⚠️ **只清组表**（⛔ 不动实例表、⛔ 不跨 owner 越界）—— 与「进程级默认表」分支语义对称。
    //   （critic S3 · 2026-12-13：`clearAllGroups()` 路由到域时原会调 `clearAll()`
    //    ⇒ 清空整域实例表且跨 owner，与默认分支「只清组表」不对称 ⇒ 公开 API 语义被静默扩大）
    void clearGroups() { groups_.clear(); }

    bool isInstanceRegistered(const std::string& name) const {
        for (const auto& [owner, gens] : instance_table_) {
            for (const auto& [gen, names] : gens) {
                if (names.count(name) != 0) return true;
            }
        }
        return false;
    }

    // 合并视图（跨 owner）：同名**去重**（首次出现者胜 ⇒ owner 升序下即最小 owner）；
    // 输出序 = `(owner, generation, name)` 升序（D4 确定性）。
    // ⚠️ 返回的是**名字**（非指针）⇒ 「取最小 owner」只影响**顺序**，不构成指针选择语义。
    std::vector<std::string> registeredInstanceNames() const {
        std::vector<std::string> out;
        std::unordered_set<std::string> seen;
        for (const auto& [owner, gens] : instance_table_) {
            for (const auto& [gen, names] : gens) {
                for (const auto& [n, obj] : names) {
                    if (obj != nullptr && seen.insert(n).second) out.push_back(n);
                }
            }
        }
        return out;
    }

    // D4：**诊断面** —— 同名参与的 owner 集合（仅 ≥2 owner 的条目）。
    // ⛔ 仅供诊断（`DPRINTF` / topology dump 标注）；⛔ **不得**升级为硬错误
    //    （硬错误判据仍归 `ADR-X.22` V22-21 的 B-7 **来源粒度**，见 D4 依据）。
    std::map<std::string, std::vector<OwnerId>> conflicts() const {
        std::map<std::string, std::set<OwnerId>> acc;
        for (const auto& [owner, gens] : instance_table_) {
            for (const auto& [gen, names] : gens) {
                for (const auto& [n, obj] : names) {
                    if (obj != nullptr) acc[n].insert(owner);
                }
            }
        }
        std::map<std::string, std::vector<OwnerId>> out;
        for (const auto& [n, owners] : acc) {
            if (owners.size() >= 2) out[n].assign(owners.begin(), owners.end());
        }
        return out;
    }

    // ── 组 ──
    // 域内按**组名**覆盖（后定义者胜）—— 与旧全局表语义一致（父 Step 3 先定义、
    // 子装配后定义 ⇒ 子覆盖父）；但每条记录带 `(owner, gen)` ⇒ 可按 owner 精确清理。
    void defineGroup(OwnerId owner, Generation gen, const std::string& name,
                     const std::vector<std::string>& members) {
        groups_[name] = GroupEntry{owner, gen, members};
    }

    void addGroupMember(OwnerId owner, Generation gen, const std::string& group_name,
                        const std::string& member) {
        auto& e = groups_[group_name];
        if (e.members.empty()) {
            e.owner = owner;
            e.generation = gen;
        }
        e.members.push_back(member);
    }

    std::vector<std::string> groupMembers(const std::string& name) const {
        auto it = groups_.find(name);
        return it != groups_.end() ? it->second.members : std::vector<std::string>{};
    }

    std::vector<std::string> groupNames() const {
        std::vector<std::string> out;
        out.reserve(groups_.size());
        for (const auto& kv : groups_) out.push_back(kv.first);
        return out;
    }

private:
    EdgeTable edge_table_;
    InstanceTable instance_table_;
    // 组表用 `unordered_map`：语义上组名顺序无意义，且**沿用旧进程级组表的遍历序类别**
    // （旧实现即 `unordered_map`）⇒ topology dump 的 group 子图输出保持稳定、可与改动前
    // 逐字节比对（V24-6）。实例表仍用 `std::map`（D4 去重 / wildcard 扇出需确定性序）。
    std::unordered_map<std::string, GroupEntry> groups_;
};

class ModuleGroup {
private:
    // 进程级**默认表**：仅在「无装配域可路由」时使用（legacy 独立脚本 / 纯静态调用，
    // per `ADR-X.24` D5）。带工厂的装配一律走 `AssemblyContext`。
    static std::unordered_map<std::string, std::vector<std::string>>& getGroups() {
        static std::unordered_map<std::string, std::vector<std::string>> groups;
        return groups;
    }

    static std::unordered_map<std::string, SimObject*>& getInstanceRegistry() {
        static std::unordered_map<std::string, SimObject*> instances;
        return instances;
    }

    // D5：静态 API 在「无工厂可路由」而退回默认表时，SHALL 告警一次
    // （⛔ 不得静默读空集 —— 否则漏改点表现为「读到空组」而非报错）。
    // inline 函数的局部 static 在 C++17 下跨 TU 唯一 ⇒ 全进程只告警一次。
    static void warnDefaultFallback([[maybe_unused]] const char* api) {
        static bool warned = false;
        if (warned) return;
        warned = true;
        DPRINTF(GROUP,
                "[WARN] ModuleGroup::%s 无装配域可路由 ⇒ 退回进程级默认表 "
                "(ADR-X.24 D5；若为 post-assembly 读请改用 factory 访问器)\n",
                api);
    }

public:
    // 装配期作用域：静态 API 的唯一转发依据（由 `ModuleFactory::instantiateAll`
    // 以 RAII 设置/恢复，per `ADR-X.24` D1「唯一 ambient，范围受限」）。
    struct Scope {
        AssemblyContext* ctx = nullptr;
        AssemblyContext::OwnerId owner = 0;
        AssemblyContext::Generation generation = 0;
    };

    static Scope& tlsScope() {
        static thread_local Scope scope{};
        return scope;
    }

    static Scope swapScope(Scope s) {
        Scope prev = tlsScope();
        tlsScope() = s;
        return prev;
    }
    static const Scope& currentScope() { return tlsScope(); }
    static AssemblyContext* currentContext() { return tlsScope().ctx; }

    // 注册模块实例（供通配符展开使用）
    static void registerInstance(const std::string& name, SimObject* obj) {
        if (tlsScope().ctx != nullptr) {
            tlsScope().ctx->registerInstance(tlsScope().owner, tlsScope().generation, name, obj);
        } else {
            getInstanceRegistry()[name] = obj;
        }
        DPRINTF(GROUP, "[Group] Registered instance '%s'\n", name.c_str());
    }

    // ⛔ **不 delete**（per `ADR-X.24` D3 · change
    // `cpptlm-module-group-unregister-delete-removal` · 2026-12-13）：
    //    `ModuleGroup` **从不**拥有 `SimObject` —— 所有权唯一属 `ModuleFactory` 的
    //    `unique_ptr`（见 `eraseInstance` 注释）。旧的 `delete` 语义与该所有权**冲突**
    //    ⇒ 任何调用方都会与 `unique_ptr` 双重释放（`ADR-X.23` F-12 登记的 latent 面；
    //    该函数**零生产调用点** ⇒ 语义修正零回归）。
    //    符号**保留**仅为兼容（公开头 ⇒ 删除即破坏性变更）；新代码请用 `eraseInstance()`。
    [[deprecated("ModuleGroup never owns objects; use eraseInstance() instead")]]
    static void unregisterInstance(const std::string& name) {
        eraseInstance(name);
        DPRINTF(GROUP, "[Group] Unregistered instance '%s'\n", name.c_str());
    }

    // Erase a single name from the instance registry without deleting the
    // SimObject (caller owns the object and is responsible for its lifetime).
    static void eraseInstance(const std::string& name) {
        if (tlsScope().ctx != nullptr) {
            tlsScope().ctx->eraseInstance(tlsScope().owner, tlsScope().generation, name);
        } else {
            getInstanceRegistry().erase(name);
        }
    }

    // Clear all groups. No longer used by `~ModuleFactory`（D2 改为按 owner 精确清理）；
    // 保留供显式全清（legacy 默认表 / 测试）。
    // ⚠️ 语义**只清组表**（⛔ 不清实例表、⛔ 不跨 owner 越界）—— 路由分支与默认表分支**对称**。
    //   （critic S3 · 2026-12-13：原路由分支调 `ctx->clearAll()` ⇒ 整域实例表被清且跨 owner）
    static void clearAllGroups() {
        if (tlsScope().ctx != nullptr) {
            tlsScope().ctx->clearGroups();
            return;  // ⛔ 路由到域时**不碰**进程级默认表
        }
        getGroups().clear();
    }

    static bool isInstanceRegistered(const std::string& name) {
        if (tlsScope().ctx != nullptr) return tlsScope().ctx->isInstanceRegistered(name);
        warnDefaultFallback("isInstanceRegistered");
        return getInstanceRegistry().count(name) > 0;
    }

    static std::vector<std::string> getRegisteredInstanceNames() {
        if (tlsScope().ctx != nullptr) return tlsScope().ctx->registeredInstanceNames();
        warnDefaultFallback("getRegisteredInstanceNames");
        std::vector<std::string> names;
        for (const auto& kv : getInstanceRegistry()) {
            names.push_back(kv.first);
        }
        return names;
    }

    // 定义组
    static void define(const std::string& name, const std::vector<std::string>& members) {
        if (tlsScope().ctx != nullptr) {
            tlsScope().ctx->defineGroup(tlsScope().owner, tlsScope().generation, name, members);
        } else {
            getGroups()[name] = members;
        }
        DPRINTF(GROUP, "[Group] Defined group '%s' with %zu members\n", name.c_str(),
                members.size());
    }

    // 添加成员
    static void addMember(const std::string& group_name, const std::string& member) {
        if (tlsScope().ctx != nullptr) {
            tlsScope().ctx->addGroupMember(tlsScope().owner, tlsScope().generation, group_name,
                                           member);
        } else {
            getGroups()[group_name].push_back(member);
        }
    }

    // 获取组成员
    // ⚠️ D5：无域可路由时**必须告警**（⛔ 不得静默读空集 —— 漏改点正表现为「读到空组」）。
    //   （critic S5 · 2026-12-13：`getMembers` 原静默返回空集；它恰是本 change 迁走的读口）
    static std::vector<std::string> getMembers(const std::string& name) {
        if (tlsScope().ctx != nullptr) return tlsScope().ctx->groupMembers(name);
        warnDefaultFallback("getMembers");
        auto it = getGroups().find(name);
        return it != getGroups().end() ? it->second : std::vector<std::string>{};
    }

    // 是否是组引用
    static bool isGroupReference(const std::string& str) {
        return str.rfind("group:", 0) == 0;
    }

    // 解析组名
    static std::string extractGroupName(const std::string& str) {
        if (isGroupReference(str)) {
            return str.substr(6);
        }
        return "";
    }

    // 根据组名获取模块名列表（带通配符展开）
    // ⚠️ 输出**集合**与旧实现等价（字面成员不去重）；**顺序**由旧实现的 `unordered_map`
    //    遍历序改为 `(owner, generation, name)` 升序（确定性）。
    //    唯一差异是**数据源**：装配期/域内读 `AssemblyContext`，否则读默认表。
    static std::vector<std::string> resolve(const std::string& group_ref) {
        if (!isGroupReference(group_ref)) return {};
        std::string name = extractGroupName(group_ref);
        std::vector<std::string> members;
        std::vector<std::string> instance_names;
        if (tlsScope().ctx != nullptr) {
            members = tlsScope().ctx->groupMembers(name);
            if (members.empty()) return {};
            instance_names = tlsScope().ctx->registeredInstanceNames();
        } else {
            warnDefaultFallback("resolve");
            members = getMembers(name);
            if (members.empty()) return {};
            for (const auto& kv : getInstanceRegistry()) {
                instance_names.push_back(kv.first);
            }
        }

        std::vector<std::string> resolved;
        for (const auto& pattern : members) {
            // 检查是否包含通配符
            if (pattern.find('*') != std::string::npos ||
                pattern.find('?') != std::string::npos) {
                // 通配符展开：遍历当前域（或默认表）的实例名
                for (const auto& inst_name : instance_names) {
                    if (Wildcard::match(pattern, inst_name)) {
                        resolved.push_back(inst_name);
                    }
                }
            } else {
                // 无通配符：直接添加
                resolved.push_back(pattern);
            }
        }
        return resolved;
    }

    // clearAll: clears the default registry + the current context (if routed).
    // ⚠️ **域级全清**（含**实例表**、**跨 owner**）—— 与 `clearAllGroups()`（只清组表）区分。
    // ⛔ `ModuleGroup` 从不拥有对象 —— 纯登记面重置，不是所有权析构。
    // 历史：此前对每个 SimObject `delete` 导致 `SimModule` 内部工厂在级联析构中
    // 重入 `clearAll` 的双重释放；已改为纯重置。
    static void clearAll() {
        getInstanceRegistry().clear();
        getGroups().clear();
        if (tlsScope().ctx != nullptr) {
            tlsScope().ctx->clearAll();
        }
    }

    static std::vector<std::string> getAllGroupNames() {
        if (tlsScope().ctx != nullptr) return tlsScope().ctx->groupNames();
        warnDefaultFallback("getAllGroupNames");
        std::vector<std::string> names;
        for (const auto& kv : getGroups()) {
            names.push_back(kv.first);
        }
        return names;
    }

    // 列出所有组（调试用）
    static void listAllGroups() {
        std::println("[ModuleGroup] Defined groups:");
        if (tlsScope().ctx != nullptr) {
            for (const auto& n : tlsScope().ctx->groupNames()) {
                std::print("  {}: ", n);
                auto members = tlsScope().ctx->groupMembers(n);
                for (size_t i = 0; i < members.size(); ++i) {
                    std::print("{}{}", members[i], i + 1 == members.size() ? "\n" : ", ");
                }
            }
            return;
        }
        for (const auto& kv : getGroups()) {
            std::print("  {}: ", kv.first);
            for (size_t i = 0; i < kv.second.size(); ++i) {
                std::print("{}{}", kv.second[i], i == kv.second.size() - 1 ? "\n" : ", ");
            }
        }
    }

};

#endif
