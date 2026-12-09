// test/test_tlm_unit_json_assembly.cc
// cpptlm-tlm-unit-json-assembly 的装配面判据（渐进落地；当前覆盖 D2 钩子 U2）
//
// 作者: CppTLM Team
// 日期: 2026-12-09
#include <catch2/catch_all.hpp>

#include "core/event_queue.hh"
#include "core/module_factory.hh"
#include "core/chstream_module.hh"
#include "core/tlm_unit.hh"
#include "core/tlm_unit_packet_port.hh"

#include <nlohmann/json.hpp>

#include <cstdio>
#include <fstream>
#include <functional>
#include <iterator>
#include <stdexcept>
#include <string>
#include <vector>

#include <unistd.h>

using json = nlohmann::json;

namespace {

int g_hook_calls = 0;     // 每次 on_assembled 进入计数
int g_body_calls = 0;     // 幂等守卫内“首次执行”计数
bool g_throw_on_hook = false;

/// 带幂等守卫的 TlmUnit 探针（U2 / AC-3）
class HookProbe : public TlmUnit {
public:
    explicit HookProbe(const std::string& n, EventQueue* eq) : TlmUnit(n, eq) {}
    void on_assembled() override {
        ++g_hook_calls;
        if (g_throw_on_hook) throw std::runtime_error("boom");
        if (!assembled_once_) {   // 幂等守卫
            assembled_once_ = true;
            ++g_body_calls;
        }
    }
    std::string get_module_type() const override { return "HookProbe"; }

private:
    bool assembled_once_ = false;
};

/// 非 TlmUnit 的 SimModule（不应被调用）
class PlainMod : public SimModule {
public:
    explicit PlainMod(const std::string& n, EventQueue* eq) : SimModule(n, eq) {}
    std::string get_module_type() const override { return "PlainMod"; }
};

/// 带自身端口标签 + 可声明 outputs 的 SimModule（D3 唯一性守卫）
class ExposedProbe : public SimModule {
public:
    explicit ExposedProbe(const std::string& n, EventQueue* eq) : SimModule(n, eq) {
        getPortManager().addDownstreamPort(this, {4}, {}, "dup");
    }
    std::string get_module_type() const override { return "ExposedProbe"; }
};

/// 叶单元探针（D5：tick / reset 计数；不递归）
class LeafUnitProbe : public TlmUnit {
public:
    explicit LeafUnitProbe(const std::string& n, EventQueue* eq) : TlmUnit(n, eq) {}
    void tick() override { ++tick_count; }   // 叶不递归
    void do_reset(const ResetConfig&) override { ++reset_count; }
    std::string get_module_type() const override { return "LeafUnitProbe"; }

    int tick_count = 0;
    int reset_count = 0;
};

/// 壳单元探针（D5：继承 TlmUnit::tick 递归内层）
class ShellUnitProbe : public TlmUnit {
public:
    explicit ShellUnitProbe(const std::string& n, EventQueue* eq) : TlmUnit(n, eq) {}
    std::string get_module_type() const override { return "ShellUnitProbe"; }
};

/// ChStream 模块但**未注册** `ChStreamAdapterFactory`（B-3 夹具）
class NoAdapterChModule : public ChStreamModuleBase {
public:
    explicit NoAdapterChModule(const std::string& n, EventQueue* eq) : ChStreamModuleBase(n, eq) {}
    void set_stream_adapter(cpptlm::StreamAdapterBase*) override {}
    void tick() override {}
    std::string get_module_type() const override { return "NoAdapterChModule"; }
};

// ── D3(a) 判据夹具：带 Packet 端口的叶 / 壳 / 顶层对端 ──

/// 叶单元：一个出向 Packet 端口（构造期 mirrorExisting 注册 —— 类型级声明）
class PktLeafUnit : public TlmUnit {
public:
    explicit PktLeafUnit(const std::string& n, EventQueue* eq) : TlmUnit(n, eq) {
        pkt_out_ = std::make_unique<cpptlm::TlmUnitPacketPortInitiator>(
            n + ".pkt_out", eq, this, n, cpptlm::PacketDirection::Request);
        getPortManager().mirrorExistingDownstreamPort("pkt_out", pkt_out_.get());
    }
    std::string get_module_type() const override { return "PktLeafUnit"; }

private:
    std::unique_ptr<cpptlm::TlmUnitPacketPortInitiator> pkt_out_;
};

/// 顶层对端：一个入向 Packet 端口
class PktPeerUnit : public TlmUnit {
public:
    explicit PktPeerUnit(const std::string& n, EventQueue* eq) : TlmUnit(n, eq) {
        pkt_in_ = std::make_unique<cpptlm::TlmUnitPacketPortTarget>(n + ".pkt_in", eq, this, n);
        getPortManager().mirrorExistingUpstreamPort("pkt_in", pkt_in_.get());
    }
    std::string get_module_type() const override { return "PktPeerUnit"; }

private:
    std::unique_ptr<cpptlm::TlmUnitPacketPortTarget> pkt_in_;
};

/// 壳单元：一个入向 Packet 端口 + `on_assembled()` 内接叶的出向端口
class PktShellUnit : public TlmUnit {
public:
    explicit PktShellUnit(const std::string& n, EventQueue* eq) : TlmUnit(n, eq) {
        pkt_in_ = std::make_unique<cpptlm::TlmUnitPacketPortTarget>(n + ".pkt_in", eq, this, n);
        getPortManager().mirrorExistingUpstreamPort("pkt_in", pkt_in_.get());
    }

    void on_assembled() override {
        for (const auto& [name, obj] : internal_factory->getAllInstances()) {
            auto* leaf = dynamic_cast<PktLeafUnit*>(obj.get());
            if (!leaf) continue;
            auto* leaf_port = leaf->getPortManager().getDownstreamPort("pkt_out");
            auto* shell_port = getPortManager().getUpstreamPort("pkt_in");
            if (leaf_port && shell_port) {
                pairs_.push_back(std::make_unique<PortPair>(leaf_port, shell_port,
                                                           BindSource::kShellHook));
            }
        }
    }

    std::string get_module_type() const override { return "PktShellUnit"; }

private:
    std::unique_ptr<cpptlm::TlmUnitPacketPortTarget> pkt_in_;
    std::vector<std::unique_ptr<PortPair>> pairs_;
};

void ensure_registered() {
    static bool once = false;
    if (once) return;
    ModuleFactory::registerModule<HookProbe>("HookProbe");
    ModuleFactory::registerModule<PlainMod>("PlainMod");
    ModuleFactory::registerModule<ExposedProbe>("ExposedProbe");
    ModuleFactory::registerModule<LeafUnitProbe>("LeafUnitProbe");
    ModuleFactory::registerModule<ShellUnitProbe>("ShellUnitProbe");
    ModuleFactory::registerObject<NoAdapterChModule>("NoAdapterChModule");
    ModuleFactory::registerModule<PktLeafUnit>("PktLeafUnit");
    ModuleFactory::registerModule<PktShellUnit>("PktShellUnit");
    ModuleFactory::registerModule<PktPeerUnit>("PktPeerUnit");
    once = true;
}

struct RunResult {
    bool ok = false;
    std::string stderr_text;
};

std::string capture_stderr(const std::function<void()>& fn) {
    std::fflush(stderr);
    const int saved = dup(fileno(stderr));
    std::string tmpl = "/tmp/opencode/jsaXXXXXX";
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

RunResult run_factory(const json& cfg) {
    ensure_registered();
    RunResult r;
    EventQueue eq;
    r.stderr_text = capture_stderr([&] {
        ModuleFactory factory(&eq);
        r.ok = factory.instantiateAll(cfg);
    });
    return r;
}

}  // namespace

TEST_CASE("AC-3: on_assembled 对顶层 TlmUnit 恰好一次且非 TlmUnit 不调用",
          "[tlm_unit][json-assembly][hook]") {
    g_hook_calls = 0;
    g_body_calls = 0;
    g_throw_on_hook = false;
    auto r = run_factory(json{
        {"modules", json::array({json{{"name", "u0"}, {"type", "HookProbe"}},
                                 json{{"name", "p0"}, {"type", "PlainMod"}}})},
        {"connections", json::array()},
    });
    INFO("stderr: " << r.stderr_text);
    REQUIRE(r.ok);
    REQUIRE(g_hook_calls == 1);   // 只 HookProbe 被调，PlainMod 不调
}

TEST_CASE("AC-3: 嵌套壳每层各一次（壳 + 子各 1 次）",
          "[tlm_unit][json-assembly][hook]") {
    g_hook_calls = 0;
    g_body_calls = 0;
    g_throw_on_hook = false;
    auto r = run_factory(json{
        {"modules", json::array({json{{"name", "shell"}, {"type", "HookProbe"},
                                      {"modules", json::array({json{{"name", "child"},
                                                                    {"type", "HookProbe"}}})}}})},
        {"connections", json::array()},
    });
    INFO("stderr: " << r.stderr_text);
    REQUIRE(r.ok);
    REQUIRE(g_hook_calls == 2);   // shell 由外层 factory 调，child 由内层 factory 调，各 1 次
    REQUIRE(g_body_calls == 2);
}

TEST_CASE("AC-3: on_assembled 幂等（守卫内首次执行只 1 次）",
          "[tlm_unit][json-assembly][hook]") {
    // 直接对实例连调两次，验证“幂等守卫”模式（U2 契约：调 2 次状态不变）
    g_hook_calls = 0;
    g_body_calls = 0;
    g_throw_on_hook = false;
    EventQueue eq;
    HookProbe p("u0", &eq);
    p.on_assembled();
    p.on_assembled();
    REQUIRE(g_hook_calls == 2);   // 进入 2 次
    REQUIRE(g_body_calls == 1);   // 守卫内只执行 1 次
}

TEST_CASE("D3: exposed label 与自身端口同名 ⇒ 硬错误",
          "[tlm_unit][json-assembly][layering]") {
    auto r = run_factory(json{
        {"modules", json::array({json{{"name", "m"}, {"type", "ExposedProbe"},
                                      {"outputs", json::array({json{{"internal", "x"},
                                                                   {"external", "dup"}}})}}})},
        {"connections", json::array()},
    });
    INFO("stderr: " << r.stderr_text);
    REQUIRE_FALSE(r.ok);
    REQUIRE(r.stderr_text.find("与自身端口标签同名") != std::string::npos);
}

TEST_CASE("D3: exposed label 跨顶层重复 ⇒ 硬错误",
          "[tlm_unit][json-assembly][layering]") {
    auto r = run_factory(json{
        {"modules", json::array({
            json{{"name", "m1"}, {"type", "ExposedProbe"},
                 {"outputs", json::array({json{{"internal", "a"}, {"external", "E"}}})}},
            json{{"name", "m2"}, {"type", "ExposedProbe"},
                 {"outputs", json::array({json{{"internal", "b"}, {"external", "E"}}})}},
        })},
        {"connections", json::array()},
    });
    INFO("stderr: " << r.stderr_text);
    REQUIRE_FALSE(r.ok);
    REQUIRE(r.stderr_text.find("跨顶层重复") != std::string::npos);
}

TEST_CASE("AC-4: 钩子失败 ⇒ instantiateAll false + stderr 含壳名（不崩）",
          "[tlm_unit][json-assembly][hook]") {
    g_hook_calls = 0;
    g_body_calls = 0;
    g_throw_on_hook = true;
    auto r = run_factory(json{
        {"modules", json::array({json{{"name", "boom_unit"}, {"type", "HookProbe"}}})},
        {"connections", json::array()},
    });
    g_throw_on_hook = false;
    INFO("stderr: " << r.stderr_text);
    REQUIRE_FALSE(r.ok);
    REQUIRE(r.stderr_text.find("on_assembled 失败") != std::string::npos);
    REQUIRE(r.stderr_text.find("boom_unit") != std::string::npos);
}

// ── U3 / D5：parent 链 / tick / reset（V22-15 / V22-16 / V22-23）──

TEST_CASE("D5: add_child 幂等（重复装配不重复 push）",
          "[tlm_unit][json-assembly][parent]") {
    EventQueue eq;
    ShellUnitProbe parent("p", &eq);
    LeafUnitProbe child("c", &eq);
    parent.add_child(&child);
    parent.add_child(&child);
    REQUIRE(parent.get_children().size() == 1);
    REQUIRE(child.get_parent() == &parent);
}

TEST_CASE("D5: parent 链 + unitName + reset 不双复位 + 壳 tick 驱动 leaf",
          "[tlm_unit][json-assembly][parent]") {
    ensure_registered();
    EventQueue eq;
    ModuleFactory factory(&eq);
    json cfg{
        {"modules", json::array({json{
            {"name", "shell"}, {"type", "ShellUnitProbe"},
            {"modules", json::array({json{{"name", "leaf"}, {"type", "LeafUnitProbe"}}})},
        }})},
        {"connections", json::array()},
    };
    REQUIRE(factory.instantiateAll(cfg));

    auto* shell = dynamic_cast<ShellUnitProbe*>(factory.getInstance("shell"));
    REQUIRE(shell != nullptr);
    auto* leaf = dynamic_cast<LeafUnitProbe*>(shell->getInternalInstance("leaf"));
    REQUIRE(leaf != nullptr);

    // parent 链 + unitName 全路径
    REQUIRE(leaf->get_parent() == shell);
    REQUIRE(leaf->unitName() == "shell.leaf");

    // 壳 tick 驱动 leaf（TlmUnit::tick 经 internal_factory 递归）
    const int tick_before = leaf->tick_count;
    shell->tick();
    REQUIRE(leaf->tick_count == tick_before + 1);

    // reset 递归覆盖 leaf 且不双复位（children_ 与 internal_factory 不双触发）
    REQUIRE(leaf->reset_count == 0);
    shell->reset(ResetConfig(/*hier=*/true));
    REQUIRE(leaf->reset_count == 1);
}

// ── U1 / D3(b)：父 inline `connections` 引用父自身 ⇒ 硬错误 ──

TEST_CASE("D3(b): 父 inline connections 引用父自身 ⇒ 硬错误",
          "[tlm_unit][json-assembly][layering]") {
    // 父的 inline `connections` 引用父自身的名字（此前查不到 ⇒ 静默丢弃）
    auto r = run_factory(json{
        {"modules", json::array({json{
            {"name", "shell"}, {"type", "ShellUnitProbe"},
            {"modules", json::array({json{{"name", "leaf"}, {"type", "LeafUnitProbe"}}})},
            {"connections", json::array({json{{"src", "shell.pkt_out"},
                                             {"dst", "leaf.req_in"}}})},
        }})},
        {"connections", json::array()},
    });
    INFO("stderr: " << r.stderr_text);
    REQUIRE_FALSE(r.ok);
    REQUIRE(r.stderr_text.find("父 inline connections 不得引用父自身") != std::string::npos);
}

TEST_CASE("D3(b): 子模块与父同名 ⇒ 不误伤（零误伤面）",
          "[tlm_unit][json-assembly][layering]") {
    // 父名 "shell"、子名也 "shell" ⇒ 端点 "shell.req_out" 指的是**子** ⇒ 不得判为引用父自身
    auto r = run_factory(json{
        {"modules", json::array({json{
            {"name", "shell"}, {"type", "ShellUnitProbe"},
            {"modules", json::array({json{{"name", "shell"}, {"type", "LeafUnitProbe"}}})},
            {"connections", json::array({json{{"src", "shell.req_out"},
                                             {"dst", "shell.req_in"}}})},
        }})},
        {"connections", json::array()},
    });
    INFO("stderr: " << r.stderr_text);
    REQUIRE(r.stderr_text.find("父 inline connections 不得引用父自身") == std::string::npos);
}

// ── U4a / U4b：B-3 leaf adapter 缺失 + B-7 跨层同名 ──

TEST_CASE("B-3: TlmUnit 壳内 leaf 缺 adapter ⇒ 硬错误（不得 DPRINTF+continue）",
          "[tlm_unit][json-assembly][adapter]") {
    // ⚠️ leaf 必须是 **TlmUnit 壳内**的模块 —— ADR F-10/R9 的危害面 =「壳无链路」
    //    （顶层 ChStream 模块缺 adapter 不在此危害面内 ⇒ 见下方负例）
    auto r = run_factory(json{
        {"modules", json::array({json{
            {"name", "shell"}, {"type", "ShellUnitProbe"},
            {"modules", json::array({json{{"name", "leaf"}, {"type", "NoAdapterChModule"}}})},
        }})},
        {"connections", json::array()},
    });
    INFO("stderr: " << r.stderr_text);
    REQUIRE_FALSE(r.ok);
    REQUIRE(r.stderr_text.find("未注册 ChStreamAdapterFactory") != std::string::npos);
}

TEST_CASE("B-3: 顶层 ChStream 模块缺 adapter ⇒ 非硬错误（作用域收窄·零回归）",
          "[tlm_unit][json-assembly][adapter]") {
    // 同类型但置于**顶层** ⇒ 不在 B-3 危害面 ⇒ 维持既有 DPRINTF+continue 行为
    auto r = run_factory(json{
        {"modules", json::array({json{{"name", "top"}, {"type", "NoAdapterChModule"}}})},
        {"connections", json::array()},
    });
    INFO("stderr: " << r.stderr_text);
    REQUIRE(r.ok);
    REQUIRE(r.stderr_text.find("未注册 ChStreamAdapterFactory") == std::string::npos);
}

TEST_CASE("B-7: group: 命中跨层同名实例 ⇒ 硬错误（跨壳错连）",
          "[tlm_unit][json-assembly][naming]") {
    // 两个壳内各有同名 leaf "dup" + group: 引用该名 ⇒ `group:` 走全局实例表（按名覆盖）
    // ⇒ 会连到另一棵子树的同名实例 ⇒ 用点硬错误
    auto r = run_factory(json{
        {"groups", json{{"dups", json::array({"dup"})}}},
        {"modules", json::array({
            json{{"name", "s1"}, {"type", "ShellUnitProbe"},
                 {"modules", json::array({json{{"name", "dup"}, {"type", "LeafUnitProbe"}}})}},
            json{{"name", "s2"}, {"type", "ShellUnitProbe"},
                 {"modules", json::array({json{{"name", "dup"}, {"type", "LeafUnitProbe"}}})}},
        })},
        {"connections", json::array({json{{"src", "group:dups"}, {"dst", "s1"}}})},
    });
    INFO("stderr: " << r.stderr_text);
    REQUIRE_FALSE(r.ok);
    REQUIRE(r.stderr_text.find("跨层同名实例") != std::string::npos);
}

TEST_CASE("B-7: 歧义名未被 group: 引用 ⇒ 不报错（兄弟子树重名惯例·零回归）",
          "[tlm_unit][json-assembly][naming]") {
    // 同上但**无 group: 引用** ⇒ 兄弟子树同名（GPU 层级里 cu0/compute0 的惯例）合法
    auto r = run_factory(json{
        {"modules", json::array({
            json{{"name", "s1"}, {"type", "ShellUnitProbe"},
                 {"modules", json::array({json{{"name", "dup"}, {"type", "LeafUnitProbe"}}})}},
            json{{"name", "s2"}, {"type", "ShellUnitProbe"},
                 {"modules", json::array({json{{"name", "dup"}, {"type", "LeafUnitProbe"}}})}},
        })},
        {"connections", json::array()},
    });
    INFO("stderr: " << r.stderr_text);
    REQUIRE(r.ok);
    REQUIRE(r.stderr_text.find("跨层同名实例") == std::string::npos);
}

// ── U4c / D3(a)：binder tag + 绑定来源可判定 + 反向冲突守卫 ──

/// 「壳 + 叶 + 顶层对端」拓扑；`with_outer_conn` 决定是否加外层 exposed 接线
/// （壳把叶的 pkt_out 以 external label "EO" 再暴露；外层连接 shell.EO → peer.pkt_in）
json pkt_shell_topology(bool with_outer_conn) {
    json conns = json::array();
    if (with_outer_conn) {
        conns.push_back(json{{"src", "shell.EO"}, {"dst", "peer.pkt_in"}});
    }
    return json{
        {"modules", json::array({
            json{{"name", "shell"}, {"type", "PktShellUnit"},
                 {"modules", json::array({json{{"name", "leaf"}, {"type", "PktLeafUnit"}}})},
                 {"outputs", json::array({json{{"internal", "leaf.pkt_out"},
                                              {"external", "EO"}}})}},
            json{{"name", "peer"}, {"type", "PktPeerUnit"}},
        })},
        {"connections", conns},
    };
}

TEST_CASE("D3(a): 反向冲突（外层 exposed 先绑 → 壳钩子重绑）⇒ 硬错误 + 来源可判定",
          "[tlm_unit][json-assembly][bind-source]") {
    auto r = run_factory(pkt_shell_topology(true));
    INFO("stderr: " << r.stderr_text);
    REQUIRE_FALSE(r.ok);
    REQUIRE(r.stderr_text.find("on_assembled 失败") != std::string::npos);
    // ⛔ 消息必须带**既有绑定的来源** ⇒ 「壳自接」与「外层双写」可区分（D3b 核心判据；
    //    变异：消息不带来源 ⇒ 必红）
    REQUIRE(r.stderr_text.find("source=outer-exposed") != std::string::npos);
}

TEST_CASE("D3(a): 无外层接线时壳钩子内接成功（守卫零误伤）",
          "[tlm_unit][json-assembly][bind-source]") {
    auto r = run_factory(pkt_shell_topology(false));
    INFO("stderr: " << r.stderr_text);
    REQUIRE(r.ok);
    REQUIRE(r.stderr_text.find("source=") == std::string::npos);
}
