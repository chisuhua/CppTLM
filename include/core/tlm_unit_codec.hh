// include/core/tlm_unit_codec.hh
// TlmUnit 边界 codec —— 两条跳、四种 fail-loud（ADR-X.20 D2/D3，A-2~A-5/A-19/A-20/A-26/A-30）
//                       + 转发与方向契约（ADR-X.18 D1~D8 / B-6）
//
// 设计意图:
//   - 外部跳（Packet）: `TxnBlockExt` extension（该跳不重建 Packet）
//   - 壳内跳（ChStream）: `Cache*Bundle` 的 8 个身份字段（边界重建 Packet ⇒ extension 必丢）
//   - **入站即拷贝成 TxnBlock/记录** ⇒ 禁止跨 PacketPool::release 保存 Packet*/extension
//   - 三态水位（D3）：在账本 / 合法迟到 / 未知（孤儿）
//   - 壳内**按配对通道**分槽（ADR-X.18 D4）：REQ / RSP 各带 idle | awaiting(H)
//   - 壳**强制覆写**响应身份字段（叶子漏写无害；叶子写错 ⇒ fail-loud）
//   - 腿选择 = **回声驱动**（⛔ 禁「最近 arm / 到达顺序」猜测）
//
// ⚠️ A-4 与 A-19 的分工（消歧，见 design.md §3）:
//    A-4 的哨兵判据作用于**请求方向**（壳 → 叶子，encode_shell_request 拒绝 handle==0）；
//    A-19 的覆写机制作用于**响应方向**（叶子漏写身份 ⇒ 壳覆写后通过）。
//
// ⚠️ ADR-X.18 D2 与 D3b **必须同批落地**：只上 D2（方向校验）而无 D3b（出向响应打标）
//    ⇒ `clone_for_split()` 使响应继承请求的 `PKT_REQ` ⇒ **合法响应全被误拒**。
//
// 作者: CppTLM Team
// 日期: 2026-12-02
// 更新: 2026-12-04（ADR-X.18 D1~D8 实施：方向校验 / 出向请求路径 / 出向响应打标 /
//                    按配对通道分槽 + 状态机 + 回声驱动选腿 / send false 语义收窄 /
//                    出向响应保留 `Packet::cmd`）
#ifndef CORE_TLM_UNIT_CODEC_HH
#define CORE_TLM_UNIT_CODEC_HH

#include "bundles/cache_bundles_tlm.hh"
#include "core/packet.hh"
#include "core/payload_type_registry.hh"
#include "core/tlm_unit_error.hh"
#include "core/txn_block.hh"
#include "ext/txn_block_ext.hh"
#include "framework/transaction_tracker.hh"
#include <cstdint>
#include <string>

namespace tlm_unit {

/// 入站模式（D2）：strict = TlmUnit↔TlmUnit；ingress = 系统入口 / 未改造 legacy 叶子
enum class InboundMode { strict, ingress };

/// `ingress` 白名单条目数（design.md §8：**只减不增**；Phase 1 = 0 个生产入口）
inline constexpr int kIngressWhitelistEntries = 0;

/// 响应 handle 的三态（D3 单调水位 `next_issued_`）
enum class HandleState { InLedger, Late, Unknown };

inline HandleState classify_handle(const TransactionTracker& tracker, uint64_t handle) {
    if (tracker.contains(handle)) return HandleState::InLedger;
    if (handle < tracker.next_issued()) return HandleState::Late;
    return HandleState::Unknown;
}

/// M4 T4.1：边界校验唯一入口（codec）—— `payload_type` 必须已注册
inline void require_registered_payload_type(const TxnBlock& block, const std::string& unit_name) {
    if (!payload_type_registry::instance().contains_id(block.type_id)) {
        throw TlmUnitBoundaryError(
            unit_name, "payload_type 未注册（type_id=" +
                           std::to_string(static_cast<unsigned>(block.type_id)) + "）");
    }
}

/// 发送结果检查（A-26：`OutputStreamAdapter::send()` 返回 false ⇒ fail-loud）
///
/// ⚠️ **D8 语义收窄**：在 `TlmUnit` 边界上 `send == false` **只有「不可投递」一种含义**
///    ⇒ 不重试、不静默丢弃。⛔ 不得引入「false 表示稍后可重试」的路径。
inline void check_send_result(bool ok, const std::string& unit_name) {
    if (!ok) {
        throw TlmUnitBoundaryError(unit_name, "send 失败（事务不得在链路上静默消失）");
    }
}

/// 单 outstanding 违例文案（单源；按配对通道参数化，文本与既有逐字一致）
inline std::string single_outstanding_message(bool request_channel) {
    return request_channel
               ? "单 outstanding 违例：同一配对通道（REQ）上多笔在途（ADR-X.18 D5）"
               : "单 outstanding 违例：同一配对通道（RSP）上多笔在途（ADR-X.18 D5）";
}

// ────────────────────────────────────────────────────────────────────────────
// ADR-X.18 D2：方向承载与四值分派
// ────────────────────────────────────────────────────────────────────────────

// `type_name` / `is_transaction_type` 定义已下沉到 `core/packet.hh`（全局命名空间）
// —— 端口头与 codec 共用同一份定义（本节原有两个 inline 定义已迁移，语义不变）

/**
 * @brief 入向方向校验（ADR-X.18 D2）
 *
 * 校验顺序固定为 **payload 存在性 → 方向类别（四值分派）→ 身份**：
 *  - `PKT_CREDIT_RETURN` / `PKT_STREAM_DATA` ⇒ 「**非事务类型包**」；
 *    ⛔ 不得落进「请求缺失 payload」那条**误导性**消息（credit 包**本就有意不带 payload**）
 *  - `PKT_REQ` / `PKT_RESP` ⇒ 方向类别合法，再判方向是否匹配本解码入口
 */
inline void require_direction(const Packet* pkt, bool want_request,
                              const std::string& unit_name, const char* what) {
    if (!is_transaction_type(pkt->type)) {
        throw TlmUnitBoundaryError(
            unit_name,
            std::string(what) + "：非事务类型包（type=" + type_name(pkt->type) + "）");
    }
    const bool matched = want_request ? pkt->isRequest() : pkt->isResponse();
    if (!matched) {
        throw TlmUnitBoundaryError(
            unit_name,
            std::string(what) + "：方向违例（期望 " + (want_request ? "PKT_REQ" : "PKT_RESP") +
                "，实际 type=" + type_name(pkt->type) + "）");
    }
}

/**
 * @brief 外部入站请求解码（strict / ingress）
 *
 * - 方向：`PKT_REQ`（违例 ⇒ fail-loud，含实际 type 名）
 * - `handle == 0`（未携带）: strict ⇒ fail-loud；ingress ⇒ 自动分配 + 登记
 * - 其余字段按 A-21 校验；通过后 `upsert()` 登记（推进水位）
 */
inline TxnBlock decode_external_request(Packet* pkt, InboundMode mode,
                                        const std::string& unit_name,
                                        TransactionTracker& tracker) {
    if (!pkt) {
        throw TlmUnitBoundaryError(unit_name, "请求缺失 payload");
    }
    // T4.3：类型优先于 payload 检查（credit 包无 payload 时不得被「缺失 payload」截胡）
    if (!is_transaction_type(pkt->type)) {
        throw TlmUnitBoundaryError(
            unit_name, std::string("请求解码：非事务类型包（type=") + type_name(pkt->type) + "）");
    }
    if (!pkt->payload) {
        throw TlmUnitBoundaryError(unit_name, "请求缺失 payload");
    }
    // ⚠️ 先拒方向再判身份 ⇒ 方向错的包**不推进水位**（ADR-X.18 D2）
    require_direction(pkt, /*want_request=*/true, unit_name, "请求解码");
    TxnBlock block = get_txn_block(*pkt->payload);
    if (block.handle == kInvalidHandle) {
        if (mode == InboundMode::strict) {
            throw TlmUnitBoundaryError(unit_name, "strict 模式请求缺失 TxnBlock（handle == 0）");
        }
        // ingress：只补 handle（+ 必要 sibling_total），保留既有 type_id/len 等字段
        if (block.sibling_total == 0) block.sibling_total = 1;
        block.handle = tracker.allocate_handle();
        replace_txn_block(*pkt->payload, block);
    }
    require_registered_payload_type(block, unit_name);
    validate_block(block, unit_name);
    tracker.upsert(block);
    return block;
}

/**
 * @brief 外部入站响应解码（A-3 / A-20 / ADR-X.18 D2）
 *
 * - 方向：`PKT_RESP`（违例 ⇒ fail-loud，含实际 type 名）
 * - 缺 `TxnBlock` 或 `handle == 0` ⇒ fail-loud（V-3a）
 * - `handle >= next_issued_` 且不在账本 ⇒ 孤儿 ⇒ fail-loud（V-3d）
 * - `handle < next_issued_` 且不在账本 ⇒ 合法迟到（已完成/过期）⇒ **不** fail-loud
 */
inline TxnBlock decode_external_response(Packet* pkt, const std::string& unit_name,
                                         TransactionTracker& tracker) {
    if (!pkt) {
        throw TlmUnitBoundaryError(unit_name, "响应缺失 payload");
    }
    // T4.3：类型优先于 payload 检查（与请求解码同口径）
    if (!is_transaction_type(pkt->type)) {
        throw TlmUnitBoundaryError(
            unit_name, std::string("响应解码：非事务类型包（type=") + type_name(pkt->type) + "）");
    }
    if (!pkt->payload) {
        throw TlmUnitBoundaryError(unit_name, "响应缺失 payload");
    }
    require_direction(pkt, /*want_request=*/false, unit_name, "响应解码");
    const TxnBlock block = get_txn_block(*pkt->payload);
    if (block.handle == kInvalidHandle) {
        throw TlmUnitBoundaryError(unit_name, "响应缺失 TxnBlock（handle == 0）");
    }
    require_registered_payload_type(block, unit_name);
    validate_block(block, unit_name);
    if (classify_handle(tracker, block.handle) == HandleState::Unknown) {
        throw TlmUnitBoundaryError(
            unit_name, "未知 handle（孤儿）: " + std::to_string(block.handle));
    }
    return block;
}

/**
 * @brief 壳内出向：身份写入请求 Bundle（A-4：请求方向拒绝哨兵 handle）
 */
inline void encode_shell_request(const TxnBlock& block, bundles::CacheReqBundle& bundle,
                                 const std::string& unit_name) {
    if (block.handle == kInvalidHandle) {
        throw TlmUnitBoundaryError(unit_name, "壳内请求 txn_handle == 0（未设置）");
    }
    validate_block(block, unit_name);
    from_block(block, bundle);
}

/**
 * @brief 壳内出向：回声校验（I3 —— 叶子漏写无害；叶子写错 ⇒ fail-loud）
 *
 * `got.handle == 0` ⇒ 叶子**漏写** ⇒ 由壳覆写（不抛）。
 * `got.handle != 0` 且 != expected ⇒ fail-loud（含 expected/actual）。
 * `sibling_index` 不一致 ⇒ fail-loud（乱序错配的兄弟响应不得静默聚合）。
 */
inline void check_echo(const TxnBlock& got, const TxnBlock& expected,
                       const std::string& unit_name) {
    if (got.handle == kInvalidHandle) {
        return;   // 叶子漏写 ⇒ 由壳覆写（I3）
    }
    if (got.handle != expected.handle) {
        throw TlmUnitBoundaryError(
            unit_name,
            "回声不匹配: expected=" + std::to_string(expected.handle) +
                " actual=" + std::to_string(got.handle));
    }
    if (got.sibling_index != expected.sibling_index) {
        throw TlmUnitBoundaryError(
            unit_name,
            "sibling_index 不匹配: expected=" +
                std::to_string(expected.sibling_index) +
                " actual=" + std::to_string(got.sibling_index));
    }
}

// ────────────────────────────────────────────────────────────────────────────
// ADR-X.18 D4：按配对通道分槽 + 每通道状态机 + 回声驱动选腿
// ────────────────────────────────────────────────────────────────────────────

/**
 * @brief 壳内 outstanding —— **按配对通道**分槽（REQ / RSP）
 *
 * ⚠️ 两槽在**同一条**壳↔叶跳上；每槽态 ∈ {`idle`, `awaiting(H)`}。
 * ⚠️ **回声比对全数保留**（V-3c）：每通道各自单在途 ⇒ 期望 handle 独立已知
 *    ⇒ `handle ∈ {0, expected}` 且 `sibling_index` 一致 ⇒ 三条违例是**增量、不是替代**。
 * ⚠️ **腿选择 = 回声驱动**（⛔ 禁「最近 arm / 到达顺序」猜测）：
 *    - `CacheReqBundle` 回交 ⇒ **恒解 REQ**（RSP 不承载请求 ⇒ 无歧义）
 *    - `CacheRespBundle` 回交 ⇒ 解**回声 handle 匹配**的那条 awaiting 通道；
 *      **都不匹配 ⇒ fail-loud**；回声为 0 且两槽同时 awaiting ⇒ **fail-loud（歧义）**
 */
class ShellOutstanding {
public:
    /// 配对通道（ADR-X.18 D4）
    enum class Channel { Request, Response };

    /// 在途条目（身份 + 读写语义）
    ///
    /// ⚠️ `cmd` **不进 `TxnBlock`**（ADR-X.18 D1：⛔ 不给 `TxnBlock` 加字段）⇒ 随槽记忆。
    ///    来源契约（P-0.5）：响应方向的 Bundle **无**读写标志字段 ⇒ 壳只能在**入向请求**时
    ///    记住 `cmd`，出向响应时还原。
    struct Entry {
        TxnBlock block{};
        CmdType cmd = CMD_INVALID;
    };

private:
    Entry req_{};
    Entry rsp_{};
    bool req_awaiting_ = false;
    bool rsp_awaiting_ = false;
    CmdType last_completed_cmd_ = CMD_INVALID;

public:
    // ── 观测 ──
    bool empty() const { return !req_awaiting_ && !rsp_awaiting_; }
    bool request_awaiting() const { return req_awaiting_; }
    bool response_awaiting() const { return rsp_awaiting_; }
    const TxnBlock* peek() const {
        return req_awaiting_ ? &req_.block : (rsp_awaiting_ ? &rsp_.block : nullptr);
    }
    const TxnBlock* peek_request() const { return req_awaiting_ ? &req_.block : nullptr; }
    const TxnBlock* peek_response() const { return rsp_awaiting_ ? &rsp_.block : nullptr; }
    CmdType peek_request_cmd() const { return req_.cmd; }
    CmdType peek_response_cmd() const { return rsp_.cmd; }
    /// 最近一次被解通道的读写语义（出向响应还原 `cmd` 用）
    CmdType last_completed_cmd() const { return last_completed_cmd_; }

    // ── E1：壳 → 叶下发请求（arm **REQ** 通道）──
    void begin(const TxnBlock& block, const std::string& unit_name) {
        begin(block, CMD_INVALID, unit_name);
    }
    void begin(const TxnBlock& block, CmdType cmd, const std::string& unit_name) {
        if (req_awaiting_) {
            // ⚠️ 消息保留「单 outstanding」字样（既有 A-30 判据依赖），
            //    同时给出 D5 收敛后的判据形式：**同一配对通道**上多笔在途。
            throw TlmUnitBoundaryError(unit_name, single_outstanding_message(true));
        }
        req_.block = block;
        req_.cmd = cmd;
        req_awaiting_ = true;
    }

    // ── E3：壳 → 叶上交下游响应（arm **RSP** 通道）──
    void begin_response(const TxnBlock& block, CmdType cmd, const std::string& unit_name) {
        if (rsp_awaiting_) {
            throw TlmUnitBoundaryError(unit_name, single_outstanding_message(false));
        }
        rsp_.block = block;
        rsp_.cmd = cmd;
        rsp_awaiting_ = true;
    }

    /**
     * @brief E2：叶 → 壳回交**转发请求**（`CacheReqBundle`）—— **恒解 REQ**
     *
     * 违例前置：`REQ != awaiting`（无在途 / 同通道第二笔）；或回声不符；
     * 或 `RSP` 是唯一 awaiting 通道（腿错）。
     *
     * @return 被解通道的**期望身份**（壳据此**原样透传**；`ADR-X.18` D6①：
     *         ⛔ 不得改写除 `handle` 外的 7 字段）
     */
    TxnBlock complete_request(const TxnBlock& got, const std::string& unit_name) {
        if (!req_awaiting_) {
            if (rsp_awaiting_) {
                throw TlmUnitBoundaryError(
                    unit_name,
                    "腿错：叶回交转发请求，但 REQ 通道无在途（唯一 awaiting 通道是 RSP）");
            }
            throw TlmUnitBoundaryError(unit_name, "无在途请求");
        }
        check_echo(got, req_.block, unit_name);   // 抛 ⇒ REQ 槽保持占用（F-8 / B-6）
        const TxnBlock out = req_.block;
        last_completed_cmd_ = req_.cmd;
        req_awaiting_ = false;
        return out;
    }

    /**
     * @brief E4：叶 → 壳回交**响应**（`CacheRespBundle`）—— **回声驱动选腿**
     *
     * 违例前置：当前配对周期内**无任一**通道 awaiting（含「RSP 未 arm 且 REQ 已解」的
     * 时序倒置）；或回声不匹配任何 awaiting 通道；或回声为 0 且两条通道同时 awaiting
     * （**歧义**）。
     *
     * @return 被解通道的期望身份（壳已**强制覆写**响应 Bundle 的身份字段）
     */
    TxnBlock complete_from_leaf(const std::string& unit_name,
                                bundles::CacheRespBundle& response) {
        if (!req_awaiting_ && !rsp_awaiting_) {
            throw TlmUnitBoundaryError(unit_name, "无在途请求");
        }
        const TxnBlock got = to_block(response);
        const Entry* entry = nullptr;
        bool is_request_leg = false;

        if (got.handle != kInvalidHandle) {
            // 回声驱动：handle 全局唯一 ⇒ 至多一条通道匹配
            if (rsp_awaiting_ && rsp_.block.handle == got.handle) {
                entry = &rsp_;
            } else if (req_awaiting_ && req_.block.handle == got.handle) {
                entry = &req_;
                is_request_leg = true;
            } else {
                throw TlmUnitBoundaryError(
                    unit_name,
                    "回声不匹配任何在途通道: expected=" + expected_handles_text() +
                        " actual=" + std::to_string(got.handle));
            }
        } else {
            // 回声 0（叶子漏写）⇒ 恰有一条 awaiting 时按 I3 覆写语义解它
            if (req_awaiting_ && rsp_awaiting_) {
                throw TlmUnitBoundaryError(
                    unit_name,
                    "回声歧义：REQ 与 RSP 两条通道同时在途，回声为 0 ⇒ 无法判腿（ADR-X.18 D4）");
            }
            if (req_awaiting_) {
                entry = &req_;
                is_request_leg = true;
            } else {
                entry = &rsp_;
            }
        }

        // ⚠️ 抛 ⇒ 通道槽**保持占用**（F-8；与 B-6 的「send 失败 ⇒ 释放」刻意不同：
        //    回声违例 = 配对已不可信 ⇒ fail-loud 即终态，⛔ 不得自动复位）
        check_echo(got, entry->block, unit_name);

        const TxnBlock out = entry->block;
        from_block(out, response);   // ★ 壳强制覆写（叶子漏写无害）
        last_completed_cmd_ = entry->cmd;
        if (is_request_leg) {
            req_awaiting_ = false;
        } else {
            rsp_awaiting_ = false;
        }
        return out;
    }

    /**
     * @brief **端点（发起方 A）的外部平面响应解**
     *
     * ⚠️ `ADR-X.18` D4 端点例外：发起方的**外部入向响应**属**外部平面配对**
     *    （靠 `TxnBlock.handle` 查 `TransactionTracker`）⇒ **不经 E1~E4 的壳↔叶通道事件**
     *    ⇒ ⛔ **不得**套用腿选择规则。
     */
    TxnBlock complete_external(const TxnBlock& got, const std::string& unit_name) {
        if (!req_awaiting_) {
            throw TlmUnitBoundaryError(unit_name, "无在途请求（外部平面响应解）");
        }
        if (got.handle != req_.block.handle) {
            throw TlmUnitBoundaryError(
                unit_name,
                "回声不匹配: expected=" + std::to_string(req_.block.handle) +
                    " actual=" + std::to_string(got.handle));
        }
        const TxnBlock out = req_.block;
        last_completed_cmd_ = req_.cmd;
        req_awaiting_ = false;
        return out;
    }

    /// 显式复位（回声违例后由上层显式调用；⛔ 不得在异常路径自动复位）
    void reset() {
        req_awaiting_ = false;
        rsp_awaiting_ = false;
        req_ = Entry{};
        rsp_ = Entry{};
        last_completed_cmd_ = CMD_INVALID;
    }

    /// `ADR-X.18` B-6：**send 失败 ⇒ 释放已占通道槽**（本笔作废、通道可复用）
    ///
    /// ⚠️ 与「回声违例 ⇒ 槽保持占用」**刻意不同**（见 `reset()` 注释）。
    void abort_request() {
        req_awaiting_ = false;
        req_ = Entry{};
    }
    void abort_response() {
        rsp_awaiting_ = false;
        rsp_ = Entry{};
    }

private:
    /// 在途通道的期望 handle 文本（单通道 = 纯数字；双通道 = REQ:x/RSP:y）
    std::string expected_handles_text() const {
        if (req_awaiting_ && rsp_awaiting_) {
            return "REQ:" + std::to_string(req_.block.handle) +
                   "/RSP:" + std::to_string(rsp_.block.handle);
        }
        if (req_awaiting_) return std::to_string(req_.block.handle);
        return std::to_string(rsp_.block.handle);
    }
};

// ────────────────────────────────────────────────────────────────────────────
// ADR-X.18 D3 / D3b：出向路径
// ────────────────────────────────────────────────────────────────────────────

/**
 * @brief ADR-X.18 D3 —— **出向请求**（第 6 条 codec 路径）
 *
 * 置 `pkt.type = PKT_REQ` + `replace_txn_block` + `validate_block`。
 * ⇒ 补全真源 15 §4.3 关联流程缺失的「外部出（请求）」一步。
 *
 * ⚠️ **不**与 `encode_external_response` 合并成一个带 `bool` 参数的函数
 *    （响应带回声义务、请求带分配义务，合并诱使传错；ADR-X.18 D3）。
 *
 * @param unit_name 单元装配路径（`validate_block` 的错误消息需要；⛔ 不得省略）
 */
inline void encode_external_request(Packet& pkt, const TxnBlock& block,
                                    const std::string& unit_name) {
    if (block.handle == kInvalidHandle) {
        throw TlmUnitBoundaryError(unit_name, "出向请求 txn_handle == 0（未设置）");
    }
    validate_block(block, unit_name);
    if (!pkt.payload) {
        throw TlmUnitBoundaryError(unit_name, "出向请求缺失 payload");
    }
    pkt.type = PKT_REQ;          // 幂等规范化（⛔ 不得加前置校验）
    replace_txn_block(*pkt.payload, block);
}

/**
 * @brief ADR-X.18 D3b —— **出向响应**（打标 `PKT_RESP`）
 *
 * ⚠️ 此前**无人打标**：`clone_for_split()` 会复制 `type` ⇒ 克隆出的响应**继承请求的
 *    `PKT_REQ`** ⇒ 不打标则入向方向校验会把**合法响应全判违例**。
 *    ⇒ **D2 与 D3b 必须同批实施**。
 *
 * ⚠️ **不动 `cmd`** ⇒ 2 参形式**保留**调用方已设的读写语义（P-0.5）。
 *    3 参形式显式还原来源契约记忆的 `cmd`。
 */
inline void encode_external_response(Packet& pkt, const TxnBlock& block) {
    if (!pkt.payload) return;
    pkt.type = PKT_RESP;         // ★ D3b 出向打标
    replace_txn_block(*pkt.payload, block);
}

/// 出向响应 + 读写语义还原（P-0.5 的来源契约：壳在入向请求时记住 `cmd`）
inline void encode_external_response(Packet& pkt, const TxnBlock& block, CmdType cmd) {
    encode_external_response(pkt, block);
    pkt.cmd = cmd;
}

}  // namespace tlm_unit

#endif  // CORE_TLM_UNIT_CODEC_HH
