/**
 * @file dual_port_stream_adapter.hh
 * @brief 双端口非对称 StreamAdapter - 用于 NIC 等需要两组独立端口的模块
 * 
 * DualPortStreamAdapter 为 NICTLM 等模块提供两组独立的通信通道：
 * - **PE 侧**：连接 CPU/Cache，使用 CacheReqBundle/CacheRespBundle
 * - **Network 侧**：连接 Router/NoC，使用 NoCReqBundle/NoCRespBundle
 * 
 * 两组端口各自独立，Bundle 类型可不同（非对称设计）。
 * 
 * ## 模板参数
 * - `ModuleT` — 模块类型（如 NICTLM）
 * - `PE_ReqBundleT` — PE 侧请求 Bundle（如 CacheReqBundle）
 * - `PE_RespBundleT` — PE 侧响应 Bundle（如 CacheRespBundle）
 * - `Net_ReqBundleT` — Network 侧请求 Bundle（如 NoCReqBundle）
 * - `Net_RespBundleT` — Network 侧响应 Bundle（如 NoCRespBundle）
 * 
 * ## 端口访问器约定（ModuleT 必须提供）
 * ```cpp
 * // PE 侧端口
 * InputStreamAdapter<PE_ReqBundleT>&   pe_req_in();
 * OutputStreamAdapter<PE_RespBundleT>& pe_resp_out();
 * 
 * // Network 侧端口
 * InputStreamAdapter<Net_ReqBundleT>&  net_req_in();
 * OutputStreamAdapter<Net_RespBundleT>& net_resp_out();
 * OutputStreamAdapter<PE_ReqBundleT>&  net_req_out();  // 往 NoC 发送
 * InputStreamAdapter<PE_RespBundleT>&  pe_resp_in();   // 从 NoC 接收
 * ```
 * 
 * ## 使用示例
 * ```cpp
 * // NICTLM 使用双端口适配器
 * using NICAdapter = DualPortStreamAdapter<
 *     NICTLM,
 *     CacheReqBundle, CacheRespBundle,  // PE 侧
 *     NoCReqBundle, NoCRespBundle       // Network 侧
 * >;
 * 
 * NICAdapter adapter(&nic_module);
 * adapter.bind_pe_ports(pe_req_out, pe_resp_in, ...);
 * adapter.bind_net_ports(net_req_out, net_resp_in, ...);
 * ```
 * 
 * ## 关键 API
 * - `bind_pe_ports(...)` — 绑定 PE 侧端口对
 * - `bind_net_ports(...)` — 绑定 Network 侧端口对
 * - `tick()` — 每周期执行：PE ↔ Network 双向转发
 * 
 * ## 注意事项
 * - **非对称设计**：PE 和 Network Bundle 类型可不同
 * - **双向通信**：支持 PE→Network 和 Network→PE 双向流量
 * - **生命周期**：由 ModuleFactory::stream_adapters_ 管理
 * 
 * @author CppTLM Team
 * @date 2024-04-23
 * @see framework/stream_adapter.hh
 * @see bundles/cache_bundles_tlm.hh
 * @see bundles/noc_bundles_tlm.hh
 */

#ifndef FRAMEWORK_DUAL_PORT_STREAM_ADAPTER_HH
#define FRAMEWORK_DUAL_PORT_STREAM_ADAPTER_HH

#include "stream_adapter.hh"
#include "core/master_port.hh"
#include "core/slave_port.hh"

namespace cpptlm {

/**
 * @brief 双端口非对称 StreamAdapter
 *
 * 用于 NICTLM 等需要两组独立端口的模块：
 * - PE 侧：连接 Core/Cache，使用 PE_ReqBundle / PE_RespBundle
 * - Network 侧：连接 Router/NoC，使用 Net_ReqBundle / Net_RespBundle
 *
 * 两组端口各自独立，Bundle 类型可不同（非对称）。
 *
 * 模板参数:
 *   ModuleT       - 模块类型（如 NICTLM）
 *   PE_ReqBundleT  - PE 侧请求 Bundle（如 CacheReqBundle）
 *   PE_RespBundleT - PE 侧响应 Bundle（如 CacheRespBundle）
 *   Net_ReqBundleT - Network 侧请求 Bundle（如 NoCReqBundle）
 *   Net_RespBundleT - Network 侧响应 Bundle（如 NoCRespBundle）
 *
 * 端口访问器约定（ModuleT 必须提供）:
 *   pe_req_in()   -> InputStreamAdapter<PE_ReqBundleT>&
 *   pe_resp_out() -> OutputStreamAdapter<PE_RespBundleT>&
 *   net_req_in()  -> InputStreamAdapter<Net_ReqBundleT>&
 *   net_resp_out()-> OutputStreamAdapter<Net_RespBundleT>&
 *   net_req_out() -> OutputStreamAdapter<Net_ReqBundleT>&  (发往 NoC)
 *   pe_resp_in()  -> InputStreamAdapter<PE_RespBundleT>&   (从 NoC 回来)
 */
template<typename ModuleT,
         typename PE_ReqBundleT, typename PE_RespBundleT,
         typename Net_ReqBundleT, typename Net_RespBundleT>
class DualPortStreamAdapter : public StreamAdapterBase {
private:
    ModuleT* module_;

    // PE 侧端口（面向 Core/Cache）
    MasterPort* pe_req_out_port_ = nullptr;     // PE 请求 → NoC 方向
    SlavePort*  pe_resp_in_port_ = nullptr;     // PE 响应 ← NoC 方向
    MasterPort* pe_resp_out_port_ = nullptr;    // PE 响应输出（可选）
    SlavePort*  pe_req_in_port_ = nullptr;      // PE 请求输入（可选）

    // Network 侧端口（面向 Router/NoC）
    MasterPort* net_req_out_port_ = nullptr;    // 网络请求 → Router
    SlavePort*  net_resp_in_port_ = nullptr;    // 网络响应 ← Router
    MasterPort* net_resp_out_port_ = nullptr;   // 网络响应输出
    SlavePort*  net_req_in_port_ = nullptr;     // 网络请求输入

public:
    explicit DualPortStreamAdapter(ModuleT* mod) : module_(mod) {}

    /**
     * @brief 绑定 PE 侧端口对
     */
    void bind_pe_ports(
        MasterPort* pe_req_out,
        SlavePort*  pe_resp_in,
        MasterPort* pe_resp_out = nullptr,
        SlavePort*  pe_req_in = nullptr
    ) {
        pe_req_out_port_ = pe_req_out;
        pe_resp_in_port_ = pe_resp_in;
        pe_resp_out_port_ = pe_resp_out;
        pe_req_in_port_ = pe_req_in;
    }

    /**
     * @brief 绑定 Network 侧端口对
     */
    void bind_net_ports(
        MasterPort* net_req_out,
        SlavePort*  net_resp_in,
        MasterPort* net_resp_out = nullptr,
        SlavePort*  net_req_in = nullptr
    ) {
        net_req_out_port_ = net_req_out;
        net_resp_in_port_ = net_resp_in;
        net_resp_out_port_ = net_resp_out;
        net_req_in_port_ = net_req_in;
    }

    /**
     * @brief 兼容 StreamAdapterBase 接口（空操作，使用 bind_pe_ports/bind_net_ports）
     */
    void bind_ports(
        MasterPort*, SlavePort*,
        MasterPort* = nullptr, SlavePort* = nullptr
    ) override {
        // DualPortStreamAdapter 使用 bind_pe_ports / bind_net_ports，此方法为空操作
    }

    /**
     * @brief 每周期数据搬运：PE 侧 + Network 侧双向转发
     *
     * 方向语义：
     *   PE 请求: pe_req_in() (模块内部) → pe_req_out_port_ (框架外发)
     *   PE 响应: pe_resp_in_port_ (框架接收) → pe_resp_out() (模块内部)
     *   Net 请求: net_req_out() (模块内部) → net_req_out_port_ (发往 Router)
     *   Net 响应: net_resp_in_port_ (从 Router 来) → net_req_in() (模块内部接收)
     */
    void tick() override {
        // === PE 侧响应输出：模块产生响应 → 发回 Core/Cache ===
        if (module_->pe_resp_out().valid()) {
            MasterPort* out = pe_resp_out_port_ ? pe_resp_out_port_ : pe_req_out_port_;
            if (out) {
                module_->pe_resp_out().send(out, PKT_RESP);
            }
        }

        // === Network 侧请求输出：NIC 产生 Flits → 发往 Router ===
        if (module_->net_req_out().valid()) {
            if (net_req_out_port_) {
                module_->net_req_out().send(net_req_out_port_, PKT_REQ);
            }
        }

        // === Network 侧响应输入：从 Router 回来的 Flits → 模块内部 ===
        // 由 process_request_input 处理，非 tick 驱动
    }

    /**
     * @brief 处理入向包 —— **框架唯一入口**（`ChStreamTargetPort::recvReq` 只调双参版）
     *
     * ## 为什么必须 override **双参**版
     *
     * 框架的入向路径固定为 `ChStreamTargetPort::recvReq`
     * (`include/core/chstream_port.hh:70`) ⇒ 调 `process_request_input(pkt, port_idx_)`;
     * 基类双参版(`include/core/stream_adapter_base.hh:82-84`)**默认回退单参版**
     * ⇒ 只 override 单参版会让 `port_idx` **丢失** ⇒ 入向包**恒落 PE 侧**
     * ⇒ `net_resp_in()` 永不可达(per 台账 Entry #305 ③ R-2)。
     *
     * ## 路由规则：**按端口组**，⛔ **不按 `pkt->type`**
     *
     * 端口组下标 = 物理端口下标（组 0 = PE 侧 · 组 1 = Network 侧，
     * 见 `src/core/module_factory.cc` Step 7 的 `bind_pe_ports` / `bind_net_ports`）
     * ⇒ 下标直接给出「来自 PE 还是 Net」—— 这是模块 API
     * (`pe_req_in` / `pe_resp_out` / `net_req_out` / `net_resp_in`)唯一表达的信息。
     *
     * ⛔ **不能按 `pkt->type` 反推组**：`req_in[i]` 与 `resp_in[i]` **共享同一
     * `port_idx_`** ⇒ type 与组**不是**一一对应；且 CohIf 的 egress 走 `req_out`
     * (`include/tlm_legacy/cep/cohif_direction_traits.hh` 的 `egress_channel()`)
     * ⇒ 回程 `Completion` 以 `PKT_RESP` 打在**对端的 `req_in`** 上
     * ⇒ 按 type 分流会把「响应」投到「请求」通道，**反而更错**。
     */
    void process_request_input(Packet* pkt, unsigned port_idx) override {
        if (!pkt || !pkt->payload) return;
        if (port_idx == kNetGroupIdx) {
            process_net_response_input(pkt);  // Network 侧入向
        } else {
            process_pe_request_input(pkt);    // PE 侧入向
        }
    }

    /**
     * @brief 单参入口（兼容既有直接调用者）—— **保持 PE 组语义**（历史行为）
     */
    void process_request_input(Packet* pkt) override {
        process_request_input(pkt, kPeGroupIdx);
    }

    void process_pe_request_input(Packet* pkt) {
        if (!pkt || !pkt->payload) return;
        auto& req_in = module_->pe_req_in();
        if (!req_in.valid()) {
            req_in.process(pkt);
        }
    }

    /**
     * @brief 处理 Network 侧响应输入（从 Router 回来的 NoCResp）
     */
    void process_net_response_input(Packet* pkt) {
        if (!pkt || !pkt->payload) return;
        auto& resp_in = module_->net_resp_in();
        if (!resp_in.valid()) {
            resp_in.process(pkt);
        }
    }

    /**
     * @brief 兼容接口（路由到 PE 处理）
     */
    Packet* process_response_output() override {
        // 响应输出由 tick() 直接处理
        return nullptr;
    }

    /**
     * @brief 端口数量标识（2 个逻辑端口组）
     */
    static constexpr unsigned logical_port_groups() { return 2; }

    /// **端口组下标**（与 `ModuleFactory` Step 7 的双端口绑定一致：组 0 = PE 侧 · 组 1 = Network 侧）
    /// ⚠️ `static constexpr` ⇒ **不进对象布局** ⇒ 不影响
    /// `src/core/module_factory.cc` 里跨模板实例化的 `static_cast`（其要求两实例布局逐字节相同）。
    static constexpr unsigned kPeGroupIdx = 0;
    static constexpr unsigned kNetGroupIdx = 1;

    ModuleT* module() const { return module_; }
};

} // namespace cpptlm

#endif // FRAMEWORK_DUAL_PORT_STREAM_ADAPTER_HH
