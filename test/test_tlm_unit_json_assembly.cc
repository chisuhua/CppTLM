// test/test_tlm_unit_json_assembly.cc
// cpptlm-tlm-unit-json-assembly 的装配面判据（渐进落地；当前覆盖 D2 钩子 U2）
//
// 作者: CppTLM Team
// 日期: 2026-12-09
#include <catch2/catch_all.hpp>

#include "core/chstream_module.hh"
#include "core/event_queue.hh"
#include "core/module_factory.hh"
#include "core/packet_pool.hh"
#include "core/tlm_unit.hh"
#include "core/tlm_unit_packet_port.hh"
#include "core/tlm_unit_packet_shell.hh"
#include "ext/txn_block_ext.hh"
#include "tlm_legacy/router_tlm.hh"
#include "utils/module_group.hh"

#include <nlohmann/json.hpp>

#include <algorithm>
#include <cstdio>
#include <fstream>
#include <functional>
#include <iterator>
#include <set>
#include <stdexcept>
#include <string>
#include <type_traits>
#include <vector>

#include <unistd.h>

using json = nlohmann::json;

namespace {

    /// I5：非 inline 静态 registrar（匿名命名空间 ⇒ main 前注册；A-7 填满容量前可见）
    struct JsonAssemblyPayloadTypeRegistrar {
        std::uint8_t id =
            payload_type_registry::instance().register_type("tlm_unit.json_assembly.payload");
    };
    const JsonAssemblyPayloadTypeRegistrar g_json_assembly_payload_type;

    int g_hook_calls = 0; // 每次 on_assembled 进入计数
    int g_body_calls = 0; // 幂等守卫内“首次执行”计数
    bool g_throw_on_hook = false;

    /// 带幂等守卫的 TlmUnit 探针（U2 / AC-3）
    class HookProbe : public TlmUnit {
    public:
        explicit HookProbe(const std::string& n, EventQueue* eq) : TlmUnit(n, eq) {
        }
        void on_assembled() override {
            ++g_hook_calls;
            if (g_throw_on_hook)
                throw std::runtime_error("boom");
            if (!assembled_once_) { // 幂等守卫
                assembled_once_ = true;
                ++g_body_calls;
            }
        }
        std::string get_module_type() const override {
            return "HookProbe";
        }

    private:
        bool assembled_once_ = false;
    };

    /// 非 TlmUnit 的 SimModule（不应被调用）
    class PlainMod : public SimModule {
    public:
        explicit PlainMod(const std::string& n, EventQueue* eq) : SimModule(n, eq) {
        }
        std::string get_module_type() const override {
            return "PlainMod";
        }
    };

    /// 带自身端口标签 + 可声明 outputs 的 SimModule（D3 唯一性守卫）
    class ExposedProbe : public SimModule {
    public:
        explicit ExposedProbe(const std::string& n, EventQueue* eq) : SimModule(n, eq) {
            getPortManager().addDownstreamPort(this, {4}, {}, "dup");
        }
        std::string get_module_type() const override {
            return "ExposedProbe";
        }
    };

    /// 叶单元探针（D5：tick / reset 计数；不递归）
    class LeafUnitProbe : public TlmUnit {
    public:
        explicit LeafUnitProbe(const std::string& n, EventQueue* eq) : TlmUnit(n, eq) {
        }
        void tick() override {
            ++tick_count;
        } // 叶不递归
        void do_reset(const ResetConfig&) override {
            ++reset_count;
        }
        std::string get_module_type() const override {
            return "LeafUnitProbe";
        }

        int tick_count = 0;
        int reset_count = 0;
    };

    /// 壳单元探针（D5：继承 TlmUnit::tick 递归内层）
    class ShellUnitProbe : public TlmUnit {
    public:
        explicit ShellUnitProbe(const std::string& n, EventQueue* eq) : TlmUnit(n, eq) {
        }
        std::string get_module_type() const override {
            return "ShellUnitProbe";
        }
    };

    /// ChStream 模块但**未注册** `ChStreamAdapterFactory`（B-3 夹具）
    class NoAdapterChModule : public ChStreamModuleBase {
    public:
        explicit NoAdapterChModule(const std::string& n, EventQueue* eq)
            : ChStreamModuleBase(n, eq) {
        }
        void set_stream_adapter(cpptlm::StreamAdapterBase*) override {
        }
        void tick() override {
        }
        std::string get_module_type() const override {
            return "NoAdapterChModule";
        }
    };

    /// plain `SimObject` leaf（非 SimModule、非 ChStream）—— 回归判据：
    /// Step 4.6 必须把**全量** `object_instances` 挂进 `children_`，否则层次 reset 跳过
    /// plain-object leaf（ADR-X.22 D5 / V22-15；生产形态 = `MemoryTLM`）。
    class PlainObjectLeaf : public SimObject {
    public:
        explicit PlainObjectLeaf(const std::string& n, EventQueue* eq) : SimObject(n, eq) {
        }
        void tick() override {
        }
        void do_reset(const ResetConfig&) override {
            ++reset_count;
        }
        std::string get_module_type() const override {
            return "PlainObjectLeaf";
        }

        int reset_count = 0;
    };

    // ── D3(a) 判据夹具：带 Packet 端口的叶 / 壳 / 顶层对端 ──

    /// 叶单元：出向 + 入向 Packet 端口（构造期 mirrorExisting 注册 —— 类型级声明）
    class PktLeafUnit : public TlmUnit {
    public:
        explicit PktLeafUnit(const std::string& n, EventQueue* eq) : TlmUnit(n, eq) {
            pkt_out_ = std::make_unique<cpptlm::TlmUnitPacketPortInitiator>(
                n + ".pkt_out", eq, this, n, cpptlm::PacketDirection::Request);
            pkt_in_ = std::make_unique<cpptlm::TlmUnitPacketPortTarget>(n + ".pkt_in", eq, this, n);
            getPortManager().mirrorExistingDownstreamPort("pkt_out", pkt_out_.get());
            getPortManager().mirrorExistingUpstreamPort("pkt_in", pkt_in_.get());
            registerLogicEdge(pkt_in_.get(), pkt_out_.get()); // ADR-X.25 端口粒度判环
        }
        std::string get_module_type() const override {
            return "PktLeafUnit";
        }

    private:
        std::unique_ptr<cpptlm::TlmUnitPacketPortInitiator> pkt_out_;
        std::unique_ptr<cpptlm::TlmUnitPacketPortTarget> pkt_in_;
    };

    /// 顶层对端：一个入向 Packet 端口
    class PktPeerUnit : public TlmUnit {
    public:
        explicit PktPeerUnit(const std::string& n, EventQueue* eq) : TlmUnit(n, eq) {
            pkt_in_ = std::make_unique<cpptlm::TlmUnitPacketPortTarget>(n + ".pkt_in", eq, this, n);
            getPortManager().mirrorExistingUpstreamPort("pkt_in", pkt_in_.get());
        }
        std::string get_module_type() const override {
            return "PktPeerUnit";
        }
        cpptlm::TlmUnitPacketPortTarget* pktIn() {
            return pkt_in_.get();
        }

    private:
        std::unique_ptr<cpptlm::TlmUnitPacketPortTarget> pkt_in_;
    };

    /// M4 AC-3：生产壳子类（覆写 inboundMode = ingress）
    class IngressShell : public TlmUnitPacketShell {
    public:
        using TlmUnitPacketShell::TlmUnitPacketShell;
        tlm_unit::InboundMode inboundMode() const override {
            return tlm_unit::InboundMode::ingress;
        }
        std::string get_module_type() const override {
            return "IngressShell";
        }
    };

    /// 壳单元：一个入向 Packet 端口 + `on_assembled()` 内接叶的出向端口
    class PktShellUnit : public TlmUnit {
    public:
        explicit PktShellUnit(const std::string& n, EventQueue* eq) : TlmUnit(n, eq) {
            pkt_in_ = std::make_unique<cpptlm::TlmUnitPacketPortTarget>(n + ".pkt_in", eq, this, n);
            getPortManager().mirrorExistingUpstreamPort("pkt_in", pkt_in_.get());
        }

        void on_assembled() override {
            if (wired_)
                return; // 幂等守卫（AC-3：调 2 次不得重复建 pair）
            wired_ = true;
            for (const auto& [name, obj] : internal_factory->getAllInstances()) {
                auto* leaf = dynamic_cast<PktLeafUnit*>(obj.get());
                if (!leaf)
                    continue;
                auto* leaf_port = leaf->getPortManager().getDownstreamPort("pkt_out");
                auto* shell_port = getPortManager().getUpstreamPort("pkt_in");
                if (leaf_port && shell_port) {
                    pairs_.push_back(
                        std::make_unique<PortPair>(leaf_port, shell_port, BindSource::kShellHook));
                }
            }
        }

        /// 移交钩子自建的 pair（ADR-X.22 V22-19「钩子所建 pair 已入图」）
        void collectExternalPairs(std::vector<std::unique_ptr<PortPair>>& out) override {
            for (auto& p : pairs_) {
                out.push_back(std::move(p));
            }
            pairs_.clear();
        }

        std::string get_module_type() const override {
            return "PktShellUnit";
        }

    private:
        std::unique_ptr<cpptlm::TlmUnitPacketPortTarget> pkt_in_;
        std::vector<std::unique_ptr<PortPair>> pairs_;
        bool wired_ = false;
    };

    /// 壳单元：钩子建**成环**的两条接线（AC-12「钩子所建 pair 已入图」判据夹具）
    class CycleShellUnit : public TlmUnit {
    public:
        explicit CycleShellUnit(const std::string& n, EventQueue* eq) : TlmUnit(n, eq) {
            pkt_out_ = std::make_unique<cpptlm::TlmUnitPacketPortInitiator>(
                n + ".pkt_out", eq, this, n, cpptlm::PacketDirection::Request);
            pkt_in_ = std::make_unique<cpptlm::TlmUnitPacketPortTarget>(n + ".pkt_in", eq, this, n);
            getPortManager().mirrorExistingDownstreamPort("pkt_out", pkt_out_.get());
            getPortManager().mirrorExistingUpstreamPort("pkt_in", pkt_in_.get());
            registerLogicEdge(pkt_in_.get(), pkt_out_.get()); // ADR-X.25 端口粒度判环
        }

        void on_assembled() override {
            if (wired_)
                return;
            wired_ = true;
            for (const auto& [name, obj] : internal_factory->getAllInstances()) {
                auto* leaf = dynamic_cast<PktLeafUnit*>(obj.get());
                if (!leaf)
                    continue;
                auto* leaf_out = leaf->getPortManager().getDownstreamPort("pkt_out");
                auto* leaf_in = leaf->getPortManager().getUpstreamPort("pkt_in");
                auto* shell_out = getPortManager().getDownstreamPort("pkt_out");
                auto* shell_in = getPortManager().getUpstreamPort("pkt_in");
                if (!leaf_out || !leaf_in || !shell_out || !shell_in)
                    continue;
                pairs_.push_back(
                    std::make_unique<PortPair>(leaf_out, shell_in, BindSource::kShellHook));
                pairs_.push_back(
                    std::make_unique<PortPair>(shell_out, leaf_in, BindSource::kShellHook));
            }
        }

        void collectExternalPairs(std::vector<std::unique_ptr<PortPair>>& out) override {
            for (auto& p : pairs_) {
                out.push_back(std::move(p));
            }
            pairs_.clear();
        }

        std::string get_module_type() const override {
            return "CycleShellUnit";
        }

    private:
        std::unique_ptr<cpptlm::TlmUnitPacketPortInitiator> pkt_out_;
        std::unique_ptr<cpptlm::TlmUnitPacketPortTarget> pkt_in_;
        std::vector<std::unique_ptr<PortPair>> pairs_;
        bool wired_ = false;
    };

    /// 带参数声明的叶单元（AC-1：params 准入判据夹具）
    class ParamLeafUnit : public TlmUnit {
    public:
        explicit ParamLeafUnit(const std::string& n, EventQueue* eq) : TlmUnit(n, eq) {
            pkt_out_ = std::make_unique<cpptlm::TlmUnitPacketPortInitiator>(
                n + ".pkt_out", eq, this, n, cpptlm::PacketDirection::Request);
            getPortManager().mirrorExistingDownstreamPort("pkt_out", pkt_out_.get());
        }
        // SimModule 家族的参数自读形态（per sim_object.hh 的 set_config_with 三段式）
        void set_config(const json& params) override {
            SimModule::set_config_with(params,
                                       [this, &params]() { load_param("count", count_, 2); });
        }
        std::string get_module_type() const override {
            return "ParamLeafUnit";
        }
        int count() const {
            return count_;
        }

    private:
        int count_ = 0;
        std::unique_ptr<cpptlm::TlmUnitPacketPortInitiator> pkt_out_;
    };

    /// 只做暴露、不做内接的壳单元（AC-6 判定顺序夹具 —— 避免钩子占用被测端口）
    class ExposeShellUnit : public TlmUnit {
    public:
        explicit ExposeShellUnit(const std::string& n, EventQueue* eq) : TlmUnit(n, eq) {
        }
        std::string get_module_type() const override {
            return "ExposeShellUnit";
        }
    };

    void ensure_registered() {
        static bool once = false;
        if (once)
            return;
        ModuleFactory::registerModule<HookProbe>("HookProbe");
        ModuleFactory::registerModule<PlainMod>("PlainMod");
        ModuleFactory::registerModule<ExposedProbe>("ExposedProbe");
        ModuleFactory::registerModule<LeafUnitProbe>("LeafUnitProbe");
        ModuleFactory::registerModule<ShellUnitProbe>("ShellUnitProbe");
        ModuleFactory::registerObject<NoAdapterChModule>("NoAdapterChModule");
        ModuleFactory::registerObject<PlainObjectLeaf>("PlainObjectLeaf");
        ModuleFactory::registerModule<PktLeafUnit>("PktLeafUnit");
        ModuleFactory::registerModule<PktShellUnit>("PktShellUnit");
        ModuleFactory::registerModule<PktPeerUnit>("PktPeerUnit");
        ModuleFactory::registerModule<CycleShellUnit>("CycleShellUnit");
        ModuleFactory::registerModule<ParamLeafUnit>("ParamLeafUnit");
        ModuleFactory::registerModule<ExposeShellUnit>("ExposeShellUnit");
        ModuleFactory::registerModule<IngressShell>("IngressShell");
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

    /// V22-7 harness：**在 factory 存活期内**取 `ModuleGroup` 注册表快照。
    ///
    /// ⚠️ 判据落点：`src/core/module_factory.cc:2271`（Step 9 钩子 catch 块）的
    ///    `ModuleGroup::eraseInstance(name)`。
    /// ⚠️ **为何取存活期快照**：`instances = std::move(object_instances)` 在
    ///    `src/core/module_factory.cc:2330`（**晚于**钩子失败的 return false `:2273`）
    ///    ⇒ 失败路径上 `instances` **从未被填充** ⇒ `~ModuleFactory`（`:131-139`）的
    ///    逐名清名循环**遍历空表** ⇒ 失败 factory 的析构**不清任何名**。
    ///    ⇒ 存活期取样是**更早、更直接**的观察点（不依赖析构行为）；「事后断言」
    ///    同样有判别力，但本 harness 不依赖它 ⇒ 判据更稳。
    struct LiveRunResult {
        bool ok = false;
        std::string stderr_text;
        std::vector<std::string> live_registered_names; // factory 存活期快照
    };

    LiveRunResult run_factory_live(const json& cfg) {
        ensure_registered();
        LiveRunResult r;
        EventQueue eq;
        r.stderr_text = capture_stderr([&] {
            ModuleFactory factory(&eq);
            r.ok = factory.instantiateAll(cfg);
            // 存活期取样（factory 仍活着 ⇒ 析构清名尚未发生）
            r.live_registered_names = factory.registeredInstanceNames();
        });
        return r;
    }

} // namespace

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
    REQUIRE(g_hook_calls == 1); // 只 HookProbe 被调，PlainMod 不调
}

TEST_CASE("AC-3: 嵌套壳每层各一次（壳 + 子各 1 次）", "[tlm_unit][json-assembly][hook]") {
    g_hook_calls = 0;
    g_body_calls = 0;
    g_throw_on_hook = false;
    auto r = run_factory(json{
        {"modules",
         json::array(
             {json{{"name", "shell"},
                   {"type", "HookProbe"},
                   {"modules", json::array({json{{"name", "child"}, {"type", "HookProbe"}}})}}})},
        {"connections", json::array()},
    });
    INFO("stderr: " << r.stderr_text);
    REQUIRE(r.ok);
    REQUIRE(g_hook_calls == 2); // shell 由外层 factory 调，child 由内层 factory 调，各 1 次
    REQUIRE(g_body_calls == 2);
}

TEST_CASE("AC-3: on_assembled 幂等（守卫内首次执行只 1 次）", "[tlm_unit][json-assembly][hook]") {
    // 直接对实例连调两次，验证“幂等守卫”模式（U2 契约：调 2 次状态不变）
    g_hook_calls = 0;
    g_body_calls = 0;
    g_throw_on_hook = false;
    EventQueue eq;
    HookProbe p("u0", &eq);
    p.on_assembled();
    p.on_assembled();
    REQUIRE(g_hook_calls == 2); // 进入 2 次
    REQUIRE(g_body_calls == 1); // 守卫内只执行 1 次
}

TEST_CASE("D3: exposed label 与自身端口同名 ⇒ 硬错误", "[tlm_unit][json-assembly][layering]") {
    auto r = run_factory(json{
        {"modules",
         json::array(
             {json{{"name", "m"},
                   {"type", "ExposedProbe"},
                   {"outputs", json::array({json{{"internal", "x"}, {"external", "dup"}}})}}})},
        {"connections", json::array()},
    });
    INFO("stderr: " << r.stderr_text);
    REQUIRE_FALSE(r.ok);
    REQUIRE(r.stderr_text.find("与自身端口标签同名") != std::string::npos);
}

TEST_CASE("D3: exposed label 跨顶层重复 ⇒ 硬错误", "[tlm_unit][json-assembly][layering]") {
    auto r = run_factory(json{
        {"modules",
         json::array({
             json{{"name", "m1"},
                  {"type", "ExposedProbe"},
                  {"outputs", json::array({json{{"internal", "a"}, {"external", "E"}}})}},
             json{{"name", "m2"},
                  {"type", "ExposedProbe"},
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

// ── V22-7（ADR-X.22 D2/B-4）：失败路径**撤销本层 registerInstance** ──
//
// ⚠️ 判据落点：`src/core/module_factory.cc:2271`（Step 9 钩子 catch 块）
//    `ModuleGroup::eraseInstance(name)` —— 撤销发生在 **factory 存活期内**。
// ⚠️ 证据强度标注：「重跑成功」只证明**失败后无残留污染**（新 factory + 同一
//    配置 ⇒ 装配成功、钩子被调 1 次）；它**不直接**证明被测的 `eraseInstance`
//    生效 ⇒ 撤销的**直接**证据 = 下面的**存活期断言**（变异 M1 判红）。
//
// 变异：删 `src/core/module_factory.cc:2271` 的 `ModuleGroup::eraseInstance(name);`
//      ⇒ 本用例必红（存活期快照里仍有 `boom_unit`）。
TEST_CASE("V22-7: 钩子失败 ⇒ 撤销本层 registerInstance（存活期）⇒ 新 factory 重跑成功",
          "[tlm_unit][json-assembly][v22-7]") {
    const json cfg = json{
        {"modules", json::array({json{{"name", "boom_unit"}, {"type", "HookProbe"}}})},
        {"connections", json::array()},
    };

    // ── 失败路径：钩子抛异常 ⇒ 装配失败 ⇒ 本层 registerInstance 被撤销 ──
    g_hook_calls = 0;
    g_body_calls = 0;
    g_throw_on_hook = true;
    auto r = run_factory_live(cfg);
    INFO("stderr: " << r.stderr_text);
    REQUIRE_FALSE(r.ok);
    REQUIRE(r.stderr_text.find("on_assembled 失败") != std::string::npos);
    // 存活期断言：失败壳名**不在** ModuleGroup 注册表
    const auto& names = r.live_registered_names;
    REQUIRE(std::find(names.begin(), names.end(), "boom_unit") == names.end());

    // ── 重跑：同一份合法配置 + **新 factory** ⇒ 成功（零回归）──
    // ⚠️ 只证明「失败后无残留污染」；撤销的直接证据 = 上面的**存活期断言**。
    g_throw_on_hook = false;
    g_hook_calls = 0;
    g_body_calls = 0;
    auto r2 = run_factory(cfg);
    INFO("stderr: " << r2.stderr_text);
    REQUIRE(r2.ok);
    REQUIRE(g_hook_calls == 1);
    REQUIRE(g_body_calls == 1);
}

// ── U3 / D5：parent 链 / tick / reset（V22-15 / V22-16 / V22-23）──

TEST_CASE("D5: add_child 幂等（重复装配不重复 push）", "[tlm_unit][json-assembly][parent]") {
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
        {"modules",
         json::array({json{
             {"name", "shell"},
             {"type", "ShellUnitProbe"},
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

TEST_CASE("D5: 层次 reset 覆盖 plain SimObject leaf（非 SimModule）",
          "[tlm_unit][json-assembly][parent]") {
    // 回归 BLOCKER：Step 4.6 若只遍历 `module_instances` ⇒ plain-object leaf 不进 children_
    // ⇒ 层次 reset 跳过它（生产壳的 leaf = MemoryTLM，正是 plain SimObject 形态）。
    ensure_registered();
    EventQueue eq;
    ModuleFactory factory(&eq);
    json cfg{
        {"modules",
         json::array({json{
             {"name", "shell"},
             {"type", "ShellUnitProbe"},
             {"modules", json::array({json{{"name", "pleaf"}, {"type", "PlainObjectLeaf"}}})},
         }})},
        {"connections", json::array()},
    };
    REQUIRE(factory.instantiateAll(cfg));

    auto* shell = dynamic_cast<ShellUnitProbe*>(factory.getInstance("shell"));
    REQUIRE(shell != nullptr);
    auto* pleaf = dynamic_cast<PlainObjectLeaf*>(shell->getInternalInstance("pleaf"));
    REQUIRE(pleaf != nullptr);
    REQUIRE(pleaf->get_parent() == shell);

    REQUIRE(pleaf->reset_count == 0);
    shell->reset(ResetConfig(/*hier=*/true));
    REQUIRE(pleaf->reset_count == 1);
}

// ── U1 / D3(b)：父 inline `connections` 引用父自身 ⇒ 硬错误 ──

TEST_CASE("D3(b): 父 inline connections 引用父自身 ⇒ 硬错误",
          "[tlm_unit][json-assembly][layering]") {
    // 父的 inline `connections` 引用父自身的名字（此前查不到 ⇒ 静默丢弃）
    auto r = run_factory(json{
        {"modules",
         json::array({json{
             {"name", "shell"},
             {"type", "ShellUnitProbe"},
             {"modules", json::array({json{{"name", "leaf"}, {"type", "LeafUnitProbe"}}})},
             {"connections", json::array({json{{"src", "shell.pkt_out"}, {"dst", "leaf.req_in"}}})},
         }})},
        {"connections", json::array()},
    });
    INFO("stderr: " << r.stderr_text);
    REQUIRE_FALSE(r.ok);
    REQUIRE(r.stderr_text.find("父 inline connections 不得引用父自身") != std::string::npos);
}

TEST_CASE("D3(b): 子模块与父同名 ⇒ 不误伤（零误伤面）", "[tlm_unit][json-assembly][layering]") {
    // 父名 "shell"、子名也 "shell" ⇒ 端点 "shell.req_out" 指的是**子** ⇒ 不得判为引用父自身
    auto r = run_factory(json{
        {"modules",
         json::array({json{
             {"name", "shell"},
             {"type", "ShellUnitProbe"},
             {"modules", json::array({json{{"name", "shell"}, {"type", "LeafUnitProbe"}}})},
             {"connections",
              json::array({json{{"src", "shell.req_out"}, {"dst", "shell.req_in"}}})},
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
        {"modules",
         json::array({json{
             {"name", "shell"},
             {"type", "ShellUnitProbe"},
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
        {"modules",
         json::array({
             json{{"name", "s1"},
                  {"type", "ShellUnitProbe"},
                  {"modules", json::array({json{{"name", "dup"}, {"type", "LeafUnitProbe"}}})}},
             json{{"name", "s2"},
                  {"type", "ShellUnitProbe"},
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
        {"modules",
         json::array({
             json{{"name", "s1"},
                  {"type", "ShellUnitProbe"},
                  {"modules", json::array({json{{"name", "dup"}, {"type", "LeafUnitProbe"}}})}},
             json{{"name", "s2"},
                  {"type", "ShellUnitProbe"},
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
        {"modules",
         json::array({
             json{{"name", "shell"},
                  {"type", "PktShellUnit"},
                  {"modules", json::array({json{{"name", "leaf"}, {"type", "PktLeafUnit"}}})},
                  {"outputs",
                   json::array({json{{"internal", "leaf.pkt_out"}, {"external", "EO"}}})}},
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

// ── V22-14 正向（ADR-X.22 D3b）：壳钩子**先绑** → 外层**再引用**同一端口 ──
//
// ⚠️ 判据落点：`src/core/module_factory.cc:2019-2023` 的 `isBound()` 守卫
//    （位于 **Step 7c**「SimModule 暴露端口 ↔ 顶层 ChStream 端点」的
//    D7b TlmUnit Packet 分支内；块首 `src/core/module_factory.cc:1876`）。
// ⚠️ **层数要点**：单层**不可达** —— 1 层时外层 Step 7c 早于 Step 9（钩子），
//    钩子尚未绑定 ⇒ 走不到本守卫；≥2 层时内层工厂的 Step 9 在外层 Step 4.5 内
//    完成 ⇒ 钩子先绑 ⇒ 外层 Step 7c 见已绑定。
// ⚠️ **方向要点**：exposed 端点必须放 **dst 侧**（`peer.pkt_out → mid.E`）——
//    放 src 侧（`mid.E → peer`）时 `getInternalOutputPort("shell.pkt_in")` 解析为
//    nullptr（壳无下游同名端口）⇒ **先被「跨平面连接被拒」短路**，到不了本守卫。
// ⚠️ **深度要点**：exposed 内部路径深度须 = 1（`shell.pkt_in`）⇒ 深度 > 1 触发
//    单层上限硬错误（`src/core/module_factory.cc:1969`）。
//
// 变异（实测结论，⚠️ 两方向由**两道互补防线**兜住，**不是**同一守卫）：
//   · 删 `:2021` 的 `isBound()` 守卫 ⇒ **仅本正向用例红**（反向仍绿）；
//   · 关掉 `src/core/module_factory.cc:2252` 的 `SimplePort::s_bind_guard = true;`
//     ⇒ **仅反向用例红**（正向仍绿）—— 反向由 `include/core/simple_port.hh:101`
//     的作用域化 bind guard（`PortPair` ctor 抛错）兜住。
// ⇒ 任何一道失效都只暴露一个方向 ⇒ **两道都是承重的**。详见本 change 的
//    `openspec/changes/cpptlm-tlm-unit-assembly-v22-closeout/design.md` §1.3。
json v22_14_forward_topology(bool with_outer_conn) {
    // 第 3 层：leaf
    json leaf = json{{"name", "leaf"}, {"type", "PktLeafUnit"}};
    // 第 2 层：shell（其钩子把 leaf.pkt_out 内接到 shell.pkt_in ⇒ source=shell-hook）
    json shell =
        json{{"name", "shell"}, {"type", "PktShellUnit"}, {"modules", json::array({leaf})}};
    // 第 1 层：mid（暴露 shell 的 pkt_in；⚠️ 输入端口放 inputs）
    // ⚠️ **显式构造 + push_back**（⛔ 不用 `json::array({json{...}})` 嵌套 brace-init：
    //    该写法在前序已出现 `json::array({lvalue})` 后会命中 nlohmann 3.11.2 / GCC 的
    //    重载解析脆弱点 ⇒ 编译报「no matching function for call to basic_json」）。
    json exposed = json{{"internal", "shell.pkt_in"}, {"external", "E"}};
    json inputs = json::array();
    inputs.push_back(exposed);
    json mid = json{{"name", "mid"},
                    {"type", "PktShellUnit"},
                    {"modules", json::array({shell})},
                    {"inputs", inputs}};
    // 顶层对端（发起端）
    json peer = json{{"name", "peer"}, {"type", "PktLeafUnit"}};

    json conns = json::array();
    if (with_outer_conn) {
        conns.push_back(json{{"src", "peer.pkt_out"}, {"dst", "mid.E"}});
    }
    return json{
        {"modules", json::array({mid, peer})},
        {"connections", conns},
    };
}

TEST_CASE("V22-14: 正向冲突（壳钩子先绑 → 外层再引用同一端口）⇒ 硬错误 + source=shell-hook",
          "[tlm_unit][json-assembly][bind-source]") {
    auto r = run_factory(v22_14_forward_topology(true));
    INFO("stderr: " << r.stderr_text);
    REQUIRE_FALSE(r.ok);
    // 硬错误来自 `:2019-2023` 的 isBound 守卫（⛔ 非「跨平面连接被拒」）
    REQUIRE(r.stderr_text.find("TlmUnit Packet 端口已被绑定") != std::string::npos);
    // ⛔ 来源可判定：既有绑定来自**壳钩子** ⇒ 与反向用例的 source=outer-exposed 成对
    REQUIRE(r.stderr_text.find("source=shell-hook") != std::string::npos);

    // 零误伤对照：同一拓扑**去掉外层引用** ⇒ 钩子内接成功、装配通过
    auto r2 = run_factory(v22_14_forward_topology(false));
    INFO("stderr: " << r2.stderr_text);
    REQUIRE(r2.ok);
    REQUIRE(r2.stderr_text.find("source=") == std::string::npos);
}

// ── Task 10：B-6 禁令（可 grep）+ V22-20 冻结面 + AC-12 钩子 pair 入图 ──

// V22-20：`simulate_instantiate` 签名不变（锁源 = include/core/sim_module.hh）
// ⚠️ 变异：把返回类型改成 `bool` ⇒ 本 static_assert 编译必红（且 ≥9 个 override 同时失配）
static_assert(
    std::is_same_v<decltype(&SimModule::simulate_instantiate), void (SimModule::*)(const json&)>,
    "ADR-X.22 V22-20：simulate_instantiate 签名不得变（返回类型仍为 void）");

TEST_CASE("B-6: 『自建装配 + 基类 inline modules』禁令可 grep", "[tlm_unit][json-assembly][b6]") {
    std::ifstream f(std::string(CPPTLM_SOURCE_DIR) + "/include/core/tlm_unit.hh");
    REQUIRE(f.good());
    std::string text((std::istreambuf_iterator<char>(f)), std::istreambuf_iterator<char>());
    REQUIRE(text.find("B-6 禁令") != std::string::npos);
    REQUIRE(text.find("instantiateAll") != std::string::npos);
    // ⛔ 禁的是「两者同时用」⇒ 文档须写明**不得一刀切**拒绝 inline modules
    REQUIRE(text.find("一刀切") != std::string::npos);
}

TEST_CASE("AC-12: 钩子所建 pair 已入图 ⇒ 壳内成环被检出", "[tlm_unit][json-assembly][ac12]") {
    // 壳钩子建 leaf→shell 与 shell→leaf 两条接线（成环）⇒ 若 pair 已入图 ⇒ 检出
    // 变异：壳不移交 pair（不调 collectExternalPairs）⇒ 图里没有该环 ⇒ 必红
    auto r = run_factory(json{
        {"modules", json::array({json{
                        {"name", "shell"},
                        {"type", "CycleShellUnit"},
                        {"modules", json::array({json{{"name", "leaf"}, {"type", "PktLeafUnit"}}})},
                    }})},
        {"connections", json::array()},
    });
    INFO("stderr: " << r.stderr_text);
    REQUIRE_FALSE(r.ok);
    REQUIRE(r.stderr_text.find("装配期检测到环") != std::string::npos);
}

// ── Task 1（D1 端口声明 · AC-1 / AC-2）──

TEST_CASE("AC-1: 有 params / 无 params 的端口注册结果相同",
          "[tlm_unit][json-assembly][port-decl]") {
    // ⚠️ AC-3：`ensure_registered()` 必须在本用例内显式调用 —— 否则 `[port-decl]`
    //    **单跑**时 `ParamLeafUnit` 类型未注册 ⇒ 装配失败 ⇒ 「只在套件内绿」。
    ensure_registered();
    // 夹具类型临时准入（`register_param_admitted` 自述「仅测试夹具…使用」）
    cpptlm::register_param_admitted("ParamLeafUnit");

    // 探针：装配结果 + 端口集合（标签集合用「下游端口数 + 关键端口是否存在」表达）
    auto probe = [](const json& cfg) {
        EventQueue eq;
        ModuleFactory factory(&eq);
        const bool ok = factory.instantiateAll(cfg);
        std::string out = ok ? "ok" : "fail";
        auto* inst = factory.getInstance("leaf");
        if (inst) {
            auto& pm = inst->getPortManager();
            out += "/" + std::to_string(pm.getDownstreamPorts().size());
            out += (pm.getDownstreamPort("pkt_out") ? "/pkt_out" : "/no-pkt_out");
        }
        return out;
    };

    json cfg_with = {
        {"modules",
         json::array(
             {json{{"name", "leaf"}, {"type", "ParamLeafUnit"}, {"params", json{{"count", 7}}}}})},
        {"connections", json::array()},
    };
    json cfg_without = {
        {"modules", json::array({json{{"name", "leaf"}, {"type", "ParamLeafUnit"}}})},
        {"connections", json::array()},
    };
    REQUIRE(probe(cfg_with) == probe(cfg_without));
    REQUIRE(probe(cfg_with).find("/pkt_out") != std::string::npos);
}

TEST_CASE("AC-2: 纯数字端口标签 ⇒ 硬错误（⛔ 不作 ChStream 端口索引）",
          "[tlm_unit][json-assembly][port-decl]") {
    auto r = run_factory(json{
        {"modules", json::array({
                        json{{"name", "leaf"}, {"type", "PktLeafUnit"}},
                        json{{"name", "peer"}, {"type", "PktPeerUnit"}},
                    })},
        {"connections", json::array({json{{"src", "leaf.0"}, {"dst", "peer.pkt_in"}}})},
    });
    INFO("stderr: " << r.stderr_text);
    REQUIRE_FALSE(r.ok);
    REQUIRE(r.stderr_text.find("纯数字") != std::string::npos);
}

// ── Task 4（D4 端点判定顺序 · AC-6）──

TEST_CASE("AC-6: D4 判定顺序 —— TlmUnit 自身端口优先于 exposed 路径",
          "[tlm_unit][json-assembly][classification]") {
    // 「leaf」声明过 exposed（EO）**且**有自己的 Packet 端口 pkt_out：
    //   旧顺序（③ exposed 先判）⇒ findInternalPath("pkt_out") 落空 ⇒ 硬错误①；
    //   新顺序（② 自身端口先判）⇒ 命中自身端口 ⇒ 装配成功。
    // 对端走 exposed 路径（shell.EO2）⇒ 该连接**不会**在 Step 6 被消费 ⇒ 必到 Step 7c
    // ⇒ 判定的正是 `classify_endpoint` 的顺序。
    auto r = run_factory(json{
        {"modules",
         json::array({
             json{
                 {"name", "leaf"},
                 {"type", "PktLeafUnit"},
                 {"modules", json::array({json{{"name", "sub"}, {"type", "PktLeafUnit"}}})},
                 {"outputs", json::array({json{{"internal", "sub.pkt_out"}, {"external", "EO"}}})}},
             json{{"name", "shell"},
                  {"type", "ExposeShellUnit"},
                  {"modules", json::array({json{{"name", "leaf2"}, {"type", "PktLeafUnit"}}})},
                  // ⚠️ dst 侧的 exposed 解析走 `getInternalInputPort` ⇒ 必须指向**目标端口**
                  {"outputs",
                   json::array({json{{"internal", "leaf2.pkt_in"}, {"external", "EO2"}}})}},
             json{{"name", "peer"}, {"type", "PktPeerUnit"}},
         })},
        {"connections", json::array({json{{"src", "leaf.pkt_out"}, {"dst", "shell.EO2"}}})},
    });
    INFO("stderr: " << r.stderr_text);
    REQUIRE(r.ok);
}

// ── Task 11 / AC-14：生产 TlmUnit 壳（可用物）──

namespace {

    /// 构造一笔合法的外部请求包（带 TxnBlock；payload_type 必须已注册）
    Packet* make_external_request(const tlm_unit::TxnBlock& block) {
        Packet* pkt = PacketPool::get().acquire();
        pkt->type = PKT_REQ;
        pkt->cmd = CMD_WRITE;
        pkt->payload->set_data_length(8);
        tlm_unit::replace_txn_block(*pkt->payload, block);
        return pkt;
    }

} // namespace

TEST_CASE("AC-14: 生产壳示例拓扑可装配 + 类型已注册", "[tlm_unit][json-assembly][ac14]") {
    ensure_registered();
    std::ifstream f(std::string(CPPTLM_SOURCE_DIR) + "/configs/tlm_unit_packet_shell.json");
    REQUIRE(f.good());
    json cfg = json::parse(f);

    EventQueue eq;
    ModuleFactory factory(&eq);
    REQUIRE(factory.instantiateAll(cfg));

    auto* shell = dynamic_cast<TlmUnitPacketShell*>(factory.getInstance("shell"));
    REQUIRE(shell != nullptr);
    // 生产壳的类型名不得含 `poc` 子串（ADR-X.22 V22-17）
    REQUIRE(shell->get_module_type().find("poc") == std::string::npos);
    // 类型已进 ModuleFactory 注册表（`--list-types` 的同一真源）
    // ⚠️ 必须绑定到局部变量：`getRegisteredTypes()` 返回**临时** vector ⇒
    //    对两次调用的结果取 begin/end 会得到**不同容器**的迭代器（UB ⇒ 假阴性）
    const std::vector<std::string> registered_types = ModuleFactory::getRegisteredTypes();
    const bool registered =
        std::any_of(registered_types.begin(), registered_types.end(),
                    [](const std::string& t) { return t == "TlmUnitPacketShell"; });
    REQUIRE(registered);
}

TEST_CASE("AC-14: 生产壳的 ChStream leaf 候选数 0 ⇒ 硬错误（⛔ 不得静默成功）",
          "[tlm_unit][json-assembly][ac14]") {
    ensure_registered();
    // 壳内只有**非 ChStream** 的 plain object ⇒ 候选数 0
    // ⛔ 变异：还原「静默跳过 ⇒ 0 pair 且装配报成功」⇒ 本用例必红
    auto r = run_factory(json{
        {"modules",
         json::array({json{
             {"name", "shell"},
             {"type", "TlmUnitPacketShell"},
             {"modules", json::array({json{{"name", "pleaf"}, {"type", "PlainObjectLeaf"}}})},
         }})},
        {"connections", json::array()},
    });
    INFO("stderr: " << r.stderr_text);
    REQUIRE_FALSE(r.ok);
    REQUIRE(r.stderr_text.find("TlmUnitPacketShell") != std::string::npos);
    REQUIRE(r.stderr_text.find("恰好 1 个 ChStream leaf") != std::string::npos);
    REQUIRE(r.stderr_text.find("实际 0 个") != std::string::npos);
}

TEST_CASE("AC-14: 生产壳的 ChStream leaf 候选数 ≥2 ⇒ 硬错误（⛔ 取首个即不可复现）",
          "[tlm_unit][json-assembly][ac14]") {
    ensure_registered();
    // 两个 ChStream leaf（MemoryTLM）⇒ 候选数 2
    // ⛔ 变异：还原「取首个候选」（unordered_map 迭代序不确定）⇒ 本用例必红
    auto r = run_factory(json{
        {"modules", json::array({json{
                        {"name", "shell"},
                        {"type", "TlmUnitPacketShell"},
                        {"modules", json::array({
                                        json{{"name", "mem0"},
                                             {"type", "MemoryTLM"},
                                             {"params", json{{"capacity_gb", 1}}}},
                                        json{{"name", "mem1"},
                                             {"type", "MemoryTLM"},
                                             {"params", json{{"capacity_gb", 1}}}},
                                    })},
                    }})},
        {"connections", json::array()},
    });
    INFO("stderr: " << r.stderr_text);
    REQUIRE_FALSE(r.ok);
    REQUIRE(r.stderr_text.find("恰好 1 个 ChStream leaf") != std::string::npos);
    REQUIRE(r.stderr_text.find("实际 2 个") != std::string::npos);
    // 候选名须列出（诊断可定位；⛔ 顺序不保证 ⇒ 不做顺序断言）
    REQUIRE(r.stderr_text.find("mem0") != std::string::npos);
    REQUIRE(r.stderr_text.find("mem1") != std::string::npos);
}

TEST_CASE("AC-14: 生产壳 Packet 往返 1 笔（TxnBlock 8 字段相等）",
          "[tlm_unit][json-assembly][ac14]") {
    ensure_registered();
    std::ifstream f(std::string(CPPTLM_SOURCE_DIR) + "/configs/tlm_unit_packet_shell.json");
    REQUIRE(f.good());
    json cfg = json::parse(f);

    EventQueue eq;
    ModuleFactory factory(&eq);
    REQUIRE(factory.instantiateAll(cfg));
    auto* shell = dynamic_cast<TlmUnitPacketShell*>(factory.getInstance("shell"));
    REQUIRE(shell != nullptr);

    // 外部对端：两个 Initiator（一发请求 / 一收响应）—— 与 PoC 的 ext_req_out/ext_resp_out 同构
    cpptlm::TlmUnitPacketPortInitiator peer_req_out("peer.req_out", &eq, nullptr, "peer",
                                                    cpptlm::PacketDirection::Request);
    cpptlm::TlmUnitPacketPortInitiator peer_rsp_in("peer.rsp_in", &eq, nullptr, "peer",
                                                   cpptlm::PacketDirection::Response);
    auto pair1 = std::make_unique<PortPair>(&peer_req_out, shell->externalRequestIn());
    auto pair2 = std::make_unique<PortPair>(shell->externalResponseOut(), &peer_rsp_in);

    // 请求身份（payload_type 已在壳构造期注册 ⇒ 边界校验放行）
    tlm_unit::TxnBlock block{};
    block.handle = 4242;
    block.parent = 0;
    block.sibling_index = 0;
    block.sibling_total = 1;
    block.completion = 0;
    block.type_id = TlmUnitPacketShell::payload_type_id();
    block.len = 8;
    block.flags = 0;

    REQUIRE(shell->submitExternalRequest(make_external_request(block)));

    // 跑若干拍：壳转发 → leaf 处理 → 壳回外部响应（leaf 延迟可达数百拍）
    for (int i = 0; i < 600 && !peer_rsp_in.hasResponse(); ++i) {
        shell->tick();
    }
    REQUIRE(peer_rsp_in.hasResponse());
    Packet* rsp = peer_rsp_in.drainResponse();
    REQUIRE(rsp != nullptr);

    // TxnBlock 8 字段逐一相等（壳强制覆写身份 ⇒ 叶子漏写无害）
    const tlm_unit::TxnBlock got = tlm_unit::get_txn_block(*rsp->payload);
    REQUIRE(got.handle == block.handle);
    REQUIRE(got.parent == block.parent);
    REQUIRE(got.sibling_index == block.sibling_index);
    REQUIRE(got.sibling_total == block.sibling_total);
    REQUIRE(got.completion == block.completion);
    REQUIRE(got.type_id == block.type_id);
    REQUIRE(got.len == block.len);
    REQUIRE(got.flags == block.flags);

    // 所有权已随 drainResponse 移交调用方 ⇒ 用例结束前释放（⛔ 测试层泄漏）
    PacketPool::get().release(rsp);
}

// ═══════════════════════════════════════════════════════════════════════════
// change `cpptlm-tlm-unit-v22-evidence-backfill` —— V22-2 / V22-10 / V22-23 取证
//   判据真源 = `docs/adr/ADR-X.22-tlm-unit-assembly-surface-contract.md` 的
//   V22-2（未准入夹具）/ V22-10（L3 + L2+外层 同一 link 双写）/ V22-23（去 set_host）
//   ⛔ 零实现改动：本段只加**测试**。
// ═══════════════════════════════════════════════════════════════════════════
namespace {

    /// V22-2 夹具：**未准入**的 TlmUnit 派生类（端口集**不依赖配置** ⇒ 不必准入）。
    /// ⚠️ ⛔ **不得**放进 `ensure_registered()` —— 否则任何先跑的用例都会把它变「已准入」
    ///    ⇒ 判据要求的「未准入」拓扑又变成「两份都准入」（= critic 轮 1 BLOCKER B1 的同型）。
    ///    ⇒ 本类只由 `ensure_v22_2_registered()`（本用例专用的注册器）登记。
    class UnadmittedLeafUnit : public TlmUnit {
    public:
        explicit UnadmittedLeafUnit(const std::string& n, EventQueue* eq) : TlmUnit(n, eq) {
            pkt_out_ = std::make_unique<cpptlm::TlmUnitPacketPortInitiator>(
                n + ".pkt_out", eq, this, n, cpptlm::PacketDirection::Request);
            pkt_in_ = std::make_unique<cpptlm::TlmUnitPacketPortTarget>(n + ".pkt_in", eq, this, n);
            getPortManager().mirrorExistingDownstreamPort("pkt_out", pkt_out_.get());
            getPortManager().mirrorExistingUpstreamPort("pkt_in", pkt_in_.get());
        }
        std::string get_module_type() const override {
            return "UnadmittedLeafUnit";
        }

    private:
        std::unique_ptr<cpptlm::TlmUnitPacketPortInitiator> pkt_out_;
        std::unique_ptr<cpptlm::TlmUnitPacketPortTarget> pkt_in_;
    };

    /// V22-2 的**专用**注册器（⛔ 不并入 `ensure_registered()`，理由见上）。
    /// ⚠️ 只登记**类型**（`registerModule`）⇒ 与「参数准入」（`register_param_admitted`）无关
    ///    ⇒ 本夹具始终保持**未准入**。
    void ensure_v22_2_registered() {
        static bool once = false;
        if (once)
            return;
        ModuleFactory::registerModule<UnadmittedLeafUnit>("UnadmittedLeafUnit");
        once = true;
    }

    /// V22-2 探针：装配一份拓扑 ⇒ 返回「ok|端口数|关键端口存在」的可比字符串。
    /// ⚠️ 用例内必须先断言 `is_param_admitted("UnadmittedLeafUnit") == false`（反恒真自证）。
    std::string v22_2_port_probe(bool with_params) {
        EventQueue eq;
        ModuleFactory factory(&eq);
        json entry = json{{"name", "leaf"}, {"type", "UnadmittedLeafUnit"}};
        if (with_params)
            entry["params"] = json{{"count", 7}};
        json cfg{{"modules", json::array({entry})}, {"connections", json::array()}};
        const bool ok = factory.instantiateAll(cfg);
        std::string out = ok ? "ok" : "fail";
        auto* inst = factory.getInstance("leaf");
        if (inst) {
            auto& pm = inst->getPortManager();
            out += "/" + std::to_string(pm.getDownstreamPorts().size());
            out += (pm.getDownstreamPort("pkt_out") ? "/pkt_out" : "/no-pkt_out");
        }
        return out;
    }

    /// V22-10（Packet 平面）拓扑：**同一 link** 同时走 L3（inline `connections`）与
    /// L2 + 外层 `connections`。
    /// ⚠️ exposed 内部路径深度必须 = 1（`mid.pkt_out`）⇒ 深度 > 1 会先撞单层上限硬错误
    ///    （`src/core/module_factory.cc:1969`）⇒ 那不是目标守卫。
    json v22_10_packet_topology() {
        json mid = json{{"name", "mid"}, {"type", "PktLeafUnit"}};
        json peer2 = json{{"name", "peer2"}, {"type", "PktPeerUnit"}};
        json outer = json{
            {"name", "outer"},
            {"type", "PktShellUnit"},
            {"modules", json::array({mid, peer2})},
            // L3：outer 的 inline `connections`（其子命名空间内 mid↔peer2）
            {"connections", json::array({json{{"src", "mid.pkt_out"}, {"dst", "peer2.pkt_in"}}})},
            // L2：outer 暴露**直接子** mid 的端口（深度 1）
            {"outputs", json::array({json{{"internal", "mid.pkt_out"}, {"external", "MO"}}})}};
        json peer = json{{"name", "peer"}, {"type", "PktPeerUnit"}};
        return json{
            {"modules", json::array({outer, peer})},
            // 外层 `connections`：引用**同一 link** 的一端 ⇒ 应触发 Step 7c 的 isBound 守卫
            {"connections", json::array({json{{"src", "outer.MO"}, {"dst", "peer.pkt_in"}}})},
        };
    }

    /// V22-10（通用 ChStream 平面）拓扑：同构，但端点用 ChStream 端口。
    /// ⚠️ 外层对端**必须用数字索引**（`peer.1` = 其 `req_in`；L4）⇒ 用 `peer.req_in[0]`
    ///    会被「不是数字索引」提前拒绝（`src/core/module_factory.cc` 的 exposed 校验）。
    json v22_10_generic_topology() {
        json box = json{{"name", "box"},
                        {"type", "RouterTLM"},
                        {"params", {{"node_x", 1}, {"node_y", 0}, {"mesh_x", 2}, {"mesh_y", 2}}}};
        json peer2 = json{{"name", "peer2"},
                          {"type", "RouterTLM"},
                          {"params", {{"node_x", 3}, {"node_y", 0}, {"mesh_x", 4}, {"mesh_y", 4}}}};
        json outer = json{
            {"name", "outer"},
            {"type", "ProbeChContainer"},
            {"modules", json::array({box, peer2})},
            {"connections",
             json::array({json{{"src", "box.req_out[0]"}, {"dst", "peer2.req_in[0]"}}})},
            {"outputs", json::array({json{{"internal", "box.req_out[0]"}, {"external", "BO"}}})}};
        json peer = json{{"name", "peer"},
                         {"type", "RouterTLM"},
                         {"params", {{"node_x", 5}, {"node_y", 0}, {"mesh_x", 6}, {"mesh_y", 6}}}};
        return json{
            {"modules", json::array({outer, peer})},
            {"connections", json::array({json{{"src", "outer.BO"}, {"dst", "peer.1"}}})},
        };
    }

    /// V22-10 通用平面的容器夹具（SimModule，只用基类内联 `modules` 能力）。
    class ProbeChContainer : public SimModule {
    public:
        explicit ProbeChContainer(const std::string& n, EventQueue* eq) : SimModule(n, eq) {
        }
        std::string get_module_type() const override {
            return "ProbeChContainer";
        }
    };

} // namespace

// ── V22-10（D3 禁令①）：同一 link 同时走 L3 与 L2 + 外层 `connections` ⇒ 硬错误 ──
//
// ⚠️ 断言**具体守卫文案**（⛔ 不仅 `!ok`）⇒ 排除「因 `processed_connections` 去重旁路
//    （`src/core/module_factory.cc:1246` 命中即 `DPRINTF` 跳过、**不** Error）而假绿」；
//    同时断言 `src_full -> dst_full` 与既有绑定的来源（`source=inner-assembly` ⇒ 既有
//    绑定来自 L3 inline `connections`）。
// 变异（各自守卫**分别**变异 ⇒ 每次只红一个平面 ⇒ 证明两个平面的承重守卫独立）：
//   · 删 `src/core/module_factory.cc:2021` 的 `isBound()` 守卫 ⇒ **仅 Packet 平面用例红**；
//   · 关 `src/core/module_factory.cc:2170`（**Step 7c 暴露端口路径**）的 isBound 守卫
//     ⇒ **仅通用平面用例红**（实测：装配**静默成功**、stderr 为空 ⇒ 该守卫是唯一防线）。
//     ⚠️ 实测更正：通用平面的承重守卫**不是** B-9（`:1250-1262`）—— 关掉 B-9 后本用例
//     仍绿（暴露端口路径在 B-9 之前就已建立绑定并走自己的守卫）⇒ B-9 对 L3+exposed
//     双写不承重（B-9 的承重面见 EXP-3 等 `[simmodule][exposed]` 用例）。
TEST_CASE("V22-10: 同一 link 同时走 L3 与 L2+外层 ⇒ 硬错误（Packet 平面）",
          "[tlm_unit][json-assembly][v22-10]") {
    auto r = run_factory(v22_10_packet_topology());
    INFO("stderr: " << r.stderr_text);
    REQUIRE_FALSE(r.ok);
    // Step 7c D7b 的 isBound 守卫（`src/core/module_factory.cc:2019-2023`）
    REQUIRE(r.stderr_text.find("TlmUnit Packet 端口已被绑定") != std::string::npos);
    // 既有绑定来自 L3 inline `connections`（内层 factory ⇒ source=inner-assembly）
    REQUIRE(r.stderr_text.find("source=inner-assembly") != std::string::npos);
    // src_full -> dst_full（证明是**外层**连接撞上既有绑定）
    REQUIRE(r.stderr_text.find("outer.MO -> peer.pkt_in") != std::string::npos);
}

TEST_CASE("V22-10: 同一 link 同时走 L3 与 L2+外层 ⇒ 硬错误（通用 ChStream 平面）",
          "[tlm_unit][json-assembly][v22-10]") {
    ModuleFactory::registerModule<ProbeChContainer>("ProbeChContainer");
    auto r = run_factory(v22_10_generic_topology());
    INFO("stderr: " << r.stderr_text);
    REQUIRE_FALSE(r.ok);
    // Step 7c 暴露端口路径的 isBound 守卫（`src/core/module_factory.cc:2170-2174`）
    // ⚠️ 实测：关掉 B-9（`:1250-1262`）本用例仍绿 ⇒ B-9 不是本场景的承重守卫。
    REQUIRE(r.stderr_text.find("端口已被绑定，拒绝静默覆盖既有 PortPair") != std::string::npos);
    REQUIRE(r.stderr_text.find("source=inner-assembly") != std::string::npos);
    REQUIRE(r.stderr_text.find("outer.BO -> peer.1") != std::string::npos);
}

// ── V22-2（D1）：未准入夹具在「无 params」拓扑下端口仍存在 ──
//
// ⚠️ 反恒真自证：`register_param_admitted` 是**进程级静态** ⇒ 本夹具可能被同文件其它用例
//    提前准入 ⇒ 用例内必须**断言它确实未准入**，否则「两份都准入」的历史坑会复发。
// 变异：把 `UnadmittedLeafUnit` 的 `mirrorExisting*` 两行移入 `set_config`
//      ⇒ **仅**「未准入 + 无 params」分支红（「未准入 + 有 params」仍绿 ⇒ `set_config` 被调用）
//      ⇒ 证明两份拓扑的差异确由**准入态**驱动。
TEST_CASE("V22-2: 未准入夹具在无 params 拓扑下端口仍存在（变异：注册移入 set_config ⇒ 必红）",
          "[tlm_unit][json-assembly][v22-2]") {
    ensure_v22_2_registered();
    // 反恒真自证：本夹具**确实未准入**
    REQUIRE_FALSE(cpptlm::is_param_admitted("UnadmittedLeafUnit"));
    // 「有 params」与「无 params」两份拓扑 ⇒ 端口注册结果**相同**
    REQUIRE(v22_2_port_probe(/*with_params=*/true) == v22_2_port_probe(/*with_params=*/false));
    // 「无 params」那份的端口**存在**（未准入 ⇒ `set_config` 被跳过 ⇒ 端口仍由构造期注册）
    REQUIRE(v22_2_port_probe(/*with_params=*/false).find("/pkt_out") != std::string::npos);
}

// ── V22-23（D5 ⭐）：parent 链落地 ⇒ unitName 全路径 + 层次 reset 递归到 leaf ──
//
// ⚠️ **变异载体**：「去掉 `set_host`」⇒ **必红**。可观测断言（下述 3 条，缺一即变异不红）：
//   ① `leaf->get_parent() == shell`      ← 父链未落地 ⇒ 红
//   ② `leaf->unitName() == "shell.leaf"`  ← 父链未落地 ⇒ 退化为 "leaf" ⇒ 红
//   ③ `shell->reset(hier=true)` ⇒ `leaf->reset_count == 1` ← 叶不进父的 `children_`
//      ⇒ 层次 reset 不递归 ⇒ 红
// 变异点 = `include/core/sim_module.hh:81`（`internal_factory->set_host(this)`）
//   ⇒ 移除后内层 factory 的 `host_ == nullptr`
//      ⇒ `src/core/module_factory.cc:650-653` 不再 `host_->add_child(...)`
//      ⇒ 上面 3 条全红。
// ⚠️ 与既有 `[parent]` 用例的关系：本用例是**专门**的变异载体（判据点名 + 变异点写死），
//    既有用例覆盖行为本身（不重复其断言职责）。
TEST_CASE("V22-23: 变异去掉 set_host ⇒ 父链 / unitName / 层次 reset 必红",
          "[tlm_unit][json-assembly][v22-23]") {
    ensure_registered();
    EventQueue eq;
    ModuleFactory factory(&eq);
    json cfg{
        {"modules",
         json::array({json{
             {"name", "shell"},
             {"type", "ShellUnitProbe"},
             {"modules", json::array({json{{"name", "leaf"}, {"type", "LeafUnitProbe"}}})},
         }})},
        {"connections", json::array()},
    };
    REQUIRE(factory.instantiateAll(cfg));

    auto* shell = dynamic_cast<ShellUnitProbe*>(factory.getInstance("shell"));
    REQUIRE(shell != nullptr);
    auto* leaf = dynamic_cast<LeafUnitProbe*>(shell->getInternalInstance("leaf"));
    REQUIRE(leaf != nullptr);

    // ⚠️ 三条可观测断言用 `CHECK`（非 `REQUIRE`）⇒ 变异后**三条都执行并各自报红**
    //    （`REQUIRE` 在首条失败即中止用例 ⇒ 只能看到 ① ⇒ 证据弱）。
    // ① 父链落地（变异 ⇒ nullptr）
    CHECK(leaf->get_parent() == shell);
    CHECK(shell->get_children().size() == 1);
    // ② unitName 含父链全路径（变异 ⇒ 退化为 "leaf"）
    CHECK(leaf->unitName() == "shell.leaf");
    // ③ 层次 reset 递归到 leaf 且不双复位（变异 ⇒ 叶不在 children_ ⇒ reset_count 仍 0）
    CHECK(leaf->reset_count == 0);
    shell->reset(ResetConfig(/*hier=*/true));
    CHECK(leaf->reset_count == 1);
}

// ═══════════════════════════════════════════════════════════════════════════
// change `cpptlm-tlm-unit-b7-ambiguity-implementation` —— 候选集 K1+T1 判别用例
//   判据真源 = `docs/adr/ADR-X.22-tlm-unit-assembly-surface-contract.md` 的
//   2026-12-11 候选集口径裁定 SU「裁决六」的 T1~T15。
//   ⚠️ 全部断言**专属错误消息**（⛔ 不断言 `ok == false` 即可）⇒ 排除「任何硬错误都算通过」的假绿。
//   ⚠️ tag 用 `[b7-ambiguity]`（⛔ 不混入 `[v22-10]`）⇒ 保持既有证据的过滤口径不变。
// ═══════════════════════════════════════════════════════════════════════════
namespace {

    /// T1/T2 拓扑：两壳各含**同名模块** `m`，其内各有同名 leaf `dup`。
    /// ⚠️ 同名模块 ⇒ 其子树在**修复前**被 `collect()` 剪掉 ⇒ `dup` 不入候选集 ⇒ 不报错。
    json b7_nested_same_module_topology(int depth, bool with_group_link = true) {
        auto leaf_of = [&](const std::string& n) {
            return json{{"name", n}, {"type", "PktLeafUnit"}};
        };
        // 由内向外构壳：depth 层同名模块 `m`（+ 最内层 leaf `dup`）
        json inner = leaf_of("dup");
        for (int i = 0; i < depth; ++i) {
            inner =
                json{{"name", "m"}, {"type", "PktShellUnit"}, {"modules", json::array({inner})}};
        }
        json s1 = json{{"name", "s1"}, {"type", "PktShellUnit"}, {"modules", json::array({inner})}};
        json s2 = json{{"name", "s2"}, {"type", "PktShellUnit"}, {"modules", json::array({inner})}};
        json peer = json{{"name", "peer"}, {"type", "PktPeerUnit"}};
        // ⚠️ `with_group_link == false` ⇒ **不含** group: 连接 ⇒ 装配**成功** ⇒ 供结构断言用
        //    （行为断言用的形态必然装配失败 ⇒ 失败路径上 `instances` 未填充 ⇒ 取不到对象链）。
        if (!with_group_link) {
            return json{
                {"groups", json{{"dups", json::array({"dup"})}}},
                {"modules", json::array({s1, s2, peer})},
                {"connections", json::array()},
            };
        }
        return json{
            {"groups", json{{"dups", json::array({"dup"})}}},
            {"modules", json::array({s1, s2, peer})},
            {"connections", json::array({json{{"src", "group:dups"}, {"dst", "peer.pkt_in"}}})},
        };
    }

    /// T3 拓扑：**同一子树根**下的两个分支各含同名模块 `m`；`y` **只**存在于「旧实现会剪掉的那一次
    /// 同名模块」的子树内；另一顶层含 `y`。
    /// ⚠️ 判别力：修复前 `m`（同来源）被剪 ⇒ `y` 只被收集一次（另一顶层）⇒ 单一来源 ⇒ 不歧义 ⇒
    /// 不报错；
    ///    修复后同名不剪枝 ⇒ `y` 出现于两个来源 ⇒ 歧义 ⇒ 硬错误。
    json b7_same_root_two_branches_topology() {
        json b0 = json{
            {"name", "b0"},
            {"type", "PktShellUnit"},
            {"modules",
             json::array({json{
                 {"name", "m"},
                 {"type", "PktShellUnit"},
                 {"modules", json::array({json{{"name", "x0"}, {"type", "PktLeafUnit"}}})}}})}};
        json b1 =
            json{{"name", "b1"},
                 {"type", "PktShellUnit"},
                 {"modules",
                  json::array({json{
                      {"name", "m"},
                      {"type", "PktShellUnit"},
                      {"modules", json::array({json{{"name", "y"}, {"type", "PktLeafUnit"}}})}}})}};
        json root =
            json{{"name", "root"}, {"type", "PktShellUnit"}, {"modules", json::array({b0, b1})}};
        // ⚠️ dst 端**必须非 TlmUnit**（ADR-X.22 2026-12-12 SU「6.1」实施约束）：
        //    dst 若命中 TlmUnit Packet 端口 ⇒ 跨平面硬错误先发生 ⇒ `r.ok == true` 永不可满足
        //    ⇒ 改 dst 端点，⛔ 不得删 `r.ok` 断言。
        json peer =
            json{{"name", "peer"},
                 {"type", "RouterTLM"},
                 {"params", json{{"node_x", 5}, {"node_y", 0}, {"mesh_x", 6}, {"mesh_y", 6}}}};
        // ⚠️ **正控形态**：⛔ 不得再放「另一来源的同名实例」（否则该名跨来源 ⇒ 歧义 ⇒ 命中专属消息
        //    ⇒ 与「同 root 同名兄弟不构成歧义」的断言直接矛盾）。
        //    ⇒ group 引用的是**同名模块自身** `m`（两个 m 的来源都是 `root` ⇒ 同来源 ⇒ 不歧义）。
        return json{
            {"groups", json{{"ms", json::array({"m"})}}},
            {"modules", json::array({root, peer})},
            {"connections", json::array({json{{"src", "group:ms"}, {"dst", "peer.1"}}})},
        };
    }

    /// T9 拓扑：`group:` 的成员是 **dotted** 形式（`dup.pkt_out`）。
    /// ⚠️ 修复前：命中判定按**完整字符串**比较 ⇒ `dup.pkt_out` ≠ `dup` ⇒ 漏判；
    ///    修复后：按**实例名部分**比较 ⇒ 命中 ⇒ 硬错误（**新增语义**）。
    json b7_dotted_group_member_topology() {
        json s1 = json{
            {"name", "s1"},
            {"type", "PktShellUnit"},
            {"modules",
             json::array({json{
                 {"name", "m"},
                 {"type", "PktShellUnit"},
                 {"modules", json::array({json{{"name", "dup"}, {"type", "PktLeafUnit"}}})}}})}};
        json s2 = json{
            {"name", "s2"},
            {"type", "PktShellUnit"},
            {"modules",
             json::array({json{
                 {"name", "m"},
                 {"type", "PktShellUnit"},
                 {"modules", json::array({json{{"name", "dup"}, {"type", "PktLeafUnit"}}})}}})}};
        json peer = json{{"name", "peer"}, {"type", "PktPeerUnit"}};
        return json{
            {"groups", json{{"dups", json::array({"dup.pkt_out"})}}},
            {"modules", json::array({s1, s2, peer})},
            {"connections", json::array({json{{"src", "group:dups"}, {"dst", "peer.pkt_in"}}})},
        };
    }

} // namespace

// ── T1：两壳各含同名模块 `m`，其内各有同名 leaf `dup` ⇒ 硬错误 ──
//
// ⚠️ 判别力：修复前 `collect()` 遇同名模块即 `continue` ⇒ `dup` 不入候选集 ⇒ 装配**成功**
//    ⇒ 本用例**红**；修复后 `dup` 出现于两个来源 ⇒ 歧义 ⇒ 硬错误 ⇒ **绿**。
TEST_CASE("B7 T1: 同名模块的子树内同名 leaf 命中 group: ⇒ 硬错误（专属消息 + 名字）",
          "[tlm_unit][json-assembly][b7-ambiguity]") {
    auto r = run_factory(b7_nested_same_module_topology(1));
    INFO("stderr: " << r.stderr_text);
    REQUIRE_FALSE(r.ok);
    REQUIRE(r.stderr_text.find("命中跨层同名实例") != std::string::npos);
    REQUIRE(r.stderr_text.find("'dup'") != std::string::npos);
}

// ── T2：同 T1 但**三层**嵌套（同名模块 → 同名模块 → leaf）⇒ 覆盖到 leaf ──
TEST_CASE("B7 T2: 三层嵌套同名模块 ⇒ group: 命中深层同名 leaf ⇒ 硬错误",
          "[tlm_unit][json-assembly][b7-ambiguity]") {
    // ⚠️ **结构有效性断言**（ADR-X.22 2026-12-12 SU「6.5 交办①」）：三层必须**真的建出三层**
    //    ⇒ 逐侧确认「外层 `m` 是 SimModule → 其内部另有**同名** `m` → 最内部存在 `dup`」
    //    且为**不同对象**。⛔ 不得以 `owner_of` 推断层数（它是「名字 → 单一来源」map，
    //    第二个同名 `m` 本就不产生新键 ⇒ 无该键**不能**推出第二层不存在）。
    {
        // ⚠️ **必须**先注册类型：本块直接调 `instantiateAll`（不经 `run_factory`）
        //    ⇒ 漏了 `ensure_registered()` ⇒ **单跑**本用例时类型不在注册表 ⇒ 假红
        //    （套件内绿 ⇒ 典型的夹具顺序依赖；同 V22-2 专测的既有缺陷体例）。
        ensure_registered();
        EventQueue eq;
        ModuleFactory factory(&eq);
        // ⚠️ 用**不含 group: 连接**的形态 ⇒ 装配成功 ⇒ 对象链可取
        //    （行为断言用的形态必然失败 ⇒ 失败路径上 `instances` 未填充 ⇒ 取不到对象链）
        REQUIRE(
            factory.instantiateAll(b7_nested_same_module_topology(2, /*with_group_link=*/false)));
        for (const char* side : {"s1", "s2"}) {
            auto* shell = dynamic_cast<PktShellUnit*>(factory.getInstance(side));
            REQUIRE(shell != nullptr);
            auto* m_outer = dynamic_cast<PktShellUnit*>(shell->getInternalInstance("m"));
            REQUIRE(m_outer != nullptr); // 外层 m 是壳
            auto* m_inner = dynamic_cast<PktShellUnit*>(m_outer->getInternalInstance("m"));
            REQUIRE(m_inner != nullptr); // ⚠️ 其内部另有**同名** m
            REQUIRE(m_inner != m_outer); // 不同对象
            auto* dup = dynamic_cast<PktLeafUnit*>(m_inner->getInternalInstance("dup"));
            REQUIRE(dup != nullptr); // 最内部存在 dup
        }
    }
    auto r = run_factory(b7_nested_same_module_topology(2));
    INFO("stderr: " << r.stderr_text);
    REQUIRE_FALSE(r.ok);
    REQUIRE(r.stderr_text.find("命中跨层同名实例") != std::string::npos);
    REQUIRE(r.stderr_text.find("'dup'") != std::string::npos);
}

// ── T3（正控）：同一子树根下的同名兄弟模块 ⇒ **不**构成歧义 ──
//
// ⚠️ **判别力口径更正**（2026-12-12 · 实测）：SU 的 T3 原文假设「`y` 只存在于旧实现会剪掉的
//    那次同名模块的子树内 ⇒ 修复前不命中」**与实现的逐层剪枝语义冲突** ——
//    实测（临时探针打印顶层 factory 的 `owner_of`）显示：剪枝**逐层**发生 ⇒ 被剪的是
//    「**第二个遇到的**同名模块」⇒ 它的**整个子树内容丢失**（该子树内的名字连 `owner_of`
//    都进不去）⇒ 于是「任何另一来源也有该名」的构造**在修复前就已命中** ⇒ 原 T3 无判别力。
//    ⇒ 本用例改为**正控**（契约守卫，修复前后皆绿）：同一子树根下的同名兄弟
//    **SHALL NOT** 视为歧义（main spec :196）⇒ 断言 stderr **不含**专属消息。
//    ⇒ 「同名模块的子树内容不丢」这一缺口的**判别力载体**是 T1 / T2（修复前红、修复后绿）。
TEST_CASE("B7 T3: 同一子树根下的同名兄弟模块 ⇒ 不构成歧义（正控 · 必装配成功）",
          "[tlm_unit][json-assembly][b7-ambiguity]") {
    // ⚠️ 断言加固（ADR-X.22 2026-12-12 SU「6.1」）：最低断言 = **装配成功** + stderr 无 B-7 专属消息
    //    ⇒ 排除「别的硬错误导致失败 ⇒ stderr 恰好没有专属消息」的假绿。
    // ⚠️ 本用例**只**断言「同来源同名不被登记为歧义」⇒ ⛔ **不要求**连接实际绑定
    //    （`group:` 成员 `m` 是嵌套实例 ⇒ 本层表查不到 ⇒ 走 DPRINTF 非硬错误）。
    auto r = run_factory(b7_same_root_two_branches_topology());
    INFO("stderr: " << r.stderr_text);
    REQUIRE(r.ok);
    REQUIRE(r.stderr_text.find("命中跨层同名实例") == std::string::npos);
}

// ── T9：dotted `group:` 成员按**实例名部分**命中（新增语义）──
TEST_CASE("B7 T9: dotted group 成员按实例名部分命中歧义名 ⇒ 硬错误",
          "[tlm_unit][json-assembly][b7-ambiguity]") {
    auto r = run_factory(b7_dotted_group_member_topology());
    INFO("stderr: " << r.stderr_text);
    REQUIRE_FALSE(r.ok);
    REQUIRE(r.stderr_text.find("命中跨层同名实例") != std::string::npos);
    REQUIRE(r.stderr_text.find("'dup'") != std::string::npos);
}

// ── T4 / T5 / T6 / T15：K1 的候选资格 + 正控 + 退化读法 ──
//
// ⚠️ T4 与 T3 构成**成对夹具**（architect 2026-12-12 SU「6.1」）：**仅来源关系不同**、其余相同
//    ⇒ T4（不同 root ⇒ 命中专属硬错误）/ T3（同一 root ⇒ 必装配成功）。
namespace {

    /// T4 拓扑：两个**不同顶层**壳各含同名**模块** `m` ⇒ `m` 跨来源 ⇒ 歧义（K1：模块名也是候选）。
    json b7_cross_root_same_module_topology() {
        json s1 = json{{"name", "s1"},
                       {"type", "PktShellUnit"},
                       {"modules", json::array({json{{"name", "m"}, {"type", "PktShellUnit"}}})}};
        json s2 = json{{"name", "s2"},
                       {"type", "PktShellUnit"},
                       {"modules", json::array({json{{"name", "m"}, {"type", "PktShellUnit"}}})}};
        // ⚠️ dst 端**非 TlmUnit**（RouterTLM 数字索引）⇒ 不触发跨平面硬错误 ⇒ 可区分错误来源
        json peer =
            json{{"name", "peer"},
                 {"type", "RouterTLM"},
                 {"params", json{{"node_x", 5}, {"node_y", 0}, {"mesh_x", 6}, {"mesh_y", 6}}}};
        return json{
            {"groups", json{{"ms", json::array({"m"})}}},
            {"modules", json::array({s1, s2, peer})},
            {"connections", json::array({json{{"src", "group:ms"}, {"dst", "peer.1"}}})},
        };
    }

    /// T5 拓扑：顶层模块 `x` + 某壳内 leaf `x` ⇒ `module ↔ 非模块对象` 同名 ⇒ 跨来源 ⇒ 歧义。
    json b7_module_vs_leaf_same_name_topology() {
        json shell = json{{"name", "sh"},
                          {"type", "PktShellUnit"},
                          {"modules", json::array({json{{"name", "x"}, {"type", "PktLeafUnit"}}})}};
        json top_x =
            json{{"name", "x"},
                 {"type", "RouterTLM"},
                 {"params", json{{"node_x", 7}, {"node_y", 0}, {"mesh_x", 8}, {"mesh_y", 8}}}};
        json peer =
            json{{"name", "peer"},
                 {"type", "RouterTLM"},
                 {"params", json{{"node_x", 9}, {"node_y", 0}, {"mesh_x", 10}, {"mesh_y", 10}}}};
        return json{
            {"groups", json{{"xs", json::array({"x"})}}},
            {"modules", json::array({top_x, shell, peer})},
            {"connections", json::array({json{{"src", "group:xs"}, {"dst", "peer.1"}}})},
        };
    }

    /// T15 拓扑：**顶层模块名**被 `group:` 引用 ⇒ 该名归 `LOCAL(F)`（`ROOT(r)` 不含 `r` 自身）
    /// ⇒ **不**构成歧义 ⇒ 不得误判（退化读法防护）。
    json b7_top_level_member_topology() {
        json peer =
            json{{"name", "peer"},
                 {"type", "RouterTLM"},
                 {"params", json{{"node_x", 3}, {"node_y", 0}, {"mesh_x", 4}, {"mesh_y", 4}}}};
        json peer2 =
            json{{"name", "peer2"},
                 {"type", "RouterTLM"},
                 {"params", json{{"node_x", 5}, {"node_y", 0}, {"mesh_x", 6}, {"mesh_y", 6}}}};
        return json{
            {"groups", json{{"ps", json::array({"peer"})}}},
            {"modules", json::array({peer, peer2})},
            {"connections", json::array({json{{"src", "group:ps"}, {"dst", "peer2.1"}}})},
        };
    }

} // namespace

// ── T4：模块实例名**也是**候选（K1）── 与 T3 成对（仅来源关系不同）──
TEST_CASE("B7 T4: 不同 root 的同名模块被 group: 命中 ⇒ 专属硬错误（与 T3 成对）",
          "[tlm_unit][json-assembly][b7-ambiguity]") {
    auto r = run_factory(b7_cross_root_same_module_topology());
    INFO("stderr: " << r.stderr_text);
    REQUIRE_FALSE(r.ok);
    REQUIRE(r.stderr_text.find("命中跨层同名实例") != std::string::npos);
    REQUIRE(r.stderr_text.find("'m'") != std::string::npos);
}

// ── T5：module ↔ 非模块对象同名 ⇒ 专属硬错误 ──
TEST_CASE("B7 T5: 顶层模块与壳内 leaf 同名被 group: 命中 ⇒ 专属硬错误",
          "[tlm_unit][json-assembly][b7-ambiguity]") {
    auto r = run_factory(b7_module_vs_leaf_same_name_topology());
    INFO("stderr: " << r.stderr_text);
    REQUIRE_FALSE(r.ok);
    REQUIRE(r.stderr_text.find("命中跨层同名实例") != std::string::npos);
    REQUIRE(r.stderr_text.find("'x'") != std::string::npos);
}

// ── T6（正控）：歧义集扩大**本身**不报错 ──
//
// ⚠️ ① 无 `group:` 引用 ⇒ 成功；② `group:` 成员为**无关唯一名** ⇒ 成功。
//    ⇒ 证明「硬错误由**具体名命中**触发」，而非「有歧义 + 有 group: 就报错」。
TEST_CASE("B7 T6: 歧义集扩大本身不报错（无 group 引用 / 无关唯一名）",
          "[tlm_unit][json-assembly][b7-ambiguity]") {
    // ① 无 group: 引用
    {
        auto topo = b7_nested_same_module_topology(1);
        topo["connections"] = json::array();
        auto r = run_factory(topo);
        INFO("stderr(无 group): " << r.stderr_text);
        REQUIRE(r.ok);
        REQUIRE(r.stderr_text.find("命中跨层同名实例") == std::string::npos);
    }
    // ② group: 成员为无关唯一名
    {
        auto topo = b7_nested_same_module_topology(1);
        topo["groups"] = json{{"others", json::array({"nobody"})}};
        topo["connections"] = json::array({json{{"src", "group:others"}, {"dst", "peer.pkt_in"}}});
        auto r = run_factory(topo);
        INFO("stderr(无关唯一名): " << r.stderr_text);
        REQUIRE(r.stderr_text.find("命中跨层同名实例") == std::string::npos);
    }
}

// ── T15（退化读法防护）：顶层模块名被 group: 引用 ⇒ **不**误判为歧义 ──
TEST_CASE("B7 T15: 顶层模块名被 group: 引用 ⇒ 不构成歧义（不误判）",
          "[tlm_unit][json-assembly][b7-ambiguity]") {
    auto r = run_factory(b7_top_level_member_topology());
    INFO("stderr: " << r.stderr_text);
    REQUIRE(r.stderr_text.find("命中跨层同名实例") == std::string::npos);
}

// ═══════════════════════════════════════════════════════════════════════════
// T7 / T8 / T10 / T11 —— B-7 面补充用例
//   判据真源 = ADR-X.22「裁决六」验收矩阵（T7 / T8 / T10 / T11 行）。
// ═══════════════════════════════════════════════════════════════════════════
namespace {

    /// T8 拓扑：两壳各含**同名 leaf** `b7t8dup`（K1：叶名也是候选）⇒ 该名跨来源 ⇒ 歧义。
    ///
    /// ⚠️ 名字**唯一前缀**是判定可信的前提：`ModuleGroup` 的实例表是**进程级静态**且
    ///    **跨装配累积**（F-14）⇒ wildcard 展开会命中**别的用例**遗留的实例名
    ///    ⇒ 必须用唯一前缀隔离，否则断言可能被**残留实例**污染。
    /// ⚠️ 壳名 / 对端名**故意不带** `b7t8` 前缀 ⇒ wildcard 展开结果**精确** = {`b7t8dup`}。
    json b7_wildcard_group_member_topology(const std::string& member) {
        json s1 =
            json{{"name", "sB7T8a"},
                 {"type", "PktShellUnit"},
                 {"modules", json::array({json{{"name", "b7t8dup"}, {"type", "PktLeafUnit"}}})}};
        json s2 =
            json{{"name", "sB7T8b"},
                 {"type", "PktShellUnit"},
                 {"modules", json::array({json{{"name", "b7t8dup"}, {"type", "PktLeafUnit"}}})}};
        json peer =
            json{{"name", "peerB7T8"},
                 {"type", "RouterTLM"},
                 {"params", json{{"node_x", 7}, {"node_y", 0}, {"mesh_x", 8}, {"mesh_y", 8}}}};
        return json{
            {"groups", json{{"b7t8g", json::array({member})}}},
            {"modules", json::array({s1, s2, peer})},
            // ⚠️ 对端用 **RouterTLM + 数字端口**（同 T4 / T5 / T10 的夹具口径）
            //    ⇒ ⛔ 不额外产生「跨平面连接被拒」这条**别的**硬错误 ⇒ stderr 只剩被测语义。
            {"connections", json::array({json{{"src", "group:b7t8g"}, {"dst", "peerB7T8.1"}}})},
        };
    }

    /// T10 拓扑：**同一组物理重名**（顶层 `dup` + 壳内 `dup`）。
    ///
    /// ⚠️ 内层（壳的 inline `connections`）与**外层**各按**自己直属 root** 判定
    ///    ⇒ 结论**可不同**（内层不歧义 / 外层歧义）⇒ 防止把 per-factory 误读为全局唯一性。
    /// ⚠️ 内层的 `group:` 成员 `dup` 在**壳的 factory 里查不到**（它在 `m` 的子树内）
    ///    ⇒ 内层连接只产生「Source port not found」告警（⛔ 非硬错误）⇒ 内层视角**装配成功**。
    /// ⚠️ 内层 / 外层的对端都用 **RouterTLM + 数字端口**（同 T4 / T5 的夹具口径）
    ///    ⇒ 两端都不是 TlmUnit Packet 端口 ⇒ ⛔ 不触发跨平面守卫（否则会掩盖被测语义）。
    /// ⚠️ 顶层的 `dup` 用 **RouterTLM**（非 TlmUnit）⇒ 外层用**裸名** `dup` 引用它时
    ///    ⛔ 不落 PPR-15（裸名 + TlmUnit 实例 ⇒ 另一条硬错误会掩盖被测语义）；
    ///    ⇒ 本用例只承载 **perspective** 语义（dotted 成员语义归 T9 独占）。
    json b7_perspective_topology(bool outer_group_ref) {
        json dup_leaf = json{{"name", "dup"}, {"type", "PktLeafUnit"}};
        json m =
            json{{"name", "m"}, {"type", "PktShellUnit"}, {"modules", json::array({dup_leaf})}};
        json peer_inner =
            json{{"name", "peerin"},
                 {"type", "RouterTLM"},
                 {"params", json{{"node_x", 1}, {"node_y", 0}, {"mesh_x", 2}, {"mesh_y", 2}}}};
        // ⚠️ 壳的 inline `groups` / `connections` ⇒ 内层 factory 各自按**自己的**直属 root 判定
        json sh = json{
            {"name", "sh"},
            {"type", "PktShellUnit"},
            {"modules", json::array({m, peer_inner})},
            {"groups", json{{"b7t10i", json::array({"dup"})}}},
            {"connections", json::array({json{{"src", "group:b7t10i"}, {"dst", "peerin.1"}}})}};
        json top_dup =
            json{{"name", "dup"},
                 {"type", "RouterTLM"},
                 {"params", json{{"node_x", 3}, {"node_y", 0}, {"mesh_x", 4}, {"mesh_y", 4}}}};
        json peer_top =
            json{{"name", "peertop"},
                 {"type", "RouterTLM"},
                 {"params", json{{"node_x", 5}, {"node_y", 0}, {"mesh_x", 6}, {"mesh_y", 6}}}};
        json topo = json{
            {"modules", json::array({sh, top_dup, peer_top})},
            {"connections", json::array()},
        };
        if (outer_group_ref) {
            topo["groups"] = json{{"b7t10o", json::array({"dup"})}};
            topo["connections"] =
                json::array({json{{"src", "group:b7t10o"}, {"dst", "peertop.1"}}});
        }
        return topo;
    }

    /// T11 拓扑：`group:` 引用**两个**歧义名（`m` + `dup`）⇒ 任一名的丢失都会改变集合。
    json b7_order_sensitivity_topology() {
        json leaf = json{{"name", "dup"}, {"type", "PktLeafUnit"}};
        json m = json{{"name", "m"}, {"type", "PktShellUnit"}, {"modules", json::array({leaf})}};
        json s1 =
            json{{"name", "sB7T11a"}, {"type", "PktShellUnit"}, {"modules", json::array({m})}};
        json s2 =
            json{{"name", "sB7T11b"}, {"type", "PktShellUnit"}, {"modules", json::array({m})}};
        json peer =
            json{{"name", "peerB7T11"},
                 {"type", "RouterTLM"},
                 {"params", json{{"node_x", 9}, {"node_y", 0}, {"mesh_x", 10}, {"mesh_y", 10}}}};
        return json{
            {"groups", json{{"b7t11g", json::array({"m", "dup"})}}},
            {"modules", json::array({s1, s2, peer})},
            // ⚠️ 对端用 **RouterTLM + 数字端口** ⇒ ⛔ 不额外产生「跨平面连接被拒」这条别的硬错误。
            {"connections", json::array({json{{"src", "group:b7t11g"}, {"dst", "peerB7T11.1"}}})},
        };
    }

    /// 从 stderr 抽取 B-7 专属消息报出的歧义名**集合**（⇒ 与遍历顺序无关）。
    std::set<std::string> extract_b7_ambiguous_names(const std::string& text) {
        std::set<std::string> names;
        const std::string key = "命中跨层同名实例 '";
        size_t pos = 0;
        while ((pos = text.find(key, pos)) != std::string::npos) {
            pos += key.size();
            const size_t end = text.find('\'', pos);
            if (end == std::string::npos)
                break;
            names.insert(text.substr(pos, end - pos));
            pos = end + 1;
        }
        return names;
    }

} // namespace

// ── T7：`group:` 命中歧义名且该名在 `exclude` 列表 ⇒ **仍**硬错误（判定在 `exclude` 过滤**前**）──
//
// ⚠️ **归位**（ADR-X.22「裁决六」T7 + 2026-12-12 SU「6.5 交办①」）：本用例原先标题 / tag 写作
//    `V22-10` ⇒ **改到 B-7 / V22-21 面**（tag `[b7-ambiguity]`，位置亦移入本节）。
//    ⇒ `[v22-10]` 的用例计数 3 → 2；⛔ 已入库证据报告的计数 / 过滤口径更正属 **architect 写集**
//    ⇒ 记为**交办条目**（见 change 的 `design.md` §5 + `.rddf/reviews/<change>-handoff.md`）。
// ⚠️ **设计理由**（SU「裁决六」T7 行）：`exclude` 的语义是「**选择连接成员**」
//    ⇒ ⛔ **不能豁免非法歧义引用** ⇒ 命中判定 SHALL 在 `exclude` 过滤**之前**。
//    实现侧一致：歧义判定在 Step 6 的 src / dst 两侧，`filterExcluded` 在其后
//    ⇒ 写进 `exclude` 挡不住歧义硬错误。
TEST_CASE("B7 T7: group: 命中歧义名且该名在 exclude 列表 ⇒ 仍硬错误（判定在过滤前）",
          "[tlm_unit][json-assembly][b7-ambiguity]") {
    json leaf_a = json{{"name", "dup"}, {"type", "PktLeafUnit"}};
    json leaf_b = json{{"name", "dup"}, {"type", "PktLeafUnit"}};
    json s1 = json{{"name", "s1"}, {"type", "PktShellUnit"}, {"modules", json::array({leaf_a})}};
    json s2 = json{{"name", "s2"}, {"type", "PktShellUnit"}, {"modules", json::array({leaf_b})}};
    json peer = json{{"name", "peer"}, {"type", "PktLeafUnit"}};
    auto r = run_factory(json{
        {"modules", json::array({s1, s2, peer})},
        {"groups", json{{"g", json::array({"dup"})}}},
        // ⚠️ `exclude` 是**连接内**字段（`conn.value("exclude", json::array())`）⇒ 不是顶层键。
        {"connections",
         json::array({json{
             {"src", "group:g"}, {"dst", "peer.pkt_in"}, {"exclude", json::array({"dup"})}}})},
    });
    INFO("stderr: " << r.stderr_text);
    REQUIRE_FALSE(r.ok);
    REQUIRE(r.stderr_text.find("命中跨层同名实例") != std::string::npos);
    REQUIRE(r.stderr_text.find("'dup'") != std::string::npos);
}

// ── T8：`group:` 成员为 wildcard ⇒ **展开后的名字**同样检查 ──
TEST_CASE("B7 T8: group: 成员为 wildcard ⇒ 展开名同样命中歧义名 ⇒ 硬错误",
          "[tlm_unit][json-assembly][b7-ambiguity]") {
    // ① wildcard 成员（`b7t8*`）⇒ 展开为 `b7t8dup` ⇒ 命中歧义名 ⇒ 硬错误
    {
        auto r = run_factory(b7_wildcard_group_member_topology("b7t8*"));
        INFO("stderr(wildcard): " << r.stderr_text);
        REQUIRE_FALSE(r.ok);
        REQUIRE(r.stderr_text.find("命中跨层同名实例") != std::string::npos);
        REQUIRE(r.stderr_text.find("'b7t8dup'") != std::string::npos);
    }
    // ② 字面成员（同一拓扑的另一读法）⇒ 同样命中（⇒ wildcard 不是唯一入口）
    {
        auto r = run_factory(b7_wildcard_group_member_topology("b7t8dup"));
        INFO("stderr(literal): " << r.stderr_text);
        REQUIRE_FALSE(r.ok);
        REQUIRE(r.stderr_text.find("命中跨层同名实例") != std::string::npos);
        REQUIRE(r.stderr_text.find("'b7t8dup'") != std::string::npos);
    }
}

// ── T10：per-factory perspective（内层 / 外层各按自己直属 root 判定）──
//
// ⚠️ 判别力：两个子用例是**同一物理拓扑**（同一组物理重名），**只差**「哪一层用 `group:` 引用它」
//    ⇒ 内层不歧义（装配成功）/ 外层歧义（专属硬错误）⇒ 钉住「歧义是 per-factory 判定，
//    ⛔ 不是全局唯一性」（main spec `:196`）。
TEST_CASE("B7 T10: 同一组物理重名 ⇒ 内层不歧义 / 外层歧义（per-factory perspective）",
          "[tlm_unit][json-assembly][b7-ambiguity]") {
    // ① 内层视角：只有壳的 inline `connections` 引用该名
    {
        auto r = run_factory(b7_perspective_topology(/*outer_group_ref=*/false));
        INFO("stderr(inner): " << r.stderr_text);
        REQUIRE(r.ok);
        REQUIRE(r.stderr_text.find("命中跨层同名实例") == std::string::npos);
    }
    // ② 外层视角：**同一物理拓扑**，改为外层用 `group:` 引用该名
    {
        auto r = run_factory(b7_perspective_topology(/*outer_group_ref=*/true));
        INFO("stderr(outer): " << r.stderr_text);
        REQUIRE_FALSE(r.ok);
        REQUIRE(r.stderr_text.find("命中跨层同名实例") != std::string::npos);
        REQUIRE(r.stderr_text.find("'dup'") != std::string::npos);
    }
}

// ── T11：判定与遍历顺序无关（声明顺序反转 / 同一拓扑重跑）──
//
// ⚠️ 判别力：group 引用**两个**歧义名（`m` + `dup`）⇒ 任一名的丢失都会改变集合
//    ⇒ 强于「只看一个名字」的断言。
TEST_CASE("B7 T11: 声明顺序反转 / 同拓扑重跑 ⇒ 报出的歧义名集合一致",
          "[tlm_unit][json-assembly][b7-ambiguity]") {
    const auto topo = b7_order_sensitivity_topology();
    auto r1 = run_factory(topo); // 基准
    auto r2 = run_factory(topo); // 同一拓扑跑第二次
    auto reversed = topo;        // 声明顺序反转
    std::reverse(reversed["modules"].begin(), reversed["modules"].end());
    auto r3 = run_factory(reversed);

    const auto n1 = extract_b7_ambiguous_names(r1.stderr_text);
    const auto n2 = extract_b7_ambiguous_names(r2.stderr_text);
    const auto n3 = extract_b7_ambiguous_names(r3.stderr_text);
    INFO("stderr(run1): " << r1.stderr_text);
    // ⚠️ **期望集合显式写出**（非仅「相等」）⇒ 非空洞断言（集合非空 + 内容正确）
    //    ⇒ 任一歧义名丢失（遍历顺序依赖）都会红。
    REQUIRE(n1 == std::set<std::string>{"m", "dup"});
    REQUIRE(n1 == n2); // 同一拓扑跑两次 ⇒ 一致
    REQUIRE(n1 == n3); // 声明顺序反转 ⇒ 一致
}


TEST_CASE("M4-AC3: 生产壳 inboundMode 消费点 —— ingress 自动分配 handle 并保留 type_id/len",
          "[tlm_unit][json-assembly][m4]") {
    ensure_registered();
    std::ifstream f(std::string(CPPTLM_SOURCE_DIR) + "/configs/tlm_unit_packet_shell.json");
    REQUIRE(f.good());
    json cfg = json::parse(f);
    cfg["modules"][0]["type"] = "IngressShell";

    EventQueue eq;
    ModuleFactory factory(&eq);
    REQUIRE(factory.instantiateAll(cfg));
    auto* shell = dynamic_cast<IngressShell*>(factory.getInstance("shell"));
    REQUIRE(shell != nullptr);
    REQUIRE(shell->inboundMode() == tlm_unit::InboundMode::ingress);

    // 外部响应出口接一个对端用于观测/消费（避免未绑定 send 失败）
    cpptlm::TlmUnitPacketPortInitiator peer_rsp_in("peer.rsp_in", &eq, nullptr, "peer",
                                                   cpptlm::PacketDirection::Response);
    auto pair2 = std::make_unique<PortPair>(shell->externalResponseOut(), &peer_rsp_in);

    const uint8_t ptype = TlmUnitPacketShell::payload_type_id();
    tlm_unit::TxnBlock block{};
    block.handle = 0; // 缺身份 ⇒ ingress 自动分配
    block.sibling_total = 1;
    block.type_id = ptype;
    block.len = 8;
    Packet* req = PacketPool::get().acquire();
    req->type = PKT_REQ;
    req->cmd = CMD_WRITE;
    req->payload->set_data_length(8);
    tlm_unit::replace_txn_block(*req->payload, block);
    REQUIRE(shell->submitExternalRequest(req));

    bool threw = false;
    for (int i = 0; i < 600 && !peer_rsp_in.hasResponse(); ++i) {
        try {
            shell->tick();
        } catch (const TlmUnitBoundaryError& e) {
            threw = true;
            INFO("tick threw: " << e.what());
            break;
        }
    }
    REQUIRE_FALSE(threw);
    REQUIRE(shell->issuedRequests() == 1);
    REQUIRE(peer_rsp_in.hasResponse());
    Packet* rsp = peer_rsp_in.drainResponse();
    REQUIRE(rsp != nullptr);
    const tlm_unit::TxnBlock got = tlm_unit::get_txn_block(*rsp->payload);
    REQUIRE(got.handle != 0);
    REQUIRE(got.type_id == ptype);
    REQUIRE(got.len == 8);
    REQUIRE(TransactionTracker::instance().contains(got.handle));
    TransactionTracker::instance().remove(got.handle);
    PacketPool::get().release(rsp);
}

// ════════════════════════════════════════════════════════════════════════════
// ADR-X.25 general-resolver（V25-2/V25-3/V25-7-part）：模式声明 / 递归解析 / 别名
// ════════════════════════════════════════════════════════════════════════════
namespace {

    /// 显式 canonical 双向声明的 Initiator 探针
    class CanonOutUnit : public TlmUnit {
    public:
        explicit CanonOutUnit(const std::string& n, EventQueue* eq) : TlmUnit(n, eq) {
            out_ = std::make_unique<cpptlm::TlmUnitPacketPortInitiator>(
                n + ".pkt_out", eq, this, n, cpptlm::TlmUnitPacketPortInitiator::CanonicalTag{});
            getPortManager().mirrorExistingDownstreamPort("pkt_out", out_.get());
        }
        std::string get_module_type() const override {
            return "CanonOutUnit";
        }
        cpptlm::TlmUnitPacketPortInitiator* pktOut() {
            return out_.get();
        }

    private:
        std::unique_ptr<cpptlm::TlmUnitPacketPortInitiator> out_;
    };

    /// 缺模式（Unset）Initiator 探针（合法测试夹具路径；生产不可达）
    class NoModePort : public cpptlm::TlmUnitPacketPortInitiator {
    public:
        NoModePort(const std::string& n, EventQueue* eq, SimObject* owner, const std::string& unit)
            : cpptlm::TlmUnitPacketPortInitiator(n, eq, owner, unit, MissingDirectionTag{}) {
        }
    };

    class NoModeProbe : public TlmUnit {
    public:
        explicit NoModeProbe(const std::string& n, EventQueue* eq) : TlmUnit(n, eq) {
            out_ = new NoModePort(n + ".pkt_out", eq, this, n);
            getPortManager().mirrorExistingDownstreamPort("pkt_out", out_);
        }
        ~NoModeProbe() override {
            delete out_;
        }
        std::string get_module_type() const override {
            return "NoModeProbe";
        }

    private:
        NoModePort* out_ = nullptr;
    };

    /// 双标（Both）Initiator 探针
    class BothModePort : public cpptlm::TlmUnitPacketPortInitiator {
    public:
        BothModePort(const std::string& n, EventQueue* eq, SimObject* owner,
                     const std::string& unit)
            : cpptlm::TlmUnitPacketPortInitiator(n, eq, owner, unit, BothModesTag{}) {
        }
    };

    class BothModeProbe : public TlmUnit {
    public:
        explicit BothModeProbe(const std::string& n, EventQueue* eq) : TlmUnit(n, eq) {
            out_ = new BothModePort(n + ".pkt_out", eq, this, n);
            getPortManager().mirrorExistingDownstreamPort("pkt_out", out_);
        }
        ~BothModeProbe() override {
            delete out_;
        }
        std::string get_module_type() const override {
            return "BothModeProbe";
        }

    private:
        BothModePort* out_ = nullptr;
    };

    void ensure_resolver_types() {
        static bool once = false;
        if (once)
            return;
        ModuleFactory::registerModule<CanonOutUnit>("CanonOutUnit");
        ModuleFactory::registerModule<NoModeProbe>("NoModeProbe");
        ModuleFactory::registerModule<BothModeProbe>("BothModeProbe");
        once = true;
    }

} // namespace

TEST_CASE("ADR25-V25-2: canonical 显式声明双向 pair 可装配",
          "[tlm_unit][json-assembly][x25-resolver]") {
    ensure_registered();
    ensure_resolver_types();
    auto r = run_factory(json{
        {"modules", json::array({json{{"name", "a"}, {"type", "CanonOutUnit"}},
                                 json{{"name", "b"}, {"type", "PktPeerUnit"}}})},
        {"connections", json::array({json{{"src", "a.pkt_out"}, {"dst", "b.pkt_in"}}})},
    });
    INFO("stderr: " << r.stderr_text);
    REQUIRE(r.ok);
}

TEST_CASE("ADR25-V25-2: 未声明模式 / 双标声明装配硬错误",
          "[tlm_unit][json-assembly][x25-resolver]") {
    ensure_registered();
    ensure_resolver_types();
    auto r1 = run_factory(json{
        {"modules", json::array({json{{"name", "a"}, {"type", "NoModeProbe"}},
                                 json{{"name", "b"}, {"type", "PktPeerUnit"}}})},
        {"connections", json::array({json{{"src", "a.pkt_out"}, {"dst", "b.pkt_in"}}})},
    });
    INFO("stderr: " << r1.stderr_text);
    REQUIRE_FALSE(r1.ok);
    REQUIRE(r1.stderr_text.find("缺方向属性") != std::string::npos);

    auto r2 = run_factory(json{
        {"modules", json::array({json{{"name", "a"}, {"type", "BothModeProbe"}},
                                 json{{"name", "b"}, {"type", "PktPeerUnit"}}})},
        {"connections", json::array({json{{"src", "a.pkt_out"}, {"dst", "b.pkt_in"}}})},
    });
    INFO("stderr: " << r2.stderr_text);
    REQUIRE_FALSE(r2.ok);
    REQUIRE(r2.stderr_text.find("模式声明冲突") != std::string::npos);
}

TEST_CASE("ADR25-V25-7: 任意深度嵌套 TlmUnit 路径 + 递归别名解析",
          "[tlm_unit][json-assembly][x25-resolver]") {
    ensure_registered();
    ensure_resolver_types();
    auto r = run_factory(json{
        {"modules",
         json::array({
             json{{"name", "outer"}, {"type", "PktLeafUnit"}},
             json{{"name", "outer2"}, {"type", "PktLeafUnit"}},
             json{{"name", "box"},
                  {"type", "ExposeShellUnit"},
                  {"modules", json::array({json{{"name", "inner"}, {"type", "PktPeerUnit"}},
                                           json{{"name", "inner2"}, {"type", "PktPeerUnit"}}})},
                  {"outputs",
                   json::array({json{{"internal", "inner2.pkt_in"}, {"external", "AIN"}}})}},
         })},
        {"connections", json::array({
                            json{{"src", "outer.pkt_out"}, {"dst", "box.inner.pkt_in"}},
                            json{{"src", "outer2.pkt_out"}, {"dst", "box.AIN"}},
                        })},
    });
    INFO("stderr: " << r.stderr_text);
    REQUIRE(r.ok);
}

TEST_CASE("ADR25-V25-7: 嵌套实例不存在 ⇒ 硬错误；重复 mirror 标签 ⇒ 硬错误",
          "[tlm_unit][json-assembly][x25-resolver]") {
    ensure_registered();
    ensure_resolver_types();
    auto r = run_factory(json{
        {"modules",
         json::array({
             json{{"name", "outer"}, {"type", "PktLeafUnit"}},
             json{{"name", "box"},
                  {"type", "ExposeShellUnit"},
                  {"modules", json::array({json{{"name", "inner"}, {"type", "PktPeerUnit"}}})}},
         })},
        {"connections", json::array({json{{"src", "outer.pkt_out"}, {"dst", "box.nope.pkt_in"}}})},
    });
    INFO("stderr: " << r.stderr_text);
    REQUIRE_FALSE(r.ok);
    REQUIRE(r.stderr_text.find("TlmUnit 端点未解析") != std::string::npos);

    EventQueue eq;
    auto make_dup = [&]() {
        struct DupUnit : TlmUnit {
            explicit DupUnit(const std::string& n, EventQueue* e) : TlmUnit(n, e) {
                out_ = std::make_unique<cpptlm::TlmUnitPacketPortInitiator>(
                    n + ".pkt_out", e, this, n, cpptlm::PacketDirection::Request);
                getPortManager().mirrorExistingDownstreamPort("pkt_out", out_.get());
                getPortManager().mirrorExistingDownstreamPort("pkt_out", out_.get());
            }
            std::string get_module_type() const override {
                return "DupUnit";
            }
            std::unique_ptr<cpptlm::TlmUnitPacketPortInitiator> out_;
        };
        DupUnit u("d", &eq);
    };
    REQUIRE_THROWS_AS(make_dup(), std::runtime_error);
}

TEST_CASE("ADR25-V25-3: canonical pair 同 pair 反向响应回程（运行期）",
          "[tlm_unit][json-assembly][x25-resolver]") {
    ensure_registered();
    ensure_resolver_types();
    EventQueue eq;
    ModuleFactory factory(&eq);
    REQUIRE(factory.instantiateAll(json{
        {"modules", json::array({json{{"name", "a"}, {"type", "CanonOutUnit"}},
                                 json{{"name", "b"}, {"type", "PktPeerUnit"}}})},
        {"connections", json::array({json{{"src", "a.pkt_out"}, {"dst", "b.pkt_in"}}})},
    }));
    auto* a = dynamic_cast<CanonOutUnit*>(factory.getInstance("a"));
    auto* b = dynamic_cast<PktPeerUnit*>(factory.getInstance("b"));
    REQUIRE(a != nullptr);
    REQUIRE(b != nullptr);

    Packet* req = PacketPool::get().acquire();
    req->type = PKT_REQ;
    req->cmd = CMD_READ;
    REQUIRE_NOTHROW(a->pktOut()->send(req)); // 消费原包
    REQUIRE(b->pktIn()->hasRequest());
    Packet* got_req = b->pktIn()->drainRequest();
    REQUIRE(got_req != nullptr);
    REQUIRE(got_req->type == PKT_REQ);
    PacketPool::get().release(got_req);

    Packet* rsp = PacketPool::get().acquire();
    rsp->type = PKT_RESP;
    REQUIRE_NOTHROW(b->pktIn()->send(rsp)); // Target::send -> 同一 pair -> Initiator::recvResp
    REQUIRE(a->pktOut()->hasResponse());
    Packet* got_rsp = a->pktOut()->drainResponse();
    REQUIRE(got_rsp != nullptr);
    REQUIRE(got_rsp->type == PKT_RESP);
    PacketPool::get().release(got_rsp);
}

TEST_CASE("ADR25-V25-2: 角色写反（src 为 Target / dst 为 Initiator）专属报错",
          "[tlm_unit][json-assembly][x25-resolver]") {
    ensure_registered();
    ensure_resolver_types();
    auto r = run_factory(json{
        {"modules", json::array({json{{"name", "a"}, {"type", "CanonOutUnit"}},
                                 json{{"name", "b"}, {"type", "PktPeerUnit"}}})},
        {"connections", json::array({json{{"src", "b.pkt_in"}, {"dst", "a.pkt_out"}}})},
    });
    INFO("stderr: " << r.stderr_text);
    REQUIRE_FALSE(r.ok);
    REQUIRE(r.stderr_text.find("角色错配") != std::string::npos);
}

TEST_CASE("ADR25-V25-7: 跨层环（根级全树检测）⇒ 硬错误",
          "[tlm_unit][json-assembly][x25-root-cycle]") {
    ensure_registered();
    ensure_resolver_types();
    auto r = run_factory(json{
        {"modules",
         json::array({
             json{{"name", "box1"},
                  {"type", "ExposeShellUnit"},
                  {"modules", json::array({json{{"name", "inner1"}, {"type", "PktLeafUnit"}}})}},
             json{{"name", "box2"},
                  {"type", "ExposeShellUnit"},
                  {"modules", json::array({json{{"name", "inner2"}, {"type", "PktLeafUnit"}}})}},
         })},
        {"connections", json::array({
                            json{{"src", "box1.inner1.pkt_out"}, {"dst", "box2.inner2.pkt_in"}},
                            json{{"src", "box2.inner2.pkt_out"}, {"dst", "box1.inner1.pkt_in"}},
                        })},
    });
    INFO("stderr: " << r.stderr_text);
    REQUIRE_FALSE(r.ok);
    REQUIRE(r.stderr_text.find("跨层 Request") != std::string::npos);
    REQUIRE(r.stderr_text.find("inner1") != std::string::npos);
    REQUIRE(r.stderr_text.find("inner2") != std::string::npos);
}

// ════════════════════════════════════════════════════════════════════════════
// ADR-X.25 #3 txn-runtime 基础 helper 判据（本地表 / 入口守卫 / 自发事务 / 确定性 tick）
// ════════════════════════════════════════════════════════════════════════════
namespace {

    class TxnRuntimeProbe : public TlmUnit {
    public:
        explicit TxnRuntimeProbe(const std::string& n, EventQueue* eq) : TlmUnit(n, eq) {
        }
        std::string get_module_type() const override {
            return "TxnRuntimeProbe";
        }
    };

    std::vector<std::string> g_tick_order;

    class TickRecordUnit : public TlmUnit {
    public:
        explicit TickRecordUnit(const std::string& n, EventQueue* eq) : TlmUnit(n, eq) {
        }
        std::string get_module_type() const override {
            return "TickRecordUnit";
        }

    protected:
        void on_tick() override {
            g_tick_order.push_back(getName());
            TlmUnit::on_tick();
        }
    };

    class TlmUnitOrderHost : public TlmUnit {
    public:
        explicit TlmUnitOrderHost(const std::string& n, EventQueue* eq) : TlmUnit(n, eq) {
        }
        std::string get_module_type() const override {
            return "TlmUnitOrderHost";
        }

    protected:
        void on_tick() override {
            g_tick_order.push_back(getName());
            TlmUnit::on_tick();
        }
    };

    void ensure_txn_types() {
        static bool once = false;
        if (once)
            return;
        ModuleFactory::registerModule<TxnRuntimeProbe>("TxnRuntimeProbe");
        ModuleFactory::registerModule<TickRecordUnit>("TickRecordUnit");
        ModuleFactory::registerModule<TlmUnitOrderHost>("TlmUnitOrderHost");
        once = true;
    }

} // namespace

TEST_CASE("ADR25-V25-5: 自发事务默认根身份 + root 收口账本回基线",
          "[tlm_unit][json-assembly][x25-txn]") {
    ensure_registered();
    ensure_txn_types();
    EventQueue eq;
    TxnRuntimeProbe u("u", &eq);
    auto& tracker = TransactionTracker::instance();
    const std::size_t base = tracker.ledger_size();

    const uint64_t h = u.beginSelfTxn(g_json_assembly_payload_type.id, /*len=*/8, nullptr,
                                      /*ctx=*/0xCAFE);
    REQUIRE(h != 0);
    auto rec = tracker.record(h);
    REQUIRE(rec.has_value());
    REQUIRE(rec->id.parent == 0);
    REQUIRE(rec->id.sibling_total == 1);
    REQUIRE(rec->id.completion == static_cast<uint8_t>(tlm_unit::Completion::NONE));
    REQUIRE(u.hasActiveLocalTxn(h));
    REQUIRE(u.findLocalTxn(h)->completion_ctx == 0xCAFE);

    u.completeRootTxn(h);
    REQUIRE_FALSE(tracker.contains(h));
    REQUIRE(u.isLocalCompleted(h));
    REQUIRE(tracker.ledger_size() == base);

    ResetConfig rc;
    u.do_reset(rc);
    REQUIRE(u.localTxnCount() == 0);
}

TEST_CASE("ADR25-V25-4: 请求入口守卫（只读；Late/Unknown/ingress/handle==0）",
          "[tlm_unit][json-assembly][x25-txn]") {
    ensure_registered();
    ensure_txn_types();
    EventQueue eq;
    TxnRuntimeProbe u("u", &eq);
    auto& tracker = TransactionTracker::instance();
    const std::size_t base = tracker.ledger_size();

    tlm_unit::TxnBlock b{};
    b.handle = tracker.allocate_handle();
    b.sibling_total = 1;
    tracker.upsert(b);
    REQUIRE(u.guardIncomingRequest(b, tlm_unit::InboundMode::strict) ==
            TlmUnit::RequestGuard::Accept);

    // Late：已收口（remove 后 handle < next_issued）
    tracker.remove(b.handle);
    REQUIRE(u.guardIncomingRequest(b, tlm_unit::InboundMode::strict) ==
            TlmUnit::RequestGuard::DrainLate);

    // Unknown：handle >= next_issued 且不在账本
    tlm_unit::TxnBlock unk{};
    unk.handle = tracker.next_issued() + 100;
    unk.sibling_total = 1;
    REQUIRE_THROWS_AS(u.guardIncomingRequest(unk, tlm_unit::InboundMode::strict),
                      TlmUnitBoundaryError);

    // strict handle==0 ⇒ fail-loud；ingress handle==0 ⇒ Accept（角色 1 白名单）
    tlm_unit::TxnBlock zero{};
    zero.sibling_total = 1;
    REQUIRE_THROWS_AS(u.guardIncomingRequest(zero, tlm_unit::InboundMode::strict),
                      TlmUnitBoundaryError);
    REQUIRE(u.guardIncomingRequest(zero, tlm_unit::InboundMode::ingress) ==
            TlmUnit::RequestGuard::Accept);
    REQUIRE(tracker.ledger_size() == base);
}

TEST_CASE("ADR25-V25-4: 本地表冲突/墓碑 fail-loud + cleanupRootSubtree 清理子条目",
          "[tlm_unit][json-assembly][x25-txn]") {
    ensure_registered();
    ensure_txn_types();
    EventQueue eq;
    TxnRuntimeProbe u("u", &eq);
    auto& tracker = TransactionTracker::instance();
    const std::size_t base = tracker.ledger_size();

    tlm_unit::TxnBlock b{};
    b.handle = tracker.allocate_handle();
    b.sibling_total = 1;
    tracker.upsert(b);
    u.beginLocalTxn(b, CMD_READ);
    REQUIRE_THROWS_AS(u.beginLocalTxn(b, CMD_READ), TlmUnitBoundaryError); // active 冲突
    u.markLocalCompleted(b.handle);
    REQUIRE_THROWS_AS(u.beginLocalTxn(b, CMD_READ), TlmUnitBoundaryError); // 墓碑重复
    u.eraseLocalTxn(b.handle);

    // 拆分 + cleanupRootSubtree：根所有者清理全部在途子条目
    const auto kids = tracker.split_transaction(b.handle, 2);
    REQUIRE(kids.size() == 2);
    REQUIRE(tracker.ledger_size() == base + 3);
    u.cleanupRootSubtree(b.handle);
    REQUIRE_FALSE(tracker.contains(b.handle));
    for (uint64_t k : kids)
        REQUIRE_FALSE(tracker.contains(k));
    REQUIRE(tracker.ledger_size() == base);
}

TEST_CASE("ADR25-V25-10: TlmUnit::tick() 子模块按名称稳定顺序",
          "[tlm_unit][json-assembly][x25-txn]") {
    ensure_registered();
    ensure_txn_types();
    g_tick_order.clear();
    auto r = run_factory(json{
        {"modules",
         json::array({
             json{{"name", "host"},
                  {"type", "TlmUnitOrderHost"},
                  {"modules", json::array({json{{"name", "b"}, {"type", "TickRecordUnit"}},
                                           json{{"name", "a"}, {"type", "TickRecordUnit"}}})}},
         })},
        {"connections", json::array()},
    });
    REQUIRE(r.ok);
    // run_factory 已析构 factory；另建一次以取实例（顺序断言在存活期内）
    EventQueue eq;
    ModuleFactory factory(&eq);
    REQUIRE(factory.instantiateAll(json{
        {"modules",
         json::array({
             json{{"name", "host"},
                  {"type", "TlmUnitOrderHost"},
                  {"modules", json::array({json{{"name", "b"}, {"type", "TickRecordUnit"}},
                                           json{{"name", "a"}, {"type", "TickRecordUnit"}}})}},
         })},
        {"connections", json::array()},
    }));
    g_tick_order.clear();
    auto* host = dynamic_cast<TlmUnitOrderHost*>(factory.getInstance("host"));
    REQUIRE(host != nullptr);
    host->tick();
    REQUIRE(g_tick_order.size() == 3);
    REQUIRE(g_tick_order[0] == "a");
    REQUIRE(g_tick_order[1] == "b");
    REQUIRE(g_tick_order[2] == "host");
}

// ════════════════════════════════════════════════════════════════════════════
// ADR-X.25 #4 blueprint-base：蓝图加载/冲突/空抑制/默认蓝图/多 bank
// ════════════════════════════════════════════════════════════════════════════
TEST_CASE("ADR25-V25-8: TlmUnit 蓝图基座（params.template）+ 多 bank 独立实例",
          "[tlm_unit][json-assembly][x25-blueprint]") {
    ensure_registered();
    ensure_resolver_types();
    const std::string bp_path = "/tmp/opencode/x25_bp_multi_bank.json";
    {
        std::ofstream f(bp_path);
        f << json{{"modules", json::array({json{{"name", "inner"}, {"type", "PktPeerUnit"}}})},
                  {"connections", json::array()}}
                 .dump();
    }
    auto r = run_factory(json{
        {"modules", json::array({
                        json{{"name", "outer1"}, {"type", "PktLeafUnit"}},
                        json{{"name", "outer2"}, {"type", "PktLeafUnit"}},
                        json{{"name", "box1"},
                             {"type", "ExposeShellUnit"},
                             {"params", json{{"template", bp_path}}}},
                        json{{"name", "box2"},
                             {"type", "ExposeShellUnit"},
                             {"params", json{{"template", bp_path}}}},
                    })},
        {"connections", json::array({
                            json{{"src", "outer1.pkt_out"}, {"dst", "box1.inner.pkt_in"}},
                            json{{"src", "outer2.pkt_out"}, {"dst", "box2.inner.pkt_in"}},
                        })},
    });
    INFO("stderr: " << r.stderr_text);
    REQUIRE(r.ok);
}

TEST_CASE("ADR25-V25-8: 蓝图冲突（inline modules + 生效蓝图）硬错误；空串抑制合法",
          "[tlm_unit][json-assembly][x25-blueprint]") {
    ensure_registered();
    ensure_resolver_types();
    const std::string bp_path = "/tmp/opencode/x25_bp_conflict.json";
    {
        std::ofstream f(bp_path);
        f << json{{"modules", json::array({json{{"name", "inner"}, {"type", "PktPeerUnit"}}})},
                  {"connections", json::array()}}
                 .dump();
    }
    auto conflict = run_factory(json{
        {"modules", json::array({
                        json{{"name", "box"},
                             {"type", "ExposeShellUnit"},
                             {"params", json{{"template", bp_path}}},
                             {"modules", json::array({json{{"name", "inline_inner"},
                                                           {"type", "PktPeerUnit"}}})}},
                    })},
        {"connections", json::array()},
    });
    INFO("conflict stderr: " << conflict.stderr_text);
    REQUIRE_FALSE(conflict.ok);
    REQUIRE(conflict.stderr_text.find("蓝图冲突") != std::string::npos);

    // 显式空串抑制默认蓝图 + inline modules ⇒ 合法
    auto suppressed = run_factory(json{
        {"modules", json::array({
                        json{{"name", "box"},
                             {"type", "ExposeShellUnit"},
                             {"params", json{{"template", ""}}},
                             {"modules", json::array({json{{"name", "inline_inner"},
                                                           {"type", "PktPeerUnit"}}})}},
                    })},
        {"connections", json::array()},
    });
    INFO("suppressed stderr: " << suppressed.stderr_text);
    REQUIRE(suppressed.ok);
}

TEST_CASE("ADR25-V25-8: 类型级默认蓝图 + 非法 template 类型",
          "[tlm_unit][json-assembly][x25-blueprint]") {
    ensure_registered();
    ensure_resolver_types();
    const std::string bp_path = "/tmp/opencode/x25_bp_default.json";
    {
        std::ofstream f(bp_path);
        f << json{{"modules", json::array({json{{"name", "inner"}, {"type", "PktPeerUnit"}}})},
                  {"connections", json::array()}}
                 .dump();
    }
    ModuleFactory::registerBlueprint("ExposeShellUnit", bp_path);
    auto r = run_factory(json{
        {"modules", json::array({
                        json{{"name", "outer"}, {"type", "PktLeafUnit"}},
                        json{{"name", "box"}, {"type", "ExposeShellUnit"}},
                    })},
        {"connections", json::array({json{{"src", "outer.pkt_out"}, {"dst", "box.inner.pkt_in"}}})},
    });
    ModuleFactory::unregisterBlueprint("ExposeShellUnit");
    INFO("default blueprint stderr: " << r.stderr_text);
    REQUIRE(r.ok);

    // 非法 template 类型（数字）⇒ ParamValidationError ⇒ 装配失败
    ModuleFactory::registerBlueprint("ExposeShellUnit", bp_path);
    auto bad = run_factory(json{
        {"modules",
         json::array({
             json{
                 {"name", "box"}, {"type", "ExposeShellUnit"}, {"params", json{{"template", 123}}}},
         })},
        {"connections", json::array()},
    });
    ModuleFactory::unregisterBlueprint("ExposeShellUnit");
    INFO("bad template stderr: " << bad.stderr_text);
    REQUIRE_FALSE(bad.ok);
}

// ════════════════════════════════════════════════════════════════════════════
// ADR-X.25 收口补测：祖先引用 / 多层别名接线 / 环检测正负例 / 蓝图契约 / 多 bank reset
// ════════════════════════════════════════════════════════════════════════════

TEST_CASE("ADR25-V25-7: 嵌套 inline connections 引用祖先/根 ⇒ 硬错误",
          "[tlm_unit][json-assembly][x25-resolver]") {
    ensure_registered();
    ensure_resolver_types();
    auto r = run_factory(json{
        {"modules",
         json::array({
             json{{"name", "rootc"},
                  {"type", "ExposeShellUnit"},
                  {"modules",
                   json::array({
                       json{{"name", "box"},
                            {"type", "ExposeShellUnit"},
                            {"modules", json::array({
                                            json{{"name", "leaf"}, {"type", "PktPeerUnit"}},
                                        })},
                            {"connections",
                             json::array({
                                 json{{"src", "rootc.pkt_out"}, {"dst", "leaf.pkt_in"}},
                             })}},
                   })}},
         })},
        {"connections", json::array()},
    });
    INFO("stderr: " << r.stderr_text);
    REQUIRE_FALSE(r.ok);
    REQUIRE(r.stderr_text.find("不得引用祖先/根") != std::string::npos);
}

TEST_CASE("ADR25-V25-7: 多层递归别名解析到孙层端口（实际接线）",
          "[tlm_unit][json-assembly][x25-resolver]") {
    ensure_registered();
    ensure_resolver_types();
    EventQueue eq;
    ModuleFactory factory(&eq);
    REQUIRE(factory.instantiateAll(json{
        {"modules",
         json::array({
             json{{"name", "outer"}, {"type", "PktLeafUnit"}},
             json{{"name", "box"},
                  {"type", "ExposeShellUnit"},
                  {"modules",
                   json::array({
                       json{{"name", "mid"},
                            {"type", "ExposeShellUnit"},
                            {"modules", json::array({
                                            json{{"name", "inner"}, {"type", "PktPeerUnit"}},
                                        })},
                            {"outputs", json::array({json{{"internal", "inner.pkt_in"},
                                                          {"external", "DEEP_IN"}}})}},
                   })},
                  {"outputs",
                   json::array({json{{"internal", "mid.DEEP_IN"}, {"external", "DEEP"}}})}},
         })},
        {"connections", json::array({
                            json{{"src", "outer.pkt_out"}, {"dst", "box.DEEP"}},
                        })},
    }));
    auto* outer = dynamic_cast<PktLeafUnit*>(factory.getInstance("outer"));
    auto* box = dynamic_cast<ExposeShellUnit*>(factory.getInstance("box"));
    REQUIRE(outer != nullptr);
    REQUIRE(box != nullptr);
    auto* mid = dynamic_cast<SimModule*>(box->getInternalInstance("mid"));
    REQUIRE(mid != nullptr);
    auto* inner = dynamic_cast<PktPeerUnit*>(mid->getInternalInstance("inner"));
    REQUIRE(inner != nullptr);
    auto* src = outer->getPortManager().getDownstreamPort("pkt_out");
    auto* dst = inner->getPortManager().getUpstreamPort("pkt_in");
    REQUIRE(src != nullptr);
    REQUIRE(dst != nullptr);
    REQUIRE(src->isBound());
    REQUIRE(dst->isBound());
    REQUIRE(src->boundPeer() == dst);
}

TEST_CASE("ADR25-V25-7: 别名循环/未解析别名 ⇒ 硬错误（含完整路径）",
          "[tlm_unit][json-assembly][x25-resolver]") {
    ensure_registered();
    ensure_resolver_types();
    auto r = run_factory(json{
        {"modules",
         json::array({
             json{{"name", "box"},
                  {"type", "ExposeShellUnit"},
                  {"outputs", json::array({json{{"internal", "SELF"}, {"external", "SELF"}}})}},
             json{{"name", "outer"}, {"type", "PktLeafUnit"}},
         })},
        {"connections", json::array({
                            json{{"src", "outer.pkt_out"}, {"dst", "box.SELF"}},
                        })},
    });
    INFO("stderr: " << r.stderr_text);
    REQUIRE_FALSE(r.ok);
    REQUIRE(r.stderr_text.find("Bundle 不越壳") != std::string::npos);
    REQUIRE(r.stderr_text.find("SELF") != std::string::npos);

    EventQueue eq;
    auto make_dotted = [&]() {
        struct DottedUnit : TlmUnit {
            explicit DottedUnit(const std::string& n, EventQueue* e) : TlmUnit(n, e) {
                out_ = std::make_unique<cpptlm::TlmUnitPacketPortInitiator>(
                    n + ".pkt_out", e, this, n, cpptlm::PacketDirection::Request);
                getPortManager().mirrorExistingDownstreamPort("bad.label", out_.get());
            }
            std::string get_module_type() const override {
                return "DottedUnit";
            }
            std::unique_ptr<cpptlm::TlmUnitPacketPortInitiator> out_;
        };
        DottedUnit u("d", &eq);
    };
    REQUIRE_THROWS_AS(make_dotted(), std::runtime_error);
}

TEST_CASE("ADR25-V25-10: dotted TlmUnit 路径 latency != 0 ⇒ 硬错误",
          "[tlm_unit][json-assembly][x25-resolver]") {
    ensure_registered();
    ensure_resolver_types();
    auto r = run_factory(json{
        {"modules",
         json::array({
             json{{"name", "outer"}, {"type", "PktLeafUnit"}},
             json{{"name", "box"},
                  {"type", "ExposeShellUnit"},
                  {"modules", json::array({json{{"name", "inner"}, {"type", "PktPeerUnit"}}})}},
         })},
        {"connections",
         json::array({
             json{{"src", "outer.pkt_out"}, {"dst", "box.inner.pkt_in"}, {"latency", 5}},
         })},
    });
    INFO("stderr: " << r.stderr_text);
    REQUIRE_FALSE(r.ok);
    REQUIRE(r.stderr_text.find("latency 必须为 0") != std::string::npos);
}

TEST_CASE("ADR25-V25-7: 已登记逻辑转发边跨层闭合成环 ⇒ 硬错误；合法多跳转发链通过",
          "[tlm_unit][json-assembly][x25-root-cycle]") {
    ensure_registered();
    ensure_resolver_types();
    auto cyc = run_factory(json{
        {"modules",
         json::array({
             json{{"name", "outer"}, {"type", "PktLeafUnit"}},
             json{{"name", "box"},
                  {"type", "ExposeShellUnit"},
                  {"modules", json::array({json{{"name", "leaf"}, {"type", "PktLeafUnit"}}})}},
         })},
        {"connections", json::array({
                            json{{"src", "outer.pkt_out"}, {"dst", "box.leaf.pkt_in"}},
                            json{{"src", "box.leaf.pkt_out"}, {"dst", "outer.pkt_in"}},
                        })},
    });
    INFO("cycle stderr: " << cyc.stderr_text);
    REQUIRE_FALSE(cyc.ok);
    REQUIRE(cyc.stderr_text.find("检测到环") != std::string::npos);

    auto chain = run_factory(json{
        {"modules", json::array({
                        json{{"name", "a"}, {"type", "PktLeafUnit"}},
                        json{{"name", "b"}, {"type", "PktLeafUnit"}},
                        json{{"name", "sink"}, {"type", "PktPeerUnit"}},
                    })},
        {"connections", json::array({
                            json{{"src", "a.pkt_out"}, {"dst", "b.pkt_in"}},
                            json{{"src", "b.pkt_out"}, {"dst", "sink.pkt_in"}},
                        })},
    });
    INFO("chain stderr: " << chain.stderr_text);
    REQUIRE(chain.ok);
    REQUIRE(chain.stderr_text.find("检测到环") == std::string::npos);
}

TEST_CASE("ADR25-V25-7: 同一 factory 失败后重装配无残留边假阳性",
          "[tlm_unit][json-assembly][x25-root-cycle]") {
    ensure_registered();
    ensure_resolver_types();
    EventQueue eq;
    ModuleFactory factory(&eq);
    std::string err1 = capture_stderr([&] {
        REQUIRE_FALSE(factory.instantiateAll(json{
            {"modules",
             json::array({
                 json{{"name", "outer"}, {"type", "PktLeafUnit"}},
                 json{{"name", "box"},
                      {"type", "ExposeShellUnit"},
                      {"modules", json::array({json{{"name", "leaf"}, {"type", "PktLeafUnit"}}})}},
             })},
            {"connections", json::array({
                                json{{"src", "outer.pkt_out"}, {"dst", "box.leaf.pkt_in"}},
                                json{{"src", "box.leaf.pkt_out"}, {"dst", "outer.pkt_in"}},
                            })},
        }));
    });
    REQUIRE(err1.find("检测到环") != std::string::npos);

    bool ok2 = false;
    std::string err2 = capture_stderr([&] {
        ok2 = factory.instantiateAll(json{
            {"modules", json::array({
                            json{{"name", "a"}, {"type", "PktLeafUnit"}},
                            json{{"name", "b"}, {"type", "PktPeerUnit"}},
                        })},
            {"connections", json::array({
                                json{{"src", "a.pkt_out"}, {"dst", "b.pkt_in"}},
                            })},
        });
    });
    INFO("second assembly stderr: " << err2);
    REQUIRE(ok2);
    REQUIRE(err2.find("检测到环") == std::string::npos);
}

TEST_CASE("ADR25-V25-8: 蓝图内部 connections 生效 + 契约违例硬错误",
          "[tlm_unit][json-assembly][x25-blueprint]") {
    ensure_registered();
    ensure_resolver_types();
    const std::string bp_path = "/tmp/opencode/x25_bp_conn.json";
    {
        std::ofstream f(bp_path);
        f << json{
                 {"modules", json::array({
                     json{{"name", "inner"}, {"type", "PktLeafUnit"}},
                     json{{"name", "peer"}, {"type", "PktPeerUnit"}},
                 })},
                 {"connections", json::array({
                     json{{"src", "inner.pkt_out"}, {"dst", "peer.pkt_in"}},
                 })},
             }
                 .dump();
    }
    EventQueue eq;
    ModuleFactory factory(&eq);
    REQUIRE(factory.instantiateAll(json{
        {"modules", json::array({
                        json{{"name", "outer"}, {"type", "PktLeafUnit"}},
                        json{{"name", "box"},
                             {"type", "ExposeShellUnit"},
                             {"params", json{{"template", bp_path}}}},
                    })},
        {"connections", json::array({
                            json{{"src", "outer.pkt_out"}, {"dst", "box.inner.pkt_in"}},
                        })},
    }));
    auto* outer = dynamic_cast<PktLeafUnit*>(factory.getInstance("outer"));
    auto* box = dynamic_cast<ExposeShellUnit*>(factory.getInstance("box"));
    REQUIRE(outer != nullptr);
    REQUIRE(box != nullptr);
    auto* inner = dynamic_cast<PktLeafUnit*>(box->getInternalInstance("inner"));
    auto* peer = dynamic_cast<PktPeerUnit*>(box->getInternalInstance("peer"));
    REQUIRE(inner != nullptr);
    REQUIRE(peer != nullptr);
    auto* outer_port = outer->getPortManager().getDownstreamPort("pkt_out");
    auto* inner_in = inner->getPortManager().getUpstreamPort("pkt_in");
    auto* inner_out = inner->getPortManager().getDownstreamPort("pkt_out");
    auto* peer_in = peer->getPortManager().getUpstreamPort("pkt_in");
    REQUIRE(outer_port != nullptr);
    REQUIRE(inner_in != nullptr);
    REQUIRE(inner_out != nullptr);
    REQUIRE(peer_in != nullptr);
    REQUIRE(outer_port->isBound());
    REQUIRE(outer_port->boundPeer() == inner_in);
    REQUIRE(inner_out->isBound());
    REQUIRE(inner_out->boundPeer() == peer_in);

    // 蓝图契约违例：含 outputs / 空 modules
    const std::string bad_bp = "/tmp/opencode/x25_bp_bad.json";
    {
        std::ofstream f(bad_bp);
        f << json{{"modules", json::array({json{{"name", "inner"}, {"type", "PktPeerUnit"}}})},
                  {"outputs", json::array()}}
                 .dump();
    }
    auto bad = run_factory(json{
        {"modules", json::array({
                        json{{"name", "box"},
                             {"type", "ExposeShellUnit"},
                             {"params", json{{"template", bad_bp}}}},
                    })},
        {"connections", json::array()},
    });
    INFO("bad bp stderr: " << bad.stderr_text);
    REQUIRE_FALSE(bad.ok);
    REQUIRE(bad.stderr_text.find("blueprint contract violation") != std::string::npos);

    const std::string empty_bp = "/tmp/opencode/x25_bp_empty.json";
    {
        std::ofstream f(empty_bp);
        f << json{{"modules", json::array()}, {"connections", json::array()}}.dump();
    }
    auto empty = run_factory(json{
        {"modules", json::array({
                        json{{"name", "box"},
                             {"type", "ExposeShellUnit"},
                             {"params", json{{"template", empty_bp}}}},
                    })},
        {"connections", json::array()},
    });
    INFO("empty bp stderr: " << empty.stderr_text);
    REQUIRE_FALSE(empty.ok);
    REQUIRE(empty.stderr_text.find("blueprint contract violation") != std::string::npos);
}

TEST_CASE("ADR25-V25-8: 多 bank 独立 do_reset（单 bank 复位不影响邻 bank 在途条目）",
          "[tlm_unit][json-assembly][x25-blueprint]") {
    ensure_registered();
    ensure_resolver_types();
    EventQueue eq;
    ModuleFactory factory(&eq);
    REQUIRE(factory.instantiateAll(json{
        {"modules",
         json::array({
             json{{"name", "bank1"},
                  {"type", "ExposeShellUnit"},
                  {"modules", json::array({json{{"name", "inner"}, {"type", "PktPeerUnit"}}})}},
             json{{"name", "bank2"},
                  {"type", "ExposeShellUnit"},
                  {"modules", json::array({json{{"name", "inner"}, {"type", "PktPeerUnit"}}})}},
         })},
        {"connections", json::array()},
    }));
    auto* b1 = dynamic_cast<ExposeShellUnit*>(factory.getInstance("bank1"));
    auto* b2 = dynamic_cast<ExposeShellUnit*>(factory.getInstance("bank2"));
    REQUIRE(b1 != nullptr);
    REQUIRE(b2 != nullptr);
    auto* u1 = dynamic_cast<TlmUnit*>(b1->getInternalInstance("inner"));
    auto* u2 = dynamic_cast<TlmUnit*>(b2->getInternalInstance("inner"));
    REQUIRE(u1 != nullptr);
    REQUIRE(u2 != nullptr);
    auto& tracker = TransactionTracker::instance();
    const std::size_t base = tracker.ledger_size();
    const uint64_t h1 = u1->beginSelfTxn(g_json_assembly_payload_type.id, /*len=*/8, nullptr, 0x11);
    const uint64_t h2 = u2->beginSelfTxn(g_json_assembly_payload_type.id, /*len=*/8, nullptr, 0x22);
    b1->reset(ResetConfig(/*hier=*/true));
    REQUIRE(u1->localTxnCount() == 0);
    REQUIRE(u2->hasActiveLocalTxn(h2));
    tracker.remove(h1);
    u2->completeRootTxn(h2);
    REQUIRE(tracker.ledger_size() == base);
}

// ════════════════════════════════════════════════════════════════════════════
// ADR-X.25 第二轮收口补测：旧路径零回归 / ChStream 不入图 / 边属主快照 /
//   ingress 壳与跨 bank 迟到隔离 / 蓝图非法输入·原子性·单次装配计数
// ════════════════════════════════════════════════════════════════════════════
namespace {

    void ensure_chstream_types() {
        static bool once = false;
        if (once)
            return;
        ModuleFactory::registerObject<::tlm::RouterTLM>("RouterTLM");
        ModuleFactory::registerModule<ProbeChContainer>("ProbeChContainer");
        once = true;
    }

    json router_cfg(const char* name, int x, int y) {
        return json{{"name", name},
                    {"type", "RouterTLM"},
                    {"params", {{"node_x", x}, {"node_y", y}, {"mesh_x", 2}, {"mesh_y", 2}}}};
    }

} // namespace

TEST_CASE("ADR25-V25-9: 非 TlmUnit 旧路径零回归正控（数字索引 / 显式 exposed 别名 / wildcard）",
          "[tlm_unit][json-assembly][x25-resolver]") {
    ensure_chstream_types();
    // ① 显式 exposed 别名 + 数字索引：outer.BO → peer.1（RouterTLM 上游端口索引 1）
    {
        EventQueue eq;
        ModuleFactory factory(&eq);
        json outer = json{
            {"name", "outer"},
            {"type", "ProbeChContainer"},
            {"modules", json::array({router_cfg("r0", 1, 0)})},
            {"outputs", json::array({json{{"internal", "r0.req_out[0]"}, {"external", "BO"}}})}};
        std::string err = capture_stderr([&] {
            REQUIRE(factory.instantiateAll(json{
                {"modules", json::array({outer, router_cfg("peer", 3, 0)})},
                {"connections", json::array({
                                    json{{"src", "outer.BO"}, {"dst", "peer.1"}},
                                })},
            }));
        });
        INFO("numeric-index stderr: " << err);
        auto* outer_inst = dynamic_cast<ProbeChContainer*>(factory.getInstance("outer"));
        auto* peer_inst = dynamic_cast<::tlm::RouterTLM*>(factory.getInstance("peer"));
        REQUIRE(outer_inst != nullptr);
        REQUIRE(peer_inst != nullptr);
        REQUIRE(outer_inst->getInternalInstance("r0") != nullptr);
    }
    // ② wildcard / 裸名默认端口扩展（非 TlmUnit 零回归）
    {
        EventQueue eq;
        ModuleFactory factory(&eq);
        std::string err = capture_stderr([&] {
            REQUIRE(factory.instantiateAll(json{
                {"modules", json::array({router_cfg("lw_src", 0, 0), router_cfg("lw_dst", 1, 0)})},
                {"connections", json::array({
                                    json{{"src", "lw_src"}, {"dst", "lw_dst"}},
                                })},
            }));
        });
        INFO("wildcard stderr: " << err);
        auto* src = dynamic_cast<::tlm::RouterTLM*>(factory.getInstance("lw_src"));
        auto* dst = dynamic_cast<::tlm::RouterTLM*>(factory.getInstance("lw_dst"));
        REQUIRE(src != nullptr);
        REQUIRE(dst != nullptr);
        REQUIRE(src->getPortManager().getDownstreamPort("lw_src") != nullptr);
        REQUIRE(dst->getPortManager().getUpstreamPort("lw_dst") != nullptr);
    }
}

TEST_CASE("ADR25-V25-7: 仅 ChStream pair 不入 TlmUnit 环图（ChStream 双向互连不误报）",
          "[tlm_unit][json-assembly][x25-root-cycle]") {
    ensure_chstream_types();
    auto r = run_factory(json{
        {"modules", json::array({router_cfg("r0", 0, 0), router_cfg("r1", 1, 0)})},
        {"connections", json::array({
                            json{{"src", "r0.req_out[0]"}, {"dst", "r1.req_in[0]"}},
                            json{{"src", "r1.req_out[0]"}, {"dst", "r0.req_in[0]"}},
                        })},
    });
    INFO("chstream cycle stderr: " << r.stderr_text);
    REQUIRE(r.ok);
    REQUIRE(r.stderr_text.find("检测到环") == std::string::npos);
}

TEST_CASE("ADR25-V25-7: 二次装配后 AssemblyContext 边属主快照无残留（按代归属）",
          "[tlm_unit][json-assembly][x25-root-cycle]") {
    ensure_registered();
    ensure_resolver_types();
    EventQueue eq;
    ModuleFactory factory(&eq);
    std::string err1 = capture_stderr([&] {
        REQUIRE_FALSE(factory.instantiateAll(json{
            {"modules",
             json::array({
                 json{{"name", "outer"}, {"type", "PktLeafUnit"}},
                 json{{"name", "box"},
                      {"type", "ExposeShellUnit"},
                      {"modules", json::array({json{{"name", "leaf"}, {"type", "PktLeafUnit"}}})}},
             })},
            {"connections", json::array({
                                json{{"src", "outer.pkt_out"}, {"dst", "box.leaf.pkt_in"}},
                                json{{"src", "box.leaf.pkt_out"}, {"dst", "outer.pkt_in"}},
                            })},
        }));
    });
    REQUIRE(err1.find("检测到环") != std::string::npos);

    REQUIRE(factory.instantiateAll(json{
        {"modules", json::array({
                        json{{"name", "a"}, {"type", "CanonOutUnit"}},
                        json{{"name", "b"}, {"type", "PktPeerUnit"}},
                    })},
        {"connections", json::array({
                            json{{"src", "a.pkt_out"}, {"dst", "b.pkt_in"}},
                        })},
    }));
    // 第二代仅 canonical 双向 pair 的 2 条边（CanonOutUnit/PktPeerUnit 均无逻辑转发边）；
    // 若第一代失败装配的边未按 (owner, generation) 撤销 ⇒ 计数 > 2（残留假阳性）。
    const auto edges = factory.assembly_context()->allEdges();
    REQUIRE(edges.size() == 2);
    REQUIRE(edges[0].from_port == "pkt_out");
    REQUIRE(edges[0].to_port == "pkt_in");
    REQUIRE(edges[0].request == true);
    REQUIRE(edges[1].from_port == "pkt_in");
    REQUIRE(edges[1].to_port == "pkt_out");
    REQUIRE(edges[1].request == false);
}

TEST_CASE("ADR25-V25-8: 多 bank 跨 bank 迟到响应隔离 + 单 bank reset 不重置全局水位",
          "[tlm_unit][json-assembly][x25-blueprint]") {
    ensure_registered();
    ensure_resolver_types();
    EventQueue eq;
    ModuleFactory factory(&eq);
    REQUIRE(factory.instantiateAll(json{
        {"modules",
         json::array({
             json{{"name", "bank1"},
                  {"type", "ExposeShellUnit"},
                  {"modules", json::array({json{{"name", "inner"}, {"type", "PktPeerUnit"}}})}},
             json{{"name", "bank2"},
                  {"type", "ExposeShellUnit"},
                  {"modules", json::array({json{{"name", "inner"}, {"type", "PktPeerUnit"}}})}},
         })},
        {"connections", json::array()},
    }));
    auto* b1 = dynamic_cast<ExposeShellUnit*>(factory.getInstance("bank1"));
    auto* b2 = dynamic_cast<ExposeShellUnit*>(factory.getInstance("bank2"));
    REQUIRE(b1 != nullptr);
    REQUIRE(b2 != nullptr);
    auto* u1 = dynamic_cast<TlmUnit*>(b1->getInternalInstance("inner"));
    auto* u2 = dynamic_cast<TlmUnit*>(b2->getInternalInstance("inner"));
    REQUIRE(u1 != nullptr);
    REQUIRE(u2 != nullptr);

    auto& tracker = TransactionTracker::instance();
    const std::size_t base = tracker.ledger_size();
    const uint64_t h1 = u1->beginSelfTxn(g_json_assembly_payload_type.id, /*len=*/8, nullptr, 0x11);
    const uint64_t h2 = u2->beginSelfTxn(g_json_assembly_payload_type.id, /*len=*/8, nullptr, 0x22);
    const uint64_t wm_before = tracker.next_issued();

    b1->reset(ResetConfig(/*hier=*/true));
    // 单 bank reset 不重置全局 handle 水位
    REQUIRE(tracker.next_issued() == wm_before);
    tracker.remove(h1); // 模拟银行 1 复位后其在途条目已收口

    // bank1 的迟到请求在 bank2 入口被守卫排空（不建账/不完成 bank2 条目）
    tlm_unit::TxnBlock late{};
    late.handle = h1;
    late.sibling_total = 1;
    REQUIRE(u2->guardIncomingRequest(late, tlm_unit::InboundMode::strict) ==
            TlmUnit::RequestGuard::DrainLate);
    REQUIRE(u2->hasActiveLocalTxn(h2));
    // bank2 自己的 handle 正常接受并完成
    tlm_unit::TxnBlock own = tracker.record(h2)->id;
    REQUIRE(u2->guardIncomingRequest(own, tlm_unit::InboundMode::strict) ==
            TlmUnit::RequestGuard::Accept);
    u2->completeRootTxn(h2);
    REQUIRE_FALSE(u2->hasActiveLocalTxn(h2));
    REQUIRE(tracker.ledger_size() == base);
}

TEST_CASE("ADR25-V25-8: 蓝图单次装配实例计数 + 非法输入 + 失败原子性",
          "[tlm_unit][json-assembly][x25-blueprint]") {
    ensure_registered();
    ensure_resolver_types();
    const std::string bp_path = "/tmp/opencode/x25_bp_count.json";
    {
        std::ofstream f(bp_path);
        f << json{
                 {"modules", json::array({
                     json{{"name", "inner"}, {"type", "PktLeafUnit"}},
                     json{{"name", "peer"}, {"type", "PktPeerUnit"}},
                 })},
                 {"connections", json::array({
                     json{{"src", "inner.pkt_out"}, {"dst", "peer.pkt_in"}},
                 })},
             }
                 .dump();
    }
    EventQueue eq;
    ModuleFactory factory(&eq);
    REQUIRE(factory.instantiateAll(json{
        {"modules", json::array({
                        json{{"name", "box"},
                             {"type", "ExposeShellUnit"},
                             {"params", json{{"template", bp_path}}}},
                    })},
        {"connections", json::array()},
    }));
    auto* box = dynamic_cast<ExposeShellUnit*>(factory.getInstance("box"));
    REQUIRE(box != nullptr);
    // 单次装配：内部实例恰好 = 蓝图 modules 数（不得重复创建）
    REQUIRE(box->getInternalFactory().getAllInstances().size() == 2);

    // 非法输入：modules 非数组 ⇒ 契约违例硬错误
    const std::string bad_mod = "/tmp/opencode/x25_bp_badmod.json";
    {
        std::ofstream f(bad_mod);
        f << json{{"modules", json{{"inner", "oops"}}}}.dump();
    }
    auto bad = run_factory(json{
        {"modules", json::array({
                        json{{"name", "box"},
                             {"type", "ExposeShellUnit"},
                             {"params", json{{"template", bad_mod}}}},
                    })},
        {"connections", json::array()},
    });
    INFO("bad modules stderr: " << bad.stderr_text);
    REQUIRE_FALSE(bad.ok);
    REQUIRE(bad.stderr_text.find("blueprint contract violation") != std::string::npos);

    // 失败原子性：失败装配后同一 factory 无半实例残留，且可重新成功装配
    EventQueue eq2;
    ModuleFactory fail_factory(&eq2);
    std::string err = capture_stderr([&] {
        REQUIRE_FALSE(fail_factory.instantiateAll(json{
            {"modules", json::array({
                            json{{"name", "box"},
                                 {"type", "ExposeShellUnit"},
                                 {"params", json{{"template", bad_mod}}}},
                        })},
            {"connections", json::array()},
        }));
    });
    REQUIRE(err.find("blueprint contract violation") != std::string::npos);
    REQUIRE(fail_factory.getInstance("box") == nullptr);
    REQUIRE(fail_factory.instantiateAll(json{
        {"modules", json::array({
                        json{{"name", "box"},
                             {"type", "ExposeShellUnit"},
                             {"params", json{{"template", bp_path}}}},
                    })},
        {"connections", json::array()},
    }));
    REQUIRE(fail_factory.getInstance("box") != nullptr);
}

TEST_CASE("ADR25-V25-8: 蓝图非法输入（内部重名/未声明模块引用/循环 include）⇒ 硬错误",
          "[tlm_unit][json-assembly][x25-blueprint]") {
    ensure_registered();
    ensure_resolver_types();

    // ① 内部实例名冲突
    const std::string dup_path = "/tmp/opencode/x25_bp_dup.json";
    {
        std::ofstream f(dup_path);
        f << json{{"modules", json::array({
                                  json{{"name", "inner"}, {"type", "PktLeafUnit"}},
                                  json{{"name", "inner"}, {"type", "PktLeafUnit"}},
                              })},
                  {"connections", json::array()}}
                 .dump();
    }
    auto dup = run_factory(json{
        {"modules", json::array({
                        json{{"name", "box"},
                             {"type", "ExposeShellUnit"},
                             {"params", json{{"template", dup_path}}}},
                    })},
        {"connections", json::array()},
    });
    INFO("dup stderr: " << dup.stderr_text);
    REQUIRE_FALSE(dup.ok);
    REQUIRE(dup.stderr_text.find("duplicate internal instance name") != std::string::npos);

    // ② 内部 connections 引用未声明模块
    const std::string undecl = "/tmp/opencode/x25_bp_undecl.json";
    {
        std::ofstream f(undecl);
        f << json{
            {"modules", json::array({json{{"name", "inner"}, {"type", "PktLeafUnit"}}})},
            {"connections",
             json::array({
                 json{{"src", "inner.pkt_out"}, {"dst", "ghost.pkt_in"}},
             })}}.dump();
    }
    auto bad_conn = run_factory(json{
        {"modules", json::array({
                        json{{"name", "box"},
                             {"type", "ExposeShellUnit"},
                             {"params", json{{"template", undecl}}}},
                    })},
        {"connections", json::array()},
    });
    INFO("undeclared module stderr: " << bad_conn.stderr_text);
    REQUIRE_FALSE(bad_conn.ok);
    REQUIRE(bad_conn.stderr_text.find("undeclared module 'ghost'") != std::string::npos);

    // ③ 循环 include
    const std::string cyc_a = "/tmp/opencode/x25_bp_cyc_a.json";
    const std::string cyc_b = "/tmp/opencode/x25_bp_cyc_b.json";
    {
        std::ofstream fa(cyc_a);
        fa << json{{"include", "x25_bp_cyc_b.json"}}.dump();
        std::ofstream fb(cyc_b);
        fb << json{{"include", "x25_bp_cyc_a.json"}}.dump();
    }
    auto cyc = run_factory(json{
        {"modules", json::array({
                        json{{"name", "box"},
                             {"type", "ExposeShellUnit"},
                             {"params", json{{"template", cyc_a}}}},
                    })},
        {"connections", json::array()},
    });
    INFO("cyclic include stderr: " << cyc.stderr_text);
    REQUIRE_FALSE(cyc.ok);
    REQUIRE(cyc.stderr_text.find("cyclic include detected") != std::string::npos);
}

TEST_CASE("ADR25-V25-8: 蓝图模块条目缺 name ⇒ 契约违例硬错误",
          "[tlm_unit][json-assembly][x25-blueprint]") {
    ensure_registered();
    ensure_resolver_types();
    const std::string noname = "/tmp/opencode/x25_bp_noname.json";
    {
        std::ofstream f(noname);
        f << json{{"modules", json::array({json{{"type", "PktLeafUnit"}}})},
                  {"connections", json::array()}}
                 .dump();
    }
    auto r = run_factory(json{
        {"modules", json::array({
                        json{{"name", "box"},
                             {"type", "ExposeShellUnit"},
                             {"params", json{{"template", noname}}}},
                    })},
        {"connections", json::array()},
    });
    INFO("missing name stderr: " << r.stderr_text);
    REQUIRE_FALSE(r.ok);
    REQUIRE(r.stderr_text.find("module entry missing name") != std::string::npos);
}

TEST_CASE("ADR25-V25-4: split_transaction + complete_child arrived_mask 聚合与迟到 fail-loud",
          "[tlm_unit][json-assembly][x25-txn]") {
    ensure_registered();
    ensure_txn_types();
    auto& tracker = TransactionTracker::instance();
    const std::size_t base = tracker.ledger_size();

    tlm_unit::TxnBlock p{};
    p.handle = tracker.allocate_handle();
    p.sibling_total = 1;
    tracker.upsert(p);
    auto kids = tracker.split_transaction(p.handle, 2);
    REQUIRE(kids.size() == 2);
    REQUIRE(tracker.ledger_size() == base + 3);

    // 乱序到达：先 sibling 1 ⇒ arrived_mask 置位、父未完成
    REQUIRE_FALSE(tracker.complete_child(kids[1]));
    auto rec = tracker.record(p.handle);
    REQUIRE(rec.has_value());
    REQUIRE(rec->arrived_mask == (1ULL << 1));
    REQUIRE_FALSE(rec->is_complete);

    // 同一 child 重复完成 ⇒ 幂等（不再重算 arrived_mask）
    REQUIRE_FALSE(tracker.complete_child(kids[1]));
    REQUIRE(tracker.record(p.handle)->arrived_mask == (1ULL << 1));

    // 最后 sibling 0 到达 ⇒ 父完成恰好一次，arrived_mask 全位
    REQUIRE(tracker.complete_child(kids[0]));
    rec = tracker.record(p.handle);
    REQUIRE(rec.has_value());
    REQUIRE(rec->is_complete);
    REQUIRE(rec->arrived_mask == 0x3ULL);

    // 父已完成后再来未完成子到达 ⇒ 迟到 fail-loud
    tlm_unit::TxnBlock p2{};
    p2.handle = tracker.allocate_handle();
    p2.sibling_total = 1;
    tracker.upsert(p2);
    auto kids2 = tracker.split_transaction(p2.handle, 2);
    REQUIRE(tracker.complete_child(kids2[0], /*error=*/true, "boom"));
    REQUIRE(tracker.record(p2.handle)->is_complete);
    REQUIRE_THROWS_AS(tracker.complete_child(kids2[1]), std::runtime_error);

    for (uint64_t h : kids)
        tracker.remove(h);
    for (uint64_t h : kids2)
        tracker.remove(h);
    tracker.remove(p.handle);
    tracker.remove(p2.handle);
    REQUIRE(tracker.ledger_size() == base);
}

TEST_CASE("ADR25-V25-4: 四角色账本语义（终端/转发只清本地；根所有者收口全局）",
          "[tlm_unit][json-assembly][x25-txn]") {
    ensure_registered();
    ensure_txn_types();
    EventQueue eq;
    TxnRuntimeProbe u("u", &eq);
    auto& tracker = TransactionTracker::instance();
    const std::size_t base = tracker.ledger_size();

    auto make_block = [&]() {
        tlm_unit::TxnBlock b{};
        b.handle = tracker.allocate_handle();
        b.sibling_total = 1;
        tracker.upsert(b);
        return b;
    };

    // 角色 4 下游终端：只清本地并留墓碑；全局条目仍由根所有者持有
    auto b4 = make_block();
    u.beginLocalTxn(b4, CMD_READ);
    u.markLocalCompleted(b4.handle);
    REQUIRE(u.isLocalCompleted(b4.handle));
    REQUIRE(tracker.contains(b4.handle));
    tracker.remove(b4.handle);
    u.eraseLocalTxn(b4.handle);

    // 角色 3 中间转发：回送上游后清本地，全局条目不动
    auto b3 = make_block();
    u.beginLocalTxn(b3, CMD_READ);
    u.eraseLocalTxn(b3.handle);
    REQUIRE_FALSE(u.hasActiveLocalTxn(b3.handle));
    REQUIRE(tracker.contains(b3.handle));
    tracker.remove(b3.handle);

    // 角色 1/2 根所有者：completeRootTxn 同时收口全局 + 本地墓碑
    auto b1 = make_block();
    u.beginLocalTxn(b1, CMD_READ);
    u.completeRootTxn(b1.handle);
    REQUIRE_FALSE(tracker.contains(b1.handle));
    REQUIRE(u.isLocalCompleted(b1.handle));

    u.do_reset(ResetConfig{});
    REQUIRE(u.localTxnCount() == 0);
    REQUIRE(tracker.ledger_size() == base);
}
