// test/test_module_group.cc
#include "catch_amalgamated.hpp"
#include "utils/module_group.hh"
#include "core/sim_object.hh"

TEST_CASE("ModuleGroupTest DefineAndResolve", "[module][group]") {
    std::vector<std::string> members = {"cpu0", "cpu1", "cpu2"};
    ModuleGroup::define("cpus", members);

    auto resolved = ModuleGroup::getMembers("cpus");
    REQUIRE(resolved.size() == 3);
    REQUIRE(resolved[0] == "cpu0");

    auto empty = ModuleGroup::getMembers("not_exist");
    REQUIRE(empty.empty());
}

TEST_CASE("ModuleGroupTest GroupReferenceParsing", "[module][group]") {
    REQUIRE(ModuleGroup::isGroupReference("group:cpus"));
    REQUIRE_FALSE(ModuleGroup::isGroupReference("cpus"));

    REQUIRE(ModuleGroup::extractGroupName("group:cpus") == "cpus");
    REQUIRE(ModuleGroup::extractGroupName("group:") == "");
}

// ─────────────────────────────────────────────────────────────────────────────
// D3 判别用例（per `ADR-X.24` D3 · change `cpptlm-module-group-unregister-delete-removal`）
// 判据：`ModuleGroup::unregisterInstance` **不再 `delete`** 对象 —— 所有权唯一属
//       `ModuleFactory` 的 `unique_ptr`（`ModuleGroup` 从不拥有 `SimObject`）。
//       ⛔ 旧实现（`delete it->second`）在此用例**必红**：析构计数会变成 1。
// ─────────────────────────────────────────────────────────────────────────────
namespace {

struct ModuleGroupProbeObject : SimObject {
    static inline int destroyed = 0;
    explicit ModuleGroupProbeObject(const std::string& n) : SimObject(n, nullptr) {}
    void tick() override {}
    ~ModuleGroupProbeObject() override { ++destroyed; }
    const std::string& obj_name() const { return name; } // `name` 在 SimObject 中为 protected
};

} // namespace

TEST_CASE("ModuleGroupTest UnregisterDoesNotDelete", "[module][group][ownership]") {
    // ⚠️ 本用例**故意调用**已弃用函数（它就是判据对象）⇒ 局部抑制弃用告警
    //    （仅本文件；⛔ 不影响其它 TU 的告警可见性）。
#if defined(__GNUC__) || defined(__clang__)
#pragma GCC diagnostic push
#pragma GCC diagnostic ignored "-Wdeprecated-declarations"
#endif
    ModuleGroupProbeObject::destroyed = 0;
    auto* probe = new ModuleGroupProbeObject("probe_d3");

    ModuleGroup::registerInstance("probe_d3", probe);
    REQUIRE(ModuleGroup::isInstanceRegistered("probe_d3"));

    ModuleGroup::unregisterInstance("probe_d3");

    // ① 摘表仍生效（行为未变）
    REQUIRE_FALSE(ModuleGroup::isInstanceRegistered("probe_d3"));
    // ② ⛔ 核心判据：对象**未被析构** —— 旧实现此处 `destroyed == 1` ⇒ 必红
    REQUIRE(ModuleGroupProbeObject::destroyed == 0);
    // ③ 对象仍可用（未被 delete ⇒ 非悬垂）
    probe->tick();
    REQUIRE(probe->obj_name() == "probe_d3");

    delete probe; // 本用例自行释放（所有权归调用方）
#if defined(__GNUC__) || defined(__clang__)
#pragma GCC diagnostic pop
#endif
}
