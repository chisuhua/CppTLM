// test/test_tlm_unit_directional_cycle.cc
// cpptlm-tlm-unit-directional-cycle-detection 的可机判判据（AC-1~AC-9 / AC-12~AC-15）
//
// 关联决策: docs/adr/ADR-X.22-tlm-unit-assembly-surface-contract.md（2026-12-07 SU 方向维度）
//
// 作者: CppTLM Team
// 日期: 2026-12-07
#include <catch2/catch_all.hpp>

#include "core/event_queue.hh"
#include "core/module_factory.hh"
#include "core/tlm_unit.hh"
#include "core/tlm_unit_packet_port.hh"

#include <nlohmann/json.hpp>

#include <cstdio>
#include <filesystem>
#include <fstream>
#include <functional>
#include <iterator>
#include <memory>
#include <optional>
#include <string>
#include <type_traits>
#include <vector>

#include <unistd.h>

using cpptlm::PacketDirection;
using cpptlm::TlmUnitPacketPortInitiator;
using cpptlm::TlmUnitPacketPortTarget;
using json = nlohmann::json;

namespace {

    // ── AC-6：方向参数不可省（编译期）──────────────────────────────────────────
    static_assert(std::is_constructible_v<TlmUnitPacketPortInitiator, std::string, EventQueue*,
                                          SimObject*, std::string, PacketDirection>,
                  "AC-6: 含方向参数必须可构造");
    static_assert(!std::is_constructible_v<TlmUnitPacketPortInitiator, std::string, EventQueue*,
                                           SimObject*, std::string>,
                  "AC-6: 不含方向参数必须不可构造（漏标 ⇒ 编译红）");

    /// 双向探针：两个 initiator（Request / Response）+ 两个 target（AC-3 的载体）
    class BidiProbe : public TlmUnit {
    public:
        explicit BidiProbe(const std::string& n, EventQueue* eq) : TlmUnit(n, eq) {
            req_out_ = new TlmUnitPacketPortInitiator(n + ".req_out", eq, this, n,
                                                      PacketDirection::Request);
            resp_out_ = new TlmUnitPacketPortInitiator(n + ".resp_out", eq, this, n,
                                                       PacketDirection::Response);
            req_in_ = new TlmUnitPacketPortTarget(n + ".req_in", eq, this, n);
            resp_in_ = new TlmUnitPacketPortTarget(n + ".resp_in", eq, this, n);
            auto& pm = getPortManager();
            pm.mirrorExistingDownstreamPort("req_out", req_out_);
            pm.mirrorExistingDownstreamPort("resp_out", resp_out_);
            pm.mirrorExistingUpstreamPort("req_in", req_in_);
            pm.mirrorExistingUpstreamPort("resp_in", resp_in_);
            // ADR-X.25 端口粒度判环：模块内部转发边（req_in→req_out；resp_in→resp_out）
            registerLogicEdge(req_in_, req_out_);
            registerLogicEdge(resp_out_, resp_in_);
        }
        ~BidiProbe() override {
            delete req_out_;
            delete resp_out_;
            delete req_in_;
            delete resp_in_;
        }
        std::string get_module_type() const override {
            return "BidiProbe";
        }

    private:
        TlmUnitPacketPortInitiator* req_out_ = nullptr;
        TlmUnitPacketPortInitiator* resp_out_ = nullptr;
        TlmUnitPacketPortTarget* req_in_ = nullptr;
        TlmUnitPacketPortTarget* resp_in_ = nullptr;
    };

    /// 裸 MasterPort（AC-8 的载体：TlmUnit 注册非 TlmUnitPacketPort 端口）
    class BareMaster : public MasterPort {
    public:
        explicit BareMaster(const std::string& n) : MasterPort(n) {
        }
        void tick() override {
        }
        bool recvResp(Packet*) override {
            return true;
        }
        uint64_t getCurrentCycle() const override {
            return 0;
        }
        SimObject* getOwner() override {
            return nullptr;
        }
    };

    /// 注册裸 MasterPort 的探针（AC-8）
    class BarePortProbe : public TlmUnit {
    public:
        explicit BarePortProbe(const std::string& n, EventQueue* eq) : TlmUnit(n, eq) {
            bare_ = new BareMaster(n + ".bare");
            getPortManager().mirrorExistingDownstreamPort("bare", bare_);
        }
        ~BarePortProbe() override {
            delete bare_;
        }
        std::string get_module_type() const override {
            return "BarePortProbe";
        }

    private:
        BareMaster* bare_ = nullptr;
    };

    /// 方向缺失的 initiator（AC-7 载体）：走 protected `MissingDirectionTag` 构造，
    /// 使 `direction()` 为空 —— 生产代码无法到达，仅测试可用。
    class NoDirPort : public TlmUnitPacketPortInitiator {
    public:
        NoDirPort(const std::string& n, EventQueue* eq, SimObject* owner, const std::string& unit)
            : TlmUnitPacketPortInitiator(n, eq, owner, unit, MissingDirectionTag{}) {
        }
    };

    /// 注册方向缺失端口的探针（AC-7）
    class NoDirProbe : public TlmUnit {
    public:
        explicit NoDirProbe(const std::string& n, EventQueue* eq) : TlmUnit(n, eq) {
            out_ = new NoDirPort(n + ".pkt_out", eq, this, n);
            getPortManager().mirrorExistingDownstreamPort("pkt_out", out_);
        }
        ~NoDirProbe() override {
            delete out_;
        }
        std::string get_module_type() const override {
            return "NoDirProbe";
        }

    private:
        NoDirPort* out_ = nullptr;
    };

    /// 非 TlmUnit 的普通 SimModule（AC-8 对照端：另一端非 TlmUnit ⇒ 不进环检测图，
    /// 因此只有「端点解析阶段」的端口级类型判定才能捕获裸端口）
    class PlainHost : public SimModule {
    public:
        explicit PlainHost(const std::string& n, EventQueue* eq) : SimModule(n, eq) {
            getPortManager().addUpstreamPort(this, {4}, {}, "in");
        }
    };

    void ensure_registered() {
        static bool g_registered = false;
        if (g_registered)
            return;
        ModuleFactory::registerModule<BidiProbe>("BidiProbe");
        ModuleFactory::registerModule<BarePortProbe>("BarePortProbe");
        ModuleFactory::registerModule<NoDirProbe>("NoDirProbe");
        ModuleFactory::registerModule<PlainHost>("PlainHost");
        g_registered = true;
    }

    struct FactoryRun {
        bool ok = false;
        std::string stderr_text;
        /// AC-5④：失败装配**不得**提交实例表（`instances = std::move(...)` 在环检测之后）
        std::size_t instance_count = 0;
    };

    // 用 dup/dup2 在 fd 层重定向 —— `freopen("/dev/stderr")` 在 stderr 本身是管道时
    // 无法恢复，会污染后续测试文件的 stderr 捕获（同 test_tlm_unit_packet_plane.cc 的做法）。
    std::string tmp_dir() {
        if (std::filesystem::exists("/tmp/opencode"))
            return "/tmp/opencode";
        return "/tmp";
    }

    std::string capture_stderr(const std::function<void()>& fn) {
        std::fflush(stderr);
        const int saved = dup(fileno(stderr));
        std::string tmpl = tmp_dir() + "/cpptlm_dcXXXXXX";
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

    FactoryRun run_factory(const json& cfg) {
        ensure_registered();
        FactoryRun r;
        EventQueue eq;
        r.stderr_text = capture_stderr([&] {
            ModuleFactory factory(&eq);
            r.ok = factory.instantiateAll(cfg);
            r.instance_count = factory.getAllInstances().size();
        });
        return r;
    }

    json bidi_cfg(const char* name) {
        return json{{"name", name}, {"type", "BidiProbe"}};
    }

    // ── PPR-18 取证辅助（AC-1 / AC-2 / AC-4 / AC-5）────────────────────────────
    std::size_t count_occurrences(const std::string& hay, const std::string& needle) {
        std::size_t n = 0;
        std::size_t pos = hay.find(needle);
        while (pos != std::string::npos) {
            ++n;
            pos = hay.find(needle, pos + needle.size());
        }
        return n;
    }

    std::vector<std::string> stderr_lines(const std::string& text) {
        std::vector<std::string> lines;
        std::size_t start = 0;
        while (start <= text.size()) {
            auto nl = text.find('\n', start);
            if (nl == std::string::npos) {
                if (start < text.size())
                    lines.push_back(text.substr(start));
                break;
            }
            lines.push_back(text.substr(start, nl - start));
            start = nl + 1;
        }
        return lines;
    }

    /// 每条「检测到环」报错里的路径节点（按 ` -> ` 分段）。
    /// ⛔ 必须分段取节点名，**不得**用子串匹配 —— `RqA` 会命中 `RqA2`（metis N10）。
    std::vector<std::vector<std::string>> cycle_paths(const std::string& text) {
        std::vector<std::vector<std::string>> out;
        for (const auto& line : stderr_lines(text)) {
            if (line.find("检测到环") == std::string::npos)
                continue;
            auto colon = line.rfind(": ");
            if (colon == std::string::npos)
                continue;
            const std::string rest = line.substr(colon + 2);
            std::vector<std::string> nodes;
            std::size_t start = 0;
            while (true) {
                auto sep = rest.find(" -> ", start);
                if (sep == std::string::npos) {
                    nodes.push_back(rest.substr(start));
                    break;
                }
                nodes.push_back(rest.substr(start, sep - start));
                start = sep + 4; // strlen(" -> ")
            }
            out.push_back(nodes);
        }
        return out;
    }

    bool path_uses_nodes(const std::vector<std::string>& nodes, const std::string& a,
                         const std::string& b) {
        // ADR-X.25 D25-4：端口粒度 witness（节点可为 `owner.port`）⇒ 按 owner 前缀匹配
        auto matches = [](const std::string& n, const std::string& owner) {
            return n == owner || (n.size() > owner.size() &&
                                  n.compare(0, owner.size(), owner) == 0 && n[owner.size()] == '.');
        };
        bool has_a = false, has_b = false;
        for (const auto& n : nodes) {
            has_a = has_a || matches(n, a);
            has_b = has_b || matches(n, b);
        }
        return has_a && has_b;
    }

} // namespace

// ── AC-7：方向缺失 ⇒ 装配期硬错误（运行期兜底）────────────────────────────
TEST_CASE("DC-AC7: 方向属性为空 ⇒ 装配期硬错误", "[tlm_unit][directional-cycle][ac7]") {
    // AC-6 已从编译期杜绝正常路径漏标；本用例覆盖「防御性兜底」：端口方向为空
    // （经 protected MissingDirectionTag 构造，生产不可达）时，环检测必须硬错误。
    auto r = run_factory(json{
        {"modules", json::array({json{{"name", "A"}, {"type", "NoDirProbe"}}, bidi_cfg("M")})},
        {"connections", json::array({json{{"src", "A.pkt_out"}, {"dst", "M.req_in"}}})},
    });
    INFO("stderr: " << r.stderr_text);
    REQUIRE_FALSE(r.ok);
    REQUIRE(r.stderr_text.find("缺方向属性") != std::string::npos);
}

// ── AC-5：纯函数契约 ───────────────────────────────────────────────────────
TEST_CASE("DC-AC5: 纯函数同输入同输出且不改入参", "[tlm_unit][directional-cycle][pure]") {
    using Edge = ModuleFactory::CycleEdge;
    std::vector<Edge> edges{{1, 2}, {2, 1}};
    const std::vector<Edge> snapshot = edges;

    auto a = ModuleFactory::detect_cycle(edges);
    auto b = ModuleFactory::detect_cycle(edges);
    REQUIRE(a.has_value());
    REQUIRE(a == b);
    REQUIRE(edges == snapshot);
}

// ── AC-12：纯函数覆盖矩阵 ─────────────────────────────────────────────────
TEST_CASE("DC-AC12: 覆盖矩阵（空图/单点/自环/2-环/3-环/多分量/跨子图）",
          "[tlm_unit][directional-cycle][matrix]") {
    using Edge = ModuleFactory::CycleEdge;
    REQUIRE_FALSE(ModuleFactory::detect_cycle({}).has_value());                 // 空图
    REQUIRE_FALSE(ModuleFactory::detect_cycle({Edge{7, 8}}).has_value());       // 单边（含单点）
    REQUIRE(ModuleFactory::detect_cycle({{1, 1}}).has_value());                 // 自环
    REQUIRE(ModuleFactory::detect_cycle({{1, 2}, {2, 1}}).has_value());         // 2-环
    REQUIRE(ModuleFactory::detect_cycle({{1, 2}, {2, 3}, {3, 1}}).has_value()); // 3-环
    REQUIRE_FALSE(ModuleFactory::detect_cycle({{1, 2}, {2, 3}}).has_value());   // 链
    REQUIRE_FALSE(ModuleFactory::detect_cycle({{1, 2}, {3, 4}}).has_value()); // 多连通分量（无环）
    // 同一节点跨两个方向子图：各自无环，合并即有环 ⇒ 证明「按方向子图分别判环」必要
    auto req = ModuleFactory::detect_cycle({{1, 2}});
    auto resp = ModuleFactory::detect_cycle({{2, 1}});
    auto merged = ModuleFactory::detect_cycle({{1, 2}, {2, 1}});
    REQUIRE_FALSE(req.has_value());
    REQUIRE_FALSE(resp.has_value());
    REQUIRE(merged.has_value());
}

TEST_CASE("DC-AC1: 两方向子图各含一环 ⇒ 分别报出（不合并）", "[tlm_unit][directional-cycle][ac1]") {
    using Edge = ModuleFactory::CycleEdge;
    auto req = ModuleFactory::detect_cycle({{1, 2}, {2, 1}});
    auto resp = ModuleFactory::detect_cycle({{3, 4}, {4, 3}});
    REQUIRE(req.has_value());
    REQUIRE(resp.has_value());
    REQUIRE(*req != *resp);
}

TEST_CASE("DC-AC2: 方向对调 ⇒ 落入同一子图成环", "[tlm_unit][directional-cycle][ac2]") {
    using Edge = ModuleFactory::CycleEdge;
    // 同一对端口，两条边同方向 ⇒ 同一子图 ⇒ 成环
    REQUIRE(ModuleFactory::detect_cycle({{1, 2}, {2, 1}}).has_value());
}

// ── AC-1（装配层决定性）：两方向子图各自都被检查 ──────────────────────────
TEST_CASE("DC-AC1-assembly: Request 子图成环 ⇒ 拒", "[tlm_unit][directional-cycle][ac1]") {
    auto r = run_factory(json{
        {"modules", json::array({bidi_cfg("A"), bidi_cfg("M")})},
        {"connections", json::array({
                            json{{"src", "A.req_out"}, {"dst", "M.req_in"}},
                            json{{"src", "M.req_out"}, {"dst", "A.req_in"}},
                        })},
    });
    INFO("stderr: " << r.stderr_text);
    REQUIRE_FALSE(r.ok);
    REQUIRE(r.stderr_text.find("环") != std::string::npos);
}

TEST_CASE("DC-AC1-assembly: Response 子图成环 ⇒ 也拒（证明 resp 子图被检查）",
          "[tlm_unit][directional-cycle][ac1]") {
    // 只查 Request 子图的实现会漏掉本形态 ⇒ 必红
    auto r = run_factory(json{
        {"modules", json::array({bidi_cfg("A"), bidi_cfg("M")})},
        {"connections", json::array({
                            json{{"src", "A.resp_out"}, {"dst", "M.resp_in"}},
                            json{{"src", "M.resp_out"}, {"dst", "A.resp_in"}},
                        })},
    });
    INFO("stderr: " << r.stderr_text);
    REQUIRE_FALSE(r.ok);
    REQUIRE(r.stderr_text.find("环") != std::string::npos);
}

// ── B-10 / AC-1 / AC-2 / AC-5：两个互不相交环 ⇒ **分别报出**（PPR-18）────────
TEST_CASE("DC-B9: 两个互不相交环（req 环 + resp 环）⇒ 分别报出（PPR-18 已满足）",
          "[tlm_unit][directional-cycle][b9]") {
    // 两个**互不相交**的方向子图环：req 2-环（RqA↔RqB）+ resp 2-环（RsC↔RsD）。
    // 端点均为 TlmUnitPacketPort* ⇒ 跨平面守卫不触发；分桶按 side_a 的 direction()
    //   ⇒ req 桶 2-环、resp 桶 2-环
    // PPR-18 已满足（`ADR-X.22` 2026-12-09 SU，`criterion=PPR-18`），原 tripwire 已消费。
    //   实现 = 两桶都检查、各自报出后才统一失败（⛔ 首环即 return）；顺序固定 Request → Response。
    auto r = run_factory(json{
        {"modules",
         json::array({bidi_cfg("RqA"), bidi_cfg("RqB"), bidi_cfg("RsC"), bidi_cfg("RsD")})},
        {"connections", json::array({
                            json{{"src", "RqA.req_out"}, {"dst", "RqB.req_in"}},
                            json{{"src", "RqB.req_out"}, {"dst", "RqA.req_in"}},
                            json{{"src", "RsC.resp_out"}, {"dst", "RsD.resp_in"}},
                            json{{"src", "RsD.resp_out"}, {"dst", "RsC.resp_in"}},
                        })},
    });
    INFO("stderr: " << r.stderr_text);
    REQUIRE_FALSE(r.ok);

    // AC-1（决定性）：恰 2 条报错；每条路径首尾同节点；两桶的环**都在**
    //   —— 以 `->` 分段做节点名等值匹配（⛔ 不用子串：`RqA` 会命中 `RqA2`）
    REQUIRE(count_occurrences(r.stderr_text, "检测到环") == 2);
    const auto paths = cycle_paths(r.stderr_text);
    REQUIRE(paths.size() == 2);
    for (const auto& p : paths) {
        REQUIRE(p.size() >= 3); // 至少 X -> Y -> X（⛔ 不假设环长）
        REQUIRE(p.front() == p.back());
    }
    bool has_req = false, has_resp = false;
    for (const auto& p : paths) {
        has_req = has_req || path_uses_nodes(p, "RqA", "RqB");
        has_resp = has_resp || path_uses_nodes(p, "RsC", "RsD");
    }
    REQUIRE(has_req);
    REQUIRE(has_resp);

    // AC-2：两方向标识各 1；附带断言 = Request 先于 Response（来源 = `ADR-X.22` SU
    //   `report_format`，⛔ 非 spec 行为契约 ⇒ 只在同进程同步打印下成立）
    REQUIRE(count_occurrences(r.stderr_text, "（Request）") == 1);
    REQUIRE(count_occurrences(r.stderr_text, "（Response）") == 1);
    REQUIRE(r.stderr_text.find("（Request）") < r.stderr_text.find("（Response）"));

    // AC-5：① 无双写前缀 ② 前缀行数 == 2 ③ 失败 ④ 实例表**未提交**
    REQUIRE(count_occurrences(r.stderr_text, "[ModuleFactory] [ModuleFactory]") == 0);
    REQUIRE(count_occurrences(r.stderr_text, "[ModuleFactory]") == 2);
    REQUIRE(r.instance_count == 0);
}

// ── AC-4：同桶多环 ⇒ 每桶**至多一个** witness（⛔ 不枚举同向全部环）─────────
TEST_CASE("DC-B9b: 同桶双环（均 Request）⇒ 只报 1 个 witness",
          "[tlm_unit][directional-cycle][b9][ac4]") {
    // 4 实例同桶双环（RqA↔RqB + RqC↔RqD）；若实现改为「枚举全部环」⇒ 本例必红
    auto r = run_factory(json{
        {"modules",
         json::array({bidi_cfg("RqA"), bidi_cfg("RqB"), bidi_cfg("RqC"), bidi_cfg("RqD")})},
        {"connections", json::array({
                            json{{"src", "RqA.req_out"}, {"dst", "RqB.req_in"}},
                            json{{"src", "RqB.req_out"}, {"dst", "RqA.req_in"}},
                            json{{"src", "RqC.req_out"}, {"dst", "RqD.req_in"}},
                            json{{"src", "RqD.req_out"}, {"dst", "RqC.req_in"}},
                        })},
    });
    INFO("stderr: " << r.stderr_text);
    REQUIRE_FALSE(r.ok);
    REQUIRE(count_occurrences(r.stderr_text, "检测到环（Request）") == 1);
    REQUIRE(count_occurrences(r.stderr_text, "（Response）") == 0);
    REQUIRE(r.instance_count == 0);
}

// ── AC-3：单桶正向（方向标识只出现对应那一个）──────────────────────────────
TEST_CASE("DC-B9c: 仅 Request 有环 ⇒ 只报（Request）", "[tlm_unit][directional-cycle][b9][ac3]") {
    auto r = run_factory(json{
        {"modules", json::array({bidi_cfg("A"), bidi_cfg("M")})},
        {"connections", json::array({
                            json{{"src", "A.req_out"}, {"dst", "M.req_in"}},
                            json{{"src", "M.req_out"}, {"dst", "A.req_in"}},
                        })},
    });
    INFO("stderr: " << r.stderr_text);
    REQUIRE_FALSE(r.ok);
    REQUIRE(count_occurrences(r.stderr_text, "检测到环") == 1);
    REQUIRE(count_occurrences(r.stderr_text, "（Request）") == 1);
    REQUIRE(count_occurrences(r.stderr_text, "（Response）") == 0);
    REQUIRE(count_occurrences(r.stderr_text, "[ModuleFactory]") == 1);
    REQUIRE(r.instance_count == 0);
}

TEST_CASE("DC-B9d: 仅 Response 有环 ⇒ 只报（Response）", "[tlm_unit][directional-cycle][b9][ac3]") {
    auto r = run_factory(json{
        {"modules", json::array({bidi_cfg("A"), bidi_cfg("M")})},
        {"connections", json::array({
                            json{{"src", "A.resp_out"}, {"dst", "M.resp_in"}},
                            json{{"src", "M.resp_out"}, {"dst", "A.resp_in"}},
                        })},
    });
    INFO("stderr: " << r.stderr_text);
    REQUIRE_FALSE(r.ok);
    REQUIRE(count_occurrences(r.stderr_text, "检测到环") == 1);
    REQUIRE(count_occurrences(r.stderr_text, "（Request）") == 0);
    REQUIRE(count_occurrences(r.stderr_text, "（Response）") == 1);
    REQUIRE(r.instance_count == 0);
}

// ── AC-3：装配层正例（合法双向对）─────────────────────────────────────────
TEST_CASE("DC-AC3: 合法双向单元对装配成功", "[tlm_unit][directional-cycle][ac3]") {
    auto r = run_factory(json{
        {"modules", json::array({bidi_cfg("A"), bidi_cfg("M")})},
        {"connections", json::array({
                            json{{"src", "A.req_out"}, {"dst", "M.req_in"}},
                            json{{"src", "M.resp_out"}, {"dst", "A.resp_in"}},
                        })},
    });
    INFO("stderr: " << r.stderr_text);
    REQUIRE(r.ok);
    REQUIRE(r.stderr_text.find("环") == std::string::npos);
}

// ── AC-4：装配层反例（两对都标 Request）──────────────────────────────────
TEST_CASE("DC-AC4: 两对同方向 ⇒ 硬错误含环路径", "[tlm_unit][directional-cycle][ac4]") {
    auto r = run_factory(json{
        {"modules", json::array({bidi_cfg("A"), bidi_cfg("M")})},
        {"connections", json::array({
                            json{{"src", "A.req_out"}, {"dst", "M.req_in"}},
                            json{{"src", "M.req_out"}, {"dst", "A.req_in"}},
                        })},
    });
    INFO("stderr: " << r.stderr_text);
    REQUIRE_FALSE(r.ok);
    REQUIRE(r.stderr_text.find("环") != std::string::npos);
}

// ── AC-8：端口级类型判定（裸端口 ⇒ 硬错误）───────────────────────────────
TEST_CASE("DC-AC8: TlmUnit 注册裸 MasterPort 连非 TlmUnit 模块 ⇒ 硬错误",
          "[tlm_unit][directional-cycle][ac8]") {
    // 另一端是**非** TlmUnit（PlainHost）⇒ 该 pair 不进环检测图 ⇒ 只有端点解析阶段的
    // 端口级类型判定能捕获；若把判定放在环检测图构造处 ⇒ 本形态漏报 ⇒ 必红。
    auto r = run_factory(json{
        {"modules", json::array({json{{"name", "A"}, {"type", "BarePortProbe"}},
                                 json{{"name", "H"}, {"type", "PlainHost"}}})},
        {"connections", json::array({json{{"src", "A.bare"}, {"dst", "H.in"}}})},
    });
    INFO("stderr: " << r.stderr_text);
    REQUIRE_FALSE(r.ok);
    REQUIRE(r.stderr_text.find("裸 MasterPort") != std::string::npos);
}

// ── AC-2（装配层）：同一对端口，方向属性对调 ⇒ 结果翻转 ────────────────────
TEST_CASE("DC-AC2-assembly: 仅第二个 initiator 方向不同 ⇒ 合法 vs 成环翻转",
          "[tlm_unit][directional-cycle][ac2]") {
    // 接线完全相同，唯一差别 = 第二条边的 initiator 方向（Response vs Request）。
    const json modules = json::array({bidi_cfg("A"), bidi_cfg("M")});
    // ① 方向不同（A.req_out=Request / M.resp_out=Response）⇒ 合法
    auto legal = run_factory(json{
        {"modules", modules},
        {"connections", json::array({
                            json{{"src", "A.req_out"}, {"dst", "M.req_in"}},
                            json{{"src", "M.resp_out"}, {"dst", "A.resp_in"}},
                        })},
    });
    // ② 改为同向（M.req_out=Request）⇒ 成环
    auto illegal = run_factory(json{
        {"modules", modules},
        {"connections", json::array({
                            json{{"src", "A.req_out"}, {"dst", "M.req_in"}},
                            json{{"src", "M.req_out"}, {"dst", "A.req_in"}},
                        })},
    });
    INFO("legal stderr: " << legal.stderr_text);
    INFO("illegal stderr: " << illegal.stderr_text);
    REQUIRE(legal.ok);
    REQUIRE(legal.stderr_text.find("环") == std::string::npos);
    REQUIRE_FALSE(illegal.ok);
    REQUIRE(illegal.stderr_text.find("环") != std::string::npos);
}

// ── AC-13：运行时被应答单元截断的环 ⇒ 装配期仍被拒（健全但不精确）──────────
TEST_CASE("DC-AC13: A→B→C→D→A（D→A 运行时实为响应，声明为 Request）⇒ 仍被拒",
          "[tlm_unit][directional-cycle][ac13]") {
    // 四条 req_out 声明为 Request ⇒ Request 子图 4-环 ⇒ 装配期拒绝。
    // 运行时 D 对 A 实际只回响应、不会无限循环，但装配期无法得知 ⇒ 显式期望「拒」。
    auto r = run_factory(json{
        {"modules", json::array({bidi_cfg("A"), bidi_cfg("B"), bidi_cfg("C"), bidi_cfg("D")})},
        {"connections", json::array({
                            json{{"src", "A.req_out"}, {"dst", "B.req_in"}},
                            json{{"src", "B.req_out"}, {"dst", "C.req_in"}},
                            json{{"src", "C.req_out"}, {"dst", "D.req_in"}},
                            json{{"src", "D.req_out"}, {"dst", "A.req_in"}},
                        })},
    });
    INFO("stderr: " << r.stderr_text);
    REQUIRE_FALSE(r.ok);
    REQUIRE(r.stderr_text.find("环") != std::string::npos);
}
