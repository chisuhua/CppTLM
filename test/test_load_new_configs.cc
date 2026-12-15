// test/test_load_new_configs.cc
// 端到端测试：加载 configs/ 下 7 个新增配置文件并验证可实例化
// 覆盖新模块类型/新特性的真实文件测试（之前只用 inline JSON 测试）
// 标签：[e2e][config][new-configs]
#include <cstdio>
#include <filesystem>
#include <fstream>
#include <functional>
#include <iterator>
#include <unistd.h>
#include "chstream_register.hh"
#include "catch_amalgamated.hpp"
#include "core/event_queue.hh"
#include "core/module_factory.hh"
#include "core/topology_parser.hh"
#include <nlohmann/json.hpp>

using json = nlohmann::json;
using cpptlm::parse_hierarchy_tree;
using cpptlm::TopologyNode;

static json loadConfig(const std::string& path) {
    std::string full_path = std::string(CPPTLM_SOURCE_DIR) + "/" + path;
    std::ifstream f(full_path);
    REQUIRE(f.is_open());
    return json::parse(f);
}

// ────────────────────────────────────────────────────────────────────
// Module Type Coverage Tests
// ────────────────────────────────────────────────────────────────────

TEST_CASE("E2E: Load arbiter_tlm4_test.json — fills ArbiterTLM4 coverage",
          "[e2e][config][new-configs][arbiter]") {
    EventQueue eq;
    REGISTER_CHSTREAM;
    ModuleFactory factory(&eq);

    auto config = loadConfig("configs/arbiter_tlm4_test.json");
    REQUIRE(factory.instantiateAll(config));
    factory.startAllTicks();

    // Verify ArbiterTLM4 (4-port)
    REQUIRE(factory.getInstance("arb4") != nullptr);
    auto* arb4 = dynamic_cast<ArbiterTLM<4>*>(factory.getInstance("arb4"));
    REQUIRE(arb4 != nullptr);
    REQUIRE(arb4->get_module_type() == "ArbiterTLM4");
    REQUIRE(arb4->num_ports() == 4);

    REQUIRE(factory.getInstance("cpu0")->get_module_type() == "CPUTLM");
    REQUIRE(factory.getInstance("mem0")->get_module_type() == "MemoryTLM");

    uint64_t before = eq.getCurrentCycle();
    eq.run(50);
    REQUIRE(eq.getCurrentCycle() == before + 50);
}

TEST_CASE("E2E: Load link_tlm_chain.json — fills LinkTLM coverage",
          "[e2e][config][new-configs][link]") {
    EventQueue eq;
    REGISTER_CHSTREAM;
    ModuleFactory factory(&eq);

    auto config = loadConfig("configs/link_tlm_chain.json");
    REQUIRE(factory.instantiateAll(config));
    factory.startAllTicks();

    REQUIRE(factory.getInstance("link0") != nullptr);
    REQUIRE(factory.getInstance("link1") != nullptr);
    REQUIRE(factory.getInstance("link0")->get_module_type() == "LinkTLM");
    REQUIRE(factory.getInstance("link1")->get_module_type() == "LinkTLM");

    uint64_t before = eq.getCurrentCycle();
    eq.run(50);
    REQUIRE(eq.getCurrentCycle() == before + 50);
}

// ────────────────────────────────────────────────────────────────────
// Feature Coverage Tests
// ────────────────────────────────────────────────────────────────────

TEST_CASE("E2E: Load hierarchy_tree_3level.json — tests hierarchy tree parsing",
          "[e2e][config][new-configs][hierarchy]") {
    EventQueue eq;
    REGISTER_CHSTREAM;
    ModuleFactory factory(&eq);

    auto config = loadConfig("configs/hierarchy_tree_3level.json");
    REQUIRE(factory.instantiateAll(config));

    // Verify hierarchy field is present and parseable
    REQUIRE(config.contains("hierarchy"));
    auto hierarchy_node = parse_hierarchy_tree(config["hierarchy"]);
    REQUIRE(hierarchy_node != nullptr);
    REQUIRE(hierarchy_node->get_name() == "system");

    auto children = hierarchy_node->get_children();
    REQUIRE(children.size() == 3); // 3 top-level clusters

    // Verify first cluster has 2 sub-clusters
    REQUIRE(children[0]->get_children().size() == 2);

    factory.startAllTicks();

    uint64_t before = eq.getCurrentCycle();
    eq.run(50);
    REQUIRE(eq.getCurrentCycle() == before + 50);
}

TEST_CASE("E2E: include_chain_demo.json archived — $include array syntax unsupported",
          "[e2e][config][new-configs][archived]") {
    EventQueue eq;
    REGISTER_CHSTREAM;
    ModuleFactory factory(&eq);

    auto config = loadConfig("docs-archived/dead-configs-2026-q2/include_chain_demo.json");
    REQUIRE(config.contains("$include"));

    REQUIRE(factory.instantiateAll(config));
    factory.startAllTicks();

    REQUIRE(factory.getInstance("cpu0") != nullptr);
    REQUIRE(factory.getInstance("cpu1") != nullptr);
}

TEST_CASE("E2E: Load vc_priorities_mesh.json — tests vc_priorities feature",
          "[e2e][config][new-configs][vc]") {
    EventQueue eq;
    REGISTER_CHSTREAM;
    ModuleFactory factory(&eq);

    auto config = loadConfig("configs/vc_priorities_mesh.json");
    REQUIRE(factory.instantiateAll(config));
    factory.startAllTicks();

    // Verify 4 routers instantiated
    REQUIRE(factory.getInstance("router_0_0") != nullptr);
    REQUIRE(factory.getInstance("router_0_1") != nullptr);
    REQUIRE(factory.getInstance("router_1_0") != nullptr);
    REQUIRE(factory.getInstance("router_1_1") != nullptr);

    // Verify vc_priorities field present in connections
    bool has_vc_priorities = false;
    for (const auto& c : config["connections"]) {
        if (c.contains("vc_priorities")) {
            has_vc_priorities = true;
            break;
        }
    }
    REQUIRE(has_vc_priorities);

    uint64_t before = eq.getCurrentCycle();
    eq.run(50);
    REQUIRE(eq.getCurrentCycle() == before + 50);
}

TEST_CASE("E2E: Load wildcard_patterns.json — tests wildcard pattern matching",
          "[e2e][config][new-configs][wildcard]") {
    EventQueue eq;
    REGISTER_CHSTREAM;
    ModuleFactory factory(&eq);

    auto config = loadConfig("configs/wildcard_patterns.json");
    REQUIRE(factory.instantiateAll(config));
    factory.startAllTicks();

    REQUIRE(factory.getInstance("shared_l1") != nullptr);
    REQUIRE(factory.getInstance("cpus_0") != nullptr);
    REQUIRE(factory.getInstance("cpus_1") != nullptr);
    REQUIRE(factory.getInstance("cpus_2") != nullptr);
    REQUIRE(factory.getInstance("cpus_3") != nullptr);

    // Verify group: prefix in connections（B-9：新形态 group 在 src）
    bool has_group_ref = false;
    for (const auto& c : config["connections"]) {
        const std::string s = c.value("src", std::string{});
        const std::string d = c.value("dst", std::string{});
        if (s.find("group:") != std::string::npos || d.find("group:") != std::string::npos) {
            has_group_ref = true;
            break;
        }
    }
    REQUIRE(has_group_ref);

    // B-9 AC-4：group:cpus(4) → shared_l1 裸 dst ⇒ 4 个独立 upstream 端口全被绑定
    //（无 silent drop；无 Step 6 静默双绑）
    auto* l1 = factory.getInstance("shared_l1");
    REQUIRE(l1 != nullptr);
    REQUIRE(l1->hasPortManager());
    const auto& ups = l1->getPortManager().getUpstreamPorts();
    INFO("shared_l1 upstream ports = " << ups.size());
    REQUIRE(ups.size() == 4);
    for (auto* p : ups) REQUIRE(p->isBound());

    for (const char* cn : {"cpus_0", "cpus_1", "cpus_2", "cpus_3"}) {
        auto* cpu = factory.getInstance(cn);
        REQUIRE(cpu != nullptr);
        const auto& dns = cpu->getPortManager().getDownstreamPorts();
        INFO(cn << " downstream ports = " << dns.size());
        REQUIRE(dns.size() == 1);
        REQUIRE(dns[0]->isBound());
    }
}

TEST_CASE("E2E: Load fan_in_cluster.json — tests fan-in topology (4→1→1)",
          "[e2e][config][new-configs][fan-in]") {
    EventQueue eq;
    REGISTER_CHSTREAM;
    ModuleFactory factory(&eq);

    auto config = loadConfig("configs/fan_in_cluster.json");
    REQUIRE(factory.instantiateAll(config));
    factory.startAllTicks();

    REQUIRE(factory.getInstance("xbar") != nullptr);
    REQUIRE(factory.getInstance("xbar")->get_module_type() == "CrossbarTLM");
    auto* xbar = dynamic_cast<CrossbarTLM*>(factory.getInstance("xbar"));
    REQUIRE(xbar != nullptr);
    REQUIRE(xbar->num_ports() == 4);

    REQUIRE(factory.getInstance("mem") != nullptr);
    REQUIRE(factory.getInstance("mem")->get_module_type() == "MemoryTLM");

    uint64_t before = eq.getCurrentCycle();
    eq.run(50);
    REQUIRE(eq.getCurrentCycle() == before + 50);
}

// ────────────────────────────────────────────────────────────────────
// Bulk Verification (parametrized for all 7 new configs)
// ────────────────────────────────────────────────────────────────────

TEST_CASE("E2E: Bulk load all 7 new configs — instantiateAll returns true",
          "[e2e][config][new-configs][bulk]") {
    const std::vector<std::string> configs_to_test = {
        "configs/arbiter_tlm4_test.json",
        "configs/link_tlm_chain.json",
        "configs/hierarchy_tree_3level.json",
        "docs-archived/dead-configs-2026-q2/include_chain_demo.json",
        "configs/vc_priorities_mesh.json",
        "configs/wildcard_patterns.json",
        "configs/fan_in_cluster.json",
    };

    for (const auto& cfg_path : configs_to_test) {
        EventQueue eq;
        REGISTER_CHSTREAM;
        ModuleFactory factory(&eq);

        auto config = loadConfig(cfg_path);
        INFO("Config: " << cfg_path);
        REQUIRE(factory.instantiateAll(config));
    }
}

// ────────────────────────────────────────────────────────────────────
// B-9: Step 6 端口双绑守卫（ADR-X.15 决策 2b / ADR-X.23 F-19）
//   ⚠️ 复用 test_tlm_unit_directional_cycle.cc 的 capture_stderr（dup/dup2）；
//      跨文件匿名 namespace 不可共享 ⇒ 本文件复制一份（既有先例：多测试文件各有副本）。
// ────────────────────────────────────────────────────────────────────
namespace {
std::string b9_capture_stderr(const std::function<void()>& fn) {
    std::fflush(stderr);
    const int saved = dup(fileno(stderr));
    std::string base = std::filesystem::exists("/tmp/opencode") ? "/tmp/opencode" : "/tmp";
    std::string tmpl = base + "/cpptlm_b9XXXXXX";
    std::vector<char> buf(tmpl.begin(), tmpl.end());
    buf.push_back('\0');
    const int fd = mkstemp(buf.data());
    dup2(fd, fileno(stderr));

    fn();

    std::fflush(stderr);
    dup2(saved, fileno(stderr));
    close(saved);
    close(fd);

    std::ifstream in(buf.data());
    std::string text((std::istreambuf_iterator<char>(in)), std::istreambuf_iterator<char>());
    std::remove(buf.data());
    return text;
}

struct B9Run {
    bool ok = false;
    std::string err;
};

B9Run b9_run(const json& cfg) {
    REGISTER_CHSTREAM;
    B9Run r;
    EventQueue eq;
    r.err = b9_capture_stderr([&] {
        ModuleFactory factory(&eq);
        r.ok = factory.instantiateAll(cfg);
    });
    return r;
}
} // namespace

TEST_CASE("B-9 AC-1: 1 裸 src -> N dst ⇒ 双绑硬错误（src 端）",
          "[e2e][config][new-configs][b9]") {
    auto r = b9_run(json{
        {"modules", json::array({
            json{{"name", "shared_l1"}, {"type", "CacheTLM"}},
            json{{"name", "mem0"}, {"type", "MemoryTLM"}},
            json{{"name", "mem1"}, {"type", "MemoryTLM"}},
        })},
        {"groups", json{{"mems", json::array({"mem0", "mem1"})}}},
        {"connections", json::array({
            json{{"src", "shared_l1"}, {"dst", "group:mems"}, {"latency", 1}},
        })},
    });
    INFO("stderr: " << r.err);
    REQUIRE_FALSE(r.ok);
    // AC-5 三要素：守卫子串 + `src` 字面 + `dst` 字面 + 两端端点全文
    REQUIRE(r.err.find("端口已被绑定") != std::string::npos);
    REQUIRE(r.err.find("src") != std::string::npos);
    REQUIRE(r.err.find("dst") != std::string::npos);
    REQUIRE(r.err.find("shared_l1") != std::string::npos);
    // dst 端点全文：Step 6 内层循环的 dst_full 是**展开后**的名字（mem0 / mem1），不是 group:mems
    REQUIRE(r.err.find("mem1") != std::string::npos);
}

TEST_CASE("Step 7b 双绑守卫（dst 侧）: 带标签 dst 同一 ChStream 端口二次绑定 ⇒ 硬错误",
          "[e2e][config][new-configs][b9][step7b]") {
    // 原 `B-9 AC-2 现状锁定`：带标签 dst 走 Step 7b ⇒ 此前无 isBound 守卫
    // ⇒ 两条连接共用 x.0 被静默覆盖（测试曾 REQUIRE(r.ok) 锁定现状）。
    // 2026-12-15（objective row 7 同型缺口）：Step 7b 两腿建 pair 前加 isBound 守卫
    // ⇒ 本路径转为硬错误；原 tripwire 按自身注释「须补 dst 端负例」升级为本判据。
    auto r = b9_run(json{
        {"modules", json::array({
            json{{"name", "a"}, {"type", "CacheTLM"}},
            json{{"name", "x"}, {"type", "MemoryTLM"}},
        })},
        {"connections", json::array({
            json{{"src", "a.0"}, {"dst", "x.0"}},
            json{{"src", "a.1"}, {"dst", "x.0"}},
        })},
    });
    INFO("stderr: " << r.err);
    REQUIRE_FALSE(r.ok);
    REQUIRE(r.err.find("ChStream 端口已被绑定") != std::string::npos);
    REQUIRE(r.err.find("src") != std::string::npos);
    REQUIRE(r.err.find("dst") != std::string::npos);
    REQUIRE(r.err.find("a.1") != std::string::npos);
    REQUIRE(r.err.find("x.0") != std::string::npos);
}

TEST_CASE("Step 7b 双绑守卫（src 侧）: 同一 ChStream 源端口二次绑定 ⇒ 硬错误",
          "[e2e][config][new-configs][b9][step7b]") {
    auto r = b9_run(json{
        {"modules", json::array({
            json{{"name", "a"}, {"type", "CacheTLM"}},
            json{{"name", "x"}, {"type", "MemoryTLM"}},
            json{{"name", "y"}, {"type", "MemoryTLM"}},
        })},
        {"connections", json::array({
            json{{"src", "a.0"}, {"dst", "x.0"}},
            json{{"src", "a.0"}, {"dst", "y.0"}},
        })},
    });
    INFO("stderr: " << r.err);
    REQUIRE_FALSE(r.ok);
    REQUIRE(r.err.find("ChStream 端口已被绑定") != std::string::npos);
    REQUIRE(r.err.find("a.0") != std::string::npos);
}

TEST_CASE("B-9 正控: 同模块不同端口 / 裸名 N→1 ⇒ 不误报",
          "[e2e][config][new-configs][b9]") {
    // 正控 C：同模块不同端口 a.0->x.0 / a.1->x.1
    // ⚠️ 必须用真正多端口模块（CrossbarTLM 4 端口）；CacheTLM/MemoryTLM 是单端口，
    //    端口索引会归一到 0 ⇒ a.0/a.1 实际是同一端口（Step 7b 双绑守卫会正确报错）。
    auto rc = b9_run(json{
        {"modules", json::array({
            json{{"name", "a"}, {"type", "CrossbarTLM"}},
            json{{"name", "x"}, {"type", "CrossbarTLM"}},
        })},
        {"connections", json::array({
            json{{"src", "a.0"}, {"dst", "x.0"}},
            json{{"src", "a.1"}, {"dst", "x.1"}},
        })},
    });
    INFO("stderr C: " << rc.err);
    REQUIRE(rc.ok);

    // 正控 D：裸名 N→1（group:cpus -> l1 裸 dst，每条连接新建 dst 端口）
    auto rd = b9_run(json{
        {"modules", json::array({
            json{{"name", "c0"}, {"type", "CacheTLM"}},
            json{{"name", "c1"}, {"type", "CacheTLM"}},
            json{{"name", "l1"}, {"type", "MemoryTLM"}},
        })},
        {"groups", json{{"cpus", json::array({"c0", "c1"})}}},
        {"connections", json::array({
            json{{"src", "group:cpus"}, {"dst", "l1"}, {"latency", 1}},
        })},
    });
    INFO("stderr D: " << rd.err);
    REQUIRE(rd.ok);
}
