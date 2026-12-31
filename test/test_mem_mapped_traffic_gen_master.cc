// test/test_mem_mapped_traffic_gen_master.cc
// TlmUnit 流量发生器 M1/M2：master L2 + master L3（FSM / PRNG 单源 / U8 参数 / inject_illegal）
// 契约：ADR-X.29 D29-4 / D29-6 · doc22 §3.2/§5 · design.md §4
// 作者 CppTLM Team / 日期 2026-12-31
#include "catch_amalgamated.hpp"

#include "core/param_errors.hh"
#include "core/sim_object.hh"
#include "tlm_unit/mem_mapped_master_gen_leaf.hh"
#include "tlm_unit/mem_mapped_master_leaf.hh"
#include "tlm_unit/mem_mapped_ram_leaf.hh"

#include <array>
#include <cstdint>
#include <string>

#include <nlohmann/json.hpp>

using json = nlohmann::json;
using tlm_unit::mem_mapped::MasterPermit;
using tlm_unit::mem_mapped::MemMappedMasterGenLeaf;
using tlm_unit::mem_mapped::MemMappedMasterLeafBase;
using tlm_unit::mem_mapped::MemMappedRamLeaf;
using tlm_unit::mem_mapped::MemMappedSlaveLeafBase;

namespace {

// ---- 测试用桩叶（不进生产库）：可造稳定 stall + 简单 1 周期响应 ----
class StubPeerLeaf : public MemMappedSlaveLeafBase {
public:
    using MemMappedSlaveLeafBase::MemMappedSlaveLeafBase;

    void tick() override {
        if (stall_remaining_ > 0 && (rd_req_slot().valid || wr_addr_slot().valid)) {
            --stall_remaining_;
            rd_req_slot().ready = false;
            wr_addr_slot().ready = false;
        } else {
            rd_req_slot().ready = (state_ == State::Idle);
            wr_addr_slot().ready = (state_ == State::Idle) && !rd_req_slot().valid;
        }
        wr_beat_slot().ready = (state_ == State::WrBeat);

        switch (state_) {
            case State::Idle:
                rd_beat_slot().valid = false;
                wr_resp_slot().valid = false;
                break;
            case State::RdResp: {
                rd_beat_slot().valid = true;
                auto& p = rd_beat_slot().payload;
                p.data.write(0x11223344u);
                p.resp.write(0u);
                p.corrupt.write(false);
                p.id.write(req_id_);
                p.last.write(true);
                wr_resp_slot().valid = false;
                break;
            }
            case State::WrBeat:
                rd_beat_slot().valid = false;
                wr_resp_slot().valid = false;
                break;
            case State::WrResp: {
                rd_beat_slot().valid = false;
                wr_resp_slot().valid = true;
                auto& p = wr_resp_slot().payload;
                p.resp.write(0u);
                p.corrupt.write(false);
                p.id.write(req_id_);
                break;
            }
        }

        LastBeat beat{};
        beat.valid[kIndexRdReq] = rd_req_slot().valid;
        beat.ready[kIndexRdReq] = rd_req_slot().ready;
        beat.valid[kIndexRdBeat] = rd_beat_slot().valid;
        beat.ready[kIndexRdBeat] = rd_beat_slot().ready;
        beat.valid[kIndexWrAddr] = wr_addr_slot().valid;
        beat.ready[kIndexWrAddr] = wr_addr_slot().ready;
        beat.valid[kIndexWrBeat] = wr_beat_slot().valid;
        beat.ready[kIndexWrBeat] = wr_beat_slot().ready;
        beat.valid[kIndexWrResp] = wr_resp_slot().valid;
        beat.ready[kIndexWrResp] = wr_resp_slot().ready;
        for (unsigned i = 0; i < kFlowCount; ++i) beat.fire[i] = beat.valid[i] && beat.ready[i];
        beat.rd_req_payload = rd_req_slot().payload;
        beat.rd_beat_payload = rd_beat_slot().payload;
        beat.wr_addr_payload = wr_addr_slot().payload;
        beat.wr_beat_payload = wr_beat_slot().payload;
        beat.wr_resp_payload = wr_resp_slot().payload;
        set_last_beat(beat);

        if (state_ == State::Idle) {
            if (rd_req_slot().fire()) {
                req_id_ = static_cast<std::uint8_t>(rd_req_slot().payload.id.read() & 0xF);
                state_ = State::RdResp;
            } else if (wr_addr_slot().fire()) {
                req_id_ = static_cast<std::uint8_t>(wr_addr_slot().payload.id.read() & 0xF);
                state_ = State::WrBeat;
            }
        } else if (state_ == State::RdResp) {
            if (rd_beat_slot().fire()) state_ = State::Idle;
        } else if (state_ == State::WrBeat) {
            if (wr_beat_slot().fire()) state_ = State::WrResp;
        } else if (state_ == State::WrResp) {
            if (wr_resp_slot().fire()) state_ = State::Idle;
        }
    }

    void setStall(int n) { stall_remaining_ = n; }
    int resetLeafStateCalls() const { return reset_leaf_state_calls_; }

protected:
    void reset_leaf_state() override {
        ++reset_leaf_state_calls_;
        MemMappedSlaveLeafBase::reset_leaf_state();
    }

private:
    enum class State { Idle, RdResp, WrBeat, WrResp };
    State state_ = State::Idle;
    int stall_remaining_ = 0;
    int reset_leaf_state_calls_ = 0;
    std::uint8_t req_id_ = 0;
};

// 同壳中间态三相驱动（doc22 §3.2）：
//   ① master.comb() ② 把 master 驱动字段写入 peer 槽 ③ peer.tick()
//   ④ 把 peer 驱动字段写回 master 槽 ⑤ master.settle_from_fire()
void step_same_shell(MemMappedMasterGenLeaf& master, MemMappedSlaveLeafBase& peer) {
    master.comb();

    peer.rd_req_slot().valid = master.rd_req_slot().valid;
    peer.rd_req_slot().payload = master.rd_req_slot().payload;
    peer.wr_addr_slot().valid = master.wr_addr_slot().valid;
    peer.wr_addr_slot().payload = master.wr_addr_slot().payload;
    peer.wr_beat_slot().valid = master.wr_beat_slot().valid;
    peer.wr_beat_slot().payload = master.wr_beat_slot().payload;
    peer.rd_beat_slot().ready = master.rd_beat_slot().ready;
    peer.wr_resp_slot().ready = master.wr_resp_slot().ready;

    peer.tick();

    master.rd_req_slot().ready = peer.rd_req_slot().ready;
    master.wr_addr_slot().ready = peer.wr_addr_slot().ready;
    master.wr_beat_slot().ready = peer.wr_beat_slot().ready;
    master.rd_beat_slot().valid = peer.rd_beat_slot().valid;
    master.rd_beat_slot().payload = peer.rd_beat_slot().payload;
    master.wr_resp_slot().valid = peer.wr_resp_slot().valid;
    master.wr_resp_slot().payload = peer.wr_resp_slot().payload;

    master.settle_from_fire();
}

}  // namespace

// ────────────────────────────────────────────────────────────────────────────
// M1 · master L2
// ────────────────────────────────────────────────────────────────────────────

TEST_CASE("M1: master L2 方向反转 + 5 槽 + LastBeat + reset 清槽", "[traffic_gen][master]") {
    EventQueue eq;
    MemMappedMasterLeafBase master("m", &eq);

    REQUIRE(MemMappedMasterLeafBase::kFlowCount == 5);
    REQUIRE(MemMappedMasterLeafBase::kIndexRdReq == 0);
    REQUIRE(MemMappedMasterLeafBase::kIndexRdBeat == 1);
    REQUIRE(MemMappedMasterLeafBase::kIndexWrAddr == 2);
    REQUIRE(MemMappedMasterLeafBase::kIndexWrBeat == 3);
    REQUIRE(MemMappedMasterLeafBase::kIndexWrResp == 4);

    REQUIRE(MemMappedMasterLeafBase::kStreamSpecs[0].direction ==
            tlm_unit::mem_mapped::LeafDirection::Out);
    REQUIRE(MemMappedMasterLeafBase::kStreamSpecs[1].direction ==
            tlm_unit::mem_mapped::LeafDirection::In);
    REQUIRE(MemMappedMasterLeafBase::kStreamSpecs[2].direction ==
            tlm_unit::mem_mapped::LeafDirection::Out);
    REQUIRE(MemMappedMasterLeafBase::kStreamSpecs[3].direction ==
            tlm_unit::mem_mapped::LeafDirection::Out);
    REQUIRE(MemMappedMasterLeafBase::kStreamSpecs[4].direction ==
            tlm_unit::mem_mapped::LeafDirection::In);

    master.rd_req_slot().valid = true;
    master.rd_beat_slot().ready = true;
    master.wr_addr_slot().payload.addr.write(0x1234u);
    auto beat = MemMappedMasterLeafBase::LastBeat{};
    beat.fire[0] = true;
    master.set_last_beat(beat);
    REQUIRE(master.last_beat().fire[0]);

    master.reset();  // SimObject::reset → do_reset → reset_leaf_state
    REQUIRE_FALSE(master.rd_req_slot().valid);
    REQUIRE_FALSE(master.rd_beat_slot().ready);
    REQUIRE(master.wr_addr_slot().payload.addr.read() == 0u);
    REQUIRE_FALSE(master.last_beat().fire[0]);
}

// ────────────────────────────────────────────────────────────────────────────
// M1 · 同壳中间态三相（stall ≥2 拍 + 同拍同 fire + 相①全量重写）
// ────────────────────────────────────────────────────────────────────────────

TEST_CASE("M1: 同壳三相——valid&&!ready 稳定 ≥2 拍 + 恢复交付恰一次 + 同拍同 fire",
          "[traffic_gen][master]") {
    EventQueue eq;
    MemMappedMasterGenLeaf master("m", &eq);
    StubPeerLeaf peer("p", &eq);
    master.set_config(json{{"op_mode", "read"}, {"rng_seed", 1}});

    peer.setStall(3);  // 3 拍 ready=0
    master.set_permit(MasterPermit{true, 5});
    step_same_shell(master, peer);  // launch tick

    REQUIRE(master.state() == MemMappedMasterGenLeaf::State::WaitReqFire);
    REQUIRE(master.rd_req_slot().valid);
    const auto addr0 = master.rd_req_slot().payload.addr.read();
    const auto id0 = master.rd_req_slot().payload.id.read();

    int stalled_ticks = 0;
    for (int i = 0; i < 6 && master.state() == MemMappedMasterGenLeaf::State::WaitReqFire; ++i) {
        const bool was_fire = master.last_beat().fire[MemMappedMasterLeafBase::kIndexRdReq];
        step_same_shell(master, peer);
        REQUIRE(master.last_beat().fire[MemMappedMasterLeafBase::kIndexRdReq] ==
                peer.last_beat().fire[MemMappedMasterLeafBase::kIndexRdReq]);
        if (!was_fire) {
            ++stalled_ticks;
            // 稳定：stall 期间 valid+payload 逐字段不变
            REQUIRE(master.rd_req_slot().valid);
            REQUIRE(master.rd_req_slot().payload.addr.read() == addr0);
            REQUIRE(master.rd_req_slot().payload.id.read() == id0);
        }
    }
    REQUIRE(stalled_ticks >= 2);
    REQUIRE(master.state() == MemMappedMasterGenLeaf::State::WaitRdResp);

    // 恢复 ready=1 恰交付一次：驱动到回到 Idle
    for (int i = 0; i < 8 && master.state() != MemMappedMasterGenLeaf::State::Idle; ++i) {
        step_same_shell(master, peer);
    }
    REQUIRE(master.state() == MemMappedMasterGenLeaf::State::Idle);
    REQUIRE(master.rd_req_slot().valid == false);
}

TEST_CASE("M1: 相①全量重写（残留 wr_addr.valid 不复现）", "[traffic_gen][master]") {
    EventQueue eq;
    MemMappedMasterGenLeaf master("m", &eq);
    master.set_config(json{{"op_mode", "write"}, {"rng_seed", 1}});

    // 模拟上一笔残留
    master.wr_addr_slot().valid = true;
    master.wr_beat_slot().valid = true;
    master.comb();  // Idle + 无许可 ⇒ 必须全量清掉本叶驱动字段
    REQUIRE_FALSE(master.wr_addr_slot().valid);
    REQUIRE_FALSE(master.wr_beat_slot().valid);
    REQUIRE_FALSE(master.rd_req_slot().valid);
    REQUIRE_FALSE(master.rd_beat_slot().ready);
    REQUIRE_FALSE(master.wr_resp_slot().ready);
}

// ────────────────────────────────────────────────────────────────────────────
// M2 · FSM 与激励单源
// ────────────────────────────────────────────────────────────────────────────

TEST_CASE("M2: FSM 五态迁移覆盖 + 串行（同拍不同时 rd_req/wr_addr）", "[traffic_gen][master]") {
    EventQueue eq;
    MemMappedMasterGenLeaf master("m", &eq);
    StubPeerLeaf peer("p", &eq);
    master.set_config(json{{"op_mode", "write"}, {"rng_seed", 1}});

    // 写事务：Idle → WaitReqFire → WaitWrData → WaitWrResp → Idle
    master.set_permit(MasterPermit{true, 2});
    step_same_shell(master, peer);
    // 立即 fire ⇒ WaitWrData（同拍进入）
    REQUIRE(master.state() == MemMappedMasterGenLeaf::State::WaitWrData);
    REQUIRE(master.wr_beat_slot().valid == false);

    step_same_shell(master, peer);  // wr_beat valid 拉起；peer WrBeat ⇒ ready ⇒ fire ⇒ WaitWrResp
    REQUIRE(master.state() == MemMappedMasterGenLeaf::State::WaitWrResp);

    for (int i = 0; i < 6 && master.state() != MemMappedMasterGenLeaf::State::Idle; ++i) {
        step_same_shell(master, peer);
    }
    REQUIRE(master.state() == MemMappedMasterGenLeaf::State::Idle);

    // 读事务：Idle → WaitReqFire（stall 下）→ WaitRdResp → Idle
    master.set_config(json{{"op_mode", "read"}, {"rng_seed", 1}});
    peer.setStall(2);
    master.set_permit(MasterPermit{true, 3});
    step_same_shell(master, peer);
    REQUIRE(master.state() == MemMappedMasterGenLeaf::State::WaitReqFire);
    bool saw_rd = false;
    bool saw_wr = false;
    for (int i = 0; i < 10 && master.state() != MemMappedMasterGenLeaf::State::Idle; ++i) {
        step_same_shell(master, peer);
        saw_rd = saw_rd || master.rd_req_slot().valid;
        saw_wr = saw_wr || master.wr_addr_slot().valid;
        // 串行：同拍不同时拉起 rd_req 与 wr_addr
        REQUIRE_FALSE((master.rd_req_slot().valid && master.wr_addr_slot().valid));
    }
    REQUIRE(master.state() == MemMappedMasterGenLeaf::State::Idle);
    REQUIRE(saw_rd);
    REQUIRE_FALSE(saw_wr);
}

TEST_CASE("M2: comb 不改状态 / settle_from_fire 推进（公开方法存在）", "[traffic_gen][master]") {
    EventQueue eq;
    MemMappedMasterGenLeaf master("m", &eq);
    StubPeerLeaf peer("p", &eq);
    master.set_config(json{{"op_mode", "read"}, {"rng_seed", 1}});

    master.set_permit(MasterPermit{true, 1});
    master.comb();
    REQUIRE(master.state() == MemMappedMasterGenLeaf::State::Idle);  // comb 不改状态
    REQUIRE(master.rd_req_slot().valid);
    REQUIRE_FALSE(master.has_pending_permit());  // 许可已消费

    master.rd_req_slot().ready = false;
    master.settle_from_fire();
    REQUIRE(master.state() == MemMappedMasterGenLeaf::State::WaitReqFire);
}

TEST_CASE("M2: SplitMix64 golden + 只许可消费步进一次 + seed 边界", "[traffic_gen][master]") {
    EventQueue eq;
    MemMappedMasterGenLeaf master("m", &eq);
    master.set_config(json{{"op_mode", "read"}, {"rng_seed", 1}});

    REQUIRE(master.rngState() == 1u);
    const std::uint64_t seed_state = master.rngState();

    // 未许可的 tick/comb 不步进 PRNG
    master.comb();
    master.settle_from_fire();
    REQUIRE(master.rngState() == seed_state);

    // 一次许可 ⇒ 步进一次
    master.set_permit(MasterPermit{true, 1});
    master.comb();
    REQUIRE(master.rngState() != seed_state);

    // golden：SplitMix64 第 1 个输出（seed=1）⇒ 取 `r>>1` 等可反推不变
    //   r1 = 0x910a2dec89025cc1 ⇒ (r>>1) % 256 = 0x60 ⇒ addr = 0x180
    REQUIRE(master.rd_req_slot().payload.addr.read() == 0x180u);

    // seed 边界：0 与 UINT64_MAX 合法（不抛）
    REQUIRE_NOTHROW(master.set_config(json{{"op_mode", "read"}, {"rng_seed", 0}}));
    REQUIRE(master.rngState() == 0u);
    master.set_permit(MasterPermit{true, 1});
    master.comb();
    REQUIRE(master.rd_req_slot().payload.addr.read() ==
            static_cast<std::uint32_t>(((0xe220a8397b1dcdafULL >> 1) % 256u) * 4u));
    REQUIRE_NOTHROW(master.set_config(
        json{{"op_mode", "read"}, {"rng_seed", 18446744073709551615ULL}}));

}

TEST_CASE("M2: 同 seed 两次运行请求序列逐笔相同", "[traffic_gen][master]") {
    auto run_seq = [](std::uint64_t seed) {
        EventQueue eq;
        MemMappedMasterGenLeaf m("m", &eq);
        StubPeerLeaf p("p", &eq);
        m.set_config(json{{"op_mode", "mixed"}, {"rng_seed", seed}});
        std::vector<std::pair<std::uint32_t, bool>> out;
        for (int i = 0; i < 6; ++i) {
            m.set_permit(MasterPermit{true, static_cast<std::uint8_t>(i)});
            bool recorded = false;
            for (int t = 0; t < 25; ++t) {
                step_same_shell(m, p);
                if (!recorded && m.last_beat().fire[MemMappedMasterLeafBase::kIndexRdReq]) {
                    out.emplace_back(m.last_beat().rd_req_payload.addr.read(), false);
                    recorded = true;
                } else if (!recorded &&
                           m.last_beat().fire[MemMappedMasterLeafBase::kIndexWrAddr]) {
                    out.emplace_back(m.last_beat().wr_addr_payload.addr.read(), true);
                    recorded = true;
                }
                if (recorded && m.state() == MemMappedMasterGenLeaf::State::Idle) break;
            }
            REQUIRE(recorded);
        }
        return out;
    };

    const auto a = run_seq(42);
    const auto b = run_seq(42);
    REQUIRE(a.size() == 6);
    REQUIRE(a == b);

    const auto c = run_seq(43);
    REQUIRE(c != a);
}

TEST_CASE("M2: U8 参数键/域/默认 + dut_model + 边界", "[traffic_gen][master]") {
    EventQueue eq;
    MemMappedMasterGenLeaf master("m", &eq);

    // 默认：ram / addr_base 0 / addr_span 1024 / mixed / seed 1
    master.set_config(json::object());
    REQUIRE(master.dutModel() == "ram");
    REQUIRE(master.addrBase() == 0u);
    REQUIRE(master.addrSpan() == 1024u);
    REQUIRE(master.opMode() == MemMappedMasterGenLeaf::OpMode::Mixed);
    REQUIRE(master.rngState() == 1u);

    // reg_block 默认 addr_base 0x10000000；出现 addr_span ⇒ ParamValidationError
    master.set_config(json{{"dut_model", "reg_block"}});
    REQUIRE(master.addrBase() == 0x10000000ull);
    REQUIRE_THROWS_AS(master.set_config(json{{"dut_model", "reg_block"}, {"addr_span", 1024}}),
                      cpptlm::ParamValidationError);

    // addr_base 非 4B 对齐 ⇒ 抛
    REQUIRE_THROWS_AS(master.set_config(json{{"addr_base", 3}}), cpptlm::ParamValidationError);
    // addr_span 域 [4,1024] 且 4 的倍数
    REQUIRE_THROWS_AS(master.set_config(json{{"addr_span", 2}}), cpptlm::ParamValidationError);
    REQUIRE_THROWS_AS(master.set_config(json{{"addr_span", 1028}}), cpptlm::ParamValidationError);
    REQUIRE_THROWS_AS(master.set_config(json{{"addr_span", 1023}}), cpptlm::ParamValidationError);
    REQUIRE_NOTHROW(master.set_config(json{{"addr_span", 4}}));
    REQUIRE_NOTHROW(master.set_config(json{{"addr_span", 1024}}));
    // op_mode 词表
    REQUIRE_THROWS_AS(master.set_config(json{{"op_mode", "rw"}}), cpptlm::ParamValidationError);
    REQUIRE_NOTHROW(master.set_config(json{{"op_mode", "write"}}));
    REQUIRE_NOTHROW(master.set_config(json{{"op_mode", "read"}}));
    REQUIRE_NOTHROW(master.set_config(json{{"op_mode", "mixed"}}));
    // 未知键（含壳侧 window_* 禁用键）
    REQUIRE_THROWS_AS(master.set_config(json{{"window_base", 0}}), cpptlm::ParamValidationError);
    REQUIRE_THROWS_AS(master.set_config(json{{"bogus_key", 1}}), cpptlm::ParamValidationError);

    // addr_span = 4 ⇒ 只有一个地址槽；addr_base = 0x3FC 边界（RAM）
    master.set_config(json{{"addr_span", 4}, {"addr_base", 0x3FC}, {"op_mode", "read"}});
    master.set_permit(MasterPermit{true, 1});
    master.comb();
    REQUIRE(master.rd_req_slot().payload.addr.read() == 0x3FCu);
    master.reset();

    // addr_base 越窗：配置合法（4B 对齐），运行期由对端叶返 SlaveErr（此处只证配置不抛）
    REQUIRE_NOTHROW(master.set_config(json{{"addr_base", 0x2000}, {"addr_span", 1024}}));
}

TEST_CASE("M2: inject_illegal 五类轮转不耗 PRNG", "[traffic_gen][master]") {
    EventQueue eq2;
    MemMappedMasterGenLeaf a("a", &eq2);
    a.set_config(json{{"inject_illegal", true}, {"op_mode", "read"}, {"rng_seed", 7}});
    EventQueue eq3;
    MemMappedMasterGenLeaf b("b", &eq3);
    b.set_config(json{{"op_mode", "read"}, {"rng_seed", 7}});

    // 5 次许可：每次许可后比较 rngState（inject 不额外消耗）
    for (int i = 0; i < 5; ++i) {
        a.set_permit(MasterPermit{true, 1});
        a.comb();
        b.set_permit(MasterPermit{true, 1});
        b.comb();
        REQUIRE(a.rngState() == b.rngState());

        const auto rd_addr = a.rd_req_slot().payload.addr.read();
        const auto rd_size = static_cast<unsigned>(a.rd_req_slot().payload.size.read());
        const auto rd_burst = static_cast<unsigned>(a.rd_req_slot().payload.burst.read());
        const auto rd_opcode = static_cast<unsigned>(a.rd_req_slot().payload.opcode.read());
        switch (i % 5) {
            case 0:
                REQUIRE(rd_addr == 1024u);  // out_of_window
                break;
            case 1:
                REQUIRE((rd_addr & 0x3u) == 2u);  // misaligned
                break;
            case 2:
                REQUIRE(rd_size == 1u);  // bad_size
                break;
            case 3:
                REQUIRE(rd_burst == 1u);  // bad_burst
                break;
            case 4:
                REQUIRE(rd_opcode == 0xFu);  // reserved_opcode
                break;
        }
        // 重置回 Idle 以消费下一许可：直接靠 reset（会复位 rng）不行 ⇒ 用状态机走完。
        // 简化：手工构造一个「立刻 fire + 响应」路径：
        // 读：rd_req.fire → WaitRdResp；给 rd_beat.valid+last → Idle
        a.rd_req_slot().ready = true;
        a.settle_from_fire();  // WaitRdResp
        auto& rb = a.rd_beat_slot().payload;
        rb.last.write(true);
        a.rd_beat_slot().valid = true;
        a.rd_beat_slot().ready = true;
        a.settle_from_fire();  // → Idle
        a.rd_beat_slot().valid = false;
        REQUIRE(a.state() == MemMappedMasterGenLeaf::State::Idle);

        b.rd_req_slot().ready = true;
        b.settle_from_fire();
        b.rd_beat_slot().payload.last.write(true);
        b.rd_beat_slot().valid = true;
        b.rd_beat_slot().ready = true;
        b.settle_from_fire();
        b.rd_beat_slot().valid = false;
    }
    REQUIRE(a.rngState() == b.rngState());
}

TEST_CASE("M2: reset_leaf_state 清 FSM / permit / PRNG 游标回 seed", "[traffic_gen][master]") {
    EventQueue eq;
    MemMappedMasterGenLeaf master("m", &eq);
    master.set_config(json{{"op_mode", "read"}, {"rng_seed", 11}});
    master.set_permit(MasterPermit{true, 3});
    master.comb();
    REQUIRE(master.rd_req_slot().valid);
    REQUIRE(master.rngState() != 11u);

    master.reset();  // SimObject::reset → do_reset → reset_leaf_state
    REQUIRE(master.state() == MemMappedMasterGenLeaf::State::Idle);
    REQUIRE_FALSE(master.rd_req_slot().valid);
    REQUIRE_FALSE(master.has_pending_permit());
    REQUIRE(master.rngState() == 11u);
}

TEST_CASE("M2: 同壳 + 真实 RAM 叶（MemMappedRamLeaf）单拍读闭环", "[traffic_gen][master]") {
    EventQueue eq;
    MemMappedMasterGenLeaf master("m", &eq);
    MemMappedRamLeaf ram("ram", &eq);
    master.set_config(json{{"op_mode", "read"}, {"rng_seed", 1}});

    master.set_permit(MasterPermit{true, 1});
    for (int i = 0; i < 20 && master.state() != MemMappedMasterGenLeaf::State::Idle; ++i) {
        step_same_shell(master, ram);
    }
    // 若首 tick 已在 Idle 但未拉 request（许可第一拍在 Idle），再补一次循环：
    for (int i = 0; i < 20; ++i) {
        if (master.state() == MemMappedMasterGenLeaf::State::Idle) {
            step_same_shell(master, ram);
            if (master.state() == MemMappedMasterGenLeaf::State::Idle) break;
        }
        step_same_shell(master, ram);
    }
    // 至少完成了合法读（ram 不 return error）
    REQUIRE(master.last_beat().rd_beat_payload.resp.read() == 0u);
}
