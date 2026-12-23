// include/poc/poc_unit.hh
// PoC 单元 —— TlmUnit 壳（形态 A / B / C 共用基类）
//
// 功能描述：手工接线用的 `TlmUnit` 子类：**外部 Packet 平面**（真实 MasterPort /
//           SlavePort / PortPair）+ **壳内 ChStream 平面**（真实 StreamAdapter +
//           ChStreamInitiatorPort / ChStreamTargetPort）
// 作者：CppTLM Team
// 日期：2026-12-04
//
// ⚠️ 落点纪律（doc17 裁决 1）：
//   - 本目录**不进** `cpptlm_core` / `cpptlm_emulator`（独立 target `cpptlm_poc`）
//   - PoC 类**不进** `ModuleFactory` 注册表 ⇒ `--list-types` 与基线逐行一致
//   - 允许**复用**既有生产对象（StreamAdapter / PortPair / PacketPool / 生产 ChStream 端口
//     / `tlm_unit::PacketReleaseGuard` —— 入向释放守卫的**唯一真源在 `include/core/`**）
#ifndef POC_POC_UNIT_HH
#define POC_POC_UNIT_HH

#include "bundles/cache_bundles_tlm.hh"
#include "core/packet_pool.hh"
#include "core/tlm_unit.hh"
#include "core/tlm_unit_codec.hh"
#include "core/tlm_unit_packet_guard.hh"
#include "core/tlm_unit_packet_port.hh"
#include "framework/transaction_tracker.hh"
#include "poc/poc_ports.hh"
#include <cstdint>
#include <cstring>
#include <memory>
#include <string>
#include <vector>

namespace poc {

/**
 * @brief 外部 Packet 平面的**业务载荷**
 *
 * ⚠️ 与事务身份**严格分离** —— 身份走 payload extension（`TxnBlockExt`），
 *    业务字段走 payload 字节区（`ADR-X.21` D2 的边界语义只管身份）。
 */
struct PocWire {
    uint64_t address = 0;
    uint64_t size = 8;
    uint64_t value = 0;
    uint8_t is_write = 0;
    uint8_t pad_[7] = {};
};
static_assert(sizeof(PocWire) == 32, "PocWire 布局须稳定（跨单元 memcpy）");

inline void write_wire(Packet* pkt, const PocWire& w) {
    pkt->payload->set_data_length(static_cast<unsigned int>(sizeof(PocWire)));
    std::memcpy(pkt->payload->get_data_ptr(), &w, sizeof(PocWire));
}

inline PocWire read_wire(const Packet* pkt) {
    PocWire w{};
    if (pkt && pkt->payload &&
        pkt->payload->get_data_length() >= static_cast<unsigned int>(sizeof(PocWire))) {
        std::memcpy(&w, pkt->payload->get_data_ptr(), sizeof(PocWire));
    }
    return w;
}

/**
 * @brief 壳 ↔ 叶 的 **ChStream 链路**（4 端口 + 4 个 PortPair）
 *
 * 端口对应（生产 `StreamAdapter` 的 4 个框架侧端口）：
 * | 方向 | 叶侧端口 | 壳侧端口 |
 * |---|---|---|
 * | 叶 → 壳（请求） | `leaf.req_out`  (Master) | `shell.req_in`  (ShellInletPort) |
 * | 叶 → 壳（响应） | `leaf.resp_out` (Master) | `shell.resp_in` (ShellInletPort) |
 * | 壳 → 叶（请求） | `shell.req_out` (Master) | `leaf.req_in`  (Slave) |
 * | 壳 → 叶（响应） | `shell.resp_out`(Master) | `leaf.resp_in` (Slave) |
 *
 * ⚠️ **4 个端口必须全部绑定**：生产 `StreamAdapter::tick()` 的出向口取
 *    `resp_out_port_ ? resp_out_port_ : req_out_port_`（**回落**）⇒ 缺 `resp_out_port_`
 *    会把响应发到 `req_out_port_`（**错误的下游口**）。
 * ⚠️ 生产适配器按**包类型**分派入向（`PKT_REQ` → `req_in()`、`PKT_RESP` → `resp_in()`）
 *    ⇒ 壳发请求必须打 `PKT_REQ`、发响应必须打 `PKT_RESP`。
 */
class ChStreamLink {
public:
    ChStreamLink(const std::string& unit_name, EventQueue* eq,
                 cpptlm::StreamAdapterBase* leaf_adapter)
        : eq_(eq), leaf_adapter_(leaf_adapter) {
        // ── 叶侧 4 个 ChStream 端口（生产类）──
        leaf_req_out_ = new cpptlm::ChStreamInitiatorPort(unit_name + ".leaf.req_out", eq);
        leaf_resp_out_ = new cpptlm::ChStreamInitiatorPort(unit_name + ".leaf.resp_out", eq);
        leaf_req_in_ = new poc::ObservingTargetPort(unit_name + ".leaf.req_in",
                                                     leaf_adapter, eq, 0);
        leaf_resp_in_ = new poc::ObservingTargetPort(unit_name + ".leaf.resp_in",
                                                      leaf_adapter, eq, 0);
        // 绑定到叶的适配器（生产顺序：req_out, resp_in, resp_out, req_in）
        leaf_adapter_->bind_ports(leaf_req_out_, leaf_resp_in_, leaf_resp_out_, leaf_req_in_);

        // ── 壳侧 4 个端口 ──
        shell_req_out_port_ = new poc::ShellOutletPort(unit_name + ".shell.req_out", eq);
        shell_resp_out_port_ = new poc::ShellOutletPort(unit_name + ".shell.resp_out", eq);
        shell_req_in_port_ = new poc::ShellInPort<bundles::CacheReqBundle>(
            unit_name + ".shell.req_in", eq, &shell_req_in_);
        shell_resp_in_port_ = new poc::ShellInPort<bundles::CacheRespBundle>(
            unit_name + ".shell.resp_in", eq, &shell_resp_in_);

        // ── 4 个 PortPair（真实绑定）──
        // ⚠️ **所有权（2026-12-06 ASan 修）**：`PortPair` 是连接登记对象（2 指针），
        //    **不拥有**端口 ⇒ 必须**晚于**端口销毁 ⇒ 由本类持有
        //    （`~ChStreamLink` 的函数体先删端口，随后成员 `pairs_` 才析构 ⇒ 顺序正确）。
        //    ⛔ 此前用 `new PortPair(...)` 且从不 delete ⇒ 每条绑定泄漏 16 字节。
        pairs_.push_back(std::make_unique<PortPair>(leaf_req_out_, shell_req_in_port_));    // 叶 → 壳（请求）
        pairs_.push_back(std::make_unique<PortPair>(leaf_resp_out_, shell_resp_in_port_));  // 叶 → 壳（响应）
        pairs_.push_back(std::make_unique<PortPair>(shell_req_out_port_, leaf_req_in_));    // 壳 → 叶（请求）
        pairs_.push_back(std::make_unique<PortPair>(shell_resp_out_port_, leaf_resp_in_));  // 壳 → 叶（响应）
    }

    ~ChStreamLink() {
        delete leaf_req_out_;
        delete leaf_resp_out_;
        delete leaf_req_in_;
        delete leaf_resp_in_;
        delete shell_req_out_port_;
        delete shell_resp_out_port_;
        delete shell_req_in_port_;
        delete shell_resp_in_port_;
    }

    ChStreamLink(const ChStreamLink&) = delete;
    ChStreamLink& operator=(const ChStreamLink&) = delete;

    // 壳侧流（读写语义）
    cpptlm::OutputStreamAdapter<bundles::CacheReqBundle>& shell_req_out() { return shell_req_out_; }
    cpptlm::OutputStreamAdapter<bundles::CacheRespBundle>& shell_resp_out() { return shell_resp_out_; }
    cpptlm::InputStreamAdapter<bundles::CacheReqBundle>& shell_req_in() { return shell_req_in_; }
    cpptlm::InputStreamAdapter<bundles::CacheRespBundle>& shell_resp_in() { return shell_resp_in_; }

    // 壳侧出向端口（发往叶子）
    MasterPort* shell_req_out_port() { return shell_req_out_port_; }
    MasterPort* shell_resp_out_port() { return shell_resp_out_port_; }

    /// 叶侧入向端口（供**变异 fixture** 观察 ChStream 跳后的 extension 状态）
    SlavePort* leaf_req_in_port() { return leaf_req_in_; }
    SlavePort* leaf_resp_in_port() { return leaf_resp_in_; }

    /// 叶侧入向**请求**跳后的身份（P-2.2 / V17-5：应为**全 0**）
    const tlm_unit::TxnBlock& last_leaf_req_block() const { return leaf_req_in_->last_block(); }
    /// 叶侧入向**响应**跳后的身份（P-2.2 / V17-5：应为**全 0**）
    const tlm_unit::TxnBlock& last_leaf_resp_block() const { return leaf_resp_in_->last_block(); }
    /// 叶侧入向请求跳的**观测次数**（P-2.2：必须真的发生过跳跃）
    uint64_t leaf_req_observed() const { return leaf_req_in_->observed_count(); }

private:
    EventQueue* eq_;
    cpptlm::StreamAdapterBase* leaf_adapter_;
    /// `PortPair` 连接登记对象的归属（⛔ 不得 `new` 后丢弃 —— 泄漏 16 字节/条；
    ///    声明在端口**之前** ⇒ 析构在端口**之后** ⇒ 端口的 `pair` 裸指针始终有效）
    std::vector<std::unique_ptr<PortPair>> pairs_;
    cpptlm::ChStreamInitiatorPort* leaf_req_out_ = nullptr;
    cpptlm::ChStreamInitiatorPort* leaf_resp_out_ = nullptr;
    poc::ObservingTargetPort* leaf_req_in_ = nullptr;
    poc::ObservingTargetPort* leaf_resp_in_ = nullptr;
    poc::ShellOutletPort* shell_req_out_port_ = nullptr;
    poc::ShellOutletPort* shell_resp_out_port_ = nullptr;
    poc::ShellInPort<bundles::CacheReqBundle>* shell_req_in_port_ = nullptr;
    poc::ShellInPort<bundles::CacheRespBundle>* shell_resp_in_port_ = nullptr;
    cpptlm::OutputStreamAdapter<bundles::CacheReqBundle> shell_req_out_;
    cpptlm::OutputStreamAdapter<bundles::CacheRespBundle> shell_resp_out_;
    cpptlm::InputStreamAdapter<bundles::CacheReqBundle> shell_req_in_;
    cpptlm::InputStreamAdapter<bundles::CacheRespBundle> shell_resp_in_;
};

/**
 * @brief PoC 单元基类（`TlmUnit` 子类）
 *
 * 职责分层：
 *  - 基类：端口接线、tick 递归、ChStream 链路、codec 调用、outstanding、活性看门狗
 *  - 子类：按角色覆写 `on_external_request` / `on_external_response` /
 *          `on_leaf_request` / `on_leaf_response`
 */
class PocTlmUnit : public TlmUnit {
public:
    /// 活性看门狗阈值（连续 N 拍无进展 ⇒ fail-loud；P-5.7 / P-5.8）
    static constexpr int kWatchdogTicks = 6;

    /// ⚠️ **外部 Packet 平面 = core 端口唯一实现**（M1）：入向 3 端口统一为
    ///    `TlmUnitPacketPortTarget`（`recvReq` ⇒ **入队**；单元在 `tick()` 开头
    ///    drain 后**按 `pkt->type` 分派**）；出向 2 端口为 `TlmUnitPacketPortInitiator`
    ///    （`send` **恒消费**原包）。
    /// ⚠️ `owner = this` ⇒ 环检测（`getOwner() != nullptr`）对本单元端口生效；
    ///    端口层错误名也经 `owner` 动态取装配路径（`getStableId()`）⇒ 嵌套单元**不丢父链**。
    /// ⚠️ `unit_name` 参数仅为 `owner == nullptr` 时的 fallback（`owner = this` 时被忽略）。
    explicit PocTlmUnit(const std::string& n, EventQueue* eq)
        : TlmUnit(n, eq), eq_(eq),
          ext_req_in_(new cpptlm::TlmUnitPacketPortTarget(n + ".req_in", eq, this, unitName())),
          ext_req_out_(new cpptlm::TlmUnitPacketPortInitiator(
              n + ".req_out", eq, this, unitName(), cpptlm::PacketDirection::Request)),
          ext_resp_in_(new cpptlm::TlmUnitPacketPortTarget(n + ".resp_in", eq, this, unitName())),
          ext_resp_out_(new cpptlm::TlmUnitPacketPortInitiator(
              n + ".resp_out", eq, this, unitName(), cpptlm::PacketDirection::Response)) {}

    ~PocTlmUnit() override {
        // ⚠️ 析构前释放**全部未消费**的入向包 ⇒ 池归零（`ADR-X.21` V-7）
        discard_pending_inbound();
        discard_pending_responses();
        delete ext_req_in_;
        delete ext_req_in2_;
        delete ext_req_out_;
        delete ext_resp_in_;
        delete ext_resp_out_;
    }

    /// 推进一拍（拓扑的 tick 循环调用；⛔ 断言精确周期数 —— 时间层属真源 15 §6 P4）
    void tick() override {
        ++tick_count_;
        // ① **外部 Packet 平面 drain**（先于 children/leaf/on_tick）：
        //    组合投递（`send` 直调）⇒ 注册投递（入队 + 本拍消费）。
        //    端口序固定 `[req_in, req_in2, resp_in]`，**drain-all**（每端口清空）。
        drain_external_inbound();
        for (auto* child : children_) child->tick();
        if (leaf_) leaf_->tick();
        on_tick();
    }

    // ── 外部 Packet 平面（手工接线用；core 端口唯一实现）──
    cpptlm::TlmUnitPacketPortTarget* ext_req_in() { return ext_req_in_; }
    /// **第二个**入向请求端口（多入一出汇聚；P-6.2）
    cpptlm::TlmUnitPacketPortTarget* ext_req_in2() { return ext_req_in2_; }
    /// 启用第二个入向端口（多入一出汇聚）
    void enable_second_req_in() {
        if (!ext_req_in2_) {
            ext_req_in2_ = new cpptlm::TlmUnitPacketPortTarget(
                getName() + ".req_in2", eq_, this, unitName());
        }
    }
    cpptlm::TlmUnitPacketPortInitiator* ext_req_out() { return ext_req_out_; }
    cpptlm::TlmUnitPacketPortTarget* ext_resp_in() { return ext_resp_in_; }
    cpptlm::TlmUnitPacketPortInitiator* ext_resp_out() { return ext_resp_out_; }

    // ── 壳内 ChStream 平面 ──
    ChStreamLink* link() { return link_.get(); }
    cpptlm::OutputStreamAdapter<bundles::CacheReqBundle>& shell_req_out() {
        return link_->shell_req_out();
    }
    cpptlm::OutputStreamAdapter<bundles::CacheRespBundle>& shell_resp_out() {
        return link_->shell_resp_out();
    }
    cpptlm::InputStreamAdapter<bundles::CacheReqBundle>& shell_req_in() {
        return link_->shell_req_in();
    }
    cpptlm::InputStreamAdapter<bundles::CacheRespBundle>& shell_resp_in() {
        return link_->shell_resp_in();
    }

    /// 挂载 ChStream 叶子（形态 A）+ 完成壳↔叶链路接线（**所有权移交壳**）
    void attach_leaf(std::unique_ptr<SimObject> leaf,
                     std::unique_ptr<cpptlm::StreamAdapterBase> leaf_adapter) {
        // ⚠️ **叶子所有权归壳**（⛔ 不得让参数析构 ⇒ 叶子会立刻被删 ⇒ 悬垂）
        leaf_owner_ = std::move(leaf);
        leaf_ = leaf_owner_.get();
        leaf_adapter_ = std::move(leaf_adapter);
        link_ = std::make_unique<ChStreamLink>(getName(), eq_, leaf_adapter_.get());
    }

    /// 装配子单元（建立 parent 链 ⇒ `unitName()` 有**装配路径**）
    void add_child_unit(PocTlmUnit* child) {
        children_.push_back(child);
        add_child(child);   // `SimObject::add_child` ⇒ `set_parent`
    }

    // ── 观测 ──
    tlm_unit::ShellOutstanding& outstanding() { return outstanding_; }
    const tlm_unit::ShellOutstanding& outstanding() const { return outstanding_; }
    int num_sent() const { return num_sent_; }
    int num_recv() const { return num_recv_; }
    int tick_count() const { return tick_count_; }
    /// **自证完成**（P-5.9）：发起端自行收齐且 outstanding 已空
    bool self_proved() const { return self_proved_; }
    SimObject* leaf() const { return leaf_; }
    /// 在途槽数（P-3.7：0/1/2）
    int outstanding_count() const {
        return (outstanding_.request_awaiting() ? 1 : 0) +
               (outstanding_.response_awaiting() ? 1 : 0);
    }
    /// 开关活性看门狗（**仅测试/变异 fixture 用**；P-6.2b 的「关掉检测」变异）
    void set_watchdog_enabled(bool v) { watchdog_enabled_ = v; }
    /// 观测到的**全部**入向/自建事务身份（按到达顺序）
    const std::vector<tlm_unit::TxnBlock>& observed_blocks() const { return observed_blocks_; }
    /// **请求侧**观测点（P-1.5 的「A/M/C 三点」取证载体：发起端=自建、中间/接收端=入向）
    const std::vector<tlm_unit::TxnBlock>& observed_request_blocks() const {
        return observed_request_blocks_;
    }
    /// **响应侧**观测点（发起端/中间端=入向响应）
    const std::vector<tlm_unit::TxnBlock>& observed_response_blocks() const {
        return observed_response_blocks_;
    }
    EventQueue* eq() const { return eq_; }

protected:
    /// 子类覆写点
    virtual void on_external_request(const tlm_unit::TxnBlock& block, CmdType cmd,
                                     const PocWire& wire) {
        (void)block; (void)cmd; (void)wire;
    }
    virtual void on_external_response(const tlm_unit::TxnBlock& block, CmdType cmd,
                                      const PocWire& wire) {
        (void)block; (void)cmd; (void)wire;
    }
    /// **空闲**钩子（在无在途事务时被调用；发起端在此驱动「下一笔」）
    virtual void on_idle() {}
    /// ⛔ 传**非 const 引用** —— 壳需要**强制覆写**叶子写的身份（I3 / P-2.4）
    virtual void on_leaf_request(bundles::CacheReqBundle& bundle) { (void)bundle; }
    virtual void on_leaf_response(bundles::CacheRespBundle& bundle) { (void)bundle; }

    /// 记录一次进展（看门狗复位）
    void note_progress() { last_progress_tick_ = tick_count_; }

    /// 事务账本（全局唯一真源）
    static TransactionTracker& tracker() { return TransactionTracker::instance(); }

    /// 壳 → 叶：下发请求（走**真实** ChStream 搬运）
    void send_leaf_request(const tlm_unit::TxnBlock& block, const PocWire& wire) {
        bundles::CacheReqBundle bundle{};
        tlm_unit::from_block(block, bundle);
        bundle.address.write(wire.address);
        bundle.size.write(static_cast<uint8_t>(wire.size));
        bundle.is_write.write(wire.is_write ? 1 : 0);
        bundle.data.write(wire.value);
        shell_req_out().write(bundle);
        if (!shell_req_out().send(link()->shell_req_out_port(), PKT_REQ)) {
            shell_req_out().reset();
            throw TlmUnitBoundaryError(
                unitName(), "壳→叶 请求发送失败（不可投递）: 端口=" +
                                link()->shell_req_out_port()->getName());
        }
        note_progress();
    }

    /// 壳 → 叶：上交响应（走**真实** ChStream 搬运）
    void send_leaf_response(const tlm_unit::TxnBlock& block, const PocWire& wire) {
        bundles::CacheRespBundle bundle{};
        tlm_unit::from_block(block, bundle);
        bundle.data.write(wire.value);
        shell_resp_out().write(bundle);
        if (!shell_resp_out().send(link()->shell_resp_out_port(), PKT_RESP)) {
            shell_resp_out().reset();
            throw TlmUnitBoundaryError(
                unitName(), "壳→叶 响应发送失败（不可投递）: 端口=" +
                                link()->shell_resp_out_port()->getName());
        }
        note_progress();
    }

    /// 外部平面：出向请求（`ADR-X.18` D3）
    void send_external_request(const tlm_unit::TxnBlock& block, CmdType cmd,
                               const PocWire& wire,
                               cpptlm::TlmUnitPacketPortInitiator* port) {
        Packet* pkt = PacketPool::get().acquire();
        write_wire(pkt, wire);
        tlm_unit::encode_external_request(*pkt, block, unitName());
        pkt->cmd = cmd;
        // ⚠️ **所有权契约（M1 · A1 的镜像）**：core `TlmUnitPacketPortInitiator::send`
        //    **恒消费**传入的包 —— 成功 / 校验失败 / 投递失败【含未投递】**全部路径**
        //    （原包恒由 core 释放；投递副本在成功路径由对端释放、在失败路径由 core 释放）
        //    ⇒ 此处 ⛔ **不得**再 release
        //    （否则又变成「send 已消费 + 调用方再释放」的双释放）。
        try {
            port->send(pkt);
        } catch (const TlmUnitBoundaryError& e) {
            // 追加**具名端口**（`poc_s12` 要求消息含单元名 + `req_out`）⇒ 保留原始成因
            throw TlmUnitBoundaryError(
                unitName(),
                std::string("外部平面请求发送失败 | 端口=") + port->getName() +
                    " | 成因: " + e.what());
        }
        ++num_sent_;
        note_progress();
    }

    /// 外部平面：出向响应（`ADR-X.18` D3b + P-0.5）
    void send_external_response(const tlm_unit::TxnBlock& block, CmdType cmd,
                                const PocWire& wire,
                                cpptlm::TlmUnitPacketPortInitiator* port) {
        Packet* pkt = PacketPool::get().acquire();
        write_wire(pkt, wire);
        tlm_unit::encode_external_response(*pkt, block, cmd);
        // ⚠️ 同 `send_external_request`：core `send` **恒消费**原包 ⇒ 此处 ⛔ 不得 release。
        try {
            port->send(pkt);
        } catch (const TlmUnitBoundaryError& e) {
            throw TlmUnitBoundaryError(
                unitName(),
                std::string("外部平面响应发送失败 | 端口=") + port->getName() +
                    " | 成因: " + e.what());
        }
        ++num_sent_;
        note_progress();
    }

protected:
    void on_tick() override {
        // ① 叶子回交请求（传引用 ⇒ 壳可强制覆写身份）
        // ⚠️ `link_` 为空 = 纯壳（形态 C）或形态 B（无 ChStream 叶子）⇒ 跳过
        if (link_ && shell_req_in().valid()) {
            on_leaf_request(shell_req_in().data());
            shell_req_in().consume();
        }
        // ② 叶子回交响应（传引用 ⇒ 壳可强制覆写身份）
        if (link_ && shell_resp_in().valid()) {
            on_leaf_response(shell_resp_in().data());
            shell_resp_in().consume();
        }
        // ③ 空闲钩子（发起端在此驱动下一笔；⛔ 不得在前一笔在途时产出）
        if (outstanding_.empty() && !(link_ && shell_req_in().valid())) {
            on_idle();
        }
        // ④ 活性看门狗（**仅在 outstanding 非空期间武装**；清空即撤防）
        watchdog_check();
        // ⑤ 基类计数（`TlmUnit::on_tick()` ⇒ `onTickCalls()` 观测点；P-1.0 / P-5.2）
        TlmUnit::on_tick();
    }

protected:
    /// 观测计数器（子类与判据需要）
    int num_sent_ = 0;
    int num_recv_ = 0;
    int tick_count_ = 0;
    bool self_proved_ = false;
    std::vector<tlm_unit::TxnBlock> observed_blocks_;
    std::vector<tlm_unit::TxnBlock> observed_request_blocks_;
    std::vector<tlm_unit::TxnBlock> observed_response_blocks_;

private:
    int last_progress_tick_ = 0;
    bool watchdog_enabled_ = true;
    void watchdog_check() {
        if (!watchdog_enabled_) {
            last_progress_tick_ = tick_count_;
            return;
        }
        if (outstanding_.empty()) {
            last_progress_tick_ = tick_count_;   // 撤防 + 复位
            return;
        }
        if (tick_count_ - last_progress_tick_ > kWatchdogTicks) {
            throw TlmUnitBoundaryError(
                unitName(),
                "活性看门狗触发：连续 " + std::to_string(kWatchdogTicks) +
                    " 拍无进展（outstanding 未完成）");
        }
    }

    void on_external_request_packet(Packet* pkt) {
        tlm_unit::PacketReleaseGuard guard(pkt);
        const tlm_unit::TxnBlock block =
            tlm_unit::decode_external_request(pkt, inboundMode(),
                                               unitName(), tracker());
        const CmdType cmd = pkt->cmd;
        const PocWire wire = read_wire(pkt);
        observed_blocks_.push_back(block);
        observed_request_blocks_.push_back(block);
        note_progress();
        on_external_request(block, cmd, wire);
    }

    void on_external_response_packet(Packet* pkt) {
        tlm_unit::PacketReleaseGuard guard(pkt);
        const tlm_unit::TxnBlock block =
            tlm_unit::decode_external_response(pkt, unitName(), tracker());
        const CmdType cmd = pkt->cmd;
        const PocWire wire = read_wire(pkt);
        observed_blocks_.push_back(block);
        observed_response_blocks_.push_back(block);
        note_progress();
        on_external_response(block, cmd, wire);
    }

    // ── M1：外部 Packet 平面 = 注册（入队）+ drain（消费）──

    /// **drain 全部入向队列**（端口序固定 `[req_in, req_in2, resp_in]`；drain-all）
    void drain_external_inbound() {
        try {
            drain_target(ext_req_in_);
            drain_target(ext_req_in2_);
            drain_target(ext_resp_in_);
        } catch (...) {
            // ⚠️ 异常路径：释放**全部**未消费入向包 ⇒ 池计数平衡（fail-loud 语义不变）
            discard_pending_inbound();
            throw;
        }
    }

    void drain_target(cpptlm::TlmUnitPacketPortTarget* port) {
        if (!port) return;
        while (port->hasRequest()) {
            Packet* pkt = port->drainRequest();   // 所有权移交本单元
            dispatch_external(pkt);
        }
    }

    /// 按**包类型**分派（端口不再携带回调 ⇒ 请求/响应共用同一入向端口族）
    void dispatch_external(Packet* pkt) {
        if (pkt->isRequest()) {
            on_external_request_packet(pkt);
        } else {
            on_external_response_packet(pkt);
        }
    }

    /// 释放**全部**未消费的入向包（异常路径 / 析构）
    void discard_pending_inbound() {
        discard_target(ext_req_in_);
        discard_target(ext_req_in2_);
        discard_target(ext_resp_in_);
    }
    void discard_target(cpptlm::TlmUnitPacketPortTarget* port) {
        if (!port) return;
        while (port->hasRequest()) {
            PacketPool::get().release(port->drainRequest());
        }
    }

    /// 释放出向端口上**反向投递**的响应（正常链路恒空；core `recvResp` 只入队）
    void discard_pending_responses() {
        discard_responses(ext_req_out_);
        discard_responses(ext_resp_out_);
    }
    void discard_responses(cpptlm::TlmUnitPacketPortInitiator* port) {
        if (!port) return;
        while (port->hasResponse()) {
            PacketPool::get().release(port->drainResponse());
        }
    }

    EventQueue* eq_ = nullptr;
    cpptlm::TlmUnitPacketPortTarget* ext_req_in_ = nullptr;
    cpptlm::TlmUnitPacketPortTarget* ext_req_in2_ = nullptr;
    cpptlm::TlmUnitPacketPortInitiator* ext_req_out_ = nullptr;
    cpptlm::TlmUnitPacketPortTarget* ext_resp_in_ = nullptr;
    cpptlm::TlmUnitPacketPortInitiator* ext_resp_out_ = nullptr;
    SimObject* leaf_ = nullptr;
    std::unique_ptr<SimObject> leaf_owner_;
    std::unique_ptr<cpptlm::StreamAdapterBase> leaf_adapter_;
    std::unique_ptr<ChStreamLink> link_;
    std::vector<PocTlmUnit*> children_;
    tlm_unit::ShellOutstanding outstanding_;
};

/**
 * @brief 形态 C —— **纯壳**（无端口无叶子）
 *
 * 用途：冒烟层（P-1.0）+ 形态 C 装配例（P-6.3）+ 父子层级递归（P-1.0 的 ②）。
 */
class PocBareUnit : public PocTlmUnit {
public:
    explicit PocBareUnit(const std::string& n, EventQueue* eq) : PocTlmUnit(n, eq) {}
};

}  // namespace poc

#endif  // POC_POC_UNIT_HH
