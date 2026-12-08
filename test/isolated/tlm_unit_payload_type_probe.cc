// test/isolated/tlm_unit_payload_type_probe.cc
// M5 边界 payload_type 校验的**独立进程探针**（裸 main，不匹配 test_*.cc GLOB ⇒ 不进 cpptlm_tests）
//
// 为什么必须独立进程：
//   `test/test_tlm_unit_kernel.cc` 的 A-7 用例把 payload_type_registry **填满 256 且不清理**；
//   主测试二进制是单进程 ⇒ 跑过 A-7 之后**不存在未注册 id** ⇒ 本文件的负例（未注册 ⇒ 拒绝）
//   在主二进制里不可构造。本探针**只 link cpptlm_core**，进程启动时注册表为空。
//
// 判据来源：openspec/changes/cpptlm-tlm-unit-payload-type-validation/（AC-2/3/4/5/12/15）
//
// 作者: CppTLM Team
// 日期: 2026-12-08
#include "core/event_queue.hh"
#include "core/packet_pool.hh"
#include "core/payload_type_registry.hh"
#include "core/simple_port.hh"
#include "core/tlm_unit_error.hh"
#include "core/tlm_unit_packet_port.hh"
#include "ext/txn_block_ext.hh"

#include <cstdint>
#include <cstdio>
#include <string>

using namespace cpptlm;

namespace {

    int g_fail = 0;

    void check(bool ok, const std::string& what) {
        if (!ok) {
            std::printf("FAIL: %s\n", what.c_str());
            ++g_fail;
        }
    }

    bool has(const std::string& haystack, const char* needle) {
        return haystack.find(needle) != std::string::npos;
    }

    /// 断言 f() 抛 TlmUnitBoundaryError，消息含 needle、且（可选）不含 forbidden
    template <class F>
    void expect_throw(F&& f, const char* needle, const char* forbidden, const std::string& what) {
        try {
            f();
            check(false, what + " —— 期望抛 TlmUnitBoundaryError，实际未抛");
            return;
        } catch (const TlmUnitBoundaryError& e) {
            const std::string msg = e.what();
            check(has(msg, needle), what + " —— 消息应含「" + needle + "」，实际=" + msg);
            if (forbidden != nullptr) {
                check(!has(msg, forbidden),
                      what + " —— ⛔ 消息不应含「" + forbidden + "」，实际=" + msg);
            }
        } catch (...) {
            check(false, what + " —— 抛了非 TlmUnitBoundaryError");
        }
    }

    /// 造包：with_txn_block=false ⇒ 无 TxnBlockExt（get_txn_block 返回全 0 块）
    Packet* make_packet(PacketType type, std::uint64_t handle, std::uint8_t type_id,
                        bool with_txn_block = true) {
        Packet* pkt = PacketPool::get().acquire();
        pkt->type = type;
        if (with_txn_block) {
            tlm_unit::TxnBlock tb{};
            tb.handle = handle;
            tb.type_id = type_id;
            tb.sibling_total = 1;
            tlm_unit::replace_txn_block(*pkt->payload, tb);
        }
        return pkt;
    }

    Packet* make_outbound(std::uint8_t type_id, PacketType type = PKT_REQ,
                          std::uint64_t handle = 1) {
        return make_packet(type, handle, type_id);
    }

    /// 出向：单端口（未绑定 ⇒ 校验通过后抛「send 失败」，校验失败先抛边界错误）
    /// ⚠️ send 恒消费原包（校验失败也释放）⇒ 调用方不得再 release
    void send_single(Packet* pkt) {
        TlmUnitPacketPortInitiator out("probe_out", nullptr, nullptr, "probe",
                                       PacketDirection::Request);
        out.send(pkt);
    }

} // namespace

int main() {
    auto& reg = payload_type_registry::instance();

    // ── ⓪ AC-15（必须在任何 register_type 之前）：空注册表 ⇒ 同样拒绝 ──
    check(reg.size() == 0, "AC-15: 探针进程启动时注册表应为空（只 link cpptlm_core）");
    expect_throw([&] { send_single(make_outbound(0)); }, "payload_type", "缺失 TxnBlock",
                 "AC-15: registry 为空 ⇒ 边界拒绝（⛔ 不因「没人注册过」而放行）");

    // ── 注册本进程的测试类型（此后 size()==1） ──
    const std::uint8_t registered = reg.register_type("tlm_unit.probe.payload");
    check(reg.contains_id(registered), "registry: register_type 后 contains_id 应为 true");
    check(!reg.contains_id(static_cast<std::uint8_t>(reg.size())),
          "registry: 稠密空位（size()）应未注册");

    // ── ① AC-2（出向 · 未注册 ⇒ 抛且消息含 payload_type 与该 id） ──
    const std::uint8_t hole = static_cast<std::uint8_t>(reg.size());
    check(hole < payload_type_registry::kCapacity, "AC-2: 探针仍有未注册的稠密空位");
    expect_throw([&] { send_single(make_outbound(hole)); }, "payload_type", "缺失 payload",
                 "AC-2: 出向未注册 ⇒ 抛 payload_type");
    expect_throw([&] { send_single(make_outbound(hole)); }, std::to_string(hole).c_str(), nullptr,
                 "AC-2: 消息含未注册 type_id 数值");

    // ── ② AC-3 四调用点覆盖矩阵（每点单独断言；删该点判定 ⇒ 本断言必红） ──
    // initiator.send
    expect_throw([&] { send_single(make_outbound(hole)); }, "payload_type", nullptr,
                 "AC-3a: initiator.send");
    // initiator.recvResp（入向失败 ⇒ 未入队 ⇒ 所有权仍属调用方 ⇒ 自带 release）
    {
        TlmUnitPacketPortInitiator in("probe_resp_in", nullptr, nullptr, "probe",
                                      PacketDirection::Request);
        Packet* pkt = make_outbound(hole, PKT_RESP);
        expect_throw([&] { in.recvResp(pkt); }, "payload_type", nullptr,
                     "AC-3b: initiator.recvResp");
        check(!in.hasResponse(), "AC-3b: 校验失败不得入队");
        PacketPool::get().release(pkt);
    }
    // target.recvReq
    {
        TlmUnitPacketPortTarget in("probe_req_in", nullptr, nullptr, "probe");
        Packet* pkt = make_outbound(hole, PKT_REQ);
        expect_throw([&] { in.recvReq(pkt); }, "payload_type", nullptr, "AC-3c: target.recvReq");
        check(!in.hasRequest(), "AC-3c: 校验失败不得入队");
        PacketPool::get().release(pkt);
    }
    // target.send
    {
        TlmUnitPacketPortTarget out("probe_resp_out", nullptr, nullptr, "probe");
        Packet* pkt = make_outbound(hole, PKT_RESP);
        expect_throw([&] { out.send(pkt); }, "payload_type", nullptr, "AC-3d: target.send");
    }

    // ── ③ AC-4：非事务类型包（有 payload 对象、无 TxnBlockExt）⇒ 序 2 先于序 3/4/5 ──
    expect_throw(
        [&] { send_single(make_packet(PKT_CREDIT_RETURN, 0, 0, /*with_txn_block=*/false)); },
        "非事务类型包", "payload_type",
        "AC-4: 出向 credit ⇒ 非事务类型包（不被 payload_type 截胡）");
    expect_throw([&] { send_single(make_packet(PKT_CREDIT_RETURN, 0, 0, false)); }, "非事务类型包",
                 "缺失 payload", "AC-4: 出向 credit ⇒ 不被「缺失 payload」截胡");
    {
        TlmUnitPacketPortTarget in("probe_credit_in", nullptr, nullptr, "probe");
        Packet* pkt = make_packet(PKT_CREDIT_RETURN, 0, 0, false);
        expect_throw([&] { in.recvReq(pkt); }, "非事务类型包", nullptr,
                     "AC-4: 入向 credit 同样拒绝（固定顺序对 send / recv 同效）");
        check(!in.hasRequest(), "AC-4: 入向拒绝不得入队");
        PacketPool::get().release(pkt);
    }

    // ── ④ AC-5：事务包缺 TxnBlock 身份 ⇒ 序 4 先于序 5 ──
    // ④a 完全无 TxnBlockExt（get_txn_block 返回全 0 块；type_id==0 已注册 ⇒ 只验 handle 分支）
    expect_throw([&] { send_single(make_packet(PKT_REQ, 0, 0, /*with_txn_block=*/false)); },
                 "缺失 TxnBlock", "payload_type", "AC-5a: 缺 TxnBlockExt ⇒ 缺失 TxnBlock");
    // ④b handle==0 且 type_id **未注册** ⇒ 序 4 必须先于序 5
    //     （变异「payload_type 判定前移到 handle 之前」⇒ 消息会变成 payload_type ⇒ 本断言必红）
    {
        Packet* pkt = PacketPool::get().acquire();
        pkt->type = PKT_REQ;
        tlm_unit::TxnBlock tb{};
        tb.handle = 0;     // ⛔ 未携带身份
        tb.type_id = hole; // ⛔ 未注册
        tlm_unit::replace_txn_block(*pkt->payload, tb);
        expect_throw([&] { send_single(pkt); }, "缺失 TxnBlock", "payload_type",
                     "AC-5b: handle==0 且 type_id 未注册 ⇒ 必须报缺失 TxnBlock");
    }

    // ── ⑤ AC-12：出向拒绝路径不泄漏（send 消费原包 ⇒ 池回到基线） ──
    {
        const std::size_t before = PacketPool::get().current_usage();
        expect_throw([&] { send_single(make_outbound(hole)); }, "payload_type", nullptr,
                     "AC-12: 未注册被拒");
        check(PacketPool::get().current_usage() == before,
              "AC-12: 出向拒绝后池计数回到基线（send 消费原包）");
    }

    // ── ⑥ 正例（守卫「contains_id 恒 false」类实现错误）：已注册类型 + 两端绑定 ⇒ 不抛 ──
    {
        EventQueue eq;
        TlmUnitPacketPortInitiator out("probe_pair_out", &eq, nullptr, "probe",
                                       PacketDirection::Request);
        TlmUnitPacketPortTarget in("probe_pair_in", &eq, nullptr, "probe");
        PortPair pair(&out, &in);
        const std::size_t before = PacketPool::get().current_usage();
        Packet* pkt = make_outbound(registered);
        bool ok = false;
        try {
            ok = out.send(pkt);
        } catch (const TlmUnitBoundaryError& e) {
            check(false, std::string("正例：已注册类型应通过边界校验，实际抛=") + e.what());
        }
        check(ok, "正例：已注册 type_id 的 send 应成功");
        Packet* got = in.drainRequest();
        check(got != nullptr, "正例：对端应收到请求");
        if (got != nullptr) {
            check(tlm_unit::get_txn_block(*got->payload).type_id == registered,
                  "正例：type_id 跨边界保持");
            PacketPool::get().release(got);
        }
        check(PacketPool::get().current_usage() == before, "正例：往返后池计数回到基线");
    }

    if (g_fail != 0) {
        std::printf("probe FAILED: %d assertion(s)\n", g_fail);
        return 1;
    }
    std::printf("probe OK\n");
    return 0;
}
