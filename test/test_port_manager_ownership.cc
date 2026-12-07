// test/test_port_manager_ownership.cc
// cpptlm-port-manager-ownership-lifetime 的可机判判据（AC-2/3/7/8/11/12/13/14/16）
//
// 关联 change: cpptlm-port-manager-ownership-lifetime
// 关联决策:   docs/adr/ADR-X.23-tlm-unit-port-ownership-lifecycle.md
//
// 作者: CppTLM Team
// 日期: 2026-12-07
#include <catch2/catch_all.hpp>

#include "core/event_queue.hh"
#include "core/port_manager.hh"
#include "core/simple_port.hh"
#include "core/sim_object.hh"

#include <filesystem>
#include <fstream>
#include <iterator>
#include <memory>
#include <string>
#include <type_traits>
#include <vector>

namespace {

class PmOwnerA : public SimObject {
public:
    PmOwnerA(const std::string& n, EventQueue* eq) : SimObject(n, eq) {}
    void tick() override {}
};

class PmOwnerB : public SimObject {
public:
    PmOwnerB(const std::string& n, EventQueue* eq) : SimObject(n, eq) {}
    void tick() override {}
};

}  // namespace

TEST_CASE("PM-AC2: 视图与属主逐位地址相等", "[port_manager][ownership]") {
    EventQueue eq;
    PmOwnerA owner("pm_owner_a", &eq);
    PortManager pm;

    pm.addUpstreamPort(&owner, {4});
    pm.addUpstreamPort(&owner, {4});
    pm.addDownstreamPort(&owner, {4});

    const auto& view_up = pm.getUpstreamPorts();
    REQUIRE(view_up.size() == 2);
    for (size_t i = 0; i < view_up.size(); ++i) {
        REQUIRE(pm.getUpstreamPort(i) == view_up[i]);
    }
    REQUIRE(pm.getDownstreamPorts().size() == 1);
    REQUIRE(pm.getDownstreamPort(0) == pm.getDownstreamPorts()[0]);
}

TEST_CASE("PM-AC12: 跨 Owner 模板实参共存", "[port_manager][ownership]") {
    EventQueue eq;
    PmOwnerA a("pm_owner_a", &eq);
    PmOwnerB b("pm_owner_b", &eq);
    PortManager pm;

    pm.addUpstreamPort(&a, {4});
    pm.addUpstreamPort(&b, {4});
    REQUIRE(pm.getUpstreamPorts().size() == 2);
    REQUIRE(pm.getUpstreamPort(0) != pm.getUpstreamPort(1));
}

TEST_CASE("PM-AC11: 局部 fixture 出作用域 0 泄漏", "[port_manager][ownership][leak]") {
    EventQueue eq;
    PmOwnerA owner("pm_owner_a", &eq);
    {
        PortManager pm;
        pm.addUpstreamPort(&owner, {4});
        pm.addDownstreamPort(&owner, {4});
        REQUIRE(pm.getUpstreamPorts().size() == 1);
        REQUIRE(pm.getDownstreamPorts().size() == 1);
    }  // pm 析构 ⇒ 属主 unique_ptr 释放两个端口
    // ASan 构建下作为泄漏主判据；非 ASan 构建下仅验证生命周期可结束
    SUCCEED("lifetime closed");
}

TEST_CASE("PM-AC3: mirror 端口外部拥有，析构后仍可解引用", "[port_manager][ownership][mirror]") {
    EventQueue eq;
    PmOwnerA owner("pm_owner_a", &eq);
    auto external = std::make_unique<UpstreamPort<PmOwnerA>>(
        &owner, 0, std::vector<size_t>{4});
    auto* raw = external.get();
    {
        PortManager pm;
        pm.mirrorExistingUpstreamPort("ext", raw);
        REQUIRE(pm.getUpstreamPort("ext") == raw);
        REQUIRE(pm.getUpstreamPorts().empty());  // mirror 不入 vector
    }
    // 外部属主存活 ⇒ ASan 下解引用不报 UAF
    REQUIRE(raw->getOwner() == &owner);
    REQUIRE(external->owner == &owner);
}

TEST_CASE("PM-AC14: 同标签两次注册两个对象都存活", "[port_manager][ownership][label]") {
    EventQueue eq;
    PmOwnerA owner("pm_owner_a", &eq);
    PortManager pm;

    auto* p1 = pm.addUpstreamPort(&owner, {4}, {}, "p");
    auto* p2 = pm.addUpstreamPort(&owner, {4}, {}, "p");

    REQUIRE(p1 != p2);
    REQUIRE(pm.getUpstreamPorts().size() == 2);   // ⛔ 不缩短 vector
    REQUIRE(pm.getUpstreamPort("p") == p2);       // map 保留最后注册者
    REQUIRE(pm.getUpstreamPort(0) == p1);         // id 索引不漂移
}

TEST_CASE("PM-AC7: PortManager 不可拷贝不可移动", "[port_manager][ownership][compile]") {
    STATIC_REQUIRE(!std::is_copy_constructible_v<PortManager>);
    STATIC_REQUIRE(!std::is_move_constructible_v<PortManager>);
    STATIC_REQUIRE(!std::is_copy_assignable_v<PortManager>);
    STATIC_REQUIRE(!std::is_move_assignable_v<PortManager>);
}

TEST_CASE("PM-AC8: 不变量段存在于头文件", "[port_manager][ownership][doc]") {
    // ctest 在 build/ 下运行 ⇒ 不能用相对路径；由 __FILE__（test/xxx.cc）反推仓库根
    namespace fs = std::filesystem;
    const fs::path here(__FILE__);
    const fs::path repo_root = here.parent_path().parent_path();
    const fs::path header = repo_root / "include" / "core" / "port_manager.hh";

    std::ifstream f(header);
    INFO("header path: " << header.string());
    REQUIRE(f.good());
    std::string text((std::istreambuf_iterator<char>(f)),
                     std::istreambuf_iterator<char>());
    REQUIRE(text.find("所有权不变量") != std::string::npos);
    REQUIRE(text.find("属主唯一") != std::string::npos);
    REQUIRE(text.find("同长同序") != std::string::npos);
    REQUIRE(text.find("与两个视图") != std::string::npos);
    REQUIRE(text.find("不参与所有权") != std::string::npos);
}

TEST_CASE("PM-AC13: 跨模块 pair teardown 无 UAF", "[port_manager][ownership][teardown]") {
    EventQueue eq;
    PmOwnerA a("pm_owner_a", &eq);
    PmOwnerB b("pm_owner_b", &eq);

    auto up = std::make_unique<PortManager>();
    auto down = std::make_unique<PortManager>();
    auto* slave = up->addUpstreamPort(&a, {4});
    auto* master = down->addDownstreamPort(&b, {4});
    REQUIRE(slave != nullptr);
    REQUIRE(master != nullptr);

    auto pair = std::make_unique<PortPair>(master, slave);
    down.reset();   // 属主先死 ⇒ pair 的对端指针悬垂窗口
    pair.reset();   // pair 先于对端解引用即释放 ⇒ 不 UAF
    up.reset();
    // ASan 构建下判 UAF=0
    SUCCEED("teardown order respected");
}

TEST_CASE("PM-AC16: 同端口被两个 pair 绑定不 double-free", "[port_manager][ownership][f19]") {
    EventQueue eq;
    PmOwnerA a("pm_owner_a", &eq);

    auto pm = std::make_unique<PortManager>();
    auto* slave = pm->addUpstreamPort(&a, {4});
    auto* m1 = pm->addDownstreamPort(&a, {4});
    auto* m2 = pm->addDownstreamPort(&a, {4});
    REQUIRE(slave != nullptr);
    REQUIRE(m1 != nullptr);
    REQUIRE(m2 != nullptr);

    auto p1 = std::make_unique<PortPair>(m1, slave);  // F-19：同端口两 pair
    auto p2 = std::make_unique<PortPair>(m2, slave);
    p1.reset();
    p2.reset();
    pm.reset();
    // 属主只释放一次 ⇒ 不 double-free
    SUCCEED("single ownership release");
}
