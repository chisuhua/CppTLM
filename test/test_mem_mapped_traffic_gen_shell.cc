// test/test_mem_mapped_traffic_gen_shell.cc
// TlmUnit 流量发生器 M4/M5：对端壳 + 生成器壳 + 跨壳 E2E + 参数/复位/探针
// 契约：ADR-X.29 / ADR-X.30 · doc22 §3.4/§4/§7/§9/§10.3 · design.md §6/§7/§9
// 作者 CppTLM Team / 日期 2026-12-31
#include "catch_amalgamated.hpp"

#include "core/module_factory.hh"
#include "core/packet.hh"
#include "core/packet_pool.hh"
#include "core/param_errors.hh"
#include "core/payload_type_registry.hh"
#include "core/simple_port.hh"
#include "core/tlm_unit_codec.hh"
#include "core/tlm_unit_error.hh"
#include "core/tlm_unit_packet_guard.hh"
#include "core/tlm_unit_packet_port.hh"
#include "ext/mem_mapped_protocol_exts.hh"
#include "ext/txn_block_ext.hh"
#include "framework/chstream_adapter_factory.hh"
#include "framework/transaction_tracker.hh"
#include "tlm_unit/mem_mapped_master_gen_leaf.hh"
#include "tlm_unit/mem_mapped_ram_leaf.hh"
#include "tlm_unit/mem_mapped_reg_block_leaf.hh"
#include "tlm_unit/mem_mapped_reg_block_spec.hh"
#include "tlm_unit/mem_mapped_target_shell.hh"
#include "tlm_unit/mem_mapped_traffic_generator_shell.hh"

#include <nlohmann/json.hpp>

#include <algorithm>
#include <array>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <filesystem>
#include <fstream>
#include <functional>
#include <regex>
#include <sstream>
#include <string>
#include <vector>

#include <unistd.h>

using json = nlohmann::json;
using tlm_unit::mem_mapped::MemMappedMasterLeafBase;
using tlm_unit::mem_mapped::MemMappedRamLeaf;
using tlm_unit::mem_mapped::MemMappedRegBlockLeaf;
using tlm_unit::mem_mapped::MemMappedReqExt;
using tlm_unit::mem_mapped::MemMappedRespExt;
using tlm_unit::mem_mapped::MemMappedTargetShell;
using tlm_unit::mem_mapped::MemMappedTrafficGeneratorShell;

namespace {

// ────────────────────────────────────────────────────────────────────────────
// 通用辅助
// ────────────────────────────────────────────────────────────────────────────

std::string read_source(const std::string& rel) {
    std::ifstream in(std::string(CPPTLM_SOURCE_DIR) + "/" + rel);
    std::stringstream ss;
    ss << in.rdbuf();
    return ss.str();
}

/// 剥 `//` 行注释与 `/* */` 块注释（字符串字面量原样保留）
std::string strip_comments(const std::string& text) {
    std::string out;
    out.reserve(text.size());
    bool line = false;
    bool block = false;
    for (std::size_t i = 0; i < text.size(); ++i) {
        const char c = text[i];
        const char n = (i + 1 < text.size()) ? text[i + 1] : '\0';
        if (line) {
            if (c == '\n') {
                line = false;
                out.push_back(c);
            }
            continue;
        }
        if (block) {
            if (c == '*' && n == '/') {
                block = false;
                ++i;
            }
            continue;
        }
        if (c == '/' && n == '/') {
            line = true;
            ++i;
            continue;
        }
        if (c == '/' && n == '*') {
            block = true;
            ++i;
            continue;
        }
        out.push_back(c);
    }
    return out;
}

/// 新建一个已登记（InLedger）且已注册 type 的事务块（测试用）
tlm_unit::TxnBlock new_registered_block(std::uint8_t type_id) {
    tlm_unit::TxnBlock b{};
    b.handle = TransactionTracker::instance().allocate_handle();
    b.sibling_total = 1;
    b.type_id = type_id;
    b.len = 4;
    TransactionTracker::instance().upsert(b);
    return b;
}

/// 构造出向请求包（含 ReqExt；encode_external_request 校验 block）
Packet* make_request_packet(const tlm_unit::TxnBlock& block, std::uint64_t addr, CmdType cmd,
                            std::uint8_t opcode, std::uint8_t size, std::uint8_t beat_len,
                            std::uint8_t burst, std::uint8_t id, std::uint8_t wstrb,
                            std::uint32_t data) {
    Packet* p = PacketPool::get().acquire();
    p->cmd = cmd;
    p->payload->set_address(addr);
    p->payload->set_data_length(4);
    std::memcpy(p->payload->get_data_ptr(), &data, 4);
    auto* ext = new MemMappedReqExt();
    ext->opcode = opcode;
    ext->size = size;
    ext->beat_len = beat_len;
    ext->burst = burst;
    ext->id = id;
    ext->wstrb = wstrb;
    delete p->payload->set_extension(ext);
    tlm_unit::encode_external_request(*p, block, "test");
    return p;
}

/// 构造响应包（含 RespExt；`encode_external_response` 3 参还原 cmd）
Packet* make_response_packet(const tlm_unit::TxnBlock& block, CmdType cmd, std::uint8_t resp,
                             bool corrupt, std::uint8_t id, bool last, std::uint32_t data) {
    Packet* p = PacketPool::get().acquire();
    p->payload->set_address(0);
    p->payload->set_data_length(4);
    std::memcpy(p->payload->get_data_ptr(), &data, 4);
    auto* ext = new MemMappedRespExt();
    ext->resp = resp;
    ext->corrupt = corrupt;
    ext->id = id;
    ext->last = last;
    delete p->payload->set_extension(ext);
    tlm_unit::encode_external_response(*p, block, cmd);
    const bool ok = (resp == 0u || resp == 1u) && !corrupt;
    p->payload->set_response_status(ok ? tlm::TLM_OK_RESPONSE : tlm::TLM_GENERIC_ERROR_RESPONSE);
    return p;
}

/// 直接驱动 DUT 叶（壳化前后语义对照用）：读 — 2 拍（请求 fire → 响应 beat fire）
std::array<std::uint32_t, 5> drive_direct_read(tlm_unit::mem_mapped::MemMappedSlaveLeafBase& leaf,
                                               std::uint32_t addr, std::uint8_t id) {
    auto& sq = leaf.rd_req_slot();
    sq.valid = true;
    sq.payload.addr.write(addr);
    sq.payload.opcode.write(0u);
    sq.payload.size.write(2u);
    sq.payload.len.write(0u);
    sq.payload.burst.write(0u);
    sq.payload.id.write(id);
    leaf.rd_beat_slot().ready = true;
    leaf.wr_resp_slot().ready = true;
    leaf.tick();
    sq.valid = false;
    leaf.tick();
    const auto& lb = leaf.last_beat();
    REQUIRE(lb.fire[tlm_unit::mem_mapped::MemMappedSlaveLeafBase::kIndexRdBeat]);
    const auto& p = lb.rd_beat_payload;
    return {static_cast<std::uint32_t>(p.data.read()),
            static_cast<std::uint32_t>(p.resp.read()), p.corrupt.read() ? 1u : 0u,
            static_cast<std::uint32_t>(p.id.read()), p.last.read() ? 1u : 0u};
}

/// 直接驱动 DUT 叶：写 — 3 拍（wr_addr fire → wr_beat fire → wr_resp fire）
std::array<std::uint32_t, 4> drive_direct_write(
    tlm_unit::mem_mapped::MemMappedSlaveLeafBase& leaf, std::uint32_t addr, std::uint8_t id,
    std::uint32_t data, std::uint8_t wstrb) {
    auto& sa = leaf.wr_addr_slot();
    sa.valid = true;
    sa.payload.addr.write(addr);
    sa.payload.opcode.write(1u);
    sa.payload.size.write(2u);
    sa.payload.len.write(0u);
    sa.payload.burst.write(0u);
    sa.payload.id.write(id);
    leaf.rd_beat_slot().ready = true;
    leaf.wr_resp_slot().ready = true;
    leaf.tick();
    sa.valid = false;

    auto& sb = leaf.wr_beat_slot();
    sb.valid = true;
    sb.payload.data.write(data);
    sb.payload.wstrb.write(wstrb);
    sb.payload.last.write(true);
    leaf.tick();
    sb.valid = false;

    leaf.tick();
    const auto& lb = leaf.last_beat();
    REQUIRE(lb.fire[tlm_unit::mem_mapped::MemMappedSlaveLeafBase::kIndexWrResp]);
    const auto& p = lb.wr_resp_payload;
    return {static_cast<std::uint32_t>(p.resp.read()), p.corrupt.read() ? 1u : 0u,
            static_cast<std::uint32_t>(p.id.read()), 0u};
}

// ────────────────────────────────────────────────────────────────────────────
// 夹具：原始 Initiator → Target 壳（M4）
// ────────────────────────────────────────────────────────────────────────────

struct RawToTarget {
    EventQueue eq;
    cpptlm::TlmUnitPacketPortInitiator src;
    MemMappedTargetShell target;
    std::unique_ptr<PortPair> pair;

    explicit RawToTarget(const json& target_params = json::object())
        : src("src.req_out", &eq, nullptr, "src",
              cpptlm::TlmUnitPacketPortInitiator::CanonicalTag{}),
          target("peer", &eq) {
        target.set_config(target_params);
        pair = std::make_unique<PortPair>(&src, target.reqIn(), BindSource::kManual);
    }
};

// ────────────────────────────────────────────────────────────────────────────
// 夹具：生成器壳 + 原始 Target 端口（M5 生成器壳单测）
// ────────────────────────────────────────────────────────────────────────────

struct GenWithRawPeer {
    EventQueue eq;
    MemMappedTrafficGeneratorShell gen;
    cpptlm::TlmUnitPacketPortTarget peer;
    std::unique_ptr<PortPair> pair;

    explicit GenWithRawPeer(const json& gen_params, bool do_config = true)
        : gen("gen", &eq), peer("peer.req_in", &eq, nullptr, "peer") {
        if (do_config) gen.set_config(gen_params);
        pair = std::make_unique<PortPair>(gen.reqOut(), &peer, BindSource::kManual);
    }

    Packet* takeRequest() { return peer.drainRequest(); }
    bool hasRequest() { return peer.hasRequest(); }
    /// 响应回投（同 pair 反向 → 生成器 req_out 的 recvResp）
    void sendResponse(Packet* rsp) { peer.send(rsp); }
};

// ────────────────────────────────────────────────────────────────────────────
// 夹具：跨壳 E2E（生成器壳 ⇄ 对端壳）
// ────────────────────────────────────────────────────────────────────────────

struct E2E {
    EventQueue eq;
    MemMappedTrafficGeneratorShell gen;
    MemMappedTargetShell peer;
    std::unique_ptr<PortPair> pair;

    E2E(const json& gen_params, const json& peer_params)
        : gen("gen", &eq), peer("peer", &eq) {
        gen.set_config(gen_params);
        peer.set_config(peer_params);
        pair = std::make_unique<PortPair>(gen.reqOut(), peer.reqIn(), BindSource::kManual);
    }

    void tick_once(bool gen_first = true) {
        if (gen_first) {
            gen.tick();
            peer.tick();
        } else {
            peer.tick();
            gen.tick();
        }
    }

    bool run_until_done(int max_cycles = 3000, bool gen_first = true) {
        for (int i = 0; i < max_cycles; ++i) {
            if (gen.isDone()) return true;
            tick_once(gen_first);
        }
        return gen.isDone();
    }
};

// ────────────────────────────────────────────────────────────────────────────
// JSON 装配辅助（捕获 stderr）
// ────────────────────────────────────────────────────────────────────────────

struct RunResult {
    bool ok = false;
    std::string stderr_text;
};

std::string tmp_base_dir() {
    return std::filesystem::exists("/tmp/opencode") ? "/tmp/opencode" : std::string("/tmp");
}

std::string capture_stderr(const std::function<void()>& fn) {
    std::fflush(stderr);
    std::string tmpl_s = tmp_base_dir() + "/tg_stderr_XXXXXX";
    std::vector<char> tmpl(tmpl_s.begin(), tmpl_s.end());
    tmpl.push_back('\0');
    int fd = mkstemp(tmpl.data());
    REQUIRE(fd >= 0);
    int saved = dup(fileno(stderr));
    dup2(fd, fileno(stderr));
    fn();
    std::fflush(stderr);
    dup2(saved, fileno(stderr));
    close(saved);
    close(fd);
    std::ifstream in(tmpl.data());
    std::string text((std::istreambuf_iterator<char>(in)), std::istreambuf_iterator<char>());
    std::remove(tmpl.data());
    return text;
}

RunResult run_factory(const json& cfg) {
    RunResult r;
    EventQueue eq;
    r.stderr_text = capture_stderr([&] {
        ModuleFactory factory(&eq);
        r.ok = factory.instantiateAll(cfg);
    });
    return r;
}

}  // namespace

// ════════════════════════════════════════════════════════════════════════════
// M4 · 对端壳（target shell）
// ════════════════════════════════════════════════════════════════════════════

TEST_CASE("T4: 外部面仅 req_in 单 Target（⛔ 无 rsp_out）+ 同 pair 反向回程",
          "[traffic_gen][shell]") {
    // 静态纪律：头/实现不得声明外部 rsp_out / Initiator 端口
    const std::string hdr = read_source("include/tlm_unit/mem_mapped_target_shell.hh");
    const std::string src = read_source("src/tlm_unit/mem_mapped_target_shell.cc");
    REQUIRE(hdr.find("req_in") != std::string::npos);
    REQUIRE(hdr.find("declarePacketTargetPort") == std::string::npos);
    REQUIRE(hdr.find("rsp_out") == std::string::npos);
    REQUIRE(hdr.find("TlmUnitPacketPortInitiator") == std::string::npos);
    REQUIRE(src.find("declarePacketInitiatorPort") == std::string::npos);
    REQUIRE(src.find("rsp_out") == std::string::npos);
    REQUIRE(src.find("req_in_->send(rsp)") != std::string::npos);

    RawToTarget h;
    REQUIRE(h.target.reqIn() != nullptr);
    REQUIRE(h.target.get_module_type() == "MemMappedTargetShell");

    const std::uint8_t tid = MemMappedTargetShell::payload_type_id();
    tlm_unit::TxnBlock block = new_registered_block(tid);
    const std::uint8_t id = 3;
    Packet* req = make_request_packet(block, 0x20, CMD_READ, /*opcode=*/0, /*size=*/2,
                                      /*beat_len=*/0, /*burst=*/0, id, /*wstrb=*/0, 0);
    REQUIRE(h.src.send(req));  // 消费原包；副本投递给 target.req_in
    REQUIRE(h.target.reqIn()->hasRequest());

    for (int i = 0; i < 10 && !h.src.hasResponse(); ++i) {
        h.target.tick();
    }
    REQUIRE(h.src.hasResponse());
    Packet* rsp = h.src.drainResponse();
    REQUIRE(rsp != nullptr);
    REQUIRE(rsp->type == PKT_RESP);
    REQUIRE(rsp->cmd == CMD_READ);
    REQUIRE(rsp->payload->get_response_status() == tlm::TLM_OK_RESPONSE);
    const auto got = tlm_unit::get_txn_block(*rsp->payload);
    REQUIRE(got.handle == block.handle);
    REQUIRE(got.type_id == tid);
    const auto* rext = rsp->payload->get_extension<MemMappedRespExt>();
    REQUIRE(rext != nullptr);
    REQUIRE(rext->resp == 0u);
    REQUIRE_FALSE(rext->corrupt);
    REQUIRE(rext->id == id);
    REQUIRE(rext->last);
    REQUIRE(h.target.servedRequests() == 1);
    REQUIRE_FALSE(h.target.isServing());

    PacketPool::get().release(rsp);
    TransactionTracker::instance().remove(block.handle);
}

TEST_CASE("T4: dut_model ∈ {ram, reg_block} 选叶 + 非法模型抛 ParamValidationError",
          "[traffic_gen][shell]") {
    EventQueue eq;
    MemMappedTargetShell ram_shell("ram_shell", &eq);
    ram_shell.set_config(json::object());
    REQUIRE(ram_shell.dutModel() == "ram");
    REQUIRE(ram_shell.dutLeaf() != nullptr);
    REQUIRE(ram_shell.dutLeaf()->get_module_type() == "MemMappedRamLeaf");

    MemMappedTargetShell rb_shell("rb_shell", &eq);
    rb_shell.set_config(json{{"dut_model", "reg_block"}});
    REQUIRE(rb_shell.dutModel() == "reg_block");
    REQUIRE(rb_shell.dutLeaf() != nullptr);
    REQUIRE(rb_shell.dutLeaf()->get_module_type() == "MemMappedRegBlockLeaf");

    REQUIRE_THROWS_AS(ram_shell.set_config(json{{"dut_model", "gpu"}}),
                      cpptlm::ParamValidationError);
    REQUIRE_THROWS_AS(ram_shell.set_config(json{{"window_base", 0}}),
                      cpptlm::ParamValidationError);
    REQUIRE_THROWS_AS(ram_shell.set_config(json{{"bogus_key", 1}}),
                      cpptlm::ParamValidationError);
    // dut_model 在建叶后不得切换（避免 children_ 悬垂）
    REQUIRE_THROWS_AS(ram_shell.set_config(json{{"dut_model", "reg_block"}}),
                      cpptlm::ParamValidationError);
}

TEST_CASE("T4: 单服务槽准入闸（在服务期间新请求留队）+ FIFO 顺序",
          "[traffic_gen][shell]") {
    RawToTarget h;
    const std::uint8_t tid = MemMappedTargetShell::payload_type_id();
    std::vector<std::uint64_t> handles;
    for (int i = 0; i < 3; ++i) {
        tlm_unit::TxnBlock b = new_registered_block(tid);
        handles.push_back(b.handle);
        Packet* req = make_request_packet(b, 0x40 + static_cast<std::uint64_t>(i) * 4u, CMD_READ,
                                          0, 2, 0, 0, static_cast<std::uint8_t>(i), 0, 0);
        REQUIRE(h.src.send(req));
    }
    REQUIRE(h.target.reqIn()->hasRequest());

    h.target.tick();  // 仅取 req1 启动服务；另外 2 笔留队
    REQUIRE(h.target.isServing());
    REQUIRE(h.target.pendingRequestCount() == 2);

    std::vector<std::uint64_t> got_handles;
    for (int i = 0; i < 60 && got_handles.size() < 3; ++i) {
        h.target.tick();
        while (h.src.hasResponse()) {
            Packet* rsp = h.src.drainResponse();
            REQUIRE(rsp != nullptr);
            got_handles.push_back(tlm_unit::get_txn_block(*rsp->payload).handle);
            PacketPool::get().release(rsp);
        }
    }
    REQUIRE(got_handles.size() == 3);
    REQUIRE(got_handles == handles);  // FIFO 顺序
    REQUIRE(h.target.servedRequests() == 3);
    REQUIRE(h.target.pendingRequestCount() == 0);
    for (auto hh : handles) TransactionTracker::instance().remove(hh);
}

TEST_CASE("T4: guardIncomingRequest 分支（Late 排空 / Unknown fail-loud / 缺 TxnBlock）",
          "[traffic_gen][shell]") {
    const std::uint8_t tid = MemMappedTargetShell::payload_type_id();

    SECTION("Late ⇒ 排空释放（不 upsert / 不吐响应）") {
        RawToTarget h;
        const std::uint64_t h_late = TransactionTracker::instance().allocate_handle();
        REQUIRE_FALSE(TransactionTracker::instance().contains(h_late));
        tlm_unit::TxnBlock b{};
        b.handle = h_late;
        b.sibling_total = 1;
        b.type_id = tid;
        b.len = 4;
        Packet* req = make_request_packet(b, 0x0, CMD_READ, 0, 2, 0, 0, 1, 0, 0);
        REQUIRE(h.src.send(req));
        REQUIRE_NOTHROW(h.target.tick());
        REQUIRE(h.target.servedRequests() == 0);
        REQUIRE_FALSE(h.src.hasResponse());
        REQUIRE_FALSE(TransactionTracker::instance().contains(h_late));
        REQUIRE(h.target.pendingRequestCount() == 0);
    }

    SECTION("Unknown ⇒ fail-loud（不改账本）") {
        RawToTarget h;
        tlm_unit::TxnBlock b{};
        b.handle = TransactionTracker::instance().next_issued() + 5000;
        b.sibling_total = 1;
        b.type_id = tid;
        b.len = 4;
        Packet* req = make_request_packet(b, 0x0, CMD_READ, 0, 2, 0, 0, 1, 0, 0);
        REQUIRE(h.src.send(req));
        REQUIRE_THROWS_AS(h.target.tick(), TlmUnitBoundaryError);
        REQUIRE(h.target.servedRequests() == 0);
        REQUIRE_FALSE(TransactionTracker::instance().contains(b.handle));
    }

    SECTION("strict 缺 TxnBlock（handle==0）⇒ fail-loud") {
        RawToTarget h;
        Packet* req = PacketPool::get().acquire();
        req->type = PKT_REQ;
        req->cmd = CMD_READ;
        req->payload->set_address(0x0);
        req->payload->set_data_length(4);
        REQUIRE(h.src.send(req));
        REQUIRE_THROWS_AS(h.target.tick(), TlmUnitBoundaryError);
        REQUIRE(h.target.servedRequests() == 0);
    }
}

TEST_CASE("T4: 相①全量重写 5 组 valid/ready（无残留 valid）", "[traffic_gen][shell]") {
    RawToTarget h;
    const std::uint8_t tid = MemMappedTargetShell::payload_type_id();
    tlm_unit::TxnBlock b = new_registered_block(tid);
    Packet* req = make_request_packet(b, 0x10, CMD_READ, 0, 2, 0, 0, 2, 0, 0);
    REQUIRE(h.src.send(req));

    h.target.tick();  // 准入 + 相①写 rd_req.valid=1 + leaf tick（fire ⇒ WaitResp）
    auto* leaf = h.target.dutLeaf();
    REQUIRE(leaf != nullptr);
    REQUIRE(leaf->rd_req_slot().valid);
    REQUIRE_FALSE(leaf->wr_addr_slot().valid);
    REQUIRE_FALSE(leaf->wr_beat_slot().valid);

    h.target.tick();  // 相①全量重写：请求侧三槽 valid 全清；响应侧 ready=1
    REQUIRE_FALSE(leaf->rd_req_slot().valid);
    REQUIRE_FALSE(leaf->wr_addr_slot().valid);
    REQUIRE_FALSE(leaf->wr_beat_slot().valid);
    REQUIRE(leaf->rd_beat_slot().ready);
    REQUIRE(leaf->wr_resp_slot().ready);
    REQUIRE(h.src.hasResponse());

    Packet* rsp = h.src.drainResponse();
    REQUIRE(rsp != nullptr);
    PacketPool::get().release(rsp);
    TransactionTracker::instance().remove(b.handle);
}

TEST_CASE("T4: 壳化前后 DUT 事务语义一致（RAM 读写对照）", "[traffic_gen][shell]") {
    // 壳路径：写 0xDEADBEEF → 读回
    RawToTarget h;
    const std::uint8_t tid = MemMappedTargetShell::payload_type_id();
    tlm_unit::TxnBlock bw = new_registered_block(tid);
    Packet* req_w = make_request_packet(bw, 0x24, CMD_WRITE, /*PutFull=*/1, 2, 0, 0, 5, 0xF,
                                        0xDEADBEEFu);
    REQUIRE(h.src.send(req_w));
    for (int i = 0; i < 10 && !h.src.hasResponse(); ++i) h.target.tick();
    REQUIRE(h.src.hasResponse());
    Packet* rsp_w = h.src.drainResponse();
    REQUIRE(rsp_w != nullptr);
    const auto* wext = rsp_w->payload->get_extension<MemMappedRespExt>();
    REQUIRE(wext != nullptr);
    REQUIRE(wext->resp == 0u);
    REQUIRE(wext->id == 5u);
    PacketPool::get().release(rsp_w);
    TransactionTracker::instance().remove(bw.handle);

    tlm_unit::TxnBlock br = new_registered_block(tid);
    Packet* req_r = make_request_packet(br, 0x24, CMD_READ, 0, 2, 0, 0, 6, 0, 0);
    REQUIRE(h.src.send(req_r));
    for (int i = 0; i < 10 && !h.src.hasResponse(); ++i) h.target.tick();
    REQUIRE(h.src.hasResponse());
    Packet* rsp_r = h.src.drainResponse();
    REQUIRE(rsp_r != nullptr);
    std::uint32_t got = 0;
    REQUIRE(rsp_r->payload->get_data_length() >= 4);
    std::memcpy(&got, rsp_r->payload->get_data_ptr(), 4);
    REQUIRE(got == 0xDEADBEEFu);
    PacketPool::get().release(rsp_r);
    TransactionTracker::instance().remove(br.handle);

    // 直接驱动叶（同序列）：读 0x24 返回同值
    EventQueue eq2;
    MemMappedRamLeaf direct("direct_ram", &eq2);
    direct.set_config(json::object());
    auto w = drive_direct_write(direct, 0x24, 5, 0xDEADBEEFu, 0xF);
    REQUIRE(w[0] == 0u);
    REQUIRE(w[2] == 5u);
    auto r = drive_direct_read(direct, 0x24, 6);
    REQUIRE(r[0] == 0xDEADBEEFu);
    REQUIRE(r[1] == 0u);
    REQUIRE(r[3] == 6u);
    REQUIRE(r[4] == 1u);
}

TEST_CASE("T4: 复位角色 4（⛔ 不调三收口 API；只清本地）；FIFO 非空复位不残留",
          "[traffic_gen][shell]") {
    // 静态负例：目标壳实现（去注释后）不出现三收口 API 标识符
    const std::string code = strip_comments(read_source("src/tlm_unit/mem_mapped_target_shell.cc"));
    REQUIRE(code.find("cleanupRootLocalTxns") == std::string::npos);
    REQUIRE(code.find("cleanupRootSubtree") == std::string::npos);
    REQUIRE(code.find("completeRootTxn") == std::string::npos);

    RawToTarget h;
    const std::uint8_t tid = MemMappedTargetShell::payload_type_id();
    tlm_unit::TxnBlock b1 = new_registered_block(tid);
    tlm_unit::TxnBlock b2 = new_registered_block(tid);
    REQUIRE(h.src.send(make_request_packet(b1, 0x0, CMD_READ, 0, 2, 0, 0, 1, 0, 0)));
    REQUIRE(h.src.send(make_request_packet(b2, 0x4, CMD_READ, 0, 2, 0, 0, 2, 0, 0)));
    h.target.tick();  // b1 在服务；b2 留队
    REQUIRE(h.target.isServing());
    REQUIRE(h.target.pendingRequestCount() == 1);
    REQUIRE(h.target.localTxnCount() == 1);

    h.target.reset();  // 角色 4 复位
    REQUIRE_FALSE(h.target.isServing());
    REQUIRE(h.target.pendingRequestCount() == 0);
    REQUIRE_FALSE(h.target.reqIn()->hasRequest());
    REQUIRE(h.target.localTxnCount() == 0);
    // 全局账本条目未被目标壳删掉（role 4 不碰全局 tracker）
    REQUIRE(TransactionTracker::instance().contains(b1.handle));
    REQUIRE(TransactionTracker::instance().contains(b2.handle));

    // reset cycle 可重入：再复位一次 + re-init 后仍可服务
    h.target.reset();
    REQUIRE(h.target.servedRequests() == 0);
    REQUIRE(h.src.send(make_request_packet(b1, 0x0, CMD_READ, 0, 2, 0, 0, 1, 0, 0)));
    for (int i = 0; i < 10 && !h.src.hasResponse(); ++i) h.target.tick();
    REQUIRE(h.src.hasResponse());
    Packet* rsp = h.src.drainResponse();
    REQUIRE(rsp != nullptr);
    PacketPool::get().release(rsp);

    TransactionTracker::instance().remove(b1.handle);
    TransactionTracker::instance().remove(b2.handle);
}

TEST_CASE("T4: 请求 ext 防御（beat_len != 0 / 缺 ReqExt / 写数据缺失）", "[traffic_gen][shell]") {
    const std::uint8_t tid = MemMappedTargetShell::payload_type_id();
    {
        RawToTarget h;
        tlm_unit::TxnBlock b = new_registered_block(tid);
        Packet* req = make_request_packet(b, 0x0, CMD_READ, 0, 2, /*beat_len=*/1, 0, 1, 0, 0);
        REQUIRE(h.src.send(req));
        REQUIRE_THROWS_AS(h.target.tick(), TlmUnitBoundaryError);
        TransactionTracker::instance().remove(b.handle);
    }
    {
        RawToTarget h;
        tlm_unit::TxnBlock b = new_registered_block(tid);
        // 手工造请求：无 MemMappedReqExt
        Packet* req = PacketPool::get().acquire();
        req->cmd = CMD_READ;
        req->payload->set_address(0x0);
        req->payload->set_data_length(4);
        tlm_unit::encode_external_request(*req, b, "test");
        REQUIRE(h.src.send(req));
        REQUIRE_THROWS_AS(h.target.tick(), TlmUnitBoundaryError);
        TransactionTracker::instance().remove(b.handle);
    }
}

// ════════════════════════════════════════════════════════════════════════════
// M5 · 生成器壳（generator shell）
// ════════════════════════════════════════════════════════════════════════════

TEST_CASE("T5: 5 步顺序 —— 许可拍同拍发请求；响应 drain 同拍完成", "[traffic_gen][shell]") {
    GenWithRawPeer h(json{{"num_requests", 1}, {"op_mode", "read"}});

    h.gen.tick();  // 单拍：许可下发（step2）→ leaf tick fire（step3）→ 组包 send（step4）
    REQUIRE(h.gen.permitsIssued() == 1);
    REQUIRE(h.gen.issuedRequests() == 1);
    REQUIRE(h.hasRequest());
    REQUIRE(h.gen.activeLeases() == 1);

    Packet* req = h.takeRequest();
    REQUIRE(req != nullptr);
    const auto block = tlm_unit::get_txn_block(*req->payload);
    const auto* rext = req->payload->get_extension<MemMappedReqExt>();
    REQUIRE(rext != nullptr);
    REQUIRE(req->cmd == CMD_READ);
    const std::uint8_t rid = rext->id;
    PacketPool::get().release(req);

    // 响应回投：下一 tick 内 drain（step1）→ 暂存 FIFO → 相①写 In 槽 → leaf tick 响应 fire
    //          → step4 同拍 completeRootTxn + 释放 id（0 拍交付）
    h.sendResponse(make_response_packet(block, CMD_READ, /*Okay*/ 0, false, rid,
                                        /*last=*/true, 0x12345678u));
    h.gen.tick();
    REQUIRE(h.gen.okResponses() == 1);
    REQUIRE(h.gen.activeLeases() == 0);
    REQUIRE(h.gen.isDone());
    REQUIRE(h.gen.responseLog().size() == 1);
    REQUIRE(h.gen.responseLog()[0].data == 0x12345678u);
    REQUIRE(h.gen.responseLog()[0].resp == 0u);
    REQUIRE_FALSE(TransactionTracker::instance().contains(block.handle));
}

TEST_CASE("T5: id 分配时机两阶段（许可拍分配；fire 拍绑 handle）+ 16 槽 + 强制已租 id fail-loud",
          "[traffic_gen][shell]") {
    // 阶段 1：issuePermitWithId 仅分配/租出 id（activeLeases=1），尚未发请求、未绑 handle
    {
        GenWithRawPeer h(json{{"num_requests", 0}});
        h.gen.issuePermitWithId(5);
        REQUIRE(h.gen.activeLeases() == 1);
        REQUIRE(h.gen.permitsIssued() == 1);
        REQUIRE(h.gen.issuedRequests() == 0);
        REQUIRE(h.gen.masterLeaf()->has_pending_permit());
        // 强制下发已租未释放的同一 id ⇒ fail-loud
        REQUIRE_THROWS_AS(h.gen.issuePermitWithId(5), TlmUnitBoundaryError);

        // 阶段 2：下一 tick 请求 fire ⇒ beginSelfTxn 绑定 handle（id 取自许可）
        h.gen.tick();
        REQUIRE(h.gen.issuedRequests() == 1);
        REQUIRE(h.hasRequest());
        Packet* req = h.takeRequest();
        const auto* rext = req->payload->get_extension<MemMappedReqExt>();
        REQUIRE(rext != nullptr);
        REQUIRE(rext->id == 5u);
        const auto block = tlm_unit::get_txn_block(*req->payload);
        REQUIRE(h.gen.findLocalTxn(block.handle) != nullptr);
        PacketPool::get().release(req);
        h.gen.reset();
        REQUIRE(h.gen.activeLeases() == 0);
    }

    // 16 槽全租：distinct id 逐个强制下发 → 第 17 次（重复 id）必 fail-loud
    {
        GenWithRawPeer h(json{{"num_requests", 0}});
        for (int i = 0; i < 16; ++i) {
            h.gen.issuePermitWithId(static_cast<std::uint8_t>(i));
        }
        REQUIRE(h.gen.activeLeases() == 16);
        for (int i = 0; i < 16; ++i) {
            REQUIRE_THROWS_AS(h.gen.issuePermitWithId(static_cast<std::uint8_t>(i)),
                              TlmUnitBoundaryError);
        }
        REQUIRE_THROWS_AS(h.gen.issuePermitWithId(16), TlmUnitBoundaryError);
        h.gen.reset();
    }
}

TEST_CASE("T5: ⛔ id = handle & 0xF 负例（构造低位相等的输入）", "[traffic_gen][shell]") {
    for (std::uint64_t want = 0; want < 3; ++want) {
        // 推进全局 handle 水位，使下一 handle 的低 4 位 == want
        while ((TransactionTracker::instance().next_issued() & 0xFULL) != want) {
            (void)TransactionTracker::instance().allocate_handle();
        }
        GenWithRawPeer h(json{{"num_requests", 1}});
        h.gen.tick();
        REQUIRE(h.hasRequest());
        Packet* req = h.takeRequest();
        const auto block = tlm_unit::get_txn_block(*req->payload);
        const auto* rext = req->payload->get_extension<MemMappedReqExt>();
        REQUIRE(rext != nullptr);
        REQUIRE((block.handle & 0xFULL) == want);
        REQUIRE(rext->id != static_cast<std::uint8_t>(block.handle & 0xFULL));
        PacketPool::get().release(req);
        h.gen.reset();
    }
}

TEST_CASE("T5: max_outstanding [1,1] + 参数面键归属 / 禁用键", "[traffic_gen][shell]") {
    GenWithRawPeer h(json::object(), /*do_config=*/false);
    REQUIRE(h.gen.maxCycles() == 10000);  // 默认
    REQUIRE_THROWS_AS(h.gen.set_config(json{{"max_outstanding", 2}}),
                      cpptlm::ParamValidationError);
    REQUIRE_THROWS_AS(h.gen.set_config(json{{"max_outstanding", 0}}),
                      cpptlm::ParamValidationError);
    REQUIRE_NOTHROW(h.gen.set_config(json{{"max_outstanding", 1}}));
    REQUIRE_THROWS_AS(h.gen.set_config(json{{"num_requests", -1}}),
                      cpptlm::ParamValidationError);
    REQUIRE_THROWS_AS(h.gen.set_config(json{{"max_cycles", 0}}),
                      cpptlm::ParamValidationError);
    REQUIRE_THROWS_AS(h.gen.set_config(json{{"window_base", 0}}),
                      cpptlm::ParamValidationError);
    REQUIRE_THROWS_AS(h.gen.set_config(json{{"window_size", 1024}}),
                      cpptlm::ParamValidationError);
    REQUIRE_THROWS_AS(h.gen.set_config(json{{"backend", "behavioral"}}),
                      cpptlm::ParamValidationError);
    REQUIRE_THROWS_AS(h.gen.set_config(json{{"bogus", 1}}), cpptlm::ParamValidationError);
    // master L3 无 backend 键（⛔ params.backend）
    tlm_unit::mem_mapped::MemMappedMasterGenLeaf leaf("leaf", nullptr);
    REQUIRE_THROWS_AS(leaf.set_config(json{{"backend", "cpphdl"}}),
                      cpptlm::ParamValidationError);
}

TEST_CASE("T5: 参数转发按 keys 归属拆包（叶不直接收全量 params）", "[traffic_gen][shell]") {
    GenWithRawPeer h(json{{"num_requests", 3},
                          {"max_cycles", 500},
                          {"dut_model", "ram"},
                          {"addr_base", 0x100},
                          {"addr_span", 64},
                          {"op_mode", "write"},
                          {"rng_seed", 9},
                          {"inject_illegal", false}},
                     /*do_config=*/false);
    REQUIRE_NOTHROW(h.gen.set_config(json{{"num_requests", 3},
                                          {"max_cycles", 500},
                                          {"dut_model", "ram"},
                                          {"addr_base", 0x100},
                                          {"addr_span", 64},
                                          {"op_mode", "write"},
                                          {"rng_seed", 9},
                                          {"inject_illegal", false}}));
    REQUIRE(h.gen.maxCycles() == 500);
    const auto* leaf = h.gen.masterLeaf();
    REQUIRE(leaf->dutModel() == "ram");
    REQUIRE(leaf->addrBase() == 0x100u);
    REQUIRE(leaf->addrSpan() == 64u);
    REQUIRE(leaf->opMode() == tlm_unit::mem_mapped::MemMappedMasterGenLeaf::OpMode::Write);
    REQUIRE(leaf->rngState() == 9u);
}

TEST_CASE("T5: handle 四分支（InLedger / Late / isLocalCompleted / Unknown）",
          "[traffic_gen][shell]") {
    // InLedger：正常完成（已在 5 步用例覆盖；此处补全其余三分支 + 响应清理次序）
    SECTION("Late ⇒ 排空释放且不动 id 池") {
        GenWithRawPeer h(json{{"num_requests", 1}, {"op_mode", "read"}});
        h.gen.tick();
        REQUIRE(h.hasRequest());
        Packet* req = h.takeRequest();
        const auto block = tlm_unit::get_txn_block(*req->payload);
        const auto* rext = req->payload->get_extension<MemMappedReqExt>();
        REQUIRE(rext != nullptr);
        const std::uint8_t leased_id = rext->id;
        PacketPool::get().release(req);

        // 造 Late handle：< next_issued 且不在账本（分配后移除）
        const std::uint64_t h_late = TransactionTracker::instance().allocate_handle();
        tlm_unit::TxnBlock lb{};
        lb.handle = h_late;
        lb.sibling_total = 1;
        lb.type_id = MemMappedTrafficGeneratorShell::payload_type_id();
        lb.len = 4;
        // Late 响应（携带当前已租 id ⇒ 若实现在 Late 分支误动租约池会被抓）
        h.sendResponse(make_response_packet(lb, CMD_READ, 0, false, leased_id, true, 0));
        REQUIRE_NOTHROW(h.gen.tick());
        REQUIRE(h.gen.okResponses() == 0);
        REQUIRE(h.gen.errorResponses() == 0);
        REQUIRE(h.gen.activeLeases() == 1);  // 租约仍在
        REQUIRE(h.gen.issuedRequests() == 1);

        // 真响应随后到达 ⇒ 正常完成
        h.sendResponse(make_response_packet(block, CMD_READ, 0, false, leased_id, true, 7));
        REQUIRE_NOTHROW(h.gen.tick());
        REQUIRE(h.gen.okResponses() == 1);
        REQUIRE(h.gen.activeLeases() == 0);
        REQUIRE(h.gen.isDone());
    }

    SECTION("isLocalCompleted（重复响应）⇒ fail-loud") {
        GenWithRawPeer h(json{{"num_requests", 1}, {"op_mode", "read"}});
        h.gen.tick();
        Packet* req = h.takeRequest();
        const auto block = tlm_unit::get_txn_block(*req->payload);
        const auto* rext = req->payload->get_extension<MemMappedReqExt>();
        const std::uint8_t id = rext->id;
        PacketPool::get().release(req);

        h.sendResponse(make_response_packet(block, CMD_READ, 0, false, id, true, 1));
        h.gen.tick();
        REQUIRE(h.gen.okResponses() == 1);
        REQUIRE(h.gen.isLocalCompleted(block.handle));

        // 重复响应：同一 handle 再次到达（tracker 已删 ⇒ decode 判 Late；本地墓碑先判 ⇒ 抛）
        h.sendResponse(make_response_packet(block, CMD_READ, 0, false, id, true, 2));
        REQUIRE_THROWS_AS(h.gen.tick(), TlmUnitBoundaryError);
    }

    SECTION("Unknown（孤儿响应）⇒ decode fail-loud") {
        GenWithRawPeer h(json{{"num_requests", 1}});
        tlm_unit::TxnBlock ub{};
        ub.handle = TransactionTracker::instance().next_issued() + 4096;
        ub.sibling_total = 1;
        ub.type_id = MemMappedTrafficGeneratorShell::payload_type_id();
        ub.len = 4;
        h.sendResponse(make_response_packet(ub, CMD_READ, 0, false, 0, true, 0));
        REQUIRE_THROWS_AS(h.gen.tick(), TlmUnitBoundaryError);
        REQUIRE(h.gen.issuedRequests() == 0);  // 未见异常前进
    }
}

TEST_CASE("T5: last 一致性违例 ⇒ fail-loud + 清根子树（不静默截断）", "[traffic_gen][shell]") {
    GenWithRawPeer h(json{{"num_requests", 1}, {"op_mode", "read"}});
    h.gen.tick();
    Packet* req = h.takeRequest();
    const auto block = tlm_unit::get_txn_block(*req->payload);
    const auto* rext = req->payload->get_extension<MemMappedReqExt>();
    const std::uint8_t id = rext->id;
    PacketPool::get().release(req);

    // 单拍读响应 last == 0 ⇒ 违例
    h.sendResponse(make_response_packet(block, CMD_READ, 0, false, id, /*last=*/false, 0));
    REQUIRE_THROWS_AS(h.gen.tick(), TlmUnitBoundaryError);
    // 错误路径清理：根子树（全局账本）已清 + 本地条目/租约已清
    REQUIRE_FALSE(TransactionTracker::instance().contains(block.handle));
    REQUIRE(h.gen.findLocalTxn(block.handle) == nullptr);
    REQUIRE(h.gen.activeLeases() == 0);
}

TEST_CASE("T5: 回执异常（completed 无 active 租约 / 未绑定 handle / 重复）",
          "[traffic_gen][shell]") {
    GenWithRawPeer h(json{{"num_requests", 1}});
    // 无 active 租约
    REQUIRE_THROWS_AS(h.gen.onCompletedReceipt(7), TlmUnitBoundaryError);

    // 已租出但尚未绑定 handle（许可拍 vs fire 拍之间）
    // 取避开下一 handle 低 4 位的 id（否则会撞 ⛔ id == handle & 0xF 防御断言）
    const std::uint8_t upcoming_low =
        static_cast<std::uint8_t>(TransactionTracker::instance().next_issued() & 0xFULL);
    const std::uint8_t forced = static_cast<std::uint8_t>((upcoming_low + 1u) % 16u);
    h.gen.issuePermitWithId(forced);
    REQUIRE_THROWS_AS(h.gen.onCompletedReceipt(forced), TlmUnitBoundaryError);

    // tick 后请求 fire（handle 绑定）；hand receipt 一次 ⇒ 收口 + 释放
    h.gen.tick();
    REQUIRE(h.hasRequest());
    Packet* req = h.takeRequest();
    const auto block = tlm_unit::get_txn_block(*req->payload);
    PacketPool::get().release(req);

    REQUIRE_NOTHROW(h.gen.onCompletedReceipt(forced));
    REQUIRE(h.gen.isLocalCompleted(block.handle));  // 收口 ⇒ 本地墓碑
    REQUIRE(h.gen.activeLeases() == 0);
    // 同一 id 再次 completed（无 active 租约）⇒ fail-loud
    REQUIRE_THROWS_AS(h.gen.onCompletedReceipt(forced), TlmUnitBoundaryError);
    TransactionTracker::instance().remove(block.handle);
}

TEST_CASE("T5: 错误计数（ok = Resp∈{Okay,ExOkay} && !corrupt；Retry/Denied/SlaveErr/DecErr 终结）",
          "[traffic_gen][shell]") {
    struct Case {
        std::uint8_t resp;
        bool corrupt;
        bool expect_ok;
    };
    const std::vector<Case> cases = {
        {0, false, true},  {0, true, false}, {1, false, true},  {1, true, false},
        {2, false, false}, {2, true, false}, {3, false, false}, {4, false, false},
        {4, true, false},  {5, false, false}, {5, true, false},
    };
    for (const auto& c : cases) {
        GenWithRawPeer h(json{{"num_requests", 1}, {"op_mode", "read"}});
        h.gen.tick();
        REQUIRE(h.hasRequest());
        Packet* req = h.takeRequest();
        const auto block = tlm_unit::get_txn_block(*req->payload);
        const auto* rext = req->payload->get_extension<MemMappedReqExt>();
        const std::uint8_t id = rext->id;
        PacketPool::get().release(req);
        h.sendResponse(make_response_packet(block, CMD_READ, c.resp, c.corrupt, id, true, 0));
        REQUIRE_NOTHROW(h.gen.tick());
        if (c.expect_ok) {
            REQUIRE(h.gen.okResponses() == 1);
            REQUIRE(h.gen.errorResponses() == 0);
        } else {
            REQUIRE(h.gen.okResponses() == 0);
            REQUIRE(h.gen.errorResponses() == 1);
        }
        REQUIRE(h.gen.activeLeases() == 0);
        REQUIRE(h.gen.isDone());
        REQUIRE_FALSE(TransactionTracker::instance().contains(block.handle));
        // 终结后（含 Retry/Denied）不重投：再 tick 不再发新请求
        h.gen.tick();
        REQUIRE_FALSE(h.hasRequest());
        REQUIRE(h.gen.issuedRequests() == 1);
    }
}

TEST_CASE("T5: num_requests 优雅 drain（停新 permit、排空在途、不抛错）",
          "[traffic_gen][shell]") {
    E2E e(json{{"num_requests", 3}, {"op_mode", "mixed"}, {"rng_seed", 5}}, json::object());
    REQUIRE(e.run_until_done(500));
    REQUIRE(e.gen.issuedRequests() == 3);
    REQUIRE(e.gen.okResponses() + e.gen.errorResponses() == 3);
    REQUIRE(e.gen.activeLeases() == 0);
    REQUIRE(e.peer.servedRequests() == 3);
    // 再跑若干拍：不抛错、不重投
    REQUIRE_NOTHROW(e.run_until_done(20));
    REQUIRE(e.gen.issuedRequests() == 3);
}

TEST_CASE("T5: max_cycles 默认 10000（未传 ⇒ 不无限跑）；触达 ⇒ fail-loud + 抛前清理",
          "[traffic_gen][shell]") {
    // 默认 10000：num_requests=0（不限）+ 无响应（原始 peer 只收不回）
    {
        GenWithRawPeer h(json::object());
        int ticks = 0;
        bool threw = false;
        try {
            for (int i = 0; i < 20000; ++i) {
                ++ticks;
                h.gen.tick();
                if (h.hasRequest()) {
                    Packet* req = h.takeRequest();
                    PacketPool::get().release(req);
                }
            }
        } catch (const TlmUnitBoundaryError& e) {
            threw = true;
            REQUIRE(std::string(e.what()).find("10000") != std::string::npos);
        }
        REQUIRE(threw);
        REQUIRE(ticks == 10000);
    }

    // 显式 max_cycles=5：触达 fail-loud + 清理断言（停许可/清根子树/排空端口队列）
    {
        GenWithRawPeer h(json{{"max_cycles", 5}, {"num_requests", 1}});
        std::uint64_t sent_handle = 0;
        bool threw = false;
        try {
            for (int i = 0; i < 10; ++i) {
                h.gen.tick();
                if (h.hasRequest()) {
                    Packet* req = h.takeRequest();
                    sent_handle = tlm_unit::get_txn_block(*req->payload).handle;
                    PacketPool::get().release(req);
                }
            }
        } catch (const TlmUnitBoundaryError&) {
            threw = true;
        }
        REQUIRE(threw);
        REQUIRE(h.gen.activeLeases() == 0);
        REQUIRE_FALSE(h.gen.masterLeaf()->has_pending_permit());
        REQUIRE(h.gen.localTxnCount() == 0);
        REQUIRE_FALSE(h.gen.reqOut()->hasResponse());
        REQUIRE(sent_handle != 0);
        REQUIRE_FALSE(TransactionTracker::instance().contains(sent_handle));
        REQUIRE(h.gen.elapsedCycles() == 0);  // 抛前已清本地状态
    }
}

TEST_CASE("T5: saved_cmd == CMD_INVALID；cmd 来源与响应 cmd 还原", "[traffic_gen][shell]") {
    // 生成器侧 beginSelfTxn 写出的 saved_cmd 恒为 CMD_INVALID
    {
        GenWithRawPeer h(json{{"num_requests", 1}, {"op_mode", "write"}});
        h.gen.tick();
        REQUIRE(h.hasRequest());
        Packet* req = h.takeRequest();
        REQUIRE(req->cmd == CMD_WRITE);
        const auto block = tlm_unit::get_txn_block(*req->payload);
        const auto* lt = h.gen.findLocalTxn(block.handle);
        REQUIRE(lt != nullptr);
        REQUIRE(lt->saved_cmd == CMD_INVALID);
        PacketPool::get().release(req);
        h.gen.reset();
    }
    // 跨壳：响应 cmd 由对端壳 3 参 encode_external_response 还原（读/写）
    {
        for (const char* mode : {"read", "write"}) {
            E2E e(json{{"num_requests", 1}, {"op_mode", mode}, {"rng_seed", 2}},
                   json::object());
            REQUIRE(e.run_until_done(200));
            REQUIRE(e.gen.responseLog().size() == 1);
            REQUIRE(e.gen.responseLog()[0].is_write == (std::string(mode) == "write"));
        }
    }
}

TEST_CASE("T5: 复位角色 2（cleanupRootLocalTxns 先于 TlmUnit::do_reset）+ 不重复 reset 子叶",
          "[traffic_gen][shell]") {
    GenWithRawPeer h(json{{"num_requests", 1}});
    h.gen.tick();
    REQUIRE(h.hasRequest());
    Packet* req = h.takeRequest();
    const auto block = tlm_unit::get_txn_block(*req->payload);
    PacketPool::get().release(req);
    REQUIRE(h.gen.isLocalCompleted(block.handle) == false);
    REQUIRE(h.gen.findLocalTxn(block.handle) != nullptr);
    REQUIRE(TransactionTracker::instance().contains(block.handle));

    // 复位：若 TlmUnit::do_reset 先清本地表 ⇒ cleanupRootLocalTxns 看不到 active ⇒ 账本残留
    h.gen.reset();
    REQUIRE_FALSE(TransactionTracker::instance().contains(block.handle));
    REQUIRE(h.gen.localTxnCount() == 0);
    REQUIRE(h.gen.activeLeases() == 0);
    REQUIRE(h.gen.issuedRequests() == 0);
    REQUIRE(h.gen.masterLeaf()->state() ==
            tlm_unit::mem_mapped::MemMappedMasterGenLeaf::State::Idle);

    // 复位后迟到响应按 Late 排空不抛
    h.sendResponse(make_response_packet(block, CMD_READ, 0, false, 0, true, 0));
    REQUIRE_NOTHROW(h.gen.tick());

    // reset cycle 可重入（第二轮仍能发请求）
    h.gen.tick();
    REQUIRE(h.hasRequest());
    Packet* req2 = h.takeRequest();
    PacketPool::get().release(req2);
    h.gen.reset();
}

// ════════════════════════════════════════════════════════════════════════════
// M5 · 跨壳 E2E（生成器壳 ⇄ 对端壳）
// ════════════════════════════════════════════════════════════════════════════

TEST_CASE("T5: 跨壳 E2E（Ram）事务层闭环 + id 跨壳保真 + 回读副作用",
          "[traffic_gen][shell]") {
    const json gparams = json{{"num_requests", 6}, {"op_mode", "mixed"}, {"rng_seed", 1},
                              {"dut_model", "ram"}, {"addr_base", 0}, {"addr_span", 64}};
    E2E e(gparams, json::object());
    REQUIRE(e.run_until_done(1000));
    REQUIRE(e.gen.issuedRequests() == 6);
    REQUIRE(e.gen.okResponses() == 6);
    REQUIRE(e.gen.errorResponses() == 0);
    REQUIRE(e.gen.activeLeases() == 0);
    REQUIRE(e.peer.servedRequests() == 6);
    REQUIRE(e.gen.responseLog().size() == 6);
    for (const auto& rec : e.gen.responseLog()) {
        REQUIRE(rec.resp == 0u);
        REQUIRE_FALSE(rec.corrupt);
        REQUIRE(rec.last);
        REQUIRE(rec.id < 16);
    }
    // 回读序列副作用：mixed 序列含写亦含读（PRNG 固定 ⇒ 事务数 > 0 且涵盖读写）
    bool saw_read = false, saw_write = false;
    for (const auto& rec : e.gen.responseLog()) {
        if (rec.is_write) {
            saw_write = true;
        } else {
            saw_read = true;
        }
    }
    REQUIRE(saw_read);
    REQUIRE(saw_write);
}

TEST_CASE("T5: 跨壳 E2E（RegBlock）事务层闭环", "[traffic_gen][shell]") {
    const json gparams = json{{"num_requests", 4},
                              {"op_mode", "mixed"},
                              {"rng_seed", 3},
                              {"dut_model", "reg_block"}};
    E2E e(gparams, json{{"dut_model", "reg_block"}});
    REQUIRE(e.run_until_done(1000));
    REQUIRE(e.gen.issuedRequests() == 4);
    REQUIRE(e.gen.okResponses() == 4);
    REQUIRE(e.gen.errorResponses() == 0);
    REQUIRE(e.peer.servedRequests() == 4);
}

TEST_CASE("T5: 同配置两次运行 hash 相同（事务层结果序列确定性）",
          "[traffic_gen][shell]") {
    auto run_hash = []() -> std::uint64_t {
        const json gparams = json{{"num_requests", 8}, {"op_mode", "mixed"}, {"rng_seed", 77},
                                  {"addr_span", 128}};
        E2E e(gparams, json::object());
        REQUIRE(e.run_until_done(2000));
        std::uint64_t hash = 1469598103934665603ULL;
        for (const auto& rec : e.gen.responseLog()) {
            auto mix = [&](std::uint64_t v) {
                hash ^= v;
                hash *= 1099511628211ULL;
            };
            mix(rec.data);
            mix(rec.resp);
            mix(rec.corrupt ? 1u : 0u);
            mix(rec.last ? 1u : 0u);
            mix(rec.is_write ? 1u : 0u);
        }
        return hash;
    };
    const std::uint64_t h1 = run_hash();
    const std::uint64_t h2 = run_hash();
    REQUIRE(h1 == h2);
}

TEST_CASE("T5: 参数面越界（cpphdl OFF 抛 ParamValidationError）+ 两壳 JSON 装配 1 条 connections",
          "[traffic_gen][shell]") {
#ifndef CPPTLM_WITH_MEM_MAPPED_CPPHDL_BRIDGE
    {
        MemMappedTargetShell t("t_off", nullptr);
        REQUIRE_THROWS_AS(t.set_config(json{{"backend", "cpphdl"}}),
                          cpptlm::ParamValidationError);
    }
#endif
    // ensure_* 幂等 + 注册表可见
    tlm_unit::mem_mapped::ensure_mem_mapped_traffic_generator_shell_registered();
    tlm_unit::mem_mapped::ensure_mem_mapped_target_shell_registered();
    const auto types_before = ModuleFactory::getRegisteredTypes();
    tlm_unit::mem_mapped::ensure_mem_mapped_traffic_generator_shell_registered();
    tlm_unit::mem_mapped::ensure_mem_mapped_target_shell_registered();
    const auto types_after = ModuleFactory::getRegisteredTypes();
    REQUIRE(types_before == types_after);
    auto has_type = [](const std::vector<std::string>& v, const std::string& t) {
        return std::find(v.begin(), v.end(), t) != v.end();
    };
    REQUIRE(has_type(types_after, "MemMappedTrafficGeneratorShell"));
    REQUIRE(has_type(types_after, "MemMappedTargetShell"));
    // 新类型名不含 poc 子串
    REQUIRE(std::string("MemMappedTrafficGeneratorShell").find("poc") == std::string::npos);
    REQUIRE(std::string("MemMappedTargetShell").find("poc") == std::string::npos);

    // JSON 装配：仅 1 条 connections[]（gen.req_out → peer.req_in）；canonical pair 自动双边
    // 入环图（无环假阳性 ⇒ instantiateAll 成功）
    const json cfg = json{
        {"modules",
         json::array({json{{"name", "gen"},
                           {"type", "MemMappedTrafficGeneratorShell"},
                           {"params", {{"num_requests", 2}, {"rng_seed", 4}}}},
                      json{{"name", "peer"},
                           {"type", "MemMappedTargetShell"},
                           {"params", json::object()}}})},
        {"connections", json::array({json{{"src", "gen.req_out"}, {"dst", "peer.req_in"}}})},
    };
    EventQueue eq;
    ModuleFactory factory(&eq);
    factory.set_config_source("<test:traffic-gen-e2e>");
    REQUIRE(factory.instantiateAll(cfg));
    auto* gen = dynamic_cast<MemMappedTrafficGeneratorShell*>(factory.getInstance("gen"));
    auto* peer = dynamic_cast<MemMappedTargetShell*>(factory.getInstance("peer"));
    REQUIRE(gen != nullptr);
    REQUIRE(peer != nullptr);
    for (int i = 0; i < 100 && !gen->isDone(); ++i) {
        gen->tick();
        peer->tick();
    }
    REQUIRE(gen->isDone());
    REQUIRE(gen->okResponses() == 2);

    // canonical 角色错配（src = Target / dst = Initiator）⇒ Step 6 专属报错
    const json bad = json{
        {"modules",
         json::array({json{{"name", "gen"},
                           {"type", "MemMappedTrafficGeneratorShell"}},
                      json{{"name", "peer"},
                           {"type", "MemMappedTargetShell"}}})},
        {"connections", json::array({json{{"src", "peer.req_in"}, {"dst", "gen.req_out"}}})},
    };
    const RunResult r = run_factory(bad);
    INFO("stderr: " << r.stderr_text);
    REQUIRE_FALSE(r.ok);
    REQUIRE(r.stderr_text.find("角色错配") != std::string::npos);
}

TEST_CASE("T5: --list-types（cpptlm_sim）含两壳；ensure_* 链接可达", "[traffic_gen][shell]") {
    // 取同目录（<build>/bin）下的 cpptlm_sim
    char exe_buf[4096];
    const ssize_t n = ::readlink("/proc/self/exe", exe_buf, sizeof(exe_buf) - 1);
    REQUIRE(n > 0);
    exe_buf[n] = '\0';
    const std::string self = exe_buf;
    const std::size_t slash = self.find_last_of('/');
    REQUIRE(slash != std::string::npos);
    const std::string sim = self.substr(0, slash + 1) + "cpptlm_sim";
    std::ifstream probe(sim);
    if (!probe.good()) {
        WARN("cpptlm_sim 不存在（" << sim << "），跳过 --list-types 外部取证");
        return;
    }
    const std::string cmd = "\"" + sim + "\" --list-types --json 2>/dev/null";
    FILE* fp = ::popen(cmd.c_str(), "r");
    REQUIRE(fp != nullptr);
    std::string out;
    char buf[4096];
    std::size_t got = 0;
    while ((got = std::fread(buf, 1, sizeof(buf), fp)) > 0) {
        out.append(buf, got);
    }
    const int rc = ::pclose(fp);
    INFO("cpptlm_sim --list-types --json: " << out);
    REQUIRE(rc == 0);
    REQUIRE(out.find("MemMappedTrafficGeneratorShell") != std::string::npos);
    REQUIRE(out.find("MemMappedTargetShell") != std::string::npos);
}

// ════════════════════════════════════════════════════════════════════════════
// AC 汇总补充用例（AC-5 / AC-9 / AC-12 / AC-15 / AC-16 / AC-17 / AC-21）
// ════════════════════════════════════════════════════════════════════════════

TEST_CASE("T5: type_id 幂等（两壳同一 id；多实例构造不耗尽 256 槽）",
          "[traffic_gen][shell]") {
    const std::uint8_t id1 = MemMappedTrafficGeneratorShell::payload_type_id();
    for (int i = 0; i < 5; ++i) {
        REQUIRE(MemMappedTrafficGeneratorShell::payload_type_id() == id1);
        REQUIRE(MemMappedTargetShell::payload_type_id() == id1);
    }
    const std::size_t before = payload_type_registry::instance().size();
    EventQueue eq;
    for (int i = 0; i < 3; ++i) {
        MemMappedTrafficGeneratorShell g("g" + std::to_string(i), &eq);
        MemMappedTargetShell t("t" + std::to_string(i), &eq);
        (void)g;
        (void)t;
    }
    REQUIRE(payload_type_registry::instance().size() == before);
    REQUIRE(MemMappedTrafficGeneratorShell::payload_type_id() == id1);
    REQUIRE(MemMappedTargetShell::payload_type_id() == id1);
    REQUIRE(payload_type_registry::instance().contains_id(id1));
}

TEST_CASE("T5: 响应缺 MemMappedRespExt ⇒ 解码后非空 fail-loud", "[traffic_gen][shell]") {
    GenWithRawPeer h(json{{"num_requests", 1}, {"op_mode", "read"}});
    h.gen.tick();
    REQUIRE(h.hasRequest());
    Packet* req = h.takeRequest();
    const auto block = tlm_unit::get_txn_block(*req->payload);
    PacketPool::get().release(req);
    // 造响应包：encode_external_response 但**不**挂 RespExt
    Packet* rsp = PacketPool::get().acquire();
    rsp->payload->set_address(0);
    rsp->payload->set_data_length(4);
    tlm_unit::encode_external_response(*rsp, block, CMD_READ);
    h.sendResponse(rsp);
    REQUIRE_THROWS_AS(h.gen.tick(), TlmUnitBoundaryError);
    TransactionTracker::instance().remove(block.handle);
}

TEST_CASE("T5: 响应 cmd 与请求方向不一致 ⇒ fail-loud；写响应 last==0 亦违例",
          "[traffic_gen][shell]") {
    SECTION("read 请求返回 CMD_WRITE 响应") {
        GenWithRawPeer h(json{{"num_requests", 1}, {"op_mode", "read"}});
        h.gen.tick();
        Packet* req = h.takeRequest();
        const auto block = tlm_unit::get_txn_block(*req->payload);
        const std::uint8_t id = req->payload->get_extension<MemMappedReqExt>()->id;
        PacketPool::get().release(req);
        h.sendResponse(make_response_packet(block, CMD_WRITE, 0, false, id, true, 0));
        REQUIRE_THROWS_AS(h.gen.tick(), TlmUnitBoundaryError);
        REQUIRE_FALSE(TransactionTracker::instance().contains(block.handle));
    }
    SECTION("write 请求返回 last==0 响应") {
        GenWithRawPeer h(json{{"num_requests", 1}, {"op_mode", "write"}});
        h.gen.tick();
        Packet* req = h.takeRequest();
        const auto block = tlm_unit::get_txn_block(*req->payload);
        const std::uint8_t id = req->payload->get_extension<MemMappedReqExt>()->id;
        PacketPool::get().release(req);
        h.sendResponse(make_response_packet(block, CMD_WRITE, 0, false, id, /*last=*/false, 0));
        REQUIRE_THROWS_AS(h.gen.tick(), TlmUnitBoundaryError);
        REQUIRE_FALSE(TransactionTracker::instance().contains(block.handle));
    }
}

TEST_CASE("T5: AC-15 两个 ready 对象分别断言 + beat_len 恒 0 + wr_beat.last 显式 1",
          "[traffic_gen][shell]") {
    // ① 生成器壳相①写请求侧 3 个 ready 恒 1
    GenWithRawPeer h(json{{"num_requests", 1}, {"op_mode", "read"}});
    h.gen.tick();
    auto* leaf = h.gen.masterLeaf();
    REQUIRE(leaf != nullptr);
    REQUIRE(leaf->rd_req_slot().ready);
    REQUIRE(leaf->wr_addr_slot().ready);
    REQUIRE(leaf->wr_beat_slot().ready);
    // 响应侧 In 槽 ready 由 master 叶在 WaitRdResp 置 1（下一拍 comb）
    h.gen.tick();
    REQUIRE(leaf->rd_beat_slot().ready);
    // beat_len 生成侧恒 0
    REQUIRE(leaf->last_beat().rd_req_payload.len.read() == 0u);
    REQUIRE(h.gen.requestLog().size() == 1);
    REQUIRE(h.gen.requestLog()[0].beat_len == 0u);
    REQUIRE(h.gen.requestLog()[0].opcode == 0u);
    REQUIRE(h.gen.requestLog()[0].size == 2u);
    REQUIRE(h.gen.requestLog()[0].burst == 0u);
    Packet* req = h.takeRequest();
    PacketPool::get().release(req);
    h.gen.reset();

    // 写请求：wr_beat payload 的 last 显式 1（即便 valid 此刻为 false，请求 fire 拍已携带）
    GenWithRawPeer w(json{{"num_requests", 1}, {"op_mode", "write"}});
    w.gen.tick();
    auto* wleaf = w.gen.masterLeaf();
    REQUIRE(wleaf->wr_beat_slot().payload.last.read() == 1);
    REQUIRE(wleaf->last_beat().wr_beat_payload.last.read() == 1);
    REQUIRE(wleaf->last_beat().wr_beat_payload.wstrb.read() == 0xFu);
    REQUIRE(w.gen.requestLog().size() == 1);
    REQUIRE(w.gen.requestLog()[0].is_write);
    REQUIRE(w.gen.requestLog()[0].wstrb == 0xFu);
    REQUIRE(w.gen.requestLog()[0].beat_len == 0u);
    Packet* wreq = w.takeRequest();
    PacketPool::get().release(wreq);
}

TEST_CASE("T5: inject_illegal 负控（非法流回 SlaveErr + response_status GENERIC）",
          "[traffic_gen][shell]") {
    // 目标壳侧：越窗读 ⇒ DUT 叶回 SlaveErr，response_status = TLM_GENERIC_ERROR_RESPONSE
    {
        RawToTarget h;
        const std::uint8_t tid = MemMappedTargetShell::payload_type_id();
        tlm_unit::TxnBlock b = new_registered_block(tid);
        Packet* req = make_request_packet(b, /*addr=*/0x400, CMD_READ, 0, 2, 0, 0, 4, 0, 0);
        REQUIRE(h.src.send(req));
        for (int i = 0; i < 10 && !h.src.hasResponse(); ++i) h.target.tick();
        REQUIRE(h.src.hasResponse());
        Packet* rsp = h.src.drainResponse();
        REQUIRE(rsp != nullptr);
        REQUIRE(rsp->payload->get_response_status() == tlm::TLM_GENERIC_ERROR_RESPONSE);
        const auto* ext = rsp->payload->get_extension<MemMappedRespExt>();
        REQUIRE(ext != nullptr);
        REQUIRE(ext->resp == 2u);  // SlaveErr
        REQUIRE(ext->last);
        PacketPool::get().release(rsp);
        TransactionTracker::instance().remove(b.handle);
    }
    // 跨壳 E2E：inject_illegal=true，5 类轮转全部回 SlaveErr ⇒ 错误计数（不重投）
    {
        E2E e(json{{"num_requests", 5},
                   {"op_mode", "mixed"},
                   {"rng_seed", 1},
                   {"inject_illegal", true}},
              json::object());
        REQUIRE(e.run_until_done(2000));
        REQUIRE(e.gen.issuedRequests() == 5);
        REQUIRE(e.gen.okResponses() == 0);
        REQUIRE(e.gen.errorResponses() == 5);
        REQUIRE(e.gen.responseLog().size() == 5);
        for (const auto& rec : e.gen.responseLog()) {
            REQUIRE(rec.resp == 2u);  // SlaveErr
            REQUIRE(rec.last);
        }
        REQUIRE(e.gen.requestLog().size() == 5);
        // 五类轮转：非法请求的五项各出现一次（out_of_window / misaligned / bad_size /
        // bad_burst / reserved_opcode）
        bool saw_oow = false, saw_mis = false, saw_size = false, saw_burst = false,
             saw_opcode = false;
        for (const auto& r : e.gen.requestLog()) {
            if (r.addr == 1024u) saw_oow = true;
            if ((r.addr & 0x3u) == 2u) saw_mis = true;
            if (r.size == 1u) saw_size = true;
            if (r.burst == 1u) saw_burst = true;
            if (r.opcode == 0xFu) saw_opcode = true;
        }
        REQUIRE(saw_oow);
        REQUIRE(saw_mis);
        REQUIRE(saw_size);
        REQUIRE(saw_burst);
        REQUIRE(saw_opcode);
    }
}

TEST_CASE("T5: 0/1 拍交付（gen_first true/false）事务层结果一致", "[traffic_gen][shell]") {
    auto fields = [](const E2E& e) {
        std::vector<std::array<std::uint64_t, 5>> out;
        for (const auto& rec : e.gen.responseLog()) {
            out.push_back({rec.data, rec.resp, rec.corrupt ? 1u : 0u, rec.last ? 1u : 0u,
                           rec.is_write ? 1u : 0u});
        }
        return out;
    };
    // 0 拍交付（gen 先 tick） vs 1 拍交付（peer 先 tick：请求落入 peer 队列后下一拍才被取）
    E2E a(json{{"num_requests", 5}, {"op_mode", "mixed"}, {"rng_seed", 11}}, json::object());
    REQUIRE(a.run_until_done(2000, /*gen_first=*/true));
    E2E b(json{{"num_requests", 5}, {"op_mode", "mixed"}, {"rng_seed", 11}}, json::object());
    REQUIRE(b.run_until_done(2000, /*gen_first=*/false));
    REQUIRE(fields(a) == fields(b));
    REQUIRE(a.gen.issuedRequests() == b.gen.issuedRequests());
}

TEST_CASE("T5: settle 结算次序 = 请求 fire 先于响应 fire（0 拍交付构造 + 静态顺序）",
          "[traffic_gen][shell]") {
    // 0 拍交付：响应入队后同 tick 的 drain（step1）→ In 槽 → leaf fire → 结算完成
    GenWithRawPeer h(json{{"num_requests", 1}, {"op_mode", "read"}});
    h.gen.tick();
    Packet* req = h.takeRequest();
    const auto block = tlm_unit::get_txn_block(*req->payload);
    const std::uint8_t id = req->payload->get_extension<MemMappedReqExt>()->id;
    PacketPool::get().release(req);
    h.sendResponse(make_response_packet(block, CMD_READ, 0, false, id, true, 0x55));
    h.gen.tick();  // 响应 drain 与 fire 结算同拍
    REQUIRE(h.gen.okResponses() == 1);
    REQUIRE(h.gen.responseLog().size() == 1);

    // 结算次序静态断言：settleLeafLastBeat 内请求分支先于响应分支
    const std::string code =
        strip_comments(read_source("src/tlm_unit/mem_mapped_traffic_generator_shell.cc"));
    const std::size_t fn = code.find("void MemMappedTrafficGeneratorShell::settleLeafLastBeat");
    REQUIRE(fn != std::string::npos);
    const std::size_t req_branch = code.find("sendRequestFromBeat", fn);
    const std::size_t rsp_branch = code.find("completeFrontResponse", fn);
    REQUIRE(req_branch != std::string::npos);
    REQUIRE(rsp_branch != std::string::npos);
    REQUIRE(req_branch < rsp_branch);
}

TEST_CASE("T5: 两壳未开口 set_stream_adapter / 未进 ChStreamAdapterFactory；无 logicEdges / 复用 pair",
          "[traffic_gen][shell]") {
    EventQueue eq;
    MemMappedTrafficGeneratorShell g("g", &eq);
    MemMappedTargetShell t("t", &eq);
    REQUIRE_FALSE(ChStreamAdapterFactory::get().knows("MemMappedTrafficGeneratorShell"));
    REQUIRE_FALSE(ChStreamAdapterFactory::get().knows("MemMappedTargetShell"));
    REQUIRE(g.logicEdges().empty());
    REQUIRE(t.logicEdges().empty());
    std::vector<std::unique_ptr<PortPair>> out;
    g.collectExternalPairs(out);
    t.collectExternalPairs(out);
    REQUIRE(out.empty());
    // 源码不得登记 registerLogicEdge
    for (const char* f : {"src/tlm_unit/mem_mapped_traffic_generator_shell.cc",
                          "src/tlm_unit/mem_mapped_target_shell.cc",
                          "include/tlm_unit/mem_mapped_traffic_generator_shell.hh",
                          "include/tlm_unit/mem_mapped_target_shell.hh"}) {
        const std::string code = strip_comments(read_source(f));
        REQUIRE(code.find("registerLogicEdge") == std::string::npos);
    }
}

TEST_CASE("T5: ccpphdl 跨模型请求序列一致（ON conditional）", "[traffic_gen][shell]") {
#ifdef CPPTLM_WITH_MEM_MAPPED_CPPHDL_BRIDGE
    auto req_seq = [](const json& peer_params) {
        E2E e(json{{"num_requests", 4}, {"op_mode", "mixed"}, {"rng_seed", 13}}, peer_params);
        REQUIRE(e.run_until_done(4000));
        std::vector<std::array<std::uint64_t, 10>> out;
        for (const auto& r : e.gen.requestLog()) {
            out.push_back({r.opcode, r.size, r.beat_len, r.burst, r.wstrb, r.addr, r.data,
                           r.is_write ? 1u : 0u, 0u, 0u});
        }
        return out;
    };
    const auto behavioral = req_seq(json{{"backend", "behavioral"}});
    const auto cpphdl = req_seq(json{{"backend", "cpphdl"}});
    REQUIRE(behavioral.size() == 4);
    REQUIRE(behavioral == cpphdl);
#else
    // OFF：cpphdl 仍抛 ParamValidationError（既有口径）；无 ON 桥 ⇒ 跨模型仅条件性取证
    MemMappedTargetShell t("t_off2", nullptr);
    REQUIRE_THROWS_AS(t.set_config(json{{"backend", "cpphdl"}}),
                      cpptlm::ParamValidationError);
#endif
}

TEST_CASE("T5: AC-16 公共头探针（非壳头：自包含 + 依赖闭包；壳头豁免两项）",
          "[traffic_gen][shell]") {
#ifndef CPPTLM_CXX_COMPILER
#define CPPTLM_CXX_COMPILER "g++"
#endif
    const std::string src_root = CPPTLM_SOURCE_DIR;
    const std::string inc = " -I\"" + src_root + "/include\" -I\"" + src_root + "/include/core\"" +
                            " -I\"" + src_root + "/external/json\"";
    const std::string cxx = CPPTLM_CXX_COMPILER;

    auto run_cmd = [](const std::string& cmd, int& rc) {
        FILE* fp = ::popen((cmd + " 2>&1").c_str(), "r");
        std::string out;
        if (!fp) {
            rc = -1;
            return out;
        }
        char buf[4096];
        std::size_t got = 0;
        while ((got = std::fread(buf, 1, sizeof(buf), fp)) > 0) out.append(buf, got);
        rc = ::pclose(fp);
        return out;
    };

    struct Probe {
        const char* header;
        bool is_shell;
    };
    const std::vector<Probe> probes = {
        {"tlm_unit/mem_mapped_master_leaf.hh", false},
        {"tlm_unit/mem_mapped_master_gen_leaf.hh", false},
        {"ext/mem_mapped_protocol_exts.hh", false},
        {"tlm_unit/mem_mapped_traffic_generator_shell.hh", true},
        {"tlm_unit/mem_mapped_target_shell.hh", true},
    };
    for (const auto& p : probes) {
        INFO("header: " << p.header);
        std::string flat = tmp_base_dir() + "/tg_probe_" + p.header;
        std::replace(flat.begin(), flat.end(), '/', '_');
        {
            std::ofstream w(flat);
            REQUIRE(w.good());
            w << "#include \"" << p.header << "\"\n";
        }
        int rc = 0;
        // ① 自包含
        run_cmd(cxx + " -std=c++23 -fsyntax-only" + inc + " -x c++ \"" + flat + "\"", rc);
        REQUIRE(rc == 0);
        // ② 依赖闭包
        const std::string deps = run_cmd(cxx + " -std=c++23 -M" + inc + " -x c++ \"" + flat + "\"",
                                         rc);
        REQUIRE(rc == 0);
        REQUIRE(deps.find("/CppHDL/") == std::string::npos);
        if (std::getenv("CPPHDL_ROOT") != nullptr) {
            REQUIRE(deps.find(std::getenv("CPPHDL_ROOT")) == std::string::npos);
        }
        if (!p.is_shell) {
            REQUIRE(deps.find("module_factory.hh") == std::string::npos);
            REQUIRE(deps.find("/print") == std::string::npos);
        }
        std::remove(flat.c_str());
    }
    (void)src_root;
}

TEST_CASE("T5: 复位不重复 reset 子叶（静态 + 行为观测）", "[traffic_gen][shell]") {
    for (const char* f : {"src/tlm_unit/mem_mapped_traffic_generator_shell.cc",
                          "src/tlm_unit/mem_mapped_target_shell.cc"}) {
        const std::string code = strip_comments(read_source(f));
        REQUIRE(code.find("master_leaf_->reset") == std::string::npos);
        REQUIRE(code.find("dut_leaf_->reset") == std::string::npos);
    }
    // 生成器壳：reset 后 master 叶 FSM 回 Idle、PRNG 游标回 seed（子叶确被递归复位）
    GenWithRawPeer h(json{{"num_requests", 1}, {"op_mode", "read"}, {"rng_seed", 21}});
    h.gen.tick();
    REQUIRE(h.gen.masterLeaf()->rngState() != 21u);
    Packet* req = h.takeRequest();
    PacketPool::get().release(req);
    h.gen.reset();
    REQUIRE(h.gen.masterLeaf()->state() ==
            tlm_unit::mem_mapped::MemMappedMasterGenLeaf::State::Idle);
    REQUIRE(h.gen.masterLeaf()->rngState() == 21u);
}

TEST_CASE("T5: 壳成员组合纪律（unique_ptr C++ 组合；⛔ internal_factory / inline modules / 不重复 beginLocalTxn）",
          "[traffic_gen][shell]") {
    for (const char* f : {"src/tlm_unit/mem_mapped_traffic_generator_shell.cc",
                          "src/tlm_unit/mem_mapped_target_shell.cc",
                          "include/tlm_unit/mem_mapped_traffic_generator_shell.hh",
                          "include/tlm_unit/mem_mapped_target_shell.hh"}) {
        const std::string code = strip_comments(read_source(f));
        REQUIRE(code.find("internal_factory") == std::string::npos);
        REQUIRE(code.find("addInstanceForTesting") == std::string::npos);
        REQUIRE(code.find("instantiateAll") == std::string::npos);
    }
    // 两壳头 = unique_ptr C++ 成员组合
    REQUIRE(read_source("include/tlm_unit/mem_mapped_traffic_generator_shell.hh")
                .find("std::unique_ptr<MemMappedMasterGenLeaf>") != std::string::npos);
    REQUIRE(read_source("include/tlm_unit/mem_mapped_target_shell.hh")
                .find("std::unique_ptr<MemMappedSlaveLeafBase>") != std::string::npos);
    // 生成器壳不手工 beginLocalTxn（beginSelfTxn 内部已登记）
    const std::string gcode =
        strip_comments(read_source("src/tlm_unit/mem_mapped_traffic_generator_shell.cc"));
    REQUIRE(gcode.find("beginLocalTxn") == std::string::npos);
    // 成员叶不接受壳壳侧键（拆包转发：叶只收自己的键）
    tlm_unit::mem_mapped::MemMappedMasterGenLeaf leaf("leaf_x", nullptr);
    REQUIRE_THROWS_AS(leaf.set_config(json{{"max_cycles", 5}}),
                      cpptlm::ParamValidationError);
    MemMappedTargetShell t("t_x", nullptr);
    t.set_config(json::object());
    REQUIRE_THROWS_AS(t.dutLeaf()->set_config(json{{"dut_model", "ram"}}),
                      cpptlm::ParamValidationError);
}

TEST_CASE("T5: 生成器壳响应暂存 FIFO 非空时复位后不残留", "[traffic_gen][shell]") {
    // 写流：请求 fire → 下一拍进 WaitWrData；预投响应（cmd=WRITE）⇒ 暂存 FIFO 有项但本拍不 fire
    GenWithRawPeer h(json{{"num_requests", 1}, {"op_mode", "write"}});
    h.gen.tick();  // 请求 fire → WaitWrData
    Packet* req = h.takeRequest();
    const auto block = tlm_unit::get_txn_block(*req->payload);
    const std::uint8_t id = req->payload->get_extension<MemMappedReqExt>()->id;
    PacketPool::get().release(req);

    h.sendResponse(make_response_packet(block, CMD_WRITE, 0, false, id, true, 0));
    h.gen.tick();  // drain → 暂存 FIFO；leaf 在 WaitWrData（wr_resp.ready=0）⇒ 未 fire
    REQUIRE(h.gen.okResponses() == 0);
    REQUIRE(h.gen.activeLeases() == 1);

    h.gen.reset();  // 清本地（含响应暂存 FIFO）
    REQUIRE(h.gen.activeLeases() == 0);
    REQUIRE(h.gen.okResponses() == 0);
    REQUIRE(h.gen.responseLog().empty());
    REQUIRE(h.gen.logicEdges().empty());
    REQUIRE_FALSE(TransactionTracker::instance().contains(block.handle));
    // 复位后 tick 不应把残留响应 fire 出去
    REQUIRE_NOTHROW(h.gen.tick());
    REQUIRE(h.gen.okResponses() == 0);
    REQUIRE(h.gen.responseLog().empty());
}
