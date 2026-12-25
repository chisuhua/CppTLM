// include/tlm_legacy/cep/ssp_driven_protocol_engine.hh
// **SSP 驱动的通用协议引擎**（change `cep-topology-synthesis` · SYN-T2a）
//
// 形态（per `.rddf/reviews/cep-ssp-pipeline-rulings.md` v2 的 `SYN-D2`）：
//   1 个**引擎类型** + 1 张**声明式事件映射**（`ssp_event_maps.json`）
//   ⇒ ⛔ **不生成插件代码**；状态语义由 SSP 表驱动（`ssp_interpreter` 是**唯一实现**）。
//
// 三条硬约束（改动前必读）：
//   ① **注入式**：本引擎**不读文件**（既有纪律 · `tilelink_protocol_engine.hh:37`
//      逐字「不解析 JSON · 声明是唯一真源 · 由装配方注入」）⇒ 声明由调用方经
//      `set_ssp_tables(doc, event_map, ssp_id)` 注入。
//   ② **按地址**状态（不是单状态）：同族手写引擎的实证是 `state_of(addr)` / 行表
//      ⇒ 缺省态 = 该 SSP 的 `states[0]`。
//   ③ **⛔ 不复制状态机**：状态推进只经 `ssp::interpret_ssp(...)`（禁双实现）。
//
// 10 条 canonical 流的两类处理（类型系统要求**全部**实现）：
//   · **跨 Stub↔PE 边界的 5 条**（`request` / `completion` / `snoop` / `snoop_resp` /
//     `writeback`）⇒ 按 `event_map` 的**载荷键**查表 → 逐事件推进状态；
//   · **不跨边界的 5 条**（`forward_data` / `back_invalidate` / `address_resolve` /
//     `barrier` / `snoop_completion_ack`）⇒ **只计数、不改状态**（⛔ 不静默 no-op：
//     每条各有独立计数器，供判据断言「调用后任何地址的状态不变」）。
//
// 声明异常一律**注入期 fail-closed**（⛔ 不留到运行期静默降级）：
//   `ready() == false` + `error_code()` ∈ {`E1..E16`（SSP 声明面）· `SSPENG-01..05`（映射）}
//
// 作者：CppTLM Team / 日期：2026-11-27
#ifndef CPPTLM_TLM_CEP_SSP_DRIVEN_PROTOCOL_ENGINE_HH
#define CPPTLM_TLM_CEP_SSP_DRIVEN_PROTOCOL_ENGINE_HH

#include <array>
#include <cstddef>
#include <cstdint>
#include <map>
#include <string>
#include <vector>

#include <nlohmann/json.hpp>

#include "tlm_legacy/cep/protocol_engine_base.hh"
#include "tlm_legacy/cep/ssp_event_map_loader.hh"
#include "tlm_legacy/cep/ssp_interpreter.hh"
#include "tlm_legacy/cep/ssp_loader.hh"

namespace tlm::cep {

    /// SSP 驱动的通用协议引擎（**非模板** N=2 外壳 —— 模板类不可注册，照
    /// `CohIfNullProtocolEngine` 先例）。
    class SspDrivenProtocolEngine : public ProtocolEngineBase<2> {
    public:
        using Base = ProtocolEngineBase<2>;
        using Bundle = bundles::CohIfBundle;

        /// 类型名 —— 参数准入表（`cpptlm::is_param_admitted`）的判定依据。
        /// ⚠️ 不覆写 ⇒ 基类默认返回 `"SimObject"` ⇒ 准入表**查不到本类型**
        ///    ⇒ 未知键检查整体不生效（「参数被静默忽略」的根因之一）。
        std::string get_module_type() const override { return "SspDrivenProtocolEngine"; }

        SspDrivenProtocolEngine(const std::string& n, EventQueue* eq) : Base(n, eq) {
            nonactive_calls_.fill(0);
            active_calls_.fill(0);
        }
        ~SspDrivenProtocolEngine() override = default;

        // ── 注入式声明面（⛔ 本类不读文件）───────────────────────────────
        //
        /// 注入 SSP 声明 + 事件映射并立即校验（fail-closed）。
        /// @return `true` ⇔ 两份声明均通过（`ready() == true`）
        /// ⚠️ 校验入口：`check_ssp_document()`（E1~E16）+ `check_event_map()`（SSPENG-01..05）
        bool set_ssp_tables(const nlohmann::json& ssp_doc,
                            const nlohmann::json& event_map_doc,
                            const std::string& ssp_id,
                            std::string* err_out = nullptr) {
            ssp_doc_ = ssp_doc;
            event_map_doc_ = event_map_doc;
            ssp_id_ = ssp_id;
            ready_ = false;
            error_code_.clear();
            state_.clear();
            judgeable_ = true;

            const auto sc = ssp::check_ssp_document(ssp_doc_);
            if (!sc.ok) {
                error_code_ = sc.code;
                if (err_out != nullptr) *err_out = sc.detail;
                return false;
            }
            const auto mc = ssp::check_event_map(ssp_doc_, event_map_doc_);
            if (!mc.ok) {
                error_code_ = mc.code;
                if (err_out != nullptr) *err_out = mc.detail;
                return false;
            }
            // 该 ssp_id 必须在声明面已登记，且取初始态 = states[0]
            const nlohmann::json* s = ssp::find_ssp_entry(ssp_doc_, ssp_id_);
            if (s == nullptr || !s->contains("states") || !(*s)["states"].is_array() ||
                (*s)["states"].empty()) {
                error_code_ = "SSPENG-04";
                if (err_out != nullptr) *err_out = "ssp_id 未登记或 states 为空: " + ssp_id_;
                return false;
            }
            init_state_ = (*s)["states"][0].get<std::string>();
            // 该 ssp 必须声明至少一条映射（否则「注入了声明却驱动不了任何事件」）
            if (!event_map_doc_["maps"].contains(ssp_id_)) {
                error_code_ = "SSPENG-01";
                if (err_out != nullptr) *err_out = "event_map 未登记该 ssp_id: " + ssp_id_;
                return false;
            }
            ready_ = true;
            return true;
        }

        // ── 参数声明（读取即声明 · `ADR-X.17` D-1）───────────────────────
        //
        // ⚠️ 两个键**必填**（无默认值）⇒ 缺键 ⇒ 装配期 `ParamValidationError`。
        //    这是「消除静默零效」的机制面：改动前本类**不调** `load_param` ⇒ 键未登记
        //    ⇒ 再加上本类不在 `include/core/param_admission.hh` 的准入表内 ⇒
        //    `SimObject::enforce_param_contract()` 提前 return ⇒ 写了等于没写。
        //
        // ⚠️ **调用顺序要求**：装配方必须**先** `set_config()`（读参，会覆盖 `ssp_id_`）
        //    **后** `set_ssp_tables()`（注入）—— 颠倒会让注入的 ssp_id 被配置值覆盖。
        void on_config_loaded() override {
            load_param("ssp_id", ssp_id_);
            load_param("event_map_ref", event_map_ref_);
        }

        bool ready() const { return ready_; }
        const std::string& error_code() const { return error_code_; }
        const std::string& ssp_id() const { return ssp_id_; }
        /// `params.event_map_ref` —— 事件映射文件的**路径**（⛔ 本类不读文件：
        /// 读取与注入都是装配方的职责）。
        const std::string& event_map_ref() const { return event_map_ref_; }

        /// 某地址的当前状态（未触达过 ⇒ 该 SSP 的 `states[0]`）
        std::string state_of(std::uint64_t addr) const {
            const auto it = state_.find(addr);
            return (it == state_.end()) ? init_state_ : it->second;
        }

        /// 洞命中累计（⛔ 不 panic · ⛔ 不静默跳过）
        std::uint64_t violations() const { return violations_; }

        /// 可判性累计（解释器 `judgeable` 的 AND；零 dispatch ⇒ vacuous `true`）
        bool judgeable() const { return judgeable_; }

        // ── 出口计数（V-24-18 引擎侧 · 四类两两不重合）────────────────────
        //
        // ⚠️ **作用域判定不在本类**：引擎不知道桥实例的 `protocol_version` 形态 ⇒
        //    「未注入」与「不在 L3 作用域」由**装配方**用下面两个显式标记入口写入
        //    （per `design.md` D-2.5）。
        std::uint64_t not_injected() const { return not_injected_; }
        std::uint64_t flow_undeclared() const { return flow_undeclared_; }
        std::uint64_t empty_sequence() const { return empty_sequence_; }
        std::uint64_t out_of_scope() const { return out_of_scope_; }

        /// 装配方标记：引擎声明了 user-defined SSP 却**未**被注入 ⇒ 接线错误。
        void mark_not_injected() { ++not_injected_; }
        /// 装配方标记：引擎的 SSP **不在**本 config 的 user-defined 桥集合内
        /// ⇒ 不在 L3 作用域（⛔ 不判红 · ⛔ 但不静默）。
        void mark_out_of_scope() { ++out_of_scope_; }

        /// 内部不一致诊断位（⛔ **不是**族计数 · 静态不可达分支专用）。
        bool internal_error() const { return internal_error_; }

        /// 5 条**非**激活流各自的调用计数（判据：调用后状态不变）
        const std::array<std::uint64_t, 5>& nonactive_calls() const { return nonactive_calls_; }

        /// 5 条**激活流**各自的调用计数
        const std::array<std::uint64_t, 5>& active_calls() const { return active_calls_; }

        // ── canonical 10 流 ─────────────────────────────────────────────
        void on_request(std::uint64_t addr, Perm perm, std::uint64_t /*txn_id*/) override {
            ++active_calls_[kRequest];
            dispatch(addr, "request", perm_key(perm));
        }
        void on_completion(std::uint64_t /*txn_id*/, std::uint64_t /*data*/, Perm perm,
                           bool /*error*/) override {
            ++active_calls_[kCompletion];
            // ⚠️ `completion` 的回调**不带地址**（基类签名逐字如此）⇒ 本引擎取
            //    地址窗口的**首个已触达地址**作为推进对象；无已触达地址时按 0 处理
            dispatch(completion_addr(), "completion", perm_key(perm));
        }
        void on_snoop(std::uint64_t addr, SnoopType type, std::uint64_t /*txn_id*/) override {
            ++active_calls_[kSnoop];
            dispatch(addr, "snoop", snoop_key(type));
        }
        void on_snoop_resp(std::uint64_t addr, bool hit, LineState state, bool dirty,
                           std::uint64_t /*data*/, std::uint64_t /*txn_id*/) override {
            ++active_calls_[kSnoopResp];
            dispatch(addr, "snoop_resp", snoop_resp_key(hit, dirty, state));
        }
        void on_writeback(std::uint64_t addr, std::uint64_t /*data*/, bool dirty) override {
            ++active_calls_[kWriteback];
            dispatch(addr, "writeback", dirty ? "dirty1" : "dirty0");
        }

        // ── 5 条**不跨** Stub↔PE 边界的流：只计数、**不改状态** ──────────
        void on_forward_data(std::uint64_t /*src_addr*/, std::uint64_t /*dst_addr*/,
                             std::uint64_t /*data*/, Perm /*perm*/,
                             std::uint64_t /*txn_id*/) override {
            ++nonactive_calls_[0];
        }
        void on_back_invalidate(std::uint64_t /*addr*/, SnoopType /*type*/,
                                std::uint64_t /*txn_id*/) override {
            ++nonactive_calls_[1];
        }
        void on_address_resolve(std::uint64_t pa, std::uint64_t node_id,
                                AddressResolveResult& out) override {
            ++nonactive_calls_[2];
            // 立即解析：写回基类 `AddressResolveResult`（⛔ 不改任何地址的 SSP 状态）
            (void)pa;
            out.home_node = node_id;
            // ⛔ **不得**无条件写 `true` —— 「无据一致性断言」是
            //    `ADR-CEP-24` SU#9 的 AC-1 第 ④ 类；当前 SSP 声明面**不承载**
            //    「本地址是否一致」的依据 ⇒ 只能写 `false`（⛔ 不无据断言）。
            out.coherent = false;
        }
        void on_barrier(std::uint64_t /*domain*/, std::uint64_t /*txn_id*/) override {
            ++nonactive_calls_[3];
        }
        void on_snoop_completion_ack(std::uint64_t /*addr*/, std::uint64_t /*node_id*/,
                                     std::uint64_t /*txn_id*/) override {
            ++nonactive_calls_[4];
        }

    private:
        // 激活流在 `active_calls_` 里的下标（与 `ssp::detail::kEventMapFlows` 顺序一致）
        enum ActiveIdx : std::size_t {
            kRequest = 0,
            kCompletion = 1,
            kSnoop = 2,
            kSnoopResp = 3,
            kWriteback = 4,
        };

        static std::string perm_key(Perm p) {
            switch (p) {
            case Perm::NONE: return "none";
            case Perm::READ: return "read";
            case Perm::UNIQUE: return "unique";
            case Perm::WRITEBACK: return "writeback";
            }
            return "none";
        }

        static std::string snoop_key(SnoopType t) {
            switch (t) {
            case SnoopType::INVALIDATE: return "invalidate";
            case SnoopType::CLEAN: return "clean";
            case SnoopType::FORWARD: return "forward";
            }
            return "invalidate";
        }

        static const char* line_state_name(LineState s) {
            switch (s) {
            case LineState::NONE: return "NONE";
            case LineState::I: return "I";
            case LineState::S: return "S";
            case LineState::E: return "E";
            case LineState::M: return "M";
            }
            return "NONE";
        }

        static std::string snoop_resp_key(bool hit, bool dirty, LineState s) {
            return std::string("hit") + (hit ? "1" : "0") + "|dirty" + (dirty ? "1" : "0") +
                   "|" + line_state_name(s);
        }

        /// `completion` 回调不带地址 ⇒ 推进「首个已触达地址」；无则 0
        std::uint64_t completion_addr() const {
            return state_.empty() ? 0u : state_.begin()->first;
        }

        /// 查表 → 逐事件推进（`ssp_interpreter` 为唯一实现）
        void dispatch(std::uint64_t addr, const std::string& flow, const std::string& key) {
            if (!ready_) return;
            const auto& flows = event_map_doc_["maps"][ssp_id_];
            if (!flows.contains(flow)) {
                // 整条 flow **未声明** = 声明面事实（**可达** · ⛔ 不判红：合法声明会误红）
                // per V-24-18 ② ⇒ 计 `flow_undeclared`，其 run 级可判性归 S2。
                ++flow_undeclared_;
                return;
            }
            const auto& cell = flows[flow];
            if (!cell.contains(key)) {
                // ⚠️ **静态不可达**（注入期 `check_event_map` 强制键集 == 载荷域全组合
                //    ⇒ 键必在域内）· per `ADR-CEP-24` AC-2 ⇒ 归「内部不一致」
                //    ⇒ ⛔ **不得**配族计数（更⛔ 不得记进洞命中族 `violations_`）。
                internal_error_ = true;
                return;
            }
            std::vector<std::string> seq;
            const auto& v = cell[key];
            if (v.is_string()) {
                seq.push_back(v.get<std::string>());
            } else if (v.is_array()) {
                for (const auto& x : v) seq.push_back(x.get<std::string>());
            }
            if (seq.empty()) {
                // 空数组 = **不产生事件** = 合法 no-op（⛔ 不判红 · ⛔ 不计 `undecidable`）
                ++empty_sequence_;
                return;
            }

            const std::string cur = state_of(addr);
            const auto r = ssp::interpret_ssp(ssp_doc_, ssp_id_, cur, seq);
            if (!r.ok) {
                // ⚠️ **静态不可达**（事件名不在声明面 ⇒ 注入期已由 `SSPENG-03` 拒）
                //    ⇒ 同 `:235`：内部不一致，⛔ 不配族计数。
                internal_error_ = true;
                return;
            }
            violations_ += static_cast<std::uint64_t>(r.violation_count);
            judgeable_ = judgeable_ && r.judgeable;
            // 末个**非空**目标态 = 推进后的状态（洞命中处保持原态并继续，见解释器语义）
            std::string next = cur;
            for (const auto& st : r.steps) {
                if (!st.target_state.empty()) next = st.target_state;
            }
            if (next != cur) state_[addr] = next;
        }

        nlohmann::json ssp_doc_;
        nlohmann::json event_map_doc_;
        std::string ssp_id_;
        std::string event_map_ref_;   ///< `params.event_map_ref`（路径 · ⛔ 本类不读文件）
        std::string init_state_;
        std::string error_code_;
        bool ready_ = false;
        std::map<std::uint64_t, std::string> state_;
        std::uint64_t violations_ = 0;   ///< **洞命中族（唯一）** —— 来自解释器 `violation_count`
        bool judgeable_ = true;          ///< 解释器 `judgeable` 的 AND（洞命中 ⇒ false）
        /// 出口计数（V-24-18 引擎侧 · 四类两两不重合；①/④ 由装配方标记）
        std::uint64_t not_injected_ = 0;
        std::uint64_t flow_undeclared_ = 0;
        std::uint64_t empty_sequence_ = 0;
        std::uint64_t out_of_scope_ = 0;
        /// **内部不一致诊断位**（⛔ **不是**族计数 —— per `ADR-CEP-24` AC-2：
        /// 静态不可达分支不得配族计数；此位只供断言 / 排障）。
        bool internal_error_ = false;
        std::array<std::uint64_t, 5> nonactive_calls_{};
        std::array<std::uint64_t, 5> active_calls_{};
    };

}  // namespace tlm::cep

#endif  // CPPTLM_TLM_CEP_SSP_DRIVEN_PROTOCOL_ENGINE_HH
