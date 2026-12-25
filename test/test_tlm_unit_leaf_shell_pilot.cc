// test/test_tlm_unit_leaf_shell_pilot.cc
// cpptlm-tlm-unit-p5-leaf-shell-pilot 判据（AC-1 ~ AC-8）
//
// 作者: CppTLM Team
// 日期: 2026-12-18
#include <catch2/catch_all.hpp>

#include "bundles/cache_bundles_tlm.hh"
#include "core/chstream_module.hh"
#include "core/chstream_port.hh"
#include "core/event_queue.hh"
#include "core/module_factory.hh"
#include "core/packet_pool.hh"
#include "core/payload_type_registry.hh"
#include "core/sim_module.hh"
#include "core/tlm_unit.hh"
#include "core/tlm_unit_error.hh"
#include "core/tlm_unit_packet_guard.hh"
#include "core/tlm_unit_packet_port.hh"
#include "core/tlm_unit_packet_shell.hh"
#include "core/tlm_unit_shell_port.hh"
#include "ext/txn_block_ext.hh"
#include "framework/chstream_adapter_factory.hh"
#include "framework/stream_adapter.hh"
#include "framework/transaction_tracker.hh"
#include "tlm_legacy/cache_tlm.hh"

#include <nlohmann/json.hpp>

#include <cstdio>
#include <filesystem>
#include <fstream>
#include <functional>
#include <iterator>
#include <memory>
#include <string>
#include <unordered_map>
#include <vector>

#include <unistd.h>

using json = nlohmann::json;

namespace {

    // ────────────────────────────────────────────────────────────────────────────
    // 测试夹具（仅测试文件内注册 —— ⛔ 不污染生产 --list-types）
    // ────────────────────────────────────────────────────────────────────────────

    /// spy 叶：观测壳送来的请求 Bundle 业务字段，按请求回写响应 data
    class PilotSpyLeaf : public ChStreamModuleBase {
    public:
        explicit PilotSpyLeaf(const std::string& n, EventQueue* eq) : ChStreamModuleBase(n, eq) {
        }
        std::string get_module_type() const override {
            return "PilotSpyLeaf";
        }
        void set_stream_adapter(cpptlm::StreamAdapterBase* a) override {
            adapter_ = a;
        }
        void on_config_loaded() override {
        }
        void tick() override {
            if (req_in_.valid() && req_in_.ready()) {
                const auto& r = req_in_.data();
                last_address = r.address.read();
                last_size = static_cast<uint32_t>(r.size.read());
                last_is_write = r.is_write.read();
                last_data = r.data.read();
                last_payload_len = static_cast<uint32_t>(r.payload_len.read());
                saw_request = true;

                bundles::CacheRespBundle resp;
                tlm_unit::from_block(tlm_unit::to_block(r), resp);
                resp.data.write(last_data);
                resp.is_hit.write(1);
                resp.error_code.write(error_code_to_return);
                resp_out_.write(resp);
                req_in_.consume();
            }
            if (adapter_)
                adapter_->tick();
        }
        void do_reset(const ResetConfig&) override {
            req_in_.reset();
            resp_out_.reset();
            saw_request = false;
        }
        cpptlm::InputStreamAdapter<bundles::CacheReqBundle>& req_in() {
            return req_in_;
        }
        cpptlm::OutputStreamAdapter<bundles::CacheRespBundle>& resp_out() {
            return resp_out_;
        }
        cpptlm::OutputStreamAdapter<bundles::CacheReqBundle>& req_out() {
            static cpptlm::OutputStreamAdapter<bundles::CacheReqBundle> dummy;
            return dummy;
        }
        cpptlm::InputStreamAdapter<bundles::CacheRespBundle>& resp_in() {
            static cpptlm::InputStreamAdapter<bundles::CacheRespBundle> dummy;
            return dummy;
        }
        cpptlm::StreamAdapterBase* get_adapter() const {
            return adapter_;
        }

        uint64_t last_address = 0;
        uint64_t last_data = 0;
        uint32_t last_size = 0;
        uint32_t last_payload_len = 0;
        bool last_is_write = false;
        bool saw_request = false;
        uint8_t error_code_to_return = 0;

    private:
        cpptlm::InputStreamAdapter<bundles::CacheReqBundle> req_in_;
        cpptlm::OutputStreamAdapter<bundles::CacheRespBundle> resp_out_;
        cpptlm::StreamAdapterBase* adapter_ = nullptr;
    };

    /// 报错叶：error_code != 0（CacheTLM 恒 0，不得称由其覆盖）
    class PilotErrorLeaf : public PilotSpyLeaf {
    public:
        explicit PilotErrorLeaf(const std::string& n, EventQueue* eq) : PilotSpyLeaf(n, eq) {
            error_code_to_return = 1;
        }
        std::string get_module_type() const override {
            return "PilotErrorLeaf";
        }
    };

    /// 延迟响应叶：首拍收请求不写响应，下一拍才回响应（跨拍在途）
    class PilotDelayedLeaf : public ChStreamModuleBase {
    public:
        explicit PilotDelayedLeaf(const std::string& n, EventQueue* eq)
            : ChStreamModuleBase(n, eq) {
        }
        std::string get_module_type() const override {
            return "PilotDelayedLeaf";
        }
        void set_stream_adapter(cpptlm::StreamAdapterBase* a) override {
            adapter_ = a;
        }
        void on_config_loaded() override {
        }
        void tick() override {
            if (req_in_.valid() && req_in_.ready()) {
                const auto& r = req_in_.data();
                pending_ = bundles::CacheRespBundle{};
                tlm_unit::from_block(tlm_unit::to_block(r), pending_);
                pending_.data.write(r.data.read());
                pending_.is_hit.write(1);
                pending_.error_code.write(0);
                have_pending_ = true;
                req_in_.consume();
            } else if (have_pending_) {
                resp_out_.write(pending_);
                have_pending_ = false;
            }
            if (adapter_)
                adapter_->tick();
        }
        void do_reset(const ResetConfig&) override {
            req_in_.reset();
            resp_out_.reset();
            have_pending_ = false;
        }
        cpptlm::InputStreamAdapter<bundles::CacheReqBundle>& req_in() {
            return req_in_;
        }
        cpptlm::OutputStreamAdapter<bundles::CacheRespBundle>& resp_out() {
            return resp_out_;
        }
        cpptlm::OutputStreamAdapter<bundles::CacheReqBundle>& req_out() {
            static cpptlm::OutputStreamAdapter<bundles::CacheReqBundle> dummy;
            return dummy;
        }
        cpptlm::InputStreamAdapter<bundles::CacheRespBundle>& resp_in() {
            static cpptlm::InputStreamAdapter<bundles::CacheRespBundle> dummy;
            return dummy;
        }
        cpptlm::StreamAdapterBase* get_adapter() const {
            return adapter_;
        }

    private:
        cpptlm::InputStreamAdapter<bundles::CacheReqBundle> req_in_;
        cpptlm::OutputStreamAdapter<bundles::CacheRespBundle> resp_out_;
        cpptlm::StreamAdapterBase* adapter_ = nullptr;
        bundles::CacheRespBundle pending_{};
        bool have_pending_ = false;
    };

    /// E2E 对端：同时有 pkt_out（发起请求）/ pkt_in（接收响应）的 TlmUnit
    class PilotPeerUnit : public TlmUnit {
    public:
        explicit PilotPeerUnit(const std::string& n, EventQueue* eq) : TlmUnit(n, eq) {
            pkt_out_ = std::make_unique<cpptlm::TlmUnitPacketPortInitiator>(
                n + ".pkt_out", eq, this, n, cpptlm::PacketDirection::Request);
            pkt_in_ = std::make_unique<cpptlm::TlmUnitPacketPortTarget>(n + ".pkt_in", eq, this, n);
            getPortManager().mirrorExistingDownstreamPort("pkt_out", pkt_out_.get());
            getPortManager().mirrorExistingUpstreamPort("pkt_in", pkt_in_.get());
        }
        std::string get_module_type() const override {
            return "PilotPeerUnit";
        }

        bool submitToShell(Packet* pkt) {
            return pkt_out_->send(pkt);
        }
        bool hasResponse() const {
            return pkt_in_->hasRequest();
        }
        Packet* drainResponse() {
            return pkt_in_->drainRequest();
        }

    private:
        std::unique_ptr<cpptlm::TlmUnitPacketPortInitiator> pkt_out_;
        std::unique_ptr<cpptlm::TlmUnitPacketPortTarget> pkt_in_;
    };

    /// 只声明 exposed、不做内接的 TlmUnit（声明期守卫夹具）
    class PilotExposeUnit : public TlmUnit {
    public:
        explicit PilotExposeUnit(const std::string& n, EventQueue* eq) : TlmUnit(n, eq) {
        }
        std::string get_module_type() const override {
            return "PilotExposeUnit";
        }
    };

    /// 自身 PortManager 上 mirror 一个 ChStream 端口的 TlmUnit（Step 7c 独立载体）
    class PilotChOwnPortUnit : public TlmUnit {
    public:
        explicit PilotChOwnPortUnit(const std::string& n, EventQueue* eq) : TlmUnit(n, eq) {
            ch_out_ = std::make_unique<cpptlm::ChStreamInitiatorPort>(n + ".req_out", eq);
            getPortManager().mirrorExistingDownstreamPort("req_out", ch_out_.get());
        }
        std::string get_module_type() const override {
            return "PilotChOwnPortUnit";
        }

    private:
        std::unique_ptr<cpptlm::ChStreamInitiatorPort> ch_out_;
    };

    /// 非 TlmUnit 外层容器（Step 7c 载体）
    class PilotOuterProbe : public SimModule {
    public:
        explicit PilotOuterProbe(const std::string& n, EventQueue* eq) : SimModule(n, eq) {
        }
        std::string get_module_type() const override {
            return "PilotOuterProbe";
        }
    };

    /// ingress 域入口壳（ADR-X.25 V25-4 角色 1：handle==0 自动分配登记）
    class PilotIngressShell : public TlmUnitPacketShell {
    public:
        using TlmUnitPacketShell::TlmUnitPacketShell;
        tlm_unit::InboundMode inboundMode() const override {
            return tlm_unit::InboundMode::ingress;
        }
        std::string get_module_type() const override {
            return "PilotIngressShell";
        }
    };

    void ensure_pilot_registered() {
        static bool once = false;
        if (once)
            return;
        ModuleFactory::registerObject<PilotSpyLeaf>("PilotSpyLeaf");
        ChStreamAdapterFactory::get()
            .registerAdapter<PilotSpyLeaf, bundles::CacheReqBundle, bundles::CacheRespBundle>(
                "PilotSpyLeaf");
        ModuleFactory::registerObject<PilotErrorLeaf>("PilotErrorLeaf");
        ChStreamAdapterFactory::get()
            .registerAdapter<PilotErrorLeaf, bundles::CacheReqBundle, bundles::CacheRespBundle>(
                "PilotErrorLeaf");
        ModuleFactory::registerObject<PilotDelayedLeaf>("PilotDelayedLeaf");
        ChStreamAdapterFactory::get()
            .registerAdapter<PilotDelayedLeaf, bundles::CacheReqBundle, bundles::CacheRespBundle>(
                "PilotDelayedLeaf");
        ModuleFactory::registerModule<PilotPeerUnit>("PilotPeerUnit");
        ModuleFactory::registerModule<PilotExposeUnit>("PilotExposeUnit");
        ModuleFactory::registerModule<PilotChOwnPortUnit>("PilotChOwnPortUnit");
        ModuleFactory::registerModule<PilotOuterProbe>("PilotOuterProbe");
        ModuleFactory::registerModule<PilotIngressShell>("PilotIngressShell");
        once = true;
    }

    json load_json_file(const std::string& rel) {
        std::ifstream f(std::string(CPPTLM_SOURCE_DIR) + "/" + rel);
        REQUIRE(f.good());
        json j;
        f >> j;
        return j;
    }

    struct RunResult {
        bool ok = false;
        std::string stderr_text;
    };

    std::string capture_stderr(const std::function<void()>& fn) {
        std::fflush(stderr);
        const int saved = dup(fileno(stderr));
        std::string tmpl = "/tmp/opencode/pilotXXXXXX";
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
        ensure_pilot_registered();
        RunResult r;
        EventQueue eq;
        r.stderr_text = capture_stderr([&] {
            ModuleFactory factory(&eq);
            r.ok = factory.instantiateAll(cfg);
        });
        return r;
    }

    json pilot_shell_config(const std::string& leaf_type) {
        return json{
            {"modules", json::array({json{
                            {"name", "shell"},
                            {"type", "TlmUnitPacketShell"},
                            {"modules", json::array({json{{"name", "leaf"}, {"type", leaf_type}}})},
                        }})},
            {"connections", json::array()},
        };
    }

    /// 壳 + 外部 Peer 端口（C++ 手工接线，AC-14 形态）
    struct PilotHost {
        EventQueue eq;
        ModuleFactory factory;
        cpptlm::TlmUnitPacketPortInitiator peer_req_out;
        cpptlm::TlmUnitPacketPortInitiator peer_rsp_in;
        std::unique_ptr<PortPair> pair_req;
        std::unique_ptr<PortPair> pair_rsp;
        TlmUnitPacketShell* shell = nullptr;

        PilotHost()
            : eq(), factory(&eq),
              peer_req_out("peer.req_out", &eq, nullptr, "peer", cpptlm::PacketDirection::Request),
              peer_rsp_in("peer.rsp_in", &eq, nullptr, "peer", cpptlm::PacketDirection::Response) {
        }

        bool assemble(const json& cfg) {
            ensure_pilot_registered();
            if (!factory.instantiateAll(cfg))
                return false;
            shell = dynamic_cast<TlmUnitPacketShell*>(factory.getInstance("shell"));
            if (!shell)
                return false;
            pair_req = std::make_unique<PortPair>(&peer_req_out, shell->externalRequestIn());
            pair_rsp = std::make_unique<PortPair>(shell->externalResponseOut(), &peer_rsp_in);
            return true;
        }

        bool hasResponse() const {
            return peer_rsp_in.hasResponse();
        }
        Packet* drainResponse() {
            return peer_rsp_in.drainResponse();
        }
    };

    Packet* make_pilot_request(uint64_t handle, uint64_t addr, CmdType cmd, uint16_t len,
                               uint64_t data, uint8_t type_id) {
        Packet* pkt = PacketPool::get().acquire(); // 默认 256B 容量（⛔ 不 set_data_length）
        pkt->type = PKT_REQ;
        pkt->cmd = cmd;
        pkt->payload->set_address(addr);
        uint8_t* dp = pkt->payload->get_data_ptr();
        for (uint16_t i = 0; i < len && i < 8; ++i) {
            dp[i] = static_cast<uint8_t>((data >> (8u * i)) & 0xFFu);
        }
        tlm_unit::TxnBlock block{};
        block.handle = handle;
        block.parent = 0;
        block.sibling_index = 0;
        block.sibling_total = 1;
        block.completion = 0;
        block.type_id = type_id;
        block.len = len;
        block.flags = 0;
        tlm_unit::replace_txn_block(*pkt->payload, block);
        return pkt;
    }

    Packet* make_pilot_request(uint64_t handle, uint64_t addr, CmdType cmd, uint16_t len,
                               uint64_t data) {
        return make_pilot_request(handle, addr, cmd, len, data,
                                  TlmUnitPacketShell::payload_type_id());
    }

    uint64_t read_payload_le(const Packet& pkt, uint16_t n) {
        const uint8_t* p = pkt.payload->get_data_ptr();
        uint64_t v = 0;
        for (uint16_t i = 0; i < n; ++i) {
            v |= static_cast<uint64_t>(p[i]) << (8u * i);
        }
        return v;
    }

    void remove_tracker_handle(uint64_t h) {
        TransactionTracker::instance().remove(h);
    }

} // namespace

// ────────────────────────────────────────────────────────────────────────────
// AC-6：试点配置结构与示例配置去 outputs
// ────────────────────────────────────────────────────────────────────────────

TEST_CASE("P5 AC-6: 试点配置结构与示例配置去 outputs", "[tlm_unit][leaf-shell][ac6]") {
    json pilot = load_json_file("configs/tlm_unit_leaf_shell_pilot.json");
    REQUIRE(pilot.contains("modules"));
    REQUIRE(pilot["modules"].size() == 1);
    REQUIRE(pilot["modules"][0]["type"] == "TlmUnitPacketShell");
    REQUIRE(pilot["modules"][0].value("outputs", json::array()).empty());
    REQUIRE(pilot["modules"][0]["modules"].size() == 1);
    REQUIRE(pilot["modules"][0]["modules"][0]["type"] == "CacheTLM");
    REQUIRE_FALSE(pilot["modules"][0]["modules"][0].contains("params"));
    REQUIRE(pilot.value("connections", json::array()).empty());

    json example = load_json_file("configs/tlm_unit_packet_shell.json");
    REQUIRE(example["modules"][0].value("outputs", json::array()).empty());
    REQUIRE(example["modules"][0]["modules"][0]["type"] == "MemoryTLM"); // 不换叶
    REQUIRE(example["modules"][0]["modules"][0]["params"]["capacity_gb"] == 1);
}

// ────────────────────────────────────────────────────────────────────────────
// AC-1：真实 CacheTLM 业务往返 + cmd 还原 + TxnBlock 保真
// ────────────────────────────────────────────────────────────────────────────

TEST_CASE("P5 AC-1: CacheTLM 经壳写→读 + 多地址 + 未写读 0 + cmd 还原",
          "[tlm_unit][leaf-shell][ac1]") {
    PilotHost host;
    REQUIRE(host.assemble(pilot_shell_config("CacheTLM")));

    auto roundtrip = [&](uint64_t handle, uint64_t addr, CmdType cmd, uint16_t len,
                         uint64_t data) -> Packet* {
        Packet* req = make_pilot_request(handle, addr, cmd, len, data);
        const tlm_unit::TxnBlock want = tlm_unit::get_txn_block(*req->payload);
        // AC-1 默认 256B 容量正控：构造时未 set_data_length
        REQUIRE(req->payload->get_data_length() >= 256);
        REQUIRE(host.shell->submitExternalRequest(req));
        host.shell->tick();
        REQUIRE(host.hasResponse());
        Packet* rsp = host.drainResponse();
        REQUIRE(rsp != nullptr);
        REQUIRE(rsp->cmd == cmd);
        REQUIRE(rsp->type == PKT_RESP);
        REQUIRE(rsp->payload->get_response_status() == tlm::TLM_OK_RESPONSE);
        REQUIRE(rsp->payload->get_data_length() == len);
        const tlm_unit::TxnBlock got = tlm_unit::get_txn_block(*rsp->payload);
        REQUIRE(got.handle == want.handle);
        REQUIRE(got.parent == want.parent);
        REQUIRE(got.sibling_index == want.sibling_index);
        REQUIRE(got.sibling_total == want.sibling_total);
        REQUIRE(got.completion == want.completion);
        REQUIRE(got.type_id == want.type_id);
        REQUIRE(got.len == want.len);
        REQUIRE(got.flags == want.flags);
        return rsp;
    };

    // 多地址写入不同非零值（L=8）
    // ⚠️ CacheTLM 首次写返回 hit=false ⇒ 响应 data 为 0；业务数据由读回验证。
    Packet* r = roundtrip(3001, 0x1000, CMD_WRITE, 8, 0x1122334455667788ULL);
    PacketPool::get().release(r);
    remove_tracker_handle(3001);

    r = roundtrip(3002, 0x2000, CMD_WRITE, 8, 0xCAFEBABE12345678ULL);
    PacketPool::get().release(r);
    remove_tracker_handle(3002);

    // 交叉读回
    r = roundtrip(3003, 0x1000, CMD_READ, 8, 0);
    REQUIRE(read_payload_le(*r, 8) == 0x1122334455667788ULL);
    PacketPool::get().release(r);
    remove_tracker_handle(3003);

    r = roundtrip(3004, 0x2000, CMD_READ, 8, 0);
    REQUIRE(read_payload_le(*r, 8) == 0xCAFEBABE12345678ULL);
    PacketPool::get().release(r);
    remove_tracker_handle(3004);

    // 未写地址读 0
    r = roundtrip(3005, 0x3000, CMD_READ, 8, 0);
    REQUIRE(read_payload_le(*r, 8) == 0);
    PacketPool::get().release(r);
    remove_tracker_handle(3005);

    // L=4：高 4 字节零填；响应只写低 4 字节且 data_length == 4
    r = roundtrip(3006, 0x4000, CMD_WRITE, 4, 0xAABBCCDDULL);
    PacketPool::get().release(r);
    remove_tracker_handle(3006);

    r = roundtrip(3007, 0x4000, CMD_READ, 4, 0);
    REQUIRE(read_payload_le(*r, 4) == 0xAABBCCDDULL);
    PacketPool::get().release(r);
    remove_tracker_handle(3007);
}

TEST_CASE("P5 AC-1: spy 逐字段映射 + cmd 双向 + 256B 容量正控", "[tlm_unit][leaf-shell][ac1]") {
    // 逐字段变异表（各自独立判红）：
    //   删 address 映射 ⇒ last_address 断言红；删 size 映射 ⇒ last_size 断言红；
    //   is_write 恒 true ⇒ CMD_READ 的 last_is_write 断言红；删 data 映射 ⇒ last_data 断言红。
    PilotHost host;
    REQUIRE(host.assemble(pilot_shell_config("PilotSpyLeaf")));
    auto* leaf = dynamic_cast<PilotSpyLeaf*>(host.shell->getInternalInstance("leaf"));
    REQUIRE(leaf != nullptr);

    // len=8 + CMD_WRITE（默认 256B 容量）
    {
        Packet* req =
            make_pilot_request(3011, 0x1234567890ABCDEFULL, CMD_WRITE, 8, 0x0102030405060708ULL);
        REQUIRE(req->payload->get_data_length() >= 256);
        REQUIRE(host.shell->submitExternalRequest(req));
        host.shell->tick();
        REQUIRE(leaf->saw_request);
        REQUIRE(leaf->last_address == 0x1234567890ABCDEFULL);
        REQUIRE(leaf->last_size == 8);
        REQUIRE(leaf->last_is_write);
        REQUIRE(leaf->last_data == 0x0102030405060708ULL);
        REQUIRE(leaf->last_payload_len == 8);
        REQUIRE(host.hasResponse());
        Packet* rsp = host.drainResponse();
        REQUIRE(rsp->cmd == CMD_WRITE);
        REQUIRE(rsp->payload->get_data_length() == 8);
        REQUIRE(read_payload_le(*rsp, 8) == 0x0102030405060708ULL);
        PacketPool::get().release(rsp);
        remove_tracker_handle(3011);
    }

    // len=4 + CMD_READ：请求 data 高 4 字节零填；响应只写低 4 字节
    {
        leaf->saw_request = false;
        Packet* req =
            make_pilot_request(3012, 0x0F0E0D0C0B0A0908ULL, CMD_READ, 4, 0x00000000AABBCCDDULL);
        REQUIRE(req->payload->get_data_length() >= 256);
        // 高 4 字节故意置非零 ⇒ 验证映射只取低 L=4 字节（Bundle data 高 4 字节零填）
        for (int i = 4; i < 8; ++i)
            req->payload->get_data_ptr()[i] = 0xFF;
        REQUIRE(host.shell->submitExternalRequest(req));
        host.shell->tick();
        REQUIRE(leaf->saw_request);
        REQUIRE(leaf->last_address == 0x0F0E0D0C0B0A0908ULL);
        REQUIRE(leaf->last_size == 4);
        REQUIRE_FALSE(leaf->last_is_write);
        REQUIRE(leaf->last_data == 0x00000000AABBCCDDULL);
        REQUIRE(leaf->last_payload_len == 4);
        REQUIRE(host.hasResponse());
        Packet* rsp = host.drainResponse();
        REQUIRE(rsp->cmd == CMD_READ);
        REQUIRE(rsp->payload->get_data_length() == 4);
        REQUIRE(read_payload_le(*rsp, 4) == 0xAABBCCDDULL);
        PacketPool::get().release(rsp);
        remove_tracker_handle(3012);
    }
}

// ────────────────────────────────────────────────────────────────────────────
// AC-2：payload 边界 fail-loud + 既有优先级 + 账本零残留 + 响应码
// ────────────────────────────────────────────────────────────────────────────

TEST_CASE("P5 AC-2: 壳侧业务校验负例 + 账本/池零残留 + 后续合法可通",
          "[tlm_unit][leaf-shell][ac2]") {
    PilotHost host;
    REQUIRE(host.assemble(pilot_shell_config("CacheTLM")));

    auto expect_business_reject = [&](Packet* pkt, uint64_t handle, const char* needle) {
        // 调用前恰好持有一包（pkt）⇒ 拒绝 + guard 释放后应回到基线
        const size_t usage_baseline = PacketPool::get().current_usage() - 1;
        const uint64_t wm = TransactionTracker::instance().next_issued();
        const int issued_before = host.shell->issuedRequests();
        REQUIRE(host.shell->submitExternalRequest(pkt));
        bool threw = false;
        try {
            host.shell->tick();
        } catch (const TlmUnitBoundaryError& e) {
            threw = true;
            const std::string msg = e.what();
            INFO("msg=" << msg);
            REQUIRE(msg.find(needle) != std::string::npos);
            REQUIRE(msg.find(host.shell->unitName()) != std::string::npos);
        }
        REQUIRE(threw);
        REQUIRE(TransactionTracker::instance().next_issued() == wm);
        REQUIRE_FALSE(TransactionTracker::instance().contains(handle));
        REQUIRE(PacketPool::get().current_usage() == usage_baseline);
        REQUIRE(host.shell->issuedRequests() == issued_before);
        REQUIRE_FALSE(host.hasResponse());
    };

    // cmd == CMD_INVALID
    expect_business_reject(make_pilot_request(3021, 0x100, CMD_INVALID, 8, 1), 3021, "cmd");
    // cmd 非枚举值（验证白名单而非只判 CMD_INVALID）
    expect_business_reject(make_pilot_request(3022, 0x100, static_cast<CmdType>(99), 8, 1), 3022,
                           "cmd");
    // L == 0
    expect_business_reject(make_pilot_request(3023, 0x100, CMD_WRITE, 0, 1), 3023, "len");
    // L > 8
    expect_business_reject(make_pilot_request(3024, 0x100, CMD_WRITE, 9, 1), 3024, "len");

    // 顺序固定：cmd 先于 len（cmd 非法且 len=0 ⇒ 报 cmd）
    expect_business_reject(make_pilot_request(3027, 0x100, CMD_INVALID, 0, 1), 3027, "cmd");

    // 顺序固定：1≤L≤8 先于 capacity（cap=4 且 L=9 ⇒ 报 len 非 capacity）
    {
        Packet* pkt = PacketPool::get().acquire();
        pkt->type = PKT_REQ;
        pkt->cmd = CMD_WRITE;
        pkt->payload->set_data_length(4);
        tlm_unit::TxnBlock block{};
        block.handle = 3028;
        block.sibling_total = 1;
        block.type_id = TlmUnitPacketShell::payload_type_id();
        block.len = 9;
        tlm_unit::replace_txn_block(*pkt->payload, block);
        expect_business_reject(pkt, 3028, "len");
    }

    // L > capacity：acquire() 后 set_data_length(4)，block.len = 6
    {
        Packet* pkt = PacketPool::get().acquire();
        pkt->type = PKT_REQ;
        pkt->cmd = CMD_WRITE;
        pkt->payload->set_data_length(4); // ⛔ 不用 acquire_with_min_size（会夹到 ≥256）
        tlm_unit::TxnBlock block{};
        block.handle = 3025;
        block.sibling_total = 1;
        block.type_id = TlmUnitPacketShell::payload_type_id();
        block.len = 6; // 6 <= 8（过 len 检查）但 > capacity=4
        tlm_unit::replace_txn_block(*pkt->payload, block);
        expect_business_reject(pkt, 3025, "capacity");
    }

    // 后续合法请求仍可通（REQ 槽未残留）
    {
        Packet* req = make_pilot_request(3026, 0x7777, CMD_WRITE, 8, 0x55AA55AAULL);
        REQUIRE(host.shell->submitExternalRequest(req));
        host.shell->tick();
        REQUIRE(host.hasResponse());
        Packet* rsp = host.drainResponse();
        REQUIRE(rsp->cmd == CMD_WRITE);
        REQUIRE(rsp->payload->get_response_status() == tlm::TLM_OK_RESPONSE);
        REQUIRE(rsp->payload->get_data_length() == 8);
        PacketPool::get().release(rsp);
        remove_tracker_handle(3026);
    }
}

TEST_CASE("P5 AC-2: 既有结构错误优先级不被抢报（cmd/len/capacity 文案不出现）",
          "[tlm_unit][leaf-shell][ac2]") {
    PilotHost host;
    REQUIRE(host.assemble(pilot_shell_config("CacheTLM")));

    auto expect_struct_reject = [&](Packet* pkt, uint64_t handle, const char* needle) {
        // 调用前恰好持有一包（pkt）⇒ 拒绝 + guard 释放后应回到基线
        const size_t usage_baseline = PacketPool::get().current_usage() - 1;
        const uint64_t wm = TransactionTracker::instance().next_issued();
        REQUIRE(host.shell->submitExternalRequest(pkt));
        bool threw = false;
        try {
            host.shell->tick();
        } catch (const TlmUnitBoundaryError& e) {
            threw = true;
            const std::string msg = e.what();
            INFO("msg=" << msg);
            REQUIRE(msg.find(needle) != std::string::npos);
            REQUIRE(msg.find("cmd") == std::string::npos);
            REQUIRE(msg.find("len") == std::string::npos);
            REQUIRE(msg.find("capacity") == std::string::npos);
        }
        REQUIRE(threw);
        REQUIRE(TransactionTracker::instance().next_issued() == wm);
        if (handle != 0) {
            REQUIRE_FALSE(TransactionTracker::instance().contains(handle));
        }
        REQUIRE(PacketPool::get().current_usage() == usage_baseline);
    };

    // ① 空包（pkt == nullptr）—— 直接断言 decode 既有消息（端口拒收 nullptr）
    {
        REQUIRE_FALSE(host.shell->submitExternalRequest(nullptr));
        bool threw = false;
        try {
            (void)tlm_unit::decode_external_request(nullptr, tlm_unit::InboundMode::strict,
                                                    host.shell->unitName(),
                                                    TransactionTracker::instance());
        } catch (const TlmUnitBoundaryError& e) {
            threw = true;
            const std::string msg = e.what();
            REQUIRE(msg.find("请求缺失 payload") != std::string::npos);
            REQUIRE(msg.find("cmd") == std::string::npos);
            REQUIRE(msg.find("len") == std::string::npos);
            REQUIRE(msg.find("capacity") == std::string::npos);
        }
        REQUIRE(threw);
    }

    // ② PKT_CREDIT_RETURN（非事务类型包）
    {
        Packet* pkt = PacketPool::get().acquire();
        pkt->type = PKT_CREDIT_RETURN;
        pkt->cmd = CMD_WRITE;
        expect_struct_reject(pkt, 0, "非事务类型包");
    }

    // ③ 方向违例（PKT_RESP 走请求入口）
    {
        Packet* pkt = make_pilot_request(3031, 0x100, CMD_WRITE, 8, 1);
        pkt->type = PKT_RESP;
        expect_struct_reject(pkt, 3031, "方向违例");
    }

    // ④ strict 缺 TxnBlock（handle == 0）
    {
        Packet* pkt = PacketPool::get().acquire();
        pkt->type = PKT_REQ;
        pkt->cmd = CMD_WRITE;
        expect_struct_reject(pkt, 0, "缺失 TxnBlock");
    }

    // ⑤ validate_block 违例（flags != 0）—— decode 内 upsert 前拒绝
    {
        Packet* pkt = PacketPool::get().acquire();
        pkt->type = PKT_REQ;
        pkt->cmd = CMD_WRITE;
        tlm_unit::TxnBlock block{};
        block.handle = 3032;
        block.sibling_total = 1;
        block.type_id = TlmUnitPacketShell::payload_type_id();
        block.len = 8;
        block.flags = 1;
        tlm_unit::replace_txn_block(*pkt->payload, block);
        expect_struct_reject(pkt, 3032, "flags != 0");
    }
}

TEST_CASE("P5 AC-2: 报错叶 error_code != 0 ⇒ TLM_GENERIC_ERROR_RESPONSE",
          "[tlm_unit][leaf-shell][ac2]") {
    PilotHost host;
    REQUIRE(host.assemble(pilot_shell_config("PilotErrorLeaf")));
    Packet* req = make_pilot_request(3033, 0x2222, CMD_READ, 8, 0);
    REQUIRE(host.shell->submitExternalRequest(req));
    host.shell->tick();
    REQUIRE(host.hasResponse());
    Packet* rsp = host.drainResponse();
    REQUIRE(rsp->payload->get_response_status() == tlm::TLM_GENERIC_ERROR_RESPONSE);
    REQUIRE(rsp->payload->get_data_length() == 8);
    REQUIRE(rsp->cmd == CMD_READ);
    PacketPool::get().release(rsp);
    remove_tracker_handle(3033);
}

// ────────────────────────────────────────────────────────────────────────────
// AC-3：Bundle 不越壳 · 声明期（含未引用 / nullptr / 角色无关）
// ────────────────────────────────────────────────────────────────────────────

TEST_CASE("P5 AC-3: 声明期 TlmUnit outputs 暴露 ChStream/未解析 ⇒ 硬错误",
          "[tlm_unit][leaf-shell][ac3]") {
    // 负例 1：原示例配置的 outputs 行（mem.req_out）+ connections 空 ⇒ 仍拒
    auto r = run_factory(json{
        {"modules",
         json::array({json{
             {"name", "shell"},
             {"type", "TlmUnitPacketShell"},
             {"modules",
              json::array({json{
                  {"name", "mem"}, {"type", "MemoryTLM"}, {"params", json{{"capacity_gb", 1}}}}})},
             {"outputs", json::array({json{{"internal", "mem.req_out"}, {"external", "req_out"}}})},
         }})},
        {"connections", json::array()},
    });
    INFO("stderr: " << r.stderr_text);
    REQUIRE_FALSE(r.ok);
    REQUIRE(r.stderr_text.find("TlmUnit") != std::string::npos);
    REQUIRE(r.stderr_text.find("ChStream") != std::string::npos);
    REQUIRE(r.stderr_text.find("mem.req_out") != std::string::npos);
    REQUIRE(r.stderr_text.find("shell") != std::string::npos);

    // 负例 2：未解析路径（nullptr）+ connections 空 ⇒ 仍拒
    auto r2 = run_factory(json{
        {"modules",
         json::array({json{
             {"name", "shell"},
             {"type", "PilotExposeUnit"},
             {"outputs", json::array({json{{"internal", "ghost.req_out"}, {"external", "X"}}})},
         }})},
        {"connections", json::array()},
    });
    INFO("stderr: " << r2.stderr_text);
    REQUIRE_FALSE(r2.ok);
    REQUIRE(r2.stderr_text.find("TlmUnit") != std::string::npos);
    REQUIRE(r2.stderr_text.find("ChStream") != std::string::npos);
    REQUIRE(r2.stderr_text.find("ghost.req_out") != std::string::npos);

    // 正控：TlmUnit 暴露子 TlmUnit 的 Packet 端口（Target / 上向）仍装配成功
    auto ok = run_factory(json{
        {"modules",
         json::array({json{
             {"name", "shell"},
             {"type", "PilotExposeUnit"},
             {"modules", json::array({json{{"name", "leaf"}, {"type", "PilotPeerUnit"}}})},
             {"outputs", json::array({json{{"internal", "leaf.pkt_in"}, {"external", "EO"}}})},
         }})},
        {"connections", json::array()},
    });
    INFO("stderr: " << ok.stderr_text);
    REQUIRE(ok.ok);
}

// ────────────────────────────────────────────────────────────────────────────
// AC-4：Bundle 不越壳 · 连接期 Step 7c 兜底（独立载体）
// ────────────────────────────────────────────────────────────────────────────

TEST_CASE("P5 AC-4: 连接期 Step 7c 兜底 + 非 TlmUnit 容器 exposed 正控",
          "[tlm_unit][leaf-shell][ac4]") {
    // 载体：非 TlmUnit 外层容器 outputs 暴露子 TlmUnit 自身 mirror 的 ChStream 端口
    //      + connections 引用该 exposed label（对端为顶层 ChStream 模块 + 数字索引）
    auto r = run_factory(json{
        {"modules",
         json::array({
             json{
                 {"name", "outer"},
                 {"type", "PilotOuterProbe"},
                 {"modules", json::array({json{{"name", "sub"}, {"type", "PilotChOwnPortUnit"}}})},
                 {"outputs", json::array({json{{"internal", "sub.req_out"}, {"external", "CO"}}})}},
             json{{"name", "peer"},
                  {"type", "RouterTLM"},
                  {"params", {{"node_x", 5}, {"node_y", 0}, {"mesh_x", 6}, {"mesh_y", 6}}}},
         })},
        {"connections", json::array({json{{"src", "outer.CO"}, {"dst", "peer.1"}}})},
    });
    INFO("stderr: " << r.stderr_text);
    REQUIRE_FALSE(r.ok);
    REQUIRE(r.stderr_text.find("TlmUnit") != std::string::npos);
    REQUIRE(r.stderr_text.find("ChStream") != std::string::npos);
    REQUIRE(r.stderr_text.find("CO") != std::string::npos);
    REQUIRE(r.stderr_text.find("sub.req_out") != std::string::npos);
    REQUIRE(r.stderr_text.find("端口已被绑定") == std::string::npos);
    REQUIRE(r.stderr_text.find("isBound") == std::string::npos);

    // 零误伤正控：非 TlmUnit 容器 exposed ChStream 仍成功（单连接，无 L3 双写）
    auto ok = run_factory(json{
        {"modules",
         json::array({
             json{{"name", "outer"},
                  {"type", "PilotOuterProbe"},
                  {"modules",
                   json::array({
                       json{{"name", "box"},
                            {"type", "RouterTLM"},
                            {"params",
                             {{"node_x", 1}, {"node_y", 0}, {"mesh_x", 2}, {"mesh_y", 2}}}},
                   })},
                  {"outputs",
                   json::array({json{{"internal", "box.req_out[0]"}, {"external", "BO"}}})}},
             json{{"name", "peer"},
                  {"type", "RouterTLM"},
                  {"params", {{"node_x", 5}, {"node_y", 0}, {"mesh_x", 6}, {"mesh_y", 6}}}},
         })},
        {"connections", json::array({json{{"src", "outer.BO"}, {"dst", "peer.1"}}})},
    });
    INFO("stderr: " << ok.stderr_text);
    REQUIRE(ok.ok);
}

// ────────────────────────────────────────────────────────────────────────────
// AC-5：单在途边界 + 同拍往返拍数显式断言
// ────────────────────────────────────────────────────────────────────────────

TEST_CASE("P5 AC-5: CacheTLM 同拍往返 ticks == 1", "[tlm_unit][leaf-shell][ac5]") {
    PilotHost host;
    REQUIRE(host.assemble(pilot_shell_config("CacheTLM")));
    Packet* req = make_pilot_request(3041, 0x8888, CMD_WRITE, 8, 0x0102030405060708ULL);
    REQUIRE(host.shell->submitExternalRequest(req));

    // 实测：CacheTLM 同拍响应 ⇒ 1 次 shell.tick() 后外部 peer_rsp_in 即有响应
    // （R-3：不按 hit_latency / miss_latency 写死循环上界）
    int ticks = 0;
    while (!host.hasResponse() && ticks < 8) {
        host.shell->tick();
        ++ticks;
    }
    REQUIRE(ticks == 1);
    REQUIRE(host.hasResponse());
    Packet* rsp = host.drainResponse();
    REQUIRE(rsp != nullptr);
    REQUIRE(rsp->cmd == CMD_WRITE);
    PacketPool::get().release(rsp);
    remove_tracker_handle(3041);
}

TEST_CASE("P5 AC-5: 跨拍在途第二笔 ⇒ 单 outstanding 拒绝 + 零残留 + 第一笔仍可收",
          "[tlm_unit][leaf-shell][ac5]") {
    PilotHost host;
    REQUIRE(host.assemble(pilot_shell_config("PilotDelayedLeaf")));

    // 第一笔：延迟叶首拍只收请求（不写响应）⇒ REQ awaiting
    Packet* pkt1 = make_pilot_request(3042, 0x9999, CMD_WRITE, 8, 0x55AA55AAULL);
    REQUIRE(host.shell->submitExternalRequest(pkt1));
    host.shell->tick();
    REQUIRE_FALSE(host.hasResponse());

    // 第二笔：REQ awaiting 期间到达 ⇒ 预检（decode 前）拒绝
    const uint64_t wm = TransactionTracker::instance().next_issued();
    const size_t usage_before = PacketPool::get().current_usage();
    Packet* pkt2 = make_pilot_request(3043, 0xAAAA, CMD_WRITE, 8, 1);
    REQUIRE(host.shell->submitExternalRequest(pkt2));
    bool threw = false;
    try {
        host.shell->tick();
    } catch (const TlmUnitBoundaryError& e) {
        threw = true;
        INFO("msg=" << e.what());
        REQUIRE(std::string(e.what()).find("单 outstanding") != std::string::npos);
    }
    REQUIRE(threw);
    REQUIRE(TransactionTracker::instance().next_issued() == wm);
    REQUIRE_FALSE(TransactionTracker::instance().contains(3043));
    REQUIRE(PacketPool::get().current_usage() == usage_before);

    // 第一笔仍能收到响应（不静默丢）
    host.shell->tick();
    REQUIRE(host.hasResponse());
    Packet* rsp = host.drainResponse();
    REQUIRE(rsp != nullptr);
    REQUIRE(rsp->cmd == CMD_WRITE);
    REQUIRE(read_payload_le(*rsp, 8) == 0x55AA55AAULL);
    PacketPool::get().release(rsp);
    remove_tracker_handle(3042);

    // REQ 槽可复用（第二笔拒绝未污染通道；第三笔合法请求可完成）
    Packet* pkt3 = make_pilot_request(3044, 0xBBBB, CMD_WRITE, 8, 0x11ULL);
    REQUIRE(host.shell->submitExternalRequest(pkt3));
    host.shell->tick(); // 延迟叶收请求
    REQUIRE_FALSE(host.hasResponse());
    host.shell->tick(); // 延迟叶回响应
    REQUIRE(host.hasResponse());
    Packet* rsp3 = host.drainResponse();
    REQUIRE(rsp3 != nullptr);
    REQUIRE(rsp3->cmd == CMD_WRITE);
    PacketPool::get().release(rsp3);
    remove_tracker_handle(3044);
}

// ────────────────────────────────────────────────────────────────────────────
// AC-6：试点配置 E2E（JSON connections[] 接线）
// ────────────────────────────────────────────────────────────────────────────

TEST_CASE("P5 AC-6: 试点配置可装配 + E2E 经 JSON connections[] 完成往返",
          "[tlm_unit][leaf-shell][e2e][ac6]") {
    ensure_pilot_registered();
    json cfg = load_json_file("configs/tlm_unit_leaf_shell_pilot.json");

    // ① 试点配置本身生产可装配（无 peer）
    {
        EventQueue eq;
        ModuleFactory factory(&eq);
        REQUIRE(factory.instantiateAll(cfg));
        auto* shell = dynamic_cast<TlmUnitPacketShell*>(factory.getInstance("shell"));
        REQUIRE(shell != nullptr);
        REQUIRE(dynamic_cast<CacheTLM*>(shell->getInternalInstance("cache")) != nullptr);
    }

    // ② 内存中追加已注册 TlmUnit 对端并走 connections[]（磁盘配置不写测试类型）
    cfg["modules"].push_back(json{{"name", "peer"}, {"type", "PilotPeerUnit"}});
    cfg["connections"] = json::array({
        json{{"src", "peer.pkt_out"}, {"dst", "shell.req_in"}},
        json{{"src", "shell.rsp_out"}, {"dst", "peer.pkt_in"}},
    });

    EventQueue eq;
    ModuleFactory factory(&eq);
    REQUIRE(factory.instantiateAll(cfg));
    auto* shell = dynamic_cast<TlmUnitPacketShell*>(factory.getInstance("shell"));
    auto* peer = dynamic_cast<PilotPeerUnit*>(factory.getInstance("peer"));
    REQUIRE(shell != nullptr);
    REQUIRE(peer != nullptr);

    Packet* req = make_pilot_request(3051, 0x5000, CMD_WRITE, 8, 0xDEADBEEFCAFEBABEULL);
    REQUIRE(peer->submitToShell(req));
    shell->tick();
    REQUIRE(peer->hasResponse());
    Packet* rsp = peer->drainResponse();
    REQUIRE(rsp != nullptr);
    REQUIRE(rsp->cmd == CMD_WRITE);
    REQUIRE(rsp->payload->get_response_status() == tlm::TLM_OK_RESPONSE);
    REQUIRE(rsp->payload->get_data_length() == 8);
    PacketPool::get().release(rsp);
    remove_tracker_handle(3051);

    // 读回验证业务数据经 JSON 接线完整往返
    Packet* req2 = make_pilot_request(3052, 0x5000, CMD_READ, 8, 0);
    REQUIRE(peer->submitToShell(req2));
    shell->tick();
    REQUIRE(peer->hasResponse());
    Packet* rsp2 = peer->drainResponse();
    REQUIRE(rsp2 != nullptr);
    REQUIRE(rsp2->cmd == CMD_READ);
    REQUIRE(rsp2->payload->get_response_status() == tlm::TLM_OK_RESPONSE);
    REQUIRE(read_payload_le(*rsp2, 8) == 0xDEADBEEFCAFEBABEULL);
    PacketPool::get().release(rsp2);
    remove_tracker_handle(3052);
}

// ────────────────────────────────────────────────────────────────────────────
// AC-8：契约与文档同步（轻量 needle）
// ────────────────────────────────────────────────────────────────────────────

TEST_CASE("P5 AC-8: 契约与文档同步在位 + spec delta requirement",
          "[tlm_unit][leaf-shell][docs][ac8]") {
    auto read_text = [](const std::string& rel) {
        std::ifstream f(std::string(CPPTLM_SOURCE_DIR) + "/" + rel);
        REQUIRE(f.good());
        return std::string((std::istreambuf_iterator<char>(f)), std::istreambuf_iterator<char>());
    };
    const std::string agents = read_text("include/core/AGENTS.md");
    REQUIRE(agents.find("Cache 族 · 单入向 · 单出口") != std::string::npos);
    REQUIRE(agents.find("TlmUnitPacketShell") != std::string::npos);

    const std::string doc19 = read_text("docs/architecture/19-tlm-unit-leaf-shell-pilot-design.md");
    REQUIRE(doc19.find("cpptlm-tlm-unit-p5-leaf-shell-pilot") != std::string::npos);
    REQUIRE(doc19.find("关联 change") != std::string::npos);

    const std::string readme = read_text("docs/architecture/README.md");
    REQUIRE(readme.find("19-tlm-unit-leaf-shell-pilot-design.md") != std::string::npos);
    REQUIRE(readme.find("cpptlm-tlm-unit-p5-leaf-shell-pilot") != std::string::npos);

    const std::string adr = read_text("docs/adr/ADR-X.22-tlm-unit-assembly-surface-contract.md");
    REQUIRE(adr.find("2026-12-18") != std::string::npos);
    REQUIRE(adr.find("tlm-unit-leaf-shell-pilot") != std::string::npos);
    REQUIRE(adr.find("size == len") != std::string::npos);

    // 归档后活动路径迁到 archive/<date>-<change>/（与 test_tlm_unit_kernel.cc 同口径）
    std::string delta_rel = "openspec/changes/cpptlm-tlm-unit-p5-leaf-shell-pilot/specs/"
                            "tlm-unit-assembly-surface/spec.md";
    if (!std::ifstream(std::string(CPPTLM_SOURCE_DIR) + "/" + delta_rel).good()) {
        namespace fs = std::filesystem;
        std::error_code ec;
        const fs::path archive = fs::path(CPPTLM_SOURCE_DIR) / "openspec/changes/archive";
        const std::string suffix = "-cpptlm-tlm-unit-p5-leaf-shell-pilot";
        for (const auto& entry : fs::directory_iterator(archive, ec)) {
            if (!entry.is_directory())
                continue;
            const std::string name = entry.path().filename().string();
            if (name.size() <= suffix.size() ||
                name.compare(name.size() - suffix.size(), suffix.size(), suffix) != 0)
                continue;
            const std::string cand = "openspec/changes/archive/" + name +
                                     "/specs/"
                                     "tlm-unit-assembly-surface/spec.md";
            if (fs::is_regular_file(fs::path(CPPTLM_SOURCE_DIR) / cand, ec)) {
                delta_rel = cand;
                break;
            }
        }
    }
    const std::string delta = read_text(delta_rel);
    REQUIRE(delta.find("tlm-unit-leaf-shell") != std::string::npos);
}

// ────────────────────────────────────────────────────────────────────────────
// V25-4/5：ingress 壳业务拒绝后账本/池清零；后续合法请求自动分配 handle 可通
// ────────────────────────────────────────────────────────────────────────────

TEST_CASE("P5 AC-2 + ADR25-V25-4: ingress 壳业务拒绝后账本/池清零且合法请求可通",
          "[tlm_unit][leaf-shell][x25-txn]") {
    PilotHost host;
    json cfg = pilot_shell_config("CacheTLM");
    cfg["modules"][0]["type"] = "PilotIngressShell";
    REQUIRE(host.assemble(cfg));
    REQUIRE(host.shell->inboundMode() == tlm_unit::InboundMode::ingress);

    auto& tracker = TransactionTracker::instance();
    const size_t usage0 = PacketPool::get().current_usage();
    const uint64_t wm0 = tracker.next_issued();
    const int issued0 = host.shell->issuedRequests();

    // handle == 0 + 非法 cmd：业务校验在 decode 之前 ⇒ 不推进水位、不建账、包回池
    Packet* bad = make_pilot_request(0, 0x100, CMD_INVALID, 8, 1);
    REQUIRE(PacketPool::get().current_usage() == usage0 + 1);
    REQUIRE(host.shell->submitExternalRequest(bad));
    bool threw = false;
    try {
        host.shell->tick();
    } catch (const TlmUnitBoundaryError& e) {
        threw = true;
        INFO("msg=" << e.what());
        REQUIRE(std::string(e.what()).find("cmd") != std::string::npos);
    }
    REQUIRE(threw);
    REQUIRE(tracker.next_issued() == wm0);
    REQUIRE(host.shell->issuedRequests() == issued0);
    REQUIRE(PacketPool::get().current_usage() == usage0);
    REQUIRE_FALSE(host.hasResponse());

    // 后续合法请求 handle == 0 ⇒ ingress 自动分配并登记，正常往返
    Packet* ok_req = make_pilot_request(0, 0x200, CMD_WRITE, 8, 0xA5A5A5A5ULL);
    REQUIRE(host.shell->submitExternalRequest(ok_req));
    host.shell->tick();
    REQUIRE(host.shell->issuedRequests() == issued0 + 1);
    // 自动分配的 handle 登记由下方 got.handle != 0 / tracker.contains(got.handle) 断言；
    // 不使用全局 next_issued_ 单调比较（前序固定 handle 用例会抬高水位，与 next_handle_ 脱钩）。
    REQUIRE(host.hasResponse());
    Packet* rsp = host.drainResponse();
    REQUIRE(rsp != nullptr);
    REQUIRE(rsp->cmd == CMD_WRITE);
    const tlm_unit::TxnBlock got = tlm_unit::get_txn_block(*rsp->payload);
    REQUIRE(got.handle != 0);
    REQUIRE(tracker.contains(got.handle));
    tracker.remove(got.handle);
    PacketPool::get().release(rsp);
    REQUIRE(PacketPool::get().current_usage() == usage0);
}

TEST_CASE("ADR25-V25-5: ShellInletPort process 抛异常时 PacketReleaseGuard 仍释放入向包",
          "[tlm_unit][leaf-shell][x25-txn]") {
    struct ThrowingAdapter {
        void process(Packet*) {
            throw std::runtime_error("boom");
        }
    };
    EventQueue eq;
    ThrowingAdapter adapter;
    tlm_unit::ShellInletPort<int, ThrowingAdapter> port("inlet", &eq, &adapter);
    const std::size_t usage0 = PacketPool::get().current_usage();
    Packet* p = PacketPool::get().acquire();
    p->type = PKT_REQ;
    REQUIRE_THROWS_AS(port.recvReq(p), std::runtime_error);
    REQUIRE(PacketPool::get().current_usage() == usage0);
}


// ────────────────────────────────────────────────────────────────────────────
// C1 cpptlm-tlm-unit-reset：壳 do_reset 按角色收口账本 + 迟到 leaf 响应丢弃
// ────────────────────────────────────────────────────────────────────────────

TEST_CASE("RESET-03: shell 在途 reset（role 1 ingress 自建 handle）→ 可复通 + 账本/池回基线",
          "[tlm_unit][leaf-shell][x25-reset]") {
    auto& tracker = TransactionTracker::instance();
    const std::size_t pool_base = PacketPool::get().current_usage();
    const std::size_t txn_base = tracker.ledger_size();
    json cfg = pilot_shell_config("PilotDelayedLeaf");
    cfg["modules"][0]["type"] = "PilotIngressShell";
    PilotHost host;
    REQUIRE(host.assemble(cfg));
    auto* shell = host.shell;
    REQUIRE(shell != nullptr);

    // `next_handle_` 独立于 `next_issued_`（后者会被既有用例 upsert 的高 handle 前移）
    // ⇒ 先占一个 handle 再释放，使壳自建 handle 可预测（= seed + 1）。
    const uint64_t seed = tracker.allocate_handle();
    tracker.remove(seed);
    const uint64_t aborted = seed + 1;
    Packet* req = make_pilot_request(0, 0x1000, CMD_WRITE, 8, 0xABCDEF);
    REQUIRE(shell->submitExternalRequest(req));
    shell->tick();
    REQUIRE(shell->hasOutstandingRequest());
    REQUIRE(tracker.contains(aborted));
    const uint64_t issued_after = tracker.next_issued();
    shell->reset(ResetConfig(/*hier=*/true));
    REQUIRE_FALSE(shell->hasOutstandingRequest());
    REQUIRE_FALSE(tracker.contains(aborted));
    REQUIRE(tracker.ledger_size() == txn_base);
    REQUIRE(tracker.next_issued() == issued_after); // 水位不重置
    REQUIRE(PacketPool::get().current_usage() == pool_base);

    // 复位后可重新往返
    Packet* req2 = make_pilot_request(0, 0x1000, CMD_WRITE, 8, 0x55);
    REQUIRE(shell->submitExternalRequest(req2));
    for (int i = 0; i < 10 && !host.hasResponse(); ++i)
        shell->tick();
    REQUIRE(host.hasResponse());
    Packet* rsp = host.drainResponse();
    REQUIRE(rsp != nullptr);
    REQUIRE(rsp->cmd == CMD_WRITE);
    REQUIRE(rsp->payload->get_response_status() == tlm::TLM_OK_RESPONSE);
    PacketPool::get().release(rsp);
    REQUIRE(tracker.contains(aborted + 1)); // 第二笔壳自建 handle
    remove_tracker_handle(aborted + 1);
    REQUIRE(tracker.ledger_size() == txn_base);
    REQUIRE(PacketPool::get().current_usage() == pool_base);

    // 槽空复位（hier=true / hier=false 各一次）幂等，且仍可复通
    shell->reset(ResetConfig(/*hier=*/true));
    shell->reset(ResetConfig(/*hier=*/false));
    REQUIRE_FALSE(shell->hasOutstandingRequest());
    REQUIRE(tracker.ledger_size() == txn_base);
    REQUIRE(PacketPool::get().current_usage() == pool_base);
    const uint64_t h3 = aborted + 2; // 第三笔壳自建 handle
    Packet* req3 = make_pilot_request(0, 0x1000, CMD_READ, 8, 0);
    REQUIRE(shell->submitExternalRequest(req3));
    for (int i = 0; i < 10 && !host.hasResponse(); ++i)
        shell->tick();
    REQUIRE(host.hasResponse());
    Packet* rsp3 = host.drainResponse();
    REQUIRE(rsp3 != nullptr);
    REQUIRE(rsp3->cmd == CMD_READ);
    PacketPool::get().release(rsp3);
    REQUIRE(tracker.contains(h3));
    remove_tracker_handle(h3);
    REQUIRE(tracker.ledger_size() == txn_base);
    REQUIRE(PacketPool::get().current_usage() == pool_base);
}

TEST_CASE("RESET-03b: shell role 4（strict 上游持 handle）reset 不删上游账本",
          "[tlm_unit][leaf-shell][x25-reset]") {
    auto& tracker = TransactionTracker::instance();
    const std::size_t txn_base = tracker.ledger_size();
    const std::size_t pool_base = PacketPool::get().current_usage();
    PilotHost host;
    REQUIRE(host.assemble(pilot_shell_config("PilotDelayedLeaf")));
    auto* shell = host.shell;
    REQUIRE(shell != nullptr);
    const uint64_t h = tracker.allocate_handle();
    tlm_unit::TxnBlock b{};
    b.handle = h;
    b.sibling_total = 1;
    b.len = 8;
    tracker.upsert(b);
    Packet* req = make_pilot_request(h, 0x2000, CMD_READ, 8, 0);
    REQUIRE(shell->submitExternalRequest(req));
    shell->tick();
    REQUIRE(shell->hasOutstandingRequest());
    shell->reset(ResetConfig(/*hier=*/true));
    REQUIRE_FALSE(shell->hasOutstandingRequest());
    REQUIRE(tracker.contains(h)); // role 4 不得 remove 上游条目
    tracker.remove(h);
    REQUIRE(tracker.ledger_size() == txn_base);
    REQUIRE(PacketPool::get().current_usage() == pool_base);
}

TEST_CASE("RESET-03c: 复位后迟到 leaf 响应丢弃（hier=false + role4 InLedger + 新请求在途）",
          "[tlm_unit][leaf-shell][x25-reset]") {
    auto& tracker = TransactionTracker::instance();
    const std::size_t pool_base = PacketPool::get().current_usage();
    PilotHost host;
    REQUIRE(host.assemble(pilot_shell_config("PilotDelayedLeaf")));
    auto* shell = host.shell;
    REQUIRE(shell != nullptr);
    auto* leaf = dynamic_cast<PilotDelayedLeaf*>(shell->getInternalInstance("leaf"));
    REQUIRE(leaf != nullptr);

    // role 4 strict：上游持 handle H_old（在账本 = InLedger）
    const uint64_t h_old = tracker.allocate_handle();
    tlm_unit::TxnBlock b{};
    b.handle = h_old;
    b.sibling_total = 1;
    b.len = 8;
    tracker.upsert(b);
    Packet* req = make_pilot_request(h_old, 0x3000, CMD_READ, 8, 0);
    REQUIRE(shell->submitExternalRequest(req));
    shell->tick(); // leaf 收到旧请求 -> pending_（未回）
    REQUIRE(shell->hasOutstandingRequest());
    shell->reset(ResetConfig(/*hier=*/false)); // 壳复位；叶不复位（pending 保留）
    REQUIRE_FALSE(shell->hasOutstandingRequest());
    REQUIRE(tracker.contains(h_old)); // role 4 未删上游账本
    leaf->tick();                     // 旧响应写入壳 resp_in_ad_（未消费）
    // 新请求在途时，旧响应应被丢弃不抛（aborted_handle_ 命中；InLedger 非 Late）
    const uint64_t h_new = tracker.allocate_handle();
    tlm_unit::TxnBlock nb{};
    nb.handle = h_new;
    nb.sibling_total = 1;
    nb.len = 8;
    tracker.upsert(nb);
    Packet* req2 = make_pilot_request(h_new, 0x3100, CMD_READ, 8, 0);
    REQUIRE(shell->submitExternalRequest(req2));
    REQUIRE_NOTHROW(shell->tick());
    REQUIRE(shell->hasOutstandingRequest()); // 新请求槽仍在（未被旧响应顶掉）
    // 收尾：复位清槽/队列，清账本，维持全局卫生
    shell->reset(ResetConfig(/*hier=*/true));
    tracker.remove(h_old);
    tracker.remove(h_new);
    leaf->do_reset(ResetConfig{});
    REQUIRE(PacketPool::get().current_usage() == pool_base);
}
