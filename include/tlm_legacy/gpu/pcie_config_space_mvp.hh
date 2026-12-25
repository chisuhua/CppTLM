// include/tlm_legacy/gpu/pcie_config_space_mvp.hh
// PcieConfigSpace: SOC 片内 PCIe Endpoint Config Space 模型（MVP）
// 功能描述：参数化 256B / 4KB Config Space + capability chain 链表
// 作者 CppTLM Team / 日期 2026-08-26
// 参考: openspec/changes/2026-08-26-cpptlm-dgpu-pcie-endpoint/design.md §3
//       ADR-SOC-07 D2
#ifndef CPPTLM_PCIE_CONFIG_SPACE_MVP_H
#define CPPTLM_PCIE_CONFIG_SPACE_MVP_H

#include <cstdint>
#include <functional>
#include <vector>

namespace tlm::gpu {

    /**
     * @brief SOC PCIe Endpoint Config Space（MVP）
     *
     * 设计原则（per design.md §3 + spec.md "Capability chain walk"）：
     *   - 参数化 config_size：256（PCIe 1.x 兼容）或 4096（PCIe 2.0+ extended）
     *   - capability chain 链表由 JSON 声明（id + offset + next）
     *   - 越界 read 返回 0xFFFFFFFF（PCIe spec 标准 ALL_ONES）
     *   - write 越界静默忽略（PCIe spec：posted/completion 行为简化）
     *   - vendor_id/device_id/revision 默认值对齐 s2 DGpuBar
     *
     * 用途：作为 PcieEndpointTLM 的内部子块，被 PcieEndpointTLM::tick()
     *       在 CFG_READ/CFG_WRITE 路径调用。
     */
    class PcieConfigSpace {
    public:
        // Config Space 大小（字节）
        static constexpr std::size_t CFG_SIZE_256B = 256;
        static constexpr std::size_t CFG_SIZE_4KB  = 4096;

        // 默认 vendor/device/revision（对齐 s2 DGpuBar）
        static constexpr uint16_t DEFAULT_VENDOR_ID  = 0x10DE;
        static constexpr uint16_t DEFAULT_DEVICE_ID  = 0x1234;
        static constexpr uint8_t  DEFAULT_REVISION   = 0x01;
        static constexpr uint8_t  DEFAULT_HEADER_TYPE = 0x00;  // Type 0

        // capability 链表节点
        struct Capability {
            uint8_t  id;       // capability ID (per PCI-SIG)
            uint8_t  offset;   // config space offset（4-byte aligned）
            uint8_t  next;     // next capability offset (0x00 = end)
            uint16_t control;  // capability-specific control word (offset+2)
        };

        PcieConfigSpace(std::size_t config_size = CFG_SIZE_4KB);
        ~PcieConfigSpace() = default;

        PcieConfigSpace(const PcieConfigSpace&) = delete;
        PcieConfigSpace& operator=(const PcieConfigSpace&) = delete;
        PcieConfigSpace(PcieConfigSpace&&) = delete;
        PcieConfigSpace& operator=(PcieConfigSpace&&) = delete;

        // 初始化：填充 vendor/device/revision/header
        void init();

        // 添加 capability（JSON 注入或代码添加；offset 必须 4-byte 对齐）
        // 失败原因：offset 越界 / next 越界 / 与已有 capability 重叠
        bool add_capability(uint8_t id, uint8_t offset, uint8_t next, uint16_t control = 0);

        // A-4/A-5: Extended Capability API (offset ≥ 256, ID 可达 16-bit per PCI-SIG)
        // Extended Cap header layout (PCI-SIG): bits[15:0]=Cap ID, bits[19:16]=version,
        // bits[31:20]=next offset (or 0 for end). cap_ptr @0x100+ 范围内。
        struct ExtendedCapability {
            uint16_t id;
            uint16_t offset;
            uint16_t next;
        };
        bool add_extended_capability(uint16_t id, uint16_t offset, uint16_t next = 0);
        std::size_t extended_capability_count() const { return extended_caps_.size(); }
        const ExtendedCapability* get_extended_capability(std::size_t index) const;

        // A-5: 写 ext area register (e.g., ReBAR Control @0x148). 越过 0xFF 限制。
        // width 仅作为注释/校验 (PCIe Cap registers 通常 4-byte aligned)
        void add_extended_register(uint16_t offset, uint8_t width, uint32_t value);

        // Read/Write（4-byte 对齐 offset；越界 read 返回 0xFFFFFFFF）
        uint32_t read(uint16_t offset) const;
        void write(uint16_t offset, uint32_t value);

        // Capability chain walk：返回 chain 中 capability 数量（per spec.md Scenario）
        std::size_t capability_count() const { return capabilities_.size(); }

        // Get capability by index（用于测试验证 chain 顺序）
        const Capability* get_capability(std::size_t index) const;

        // 更新已有 capability 的 control word：就地修改 descriptor.control 并重写
        // cap dword 到 regs_（id | next<<8 | control<<16），保持 host CFG_READ 视角
        // 与 descriptor 一致。越界 index 返回 false。
        bool update_capability_control(std::size_t index, uint16_t control);

        // Get config_size
        std::size_t config_size() const { return config_size_; }

        // PcieEndpointIP JSON 配置扩展 (Phase A1) — set_config_size
        // 校验 {256, 4096}; 其它值静默忽略, 由调用方负责记录 warning
        // (Oracle 选 a: 加 setter, 校验 + 17 slot 循环; design.md §2.2)
        void set_config_size(std::size_t size) noexcept {
            if (size == 256 || size == 4096) {
                config_size_ = size;
            }
        }

        // Stage 1.4 §1.2: PMCSR 写回调 (INV-A MMIO gating 依赖此事件)
        // driver 写 PMCSR[1:0] 触发 PcieEndpointIP 状态机切换 + MMIO gate
        void set_pmcsr_write_cb(std::function<void(uint16_t new_pws)> cb) {
            pmcsr_write_cb_ = std::move(cb);
        }

        // A-4: LNKCTL 写回调 (PCIe Cap id=0x10, LNKCTL 在 cap+0x10 = 0x60)
        // driver 写 LNKCTL ASPM bits 触发 PciePhyDigitalCtrl::enable_aspm
        // (per PCI-SIG: bits[1:0]=01 → L0s, =10 → L1)
        void set_lnkctl_write_cb(std::function<void(uint16_t new_lnkctl)> cb) {
            lnkctl_write_cb_ = std::move(cb);
        }

        // A-4: 查询 PCIe Cap (id=0x10) 的 offset 用于 LNKCTL/LNKSTA 路由
        [[nodiscard]] std::size_t pcie_cap_offset() const noexcept;

    private:
        std::size_t config_size_;
        std::vector<uint32_t> regs_;       // 4-byte aligned register array
        std::vector<Capability> capabilities_;
        std::vector<ExtendedCapability> extended_caps_;  // A-5: ext cap chain (offset >= 0x100)
        std::function<void(uint16_t new_pws)> pmcsr_write_cb_;
        std::function<void(uint16_t new_lnkctl)> lnkctl_write_cb_;
        uint16_t last_pmcsr_pws_ = 0xFFFFu;  // sentinel: never written
        uint16_t last_lnkctl_ = 0xFFFFu;    // A-4: sentinel for LNKCTL write dedup

        // 内部 helper：检查 offset 是否 4-byte aligned
        static bool is_aligned(uint16_t offset) { return (offset & 0x3) == 0; }
    };

} // namespace tlm::gpu

#endif // CPPTLM_PCIE_CONFIG_SPACE_MVP_H