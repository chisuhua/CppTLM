// include/port_manager.hh
#ifndef PORT_MANAGER_HH
#define PORT_MANAGER_HH

#include "slave_port.hh"
#include "master_port.hh"
#include "virtual_channel.hh"
#include "port_stats.hh"
#include "sim_core.hh"  // DPRINTF 宏（本文件在类体内使用；自包含要求，AC-18）
#include <memory>
#include <type_traits>
#include <vector>
#include <unordered_map>
#include <string>
#include <stdexcept>

// ========================
// 模板化端口定义
// ========================

template <typename Owner>
struct UpstreamPort : public SlavePort {
    Owner* owner;
    int id;
    std::string label; // 新增：存储端口标签
    std::vector<InputVC> input_vcs;

    explicit UpstreamPort(Owner* o, int i,
                          const std::vector<size_t>& in_sizes,
                          const std::vector<size_t>& priorities = {},
                          const std::string& port_label = "") // 添加 label 参数
        : SlavePort(port_label.empty() ? "upstream[" + std::to_string(i) + "]" : port_label), 
          owner(o), id(i), label(port_label) { // 初始化 label 成员
        for (size_t vid = 0; vid < in_sizes.size(); ++vid) {
            size_t pri = vid < priorities.size() ? priorities[vid] : vid;
            input_vcs.emplace_back(vid, in_sizes[vid], pri);
        }
    }

    bool recvReq(Packet* pkt) override {
        int vc_id = pkt->vc_id;
        if (vc_id < 0 || vc_id >= (int)input_vcs.size()) {
            DPRINTF(VC, "[%s] Invalid VC ID %d\n", owner->getName().c_str(), vc_id);
            return false;
        }

        pkt->dst_cycle = getCurrentCycle();
        if (input_vcs[vc_id].enqueue(pkt)) {
            DPRINTF(VC, "[%s] Enqueued to VC%d\n", owner->getName().c_str(), vc_id);
            return true;
        } else {
            DPRINTF(VC, "[%s] VC%d buffer full! Backpressure\n", owner->getName().c_str(), vc_id);
            input_vcs[vc_id].stats.dropped++;
            return false;
        }
    }

    // 新增：处理输入虚拟通道中的数据包
    void tick() override {
        for (auto& vc : input_vcs) {
            if (!vc.empty()) {
                Packet* pkt = vc.front();
                if (owner->handleUpstreamRequest(pkt, id, label)) {
                    vc.pop();
                }
            }
        }
    }

    Owner* getOwner() override {
        return owner;
    };

    uint64_t getCurrentCycle() const override {
        return owner->getCurrentCycle();
    }

    const std::vector<InputVC>& getInputVCs() const { return input_vcs; }
};

template <typename Owner>
struct DownstreamPort : public MasterPort {
    Owner* owner;
    int id;
    std::string label; // 新增：存储端口标签
    std::vector<OutputVC> output_vcs;

    explicit DownstreamPort(Owner* o, int i,
                            const std::vector<size_t>& out_sizes,
                            const std::vector<size_t>& priorities = {},
                            const std::string& port_label = "") // 添加 label 参数
        : MasterPort(port_label.empty() ? "downstream[" + std::to_string(i) + "]" : port_label), 
          owner(o), id(i), label(port_label) { // 初始化 label 成员
        for (size_t vid = 0; vid < out_sizes.size(); ++vid) {
            size_t pri = vid < priorities.size() ? priorities[vid] : vid;
            output_vcs.emplace_back(vid, out_sizes[vid], pri);
        }
    }

    bool recvResp(Packet* pkt) override {
        return owner->handleDownstreamResponse(pkt, id, label);
    }

    uint64_t getCurrentCycle() const override {
        return owner->getCurrentCycle();
    }

    bool sendReq(Packet* pkt) override {
        int vc_id = pkt->vc_id;
        if (vc_id < 0 || vc_id >= (int)output_vcs.size()) {
            return false;
        }

        auto& vc = output_vcs[vc_id];
        if (!vc.empty()) {
            if (vc.enqueue(pkt)) {
                DPRINTF(VC, "[%s] VC%d not empty, enqueued %p\n", owner->getName().c_str(), vc_id, pkt);
                return true;
            } else {
                DPRINTF(VC, "[%s] VC%d full, dropped\n", owner->getName().c_str(), vc_id);
                vc.stats.dropped++;
                return false;
            }
        }
        
        if (MasterPort::sendReq(pkt)) {
            DPRINTF(VC, "[%s] VC%d empty, direct send\n", owner->getName().c_str(), vc_id);
            return true;
        }

        if (vc.enqueue(pkt)) {
            DPRINTF(VC, "[%s] Direct send failed, enqueued\n", owner->getName().c_str());
            return true;
        } else {
            vc.stats.dropped++;
            return false;
        }
    }

    void tick() override {
        for (auto& vc : output_vcs) {
            vc.trySend(this);
        }
    }

    Owner* getOwner() override {
        return owner;
    };

    const std::vector<OutputVC>& getOutputVCs() const { return output_vcs; }
};

// ========================
// PortManager 所有权不变量（ADR-X.23 D1/D2/D5）
// ========================
// 1. 属主唯一：add{Up,Down}streamPort 创建的端口只由本类持有；拷贝/移动被删除。
// 2. 视图与属主同长同序：upstream_ports[i] == upstream_owner_[i].get()；二者只由
//    add*Port 写入（private）。
// 3. 端口寿命 = 属主 SimObject 的 port_manager 成员寿命（晚于 ~SimModule 体、在
//    SimObject 成员析构阶段释放）；嵌套模块端口随其 internal_factory 先死。
//    本条仅就 add*Port 自建端口；mirrorExisting* 端口仍由外部拥有（D1/D5）。
// 4. 模块析构后禁止解引用其端口的 PortPair / 对端 SimplePort*。
// 5. getInternal{Input,Output}Port() 返回指针的寿命 = 内层模块寿命，不得缓存越过。
// 6. label map（upstream_map / downstream_map）是查找索引、不参与所有权，与两个视图
//    vector 无等长保证（标签为空不入 map、mirror 只入 map 不入 vector）⇒ 不得以 map
//    基数作断言，不得遍历 map 作为释放清单。只读非释放性回调（如
//    `forEachMirroredPort` 供 TlmUnit::do_reset 调 `clearPending()`）不属释放清单操作。
// ========================
class PortManager {
private:
    // 属主（D1/D2）：自建端口的唯一所有者。元素类型为基类 —— add*Port 是模板
    // 方法，UpstreamPort<Owner> 实例在类作用域不可用；SlavePort/MasterPort 有
    // 虚析构 ⇒ unique_ptr<基类> 删除安全（可持有不同 Owner 的端口）。
    std::vector<std::unique_ptr<SlavePort>> upstream_owner_;
    std::vector<std::unique_ptr<MasterPort>> downstream_owner_;

    // 只读视图（D2）：与属主同长同序，仅供既有 getter / dumper / tick 迭代。
    // ⛔ 只由 add*Port 写入；mirrorExisting* 不入此 vector。
    std::vector<SlavePort*> upstream_ports;
    std::vector<MasterPort*> downstream_ports;
    std::unordered_map<std::string, SlavePort*> upstream_map;
    std::unordered_map<std::string, MasterPort*> downstream_map;

public:
    PortManager() = default;
    PortManager(const PortManager&) = delete;
    PortManager& operator=(const PortManager&) = delete;
    PortManager(PortManager&&) = delete;
    PortManager& operator=(PortManager&&) = delete;

    // 泛型添加端口
    template <typename Owner>
    SlavePort* addUpstreamPort(Owner* owner, 
                               const std::vector<size_t>& in_sizes,
                               const std::vector<size_t>& priorities = {},
                               const std::string& label = "") {
        static_assert(std::is_base_of_v<SimObject, Owner>,
                       "Owner must derive from SimObject");
        int id = static_cast<int>(upstream_ports.size());

        auto owned = std::make_unique<UpstreamPort<Owner>>(owner, id, in_sizes, priorities, label);
        auto* port = owned.get();
        upstream_owner_.push_back(std::move(owned));
        upstream_ports.push_back(port);
        if (!label.empty()) {
            upstream_map[label] = port;
        }
        return port;
     }

    template <typename Owner>
    MasterPort* addDownstreamPort(Owner* owner,
                               const std::vector<size_t>& out_sizes,
                               const std::vector<size_t>& priorities = {},
                               const std::string& label = "") {
        static_assert(std::is_base_of_v<SimObject, Owner>,
                       "Owner must derive from SimObject");
        int id = static_cast<int>(downstream_ports.size());

        auto owned = std::make_unique<DownstreamPort<Owner>>(owner, id, out_sizes, priorities, label);
        auto* port = owned.get();
        downstream_owner_.push_back(std::move(owned));
        downstream_ports.push_back(port);
        if (!label.empty()) {
            downstream_map[label] = port;
        }
        return port;
    }

    // 镜像外部拥有的端口（非拥有注册, 仅查找用）
    // 所有权语义: 本类对 mirror 端口「仅就 mirror 面」是非拥有型 —— 不 new、
    // 不入 upstream_owner_/downstream_owner_、析构时不动它们。
    // 寿命口径：被 mirror 的指针须覆盖 PortManager 的**使用期**（析构不解引用 map 指针；
    // 现有派生成员先于 SimObject::port_manager 析构的相对次序不变）。
    // 自建端口（add{Up,Down}streamPort）则由本类持有 —— 两类端口归属不同，
    // 见本文件「所有权不变量」段。
    // 不入 vector 的理由: ChStream 端口由 StreamAdapter 驱动, 不需 PortManager 的
    // tick/stats 迭代; 避免 ChStreamInitiatorPort::tick 调用空 output_vcs 崩.
    void mirrorExistingDownstreamPort(const std::string& label, MasterPort* port) {
        if (!label.empty()) {
            if (label.find('.') != std::string::npos) {
                throw std::runtime_error("port label must not contain '.': " + label);
            }
            if (downstream_map.count(label) != 0) {
                throw std::runtime_error("duplicate mirror downstream port label: " + label);
            }
            downstream_map[label] = port;  // 不动 downstream_ports vector
        }
    }

    void mirrorExistingUpstreamPort(const std::string& label, SlavePort* port) {
        if (!label.empty()) {
            if (label.find('.') != std::string::npos) {
                throw std::runtime_error("port label must not contain '.': " + label);
            }
            if (upstream_map.count(label) != 0) {
                throw std::runtime_error("duplicate mirror upstream port label: " + label);
            }
            upstream_map[label] = port;
        }
    }

    /// 只读遍历镜像注册端口（非拥有/非释放清单；供 TlmUnit::do_reset 等回调调 clearPending）
    /// ⛔ 不得在回调中 delete / 移出 map（释放清单禁令只针对所有权操作）。
    template <class Fn>
    void forEachMirroredPort(Fn&& fn) const {
        for (const auto& kv : upstream_map) {
            if (kv.second) fn(static_cast<SimplePort*>(kv.second));
        }
        for (const auto& kv : downstream_map) {
            if (kv.second) fn(static_cast<SimplePort*>(kv.second));
        }
    }

    // 按索引访问
    SlavePort* getUpstreamPort(size_t id) const {
        return id < upstream_ports.size() ? upstream_ports[id] : nullptr;
    }

    MasterPort* getDownstreamPort(size_t id) const {
        return id < downstream_ports.size() ? downstream_ports[id] : nullptr;
    }

    // 按标签访问
    SlavePort* getUpstreamPort(const std::string& label) const {
        auto it = upstream_map.find(label);
        return it != upstream_map.end() ? it->second : nullptr;
    }

    MasterPort* getDownstreamPort(const std::string& label) const {
        auto it = downstream_map.find(label);
        return it != downstream_map.end() ? it->second : nullptr;
    }

    // 获取向量
    const std::vector<SlavePort*>& getUpstreamPorts() const { return upstream_ports; }
    const std::vector<MasterPort*>& getDownstreamPorts() const { return downstream_ports; }

    // 统计
    PortStats getUpstreamStats() const {
        PortStats total;
        for (auto* p : upstream_ports) {
             total.merge(p->getStats());
        }
        return total;
    }

    PortStats getDownstreamStats() const {
        PortStats total;
        for (auto* p : downstream_ports) {
            total.merge(p->getStats());
        }
        return total;
    }

    void resetAllStats() {
        for (auto* p : upstream_ports) p->resetStats();
        for (auto* p : downstream_ports) p->resetStats();
    }
};

#endif // PORT_MANAGER_HH
