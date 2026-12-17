// include/framework/multi_port_stream_adapter.hh
// 多端口 StreamAdapter：为 CrossbarTLM 等 N 端口模块管理多个端口对
// 功能描述：在模块 req_in[0..N-1]/resp_out[0..N-1] 与框架 Port 之间建立桥接
// 作者 CppTLM Team
// 日期 2026-04-13
#ifndef FRAMEWORK_MULTI_PORT_STREAM_ADAPTER_HH
#define FRAMEWORK_MULTI_PORT_STREAM_ADAPTER_HH

#include "core/master_port.hh"
#include "core/slave_port.hh"
#include "stream_adapter.hh"
#include <array>
#include <cstddef>
#include <cstdio>
#include <stdexcept>
#include <string>

namespace cpptlm {

    template <typename ModuleT, typename ReqBundleT, typename RespBundleT, std::size_t N>
    class MultiPortStreamAdapter : public StreamAdapterBase {
    private:
        ModuleT* module_;
        MasterPort* req_out_port_[N] = {nullptr};  // → 下游
        SlavePort* resp_in_port_[N] = {nullptr};   // ← 上游响应
        MasterPort* resp_out_port_[N] = {nullptr}; // → 上游响应
        SlavePort* req_in_port_[N] = {nullptr};    // ← 下游请求
        std::size_t active_port_count_ = N;        // D4 / V16-7 实例级活跃端口数

    public:
        explicit MultiPortStreamAdapter(ModuleT* mod) : module_(mod) {
        }

        void set_active_port_count(unsigned k) override {
            if (k == 0 || k > N) {
                throw std::runtime_error(
                    "MultiPortStreamAdapter: invalid active port_count " + std::to_string(k) +
                    " (MAX_N=" + std::to_string(N) + ")");
            }
            active_port_count_ = k;
        }

        unsigned active_port_count() const override {
            return static_cast<unsigned>(active_port_count_);
        }

        void bind_ports(MasterPort*, SlavePort*, MasterPort* = nullptr,
                        SlavePort* = nullptr) override {
            // MultiPortStreamAdapter 使用 bind_ports_array，此方法为空操作
        }

        void bind_ports_array(std::array<MasterPort*, N> req_out, std::array<SlavePort*, N> resp_in,
                              std::array<MasterPort*, N> resp_out = {},
                              std::array<SlavePort*, N> req_in = {}) {
            for (std::size_t i = 0; i < active_port_count_; i++) {
                req_out_port_[i] = req_out[i];
                resp_in_port_[i] = resp_in[i];
                resp_out_port_[i] = (i < resp_out.size()) ? resp_out[i] : nullptr;
                req_in_port_[i] = (i < req_in.size()) ? req_in[i] : nullptr;
            }
        }

        void bind_port_pair(unsigned port_idx, MasterPort* req_out, SlavePort* resp_in,
                            MasterPort* resp_out = nullptr, SlavePort* req_in = nullptr) override {
            if (port_idx >= active_port_count_) {
                std::fprintf(stderr,
                             "[WARN][MultiPortStreamAdapter] bind ignored on inactive port_idx=%u "
                             "(active=%zu, MAX_N=%zu)\n",
                             port_idx, active_port_count_, N);
                return;
            }
            req_out_port_[port_idx] = req_out;
            resp_in_port_[port_idx] = resp_in;
            resp_out_port_[port_idx] = resp_out;
            req_in_port_[port_idx] = req_in;
        }

        void tick() override {
            for (std::size_t i = 0; i < active_port_count_; i++) {
                if (module_->resp_out[i].valid()) {
                    MasterPort* out = resp_out_port_[i] ? resp_out_port_[i] : req_out_port_[i];
                    if (out) {
                        module_->resp_out[i].send(out);
                        module_->resp_out[i].clear_valid();
                    }
                }
            }
        }

        void process_request_input(Packet* pkt) override {
            // 1-arg 版本: 默认 port_idx=0 (单端口或回退路径)
            process_request_input(pkt, 0u);
        }

        void process_request_input(Packet* pkt, unsigned port_idx) override {
            if (!pkt || !pkt->payload)
                return;
            // 未启用实例级收缩时保留既有 `port_idx >= N ⇒ no-op` 边界语义；
            // 一旦收缩（active < N），任何 >= active 的运行业务流量都 fail-loud。
            if (port_idx >= N) {
                if (active_port_count_ < N) {
                    throw std::runtime_error(
                        "MultiPortStreamAdapter: runtime traffic on inactive port_idx=" +
                        std::to_string(port_idx) + " (active=" +
                        std::to_string(active_port_count_) + ", MAX_N=" + std::to_string(N) +
                        ")");
                }
                return;
            }
            if (port_idx >= active_port_count_) {
                throw std::runtime_error(
                    "MultiPortStreamAdapter: runtime traffic on inactive port_idx=" +
                    std::to_string(port_idx) + " (active=" +
                    std::to_string(active_port_count_) + ", MAX_N=" + std::to_string(N) + ")");
            }
            auto& req_adapter = module_->req_in[port_idx];
            if (!req_adapter.valid()) {
                req_adapter.process(pkt);
            }
        }

        Packet* process_response_output() override {
            return nullptr;
        }

        ModuleT* module() const {
            return module_;
        }
        static constexpr std::size_t num_ports() {
            return N;
        }
    };

} // namespace cpptlm

#endif // FRAMEWORK_MULTI_PORT_STREAM_ADAPTER_HH
