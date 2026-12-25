/**
 * @file bidirectional_port_adapter.hh
 * @brief 双向端口 StreamAdapter - 用于 Router 等每端口双向通信的模块
 *
 * BidirectionalPortAdapter 为 RouterTLM 等模块提供 N 个双向端口：
 * - **每个端口**：req_in（接收 flit）+ resp_out（发送 flit）
 * - **典型应用**：RouterTLM 使用 5 端口（N/E/S/W/Local）
 *
 * ## 模板参数
 * - `ModuleT` — 模块类型（如 RouterTLM）
 * - `BundleT` — 统一 Flit Bundle 类型（如 bundles::NoCFlitBundle）
 * - `N` — 端口数量（RouterTLM 为 5）
 *
 * ## 端口访问器约定（ModuleT 必须提供）
 * ```cpp
 * // 每个端口的双向访问器
 * InputStreamAdapter<BundleT>&  req_in[port_idx]();   // 接收 flit
 * OutputStreamAdapter<BundleT>& resp_out[port_idx](); // 发送 flit
 * ```
 *
 * ## 使用示例
 * ```cpp
 * // RouterTLM 使用 5 端口双向适配器
 * using RouterAdapter = BidirectionalPortAdapter<
 *     RouterTLM,
 *     bundles::NoCFlitBundle,
 *     5  // N/E/S/W/Local
 * >;
 *
 * RouterAdapter adapter(&router_module);
 * adapter.bind_ports_array(req_out_ports, resp_in_ports, ...);
 * ```
 *
 * ## 关键 API
 * - `bind_ports_array(...)` — 绑定所有端口数组
 * - `bind_port_pair(port_idx, ...)` — 绑定单个端口对
 * - `tick()` — 每周期执行：接收 → 处理 → 发送流水线
 *
 * ## 流水线阶段（tick 内部）
 * 1. **接收阶段**：从所有 req_in 端口接收 flit
 * 2. **路由阶段**：模块内部路由决策
 * 3. **发送阶段**：向目标 resp_out 端口发送 flit
 * 4. **Credit 处理**：处理链路级 Credit 反馈
 *
 * ## 注意事项
 * - **双向通信**：每个端口同时支持接收和发送
 * - **Credit 队列**：pending_credits_ 支持链路级流控建模
 * - **端口索引**：0~N-1，RouterTLM 为 0(N)/1(E)/2(S)/3(W)/4(Local)
 * - **生命周期**：由 ModuleFactory::stream_adapters_ 管理
 *
 * @author CppTLM Team
 * @date 2024-04-23
 * @see framework/stream_adapter.hh
 * @see bundles/noc_bundles_tlm.hh
 */

#ifndef FRAMEWORK_BIDIRECTIONAL_PORT_ADAPTER_HH
#define FRAMEWORK_BIDIRECTIONAL_PORT_ADAPTER_HH

#include "bundles/noc_bundles_tlm.hh"
#include "core/chstream_port.hh"
#include "core/master_port.hh"
#include "core/packet_pool.hh"
#include "core/slave_port.hh"
#include "stream_adapter.hh"
#include <array>
#include <cstddef>
#include <cstdint>
#include <cstdio>
#include <queue>
#include <stdexcept>
#include <string>

namespace cpptlm {

    /**
     * @brief Bundle → (PacketType 方向, credit 载体) 的映射 trait
     *
     * ⚠️ **为什么需要它**:`BidirectionalPortAdapter` 原本**硬编码** `NoCFlitBundle`
     *    语义(读 `flit_category` 决定 `PKT_REQ`/`PKT_RESP`;credit 用
     *    `NoCFlitBundle` 构造)⇒ 承载**其它** Bundle(如 CEP 的 `CohIfBundle`)
     *    会**编译不过**(`CohIfBundle` 无 `flit_category` / `vc_id` 字段)。
     *    ⇒ 抽成 trait:**框架层不认识任何具体 Bundle**,各 Bundle 在**自己的层**
     *    提供特化(CEP 侧先例:`include/tlm_legacy/cep/cohif_direction_traits.hh`)。
     *
     * ⚠️ **未特化的 BundleT ⇒ 编译期报错**(不是静默用错方向)。
     */
    /// egress(模块 → 网络)走**哪条**通道
    ///
    /// ⚠️ **为什么需要它**:`BidirectionalPortAdapter` 的每个端口有 **4** 个端口对象
    ///    (`req_out` / `req_in` / `resp_out` / `resp_in`),而模块通常只暴露 **2** 个
    ///    方向:
    ///    · `RouterTLM` 语义 = `req_out` 往下游发 · `resp_out` 往上游回
    ///      ⇒ egress 走 **`resp_out`**(既有行为)
    ///    · `CohIf`(协议引擎)语义 = ingress `req_in` + egress 走**本方向的
    ///      request 通道**(对端由 `req_in` 接收)⇒ egress 走 **`req_out`**
    ///    ⇒ 由 **Bundle 专属 trait** 声明(各 Bundle 在自己的层决定),框架层不猜。
    ///
    /// ⚠️ **两者都能送达对端 ingress**(框架的 `ChStreamTargetPort::recvReq`
    ///    对 `req_in` / `resp_in` 一视同仁)⇒ 差别在**方向语义**与
    ///    **「断链 ⇒ 不再抵达」的可判别性**:
    ///    `resp_out` 装的是「对方→我」那条连接的响应通道 ⇒ egress 借用它会
    ///    倒置方向,且断开「我→对方」那条连接**切不断** egress
    ///    (per Phase 5 实测:反向 fixture 在 `Resp` 下假通过)。
    enum class EgressChannel : std::uint8_t {
        Resp = 0,  ///< egress 走 `resp_out` 通道(默认;`RouterTLM` 语义)
        Req = 1,   ///< egress 走 `req_out` 通道(`CohIf` 语义)
    };

    /// 恒假常量(惯用法)—— 让 `static_assert` 的失败信息**只**指向本判据,
    /// 而非被 `-Wtype-limits`(`sizeof(T) == 0` 恒假)的噪声淹没
    template <typename>
    inline constexpr bool bundle_direction_traits_dependent_false = false;

    template <typename BundleT, typename = void>
    struct BundleDirectionTraits {
        static_assert(bundle_direction_traits_dependent_false<BundleT>,
                      "BundleDirectionTraits: 该 BundleT 未特化 —— BidirectionalPortAdapter 需要"
                      "「请求/响应」方向与 credit 载体;请为该 Bundle 提供特化"
                      "(CEP 侧先例:include/tlm_legacy/cep/cohif_direction_traits.hh)");

        static PacketType packet_type(const BundleT&) { return PKT_REQ; }
        static void fill_credit(BundleT&, unsigned) {}
        /// egress 通道(默认 = `resp_out`;`CohIf` 侧特化改为 `req_out`)
        static constexpr EgressChannel egress_channel() { return EgressChannel::Resp; }
    };

    /// `NoCFlitBundle` 的既有语义(**逐行为等价**于泛化前的硬编码实现)
    template <>
    struct BundleDirectionTraits<bundles::NoCFlitBundle> {
        static PacketType packet_type(const bundles::NoCFlitBundle& b) {
            return (b.flit_category.read() == bundles::NoCFlitBundle::CATEGORY_REQUEST) ? PKT_REQ
                                                                                       : PKT_RESP;
        }
        static void fill_credit(bundles::NoCFlitBundle& b, unsigned vc) {
            b.vc_id.write(vc);
            b.flit_category.write(bundles::NoCFlitBundle::CATEGORY_CREDIT);
            b.flit_type.write(bundles::NoCFlitBundle::FLIT_HEAD_TAIL);
        }
        /// `RouterTLM` 语义 = egress 往上游回 ⇒ 走 `resp_out`(既有行为,不变)
        static constexpr EgressChannel egress_channel() { return EgressChannel::Resp; }
    };

    /**
     * @brief 双向端口 StreamAdapter
     *
     * 用于 RouterTLM 等需要每端口双向通信的模块：
     * - 每个端口有 req_in (接收 flit) 和 resp_out (发送 flit)
     * - 支持 N 个双向端口 (RouterTLM 使用 5 端口: N/E/S/W/Local)
     *
     * 模板参数:
     *   ModuleT       - 模块类型（如 RouterTLM）
     *   BundleT      - 统一 Flit Bundle 类型（如 bundles::NoCFlitBundle）
     *   N            - 端口数量
     *
     * 端口访问器约定（ModuleT 必须提供）:
     *   req_in[port_idx]()  -> InputStreamAdapter<BundleT>&   // 接收 flit
     *   resp_out[port_idx]() -> OutputStreamAdapter<BundleT>&  // 发送 flit
     */
    template <typename ModuleT, typename BundleT, std::size_t N,
              typename DirTraits = BundleDirectionTraits<BundleT>>
    class BidirectionalPortAdapter : public StreamAdapterBase {
    private:
        ModuleT* module_;

        // 端口数组：每个端口有 req_out (发往下游) 和 resp_in (从下游收)
        MasterPort* req_out_port_[N] = {nullptr};  // → 下游 req
        SlavePort* resp_in_port_[N] = {nullptr};   // ← 下游 resp
        MasterPort* resp_out_port_[N] = {nullptr}; // → 上游 resp
        SlavePort* req_in_port_[N] = {nullptr};    // ← 上游 req
        std::size_t active_port_count_ = N;        // D4 / V16-7 实例级活跃端口数

        // 待发送的 Credit 队列（支持链路延迟建模）
        struct PendingCredit {
            unsigned port;
            unsigned vc;
            unsigned remaining_cycles;
        };
        std::queue<PendingCredit> pending_credits_;

        // 端口忙丢包计数 —— **static**(C++17 `inline static`)⇒ **不入对象布局**
        // ⇒ 零布局影响(本类无跨实例 static_cast 约束,见 design D-3)。
        // ⚠️ 语义:端口忙 ⇒ 包被**丢弃**(丢弃语义不变)⇒ 此计数只让丢弃**可观测**,
        //    ⛔ **不**代表「已解决丢包」(回压 / 阻塞属另立 change)。
        inline static std::uint64_t dropped_on_busy_port_ = 0;

    public:
        explicit BidirectionalPortAdapter(ModuleT* mod) : module_(mod) {
        }

        void set_active_port_count(unsigned k) override {
            if (k == 0 || k > N) {
                throw std::runtime_error(
                    "BidirectionalPortAdapter: invalid active port_count " + std::to_string(k) +
                    " (MAX_N=" + std::to_string(N) + ")");
            }
            active_port_count_ = k;
        }

        unsigned active_port_count() const override {
            return static_cast<unsigned>(active_port_count_);
        }

        /**
         * @brief 绑定所有端口数组
         */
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

        /**
         * @brief 绑定单个端口对
         */
        void bind_port_pair(unsigned port_idx, MasterPort* req_out, SlavePort* resp_in,
                            MasterPort* resp_out = nullptr, SlavePort* req_in = nullptr) override {
            if (port_idx >= active_port_count_) {
                std::fprintf(stderr,
                             "[WARN][BidirectionalPortAdapter] bind ignored on inactive port_idx=%u "
                             "(active=%zu, MAX_N=%zu)\n",
                             port_idx, active_port_count_, N);
                return;
            }
            req_out_port_[port_idx] = req_out;
            resp_in_port_[port_idx] = resp_in;
            resp_out_port_[port_idx] = resp_out;
            req_in_port_[port_idx] = req_in;
        }

        /**
         * @brief 兼容 StreamAdapterBase 接口（空操作）
         */
        void bind_ports(MasterPort*, SlavePort*, MasterPort* = nullptr,
                        SlavePort* = nullptr) override {
            // BidirectionalPortAdapter 使用 bind_ports_array / bind_port_pair
        }

        /**
         * @brief 每周期处理所有端口的双向数据流
         *
         * RouterTLM 的 tick() 逻辑：
         * 1. 从 req_in[port] 读取 flit，存入 input_buffer
         * 2. 执行六阶段流水线 (BW→RC→VA→SA→ST→LT)
         * 3. 将待发送的 flit 写入 resp_out[port]
         * 4. 由本方法将 resp_out 发送到 req_out_port_
         *
         * 本方法仅处理框架侧端口搬运，流水线逻辑在 RouterTLM::tick()
         */
        void tick() override {
            for (std::size_t i = 0; i < active_port_count_; i++) {
                // ========== 处理 flit 发送 (forward direction) ==========
                if (module_->resp_out()[i].valid()) {
                    // egress 通道由 **Bundle 专属 trait** 决定:
                    // · `Resp`(默认,`RouterTLM` 语义)⇒ `resp_out`,缺失时回退 `req_out`
                    // · `Req`(`CohIf` 语义)⇒ 走 `req_out` = 「本方向的 request 通道」
                    //   ⇒ 「断开我→对方的连接」**确实**切不断 egress(判据有牙)
                    MasterPort* out = nullptr;
                    if constexpr (DirTraits::egress_channel() == EgressChannel::Req) {
                        out = req_out_port_[i];
                    } else {
                        out = resp_out_port_[i] ? resp_out_port_[i] : req_out_port_[i];
                    }
                    if (out) {
                        auto& flit = module_->resp_out()[i].data();
                        // 方向判定由 **Bundle 专属 trait** 给出(框架层不认识具体 Bundle)
                        PacketType pkt_type = DirTraits::packet_type(flit);
                        module_->resp_out()[i].send(out, pkt_type);
                    }
                }

                // ========== 处理 Credit 接收 (reverse direction) ==========
                // 检查 resp_in_port_[i] 是否有 Credit 信号
                if (resp_in_port_[i]) {
                    // 使用 ChStreamInitiatorPort 的 drainResponse() 获取 Packet
                    auto* initiator =
                        dynamic_cast<cpptlm::ChStreamInitiatorPort*>(resp_in_port_[i]);
                    if (initiator) {
                        while (initiator->hasResponse()) {
                            Packet* pkt = initiator->drainResponse();
                            if (pkt && pkt->isCredit()) {
                                // 解析 Credit 信号
                                unsigned vc = pkt->vc_id;
                                module_->receive_credit(i, vc);
                                DPRINTF(MODULE,
                                        "[BidirectionalPortAdapter] tick() port=%zu credit vc=%u\n",
                                        i, vc);
                            }
                            PacketPool::get().release(pkt);
                        }
                    }
                }
            }

            // ========== 处理 Credit 发送延迟队列 ==========
            std::queue<PendingCredit> next_queue;
            while (!pending_credits_.empty()) {
                auto cr = pending_credits_.front();
                pending_credits_.pop();
                cr.remaining_cycles--;
                if (cr.remaining_cycles == 0) {
                    // 链路延迟结束，实际发送 Credit
                    send_credit_impl(cr.port, cr.vc);
                } else {
                    next_queue.push(cr);
                }
            }
            pending_credits_ = std::move(next_queue);
        }

        /**
         * @brief 发送 Credit 信号到指定端口（带 1 周期链路延迟）
         * @param port 目标端口索引
         * @param vc 虚拟通道 ID
         */
        void send_credit(unsigned port, unsigned vc) {
            PendingCredit cr;
            cr.port = port;
            cr.vc = vc;
            cr.remaining_cycles = 1; // 1 周期链路延迟
            pending_credits_.push(cr);
        }

    private:
        /**
         * @brief 实际发送 Credit 信号（延迟到期后调用）
         */
        void send_credit_impl(unsigned port, unsigned vc) {
            if (port >= active_port_count_ || !resp_out_port_[port])
                return;

            // 创建 Credit 信号 Bundle —— 类型随端口的 Bundle 走;
            // credit 相关字段由 **Bundle 专属 trait** 填充
            // (对 `NoCFlitBundle` 逐行为等价于泛化前的硬编码实现)
            BundleT credit_bundle{};
            DirTraits::fill_credit(credit_bundle, vc);

            // 通过 resp_out_port_ 发送（连接到上游路由器的 resp_in）
            Packet* pkt = PacketPool::get().acquire();
            pkt->type = PKT_CREDIT_RETURN;
            pkt->vc_id = vc;

            bundles::serialize_bundle(credit_bundle, pkt->payload->get_data_ptr(),
                                      pkt->payload->get_data_length());
            // ⚠️ credit 的 VC 由 Packet 字段承载 ⇒ 不依赖 Bundle 是否有 `vc_id` 字段

            resp_out_port_[port]->send(pkt);
            DPRINTF(MODULE, "[BidirectionalPortAdapter] send_credit_impl port=%u vc=%u\n", port,
                    vc);
        }

    public:
        /**
         * @brief 处理请求输入（从上游 Router 来的 flit）
         */
        void process_request_input(Packet* pkt) override {
            process_request_input(pkt, 0);
        }

        /**
         * @brief 处理请求输入（多端口版 —— **必须**与基类签名逐字一致）
         *
         * ⚠️ **签名必须是 `unsigned`**,与基类
         * `StreamAdapterBase::process_request_input(Packet*, unsigned)` **逐字一致**
         * ⇒ 本函数是真 override ⇒ `ChStreamTargetPort::recvReq`
         * (`include/core/chstream_port.hh`)传入的 `port_idx_` 才会到达此处
         * ⇒ 入向包落进**正确的端口桶** `req_in()[port_idx]`。
         *
         * ⛔ **禁止**改成 `std::size_t`(或任何其他整型):那会让本函数**不再 override**
         * 基类虚函数 ⇒ 基类双参版**回退单参** ⇒ 派生类的单参版硬编码端口 0
         * ⇒ **所有多端口模块的入向路由恒落端口 0**(8 个注册项受影响:
         * `RouterTLM` N=5 + 7 个 CEP 模块 N=2)。
         * ⇒ 该签名由 `test/test_framework_bidirectional_multiport_inbound.cc`
         * 的**编译期 `static_assert` 签名锁**冻结(漂回即编译红)。
         */
        void process_request_input(Packet* pkt, unsigned port_idx) override {
            if (!pkt || !pkt->payload)
                return;
            // 未启用实例级收缩时保留既有 `port_idx >= N ⇒ no-op` 边界语义；
            // 一旦收缩（active < N），任何 >= active 的运行业务流量都 fail-loud。
            if (port_idx >= N) {
                if (active_port_count_ < N) {
                    throw std::runtime_error(
                        "BidirectionalPortAdapter: runtime traffic on inactive port_idx=" +
                        std::to_string(port_idx) + " (active=" +
                        std::to_string(active_port_count_) + ", MAX_N=" + std::to_string(N) +
                        ")");
                }
                return;
            }
            if (port_idx >= active_port_count_) {
                throw std::runtime_error(
                    "BidirectionalPortAdapter: runtime traffic on inactive port_idx=" +
                    std::to_string(port_idx) + " (active=" +
                    std::to_string(active_port_count_) + ", MAX_N=" + std::to_string(N) + ")");
            }
            auto& req_adapter = module_->req_in()[port_idx];
            if (!req_adapter.valid()) {
                req_adapter.process(pkt);
            } else {
                // 端口忙 —— 该端口上一包尚未被模块消费 ⇒ 本包**被丢弃**。
                // ⚠️ 丢弃**语义不变**(回压 / 阻塞需改 `recvReq` 的返回契约 ⇒ 属另立 change),
                //    但**不再是静默的**:计数在此递增 ⇒ 可观测。
                ++dropped_on_busy_port_;
            }
        }

        /// @brief 端口忙导致的丢包计数（**static** ⇒ 不入对象布局 ⇒ 零布局影响）
        static std::uint64_t dropped_on_busy_port_count() { return dropped_on_busy_port_; }

        /// @brief 复位端口忙丢包计数（供测试与仿真初始化使用）
        static void reset_dropped_on_busy_port_count() { dropped_on_busy_port_ = 0; }

        Packet* process_response_output() override {
            // 响应输出由 tick() 直接处理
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

#endif // FRAMEWORK_BIDIRECTIONAL_PORT_ADAPTER_HH
