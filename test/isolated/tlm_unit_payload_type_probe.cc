// test/isolated/tlm_unit_payload_type_probe.cc
// M4/M5 边界校验单一入口（codec `decode_external_*`）的**独立进程探针**
// （裸 main，不匹配 test_*.cc GLOB ⇒ 不进 cpptlm_tests）
//
// 为什么必须独立进程：
//   `test/test_tlm_unit_kernel.cc` 的 A-7 用例把 payload_type_registry **填满 256 且不清理**；
//   主测试二进制是单进程 ⇒ 跑过 A-7 之后**不存在未注册 id** ⇒ 本文件的负例（未注册 ⇒ 拒绝）
//   在主二进制里不可构造。本探针**只 link cpptlm_core**，进程启动时注册表为空。
//
// 判据来源：openspec/changes/cpptlm-tlm-unit-m4-boundary-single-entry/proposal.md `## Acceptance`
//           （AC-2 codec 单一入口 + 固定序 / AC-3 端口只投递+所有权）+
//           openspec/changes/archive/2026-12-08-cpptlm-tlm-unit-payload-type-validation/
//           （AC-2/3/4/5/12/15 语义，校验落点已由 M4 迁至 codec）
//
// 作者: CppTLM Team
// 日期: 2026-12-08（M4 迁移 2026-12-16）
#include "core/event_queue.hh"
#include "core/packet_pool.hh"
#include "core/payload_type_registry.hh"
#include "core/simple_port.hh"
#include "core/tlm_unit.hh"
#include "core/tlm_unit_codec.hh"
#include "core/tlm_unit_error.hh"
#include "core/tlm_unit_packet_port.hh"
#include "core/tlm_unit_packet_shell.hh"
#include "ext/txn_block_ext.hh"
#include "framework/transaction_tracker.hh"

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

    class SelfTxnProbeUnit : public TlmUnit {
    public:
        explicit SelfTxnProbeUnit(const std::string& n, EventQueue* eq) : TlmUnit(n, eq) {
        }
        std::string get_module_type() const override {
            return "SelfTxnProbeUnit";
        }
    };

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
                        bool with_txn_block = true, std::uint16_t len = 0,
                        std::uint8_t sibling_total = 1) {
        Packet* pkt = PacketPool::get().acquire();
        pkt->type = type;
        if (with_txn_block) {
            tlm_unit::TxnBlock tb{};
            tb.handle = handle;
            tb.type_id = type_id;
            tb.sibling_total = sibling_total;
            tb.len = len;
            tlm_unit::replace_txn_block(*pkt->payload, tb);
        }
        return pkt;
    }

    tlm_unit::TxnBlock decode_req(Packet* pkt,
                                  tlm_unit::InboundMode mode = tlm_unit::InboundMode::strict) {
        return tlm_unit::decode_external_request(pkt, mode, "probe",
                                                 TransactionTracker::instance());
    }

    tlm_unit::TxnBlock decode_resp(Packet* pkt) {
        return tlm_unit::decode_external_response(pkt, "probe", TransactionTracker::instance());
    }

} // namespace

int main() {
    auto& reg = payload_type_registry::instance();
    auto& tracker = TransactionTracker::instance();

    // ── ⓪ AC-15（必须在任何 register_type 之前）：空注册表 ⇒ 同样拒绝 ──
    check(reg.size() == 0, "AC-15: 探针进程启动时注册表应为空（只 link cpptlm_core）");
    {
        Packet* pkt = make_packet(PKT_REQ, /*handle=*/1, /*type_id=*/0);
        expect_throw([&] { decode_req(pkt); }, "payload_type", "缺失 TxnBlock",
                     "AC-15: registry 为空 ⇒ codec 边界拒绝（⛔ 不因「没人注册过」而放行）");
        PacketPool::get().release(pkt);
    }

    // ── 注册本进程的测试类型（此后 size()==1） ──
    const std::uint8_t registered = reg.register_type("tlm_unit.probe.payload");
    check(reg.contains_id(registered), "registry: register_type 后 contains_id 应为 true");
    const std::uint8_t hole = static_cast<std::uint8_t>(reg.size());
    check(hole < payload_type_registry::kCapacity && !reg.contains_id(hole),
          "probe 仍需存在未注册的稠密空位");

    // ── ① AC-2（codec 单一入口 · 未注册 ⇒ 抛且消息含 payload_type 与该 id） ──
    {
        Packet* pkt = make_packet(PKT_REQ, /*handle=*/1, hole);
        expect_throw([&] { decode_req(pkt); }, "payload_type", "缺失 payload",
                     "AC-2: 请求未注册 payload_type ⇒ 抛 payload_type");
        expect_throw([&] { decode_req(pkt); }, std::to_string(hole).c_str(), nullptr,
                     "AC-2: 消息含未注册 type_id 数值");
        PacketPool::get().release(pkt);
    }
    {
        Packet* pkt = make_packet(PKT_RESP, /*handle=*/2, hole);
        expect_throw([&] { decode_resp(pkt); }, "payload_type", "缺失 payload",
                     "AC-2: 响应未注册 payload_type ⇒ 抛 payload_type");
        PacketPool::get().release(pkt);
    }

    // ── ② AC-2 固定序：事务类型先于 payload（credit 无 payload 不被「缺失 payload」截胡） ──
    {
        Packet* credit = PacketPool::get().acquire();
        credit->type = PKT_CREDIT_RETURN;
        auto* saved = credit->payload;
        credit->payload = nullptr;
        expect_throw([&] { decode_req(credit); }, "非事务类型包", "缺失 payload",
                     "AC-2: 请求 credit ⇒ 非事务类型包（不被缺失 payload 截胡）");
        expect_throw([&] { decode_resp(credit); }, "非事务类型包", "缺失 payload",
                     "AC-2: 响应 credit ⇒ 非事务类型包（不被缺失 payload 截胡）");
        credit->payload = saved;
        PacketPool::get().release(credit);
    }

    // ── ③ AC-2 固定序：TxnBlock 身份（handle==0）先于 payload_type ──
    {
        Packet* pkt = make_packet(PKT_REQ, /*handle=*/0, hole); // handle 缺 + type 未注册
        expect_throw([&] { decode_req(pkt); }, "缺失 TxnBlock", "payload_type",
                     "AC-2: handle==0 且 type_id 未注册 ⇒ 必须先报缺失 TxnBlock");
        PacketPool::get().release(pkt);
    }
    {
        Packet* pkt = make_packet(PKT_RESP, /*handle=*/0, hole);
        expect_throw([&] { decode_resp(pkt); }, "缺失 TxnBlock", "payload_type",
                     "AC-2: 响应 handle==0 且 type_id 未注册 ⇒ 必须先报缺失 TxnBlock");
        PacketPool::get().release(pkt);
    }

    // ── ④ AC-2 方向先于身份（方向错的包不得推进水位） ──
    {
        Packet* pkt = make_packet(PKT_RESP, /*handle=*/0, registered);
        expect_throw([&] { decode_req(pkt); }, "方向违例", nullptr,
                     "AC-2: PKT_RESP 进请求解码 ⇒ 方向违例");
        PacketPool::get().release(pkt);
    }

    // ── ⑤ AC-2 正例（守卫「contains_id 恒 false」类错误）：已注册 + handle != 0 ──
    {
        Packet* pkt = make_packet(PKT_REQ, /*handle=*/7, registered, true, 8);
        tlm_unit::TxnBlock b{};
        bool ok = false;
        try {
            b = decode_req(pkt);
            ok = true;
        } catch (const TlmUnitBoundaryError& e) {
            check(false,
                  std::string("正例：已注册 type_id 应通过 codec 边界校验，实际抛=") + e.what());
        }
        check(ok, "正例：decode_external_request 应通过");
        check(b.handle == 7 && b.type_id == registered && b.len == 8,
              "正例：TxnBlock 字段经解码保持");
        tracker.remove(7);
        PacketPool::get().release(pkt);
    }
    {
        Packet* pkt = make_packet(PKT_RESP, /*handle=*/8, registered);
        tlm_unit::TxnBlock tb{};
        tb.handle = 8;
        tb.sibling_total = 1;
        tb.type_id = registered;
        tracker.upsert(tb);
        bool ok = false;
        try {
            decode_resp(pkt);
            ok = true;
        } catch (const TlmUnitBoundaryError& e) {
            check(false, std::string("正例：响应已注册 type_id 应通过，实际抛=") + e.what());
        }
        check(ok, "正例：decode_external_response 应通过");
        tracker.remove(8);
        PacketPool::get().release(pkt);
    }

    // ── ⑥ AC-2/AC-3：ingress 自动分配 handle 且保留 type_id/len ──
    {
        Packet* pkt = make_packet(PKT_REQ, /*handle=*/0, registered, true, 16);
        const tlm_unit::TxnBlock b = decode_req(pkt, tlm_unit::InboundMode::ingress);
        check(b.handle != 0, "ingress: 自动分配 handle");
        check(b.type_id == registered, "ingress: 保留 type_id");
        check(b.len == 16, "ingress: 保留 len");
        check(tracker.contains(b.handle), "ingress: 登记账本");
        check(tlm_unit::get_txn_block(*pkt->payload).handle == b.handle,
              "ingress: handle 写回 extension");
        tracker.remove(b.handle);
        PacketPool::get().release(pkt);
    }

    // ── ⑦ AC-3：端口只投递 + 所有权（不做任何校验） ──
    {
        EventQueue eq;
        TlmUnitPacketPortInitiator out("probe_pair_out", &eq, nullptr, "probe",
                                       PacketDirection::Request);
        TlmUnitPacketPortTarget in("probe_pair_in", &eq, nullptr, "probe");
        PortPair pair(&out, &in);
        const std::size_t before = PacketPool::get().current_usage();

        expect_throw([&] { out.send(nullptr); }, "send(nullptr)", nullptr,
                     "AC-3: send(nullptr) 仍抛");

        // 缺 TxnBlock 的包也能经端口投递（校验在接收方 codec 入口）
        Packet* pkt = make_packet(PKT_REQ, 0, 0, /*with_txn_block=*/false);
        bool sent = false;
        try {
            sent = out.send(pkt);
        } catch (const TlmUnitBoundaryError& e) {
            check(false, std::string("AC-3: 端口不应做边界校验，实际抛=") + e.what());
        }
        check(sent, "AC-3: 端口 send 应投递（不做校验）");
        Packet* got = in.drainRequest();
        check(got != nullptr, "AC-3: 对端 drain 收到包");
        if (got != nullptr) {
            expect_throw([&] { decode_req(got); }, "缺失 TxnBlock", "payload_type",
                         "AC-3: 投递后由 codec 解码入口拒绝缺 TxnBlock");
            PacketPool::get().release(got);
        }
        check(PacketPool::get().current_usage() == before, "AC-3: 往返后池计数回到基线");

        check(!in.recvReq(nullptr), "AC-3: recvReq(nullptr) 返回 false");
        check(!out.recvResp(nullptr), "AC-3: recvResp(nullptr) 返回 false");
    }
    {
        // 未绑定端口 ⇒ 投递失败 fail-loud（check_send_result 生产调用点）且无泄漏
        EventQueue eq;
        TlmUnitPacketPortInitiator lonely("probe_lonely", &eq, nullptr, "probe",
                                          PacketDirection::Request);
        const std::size_t before = PacketPool::get().current_usage();
        Packet* pkt = make_packet(PKT_REQ, 1, registered);
        expect_throw([&] { lonely.send(pkt); }, "send 失败", "缺失 TxnBlock",
                     "AC-3: 未绑定端口 send 失败 fail-loud");
        check(PacketPool::get().current_usage() == before,
              "AC-3: 失败路径池计数回到基线（send 消费原包 + 释放副本）");
    }

    // ── ⑧ P5 AC-2：经生产壳发未注册 payload_type 请求 ⇒ 既有 decode 专属消息 ──
    //    （隔离进程避开主二进制 A-7 填满 0..255 的顺序依赖）
    {
        EventQueue eq;
        TlmUnitPacketShell shell("shell", &eq);

        std::uint8_t unreg = 0;
        bool found = false;
        for (int i = 255; i >= 0; --i) {
            const auto cand = static_cast<std::uint8_t>(i);
            if (!reg.contains_id(cand)) {
                unreg = cand;
                found = true;
                break;
            }
        }
        check(found, "P5 AC-2: 需存在未注册 type_id 空位");

        const std::size_t before_usage = PacketPool::get().current_usage();
        Packet* pkt = make_packet(PKT_REQ, /*handle=*/1, unreg, true, 8);
        pkt->cmd = CMD_WRITE;
        check(shell.submitExternalRequest(pkt), "P5 AC-2: 壳提交未注册 payload_type 请求");
        bool threw = false;
        try {
            shell.tick();
            check(false, "P5 AC-2: 壳路径未注册 payload_type 应抛 TlmUnitBoundaryError");
        } catch (const TlmUnitBoundaryError& e) {
            threw = true;
            const std::string msg = e.what();
            check(has(msg, "payload_type"),
                  "P5 AC-2: 壳路径报既有 payload_type 专属消息，实际=" + msg);
            check(!has(msg, "cmd") && !has(msg, "len") && !has(msg, "capacity"),
                  "P5 AC-2: 不得被壳侧 cmd/len/capacity 抢报，实际=" + msg);
        } catch (...) {
            check(false, "P5 AC-2: 抛了非 TlmUnitBoundaryError");
        }
        check(threw, "P5 AC-2: 未注册 payload_type 应被拒");
        check(!tracker.contains(1), "P5 AC-2: 拒绝后账本无幽灵项");
        check(PacketPool::get().current_usage() == before_usage, "P5 AC-2: 拒绝后池计数回基线");
    }

    // ── ⑨ I5（C3）：beginSelfTxn 未注册 type_id ⇒ fail-loud 且零副作用 ──
    {
        std::uint8_t unreg = 0;
        bool found = false;
        for (int i = 255; i >= 0; --i) {
            const auto cand = static_cast<std::uint8_t>(i);
            if (!reg.contains_id(cand)) {
                unreg = cand;
                found = true;
                break;
            }
        }
        check(found, "I5: 需存在未注册 type_id 空位");
        EventQueue eq;
        SelfTxnProbeUnit u("probe_self", &eq);
        const std::uint64_t wm_before = tracker.next_issued();
        const std::size_t ledger_before = tracker.ledger_size();
        expect_throw([&] { u.beginSelfTxn(unreg, 8); }, "payload_type", nullptr,
                     "I5: beginSelfTxn 未注册 type_id ⇒ fail-loud");
        check(tracker.next_issued() == wm_before, "I5: 失败不推进 next_issued");
        check(tracker.ledger_size() == ledger_before, "I5: 失败不污染账本");
        check(u.localTxnCount() == 0, "I5: 失败不建本地表条目");
    }

    if (g_fail != 0) {
        std::printf("FAILED: %d check(s)\n", g_fail);
        return 1;
    }
    std::printf("All payload_type/codec probe checks passed\n");
    return 0;
}
