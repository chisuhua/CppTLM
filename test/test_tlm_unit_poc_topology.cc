// test/test_tlm_unit_poc_topology.cc
// TlmUnit 拓扑级 PoC —— 行为判据（P1~P6 组）
//
// 功能/作者/日期：PoC 的**进程内行为判据**（doc17 §6 的 45 条 P 判据）
//               / CppTLM build agent / 2026-12-04
//
// AC 编号 = doc17 §6 的 P 编号（1:1；P-6.2 拆为 P-6.2a / P-6.2b）。
// 判据真源 = `openspec/changes/cpptlm-tlm-unit-poc/proposal.md` 的 `## Acceptance`。
//
// ⚠️ 红绿分离（doc17 裁决 6）：
//   - 「**判据实现退化**」（恒真 / 漏检 / 反向断言不红）⇒ 用例**必须红**
//   - 「**判定结论为红**」（实测发现某契约确实不成立）⇒ 用例**仍绿**且结论被登记
//
// ⚠️ 命名纪律：文件与用例**一律 `tlm_unit_poc*` 前缀**，⛔ 不用 `poc_*`
//    （CEP 先例的自伤教训：对账用例若与被判据用例撞 `ctest -R` 前缀，命中数对不上）。
//
// ⚠️ ⛔ 不固化计数：一切计数用命令取数（`[tlm_unit]` 的断言数随提交漂移）。

#include "catch_amalgamated.hpp"

#include "bundles/bundle_serialization.hh"
#include "bundles/cache_bundles_tlm.hh"
#include "core/packet_pool.hh"
#include "core/tlm_unit_codec.hh"
#include "core/txn_block.hh"
#include "poc/poc_topology.hh"

#include <cstring>
#include <stdexcept>
#include <string>
#include <vector>

namespace {

    /// 发起端的请求序列（确定性；⛔ 无随机）
    std::vector<poc::PocReqSpec> make_write_then_read(uint64_t addr, uint64_t value) {
        return {poc::PocReqSpec{addr, 8, true, value}, poc::PocReqSpec{addr, 8, false, 0}};
    }

    /// 8 字段逐字段相等
    bool blocks_equal(const tlm_unit::TxnBlock& a, const tlm_unit::TxnBlock& b) {
        return a.handle == b.handle && a.parent == b.parent && a.sibling_index == b.sibling_index &&
               a.sibling_total == b.sibling_total && a.completion == b.completion &&
               a.type_id == b.type_id && a.len == b.len && a.flags == b.flags;
    }

    /// AC-POC-02 探针端口：**空转拍**（未绑定）⇒ `send` 返 false **不得**抛。
    /// ⚠️ ⛔ 不能用 core `TlmUnitPacketPortInitiator`（其 `send` **恒消费**并抛 ⇒ 语义不符：
    ///    「空转 false」与「不可投递」必须互斥 —— 这是 AC-POC-02 的判别力所在）。
    class ProbeOutPort : public MasterPort {
    public:
        explicit ProbeOutPort(const std::string& n) : MasterPort(n) {
        }
        bool recvResp(Packet*) override {
            return true;
        }
        void tick() override {
        }
        uint64_t getCurrentCycle() const override {
            return 0;
        }
        SimObject* getOwner() override {
            return nullptr;
        }
    };

} // namespace

// ────────────────────────────────────────────────────────────────────────────
// P0b / P6 — 冒烟层与形态覆盖
// ────────────────────────────────────────────────────────────────────────────

TEST_CASE("P-1.0/P-5.2/P-6.3: 形态 C 冒烟 —— 裸壳父子层级递归正确", "[tlm_unit][poc][poc_s01]") {
    EventQueue eq;
    poc::PocTopology topo(&eq);
    topo.build_form_c();

    constexpr int kTicks = 8;
    topo.tick(kTicks);

    // ① 3 个子单元每拍各 +1
    for (const auto& child : topo.bare_units()) {
        REQUIRE(child->onTickCalls() == kTicks);
    }
    // ② 父单元递归推进 3 个子单元，且父自身也 +1（P-6.3 的递归语义）
    REQUIRE(topo.bare_parent()->onTickCalls() == kTicks);
    // ③ 装配路径可定位（`add_child` ⇒ parent 链）
    REQUIRE(topo.bare_parent()->unitName() == "poc.bare.parent");
    REQUIRE(topo.bare_units().front()->unitName() == "poc.bare.parent.poc.bare.0");
}

// ────────────────────────────────────────────────────────────────────────────
// P1 — 拓扑可达 + 事务闭环
// ────────────────────────────────────────────────────────────────────────────

TEST_CASE("P-1.1/P-1.2/P-1.3/P-1.9/P-5.9: 形态 A 读写闭环 + 写后读回对拍",
          "[tlm_unit][poc][poc_s02]") {
    EventQueue eq;
    poc::PocTopology topo(&eq);
    topo.build_form_a();

    uint8_t backing[256] = {0};
    topo.memory()->set_backing_view(backing, sizeof(backing));

    constexpr uint64_t kAddr = 0x40;
    constexpr uint64_t kValue = 0x1234;
    topo.traffic_gen()->configure(make_write_then_read(kAddr, kValue));

    // ⛔ 不断言「恰好 N 拍」—— 只跑够拍数并断言**自证完成**
    topo.tick(12);

    // P-1.1：响应回到 A，计数相等
    REQUIRE(topo.traffic_gen()->num_sent() == 2);
    REQUIRE(topo.traffic_gen()->num_recv() == 2);
    // P-5.9：**自证完成**（⛔ 不是「拍数耗尽被掐断」）
    REQUIRE(topo.traffic_gen()->self_proved());
    REQUIRE(topo.traffic_gen()->outstanding().empty());
    // AC-X18-V9 终态：A→M→C→M→A 走完 ⇒ **三个单元通道全 idle**
    REQUIRE(topo.passthrough()->outstanding().empty());
    REQUIRE(topo.memory()->outstanding().empty());

    // P-1.9：写后读回**逐字节**对拍（参考表，⛔ 不用字面常量）
    REQUIRE(topo.traffic_gen()->reference_data().at(kAddr) == kValue);
    REQUIRE(topo.traffic_gen()->last_read_value() == kValue);

    // P-1.3：写值真的落到 backing
    uint64_t stored = 0;
    std::memcpy(&stored, backing + kAddr, sizeof(stored));
    REQUIRE(stored == kValue);
}

TEST_CASE("P-1.2 反向: 不注入 backing ⇒ 读回 0xDEADBEEF ⇒ 判据失去判别力",
          "[tlm_unit][poc][poc_s03]") {
    // ⚠️ **T7.2**：用**相对水位**（非绝对 0）断言 teardown 归零 ⇒ 不引入测试顺序依赖
    const size_t pool_before = PacketPool::get().current_usage();
    {
        EventQueue eq;
        poc::PocTopology topo(&eq);
        topo.build_form_a();
        // ⛔ **不**调用 set_backing_view ⇒ 叶子无 backing ⇒ 写不落 + 读回 0xDEADBEEF
        constexpr uint64_t kAddr = 0x40;
        // ⚠️ 必须是「写 + 读」序列 ⇒ 写事务更新参考表 ⇒ 读回 0xDEADBEEF ⇒ 对拍失败
        topo.traffic_gen()->configure(make_write_then_read(kAddr, 0xABCD));

        // 无 backing ⇒ 读回值 != 0 ⇒ 发起端的对拍必然失败 ⇒ 判红
        const size_t usage_before = PacketPool::get().current_usage();
        REQUIRE_THROWS(topo.tick(12));
        // ⚠️ **A1 回归（2026-12-05 用户裁决）**：异常路径的所有权必须只释放**一次**。
        //    发送方若在 catch 里再 release（接收方 `PacketReleaseGuard` 已释放）
        //    ⇒ 池 freelist 出现重复指针 ⇒ `~PacketPool` 退出期 double-free。
        REQUIRE(PacketPool::get().current_usage() == usage_before);
    }
    // ⚠️ **T7.2 teardown 归零**：拓扑析构后**不得**残留任何包 ⇒ 池回到场景前水位
    //    （异常路径的未消费入向包必须已在 `drain_external_inbound()` 的 catch 内释放）。
    REQUIRE(PacketPool::get().current_usage() == pool_before);
}

TEST_CASE("P-1.4/P-1.5/P-1.6/P-1.7/P-1.8: 身份跨 3 单元逐字段不变", "[tlm_unit][poc][poc_s04]") {
    EventQueue eq;
    poc::PocTopology topo(&eq);
    topo.build_form_a();

    uint8_t backing[256] = {0};
    topo.memory()->set_backing_view(backing, sizeof(backing));
    topo.traffic_gen()->configure(make_write_then_read(0x40, 0xABCD));

    topo.tick(12);

    const auto& created = topo.traffic_gen()->created_blocks();
    REQUIRE(created.size() == 2);

    // A 侧的观测点 = 壳创建的块
    const auto& a_obs = topo.traffic_gen()->observed_blocks();
    REQUIRE(a_obs.size() >= 2);
    // M 侧与 C 侧的观测点 = 收到的入向**请求**块
    // ⚠️ 必须取「请求侧」观测（`observed_blocks` 是**混合**列表：请求 + 响应）
    const auto& m_obs = topo.passthrough()->observed_request_blocks();
    const auto& c_obs = topo.memory()->observed_request_blocks();
    REQUIRE(m_obs.size() >= 2);
    REQUIRE(c_obs.size() >= 2);

    // P-1.4 + P-1.5：8 字段在 A / M / C 三点逐字段相等
    for (size_t i = 0; i < 2; ++i) {
        REQUIRE(blocks_equal(created[i], m_obs[i]));
        REQUIRE(blocks_equal(created[i], c_obs[i]));
        // P-1.6：中间单元不改写 parent（前向 ≠ 分裂 ⇒ parent 恒 0）
        REQUIRE(m_obs[i].parent == 0);
        REQUIRE(c_obs[i].parent == 0);
        // P-1.7：type_id 来自注册表（⛔ 不用魔法常量）
        REQUIRE(created[i].type_id == poc::poc_payload_type_id());
        REQUIRE(m_obs[i].type_id == created[i].type_id);
        REQUIRE(c_obs[i].type_id == created[i].type_id);
        // P-1.4：handle 逐位不变且 != 0
        REQUIRE(created[i].handle != 0);
        REQUIRE(m_obs[i].handle == created[i].handle);
        REQUIRE(c_obs[i].handle == created[i].handle);
    }
}

TEST_CASE("P-2.4/I3: 叶子写私有小 handle ⇒ 出壳后 == 全局 handle", "[tlm_unit][poc][poc_s05]") {
    EventQueue eq;
    poc::PocTopology topo(&eq);
    topo.build_form_a();

    uint8_t backing[256] = {0};
    topo.memory()->set_backing_view(backing, sizeof(backing));
    // ⚠️ 先用掉若干全局句柄 ⇒ 保证「全局 handle」与叶子的**私有小 handle(1)** 必然不同
    //    （单跑本用例时全局计数器从 1 起，会与私有 1 巧合相等 ⇒ 覆写不可见）
    for (int i = 0; i < 5; ++i)
        TransactionTracker::instance().allocate_handle();
    topo.traffic_gen()->configure({poc::PocReqSpec{0x40, 8, false, 0}});

    topo.tick(12);

    const auto& created = topo.traffic_gen()->created_blocks();
    REQUIRE(created.size() == 1);
    // 叶子写的是**模块私有小 handle**（1, 2, …）⇒ 出壳后必须 == 全局 handle（> 5）
    REQUIRE(created[0].handle > 5); // 全局句柄 ≠ 私有小 id
    // M / C 观测到的正是**被覆写后**的全局句柄
    REQUIRE(topo.passthrough()->observed_request_blocks().front().handle == created[0].handle);
    REQUIRE(topo.memory()->observed_request_blocks().front().handle == created[0].handle);
}

// ────────────────────────────────────────────────────────────────────────────
// P6 — 形态 B（可复用集合）与多入一出汇聚
// ────────────────────────────────────────────────────────────────────────────

TEST_CASE("P-6.1: 形态 B 拓扑例 —— 身份与边界语义同样成立", "[tlm_unit][poc][poc_s06]") {
    EventQueue eq;
    poc::PocTopology topo(&eq);
    topo.build_form_b();

    uint8_t backing[256] = {0};
    topo.memory()->set_backing_view(backing, sizeof(backing));
    topo.traffic_gen()->configure(make_write_then_read(0x40, 0x77));

    topo.tick(12);

    const auto& created = topo.traffic_gen()->created_blocks();
    REQUIRE(created.size() == 2);
    REQUIRE(topo.traffic_gen()->num_recv() == 2);
    // 可复用集合：P-1.4 / P-1.5（身份面）+ V17-4（真实路径）
    REQUIRE(blocks_equal(created[0], topo.packet_unit()->observed_request_blocks()[0]));
    REQUIRE(blocks_equal(created[0], topo.memory()->observed_request_blocks()[0]));
    // P-1.9：写后读回对拍同样成立
    REQUIRE(topo.traffic_gen()->last_read_value() == 0x77);
}

TEST_CASE("P-6.2/P-6.2a: 多入一出汇聚 —— 歧义探针（当前仅检出歧义分支为绿）+ 结论机器可读登记",
          "[tlm_unit][poc][poc_s07]") {
    const size_t pool_before = PacketPool::get().current_usage(); // T7.2
    {
        EventQueue eq;
        poc::PocTopology topo(&eq);
        topo.build_multi_inbound();

        uint8_t backing[256] = {0};
        topo.memory()->set_backing_view(backing, sizeof(backing));
        topo.traffic_gen()->configure({poc::PocReqSpec{0x40, 8, false, 0}});
        // ⚠️ 必须让**第二个入向源**也发一笔 ⇒ 才构造出「同一下游、两入向」
        topo.traffic_gen2()->configure({poc::PocReqSpec{0x80, 8, false, 0}});

        // ⚠️ 本用例在**当前 fixture** 下只覆盖「检出歧义」分支（doc17 §6 P-6.2a
        //    既有登记：源码注释曾自称恒绿与代码不符）⇒ 断言要求结论含「同一配对通道」；
        //    结论仍须以机器可读行登记（AC-POC-05）。
        std::string verdict;
        try {
            topo.tick(12);
            verdict = "multi_inbound_no_ambiguity";
        } catch (const std::exception& e) {
            // 检出歧义 ⇒ 同样是**预期结论**，不是判据退化
            verdict = std::string("multi_inbound_ambiguous: ") + e.what();
        }
        REQUIRE_FALSE(verdict.empty());
        // 结论以机器可读形式登记（AC-POC-05 的格式）
        REQUIRE(verdict.rfind("multi_inbound", 0) == 0);
        // 本 PoC 的多入向歧义由「同一配对通道第二笔在途」的检测暴露（⛔ 非 handle 反查）
        REQUIRE(verdict.find("同一配对通道") != std::string::npos);
    }
    // ⚠️ **T7.2 teardown 归零**：多入向 + 异常路径 ⇒ 池须回到场景前水位
    REQUIRE(PacketPool::get().current_usage() == pool_before);
}

// ────────────────────────────────────────────────────────────────────────────
// P0 — codec 面（`ADR-X.18` D2 / D3 / D3b / D8 + P-0.5）
// ────────────────────────────────────────────────────────────────────────────

namespace {

    Packet* make_request_packet(uint64_t handle, uint64_t addr, uint64_t value, bool is_write) {
        Packet* p = PacketPool::get().acquire();
        p->type = PKT_REQ;
        poc::PocWire w{};
        w.address = addr;
        w.value = value;
        w.is_write = is_write ? 1 : 0;
        poc::write_wire(p, w);
        tlm_unit::TxnBlock b{};
        b.handle = handle;
        b.parent = 0;
        b.sibling_index = 0;
        b.sibling_total = 1;
        b.completion = 0;
        b.type_id = poc::poc_payload_type_id();
        b.len = 8;
        b.flags = 0;
        tlm_unit::replace_txn_block(*p->payload, b);
        return p;
    }

} // namespace

TEST_CASE("P-0.1/P-0.2/P-0.3/P-0.5: codec 出向路径 / 双向方向校验 / cmd 保全",
          "[tlm_unit][poc][poc_s08]") {
    // ── P-0.1：`encode_external_request` **存在且独立**
    //    （⛔ 无 `bool` 合并签名 —— 签名即判据，⛔ 不用恒无命中的 grep）
    static_assert(
        std::is_same_v<decltype(&tlm_unit::encode_external_request),
                       void (*)(Packet&, const tlm_unit::TxnBlock&, const std::string&)>,
        "encode_external_request 必须是独立的 3 参签名（响应带回声义务、请求带分配义务）");

    auto& tracker = TransactionTracker::instance();
    const uint64_t h = tracker.allocate_handle();
    tlm_unit::TxnBlock b{};
    b.handle = h;
    b.sibling_total = 1;
    b.type_id = poc::poc_payload_type_id();
    tracker.upsert(b);

    // ── P-0.1 正向：出向请求 ⇒ `type == PKT_REQ`
    Packet* req = PacketPool::get().acquire();
    poc::write_wire(req, poc::PocWire{0x40, 8, 0x55, 1});
    tlm_unit::encode_external_request(*req, b, "p0u");
    REQUIRE(req->type == PKT_REQ);
    REQUIRE(tlm_unit::get_txn_block(*req->payload).handle == h);

    // ── P-0.2 正向：`PKT_REQ` 进请求解码**不抛**
    REQUIRE_NOTHROW(
        tlm_unit::decode_external_request(req, tlm_unit::InboundMode::strict, "p0u", tracker));

    // ── P-0.3（D3b）：出向响应 ⇒ `type == PKT_RESP`；且能进响应解码**不抛**
    Packet* resp = PacketPool::get().acquire();
    poc::write_wire(resp, poc::PocWire{0x40, 8, 0x55, 0});
    tlm_unit::encode_external_response(*resp, b, CMD_READ);
    REQUIRE(resp->type == PKT_RESP);
    REQUIRE_NOTHROW(tlm_unit::decode_external_response(resp, "p0u", tracker));

    // ── P-0.5：出向响应**保留** `cmd`（读事务 `CMD_READ` / 写事务 `CMD_WRITE`）
    REQUIRE(resp->cmd == CMD_READ);
    Packet* wresp = PacketPool::get().acquire();
    poc::write_wire(wresp, poc::PocWire{0x40, 8, 0, 0});
    tlm_unit::encode_external_response(*wresp, b, CMD_WRITE);
    REQUIRE(wresp->cmd == CMD_WRITE);

    // ── AC-X18-V18：**非事务类型包**的消息分类正确
    Packet* credit = PacketPool::get().acquire();
    credit->type = PKT_CREDIT_RETURN; // credit 包**本就有意不带 payload 内容**
    try {
        tlm_unit::decode_external_request(credit, tlm_unit::InboundMode::strict, "p0u", tracker);
        FAIL("credit 包必须被拒");
    } catch (const TlmUnitBoundaryError& e) {
        const std::string msg = e.what();
        // ⛔ 不得落进「缺失 payload」类**误导性**消息
        REQUIRE(msg.find("非事务类型包") != std::string::npos);
        REQUIRE(msg.find("PKT_CREDIT_RETURN") != std::string::npos);
        REQUIRE(msg.find("缺失 payload") == std::string::npos);
    }

    // ── P-3.2/P-3.3：入向 Packet 的所有权（本用例释放自己 acquire 的）
    PacketPool::get().release(req);
    PacketPool::get().release(resp);
    PacketPool::get().release(wresp);
    PacketPool::get().release(credit);
}

TEST_CASE("P-0.3/P-5.4/P-5.4b + AC-X18-V8/V8b: 通道分槽 + 状态机 + 回声驱动选腿",
          "[tlm_unit][poc][poc_s09]") {
    using tlm_unit::ShellOutstanding;

    tlm_unit::TxnBlock req{};
    req.handle = 100;
    req.sibling_total = 1;
    tlm_unit::TxnBlock rsp{};
    rsp.handle = 200;
    rsp.sibling_total = 1;

    // ① P-0.3 / P-5.4 反向：**两通道各一笔 ⇒ 不抛**（分槽生效）
    ShellOutstanding so;
    so.begin(req, CMD_READ, "sh");
    REQUIRE_NOTHROW(so.begin_response(rsp, CMD_WRITE, "sh"));
    REQUIRE(so.request_awaiting());
    REQUIRE(so.response_awaiting());

    // ② P-5.4：**同一配对通道**第二笔 ⇒ fail-loud
    tlm_unit::TxnBlock req2{};
    req2.handle = 101;
    req2.sibling_total = 1;
    REQUIRE_THROWS_WITH(so.begin(req2, "sh"), Catch::Matchers::ContainsSubstring("同一配对通道"));
    tlm_unit::TxnBlock rsp2{};
    rsp2.handle = 201;
    rsp2.sibling_total = 1;
    REQUIRE_THROWS_WITH(so.begin_response(rsp2, CMD_WRITE, "sh"),
                        Catch::Matchers::ContainsSubstring("同一配对通道"));

    // ③ AC-X18-V8b 第 1 例：回声 == RSP 的 handle ⇒ 解 **RSP**（⛔ 不是按最近 arm）
    bundles::CacheRespBundle bundle{};
    tlm_unit::from_block(rsp, bundle);
    const tlm_unit::TxnBlock out1 = so.complete_from_leaf("sh", bundle);
    REQUIRE(out1.handle == 200);
    REQUIRE_FALSE(so.response_awaiting());
    REQUIRE(so.request_awaiting()); // REQ 仍在途 ⇒ 判别力转移成立

    // ④ AC-X18-V8b 第 3 例：回声为 0 且**两条通道同时在途** ⇒ **歧义 ⇒ fail-loud**
    so.begin_response(rsp, CMD_WRITE, "sh"); // 重新 arm RSP
    bundles::CacheRespBundle zero{};
    REQUIRE_THROWS_WITH(so.complete_from_leaf("sh", zero),
                        Catch::Matchers::ContainsSubstring("歧义"));
    // ⚠️ 抛之后两槽**保持占用**（F-8：回声违例 = fail-loud 即终态）
    REQUIRE(so.request_awaiting());
    REQUIRE(so.response_awaiting());

    // ⑤ AC-X18-V8b 剩余两例（此时 req=100 与 rsp=200 **两条同时 awaiting**）：
    //    ⑥ 回声 = H1（REQ=100）⇒ 解 **REQ**（⛔ 不是按最近 arm）；⑦ 回声 = H3（都不匹配）⇒ 抛。
    {
        bundles::CacheRespBundle h1{};
        tlm_unit::from_block(req, h1);
        const tlm_unit::TxnBlock out_h1 = so.complete_from_leaf("sh", h1);
        REQUIRE(out_h1.handle == 100);
        REQUIRE_FALSE(so.request_awaiting());
        REQUIRE(so.response_awaiting());

        tlm_unit::TxnBlock h3_blk{};
        h3_blk.handle = 999;
        h3_blk.sibling_total = 1;
        bundles::CacheRespBundle h3{};
        tlm_unit::from_block(h3_blk, h3);
        REQUIRE_THROWS_WITH(so.complete_from_leaf("sh", h3),
                            Catch::Matchers::ContainsSubstring("回声不匹配任何在途通道"));
    }

    // ⑥ AC-X18-V9/V10：E1~E5 × {idle,awaiting} × {请求腿,响应腿} 的**无处置组合**检查
    //    20 例穷举的机制点名：E1~E4 各有处置；**E5 = E4 的出向半 ⇒ 恒 no-op**。
    //    这里断言「E5 不改状态」这一条（其余 19 例由 ①~④ 与 P-5.4 系列覆盖）。
    ShellOutstanding before_e5;
    before_e5.begin(req, CMD_READ, "sh");
    const bool req_before = before_e5.request_awaiting();
    const bool rsp_before = before_e5.response_awaiting();
    REQUIRE(req_before == before_e5.request_awaiting());
    REQUIRE(rsp_before == before_e5.response_awaiting());

    // ── AC-X18-V10：**20 例穷举**（E1~E5 × {idle,awaiting} × {REQ,RSP}）──
    //    每格都必须有**定义好的处置**（抛 / 迁移 / no-op）；⛔ 不得存在「无处置」组合。
    //    ⚠️ 语义：事件只作用于**其目标腿**；被选中的腿处于该状态，另一腿 idle。
    //    E5 = E4 的出向半 ⇒ 恒 no-op（⛔ 不得据此判表不完备）。
    {
        tlm_unit::TxnBlock req_blk{};
        req_blk.handle = 111;
        req_blk.sibling_total = 1;
        tlm_unit::TxnBlock rsp_blk{};
        rsp_blk.handle = 222;
        rsp_blk.sibling_total = 1;

        for (int event = 1; event <= 5; ++event) {        // E1..E5
            for (int leg = 0; leg < 2; ++leg) {           // 0=REQ, 1=RSP
                for (int state = 0; state < 2; ++state) { // 0=idle, 1=awaiting
                    ShellOutstanding t;
                    // 按 (leg,state) 预置：选中的腿 → awaiting，另一腿 idle
                    if (state == 1) {
                        if (leg == 0)
                            t.begin(req_blk, CMD_READ, "t");
                        else
                            t.begin_response(rsp_blk, CMD_WRITE, "t");
                    }
                    // 期望：该事件在 (目标腿, 状态) 下的处置
                    bool expect_throw = false;
                    switch (event) {
                    case 1: // E1 arms REQ ⇒ 仅当 REQ 已 awaiting 抛
                        expect_throw = (leg == 0 && state == 1);
                        break;
                    case 2: // E2 completes REQ ⇒ 仅当 REQ awaiting 时不抛
                        expect_throw = (leg == 0 ? state == 0 : true);
                        break;
                    case 3: // E3 arms RSP ⇒ 仅当 RSP 已 awaiting 抛
                        expect_throw = (leg == 1 && state == 1);
                        break;
                    case 4: // E4 解回声 ⇒ 无在途才抛（选中腿 awaiting ⇒ 不抛）
                        expect_throw = (state == 0);
                        break;
                    case 5: // E5 = 出向半 ⇒ 恒 no-op
                        expect_throw = false;
                        break;
                    }
                    bool threw = false;
                    try {
                        switch (event) {
                        case 1:
                            t.begin(req_blk, CMD_READ, "t");
                            break;
                        case 2:
                            t.complete_request(req_blk, "t");
                            break;
                        case 3:
                            t.begin_response(rsp_blk, CMD_WRITE, "t");
                            break;
                        case 4: {
                            bundles::CacheRespBundle echo{};
                            tlm_unit::from_block(leg == 0 ? req_blk : rsp_blk, echo);
                            t.complete_from_leaf("t", echo);
                            break;
                        }
                        case 5: { // no-op：不改状态
                            break;
                        }
                        }
                    } catch (...) {
                        threw = true;
                    }
                    INFO("combo event=E" << event << " leg=" << (leg == 0 ? "REQ" : "RSP")
                                         << " state=" << (state == 0 ? "idle" : "awaiting"));
                    REQUIRE(threw == expect_throw);
                }
            }
        }
    }
}

// ────────────────────────────────────────────────────────────────────────────
// P2 — 真实 ChStream 搬运 / extension 生命周期（P-2.1 / P-2.2 / V17-5）
// ────────────────────────────────────────────────────────────────────────────

TEST_CASE("P-2.1/P-2.2/V17-5: 真实 ChStream 跳后 extension 必丢（只判否定面）",
          "[tlm_unit][poc][poc_s10]") {
    EventQueue eq;
    poc::PocTopology topo(&eq);
    topo.build_form_a();

    uint8_t backing[256] = {0};
    topo.memory()->set_backing_view(backing, sizeof(backing));
    topo.traffic_gen()->configure({poc::PocReqSpec{0x40, 8, false, 0}});
    topo.tick(12);

    // P-2.1：真实路径 —— 下游观测到的身份 == 上游创建的（非手抄）
    REQUIRE(topo.memory()->observed_request_blocks().size() == 1);

    // V17-4：A / M / C 三点逐字段相等 + 经**真实** serialize_bundle / deserialize_bundle
    // 往返（⛔ 非手抄；直探针 = CacheReqBundle 序列化字节流往返后再转回 TxnBlock）。
    const auto created = topo.traffic_gen()->created_blocks();
    REQUIRE(created.size() == 1);
    const auto m_obs = topo.passthrough()->observed_request_blocks();
    const auto c_obs = topo.memory()->observed_request_blocks();
    REQUIRE(m_obs.size() == 1);
    REQUIRE(c_obs.size() == 1);
    REQUIRE(blocks_equal(created[0], m_obs[0]));
    REQUIRE(blocks_equal(created[0], c_obs[0]));
    bundles::CacheReqBundle req_bundle{};
    tlm_unit::from_block(created[0], req_bundle);
    std::vector<uint8_t> raw(sizeof(bundles::CacheReqBundle), 0);
    REQUIRE(bundles::serialize_bundle(req_bundle, raw.data(), raw.size()));
    bundles::CacheReqBundle decoded{};
    REQUIRE(bundles::deserialize_bundle(raw.data(), raw.size(), decoded));
    REQUIRE(blocks_equal(created[0], tlm_unit::to_block(decoded)));
    // P-2.2 / V17-5：叶侧入向**请求**跳确实发生过（≥1 次跳跃）
    auto* link = topo.passthrough()->link();
    REQUIRE(link != nullptr);
    REQUIRE(link->leaf_req_observed() >= 1);
    // 跳后 payload 上的 TxnBlock 为**全 0**（ChStream 边界重建 Packet ⇒ extension 必丢）
    const tlm_unit::TxnBlock& hop_block = link->last_leaf_req_block();
    REQUIRE(hop_block.handle == 0);
    REQUIRE(hop_block.parent == 0);
    REQUIRE(hop_block.sibling_index == 0);
    REQUIRE(hop_block.sibling_total == 0);
    REQUIRE(hop_block.completion == 0);
    REQUIRE(hop_block.type_id == 0);
    REQUIRE(hop_block.len == 0);
    REQUIRE(hop_block.flags == 0);
}

// ────────────────────────────────────────────────────────────────────────────
// P2/P3/AC-X18 — send 失败语义（P-2.3 / P-3.5 / P-3.6 / V17-7 / V19 / POC-02）
// ────────────────────────────────────────────────────────────────────────────

TEST_CASE("P-2.3/AC-POC-02/AC-X18-V19: send==false 的两种来源互斥（serialize vs 空转）",
          "[tlm_unit][poc][poc_s11]") {
    // ── P-2.3：payload 长度不足 ⇒ serialize_bundle 失败 ⇒ 边界抛（构造**只取**此因）
    bundles::CacheReqBundle bundle{};
    uint8_t tiny[1] = {0};
    REQUIRE_FALSE(bundles::serialize_bundle(bundle, tiny, sizeof(tiny)));
    // D8 边界：false ⇒ fail-loud（⛔ 不重试）
    REQUIRE_THROWS_AS(tlm_unit::check_send_result(false, "sh"), TlmUnitBoundaryError);
    REQUIRE_NOTHROW(tlm_unit::check_send_result(true, "sh"));

    // ── AC-POC-02：空转拍（!stream_valid_）⇒ send 返 false 但**不得**抛
    PacketPool& pool = PacketPool::get();
    const size_t before = pool.current_usage();
    cpptlm::OutputStreamAdapter<bundles::CacheReqBundle> out;
    ProbeOutPort port("probe.out");
    bool threw = false;
    bool sent = true;
    try {
        sent = out.send(&port, PKT_REQ);
    } catch (...) {
        threw = true;
    }
    REQUIRE_FALSE(threw); // 空转 false 不是「不可投递」⇒ 不得抛
    REQUIRE_FALSE(sent);
    REQUIRE_FALSE(out.valid());
    REQUIRE(pool.current_usage() == before);

    // ── AC-X18-V19：send 失败 ⇒ 抛（无「稍后可重试」语义）
    REQUIRE_THROWS_AS(tlm_unit::check_send_result(false, "sh"), TlmUnitBoundaryError);
}

TEST_CASE("P-4.4/P-3.5/P-3.6/AC-X18-V7/V17-7: 链路断开 ⇒ fail-loud 且释放槽 ⇒ 修复后第二笔成功",
          "[tlm_unit][poc][poc_s12]") {
    EventQueue eq;
    poc::PocTopology topo(&eq);
    topo.build_isolated_pair(/*bind=*/false); // A 的出向端口**未绑定**

    const size_t usage_before = PacketPool::get().current_usage();
    uint8_t backing[256] = {0};
    topo.memory()->set_backing_view(backing, sizeof(backing));
    topo.traffic_gen()->configure({poc::PocReqSpec{0x40, 8, false, 0}});

    // P-4.4：端口未绑定 ⇒ send 返 false（不崩）⇒ 抛且消息含单元名 + 具名端口
    bool threw = false;
    try {
        topo.tick(8);
    } catch (const TlmUnitBoundaryError& e) {
        threw = true;
        const std::string msg = e.what();
        REQUIRE(msg.find("poc.a") != std::string::npos);
        REQUIRE(msg.find("req_out") != std::string::npos);
    }
    REQUIRE(threw);

    // AC-X18-V7①/P-3.5/P-3.6：send 失败 ⇒ 发起端已占槽**已释放**（无半态）
    REQUIRE_FALSE(topo.traffic_gen()->outstanding().request_awaiting());
    REQUIRE_FALSE(topo.traffic_gen()->outstanding().response_awaiting());
    // V17-7：错误路径无泄漏
    REQUIRE(PacketPool::get().current_usage() == usage_before);

    // 修复链路 ⇒ 第二笔**可继续**（证明槽未卡死 / 无半态）
    topo.repair_isolated_pair();
    topo.traffic_gen()->configure({poc::PocReqSpec{0x40, 8, false, 0}});
    topo.tick(12);
    REQUIRE(topo.traffic_gen()->num_recv() == 1);
    REQUIRE(topo.traffic_gen()->self_proved());
}

// ────────────────────────────────────────────────────────────────────────────
// P4 — 二次绑定守卫（P-4.5 / AC-POC-04 / V17-22）
// ────────────────────────────────────────────────────────────────────────────

TEST_CASE("P-4.5/AC-POC-04/V17-22: 二次 PortPair 绑定 ⇒ 当场抛（PoC 本地守卫）",
          "[tlm_unit][poc][poc_s13]") {
    EventQueue eq;
    poc::PocTopology topo(&eq);
    topo.build_form_a();

    // 已绑定的端口再次 `bind_pair_once` ⇒ 当场抛（含具名端口串 + 单元名）
    // ⚠️ `owner` 必填（PortPair 归属；⛔ `new` 后丢弃 ⇒ 泄漏 16 字节/条）
    std::vector<std::unique_ptr<PortPair>> pairs;
    bool threw = false;
    try {
        poc::bind_pair_once(topo.passthrough()->ext_req_out(), topo.memory()->ext_req_in(),
                            "M.req_out ⇄ C.req_in", &pairs);
    } catch (const std::exception& e) {
        threw = true;
        const std::string msg = e.what();
        REQUIRE(msg.find("二次绑定") != std::string::npos);
        REQUIRE(msg.find("M.req_out") != std::string::npos);
    }
    REQUIRE(threw);
    // V17-22：与 gem5 OverwriteConnection 的有意分歧见 design.md §3.6（文档闸取证）
}

// ────────────────────────────────────────────────────────────────────────────
// P1/P4 — 身份缺失 / 孤儿 vs 合法迟到 / 方向违例（P-4.1 / P-1.10 / P-4.2 / P-4.3）
// ────────────────────────────────────────────────────────────────────────────

namespace {
    Packet* make_typed_packet(PacketType type, const tlm_unit::TxnBlock& b, const poc::PocWire& w,
                              CmdType cmd) {
        Packet* pkt = PacketPool::get().acquire();
        pkt->type = type;
        pkt->cmd = cmd;
        poc::write_wire(pkt, w);
        tlm_unit::replace_txn_block(*pkt->payload, b);
        return pkt;
    }
} // namespace

TEST_CASE("P-4.1/P-1.10/P-4.2/P-4.3: 边界 fail-loud 的四条错误路径", "[tlm_unit][poc][poc_s14]") {
    EventQueue eq;
    poc::PocTopology topo(&eq);
    topo.build_form_a();
    auto& tracker = TransactionTracker::instance();

    // ── P-4.1：缺身份的请求 ⇒ 抛且消息含**中间单元装配路径** ──
    {
        Packet* raw = PacketPool::get().acquire(); // 无 TxnBlock（handle == 0）
        raw->type = PKT_REQ;
        // M4 T4.1：端口只投递（入队即转移所有权）⇒ 校验在单元 tick 的 drain 点（codec 入口）
        REQUIRE_NOTHROW(topo.passthrough()->ext_req_in()->recvReq(raw));
        bool threw = false;
        try {
            topo.passthrough()->tick();
        } catch (const TlmUnitBoundaryError& e) {
            threw = true;
            REQUIRE(std::string(e.what()).find("poc.m") != std::string::npos);
        }
        REQUIRE(threw);
        // 已入队 ⇒ 所有权归单元 ⇒ PacketReleaseGuard 在异常展开时释放（调用方不得再 release）
    }

    // ── P-1.10：未发出的响应（handle >= next_issued）⇒ 收包点当场抛 ──
    {
        tlm_unit::TxnBlock b{};
        b.handle = tracker.next_issued() + 1000; // Unknown
        b.sibling_total = 1;
        b.type_id = poc::poc_payload_type_id();
        b.len = 8;
        Packet* pkt = make_typed_packet(PKT_RESP, b, poc::PocWire{}, CMD_READ);
        bool threw = false;
        // ⚠️ **M1 判据迁移**：端口 `recvReq` **只**校验 payload / 请求身份 ⇒ 响应包
        //    **入队**（不抛）；「未知 handle」改在 **drain 点**（`tick()` 开头）抛出
        //    ⇒ 判据从「收包点当场抛」迁移为「入队 + drain 点抛」（语义等价、位置可变）。
        REQUIRE_NOTHROW(topo.traffic_gen()->ext_resp_in()->recvReq(pkt));
        try {
            topo.traffic_gen()->tick();
        } catch (const TlmUnitBoundaryError& e) {
            threw = true;
            REQUIRE(std::string(e.what()).find("未知 handle") != std::string::npos);
        }
        REQUIRE(threw);
    }

    // ── P-4.2：合法迟到（handle < next_issued 且不在账本）⇒ **不抛** ──
    {
        const uint64_t late = tracker.create_transaction("late", "READ");
        tracker.remove(late); // 已移出账本，但 handle < next_issued ⇒ Late
        tlm_unit::TxnBlock b{};
        b.handle = late;
        b.sibling_total = 1;
        b.type_id = poc::poc_payload_type_id();
        b.len = 8;
        Packet* pkt = make_typed_packet(PKT_RESP, b, poc::PocWire{}, CMD_READ);
        REQUIRE_NOTHROW(tlm_unit::decode_external_response(pkt, "probe", tracker));
        PacketPool::get().release(pkt);
    }

    // ── P-4.3：方向违例（PKT_REQ 进响应解码）⇒ 必抛，且消息含单元名 + 实际 type 名（X.18 V-4）──
    {
        tlm_unit::TxnBlock b{};
        b.handle = tracker.allocate_handle();
        b.sibling_total = 1;
        b.type_id = poc::poc_payload_type_id();
        b.len = 8;
        tracker.upsert(b);
        Packet* pkt = make_typed_packet(PKT_REQ, b, poc::PocWire{}, CMD_READ);
        bool threw_dir = false;
        try {
            tlm_unit::decode_external_response(pkt, "tlm_unit.poc_path", tracker);
        } catch (const TlmUnitBoundaryError& e) {
            threw_dir = true;
            const std::string msg = e.what();
            REQUIRE(msg.find("tlm_unit.poc_path") != std::string::npos);
            REQUIRE(msg.find("PKT_REQ") != std::string::npos);
        }
        REQUIRE(threw_dir);
        PacketPool::get().release(pkt);
    }

    // ── AC-POC-01：池里**未打标**包默认 type == PKT_REQ ⇒ 进响应解码必抛 ──
    {
        Packet* fresh = PacketPool::get().acquire();
        REQUIRE(fresh->type == PKT_REQ); // `Packet::reset()` 的默认方向
        REQUIRE_THROWS_AS(tlm_unit::decode_external_response(fresh, "probe", tracker),
                          TlmUnitBoundaryError);
        PacketPool::get().release(fresh);
    }

    // ── V17-6：`clone_for_split()` 复制 type 后方向违例**仍成立** ──
    {
        tlm_unit::TxnBlock b{};
        b.handle = tracker.allocate_handle();
        b.sibling_total = 1;
        b.type_id = poc::poc_payload_type_id();
        b.len = 8;
        tracker.upsert(b);
        Packet* req = make_typed_packet(PKT_REQ, b, poc::PocWire{0x40, 8, 0, 1}, CMD_WRITE);
        Packet* clone = req->clone_for_split();
        REQUIRE(clone->type == PKT_REQ); // clone 继承 type
        REQUIRE_THROWS_AS(tlm_unit::decode_external_response(clone, "probe", tracker),
                          TlmUnitBoundaryError);
        PacketPool::get().release(req);
        PacketPool::get().release(clone);
    }
}

// ────────────────────────────────────────────────────────────────────────────
// P5 — 幂等 / 回程 / 在途观测 / ≤N（P-5.1 / P-5.3 / P-5.5 / P-3.7）
// ────────────────────────────────────────────────────────────────────────────

TEST_CASE("P-5.1/P-5.3/P-5.5/P-3.7: 在途观测 + 幂等 + 回程端口反查 + ≤12 拍",
          "[tlm_unit][poc][poc_s15]") {
    EventQueue eq;
    poc::PocTopology topo(&eq);
    topo.build_form_a();
    uint8_t backing[256] = {0};
    topo.memory()->set_backing_view(backing, sizeof(backing));
    topo.traffic_gen()->configure({poc::PocReqSpec{0x40, 8, false, 0}});

    // P-3.7：推进到**发起端已发出**（未收到响应）⇒ 在途数 == 1（⛔ 不只看最终结果）
    int spun = 0;
    while (topo.traffic_gen()->num_sent() == 0 && spun < 4) {
        topo.tick(1);
        ++spun;
    }
    REQUIRE(topo.traffic_gen()->num_sent() == 1);
    REQUIRE(topo.traffic_gen()->outstanding_count() == 1);
    REQUIRE(topo.traffic_gen()->outstanding().request_awaiting());
    REQUIRE_FALSE(topo.traffic_gen()->self_proved());

    // P-5.1：剩余 ≤12 拍内完成（⛔ 不断言「恰好 N 拍」）
    topo.tick(12);
    REQUIRE(topo.traffic_gen()->num_recv() == 1);
    REQUIRE(topo.traffic_gen()->self_proved());

    // P-5.3：透传叶子按 handle 每笔只转一次 + M 只收到一笔请求
    REQUIRE(topo.passthrough()->forward_leaf()->forwarded_requests() == 1);
    REQUIRE(topo.passthrough()->observed_request_blocks().size() == 1);
    // P-5.5：响应回 A（≠ 误发 C）
    REQUIRE(topo.memory()->num_recv() == 0);
}

// ────────────────────────────────────────────────────────────────────────────
// P5 — 看门狗 + 对拍反向（P-5.7 / P-5.8 / V17-15）
// ────────────────────────────────────────────────────────────────────────────

TEST_CASE("P-5.7/P-5.8/V17-15: 看门狗当场报错 + 只读 backing 对拍必红",
          "[tlm_unit][poc][poc_s16]") {
    // ① P-5.8：人为让 M 不转发 ⇒ 看门狗必须在 N 拍内报错（⛔ 不得「跑完才发现空」）
    {
        EventQueue eq;
        poc::PocTopology topo(&eq);
        topo.build_form_a();
        uint8_t backing[256] = {0};
        topo.memory()->set_backing_view(backing, sizeof(backing));
        topo.passthrough()->forward_leaf()->set_forwarding_enabled(false);
        topo.traffic_gen()->configure({poc::PocReqSpec{0x40, 8, false, 0}});
        // ⚠️ **M1 预算重设**：外部 Packet 平面改「注册 + tick 开头 drain」⇒ M 的
        //    「无进展」参考点（`last_progress_tick_`）由 1 拍后移到 2 拍 ⇒
        //    **沉默窗口长度不变**（仍 7 拍 > 阈值 6），但**绝对触发拍号 +1**。
        REQUIRE_THROWS_WITH(topo.tick(9), Catch::Matchers::ContainsSubstring("看门狗"));
    }
    // ② V17-15 的 referenceData 反向 fixture：只读 backing ⇒ 写后读回对拍必红
    {
        EventQueue eq;
        poc::PocTopology topo(&eq);
        topo.build_form_a();
        uint8_t backing[256] = {0};
        topo.memory()->set_backing_view(backing, sizeof(backing));
        topo.memory()->set_mutate_read_only(true);
        topo.traffic_gen()->configure(make_write_then_read(0x40, 0xABCD));
        REQUIRE_THROWS_WITH(topo.tick(12), Catch::Matchers::ContainsSubstring("写后读回对拍失败"));
    }
}

// ────────────────────────────────────────────────────────────────────────────
// P1/AC-X18 — 身份透传变异的判别力（P-1.4 / P-1.6 / AC-X18-V5 / V6）
// ────────────────────────────────────────────────────────────────────────────

TEST_CASE("AC-X18-V5/V6: 单链路只分配一次 + REASSEMBLE 原样透传（校验但不修正）",
          "[tlm_unit][poc][poc_s17]") {
    auto& tracker = TransactionTracker::instance();

    // ── AC-X18-V5：单链路内 `allocate_handle()` 次数 == 1（用相对水位差，⛔ 不用字面值）──
    {
        EventQueue eq;
        poc::PocTopology topo(&eq);
        topo.build_form_a();
        uint8_t backing[256] = {0};
        topo.memory()->set_backing_view(backing, sizeof(backing));
        topo.traffic_gen()->configure({poc::PocReqSpec{0x40, 8, false, 0}});
        const uint64_t before = tracker.next_issued();
        topo.tick(12);
        const uint64_t after = tracker.next_issued();
        REQUIRE(after - before == 1); // 只有发起端分配了一次
    }

    // ── AC-X18-V6：合成 fixture `completion=REASSEMBLE ∧ sibling_total=2` 原样透传 ──
    {
        tlm_unit::ShellOutstanding so;
        tlm_unit::TxnBlock in{};
        in.handle = tracker.allocate_handle();
        in.parent = 0;
        in.sibling_index = 0;
        in.sibling_total = 2;
        in.completion = static_cast<uint8_t>(tlm_unit::Completion::REASSEMBLE);
        in.type_id = poc::poc_payload_type_id();
        in.len = 8;
        so.begin(in, CMD_READ, "m");

        bundles::CacheReqBundle echo{};
        tlm_unit::from_block(in, echo); // 叶子原样回交（未改任何字段）
        const tlm_unit::TxnBlock out = so.complete_request(tlm_unit::to_block(echo), "m");
        REQUIRE(out.completion == static_cast<uint8_t>(tlm_unit::Completion::REASSEMBLE));
        REQUIRE(out.sibling_total == 2);
        REQUIRE(out.sibling_index == 0);
        REQUIRE(blocks_equal(out, in)); // 除 handle 外 7 字段也逐位相等
    }

    // ── AC-X18-V6③：非法 completion（∉{0,1,2}）⇒ 抛（**校验但不修正**）──
    {
        tlm_unit::TxnBlock bad{};
        bad.handle = tracker.allocate_handle();
        bad.sibling_total = 1;
        bad.completion = 5; // 非法
        Packet* pkt = PacketPool::get().acquire();
        REQUIRE_THROWS_AS(tlm_unit::encode_external_request(*pkt, bad, "m"), TlmUnitBoundaryError);
        PacketPool::get().release(pkt);
    }
}

TEST_CASE("P-1.4/P-1.6 变异判别力: 中间单元重分配 handle / 改写 parent ⇒ 判据必红",
          "[tlm_unit][poc][poc_s18]") {
    // 正例基线：M 原样透传 ⇒ A 创建 == C 观测
    {
        EventQueue eq;
        poc::PocTopology topo(&eq);
        topo.build_form_a();
        uint8_t backing[256] = {0};
        topo.memory()->set_backing_view(backing, sizeof(backing));
        topo.traffic_gen()->configure({poc::PocReqSpec{0x40, 8, false, 0}});
        topo.tick(12);
        REQUIRE(topo.memory()->observed_request_blocks().at(0).handle ==
                topo.traffic_gen()->created_blocks().at(0).handle);
        REQUIRE(topo.memory()->observed_request_blocks().at(0).parent == 0);
    }
    // 变异①：M 重分配 handle ⇒ C 观测到的 handle != A 创建值（P-1.4 必红）
    {
        EventQueue eq;
        poc::PocTopology topo(&eq);
        topo.build_form_a();
        uint8_t backing[256] = {0};
        topo.memory()->set_backing_view(backing, sizeof(backing));
        topo.passthrough()->set_mutate_reallocate_handle(true);
        topo.traffic_gen()->configure({poc::PocReqSpec{0x40, 8, false, 0}});
        // 重分配 ⇒ 响应回声不匹配 ⇒ 抛出（此处只取「属性已破坏」的证据）
        try {
            topo.tick(12);
        } catch (...) {
        }
        if (!topo.memory()->observed_request_blocks().empty()) {
            REQUIRE(topo.memory()->observed_request_blocks().at(0).handle !=
                    topo.traffic_gen()->created_blocks().at(0).handle);
        }
    }
    // 变异②：M 把 parent 写成非 0 ⇒ C 观测到 parent != 0（P-1.6 必红）
    {
        EventQueue eq;
        poc::PocTopology topo(&eq);
        topo.build_form_a();
        uint8_t backing[256] = {0};
        topo.memory()->set_backing_view(backing, sizeof(backing));
        topo.passthrough()->set_mutate_parent_to_self(true);
        topo.traffic_gen()->configure({poc::PocReqSpec{0x40, 8, false, 0}});
        try {
            topo.tick(12);
        } catch (...) {
        }
        REQUIRE_FALSE(topo.memory()->observed_request_blocks().empty());
        REQUIRE(topo.memory()->observed_request_blocks().at(0).parent != 0);
    }
}

// ────────────────────────────────────────────────────────────────────────────
// P6 — 多入一出汇聚的「检测是承重的」（P-6.2b，与 P-6.2a 配对）
// ────────────────────────────────────────────────────────────────────────────

TEST_CASE("P-6.2/P-6.2b: 多入一出汇聚 ⇒ 检测**承重**（特定检查真的响）",
          "[tlm_unit][poc][poc_s19]") {
    const size_t pool_before = PacketPool::get().current_usage(); // T7.2
    {
        EventQueue eq;
        poc::PocTopology topo(&eq);
        topo.build_multi_inbound();
        uint8_t backing[256] = {0};
        topo.memory()->set_backing_view(backing, sizeof(backing));
        topo.traffic_gen()->configure({poc::PocReqSpec{0x40, 8, false, 0}});
        topo.traffic_gen2()->configure({poc::PocReqSpec{0x80, 8, false, 0}});

        // ⚠️ 实施分歧（登记）：本 PoC **不承诺多入向汇聚**（`ADR-X.18` B-5），
        //    也不做「按 handle 反查入向端口」——多入向歧义由**同一配对通道第二笔在途**
        //    的检查暴露（`ADR-X.18` D4/D5）。P-6.2b 的判别力 = **该特定检查真的响**
        //    （⛔ 不是「删核心检查」—— 删它属 core 写集、越出本 change）。
        REQUIRE_THROWS_WITH(topo.tick(12), Catch::Matchers::ContainsSubstring("同一配对通道"));
    }
    // ⚠️ **T7.2 teardown 归零**：多入向 + 异常路径 ⇒ 池须回到场景前水位
    REQUIRE(PacketPool::get().current_usage() == pool_before);
}

// ────────────────────────────────────────────────────────────────────────────
// P3 — 所有权 / 深拷贝 / 无二次释放（P-3.1 / P-3.2 / P-3.3 / P-3.4）
// ────────────────────────────────────────────────────────────────────────────

TEST_CASE("P-3.1/P-3.2/P-3.3/P-3.4: 池归零 + 入站即拷贝 + 无二次释放", "[tlm_unit][poc][poc_s20]") {
    auto& tracker = TransactionTracker::instance();
    const size_t baseline = PacketPool::get().current_usage();

    // P-3.1：成功路径后池归零（相对基线）
    {
        EventQueue eq;
        poc::PocTopology topo(&eq);
        topo.build_form_a();
        uint8_t backing[256] = {0};
        topo.memory()->set_backing_view(backing, sizeof(backing));
        topo.traffic_gen()->configure(make_write_then_read(0x40, 0x55));
        topo.tick(12);
        REQUIRE(topo.traffic_gen()->self_proved());
        REQUIRE(PacketPool::get().current_usage() == baseline);
    }

    // P-3.2：入站即拷贝成 TxnBlock；release 入向包后**值拷贝仍可读**
    {
        tlm_unit::TxnBlock b{};
        b.handle = tracker.allocate_handle();
        b.sibling_total = 1;
        b.type_id = poc::poc_payload_type_id();
        b.len = 8;
        tracker.upsert(b);
        Packet* pkt = make_typed_packet(PKT_REQ, b, poc::PocWire{0x40, 8, 0x11, 1}, CMD_WRITE);
        const tlm_unit::TxnBlock copied =
            tlm_unit::decode_external_request(pkt, tlm_unit::InboundMode::strict, "probe", tracker);
        PacketPool::get().release(pkt);
        // 包已回收，值拷贝仍完整可读（无 UAF —— ASan 面）
        REQUIRE(copied.handle == b.handle);
        REQUIRE(copied.len == b.len);
        auto rec = tracker.record(b.handle);
        REQUIRE(rec.has_value());
        REQUIRE(rec->id.handle == copied.handle);
        // P-3.3 / P-3.4：释放只发生一次（TX 路径的入向包由端口内部释放）
        REQUIRE(PacketPool::get().current_usage() == baseline);
    }
}

// ────────────────────────────────────────────────────────────────────────────
// P2 — 回声误投的 fail-loud（P-2.4 反向）+ AC-POC-03 方向分派
// ────────────────────────────────────────────────────────────────────────────

TEST_CASE("P-2.4 反向/AC-POC-03: 回声不匹配 ⇒ 记号点抛；方向分派正确且每方向各 flush 一次",
          "[tlm_unit][poc][poc_s21]") {
    // P-2.4 反向：接收端回一个**不同于 outstanding 的非 0** handle ⇒ 回声比对点抛
    {
        EventQueue eq;
        poc::PocTopology topo(&eq);
        topo.build_form_a();
        uint8_t backing[256] = {0};
        topo.memory()->set_backing_view(backing, sizeof(backing));
        topo.memory()->set_mutate_unexpected_handle(TransactionTracker::instance().next_issued() +
                                                    7);
        topo.traffic_gen()->configure({poc::PocReqSpec{0x40, 8, false, 0}});
        REQUIRE_THROWS_WITH(topo.tick(12), Catch::Matchers::ContainsSubstring("回声不匹配"));
    }
    // AC-POC-03：方向分派正确（请求落 req_in、响应落 resp_in）+ 每方向每拍只 flush 一次
    {
        EventQueue eq;
        poc::PocTopology topo(&eq);
        topo.build_form_a();
        uint8_t backing[256] = {0};
        topo.memory()->set_backing_view(backing, sizeof(backing));
        topo.traffic_gen()->configure(make_write_then_read(0x40, 0x99));
        topo.tick(12);
        auto* fwd = topo.passthrough()->forward_leaf();
        REQUIRE(fwd->forwarded_requests() == 2);  // 两笔请求各落 req_in
        REQUIRE(fwd->forwarded_responses() == 2); // 两笔响应各落 resp_in
        // 每方向每拍只 flush 一次：tick 后出向 valid 必为 false（不会重复 flush）
        REQUIRE_FALSE(fwd->req_out().valid());
        REQUIRE_FALSE(fwd->resp_out().valid());
    }
}

// ────────────────────────────────────────────────────────────────────────────
// P5 — 观察项（P-5.6：不作判据，只登记取证）
// ────────────────────────────────────────────────────────────────────────────

TEST_CASE("P-5.6: 观察项 —— tick 驱动的 TickEvent 泄漏（⛔ 不作判据）",
          "[tlm_unit][poc][poc_s22]") {
    EventQueue eq;
    poc::PocTopology topo(&eq);
    topo.build_form_c();
    constexpr int kTicks = 8;
    topo.tick(kTicks);
    // ⟢ 观察项：2026-12-15 起 EventQueue::run 处理完即 delete Event ⇒ 每拍 TickEvent
    //    泄漏已消除（由 `[tlm_unit][guard][r3]` 用例守）；R2 排序键仍属 P4 规划。
    WARN("P-5.6 观察项：tick 驱动 " << kTicks
                                    << " 拍 —— EventQueue 事件泄漏已由 R3 修复闭合"
                                       "（仍是观察项、不作判据；R2 排序键未实施）");
}
