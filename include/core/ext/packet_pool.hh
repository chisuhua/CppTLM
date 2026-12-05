// packet_pool.hh — 完整版本（双 freelist: Packet + payload）
#ifndef EXT_PACKET_POOL_HH
#define EXT_PACKET_POOL_HH

#include "packet.hh"
#include <queue>
#include <mutex>
#include <iostream>

/**
 * @brief 对象池模式：高效复用 Packet 和 tlm_generic_payload
 * 支持多线程安全（可选）
 */
class PacketPool {
private:
    std::queue<Packet*> m_packet_freelist;
    std::queue<tlm::tlm_generic_payload*> m_payload_freelist;

    mutable std::mutex m_mutex;
    size_t m_max_size;
    size_t m_peak_usage;
    size_t m_current_usage;

    // 私有构造函数（单例）
    PacketPool(size_t max_size = 1024)
        : m_max_size(max_size)
        , m_peak_usage(0)
        , m_current_usage(0)
    {}

    // 创建新的 Packet（内部使用）
    Packet* new_packet() {
        auto* pkt = new Packet(nullptr, 0, PKT_REQ);
        pkt->ref_count = 0; // 初始化引用计数
        return pkt;
    }

    // 创建新的 payload
    tlm::tlm_generic_payload* new_payload() {
        return new tlm::tlm_generic_payload();
    }

    // 减少引用计数，如果为0则回收 (P0.2: add_ref() 死代码已删除)
    void remove_ref(Packet* pkt) {
        if (!pkt || pkt->ref_count <= 0) return;

        pkt->ref_count--;
        if (pkt->ref_count == 0) {
            // 当引用计数归零时，才真正释放资源
            release(pkt);
        }
    }

public:
    // --- 单例访问 ---
    static PacketPool& get() {
        static PacketPool instance;
        return instance;
    }

    /// 析构：释放 freelist 中**仍被池持有**的 Packet / payload。
    ///
    /// ⚠️ 此前**无析构** ⇒ 进程退出时 freelist 里的对象全部泄漏 ⇒
    ///    ASan（`detect_leaks=1`）在**任何**用到包的测试上都会报 leak。
    ///    本析构是 change `cpptlm-tlm-unit-subtopology` 的 **AC-8**
    ///    （「ASan 无 UAF/泄漏报告」）的前置条件 —— 边界路径本身不泄漏，
    ///    但池的**进程退出滞留**会让 ASan 报告失真 ⇒ 判据不可执行。
    ///
    /// 安全性：池独占 freelist 中的对象（`release()` 已把 payload 移交 payload
    /// freelist 并把 `pkt->payload` 置空）⇒ 析构时逐个 `delete` 无双重释放。
    ///
    /// ⚠️ **本析构引入的新约束**：**静态期对象**（static / 全局 / 命名空间作用域）
    ///    ⛔ 不得在其析构函数里调用 `PacketPool::get()`。
    ///    原因：池是 `get()` 内的函数局部静态 ⇒ 若某静态对象**早于**池构造，
    ///    其析构就**晚于**池 ⇒ 访问已析构的 `m_mutex` / freelist ⇒ UB。
    ///    现状核查（2026-12-05）：全仓唯一在析构里触碰池的是
    ///    `src/rtl/hybrid_cache_wrapper.cc` 的 `HybridCacheWrapperImpl::~…`，
    ///    它由 `HybridCacheWrapper::impl_`（`unique_ptr`）**堆持有**、
    ///    且该 TU 仅 `BUILD_RTL=ON` 编译 ⇒ 非静态期，约束成立。
    ~PacketPool() {
        std::lock_guard<std::mutex> lock(m_mutex);
        while (!m_packet_freelist.empty()) {
            delete m_packet_freelist.front();
            m_packet_freelist.pop();
        }
        while (!m_payload_freelist.empty()) {
            delete m_payload_freelist.front();
            m_payload_freelist.pop();
        }
    }

    // --- 获取资源 ---
    Packet* acquire() {
        std::lock_guard<std::mutex> lock(m_mutex);

        Packet* pkt = nullptr;
        if (!m_packet_freelist.empty()) {
            pkt = m_packet_freelist.front();
            m_packet_freelist.pop();
        } else {
            pkt = new_packet();
        }

        // 绑定 payload
        if (!m_payload_freelist.empty()) {
            pkt->payload = m_payload_freelist.front();
            m_payload_freelist.pop();
            pkt->payload->reset(); // 重置 TLM 状态 — 会把 data=nullptr, len=0
        } else {
            pkt->payload = new_payload();
        }

        pkt->reset(); // 重置 Packet 状态 — 也会调 payload->reset() 把 data=nullptr,len=0

        // P0-5b: tlm_generic_payload::reset() 把 data=nullptr,len=0
        // bundle_serialization.hh:24 检查 if (len < sizeof(BundleT)) return false
        // (CacheReqBundle ≈ 64 bytes),导致 serialize_bundle 永远失败
        // 必须在两次 reset 之后,显式设置 data_length=256 分配 256 字节 buffer
        constexpr size_t kMinPayloadBytes = 256;
        if (pkt->payload && pkt->payload->get_data_length() < kMinPayloadBytes) {
            pkt->payload->set_data_length(kMinPayloadBytes);
        }
        m_current_usage++;
        m_peak_usage = std::max(m_peak_usage, m_current_usage);

        return pkt;
    }

    // --- 便捷工厂方法已移除，因为返回 std::unique_ptr 会导致析构问题 ---
    // 使用 acquire() 和手动设置字段代替

    // D-AXI v1.5 Phase 0.1 (B17): 支持 min_bytes 参数化 payload 容量
    // 解决 AxiMemBundle (~4136B) > 默认 256B 上限的 N1 框架扩容需求
    // 8GB BAR2 VRAM 也需要该路径
    Packet* acquire_with_min_size(uint64_t min_bytes) {
        std::lock_guard<std::mutex> lock(m_mutex);

        Packet* pkt = nullptr;
        if (!m_packet_freelist.empty()) {
            pkt = m_packet_freelist.front();
            m_packet_freelist.pop();
        } else {
            pkt = new_packet();
        }

        if (!m_payload_freelist.empty()) {
            pkt->payload = m_payload_freelist.front();
            m_payload_freelist.pop();
            pkt->payload->reset();
        } else {
            pkt->payload = new_payload();
        }

        pkt->reset();

        constexpr size_t kMinPayloadBytes = 256;
        const size_t target_bytes =
            (min_bytes > kMinPayloadBytes) ? static_cast<size_t>(min_bytes) : kMinPayloadBytes;
        if (pkt->payload && pkt->payload->get_data_length() < target_bytes) {
            pkt->payload->set_data_length(target_bytes);
        }
        m_current_usage++;
        m_peak_usage = std::max(m_peak_usage, m_current_usage);

        return pkt;
    }

    // --- 释放资源 ---
    void release(Packet* pkt) {
        if (!pkt) return;

        std::lock_guard<std::mutex> lock(m_mutex);

        // 首先处理原始请求的引用
        if (pkt->original_req != pkt) { // 不是自己
            remove_ref(pkt->original_req); // 减少对原始请求的引用
        }
        pkt->original_req = nullptr;

        // 处理 payload
        if (pkt->payload) {
            if (m_payload_freelist.size() < m_max_size) {
                m_payload_freelist.push(pkt->payload);
            } else {
                delete pkt->payload;
            }
            pkt->payload = nullptr;
        }

        // 重置并放回 freelist
        pkt->reset();
        if (m_packet_freelist.size() < m_max_size) {
            m_packet_freelist.push(pkt);
        } else {
            delete pkt;
        }

        m_current_usage--;
    }

    // --- 统计信息 ---
    size_t peak_usage() const {
        std::lock_guard<std::mutex> lock(m_mutex);
        return m_peak_usage;
    }

    size_t current_usage() const {
        std::lock_guard<std::mutex> lock(m_mutex);
        return m_current_usage;
    }

    // --- 测试重置：清空 freelist 并重置计数器 ---
    void reset_for_testing() {
        std::lock_guard<std::mutex> lock(m_mutex);
        
        // 清空 packet freelist
        while (!m_packet_freelist.empty()) {
            Packet* pkt = m_packet_freelist.front();
            m_packet_freelist.pop();
            delete pkt;
        }
        
        // 清空 payload freelist
        while (!m_payload_freelist.empty()) {
            tlm::tlm_generic_payload* p = m_payload_freelist.front();
            m_payload_freelist.pop();
            delete p;
        }
        
        m_current_usage = 0;
        m_peak_usage = 0;
    }

    void print_stats() const {
        std::lock_guard<std::mutex> lock(m_mutex);
        std::cout << "[PacketPool] Current: " << m_current_usage
                  << ", Peak: " << m_peak_usage
                  << ", Freelist: Pkt=" << m_packet_freelist.size()
                  << ", Pay=" << m_payload_freelist.size()
                  << std::endl;
    }

    // --- 禁用拷贝 ---
    PacketPool(const PacketPool&) = delete;
    PacketPool& operator=(const PacketPool&) = delete;
};

#endif // EXT_PACKET_POOL_HH
