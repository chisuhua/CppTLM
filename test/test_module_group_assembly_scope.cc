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
#include "chstream_register.hh"
#include "core/event_queue.hh"
#include "core/module_factory.hh"
#include "core/sim_module.hh"
#include "core/tlm_unit.hh"
#include "mock_modules.hh"
#include "tlm_legacy/gpu/dgpu_board_shell.hh"
#include "tlm_legacy/gpu/dgpu_soc.hh"
#include "tlm_legacy/pcie/pcie_endpoint_ip.hh"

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

// TlmUnit 探针（V24-11 ①/⑧）：① 可在 **Step 9 钩子**抛 = 「末段失败」；
// ② 在 `on_assembled()` 里读 `group:all` 的解析结果 = **装配期可见性**的观察点
//    （此刻 `ModuleGroup::*` 的 ambient 指向本域，`ADR-X.24` D1）。
class HookProbeUnit : public TlmUnit {
public:
    static bool throw_on_hook;
    static std::vector<std::string> seen_group_all;

    explicit HookProbeUnit(const std::string& n, EventQueue* eq) : TlmUnit(n, eq) {}

    void on_assembled() override {
        seen_group_all = ModuleGroup::resolve("group:all");
        if (throw_on_hook) throw std::runtime_error("hook boom (test probe)");
    }

    std::string get_module_type() const override { return "HookProbeUnit"; }
};

bool HookProbeUnit::throw_on_hook = false;
std::vector<std::string> HookProbeUnit::seen_group_all;

void ensure_types_registered() {
    static const bool once = [] {
        ModuleFactory::registerObject<MockSim>("MockSim");
        ModuleFactory::registerModule<ScopeProbeModule>("ScopeProbe");
        ModuleFactory::registerModule<ThrowOnConfigModule>("ThrowOnConfig");
        ModuleFactory::registerModule<HookProbeUnit>("HookProbeUnit");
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
// V24-2b（D4 同期冲突 · 诊断不升级）：**同一 ROOT 下的两个兄弟壳**
// `shellA` / `shellB` —— 两者是**不同** `internal_factory` ⇒ **不同 owner**
// （⇒ 域层 `conflicts()` 可见 2 owner），但**同属一个 root 壳** ⇒ B-7 的来源粒度
// （`ROOT(r)`）判定为**同来源** ⇒ **不**登记歧义 ⇒ **不**触发硬错误。
// ⚠️ 形状必须与既有正控 `B7 T3` 一致（root 壳内两个兄弟分支）：
//    若把两个壳放在**顶层**（各自一个 root）⇒ 跨 root ⇒ B-7 **会**登记歧义 ⇒
//    该形态恰是既有负控 `B7 T4`（跨 root + `group:` ⇒ 硬错误）⇒ 与判据期望**相反**。
//    （architect 复核发现，见 `ADR-X.24` 取证缺口 ①）
// ⛔ `group:` 引用 `dup`：**必须**带（否则硬错误判定点在「用点」，无引用 ⇒ 断言空洞）。
//    期望 = 引用**不**被拒（同来源 ⇒ 非歧义）⇒ 装配成功。
// 变异必红：① 去掉按 owner 的冲突登记 ⇒ `conflicts()` 为空；
//           ② B-7 来源粒度改 owner 粒度（AC-11 / `V24-10`）⇒ 本夹具转红（硬错误触发）。
// ─────────────────────────────────────────────────────────────────────────────
TEST_CASE("V24-2b: 同域多 owner 同名（同一 root 下）⇒ conflicts 诊断可见（不升级硬错误）",
          "[module][group][assembly-scope]") {
    ensure_types_registered();
    EventQueue eq;

    ModuleFactory top(&eq);
    // root 壳内含两个兄弟壳，各注册同名 `dup` ⇒ owner 不同、root 相同。
    json cfg = {{"modules",
                 json::array({
                     {{"name", "root"},
                      {"type", "ScopeProbe"},
                      {"params", json::object()},
                      {"modules", json::array({
                          {{"name", "shellA"},
                           {"type", "ScopeProbe"},
                           {"params", json::object()},
                           {"modules", json::array({{{"name", "dup"}, {"type", "MockSim"}}})}},
                          {{"name", "shellB"},
                           {"type", "ScopeProbe"},
                           {"params", json::object()},
                           {"modules", json::array({{{"name", "dup"}, {"type", "MockSim"}}})}},
                      })}},
                 })},
                {"groups", json{{"dups", json::array({"dup"})}}},
                {"connections",
                 json::array({json{{"src", "group:dups"}, {"dst", "root"}}})}};

    // 同来源（同一 root）⇒ B-7 不判歧义 ⇒ 即使 `group:` 引用该名也不触发硬错误。
    // ⚠️ **必须带 `group:` 连接引用**（B-7 判定点在「用点」）：无引用 ⇒ 歧义登记不影响装配
    //    ⇒ 断言空洞、owner 粒度变异可逃逸（architect 复核发现的首版夹具正是此缺陷）。
    REQUIRE(top.instantiateAll(cfg));

    // 域层诊断可见：同名跨 **2 个 owner**（两个兄弟壳的 internal_factory）。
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
// V24-3 ④（V24-3 ② 的**生产形态** · architect 复核补齐）：判据要求「同一 `internal_factory`
// 二次 `instantiateAll`（`TpcCluster` / `ComputeCluster` / `CepMeshInterconnect` 形态）」，
// 而既有夹具用的是**裸 `ModuleFactory`** ⇒ 形态不符（见 `ADR-X.24` 取证缺口 ③）。
// 本用例用**生产类 `ComputeCluster`** 覆盖该形态：其 `internal_factory` 被连续调用两次 ——
//   ① 基类 `SimModule::simulate_instantiate(cfg)`（cfg 含非空 `modules` 时）⇒ 装 `inline_child`
//   ② `ComputeCluster::simulate_instantiate` 尾部 `internal_factory->instantiateAll(cu_cfg)`
//      ⇒ 装 `cu0` → 其蓝图 `scalar_cache` / `l1_cache`
// ⇒ 第 ② 次的入口必须**先整批摘除本 owner 的旧代登记**（D2 清理点 1）
// ⇒ 域内**无幻影名 / 无重复名**：第 ① 次的 `inline_child` 必须已被摘除（否则即 F-12 悬垂名），
//    wildcard 命中数 = 恰好 3。
// 旧实现必红：进程级单表**从不清理** ⇒ 第 ① 次的 `inline_child` 残留 ⇒ 命中数 4 且名字集多一项。
// ⚠️ 依赖仓根相对路径 `configs/templates/compute_unit_v1.json` ⇒ **须从仓库根运行**。
// ─────────────────────────────────────────────────────────────────────────────
TEST_CASE("V24-3d: 复合壳形态（同一 internal_factory 二次 instantiateAll）⇒ 无幻影名/无重复名",
          "[module][group][assembly-scope]") {
    ensure_types_registered();
    EventQueue eq;

    ModuleFactory top(&eq);
    // `ComputeCluster`（cu_count=1）+ 蓝图模板 + **内联子模块** ⇒ 其 `internal_factory`
    // 被 `instantiateAll` 连续调用**两次**：
    //   ① 基类 `SimModule::simulate_instantiate(cfg)`（因 cfg 含非空 `modules`）⇒ 装 `inline_child`
    //   ② `ComputeCluster::simulate_instantiate` 尾部（装蓝图 `cu_cfg`）⇒ 装 `cu0` → `scalar_cache`/`l1_cache`
    // ⇒ 第 ② 次的入口必须**先整批摘除本 owner 的旧代登记**（D2 清理点 1）
    // ⇒ `inline_child`（第 ① 次的登记）必须**不残留**（否则即 F-12 悬垂名）。
    json cfg = {{"modules",
                 json::array({
                     {{"name", "cu"},
                      {"type", "ComputeCluster"},
                      {"params", {{"cu_count", 1},
                                  {"cu_template", "configs/templates/compute_unit_v1.json"}}},
                      {"modules", json::array({{{"name", "inline_child"},
                                                {"type", "MockSim"}}})}},
                 })},
                {"connections", json::array()}};

    REQUIRE(top.instantiateAll(cfg));

    // 域内名字 = 顶层 `cu` + 第 ② 次装配产生的 `cu0` + 蓝图两件
    // （`scalar_cache` / `l1_cache`）⇒ **无幻影名**（第 ① 次的 `inline_child` 已被旧代
    // 清理摘除）与 **无重复名**。
    const auto names = to_set(top.registeredInstanceNames());
    REQUIRE(names.count("cu") == 1);
    REQUIRE(names.count("cu0") == 1);
    REQUIRE(names.count("scalar_cache") == 1);
    REQUIRE(names.count("l1_cache") == 1);
    REQUIRE(names.count("inline_child") == 0);  // 旧代残留 ⇒ 必红

    // wildcard 展开命中数 = 4（顶层 `cu` + `cu0` + 蓝图两件）⇒ 恰好 4，无残留。
    // ⚠️ 同一形态（带内联 `inline_child`）⇒ 若旧代未清理，`inline_child` 残留 ⇒ 命中 5 ⇒ 必红。
    json probe = {{"modules",
                   json::array({
                       {{"name", "cu"},
                        {"type", "ComputeCluster"},
                        {"params",
                         {{"cu_count", 1},
                          {"cu_template", "configs/templates/compute_unit_v1.json"}}},
                        {"modules", json::array({{{"name", "inline_child"},
                                                  {"type", "MockSim"}}})}},
                   })},
                  {"groups", json{{"all", json::array({"*"})}}},
                  {"connections", json::array()}};
    ModuleFactory top2(&eq);
    REQUIRE(top2.instantiateAll(probe));
    REQUIRE(top2.resolveGroup("group:all").size() == 4);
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

// ─────────────────────────────────────────────────────────────────────────────
// V24-8b（V24-8 ⑤ 的**多卡并存**形态 · architect 复核补齐）：两个**并存**的
// standalone 容器（`DGpuSoc` = `DGpuBoard` 内部同一条路径的载体，per
// `src/tlm/gpu/dgpu_board_shell.cc` 的 `make_unique<DGpuSoc>` ⇒ 「未注入 ⇒ 自建根」）
// ⇒ 各自**独立自建域**，互不可见（域隔离在多卡并存下的表现）。
// ⚠️ 为何用 `DGpuSoc` 而非 `DGpuBoard`：`DGpuBoard` 的 `soc_` 为**私有**且无公开
//    accessor ⇒ 其内部域**无法从外部断言**；而 `DGpuSoc` 是**公开类**且直接构造 ⇒
//    `getInternalFactory().assembly_context()` 可读 ⇒ 断言「多卡并存 ⇒ 域互不污染」
//    无需改 `dgpu_board_shell.hh` 的公开面（⛔ 那是公开 API 变更，超出夹具补齐范围）。
// 旧实现必红：进程级单表 ⇒ 两卡的同名实例互相覆盖（后写者胜）。
// ─────────────────────────────────────────────────────────────────────────────
TEST_CASE("V24-8b: 多卡并存（两个 DGpuSoc）⇒ 各自独立域、互不可见",
          "[module][group][assembly-scope][dgpu]") {
    ensure_types_registered();
    REGISTER_ALL;  // 注册 `DGpuSoc`（`include/modules_cluster.hh` 的 REGISTER_MODULE(DGpuSoc)）

    EventQueue eq;

    cpptlm::tlm::DGpuSoc card1("card1", &eq);
    cpptlm::tlm::DGpuSoc card2("card2", &eq);

    // 装配前各自无域。
    REQUIRE(card1.getInternalFactory().assembly_context() == nullptr);
    REQUIRE(card2.getInternalFactory().assembly_context() == nullptr);

    json card_cfg = {{"modules", json::array({{{"name", "ep"}, {"type", "MockSim"}}})},
                     {"connections", json::array()}};
    card1.simulate_instantiate(card_cfg);
    card2.simulate_instantiate(card_cfg);
    REQUIRE(card1.instantiate_succeeded());
    REQUIRE(card2.instantiate_succeeded());

    // 两卡各自自建域 ⇒ **不同**域 id（多卡并存 ⇒ 域隔离）。
    const auto& ctx1 = card1.getInternalFactory().assembly_context();
    const auto& ctx2 = card2.getInternalFactory().assembly_context();
    REQUIRE(ctx1 != nullptr);
    REQUIRE(ctx2 != nullptr);
    REQUIRE(ctx1 != ctx2);

    // 各自域内只看得见自己的实例（同名 `ep` 不跨卡）。
    REQUIRE(ctx1->registeredInstanceNames() == std::vector<std::string>({"ep"}));
    REQUIRE(ctx2->registeredInstanceNames() == std::vector<std::string>({"ep"}));
    // 域层无跨卡冲突（不同域不互报）。
    REQUIRE(ctx1->conflicts().empty());
    REQUIRE(ctx2->conflicts().empty());
}

// ─────────────────────────────────────────────────────────────────────────────
// V24-8d（V24-8 ⑤ 的 `DGpuBoard` 直测 · 零公开 API 变更）：不暴露私有 `soc_`，
// 走既有公开面 `DGpuBoard::pcie_ep()` + `SimModule::getInternalFactory().assembly_context()`。
// 两个 `DGpuBoard` 仅 `load_soc_config`（不起 `init()` / 线程）⇒ 各自 `DGpuSoc`
// 的 internal_factory 未注入 ⇒ 各自自建根域 ⇒ 两板 ctx 非空且互异；同板子模块
// （`pcie_ep` + `helper`）登记在同一个 ctx 中（域内可见）。
// ⚠️ 这是 V24-8⑤ 的小范围直测；板级 EQ 生命周期 / destroy→reload / 乱序销毁 /
//    ABI 多卡入口仍属未覆盖边界（见 `.rddf/reviews/tlm-unit-coverage-actions-2026-12-16.md`）。
// ─────────────────────────────────────────────────────────────────────────────
TEST_CASE("V24-8d: DGpuBoard 零 API 直测 —— 两板独立自建域，板内实例共享同一域",
          "[module][group][assembly-scope][dgpu]") {
    ensure_types_registered();
    REGISTER_ALL;  // 注册 `DGpuSoc` / `PcieEndpointIP` 等生产类型
    auto board_cfg = [] {
        return json::parse(R"({
            "name": "v24_card",
            "params": {"device_id": "0x1234", "quantum_cycles": 1000},
            "modules": [{
                "name": "soc", "type": "DGpuSoc",
                "modules": [
                    {"name": "pcie_ep", "type": "PcieEndpointIP",
                     "params": {
                         "config_size": 4096,
                         "bar_sizes": [65536, 268435456],
                         "bar0_registers": [
                             {"offset": 0, "name": "GPU_REG_GPFIFO_PUT", "access": "rw"},
                             {"offset": 20, "name": "GPU_REG_DOORBELL", "access": "wo",
                              "side_effect": "doorbell"}
                         ]
                     }},
                    {"name": "helper", "type": "MockSim"}
                ],
                "connections": []
            }],
            "connections": []
        })");
    };

    tlm::gpu::DGpuBoard card1("v24_card1");
    tlm::gpu::DGpuBoard card2("v24_card2");
    REQUIRE(card1.load_soc_config(board_cfg()));
    REQUIRE(card2.load_soc_config(board_cfg()));

    auto* ep1 = card1.pcie_ep();
    auto* ep2 = card2.pcie_ep();
    REQUIRE(ep1 != nullptr);
    REQUIRE(ep2 != nullptr);
    const auto& ctx1 = ep1->getInternalFactory().assembly_context();
    const auto& ctx2 = ep2->getInternalFactory().assembly_context();
    REQUIRE(ctx1 != nullptr);
    REQUIRE(ctx2 != nullptr);
    REQUIRE(ctx1 != ctx2);

    const auto names1 = to_set(ctx1->registeredInstanceNames());
    const auto names2 = to_set(ctx2->registeredInstanceNames());
    // 同板两实例共享同一域（域内可见）；不同板不串域（ctx1 != ctx2 已断言）。
    REQUIRE(names1.count("pcie_ep") == 1);
    REQUIRE(names1.count("helper") == 1);
    REQUIRE(names1.count("soc") == 0);
    REQUIRE(names2.count("pcie_ep") == 1);
    REQUIRE(names2.count("helper") == 1);
    REQUIRE(ctx1->conflicts().empty());
    REQUIRE(ctx2->conflicts().empty());
}

// ─────────────────────────────────────────────────────────────────────────────
// V24-3e（V24-3 ① 的**失败点步骤** · 判据要求 `Step 4.5 / 7a / 9 之一`）：
// 装配 1 的失败点落在 **Step 4.5**（顶层 `shell` 的内联子模块装配失败 ⇒
// `simulate_instantiate` 返回后 `instantiate_succeeded()==false` ⇒
// `src/core/module_factory.cc` Step 4.5 的 `return false`，**非** Step 2 的
// `set_config` 抛出）⇒ 随后在同一工厂启动**装配 2**，断言无幻影名 / 无重复名
// （wildcard 命中数 = 预期值）。
// 旧实现必红：全局单表 ⇒ 装配 1 已登记的 `shell` 残留在表里，装配 2 后读到两个 `shell`
// （重复名）且 wildcard 命中 3。
// ⚠️ 失败点必须是 Step 4.5：`ThrowOnConfig` 放在**内联子模块**位而非顶层
//    （顶层会退化成 Step 2 早退 ⇒ 既有 V24-3 夹具已覆盖，⛔ 不能替代本条）。
// ─────────────────────────────────────────────────────────────────────────────
TEST_CASE("V24-3e: 失败点 = Step 4.5（嵌套装配失败）⇒ 装配 2 无幻影名/无重复名",
          "[module][group][assembly-scope]") {
    ensure_types_registered();
    EventQueue eq;

    ModuleFactory f(&eq);

    // 装配 1：顶层 `shell` 装配成功并已登记，但**内联子模块** `bad` 失败 ⇒
    // 失败点在 Step 4.5（嵌套装配向上传播），此时 `shell` 已被登记过。
    json failing = {{"modules",
                     json::array({
                         {{"name", "shell"},
                          {"type", "ScopeProbe"},
                          {"params", json::object()},
                          {"modules", json::array({{{"name", "bad"},
                                                    {"type", "ThrowOnConfig"},
                                                    {"params", {{"boom", true}}}}})}},
                     })},
                    {"connections", json::array()}};
    REQUIRE_FALSE(f.instantiateAll(failing));
    REQUIRE(f.registeredInstanceNames().empty());  // 整代按 (owner, gen) 撤销

    // 装配 2（同一工厂）：只能看到本次的名字，且 wildcard 命中数恰为预期。
    json second = {{"modules",
                    json::array({
                        {{"name", "shell"},
                         {"type", "ScopeProbe"},
                         {"params", json::object()},
                         {"modules", json::array({{{"name", "inner"}, {"type", "MockSim"}}})}},
                    })},
                   {"groups", json{{"all", json::array({"*"})}}},
                   {"connections", json::array()}};
    REQUIRE(f.instantiateAll(second));

    const auto names = to_set(f.registeredInstanceNames());
    REQUIRE(names.count("shell") == 1);
    REQUIRE(names.count("inner") == 1);
    REQUIRE(names.count("bad") == 0);            // 失败代残留 ⇒ 必红
    REQUIRE(f.resolveGroup("group:all").size() == 2);  // 幻影名 ⇒ 命中 3 ⇒ 必红
}

// ─────────────────────────────────────────────────────────────────────────────
// V24-3f（V24-3 ② 的复合壳形态之二 · `TpcCluster`）：判据要求「同一 `internal_factory`
// 二次 `instantiateAll`」的三种生产形态 —— `ComputeCluster` 由 `V24-3d` 覆盖，
// 本条补 `TpcCluster`，`V24-3g` 补 `CepMeshInterconnect`。
// `TpcCluster::simulate_instantiate` == 基类装配内联子树（装 `inline_child`）
// + 尾部 `internal_factory->instantiateAll(compute_grp_cfg)`（装 `compute_grp` →
// 其蓝图 `cu0` → `scalar_cache` / `l1_cache`）⇒ 同一 factory 的**第二代**入口必须
// 先整批摘除本 owner 的旧代登记（D2 清理点 1）。
// 旧实现必红：`inline_child`（第一代登记）残留 ⇒ 名字集合多一项、wildcard 命中 6。
// ⚠️ 依赖仓根相对路径 `configs/templates/compute_unit_v1.json` ⇒ **须从仓库根运行**。
// ─────────────────────────────────────────────────────────────────────────────
TEST_CASE("V24-3f: 复合壳形态 TpcCluster（同一 internal_factory 二次 instantiateAll）"
          "⇒ 无幻影名/无重复名",
          "[module][group][assembly-scope]") {
    REGISTER_ALL;  // `TpcCluster` / `ComputeCluster` / `CacheTLM`
    EventQueue eq;

    ModuleFactory top(&eq);
    json cfg = {{"modules",
                 json::array({
                     {{"name", "tpc"},
                      {"type", "TpcCluster"},
                      {"params",
                       {{"cu_template", "configs/templates/compute_unit_v1.json"},
                        {"cu_per_tpc", 1}}},
                      {"modules", json::array({{{"name", "inline_child"}, {"type", "MockSim"}}})}},
                 })},
                {"groups", json{{"all", json::array({"*"})}}},
                {"connections", json::array()}};

    REQUIRE(top.instantiateAll(cfg));

    const auto names = to_set(top.registeredInstanceNames());
    REQUIRE(names.count("tpc") == 1);            // 顶层容器
    REQUIRE(names.count("compute_grp") == 1);    // 第 ② 次的内部件
    REQUIRE(names.count("cu0") == 1);            // compute_grp 的蓝图
    REQUIRE(names.count("scalar_cache") == 1);
    REQUIRE(names.count("l1_cache") == 1);
    REQUIRE(names.count("inline_child") == 0);   // 第一代残留 ⇒ 必红

    // wildcard 命中数 = 恰好 5（第一代未清理 ⇒ 6 ⇒ 必红）。
    REQUIRE(top.resolveGroup("group:all").size() == 5);
}

// ─────────────────────────────────────────────────────────────────────────────
// V24-3g（V24-3 ② 的复合壳形态之三 · `CepMeshInterconnect`）：同 `V24-3f` 的
// 双代形态 —— 基类装内联 `inline_child`，尾部 `internal_factory->instantiateAll(blueprint)`
// 装互联蓝图（`configs/interconnect/cep_mesh_2x2.json` 的四个 `RouterTLM`）。
// 旧实现必红：`inline_child` 残留 ⇒ 多一项名 + wildcard 命中 6。
// ⚠️ 依赖仓根相对路径 `configs/interconnect/cep_mesh_2x2.json` ⇒ **须从仓库根运行**。
// ─────────────────────────────────────────────────────────────────────────────
TEST_CASE("V24-3g: 复合壳形态 CepMeshInterconnect（同一 internal_factory 二次 instantiateAll）"
          "⇒ 无幻影名/无重复名",
          "[module][group][assembly-scope]") {
    REGISTER_ALL;  // `CepMeshInterconnect` / `RouterTLM`
    EventQueue eq;

    ModuleFactory top(&eq);
    json cfg = {{"modules",
                 json::array({
                     {{"name", "fabric"},
                      {"type", "CepMeshInterconnect"},
                      {"params", {{"template", "configs/interconnect/cep_mesh_2x2.json"}}},
                      {"modules", json::array({{{"name", "inline_child"}, {"type", "MockSim"}}})}},
                 })},
                {"groups", json{{"all", json::array({"*"})}}},
                {"connections", json::array()}};

    REQUIRE(top.instantiateAll(cfg));

    const auto names = to_set(top.registeredInstanceNames());
    REQUIRE(names.count("fabric") == 1);
    REQUIRE(names.count("r00") == 1);
    REQUIRE(names.count("r01") == 1);
    REQUIRE(names.count("r10") == 1);
    REQUIRE(names.count("r11") == 1);
    REQUIRE(names.count("inline_child") == 0);   // 第一代残留 ⇒ 必红

    REQUIRE(top.resolveGroup("group:all").size() == 5);
}

// ─────────────────────────────────────────────────────────────────────────────
// V24-8c（V24-8 ⑤ 的 **`set_config` 早触发**入口 · 用**真实类 `PcieEndpointIP`**
// 替代 `ScopeProbe` 代理）：`PcieEndpointIP::set_config` 末尾归一到
// `simulate_instantiate` ⇒ `ensure_composite_instantiated` 在 **`set_config` 期间**
// 就对本层 `internal_factory` 调 `instantiateAll`（`link_layer.enabled=true` 触发）。
// 因此「创建后立即注入」必须**早于** `set_config`：否则内层工厂会**自建独立域**
// （D1 的兜底分支）⇒ 与顶层域不同 ⇒ 断言必红。这正是本入口需要早注入时序的原因。
// 判据对该条只要求**正向实跑**（`ADR-X.24` 分级表：`V24-8` = 正向实跑 + ◐）。
// ─────────────────────────────────────────────────────────────────────────────
TEST_CASE("V24-8c: PcieEndpointIP 经 ModuleFactory 装配 ⇒ set_config 内触发的 composite "
          "装配共用同一域",
          "[module][group][assembly-scope][pcie]") {
    REGISTER_ALL;  // `PcieEndpointIP`（modules_cluster.hh）+ composite 类型
    EventQueue eq;

    ModuleFactory top(&eq);
    json cfg = {{"modules",
                 json::array({
                     {{"name", "ep"},
                      {"type", "PcieEndpointIP"},
                      {"params", {{"link_layer", {{"enabled", true}}}}}},
                 })},
                {"connections", json::array()}};
    REQUIRE(top.instantiateAll(cfg));

    auto* ep = top.getInstance<tlm::pcie::PcieEndpointIP>("ep");
    REQUIRE(ep != nullptr);
    // `set_config` 期间 composite 已被装配（不是零实例）。
    REQUIRE_FALSE(ep->getInternalFactory().getAllInstances().empty());
    // 漏注入 ⇒ 内层工厂自建独立域 ⇒ 与此不等 ⇒ 必红（V24-8 的「漏注入即域分裂」）。
    REQUIRE(ep->getInternalFactory().assembly_context() == top.assembly_context());
}

// ─────────────────────────────────────────────────────────────────────────────
// V24-11 ①（`ADR-X.24` 2026-12-14「S1 收口」SU · 子方案 (B)）：gen1 成功 +
// gen2 **Step 9 钩子失败**（末段失败）⇒ 失败重装配对旧代登记视图是**原子 no-op**。
// 旧实现/未恢复实现必红：`eraseOwner` 在入口已把 gen1 的登记与组定义清掉 ⇒ 失败后读到空集。
// ─────────────────────────────────────────────────────────────────────────────
TEST_CASE("V24-11-1: gen1 成功 + gen2 Step 9 钩子失败 ⇒ 登记与组解析回到 gen1",
          "[module][group][assembly-scope]") {
    ensure_types_registered();
    EventQueue eq;

    ModuleFactory f(&eq);
    json g1 = {{"modules", json::array({{{"name", "a"}, {"type", "MockSim"}}})},
               {"groups", json{{"all", json::array({"*"})}}},
               {"connections", json::array()}};
    REQUIRE(f.instantiateAll(g1));
    const auto names1 = f.registeredInstanceNames();
    const auto grp1 = f.resolveGroup("group:all");
    REQUIRE(names1 == std::vector<std::string>({"a"}));

    HookProbeUnit::throw_on_hook = true;
    json g2 = {{"modules", json::array({{{"name", "h"}, {"type", "HookProbeUnit"}}})},
               {"groups", json{{"all", json::array({"*"})}}},
               {"connections", json::array()}};
    REQUIRE_FALSE(f.instantiateAll(g2));
    HookProbeUnit::throw_on_hook = false;

    // ① 旧对象仍可取（本工厂直接子实例）。
    REQUIRE(f.getAllInstances().count("a") == 1);
    // ② 旧实例名仍登记；③ 旧组解析仍可用。
    REQUIRE(f.registeredInstanceNames() == names1);
    REQUIRE(f.resolveGroup("group:all") == grp1);
}

// ─────────────────────────────────────────────────────────────────────────────
// V24-11 ①（第二形态）：失败点 = **Step 4.5**（嵌套装配失败）⇒ 同样恢复 gen1。
// ⚠️ 与 V24-11-1 的差别只在失败点，证明恢复不依赖单一失败阶段。
// ─────────────────────────────────────────────────────────────────────────────
TEST_CASE("V24-11-1b: gen1 成功 + gen2 Step 4.5 失败（嵌套）⇒ 恢复 gen1",
          "[module][group][assembly-scope]") {
    ensure_types_registered();
    EventQueue eq;

    ModuleFactory f(&eq);
    json g1 = {{"modules", json::array({{{"name", "a"}, {"type", "MockSim"}}})},
               {"groups", json{{"all", json::array({"*"})}}},
               {"connections", json::array()}};
    REQUIRE(f.instantiateAll(g1));
    const auto names1 = f.registeredInstanceNames();

    json g2 = {{"modules",
                json::array({
                    {{"name", "shell"},
                     {"type", "ScopeProbe"},
                     {"params", json::object()},
                     {"modules", json::array({{{"name", "bad"},
                                               {"type", "ThrowOnConfig"},
                                               {"params", {{"boom", true}}}}})}},
                })},
               {"groups", json{{"all", json::array({"*"})}}},
               {"connections", json::array()}};
    REQUIRE_FALSE(f.instantiateAll(g2));

    REQUIRE(f.getAllInstances().count("a") == 1);
    REQUIRE(f.registeredInstanceNames() == names1);
}

// ─────────────────────────────────────────────────────────────────────────────
// V24-11 ②（本机制的价值所在）：gen1 定义 `g`=["a"]，gen2 把 `g` 改成 ["b"] 后失败
// ⇒ `groupMembers("g")` 必须回到 **gen1 的成员**（组表按名覆盖，没有恢复就永久丢失）。
// ─────────────────────────────────────────────────────────────────────────────
TEST_CASE("V24-11-2: gen2 覆盖同名组后失败 ⇒ groupMembers 回到 gen1 的成员",
          "[module][group][assembly-scope]") {
    ensure_types_registered();
    EventQueue eq;

    ModuleFactory f(&eq);
    json g1 = {{"modules", json::array({{{"name", "a"}, {"type", "MockSim"}}})},
               {"groups", json{{"g", json::array({"a"})}}},
               {"connections", json::array()}};
    REQUIRE(f.instantiateAll(g1));
    REQUIRE(f.groupMembers("g") == std::vector<std::string>({"a"}));

    HookProbeUnit::throw_on_hook = true;
    json g2 = {{"modules",
                json::array({
                    {{"name", "b"}, {"type", "MockSim"}},
                    {{"name", "h"}, {"type", "HookProbeUnit"}},
                })},
               {"groups", json{{"g", json::array({"b"})}}},
               {"connections", json::array()}};
    REQUIRE_FALSE(f.instantiateAll(g2));
    HookProbeUnit::throw_on_hook = false;

    REQUIRE(f.groupMembers("g") == std::vector<std::string>({"a"}));
}

// ─────────────────────────────────────────────────────────────────────────────
// V24-11 ③：gen1 **无** `g`，gen2 定义 `g` 后失败 ⇒ `g` **不存在**
// （证明清理点 2 未被 restore 破坏 —— 恢复只回上一代，不复活失败代自己的组）。
// ─────────────────────────────────────────────────────────────────────────────
TEST_CASE("V24-11-3: gen2 新定义的组在失败后不得复活", "[module][group][assembly-scope]") {
    ensure_types_registered();
    EventQueue eq;

    ModuleFactory f(&eq);
    json g1 = {{"modules", json::array({{{"name", "a"}, {"type", "MockSim"}}})},
               {"connections", json::array()}};
    REQUIRE(f.instantiateAll(g1));
    REQUIRE(f.groupNames().empty());

    HookProbeUnit::throw_on_hook = true;
    json g2 = {{"modules",
                json::array({
                    {{"name", "b"}, {"type", "MockSim"}},
                    {{"name", "h"}, {"type", "HookProbeUnit"}},
                })},
               {"groups", json{{"g", json::array({"b"})}}},
               {"connections", json::array()}};
    REQUIRE_FALSE(f.instantiateAll(g2));
    HookProbeUnit::throw_on_hook = false;

    REQUIRE(f.groupMembers("g").empty());
    for (const auto& n : f.groupNames()) REQUIRE(n != "g");
}

// ─────────────────────────────────────────────────────────────────────────────
// V24-11 ④：失败后旧实例仍可被 `group:` 解析到 ⇒ 随后**重试装配**成功。
// （MockSim 无端口 ⇒ 以 `resolveGroup` 的解析结果代表 `group:` 连接面的可见性。）
// ─────────────────────────────────────────────────────────────────────────────
TEST_CASE("V24-11-4: 失败后旧实例仍可被 group: 解析到，且重试装配可成功",
          "[module][group][assembly-scope]") {
    ensure_types_registered();
    EventQueue eq;

    ModuleFactory f(&eq);
    json g1 = {{"modules", json::array({{{"name", "a"}, {"type", "MockSim"}}})},
               {"groups", json{{"all", json::array({"*"})}}},
               {"connections", json::array()}};
    REQUIRE(f.instantiateAll(g1));

    HookProbeUnit::throw_on_hook = true;
    json g2 = {{"modules", json::array({{{"name", "h"}, {"type", "HookProbeUnit"}}})},
               {"groups", json{{"all", json::array({"*"})}}},
               {"connections", json::array()}};
    REQUIRE_FALSE(f.instantiateAll(g2));
    HookProbeUnit::throw_on_hook = false;

    REQUIRE(f.resolveGroup("group:all") == std::vector<std::string>({"a"}));

    // 重试（gen3）成功 ⇒ 域内只剩本次装配的名字。
    REQUIRE(f.instantiateAll(make_cfg({"c"})));
    REQUIRE(f.registeredInstanceNames() == std::vector<std::string>({"c"}));
}

// ─────────────────────────────────────────────────────────────────────────────
// V24-11 ⑤：嵌套形态下失败 ⇒ 子 owner 的登记不被重复、不被误清
// （父 restore 只覆盖本 owner ⇒ 旧批子树登记「本来就还在」，不得恢复二遍）。
// ─────────────────────────────────────────────────────────────────────────────
TEST_CASE("V24-11-5: 嵌套失败后子 owner 登记不重复、不丢失", "[module][group][assembly-scope]") {
    ensure_types_registered();
    EventQueue eq;

    ModuleFactory f(&eq);
    json g1 = {{"modules",
                json::array({
                    {{"name", "shell"},
                     {"type", "ScopeProbe"},
                     {"params", json::object()},
                     {"modules", json::array({{{"name", "inner"}, {"type", "MockSim"}}})}},
                })},
               {"groups", json{{"all", json::array({"*"})}}},
               {"connections", json::array()}};
    REQUIRE(f.instantiateAll(g1));
    const auto names1 = to_set(f.registeredInstanceNames());
    REQUIRE(names1.count("shell") == 1);
    REQUIRE(names1.count("inner") == 1);

    HookProbeUnit::throw_on_hook = true;
    json g2 = {{"modules", json::array({{{"name", "h"}, {"type", "HookProbeUnit"}}})},
               {"connections", json::array()}};
    REQUIRE_FALSE(f.instantiateAll(g2));
    HookProbeUnit::throw_on_hook = false;

    const auto names = f.registeredInstanceNames();   // 不得有重复项（去重后长度 == 原长）
    REQUIRE(to_set(names).size() == names.size());
    const auto names2 = to_set(names);
    REQUIRE(names2.count("shell") == 1);
    REQUIRE(names2.count("inner") == 1);
    REQUIRE(names2.count("h") == 0);                  // 失败代不得残留
}

// ─────────────────────────────────────────────────────────────────────────────
// V24-11 ⑧（钉住「不改清理点 1 时机」这一承重不变量）：gen1 有 `old_only`；
// gen2 **装配期**（Step 9 钩子内）解析 `group:all`（成员 `*`）**不得**命中 `old_only`
// ⇒ 入口摘除语义保留（若实现改推「推迟到 commit 点」，本条必红）。
// ─────────────────────────────────────────────────────────────────────────────
TEST_CASE("V24-11-8: 装配期可见性 —— gen2 的 group:* 不得命中 gen1 的实例",
          "[module][group][assembly-scope]") {
    ensure_types_registered();
    EventQueue eq;

    ModuleFactory f(&eq);
    json g1 = {{"modules", json::array({{{"name", "old_only"}, {"type", "MockSim"}}})},
               {"groups", json{{"all", json::array({"*"})}}},
               {"connections", json::array()}};
    REQUIRE(f.instantiateAll(g1));

    HookProbeUnit::throw_on_hook = false;
    HookProbeUnit::seen_group_all.clear();
    json g2 = {{"modules", json::array({{{"name", "fresh"}, {"type", "HookProbeUnit"}}})},
               {"groups", json{{"all", json::array({"*"})}}},
               {"connections", json::array()}};
    REQUIRE(f.instantiateAll(g2));

    const auto seen = to_set(HookProbeUnit::seen_group_all);
    REQUIRE(seen.count("fresh") == 1);
    REQUIRE(seen.count("old_only") == 0);   // 装配期可见旧代 ⇒ 必红
}
