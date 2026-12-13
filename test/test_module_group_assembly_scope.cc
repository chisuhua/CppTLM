// test/test_module_group_assembly_scope.cc
// 装配域隔离与按 owner 归属的判别用例（per `ADR-X.24` V24-* 判据 ·
// change `cpptlm-module-group-instance-registry-fix`）。
//
// ⚠️ 每条判据都要求「旧实现 / 变异实现必红」——取证方式记录在用例注释里
//    （旧实现无域概念 ⇒ 全局单表按名覆盖 / 析构按名误摘 / 二次装配残留悬垂名）。
#include <memory>
#include <set>
#include <stdexcept>
#include <string>
#include <vector>

#include "catch_amalgamated.hpp"
#include "core/event_queue.hh"
#include "core/module_factory.hh"
#include "core/sim_module.hh"
#include "mock_modules.hh"

using json = nlohmann::json;

namespace {

// 一个不加载参数的 SimModule 探针：在 `set_config` 时记录「此时是否已有装配域」
// —— 用于 V24-8 ⑤ 断言「创建后立即注入」早于 `set_config`（`PcieEndpointIP`
// 在 `set_config` 内触发 composite 装配，是唯一需要这条时序保证的入口）。
// ⛔ 不调基类：本探针无参数，避免与参数准入面耦合。
class ScopeProbeModule : public SimModule {
public:
    bool set_config_called = false;
    std::shared_ptr<AssemblyContext> ctx_at_set_config;

    explicit ScopeProbeModule(const std::string& n, EventQueue* eq) : SimModule(n, eq) {}
    void set_config(const json&) override {
        set_config_called = true;
        ctx_at_set_config = getInternalFactory().assembly_context();
    }
};

// 一个在参数含 `boom: true` 时抛异常的 SimModule，用于制造「已登记若干实例后早退」
// 的失败路径（V24-3 ①）。`set_config` 的异常由 ModuleFactory 的 try/catch 转成
// `return false`（`src/core/module_factory.cc` Step 2）。
class ThrowOnConfigModule : public SimModule {
public:
    explicit ThrowOnConfigModule(const std::string& n, EventQueue* eq) : SimModule(n, eq) {}
    void set_config(const json& p) override {
        if (p.value("boom", false)) throw std::runtime_error("boom (test probe)");
    }
};

void ensure_types_registered() {
    static const bool once = [] {
        ModuleFactory::registerObject<MockSim>("MockSim");
        ModuleFactory::registerModule<ScopeProbeModule>("ScopeProbe");
        ModuleFactory::registerModule<ThrowOnConfigModule>("ThrowOnConfig");
        return true;
    }();
    (void)once;
}

json make_cfg(const std::vector<std::string>& names) {
    json mods = json::array();
    for (const auto& n : names) {
        mods.push_back({{"name", n}, {"type", "MockSim"}});
    }
    return json{{"modules", mods}, {"connections", json::array()}};
}

std::set<std::string> to_set(const std::vector<std::string>& v) {
    return std::set<std::string>(v.begin(), v.end());
}

}  // namespace

// ─────────────────────────────────────────────────────────────────────────────
// V24-1（G-1 组表隔离）：A、B 两个独立装配**同时存活**，各自定义同名组 `g`
// （成员不同）⇒ 各自上下文得**自己的**成员。
// 旧实现必红：全局组表后写覆盖 ⇒ A 读到 B 的成员。
// ─────────────────────────────────────────────────────────────────────────────
TEST_CASE("V24-1: 组表按装配域隔离（同名组互不覆盖）", "[module][group][assembly-scope]") {
    ensure_types_registered();
    EventQueue eq;

    ModuleFactory a(&eq);
    ModuleFactory b(&eq);

    json cfg_a = make_cfg({"a1", "a2"});
    cfg_a["groups"] = {{"g", {"a1", "a2"}}};
    json cfg_b = make_cfg({"b1"});
    cfg_b["groups"] = {{"g", {"b1"}}};

    REQUIRE(a.instantiateAll(cfg_a));
    REQUIRE(b.instantiateAll(cfg_b));

    REQUIRE(std::vector<std::string>(a.groupMembers("g")) ==
            std::vector<std::string>({"a1", "a2"}));
    REQUIRE(std::vector<std::string>(b.groupMembers("g")) == std::vector<std::string>({"b1"}));
}

// ─────────────────────────────────────────────────────────────────────────────
// V24-2a（G-1/G-2 跨域隔离）：A、B 两个**独立域**同时存活，各注册 `dup` 与独有实例，
// 组 `all: ["*"]` ⇒ 各自解析含己方成员且**不含**对方独有实例；跨域**不互报冲突**。
// 旧实现必红：全局表后写覆盖 ⇒ `a_only` 丢失 / 双方看见彼此。
// ─────────────────────────────────────────────────────────────────────────────
TEST_CASE("V24-2a: 跨域隔离（wildcard 不含对方实例 + 不互报冲突）",
          "[module][group][assembly-scope]") {
    ensure_types_registered();
    EventQueue eq;

    ModuleFactory a(&eq);
    ModuleFactory b(&eq);

    json cfg_a = make_cfg({"dup", "a_only"});
    cfg_a["groups"] = {{"all", {"*"}}};
    json cfg_b = make_cfg({"dup", "b_only"});
    cfg_b["groups"] = {{"all", {"*"}}};

    REQUIRE(a.instantiateAll(cfg_a));
    REQUIRE(b.instantiateAll(cfg_b));

    const auto ra = to_set(a.resolveGroup("group:all"));
    const auto rb = to_set(b.resolveGroup("group:all"));

    REQUIRE(ra == std::set<std::string>({"dup", "a_only"}));
    REQUIRE(rb == std::set<std::string>({"dup", "b_only"}));
    REQUIRE(ra.count("b_only") == 0);
    REQUIRE(rb.count("a_only") == 0);

    // 跨域不互报冲突（各自域内只有己方 owner）。
    REQUIRE(a.assembly_context()->conflicts().empty());
    REQUIRE(b.assembly_context()->conflicts().empty());
}

// ─────────────────────────────────────────────────────────────────────────────
// V24-2b（D4 同期冲突 · 诊断不升级）：**真实同树嵌套** —— 顶层两个兄弟壳
// `shellA` / `shellB`（各自 internal_factory 是不同 owner，但共享顶层的同一域）
// 各内联一个 `dup` ⇒ 域层 `conflicts()` 含 `dup` 且列出 **2 个 owner**（诊断可见）。
// ⛔ **同时断言装配成功**（硬错误不触发）—— 硬错误仍归 B-7 的来源粒度（AC-11 变异守住）。
// 变异必红：若去掉按 owner 的冲突登记 ⇒ conflicts 为空。
// ─────────────────────────────────────────────────────────────────────────────
TEST_CASE("V24-2b: 同域多 owner 同名 ⇒ conflicts 诊断可见（不升级硬错误）",
          "[module][group][assembly-scope]") {
    ensure_types_registered();
    EventQueue eq;

    ModuleFactory top(&eq);
    json cfg = {{"modules",
                 json::array({
                     {{"name", "shellA"},
                      {"type", "ScopeProbe"},
                      {"params", json::object()},
                      {"modules", json::array({{{"name", "dup"}, {"type", "MockSim"}}})}},
                     {{"name", "shellB"},
                      {"type", "ScopeProbe"},
                      {"params", json::object()},
                      {"modules", json::array({{{"name", "dup"}, {"type", "MockSim"}}})}},
                 })},
                {"connections", json::array()}};

    // 同一子树根下的兄弟同名 **不** 触发硬错误（既有正控语义）。
    REQUIRE(top.instantiateAll(cfg));

    const auto conflicts = top.assembly_context()->conflicts();
    REQUIRE(conflicts.count("dup") == 1);
    REQUIRE(conflicts.at("dup").size() == 2);

    // 两个 owner 的登记都存活（未被覆盖 —— 诊断不改变存储语义）。
    const auto names = to_set(top.registeredInstanceNames());
    REQUIRE(names.count("dup") == 1);
    REQUIRE(names.count("shellA") == 1);
    REQUIRE(names.count("shellB") == 1);
}

// ─────────────────────────────────────────────────────────────────────────────
// V24-3（G-2 残留 · 真实源）：
//   ① 同一 `ModuleFactory`：第一次装配在**已登记若干实例后**早退（第二模块
//      `set_config` 抛出 ⇒ Step 2 `return false`）⇒ 第二次装配成功，残留名必须清零；
//   ② 同一工厂**二次装配**（不同实例名）⇒ 旧代整批摘除。
// 旧实现必红：① 失败批名字留在全局表 ⇒ 第二次读到 `ok1`；② F-12 悬垂名。
// ⛔ 不用「成功装配 → 正常析构 → 装配」作夹具（旧实现即绿）。
// ─────────────────────────────────────────────────────────────────────────────
TEST_CASE("V24-3: 失败早退无残留 + 二次装配无悬垂名", "[module][group][assembly-scope]") {
    ensure_types_registered();
    EventQueue eq;

    ModuleFactory f(&eq);

    // ① 失败早退：ok1 已登记，boom 的 set_config 抛出 ⇒ 整代回滚。
    json failing = {{"modules",
                     json::array({
                         {{"name", "ok1"}, {"type", "MockSim"}},
                         {{"name", "boom"}, {"type", "ThrowOnConfig"}, {"params", {{"boom", true}}}},
                     })},
                    {"connections", json::array()}};
    REQUIRE_FALSE(f.instantiateAll(failing));
    REQUIRE(f.registeredInstanceNames().empty());

    // 失败后同一工厂再装配 ⇒ 只有本次的名字。
    REQUIRE(f.instantiateAll(make_cfg({"clean"})));
    REQUIRE(f.registeredInstanceNames() == std::vector<std::string>({"clean"}));

    // ② 二次装配（不同实例名）⇒ 旧代整批摘除。
    REQUIRE(f.instantiateAll(make_cfg({"r2"})));
    REQUIRE(f.registeredInstanceNames() == std::vector<std::string>({"r2"}));
}

// ─────────────────────────────────────────────────────────────────────────────
// V24-3 ③（critic S2 · 失败早退的**组定义**撤销）：顶层 config 含 `groups`，
// 且失败点位于 Step 3「解析 groups」**之后**（嵌套壳装配失败）⇒ 失败代定义的组
// 必须同批撤销，否则 `factory.groupNames()` 仍返回该组、其成员指向**已析构**的实例
// （悬垂名）。⛔ 前两条夹具的失败点在 Step 2（组定义之前）⇒ 覆盖不到本缺口。
// 旧实现必红：`eraseGeneration` 只清实例表 ⇒ 组残留。
// ─────────────────────────────────────────────────────────────────────────────
TEST_CASE("V24-3c: 失败早退（组定义之后）⇒ 组定义同批撤销",
          "[module][group][assembly-scope]") {
    ensure_types_registered();
    EventQueue eq;

    ModuleFactory f(&eq);
    json cfg = {{"modules",
                 json::array({
                     {{"name", "shell"},
                      {"type", "ScopeProbe"},
                      {"params", json::object()},
                      {"modules", json::array({{{"name", "bad"},
                                                {"type", "ThrowOnConfig"},
                                                {"params", {{"boom", true}}}}})}},
                 })},
                {"groups", json{{"g", json::array({"bad"})}}},
                {"connections", json::array()}};

    // 嵌套壳装配失败 ⇒ 顶层失败（失败点在 Step 3 之后）。
    REQUIRE_FALSE(f.instantiateAll(cfg));

    // 失败代定义的组必须已被撤销（否则组内成员指向已析构实例 ⇒ 悬垂名）。
    REQUIRE(f.groupNames().empty());
    REQUIRE(f.groupMembers("g").empty());
    REQUIRE(f.registeredInstanceNames().empty());
}

// ─────────────────────────────────────────────────────────────────────────────
// V24-4（G-3 按名误摘）：A、B 同线程并存（B 后装配）；**提前销毁 A**
// ⇒ B 的 `x` 与 B 的同名组 `g` **同时存活**，A 的 `a_only` 已清除。
// 旧实现必红：全局表按名摘除 ⇒ A 析构摘掉 B 的 `x`。
// ─────────────────────────────────────────────────────────────────────────────
TEST_CASE("V24-4: 提前销毁 A 不误摘 B 的同名实例与组", "[module][group][assembly-scope]") {
    ensure_types_registered();
    EventQueue eq;

    auto a = std::make_unique<ModuleFactory>(&eq);
    json cfg_a = make_cfg({"x", "a_only"});
    cfg_a["groups"] = {{"g", {"x"}}};
    REQUIRE(a->instantiateAll(cfg_a));

    ModuleFactory b(&eq);
    json cfg_b = make_cfg({"x", "b_only"});
    cfg_b["groups"] = {{"g", {"x"}}};
    REQUIRE(b.instantiateAll(cfg_b));

    a.reset();  // 提前销毁 A

    // B 的 `x` 与组 `g` 仍存活。
    REQUIRE(to_set(b.registeredInstanceNames()) == std::set<std::string>({"x", "b_only"}));
    REQUIRE(std::vector<std::string>(b.groupMembers("g")) == std::vector<std::string>({"x"}));
}

// ─────────────────────────────────────────────────────────────────────────────
// V24-8（域归属 · 自建/独立/嵌套共享/早注入/复位）：
//   ① 独立顶层装配前**无域** ⇒ 装配后**有域**；
//   ③ 并存第二个独立装配得到**不同域**；
//   ② 同树嵌套共享**同一域**（壳的 internal_factory 与顶层同一 ctx）；
//   ⑤a standalone `SimModule::simulate_instantiate`（= `DGpuSoc` / `DGpuBoard` 入口
//       的同构形态）自建域；
//   ⑤b `set_config` 时域**已注入**（`PcieEndpointIP` 在 `set_config` 内触发 composite
//       装配 ⇒ 依赖此早注入时序）；
//   ⑥ `instantiateAll` 返回后静态 API 无域可路由（装配期 ambient 已复位）。
// 旧实现必红：无域概念 ⇒ `assembly_context()` 恒为空。
// ─────────────────────────────────────────────────────────────────────────────
TEST_CASE("V24-8: 域自建 / 独立 / 嵌套共享 / 早注入 / 装配后复位",
          "[module][group][assembly-scope]") {
    ensure_types_registered();
    EventQueue eq;

    ModuleFactory a(&eq);
    REQUIRE(a.assembly_context() == nullptr);  // ① 装配前无域
    REQUIRE(a.instantiateAll(make_cfg({"m1"})));
    REQUIRE(a.assembly_context() != nullptr);  // ① 装配后有域

    ModuleFactory b(&eq);
    REQUIRE(b.instantiateAll(make_cfg({"m2"})));
    REQUIRE(b.assembly_context() != a.assembly_context());  // ③ 独立域

    // ⑥ 装配返回后 ambient 已复位 ⇒ 静态 API 无域可路由。
    REQUIRE(ModuleGroup::currentContext() == nullptr);

    // ② + ⑤b：嵌套壳共享同一域，且 `set_config` 时域已注入。
    ModuleFactory top(&eq);
    json cfg = {{"modules",
                 json::array({
                     {{"name", "shell"},
                      {"type", "ScopeProbe"},
                      {"params", json::object()},
                      {"modules", json::array({{{"name", "inner"}, {"type", "MockSim"}}})}},
                 })},
                {"connections", json::array()}};
    REQUIRE(top.instantiateAll(cfg));

    auto* shell = top.getInstance<ScopeProbeModule>("shell");
    REQUIRE(shell != nullptr);
    REQUIRE(shell->set_config_called);
    REQUIRE(shell->ctx_at_set_config != nullptr);                        // ⑤b 早注入
    REQUIRE(shell->ctx_at_set_config == top.assembly_context());         // ② 同一域
    REQUIRE(shell->getInternalFactory().assembly_context() == top.assembly_context());

    // ⑤a standalone SimModule 自建域（DGpuSoc / DGpuBoard 同构入口）。
    ScopeProbeModule solo("solo", &eq);
    REQUIRE(solo.getInternalFactory().assembly_context() == nullptr);
    json solo_cfg = {{"modules", json::array({{{"name", "inner"}, {"type", "MockSim"}}})},
                     {"connections", json::array()}};
    solo.simulate_instantiate(solo_cfg);
    REQUIRE(solo.instantiate_succeeded());
    REQUIRE(solo.getInternalFactory().assembly_context() != nullptr);
}
