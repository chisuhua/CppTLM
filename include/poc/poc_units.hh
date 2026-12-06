// include/poc/poc_units.hh
// PoC 角色单元 —— 发起端 / 透传端 / 接收端 + 形态 B
//
// 功能描述：三个角色的壳（各自覆写 codec 事件钩子）+ 形态 B（无 ChStream 叶子）
// 作者：CppTLM Team
// 日期：2026-12-04
//
// ⚠️ 通道事件与 X.18 D4 的对应：
//   E1 壳→叶下发请求   ⇒ `begin(...)`          （arm REQ 通道）
//   E2 叶→壳回交请求   ⇒ `complete_request`    （恒解 REQ + 回声校验）
//   E3 壳→叶上交响应   ⇒ `begin_response(...)` （arm RSP 通道）
//   E4 叶→壳回交响应   ⇒ `complete_from_leaf`  （回声驱动选腿）
//   端点（发起方）外部响应解 ⇒ `complete_external`（外部平面配对，⛔ 不走腿选择）
#ifndef POC_POC_UNITS_HH
#define POC_POC_UNITS_HH

#include "core/payload_type_registry.hh"
#include "poc/poc_forward_leaf.hh"
#include "poc/poc_memory_leaf.hh"
#include "poc/poc_traffic_gen_leaf.hh"
#include "poc/poc_unit.hh"
#include <map>
#include <string>
#include <vector>

namespace poc {

/// 载荷类型 id（**来自注册表**，⛔ 不用魔法常量；P-1.7）
///
/// ⚠️ **静态期**注册（不是惰性）：`test_tlm_unit_kernel.cc` 的 A-7 用例会把注册表
///    填满 256 个合法 id ⇒ 若本单元在**填满之后**才惰性注册，会撞「容量耗尽」。
inline const uint8_t kPocPayloadTypeId =
    payload_type_registry::instance().register_type("poc.tlm_unit.payload");

inline uint8_t poc_payload_type_id() { return kPocPayloadTypeId; }

/**
 * @brief 发起端（A）—— 形态 A
 *
 * 职责：壳**创建**身份（I5）⇒ 分配全局 handle ⇒ **强制覆写**叶子写的私有小 handle
 *       ⇒ 出向发请求 ⇒ 等响应 ⇒ 写后读回对拍（P-1.9）。
 */
class PocTrafficGenUnit : public PocTlmUnit {
public:
    explicit PocTrafficGenUnit(const std::string& n, EventQueue* eq) : PocTlmUnit(n, eq) {}

    /// 挂载发起侧叶子（形态 A）
    void attach_traffic_gen_leaf() {
        auto leaf = std::make_unique<PocTrafficGenLeaf>(getName() + ".leaf", eq());
        auto adapter = std::make_unique<cpptlm::StreamAdapter<
            PocTrafficGenLeaf, bundles::CacheReqBundle, bundles::CacheRespBundle>>(leaf.get());
        leaf->set_stream_adapter(adapter.get());
        attach_leaf(std::move(leaf), std::move(adapter));
    }

    /// 配置请求序列（确定性；⛔ 无随机）
    void configure(const std::vector<PocReqSpec>& specs) {
        specs_ = specs;
        created_.clear();
        inflight_.clear();
        if (auto* tg_leaf = static_cast<PocTrafficGenLeaf*>(this->leaf())) {
            tg_leaf->configure(specs);
        }
    }

    /// 写后读回对拍的**参考表**（P-1.9；⛔ 不用字面常量）
    const std::map<uint64_t, uint64_t>& reference_data() const { return reference_; }
    /// 壳创建的**全部**身份块（按创建顺序；A 侧观测点）
    const std::vector<tlm_unit::TxnBlock>& created_blocks() const { return created_; }
    /// 最近一次**读回**的值（供判据核对）
    uint64_t last_read_value() const { return last_read_value_; }

protected:
    void on_idle() override {
        // ⛔ 仅在**无在途**时驱动下一笔（避免同通道第二笔 ⇒ ADR-X.18 D4 fail-loud）
        if (auto* tg_leaf = static_cast<PocTrafficGenLeaf*>(this->leaf())) {
            tg_leaf->produce_next();
        }
    }

    void on_leaf_request(bundles::CacheReqBundle& bundle) override {
        const size_t index = created_.size();
        if (index >= specs_.size()) return;   // 序列已发完

        // 壳**创建**身份（I5：只有创建者写事务上下文）
        tlm_unit::TxnBlock block{};
        block.handle = tracker().allocate_handle();
        block.parent = 0;
        block.sibling_index = 0;
        block.sibling_total = 1;
        block.completion = static_cast<uint8_t>(tlm_unit::Completion::NONE);
        block.type_id = poc_payload_type_id();
        block.len = static_cast<uint16_t>(specs_[index].size);
        block.flags = 0;
        tracker().upsert(block);
        created_.push_back(block);
        inflight_[block.handle] = specs_[index];   // 按 handle 记录（响应时对拍用）
        observed_blocks_.push_back(block);        // A 侧观测点
        observed_request_blocks_.push_back(block); // A 侧**请求侧**观测点

        // ⭐ 壳**强制覆写**叶子身份（叶子写的是**私有小 handle** ⇒ 不可信；I3 / P-2.4）
        tlm_unit::from_block(block, bundle);

        const PocReqSpec& spec = specs_[index];
        PocWire wire{};
        wire.address = spec.addr;
        wire.size = spec.size;
        wire.value = spec.value;
        wire.is_write = spec.is_write ? 1 : 0;

        const CmdType cmd = spec.is_write ? CMD_WRITE : CMD_READ;
        // arm REQ 通道（端点 arm：ADR-X.18 D4 端点例外 —— D3 出向路径）
        outstanding().begin(block, cmd, unitName());
        try {
            send_external_request(block, cmd, wire, ext_req_out());
        } catch (...) {
            // ADR-X.18 B-6：send 失败 ⇒ 释放已占通道槽（本笔作废、通道可复用）
            outstanding().abort_request();
            throw;
        }
    }

    void on_external_response(const tlm_unit::TxnBlock& block, CmdType cmd,
                              const PocWire& wire) override {
        // 端点解：外部平面配对（⛔ 不走腿选择规则）
        outstanding().complete_external(block, unitName());
        ++num_recv_;
        self_proved_ = true;   // ⭐ 自证完成（P-5.9：非「拍数耗尽被掐断」）

        auto it_spec = inflight_.find(block.handle);
        if (it_spec != inflight_.end()) {
            // ⚠️ **值拷贝**（2026-12-06 · ASan 修）：原为 `const PocReqSpec& spec =
            //    it_spec->second;` ⇒ 紧接的 `inflight_.erase(it_spec)` **释放该 map 节点**
            //    ⇒ 随后的 `spec.addr` / `spec.value` 读的是**已释放内存**
            //    （ASan 实测：heap-use-after-free @ `poc_units.hh`，栈见
            //    `drain_target → dispatch_external → on_external_response_packet`）。
            //    ⇒ 读值前先**拷贝**（`PocReqSpec` 仅 24 字节 ⇒ 拷贝成本可忽略）。
            //    ⚠️ 该缺陷**先于** M1~M3 存在（`poc_units.hh` 自 `1095710a` 起未改）
            //    ⇒ 与「组合投递 → 注册投递」的时序变更**无关**。
            const PocReqSpec spec = it_spec->second;
            inflight_.erase(it_spec);
            if (cmd == CMD_WRITE) {
                reference_[spec.addr] = spec.value;   // 写事务 ⇒ 更新参考表
            } else {
                last_read_value_ = wire.value;
                // ⭐ 写后读回**逐字节**对拍（P-1.9；⛔ 不用字面常量）
                // ⚠️ 仅当该地址**已有参考项**（此前发生过写）时执行 ⇒
                //    「先读后写」序列不触发对拍（参考表本就为空）。
                auto it = reference_.find(spec.addr);
                if (it != reference_.end()) {
                    const uint64_t expected = it->second;
                    if (expected != last_read_value_) {
                        throw TlmUnitBoundaryError(
                            unitName(),
                            "写后读回对拍失败: addr=" + std::to_string(spec.addr) +
                                " expected=" + std::to_string(expected) +
                                " actual=" + std::to_string(last_read_value_));
                    }
                }
            }
        }
    }

private:
    std::vector<PocReqSpec> specs_;
    std::vector<tlm_unit::TxnBlock> created_;
    std::map<uint64_t, PocReqSpec> inflight_;
    std::map<uint64_t, uint64_t> reference_;
    uint64_t last_read_value_ = 0;
};

/**
 * @brief 透传端（M）—— 形态 A
 *
 * 职责：E1 arm REQ ⇒ 壳→叶 ⇒ 叶回交 ⇒ E2 回声校验 + **原样透传**（D6）
 *       ⇒ 下游响应到达 ⇒ E3 arm RSP ⇒ 壳→叶 ⇒ 叶回交 ⇒ E4 回声驱动选腿 ⇒ 发回上游。
 */
class PocPassthroughUnit : public PocTlmUnit {
public:
    explicit PocPassthroughUnit(const std::string& n, EventQueue* eq) : PocTlmUnit(n, eq) {}

    /// 挂载透传侧叶子（形态 A）
    void attach_forward_leaf() {
        auto leaf = std::make_unique<PocForwardLeaf>(getName() + ".leaf", eq());
        auto adapter = std::make_unique<cpptlm::StreamAdapter<
            PocForwardLeaf, bundles::CacheReqBundle, bundles::CacheRespBundle>>(leaf.get());
        leaf->set_stream_adapter(adapter.get());
        attach_leaf(std::move(leaf), std::move(adapter));
    }

    // ── 变异 fixture（常驻可执行；AC-POC-06；⛔ 缺省全关）──
    /// P-1.4 / AC-X18-V5：中间单元**重分配** handle ⇒ handle 三点不再相等
    void set_mutate_reallocate_handle(bool v) { mutate_reallocate_ = v; }
    /// P-1.5 / AC-X18-V6：中间单元把 `completion` 归零 ⇒ 破坏「原样透传」
    void set_mutate_zero_completion(bool v) { mutate_zero_completion_ = v; }
    /// P-1.6：中间单元把 `parent` 写成**自身**（非 0）⇒ 破坏 `parent == 0`
    void set_mutate_parent_to_self(bool v) { mutate_parent_to_self_ = v; }

    /// 透传叶子（供 P-5.3 幂等观测 / P-5.8 关转发）
    PocForwardLeaf* forward_leaf() {
        return static_cast<PocForwardLeaf*>(this->leaf());
    }

protected:
    void on_external_request(const tlm_unit::TxnBlock& block, CmdType cmd,
                             const PocWire& wire) override {
        outstanding().begin(block, cmd, unitName());   // E1
        try {
            send_leaf_request(block, wire);             // 壳 → 叶（真实 ChStream 搬运）
        } catch (...) {
            outstanding().abort_request();              // B-6：send 失败 ⇒ 释放槽
            throw;
        }
    }

    void on_leaf_request(bundles::CacheReqBundle& bundle) override {
        // E2：恒解 REQ + 回声校验 ⇒ 返回**期望身份**（D6：原样透传）
        tlm_unit::TxnBlock out = outstanding().complete_request(
            tlm_unit::to_block(bundle), unitName());
        const CmdType cmd = outstanding().last_completed_cmd();
        // ── 变异 fixture（P-1.5 / P-1.6 / P-1.4 / AC-X18-V6；⛔ 缺省全关）──
        if (mutate_reallocate_) out.handle = tracker().allocate_handle();
        if (mutate_zero_completion_) out.completion = 0;
        if (mutate_parent_to_self_) out.parent = tracker().next_issued();
        PocWire wire{};
        wire.address = bundle.address.read();
        wire.size = bundle.size.read();
        wire.value = bundle.data.read();
        wire.is_write = bundle.is_write.read() ? 1 : 0;
        send_external_request(out, cmd, wire, ext_req_out());
    }

    void on_external_response(const tlm_unit::TxnBlock& block, CmdType cmd,
                              const PocWire& wire) override {
        outstanding().begin_response(block, cmd, unitName());   // E3
        try {
            send_leaf_response(block, wire);                        // 壳 → 叶
        } catch (...) {
            outstanding().abort_response();                          // B-6
            throw;
        }
    }

    void on_leaf_response(bundles::CacheRespBundle& bundle) override {
        // E4：回声驱动选腿 + 壳强制覆写
        const tlm_unit::TxnBlock out = outstanding().complete_from_leaf(unitName(), bundle);
        const CmdType cmd = outstanding().last_completed_cmd();
        PocWire wire{};
        wire.value = bundle.data.read();
        send_external_response(out, cmd, wire, ext_resp_out());
    }

private:
    bool mutate_reallocate_ = false;
    bool mutate_zero_completion_ = false;
    bool mutate_parent_to_self_ = false;
};

/**
 * @brief 接收端（C）—— 形态 A
 *
 * 职责：E1 arm REQ ⇒ 壳→叶（真实 ChStream 搬运）⇒ 叶应答 ⇒ E4 ⇒ 发回上游。
 */
class PocMemoryUnit : public PocTlmUnit {
public:
    explicit PocMemoryUnit(const std::string& n, EventQueue* eq) : PocTlmUnit(n, eq) {}

    /// 挂载接收侧叶子（形态 A）
    void attach_memory_leaf() {
        auto leaf = std::make_unique<PocMemoryLeaf>(getName() + ".leaf", eq());
        auto adapter = std::make_unique<cpptlm::StreamAdapter<
            PocMemoryLeaf, bundles::CacheReqBundle, bundles::CacheRespBundle>>(leaf.get());
        leaf->set_stream_adapter(adapter.get());
        attach_leaf(std::move(leaf), std::move(adapter));
    }

    /// 注入真 backing（⛔ 缺省 nullptr ⇒ 读回 `0xDEADBEEF`，判据无判别力）
    void set_backing_view(uint8_t* ptr, uint64_t size_bytes) {
        if (auto* mem_leaf = static_cast<PocMemoryLeaf*>(this->leaf())) {
            mem_leaf->set_backing_view(ptr, size_bytes);
        }
    }

    // ── 变异 fixture（常驻可执行；AC-POC-06 / V17-15；⛔ 缺省全关）──
    /// P-1.3 / P-1.9 反向：写不落盘 ⇒ 写后读回对拍必红
    void set_mutate_read_only(bool v) {
        if (auto* mem_leaf = static_cast<PocMemoryLeaf*>(this->leaf())) {
            mem_leaf->set_read_only(v);
        }
    }
    /// P-1.10 / P-4.2 反向：让接收端回一个**本端从未发出**的 handle
    void set_mutate_unexpected_handle(uint64_t h) {
        if (auto* mem_leaf = static_cast<PocMemoryLeaf*>(this->leaf())) {
            mem_leaf->set_override_response_handle(h);
        }
    }
    /// 接收侧叶子（供 P-2.x / P-3.x 观测）
    PocMemoryLeaf* memory_leaf() {
        return static_cast<PocMemoryLeaf*>(this->leaf());
    }

protected:
    void on_external_request(const tlm_unit::TxnBlock& block, CmdType cmd,
                             const PocWire& wire) override {
        outstanding().begin(block, cmd, unitName());   // E1
        try {
            send_leaf_request(block, wire);
        } catch (...) {
            outstanding().abort_request();              // B-6
            throw;
        }
    }

    void on_leaf_response(bundles::CacheRespBundle& bundle) override {
        const tlm_unit::TxnBlock out = outstanding().complete_from_leaf(unitName(), bundle);
        const CmdType cmd = outstanding().last_completed_cmd();
        PocWire wire{};
        wire.value = bundle.data.read();
        send_external_response(out, cmd, wire, ext_resp_out());
    }
};

/**
 * @brief 形态 B —— **不含 ChStream 叶子**、自身实现 Packet 端口的 `TlmUnit` 子类
 *
 * 用途：P-6.1（形态 B 拓扑例）—— 验证「边界语义与形态 A 同样成立」
 *       （可复用集合 = {P-1.4, P-1.5, P-4.1, P-4.2, P-4.3, P-4.4, V17-4, V17-6}）。
 *
 * ⚠️ ⛔ **P-5.4 / P-5.4b / P-5.5 不可复用**：形态 B 无壳↔叶跳 ⇒ 无通道事件。
 */
class PocPacketUnit : public PocTlmUnit {
public:
    explicit PocPacketUnit(const std::string& n, EventQueue* eq) : PocTlmUnit(n, eq) {}

protected:
    void on_external_request(const tlm_unit::TxnBlock& block, CmdType cmd,
                             const PocWire& wire) override {
        // 形态 B：⛔ 无壳↔叶跳 ⇒ 直接转发（D6：原样透传，⛔ 不改身份）
        send_external_request(block, cmd, wire, ext_req_out());
    }

    void on_external_response(const tlm_unit::TxnBlock& block, CmdType cmd,
                              const PocWire& wire) override {
        send_external_response(block, cmd, wire, ext_resp_out());
    }
};

}  // namespace poc

#endif  // POC_POC_UNITS_HH
