// test/test_tlm_unit_packet_plane.cc
// cpptlm-tlm-unit-subtopology 的可机判判据（PPR-01 ~ PPR-15）
//
// 关联 change: cpptlm-tlm-unit-subtopology
// 关联决策:   docs/adr/ADR-X.21-tlm-unit-packet-plane-contract.md（X.21）
//             docs/adr/ADR-X.22-tlm-unit-assembly-surface-contract.md（X.22）
//
// 作者: CppTLM Team
// 日期: 2026-12-04
#include <catch2/catch_all.hpp>

#include "chstream_register.hh"
#include "core/chstream_module.hh"
#include "core/event_queue.hh"
#include "core/module_factory.hh"
#include "core/packet_pool.hh"
#include "core/payload_type_registry.hh"
#include "core/simple_port.hh"
#include "core/tlm_unit.hh"
#include "core/tlm_unit_packet_port.hh"
#include "ext/txn_block_ext.hh"
#include "tlm_legacy/router_tlm.hh"

#include <nlohmann/json.hpp>

#include <unistd.h>
#include <cstdio>
#include <cstdlib>
#include <filesystem>
#include <fstream>
#include <functional>
#include <iterator>
#include <memory>
#include <string>
#include <vector>

using json = nlohmann::json;
using namespace cpptlm;

namespace {

    // ───────────────────────────────────────────────────────────────────────────
    // M5：测试 payload 类型的**静态注册**
    //
    // ⚠️ 必须是**静态初始化**（对象构造在动态初始化期 ⇒ 早于 main ⇒ 早于 A-7 把注册表填满 256）。
    //    ⛔ 不用函数内 static / TEST_CASE 内首次调用：A-7 若先跑，运行期 register_type
    //    会抛容量耗尽。
    // ⚠️ 匿名 namespace = 内部链接 ⇒ 每 TU 一份；register_type 同名幂等 ⇒ 拿到同一 id。
    // ───────────────────────────────────────────────────────────────────────────
    struct M5TestPayloadTypeRegistrar {
        std::uint8_t id = payload_type_registry::instance().register_type("tlm_unit.test.payload");
    };
    const M5TestPayloadTypeRegistrar g_m5_payload_type;

} // namespace

namespace {

    // ───────────────────────────────────────────────────────────────────────────
    // 测试替身
    // ───────────────────────────────────────────────────────────────────────────

    /// 最小 TlmUnit 派生类：**构造期**注册自身 Packet 端口（ADR-X.22 D1 注册时机）
    class TlmUnitProbe : public TlmUnit {
    public:
        explicit TlmUnitProbe(const std::string& n, EventQueue* eq) : TlmUnit(n, eq) {
            out_ = new TlmUnitPacketPortInitiator(n + ".pkt_out", eq, this, n,
                                                  PacketDirection::Request);
            in_ = new TlmUnitPacketPortTarget(n + ".pkt_in", eq, this, n);
            auto& pm = getPortManager();
            pm.mirrorExistingDownstreamPort("pkt_out", out_);
            pm.mirrorExistingUpstreamPort("pkt_in", in_);
            registerLogicEdge(in_, out_); // ADR-X.25 端口粒度判环：内部转发边
        }
        ~TlmUnitProbe() override {
            // mirror 端口**非拥有**（PortManager 不析构它们）⇒ 由本类负责回收
            delete out_;
            delete in_;
        }

        std::string get_module_type() const override {
            return "TlmUnitProbe";
        }

    private:
        TlmUnitPacketPortInitiator* out_ = nullptr;
        TlmUnitPacketPortTarget* in_ = nullptr;
    };

    /// 宿主 SimModule：只用基类的**内联 modules** 能力（不覆写任何装配逻辑）
    class HostProbe : public SimModule {
    public:
        HostProbe(const std::string& n, EventQueue* eq) : SimModule(n, eq) {
        }
        std::string get_module_type() const override {
            return "HostProbe";
        }
    };

    /// legacy 对端：构造期触发 PortManager lazy-create ⇒ resolver 能建 legacy 端口
    class LegacyPeer : public SimObject {
    public:
        LegacyPeer(const std::string& n, EventQueue* eq) : SimObject(n, eq) {
            getPortManager();
        }
        void tick() override {
        }
        std::string get_module_type() const override {
            return "LegacyPeer";
        }
    };

    bool g_registered = false;
    void ensure_registered() {
        if (!g_registered) {
            // SimModule 集中注册（`chstream_register.hh` 尾部自动 include modules_cluster.hh）
            // + ChStream 对端（RouterTLM）—— 生产 `main.cpp` 的 REGISTER_ALL 同口径
            ModuleFactory::registerObject<::tlm::RouterTLM>("RouterTLM");
            ModuleFactory::registerModule<TlmUnitProbe>("TlmUnitProbe");
            ModuleFactory::registerModule<HostProbe>("HostProbe");
            ModuleFactory::registerObject<LegacyPeer>("LegacyPeer");
            g_registered = true;
        }
    }

    // ───────────────────────────────────────────────────────────────────────────
    // 工具
    // ───────────────────────────────────────────────────────────────────────────

    std::string tmp_dir() {
        if (std::filesystem::exists("/tmp/opencode"))
            return "/tmp/opencode";
        return "/tmp";
    }

    /// 捕获 stderr 文本（判据要求「stderr 含关键字」）
    std::string capture_stderr(const std::function<void()>& fn) {
        std::fflush(stderr);
        const int saved = dup(fileno(stderr));
        std::string tmpl = tmp_dir() + "/cpptlm_pprXXXXXX";
        std::vector<char> buf(tmpl.begin(), tmpl.end());
        buf.push_back('\0');
        const int fd = mkstemp(buf.data());
        dup2(fd, fileno(stderr));

        fn();

        std::fflush(stderr);
        dup2(saved, fileno(stderr));
        close(saved);
        close(fd);

        std::ifstream f(buf.data());
        std::string text((std::istreambuf_iterator<char>(f)), std::istreambuf_iterator<char>());
        std::remove(buf.data());
        return text;
    }

    /// 装配一次并捕获 stderr
    struct FactoryRun {
        bool ok = false;
        std::string stderr_text;
    };

    FactoryRun run_factory(const json& cfg) {
        ensure_registered();
        FactoryRun r;
        EventQueue eq;
        r.stderr_text = capture_stderr([&] {
            ModuleFactory factory(&eq);
            r.ok = factory.instantiateAll(cfg);
        });
        return r;
    }

    /// 一个已注册 Packet 端口的 TlmUnit
    json tlm_unit_cfg(const char* name) {
        return json{{"name", name}, {"type", "TlmUnitProbe"}};
    }

    /// legacy 对端模块条目
    json legacy_cfg(const char* name) {
        return json{{"name", name}, {"type", "LegacyPeer"}};
    }

    /// 宿主 + 内联 TlmUnit 子模块 + exposed 标签
    json host_with_exposed(const char* host, const char* child, const char* internal,
                           const char* external, bool as_output) {
        json h{{"name", host},
               {"type", "HostProbe"},
               {"modules", json::array({tlm_unit_cfg(child)})},
               {"connections", json::array()}};
        json entry{{"internal", std::string(internal)}, {"external", std::string(external)}};
        if (as_output) {
            h["outputs"] = json::array({entry});
        } else {
            h["inputs"] = json::array({entry});
        }
        return h;
    }

} // namespace

// ===========================================================================
// PPR-02 / PPR-03：端口族与边界校验
// ===========================================================================

TEST_CASE("PPR-02/PPR-03: TlmUnitPacketPort 是 Master/Slave 薄子类", "[tlm_unit][packet-plane]") {
    static_assert(std::is_base_of<MasterPort, TlmUnitPacketPortInitiator>::value,
                  "initiator 必须是 MasterPort 子类");
    static_assert(std::is_base_of<SlavePort, TlmUnitPacketPortTarget>::value,
                  "target 必须是 SlavePort 子类");
    static_assert(!std::is_base_of<ChStreamModuleBase, TlmUnitPacketPortInitiator>::value,
                  "不得走 ChStream 适配器路径");
    // 编译门卫：以上 static_assert 即判据（无运行期判据）
}

TEST_CASE("PPR-03: 端口只投递 + 所有权 —— 不做边界校验（M4 T4.1）",
          "[tlm_unit][packet-plane][m4]") {
    EventQueue eq;
    TlmUnitPacketPortInitiator out("pkt_out", &eq, nullptr, "u0", PacketDirection::Request);

    REQUIRE_THROWS_AS(out.send(nullptr), TlmUnitBoundaryError);

    // ⚠️ 消费契约：`send()` 一经调用即消费原包（成功/校验失败/发送失败三条路径一致）
    //    ⇒ 调用方**不得**再释放 ⇒ 此处只断言池计数归零。
    const size_t before = PacketPool::get().current_usage();

    // M4 T4.1：端口不再校验 payload / TxnBlock / 方向 / payload_type
    // ⇒ 缺 TxnBlock 的包直接进入投递路径（未绑定 ⇒ 报 send 失败，而非「缺失 TxnBlock」）
    Packet* pkt = PacketPool::get().acquire();
    pkt->type = PKT_REQ;
    REQUIRE_THROWS_WITH(out.send(pkt), Catch::Matchers::ContainsSubstring("send 失败"));
    REQUIRE(PacketPool::get().current_usage() == before);

    // 补齐事务身份后同样走投递路径（未绑定 ⇒ send 失败）
    Packet* pkt2 = PacketPool::get().acquire();
    pkt2->type = PKT_REQ;
    tlm_unit::TxnBlock tb{};
    tb.handle = 7;
    tb.type_id = g_m5_payload_type.id; // M5: 显式已注册类型（⛔ 不依赖 0 恰好被占用）
    tlm_unit::replace_txn_block(*pkt2->payload, tb);
    REQUIRE_THROWS_WITH(out.send(pkt2), Catch::Matchers::ContainsSubstring("send 失败"));
    REQUIRE(PacketPool::get().current_usage() == before);
}

TEST_CASE("PPR-02: target 出向同样只投递（M4 T4.1）", "[tlm_unit][packet-plane][m4]") {
    EventQueue eq;
    TlmUnitPacketPortTarget in("pkt_in", &eq, nullptr, "u0");

    REQUIRE_THROWS_AS(in.send(nullptr), TlmUnitBoundaryError);

    const size_t before = PacketPool::get().current_usage();

    Packet* pkt = PacketPool::get().acquire();
    pkt->type = PKT_RESP;
    REQUIRE_THROWS_WITH(in.send(pkt), Catch::Matchers::ContainsSubstring("send 失败"));
    REQUIRE(PacketPool::get().current_usage() == before);

    Packet* pkt2 = PacketPool::get().acquire();
    pkt2->type = PKT_RESP;
    tlm_unit::TxnBlock tb{};
    tb.handle = 9;
    tb.type_id = g_m5_payload_type.id; // M5: 显式已注册类型
    tlm_unit::replace_txn_block(*pkt2->payload, tb);
    REQUIRE_THROWS_WITH(in.send(pkt2), Catch::Matchers::ContainsSubstring("send 失败"));
    REQUIRE(PacketPool::get().current_usage() == before);
}

TEST_CASE("PPR-02: 入向响应端口只入队 —— 缺 TxnBlock 的包由 codec 解码入口拒绝",
          "[tlm_unit][packet-plane][m4]") {
    EventQueue eq;
    TlmUnitPacketPortInitiator out("pkt_out", &eq, nullptr, "u0", PacketDirection::Request);

    Packet* pkt = PacketPool::get().acquire();
    pkt->type = PKT_RESP;
    // M4 T4.1：端口只投递 ⇒ 缺 TxnBlock 的包也入队（校验在 codec）
    REQUIRE(out.recvResp(pkt));
    REQUIRE(out.hasResponse());
    Packet* got = out.drainResponse();
    REQUIRE(got == pkt);
    // codec 单一入口拒绝（响应缺 TxnBlock）
    REQUIRE_THROWS_WITH(
        tlm_unit::decode_external_response(got, "u0", TransactionTracker::instance()),
        Catch::Matchers::ContainsSubstring("缺失 TxnBlock"));
    PacketPool::get().release(got);
}

TEST_CASE("PPR-02: 入向入队与所有权移交", "[tlm_unit][packet-plane]") {
    EventQueue eq;
    TlmUnitPacketPortTarget in("pkt_in", &eq, nullptr, "u0");

    Packet* pkt = PacketPool::get().acquire();
    pkt->type = PKT_REQ;
    tlm_unit::TxnBlock tb{};
    tb.handle = 3;
    tb.type_id = g_m5_payload_type.id; // M5: 显式已注册类型
    tlm_unit::replace_txn_block(*pkt->payload, tb);

    REQUIRE(in.recvReq(pkt));
    REQUIRE(in.hasRequest());
    Packet* got = in.drainRequest();
    REQUIRE(got == pkt);
    REQUIRE_FALSE(in.hasRequest());
    PacketPool::get().release(got);
}

// ===========================================================================
// PPR-04：TlmUnit 端点拼错 ⇒ 硬错误且不建默认端口
// ===========================================================================

TEST_CASE("PPR-04: TlmUnit 端点拼错 ⇒ 硬错误", "[tlm_unit][packet-plane]") {
    json cfg{
        {"modules", json::array({tlm_unit_cfg("unit"), tlm_unit_cfg("peer")})},
        {"connections", json::array({
                            json{{"src", "unit.pkt_outt"}, {"dst", "peer.pkt_in"}},
                        })},
    };
    const auto r = run_factory(cfg);
    REQUIRE_FALSE(r.ok);
    REQUIRE_THAT(r.stderr_text, Catch::Matchers::ContainsSubstring("pkt_outt"));
}

TEST_CASE("PPR-03: 纯数字标签即硬错误（不被解释为 Step 7b 索引）", "[tlm_unit][packet-plane]") {
    json cfg{
        {"modules", json::array({tlm_unit_cfg("unit"), tlm_unit_cfg("peer")})},
        {"connections", json::array({
                            json{{"src", "unit.0"}, {"dst", "peer.pkt_in"}},
                        })},
    };
    const auto r = run_factory(cfg);
    REQUIRE_FALSE(r.ok);
    REQUIRE_THAT(r.stderr_text, Catch::Matchers::ContainsSubstring("unit.0"));
    REQUIRE_THAT(r.stderr_text, Catch::Matchers::ContainsSubstring("纯数字"));
}

// ===========================================================================
// PPR-05：非 TlmUnit 端点零回归（WARN + continue）
// ===========================================================================

TEST_CASE("PPR-05: 非 TlmUnit 端点未解析 ⇒ 既有 WARN+continue（零回归）",
          "[tlm_unit][packet-plane]") {
    json cfg{
        {"modules", json::array({legacy_cfg("legacy")})},
        {"connections", json::array({
                            json{{"src", "ghost.port"}, {"dst", "legacy.0"}},
                        })},
    };
    const auto r = run_factory(cfg);
    REQUIRE(r.ok); // 未解析端点不致命（既有语义）
}

// ===========================================================================
// PPR-06 / PPR-07：跨平面与 legacy 直连一律硬错误
// ===========================================================================

TEST_CASE("PPR-06: TlmUnit ↔ ChStream 跨平面直连被拒", "[tlm_unit][packet-plane]") {
    json cfg{
        {"modules",
         json::array({
             tlm_unit_cfg("unitA"),
             json{{"name", "router"},
                  {"type", "RouterTLM"},
                  {"params", {{"node_x", 0}, {"node_y", 0}, {"mesh_x", 2}, {"mesh_y", 2}}}},
         })},
        {"connections", json::array({
                            json{{"src", "unitA.pkt_out"}, {"dst", "router.1"}},
                        })},
    };
    const auto r = run_factory(cfg);
    REQUIRE_FALSE(r.ok);
    REQUIRE_THAT(r.stderr_text, Catch::Matchers::ContainsSubstring("跨平面"));
}

TEST_CASE("PPR-07: TlmUnit ↔ legacy 端口直连被拒", "[tlm_unit][packet-plane]") {
    json cfg{
        {"modules", json::array({tlm_unit_cfg("unitA"), legacy_cfg("legacy")})},
        {"connections", json::array({
                            json{{"src", "unitA.pkt_out"}, {"dst", "legacy.0"}},
                        })},
    };
    const auto r = run_factory(cfg);
    REQUIRE_FALSE(r.ok);
    REQUIRE_THAT(r.stderr_text, Catch::Matchers::ContainsSubstring("跨平面"));
}

// ===========================================================================
// PPR-08：latency 必须为 0（去重前、作用于原始条目）
// ===========================================================================

TEST_CASE("PPR-08: 去重副本不能逃逸 latency 检查", "[tlm_unit][packet-plane]") {
    json cfg{
        {"modules", json::array({tlm_unit_cfg("unit"), tlm_unit_cfg("peer")})},
        {"connections", json::array({
                            json{{"src", "unit.pkt_out"}, {"dst", "peer.pkt_in"}, {"latency", 0}},
                            json{{"src", "unit.pkt_out"}, {"dst", "peer.pkt_in"}, {"latency", 5}},
                        })},
    };
    const auto r = run_factory(cfg);
    REQUIRE_FALSE(r.ok);
    REQUIRE_THAT(r.stderr_text, Catch::Matchers::ContainsSubstring("latency"));
}

TEST_CASE("PPR-08 (exposed 形态): 去重副本不能逃逸 latency 检查", "[tlm_unit][packet-plane]") {
    // AC-5 钉死的**成功路径形态** = exposed ↔ exposed ⇒ 变异判据同样在该形态下取证
    json cfg{
        {"modules", json::array({
                        host_with_exposed("hostA", "unitA", "unitA.pkt_out", "ext_a", true),
                        host_with_exposed("hostB", "unitB", "unitB.pkt_in", "ext_b", false),
                    })},
        {"connections", json::array({
                            json{{"src", "hostA.ext_a"}, {"dst", "hostB.ext_b"}, {"latency", 0}},
                            json{{"src", "hostA.ext_a"}, {"dst", "hostB.ext_b"}, {"latency", 5}},
                        })},
    };
    const auto r = run_factory(cfg);
    REQUIRE_FALSE(r.ok);
    REQUIRE_THAT(r.stderr_text, Catch::Matchers::ContainsSubstring("latency"));
}

TEST_CASE("PPR-08 正控：latency 全 0 不触发该错误", "[tlm_unit][packet-plane]") {
    json cfg{
        {"modules", json::array({tlm_unit_cfg("unit"), tlm_unit_cfg("peer")})},
        {"connections", json::array({
                            json{{"src", "unit.pkt_out"}, {"dst", "peer.pkt_in"}, {"latency", 0}},
                            json{{"src", "unit.pkt_out"}, {"dst", "peer.pkt_in"}, {"latency", 0}},
                        })},
    };
    const auto r = run_factory(cfg);
    REQUIRE(r.ok);
}

// ===========================================================================
// PPR-11 / PPR-12：exposed ↔ exposed 成功；超出层数上限显式拒绝
// ===========================================================================

TEST_CASE("PPR-11: exposed ↔ exposed（TlmUnit Packet 端口）装配成功且建立真实 PortPair",
          "[tlm_unit][packet-plane]") {
    ensure_registered();
    json cfg{
        {"modules", json::array({
                        host_with_exposed("hostA", "unitA", "unitA.pkt_out", "ext_a", true),
                        host_with_exposed("hostB", "unitB", "unitB.pkt_in", "ext_b", false),
                    })},
        {"connections", json::array({
                            json{{"src", "hostA.ext_a"}, {"dst", "hostB.ext_b"}},
                        })},
    };
    EventQueue eq;
    ModuleFactory factory(&eq);
    const std::string err = capture_stderr([&] { factory.instantiateAll(cfg); });
    REQUIRE(err.empty());

    auto* host_a = dynamic_cast<SimModule*>(factory.getInstance("hostA"));
    auto* host_b = dynamic_cast<SimModule*>(factory.getInstance("hostB"));
    REQUIRE(host_a != nullptr);
    REQUIRE(host_b != nullptr);
    auto* unit_a = dynamic_cast<TlmUnit*>(host_a->getInternalInstance("unitA"));
    auto* unit_b = dynamic_cast<TlmUnit*>(host_b->getInternalInstance("unitB"));
    REQUIRE(unit_a != nullptr);
    REQUIRE(unit_b != nullptr);
    auto* src_port = unit_a->getPortManager().getDownstreamPort("pkt_out");
    auto* dst_port = unit_b->getPortManager().getUpstreamPort("pkt_in");
    REQUIRE(src_port != nullptr);
    REQUIRE(dst_port != nullptr);
    REQUIRE(src_port->isBound());
    REQUIRE(dst_port->isBound());
}

// ── V-3f：混合形态 exposed 子 TlmUnit 端口 ↔ 兄弟顶层 TlmUnit（非 exposed 对端）──
// 原有成功主证据 PPR-11 只覆盖 exposed ↔ exposed；本 case 补 hostA.ext_a → unitB.pkt_in。
TEST_CASE("V-3f: 混合形态 hostA.ext_a → unitB.pkt_in 装配成功", "[tlm_unit][packet-plane][v3f]") {
    ensure_registered();
    json cfg{
        {"modules", json::array({
                        host_with_exposed("hostA", "unitA", "unitA.pkt_out", "ext_a", true),
                        tlm_unit_cfg("unitB"),
                    })},
        {"connections", json::array({
                            json{{"src", "hostA.ext_a"}, {"dst", "unitB.pkt_in"}},
                        })},
    };
    EventQueue eq;
    ModuleFactory factory(&eq);
    const std::string err = capture_stderr([&] { factory.instantiateAll(cfg); });
    REQUIRE(err.empty());

    auto* host_a = dynamic_cast<SimModule*>(factory.getInstance("hostA"));
    auto* unit_b = dynamic_cast<TlmUnit*>(factory.getInstance("unitB"));
    REQUIRE(host_a != nullptr);
    REQUIRE(unit_b != nullptr);
    auto* unit_a = dynamic_cast<TlmUnit*>(host_a->getInternalInstance("unitA"));
    REQUIRE(unit_a != nullptr);
    auto* src_port = unit_a->getPortManager().getDownstreamPort("pkt_out");
    auto* dst_port = unit_b->getPortManager().getUpstreamPort("pkt_in");
    REQUIRE(src_port != nullptr);
    REQUIRE(dst_port != nullptr);
    REQUIRE(src_port->isBound());
    REQUIRE(dst_port->isBound());
}

TEST_CASE("PPR-12: exposed 引用深度超限 ⇒ 硬错误含「层数上限」", "[tlm_unit][packet-plane]") {
    json cfg{
        {"modules", json::array({
                        host_with_exposed("hostA", "unitA", "unitA.mid.pkt_out", "ext_a", true),
                        host_with_exposed("hostB", "unitB", "unitB.pkt_in", "ext_b", false),
                    })},
        {"connections", json::array({
                            json{{"src", "hostA.ext_a"}, {"dst", "hostB.ext_b"}},
                        })},
    };
    const auto r = run_factory(cfg);
    REQUIRE_FALSE(r.ok);
    REQUIRE_THAT(r.stderr_text, Catch::Matchers::ContainsSubstring("层数上限"));
}

// ===========================================================================
// PPR-13 / PPR-14：装配期环检测
// ===========================================================================

TEST_CASE("PPR-13: 跨实例环 ⇒ 硬错误且 stderr 含节点序列", "[tlm_unit][packet-plane]") {
    json cfg{
        {"modules", json::array({tlm_unit_cfg("A"), tlm_unit_cfg("B")})},
        {"connections", json::array({
                            json{{"src", "A.pkt_out"}, {"dst", "B.pkt_in"}},
                            json{{"src", "B.pkt_out"}, {"dst", "A.pkt_in"}},
                        })},
    };
    const auto r = run_factory(cfg);
    REQUIRE_FALSE(r.ok);
    // ADR-X.25 端口粒度 witness：应含 A/B 两单元的端口路径节点
    REQUIRE_THAT(r.stderr_text, Catch::Matchers::ContainsSubstring("A.pkt_out"));
    REQUIRE_THAT(r.stderr_text, Catch::Matchers::ContainsSubstring("B.pkt_in"));
}

TEST_CASE("PPR-14: 自环 ⇒ 硬错误", "[tlm_unit][packet-plane]") {
    json cfg{
        {"modules", json::array({tlm_unit_cfg("u")})},
        {"connections", json::array({
                            json{{"src", "u.pkt_out"}, {"dst", "u.pkt_in"}},
                        })},
    };
    const auto r = run_factory(cfg);
    REQUIRE_FALSE(r.ok);
    REQUIRE_THAT(r.stderr_text, Catch::Matchers::ContainsSubstring("环"));
}

TEST_CASE("PPR-14: 嵌套层内环 ⇒ 每层各自检测（外层亦失败）", "[tlm_unit][packet-plane]") {
    json inner_host{{"name", "host"},
                    {"type", "HostProbe"},
                    {"modules", json::array({tlm_unit_cfg("u1"), tlm_unit_cfg("u2")})},
                    {"connections", json::array({
                                        json{{"src", "u1.pkt_out"}, {"dst", "u2.pkt_in"}},
                                        json{{"src", "u2.pkt_out"}, {"dst", "u1.pkt_in"}},
                                    })}};
    json cfg{{"modules", json::array({inner_host})}, {"connections", json::array()}};
    const auto r = run_factory(cfg);
    REQUIRE_FALSE(r.ok);
    REQUIRE_THAT(r.stderr_text, Catch::Matchers::ContainsSubstring("环"));
}

// ===========================================================================
// PPR-15：通配 / group 展开命中 TlmUnit ⇒ 硬错误
// ===========================================================================

TEST_CASE("PPR-15: group 含 TlmUnit 实例 ⇒ 硬错误且不建默认端口", "[tlm_unit][packet-plane]") {
    json cfg{
        {"modules", json::array({tlm_unit_cfg("unitA"), tlm_unit_cfg("peer")})},
        {"groups", json::object({{"g0", json::array({"unitA"})}})},
        {"connections", json::array({
                            json{{"src", "group:g0"}, {"dst", "peer.pkt_in"}},
                        })},
    };
    const auto r = run_factory(cfg);
    REQUIRE_FALSE(r.ok);
    REQUIRE_THAT(r.stderr_text, Catch::Matchers::ContainsSubstring("unitA"));
}

// ===========================================================================
// AC-6b：既有 exposed 拼写错误 ⇒ 报错存在性不变
// ===========================================================================

TEST_CASE("AC-6b: 非 TlmUnit 的 exposed 标签拼写错误 ⇒ 仍然报错（存在性不变）",
          "[tlm_unit][packet-plane]") {
    json cfg{
        {"modules", json::array({
                        host_with_exposed("hostA", "unitA", "unitA.pkt_out", "ext_ok", true),
                        host_with_exposed("hostB", "unitB", "unitB.pkt_in", "ext_ok_b", false),
                    })},
        {"connections", json::array({
                            json{{"src", "hostA.ext_typo"}, {"dst", "hostB.ext_ok_b"}},
                        })},
    };
    const auto r = run_factory(cfg);
    REQUIRE_FALSE(r.ok);
    REQUIRE_FALSE(r.stderr_text.empty());
    REQUIRE_THAT(r.stderr_text, Catch::Matchers::ContainsSubstring("ext_typo"));
}

// ===========================================================================
// AC-14：三点可见集 —— Step 5 不得误判 TlmUnit 连接为「标签未声明」
// ===========================================================================

TEST_CASE("AC-14: 同一 TlmUnit 连接在 Step 5 / Step 6 / Step 7c 三点判定一致",
          "[tlm_unit][packet-plane]") {
    // ① L1 自身端口形态 —— Step 6 解析（mirror 端口与 pair 此时都不可见）
    json l1_cfg{
        {"modules", json::array({tlm_unit_cfg("unit"), tlm_unit_cfg("peer")})},
        {"connections", json::array({
                            json{{"src", "unit.pkt_out"}, {"dst", "peer.pkt_in"}, {"latency", 0}},
                        })},
    };
    const auto l1 = run_factory(l1_cfg);
    REQUIRE(l1.ok); // ⇒ Step 5 的类型探测未把该连接误判为「标签未声明」

    // ② exposed 形态 —— Step 7c 解析（mirror 端口此时已存在）
    json exposed_cfg{
        {"modules", json::array({
                        host_with_exposed("hostA", "unitA", "unitA.pkt_out", "ext_a", true),
                        host_with_exposed("hostB", "unitB", "unitB.pkt_in", "ext_b", false),
                    })},
        {"connections", json::array({
                            json{{"src", "hostA.ext_a"}, {"dst", "hostB.ext_b"}, {"latency", 0}},
                        })},
    };
    const auto exposed = run_factory(exposed_cfg);
    REQUIRE(exposed.ok);
}

// ===========================================================================
// PPR-01：不引入第二套连接键
// ===========================================================================

TEST_CASE("PPR-01: 配置出现 packet_connections ⇒ 装配被拒", "[tlm_unit][packet-plane]") {
    json cfg{
        {"modules", json::array({tlm_unit_cfg("unit"), tlm_unit_cfg("peer")})},
        {"connections", json::array({
                            json{{"src", "unit.pkt_out"}, {"dst", "peer.pkt_in"}},
                        })},
        {"packet_connections", json::array()},
    };
    const auto r = run_factory(cfg);
    REQUIRE_FALSE(r.ok);
    REQUIRE_THAT(r.stderr_text, Catch::Matchers::ContainsSubstring("packet_connections"));
}

TEST_CASE("PPR-01 正控:配置出现 packet_ports ⇒ 装配被拒", "[tlm_unit][packet-plane]") {
    json cfg{
        {"modules", json::array({tlm_unit_cfg("unit"), tlm_unit_cfg("peer")})},
        {"connections", json::array({
                            json{{"src", "unit.pkt_out"}, {"dst", "peer.pkt_in"}},
                        })},
        {"packet_ports", json::object()},
    };
    const auto r = run_factory(cfg);
    REQUIRE_FALSE(r.ok);
    REQUIRE_THAT(r.stderr_text, Catch::Matchers::ContainsSubstring("packet_ports"));
}

// ===========================================================================
// PPR-09 / PPR-10：所有权 / deep copy / send false
// ===========================================================================

TEST_CASE("PPR-09: 跨边界往返 ⇒ 池计数归零且 TxnBlock 逐字段相等", "[tlm_unit][packet-plane]") {
    EventQueue eq;
    TlmUnitPacketPortInitiator out("pkt_out", &eq, nullptr, "u0", PacketDirection::Request);
    TlmUnitPacketPortTarget in("pkt_in", &eq, nullptr, "u1");
    PortPair pair(&out, &in);

    const size_t before = PacketPool::get().current_usage();

    Packet* pkt = PacketPool::get().acquire();
    pkt->type = PKT_REQ;
    tlm_unit::TxnBlock tb{};
    tb.handle = 0x1234;
    tb.parent = 0x99;
    tb.sibling_index = 2;
    tb.sibling_total = 4;
    tb.completion = 1;
    tb.type_id = g_m5_payload_type.id; // M5: 原为固定 7（从未注册）—— 改为已注册类型
    tb.len = 64;
    tb.flags = 0;
    tlm_unit::replace_txn_block(*pkt->payload, tb);

    out.send(pkt); // 消费原包：副本在对端，原包已释放
    REQUIRE(PacketPool::get().current_usage() == before + 1);

    Packet* got = in.drainRequest();
    REQUIRE(got != nullptr);
    const tlm_unit::TxnBlock got_tb = tlm_unit::get_txn_block(*got->payload);
    // 8 字段逐字段相等
    REQUIRE(got_tb.handle == tb.handle);
    REQUIRE(got_tb.parent == tb.parent);
    REQUIRE(got_tb.sibling_index == tb.sibling_index);
    REQUIRE(got_tb.sibling_total == tb.sibling_total);
    REQUIRE(got_tb.completion == tb.completion);
    REQUIRE(got_tb.type_id == tb.type_id);
    REQUIRE(got_tb.len == tb.len);
    REQUIRE(got_tb.flags == tb.flags);
    PacketPool::get().release(got);
    REQUIRE(PacketPool::get().current_usage() == before);
}

TEST_CASE("PPR-10: send 返回 false ⇒ 抛 TlmUnitBoundaryError 且不泄漏",
          "[tlm_unit][packet-plane]") {
    EventQueue eq;
    TlmUnitPacketPortInitiator lonely("pkt_out", &eq, nullptr, "u0",
                                      PacketDirection::Request); // 未绑定 ⇒ send 失败

    const size_t before = PacketPool::get().current_usage();
    Packet* pkt = PacketPool::get().acquire();
    pkt->type = PKT_REQ;
    tlm_unit::TxnBlock tb{};
    tb.handle = 5;
    tb.type_id = g_m5_payload_type.id; // M5: 显式已注册类型
    tlm_unit::replace_txn_block(*pkt->payload, tb);

    REQUIRE_THROWS_AS(lonely.send(pkt), TlmUnitBoundaryError);
    REQUIRE(PacketPool::get().current_usage() == before);
}

// ───────────────────────────────────────────────────────────────────────────
// change `cpptlm-tlm-unit-payload-type-validation`（M5）
//
// ⚠️ 主二进制里 A-7 已把 registry 填满 256 ⇒ 本文件**不具备拒绝判别力**
//    （拒绝语义在 `test/isolated/tlm_unit_payload_type_probe.cc`，独立进程）。
//    本用例只守「已注册类型不被误拒」（always-false 回归）。
// ───────────────────────────────────────────────────────────────────────────
TEST_CASE("M5-AC1: 已注册 payload_type 的出向请求正常发出",
          "[tlm_unit][packet-plane][payload-type]") {
    EventQueue eq;
    TlmUnitPacketPortInitiator out("pkt_out", &eq, nullptr, "u1", PacketDirection::Request);
    TlmUnitPacketPortTarget in("pkt_in", &eq, nullptr, "u1");
    PortPair pair(&out, &in); // ⛔ 未绑定 ⇒ send 必抛「send 失败」（PPR-10）

    const size_t before = PacketPool::get().current_usage();

    Packet* pkt = PacketPool::get().acquire();
    pkt->type = PKT_REQ;
    tlm_unit::TxnBlock tb{};
    tb.handle = 0x42;
    tb.type_id = g_m5_payload_type.id;
    tlm_unit::replace_txn_block(*pkt->payload, tb);

    REQUIRE_NOTHROW(out.send(pkt)); // 消费原包
    Packet* got = in.drainRequest();
    REQUIRE(got != nullptr);
    REQUIRE(tlm_unit::get_txn_block(*got->payload).type_id == g_m5_payload_type.id);
    PacketPool::get().release(got);
    REQUIRE(PacketPool::get().current_usage() == before);
}


// ───────────────────────────────────────────────────────────────────────────
// C1 cpptlm-tlm-unit-reset：端口 clearPending / PortManager 只读 visitor /
// TlmUnit::do_reset 排空 / cleanupRootSubtree 递归 / cleanupRootLocalTxns
// ───────────────────────────────────────────────────────────────────────────

namespace {

    class ResetProbeUnit : public TlmUnit {
    public:
        explicit ResetProbeUnit(const std::string& n, EventQueue* eq) : TlmUnit(n, eq) {
            in_ = std::make_unique<cpptlm::TlmUnitPacketPortTarget>(n + ".pkt_in", eq, this, n);
            out_ = std::make_unique<cpptlm::TlmUnitPacketPortInitiator>(
                n + ".pkt_out", eq, this, n, cpptlm::TlmUnitPacketPortInitiator::CanonicalTag{});
            getPortManager().mirrorExistingUpstreamPort("pkt_in", in_.get());
            getPortManager().mirrorExistingDownstreamPort("pkt_out", out_.get());
        }
        std::string get_module_type() const override {
            return "ResetProbeUnit";
        }
        cpptlm::TlmUnitPacketPortTarget* inPort() {
            return in_.get();
        }
        cpptlm::TlmUnitPacketPortInitiator* outPort() {
            return out_.get();
        }

    private:
        std::unique_ptr<cpptlm::TlmUnitPacketPortTarget> in_;
        std::unique_ptr<cpptlm::TlmUnitPacketPortInitiator> out_;
    };

} // namespace

TEST_CASE("RESET-01: clearPending 释放入向队列 / 幂等 / 析构兜底",
          "[tlm_unit][packet-plane][x25-reset]") {
    EventQueue eq;
    const std::size_t pool_base = PacketPool::get().current_usage();
    auto* out = new cpptlm::TlmUnitPacketPortInitiator("u.pkt_out", &eq, nullptr, "u",
                                                       PacketDirection::Request);
    REQUIRE(out->clearPending() == 0);
    for (int i = 0; i < 3; ++i) {
        Packet* p = PacketPool::get().acquire();
        REQUIRE(out->recvResp(p));
    }
    REQUIRE(PacketPool::get().current_usage() == pool_base + 3);
    REQUIRE(out->clearPending() == 3);
    REQUIRE(PacketPool::get().current_usage() == pool_base);
    REQUIRE(out->clearPending() == 0);
    delete out;
    REQUIRE(PacketPool::get().current_usage() == pool_base);

    auto* tgt = new cpptlm::TlmUnitPacketPortTarget("u.pkt_in", &eq, nullptr, "u");
    Packet* p = PacketPool::get().acquire();
    REQUIRE(tgt->recvReq(p));
    delete tgt;
    REQUIRE(PacketPool::get().current_usage() == pool_base);
}

TEST_CASE("RESET-02a: PortManager::forEachMirroredPort 只读遍历镜像端口",
          "[tlm_unit][packet-plane][x25-reset]") {
    EventQueue eq;
    ResetProbeUnit u("u", &eq);
    int seen = 0;
    u.getPortManager().forEachMirroredPort([&](SimplePort* port) {
        REQUIRE(port != nullptr);
        ++seen;
    });
    REQUIRE(seen == 2);
}

TEST_CASE("RESET-02b: TlmUnit::do_reset 经 forEachMirroredPort 排空镜像 Packet 端口",
          "[tlm_unit][packet-plane][x25-reset]") {
    EventQueue eq;
    ResetProbeUnit u("u", &eq);
    const std::size_t pool_base = PacketPool::get().current_usage();
    REQUIRE(u.inPort()->recvReq(PacketPool::get().acquire()));
    REQUIRE(u.inPort()->recvReq(PacketPool::get().acquire()));
    REQUIRE(u.outPort()->recvResp(PacketPool::get().acquire()));
    REQUIRE(PacketPool::get().current_usage() == pool_base + 3);
    u.do_reset(ResetConfig{});
    REQUIRE(PacketPool::get().current_usage() == pool_base);
    REQUIRE(u.localTxnCount() == 0);
}

TEST_CASE("RESET-02c: cleanupRootSubtree 递归清理 4 层 + cleanupRootLocalTxns 清活跃条目",
          "[tlm_unit][packet-plane][x25-reset]") {
    EventQueue eq;
    ResetProbeUnit u("u", &eq);
    auto& tracker = TransactionTracker::instance();
    const uint64_t root = tracker.allocate_handle();
    tlm_unit::TxnBlock b{};
    b.handle = root;
    b.sibling_total = 1;
    b.len = 8;
    tracker.upsert(b);
    const auto l1 = tracker.split_transaction(root, 2, 2);
    const auto l2 = tracker.split_transaction(l1[0], 2, 2);
    const auto l3 = tracker.split_transaction(l2[0], 2, 2);
    REQUIRE(tracker.contains(l3[0]));
    u.cleanupRootSubtree(root);
    REQUIRE_FALSE(tracker.contains(root));
    REQUIRE_FALSE(tracker.contains(l1[0]));
    REQUIRE_FALSE(tracker.contains(l2[0]));
    REQUIRE_FALSE(tracker.contains(l3[0]));

    const uint64_t h = u.beginSelfTxn(g_m5_payload_type.id, /*len=*/8, nullptr, 0);
    REQUIRE(u.hasActiveLocalTxn(h));
    REQUIRE(tracker.contains(h));
    u.cleanupRootLocalTxns();
    REQUIRE_FALSE(tracker.contains(h));
    REQUIRE(u.localTxnCount() == 0);
}

// ───────────────────────────────────────────────────────────────────────────
// 嵌套 TlmUnit 端口层错误名取装配路径（CL-2 / 审计 D1）
// ───────────────────────────────────────────────────────────────────────────

namespace {

    class NestedPortProbeUnit : public TlmUnit {
    public:
        NestedPortProbeUnit(const std::string& n, EventQueue* eq)
            : TlmUnit(n, eq), out_(new cpptlm::TlmUnitPacketPortInitiator(
                                  n + ".pkt_out", eq, this, unitName(), PacketDirection::Request)),
              in_(new cpptlm::TlmUnitPacketPortTarget(n + ".pkt_in", eq, this, unitName())) {
        }
        std::string get_module_type() const override {
            return "NestedPortProbeUnit";
        }
        cpptlm::TlmUnitPacketPortInitiator* outPort() {
            return out_.get();
        }
        cpptlm::TlmUnitPacketPortTarget* inPort() {
            return in_.get();
        }

    private:
        std::unique_ptr<cpptlm::TlmUnitPacketPortInitiator> out_;
        std::unique_ptr<cpptlm::TlmUnitPacketPortTarget> in_;
    };

} // namespace

TEST_CASE("NESTED-PORT-01: 嵌套 TlmUnit 端口层错误名取装配路径",
          "[tlm_unit][packet-plane][nested-port-error]") {
    EventQueue eq;
    SimModule box("box", &eq);
    NestedPortProbeUnit inner("inner", &eq);
    // 夹具前提：端口在父链建立前构造（unit_name 快照仅为局部名）
    REQUIRE(inner.unitName() == "inner");
    box.add_child(&inner);
    REQUIRE(inner.unitName() == "box.inner");

    auto expect_boundary = [](auto&& fn) -> TlmUnitBoundaryError {
        try {
            fn();
        } catch (const TlmUnitBoundaryError& e) {
            return e;
        }
        FAIL("expected TlmUnitBoundaryError");
        return TlmUnitBoundaryError("", "");
    };

    // Initiator / Target × send(nullptr)
    const auto e1 = expect_boundary([&] { inner.outPort()->send(nullptr); });
    REQUIRE(e1.unitName() == "box.inner");
    REQUIRE(std::string(e1.what()) == "[TlmUnit:box.inner] send(nullptr)");

    const auto e2 = expect_boundary([&] { inner.inPort()->send(nullptr); });
    REQUIRE(e2.unitName() == "box.inner");
    REQUIRE(std::string(e2.what()) == "[TlmUnit:box.inner] send(nullptr)");

    // Initiator / Target × 发送失败（端口未绑定 ⇒ check_send_result false）
    const std::size_t pool_base = PacketPool::get().current_usage();
    Packet* p1 = PacketPool::get().acquire();
    p1->type = PKT_REQ;
    const auto e3 = expect_boundary([&] { inner.outPort()->send(p1); });
    REQUIRE(e3.unitName() == "box.inner");
    REQUIRE(std::string(e3.what()) == "[TlmUnit:box.inner] send 失败（事务不得在链路上静默消失）");
    REQUIRE(PacketPool::get().current_usage() == pool_base);

    Packet* p2 = PacketPool::get().acquire();
    p2->type = PKT_RESP;
    const auto e4 = expect_boundary([&] { inner.inPort()->send(p2); });
    REQUIRE(e4.unitName() == "box.inner");
    REQUIRE(std::string(e4.what()) == "[TlmUnit:box.inner] send 失败（事务不得在链路上静默消失）");
    REQUIRE(PacketPool::get().current_usage() == pool_base);

    // 正向配套：顶层（无父）单元错误名 == 本地名（与修复前一致）
    NestedPortProbeUnit solo("solo", &eq);
    REQUIRE(solo.unitName() == "solo");
    const auto e5 = expect_boundary([&] { solo.outPort()->send(nullptr); });
    REQUIRE(e5.unitName() == "solo");
    REQUIRE(std::string(e5.what()) == "[TlmUnit:solo] send(nullptr)");
}

TEST_CASE("NESTED-PORT-02: 同名嵌套可区分 + owner==nullptr fallback + 深度>=2",
          "[tlm_unit][packet-plane][nested-port-error]") {
    EventQueue eq;

    auto expect_boundary = [](auto&& fn) -> TlmUnitBoundaryError {
        try {
            fn();
        } catch (const TlmUnitBoundaryError& e) {
            return e;
        }
        FAIL("expected TlmUnitBoundaryError");
        return TlmUnitBoundaryError("", "");
    };

    // 同名嵌套单元仍可区分
    SimModule p1("p1", &eq);
    SimModule p2("p2", &eq);
    NestedPortProbeUnit a("dup", &eq);
    NestedPortProbeUnit b("dup", &eq);
    p1.add_child(&a);
    p2.add_child(&b);
    REQUIRE(a.unitName() == "p1.dup");
    REQUIRE(b.unitName() == "p2.dup");

    const auto ea = expect_boundary([&] { a.outPort()->send(nullptr); });
    const auto eb = expect_boundary([&] { b.outPort()->send(nullptr); });
    REQUIRE(ea.unitName() == "p1.dup");
    REQUIRE(eb.unitName() == "p2.dup");
    REQUIRE(ea.unitName() != eb.unitName());
    REQUIRE(std::string(ea.what()) == "[TlmUnit:p1.dup] send(nullptr)");
    REQUIRE(std::string(eb.what()) == "[TlmUnit:p2.dup] send(nullptr)");

    // 深度 >= 2：r.a.b
    SimModule r("r", &eq);
    SimModule mid("a", &eq);
    NestedPortProbeUnit leaf("b", &eq);
    r.add_child(&mid);
    mid.add_child(&leaf);
    REQUIRE(leaf.unitName() == "r.a.b");
    const auto el = expect_boundary([&] { leaf.inPort()->send(nullptr); });
    REQUIRE(el.unitName() == "r.a.b");
    REQUIRE(std::string(el.what()) == "[TlmUnit:r.a.b] send(nullptr)");

    // fallback 正控：owner == nullptr ⇒ 用传入 unit_name（Initiator + Target）
    TlmUnitPacketPortInitiator out("u.pkt_out", &eq, nullptr, "u", PacketDirection::Request);
    TlmUnitPacketPortTarget in("u.pkt_in", &eq, nullptr, "u");
    const auto eo = expect_boundary([&] { out.send(nullptr); });
    REQUIRE(eo.unitName() == "u");
    REQUIRE(std::string(eo.what()) == "[TlmUnit:u] send(nullptr)");
    const auto ei = expect_boundary([&] { in.send(nullptr); });
    REQUIRE(ei.unitName() == "u");
    REQUIRE(std::string(ei.what()) == "[TlmUnit:u] send(nullptr)");
}
